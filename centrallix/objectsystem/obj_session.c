#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "obj.h"
#include "cxlib/mtask.h"
#include "cxlib/mtsession.h"
#include "cxlib/xarray.h"
#include "cxlib/xhash.h"
#include "cxlib/magic.h"
#include "cxlib/strtcpy.h"

/************************************************************************/
/* Centrallix Application Server System 				*/
/* Centrallix Core       						*/
/* 									*/
/* Copyright (C) 1998-2026 LightSys Technology Services, Inc.		*/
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
/* Module: 	obj.h, obj_*.c    					*/
/* Author:	Greg Beeley (GRB)					*/
/* Creation:	October 26, 1998					*/
/* Description:	Implements the ObjectSystem part of the Centrallix.    */
/*		The various obj_*.c files implement the various parts of*/
/*		the ObjectSystem interface.				*/
/*		--> obj_session.c: implements the session-management of	*/
/*		the objectsystem.					*/
/************************************************************************/



/*** Opens an OSML session, which is needed to open objects.  Close it with
 *** objCloseSession().
 ***
 *** @param current_dir The working directory for relative paths, e.g. "/".
 *** @returns The new session, or NULL if an error occurs.
 ***/
pObjSession 
objOpenSession(char* current_dir)
    {
    pObjSession this;

	/** Allocate the session **/
	this = (pObjSession)nmMalloc(sizeof(ObjSession));
	if (!this) return NULL;

	/** Setup the session structure **/
	if (strtcpy(this->CurrentDirectory, current_dir, sizeof(this->CurrentDirectory)) < 0)
	    {
	    mssError(1, "OSML", "Failed to open session: working directory '%s' exceeds %d characters", current_dir, (int)sizeof(this->CurrentDirectory) - 1);
	    nmFree(this, sizeof(ObjSession));
	    return NULL;
	    }
	xaInit(&(this->OpenObjects),16);
	xaInit(&(this->OpenQueries),16);
	this->Trx = NULL;
	this->Magic = MGK_OBJSESSION;
	xhqInit(&(this->DirectoryCache), 256, 0, 509, obj_internal_DiscardDC, 0);
	this->Handle = xhnAllocHandle(&(OSYS.SessionHandleCtx), this);
	this->Flags = 0;

	/** Add to the sessions list **/
	xaAddItem(&(OSYS.OpenSessions),(void*)this);

    return this;
    }


/*** Closes an OSML session, along with any objects and queries open in it.
 ***
 *** @param this The session to close.
 *** @returns 0, always.
 ***/
int 
objCloseSession(pObjSession this)
    {
    int i;
    int closed;
    pObject obj;

	ASSERTMAGIC(this, MGK_OBJSESSION);

	/** Close session being re-entered? **/
	if (this->Flags & OBJ_SESS_F_CLOSING)
	    {
	    mssWarn("OSML", "Bark! Session close was re-entered.");
	    return 0;
	    }
	this->Flags |= OBJ_SESS_F_CLOSING;

	xhnFreeHandle(&(OSYS.SessionHandleCtx), this->Handle);

	/** Uncache any cached node objects **/
	xhqDeInit(&(this->DirectoryCache));

	/** Close any open queries **/
	while(this->OpenQueries.nItems)
	    {
	    objQueryClose((pObjQuery)(this->OpenQueries.Items[0]));
	    }

	/** Close any open objects **/
	while(this->OpenObjects.nItems)
	    {
	    i = 0;
	    closed = 0;
	    while(i < this->OpenObjects.nItems)
		{
		obj = (pObject)this->OpenObjects.Items[i];
		if (obj->Flags & OBJ_F_UNMANAGED)
		    {
		    i++;
		    continue;
		    }
		objClose(obj);
		closed++;
		}
	    if (!closed)
		{
		mssWarn("OSML", "Bark! %d unmanaged object(s) remained unclosed at session destroy.", this->OpenObjects.nItems);
		for(i=0;i<this->OpenObjects.nItems;i++)
		    {
		    obj = (pObject)this->OpenObjects.Items[i];
		    printf("Unclosed: %s\n", obj_internal_PathPart(obj->Pathname, 0, 0));
		    }
		break;
		}
	    }

	/** Remove from the session list **/
	xaRemoveItem(&(OSYS.OpenSessions),xaFindItem(&(OSYS.OpenSessions),(void*)this));

	/** Free the memory **/
	if (this->Trx) obj_internal_FreeTree(this->Trx);
	xaDeInit(&(this->OpenObjects));
	xaDeInit(&(this->OpenQueries));
	nmFree(this,sizeof(ObjSession));

    return 0;
    }


/*** objSetWD - sets the current working directory to that of an open
 *** object.
 ***/
int
objSetWD(pObjSession this, pObject wd)
    {
    ASSERTMAGIC(this, MGK_OBJSESSION);
    if (!strcmp(wd->Pathname->Pathbuf,".")) strtcpy(this->CurrentDirectory, "/", sizeof(this->CurrentDirectory));
    else strtcpy(this->CurrentDirectory, wd->Pathname->Pathbuf+1, sizeof(this->CurrentDirectory));
    return 0;
    }


/*** objGetWD - gets the current working directory.
 ***/
char*
objGetWD(pObjSession this)
    {
    ASSERTMAGIC(this, MGK_OBJSESSION);
    return this->CurrentDirectory;
    }


/*** objUnmanageObject - removes an object from the list of open objects
 *** associated with this session.  This basically means that the object
 *** won't be auto-closed when the session is closed.  This should ONLY
 *** be used when a module can guarantee that the object will otherwise
 *** be closed when the session is closed, such as with open objects
 *** and queries used internally by the multiquery module.
 ***/
int
objUnmanageObject(pObjSession this, pObject obj)
    {
    /*xaRemoveItem(&(this->OpenObjects), xaFindItem(&(this->OpenObjects), (void*)obj));*/
    obj->Flags |= OBJ_F_UNMANAGED;
    return 0;
    }


/*** objUnmanageQuery - removes a query from the list of open queries
 *** associated with this session.  This basically means that the query
 *** won't be auto-closed when the session is closed.  This should ONLY
 *** be used when a module can guarantee that the query will otherwise
 *** be closed when the session is closed, such as with open objects
 *** and queries used internally by the multiquery module.
 ***/
int
objUnmanageQuery(pObjSession this, pObjQuery qy)
    {
    xaRemoveItem(&(this->OpenQueries), xaFindItem(&(this->OpenQueries), (void*)qy));
    return 0;
    }


/*** Commits the top-level object in the session's current transaction.  Use
 *** objCommitObject() to commit a specific object.
 ***
 *** @param this The OSML session.
 *** @returns 0 if successful or if there is nothing to commit, or -1 if an
 *** 	error occurs.
 ***/
int
objCommit(pObjSession this)
    {
    int rval = 0;
    pObject open_obj;

	/** For each open object in the session's transaction tree, do
	 ** a commit operation.  Just top-level object for now (simple case).
	 **/
	if (!this->Trx) return 0;
	open_obj = this->Trx->Object;
	if (open_obj && open_obj->Driver->Commit)
	    rval = open_obj->Driver->Commit(open_obj->Data, &(this->Trx));

    return rval;
    }


/*** objSuspendTransaction - take the existing transaction tree, and suspend
 *** it temporarily.  The transaction tree is returned from this function.  It
 *** can be resumed by calling objResumeTransaction with the returned tree. 
 *** This is used in layered situations to prevent the creation of a tree that
 *** contains data from more than one layer simultaneously.
 ***/
pObjTrxTree
objSuspendTransaction(pObjSession this)
    {
    pObjTrxTree trx;

	trx = this->Trx;
	this->Trx = NULL;

    return trx;
    }


/*** objResumeTransaction - see above.
 ***/
int
objResumeTransaction(pObjSession this, pObjTrxTree trx)
    {

	if (this->Trx)
	    {
	    mssError(1,"OSML","Attempt to resume transaction while existing transaction is in progress");
	    return -1;
	    }

	this->Trx = trx;

    return 0;
    }
