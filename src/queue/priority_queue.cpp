#include "queue/priority_queue.hpp"

namespace dispatcher::queue {

PriorityQueue::PriorityQueue(const std::unordered_map<TaskPriority, QueueOptions>& config) {
    for (const auto& [priority, options] : config) {
        if (options.bounded) {
            queues_[priority] = std::make_unique<BoundedQueue>(options.capacity.value_or(1000));
        } else {
            queues_[priority] = std::make_unique<UnboundedQueue>(0);
        }
    }
}

void PriorityQueue::push(TaskPriority priority, std::function<void()> task) {
    IQueue* target = nullptr;
    {
        std::lock_guard lock(mutex_);
        auto it = queues_.find(priority);
        if (it == queues_.end()) {
            throw std::runtime_error("No queue configured for the given priority");
        }
        target = it->second.get();
    }
    target->push(std::move(task));
    {
        std::lock_guard lock(mutex_);
    }
    cv_.notify_one();
}

std::optional<std::function<void()>> PriorityQueue::pop() {
    std::unique_lock lock(mutex_);
    while (true) {
        for (auto& [priority, queue] : queues_) {
            auto task = queue->try_pop();
            if (task.has_value()) {
                return task;
            }
        }
        if (shutdown_.load()) {
            return std::nullopt;
        }
        cv_.wait(lock);
    }
}

void PriorityQueue::shutdown() {
    shutdown_.store(true);
    cv_.notify_all();
}

PriorityQueue::~PriorityQueue() {
    shutdown();
}

} // namespace dispatcher::queue
