#pragma once

#include <cstdint>
#include <map>
#include <mutex>
#include <string>

#include <stats/ewma.hpp>
#include <stats/moving_average.hpp>

#include "topic.hpp"
#include "validator.hpp"

namespace collector {
struct SeriesResult {
	std::string key;
	std::int64_t ts_ms = 0;
	std::int64_t ingest_ms = 0;
	double value = 0.0;
	double ma = 0.0;
	double ewma = 0.0;
};

class SeriesStats {
public:
	SeriesResult update(const Topic& t, const Reading& r);

private:
	struct State {
		stats::MovingAverage<double, 8> ma;
		stats::Ewma<double> ewma{0.2};
	};
	std::mutex mu_;
	std::map<std::string, State> series_;
};

} // namespace collector
