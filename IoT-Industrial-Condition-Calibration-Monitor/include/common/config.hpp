#pragma once
#include <string>
#include <unordered_map>

namespace iccm {

// Minimal INI-style config file reader for iccm.conf:
//   [section]
//   key=value
// Comments start with '#' or ';'. No nesting, no arrays -- deliberately
// simple so thresholds can be tweaked by a technician without needing to
// understand a markup language.
class Config {
public:
    bool load(const std::string& path);

    std::string get_string(const std::string& section, const std::string& key,
                            const std::string& fallback) const;
    float get_float(const std::string& section, const std::string& key, float fallback) const;
    int get_int(const std::string& section, const std::string& key, int fallback) const;

private:
    // key = "section.key"
    std::unordered_map<std::string, std::string> values_;
};

} // namespace iccm
