#include "ThreadPool.hpp"

#include <Windows.h>

#include <random>
#include <iostream>
#include <syncstream>

using namespace std;


int random_number(int min, int max)
{
	thread_local std::mt19937 generator(std::random_device{}());
	std::uniform_int_distribution<int> distribution(min, max);

	return distribution(generator);
}

void test()
{
	auto tid = GetCurrentThreadId();
	wosyncstream(wcout) << L"[" << tid << L"] START" << endl;

	const int iterations = random_number(1, 13);

	for (auto i = 0; i < iterations; ++i)
	{
		wosyncstream(wcout) << L"[" << tid << L"] Alive #" << i + 1 << endl;
		Sleep(static_cast<DWORD>(i + 1) * 1000);
	}

	wosyncstream(wcout) << L"[" << tid << L"] END" << endl;
}

int wmain()
{
	wosyncstream(wcout) << L"[MAIN]: START" << endl;

	constexpr auto NUM_OF_THREADS = 7;
	constexpr auto NUM_OF_TASKS = 55;

	ThreadPool thread_pool(NUM_OF_THREADS);

	for (auto i = 0; i < NUM_OF_TASKS; ++i)
	{
		thread_pool.add_task(test);
	}

	wosyncstream(wcout) << L"[MAIN]: END" << endl;

	return 0;
}
