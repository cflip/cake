#include "cake.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *cake_exe_name = NULL;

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
    return Target_Create(strdup(section));
}

void HandleKeyValue(void *section_data, const char *key, const char *value)
{
    struct Target *last_target = (struct Target *)section_data;

    if (strcmp(key, "src") == 0)
    {
        Target_AddSource(last_target, strdup(value));
    }
    else if (strcmp(key, "lib") == 0)
    {
        Target_AddLibraries(last_target, strdup(value));
    }
    else
    {
        // TODO: This should also print file and line number
        fprintf(stderr, "%s: unknown property '%s'\n", cake_exe_name, key);
    }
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

int BuildTarget(const struct Target *target, const char *compiler, struct CompilerOptions cflags, struct LinkerOptions lflags)
{
    struct CmdBuffer cmd = Cmd_Init();

    struct CmdBuffer ccmd = Cmd_Init();
    struct CmdBuffer lcmd = Cmd_Init();

    int retval;

    printf("\nbuilding %s\n", target->name);

    if (target->library && strcmp(target->library, "sdl3") == 0)
    {
        cflags.include_path = "E:\\Code\\SDL3-3.4.20\\include";
        lflags.subsystem = SUBSYSTEM_WINDOWS;
        // TODO: Host platform may not match the compiler/target platform architecture; there should be other checks/configs.
        // TODO: Probably a good idea to cache this value
        switch (OS_GetCPUArch())
        {
        case CPU_ARCH_X86:
            lflags.library_path = "E:\\Code\\SDL3-3.4.20\\lib\\x86";
            break;
        case CPU_ARCH_X64:
            lflags.library_path = "E:\\Code\\SDL3-3.4.20\\lib\\x64";
            break;
        case CPU_ARCH_UNKNOWN:
            return 1;
        }
        lflags.library_file = "SDL3.lib";
    }

    FormatCompilerFlags(&cflags, &ccmd);
    FormatLinkerFlags(&lflags, &lcmd);

    printf("CFLAGS:   %s\n", ccmd.text);
    printf("LFLAGS:   %s\n", lcmd.text);

    Cmd_Append(&cmd, compiler);
    Cmd_Append(&cmd, ccmd.text);

    if (target->source != NULL)
    {
        Cmd_AppendFmt(&cmd, "/Fe%s", target->name);
        Cmd_Append(&cmd, target->source);
    }
    else
    {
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
    cake_exe_name = argv[0];

    INI_ParseFile("cake.ini", HandleSection, HandleKeyValue);

    if (ParseArgs(argv) != 0)
    {
        // TODO: Print usage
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
        .object_path = ".build\\",
    };

    struct LinkerOptions lflags = { 0 };

    if (cflags.object_path)
    {
        if (!OS_CreateDirectory(cflags.object_path))
        {
            fprintf(stderr, "%s: unable to create build dir\n", cake_exe_name);
            return EXIT_FAILURE;
        }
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
