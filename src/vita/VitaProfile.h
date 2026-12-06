#pragma once

#include <string_theory/string>

#include <chrono>
#include <cstddef>

enum class VitaFileOp { Open, Read };

class VitaFileTimer
{
public:
	VitaFileTimer(VitaFileOp op, const ST::string& file, size_t bytes = 0);
	~VitaFileTimer();

private:
	VitaFileOp op;
	const ST::string& file;
	size_t bytes;
	std::chrono::steady_clock::time_point start;
};

enum class VitaSection { Refresh, Present, Music, Screen, Clock, Input, Count };

class VitaSectionTimer
{
public:
	explicit VitaSectionTimer(VitaSection section);
	~VitaSectionTimer();

private:
	VitaSection section;
	std::chrono::steady_clock::time_point start;
};

void VitaProfile_FrameDone(std::chrono::steady_clock::time_point frameStart);
