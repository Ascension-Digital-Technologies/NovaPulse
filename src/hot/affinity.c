#if defined(__linux__)
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#endif

#include "novapulse/c/affinity.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif defined(__linux__)
#include <pthread.h>
#include <sched.h>
#include <unistd.h>
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#include <unistd.h>
#else
#include <unistd.h>
#endif

int np_pin_current_thread(uint32_t cpu_index) {
#if defined(_WIN32)
    if (cpu_index >= 64u) {
        return 0;
    }
    DWORD_PTR mask = ((DWORD_PTR)1u) << cpu_index;
    return SetThreadAffinityMask(GetCurrentThread(), mask) != 0;
#elif defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET((int)cpu_index, &set);
    return pthread_setaffinity_np(pthread_self(), sizeof(set), &set) == 0;
#else
    (void)cpu_index;
    return 0;
#endif
}

uint32_t np_detect_cpu_count(void) {
#if defined(_WIN32)
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    return (uint32_t)(info.dwNumberOfProcessors == 0 ? 1 : info.dwNumberOfProcessors);
#elif defined(_SC_NPROCESSORS_ONLN)
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return (uint32_t)(n > 0 ? n : 1);
#elif defined(__APPLE__)
    int mib[2] = {CTL_HW, HW_AVAILCPU};
    int ncpu = 1;
    size_t len = sizeof(ncpu);
    if (sysctl(mib, 2, &ncpu, &len, 0, 0) != 0 || ncpu < 1) {
        ncpu = 1;
    }
    return (uint32_t)ncpu;
#else
    return 1u;
#endif
}
