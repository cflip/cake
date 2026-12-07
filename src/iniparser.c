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

void INI_ParseFile(const char *filename, IniSectionCallback section_callback, IniPropertyCallback prop_callback)
{
    struct IniParserState state = {
        .section_data = NULL,
        .file = filename,
        .line = 0
    };

    FILE *fp = fopen(filename, "r");
    if (!fp)
    {
        return;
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
                fprintf(stderr, "%s:%zu: section missing closing square bracket\n", filename, state.line);
                StrTrimEnd(head);
            }
            else
                *end = '\0';
            state.section_data = section_callback(&state, head + 1);
            break;
        }
        default: {
            char *equ = strchr(head, '=');
            if (equ == NULL)
            {
                fprintf(stderr, "%s:%zu: key is missing value\n", filename, state.line);
                return;
            }

            *equ = '\0';    // split key and value over '='
            equ++;          // move equ head into value substring

            equ = StrTrimStart(equ);
            StrTrimEnd(equ);
            StrTrimEnd(head);

            prop_callback(&state, head, equ);
            break;
        }
        }
    }
    
    fclose(fp);
}
