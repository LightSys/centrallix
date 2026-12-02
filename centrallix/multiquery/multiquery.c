#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <assert.h>
#include <syslog.h>
#include "ptod.h"
#include "obj.h"
#include "cxlib/mtlexer.h"
#include "expression.h"
#include "cxlib/xstring.h"
#include "multiquery.h"
#include "cxlib/mtsession.h"
#include "application.h"
#include "cxlib/xhandle.h"
#include "centrallix.h"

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
/* Module: 	multiquery.h, multiquery.c 				*/
/* Author:	Greg Beeley (GRB)					*/
/* Creation:	February 19, 1999					*/
/* Description:	Provides support for multiple-object queries (such as	*/
/*		join and union operations, and subqueries).  Used by	*/
/*		the objMultiQuery routine (obj_query.c).		*/
/************************************************************************/



/*** Globals ***/
struct
    {
    XArray		Drivers;
    pFile		Output; /* used for redirecting the print output */
    }
    MQINF;

int mqSetAttrValue(void* inf_v, char* attrname, int datatype, pObjData value, pObjTrxTree* oxt);
int mqGetAttrValue(void* inf_v, char* attrname, int datatype, void* value, pObjTrxTree* oxt);
int mqGetAttrType(void* inf_v, char* attrname, pObjTrxTree* oxt);
int mq_internal_QueryClose(pMultiQuery qy, pObjTrxTree* oxt);


/*** mq_internal_CheckYield() - see if we need to do a thYield() to other
 *** threads due to a long-running query.
 ***/
void
mq_internal_CheckYield(pMultiQuery mq)
    {
    unsigned int ms;

	ms = mtRealTicks() * 1000 / CxGlobals.ClkTck;
	if (ms - mq->StartMsec > 1000 && mq->YieldMsec == 0)
	    {
	    thYield();
	    mq->YieldMsec = mtRealTicks() * 1000 / CxGlobals.ClkTck;
	    }
	else if (ms - mq->YieldMsec > 100)
	    {
	    thYield();
	    mq->YieldMsec = mtRealTicks() * 1000 / CxGlobals.ClkTck;
	    }

    return;
    }


/*** mq_internal_FreeOpenParams - release an EXPRESSION source's parameter
 *** list.
 ***/
int
mq_internal_FreeOpenParams(pXArray list)
    {
    int i;
    pQueryOpenParam param;

	for(i=0; i<list->nItems; i++)
	    {
	    param = (pQueryOpenParam)list->Items[i];
	    if (param->Token) nmSysFree(param->Token);
	    if (param->RawText) nmSysFree(param->RawText);
	    if (param->Expr) expFreeExpression(param->Expr);
	    nmFree(param, sizeof(QueryOpenParam));
	    }
	xaFree(list);

    return 0;
    }


/*** mq_internal_FreeQS - releases memory used by the query syntax tree.
 ***/
int 
mq_internal_FreeQS(pQueryStructure qstree)
    {
    int i;

    	/** First, release memory held by child items **/
	for(i=0;i<qstree->Children.nItems;i++)
	    {
	    mq_internal_FreeQS((pQueryStructure)(qstree->Children.Items[i]));
	    }
	
	/** Release some memory held by structure items. **/
	xaDeInit(&qstree->Children);
	xsDeInit(&qstree->RawData);
	xsDeInit(&qstree->AssignRawData);
	if (qstree->Expr) expFreeExpression(qstree->Expr);
	if (qstree->AssignExpr) expFreeExpression(qstree->AssignExpr);
	if (qstree->OpenParamList) mq_internal_FreeOpenParams(qstree->OpenParamList);
	if (qstree->ParamDisplay) nmSysFree(qstree->ParamDisplay);

	/** Free this structure **/
	nmFree(qstree,sizeof(QueryStructure));

    return 0;
    }


/*** mq_internal_FreeQE - release a query exec tree structure...
 ***/
int
mq_internal_FreeQE(pQueryElement qetree)
    {
    int i;

    	/** Scan through child subtrees first... **/
	for(i=0;i<qetree->Children.nItems;i++)
	    {
	    mq_internal_FreeQE((pQueryElement)(qetree->Children.Items[i]));
	    }

	/** Tell the driver to release this **/
	qetree->Driver->Release(qetree, NULL);

	/** Release the order-by expressions **/
	mq_internal_ClearOrderBy(qetree);

	/** Release memory held by the arrays, etc **/
	xaDeInit(&qetree->Children);
	xaDeInit(&qetree->AttrNames);
	xaDeInit(&qetree->AttrDeriv);
	xaDeInit(&qetree->AttrExprPtr);
	xaDeInit(&qetree->AttrCompiledExpr);
	xaDeInit(&qetree->AttrAssignExpr);

	/** Release expression **/
	if (qetree->Constraint) expFreeExpression(qetree->Constraint);

	/** Release memory for the node itself **/
	nmFree(qetree, sizeof(QueryElement));

    return 0;
    }


/*** mq_internal_AllocQE - allocate a qe structure and initialize its fields
 ***/
pQueryElement
mq_internal_AllocQE()
    {
    pQueryElement qe;

    	/** Allocate and initialize the arrays, etc **/
	qe = (pQueryElement)nmMalloc(sizeof(QueryElement));
	if (!qe) return NULL;
	memset(qe, 0, sizeof(QueryElement));
	xaInit(&qe->Children,16);
	xaInit(&qe->AttrNames,16);
	xaInit(&qe->AttrDeriv,16);
	xaInit(&qe->AttrExprPtr,16);
	xaInit(&qe->AttrCompiledExpr,16);
	xaInit(&qe->AttrAssignExpr,16);
	qe->Parent = NULL;
	qe->Constraint = NULL;
	qe->Flags = 0;
	qe->PrivateData = NULL;
	qe->QSLinkage = NULL;

    return qe;
    }


/*** mq_internal_AddOrderBy - append an expression to a query element's order
 *** by list.  Takes ownership of exp and promises to consume it, even if an
 *** error occurs.
 ***/
int
mq_internal_AddOrderBy(pQueryElement qe, pExpression exp)
    {
    int n;

	if (!exp)
	    {
	    mssError(1,"MQ","Could not add NULL ORDER BY expression.");
	    return -1;
	    }
	n = mq_internal_nOrderBy(qe);
	if (n >= MQ_MAX_ORDERBY)
	    {
	    expFreeExpression(exp);
	    mssError(1,"MQ","Too many ORDER BY expressions (max %d)", MQ_MAX_ORDERBY);
	    return -1;
	    }
	qe->OrderBy[n] = exp;
	qe->OrderBy[n+1] = NULL;

    return 0;
    }


/*** mq_internal_ClearOrderBy - release all of the expressions in a query
 *** element's order by list, leaving the list empty.
 ***/
int
mq_internal_ClearOrderBy(pQueryElement qe)
    {
    int i;

	for(i=0;i<MQ_MAX_ORDERBY && qe->OrderBy[i];i++)
	    {
	    expFreeExpression(qe->OrderBy[i]);
	    qe->OrderBy[i] = NULL;
	    }

    return 0;
    }


/*** mq_internal_nOrderBy - count the expressions in a query element's order
 *** by list.
 ***/
int
mq_internal_nOrderBy(pQueryElement qe)
    {
    int n;

	for(n=0;n<MQ_MAX_ORDERBY && qe->OrderBy[n];n++);

    return n;
    }


/*** Syntax Parser States ***/
typedef enum
    {
    /** when waiting for main clause keyword like SELECT, FROM, WHERE **/
    LookForClause,

    /** when looking at a clause item **/
    SelectItem,
    FromItem,
    WhereItem,
    OrderByItem,
    GroupByItem,
    HavingItem,
    UpdateItem,
    OnDupItem,
    OnDupUpdateItem,

    /** Misc **/
    ParseDone,
    ParseError
    }
    ParserState;


/*** mq_internal_AllocQS - allocate a new qs with a given type.
 ***/
pQueryStructure
mq_internal_AllocQS(int type)
    {
    pQueryStructure this;

    	/** Allocate **/
	this = (pQueryStructure)nmMalloc(sizeof(QueryStructure));
	if (!this) return NULL;
	memset(this, 0, sizeof(QueryStructure));

	/** Fill in the structure **/
	this->NodeType = type;
	this->QELinkage = NULL;
	this->Expr = NULL;
	this->AssignExpr = NULL;
	this->Specificity = 0;
	this->Flags = 0;
	xaInit(&this->Children,16);
	xsInit(&this->RawData);
	xsInit(&this->AssignRawData);

    return this;
    }


/*** mq_internal_SetChainedReferences - for order by and group by clauses, the
 *** field lists might reference the result set column names rather than the
 *** source object attributes.  Here, we set those up so that the REFERENCED
 *** flag reflects the actual underlying objects.
 ***/
int
mq_internal_SetChainedReferences(pQueryStructure qs, pQueryStructure clause)
    {
    /*pQueryStructure clause_item;
    int i,cnt,j;*/

    return 0;
    }


/*** mq_internal_ExprToPresentation - see if we can determine the name of this
 *** data field based on the expression tree - a top level object or property
 *** node can yield the name for us.  However, don't do this if the name is
 *** "objcontent" since that is a special reserved value.
 ***/
int
mq_internal_ExprToPresentation(pExpression exp, char* pres, int maxlen)
    {

	if (exp->NodeType == EXPR_N_OBJECT && strcmp(((pExpression)(exp->Children.Items[0]))->Name,"objcontent"))
	    {
	    strtcpy(pres, ((pExpression)(exp->Children.Items[0]))->Name, maxlen);
	    return 0;
	    }
	else if (exp->NodeType == EXPR_N_PROPERTY && strcmp(exp->Name,"objcontent"))
	    {
	    strtcpy(pres, exp->Name, maxlen);
	    return 0;
	    }

    return -1;
    }


/*** mq_internal_ContentRef - return the property node of a SELECT item that
 *** is a plain reference to objcontent, such as ":objcontent" or
 *** ":report:objcontent".  Returns NULL for any other item.
 ***/
pExpression
mq_internal_ContentRef(pExpression exp)
    {

	if (!exp)
	    return NULL;

	/** Unwrap :object:property **/
	if (exp->NodeType == EXPR_N_OBJECT && exp->Children.nItems == 1)
	    exp = (pExpression)exp->Children.Items[0];
	if (exp->NodeType == EXPR_N_PROPERTY && !strcmp(exp->Name, "objcontent"))
	    return exp;

    return NULL;
    }


/*** mq_internal_ContentSource - find the object whose content a plain
 *** objcontent reference names (see mq_internal_ContentRef).  Returns NULL
 *** when the item is not such a reference or the object is not in the list.
 ***/
pObject
mq_internal_ContentSource(pExpression exp, pParamObjects objlist)
    {
    int id;

	exp = mq_internal_ContentRef(exp);
	if (!exp || !objlist)
	    return NULL;

	/** Leave pathname references and permission checks to the evaluator **/
	if (exp->ObjID == -1 || (objlist->MainFlags & (EXPR_MO_NOCURRENT | EXPR_MO_NOPARENT | EXPR_MO_NOOBJECT)))
	    return NULL;

	/** Only a real object in the list has content to read **/
	id = expObjID(exp, objlist);
	if (id < 0 || id >= objlist->nObjects || objlist->GetAttrFn[id] != objGetAttrValue)
	    return NULL;

    return objlist->Objects[id];
    }


/*** mq_internal_CopyContent - replace the content of dst with a stream of the
 *** content of src, so the copy is not capped by the textsize limit on reading
 *** objcontent as a string.  Leaves the content alone when src and dst are
 *** the same object or have the same path.  Returns the byte count, or -1
 *** on failure.
 ***/
int
mq_internal_CopyContent(pObject src, pObject dst)
    {
    int rval;
    char* src_path;
    char* dst_path;

	/** Copying content onto itself would truncate it before reading **/
	if (src == dst)
	    return 0;
	src_path = objGetPathname(src);
	dst_path = objGetPathname(dst);
	if (src_path != NULL && dst_path != NULL && strcmp(src_path, dst_path) == 0)
	    return 0;

	/** Start both at the beginning, emptying dst **/
	if (objSeek(src, 0) < 0)
	    return -1;
	if (objWrite(dst, "", 0, 0, OBJ_U_SEEK | OBJ_U_TRUNCATE) < 0)
	    return -1;

	rval = objTransfer(src, objRead, dst, objWrite, -1);
	if (rval < 0)
	    mssError(0, "MQ", "Failed to copy objcontent between objects");

    return rval;
    }


/*** mq_internal_ContentEqual - check whether two objects have the same
 *** content.  Returns 1 when src and dst are the same object, have the same
 *** path, or hold the same bytes, and 0 otherwise, including when either
 *** object fails to read.
 ***/
int
mq_internal_ContentEqual(pObject src, pObject dst)
    {
    char src_buf[256];
    char dst_buf[256];
    int src_cnt, dst_cnt, rcnt;
    char* src_path;
    char* dst_path;

	/** Same object or path **/
	if (src == dst)
	    return 1;
	src_path = objGetPathname(src);
	dst_path = objGetPathname(dst);
	if (src_path != NULL && dst_path != NULL && strcmp(src_path, dst_path) == 0)
	    return 1;

	/** Start both at the beginning **/
	if (objSeek(src, 0) < 0 || objSeek(dst, 0) < 0)
	    goto read_failed;

	while (true)
	    {
	    src_cnt = objRead(src, src_buf, sizeof(src_buf), 0, 0);
	    if (src_cnt < 0)
		goto read_failed;

	    /** Equal only if dst ends with src **/
	    if (src_cnt == 0)
		{
		rcnt = objRead(dst, dst_buf, 1, 0, 0);
		if (rcnt < 0)
		    goto read_failed;
		return (rcnt == 0);
		}

	    /** Read as many bytes from dst as src gave **/
	    for (dst_cnt = 0; dst_cnt < src_cnt; dst_cnt += rcnt)
		{
		rcnt = objRead(dst, dst_buf + dst_cnt, src_cnt - dst_cnt, 0, 0);
		if (rcnt < 0)
		    goto read_failed;
		if (rcnt == 0)
		    return 0;
		}

	    if (memcmp(src_buf, dst_buf, src_cnt) != 0)
		return 0;
	    }

    read_failed:
	/** Unreadable content counts as changed, so the caller copies it **/
	mssClearError();

    return 0;
    }


/*** mq_internal_SetCoverage - walk the QE tree and determine what parts
 *** of the tree contain various object references.
 ***/
int
mq_internal_SetCoverage(pQueryStatement stmt, pQueryElement tree)
    {
    int i;
    pQueryElement subtree;

	tree->CoverageMask = 0;

	/** Determine dependencies on all subtrees **/
	for(i=0;i<tree->Children.nItems;i++)
	    {
	    subtree = (pQueryElement)(tree->Children.Items[i]);
	    mq_internal_SetCoverage(stmt, subtree);
	    tree->CoverageMask |= subtree->CoverageMask;
	    }

	/** No children?  projection module - grab the src index **/
	if (tree->Children.nItems == 0)
	    tree->CoverageMask |= (1<<tree->SrcIndex);

    return 0;
    }


/*** mq_internal_SetDependencies - walk the QE tree and determine what the
 *** dependencies are for various projections and joins, as far as the 
 *** constraints go.  This is mainly for outerjoin purposes, so we know
 *** when we don't have to run the slave side of a join.
 ***/
int
mq_internal_SetDependencies(pQueryStatement stmt, pQueryElement tree, pQueryElement parent)
    {
    int i;
    pQueryElement subtree;

	return 0; /* now done by join analysis */

	/** Parent's dependency mask applies to this too **/
	if (parent)
	    tree->DependencyMask = parent->DependencyMask;
	else
	    tree->DependencyMask = 0;

	/** Determine dependencies based on constraint expressions **/
	if (tree->Constraint)
	    tree->DependencyMask |= tree->Constraint->ObjCoverageMask;

	/** Determine dependencies on all subtrees **/
	for(i=0;i<tree->Children.nItems;i++)
	    {
	    subtree = (pQueryElement)(tree->Children.Items[i]);
	    mq_internal_SetDependencies(stmt, subtree, tree);
	    }

	/** Don't include *ourselves* in the dependency mask **/
	tree->DependencyMask &= ~tree->CoverageMask;

    return 0;
    }


/*** mq_qdo_GetAttrType() - get the type of a declared object's attribute.
 ***/
int
mq_qdo_GetAttrType(pObjDataItem qdo, char* attrname)
    {
    pStructInf attr;

	attr = stLookup((pStructInf)qdo->Data, attrname);
	if (!attr)
	    return DATA_T_UNAVAILABLE; /* null / unset */

    return stGetAttrType(attr, 0);
    }


/*** mq_qdo_GetAttrValue() - get the value of a declared object's attribute.
 ***/
int
mq_qdo_GetAttrValue(pObjDataItem qdo, char* attrname, int data_type, pObjData val)
    {
    pStructInf attr;

	attr = stLookup((pStructInf)qdo->Data, attrname);
	if (!attr)
	    return 1; /* null / unset */

    return stGetAttrValue(attr, data_type, val, 0);
    }


/*** mq_qdo_SetAttrValue() - does nothing at present.
 ***/
int
mq_qdo_SetAttrValue(pObjDataItem qdo, char* attrname, int data_type, pObjData val)
    {
    return -1;
    }


/*** mq_internal_AddDeclaredObject() - make a declared object available in the object list
 ***/
int
mq_internal_AddDeclaredObject(pMultiQuery query, pObjDataItem qdo)
    {

	/** Add to master object list too **/
	if (expLookupParam(query->ObjList, qdo->Name, 0) >= 0)
	    return -1;
	if (expAddParamToList(query->ObjList, qdo->Name, (void*)qdo, 0) >= 0)
	    {
	    expSetParamFunctions(query->ObjList, qdo->Name, mq_qdo_GetAttrType, mq_qdo_GetAttrValue, mq_qdo_SetAttrValue);
	    query->nProvidedObjects++;
	    query->ProvidedObjMask = (1<<(query->nProvidedObjects)) - 1;
	    }

    return 0;
    }


/*** mq_internal_IsVolatileExpr() - check whether an expression's value
 *** could differ if the query were run again: it has an external reference
 *** (e.g. getdate()) or a subquery.
 ***/
int
mq_internal_IsVolatileExpr(pExpression exp)
    {
    return (exp && (exp->ObjCoverageMask & (EXPR_MASK_EXTREF | EXPR_MASK_INDETERMINATE)))?1:0;
    }


/*** mq_internal_HasVolatileExpr() - check a query syntax tree for any
 *** volatile expression (see mq_internal_IsVolatileExpr()).  The WHERE and
 *** HAVING clauses are not in the tree once compiled, and are checked where
 *** they are compiled.  Returns 1 if found, 0 if not, or -1 on error.
 ***/
int
mq_internal_HasVolatileExpr(pQueryStructure qs)
    {
    int i;
    int rval;
    pQueryOpenParam param;

	if (thExcessiveRecursion())
	    {
	    mssError(1, "MQ", "Could not analyze query: resource exhaustion occurred");
	    return -1;
	    }

	if (mq_internal_IsVolatileExpr(qs->Expr) || mq_internal_IsVolatileExpr(qs->AssignExpr))
	    return 1;
	if (qs->OpenParamList)
	    {
	    for(i=0; i<qs->OpenParamList->nItems; i++)
		{
		param = (pQueryOpenParam)qs->OpenParamList->Items[i];
		if (mq_internal_IsVolatileExpr(param->Expr))
		    return 1;
		}
	    }
	for(i=0; i<qs->Children.nItems; i++)
	    {
	    rval = mq_internal_HasVolatileExpr((pQueryStructure)qs->Children.Items[i]);
	    if (rval != 0)
		return rval;
	    }

    return 0;
    }


/*** mq_internal_PostProcess - performs some additional processing on the
 *** SELECT, FROM, ORDER-BY, and WHERE clauses after the initial parse has been
 *** completed.
 ***/
int
mq_internal_PostProcess(pQueryStatement stmt, pQueryStructure qs, pQueryStructure sel, pQueryStructure from, pQueryStructure where, 
		 	pQueryStructure ob, pQueryStructure gb, pQueryStructure ct, pQueryStructure ins, pQueryStructure up, pQueryStructure dc,
			pQueryStructure odc, pQueryStructure dec)
    {
    int i,j,cnt,n_assign,exists;
    pQueryStructure subtree;
    pQueryStructure having;
    pQueryStructure orderby_item, last_orderby;
    char* ptr;
    int has_identity;
    pObjDataScope app_scope, target_scope;
    pObjDataItem item;
    int item_type;
    handle_t collection;
    pStructInf obj_data;
    int saved_current_id;
    int rval;

	/** Set up a declared object or collection? **/
	if (dec)
	    {
	    stmt->Flags |= MQ_TF_IMMEDIATE;
	    app_scope = objScopeGetAppScope();
	    item_type = (dec->Flags & MQ_SF_COLLECTION)?OBJ_DI_T_COLLECTION:OBJ_DI_T_OBJECT;

	    /** A collection parameter cannot be redeclared **/
	    item = objScopeLookup(stmt->Query->Scope, dec->Name, item_type, 1);
	    if (item && (item->Flags & OBJ_DI_F_PARAM))
		{
		mssError(1, "MQ", "DECLARE: '%s' is a collection parameter and cannot be declared", dec->Name);
		return -1;
		}

	    /** Already declared at application scope, or (for collections) in this query? **/
	    exists = (objScopeLookupLocal(app_scope, dec->Name, item_type) != NULL);
	    if (item_type == OBJ_DI_T_COLLECTION && objScopeLookupLocal(stmt->Query->Scope, dec->Name, item_type))
		exists = 1;

	    if (!exists)
		{
		/** Query vs application scope; no application context means query scope **/
		target_scope = (app_scope && (dec->Flags & MQ_SF_APPSCOPE))?app_scope:stmt->Query->Scope;

		if (item_type == OBJ_DI_T_COLLECTION)
		    {
		    /** New collection **/
		    collection = objCreateTempObject(stmt->Query->SessionID);
		    if (collection == XHN_INVALID_HANDLE)
			{
			mssError(1, "MQ", "DECLARE COLLECTION: could not allocate temporary collection '%s'", dec->Name);
			return -1;
			}
		    if (!objScopeAdd(target_scope, dec->Name, OBJ_DI_T_COLLECTION, OBJ_DI_F_OWNED, collection, NULL, NULL))
			{
			objDeleteTempObject(collection);
			return -1;
			}
		    }
		else
		    {
		    /** New object **/
		    if (expLookupParam(stmt->Query->ObjList, dec->Name, 0) >= 0)
			{
			mssError(1, "MQ", "DECLARE OBJECT: '%s' already exists in query or query parameter", dec->Name);
			return -1;
			}
		    obj_data = stAllocInf();
		    if (!obj_data)
			return -1;
		    item = objScopeAdd(target_scope, dec->Name, OBJ_DI_T_OBJECT, OBJ_DI_F_OWNED, XHN_INVALID_HANDLE, NULL, obj_data);
		    if (!item)
			{
			stFreeInf(obj_data);
			return -1;
			}
		    if (mq_internal_AddDeclaredObject(stmt->Query, item) < 0)
			{
			mssError(1, "MQ", "DECLARE OBJECT: '%s' already exists in query or query parameter", dec->Name);
			return -1;
			}
		    }
		}
	    }

	/** INSERT clause expression? **/
	if (ins && (ins->Flags & MQ_SF_EXPRESSION))
	    {
	    ins->Expr = expCompileExpression(ins->RawData.String, stmt->Query->ObjList, MLX_F_ICASER | MLX_F_FILENAMES, 0);
	    if (!ins->Expr)
		{
		mssError(0, "MQ", "Error in INSERT expression <%s>", ins->RawData.String);
		return -1;
		}
	    }

	/** INSERT destination parameters **/
	if (ins && mq_internal_SetupOpenParams(stmt, ins, -1) < 0)
	    return -1;

    	/** First, build the object list from the FROM clause **/
	has_identity = 0;
	if (from)
	    {
	    for(i=0;i<from->Children.nItems;i++)
		{
		subtree = (pQueryStructure)(from->Children.Items[i]);
		if (subtree->Flags & MQ_SF_IDENTITY)
		    has_identity = 1;
		}
	    for(i=0;i<from->Children.nItems;i++)
		{
		subtree = (pQueryStructure)(from->Children.Items[i]);
		if (subtree->Flags & MQ_SF_EXPRESSION && !subtree->Presentation[0])
		    snprintf(subtree->Presentation, sizeof(subtree->Presentation), "from_%d", i);
		if (subtree->Flags & MQ_SF_COLLECTION && !subtree->Presentation[0])
		    strtcpy(subtree->Presentation, subtree->Source, sizeof(subtree->Presentation));
		if (subtree->Presentation[0])
		    ptr = subtree->Presentation;
		else
		    ptr = subtree->Source;
		if (expLookupParam(stmt->Query->ObjList, ptr, 0) >= 0)
		    {
		    mssError(1, "MQ", "Data source '%s' already exists in query or query parameter", ptr);
		    return -1;
		    }
		subtree->ObjID = expAddParamToList(stmt->Query->ObjList, ptr, NULL, ((i==0 && !has_identity) || (subtree->Flags & MQ_SF_IDENTITY))?(EXPR_O_CURRENT | EXPR_O_PRESERVEPARENT):0);
		}

	    /** With all sources in the object list, compile FROM clause expressions
	     ** and source parameters.  Unqualified references in them mean the
	     ** source itself.
	     **/
	    for(i=0;i<from->Children.nItems;i++)
		{
		subtree = (pQueryStructure)(from->Children.Items[i]);
		if (subtree->Flags & MQ_SF_EXPRESSION)
		    {
		    saved_current_id = stmt->Query->ObjList->CurrentID;
		    expSetCurrentID(stmt->Query->ObjList, subtree->ObjID);
		    subtree->Expr = expCompileExpression(subtree->RawData.String, stmt->Query->ObjList, MLX_F_ICASER | MLX_F_FILENAMES, 0);
		    stmt->Query->ObjList->CurrentID = saved_current_id;
		    if (!subtree->Expr) 
			{
			mssError(0,"MQ","Error in FROM list expression <%s>", subtree->RawData.String);
			return -1;
			}
		    }
		if (mq_internal_SetupOpenParams(stmt, subtree, subtree->ObjID) < 0)
		    return -1;
		}
	    if (from->Children.nItems > 1 && !has_identity && up)
		{
		mssError(1, "MQ", "UPDATE statement with multiple data sources must have one marked as the IDENTITY source.");
		return -1;
		}
	    if (from->Children.nItems > 0 && !has_identity && dc)
		{
		/** Mark the first one as the identity source **/
		subtree = (pQueryStructure)(from->Children.Items[0]);
		subtree->Flags |= MQ_SF_IDENTITY;
		}
	    if (from->Children.nItems == 1 && !has_identity)
		{
		/** If only one source, it is the identity source **/
		subtree = (pQueryStructure)(from->Children.Items[0]);
		subtree->Flags |= MQ_SF_IDENTITY;
		}
	    }

	/** Ok, got object list.  Now compile the SELECT expressions **/
	n_assign = 0;
	if (sel) for(i=0;i<sel->Children.nItems;i++)
	    {
	    /** Compile the expression **/
	    subtree = (pQueryStructure)(sel->Children.Items[i]);
	    if (subtree->Flags & MQ_SF_ASSIGNMENT)
		{
		if (stmt->Query->Flags & MQ_F_NOUPDATE)
		    {
		    mssError(1, "MQ", "SELECT assignments cannot be used in this query context");
		    return -1;
		    }
		n_assign++;
		}
	    for(j=stmt->Query->nProvidedObjects;j<stmt->Query->ObjList->nObjects;j++) stmt->Query->ObjList->Flags[j] &= ~EXPR_O_REFERENCED;
	    if (!strcmp(subtree->RawData.String,"*") || !strcmp(subtree->RawData.String,"* "))
		{
		subtree->Expr = NULL;
		subtree->ObjCnt = stmt->Query->ObjList->nObjects - stmt->Query->nProvidedObjects;
		strtcpy(subtree->Presentation, "*", sizeof(subtree->Presentation));
		sel->Flags |= MQ_SF_ASTERISK;
		subtree->Flags |= MQ_SF_ASTERISK;
		if (subtree->ObjCnt == 0)
		    {
		    mssError(0,"MQ","Cannot use 'SELECT *' without at least one 'FROM' data source in '%s'", subtree->RawData.String);
		    return -1;
		    }
		for(j=stmt->Query->nProvidedObjects;j<stmt->Query->ObjList->nObjects;j++)
		    {
		    subtree->ObjFlags[j] = EXPR_O_REFERENCED;
		    }
		}
	    else
		{
		subtree->Expr = expCompileExpression(subtree->RawData.String, stmt->Query->ObjList, MLX_F_ICASER | MLX_F_FILENAMES, 0);
		if (!subtree->Expr) 
		    {
		    mssError(0,"MQ","Error in SELECT list expression <%s>", subtree->RawData.String);
		    return -1;
		    }
		cnt = 0;
		for(j=stmt->Query->nProvidedObjects;j<stmt->Query->ObjList->nObjects;j++) 
		    {
		    subtree->ObjFlags[j] = stmt->Query->ObjList->Flags[j];
		    if (subtree->ObjFlags[j] & EXPR_O_REFERENCED) cnt++;
		    }
		subtree->ObjCnt = cnt;

		/** Determine if we need to assign it a generic name **/
		if (subtree->Presentation[0] == '\0')
		    {
		    if (mq_internal_ExprToPresentation(subtree->Expr, subtree->Presentation, sizeof(subtree->Presentation)) < 0)
			{
			snprintf(subtree->Presentation, sizeof(subtree->Presentation), "column_%3.3d", i);
			}
		    }
		else if (!strcmp(subtree->Presentation, "objcontent"))
		    {
		    /** Explicitly labeled "objcontent" **/
		    stmt->Flags |= MQ_TF_OBJCONTENT;
		    }
		}
	    }
	if (n_assign && sel && n_assign == sel->Children.nItems)
	    stmt->Flags |= MQ_TF_ALLASSIGN;
	if (n_assign)
	    stmt->Flags |= MQ_TF_ONEASSIGN;

	/** The on-duplicate clause items **/
	if (odc) for(i=0;i<odc->Children.nItems;i++)
	    {
	    /** Compile the on-duplicate clause expression **/
	    subtree = (pQueryStructure)(odc->Children.Items[i]);
	    if (subtree->NodeType != MQ_T_ONDUPITEM)
		continue;
	    subtree->Expr = expCompileExpression(subtree->RawData.String, stmt->OneObjList, MLX_F_ICASER | MLX_F_FILENAMES, 0);
	    if (!subtree->Expr) 
		{
		mssError(0,"MQ","Error in ON DUPLICATE expression <%s>", subtree->RawData.String);
		return -1;
		}
	    }

	/*** Merge the ORDER BY clauses if there is more than one.  An ORDER BY
	 *** marked DEFAULT is replaced by later ORDER BYs.  An ORDER BY without
	 *** DEFAULT is always kept and later clauses append their keys to it.
	 ***/
	last_orderby = NULL;
	cnt = xaCount(&qs->Children);
	for(i=0;i<cnt;i++) /* Find last ORDER BY */
	    {
	    subtree = (pQueryStructure)xaGetItem(&qs->Children, i);
	    if (subtree->NodeType == MQ_T_ORDERBYCLAUSE)
		last_orderby = subtree;
	    }
	ob = NULL;
	for(i=0;i<cnt;)
	    {
	    subtree = (pQueryStructure)xaGetItem(&qs->Children, i);
	    const bool is_last = (subtree == last_orderby);

	    /** Skip non ORDER BY clauses. **/
	    if (subtree->NodeType != MQ_T_ORDERBYCLAUSE)
		{
		i++;
		continue;
		}

	    /** Drop a DEFAULT clause that isn't the last one. **/
	    if ((subtree->Flags & MQ_SF_DEFAULTORDER) && !is_last)
		{
		/** Remove ORDER BY element. **/
		xaRemoveItem(&qs->Children, i);
		mq_internal_FreeQS(subtree);
		cnt = xaCount(&qs->Children);
		continue;
		}

	    /** Keep the first surviving clause. **/
	    if (ob == NULL)
		{
		ob = subtree;
		i++;
		continue;
		}

	    /** Fold later clauses into the first one. **/
	    for(j=0;j<subtree->Children.nItems;j++)
		{
		orderby_item = (pQueryStructure)xaGetItem(&subtree->Children, j);
		orderby_item->Parent = ob;
		xaAddItem(&ob->Children, (void*)orderby_item);
		}
	    xaClear(&subtree->Children, NULL, NULL);

	    /** Remove ORDER BY element. **/
	    xaRemoveItem(&qs->Children, i);
	    mq_internal_FreeQS(subtree);
	    cnt = xaCount(&qs->Children);
	    }

	/** Compile the order by expressions **/
	if (ob) for(i=0;i<ob->Children.nItems;i++)
	    {
	    subtree = (pQueryStructure)(ob->Children.Items[i]);
	    for(j=stmt->Query->nProvidedObjects;j<stmt->Query->ObjList->nObjects;j++) stmt->Query->ObjList->Flags[j] &= ~EXPR_O_REFERENCED;
	    subtree->Expr = expCompileExpression(subtree->RawData.String, stmt->Query->ObjList, MLX_F_ICASER | MLX_F_FILENAMES, EXPR_CMP_ASCDESC);
	    if (!subtree->Expr)
	        {
		mssError(0,"MQ","Error in ORDER BY expression <%s>", subtree->RawData.String);
		return -1;
		}
	    cnt = 0;
	    for(j=stmt->Query->nProvidedObjects;j<stmt->Query->ObjList->nObjects;j++) 
	        {
		subtree->ObjFlags[j] = stmt->Query->ObjList->Flags[j];
		if (subtree->ObjFlags[j] & EXPR_O_REFERENCED) cnt++;
		}
	    for(j=0;j<stmt->Query->nProvidedObjects;j++)
		{
		if (expFreezeOne(subtree->Expr, stmt->Query->ObjList, j) < 0)
		    {
		    mssError(0, "MQ", "Error evaluating query's ORDER BY expression <%s>", subtree->RawData.String);
		    return -1;
		    }
		}
	    subtree->ObjCnt = cnt;
	    }

	/** Compile the group-by expressions **/
	if (gb) for(i=0;i<gb->Children.nItems;i++)
	    {
	    subtree = (pQueryStructure)(gb->Children.Items[i]);
	    for(j=stmt->Query->nProvidedObjects;j<stmt->Query->ObjList->nObjects;j++) stmt->Query->ObjList->Flags[j] &= ~EXPR_O_REFERENCED;
	    subtree->Expr = expCompileExpression(subtree->RawData.String, stmt->Query->ObjList, MLX_F_ICASER | MLX_F_FILENAMES, EXPR_CMP_ASCDESC);
	    if (!subtree->Expr)
	        {
		mssError(0,"MQ","Error in GROUP BY expression <%s>", subtree->RawData.String);
		return -1;
		}
	    cnt = 0;
	    for(j=stmt->Query->nProvidedObjects;j<stmt->Query->ObjList->nObjects;j++) 
	        {
		subtree->ObjFlags[j] = stmt->Query->ObjList->Flags[j];
		if (subtree->ObjFlags[j] & EXPR_O_REFERENCED) cnt++;
		}
	    subtree->ObjCnt = cnt;
	    }

	/** Compile the update expressions **/
	if (up) for(i=0;i<up->Children.nItems;i++)
	    {
	    subtree = (pQueryStructure)(up->Children.Items[i]);
	    for(j=stmt->Query->nProvidedObjects;j<stmt->Query->ObjList->nObjects;j++) stmt->Query->ObjList->Flags[j] &= ~EXPR_O_REFERENCED;
	    subtree->Expr = expCompileExpression(subtree->RawData.String, stmt->Query->ObjList, MLX_F_ICASER | MLX_F_FILENAMES, 0);
	    if (!subtree->Expr)
	        {
		mssError(0,"MQ","Error in UPDATE expression <%s>", subtree->RawData.String);
		return -1;
		}
	    subtree->AssignExpr = expCompileExpression(subtree->AssignRawData.String, stmt->Query->ObjList, MLX_F_ICASER | MLX_F_FILENAMES, 0);
	    if (!subtree->AssignExpr)
	        {
		mssError(0,"MQ","Error in UPDATE assignment expression <%s>", subtree->AssignRawData.String);
		return -1;
		}
	    cnt = 0;
	    for(j=stmt->Query->nProvidedObjects;j<stmt->Query->ObjList->nObjects;j++) 
	        {
		subtree->ObjFlags[j] = stmt->Query->ObjList->Flags[j];
		if (subtree->ObjFlags[j] & EXPR_O_REFERENCED) cnt++;
		}
	    subtree->ObjCnt = cnt;
	    }

	/** Compile the on-duplicate update expressions **/
	if (odc) for(i=0;i<odc->Children.nItems;i++)
	    {
	    subtree = (pQueryStructure)(odc->Children.Items[i]);
	    if (subtree->NodeType != MQ_T_ONDUPUPDATEITEM)
		continue;
	    subtree->Expr = expCompileExpression(subtree->RawData.String, stmt->Query->ObjList, MLX_F_ICASER | MLX_F_FILENAMES, 0);
	    if (!subtree->Expr)
	        {
		mssError(0,"MQ","Error in UPDATE SET expression <%s>", subtree->RawData.String);
		return -1;
		}
	    subtree->AssignExpr = expCompileExpression(subtree->AssignRawData.String, stmt->Query->ObjList, MLX_F_ICASER | MLX_F_FILENAMES, 0);
	    if (!subtree->AssignExpr)
	        {
		mssError(0,"MQ","Error in UPDATE SET assignment expression <%s>", subtree->AssignRawData.String);
		return -1;
		}
	    }

	/** Merge WHERE clauses if there are more than one **/
	cnt = xaCount(&qs->Children);
	where = NULL;
	for(i=0;i<cnt;i++)
	    {
	    subtree = (pQueryStructure)xaGetItem(&qs->Children, i);
	    if (subtree->NodeType == MQ_T_WHERECLAUSE)
		{
		if (!where)
		    {
		    where = subtree;
		    }
		else
		    {
		    /** merge **/
		    ptr = nmSysStrdup(where->RawData.String);
		    xsQPrintf(&where->RawData, "( %STR ) and ( %STR )", ptr, subtree->RawData.String);
		    nmSysFree(ptr);

		    /** remove the extra where clause **/
		    xaRemoveItem(&qs->Children,i);
		    i--;
		    cnt--;
		    mq_internal_FreeQS(subtree);
		    }
		}
	    }

	/** Merge HAVING clauses if there are more than one **/
	cnt = xaCount(&qs->Children);
	having = NULL;
	for(i=0;i<cnt;i++)
	    {
	    subtree = (pQueryStructure)xaGetItem(&qs->Children, i);
	    if (subtree->NodeType == MQ_T_HAVINGCLAUSE)
		{
		if (!having)
		    {
		    having = subtree;
		    }
		else
		    {
		    /** merge **/
		    ptr = nmSysStrdup(having->RawData.String);
		    xsQPrintf(&having->RawData, "( %STR ) and ( %STR )", ptr, subtree->RawData.String);
		    nmSysFree(ptr);

		    /** remove the extra having clause **/
		    xaRemoveItem(&qs->Children,i);
		    i--;
		    cnt--;
		    mq_internal_FreeQS(subtree);
		    }
		}
	    }

	/** Results that could differ if run again make the statement volatile **/
	rval = mq_internal_HasVolatileExpr(qs);
	if (rval < 0)
	    return -1;
	if (rval > 0)
	    stmt->Flags |= MQ_TF_VOLATILE;

    return 0;
    }


/*** mq_internal_DetermineCoverage - determine which objects 'cover' which parts
 *** of the query's where clause, so the various drivers can intelligently apply
 *** filters...
 ***/
int
mq_internal_DetermineCoverage(pQueryStatement stmt, pExpression where_clause, pQueryStructure qs_where, pQueryStructure qs_select, pQueryStructure qs_update, int level)
    {
    int i,v;
    int sum_objmask = 0;
    int sum_outermask = 0;
    int is_covered = 1;
    int min_id;
    pExpression exp;
    pQueryStructure where_item = NULL;
    pQueryStructure select_item = NULL;
    char presentation[64];

	/** Check coverage mask for leaf nodes first **/
	if (qs_select && where_clause->NodeType == EXPR_N_PROPERTY && where_clause->ObjID == EXPR_OBJID_CURRENT)
	    {
	    /** If no object specified, make sure we have the obj id and thus coverage mask correct **/
	    sum_objmask = where_clause->ObjCoverageMask;
	    min_id = 255;
	    for(i=0;i<qs_select->Children.nItems;i++)
	        {
		select_item = (pQueryStructure)(qs_select->Children.Items[i]);
		if (select_item->Expr && mq_internal_ExprToPresentation(select_item->Expr, presentation, sizeof(presentation)) == 0)
		    {
		    if (!strcmp(presentation, where_clause->Name) && select_item->Expr->ObjID < min_id)
			{
			sum_objmask = where_clause->ObjCoverageMask = select_item->Expr->ObjCoverageMask;
			min_id = where_clause->ObjID = select_item->Expr->ObjID;
			}
		    }
		}
	    }
	else if (qs_update && where_clause->NodeType == EXPR_N_PROPERTY && where_clause->ObjID == EXPR_OBJID_CURRENT)
	    {
	    /** Just leave it alone for now...  we may need to change
	     ** this to refer to the IDENTITY source later on.
	     **/
	    sum_objmask = where_clause->ObjCoverageMask;
	    }
	else if (where_clause->Children.nItems == 0)
	    {
	    /** IF this is a non-property leaf node, just grab the coverage mask. **/
	    sum_objmask = where_clause->ObjCoverageMask;
	    }
	else if (where_clause->NodeType == EXPR_N_OBJECT)
	    {
	    /** If an object node, just grab the coverage mask **/
	    sum_objmask = where_clause->ObjCoverageMask;
	    }
	else
	    {
    	    /** First, call this routine on sub-expressions **/
	    for(i=0;i<where_clause->Children.nItems;i++)
	        {
		/** Call sub-expression **/
	        exp = (pExpression)(where_clause->Children.Items[i]);
	        mq_internal_DetermineCoverage(stmt, exp, qs_where, qs_select, qs_update, level+1);

		/** Sum up the object mask of objs involved, and determine outer members **/
	        sum_objmask |= exp->ObjCoverageMask;
		if (where_clause->NodeType == EXPR_N_COMPARE)
		    {
		    if (((where_clause->Flags & EXPR_F_LOUTERJOIN) && i==0) ||
		        ((where_clause->Flags & EXPR_F_ROUTERJOIN) && i==1))
			{
		        sum_outermask |= exp->ObjCoverageMask;
			}
		    }
		else
		    {
		    sum_outermask |= exp->ObjOuterMask;
		    }
	        }
	    where_clause->ObjCoverageMask = sum_objmask;
	    where_clause->ObjOuterMask = sum_outermask;

	    /** Now check to see if all objects can be covered by this. **/
	    for(i=0;i<where_clause->Children.nItems;i++)
	        {
	        exp = (pExpression)(where_clause->Children.Items[i]);
	        if (exp->ObjCoverageMask && ((exp->ObjCoverageMask & ~EXPR_MASK_EXTREF) != (sum_objmask & ~EXPR_MASK_EXTREF)))
	            {
		    is_covered = 0;
		    break;
	   	    }
	        }

	    /** If this isn't an AND node, it actually is covered... **/
	    if (where_clause->NodeType != EXPR_N_AND) is_covered = 1;
	    }

	/** IF NOT covered, take node's children and make where items from them. **/
	if (!is_covered)
	    {
	    /** Grab out the elements of the AND clause. **/
	    while(where_clause->Children.nItems)
	        {
	        exp = (pExpression)(where_clause->Children.Items[0]);
		where_item = mq_internal_AllocQS(MQ_T_WHEREITEM);
		where_item->Parent = qs_where;
		xaAddItem(&qs_where->Children, (void*)where_item);
		where_item->Expr = exp;
		where_item->Presentation[0] = 0;
		where_item->Name[0] = 0;
		where_item->Source[0] = 0;
		where_item->Expr->Parent = NULL;
		xaRemoveItem(&where_clause->Children,0);

		/** Set the object cnt **/
		if (where_item)
	    	    {
	    	    where_item->ObjCnt = 0;
	    	    v = where_item->Expr->ObjCoverageMask;
	    	    for(i=0;i<EXPR_MAX_PARAMS;i++) 
	        	{
			if ((v & 1) && i >= stmt->Query->nProvidedObjects) where_item->ObjCnt++;
			v >>= 1;
			}
	    	    }
		}

	    /** Convert the AND clause to an INTEGER node with value 1 **/
	    where_clause->NodeType = EXPR_N_INTEGER;
	    where_clause->DataType = DATA_T_INTEGER;
	    where_clause->ObjCoverageMask = 0;
	    where_clause->ObjOuterMask = 0;
	    where_clause->Integer = 1;
	    }

	/** If covered and at top-level, add this as one where-item. **/
	if (is_covered && level == 0)
	    {
	    where_clause->Flags |= EXPR_F_CVNODE;
	    where_item = mq_internal_AllocQS(MQ_T_WHEREITEM);
	    where_item->Parent = qs_where;
	    xaAddItem(&qs_where->Children, (void*)where_item);
	    where_item->Expr = where_clause;
	    where_item->Presentation[0] = 0;
	    where_item->Name[0] = 0;
	    where_item->Source[0] = 0;

	    /** Set the object cnt **/
	    if (where_item)
	    	{
	    	where_item->ObjCnt = 0;
	    	v = where_item->Expr->ObjCoverageMask;
	    	for(i=0;i<EXPR_MAX_PARAMS;i++) 
	            {
		    if ((v & 1) && i >= stmt->Query->nProvidedObjects) where_item->ObjCnt++;
		    v >>= 1;
		    }
	        }
	    }

    return 0;
    }


/*** mq_internal_OptimizeExpr - take the various WHERE expressions and perform
 *** little optimizations on them (like removing (x) AND TRUE types of things)
 ***/
int
mq_internal_OptimizeExpr(pExpression *expr)
    {
    pExpression expr_tmp;
    pExpression i0, i1;
    int i;

	if ((*expr)->Children.nItems == 0) return 0;

    	/** Perform AND TRUE optimization **/
	if ((*expr)->Children.nItems == 2)
	    {
	    /** Do some 'shortcut' assignments **/
	    i0 = (pExpression)((*expr)->Children.Items[0]);
	    i1 = (pExpression)((*expr)->Children.Items[1]);

	    /** Weed out ___ AND TRUE or TRUE AND ___ **/
	    if (i1 && (*expr)->NodeType == EXPR_N_AND && i0->NodeType == EXPR_N_INTEGER && i0->Integer == 1)
		{
		expr_tmp = *expr;
		*expr = i1;
		(*expr)->Parent = expr_tmp->Parent;
		xaRemoveItem(&(expr_tmp->Children),1);
		expFreeExpression(expr_tmp);
		}
	    else if (i1 && (*expr)->NodeType == EXPR_N_AND && i1->NodeType == EXPR_N_INTEGER && i1->Integer == 1)
		{
		expr_tmp = *expr;
		*expr = i0;
		(*expr)->Parent = expr_tmp->Parent;
		xaRemoveItem(&(expr_tmp->Children),0);
		expFreeExpression(expr_tmp);
		}
	    }

	/** Optimize sub-expressions **/
	for(i=0;i<(*expr)->Children.nItems;i++)
	    {
	    mq_internal_OptimizeExpr((pExpression*)&((*expr)->Children.Items[i]));
	    }

    return 0;
    }


/*** mq_internal_ProcessWhere - take the where expression, and remove all OR
 *** components from it by converting them to UNION DISTINCT types of operations,
 *** giving multiple queries, unless the OR is within a subtree that is covered
 *** completely by one directory source.  Then take the remaining elements of
 *** the WHERE expression, and add them as WHERE items in the query syntax
 *** structure.  Whew!!!
 ***/
int
mq_internal_ProcessWhere(pExpression where_clause, pExpression search_at, pQueryStructure *qs)
    {
    /*pQueryStructure new_qs;
    pQueryStructure sub_qs[16];*/

    	/** Is _this_ one an 'OR' expression node? **/
	if (search_at->NodeType == EXPR_N_OR)
	    {
	    }

    return 0;
    }


/*** mq_internal_ParseSelectItem - create a single SELECT item.  This is also
 *** used by the Upsert logic to create ON DUPLICATE items, which have an
 *** identical syntax.
 ***/
int
mq_internal_ParseSelectItem(pQueryStructure item_qs, pLxSession lxs)
    {
    int t;
    int parenlevel;
    int n_tok;
    char* ptr;
    int col_alias_state = 0;
    int col_assign_state = 0;

	/** Copy the entire item literally to the RawData for later compilation **/
	item_qs->Presentation[0] = 0;
	item_qs->Name[0] = 0;
	parenlevel = 0;
	n_tok = 0;
	while(1)
	    {
	    t = mlxNextToken(lxs);
	    if (t == MLX_TOK_ERROR || t == MLX_TOK_EOF)
		break;
	    n_tok++;
	    if ((t == MLX_TOK_RESERVEDWD || t == MLX_TOK_COMMA || t == MLX_TOK_SEMICOLON) && parenlevel <= 0)
		break;
	    if (t == MLX_TOK_OPENPAREN) 
		parenlevel++;
	    if (t == MLX_TOK_CLOSEPAREN)
		{
		parenlevel--;
		if (parenlevel < 0)
		    break;
		}

	    /** Copy it to the raw data **/
	    ptr = mlxStringVal(lxs,NULL);
	    if (!ptr) break;
	    if (t == MLX_TOK_STRING)
		xsConcatQPrintf(&item_qs->RawData, "%STR&DQUOT", ptr);
	    else
		xsConcatenate(&item_qs->RawData,ptr,-1);
	    xsConcatenate(&item_qs->RawData," ",1);

	    /** Handle column aliases (SELECT a = :obj:attr) **/
	    if (col_alias_state == 1 && n_tok == 2)
		{
		if (t == MLX_TOK_EQUALS)
		    {
		    col_alias_state++;
		    xsCopy(&item_qs->RawData,"",-1);
		    }
		else
		    col_alias_state = -1;
		}
	    else if (col_alias_state == 0 && n_tok == 1)
		{
		if (t == MLX_TOK_STRING || t == MLX_TOK_KEYWORD)
		    {
		    col_alias_state++;
		    strtcpy(item_qs->Presentation, ptr, sizeof(item_qs->Presentation));
		    }
		else
		    col_alias_state = -1;
		}

	    /** Handle column assignments (SELECT :obj:attr = :obj2:attr2) **/
	    if (col_assign_state == 0 && n_tok == 1)
		{
		if (t == MLX_TOK_COLON)
		    col_assign_state++;
		else
		    col_assign_state = -1;
		}
	    else if (col_assign_state == 1 && n_tok == 2)
		{
		if (t == MLX_TOK_STRING || t == MLX_TOK_KEYWORD)
		    {
		    col_assign_state++;
		    strtcpy(item_qs->Name, ptr, sizeof(item_qs->Name));
		    }
		else
		    col_assign_state = -1;
		}
	    else if (col_assign_state == 2 && n_tok == 3)
		{
		if (t == MLX_TOK_COLON)
		    col_assign_state++;
		else
		    col_assign_state = -1;
		}
	    else if (col_assign_state == 3 && n_tok == 4)
		{
		if (t == MLX_TOK_STRING || t == MLX_TOK_KEYWORD)
		    {
		    col_assign_state++;
		    strtcpy(item_qs->Presentation, ptr, sizeof(item_qs->Presentation));
		    }
		else
		    col_assign_state = -1;
		}
	    else if (col_assign_state == 4 && n_tok == 5)
		{
		if (t == MLX_TOK_EQUALS)
		    {
		    col_assign_state++;
		    xsCopy(&item_qs->RawData,"",-1);
		    item_qs->Flags |= MQ_SF_ASSIGNMENT;
		    }
		else
		    col_assign_state = -1;
		}
	    }

	/** Clean up presentation/name stuff if unneeded **/
	if (col_assign_state != 5)
	    item_qs->Name[0] = '\0';
	if (col_assign_state != 5 && col_alias_state != 2)
	    item_qs->Presentation[0] = '\0';

    return t;
    }


/*** mq_internal_ParseUpdateItem - parse one assignment in an UPDATE ... SET
 *** clause.  This is used both by traditional UPDATE ... SET statements as
 *** well as by ON DUPLICATE ... UPDATE SET ... statements.
 ***/
int
mq_internal_ParseUpdateItem(pQueryStructure item_qs, pLxSession lxs)
    {
    int t, prev_t;
    int parenlevel;
    int in_assign;
    char* ptr;

	/** Copy the entire item literally to the RawData for later compilation **/
	item_qs->Presentation[0] = 0;
	item_qs->Name[0] = 0;
	parenlevel = 0;
	in_assign = 1;
	while(1)
	    {
	    t = mlxNextToken(lxs);
	    if (t == MLX_TOK_ERROR || t == MLX_TOK_EOF)
		break;
	    if ((t == MLX_TOK_RESERVEDWD || t == MLX_TOK_COMMA || t == MLX_TOK_SEMICOLON) && parenlevel <= 0)
		break;
	    if (t == MLX_TOK_OPENPAREN) 
		parenlevel++;
	    if (t == MLX_TOK_CLOSEPAREN)
		parenlevel--;
	    if (t == MLX_TOK_EQUALS && parenlevel == 0 && in_assign)
		{
		in_assign = 0;
		continue;
		}
	    ptr = mlxStringVal(lxs,NULL);
	    if (!ptr) break;
	    if (t == MLX_TOK_STRING)
		{
		if (in_assign)
		    xsConcatQPrintf(&item_qs->AssignRawData, "%STR&DQUOT", ptr);
		else
		    xsConcatQPrintf(&item_qs->RawData, "%STR&DQUOT", ptr);
		}
	    else
		{
		if (in_assign)
		    xsConcatenate(&item_qs->AssignRawData,ptr,-1);
		else
		    xsConcatenate(&item_qs->RawData,ptr,-1);
		}
	    xsConcatenate(&item_qs->RawData," ",1);
	    }

	/** Check for IF MODIFIED modifier **/
	if (t == MLX_TOK_RESERVEDWD)
	    {
	    ptr = mlxStringVal(lxs, NULL);
	    if (!strcasecmp(ptr, "if"))
		{
		prev_t = t;
		t = mlxNextToken(lxs);
		if (t == MLX_TOK_RESERVEDWD)
		    {
		    ptr = mlxStringVal(lxs, NULL);
		    if (!strcasecmp(ptr, "modified"))
			{
			item_qs->Flags |= MQ_SF_IFMODIFIED;
			t = mlxNextToken(lxs);
			}
		    else
			{
			mlxHoldToken(lxs);
			t = prev_t;
			}
		    }
		else
		    {
		    mlxHoldToken(lxs);
		    t = prev_t;
		    }
		}
	    }

	if (!item_qs->RawData.String[0] || !item_qs->AssignRawData.String[0])
	    {
	    mssError(1, "MQ", "UPDATE assignment must have form '{assign-expr} = {value-expr}'");
	    mlxNotePosition(lxs);
	    return -1;
	    }

    return t;
    }


/*** mq_internal_CopyLiteralEx() - copy lexer data to a string raw, for later
 *** analysis or compilation.  Returns the token type of the last token
 *** encountered (i.e., the token that terminated the copy operation).  With
 *** stop_at_paren set, an unmatched close paren also terminates the copy.
 ***/
int
mq_internal_CopyLiteralEx(pLxSession lxs, pXString xs, int stop_at_paren)
    {
    int t, parenlevel;
    char* ptr;

	parenlevel = 0;
	while(1)
	    {
	    t = mlxNextToken(lxs);
	    if (t == MLX_TOK_ERROR || t == MLX_TOK_EOF)
		break;
	    if ((t == MLX_TOK_RESERVEDWD || t == MLX_TOK_SEMICOLON || t == MLX_TOK_COMMA) && parenlevel <= 0)
		break;
	    if (stop_at_paren && t == MLX_TOK_CLOSEPAREN && parenlevel <= 0)
		break;
	    if (t == MLX_TOK_OPENPAREN) parenlevel++;
	    if (t == MLX_TOK_CLOSEPAREN) parenlevel--;
	    ptr = mlxStringVal(lxs,NULL);
	    if (!ptr) break;
	    if (t == MLX_TOK_STRING)
		{
		xsConcatQPrintf(xs, "%STR&DQUOT", ptr);
		}
	    else
		{
		xsConcatenate(xs, ptr, -1);
		}
	    xsConcatenate(xs, " ", 1);
	    }

	/** Mismatched parentheses **/
	if (parenlevel != 0)
	    {
	    return -t;
	    }

    return t;
    }


/*** mq_internal_CopyLiteral() - copy lexer data to a string raw; see
 *** mq_internal_CopyLiteralEx().
 ***/
int
mq_internal_CopyLiteral(pLxSession lxs, pXString xs)
    {
    return mq_internal_CopyLiteralEx(lxs, xs, 0);
    }


/*** mq_internal_ParseExpressionSource() - handle an expression in a FROM or
 *** INSERT clause.  Must be called with a lexer token of open parenthesis.
 ***/
int
mq_internal_ParseExpressionSource(pLxSession lxs, pQueryStructure new_qs)
    {
    int parenlevel = 0;
    int t = MLX_TOK_OPENPAREN;
    char* ptr;

	do /* while (parenlevel > 0) */
	    {
	    if (t == MLX_TOK_OPENPAREN) parenlevel++;
	    if (t == MLX_TOK_CLOSEPAREN) parenlevel--;
	    if (t == MLX_TOK_ERROR || t == MLX_TOK_EOF)
		break;
	    if ((t == MLX_TOK_RESERVEDWD || t == MLX_TOK_SEMICOLON) && parenlevel <= 0)
		break;
	    ptr = mlxStringVal(lxs, NULL);
	    if (!ptr) break;
	    if (t == MLX_TOK_STRING)
		xsConcatQPrintf(&new_qs->RawData, "%STR&DQUOT", ptr);
	    else
		xsConcatenate(&new_qs->RawData, ptr, -1);
	    xsConcatenate(&new_qs->RawData," ",1);
	    t = mlxNextToken(lxs);
	    }
	    while (parenlevel > 0);

    return t;
    }


/*** mq_internal_ParseOpenParams() - parse a list of name = value parameters
 *** for an object path, as used by EXEC and by a parenthesized list after a
 *** path in FROM or INSERT.  Each parameter is added to list.  An ordinary
 *** value is kept as expression text, compiled later with the source (see
 *** mq_internal_CompileOpenParams()).  A value of "collection <name>" or
 *** "path <path>" is published now as a data scope token owned by the
 *** statement, so that the opened object can resolve it.  A readable form
 *** without tokens is appended to display.  With parenthesized set, the open
 *** paren must already be consumed and the close paren ends the list.  If
 *** first_name is set, the first parameter's name and equals sign were
 *** already consumed.  Returns the number of tokens published, or -1 on error.
 ***/
int
mq_internal_ParseOpenParams(pLxSession lxs, pQueryStatement stmt, int parenthesized, char* first_name, pXString display, pXArray list)
    {
    int t;
    int cnt = 0;
    int n_tokens = 0;
    int is_coll;
    char* ptr;
    char name[64];
    char token[33];
    char pathbuf[OBJSYS_MAX_PATH + 1];
    int sep;
    int len;
    pXString value = NULL;
    pObjDataItem item;
    ObjDataItem path_item;
    pQueryOpenParam param = NULL;

	while(1)
	    {
	    /** Parameter name and equals sign **/
	    if (cnt == 0 && first_name)
		{
		strtcpy(name, first_name, sizeof(name));
		}
	    else
		{
		t = mlxNextToken(lxs);
		if (parenthesized && cnt == 0 && t == MLX_TOK_CLOSEPAREN)
		    break;
		if (t != MLX_TOK_STRING && t != MLX_TOK_RESERVEDWD && t != MLX_TOK_KEYWORD)
		    {
		    if (parenthesized)
			{
			mssError(1, "MQ", "Expected parameter name in parameter list");
			goto error;
			}
		    mlxHoldToken(lxs);
		    break;
		    }
		ptr = mlxStringVal(lxs, NULL);
		if (!ptr || strlen(ptr) >= sizeof(name))
		    {
		    mssError(1, "MQ", "Invalid parameter name in parameter list");
		    goto error;
		    }
		strtcpy(name, ptr, sizeof(name));
		if (mlxNextToken(lxs) != MLX_TOK_EQUALS)
		    {
		    mssError(1, "MQ", "Expected equals after parameter '%s'", name);
		    goto error;
		    }
		}
	    if (cnt > 0 && xsConcatenate(display, ", ", 2) < 0)
		goto nomem;
	    cnt++;
	    if (xsConcatQPrintf(display, "%STR=", name) < 0)
		goto nomem;
	    param = (pQueryOpenParam)nmMalloc(sizeof(QueryOpenParam));
	    if (!param)
		goto nomem;
	    memset(param, 0, sizeof(QueryOpenParam));
	    strtcpy(param->Name, name, sizeof(param->Name));

	    /** Parameter value **/
	    t = mlxNextToken(lxs);
	    ptr = (t == MLX_TOK_KEYWORD)?mlxStringVal(lxs, NULL):NULL;
	    if (ptr && (!strcasecmp(ptr, "collection") || !strcasecmp(ptr, "path")))
		{
		is_coll = !strcasecmp(ptr, "collection");
		t = mlxNextToken(lxs);
		if (is_coll && t != MLX_TOK_KEYWORD && t != MLX_TOK_STRING)
		    {
		    mssError(1, "MQ", "Expected collection name after COLLECTION in parameter '%s'", name);
		    goto error;
		    }
		if (!is_coll && t != MLX_TOK_FILENAME && t != MLX_TOK_STRING)
		    {
		    mssError(1, "MQ", "Expected path after PATH in parameter '%s'", name);
		    goto error;
		    }
		ptr = mlxStringVal(lxs, NULL);
		if (!ptr)
		    goto error;

		/** An unquoted path runs to whitespace, so it can end with the separator **/
		sep = 0;
		if (!is_coll && t == MLX_TOK_FILENAME)
		    {
		    if (strlen(ptr) >= sizeof(pathbuf))
			{
			mssError(1, "MQ", "Path for parameter '%s' is too long", name);
			goto error;
			}
		    strtcpy(pathbuf, ptr, sizeof(pathbuf));
		    len = strlen(pathbuf);
		    if (len > 1 && pathbuf[len-1] == ',')
			sep = MLX_TOK_COMMA;
		    else if (len > 1 && pathbuf[len-1] == ')' && parenthesized)
			sep = MLX_TOK_CLOSEPAREN;
		    if (sep)
			pathbuf[len-1] = '\0';
		    ptr = pathbuf;
		    }

		if (is_coll)
		    {
		    item = mq_internal_FindCollection(stmt->Query, ptr);
		    if (!item)
			{
			mssError(1, "MQ", "Collection '%s' for parameter '%s' does not exist", ptr, name);
			goto error;
			}
		    }
		else
		    {
		    memset(&path_item, 0, sizeof(path_item));
		    strtcpy(path_item.Name, name, sizeof(path_item.Name));
		    path_item.Type = OBJ_DI_T_COLLECTION;
		    path_item.Flags = OBJ_DI_F_PATH;
		    path_item.TempObj = XHN_INVALID_HANDLE;
		    path_item.Path = ptr;
		    item = &path_item;
		    }
		if (objScopePublish(stmt->Query->Scope, item, (void*)stmt, token, sizeof(token)) < 0)
		    {
		    mssError(1, "MQ", "Could not pass collection for parameter '%s'", name);
		    goto error;
		    }
		n_tokens++;
		param->Token = nmSysStrdup(token);
		if (!param->Token)
		    goto nomem;
		if (xsConcatQPrintf(display, "%STR %STR", is_coll?"collection":"path", ptr) < 0)
		    goto nomem;
		t = sep?sep:mlxNextToken(lxs);
		}
	    else
		{
		/** Ordinary value: kept as text, compiled with the source **/
		mlxHoldToken(lxs);
		value = xsNew();
		if (!value)
		    goto nomem;
		t = mq_internal_CopyLiteralEx(lxs, value, parenthesized);
		if (t < 0)
		    {
		    mssError(1, "MQ", "Error in value for parameter '%s'", name);
		    goto error;
		    }
		param->RawText = nmSysStrdup(value->String);
		if (!param->RawText)
		    goto nomem;
		len = strlen(value->String);
		while (len > 0 && value->String[len-1] == ' ')
		    len--;
		if (xsConcatenate(display, value->String, len) < 0)
		    goto nomem;
		xsFree(value);
		value = NULL;
		}

	    if (xaAddItem(list, (void*)param) < 0)
		goto nomem;
	    param = NULL;

	    /** Separator or end of list **/
	    if (t == MLX_TOK_COMMA)
		continue;
	    if (parenthesized)
		{
		if (t == MLX_TOK_CLOSEPAREN)
		    break;
		mssError(1, "MQ", "Expected comma or close parenthesis in parameter list");
		goto error;
		}
	    mlxHoldToken(lxs);
	    break;
	    }

	return n_tokens;

    nomem:
	mssError(1, "MQ", "Out of memory parsing parameter list");

    error:
	mlxNoteError(lxs);
	if (value)
	    xsFree(value);
	if (param)
	    {
	    if (param->Token) nmSysFree(param->Token);
	    if (param->RawText) nmSysFree(param->RawText);
	    nmFree(param, sizeof(QueryOpenParam));
	    }
	return -1;
    }


/*** mq_internal_AppendOpenParams() - append URL parameters to a source path,
 *** using '?' or '&' as needed.  Returns -1 if the result does not fit.
 ***/
int
mq_internal_AppendOpenParams(char* source, int source_size, char* params)
    {
    int len = strlen(source);
    int rval;

	if (!params || !*params)
	    return 0;
	rval = snprintf(source + len, source_size - len, "%s%s", strchr(source, '?')?"&":"?", params);
	if (rval < 0 || rval >= source_size - len)
	    {
	    source[len] = '\0';
	    mssError(1, "MQ", "Source path with parameters exceeds internal limits");
	    return -1;
	    }

    return 0;
    }


/*** mq_internal_CompileOpenParams() - compile the parameter values of an
 *** EXPRESSION source, against the same object list as its path expression,
 *** and record the objects they reference.
 ***/
int
mq_internal_CompileOpenParams(pQueryStatement stmt, pQueryStructure qs)
    {
    int i;
    pQueryOpenParam param;

	if (!qs->OpenParamList)
	    return 0;
	for(i=0; i<qs->OpenParamList->nItems; i++)
	    {
	    param = (pQueryOpenParam)qs->OpenParamList->Items[i];
	    if (!param->RawText)
		continue;
	    param->Expr = expCompileExpression(param->RawText, stmt->Query->ObjList, MLX_F_ICASER | MLX_F_FILENAMES, 0);
	    if (!param->Expr)
		{
		mssError(0, "MQ", "Error in value for parameter '%s' <%s>", param->Name, param->RawText);
		return -1;
		}
	    qs->ParamCoverageMask |= param->Expr->ObjCoverageMask;
	    }

    return 0;
    }


/*** mq_internal_EvalOpenParams() - evaluate the parameter list of an
 *** EXPRESSION source into URL form ("a=1&b=2"), appended to params.  The
 *** caller evaluates it where it evaluates the path expression, so the values
 *** see the same objects, including :cx__page for a paged source.
 ***/
int
mq_internal_EvalOpenParams(pQueryStatement stmt, pQueryStructure qs, pXString params)
    {
    int i;
    pQueryOpenParam param;
    pTObjData ptod = NULL;
    char* value;

	if (!qs->OpenParamList)
	    return 0;
	for(i=0; i<qs->OpenParamList->nItems; i++)
	    {
	    param = (pQueryOpenParam)qs->OpenParamList->Items[i];
	    if (param->Token)
		{
		value = param->Token;
		}
	    else
		{
		if (expEvalTree(param->Expr, stmt->Query->ObjList) < 0)
		    {
		    mssError(0, "MQ", "Error evaluating value for parameter '%s'", param->Name);
		    goto error;
		    }
		ptod = expExpressionToPtod(param->Expr);
		if (!ptod)
		    goto error;
		value = ptodToStringTmp(ptod);
		}
	    if (xsConcatQPrintf(params, "%STR%STR&URL=%STR&URL", (i > 0)?"&":"", param->Name, value) < 0)
		goto error;
	    if (ptod)
		{
		ptodFree(ptod);
		ptod = NULL;
		}
	    }

	return 0;

    error:
	if (ptod)
	    ptodFree(ptod);
	return -1;
    }


/*** mq_internal_SetupOpenParams() - compile a source's parameter values once
 *** the source is in the object list.  If they reference a FROM source
 *** (including this one, e.g. :cx__page), contain a subquery, or belong to an
 *** EXPRESSION source, mark them MQ_SF_DEFERPARAMS so they are evaluated each
 *** time the source is opened.  Otherwise evaluate them now and append them
 *** to the path.  self_id is the source's object id, which unqualified
 *** references resolve to, or -1 (INSERT destination; only EXPRESSION defers).
 ***/
int
mq_internal_SetupOpenParams(pQueryStatement stmt, pQueryStructure qs, int self_id)
    {
    pXString params = NULL;
    int saved_current_id;
    int rval;
    unsigned int source_mask;

	if (!qs->OpenParamList)
	    return 0;

	/** Compile with this source as the current object **/
	saved_current_id = stmt->Query->ObjList->CurrentID;
	if (self_id >= 0)
	    expSetCurrentID(stmt->Query->ObjList, self_id);
	rval = mq_internal_CompileOpenParams(stmt, qs);
	stmt->Query->ObjList->CurrentID = saved_current_id;
	if (rval < 0)
	    goto error;

	/** Evaluate with the source, or now? **/
	source_mask = qs->ParamCoverageMask & EXPR_MASK_ALLOBJECTS & ~stmt->Query->ProvidedObjMask;
	if ((qs->Flags & MQ_SF_EXPRESSION) || (self_id >= 0 && (source_mask || (qs->ParamCoverageMask & EXPR_MASK_INDETERMINATE))))
	    {
	    qs->Flags |= MQ_SF_DEFERPARAMS;
	    return 0;
	    }
	params = xsNew();
	if (!params)
	    goto error;
	if (mq_internal_EvalOpenParams(stmt, qs, params) < 0)
	    goto error;
	qs->ParamOffset = strlen(qs->Source);
	if (mq_internal_AppendOpenParams(qs->Source, sizeof(qs->Source), xsString(params)) < 0)
	    goto error;
	xsFree(params);

	return 0;

    error:
	if (params)
	    xsFree(params);
	return -1;
    }


/*** mq_internal_ParseSourceParams() - parse a parameter list for a source
 *** (see mq_internal_ParseOpenParams()) and attach it to the source's QS.
 *** The values are compiled and either evaluated or deferred later, once the
 *** source is in the object list (see mq_internal_SetupOpenParams()).
 *** Returns 0 on success or -1 on error.
 ***/
int
mq_internal_ParseSourceParams(pLxSession lxs, pQueryStatement stmt, pQueryStructure qs, int parenthesized, char* first_name)
    {
    pXString display = NULL;
    int n_tokens;

	display = xsNew();
	if (!display)
	    goto error;

	/** Attached now so that mq_internal_FreeQS() releases it on error **/
	qs->OpenParamList = xaNew(4);
	if (!qs->OpenParamList)
	    goto error;
	n_tokens = mq_internal_ParseOpenParams(lxs, stmt, parenthesized, first_name, display, qs->OpenParamList);
	if (n_tokens < 0)
	    goto error;

	/** Nothing in the list? **/
	if (qs->OpenParamList->nItems == 0)
	    {
	    mq_internal_FreeOpenParams(qs->OpenParamList);
	    qs->OpenParamList = NULL;
	    }
	else
	    {
	    if (n_tokens > 0)
		qs->Flags |= MQ_SF_SCOPEDOPEN;
	    if (!(qs->Flags & MQ_SF_EXPRESSION))
		qs->ParamOffset = strlen(qs->Source);
	    qs->ParamDisplay = nmSysStrdup(display->String);
	    if (!qs->ParamDisplay)
		goto error;
	    }

	xsFree(display);
	return 0;

    error:
	if (display)
	    xsFree(display);
	return -1;
    }


/*** mq_internal_SyntaxParse - parse the syntax of the SQL used for this
 *** query.
 ***/
int
mq_internal_SyntaxParse(pLxSession lxs, pQueryStatement stmt, int allow_empty, pQueryStructure * qs_return)
    {
    pQueryStructure qs, new_qs, select_cls=NULL, from_cls=NULL, where_cls=NULL, orderby_cls=NULL, groupby_cls=NULL, crosstab_cls=NULL, having_cls=NULL;
    pQueryStructure insert_cls=NULL, update_cls=NULL, delete_cls=NULL;
    /* pQueryStructure delete_cls=NULL, update_cls=NULL;*/
    pQueryStructure limit_cls = NULL;
    pQueryStructure ondup_cls = NULL;
    pQueryStructure declare_cls = NULL;
    ParserState state = LookForClause;
    ParserState next_state = ParseError;
    int t,subtr,identity,inclsubtr,wildcard,fromobject,prunesubtr,expfrom,collfrom,nonempty,paged,onerow;
    int rval;
    int is_object;
    char* ptr;
    char* str;
    char cmd[10];
    pXString xs, param;
    pTObjData ptod;
    char sourcetype[64];
    static char* reserved_wds[] = {"where","select","from","order","by","default","set","rowcount","group",
    				   "crosstab","as","having","into","update","delete","insert",
				   "values","with","limit","for","on","duplicate", "declare",
				   "showplan", "multistatement", "if", "modified", "exec", 
				   "log", "print", NULL};

	*qs_return = NULL;

    	/** Setup reserved words list for lexical analyzer **/
	mlxSetReservedWords(lxs, reserved_wds);

    	/** Allocate a structure to work with **/
	qs = mq_internal_AllocQS(MQ_T_QUERY);

    	/** Enter finite state machine parser. **/
	while(state != ParseDone && state != ParseError)
	    {
	    switch(state)
	        {
		case ParseDone:
		case ParseError:
		    /** added these to shut up the -Wall gcc switch **/
		    /** never reached - see while() statement above **/
		    break;

	        case LookForClause:
		    if ((t=mlxNextToken(lxs)) != MLX_TOK_RESERVEDWD)
		        {
			if ((t == MLX_TOK_EOF || t == MLX_TOK_SEMICOLON) && (select_cls || update_cls || delete_cls || declare_cls))
			    {
			    /** End of statement **/
			    mlxHoldToken(lxs);
			    next_state = ParseDone;
			    break;
			    }
			if (t == MLX_TOK_EOF && !select_cls && !update_cls && !delete_cls && !declare_cls && allow_empty)
			    {
			    /** Empty statement **/
			    mq_internal_FreeQS(qs);
			    qs = NULL;
			    mlxHoldToken(lxs);
			    next_state = ParseDone;
			    break;
			    }
			next_state = ParseError;
			mssError(1,"MQ","Query must begin with SELECT");
			mlxNoteError(lxs);
			}
		    else
		        {
			ptr = mlxStringVal(lxs,NULL);
			if (!strcmp("select",ptr))
			    {
			    if (update_cls || delete_cls)
				{
				mssError(1, "MQ", "Query cannot contain both a SELECT and an UPDATE or DELETE clause");
				mlxNoteError(lxs);
				next_state = ParseError;
				break;
				}
			    if (select_cls)
				{
				mssError(1, "MQ", "Query must contain only one SELECT clause");
				mlxNoteError(lxs);
				next_state = ParseError;
				break;
				}
			    select_cls = mq_internal_AllocQS(MQ_T_SELECTCLAUSE);
			    xaAddItem(&qs->Children, (void*)select_cls);
			    select_cls->Parent = qs;
		            next_state = SelectItem;
			    }
			else if (!strcmp("from",ptr))
			    {
			    from_cls = mq_internal_AllocQS(MQ_T_FROMCLAUSE);
			    xaAddItem(&qs->Children, (void*)from_cls);
			    from_cls->Parent = qs;
		            next_state = FromItem;
			    }
			else if (!strcmp("where",ptr))
			    {
			    where_cls = mq_internal_AllocQS(MQ_T_WHERECLAUSE);
			    xaAddItem(&qs->Children, (void*)where_cls);
			    where_cls->Parent = qs;
		            next_state = WhereItem;
			    }
			else if (!strcmp("order",ptr))
			    {
			    if (mlxNextToken(lxs) != MLX_TOK_RESERVEDWD || strcmp(mlxStringVal(lxs,NULL),"by"))
			        {
				next_state = ParseError;
			        mssError(1,"MQ","Expected BY after ORDER");
				mlxNoteError(lxs);
				}
			    else
			        {
				orderby_cls = mq_internal_AllocQS(MQ_T_ORDERBYCLAUSE);
				xaAddItem(&qs->Children, (void*)orderby_cls);
				orderby_cls->Parent = qs;
				
				/*** Optional DEFAULT keyword: Marks this ORDER BY
				 *** to be replaced by later ORDER BYs, instead of
				 *** appended to. (see mq_internal_PostProcess()).
				 ***/
				if ((t = mlxNextToken(lxs)) == MLX_TOK_RESERVEDWD &&
				    (ptr = mlxStringVal(lxs, NULL)) != NULL && 
				    strcmp(ptr, "default") == 0)
				    orderby_cls->Flags |= MQ_SF_DEFAULTORDER;
				else
				    mlxHoldToken(lxs);
				
			        next_state = OrderByItem;
				}
			    }
			else if (!strcmp("group",ptr))
			    {
			    if (mlxNextToken(lxs) != MLX_TOK_RESERVEDWD || strcmp(mlxStringVal(lxs,NULL),"by"))
			        {
				next_state = ParseError;
			        mssError(1,"MQ","Expected BY after GROUP");
				mlxNoteError(lxs);
				}
			    else
			        {
				groupby_cls = mq_internal_AllocQS(MQ_T_GROUPBYCLAUSE);
				xaAddItem(&qs->Children, (void*)groupby_cls);
				groupby_cls->Parent = qs;
			        next_state = GroupByItem;
				}
			    }
			else if (!strcmp("with",ptr))
			    {
			    if (mlxNextToken(lxs) != MLX_TOK_KEYWORD)
			        {
			        mssError(1,"MQ","Expected keyword after WITH");
				mlxNoteError(lxs);
				next_state = ParseError;
				}
			    else
			        {
				new_qs = mq_internal_AllocQS(MQ_T_WITHCLAUSE);
				xaAddItem(&qs->Children, (void*)new_qs);
				new_qs->Parent = qs;
				mlxCopyToken(lxs,new_qs->Name,31);
				next_state = LookForClause;
				}
			    }
			else if (!strcmp("limit",ptr))
			    {
			    if (limit_cls)
				{
			        mssError(1,"MQ","Duplicate LIMIT clause found");
				mlxNoteError(lxs);
				next_state = ParseError;
				}
			    else if (mlxNextToken(lxs) != MLX_TOK_INTEGER)
				{
			        mssError(1,"MQ","Expected number after LIMIT");
				mlxNoteError(lxs);
				next_state = ParseError;
				}
			    else
				{
				limit_cls = mq_internal_AllocQS(MQ_T_LIMITCLAUSE);
				xaAddItem(&qs->Children, (void*)limit_cls);
				limit_cls->Parent = qs;
				limit_cls->IntVals[0] = mlxIntVal(lxs);
				if (mlxNextToken(lxs) == MLX_TOK_COMMA)
				    {
				    if (mlxNextToken(lxs) != MLX_TOK_INTEGER)
					{
					mssError(1,"MQ","Expected numeric START,CNT after LIMIT");
					mlxNoteError(lxs);
					next_state = ParseError;
					}
				    limit_cls->IntVals[1] = mlxIntVal(lxs);
				    next_state = LookForClause;
				    }
				else
				    {
				    mlxHoldToken(lxs);
				    limit_cls->IntVals[1] = limit_cls->IntVals[0];
				    limit_cls->IntVals[0] = 0;
				    }
				}
			    }
			else if (!strcmp("crosstab",ptr))
			    {
			    /** Allocate the main node for the crosstab clause **/
			    crosstab_cls = mq_internal_AllocQS(MQ_T_CROSSTABCLAUSE);
			    xaAddItem(&qs->Children, (void*)crosstab_cls);
			    crosstab_cls->Parent = qs;

			    /** Determine column to be crosstab'd **/
			    if (mlxNextToken(lxs) != MLX_TOK_KEYWORD)
			        {
				next_state = ParseError;
				mssError(1,"MQ","Expected column name after CROSSTAB");
				mlxNoteError(lxs);
				break;
				}
			    mlxCopyToken(lxs, crosstab_cls->Name, 32);
			    if (mlxNextToken(lxs) != MLX_TOK_RESERVEDWD || strcmp(mlxStringVal(lxs,NULL),"by"))
			        {
				next_state = ParseError;
			        mssError(1,"MQ","Expected BY after CROSSTAB <%s>", crosstab_cls->Name);
				mlxNoteError(lxs);
				break;
				}

			    /** Determine crosstab criteria **/
			    while(1)
			        {
				t = mlxNextToken(lxs);
				if (t == MLX_TOK_ERROR || t == MLX_TOK_RESERVEDWD || t == MLX_TOK_EOF || t == MLX_TOK_SEMICOLON) break;
				if (crosstab_cls->RawData.String[0]) xsConcatenate(&crosstab_cls->RawData," ",1);
				if (t == MLX_TOK_STRING) xsConcatenate(&crosstab_cls->RawData,"\"",1);
				ptr = mlxStringVal(lxs,NULL);
				if (!ptr) break;
				xsConcatenate(&crosstab_cls->RawData,ptr,-1);
				if (t == MLX_TOK_STRING) xsConcatenate(&crosstab_cls->RawData,"\"",1);
				}
			    if (t == MLX_TOK_ERROR)
			        {
				mssError(1,"MQ","Expected End-of-SQL, reserved word, or AS after CROSSTAB ... BY ... ");
				mlxNoteError(lxs);
				next_state = ParseError;
				break;
				}
			    if (t == MLX_TOK_EOF || t == MLX_TOK_SEMICOLON)
			        {
				mlxHoldToken(lxs);
				next_state = ParseDone;
				break;
				}

			    /** See if we have an AS clause for the crosstab **/
			    if (strcmp(mlxStringVal(lxs,NULL),"as"))
			        {
				mlxHoldToken(lxs);
				break;
				}
			    mlxSetOptions(lxs,MLX_F_IFSONLY);
			    t = mlxNextToken(lxs);
			    if (t != MLX_TOK_STRING)
			        {
				next_state = ParseError;
				mssError(1,"MQ","Expected column header name after CROSSTAB ... AS");
				mlxNoteError(lxs);
				break;
				}
			    mlxCopyToken(lxs,crosstab_cls->Presentation,32);
			    mlxUnsetOptions(lxs,MLX_F_IFSONLY);
			    t = mlxNextToken(lxs);
			    if (t == MLX_TOK_RESERVEDWD || t == MLX_TOK_SEMICOLON) mlxHoldToken(lxs);
			    else if (t == MLX_TOK_EOF) next_state = ParseDone;
			    else if (t == MLX_TOK_ERROR) 
			        {
				mssError(1,"MQ","Expected End-of-SQL or reserved word after CROSSTAB ... BY ... AS");
				mlxNoteError(lxs);
				next_state = ParseError;
				}
			    }
			else if (!strcmp("declare",ptr))
			    {
			    if (declare_cls)
				{
				mssError(1,"MQ","Only one DECLARE clause allowed per statement");
				mlxNoteError(lxs);
				next_state = ParseError;
				}
			    if (select_cls || insert_cls || delete_cls || update_cls)
				{
				mssError(1,"MQ","DECLARE cannot be used with any other clause");
				mlxNoteError(lxs);
				next_state = ParseError;
				}
			    t = mlxNextToken(lxs);
			    if (t != MLX_TOK_KEYWORD || (ptr = mlxStringVal(lxs,NULL)) == NULL || (strcasecmp(ptr, "object") != 0 && strcasecmp(ptr, "collection") != 0))
				{
				mssError(1,"MQ","Expected keyword OBJECT or COLLECTION after DECLARE");
				mlxNoteError(lxs);
				next_state = ParseError;
				}
			    if (!strcasecmp(ptr, "object"))
				is_object = 1;
			    else
				is_object = 0;
			    t = mlxNextToken(lxs);
			    if (t != MLX_TOK_KEYWORD && t != MLX_TOK_RESERVEDWD && t != MLX_TOK_STRING)
				{
				mssError(1,"MQ","Expected object name after DECLARE OBJECT/COLLECTION");
				mlxNoteError(lxs);
				next_state = ParseError;
				}
			    declare_cls = mq_internal_AllocQS(MQ_T_DECLARECLAUSE);
			    xaAddItem(&qs->Children, (void*)declare_cls);
			    declare_cls->Parent = qs;
			    mlxCopyToken(lxs, declare_cls->Name, sizeof(declare_cls->Name));
			    if (!is_object)
				declare_cls->Flags |= MQ_SF_COLLECTION;
			    if (!strcmp(declare_cls->Name, "") || !strcasecmp(declare_cls->Name, "this") || strlen(declare_cls->Name) >= 31)
				{
				mssError(1,"MQ","Invalid object name after DECLARE OBJECT/COLLECTION");
				mlxNoteError(lxs);
				next_state = ParseError;
				}
			    else
				{
				/** Look for scope indication **/
				t = mlxNextToken(lxs);
				if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs, NULL)) != NULL && !strcasecmp(ptr, "scope"))
				    {
				    /** Valid scopes are QUERY and APPLICATION **/
				    t = mlxNextToken(lxs);
				    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs, NULL)) != NULL && (!strcasecmp(ptr, "application") || !strcasecmp(ptr, "query")))
					{
					if (!strcasecmp(ptr, "application"))
					    declare_cls->Flags |= MQ_SF_APPSCOPE;
					}
				    else
					{
					mssError(1,"MQ","Invalid scope type for DECLARE OBJECT/COLLECTION ... SCOPE ...");
					mlxNoteError(lxs);
					next_state = ParseError;
					}
				    }
				else
				    {
				    mlxHoldToken(lxs);
				    }
				next_state = LookForClause;
				}
			    }
			else if (!strcmp("set",ptr))
			    {
			    if (update_cls)
				{
				next_state = UpdateItem;
				break;
				}

			    if (mlxNextToken(lxs) != MLX_TOK_RESERVEDWD)
			        {
				next_state = ParseError;
				mssError(1,"MQ","SET requires one of rowcount, multistatement, or showplan");
				mlxNoteError(lxs);
				}
			    else
			        {
				ptr = mlxStringVal(lxs,NULL);
				if (!strcmp(ptr,"rowcount"))
				    {
				    if (mlxNextToken(lxs) != MLX_TOK_INTEGER)
				        {
					next_state = ParseError;
			                mssError(1,"MQ","SET ROWCOUNT requires INTEGER parameter");
					mlxNoteError(lxs);
					}
				    else
				        {
					new_qs = mq_internal_AllocQS(MQ_T_SETOPTION);
					new_qs->Parent = qs;
					xaAddItem(&qs->Children, (void*)new_qs);
					mlxCopyToken(lxs,new_qs->Source,255);
					strcpy(new_qs->Name,"rowcount");
					next_state = LookForClause;
					}
				    }
				else if (!strcmp(ptr,"ms") || !strcmp(ptr,"multistatement"))
				    {
				    if (mlxNextToken(lxs) != MLX_TOK_INTEGER)
				        {
					next_state = ParseError;
			                mssError(1,"MQ","SET MULTISTATEMENT expects 0 or 1 following");
					mlxNoteError(lxs);
					}
				    else
				        {
					if (mlxIntVal(lxs))
					    {
					    stmt->Query->Flags |= MQ_F_MULTISTATEMENT;
					    next_state = LookForClause;
					    }
					else
					    {
					    if (stmt->Query->Flags & MQ_F_ONESTATEMENT)
						{
						next_state = ParseError;
						mssError(1,"MQ","SET MULTISTATEMENT disabled in this context");
						mlxNoteError(lxs);
						}
					    else
						{
						stmt->Query->Flags &= ~MQ_F_MULTISTATEMENT;
						next_state = LookForClause;
						}
					    }
					}
				    }
				else if (!strcmp(ptr,"showplan"))
				    {
				    if (mlxNextToken(lxs) != MLX_TOK_INTEGER)
				        {
					next_state = ParseError;
			                mssError(1,"MQ","SET SHOWPLAN expects 0 or 1 following");
					mlxNoteError(lxs);
					}
				    else
				        {
					if (!mlxIntVal(lxs))
					    {
					    stmt->Query->Flags &= ~MQ_F_SHOWPLAN;
					    next_state = LookForClause;
					    }
					else
					    {
					    if (stmt->Query->Flags & MQ_F_ONESTATEMENT)
						{
						next_state = ParseError;
						mssError(1,"MQ","SET SHOWPLAN disabled in this context");
						mlxNoteError(lxs);
						}
					    else
						{
						stmt->Query->Flags |= MQ_F_SHOWPLAN;
						next_state = LookForClause;
						}
					    }
					}
				    }
				else
				    {
				    next_state = ParseError;
			            mssError(1,"MQ","Unknown SET parameter <%s>", ptr);
				    mlxNoteError(lxs);
				    }
				}
			    }
			else if (!strcmp("having",ptr))
			    {
			    having_cls = mq_internal_AllocQS(MQ_T_HAVINGCLAUSE);
			    xaAddItem(&qs->Children, (void*)having_cls);
			    having_cls->Parent = qs;
		            next_state = HavingItem;
			    }
			else if (!strcmp("delete",ptr))
			    {
			    if (stmt->Query->Flags & MQ_F_NOUPDATE)
				{
				next_state = ParseError;
				mssError(1,"MQ","DELETE statement disallowed because data changes are forbidden");
				mlxNoteError(lxs);
				break;
				}
			    if (select_cls || insert_cls || update_cls)
				{
				next_state = ParseError;
				mssError(1,"MQ","Cannot have DELETE after a SELECT, INSERT, or UPDATE clause");
				mlxNoteError(lxs);
				break;
				}

			    /** Create the main delete clause **/
			    delete_cls = mq_internal_AllocQS(MQ_T_DELETECLAUSE);
			    xaAddItem(&qs->Children, (void*)delete_cls);
			    delete_cls->Parent = qs;

			    /** Optional FROM keyword **/
			    t = mlxNextToken(lxs);
			    if (t != MLX_TOK_RESERVEDWD || ((ptr = mlxStringVal(lxs,NULL)) && strcasecmp("from", ptr)))
				{
				mlxHoldToken(lxs);
				}

			    /** Create a "from" clause too, the user didn't actually type it,
			     ** but this is sortof like DELETE FROM /data/source, and SUBTREE
			     ** is supported as are joins.
	 		     **/
			    from_cls = mq_internal_AllocQS(MQ_T_FROMCLAUSE);
			    xaAddItem(&qs->Children, (void*)from_cls);
			    from_cls->Parent = qs;
		            next_state = FromItem;
			    break;
			    }
			else if (!strcmp("insert",ptr))
			    {
			    if (stmt->Query->Flags & MQ_F_NOUPDATE)
				{
				next_state = ParseError;
				mssError(1,"MQ","INSERT statement disallowed because data changes are forbidden");
				mlxNoteError(lxs);
				break;
				}
			    if (select_cls || update_cls || delete_cls)
				{
				next_state = ParseError;
				mssError(1,"MQ","Cannot have INSERT after a SELECT, UPDATE, or DELETE clause");
				mlxNoteError(lxs);
				break;
				}

			    /** Create the main insert clause **/
			    insert_cls = mq_internal_AllocQS(MQ_T_INSERTCLAUSE);
			    xaAddItem(&qs->Children, (void*)insert_cls);
			    insert_cls->Parent = qs;

			    /** Check for optional "INTO" and then table name **/
			    collfrom = 0;
			    sourcetype[0] = '\0';
			    t = mlxNextToken(lxs);
		    	    if (t == MLX_TOK_RESERVEDWD && (ptr = mlxStringVal(lxs,NULL)) != NULL && !strcasecmp(ptr, "into"))
			        {
				t = mlxNextToken(lxs);
				}
			    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs,NULL)) && !strcasecmp("type", ptr))
				{
				t = mlxNextToken(lxs);
				if (t == MLX_TOK_STRING)
				    {
				    mlxCopyToken(lxs, sourcetype, sizeof(sourcetype));
				    t = mlxNextToken(lxs);
				    }
				else
				    {
				    next_state = ParseError;
				    mssError(1,"MQ","In INSERT clause: TYPE keyword must be followed by object type string");
				    mlxNoteError(lxs);
				    break;
				    }
				}
			    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs, NULL)) != NULL && !strcasecmp(ptr, "collection"))
				{
				insert_cls->Flags |= MQ_SF_COLLECTION;
				t = mlxNextToken(lxs);
				}
			    else if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs, NULL)) != NULL && !strcasecmp(ptr, "object"))
				{
				insert_cls->Flags |= MQ_SF_FROMOBJECT;
				t = mlxNextToken(lxs);
				}
			    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs,NULL)) && !strcasecmp("expression", ptr))
				{
				if (insert_cls->Flags & MQ_SF_COLLECTION)
				    {
				    next_state = ParseError;
				    mssError(1,"MQ","INSERT: cannot use both COLLECTION and EXPRESSION");
				    mlxNoteError(lxs);
				    break;
				    }
				insert_cls->Flags |= MQ_SF_EXPRESSION;
				t = mlxNextToken(lxs);
				}
			    if (insert_cls->Flags & MQ_SF_EXPRESSION)
				{
				t = mq_internal_ParseExpressionSource(lxs, insert_cls);
				}
			    else
				{
				if (t != MLX_TOK_FILENAME && t != MLX_TOK_STRING && (!(insert_cls->Flags & MQ_SF_COLLECTION) || t != MLX_TOK_KEYWORD))
				    {
				    next_state = ParseError;
				    mssError(1,"MQ","Expected pathname after INSERT [INTO]");
				    mlxNoteError(lxs);
				    break;
				    }
				mlxCopyToken(lxs, insert_cls->Source, 256);
				t = mlxNextToken(lxs);
				}
			    strtcpy(insert_cls->SourceType, sourcetype, sizeof(insert_cls->SourceType));

			    /** Optional parameter list for the destination: "( name = ..." **/
			    if (t == MLX_TOK_OPENPAREN && !(insert_cls->Flags & MQ_SF_COLLECTION))
				{
				t = mlxNextToken(lxs);
				ptr = NULL;
				if (t == MLX_TOK_STRING || t == MLX_TOK_RESERVEDWD || t == MLX_TOK_KEYWORD)
				    {
				    ptr = mlxStringVal(lxs, NULL);
				    if (ptr)
					{
					ptr = nmSysStrdup(ptr);
					if (!ptr)
					    {
					    next_state = ParseError;
					    break;
					    }
					}
				    t = mlxNextToken(lxs);
				    }
				if (!ptr || t != MLX_TOK_EQUALS)
				    {
				    if (ptr) nmSysFree(ptr);
				    next_state = ParseError;
				    mssError(1,"MQ","INSERT: expected a parameter list (name = value, ...) after the destination; column lists are not supported");
				    mlxNoteError(lxs);
				    break;
				    }
				rval = mq_internal_ParseSourceParams(lxs, stmt, insert_cls, 1, ptr);
				nmSysFree(ptr);
				if (rval < 0)
				    {
				    next_state = ParseError;
				    mssError(0,"MQ","Error in INSERT destination parameters");
				    break;
				    }
				t = mlxNextToken(lxs);
				}

			    /** Check for a keyword, which provides an identifier for the insert path **/
			    if (t == MLX_TOK_KEYWORD || t == MLX_TOK_STRING)
				{
				ptr = mlxStringVal(lxs,NULL);
				if (ptr)
				    strtcpy(insert_cls->Presentation, ptr, sizeof(insert_cls->Presentation));
				t = mlxNextToken(lxs);
				}

			    /** Ok, either a paren (for column list), VALUES, or SELECT is next. **/
			    if (t == MLX_TOK_RESERVEDWD)
			        {
				/** VALUES or SELECT **/
				ptr = mlxStringVal(lxs, NULL);
				if (ptr && !strcmp(ptr, "select"))
				    {
				    if (select_cls)
					{
					mssError(1, "MQ", "INSERT INTO ... SELECT: Query must contain only one SELECT clause");
					mlxNoteError(lxs);
					next_state = ParseError;
					break;
					}
				    select_cls = mq_internal_AllocQS(MQ_T_SELECTCLAUSE);
				    xaAddItem(&qs->Children, (void*)select_cls);
				    select_cls->Parent = qs;
				    next_state = SelectItem;
				    }
				}
			    else if (t == MLX_TOK_OPENPAREN)
			        {
				/** Column list **/
				}
			    }
			else if (!strcmp("update",ptr))
			    {
			    if (stmt->Query->Flags & MQ_F_NOUPDATE)
				{
				next_state = ParseError;
				mssError(1,"MQ","UPDATE statement disallowed because data changes are forbidden");
				mlxNoteError(lxs);
				break;
				}
			    if (select_cls || insert_cls || delete_cls)
				{
				next_state = ParseError;
				mssError(1,"MQ","Cannot have UPDATE after a SELECT, INSERT, or DELETE clause");
				mlxNoteError(lxs);
				break;
				}

			    /** Duh, this comes as no surprise. **/
			    stmt->Flags |= MQ_TF_ALLOWUPDATE;

			    /** Create the main update clause **/
			    update_cls = mq_internal_AllocQS(MQ_T_UPDATECLAUSE);
			    xaAddItem(&qs->Children, (void*)update_cls);
			    update_cls->Parent = qs;

			    /** Create a "from" clause too, the user didn't actually type it,
			     ** but this is sortof like UPDATE FROM /data/source, and SUBTREE
			     ** is supported as are joins.
	 		     **/
			    from_cls = mq_internal_AllocQS(MQ_T_FROMCLAUSE);
			    xaAddItem(&qs->Children, (void*)from_cls);
			    from_cls->Parent = qs;
		            next_state = FromItem;
			    break;
			    }
			else if (!strcmp("for",ptr))
			    {
			    if (mlxNextToken(lxs) != MLX_TOK_RESERVEDWD)
				{
				next_state = ParseError;
				mssError(1,"MQ","Expected UPDATE after FOR");
				mlxNoteError(lxs);
				break;
				}
			    ptr = mlxStringVal(lxs,NULL);
			    if (ptr && !strcmp(ptr,"update"))
				{
				if (!select_cls)
				    {
				    next_state = ParseError;
				    mssError(1,"MQ","FOR UPDATE allowed only with SELECT");
				    mlxNoteError(lxs);
				    break;
				    }
				if (stmt->Query->Flags & MQ_F_NOUPDATE)
				    {
				    next_state = ParseError;
				    mssError(1,"MQ","SELECT ... FOR UPDATE disallowed because data changes are forbidden");
				    mlxNoteError(lxs);
				    break;
				    }
				select_cls->Flags |= MQ_SF_FORUPDATE;
				next_state = LookForClause;
				}
			    else
				{
				next_state = ParseError;
				mssError(1,"MQ","Expected UPDATE after FOR");
				mlxNoteError(lxs);
				break;
				}
			    }
			else if (!strcmp("on",ptr))
			    {
			    /** Various sorts of ON clauses go here **/
			    if (mlxNextToken(lxs) != MLX_TOK_RESERVEDWD)
				{
				next_state = ParseError;
				mssError(1,"MQ","Expected DUPLICATE after ON");
				mlxNoteError(lxs);
				break;
				}
			    ptr = mlxStringVal(lxs,NULL);
			    if (ptr && strcmp(ptr,"duplicate") != 0)
				{
				next_state = ParseError;
				mssError(1,"MQ","Expected DUPLICATE after ON");
				mlxNoteError(lxs);
				break;
				}
			    if (insert_cls == NULL)
				{
				next_state = ParseError;
				mssError(1,"MQ","ON DUPLICATE...UPDATE is only valid with an INSERT statement");
				mlxNoteError(lxs);
				break;
				}
			    ondup_cls = mq_internal_AllocQS(MQ_T_ONDUPCLAUSE);
			    xaAddItem(&qs->Children, (void*)ondup_cls);
			    ondup_cls->Parent = qs;
			    next_state = OnDupItem;
			    }
			else if (!strcmp("exec", ptr))
			    {
			    /** EXEC is a form of SELECT from a specific source with parameters **/
			    t = mlxNextToken(lxs);
			    if (t == MLX_TOK_FILENAME || t == MLX_TOK_STRING)
				{
				/** We handle this by setting up a SELECT * FROM /path/name?param=value **/
				ptr = mlxStringVal(lxs, NULL);
				select_cls = mq_internal_AllocQS(MQ_T_SELECTCLAUSE);
				xaAddItem(&qs->Children, (void*)select_cls);
				select_cls->Parent = qs;
				new_qs = mq_internal_AllocQS(MQ_T_SELECTITEM);
				xaAddItem(&select_cls->Children, (void*)new_qs);
				new_qs->Parent = select_cls;
				new_qs->Expr = NULL;
				strtcpy(new_qs->Presentation, "*", sizeof(new_qs->Presentation));
				xsCopy(&new_qs->RawData, "*", 1);
				new_qs->Flags |= MQ_SF_ASTERISK;
				new_qs->ObjCnt = 1;
				from_cls = mq_internal_AllocQS(MQ_T_FROMCLAUSE);
				xaAddItem(&qs->Children, (void*)from_cls);
				from_cls->Parent = qs;
				new_qs = mq_internal_AllocQS(MQ_T_FROMSOURCE);
				xaAddItem(&from_cls->Children, (void*)new_qs);
				new_qs->Parent = from_cls;
				new_qs->Presentation[0] = 0;
				new_qs->Name[0] = 0;
				if (strlen(ptr) >= sizeof(new_qs->Source))
				    {
				    next_state = ParseError;
				    mssError(1,"MQ","EXEC path name is too long");
				    mlxNoteError(lxs);
				    break;
				    }
				strtcpy(new_qs->Source, ptr, sizeof(new_qs->Source));

				/** Parameters, either in parentheses or in the older unparenthesized form **/
				t = mlxNextToken(lxs);
				if (t != MLX_TOK_OPENPAREN)
				    mlxHoldToken(lxs);
				if (mq_internal_ParseSourceParams(lxs, stmt, new_qs, t == MLX_TOK_OPENPAREN, NULL) < 0)
				    {
				    next_state = ParseError;
				    mssError(0,"MQ","Error in EXEC parameters");
				    }
				else
				    {
				    next_state = LookForClause;
				    }
				}
			    else
				{
				next_state = ParseError;
				mssError(1,"MQ","Expected path name after EXEC");
				mlxNoteError(lxs);
				break;
				}
			    }
			else if (!strcmp("log", ptr) || !strcmp("print", ptr))
			    {
			    strtcpy(cmd, ptr, sizeof(cmd));
			    xs = xsNew();
			    param = xsNew();
			    next_state = LookForClause;
			    if (xs && param)
				{
				while(1)
				    {
				    t = mq_internal_CopyLiteral(lxs, param);

				    if (t < 0)
					{
					next_state = ParseError;
					mssError(1,"MQ","Error in %s statement parameter", cmd);
					mlxNoteError(lxs);
					xsFree(xs);
					xsFree(param);
					break;
					}
				    else
					{
					ptod = expCompileAndEval(param->String, stmt->Query->ObjList, MLX_F_ICASER | MLX_F_FILENAMES, 0);
					if (!ptod)
					    {
					    next_state = ParseError;
					    mssError(1,"MQ","Could not evaluate %s parameter", cmd);
					    mlxNoteError(lxs);
					    xsFree(xs);
					    xsFree(param);
					    break;
					    }
					str = ptodToStringTmp(ptod);
					xsConcatenate(xs, str, -1);
					}

				    if (t == MLX_TOK_EOF || t == MLX_TOK_SEMICOLON)
					{
					mlxHoldToken(lxs);
					next_state = ParseDone;
					break;
					}

				    if (t != MLX_TOK_COMMA)
					{
					mlxHoldToken(lxs);
					break;
					}
				    else
					{
					xsConcatenate(xs, " ", 1);
					xsCopy(param, "", -1);
					}
				    }
				if (next_state != ParseError)
				    {
				    if (!strcmp("log", cmd))
					mssLog(LOG_INFO, xs->String);
				    else
					if(MQINF.Output) fdPrintf(MQINF.Output, "%s\n", xs->String);
					else printf("%s\n", xs->String);
				    xsFree(xs);
				    xsFree(param);
				    stmt->Flags |= MQ_TF_IMMEDIATE;
				    }
				}
			    else
				{
				next_state = ParseError;
				mssError(1,"MQ","Memory exhausted");
				mlxNoteError(lxs);
				if (xs) xsFree(xs);
				if (param) xsFree(param);
				}
			    }
			else
			    {
			    next_state = ParseError;
			    mssError(1,"MQ","Unknown reserved word or clause name <%s>", ptr);
			    mlxNoteError(lxs);
			    }
			}
		    break;

		case OnDupItem:
		    new_qs = mq_internal_AllocQS(MQ_T_ONDUPITEM);
		    xaAddItem(&ondup_cls->Children, (void*)new_qs);
		    new_qs->Parent = ondup_cls;

		    t = mq_internal_ParseSelectItem(new_qs, lxs);

		    /** Where to from here? **/
		    if (t == MLX_TOK_COMMA)
		        {
			next_state = state;
			break;
			}
		    else if (t == MLX_TOK_RESERVEDWD && (ptr = mlxStringVal(lxs, NULL)) && !strcmp(ptr,"update"))
		        {
			t = mlxNextToken(lxs);
			if (t == MLX_TOK_RESERVEDWD && (ptr = mlxStringVal(lxs, NULL)) && !strcmp(ptr,"set"))
			    {
			    next_state = OnDupUpdateItem;
			    break;
			    }
			else
			    {
			    next_state = ParseError;
			    mssError(1,"MQ","Expected on-duplicate item or UPDATE SET clause after ON DUPLICATE");
			    mlxNoteError(lxs);
			    break;
			    }
			}
		    else
		        {
			next_state = ParseError;
			mssError(1,"MQ","Expected on-duplicate item or UPDATE SET clause after ON DUPLICATE");
			mlxNoteError(lxs);
			break;
			}
		    break;

		case OnDupUpdateItem:
		    new_qs = mq_internal_AllocQS(MQ_T_ONDUPUPDATEITEM);
		    xaAddItem(&ondup_cls->Children, (void*)new_qs);
		    new_qs->Parent = ondup_cls;

		    t = mq_internal_ParseUpdateItem(new_qs, lxs);
		    if (t < 0)
			{
			next_state = ParseError;
			break;
			}

		    /** Where to from here? **/
		    if (t == MLX_TOK_COMMA)
		        {
			next_state = state;
			break;
			}
		    else if (t == MLX_TOK_RESERVEDWD || t == MLX_TOK_SEMICOLON)
		        {
			mlxHoldToken(lxs);
			next_state = LookForClause;
			break;
			}
		    else if (t == MLX_TOK_EOF)
		        {
			mlxHoldToken(lxs);
			next_state = ParseDone;
			break;
			}
		    else
		        {
			next_state = ParseError;
			mssError(1,"MQ","Expected update item or end-of-query after UPDATE SET");
			mlxNoteError(lxs);
			break;
			}
		    break;

		case GroupByItem:
		    new_qs = mq_internal_AllocQS(MQ_T_GROUPBYITEM);
		    new_qs->Parent = groupby_cls;
		    new_qs->Presentation[0] = 0;
		    new_qs->Name[0] = 0;
		    xaAddItem(&groupby_cls->Children, (void*)new_qs);

		    /** Copy the entire item literally to the RawData for later compilation **/
		    t = mq_internal_CopyLiteral(lxs, &new_qs->RawData);

		    /** Where to from here? **/
		    if (t == MLX_TOK_COMMA)
		        {
			next_state = state;
			break;
			}
		    else if (t == MLX_TOK_RESERVEDWD || t == MLX_TOK_SEMICOLON)
		        {
			mlxHoldToken(lxs);
			next_state = LookForClause;
			break;
			}
		    else if (t == MLX_TOK_EOF)
		        {
			mlxHoldToken(lxs);
			next_state = ParseDone;
			break;
			}
		    else
		        {
			next_state = ParseError;
			mssError(1,"MQ","Expected end-of-query or group-by item after GROUP BY clause");
			mlxNoteError(lxs);
			break;
			}
		    break;


		case OrderByItem:
		    new_qs = mq_internal_AllocQS(MQ_T_ORDERBYITEM);
		    new_qs->Parent = orderby_cls;
		    new_qs->Presentation[0] = 0;
		    new_qs->Name[0] = 0;
		    xaAddItem(&orderby_cls->Children, (void*)new_qs);

		    /** Copy the entire item literally to the RawData for later compilation **/
		    t = mq_internal_CopyLiteral(lxs, &new_qs->RawData);

		    /** Where to from here? **/
		    if (t == MLX_TOK_COMMA)
		        {
			next_state = state;
			break;
			}
		    else if (t == MLX_TOK_RESERVEDWD || t == MLX_TOK_SEMICOLON)
		        {
			mlxHoldToken(lxs);
			next_state = LookForClause;
			break;
			}
		    else if (t == MLX_TOK_EOF)
		        {
			mlxHoldToken(lxs);
			next_state = ParseDone;
			break;
			}
		    else
		        {
			next_state = ParseError;
			mssError(1,"MQ","Expected end-of-query or order-by item after ORDER BY clause");
			mlxNoteError(lxs);
			break;
			}
		    break;

		case SelectItem:
		    new_qs = mq_internal_AllocQS(MQ_T_SELECTITEM);
		    xaAddItem(&select_cls->Children, (void*)new_qs);
		    new_qs->Parent = select_cls;

		    t = mq_internal_ParseSelectItem(new_qs, lxs);

		    /** Where to from here? **/
		    if (t == MLX_TOK_COMMA)
		        {
			next_state = state;
			break;
			}
		    else if (t == MLX_TOK_RESERVEDWD || t == MLX_TOK_SEMICOLON)
		        {
			mlxHoldToken(lxs);
			next_state = LookForClause;
			break;
			}
		    else if (t == MLX_TOK_EOF)
		        {
			mlxHoldToken(lxs);
			next_state = ParseDone;
			break;
			}
		    else
		        {
			next_state = ParseError;
			mssError(1,"MQ","Expected select item, FROM clause, or end-of-query after SELECT");
			mlxNoteError(lxs);
			break;
			}
		    break;

		case FromItem:
		    t = mlxNextToken(lxs);
		    subtr = 0;
		    identity = 0;
		    inclsubtr = 0;
		    prunesubtr = 0;
		    wildcard = 0;
		    fromobject = 0;
		    expfrom = 0;
		    collfrom = 0;
		    nonempty = 0;
		    onerow = 0;
		    paged = 0;
		    sourcetype[0] = '\0';
		    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs,NULL)) && !strcasecmp("identity", ptr))
			{
			t = mlxNextToken(lxs);
			identity = 1;
			}
		    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs,NULL)) && !strcasecmp("onerow", ptr))
			{
			t = mlxNextToken(lxs);
			onerow = 1;
			}
		    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs,NULL)) && !strcasecmp("nonempty", ptr))
			{
			t = mlxNextToken(lxs);
			nonempty = 1;
			}
		    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs,NULL)) && !strcasecmp("object", ptr))
			{
			t = mlxNextToken(lxs);
			fromobject = 1;
			}
		    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs,NULL)) && !strcasecmp("pruned", ptr))
			{
			t = mlxNextToken(lxs);
			prunesubtr = 1;
			}
		    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs,NULL)) && !strcasecmp("inclusive", ptr))
			{
			t = mlxNextToken(lxs);
			inclsubtr = 1;
			}
		    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs,NULL)) && !strcasecmp("subtree", ptr))
			{
			t = mlxNextToken(lxs);
			subtr = 1;
			}
		    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs,NULL)) && !strcasecmp("wildcard", ptr))
			{
			t = mlxNextToken(lxs);
			wildcard = 1;
			}
		    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs,NULL)) && !strcasecmp("paged", ptr))
			{
			t = mlxNextToken(lxs);
			paged = 1;
			}
		    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs,NULL)) && !strcasecmp("type", ptr))
			{
			t = mlxNextToken(lxs);
			if (t == MLX_TOK_STRING)
			    {
			    mlxCopyToken(lxs, sourcetype, sizeof(sourcetype));
			    t = mlxNextToken(lxs);
			    }
			else
			    {
			    next_state = ParseError;
			    mssError(1,"MQ","In FROM clause: TYPE keyword must be followed by object type string");
			    mlxNoteError(lxs);
			    break;
			    }
			}
		    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs,NULL)) && !strcasecmp("expression", ptr))
			{
			t = mlxNextToken(lxs);
			expfrom = 1;
			}
		    if (t == MLX_TOK_KEYWORD && (ptr = mlxStringVal(lxs,NULL)) && !strcasecmp("collection", ptr))
			{
			t = mlxNextToken(lxs);
			collfrom = 1;
			}
		    if (prunesubtr && !subtr)
			{
			next_state = ParseError;
			mssError(1,"MQ","In FROM clause: PRUNED keyword is invalid without SUBTREE keyword");
			mlxNoteError(lxs);
			break;
			}
		    if (inclsubtr && !subtr)
			{
			next_state = ParseError;
			mssError(1,"MQ","In FROM clause: INCLUSIVE keyword is invalid without SUBTREE keyword");
			mlxNoteError(lxs);
			break;
			}
		    if (fromobject && subtr)
			{
			next_state = ParseError;
			mssError(1,"MQ","In FROM clause: OBJECT keyword conflicts with SUBTREE keyword");
			mlxNoteError(lxs);
			break;
			}
		    if (collfrom && (expfrom | wildcard | fromobject))
			{
			next_state = ParseError;
			mssError(1,"MQ","In FROM clause: COLLECTION keyword cannot be used with EXPRESSION, WILDCARD, or OBJECT");
			mlxNoteError(lxs);
			break;
			}
		    if (expfrom && t != MLX_TOK_OPENPAREN)
			{
			next_state = ParseError;
			mssError(1,"MQ","Expected open parenthesis after EXPRESSION keyword in FROM clause");
			mlxNoteError(lxs);
			break;
			}
		    else if (collfrom && t != MLX_TOK_STRING && t != MLX_TOK_KEYWORD)
			{
			next_state = ParseError;
			mssError(1,"MQ","Expected collection name after COLLECTION keyword in FROM clause");
			mlxNoteError(lxs);
			break;
			}
		    else if (!collfrom && !expfrom && (t != MLX_TOK_FILENAME && t != MLX_TOK_STRING))
		        {
			next_state = ParseError;
			mssError(1,"MQ","Expected data source filename in FROM clause");
			mlxNoteError(lxs);
			break;
			}
		    new_qs = mq_internal_AllocQS(MQ_T_FROMSOURCE);
		    new_qs->Presentation[0] = 0;
		    new_qs->Name[0] = 0;
		    new_qs->Source[0] = 0;
		    strtcpy(new_qs->SourceType, sourcetype, sizeof(new_qs->SourceType));
		    if (subtr) new_qs->Flags |= MQ_SF_FROMSUBTREE;
		    if (inclsubtr) new_qs->Flags |= MQ_SF_INCLSUBTREE;
		    if (prunesubtr) new_qs->Flags |= MQ_SF_PRUNESUBTREE;
		    if (identity) new_qs->Flags |= MQ_SF_IDENTITY;
		    if (wildcard) new_qs->Flags |= MQ_SF_WILDCARD;
		    if (fromobject) new_qs->Flags |= MQ_SF_FROMOBJECT;
		    if (expfrom) new_qs->Flags |= MQ_SF_EXPRESSION;
		    if (collfrom) new_qs->Flags |= MQ_SF_COLLECTION;
		    if (nonempty) new_qs->Flags |= MQ_SF_NONEMPTY;
		    if (onerow) new_qs->Flags |= MQ_SF_ONEROW;
		    if (paged) new_qs->Flags |= MQ_SF_PAGED;
		    xaAddItem(&from_cls->Children, (void*)new_qs);
		    new_qs->Parent = from_cls;
		    if (expfrom)
			{
			t = mq_internal_ParseExpressionSource(lxs, new_qs);
			}
		    else
			{
			mlxCopyToken(lxs,new_qs->Source,256);
			t = mlxNextToken(lxs);
			}

		    /** Optional parameter list for the source **/
		    if (t == MLX_TOK_OPENPAREN)
			{
			if (collfrom)
			    {
			    next_state = ParseError;
			    mssError(1,"MQ","In FROM clause: a COLLECTION source does not take parameters");
			    mlxNoteError(lxs);
			    break;
			    }
			if (mq_internal_ParseSourceParams(lxs, stmt, new_qs, 1, NULL) < 0)
			    {
			    next_state = ParseError;
			    mssError(0,"MQ","Error in FROM clause source parameters");
			    break;
			    }
			t = mlxNextToken(lxs);
			}

		    if (t == MLX_TOK_KEYWORD)
		        {
			mlxCopyToken(lxs,new_qs->Presentation,32);
			t = mlxNextToken(lxs);
			}
		    if (t == MLX_TOK_COMMA) 
		        {
			next_state = state;
			break;
			}
		    else if (t == MLX_TOK_RESERVEDWD)
		        {
			if (delete_cls && (ptr = mlxStringVal(lxs, NULL)) && !strcasecmp(ptr, "from"))
			    {
			    /** FROM keyword can be used to delimit sources in DELETE clause **/
			    next_state = state;
			    }
			else
			    {
			    mlxHoldToken(lxs);
			    next_state = LookForClause;
			    }
			break;
			}
		    else if (t == MLX_TOK_EOF || t == MLX_TOK_SEMICOLON)
		        {
			mlxHoldToken(lxs);
			next_state = ParseDone;
			break;
			}
		    else
		        {
			next_state = ParseError;
			mssError(1,"MQ","Expected end-of-query, FROM source, or WHERE/ORDER BY after FROM clause");
			mlxNoteError(lxs);
			break;
			}
		    break;

		case WhereItem:
		    /** Copy the whole where clause first **/
		    t = mq_internal_CopyLiteral(lxs, &where_cls->RawData);

		    /** We'll break the where clause out later.  Now should be end of SQL. **/
		    if (t == MLX_TOK_EOF)
		        {
			mlxHoldToken(lxs);
			next_state = ParseDone;
			}
		    else if (t < 0)
			{
			next_state = ParseError;
			mssError(1,"MQ","Unexpected end-of-query in WHERE clause");
			mlxNoteError(lxs);
			}
		    else if (t == MLX_TOK_RESERVEDWD || t == MLX_TOK_SEMICOLON)
		        {
		        next_state = LookForClause;
			mlxHoldToken(lxs);
			}
		    else
		    	{
		        next_state = ParseError;
			mssError(1,"MQ","Expected end-of-query, GROUP BY, ORDER BY, or HAVING after WHERE clause");
			mlxNoteError(lxs);
			}
		    break;

		case HavingItem:
		    /** Copy the whole having clause first **/
		    t = mq_internal_CopyLiteral(lxs, &having_cls->RawData);

		    /** We'll break the having clause out later. **/
		    if (t == MLX_TOK_EOF)
		        {
			mlxHoldToken(lxs);
		        next_state = ParseDone;
			}
		    else if (t == MLX_TOK_RESERVEDWD || t == MLX_TOK_SEMICOLON)
		        {
		        next_state = LookForClause;
			mlxHoldToken(lxs);
			}
		    else
		    	{
		        next_state = ParseError;
			mssError(1,"MQ","Expected end-of-query or ORDER BY after HAVING clause");
			mlxNoteError(lxs);
			}
		    break;

		case UpdateItem:
		    new_qs = mq_internal_AllocQS(MQ_T_UPDATEITEM);
		    xaAddItem(&update_cls->Children, (void*)new_qs);
		    new_qs->Parent = update_cls;

		    t = mq_internal_ParseUpdateItem(new_qs, lxs);
		    if (t < 0)
			{
			next_state = ParseError;
			break;
			}

		    /** Where to from here? **/
		    if (t == MLX_TOK_COMMA)
		        {
			next_state = state;
			break;
			}
		    else if (t == MLX_TOK_RESERVEDWD || t == MLX_TOK_SEMICOLON)
		        {
			mlxHoldToken(lxs);
			next_state = LookForClause;
			break;
			}
		    else if (t == MLX_TOK_EOF)
		        {
			mlxHoldToken(lxs);
			next_state = ParseDone;
			break;
			}
		    else
		        {
			next_state = ParseError;
			mssError(1,"MQ","Expected update item, WHERE clause, or end-of-query after UPDATE");
			mlxNoteError(lxs);
			break;
			}
		    break;

		default:
		    /** This should not be reachable **/
		    next_state = ParseError;
		    mssError(1, "MQ", "Bark! Unhandled SQL parser state");
		    break;
		}

	    /** Set the next state **/
	    state = next_state;
	    }

	/** Error? **/
	if (state == ParseError)
	    {
	    mq_internal_FreeQS(qs);
	    mssError(0,"MQ","Could not parse multiquery");
	    return -1;
	    }

	/** Ok, postprocess the expression trees, etc. **/
	if (qs && mq_internal_PostProcess(stmt, qs, select_cls, from_cls, where_cls, orderby_cls, groupby_cls, crosstab_cls, insert_cls, update_cls, delete_cls, ondup_cls, declare_cls) < 0)
	    {
	    mq_internal_FreeQS(qs);
	    mssError(0,"MQ","Could not postprocess multiquery");
	    return -1;
	    }

	*qs_return = qs;

    return 0;
    }


/*** mq_internal_DumpQS - prints the QS tree out for debugging purposes.
 ***/
int
mq_internal_DumpQS(pQueryStructure tree, int level)
    {
    int i;

    	/** Print this item **/
	switch(tree->NodeType)
	    {
	    case MQ_T_QUERY: printf("%*.*sQUERY:\n",level*4,level*4,""); break;
	    case MQ_T_SELECTCLAUSE: printf("%*.*sSELECT:\n",level*4,level*4,""); break;
	    case MQ_T_FROMCLAUSE: printf("%*.*sFROM:\n",level*4,level*4,""); break;
	    case MQ_T_FROMSOURCE:
		if (tree->ParamDisplay)
		    printf("%*.*s%.*s [%s] (%s)\n",level*4,level*4,"",tree->ParamOffset,tree->Source,tree->ParamDisplay,tree->Presentation);
		else
		    printf("%*.*s%s (%s)\n",level*4,level*4,"",tree->Source,tree->Presentation);
		break;
	    case MQ_T_SELECTITEM: printf("%*.*s%s (%s)\n",level*4,level*4,"",tree->RawData.String,tree->Presentation); break;
	    case MQ_T_WHERECLAUSE: printf("%*.*sWHERE: %s\n",level*4,level*4,"",tree->RawData.String); break;
	    case MQ_T_UPDATECLAUSE: printf("%*.*sUPDATE:\n",level*4,level*4,""); break;
	    case MQ_T_UPDATEITEM: printf("%*.*s%s <-- %s\n",level*4,level*4,"",tree->Name,tree->RawData.String); break;
	    default: printf("%*.*sunknown\n",level*4,level*4,"");
	    }

	/** Print child items **/
	for(i=0;i<tree->Children.nItems;i++) 
	    mq_internal_DumpQS((pQueryStructure)(tree->Children.Items[i]),level+1);

    return 0;
    }


/*** mq_internal_PrintSource - print a projection's source for showplan,
 *** showing a parameter list in readable form rather than as encoded
 *** open-ctl parameters, which can contain data scope tokens.
 ***/
int
mq_internal_PrintSource(pQueryElement tree)
    {
    pQueryStructure qs = (pQueryStructure)tree->QSLinkage;

	if (qs->ParamDisplay && !(qs->Flags & MQ_SF_EXPRESSION))
	    printf(", IDX=%d, REF=%s, SRC=%.*s [%s]", tree->SrcIndex, qs->Presentation, qs->ParamOffset, qs->Source, qs->ParamDisplay);
	else if (qs->ParamDisplay)
	    printf(", IDX=%d, REF=%s, SRC=%s [%s]", tree->SrcIndex, qs->Presentation, qs->RawData.String, qs->ParamDisplay);
	else
	    printf(", IDX=%d, REF=%s, SRC=%s", tree->SrcIndex, qs->Presentation, qs->Source);

    return 0;
    }


/*** mq_internal_DumpQE - print the QE tree out for debug purposes.
 ***/
int
mq_internal_DumpQE(pQueryElement tree, int level)
    {
    int i;

    	/** print the driver type handling this tree **/
	printf("%*.*sDRIVER=%s, CPTR=%8.8lx, NC=%d, FLAG=%d, COV=0x%X, DEP=0x%X, CCOV=0x%X",level*4,level*4,"",tree->Driver->Name,
	    (unsigned long)(tree->Children.Items),tree->Children.nItems,tree->Flags, tree->CoverageMask, tree->DependencyMask,
	    tree->Constraint?tree->Constraint->ObjCoverageMask:0);

	if (strncmp(tree->Driver->Name, "MQP", 3) == 0 && tree->QSLinkage)
	    mq_internal_PrintSource(tree);

	printf("\n");

	/** print child items **/
	for(i=0;i<tree->Children.nItems;i++)
	    mq_internal_DumpQE((pQueryElement)(tree->Children.Items[i]), level+1);

    return 0;
    }


/*** mq_internal_DumpQEWithExpr - print the QE tree out for debug purposes.
 ***/
int
mq_internal_DumpQEWithExpr(pQueryElement tree, int level)
    {
    int i;

    	/** print the driver type handling this tree **/
	printf("%*.*sDRIVER=%s, CPTR=%8.8lx, NC=%d, FLAG=%d, COV=0x%X, DEP=0x%X, CCOV=0x%X",level*4,level*4,"",tree->Driver->Name,
	    (unsigned long)(tree->Children.Items),tree->Children.nItems,tree->Flags, tree->CoverageMask, tree->DependencyMask,
	    tree->Constraint?tree->Constraint->ObjCoverageMask:0);

	if (strncmp(tree->Driver->Name, "MQP", 3) == 0 && tree->QSLinkage)
	    mq_internal_PrintSource(tree);

	printf("\n");
	if (tree->Constraint)
	    expDumpExpression(tree->Constraint);
	else
	    printf("(no constraint)\n");

	/** print child items **/
	for(i=0;i<tree->Children.nItems;i++)
	    mq_internal_DumpQEWithExpr((pQueryElement)(tree->Children.Items[i]), level+1);

    return 0;
    }


/*** mq_internal_FindItem_r - internal recursive version of the below.
 ***/
pQueryStructure
mq_internal_FindItem_r(pQueryStructure tree, int type, pQueryStructure next, int* found_next)
    {
    pQueryStructure qs;
    int i;

    	/** Is this structure itself it? **/
	if (tree->NodeType == type) 
	    {
	    if (tree == next) 
	        *found_next = 1;
	    else if (*found_next || !next)
	        return tree;
	    }

	/** Otherwise, try children. **/
	for(qs=NULL,i=0;i<tree->Children.nItems;i++)
	    {
	    qs = (pQueryStructure)(tree->Children.Items[i]);
	    qs = mq_internal_FindItem_r(qs,type,next, found_next);
	    if (qs) break;
	    }

    return qs;
    }


/*** mq_internal_FindItem - finds a query structure subtree within the
 *** main tree, where the type of the structure is the given type.
 ***/
pQueryStructure
mq_internal_FindItem(pQueryStructure tree, int type, pQueryStructure next)
    {
    int found_next = 0;
    return mq_internal_FindItem_r(tree, type, next, &found_next);
    }



/*** mq_internal_CkSetObjList - checks to see whether the object list serial
 *** id number is the same as the query's serial id number, and if not, sets
 *** the given object list as the active one for determining the query's src
 *** object set (for expr evaluation).
 ***/
int
mq_internal_CkSetObjList(pMultiQuery mq, pPseudoObject p)
    {

    	/** Check serial id # **/
	if (mq->CurSerial == p->Serial) return 0;

	/** Ok, need to update... **/
	/*expSyncSeqID(&(p->ObjList), mq->QTree->ObjList);*/
	memcpy(mq->ObjList, &p->ObjList, sizeof(ParamObjects));
	/*mq->QTree->ObjList->MainFlags |= EXPR_MO_RECALC;*/
	mq->CurSerial = p->Serial;

    return 1;
    }



/*** mq_internal_UpdateNotify() - a callback function that is used by the
 *** OSML's request-notify (Rn) mechanism to let the multiquery layer know
 *** that an attribute of an underlying object has changed.  In response, we 
 *** flag the object on the objlist as having changed, and generate an event to
 *** the OSML to let it know that the composite object has been modified - which
 *** possibly will result in Notifications (Rn-style) to whatever has the
 *** multi-query open.
 ***/
int
mq_internal_UpdateNotify(void* v)
    {
    pObjNotification n = (pObjNotification)v;
    pPseudoObject p = (pPseudoObject)(n->Context);
    int objid;
    pExpression exp;
    int i;

	/** We're about to update... sync the seq ids **/
	/*expSyncSeqID(&(p->ObjList), p->Query->QTree->ObjList);*/

	/** Track down the entry in the objlist **/
	objid = expObjChanged(p->ObjList, n->Obj);
	/*objid = expObjChanged(&(p->Query->QTree->ObjList), n->Obj);*/
	if (objid < 0) return -1;

    	/** Check to see whether we're on current object. **/
	/*mq_internal_CkSetObjList(p->Stmt->Query, p);*/

	/** Find attributes affected by it **/
	for(i=0;i<p->Stmt->Tree->AttrCompiledExpr.nItems;i++)
	    {
	    if (!strcmp(p->Stmt->Tree->AttrNames.Items[i], "*"))
		{
		objDriverAttrEvent(p->Obj, n->Name, NULL, 1);
		}
	    else
		{
		exp = (pExpression)(p->Stmt->Tree->AttrCompiledExpr.Items[i]);
		if (expContainsAttr(exp, objid, n->Name))
		    {
		    /** Got one.  Trigger an event on this. **/
		    objDriverAttrEvent(p->Obj, p->Stmt->Tree->AttrNames.Items[i], NULL, 1);
		    }
		}
	    }

    return 0;
    }


/*** mq_internal_FinishStatement() - issue the Finish() call to the underlying
 *** query modules for one statement.
 ***/
int
mq_internal_FinishStatement(pQueryStatement stmt)
    {
    pMultiQuery qy = stmt->Query;
    int i, n;

	/** Only if finish not already called for this one **/
	if (!(stmt->Flags & MQ_TF_FINISHED))
	    {
	    stmt->Flags |= MQ_TF_FINISHED;

	    /** Make sure the cur objlist is correct, otherwise the Finish
	     ** routines in the drivers might close up incorrect objects.
	     **/
	    /*if (qy->CurSerial != qy->CntSerial)
		{
		qy->CurSerial = qy->CntSerial;
		memcpy(qy->ObjList, &qy->CurObjList, sizeof(ParamObjects));
		}*/

	    /** Shutdown the mq drivers.  This can implicitly modify the object list,
	     ** so we update the serial# and save the new object list
	     **/
	    if (stmt->Tree)
		{
		stmt->Tree->Driver->Finish(stmt->Tree,stmt);

		/*memcpy(&qy->CurObjList, qy->ObjList, sizeof(ParamObjects));*/
		qy->CntSerial = ++qy->CurSerial;
		}

	    /** Trim the object list back to the # of provided objects **/
	    n = stmt->Query->ObjList->nObjects;
	    for(i=stmt->Query->nProvidedObjects; i<n; i++)
		{
		expRemoveParamFromListById(stmt->Query->ObjList, i);
		}
	    }

    return 0;
    }



/*** mq_internal_FreeStatement() - release memory/resources for a statement.
 ***/
int
mq_internal_FreeStatement(pQueryStatement stmt)
    {

	/** Free the expressions **/
	if (stmt->WhereClause && !(stmt->WhereClause->Flags & EXPR_F_CVNODE)) 
	    expFreeExpression(stmt->WhereClause);
	stmt->WhereClause = NULL;
	if (stmt->HavingClause) 
	    expFreeExpression(stmt->HavingClause);
	stmt->HavingClause = NULL;

	/** Free the query-exec tree. **/
	if (stmt->Tree)
	    mq_internal_FreeQE(stmt->Tree);
	stmt->Tree = NULL;

	/** Revoke data scope tokens this statement passed in parameters **/
	if (stmt->Query->Scope)
	    objScopeRevoke(stmt->Query->Scope, (void*)stmt);

	/** Free the query-structure tree. **/
	if (stmt->QTree)
	    mq_internal_FreeQS(stmt->QTree);
	stmt->QTree = NULL;

	/** Release the objlist for the having clause **/
	if (stmt->OneObjList)
	    expFreeParamList(stmt->OneObjList);
	stmt->OneObjList = NULL;

	/** List of query execution nodes **/
	xaDeInit(&stmt->Trees);

	/** Multistatement mode disabled? **/
	if (!(stmt->Query->Flags & MQ_F_MULTISTATEMENT))
	    stmt->Query->Flags |= MQ_F_ENDOFSQL;

	/** Free the statement itself **/
	nmFree(stmt, sizeof(QueryStatement));

    return 0;
    }



/*** mq_internal_CloseStatement() - clean up after running one statement.
 ***/
int
mq_internal_CloseStatement(pQueryStatement stmt)
    {

	/** Check link cnt - don't free the structure out from under someone... **/
	stmt->LinkCnt--;
	if (stmt->LinkCnt > 0) return 0;

	/** Issue Finish() if last unlink **/
	mq_internal_FinishStatement(stmt);

	/** Release it **/
	mq_internal_FreeStatement(stmt);

    return 0;
    }



/*** mq_internal_NextStatement() - read the next SQL statement in from the
 *** query text, parse it, and start it.  Returns 1 on success, 0 if no
 *** more queries in the sql, and < 0 on an error condition.
 ***/
int
mq_internal_NextStatement(pMultiQuery this)
    {
    pQueryStructure qs, select_qs, sub_qs, update_qs;
    char* exp;
    int i;
    int t;
    pQueryDriver qdrv;
    pQueryStatement stmt = NULL;
    int rval;

	/** End of statement? **/
	if (this->Flags & MQ_F_ENDOFSQL)
	    return 0;

	/** Create new statement structure **/
	stmt = (pQueryStatement)nmMalloc(sizeof(QueryStatement));
	if (!stmt) goto error;
	memset(stmt, 0, sizeof(QueryStatement));
	stmt->LinkCnt = 1;
	stmt->Query = this;
	this->CurStmt = stmt;
	xaInit(&stmt->Trees, 16);
	stmt->IterCnt = -1;
	stmt->UserIterCnt = 0;
	stmt->Flags = MQ_TF_FINISHED;

	this->QueryCnt++;

	/** Build the one-object list for evaluating the Having clause, etc. **/
	stmt->OneObjList = expCreateParamList();
	expCopyList(this->ObjList, stmt->OneObjList, this->nProvidedObjects);
	stmt->OneObjList->Session = stmt->Query->SessionID;
	expAddParamToList(stmt->OneObjList, "this", NULL, EXPR_O_CURRENT | EXPR_O_REPLACE | EXPR_O_PRESERVEPARENT);
	expSetParamFunctions(stmt->OneObjList, "this", mqGetAttrType, mqGetAttrValue, mqSetAttrValue);

	/** Parse the query **/
	rval = mq_internal_SyntaxParse(this->LexerSession, stmt, !(this->Flags & MQ_F_FIRSTSTATEMENT), &stmt->QTree);
	if (rval == 0 && !stmt->QTree)
	    {
	    this->Flags |= MQ_F_ENDOFSQL;
	    mq_internal_FreeStatement(stmt);
	    this->CurStmt = NULL;
	    return 0;
	    }
	else if (rval < 0 || !stmt->QTree)
	    {
	    mssError(0,"MQ","Could not analyze query text");
	    goto error;
	    }
	/*mq_internal_DumpQS(this->QTree,0);*/

	/** Got a semicolon or end-of-text?  Remember it for the next call. **/
	t = mlxNextToken(this->LexerSession);
	if (t == MLX_TOK_EOF || t == MLX_TOK_ERROR) 
	    this->Flags |= MQ_F_ENDOFSQL;
	else if (t != MLX_TOK_SEMICOLON)
	    {
	    mssError(1, "MQ", "Unexpected tokens after end of SQL statement");
	    goto error;
	    }

	/** Are we doing this "for update"? **/
	qs = mq_internal_FindItem(stmt->QTree, MQ_T_SELECTCLAUSE, NULL);
	if (qs && qs->Flags & MQ_SF_FORUPDATE)
	    stmt->Flags |= MQ_TF_ALLOWUPDATE;

	/** Ok, got syntax.  Find the where clause. **/
	qs = mq_internal_FindItem(stmt->QTree, MQ_T_WHERECLAUSE, NULL);
	if (!qs)
	    exp = "1";
	else
	    exp = qs->RawData.String;
	stmt->WhereClause = expCompileExpression(exp,this->ObjList, MLX_F_ICASER | MLX_F_FILENAMES, EXPR_CMP_OUTERJOIN);
	if (!stmt->WhereClause)
	    {
	    mssError(0,"MQ","Error in query's WHERE clause");
	    goto error;
	    }
	if (mq_internal_IsVolatileExpr(stmt->WhereClause))
	    stmt->Flags |= MQ_TF_VOLATILE;
	for(i=0;i<this->nProvidedObjects;i++)
	    {
	    if (expFreezeOne(stmt->WhereClause, this->ObjList, i) < 0)
		{
		mssError(0, "MQ", "Error evaluating query's WHERE clause");
		goto error;
		}
	    }

	if (qs)
	    {
	    /** Convert the where clause OR elements to UNION elements **/
	    mq_internal_ProcessWhere(stmt->WhereClause, stmt->WhereClause, &(stmt->QTree));

	    /** Break the where clause into tiny little chunks **/
	    select_qs = mq_internal_FindItem(stmt->QTree, MQ_T_SELECTCLAUSE, NULL);
	    update_qs = mq_internal_FindItem(stmt->QTree, MQ_T_UPDATECLAUSE, NULL);
	    mq_internal_DetermineCoverage(stmt, stmt->WhereClause, qs, select_qs, update_qs, 0);
	    if (stmt->WhereClause->Flags & EXPR_F_CVNODE) stmt->WhereClause = NULL;

	    /** Optimize the "little chunks" **/
	    for(i=0;i<qs->Children.nItems;i++)
	        {
		sub_qs = (pQueryStructure)(qs->Children.Items[i]);
		mq_internal_OptimizeExpr(&(sub_qs->Expr));
		}
	    }

	/** Compile the having expression, if one. **/
	stmt->HavingClause = NULL;
	qs = mq_internal_FindItem(stmt->QTree, MQ_T_HAVINGCLAUSE, NULL);
	if (qs)
	    {
	    qs->Expr = expCompileExpression(qs->RawData.String, this->ObjList, MLX_F_ICASER | MLX_F_FILENAMES, EXPR_CMP_LATEBIND);
	    if (!qs->Expr)
	        {
		mssError(0,"MQ","Error in query's HAVING clause");
		goto error;
		}
	    stmt->HavingClause = qs->Expr;
	    qs->Expr = NULL;
	    if (mq_internal_IsVolatileExpr(stmt->HavingClause))
		stmt->Flags |= MQ_TF_VOLATILE;
	    }

	/** Limit clause? **/
	qs = mq_internal_FindItem(stmt->QTree, MQ_T_LIMITCLAUSE, NULL);
	if (qs)
	    {
	    stmt->LimitStart = qs->IntVals[0];
	    stmt->LimitCnt = qs->IntVals[1];
	    }
	else
	    {
	    stmt->LimitStart = 0;
	    stmt->LimitCnt = 0x7FFFFFFF;
	    }

	/** Ok, got the from, select, and where built.  Now call the mq-drivers **/
	for(i=0;i<MQINF.Drivers.nItems;i++)
	    {
	    qdrv = (pQueryDriver)(MQINF.Drivers.Items[i]);
	    if (qdrv->Analyze(stmt) < 0)
	        {
		goto error;
		}
	    }
	//mq_internal_DumpQEWithExpr(stmt->Tree, 0);
	
	/** Just did a declaration, print, or log? **/
	this->Flags &= ~MQ_F_FIRSTSTATEMENT;
	if (!stmt->Tree && (stmt->Flags & MQ_TF_IMMEDIATE))
	    {
	    mq_internal_CloseStatement(stmt);
	    this->CurStmt = NULL;
	    if (thExcessiveRecursion())
		goto error;
	    else
		return mq_internal_NextStatement(this);
	    }

	/** General failure to parse... **/
	if (!stmt->Tree)
	    {
	    mssError(0,"MQ","Error in SQL statement syntax");
	    goto error;
	    }

	/** Build dependency mask **/
	mq_internal_SetCoverage(stmt, stmt->Tree);
	mq_internal_SetDependencies(stmt, stmt->Tree, NULL);

	/** Query plan diagnostics? **/
	if (stmt->Query->Flags & MQ_F_SHOWPLAN)
	    {
	    mq_internal_DumpQE(stmt->Tree, 0);
	    }

	/** Have the MQ drivers start the query. **/
	if (stmt->Tree->Driver->Start(stmt->Tree, stmt, NULL) < 0)
	    {
	    mssError(0,"MQ","Could not start the query");
	    goto error;
	    }

	/** Query is now "running" **/
	stmt->Flags &= ~MQ_TF_FINISHED;

	/** Issuing a Start can implicitly modify the object list, so
	 ** we save the new copy
	 **/
	/*memcpy(&this->CurObjList, this->ObjList, sizeof(ParamObjects));*/
	this->CntSerial = ++this->CurSerial;

	return 1;

    error:
	if (stmt) mq_internal_FreeStatement(stmt);
	this->CurStmt = NULL;
	return -1;
    }


/*** mqStartQuery - starts a new MultiQuery.  The function of this routine
 *** is similar to the objOpenQuery; but this is called from objMultiQuery,
 *** and is not associated with any given object when it is opened.  Returns
 *** a pointer to a MultiQuery structure.
 ***/
void*
mqStartQuery(pObjSession session, char* query_text, pParamObjects objlist, int flags)
    {
    pMultiQuery this = NULL;
    pObjDataScope scope;
    pObjDataItem item;
    int i;

    	/** Allocate the multiquery structure itself. **/
	this = (pMultiQuery)nmMalloc(sizeof(MultiQuery));
	/*printf("ALLOC %s\n", query_text);*/
	if (!this) return NULL;
	memset(this,0,sizeof(MultiQuery));
	this->CntSerial = 0;
	this->CurSerial = 0;
	this->SessionID = session;
	this->LinkCnt = 1;
	this->ObjList = NULL;
	this->nProvidedObjects = 0;
	this->QueryText = nmSysStrdup(query_text);
	this->RowCnt = 0;
	this->QueryCnt = 0;
	this->YieldMsec = 0;
	this->StartMsec = mtRealTicks() * 1000 / CxGlobals.ClkTck;
	this->Scope = objScopeCreate(session, objlist?objlist->DataScope:NULL);
	if (!this->Scope)
	    goto error;
	if (flags & OBJ_MQ_F_ONESTATEMENT)
	    {
	    this->Flags = MQ_F_ONESTATEMENT; /* multi statements disabled, cannot be enabled */
	    }
	else
	    {
	    this->Flags = MQ_F_MULTISTATEMENT; /* on by default, can be turned on/off */
	    }
	if (flags & OBJ_MQ_F_NOUPDATE)
	    this->Flags |= MQ_F_NOUPDATE;
	if (flags & OBJ_MQ_F_ONEROW)
	    this->Flags |= MQ_F_ONEROW;
	this->Flags |= MQ_F_FIRSTSTATEMENT;

	/** Parse the text of the query, building the syntax structure **/
	this->LexerSession = mlxStringSession(this->QueryText, 
		MLX_F_CCOMM | MLX_F_DASHCOMM | MLX_F_ICASER | MLX_F_FILENAMES | MLX_F_EOF);
	if (!this->LexerSession)
	    {
	    mssError(0,"MQ","Could not begin analysis of query text");
	    goto error;
	    }

	/** Import any externally provided data sources **/
	this->ObjList = expCreateParamList();
	if (objlist)
	    {
	    expCopyList(objlist, this->ObjList, -1);
	    /*expLinkParams(this->ObjList, 0, -1);*/
	    this->nProvidedObjects = this->ObjList->nObjects;
	    }
	this->ObjList->Session = this->SessionID;
	this->ObjList->DataScope = this->Scope;

	/** Import declared objects from enclosing scopes, then the application scope.
	 ** Ignore failure to import (return == -1) due to scope shadowing.
	 **/
	for(scope = this->Scope->Parent; scope; scope = scope->Parent)
	    {
	    for(i=0; i<scope->Items.nItems; i++)
		{
		item = (pObjDataItem)scope->Items.Items[i];
		if (item->Type == OBJ_DI_T_OBJECT)
		    mq_internal_AddDeclaredObject(this, item);
		}
	    }
	scope = objScopeGetAppScope();
	if (scope)
	    {
	    for(i=0; i<scope->Items.nItems; i++)
		{
		item = (pObjDataItem)scope->Items.Items[i];
		if (item->Type == OBJ_DI_T_OBJECT)
		    mq_internal_AddDeclaredObject(this, item);
		}
	    }

	/** Add the __inserted object **/
	if (expLookupParam(this->ObjList, "__inserted", 0) < 0 && expAddParamToList(this->ObjList, "__inserted", NULL, 0) >= 0)
	    this->nProvidedObjects++;
	else
	    this->Flags |= MQ_F_NOINSERTED;

	this->ProvidedObjMask = (1<<(this->nProvidedObjects)) - 1;

	/** Parse one SQL statement **/
	if (mq_internal_NextStatement(this) != 1)
	    goto error;

	return (void*)this;

    error:
	mq_internal_QueryClose(this, NULL);
	return NULL;
    }



/*** The following are OSDriver functions.  The MQ Module implements a part
 *** of the ObjectSystem Driver interface.
 ***/

/*** mqClose - closes a pseudo-object that was open as a result of a fetch
 *** operation on the multiquery object or query.
 ***/
int
mqClose(void* inf_v, pObjTrxTree* oxt)
    {
    pPseudoObject inf = (pPseudoObject)inf_v;
    int n;
    pMultiQuery mq;

    	/** Close the query **/
	n = inf->Stmt->Query->nProvidedObjects;
	mq = inf->Stmt->Query;
	mq_internal_CloseStatement(inf->Stmt);
	mq_internal_QueryClose(mq, oxt);

	/** Release all objects in our param list **/
	/*for(i=n;i<inf->ObjList.nObjects;i++) if (inf->ObjList.Objects[i])
	    {
	    objRequestNotify(obj, mq_internal_UpdateNotify, inf, 0);
	    }*/
	expUnlinkParams(inf->ObjList, n, -1);
	expFreeParamList(inf->ObjList);
	mq_internal_FreeRowValues(inf);

	/** Release the pseudo-object **/
	nmFree(inf, sizeof(PseudoObject));

    return 0;
    }


/*** Return the object id of the IDENTITY object or assumed IDENTITY object
 *** Or, return -1 if not found.
 ***/
int
mq_internal_GetIdentObjId(pPseudoObject p)
    {
    int objid = 0;
    pQueryStructure from_qs;
    int n;

	objid = -1;
	n = p->ObjList->nObjects - p->Stmt->Query->nProvidedObjects;

	/** No objects?  Then no identity object. **/
	if (n == 0)
	    {
	    return -1;
	    }
	else if (n > 1)
	    {
	    from_qs = NULL;
	    while((from_qs = mq_internal_FindItem(p->Stmt->QTree, MQ_T_FROMSOURCE, from_qs)) != NULL)
		{
		if (from_qs->QELinkage && from_qs->QELinkage->SrcIndex >= 0 && (from_qs->Flags & MQ_SF_IDENTITY) && p->ObjList->Objects[from_qs->QELinkage->SrcIndex])
		    {
		    objid = from_qs->QELinkage->SrcIndex;
		    break;
		    }
		}
	    }
	else if (n == 1)
	    {
	    objid = p->Stmt->Query->nProvidedObjects;
	    }

    return objid;
    }


/*** mqDeleteObj - delete an open query result item.  This only
 *** works on queries off of a single source.
 ***/
int
mqDeleteObj(void* inf_v, pObjTrxTree* oxt)
    {
    pPseudoObject inf = (pPseudoObject)inf_v;
    int rval;
    int objid;

	/** Do a 'delete obj' operation on the source object **/
	objid = mq_internal_GetIdentObjId(inf);
	if (objid < 0)
	    {
	    mssError(1,"MQ","Could not delete - the query must have one valid FROM source labled as the query IDENTITY source");
	    return -1;
	    }
	rval = objDeleteObj((pObject)(inf->ObjList->Objects[objid]));
	inf->ObjList->Objects[objid] = NULL;
	if (rval < 0) return rval;
	
    return mqClose(inf_v, oxt);
    }


/*** mq_internal_SnapshotRow() - store the values of a row's aggregate and
 *** window function select items in the row.  Those values live in shared
 *** accumulators that change as the query proceeds, so they are captured
 *** while the row is current.  Other select items are still evaluated on
 *** demand from the row's own object list.
 ***/
int
mq_internal_SnapshotRow(pPseudoObject p)
    {
    pXArray items = &p->Stmt->Tree->AttrCompiledExpr;
    pExpression exp;
    int i;

	for(i=0; i<items->nItems; i++)
	    {
	    exp = (pExpression)items->Items[i];
	    if (!exp || (exp->AggLevel == 0 && !(exp->Flags & EXPR_F_HASWINDOWFN)))
		continue;
	    if (!p->AggValues)
		{
		p->AggValues = (pTObjData*)nmSysMalloc(items->nItems * sizeof(pTObjData));
		if (!p->AggValues)
		    goto error;
		memset(p->AggValues, 0, items->nItems * sizeof(pTObjData));
		p->nAggValues = items->nItems;
		}
	    if (expEvalTree(exp, p->ObjList) < 0)
		goto error;
	    p->AggValues[i] = expExpressionToPtod(exp);
	    if (!p->AggValues[i])
		goto error;
	    }

	return 0;

    error:
	mq_internal_FreeRowValues(p);
	return -1;
    }


/*** mq_internal_FreeRowValues() - release values stored by
 *** mq_internal_SnapshotRow().
 ***/
int
mq_internal_FreeRowValues(pPseudoObject p)
    {
    int i;

	if (p->AggValues)
	    {
	    for(i=0; i<p->nAggValues; i++)
		if (p->AggValues[i])
		    ptodFree(p->AggValues[i]);
	    nmSysFree(p->AggValues);
	    p->AggValues = NULL;
	    p->nAggValues = 0;
	    }

    return 0;
    }


pPseudoObject
mq_internal_CreatePseudoObject(pMultiQuery qy, pObject hl_obj)
    {
    pPseudoObject p;

	/** Allocate the pseudo-object. **/
	p = (pPseudoObject)nmMalloc(sizeof(PseudoObject));
	if (!p) return NULL;
	p->Stmt = qy->CurStmt;
	p->Obj = hl_obj;
	qy->LinkCnt++;
	qy->CurStmt->LinkCnt++;
	p->ObjList = expCreateParamList();
	p->Offset = 0;
	p->AggValues = NULL;
	p->nAggValues = 0;

	/** Record the Counters **/
	p->QueryID = qy->QueryCnt - 1;
	p->RowIDAllQuery = qy->RowCnt;
	p->RowIDThisQuery = qy->CurStmt->UserIterCnt;
	p->RowIDBeforeLimit = qy->CurStmt->IterCnt + 1;

	/** Copy the object list and link to the objects.
	 ** We don't link to objects for the qy->CurObjList since that
	 ** objlist normally shadows QTree->ObjList, except when the
	 ** user skips back to previous objects temporarily and then
	 ** goes and does another fetch.
	 **/
	/*memcpy(&p->ObjList, qy->ObjList, sizeof(ParamObjects));
	memcpy(&qy->CurObjList, qy->ObjList, sizeof(ParamObjects));
	for(i=p->Stmt->Query->nProvidedObjects;i<p->ObjList.nObjects;i++) 
	    {
	    obj = (pObject)(p->ObjList.Objects[i]);
	    if (obj) objLinkTo(obj);
	    }*/
	expCopyList(qy->ObjList, p->ObjList, -1);
	expLinkParams(p->ObjList, p->Stmt->Query->nProvidedObjects, -1);

	p->Serial = qy->CurSerial;

    return p;
    }


int
mq_internal_FreePseudoObject(pPseudoObject p)
    {
    pMultiQuery qy = p->Stmt->Query;

	mq_internal_CloseStatement(p->Stmt); /* unlink */
	/*qy->LinkCnt--;*/
	mq_internal_QueryClose(qy, NULL); /* unlink */

	expUnlinkParams(p->ObjList, qy->nProvidedObjects, -1);
	expFreeParamList(p->ObjList);
	mq_internal_FreeRowValues(p);

	nmFree(p, sizeof(PseudoObject));

    return 0;
    }


/*** return 1 if LIMIT matches, 0 if LIMIT does not match, or -1 if error.
 ***/
int
mq_internal_EvalLimitClause(pQueryStatement stmt, pPseudoObject p)
    {
    return stmt->IterCnt >= stmt->LimitStart && stmt->UserIterCnt < stmt->LimitCnt;
    }


/*** return 1 if HAVING matches, 0 if HAVING does not match, or -1 if error.
 ***/
int
mq_internal_EvalHavingClause(pQueryStatement stmt, pPseudoObject p)
    {
    pPseudoObject our_p = p;
    int rval;
    pParamObjects having_objlist;

	/** No having clause? **/
	if (!stmt->HavingClause)
	    return 1;

	/** Caller does not have a pseudo-object context?  If not,
	 ** just use the current values.
	 **/
	if (!our_p)
	    our_p = mq_internal_CreatePseudoObject(stmt->Query, NULL);

	/** Create our param list for having clause evaluation **/
	having_objlist = expCreateParamList();
	expCopyList(stmt->Query->ObjList, having_objlist, -1);
	having_objlist->Session = stmt->Query->SessionID;
	expAddParamToList(having_objlist, "this", (void*)our_p, EXPR_O_CURRENT | EXPR_O_REPLACE | EXPR_O_PRESERVEPARENT);
	expSetParamFunctions(having_objlist, "this", mqGetAttrType, mqGetAttrValue, mqSetAttrValue);

	/** Do late binding, and evaluate it **/
	/*expModifyParam(having_objlist, "this", (void*)our_p);*/
	expBindExpression(stmt->HavingClause, having_objlist, 0);
	rval = expEvalTree(stmt->HavingClause, having_objlist);

	/** Release the parameter list **/
	expFreeParamList(having_objlist);

	/** Determine our results **/
	if (p != our_p)
	    mq_internal_FreePseudoObject(our_p);
	if (rval < 0)
	    {
	    mssError(1,"MQ","Could not evaluate HAVING clause");
	    return -1;
	    }
	if (stmt->HavingClause->DataType != DATA_T_INTEGER)
	    {
	    mssError(1,"MQ","HAVING clause must evaluate to boolean or integer");
	    return -1;
	    }
	if (!(stmt->HavingClause->Flags & EXPR_F_NULL) && stmt->HavingClause->Integer != 0) 
	    {
	    return 1;
	    }

    return 0;
    }


/*** mq_internal_HandleAssignments - perform SELECT item assignments.
 ***/
int
mq_internal_HandleAssignments(pMultiQuery qy, pPseudoObject p)
    {
    pQueryStructure select_qs, item_qs;
    int i;
    int t;
    ObjData val;
    pObjDataItem found_qdo;
    pStructInf attr;
    int rval;

	/** Find the select items **/
	select_qs = mq_internal_FindItem(qy->CurStmt->QTree, MQ_T_SELECTCLAUSE, NULL);
	if (select_qs)
	    {
	    for(i=0;i<select_qs->Children.nItems;i++)
		{
		item_qs = (pQueryStructure)select_qs->Children.Items[i];
		if (item_qs->Flags & MQ_SF_ASSIGNMENT)
		    {
		    /** Get the type and value **/
		    t = mqGetAttrType(p, item_qs->Presentation, NULL);
		    if (t > 0)
			{
			rval = mqGetAttrValue(p, item_qs->Presentation, t, &val, NULL);
			if (rval >= 0)
			    {
			    /** Got type and value, now find it in the StructInf **/
			    found_qdo = objScopeLookup(qy->Scope, item_qs->Name, OBJ_DI_T_OBJECT, 1);

			    if (found_qdo)
				{
				/** Existing or created attribute? **/
				attr = stLookup((pStructInf)found_qdo->Data, item_qs->Presentation);
				if (!attr && rval == 0)
				    attr = stAddAttr((pStructInf)found_qdo->Data, item_qs->Presentation);

				/** set it or delete it **/
				if (attr && rval == 0)
				    stSetAttrValue(attr, t, &val, 0);
				else if (attr && rval == 1)
				    stRemoveInf(attr);
				}
			    else
				{
				mssError(1, "MQ", "Undeclared object '%s'", item_qs->Name);
				return -1;
				}
			    }
			}
		    }
		}
	    }

    return 0;
    }


/*** mqQueryFetch - retrieves the next item in the query result set.
 ***/
void*
mqQueryFetch(void* qy_v, pObject highlevel_obj, int mode, pObjTrxTree* oxt)
    {
    pPseudoObject p;
    pMultiQuery qy = (pMultiQuery)qy_v;
    int i, rval;
    //pObject obj;

	/** Make sure the cur objlist is correct **/
	/*if (qy->CurSerial != qy->CntSerial)
	    {
	    qy->CurSerial = qy->CntSerial;
	    memcpy(qy->ObjList, &qy->CurObjList, sizeof(ParamObjects));
	    }*/

	if (!qy->CurStmt) return NULL;

	/** Search for results matching the HAVING clause **/
	while(1)
	    {
	    /** We're about to modify the objlist implicitly - bump the
	     ** counter so it doesn't match any existing pseudo-objects.
	     **/
	    qy->CurSerial++;

    	    /** Try to fetch the next record. **/
	    if (qy->CurStmt->UserIterCnt < qy->CurStmt->LimitCnt)
		{
		rval = qy->CurStmt->Tree->Driver->NextItem(qy->CurStmt->Tree, qy->CurStmt);
		/*memcpy(&qy->CurObjList, qy->ObjList, sizeof(ParamObjects));*/
		}
	    else
		{
		rval = 0; /* limit-end of results, don't fetch */
		}
	    qy->CntSerial = qy->CurSerial;

	    if (rval != 1)
	        {
		if (rval == 0)
		    {
		    /** End of results from that statement - go to next statement **/
		    mq_internal_FinishStatement(qy->CurStmt);
		    mq_internal_CloseStatement(qy->CurStmt);
		    qy->CurStmt = NULL;
		    rval = mq_internal_NextStatement(qy);
		    if (rval != 1)
			{
			return NULL;
			}
		    continue;
		    /*rval = qy->CurStmt->Tree->Driver->NextItem(qy->CurStmt->Tree, qy->CurStmt);*/
		    }

		if (rval == -1)
		    {
		    return NULL;
		    }
		/*if (rval != 1)
		    {
		    memcpy(&qy->CurObjList, qy->ObjList, sizeof(ParamObjects));
		    qy->CntSerial = qy->CurSerial;
		    return NULL;
		    }*/
	        }

	    /** Create the pseudo object **/
	    p = mq_internal_CreatePseudoObject(qy, highlevel_obj);
	    if (!p || mq_internal_SnapshotRow(p) < 0)
		{
		if (p)
		    mq_internal_FreePseudoObject(p);
		return NULL;
		}

	    /** Update row serial # **/
	    qy->CntSerial = qy->CurSerial;

	    /** Verify HAVING clause **/
	    rval = mq_internal_EvalHavingClause(qy->CurStmt, p);
	    if (rval == 1)
		{
		/** matched **/
		}
	    else if (rval == -1)
		{
		/** error **/
		mq_internal_FreePseudoObject(p);
		mssError(1,"MQ","Could not evaluate HAVING clause");
		return NULL;
		}
	    else
	        {
		/** no match, go get another row **/
		mq_internal_FreePseudoObject(p);
		p = NULL;
		continue;
		}

	    qy->CurStmt->IterCnt++;

	    /** Apply LIMIT clause **/
	    rval = mq_internal_EvalLimitClause(qy->CurStmt, p);
	    if (rval == 1)
		{
		/** matched **/
		}
	    else if (rval == -1)
		{
		/** error **/
		mq_internal_FreePseudoObject(p);
		mssError(1,"MQ","Could not evaluate LIMIT clause");
		return NULL;
		}
	    else
		{
		/** no match, go get another row **/
		mq_internal_FreePseudoObject(p);
		p = NULL;
		continue;
		}

	    /** Check assignments **/
	    if (qy->CurStmt->Flags & MQ_TF_ONEASSIGN)
		{
		/** Do any needed assignments **/
		if (mq_internal_HandleAssignments(qy, p) < 0)
		    {
		    mq_internal_FreePseudoObject(p);
		    p = NULL;
		    return NULL;
		    }

		/** If all select items are assignments, don't return the row at all,
		 ** but still include it in the LIMIT iteration count.
		 **/
		if (qy->CurStmt->Flags & MQ_TF_ALLASSIGN)
		    {
		    qy->CurStmt->UserIterCnt++;
		    mq_internal_FreePseudoObject(p);
		    p = NULL;
		    continue;
		    }
		}

	    break;
	    }

	/** If we have a pseudo-object, request update-notifies on its parts **/
	if (p)
	    {
	    for(i=qy->nProvidedObjects;i<p->ObjList->nObjects;i++) 
	        {
	        //obj = (pObject)(p->ObjList->Objects[i]);
		/*if (obj) 
		    objRequestNotify(obj, mq_internal_UpdateNotify, p, OBJ_RN_F_ATTRIB);*/
		}
	    }

	qy->RowCnt++;
	qy->CurStmt->UserIterCnt++;

    return (void*)p;
    }


/*** mqQueryCreate - create a new object in the context of a running query;
 *** this requires object creation at one or more underlying levels depending
 *** on the nature of the query's joins and so forth.
 ***/
void*
mqQueryCreate(void* qy_v, pObject new_obj, char* name, int mode, int permission_mask, pObjTrxTree *oxt)
    {
    pPseudoObject p = NULL;
    pMultiQuery qy = (pMultiQuery)qy_v;

	/** For now, we just fail if this involves a join operation. **/
	if (qy->ObjList->nObjects - qy->nProvidedObjects > 1)
	    {
	    mssError(1,"MQ","Bark! QueryCreate() on a multi-source query is not yet supported.");
	    return NULL;
	    }

    // TODO Implement the real return value!
    return (void*)p;
    }


/*** mqQueryClose - closes an open query and dismantles the projection and
 *** join structures in the multiquery query tree.
 ***/
int
mqQueryClose(void* qy_v, pObjTrxTree* oxt)
    {
    pMultiQuery qy = (pMultiQuery)qy_v;

	/** Make sure the cur objlist is correct, otherwise the Finish
	 ** routines in the drivers might close up incorrect objects.
	 **/
	/*if (qy->CurSerial != qy->CntSerial)
	    {
	    qy->CurSerial = qy->CntSerial;
	    memcpy(qy->ObjList, &qy->CurObjList, sizeof(ParamObjects));
	    }*/
	qy->CurSerial = (++qy->CntSerial);

	/** No more results possible after QueryClose(), so we call
	 ** Finish() on the statement.
	 **/
	if (qy->CurStmt)
	    mq_internal_FinishStatement(qy->CurStmt);

	/** Shutdown the query structure **/
	mq_internal_QueryClose(qy, oxt);

    return 0;
    }


/*** mq_internal_QueryClose() - close the query; may be called by
 *** mqQueryClose or by mqClose.
 ***/
int
mq_internal_QueryClose(pMultiQuery qy, pObjTrxTree* oxt)
    {
    int id;

	if (qy == NULL) return 0;

    	/** Check the link cnt **/
	if ((--qy->LinkCnt) > 0) return 0;

	/** Release resources used by the one SQL statement **/
	if (qy->CurStmt)
	    mq_internal_CloseStatement(qy->CurStmt);

	/** Close an __inserted object **/
	if (qy->ObjList && !(qy->Flags & MQ_F_NOINSERTED) && (id = expLookupParam(qy->ObjList, "__inserted", 0)) >= 0)
	    {
	    if (qy->ObjList->Objects[id])
		{
		objClose(qy->ObjList->Objects[id]);
		qy->ObjList->Objects[id] = NULL;
		}
	    }

	/** Release the object list for the main query **/
	if (qy->ObjList)
	    {
	    /*expUnlinkParams(qy->ObjList, 0, -1);*/
	    expFreeParamList(qy->ObjList);
	    }

	/*printf("CLOSE %s\n", qy->QueryText);*/
	if (qy->QueryText)
	    nmSysFree(qy->QueryText);

	if (qy->LexerSession)
	    mlxCloseSession(qy->LexerSession);

	/** Declared objects and collections **/
	if (qy->Scope)
	    objScopeRelease(qy->Scope);

	/** Free the qy itself **/
	nmFree(qy,sizeof(MultiQuery));

    return 0;
    }


/*** mq_internal_PseudoContentSource - find the object whose content a
 *** result row passes through, when the row's objcontent item is a plain
 *** reference to it (see mq_internal_ContentRef).  Returns NULL otherwise.
 ***/
pObject
mq_internal_PseudoContentSource(pPseudoObject p)
    {
    int i;

	if (!(p->Stmt->Flags & MQ_TF_OBJCONTENT))
	    return NULL;
	for(i=0;i<p->Stmt->Tree->AttrNames.nItems;i++)
	    if (!strcmp(p->Stmt->Tree->AttrNames.Items[i], "objcontent"))
		return mq_internal_ContentSource((pExpression)p->Stmt->Tree->AttrCompiledExpr.Items[i], p->ObjList);

    return NULL;
    }


/*** mqInfo - describe a result row.  Content passed through from a plain
 *** objcontent reference is only as seekable as its source.
 ***/
int
mqInfo(void* inf_v, pObjectInfo info)
    {
    pPseudoObject p = (pPseudoObject)inf_v;
    pObject src;
    pObjectInfo src_info;

	src = mq_internal_PseudoContentSource(p);
	if (src && (src_info = objInfo(src)) != NULL)
	    info->Flags |= (src_info->Flags & OBJ_INFO_F_CANT_SEEK);

    return 0;
    }


/*** mqRead - reads from the object.  We do this simply by trying the 
 *** objRead functionality in the objects comprising the query, in order of
 *** specificity (childmost object first; object on many side of a one-to
 *** many relationship first, as determined by the structure of the join
 *** clause).
 ***/
int
mqRead(void* inf_v, char* buffer, int maxcnt, int offset, int flags, pObjTrxTree* oxt)
    {
    pPseudoObject p = (pPseudoObject)inf_v;
    int objid;
    char* content;
    int n;
    pObject src;

	/** If an "objcontent" attribute is explicitly SELECTed... **/
	if (p->Stmt->Flags & MQ_TF_OBJCONTENT)
	    {
	    /** Pass a plain content reference straight through to its object **/
	    src = mq_internal_PseudoContentSource(p);
	    if (src)
		return objRead(src, buffer, maxcnt, offset, flags);

	    /** "Read" the content from an attribute **/
	    if (mqGetAttrValue(inf_v, "objcontent", DATA_T_STRING, POD(&content), NULL) == 0)
		{
		if (flags & OBJ_U_SEEK)
		    p->Offset = offset;
		if (strlen(content) <= p->Offset)
		    {
		    n = 0;
		    }
		else
		    {
		    n = strlen(content) - p->Offset;
		    }
		if (n > maxcnt)
		    n = maxcnt;
		memcpy(buffer, content + p->Offset, n);
		p->Offset += n;
		return n;
		}
	    else
		{
		return -1;
		}
	    }
	
	/** Read the content from a FROM source **/
	objid = mq_internal_GetIdentObjId(p);
	if (objid < 0)
	    {
	    mssError(1,"MQ","Could not read - the query must have one valid FROM source labled as the query IDENTITY source");
	    return -1;
	    }
	if (!p->ObjList->Objects[objid])
	    {
	    /** Underlying object isn't currently valid **/
	    mssError(1,"MQ","Could not read - underlying data source not available");
	    return -1;
	    }

    return objRead((pObject)(p->ObjList->Objects[objid]), buffer, maxcnt, offset, flags);
    }


/*** mqWrite - writes to the pseudo-object.  Works like the above, except that
 *** the query must explicitly allow FOR UPDATE.
 ***/
int
mqWrite(void* inf_v, char* buffer, int cnt, int offset, int flags, pObjTrxTree* oxt)
    {
    pPseudoObject p = (pPseudoObject)inf_v;
    int objid;

	objid = mq_internal_GetIdentObjId(p);
	if (objid < 0)
	    {
	    mssError(1,"MQ","Could not write - the query must have one valid FROM source labled as the query IDENTITY source");
	    return -1;
	    }
	if (!p->ObjList->Objects[objid])
	    {
	    /** Object isn't currently valid - return empty. **/
	    mssError(1,"MQ","Could not write - underlying data source not available");
	    return -1;
	    }

    return objWrite((pObject)(p->ObjList->Objects[objid]), buffer, cnt, offset, flags);
    }


/*** mqGetAttrType - retrieves the data type of an attribute.  Returns DATA_T_xxx
 *** values (from obj.h).
 ***/
int
mqGetAttrType(void* inf_v, char* attrname, pObjTrxTree* oxt)
    {
    pPseudoObject p = (pPseudoObject)inf_v;
    int id=-1,i,dt;
    int any_dt;

    	/** Request for ls__rowid? **/
	if (!strcmp(attrname,"ls__rowid") || !strcmp(attrname,"cx__rowid") ||
	    !strcmp(attrname,"cx__queryid") || !strcmp(attrname,"cx__rowid_one_query") ||
	    !strcmp(attrname,"cx__rowid_before_limit")) return DATA_T_INTEGER;

    	/** Check to see whether we're on current object. **/
	/*mq_internal_CkSetObjList(p->Stmt->Query, p);*/

	/** Figure out which attribute... **/
	for(i=0;i<p->Stmt->Tree->AttrNames.nItems;i++)
	    {
	    if (!strcmp(attrname,p->Stmt->Tree->AttrNames.Items[i]))
	        {
		id = i;
		break;
		}
	    }

	/** If select *, then loop through FROM objects **/
	any_dt = 0;
	if (id == -1 && (p->Stmt->Flags & MQ_TF_ASTERISK))
	    {
	    for(i=p->Stmt->Query->nProvidedObjects;i<p->ObjList->nObjects;i++)
		{
		if (p->ObjList->Objects[i])
		    {
		    dt = objGetAttrType(p->ObjList->Objects[i], attrname);
		    if (dt > 0)
			return dt;

		    /** source doesn't know the attribute, but might accept
		     ** a setattr on it?
		     **/
		    if (dt == DATA_T_UNAVAILABLE)
			any_dt = 1;
		    }
		}
	    }

	/** Didn't find it? **/
	if (id == -1) 
	    {
	    /** Return 'unavailable' if a source indicated that it might
	     ** accept a new/non-null attribute.
	     **/
	    if (any_dt)
		return DATA_T_UNAVAILABLE;

	    if (!strcmp(attrname,"name") || !strcmp(attrname,"inner_type") || !strcmp(attrname, "outer_type") || !strcmp(attrname, "annotation"))
	        return -1;
	    mssError(1,"MQ","Unknown attribute '%s' for multiquery result set", attrname);
	    return -1;
	    }

	/** Stored value from when the row was current? **/
	if (id < p->nAggValues && p->AggValues[id])
	    return p->AggValues[id]->DataType;

	/** Evaluate the expression to get the data type **/
	if (expEvalTree((pExpression)p->Stmt->Tree->AttrCompiledExpr.Items[id],p->ObjList) < 0)
	    return -1;
	dt = ((pExpression)p->Stmt->Tree->AttrCompiledExpr.Items[id])->DataType;

    return dt;
    }


/*** mqGetAttrValue - retrieves the value of an attribute.  See the object system
 *** documentation on the appropriate pointer types for *value.
 ***
 *** Returns: -1 on error, 0 on success, and 1 if successful but value was NULL.
 ***/
int
mqGetAttrValue(void* inf_v, char* attrname, int datatype, void* value, pObjTrxTree* oxt)
    {
    pPseudoObject p = (pPseudoObject)inf_v;
    int id=-1,i, rval;
    pExpression exp;
    pQueryStructure from_qs;
    pTObjData ptod;

    	/** Request for row id? **/
	if (!strcmp(attrname,"ls__rowid") || !strcmp(attrname,"cx__rowid") ||
	    !strcmp(attrname,"cx__queryid") || !strcmp(attrname,"cx__rowid_one_query") ||
	    !strcmp(attrname,"cx__rowid_before_limit"))
	    {
	    if (datatype != DATA_T_INTEGER)
		{
		mssError(1,"MQ","Type mismatch getting attribute '%s' (should be integer)", attrname);
		return -1;
		}
	    if (!strcmp(attrname,"ls__rowid"))
		*((int*)value) = p->Serial;
	    else if (!strcmp(attrname,"cx__rowid"))
		*((int*)value) = p->RowIDAllQuery;
	    else if (!strcmp(attrname,"cx__queryid"))
		*((int*)value) = p->QueryID;
	    else if (!strcmp(attrname,"cx__rowid_one_query"))
		*((int*)value) = p->RowIDThisQuery;
	    else if (!strcmp(attrname,"cx__rowid_before_limit"))
		*((int*)value) = p->RowIDBeforeLimit;
	    return 0;
	    }

    	/** Check to see whether we're on current object. **/
	/*mq_internal_CkSetObjList(p->Stmt->Query, p);*/

	/** Figure out which attribute... **/
	for(i=0;i<p->Stmt->Tree->AttrNames.nItems;i++)
	    {
	    if (!strcmp(attrname,p->Stmt->Tree->AttrNames.Items[i]))
	        {
		id = i;
		break;
		}
	    }

	/** If select *, then loop through FROM objects **/
	if (id == -1 && (p->Stmt->Flags & MQ_TF_ASTERISK))
	    {
	    for(i=p->Stmt->Query->nProvidedObjects;i<p->ObjList->nObjects;i++)
		{
		if (p->ObjList->Objects[i])
		    {
		    rval = objGetAttrValue(p->ObjList->Objects[i], attrname, datatype, value);
		    if (rval >= 0)
			return rval;
		    }
		}
	    }
	    
	if (id == -1)
	    {
	    /** Suppress the error message on certain attrs **/
	    if (!strcmp(attrname,"name") || !strcmp(attrname,"inner_type") || !strcmp(attrname, "outer_type") || !strcmp(attrname, "annotation"))
		{
		/** for 'system' attrs, try to find 'identity' source **/
		from_qs = NULL;
		i = -1;
		while((from_qs = mq_internal_FindItem(p->Stmt->QTree, MQ_T_FROMSOURCE, from_qs)) != NULL)
		    {
		    if (from_qs->QELinkage && from_qs->QELinkage->SrcIndex >= 0 && (from_qs->Flags & MQ_SF_IDENTITY) && p->ObjList->Objects[from_qs->QELinkage->SrcIndex])
			{
			i = from_qs->QELinkage->SrcIndex;
			break;
			}
		    }
	        if (i == -1) return -1;
		rval = objGetAttrValue(p->ObjList->Objects[i], attrname, datatype, value);
		return rval;
		}
	    else
		{
		mssError(1,"MQ","Unknown attribute '%s' for multiquery result set", attrname);
		return -1;
		}
	    }

	/** Stored value from when the row was current? **/
	if (id < p->nAggValues && p->AggValues[id])
	    {
	    ptod = p->AggValues[id];
	    if (ptod->Flags & DATA_TF_NULL)
		return 1;
	    if (ptod->DataType != datatype)
		{
		mssError(1,"MQ","Type mismatch getting attribute '%s' [requested=%s, actual=%s]", 
			attrname,obj_type_names[datatype],obj_type_names[ptod->DataType]);
		return -1;
		}
	    objCopyData(&(ptod->Data), (pObjData)value, datatype);
	    return 0;
	    }

	/** Evaluate the expression to get the value **/
	exp = (pExpression)p->Stmt->Tree->AttrCompiledExpr.Items[id];
	if (expEvalTree(exp,p->ObjList) < 0) return 1;
	if (exp->Flags & EXPR_F_NULL) return 1;
	if (exp->DataType != datatype)
	    {
	    mssError(1,"MQ","Type mismatch getting attribute '%s' [requested=%s, actual=%s]", 
		    attrname,obj_type_names[datatype],obj_type_names[exp->DataType]);
	    return -1;
	    }
	switch(exp->DataType)
	    {
	    case DATA_T_INTEGER: *(int*)value = exp->Integer; break;
	    case DATA_T_STRING: *(char**)value = exp->String; break;
	    case DATA_T_DOUBLE: *(double*)value = exp->Types.Double; break;
	    case DATA_T_MONEY: *(pMoneyType*)value = &(exp->Types.Money); break;
	    case DATA_T_DATETIME: *(pDateTime*)value = &(exp->Types.Date); break;
	    case DATA_T_BINARY:
		((pBinary)value)->Data = (unsigned char*)exp->String;
		((pBinary)value)->Size = exp->Size;
		break;
	    default:
		mssError(1,"MQ","Unsupported data type for attribute '%s' [%s]", 
			attrname, obj_type_names[datatype]);
		return -1;
	    }

    return 0;
    }


/*** mq_internal_QEGetNextAttr - get the next attribute available from the
 *** query exec tree element.  Uses two externals - attrid and astobjid - to
 *** track iteration state.  If astobjid == -1 on return, then the attribute
 *** is internal, otherwise it is via "select *" and iterated from the given
 *** astobjid object.
 ***/
char*
mq_internal_QEGetNextAttr(pMultiQuery mq, pQueryElement qe, pParamObjects objlist, int* attrid, int* astobjid)
    {
    char* attrname = NULL;
    int i;

    	/** Look for the next attribute... **/
	while(!attrname)
	    {
	    if (*astobjid > -1)
		{
		/** Working with a SELECT * **/
		if (!objlist->Objects[*astobjid] || !(attrname = objGetNextAttr(objlist->Objects[*astobjid])))
		    {
		    /** End of source or source unavailable; advance to the next source **/
		    (*astobjid)++;
		    if (*astobjid >= objlist->nObjects)
			{
			/** End of SELECT *, move to next attribute in list **/
			*astobjid = -1;
			(*attrid)++;
			}
		    else
			{
			/** Start the next source **/
			if (objlist->Objects[*astobjid])
			    attrname = objGetFirstAttr(objlist->Objects[*astobjid]);
			}
		    }
		}
	    else
		{
		(*attrid)++;
		}

	    /** End of attribute list? **/
	    if (*attrid >= qe->AttrNames.nItems)
		return NULL;

	    /** Use attribute from list if not doing SELECT * **/
	    if (*astobjid == -1)
		{
		attrname = qe->AttrNames.Items[*attrid];
		if (!strcmp(attrname, "*"))
		    {
		    /** Doing a SELECT *, start the first source now **/
		    attrname = NULL;
		    *astobjid = mq->nProvidedObjects;
		    if (*astobjid < objlist->nObjects && objlist->Objects[*astobjid])
			attrname = objGetFirstAttr(objlist->Objects[*astobjid]);
		    }
		}

	    /** Exclude SELECT * items if explicitly named in attr list **/
	    if (attrname && *astobjid > -1)
		{
		for(i=0; i<qe->AttrNames.nItems; i++)
		    {
		    if (!strcmp(attrname, qe->AttrNames.Items[i]))
			{
			attrname = NULL;
			break;
			}
		    }
		}
	    }

    return attrname;
    }


/*** mqGetNextAttr - returns the name of the _next_ attribute.  This function, and
 *** the previous one, both return NULL if there are no (more) attributes.
 ***/
char*
mqGetNextAttr(void* inf_v, pObjTrxTree* oxt)
    {
    pPseudoObject p = (pPseudoObject)inf_v;

    	/** Check to see whether we're on current object. **/
	/*mq_internal_CkSetObjList(p->Stmt->Query, p);*/

    return mq_internal_QEGetNextAttr(p->Stmt->Query, p->Stmt->Tree, p->ObjList, &p->AttrID, &p->AstObjID);
    }


/*** mqGetFirstAttr - returns the name of the first attribute in the multiquery
 *** result set, and preparse mqGetNextAttr to return subsequent attributes.
 ***/
char*
mqGetFirstAttr(void* inf_v, pObjTrxTree* oxt)
    {
    pPseudoObject p = (pPseudoObject)inf_v;

    	/** Set attr id, and return next attr **/
	p->AstObjID = -1;
	p->AttrID = -1;

    return mqGetNextAttr(inf_v, oxt);
    }


/*** mqSetAttrValue - sets the value of an attribute.  In order for this to work,
 *** the query must have been opened FOR UPDATE.
 ***/
int
mqSetAttrValue(void* inf_v, char* attrname, int datatype, pObjData value, pObjTrxTree* oxt)
    {
    pPseudoObject p = (pPseudoObject)inf_v;
    int i, id, rval, dt;
    pExpression exp;

    	/** Check to see whether we're on current object. **/
	/*mq_internal_CkSetObjList(p->Stmt->Query, p);*/

	/** Updates not permitted? **/
	if (p->Stmt->Query->Flags & MQ_F_NOUPDATE)
	    {
	    mssError(1,"MQ","setattr '%s' disallowed because data changes are forbidden", attrname);
	    return -1;
	    }

	/** Figure out which attribute needs updating... **/
	id = -1;
	for(i=0;i<p->Stmt->Tree->AttrNames.nItems;i++)
	    {
	    if (!strcmp(attrname,p->Stmt->Tree->AttrNames.Items[i]))
	        {
		id = i;
		break;
		}
	    }

	/** If select *, then loop through FROM objects **/
	if (id == -1 && (p->Stmt->Flags & MQ_TF_ASTERISK))
	    {
	    for(i=p->Stmt->Query->nProvidedObjects;i<p->ObjList->nObjects;i++)
		{
		if (p->ObjList->Objects[i])
		    {
		    dt = objGetAttrType(p->ObjList->Objects[i], attrname);
		    if (dt >= 0)
			{
			rval = objSetAttrValue(p->ObjList->Objects[i], attrname, datatype, value);
			return rval;
			}
		    }
		}
	    }
	    
	if (id == -1)
	    {
	    mssError(1,"MQ","setattr: unknown attribute '%s' for multiquery result set", attrname);
	    return -1;
	    }

	/** Evaluate the expr first to find the data type.  This isn't
	 ** ideal, but it'll work for now.
	 **/
	exp = (pExpression)p->Stmt->Tree->AttrCompiledExpr.Items[id];
	if (expEvalTree(exp,p->ObjList) < 0) return -1;
	if (exp->DataType == DATA_T_UNAVAILABLE) return -1;

	/** Verify that the types match. **/
	if (exp->DataType != datatype)
	    {
	    mssError(1,"MQ","Type mismatch setting attribute '%s' [requested=%s, actual=%s]", 
		    attrname,obj_type_names[datatype],obj_type_names[exp->DataType]);
	    return -1;
	    }

	/** Set the expression result to the given value. **/
	if (value)
	    {
	    exp->Flags &= ~(EXPR_F_NULL);
	    switch(exp->DataType)
		{
		case DATA_T_INTEGER: 
		    exp->Integer = value->Integer; 
		    break;
		case DATA_T_STRING: 
		    if (exp->Alloc && exp->String)
			{
			nmSysFree(exp->String);
			exp->Alloc = 0;
			}
		    if (strlen(value->String) > 63)
			{
			exp->Alloc = 1;
			exp->String = nmSysMalloc(strlen(value->String)+1);
			}
		    else
			{
			exp->String = exp->Types.StringBuf;
			}
		    strcpy(exp->String, value->String);
		    break;
		case DATA_T_DOUBLE: 
		    exp->Types.Double = value->Double; 
		    break;
		case DATA_T_MONEY: 
		    memcpy(&(exp->Types.Money), value->Money, sizeof(MoneyType));
		    break;
		case DATA_T_DATETIME: 
		    memcpy(&(exp->Types.Date), value->DateTime, sizeof(DateTime));
		    break;
		}
	    }
	else
	    {
	    exp->Flags |= EXPR_F_NULL;
	    }

	/** Evaluate the expression in reverse to set the value!! **/
	if (expReverseEvalTree(exp, p->ObjList) < 0) return -1;

    return 0;
    }


/*** mqAddAttr - does NOT work for multiqueries.  Return 'bad user'.  Sigh.
 ***/
int
mqAddAttr(void* inf_v, char* attrname, int type, void* value, pObjTrxTree* oxt)
    {
    /*pPseudoObject p = (pPseudoObject)inf_v;*/
    return -1; /* not yet impl. */
    }


/*** mqOpenAttr - does NOT work for multiqueries.  Maybe someday.  Return failed.
 ***/
void*
mqOpenAttr(void* inf_v, char* attrname, int mode, pObjTrxTree* oxt)
    {
    /*pPseudoObject p = (pPseudoObject)inf_v;*/
    return NULL; /* not yet impl. */
    }


/*** mqGetFirstMethod - returns the first method associated with this object.
 *** This function will attempt to try to access methods available on the underlying
 *** objects, and will return the first one it finds.
 ***/
char*
mqGetFirstMethod(void* inf_v, pObjTrxTree* oxt)
    {
    /*pPseudoObject p = (pPseudoObject)inf_v;*/
    return NULL; /* not yet impl. */
    }


/*** mqGetNextMethod - returns the _next_ method associated with this object.
 *** This function will do like the above one, and look at underlying objects.
 ***/
char*
mqGetNextMethod(void* inf_v, pObjTrxTree* oxt)
    {
    /*pPseudoObject p = (pPseudoObject)inf_v;*/
    return NULL; /* not yet impl. */
    }


/*** mqExecuteMethod - executes a given method.  This function will attempt to
 *** locate the method in the underlying objects, and execute it there.  The
 *** query must be opened FOR UPDATE for this to work.
 ***/
int
mqExecuteMethod(void* inf_v, char* methodname, void* param, pObjTrxTree* oxt)
    {
    /*pPseudoObject p = (pPseudoObject)inf_v;*/
    return -1; /* not yet impl. */
    }


/*** mqCommit - commit changes.  Basically, run 'commit' on all underlying
 *** objects for the query.
 ***/
int
mqCommit(void* inf_v, pObjTrxTree* oxt)
    {
    pPseudoObject p = (pPseudoObject)inf_v;
    int i;

    	/** Check to see whether we're on current object. **/
	/*mq_internal_CkSetObjList(p->Stmt->Query, p);*/

	/** Commit each underlying object **/
	//objCommit(p->Stmt->Query->SessionID);
	for(i=p->Stmt->Query->nProvidedObjects; i<p->ObjList->nObjects; i++)
	    {
	    if (p->ObjList->Objects[i])
		objCommitObject(p->ObjList->Objects[i]);
	    }

    return 0;
    }


/*** The following are administrative functions -- that is, they are used to
 *** setup/initialize/maintain the multiquery system.
 ***/


/*** mqRegisterQueryDriver - registers a query driver with this system.  A
 *** query driver may handle such things as a join, union, or projection, and
 *** has a precedence to control the order in which the drivers get chances to
 *** evaluate the SELECT query and arrange themselves.
 ***/
int
mqRegisterQueryDriver(pQueryDriver drv)
    {

    	/** Add the thing to the global XArray. **/
	xaAddItemSortedInt32(&MQINF.Drivers, (void*)drv, offsetof(QueryDriver, Precedence));

    return 0;
    }

/*** mqPresentationHints
 ***/
pObjPresentationHints
mqPresentationHints(void* inf_v, char* attrname, pObjTrxTree* otx)
    {
    pPseudoObject p = (pPseudoObject)inf_v;
    pObjPresentationHints ph;
    pObject obj;
    int i, id, objid;
    pExpression e;

    	/** Request for ls__rowid? **/
	if (!strcmp(attrname,"ls__rowid")) return NULL;

    	/** Check to see whether we're on current object. **/
	/*mq_internal_CkSetObjList(p->Stmt->Query, p);*/

	/** Figure out which attribute... **/
	id = -1;
	for(i=0;i<p->Stmt->Tree->AttrNames.nItems;i++)
	    {
	    if (!strcmp(attrname,p->Stmt->Tree->AttrNames.Items[i]))
	        {
		id = i;
		break;
		}
	    }

	/** If select *, then loop through FROM objects **/
	if (id == -1 && (p->Stmt->Flags & MQ_TF_ASTERISK))
	    {
	    for(i=p->Stmt->Query->nProvidedObjects;i<p->ObjList->nObjects;i++)
		{
		if (p->ObjList->Objects[i])
		    {
		    ph = objPresentationHints(p->ObjList->Objects[i], attrname);
		    if (ph)
			return ph;
		    }
		}
	    }
	    
	if (id == -1) 
	    {
	    if (!strcmp(attrname,"name") || !strcmp(attrname,"inner_type") || !strcmp(attrname, "outer_type") || !strcmp(attrname, "annotation"))
	        return NULL;
	    mssError(1,"MQ","Unknown attribute '%s' for multiquery result set", attrname);
	    return NULL;
	    }

	/** Can we figure out what object this expression is referencing? **/
	p->ObjList->Session = p->Stmt->Query->SessionID;
	e = (pExpression)p->Stmt->Tree->AttrCompiledExpr.Items[id];
	if (e->NodeType == EXPR_N_PROPERTY || e->NodeType == EXPR_N_OBJECT)
	    {
	    objid = expObjID(e,p->ObjList);
	    if (objid >= 0)
		{
		obj = p->ObjList->Objects[objid];
		if (obj && p->ObjList->GetTypeFn[objid] == objGetAttrType)
		    {
		    ph = objPresentationHints(obj, attrname);
		    return ph;
		    }
		}
	    }

    return NULL;
    }


/*** mqGetQueryIdentityPath() - return the pathname to the identity source
 *** in the currently active statement.
 ***/
int
mqGetQueryIdentityPath(void* qy_v, char* pathbuf, int maxlen)
    {
    pMultiQuery qy = (pMultiQuery)qy_v;
    pQueryStructure from_qs, identity_qs;
    int n_sources;

	/** No current statement? **/
	if (!qy->CurStmt)
	    {
	    mssError(1,"MQ","Cannot determine identity path: no statement active");
	    return -1;
	    }

	/** Search for the IDENTITY source **/
	identity_qs = from_qs = NULL;
	n_sources = 0;
	while((from_qs = mq_internal_FindItem(qy->CurStmt->QTree, MQ_T_FROMSOURCE, from_qs)) != NULL)
	    {
	    n_sources++;
	    identity_qs = from_qs;
	    if (from_qs->Flags & MQ_SF_IDENTITY)
		break;
	    }

	/** Not found? **/
	if (!identity_qs || (n_sources != 1 && !(identity_qs->Flags & MQ_SF_IDENTITY)))
	    {
	    mssError(1,"MQ","Cannot determine identity path: no identity FROM source");
	    return -1;
	    }

	/** Copy it **/
	strtcpy(pathbuf, identity_qs->Source, maxlen);

    return 0;
    }


/*** mq_internal_FindCollection() - find a collection by name in the query's
 *** scope, its enclosing scopes (such as .qy collection parameters or an outer
 *** query), and then the application scope.  Returns the data item, or NULL.
 ***/
pObjDataItem
mq_internal_FindCollection(pMultiQuery mq, char* collection)
    {
    return objScopeLookup(mq->Scope, collection, OBJ_DI_T_COLLECTION, 1);
    }


/*** mq_internal_OpenCollection() - open a collection's data: the temporary
 *** collection, or for a path-bound collection, the path as a directory.
 ***/
pObject
mq_internal_OpenCollection(pMultiQuery mq, pObjDataItem item, int mode)
    {

	if (item->Flags & OBJ_DI_F_PATH)
	    return objOpen(mq->SessionID, item->Path, mode, 0600, "system/directory");

    return objOpenTempObject(mq->SessionID, item->TempObj, mode);
    }

/*** mqRedirectPrint - redirect the output of the print command to a file.
 *** To redirect back to stdout, pass NULL for the file pointer
 ***/
void
mqRedirectPrint(pFile outfile)
    {
	MQINF.Output = outfile;
    }

/*** mqInfo - object information for a result set row.  A row from a
 *** statement whose results could differ if run again is marked volatile.
 ***/
int
mqInfo(void* inf_v, pObjectInfo info)
    {
    pPseudoObject p = (pPseudoObject)inf_v;

	if (p->Stmt->Flags & MQ_TF_VOLATILE)
	    info->Flags |= OBJ_INFO_F_VOLATILE;

    return 0;
    }


/*** mqInitialize - initialize the multiquery module and link in with the
 *** objectsystem management layer, registering as the multiquery module.
 ***/
int
mqInitialize()
    {
    pObjDriver drv;

    	/** Initialize globals **/
	xaInit(&MQINF.Drivers,16);
	MQINF.Output = NULL;

    	/** Allocate the driver structure **/
	drv = (pObjDriver)nmMalloc(sizeof(ObjDriver));
	if (!drv) return -1;
	memset(drv,0,sizeof(ObjDriver));

	/** Fill in the driver structure, as best we can. **/
	drv->Capabilities = OBJDRV_C_ISMULTIQUERY;
	xaInit(&drv->RootContentTypes,16);
	strcpy(drv->Name, "MQ - ObjectSystem MultiQuery Module");
	drv->Open = NULL;
	drv->Close = mqClose;
	drv->Create = NULL;
	drv->Delete = NULL;
	drv->DeleteObj = mqDeleteObj;
	drv->OpenQuery = mqStartQuery;
	drv->QueryDelete = NULL;
	drv->QueryFetch = mqQueryFetch;
	drv->QueryCreate = mqQueryCreate;
	drv->QueryClose = mqQueryClose;
	drv->Read = mqRead;
	drv->Write = mqWrite;
	drv->Info = mqInfo;
	drv->GetAttrType = mqGetAttrType;
	drv->GetAttrValue = mqGetAttrValue;
	drv->GetFirstAttr = mqGetFirstAttr;
	drv->GetNextAttr = mqGetNextAttr;
	drv->SetAttrValue = mqSetAttrValue;
	drv->AddAttr = mqAddAttr;
	drv->OpenAttr = mqOpenAttr;
	drv->GetFirstMethod = mqGetFirstMethod;
	drv->GetNextMethod = mqGetNextMethod;
	drv->ExecuteMethod = mqExecuteMethod;
	drv->PresentationHints = mqPresentationHints;
	drv->Commit = mqCommit;
	drv->GetQueryIdentityPath = mqGetQueryIdentityPath;
	drv->Info = mqInfo;

	nmRegister(sizeof(QueryElement),"QueryElement");
	nmRegister(sizeof(QueryStructure),"QueryStructure");
	nmRegister(sizeof(MultiQuery),"MultiQuery");
	nmRegister(sizeof(QueryDriver),"QueryDriver");
	nmRegister(sizeof(PseudoObject),"PseudoObject");
	nmRegister(sizeof(Expression),"Expression");
	nmRegister(sizeof(ExpControl),"ExpControl");
	nmRegister(sizeof(ParamObjects),"ParamObjects");

	/** Register the module with the OSML. **/
	if (objRegisterDriver(drv) < 0) return -1;

    return 0;
    }
