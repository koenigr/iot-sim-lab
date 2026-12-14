#pragma once
#include <string>

struct PublisherConfig {
	std::string broker_uri = "tcp://localhost:1883";
	std::string site = "lab";
	std::string area = "room1";
	std::string node = "node01";
	std::string sensor = "temp01";
	std::string metric = "temperature";
	std::string unit = "C";
	int qos = 1;
};

[[nodiscard]] inline std::string client_id(const PublisherConfig& c) {
	return c.site + '-' + c.area + '-' + c.node;
}
[[nodiscard]] inline std::string status_topic(const PublisherConfig& c) {
	return c.site + '/' + c.area + '/' + c.node + "/status";
}
[[nodiscard]] inline std::string data_topic(const PublisherConfig& c) {
	return c.site + '/' + c.area + '/' + c.node + '/' + c.sensor + '/' +
	       c.metric;
}
