#pragma once

#include <thread>
#include <vector>
#include <queue>
#include <semaphore>
#include <functional>


class ThreadPool final
{
public:
	using Task = std::function<void()>;

public:
	explicit ThreadPool(const size_t num_of_threads = 10);
	~ThreadPool();

public:
	ThreadPool(const ThreadPool&) = delete;
	ThreadPool(const ThreadPool&&) = delete;
	ThreadPool& operator=(const ThreadPool&) = delete;
	ThreadPool& operator=(const ThreadPool&&) = delete;

public:
	void add_task(Task task);

private:
	void work();

private:
	using Threads = std::vector<std::thread>;
	using TaskQueue = std::queue<Task>;

	Threads _pool;
	TaskQueue _pending_tasks;
};

