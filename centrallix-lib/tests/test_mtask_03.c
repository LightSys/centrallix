#include <stdio.h>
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
/* Module: 	test_mtask_03.c     					*/
/* Author:	Greg Beeley (GRB)					*/
/* Creation:	December 16th, 2026 					*/
/* Description: Measures MTASK context switches per second.  Two	*/
/*		threads pass control back and forth with a pair of	*/
/*		semaphores; each handoff blocks one thread and runs	*/
/*		the other, so each round trip is two context switches.	*/
/************************************************************************/

/** Round trips, sized for roughly a second of CPU time in each build. **/
#ifdef MTASK_USEPTHREADS
#define MT03_ROUNDS	50000
#else
#define MT03_ROUNDS	500000
#endif

static pSemaphore mt03_ping, mt03_pong;
static int mt03_turn;

/*** mt03_partner - answers each ping with a pong.
 ***/
void
mt03_partner(void* v)
    {
    int i;

    for(i=0;i<MT03_ROUNDS;i++)
	{
	if (syGetSem(mt03_ping, 1, 0) < 0 || mt03_turn != 1)
	    break;
	mt03_turn = 0;
	if (syPostSem(mt03_pong, 1, 0) < 0)
	    break;
	}
    thExit();
    }

long long
test(char** tname)
    {
    int i;

	*tname = "mtask-03 context switches/sec (semaphore ping-pong)";

	mt03_ping = syCreateSem(0, 0);
	mt03_pong = syCreateSem(0, 0);
	if (!mt03_ping || !mt03_pong)
	    return -1;
	mt03_turn = 0;
	if (!thCreate(mt03_partner, 0, NULL))
	    return -1;

	for(i=0;i<MT03_ROUNDS;i++)
	    {
	    if (mt03_turn != 0)
		return -1;
	    mt03_turn = 1;
	    if (syPostSem(mt03_ping, 1, 0) < 0 || syGetSem(mt03_pong, 1, 0) < 0)
		return -1;
	    }

    return 2LL * MT03_ROUNDS;
    }
