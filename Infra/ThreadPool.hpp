#pragma once

#include <thread>
#include <vector>
#include <queue>
#include <condition_variable>
#include <mutex>
#include <functional>
#include <future>
#include <memory>
#include <type_traits>
#include <utility>

#include "Errors.hpp"
#include "Exceptions.hpp"


class ThreadPool final
{
public:
	using Task = std::function<void()>;

public:
	// Uses one thread per logical processor by default
	explicit ThreadPool(const size_t num_of_threads = default_num_of_threads());
	~ThreadPool();

public:
	ThreadPool(const ThreadPool&) = delete;
	ThreadPool& operator=(const ThreadPool&) = delete;

	ThreadPool(ThreadPool&&) = delete;
	ThreadPool& operator=(ThreadPool&&) = delete;

public:
	// Fire and forget: exceptions thrown by the task are ignored, use submit() to get them.
	// Throws POOL_SHUT_DOWN once shutdown has started.
	void add_task(Task task);

	// Like add_task(), but the returned future holds the task's result or exception.
	// Don't wait for the future inside one of the pool's own tasks: if all the workers
	// do that, no one is left to run the task they wait for.
	template <typename Func>
	[[nodiscard]] auto submit(Func&& func) -> std::future<std::invoke_result_t<std::decay_t<Func>&>>;

	// Rejects new tasks, runs the ones already queued, and waits for the workers to exit.
	// Safe to call more than once. Throws INVALID_OPERATION if called from one of the
	// pool's own tasks, since a worker can't wait for itself.
	void shutdown();

private:
	using Threads = std::vector<std::thread>;
	using TaskQueue = std::queue<Task>;

private:
	// Shared with the workers, so that a worker which destroys the pool can still exit safely.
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
	static size_t default_num_of_threads();

	static void work(std::shared_ptr<State> state);
	static void run_tasks(State& state);

private:
	bool does_current_thread_belong_to_pool() const;
	void signal_end();
	void join_all();

private:
	std::shared_ptr<State> _state;

	std::mutex _join_lock;
	Threads _pool;
};

template <typename Func>
auto ThreadPool::submit(Func&& func) -> std::future<std::invoke_result_t<std::decay_t<Func>&>>
{
	using Result = std::invoke_result_t<std::decay_t<Func>&>;

	std::decay_t<Func> callable(std::forward<Func>(func));

	// Catches an empty std::function or a null function pointer here, and not in the worker
	if constexpr (requires { callable == nullptr; })
	{
		if (callable == nullptr)
		{
			throw Exception(Errors::INVALID_ARGUMENT);
		}
	}

	// Task must be copyable and packaged_task isn't, hence the shared_ptr
	auto task = std::make_shared<std::packaged_task<Result()>>(std::move(callable));
	auto future = task->get_future();

	add_task([task] { (*task)(); });

	return future;
}
