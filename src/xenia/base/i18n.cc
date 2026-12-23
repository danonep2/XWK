/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xenia/base/i18n.h"

#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <system_error>
#include <unordered_map>

#include "third_party/tomlplusplus/include/toml++/toml.hpp"
#include "xenia/base/cvar.h"
#include "xenia/base/filesystem.h"
#include "xenia/base/i18n_embedded.h"
#include "xenia/base/logging.h"
#include "xenia/base/platform.h"
#include "xenia/base/string.h"

#if XE_PLATFORM_WIN32
#include "xenia/base/platform_win.h"
#else
#include <cstdlib>
#endif

DEFINE_string(ui_language, "",
              "Language of the user interface: en, or the name of a file of "
              "assets/languages or of the languages folder of the user, "
              "without .toml. Empty: the language of the system, that is then "
              "stored here.",
              "UI");

namespace xe {
namespace i18n {

namespace {

struct TextHash {
  using is_transparent = void;
  size_t operator()(std::string_view text) const {
    return std::hash<std::string_view>()(text);
  }
};

using Texts =
    std::unordered_map<std::string, std::string, TextHash, std::equal_to<>>;

// Both have the same order. The texts are behind pointers, and only change in
// Initialize.
std::vector<Language> g_languages = {{"en", "English", {}}};
std::vector<std::unique_ptr<Texts>> g_texts;

std::atomic<size_t> g_current = 0;
// Null before Initialize.
std::atomic<const Texts*> g_current_texts = nullptr;

void Load(const std::string& id, std::string_view data) {
  toml::table file;
  try {
    file = toml::parse(data);
  } catch (const toml::parse_error& error) {
    XELOGE("Language {}: {} (line {})", id, error.description(),
           error.source().begin.line);
    return;
  }

  auto it = std::ranges::find(g_languages, id, &Language::id);
  if (it == g_languages.end()) {
    g_languages.push_back({id, id, {}});
    g_texts.push_back(std::make_unique<Texts>());
    it = g_languages.end() - 1;
  }
  Language& language = *it;
  Texts& texts = *g_texts[size_t(it - g_languages.begin())];

  if (const auto name = file["language"]["name"].value<std::string>()) {
    language.name = *name;
  }
  if (const toml::array* fonts = file["language"]["fonts"].as_array()) {
    language.fonts.clear();
    for (const toml::node& font : *fonts) {
      if (const auto font_name = font.value<std::string>()) {
        language.fonts.push_back(*font_name);
      }
    }
  }
  if (const toml::table* strings = file["strings"].as_table()) {
    for (const auto& [english, node] : *strings) {
      const auto text = node.value<std::string>();
      // Empty: not translated yet.
      if (text && !text->empty()) {
        texts.insert_or_assign(std::string(english.str()), *text);
      }
    }
  }
}

// Languages of the system, like "pt-BR", the preferred one first.
std::vector<std::string> SystemLanguages() {
  std::vector<std::string> result;
#if XE_PLATFORM_WIN32
  ULONG count = 0;
  ULONG size = 0;
  if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, nullptr, &size)) {
    return result;
  }
  // Names that end with a null, and another null after the last one.
  std::vector<wchar_t> names(size);
  if (!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &count, names.data(),
                                   &size)) {
    return result;
  }
  for (const wchar_t* name = names.data(); *name; name += wcslen(name) + 1) {
    result.push_back(
        xe::to_utf8(std::u16string(reinterpret_cast<const char16_t*>(name))));
  }
#else
  // The first one that is set is used, like "pt_BR.UTF-8".
  for (const char* variable : {"LC_ALL", "LC_MESSAGES", "LANG"}) {
    const char* const value = std::getenv(variable);
    if (value && *value) {
      std::string name = value;
      name.resize(std::min(name.find_first_of(".@"), name.size()));
      std::ranges::replace(name, '_', '-');
      result.push_back(name);
      break;
    }
  }
#endif
  return result;
}

// Index in g_languages for the languages of the system. English if there's none
// of them.
size_t FindSystemLanguage() {
  const auto primary = [](std::string_view id) {
    return id.substr(0, id.find('-'));
  };
  for (const std::string& name : SystemLanguages()) {
    // The same region first, then any other: pt-BR is better than English for
    // pt-PT.
    for (const bool any_region : {false, true}) {
      for (size_t i = 0; i < g_languages.size(); ++i) {
        const std::string_view id = g_languages[i].id;
        if (any_region ? xe::utf8::equal_case(primary(id), primary(name))
                       : xe::utf8::equal_case(id, name)) {
          XELOGI("Language of the system: {}; using {}", name, id);
          return i;
        }
      }
    }
  }
  return 0;
}

}  // namespace

void Initialize(const std::filesystem::path& user_folder) {
  if (!g_texts.empty()) {
    return;
  }
  g_texts.push_back(std::make_unique<Texts>());

  for (const EmbeddedLanguage& language : kEmbeddedLanguages) {
    Load(std::string(language.id),
         {reinterpret_cast<const char*>(language.data), language.size});
  }

  std::error_code error;
  for (const auto& entry :
       std::filesystem::directory_iterator(user_folder, error)) {
    if (entry.path().extension() != ".toml") {
      continue;
    }
    std::string data;
    if (FILE* file = xe::filesystem::OpenFile(entry.path(), "rb")) {
      char buffer[4096];
      while (const size_t size = fread(buffer, 1, sizeof(buffer), file)) {
        data.append(buffer, size);
      }
      fclose(file);
    }
    Load(xe::path_to_utf8(entry.path().stem()), data);
  }

  ApplyLanguageOption();
  if (cvars::ui_language.empty()) {
    // From now on it's a choice like any other, that the settings can show.
    OVERRIDE_string(ui_language, current_language().id);
  }
}

const std::vector<Language>& languages() { return g_languages; }

void ApplyLanguageOption() {
  size_t index = 0;
  if (cvars::ui_language.empty()) {
    index = FindSystemLanguage();
  } else {
    const auto it =
        std::ranges::find(g_languages, cvars::ui_language, &Language::id);
    if (it != g_languages.end()) {
      index = size_t(it - g_languages.begin());
    } else {
      XELOGW("Language {} not found; using English", cvars::ui_language);
    }
  }
  g_current = index;
  g_current_texts = index < g_texts.size() ? g_texts[index].get() : nullptr;
}

const Language& current_language() { return g_languages[g_current]; }

}  // namespace i18n

const char* Tr(const char* text) {
  const i18n::Texts* const texts = i18n::g_current_texts;
  if (!texts) {
    return text;
  }
  const auto it = texts->find(std::string_view(text));
  return it != texts->end() ? it->second.c_str() : text;
}

}  // namespace xe
