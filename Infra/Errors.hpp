#pragma once

#include <cstdint>

enum class Errors : uint32_t
{
	SUCCESS = 0,
	INVALID_ARGUMENT,
	INVALID_OPERATION,
	POOL_SHUT_DOWN
};