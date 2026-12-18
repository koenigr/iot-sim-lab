#include "line_protocol.hpp"

#include <cmath>
#include <limits>
#include <locale>
#include <sstream>

namespace influx {

std::string escape_tag(std::string_view s) {
	std::string out;
	out.reserve(s.size());
	for (const char c : s) {
		if (c == '\\' || c == ',' || c == '=' || c == ' ') {
			out.push_back('\\');
		}
		out.push_back(c);
	}
	return out;
}

std::optional<std::string> to_line(const Point& p) {
	if (!std::isfinite(p.value) || !std::isfinite(p.avg) ||
	    !std::isfinite(p.ewma)) {
		return std::nullopt; // line protocol has no NaN/inf
	}

	std::ostringstream out;
	out.imbue(std::locale::classic()); // always '.' as decimal separator
	out.precision(std::numeric_limits<double>::max_digits10);
	out << "reading,site=" << escape_tag(p.site)
	    << ",area=" << escape_tag(p.area) << ",node=" << escape_tag(p.node)
	    << ",sensor=" << escape_tag(p.sensor) << " value=" << p.value
	    << ",avg=" << p.avg << ",ewma=" << p.ewma
	    << ",anomaly=" << (p.anomaly ? 1 : 0) << "i " << p.ts_ns;
	return out.str();
}

std::string to_line(const StatusPoint& p) {
    std::ostringstream out;
    out << "node_status,site=" << escape_tag(p.site)
        << ",area=" << escape_tag(p.area)
        << ",node=" << escape_tag(p.node)
        << " online=" << (p.online ? "1i" : "0i")
        << " " << p.ts_ns;

    return out.str();
}

} // namespace influx
