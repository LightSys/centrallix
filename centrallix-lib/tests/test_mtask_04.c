#include <stdio.h>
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
/* Module: 	test_mtask_04.c     					*/
/* Author:	Greg Beeley (GRB)					*/
/* Creation:	December 17th, 2026 					*/
/* Description: Semaphore counts are not lost when a thread waiting	*/
/*		in syGetSem() is killed, whether the count is posted	*/
/*		after the kill or was already granted to the victim,	*/
/*		nor when a waiter is posted to twice before it runs.	*/
/************************************************************************/

#define MT04_ROUNDS	20

static pSemaphore mt04_sem;
static int mt04_victim_returned;
static int mt04_waiter_got;

/*** mt04_victim - blocks on the semaphore; it is always killed first.
 ***/
void
mt04_victim(void* v)
    {
    syGetSem(mt04_sem, 1, 0);
    mt04_victim_returned++;
    thExit();
    }

/*** mt04_waiter - takes one count from the semaphore and exits.
 ***/
void
mt04_waiter(void* v)
    {
    if (syGetSem(mt04_sem, 1, 0) == 0)
	mt04_waiter_got++;
    thExit();
    }

/*** mt04_start_blocked - starts a named thread and lets it block on the
 *** semaphore.  The scheduler stays locked until the name is set, so the
 *** thread is always found by name rather than by a pointer that may be
 *** stale once it exits.
 ***/
static int
mt04_start_blocked(void (*fn)(), const char* name)
    {
    pThread thr;

    thLock();
    thr = thCreate(fn, 0, NULL);
    if (thr && thSetName(thr, name) < 0)
	{
	thKill(thr);
	thr = NULL;
	}
    thUnlock();
    if (!thr || thSleep(20) < 0)
	return -1;
    thr = thGetByName(name);
    if (!thr || thr->Status != THR_S_BLOCKED)
	return -1;
    return 0;
    }

/*** mt04_wait_count - waits until only the given number of threads is left.
 *** Each sleep is longer than a scheduler tick, since a shorter one can
 *** expire before any other runnable thread is given a turn.
 ***/
static int
mt04_wait_count(int n_threads)
    {
    int tries;

    for(tries=0;tries<100;tries++)
	{
	if (thGetThreadList(0, NULL, NULL, NULL, NULL) == n_threads)
	    return 0;
	if (thSleep(20) < 0)
	    return -1;
	}
    return -1;
    }

/*** mt04_stop_threads - kills the test's threads that are still running and
 *** waits for them to exit.
 ***/
static int
mt04_stop_threads()
    {
    pThread thr;
    int rval = 0;

    thr = thGetByName("mt04_victim");
    if (thr && thKill(thr) < 0)
	rval = -1;
    thr = thGetByName("mt04_waiter");
    if (thr && thKill(thr) < 0)
	rval = -1;
    if (mt04_wait_count(1) < 0)
	rval = -1;
    return rval;
    }

/*** mt04_kill_case - a victim and a waiter block on the semaphore, in that
 *** order; the victim is killed and one count is posted.  The waiter must
 *** get the count either way round.
 ***/
static int
mt04_kill_case(int post_first)
    {
    pThread victim;
    int got;
    int rval = 0;

    got = mt04_waiter_got;
    if (mt04_start_blocked(mt04_victim, "mt04_victim") < 0 || mt04_start_blocked(mt04_waiter, "mt04_waiter") < 0)
	return -1;
    thLock();
    if (post_first && syPostSem(mt04_sem, 1, 0) < 0)
	rval = -1;
    victim = thGetByName("mt04_victim");
    if (!victim || thKill(victim) < 0)
	rval = -1;
    if (!post_first && syPostSem(mt04_sem, 1, 0) < 0)
	rval = -1;
    thUnlock();
    if (rval < 0 || mt04_wait_count(1) < 0)
	return -1;
    if (mt04_waiter_got != got + 1 || mt04_sem->Count != 0)
	return -1;
    return 0;
    }

/*** mt04_double_post_case - two counts posted to one waiter before it runs
 *** leave one count on the semaphore.
 ***/
static int
mt04_double_post_case()
    {
    int got;
    int rval = 0;

    got = mt04_waiter_got;
    if (mt04_start_blocked(mt04_waiter, "mt04_waiter") < 0)
	return -1;
    thLock();
    if (syPostSem(mt04_sem, 1, 0) < 0 || syPostSem(mt04_sem, 1, 0) < 0)
	rval = -1;
    thUnlock();
    if (rval < 0 || mt04_wait_count(1) < 0)
	return -1;
    if (mt04_waiter_got != got + 1)
	return -1;
    if (syGetSem(mt04_sem, 1, SEM_U_NOBLOCK) < 0 || mt04_sem->Count != 0)
	return -1;
    return 0;
    }

long long
test(char** tname)
    {
    int i;
    struct tms t;
    clock_t start;
    volatile long long spin = 0;
    long long rval = -1;

	*tname = "mtask-04 semaphore counts survive thKill and repeated posts";

	mt04_sem = syCreateSem(0, 0);
	if (!mt04_sem)
	    return -1;

	for(i=0;i<MT04_ROUNDS;i++)
	    {
	    /** Count posted after the kill. **/
	    if (mt04_kill_case(0) < 0)
		goto out;

	    /** Count already granted to the victim when it is killed. **/
	    if (mt04_kill_case(1) < 0)
		goto out;

	    /** A second post must not be granted to the same wait. **/
	    if (mt04_double_post_case() < 0)
		goto out;
	    }

	if (mt04_victim_returned != 0)
	    goto out;

	/** Use some CPU time so the driver's ops/sec figure is defined. **/
	times(&t);
	start = t.tms_utime + t.tms_stime;
	do  {
	    spin++;
	    times(&t);
	    } while (t.tms_utime + t.tms_stime == start);

	rval = 3 * MT04_ROUNDS;

    out:
	/** Threads go first, so none is waiting when the semaphore goes. **/
	if (mt04_stop_threads() < 0)
	    rval = -1;
	if (syDestroySem(mt04_sem, 0) < 0)
	    rval = -1;

    return rval;
    }
