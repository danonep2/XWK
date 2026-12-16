/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xenia/kernel/kinect/nui_signatures.h"

#include <array>

#include "xenia/base/memory.h"

namespace xe {
namespace kernel {
namespace kinect {

namespace {

// A signature is the hash of the first kSignatureWords masked instructions of
// a function. Only hashes are stored: no game code is kept in the source.
// Several variants of the NUI library exist (different XDK versions); each
// known variant adds its own hash for a function.
struct Signature {
  NuiFunction function;
  uint64_t hash;
  const char* source;  // where the signature was taken from
};

constexpr Signature kSignatures[] = {
    // Just Dance 2014 (title 555308C1).
    {NuiFunction::kInitialize, 0x47DBC85BCA51ED1FULL, "JD2014"},
    {NuiFunction::kShutdown, 0x5C00C68774187E73ULL, "JD2014"},
    {NuiFunction::kSetFrameEndEvent, 0x0E659A4C10003E8EULL, "JD2014"},
    {NuiFunction::kSkeletonTrackingEnable, 0x830D6A085549F04EULL, "JD2014"},
    {NuiFunction::kImageStreamOpen, 0x52655E073EAD8827ULL, "JD2014"},
    {NuiFunction::kImageStreamGetNextFrame, 0xE078A26829524A9DULL, "JD2014"},
    {NuiFunction::kImageStreamReleaseFrame, 0x11ECC9F148DDE65CULL, "JD2014"},
    {NuiFunction::kSkeletonGetNextFrame, 0x4FA9E9863C5D69E6ULL, "JD2014"},
    {NuiFunction::kIdentityIdentify, 0x47C899D582C29353ULL, "JD2014"},
    {NuiFunction::kIdentityGetEnrollmentInformation, 0x2BC1726C70443EAEULL,
     "JD2014"},
};

}  // namespace

const char* NuiFunctionName(NuiFunction function) {
  switch (function) {
    case NuiFunction::kInitialize:
      return "NuiInitialize";
    case NuiFunction::kShutdown:
      return "NuiShutdown";
    case NuiFunction::kSetFrameEndEvent:
      return "NuiSetFrameEndEvent";
    case NuiFunction::kSkeletonTrackingEnable:
      return "NuiSkeletonTrackingEnable";
    case NuiFunction::kImageStreamOpen:
      return "NuiImageStreamOpen";
    case NuiFunction::kImageStreamGetNextFrame:
      return "NuiImageStreamGetNextFrame";
    case NuiFunction::kImageStreamReleaseFrame:
      return "NuiImageStreamReleaseFrame";
    case NuiFunction::kSkeletonGetNextFrame:
      return "NuiSkeletonGetNextFrame";
    case NuiFunction::kIdentityIdentify:
      return "NuiIdentityIdentify";
    case NuiFunction::kIdentityGetEnrollmentInformation:
      return "NuiIdentityGetEnrollmentInformation";
    default:
      return "?";
  }
}

uint32_t MaskInstruction(uint32_t instruction) {
  const uint32_t opcode = instruction >> 26;
  if (opcode == 18) return instruction & 0xFC000003;  // b/bl: keep AA, LK
  if (opcode == 16) return instruction & 0xFFFF0003;  // bc: keep BO, BI
  const bool immediate = (opcode >= 14 && opcode <= 15) ||   // addi, addis
                         (opcode >= 24 && opcode <= 29) ||   // ori..andis.
                         (opcode >= 32 && opcode <= 55) ||   // loads/stores
                         opcode == 58 || opcode == 62;       // ld/std
  return immediate ? instruction & 0xFFFF0000 : instruction;
}

uint64_t HashMaskedWords(const uint8_t* big_endian_words, uint32_t count) {
  uint64_t hash = 0xCBF29CE484222325ULL;
  for (uint32_t i = 0; i < count; i++) {
    const uint32_t masked =
        MaskInstruction(xe::load_and_swap<uint32_t>(big_endian_words + i * 4));
    for (int shift = 24; shift >= 0; shift -= 8) {
      hash ^= (masked >> shift) & 0xFF;
      hash *= 0x100000001B3ULL;
    }
  }
  return hash;
}

std::vector<NuiMatch> FindNuiFunctions(const uint8_t* image,
                                       uint32_t base_address, uint32_t size) {
  constexpr size_t kCount = size_t(NuiFunction::kCount);
  std::array<uint32_t, kCount> found{};
  std::array<uint32_t, kCount> hits{};
  const uint32_t words = size / 4;
  for (uint32_t i = 0; i + kSignatureWords <= words; i++) {
    const uint32_t first = xe::load_and_swap<uint32_t>(image + i * 4);
    // Every signature starts at a function prologue: mflr r12 or mflr r0.
    if (first != 0x7D8802A6 && first != 0x7C0802A6) continue;
    const uint64_t hash = HashMaskedWords(image + i * 4, kSignatureWords);
    for (const Signature& s : kSignatures) {
      if (s.hash != hash) continue;
      const size_t f = size_t(s.function);
      hits[f]++;
      found[f] = base_address + i * 4;
    }
  }
  std::vector<NuiMatch> matches;
  for (size_t f = 0; f < kCount; f++) {
    if (hits[f] == 1) matches.push_back({NuiFunction(f), found[f]});
  }
  return matches;
}

}  // namespace kinect
}  // namespace kernel
}  // namespace xe
