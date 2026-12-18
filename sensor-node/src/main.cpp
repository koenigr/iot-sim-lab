#include <chrono>
#include <cstdlib>
#include <iostream>
#include <system_error>
#include <thread>

#include "generator.hpp"
#include "publisher.hpp"

int main(int argc, char* argv[]) {
	PublisherConfig cfg;
	for (int i = 1; i + 1 < argc; i += 2) {
		std::string k = argv[i];
		std::string v = argv[i + 1];
		if (k == "--site") {
			cfg.site = v;
		} else if (k == "--area") {
			cfg.area = v;
		} else if (k == "--node") {
			cfg.node = v;
		} else if (k == "--sensor") {
			cfg.sensor = v;
		} else if (k == "--metric") {
			cfg.metric = v;
		} else if (k == "--unit") {
			cfg.unit = v;
		}
	}

	if (const char* uri = std::getenv("MQTT_URI")) {
		cfg.broker_uri = uri;
	}

	Generator gen;
	try {
		Publisher pub{cfg};
		// for (int i = 0; i < 20; ++i) {
		for (;;) {
			pub.publish(gen.next());
			std::this_thread::sleep_for(std::chrono::seconds(1));
		}
	} catch (const std::system_error& e) {
		std::cerr << "mqtt error: " << e.what() << '\n';
		return 1;
	}
}
