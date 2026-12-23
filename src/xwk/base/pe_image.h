/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XWK_BASE_PE_IMAGE_H_
#define XWK_BASE_PE_IMAGE_H_

#include <cstddef>
#include <cstdint>

#include "xwk/base/assert.h"

// The parts of the Portable Executable format that XWK reads from the image
// inside a XEX. Only the fields in use have a name.
//
// Written from the public specification:
// https://learn.microsoft.com/en-us/windows/win32/debug/pe-format
//
// The headers are little-endian also in the images of the Xbox 360.

namespace xe {
namespace pe {

constexpr uint16_t kMzMagic = 0x5A4D;           // "MZ"
constexpr uint32_t kPeMagic = 0x00004550;       // "PE\0\0"
constexpr uint16_t kPe32Magic = 0x010B;         // 32-bit optional header
constexpr uint16_t kFlag32BitMachine = 0x0100;  // in CoffHeader::flags
constexpr uint16_t kSubsystemXbox = 14;
// Not in the specification: the value that the images of the titles have.
constexpr uint16_t kMachineXenon = 0x01F2;

// Start of the file.
struct MzHeader {
  uint16_t magic;
  uint8_t unused_02[0x3A];
  int32_t pe_offset;  // of PeHeaders, from the start of the file
};
static_assert_size(MzHeader, 0x40);

struct CoffHeader {
  uint16_t machine;
  uint16_t section_count;
  uint8_t unused_04[0x0C];
  uint16_t optional_header_size;
  uint16_t flags;
};
static_assert_size(CoffHeader, 0x14);

struct DataDirectory {
  uint32_t rva;
  uint32_t size;
};
static_assert_size(DataDirectory, 0x08);

// The "optional" header, in its 32-bit version with all the directories.
struct OptionalHeader {
  uint16_t magic;
  uint8_t unused_02[0x1A];
  uint32_t image_base;
  uint8_t unused_20[0x1C];
  uint32_t headers_size;
  uint8_t unused_40[0x04];
  uint16_t subsystem;
  uint8_t unused_46[0x16];
  uint32_t directory_count;
  DataDirectory directories[16];
};
static_assert_size(OptionalHeader, 0xE0);

struct SectionHeader {
  char name[8];  // no terminator when all the 8 characters are used
  uint32_t virtual_size;
  uint32_t rva;
  uint32_t raw_size;
  uint32_t raw_offset;
  uint8_t unused_18[0x0C];
  uint32_t flags;
};
static_assert_size(SectionHeader, 0x28);

struct PeHeaders {
  uint32_t magic;
  CoffHeader coff;
  OptionalHeader optional;

  // The section table comes after the optional header, whose size is variable.
  const SectionHeader* sections() const {
    return reinterpret_cast<const SectionHeader*>(
        reinterpret_cast<const uint8_t*>(&optional) +
        coff.optional_header_size);
  }
};
static_assert_size(PeHeaders, 0xF8);

}  // namespace pe
}  // namespace xe

#endif  // XWK_BASE_PE_IMAGE_H_
