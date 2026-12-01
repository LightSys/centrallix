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


/** ===== Globals ===== **/

/*** Stores the mainlayer that the mouse is currently over. Equals undefined if
 *** the mouse is not over a scrollpane.
 ***/
let sp_target_mainlayer = undefined;

/*** True if a click might be in progress.
 *** 
 *** A click requires the user to generate a MouseDown event and a MouseUp
 *** event in succession that are both on the scrollpane widget.
 ***/
let sp_click_in_progress = false;


/** Update the scrollbar after the scrollpane is resized. **/
function sp_resize(pane)
    {
    pane.scroller.Update();
    }

function sp_deinit()
    {
    htr_unwatch_size(this);
    this.scroller.Destroy();
    }


function sp_init({ layer: pane, area_name, demand_scrollbar })
    {
    /** Query the area element. **/
    const area = document.getElementById(area_name);
    area.nofocus = true;
    
    /** Init layers and widget. **/
    htr_init_layer(pane, pane, 'sp');
    htr_init_layer(area, pane, 'sp');
    ifc_init_widget(pane);
    pane.area = area;
    
    /** Scan child elements to find the height of the scroll content. **/
    const { top } = getPageRect(area);
    let maxBottom = top;
    for (const child of area.children)
	{
	const { bottom } = getPageRect(child);
	if (bottom > maxBottom) maxBottom = bottom;
	}
    area.content_height = Math.max(0, Math.round(maxBottom - top));
    
    /** Add the scrollbar beside the area. **/
    pane.scroller = scr_new({
	widget: pane,
	root: pane,
	bar_css: { right: '0px', top: '0px', bottom: '0px', zIndex: (parseInt(getComputedStyle(area).zIndex) || 0) + 1 },
	content: { element: area, height: () => area.content_height },
	show_bar: (demand_scrollbar) ? 'demand' : 'always',
	});
    pane.showcontainer = (l) => { pane.scroller.Reveal(l); return true; };
    
    /** Watch the scrollpane so it can update when resized. **/
    htr_watch_size(pane, sp_resize);
    pane.destroy_widget = sp_deinit;
    
    /** Register actions with Centrallix. **/
    const ia = pane.ifcProbeAdd(ifAction);
    ia.Add("ScrollTo", (aparam) => scr_action_scroll_to(pane.scroller, aparam));
    
    /** Register events with the browser. **/
    const ie = pane.ifcProbeAdd(ifEvent);
    ie.Add("Scroll");
    ie.Add("Click");
    ie.Add("Wheel");
    ie.Add("MouseDown");
    ie.Add("MouseUp");
    ie.Add("MouseOver");
    ie.Add("MouseOut");
    ie.Add("MouseMove");
    
    /** Watch for changes in content height. **/
    if (cx__capabilities.Dom0IE)
	{
	area.runtimeStyle.clip.pane = pane;
	// how to watch this in IE?
	area.runtimeStyle.clip.onpropertychange = sp_WatchHeight;
	}
    else
	{
	area.clip.pane = pane;
	area.clip.watch("height", sp_WatchHeight);
	}
    }


/*** Update the scrollpane to handle the height of its contained content
 *** (aka. its child widgets) changing.
 *** 
 *** @param property Unused
 *** @param old_value The old height of the child content (unused).
 *** @param new_value The new height of the child content.
 ***/
function sp_WatchHeight(property, old_value, new_value)
    {
    const { pane } = this;
    
    /** Handle legacy Internet Explorer behavior. **/
    if (cx__capabilities.Dom0IE)
	new_value = htr_get_watch_newval(window.event);

    /** Update the content height, the scrollbar, and anything anchored to the content. **/
    pane.area.content_height = new_value;
    pane.scroller.Update();
    htr_place_all();
    
    return new_value;
    }

/*** Maps an event object into the params that should be used when propagating
 *** the event into centrallix.
 *** 
 *** @param event The event being converted.
 *** @returns An object to use as params for the centrallix event.
 ***/
function sp_get_event_params(event)
    {
    const { ctrlKey, shiftKey, altKey, metaKey, button } = event.Dom2Event;
    return {
	ctrlKey: (ctrlKey) ? 1 : 0,
	shiftKey: (shiftKey) ? 1 : 0,
	altKey: (altKey) ? 1 : 0,
	metaKey: (metaKey) ? 1 : 0,
	button,
    };
    }

/*** Extract a node from an event, then traverse up the parent tree of the node
 *** to search for a valid pane from a scrollpane widget, returning undefined
 *** if it cannot be found.
 *** 
 *** @param event The event in which to search for the pane.
 *** @returns The scrollpane, if it can be found, or undefined otherwise.
 ***/
function sp_get_pane(event)
    {
    let pane = event.target ?? event.mainlayer ?? event.layer;
    if (!pane) console.warn("sp_get_pane() failed to find pane in event:", event);
    
    /** Search for a scrollpane element in the parent tree. **/
    while (pane)
	{
	if (!pane) break;
	const { id } = pane;
	
	if (id && id.startsWith('sp') && id.endsWith('pane'))
	    {
	    /** We found it. **/
	    return pane;
	    }
	
	/** Traverse up the parent tree. **/
	pane = pane.parentElement;
	}
    
    /** Explicitly return undefined to avoid JIT deoptimization. **/
    return undefined;
    }
    

/*** Handles mouse down events anywhere on the page.
 *** 
 *** @param e The event that has occurred.
 *** @returns An event result (see ht_render.js).
 ***/
function sp_mousedown(e)
    {
    /** Ignore events with no target or events from other DOM nodes. **/
    if (!e.target || e.kind !== 'sp')
	return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    
    /** Trigger Centrallix events. **/
    cn_activate(e.mainlayer, 'MouseDown', sp_get_event_params(e));
    
    /*** The user clicked on the widget (not its scrollbar), so track that
     *** a click might be in progress.
     ***/
    sp_click_in_progress = true;
    
    /** Ignore the event. **/
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

/*** Handles mouse move events anywhere on the page.
 *** 
 *** @param e The event that has occurred.
 *** @returns An event result (see ht_render.js).
 ***/
function sp_mousemove(e)
    {
    /** Trigger Centrallix events. **/
    const pane = sp_get_pane(e);
    if (pane) cn_activate(pane, 'MouseMove');
    
    /** Monitor events on other DOM nodes to detect MouseOut. **/
    if (!pane && sp_target_mainlayer)
	{
	/** Mouse out has occurred, ending the mouse over. **/
	cn_activate(sp_target_mainlayer, 'MouseOut');
	sp_target_mainlayer = undefined;
	}
    
    /** Continue the event. **/
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

/*** Handles mouse up events anywhere on the page.
 *** 
 *** @param e The event that has occurred.
 *** @returns An event result (see ht_render.js).
 ***/
function sp_mouseup(e)
    {
    /** Trigger Centrallix events. **/
    if (e.kind === 'sp')
	{
	const params = sp_get_event_params(e);
	cn_activate(e.mainlayer, 'MouseUp', params);
	if (sp_click_in_progress)
	    cn_activate(e.mainlayer, 'Click', params);
	}
    
    /** A click is no longer in progress. **/
    sp_click_in_progress = false;
    
    /** Continue the event. **/
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

/*** Handles mouse over events anywhere on the page.
 *** 
 *** @param e The event that has occurred.
 *** @returns An event result (see ht_render.js).
 ***/
function sp_mouseover(e)
    {
    /** Check for mouse over on an sp element. **/
    if (!sp_target_mainlayer && e.kind === 'sp')
	{
	/** Begin a mouse over. **/
	cn_activate(e.mainlayer, 'MouseOver');
	sp_target_mainlayer = e.mainlayer;
	}
    
    /** Continue the event. **/
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

/** Indicate loading is complete. **/
if (window.pg_scripts) pg_scripts['htdrv_scrollpane.js'] = true;
