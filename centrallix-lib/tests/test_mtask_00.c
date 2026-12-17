#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/times.h>
#include <sys/types.h>
#include <sys/wait.h>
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
/* Module: 	test_mtask_00.c     					*/
/* Author:	Greg Beeley (GRB)					*/
/* Creation:	December 16th, 2026 					*/
/* Description: A signal that arrives while every MTASK thread is	*/
/*		blocked wakes the scheduler and runs the signal's	*/
/*		handler thread.  The main OS thread is kept parked so	*/
/*		that, with pthreads, the signal is not delivered to the	*/
/*		thread blocked in poll().				*/
/************************************************************************/

#define MT00_ROUNDS	5

static pFile mt00_rd, mt00_wr;
static pSemaphore mt00_done;
static int mt00_handled;
static int mt00_received;
static int mt00_errors;
static pid_t mt00_child;

/*** mt00_handler - started by MTASK for each SIGUSR1; unblocks the reader.
 ***/
void
mt00_handler(void* v)
    {
    mt00_handled++;
    if (fdWrite(mt00_wr, "x", 1, 0, 0) != 1)
	mt00_errors++;
    thExit();
    }

/*** mt00_reader - waits on the pipe once per round while a child process
 *** sends SIGUSR1 to the parent.
 ***/
void
mt00_reader(void* v)
    {
    int i;
    pid_t pid;
    char ch;
    int status;

	/** Let the main thread block first, leaving this thread to poll(). **/
	if (thSleep(20) < 0)
	    mt00_errors++;

	for(i=0;i<MT00_ROUNDS;i++)
	    {
	    pid = fork();
	    if (pid < 0)
		break;
	    if (pid == 0)
		{
		usleep(30000);
		if (kill(getppid(), SIGUSR1) < 0)
		    _exit(1);
		_exit(0);
		}
	    mt00_child = pid;
	    if (fdRead(mt00_rd, &ch, 1, 0, 0) != 1)
		break;
	    if (waitpid(pid, &status, 0) != pid)
		break;
	    mt00_child = 0;
	    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
		break;
	    mt00_received++;
	    }

	if (syPostSem(mt00_done, 1, 0) < 0)
	    mt00_errors++;
	thExit();
    }

/*** mt00_stop_threads - kills the reader if it is still running and waits
 *** for it and any handler threads to exit.
 ***/
static int
mt00_stop_threads()
    {
    pThread thr;
    int tries;

    thr = thGetByName("mt00_reader");
    if (thr && thKill(thr) < 0)
	return -1;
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
    int pipefd[2];
    pThread thr;
    int handler_added = 0;
    int status;
    struct tms t;
    clock_t start;
    volatile long long spin = 0;
    long long rval = -1;

	*tname = "mtask-00 signal wakes a scheduler blocked in poll()";

	if (pipe(pipefd) < 0)
	    return -1;
	mt00_rd = fdOpenFD(pipefd[0], O_RDWR);
	mt00_wr = fdOpenFD(pipefd[1], O_RDWR);
	mt00_done = syCreateSem(0, 0);
	if (!mt00_rd || !mt00_wr || !mt00_done)
	    goto out;
	if (mtAddSignalHandler(SIGUSR1, mt00_handler) < 0)
	    goto out;
	handler_added = 1;

	/** Named before it can run, so cleanup can find it if it is still running. **/
	thLock();
	thr = thCreate(mt00_reader, 0, NULL);
	if (thr && thSetName(thr, "mt00_reader") < 0)
	    {
	    thKill(thr);
	    thr = NULL;
	    }
	thUnlock();
	if (!thr)
	    goto out;
	if (syGetSem(mt00_done, 1, 0) < 0)
	    goto out;

	if (mt00_received != MT00_ROUNDS || mt00_handled != MT00_ROUNDS || mt00_errors != 0)
	    goto out;

	/** Use some CPU time so the driver's ops/sec figure is defined. **/
	times(&t);
	start = t.tms_utime + t.tms_stime;
	do  {
	    spin++;
	    times(&t);
	    } while (t.tms_utime + t.tms_stime == start);

	rval = MT00_ROUNDS;

    out:
	if (mt00_stop_threads() < 0)
	    rval = -1;

	/** Reap a child still due to signal before the handler is removed. **/
	if (mt00_child > 0 && waitpid(mt00_child, &status, 0) != mt00_child)
	    rval = -1;
	mt00_child = 0;
	if (handler_added && mtRemoveSignalHandler(SIGUSR1, mt00_handler) < 0)
	    rval = -1;

	if (mt00_rd && fdClose(mt00_rd, 0) < 0)
	    rval = -1;
	if (!mt00_rd && close(pipefd[0]) < 0)
	    rval = -1;
	if (mt00_wr && fdClose(mt00_wr, 0) < 0)
	    rval = -1;
	if (!mt00_wr && close(pipefd[1]) < 0)
	    rval = -1;
	if (mt00_done && syDestroySem(mt00_done, 0) < 0)
	    rval = -1;

    return rval;
    }
