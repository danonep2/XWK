/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xenia/app/title_file.h"

#include <fstream>
#include <iterator>
#include <memory>
#include <string_view>

#include "third_party/fmt/include/fmt/format.h"
#include "xenia/base/string.h"
#include "xenia/cpu/xex_module.h"
#include "xenia/kernel/xam/xdbf/spa_info.h"
#include "xenia/vfs/devices/disc_image_device.h"
#include "xenia/vfs/devices/disc_zarchive_device.h"
#include "xenia/vfs/entry.h"
#include "xenia/vfs/file.h"

namespace xe {
namespace app {

namespace {

// Larger than any executable.
constexpr size_t kMaxFileSize = 512 * 1024 * 1024;

std::vector<uint8_t> ReadHostFile(const std::filesystem::path& path) {
  std::error_code error;
  const auto size = std::filesystem::file_size(path, error);
  if (error || size > kMaxFileSize) {
    return {};
  }
  std::vector<uint8_t> data(size_t(size), 0);
  std::ifstream file(path, std::ios::binary);
  if (!file.read(reinterpret_cast<char*>(data.data()),
                 std::streamsize(data.size()))) {
    return {};
  }
  return data;
}

std::vector<uint8_t> ReadDefaultXex(std::unique_ptr<vfs::Device> device) {
  if (!device->Initialize()) {
    return {};
  }
  vfs::Entry* entry = device->ResolvePath("default.xex");
  if (!entry || entry->size() > kMaxFileSize) {
    return {};
  }
  vfs::File* file = nullptr;
  if (entry->Open(xe::filesystem::FileAccess::kGenericRead, &file) !=
      X_STATUS_SUCCESS) {
    return {};
  }
  std::vector<uint8_t> data(entry->size());
  size_t bytes_read = 0;
  const X_STATUS status = file->ReadSync(data, 0, &bytes_read);
  file->Destroy();
  if (status != X_STATUS_SUCCESS || bytes_read != data.size()) {
    return {};
  }
  return data;
}

// The game information, stored as the resource named after the title ID.
std::span<uint8_t> FindGameInfo(const xex2_header* header, uint32_t title_id,
                                std::vector<uint8_t>& image) {
  const auto* security = reinterpret_cast<const xex2_security_info*>(
      reinterpret_cast<const uint8_t*>(header) + header->security_offset);
  void* resources_address = nullptr;
  if (!cpu::XexModule::GetOptHeader(header, XEX_HEADER_RESOURCE_INFO,
                                    &resources_address)) {
    return {};
  }
  const auto* resources =
      static_cast<const xex2_opt_resource_info*>(resources_address);
  const std::string name = fmt::format("{:08X}", title_id);
  const uint8_t* const header_end =
      reinterpret_cast<const uint8_t*>(header) + header->header_size;
  for (const xex2_resource* resource = resources->resources;
       reinterpret_cast<const uint8_t*>(resource + 1) <= header_end &&
       size_t(resource - resources->resources) < (resources->size - 4) / 16;
       ++resource) {
    if (std::string_view(resource->name, sizeof(resource->name)) != name) {
      continue;
    }
    const uint32_t offset = resource->address - security->load_address;
    if (offset > image.size() || resource->size > image.size() - offset) {
      return {};
    }
    return {image.data() + offset, resource->size};
  }
  return {};
}

}  // namespace

std::optional<TitleFileInfo> ReadTitleFile(const std::filesystem::path& path) {
  const std::string extension =
      xe::utf8::lower_ascii(xe::path_to_utf8(path.extension()));
  std::vector<uint8_t> file;
  if (extension == ".iso") {
    file = ReadDefaultXex(std::make_unique<vfs::DiscImageDevice>("", path));
  } else if (extension == ".zar") {
    file = ReadDefaultXex(std::make_unique<vfs::DiscZarchiveDevice>("", path));
  } else if (extension == ".xex") {
    file = ReadHostFile(path);
  }

  std::vector<uint8_t> image;
  if (!cpu::ReadXex2Image(file, image)) {
    return std::nullopt;
  }
  // The headers have been checked above.
  const auto* header = reinterpret_cast<const xex2_header*>(file.data());
  void* execution_address = nullptr;
  if (!cpu::XexModule::GetOptHeader(header, XEX_HEADER_EXECUTION_INFO,
                                    &execution_address)) {
    return std::nullopt;
  }
  const size_t execution_offset =
      static_cast<const uint8_t*>(execution_address) - file.data();
  if (execution_offset + sizeof(xex2_opt_execution_info) >
      header->header_size) {
    return std::nullopt;
  }

  TitleFileInfo info;
  info.title_id =
      static_cast<const xex2_opt_execution_info*>(execution_address)->title_id;
  const std::span<uint8_t> game_info =
      FindGameInfo(header, info.title_id, image);
  if (!game_info.empty()) {
    kernel::xam::SpaInfo spa(game_info);
    // The texts.
    spa.Load();
    info.name = spa.title_name(spa.GetExistingLanguage(XLanguage::kEnglish));
    const auto icon = spa.title_icon();
    info.icon.assign(icon.begin(), icon.end());
  }
  return info;
}

}  // namespace app
}  // namespace xe
