#include "thread_pool/thread_pool.hpp"

#include <exception>
#include <iostream>

namespace dispatcher::thread_pool {

ThreadPool::ThreadPool(std::shared_ptr<queue::PriorityQueue> queue, size_t thread_count)
    : queue_(std::move(queue)) {
    workers_.reserve(thread_count);
    for (size_t i = 0; i < thread_count; ++i) {
        workers_.emplace_back([this] { worker_loop(); });
    }
}

void ThreadPool::worker_loop() {
    while (auto task = queue_->pop()) {
        try {
            (*task)();
        } catch (const std::exception& e) {
            std::cerr << "Task threw exception: " << e.what() << std::endl;
        } catch (...) {
            std::cerr << "Task threw unknown exception" << std::endl;
        }
    }
}

ThreadPool::~ThreadPool() {
    queue_->shutdown();
}

} // namespace dispatcher::thread_pool
