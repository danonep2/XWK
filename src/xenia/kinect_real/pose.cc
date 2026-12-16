/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

// Ported from the Just Dance 2014 static-recompilation port (same author).

#include "xenia/kinect_real/pose.h"
#include "xenia/kinect_real/kinect_log.h"

#include <onnxruntime_cxx_api.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace xe::kinect_real
{
    namespace
    {
        // Kinect 360 color camera (the registered depth uses the same image).
        constexpr float kFx = 525.0f, kFy = 525.0f, kCx = 319.5f, kCy = 239.5f;

        // RTMPose-m Halpe26 256x192 (pipeline.json shipped with the model).
        constexpr int kInW = 192, kInH = 256;
        constexpr float kPadding = 1.25f, kSimccRatio = 2.0f;
        constexpr float kMean[3] = { 123.675f, 116.28f, 103.53f };
        constexpr float kStd[3] = { 58.395f, 57.12f, 57.375f };

        // Halpe26 keypoint indices.
        enum H : int
        {
            Nose, LEye, REye, LEar, REar, LShoulder, RShoulder, LElbow, RElbow, LWrist, RWrist,
            LHip, RHip, LKnee, RKnee, LAnkle, RAnkle, HeadTop, Neck, HipMid,
            LBigToe, RBigToe, LSmallToe, RSmallToe, LHeel, RHeel
        };

        // Kinect NUI_SKELETON_POSITION_INDEX.
        enum K : int
        {
            HipCenter, Spine, ShoulderCenter, Head, ShoulderLeft, ElbowLeft, WristLeft, HandLeft,
            ShoulderRight, ElbowRight, WristRight, HandRight, HipLeft, KneeLeft, AnkleLeft, FootLeft,
            HipRight, KneeRight, AnkleRight, FootRight
        };

        constexpr float kMinScore = 0.3f;
        // Joints are inside the body, the depth camera sees its surface.
        constexpr float kBodyOffset = 0.04f;
    }

    Vec3 PixelToCamera(float u, float v, float depthMm)
    {
        const float z = depthMm * 0.001f;
        // The camera image is not mirrored: image right is the sensor's right, -x.
        return { -(u - kCx) * z / kFx, -(v - kCy) * z / kFy, z };
    }

    void CameraToPixel(const Vec3& p, float& u, float& v)
    {
        const float z = std::max(p.z, 0.1f);
        u = kCx - p.x * kFx / z;
        v = kCy - p.y * kFy / z;
    }

    // ------------------------------------------------------------------ model

    struct PoseEstimator::Impl
    {
        Ort::Env env{ ORT_LOGGING_LEVEL_WARNING, "jd_pose" };
        std::unique_ptr<Ort::Session> session;
        std::string inputName;
        std::vector<std::string> outputNames;
        std::vector<float> input = std::vector<float>(3 * kInW * kInH);
        int simccX = kInW * 2, simccY = kInH * 2;
    };

    PoseEstimator::PoseEstimator() : m(std::make_unique<Impl>()) {}
    PoseEstimator::~PoseEstimator() = default;

    bool PoseEstimator::Load(const std::wstring& modelPath, int threads)
    {
        try
        {
            Ort::SessionOptions opts;
            opts.SetIntraOpNumThreads(threads);
            opts.SetInterOpNumThreads(1);
            opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
            m->session = std::make_unique<Ort::Session>(m->env, modelPath.c_str(), opts);
            Ort::AllocatorWithDefaultOptions alloc;
            m->inputName = m->session->GetInputNameAllocated(0, alloc).get();
            m->outputNames.clear();
            for (size_t i = 0; i < m->session->GetOutputCount(); i++)
            {
                m->outputNames.push_back(m->session->GetOutputNameAllocated(i, alloc).get());
                auto shape = m->session->GetOutputTypeInfo(i).GetTensorTypeAndShapeInfo().GetShape();
                JD_LOG("[pose] output %s: [%lld, %lld, %lld]", m->outputNames.back().c_str(),
                       (long long)shape[0], (long long)shape[1], (long long)shape[2]);
                if (i == 0) m->simccX = int(shape[2]);
                if (i == 1) m->simccY = int(shape[2]);
            }
            if (m->outputNames.size() != 2) { JD_LOG("[pose] unexpected model: %zu outputs", m->outputNames.size()); return false; }
            JD_LOG("[pose] model loaded (input %s, %d threads)", m->inputName.c_str(), threads);
            return true;
        }
        catch (const Ort::Exception& e)
        {
            JD_LOG("[pose] could not load the model: %s", e.what());
            return false;
        }
    }

    bool PoseEstimator::Estimate(const uint8_t* rgb, const Box& box, std::array<Keypoint, kKeypoints>& out)
    {
        if (!m->session || !box.valid) return false;
        // Box -> centre and scale with the model's aspect ratio and padding.
        const float cx = (box.x0 + box.x1) * 0.5f, cy = (box.y0 + box.y1) * 0.5f;
        float w = (box.x1 - box.x0) * kPadding, h = (box.y1 - box.y0) * kPadding;
        const float aspect = float(kInW) / kInH;
        if (w > h * aspect) h = w / aspect; else w = h * aspect;
        const float sx = w / kInW, sy = h / kInH, ox = cx - w * 0.5f, oy = cy - h * 0.5f;

        // Bilinear crop, normalized, CHW.
        float* dst = m->input.data();
        const int plane = kInW * kInH;
        for (int y = 0; y < kInH; y++)
        {
            const float fy = oy + (y + 0.5f) * sy - 0.5f;
            const int y0 = int(std::floor(fy));
            const float ay = fy - y0;
            for (int x = 0; x < kInW; x++)
            {
                const float fx = ox + (x + 0.5f) * sx - 0.5f;
                const int x0 = int(std::floor(fx));
                const float ax = fx - x0;
                float c[3] = { 0, 0, 0 };
                for (int k = 0; k < 4; k++)
                {
                    const int px = x0 + (k & 1), py = y0 + (k >> 1);
                    const float wgt = ((k & 1) ? ax : 1 - ax) * ((k >> 1) ? ay : 1 - ay);
                    if (px < 0 || py < 0 || px >= kWidth || py >= kHeight) continue; // pad with 0
                    const uint8_t* p = rgb + (py * kWidth + px) * 3;
                    c[0] += wgt * p[0]; c[1] += wgt * p[1]; c[2] += wgt * p[2];
                }
                for (int ch = 0; ch < 3; ch++)
                    dst[ch * plane + y * kInW + x] = (c[ch] - kMean[ch]) / kStd[ch];
            }
        }

        try
        {
            const int64_t shape[4] = { 1, 3, kInH, kInW };
            auto mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
            Ort::Value input = Ort::Value::CreateTensor<float>(mem, m->input.data(), m->input.size(), shape, 4);
            const char* inNames[] = { m->inputName.c_str() };
            const char* outNames[] = { m->outputNames[0].c_str(), m->outputNames[1].c_str() };
            auto outputs = m->session->Run(Ort::RunOptions{ nullptr }, inNames, &input, 1, outNames, 2);
            const float* simx = outputs[0].GetTensorData<float>();
            const float* simy = outputs[1].GetTensorData<float>();
            for (int k = 0; k < kKeypoints; k++)
            {
                const float* rx = simx + k * m->simccX;
                const float* ry = simy + k * m->simccY;
                const int ix = int(std::max_element(rx, rx + m->simccX) - rx);
                const int iy = int(std::max_element(ry, ry + m->simccY) - ry);
                const float mx = ix / kSimccRatio, my = iy / kSimccRatio;
                out[k].x = ox + mx * sx;
                out[k].y = oy + my * sy;
                out[k].score = 0.5f * (rx[ix] + ry[iy]);
            }
            return true;
        }
        catch (const Ort::Exception& e)
        {
            JD_LOG("[pose] inference failed: %s", e.what());
            return false;
        }
    }

    // ------------------------------------------------------------------ person box

    std::vector<Box> PersonBoxesFromDepth(const uint16_t* depth, size_t maxCount)
    {
        // 80x60 grid of camera-space points.
        constexpr int S = 8, GW = kWidth / S, GH = kHeight / S;
        std::vector<Vec3> pts(GW * GH);
        std::vector<uint8_t> valid(GW * GH, 0);
        for (int gy = 0; gy < GH; gy++)
            for (int gx = 0; gx < GW; gx++)
            {
                const int u = gx * S + S / 2, v = gy * S + S / 2;
                const uint16_t d = depth[v * kWidth + u];
                if (d < 600 || d > 4500) continue;
                pts[gy * GW + gx] = PixelToCamera(float(u), float(v), d);
                valid[gy * GW + gx] = 1;
            }

        // Floor: RANSAC on the lower half for a plane whose normal is close to "up".
        std::vector<int> lower;
        for (int i = GW * GH / 2; i < GW * GH; i++) if (valid[i]) lower.push_back(i);
        float bestN[3] = { 0, 1, 0 }, bestD = 0;
        int bestCount = 0;
        uint32_t rng = 12345;
        auto rnd = [&] { rng = rng * 1664525u + 1013904223u; return rng >> 8; };
        if (lower.size() > 50)
            for (int it = 0; it < 80; it++)
            {
                const Vec3& a = pts[lower[rnd() % lower.size()]];
                const Vec3& b = pts[lower[rnd() % lower.size()]];
                const Vec3& c = pts[lower[rnd() % lower.size()]];
                float n[3] = { (b.y - a.y) * (c.z - a.z) - (b.z - a.z) * (c.y - a.y),
                               (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z),
                               (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) };
                const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                if (len < 1e-6f) continue;
                for (float& x : n) x /= len;
                if (n[1] < 0) for (float& x : n) x = -x;
                if (n[1] < 0.85f) continue; // not horizontal enough
                const float d = -(n[0] * a.x + n[1] * a.y + n[2] * a.z);
                int count = 0;
                for (int i : lower)
                    if (std::fabs(n[0] * pts[i].x + n[1] * pts[i].y + n[2] * pts[i].z + d) < 0.04f) count++;
                if (count > bestCount) { bestCount = count; std::copy(n, n + 3, bestN); bestD = d; }
            }
        if (bestCount > 40)
            for (int i = 0; i < GW * GH; i++)
                if (valid[i] && bestN[0] * pts[i].x + bestN[1] * pts[i].y + bestN[2] * pts[i].z + bestD < 0.06f)
                    valid[i] = 0;

        // Connected blobs with continuous depth.
        std::vector<int> label(GW * GH, -1), stack;
        struct Candidate { float z; Box box; };
        std::vector<Candidate> found;
        for (int start = 0, next = 0; start < GW * GH; start++)
        {
            if (!valid[start] || label[start] >= 0) continue;
            int size = 0, x0 = GW, y0 = GH, x1 = -1, y1 = -1;
            float ymin = 1e9f, ymax = -1e9f;
            stack.assign(1, start);
            label[start] = next;
            while (!stack.empty())
            {
                const int i = stack.back(); stack.pop_back();
                const int x = i % GW, y = i / GW;
                size++;
                x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y);
                ymin = std::min(ymin, pts[i].y); ymax = std::max(ymax, pts[i].y);
                const int nb[4] = { x > 0 ? i - 1 : -1, x < GW - 1 ? i + 1 : -1, y > 0 ? i - GW : -1, y < GH - 1 ? i + GW : -1 };
                for (int j : nb)
                    if (j >= 0 && valid[j] && label[j] < 0 && std::fabs(pts[j].z - pts[i].z) < 0.15f)
                    {
                        label[j] = next;
                        stack.push_back(j);
                    }
            }
            // A person: at least 0.7 m tall and at most 1.6 m wide (walls are wider).
            float xmin = 1e9f, xmax = -1e9f, zsum = 0;
            for (int i = 0; i < GW * GH; i++)
                if (label[i] == next) { xmin = std::min(xmin, pts[i].x); xmax = std::max(xmax, pts[i].x); zsum += pts[i].z; }
            const float z = zsum / size;
            if (ymax - ymin > 0.7f && xmax - xmin < 1.6f && size >= 40)
                found.push_back({ z, Box{ float(x0 * S), float(y0 * S), float((x1 + 1) * S), float((y1 + 1) * S), true } });
            next++;
        }
        std::sort(found.begin(), found.end(), [](const Candidate& a, const Candidate& b) { return a.z < b.z; });
        std::vector<Box> boxes;
        for (const auto& c : found)
        {
            if (boxes.size() >= maxCount) break;
            boxes.push_back(c.box);
        }
        return boxes;
    }

    Box BoxFromKeypoints(const std::array<Keypoint, kKeypoints>& kps, float minScore)
    {
        Box b{ 1e9f, 1e9f, -1e9f, -1e9f, false };
        int n = 0;
        for (const auto& k : kps)
            if (k.score >= minScore)
            {
                b.x0 = std::min(b.x0, k.x); b.y0 = std::min(b.y0, k.y);
                b.x1 = std::max(b.x1, k.x); b.y1 = std::max(b.y1, k.y);
                n++;
            }
        b.valid = n >= 8 && b.x1 - b.x0 > 20 && b.y1 - b.y0 > 40;
        return b;
    }

    // ------------------------------------------------------------------ skeleton

    namespace
    {
        // Median depth (mm) of the valid pixels around (u, v); 0 if none.
        float DepthAt(const uint16_t* depth, float u, float v, int radius)
        {
            const int cu = int(u + 0.5f), cv = int(v + 0.5f);
            uint16_t vals[169];
            int n = 0;
            for (int y = cv - radius; y <= cv + radius; y++)
                for (int x = cu - radius; x <= cu + radius; x++)
                {
                    if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) continue;
                    const uint16_t d = depth[y * kWidth + x];
                    if (d >= 500 && d <= 5000 && n < 169) vals[n++] = d;
                }
            if (n == 0) return 0;
            std::nth_element(vals, vals + n / 2, vals + n);
            return vals[n / 2];
        }

        Vec3 Lerp(const Vec3& a, const Vec3& b, float t) { return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t }; }
    }

    bool BuildSkeleton(const std::array<Keypoint, kKeypoints>& kps, const uint16_t* depth, Skeleton& out)
    {
        out.keypoints = kps;
        // The torso depth is the fallback for keypoints with no reading (edges, holes).
        float torso = DepthAt(depth, kps[Neck].x * 0.5f + kps[HipMid].x * 0.5f, kps[Neck].y * 0.5f + kps[HipMid].y * 0.5f, 6);
        if (torso == 0) torso = DepthAt(depth, kps[HipMid].x, kps[HipMid].y, 6);
        if (torso == 0) return false;

        std::array<Vec3, kKeypoints> p3{};
        std::array<bool, kKeypoints> seen{};
        int good = 0;
        for (int k = 0; k < kKeypoints; k++)
        {
            float d = DepthAt(depth, kps[k].x, kps[k].y, 3);
            if (d == 0) d = DepthAt(depth, kps[k].x, kps[k].y, 6);
            // A reading far behind the torso is the background seen past a limb's edge.
            if (d == 0 || d > torso + 400) d = torso;
            p3[k] = PixelToCamera(kps[k].x, kps[k].y, d);
            p3[k].z += kBodyOffset;
            seen[k] = kps[k].score >= kMinScore;
            if (seen[k]) good++;
        }
        if (good < 10 || !seen[LShoulder] || !seen[RShoulder] || !seen[LHip] || !seen[RHip]) return false;

        auto& j = out.joints;
        auto& t = out.jointTracked;
        auto set = [&](int joint, const Vec3& v, bool tracked) { j[joint] = v; t[joint] = tracked; };
        const Vec3 hipMid = Lerp(p3[LHip], p3[RHip], 0.5f);
        const Vec3 neck = seen[Neck] ? p3[Neck] : Lerp(p3[LShoulder], p3[RShoulder], 0.5f);
        set(HipCenter, Lerp(hipMid, neck, 0.05f), true);
        set(Spine, Lerp(hipMid, neck, 0.25f), true);
        set(ShoulderCenter, neck, true);
        const bool earsSeen = seen[LEar] && seen[REar];
        set(Head, earsSeen ? Lerp(p3[LEar], p3[REar], 0.5f) : (seen[HeadTop] ? Lerp(p3[HeadTop], neck, 0.4f) : p3[Nose]), earsSeen || seen[HeadTop] || seen[Nose]);
        // Halpe "left" is the person's left, like the Kinect joint names.
        set(ShoulderLeft, p3[LShoulder], true);
        set(ElbowLeft, p3[LElbow], seen[LElbow]);
        set(WristLeft, p3[LWrist], seen[LWrist]);
        set(HandLeft, Lerp(p3[LElbow], p3[LWrist], 1.25f), seen[LWrist]);
        set(ShoulderRight, p3[RShoulder], true);
        set(ElbowRight, p3[RElbow], seen[RElbow]);
        set(WristRight, p3[RWrist], seen[RWrist]);
        set(HandRight, Lerp(p3[RElbow], p3[RWrist], 1.25f), seen[RWrist]);
        set(HipLeft, p3[LHip], true);
        set(KneeLeft, p3[LKnee], seen[LKnee]);
        set(AnkleLeft, p3[LAnkle], seen[LAnkle]);
        set(FootLeft, Lerp(p3[LBigToe], p3[LSmallToe], 0.5f), seen[LBigToe] || seen[LSmallToe]);
        set(HipRight, p3[RHip], true);
        set(KneeRight, p3[RKnee], seen[RKnee]);
        set(AnkleRight, p3[RAnkle], seen[RAnkle]);
        set(FootRight, Lerp(p3[RBigToe], p3[RSmallToe], 0.5f), seen[RBigToe] || seen[RSmallToe]);
        out.tracked = true;
        return true;
    }
}
