#include <gtest/gtest.h>

#include "validator.hpp"

TEST(ParseTopic, ValidDataTopic) {
	EXPECT_EQ(parse_topic("school1/d1/bme280/temp"),
	          (Topic{"school1", "lab2", "node01", "bme280", "temp"}));
