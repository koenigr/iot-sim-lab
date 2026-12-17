// collector/src/influx/http_sender.cpp
#include "http_sender.hpp"

#include <httplib.h>

#include <cctype>
#include <cstdlib>
#include <stdexcept>
#include <string_view>

namespace influx {
namespace {

std::string url_encode(std::string_view s) {
	static constexpr std::string_view hex = "0123456789ABCDEF";
	std::string out;
	for (const unsigned char c : s) {
		if (std::isalnum(c) != 0 || c == '-' || c == '_' || c == '.' ||
		    c == '~') {
			out.push_back(static_cast<char>(c));
		} else {
			out.push_back('%');
			out.push_back(hex[static_cast<std::size_t>(c >> 4U)]);
			out.push_back(hex[static_cast<std::size_t>(c & 0xFU)]);
		}
	}
	return out;
}

std::string require_env(const char* name) {
	const char* v = std::getenv(name);
	if (v == nullptr || *v == '\0') {
		throw std::runtime_error(std::string(name) + " not set");
	}
	return v;
}

} // namespace

InfluxConfig InfluxConfig::from_env() {
	return {require_env("INFLUX_URL"), require_env("INFLUX_ORG"),
	        require_env("INFLUX_BUCKET"), require_env("INFLUX_TOKEN")};
}

struct HttpSender::Impl {
	httplib::Client cli;
	httplib::Headers headers;
	std::string path;

	explicit Impl(const InfluxConfig& c) : cli(c.url) {
		cli.set_connection_timeout(2);
		cli.set_read_timeout(5);
		headers = {{"Authorization", "Token " + c.token}};
		path = "/api/v2/write?org=" + url_encode(c.org) +
		       "&bucket=" + url_encode(c.bucket) + "&precision=ns";
	}
};

HttpSender::HttpSender(const InfluxConfig& cfg)
    : impl_(std::make_unique<Impl>(cfg)) {
}
HttpSender::~HttpSender() = default;

int HttpSender::post(const std::string& body) {
	auto r = impl_->cli.Post(impl_->path, impl_->headers, body,
	                         "text/plain; charset=utf-8");
	return r ? r->status : 0; // 0 = network error
}

} // namespace influx
