#include "ThreadPool.h"
#include "Logger.h"

namespace GameSimulator {

ThreadPool::ThreadPool(size_t threads) : stop(false) {
    Logger::getInstance().info("Initializing ThreadPool with " + std::to_string(threads) + " worker threads.");
    workers.reserve(threads);
    
    for (size_t i = 0; i < threads; ++i) {
        workers.emplace_back([this, i]() {
            Logger::getInstance().debug("Worker thread #" + std::to_string(i) + " started.");
            while (true) {
                std::function<void()> task;
                {
                    std::unique_lock<std::mutex> lock(this->queue_mutex);
                    
                    // Wait until stop signal is sent OR a task is available in the queue
                    this->condition.wait(lock, [this]() {
                        return this->stop || !this->tasks.empty();
                    });
                    
                    // Exit thread if shutdown is triggered and queue is empty
                    if (this->stop && this->tasks.empty()) {
                        Logger::getInstance().debug("Worker thread #" + std::to_string(i) + " shutting down.");
                        return;
                    }
                    
                    // Retrieve task from queue
                    task = std::move(this->tasks.front());
                    this->tasks.pop();
                }
                
                // Execute the task
                try {
                    task();
                } catch (const std::exception& e) {
                    Logger::getInstance().error("Exception in ThreadPool worker thread #" + std::to_string(i) + ": " + e.what());
                } catch (...) {
                    Logger::getInstance().error("Unknown exception in ThreadPool worker thread #" + std::to_string(i));
                }
            }
        });
    }
}

void ThreadPool::shutdown() {
    bool expected = false;
    // Thread-safe flag CAS check to make shutdown idempotent
    if (stop.compare_exchange_strong(expected, true)) {
        Logger::getInstance().info("Initiating ThreadPool shutdown...");
        condition.notify_all();
        
        for (std::thread& worker : workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }
        workers.clear();
        Logger::getInstance().info("ThreadPool shutdown completed.");
    }
}

ThreadPool::~ThreadPool() {
    shutdown();
}

} // namespace GameSimulator
