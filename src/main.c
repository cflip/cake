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
static enum BuildProfile build_profile = BUILD_PROFILE_NONE;

void PrintUsage(void)
{
    printf(
        "cake v" CAKE_VERSION_STRING "\n\n"
        "Usage: %s [global options] <target> [target options]...\n"
        "\nGlobal options:\n"
        "\t-A\tBuild all targets in `cake.ini`\n"
        "\t-L\tList available targets without building\n"
        "\t-d\tEnable debug build profile\n"
        "\t-r\tEnable release build profile\n"
        "\nTarget options:\n"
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
            case 'd':
                build_profile = BUILD_PROFILE_DEBUG;
                break;
            case 'r':
                build_profile = BUILD_PROFILE_RELEASE;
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

bool TargetIniSection(struct IniParserState *parser, const char *section)
{
    if (!parser->has_errors)
        parser->section_data = Target_Create(_strdup(section));
    return true;
}

bool TargetIniProperty(const struct IniParserState *parser, const char *key, const char *value)
{
    struct Target *last_target = (struct Target *)parser->section_data;

    if (strcmp(key, "src") == 0)
    {
        if (!parser->has_errors) Target_AddSource(last_target, _strdup(value));
    }
    else if (strcmp(key, "lib") == 0)
    {
        if (!parser->has_errors) Target_AddLibraries(last_target, _strdup(value));
    }
    else
    {
        fprintf(stderr, "%s:%zu: unknown property '%s'\n", parser->file, parser->line, key);
        return false;
    }
    
    return true;
}

bool LibraryIniSection(struct IniParserState *parser, const char *section)
{
    if (!parser->has_errors)
        parser->section_data = Library_Create(_strdup(section));
    return true;
}

bool LibraryIniProperty(const struct IniParserState *parser, const char *key, const char *value)
{
    struct Library *lib = (struct Library *)parser->section_data;

    if (!parser->has_errors && lib == NULL)
    {
        fprintf(stderr, "%s:%zu: property '%s' missing section\n", parser->file, parser->line, key);
        return false;
    }

    if (strcmp(key, "include") == 0)
    {
        if (!parser->has_errors) lib->include_path = _strdup(value);
    }
    else if (strcmp(key, "libpath") == 0)
    {
        if (!parser->has_errors) lib->library_path = _strdup(value);
    }
    else if (strcmp(key, "libfile") == 0)
    {
        if (!parser->has_errors) lib->library_file = _strdup(value);
    }
    else if (strcmp(key, "subsystem") == 0)
    {
        for (int i = 0; i < SUBSYSTEM_WINDOWS; i++)
        {
            if (strcmp(SUBSYSTEM_NAMES[i], value) == 0)
            {
                if (!parser->has_errors) lib->subsystem = i + 1;
                return true;
            }
        }
        fprintf(stderr, "%s:%zu: unknown subsystem type '%s'\n", parser->file, parser->line, value);
        return false;
    }
    else
    {
        fprintf(stderr, "%s:%zu: unknown property '%s'\n", parser->file, parser->line, key);
        return false;
    }

    return true;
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

    if (INI_ParseFile(libraries_path, LibraryIniSection, LibraryIniProperty) == INI_RESULT_ERROR)
    {
        fprintf(stderr, "%s: library configuration file has errors\n", cake_exe_name);
        return EXIT_FAILURE;
    }
    if (INI_ParseFile("cake.ini", TargetIniSection, TargetIniProperty) == INI_RESULT_ERROR)
    {
        fprintf(stderr, "%s: build configuration file has errors\n", cake_exe_name);
        return EXIT_FAILURE;
    }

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
        for (const struct Target *target = cake_first_target; target != NULL; target = target->next)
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

    if (!DoBuild(build_profile, cake_task == CAKE_TASK_BUILD_ALL))
    {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
