#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <string>

#include "iot/transport.hpp"

namespace iot {

struct MqttOptions {
	std::string uri = "tcp://localhost:1883";
	std::string client_id;
	std::chrono::seconds keep_alive{10};
	std::chrono::seconds reconnect_min{1};
	std::chrono::seconds reconnect_max{
	    60};                     // paho default for automatic_reconnect(true)
	std::optional<Message> will; // Last Will
};

class MqttTransport final : public ITransport {
public:
	explicit MqttTransport(MqttOptions opts);
	~MqttTransport() override;

	std::error_code connect() override;
	std::error_code send(const Message& msg) override;
	void set_message_handler(MessageHandler h) override;
	void set_state_handler(StateHandler h) override;
	std::error_code subscribe(const std::string& channel,
	                          Reliability r) override;
	void close() noexcept override;

private:
	struct Impl;
	std::unique_ptr<Impl> impl_;
};

} // namespace iot
