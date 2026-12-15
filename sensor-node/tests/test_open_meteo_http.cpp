#include <gtest/gtest.h>
#include <httplib.h>

#include <string>
#include <thread>
#include <utility>

#include "open_meteo_http.hpp"

namespace {

class LocalServer {
public:
	LocalServer(int status, std::string body)
	    : status_(status), body_(std::move(body)) {
		svr_.Get("/v1/forecast",
		         [this](const httplib::Request&, httplib::Response& res) {
			         res.status = status_;
			         res.set_content(body_, "application/json");
		         });
		port_ = svr_.bind_to_any_port("127.0.0.1");
		thread_ = std::thread([this] { svr_.listen_after_bind(); });
		svr_.wait_until_ready();
	}
	~LocalServer() {
		svr_.stop();
		thread_.join();
	}
	LocalServer(const LocalServer&) = delete;
	LocalServer& operator=(const LocalServer&) = delete;
	LocalServer(LocalServer&&) = delete;
	LocalServer& operator=(LocalServer&&) = delete;

	[[nodiscard]] std::string url() const {
		return "http://127.0.0.1:" + std::to_string(port_);
	}

private:
	int status_;
	std::string body_;
	httplib::Server svr_;
	int port_ = 0;
	std::thread thread_;
};

OpenMeteoConfig config_for(const std::string& url) {
	OpenMeteoConfig cfg;
	cfg.base_url = url;
	cfg.timeout = std::chrono::seconds{1};
	return cfg;
}

constexpr const char* kValid =
    R"({"current_units":{"temperature_2m":"\u00B0C"},)"
    R"("current":{"temperature_2m":3.4}})";

} // namespace

TEST(HttpOpenMeteoSource, ReturnsObservation) {
	LocalServer srv(200, kValid);
	HttpOpenMeteoSource src(config_for(srv.url()));
	const auto o = src.fetch();
	ASSERT_TRUE(o.has_value());
	if (o) {
		EXPECT_DOUBLE_EQ(o->value, 3.4);
		EXPECT_EQ(o->unit, "C");
	}
}

TEST(HttpOpenMeteoSource, Http500GivesNullopt) {
	LocalServer srv(500, "oops");
	HttpOpenMeteoSource src(config_for(srv.url()));
	EXPECT_FALSE(src.fetch().has_value());
}

TEST(HttpOpenMeteoSource, GarbageBodyGivesNullopt) {
	LocalServer srv(200, "<html>nope</html>");
	HttpOpenMeteoSource src(config_for(srv.url()));
	EXPECT_FALSE(src.fetch().has_value());
}

TEST(HttpOpenMeteoSource, ConnectionRefusedGivesNullopt) {
	HttpOpenMeteoSource src(config_for("http://127.0.0.1:1"));
	EXPECT_FALSE(src.fetch().has_value());
}
