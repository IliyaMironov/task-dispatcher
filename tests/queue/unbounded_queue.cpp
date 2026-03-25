#include <gtest/gtest.h>

#include <atomic>
#include <thread>
#include <vector>

#include "queue/unbounded_queue.hpp"

using namespace dispatcher::queue;

TEST(UnboundedQueue, PushAndPopSingleTask) {
    UnboundedQueue q(0);
    bool executed = false;
    q.push([&] { executed = true; });

    auto task = q.try_pop();
    ASSERT_TRUE(task.has_value());
    (*task)();
    EXPECT_TRUE(executed);
}

TEST(UnboundedQueue, PopFromEmptyReturnsNullopt) {
    UnboundedQueue q(0);
    auto task = q.try_pop();
    EXPECT_FALSE(task.has_value());
}

TEST(UnboundedQueue, PreservesOrder) {
    UnboundedQueue q(0);
    std::vector<int> order;

    q.push([&] { order.push_back(1); });
    q.push([&] { order.push_back(2); });
    q.push([&] { order.push_back(3); });

    for (int i = 0; i < 3; ++i) {
        auto task = q.try_pop();
        ASSERT_TRUE(task.has_value());
        (*task)();
    }

    EXPECT_EQ(order, (std::vector<int>{1, 2, 3}));
}

TEST(UnboundedQueue, PushNeverBlocks) {
    UnboundedQueue q(0);
    constexpr int num_tasks = 10000;

    for (int i = 0; i < num_tasks; ++i) {
        q.push([] {});
    }

    int count = 0;
    while (q.try_pop().has_value()) {
        ++count;
    }
    EXPECT_EQ(count, num_tasks);
}

TEST(UnboundedQueue, ConcurrentPushPop) {
    UnboundedQueue q(0);
    constexpr int num_tasks = 1000;
    std::atomic<int> counter{0};

    std::jthread producer([&] {
        for (int i = 0; i < num_tasks; ++i) {
            q.push([&] { counter.fetch_add(1); });
        }
    });

    producer.join();

    int popped = 0;
    while (auto task = q.try_pop()) {
        (*task)();
        ++popped;
    }

    EXPECT_EQ(popped, num_tasks);
    EXPECT_EQ(counter.load(), num_tasks);
}
