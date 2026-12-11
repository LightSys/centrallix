/************************************************************************/
/* Centrallix Application Server System 				*/
/* Centrallix Base Library						*/
/* 									*/
/* Copyright (C) 2005-2026 LightSys Technology Services, Inc.		*/
/* 									*/
/* You may use these files and this library under the terms of the	*/
/* GNU Lesser General Public License, Version 2.1, contained in the	*/
/* included file "COPYING".						*/
/* 									*/
/* Module: 	test_util_01.c     					*/
/* Author:	Micah Shennum 					        */
/* Creation:	May 26th, 2011 					        */
/* Description: Test strtoui                                            */
/************************************************************************/

#include <stdbool.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#include <limits.h>
#include <stdio.h>

#include "t_utils.h"

#include "util.h"

#define TXT_SIZE 1024
#define RANGE    500000

static bool
doTest(void)
    {
    int i;
    char text[TXT_SIZE]="";

	for(i=-RANGE; i<RANGE; i++)
	    {
	    snprintf(text,TXT_SIZE,"%d",i);
	    assert(strtoui(text,NULL,0)==(i<0 ? UINT_MAX : (unsigned int)i));
	    }

	/** Long too big for uint. **/
	snprintf(text,TXT_SIZE,"%lld",UINT_MAX+7LL);
	assert(strtoui(text,NULL,0)==UINT_MAX);

	/** Too big for long? **/
	assert(strtoui("121340193481047193741092347298347291391741",NULL,0)==UINT_MAX);

	/** Negative values are out of range. **/
	errno = 0;
	assert(strtoui("-2",NULL,10)==UINT_MAX && errno==ERANGE);
	errno = 0;
	assert(strtoui("-4294967296",NULL,10)==UINT_MAX && errno==ERANGE);

    return true;
    }

long long
test(char** tname)
    {
    *tname = "util-01 convertion from strings to unsigned integers";
    return loopTest(doTest) * (2*RANGE+4);
    }
