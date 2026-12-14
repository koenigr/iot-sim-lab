#pragma once

#include "generator.hpp"
#include "publisher-config.hpp"

#include <cstdint>
#include <mqtt/client.h>
#include <string>

class Publisher {
public:
	explicit Publisher(PublisherConfig cfg);
	~Publisher();
	Publisher(const Publisher&) = delete;
	Publisher& operator=(const Publisher&) = delete;
	Publisher(Publisher&&) = delete;
	Publisher& operator=(Publisher&&) = delete;

	void publish(const Sample& s);

private:
	std::string status_topic() const;
	std::string data_topic() const;

	PublisherConfig cfg_;
	mqtt::client client_;
	std::uint64_t seq_ = 0;
};
