#include <gtest/gtest.h>

#include "iot/payload.hpp"

TEST(Payload, V1Format) {
	const iot::Payload payload{
	    .ts_ms = 1000, .value = 21.456, .unit = "C", .seq = 7};
	EXPECT_EQ(iot::to_json(payload),
	          R"({"v":1,"ts":1000,"value":21.46,"unit":"C","seq":7})");
}

TEST(Payload, DoesNotLeakGroundTruth) {
	const iot::Payload payload{.ts_ms = 1, .value = 1.0, .unit = "C", .seq = 0};
	const auto json = iot::to_json(payload);
	EXPECT_EQ(json.find("truth"), std::string::npos);
	EXPECT_EQ(json.find("is_anomaly"), std::string::npos);
}
