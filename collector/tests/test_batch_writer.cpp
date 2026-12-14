#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "influx/batch_writer.hpp"

using namespace std::chrono_literals;

namespace {

// State is shared so the test can inspect it after the writer owns the sender.
struct FakeState {
	std::mutex mu;
	std::vector<std::string> bodies;
	std::vector<int> statuses; // scripted answers, then 204
	std::size_t next = 0;

	std::size_t posts() {
		std::lock_guard lk(mu);
		return bodies.size();
	}
	std::size_t total_lines() {
		std::lock_guard lk(mu);
		std::size_t n = 0;
		for (const auto& b : bodies) {
			n += static_cast<std::size_t>(std::count(b.begin(), b.end(), '\n'));
		}
		return n;
	}
};

class FakeSender : public influx::Sender {
public:
	explicit FakeSender(std::shared_ptr<FakeState> s) : state_(std::move(s)) {
	}
	int post(const std::string& body) override {
		std::lock_guard lk(state_->mu);
		state_->bodies.push_back(body);
		if (state_->next < state_->statuses.size()) {
			return state_->statuses[state_->next++];
		}
		return 204;
	}

private:
	std::shared_ptr<FakeState> state_;
};

template <class Pred>
bool wait_until(Pred pred, std::chrono::milliseconds timeout = 2000ms) {
	const auto end = std::chrono::steady_clock::now() + timeout;
	while (std::chrono::steady_clock::now() < end) {
		if (pred()) {
			return true;
		}
		std::this_thread::sleep_for(2ms);
	}
	return pred();
}

influx::WriterConfig fast_config() {
	influx::WriterConfig cfg;
	cfg.batch_size = 100;
	cfg.flush_interval = 20ms;
	cfg.max_attempts = 5;
	cfg.backoff_initial = 1ms;
	cfg.backoff_max = 5ms;
	cfg.max_queue = 10000;
	return cfg;
}

} // namespace

TEST(BatchWriter, FlushesWhenBatchSizeReached) {
	auto state = std::make_shared<FakeState>();
	auto cfg = fast_config();
	cfg.batch_size = 3;
	cfg.flush_interval = 10s; // only the size can trigger the flush
	influx::BatchWriter writer(cfg, std::make_unique<FakeSender>(state));

	writer.enqueue("l1");
	writer.enqueue("l2");
	writer.enqueue("l3");

	ASSERT_TRUE(wait_until([&] { return state->posts() >= 1; }));
	EXPECT_EQ(state->bodies[0], "l1\nl2\nl3\n");
}

TEST(BatchWriter, FlushesPartialBatchAfterInterval) {
	auto state = std::make_shared<FakeState>();
	influx::BatchWriter writer(fast_config(),
	                           std::make_unique<FakeSender>(state));

	writer.enqueue("l1");
	writer.enqueue("l2");

	ASSERT_TRUE(wait_until([&] { return state->total_lines() == 2; }));
	EXPECT_EQ(writer.written(), 2U);
}

TEST(BatchWriter, RetriesOnServerError) {
	auto state = std::make_shared<FakeState>();
	state->statuses = {503, 503, 204};
	influx::BatchWriter writer(fast_config(),
	                           std::make_unique<FakeSender>(state));

	writer.enqueue("l1");

	ASSERT_TRUE(wait_until([&] { return writer.written() == 1; }));
	EXPECT_EQ(state->posts(), 3U);
	EXPECT_EQ(writer.dropped(), 0U);
}

TEST(BatchWriter, NoRetryOnClientError) {
	auto state = std::make_shared<FakeState>();
	state->statuses = {400};
	influx::BatchWriter writer(fast_config(),
	                           std::make_unique<FakeSender>(state));

	writer.enqueue("l1");

	ASSERT_TRUE(wait_until([&] { return writer.dropped() == 1; }));
	EXPECT_EQ(state->posts(), 1U);
	EXPECT_EQ(writer.written(), 0U);
}

TEST(BatchWriter, GivesUpAfterMaxAttempts) {
	auto state = std::make_shared<FakeState>();
	state->statuses = std::vector<int>(20, 503);
	auto cfg = fast_config();
	cfg.max_attempts = 3;
	influx::BatchWriter writer(cfg, std::make_unique<FakeSender>(state));

	writer.enqueue("l1");

	ASSERT_TRUE(wait_until([&] { return writer.dropped() == 1; }));
	EXPECT_EQ(state->posts(), 3U);
}

TEST(BatchWriter, NetworkErrorIsRetried) {
	auto state = std::make_shared<FakeState>();
	state->statuses = {0, 204}; // 0 = no connection
	influx::BatchWriter writer(fast_config(),
	                           std::make_unique<FakeSender>(state));

	writer.enqueue("l1");

	ASSERT_TRUE(wait_until([&] { return writer.written() == 1; }));
	EXPECT_EQ(state->posts(), 2U);
}

TEST(BatchWriter, DrainsQueueOnDestruction) {
	auto state = std::make_shared<FakeState>();
	{
		auto cfg = fast_config();
		cfg.flush_interval = 10s; // nothing is flushed before the destructor
		influx::BatchWriter writer(cfg, std::make_unique<FakeSender>(state));
		for (int i = 0; i < 5; ++i) {
			writer.enqueue("l" + std::to_string(i));
		}
	}
	EXPECT_EQ(state->total_lines(), 5U);
}

TEST(BatchWriter, DropsOldestWhenQueueIsFull) {
	auto state = std::make_shared<FakeState>();
	{
		auto cfg = fast_config();
		cfg.flush_interval = 10s;
		cfg.max_queue = 3;
		influx::BatchWriter writer(cfg, std::make_unique<FakeSender>(state));
		for (int i = 1; i <= 5; ++i) {
			writer.enqueue("l" + std::to_string(i));
		}
		EXPECT_EQ(writer.dropped(), 2U);
	}
	ASSERT_EQ(state->posts(), 1U);
	EXPECT_EQ(state->bodies[0], "l3\nl4\nl5\n");
}
