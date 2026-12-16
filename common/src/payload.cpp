#include "iot/payload.hpp"

#include <iomanip>
#include <sstream>

#include <nlohmann/json.hpp>

namespace iot {

std::string to_json(const Payload& payload) {
	std::ostringstream os;
	os << R"({"v":)" << PAYLOAD_VERSION << R"(,"ts":)" << payload.ts_ms
	   << R"(,"value":)" << std::fixed << std::setprecision(2) << payload.value
	   << R"(,"unit":")" << payload.unit << R"(","seq":)" << payload.seq << '}';
	return os.str();
}

std::optional<Payload> parse_payload(std::string_view json) {
	const auto doc =
	    nlohmann::json::parse(json, nullptr, false); // no exceptions
	if (!doc.is_object() || !doc.contains("v") || !doc.contains("ts") ||
	    !doc.contains("value") || !doc.contains("unit") ||
	    !doc.contains("seq")) {
		return std::nullopt;
	}
	if (!doc["v"].is_number_integer() || doc["v"] != PAYLOAD_VERSION ||
	    !doc["ts"].is_number_integer() || !doc["value"].is_number() ||
	    !doc["unit"].is_string() || !doc["seq"].is_number_unsigned()) {
		return std::nullopt;
	}
	return Payload{doc["ts"].get<std::int64_t>(), doc["value"].get<double>(),
	               doc["unit"].get<std::string>(),
	               doc["seq"].get<std::uint64_t>()};
}

} // namespace iot
