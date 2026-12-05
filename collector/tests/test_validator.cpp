#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <string>

#include "validator.hpp"

using namespace collector;
using namespace std::chrono;

namespace {

constexpr std::int64_t kNowMs = 1'700'000'000'000;
constexpr std::int64_t kTol = std::uint64_t{5} * 60 * 1000;
const auto kNow = system_clock::time_point{milliseconds{kNowMs}};
const Topic kTopic{"lab", "room1", "node01", "temp01", "temperature"};

std::string payload(std::uint64_t seq, double value = 21.5,
                    std::int64_t ts = kNowMs, const char* unit = "C",
                    int v = 1) {
	return R"({"v":)" + std::to_string(v) + R"(,"ts":)" + std::to_string(ts) +
	       R"(,"value":)" + std::to_string(value) + R"(,"unit":")" + unit +
	       R"(","seq":)" + std::to_string(seq) + "}";
}

Verdict run(Validator& val, const std::string& p, const Topic& t = kTopic) {
	Reading r{};
	return val.check(t, p, kNow, r);
}

} // namespace

TEST(Validator, AcceptsValidMessage) {
	Validator val;
	Reading r{};
	EXPECT_EQ(val.check(kTopic, payload(7, 21.5), kNow, r), Verdict::Ok);
	EXPECT_EQ(r.seq, 7U);
	EXPECT_EQ(r.ts_ms, kNowMs);
	EXPECT_DOUBLE_EQ(r.value, 21.5);
	EXPECT_EQ(r.unit, "C");
	EXPECT_EQ(val.count(Verdict::Ok), 1U);
}

TEST(Validator, KeepsSourceAndIngestTime) {
	Validator val;
	Reading r{};
	EXPECT_EQ(val.check(kTopic, payload(1, 21.5, kNowMs - 1500), kNow, r),
	          Verdict::Ok);
	EXPECT_EQ(r.ts_ms, kNowMs - 1500);
	EXPECT_EQ(r.ingest_ms, kNowMs);
}

TEST(Validator, RejectsBadSchema) {
	Validator val;
	EXPECT_EQ(run(val, R"({"v":1,"ts":1,"value":1.0,"unit":"C"})"),
	          Verdict::BadSchema); // missing seq
	EXPECT_EQ(
	    run(val,
	        R"({"v":1,"ts":1700000000000,"value":"x","unit":"C","seq":1})"),
	    Verdict::BadSchema); // value is a string
	EXPECT_EQ(
	    run(val,
	        R"({"v":1,"ts":1700000000000,"value":1.0,"unit":"C","seq":-1})"),
	    Verdict::BadSchema); // negative seq
	EXPECT_EQ(run(val, payload(1, 21.5, kNowMs, "C", 2)),
	          Verdict::BadSchema); // v != 1
	EXPECT_EQ(run(val, payload(1, 21.5, kNowMs, "F")),
	          Verdict::BadSchema); // wrong unit
	Topic other = kTopic;
	other.metric = "pressure";
	EXPECT_EQ(run(val, payload(1), other),
	          Verdict::BadSchema); // unknown metric
}

TEST(Validator, SurvivesGarbagePayloads) {
	Validator val;
	EXPECT_EQ(run(val, ""), Verdict::BadSchema);
	EXPECT_EQ(run(val, "not json"), Verdict::BadSchema);
	EXPECT_EQ(run(val, "[1,2,3]"), Verdict::BadSchema);
	EXPECT_EQ(run(val, std::string("\x00\xff\x01", 3)), Verdict::BadSchema);
	EXPECT_EQ(run(val, std::string(1 << 20, '{')), Verdict::BadSchema);
	EXPECT_EQ(val.count(Verdict::BadSchema), 5U);
}

TEST(Validator, RejectsOutOfRangeValue) {
	Validator val;
	EXPECT_EQ(run(val, payload(1, 200.0)), Verdict::OutOfRange);
	EXPECT_EQ(run(val, payload(2, -100.0)), Verdict::OutOfRange);
}

TEST(Validator, ChecksTimestampWindow) {
	Validator val;
	EXPECT_EQ(run(val, payload(1, 21.5, kNowMs + kTol + 1)),
	          Verdict::BadTimestamp);
	EXPECT_EQ(run(val, payload(2, 21.5, kNowMs - kTol - 1)),
	          Verdict::BadTimestamp);
	EXPECT_EQ(run(val, payload(3, 21.5, kNowMs - kTol)),
	          Verdict::Ok); // boundary
}

TEST(Validator, DetectsDuplicate) {
	Validator val;
	EXPECT_EQ(run(val, payload(5)), Verdict::Ok);
	EXPECT_EQ(run(val, payload(5)), Verdict::Duplicate);
}

TEST(Validator, DetectsOutOfOrder) {
	Validator val;
	EXPECT_EQ(run(val, payload(10)), Verdict::Ok);
	EXPECT_EQ(run(val, payload(5)), Verdict::OutOfOrder);
}

TEST(Validator, AcceptsGaps) {
	Validator val;
	EXPECT_EQ(run(val, payload(1)), Verdict::Ok);
	EXPECT_EQ(run(val, payload(5)), Verdict::Ok);
}

TEST(Validator, TreatsDropToSmallSeqAsRestart) {
	Validator val;
	EXPECT_EQ(run(val, payload(100)), Verdict::Ok);
	EXPECT_EQ(run(val, payload(0)), Verdict::Ok); // node restarted
	EXPECT_EQ(run(val, payload(1)), Verdict::Ok);
	EXPECT_NE(val.summary().find("restarts=1"), std::string::npos);
}

TEST(Validator, RejectedMessageDoesNotAdvanceSeq) {
	Validator val;
	EXPECT_EQ(run(val, payload(5, 200.0)), Verdict::OutOfRange);
	EXPECT_EQ(run(val, payload(5)), Verdict::Ok); // not a duplicate
}

TEST(Validator, TracksStreamsIndependently) {
	Validator val;
	Topic other = kTopic;
	other.sensor = "temp02";
	EXPECT_EQ(run(val, payload(3)), Verdict::Ok);
	EXPECT_EQ(run(val, payload(3), other), Verdict::Ok);
}

TEST(Validator, CountsAndSummarisesVerdicts) {
	Validator val;
	run(val, payload(1));
	run(val, payload(1));
	run(val, "garbage");
	EXPECT_EQ(val.count(Verdict::Ok), 1U);
	EXPECT_EQ(val.count(Verdict::Duplicate), 1U);
	EXPECT_EQ(val.count(Verdict::BadSchema), 1U);
	const auto s = val.summary();
	EXPECT_NE(s.find("ok=1"), std::string::npos);
	EXPECT_NE(s.find("duplicate=1"), std::string::npos);
	EXPECT_NE(s.find("bad_schema=1"), std::string::npos);
}
