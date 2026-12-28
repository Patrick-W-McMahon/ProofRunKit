/**
 * @file parallel_schedule.cpp
 * @brief Implementation of the bounded worker threads. Must not outlive a batch: every thread is joined on every path.
 */
#include "parallel_schedule.hpp"

#include <algorithm>
#include <condition_variable>
#include <exception>
#include <mutex>
#include <system_error>
#include <thread>
#include <vector>

namespace prk {

namespace {

enum class ItemState { Waiting, Running, Finished };

/** @brief The shared state of one batch. Everything below the mutex is guarded by it. */
class BatchRun {
public:
    explicit BatchRun(const ParallelBatch& batch) : batch_(batch), items_(batch.count) {
        for (std::size_t later = 0; later < batch.count; ++later) {
            for (std::size_t earlier = 0; earlier < later; ++earlier) {
                if (batch.must_follow && batch.must_follow(earlier, later)) {
                    items_[later].predecessors.push_back(earlier);
                }
            }
        }
    }
    BatchRun(const BatchRun&) = delete;
    BatchRun& operator=(const BatchRun&) = delete;
    ~BatchRun() {
        {
            const std::lock_guard lock(mutex_);
            is_stopped_ = true;  // Only matters when an exception ends the batch early.
        }
        changed_.notify_all();
        for (std::thread& thread : threads_) {
            thread.join();
        }
    }

    /** @brief Starts the workers. When the system refuses more threads, goes on with fewer, or without any. */
    void start_workers() {
        const std::size_t count = std::min(std::max<std::size_t>(batch_.jobs, 1), batch_.count);
        threads_.reserve(count);
        try {
            while (threads_.size() < count) {
                threads_.emplace_back([this] { run_items(); });
            }
        } catch (const std::system_error&) {
            if (threads_.empty()) {
                run_items();
            }
        }
    }

    /** @brief Reports every item in order as soon as it is finished; throws what an item threw. */
    void report_items() {
        for (std::size_t index = 0; index < items_.size(); ++index) {
            {
                std::unique_lock lock(mutex_);
                changed_.wait(lock, [this, index] {
                    return items_[index].state == ItemState::Finished || (is_stopped_ && running_count_ == 0);
                });
                throw_if_failed(index);
            }
            batch_.report(index);
        }
    }

private:
    struct Item {
        std::vector<std::size_t> predecessors;
        ItemState state = ItemState::Waiting;
        std::exception_ptr error;
    };

    /** @brief Throws the error of item @p index, or, when it never ran, the first error of the batch. */
    void throw_if_failed(std::size_t index) const {
        if (items_[index].state == ItemState::Finished && !items_[index].error) {
            return;
        }
        for (const Item& item : items_) {
            if (item.error) {
                std::rethrow_exception(item.error);
            }
        }
    }

    /** @brief The first waiting item whose predecessors are all finished, or items_.size(). */
    std::size_t find_ready_item() const {
        for (std::size_t index = 0; index < items_.size(); ++index) {
            const std::vector<std::size_t>& before = items_[index].predecessors;
            if (items_[index].state == ItemState::Waiting &&
                std::all_of(before.begin(), before.end(),
                            [this](std::size_t earlier) { return items_[earlier].state == ItemState::Finished; })) {
                return index;
            }
        }
        return items_.size();
    }

    /** @brief Worker loop: runs ready items until none is left to start. */
    void run_items() {
        std::unique_lock lock(mutex_);
        while (started_count_ < items_.size() && !is_stopped_) {
            const std::size_t index = find_ready_item();
            if (index == items_.size()) {
                changed_.wait(lock);  // Something is running; its end may make an item ready.
                continue;
            }
            items_[index].state = ItemState::Running;
            ++started_count_;
            ++running_count_;
            lock.unlock();
            std::exception_ptr error;
            try {
                batch_.run(index);
            } catch (...) {
                error = std::current_exception();
            }
            lock.lock();
            items_[index].error = error;
            items_[index].state = ItemState::Finished;
            --running_count_;
            is_stopped_ = is_stopped_ || error != nullptr;
            changed_.notify_all();
        }
    }

    const ParallelBatch& batch_;
    std::vector<std::thread> threads_;
    std::mutex mutex_;
    std::condition_variable changed_;
    std::vector<Item> items_;
    std::size_t started_count_ = 0;
    std::size_t running_count_ = 0;
    bool is_stopped_ = false;
};

}  // namespace

void run_parallel_batch(const ParallelBatch& batch) {
    BatchRun run(batch);
    run.start_workers();
    run.report_items();
}

}  // namespace prk
