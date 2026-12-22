/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#include "xenia/app/cvar_access.h"

#include <charconv>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <type_traits>

#include "third_party/fmt/include/fmt/format.h"
#include "xenia/base/string.h"

namespace xe {
namespace app {
namespace cvar_access {

namespace {

template <typename T, typename F>
bool VisitAs(cvar::IConfigVar* var, F& function) {
  auto* typed = dynamic_cast<cvar::ConfigVar<T>*>(var);
  if (!typed) {
    return false;
  }
  function(*typed);
  return true;
}

// Calls the function with the variable as its cvar::ConfigVar<T>.
template <typename F>
void Visit(cvar::IConfigVar* var, F function) {
  VisitAs<bool>(var, function) || VisitAs<std::string>(var, function) ||
      VisitAs<int32_t>(var, function) || VisitAs<uint32_t>(var, function) ||
      VisitAs<int64_t>(var, function) || VisitAs<uint64_t>(var, function) ||
      VisitAs<double>(var, function) ||
      VisitAs<std::filesystem::path>(var, function);
}

template <typename T>
std::string ToText(const T& value) {
  if constexpr (std::is_same_v<T, std::string>) {
    return value;
  } else if constexpr (std::is_same_v<T, std::filesystem::path>) {
    return xe::path_to_utf8(value);
  } else {
    return fmt::format("{}", value);
  }
}

template <typename T>
std::optional<T> FromText(std::string_view text) {
  if constexpr (std::is_same_v<T, std::string>) {
    return std::string(text);
  } else if constexpr (std::is_same_v<T, std::filesystem::path>) {
    return xe::to_path(text);
  } else if constexpr (std::is_same_v<T, bool>) {
    if (text == "true") {
      return true;
    }
    if (text == "false") {
      return false;
    }
    return std::nullopt;
  } else {
    T value{};
    const char* const end = text.data() + text.size();
    std::from_chars_result result;
    if constexpr (std::is_floating_point_v<T>) {
      result = std::from_chars(text.data(), end, value);
      if (!std::isfinite(value)) {
        return std::nullopt;
      }
    } else if (text.starts_with("0x") || text.starts_with("0X")) {
      result = std::from_chars(text.data() + 2, end, value, 16);
    } else {
      result = std::from_chars(text.data(), end, value);
    }
    if (text.empty() || result.ec != std::errc() || result.ptr != end) {
      return std::nullopt;
    }
    return value;
  }
}

template <typename T>
T TypeOf(cvar::ConfigVar<T>&);

}  // namespace

cvar::IConfigVar* Find(std::string_view name) {
  if (!cvar::ConfigVars) {
    return nullptr;
  }
  const auto it = cvar::ConfigVars->find(std::string(name));
  return it != cvar::ConfigVars->end() ? it->second : nullptr;
}

bool IsBool(cvar::IConfigVar* var) {
  return dynamic_cast<cvar::ConfigVar<bool>*>(var) != nullptr;
}

std::string Current(cvar::IConfigVar* var) {
  std::string text;
  Visit(var, [&](auto& typed) { text = ToText(*typed.current_value()); });
  return text;
}

std::string Stored(cvar::IConfigVar* var) {
  std::string text;
  Visit(var, [&](auto& typed) { text = ToText(typed.GetTypedConfigValue()); });
  return text;
}

std::string Default(cvar::IConfigVar* var) {
  std::string text;
  Visit(var, [&](auto& typed) { text = ToText(typed.GetTypedDefaultValue()); });
  return text;
}

bool IsValid(cvar::IConfigVar* var, const std::string& text) {
  bool valid = false;
  Visit(var, [&](auto& typed) {
    valid = FromText<decltype(TypeOf(typed))>(text).has_value();
  });
  return valid;
}

bool Apply(cvar::IConfigVar* var, const std::string& text) {
  bool changed = false;
  Visit(var, [&](auto& typed) {
    if (auto value = FromText<decltype(TypeOf(typed))>(text)) {
      typed.OverrideConfigValue(*value);
      changed = true;
    }
  });
  return changed;
}

bool Store(cvar::IConfigVar* var, const std::string& text) {
  bool changed = false;
  Visit(var, [&](auto& typed) {
    if (auto value = FromText<decltype(TypeOf(typed))>(text)) {
      typed.StoreConfigValue(*value);
      changed = true;
    }
  });
  return changed;
}

}  // namespace cvar_access
}  // namespace app
}  // namespace xe
