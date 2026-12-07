#pragma once
#include <string>
#include <functional>
#include <atomic>
#include <mutex>

struct mosquitto;
struct mosquitto_message;

namespace iccm {

// Wraps libmosquitto to provide:
//   - automatic reconnect (via the library's internal network loop thread)
//   - a retained Last Will and Testament on the status topic, so the broker
//     announces this node "offline" if it disappears uncleanly
//   - simple publish/subscribe with QoS control
//   - a command callback for the iccm/<id>/command topic
class MqttClient {
public:
    struct Config {
        std::string host{"127.0.0.1"};
        int port{1883};
        std::string client_id;
        int keepalive_sec{30};
        std::string status_topic;   // for LWT + explicit online/offline publishes
        std::string command_topic;  // subscribed on connect
        std::string username;       // optional
        std::string password;       // optional
    };

    using CommandCallback = std::function<void(const std::string& payload)>;

    explicit MqttClient(Config cfg);
    ~MqttClient();

    MqttClient(const MqttClient&) = delete;
    MqttClient& operator=(const MqttClient&) = delete;

    // Configures LWT, connects, and starts the background network loop
    // thread (mosquitto_loop_start). Returns true if the initial connect
    // attempt succeeded; the loop thread will keep retrying afterwards even
    // if this returns false, per libmosquitto's own reconnect_delay_set.
    bool connect();
    void disconnect();

    bool is_connected() const { return connected_.load(); }

    bool publish(const std::string& topic, const std::string& payload,
                 int qos = 0, bool retain = false);

    void set_command_callback(CommandCallback cb);

private:
    static void on_connect_trampoline(mosquitto* m, void* userdata, int rc);
    static void on_disconnect_trampoline(mosquitto* m, void* userdata, int rc);
    static void on_message_trampoline(mosquitto* m, void* userdata,
                                       const mosquitto_message* raw_msg);

    void handle_connect(int rc);
    void handle_disconnect(int rc);
    void handle_message(const std::string& topic, const std::string& payload);

    Config cfg_;
    mosquitto* mosq_{nullptr};
    std::atomic<bool> connected_{false};
    CommandCallback command_cb_;
    std::mutex cb_mutex_;
};

} // namespace iccm
