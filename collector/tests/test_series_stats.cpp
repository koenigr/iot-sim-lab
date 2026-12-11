#include <gtest/gtest.h>

#include <cstdint>

#include "series_stats.hpp"

using namespace collector;

namespace {

const Topic kTopic{"lab", "room1", "node01", "temp01", "temperature"};

Reading reading(double value, std::int64_t ts = 1000,
                std::int64_t ingest = 1500) {
	Reading r{};
	r.ts_ms = ts;
	r.ingest_ms = ingest;
	r.value = value;
	r.unit = "C";
	return r;
}

} // namespace

TEST(SeriesStats, FirstReadingEqualsValue) {
	SeriesStats st;
	const auto res = st.update(kTopic, reading(20.0));
	EXPECT_DOUBLE_EQ(res.ma, 20.0);
	EXPECT_DOUBLE_EQ(res.ewma, 20.0);
}

TEST(SeriesStats, SecondReadingUsesHistory) {
	SeriesStats st;
	st.update(kTopic, reading(20.0));
	const auto res = st.update(kTopic, reading(22.0));
	EXPECT_DOUBLE_EQ(res.ma, 21.0);
	EXPECT_DOUBLE_EQ(res.ewma, 20.4); // 0.2 * 22 + 0.8 * 20
}

TEST(SeriesStats, SeriesAreIndependent) {
	SeriesStats st;
	Topic other = kTopic;
	other.sensor = "temp02";
	st.update(kTopic, reading(20.0));
	const auto res = st.update(other, reading(30.0));
	EXPECT_DOUBLE_EQ(res.ma, 30.0);
	EXPECT_DOUBLE_EQ(res.ewma, 30.0);
}

TEST(SeriesStats, KeepsKeyAndTimes) {
	SeriesStats st;
	const auto res = st.update(kTopic, reading(20.0, 1000, 1500));
	EXPECT_EQ(res.key, "lab/room1/node01/temp01/temperature");
	EXPECT_EQ(res.ts_ms, 1000);
	EXPECT_EQ(res.ingest_ms, 1500);
	EXPECT_DOUBLE_EQ(res.value, 20.0);
}
