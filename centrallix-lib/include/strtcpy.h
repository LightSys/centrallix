#ifndef _STRTCPY_H
#define _STRTCPY_H

#include <unistd.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

/************************************************************************/
/* Centrallix Application Server System                                 */
/* Centrallix Base Library                                              */
/*                                                                      */
/* Copyright (C) 1998-2026 LightSys Technology Services, Inc.           */
/*                                                                      */
/* You may use these files and this library under the terms of the      */
/* GNU Lesser General Public License, Version 2.1, contained in the     */
/* included file "COPYING".                                             */
/*                                                                      */
/* Module:	strtcpy.h, strtcpy.c                                    */
/* Author:	Greg Beeley (GRB)                                       */
/* Date:	April 14th, 2006                                        */
/*									*/
/* Description:	Provides truncating string functions, which respect the	*/
/*		bounds of the destination and ensure null-termination.	*/
/************************************************************************/


int strtcpy(char* dst, const char* src, size_t dstlen);
int strtcat(char* dst, const char* src, size_t dstlen);
int strtcatf(char* dst, size_t dstlen, size_t* pos, const char* fmt, ...);
int strtcatf_va(char* dst, size_t dstlen, size_t* pos, const char* fmt, va_list ap);

/** Warn at compile time when strtcpy() copies a constant string that never fits. **/
#ifdef __GNUC__
int strtcpy_literal_too_long(char* dst, const char* src, size_t dstlen)
    __attribute__((warning("strtcpy() always truncates this string")));
#define strtcpy(d, s, n) \
    ((__builtin_constant_p(strlen(s)) && __builtin_constant_p(n) && strlen(s) >= (size_t)(n)) \
	? strtcpy_literal_too_long((d), (s), (n)) : (strtcpy)((d), (s), (n)))
#endif

#endif /* not defined _STRTCPY_H */
