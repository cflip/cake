#include "cake.h"

#include <stdlib.h>
#include <string.h>

sTarget *cake_first_target = NULL;

sTarget *Target_Create(char *name)
{
    static sTarget *last_target = NULL;

    sTarget *target;
    target = malloc(sizeof(sTarget));
    target->next = NULL;
    target->name = name;
    target->source = NULL;
    target->libraries = NULL;
    target->build_profile = BUILD_PROFILE_NONE;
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

sTarget *Target_Find(const char *name)
{
    for (sTarget *t = cake_first_target; t != NULL; t = t->next)
    {
        if (strcmp(t->name, name) == 0)
            return t;
    }
    return NULL;
}

sTarget *Target_FindOrCreate(char *name)
{
    sTarget *t = Target_Find(name);
    if (t == NULL)
    {
        t = Target_Create(name);
    }
    return t;
}
