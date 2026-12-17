// collector/src/influx/batch_writer.cpp
#include "batch_writer.hpp"

#include <algorithm>
#include <iostream>

namespace influx {

BatchWriter::BatchWriter(WriterConfig cfg, std::unique_ptr<Sender> sender)
    : cfg_(cfg), sender_(std::move(sender)), worker_([this] { run(); }) {
}

BatchWriter::~BatchWriter() {
	{
		const std::lock_guard lk(mu_);
		stop_ = true;
	}
	cv_.notify_all();
	worker_.join();
}

void BatchWriter::enqueue(std::string line) {
	{
		const std::lock_guard lk(mu_);
		if (queue_.size() >= cfg_.max_queue) {
			queue_.pop_front();
			++dropped_;
		}
		queue_.push_back(std::move(line));
	}
	cv_.notify_one();
}

void BatchWriter::run() {
	std::unique_lock lk(mu_);
	for (;;) {
		cv_.wait_for(lk, cfg_.flush_interval, [this] {
			return stop_ || queue_.size() >= cfg_.batch_size;
		});

		while (!queue_.empty()) {
			const auto n = std::min(queue_.size(), cfg_.batch_size);
			std::string body;
			for (std::size_t i = 0; i < n; ++i) {
				body += queue_.front();
				body += '\n';
				queue_.pop_front();
			}
			lk.unlock();
			if (send_with_retry(body)) {
				written_ += n;
			} else {
				dropped_ += n;
			}
			lk.lock();
			if (!stop_ && queue_.size() < cfg_.batch_size) {
				break; // wait for the next flush
			}
		}
		if (stop_ && queue_.empty()) {
			return;
		}
	}
}

bool BatchWriter::send_with_retry(const std::string& body) {
	auto backoff = cfg_.backoff_initial;
	for (int attempt = 1; attempt <= cfg_.max_attempts; ++attempt) {
		const int status = sender_->post(body);
		if (status >= 200 && status < 300) {
			return true;
		}

		++write_errors_;

		const bool retryable = status == 0 || status == 429 || status >= 500;
		std::cerr << "influx write failed: status=" << status
		          << " attempt=" << attempt << '\n';
		if (!retryable || attempt == cfg_.max_attempts) {
			return false;
		}

		std::unique_lock lk(mu_);
		static_cast<void>(cv_.wait_for(lk, backoff, [this] { return stop_; }));
		backoff = std::min(backoff * 2, cfg_.backoff_max);
	}
	return false;
}

} // namespace influx
