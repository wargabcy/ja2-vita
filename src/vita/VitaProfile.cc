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

	struct StepMark
	{
		steady_clock::time_point time = steady_clock::now();
		unsigned reads = 0;
		microseconds readTime{};
		size_t bytes = 0;
		size_t largeBytes = 0;
		unsigned opens = 0;
		microseconds openTime{};
		unsigned jsonFiles = 0;
		microseconds jsonReadTime{};
		microseconds jsonValidateTime{};
	};
	StepMark stepMark;
	StepMark stepTotals;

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
		stepTotals.opens++;
		stepTotals.openTime += elapsed;
	}
	else
	{
		frameIo.reads++;
		frameIo.bytes += bytes;
		frameIo.readTime += elapsed;
		stepTotals.reads++;
		stepTotals.bytes += bytes;
		stepTotals.readTime += elapsed;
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

constexpr size_t LARGE_READ = 16 * 1024;

VitaLargeReadTimer::VitaLargeReadTimer(size_t bytes_)
	: bytes(bytes_), start(bytes_ >= LARGE_READ ? steady_clock::now() : steady_clock::time_point{})
{
}

VitaLargeReadTimer::~VitaLargeReadTimer()
{
	frameIo.reads++;
	frameIo.bytes += bytes;
	stepTotals.reads++;
	stepTotals.bytes += bytes;
	if (bytes >= LARGE_READ)
	{
		auto const elapsed = duration_cast<microseconds>(steady_clock::now() - start);
		frameIo.readTime += elapsed;
		stepTotals.readTime += elapsed;
		stepTotals.largeBytes += bytes;
	}
}

VitaJsonTimer::VitaJsonTimer(VitaJsonPhase phase_)
	: phase(phase_), start(steady_clock::now())
{
}

VitaJsonTimer::~VitaJsonTimer()
{
	auto const elapsed = duration_cast<microseconds>(steady_clock::now() - start);
	if (phase == VitaJsonPhase::ReadAndParse)
	{
		stepTotals.jsonFiles++;
		stepTotals.jsonReadTime += elapsed;
	}
	else
	{
		stepTotals.jsonValidateTime += elapsed;
	}
}

void VitaProfile_Step(const char* label)
{
	auto const now = steady_clock::now();
	SLOGI("step {}: {} ms, {} reads {} KB, large reads {} KB in {} ms, {} opens {} ms, {} json read+parse {} ms validate {} ms",
		label,
		duration_cast<milliseconds>(now - stepMark.time).count(),
		stepTotals.reads - stepMark.reads,
		(stepTotals.bytes - stepMark.bytes) / 1024,
		(stepTotals.largeBytes - stepMark.largeBytes) / 1024,
		duration_cast<milliseconds>(stepTotals.readTime - stepMark.readTime).count(),
		stepTotals.opens - stepMark.opens,
		duration_cast<milliseconds>(stepTotals.openTime - stepMark.openTime).count(),
		stepTotals.jsonFiles - stepMark.jsonFiles,
		duration_cast<milliseconds>(stepTotals.jsonReadTime - stepMark.jsonReadTime).count(),
		duration_cast<milliseconds>(stepTotals.jsonValidateTime - stepMark.jsonValidateTime).count());
	stepMark = stepTotals;
	stepMark.time = steady_clock::now();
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
