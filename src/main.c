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
static eBuildProfile default_build_profile = BUILD_PROFILE_NONE;
#if defined(CAKE_PLATFORM_WINDOWS)
static eCompilerId default_compiler = COMPILER_MSVC;
#else
static eCompilerId default_compiler = COMPILER_GCC;
#endif

void PrintUsage(void)
{
    printf(
        "cake v" CAKE_VERSION_STRING "\n\n"
        "Usage: %s [options] <target> [target options]...\n"
        "\nTasks:\n"
        "\t-A\tBuild all available targets\n"
        "\t-L\tList all available targets without building\n"
        "\nBuild options:\n"
        "\t-d\tEnable debug build profile\n"
        "\t-r\tEnable release build profile\n"
        "\nTarget options:\n"
        "\t-s [src]\tSpecify name of source file(s)\n"
        "\t-l [lib]\tAdd a library, or multiple libraries separated by commas\n"
        , cake_exe_name);
}

static bool SetBuildProfile(sTarget *target, eBuildProfile profile)
{
    if (target != NULL)
    {
        if (target->build_profile != BUILD_PROFILE_NONE)
        {
            fprintf(stderr, "%s: only one build profile may be specified for '%s'\n", cake_exe_name, target->name);
            return false;
        }
        target->build_profile = profile;
    }
    else
    {
        if (default_build_profile != BUILD_PROFILE_NONE)
        {
            fprintf(stderr, "%s: only one global build profile may be specified\n", cake_exe_name);
            return false;
        }
        default_build_profile = profile;
    }
    return true;
}

bool ParseArgs(char *argv[])
{
    sTarget *last_target = NULL;

    for (char **argp = &argv[1]; *argp != NULL; argp++)
    {
        char *arg = *argp;
    
        if (arg[0] == '-')
        {
            // TODO: Allow multiple single-char options together with a single '-'

            switch (arg[1])
            {
            case 'A':
                if (cake_task != CAKE_TASK_BUILD)
                {
                    fprintf(stderr, "%s: -A: only one task may be specified\n", cake_exe_name);
                    return false;
                }
                cake_task = CAKE_TASK_BUILD_ALL;
                break;
            case 'L':
                if (cake_task != CAKE_TASK_BUILD)
                {
                    fprintf(stderr, "%s: -L: only one task may be specified\n", cake_exe_name);
                    return false;
                }
                cake_task = CAKE_TASK_LIST_TARGETS;
                break;
            case 'd':
                if (!SetBuildProfile(last_target, BUILD_PROFILE_DEBUG))
                    return false;
                break;
            case 'r':
                if (!SetBuildProfile(last_target, BUILD_PROFILE_RELEASE))
                    return false;
                break;

            case 'l':
                if (last_target == NULL)
                {
                    fprintf(stderr, "%s: -l specified without a target\n", cake_exe_name);
                    return false;
                }
                last_target->libraries = *(++argp);
                break;
            case 's':
                if (last_target == NULL)
                {
                    fprintf(stderr, "%s: -s specified without a target\n", cake_exe_name);
                    return false;
                }
                last_target->source = *(++argp);
                break;
            default:
                fprintf(stderr, "%s: unknown option '%c'\n", cake_exe_name, arg[1]);
                return false;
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

    return true;
}

bool TargetIniSection(sIniParserState *parser, const char *section)
{
    if (!parser->has_errors)
        parser->section_data = Target_Create(strdup(section));
    return true;
}

bool TargetIniProperty(const sIniParserState *parser, const char *key, const char *value)
{
    sTarget *last_target = (sTarget *)parser->section_data;

    // TODO: Some properties should be globally supported
    if (!parser->has_errors && last_target == NULL)
    {
        fprintf(stderr, "%s:%zu: property '%s' missing target\n", parser->file, parser->line, key);
        return false;
    }

    if (strcmp(key, "src") == 0)
    {
        if (!parser->has_errors) last_target->source = strdup(value);
    }
    else if (strcmp(key, "lib") == 0)
    {
        if (!parser->has_errors) last_target->libraries = strdup(value);
    }
    else
    {
        fprintf(stderr, "%s:%zu: unknown property '%s'\n", parser->file, parser->line, key);
        return false;
    }
    
    return true;
}

bool LibraryIniSection(sIniParserState *parser, const char *section)
{
    if (!parser->has_errors)
        parser->section_data = Library_Create(strdup(section));
    return true;
}

bool LibraryIniProperty(const sIniParserState *parser, const char *key, const char *value)
{
    sLibrary *lib = (sLibrary *)parser->section_data;

    if (!parser->has_errors && lib == NULL)
    {
        fprintf(stderr, "%s:%zu: property '%s' missing section\n", parser->file, parser->line, key);
        return false;
    }

    if (strcmp(key, "include") == 0)
    {
        if (!parser->has_errors) lib->include_path = strdup(value);
    }
    else if (strcmp(key, "libpath") == 0)
    {
        if (!parser->has_errors) lib->library_path = strdup(value);
    }
    else if (strcmp(key, "libfile") == 0)
    {
        if (!parser->has_errors) lib->library_file = strdup(value);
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
    // TODO: Eventually I'll need better path utils, and this crap can get replaced
    if (
#if defined(CAKE_PLATFORM_WINDOWS)
        strncpy_s(libraries_path, sizeof(libraries_path), cake_config_path, sizeof(libraries_path)) == STRUNCATE ||
        strncat_s(libraries_path, sizeof(libraries_path), "/libraries.ini", sizeof(libraries_path)) == STRUNCATE
#else
        strlcpy(libraries_path, cake_config_path, sizeof(libraries_path)) >= sizeof(libraries_path) ||
        strlcat(libraries_path, CAKE_PATHSEP_STR "libraries.ini", sizeof(libraries_path)) >= sizeof(libraries_path)
#endif
        )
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

    if (!ParseArgs(argv))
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
        for (const sTarget *target = cake_first_target; target != NULL; target = target->next)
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

#if defined(CAKE_PLATFORM_WINDOWS)
    // TODO: Implement some better logic for determining which compiler to use by default,
    //       and of course allow configuration on the command line.
    if (HasGccOnPath())
    {
        default_compiler = COMPILER_GCC;
    }
#endif

    if (!DoBuild(default_compiler, default_build_profile, cake_task == CAKE_TASK_BUILD_ALL))
    {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
