# UI Test coverage
## Date
June 2025
## Author
David Hopkins, Minsik Lee
## Synopsis
This document outlines the current coverage of UI tests and test result format.
Each test includes:
- The properties being tested
- Test descriptions, including conditions for pass/fail results
## Test Result Format
### Format Structure

```text
START TEST [#]
  Test [specific check description] ... [PASS/FAIL]
  Test [specific check description] ... [PASS/FAIL]
TEST 1 = [Test Name / Description] ([number passed]/[total number of checks]) [PASS/FAIL]

[Component] Test [PASS/FAIL]
```

### Example
```text
START TEST 1
  Test current tabpage change ... PASS
TEST 1 = Tab page click behavior test (1/1) PASS

Tab Test PASS
```

----------

## Button Test
### Properties Tested
- `type`: text, image, topimage, rightimage, leftimage, bottomimage
- `enabled`: yes, no
- `tristate`: yes, no
- `clickimage`
- `disabledimage`
- `pointimage`

### 1. Hover Behavior Test
- Verifies that the `pointimage` changes on hover
- Verifies that the `tristate` option updates the border style appropriately
### 2. Click Behavior Test
- Verifies that clicking the button updates the connected label’s value
#### Note
- The `textoverImgButton` component appears to be non-functional; additionally, other buttons stop responding when it is added to the ge.
- Buttons with `text` type display only the `clickimage` when clicked. Other button types display both the default image and `clickimage` when clicked.

----------

## Checkbox Test
### Properties Tested
- `checked`: yes, no
- `readonly`: yes, no

### 1. Click Behavior Test
- Verifies that the img src changes to `checkbox_checked.gif` -> `checkbox_null.gif` -> `checkbox_unchecked.gif` in order.

#### Note
- Readonly checkbox is clickable and its img source gets updated,

----------

## ChildWindow Test
### Properties Tested

- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`, `.wntitlebar`
- **JavaScript Initialization:** `pg_isloaded`, `wn_topwin`
- **Mouse Interactivity:** Drag-and-drop, double-click, single-click
- **Component State:** Minimized, restored, closed, modal set to true, top level set to true, titlebar set to true 

### 1. Initialization Test

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript

### 2. Interaction and State Change Test

- Verifies that the window's title bar is present and interactive
- Confirms that the window can be repositioned by simulating a drag-and-drop action on the title bar
- Verifies that a double-click on the title bar correctly toggles the window's state between minimized and restored

### 3. Closing Behavior Test

- Verifies that the window is successfully removed from the view when its close button is clicked

#### Note

- All interaction and closing tests are dependent on the successful completion of the Initialization Test.

----------

## Clock Test
### Properties Tested
- `event`: MouseOver, MouseMove, MouseDown, MouseUp
### 1. Hover Behavior Test
- Verifies that the connected label text value changes on clock `MouseOver`
- Verifies that the connected label text value changes on clock `MouseMove`
### 2. Click Behavior Test
- Verifies that the connected label text value changes on clock `MouseDown`
- Verifies that the connected label text value changes on clock `MouseUp`
#### Note
- None.

----------

## CMPDECL (Component Declaration) Part 1 Test
### Properties Tested

- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`
- **JavaScript Initialization:** `pg_isloaded`
- **Mouse Interactivity:** Single-click, typing into textbox
- **Component State:** Inserting various types of random characters (letters, numbers, symbols, etc.) and button clicking. Furthermore, this is part of component declaration widget testing which includes parameter widget testing and component widget testing. This test is made of a .cmp and .app file. 

### 1. Initialization Test

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript

### 2. Text Area Interaction 

- Verifies that text area is found 
- Verifies that text area is clickable 
- Verifies that initial text (the one that is already written) can be sent 
- Verifies that a large random text can be sent 

### 3. Button Interaction

- Retrieve that the text is "Hello David" 
- Attempted 5 clicks on the button 

#### Note

- All interaction and closing tests are dependent on the successful completion of the Initialization Test.
- This is just part 1 of the CMPDECL (Component Declaration) Test.

----------

## CMPDECL Part 2 Test
### Properties Tested
- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`
- **JavaScript Initialization:** `pg_isloaded`
- **Component State:** Clicking buttons, focused cursor, pulling data from csv file, building a table 

### 1. Initialization Test 

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript

### 2. Iteration and Clicking (RadioButtons)
- Verifies of locating the buttons
- Verifies clicking the buttons and printing the choices out
- Verifies that 3 nested layers are working correctly.
  - Widgets tested: widget/cmp-decl, widget/component, widget/radiobuttonpanel
                    widget/connector, widget/parameter, widget/component-decl-event
  - Verifies that nested layer L1 works
  - Verifies that nested layer L2 works 
  - Verifies that the .app file works

### 2. Table Data Extraction and Formatting 
- Verifies that the .app file works, with a table and a CSV file as the object source
- Widgets tested: widget/osrc, widget/table, widget/repeat, widget/label, widget/table-column 
- Verifies that the headers and rows can be clearly read

#### Note
- All interaction and closing tests are dependent on the successful completion of the Initialization Test.
- This is part 2 of CMPDECL Test 

----------

## Connector Test
### Action/event Tested
- `window`: load event, close action, toggle visibility action
- `component`: instantiate action, loadcomplete event, destroy action
- `Datetime`: GetFocus event, DataChange event, LoseFocus event
- `Dropdown`: GetFocus event, DataChange event, LoseFocus event, SetItems action, SetGroup action
- `Editbox`:  GetFocus event, LoseFocus event, SetValue event, SetValueDescription event
- `HTML`: LoadPage action
- `Textarea`: GetFocus event, LoseFocus event
- `Textbutton`: Click event, SetText event

### 1. Window widget events and action test
- Test load event
- Test close action and close event
- Test toggle visibility action and open event

### 2. Component widget events and actions test
- Test instantiate action
- Test LoadComplete event
- Test Destroy action

### 3. Datetime widget events and actions test
- Test GetFocus event
- Test DataChange event
- Test LoseFocus event

### 4. Dropdown widget events and actions test
- Test GetFocus event
- Test DataChange event
- Test LoseFocus event
- Test SetItems action
- Test SetGroup action

### 5. Editbox widget events and actions test
- Test GetFocus event
- Test LoseFocus event
- Test SetValue event
- Test SetValueDescription event

### 6. Form Test
- Not implemented yet

### 7. HTML load action test
- Test LoadPage action

### 8. Textarea widget events and actions test
- Test GetFocus event
- Test LoseFocus event

### 9. Textbutton widget events and actions test
- Test Click event
- Test SetText action

### Note
- `Dropwindow` DataChange event is only triggered by keyboard input
- `Editbox` DataChange event is not triggered when typing into the editbox, but is triggered by SetValue action
- `Textarea` Datachange event is not triggered
- `Treeview` RightClickItem opens browser's default right click menu

----------

## DateTime Test
### Properties Tested

- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`
- **JavaScript Initialization:** `pg_isloaded`
- **Mouse Interactivity:** Single-click, typing into textbox
- **Component State:** Different year, month, and day, clear date, set date to today, enter date into EditBox 

### 1. Initialization Test

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript

### 2. Datetime Widget Features 

- Verifies that the widget can be located and opened
- Verifies that the No Date Button can be clicked AND presents no date
- Verifies that the Today Button can be clicked and accurately represents the current date

### 3. Edit Box Direct Input Test

- Verifies that typing directly into the edit box works 
- Verifies that clearing the edit box works 

### 4. Calendar Navigation and Selection
- Verifies that when a random day is selected, it navigates the year, month, and selects the right date 

#### Note

- All interaction and closing tests are dependent on the successful completion of the Initialization Test.
- Test MAY fail. It is not 100% done yet. One point of failure is when a random day could not be chosen thus failing the test. 

----------

## Dropdown Test
### Properties Tested
- `hilight`
- `bgcolor`
- `fieldname`
- `mode`: objectsource

### 1. Click Behavior Test
- Verifies that clicking the dropdown item updates the value
### 2. Keyboard Input Behavior Test
- Verifies that down arrow key and enter key correctly moves and select
- Verifies that up arrow key and enter key correctly moves and select
#### Note
- Property `hilight` is stated as `highlight` on the web document but only `hilight` works.

----------

## EditBox Test
### Properties Tested

- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`
- **JavaScript Initialization:** `pg_isloaded`
- **Mouse Interactivity:** Single-click, typing into textbox, focused keyboard 
- **Component State:** Inserting text into textbox

### 1. Initialization Test

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript

### 2. Text Area Interaction 

- Verifies that text area is found 
- Verifies that text area is clickable 
- Verifies that initial text (the one that is already written) can be sent 
- Verifies that a large random text can be sent 

### 3. Button Interaction

- Retrieve that the text is "Hello David" 
- Attempted 5 clicks on the button 

#### Note

- All interaction and closing tests are dependent on the successful completion of the Initialization Test.
- This is just part 1 of the CMPDECL (Component Declaration) Test.

----------

## Form + Table Test
### Properties Tested
- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`
- **JavaScript Initialization:** `pg_isloaded`
- **Component State:** Focused cursor, clicking, inputting text into text area, dragging (scrollbar), table, CRUD Design test (create, read, update, delete), keyboard focus, table resizing

### 1. Initialization Test 

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript

### 2. Test 2-7 (Test First Name, Last Name, and Email Box): Data Extraction
- Verifies search thru First Name for 'Frank' (whose data is already there)
- Verifies Frank's details and computers
- Verifies search thru Last Name for 'Allister'
- Verifies Allister's details and computers
- Verifies search thru Email for 'erin@nodomain.nowhere'
- Verifies erin@nodomain.nowhere details and computers 

### 3. Test 8-13 CRUD Design
- Verifies clicking the New button and handles alert well (known bug that when you first save a new data its fine/no alert. But after you delete a record, there will be an alert)
- Verifies that the person's data and computer details are accurate
- Verifies clicking the Edit button and handles alert well
- Verifies that data persists after edit is done (details and computers)
- Verifies clicking the Delete button and handles the alert well
- Verifies that the user's data is deleted completely

### 4. Test 14 : Advanced UI Interactions
- Verifies that table row and tabbing works well
- Verifies that scrollbars arrows works well
- Verifies that dragging scrollbar works well
- Verifies that column resizing in the table works well


#### Note
- All interaction and closing tests are dependent on the successful completion of the Initialization Test.
- This is a combination of a form and table test
- Files involved: The files are located under form folder (tests/ui/form/)
          There are .qyt files, .spec files, .csv files, as well as the .app file
- Widgets used: widget/osrc, widget/form, widget/pane, widget/table, widget/label,widget/textbutton, widget/table-column, widget/editbox, widget/connector, widget/rule, widget/page 

----------

## Formstatus Test
### Status Tested
- `No Data`, `New`, `View`, `Search`, `Searching`

### 1. Formstatus update test
- Verifies the status updates to No data
- Verifies the status updates to New
- Verifies the status updates to View
- Verifies the status updates to Search
- Verifies the status updates to Searching

### Note
- None.

----------

## HTML Test
### Properties Tested
- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`
- **JavaScript Initialization:** `pg_isloaded`
- **Mouse Interactivity:** Single-click, typing into textbox, focused keyboard 
- **Component State:** Inserting text into textbox, static HTML, source correctly loaded 

### 1. Initialization and Content Verification Test 

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript
- Verifies the HTML content length 
- Verifies that the page title and the first header

### 2. Interactive Element Test
- Verifies sending text into an input field 
- Verifies that the response message received is according
- Verifies clearing the text field using backspaces
- Verifies that the text field is empty after clearing

#### Note

- All interaction and closing tests are dependent on the successful completion of the Initialization Test.
- HTML is static, and the HTML could be found under the UI test file (index.html)


----------

## ImageButton Test
### Properties Tested
- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`
- **JavaScript Initialization:** `pg_isloaded`
- **Mouse Interactivity:** Single-click, double-click, focused keyboard 
- **Component State:** two-state button, tristate button, enabled/disabled button. Hovering over the imagebutton 

### 1. Initialization and Content Verification Test 

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript

### 2. Interactive Element Test
- Verifies TwoStateBtn can be clicked
- Verifies ThreeStatebtn can be clicked and hovered 
- Verifies EnableBtn click and verification
- Verifies clicking the now-enabled 'DisabledBtn'
- Verifies DisableBtn click can be disabled
- Verifies final check confirms button is disabled

#### Note

- All interaction and closing tests are dependent on the successful completion of the Initialization Test.

----------

## Menu Test
### Properties Tested
- **style**: `icon`, `label`, `row_height`, `bgcolor`, `highlight_bgcolor`, `active_bgcolor`, `direction`
- `popup`: yes, no

### 1. Mouse over Behavior Test
- Test if mouse over expands menu
- Verifies highlight value change
### 2. Click Behavior Test
- Verifies that click behavior opens up a child window, expands if it is a menu, and updates connected label value
### 3. Right Click Popup
- Verifies menu popup appears on right click
#### Note
- None.

----------

## Pane Test
### Properties Tested
- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`
- **JavaScript Initialization:** `pg_isloaded`
- **Component State:** Making sure 5 panes are there

### 1. Initialization and Pane Verification Test 

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript
- Verifies that 5 panes are there: lowered, raised, bordered, transparent, and flat

#### Note

- All interaction and closing tests are dependent on the successful completion of the Initialization Test.

----------

## RadioButton Test
### Properties Tested
- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`
- **JavaScript Initialization:** `pg_isloaded`
- **Component State:** 6 Radiobuttons

### 1. Initialization and Pane Verification Test 

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript

### 2. Clicking RadioButton Choices 
- Verifies that 6 radiobuttons are available
- Verifies that the 6 radiobuttons can be clicked 
- Return the value/choices of the radiobuttons

#### Note
- All interaction and closing tests are dependent on the successful completion of the Initialization Test.

----------

## Repeat Test
### Properties Tested
- `sql`
- widgets tested for repeating: `menu`, `label`, `component`, `button`, `checkbox`, `clock`, `dropdown`, `editbox`, `html`, `image`, `imagebutton`, `pane`, `radiobuttonpanel`, `scrollpane`, `textarea`, `textbutton`, `scrollpane` 

### 1. Component click action and event behavior test
- Test if component event behaves properly
- Test if component action behaves properly
#### Note
- None.

----------

## Rule Test
### Properties Tested
- `osrc_relationship`

### No selenium test
### Note
- Failed to implement rule with `osrc_key` ruletype, only end up with seg fault. 
- Program stops when data add is attempted.

----------

## Scrollbar Test
### Properties Tested
- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`
- **JavaScript Initialization:** `pg_isloaded`
- **Component State:** Clicking and dragging 

### 1. Initialization and Pane Verification Test 

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript

### 2. Scrollbar Interaction 
- Clicking the forward arrow button
- Clicking the backward arrow button 
- Dragging the scrollbar thumb 

#### Note
- All interaction and closing tests are dependent on the successful completion of the Initialization Test.

----------

## Scrollpane + Treeview Test
### Properties Tested
- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`
- **JavaScript Initialization:** `pg_isloaded`
- **Component State:** Clicking, dragging, expanding treeview 

### 1. Initialization Test 

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript

### 2. Treeview Expansion 
- Expanding various nodes in the treeview such as apps, kardia, sys, and tests

### 3. ScrollPane (or Scrollbar) Functionality
- Verifies that the down arrow scrolls pane down 
- Verifies that the up arrow scrolls pane up 
- Verifies that dragging the thumb scrolls the pane down 

#### Note
- All interaction and closing tests are dependent on the successful completion of the Initialization Test.

----------

## Tab Test
### Properties Tested
- **style**: `border_color`, `border_radius`, `border_style`, `shadow_angle`, `shadow_color`, `shadow_offset`, `shadow_radius`, `background`, `inactive_background`
- `tab_location`: top, bottom, left, right
- `selected_index`
- `selected`

### 1. Tab Click Behavior Test
- Test if current tab changes on tab click

#### Note
- `selected_index` displays both the first tab and indexth tab as selected
- could not find any example of dynamic tab and was not able to get it work
- tab page with `visible=0` property is still visible

----------

## Tab Test
### Properties Tested
- `widget_class`

### No selenium test
- Verified that template with button successfully appears on the app

#### Note
- Tried to create a hbox template containing buttons and the buttons were not clickable.

----------

## Table Test
### Properties Tested
- `mode`: static, dynamic
- style : `x`, `y`, `width`, `height`, `row1_bgcolor`, `row2_bgcolor`, `rowhighlight_bgcolor`, `hdr_bgcolor`, `textcolorhighlight`, `textcolor`, `colsep`, `cellvspacing`, `titlecolor`, `inner_padding`, `show_selection`, `rowheight`, `windowsize`

### 1. Table row click and click event behavior test
- Verifies that selected row property updates
- Verifies that click event is triggered properly
- Verifies that double click event is triggered properly

### 2. "Scroll behavior test"
- Test scroll up and down button behavior
- Test scroll bar behavior

### Note
- Tried adding `outer_border`, `dragcols`, `gridinemptyrows`, `inner_border` properties but had no effect.
- Table scrollbar often fails, hiding all the row items.

----------

## Table Large Result Set Test
### Properties Tested
- osrc `replicasize`, `readahead`, `scrollahead` with a 1000 row result set (replica of 50 rows)
- table `min_rowheight`, `max_rowheight`, `newrow_position`, column `wrap`, `widget/table-row-detail` (`show_on_new`)
- osrc/form actions: `First`, `Last`, `Prev`, `Next`, `Refresh`, `New`, `Save`, `Discard`, `Delete`

### Files
- `tests/ui/table_large/table_large_test.app`: fixed row height table, form, and action buttons.
- `tests/ui/table_large/table_large_detail_test.app`: same, with variable row height and a row detail.
- `tests/ui/table_large/table_large_empty_test.app`: the detail app with a query that returns no rows.
- `tests/ui/table_large/table_large_rowdetail_test.app`: the main app's fixed-height rows plus a 200px row detail.
- `tests/ui/table_large/gen_table_large_csv.py`: generates `table_large.csv`, where `Id` equals the row's position in the result set.
- `centrallix-ui-test/tests/table_large_test.py`: the tests. Optional `config.toml` keys are listed at the top of the file.
- Destructive tests (7, 12, 16, 28 to 33, and the `Save` parts of 18, 19 and 22) run only with `destructive = true`, and undo their changes through the UI. The data ends up the same, but the datafile driver pads deleted rows in place, so the CSV still shows as modified in git. Regenerate it before committing.
- The suite refuses to run if the data is not in its generated state. To reset it, stop the server, run the generator, and restart (the datafile driver caches the CSV, so rewriting it under a running server does not work).

### Invariants
After each step, once the table and osrc are idle, the tests check:
- I1: at least one row is drawn inside the visible area.
- I2: loaded rows are contiguous and do not overlap.
- I3: `firstvis`/`lastvis` and `scroll_y` match the DOM.
- I4: every drawn row shows its own replica record. Where requested, row N must show Id N.
- I5: the scrollbar thumb is shown when needed, and its position matches the visible records.
- I6: no scroll target or osrc request is left pending.

A failing check prints the table/osrc state and a trace of recent table and osrc calls.

### Tests
1. Baseline: wheel within the first replica window. Should pass.
2. Wheel to record ~400, then `First`.
3. `Last` from the top.
4. Wheel to ~400, `Last`, then wheel up a little.
5. Jump to record 500 with `MoveToRecord`, from the top and after `Last`.
6. Drag the thumb to 80% once the result set size is known.
7. Delete the current record while it is out of the DOM. Table must not go blank and must still scroll.
8. Wheel up into the replica hole left by `Last`'s tail fetch, then `First`; `MoveToRecord` into the hole.
9. Wheel during a slow (800ms latency) `Refresh`.
10. Recover from blocked fetch requests.
11. Click a row after a `Refresh` deep in the results.
12. Save the current record from the form while the table is scrolled away from it. The view must not move.
13. Detail app: select a row while the previously selected row (with its detail open) is above the view.
14. Detail app: change the height of the first loaded row while it is above the view.
15. `New` with `newrow_position` `end` (default): the placeholder goes after the last loaded record and is in view. It takes no real record's slot, and `Discard` does not scroll.
16. `New` + `Save` mid-list: the record stays where the placeholder was, with no scroll. Then a mid-list `Delete`. After each, walking to the end shows no skipped or duplicated records.
17. Seeded random stress of wheel, thumb drag, clicks, navigation, `Refresh`, and `New`/`Discard`.
18. Detail app, `newrow_position` `auto`: the placeholder goes after the selected row without scrolling, and shows its `show_on_new` row detail. `Save` keeps the record in place.
19. `newrow_position` `start`: the placeholder goes before the first loaded record and is brought into view. The destructive part saves a record at the current record's slot, and checks that the osrc's value-change notifications report the previous record's values as the old values.
20. `MoveToRecord` and `ScrollTo` past the end of the results: the osrc finds the real last page (record 1000), and the records before it stay reachable.
21. The create/delete reconciliation keeps records named like `Object.prototype` members (`constructor`, `__proto__`, ...), and still skips loaded and deleted ones.
22. Empty result set (`table_large_empty_test.app`): `New` shows the placeholder with its `show_on_new` row detail and hides the "no data" message, and `Discard` brings the message back. The destructive part saves the first record as row 1 and deletes it again.
23. After `Last` (which leaves most records unloaded), drag the thumb to the middle with many small mouse moves, and separately make two thumb jumps in a row. The table must not go blank, must show records near the thumb's position, and must not jump again after a later wheel scroll.
24. After `Last` then `First`, drag the thumb while its position is sampled every 15ms: once with 500ms network latency, and once while a thumb animation is still running. The thumb must stay between its start and drop positions, must not snap back once it reaches the drop position, and must end there.
25. Fixed-height rows with a 200px row detail (`table_large_rowdetail_test.app`): after `Last`, and again with the detail expanded on a row above the view, scrolling to the end puts the thumb exactly at the bottom of its track with the last row fully shown. `First` puts it exactly at the top.
26. Dragging the thumb to the bottom of its track shows the last record, both before the end of the results is known and after it is. Dragging it to the top shows record 1.
27. Loading a different data set (`QueryParam` for one group) starts at its first record with the thumb at the top: after scrolling down, after a `RefreshObject` (with a query made by `Query`), during a wheel scroll's animation, with a `Refresh` queued right behind the new query, and after `ChangeSource` (which loads the new source as a new query, current record 1).
28. After saving a record at slot 1 with `newrow_position` `start` (it sorts last on the server), a jump re-runs the query so local rows match the server's again: `MoveToRecord(500)`, a thumb jump to the middle, and `Last` each show record 500, the middle or the end, and a walk from the top then shows every record, the new one included, exactly once.
29. When the first `Save` of a new row fails (the server returns an error), the placeholder stays where it was, and the retried `Save` puts the record in that slot instead of appending it.
30. After a local insert, a thumb jump that needs the query re-run first asks the form about its unsaved edit. With no 3-button window, the form cancels: the edit, the rows and the current record stay as they were. With `allow_merge`, the jump goes ahead without asking, keeps the edit, and a `Save` then writes it to the same record. With neither (and `confirm_discard` off), the edit is discarded and the jump completes.
31. While that re-run reads forward to find the current record (one that sorts last), the osrc keeps no more than `replicasize + readahead` rows loaded, and the jump still shows the middle rows with the same current record.
32. A record saved at slot 1 (it sorts last on the server) is shown once in a walk to the end after another row is selected, even though it is pruned from the replica on the way, and the record count includes it once.
33. With `allow_merge`, when a jump re-runs the query and the record being edited is no longer in the results, the form keeps its edit on the original object (shown after the last record), and `Save` writes that record, not record 1.

### Note
- The osrc "You have already retrieved N records" `confirm()` is auto-accepted and reported. A `Refresh` while the current record is past record 500 still shows it once, because the refresh re-reads the result set up to the current record.

----------

## Textarea Test
### Properties Tested
- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`
- **JavaScript Initialization:** `pg_isloaded`
- **Component State:** Clicking, inputting text into textarea, read only set to yes and no 

### 1. Initialization Test 

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript

### 2. Textarea Interaction
- Verifies of locating the primary text area 
- Verifies of clicking the primary text area 
- Verifies sending a long text string
- Verifies that the textarea can be cleared 
- Verifies that clicking the second text area does nothing

#### Note
- All interaction and closing tests are dependent on the successful completion of the Initialization Test.

----------


## Textbutton Test
### Properties Tested
- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`
- **JavaScript Initialization:** `pg_isloaded`
- **Component State:** Clicking buttons, focused cursor 

### 1. Initialization Test 

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript

### 2. Button 1 Functionality 
- Verifies of locating the first button 
- Verifies of highlighting the first button 
- Verifies that the button is clicked
- Verifies that the alert handling is done well 

### 2. Button 2 Functionality 
- Verifies of locating the second button 
- Verifies of highlighting the second button 
- Verifies that the button is clicked
- Verifies that the alert handling is done well 

#### Note
- All interaction and closing tests are dependent on the successful completion of the Initialization Test.

----------

## Timer + Button Test
### Properties Tested
- **Page readiness:** `document.readyState`
- **Element Presence:** `<body>`
- **JavaScript Initialization:** `pg_isloaded`
- **Component State:** Focused cursor, clicking, inputting text into text area, retrieving HTML components, `auto_start`, `auto_reset`

### 1. Initialization Test 

- Verifies that the browser has fully loaded the page's Document Object Model (DOM)
- Confirms that the application's core framework and the specific ChildWindow widget have initialized successfully in JavaScript

### 2. Coordinated Timer, Type and Clear Action 
- Verifies that auto_start and auto_reset properties works
- Verifies that timer is clicked to start a 5s countdown
- Verifies that text area is found post click
- Verifies that text area is able to receive random text for 4 seconds
- Verifies that text area can be cleared
- Verifies that, after 5 seconds, the button is ready to be clicked again (Click Me Again)

### 3. Redo Sequence After Button Reset (Click Me Again)
- Verifies that timer is clicked to start a 5s countdown (now is Click Me Again)
- Verifies that text area is found post click
- Verifies that text area is able to receive random text for 4 seconds
- Verifies that text area can be cleared
- Verifies that, after 5 seconds, the button is ready to be clicked again (Click Me Again)

### 4. Check HTML Elements After Button Reset 
- Verifies that HTML is present 
- Verifies that content length (characters) can be retrieved 
- Verifies that the page title and message is displayed correctly 

#### Note
- All interaction and closing tests are dependent on the successful completion of the Initialization Test.
- This is a combination of a button, timer, and HTML widget test 

----------