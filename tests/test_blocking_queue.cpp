#include <gtest/gtest.h>

#include <chrono>
#include <future>
#include <set>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include "BlockingQueue.h"

namespace {

LogMessage MakeMessage(std::string text, LogLevel level = LogLevel::INFO) {
    return LogMessage{
        .time  = std::chrono::system_clock::now(),
        .text  = std::move(text),
        .level = level,
    };
}

} // namespace

TEST(BlockingQueueTest, PushThenPopReturnsSameMessage) {
    BlockingQueue queue (100);
    queue.push(MakeMessage("hello", LogLevel::WARN));

    std::stop_source source;
    auto msg = queue.pop(source.get_token());

    ASSERT_TRUE(msg.has_value());
    EXPECT_EQ(msg->text, "hello");
    EXPECT_EQ(msg->level, LogLevel::WARN);
}

TEST(BlockingQueueTest, PopPreservesFifoOrder) {
    BlockingQueue queue (100);
    queue.push(MakeMessage("first"));
    queue.push(MakeMessage("second"));
    queue.push(MakeMessage("third"));

    std::stop_source source;
    EXPECT_EQ(queue.pop(source.get_token())->text, "first");
    EXPECT_EQ(queue.pop(source.get_token())->text, "second");
    EXPECT_EQ(queue.pop(source.get_token())->text, "third");
}

TEST(BlockingQueueTest, PopReturnsNulloptOnStopWhenQueueIsEmpty) {
    BlockingQueue queue (100);
    std::stop_source source;
    source.request_stop();

    EXPECT_FALSE(queue.pop(source.get_token()).has_value());
}

// Фиксирует текущее поведение: остановка не выбрасывает уже лежащие сообщения.
TEST(BlockingQueueTest, PopDrainsQueuedMessagesAfterStop) {
    BlockingQueue queue (100);
    queue.push(MakeMessage("a"));
    queue.push(MakeMessage("b"));

    std::stop_source source;
    source.request_stop();

    EXPECT_EQ(queue.pop(source.get_token())->text, "a");
    EXPECT_EQ(queue.pop(source.get_token())->text, "b");
    EXPECT_FALSE(queue.pop(source.get_token()).has_value());
}

TEST(BlockingQueueTest, PopBlocksUntilPush) {
    using namespace std::chrono_literals;

    BlockingQueue queue (100);
    std::stop_source source;

    auto future = std::async(std::launch::async, [&] {
        return queue.pop(source.get_token());
    });

    EXPECT_EQ(future.wait_for(50ms), std::future_status::timeout);

    queue.push(MakeMessage("late"));

    auto msg = future.get();
    ASSERT_TRUE(msg.has_value());
    EXPECT_EQ(msg->text, "late");
}

TEST(BlockingQueueTest, ConcurrentProducersDoNotLoseMessages) {
    BlockingQueue queue (2500);
    constexpr int kProducers = 4;
    constexpr int kPerProducer = 250;
    constexpr int kTotal = kProducers * kPerProducer;

    std::vector<std::thread> producers;
    for (int t = 0; t < kProducers; ++t) {
        producers.emplace_back([&queue, t] {
            for (int i = 0; i < kPerProducer; ++i) {
                queue.push(MakeMessage("msg_" + std::to_string(t) + "_" + std::to_string(i)));
            }
        });
    }
    for (auto& th : producers) th.join();

    std::stop_source source;
    std::set<std::string> seen;
    for (int i = 0; i < kTotal; ++i) {
        auto msg = queue.pop(source.get_token());
        ASSERT_TRUE(msg.has_value());
        seen.insert(msg->text);
    }
    EXPECT_EQ(seen.size(), static_cast<size_t>(kTotal));
}

TEST(BlockingQueueTest, PushReturnsFalseWhenQueueIsFull) {
    BlockingQueue queue(2);

    EXPECT_TRUE(queue.push(MakeMessage("first")));
    EXPECT_TRUE(queue.push(MakeMessage("second")));
    EXPECT_FALSE(queue.push(MakeMessage("third")));
}

TEST(BlockingQueueTest, PushSucceedsAgainAfterPopFreesSpace) {
    BlockingQueue queue(2);

    ASSERT_TRUE(queue.push(MakeMessage("first")));
    ASSERT_TRUE(queue.push(MakeMessage("second")));
    ASSERT_FALSE(queue.push(MakeMessage("third")));

    std::stop_source source;
    auto token = source.get_token();

    auto first = queue.pop(token);
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(first->text, "first");

    // Одно место освободилось — новое сообщение снова принимается.
    EXPECT_TRUE(queue.push(MakeMessage("third")));

    auto second = queue.pop(token);
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->text, "second");

    auto third = queue.pop(token);
    ASSERT_TRUE(third.has_value());
    EXPECT_EQ(third->text, "third");

    // Отклонённое сообщение не должно было тайком остаться в очереди.
    source.request_stop();
    EXPECT_FALSE(queue.pop(token).has_value());
}

TEST(BlockingQueueTest, ZeroCapacityMeansUnlimitedQueue) {
    BlockingQueue queue(0);
    constexpr int kCount = 1000;

    for (int i = 0; i < kCount; ++i) {
        ASSERT_TRUE(queue.push(MakeMessage("msg_" + std::to_string(i))))
            << "failed at i = " << i;
    }

    std::stop_source source;
    for (int i = 0; i < kCount; ++i) {
        auto msg = queue.pop(source.get_token());
        ASSERT_TRUE(msg.has_value());
        EXPECT_EQ(msg->text, "msg_" + std::to_string(i));
    }
}