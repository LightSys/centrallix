#include <assert.h>
#include <string.h>
#include "cxlib/newmalloc.h"
#include "stparse.h"

#define TYPE63 "widget/xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"

/** Free junk-filled blocks so the next name and type allocations reuse them. **/
void
free_junk_blocks()
    {
    char* name = nmMalloc(ST_NAME_STRLEN);
    char* type = nmMalloc(ST_USRTYPE_STRLEN);

    memset(name, 'x', ST_NAME_STRLEN);
    memset(type, 'x', ST_USRTYPE_STRLEN);
    nmFree(type, ST_USRTYPE_STRLEN);
    nmFree(name, ST_NAME_STRLEN);
    }

long long
test(char** name)
    {
    pStructInf top, group;

    *name = "stparse_00 stCreateStruct() and stAddGroup() terminate the type";

    nmInitialize();
    assert(strlen(TYPE63) == ST_USRTYPE_STRLEN - 1);

    free_junk_blocks();
    top = stCreateStruct("top", TYPE63);
    assert(top != NULL);
    assert(strcmp(top->UsrType, TYPE63) == 0);

    free_junk_blocks();
    group = stAddGroup(top, "group", TYPE63);
    assert(group != NULL);
    assert(strcmp(group->UsrType, TYPE63) == 0);

    stFreeInf(top);

    return 0;
    }
