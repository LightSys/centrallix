/************************************************************************/
/* Centrallix Application Server System 				*/
/* Centrallix Core       						*/
/* 									*/
/* Copyright (C) 1999-2001 LightSys Technology Services, Inc.		*/
/* 									*/
/* This program is free software; you can redistribute it and/or modify	*/
/* it under the terms of the GNU General Public License as published by	*/
/* the Free Software Foundation; either version 2 of the License, or	*/
/* (at your option) any later version.					*/
/* 									*/
/* This program is distributed in the hope that it will be useful,	*/
/* but WITHOUT ANY WARRANTY; without even the implied warranty of	*/
/* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the	*/
/* GNU General Public License for more details.				*/
/* 									*/
/* You should have received a copy of the GNU General Public License	*/
/* along with this program; if not, write to the Free Software		*/
/* Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  		*/
/* 02111-1307  USA							*/
/*									*/
/* A copy of the GNU General Public License has been included in this	*/
/* distribution in the file "COPYING".					*/
/* 									*/
/* Module: 	libmime							*/
/* Author:	Luke Ehresman (LME)					*/
/* Creation:	August 12, 2002						*/
/* Description:	Provides MIME parsing facilities used mainly in the	*/
/*		MIME object system driver (objdrv_mime.c)		*/
/************************************************************************/

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>
#include "cxlib/mtask.h"
#include "cxlib/mtsession.h"
#include "cxlib/strtcpy.h"
#include "obj.h"
#include "mime.h"

/*  libmime_Cleanup
**
**  Deallocates all memory used for the mime message
*/
void
libmime_Cleanup(pMimeHeader msg)
    {
    // FIXME FIXME
    // Do cleanup stuff.. memory leaking now!
    return;
    }

/*  libmime_StringLTrim
**
**  Trims whitespace off the left side of a string.
*/
int
libmime_StringLTrim(char *str)
    {
    int i;

    for (i=0; i < strlen(str) &&
		(str[i] == '\r' ||
		 str[i] == '\n' ||
		 str[i] == '\t' ||
		 str[i] == ' '); i++);
    memmove(str, str+i, strlen(str)-i);
    str[strlen(str)-i] = '\0';

    return 0;
    }

/*  libmime_StringRTrim
**
**  Trims whitespace off the right side of a string.
*/
int
libmime_StringRTrim(char *str)
    {
    int i;

    for (i=strlen(str)-1; i >= 0 &&
		(str[i] == '\r' ||
		 str[i] == '\n' ||
		 str[i] == '\t' ||
		 str[i] == ' '); i--);
    str[i+1] = '\0';

    return 0;
    }

/*  libmime_StringTrim
**
**  Trims whitespace off both sides of a string.
*/
int
libmime_StringTrim(char *str)
    {
    libmime_StringLTrim(str);
    libmime_StringRTrim(str);

    return 0;
    }

/*  libmime_StringFirstCaseCmp
**
**  Checks if the first part of the given string matches the second string.
**  This function is case insensitive.
*/
int
libmime_StringFirstCaseCmp(char *s1, char *s2)
    {
    while (*s2)
	{
	if ((*s1 & 0xDF) >= 'A' && (*s1 & 0xDF) <= 'Z' &&
	    (*s2 & 0xDF) >= 'A' && (*s2 & 0xDF) <= 'Z')
	    {
	    if ((*s1 & 0xDF) != (*s2 & 0xDF))
		return ((*s1 & 0xDF) > (*s2 & 0xDF))*2-1;
	    }
	else
	    {
	    if (*s1 != *s2) return (*s1 > *s2)*2-1;
	    }
	s1++;
	s2++;
	}
    return 0;
    }

/*
**  libmime_PrintAddrList
*/
int
libmime_PrintAddressList(pXArray xary, int level)
    {
    int i,j;
    pEmailAddr addr;

    for (i=0; i < xaCount(xary); i++)
	{
	addr = xaGetItem(xary, i);
	if (i || level)
	    {
	    printf("                ");
	    for (j=0; j < level; j++)
		printf("    ");
	    }
	if (addr->Group)
	    {
	    printf("[GROUP: %s]\n", addr->Display);
	    libmime_PrintAddressList(addr->Group, level+1);
	    }
	else
	    {
	    if (strlen(addr->Display))
		printf("\"%s\" ", addr->Display);
	    printf("%s@%s\n", addr->Mailbox, addr->Host);
	    }
	}
    return 0;
    }

/*  libmime_StringUnquote
**
**  Internal function used to unquote strings if they are quoted.
*/
char*
libmime_StringUnquote(char *str)
    {
    /** Strip trailing spaces... **/
    while(strlen(str) && str[strlen(str)-1] == ' ')
	{
	str[strlen(str)-1] = 0;
	}

    /** If quoted, drop the quotes! **/
    if (*str == '"' && str[strlen(str)-1] == '"')
	{
	str[strlen(str)-1] = 0;
	return str+1;
	}
    if (*str == '\'' && str[strlen(str)-1] == '\'')
	{
	str[strlen(str)-1] = 0;
	return str+1;
	}
    return str;
    }

/*  libmime_B64Purify
**
**  Removes all characters from a Base64 string that are not part
**  of the Base64 alphabet.
*/
int
libmime_B64Purify(char *string)
    {
    char *wrk, *tmp;
    static char allowset[65] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=";
    int rem=0;

    for (wrk = string; *wrk;)
	{
	if (strchr(allowset, *wrk) != NULL)
	    wrk++;
	else
	    {
	    char ch = *wrk;
	    for (tmp = wrk; tmp;)
		{
		memmove(tmp, tmp+1, strlen(tmp+1)+1);
		tmp = strchr(tmp, ch);
		rem++;
		}
	    }
	}
    return rem;
    }

/*  libmime_ContentExtension
**
**  Modifies the first parameter to contain the three leter extension
**  that is associated with the given content type and subtype.  str_len
**  is the size of the str buffer.
*/
int
libmime_ContentExtension(char *str, size_t str_len, int type, char *subtype)
    {
    switch (type)
	{
	case MIME_TYPE_TEXT:
	    if (!strlen(subtype) || !strcasecmp(subtype, "plain"))
		strtcpy(str, "txt", str_len);
	    else if (!strcasecmp(subtype, "html"))
		strtcpy(str, "html", str_len);
	    else if (!strcasecmp(subtype, "richtext"))
		strtcpy(str, "rtf", str_len);
	    else
		return 0;
	    break;
	case MIME_TYPE_MULTIPART:
	    return 0;
	    break;
	case MIME_TYPE_APPLICATION:
	    return 0;
	    break;
	case MIME_TYPE_MESSAGE:
	    if (!strlen(subtype) || !strcasecmp(subtype, "rfc822"))
		strtcpy(str, "msg", str_len);
	    else
		return 0;
	    break;
	case MIME_TYPE_IMAGE:
	    if (!strcasecmp(subtype, "jpg") || !strcasecmp(subtype, "jpeg"))
		strtcpy(str, "jpg", str_len);
	    else if (!strcasecmp(subtype, "png"))
		strtcpy(str, "png", str_len);
	    else if (!strcasecmp(subtype, "gif"))
		strtcpy(str, "gif", str_len);
	    else if (!strcasecmp(subtype, "pbm"))
		strtcpy(str, "pbm", str_len);
	    else
		return 0;
	    break;
	case MIME_TYPE_AUDIO:
	    if (!strcasecmp(subtype, "wav"))
		strtcpy(str, "wav", str_len);
	    else if (!strcasecmp(subtype, "basic"))
		strtcpy(str, "au", str_len);
	    else
		return 0;
	    break;
	case MIME_TYPE_VIDEO:
	    return 0;
	    break;
	}
    return 1;
    }

/*
**  libmime_StringToLower
**
**  Converts a string to lower case
*/
int
libmime_StringToLower(char *str)
    {
    char *ptr;

    ptr = str;
    while (*ptr != 0)
	{
	//fprintf(stderr, "CH: %c\n", *ptr);
	*ptr = tolower(*ptr);
	ptr++;
	}
    return 1;
    }
