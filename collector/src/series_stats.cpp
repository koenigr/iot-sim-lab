#include "series_stats.hpp"
#include <cmath>
#include <stdexcept>

namespace collector {

SeriesResult SeriesStats::update(const Topic& t, const Reading& r) {
	std::string key = series_key(t);
	const std::lock_guard<std::mutex> lock(mu_);
	auto it = series_.try_emplace(key, z_threshold_).first;
	State& s = it->second;
	SeriesResult res;
	res.key = std::move(key);
	res.ts_ms = r.ts_ms;
	res.ingest_ms = r.ingest_ms;
	res.value = r.value;
	res.ma = s.ma.update(r.value);
	res.ewma = s.ewma.update(r.value);
	const auto zr = s.zs.update(r.value);
	res.z = zr.z;
	res.anomaly = zr.is_anomaly;
	return res;
}

SeriesStats::SeriesStats(double z_threshold) : z_threshold_(z_threshold) {
	if (!std::isfinite(z_threshold) || z_threshold <= 0.0) {
		throw std::invalid_argument("z_threshold must be finite and > 0");
	}
}

} // namespace collector
