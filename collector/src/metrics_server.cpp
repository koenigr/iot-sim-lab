// collector/src/metrics_server.cpp
#include "metrics_server.hpp"

#include <httplib.h>

#include <stdexcept>
#include <thread>
#include <utility>

namespace collector {

struct MetricsServer::Impl {
	httplib::Server server;
	std::thread thread;
};

MetricsServer::MetricsServer(int port, Render render_metrics,
                             Render render_status)
    : impl_(std::make_unique<Impl>()) {

	impl_->server.Get(
	    "/metrics", [render = std::move(render_metrics)](
	                    const httplib::Request&, httplib::Response& res) {
		    res.set_content(render(), "text/plain; version=0.0.4");
	    });

	impl_->server.Get(
	    "/status", [render = std::move(render_status)](const httplib::Request&,
	                                                   httplib::Response& res) {
		    res.set_content(render(), "text/html; charset=utf-8");
	    });

	if (!impl_->server.bind_to_port("0.0.0.0", port)) {
		throw std::runtime_error("cannot bind metrics port " +
		                         std::to_string(port));
	}

	impl_->thread = std::thread([this] { impl_->server.listen_after_bind(); });

	impl_->server.wait_until_ready();
}

MetricsServer::~MetricsServer() {
	impl_->server.stop();
	if (impl_->thread.joinable()) {
		impl_->thread.join();
	}
}

} // namespace collector
