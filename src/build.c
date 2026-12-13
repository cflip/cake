#include "cake.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void MsvcFormatSingleInvoke(sCmdBuffer *cmd, const sTarget *target, const sCmdBuffer *cflags, const sCmdBuffer *lflags);
extern void MsvcAddOptions(const sTarget *target, sCmdBuffer *cflags, sCmdBuffer *lflags, const sCompilerOptions *cc_opts, const sLinkerOptions *ld_opts);
extern void MsvcAddLibrary(sCmdBuffer *cflags, sCmdBuffer *lflags, const sLibrary *lib);

extern void GccFormatSingleInvoke(sCmdBuffer *cmd, const sTarget *target, const sCmdBuffer *cflags, const sCmdBuffer *lflags);
extern void GccAddOptions(const sTarget *target, sCmdBuffer *cflags, sCmdBuffer *lflags, const sCompilerOptions *cc_opts, const sLinkerOptions *ld_opts);
extern void GccAddLibrary(sCmdBuffer *cflags, sCmdBuffer *lflags, const sLibrary *lib);

typedef void (*fnFormatSingleInvoke)(sCmdBuffer *cmd, const sTarget *target, const sCmdBuffer *cflags, const sCmdBuffer *lflags);
typedef void (*fnAddOptions)(const sTarget *target, sCmdBuffer *cflags, sCmdBuffer *lflags, const sCompilerOptions *cc_opts, const sLinkerOptions *ld_opts);
typedef void (*fnAddLibrary)(sCmdBuffer *cflags, sCmdBuffer *lflags, const sLibrary *lib);

typedef struct
{
	const char *name;
	fnFormatSingleInvoke format_single_invoke;
	fnAddOptions add_options;
	fnAddLibrary add_library;
} sCompiler;

static const sCompiler compilers[] = {
	{ "msvc", MsvcFormatSingleInvoke, MsvcAddOptions, MsvcAddLibrary },
	{ "gcc",  GccFormatSingleInvoke, GccAddOptions, GccAddLibrary }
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

static void ApplyBuildProfile(eBuildProfile profile, sCompilerOptions *cc_opts, sLinkerOptions *ld_opts)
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

static bool AddTargetLibraries(const sTarget *target, const sCompiler *cc, sCmdBuffer *cflags, sCmdBuffer *lflags)
{
    char *strtok_ctx = NULL;
    const char *lib_name = strtok_r(target->libraries, " ,", &strtok_ctx);

    while (lib_name != NULL)
    {
        sLibrary *lib = Library_Find(lib_name);
        if (lib == NULL)
        {
            fprintf(stderr, "%s: target '%s' has unknown library '%s'\n", cake_exe_name, target->name, lib_name);
            return false;
        }

	cc->add_library(cflags, lflags, lib);

        lib_name = strtok_r(NULL, " ,", &strtok_ctx);
    }

    return true;
}

static bool BuildTarget(const sTarget *target, const sCompiler *cc, sCompilerOptions cc_opts, sLinkerOptions ld_opts)
{
    // Part 1: Converting high level options to cflags and lflags

    // Regarding the separate `cflags` and `lflags` command buffers:
    // I have in mind that `cflags` will be generated once and passed to every
    // compiler invocation during an incremental build, and `lflags` is only
    // passed to the linker to create the final executable.

    printf("\nbuilding %s\n", target->name);

    sCmdBuffer cflags = Cmd_Init();
    sCmdBuffer lflags = Cmd_Init();

    ApplyBuildProfile(target->build_profile, &cc_opts, &ld_opts);

    cc->add_options(target, &cflags, &lflags, &cc_opts, &ld_opts);

    if (target->libraries != NULL && !AddTargetLibraries(target, cc, &cflags, &lflags))
    {
        return true;
    }

    printf("CFLAGS:   %s\n", cflags.text);
    printf("LFLAGS:   %s\n", lflags.text);

    // Part 2: Putting the full command together from cflags and lflags
    // Will involve multiple compiler invocations once incremental builds are added

    sCmdBuffer cmd = Cmd_Init();

    cc->format_single_invoke(&cmd, target, &cflags, &lflags);

    int retval = system(cmd.text);
    if (retval != 0)
    {
        fprintf(stderr, "\n%s\n-> exit code %d, quitting\n", cmd.text, retval);
        return false;
    }

    Cmd_Free(&cmd);
    Cmd_Free(&cflags);
    Cmd_Free(&lflags);

    return true;
}

bool DoBuild(eCompilerId compiler_id, eBuildProfile default_profile, bool build_all_targets)
{
#if defined(CAKE_PLATFORM_WINDOWS)
    if (compiler_id == COMPILER_MSVC && !HasMSVCEnvironment())
    {
        printf("adding MSVC tools to environment...\n");
        if (!SetMSVCEnvironmentVars())
        {
            return false;
        }
    }
#endif

    sCompilerOptions cflags = {
        .enable_warnings = true,
        .binary_path = ".bin" CAKE_PATHSEP_STR,
        .object_path = ".build" CAKE_PATHSEP_STR,
    };

    sLinkerOptions lflags = { 0 };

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

    const sCompiler *compiler = &compilers[compiler_id];
    printf("COMPILER: %s\n", compiler->name);

    for (sTarget *target = cake_first_target; target != NULL; target = target->next)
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
