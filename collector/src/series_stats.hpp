#pragma once

#include <cstdint>
#include <map>
#include <mutex>
#include <string>

#include <stats/ewma.hpp>
#include <stats/moving_average.hpp>
#include <stats/zscore_detector.hpp>

#include "stats/zscore_detector.hpp"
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
	double z = 0.0;
	bool anomaly = false;
};

class SeriesStats {
public:
	explicit SeriesStats(double z_threshold = 3.0) : z_threshold_(z_threshold) {
	}
	SeriesResult update(const Topic& t, const Reading& r);

private:
	struct State {
		stats::MovingAverage<double, 8> ma;
		stats::Ewma<double> ewma{0.2};
		stats::ZScoreDetector zs;
		explicit State(double threshold)
		    : zs(stats::ZScoreDetector::Config{.threshold = threshold}) {
		}
	};
	double z_threshold_;
	std::mutex mu_;
	std::map<std::string, State> series_;
};

} // namespace collector
