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
