#ifndef _MTSESSION_H
#define _MTSESSION_H

/************************************************************************/
/* Centrallix Application Server System 				*/
/* Centrallix Base Library						*/
/* 									*/
/* Copyright (C) 1998-2026 LightSys Technology Services, Inc.		*/
/* 									*/
/* You may use these files and this library under the terms of the	*/
/* GNU Lesser General Public License, Version 2.1, contained in the	*/
/* included file "COPYING".						*/
/* 									*/
/* Module: 	mtsession.c, mtsession.h				*/
/* Author:	Greg Beeley (GRB)					*/
/* Creation:	November 4, 1998  					*/
/* Description:	Session management module to complement the MTASK	*/
/*		module.  Maintains user/password authentication.	*/
/************************************************************************/



#ifdef CXLIB_INTERNAL
#include "mtask.h"
#include "xarray.h"
#include "xstring.h"
#include "xhash.h"
#include "xringqueue.h"
#else
#include "cxlib/mtask.h"
#include "cxlib/xarray.h"
#include "cxlib/xstring.h"
#include "cxlib/xhash.h"
#include "cxlib/xringqueue.h"
#endif

#include <errno.h>
#include <string.h>

/** optimum salt size for mssGenCred() **/
#define	MSS_SALT_SIZE	4


/** Password and Username size **/
#define	MSS_PASSWORD_SIZE	64
#define MSS_USERNAME_SIZE	32


/** Default number of recent warnings kept per session **/
#define MSS_WARN_HISTORY_DEFAULT	16


/** Structure for a session. **/
typedef struct
    {
    int		UserID;
    int		GroupID;
    char	UserName[MSS_USERNAME_SIZE];
    char	Password[MSS_PASSWORD_SIZE];
    XArray	ErrList;
    XRingQueue	WarnList;
    XHashTable	Params;
    int		LinkCnt;
    pXArray	CapturedErrors;		/* NULL unless capturing errors. */
    pXArray	CapturedWarnings;	/* NULL unless capturing warnings. */
    }
    MtSession, *pMtSession;


/** Parameter data **/
typedef struct
    {
    char	Name[32];
    char*	Value;
    char	ValueBuf[64];
    }
    MtParam, *pMtParam;


/** User auth Functions **/
int mssInitialize(char* authmethod, char* authfile, char* logmethod, int logall, char* log_progname, int warn_history);
char* mssUserName();
char* mssPassword();
int mssAuthenticate(char* username, char* password, int bypass_crypt);
int mssGenCred(char* salt, int salt_len, char* password, char* credential, int cred_maxlen);
int mssEndSession(pMtSession s);
int mssLinkSession(pMtSession s);
int mssUnlinkSession(pMtSession s);
int mssSetParam(char* paramname, void* param);
int mssSetParamPtr(char* paramname, void* ptr);
void* mssGetParam(char* paramname);

/** Error handling functions **/
int mssLog(int level, char* msg);

/*** Informs the compiler that message for errors and warnings is
 *** a printf() format so it can check them, and that code paths
 *** reporting them are unlikely.
 ***/
void mss_i_warn(char* module, char* file, int line, char* message, ...)
    #ifdef __GNUC__
    __attribute__ ((format(printf, 4, 5), cold))
    #endif
;
void mss_i_warn_error(char* module, char* file, int line, char* message, ...)
    #ifdef __GNUC__
    __attribute__ ((format(printf, 4, 5)))
    #endif
;
void mss_i_error(int clr, char* module, char* file, int line, char* message, ...)
    #ifdef __GNUC__
    __attribute__ ((format(printf, 5, 6), cold))
    #endif
;

#define mssWarn(module, message, ...) \
    mss_i_warn(module, __FILE__, __LINE__, message, ##__VA_ARGS__)
#define mssWarnError(module, message, ...) \
    mss_i_warn_error(module, __FILE__, __LINE__, message, ##__VA_ARGS__)
#define mssError(clear, module, message, ...) \
    mss_i_error(clear, module, __FILE__, __LINE__, message, ##__VA_ARGS__)
#define mssErrorErrno(clear, module, message, ...) \
    mss_i_error(clear, module, __FILE__, __LINE__, message " (%s)", ##__VA_ARGS__, strerror(errno))
void mssClearError();
int mssPrintError(pFile fd);
int mssStringError(pXString str);
int mssUserError(pXString str);
int mssStartCapture(pXArray errors, pXArray warnings);
int mssStopCapture(void);

#endif
