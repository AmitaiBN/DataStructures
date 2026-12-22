#include "ThreadPool.hpp"
#include "Exceptions.hpp"


ThreadPool::ThreadPool(const size_t num_of_threads)
{
	if (num_of_threads == 0)
	{
		throw Exception(Errors::INVALID_ARGUMENT);
	}

	_pool.reserve(num_of_threads);

	for (size_t i = 0; i < num_of_threads; ++i)
	{
		_pool.emplace_back(&ThreadPool::work, this);
	}
}


ThreadPool::~ThreadPool()
{
	for (auto& thread : _pool)
	{
		thread.join();
	}
}

void ThreadPool::work()
{

}