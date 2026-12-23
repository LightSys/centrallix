#include <assert.h>
#include <pwd.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "mtask.h"
#include "xstring.h"

#include "mtsession.h"

/*** Returns whether the current error stack mentions the text.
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

/*** mssClearErrorsTo() removes only the errors raised after the mark,
 *** keeping errors raised before it, so handling an attempt's failure
 *** doesn't erase an error that is still pending.
 ***/
long long
test(char** tname)
    {
    int i;
    int iter;
    int mark;
    struct passwd* pw;

	*tname = "mtsession-12 clearing to a mark keeps older errors";

	assert(mssInitialize("system", "", "", 0, "test", 0) == 0);
	pw = getpwuid(geteuid());
	assert(pw != NULL);
	assert(mssAuthenticate(pw->pw_name, "", 1) == 0);

	iter = 20000;
	for(i=0;i<iter;i++)
	    {
	    /** Errors after the mark are removed; older ones stay. **/
	    mssError(1, "RPT", "Failed to generate report '/apps/kardia/payroll_report.rpt'.");
	    mark = mssErrorMark();
	    mssError(0, "OSML", "Failed to open object '/apps/kardia/index.app'.");
	    mssError(0, "UX", "Could not open file '/var/kardia/index.app'.");
	    mssClearErrorsTo(mark);
	    assert(errors_contain("payroll_report.rpt"));   /* older error kept */
	    assert(!errors_contain("index.app"));           /* handled errors removed */

	    /** A mark with no errors after it removes nothing. **/
	    mark = mssErrorMark();
	    mssClearErrorsTo(mark);
	    assert(errors_contain("payroll_report.rpt"));   /* nothing removed */

	    /** A mark on an empty stack removes everything raised after it. **/
	    mssClearError();
	    mark = mssErrorMark();
	    mssError(0, "OSML", "Failed to open object '/apps/kardia/index.app'.");
	    mssClearErrorsTo(mark);
	    assert(!errors_contain("index.app"));           /* stack empty again */
	    }

    return iter;
    }
