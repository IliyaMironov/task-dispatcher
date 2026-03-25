#include "queue/bounded_queue.hpp"

namespace dispatcher::queue {

BoundedQueue::BoundedQueue(int capacity) : slots_(capacity) {}

void BoundedQueue::push(std::function<void()> task) {
    slots_.acquire();
    std::lock_guard lock(mutex_);
    queue_.push(std::move(task));
}

std::optional<std::function<void()>> BoundedQueue::try_pop() {
    std::lock_guard lock(mutex_);
    if (queue_.empty()) {
        return std::nullopt;
    }
    auto task = std::move(queue_.front());
    queue_.pop();
    slots_.release();
    return task;
}

BoundedQueue::~BoundedQueue() = default;

} // namespace dispatcher::queue
