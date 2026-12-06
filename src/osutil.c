#include "cake.h"

#if defined(CAKE_PLATFORM_WINDOWS)

#include <Windows.h>

bool OS_CreateDirectory(const char *path)
{
    if (!CreateDirectoryA(path, NULL))
    {
        DWORD error_code = GetLastError();
        if (error_code == ERROR_ALREADY_EXISTS)
        {
            return true;
        }
        return false;
    }
    return true;
}

enum CPUArch OS_GetCPUArch(void)
{
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    switch (si.wProcessorArchitecture)
    {
    case PROCESSOR_ARCHITECTURE_INTEL: return CPU_ARCH_X86;
    case PROCESSOR_ARCHITECTURE_AMD64: return CPU_ARCH_X64;
    }
    return CPU_ARCH_UNKNOWN;
}

void OS_GetConfigPath(char *path)
{
    GetModuleFileNameA(NULL, path, CAKE_MAX_PATH);
    char *end = strrchr(path, '\\');
    if (end != NULL)
    {
        *end = '\0';
    }
}

#endif
