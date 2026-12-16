/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

// Ported from the Just Dance 2014 static-recompilation port (same author).

#pragma once
// Live skeleton tracking: a worker thread takes each Kinect color frame, finds the
// person, runs the pose model, lifts it to 3D and smooths it. Consumers read the
// latest skeleton at any time.
#include "xenia/kinect_real/pose.h"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace xe::kinect_real
{
    struct TrackerStats
    {
        float fps = 0;       // pose frames per second
        float inferMs = 0;   // model time per frame
        uint64_t frames = 0;
    };

    class Tracker
    {
    public:
        ~Tracker();
        // modelPath: the RTMPose ONNX file. threads: ONNX Runtime CPU threads.
        bool Start(const std::wstring& modelPath, int threads = 3);
        void Stop();
        Skeleton Latest() const;
        TrackerStats Stats() const;
        // Latest color frame (for display). False if none yet.
        bool LatestColor(std::vector<uint8_t>& rgb) const;
        bool Running() const { return m_running; }

    private:
        void Run();

        Sensor m_sensor;
        PoseEstimator m_pose;
        std::thread m_thread;
        std::atomic<bool> m_running{ false };
        mutable std::mutex m_mutex;
        Skeleton m_latest;
        TrackerStats m_stats;
        std::vector<uint8_t> m_rgb;
    };

    // Finds the model next to the executable or in deps\models (up to four folders up).
    std::wstring FindPoseModel();

    // True when the sensor and pose libraries (delay-loaded DLLs) can be loaded.
    bool RuntimeAvailable();
}
