#include "VitaProfile.h"

#include "Logger.h"

using namespace std::chrono;

namespace
{
	constexpr auto SLOW_FRAME = 200ms;

	struct FrameIo
	{
		unsigned opens = 0;
		unsigned reads = 0;
		size_t bytes = 0;
		microseconds openTime{};
		microseconds readTime{};
		microseconds slowestTime{};
		ST::string slowestFile;
		unsigned sectionCalls[size_t(VitaSection::Count)]{};
		microseconds sectionTime[size_t(VitaSection::Count)]{};
	};

	FrameIo frameIo;
}

VitaFileTimer::VitaFileTimer(VitaFileOp op_, const ST::string& file_, size_t bytes_)
	: op(op_), file(file_), bytes(bytes_), start(steady_clock::now())
{
}

VitaFileTimer::~VitaFileTimer()
{
	auto const elapsed = duration_cast<microseconds>(steady_clock::now() - start);
	if (op == VitaFileOp::Open)
	{
		frameIo.opens++;
		frameIo.openTime += elapsed;
	}
	else
	{
		frameIo.reads++;
		frameIo.bytes += bytes;
		frameIo.readTime += elapsed;
	}
	if (elapsed > frameIo.slowestTime)
	{
		frameIo.slowestTime = elapsed;
		frameIo.slowestFile = file;
	}
}

VitaSectionTimer::VitaSectionTimer(VitaSection section_)
	: section(section_), start(steady_clock::now())
{
}

VitaSectionTimer::~VitaSectionTimer()
{
	frameIo.sectionCalls[size_t(section)]++;
	frameIo.sectionTime[size_t(section)] += duration_cast<microseconds>(steady_clock::now() - start);
}

static long long SectionMs(VitaSection section)
{
	return duration_cast<milliseconds>(frameIo.sectionTime[size_t(section)]).count();
}

void VitaProfile_FrameDone(steady_clock::time_point frameStart)
{
	auto const frame = duration_cast<milliseconds>(steady_clock::now() - frameStart);
	if (frame >= SLOW_FRAME)
	{
		SLOGI("slow frame {} ms: input {} music {} screen {} clock {} ms, refresh {}x {} ms (present {} ms), {} opens {} ms, {} reads {} KB {} ms, slowest {} ms '{}'",
			frame.count(),
			SectionMs(VitaSection::Input), SectionMs(VitaSection::Music), SectionMs(VitaSection::Screen), SectionMs(VitaSection::Clock),
			frameIo.sectionCalls[size_t(VitaSection::Refresh)], SectionMs(VitaSection::Refresh), SectionMs(VitaSection::Present),
			frameIo.opens, duration_cast<milliseconds>(frameIo.openTime).count(),
			frameIo.reads, frameIo.bytes / 1024, duration_cast<milliseconds>(frameIo.readTime).count(),
			duration_cast<milliseconds>(frameIo.slowestTime).count(), frameIo.slowestFile);
	}
	frameIo = FrameIo{};
}
