#include "validator.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <unordered_map>

#include <iot/payload.hpp>

namespace collector {

namespace {

constexpr std::uint64_t kRestartMaxSeq = 3;

struct Limits {
	double min, max;
	const char* unit;
};

// Adjust to your real metric names and units from the generator.
const std::unordered_map<std::string_view, Limits> kLimits = {
    {"temperature", {-40.0, 125.0, "C"}},
    {"percent", {0.0, 100.0, "%"}},
};
} // namespace

const char* to_string(Verdict v) {
	switch (v) {
		case Verdict::Ok:
			return "ok";
		case Verdict::BadTopic:
			return "bad_topic";
		case Verdict::BadSchema:
			return "bad_schema";
		case Verdict::OutOfRange:
			return "out_of_range";
		case Verdict::BadTimestamp:
			return "bad_timestamp";
		case Verdict::Duplicate:
			return "duplicate";
		case Verdict::OutOfOrder:
			return "out_of_order";
		default:
			return "?";
	}
}

Verdict Validator::check(const Topic& t, std::string_view payload,
                         std::chrono::system_clock::time_point now,
                         Reading& out) {
	const auto v = validate(t, payload, now, out);
	record(v);
	return v;
}

Verdict Validator::validate(const Topic& t, std::string_view payload,
                            std::chrono::system_clock::time_point now,
                            Reading& out) {
	const auto p = iot::parse_payload(payload);
	if (!p) {
		return Verdict::BadSchema;
	}

	const auto lim = kLimits.find(t.metric);
	if (lim == kLimits.end()) {
		return Verdict::BadSchema; // unknown metric
	}
	if (p->unit != lim->second.unit) {
		return Verdict::BadSchema;
	}

	if (!std::isfinite(p->value) || p->value < lim->second.min ||
	    p->value > lim->second.max) {
		return Verdict::OutOfRange;
	}

	const auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
	                        now.time_since_epoch())
	                        .count();
	if (std::llabs(now_ms - p->ts_ms) > kTsToleranceMs) {
		return Verdict::BadTimestamp;
	}

	const std::string key =
	    t.site + '/' + t.area + '/' + t.node + '/' + t.sensor + '/' + t.metric;
	const auto it = last_seq_.find(key);
	if (it == last_seq_.end()) {
		last_seq_.emplace(key, p->seq);
	} else if (p->seq == it->second) {
		return Verdict::Duplicate;
	} else if (p->seq < it->second) {
		if (p->seq > kRestartMaxSeq) {
			return Verdict::OutOfOrder;
		}
		++restarts_;
		it->second = p->seq;
	} else {
		it->second = p->seq;
	}

	out = Reading{.seq = p->seq,
	              .ts_ms = p->ts_ms,
	              .value = p->value,
	              .unit = p->unit,
	              .ingest_ms = now_ms};
	return Verdict::Ok;
}

std::string Validator::summary() const {
	std::string s;
	for (std::size_t i = 0; i < counters_.size(); ++i) {
		s += std::string(to_string(static_cast<Verdict>(i))) + '=' +
		     std::to_string(counters_[i].load()) + ' ';
	}
	return s + "restarts=" + std::to_string(restarts_.load());
}

} // namespace collector
