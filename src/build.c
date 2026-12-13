#include "cake.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void MsvcFormatSingleInvoke(struct CmdBuffer *cmd, const struct Target *target, const struct CmdBuffer *cflags, const struct CmdBuffer *lflags);
extern void MsvcAddOptions(const struct Target *target, struct CmdBuffer *cflags, struct CmdBuffer *lflags, const struct CompilerOptions *cc_opts, const struct LinkerOptions *ld_opts);
extern void MsvcAddLibrary(struct CmdBuffer *cflags, struct CmdBuffer *lflags, const struct Library *lib);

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

	MsvcAddLibrary(cflags, lflags, lib);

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

    MsvcAddOptions(target, &cflags, &lflags, &cc_opts, &ld_opts);

    if (target->libraries != NULL && !AddTargetLibraries(target, &cflags, &lflags))
    {
        return true;
    }

    printf("CFLAGS:   %s\n", cflags.text);
    printf("LFLAGS:   %s\n", lflags.text);

    // Part 2: Putting the full command together from cflags and lflags
    // Will involve multiple compiler invocations once incremental builds are added

    struct CmdBuffer cmd = Cmd_Init();

    MsvcFormatSingleInvoke(&cmd, target, &cflags, &lflags);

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
        .binary_path = ".bin" CAKE_PATHSEP_STR,
        .object_path = ".build" CAKE_PATHSEP_STR,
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
