#include <stdio.h>
#include <string.h>
#include <sys/times.h>
#include "cxlibconfig-internal.h"
#include "mtask.h"

/************************************************************************/
/* Centrallix Application Server System 				*/
/* Centrallix Base Library						*/
/* 									*/
/* Copyright (C) 2026 LightSys Technology Services, Inc.		*/
/* 									*/
/* You may use these files and this library under the terms of the	*/
/* GNU Lesser General Public License, Version 2.1, contained in the	*/
/* included file "COPYING".						*/
/* 									*/
/* Module: 	test_mtask_02.c     					*/
/* Author:	Greg Beeley (GRB)					*/
/* Creation:	December 16th, 2026 					*/
/* Description: thExcessiveRecursion() is false near the top of a	*/
/*		thread's stack and becomes true during deep recursion,	*/
/*		before the stack overflows, in both the initial thread	*/
/*		and a created thread.					*/
/************************************************************************/

#define MT02_ROUNDS	20
#define MT02_MIN_DEPTH	50

static pSemaphore mt02_done;
static int mt02_thread_depth;
static int mt02_errors;

/*** mt02_recurse - recurses until thExcessiveRecursion() reports true and
 *** returns the depth reached.
 ***/
static int
mt02_recurse(int depth)
    {
    volatile char pad[256];
    int reached;

    memset((char*)pad, depth & 0xFF, sizeof(pad));
    if (thExcessiveRecursion())
	return depth;
    reached = mt02_recurse(depth + 1);
    return reached + (pad[depth % sizeof(pad)] & 0);
    }

/*** mt02_thread - runs the recursion check in a created thread.
 ***/
void
mt02_thread(void* v)
    {
    if (!thExcessiveRecursion())
	mt02_thread_depth = mt02_recurse(0);
    if (syPostSem(mt02_done, 1, 0) < 0)
	mt02_errors++;
    thExit();
    }

/*** mt02_wait_threads - waits for created threads, which always exit on
 *** their own, so that none is still using the semaphore.
 ***/
static int
mt02_wait_threads()
    {
    int tries;

    for(tries=0;tries<100;tries++)
	{
	if (thGetThreadList(0, NULL, NULL, NULL, NULL) == 1)
	    return 0;
	if (thSleep(20) < 0)
	    return -1;
	}
    return -1;
    }

long long
test(char** tname)
    {
    int i;
    int depth;
    struct tms t;
    clock_t start;
    volatile long long spin = 0;
    long long rval = -1;

	*tname = "mtask-02 thExcessiveRecursion trips before stack overflow";

	mt02_done = syCreateSem(0, 0);
	if (!mt02_done)
	    return -1;

	for(i=0;i<MT02_ROUNDS;i++)
	    {
	    /** Initial thread. **/
	    if (thExcessiveRecursion())
		goto out;
	    depth = mt02_recurse(0);
	    if (depth < MT02_MIN_DEPTH)
		goto out;

	    /** Created thread. **/
	    mt02_thread_depth = 0;
	    if (!thCreate(mt02_thread, 0, NULL))
		goto out;
	    if (syGetSem(mt02_done, 1, 0) < 0)
		goto out;
	    if (mt02_thread_depth < MT02_MIN_DEPTH || mt02_errors != 0)
		goto out;
	    }

	/** Use some CPU time so the driver's ops/sec figure is defined. **/
	times(&t);
	start = t.tms_utime + t.tms_stime;
	do  {
	    spin++;
	    times(&t);
	    } while (t.tms_utime + t.tms_stime == start);

	rval = MT02_ROUNDS;

    out:
	if (mt02_wait_threads() < 0)
	    rval = -1;
	if (syDestroySem(mt02_done, 0) < 0)
	    rval = -1;

    return rval;
    }
