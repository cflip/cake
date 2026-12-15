#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

////////////////////////////////////////////////////////////////////////////////

#define CAKE_VERSION_MAJOR 0
#define CAKE_VERSION_MINOR 2
#define CAKE_VERSION_PATCH 1

#define STRINGIFY(x) #x
#define MAKE_VERSION_STRING(maj, min, pat) STRINGIFY(maj) "." STRINGIFY(min) "." STRINGIFY(pat)

#define CAKE_VERSION_STRING MAKE_VERSION_STRING(CAKE_VERSION_MAJOR, CAKE_VERSION_MINOR, CAKE_VERSION_PATCH)

#ifdef _WIN32
#define CAKE_PLATFORM_WINDOWS
#define CAKE_PATHSEP_STR "\\"
#else
#define CAKE_PLATFORM_LINUX
#define CAKE_PATHSEP_STR "/"
#endif

#define CAKE_MAX_PATH 260

////////////////////////////////////////////////////////////////////////////////

extern const char *cake_exe_name; // argv[0]
extern char cake_config_path[CAKE_MAX_PATH];

////////////////////////////////////////////////////////////////////////////////

//
// cmdbuf.c
//

typedef struct
{
    char  *text;
    size_t length;
    size_t capacity;
} sCmdBuffer;

sCmdBuffer Cmd_Init(void);
void Cmd_Free(sCmdBuffer *cmd);

void Cmd_Append(sCmdBuffer *cmd, const char *option);
void Cmd_AppendFmt(sCmdBuffer *cmd, const char *fmt, ...);

//
// parse_ini.c
//

typedef enum
{
    INI_RESULT_OK,
    INI_RESULT_ERROR,
    INI_RESULT_NO_FILE,
} eIniParseResult;

typedef struct
{
    void *section_data;
    const char *file;
    size_t line;
    bool has_errors;
} sIniParserState;

// NOTE: Strings passed here are temporary
typedef bool (*IniSectionCallback)(sIniParserState *, const char *section);
typedef bool (*IniPropertyCallback)(const sIniParserState *, const char *key, const char *value);

eIniParseResult INI_ParseFile(const char *filename, IniSectionCallback section_callback, IniPropertyCallback prop_callback);

//
// util_str.c
//

size_t StrCopy(char *dst, const char *src, size_t max);
size_t StrConcat(char *dst, const char *src, size_t max);
char *StrDup(const char *tmp_string);

char *StrFind(char *string, char c);
char *StrSplitIter(char *string, const char *delims, char **save);

char *StrTrimStart(char *str);
void StrTrimEnd(char *str);

//
// build.c
//

typedef struct
{
    bool enable_optimization;
    bool enable_debug_info;
    bool enable_asan;
    bool enable_warnings;
    char *binary_path;
    char *object_path;
} sCompilerOptions;

// Values that can be accepted by the /SUBSYTEM flag for link.exe; the Type of executable file that the linker should generate.
// This is a bit overkill, realistically it'll just be CONSOLE or WINDOWS for what I use this build system for.
typedef enum 
{
    SUBSYSTEM_UNSPECIFIED,
    SUBSYSTEM_BOOT_APPLICATION,
    SUBSYSTEM_CONSOLE,
    SUBSYSTEM_EFI_APPLICATION,
    SUBSYSTEM_EFI_BOOT_SERVICE_DRIVER,
    SUBSYSTEM_EFI_ROM,
    SUBSYSTEM_EFI_RUNTIME_DRIVER,
    SUBSYSTEM_NATIVE,
    SUBSYSTEM_POSIX,
    SUBSYSTEM_WINDOWS,
} eWindowsSubsystemType;
extern const char *SUBSYSTEM_NAMES[];

typedef struct
{
    eWindowsSubsystemType subsystem;
} sLinkerOptions;

typedef enum
{
	COMPILER_MSVC,
	COMPILER_GCC
} eCompilerId;

typedef enum
{
    BUILD_PROFILE_NONE, // Nothing extra is specified to the compiler
    BUILD_PROFILE_DEBUG,
    BUILD_PROFILE_RELEASE
} eBuildProfile;

bool DoBuild(eCompilerId compiler_id, eBuildProfile default_profile, bool build_all_targets);

//
// library.c
//

typedef struct Library
{
    struct Library *next;
    char const *name;
    char *include_path;
    char *library_path;
    char *library_file;
    eWindowsSubsystemType subsystem;
} sLibrary;

extern sLibrary *cake_first_library;

sLibrary *Library_Create(const char *name);
sLibrary *Library_Find(const char *name);

//
// osutil.c
//

enum CPUArch
{
    CPU_ARCH_UNKNOWN,
    CPU_ARCH_X86,
    CPU_ARCH_X64,
};

bool OS_CreateDirectory(const char *path);
enum CPUArch OS_GetCPUArch(void);
void OS_GetConfigPath(char *path);

//
// msvc.c
//

#if defined(CAKE_PLATFORM_WINDOWS)

bool HasGccOnPath();

bool HasMSVCEnvironment(void);
bool SetMSVCEnvironmentVars(void);

#endif

//
// target.c
//

typedef struct Target
{
    struct Target *next;
    char *name;
    char *source;
    // May contain multiple libraries comma separated
    char *libraries;
    eBuildProfile build_profile;
    bool needs_build;
} sTarget;

sTarget *Target_Create(char *name);
sTarget *Target_Find(const char *name);
sTarget *Target_FindOrCreate(char *name);

extern sTarget *cake_first_target;
