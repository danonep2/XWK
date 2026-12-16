/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_KERNEL_KINECT_NUI_SIGNATURES_H_
#define XENIA_KERNEL_KINECT_NUI_SIGNATURES_H_

#include <cstdint>
#include <vector>

namespace xe {
namespace kernel {
namespace kinect {

enum class NuiFunction {
  kInitialize,
  kShutdown,
  kSetFrameEndEvent,
  kSkeletonTrackingEnable,
  kImageStreamOpen,
  kImageStreamGetNextFrame,
  kImageStreamReleaseFrame,
  kSkeletonGetNextFrame,
  kIdentityIdentify,
  kIdentityGetEnrollmentInformation,
  kCount,
};

const char* NuiFunctionName(NuiFunction function);

struct NuiMatch {
  NuiFunction function;
  uint32_t address;
};

// Masks the parts of a PowerPC instruction that change when the same library
// is linked into another executable: branch displacements and 16-bit
// immediates/displacements (addresses of data, stack offsets).
uint32_t MaskInstruction(uint32_t instruction);

// FNV-1a 64 of the masked instructions, as stored in the signature table.
uint64_t HashMaskedWords(const uint8_t* big_endian_words, uint32_t count);

// Number of instructions covered by each signature.
constexpr uint32_t kSignatureWords = 16;

// Scans a loaded title image (big-endian, guest layout) for the NUI entry
// points. Only functions found exactly once are returned.
std::vector<NuiMatch> FindNuiFunctions(const uint8_t* image,
                                       uint32_t base_address, uint32_t size);

}  // namespace kinect
}  // namespace kernel
}  // namespace xe

#endif  // XENIA_KERNEL_KINECT_NUI_SIGNATURES_H_
