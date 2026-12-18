#include "iot/mqtt_transport.hpp"

#include <iostream>
#include <mutex>
#include <utility>
#include <vector>

#include <mqtt/async_client.h>

namespace iot {

namespace {
int to_qos(Reliability r) {
	return r == Reliability::AtLeastOnce ? 1 : 0;
}
std::error_code io_error() {
	return std::make_error_code(std::errc::io_error);
}
} // namespace

struct MqttTransport::Impl : public virtual mqtt::callback {
	explicit Impl(MqttOptions o)
	    : opts(std::move(o)), client(opts.uri, opts.client_id) {
		client.set_callback(*this);
	}

	void connected(const std::string& cause) override {
		try {
			StateHandler sh;
			std::vector<std::pair<std::string, int>> subs;
			{
				std::lock_guard<std::mutex> lk(mu);
				sh = state;
				subs = subscriptions;
			}
			if (sh)
				sh(true, cause);
			for (const auto& [ch, qos] : subs)
				client.subscribe(ch, qos); // not awaited
		} catch (const std::exception& e) {
			std::cerr << "mqtt connected callback failed: " << e.what() << '\n';
		}
	}

	void connection_lost(const std::string& cause) override {
		StateHandler sh;
		{
			std::lock_guard<std::mutex> lk(mu);
			sh = state;
		}
		if (sh)
			sh(false, cause);
	}

	void message_arrived(mqtt::const_message_ptr msg) override {
		MessageHandler h;
		{
			std::lock_guard<std::mutex> lk(mu);
			h = handler;
		}
		if (!h)
			return;
		const auto& p = msg->get_payload();
		h(Message{msg->get_topic(),
		          std::vector<std::uint8_t>(p.begin(), p.end())});
	}

	MqttOptions opts;
	mqtt::async_client client;
	std::mutex mu;
	MessageHandler handler;
	StateHandler state;
	std::vector<std::pair<std::string, int>>
	    subscriptions; // insertion order kept
};

MqttTransport::MqttTransport(MqttOptions opts)
    : impl_(std::make_unique<Impl>(std::move(opts))) {
}
MqttTransport::~MqttTransport() {
	close();
}

std::error_code MqttTransport::connect() {
	try {
		auto b = mqtt::connect_options_builder()
		             .clean_session(true)
		             .keep_alive_interval(impl_->opts.keep_alive)
		             .automatic_reconnect(impl_->opts.reconnect_min,
		                                  impl_->opts.reconnect_max);
		if (const auto& w = impl_->opts.will) {
			b.will(mqtt::message(w->channel, w->payload.data(),
			                     w->payload.size(), to_qos(w->reliability),
			                     w->retain));
		}
		impl_->client.connect(b.finalize())->wait();
		return {};
	} catch (const mqtt::exception& e) {
		std::cerr << "connect failed: " << e.what() << '\n';
		return io_error();
	}
}

std::error_code MqttTransport::send(const Message& msg) {
	try {
		impl_->client
		    .publish(mqtt::make_message(msg.channel, msg.payload.data(),
		                                msg.payload.size(),
		                                to_qos(msg.reliability), msg.retain))
		    ->wait();
		return {};
	} catch (const mqtt::exception&) {
		return io_error();
	}
}

void MqttTransport::set_message_handler(MessageHandler h) {
	std::lock_guard<std::mutex> lk(impl_->mu);
	impl_->handler = std::move(h);
}

void MqttTransport::set_state_handler(StateHandler h) {
	std::lock_guard<std::mutex> lk(impl_->mu);
	impl_->state = std::move(h);
}

std::error_code MqttTransport::subscribe(const std::string& channel,
                                         Reliability r) {
	const int qos = to_qos(r);
	{
		std::lock_guard<std::mutex> lk(impl_->mu);
		impl_->subscriptions.emplace_back(channel, qos);
	}
	if (!impl_->client.is_connected())
		return {}; // connected() callback subscribes
	try {
		impl_->client.subscribe(channel, qos)->wait();
		return {};
	} catch (const mqtt::exception&) {
		return io_error();
	}
}

void MqttTransport::close() noexcept {
	try {
		if (impl_->client.is_connected())
			impl_->client.disconnect()->wait();
	} catch (const mqtt::exception& e) {
		std::cerr << "disconnect failed: " << e.what() << '\n';
	} catch (...) {
	}
}

} // namespace iot
