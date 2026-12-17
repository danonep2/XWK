/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

// Ported from the Just Dance 2014 static-recompilation port (same author).

#pragma once
// Kinect 360 camera through libfreenect (WinUSB): color 640x480 RGB and depth
// registered to the color image, in millimetres. A background thread pumps the USB
// events; callers take the latest pair of frames.
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

namespace xe::kinect_real
{
    constexpr int kWidth = 640, kHeight = 480;

    struct Frame
    {
        std::vector<uint8_t> rgb;    // kWidth * kHeight * 3
        std::vector<uint16_t> depth; // kWidth * kHeight, mm, aligned to rgb, 0 = no reading
        uint64_t rgbSeq = 0, depthSeq = 0;
    };

    // True when libfreenect sees at least one Kinect camera (cheap; nothing opened).
    bool CameraPresent();

    class Sensor
    {
    public:
        ~Sensor();
        bool Start();
        void Stop();
        // Waits up to timeoutMs for a color frame newer than lastRgbSeq and copies the
        // latest color and depth frames. False on timeout.
        bool WaitNewer(Frame& out, uint64_t lastRgbSeq, int timeoutMs);
        bool Running() const { return m_running; }
        // Times the streams were restarted or the camera reopened after a stall.
        uint32_t Restarts() const { return m_restarts; }

    private:
        friend struct SensorCallbacks;
        void Pump();
        bool OpenDevice();
        bool StartStreams();
        void StopStreams();

        void* m_ctx = nullptr;
        void* m_dev = nullptr;
        std::thread m_thread;
        std::atomic<bool> m_running{ false };
        std::mutex m_mutex;
        std::condition_variable m_cv;
        Frame m_latest;
        std::atomic<int64_t> m_lastDepth{ 0 }, m_lastVideo{ 0 }; // steady_clock ticks
        std::atomic<uint32_t> m_restarts{ 0 };
    };
}
