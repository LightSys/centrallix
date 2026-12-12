#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pwd.h>
#include <assert.h>
#include "mtask.h"
#include "mtsession.h"
#include "xstring.h"

static int child_done;
static int child_saw_parent_warning;

/*** Returns whether the current thread's error report mentions the text.
 ***/
static int
report_contains(char* text)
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
	child_saw_parent_warning = report_contains("payroll_report.rpt");
	mssWarn("OSML", "Object '/apps/kardia/index.app' was not closed.");
	child_done = 1;
	thExit();
    }

long long
test(char** tname)
    {
    int i;
    int iter;
    struct passwd* pw;

	*tname = "mtsession-11 threads in one session have separate warning histories";

	assert(mssInitialize("system", "", "", 0, "test", 4) == 0);
	pw = getpwuid(geteuid());
	assert(pw != NULL);
	assert(mssAuthenticate(pw->pw_name, "", 1) == 0);
	mssWarn("RPT", "Report '/apps/kardia/payroll_report.rpt' has no pages.");

	iter = 20;
	for(i=0;i<iter;i++)
	    {
	    child_done = 0;
	    assert(thCreate(child, 0, NULL) != NULL);
	    while (!child_done) thYield();

	    assert(!child_saw_parent_warning);
	    assert(report_contains("payroll_report.rpt"));
	    assert(!report_contains("index.app"));
	    }

    return iter;
    }
