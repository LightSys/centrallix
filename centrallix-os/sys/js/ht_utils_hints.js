// Copyright (C) 1998-2026 LightSys Technology Services, Inc.
//
// You may use these files and this library under the terms of the
// GNU Lesser General Public License, Version 2.1, contained in the
// included file "COPYING" or http://www.gnu.org/licenses/lgpl.txt.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU Lesser General Public License for more details.
//
// ht_utils_hints.js - serialized presentation hints parsing
//

// cx_hints_style - style information for hints
// Keep in sync with obj.h in main distribution.
const cx_hints_style =
    {
    none:          0,
    bitmask:       1 <<  0,
    list:          1 <<  1,
    buttons:       1 <<  2,
    notnull:       1 <<  3,
    strnull:       1 <<  4,
    grouped:       1 <<  5,
    readonly:      1 <<  6,
    hidden:        1 <<  7,
    password:      1 <<  8,
    multiline:     1 <<  9,
    highlight:     1 << 10,
    lowercase:     1 << 11,
    uppercase:     1 << 12,
    tabpage:       1 << 13,
    sepwindow:     1 << 14,
    alwaysdef:     1 << 15,
    createonly:    1 << 16,
    multiselect:   1 << 17,
    key:           1 << 18,
    applyonchange: 1 << 19,
    };

// cx_set_hints() - initializes hints information for a given
// form field.  'context' preserves the namespace where hints
// expressions were authored when hints are applied in components.
function cx_set_hints(element, hstr, hinttype, applydef, context)
    {
    if (!element.cx_hints) element.cx_hints = {};
    if (element.cx_hints.hstr == hstr) 
	{
	if (!element.cx_hints['all'])
	    element.cx_hints['all'] = cx_parse_hints('');
	return;
	}
    if (!context) context = wgtrGetRoot(element);
    element.cx_hints[hinttype] = cx_parse_hints(hstr);
    element.cx_hints[hinttype].Context = context;
    cx_update_hints(element, hinttype, applydef);
    }


// cx_update_hints() - remerges an element's hints after its 'hinttype'
// hints change, and passes them on to cx_hints_applyto.
function cx_update_hints(element, hinttype, applydef)
    {
    var old_default = null;
    if (element.cx_hints && element.cx_hints['all']) old_default = element.cx_hints['all'].DefaultExpr;
    cx_merge_hints(element);
    if (element.hintschanged) element.hintschanged(hinttype);
    if (element.cx_hints_applyto)
	cx_copy_hints(element, element.cx_hints_applyto, applydef);
    if (element.form && element.form.mode == 'New' && applydef && old_default != element.cx_hints['all'].DefaultExpr)
	cx_hints_startnew(element);
    }


// cx_copy_hints() - applies a component instance's hints (src) to the
// widget inside the component (dst) as its 'instance' hints, which take
// priority over dst's own 'app' hints.
function cx_copy_hints(src, dst, applydef)
    {
    if (src.cx_hints)
	{
	if (!dst.cx_hints) dst.cx_hints = {};
	dst.cx_hints['instance'] = cx_merge_two_hints(src.cx_hints['instance'], src.cx_hints['app']);
	cx_update_hints(dst, 'instance', applydef);
	}
    }


// cx_merge_hint_integer_min() - takes the minimum value of the two given
// integers and uses that.
function cx_merge_hint_integer_min(i1,i2)
    {
    if (i1 == null) return i2;
    if (i2 == null) return i1;
    if (i1 < i2) return i1;
    return i2;
    }

// cx_merge_hint_bitmask() - takes the bitwise OR of the two given
// integers.  b1 and b2 are the actual values, bm1 and bm2 specify
// which bits are valid in b1 and b2.  b1/bm1 settings take priority.
function cx_merge_hint_bitmask(b1, bm1, b2, bm2)
    {
    if (b1 == null) return b2;
    if (b2 == null) return b1;
    return (b2 & ~bm1) | b1;
    }

// cx_merge_hint_string() - if both strings are set, goes with the
// first one given.
function cx_merge_hint_string(s1, s2)
    {
    if (s1 == null) return s2;
    return s1;
    }

// cx_AND() - returns the logical AND of the two truth values
function cx_AND(v1, v2)
    {
    return v1 && v2;
    }

// cx_MIN() - returns the lower of the two values, or whichever one is set.
function cx_MIN(v1, v2)
    {
    if (v1 == null) return v2;
    if (v2 == null) return v1;
    return (v1 < v2)?v1:v2;
    }

// cx_MAX() - returns the higher of the two values, or whichever one is set.
function cx_MAX(v1, v2)
    {
    if (v1 == null) return v2;
    if (v2 == null) return v1;
    return (v1 > v2)?v1:v2;
    }

// Compiled expressions, keyed by expression text.  Created without any
// prototype (unlike {}) so keys like "toString" cannot match an inherited
// property.
let cx_hints_compiled = Object.create(null);
let cx_hints_compiled_cnt = 0;
const cx_hints_compiled_max = 256;

// cx_hints_compile() - build a function that evaluates expression text.  It
// takes the scope widget names resolve in (_context) and the object property
// names belong to (_this).  The cache is emptied when full.
function cx_hints_compile(expr)
    {
	// Check for cache entry.
	if (!cx_hints_compiled[expr])
	    { // Cache miss.
	    if (cx_hints_compiled_cnt >= cx_hints_compiled_max)
		{
		// Cache too large, drop it first.
		cx_hints_compiled = Object.create(null);
		cx_hints_compiled_cnt = 0;
		}

	    // Compile and cache the expression.
	    cx_hints_compiled[expr] = new Function('_context', '_this', 'return (' + expr + ');');
	    cx_hints_compiled_cnt++;
	    }

    return cx_hints_compiled[expr];
    }

// cx_eval_in_scope() - evaluate expression text with 'new_scope' (a namespace,
// its identifier, or a widget node) as its scope and 'new_this' as the object
// to which property names belong.
// Can be written into expressions to give specific parts their own scope.
function cx_eval_in_scope(new_scope, new_this, expr)
    {
    if (!expr) return null;
    return cx_hints_compile(expr)(new_scope, new_this);
    }

// cx_hints_scope_id() - get the namespace identifier for a scope given as an
// identifier, a namespace, or a widget node.  Null if there is none.
function cx_hints_scope_id(scope)
    {
    if (!scope) return null;
    if (typeof scope == 'string') return scope;
    if (scope.NamespaceID) return scope.NamespaceID;
    if (scope.__WgtrNamespace) return scope.__WgtrNamespace.NamespaceID;
    return null;
    }

// cx_hints_quote() - quote a string so that it can be written into an
// expression as a string literal.
function cx_hints_quote(s)
    {
    return "'" + String(s).replace(/([\\'])/g, '\\$1').replace(/\r/g, '\\r').replace(/\n/g, '\\n') + "'";
    }

// cx_scope_hint_expr() - wrap an expression in a cx_eval_in_scope() call, so
// that it still evaluates in 'scope' after being merged with expressions from
// other scopes.  Unchanged if 'scope' has no identifier.
function cx_scope_hint_expr(expr, scope)
    {
    const scope_id = cx_hints_scope_id(scope);
    if (expr && scope && !scope_id)
	{
	pg_debug(""
	    + "cx_scope_hint_expr - Skipping scope change to scope with "
	    + "no namespace identifier. The expression keeps the merged scope!\n"
	);
	}

    if (!expr || !scope_id) return expr;
    return 'cx_eval_in_scope(' + cx_hints_quote(scope_id) + ',_this,' + cx_hints_quote(expr) + ')';
    }

// cx_merge_hint_expr() - merges two expressions into one, combining them by
// using the given function, which is called by name in the merged expression.
// ctx1 and ctx2 are the scopes of e1 and e2.  A single expression is returned
// as is.
function cx_merge_hint_expr(e1, ctx1, e2, ctx2, fn)
    {
    if (!e2) return e1;
    if (!e1) return e2;
    e1 = cx_scope_hint_expr(e1, ctx1);
    e2 = cx_scope_hint_expr(e2, ctx2);
    return fn.name + '((' + e1 + '),(' + e2 + '))';
    }

// cx_merge_hint_expr_first() - merges two expressions into one yielding the
// first value that is not null.  e2 is only evaluated if e1 yields null.
// ctx1 and ctx2 are the scopes of e1 and e2.
function cx_merge_hint_expr_first(e1, ctx1, e2, ctx2)
    {
    if (!e2) return e1;
    if (!e1) return e2;
    e1 = cx_scope_hint_expr(e1, ctx1);
    e2 = cx_scope_hint_expr(e2, ctx2);
    return '((' + e1 + ') ?? (' + e2 + '))';
    }

// cx_merge_hint_array() - merges two array lists of strings by picking
// out the common strings between them.
function cx_merge_hint_array(a1, a2)
    {
    var i;
    var j;
    var na = new Array();

	if (!a1) return a2;
	if (!a2) return a1;
	for(i=0;i<a1.length;i++)
	    {
	    for(j=0;j<a2.length;j++)
		{
		if (a1[i] == a2[j])
		    {
		    na.push(a1[i]);
		    }
		}
	    }

    return na;
    }

function cx_merge_two_hints(h1,h2)
    {
    var nh;

	nh = cx_parse_hints('');
	if (!h1 && !h2) return null;
	if (!h1) return h2;
	if (!h2) return h1;

	nh.Constraint = cx_merge_hint_expr(h1.Constraint, h1.Context, h2.Constraint, h2.Context, cx_AND);
	nh.MinValue = cx_merge_hint_expr(h1.MinValue, h1.Context, h2.MinValue, h2.Context, cx_MIN);
	nh.MaxValue = cx_merge_hint_expr(h1.MaxValue, h1.Context, h2.MaxValue, h2.Context, cx_MAX);
	nh.EnumList = cx_merge_hint_array(h1.EnumList, h2.EnumList);
	nh.EnumQuery = cx_merge_hint_string(h1.EnumQuery, h2.EnumQuery);
	nh.Format = cx_merge_hint_string(h1.Format, h2.Format);
	nh.AllowChars = cx_merge_hint_string(h1.AllowChars, h2.AllowChars);
	nh.BadChars = cx_merge_hint_string(h1.BadChars, h2.BadChars);
	nh.Length = cx_merge_hint_integer_min(h1.Length, h2.Length);
	nh.VisualLength = cx_merge_hint_integer_min(h1.VisualLength, h2.VisualLength);
	nh.VisualLength2 = cx_merge_hint_integer_min(h1.VisualLength2, h2.VisualLength2);
	nh.BitmaskRO = cx_merge_hint_bitmask(h1.BitmaskRO, 0, h2.BitmaskRO, 0);
	nh.Style = cx_merge_hint_bitmask(h1.Style, h1.StyleMask, h2.Style, h2.StyleMask);
	nh.StyleMask = cx_merge_hint_bitmask(h1.StyleMask, 0, h2.StyleMask, 0);
	nh.GroupID = cx_merge_hint_integer_min(h1.GroupID, h2.GroupID);
	nh.OrderID = cx_merge_hint_integer_min(h1.OrderID, h2.OrderID);
	nh.GroupName = cx_merge_hint_string(h1.GroupNAme, h2.GroupName);
	nh.FriendlyName = cx_merge_hint_string(h1.FriendlyName, h2.FriendlyName);

	// A single expression still needs the scope it was written in.
	nh.DefaultExpr = cx_merge_hint_expr_first(h1.DefaultExpr, h1.Context, h2.DefaultExpr, h2.Context);
	nh.Context = h1.DefaultExpr ? h1.Context : (h2.DefaultExpr ? h2.Context : null);

    return nh;
    }

// cx_merge_hints() - take the different type of hints available in
// the form element, and merge them into one hints structure.
// Supports 'instance', 'app', 'data' and 'widget' hints.  The resulting
// hints info is their restrictive combination.  In the event of a
// conflict, instance hints take priority, then app hints (the data ones
// will be checked at the lower level in the server anyhow).
function cx_merge_hints(element)
    {
    var nh;

	// merge them.
	nh = cx_merge_two_hints(element.cx_hints['instance'], element.cx_hints['app']);
	nh = cx_merge_two_hints(nh, element.cx_hints['data']);
	nh = cx_merge_two_hints(nh, element.cx_hints['widget']);
	if (!nh) nh = cx_parse_hints('');
	element.cx_hints['all'] = nh;

	// set display
	cx_hints_setup(element);

    return;
    }

// cx_parse_hints() - take a serialized hints string and return
// the components broken down into a presentation hints object.
function cx_parse_hints(hstr)
    {
    var ph = new Object();

	// default hint data
	ph.EnumQuery = null;
	ph.Format = null;
	ph.AllowChars = null;
	ph.BadChars = null;
	ph.Length = null;
	ph.VisualLength = null;
	ph.VisualLength2 = null;
	ph.BitmaskRO = 0;
	ph.Style = 0;
	ph.StyleMask = 0;
	ph.GroupID = null;
	ph.GroupName = null;
	ph.OrderID = null;
	ph.FriendlyName = null;
	ph.EnumList = null;
	ph.MinValue = null;
	ph.MaxValue = null;
	ph.Constraint = null;
	ph.DefaultExpr = null;
	ph.Context = null;

	// get the information array first.
	if (!hstr || !hstr.charAt) return ph;
	if (hstr.charAt(0) == "?") hstr = hstr.substr(1);
	ph.hstr = hstr;
	if (hstr == "") return ph;
	var pha = hstr.split("&");

	// Go through it one piece at a time.
	for(var i=0; i<pha.length; i++)
	    {
	    var attrval = pha[i].split("=",2);
	    if (attrval.length == 2)
		{
		switch(attrval[0])
		    {
		    case "d":
			ph.DefaultExpr = unescape(attrval[1]);
			break;
		    case "c":
			ph.Constraint = unescape(attrval[1]);
			break;
		    case "m":
			ph.MinValue = unescape(attrval[1]);
			break;
		    case "M":
			ph.MaxValue = unescape(attrval[1]);
			break;
		    case "el":
			ph.EnumList = attrval[1].split(",");
			for(var j=0; j<ph.EnumList.length; j++)
			    {
			    ph.EnumList[j] = unescape(ph.EnumList[j]);
			    }
			break;
		    case "eq":
			ph.EnumQuery = unescape(attrval[1]);
			break;
		    case "fm":
			ph.Format = unescape(attrval[1]);
			break;
		    case "ac":
			ph.AllowChars = unescape(attrval[1]);
			break;
		    case "bc":
			ph.BadChars = unescape(attrval[1]);
			break;
		    case "l":
			ph.Length = parseInt(attrval[1]);
			break;
		    case "v1":
			ph.VisualLength = parseInt(attrval[1]);
			break;
		    case "v2":
			ph.VisualLength2 = parseInt(attrval[1]);
			break;
		    case "r":
			ph.BitmaskRO = parseInt(attrval[1]);
			break;
		    case "s":
			var twostyles = attrval[1].split(",",2);
			if (twostyles.length == 1) twostyles[1] = twostyles[0];
			ph.Style = parseInt(twostyles[0]);
			ph.StyleMask = parseInt(twostyles[1]);
			break;
		    case "G":
			ph.GroupID = parseInt(attrval[1]);
			break;
		    case "gn":
			ph.GroupName = unescape(attrval[1]);
			break;
		    case "O":
			ph.OrderID = parseInt(attrval[1]);
			break;
		    case "fn":
			ph.FriendlyName = unescape(attrval[1]);
			break;
		    }
		}
	    }

    return ph;
    }

// cx_hints_setup() - when the form element is just being set up on 
// screen or when the hints have changed, this sets up the element
// from the given hints.
function cx_hints_setup(e)
    {

	// Readonly?  Use the control's DISABLED property if so.
	if (e.cx_hints && ((e.cx_hints['all'].Style & cx_hints_style.readonly) || (!(e.form && e.form.mode == 'New') && (e.cx_hints['all'].Style & cx_hints_style.createonly))) && e.disable)
	    e.disable();

    return;
    }

function cx_hints_endnew(e)
    {

	e.cx_hints.__new = false;

    return;
    }

// cx_hints_completenew() - just prior to a save operation
function cx_hints_completenew(e)
    {

	// Set default again, if unchanged since startnew.  This allows
	// create/modify dates to function more as expected.
	if (e.cx_hints && e.cx_hints['all'].DefaultExpr)
	    {
	    if (cx_hints_datavalue(e) === e.cx_hints.__startnewvalue)
		{
		cx_hints_setdefault(e);
		}
	    }

    return;
    }

// cx_hints_startnew() - when creation of a record is beginning.
function cx_hints_startnew(e)
    {

	e.cx_hints.__new = true;

	// enable for create?
	if (e.cx_hints && (e.cx_hints['all'].Style & cx_hints_style.createonly) && !(e.cx_hints['all'].Style & cx_hints_style.readonly) && e.enable)
	    e.enable();

	// Set default all the time
	if (e.cx_hints && e.cx_hints['all'].DefaultExpr) 
	    {
	    cx_hints_setdefault(e);
	    e.cx_hints.__startnewvalue = cx_hints_datavalue(e);
	    }

    return;
    }

// cx_hints_setdefault() - reset an element to its default value.
function cx_hints_setdefault(e)
    {

	const scope = (e.cx_hints && e.cx_hints['all'] && e.cx_hints['all'].Context) || wgtrGetRoot(e);
	e.setvalue(cx_eval_in_scope(scope, e, e.cx_hints['all'].DefaultExpr));
	if (e.form) e.form.DataNotify(e);
    
    return;
    }

// cx_hints_startmodify() - when modification of a form element is
// beginning to take place.
function cx_hints_startmodify(e)
    {

	// disable on modify?
	if (e.cx_hints && (e.cx_hints['all'].Style & cx_hints_style.createonly) && !(e.cx_hints['all'].Style & cx_hints_style.readonly) && e.disable)
	    e.disable();

	// Set default only if 'alwaysdef' enabled
	if (e.cx_hints && e.cx_hints['all'].DefaultExpr && (e.cx_hints['all'].Style & cx_hints_style.alwaysdef))
	    {
	    cx_hints_setdefault(e);
	    }

    return;
    }

// cx_hints_checkmodify() - validate a modified value; returns ov if nv
// is not valid, or nv if the new value is valid.  May return a 
// modified new value. type is 
function cx_hints_checkmodify(e, ov, nv, type, onchange)
    {
	// no change or no hints?
	if (ov == nv || !e.cx_hints) return nv;
	var h = e.cx_hints['all'];

	// don't apply if we're not doing an onchange check, and applyonchange is set.
	if ((h.Style & cx_hints_style.applyonchange) && !onchange) return nv;

	// uppercase/lowercase
	if ((h.Style & cx_hints_style.lowercase) && ((typeof nv == 'string') || (typeof nv == 'object' && nv != null && nv.constructor == String))) nv = nv.toLowerCase();
	if ((h.Style & cx_hints_style.uppercase) && ((typeof nv == 'string') || (typeof nv == 'object' && nv != null && nv.constructor == String))) nv = nv.toUpperCase();

	// max length
	if (nv != null && h.Length && h.Length < ('' + nv).length) return ('' + nv).substr(0,h.Length);

	// badchars/allowchars
	if (h.AllowChars && nv)
	    {
	    var nv2 = '';
	    for(var i = 0; i<(''+nv).length; i++)
		{
		if (h.AllowChars.indexOf((''+nv).charAt(i)) >= 0) 
		    {
		    nv2 = nv2 + (''+nv).charAt(i);
		    //return ov;
		    }
		}
	    nv = nv2;
	    }
	if (h.BadChars && nv)
	    {
	    var nv2 = '';
	    for(var i = 0; i<(''+nv).length; i++)
		{
		if (h.BadChars.indexOf((''+nv).charAt(i)) < 0)
		    {
		    nv2 = nv2 + (''+nv).charAt(i);
		    }
		    //return ov;
		}
	    nv = nv2;
	    }

	// Empty string is null?
	if ((h.Style & cx_hints_style.strnull) && ((typeof nv == 'string') || (typeof nv == 'object' && nv != null && nv.constructor == String)) && nv == '')
	    return null;

    return nv;
    }


// cx_hints_teststyle() - test whether a given style bit is set or not.  Returns
// 0 if off, 1 if on, and null if not set at all.
function cx_hints_teststyle(e, b)
    {
    if (!e.cx_hints) return null;
    var h = e.cx_hints['all'];
    if (!(h.StyleMask & b)) return null;
    return (h.Style & b)?1:0;
    }


// cx_hints_datavalue() - generate a stored value for the currently displayed
// value.
function cx_hints_datavalue(e)
    {
    if (!e.getvalue) return null;
    var v = e.getvalue();
    if (!e.cx_hints) return v;
    var h = e.cx_hints['all'];
    if (v == '' && (h.Style & h.StyleMask & cx_hints_style.strnull)) return null;
    return v;
    }


// Load indication
if (window.pg_scripts) pg_scripts['ht_utils_hints.js'] = true;
