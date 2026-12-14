// collector/src/metrics_server.hpp
#pragma once

#include <functional>
#include <memory>
#include <string>

namespace collector {

// Serves GET /metrics (text) on its own thread. `render` is called per request.
class MetricsServer {
public:
	using Render = std::function<std::string()>;

	MetricsServer(int port, Render render_metrics, Render render_status);
	~MetricsServer();
	MetricsServer(const MetricsServer&) = delete;
	MetricsServer& operator=(const MetricsServer&) = delete;
	MetricsServer(MetricsServer&&) = delete;
	MetricsServer& operator=(MetricsServer&&) = delete;

private:
	struct Impl;
	std::unique_ptr<Impl> impl_;
};

} // namespace collector
