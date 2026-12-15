//
// util_str.c
//
// Safe string functions, because C standard library isn't very standard
//

#include "cake.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

size_t StrLenMax(const char *str, size_t max)
{
    size_t count = 0;
    while (count < max && str[count] != '\0')
        count++;
    return count;
}

size_t StrCopy(char *dst, const char *src, size_t max)
{
    size_t offset = 0;
    while (offset < max)
    {
        dst[offset] = src[offset];
        if (src[offset] == '\0')
            break;
        offset++;
    }
    return offset;
}

size_t StrConcat(char *dst, const char *src, size_t max)
{
    size_t dst_offs = StrLenMax(dst, max);
    size_t count;
    for (count = 0; (dst_offs + count) < max; count++)
    {
        dst[dst_offs + count] = src[count];
        if (src[count] == '\0')
            break;
    }
    return count;
}

char *StrDup(const char *tmp_string)
{
    size_t len = strlen(tmp_string);
    char *new_string = malloc(len + 1);
    StrCopy(new_string, tmp_string, len + 1);
    return new_string;
}

// strchr
char *StrFind(char *string, char c)
{
    char *search = string;
    while (*search != c)
    {
        if (*search == '\0') return NULL;
        search++;
    }
    return search;
}

// strtok_r/strtok_s
char *StrSplitIter(char *string, const char *delims, char **save)
{
    char *start, *search;

    if (string != NULL)
    {
        start = string;
    }
    else
    {
        if (*save == NULL)
        {
            return NULL;
        }
        start = *save;
    }

    while (StrFind(delims, *start))
    {
        start++;
        if (*start == '\0')
        {
            return NULL;
        }
    }

    *save = NULL;
    for (search = start; *search != '\0'; search++)
    {
        if (StrFind(delims, *search))
        {
            *search = '\0';
            *save = search + 1;
            break;
        }
    }
    
    return start;
}

char *StrTrimStart(char *str)
{
    while (isspace(*str)) str++;
    return str;
}

void StrTrimEnd(char *str)
{
    // TODO: There's a more efficient way to write this function
    size_t len = strlen(str);
    char *end;
    for (end = str + len - 1; isspace(*end); end--)
    {
        if (end <= str)
            return;
    }
    // `end` is not on a space character when the loop exits
    end[1] = '\0';
}
