#include "ThreadPool.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <semaphore>
#include <stdexcept>
#include <thread>
#include <vector>

using namespace std::chrono_literals;


namespace
{
	auto ThrowsError(const Errors error)
	{
		return testing::Throws<Exception>(testing::Property(&Exception::error, error));
	}

	void add_increments(ThreadPool& pool, std::atomic<int>& counter, const int amount)
	{
		for (int i = 0; i < amount; ++i)
		{
			pool.add_task([&counter] { ++counter; });
		}
	}

	void run_concurrently(const int num_of_threads, const std::function<void()>& func)
	{
		std::vector<std::jthread> threads;

		for (int i = 0; i < num_of_threads; ++i)
		{
			threads.emplace_back(func);
		}
	}
}

// Construction

TEST(ThreadPoolConstruction, RejectsZeroThreads)
{
	EXPECT_THAT([] { ThreadPool pool(0); }, ThrowsError(Errors::INVALID_ARGUMENT));
}

TEST(ThreadPoolConstruction, UsesOneThreadPerProcessorByDefault)
{
	const auto num_of_processors = std::thread::hardware_concurrency();
	std::counting_semaphore<> started(0);
	std::promise<void> release;
	const auto released = release.get_future().share();
	ThreadPool pool;

	// Every task blocks its worker, so only as many tasks as there are workers can start
	for (unsigned i = 0; i < num_of_processors + 1; ++i)
	{
		pool.add_task([&started, released] { started.release(); released.wait(); });
	}

	unsigned num_of_workers = 0;

	while (started.try_acquire_for(250ms))
	{
		++num_of_workers;
	}

	release.set_value();

	EXPECT_EQ(num_of_workers, num_of_processors);
}

// add_task

TEST(ThreadPoolAddTask, RejectsEmptyTask)
{
	ThreadPool pool(1);

	EXPECT_THAT([&] { pool.add_task(nullptr); }, ThrowsError(Errors::INVALID_ARGUMENT));
}

TEST(ThreadPoolAddTask, RejectsTaskAfterShutdown)
{
	ThreadPool pool(1);
	pool.shutdown();

	EXPECT_THAT([&] { pool.add_task([] {}); }, ThrowsError(Errors::POOL_SHUT_DOWN));
}

TEST(ThreadPoolAddTask, WorkerSurvivesThrowingTask)
{
	ThreadPool pool(1);
	pool.add_task([] { throw std::runtime_error("ignored"); });

	EXPECT_EQ(pool.submit([] { return 42; }).get(), 42);
}

TEST(ThreadPoolAddTask, RunsAllTasksFromConcurrentProducers)
{
	std::atomic<int> counter = 0;

	{
		ThreadPool pool(8);
		run_concurrently(4, [&] { add_increments(pool, counter, 5'000); });
	}

	EXPECT_EQ(counter, 20'000);
}

// submit

TEST(ThreadPoolSubmit, ReturnsTaskResult)
{
	ThreadPool pool(1);

	EXPECT_EQ(pool.submit([] { return 42; }).get(), 42);
}

TEST(ThreadPoolSubmit, ForwardsTaskException)
{
	ThreadPool pool(1);
	auto future = pool.submit([] { throw std::runtime_error("failed"); });

	EXPECT_THROW(future.get(), std::runtime_error);
}

TEST(ThreadPoolSubmit, AcceptsMoveOnlyCallable)
{
	ThreadPool pool(1);
	auto future = pool.submit([value = std::make_unique<int>(42)] { return *value; });

	EXPECT_EQ(future.get(), 42);
}

TEST(ThreadPoolSubmit, ReturnsReferences)
{
	ThreadPool pool(1);
	int value = 0;
	auto future = pool.submit([&]() -> int& { return value; });

	EXPECT_EQ(&future.get(), &value);
}

TEST(ThreadPoolSubmit, RejectsEmptyFunction)
{
	ThreadPool pool(1);

	EXPECT_THAT([&] { (void)pool.submit(ThreadPool::Task()); }, ThrowsError(Errors::INVALID_ARGUMENT));
}

TEST(ThreadPoolSubmit, RejectsNullFunctionPointer)
{
	ThreadPool pool(1);
	void (*null_function)() = nullptr;

	EXPECT_THAT([&] { (void)pool.submit(null_function); }, ThrowsError(Errors::INVALID_ARGUMENT));
}

TEST(ThreadPoolSubmit, RejectsTaskAfterShutdown)
{
	ThreadPool pool(1);
	pool.shutdown();

	EXPECT_THAT([&] { (void)pool.submit([] {}); }, ThrowsError(Errors::POOL_SHUT_DOWN));
}

// shutdown

TEST(ThreadPoolShutdown, RunsQueuedTasks)
{
	ThreadPool pool(2);
	std::atomic<int> counter = 0;
	add_increments(pool, counter, 1'000);

	pool.shutdown();

	EXPECT_EQ(counter, 1'000);
}

TEST(ThreadPoolShutdown, CanBeCalledTwice)
{
	ThreadPool pool(2);
	pool.shutdown();

	EXPECT_NO_THROW(pool.shutdown());
}

TEST(ThreadPoolShutdown, EveryConcurrentCallerWaitsForTheTasks)
{
	ThreadPool pool(4);
	std::atomic<int> counter = 0;
	add_increments(pool, counter, 10'000);

	run_concurrently(4, [&]
	{
		pool.shutdown();
		EXPECT_EQ(counter, 10'000);
	});
}

TEST(ThreadPoolShutdown, ThrowsWhenCalledFromOwnTask)
{
	ThreadPool pool(1);
	auto future = pool.submit([&] { pool.shutdown(); });

	EXPECT_THAT([&] { future.get(); }, ThrowsError(Errors::INVALID_OPERATION));
}

TEST(ThreadPoolShutdown, WorksFromAnotherPoolsTask)
{
	ThreadPool pool(1);
	ThreadPool other(1);

	EXPECT_NO_THROW(pool.submit([&] { other.shutdown(); }).get());
}

// Destruction

TEST(ThreadPoolDestruction, StopsTaskThatKeepsReAddingItself)
{
	std::atomic<int> runs = 0;
	ThreadPool::Task task;

	{
		ThreadPool pool(1);
		task = [&] { ++runs; runs.notify_all(); pool.add_task(task); };
		pool.add_task(task);
		runs.wait(0);
	}

	EXPECT_GE(runs, 1);
}

class ThreadPoolSelfDestruction : public testing::TestWithParam<size_t>
{
};

TEST_P(ThreadPoolSelfDestruction, RunsQueuedTasks)
{
	std::atomic<int> counter = 0;
	std::promise<void> release;
	std::promise<void> destroyed;

	auto pool = std::make_unique<ThreadPool>(GetParam());
	auto& pool_ref = *pool;

	pool_ref.add_task([&]
	{
		release.get_future().wait();
		pool.reset();
		destroyed.set_value_at_thread_exit();
	});
	add_increments(pool_ref, counter, 100);

	release.set_value();
	destroyed.get_future().wait();

	EXPECT_EQ(counter, 100);
}

INSTANTIATE_TEST_SUITE_P(NumOfThreads, ThreadPoolSelfDestruction, testing::Values(1, 2, 8));
