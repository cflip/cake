#include "cake.h"

#include <assert.h>

void GccFormatSingleInvoke(sCmdBuffer *cmd, const sTarget *target, const sCmdBuffer *cflags, const sCmdBuffer *lflags)
{
    Cmd_Append(cmd, "gcc");
    Cmd_Append(cmd, cflags->text);

    if (target->source != NULL)
    {
        Cmd_Append(cmd, target->source);
    }
    else
    {
        Cmd_AppendFmt(cmd, "%s.c", target->name);
    }

    if (lflags->length > 0)
    {
        Cmd_Append(cmd, lflags->text);
    }
}

void GccAddOptions(
    const sTarget *target,
    sCmdBuffer *cflags, sCmdBuffer *lflags,
    const sCompilerOptions *cc_opts, const sLinkerOptions *ld_opts)
{

    if (cc_opts->binary_path)
    {
        Cmd_AppendFmt(cflags, "-o %s%s", cc_opts->binary_path, target->name);
    }

    // TODO: gcc doesn't emit object files unless instructed to do so, so no
    //       object path needs to be set for single-invoke compiles.

    if (cc_opts->enable_warnings)
    {
        Cmd_Append(cflags, "-Wall -Wextra -pedantic");
    }

    if (cc_opts->enable_optimization)
    {
        Cmd_Append(cflags, "-O2");
    }

    if (cc_opts->enable_debug_info)
    {
        Cmd_Append(cflags, "-ggdb");
    }

    if (cc_opts->enable_asan)
    {
        Cmd_Append(cflags, "-fsanitize=address");
    }

    // TODO: Windows subsystem ignored for now,
    //       Should use -mwindows or whatever else
}

void GccAddLibrary(sCmdBuffer *cflags, sCmdBuffer *lflags, const sLibrary *lib)
{
    if (lib->include_path)
        Cmd_AppendFmt(cflags, "-I%s", lib->include_path);
    if (lib->library_path)
        Cmd_AppendFmt(lflags, "-L%s", lib->library_path);
    if (lib->library_file)
        Cmd_Append(lflags, lib->library_file);

    // TODO: Windows subsystem ignored for now,
    //       Should use -mwindows or whatever else
}
