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
#include <memory>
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

    // One camera frame with the tracked person marked (player 1 = the person).
    struct Images
    {
        uint64_t seq = 0;
        std::vector<uint8_t> rgb;     // kWidth * kHeight * 3
        std::vector<uint16_t> depth;  // kWidth * kHeight, mm, registered to rgb
        std::vector<uint8_t> player;  // kWidth * kHeight, 0 = nobody, 1 = the person
    };

    // Marks the pixels of the person: inside the box around the joints, at the
    // body's depth, and above the floor.
    void PlayerMask(const Skeleton& skel, const uint16_t* depth, uint8_t* player);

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
        // Latest camera frame with the person mask. Null if none yet.
        std::shared_ptr<const Images> LatestImages() const;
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
        std::shared_ptr<const Images> m_images;
    };

    // Finds the model next to the executable or in deps\models (up to four folders up).
    std::wstring FindPoseModel();

    // True when the sensor and pose libraries (delay-loaded DLLs) can be loaded.
    bool RuntimeAvailable();
}
