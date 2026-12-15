#include "open_meteo.hpp"

#include <string>

#include <nlohmann/json.hpp>

namespace open_meteo {

std::optional<Observation> parse(std::string_view body) {
	using nlohmann::json;
	const auto j = json::parse(body, nullptr, false); // no exceptions
	if (!j.is_object()) {
		return std::nullopt;
	}
	const auto cur = j.find("current");
	const auto units = j.find("current_units");
	if (cur == j.end() || units == j.end() || !cur->is_object() ||
	    !units->is_object()) {
		return std::nullopt;
	}
	const auto val = cur->find("temperature_2m");
	const auto unit = units->find("temperature_2m");
	if (val == cur->end() || !val->is_number() || unit == units->end() ||
	    !unit->is_string()) {
		return std::nullopt;
	}
	if (unit->get<std::string>() != "\u00B0C") {
		return std::nullopt;
	}
	return Observation{.value = val->get<double>(), .unit = "C"};
}

Sample to_sample(const Observation& o) {
	return Sample{.timestamp = 0,
	              .value = o.value,
	              .truth = o.value,
	              .is_anomaly = false};
}

} // namespace open_meteo
