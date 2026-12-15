#include "cake.h"

#include <stdio.h>

// TODO: How should truncation be handled?
#define CAKE_MAX_LINE 256

eIniParseResult INI_ParseFile(const char *filename, IniSectionCallback section_callback, IniPropertyCallback prop_callback)
{
    sIniParserState state = {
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
            char *end = StrFind(head, ']');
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
            char *equ = StrFind(head, '=');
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
