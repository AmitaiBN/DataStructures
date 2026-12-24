#include "ThreadPool.hpp"

#include <Windows.h>

#include <random>
#include <iostream>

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
	wcout << L"[" << tid << L"] START" << endl;

	for (auto i = 0; i < random_number(1, 13); ++i)
	{
		wcout << L"[" << tid << L"] Alive #" << i + 1 << endl;
		Sleep((i + 1) * 1000);
	}

	wcout << L"[" << tid << L"] END" << endl;
}

int wmain()
{
	wcout << L"[MAIN]: START" << endl;

	constexpr auto NUM_OF_THREADS = 7;
	constexpr auto NUM_OF_TASKS = 55;

	ThreadPool thread_pool(NUM_OF_THREADS);

	for (auto i = 0; i < NUM_OF_TASKS; ++i)
	{
		thread_pool.add_task(test);
	}

	wcout << L"[MAIN]: END" << endl;

	return 0;
}
