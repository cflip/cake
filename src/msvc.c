#include "cake.h"

#if defined(CAKE_PLATFORM_WINDOWS)

#include <stdio.h>
#include <Windows.h>

#define VCVARSPATH "C:\\Program Files\\Microsoft Visual Studio\\18\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat"

bool HasGccOnPath()
{
    char buffer[MAX_PATH];
    char *file_part = NULL;
    if (SearchPathA(NULL, "gcc", ".exe", MAX_PATH, buffer, &file_part) == 0)
    {
        return false;
    }
    printf("found gcc at: %s\n", buffer);
    return true;
}

bool HasMSVCEnvironment(void)
{
    return GetEnvironmentVariableA("VCToolsVersion", NULL, 0) != 0;
}

// TODO: This only sets environment variables for as long as the `cake` process
// is running, which means vcvars must be invoked every single time `cake` runs
// in a non-developer command prompt.
bool SetMSVCEnvironmentVars(void)
{
    char buffer[4096];

    const char *cmd = "\"" VCVARSPATH "\" >NUL 2>&1 && set";

    FILE *pipe = _popen(cmd, "r");
    if (pipe == NULL)
    {
        return false;
    }

    // BUG: fgets doesn't say if it couldn't fit an entire line into the buffer,
    // it just silently returns and leaves the rest of the line to be processed
    // by the next call. This is really bad, because if there is a particularly
    // long value in one of the environment vars, then it will be cut off and
    // therefore set improperly.
    // 
    // The buffer size is 4KB, so hopefully this doesn't happen in practice.

    while (fgets(buffer, sizeof(buffer), pipe) != NULL)
    {
        char *equ = strchr(buffer, '=');
        if (equ == NULL)
        {
            fprintf(stderr, "%s: warning: environment variable likely cut off!\n", cake_exe_name);
            continue;
        }

        *equ = '\0';

        char *name = buffer;
        char *value = equ + 1;

        size_t new_length = strlen(value);
        DWORD old_length = GetEnvironmentVariableA(name, NULL, 0);

        value[--new_length] = '\0'; // Remove newline

        // BUG: Length comparison isn't a complete test of whether a variable has changed.

        if (new_length == 0 && old_length == 0)
            continue;

        if (new_length != old_length || old_length == 0)
        {
            // printf("setting %s\n", name);
            SetEnvironmentVariableA(name, value);
        }
    }

    if (!feof(pipe))
    {
        // TODO: report what the error is
        fprintf(stderr, "%s: error while reading from child process\n", cake_exe_name);
        return false;
    }

    _pclose(pipe);

    return true;
}

#endif
