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

#elif defined(CAKE_PLATFORM_LINUX)

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/utsname.h>

#include <stdio.h>

bool OS_CreateDirectory(const char *path)
{
    if (mkdir(path, 0777) == -1)
    {
        if (errno == EEXIST)
        {
            // BUG: Could have a regular file blocking dir creation here
            return true;
        }
        perror("path");
        return false;
    }
    return true;
}

enum CPUArch OS_GetCPUArch(void)
{
    struct utsname info;
    uname(&info);
    if (strcmp(info.machine, "x86_64") == 0)
        return CPU_ARCH_X64;
    if (strcmp(info.machine, "i686") == 0)
        return CPU_ARCH_X86;
    return CPU_ARCH_UNKNOWN;
}

void OS_GetConfigPath(char *path)
{
    char *home_path = getenv("HOME");
    if (home_path == NULL)
    {
        fprintf(stderr, "%s: missing $HOME environment variable; "
                "configs cannot be loaded", cake_exe_name);
        return;
    }
    // TODO: Again with the terrible C string functions
    strcpy(path, home_path);
    strcat(path, "/.config/cake");
}

#endif
