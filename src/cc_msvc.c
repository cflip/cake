#include "cake.h"

#include <assert.h>

void MsvcFormatSingleInvoke(struct CmdBuffer *cmd, const struct Target *target, const struct CmdBuffer *cflags, const struct CmdBuffer *lflags)
{
    Cmd_Append(cmd, "cl");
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
        Cmd_Append(cmd, "/link");
        Cmd_Append(cmd, lflags->text);
    }
}

void MsvcAddOptions(
    const struct Target *target,
    struct CmdBuffer *cflags, struct CmdBuffer *lflags,
    const struct CompilerOptions *cc_opts, const struct LinkerOptions *ld_opts)
{
    Cmd_Append(cflags, "/nologo");

    if (cc_opts->binary_path)
    {
        Cmd_AppendFmt(cflags, "/Fe%s%s", cc_opts->binary_path, target->name);
    }
    if (cc_opts->object_path)
    {
        Cmd_AppendFmt(cflags, "/Fo%s", cc_opts->object_path);
    }

    if (cc_opts->enable_warnings)
    {
        Cmd_Append(cflags, "/W3 /WL");
    }

    if (cc_opts->enable_optimization)
    {
        Cmd_Append(cflags, "/O2");
    }

    if (cc_opts->enable_debug_info)
    {
        Cmd_Append(cflags, "/Zi");
        // NOTE: Some of these compiler options need to add a linker flag as
        // well, once gcc support is added I'll decide how I feel about that.
        Cmd_Append(lflags, "/DEBUG");
    }

    if (cc_opts->enable_asan)
    {
        Cmd_Append(cflags, "/fsanitize=address");
    }

    if (ld_opts->subsystem != SUBSYSTEM_UNSPECIFIED)
    {
        assert(ld_opts->subsystem > SUBSYSTEM_UNSPECIFIED && ld_opts->subsystem <= SUBSYSTEM_WINDOWS);
        Cmd_AppendFmt(lflags, "/SUBSYSTEM:%s", SUBSYSTEM_NAMES[ld_opts->subsystem - 1]);
    }
}

void MsvcAddLibrary(struct CmdBuffer *cflags, struct CmdBuffer *lflags, const struct Library *lib)
{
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
}
