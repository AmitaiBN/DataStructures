#pragma once

#include "Errors.hpp"


class Exception
{
public:
	explicit Exception(const Errors error) :
		_error(error)
	{}

	~Exception() = default;

public:
	Errors error() const
	{
		return _error;
	}

private:
	Errors _error;
};