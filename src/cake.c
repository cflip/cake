#include "cake.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *cake_exe_name = NULL;
char cake_config_path[CAKE_MAX_PATH];

enum CakeTask
{
    CAKE_TASK_BUILD,
    CAKE_TASK_BUILD_ALL,
    CAKE_TASK_LIST_TARGETS,
};

static enum CakeTask cake_task = CAKE_TASK_BUILD;

static bool had_cmdline_targets = false;

void *HandleSection(const char *section)
{
    return Target_Create(_strdup(section));
}

void HandleKeyValue(void *section_data, const char *key, const char *value)
{
    struct Target *last_target = (struct Target *)section_data;

    if (strcmp(key, "src") == 0)
    {
        Target_AddSource(last_target, _strdup(value));
    }
    else if (strcmp(key, "lib") == 0)
    {
        Target_AddLibraries(last_target, _strdup(value));
    }
    else
    {
        // TODO: This should also print file and line number
        fprintf(stderr, "%s: unknown property '%s'\n", cake_exe_name, key);
    }
}

void PrintUsage(void)
{
    printf(
        "Usage: %s [global options] <target> [target options]...\n\n"
        "Global options:\n"
        "\t-A\tBuild all targets in `cake.ini`\n"
        "\t-L\tList available targets without building\n\n"
        "Target options:\n"
        "\t-s [src]\tSpecify name of source file(s)\n"
        "\t-l [lib]\tAdd a library, or multiple libraries separated by commas\n"
        , cake_exe_name);
}

int ParseArgs(char *argv[])
{
    struct Target *last_target = NULL;

    for (char **argp = &argv[1]; *argp != NULL; argp++)
    {
        char *arg = *argp;
    
        if (arg[0] == '-')
        {
            switch (arg[1])
            {
            // TODO: What do to if multiple tasks are given? Do them all or error?
            case 'A':
                cake_task = CAKE_TASK_BUILD_ALL;
                break;
            case 'L':
                cake_task = CAKE_TASK_LIST_TARGETS;
                break;

            case 'l':
                Target_AddLibraries(last_target, *(++argp));
                break;
            case 's':
                Target_AddSource(last_target, *(++argp));
                break;
            default:
                fprintf(stderr, "%s: unknown option '%c'\n", cake_exe_name, arg[1]);
                return 1;
            }
        }
        else
        {
            last_target = Target_FindOrCreate(arg);
            // Targets specified on the command line are always built
            last_target->needs_build = true;
            had_cmdline_targets = true;
        }
    }

    return 0;
}

struct Library
{
    struct Library *next;
    char const *name;
    char *include_path;
    char *library_path;
    char *library_file;
    enum WindowsSubsystemType subsystem;
};

static struct Library *libraries = NULL;

void *AddLibrarySection(const char *section)
{
    struct Library *lib;

    lib = malloc(sizeof(struct Library));

    memset(lib, 0, sizeof(struct Library));

    lib->next = libraries;
    lib->name = _strdup(section);

    libraries = lib;

    return lib;
}

void AddLibraryProperty(void *section_data, const char *key, const char *value)
{
    struct Library *lib = (struct Library *)section_data;

    if (section_data == NULL)
    {
        fprintf(stderr, "%s: property '%s' missing section\n", cake_exe_name, key);
        return;
    }

    if (strcmp(key, "include") == 0)
    {
        lib->include_path = _strdup(value);
    }
    else if (strcmp(key, "libpath") == 0)
    {
        lib->library_path = _strdup(value);
    }
    else if (strcmp(key, "libfile") == 0)
    {
        lib->library_file = _strdup(value);
    }
    else if (strcmp(key, "subsystem") == 0)
    {
        for (int i = 0; i < SUBSYSTEM_WINDOWS; i++)
        {
            if (strcmp(SUBSYSTEM_NAMES[i], value) == 0)
            {
                lib->subsystem = i + 1;
                return;
            }
        }
        fprintf(stderr, "%s: unknown subsystem type '%s'\n", lib->name, value);
    }
    else
    {
        fprintf(stderr, "%s: unknown property '%s'\n", lib->name, key);
    }
}

struct Library *FindLibraryByName(const char *name)
{
    for (struct Library *lib = libraries; lib != NULL; lib = lib->next)
    {
        if (strcmp(lib->name, name) == 0)
            return lib;
    }
    return NULL;
}

bool AddTargetLibraries(const struct Target *target, struct CmdBuffer *cflags, struct CmdBuffer *lflags)
{
    char *strtok_ctx = NULL;
    char *lib_name = strtok_s(target->libraries, " ,", &strtok_ctx);

    while (lib_name != NULL)
    {
        struct Library *lib = FindLibraryByName(lib_name);
        if (lib == NULL)
        {
            fprintf(stderr, "%s: target '%s' has unknown library '%s'\n", cake_exe_name, target->name, lib_name);
            return false;
        }

        // TODO: cl.exe-specific command line flags here
        // I need to do a larger refactor where compiler options are added directly from multiple sources,
        // rather than being accumulated in a struct in memory.
        if (lib->include_path)
            Cmd_AppendFmt(cflags, "/I%s", lib->include_path);
        if (lib->library_path)
            Cmd_AppendFmt(lflags, "/LIBPATH:%s", lib->library_path);
        if (lib->library_file)
            Cmd_Append(lflags, lib->library_file);
        if (lib->subsystem != SUBSYSTEM_UNSPECIFIED)
        {
            // assert(lib->subsystem > SUBSYSTEM_UNSPECIFIED && lib->subsystem <= SUBSYSTEM_WINDOWS);
            Cmd_AppendFmt(lflags, "/SUBSYSTEM:%s", SUBSYSTEM_NAMES[lib->subsystem - 1]);
        }

        lib_name = strtok_s(NULL, " ,", &strtok_ctx);
    }

    return true;
}

int BuildTarget(const struct Target *target, const char *compiler, struct CompilerOptions cflags, struct LinkerOptions lflags)
{
    struct CmdBuffer cmd = Cmd_Init();

    struct CmdBuffer ccmd = Cmd_Init();
    struct CmdBuffer lcmd = Cmd_Init();

    int retval;

    printf("\nbuilding %s\n", target->name);

    FormatCompilerFlags(&cflags, &ccmd);
    FormatLinkerFlags(&lflags, &lcmd);

    if (target->libraries != NULL && !AddTargetLibraries(target, &ccmd, &lcmd))
    {
        return 1;
    }
    
    printf("CFLAGS:   %s\n", ccmd.text);
    printf("LFLAGS:   %s\n", lcmd.text);

    Cmd_Append(&cmd, compiler);
    Cmd_Append(&cmd, ccmd.text);

    if (target->source != NULL)
    {
        Cmd_AppendFmt(&cmd, "/Fe%s%s", cflags.binary_path, target->name);
        Cmd_Append(&cmd, target->source);
    }
    else
    {
        Cmd_AppendFmt(&cmd, "/Fe%s", cflags.binary_path);
        Cmd_AppendFmt(&cmd, "%s.c", target->name);
    }

    if (lcmd.length > 0)
    {
        Cmd_Append(&cmd, "/link");
        Cmd_Append(&cmd, lcmd.text);
    }

    retval = system(cmd.text);
    if (retval != 0)
    {
        fprintf(stderr, "%s: %s returned %d, quitting\n", cake_exe_name, compiler, retval);
        return retval;
    }

    Cmd_Free(&cmd);
    Cmd_Free(&ccmd);
    Cmd_Free(&lcmd);

    return 0;
}

int main(int argc, char *argv[])
{
    char libraries_path[256];
    cake_exe_name = argv[0];

    OS_GetConfigPath(cake_config_path);
    if (
        strncpy_s(libraries_path, sizeof(libraries_path), cake_config_path, sizeof(libraries_path)) == STRUNCATE ||
        strncat_s(libraries_path, sizeof(libraries_path), "/libraries.ini", sizeof(libraries_path)) == STRUNCATE)
    {
        fprintf(stderr, "%s: library config path truncated to '%s'\n", cake_exe_name, libraries_path);
    }

    INI_ParseFile(libraries_path, AddLibrarySection, AddLibraryProperty);

    INI_ParseFile("cake.ini", HandleSection, HandleKeyValue);

    if (ParseArgs(argv) != 0)
    {
        PrintUsage();
        return EXIT_FAILURE;
    }

    if (cake_first_target == NULL)
    {
        fprintf(stderr, "%s: no targets specified\n", cake_exe_name);
        return EXIT_FAILURE;
    }

    if (cake_task == CAKE_TASK_LIST_TARGETS)
    {
        printf("Available targets:\n\n");
        for (struct Target *target = cake_first_target; target != NULL; target = target->next)
        {
            printf("%s\n", target->name);
        }
        return EXIT_SUCCESS;
    }

    if (!had_cmdline_targets)
    {
        // Default to building the first target in the build script if the user didn't specify a target.
        cake_first_target->needs_build = true;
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
        .binary_path = ".bin\\",
        .object_path = ".build\\",
    };

    struct LinkerOptions lflags = { 0 };

    if (cflags.binary_path != NULL && !OS_CreateDirectory(cflags.binary_path))
    {
        fprintf(stderr, "%s: unable to create binary dir '%s'\n", cake_exe_name, cflags.binary_path);
        return EXIT_FAILURE;
    }

    if (cflags.object_path != NULL && !OS_CreateDirectory(cflags.object_path))
    {
        fprintf(stderr, "%s: unable to create build dir '%s'\n", cake_exe_name, cflags.object_path);
        return EXIT_FAILURE;
    }

    const char *compiler = "cl";
    printf("COMPILER: %s\n", compiler);

    for (struct Target *target = cake_first_target; target != NULL; target = target->next)
    {
        if (cake_task != CAKE_TASK_BUILD_ALL && !target->needs_build)
            continue;
        BuildTarget(target, compiler, cflags, lflags);
    }

    return EXIT_SUCCESS;
}
