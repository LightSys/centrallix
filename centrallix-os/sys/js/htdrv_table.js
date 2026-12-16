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

window.tbld_touches = [];
window.tbld_itemlist_drag_table = null;

function tbld_log_status()
    {
    var rowstr = '';
    for(var i in this.rows)
	{
	if (!isNaN(parseInt(i)))
	    rowstr += ('' + i + ' (' + this.rows[i].rownum + '), ');
	}
    console.log('TABLE ' + this.__WgtrName + ': first ' + this.rows.first + ', last ' + this.rows.last + ', lastosrc ' + this.rows.lastosrc + ', firstvis ' + this.rows.firstvis + ', lastvis ' + this.rows.lastvis + ', rows [' + rowstr + ']');
    }

// tbld_format_cell (FormatCell) - This function formats one cell in one row of the
// table, based on the source data and style configuration.
//
function tbld_format_cell(cell, color)
    {
    var txt = '', captxt = '', titletxt = '';
    var imgsrc = '', imgstyle = '';
    var style = 'margin:0px; padding:0px; ';
    var capstyle = 'font-size:80%; margin:2px 0px 0px 0px; padding:0px; ';
    var titlestyle = 'font-size:120%; margin:0px 0px 2px 0px; padding:0px; ';
    var colinfo = this.cols[cell.colnum];

    if (!colinfo.widget || colinfo.widget.visible)
	{
	if (cell.subkind != 'headercell' && colinfo.type != 'check' && colinfo.type != 'image' && colinfo.type != 'checkbox')
	    var str = htutil_encode(String(htutil_obscure(cell.data)), colinfo.wrap != 'no' && colinfo.wrap != 'newline');
	else
	    var str = htutil_encode(String(cell.data), colinfo.wrap != 'no' && colinfo.wrap != 'newline');
	if (colinfo.wrap != 'no')
	    str = htutil_nlbr(str);
	if (cell.subkind != 'headercell' && colinfo.type == 'progress')
	    {
	    // Progress Bar
	    var val = cell.data;
	    if (val !== null)
		{
		var roundto = wgtrGetServerProperty(wgtrFindDescendent(this, this.cols[cell.colnum].name, this.cols[cell.colnum].ns), 'round_to');
		if (!roundto) roundto = 1.0;
		var pad = wgtrGetServerProperty(wgtrFindDescendent(this, this.cols[cell.colnum].name, this.cols[cell.colnum].ns), 'bar_padding');
		if (!pad) pad = 0;
		pad = parseInt(pad);
		var barcolor = wgtrGetServerProperty(wgtrFindDescendent(this, this.cols[cell.colnum].name, this.cols[cell.colnum].ns), 'bar_color');
		if (!barcolor) barcolor = '#a0a0a0';
		barcolor = String(barcolor).replace(/[^a-z0-9A-Z#]/g, "");
		var bartext = wgtrGetServerProperty(wgtrFindDescendent(this, this.cols[cell.colnum].name, this.cols[cell.colnum].ns), 'bar_textcolor');
		if (!bartext) bartext = 'black';
		bartext = String(bartext).replace(/[^a-z0-9A-Z#]/g, "");
		var actpct = '' + (100 * ((val < 0)?0:((val > 1)?1:val))) + '%';
		actpct = String(actpct).replace(/[^0-9.%]/g, "");
		var pct = '' + (Math.round(val * 100 / roundto) * roundto) + '%';
		if (val >= 0.5)
		    {
		    innertxt = pct + ' ';
		    outertxt = '';
		    }
		else
		    {
		    innertxt = ' ';
		    outertxt = ' ' + pct;
		    }
		txt = '<div style="display:inline-block; width:100%;">' +
			  '<div style="display:inline-block; color:' + bartext + '; background-color:' + barcolor + '; padding:' + pad + 'px; text-align:right; min-width:1px; width:' + actpct + ';">' +
			      htutil_encode(innertxt) + 
			  '</div>' +
			  (outertxt?('<span style="padding:' + pad + 'px;">' +
			      htutil_encode(outertxt) + 
			  '</span>'):'') + 
		      '</div>';
		}
	    else
		txt = '';
	    }
	else if (cell.subkind != 'headercell' && colinfo.type == 'itemlist')
	    {
	    // ItemList
	    txt = '';
	    if (cell.data && cell.data != 'null' && cell.data != '')
		{
		// Parse the item separator with proper escape handling
		var sep = colinfo.item_separator || ',';
		var items = this.ParseItemlist(cell, String(cell.data), sep);
		cell.itemlist = items;

		if (items.length > 0)
		    {
		    var item_html = '<div style="display:flex; flex-wrap:wrap; gap:' + (colinfo.item_spacing || 2) + 'px;">';

		    for (var k = 0; k < items.length; k++)
			{
			var item_text = htutil_nlbr(htutil_encode(String(items[k].item), true));

			var item_style = 'display:inline-block; ';
			var item_width = wgtrGetServerProperty(wgtrFindDescendent(cell.table, colinfo.name, colinfo.ns), 'item_width') || 0;
			var item_height = wgtrGetServerProperty(wgtrFindDescendent(cell.table, colinfo.name, colinfo.ns), 'item_height') || 0;
			if (item_width)
			    item_style += 'width:' + item_width + 'px; ';
			if (item_height)
			    item_style += 'height:' + item_height + 'px; overflow:hidden; ';

			// Apply styling from widget properties (including item_wrap)
			//item_style = htutil_encode(item_style + htutil_getstyle(wgtrFindDescendent(cell.table, colinfo.name, colinfo.ns), 'item', {}));
			item_style = item_style + htutil_getstyle(wgtrFindDescendent(cell.table, colinfo.name, colinfo.ns), 'item', {});

			if (colinfo.item_type == 'image')
			    {
			    // Image item, left empty for non-local URLs so divs stay aligned with cell.itemlist
			    var img_url = String(items[k].item);
			    var img_html = '';
			    if (img_url && !(img_url.indexOf(':') >= 0 || img_url.indexOf('//') >= 0 || img_url.charAt(0) != '/'))
				img_html = '<img src="' + img_url.replace(/&/g, '&amp;').replace(/"/g, '&quot;') + '" style="max-width:100%; max-height:100%;">';
			    item_html += '<div style="' + item_style + '">' + img_html + '</div>';
			    }
			else
			    {
			    // Text item (default)
			    item_html += '<div style="' + item_style + '">' + item_text + '</div>';
			    }
			}

		    item_html += '</div>';
		    txt = item_html;
		    }
		}
	    }
	else if (cell.subkind != 'headercell' && colinfo.type == 'checkbox')
	    {
	    // Checkbox
	    var sl = str.toLowerCase();
	    if (sl == 'n' || sl == 'no' || sl == 'off' || sl == 'false' || str == '0' || str == '' || str == 'null')
		txt = '<img width="16" height="16" src="/sys/images/checkbox_unchecked.png">';
	    else
		txt = '<img width="16" height="16" src="/sys/images/checkbox_checked.png">';
	    }
	else if (cell.subkind != 'headercell' && colinfo.type == 'check')
	    {
	    // Checkmark
	    var sl = str.toLowerCase();
	    if (sl == 'n' || sl == 'no' || sl == 'off' || sl == 'false' || str == '0' || str == '' || str == 'null')
		txt = '<img width="16" height="16" src="/sys/images/tbl_dash.gif">';
	    else
		txt = '<img width="16" height="16" src="/sys/images/tbl_check.gif">';
	    }
	else if (cell.subkind != 'headercell' && colinfo.type == 'image')
	    {
	    // Image
	    if (!(str.indexOf(':') >= 0 || str.indexOf('//') >= 0 || str.charAt(0) != '/'))
		{
		imgsrc = cell.data;
		if (colinfo.image_maxwidth) imgstyle += 'max-width:' + colinfo.image_maxwidth + 'px; ';
		if (colinfo.image_maxheight) imgstyle += 'max-height:' + colinfo.image_maxheight + 'px; ';
		imgstyle += htutil_getstyle(wgtrFindDescendent(this, colinfo.name, colinfo.ns), 'image', {} );
		}
	    }
	else
	    {
	    // Text
	    txt = '<span onclick="void 0">' + str + '</span>';
	    }
	style += htutil_getstyle(wgtrFindDescendent(this,colinfo.name,colinfo.ns), null, {textcolor: color});
	if (cell.capdata)
	    {
	    // Caption (added to any of the above types)
	    captxt = '<span onclick="void 0">' + htutil_encode(htutil_obscure(cell.capdata), colinfo.wrap != 'no' && colinfo.wrap != 'newline') + '</span>';
	    if (colinfo.wrap != 'no')
		captxt = htutil_nlbr(captxt);
	    capstyle += htutil_getstyle(wgtrFindDescendent(this,colinfo.name,colinfo.ns), "caption", {textcolor: color});
	    }
	if (cell.titledata)
	    {
	    titletxt = '<span onclick="void 0">' + htutil_encode(htutil_obscure(cell.titledata), colinfo.wrap != 'no' && colinfo.wrap != 'newline') + '</span>';
	    if (colinfo.wrap != 'no')
		titletxt = htutil_nlbr(titletxt);
	    titlestyle += htutil_getstyle(wgtrFindDescendent(this,colinfo.name,colinfo.ns), "title", {textcolor: color});
	    }
	}

    // If style or content has changed, then update it.
    if (txt != cell.content || captxt != cell.capcontent || titletxt != cell.titlecontent || style != cell.cxstyle || capstyle != cell.cxcapstyle || titlestyle != cell.cxtitlestyle || imgsrc != cell.imgsrc || imgstyle != cell.imgstyle)
	{
	// Build the paragraph elements of the cell
	var t_p = null;
	var c_p = null;
	if (titletxt)
	    {
	    t_p = document.createElement('p');
	    $(t_p).attr("style", titlestyle);
	    $(t_p).css({'margin':'0px'});
	    $(t_p).append(titletxt);
	    }
	var p = document.createElement('p');
	$(p).attr("style", style);
	$(p).css({'margin':'0px'});
	if (txt)
	    {
	    var tbl = this;
	    $(p).append(txt);
	    $(p).find('div').each(function(i) { this.kind = 'tabledynamic'; this.subkind = 'cell'; this.table = tbl; this.colnum = cell.colnum; this.row = cell.row; this.cell = cell; });
	    }
	if (imgsrc)
	    {
	    var ie = document.createElement('img');
	    $(ie).attr('src', imgsrc);
	    if (imgstyle)
		$(ie).attr('style', imgstyle);
	    $(p).append(ie);
	    }
	if (captxt)
	    {
	    c_p = document.createElement('p');
	    $(c_p).attr("style", capstyle);
	    $(c_p).css({'margin':'0px'});
	    $(c_p).append(captxt);
	    }

	// build the cell
	$(cell).empty();
	if (titletxt)
	    $(cell).append(t_p)
	$(cell).append(p);
	if (captxt)
	    $(cell).append(c_p);

	// Remember the data so we can tell if it changed
	cell.content = txt;
	cell.capcontent = captxt;
	cell.titlecontent = titletxt;
	cell.cxstyle = style;
	cell.cxcapstyle = capstyle;
	cell.cxtitlestyle = titlestyle;
	cell.el_title = t_p;
	cell.el_text = p;
	cell.el_caption = c_p;
	cell.imgsrc = imgsrc;
	cell.imgstyle = imgstyle;

	// If an image, then test for final image loading, and readjust row
	// height once the image is loaded.
	//
	if (cell.firstChild && cell.firstChild.firstChild && cell.firstChild.firstChild.tagName == 'IMG')
	    {
	    var img = cell.firstChild.firstChild;
	    img.layer = cell;
	    $(img).one("load", function()
		{
		var t = this.layer.table;
		var row = this.layer.row;
		var pre_h = $(row).height();
		var upd_rows = [];
		//var disp_rows = [];
		t.UpdateHeight(row);
		if (pre_h != $(row).height() && row.positioned)
		    {
		    for(var i=row.rownum+1; i<=t.rows.last; i++)
			{
			if (t.rows[i])
			    {
			    t.rows[i].positioned = false;
			    upd_rows.push(t.rows[i]);
			    /*if (i <= t.rows.lastvis+1)
				disp_rows.push(t.rows[i]);*/
			    }
			}
		    t.PositionRows(upd_rows);
		    t.DisplayRows(upd_rows);
		    }
		});
	    }
	}
    }


// This function is used to compare two property sheet rows, and is used in
// the sorting process to alphabetize the property sheet items.
//
function tbld_attr_cmp(a, b)
    {
    if (a.oid > b.oid)
	return 1;
    else if (a.oid < b.oid)
	return -1;
    else
	return 0;
    }


// tbld_redraw_all (RedrawAll) - this is the core function that uses the objectsource
// data to create the necessary data rows in the table.
//
function tbld_redraw_all(dataobj, force_datafetch)
    {
    //this.log.push("tbld_redraw_all()");
    var new_rows = [];

    // Note the current record.
    this.cr = this.osrc.CurrentRecord;

    // Presentation mode -- rows or propsheet?
    if (this.datamode == 1)
	{
	if (!dataobj && this.osrc.CurrentRecord && this.osrc.replica[this.osrc.CurrentRecord])
	    dataobj = this.osrc.replica[this.osrc.CurrentRecord];
	// Propsheet mode - build the attr list
	this.attrlist = [];
	for(var j in dataobj)
	    {
	    if (dataobj[j].oid && !dataobj[j].system)
		{
		this.attrlist.push(dataobj[j]);
		}
	    }
	this.attrlist.sort(tbld_attr_cmp);
	this.rows.lastosrc = this.attrlist.length;
	var min = 1;
	var max = this.attrlist.length;
	}
    else
	{
	// Rows mode.  OSRC says it has found the final record?
	if (this.osrc.FinalRecord !== null)
	    this.rows.lastosrc = this.osrc.FinalRecord;
	if (this.rows.lastosrc !== null && this.scroll_maxrec > this.rows.lastosrc)
	    this.scroll_maxrec = this.rows.lastosrc;

	var min = this.osrc.FirstRecord;
	var max = this.osrc.LastRecord;
	}

    // Target rows not in the replica at all (e.g. after a refresh)?  Show the
    // rows starting at the record to restore, or else the current record.
    var anchor = this.scroll_to_rec;
    if (this.datamode != 1 && anchor && !this.osrc.replica[anchor] && (this.rows.lastosrc === null || anchor <= this.rows.lastosrc) && this.target_range.start <= anchor && anchor <= this.target_range.end)
	{
	// The record to come back to is not loaded: fetch it (the rows shown
	// stay until it arrives).
	this.OsrcRequest('ScrollTo', {start:this.target_range.start, end:this.target_range.end});
	}
    else if (this.datamode != 1 && max >= min && (this.target_range.end < min || this.target_range.start > max))
	{
	if (!(anchor >= min && anchor <= max && this.osrc.replica[anchor]))
	    anchor = this.osrc.CurrentRecord;
	if (!(anchor >= min && anchor <= max && this.osrc.replica[anchor]))
	    anchor = min;
	var end = Math.min(anchor + this.rowcache_size - 1, max);
	this.target_range = {start:Math.max(min, Math.min(anchor, end - this.rowcache_size + 1)), end:end};
	this.scroll_to_rec = anchor;
	}

    // A record to scroll to that is no longer in the target was superseded.
    if (this.scroll_to_rec && (this.scroll_to_rec < this.target_range.start || this.scroll_to_rec > this.target_range.end))
	this.scroll_to_rec = null;

    // Draw only one contiguous run of loaded records, so the rows never have
    // gaps.  If none of the target's records are loaded yet, they are still
    // on their way, so keep the rows already shown.
    var draw = {start:this.target_range.start, end:this.target_range.end};
    var waiting = false;
    if (this.datamode != 1)
	{
	var run_start = Math.max(draw.start, min);
	while (run_start <= draw.end && run_start <= max && !this.osrc.replica[run_start])
	    run_start++;
	var run_end = run_start;
	while (run_end < draw.end && run_end < max && this.osrc.replica[run_end+1])
	    run_end++;
	if (run_start <= draw.end && run_start <= max)
	    {
	    draw = {start:run_start, end:run_end};
	    }
	else if (this.rows.first !== null)
	    {
	    draw = {start:this.rows.first, end:this.rows.last};
	    waiting = true;
	    }
	}

    // Target rows don't adjoin the loaded rows?  Start over at the top of the view.
    if (!waiting && this.rows.first !== null && (draw.end < this.rows.first - 1 || draw.start > this.rows.last + 1))
	{
	var old_first = this.rows.first;
	var old_last = this.rows.last;
	for(var i=old_first; i<=old_last; i++)
	    this.RemoveRow(this.rows[i]);
	this.scroll_minheight = null;
	this.scroll_maxheight = null;
	this.scroll_minrec = null;
	this.scroll_maxrec = null;
	}

    // "no data" message?
    var ndm = $(this).children('#ndm');
    if (max >= min)
	{
	ndm.hide();
	}
    else
	{
	ndm.show();
	ndm.text(wgtrGetServerProperty(this,"nodata_message"));
	ndm.css({"top":((this.param_height - ndm.height())/2) + "px", "color":wgtrGetServerProperty(this,"nodata_message_textcolor") });
	}

    // (re)draw the loaded records
    var selected_position_changed = false;
    for(var i=draw.start; i<=draw.end; i++)
	{
	if (i >= min && i <= max && (this.datamode == 1 || this.osrc.replica[i]))
	    {
	    if (!this.rows[i])
		{
		this.rows[i] = this.InstantiateRow(this.scrolldiv,0,0);
		this.rows[i].rownum = i;
		new_rows.push(this.rows[i]);
		}
	    var row = this.rows[i];
	    this.osrc.SetEvalRecord(i);
	    this.SetupRowData(i, false);
	    if (this.cr == i)
		{
		if (this.initselect && this.crname && this.crname != row.name && !selected_position_changed)
		    this.initselect = this.initselect_orig;
		this.crname = null;
		}
		//selected_position_changed = true;
	    //if (this.crname == row.name && this.cr != i)
	//	selected_position_changed = i;
	    var is_selected = this.initselect && i == this.osrc.CurrentRecord && this.newrow_slot === null;
	    this.FormatRow(i, is_selected, false);
	    this.osrc.SetEvalRecord(null);
	    }
	else if (i > 0)
	    {
	    this.RemoveRow(this.rows[i]);
	    }
	}

    // Position and display the new rows
    this.PositionRows(new_rows);
    this.DisplayRows(new_rows);
    if (this.rows.first != null && this.rows.last != null)
	this.RescanRowVisibility();

    // New-row placeholder waiting to be shown (also when there are no rows)?
    if (this.newrow_slot !== null && !this.newrow && this.PlaceNewRow())
	return;

    if (this.rows.first === null)
	{
	this.OsrcDispatch();
	return;
	}

    // Remove unneeded rows
    if (this.rows.first != null)
	{
	for(var i=this.rows.first; i<draw.start && i<=this.rows.last; i++)
	    this.RemoveRow(this.rows[i]);
	}
    if (this.rows.last != null)
	{
	for(var i=this.rows.last; i>draw.end && i>=this.rows.first; i--)
	    this.RemoveRow(this.rows[i]);
	}

    // Let OSRC know that we're showing these records, so they don't disappear
    // out from under us.
    if (this.datamode != 1)
	this.osrc.SetViewRange(this, this.rows.first, this.rows.last);

    // If selection changed, re-select the selected row by name
    //if (selected_position_changed)
//	{
//	this.osrc.MoveToRecord(selected_position_changed);
//	}

    // Waiting to show the end of the results?  Ask again if it got lost.
    if (this.scroll_to_end && this.rows.lastosrc === null && !this.osrc_busy && !this.osrc_request_queue.length)
	this.OsrcRequest('ScrollTo', {start:Number.MAX_VALUE, end:Number.MAX_VALUE});
    if (this.scroll_to_end && this.rows.lastosrc !== null)
	{
	this.scroll_to_end = false;
	this.BringIntoView(this.rows.lastosrc);
	return;
	}

    // Need to scroll?
    if (this.target_y != null)
	{
	this.Scroll(this.target_y, this.target_anim);
	return;
	}

    // Adjust scrollbar thumb
    this.UpdateThumb(false);

    // Scroll a record to the top of the view?
    var rec = this.scroll_to_rec;
    if (rec && this.rows.first !== null && rec >= this.rows.first && rec <= this.rows.last && this.rows[rec])
	{
	this.scroll_to_rec = null;
	this.Scroll(0 - getRelativeY(this.rows[rec]), false);
	return;
	}

    // Bring a record into view?
    if (this.bring_into_view)
	{
	this.BringIntoView(this.bring_into_view);
	return;
	}

    // Follow the current record when it changes.
    if (this.datamode != 1 && this.cr != this.followed_cr)
	{
	this.followed_cr = this.cr;
	if (this.followcurrent && this.cr)
	    {
	    this.BringIntoView(this.cr);
	    return;
	    }
	}

    // space at bottom of table?
    if (this.CheckBottom())
	return;

    // Dispatch osrc requests
    this.OsrcDispatch();
    }


// Handle deletion or new row cancel cases where blank space is now visible
// at the bottom of the table, even though there are enough rows to fill the
// visible area.
//
function tbld_check_bottom()
    {
    if (this.rows.lastvis === null || !this.rows[this.rows.lastvis])
	return false;
    var rowid = this.rows.lastvis;
    if (this.rows[rowid+1] && this.rows[rowid+1].vis == 'partial')
	rowid++;
    var lastrow = this.rows[rowid];
    var sy = this.scroll_y;
    var bottom = getRelativeY(lastrow) + $(lastrow).height() + this.cellvspacing*2 + this.NewrowGap(rowid+1);
    var y_space = this.vis_height - (bottom + sy);
    if (y_space <= 0)
	return false;

    // More records past the loaded ones?  Load them to fill the space.
    if (this.rows.lastosrc === null || this.rows.last < this.rows.lastosrc)
	{
	this.Scroll(sy, false);
	return true;
	}

    // Otherwise move up, but not past the first record.
    if (this.rows.first == 1)
	y_space = Math.min(y_space, (0 - sy) - (getRelativeY(this.rows[1]) - this.NewrowGap(1)));
    if (y_space <= 0)
	return false;
    this.Scroll(sy + y_space, true);
    return true;
    }


// tbld_parse_itemlist - Parse an itemlist string with Centrallix escape() compatible handling
// This function handles separator characters that have been escaped with Centrallix escape()
// Centrallix escape() uses backslashes (e.g., "," becomes "\,")
// Backslashes themselves are always escaped as "\\"
//
function tbld_parse_itemlist(cell, str, separator)
    {
    var items = [];
    var current_item = '';
    var current_key = '';
    var i = 0;

    var has_keys = htr_boolean(wgtrGetServerProperty(wgtrFindDescendent(this, this.cols[cell.colnum].name, this.cols[cell.colnum].ns), 'item_keys'));

    while (i < str.length)
	{
	if (str[i] == '\\' && i + 1 < str.length)
	    {
	    // Backslash escape sequence - add the next character literally
	    current_item += str[i + 1];
	    i += 2;
	    }
	else if (str[i] == separator)
	    {
	    // Un-escaped separator - save current item and start new one
	    if (!current_key && has_keys)
		{
		current_key = current_item;
		}
	    else
		{
		items.push({item:current_item, key:current_key});
		current_key = '';
		}
	    current_item = '';
	    i++;
	    }
	else
	    {
	    current_item += str[i];
	    i++;
	    }
	}

    // Add the last item if there is one
    if (current_item !== '' || items.length > 0)
	items.push({item:current_item, key:current_key});

    return items;
    }


function tbld_find_osrc_value(rowslot, attrname)
    {
    var txt = '';
    if (this.osrc.LastRecord >= rowslot && this.osrc.FirstRecord <= rowslot)
	{
	for(var k in this.osrc.replica[rowslot])
	    {
	    if (this.osrc.replica[rowslot][k].oid == attrname)
		{
		txt = this.osrc.replica[rowslot][k].value;
		break;
		}
	    }
	if (txt == null || typeof txt == 'undefined')
	    txt = '';
	}
    return txt;
    }


function tbld_setup_row_data(rowslot, is_new)
    {
    var row = this.rows[rowslot];
    var changed = false;

    if (is_new)
	{
	for(var j in row.cols)
	    {
	    row.cols[j].data = '';
	    row.cols[j].capdata = '';
	    }
	row.needs_redraw = true;
	return true;
	}

    if (this.datamode == 1)
	{
	// Propsheet
	var attrid = rowslot-1;

	for(var j in row.cols)
	    {
	    var txt = '';
	    switch(this.cols[j].fieldname)
		{
		case 'name': txt = this.attrlist[attrid].oid; break;
		case 'value': txt = htutil_obscure(this.attrlist[attrid].value); break;
		case 'type': txt = this.attrlist[attrid].type; break;
		default: txt = '';
		}
	    if(txt == null || typeof txt == 'undefined')
		txt = '';
	    if (typeof row.cols[j].data == 'undefined' || (row.cols[j].data == null && txt) || txt != row.cols[j].data)
		changed = true;
	    row.cols[j].data=txt;
	    }
	}
    else
	{
	// Normal
	for(var j in row.cols)
	    {
	    // title value
	    var titlefield = wgtrGetServerProperty(wgtrFindDescendent(this, this.cols[j].name, this.cols[j].ns), "title_fieldname");
	    if (titlefield)
		var txt = this.FindOsrcValue(rowslot, titlefield);
	    else
		var txt = wgtrGetServerProperty(wgtrFindDescendent(this, this.cols[j].name, this.cols[j].ns), "title_value");
	    if (typeof row.cols[j].titledata == 'undefined' || (row.cols[j].titledata == null && txt) || txt != row.cols[j].titledata)
		changed = true;
	    row.cols[j].titledata = txt;

	    // main value
	    var txt = wgtrGetServerProperty(wgtrFindDescendent(this, this.cols[j].name, this.cols[j].ns), "value");
	    if (!txt && this.cols[j].fieldname)
		txt = this.FindOsrcValue(rowslot, this.cols[j].fieldname);
	    if (typeof row.cols[j].data == 'undefined' || (row.cols[j].data == null && txt) || txt != row.cols[j].data)
		changed = true;
	    row.cols[j].data = txt;

	    // caption value
	    if (this.cols[j].caption_fieldname)
		var txt = this.FindOsrcValue(rowslot, this.cols[j].caption_fieldname);
	    else
		var txt = wgtrGetServerProperty(wgtrFindDescendent(this, this.cols[j].name, this.cols[j].ns), "caption_value");
	    if (typeof row.cols[j].capdata == 'undefined' || (row.cols[j].capdata == null && txt) || txt != row.cols[j].capdata)
		changed = true;
	    row.cols[j].capdata = txt;
	    }
	row.name = this.FindOsrcValue(rowslot, 'name');
	}

    if (changed)
	row.needs_redraw = true;

    return changed;
    }


function tbld_get_selected_column_geom()
    {
    var t = this.table;
    if (t.last_clicked && t.last_clicked.cell && t.last_clicked.cell != t.last_clicked && this.colnum && t.cols[this.colnum].type == 'itemlist')
	{
	// Itemlist item geometry
	return { x:getPageRect(t.last_clicked).left, y:getPageRect(t.last_clicked).top, width:$(t.last_clicked).width(), height:$(t.last_clicked).height() };
	}
    else
	{
	// Normal cell geometry
	if (this.table.cr && this.table.rows[this.table.cr])
	    var obj = this.table.rows[this.table.cr];
	else
	    var obj = this.table;
	return { x:getPageRect(obj).left + this.col.xoffset, y:getPageRect(obj).top, width:this.col.width, height:$(obj).height() };
	}
    }


function tbld_get_selected_geom()
    {
    if (this.cr && this.rows[this.cr])
	var obj = this.rows[this.cr];
    else
	var obj = this;
    return { x:getPageRect(obj).left, y:getPageRect(obj).top, width:$(obj).width(), height:$(obj).height() };
    }


function tbld_css_height(element, seth)
    {
    if (seth == null)
	{
	return parseFloat($(element).css("height"));
	}
    else
	{
	$(element).css("height",seth + "px");
	}
    }


function tbld_update_height(row)
    {
    if (this.min_rowheight != this.max_rowheight)
	{
	var maxheight = 0;
	for(var i in row.cols)
	    {
	    var col = row.cols[i];
	    var h = $(col.firstChild).innerHeight();
	    if (col.firstChild && col.firstChild.nextSibling)
		h += ($(col.firstChild.nextSibling).innerHeight() + 2);
	    if (col.firstChild && col.firstChild.nextSibling && col.firstChild.nextSibling.nextSibling)
		h += ($(col.firstChild.nextSibling.nextSibling).innerHeight() + 2);
	    if (h > this.max_rowheight - this.cellvspacing*2)
		h = this.max_rowheight - this.cellvspacing*2;
	    if (h < this.min_rowheight - this.cellvspacing*2)
		h = this.min_rowheight - this.cellvspacing*2;
	    if (tbld_css_height(col) != h)
		tbld_css_height(col,h);
	    if (h > maxheight)
		maxheight = h;
	    }
	}
    else
	{
	var maxheight = this.min_rowheight - this.cellvspacing*2;
	}

    // widget/table-row-detail positioning
    for(var i=0; i<row.detail.length; i++)
	{
	var dw = row.detail[i];
	$(dw).css({"top": maxheight + "px"});
	maxheight += $(dw).height();
	}

    // No change?
    if (tbld_css_height(row) == maxheight + this.innerpadding*2)
	return false;

    tbld_css_height(row,maxheight + this.innerpadding*2);
    return true;
    }


function tbld_format_row(id, selected, do_new)
    {
    var new_disp_mode;
    if (this.row_bgndnew && do_new)
	new_disp_mode = 'newselect';
    else if (this.showselect && selected)
	new_disp_mode = 'select';
    else
	new_disp_mode = 'deselect';

    if (new_disp_mode == this.rows[id].disp_mode && this.rows[id].needs_redraw == false)
	return;

    switch(new_disp_mode)
	{
	case 'newselect':
	    this.selected_row = this.rows[id];
	    this.selected = id;
	    this.rows[id].newselect();
	    break;
	case 'select':
	    this.selected_row = this.rows[id];
	    this.selected = id;
	    this.rows[id].select();
	    break;
	case 'deselect':
	    this.rows[id].deselect();
	    if (this.selected_row == this.rows[id])
		{
		this.selected_row = null;
		this.selected = null;
		}
	    break;
	}
    var row = this.rows[id];
    var old_height = $(row).height();
    if (this.UpdateHeight(row) && row.positioned)
	{
	// Height changed.  Keep the visible rows still: move the rows above a
	// row that is above the view, otherwise move the rows below it.
	var delta = $(row).height() - old_height;
	var upd_rows = [];
	if (this.rows.firstvis !== null && id < this.rows.firstvis)
	    {
	    setRelativeY(row, getRelativeY(row) - delta);
	    for(var j=this.rows.first; j<id; j++)
		if (this.rows[j] && this.rows[j].positioned)
		    upd_rows.push(this.rows[j]);
	    if (this.scroll_minheight !== null && (this.scroll_minrec === null || id > this.scroll_minrec))
		this.scroll_minheight -= delta;
	    }
	else
	    {
	    for(var j=id+1; j<=this.rows.last; j++)
		if (this.rows[j] && this.rows[j].positioned)
		    upd_rows.push(this.rows[j]);
	    if (this.scroll_maxheight !== null && (this.scroll_maxrec === null || id < this.scroll_maxrec))
		this.scroll_maxheight += delta;
	    }
	if (upd_rows.length)
	    {
	    this.PositionRows(upd_rows);
	    this.DisplayRows(upd_rows);
	    }
	this.DisplayRows([row]);
	}
    this.rows[id].disp_mode = new_disp_mode;
    this.rows[id].needs_redraw = false;
    }


function tbld_bring_into_view(rownum)
    {
    //this.log.push("tbld_bring_into_view(" + rownum + ")");
    this.bring_into_view = null;

    // Clamp the requested row to the available range
    if (rownum < 1)
	rownum = 1;
    if (this.rows.lastosrc && rownum > this.rows.lastosrc)
	rownum = this.rows.lastosrc;

    // Row is loaded: scroll just enough to show it, keeping its top visible.
    if (this.rows.first !== null && rownum >= this.rows.first && rownum <= this.rows.last && this.rows[rownum])
	{
	var top = getRelativeY(this.rows[rownum]);
	var bottom = top + $(this.rows[rownum]).height() + this.cellvspacing*2;
	if (top < 0 - this.scroll_y)
	    this.Scroll(0 - top, true);
	else if (bottom > this.vis_height - this.scroll_y)
	    this.Scroll(Math.max(this.vis_height - bottom, 0 - top), true);
	else
	    this.OsrcDispatch();
	return;
	}

    // Out of range
    if (rownum < this.rows.first && this.rows.first !== null)
	{
	this.bring_into_view = rownum;
	//this.target_range = {start:rownum, end:this.rows.lastvis+1};
	this.target_range = {start:rownum, end:rownum + this.rowcache_size};
	if (this.rows.lastosrc !== null && this.target_range.end > this.rows.lastosrc)
	    this.target_range.end = this.rows.lastosrc;
	if (this.target_range.start > 1 && this.target_range.end - this.target_range.start < this.rowcache_size)
	    this.target_range.start = this.target_range.end - this.rowcache_size;
	if (this.target_range.start < 1)
	    this.target_range.start = 1;
	this.OsrcRequest('ScrollTo', {start:this.target_range.start, end:this.target_range.end});
	}
    else if (rownum > this.rows.last && this.rows.last != null)
	{
	this.bring_into_view = rownum;
	//this.target_range = {start:this.rows.firstvis-1, end:rownum};
	this.target_range = {start:rownum - this.rowcache_size, end:rownum};
	if (this.target_range.start < 1)
	    this.target_range.start = 1;
	this.OsrcRequest('ScrollTo', {start:this.target_range.start, end:this.target_range.end});
	}
    else
	{
	this.OsrcDispatch();
	}
    }


function tbld_update_scrollbar()
    {
    $(this.scrollbar).stop(false, true);
    if (this.thumb_height != this.thumb_avail)
	htr_setvisibility(this.scrollbar, "inherit");
    $(this.scrollbar).animate({"opacity": (this.thumb_height == this.thumb_avail)?0.0:(this.has_mouse?1.0:0.33)}, 150, "linear",
	() => { if (this.thumb_height == this.thumb_avail) htr_setvisibility(this.scrollbar, "hidden"); } );
    }


// tbld_update_thumb (UpdateThumb) - size and place the scrollbar thumb by
// record: its height is the share of the records that fit in the view, and
// its position is the record at the top of the view.
//
function tbld_update_thumb(anim)
    {
    this.thumb_avail = this.vis_height - 2*18 - 1;

    // Total records, estimated if the osrc has not reached the end.
    var total = this.rows.lastosrc;
    if (total === null || total === undefined)
	total = Math.max(this.osrc.LastRecord, this.rows.last || 0) + 2*this.rowcache_size;

    // Fractional record numbers at the top and bottom edges of the view, from
    // the actual row positions (so the ends line up exactly whatever the row
    // heights or expanded row details).
    var top_rec = 0;
    var bottom_rec = total;
    if (this.rows.first !== null && this.rows[this.rows.first] && this.rows[this.rows.last])
	{
	var first_y = getRelativeY(this.rows[this.rows.first]);
	var last_row = this.rows[this.rows.last];
	var last_bottom = getRelativeY(last_row) + $(last_row).height() + this.cellvspacing*2;
	var avg_h = (last_bottom - first_y) / (this.rows.last - this.rows.first + 1);
	var rec_at = (y) =>
	    {
	    if (y <= first_y)
		return this.rows.first - 1 - (first_y - y) / avg_h;
	    if (y >= last_bottom)
		return this.rows.last + (y - last_bottom) / avg_h;
	    for(var i=this.rows.first; i<=this.rows.last; i++)
		{
		var r = this.rows[i];
		if (!r) continue;
		var ry = getRelativeY(r);
		var rh = $(r).height() + this.cellvspacing*2;
		if (y < ry)
		    return i - 1;
		if (y < ry + rh)
		    return i - 1 + (y - ry) / rh;
		}
	    return this.rows.last;
	    };
	var view_y = 0 - this.scroll_y;
	top_rec = Math.min(Math.max(rec_at(view_y), 0), total);
	bottom_rec = Math.min(Math.max(rec_at(view_y + this.vis_height), 0), total);
	}
    var visible = bottom_rec - top_rec;

    // Going to a record (or the end) that is still loading?  Show where we are going.
    if (this.scroll_to_end)
	{
	top_rec = Math.max(0, total - visible);
	bottom_rec = total;
	}
    else if (this.scroll_to_rec)
	{
	top_rec = Math.min(this.scroll_to_rec - 1, total - visible);
	bottom_rec = top_rec + visible;
	}

    // Thumb geometry: its position is the share of records above the view
    // out of all records not in view.
    var above = top_rec;
    var below = Math.max(0, total - bottom_rec);
    if (above + below <= 0)
	{
	this.thumb_height = this.thumb_avail;
	this.thumb_pos = 0;
	}
    else
	{
	this.thumb_height = this.thumb_avail * visible / total;
	if (this.thumb_height < 10)
	    this.thumb_height = 10;
	if (this.thumb_height > this.thumb_avail)
	    this.thumb_height = this.thumb_avail;
	this.thumb_pos = (this.thumb_avail - this.thumb_height) * above / (above + below);
	}
    this.thumb_total = total;
    this.thumb_per_view = visible;

    // Move the scroll thumb, unless the user is dragging it.
    var dragging = (window.tbldx_current && window.tbldx_current.table == this);
    if (!dragging && anim)
	{
	$(this.scrollbar.b).stop(false, false);
	$(this.scrollbar.b).animate({"top": (18+Math.round(this.thumb_pos))+"px", "height": (Math.round(this.thumb_height)-2)+"px"}, 250, anim, null);
	}
    else if (!dragging)
	{
	setRelativeY(this.scrollbar.b, 18 + Math.round(this.thumb_pos));
	$(this.scrollbar.b).height(Math.round(this.thumb_height) - 2);
	}

    // Set scrollbar visibility
    if (this.demand_scrollbar)
	{
	this.UpdateScrollbar();
	}
	//$(this.scrollbar).css({"opacity": (this.thumb_height == this.thumb_avail)?0.0:1.0});
	//htr_setvisibility(this.scrollbar, (this.thumb_height == this.thumb_avail)?"hidden":"inherit");
    }


function tbld_object_created(recnum)
    {
    //this.log.push("Object Created callback (" + recnum + ") from osrc, stat=" + (this.osrc.pending?'pending':'not-pending'));
    if (this.rows.lastosrc !== null && recnum > this.rows.lastosrc)
	this.rows.lastosrc = recnum;
    var nr = this.newrow;
    if (nr && recnum == this.newrow_slot)
	{
	// The osrc inserted the object at the placeholder's slot.  Number the
	// rows from there on down one, and make the placeholder the new row.
	this.newrow = null;
	this.newrow_slot = null;
	nr.placed = false;
	if (this.rows.first !== null && recnum <= this.rows.last)
	    {
	    for(var j=this.rows.last; j>=recnum; j--)
		{
		if (this.rows[j])
		    {
		    this.rows[j+1] = this.rows[j];
		    this.rows[j+1].rownum = j+1;
		    }
		else
		    {
		    delete this.rows[j+1];
		    }
		}
	    this.rows.last++;
	    }
	this.rows[recnum] = nr;
	nr.rownum = recnum;
	nr.positioned = true;
	nr.disp_mode = null;
	nr.needs_redraw = true;
	if (this.rows.first === null || recnum < this.rows.first)
	    this.rows.first = recnum;
	if (this.rows.last === null || recnum > this.rows.last)
	    this.rows.last = recnum;
	if (this.scroll_maxrec !== null && this.scroll_maxrec >= recnum)
	    this.scroll_maxrec++;
	if (this.scroll_minrec !== null && this.scroll_minrec > recnum)
	    this.scroll_minrec++;
	if (this.target_range.start > recnum)
	    this.target_range.start++;
	if (this.target_range.end >= recnum - 1)
	    this.target_range.end++;
	this.followed_cr = recnum;
	}
    else
	{
	this.EndNewRow(false);
	if (recnum < this.rows.first)
	    this.target_range = {start:recnum, end:this.rows.last};
	else if (recnum > this.rows.last)
	    this.target_range = {start:this.rows.first, end:recnum};
	}
    this.osrc_busy = false;
    this.RedrawAll(null, true);
    }


// tbld_begin_newrow (BeginNewRow) - start showing the new-row placeholder,
// at the slot chosen by the newrow_position property:
//   start - before the first loaded record.
//   end   - after the last loaded record (the default).
//   auto  - in view: after the selected row, or before the last fully
//           visible row.
//
function tbld_begin_newrow()
    {
    if (this.newrow_slot !== null)
	return;
    var o = this.osrc;
    var have_data = (o.LastRecord >= 1 && o.LastRecord >= o.FirstRecord);
    var k;
    if (this.newrow_pos == 'start')
	{
	k = have_data?o.FirstRecord:1;
	}
    else if (this.newrow_pos == 'auto')
	{
	if (this.cr && this.rows[this.cr] && this.rows[this.cr].vis == 'full' && this.cr != this.rows.lastvis)
	    k = this.cr + 1;
	else if (this.rows.lastvis !== null)
	    k = this.rows.lastvis;
	else
	    k = (this.rows.first !== null)?this.rows.first:1;
	}
    else
	{
	k = have_data?(o.LastRecord + 1):1;
	}
    this.newrow_slot = k;
    o.SetCreatePosition(k);
    this.RedrawAll(null, true);
    }


// tbld_place_newrow (PlaceNewRow) - create the placeholder row in its slot,
// moving the rows below it down, and scroll it into view if needed.  If the
// rows around the slot are not loaded yet, load them first.  Returns true if
// it started a scroll or a load.
//
function tbld_place_newrow()
    {
    var k = this.newrow_slot;
    var have_data = (this.osrc.LastRecord >= 1 && this.osrc.LastRecord >= this.osrc.FirstRecord);
    var neighbor = (k > 1 && this.rows[k-1]) || this.rows[k];
    if (!neighbor && have_data)
	{
	// Load a view's worth of rows next to the slot; placing it comes next.
	if (k > 1 && this.newrow_pos != 'start')
	    this.target_range = {start:Math.max(1, k - this.max_display), end:k - 1};
	else
	    this.target_range = {start:k, end:k + this.max_display - 1};
	this.OsrcRequest('ScrollTo', {start:this.target_range.start, end:this.target_range.end});
	return true;
	}

    // Build the placeholder.
    var nr = this.InstantiateRow(this.scrolldiv, 0, 0);
    nr.rownum = null;
    for(var j in nr.cols)
	{
	nr.cols[j].data = '';
	nr.cols[j].capdata = '';
	nr.cols[j].titledata = '';
	}
    nr.needs_redraw = true;
    nr.disp_mode = 'newselect';
    this.newrow = nr;
    nr.newselect();
    this.UpdateHeight(nr);
    nr.placed = true;
    var gap = $(nr).height() + this.cellvspacing*2;

    // Make room for it, then put it in the slot.
    for(var j=k; this.rows.first !== null && j<=this.rows.last; j++)
	if (this.rows[j] && this.rows[j].positioned)
	    setRelativeY(this.rows[j], getRelativeY(this.rows[j]) + gap);
    if (neighbor)
	this.PlaceNewRowY();
    else
	setRelativeY(nr, 0 - this.scroll_y);
    $(nr).css({visibility: "inherit"});
    $(this).children('#ndm').hide();
    this.RescanRowVisibility();
    this.UpdateThumb(false);

    // Scroll only as far as needed to show it.
    var top = getRelativeY(nr);
    var bottom = top + gap;
    if (top < 0 - this.scroll_y)
	{
	this.Scroll(0 - top, true);
	return true;
	}
    if (bottom > this.vis_height - this.scroll_y)
	{
	this.Scroll(Math.max(this.vis_height - bottom, 0 - top), true);
	return true;
	}
    return false;
    }


// tbld_place_newrow_y (PlaceNewRowY) - put the placeholder between the rows
// before and at its slot, hiding it if neither is loaded.
//
function tbld_place_newrow_y()
    {
    var nr = this.newrow;
    if (!nr || !nr.placed)
	return;
    var k = this.newrow_slot;
    var prev = (k > 1)?this.rows[k-1]:null;
    var next = this.rows[k];
    if (prev && prev.positioned)
	setRelativeY(nr, getRelativeY(prev) + $(prev).height() + this.cellvspacing*2);
    else if (next && next.positioned)
	setRelativeY(nr, getRelativeY(next) - $(nr).height() - this.cellvspacing*2);
    else if (this.rows.first !== null)
	{
	$(nr).css({visibility: "hidden"});
	return;
	}
    $(nr).css({visibility: "inherit"});
    }


// tbld_newrow_gap (NewrowGap) - space taken by the placeholder just before
// the row with the given number.
//
function tbld_newrow_gap(rownum)
    {
    if (this.newrow && this.newrow.placed && rownum == this.newrow_slot)
	return $(this.newrow).height() + this.cellvspacing*2;
    return 0;
    }


// tbld_end_newrow (EndNewRow) - remove the placeholder.  Unless keep_space
// is set, the rows below it move back up.
//
function tbld_end_newrow(keep_space)
    {
    var nr = this.newrow;
    var k = this.newrow_slot;
    this.newrow = null;
    this.newrow_slot = null;
    if (!nr)
	return;
    var gap = $(nr).height() + this.cellvspacing*2;
    var was_placed = nr.placed;
    nr.placed = false;
    this.RemoveRow(nr);
    if (was_placed && !keep_space)
	{
	for(var j=k; this.rows.first !== null && j<=this.rows.last; j++)
	    if (this.rows[j] && this.rows[j].positioned)
		setRelativeY(this.rows[j], getRelativeY(this.rows[j]) - gap);
	}
    this.RescanRowVisibility();
    }

function tbld_object_deleted(recnum)
    {
    //this.log.push("Object Deleted callback (" + recnum + ") from osrc, stat=" + (this.osrc.pending?'pending':'not-pending'));
    if (this.rows.lastosrc !== null && this.rows.lastosrc == recnum)
	this.rows.lastosrc--;
    if (this.rows[recnum] && this.scroll_maxheight)
	this.scroll_maxheight -= ($(this.rows[recnum]).height() + this.cellvspacing*2);
    if (this.scroll_maxrec !== null && recnum <= this.scroll_maxrec)
	this.scroll_maxrec--;
    this.osrc_busy = false;
    this.RedrawAll(null, true);
    }

function tbld_object_modified(current, dataobj)
    {
    //this.log.push("Object Modified callback from osrc, stat=" + (this.osrc.pending?'pending':'not-pending'));
    this.osrc_busy = false;
    this.RedrawAll(null, true);
    }

function tbld_replica_moved(osrc, target_start, target_end)
    {
    this.osrc_busy = false;
    this.RedrawAll(null, true);
    }

function tbld_replica_changed(dataobj, force_datafetch, why)
    {
    //this.log.push("ReplicaMoved / ObjectAvailable from osrc, stat=" + (this.osrc.pending?'pending':'not-pending'));
    this.osrc_busy = false;

    // A move to a record (even the current one) brings it into view; a
    // realign only renumbers it.
    if (why == 'change')
	{
	this.followed_cr = null;
	this.scroll_to_rec = null;
	}
    else if (why == 'realign')
	this.followed_cr = this.osrc.CurrentRecord;

    // A new object is being created: show the placeholder row.
    if (why == 'begincreate' && this.row_bgndnew && this.datamode != 1)
	{
	this.BeginNewRow();
	return;
	}
    if (why == 'cancelcreate')
	this.EndNewRow(false);
    this.RedrawAll(dataobj, force_datafetch);
    }

// The osrc dropped a scroll request (a client kept its unsaved data): go back
// to the rows already loaded, without asking for more.
function tbld_scroll_canceled(osrc)
    {
    this.osrc_busy = false;
    this.osrc_request_queue = [];
    if (this.dispatch_retry)
	{
	pg_delsched(this.dispatch_retry);
	this.dispatch_retry = null;
	}
    this.scroll_to_rec = null;
    this.scroll_to_end = false;
    this.target_y = null;
    this.bring_into_view = null;
    if (this.rows.first !== null)
	this.target_range = {start:this.rows.first, end:this.rows.last};
    $(this.scrollbar.b).stop(true, false);
    this.RedrawAll(null, false);
    if (this.cr && this.rows.first !== null && this.cr >= this.rows.first && this.cr <= this.rows.last && this.rows[this.cr])
	this.BringIntoView(this.cr);
    this.UpdateThumb(false);
    }

function tbld_operation_complete(stat, osrc)
    {
    // If the operation (move, etc.) failed...
    if (!stat)
	this.osrc_busy = false;
    }

function tbld_clear_rows(fromobj, why)
    {
    var anchor = null;
    if (why == 'refresh')
	{
	this.crname = (this.cr && this.rows[this.cr])?this.rows[this.cr].name:null;
	if (this.scroll_to_rec)
	    anchor = this.scroll_to_rec;
	else if (this.bring_into_view)
	    anchor = this.bring_into_view;
	else
	    anchor = (this.rows.firstvis !== null)?this.rows.firstvis:this.rows.first;
	}
    else
	{
	this.crname = null;
	this.followed_cr = null;
	}
    for(var i=this.rows.first; i<=this.rows.last; i++)
	{
	this.RemoveRow(this.rows[i]);
	}

    // Drop scrolling still under way for the old data.
    $(this.scrolldiv).stop(true, false);
    $(this.scrollbar.b).stop(true, false);
    if (this.scroll_timeout)
	{
	pg_delsched(this.scroll_timeout);
	this.scroll_timeout = null;
	}
    this.osrc_request_queue = [];
    if (why != 'refresh')
	this.scroll_to_end = false;
    setRelativeY(this.scrolldiv,0);
    this.scroll_y = 0;
    this.rows.lastosrc = null;
    this.scroll_maxheight = null;
    this.scroll_maxrec = null;
    this.scroll_minheight = null;
    this.scroll_minrec = null;
    this.target_y = null;
    this.bring_into_view = null;
    if (anchor)
	{
	// Come back to the same record at the top of the view.
	this.target_range = {start:anchor, end:anchor + this.rowcache_size - 1};
	this.scroll_to_rec = anchor;
	}
    else
	{
	this.target_range = {start:1, end:this.rowcache_size};
	this.scroll_to_rec = null;
	}
    this.UpdateThumb(false);
    if (why != 'refresh')
	this.initselect = this.initselect_orig;
    }

function tbld_refresh(aparam)
    {
    this.RedrawAll(null, true);
    }

function tbld_select()
    {
    var txt;
    //this.style = htutil_getstyle(this.table, "rowhighlight", {});
    htr_stylize_element(this, this.table, ["rowhighlight","row"], {border_color:'transparent'});
    //tbld_setbackground(this, this.table, 'rowhighlight');
    //htr_setbackground(this, wgtrGetServerProperty(this.table, 'rowhighlight_bgcolor', this.table.row_bgndhigh));
    for(var i in this.cols)
	{
	this.table.FormatCell(this.cols[i], wgtrGetServerProperty(this.table, 'textcolorhighlight', this.table.textcolorhighlight));
	}
    if (this.ctr)
	{
	this.removeChild(this.ctr);
	this.ctr = null;
	}
    if(tbld_current==this)
	{
	this.mouseover();
	}
    this.showdetail(false);
    }


function tbld_showdetail(on_new)
    {
    for(var i=0; i<this.table.detail_widgets.length; i++)
	{
	var dw = this.table.detail_widgets[i];
	dw.on_new = on_new;
	this.updatedetail(dw);
	}
    }


function tbld_detail_showcontainer()
    {
    if (this.table.selected_row)
	{
	this.table.ShowSelection();
	}
    }


function tbld_update_detail(dw)
    {
    if (dw.display_for && (this.table.initselect !== 2 || (this.table.initselect == 2 && dw.on_new)) /* 2 = noexpand */ && (!dw.on_new || wgtrGetServerProperty(dw, 'show_on_new', 0)))
	{
	var found=false;
	for(var j=0; j<this.detail.length; j++)
	    {
	    if (this.detail[j] == dw)
		{
		found=true;
		break;
		}
	    }

	if (!found)
	    {
	    // already a part of another row?
	    if ($(dw).css("visibility") == 'inherit' || $(dw).css("visibility") == 'visible')
		{
		if (dw.parentElement && dw.parentElement.detail)
		    {
		    for (var j=0; j<dw.parentElement.detail.length; j++)
			{
			if (dw.parentElement.detail[j] == dw)
			    {
			    dw.parentElement.detail.splice(j, 1);
			    break;
			    }
			}
		    }
		pg_reveal_event(dw, dw, 'Obscure');
		dw.is_visible = 0;
		dw.ifcProbe(ifEvent).Activate('Close', {});
		}

	    // Add to this row and show it.
	    this.detail.push(dw);
	    this.detail.sort(
		(a,b)=>{return a.display_order - b.display_order}
	    );
	    this.appendChild(dw);
	    $(dw).css
		({
		"visibility": "inherit",
		"left": "0px",
		"top": "0px",
		});
	    pg_reveal_event(dw, dw, 'Reveal');
	    dw.is_visible = 1;
	    dw.ifcProbe(ifEvent).Activate('Open', {});
	    }
	}
    else
	{
	for(var j=0; j<this.detail.length; j++)
	    {
	    if (this.detail[j] == dw)
		{
		this.detail.splice(j, 1);
		pg_reveal_event(dw, dw, 'Obscure');
		$(dw).css
		    ({
		    "visibility": "hidden",
		    });
		this.table.appendChild(dw);
		dw.is_visible = 0;
		dw.ifcProbe(ifEvent).Activate('Close', {});
		break;
		}
	    }
	}
    }


function tbld_get_displayfor(attr)
    {
    return this.display_for;
    }


function tbld_set_displayfor(attr, val)
    {
    val = val?1:0;
    if (val != this.display_for)
	{
	this.display_for = val;
	if (this.table.selected_row)
	    {
	    this.table.selected_row.needs_redraw = true;
	    this.table.RedrawAll(null, true);
	    }
	}
    }


function tbld_set_coltitle(attr, val)
    {
    this.colhdr.data = val;
    this.table.FormatCell(this.colhdr, this.table.titlecolor);
    this.table.UpdateHeight(this.hdrrow);
    this.table.DisplayRow(this.hdrrow, 0);
    this.table.UpdateGeom();
    }


function tbld_get_coltitle(attr)
    {
    return this.colhdr.data;
    }


function tbld_set_visible(attr, val)
    {
    var newvis = val?1:0;
    if (newvis != this.visible)
	{
	if (newvis == 1)
	    {
	    // Show column
	    this.visible = 1;
	    this.colhdr.ChangeWidth(this.visible_width, true);
	    }
	else
	    {
	    // Hide column
	    this.visible_width = this.table.cols[this.colnum].width;
	    this.visible = 0;
	    this.colhdr.ChangeWidth(-this.visible_width, true);
	    }
	this.table.ReflowWidth();
	}
    }


function tbld_get_visible(attr)
    {
    return this.visible;
    }


function tbld_deselect()
    {
    var txt;
    //tbld_setbackground(this, this.table, this.rownum%2?'row1':'row2');
    htr_stylize_element(this, this.table, [(this.rownum%2?'row1':'row2'),"row"], {border_color:'transparent'});
    //htr_setbackground(this, wgtrGetServerProperty(this.table, (this.rownum%2?'row1_bgcolor':'row2_bgcolor'), this.rownum%2?this.table.row_bgnd1:this.table.row_bgnd2));
    for(var i in this.cols)
	{
	this.table.FormatCell(this.cols[i], wgtrGetServerProperty(this.table, 'textcolor', this.table.textcolor));
	}
    if (this.ctr)
	{
	this.removeChild(this.ctr);
	this.ctr = null;
	}
    this.hidedetail();
    }

function tbld_hidedetail()
    {
    for(var i=0; i<this.detail.length; i++)
	{
	var dw = this.detail[i];
	if (dw.parentElement == this)
	    {
	    pg_reveal_event(dw, dw, 'Obscure');
	    $(dw).css
		({
		"visibility": "hidden",
		});
	    this.table.appendChild(dw);
	    dw.is_visible = 0;
	    dw.ifcProbe(ifEvent).Activate('Close', {});
	    }
	}
    this.detail = [];
    }

function tbld_newselect()
    {
    var txt;
    //tbld_setbackground(this, this.table, 'newrow');
    htr_stylize_element(this, this.table, ['newrow',"row"], {border_color:'transparent'});
    //htr_setbackground(this, wgtrGetServerProperty(this.table, 'newrow_bgcolor', this.table.row_bgndnew));
    if (!this.ctr)
	{
	this.ctr = document.createElement("center");
	this.ctr.appendChild(document.createTextNode("-- new --"));
	this.appendChild(this.ctr);
	}
    for(var i in this.cols)
	{
	this.table.FormatCell(this.cols[i], wgtrGetServerProperty(this.table, 'textcolornew', this.table.textcolornew));
	}
    this.showdetail(true);
    }

function tbld_setbackground(obj, widget, prefix)
    {
    // prefix
    prefix = prefix?(prefix + '_'):'';

    // try image
    var img = wgtrGetServerProperty(widget, prefix + 'background');
    if (img)
	return htr_setbgimage(obj, img);

    // color
    var color = wgtrGetServerProperty(widget, prefix + 'bgcolor');
    if (color)
	return htr_setbgcolor(obj, color);

    // no background
    return htr_setbackground(this, null);
    }

function tbld_domouseover()
    {
    var mfocus = wgtrGetServerProperty(this.table, "show_mouse_focus");
    mfocus = (mfocus == 'yes' || mfocus == 1 || mfocus == true || mfocus == 'on' || mfocus == 'true' || mfocus == null)?true:false;
    if(this.rownum!=null && this.subkind!='headerrow' && mfocus)
	$(this).css({"border": "1px solid black"});
    }

function tbld_domouseout()
    {
    if(this.subkind!='headerrow')
	{
	var rbc = "";
	if (this.disp_mode == 'select')
	    rbc = wgtrGetServerProperty(this.table,"rowhighlight_border_color");
	if (!rbc)
	    rbc = wgtrGetServerProperty(this.table,"row_border_color");
	var mfocus = wgtrGetServerProperty(this.table, "show_mouse_focus");
	mfocus = (mfocus == 'yes' || mfocus == 1 || mfocus == true || mfocus == 'on' || mfocus == 'true' || mfocus == null)?true:false;
	if (mfocus)
	    $(this).css({"border": "1px solid " + (rbc?rbc:"transparent") });
	}
    }


function tbld_sched_scroll(y)
    {
    if (this.scroll_timeout)
	pg_delsched(this.scroll_timeout);
    $(this.scrolldiv).stop(false, true);
    $(this.box).stop(false, true);
    this.scroll_timeout = pg_addsched_fn(this, "Scroll", [y], 0);
    }


function tbld_sched_thumb_scroll(frac)
    {
    if (this.scroll_timeout)
	pg_delsched(this.scroll_timeout);
    $(this.scrolldiv).stop(false, true);
    $(this.box).stop(true, false);
    this.scroll_timeout = pg_addsched_fn(this, "ThumbScroll", [frac], 0);
    }


// tbld_thumb_scroll (ThumbScroll) - scroll so that the record at the given
// fraction (0 to 1) of the scrollbar track is at the top of the view.
//
function tbld_thumb_scroll(frac)
    {
    this.scroll_timeout = null;
    this.scroll_to_end = false;

    // Bottom of the track: show the last record, finding the end first if
    // the osrc has not reached it yet.
    if (frac >= 1)
	{
	this.scroll_to_rec = null;
	this.target_y = null;
	if (this.rows.lastosrc !== null)
	    {
	    this.BringIntoView(this.rows.lastosrc);
	    }
	else
	    {
	    this.scroll_to_end = true;
	    this.OsrcRequest('ScrollTo', {start:Number.MAX_VALUE, end:Number.MAX_VALUE});
	    }
	return;
	}

    var pos = Math.max(frac, 0) * Math.max(this.thumb_total - this.thumb_per_view, 0);
    var recnum = Math.floor(pos) + 1;
    if (this.rows.lastosrc !== null && recnum > this.rows.lastosrc)
	recnum = this.rows.lastosrc;
    if (recnum < 1)
	recnum = 1;

    // Record is loaded: scroll to it.
    var row = this.rows[recnum];
    if (row && this.rows.first !== null && recnum >= this.rows.first && recnum <= this.rows.last)
	{
	this.scroll_to_rec = null;
	this.Scroll(0 - (getRelativeY(row) + (pos - Math.floor(pos)) * ($(row).height() + this.cellvspacing*2)), false);
	return;
	}

    // Not loaded: fetch the rows starting at it, then scroll it to the top.
    this.target_y = null;
    this.scroll_to_rec = recnum;
    var end = recnum + this.rowcache_size;
    if (this.rows.lastosrc !== null && end > this.rows.lastosrc)
	end = this.rows.lastosrc;
    this.target_range = {start:Math.max(1, Math.min(recnum, end - this.rowcache_size)), end:end};
    this.OsrcRequest('ScrollTo', {start:this.target_range.start, end:this.target_range.end});
    }


// Scroll the table to the given y offset
function tbld_scroll(y, animate)
    {
    if (animate == true)
	animate = 'swing';
    //this.log.push("tbld_scroll(" + y + ")");
    this.target_y = null;
    this.scroll_to_end = false;

    // No rows currently accessible?
    if (!this.rows.first || !this.rows.last || !this.rows[this.rows.first] || !this.rows[this.rows.last])
	{
	this.OsrcDispatch();
	return;
	}

    // Current start and end of scrollable content
    var scroll_start = getRelativeY(this.rows[this.rows.first]);
    var scroll_end = getRelativeY(this.rows[this.rows.last]) + $(this.rows[this.rows.last]).height() + this.cellvspacing*2;
    var at_end = (this.rows.lastosrc !== null && this.rows.last >= this.rows.lastosrc);
    if (this.newrow && this.newrow.placed)
	{
	if (this.newrow_slot > this.rows.last)
	    scroll_end += this.NewrowGap(this.newrow_slot);
	if (this.newrow_slot <= this.rows.first)
	    scroll_start -= this.NewrowGap(this.newrow_slot);
	}

    // All of the data fits in the view?  Then it sits at the top.
    if (this.rows.first == 1 && at_end && scroll_end - scroll_start <= this.vis_height)
	y = 0 - scroll_start;

    // Clamp the scroll range
    if (at_end && (0-y) > scroll_end - this.vis_height)
	y = 0 - (scroll_end - this.vis_height);
    if (this.rows.first == 1 && (0-y) < scroll_start)
	y = 0 - scroll_start;

    // No new data needed?
    if (scroll_start <= (0-y) && (scroll_end - this.vis_height >= (0-y) || at_end))
	{
	this.scroll_y = y;
	if ($(this.scrolldiv).queue().length)
	    {
	    $(this.scrolldiv).stop(false, false);
	    animate = 'linear'; // FIXME some kind of half-swing would be appropriate here.
	    }
	if (animate)
	    $(this.scrolldiv).animate({"top": y+"px"}, 250, animate, null);
	else
	    $(this.scrolldiv).css({"top": y+"px"});
	this.target_range = {start:this.rows.first, end:this.rows.last};
	this.RescanRowVisibility();
	this.UpdateThumb(animate);
	this.OsrcDispatch();
	}
    else
	{
	// Need new data.  Set our target Y position and request more data.
	this.target_y = y;
	this.target_anim = animate;
	if ((0-y) < scroll_start)
	    {
	    // Previous data
	    this.target_range.start = this.rows.first - this.rowcache_size;
	    if (this.target_range.start < 1)
		this.target_range.start = 1;
	    if (this.rows.lastvis)
		this.target_range.end = this.rows.lastvis+1;
	    else
		this.target_range.end = this.target_range.start + this.rowcache_size;
	    }
	else if (scroll_end - this.vis_height < (0-y) && !at_end)
	    {
	    // Next data
	    var firstvis = (this.rows.firstvis !== null)?this.rows.firstvis:this.rows.first;
	    this.target_range.start = firstvis-1;
	    if (this.target_range.start < 1)
		this.target_range.start = 1;
	    this.target_range.end = firstvis + this.rowcache_size + this.max_display;

	    // If the replica already holds those rows, and we got here, we need to
	    // look further in the result set to satisfy the scroll requirements.
	    while (this.osrc.FirstRecord <= this.target_range.start && this.osrc.LastRecord >= this.target_range.end && this.osrc.replica[this.target_range.end] && (this.rows.lastosrc === null || this.target_range.end < this.rows.lastosrc))
		this.target_range.end += this.rowcache_size;
	    }
	else
	    {
	    this.target_y = null;
	    this.OsrcDispatch();
	    return;
	    }
	this.OsrcRequest('ScrollTo', {start:this.target_range.start, end:this.target_range.end});
	}
    }


function tbld_up_click()
    {
    if (this.table.rows.firstvis !== null)
	this.table.BringIntoView(this.table.rows.firstvis-1);
    }


function tbld_down_click()
    {
    if (this.table.rows.lastvis !== null)
	this.table.BringIntoView(this.table.rows.lastvis+1);
    }


function tbld_bar_click(e)
    {
    var sb = e.layer;
    var t = sb.table;
    if (e.pageY > getPageRect(sb.b).top + $(sb.b).height() && t.rows.lastvis && t.rows[t.rows.lastvis])
	{
	// Down a page
	var target_row = t.rows[t.rows.lastvis];
	var target_y = 0 - (getRelativeY(target_row) + $(target_row).height() + t.cellvspacing*2);
	t.Scroll(target_y, true);
	}
    else if (e.pageY < getPageRect(sb.b).top && t.rows.firstvis && t.rows[t.rows.firstvis])
	{
	// Up a page
	var target_row = t.rows[t.rows.firstvis];
	var target_y = t.vis_height - getRelativeY(target_row);
	t.Scroll(target_y, true);
	}
    }


function tbld_change_width(move, compensate)
    {
    var l=this;
    var t=l.row.table;
    var rw = $(l.resizebdr).width();
    var colinfo = t.cols[l.colnum];

    // Sanity checks on column resizing...
    //if(colinfo.xoffset+colinfo.width+move+rw>l.row.w)
    //	move = l.row.w - rw - colinfo.xoffset - colinfo.width;
    if(colinfo.xoffset+colinfo.width+rw+move<0)
	move=0-colinfo.xoffset-rw;
    if (colinfo.width + move < 3)
	move = 3-colinfo.width;
    if(l.resizebdr.xoffset+move<0)
	move=0-l.resizebdr.xoffset;
    //if(getPageX(l.resizebdr) + t.colsep + t.bdr_width*2 + move >= getPageX(t) + t.param_width)
    //	move = getPageX(t) + t.param_width - getPageX(l.resizebdr) - t.colsep - t.bdr_width*2;

    // Figure how much space on the right of this resize handle we're adjusting, too...
    var cols_right = t.colcount - l.colnum - 1;
    var adj = [];
    var total_right_width = 0;
    for(var j=l.colnum+1; j<t.colcount; j++)
	total_right_width += t.cols[j].width;

    // Adjust the column metadata
    var total_move = move;
    for(var j=l.colnum; j<t.colcount; j++)
	{
	if (j == l.colnum)
	    {
	    // Column to the left of adjustment
	    t.cols[j].width += move;
	    }
	else
	    {
	    // Columns to the right of adjustment
	    if (compensate)
		adj[j] = t.cols[j].width/total_right_width*move;
	    else
		adj[j] = 0;
	    t.cols[j].width -= adj[j];
	    t.cols[j].xoffset += total_move;
	    total_move -= adj[j];
	    }

	// Adjust the resize border lines
	if (t.rows[0] && t.rows[0].cols[j].resizebdr)
	    {
	    var rb = t.rows[0].cols[j].resizebdr;
	    rb.xoffset += total_move;
	    setRelativeX(rb, rb.xoffset);
	    }
	}

    // Adjust the actual header and data rows and columns
    var upd_rows = [];
    for(var i=0; i<=t.rows.last; i++)
	{
	if (i == 0 || i >= t.rows.first)
	    {
	    if (t.ApplyRowGeom(t.rows[i], l.colnum) && t.min_rowheight != t.max_rowheight)
		{
		// Need to update height of row?
		if (t.UpdateHeight(t.rows[i]))
		    {
		    for(var j=i+1; j<=t.rows.last; j++)
			{
			if (t.rows[j].positioned)
			    {
			    t.rows[j].positioned = false;
			    upd_rows.push(t.rows[j]);
			    }
			}
		    }
		}
	    }
	}
    if (upd_rows.length)
	{
	t.PositionRows(upd_rows);
	t.CheckBottom();
	}

    // Update overall table geometry based on header size changes
    t.UpdateGeom();

    return move;
    }


function tbld_reflow_width()
    {
    if (this.hdrrow)
	{
	var logstr = 'Before reflow widths:';
	var ttl = 0;
	for(var i=0; i<this.colcount; i++)
	    {
	    logstr += ' ' + this.cols[i].width;
	    ttl += this.cols[i].width;
	    }
	console.log(logstr + ' (total ' + ttl + ')');

	// What's our space excess or deficit?
	var colinfo = this.cols[this.colcount - 1];
	var total = this.hdrrow.w;
	var curtotal = (colinfo.xoffset + colinfo.width);
	var adj = total - curtotal;
	console.log('Reflowing total ' + total + ', curtotal ' + curtotal + ', adj ' + adj);

	// Go through the columns and proportion the excess/deficit to them
	for(var i=0; i<this.colcount; i++)
	    {
	    this.hdrrow.cols[i].ChangeWidth(adj * this.cols[i].width / curtotal, false);
	    }

	var logstr = 'After reflow widths:';
	var ttl = 0;
	for(var i=0; i<this.colcount; i++)
	    {
	    logstr += ' ' + this.cols[i].width;
	    ttl += this.cols[i].width;
	    }
	console.log(logstr + ' (total ' + ttl + ')');
	}
    }


// Applies the computed row geometry to a given row, and returns
// true if we might need to adjust the row's height.
//
function tbld_apply_row_geom(row, firstcol)
    {
    if (!row)
	return false;
    var change_wrapped_cell = false;
    for(var j=firstcol; j<this.colcount; j++)
	{
	var c=row.cols[j];
	var new_w = this.cols[j].width; // - this.innerpadding*2;
	if (this.colsep > 0 || this.dragcols)
	    new_w -= (this.bdr_width*2 + this.colsep);
	$(c).width(new_w);
	setRelativeX(c, this.cols[j].xoffset);
	if (this.cols[j].wrap != 'no' && this.cols[j].wrap != 'newline')
	    change_wrapped_cell = true;
	}
    return change_wrapped_cell;
    }


function tbld_unsetclick(l,n)
    {
    l.clicked[n] = 0;
    }


// Callback used for obscure and reveal checks from row detail widgets
function tbld_cb_dw_reveal(event)
    {
    /*switch(e.eventName)
	{
	case 'ObscureOK':
	    this.tabctl.ChangeSelection2(e.c);
	    break;
	case 'RevealOK':
	    this.tabctl.ChangeSelection3(e.c);
	    break;
	case 'ObscureFailed':
	case 'RevealFailed':
	    break;
	}*/
    return true;
    }


// Called when the table's layer is revealed/shown to the user
function tbld_cb_reveal(event)
    {
    switch(event.eventName)
	{
	case 'Reveal':
	    if (this.osrc) this.osrc.Reveal(this);
	    this.RefreshRowVisibility();
	    break;
	case 'Obscure':
	    if (this.osrc) this.osrc.Obscure(this);
	    break;
	case 'RevealCheck':
	    pg_reveal_check_ok(event);
	    break;
	case 'ObscureCheck':
	    pg_reveal_check_ok(event);
	    break;
	}
    }


// This is due to a Google Chrome 62 bug.  Sub-divs created
// in a hidden div do not show up when the parent div is made
// visible.  We jiggle them here (things other than the visibility
// toggle below do successfully jiggle the sub-divs also.)
//
// https://bugs.chromium.org/p/chromium/issues/detail?id=778873
// 
function tbld_refresh_row_visibility()
    {
    for(var i=0; i<=this.rows.last; i++)
	{
	var rowobj = this.rows[i];
	if (rowobj && rowobj.vis != 'none')
	    {
	    $(rowobj).css({'visibility': 'hidden'});
	    $(rowobj).css({'visibility': 'inherit'});
	    }
	}
    }


function tbld_rescan_row_visibility()
    {
    this.rows.firstvis = null;
    this.rows.lastvis = null;
    for(var i=this.rows.first; i<=this.rows.last; i++)
	{
	var rowobj = this.rows[i];
	if (rowobj)
	    {
	    rowobj.vis = this.IsRowVisible(i);
	    if (rowobj.vis == 'full' && this.rows.firstvis == null)
		this.rows.firstvis = i;
	    if (rowobj.vis == 'full')
		this.rows.lastvis = i;
	    }
	}
    }


function tbld_remove_row(rowobj)
    {
    if (!rowobj)
	return;
    if (rowobj.table.selected_row == rowobj)
	{
	rowobj.table.selected_row = null;
	rowobj.table.selected = null;
	}
    var slot = rowobj.rownum;
    $(rowobj).css({visibility: "hidden"});
    delete this.rows[slot];
    this.rowdivcache.push(rowobj);
    rowobj.positioned = false;
    for(var i=0; i<rowobj.detail.length; i++)
	{
	var dw = rowobj.detail[i];
	if (dw.parentElement == rowobj)
	    {
	    pg_reveal_event(dw, dw, 'Obscure');
	    $(dw).css
		({
		"visibility": "hidden",
		});
	    this.appendChild(dw);
	    dw.is_visible = 0;
	    dw.ifcProbe(ifEvent).Activate('Close', {});
	    }
	}
    rowobj.detail = [];

    // Update first/last info
    if (this.rows.first == slot)
	{
	while (this.rows.first <= this.rows.last && !this.rows[this.rows.first])
	    this.rows.first++;
	}
    if (this.rows.firstvis == slot)
	{
	while (this.rows.firstvis <= this.rows.last && (!this.rows[this.rows.firstvis] || this.rows[this.rows.firstvis].vis != 'full'))
	    this.rows.firstvis++;
	}
    if (this.rows.last == slot)
	{
	while (this.rows.last >= this.rows.first && !this.rows[this.rows.last])
	    this.rows.last--;
	}
    if (this.rows.lastvis == slot)
	{
	while (this.rows.lastvis >= this.rows.first && (!this.rows[this.rows.lastvis] || this.rows[this.rows.lastvis].vis != 'full'))
	    this.rows.lastvis--;
	}
    if (this.rows.first > this.rows.last)
	{
	this.rows.first = null;
	this.rows.last = null;
	}
    if (this.rows.firstvis > this.rows.lastvis)
	{
	console.log('TABLE ' + this.__WgtrName + ': resetting firstvis/lastvis to null (firstvis > lastvis)');
	this.rows.firstvis = null;
	this.rows.lastvis = null;
	}
    }


function tbld_display_rows(new_rows)
    {
    for(var i=0; i<new_rows.length; i++)
	this.DisplayRow(new_rows[i], new_rows[i].rownum);
    }


// tbld_position_rows (PositionRows) - set the y position of each of the given
// rows from a positioned neighbor row.  When no neighbor is positioned at all,
// the first row is placed at anchor_y, or at the top of the visible area if
// anchor_y is not given.
//
function tbld_position_rows(newrows, anchor_y)
    {
    var pending = newrows.slice().sort((a,b)=>{return a.rownum - b.rownum});
    for(var i=0; i<pending.length; i++)
	pending[i].positioned = false;

    while (pending.length)
	{
	var progress = false;

	// Forward from a positioned row above.
	for(var i=0; i<pending.length; i++)
	    {
	    var row = pending[i];
	    var prev = (row.rownum > 1)?this.rows[row.rownum-1]:null;
	    if (prev && prev.positioned)
		{
		setRelativeY(row, getRelativeY(prev) + $(prev).height() + this.cellvspacing*2 + this.NewrowGap(row.rownum));
		row.positioned = true;
		pending.splice(i--, 1);
		progress = true;
		}
	    }

	// Backward from a positioned row below.
	for(var i=pending.length-1; i>=0; i--)
	    {
	    var row = pending[i];
	    var next = this.rows[row.rownum+1];
	    if (next && next.positioned)
		{
		setRelativeY(row, getRelativeY(next) - this.NewrowGap(next.rownum) - $(row).height() - this.cellvspacing*2);
		row.positioned = true;
		pending.splice(i, 1);
		progress = true;
		}
	    }

	// Nothing to position from: anchor the first remaining row.
	if (!progress && pending.length)
	    {
	    var row = pending.shift();
	    setRelativeY(row, (anchor_y === undefined || anchor_y === null)?(0 - this.scroll_y):anchor_y);
	    row.positioned = true;
	    }
	}
    this.PlaceNewRowY();
    }


function tbld_display_row(rowobj, rowslot)
    {
    this.rows[rowslot] = rowobj;
    rowobj.rownum = rowslot;

    $(rowobj).css({visibility: "inherit"});

    // Update first/last row info and max height
    if (rowslot > 0)
	{
	if (!this.rows.first || this.rows.first > rowslot)
	    this.rows.first = rowslot;
	if (!this.rows.last || this.rows.last < rowslot)
	    this.rows.last = rowslot;
	rowobj.vis = this.IsRowVisible(rowslot);
	if (rowobj.vis == 'full') // not 'partial' or 'none'
	    {
	    if (!this.rows.firstvis || this.rows.firstvis > rowslot)
		this.rows.firstvis = rowslot;
	    if (!this.rows.lastvis || this.rows.lastvis < rowslot)
		this.rows.lastvis = rowslot;
	    }
	if (getRelativeY(rowobj) < this.scroll_minheight || this.scroll_minheight == null)
	    this.scroll_minheight = getRelativeY(rowobj);
	if (rowslot < this.scroll_minrec || this.scroll_minrec == null)
	    this.scroll_minrec = rowslot;
	if (rowslot == this.rows.lastosrc || (getRelativeY(rowobj) + $(rowobj).height() + this.cellvspacing*2 > this.scroll_maxheight))
	    this.scroll_maxheight = getRelativeY(rowobj) + $(rowobj).height() + this.cellvspacing*2;
	if (rowslot > this.scroll_maxrec)
	    this.scroll_maxrec = rowslot;
	}
    }


function tbld_is_row_visible(rowslot)
    {
    var row = this.rows[rowslot];
    var sdy = this.scroll_y;
    var ry = getRelativeY(row);
    var rh = $(row).height();
    if (ry + sdy + rh < 0 || ry + sdy > this.vis_height)
	return 'none';
    if (ry + sdy < 0 || ry + sdy + rh > this.vis_height)
	return 'partial';
    return 'full';
    }


function tbld_show_selection()
    {
    if (this.initselect != 1)
	{
	this.initselect = 1;
	this.RedrawAll(null, true);
	}
    }


function tbld_instantiate_row(parentDiv, x, y)
    {
    // Check the cache
    if (this.rowdivcache.length)
	{
	var row = this.rowdivcache.pop();
	moveTo(row, x, y);
	this.ApplyRowGeom(row, 0);
	for(var j in row.cols)
	    {
	    row.cols[j].data = '';
	    row.cols[j].capdata = '';
	    }
	return row;
	}

    // Build the row
    var row = htr_new_layer(this.param_width - this.cellhspacing*2, parentDiv);

    htr_setzindex(row, 1);
    htr_init_layer(row, this, "tabledynamic");
    var rbc = wgtrGetServerProperty(this,"row_border_color");
    var rbr = wgtrGetServerProperty(this,"row_border_radius");
    var rsc = wgtrGetServerProperty(this,"row_shadow_color");
    var rso = wgtrGetServerProperty(this,"row_shadow_offset");
    var rsr = wgtrGetServerProperty(this,"row_shadow_radius");
    if ((rsr === null || rsr === undefined) && rso !== null && rso !== undefined)
	rsr = rso+1;
    row.w = this.param_width - this.cellhspacing*2;
    $(row).css
	({
	"left": x + "px",
	"top": y + "px",
	"width": row.w + "px",
	"visibility": "hidden",
	"border": "1px solid " + (rbc?rbc:"transparent"),
	"border-radius": (rbr?rbr:0) + "px",
	"background-clip": "padding-box",
	"clip": "auto"
	});
    if (rsr)
	{
	if (!rsc) rsc = "black";
	$(row).css
	    ({
	    "box-shadow": rso + "px " + rso + "px " + rsr + "px " + rsc,
	    });
	}
    row.table = this;
    row.subkind = "row";
    row.select=tbld_select;
    row.deselect=tbld_deselect;
    row.newselect=tbld_newselect;
    row.mouseover=tbld_domouseover;
    row.mouseout=tbld_domouseout;
    row.showdetail=tbld_showdetail;
    row.hidedetail=tbld_hidedetail;
    row.updatedetail = tbld_update_detail;
    row.needs_redraw = false;
    row.detail = [];

    // Build the cells for the row
    row.cols=new Array(this.colcount);
    for(var j=0;j<this.colcount;j++)
	{
	var col = row.cols[j] = htr_new_layer(null,row);
	htr_init_layer(col, this, "tabledynamic");
	col.ChangeWidth = tbld_change_width;
	col.row = row;
	col.table = this;
	col.colnum = j;
	col.xoffset = this.cols[j].xoffset;
	col.subkind = "cell";
	col.initwidth=this.cols[j].width; //-this.innerpadding*2;
	if (this.colsep > 0 || this.dragcols)
	    col.initwidth -= (this.bdr_width*2 + this.colsep);
	$(col).css
	    ({
	    "cursor": "default",
	    "left": col.xoffset + "px",
	    "top": this.innerpadding + "px",
	    "overflow": "hidden",
	    "width": col.initwidth + "px",
	    "visibility": "inherit",
	    });
	}

    return row;
    }


function tbld_osrc_dispatch_retry()
    {
    this.dispatch_retry = null;
    this.OsrcDispatch();
    }


function tbld_osrc_request(request, param)
    {
    if (request == 'ScrollTo' && this.rows.lastosrc !== null && param.end > this.rows.lastosrc)
	{
	param.end = this.rows.lastosrc;
	if (param.start > param.end)
	    param.start = (param.end > 0)?param.end:1;
	}
    var item = {type: request};
    for(var p in param)
	item[p] = param[p];
    this.osrc_request_queue.push(item);
    this.OsrcDispatch();
    }


function tbld_osrc_dispatch()
    {
    if (this.osrc_busy)
	return;

    // The osrc is in the middle of something (a query, a move, a realign):
    // try again shortly.
    if (this.osrc.pending && this.osrc_request_queue.length)
	{
	if (!this.dispatch_retry)
	    this.dispatch_retry = pg_addsched_fn(this, "OsrcDispatchRetry", [], 100);
	return;
	}
    
    // Scan through requests
    do  {
	var item = this.osrc_request_queue.shift();
	}
	while (this.osrc_request_queue.length && this.osrc_request_queue[0].type == item.type);
    if (!item)
	return;

    // Run the request
    switch(item.type)
	{
	case 'ScrollTo':
	    this.osrc_busy = true;
	    //this.log.push("Calling ScrollTo(" + item.start + "," + item.end + ") on osrc, stat=" + (this.osrc.pending?'pending':'not-pending'));
	    //console.log("Calling ScrollTo(" + item.start + "," + item.end + ") on osrc, stat=" + (this.osrc.pending?'pending':'not-pending'));
	    this.osrc.ScrollTo(item.start, item.end);
	    break;

	case 'MoveToRecord':
	    this.osrc_busy = true;
	    //this.log.push("Calling MoveToRecord(" + item.rownum + ") on osrc, stat=" + (this.osrc.pending?'pending':'not-pending'));
	    //console.log("Calling MoveToRecord(" + item.rownum + ") on osrc, stat=" + (this.osrc.pending?'pending':'not-pending'));
	    this.osrc.MoveToRecord(item.rownum, this);
	    break;

	default:
	    return;
	}
    }


/*function tbld_dispatch(dclass)
    {
    if (this.dispatch_queue[dclass] === undefined)
	{
	this.dispatch_queue[dclass] = [];
	this.dispatch_queue[dclass].active_cnt = 0;
	}
    while (this.dispatch_queue[dclass].active_cnt < this.dispatch_parallel_max && this.dispatch_queue[dclass].length > 0)
	{
	let item = this.dispatch_queue[dclass].shift();
	this.dispatch_queue[dclass].active_cnt++;

	// do request
	if (item.callback)
	    item.callback(item.data);
	this.dispatch_queue[dclass].active_cnt--;
	this.Dispatch(dclass);
	if (this.dispatch_queue[dclass].length == 0 && this.dispatch_queue[dclass].active_cnt == 0 && item.completion)
	    item.completion();
	}
    }


function tbld_request(dclass, data, callback, completion)
    {
    if (this.dispatch_queue[dclass] === undefined)
	{
	this.dispatch_queue[dclass] = [];
	this.dispatch_queue[dclass].active_cnt = 0;
	}
    this.dispatch_queue[dclass].push({data:data, callback:callback, completion:completion});
    this.Dispatch(dclass);
    }*/


// Update the overall geometry of the table visual area based on the
// available height and header row height.
function tbld_update_geom()
    {
    this.vis_offset = (this.hdrrow)?($(this.hdrrow).height() + this.cellvspacing*2):0;
    this.vis_height = this.param_height - this.vis_offset;
    if (this.max_rowheight == this.param_height)
	this.max_rowheight = this.vis_height;
    this.max_display = Math.ceil(this.vis_height / this.min_rowheight);
    if (this.rowcache_size < this.max_display*2)
	this.rowcache_size = this.max_display*2;
    this.target_range = {start:1, end:this.rowcache_size};
    $(this.scrollctr).css
	({
	"visibility": "inherit",
	"top": this.vis_offset + "px",
	"left": "0px",
	"overflow": "hidden",
	"height": (this.param_height - this.vis_offset) + "px",
	"width": this.param_width + "px"
	});
    $(this.scrollbar).css(
	{
	//"top": (((this.has_header)?($(this.hdrrow).height() + this.cellvspacing):0) + $(this).position().top) + "px",
	"top": (((this.has_header)?(this.hdrrow.offsetHeight + this.cellvspacing):0) + getPosition(this).top) + "px",
	});
    $($(this.scrollbar).find('td')[1]).css(
	{
	"height": (this.vis_height - 2*18 - 1) + "px"
	});
    }


function tbld_init(param)
    {
    var t = param.table;
    var scroll = param.scroll;
    ifc_init_widget(t);
    t.table = t;
    t.param_width = param.width;
    t.param_height = param.height;
    t.dragcols = param.dragcols;
    t.colsep = param.colsep;
    t.colsepbg = param.colsep_bgnd;
    t.colsepmode = param.colsep_mode;
    t.gridinemptyrows = param.gridinemptyrows;
    t.allowselect = param.allow_selection;
    t.showselect = param.show_selection;
    t.initselect = param.initial_selection;
    t.initselect_orig = param.initial_selection;
    t.allowdeselect = param.allow_deselection;
    t.datamode = param.dm;
    t.has_header = param.hdr;
    t.demand_scrollbar = param.demand_sb;
    t.rowcache_size = param.rcsize?param.rcsize:0;
    t.cr = 0;
    t.rowdivcache = [];
    t.followcurrent = param.followcurrent>0?true:false;
    t.hdr_bgnd = param.hdrbgnd;
    htr_init_layer(t, t, "tabledynamic");
    t.scrollbar = scroll;
    htr_init_layer(t.scrollbar, t, "tabledynamic");
    t.scrollbar.Click = tbld_bar_click;
    var imgs = pg_images(t.scrollbar);
    for(var img in imgs)
	{
	imgs[img].kind = 'tabledynamic';
	imgs[img].layer = null;
	if (imgs[img].name == 'u')
	    t.up = imgs[img];
	else if (imgs[img].name == 'd')
	    t.down = imgs[img];
	}
    t.box=htr_subel(scroll,param.boxname);
    htr_init_layer(t.box, t, "tabledynamic");
    t.scrollbar.b=t.box;
    t.up.Click=tbld_up_click;
    t.down.Click=tbld_down_click;
    t.box.Click = new Function( );
    t.scrollbar.table = t.up.table = t.down.table = t.box.table = t;
    t.up.subkind='up';
    t.down.subkind='down';
    t.box.subkind='box';
    t.scrollbar.subkind='bar';
    /*t.dispatch_queue = {};
    t.dispatch_parallel_max = 1;
    t.Dispatch = tbld_dispatch;
    t.Request = tbld_request;*/
    t.osrc_request_queue = [];
    t.osrc_busy = false;
    //t.log = [];
    t.ttf_string = '';
    t.selected_row = null;
    t.selected = null;
    
    t.rowheight=param.min_rowheight>0?param.min_rowheight:15;
    t.min_rowheight = param.min_rowheight;
    t.max_rowheight = param.max_rowheight;
    t.innerpadding=param.innerpadding;
    t.cellhspacing=param.cellhspacing>0?param.cellhspacing:1;
    t.cellvspacing=param.cellvspacing>0?param.cellvspacing:1;
    t.textcolor=param.textcolor;
    t.textcolorhighlight=param.textcolorhighlight?param.textcolorhighlight:param.textcolor;
    t.textcolornew=param.newrow_textcolor;
    t.titlecolor=param.titlecolor;
    t.row_bgnd1=param.rowbgnd1?param.rowbgnd1:"bgcolor='white'";
    t.row_bgnd2=param.rowbgnd2?param.rowbgnd2:t.row_bgnd1;
    t.row_bgndhigh=param.rowbgndhigh?param.rowbgndhigh:"bgcolor='black'";
    t.row_bgndnew=param.newrow_bgnd;
    t.cols=param.cols;
    t.colcount=0;
    for(var i in t.cols)
	{
	if(t.cols[i])
	    t.colcount++;
	else
	    delete t.cols[i];
	}
    if (param.osrc)
	t.osrc = wgtrGetNode(t, param.osrc, "widget/osrc");
    else
	t.osrc = wgtrFindContainer(t, "widget/osrc");
    if(!t.osrc || !(t.colcount>0))
	{
	alert('table widget requires an objectsource and at least one column');
	return t;
	}

    // Main table widget methods
    t.RedrawAll = tbld_redraw_all;
    t.InstantiateRow = tbld_instantiate_row;
    t.DisplayRow = tbld_display_row;
    t.DisplayRows = tbld_display_rows;
    t.RemoveRow = tbld_remove_row;
    t.PositionRows = tbld_position_rows;
    t.IsRowVisible = tbld_is_row_visible;
    t.RescanRowVisibility = tbld_rescan_row_visibility;
    t.RefreshRowVisibility = tbld_refresh_row_visibility;
    t.UpdateThumb = tbld_update_thumb;
    t.UpdateScrollbar = tbld_update_scrollbar;
    t.FormatRow = tbld_format_row;
    t.FormatCell = tbld_format_cell;
    t.UpdateHeight = tbld_update_height;
    t.ClearRows = tbld_clear_rows;
    t.FindOsrcValue = tbld_find_osrc_value;
    t.SetupRowData = tbld_setup_row_data;
    t.BringIntoView = tbld_bring_into_view;
    t.Scroll = tbld_scroll;
    t.SchedScroll = tbld_sched_scroll;
    t.ThumbScroll = tbld_thumb_scroll;
    t.BeginNewRow = tbld_begin_newrow;
    t.EndNewRow = tbld_end_newrow;
    t.PlaceNewRow = tbld_place_newrow;
    t.PlaceNewRowY = tbld_place_newrow_y;
    t.NewrowGap = tbld_newrow_gap;
    t.SchedThumbScroll = tbld_sched_thumb_scroll;
    t.CheckBottom = tbld_check_bottom;
    t.ApplyRowGeom = tbld_apply_row_geom;
    t.InitBH = tbld_init_bh;
    t.OsrcDispatch = tbld_osrc_dispatch;
    t.OsrcRequest = tbld_osrc_request;
    t.OsrcDispatchRetry = tbld_osrc_dispatch_retry;
    t.dispatch_retry = null;
    t.EndTTF = tbld_end_ttf;
    t.CheckHighlight = tbld_check_highlight;
    t.UpdateGeom = tbld_update_geom;
    t.ReflowWidth = tbld_reflow_width;
    t.ShowSelection = tbld_show_selection;
    t.LogStatus = tbld_log_status;
    t.ParseItemlist = tbld_parse_itemlist;
    t.FindClickedItem = tbld_find_clicked_item;
    t.UpdateDragOutline = tbld_update_drag_outline;

    // ObjectSource integration
    t.IsDiscardReady = new Function('return true;');
    t.DataAvailable = tbld_clear_rows;
    t.ObjectAvailable = tbld_replica_changed;
    t.ReplicaMoved = tbld_replica_moved;
    t.OperationComplete = tbld_operation_complete;
    t.ScrollCanceled = tbld_scroll_canceled;
    t.ObjectDeleted = tbld_object_deleted;
    t.ObjectCreated = tbld_object_created;
    t.ObjectModified = tbld_object_modified;
    t.osrc.Register(t);
    
    if (param.windowsize > 0)
	{
	t.windowsize = param.windowsize;
	}
    else if (t.datamode == 1) // propsheet mode
	{
	t.windowsize = Math.floor((param.height - t.rowheight)/t.rowheight);
	}
    else
	{
	t.windowsize = t.osrc.replicasize;
	}

    // Sanity bounds checks on visible records
    if (t.windowsize > (param.height - t.rowheight)/t.rowheight)
	t.windowsize = Math.floor((param.height - t.rowheight)/t.rowheight);
    if (t.datamode != 1 && t.windowsize > t.osrc.replicasize)
	t.windowsize = t.osrc.replicasize;

    t.totalwindowsize = t.windowsize + 1;
    if (!t.has_header)
	t.windowsize = t.totalwindowsize;
    t.firstdatarow = t.has_header?1:0;

    // Handle column resizing and columns without widths
    var total_w = 0;
    for (var i in t.cols)
	{
	if (t.cols[i].width < 0)
	    t.cols[i].width = 64;
	total_w += t.cols[i].width;
	}
    var adj = (param.width - t.cols.length*t.innerpadding*2) / total_w;
    for (var i in t.cols)
	{
	t.cols[i].width *= adj;
	}

    // Column x offsets
    var xoffset = 0;
    for(var i in t.cols)
	{
	t.cols[i].xoffset = xoffset + t.innerpadding;
	xoffset += t.cols[i].width + t.innerpadding*2;
	}

    // which col do we group the rows by?
    t.grpby = -1;
    for (var i in t.cols)
	{
	if (t.cols[i].group)
	    t.grpby = i;
	}

    t.maxwindowsize = t.windowsize;
    t.maxtotalwindowsize = t.totalwindowsize;
    t.rows = {first:null, last:null, firstvis:null, lastvis:null, lastosrc:null};
    setClipWidth(t, param.width);
    setClipHeight(t, param.height);
    t.subkind='table';
    t.bdr_width = (t.colsep > 0)?3:0;
    t.target_y = null;
    t.scroll_to_rec = null;
    t.scroll_to_end = false;
    t.followed_cr = null;
    t.newrow = null;
    t.newrow_slot = null;
    t.newrow_pos = param.newrow_pos?param.newrow_pos:'end';
    t.thumb_total = 0;
    t.thumb_per_view = 0;

    // Set up header row.
    if (t.max_rowheight == -1)
	t.max_rowheight = param.height;
    if (t.has_header)
	{
	t.rows[0] = t.hdrrow = t.InstantiateRow(t,0,0);
	t.UpdateHeight(t.hdrrow);
	t.hdrrow.rownum = 0;
	}

    // Draw the draggable column separator lines
    if ((t.colsep > 0 || t.dragcols) && t.has_header)
	{
	for(var j=0;j<t.colcount;j++)
	    {
	    var l = t.rows[0].cols[j];
	    l.resizebdr = htr_new_layer(t.bdr_width*2 + t.colsep, t);
	    $(l.resizebdr).css
		({
		"cursor": "move", 
		"height": (t.colsepmode == 0)?(((t.gridinemptyrows)?(t.param_height):t.rowheight) + "px"):(t.rowheight + "px"), 
		"visibility": "inherit",
		"width": t.colsep + t.bdr_width*2 + "px",
		"padding-left": t.bdr_width + "px",
		"padding-right": t.bdr_width + "px",
		"top": getRelativeY(t.rows[0]) + getRelativeY(l) + "px",
		"left": getRelativeX(t.rows[0]) + getRelativeX(l)+$(l).width() + "px"
		});
	    l.resizebdr.xoffset = getRelativeX(t.rows[0]) + getRelativeX(l)+$(l).width();
	    htr_init_layer(l.resizebdr, t, "tabledynamic");
	    l.resizebdr.subkind = "cellborder";
	    l.resizebdr.cell = l;
	    htr_setzindex(l.resizebdr, 2);
	    $(l.resizebdr).html('<div style="height:100%; width:' + t.colsep + 'px; background-color:' + (t.colsepbg?t.colsepbg.substr(18, t.colsepbg.length-19):"black") + '"></div>');
	    htr_set_event_target(l.resizebdr.firstChild, l.resizebdr);
	    }
	}

    // Write content into the header row
    if (t.has_header)
	{
	t.rows[0].subkind='headerrow';
	t.rows[0].subkind='headerrow';
	htr_setbackground(t.rows[0], t.hdr_bgnd);
	for(var i=0;i<t.colcount;i++)
	    {
	    t.rows[0].cols[i].subkind='headercell';
	    t.rows[0].cols[i].data = t.cols[i].title;
	    t.FormatCell(t.rows[0].cols[i], t.titlecolor);
	    }
	t.UpdateHeight(t.hdrrow);
	t.DisplayRow(t.hdrrow, 0);

	t.column_widgets = wgtrFindMatchingDescendents(t, 'widget/table-column');
	for(var i=0; i<t.column_widgets.length; i++)
	    {
	    if (i >= t.cols.length - 1) continue;
	    var cw = t.column_widgets[i];
	    ifc_init_widget(cw);
	    t.cols[i].widget = cw;
	    cw.hdrrow = t.hdrrow;
	    cw.table = t;
	    cw.colnum = i;
	    cw.colhdr = t.hdrrow.cols[i];
	    cw.col = t.cols[i];
	    cw.visible = 1;
	    cw.visible_width = t.cols[i].width;
	    cw.GetSelectedGeom = tbld_get_selected_column_geom;
	    var iv = cw.ifcProbeAdd(ifValue);
	    iv.Add("title", tbld_get_coltitle, tbld_set_coltitle);
	    iv.Add("visible", tbld_get_visible, tbld_set_visible);
	    }
	}

    t.scroll_maxheight = null;
    t.scroll_maxrec = null;
    t.scroll_minheight = null;
    t.scroll_minrec = null;

    // Create scroll div
    t.scrollctr = htr_new_layer(t.param_width, t);
    htr_init_layer(t.scrollctr, t, "tabledynamic");

    // set working area height and scrollbar size
    t.UpdateGeom();

    t.scrolldiv = htr_new_layer(t.param_width, t.scrollctr);
    htr_init_layer(t.scrolldiv, t, "tabledynamic");
    t.scrolldiv.subkind = "scrolldiv";
    t.scroll_y = 0;
    $(t.scrolldiv).css
	({
	"visibility": "inherit",
	"top": t.scroll_y + "px",
	"left": "0px",
	});

    // Scrollbar styling
    //$(t.scrollbar).find('td:has(img),div').css({'background-color':'rgba(128,128,128,0.2)'});
    if (t.demand_scrollbar)
	$(t.scrollbar).css({"opacity": 0.0, "visibility": "hidden"});
    if (window.tbld_mcurrent == undefined)
	window.tbld_mcurrent = null;

    // No data message
    var ndm = document.createElement("div");
    $(ndm).css({"position":"absolute", "width":"100%", "text-align":"center", "left":"0px"});
    $(ndm).attr({"id":"ndm"});
    $(t).append(ndm);

    // Events
    var ie = t.ifcProbeAdd(ifEvent);
    ie.Add("Check");
    ie.Add("Uncheck");
    ie.Add("Click");
    ie.Add("DblClick");
    ie.Add("RightClick");
    ie.Add("ClickItem");
    ie.Add("DragStartItem");
    ie.Add("DragDropItem");
    ie.Add("DragCancelItem");

    // Actions
    var ia = t.ifcProbeAdd(ifAction);
    ia.Add("Clear", tbld_clear_rows);
    ia.Add("ShowSelection", tbld_show_selection);
    ia.Add("Refresh", tbld_refresh);

    // Request reveal/obscure notifications
    t.Reveal = tbld_cb_reveal;
    pg_reveal_register_listener(t);

    // Get geometry of currently selected row
    t.GetSelectedGeom = tbld_get_selected_geom;

    // Locate any row detail subwidgets
    t.detail_widgets = wgtrFindMatchingDescendents(t, 'widget/table-row-detail');
    for(var i=0; i<t.detail_widgets.length; i++)
	{
	var dw = t.detail_widgets[i];
	dw.table = t;
	dw.Reveal = tbld_cb_dw_reveal;
	pg_reveal_register_triggerer(dw);
	dw.display_for = 1;
	dw.is_visible = 0;
	dw.display_order = i;
	ifc_init_widget(dw);
	var ie = dw.ifcProbeAdd(ifEvent);
	ie.Add("Open");
	ie.Add("Close");
	var iv = dw.ifcProbeAdd(ifValue);
	iv.Add("display_for", tbld_get_displayfor, tbld_set_displayfor);
	dw.showcontainer = tbld_detail_showcontainer;
	}

    // Easing function for touch drag
    if (!$.easing.tostop)
	{
	$.easing.tostop = function(x,t,b,c,d)
	    {
	    var pct = t/d;
	    return b + c*Math.pow(pct,1/4);
	    }
	}

    t.InitBH();

    return t;
    }

function tbld_init_bh()
    {
    var ndm = $(this).children('#ndm');
    ndm.show();
    ndm.text(wgtrGetServerProperty(this,"nodata_message"));
    ndm.css({"top":((this.param_height - ndm.height())/2) + "px", "color":wgtrGetServerProperty(this,"nodata_message_textcolor") });
    }

function tbld_touchstart(e)
    {
    if (!e.layer || !e.layer.table) return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    var t = e.layer.table;
    var touches = e.Dom2Event.changedTouches;
    tbld_mcurrent = t;
    for(var i=0; i<touches.length; i++)
	tbld_touches.push({pageX:toLayoutPx(touches[i].pageX), pageY:toLayoutPx(touches[i].pageY), table:t, identifier:touches[i].identifier, ts:pg_timestamp()});
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

function tbld_touchmove(e)
    {
    var touches = e.Dom2Event.changedTouches;
    for(var i=0; i<touches.length; i++)
	{
	for(var j=0; j<tbld_touches.length; j++)
	    {
	    if (tbld_touches[j].identifier == touches[i].identifier)
		{
		var t = tbld_touches[j].table;
		if (tbld_touches[j].pageY)
		    {
		    var ydiff = toLayoutPx(touches[i].pageY) - tbld_touches[j].pageY;
		    var new_ts = pg_timestamp();
		    tbld_touches[j].speed = ydiff / (new_ts - tbld_touches[j].ts + 1);
		    tbld_touches[j].ts = new_ts;
		    tbld_touches[j].pageY = toLayoutPx(touches[i].pageY);
		    t.Scroll(t.scroll_y + ydiff, false);
		    }
		}
	    }
	}
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

function tbld_touchend(e)
    {
    //tbld_touchmove(e);
    var touches = e.Dom2Event.changedTouches;
    for(var i=0; i<touches.length; i++)
	{
	for(var j=0; j<tbld_touches.length; j++)
	    {
	    if (tbld_touches[j].identifier == touches[i].identifier)
		{
		var t = tbld_touches[j].table;
		t.Scroll(t.scroll_y + tbld_touches[j].speed * 200, "tostop");
		tbld_touches.splice(j, 1);
		break;
		}
	    }
	}
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

function tbld_touchcancel(e)
    {
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

function tbld_mouseover(e)
    {
    var ly = e.layer;
    if(ly.kind && ly.kind=='tabledynamic')
        {
	if (ly.table && !ly.table.has_mouse)
	    {
	    var t = ly.table;
	    t.has_mouse = true;
	    if (tbld_mcurrent && tbld_mcurrent != t)
		{
		tbld_mcurrent.has_mouse = false;
		if (tbld_mcurrent.demand_scrollbar)
		    {
		    tbld_mcurrent.UpdateScrollbar();
		    }
		}
	    tbld_mcurrent = t;
	    if (t.demand_scrollbar)
		{
		t.UpdateScrollbar();
		}
	    }
        if(ly.subkind=='cellborder')
            {
            ly=ly.cell.row;
            }
	else if ((ly.subkind == 'cell' || ly.subkind == 'headercell') && (!ly.table || ly.table.cols[ly.colnum].type != 'image'))
	    {
	    var t = ly.table;
	    if (ly.firstChild && ly.firstChild.firstChild && ly.firstChild.firstChild.nodeType != Node.TEXT_NODE)
		{
		//var cell_width = getdocWidth(ly.firstChild.firstChild);
		var cell_width = $(ly.firstChild.firstChild).width();
		if (t.colsep > 0 || t.dragcols)
		    cell_width += (t.bdr_width*2 + t.colsep);
		if (t.cols[ly.colnum].width < cell_width && ly.data)
		    ly.tipid = pg_tooltip(ly.data, e.pageX, e.pageY);
		}
	    }
        if(ly.subkind=='row' || ly.subkind=='cell')
            {
	    var orig_ly = ly;
            if(ly.row) ly=ly.row;
	    if (ly.table.allowselect)
		{
		if(tbld_current) tbld_current.mouseout();
		if (ly.mouseover)
		    {
		    tbld_current=ly;
		    tbld_current.mouseover();
		    }
		}
	    if (orig_ly.subkind == 'cell' && orig_ly.cell && orig_ly.cell != ly)
		{
		// itemlist item mouseover
		var colinfo = orig_ly.table.cols[orig_ly.colnum];
		if (colinfo && colinfo.type == 'itemlist')
		    {
		    var item = orig_ly.cell.itemlist[$(orig_ly).index()];
		    orig_ly.tipid = pg_tooltip(item.item, e.pageX, e.pageY);
		    }
		}
            }
        }
    if(!(  ly.kind && ly.kind=='tabledynamic' && 
           (ly.subkind=='row' || ly.subkind=='cell'
           )) && tbld_current && tbld_current.table.allowselect)
        {
        tbld_current.mouseout();
        tbld_current=null;
        }
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

function tbld_mouseout(e)
    {
    var ly = e.layer;
    if(ly.kind && ly.kind=='tabledynamic')
	{
	if (ly.subkind == 'cell' || ly.subkind == 'headercell')
	    {
	    if (ly.tipid)
		{
		pg_canceltip(ly.tipid);
		ly.tipid = null;
		}
	    }
	}
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

function tbld_wheel(e)
    {
    /*var ly = e.layer;
    if (ly.kind && ly.kind == 'tabledynamic' && ly.table)
	ly = ly.table;
    if (ly && wgtrIsNode(ly) && wgtrGetType(ly) != 'widget/table')
	ly = wgtrGlobalFindContainer(ly, 'widget/table');
    if (ly && wgtrIsNode(ly) && wgtrGetType(ly) != 'widget/table')*/
	ly = tbld_mcurrent;
    if (ly && wgtrIsNode(ly) && wgtrGetType(ly) == 'widget/table')
	{
	if (e.pageX >= getPageRect(ly).left &&
	    e.pageX < getPageRect(ly).left + ly.param_width &&
	    e.pageY >= getPageRect(ly).top &&
	    e.pageY < getPageRect(ly).top + ly.param_height)
	    {
	    if (e.Dom2Event.deltaMode == 0)
		var multiplier = 1;
	    else if (e.Dom2Event.deltaMode == 1)
		var multiplier = (ly.has_header)?($(ly.rows[0]).height()):16;
	    else if (e.Dom2Event.deltaMode == 2)
		var multiplier = ly.vis_height;
	    else
		var multiplier = 1;
	    var amt_to_move = e.Dom2Event.deltaY * multiplier;
	    ly.Scroll(ly.scroll_y - amt_to_move, true);
	    return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
	    }
	}
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

function tbld_end_ttf()
    {
    this.ttf_timeout = null;
    this.ttf_string = '';
    }

function tbld_check_highlight(cell, str)
    {
    // Title data
    if (cell.titledata)
	{
	var pos = cell.titledata.toLowerCase().indexOf(this.ttf_string.toLowerCase());
	if (pos >= 0)
	    {
	    var sel = window.getSelection();
	    var r = document.createRange();
	    r.selectNodeContents(cell.el_title);
	    r.setStart(cell.el_title.firstChild.firstChild, pos);
	    r.setEnd(cell.el_title.firstChild.firstChild, pos + this.ttf_string.length);
	    sel.removeAllRanges();
	    sel.addRange(r);
	    return true;
	    }
	}

    // Main data
    if (cell.data)
	{
	var pos = cell.data.toLowerCase().indexOf(this.ttf_string.toLowerCase());
	if (pos >= 0)
	    {
	    var sel = window.getSelection();
	    var r = document.createRange();
	    r.selectNodeContents(cell.el_text);
	    r.setStart(cell.el_text.firstChild.firstChild, pos);
	    r.setEnd(cell.el_text.firstChild.firstChild, pos + this.ttf_string.length);
	    sel.removeAllRanges();
	    sel.addRange(r);
	    return true;
	    }
	}

    return false;
    }


// tbld_find_clicked_item - Determine which item in an itemlist was clicked
//
function tbld_find_clicked_item(cell, e)
    {
    // working with a subelement of the cell?
    if (cell.cell)
	cell = cell.cell;
    if (!cell.data || cell.data == 'null' || cell.data == '')
	return null;

    var items = cell.itemlist;

    // Find the item container div
    var container = cell.firstChild;
    if (!container || container.tagName != 'P')
	return null;
    var flex_div = container.firstChild;
    if (!flex_div || flex_div.tagName != 'DIV')
	return null;

    // Check each item div
    var item_divs = $(flex_div).children('div');
    for (var i = 0; i < item_divs.length && i < items.length; i++)
	{
	var item_div = item_divs[i];
	var offset = getPageRect(item_div);
	var width = $(item_div).outerWidth();
	var height = $(item_div).outerHeight();

	if (e.pageX >= offset.left && e.pageX < offset.left + width &&
	    e.pageY >= offset.top && e.pageY < offset.top + height)
	    {
	    return {
		text: items[i].item,
		key: items[i].key,
		index: i,
		element: item_div
	    };
	    }
	}

    return null;
    }

// tbld_create_drag_outline - Create a visual outline of the dragged item
//
function tbld_create_drag_outline(item_element, table)
    {
    var outline = document.createElement('div');
    var rect = getPageRect($(item_element).get(0));
    
    $(outline).css({
	'position': 'fixed',
	'left': rect.left + 'px',
	'top': rect.top + 'px',
	'width': rect.width + 'px',
	'height': rect.height + 'px',
	'border': '2px dashed #666',
	'background-color': 'rgba(200, 200, 200, 0.5)',
	'pointer-events': 'none',
	'z-index': 10000,
	'box-sizing': 'border-box'
    });

    // Copy the text content
    var content = $(item_element).clone();
    $(content).css({
	'opacity': '0.7',
	'pointer-events': 'none'
    });
    $(outline).append(content);

    document.body.appendChild(outline);
    return outline;
    }


// tbld_update_drag_outline - Update the position of the drag outline
//
function tbld_update_drag_outline(outline, x, y)
    {
    if (outline)
	{
	$(outline).css({
	    'left': x + 'px',
	    'top': y + 'px'
	});
	}
    }


// tbld_remove_drag_outline - Remove the drag outline
//
function tbld_remove_drag_outline(outline)
    {
    if (outline && outline.parentNode)
	{
	outline.parentNode.removeChild(outline);
	}
    }


function tbld_keydown(e)
    {
    e = e.Dom2Event;
    var t = tbld_mcurrent;
    if (t && !window.eb_current && !window.tx_current)
	{
	var ttf = wgtrGetServerProperty(t, 'type_to_find');
	if (ttf == 'yes' || ttf == 1 || ttf == 'on' || ttf == 'true')
	    ttf = true;
	else
	    ttf = false;
	if (e.keyCode == e.DOM_VK_HOME || e.key == 'Home')
	    {
	    var target_row = t.rows[t.rows.first];
	    var target_y = t.vis_height - getRelativeY(target_row);
	    t.Scroll(target_y, true);
	    }
	else if (e.keyCode == e.DOM_VK_END || e.key == 'End')
	    {
	    var target_row = t.rows[t.rows.last];
	    var target_y = 0 - (getRelativeY(target_row) + $(target_row).height() + t.cellvspacing*2);
	    t.Scroll(target_y, true);
	    }
	else if (e.keyCode == e.DOM_VK_PAGE_UP || e.key == 'PageUp')
	    {
	    var target_row = t.rows[t.rows.firstvis];
	    if (target_row)
		{
		var target_y = t.vis_height - getRelativeY(target_row);
		t.Scroll(target_y, true);
		}
	    }
	else if (e.keyCode == e.DOM_VK_PAGE_DOWN || e.key == 'PageDown' || (e.key == ' ' && !t.ttf_string))
	    {
	    var target_row = t.rows[t.rows.lastvis];
	    if (target_row)
		{
		var target_y = 0 - (getRelativeY(target_row) + $(target_row).height() + t.cellvspacing*2);
		t.Scroll(target_y, true);
		}
	    }
	else if (e.keyCode == e.DOM_VK_UP || e.key == 'ArrowUp')
	    {
	    if (t.rows.firstvis !== null)
		t.BringIntoView(t.rows.firstvis-1);
	    }
	else if (e.keyCode == e.DOM_VK_DOWN || e.key == 'ArrowDown')
	    {
	    if (t.rows.lastvis !== null)
		t.BringIntoView(t.rows.lastvis+1);
	    }
	else if (ttf && e.which)
	    {
	    if (t.ttf_timeout)
		pg_delsched(t.ttf_timeout);
	    t.ttf_timeout = pg_addsched_fn(t, "EndTTF", [], 800);
	    var old_str = t.ttf_string;
	    if (e.which == 8)
		t.ttf_string = t.ttf_string.substring(0, t.ttf_string.length-1);
	    else
		t.ttf_string += String.fromCharCode(e.which);
	    var found = false;
	    if (t.ttf_string)
		{
		for(var i = t.rows.first; i<= t.rows.last && !found; i++)
		    {
		    var row = t.rows[i];
		    for(var c in row.cols)
			{
			var col = row.cols[c];
			if (t.cols[col.colnum].type != 'check' && t.cols[col.colnum].type != 'image' && t.cols[col.colnum].type != 'checkbox')
			    {
			    if (t.CheckHighlight(col, t.ttf_string))
				{
				t.BringIntoView(i);
				found = true;
				break;
				}
			    }
			}
		    }
		if (!found)
		    {
		    t.ttf_string = old_str;
		    }
		}
	    else
		{
		window.getSelection().removeAllRanges();
		}
	    }
	}
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

function tbld_contextmenu(e)
    {
    var ly = e.layer;
    if(ly.kind && ly.kind=='tabledynamic')
        {
        if(ly.subkind=='row' || ly.subkind=='cell')
            {
	    var orig_ly = ly;
            if(ly.row) ly=ly.row;
	    if(e.which == 3 && ly.table.ifcProbe(ifEvent).Exists("RightClick"))
		{
		var event = new Object();
		event.Caller = ly.table;
		if (orig_ly.subkind == 'cell')
		    {
		    event.Column = ly.table.cols[orig_ly.colnum].fieldname;
		    event.ColumnValue = orig_ly.data;
		    }
		event.recnum = ly.rownum;
		event.selected = ly.table.selected;
		event.data = new Object();
		event.X = e.pageX;
		event.Y = e.pageY;
		var rec=ly.table.osrc.replica[ly.rownum];
		if(rec)
		    {
		    for(var i in rec)
			{
			event.data[rec[i].oid]=rec[i].value;
			if (rec[i].oid != 'data' && rec[i].oid != 'Caller' && rec[i].oid != 'recnum' && rec[i].oid != 'X' && rec[i].oid != 'Y')
			    event[rec[i].oid] = rec[i].value;
			}
		    }
		ly.table.dta=event.data;
		ly.table.last_clicked = orig_ly;
		cn_activate(ly.table,'RightClick', event);
		delete event;
		return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
		}
	    }
	}
    }

function tbld_mousedown(e)
    {
    var ly = e.layer;
    var toggle_row = false;
    var canceled = false;
    var moved = false;
    var selected = (ly.table?ly.table.selected:((ly.row && ly.row.table)?ly.row.table.selected:null));
    if(ly.kind && ly.kind=='tabledynamic')
        {
        if(ly.subkind=='cellborder')
            {
            if(ly.cell.row.rownum==0)
                { 
		// handle event on header
                tbldb_start=e.pageX;
                tbldb_current=ly;
		return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
                }
            else
                {
		// pass through event if not header
                ly=ly.cell.row;
                }
            }
	if (ly.subkind == 'box')
	    {
	    $(ly).stop(true, false);
	    tbldx_current = ly;
	    tbldx_start = e.pageY;
	    tbldx_tstart = getPosition(ly).top;
	    return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
	    }

        if(ly.subkind=='row' || ly.subkind=='cell')
            {
	    var orig_ly = ly;
            if(ly.row) ly=ly.row;

	    // Do not let user select a row if an animation is in progress.
	    if ($(ly.table.scrolldiv).queue().length)
		{
		return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
		}

	    if (ly.table.allowselect)
		{
		if(ly.table.osrc.CurrentRecord!=ly.rownum)
		    {
		    toggle_row = true;
		    //ly.table.initselect = 1;
		    if(ly.rownum && ly.disp_mode != 'newselect')
			{
			moved = true;
			ly.crname = null;
			ly.table.OsrcRequest('MoveToRecord', {rownum:ly.rownum});
			}
		    }
		else if (ly.table.initselect !== 1 || ly.table.initselect !== ly.table.initselect_orig)
		    {
		    toggle_row = true;
		    }
		}

	    // Check if click is on an itemlist item
	    if (orig_ly.subkind == 'cell')
		{
		var colinfo = ly.table.cols[orig_ly.colnum];
		if (colinfo && colinfo.type == 'itemlist')
		    {
		    // Find which item was clicked
		    var clicked_item = ly.table.FindClickedItem(orig_ly, e);
		    if (clicked_item !== null)
			{
			// Store drag info for potential drag operation
			ly.table.itemlist_drag_pending = {
			    cell: orig_ly,
			    item: clicked_item,
			    start_x: e.pageX,
			    start_y: e.pageY,
			    row: orig_ly.row.rownum,
			    column: orig_ly.colnum
			};

			// Set global reference to this table
			window.tbld_itemlist_drag_table = ly.table;

			return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
			}
		    }
		}

	    if(e.which == 1 && ly.table.ifcProbe(ifEvent).Exists("Click"))
		{
		var event = new Object();
		if (orig_ly.subkind == 'cell')
		    {
		    event.Column = ly.table.cols[orig_ly.colnum].fieldname;
		    event.ColumnType = ly.table.cols[orig_ly.colnum].type;
		    event.ColumnValue = orig_ly.data;
		    }
		event.Caller = ly.table;
		event.recnum = ly.rownum;
		event.selected = selected;
		event.data = new Object();
		event.checkbox = 0;
		var rec=ly.table.osrc.replica[ly.rownum];
		if(rec)
		    {
		    for(var i in rec)
			{
			event.data[rec[i].oid]=rec[i].value;
			if (rec[i].oid != 'data' && rec[i].oid != 'Caller' && rec[i].oid != 'recnum')
			    event[rec[i].oid] = rec[i].value;
			}
		    }
		ly.table.dta=event.data;
		ly.table.last_clicked = orig_ly;
		if (e.target && event.ColumnType == 'checkbox' && e.target.src && e.target.src.indexOf('/sys/images/checkbox_unchecked.png') >= 0)
		    {
		    event.checkbox = 1;
		    if (isCancel(ly.table.ifcProbe(ifEvent).Activate('Check', event)))
			canceled = true;
		    }
		if (!canceled && event.ColumnType == 'checkbox' && e.target && e.target.src && e.target.src.indexOf('/sys/images/checkbox_checked.png') >= 0)
		    {
		    event.checkbox = 2;
		    if (isCancel(ly.table.ifcProbe(ifEvent).Activate('Uncheck', event)))
			canceled = true;
		    }
		if (!canceled && isCancel(ly.table.ifcProbe(ifEvent).Activate('Click', event)))
		    canceled = true;
		if (canceled)
		    toggle_row = false;
		}
	    if(e.which == 1 && ly.table.ifcProbe(ifEvent).Exists("DblClick"))
		{
		if (!ly.table.clicked || !ly.table.clicked[ly.rownum])
		    {
		    if (!ly.table.clicked) ly.table.clicked = new Array();
		    if (!ly.table.tid) ly.table.tid = new Array();
		    ly.table.clicked[ly.rownum] = 1;
		    ly.table.tid[ly.rownum] = setTimeout(tbld_unsetclick, 500, ly.table, ly.rownum);
		    }
		else
		    {
		    ly.table.clicked[ly.rownum] = 0;
		    clearTimeout(ly.table.tid[ly.rownum]);
		    var event = new Object();
		    if (orig_ly.subkind == 'cell')
			{
			event.Column = ly.table.cols[orig_ly.colnum].fieldname;
			event.ColumnValue = orig_ly.data;
			}
		    event.Caller = ly.table;
		    event.recnum = ly.rownum;
		    event.selected = selected;
		    event.data = new Object();
		    var rec=ly.table.osrc.replica[ly.rownum];
		    if(rec)
			{
			for(var i in rec)
			    {
			    event.data[rec[i].oid]=rec[i].value;
			    if (rec[i].oid != 'data' && rec[i].oid != 'Caller' && rec[i].oid != 'recnum')
				event[rec[i].oid] = rec[i].value;
			    }
			}
		    ly.table.dta=event.data;
		    ly.table.last_clicked = orig_ly;
		    if (isCancel(ly.table.ifcProbe(ifEvent).Activate('DblClick', event)))
			toggle_row = false;
		    }
		}
	    if (toggle_row)
		{
		if (ly.table.initselect !== 1 || moved)
		    {
		    ly.table.initselect = 1;
		    ly.table.RedrawAll(null, true);
		    }
		else if (ly.table.initselect !== ly.table.initselect_orig)
		    {
		    if (ly.table.allowdeselect)
			ly.table.initselect = ly.table.initselect_orig;
		    ly.table.RedrawAll(null, true);
		    }
		}
	    }
        if(ly.subkind=='headercell' && ly.row.table.cols[ly.colnum].allow_sorting)
            {
            var neworder=new Array();
            for(var i in ly.row.table.osrc.orderobject)
                neworder[i]=ly.row.table.osrc.orderobject[i];
            
            var colname=ly.row.table.cols[ly.colnum].sort_fieldname;
	    if (!colname)
		colname=ly.row.table.cols[ly.colnum].fieldname;
	    /** check for the this field already in the sort criteria **/
            if(':"'+colname+'" asc'==neworder[0])
                neworder[0]=':"'+colname+'" desc';
            else if (':"'+colname+'" desc'==neworder[0])
                neworder[0]=':"'+colname+'" asc';
            else
                {
                for(var i in neworder)
                    if(neworder[i]==':"'+colname+'" asc' || neworder[i]==':"'+colname+'" desc')
                        neworder.splice(i,1);
                neworder.unshift(':"'+colname+'" asc');
                }
	    ly.row.table.osrc.ifcProbe(ifAction).Invoke("OrderObject", {orderobj:neworder});
            }
        if(ly.subkind=='up' || ly.subkind=='bar' || ly.subkind=='down' || ly.subkind=='box')
            {
	    ly.Click(e);
            }
        }
    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

function tbld_mousemove(e)
    {
    if (tbld_mcurrent)
	{
	var t_offs = getPageRect(tbld_mcurrent);
	if (e.pageX < t_offs.left || e.pageX > t_offs.left + tbld_mcurrent.param_width || e.pageY < t_offs.top || e.pageY > t_offs.top + tbld_mcurrent.param_height)
	    {
	    var t = tbld_mcurrent;
	    tbld_mcurrent = null;
	    t.has_mouse = false;
	    if (t.demand_scrollbar)
		{
		t.UpdateScrollbar();
		}
	    }
	}
    if (tbldb_current != null)
        {
        var l=tbldb_current.cell;
        var t=l.row.table;
        var move = e.pageX - tbldb_start;
        tbldb_start += move;
        var realmove = l.ChangeWidth(move, true);
	tbldb_start += (realmove-move);
	return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
        }
    if (tbldx_current)
	{
	var incr = e.pageY - tbldx_start;
	var t = tbldx_current.table;
	if (tbldx_tstart + incr < 18)
	    incr = 18 - tbldx_tstart;
	if (tbldx_tstart + incr + $(t.box).height() > $(t.scrollbar).height() - 18 - 3)
	    incr = $(t.scrollbar).height() - 18 - 3 - tbldx_tstart - $(t.box).height();
	setRelativeY(t.box, tbldx_tstart + incr);
	if (t.thumb_avail > t.thumb_height)
	    {
	    // Within a pixel of either end of its travel counts as that end.
	    var box_top = tbldx_tstart + incr;
	    var frac = (box_top - 18) / (t.thumb_avail - t.thumb_height);
	    if (box_top <= 18 + 1)
		frac = 0;
	    else if (box_top >= $(t.scrollbar).height() - 18 - 3 - $(t.box).height() - 1)
		frac = 1;
	    t.SchedThumbScroll(frac);
	    }
	}

    // Check for itemlist drag operation
    var t = window.tbld_itemlist_drag_table;
    if (t && t.itemlist_drag_pending)
	{
	var dx = e.pageX - t.itemlist_drag_pending.start_x;
	var dy = e.pageY - t.itemlist_drag_pending.start_y;

	// Drag threshold of 5 pixels
	if (Math.abs(dx) > 5 || Math.abs(dy) > 5)
	    {
	    // Create the drag outline
	    var outline = tbld_create_drag_outline(t.itemlist_drag_pending.item.element, t);

	    // Start the drag
	    t.ifcProbe(ifEvent).Activate("DragStartItem", {
		Item: t.itemlist_drag_pending.item.text,
		ItemKey: t.itemlist_drag_pending.item.key,
		ItemIndex: t.itemlist_drag_pending.item.index,
		Row: t.itemlist_drag_pending.row,
		Column: t.cols[t.itemlist_drag_pending.column].fieldname,
		ColumnName: t.cols[t.itemlist_drag_pending.column].name,
		OffsetX: dx,
		OffsetY: dy
	    });

	    // Track active drag
	    t.itemlist_drag_active = t.itemlist_drag_pending;
	    t.itemlist_drag_active.outline = outline;
	    t.itemlist_drag_active.offset_x = e.pageX - getPageRect(outline).left;
	    t.itemlist_drag_active.offset_y = e.pageY - getPageRect(outline).top;
	    t.itemlist_drag_pending = null;
	    }
	}

    // Update drag outline position
    if (t && t.itemlist_drag_active && t.itemlist_drag_active.outline)
	{
	t.UpdateDragOutline(
	    t.itemlist_drag_active.outline,
	    e.pageX - t.itemlist_drag_active.offset_x,
	    e.pageY - t.itemlist_drag_active.offset_y
	);
	return EVENT_HALT | EVENT_PREVENT_DEFAULT_ACTION;
	}

    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

function tbld_mouseup(e)
    {
    var ly = e.layer;
    if (tbldb_current != null)
        {
        tbldb_current=null;
        tbldb_start=null;
        }
    if (tbldx_current)
	{
	// End of a thumb drag: size and place the thumb for the current view.
	var t = tbldx_current.table;
	tbldx_current = null;
	t.UpdateThumb(false);
	}
    if(ly.kind && ly.kind=='tabledynamic')
        {
        if(ly.subkind=='cellborder')
            {
            if(tbldbdbl_current==ly)
                {
                clearTimeout(tbldbdbl_current.time);
                tbldbdbl_current=null;
                var l = ly.cell;
                var t = l.row.table;
                var maxw = 0;
                for(var i=0;i<=t.rows.lastvis;i++)
                    {
                    if((i==0 || i >= t.rows.firstvis) && t.rows[i])
			{
			var cell = t.rows[i].cols[l.colnum];
			if (cell.firstChild && cell.firstChild.firstChild && getdocWidth(cell.firstChild.firstChild) > maxw)
			    maxw=getdocWidth(cell.firstChild.firstChild);
			}
                    }
		maxw += t.innerpadding*2;
		if (t.colsep > 0 || t.dragcols)
		    maxw += (t.bdr_width*2 + t.colsep);
                l.ChangeWidth(maxw-t.cols[l.colnum].width, true);
		t.ReflowWidth();
                }
            else
                {
                if(tbldbdbl_current && tbldbdbl_current.time)
                    clearTimeout(tbldbdbl_current.time);
                tbldbdbl_current=ly;
                tbldbdbl_current.time=setTimeout('tbldbdbl_current=null;',1000);
                }
            }
        }

    // Check for itemlist drag drop
    var t = window.tbld_itemlist_drag_table;
    if (t)
	{
	if (t.itemlist_drag_active)
	    {
	    // Check if dropped on a valid cell
	    if (ly && ly.kind == 'tabledynamic' && ly.subkind == 'row' && ly.table)
		{
		for(var c in ly.cols)
		    {
		    if (e.pageX >= getPageX(ly.cols[c]) && e.pageX <= getPageX(ly.cols[c]) + $(ly.cols[c]).width())
			{
			ly = ly.cols[c];
			break;
			}
		    }
		}
	    if (ly && ly.kind == 'tabledynamic' && ly.subkind == 'cell' && ly.table)
		{
		var drop_colinfo = ly.table.cols[ly.colnum];
		if (drop_colinfo && drop_colinfo.type == 'itemlist')
		    {
		    // Find drop position within the itemlist
		    var drop_item = ly.table.FindClickedItem(ly, e);

		    t.ifcProbe(ifEvent).Activate("DragDropItem", {
			Item: t.itemlist_drag_active.item.text,
			ItemKey: t.itemlist_drag_active.item.key,
			ItemIndex: t.itemlist_drag_active.item.index,
			SourceRow: t.itemlist_drag_active.row,
			SourceColumn: t.cols[t.itemlist_drag_active.column].fieldname,
			SourceColumnName: t.cols[t.itemlist_drag_active.column].name,
			TargetRow: ly.row.rownum,
			TargetColumn: drop_colinfo.fieldname,
			TargetColumnName: drop_colinfo.name,
			BeforeItem: drop_item ? drop_item.text : null,
			AfterItem: null // Could be enhanced to determine before/after
		    });
		    }
		else
		    {
		    // Dropped on non-itemlist cell - cancel
		    t.ifcProbe(ifEvent).Activate("DragCancelItem", {
			Item: t.itemlist_drag_active.item.text,
			ItemKey: t.itemlist_drag_active.item.key,
			ItemIndex: t.itemlist_drag_active.item.index,
			Row: t.itemlist_drag_active.row,
			Column: t.cols[t.itemlist_drag_active.column].fieldname,
			ColumnName: t.cols[t.itemlist_drag_active.column].name
		    });
		    }
		}
	    else
		{
		// Dropped outside valid target - cancel
		t.ifcProbe(ifEvent).Activate("DragCancelItem", {
		    Item: t.itemlist_drag_active.item.text,
		    ItemKey: t.itemlist_drag_active.item.key,
		    ItemIndex: t.itemlist_drag_active.item.index,
		    Row: t.itemlist_drag_active.row,
		    Column: t.cols[t.itemlist_drag_active.column].fieldname,
		    ColumnName: t.cols[t.itemlist_drag_active.column].name
		});
		}

	    // Remove the drag outline
	    tbld_remove_drag_outline(t.itemlist_drag_active.outline);
	    t.itemlist_drag_active = null;
	    }
	else
	    {
	    ly.table.last_clicked = ly;
	    t.ifcProbe(ifEvent).Activate("ClickItem", {
		Item: t.itemlist_drag_pending.item.text,
		ItemKey: t.itemlist_drag_pending.item.key,
		ItemIndex: t.itemlist_drag_pending.item.index,
		Row: t.itemlist_drag_pending.row,
		Column: t.cols[t.itemlist_drag_pending.column].fieldname,
		ColumnName: t.cols[t.itemlist_drag_pending.column].name
	    });
	    }

	// Clear pending drag if click didn't turn into drag
	if (t.itemlist_drag_pending)
	    t.itemlist_drag_pending = null;

	// Clear the global reference
	window.tbld_itemlist_drag_table = null;
	}

    return EVENT_CONTINUE | EVENT_ALLOW_DEFAULT_ACTION;
    }

// Load indication
if (window.pg_scripts) pg_scripts['htdrv_table.js'] = true;
