// batch_writer.hpp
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
	virtual ~Sender() = default;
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
	~BatchWriter(); // drains queue, joins thread
	BatchWriter(const BatchWriter&) = delete;
	BatchWriter& operator=(const BatchWriter&) = delete;

	void enqueue(std::string line);

	std::uint64_t written() const {
		return written_;
	}
	std::uint64_t dropped() const {
		return dropped_;
	}

private:
	void run();
	bool send_with_retry(const std::string& body);

	WriterConfig cfg_;
	std::unique_ptr<Sender> sender_;
	std::mutex mu_;
	std::condition_variable cv_;
	std::deque<std::string> queue_;
	bool stop_ = false;
	std::atomic<std::uint64_t> written_{0}, dropped_{0};
	std::thread worker_;
};

} // namespace influx
