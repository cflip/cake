#include "cake.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

// TODO: How should truncation be handled?
#define CAKE_MAX_LINE 256

static char *StrTrimStart(char *str)
{
    while (isspace(*str)) str++;
    return str;
}

static void StrTrimEnd(char *str)
{
    // TODO: There's a more efficient way to write this function
    size_t len = strnlen_s(str, CAKE_MAX_LINE);
    char *end;
    for (end = str + len - 1; isspace(*end); end--)
    {
        if (end <= str)
            return;
    }
    // `end` is not on a space character when the loop exits
    end[1] = '\0';
}

enum IniParseResult INI_ParseFile(const char *filename, IniSectionCallback section_callback, IniPropertyCallback prop_callback)
{
    struct IniParserState state = {
        .section_data = NULL,
        .file = filename,
        .line = 0,
        .has_errors = false
    };

    FILE *fp = fopen(filename, "r");
    if (!fp)
    {
        return INI_RESULT_NO_FILE;
    }

    char line[CAKE_MAX_LINE];

    while (fgets(line, sizeof(line), fp) != NULL)
    {
        char *head = line;

        state.line++;

        head = StrTrimStart(head);

        switch (*head)
        {
        case '\0':
        case ';':
            continue;
        case '[': {
            char *end = strchr(head, ']');
            if (end == NULL)
            {
                fprintf(stderr, "%s:%zu: expected ']' closing section\n", filename, state.line);
                state.has_errors = true;
                continue;
            }
            else
                *end = '\0';
            if (!section_callback(&state, head + 1))
                state.has_errors = true;
            break;
        }
        default: {
            char *equ = strchr(head, '=');
            if (equ == NULL)
            {
                fprintf(stderr, "%s:%zu: expected key/value pair with '='\n", filename, state.line);
                state.has_errors = true;
                continue;
            }

            *equ = '\0';    // split key and value over '='
            equ++;          // move equ head into value substring

            equ = StrTrimStart(equ);
            StrTrimEnd(equ);
            StrTrimEnd(head);

            if (!prop_callback(&state, head, equ))
                state.has_errors = true;
            break;
        }
        }
    }
    
    fclose(fp);
    return state.has_errors ? INI_RESULT_ERROR : INI_RESULT_OK;
}
