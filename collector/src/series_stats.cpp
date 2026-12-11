#include "series_stats.hpp"

namespace collector {

SeriesResult SeriesStats::update(const Topic& t, const Reading& r) {
	std::string key = series_key(t);
	const std::lock_guard<std::mutex> lock(mu_);
	State& s = series_[key];
	SeriesResult res;
	res.key = std::move(key);
	res.ts_ms = r.ts_ms;
	res.ingest_ms = r.ingest_ms;
	res.value = r.value;
	res.ma = s.ma.update(r.value);
	res.ewma = s.ewma.update(r.value);
	return res;
}

} // namespace collector
