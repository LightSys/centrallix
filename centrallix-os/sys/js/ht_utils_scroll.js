// Copyright (C) 2026 LightSys Technology Services, Inc.
//
// You may use these files and this library under the terms of the
// GNU Lesser General Public License, Version 2.1, contained in the
// included file "COPYING" or http://www.gnu.org/licenses/lgpl.txt.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU Lesser General Public License for more details.

/*** Vertical scrolling for widgets whose content can be taller than their
 *** visible area.  A scroller draws the scrollbar (buttons, track, and a
 *** proportional thumb) and handles touch with momentum, plus the wheel and
 *** keyboard while the mouse is over its widget.  Drivers that use it call
 *** htrAddScrollSupport() on the server.
 ***/


/** ===== Config ===== **/

const scr_size = 18;			/* Size (in px) of the bar's width, its buttons, and the smallest thumb. */
const scr_line_height = 16;		/* Default distance (in px) of one line (for buttons, arrow keys, wheel lines). */
const scr_repeat_delay = 300;		/* How long (in ms) a pressed button or track waits before repeating. */
const scr_repeat_interval = 50;		/* Time (in ms) between repeats while a button or track is held. */
const scr_anim_time = 250;		/* Duration (in ms) of animated scrolling. */
const scr_momentum_time = 200;		/* How long (in ms) a touch flick keeps scrolling at its release speed. */
const scr_momentum_timeout = 100;	/* Time (in ms) after which a touch that stopped moving has no momentum. */
const scr_demand_opacity = 0.33;	/* Opacity of an on-demand bar while the mouse is not over its widget. */


/** ===== Globals ===== **/

let scr_drag = null;			/* The thumb drag in progress, as { sc, offset }, or null. */
let scr_pressed = null;			/* The pressed button image, or null. */
let scr_repeat_timer = undefined;	/* Timer id for a press-and-hold repeat (undefined if none is active). */
let scr_recently_hovered = [];		/* Scrollers under the mouse, innermost first. */
const scr_touches = new Map();		/* Touches scrolling a scroller, as { sc, y, ts, speed }, by identifier. */


/** ===== Scroller ===== **/

/*** Creates a scroller for a widget.
 ***
 *** The content is either a DOM element, which the scroller moves, or an
 *** object for content the widget moves itself:
 ***   height()            Total content height in px (may be an estimate).
 ***   pos()               Current scroll position in px.
 ***   move(pos, animate)  Scrolls to pos, which is within [0, Max()].  The
 ***                       widget calls Update() whenever height() or pos()
 ***                       changes for reasons of its own.
 ***
 *** @param widget The widget node.  This library raises Scroll and Wheel
 ***     events on this object (if it declares them).
 *** @param root The widget's element.  The bar is appended to it.  While the
 ***     mouse is anywhere inside it, the wheel and keys scroll this widget.
 *** @param viewport The element whose height is the visible height of the
 ***     content (default: root).
 *** @param bar_css CSS properties (in JS style names) that place the 18px
 ***     wide bar within root.
 *** @param content { element, height() } for an element at the top of the
 ***     viewport that the scroller moves, or { height(), pos(), move() }.
 *** @param line_height Distance, in px, of one line (default 16).
 *** @param show_bar 'always' (default), 'demand' to show the bar only while
 ***     the content overflows and dim it unless the mouse is over root,
 ***     or 'never'.
 *** @returns The scroller.
 ***/
function scr_new({
	widget,
	root,
	viewport = root,
	bar_css,
	content,
	line_height = scr_line_height,
	show_bar = 'always'
    })
    {
    if (!content.element === !content.move)
	throw new Error("Failed to create scroller: content must have exactly one of element or move().");
    if (!['always', 'demand', 'never'].includes(show_bar))
	throw new Error("Failed to create scroller: unknown show_bar '" + show_bar + "'.");

    const sc = { widget, root, viewport, line_height, show_bar };
    sc.hovered = false;
    /** The scroller moves element content; the widget moves other content. **/
    sc.content = (content.element)
	? scr_element_content(sc, content)
	: { ...content, drawn: content.pos, fit: () => {}, stop: () => {} };

    /** Build the bar. **/
    sc.bar   = scr_new_part(sc, 'div', 'bar',   bar_css);
    sc.up    = scr_new_part(sc, 'img', 'up',    { left: '0px', top: '0px', height: scr_size + 'px', cursor: 'pointer' });
    sc.track = scr_new_part(sc, 'div', 'track', { left: '0px', top: scr_size + 'px', bottom: scr_size + 'px' });
    sc.down  = scr_new_part(sc, 'img', 'down',  { left: '0px', bottom: '0px', height: scr_size + 'px', cursor: 'pointer' });
    sc.thumb = scr_new_part(sc, 'div', 'thumb',	{ left: '0px', boxSizing: 'border-box', border: '1px solid', borderColor: 'white gray gray white' });
    sc.up.src = '/sys/images/ico13b.gif';
    sc.down.src = '/sys/images/ico12b.gif';
    sc.bar.style.userSelect = 'none';
    sc.bar.append(sc.up, sc.track, sc.down, sc.thumb);
    root.appendChild(sc.bar);
    if (show_bar === 'never') sc.bar.style.display = 'none';
    if (show_bar === 'demand') sc.bar.style.transition = 'opacity 150ms linear';

    /** Methods. **/
    sc.Height = () => sc.content.height();
    sc.Visible = () => viewport.clientHeight;
    sc.Max = () => Math.max(0, sc.Height() - sc.Visible());
    sc.Pos = () => sc.content.pos();
    sc.ScrollTo = scr_scroll_to;
    sc.ScrollBy = (dist, animate = false) => sc.ScrollTo(sc.Pos() + dist, animate);
    sc.Page = (dir) => sc.ScrollBy(dir * Math.max(sc.line_height, sc.Visible() - sc.line_height), true);
    sc.RevealRange = scr_reveal_range;
    sc.Reveal = scr_reveal;
    sc.Update = scr_update;
    sc.Destroy = scr_destroy;

    root.__scr = sc;
    sc.Update();
    return sc;
    }

/** Creates the bar or one of its parts: an absolutely positioned, 18px wide element. **/
function scr_new_part(sc, tag, type, css)
    {
    const part = document.createElement(tag);
    htr_init_layer(part, sc.widget, 'scr');
    part.scroller = sc;
    part.dataset.type = type;
    if (tag === 'img') part.draggable = false;
    Object.assign(part.style, { position: 'absolute', width: scr_size + 'px' }, css);
    return part;
    }

/*** Scrolls to a position, clamped to the content.
 ***
 *** @param pos The new scroll position, in px.
 *** @param animate Whether to animate the move.
 ***/
function scr_scroll_to(pos, animate = false)
    {
    const old_pos = this.Pos();
    const new_pos = Math.clamp(0, pos, this.Max());

    this.content.move(new_pos, animate);
    this.Update(animate);
    htr_place_all();

    if (new_pos !== old_pos) scr_queue_scroll_event(this, old_pos);
    }

/*** Scrolls as little as possible to show a range of the content, showing
 *** its start if it is taller than the visible area.
 ***
 *** @param start The top of the range, in px from the top of the content.
 *** @param end The bottom of the range.
 *** @param animate Whether to animate the move.
 ***/
function scr_reveal_range(start, end, animate = false)
    {
    this.ScrollTo(Math.clamp(end - this.Visible(), this.Pos(), start), animate);
    }

/*** Scrolls as little as possible to show an element inside the content.
 ***
 *** @param el The element.
 *** @param animate Whether to animate the move.
 ***/
function scr_reveal(el, animate = false)
    {
    const rect = getPageRect(el);
    const start = rect.top - getPageRect(this.viewport).top + this.content.drawn();
    this.RevealRange(start, start + rect.height, animate);
    }

/*** Redraws the bar after the content or the widget changed size, or after
 *** content the widget moves itself changed position.
 ***
 *** @param animate Whether to animate the thumb.
 ***/
function scr_update(animate = false)
    {
    this.content.fit();
    scr_draw(this, animate);
    }

/** Removes a scroller's bar and stops all of its input handling. **/
function scr_destroy()
    {
    this.content.stop();
    this.bar.remove();
    delete this.root.__scr;
    scr_recently_hovered = scr_recently_hovered.filter((sc) => sc !== this);
    if (scr_drag?.sc === this) scr_drag = null;
    if (scr_pressed?.scroller === this) scr_stop_press();
    for (const [id, touch] of scr_touches)
	if (touch.sc === this) scr_touches.delete(id);
    }

/*** Implements the content interface (height(), pos(), move(); see scr_new())
 *** for widgets that pass { element, height } and let the scroller move the
 *** element.  Moves animate frame by frame, so the thumb and nodes anchored
 *** to the content follow scrolling.
 ***
 *** It also implements the library-internal parts of the interface, which
 *** scr_new() fills in for widget-moved content:
 ***   drawn()  Position drawn now, which differs from pos() mid-animation.
 ***   fit()    Scrolls back if the content shrank below the position.
 ***   stop()   Stops any animation.
 ***
 *** @param sc The scroller.
 *** @param element The element, at the top of the viewport.
 *** @param height Returns the content's height, in px.
 *** @returns The content.
 ***/
function scr_element_content(sc, { element, height })
    {
    /** pos is the scroll target; shown is where the element is drawn now. **/
    let pos = -getRelativeY(element);
    let shown = pos;
    let anim = undefined;

    /** Draws the element at a position, then the bar and anything anchored to it. **/
    const draw = (y) =>
	{
	shown = y;
	setRelativeY(element, -Math.round(y));
	scr_draw(sc, false);
	htr_place_all();
	};

    const stop = () =>
	{
	cancelAnimationFrame(anim);
	anim = undefined;
	};

    const move = (new_pos, animate) =>
	{
	pos = new_pos;
	stop();
	if (!animate) return draw(pos);

	const from = shown;
	const start = performance.now();
	const step = (now) =>
	    {
	    const t = Math.clamp(0, (now - start) / scr_anim_time, 1);
	    anim = (t < 1) ? requestAnimationFrame(step) : undefined;
	    draw(from + (pos - from) * scr_ease(t));
	    };
	anim = requestAnimationFrame(step);
	};

    const fit = () =>
	{
	if (pos > sc.Max()) move(sc.Max(), false);
	};

    return { height, pos: () => pos, drawn: () => shown, move, fit, stop };
    }

/*** The easing curve for animated scrolling (ease-out cubic).
 ***
 *** @param t Elapsed fraction of the animation, from 0 to 1.
 *** @returns The fraction of the distance covered.
 ***/
function scr_ease(t)
    {
    return 1 - (1 - t) ** 3;
    }

/** CSS equivalent of scr_ease(). **/
const scr_ease_css = 'cubic-bezier(0.33, 1, 0.68, 1)';

/*** Computes the thumb's place in the bar for a scroll position.
 ***
 *** @returns { track, top, height } in px, where track is the space between
 ***     the buttons, or null if the bar has no room for a thumb.
 ***/
function scr_thumb_geom(sc, pos)
    {
    const track = sc.bar.clientHeight - 2 * scr_size;
    if (track <= 0) return null;
    const visible = sc.Visible();
    const height = sc.Height();
    const max = Math.max(0, height - visible);
    const thumb_h = (max > 0) ? Math.clamp(Math.min(scr_size, track), track * visible / height, track) : track;
    const top = scr_size + ((max > 0) ? (track - thumb_h) * Math.clamp(0, pos / max, 1) : 0);
    return { track, top, height: thumb_h };
    }

/** Draws the bar's visibility and thumb. **/
function scr_draw(sc, animate)
    {
    if (sc.show_bar === 'never') return;

    /** Show an on-demand bar only when needed, dimmed unless hovered. **/
    if (sc.show_bar === 'demand')
	{
	htr_setvisibility(sc.bar, (sc.Max() > 0) ? 'inherit' : 'hidden');
	sc.bar.style.opacity = (sc.hovered) ? 1 : scr_demand_opacity;
	}

    /** A dragged thumb follows the mouse. **/
    if (scr_drag?.sc === sc) return;

    /** Place the thumb. **/
    const geom = scr_thumb_geom(sc, sc.content.drawn());
    if (!geom) return;
    sc.thumb.style.transition = (animate) ? `top ${scr_anim_time}ms ${scr_ease_css}, height ${scr_anim_time}ms ${scr_ease_css}` : '';
    sc.thumb.style.top = geom.top + 'px';
    sc.thumb.style.height = geom.height + 'px';
    }

/*** Raises the widget's Scroll event, if it declares one, after the page
 *** repaints.  Moves before then are combined into one event.
 ***
 *** @param old_pos The scroll position before the move.
 ***/
function scr_queue_scroll_event(sc, old_pos)
    {
    if (!sc.widget.ifcProbe(ifEvent)?.Exists('Scroll')) return;

    const percent = (pos) =>
	{
	const max = sc.Max();
	return (max > 0) ? Math.clamp(0, pos / max, 1) * 100 : 0;
	};
    if (sc.scroll_event_from !== undefined) return;
    sc.scroll_event_from = percent(old_pos);
    setTimeout(() =>
	{
	const Percent = percent(sc.Pos());
	const Change = Percent - sc.scroll_event_from;
	sc.scroll_event_from = undefined;
	cn_activate(sc.widget, 'Scroll', { Percent, Change });
	}, 0);
    }

/*** Implements a widget's ScrollTo action.  The params, in priority order:
 ***   Offset             Position in px.
 ***   Percent            Position from 0 (top) to 100 (bottom).
 ***   RangeStart/End     A range of the content, in px, to scroll into view.
 *** With none of them, scrolls to the top.
 ***
 *** @param sc The widget's scroller.
 *** @param aparam The action's params.
 ***/
function scr_action_scroll_to(sc, { Percent, Offset, RangeStart, RangeEnd })
    {
    if (Offset !== undefined) sc.ScrollTo(Offset, true);
    else if (Percent !== undefined) sc.ScrollTo(Math.clamp(0, Percent / 100, 1) * sc.Max(), true);
    else if (RangeStart !== undefined && RangeEnd !== undefined) sc.RevealRange(RangeStart, RangeEnd, true);
    else sc.ScrollTo(0, true);
    }


/** ===== Input ===== **/

/*** Finds the scrollers containing a DOM node.
 ***
 *** @returns The scrollers, innermost first.
 ***/
function scr_find(node)
    {
    const found = [];
    for (let n = node; n; n = n.parentNode)
	if (n.__scr) found.push(n.__scr);
    return found;
    }

/** Finds the innermost scroller containing a DOM node that can scroll. **/
function scr_find_scrollable(node)
    {
    return scr_find(node).find((sc) => sc.Max() > 0);
    }

/*** Runs an action now, then repeats it while the mouse button is held:
 *** after the hold delay, once per interval until scr_stop_press().
 ***/
function scr_start_repeat(action)
    {
    action();
    scr_repeat_timer = setTimeout(
	() => scr_repeat_timer = setInterval(action, scr_repeat_interval),
	scr_repeat_delay
    );
    }

/** Stops any repeat and releases any pressed button. **/
function scr_stop_press()
    {
    clearTimeout(scr_repeat_timer);
    clearInterval(scr_repeat_timer);
    scr_repeat_timer = undefined;
    if (scr_pressed)
	{
	scr_pressed.src = scr_pressed.src.replace(/c\.gif$/, 'b.gif');
	scr_pressed = null;
	}
    }

/*** Handles mouse down events anywhere on the page.
 ***
 *** @param e The event that has occurred.
 *** @returns An event result (see ht_render.js).
 ***/
function scr_mousedown(e)
    {
    if (e.kind !== 'scr' || e.Dom2Event.button !== 0)
	return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;

    const part = e.layer;
    const sc = part.scroller;
    switch (part.dataset.type)
	{
	case 'up':
	case 'down':
	    {
	    const dir = (part.dataset.type === 'down') ? 1 : -1;
	    part.src = part.src.replace(/b\.gif$/, 'c.gif');
	    scr_pressed = part;
	    scr_start_repeat(() => sc.ScrollBy(dir * sc.line_height));
	    break;
	    }

	case 'track':
	    {
	    /** Page toward the mouse, stopping when the thumb reaches it. **/
	    const y = e.pageY - getPageRect(sc.bar).top;
	    const geom = scr_thumb_geom(sc, sc.Pos());
	    if (!geom) break;
	    const dir = (y < geom.top) ? -1 : 1;
	    scr_start_repeat(() =>
		{
		const geom = scr_thumb_geom(sc, sc.Pos());
		if (!geom) scr_stop_press();
		else if ((dir < 0) ? (y < geom.top) : (y >= geom.top + geom.height)) sc.Page(dir);
		else scr_stop_press();
		});
	    break;
	    }

	case 'thumb':
	    /** Begin a new scroll drag. **/
	    scr_drag = { sc, offset: e.pageY - getPageRect(sc.thumb).top };
	    sc.thumb.style.transition = '';
	    break;
	}

    return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
    }

/*** Handles mouse move events anywhere on the page.
 ***
 *** @param e The event that has occurred.
 *** @returns An event result (see ht_render.js).
 ***/
function scr_mousemove(e)
    {
    /** Track which scrollers are under the mouse. **/
    const hovered = scr_find(e.target);
    for (const sc of new Set([...scr_recently_hovered, ...hovered]))
	{
	sc.hovered = hovered.includes(sc);
	if (sc.show_bar === 'demand') scr_draw(sc, false);
	}
    scr_recently_hovered = hovered; /* The hover is no longer recent. */

    if (!scr_drag) return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;

    /** Move the dragged thumb, keeping the point that was grabbed. **/
    const { sc, offset } = scr_drag;
    const geom = scr_thumb_geom(sc, sc.Pos());
    if (geom)
	{
	const travel = geom.track - geom.height;
	const top = Math.clamp(scr_size, e.pageY - offset - getPageRect(sc.bar).top, scr_size + travel);
	sc.thumb.style.top = top + 'px';
	if (travel > 0) sc.ScrollTo((top - scr_size) / travel * sc.Max());
	}

    return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
    }

/*** Handles mouse up events anywhere on the page.
 ***
 *** @param e The event that has occurred.
 *** @returns An event result (see ht_render.js).
 ***/
function scr_mouseup(e)
    {
    scr_stop_press();

    /** End any active scroll drag. **/
    if (scr_drag)
	{
	const { sc } = scr_drag;
	scr_drag = null;
	sc.Update();
	}

    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

/*** Handles wheel events anywhere on the page.
 ***
 *** @param e The event that has occurred.
 *** @returns An event result (see ht_render.js).
 ***/
function scr_wheel(e)
    {
    const { ctrlKey, shiftKey, altKey, metaKey, deltaMode, deltaY } = e.Dom2Event;

    /** Raise the Wheel event on every widget under the mouse. **/
    const event_params =
	{
	ctrlKey: +ctrlKey,
	shiftKey: +shiftKey,
	altKey: +altKey,
	metaKey: +metaKey,
	button: e.Dom2Event.button ?? 0
	};
    for (const sc of scr_find(e.target))
	if (sc.widget.ifcProbe(ifEvent)?.Exists('Wheel'))
	    cn_activate(sc.widget, 'Wheel', event_params);

    /** Scroll the innermost scroller that can scroll (unless using ctrl + wheel to zoom). **/
    const sc = scr_find_scrollable(e.target);
    if (!sc || ctrlKey || deltaY === 0)
	return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;

    const unit = [ 1, sc.line_height, sc.Visible() ][deltaMode];
    if (unit === undefined) throw new Error("Failed to scroll: unknown wheel deltaMode " + deltaMode + ".");
    sc.ScrollBy(deltaY * unit);

    return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
    }

/*** Handles key down events anywhere on the page.  Scrolls the innermost
 *** scroller under the mouse unless a control has keyboard focus.
 ***
 *** @param e The event that has occurred.
 *** @returns An event result (see ht_render.js).
 ***/
function scr_keydown(e)
    {
    const sc = scr_recently_hovered.find((sc) => sc.Max() > 0);
    if (pg_curkbdlayer || !sc) return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;

    /** Handle supported keys. **/
    switch (e.Dom2Event.key)
	{
	case 'ArrowUp':   sc.ScrollBy(-sc.line_height);  break;
	case 'ArrowDown': sc.ScrollBy(sc.line_height);   break;
	case 'PageUp':    sc.Page(-1);                   break;
	case 'PageDown':  sc.Page(1);                    break;
	case 'Home':      sc.ScrollTo(0, true);          break;
	case 'End':       sc.ScrollTo(sc.Max(), true);   break;
	default:          return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
	}

    return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
    }

/*** Handles touch start events anywhere on the page.
 ***
 *** @param e The event that has occurred.
 *** @returns An event result (see ht_render.js).
 ***/
function scr_touchstart(e)
    {
    for (const touch of e.Dom2Event.changedTouches)
	{
	const sc = scr_find_scrollable(touch.target);
	if (sc) scr_touches.set(touch.identifier, {
	    sc,
	    y: toLayoutPx(touch.pageY),
	    ts: performance.now(),
	    speed: 0
	});
	}

    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

/*** Handles touch move events anywhere on the page.
 ***
 *** @param e The event that has occurred.
 *** @returns An event result (see ht_render.js).
 ***/
function scr_touchmove(e)
    {
    for (const touch of e.Dom2Event.changedTouches)
	{
	const state = scr_touches.get(touch.identifier);
	if (!state) continue;

	const y = toLayoutPx(touch.pageY);
	const ts = performance.now();
	state.speed = (y - state.y) / (ts - state.ts + 1);
	state.sc.ScrollBy(state.y - y);
	state.y = y;
	state.ts = ts;
	}

    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

/*** Handles touch end events anywhere on the page.  A flick keeps
 *** scrolling, slowing to a stop.
 ***
 *** @param e The event that has occurred.
 *** @returns An event result (see ht_render.js).
 ***/
function scr_touchend(e)
    {
    for (const touch of e.Dom2Event.changedTouches)
	{
	const state = scr_touches.get(touch.identifier);
	if (!state) continue;

	scr_touches.delete(touch.identifier);
	if (performance.now() - state.ts < scr_momentum_timeout)
	    state.sc.ScrollBy(-state.speed * scr_momentum_time, true);
	}

    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

/*** Handles touch cancel events anywhere on the page.
 ***
 *** @param e The event that has occurred.
 *** @returns An event result (see ht_render.js).
 ***/
function scr_touchcancel(e)
    {
    for (const touch of e.Dom2Event.changedTouches)
	scr_touches.delete(touch.identifier);

    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

/** Indicate loading is complete. **/
if (window.pg_scripts) pg_scripts['ht_utils_scroll.js'] = true;
