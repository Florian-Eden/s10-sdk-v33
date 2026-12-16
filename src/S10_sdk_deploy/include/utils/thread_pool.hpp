/**
 * @file thread_pool.hpp
 * @brief thread pool
 * @author DeepRobotics
 * @version 1.0
 * @date 2026-01-07
 *
 * @copyright Copyright (c) 2025  DeepRobotics
 *
 */
#pragma once
#include <functional>
#include "worker_queue.hpp"

class ThreadPool : public WorkerQueue<std::function<void()>> {
public:
    using WorkerQueue::WorkerQueue;
};
