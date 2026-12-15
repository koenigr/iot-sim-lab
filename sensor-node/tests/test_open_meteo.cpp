#include <gtest/gtest.h>

#include <string>

#include "open_meteo.hpp"

namespace {

std::string response(const std::string& temp,
                     const std::string& unit = "\u00B0C") {
	return R"({"current_units":{"temperature_2m":")" + unit +
	       R"("},"current":{"temperature_2m":)" + temp + "}}";
}

} // namespace

TEST(OpenMeteoParse, ValidResponse) {
	const auto o = open_meteo::parse(response("3.4"));
	ASSERT_TRUE(o.has_value());
	if (o) {
		EXPECT_DOUBLE_EQ(o->value, 3.4);
		EXPECT_EQ(o->unit, "C");
	}
}

TEST(OpenMeteoParse, NegativeAndIntegerValues) {
	const auto neg = open_meteo::parse(response("-2.5"));
	ASSERT_TRUE(neg.has_value());
	if (neg) {
		EXPECT_DOUBLE_EQ(neg->value, -2.5);
	}
	const auto integer = open_meteo::parse(response("3"));
	ASSERT_TRUE(integer.has_value());
	if (integer) {
		EXPECT_DOUBLE_EQ(integer->value, 3.0);
	}
}

TEST(OpenMeteoParse, RealisticResponseWithExtraFields) {
	const std::string body =
	    R"({"latitude":47.99,"longitude":7.84,"utc_offset_seconds":0,)"
	    R"("current_units":{"time":"iso8601","interval":"seconds",)"
	    R"("temperature_2m":"\u00B0C"},)"
	    R"("current":{"time":"2026-12-14T10:15","interval":900,)"
	    R"("temperature_2m":3.4}})";
	const auto o = open_meteo::parse(body);
	ASSERT_TRUE(o.has_value());
	if (o) {
		EXPECT_DOUBLE_EQ(o->value, 3.4);
	}
}

TEST(OpenMeteoParse, InvalidJson) {
	EXPECT_FALSE(open_meteo::parse("").has_value());
	EXPECT_FALSE(open_meteo::parse("not json").has_value());
	EXPECT_FALSE(open_meteo::parse("[1,2]").has_value());
}

TEST(OpenMeteoParse, MissingSections) {
	EXPECT_FALSE(open_meteo::parse("{}").has_value());
	EXPECT_FALSE(
	    open_meteo::parse(R"({"current_units":{"temperature_2m":"\u00B0C"}})")
	        .has_value());
	EXPECT_FALSE(
	    open_meteo::parse(R"({"current":{"temperature_2m":3.4}})").has_value());
}

TEST(OpenMeteoParse, BadValueType) {
	EXPECT_FALSE(open_meteo::parse(response("null")).has_value());
	EXPECT_FALSE(open_meteo::parse(response(R"("3.4")")).has_value());
}

TEST(OpenMeteoParse, UnexpectedUnit) {
	EXPECT_FALSE(open_meteo::parse(response("3.4", "\u00B0F")).has_value());
	EXPECT_FALSE(open_meteo::parse(response("3.4", "")).has_value());
}

TEST(OpenMeteoMapping, ExternalDataDefaults) {
	const auto s =
	    open_meteo::to_sample(Observation{.value = 3.4, .unit = "C"});
	EXPECT_DOUBLE_EQ(s.value, 3.4);
	EXPECT_DOUBLE_EQ(s.truth, 3.4);
	EXPECT_FALSE(s.is_anomaly);
}
