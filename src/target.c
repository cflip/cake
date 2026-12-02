#include "cake.h"

#include <stdlib.h>

struct Target *cake_first_target = NULL;
struct Target *cake_last_target = NULL;

struct Target *Target_Create(char *name)
{
    struct Target *target;
    target = malloc(sizeof(struct Target));
    target->next = NULL;
    target->name = name;
    target->source = NULL;
    target->library = NULL;
    
    if (cake_first_target == NULL)
    {
        cake_first_target = target;
    }

    if (cake_last_target != NULL)
    {
        cake_last_target->next = target;
    }

    cake_last_target = target;

    return target;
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
