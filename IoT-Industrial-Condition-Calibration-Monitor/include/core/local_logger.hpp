#pragma once
#include "common/types.hpp"
#include <string>
#include <fstream>
#include <mutex>

namespace iccm {

// Appends every telemetry sample to a local CSV file, independent of MQTT
// connectivity. This is what keeps ICCM "edge-first": sensor -> BBB -> log
// continues even when the network/broker is unreachable.
class LocalLogger {
public:
    explicit LocalLogger(std::string csv_path);

    bool init(); // creates parent dir if needed, writes header if file is new

    void log(const Telemetry& t);

private:
    std::string csv_path_;
    std::ofstream file_;
    std::mutex mutex_;
};

} // namespace iccm
