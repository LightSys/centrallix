#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pwd.h>
#include <assert.h>
#include "mtask.h"
#include "mtsession.h"
#include "xstring.h"

static int child_done;
static int child_saw_parent_error;

/*** Returns whether the current thread's error stack mentions the text.
 ***/
static int
errors_contain(char* text)
    {
    XString str;
    int found;

	xsInit(&str);
	assert(mssStringError(&str) == 0);
	found = (strstr(xsString(&str), text) != NULL);
	xsDeInit(&str);

    return found;
    }

static void
child(void* v)
    {
	child_saw_parent_error = errors_contain("payroll_report.rpt");
	mssError(1, "OSML", "Failed to open object '/apps/kardia/index.app'.");
	child_done = 1;
	thExit();
    }

long long
test(char** tname)
    {
    int i;
    int iter;
    struct passwd* pw;

	*tname = "mtsession-10 threads in one session have separate error stacks";

	assert(mssInitialize("system", "", "", 0, "test", 0) == 0);
	pw = getpwuid(geteuid());
	assert(pw != NULL);
	assert(mssAuthenticate(pw->pw_name, "", 1) == 0);

	iter = 500;
	for(i=0;i<iter;i++)
	    {
	    child_done = 0;
	    mssClearError();
	    mssError(1, "RPT", "Failed to generate report '/apps/kardia/payroll_report.rpt'.");
	    assert(thCreate(child, 0, NULL) != NULL);
	    while (!child_done) thYield();

	    assert(!child_saw_parent_error);
	    assert(errors_contain("payroll_report.rpt"));
	    assert(!errors_contain("index.app"));
	    }

    return iter;
    }
