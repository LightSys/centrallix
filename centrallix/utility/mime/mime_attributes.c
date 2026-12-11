/************************************************************************/
/* Centrallix Application Server System 				*/
/* Centrallix Core       						*/
/* 									*/
/* Copyright (C) 1999-2026 LightSys Technology Services, Inc.		*/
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

#include "cxlib/mtsession.h"
#include "obj.h"
#include "mime.h"

/*** libmime_ParseAttr - Parses an attribute and stores it in the Mime header as
 *** an attribute.
 ***/
int
libmime_ParseAttr(pMimeHeader this, char* name, char* data, int attrSeekStart, int attrSeekEnd, int nameOffset)
    {
    int seekEnd, seekStart;
    char* beginPtr = NULL;
    char* paramName = NULL;
    char* token = NULL;
    char* currentOffset = NULL;
    char* val_ptr;
    pMimeAttr attr;
    int hasParams;

	/** Keep only the first of a repeated header. **/
	attr = libmime_GetMimeAttr(this, name);
	if (attr && attr->AttrSeekEnd)
	    return 0;

	/** Only these headers have parameters. Other headers may contain semicolons as content. **/
	hasParams = !strcasecmp(name, "Content-Type") || !strcasecmp(name, "Content-Disposition");

	/** Append all data up to the next semicolon. **/
	if (hasParams)
	    {
	    token = strtok_r(data, ";", &currentOffset);
	    if (!token)
		{
		token = currentOffset;
		}
	    }
	else
	    {
	    token = data;
	    }
	libmime_StringTrim(token);

	/** Calculate the seek offset for the attribute value. **/
	seekStart = attrSeekStart;
	seekEnd = seekStart + strlen(token) + (token - data) + nameOffset;

	/** Call the appropriate parse function for the attribute. **/
	/** Handle special attributes. **/
	if (!strcasecmp(name, "Content-Type"))
	    {
	    libmime_SetContentType(this, data);
	    }
	else if (!strcasecmp(name, "Content-Transfer-Encoding"))
	    {
	    libmime_SetTransferEncoding(this, data);
	    }
	/** Check for integer attributes. **/
	else if (!strcasecmp(name, "Content-Length"))
	    {
	    libmime_CreateIntAttr(this, name, NULL, strtol(token, NULL, 10));
	    }
	/** Check for email address attributes. **/
	else if (!strcasecmp(name, "Reply-To") ||
		 !strcasecmp(name, "Sender"))
	    {
	    libmime_ParseEmailAttr(this, name, token);
	    }
	/** Check for email list attributes. **/
	else if (!strcasecmp(name, "To")   ||
		 !strcasecmp(name, "From") ||
		 !strcasecmp(name, "Cc")   ||
		 !strcasecmp(name, "Bcc"))
	    {
	    libmime_ParseEmailListAttr(this, name, token);
	    }
	/** Check for string list attributes. **/
	else if (!strcasecmp(name, "Keywords"))
	    {
	    libmime_ParseCsvAttr(this, name, token);
	    }
	/** Everything else defaults to string. **/
	else
	    {
	    libmime_CreateStringAttr(this, name, NULL, token, 0);
	    }

	/** Set the offset values in the attribute structure. **/
	attr = libmime_GetMimeAttr(this, name);
	if (!attr)
	    {
	    mssError(0, "MIME", "Failed to store header \"%s\".", name);
	    return -1;
	    }
	attr->ValueSeekStart = seekStart;
	attr->ValueSeekEnd = seekEnd;
	attr->AttrSeekStart = attrSeekStart;
	attr->AttrSeekEnd = attrSeekEnd;

	/** Process all parameters until the end of the line. **/
	while (hasParams && (token = strtok_r(NULL, ";", &currentOffset)) != NULL)
	    {
	    /** Does this parameter have a value? **/
	    val_ptr = strchr(token, '=');
	    if (val_ptr)
		{
		*val_ptr = '\0';
		val_ptr++;
		libmime_StringTrim(val_ptr);
		val_ptr = libmime_StringUnquote(val_ptr);
		}

	    /** Store the parameter name. **/
	    paramName = token;

	    /** Trim the parameter name. **/
	    beginPtr = paramName;
	    libmime_StringTrim(paramName);

	    /** If the parameter has no value, default to an empty value. **/
	    if (val_ptr == NULL)
		val_ptr = paramName + strlen(paramName);

	    /** Add the offset from the beginning of the untrimmed parameter name to the beginning of the actual parameter name. **/
	    seekStart = seekEnd + (paramName - beginPtr) + 1; /* NOTE: +1 skips the semicolon. */

	    /** Add the length of the value and the parameter name to the start offset to find the end offset of the parameter. **/
	    seekEnd = seekStart + strlen(val_ptr) + (val_ptr - paramName);

	    /** Store the parameter. **/
	    if (libmime_CreateStringAttr(this, name, paramName, val_ptr, 0) == 0)
		{
		/** Set the offset values in the parameter structure. **/
		libmime_GetMimeParam(this, name, paramName)->ValueSeekStart = seekStart;
		libmime_GetMimeParam(this, name, paramName)->ValueSeekEnd = seekEnd;
		}
	    else
		{
		mssWarnError("MIME",
		    "Skipping parameter \"%s\" of MIME header \"%s\" that could not be stored.",
		    paramName, name
		);
		}
	    }

    return 0;
    }

/*** libmime_ParseEmailAttr - Parses an email address attribute and adds it to
 *** the Mime header.
 ***/
int
libmime_ParseEmailAttr(pMimeHeader this, char* name, char* data)
    {
    pEmailAddr emailAddr = NULL;
    pXArray array = NULL;

	/** Allocate the email address. **/
	emailAddr = (pEmailAddr)nmMalloc(sizeof(EmailAddr));
	if (!emailAddr)
	    {
	    mssError(1, "MIME", "Failed to allocate the email address of header \"%s\".", name);
	    return -1;
	    }

	/** Parse the email address, falling back to text if parsing fails. **/
	if (libmime_ParseAddress(data, emailAddr) < 0)
	    {
	    nmFree(emailAddr, sizeof(EmailAddr));
	    return libmime_CreateStringAttr(this, name, NULL, data, 0);
	    }

	/** Create the email attribute. **/
	if (libmime_CreateStringAttr(this, name, NULL, emailAddr->AddressLine, 0) < 0)
	    {
	    libmime_FreeAddress(emailAddr);
	    return -1;
	    }

	/** Store the struct as a one-item array, like the address list headers. **/
	if (libmime_CreateArrayAttr(this, name, "Struct") < 0 ||
		libmime_GetArrayAttr(this, name, "Struct", &array) < 0 ||
		xaAddItem(array, emailAddr) < 0)
	    {
	    libmime_FreeAddress(emailAddr);
	    return -1;
	    }

    return 0;
    }

/*** libmime_ParseEmailListAttr - Parses an email list attribute and adds it to
 *** the Mime header.
 ***/
int
libmime_ParseEmailListAttr(pMimeHeader this, char* name, char* data)
    {
    XArray emailList;
    int i;

	/** Initialize the email list. **/
	xaInit(&emailList, 4);

	/** Parse the email list into an XArray of email structs. **/
	libmime_ParseAddressList(data, &emailList);

	/** Store the email list as a raw string. **/
	libmime_SetStringAttr(this, name, NULL, data, 0);

	/** Construct and store the string list of email address lines as a parameter. **/
	for (i = 0; i < emailList.nItems; i++)
	    {
	    libmime_AddStringArrayAttr(this, name, "List", ((pEmailAddr)xaGetItem(&emailList, i))->AddressLine);
	    }

	/** Store the email structure list in a parameter. **/
	libmime_AppendArrayAttr(this, name, "Struct", &emailList);

	/** Deinitialize the email list. **/
	xaDeInit(&emailList);

    return 0;
    }

/*** libmime_ParseCsvAttr - Parses a csv list and stores it in an attribute in
 *** the given Mime header.
 ***/
int
libmime_ParseCsvAttr(pMimeHeader this, char* name, char* data)
    {
    char* token = NULL;
    char* currentOffset = NULL;

	/** Get the first item in the list. **/
	token = strtok_r(data, ",", &currentOffset);

	/** If the string is empty, treat it as a single empty item. **/
	if (!token)
	    {
	    token = currentOffset;
	    }

	/** Add all items in the list up until the end of the string. **/
	while (token)
	    {
	    /** Trim the token. **/
	    libmime_StringTrim(token);

	    /** Add the item to the list. **/
	    libmime_AddStringArrayAttr(this, name, NULL, token);

	    /** Attempt to get the next item in the list. **/
	    token = strtok_r(NULL, ",", &currentOffset);
	    }

    return 0;
    }

/*** libmime_CreateIntAttr - Creates and stores an integer attribute in the
 *** given Mime header.
 ***/
int
libmime_CreateIntAttr(pMimeHeader this, char* attr, char* param, int data)
    {
    pTObjData* pPtod = NULL;
    pTObjData ptod = NULL;

	/** Create the ptod (before creating the attribute, in case it fails). **/
	ptod = ptodCreateInt(data);
	if (!ptod)
	    {
	    mssError(0, "MIME", "Failed to create integer attribute \"%s\".", attr);
	    return -1;
	    }

	/** Create the parameter/attribute and store the ptod. **/
	pPtod = libmime_CreateAttrParam(this, attr, param);
	if (!pPtod)
	    {
	    mssError(0, "MIME", "Failed to create integer attribute \"%s\".", attr);
	    ptodFree(ptod);
	    return -1;
	    }
	*pPtod = ptod;

    return 0;
    }

/*** libmime_CreateStringAttr - Creates and stores a string attribute in the
 *** given Mime header.
 ***/
int
libmime_CreateStringAttr(pMimeHeader this, char* attr, char* param, char* data, int flags)
    {
    pTObjData* pPtod = NULL;
    pTObjData ptod = NULL;

	/** Create the ptod (before creating the attribute, in case it fails). **/
	ptod = ptodCreateString(data, flags);
	if (!ptod)
	    {
	    mssError(0, "MIME", "Failed to create string attribute \"%s\".", attr);
	    return -1;
	    }

	/** Create the parameter/attribute and store the ptod. **/
	pPtod = libmime_CreateAttrParam(this, attr, param);
	if (!pPtod)
	    {
	    mssError(0, "MIME", "Failed to create string attribute \"%s\".", attr);
	    ptodFree(ptod);
	    return -1;
	    }
	*pPtod = ptod;

    return 0;
    }

/*** libmime_CreateStringArrayAttr - Creates and stores a string array attribute
 *** in the given Mime header.
 ***/
int
libmime_CreateStringArrayAttr(pMimeHeader this, char* attr, char* param)
    {
    pStringVec attrVec = NULL;

	/** Allocate the attribute vector. **/
	attrVec = (pStringVec)nmMalloc(sizeof(StringVec));
	if (!attrVec)
	    {
	    mssError(0, "MIME", "Failed to create string array attribute \"%s\".", attr);
	    return -1;
	    }
	memset(attrVec, 0, sizeof(StringVec));

	/** Create the attribute with the allocated StringVec. **/
	if (libmime_CreateAttr(this, attr, param, attrVec, DATA_T_STRINGVEC) < 0)
	    {
	    nmFree(attrVec, sizeof(StringVec));
	    return -1;
	    }

    return 0;
    }

/*** libmime_CreateAttr - Creates and stores a generic attribute in the
 *** given Mime header.
 ***/
int
libmime_CreateAttr(pMimeHeader this, char* attr, char* param, void* data, int datatype)
    {
    pTObjData* pPtod = NULL;
    pTObjData ptod = NULL;

	/** Create the ptod (before creating the attribute, in case it fails). **/
	ptod = ptodCreate(data, datatype);
	if (!ptod)
	    {
	    mssError(0, "MIME", "Failed to create generic attribute \"%s\".", attr);
	    return -1;
	    }

	/** Create the attribute/parameter and store the ptod. **/
	pPtod = libmime_CreateAttrParam(this, attr, param);
	if (!pPtod)
	    {
	    mssError(0, "MIME", "Failed to create generic attribute \"%s\".", attr);
	    ptodFree(ptod);
	    return -1;
	    }
	*pPtod = ptod;

    return 0;
    }

/*** libmime_CreateArrayAttr - Creates a generic array attribute in the
 *** given Mime header.
 ***/
int
libmime_CreateArrayAttr(pMimeHeader this, char* attr, char* param)
    {
    pXArray array = NULL;

	/** Allocate the generic array. **/
	array = (pXArray)nmMalloc(sizeof(XArray));
	if (!array)
	    {
	    mssError(0, "MIME", "Failed to create array attribute \"%s\".", attr);
	    return -1;
	    }
	memset(array, 0, sizeof(XArray));
	xaInit(array, 4);

	/** Create an attribute containing the generic array. **/
	if (libmime_CreateAttr(this, attr, param, array, DATA_T_ARRAY) < 0)
	    {
	    xaDeInit(array);
	    nmFree(array, sizeof(XArray));
	    return -1;
	    }

    return 0;
    }

/*** libmime_CreateAttrParam - Creates an attribute or parameter according to the
 *** given names and returns the ptod from the appropriate structure.
 ***/
pTObjData*
libmime_CreateAttrParam(pMimeHeader this, char* attrName, char* paramName)
    {
    pMimeAttr attr = NULL;
    pMimeParam param = NULL;

	/** If the parameter argument is empty, we are creating an attribute. **/
	if (!paramName || !strlen(paramName))
	    {
	    /** Allocate the new attribute. **/
	    attr = (pMimeAttr)nmMalloc(sizeof(MimeAttr));
	    if (!attr)
		{
		mssError(1, "MIME", "Failed to allocate attribute \"%s\".", attrName);
		return NULL;
		}
	    memset(attr, 0, sizeof(MimeAttr));

	    /** Set the name of the attribute. **/
	    attr->Name = nmSysStrdup(attrName);
	    if (!attr->Name)
		{
		mssError(1, "MIME", "Failed to allocate the name of attribute \"%s\".", attrName);
		nmFree(attr, sizeof(MimeAttr));
		return NULL;
		}

	    /** Add the Mime attribute to the attributes array. **/
	    if (libmime_xhAdd(&this->Attrs, attrName, (char*)attr) == -1)
		{
		mssError(1, "MIME", "Attribute \"%s\" already exists.", attrName);
		nmSysFree(attr->Name);
		nmFree(attr, sizeof(MimeAttr));
		return NULL;
		}

	    /** Return the pointer to the relevant ptod. **/
	    return &attr->Ptod;
	    }
	/** Otherwise we are creating a parameter. **/
	else
	    {
	    /** Find the appropriate attribute. **/
	    attr = (pMimeAttr)libmime_xhLookup(&this->Attrs, attrName);
	    if (!attr)
		{
		mssError(1, "MIME", "Failed to find attribute \"%s\".", attrName);
		return NULL;
		}

	    /** Allocate the new parameter. **/
	    param = (pMimeParam)nmMalloc(sizeof(MimeParam));
	    if (!param)
		{
		mssError(1, "MIME", "Failed to allocate parameter \"%s\" of \"%s\".", paramName, attrName);
		return NULL;
		}
	    memset(param, 0, sizeof(MimeParam));

	    /** Set the name of the parameter. **/
	    param->Name = nmSysStrdup(paramName);
	    if (!param->Name)
		{
		mssError(1, "MIME", "Failed to allocate the name of parameter \"%s\".", paramName);
		nmFree(param, sizeof(MimeParam));
		return NULL;
		}

	    /** If necessary, initialize the parameter table. **/
	    if (!attr->Params.nRows)
		{
		xhInit(&attr->Params, 7, 0);
		}

	    /** Add the Mime parameter to the parameter hash. **/
	    if (libmime_xhAdd(&attr->Params, paramName, (char*)param) == -1)
		{
		mssError(1, "MIME",
		    "Parameter \"%s\" of \"%s\" already exists.",
		    paramName, attrName
		);
		nmSysFree(param->Name);
		nmFree(param, sizeof(MimeParam));
		return NULL;
		}

	    /** Return the pointer to the relevant ptod. **/
	    return &param->Ptod;
	    }

    return NULL;
    }

/*** libmime_GetPtodFromHeader - Gets a PTOD from a header based on the passed
 *** in attribute and param. If param is NULL (or ""), we assume we want the
 *** value of the attr, otherwise search for the param in the XHashTable.
 ***
 *** returns pointer on success, NULL on failure.
 ***/
pTObjData
libmime_GetPtodFromHeader(pMimeHeader this, char* attr, char* param)
    {
    pTObjData* pPtod = NULL;

	pPtod = libmime_GetPtodPointer(this, attr, param);
	if (!pPtod)
	    {
	    return NULL;
	    }

    return *pPtod;
    }

/*** libmime_GetPtodPointer - Gets the pointer to the PTOD from an attribute/parameter
 *** based on the passed in attribute and param. If param is NULL (or ""), we assume
 *** we want the value of the attr, otherwise search for the param in the XHashTable.
 ***
 *** returns pointer on success, NULL on failure
 ***/
pTObjData*
libmime_GetPtodPointer(pMimeHeader this, char* attr, char* param)
    {
    void *ptr = NULL;

	/** Get the attribute value **/
	ptr = (pMimeAttr)libmime_xhLookup(&this->Attrs, attr);
	if (!ptr) return NULL;

	/** If param, search the XHashTable, otherwise return default. **/
	if (param && strlen(param))
	    {
	    if (!((pMimeAttr)ptr)->Params.nRows) return NULL;

	    /** Get the param value **/
	    ptr = (pMimeParam)libmime_xhLookup(&((pMimeAttr)ptr)->Params, param);
	    if (!ptr) return NULL;

	    return &((pMimeParam)ptr)->Ptod;
	    }

    /** No param, so give the default **/
    return &((pMimeAttr)ptr)->Ptod;
    }

/*** libmime_GetAttrParamNames - Parses the attribute and parameter
 *** names from a given raw string from an OS query.
 ***/
int
libmime_GetAttrParamNames(char* raw, char** attr, char** param)
    {
	/** Separate the raw string on a separating period. **/
	*attr = raw;
	*param = strchr(raw, '.');

	/** If there is no separator, the entire string is the attribute name. **/
	if (!*param)
	    {
	    *attr = raw;
	    *param = NULL;

	    return 0;
	    }

	/** Null terminate the attribute and point param to the character after it. **/
	**param = '\0';
	(*param)++;

    return 0;
    }

/*** libmime_GetMimeAttr - Gets the given Mime attribute structure from the given
 *** Mime header.
 ***/
pMimeAttr
libmime_GetMimeAttr(pMimeHeader this, char* attr)
    {
    return (pMimeAttr)libmime_xhLookup(&this->Attrs, attr);
    }

/*** libmime_GetMimeParam - Gets the given Mime parameter structure from the given
 *** Mime header.
 ***/
pMimeParam
libmime_GetMimeParam(pMimeHeader this, char* attr, char* param)
    {
    pMimeAttr attrStruct;

	attrStruct = libmime_GetMimeAttr(this, attr);

	/** Makes sure the struct exists, and that
	 ** we don't look for a param in an uninitialized hash.
	 **/
	if (!attrStruct || !attrStruct->Params.nRows) return NULL;

    return (pMimeParam)libmime_xhLookup(&attrStruct->Params, param);
    }

/*** libmime_GetIntAttr - Gets an integer attribute from the
 *** given Mime header and stores it into ret.
 *** returns 0 on success, -1 on failure
 ***/
int
libmime_GetIntAttr(pMimeHeader this, char* attr, char* param, int* ret)
    {
    pTObjData ptod = NULL;

	ptod = libmime_GetPtodFromHeader(this, attr, param);
	if (!ptod) return -1;
	*ret = ptod->Data.Integer;

    return 0;
    }

/*** libmime_GetStringAttr - Gets a string attribute from the
 *** given Mime header.
 *** returns 0 on success, -1 on failure
 ***/
int
libmime_GetStringAttr(pMimeHeader this, char* attr, char* param, char** ret)
    {
    pTObjData ptod = NULL;

	ptod = libmime_GetPtodFromHeader(this, attr, param);
	if (!ptod) return -1;

	*ret = ptod->Data.String;

    return 0;
    }

/*** libmime_GetStringArrayAttr - Gets a string array attribute from the
 *** given Mime header.
 ***/
int
libmime_GetStringArrayAttr(pMimeHeader this, char* attr, char* param, pStringVec* ret)
    {
    pTObjData ptod = NULL;

	ptod = libmime_GetPtodFromHeader(this, attr, param);
	if (!ptod) return -1;

	*ret = ptod->Data.StringVec;

    return 0;
    }

/*** libmime_GetAttr - Gets a generic attribute from the
 *** given Mime header.
 ***/
int
libmime_GetAttr(pMimeHeader this, char* attr, char* param, void** ret)
    {
    pTObjData ptod = NULL;

	ptod = libmime_GetPtodFromHeader(this, attr, param);
	if (!ptod) return -1;

	*ret = ptod->Data.Generic;

    return 0;
    }

/*** libmime_GetArrayAttr - Gets a generic array attribute from the given
 *** Mime header.
 ***/
int
libmime_GetArrayAttr(pMimeHeader this, char* attr, char* param, pXArray* ret)
    {
    pTObjData ptod = NULL;

	ptod = libmime_GetPtodFromHeader(this, attr, param);
	if (!ptod) return -1;

	*ret = (pXArray)ptod->Data.Generic;

    return 0;
    }

/*** libmime_SetIntAttr - Sets an integer attribute in the
 *** given Mime header.
 ***/
int
libmime_SetIntAttr(pMimeHeader this, char* attr, char* param, int data)
    {
    pTObjData ptod;

	/** Get the old ptod. **/
	ptod = libmime_GetPtodFromHeader(this, attr, param);

	/** If the attr/param does not exist, create it. **/
	if (!ptod)
	    {
	    if (libmime_CreateIntAttr(this, attr, param, data))
		{
		mssError(0, "MIME", "Failed to create integer attribute \"%s\".", attr);
		return -1;
		}
	    return 0;
	    }

	/** Change the data. **/
	ptod->Data.Integer = data;

    return 0;
    }

/*** libmime_SetStringAttr - Sets a string attribute in the
 *** given Mime header.
 *** returns - 0 on success, -1 on failure
 ***/
int
libmime_SetStringAttr(pMimeHeader this, char* attr, char* param, char* data, int flags)
    {
    pTObjData *pPtod = NULL;
    pTObjData ptod = NULL;

	/** Get the old ptod. **/
	pPtod = libmime_GetPtodPointer(this, attr, param);

	/** Use the new flags if we are passed specific values. **/
	if (flags < 0)
	    {
	    /** Use flags from old ptod if we have it, otherwise assume 0 **/
	    if (pPtod && *pPtod) flags = (*pPtod)->Flags;
	    else flags = 0;
	    }

	/** If our pointer to our other pointer is NULL or our pointer is NULL: create the attr/param. **/
	if (!pPtod || !*pPtod)
	    {
	    if (libmime_CreateStringAttr(this, attr, param, data, flags))
		{
		mssError(0, "MIME", "Failed to create string attribute \"%s\".", attr);
		return -1;
		}
	    return 0;
	    }

	/** Make the new ptod, keeping the old value on failure. **/
	ptod = ptodCreateString(data, flags);
	if (!ptod)
	    {
	    mssError(0, "MIME", "Failed to set string attribute \"%s\".", attr);
	    return -1;
	    }

	/** Replace the old ptod. **/
	ptodFree(*pPtod);
	*pPtod = ptod;

    return 0;
    }

/*** libmime_SetAttr - Sets a generic attribute in the
 *** given Mime header.
 ***/
int
libmime_SetAttr(pMimeHeader this, char* attr, char* param, void* data, int datatype)
    {
    pTObjData *pPtod = NULL;
    pTObjData ptod = NULL;

	/** Get the old ptod. **/
	pPtod = libmime_GetPtodPointer(this, attr, param);

	/** If our pointer to our other pointer is NULL or our pointer is NULL: create the attr/param. **/
	if (!pPtod || !*pPtod)
	    {
	    if (libmime_CreateAttr(this, attr, param, data, datatype))
		{
		mssError(0, "MIME", "Failed to create attribute \"%s\".", attr);
		return -1;
		}
	    return 0;
	    }

	/** Make the new ptod, keeping the old value on failure. **/
	ptod = ptodCreate(data, datatype);
	if (!ptod)
	    {
	    mssError(0, "MIME", "Failed to set attribute \"%s\".", attr);
	    return -1;
	    }

	/** Replace the old ptod. **/
	ptodFree(*pPtod);
	*pPtod = ptod;

    return 0;
    }

/*** libmime_AddStringArrayAttr - Adds a string to the string array attribute
 *** in the given Mime header.
 ***/
int
libmime_AddStringArrayAttr(pMimeHeader this, char* attr, char* param, char* data)
    {
    pTObjData ptod = NULL;
    pStringVec stringVec;
    char** newVec = NULL;
    int i;

	/** Get the old attribute/parameter ptod. **/
	ptod = libmime_GetPtodFromHeader(this, attr, param);

	/** If the attribute/parameter wasn't found, create it. **/
	if (!ptod)
	    {
	    libmime_CreateStringArrayAttr(this, attr, param);
	    ptod = libmime_GetPtodFromHeader(this, attr, param);
	    if (!ptod)
		{
		mssError(0, "MIME", "Failed to create string array attribute \"%s\".", attr);
		return -1;
		}
	    }

	/** Get the string vector from the attribute. **/
	stringVec = ptod->Data.StringVec;

	/** Allocate a new string array. **/
	const size_t oldVecSize = stringVec->nStrings * sizeof(char*);
	const size_t newVecSize = oldVecSize + (1 * sizeof(char*));
	newVec = (char**)nmSysMalloc(newVecSize);
	if (!newVec)
	    {
	    return -1;
	    }
	memset(newVec, 0, newVecSize);

	/** Copy the previous contents to the new vector. **/
	for (i = 0; i < stringVec->nStrings; i++)
	    {
	    newVec[i] = stringVec->Strings[i];
	    }

	/** Append the new data to the string vector. **/
	newVec[i] = nmSysStrdup(data);
	if (!newVec[i])
	    {
	    nmSysFree(newVec);
	    return -1;
	    }

	/** Replace the old vector. **/
	if (stringVec->Strings != NULL) nmSysFree(stringVec->Strings);
	stringVec->Strings = newVec;
	stringVec->nStrings++;

    return 0;
    }

/*** libmime_AppendStringArrayAttr - Appends an XArray of strings to the string
 *** array attribute in the given Mime header.
 ***/
int
libmime_AppendStringArrayAttr(pMimeHeader this, char* attr, char* param, pXArray dataList)
    {
    pTObjData ptod = NULL;
    pStringVec stringVec;
    char** newVec;
    int i, j;

	/** Get the old attribute/parameter ptod. **/
	ptod = libmime_GetPtodFromHeader(this, attr, param);

	/** If the attribute/parameter wasn't found, create it. **/
	if (!ptod)
	    {
	    libmime_CreateStringArrayAttr(this, attr, param);
	    ptod = libmime_GetPtodFromHeader(this, attr, param);
	    if (!ptod)
		{
		mssError(0, "MIME", "Failed to create string array attribute \"%s\".", attr);
		return -1;
		}
	    }

	/** Get the string vector from the attribute. **/
	stringVec = ptod->Data.StringVec;

	/** Allocate a new string vector. **/
	const size_t oldVecSize = stringVec->nStrings * sizeof(char*);
	const size_t newVecSize = oldVecSize + (dataList->nItems * sizeof(char*));
	newVec = (char**)nmSysMalloc(newVecSize);
	if (!newVec)
	    {
	    return -1;
	    }
	memset(newVec, 0, newVecSize);

	/** Copy the old string vector to the new one. **/
	for (i = 0; i < stringVec->nStrings; i++)
	    {
	    newVec[i] = stringVec->Strings[i];
	    }

	/** Append the contents of the XArray data list. **/
	for (j = 0; j < dataList->nItems; j++)
	    {
	    newVec[i+j] = nmSysStrdup((char*)xaGetItem(dataList, j));
	    if (!newVec[i+j])
		{
		while (j-- > 0) nmSysFree(newVec[i+j]);
		nmSysFree(newVec);
		return -1;
		}
	    }

	/** Replace the old string vector with the new one. **/
	if (stringVec->Strings != NULL) nmSysFree(stringVec->Strings);
	stringVec->Strings = newVec;
	stringVec->nStrings += dataList->nItems;

    return 0;
    }

/*** libmime_AddArrayAttr - Adds a generic element to a generic array
 *** attribute in the given Mime header.
 ***/
int
libmime_AddArrayAttr(pMimeHeader this, char* attr, char* param, void* data)
    {
    pTObjData ptod = NULL;
    pXArray array;

	/** Get the old attribute/parameter ptod. **/
	ptod = libmime_GetPtodFromHeader(this, attr, param);

	/** If the attribute/parameter wasn't found, create it. **/
	if (!ptod)
	    {
	    libmime_CreateArrayAttr(this, attr, param);
	    ptod = libmime_GetPtodFromHeader(this, attr, param);
	    if (!ptod)
		{
		mssError(0, "MIME", "Failed to create array attribute \"%s\".", attr);
		return -1;
		}
	    }

	/** Get the array from the attribute. **/
	array = (pXArray)ptod->Data.Generic;

	/** Add the item to the XArray. **/
	xaAddItem(array, data);

    return 0;
    }

/*** libmime_AppendArrayAttr - Adds an XArray of generic elements to a generic
 *** array attribute in the given Mime header.
 ***/
int
libmime_AppendArrayAttr(pMimeHeader this, char* attr, char* param, pXArray dataList)
    {
    pTObjData ptod = NULL;
    pXArray array;
    int i;

	/** Get the old attribute/parameter ptod. **/
	ptod = libmime_GetPtodFromHeader(this, attr, param);

	/** If the attribute/parameter wasn't found, create it. **/
	if (!ptod)
	    {
	    libmime_CreateArrayAttr(this, attr, param);
	    ptod = libmime_GetPtodFromHeader(this, attr, param);
	    if (!ptod)
		{
		mssError(0, "MIME", "Failed to create array attribute \"%s\".", attr);
		return -1;
		}
	    }

	/** Get the array from the attribute. **/
	array = (pXArray)ptod->Data.Generic;

	/** Add the items from the data list to the XArray. **/
	for (i = 0; i < xaCount(dataList); i++)
	    {
	    xaAddItem(array, xaGetItem(dataList, i));
	    }

    return 0;
    }

/*** libmime_ClearAttr - Deallocates an attribute and all its contents.
 *** Designed as a callback for the xhClear function.
 ***/
int
libmime_ClearAttr(char* attr_c, void* arg)
    {
    pMimeAttr attr = (pMimeAttr)attr_c;

	/** Take care of any special deallocation needs. **/
	libmime_ClearSpecials(attr->Ptod);

	/** Clear the parameters. **/
	if (attr->Params.nRows)
	    {
	    libmime_xhDeInit(&attr->Params, libmime_ClearParam);
	    }

	/** Free the data memory of the attribute. **/
	ptodFree(attr->Ptod);

	/** Free the attribute memory. **/
	nmSysFree(attr->Name);
	nmFree(attr, sizeof(MimeAttr));

    return 0;
    }

/*** libmime_ClearParam - Deallocates a parameter and all its contents.
 *** Designed as a callback for the xhClear function.
 ***/
int
libmime_ClearParam(char* param_c, void* arg)
    {
    pMimeParam param = (pMimeParam)param_c;

	/** Take care of any special deallocation needs. **/
	libmime_ClearSpecials(param->Ptod);

	/** Free the data memory of the parameter. **/
	ptodFree(param->Ptod);

	/** Free the parameter memory. **/
	nmSysFree(param->Name);
	nmFree(param, sizeof(MimeParam));

    return 0;
    }

/*** libmime_ClearSpecials - Deallocate any special cases in the given
 *** attribute/parameter ptod.
 *** NOTE: This function assumes a few things about how attributes are
 *** allocated:
 ***     - StringVec attributes contain arrays of nmSysStrdup/nmSysMalloc
 ***       strings which should be freed.
 ***     - Array type attributes contain an XArray of pEmailAddr structs
 ***       which should be freed.
 ***/
int
libmime_ClearSpecials(pTObjData ptod)
    {
    pStringVec stringVec = NULL;
    pXArray array = NULL;
    pEmailAddr addr = NULL;
    int i;

	/** If the data in the ptod is unmanaged, we have to take care of it. **/
	if (ptod->Flags & DATA_TF_UNMANAGED)
	    {
	    /** TODO: Update ptod code to handle StringVec correctly when freeing.
	     ** (Once we decide what correctly is) **/
	    if (ptod->DataType == DATA_T_STRINGVEC)
		{
		/** Get the StringVec from the ptod. **/
		stringVec = (pStringVec)ptod->Data.StringVec;

		/** Deallocate each string in the StringVec. **/
		for (i = 0; i < stringVec->nStrings; i++)
		    {
		    nmSysFree(stringVec->Strings[i]);
		    }

		/** Deallocate the StringVec string array and the StringVec. **/
		if (stringVec->Strings != NULL) nmSysFree(stringVec->Strings);
		nmFree(stringVec, sizeof(StringVec));
		ptod->Data.StringVec = NULL;
		}
	    /** Handle our custom XArray type attribute. Yeah hijacked type names! **/
	    else if (ptod->DataType == DATA_T_ARRAY)
		{
		/** Get the XArray from the ptod. **/
		array = (pXArray)ptod->Data.Generic;

		/** Deallocate each email in the list. **/
		for (i = 0; i < array->nItems; i++)
		    {
		    addr = xaGetItem(array, i);
		    if (addr)
			{
			libmime_FreeAddress(addr);
			addr = NULL;
			}
		    }

		/** Deinit and free the XArray. **/
		xaDeInit(array);
		nmFree(array, sizeof(XArray));
		ptod->Data.Generic = NULL;
		}
	    }

    return 0;
    }

/*** libmime_WriteAttrParam - Adds/sets an attribute/parameter to the given file descriptor.
 ***
 *** NOTE: Assumes that the file descriptor points to the location to which
 *** the attribute/parameter should be written. When the function returns the file
 *** descriptor should point to the offset after the attribute/parameter value.
 ***/
int
libmime_WriteAttrParam(pFile fd, pMimeHeader msg, char* attrName, char* paramName, int type, pObjData val)
    {
    XString output;
    XString data;
    pTObjData ptod;
    int bytesWritten;
    int i;

	/** Initialize the strings. **/
	xsInit(&data);
	xsInit(&output);

	/** Convert the value into a string. **/
	if (type != DATA_T_INTEGER)
	    {
	    objDataToString(&data, type, val->Generic, 0);
	    }
	else
	    {
	    objDataToString(&data, type, &val->Integer, 0);
	    }

	/** Construct the output string. **/
	if (!paramName)
	    {
	    xsConcatPrintf(&output, "%s: %s", attrName, data.String);
	    }
	else
	    {
	    xsConcatPrintf(&output, " %s=%s", paramName, data.String);
	    }

	bytesWritten = fdWrite(fd, output.String, strlen(output.String), 0, FD_U_PACKET);

	/** Add the new attribute to the header. **/
	if (bytesWritten <= 0)
	    {
	    goto error;
	    }

	/** Correct the message offsets for the new attribute. **/
	msg->HdrSeekEnd += bytesWritten;
	msg->MsgSeekStart += bytesWritten;
	msg->MsgSeekEnd += bytesWritten;

	/** Add the attribute to the attribute array according to its datatype. **/
	switch (type)
	    {
	    case DATA_T_INTEGER:
		libmime_SetIntAttr(msg, attrName, paramName, val->Integer);
		break;
	    case DATA_T_STRING:
		libmime_SetStringAttr(msg, attrName, paramName, val->String, 0);
		break;
	    case DATA_T_STRINGVEC:
		/** Get the ptod and clear the string array. **/
		ptod = libmime_GetPtodFromHeader(msg, attrName, paramName);
		if (!libmime_ClearSpecials(ptod))
		    {
		    goto error;
		    }

		/** Add the strings given to the string array. **/
		for (i = 0; i < val->StringVec->nStrings; i++)
		    {
		    libmime_AddStringArrayAttr(msg, attrName, paramName, val->StringVec->Strings[i]);
		    }
		break;
	    case DATA_T_ARRAY:
		/** Get the ptod and clear the array. **/
		ptod = libmime_GetPtodFromHeader(msg, attrName, paramName);
		if (!libmime_ClearSpecials(ptod))
		    {
		    goto error;
		    }

		/** Add the values to the array. **/
		libmime_AppendArrayAttr(msg, attrName, paramName, (pXArray)val->Generic);
		break;
	    default:
		libmime_SetAttr(msg, attrName, paramName, val->Generic, type);
		break;
	    }

	/** Deinitialze the strings. **/
	xsDeInit(&output);
	xsDeInit(&data);

    return 0;

    error:
	xsDeInit(&output);
	xsDeInit(&data);

	return -1;
    }

