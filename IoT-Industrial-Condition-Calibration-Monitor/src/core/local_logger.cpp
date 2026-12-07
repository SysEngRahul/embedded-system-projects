#include "core/local_logger.hpp"
#include "common/logger.hpp"

#include <sys/stat.h>
#include <filesystem>

namespace {
constexpr const char* kTag = "LocalLogger";
constexpr const char* kCsvHeader =
    "timestamp,timestamp_iso,x_g,y_g,z_g,peak_g,voltage,temp,humidity,alarm,alarm_type";
}

namespace iccm {

LocalLogger::LocalLogger(std::string csv_path) : csv_path_(std::move(csv_path)) {}

bool LocalLogger::init() {
    namespace fs = std::filesystem;
    fs::path p(csv_path_);
    if (p.has_parent_path()) {
        std::error_code ec;
        fs::create_directories(p.parent_path(), ec);
        if (ec) {
            LOG_ERROR(kTag, "Failed to create log directory: " + ec.message());
        }
    }

    bool exists = fs::exists(p);
    file_.open(csv_path_, std::ios::app);
    if (!file_.is_open()) {
        LOG_ERROR(kTag, "Failed to open " + csv_path_ + " for logging");
        return false;
    }
    if (!exists) {
        file_ << kCsvHeader << "\n";
        file_.flush();
    }
    LOG_INFO(kTag, "Local CSV logging to " + csv_path_);
    return true;
}

void LocalLogger::log(const Telemetry& t) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!file_.is_open()) return;
    file_ << t.timestamp << ","
          << t.timestamp_iso << ","
          << t.accel_x_g << ","
          << t.accel_y_g << ","
          << t.accel_z_g << ","
          << t.vibration_peak_g << ","
          << t.voltage_v << ","
          << t.temperature_c << ","
          << t.humidity_percent << ","
          << (t.alarm_active ? 1 : 0) << ","
          << alarm_type_to_string(t.alarm_type)
          << "\n";
    file_.flush();
}

} // namespace iccm
