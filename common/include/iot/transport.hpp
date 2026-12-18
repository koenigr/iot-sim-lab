#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <system_error>
#include <vector>

namespace iot {

enum class Reliability {
	BestEffort,
	AtLeastOnce
}; // MQTT QoS 0/1, CoAP NON/CON

// `channel` is an opaque logical address (MQTT topic, CoAP path, Modbus block).
// `retain`: last value is kept for late joiners; adapters that can't do this
// ignore it.
struct Message {
	std::string channel;
	std::vector<std::uint8_t> payload;
	Reliability reliability = Reliability::BestEffort;
	bool retain = false;
};

class ITransport {
public:
	using MessageHandler = std::function<void(const Message&)>;
	using StateHandler =
	    std::function<void(bool connected, const std::string& cause)>;

	virtual ~ITransport() = default;
	ITransport() = default;
	ITransport(const ITransport&) = delete;
	ITransport& operator=(const ITransport&) = delete;

	virtual std::error_code connect() = 0;
	virtual std::error_code send(const Message& msg) = 0;
	virtual void set_message_handler(MessageHandler handler) = 0;
	// Fired on (re)connect and on connection loss. Set before connect().
	virtual void set_state_handler(StateHandler handler) = 0;
	// May be called before connect(); subscriptions are (re)applied on every
	// (re)connect.
	virtual std::error_code
	subscribe(const std::string& channel,
	          Reliability r = Reliability::BestEffort) = 0;
	virtual void close() noexcept = 0;
};

} // namespace iot
