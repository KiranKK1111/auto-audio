// How much memory this process holds for itself, in megabytes (-1 where it cannot be asked).
// Kept apart from the JUCE code so that the system's headers meet nothing of JUCE's.
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
double autoComposeProcessMegabytes() {
  PROCESS_MEMORY_COUNTERS_EX counters{};
  counters.cb = sizeof(counters);
  if (!GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&counters), sizeof(counters)))
    return -1;
  return double(counters.PrivateUsage) / (1024. * 1024.);
}
#else
double autoComposeProcessMegabytes() { return -1; }
#endif
