#include <psp2/power.h>
#include <unistd.h>

extern "C" {
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024;
unsigned int _newlib_heap_size_user = 192 * 1024 * 1024;
unsigned int _pthread_stack_default_user = 256 * 1024;
}

namespace {
[[gnu::constructor]] void UseGameDataDirAsWorkingDir()
{
	chdir("ux0:data/ja2");
}

[[gnu::constructor]] void UseMaximumClocks()
{
	scePowerSetArmClockFrequency(444);
	scePowerSetBusClockFrequency(222);
	scePowerSetGpuClockFrequency(222);
	scePowerSetGpuXbarClockFrequency(166);
}
}
