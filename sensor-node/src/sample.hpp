#pragma once

#include <cstdint>

struct Sample {
	std::int64_t timestamp;
	double value; // noisy, possibly anomalous
	double truth; // noise-free signal
	bool is_anomaly;
};
