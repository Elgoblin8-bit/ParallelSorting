# Quicksort

A parallel C++ implementation of the quicksort algorithm.

## About

Quicksort is a divide-and-conquer sorting algorithm. It picks a **pivot** element, partitions the array so that smaller elements come before the pivot and larger elements come after it, then recursively sorts each side.

| Case    | Time complexity |
| ------- | --------------- |
| Best    | O(n log n)      |
| Average | O(n log n)      |
| Worst   | O(n²)           |

Space complexity is O(log n) for the recursion stack. The sort is done in place and is not stable.

## Features

- In-place quicksort
- Pivot strategy: ninther
- Works on std::vector

## Getting Started

### Prerequisites

- C++ compiler (g++, clang++, or MSVC)

### Build and run

With g++:

```bash
g++ -std=c++23 -o quicksort main.cpp
./quicksort
```

## Example

```
Input:  [9, 3, 7, 1, 8, 2]
Output: [1, 2, 3, 7, 8, 9]
```

## How it works

1. Choose a pivot.
2. Partition: move elements smaller than the pivot to its left and larger elements to its right.
3. Recursively apply quicksort to the left and right sub-arrays.
4. Stop when a sub-array has 0 or 1 elements.

## Project Structure

```
.
├── Quicksort.cpp           # Entry point
├── README.md
├── ThreadPool.hpp          # The threadpool details
├── ThreadSafeTaskQueue.hpp # The task queue details
└── Timer.hpp               # timer class used for benchmarking
```
