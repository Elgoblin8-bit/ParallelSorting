/*
  Author     : Kenner Jimenez
  Course     : CMSC 476
  Description: A thread pool for parallel execution, using my
  ThreadSafeTaskQueue.
*/

#pragma once
// System includes
#include <atomic>
#include <functional>
#include <print>
#include <stop_token>
#include <thread>
#include <vector>
// Local include
#include "ThreadSafeTaskQueue.hpp"

class ThreadPool
{
public:
  using Task = std::function<void ()>;

  explicit ThreadPool (unsigned n = std::thread::hardware_concurrency ())
  {
    workers.reserve (n);
    for (unsigned i {}; i < n; ++i)
    {
      // jthread passes its own stop_token into the callable automatically.
      // We forward that token into worker_loop so the queue's wait_pop
      // can respond to stop requests via the stop_token + done flag together.
      workers.emplace_back ([this] (std::stop_token st) { workingLoop (st); });
    }
  }

  ~ThreadPool ()
  {
    // Signal all jthreads to stop. This sets their stop tokens, which
    // will wake any worker blocked inside queue_.wait_pop().
    for (auto& t : workers)
      t.request_stop ();

    // This sets done=true and calls notify_all() internally,
    queue.shutdown ();
  }

  void
  submit (Task t)
  {
    // A worker must not be able to finish the task and decrement to zero before
    // we have registered that this task exists.
    pending.fetch_add (1, std::memory_order_relaxed);

    // TaskQueue::push handles mutex and notify_one internally.
    queue.push (std::move (t));
  }

  void
  wait_idle ()
  {
    std::size_t value {};
    while ((value = pending.load (std::memory_order_acquire)) != 0)
    {
      pending.wait (value, std::memory_order_acquire);
    }
  }

  // DIAGNOSTIC
  void
  printWorkerStats () const
  {
    for (int i = 0; i < MAX_WORKERS; ++i)
    {
      int count = workerTaskCounts[i].load (std::memory_order_relaxed);
      if (count > 0)
        std::print ("  worker {}: {} tasks\n", i, count);
    }
  }

private:
  void
  workingLoop (std::stop_token st)
  {
    // each worker gets a unique ID
    int myId = workerIdCounter.fetch_add (1, std::memory_order_relaxed);

    while (true)
    {
      auto optional_task = queue.waitAndPop (st);
      if (!optional_task.has_value ())
        return;

      workerTaskCounts[myId].fetch_add (1, std::memory_order_relaxed);
      (*optional_task) ();

      if (pending.fetch_sub (1, std::memory_order_acq_rel) == 1)
        pending.notify_all ();
    }
  }

  TaskQueue<Task> queue;
  alignas (128) std::atomic<std::size_t> pending { 0 };
  std::vector<std::jthread> workers;

  // diagnostic stuff
  static constexpr int MAX_WORKERS = 16;
  alignas (128) std::atomic<int> workerTaskCounts[MAX_WORKERS] {};
  std::atomic<int> workerIdCounter { 0 };
};