#include "subscriber.hpp"
#include "iot/mqtt_transport.hpp"
#include "topic.hpp"

#include <chrono>
#include <iostream>
#include <thread>
#include <utility>

namespace {
void log_drop(collector::Verdict v, const std::string& topic) {
	std::cerr << "dropped (" << collector::to_string(v) << "): " << topic
	          << '\n';
}
iot::Reliability rel(int qos) {
	return qos > 0 ? iot::Reliability::AtLeastOnce
	               : iot::Reliability::BestEffort;
}
std::unique_ptr<iot::ITransport> make_mqtt(const SubscriberConfig& c) {
	iot::MqttOptions o;
	o.uri = c.broker_uri;
	o.client_id = c.client_id;
	o.reconnect_max = std::chrono::seconds(30);
	return std::make_unique<iot::MqttTransport>(std::move(o));
}
} // namespace

Subscriber::Subscriber(SubscriberConfig cfg, MessageHandler handler,
                       StatusHandler status_handler)
    : Subscriber(cfg, std::move(handler), std::move(status_handler),
                 make_mqtt(cfg)) {
}

Subscriber::Subscriber(SubscriberConfig cfg, MessageHandler handler,
                       StatusHandler status_handler,
                       std::unique_ptr<iot::ITransport> transport)
    : cfg_(std::move(cfg)), handler_(std::move(handler)),
      status_handler_(std::move(status_handler)),
      transport_(std::move(transport)) {
	transport_->set_message_handler(
	    [this](const iot::Message& m) { on_message(m); });
	transport_->set_state_handler([this](bool up, const std::string& cause) {
		if (up) {
			std::cerr << "connected, subscribing to " << cfg_.filter << " and "
			          << cfg_.status_filter << '\n';
		} else {
			std::cerr << "connection lost: " << cause << ", reconnecting\n";
		}
	});
	transport_->subscribe(cfg_.filter, rel(cfg_.qos));
	transport_->subscribe(cfg_.status_filter, rel(cfg_.status_qos));
}

Subscriber::~Subscriber() {
	stop();
}

void Subscriber::start() {
	while (transport_->connect()) {
		std::cerr << "retrying in 2 s\n";
		std::this_thread::sleep_for(std::chrono::seconds(2));
	}
	started_ = true;
}

void Subscriber::stop() {
	if (!started_) {
		return;
	}
	started_ = false;
	transport_->close();
}

void Subscriber::on_message(const iot::Message& msg) {
	try {
		const std::string payload(msg.payload.begin(), msg.payload.end());
		if (const auto node = parse_status_topic(msg.channel)) {
			handle_status(*node, payload);
			return;
		}
		const auto topic = parse_topic(msg.channel);
		if (!topic) {
			validator_.record(collector::Verdict::BadTopic);
			log_drop(collector::Verdict::BadTopic, msg.channel);
			return;
		}
		collector::Reading r;
		const auto v = validator_.check(*topic, payload,
		                                std::chrono::system_clock::now(), r);
		if (v != collector::Verdict::Ok) {
			log_drop(v, msg.channel);
			return;
		}
		handler_(*topic, r);
	} catch (const std::exception& e) {
		std::cerr << "message handling failed: " << e.what() << '\n';
	} catch (...) {
		std::cerr << "message handling failed: unknown error\n";
	}
}

void Subscriber::handle_status(const NodeId& id, const std::string& payload) {
	NodeState state = NodeState::Offline;
	if (payload == "online") {
		state = NodeState::Online;
	} else if (payload == "offline") {
		state = NodeState::Offline;
	} else {
		std::cerr << "dropped (bad status payload): " << id.site << '/'
		          << id.area << '/' << id.node << '\n';
		return;
	}
	std::cerr << "node " << id.site << '/' << id.area << '/' << id.node << ' '
	          << payload << '\n';
	if (status_handler_) {
		const auto timestamp = std::chrono::system_clock::now();
		status_handler_(id, state, timestamp);
	}
}
