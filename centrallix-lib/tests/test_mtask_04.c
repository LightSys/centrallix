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

/*** mt04_start_blocked - starts a thread and lets it block on the semaphore.
 ***/
static pThread
mt04_start_blocked(void (*fn)())
    {
    pThread thr;

    thr = thCreate(fn, 0, NULL);
    if (!thr)
	return NULL;
    if (thSleep(20) < 0)
	return NULL;
    if (thr->Status != THR_S_BLOCKED)
	return NULL;
    return thr;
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
    victim = mt04_start_blocked(mt04_victim);
    if (!victim || !mt04_start_blocked(mt04_waiter))
	return -1;
    thLock();
    if (post_first && syPostSem(mt04_sem, 1, 0) < 0)
	rval = -1;
    if (thKill(victim) < 0)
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
    if (!mt04_start_blocked(mt04_waiter))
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

	*tname = "mtask-04 semaphore counts survive thKill and repeated posts";

	mt04_sem = syCreateSem(0, 0);
	if (!mt04_sem)
	    return -1;

	for(i=0;i<MT04_ROUNDS;i++)
	    {
	    /** Count posted after the kill. **/
	    if (mt04_kill_case(0) < 0)
		return -1;

	    /** Count already granted to the victim when it is killed. **/
	    if (mt04_kill_case(1) < 0)
		return -1;

	    /** A second post must not be granted to the same wait. **/
	    if (mt04_double_post_case() < 0)
		return -1;
	    }

	if (mt04_victim_returned != 0)
	    return -1;

	/** Use some CPU time so the driver's ops/sec figure is defined. **/
	times(&t);
	start = t.tms_utime + t.tms_stime;
	do  {
	    spin++;
	    times(&t);
	    } while (t.tms_utime + t.tms_stime == start);

    return 3 * MT04_ROUNDS;
    }
