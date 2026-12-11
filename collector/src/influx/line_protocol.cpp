// line_protocol.cpp
#include "line_protocol.hpp"
#include <cmath>
#include <cstdio>

namespace influx {

std::string escape_tag(std::string_view s) {
	std::string out;
	out.reserve(s.size());
	for (char c : s) {
		if (c == ',' || c == '=' || c == ' ')
			out.push_back('\\');
		out.push_back(c);
	}
	return out;
}

std::optional<std::string> to_line(const Point& p) {
	if (!std::isfinite(p.value) || !std::isfinite(p.avg) ||
	    !std::isfinite(p.ewma))
		return std::nullopt; // line protocol has no NaN/inf

	char fields[160];
	std::snprintf(fields, sizeof fields,
	              "value=%.17g,avg=%.17g,ewma=%.17g,anomaly=%di", p.value,
	              p.avg, p.ewma, p.anomaly ? 1 : 0);

	std::string line =
	    "reading,site=" + escape_tag(p.site) + ",area=" + escape_tag(p.area) +
	    ",node=" + escape_tag(p.node) + ",sensor=" + escape_tag(p.sensor) +
	    ' ' + fields + ' ' + std::to_string(p.ts_ns);
	return line;
}

} // namespace influx
