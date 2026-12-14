#include <gtest/gtest.h>

#include "topic.hpp"

TEST(ParseTopic, ValidDataTopic) {
	EXPECT_EQ(parse_topic("school1/lab2/node01/bme280/temp"),
	          (Topic{"school1", "lab2", "node01", "bme280", "temp"}));
}

TEST(ParseTopic, AllowsDashAndUnderscore) {
	EXPECT_EQ(parse_topic("sim/lab/sim01/fake-temp/dew_point"),
	          (Topic{"sim", "lab", "sim01", "fake-temp", "dew_point"}));
}

TEST(ParseTopic, RejectsStatusTopic) {
	EXPECT_FALSE(parse_topic("school1/lab2/node01/status").has_value());
}

TEST(ParseTopic, RejectsWrongDepth) {
	EXPECT_FALSE(parse_topic("").has_value());
	EXPECT_FALSE(parse_topic("a").has_value());
	EXPECT_FALSE(parse_topic("a/b/c/d").has_value());
	EXPECT_FALSE(parse_topic("a/b/c/d/e/f").has_value());
}

TEST(ParseTopic, RejectsEmptyLevels) {
	EXPECT_FALSE(parse_topic("/a/b/c/d").has_value());
	EXPECT_FALSE(parse_topic("a/b/c/d/").has_value());
	EXPECT_FALSE(parse_topic("a//c/d/e").has_value());
}

TEST(ParseTopic, RejectsInvalidCharacters) {
	EXPECT_FALSE(parse_topic("Site/a/b/c/d").has_value());
	EXPECT_FALSE(parse_topic("a/b/c/d/te mp").has_value());
	EXPECT_FALSE(parse_topic("a/b/c/d/+").has_value());
	EXPECT_FALSE(parse_topic("a/b/c/d/#").has_value());
	EXPECT_FALSE(parse_topic("$SYS/b/c/d/e").has_value());
}

TEST(ParseStatusTopic, Valid) {
	const auto id = parse_status_topic("lab/room1/node02/status");
	ASSERT_TRUE(id.has_value());
	if (id) {
		EXPECT_EQ(*id, (NodeId{"lab", "room1", "node02"}));
	}
}

TEST(ParseStatusTopic, AllowsDashAndUnderscore) {
	EXPECT_TRUE(parse_status_topic("lab/room-1/node_01/status"));
}

TEST(ParseStatusTopic, RejectsWrongDepth) {
	EXPECT_FALSE(parse_status_topic("lab/node01/status"));
	EXPECT_FALSE(parse_status_topic("lab/room1/node01/temp01/status"));
	EXPECT_FALSE(parse_status_topic("status"));
	EXPECT_FALSE(parse_status_topic(""));
}

TEST(ParseStatusTopic, RejectsDataTopic) {
	EXPECT_FALSE(parse_status_topic("lab/room1/node01/temp01/temperature"));
}

TEST(ParseStatusTopic, RejectsLastLevelNotStatus) {
	EXPECT_FALSE(parse_status_topic("lab/room1/node01/state"));
}

TEST(ParseStatusTopic, RejectsEmptyLevel) {
	EXPECT_FALSE(parse_status_topic("lab//node01/status"));
	EXPECT_FALSE(parse_status_topic("/room1/node01/status"));
	EXPECT_FALSE(parse_status_topic("lab/room1/node01/status/"));
}

TEST(ParseStatusTopic, RejectsInvalidCharacters) {
	EXPECT_FALSE(parse_status_topic("Lab/room1/node01/status"));
	EXPECT_FALSE(parse_status_topic("lab/room 1/node01/status"));
	EXPECT_FALSE(parse_status_topic("lab/+/node01/status"));
}
