#include "cake.h"

#include <stdlib.h>
#include <string.h>

// TODO: Get rid of crappy linked lists and use a hash table or something

sLibrary *cake_first_library = NULL;

sLibrary *Library_Create(const char *name)
{
    sLibrary *lib = malloc(sizeof(sLibrary));

    memset(lib, 0, sizeof(sLibrary));
    lib->next = cake_first_library;
    lib->name = name;

    cake_first_library = lib;

    return lib;
}

sLibrary *Library_Find(const char *name)
{
    for (sLibrary *lib = cake_first_library; lib != NULL; lib = lib->next)
    {
        if (strcmp(lib->name, name) == 0)
            return lib;
    }
    return NULL;
}
