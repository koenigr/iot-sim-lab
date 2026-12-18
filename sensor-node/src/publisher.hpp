#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "iot/transport.hpp"
#include "publisher-config.hpp"
#include "sample.hpp"

class Publisher {
public:
	explicit Publisher(PublisherConfig cfg);
	Publisher(PublisherConfig cfg, std::unique_ptr<iot::ITransport> transport);
	~Publisher();
	Publisher(const Publisher&) = delete;
	Publisher& operator=(const Publisher&) = delete;
	Publisher(Publisher&&) = delete;
	Publisher& operator=(Publisher&&) = delete;

	void publish(const Sample& s);

private:
	PublisherConfig cfg_;
	std::unique_ptr<iot::ITransport> transport_;
	std::uint64_t seq_ = 0;
};
