#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>

#include "series_stats.hpp"

using namespace collector;

namespace {

const Topic kTopic{"lab", "room1", "node01", "temp01", "temperature"};

Reading reading(double value) {
	Reading r{};
	r.ts_ms = 1000;
	r.ingest_ms = 1500;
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
	const auto res = st.update(kTopic, reading(20.0));
	EXPECT_EQ(res.key, "lab/room1/node01/temp01/temperature");
	EXPECT_EQ(res.ts_ms, 1000);
	EXPECT_EQ(res.ingest_ms, 1500);
	EXPECT_DOUBLE_EQ(res.value, 20.0);
}

namespace {
// Alternating 19/21: mean 20, stddev 1, so 30 is far outside 3 sigma.
void warm_up(SeriesStats& st, const Topic& t) {
	for (int i = 0; i < 10; ++i) {
		st.update(t, reading(i % 2 == 0 ? 19.0 : 21.0));
	}
}
} // namespace

TEST(SeriesStats, WarmUpIsNotFlagged) {
	SeriesStats st;
	for (int i = 0; i < 10; ++i) {
		EXPECT_FALSE(
		    st.update(kTopic, reading(i % 2 == 0 ? 19.0 : 21.0)).anomaly);
	}
}

TEST(SeriesStats, SpikeIsFlagged) {
	SeriesStats st;
	warm_up(st, kTopic);
	EXPECT_TRUE(st.update(kTopic, reading(30.0)).anomaly);
}

TEST(SeriesStats, HighThresholdDoesNotFlag) {
	SeriesStats st(100.0);
	warm_up(st, kTopic);
	EXPECT_FALSE(st.update(kTopic, reading(30.0)).anomaly);
}

TEST(SeriesStats, AnomalyIsPerSeries) {
	SeriesStats st;
	Topic other = kTopic;
	other.sensor = "temp02";
	warm_up(st, kTopic);
	EXPECT_FALSE(
	    st.update(other, reading(30.0)).anomaly); // other still warming up
}

TEST(SeriesStats, RejectsInvalidThreshold) {
	EXPECT_THROW(SeriesStats(0.0), std::invalid_argument);
	EXPECT_THROW(SeriesStats(-1.0), std::invalid_argument);
}
