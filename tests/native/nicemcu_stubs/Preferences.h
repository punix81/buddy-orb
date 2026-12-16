#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

class Preferences {
 public:
  static inline std::map<std::string, uint32_t> nvs;
  static inline bool writeFails = false;

  bool begin(const char* name, bool readOnly = false) {
    prefix_ = std::string(name) + '/';
    if (!readOnly) return true;
    const auto entry = nvs.lower_bound(prefix_);
    return entry != nvs.end() && entry->first.find(prefix_) == 0;
  }

  uint32_t getUInt(const char* key, uint32_t fallback) const {
    const auto entry = nvs.find(prefix_ + key);
    return entry != nvs.end() ? entry->second : fallback;
  }

  bool getBool(const char* key, bool fallback) const { return getUInt(key, fallback); }

  size_t putUInt(const char* key, uint32_t value) {
    if (writeFails) return 0;
    nvs[prefix_ + key] = value;
    return sizeof(value);
  }

  size_t putBool(const char* key, bool value) { return putUInt(key, value) ? 1 : 0; }

 private:
  std::string prefix_;
};
