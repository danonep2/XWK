/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2025 Xenia Canary. All rights reserved.                          *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XWK_VFS_DEVICES_XCONTENT_CONTAINER_FILE_H_
#define XWK_VFS_DEVICES_XCONTENT_CONTAINER_FILE_H_

#include "xwk/vfs/file.h"

#include "xwk/xbox.h"

namespace xe {
namespace vfs {

class XContentContainerEntry;

class XContentContainerFile : public File {
 public:
  XContentContainerFile(uint32_t file_access, XContentContainerEntry* entry);
  ~XContentContainerFile() override;

  void Destroy() override;

  X_STATUS ReadSync(std::span<uint8_t> buffer, size_t byte_offset,
                    size_t* out_bytes_read) override;
  X_STATUS WriteSync(std::span<const uint8_t> buffer, size_t byte_offset,
                     size_t* out_bytes_written) override {
    return X_STATUS_ACCESS_DENIED;
  }
  X_STATUS SetLength(size_t length) override { return X_STATUS_ACCESS_DENIED; }

 private:
  virtual size_t Read(std::span<uint8_t> buffer, size_t offset,
                      size_t record_file) = 0;

  XContentContainerEntry* entry_;
};

}  // namespace vfs
}  // namespace xe

#endif  // XWK_VFS_DEVICES_XCONTENT_CONTAINER_FILE_H_
