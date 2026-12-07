#include "common/config.hpp"
#include "common/logger.hpp"
#include <fstream>
#include <algorithm>
#include <cctype>

namespace {
constexpr const char* kTag = "Config";

std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}
}

namespace iccm {

bool Config::load(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) {
        LOG_ERROR(kTag, "Failed to open config file: " + path);
        return false;
    }

    std::string line;
    std::string section;
    while (std::getline(f, line)) {
        std::string t = trim(line);
        if (t.empty() || t[0] == '#' || t[0] == ';') continue;

        if (t.front() == '[' && t.back() == ']') {
            section = t.substr(1, t.size() - 2);
            continue;
        }

        auto eq = t.find('=');
        if (eq == std::string::npos) continue;

        std::string key = trim(t.substr(0, eq));
        std::string val = trim(t.substr(eq + 1));
        values_[section + "." + key] = val;
    }

    LOG_INFO(kTag, "Loaded config from " + path + " (" + std::to_string(values_.size()) + " keys)");
    return true;
}

std::string Config::get_string(const std::string& section, const std::string& key,
                                const std::string& fallback) const {
    auto it = values_.find(section + "." + key);
    return (it != values_.end()) ? it->second : fallback;
}

float Config::get_float(const std::string& section, const std::string& key, float fallback) const {
    auto it = values_.find(section + "." + key);
    if (it == values_.end()) return fallback;
    try {
        return std::stof(it->second);
    } catch (...) {
        return fallback;
    }
}

int Config::get_int(const std::string& section, const std::string& key, int fallback) const {
    auto it = values_.find(section + "." + key);
    if (it == values_.end()) return fallback;
    try {
        return std::stoi(it->second);
    } catch (...) {
        return fallback;
    }
}

} // namespace iccm
