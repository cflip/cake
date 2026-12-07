#include "cake.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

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

    char line[256];

    while (fgets(line, sizeof(line), fp) != NULL)
    {
        char *head = line;

        state.line++;

        while (isspace(*head)) head++;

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
                // Strip newline char, once again bounds checking is not needed
                // as this code is only reached if a '[' exists at the beginning.

                // BUG: Like below, this may remove a useful char if the last line doesn't have a newline.
                // In this case however, it only becomes an issue if there is a section header on the last
                // line, and it doesn't have a closing square bracket, which are both bad form for ini files.
                head[strlen(head)-1] = '\0';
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

            *equ = '\0';                    // split key and value over '='
            equ++;                          // move equ head into value substring
            while (isspace(*equ)) equ++;    // skip whitespace at start of value substring
            // Don't worry about out-of-bounds here, it's guaranteed that it will be a null byte before `equ`
            // BUG: If the last line in a file does not have a newline, this strips the last char of the value
            equ[strlen(equ)-1] = '\0';      // strip newline char from value

            // BUG: key substring may still have whitespace chars at the end
            prop_callback(&state, head, equ);
            break;
        }
        }
    }
    
    fclose(fp);
}
