#include "cake.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *cake_exe_name = NULL;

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
                fprintf(stderr, "%s: unknown option '%c'\n", cake_exe_name, arg[1]);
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
        fprintf(stderr, "%s: %s returned %d, quitting\n", cake_exe_name, compiler, retval);
        return retval;
    }

    Cmd_Free(&cmd);

    return 0;
}

int main(int argc, char *argv[])
{
    struct Target target = { 0 };

    cake_exe_name = argv[0];

    if (ParseArgs(&target, argv) != 0)
    {
        // TODO: Print usage
        return EXIT_FAILURE;
    }

    if (target.name == NULL)
    {
        fprintf(stderr, "%s: no targets specified\n", cake_exe_name);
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
        if (!OS_CreateDirectory(cflags.object_path))
        {
            fprintf(stderr, "%s: unable to create build dir\n", cake_exe_name);
            return EXIT_FAILURE;
        }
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
