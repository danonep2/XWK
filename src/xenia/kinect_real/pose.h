/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

// Ported from the Just Dance 2014 static-recompilation port (same author).

#pragma once
// Pose estimation for the Kinect port: RTMPose-m Halpe26 (ONNX Runtime, CPU) on the
// Kinect color image, lifted to 3D with the registered depth, mapped to the 20 joints
// of a Kinect skeleton (NUI_SKELETON_POSITION_INDEX order, metres, camera space).
#include "xenia/kinect_real/sensor.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace xe::kinect_real
{
    constexpr int kKeypoints = 26; // Halpe26
    constexpr int kJoints = 20;    // Kinect skeleton

    struct Keypoint { float x = 0, y = 0, score = 0; };
    struct Box { float x0 = 0, y0 = 0, x1 = 0, y1 = 0; bool valid = false; };

    // Kinect camera space: +x to the sensor's left (the player's right hand side when
    // facing it), +y up, +z away from the sensor. Metres.
    struct Vec3 { float x = 0, y = 0, z = 0; };

    struct Skeleton
    {
        bool tracked = false;
        uint32_t personId = 0;                       // new id each time someone is found again
        std::array<Vec3, kJoints> joints{};
        std::array<bool, kJoints> jointTracked{};   // false = inferred
        std::array<Keypoint, kKeypoints> keypoints{}; // image space, for display
        Box box;                                     // person box used for this frame
        float floorY = -0.9f;                        // floor height below the sensor (y)
        double timestamp = 0;                        // seconds
    };

    class PoseEstimator
    {
    public:
        PoseEstimator();
        ~PoseEstimator();
        bool Load(const std::wstring& modelPath, int threads);
        // Runs the model on the person inside box. Keypoints in image pixels.
        bool Estimate(const uint8_t* rgb, const Box& box, std::array<Keypoint, kKeypoints>& out);

    private:
        struct Impl;
        std::unique_ptr<Impl> m;
    };

    // Candidate person boxes from the depth image: person-sized blobs between 0.6 and
    // 4.5 m that are not floor, nearest first (furniture can be one of them).
    std::vector<Box> PersonBoxesFromDepth(const uint16_t* depth, size_t maxCount);
    // Box around the keypoints with a good score (for tracking the next frame).
    Box BoxFromKeypoints(const std::array<Keypoint, kKeypoints>& kps, float minScore);

    // 26 image keypoints + depth -> 20 Kinect joints. False when too few joints are seen.
    bool BuildSkeleton(const std::array<Keypoint, kKeypoints>& kps, const uint16_t* depth, Skeleton& out);

    // Pixel + depth (mm) -> camera space (metres), and back.
    Vec3 PixelToCamera(float u, float v, float depthMm);
    void CameraToPixel(const Vec3& p, float& u, float& v);
}
