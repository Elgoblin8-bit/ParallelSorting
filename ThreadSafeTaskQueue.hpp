/*
  Author     : Kenner Jimenez
  Course     : CMSC 476
  Description: A thread-safe task queue.
*/

#pragma once

#include <condition_variable>
#include <mutex>
#include <optional>
#include <queue>
#include <stop_token>

template<class T>
class TaskQueue
{

public:
  void
  push (T value)
  {
    {
      std::lock_guard lock { mtx };
      q.push (std::move (value));
    }
    cv.notify_one ();
  }

  std::optional<T>
  waitAndPop (std::stop_token st)
  {
    std::unique_lock lock { mtx };
    cv.wait (lock, st, [&] { return !q.empty () || done; });
    if (q.empty ())
    {
      return std::nullopt;
    }
    T value = std::move (q.front ());
    q.pop ();
    return value;
  }

  void
  shutdown ()
  {
    {
      std::lock_guard lock { mtx };
      done = true;
    }
    cv.notify_all ();
  }

private:
  mutable std::mutex mtx;
  std::condition_variable_any cv;
  std::queue<T> q;
  bool done = false;
};