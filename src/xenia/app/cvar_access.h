/**
 ******************************************************************************
 * XWK : Xbox 360 emulator for Kinect games (based on Xenia Canary)           *
 ******************************************************************************
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 */

#ifndef XENIA_APP_CVAR_ACCESS_H_
#define XENIA_APP_CVAR_ACCESS_H_

#include <string>
#include <string_view>

#include "xenia/base/cvar.h"

namespace xe {
namespace app {
namespace cvar_access {

// Text access to config variables of any type, for the settings screen.
// Booleans are "true" or "false"; strings and paths aren't quoted.

cvar::IConfigVar* Find(std::string_view name);

bool IsBool(cvar::IConfigVar* var);

// The value in use now.
std::string Current(cvar::IConfigVar* var);
// The value stored in the config file.
std::string Stored(cvar::IConfigVar* var);
std::string Default(cvar::IConfigVar* var);

// Whether the text can be converted to the type of the variable.
bool IsValid(cvar::IConfigVar* var, const std::string& text);

// Both return false, changing nothing, if the text isn't valid.
// Changes the value in use and the stored one.
bool Apply(cvar::IConfigVar* var, const std::string& text);
// Changes only the stored value, used from the next start.
bool Store(cvar::IConfigVar* var, const std::string& text);

}  // namespace cvar_access
}  // namespace app
}  // namespace xe

#endif  // XENIA_APP_CVAR_ACCESS_H_
