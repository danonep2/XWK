/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

// Ported from the Just Dance 2014 static-recompilation port (same author).

#include "xenia/kinect_real/sensor.h"
#include "xenia/kinect_real/kinect_log.h"

#include <libfreenect/libfreenect.h>

#include <chrono>
#include <cstring>

namespace xe::kinect_real
{
    namespace
    {
        using Clock = std::chrono::steady_clock;
        // Without a frame for this long a stream is considered dead (it runs at 30 Hz).
        constexpr auto kStall = std::chrono::milliseconds(1000);
        // After restarting the streams, how long to wait before reopening the device.
        constexpr auto kRestartGrace = std::chrono::milliseconds(2000);

        int64_t Now() { return Clock::now().time_since_epoch().count(); }
    }

    struct SensorCallbacks
    {
        static Sensor* Owner(freenect_device* dev) { return static_cast<Sensor*>(freenect_get_user(dev)); }

        static void Depth(freenect_device* dev, void* data, uint32_t)
        {
            Sensor* s = Owner(dev);
            s->m_lastDepth = Now();
            std::lock_guard lock(s->m_mutex);
            s->m_latest.depth.resize(kWidth * kHeight);
            std::memcpy(s->m_latest.depth.data(), data, kWidth * kHeight * 2);
            s->m_latest.depthSeq++;
        }

        static void Video(freenect_device* dev, void* data, uint32_t)
        {
            Sensor* s = Owner(dev);
            s->m_lastVideo = Now();
            {
                std::lock_guard lock(s->m_mutex);
                s->m_latest.rgb.resize(kWidth * kHeight * 3);
                std::memcpy(s->m_latest.rgb.data(), data, kWidth * kHeight * 3);
                s->m_latest.rgbSeq++;
            }
            s->m_cv.notify_all();
        }
    };

    Sensor::~Sensor() { Stop(); }

    bool Sensor::OpenDevice()
    {
        auto* ctx = static_cast<freenect_context*>(m_ctx);
        if (freenect_num_devices(ctx) < 1) { JD_LOG("[kinect] no Kinect camera found"); return false; }
        freenect_device* dev = nullptr;
        if (freenect_open_device(ctx, &dev, 0) < 0) { JD_LOG("[kinect] could not open the Kinect camera"); return false; }
        freenect_set_user(dev, this);
        freenect_set_depth_mode(dev, freenect_find_depth_mode(FREENECT_RESOLUTION_MEDIUM, FREENECT_DEPTH_REGISTERED));
        freenect_set_video_mode(dev, freenect_find_video_mode(FREENECT_RESOLUTION_MEDIUM, FREENECT_VIDEO_RGB));
        freenect_set_depth_callback(dev, SensorCallbacks::Depth);
        freenect_set_video_callback(dev, SensorCallbacks::Video);
        m_dev = dev;
        if (!StartStreams())
        {
            JD_LOG("[kinect] could not start the depth and color streams");
            freenect_close_device(dev);
            m_dev = nullptr;
            return false;
        }
        return true;
    }

    bool Sensor::StartStreams()
    {
        auto* dev = static_cast<freenect_device*>(m_dev);
        m_lastDepth = m_lastVideo = Now();
        return freenect_start_depth(dev) >= 0 && freenect_start_video(dev) >= 0;
    }

    void Sensor::StopStreams()
    {
        auto* dev = static_cast<freenect_device*>(m_dev);
        if (!dev) return;
        freenect_stop_depth(dev);
        freenect_stop_video(dev);
    }

    bool CameraPresent()
    {
        freenect_context* ctx = nullptr;
        if (freenect_init(&ctx, nullptr) < 0) return false;
        freenect_set_log_level(ctx, FREENECT_LOG_ERROR);
        freenect_select_subdevices(ctx, FREENECT_DEVICE_CAMERA);
        const int count = freenect_num_devices(ctx);
        freenect_shutdown(ctx);
        return count > 0;
    }

    bool Sensor::Start()
    {
        if (m_running) return true;
        freenect_context* ctx = nullptr;
        if (freenect_init(&ctx, nullptr) < 0) { JD_LOG("[kinect] freenect_init failed"); return false; }
        freenect_set_log_level(ctx, FREENECT_LOG_ERROR);
        freenect_select_subdevices(ctx, FREENECT_DEVICE_CAMERA);
        m_ctx = ctx;
        constexpr int kOpenAttempts = 6;
        bool opened = false;
        for (int attempt = 1; attempt <= kOpenAttempts && !opened; attempt++)
        {
            opened = OpenDevice();
            if (opened || freenect_num_devices(ctx) < 1) break;
            if (attempt < kOpenAttempts)
            {
                JD_LOG("[kinect] the camera is busy; retrying (%d of %d)", attempt + 1, kOpenAttempts);
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
            }
        }
        if (!opened)
        {
            freenect_shutdown(ctx);
            m_ctx = nullptr;
            return false;
        }
        m_running = true;
        m_thread = std::thread([this] { Pump(); });
        JD_LOG("[kinect] camera started (color 640x480, depth registered to color)");
        return true;
    }

    // Event thread. libfreenect is used from this thread only once the camera runs, so
    // the stall recovery (restart the streams, then reopen the device) happens here.
    // Observed on 2026-12-12: after ~17 s the USB isochronous transfers failed with
    // LIBUSB_ERROR_NO_MEM and the streams stopped for good, without any error from
    // freenect_process_events.
    void Sensor::Pump()
    {
        auto* ctx = static_cast<freenect_context*>(m_ctx);
        enum class Recovery { None, Restarted, Reopen } recovery = Recovery::None;
        Clock::time_point recoveryAt{};
        while (m_running)
        {
            timeval tv{ 0, 100000 };
            if (freenect_process_events_timeout(ctx, &tv) < 0 && m_dev)
            {
                JD_LOG("[kinect] USB event error");
                recovery = Recovery::Reopen;
            }

            const auto now = Clock::now();
            const auto age = [&](int64_t t) { return now - Clock::time_point(Clock::duration(t)); };
            const bool stalled = !m_dev || age(m_lastDepth) > kStall || age(m_lastVideo) > kStall;
            if (!stalled)
            {
                if (recovery != Recovery::None) JD_LOG("[kinect] frames are back");
                recovery = Recovery::None;
                continue;
            }
            if (recovery == Recovery::None)
            {
                JD_LOG("[kinect] no frames for 1 s (depth %lld ms, color %lld ms ago): restarting the streams",
                       (long long)std::chrono::duration_cast<std::chrono::milliseconds>(age(m_lastDepth)).count(),
                       (long long)std::chrono::duration_cast<std::chrono::milliseconds>(age(m_lastVideo)).count());
                m_restarts++;
                StopStreams();
                if (!StartStreams()) JD_LOG("[kinect] the streams did not restart");
                recovery = Recovery::Restarted;
                recoveryAt = now;
            }
            else if (recovery == Recovery::Restarted && now - recoveryAt > kRestartGrace)
                recovery = Recovery::Reopen;

            if (recovery == Recovery::Reopen && now - recoveryAt > std::chrono::milliseconds(500))
            {
                JD_LOG("[kinect] reopening the camera");
                m_restarts++;
                if (m_dev)
                {
                    StopStreams();
                    freenect_close_device(static_cast<freenect_device*>(m_dev));
                    m_dev = nullptr;
                }
                if (OpenDevice()) { JD_LOG("[kinect] camera reopened"); recovery = Recovery::Restarted; }
                recoveryAt = now; // retry every 500 ms while it fails
            }
        }
        // Stop the streams from the event thread, while it still handles the transfers.
        StopStreams();
        m_cv.notify_all();
    }

    void Sensor::Stop()
    {
        if (!m_ctx) return;
        m_running = false;
        if (m_thread.joinable()) m_thread.join();
        if (m_dev) freenect_close_device(static_cast<freenect_device*>(m_dev));
        freenect_shutdown(static_cast<freenect_context*>(m_ctx));
        m_ctx = m_dev = nullptr;
    }

    bool Sensor::WaitNewer(Frame& out, uint64_t lastRgbSeq, int timeoutMs)
    {
        std::unique_lock lock(m_mutex);
        if (!m_cv.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                           [&] { return m_latest.rgbSeq > lastRgbSeq || !m_running; }))
            return false;
        if (m_latest.rgbSeq <= lastRgbSeq) return false;
        out.rgb = m_latest.rgb;
        out.depth = m_latest.depth;
        out.rgbSeq = m_latest.rgbSeq;
        out.depthSeq = m_latest.depthSeq;
        return true;
    }
}
