#include <Windows.h>

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *program_name = NULL;

////////////////////////////////////////////////////////////////////////////////
// MSVC Environment handling
////////////////////////////////////////////////////////////////////////////////

#define VCVARSPATH "C:\\Program Files\\Microsoft Visual Studio\\18\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat"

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
            fprintf(stderr, "%s: warning: environment variable likely cut off!\n", program_name);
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
        fprintf(stderr, "%s: error while reading from child process\n", program_name);
        return false;
    }

    _pclose(pipe);

    return true;
}


////////////////////////////////////////////////////////////////////////////////
// Command buffer
////////////////////////////////////////////////////////////////////////////////

#define CMD_INITIAL_CAPACITY 512

struct CmdBuffer
{
    char  *text;
    size_t length;
    size_t capacity;
};

static void Cmd_Add(struct CmdBuffer *cmd, const char *string)
{
    size_t count = strnlen_s(string, cmd->capacity);   
    if ((cmd->length + count) >= cmd->capacity)
    {
        size_t old_capacity = cmd->capacity;
        cmd->capacity *= 2;
        cmd->text = realloc(cmd->text, cmd->capacity);
        // I don't trust that realloc leaves memory blank
        memset(cmd->text + old_capacity, '\0', cmd->capacity - old_capacity);
    }
    memcpy(cmd->text + cmd->length, string, count);
    cmd->length += count;
}

struct CmdBuffer Cmd_Init(void)
{
    struct CmdBuffer result = {
        .text = calloc(1, CMD_INITIAL_CAPACITY),
        .length = 0,
        .capacity = CMD_INITIAL_CAPACITY, // Space for null terminator
    };
    return result;
}

void Cmd_Free(struct CmdBuffer *cmd)
{
    free(cmd->text);
}

void Cmd_Append(struct CmdBuffer *cmd, const char *option)
{
    if (cmd->length > 0)
    {
        Cmd_Add(cmd, " ");
    }
    Cmd_Add(cmd, option);
}

void Cmd_AppendFmt(struct CmdBuffer *cmd, const char *fmt, ...)
{
    char buffer[512];
    va_list args;

    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    Cmd_Append(cmd, buffer);
}

////////////////////////////////////////////////////////////////////////////////
// Command line formatting
////////////////////////////////////////////////////////////////////////////////

struct CompilerOptions
{
    bool enable_warnings;
    char *object_path;
    char *include_path;
};

void FormatCompilerFlags(const struct CompilerOptions *options, struct CmdBuffer *cmd)
{
    Cmd_Append(cmd, "/nologo");

    if (options->object_path)
    {
        Cmd_AppendFmt(cmd, "/Fo%s", options->object_path);
    }

    if (options->enable_warnings)
    {
        Cmd_Append(cmd, "/W3 /WL");
    }

    if (options->include_path != NULL)
    {
        Cmd_AppendFmt(cmd, "/I%s", options->include_path);
    }
}

// Values that can be accepted by the /SUBSYTEM flag for link.exe; the Type of executable file that the linker should generate.
// This is a bit overkill, realistically it'll just be CONSOLE or WINDOWS for what I use this build system for.
enum WindowsSubsystemType
{
    SUBSYSTEM_UNSPECIFIED,
    SUBSYSTEM_BOOT_APPLICATION,
    SUBSYSTEM_CONSOLE,
    SUBSYSTEM_EFI_APPLICATION,
    SUBSYSTEM_EFI_BOOT_SERVICE_DRIVER,
    SUBSYSTEM_EFI_ROM,
    SUBSYSTEM_EFI_RUNTIME_DRIVER,
    SUBSYSTEM_NATIVE,
    SUBSYSTEM_POSIX,
    SUBSYSTEM_WINDOWS,
};

const char *SUBSYSTEM_NAMES[] = {
    "BOOT_APPLICATION",
    "CONSOLE",
    "EFI_APPLICATION",
    "EFI_BOOT_SERVICE_DRIVER",
    "EFI_ROM",
    "EFI_RUNTIME_DRIVER",
    "NATIVE",
    "POSIX",
    "WINDOWS",
};

struct LinkerOptions
{
    enum WindowsSubsystemType subsystem;
    char *library_path;
    char *library_file;
};

void FormatLinkerFlags(const struct LinkerOptions *options, struct CmdBuffer *cmd)
{
    if (options->subsystem != SUBSYSTEM_UNSPECIFIED)
    {
        Cmd_AppendFmt(cmd, "/SUBSYSTEM:%s", SUBSYSTEM_NAMES[options->subsystem - 1]);
    }

    if (options->library_path)
    {
        Cmd_AppendFmt(cmd, "/LIBPATH:%s", options->library_path);
    }

    if (options->library_file)
    {
        Cmd_Append(cmd, options->library_file);
    }
}

////////////////////////////////////////////////////////////////////////////////
// Main
////////////////////////////////////////////////////////////////////////////////

struct Target
{
    struct Target *next;
    char *name;
    char *source;
    char *library;
};

int ParseArgs(struct Target *target, char *argv[])
{
    for (char **argp = &argv[1]; *argp != NULL; argp++)
    {
        char *arg = *argp;

        if (arg[0] == '-')
        {
            switch (arg[1])
            {
            case 'l':
                target->library = *(++argp);
                break;
            case 's':
                target->source = *(++argp);
                break;
            default:
                fprintf(stderr, "%s: unknown option '%c'\n", program_name, arg[1]);
                return 1;
            }
        }
        else
        {
            target->name = arg;
            // last_target = arg;
        }
    }

    return 0;
}

int BuildTarget(const struct Target *target, const char *compiler, const char *cflags, const char *lflags)
{
    struct CmdBuffer cmd = Cmd_Init();
    int retval;

    printf("building %s\n", target->name);

    Cmd_Append(&cmd, compiler);
    Cmd_Append(&cmd, cflags);

    if (target->source != NULL)
    {
        Cmd_AppendFmt(&cmd, "/Fe%s", target->name);
        Cmd_Append(&cmd, target->source);
    }
    else
    {
        Cmd_AppendFmt(&cmd, "%s.c", target->name);
    }

    if (lflags != NULL)
    {
        Cmd_Append(&cmd, "/link");
        Cmd_Append(&cmd, lflags);
    }

    retval = system(cmd.text);
    if (retval != 0)
    {
        fprintf(stderr, "%s: %s returned %d, quitting\n", program_name, compiler, retval);
        return retval;
    }

    Cmd_Free(&cmd);

    return 0;
}

int main(int argc, char *argv[])
{
    struct Target target = { 0 };

    program_name = argv[0];

    if (ParseArgs(&target, argv) != 0)
    {
        // TODO: Print usage
        return EXIT_FAILURE;
    }

    if (target.name == NULL)
    {
        fprintf(stderr, "%s: no targets specified\n", program_name);
        return EXIT_FAILURE;
    }

    if (!HasMSVCEnvironment())
    {
        printf("adding MSVC tools to environment...\n");
        if (!SetMSVCEnvironmentVars())
        {
            return EXIT_FAILURE;
        }
    }

    struct CompilerOptions cflags = {
        .enable_warnings = true,
        .object_path = ".build\\",
    };

    struct LinkerOptions lflags = { 0 };

    if (cflags.object_path)
    {
        // TODO: Check that this path can be a dir and that this function succeeded
        CreateDirectoryA(cflags.object_path, NULL);
    }

    if (target.library && strcmp(target.library, "sdl3") == 0)
    {
        cflags.include_path = "E:\\Code\\SDL3-3.4.20\\include";
        lflags.subsystem = SUBSYSTEM_WINDOWS;
        lflags.library_path = "E:\\Code\\SDL3-3.4.20\\lib\\x86";
        lflags.library_file = "SDL3.lib";
    }

    struct CmdBuffer ccmd = Cmd_Init();
    struct CmdBuffer lcmd = Cmd_Init();

    FormatCompilerFlags(&cflags, &ccmd);
    FormatLinkerFlags(&lflags, &lcmd);

    const char *compiler = "cl";

    printf("COMPILER: %s\n", compiler);
    printf("CFLAGS:   %s\n", ccmd.text);
    printf("LFLAGS:   %s\n", lcmd.text);

    BuildTarget(&target, compiler, ccmd.text, lcmd.length > 0 ? lcmd.text : NULL);

    return EXIT_SUCCESS;
}
