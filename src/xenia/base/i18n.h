/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_BASE_I18N_H_
#define XENIA_BASE_I18N_H_

#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "third_party/fmt/include/fmt/format.h"

// Languages of the user interface. The texts in the code are in English, and
// are also the keys of the translations in assets/languages/<id>.toml, that are
// built into the executable. See docs/languages.md.

namespace xe {
namespace i18n {

struct Language {
  // Name of the file without the extension, like "pt-BR".
  std::string id;
  // In the language itself.
  std::string name;
  // Font files with the characters that the default fonts don't have.
  std::vector<std::string> fonts;
};

// Loads the languages in the executable and the ones in a folder of the user,
// that add to them or replace their texts, and uses the one in the ui_language
// option. If the option is empty, sets it to the language of the system. Call
// once, after the config file is read.
void Initialize(const std::filesystem::path& user_folder);

// English first.
const std::vector<Language>& languages();

// Uses the language in the ui_language option, or the one of the system if the
// option is empty. English if there's no such language.
void ApplyLanguageOption();

const Language& current_language();

}  // namespace i18n

// The text in the current language, or the same pointer if it isn't translated.
// Translations are never freed, so they can be kept, and any thread can call.
const char* Tr(const char* text);

// Marks a text that is translated later, with Tr, for tools/languages.
constexpr const char* TrMark(const char* text) { return text; }

// fmt::format with the format in the current language.
template <typename... Args>
std::string TrFormat(fmt::format_string<Args...> format, Args&&... args) {
  const fmt::string_view english = format;
  const char* const translated = Tr(english.data());
  if (translated != english.data()) {
    try {
      return fmt::vformat(translated, fmt::make_format_args(args...));
    } catch (const fmt::format_error&) {
      // A mistake in the language file.
    }
  }
  return fmt::vformat(english, fmt::make_format_args(args...));
}

}  // namespace xe

#endif  // XENIA_BASE_I18N_H_
