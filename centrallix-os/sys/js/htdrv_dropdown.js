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

// Form manipulation

function dd_getvalue() 
    {
    if (this.form.mode == 'Query' && this.query_multiselect)
	{
	var vals = new Array();
	for(var j in this.selectedItems)
	    vals.push(this.Values[this.selectedItems[j]].value);
	return vals;
	}
    if (typeof this.VisLayer.index == 'undefined' || this.VisLayer.index == null)
	return null;

    // GRB - maybe this should just be "return this.value" unconditionally.
    if (this.Values[this.VisLayer.index])
	return this.Values[this.VisLayer.index].value;
    else    
	return this.value;
    }

function dd_action_set_value(aparam)
    {
    this.setvalue(aparam.Value);
    dd_datachange(this);
    //this.ifcProbe(ifEvent).Activate('DataModify', {Value:this.Values[this.VisLayer.index].value});
    }

function dd_setvalue(v) 
    {
    //pg_debug('dd_setvalue: ' + v);
    //if (!this.PaneLayer) this.PaneLayer = dd_create_pane(this);
    //pg_debug(' ... ');
    for (var i in this.Values)
	{
	if (this.Values[i].value == v)
	    {
	    //pg_debug(' (' + this.Values[i].label + ')\n');
	    dd_select_item(this, i, 'osrc');
	    return true;
	    }
	}
    //pg_debug(' (none)\n');
    //return false;

    // allow setting the value when dropdown doesn't contain it, cuz it might later.
    this.value = v;
    this.label = null;
    htr_setvisibility(this.VisLayer, 'hidden');
    return true;
    }

function dd_clearvalue()
    {
    dd_select_item(this, null, 'osrc');
    }

function dd_resetvalue()
    {
    this.clearvalue();
    }

function dd_enable()
    {
    this.setenable('full');
    }

function dd_readonly()
    {
    this.setenable('readonly');
    }

function dd_disable()
    {
    this.setenable('disabled');
    }

// Normal functions

function dd_keyhandler(l,e,k)
    {
    //if (!dd_current) return;
    var dd = this.mainlayer;
    if (dd.composite_enabled != 'full') return 1;
    if ((k >= 65 && k <= 90) || (k >= 97 && k <= 122) || (k >= 48 && k <= 57))
	{
	if (!dd.PaneLayer || htr_getvisibility(dd.PaneLayer) != 'inherit')
	    dd_expand(dd);
	if (k < 97 && k > 57) 
	    {
	    var k_lower = k + 32;
	    var k_upper = k;
	    k = k + 32;
	    }
	else if (k > 57)
	    {
	    var k_lower = k;
	    var k_upper = k - 32;
	    }
	else
	    {
	    var k_lower = k;
	    var k_upper = k;
	    }

	this.time_stop = new Date();
	if (this.time_start && this.time_start < this.time_stop 
		&& (this.time_stop - this.time_start) >= 1000) 
	    {
	    this.keystring = null;
	    this.match = null;
	    this.lastmatch = null;
	    this.time_start = null;
	    this.time_stop = null;
	    }
		
	if (!this.keystring)
	    {
	    for (var i=0; i < this.Values.length; i++)
		{
		if (this.Values[i].label == '(none selected)' || this.Values[i].hide) continue;
		if (this.Values[i].label.substring(0, 1) == 
			String.fromCharCode(k_upper) ||
		    this.Values[i].label.substring(0, 1) == 
			String.fromCharCode(k_lower))
		    {
		    dd_highlight_item(this,i);
			this.lastmatch = i;
		    i=this.Values.length;
		    }
		}
	    if (!this.lastmatch)
		{
		for (var i=0; i < this.Values.length; i++)
		    {
		    if (this.Values[i].label == '(none selected)' || this.Values[i].hide) continue;
		    if (this.Values[i].label.toUpperCase().indexOf(String.fromCharCode(k_upper)) >= 0)
			{
			dd_highlight_item(this,i);
			    this.lastmatch = i;
			i=this.Values.length;
			break;
			}
		    }
		}

	    this.keystring = String.fromCharCode(k);
	    this.time_start = new Date();

	    if (!this.lastmatch) 
		{
		this.keystring = null;
		this.match = null;
		this.lastmatch = null;
		this.time_start = null;
		this.time_stop = null;
		dd_highlight_item(this, 0);
		}
	    }
	
	//find as you type code
	else
	    {
	    this.keystring += String.fromCharCode(k);
	    this.match = false;
	    this.time_start = new Date();
			
	    for (var i=0; i < this.Values.length; i++) 
		{
		if (this.Values[i].label == '(none selected)' || this.Values[i].hide) continue;
		if ((this.Values[i].label.substring(0, 
			this.keystring.length).toLowerCase())
			== this.keystring && !this.match)
		    {
		    dd_highlight_item(this,i);
		    //found a good match
		    this.match = true;
		    this.lastmatch = i;
		    }		
		}
	    if (!this.match)
		{
		for (var i=0; i < this.Values.length; i++)
		    {
		    if (this.Values[i].label == '(none selected)' || this.Values[i].hide) continue;
		    if (this.Values[i].label.toUpperCase().indexOf(this.keystring.toUpperCase()) >= 0)
			{
			dd_highlight_item(this,i);
			this.match = true;
			this.lastmatch = i;
			break;
			}
		    }
		}
	    if (!this.match) 
		{
		this.keystring = this.keystring.substring(0, 
			(this.keystring.length - 1));
		dd_highlight_item(this, this.lastmatch);
	    	this.match = true;
		}
	    }
	/* CODE TO enable cycling through letter by repeatedly pressing 
	the same button: such as pressing 't' and cycling through tommy, 
	tranquilizer, tiger, and tivo contained in a dropdown list
	
	disabled to enable typing more of a word in the list to narrow it 
	down to the correct  word */
	/*else
	    {
	    var first = -1;
	    var last = -1;
	    var next = -1;
	    for (var i=0; i < this.Values.length; i++)
		{
		if (this.Values[i].label.substring(0, 1) == 
			String.fromCharCode(k_upper) ||
		    this.Values[i].label.substring(0, 1) == 
			String.fromCharCode(k_lower))
		    {
		    if (first < 0) { first = i; last = i; }
		    for (var j=i; j < this.Values.length && 
			(this.Values[j].label.substring(0, 1) == 
				String.fromCharCode(k_upper) ||
			 this.Values[j].label.substring(0, 1) == 
				String.fromCharCode(k_lower)); j++)
			{
			if (this.Items[j] == this.Items[this.SelectedItem])
			    next = j + 1;
			last = j;
			}
		    if (next <= last)
			dd_highlight_item(this,next);
		    else
			dd_highlight_item(this,first);
		    i=this.Values.length;
		    }
		}
	    }*/
	}
    else if (k == 32)
	{
	dd_expand(this);
	}
    else if (k == 13)
	{
	if (!this.PaneLayer || htr_getvisibility(this.PaneLayer) != 'inherit')
	    {
	    if (this.form) this.form.RetNotify(this);
	    }
	else
	    {
	    dd_select_item(this,this.SelectedItem, 'keyboard');
	    dd_datachange(this);
	    dd_collapse(this);
	    dd_unhighlight_item(this,this.SelectedItem);
	    }
	}
    else if (k == 9)
	{
	if (this.form)
	    {
	    if (this.PaneLayer && htr_getvisibility(this.PaneLayer) == 'inherit' && 
		    (this.SelectedItem !== null))
		{
		dd_select_item(this,this.SelectedItem, 'keyboard');
		dd_datachange(this);
		dd_collapse(this);
		dd_unhighlight_item(this,this.SelectedItem);
		}
	    if (e.shiftKey)
		this.form.ShiftTabNotify(this);
	    else
		this.form.TabNotify(this);
	    }
	}
    else if (k == 27)
	{
	if (this.PaneLayer && htr_getvisibility(this.PaneLayer) == 'inherit') 
	    {
	    dd_collapse(this);
	    }
	else
	    if (dd.form) dd.form.EscNotify(dd);
	}
    else if (e.keyName == 'down')
	{
	if (!this.PaneLayer || htr_getvisibility(this.PaneLayer) == 'hidden')
	    dd_expand(this);
	for(var i=0;i<this.Values.length;i++)
	    if ((this.SelectedItem == null || i > this.SelectedItem) && !this.Values[i].hide)
		{
		dd_highlight_item(this, i);
		break;
		}
	}
    else if (e.keyName == 'up')
	{
	if (!this.PaneLayer || htr_getvisibility(this.PaneLayer) == 'hidden')
	    dd_expand(this);
	for(var i=this.Values.length-1;i>=0;i--)
	    if ((this.SelectedItem == null || i < this.SelectedItem) && !this.Values[i].hide)
		{
		dd_highlight_item(this, i);
		break;
		}
	}
    dd_lastkey = k;
    return true;
    }

function dd_notmember(val,list)
    {
    for(var i in list)
	{
	if(val==list[i]) return false;
	}
    return true;
    }

function dd_highlight_item(l,i)
    {
    if (i == null)
	{
	if (l.Values && l.Values[0] && l.Values[0].value == null)
	    i = 0;
	else
	    return;
	}
    if (l.SelectedItem != null && dd_notmember(l.SelectedItem, l.selectedItems))
	dd_unhighlight_item(l,l.SelectedItem);
    l.SelectedItem = i;
    if (l.Items[i])
	{
	htr_setbgcolor(l.Items[i], l.hl);
	dd_scroll_to(l,i);
	}
    }

function dd_unhighlight_item(l,i)
    {
    if (i == null)
	{
	if (l.Values[0].value == null)
	    i = 0;
	else
	    return;
	}
    l.SelectedItem = null;
    if (l.Items[i])
	htr_setbgcolor(l.Items[i], l.bg);
    }

function dd_collapse(l)
    {
	if(!l) return; //assume already collapsed
	l.keystring = null;
	l.match = null;
	l.lastmatch = null;
	l.time_start = null;
	l.time_stop = null;
    if (l && l.PaneLayer && htr_getvisibility(l.PaneLayer) == 'inherit')
	{
	//setClipHeight(l, getClipHeight(l) - getClipHeight(l.PaneLayer));
	//pg_resize_area(l.area,getClipWidth(l)+1,getClipHeight(l)+1, -1, -1);
	htr_setvisibility(l.PaneLayer, 'hidden');
	dd_current = null;

	/** Remove the pane to avoid leaking DOM nodes. **/
	dd_remove_pane(l);
	}
    }

/*** Position the pane of a dropdown next to the widget itself.  This is done
 *** when the dropdown is opened and whenever the widget moves.
 ***/
function dd_position(l)
    {
    if (!l || !l.PaneLayer) return;
    var offset = getPageRect(l);
    pg_positionpopup(l.PaneLayer, offset.left, offset.top, l.h, getClipWidth(l));
    htr_clip_to_anchor(l.PaneLayer, l);
    }

/*** Move the pane of an open dropdown to follow its widget, ignoring dropdowns
 *** that are closed.
 ***/
function dd_reposition(l)
    {
    if (htr_getvisibility(l.PaneLayer) == 'inherit') dd_position(l);
    }

/*** Resize the pane of an open dropdown after the widget was resized.  Only
 *** the width scales with the widget: the height comes from the item count,
 *** so the pane never changes shape and can be adjusted in place.
 ***/
function dd_resize(l)
    {
    const p = l.PaneLayer;
    if (!p) return;

    /** Widen or narrow the pane itself. **/
    const w = l.popup_width;
    setClipWidth(p, w);
    resizeTo(p, w, l.h2);

    /** Keep the scrollbar against the right edge. **/
    if (p.BarLayer)
	{
	setRelativeX(p.BarLayer, w - 20);
	setRelativeX(p.TmbLayer, w - 20);
	}

    /** Resize the items to the remaining space. **/
    const item_w = w - (p.BarLayer ? 22 : 4);
    setClipWidth(p.ScrLayer, item_w);
    for (let i = 0; i < l.Items.length; i++)
	{
	if (!l.Items[i]) continue;
	setClipWidth(l.Items[i], item_w);
	resizeTo(l.Items[i], item_w, (pg_parah));
	}

    dd_position(l);
    }

// Resize the pane of an open dropdown to match its widget.
function dd_resize_open(l)
    {
    if (htr_getvisibility(l.PaneLayer) === 'inherit') dd_resize(l);
    }

function dd_expand(l)
    {
    var offs;
    if (!l.osrc && !cx_hints_teststyle(l.mainlayer, cx_hints_style.notnull) && l.Values[0] && l.Values[0].value != null)
	{
	var nullitem = new Array();
	if (l.mainlayer.w < 108)
	    nullitem.label = '(none)';
	else
	    nullitem.label = '(none selected)';
	nullitem.value = null;
	l.Values.splice(0,0,nullitem);
	}
    if (l && !l.PaneLayer) 
	{
	l.PaneLayer = dd_create_pane(l);
	l.PaneLayer.style.cursor = 'pointer';
	}
    if (l && htr_getvisibility(l.PaneLayer) != 'inherit')
	{
	pg_stackpopup(l.PaneLayer, l);
	dd_position(l);
	htr_setvisibility(l.PaneLayer, 'inherit');
	dd_current = l;
	if (getPageY(l.PaneLayer) < getPageY(l))
	    offs = getPageY(l.PaneLayer) - getPageY(l) - 1;
	else
	    offs = getPageY(l.PaneLayer) - getPageY(l) - 1 - getClipHeight(l);
	//setClipHeight(l, getClipHeight(l) + getClipHeight(l.PaneLayer));
	//pg_resize_area(l.area, getClipWidth(l)+1, 
	//	getClipHeight(l)+1+getClipHeight(l.PaneLayer),
	//    getPageX(l.PaneLayer) - getPageX(l) - 1,
	//    offs);
	for(var i = 0; i<l.Values.length; i++)
	    if (l.value == l.Values[i].value)
		{
		l.VisLayer.index = i;
		break;
		}
	dd_highlight_item(l,l.VisLayer.index);
	}
    }

function dd_contextmenu(e){
    //if inside widget
    if(e.kind == 'dd_itm')
	{
	return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
	}
    else
	return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
}

function dd_select_item(l,i,from)
    {
    /*if (l.Values && l.Values[i] && l.Values[i].label)
	pg_debug('dd_select_item: ' + i + ' (' + l.Values[i].label + ')\n');
    else
	pg_debug('dd_select_item: ' + i + ' (?)\n');*/
    var c = "<TABLE height=" + (pg_parah) + " cellpadding=1 cellspacing=0 border=0><TR><TD valign=middle nowrap>";
    if (i!=null)
	{
	if(l.form && l.form.mode == 'Query' && l.query_multiselect)
	    {
	    if(!l.selectedItems)
		{
		l.selectedItems = new Array();
		l.selectedItems[0]=i;
		}
	    else
		{
		for(var k=0;k<l.selectedItems.length;k++)
		    if(l.selectedItems[k]==i)
			break;
		if(k == l.selectedItems.length)
		    l.selectedItems.push(i);
		}
	    /*if (!(i==0 && l.Values[i].value==null)) 
		c += l.Values[i].label;
	    else
		c += '<i>' + l.Values[i].label + '</i>';*/
	    var firstone = true;
	    var items = '';
	    for(var j in l.selectedItems)
		{
		if(!firstone)
		    items += ', ';
		firstone = false;
		if( !(l.selectedItems[j]==0 && l.Values[l.selectedItems[j]].value==null))
		    {
		    items += l.Values[l.selectedItems[j]].label; //this should be the only value if they pick none
		    }
		else
		    {
		    items = '<i>' + l.Values[l.selectedItems[j]].label + '</i>';
		    for(var k in l.Items)
			{
			htr_setbgcolor(l.Items[k],l.bg);
			}
		    l.selectedItems = null;
		    break;
		    }
		}
	    c+= items;
	    }
	else
	    {
	    if( !(i==0 && l.Values[i].value==null))
		c += htutil_encode(htutil_obscure(l.Values[i].label));
	    else
		c += '<i>' + htutil_encode(htutil_obscure(l.Values[i].label)) + '</i>';
	    }
	}
    c += "</TD></TR></TABLE>";
    htr_write_content(l.HidLayer, c);
    //pg_serialized_write(l.HidLayer, c, null);
    l.HidLayer.index = i;
    
    htr_setvisibility(l.HidLayer, 'inherit');
    htr_setvisibility(l.VisLayer, 'hidden');
    var t=l.VisLayer;
    l.VisLayer = l.HidLayer;
    l.HidLayer = t;
    //pg_debug('new id = ' + l.VisLayer.id + '\n');
    let changed = false;
    if (i != null)
	{
	if (l.value != l.Values[l.VisLayer.index].value)
	    changed = true;
	l.value = l.Values[l.VisLayer.index].value;
	l.label = l.Values[l.VisLayer.index].label;
	}
    else
	{
	if (l.value != null)
	    changed = true;
	l.value = null;
	l.label = null;
	}
    if(l.Mode == 3)
	{
	//change record
	//alert(i);
	//l.osrc.MoveToRecord(i);
	}
    if (from != 'init' && changed)
	cn_activate(l, "DataChange", {Value:l.value, Label:l.label, FromOSRC:(from == 'osrc')});
    }

function dd_datachange(l)
    {
    if (l.form) l.form.DataNotify(l);
    l.ifcProbe(ifEvent).Activate('DataModify', {Value:(l.Values.length && l.VisLayer.index !== null && l.Values[l.VisLayer.index])?(l.Values[l.VisLayer.index].value):null});
    }

function dd_getfocus()
    {
    if (this.composite_enabled != 'full') return 0;
    if(this.form)
	{
	if (!this.form.FocusNotify(this)) return 0;
	}
    //dd_expand(this);
    cn_activate(this, "GetFocus");
    return 1;
    }

function dd_losefocus()
    {
    cn_activate(this, "LoseFocus");
    //dd_collapse(this); // this now done in mousedown.
    return true;
    }

function dd_toggle(l, dn) 
    {
    var imgs = pg_images(l);
    for (var i=0; i<imgs.length;i++) 
	{
	//if (i == 4)
	//    continue;
	if ((imgs[i].downimg && dn) || (imgs[i].upimg && !dn))
	    imgs[i].src = '/sys/images/white_1x1.png';
	else if ((imgs[i].upimg && dn) || (imgs[i].downimg && !dn))
	    imgs[i].src = '/sys/images/dkgrey_1x1.png';
	}
    }

function dd_scroll_to(l, n)
    {
    var top = getClipTop(dd_current.PaneLayer.ScrLayer);
    var btm=top+(getClipHeight(dd_current.PaneLayer)-4);
    var il=l.Items[n];
    if (!il) return;

    if (getRelativeY(il)>=top && getRelativeY(il)+(pg_parah)<=btm) //none
	return;
    else if (getRelativeY(il)<top) //up
	{
	var imgs = pg_images(l.PaneLayer.BarLayer);
	dd_target_img = imgs[0];
	dd_incr = (top-getRelativeY(il));
	}
    else //down
	{
	var imgs = pg_images(l.PaneLayer.BarLayer);
	dd_target_img = imgs[2];
	dd_incr = (top-getRelativeY(il)+((pg_parah)*(dd_current.NumDisplay-1)));
	}
    dd_scroll();
    }

function dd_scroll_tm()
    {
    dd_scroll();
    dd_timeout=setTimeout(dd_scroll_tm,50);
    return false;
    }

function dd_scroll(t)
    {
    var ti = dd_target_img;
    var px = dd_incr;
    if (!dd_current) return;
    var ly = dd_current.PaneLayer.ScrLayer;
    var ht1 = getRelativeY(ly) - 2;
    var h = dd_current.PaneLayer.h;
    var ht2 = h - dd_current.h2 + ht1;
    var d = h - getClipHeight(dd_current.PaneLayer) + 4;
    var v = getClipHeight(dd_current.PaneLayer) - (3*18) - 4;
    if (px > -ht1) px = -ht1;
    if (px < -ht2) px = -ht2;
    if ((px<0 && ht2>0) || (px>0 && ht1<0)) // up or down
	{
	moveBy(ly, 0, px);
	setClipTop(ly, getClipTop(ly) - px);
	setClipHeight(ly, dd_current.h2);
	if (t==null)
	    {
	    if (d<=0) 
		setRelativeY(ti.thum,18);
	    else 
		setRelativeY(ti.thum,20+(-v*((getRelativeY(ly)-2)/d)));
	    }
	}
    }
 
function dd_create_pane(l)
    {
    // First, check to see if we need a NULL entry
    //if (!cx_hints_teststyle(l.mainlayer, cx_hints_style.notnull))
//	{
//	var nullitem = new Array();
//	if (l.mainlayer.w < 108)
//	    nullitem.label = '(none)';
//	else
//	    nullitem.label = '(none selected)';
//	nullitem.value = null;
//	l.Values.splice(0,0,nullitem);
//	}

    // Create the layer
    var cnt = 0;
    for (var i=0; i < l.Values.length; i++)
	{
	if (!l.Values[i].hide)
	    {
	    cnt++;
	    }
	}
    l.NumElements = cnt;
    l.h2 = ((l.NumDisplay<l.NumElements?l.NumDisplay:l.NumElements)*(pg_parah))+4;
    var p = htr_new_layer(null,pg_toplevel_layer(l));
    //pg_debug(' x ');
    htr_init_layer(p, l, 'dd_pn');
    htr_setvisibility(p, 'hidden');
    // Bevel border, drawn by CSS so the pane can be resized in place.
    htr_setbgcolor(p, l.bg);
    pg_set_style(p, 'box-sizing', 'border-box');
    pg_set_style(p, 'border', '1px solid');
    pg_set_style(p, 'border-color', '#fafafa #7a7a7a #7a7a7a #fafafa');

    pg_stackpopup(p,l);
    setClipHeight(p, l.h2);
    setClipWidth(p, l.popup_width);
    resizeTo(p, l.popup_width, l.h2);
    pg_set_style(p, 'overflow', 'hidden');

    /**  Create scroll background layer  **/
    p.ScrLayer = htr_new_layer(null, p);
    htr_init_layer(p.ScrLayer, p, "dd_sc");
    moveTo(p.ScrLayer, 2, 2);
    setClipHeight(p.ScrLayer, l.h2);
    if (l.NumDisplay < l.NumElements)
	{
	/**  If we need a scrollbar, put one in  **/
	setClipWidth(p.ScrLayer, getClipWidth(p) - 22);

	p.BarLayer = htr_new_layer(null, p)
	htr_init_layer(p.BarLayer, l, 'dd_sc');
	moveTo(p.BarLayer, l.popup_width-20, 2);
	htr_setvisibility(p.BarLayer, 'inherit');
	var c = '<TABLE border=0 cellpadding=0 cellspacing=0 width=18 height='+(l.h2-4)+'>';
	c += '<tr><td><img data-type="up"    alt="up"    src="/sys/images/ico13b.gif"></td></tr>';
	c += '<tr><td><img data-type="track" alt="track" src="/sys/images/trans_1.gif" height='+(l.h2-40)+'></td></tr>';
	c += '<tr><td><img data-type="down"  alt="down"  src="/sys/images/ico12b.gif"></td></tr>';
	c += '</TABLE>';
	htr_write_content(p.BarLayer, c);
	//pg_serialized_write(p.BarLayer, c, null);
	var imgs = pg_images(p.BarLayer);
	imgs[0].mainlayer = imgs[1].mainlayer = imgs[2].mainlayer = l;
	imgs[0].kind = imgs[1].kind = imgs[2].kind = 'dd_sc';
	l.imgup = imgs[0];
	l.imgdn = imgs[2];

	p.TmbLayer = htr_new_layer(null, p);
	imgs[0].thum = imgs[1].thum = imgs[2].thum = p.TmbLayer;
	moveTo(p.TmbLayer, l.popup_width-20, 20);
	htr_setvisibility(p.TmbLayer, 'inherit');
	p.TmbLayer.mainlayer = l;
	htr_write_content(p.TmbLayer,'<img data-type="thumb" alt="thumb" src="/sys/images/ico14b.gif" draggable="false">');
	//pg_serialized_write(p.TmbLayer,'<IMG src=/sys/images/ico14b.gif NAME=t>', null);
	imgs = pg_images(p.TmbLayer);
	imgs[0].mainlayer = l;
	imgs[0].thum = p.TmbLayer;
	imgs[0].kind = 'dd_sc';
	l.imgtm = imgs[0];
	}
    else
	{
	/**  If no scrollbar is needed, don't use one!  **/
	setClipWidth(p.ScrLayer, getClipWidth(p) - 4);
	}
    setClipHeight(p.ScrLayer, getClipHeight(p) - 4);
    htr_setvisibility(p.ScrLayer, 'inherit');

    /**  Add items  **/
    var w = getClipWidth(p.ScrLayer);
    l.Items = [];
    var cnt = 0;
    for (var i=0; i < l.Values.length; i++)
	{
	if (!l.Values[i].hide)
	    {
	    if (!l.Items[i])
		{
		l.Items[i] = htr_new_layer(w, p.ScrLayer);
		htr_init_layer(l.Items[i], l, 'dd_itm');
		}
	    moveTo(l.Items[i], 1, cnt*(pg_parah));
	    setClipWidth(l.Items[i], w);
	    setClipHeight(l.Items[i], (pg_parah));
	    resizeTo(l.Items[i], w, (pg_parah));
	    pg_set_style(l.Items[i], 'overflow', 'hidden');
	    pg_set_style(l.Items[i], 'white-space', 'nowrap');
	    if (i==0 && l.Values[i].value == null)
		htr_write_content(l.Items[i], '<i>' + htutil_encode(l.Values[i].label) + '</i>');
		//pg_serialized_write(l.Items[i], '<i>' + l.Values[i].label + '</i>',null);
	    else
		htr_write_content(l.Items[i], htutil_encode(l.Values[i].label));
		//pg_serialized_write(l.Items[i], l.Values[i].label, null);
	    htr_setvisibility(l.Items[i], 'inherit');
	    l.Items[i].index = i;

	    cnt++;
	    }
	else if (l.Items[i])
	    {
	    htr_setvisibility(l.Items[i], 'hidden');
	    }
	}

    p.h = l.NumElements*(pg_parah);
    p.mainlayer = l;

    return p;
    }

/** Quick and dirty function to remove panes without leaking DOM nodes. **/
function dd_remove_pane(l)
    {
    if (!l || !l.PaneLayer) return;

    const p = l.PaneLayer;

    // Function for removing elements.
    const remove_node = (n) => { if (n && n.parentNode) n.parentNode.removeChild(n); };

    // Remove item DOM nodes if present.
    if (l.Items && l.Items.length)
	{
	for (let i = 0; i < l.Items.length; i++)
	    {
	    remove_node(l.Items[i]);
	    l.Items[i] = null;
	    }
	l.Items.length = 0;
	}

    // Remove scrollbar/thumb layers if present.
    remove_node(p.ScrLayer);
    remove_node(p.BarLayer);
    remove_node(p.TmbLayer);

    // Remove the pane root.
    remove_node(p);

    // Clear references.
    p.ScrLayer = p.BarLayer = p.TmbLayer = p.mainlayer = null;
    l.imgup = l.imgdn = l.imgtm = null;
    l.PaneLayer = null;
    }


/// REPLACE ITEMS IN DROPDOWN
function dd_add_items(l,ary)
    {
    var sel = null;
    var vsel = null;
    l.Values = [];
    l.allValues = null;
    for(var i in ary) 
	{
	ary[i].label = htutil_rtrim(ary[i].label);
	ary[i].value = htutil_rtrim(ary[i].value);
	ary[i].font = htutil_rtrim(ary[i].font);
	ary[i].fontsize = htutil_rtrim(ary[i].fontsize);
	if (ary[i].wname)
	    {
	    ary[i].wname = htutil_rtrim(ary[i].wname);
	    }
	if (ary[i].sel) sel = i;
	if (l.value != null && ary[i].value == l.value) vsel = i;
	}
    l.Values = ary;
    if (sel != null)
	{
	if (!l.form)
	    dd_select_item(l, sel, l.init_items?'additems':'init');
	if (typeof ary[sel].value == 'number')
	    cx_set_hints(this, "d=" + ary[sel].value, "widget", true);
	else
	    cx_set_hints(this, "d=" + escape(cxjs_quote(ary[sel].value)), "widget", true);
	}
    else
	{
	cx_set_hints(this, "", "widget", true);
	}
    if (ary.length == 0 && l.value != null)
	{
	// temporarily hide it, no values matching the dd value.
	htr_setvisibility(l.VisLayer, 'hidden');
	//dd_select_item(l, null);
	}
    else
	{
	var found = false;
	for (var i in l.Values)
	    {
	    if (l.Values[i].value == l.value)
		{
		found = true;
		dd_select_item(l, i, l.init_items?'additems':'init');
		break;
		}
	    }
	//if (!found && this.invalid_select_default && this.value)
	if (!found && this.invalid_select_default && (!this.form || this.form.mode == 'Modify'))
	    cx_hints_setdefault(this);
	}
    l.init_items = true;
    }

// Event scripts
function dd_mouseout(e)
    {
    var ti=dd_target_img;
    if (ti && ti.dataset?.type === 'thumb' && dd_current)
        return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
    }

function dd_mousemove(e)
    {
    var ti=dd_target_img;
    if (ti != null && ti.dataset?.type === 'thumb' && dd_current && dd_current.composite_enabled !== 'disabled')
        {
        var pl=ti.mainlayer.PaneLayer;
        var v=getClipHeight(pl)-(3*18)-4;
        var new_y=dd_thum_y+(e.pageY-dd_click_y)
	var pl_y = getPageY(pl);
        if (new_y > pl_y+20+v) new_y=pl_y+20+v;
        if (new_y < pl_y+20) new_y=pl_y+20;
        setPageY(ti.thum,new_y);
        var h=dd_current.PaneLayer.h;
        var d=h-getClipHeight(pl)+4;
        if (d<0) d=0;
        dd_incr = (((getRelativeY(ti.thum)-22)/(v-4))*-d)-getRelativeY(dd_current.PaneLayer.ScrLayer);
        dd_scroll(0);
        return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
        }
    if (e.mainlayer && e.mainkind == 'dd')
        {
        cn_activate(e.mainlayer, 'MouseMove');
        dd_cur_mainlayer = null;
        }
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

function dd_mouseover(e)
    {
    if (e.mainlayer && e.mainkind == 'dd')
        {
        cn_activate(e.mainlayer, 'MouseOver');
        dd_cur_mainlayer = e.mainlayer;
        }
    if (e.kind == 'dd_itm' && dd_current && dd_current.composite_enabled=='full')
        {
        dd_lastkey = null;
        dd_highlight_item(dd_current, e.layer.index);
        }
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

function dd_mouseup(e)
    {
    if (e.mainlayer && e.mainkind == 'dd')
        {
        cn_activate(e.mainlayer, 'MouseUp');
	}
    if (dd_timeout != null)
        {
        clearTimeout(dd_timeout);
        dd_timeout = null;
        dd_incr = 0;
        }
    if (dd_target_img != null)
        {
        if (dd_target_img.kind && dd_target_img.kind.slice(0, 2) === 'dd'
	    && (dd_target_img.dataset.type === 'up' || dd_target_img.dataset.type === 'down'))
            {
            pg_set(dd_target_img, 'src', htutil_subst_last(dd_target_img.src, "b.gif"));
            }
        dd_target_img = null;
        }
    if ((e.kind == 'dd' || e.kind == 'ddtxt') && e.mainlayer.composite_enabled != 'disabled')
        {
        dd_toggle(e.mainlayer,false);
        }
    if (e.which == 2 || e.which == 3) return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

function dd_mousedown(e)
    {
    if (e.mainlayer && e.mainkind == 'dd') cn_activate(e.mainlayer, 'MouseDown');
    dd_target_img = e.target;
    if (e.kind == 'dd_itm' && dd_current && dd_current.composite_enabled == 'full')
        {
	var cur = dd_current;
	if(e.which == 2 || e.which == 3)
	    {
	    /*	FIXME
		In NS4 after you have right clicked the widget will not let you select a new item until after
		you have left clicked (which collapses the menu)
		A related issue is that after you right click, the next click outside the widget will be trapped.
	    */
	    e.mainlayer.ifcProbe(ifEvent).Activate('RightClick',{Label:e.mainlayer.Values[e.layer.index].label,Value:e.mainlayer.Values[e.layer.index].value,X:e.pageX, Y:e.pageY});
            dd_select_item(cur, e.layer.index, 'mouse');
            dd_datachange(cur);
	    return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
	    }
	if(e.mainlayer.Mode == 3)
	    {
	    // OSRC-selector dropdown
	    if(e.mainlayer.Values[e.layer.index].osrcindex)
		e.mainlayer.osrc.MoveToRecord(e.mainlayer.Values[e.layer.index].osrcindex); 
	    dd_collapse(cur);
	    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
	    }
	else
	    {
	    dd_select_item(cur, e.layer.index, 'mouse');
	    dd_datachange(cur);
	    }
	if(!cur.form || cur.form.mode != 'Query' || !cur.query_multiselect)
	    dd_collapse(cur);
	else 
	    if (cur.Items[e.layer.index])
		htr_setbgcolor(cur.Items[e.layer.index], cur.hl);

	// Re-select the dropdown
	pg_setkbdfocus(cur, null, null, null);
        }
    else if (e.kind == 'dd_sc')
        {
        switch(e.layer.dataset.type)
            {
            case 'up':
                pg_set(e.layer,'src','/sys/images/ico13c.gif');
                dd_incr = 8;
                dd_scroll();
                dd_timeout = setTimeout(dd_scroll_tm,300);
                break;
            case 'down':
                pg_set(e.layer, 'src', '/sys/images/ico12c.gif');
                dd_incr = -8;
                dd_scroll();
                dd_timeout = setTimeout(dd_scroll_tm,300);
                break;
            case 'track':
                dd_incr = dd_target_img.height+36;
                if (e.pageY > getPageY(dd_target_img.thum)+9) dd_incr = -dd_incr;
                dd_scroll();
                dd_timeout = setTimeout(dd_scroll_tm,300);
                break;
            case 'thumb':
                dd_click_x = e.pageX;
                dd_click_y = e.pageY;
                dd_thum_y = getPageY(dd_target_img.thum);
                break;
            }
        }
    else if ((e.kind == 'dd' || e.kind == 'ddtxt') && e.mainlayer.composite_enabled != 'disabled')
        {
        if (dd_current)
            {
            dd_toggle(dd_current,true);
            dd_collapse(dd_current);
            }
        else
            {
            dd_toggle(e.mainlayer,true);
            dd_expand(e.mainlayer);
            if(e.mainlayer.form)
                e.mainlayer.form.FocusNotify(e.layer);
            }
        }
    if (dd_current && dd_current != e.layer && dd_current.PaneLayer != e.layer && (!e.mainlayer || dd_current != e.mainlayer))
        {
        dd_collapse(dd_current);
        }
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

/** Typically called when the underlying OSRC data is updated. **/
function dd_update(p1)
    {
    var osrc = this.osrc;
    var l = this.mainlayer;
    var targetval;
    //make array of labels and values wnames are irrelevant because there are no corresponding widgets
    var vals = new Array();
    for(var i in osrc.replica)
	{
	var rec = osrc.replica[i];
	for(var k in rec)
	    {
	    if(rec[k].oid == l.fieldname)
		{
		if(i==osrc.CurrentRecord) targetval = vals.length;
		vals[vals.length] = new Object({osrcindex: parseInt(i), label: rec[k].value, value: rec[k].value}); //append object
		break; //don't do duplicates
		}
	    }
	}
    l.additems(l,vals);
    dd_select_item(l,targetval, 'osrc'); //select the correct index
    dd_collapse(this);
    dd_remove_pane(l);
    }

function dd_action_set_group(aparam)
    {
    var oldval = this.value;
    if (!this.allValues) this.allValues = this.Values;
    this.currentGroup = aparam.Group;
    this.currentMin = aparam.Min;
    this.currentMax = aparam.Max;
    dd_collapse(this);
    dd_remove_pane(this);
    this.Values = [];

    // Only show entries matching the specified group
    var new_select = null;
    for(var i=0; i<this.allValues.length; i++)
	{
	if (typeof this.currentGroup == 'undefined' || this.currentGroup === null || this.allValues[i].grp === null || this.currentGroup == this.allValues[i].grp)
	    {
	    if (typeof aparam.Min == 'undefined' || aparam.Min === null || aparam.Min <= this.allValues[i].value)
		{
		if (typeof aparam.Max == 'undefined' || aparam.Max === null || aparam.Max >= this.allValues[i].value)
		    {
		    this.Values.push({label:this.allValues[i].label, value:this.allValues[i].value});
		    if (this.allValues[i].value == oldval)
			new_select = this.Values.length - 1;
		    }
		}
	    }
	}
    if (new_select !== null)
	dd_select_item(this, new_select, 'grp');
    }

function dd_clear_layers()
    {
    var vals = new Array();
    var l = this.mainlayer;
    l.additems(l,vals);
    }

function dd_changemode()
    {
    if(this.form.mode == "Query")
	{
	this.selectedItems = null;
	}
    else if (this.form.mode == "View" || this.form.mode == "NoData")
	{
	//unselect items
	this.selectedItems = null;
	for(var k in this.Items)
	    {
	    htr_setbgcolor(this.Items[k],this.bg);
	    }
	}
    }

function dd_sql_loaded()
    {
    var dd = this.dd;
    var rows = htr_parselinks(pg_links(this));
    var items = [];

    // For Positional, the params are: label, value, selected, group, hidden.
    for(var r in rows)
	{
	var row = rows[r];
	var item = {};
	for(var c in row)
	    {
	    var col = row[c];
	    switch(c)
		{
		case 'label': item.label = col.value; break;
		case 'value': item.value = col.value; break;
		case 'selected': item.sel = col.value; break;
		case 'grp': item.grp = col.value; break;
		case 'hidden': item.hide = col.value; break;
		}
	    }
	items.push(item);
	}
    dd.additems(dd,items);
    dd_collapse(dd);
    dd_remove_pane(dd);
    dd.ifcProbe(ifAction).Invoke("SetGroup", {Group:dd.currentGroup, Min:dd.currentMin, Max:dd.currentMax});
    }

function dd_action_set_items(aparam)
    {
    if (aparam.SQL)
	{
	if (!this.sql_loader)
	    {
	    this.sql_loader = htr_new_loader(this);
	    this.sql_loader.dd = this;
	    this.sql_loader.dd_sql_loaded = dd_sql_loaded;
	    htr_setvisibility(this.sql_loader, 'hidden');
	    }

	var rowlimit = parseInt(aparam.RowLimit)?parseInt(aparam.RowLimit):100;

	var url = "/?cx__akey=" + akey + "&ls__mode=query&ls__rowcount=" + rowlimit + "&ls__sql=" + htutil_escape(aparam.SQL);
	pg_serialized_load(this.sql_loader, url, dd_sql_loaded);
	}
    else
	{
	this.additems(this, []);
	}
    }

function dd_cb_getsql(attr)
    {
    return this.SQL;
    }

function dd_cb_setsql(attr, val)
    {
    this.ifcProbe(ifAction).Invoke('SetItems', {SQL:val});
    return;
    }

function dd_cb_reveal(e)
    {
    switch (e.eventName) 
	{
	case 'Reveal':
	    if (this.form)
		this.form.Reveal(this,e);
	    else if (this.osrc)
		this.osrc.Reveal(this);
	    break;
	case 'Obscure':
	    // yes the below is correct. API is different between form and osrc.
	    if (this.form)
		this.form.Reveal(this,e);
	    else if (this.osrc)
		this.osrc.Obscure(this);
	    break;
	case 'RevealCheck':
	case 'ObscureCheck':
	    if (this.form)
		this.form.Reveal(this,e);
	    else
		pg_reveal_check_ok(e);
	    break;
	}

    return true;
    }

function dd_setenable(v)
    {
    if (v != 'full' && v != 'readonly' && v != 'disabled')
	return this.enabled;
    this.enabled = v;
    this.update_enabled();
    return this.enabled;
    }

function dd_update_enabled()
    {
    var new_composite_enabled;
    if (this.enabled == 'full' && this.user_enabled == 'full')
	{
	pg_images(this)[0].src = '/sys/images/ico15b.gif';
	htr_setbgcolor(this, this.bg);
	this.keyhandler = dd_keyhandler;
	new_composite_enabled = 'full';
	}
    else if (this.enabled == 'disabled' || this.user_enabled == 'disabled')
	{
	if (dd_current) dd_collapse(dd_current);
	pg_images(this)[0].src = '/sys/images/ico15a.gif';
	htr_setbgcolor(this, "#e0e0e0");
	this.keyhandler = null;
	new_composite_enabled = 'disabled';
	}
    else
	{
	pg_images(this)[0].src = '/sys/images/ico15b.gif';
	htr_setbgcolor(this, "#e0e0e0");
	this.keyhandler = null;
	new_composite_enabled = 'readonly';
	}
    if (this.composite_enabled != new_composite_enabled)
	{
	this.composite_enabled = this.ifcProbe(ifValue).Changing('enabled', new_composite_enabled, true, this.composite_enabled, true);
	}
    }

// Getter and setter for client dynamic properties.  We allow setting a
// 'user defined' enabled value but return a composite of that and the
// form-driven enabled value.
function dd_get_enabled(prop)
    {
    if (prop == 'enabled')
	return this.composite_enabled;
    else
	return null;
    }
function dd_set_enabled(prop, v)
    {
    if (prop == 'enabled')
	{
	if (v == 'full' || v == 'readonly' || v == 'disabled')
	    {
	    this.user_enabled = v;
	    this.update_enabled();
	    }
	return this.user_enabled;
	}
    }
function dd_user_enable()
    {
    this.user_enabled = 'full';
    this.update_enabled();
    }
function dd_user_disable()
    {
    this.user_enabled = 'disabled';
    this.update_enabled();
    }

function dd_deinit()
    {
    dd_collapse(this);
    dd_remove_pane(this);
    htr_unwatch_size(this);
    htr_unwatch_place(this);
    pg_removearea(this.area);
    if (this.form)
	this.form.DeRegister(this);
    if (dd_current == this)
	dd_current = null;
    }

function dd_init(param)
    {
    var l = param.layer;
    l.NumDisplay = param.numDisplay;
    l.Mode = param.mode;
    l.SQL = param.sql;
    l.VisLayer = param.c1;
    l.HidLayer = param.c2;
    htr_init_layer(l.VisLayer, l, 'ddtxt');
    htr_init_layer(l.HidLayer, l, 'ddtxt');
    ifc_init_widget(l);
    l.VisLayer.index = null;
    l.HidLayer.index = null;
    l.Items = new Array();
    l.Values = [];
    if (l.NumDisplay < 5)
	{
	l.NumDisplay = 5;
	}
    l.setvalue   = dd_setvalue;
    l.getvalue   = dd_getvalue;
    l.enable     = dd_enable;
    l.readonly   = dd_readonly;
    l.disable    = dd_disable;
    l.clearvalue = dd_clearvalue;
    l.resetvalue = dd_resetvalue;
    l.keyhandler = dd_keyhandler;
    l.additems = dd_add_items;
    l.destroy_widget = dd_deinit;

    if(l.Mode == 3)
	{
	if (param.osrc)
	    l.osrc = wgtrGetNode(l, param.osrc);
	else
	    l.osrc = wgtrFindContainer(l, "widget/osrc");
        if(!l.osrc)
	    {
	    alert("Drop Down in objectsource mode needs to be inside an osrc widget!");
	    }
	l.osrc.Register(l);
	l.IsDiscardReady=new Function('return true;');
	l.IsUnsaved = false;
	l.DataAvailable=dd_clear_layers;
	l.ObjectAvailable=dd_update;
	l.ReplicaMoved=dd_update;
	l.OperationComplete=new Function();
	l.ObjectDeleted=dd_update;
	l.ObjectCreated=dd_update;
	//l.ObjectModified=dd_object_modified;
	}
    l.losefocushandler = dd_losefocus;
    l.getfocushandler = dd_getfocus;
    l.bg = htr_extract_bgcolor(param.background);
    l.hl = param.highlight;
    l.fieldname = param.fieldname;
    l.enabled = 'full';
    l.user_enabled = 'full';
    l.composite_enabled = 'full';
    l.setenable = dd_setenable;
    l.update_enabled = dd_update_enabled;
    if (l.Mode != 3)
	{
	if (param.form)
	    l.form = wgtrGetNode(l, param.form);
	else
	    l.form = wgtrFindContainer(l,"widget/form");
	}
    l.query_multiselect = param.qms;
    l.invalid_select_default = param.ivs;
    l.value = null;
    l.label = null;
    htr_init_layer(l,l,'dd');
    htutil_tag_images(l,'dd',l,l);
    var imgs = pg_images(l);
    for(var i = 0; i<imgs.length; i++)
	{
	if (imgs[i].src.substr(-14, 6) == 'dkgrey')
	    imgs[i].downimg = true;
	else if (imgs[i].src.substr(-13,5) == 'white')
	    imgs[i].upimg = true;
	}
    if (l.form) l.form.Register(l);
    l.init_items = false;

    // Setup getters for widths and heights.
    const width_ratio = (param.popup_width > 0 && param.width > 0) ? (param.popup_width / param.width) : 1;
    Object.defineProperties(l, {
	w: {
	    get() { return getRelativeW(l); },
	    configurable: true,
	    enumerable: true,
	},
	h: {
	    get() { return getRelativeH(l); },
	    configurable: true,
	    enumerable: true,
	},
	popup_width: {
	    get() { return Math.round(l.w * width_ratio); },
	    configurable: true,
	    enumerable: true,
	},
    });

    // Setup the hover area.
    l.area = pg_addarea(l, -1, -1, () => l.w + 3, () => l.h + 3, 'dd', 'dd', 3);

    // Set up responsive resizing.
    htr_watch_size(l, dd_resize_open);
    htr_watch_place(l, dd_reposition);

    // Events
    var ie = l.ifcProbeAdd(ifEvent);
    ie.Add("MouseDown");
    ie.Add("MouseUp");
    ie.Add("MouseOver");
    ie.Add("MouseMove");
    ie.Add("DataChange");
    ie.Add("DataModify");
    ie.Add("GetFocus");
    ie.Add("LoseFocus");
    ie.Add("RightClick");

    var ia = l.ifcProbeAdd(ifAction);
    ia.Add("SetValue", dd_action_set_value);
    ia.Add("SetGroup", dd_action_set_group);
    ia.Add("SetItems", dd_action_set_items);
    ia.Add("ClearItems", dd_clear_layers);
    ia.Add("Enable", dd_user_enable);
    ia.Add("Disable", dd_user_disable);

    var iv = l.ifcProbeAdd(ifValue);
    iv.Add("sql", dd_cb_getsql, dd_cb_setsql);
    iv.Add("value", "value");
    iv.Add("label", "label");
    iv.Add("enabled", dd_get_enabled, dd_set_enabled);

    if (l.form)
	{
	l.form.ifcProbe(ifEvent).Hook('StatusChange',dd_changemode,l);
	}

    if (l.form || l.osrc)
	{
	l.Reveal = dd_cb_reveal;
	if (pg_reveal_register_listener(l)) 
	    {
	    // already visible
	    if (l.form)
		l.form.Reveal(l, { eventName:'Reveal' });
	    else
		l.osrc.Reveal(l, { eventName:'Reveal' });
	    }
	}

    return l;
    }

// Load indication
if (window.pg_scripts) pg_scripts['htdrv_dropdown.js'] = true;
