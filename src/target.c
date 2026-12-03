#include "cake.h"

#include <stdlib.h>
#include <string.h>

struct Target *cake_first_target = NULL;

struct Target *Target_Create(char *name)
{
    static struct Target *last_target = NULL;

    struct Target *target;
    target = malloc(sizeof(struct Target));
    target->next = NULL;
    target->name = name;
    target->source = NULL;
    target->library = NULL;
    target->needs_build = false;
    
    if (cake_first_target == NULL)
    {
        cake_first_target = target;
    }

    if (last_target != NULL)
    {
        last_target->next = target;
    }
    last_target = target;

    return target;
}

struct Target *Target_Find(const char *name)
{
    for (struct Target *t = cake_first_target; t != NULL; t = t->next)
    {
        if (strcmp(t->name, name) == 0)
            return t;
    }
    return NULL;
}

struct Target *Target_FindOrCreate(char *name)
{
    struct Target *t = Target_Find(name);
    if (t == NULL)
    {
        t = Target_Create(name);
    }
    return t;
}

void Target_AddSource(struct Target *target, char *source)
{
    // TODO: If `target == NULL`, then these should be global options
    if (target == NULL)
        return;
    target->source = source;
}

void Target_AddLibraries(struct Target *target, char *libraries)
{
    // TODO: If `target == NULL`, then these should be global options
    if (target == NULL)
        return;
    // TODO: `libraries` should be allowed to have multiple names separated with a comma
    target->library = libraries;
}
