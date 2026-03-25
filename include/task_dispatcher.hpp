#pragma once

#include <memory>
#include <unordered_map>

#include "queue/priority_queue.hpp"
#include "thread_pool/thread_pool.hpp"
#include "types.hpp"

namespace dispatcher {

class TaskDispatcher {
    std::shared_ptr<queue::PriorityQueue> queue_;
    thread_pool::ThreadPool pool_;

public:
    TaskDispatcher(
        size_t thread_count,
        const std::unordered_map<TaskPriority, queue::QueueOptions>& config = {
            {TaskPriority::High, {true, 1000}},
            {TaskPriority::Normal, {false, std::nullopt}}});

    void schedule(TaskPriority priority, std::function<void()> task);
    ~TaskDispatcher();
};

}  // namespace dispatcher
