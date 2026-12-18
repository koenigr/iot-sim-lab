#include "publisher.hpp"
#include "iot/mqtt_transport.hpp"
#include "iot/payload.hpp"
#include "publisher-config.hpp"

#include <chrono>
#include <iostream>
#include <system_error>

namespace {
iot::Reliability rel(int qos) {
	return qos > 0 ? iot::Reliability::AtLeastOnce
	               : iot::Reliability::BestEffort;
}
iot::Message text(std::string ch, const std::string& s, iot::Reliability r,
                  bool retain) {
	return {std::move(ch), {s.begin(), s.end()}, r, retain};
}
std::unique_ptr<iot::ITransport> make_mqtt(const PublisherConfig& c) {
	iot::MqttOptions o;
	o.uri = c.broker_uri;
	o.client_id = c.site + '-' + c.area + '-' + c.node;
	o.will = text(status_topic(c), "offline", rel(c.qos), true);
	return std::make_unique<iot::MqttTransport>(std::move(o));
}
} // namespace

Publisher::Publisher(PublisherConfig cfg) : Publisher(cfg, make_mqtt(cfg)) {
}

Publisher::Publisher(PublisherConfig cfg,
                     std::unique_ptr<iot::ITransport> transport)
    : cfg_(std::move(cfg)), transport_(std::move(transport)) {
	if (const auto ec = transport_->connect()) {
		throw std::system_error(ec, "transport connect failed");
	}
	if (const auto ec = transport_->send(
	        text(status_topic(cfg_), "online", rel(cfg_.qos), true))) {
		throw std::system_error(ec, "status publish failed");
	}
}

Publisher::~Publisher() {
	// LWT only fires on unclean disconnect, so say goodbye explicitly
	if (const auto ec = transport_->send(
	        text(status_topic(cfg_), "offline", rel(cfg_.qos), true))) {
		std::cerr << "mqtt shutdown error: " << ec.message() << '\n';
	}
	transport_->close();
}

void Publisher::publish(const Sample& s) {
	const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
	                     std::chrono::system_clock::now().time_since_epoch())
	                     .count();
	const iot::Payload payload{now, s.value, cfg_.unit, seq_++};
	const auto json = iot::to_json(payload);
	if (const auto ec = transport_->send({data_topic(cfg_),
	                                      {json.begin(), json.end()},
	                                      rel(cfg_.qos),
	                                      false})) {
		throw std::system_error(ec, "publish failed");
	}
}
