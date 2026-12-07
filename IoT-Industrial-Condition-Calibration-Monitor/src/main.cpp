#include "application/iccm_app.hpp"
#include "common/logger.hpp"
#include "common/constants.hpp"

#include <csignal>
#include <cstdio>
#include <memory>
#include <string>

namespace {
iccm::IccmApp* g_app = nullptr;

void signal_handler(int /*signum*/) {
    if (g_app) {
        g_app->stop();
    }
}
}

int main(int argc, char** argv) {
    std::string config_path = iccm::constants::kDefaultConfigPath;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if ((arg == "--config" || arg == "-c") && i + 1 < argc) {
            config_path = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            std::printf("Usage: %s [--config <path>]\n"
                         "  --config, -c <path>   Path to iccm.conf (default: %s)\n",
                         argv[0], iccm::constants::kDefaultConfigPath);
            return 0;
        } else if (arg.rfind("--", 0) != 0) {
            // Backward-compatible positional form: `iccm /path/to/iccm.conf`
            config_path = arg;
        }
    }

    iccm::IccmApp app(config_path);
    g_app = &app;

    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    if (!app.initialize()) {
        LOG_ERROR("main", "Initialization failed, exiting");
        return 1;
    }

    app.run();
    return 0;
}
