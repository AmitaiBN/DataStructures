#include "ThreadPool.hpp"
#include "Exceptions.hpp"

#include <utility>


namespace
{
	// The state of the pool that the current thread works for, if any.
	thread_local const void* current_pool_state = nullptr;
}

ThreadPool::ThreadPool(const size_t num_of_threads) :
	_state(std::make_shared<State>())
{
	if (num_of_threads == 0)
	{
		throw Exception(Errors::INVALID_ARGUMENT);
	}

	_pool.reserve(num_of_threads);

	try
	{
		for (size_t i = 0; i < num_of_threads; ++i)
		{
			_pool.emplace_back(&ThreadPool::work, _state);
		}
	}
	catch (...)
	{
		signal_end();
		join_all();
		throw;
	}
}

// Same as shutdown(), but may also run on one of the pool's own workers
// (e.g. a task held the last shared_ptr to the pool).
ThreadPool::~ThreadPool()
{
	signal_end();

	if (does_current_thread_belong_to_pool())
	{
		// A thread can't join itself, so let it go; it only touches the shared state from now on.
		for (auto& thread : _pool)
		{
			if (thread.get_id() == std::this_thread::get_id())
			{
				thread.detach();
				break;
			}
		}

		// This worker can't return to its loop until we're done, so help finish the queue here.
		run_tasks(*_state);
	}

	join_all();
}

void ThreadPool::shutdown()
{
	if (does_current_thread_belong_to_pool())
	{
		throw Exception(Errors::INVALID_OPERATION);
	}

	signal_end();
	join_all();
}

bool ThreadPool::does_current_thread_belong_to_pool() const
{
	// Each worker stores its pool's state address, so a match means this thread is one of ours
	return current_pool_state == _state.get();
}

void ThreadPool::signal_end()
{
	{
		std::scoped_lock lock(_state->lock);
		_state->should_end = true;
	}

	_state->task_ready.notify_all();
}

void ThreadPool::join_all()
{
	// Concurrent callers all wait here until the workers are done
	std::scoped_lock lock(_join_lock);

	for (auto& thread : _pool)
	{
		if (thread.joinable())
		{
			thread.join();
		}
	}
}

void ThreadPool::add_task(Task task)
{
	if (!task)
	{
		throw Exception(Errors::INVALID_ARGUMENT);
	}

	{
		std::scoped_lock lock(_state->lock);

		if (_state->should_end)
		{
			throw Exception(Errors::POOL_SHUT_DOWN);
		}

		_state->pending_tasks.push(std::move(task));
	}

	_state->task_ready.notify_one();
}

size_t ThreadPool::default_num_of_threads()
{
	const size_t num_of_threads = std::thread::hardware_concurrency();

	// It's 0 when the number of processors can't be determined
	return num_of_threads != 0 ? num_of_threads : 1;
}

void ThreadPool::work(std::shared_ptr<State> state)
{
	current_pool_state = state.get();
	run_tasks(*state);
}

// Returns once the pool is ending and the queue is empty
void ThreadPool::run_tasks(State& state)
{
	for (;;)
	{
		Task task = nullptr;

		{
			std::unique_lock lock(state.lock);
			state.task_ready.wait(lock, [&state] { return state.should_end || !state.pending_tasks.empty(); });

			if (state.pending_tasks.empty())
			{
				return;
			}

			task = std::move(state.pending_tasks.front());
			state.pending_tasks.pop();
		}

		try
		{
			task();
		}
		catch (...)
		{
			// Only add_task() tasks get here, submit() keeps the exception in the future
			// TRACE
		}
	}
}
