#include <assert.h>
#include <string.h>
#include "cxlib/newmalloc.h"
#include "cxlib/xstring.h"
#include "stparse.h"

#define SCRIPT_FILE \
    "$Version=2$\r\n" \
    "Script \"system/structure\"\r\n" \
    "    {\r\n" \
    "    script1 \"system/script\"\r\n" \
    "\t{{\r\n" \
    "\treturn 1;\r\n" \
    "\t}}\r\n" \
    "    group1 \"system/object\"\r\n" \
    "\t{\r\n" \
    "\ta = 1;\r\n" \
    "\t}\r\n" \
    "    }\r\n"

typedef struct
    {
    char* Text;
    int Offset;
    }
    ReadSrc;

int
read_str(void* src, char* buf, int maxcnt, int offset, int flags)
    {
    ReadSrc* rs = (ReadSrc*)src;
    int cnt = strlen(rs->Text + rs->Offset);

    if (cnt > maxcnt) cnt = maxcnt;
    memcpy(buf, rs->Text + rs->Offset, cnt);
    rs->Offset += cnt;

    return cnt;
    }

int
write_xs(void* dst, char* buf, int cnt, int offset, int flags)
    {
    return xsConcatenate((pXString)dst, buf, cnt);
    }

pStructInf
parse(char* text)
    {
    ReadSrc rs = { text, 0 };

    return stParseMsgGeneric(&rs, read_str, 0);
    }

long long
test(char** name)
    {
    pStructInf first, second, script;
    XString out;

    *name = "stparse_01 Generating a structure file keeps its scripts";

    nmInitialize();
    xsInit(&out);

    first = parse(SCRIPT_FILE);
    assert(first != NULL);
    stGenerateMsgGeneric(&out, write_xs, first, 0);

    second = parse(out.String);
    assert(second != NULL);
    script = stLookup(second, "script1");
    assert(script != NULL);
    assert(script->Flags & ST_F_SCRIPT);
    assert(strcmp((char*)script->ScriptText, (char*)stLookup(first, "script1")->ScriptText) == 0);
    assert(stLookup(second, "group1") != NULL);

    stFreeInf(first);
    stFreeInf(second);
    xsDeInit(&out);

    return 0;
    }
