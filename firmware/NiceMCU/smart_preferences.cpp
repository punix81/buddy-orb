#include "smart_preferences.h"

#include <Preferences.h>

namespace {
constexpr const char* kNamespace = "opencode";
constexpr const char* kModeKey = "appMode";
}  // namespace

buddy::SmartMode loadSmartMode() {
  Preferences preferences;
  if (!preferences.begin(kNamespace)) return buddy::SmartMode::Auto;
  const uint32_t stored = preferences.getUInt(
      kModeKey, static_cast<uint32_t>(buddy::SmartMode::Auto));
  if (stored > static_cast<uint32_t>(buddy::SmartMode::BuddyOnly)) {
    return buddy::SmartMode::Auto;
  }
  return static_cast<buddy::SmartMode>(stored);
}

bool saveSmartMode(buddy::SmartMode mode) {
  if (!buddy::validSmartMode(mode)) return false;
  Preferences preferences;
  return preferences.begin(kNamespace) &&
         preferences.putUInt(kModeKey, static_cast<uint32_t>(mode)) != 0;
}
