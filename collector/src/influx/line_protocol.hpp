// line_protocol.hpp
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace influx {

struct Point {
	std::string site, area, node, sensor;
	double value{}, avg{}, ewma{};
	bool anomaly{};
	std::int64_t ts_ns{};
};

std::string escape_tag(std::string_view s); // escapes , = space
std::optional<std::string>
to_line(const Point& p); // nullopt if a field is NaN/inf

} // namespace influx
