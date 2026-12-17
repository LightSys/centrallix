#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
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
/* Module: 	test_mtask_01.c     					*/
/* Author:	Greg Beeley (GRB)					*/
/* Creation:	December 16th, 2026 					*/
/* Description: thKill() ends a thread blocked in fdRead(), a thread	*/
/*		blocked in thSleep(), and a thread that has not yet	*/
/*		started, without the victim running past its wait.	*/
/************************************************************************/

#define MT01_ROUNDS	20

static pFile mt01_rd;
static int mt01_ran_past_wait;
static int mt01_started;

/*** mt01_read_victim - blocks forever reading an empty pipe.
 ***/
void
mt01_read_victim(void* v)
    {
    char ch;

    fdRead(mt01_rd, &ch, 1, 0, 0);
    mt01_ran_past_wait++;
    thExit();
    }

/*** mt01_sleep_victim - blocks in a very long thSleep().
 ***/
void
mt01_sleep_victim(void* v)
    {
    thSleep(1000000);
    mt01_ran_past_wait++;
    thExit();
    }

/*** mt01_start_victim - must never run; it is killed before starting.
 ***/
void
mt01_start_victim(void* v)
    {
    mt01_started++;
    thExit();
    }

/*** mt01_create_victim - creates a victim named "mt01_victim" with the
 *** scheduler locked, so it can always be found by name.  The caller
 *** holds thLock().
 ***/
static int
mt01_create_victim(void (*victim_fn)())
    {
    pThread victim;

    victim = thCreate(victim_fn, 0, NULL);
    if (!victim)
	return -1;
    if (thSetName(victim, "mt01_victim") < 0)
	{
	thKill(victim);
	return -1;
	}
    return 0;
    }

/*** mt01_wait_count - waits until only the given number of threads is left.
 ***/
static int
mt01_wait_count(int n_threads)
    {
    int tries;

    for(tries=0;tries<200;tries++)
	{
	if (thGetThreadList(0, NULL, NULL, NULL, NULL) == n_threads)
	    return 0;
	if (thSleep(5) < 0)
	    return -1;
	}
    return -1;
    }

/*** mt01_kill_victim - kills the victim if it is still running and waits
 *** for it to exit.
 ***/
static int
mt01_kill_victim()
    {
    pThread victim;

    victim = thGetByName("mt01_victim");
    if (victim && thKill(victim) < 0)
	return -1;
    return mt01_wait_count(1);
    }

/*** mt01_kill_blocked - starts a victim, lets it block, and kills it.
 ***/
static int
mt01_kill_blocked(void (*victim_fn)())
    {
    int rval;

    thLock();
    rval = mt01_create_victim(victim_fn);
    thUnlock();
    if (rval < 0)
	return -1;
    if (thSleep(10) < 0)
	return -1;
    if (thGetThreadList(0, NULL, NULL, NULL, NULL) != 2)
	return -1;
    return mt01_kill_victim();
    }

long long
test(char** tname)
    {
    int pipefd[2] = {-1, -1};
    int i;
    int rval;
    pThread victim;
    struct tms t;
    clock_t start;
    volatile long long spin = 0;
    long long result = -1;

	*tname = "mtask-01 thKill of blocked and not-yet-started threads";

	if (pipe(pipefd) < 0)
	    return -1;
	mt01_rd = fdOpenFD(pipefd[0], O_RDWR);
	if (!mt01_rd)
	    goto out;
	pipefd[0] = -1;

	for(i=0;i<MT01_ROUNDS;i++)
	    {
	    /** Blocked reading a descriptor (a heap-allocated wait request). **/
	    if (mt01_kill_blocked(mt01_read_victim) < 0)
		goto out;

	    /** Blocked in thMultiWait() via thSleep() (caller-owned requests). **/
	    if (mt01_kill_blocked(mt01_sleep_victim) < 0)
		goto out;

	    /** Killed while the locked scheduler keeps it from starting. **/
	    thLock();
	    rval = mt01_create_victim(mt01_start_victim);
	    if (rval == 0)
		{
		victim = thGetByName("mt01_victim");
		rval = victim?thKill(victim):-1;
		}
	    thUnlock();
	    if (rval < 0 || mt01_wait_count(1) < 0)
		goto out;
	    }

	/** Data written now must not wake a killed reader. **/
	if (write(pipefd[1], "x", 1) != 1)
	    goto out;
	if (thSleep(10) < 0)
	    goto out;

	if (mt01_ran_past_wait != 0 || mt01_started != 0)
	    goto out;

	/** Use some CPU time so the driver's ops/sec figure is defined. **/
	times(&t);
	start = t.tms_utime + t.tms_stime;
	do  {
	    spin++;
	    times(&t);
	    } while (t.tms_utime + t.tms_stime == start);

	result = MT01_ROUNDS;

    out:
	/** The victim goes first, so no reader is waiting when the pipe closes. **/
	if (mt01_kill_victim() < 0)
	    result = -1;
	if (mt01_rd && fdClose(mt01_rd, 0) < 0)
	    result = -1;
	if (pipefd[0] >= 0 && close(pipefd[0]) < 0)
	    result = -1;
	if (close(pipefd[1]) < 0)
	    result = -1;

    return result;
    }
