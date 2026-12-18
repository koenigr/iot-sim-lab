#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <system_error>

namespace iot {

// Protocol-neutral message. `channel` is an opaque logical address:
// adapters map it to an MQTT topic, a CoAP URI path or a Modbus register block.
struct Message {
	std::string channel;
	std::span<const std::byte> payload;
};

class ITransport {
public:
	using MessageHandler = std::function<void(const Message&)>;

	virtual ~ITransport() = default;

	ITransport() = default;
	ITransport(const ITransport&) = delete;
	ITransport& operator=(const ITransport&) = delete;

	// Establish the connection. Blocks until connected or failed.
	virtual std::error_code connect() = 0;

	// Send one message. Delivery semantics are the adapter's concern.
	virtual std::error_code send(const Message& msg) = 0;

	// Receive: incoming messages are pushed to the handler.
	// Must be set before connect(). May be called from the transport's own
	// thread.
	virtual void set_message_handler(MessageHandler handler) = 0;

	// Declare interest in a channel (needed by MQTT; CoAP observe; Modbus
	// polling).
	virtual std::error_code subscribe(const std::string& channel) = 0;

	// Disconnect and release resources. Idempotent.
	virtual void close() noexcept = 0;
};

} // namespace iot
