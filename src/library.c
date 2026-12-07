#include "cake.h"

#include <stdlib.h>
#include <string.h>

// TODO: Get rid of crappy linked lists and use a hash table or something

struct Library *cake_first_library = NULL;

struct Library *Library_Create(const char *name)
{
    struct Library *lib = malloc(sizeof(struct Library));

    memset(lib, 0, sizeof(struct Library));
    lib->next = cake_first_library;
    lib->name = name;

    cake_first_library = lib;

    return lib;
}

struct Library *Library_Find(const char *name)
{
    for (struct Library *lib = cake_first_library; lib != NULL; lib = lib->next)
    {
        if (strcmp(lib->name, name) == 0)
            return lib;
    }
    return NULL;
}
