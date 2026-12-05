#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>

#include "topic.hpp"

namespace collector {

// Times: `ts_ms` is the source time (sample time set by the sensor node),
// `ingest_ms` is the collector time when the message arrived. Both are Unix
// epoch milliseconds from system_clock, so they are comparable (latency,
// clock skew). `ingest_ms` is read once per message by the caller and passed
// to Validator::check; the same value is used for the +-5 min check.
struct Reading {
	std::uint64_t seq = 0;
	std::int64_t ts_ms = 0;
	double value = 0.0;
	std::string unit;
	std::int64_t ingest_ms = 0;
};

enum class Verdict : std::uint8_t {
	Ok,
	BadTopic,
	BadSchema,
	OutOfRange,
	BadTimestamp,
	Duplicate,
	OutOfOrder,
	Count_,
};

const char* to_string(Verdict v);

class Validator {
public:
	Verdict check(const Topic& t, std::string_view payload,
	              std::chrono::system_clock::time_point now, Reading& out);
	void record(Verdict v) {
		++counters_[static_cast<std::size_t>(v)];
	}
	std::uint64_t count(Verdict v) const {
		return counters_[static_cast<std::size_t>(v)];
	}

	std::string summary() const;

private:
	Verdict validate(const Topic& t, std::string_view payload,
	                 std::chrono::system_clock::time_point now, Reading& out);
	std::array<std::atomic<uint64_t>, static_cast<std::size_t>(Verdict::Count_)>
	    counters_{};
	std::unordered_map<std::string, uint64_t> last_seq_;
	std::atomic<std::uint64_t> restarts_{0};
	static constexpr std::int64_t kTsToleranceMs = std::int64_t{5} * 60 * 1000;
};

} // namespace collector
