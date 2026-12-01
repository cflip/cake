#include "cake.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *cake_exe_name = NULL;

static struct Target *target_head = NULL;

struct Target
{
    struct Target *next;
    char *name;
    char *source;
    char *library;
};

int ParseArgs(char *argv[])
{
    struct Target *last_target = NULL;

    for (char **argp = &argv[1]; *argp != NULL; argp++)
    {
        char *arg = *argp;
    
        if (arg[0] == '-')
        {
            // TODO: If `last_target == NULL`, then these should be global options
            if (last_target == NULL)
                continue;

            switch (arg[1])
            {
            case 'l':
                last_target->library = *(++argp);
                break;
            case 's':
                last_target->source = *(++argp);
                break;
            default:
                fprintf(stderr, "%s: unknown option '%c'\n", cake_exe_name, arg[1]);
                return 1;
            }
        }
        else
        {
            // Adding to the head of the list is a lot simpler, but since the
            // list should be in the same order as specified on the command
            // line, we add to the end here.
            struct Target *target = malloc(sizeof(struct Target));
            target->next = NULL;
            target->name = arg;
            target->source = NULL;
            target->library = NULL;

            if (target_head == NULL)
            {
                target_head = target;
            }
            if (last_target != NULL)
            {
                last_target->next = target;
            }
            last_target = target;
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
        lflags.library_path = "E:\\Code\\SDL3-3.4.20\\lib\\x64";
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

    if (ParseArgs(argv) != 0)
    {
        // TODO: Print usage
        return EXIT_FAILURE;
    }

    if (target_head == NULL)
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

    const char *compiler = "cl";
    printf("COMPILER: %s\n", compiler);

    for (struct Target *target = target_head; target != NULL; target = target->next)
    {
        BuildTarget(target, compiler, cflags, lflags);
    }

    return EXIT_SUCCESS;
}
