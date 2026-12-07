#include "communication/telemetry_json.hpp"
#include <sstream>
#include <iomanip>
#include <cctype>
#include <algorithm>

namespace iccm {
namespace telemetry_json {

namespace {

std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '"' || c == '\\') out.push_back('\\');
        out.push_back(c);
    }
    return out;
}

std::string fnum(float v) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3) << v;
    return oss.str();
}

} // namespace

std::string to_json(const std::string& device_id, const Telemetry& t) {
    std::ostringstream oss;
    oss << "{"
        << "\"device_id\":\"" << json_escape(device_id) << "\","
        << "\"timestamp\":" << t.timestamp << ","
        << "\"timestamp_iso\":\"" << json_escape(t.timestamp_iso) << "\","
        << "\"accel_x_g\":" << fnum(t.accel_x_g) << ","
        << "\"accel_y_g\":" << fnum(t.accel_y_g) << ","
        << "\"accel_z_g\":" << fnum(t.accel_z_g) << ","
        << "\"vibration_peak_g\":" << fnum(t.vibration_peak_g) << ","
        << "\"voltage_v\":" << fnum(t.voltage_v) << ","
        << "\"temperature_c\":" << fnum(t.temperature_c) << ","
        << "\"humidity_percent\":" << fnum(t.humidity_percent) << ","
        << "\"alarm\":" << (t.alarm_active ? "true" : "false") << ","
        << "\"alarm_type\":\"" << alarm_type_to_string(t.alarm_type) << "\","
        << "\"alarm_severity\":\"" << alarm_severity_to_string(t.alarm_severity) << "\","
        << "\"sample_count\":" << t.sample_count
        << "}";
    return oss.str();
}

std::string to_json(const AlarmEvent& e) {
    std::ostringstream oss;
    oss << "{"
        << "\"device_id\":\"" << json_escape(e.device_id) << "\","
        << "\"timestamp\":" << e.timestamp << ","
        << "\"timestamp_iso\":\"" << json_escape(e.timestamp_iso) << "\","
        << "\"alarm\":" << (e.alarm ? "true" : "false") << ","
        << "\"type\":\"" << alarm_type_to_string(e.type) << "\","
        << "\"value\":" << fnum(e.value) << ","
        << "\"threshold\":" << fnum(e.threshold)
        << "}";
    return oss.str();
}

Command parse_command(const std::string& payload) {
    Command cmd;
    // Look for "command" key and extract its string value. Minimal, tolerant
    // parser -- adequate for ICCM's single-key command schema; a general
    // JSON parser would be overkill here.
    auto key_pos = payload.find("\"command\"");
    if (key_pos == std::string::npos) {
        cmd.valid = false;
        return cmd;
    }
    auto colon_pos = payload.find(':', key_pos);
    if (colon_pos == std::string::npos) {
        cmd.valid = false;
        return cmd;
    }
    auto first_quote = payload.find('"', colon_pos);
    if (first_quote == std::string::npos) {
        cmd.valid = false;
        return cmd;
    }
    auto second_quote = payload.find('"', first_quote + 1);
    if (second_quote == std::string::npos) {
        cmd.valid = false;
        return cmd;
    }
    cmd.name = payload.substr(first_quote + 1, second_quote - first_quote - 1);
    cmd.valid = !cmd.name.empty();
    return cmd;
}

} // namespace telemetry_json
} // namespace iccm
