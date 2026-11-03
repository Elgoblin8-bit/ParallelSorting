/*
Author: Kenner Jimenez
Date due: 04/27/26
Description:  A parallel implementation of quicksort to show the challenges
behind parallelizing sorting algorithms and ways it can be done.
*/

/*
  Might run this on the lab vms. Apple doesnt have support for parallel
  execution policies yet so I commented it out for the report but it works on
  the lab vms.

  timer.start ();
  std::sort (
    std::execution::par, sortExPolicyArray.begin (), sortExPolicyArray.end ());
  timer.stop ();
  double sortExPolicyTime = timer.getElapsedMs ();

  std::print ("Execution policy: {:.2f} ms\n", sortExPolicyTime);
  */

/****************************************************/
// system includes
#include <algorithm>
#include <atomic>
#include <execution>
#include <iostream>
#include <iterator>
#include <random>
#include <ranges>
#include <string>
#include <tuple>
#include <vector>

/******************************************************************************/
// local includes
#include "ThreadPool.hpp"
#include "Timer.hpp"
/******************************************************************************/
// prototypes

// temporary diagnostic — add near the top of your file
std::atomic<int> task_count{0};

std::tuple<unsigned, unsigned long> getInput();

void printResults(double myTime, double standardTime, double sequentialTime,
                  std::span<int> array);

void fillRandom(std::span<int> array, int min, int max);

std::tuple<std::vector<int>, std::vector<int>, std::vector<int>>
inititializeArrays(unsigned long nValue);

template <typename It> auto ninther(It low, It high);

template <typename It> It partition(It low, It high);

template <typename It> void sort_task(It low, It high, ThreadPool &pool);

template <typename It> void parallel_sort(It low, It high, ThreadPool &pool);

template <typename It> void sequential_sort(It low, It high);
/******************************************************************************/
int main() {
  auto [threads, nValue] = getInput();

  auto [myArray, standardsortArray, sequentialArray] =
      inititializeArrays(nValue);

  ThreadPool pool(threads);
  Timer timer{};
  timer.start();
  parallel_sort(myArray.begin(), myArray.end(), pool);
  timer.stop();
  double myTime = timer.getElapsedMs();

  timer.start();
  std::sort(standardsortArray.begin(), standardsortArray.end());
  timer.stop();
  double standardTime = timer.getElapsedMs();

  timer.start();
  sequential_sort(sequentialArray.begin(), sequentialArray.end());
  timer.stop();
  double sequentialTime = timer.getElapsedMs();

  printResults(myTime, standardTime, sequentialTime, myArray);
}
/******************************************************************************/
template <typename It> void sequential_sort(It low, It high) {
  static constexpr std::ptrdiff_t cutoff = 50000;
  if (std::distance(low, high) <= cutoff) {
    std::sort(low, high);
    return;
  }
  It mid = partition(low, high);
  sequential_sort(low, mid);
  sequential_sort(mid, high);
}
/******************************************************************************/
// Sorta [low, high) in parallel using the given pool. caller is responsible
// for constructing and owning the pool. Function blocks until sort is complete.
// clean method just call this it uses sort_task
template <typename It> void parallel_sort(It low, It high, ThreadPool &pool) {
  // Don't submit the root as a task — call it directly on the main thread.
  // This way wait_idle only needs to track the children sort_task spawns,
  // and we don't have the race between the root task completing and
  // children being registered.
  sort_task(low, high, pool);
  pool.wait_idle();
}
/******************************************************************************/
// Submits a task to sort [low, high) to the pool. This is the main recursive
// function that spawns the parallelism. It will submit one half of the
// partitioned problem to the pool and recurse on the other half itself. This
// way we guarantee that the calling thread is always doing useful work and not
// just waiting for tasks
template <typename It> void sort_task(It low, It high, ThreadPool &pool) {
  task_count.fetch_add(1, std::memory_order_relaxed);
  static constexpr std::ptrdiff_t sequentialCutoff = 50'000;

  if (std::distance(low, high) <= sequentialCutoff) {
    std::sort(low, high);
    return;
  }
  // After this partition, [low, mid) and [mid, high) are independent
  // subproblems that can be solved in parallel.
  It mid = partition(low, high);

  // Submit the LEFT half to the pool. A worker thread will pick
  // this up and sort it while the calling thread continues to sort the right
  // half. We capture by value (low, mid) because iterators are cheap to copy
  // and the lambda must own its own copies — the calling stack frame
  // will move on before the task executes.
  pool.submit([low, mid, &pool] { sort_task(low, mid, pool); });

  // Have to make sure calling worker is productive
  // Submit-one-recurse-one basically
  sort_task(mid, high, pool);
}
/******************************************************************************/

// Hoare partition method with the ninther it rearranges [low, high) so that
// elements less than pivot are on the left and elements greater are on the
// right. Returns an iterator one past the left partition and this point should
// tell the caller where to divide the two subproblems.
template <typename It> It partition(It low, It high) {
  It pivot_iter = ninther(low, high);
  std::iter_swap(low, pivot_iter);
  auto pivot_value = *low;

  It i = low;
  It j = high - 1;

  while (true) {
    while (*i < pivot_value) {
      ++i;
    }
    while (*j > pivot_value) {
      --j;
    }
    if (i >= j) {
      return j + 1;
    }
    std::iter_swap(i, j);
    ++i;
    --j;
  }
}
/******************************************************************************/
// Returns an iterator pointing to the chosen pivot value.
// Im using the "median of medians of three" or ninther method,
// which only does 12 comparisons.
template <typename It> auto ninther(It low, It high) {
  auto n = std::distance(low, high);

  // Find whichever of three iterators points to the median value.
  auto med3 = [](It a, It b, It c) -> It {
    if (*a < *b) {
      if (*b < *c)
        return b;
      if (*a < *c)
        return c;
      return a;
    } else {
      if (*a < *c)
        return a;
      if (*b < *c)
        return c;
      return b;
    }
  };
  // Divide the whole into quarters and pick one sample near
  // each of three inner points.
  It a = low + n / 4;
  It b = low + n / 2;
  It c = low + 3 * (n / 4);

  // Take the median of a small area around each sample point.
  It pa = med3(low, a, low + n / 8);
  It pb = med3(b - n / 8, b, b + n / 8);
  It pc = med3(high - n / 8, c, high - 1);

  return med3(pa, pb, pc);
}
/******************************************************************************/
std::tuple<std::vector<int>, std::vector<int>, std::vector<int>>
inititializeArrays(unsigned long nValue) {
  std::vector<int> myArray(nValue);
  fillRandom(myArray, 0, 1000);
  std::vector<int> standardsortArray(nValue);
  fillRandom(standardsortArray, 0, 1000);
  std::vector<int> sequentialArray(nValue);
  fillRandom(sequentialArray, 0, 1000);
  return {myArray, standardsortArray, sequentialArray};
}
/******************************************************************************/
void fillRandom(std::span<int> array, int min, int max) {
  std::minstd_rand randomGenerator(1);

  std::uniform_int_distribution<int> distribution(min, max);
  std::ranges::generate(array, [&]() { return distribution(randomGenerator); });
}
/******************************************************************************/
void printResults(double myTime, double standardTime, double sequentialTime,
                  std::span<int> array) {
  std::print("My Parallel:       {:.2f} ms\n", myTime);
  std::print("My Sequential:     {:.2f} ms\n", sequentialTime);
  std::print("Standard sort:     {:.2f} ms\n", standardTime);
  std::print("Verifying my sort: {}\n",
             std::is_sorted(array.begin(), array.end()) ? "correct" : "NO");
}
/******************************************************************************/
std::tuple<unsigned, unsigned long> getInput() {
  std::print("(hard concurrency = {})\n", std::thread::hardware_concurrency());
  std::print("Threads ==> ");
  unsigned threads;
  std::cin >> threads;
  std::print("\nN ==> ");
  std::string N;
  std::cin >> N;
  std::erase(N, '\'');
  unsigned long nValue = std::stoul(N);
  std::print("\n");

  return {threads, nValue};
}