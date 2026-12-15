#include "open_meteo_http.hpp"

#include <httplib.h>

#include <iostream>
#include <string>
#include <utility>

#include "open_meteo.hpp"

HttpOpenMeteoSource::HttpOpenMeteoSource(OpenMeteoConfig cfg)
    : cfg_(std::move(cfg)) {
}

std::optional<Observation> HttpOpenMeteoSource::fetch() {
	httplib::Client cli(cfg_.base_url);
	cli.set_connection_timeout(cfg_.timeout);
	cli.set_read_timeout(cfg_.timeout);
	cli.set_write_timeout(cfg_.timeout);

	const std::string path =
	    "/v1/forecast?latitude=" + std::to_string(cfg_.latitude) +
	    "&longitude=" + std::to_string(cfg_.longitude) +
	    "&current=temperature_2m";

	const auto res = cli.Get(path);
	if (!res) {
		std::cerr << "open-meteo: request failed: "
		          << httplib::to_string(res.error()) << '\n';
		return std::nullopt;
	}
	if (res->status != 200) {
		std::cerr << "open-meteo: HTTP " << res->status << '\n';
		return std::nullopt;
	}
	auto obs = open_meteo::parse(res->body);
	if (!obs) {
		std::cerr << "open-meteo: unexpected response\n";
	}
	return obs;
}
