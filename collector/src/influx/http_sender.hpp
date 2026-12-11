#pragma once

#include <memory>
#include <string>

#include "batch_writer.hpp"

namespace influx {

struct InfluxConfig {
	std::string url, org, bucket, token;
	static InfluxConfig
	from_env(); // INFLUX_URL, INFLUX_ORG, INFLUX_BUCKET, INFLUX_TOKEN
};

class HttpSender : public Sender {
public:
	explicit HttpSender(const InfluxConfig& cfg);
	~HttpSender() override;
	HttpSender(const HttpSender&) = delete;
	HttpSender& operator=(const HttpSender&) = delete;
	HttpSender(HttpSender&&) = delete;
	HttpSender& operator=(HttpSender&&) = delete;
	int post(const std::string& body) override;

private:
	struct Impl;
	std::unique_ptr<Impl> impl_;
};

} // namespace influx
