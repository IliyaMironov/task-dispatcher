#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

#include "queue/priority_queue.hpp"

using namespace dispatcher;
using namespace dispatcher::queue;

static std::unordered_map<TaskPriority, QueueOptions> default_config() {
    return {
        {TaskPriority::High, {true, 100}},
        {TaskPriority::Normal, {false, std::nullopt}},
    };
}

TEST(PriorityQueue, HighPriorityBeforeNormal) {
    PriorityQueue pq(default_config());
    std::vector<int> order;

    pq.push(TaskPriority::Normal, [&] { order.push_back(2); });
    pq.push(TaskPriority::High, [&] { order.push_back(1); });

    auto t1 = pq.pop();
    ASSERT_TRUE(t1.has_value());
    (*t1)();

    auto t2 = pq.pop();
    ASSERT_TRUE(t2.has_value());
    (*t2)();

    EXPECT_EQ(order, (std::vector<int>{1, 2}));
}

TEST(PriorityQueue, PopBlocksOnEmpty) {
    PriorityQueue pq(default_config());
    std::atomic<bool> popped{false};

    std::jthread consumer([&] {
        auto task = pq.pop();
        if (task.has_value()) {
            (*task)();
        }
        popped.store(true);
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_FALSE(popped.load());

    pq.push(TaskPriority::Normal, [] {});
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_TRUE(popped.load());
}

TEST(PriorityQueue, ShutdownUnblocksPop) {
    PriorityQueue pq(default_config());
    std::atomic<bool> returned{false};
    std::optional<std::function<void()>> result;

    std::jthread consumer([&] {
        result = pq.pop();
        returned.store(true);
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_FALSE(returned.load());

    pq.shutdown();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_TRUE(returned.load());
    EXPECT_FALSE(result.has_value());
}

TEST(PriorityQueue, ShutdownDrainsRemainingTasks) {
    PriorityQueue pq(default_config());
    std::atomic<int> counter{0};

    pq.push(TaskPriority::High, [&] { counter.fetch_add(1); });
    pq.push(TaskPriority::Normal, [&] { counter.fetch_add(1); });

    pq.shutdown();

    auto t1 = pq.pop();
    ASSERT_TRUE(t1.has_value());
    (*t1)();

    auto t2 = pq.pop();
    ASSERT_TRUE(t2.has_value());
    (*t2)();

    auto t3 = pq.pop();
    EXPECT_FALSE(t3.has_value());

    EXPECT_EQ(counter.load(), 2);
}

TEST(PriorityQueue, ThrowsOnInvalidPriority) {
    std::unordered_map<TaskPriority, QueueOptions> config = {
        {TaskPriority::High, {true, 10}},
    };
    PriorityQueue pq(config);

    EXPECT_THROW(pq.push(TaskPriority::Normal, [] {}), std::runtime_error);
}

TEST(PriorityQueue, ConcurrentPushPop) {
    PriorityQueue pq(default_config());
    constexpr int num_tasks = 500;
    std::atomic<int> counter{0};

    std::jthread producer([&] {
        for (int i = 0; i < num_tasks; ++i) {
            pq.push(i % 2 == 0 ? TaskPriority::High : TaskPriority::Normal,
                     [&] { counter.fetch_add(1); });
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        pq.shutdown();
    });

    std::vector<std::jthread> consumers;
    for (int i = 0; i < 4; ++i) {
        consumers.emplace_back([&] {
            while (auto task = pq.pop()) {
                (*task)();
            }
        });
    }

    producer.join();
    consumers.clear();

    EXPECT_EQ(counter.load(), num_tasks);
}
