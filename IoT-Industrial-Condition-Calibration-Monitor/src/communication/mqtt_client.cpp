#include "communication/mqtt_client.hpp"
#include "common/logger.hpp"

#include <mosquitto.h>
#include <cstring>

namespace {
constexpr const char* kTag = "MqttClient";
constexpr const char* kOnlinePayload = "online";
constexpr const char* kOfflinePayload = "offline";
}

namespace iccm {

MqttClient::MqttClient(Config cfg) : cfg_(std::move(cfg)) {
    static std::once_flag once;
    std::call_once(once, [] { mosquitto_lib_init(); });

    mosq_ = mosquitto_new(cfg_.client_id.c_str(), true /*clean_session*/, this);
    if (!mosq_) {
        LOG_ERROR(kTag, "mosquitto_new failed");
        return;
    }

    if (!cfg_.username.empty()) {
        mosquitto_username_pw_set(mosq_, cfg_.username.c_str(),
                                   cfg_.password.empty() ? nullptr : cfg_.password.c_str());
    }

    mosquitto_connect_callback_set(mosq_, &MqttClient::on_connect_trampoline);
    mosquitto_disconnect_callback_set(mosq_, &MqttClient::on_disconnect_trampoline);
    mosquitto_message_callback_set(mosq_, &MqttClient::on_message_trampoline);

    // Last Will and Testament: if the network connection drops uncleanly,
    // the broker publishes "offline" (retained) on our status topic on our
    // behalf -- this is how remote consumers detect a dead edge node instead
    // of silently going stale.
    if (!cfg_.status_topic.empty()) {
        mosquitto_will_set(mosq_, cfg_.status_topic.c_str(),
                            static_cast<int>(std::strlen(kOfflinePayload)),
                            kOfflinePayload, 1 /*qos*/, true /*retain*/);
    }

    mosquitto_reconnect_delay_set(mosq_, 2 /*min sec*/, 30 /*max sec*/, true /*exponential backoff*/);
}

MqttClient::~MqttClient() {
    disconnect();
    if (mosq_) {
        mosquitto_destroy(mosq_);
        mosq_ = nullptr;
    }
}

bool MqttClient::connect() {
    if (!mosq_) return false;

    int rc = mosquitto_connect(mosq_, cfg_.host.c_str(), cfg_.port, cfg_.keepalive_sec);
    if (rc != MOSQ_ERR_SUCCESS) {
        LOG_WARN(kTag, std::string("Initial connect failed: ") + mosquitto_strerror(rc) +
                            " -- background loop will keep retrying");
    }

    rc = mosquitto_loop_start(mosq_);
    if (rc != MOSQ_ERR_SUCCESS) {
        LOG_ERROR(kTag, std::string("Failed to start network loop thread: ") + mosquitto_strerror(rc));
        return false;
    }

    return true;
}

void MqttClient::disconnect() {
    if (!mosq_) return;
    if (connected_.load() && !cfg_.status_topic.empty()) {
        // Clean disconnect: publish "offline" ourselves rather than relying
        // on the LWT (which only fires on an *unclean* disconnect).
        publish(cfg_.status_topic, kOfflinePayload, 1, true);
    }
    mosquitto_disconnect(mosq_);
    mosquitto_loop_stop(mosq_, false);
    connected_.store(false);
}

bool MqttClient::publish(const std::string& topic, const std::string& payload,
                          int qos, bool retain) {
    if (!mosq_) return false;
    int mid = 0;
    int rc = mosquitto_publish(mosq_, &mid, topic.c_str(),
                                static_cast<int>(payload.size()), payload.data(),
                                qos, retain);
    if (rc != MOSQ_ERR_SUCCESS) {
        LOG_WARN(kTag, "Publish to " + topic + " failed: " + mosquitto_strerror(rc));
        return false;
    }
    return true;
}

void MqttClient::set_command_callback(CommandCallback cb) {
    std::lock_guard<std::mutex> lock(cb_mutex_);
    command_cb_ = std::move(cb);
}

void MqttClient::on_connect_trampoline(mosquitto*, void* userdata, int rc) {
    static_cast<MqttClient*>(userdata)->handle_connect(rc);
}

void MqttClient::on_disconnect_trampoline(mosquitto*, void* userdata, int rc) {
    static_cast<MqttClient*>(userdata)->handle_disconnect(rc);
}

void MqttClient::on_message_trampoline(mosquitto*, void* userdata, const mosquitto_message* msg) {
    std::string topic = msg->topic ? msg->topic : "";
    std::string payload(static_cast<const char*>(msg->payload),
                         msg->payloadlen > 0 ? static_cast<size_t>(msg->payloadlen) : 0);
    static_cast<MqttClient*>(userdata)->handle_message(topic, payload);
}

void MqttClient::handle_connect(int rc) {
    if (rc != 0) {
        LOG_ERROR(kTag, std::string("Connect refused by broker: ") + mosquitto_connack_string(rc));
        connected_.store(false);
        return;
    }
    connected_.store(true);
    LOG_INFO(kTag, "Connected to broker " + cfg_.host + ":" + std::to_string(cfg_.port));

    if (!cfg_.status_topic.empty()) {
        publish(cfg_.status_topic, kOnlinePayload, 1, true);
    }
    if (!cfg_.command_topic.empty() && mosq_) {
        mosquitto_subscribe(mosq_, nullptr, cfg_.command_topic.c_str(), 1);
    }
}

void MqttClient::handle_disconnect(int rc) {
    connected_.store(false);
    if (rc != 0) {
        LOG_WARN(kTag, "Unexpected disconnect from broker (rc=" + std::to_string(rc) +
                            "); reconnect will be attempted automatically");
    } else {
        LOG_INFO(kTag, "Disconnected from broker");
    }
}

void MqttClient::handle_message(const std::string& topic, const std::string& payload) {
    LOG_DEBUG(kTag, "Message on " + topic + ": " + payload);
    std::lock_guard<std::mutex> lock(cb_mutex_);
    if (command_cb_ && topic == cfg_.command_topic) {
        command_cb_(payload);
    }
}

} // namespace iccm
