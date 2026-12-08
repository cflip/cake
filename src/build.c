#include "cake.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static void ApplyBuildProfile(enum BuildProfile profile, struct CompilerOptions *cc_opts, struct LinkerOptions *ld_opts)
{
    switch (profile)
    {
    case BUILD_PROFILE_DEBUG:
        printf("using debug profile\n");
        cc_opts->enable_asan = true;
        cc_opts->enable_debug_info = true;
        break;
    case BUILD_PROFILE_RELEASE:
        printf("using release profile\n");
        cc_opts->enable_optimization = true;
        break;
    }
}

static bool AddTargetLibraries(const struct Target *target, struct CmdBuffer *cflags, struct CmdBuffer *lflags)
{
    char *strtok_ctx = NULL;
    const char *lib_name = strtok_r(target->libraries, " ,", &strtok_ctx);

    while (lib_name != NULL)
    {
        struct Library *lib = Library_Find(lib_name);
        if (lib == NULL)
        {
            fprintf(stderr, "%s: target '%s' has unknown library '%s'\n", cake_exe_name, target->name, lib_name);
            return false;
        }

        if (lib->include_path)
            Cmd_AppendFmt(cflags, "/I%s", lib->include_path);
        if (lib->library_path)
            Cmd_AppendFmt(lflags, "/LIBPATH:%s", lib->library_path);
        if (lib->library_file)
            Cmd_Append(lflags, lib->library_file);
        if (lib->subsystem != SUBSYSTEM_UNSPECIFIED)
        {
            assert(lib->subsystem > SUBSYSTEM_UNSPECIFIED && lib->subsystem <= SUBSYSTEM_WINDOWS);
            Cmd_AppendFmt(lflags, "/SUBSYSTEM:%s", SUBSYSTEM_NAMES[lib->subsystem - 1]);
        }

        lib_name = strtok_r(NULL, " ,", &strtok_ctx);
    }

    return true;
}

static bool BuildTarget(
    const struct Target *target, const char *compiler,
    struct CompilerOptions cc_opts, struct LinkerOptions ld_opts)
{
    // Part 1: Converting high level options to cflags and lflags

    // Regarding the separate `cflags` and `lflags` command buffers:
    // I have in mind that `cflags` will be generated once and passed to every
    // compiler invocation during an incremental build, and `lflags` is only
    // passed to the linker to create the final executable.

    printf("\nbuilding %s\n", target->name);

    struct CmdBuffer cflags = Cmd_Init();
    struct CmdBuffer lflags = Cmd_Init();

    ApplyBuildProfile(target->build_profile, &cc_opts, &ld_opts);

    Cmd_Append(&cflags, "/nologo");

    if (cc_opts.binary_path)
    {
        Cmd_AppendFmt(&cflags, "/Fe%s%s", cc_opts.binary_path, target->name);
    }
    if (cc_opts.object_path)
    {
        Cmd_AppendFmt(&cflags, "/Fo%s", cc_opts.object_path);
    }

    if (cc_opts.enable_warnings)
    {
        Cmd_Append(&cflags, "/W3 /WL");
    }

    if (cc_opts.enable_optimization)
    {
        Cmd_Append(&cflags, "/O2");
    }

    if (cc_opts.enable_debug_info)
    {
        Cmd_Append(&cflags, "/Zi");
        // NOTE: Some of these compiler options need to add a linker flag as
        // well, once gcc support is added I'll decide how I feel about that.
        Cmd_Append(&lflags, "/DEBUG");
    }

    if (cc_opts.enable_asan)
    {
        Cmd_Append(&cflags, "/fsanitize=address");
    }

    if (ld_opts.subsystem != SUBSYSTEM_UNSPECIFIED)
    {
        assert(ld_opts.subsystem > SUBSYSTEM_UNSPECIFIED && ld_opts.subsystem <= SUBSYSTEM_WINDOWS);
        Cmd_AppendFmt(&lflags, "/SUBSYSTEM:%s", SUBSYSTEM_NAMES[ld_opts.subsystem - 1]);
    }

    if (target->libraries != NULL && !AddTargetLibraries(target, &cflags, &lflags))
    {
        return true;
    }

    printf("CFLAGS:   %s\n", cflags.text);
    printf("LFLAGS:   %s\n", lflags.text);

    // Part 2: Putting the full command together from cflags and lflags
    // Will involve multiple compiler invocations once incremental builds are added

    struct CmdBuffer cmd = Cmd_Init();

    Cmd_Append(&cmd, compiler);
    Cmd_Append(&cmd, cflags.text);

    if (target->source != NULL)
    {
        Cmd_Append(&cmd, target->source);
    }
    else
    {
        Cmd_AppendFmt(&cmd, "%s.c", target->name);
    }

    if (lflags.length > 0)
    {
        Cmd_Append(&cmd, "/link");
        Cmd_Append(&cmd, lflags.text);
    }

    int retval = system(cmd.text);
    if (retval != 0)
    {
        fprintf(stderr, "%s: %s returned %d, quitting\n", cake_exe_name, compiler, retval);
        return false;
    }

    Cmd_Free(&cmd);
    Cmd_Free(&cflags);
    Cmd_Free(&lflags);

    return true;
}

bool DoBuild(enum BuildProfile default_profile, bool build_all_targets)
{
#if defined(CAKE_PLATFORM_WINDOWS)
    // TODO: This only needs to happen if we are using cl.exe specifically
    if (!HasMSVCEnvironment())
    {
        printf("adding MSVC tools to environment...\n");
        if (!SetMSVCEnvironmentVars())
        {
            return false;
        }
    }
#endif

    struct CompilerOptions cflags = {
        .enable_warnings = true,
        .binary_path = ".bin" CAKE_PATHSEP_STR ,
        .object_path = ".build" CAKE_PATHSEP_STR ,
    };

    struct LinkerOptions lflags = { 0 };

    if (cflags.binary_path != NULL && !OS_CreateDirectory(cflags.binary_path))
    {
        fprintf(stderr, "%s: unable to create binary dir '%s'\n", cake_exe_name, cflags.binary_path);
        return false;
    }

    if (cflags.object_path != NULL && !OS_CreateDirectory(cflags.object_path))
    {
        fprintf(stderr, "%s: unable to create build dir '%s'\n", cake_exe_name, cflags.object_path);
        return false;
    }

    const char *compiler = "cl";
    printf("COMPILER: %s\n", compiler);

    for (struct Target *target = cake_first_target; target != NULL; target = target->next)
    {
        if (!build_all_targets && !target->needs_build)
            continue;
        if (default_profile != BUILD_PROFILE_NONE && target->build_profile == BUILD_PROFILE_NONE)
            target->build_profile = default_profile;
        if (!BuildTarget(target, compiler, cflags, lflags))
            return false;
    }

    return true;
}
