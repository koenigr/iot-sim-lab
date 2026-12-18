#pragma once
#include <mqtt/async_client.h>

#include "cstdint"
#include <functional>
#include <string>
#include <chrono>

#include "topic.hpp"
#include "validator.hpp"

enum class NodeState : std::uint8_t { Online, Offline };

using StatusHandler = std::function<void(
    const NodeId&,
    NodeState,
    std::chrono::system_clock::time_point
)>;

struct SubscriberConfig {
	std::string broker_uri = "tcp://localhost:1883";
	std::string client_id = "collector";
	std::string filter =
	    "+/+/+/+/+"; // data topics only, status topics have 4 level
	int qos = 0;     // matches data QoS in docs/topics.md
	std::string status_filter = "+/+/+/status";
	int status_qos = 1; // matches publisher status QoS
};

using MessageHandler =
    std::function<void(const Topic&, const collector::Reading&)>;

// Connects, subscribes, and keeps running across broker loss:
// Paho reconnects automatically (1s .. 30s backoff) and connected()
// re-subscribes, because the session is clean.
class Subscriber : private virtual mqtt::callback {
public:
	Subscriber(SubscriberConfig cfg, MessageHandler handler,
	           StatusHandler status_handler = {});
	~Subscriber() override;
	Subscriber(const Subscriber&) = delete;
	Subscriber& operator=(const Subscriber&) = delete;
	Subscriber(Subscriber&&) = delete;
	Subscriber& operator=(Subscriber&&) = delete;

	// Blocks until the first connection succeeds (retrieves every 2 s).
	void start();
	void stop();

	std::string summary() const {
		return validator_.summary();
	}

	[[nodiscard]] const collector::Validator& validator() const {
		return validator_;
	}

private:
	void connected(const std::string& cause) override;
	void connection_lost(const std::string& cause) override;
	void message_arrived(mqtt::const_message_ptr msg) override;
	void handle_status(const NodeId& id, const std::string& payload);

	SubscriberConfig cfg_;
	MessageHandler handler_;
	StatusHandler status_handler_;
	collector::Validator validator_;
	mqtt::async_client client_;
	bool started_ = false;
};
