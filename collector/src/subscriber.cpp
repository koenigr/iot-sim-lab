#include "subscriber.hpp"
#include "topic.hpp"

#include <chrono>
#include <iostream>
#include <mqtt/connect_options.h>
#include <thread>
#include <utility>

namespace {
void log_drop(collector::Verdict v, const std::string& topic) {
	std::cerr << "dropped (" << collector::to_string(v) << "): " << topic
	          << '\n';
}
} // namespace

Subscriber::Subscriber(SubscriberConfig cfg, MessageHandler handler)
    : cfg_(std::move(cfg)), handler_(std::move(handler)),
      client_(cfg_.broker_uri, cfg_.client_id) {
	client_.set_callback(*this);
}

Subscriber::~Subscriber() {
	stop();
}

void Subscriber::start() {
	const auto opts = mqtt::connect_options_builder()
	                      .clean_session(true)
	                      .keep_alive_interval(std::chrono::seconds(10))
	                      .automatic_reconnect(std::chrono::seconds(1),
	                                           std::chrono::seconds(30))
	                      .finalize();

	while (true) {
		try {
			client_.connect(opts)->wait();
			started_ = true;
			return;
		} catch (const mqtt::exception& e) {
			std::cerr << "connect failed: " << e.what()
			          << ", retrying in 2 s\n";
			std::this_thread::sleep_for(std::chrono::seconds(2));
		}
	}
}

void Subscriber::stop() {
	if (!started_) {
		return;
	}

	started_ = false;
	try {
		client_.disconnect()->wait();
	} catch (const mqtt::exception& e) {
		std::cerr << "disconnect failed: " << e.what() << '\n';
	}
}

void Subscriber::connected(const std::string& /*cause*/) {
	std::cerr << "connected, subscribing to " << cfg_.filter << '\n';
	client_.subscribe(cfg_.filter, cfg_.qos);
}

void Subscriber::connection_lost(const std::string& cause) {
	std::cerr << "connection lost: " << cause << ", reconnecting\n";
}

void Subscriber::message_arrived(mqtt::const_message_ptr msg) {
	try {
		const auto topic = parse_topic(msg->get_topic());
		if (!topic) {
			validator_.record(collector::Verdict::BadTopic);
			log_drop(collector::Verdict::BadTopic, msg->get_topic());
			return;
		}
		collector::Reading r;
		const auto v = validator_.check(*topic, msg->get_payload_str(),
		                                std::chrono::system_clock::now(), r);
		if (v != collector::Verdict::Ok) {
			log_drop(v, msg->get_topic());
			return;
		}
		handler_(*topic, r);
	} catch (const std::exception& e) {
		std::cerr << "message handling failed: " << e.what() << '\n';
	} catch (...) {
		std::cerr << "message handling failed: unknown error\n";
	}
}
