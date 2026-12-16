/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

// Ported from the Just Dance 2014 static-recompilation port (same author).

#include "xenia/kinect_real/tracker.h"
#include "xenia/kinect_real/kinect_log.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <chrono>
#include <cmath>
#include <algorithm>
#include <filesystem>

namespace xe::kinect_real
{
    namespace
    {
        using Clock = std::chrono::steady_clock;
        constexpr int kNewPersonFrames = 15; // half a second without anyone
        constexpr int kHoldFrames = 10;      // a dropout this short keeps the last pose

        // One Euro filter (Casiez et al. 2012): little smoothing on fast motion, more when
        // still, so the dance keeps its timing and a still pose does not jitter.
        struct OneEuro
        {
            float minCutoff = 1.5f, beta = 0.8f, dCutoff = 1.0f;
            float x = 0, dx = 0;
            bool init = false;

            static float Alpha(float cutoff, float dt)
            {
                const float tau = 1.0f / (2.0f * 3.14159265f * cutoff);
                return 1.0f / (1.0f + tau / dt);
            }

            float Filter(float value, float dt)
            {
                if (!init) { x = value; dx = 0; init = true; return x; }
                const float d = (value - x) / dt;
                dx += Alpha(dCutoff, dt) * (d - dx);
                const float cutoff = minCutoff + beta * std::fabs(dx);
                x += Alpha(cutoff, dt) * (value - x);
                return x;
            }
        };
    }

    Tracker::~Tracker() { Stop(); }

    bool Tracker::Start(const std::wstring& modelPath, int threads)
    {
        if (m_running) return true;
        if (!m_pose.Load(modelPath, threads)) return false;
        if (!m_sensor.Start()) return false;
        m_running = true;
        m_thread = std::thread([this] { Run(); });
        return true;
    }

    void Tracker::Stop()
    {
        m_running = false;
        if (m_thread.joinable()) m_thread.join();
        m_sensor.Stop();
    }

    Skeleton Tracker::Latest() const
    {
        std::lock_guard lock(m_mutex);
        return m_latest;
    }

    TrackerStats Tracker::Stats() const
    {
        std::lock_guard lock(m_mutex);
        return m_stats;
    }

    bool Tracker::LatestColor(std::vector<uint8_t>& rgb) const
    {
        std::lock_guard lock(m_mutex);
        if (m_rgb.empty()) return false;
        rgb = m_rgb;
        return true;
    }

    void Tracker::Run()
    {
        Frame frame;
        uint64_t seq = 0;
        Box box;            // box carried from the previous frame's keypoints
        int lost = 0;
        uint32_t personId = 0;
        Skeleton held;      // last good pose, for short dropouts
        OneEuro filters[kJoints][3];
        auto last = Clock::now(), statsStart = Clock::now();
        const auto start = Clock::now();
        int statsFrames = 0;
        float inferSum = 0;
        while (m_running)
        {
            if (!m_sensor.WaitNewer(frame, seq, 200))
            {
                if (!m_sensor.Running()) { JD_LOG("[kinect] tracking stopped: the camera stopped"); break; }
                // No camera frames: report nobody rather than a frozen pose.
                std::lock_guard lock(m_mutex);
                if (m_latest.tracked) JD_LOG("[kinect] no camera frames: reporting nobody until they are back");
                m_latest.tracked = false;
                box.valid = false;
                lost = std::max(lost, kNewPersonFrames);
                continue;
            }
            seq = frame.rgbSeq;
            if (frame.depth.empty()) continue;

            // Track the person from the last pose. When lost, try every person-sized blob
            // of the depth image (nearest first, furniture included) and then the whole
            // image, and keep the first one where the model finds a body.
            std::vector<Box> candidates;
            if (box.valid) candidates.push_back(box);
            else
            {
                candidates = PersonBoxesFromDepth(frame.depth.data(), 3);
                candidates.push_back(Box{ 0, 0, float(kWidth), float(kHeight), true });
            }

            Skeleton skel;
            std::array<Keypoint, kKeypoints> kps{};
            bool ok = false;
            const auto t0 = Clock::now();
            for (const Box& c : candidates)
            {
                skel.box = c;
                if (m_pose.Estimate(frame.rgb.data(), c, kps) && BuildSkeleton(kps, frame.depth.data(), skel)) { ok = true; break; }
            }
            if (!ok) skel.keypoints = kps;
            const float inferMs = std::chrono::duration<float, std::milli>(Clock::now() - t0).count();

            const auto now = Clock::now();
            const float dt = std::max(std::chrono::duration<float>(now - last).count(), 1e-3f);
            last = now;
            skel.timestamp = std::chrono::duration<double>(now - start).count();
            if (ok)
            {
                // A short dropout keeps the same person; a longer one is a new arrival,
                // with a new tracking id as on the console.
                if (lost >= kNewPersonFrames || personId == 0)
                {
                    personId++;
                    JD_LOG("[kinect] person found (id %u) after %d frames without anyone", personId, lost);
                }
                lost = 0;
                box = BoxFromKeypoints(kps, 0.3f);
                for (int j = 0; j < kJoints; j++)
                {
                    auto& p = skel.joints[j];
                    p.x = filters[j][0].Filter(p.x, dt);
                    p.y = filters[j][1].Filter(p.y, dt);
                    p.z = filters[j][2].Filter(p.z, dt);
                }
                held = skel;
            }
            else
            {
                lost++;
                box.valid = false;
                // The model misses a frame now and then: keep reporting the last pose
                // (all joints inferred) instead of making the player vanish.
                if (lost <= kHoldFrames && held.tracked)
                {
                    const Box keep = skel.box;
                    const double ts = skel.timestamp;
                    skel = held;
                    skel.box = keep;
                    skel.timestamp = ts;
                    skel.jointTracked.fill(false);
                }
                else if (lost == kHoldFrames + 1 && personId) JD_LOG("[kinect] person lost (id %u)", personId);
                if (lost > 15) for (auto& f : filters) for (auto& c : f) c.init = false;
            }

            statsFrames++;
            inferSum += inferMs;
            std::lock_guard lock(m_mutex);
            skel.personId = personId;
            m_latest = skel;
            m_rgb.swap(frame.rgb);
            m_stats.frames++;
            const float span = std::chrono::duration<float>(now - statsStart).count();
            if (span >= 1.0f)
            {
                m_stats.fps = statsFrames / span;
                m_stats.inferMs = inferSum / statsFrames;
                statsFrames = 0; inferSum = 0; statsStart = now;
            }
        }
        m_running = false;
    }

    std::wstring FindPoseModel()
    {
        wchar_t exe[MAX_PATH];
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::filesystem::path dir = std::filesystem::path(exe).parent_path();
        const wchar_t* name = L"rtmpose-m-halpe26-256x192.onnx";
        for (int up = 0; up <= 4; up++)
        {
            for (const auto& c : { dir / name, dir / L"models" / name, dir / L"deps" / L"models" / name,
                                   dir / L"deps" / L"kinect" / L"models" / name })
                if (std::filesystem::exists(c)) return c.wstring();
            if (!dir.has_parent_path() || dir.parent_path() == dir) break;
            dir = dir.parent_path();
        }
        return {};
    }

    bool RuntimeAvailable()
    {
        for (const wchar_t* dll : { L"libusb-1.0.dll", L"freenect.dll", L"onnxruntime.dll" })
        {
            if (!LoadLibraryW(dll)) { JD_LOG("[kinect] %ls could not be loaded", dll); return false; }
        }
        return true;
    }
}
