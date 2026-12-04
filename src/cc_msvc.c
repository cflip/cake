#include "cake.h"

#include <assert.h>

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

void FormatLinkerFlags(const struct LinkerOptions *options, struct CmdBuffer *cmd)
{
    if (options->subsystem != SUBSYSTEM_UNSPECIFIED)
    {
        assert(options->subsystem > SUBSYSTEM_UNSPECIFIED && options->subsystem <= SUBSYSTEM_WINDOWS);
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
