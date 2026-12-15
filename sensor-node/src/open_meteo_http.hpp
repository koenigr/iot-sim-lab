#pragma once
#include <chrono>
#include <optional>
#include <string>

#include "source.hpp"

struct OpenMeteoConfig {
	std::string base_url =
	    "https://api.open-meteo.com"; // tests use http://127.0.0.1:<port>
	double latitude = 47.9990;        // Freiburg
	double longitude = 7.8421;
	std::chrono::seconds timeout{5};
};

class HttpOpenMeteoSource final : public ObservationSource {
public:
	explicit HttpOpenMeteoSource(OpenMeteoConfig cfg = {});
	[[nodiscard]] std::optional<Observation> fetch() override;

private:
	OpenMeteoConfig cfg_;
};
