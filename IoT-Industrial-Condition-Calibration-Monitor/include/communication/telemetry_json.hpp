#pragma once
#include "common/types.hpp"
#include <string>

namespace iccm {

// Hand-rolled, dependency-free JSON encode/decode for ICCM's small, fixed
// message schemas. A full JSON library is unnecessary for three flat
// message shapes and keeps the BBB build free of extra dependencies.
namespace telemetry_json {

std::string to_json(const std::string& device_id, const Telemetry& t);
std::string to_json(const AlarmEvent& e);

// Parses {"command": "clear_alarm"} style payloads. Deliberately tolerant
// of whitespace and key order since MQTT publishers vary.
Command parse_command(const std::string& payload);

} // namespace telemetry_json
} // namespace iccm
