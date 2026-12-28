/**
 * @file parallel_schedule.hpp
 * @brief Runs a batch of independent items on a bounded number of threads and reports them in order. Knows nothing
 *        about test entries, files, or processes; test_suite.cpp supplies those.
 */
#pragma once

#include <cstddef>
#include <functional>

namespace prk {

/** @brief One batch. The callbacks must stay valid until run_parallel_batch() returns. */
struct ParallelBatch {
    std::size_t count = 0;  ///< Items, numbered from 0.
    std::size_t jobs = 1;   ///< Most items that run at the same time.
    /** True when @p later must wait until @p earlier is finished. Called on the calling thread only. */
    std::function<bool(std::size_t earlier, std::size_t later)> must_follow;
    std::function<void(std::size_t index)> run;     ///< Runs one item on a worker thread.
    std::function<void(std::size_t index)> report;  ///< Called on the calling thread, in item order, once it is done.
};

/**
 * @brief Runs every item of @p batch once. Items start in order, except that one waiting for an earlier item lets
 *        later ones pass. So items that must follow each other run one at a time, in order.
 * @param batch Items and callbacks.
 * @throws The first exception (in item order) that run() threw, or one from report(). No further item starts then,
 *         and the running ones finish first. Side effects: starts up to `jobs` threads and joins them.
 */
void run_parallel_batch(const ParallelBatch& batch);

}  // namespace prk
