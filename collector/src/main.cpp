// collector/src/main.cpp
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <thread>

#include "influx/http_sender.hpp"
#include "line_protocol.hpp"
#include "metrics_output.hpp"
#include "metrics_server.hpp"
#include "series_stats.hpp"
#include "subscriber.hpp"

namespace {
// A signal handler can only communicate through a global; sig_atomic_t is the
// safe type for it.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
volatile std::sig_atomic_t g_stop = 0;
void on_signal(int /*sig*/) {
	g_stop = 1;
}

} // namespace

int main() {
	SubscriberConfig cfg;
	if (const char* uri = std::getenv("MQTT_URI")) {
		cfg.broker_uri = uri;
	}

	double z_threshold = 3.0;

	if (const char* env = std::getenv("ZSCORE_THRESHOLD")) {
		z_threshold = std::stod(env);
	}

	collector::SeriesStats stats(z_threshold);

	// Declared before `sub` so it is destroyed after it: no enqueue after
	// destruction.
	influx::BatchWriter writer(
	    influx::WriterConfig{},
	    std::make_unique<influx::HttpSender>(influx::InfluxConfig::from_env()));

	Subscriber sub(
	    cfg,
	    [&stats, &writer](const Topic& t, const collector::Reading& r) {
		    const auto res = stats.update(t, r);
		    std::cout << t.site << '/' << t.area << '/' << t.node << '/'
		              << t.sensor << '/' << t.metric << " seq=" << r.seq
		              << " ts=" << r.ts_ms << " value=" << r.value << ' '
		              << r.unit << ' ' << "ingest=" << r.ingest_ms
		              << " anomaly=" << res.anomaly << '\n';

		    influx::Point p;
		    p.site = t.site;
		    p.area = t.area;
		    p.node = t.node;
		    p.sensor = t.sensor;
		    p.value = res.value;
		    p.avg = res.ma;
		    p.ewma = res.ewma;
		    p.anomaly = res.anomaly;
		    p.ts_ns = res.ts_ms * 1'000'000;
		    if (auto line = influx::to_line(p)) {
			    writer.enqueue(std::move(*line));
		    }
	    },
	    [&writer](const NodeId& id, NodeState s,
        	std::chrono::system_clock::time_point timestamp) {
    			const auto ts_ns =
        		std::chrono::duration_cast<std::chrono::nanoseconds>(
            		timestamp.time_since_epoch()
        		).count();

    		writer.enqueue(influx::to_line(influx::StatusPoint{
        	id.site,
        	id.area,
        	id.node,
        	s == NodeState::Online,
        	ts_ns
    	}));
});

	// Declared after sub and writer, so it is destroyed first: the render
	// callback never touches a destroyed object.
	int metrics_port = 9100;
	if (const char* env = std::getenv("METRICS_PORT")) {
		metrics_port = std::stoi(env);
	}
	std::unique_ptr<collector::MetricsServer> metrics;
	if (metrics_port > 0) {
		metrics = std::make_unique<collector::MetricsServer>(
		    metrics_port,
		    [&sub, &writer] {
			    return collector::render_prometheus(
			        collector::collect_metrics(sub, writer));
		    },
		    [&sub, &writer] {
			    return collector::render_status_html(
			        collector::collect_metrics(sub, writer));
		    });
	}

	std::atomic<bool> running{true};
	std::thread summary_thread([&] {
		while (running) {
			for (int i = 0; i < 60 && running; ++i) {
				std::this_thread::sleep_for(std::chrono::seconds(1));
			}
			if (running) {
				std::cerr << "summary: " << sub.summary()
				          << " influx_written=" << writer.written()
				          << " influx_dropped=" << writer.dropped() << '\n';
			}
		}
	});

	std::signal(SIGINT, on_signal);
	std::signal(SIGTERM, on_signal);

	sub.start();
	while (g_stop == 0) {
		std::this_thread::sleep_for(std::chrono::milliseconds(200));
	}

	running = false;
	summary_thread.join();
	sub.stop();
	return 0;
}
