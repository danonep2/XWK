/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_BASE_I18N_EMBEDDED_H_
#define XENIA_BASE_I18N_EMBEDDED_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace xe {
namespace i18n {

struct EmbeddedLanguage {
  std::string_view id;
  const uint8_t* data;
  size_t size;
};

// The files in assets/languages. The build generates the source file, with
// tools/languages/embed.py.
extern const std::span<const EmbeddedLanguage> kEmbeddedLanguages;

}  // namespace i18n
}  // namespace xe

#endif  // XENIA_BASE_I18N_EMBEDDED_H_
