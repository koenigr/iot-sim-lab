#include <gtest/gtest.h>

#include <cmath>
#include <limits>

#include "influx/line_protocol.hpp"

namespace {

influx::Point make_point() {
	influx::Point p;
	p.site = "lab";
	p.area = "room1";
	p.node = "node01";
	p.sensor = "temp01";
	p.value = 21.5;
	p.avg = 21.25;
	p.ewma = 21.0;
	p.anomaly = false;
	p.ts_ns = 1765411200000000000;
	return p;
}

} // namespace

TEST(LineProtocol, GoldenLine) {
	const auto line = influx::to_line(make_point());
	ASSERT_TRUE(line.has_value());
	EXPECT_EQ(line.value_or(""),
	          "reading,site=lab,area=room1,node=node01,sensor=temp01 "
	          "value=21.5,avg=21.25,ewma=21,anomaly=0i 1765411200000000000");
}

TEST(LineProtocol, AnomalyIsOneI) {
	auto p = make_point();
	p.anomaly = true;
	const auto line = influx::to_line(p);
	ASSERT_TRUE(line.has_value());
	EXPECT_NE(line.value_or("").find("anomaly=1i"), std::string::npos);
}

TEST(LineProtocol, EscapesTagSpecialCharacters) {
	EXPECT_EQ(influx::escape_tag("a b,c=d"), "a\\ b\\,c\\=d");
	EXPECT_EQ(influx::escape_tag("plain"), "plain");
}

TEST(LineProtocol, EscapedTagsAppearInLine) {
	auto p = make_point();
	p.node = "node 01";
	const auto line = influx::to_line(p);
	ASSERT_TRUE(line.has_value());
	EXPECT_NE(line.value_or("").find("node=node\\ 01"), std::string::npos);
}

TEST(LineProtocol, NonFiniteFieldsAreRejected) {
	const double nan = std::numeric_limits<double>::quiet_NaN();
	const double inf = std::numeric_limits<double>::infinity();

	auto p = make_point();
	p.value = nan;
	EXPECT_FALSE(influx::to_line(p).has_value());

	p = make_point();
	p.avg = inf;
	EXPECT_FALSE(influx::to_line(p).has_value());

	p = make_point();
	p.ewma = -inf;
	EXPECT_FALSE(influx::to_line(p).has_value());
}

TEST(LineProtocol, StatusOnline) {
	EXPECT_EQ(influx::to_line({"lab", "room1", "node01", true}),
	          "node_status,site=lab,area=room1,node=node01 online=1i");
}

TEST(LineProtocol, StatusOffline) {
	EXPECT_EQ(
	    influx::to_line(influx::StatusPoint{"lab", "room1", "node01", false}),
	    "node_status,site=lab,area=room1,node=node01 online=0i");
}

TEST(LineProtocol, StatusEscapesTags) {
	EXPECT_EQ(influx::to_line(influx::StatusPoint{"a b", "c,d", "e=f", true}),
	          "node_status,site=a\\ b,area=c\\,d,node=e\\=f online=1i");
}
