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

/*** mt01_kill_blocked - starts a victim, lets it block, and kills it.
 ***/
static int
mt01_kill_blocked(void (*victim_fn)())
    {
    pThread victim;

    victim = thCreate(victim_fn, 0, NULL);
    if (!victim)
	return -1;
    if (thSleep(10) < 0)
	return -1;
    if (thGetThreadList(0, NULL, NULL, NULL, NULL) != 2)
	return -1;
    if (thKill(victim) < 0)
	return -1;
    return mt01_wait_count(1);
    }

long long
test(char** tname)
    {
    int pipefd[2];
    int i;
    int rval;
    pThread victim;
    struct tms t;
    clock_t start;
    volatile long long spin = 0;

	*tname = "mtask-01 thKill of blocked and not-yet-started threads";

	if (pipe(pipefd) < 0)
	    return -1;
	mt01_rd = fdOpenFD(pipefd[0], O_RDWR);
	if (!mt01_rd)
	    return -1;

	for(i=0;i<MT01_ROUNDS;i++)
	    {
	    /** Blocked reading a descriptor (a heap-allocated wait request). **/
	    if (mt01_kill_blocked(mt01_read_victim) < 0)
		return -1;

	    /** Blocked in thMultiWait() via thSleep() (caller-owned requests). **/
	    if (mt01_kill_blocked(mt01_sleep_victim) < 0)
		return -1;

	    /** Killed while the locked scheduler keeps it from starting. **/
	    thLock();
	    victim = thCreate(mt01_start_victim, 0, NULL);
	    if (!victim)
		{
		thUnlock();
		return -1;
		}
	    rval = thKill(victim);
	    thUnlock();
	    if (rval < 0 || mt01_wait_count(1) < 0)
		return -1;
	    }

	/** Data written now must not wake a killed reader. **/
	if (write(pipefd[1], "x", 1) != 1)
	    return -1;
	if (thSleep(10) < 0)
	    return -1;

	if (mt01_ran_past_wait != 0 || mt01_started != 0)
	    return -1;

	/** Use some CPU time so the driver's ops/sec figure is defined. **/
	times(&t);
	start = t.tms_utime + t.tms_stime;
	do  {
	    spin++;
	    times(&t);
	    } while (t.tms_utime + t.tms_stime == start);

    return MT01_ROUNDS;
    }
