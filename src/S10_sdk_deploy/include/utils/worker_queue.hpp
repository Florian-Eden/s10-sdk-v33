/**
 * @file worker_queue.hpp
 * @brief thread pool
 * @author DeepRobotics
 * @version 1.0
 * @date 2026-01-07
 *
 * @copyright Copyright (c) 2025  DeepRobotics
 *
 */
#pragma once
#include <condition_variable>
#include <mutex>
#include <list>
#include <utility>
#include <thread>
#include <vector>

template<class Job>
class WorkerQueue {
public:
    WorkerQueue(size_t numThreads) : stop(false) {
        workers.reserve(numThreads);
        try {
            for (size_t i = 0; i < numThreads; ++i) {
                workers.emplace_back([this]() {
                    while (true) {
                        Job task;
                        {
                            std::unique_lock<std::mutex> lock(this->queueMutex);
                            this->condition.wait(lock, [this] { return this->stop || !this->tasks.empty(); });
                            if (this->stop && this->tasks.empty()) return;
                            task = std::move(this->tasks.front());
                            this->tasks.pop_front();
                        }
                        task();
                    }
                });
            }
        } catch (...) {
            shutdown();
            throw;
        }
    }

    ~WorkerQueue() { shutdown(); }
private:
    void shutdown() {
        {
            std::unique_lock<std::mutex> lock(queueMutex);
            stop = true;
        }
        condition.notify_all();
        for (std::thread& worker : workers) worker.join();
    }

public:
    void enqueue(Job task) {
        {
            std::unique_lock<std::mutex> lock(queueMutex);
            tasks.emplace_back(std::move(task));
        }
        condition.notify_one();
    }

private:
    std::vector<std::thread> workers;
    std::list<Job> tasks;

    std::mutex queueMutex;
    std::condition_variable condition;
    bool stop;  // Protected by queueMutex.
};
