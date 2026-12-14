#pragma once

#include <cstdint>
#include <sstream>
#include <string>

#include "influx/http_sender.hpp"
#include "subscriber.hpp"

namespace collector {

struct MetricsSnapshot {
	std::uint64_t received = 0;
	std::uint64_t invalid = 0;
	std::uint64_t written = 0;
	std::uint64_t write_errors = 0;
	std::uint64_t dropped = 0;
};

inline MetricsSnapshot collect_metrics(const Subscriber& sub,
                                       const influx::BatchWriter& writer) {
	const auto& val = sub.validator();
	MetricsSnapshot snap;

	for (std::size_t i = 0; i < static_cast<std::size_t>(Verdict::Count_);
	     ++i) {
		const auto verdict = static_cast<Verdict>(i);
		const std::uint64_t c = val.count(verdict);
		snap.received += c;
		if (verdict != Verdict::Ok) {
			snap.invalid += c;
		}
	}

	snap.written = writer.written();
	snap.write_errors = writer.write_errors();
	snap.dropped = writer.dropped();
	return snap;
}

inline std::string render_prometheus(const MetricsSnapshot& m) {
	std::ostringstream out;
	out << "# TYPE collector_messages_received_total counter\n"
	    << "collector_messages_received_total " << m.received << "\n\n"
	    << "# TYPE collector_messages_invalid_total counter\n"
	    << "collector_messages_invalid_total " << m.invalid << "\n\n"
	    << "# TYPE collector_influx_written_total counter\n"
	    << "collector_influx_written_total " << m.written << "\n\n"
	    << "# TYPE collector_influx_write_errors_total counter\n"
	    << "collector_influx_write_errors_total " << m.write_errors << "\n\n"
	    << "# TYPE collector_influx_dropped_total counter\n"
	    << "collector_influx_dropped_total " << m.dropped << '\n';
	return out.str();
}

inline std::string render_status_html(const MetricsSnapshot& m) {
	std::ostringstream out;
	out << "<!doctype html>\n<html lang=\"de\">\n<head>\n"
	    << "<meta charset=\"utf-8\">\n<title>Collector Status</title>\n"
	    << "<style>\n"
	    << "body{font-family:system-ui,sans-serif;margin:2rem;background:#111;"
	       "color:#eee;}\n"
	    << "table{border-collapse:collapse;min-width:340px;}\n"
	    << "th,td{border:1px solid #333;padding:.6rem 1rem;text-align:left;}\n"
	    << "th{background:#1c1c1c;}\n"
	    << "td.val{text-align:right;font-variant-numeric:tabular-nums;}\n"
	    << "</style>\n</head>\n<body>\n"
	    << "<h1>Collector Status</h1>\n<table>\n"
	    << "<tr><th>Empfangen</th><td class=\"val\">" << m.received
	    << "</td></tr>\n"
	    << "<tr><th>Ungültig</th><td class=\"val\">" << m.invalid
	    << "</td></tr>\n"
	    << "<tr><th>Influx geschrieben</th><td class=\"val\">" << m.written
	    << "</td></tr>\n"
	    << "<tr><th>Influx Schreibfehler</th><td class=\"val\">"
	    << m.write_errors << "</td></tr>\n"
	    << "<tr><th>Verworfen (Dropped)</th><td class=\"val\">" << m.dropped
	    << "</td></tr>\n"
	    << "</table>\n</body>\n</html>\n";
	return out.str();
}

} // namespace collector
