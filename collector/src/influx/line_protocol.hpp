// line_protocol.hpp
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace influx {

struct StatusPoint {
	std::string site;
	std::string area;
	std::string node;
	bool online = false;
	std::int64_t ts_ns{};
};

struct Point {
	std::string site, area, node, sensor;
	double value{}, avg{}, ewma{};
	bool anomaly{};
	std::int64_t ts_ns{};
};

std::string to_line(const StatusPoint& p);

std::string escape_tag(std::string_view s); // escapes , = space

// nullopt if a field is NaN/inf
std::optional<std::string> to_line(const Point& p);

} // namespace influx
