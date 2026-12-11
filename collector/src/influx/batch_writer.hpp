#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace influx {

struct Sender {
	Sender() = default;
	virtual ~Sender() = default;
	Sender(const Sender&) = delete;
	Sender& operator=(const Sender&) = delete;
	Sender(Sender&&) = delete;
	Sender& operator=(Sender&&) = delete;

	virtual int
	post(const std::string& body) = 0; // HTTP status, 0 = network error
};

struct WriterConfig {
	std::size_t batch_size = 500;
	std::chrono::milliseconds flush_interval{1000};
	int max_attempts = 5;
	std::chrono::milliseconds backoff_initial{200};
	std::chrono::milliseconds backoff_max{10000};
	std::size_t max_queue = 10000; // drop oldest beyond this
};

class BatchWriter {
public:
	BatchWriter(WriterConfig cfg, std::unique_ptr<Sender> sender);
	~BatchWriter(); // drains the queue, joins the thread
	BatchWriter(const BatchWriter&) = delete;
	BatchWriter& operator=(const BatchWriter&) = delete;
	BatchWriter(BatchWriter&&) = delete;
	BatchWriter& operator=(BatchWriter&&) = delete;

	void enqueue(std::string line);

	[[nodiscard]] std::uint64_t written() const {
		return written_;
	}
	[[nodiscard]] std::uint64_t dropped() const {
		return dropped_;
	}

	[[nodiscard]] std::uint64_t write_errors() const {
		return write_errors_;
	}

	std::atomic<std::uint64_t> write_errors_{0};

private:
	void run();
	bool send_with_retry(const std::string& body);

	WriterConfig cfg_;
	std::unique_ptr<Sender> sender_;
	std::mutex mu_;
	std::condition_variable cv_;
	std::deque<std::string> queue_;
	bool stop_ = false;
	std::atomic<std::uint64_t> written_{0};
	std::atomic<std::uint64_t> dropped_{0};
	std::thread worker_; // declared last: starts after all other members exist
};

} // namespace influx
