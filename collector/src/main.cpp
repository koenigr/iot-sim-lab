#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <thread>

#include "subscriber.hpp"

namespace {
volatile std::sig_atomic_t g_stop = 0;
void on_signal(int /*sig*/) {
	g_stop = 1;
}
} // namespace

int main() {
	SubscriberConfig cfg;
	if (const char* uri = std::getenv("MQTT_URI")) {
		cfg.broker_uri = uri;
	}

	Subscriber sub(cfg, [](const Topic& t, const std::string& payload) {
		std::cout << t.site << '/' << t.area << '/' << t.node << '/' << t.sensor
		          << '/' << t.metric << ' ' << payload << '\n';
	});

	std::signal(SIGINT, on_signal);
	std::signal(SIGTERM, on_signal);

	sub.start();
	while (g_stop == 0) {
		std::this_thread::sleep_for(std::chrono::milliseconds(200));
	}
	sub.stop();
	return 0;
}
