#include "cake.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CMD_INITIAL_CAPACITY 512

static void Cmd_Add(sCmdBuffer *cmd, const char *string)
{
    size_t count = strnlen(string, cmd->capacity);
    if ((cmd->length + count) >= cmd->capacity)
    {
        size_t old_capacity = cmd->capacity;
        cmd->capacity *= 2;
        cmd->text = realloc(cmd->text, cmd->capacity);
        // I don't trust that realloc leaves memory blank
        memset(cmd->text + old_capacity, '\0', cmd->capacity - old_capacity);
    }
    memcpy(cmd->text + cmd->length, string, count);
    cmd->length += count;
}

sCmdBuffer Cmd_Init(void)
{
    sCmdBuffer result = {
        .text = calloc(1, CMD_INITIAL_CAPACITY),
        .length = 0,
        .capacity = CMD_INITIAL_CAPACITY, // Space for null terminator
    };
    return result;
}

void Cmd_Free(sCmdBuffer *cmd)
{
    free(cmd->text);
}

void Cmd_Append(sCmdBuffer *cmd, const char *option)
{
    if (cmd->length > 0)
    {
        Cmd_Add(cmd, " ");
    }
    Cmd_Add(cmd, option);
}

void Cmd_AppendFmt(sCmdBuffer *cmd, const char *fmt, ...)
{
    char buffer[512];
    va_list args;

    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    Cmd_Append(cmd, buffer);
}
