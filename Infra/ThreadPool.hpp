#pragma once

#include <thread>
#include <vector>
#include <queue>
#include <condition_variable>
#include <mutex>
#include <functional>
#include <memory>


class ThreadPool final
{
public:
	using Task = std::function<void()>;

public:
	explicit ThreadPool(const size_t num_of_threads = 10);
	~ThreadPool();

public:
	ThreadPool(const ThreadPool&) = delete;
	ThreadPool(ThreadPool&&) = delete;
	ThreadPool& operator=(const ThreadPool&) = delete;
	ThreadPool& operator=(ThreadPool&&) = delete;

public:
	void add_task(Task task);
	void shutdown();

private:
	using Threads = std::vector<std::thread>;
	using TaskQueue = std::queue<Task>;

private:
	struct State final
	{
	public:
		State() = default;
		~State() = default;

		State(const State&) = delete;
		State& operator=(const State&) = delete;

		State(State&&) = delete;
		State& operator=(State&&) = delete;

	public:
		bool should_end = false;
		TaskQueue pending_tasks;

		std::mutex lock;
		std::condition_variable task_ready;
	};

private:
	static void work(std::shared_ptr<State> state);
	static void run_tasks(State& state);

private:
	bool does_current_thread_belong_pool() const;
	void signal_end();
	void join_all();

private:
	std::shared_ptr<State> _state;

	std::mutex _join_lock;
	Threads _pool;
};

