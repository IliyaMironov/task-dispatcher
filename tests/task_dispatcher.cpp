#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>
#include <vector>

#include "task_dispatcher.hpp"

using namespace dispatcher;

TEST(TaskDispatcher, ScheduleAndExecuteTasks) {
    std::atomic<int> counter{0};
    constexpr int num_tasks = 100;

    {
        TaskDispatcher td(4);
        for (int i = 0; i < num_tasks; ++i) {
            td.schedule(TaskPriority::Normal, [&] { counter.fetch_add(1); });
        }
    }

    EXPECT_EQ(counter.load(), num_tasks);
}

TEST(TaskDispatcher, AllTasksComplete) {
    std::atomic<int> counter{0};
    constexpr int num_tasks = 200;

    {
        TaskDispatcher td(4);
        for (int i = 0; i < num_tasks; ++i) {
            td.schedule(TaskPriority::Normal, [&] { counter.fetch_add(1); });
            td.schedule(TaskPriority::High, [&] { counter.fetch_add(1); });
        }
    }

    EXPECT_EQ(counter.load(), num_tasks * 2);
}

TEST(TaskDispatcher, HighPriorityExecutedFirst) {
    auto config = std::unordered_map<TaskPriority, queue::QueueOptions>{
        {TaskPriority::High, {true, 100}},
        {TaskPriority::Normal, {false, std::nullopt}},
    };
    queue::PriorityQueue pq(config);
    std::vector<int> order;

    for (int i = 0; i < 5; ++i) {
        pq.push(TaskPriority::Normal, [&, i] { order.push_back(100 + i); });
    }
    for (int i = 0; i < 5; ++i) {
        pq.push(TaskPriority::High, [&, i] { order.push_back(i); });
    }

    pq.shutdown();

    while (auto task = pq.pop()) {
        (*task)();
    }

    ASSERT_EQ(order.size(), 10u);
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(order[i], i);
    }
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(order[5 + i], 100 + i);
    }
}

TEST(TaskDispatcher, TaskExceptionDoesNotCrash) {
    std::atomic<int> counter{0};

    {
        TaskDispatcher td(2);

        td.schedule(TaskPriority::High, [] { throw std::runtime_error("test error"); });
        td.schedule(TaskPriority::Normal, [&] { counter.fetch_add(1); });
        td.schedule(TaskPriority::Normal, [&] { counter.fetch_add(1); });
    }

    EXPECT_EQ(counter.load(), 2);
}

TEST(TaskDispatcher, DefaultConfig) {
    std::atomic<int> counter{0};

    {
        TaskDispatcher td(2);
        for (int i = 0; i < 100; ++i) {
            td.schedule(TaskPriority::High, [&] { counter.fetch_add(1); });
            td.schedule(TaskPriority::Normal, [&] { counter.fetch_add(1); });
        }
    }

    EXPECT_EQ(counter.load(), 200);
}

TEST(TaskDispatcher, ConcurrentScheduling) {
    std::atomic<int> counter{0};
    constexpr int num_threads = 5;
    constexpr int tasks_per_thread = 100;

    {
        TaskDispatcher td(4);
        std::vector<std::jthread> threads;
        for (int i = 0; i < num_threads; ++i) {
            threads.emplace_back([&] {
                for (int j = 0; j < tasks_per_thread; ++j) {
                    td.schedule(TaskPriority::Normal, [&] { counter.fetch_add(1); });
                }
            });
        }
        threads.clear();
    }

    EXPECT_EQ(counter.load(), num_threads * tasks_per_thread);
}
