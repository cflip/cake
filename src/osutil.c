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

#endif
