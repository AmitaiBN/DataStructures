#include "ThreadPool.hpp"
#include "Exceptions.hpp"


ThreadPool::ThreadPool(const size_t num_of_threads)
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
			_pool.emplace_back(&ThreadPool::work, this);
		}
	}
	catch (...)
	{
		join_all();
		throw;
	}
}

ThreadPool::~ThreadPool()
{
	try
	{
		join_all();
	}
	catch (...)
	{
		// TODO
		// TRACE
	}
}

// using jtrhead would make this unnecessary
void ThreadPool::join_all()
{
	{
		std::scoped_lock lock(_lock);
		_should_end = true;
		_task_ready.notify_all();
	}

	for (auto& thread : _pool)
	{
		thread.join();
	}
}

void ThreadPool::add_task(Task task)
{
	if (!task)
	{
		throw Exception(Errors::INVALID_ARGUMENT);
	}

	{
		std::scoped_lock lock(_lock);
		_pending_tasks.push(std::move(task));
	}

	_task_ready.notify_one();
}

void ThreadPool::work()
{
	for (;;)	
	{
		Task task = nullptr;

		{
			std::unique_lock lock(_lock);
			_task_ready.wait(lock, [this] { return _should_end || !_pending_tasks.empty(); });

			if (_pending_tasks.empty())
			{
				return;
			}

			task = std::move(_pending_tasks.front());
			_pending_tasks.pop();
		}

		try
		{
			task();
		}
		catch (...)
		{
			// TRACE
		}
	}
}