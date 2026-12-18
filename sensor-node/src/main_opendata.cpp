#include <charconv>
#include <chrono>
#include <csignal>
#include <iostream>
#include <string>
#include <system_error>
#include <thread>

#include "open_meteo.hpp"
#include "open_meteo_http.hpp"
#include "publisher.hpp"

namespace {
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
volatile std::sig_atomic_t g_stop = 0;
void on_signal(int /*sig*/) {
	g_stop = 1;
}
} // namespace

int main(int argc, char* argv[]) {
	PublisherConfig cfg;
	cfg.area = "freiburg";
	cfg.node = "opendata01";
	std::chrono::seconds interval{600};

	for (int i = 1; i + 1 < argc; i += 2) {
		const std::string k = argv[i];
		const std::string v = argv[i + 1];
		if (k == "--site") {
			cfg.site = v;
		} else if (k == "--area") {
			cfg.area = v;
		} else if (k == "--node") {
			cfg.node = v;
		} else if (k == "--sensor") {
			cfg.sensor = v;
		} else if (k == "--interval") {
			int secs = 0;
			const auto [end, ec] =
			    std::from_chars(v.data(), v.data() + v.size(), secs);
			if (ec != std::errc{} || end != v.data() + v.size() || secs < 60) {
				std::cerr << "--interval: integer >= 60 (seconds) expected\n";
				return 2;
			}
			interval = std::chrono::seconds{secs};
		}
	}

	if (const char* uri = std::getenv("MQTT_URI")) {
		cfg.broker_uri = uri;
	}

	std::signal(SIGINT, on_signal);
	std::signal(SIGTERM, on_signal);

	HttpOpenMeteoSource source;
	try {
		Publisher pub{cfg};
		auto next = std::chrono::steady_clock::now(); // first poll immediately
		while (g_stop == 0) {
			if (std::chrono::steady_clock::now() >= next) {
				next += interval;
				if (const auto obs = source.fetch()) {
					try {
						pub.publish(open_meteo::to_sample(*obs));
					} catch (const std::system_error& e) {
						std::cerr << "publish failed: " << e.what() << '\n';
					}
				}
			}
			// short sleeps: Ctrl-C reacts within 1 s, Paho keepalive runs in
			// its own thread
			std::this_thread::sleep_for(std::chrono::seconds(1));
		}
	} catch (const std::system_error& e) {
		std::cerr << "mqtt error: " << e.what() << '\n';
		return 1;
	}
}
