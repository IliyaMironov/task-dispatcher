#include <gtest/gtest.h>

#include <atomic>
#include <thread>
#include <vector>

#include "queue/bounded_queue.hpp"

using namespace dispatcher::queue;

TEST(BoundedQueue, PushAndPopSingleTask) {
    BoundedQueue q(10);
    bool executed = false;
    q.push([&] { executed = true; });

    auto task = q.try_pop();
    ASSERT_TRUE(task.has_value());
    (*task)();
    EXPECT_TRUE(executed);
}

TEST(BoundedQueue, PopFromEmptyReturnsNullopt) {
    BoundedQueue q(10);
    auto task = q.try_pop();
    EXPECT_FALSE(task.has_value());
}

TEST(BoundedQueue, PreservesOrder) {
    BoundedQueue q(10);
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

TEST(BoundedQueue, BoundedPushBlocksWhenFull) {
    BoundedQueue q(2);
    std::atomic<bool> push_completed{false};

    q.push([] {});
    q.push([] {});

    std::jthread pusher([&] {
        q.push([] {});
        push_completed.store(true);
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_FALSE(push_completed.load());

    q.try_pop();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_TRUE(push_completed.load());
}

TEST(BoundedQueue, ConcurrentPushPop) {
    BoundedQueue q(100);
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
