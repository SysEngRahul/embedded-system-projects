#pragma once
#include <string>

namespace iccm {

// Builds the ICCM MQTT topic tree for a given device_id:
//   iccm/<device_id>/telemetry
//   iccm/<device_id>/alarm
//   iccm/<device_id>/status
//   iccm/<device_id>/command
struct MqttTopics {
    explicit MqttTopics(const std::string& device_id)
        : telemetry("iccm/" + device_id + "/telemetry"),
          alarm("iccm/" + device_id + "/alarm"),
          status("iccm/" + device_id + "/status"),
          command("iccm/" + device_id + "/command") {}

    std::string telemetry;
    std::string alarm;
    std::string status;
    std::string command;
};

} // namespace iccm
