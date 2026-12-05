#include "validator.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <unordered_map>

#include <nlohmann/json.hpp>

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
	using nlohmann::json;
	const auto j = json::parse(payload, nullptr, false); // no exceptions
	if (!j.is_object()) {
		return Verdict::BadSchema;
	}

	const auto get = [&](const char* k) -> const json* {
		const auto it = j.find(k);
		return it == j.end() ? nullptr : &*it;
	};
	const json* v = get("v");
	const json* ts = get("ts");
	const json* val = get("value");
	const json* unit = get("unit");
	const json* seq = get("seq");
	if (v == nullptr || ts == nullptr || val == nullptr || unit == nullptr ||
	    seq == nullptr) {
		return Verdict::BadSchema;
	}
	if (!v->is_number_integer() || v->get<int>() != 1) {
		return Verdict::BadSchema;
	}
	if (!ts->is_number_integer() || !seq->is_number_unsigned() ||
	    !val->is_number() || !unit->is_string()) {
		return Verdict::BadSchema;
	}

	const auto lim = kLimits.find(t.metric);
	if (lim == kLimits.end()) {
		return Verdict::BadSchema; // unknown metric
	}
	if (unit->get<std::string>() != lim->second.unit) {
		return Verdict::BadSchema;
	}

	const double value = val->get<double>();
	if (!std::isfinite(value) || value < lim->second.min ||
	    value > lim->second.max) {
		return Verdict::OutOfRange;
	}

	const std::int64_t ts_ms = ts->get<std::int64_t>();
	const auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
	                        now.time_since_epoch())
	                        .count();
	if (std::llabs(now_ms - ts_ms) > kTsToleranceMs) {
		return Verdict::BadTimestamp;
	}

	const std::uint64_t s = seq->get<std::uint64_t>();
	const std::string key =
	    t.site + '/' + t.area + '/' + t.node + '/' + t.sensor + '/' + t.metric;
	const auto it = last_seq_.find(key);
	if (it == last_seq_.end()) {
		last_seq_.emplace(key, s);
	} else if (s == it->second) {
		return Verdict::Duplicate;
	} else if (s < it->second) {
		if (s > kRestartMaxSeq) {
			return Verdict::OutOfOrder;
		}
		++restarts_;
		it->second = s;
	} else {
		it->second = s;
	}

	out = Reading{.seq = s,
	              .ts_ms = ts_ms,
	              .value = value,
	              .unit = unit->get<std::string>(),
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
