script "revToolKit" with behavior "revLearnKit"
-- OXT-Beyond: the controls of the IDE's tool windows, in the look of Home
-- and Learn.
--
-- Home, Learn and About are pages to read, and revLearnKit draws them. A
-- window one works with (the Message Watcher is the first of them) needs
-- what a page does not: a narrow header, entry fields, check boxes, menus,
-- lists with columns, and all of it laid out again when the window is made
-- larger. This kit has those. revLearnKit is its behavior, so a window
-- that uses this kit has every lk... handler as well, and takes its
-- colours from the same place (lkColor).
--
-- A window uses it as its behavior:
--
--    set the behavior of me to the long id of stack "revToolKit"
--
-- and then
--  - opens with tkOpen in preOpenStack and tkOpened in openStack, and
--    closes with tkClosed in closeStack;
--  - makes its controls in a handler "tkBuild", with tkButton, tkCheck,
--    tkMenu, tkInput, tkList and so on. None of these takes a rectangle:
--  - puts them in their places in a handler "tkLayout", with tkPlace. It
--    is called after tkBuild and whenever the window's size changes;
--  - hears of a click, a choice or a change in a handler "tkAction", with
--    the control's name and its value; and, if it has to know, which list
--    the keyboard is in now in a handler "tkFocused", and of the Escape key
--    in a handler "tkEscape" (not in "escapeKey": an open menu needs that).
--
-- The controls are real ones. A button is a button, a check box is a
-- button of the style "checkbox" with its hilite, a menu is a menu button:
-- they take the keyboard's focus, a script can send them mouseUp, and a
-- screen reader finds them. Only their drawing is the kit's.
--
-- When the desktop changes between light and dark, or the IDE's colour is
-- changed, the kit builds the window again and puts back what was typed,
-- ticked, chosen and scrolled (tkRebuild). A window with something of its
-- own to put back, such as colours in a list's text, does it in a handler
-- "tkRebuilt".
--
-- Nothing runs while nothing moves. revLearnKit draws sixty frames a
-- second while its window is in front; a tool stays open for hours beside
-- the user's own work, so here the frames come only while the pointer is
-- moving over the window or a list is scrolling (tkMove).

-- The height of the header
constant kHeadHeight = 50
-- How long the frames go on after the last thing that moved
constant kMoveFor = 700
-- The size of the pictures of a check box and a switch, and how far into
-- its picture the box begins (the ring of the focus is round it)
constant kCheckSize = 22
constant kSwitchWidth = 38
-- The text sizes of controls and of lists
constant kTextSize = 13
constant kListSize = 12
-- The height of a line of a list, and of the heads of its columns
constant kLineHeight = 22
constant kColumnHeight = 22

-- The window's controls by name: their kind and what each kind needs
local sTk
-- Their names in the order they were made, one a line
local sTkNames
-- The pictures drawn so far, by what they show (tkPicture)
local sTkPictures
-- True while frames come, the time until which they do, and the pending
-- look whether they can end
local sTkMoving, sTkMoveUntil, sTkRest
-- The look the window was built in: light or dark, and the accent
local sTkLook
-- The control with the keyboard's focus ring, if any, and when the Tab key
-- was last pressed
local sTkRinged, sTkTabbed
-- The divider that the pointer is over, if any, and the one that is being
-- dragged: its "name", and how far from its middle it was taken hold of
-- ("off")
local sTkOver, sTkHeld

################################################################################
#
# Opening and closing
#

-- Opens the window: built if it is not, or if the desktop's appearance or
-- the IDE's colour is another than when it was built, and as large and
-- where pRect says. A rectangle that is empty, or is pOldRect (what the
-- preference held before the window was drawn by this kit), is the middle
-- of the screen at the default size.
command tkOpen pRect, pWidth, pHeight, pMinWidth, pMinHeight, pOldRect
   local tSaved, tError, tLocked
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   lock screen
   put the lockMessages into tLocked
   lock messages
   get lkReadAppearance()
   if sTkLook is not tkLookNow() or the number of controls of this card of me is 0 then
      tkRebuild true
   end if
   set the resizable of me to true
   set the minWidth of me to pMinWidth
   set the minHeight of me to pMinHeight
   if pRect is pOldRect or the number of items of pRect is not 4 or item 1 of pRect is not a number then
      put the screenRect into tError
      set the rect of me to 0, 0, pWidth, pHeight
      set the topLeft of me to (item 1 of tError + item 3 of tError - pWidth) div 2, lkMiddleTop(pHeight, 20)
   else
      set the rect of me to item 1 of pRect, item 2 of pRect, \
            max(item 3 of pRect, item 1 of pRect + pMinWidth), max(item 4 of pRect, item 2 of pRect + pMinHeight)
   end if
   put empty into tError
   try
      oxtInternal__ConstrainStack the short name of me
   catch tError
      -- (without the IDE the window opens where it was)
   end try
   if there is a stack "revWebIDELibrary" then
      try
         oxtWebIDEKeepOnPage the long id of me, empty, true
      catch tError
      end try
   end if
   set the lockMessages to tLocked
   dispatch "tkLayout" to me
   -- (a script-only stack is made invisible when it is loaded)
   show me
   unlock screen
   if tSaved is not empty and there is a stack tSaved then
      set the defaultStack to tSaved
   end if
end tkOpen

command tkOpened
   lkFollowAppearance
   tkScrollSync
end tkOpened

command tkClosed
   tkStop
end tkClosed

-- The look now, as tkOpen compares it
private function tkLookNow
   return lkDark() & comma & tkAccent()
end tkLookNow

-- Deletes the window's controls and has the window make them again. With
-- pFresh they begin as tkBuild makes them; without, as they were, and the
-- keyboard stays where it was.
command tkRebuild pFresh
   local tSaved, tState, tName, tSaid, tLocked, tFocus
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   lock screen
   if pFresh is not true then
      put tkFocusNow() into tFocus
      put tkState() into tState
      if there is a field "tk_line" then
         put the text of field "tk_line" into tSaid
      end if
   end if
   lkClear
   put empty into sTk
   put empty into sTkNames
   put empty into sTkPictures
   put empty into sTkRinged
   put empty into sTkHeld
   tkPointAt empty
   put tkLookNow() into sTkLook
   put the lockMessages into tLocked
   lock messages
   set the backgroundColor of me to lkColor("bg")
   set the foregroundColor of me to lkColor("text")
   -- (the hidden pictures that the check boxes show)
   get lkGroup("tk_pictures", lkR(0, 0, 10, 10), empty)
   hide group "tk_pictures"
   -- (a call, as dispatch would let messages through again)
   tkBuild
   set the lockMessages to tLocked
   if pFresh is not true then
      put the lockMessages into tLocked
      lock messages
      repeat for each key tName in tState
         if sTk[tName]["kind"] is tState[tName]["kind"] and sTk[tName]["kind"] is not empty then
            tkRestore tName, tState[tName]
         end if
      end repeat
      tkSay tSaid
      set the lockMessages to tLocked
      dispatch "tkLayout" to me
      -- (a page can scroll when what is on it is in its place)
      repeat for each key tName in tState
         if tState[tName]["kind"] is "page" and sTk[tName]["kind"] is "page" then
            set the vScroll of group tName to tState[tName]["scroll"]
            lkScrollSync tName & "_thumb"
         end if
      end repeat
      dispatch "tkRebuilt" to me
      tkFocusAgain tFocus
   end if
   unlock screen
   if tSaved is not empty and there is a stack tSaved then
      set the defaultStack to tSaved
   end if
end tkRebuild

-- The control of this window (the defaultStack) that has the keyboard's
-- focus: its ["name"], whether it shows the Tab key's ring (["ring"]), and
-- for a field the selected characters (["from"] and ["to"]). None while
-- another window has the keyboard: it would be taken from there.
private function tkFocusNow
   local tObj, tName, tFocus, tChunk
   put the focusedObject into tObj
   if tObj is not empty and not (tObj ends with the long id of me) then
      return empty
   end if
   put the short name of the focusedObject into tName
   if sTk[tName]["kind"] is empty then
      -- (one that is not the kit's, such as a swatch of the IDE's colors)
      if tName is not empty and there is a button tName of me then
         put tName into tFocus["other"]
      end if
      return tFocus
   end if
   put tName into tFocus["name"]
   put tName is sTkRinged into tFocus["ring"]
   if sTk[tName]["kind"] is "input" then
      put the selectedChunk into tChunk
      if word 1 of tChunk is "char" then
         put word 2 of tChunk into tFocus["from"]
         put word 4 of tChunk into tFocus["to"]
      end if
   end if
   return tFocus
end tkFocusNow

private command tkFocusAgain pFocus
   local tName
   put pFocus["other"] into tName
   if tName is not empty then
      if there is a button tName of me and the visible of button tName of me and the traversalOn of button tName of me then
         focus on button tName of me
      end if
      exit tkFocusAgain
   end if
   put pFocus["name"] into tName
   if tName is empty or not tkCanFocus(tName) then
      exit tkFocusAgain
   end if
   if sTk[tName]["kind"] is not among the items of "input,list" and pFocus["ring"] then
      tkFocus tName
      exit tkFocusAgain
   end if
   -- (not as by the Tab key, which would select all that is typed)
   put 0 into sTkTabbed
   if sTk[tName]["kind"] is "input" or sTk[tName]["kind"] is "list" then
      focus on field tName of me
      if pFocus["from"] is a number and pFocus["to"] is a number then
         select char pFocus["from"] to pFocus["to"] of field tName of me
      end if
   else
      focus on button tName of me
   end if
end tkFocusAgain

-- What the user has typed, ticked, chosen and scrolled, by control
private function tkState
   local tState, tName
   repeat for each line tName in sTkNames
      put sTk[tName]["kind"] into tState[tName]["kind"]
      put tkVisible(tName) into tState[tName]["visible"]
      switch sTk[tName]["kind"]
         case "check"
            put the hilite of button tName into tState[tName]["value"]
            put the enabled of button tName into tState[tName]["enabled"]
            break
         case "button"
            put the label of button tName into tState[tName]["label"]
            put sTk[tName]["icon"] into tState[tName]["icon"]
            put the enabled of button tName into tState[tName]["enabled"]
            break
         case "menu"
            put sTk[tName]["items"] into tState[tName]["items"]
            put sTk[tName]["chosen"] into tState[tName]["value"]
            put the enabled of button tName into tState[tName]["enabled"]
            break
         case "input"
            put the text of field tName into tState[tName]["value"]
            put sTk[tName]["off"] is not true into tState[tName]["enabled"]
            break
         case "list"
            put the text of field tName into tState[tName]["value"]
            put the vScroll of field tName into tState[tName]["scroll"]
            put sTk[tName]["front"] into tState[tName]["front"]
            put sTk[tName]["lines"] into tState[tName]["lines"]
            put sTk[tName]["off"] is not true into tState[tName]["enabled"]
            break
         case "label"
            put the text of field tName into tState[tName]["value"]
            break
         case "notice"
            put sTk[tName]["text"] into tState[tName]["value"]
            break
         case "page"
            put the vScroll of group tName into tState[tName]["scroll"]
            break
      end switch
   end repeat
   return tState
end tkState

private command tkRestore pName, pState
   switch sTk[pName]["kind"]
      case "check"
         set the hilite of button pName to pState["value"]
         tkEnable pName, pState["enabled"]
         break
      case "button"
         if sTk[pName]["icon"] is not empty then
            -- (one that was made without an icon now has no place for one)
            tkSetIcon pName, pState["icon"]
         end if
         tkSetLabel pName, pState["label"]
         tkEnable pName, pState["enabled"]
         break
      case "menu"
         tkSetItems pName, pState["items"], pState["value"]
         tkEnable pName, pState["enabled"]
         break
      case "input"
         tkSetText pName, pState["value"]
         tkEnable pName, pState["enabled"]
         break
      case "notice"
         tkSetText pName, pState["value"]
         break
      case "list"
         tkSetText pName, pState["value"]
         tkChoose pName, pState["lines"]
         set the vScroll of field pName to pState["scroll"]
         tkInFront pName, pState["front"]
         tkEnable pName, pState["enabled"]
         break
      case "label"
         set the text of field pName to pState["value"]
         break
   end switch
   tkShow pName, pState["visible"]
end tkRestore

on lkAppearanceChanged
   tkRebuild
   lkEnter "side"
end lkAppearanceChanged

on resizeStack
   if sTkNames is not empty then
      lock screen
      dispatch "tkLayout" to me
      tkScrollSync
      unlock screen
   end if
   pass resizeStack
end resizeStack

################################################################################
#
# Colours and icons
#

-- The IDE's colour: lkColor's "accent", or its "indigo" in a kit that has
-- no colour of that name (which answers with the ink)
function tkAccent
   local tColour
   put lkColor("accent") into tColour
   if tColour is lkColor("ink") then
      put lkColor("indigo") into tColour
   end if
   return tColour
end tkAccent

-- The colour behind words that are marked, as with a marker: what was
-- found, for one. The words on it are as readable as beside it.
function tkMarker
   if lkDark() then
      return lkMix(lkColor("panel"), "250,204,21", 0.3)
   end if
   return lkMix("255,255,255", "250,204,21", 0.55)
end tkMarker

-- The edge of an entry field, a menu or a check box: seen on white and on
-- the page, which the line round a panel need not be
private function tkEdge
   if lkDark() then
      return lkMix(lkColor("line"), "255,255,255", 0.22)
   end if
   return lkMix(lkColor("line"), lkColor("ink"), 0.16)
end tkEdge

-- Lucide's icons (ISC licence, see THIRD-PARTY-NOTICES.md) that
-- revLearnKit does not have, and those it has
function tkIconPaths pName
   switch pName
      case "activity"
         return "<path d='M22 12h-2.48a2 2 0 0 0-1.93 1.46l-2.35 8.36a.25.25 0 0 1-.48 0L9.24 2.18a.25.25 0 0 0-.48 0l-2.35 8.36A2 2 0 0 1 4.49 12H2'/>"
      case "app-window"
         return "<rect x='2' y='4' width='20' height='16' rx='2'/><path d='M10 4v4'/><path d='M2 8h20'/><path d='M6 4v4'/>"
      case "arrow-down"
         return "<path d='M12 5v14'/><path d='m19 12-7 7-7-7'/>"
      case "bug"
         return "<path d='m8 2 1.88 1.88'/><path d='M14.12 3.88 16 2'/><path d='M9 7.13v-1a3.003 3.003 0 1 1 6 0v1'/><path d='M12 20c-3.3 0-6-2.7-6-6v-3a4 4 0 0 1 4-4h4a4 4 0 0 1 4 4v3c0 3.3-2.7 6-6 6'/><path d='M12 20v-9'/><path d='M6.53 9C4.6 8.8 3 7.1 3 5'/><path d='M6 13H2'/><path d='M3 21c0-2.1 1.7-3.9 3.8-4'/><path d='M20.97 5c0 2.1-1.6 3.8-3.5 4'/><path d='M22 13h-4'/><path d='M17.2 17c2.1.1 3.8 1.9 3.8 4'/>"
      case "chevron-down"
         return "<path d='m6 9 6 6 6-6'/>"
      case "eraser"
         return "<path d='m7 21-4.3-4.3c-1-1-1-2.5 0-3.4l9.6-9.6c1-1 2.5-1 3.4 0l5.6 5.6c1 1 1 2.5 0 3.4L13 21'/><path d='M22 21H7'/><path d='m5 11 9 9'/>"
      case "file-plus"
         return "<path d='M15 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V7Z'/><path d='M14 2v4a2 2 0 0 0 2 2h4'/><path d='M9 15h6'/><path d='M12 18v-6'/>"
      case "filter"
         return "<polygon points='22 3 2 3 10 12.46 10 19 14 21 14 12.46 22 3'/>"
      case "folder"
         return "<path d='M20 20a2 2 0 0 0 2-2V8a2 2 0 0 0-2-2h-7.9a2 2 0 0 1-1.69-.9L9.6 3.9A2 2 0 0 0 7.93 3H4a2 2 0 0 0-2 2v13a2 2 0 0 0 2 2Z'/>"
      case "folder-open"
         return "<path d='m6 14 1.5-2.9A2 2 0 0 1 9.24 10H20a2 2 0 0 1 1.94 2.5l-1.54 6a2 2 0 0 1-1.95 1.5H4a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h3.9a2 2 0 0 1 1.69.9l.81 1.2a2 2 0 0 0 1.67.9H18a2 2 0 0 1 2 2v2'/>"
      case "folder-plus"
         return "<path d='M12 10v6'/><path d='M9 13h6'/><path d='M20 20a2 2 0 0 0 2-2V8a2 2 0 0 0-2-2h-7.9a2 2 0 0 1-1.69-.9L9.6 3.9A2 2 0 0 0 7.93 3H4a2 2 0 0 0-2 2v13a2 2 0 0 0 2 2Z'/>"
      case "hammer"
         return "<path d='m15 12-8.373 8.373a1 1 0 1 1-3-3L12 9'/><path d='m18 15 4-4'/><path d='m21.5 11.5-1.914-1.914A2 2 0 0 1 19 8.172V7l-2.26-2.26a6 6 0 0 0-4.202-1.756L9 2.96l.92.82A6.18 6.18 0 0 1 12 8.4V10l2 2h1.172a2 2 0 0 1 1.414.586L18.5 14.5'/>"
      case "history"
         return "<path d='M3 12a9 9 0 1 0 9-9 9.75 9.75 0 0 0-6.74 2.74L3 8'/><path d='M3 3v5h5'/><path d='M12 7v5l4 2'/>"
      case "laptop"
         return "<path d='M20 16V7a2 2 0 0 0-2-2H6a2 2 0 0 0-2 2v9m16 0H4m16 0 1.28 2.55a1 1 0 0 1-.9 1.45H3.62a1 1 0 0 1-.9-1.45L4 16'/>"
      case "list-x"
         return "<path d='M11 12H3'/><path d='M16 6H3'/><path d='M16 18H3'/><path d='m19 10-4 4'/><path d='m15 10 4 4'/>"
      case "minus"
         return "<path d='M5 12h14'/>"
      case "monitor"
         return "<rect width='20' height='14' x='2' y='3' rx='2'/><line x1='8' x2='16' y1='21' y2='21'/><line x1='12' x2='12' y1='17' y2='21'/>"
      case "plus"
         return "<path d='M5 12h14'/><path d='M12 5v14'/>"
      case "replace"
         return "<path d='M14 4a2 2 0 0 1 2-2'/><path d='M16 10a2 2 0 0 1-2-2'/><path d='M20 2a2 2 0 0 1 2 2'/><path d='M22 8a2 2 0 0 1-2 2'/><path d='m3 7 3 3 3-3'/><path d='M6 10V5a3 3 0 0 1 3-3h1'/><rect x='2' y='14' width='8' height='8' rx='2'/>"
      case "rotate-ccw"
         return "<path d='M3 12a9 9 0 1 0 9-9 9.75 9.75 0 0 0-6.74 2.74L3 8'/><path d='M3 3v5h5'/>"
      case "scaling"
         return "<path d='M12 3H5a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h14a2 2 0 0 0 2-2v-7'/><path d='M14 15H9v-5'/><path d='M16 3h5v5'/><path d='M21 3 9 15'/>"
      case "shield-check"
         return "<path d='M20 13c0 5-3.5 7.5-7.66 8.95a1 1 0 0 1-.67-.01C7.5 20.5 4 18 4 13V6a1 1 0 0 1 1-1c2 0 4.5-1.2 6.24-2.72a1.17 1.17 0 0 1 1.52 0C14.51 3.81 17 5 19 5a1 1 0 0 1 1 1z'/><path d='m9 12 2 2 4-4'/>"
      case "sliders-horizontal"
         return "<line x1='21' x2='14' y1='4' y2='4'/><line x1='10' x2='3' y1='4' y2='4'/><line x1='21' x2='12' y1='12' y2='12'/><line x1='8' x2='3' y1='12' y2='12'/><line x1='21' x2='16' y1='20' y2='20'/><line x1='12' x2='3' y1='20' y2='20'/><line x1='14' x2='14' y1='2' y2='6'/><line x1='8' x2='8' y1='10' y2='14'/><line x1='16' x2='16' y1='18' y2='22'/>"
      case "smartphone"
         return "<rect width='14' height='20' x='5' y='2' rx='2' ry='2'/><path d='M12 18h.01'/>"
      case "square-arrow-out-up-right"
         return "<path d='M21 13v6a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h6'/><path d='m21 3-9 9'/><path d='M15 3h6v6'/>"
      case "trash-2"
         return "<path d='M3 6h18'/><path d='M19 6v14c0 1-1 2-2 2H7c-1 0-2-1-2-2V6'/><path d='M8 6V4c0-1 1-2 2-2h4c1 0 2 1 2 2v2'/><line x1='10' x2='10' y1='11' y2='17'/><line x1='14' x2='14' y1='11' y2='17'/>"
      case "undo-2"
         return "<path d='M9 14 4 9l5-5'/><path d='M4 9h10.5a5.5 5.5 0 0 1 5.5 5.5a5.5 5.5 0 0 1-5.5 5.5H11'/>"
      case "wrench"
         return "<path d='M14.7 6.3a1 1 0 0 0 0 1.4l1.6 1.6a1 1 0 0 0 1.4 0l3.77-3.77a6 6 0 0 1-7.94 7.94l-6.91 6.91a2.12 2.12 0 0 1-3-3l6.91-6.91a6 6 0 0 1 7.94-7.94l-3.76 3.76z'/>"
   end switch
   return lkIconPaths(pName)
end tkIconPaths

-- The same for a window that draws one itself (tkDrawing)
function tkIcon pIcon, pColor
   return tkIconSvg(pIcon, pColor)
end tkIcon

-- An image of a drawing, as lkDrawing makes one. The IDE keeps what it
-- compiled, for the next window that has the same one (oxtIDEDrawing).
function tkDrawing pName, pSvg, pRect, pGroup
   local tObj
   if pGroup is empty then
      create image pName
   else
      create image pName in group pGroup
   end if
   put it into tObj
   set the text of tObj to oxtIDEDrawing(pSvg)
   set the lockLoc of tObj to true
   set the rect of tObj to pRect
   return tObj
end tkDrawing

-- An icon's drawing in the colour pColor
private function tkIconSvg pIcon, pColor
   local tHex, tSvg
   put lkHex(pColor) into tHex
   put "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='" & tHex & \
         "' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>" & tkIconPaths(pIcon) & "</svg>" into tSvg
   replace "currentColor" with tHex in tSvg
   return tSvg
end tkIconSvg

-- The id of the hidden picture of a check box ("check"), a radio button
-- ("radio") or a switch ("switch"), ticked or not, with or without the
-- ring of the keyboard's focus, on the page or on the header's dark
-- colour. Each is drawn the first time it is asked for.
private function tkPicture pStyle, pOn, pRinged, pOnDark
   local tKey, tSvg, tFill, tLine, tRing, tMark, tWidth, tId
   put pStyle & comma & pOn & comma & pRinged & comma & pOnDark into tKey
   if sTkPictures[tKey] is not empty then
      return sTkPictures[tKey]
   end if
   put kCheckSize into tWidth
   if pOnDark is true then
      put lkHex(lkMix(lkColor("side2"), "255,255,255", 0.06)) into tFill
      put lkHex(lkMix(lkColor("sideLine"), "255,255,255", 0.35)) into tLine
      put lkHex(lkMix(tkAccent(), "255,255,255", 0.55)) into tRing
   else
      put lkHex(lkColor("panel")) into tFill
      put lkHex(lkMix(tkEdge(), lkColor("ink"), 0.25)) into tLine
      put lkHex(lkMix(lkColor("bg"), tkAccent(), 0.55)) into tRing
   end if
   put "#ffffff" into tMark
   if pOn then
      put lkHex(tkAccent()) into tFill
      put tFill into tLine
      if pOnDark is true then
         put lkHex(lkMix(tkAccent(), "255,255,255", 0.25)) into tLine
      end if
   end if
   switch pStyle
      case "check"
         if pRinged then
            put "<rect x='1' y='1' width='20' height='20' rx='6.5' stroke='" & tRing & "' stroke-width='2'/>" after tSvg
         end if
         put "<rect x='3.7' y='3.7' width='14.6' height='14.6' rx='4.2' fill='" & tFill & "' stroke='" & tLine & "' stroke-width='1.4'/>" after tSvg
         if pOn then
            put "<path d='M7.3 11.3l2.6 2.6 4.9-5.3' stroke='" & tMark & "' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/>" after tSvg
         end if
         break
      case "radio"
         if pRinged then
            put "<circle cx='11' cy='11' r='10' stroke='" & tRing & "' stroke-width='2'/>" after tSvg
         end if
         put "<circle cx='11' cy='11' r='7.3' fill='" & tFill & "' stroke='" & tLine & "' stroke-width='1.4'/>" after tSvg
         if pOn then
            put "<circle cx='11' cy='11' r='3' fill='" & tMark & "'/>" after tSvg
         end if
         break
      case "switch"
         put kSwitchWidth into tWidth
         if pRinged then
            put "<rect x='1' y='1' width='36' height='20' rx='10' stroke='" & tRing & "' stroke-width='2'/>" after tSvg
         end if
         if pOn then
            put "<rect x='3' y='3' width='32' height='16' rx='8' fill='" & tFill & "'/><circle cx='27' cy='11' r='5.6' fill='" & tMark & "'/>" after tSvg
         else
            put "<rect x='3' y='3' width='32' height='16' rx='8' fill='" & tLine & "'/><circle cx='11' cy='11' r='5.6' fill='" & tMark & "'/>" after tSvg
         end if
         break
   end switch
   put "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 " & tWidth && kCheckSize & "' fill='none'>" & tSvg & "</svg>" into tSvg
   get tkDrawing("tk_picture_" & tKey, tSvg, lkR(0, 0, tWidth, kCheckSize), "tk_pictures")
   put the id of it into tId
   put tId into sTkPictures[tKey]
   return tId
end tkPicture

################################################################################
#
# The parts of a window
#

-- Keeps what the kit knows of a control
private command tkKnow pName, pKind, pGroup
   if pName is not among the lines of sTkNames then
      if sTkNames is empty then
         put pName into sTkNames
      else
         put return & pName after sTkNames
      end if
   end if
   put pKind into sTk[pName]["kind"]
   put pGroup into sTk[pName]["group"]
end tkKnow

-- Each of these makes its controls with messages locked: the IDE listens to
-- every new object, in the last stack of its own too, and a control then
-- takes several times as long.

-- The dark header: a tile with an icon, the window's name and a line under
-- it (tkSay)
command tkHeader pTitle, pIcon
   local tObj, tLocked
   put the lockMessages into tLocked
   lock messages
   get lkBox("tk_head", lkR(0, 0, 100, kHeadHeight), lkColor("side"), 0, empty)
   put lkBox("tk_tile", lkR(12, 9, 44, 41), tkAccent(), 9, empty) into tObj
   lkGradient tObj, lkMix(tkAccent(), "255,255,255", 0.18) & "|" & tkAccent(), "12,9", "44,41"
   get tkDrawing("tk_icon", tkIconSvg(pIcon, "255,255,255"), lkR(19, 16, 37, 34), empty)
   put lkLabel("tk_title", lkR(54, 9, 200, 28), pTitle, 15, "255,255,255", empty) into tObj
   set the textStyle of tObj to "bold"
   set the dontWrap of tObj to true
   put lkLabel("tk_line", lkR(54, 28, 200, 44), empty, 11, lkMix(lkColor("sideInk"), lkColor("side"), 0.18), empty) into tObj
   set the dontWrap of tObj to true
   put lkBox("tk_progress", lkR(0, kHeadHeight - 3, 8, kHeadHeight), lkMix(tkAccent(), "255,255,255", 0.35), 0, empty) into tObj
   hide tObj
   set the lockMessages to tLocked
end tkHeader

function tkHeadHeight
   return kHeadHeight
end tkHeadHeight

-- Stretches the header over a window pWidth wide; its words end pRoom
-- points before the right edge, where its buttons are
command tkPlaceHeader pWidth, pRoom
   local tObj
   put the long id of graphic "tk_head" into tObj
   set the rect of tObj to 0, 0, pWidth, kHeadHeight
   lkGradient tObj, lkSideRamp(), "0,0", pWidth & comma & kHeadHeight * 2
   set the width of field "tk_title" to max(20, pWidth - pRoom - 54)
   set the left of field "tk_title" to 54
   set the width of field "tk_line" to max(20, pWidth - pRoom - 54)
   set the left of field "tk_line" to 54
end tkPlaceHeader

-- A line along the foot of the header that is as long as the part of the
-- work that is done: pPart, from 0 to 1, or empty when there is no work
command tkProgress pPart
   local tObj
   if there is no graphic "tk_progress" of me then
      exit tkProgress
   end if
   put the long id of graphic "tk_progress" of me into tObj
   if pPart is not a number then
      if the visible of tObj then
         hide tObj
      end if
      exit tkProgress
   end if
   set the rect of tObj to 0, kHeadHeight - 3, max(8, round(the width of me * min(1, pPart))), kHeadHeight
   if not the visible of tObj then
      show tObj
   end if
end tkProgress

-- The line under the window's name
command tkSay pText
   if there is a field "tk_line" of me and the text of field "tk_line" of me is not pText then
      set the text of field "tk_line" of me to pText
   end if
end tkSay

-- A white panel with a line round it
command tkPanel pName, pGroup
   local tObj, tLocked
   put the lockMessages into tLocked
   lock messages
   put lkBox(pName, lkR(0, 0, 20, 20), lkColor("panel"), 10, pGroup) into tObj
   lkBorder tObj, lkColor("line")
   tkKnow pName, "panel", pGroup
   set the lockMessages to tLocked
end tkPanel

-- Words. pInk is a name of lkColor's; pWrap true lets them go on over
-- several lines.
command tkLabel pName, pText, pSize, pInk, pGroup, pBold, pWrap
   local tObj, tLocked
   put the lockMessages into tLocked
   lock messages
   if pSize is empty then
      put kTextSize into pSize
   end if
   if pInk is empty then
      put "text" into pInk
   end if
   put lkLabel(pName, lkR(0, 0, 20, 20), pText, pSize, lkColor(pInk), pGroup) into tObj
   if pBold is true then
      set the textStyle of tObj to "bold"
   end if
   set the dontWrap of tObj to (pWrap is not true)
   tkKnow pName, "label", pGroup
   set the lockMessages to tLocked
end tkLabel

-- A line across the window that says what has to be known or done: tinted,
-- with an icon before its words. pAccent is a name of lkColor's ("warn").
-- tkPlace is told how much of it at its right is for a button.
command tkNotice pName, pIcon, pAccent, pGroup
   local tObj, tInk, tLocked
   put the lockMessages into tLocked
   lock messages
   if pAccent is empty then
      put "warn" into pAccent
   end if
   if pAccent is "accent" then
      put tkAccent() into pAccent
   else
      put lkColor(pAccent) into pAccent
   end if
   put lkAccentInk(pAccent) into tInk
   put lkBox(pName & "_bg", lkR(0, 0, 30, 30), lkTint(pAccent, 0.1), 8, pGroup) into tObj
   lkBorder tObj, lkTint(pAccent, 0.4)
   get tkDrawing(pName & "_icon", tkIconSvg(pIcon, tInk), lkR(0, 0, 16, 16), pGroup)
   put lkLabel(pName, lkR(0, 0, 20, 20), empty, kTextSize, lkColor("ink"), pGroup) into tObj
   set the dontWrap of tObj to true
   tkKnow pName, "notice", pGroup
   put empty into sTk[pName]["text"]
   set the lockMessages to tLocked
end tkNotice

-- A button, in one of revLearnKit's styles: "primary", "ghost", "dark"
-- (for the header) or "plain" (no box until the pointer is on it). An
-- empty label makes it an icon alone; pTip says then what it does. Three
-- more are this kit's: "nav" is a place in a dark sidebar (tkMark says which
-- one is in front, and tkTick which ones are in use), "swatch" shows a
-- colour (tkSetSwatch), and "tile" is a
-- card with a picture, a name and a line of words (tkSetTile); its pIcon is
-- shown while it has no picture.
command tkButton pName, pLabel, pIcon, pStyle, pGroup, pTip
   local tHome, tObj, tLook, tInk, tIconInk, tLocked
   put the lockMessages into tLocked
   lock messages
   put "tk_" & pName into tHome
   get lkGroup(tHome, lkR(0, 0, 30, 30), pGroup)
   switch pStyle
      case "primary"
         put tkAccent() into tLook["bg0"]
         put lkMix(tkAccent(), "255,255,255", 0.16) into tLook["bg1"]
         put "255,255,255" into tInk
         put tInk into tIconInk
         break
      case "dark"
         put lkMix(lkColor("side2"), "255,255,255", 0.04) into tLook["bg0"]
         put lkMix(lkColor("sideLine"), "255,255,255", 0.06) into tLook["bg1"]
         put lkMix(lkColor("sideLine"), "255,255,255", 0.1) into tLook["line0"]
         put lkMix(lkColor("sideLine"), "255,255,255", 0.4) into tLook["line1"]
         put "241,245,249" into tInk
         put tInk into tIconInk
         break
      case "plain"
         put lkColor("panel") into tLook["bg0"]
         put lkTint(tkAccent(), 0.1) into tLook["bg1"]
         put lkColor("text") into tInk
         put lkColor("soft") into tIconInk
         break
      case "nav"
         -- (the sidebar's colours run from one to another: the box is not
         -- seen until the pointer is on it)
         put lkColor("side2") into tLook["bg0"]
         put lkColor("side2") into tLook["bg1"]
         put 100 into tLook["blend0"]
         put 45 into tLook["blend1"]
         put lkColor("sideInk") into tInk
         put tInk into tIconInk
         break
      case "swatch"
         put lkColor("panel") into tLook["bg0"]
         put lkColor("panel") into tLook["bg1"]
         put tkEdge() into tLook["line0"]
         put tkAccent() into tLook["line1"]
         put lkColor("ink") into tInk
         put tInk into tIconInk
         break
      case "tile"
         put lkColor("panel") into tLook["bg0"]
         put lkTint(tkAccent(), 0.06) into tLook["bg1"]
         put lkColor("line") into tLook["line0"]
         put tkAccent() into tLook["line1"]
         put lkColor("ink") into tInk
         put lkMix(lkColor("muted"), lkColor("panel"), 0.35) into tIconInk
         break
      default
         put "ghost" into pStyle
         put lkColor("panel") into tLook["bg0"]
         put lkTint(tkAccent(), 0.08) into tLook["bg1"]
         put tkEdge() into tLook["line0"]
         put tkAccent() into tLook["line1"]
         put lkColor("ink") into tInk
         put lkAccentInk(tkAccent()) into tIconInk
   end switch
   put lkBox(pName & "_bg", lkR(0, 0, 30, 30), tLook["bg0"], 8, tHome) into tObj
   if tLook["line0"] is not empty then
      lkBorder tObj, tLook["line0"]
   end if
   if tLook["blend0"] is not empty then
      set the blendLevel of tObj to tLook["blend0"]
   end if
   if pStyle is "tile" then
      -- (what its picture is on: a little darker than the tile)
      if lkDark() then
         put lkColor("bg") into tObj
      else
         put lkMix(lkColor("bg"), lkColor("line"), 0.45) into tObj
      end if
      get lkBox(pName & "_ground", lkR(0, 0, 30, 30), tObj, 6, tHome)
   end if
   if pIcon is not empty then
      get tkDrawing(pName & "_icon", tkIconSvg(pIcon, tIconInk), lkR(0, 0, 16, 16), tHome)
   end if
   if pStyle is "tile" then
      create image (pName & "_picture") in group tHome
      set the lockLoc of it to true
      hide it
      put lkLabel(pName & "_name", lkR(0, 0, 30, 16), empty, kTextSize, tInk, tHome) into tObj
      set the textStyle of tObj to "bold"
      put lkLabel(pName & "_words", lkR(0, 0, 30, 16), empty, 11, lkColor("muted"), tHome) into tObj
   end if
   if pStyle is "nav" then
      -- (drawn when it is first shown: tkTick)
      create image (pName & "_tick") in group tHome
      set the lockLoc of it to true
      hide it
   end if
   put tkBareButton(pName, pLabel, tInk, tHome) into tObj
   if pTip is not empty then
      set the toolTip of tObj to pTip
   end if
   put pName & "_bg" into tLook["bg"]
   tkKnow pName, "button", pGroup
   put pLabel is empty into sTk[pName]["iconOnly"]
   put pIcon into sTk[pName]["icon"]
   put tIconInk into sTk[pName]["iconInk"]
   put pStyle into sTk[pName]["style"]
   lkLive tHome, "side", pName, tLook
   set the lockMessages to tLocked
end tkButton

-- What a tile says: its name, and the words under it. Both end in an
-- ellipsis where there is no room for them, and the tool tip has them whole,
-- unless pTip has something else to say.
command tkSetTile pName, pTitle, pWords, pTip
   put pTitle into sTk[pName]["title"]
   put pWords into sTk[pName]["words"]
   if pTip is empty then
      put pTitle & return & pWords into pTip
   end if
   set the toolTip of button pName of me to pTip
   -- (what a screen reader says for it)
   set the label of button pName of me to pTitle
   if the width of graphic (pName & "_bg") of me > 40 then
      tkFitTile pName
   end if
end tkSetTile

private command tkFitTile pName
   set the text of field (pName & "_name") of me to sTk[pName]["title"]
   lkEllipsize the long id of field (pName & "_name") of me
   set the text of field (pName & "_words") of me to sTk[pName]["words"]
   lkEllipsize the long id of field (pName & "_words") of me
end tkFitTile

-- A tile's picture, as the data of a PNG or JPEG: as large as its ground has
-- room for, and not larger than pSize, its width and height in points (that
-- of its pixels when it is not given). Nothing puts the icon back.
command tkSetPicture pName, pData, pSize
   local tObj
   put the long id of image (pName & "_picture") of me into tObj
   put empty into sTk[pName]["size"]
   if pData is not empty then
      set the lockLoc of tObj to false
      -- (an image keeps what it has when it is given what is no picture)
      set the text of tObj to empty
      set the text of tObj to pData
      if the formattedWidth of tObj > 0 and the formattedHeight of tObj > 0 then
         if the number of items of pSize is not 2 then
            put the formattedWidth of tObj & comma & the formattedHeight of tObj into pSize
         end if
         put pSize into sTk[pName]["size"]
      end if
      set the lockLoc of tObj to true
   end if
   if sTk[pName]["size"] is empty then
      set the text of tObj to empty
   end if
   tkPlacePicture pName
end tkSetPicture

private command tkPlacePicture pName
   local tGround, tObj, tScale, tWide, tHigh, tX, tY
   put the rect of graphic (pName & "_ground") of me into tGround
   put the long id of image (pName & "_picture") of me into tObj
   if sTk[pName]["size"] is not empty then
      put min(1, (item 3 of tGround - item 1 of tGround - 2) / item 1 of sTk[pName]["size"], \
            (item 4 of tGround - item 2 of tGround - 2) / item 2 of sTk[pName]["size"]) into tScale
      put max(1, round(item 1 of sTk[pName]["size"] * tScale)) into tWide
      put max(1, round(item 2 of sTk[pName]["size"] * tScale)) into tHigh
      put item 1 of tGround + (item 3 of tGround - item 1 of tGround - tWide) div 2 into tX
      put item 2 of tGround + (item 4 of tGround - item 2 of tGround - tHigh) div 2 into tY
      set the rect of tObj to tX, tY, tX + tWide, tY + tHigh
   end if
   set the visible of tObj to sTk[pName]["size"] is not empty
   if sTk[pName]["icon"] is not empty then
      set the visible of image (pName & "_icon") of me to sTk[pName]["size"] is empty
   end if
end tkPlacePicture

-- A button that draws its words and nothing else
private function tkBareButton pName, pLabel, pInk, pGroup
   local tObj
   create button pName in group pGroup
   put it into tObj
   set the style of tObj to "transparent"
   set the showBorder of tObj to false
   set the borderWidth of tObj to 0
   set the threeD of tObj to false
   set the hiliteBorder of tObj to false
   set the hiliteFill of tObj to false
   set the autoHilite of tObj to false
   set the showFocusBorder of tObj to false
   set the traversalOn of tObj to true
   set the margins of tObj to 0
   set the textSize of tObj to kTextSize
   set the foregroundColor of tObj to pInk
   -- (the engine draws the words of a disabled button twice, one pixel
   -- apart, in these two colours: a light edge that shows on nothing here)
   set the topColor of tObj to lkColor("panel")
   set the bottomColor of tObj to lkColor("muted")
   if pLabel is empty then
      set the showName of tObj to false
   else
      set the label of tObj to pLabel
   end if
   return tObj
end tkBareButton

-- A check box, or with pStyle "radio" a radio button (pFamily is the
-- name or number its family shares), or with "switch" a switch. pOnDark is for one
-- on the header.
command tkCheck pName, pLabel, pOn, pGroup, pStyle, pFamily, pOnDark
   local tHome, tObj, tLook, tLocked
   put the lockMessages into tLocked
   lock messages
   if pStyle is empty then
      put "check" into pStyle
   end if
   put "tk_" & pName into tHome
   get lkGroup(tHome, lkR(0, 0, 30, kCheckSize), pGroup)
   if pOnDark is true then
      put tkBareButton(pName, pLabel, "241,245,249", tHome) into tObj
   else
      put tkBareButton(pName, pLabel, lkColor("text"), tHome) into tObj
   end if
   if pStyle is "radio" then
      set the style of tObj to "radiobutton"
   else
      set the style of tObj to "checkbox"
   end if
   set the autoHilite of tObj to true
   set the showIcon of tObj to true
   set the hilite of tObj to (pOn is true)
   tkKnow pName, "check", pGroup
   put pStyle into sTk[pName]["style"]
   put pFamily into sTk[pName]["family"]
   put pOnDark is true into sTk[pName]["dark"]
   if pStyle is "switch" then
      put kSwitchWidth into sTk[pName]["box"]
   else
      put kCheckSize into sTk[pName]["box"]
   end if
   if pLabel is not empty then
      -- (the engine puts the icon of a button whose words begin at the left
      -- at its right margin: tkPlace sets that margin so that it is at the
      -- left, and the words after it)
      set the textAlign of tObj to "left"
      set the leftMargin of tObj to sTk[pName]["box"] + 5
   end if
   tkCheckPictures pName, false
   put "side" into tLook["page"]
   lkLive tHome, "side", pName, tLook
   set the lockMessages to tLocked
end tkCheck

private command tkCheckPictures pName, pRinged
   local tObj, tOn
   put the long id of button pName of me into tObj
   put the hilite of tObj into tOn
   set the icon of tObj to tkPicture(sTk[pName]["style"], false, false, sTk[pName]["dark"])
   set the hiliteIcon of tObj to tkPicture(sTk[pName]["style"], true, false, sTk[pName]["dark"])
   -- (a disabled button, and one with the keyboard's focus, which the
   -- engine takes for an armed one, show one picture, ticked or not: it is
   -- set again after each change)
   set the disabledIcon of tObj to tkPicture(sTk[pName]["style"], tOn, false, sTk[pName]["dark"])
   set the armedIcon of tObj to tkPicture(sTk[pName]["style"], tOn, pRinged, sTk[pName]["dark"])
   put tOn into sTk[pName]["drawn"]
end tkCheckPictures

-- Ticks a check box or unticks it, without a message
command tkSetCheck pName, pOn
   local tLocked
   put the lockMessages into tLocked
   lock messages
   set the hilite of button pName of me to (pOn is true)
   set the lockMessages to tLocked
   tkDrawCheck pName
   tkOneOfFamily pName
end tkSetCheck

-- Of the radio buttons of a family one is on. (Each is in a group of its
-- own here, and the engine's families are of one group.)
private command tkOneOfFamily pName
   local tName
   if sTk[pName]["style"] is not "radio" or sTk[pName]["family"] is empty or not the hilite of button pName of me then
      exit tkOneOfFamily
   end if
   repeat for each line tName in sTkNames
      if tName is not pName and sTk[tName]["style"] is "radio" and sTk[tName]["family"] is sTk[pName]["family"] \
            and the hilite of button tName of me then
         tkSetCheck tName, false
      end if
   end repeat
end tkOneOfFamily

-- Draws a check box again if its hilite is not what was drawn (a script
-- may set the hilite of the button itself)
command tkDrawCheck pName
   if the hilite of button pName of me is not sTk[pName]["drawn"] then
      tkCheckPictures pName, pName is sTkRinged
   end if
end tkDrawCheck

-- A menu of pItems (one a line, "-" for a line between them) that shows
-- the one chosen: pChosen, its text
command tkMenu pName, pItems, pChosen, pGroup, pTip
   local tHome, tObj, tLook, tLocked
   put the lockMessages into tLocked
   lock messages
   put "tk_" & pName into tHome
   get lkGroup(tHome, lkR(0, 0, 30, 30), pGroup)
   put lkColor("panel") into tLook["bg0"]
   put lkTint(tkAccent(), 0.06) into tLook["bg1"]
   put tkEdge() into tLook["line0"]
   put tkAccent() into tLook["line1"]
   put lkBox(pName & "_bg", lkR(0, 0, 30, 30), tLook["bg0"], 7, tHome) into tObj
   lkBorder tObj, tLook["line0"]
   get tkDrawing(pName & "_icon", tkIconSvg("chevron-down", lkColor("soft")), lkR(0, 0, 16, 16), tHome)
   put tkBareButton(pName, "x", lkColor("ink"), tHome) into tObj
   set the style of tObj to "menu"
   set the menuMode of tObj to "pulldown"
   set the menuMouseButton of tObj to 1
   set the textAlign of tObj to "left"
   set the leftMargin of tObj to 10
   set the opaque of tObj to false
   -- (a menu button without a border is painted as the title of a menu while
   -- its menu is open, in the colour of the desktop. This one has a border,
   -- 0 wide. On a Mac it is also what gives the button the system's menu.)
   set the showBorder of tObj to true
   if pTip is not empty then
      set the toolTip of tObj to pTip
   end if
   -- (the colour behind the item that the pointer is on, where the IDE has
   -- a choice of colours: a command of its libraries)
   dispatch "oxtIDELookMenu" to me with tObj
   tkKnow pName, "menu", pGroup
   put pName & "_bg" into tLook["bg"]
   lkLive tHome, "side", pName, tLook
   tkSetItems pName, pItems, pChosen
   set the lockMessages to tLocked
end tkMenu

-- The items of a menu, and which is chosen (the first, when pChosen is
-- not one of them)
command tkSetItems pName, pItems, pChosen
   local tText, tItem, tNumber, tSafe, tLocked
   set the wholeMatches to true
   if pChosen is empty or pChosen is not among the lines of pItems then
      put line 1 of pItems into pChosen
   end if
   put pItems into sTk[pName]["items"]
   put pChosen into sTk[pName]["chosen"]
   put 0 into tNumber
   repeat for each line tItem in pItems
      add 1 to tNumber
      if tItem is "-" then
         put "-" & return after tText
         next repeat
      end if
      -- (a menu takes these signs for marks, shortcuts and so on)
      put tItem into tSafe
      replace "\" with "\\" in tSafe
      replace "&" with "\&" in tSafe
      replace "/" with "\/" in tSafe
      replace "!" with "\!" in tSafe
      replace "(" with "\(" in tSafe
      if tItem is pChosen then
         put "!c" before tSafe
      else
         put "!n" before tSafe
      end if
      -- (what menuPick is sent comes after "/|", where a shortcut would be)
      put tSafe & "/|" & tNumber & return after tText
   end repeat
   delete the last char of tText
   put the lockMessages into tLocked
   lock messages
   set the text of button pName of me to tText
   set the lockMessages to tLocked
   tkMenuLabel pName
end tkSetItems

-- The words a menu shows, cut to the room it has
private command tkMenuLabel pName
   local tText, tRoom, tObj
   put the long id of button pName of me into tObj
   put sTk[pName]["chosen"] into tText
   put the width of tObj - 36 into tRoom
   if tRoom > 20 then
      put tkFit(tText, tRoom, tObj) into tText
   end if
   if tText is empty then
      put space into tText
   end if
   set the label of tObj to tText
end tkMenuLabel

function tkChosen pName
   return sTk[pName]["chosen"]
end tkChosen

-- Opens a menu from the keyboard, under its box, where a click opens it, for
-- the keys that do this elsewhere. (The engine does it for Down alone.)
private command tkOpenMenu pName
   local tObj, tAt, tOver, tSaved
   put the long id of button pName of me into tObj
   put the left of tObj, the bottom of tObj into tAt
   -- (the place is one in the stack that the pointer is over)
   put the mouseStack into tOver
   if tOver is not empty and tOver is not the short name of me and there is a stack tOver then
      put the defaultStack into tSaved
      set the defaultStack to the short name of me
      put globalLoc(tAt) into tAt
      set the defaultStack to tOver
      put localLoc(tAt) into tAt
      set the defaultStack to tSaved
   end if
   popup tObj at tAt
end tkOpenMenu

-- "popup" leaves the menu button one of that kind. Before the engine opens
-- its menu, for a click or the Down key, it is the kind it was made.
private command tkPullDown pName
   if the menuMode of button pName of me is not "pulldown" then
      set the menuMode of button pName of me to "pulldown"
   end if
end tkPullDown

-- A text that goes on to the next line at the slashes of a path too, which
-- has no spaces for that. (The mark that lets it, a space of no width, is
-- nothing to see. It is only for words that are shown, and nobody copies.)
function tkBreakable pText
   replace "/" with "/" & numToCodepoint(0x200B) in pText
   replace "\" with "\" & numToCodepoint(0x200B) in pText
   return pText
end tkBreakable

-- pText as far as it goes in pRoom points in the font of pObj, with an
-- ellipsis when it had to be cut
function tkFit pText, pRoom, pObj
   local tLow, tHigh, tMiddle, tCut
   if item 1 of measureText(pText, pObj, "size") <= pRoom then
      return pText
   end if
   put 0 into tLow
   put the number of chars of pText into tHigh
   repeat while tLow < tHigh
      put (tLow + tHigh + 1) div 2 into tMiddle
      put (char 1 to tMiddle of pText) & numToCodepoint(8230) into tCut
      if item 1 of measureText(tCut, pObj, "size") <= pRoom then
         put tMiddle into tLow
      else
         put tMiddle - 1 into tHigh
      end if
   end repeat
   put char 1 to tLow of pText into tCut
   return word 1 to -1 of tCut & numToCodepoint(8230)
end tkFit

-- The same, with its end whole and its beginning cut: of a path, the end
-- says which file it is
function tkFitEnd pText, pRoom, pObj
   local tLow, tHigh, tMiddle, tCount, tCut
   if item 1 of measureText(pText, pObj, "size") <= pRoom then
      return pText
   end if
   put the number of chars of pText into tCount
   put 0 into tLow
   put tCount into tHigh
   repeat while tLow < tHigh
      put (tLow + tHigh + 1) div 2 into tMiddle
      put numToCodepoint(8230) & char (tCount - tMiddle + 1) to -1 of pText into tCut
      if item 1 of measureText(tCut, pObj, "size") <= pRoom then
         put tMiddle into tLow
      else
         put tMiddle - 1 into tHigh
      end if
   end repeat
   if tLow is 0 then
      return numToCodepoint(8230)
   end if
   return numToCodepoint(8230) & char (tCount - tLow + 1) to -1 of pText
end tkFitEnd

-- An entry field in a box, with the words pHint in it while it is empty.
-- With an icon ("search") the icon is at its left, and a cross at its
-- right that empties it. pLines true is for several lines. pOnDark is for
-- one in a dark sidebar.
command tkInput pName, pHint, pIcon, pGroup, pText, pLines, pOnDark
   local tObj, tLook, tGround, tSoft, tCross, tLocked
   put the lockMessages into tLocked
   lock messages
   if pOnDark is true then
      put lkColor("side2") into tGround
      put lkColor("sideMuted") into tSoft
      put lkColor("sideInk") into tCross
   else
      put lkColor("panel") into tGround
      put lkColor("muted") into tSoft
      put lkColor("soft") into tCross
   end if
   put lkBox(pName & "_bg", lkR(0, 0, 30, 30), tGround, 7, pGroup) into tObj
   if pIcon is not empty then
      get tkDrawing(pName & "_icon", tkIconSvg(pIcon, tSoft), lkR(0, 0, 15, 15), pGroup)
   end if
   -- (under the field, so that a click goes to the field)
   put lkLabel(pName & "_hint", lkR(0, 0, 30, 20), pHint, kTextSize, tSoft, pGroup) into tObj
   set the dontWrap of tObj to true
   put lkInput(pName, lkR(0, 0, 30, 20), pText, kTextSize, pGroup) into tObj
   set the hiliteColor of tObj to tkAccent()
   if pOnDark is true then
      set the textColor of tObj to "241,245,249"
   end if
   if pLines is true then
      set the dontWrap of tObj to false
   end if
   tkKnow pName, "input", pGroup
   put pIcon into sTk[pName]["icon"]
   put pLines is true into sTk[pName]["lines"]
   put pOnDark is true into sTk[pName]["dark"]
   tkDrawRing pName, false
   if pIcon is not empty then
      get lkGroup("tk_" & pName & "_clear", lkR(0, 0, 20, 20), pGroup)
      get lkBox(pName & "_clear_bg", lkR(0, 0, 20, 20), tGround, 10, "tk_" & pName & "_clear")
      get tkDrawing(pName & "_clear_icon", tkIconSvg("x", tCross), lkR(4, 4, 16, 16), "tk_" & pName & "_clear")
      put pName & "_clear_bg" into tLook["bg"]
      put tGround into tLook["bg0"]
      if pOnDark is true then
         put lkMix(lkColor("sideLine"), "255,255,255", 0.12) into tLook["bg1"]
      else
         put lkTint(tkAccent(), 0.16) into tLook["bg1"]
      end if
      lkLive "tk_" & pName & "_clear", "side", "tkEmpty:" & pName, tLook
   end if
   tkHint pName
   set the lockMessages to tLocked
end tkInput

-- The hint shows while the field is empty, and the cross while it is not
private command tkHint pName
   local tEmpty
   put the text of field pName of me is empty into tEmpty
   if the visible of field pName of me is not true then
      exit tkHint
   end if
   if the visible of field (pName & "_hint") of me is not tEmpty then
      set the visible of field (pName & "_hint") of me to tEmpty
   end if
   if sTk[pName]["icon"] is not empty and the visible of group ("tk_" & pName & "_clear") of me is tEmpty then
      set the visible of group ("tk_" & pName & "_clear") of me to not tEmpty
   end if
end tkHint

-- How high an entry field for several lines asks to be with what is in it,
-- but for pMost lines at the most: 30 points for one
function tkLinesHeight pName, pMost
   local tLines
   put the number of lines of (the text of field pName of me & "x") into tLines
   return 30 + the effective textHeight of field pName of me * (max(1, min(pMost, tLines)) - 1)
end tkLinesHeight

-- Puts text into an entry field, a list or a notice, without a message
command tkSetText pName, pText
   local tLocked
   if sTk[pName]["kind"] is "notice" then
      put pText into sTk[pName]["text"]
      tkFitNotice pName
      exit tkSetText
   end if
   put the lockMessages into tLocked
   lock messages
   set the text of field pName of me to pText
   set the lockMessages to tLocked
   if sTk[pName]["kind"] is "input" then
      tkHint pName
   else if sTk[pName]["kind"] is "list" then
      lkListCentre the long id of field pName of me
   end if
end tkSetText

-- A notice's words, cut to the room they have; all of them are its tool tip
private command tkFitNotice pName
   local tObj, tText
   put the long id of field pName of me into tObj
   put tkFit(sTk[pName]["text"], the width of tObj - 8, tObj) into tText
   if the text of tObj is not tText then
      set the text of tObj to tText
   end if
   if tText is sTk[pName]["text"] then
      set the toolTip of tObj to empty
   else
      set the toolTip of tObj to sTk[pName]["text"]
   end if
end tkFitNotice

-- A list in a white panel, one line of which can be chosen, with a slim
-- thumb for its scrollbar. pTabs is where its columns begin; with pMany
-- true several lines can be chosen. pSoft true is for a list whose words
-- have colours of their own, or marks: a chosen line is tinted then, and
-- its words stay as they are.
command tkList pName, pGroup, pTabs, pMany, pSoft
   local tObj, tLocked
   put the lockMessages into tLocked
   lock messages
   put lkBox(pName & "_bg", lkR(0, 0, 30, 30), lkColor("panel"), 10, pGroup) into tObj
   lkBorder tObj, lkColor("line")
   put lkLabel(pName, lkR(0, 0, 30, 30), empty, kListSize, lkColor("text"), pGroup) into tObj
   lkListLines tObj, kLineHeight, 10
   set the dontWrap of tObj to true
   set the traversalOn of tObj to true
   set the autoHilite of tObj to true
   set the nonContiguousHilites of tObj to (pMany is true)
   set the multipleHilites of tObj to (pMany is true)
   if pTabs is not empty then
      set the tabStops of tObj to pTabs
   end if
   lkScroller pName & "_thumb", tObj, lkColor("muted"), 45, pGroup
   tkKnow pName, "list", pGroup
   put pSoft is true into sTk[pName]["soft"]
   tkInFront pName, true
   set the lockMessages to tLocked
end tkList

-- A page of other controls, as high as it has to be, with a slim thumb for
-- its scrollbar. The controls are made in the group pName. tkPlace puts the
-- page in its place. What is on it is placed in the window while the page
-- is not scrolled (its vScroll is 0). pInk is the thumb's color, for a page
-- that is not on the window's ground.
command tkPage pName, pGroup, pInk
   local tLocked
   put the lockMessages into tLocked
   lock messages
   if pInk is empty then
      put lkColor("muted") into pInk
   end if
   lkScroller pName & "_thumb", lkGroup(pName, lkR(0, 0, 30, 30), pGroup), pInk, 45, pGroup
   tkKnow pName, "page", pGroup
   set the lockMessages to tLocked
end tkPage

-- Scrolls a page so that what is between pTop and pBottom (on the page, as
-- it is not scrolled) is seen
command tkReveal pName, pTop, pBottom
   local tObj, tNow, tHigh
   put the long id of group pName of me into tObj
   put the vScroll of tObj into tNow
   put the height of tObj into tHigh
   subtract the top of tObj from pTop
   subtract the top of tObj from pBottom
   if pTop < tNow then
      set the vScroll of tObj to max(0, pTop)
   else if pBottom > tNow + tHigh then
      set the vScroll of tObj to min(pTop, pBottom - tHigh)
   end if
   lkScrollSync pName & "_thumb"
end tkReveal

-- Of two lists that belong together one is worked in: pFront true. What is
-- chosen in the other is only tinted.
command tkInFront pName, pFront
   local tObj
   if sTk[pName]["front"] is pFront then
      exit tkInFront
   end if
   put pFront into sTk[pName]["front"]
   put the long id of field pName of me into tObj
   if sTk[pName]["chosen"] is not empty then
      set the hiliteColor of tObj to sTk[pName]["chosen"]
      lkSelectedInk tObj, sTk[pName]["ink"]
      exit tkInFront
   end if
   if sTk[pName]["soft"] then
      if pFront then
         set the hiliteColor of tObj to lkTint(tkAccent(), 0.26)
      else
         set the hiliteColor of tObj to lkTint(tkAccent(), 0.12)
      end if
      lkSelectedInk tObj, lkColor("ink")
   else if pFront then
      set the hiliteColor of tObj to tkAccent()
      lkSelectedInk tObj, "255,255,255"
   else
      set the hiliteColor of tObj to lkTint(tkAccent(), 0.22)
      lkSelectedInk tObj, lkColor("ink")
   end if
end tkInFront

-- A list on a ground of its own, such as the Script Editor's: its colour, and
-- those of the line that is chosen and of its words
command tkGround pName, pColour, pChosen, pInk
   if sTk[pName]["ground"] is pColour and sTk[pName]["chosen"] is pChosen and sTk[pName]["ink"] is pInk then
      exit tkGround
   end if
   put pColour into sTk[pName]["ground"]
   put pChosen into sTk[pName]["chosen"]
   put pInk into sTk[pName]["ink"]
   set the backgroundColor of graphic (pName & "_bg") of me to pColour
   set the textColor of field pName of me to pInk
   put empty into sTk[pName]["front"]
   tkInFront pName, false
end tkGround

-- Chooses lines of a list, or none. The window is not told.
command tkChoose pName, pLines
   if the text of field pName of me is empty then
      -- (the engine has a first line in a list with nothing in it)
      put empty into pLines
   end if
   put pLines into sTk[pName]["lines"]
   if sTk[pName]["off"] is not true then
      set the hilitedLines of field pName of me to pLines
   end if
end tkChoose

-- The numbers of the lines that are chosen in a list, by commas
function tkChosenLines pName
   return sTk[pName]["lines"]
end tkChosenLines

-- How high a list asks to be for its lines, but for pMost of them at the
-- most and for pLeast at the least: then it does not scroll by itself
function tkListHeight pName, pLeast, pMost
   local tLines, tObj
   put the long id of field pName of me into tObj
   put the number of lines of (the text of tObj & "x") into tLines
   if pMost is a number then
      put min(tLines, pMost) into tLines
   end if
   if pLeast is a number then
      put max(tLines, pLeast) into tLines
   end if
   put tLines * the effective textHeight of tObj + the topMargin of tObj + the bottomMargin of tObj + 8 into tLines
   if sTk[pName]["columns"] > 0 then
      add kColumnHeight + 1 to tLines
   end if
   return tLines
end tkListHeight

-- Lets files be dropped on a list or in an entry field. While some are over
-- it its edge is lit, and when they are dropped the window's handler
-- "tkDropped" has its name and the files, one a line. pFor is another one
-- that they are for, when words of a label are over that.
command tkTakesFiles pName, pOn, pFor
   if pFor is empty then
      put pName into pFor
   end if
   if pOn is false then
      put empty into pFor
   end if
   put pFor into sTk[pName]["files"]
end tkTakesFiles

-- The list or field that files are over, if it takes them
private function tkFilesOver
   local tName
   if word 1 of the target is not "field" then
      return empty
   end if
   put sTk[the short name of the target]["files"] into tName
   if tName is empty or sTk[tName]["off"] is true or the dragData["files"] is empty then
      return empty
   end if
   return tName
end tkFilesOver

private command tkLight pName, pOn
   local tObj
   put the long id of graphic (pName & "_bg") of me into tObj
   if pOn then
      lkBorder tObj, tkAccent()
      set the lineSize of tObj to 2
   else
      set the lineSize of tObj to 1
      if sTk[pName]["kind"] is "list" then
         lkBorder tObj, lkColor("line")
      else
         tkDrawRing pName, pName is sTkRinged
      end if
   end if
end tkLight

on dragEnter
   local tName
   put tkFilesOver() into tName
   if tName is empty then
      pass dragEnter
   end if
   set the dragAction to "copy"
   tkLight tName, true
end dragEnter

on dragMove
   if tkFilesOver() is empty then
      pass dragMove
   end if
   set the dragAction to "copy"
end dragMove

on dragLeave
   local tName
   put tkFilesOver() into tName
   if tName is not empty then
      tkLight tName, false
   end if
   pass dragLeave
end dragLeave

on dragDrop
   local tName, tFiles
   put tkFilesOver() into tName
   if tName is empty then
      pass dragDrop
   end if
   put the dragData["files"] into tFiles
   set the dragAction to "copy"
   tkLight tName, false
   dispatch "tkDropped" to me with tName, tFiles
end dragDrop

-- The heads of a list's columns, one a line: small words above it, in its
-- panel. With pSorts true a click on one is a tkAction of the list's name
-- with the value "sort" and the column's number. pDivided has the numbers
-- of the columns whose right edge can be dragged: that is a tkAction with
-- the value "column", the column's number, and where its edge should be,
-- from where the first column begins (or nothing for a double click).
command tkColumns pName, pTitles, pSorts, pDivided
   local tTitle, tNumber, tHome, tLook, tObj, tLocked
   put the lockMessages into tLocked
   lock messages
   put 0 into tNumber
   repeat for each line tTitle in pTitles
      add 1 to tNumber
      put "tk_" & pName & "_head" & tNumber into tHome
      get lkGroup(tHome, lkR(0, 0, 40, kColumnHeight), sTk[pName]["group"])
      get lkBox(pName & "_head" & tNumber & "_bg", lkR(0, 0, 40, kColumnHeight), lkColor("panel"), 5, tHome)
      put lkLabel(pName & "_head" & tNumber, lkR(0, 0, 40, 16), tTitle, 11, lkColor("muted"), tHome) into tObj
      set the dontWrap of tObj to true
      if pSorts is true then
         put pName & "_head" & tNumber & "_bg" into tLook["bg"]
         put lkColor("panel") into tLook["bg0"]
         put lkTint(tkAccent(), 0.1) into tLook["bg1"]
         lkLive tHome, "side", "tkSort:" & pName & ":" & tNumber, tLook
      end if
   end repeat
   put pTitles into sTk[pName]["titles"]
   put tNumber into sTk[pName]["columns"]
   put pDivided into sTk[pName]["divided"]
   repeat for each item tNumber in pDivided
      tkDivider pName & "_edge" & tNumber, "across", sTk[pName]["group"], "Drag to change the width (double click to fit)"
      put pName into sTk[pName & "_edge" & tNumber]["list"]
      put tNumber into sTk[pName & "_edge" & tNumber]["column"]
   end repeat
   set the lockMessages to tLocked
end tkColumns

-- What parts two things that share their room: two columns of a list
-- ("across"), or two lists one above the other ("down"). It can be dragged:
-- the window is sent a tkAction with the value "drag" and where its middle
-- should be, from the left or the top of the window, and after a double
-- click one with the value "reset". tkPlace gives it the room in which it
-- can be taken hold of.
command tkDivider pName, pWay, pGroup, pTip
   local tHome, tObj, tLocked
   put the lockMessages into tLocked
   lock messages
   put "tk_" & pName into tHome
   get lkGroup(tHome, lkR(0, 0, 10, 10), pGroup)
   put pWay into sTk[pName]["way"]
   get lkBox(pName & "_mark", lkR(0, 0, 4, 4), tkMarkColour(pName), 3, tHome)
   put tkBareButton(pName, empty, lkColor("ink"), tHome) into tObj
   set the traversalOn of tObj to false
   if pTip is not empty then
      set the toolTip of tObj to pTip
   end if
   tkKnow pName, "divider", pGroup
   set the lockMessages to tLocked
end tkDivider

-- The colour of a divider's mark while the pointer is somewhere else
private function tkMarkColour pName
   if sTk[pName]["way"] is "across" then
      return lkColor("line")
   end if
   return tkEdge()
end tkMarkColour

-- Where the columns of a list begin: pLefts, the distance of each from the
-- first; and which one the list is sorted by, if any ("2" or "-2" for
-- downwards)
command tkColumnsAt pName, pLefts, pSorted
   local tNumber, tLeft, tRight, tTop, tHome, tTitle, tField
   put the long id of field pName of me into tField
   set the tabStops of tField to item 2 to -1 of pLefts
   put the top of tField - kColumnHeight into tTop
   repeat with tNumber = 1 to sTk[pName]["columns"]
      put "tk_" & pName & "_head" & tNumber into tHome
      put the left of tField + 4 + item tNumber of pLefts into tLeft
      if tNumber < sTk[pName]["columns"] then
         put the left of tField + 2 + item tNumber + 1 of pLefts into tRight
      else
         put the right of tField - 4 into tRight
      end if
      put max(tRight, tLeft + 10) into tRight
      set the rect of group tHome to tLeft, tTop, tRight, tTop + kColumnHeight
      set the rect of graphic (pName & "_head" & tNumber & "_bg") to tLeft, tTop + 1, tRight, tTop + kColumnHeight - 1
      set the rect of field (pName & "_head" & tNumber) to tLeft + 6, tTop - 1, tRight, tTop + kColumnHeight
      put line tNumber of sTk[pName]["titles"] into tTitle
      if pSorted is tNumber then
         put "  " & numToCodepoint(0x2191) after tTitle
      else if pSorted is - tNumber and pSorted is not empty then
         put "  " & numToCodepoint(0x2193) after tTitle
      end if
      if the text of field (pName & "_head" & tNumber) is not tTitle then
         set the text of field (pName & "_head" & tNumber) to tTitle
      end if
      lkRestAt tHome
      if tNumber is among the items of sTk[pName]["divided"] then
         -- (its mark is beside the words)
         tkPlace pName & "_edge" & tNumber, tRight - 3, tTop - 4, 9, kColumnHeight - 2
      end if
   end repeat
end tkColumnsAt

################################################################################
#
# Placing, showing, enabling
#

-- The width a control asks for: a button's words, its icon and the room at
-- its ends; a check box's box and words
function tkWidth pName
   local tWidth, tObj
   switch sTk[pName]["kind"]
      case "button"
         put the long id of button pName of me into tObj
         if sTk[pName]["iconOnly"] then
            return 30
         end if
         put item 1 of measureText(the label of tObj, tObj, "size") into tWidth
         if sTk[pName]["icon"] is not empty then
            add 22 to tWidth
         end if
         return ceiling(tWidth) + 26
      case "check"
         put the long id of button pName of me into tObj
         if the showName of tObj then
            put item 1 of measureText(the label of tObj, tObj, "size") into tWidth
         else
            return sTk[pName]["box"]
         end if
         return ceiling(tWidth) + sTk[pName]["box"] + 9
      case "label"
         return the formattedWidth of field pName of me + 2
   end switch
   return 0
end tkWidth

-- Puts a control and its parts in the rectangle that begins at pLeft,
-- pTop. Of a notice pKeep points at its right are for a button.
command tkPlace pName, pLeft, pTop, pWidth, pHeight, pKeep
   local tRect, tHome, tWords, tX, tMiddle, tTop, tLine, tLeft
   put pLeft & comma & pTop & comma & pLeft + pWidth & comma & pTop + pHeight into tRect
   put "tk_" & pName into tHome
   switch sTk[pName]["kind"]
      case "button"
         set the rect of group tHome to tRect
         set the rect of graphic (pName & "_bg") to tRect
         set the rect of button pName to tRect
         put pTop + pHeight div 2 into tMiddle
         if sTk[pName]["style"] is "tile" then
            set the showName of button pName to false
            set the rect of graphic (pName & "_ground") to pLeft + 8, pTop + 8, pLeft + pWidth - 8, pTop + pHeight - 50
            if sTk[pName]["icon"] is not empty then
               put pLeft + pWidth div 2 into tX
               put pTop + (pHeight - 42) div 2 into tMiddle
               set the rect of image (pName & "_icon") to tX - 16, tMiddle - 16, tX + 16, tMiddle + 16
            end if
            set the rect of field (pName & "_name") to pLeft + 10, pTop + pHeight - 43, pLeft + pWidth - 8, pTop + pHeight - 24
            set the rect of field (pName & "_words") to pLeft + 10, pTop + pHeight - 24, pLeft + pWidth - 8, pTop + pHeight - 6
            tkPlacePicture pName
            tkFitTile pName
         else if sTk[pName]["icon"] is not empty then
            if sTk[pName]["iconOnly"] then
               put pLeft + (pWidth - 16) div 2 into tX
            else if sTk[pName]["style"] is "nav" then
               put pLeft + 14 into tX
               set the textAlign of button pName to "left"
               set the leftMargin of button pName to 40
               set the rect of image (pName & "_tick") to pLeft + pWidth - 26, tMiddle - 7, pLeft + pWidth - 12, tMiddle + 7
            else
               put ceiling(item 1 of measureText(the label of button pName, the long id of button pName, "size")) into tWords
               put pLeft + (pWidth - tWords - 22) div 2 into tX
               -- (the words are to the right of the icon, and the two
               -- together in the middle)
               set the textAlign of button pName to "left"
               set the leftMargin of button pName to tX + 22 - pLeft
            end if
            set the rect of image (pName & "_icon") to tX, tMiddle - 8, tX + 16, tMiddle + 8
         end if
         lkRestAt tHome
         break
      case "check"
         set the rect of group tHome to tRect
         set the rect of button pName to tRect
         if the showName of button pName then
            set the rightMargin of button pName to max(0, pWidth - sTk[pName]["box"])
         end if
         lkRestAt tHome
         break
      case "menu"
         set the rect of group tHome to tRect
         set the rect of graphic (pName & "_bg") to tRect
         set the rect of button pName to tRect
         put pTop + pHeight div 2 into tMiddle
         set the rect of image (pName & "_icon") to pLeft + pWidth - 24, tMiddle - 7, pLeft + pWidth - 9, tMiddle + 8
         tkMenuLabel pName
         lkRestAt tHome
         break
      case "input"
         set the rect of graphic (pName & "_bg") to tRect
         put pLeft + 8 into tLeft
         if sTk[pName]["lines"] then
            -- (of its first line)
            put pTop + 15 into tMiddle
         else
            put pTop + pHeight div 2 into tMiddle
         end if
         put 0 into tX
         if sTk[pName]["icon"] is not empty then
            set the rect of image (pName & "_icon") to pLeft + 9, tMiddle - 7, pLeft + 24, tMiddle + 8
            add 21 to tLeft
            put 22 into tX
            set the rect of group ("tk_" & pName & "_clear") to pLeft + pWidth - 25, tMiddle - 10, pLeft + pWidth - 5, tMiddle + 10
            lkRestAt "tk_" & pName & "_clear"
         end if
         -- (as lkSearchLine has it)
         put tMiddle - 8 into tTop
         if sTk[pName]["lines"] then
            put pTop + pHeight - 1 into tLine
         else
            put tMiddle + 14 into tLine
         end if
         set the rect of field pName to tLeft - 4, tTop, pLeft + pWidth - 6 - tX, tLine
         set the rect of field (pName & "_hint") to tLeft, tTop, pLeft + pWidth - 6 - tX, tLine
         break
      case "list"
         set the rect of graphic (pName & "_bg") to tRect
         put pTop + 4 into tTop
         if sTk[pName]["columns"] > 0 then
            put pTop + 5 + kColumnHeight into tTop
         end if
         set the rect of field pName to pLeft + 5, tTop, pLeft + pWidth - 5, pTop + pHeight - 4
         lkScrollSync pName & "_thumb"
         break
      case "page"
         set the rect of group pName to tRect
         lkScrollSync pName & "_thumb"
         break
      case "label"
         -- (its first line begins at pTop: lkLabel has a margin above)
         set the rect of field pName to pLeft, pTop - 4, pLeft + pWidth, pTop + pHeight
         break
      case "panel"
         set the rect of graphic pName to tRect
         break
      case "notice"
         set the rect of graphic (pName & "_bg") to tRect
         put pTop + pHeight div 2 into tMiddle
         set the rect of image (pName & "_icon") to pLeft + 11, tMiddle - 8, pLeft + 27, tMiddle + 8
         put tMiddle - round(kTextSize * 0.31) - 4 into tTop
         set the rect of field pName to pLeft + 32, tTop, pLeft + pWidth - 8 - pKeep, tTop + 20
         tkFitNotice pName
         break
      case "divider"
         set the rect of group tHome to tRect
         set the rect of button pName to tRect
         put pLeft + pWidth div 2 into tX
         put pTop + pHeight div 2 into tMiddle
         if sTk[pName]["way"] is "across" then
            set the rect of graphic (pName & "_mark") to tX, tMiddle - 6, tX + 1, tMiddle + 6
         else
            set the rect of graphic (pName & "_mark") to tX - 16, tMiddle - 1, tX + 16, tMiddle + 2
         end if
         break
   end switch
end tkPlace

-- Puts a label of one line beside something whose middle is pMiddle
command tkPlaceBeside pName, pLeft, pMiddle, pWidth
   -- (lkLabel's words have their middle a third of their size below where
   -- they are put)
   tkPlace pName, pLeft, pMiddle - round(the textSize of field pName of me * 0.31), pWidth, 16
end tkPlaceBeside

-- Takes a control out again, with everything it is made of
command tkTakeOut pName
   local tPart, tLocked, tNumber
   if sTk[pName]["kind"] is empty then
      exit tkTakeOut
   end if
   put the lockMessages into tLocked
   lock messages
   if pName is sTkRinged then
      put empty into sTkRinged
   end if
   if pName is sTkOver then
      tkPointAt empty
   end if
   lkHoverOn empty
   repeat for each line tPart in tkParts(pName)
      if word 1 of tPart is "group" then
         lkForget "side", the short name of tPart
      end if
      delete tPart
   end repeat
   repeat for each item tNumber in sTk[pName]["divided"]
      tkNoMore pName & "_edge" & tNumber
   end repeat
   tkNoMore pName
   set the lockMessages to tLocked
end tkTakeOut

private command tkNoMore pName
   delete variable sTk[pName]
   set the wholeMatches to true
   get lineOffset(pName, sTkNames)
   if it > 0 then
      delete line it of sTkNames
   end if
end tkNoMore

-- Everything a control is made of
private function tkParts pName
   local tParts, tNumber
   switch sTk[pName]["kind"]
      case "button"
      case "check"
      case "menu"
      case "divider"
         return the long id of group ("tk_" & pName) of me
      case "input"
         put the long id of graphic (pName & "_bg") of me & return & the long id of field (pName & "_hint") of me & return & \
               the long id of field pName of me into tParts
         if sTk[pName]["icon"] is not empty then
            put return & the long id of image (pName & "_icon") of me & return & the long id of group ("tk_" & pName & "_clear") of me after tParts
         end if
         return tParts
      case "list"
         put the long id of graphic (pName & "_bg") of me & return & the long id of field pName of me & return & \
               the long id of graphic (pName & "_thumb") of me into tParts
         repeat with tNumber = 1 to sTk[pName]["columns"]
            put return & the long id of group ("tk_" & pName & "_head" & tNumber) of me after tParts
         end repeat
         repeat for each item tNumber in sTk[pName]["divided"]
            put return & the long id of group ("tk_" & pName & "_edge" & tNumber) of me after tParts
         end repeat
         return tParts
      case "page"
         return the long id of group pName of me & return & the long id of graphic (pName & "_thumb") of me
      case "label"
         return the long id of field pName of me
      case "panel"
         return the long id of graphic pName of me
      case "notice"
         return the long id of graphic (pName & "_bg") of me & return & the long id of image (pName & "_icon") of me & return & \
               the long id of field pName of me
   end switch
   return empty
end tkParts

function tkVisible pName
   switch sTk[pName]["kind"]
      case "button"
      case "check"
      case "menu"
      case "divider"
         return the visible of group ("tk_" & pName) of me
      case "page"
         return the visible of group pName of me
      case "panel"
         return the visible of graphic pName of me
   end switch
   return there is a field pName of me and the visible of field pName of me
end tkVisible

command tkShow pName, pShown
   local tPart
   if tkVisible(pName) is (pShown is true) then
      exit tkShow
   end if
   repeat for each line tPart in tkParts(pName)
      set the visible of tPart to (pShown is true)
   end repeat
   if pShown is true then
      if sTk[pName]["kind"] is "input" then
         tkHint pName
      else if sTk[pName]["kind"] is among the items of "list,page" then
         lkScrollSync pName & "_thumb"
      end if
   end if
end tkShow

-- Whether a control can have the keyboard's focus now
function tkCanFocus pName
   if sTk[pName]["kind"] is not among the items of "button,check,menu,input,list" or not tkVisible(pName) then
      return false
   end if
   if sTk[pName]["kind"] is "input" or sTk[pName]["kind"] is "list" then
      return the traversalOn of field pName of me
   end if
   return the traversalOn of button pName of me and the enabled of button pName of me
end tkCanFocus

-- Gives a control the keyboard's focus as the Tab key does
command tkFocus pName
   put the milliseconds into sTkTabbed
   if sTk[pName]["kind"] is "input" or sTk[pName]["kind"] is "list" then
      focus on field pName of me
   else
      focus on button pName of me
   end if
end tkFocus

-- The controls that were made in a group of the window, one a line, in the
-- order in which they were made
function tkIn pGroup
   local tName, tFound
   repeat for each line tName in sTkNames
      if ("x" & sTk[tName]["group"]) is ("x" & pGroup) then
         put tName & return after tFound
      end if
   end repeat
   delete the last char of tFound
   return tFound
end tkIn

command tkEnable pName, pEnabled
   local tKind, tPart
   put sTk[pName]["kind"] into tKind
   if tKind is "input" then
      if (sTk[pName]["off"] is true) is (pEnabled is not true) then
         exit tkEnable
      end if
      put pEnabled is not true into sTk[pName]["off"]
      set the lockText of field pName of me to (pEnabled is not true)
      set the traversalOn of field pName of me to (pEnabled is true)
      repeat for each line tPart in tkParts(pName)
         if pEnabled is true then
            set the blendLevel of tPart to 0
         else
            set the blendLevel of tPart to 40
         end if
      end repeat
      exit tkEnable
   end if
   if tKind is "list" then
      if (sTk[pName]["off"] is true) is (pEnabled is not true) then
         exit tkEnable
      end if
      put pEnabled is not true into sTk[pName]["off"]
      -- (no line of it is chosen while it is off, and the same ones are
      -- when it is on again)
      if pEnabled is true then
         set the listBehavior of field pName of me to true
         tkChoose pName, sTk[pName]["lines"]
      else
         set the hilitedLines of field pName of me to empty
         set the listBehavior of field pName of me to false
      end if
      set the traversalOn of field pName of me to (pEnabled is true)
      repeat for each line tPart in tkParts(pName)
         if word 1 of tPart is "graphic" and the short name of tPart ends with "_thumb" then
            next repeat
         end if
         if pEnabled is true then
            set the blendLevel of tPart to 0
         else
            set the blendLevel of tPart to 40
         end if
      end repeat
      exit tkEnable
   end if
   if tKind is not among the items of "button,check,menu" then
      exit tkEnable
   end if
   if the enabled of button pName of me is (pEnabled is true) then
      exit tkEnable
   end if
   if tKind is "check" then
      tkCheckPictures pName, false
   end if
   set the enabled of button pName of me to (pEnabled is true)
   if pEnabled is true then
      set the blendLevel of group ("tk_" & pName) of me to 0
   else
      set the blendLevel of group ("tk_" & pName) of me to 40
      -- (a button that is disabled by the click on it is not lit any more)
      lkHoverOn empty
   end if
end tkEnable

-- Other words for a button. (Where it is wide enough for them they are in
-- its middle again; where it is not, tkPlace it anew.)
command tkSetLabel pName, pLabel
   local tObj, tRect
   put the long id of button pName of me into tObj
   if the label of tObj is pLabel then
      exit tkSetLabel
   end if
   set the label of tObj to pLabel
   put the rect of graphic (pName & "_bg") of me into tRect
   tkPlace pName, item 1 of tRect, item 2 of tRect, item 3 of tRect - item 1 of tRect, item 4 of tRect - item 2 of tRect
end tkSetLabel

-- Another icon for a button
command tkSetIcon pName, pIcon
   if sTk[pName]["icon"] is not pIcon then
      put pIcon into sTk[pName]["icon"]
      tkDrawIcon pName
   end if
end tkSetIcon

private command tkDrawIcon pName
   if sTk[pName]["icon"] is not empty then
      set the text of image (pName & "_icon") of me to oxtIDEDrawing(tkIconSvg(sTk[pName]["icon"], sTk[pName]["iconInk"]))
   end if
end tkDrawIcon

-- Which of the places in a sidebar is in front: pOn true. The Tab key goes
-- to that one alone, as in a list; the arrow keys are the window's.
command tkMark pName, pOn
   local tHome, tInk
   if sTk[pName]["on"] is (pOn is true) then
      exit tkMark
   end if
   put pOn is true into sTk[pName]["on"]
   put "tk_" & pName into tHome
   if pOn is true then
      put "255,255,255" into tInk
      put lkMix(tkAccent(), "255,255,255", 0.45) into sTk[pName]["iconInk"]
      set the lineSize of graphic (pName & "_bg") of me to 1
      set the foregroundColor of graphic (pName & "_bg") of me to lkColor("sideLine")
      lkSetLook tHome, "blend0", 0
   else
      put lkColor("sideInk") into tInk
      put tInk into sTk[pName]["iconInk"]
      set the lineSize of graphic (pName & "_bg") of me to 0
      lkSetLook tHome, "blend0", 100
   end if
   set the foregroundColor of button pName of me to tInk
   set the traversalOn of button pName of me to (pOn is true)
   tkDrawIcon pName
end tkMark

-- A small check mark at the right of a place in a sidebar: what it leads to
-- is in use
command tkTick pName, pOn
   local tObj
   if sTk[pName]["tick"] is (pOn is true) then
      exit tkTick
   end if
   put pOn is true into sTk[pName]["tick"]
   put the long id of image (pName & "_tick") of me into tObj
   if pOn is true and the text of tObj is empty then
      set the text of tObj to oxtIDEDrawing(tkIconSvg("check", lkMix(tkAccent(), "255,255,255", 0.45)))
   end if
   set the visible of tObj to (pOn is true)
end tkTick

-- The colour a swatch shows: numbers or a name, or nothing
command tkSetSwatch pName, pColour
   local tShown
   if pColour is not a color then
      -- (what somebody else kept there can be anything)
      put empty into pColour
   end if
   put pColour into tShown
   if tShown is empty then
      put lkColor("panel") into tShown
   end if
   lkSetLook "tk_" & pName, "bg1", empty
   lkSetLook "tk_" & pName, "bg0", empty
   set the backgroundColor of graphic (pName & "_bg") of me to tShown
   put pColour into sTk[pName]["colour"]
end tkSetSwatch

################################################################################
#
# What the user does
#

-- A click (revLearnKit), or Space or Return on the control with the focus
on lkAction pAction
   if pAction begins with "tkEmpty:" then
      tkEmpty char 9 to -1 of pAction
      exit lkAction
   end if
   if pAction begins with "tkSort:" then
      set the itemDelimiter to ":"
      dispatch "tkAction" to me with item 2 of pAction, "sort", item 3 of pAction
      exit lkAction
   end if
   tkDone pAction
end lkAction

-- Tells the window
private command tkDone pName
   switch sTk[pName]["kind"]
      case "check"
         if not the enabled of button pName of me then
            break
         end if
         tkDrawCheck pName
         tkOneOfFamily pName
         dispatch "tkAction" to me with pName, the hilite of button pName of me
         break
      case "menu"
         break
      case "button"
         if the enabled of button pName of me then
            dispatch "tkAction" to me with pName
         end if
         break
      default
         dispatch "tkAction" to me with pName
   end switch
end tkDone

private command tkEmpty pName
   tkSetText pName, empty
   focus on field pName of me
   dispatch "tkAction" to me with pName, empty
end tkEmpty

-- A script that sends a button mouseUp says no button of the mouse, and
-- revLearnKit takes only the first one
on mouseUp pButton
   if sTkHeld["name"] is not empty then
      tkLetGo
      exit mouseUp
   end if
   if pButton is empty and sTk[the short name of the target]["kind"] is among the items of "button,check" \
         and word 1 of the target is "button" then
      tkDone the short name of the target
      exit mouseUp
   end if
   pass mouseUp
end mouseUp

on menuPick pItem
   local tName, tLine
   if word 1 of the target is not "button" then
      pass menuPick
   end if
   put the short name of the target into tName
   if sTk[tName]["kind"] is not "menu" then
      pass menuPick
   end if
   put line pItem of sTk[tName]["items"] into tLine
   if tLine is not sTk[tName]["chosen"] then
      tkSetItems tName, sTk[tName]["items"], tLine
      dispatch "tkAction" to me with tName, tLine
   end if
end menuPick

on textChanged
   local tName
   put the short name of the target into tName
   if word 1 of the target is "field" and sTk[tName]["kind"] is "input" then
      tkHint tName
      dispatch "tkAction" to me with tName, the text of field tName of me
   end if
   pass textChanged
end textChanged

on selectionChanged
   local tName
   put the short name of the target into tName
   if word 1 of the target is "field" and sTk[tName]["kind"] is "list" then
      -- (the arrow keys scroll it too)
      tkMove
      if the text of field tName of me is empty then
         -- (they choose the first line of a list with nothing in it)
         set the hilitedLines of field tName of me to empty
      else
         put the hilitedLines of field tName of me into sTk[tName]["lines"]
         dispatch "tkAction" to me with tName, the hilitedLines of field tName of me
      end if
   end if
   pass selectionChanged
end selectionChanged

-- A double click on a line of a list, and Return with the keyboard in it,
-- are a tkAction of the list with the value "open" and the line's number
on mouseDoubleUp pButton
   local tName, tLine
   put the short name of the target into tName
   if pButton is among the items of ",1" and word 1 of the target is "button" and sTk[tName]["kind"] is "divider" then
      tkTellDivider tName, "reset"
      exit mouseDoubleUp
   end if
   if pButton is not among the items of ",1" or word 1 of the target is not "field" or sTk[tName]["kind"] is not "list" then
      pass mouseDoubleUp
   end if
   put word 2 of the clickLine into tLine
   if tLine is a number and the text of field tName of me is not empty then
      dispatch "tkAction" to me with tName, "open", tLine
   end if
end mouseDoubleUp

-- A divider is taken hold of, and let go wherever the pointer is then
on mouseDown pButton
   local tName
   put the short name of the target into tName
   if word 1 of the target is "button" and sTk[tName]["kind"] is "menu" then
      tkPullDown tName
   end if
   if pButton is not among the items of ",1" or word 1 of the target is not "button" or sTk[tName]["kind"] is not "divider" then
      pass mouseDown
   end if
   put empty into sTkHeld
   put tName into sTkHeld["name"]
   put 0 into sTkHeld["off"]
   if the mouseLoc is within the rect of button tName of me then
      if sTk[tName]["way"] is "across" then
         put the mouseH - item 1 of the loc of button tName of me into sTkHeld["off"]
      else
         put the mouseV - item 2 of the loc of button tName of me into sTkHeld["off"]
      end if
   end if
   tkPointAt tName
end mouseDown

on mouseRelease pButton
   tkLetGo
   pass mouseRelease
end mouseRelease

private command tkLetGo
   if sTkHeld["name"] is not empty then
      put empty into sTkHeld
      tkPointAt empty
   end if
end tkLetGo

private command tkTellDivider pName, pValue, pAt
   local tList
   put sTk[pName]["list"] into tList
   if tList is empty then
      dispatch "tkAction" to me with pName, pValue, pAt
   else if pValue is "reset" then
      dispatch "tkAction" to me with tList, "column", sTk[pName]["column"] & comma
   else
      -- (the first column begins where tkColumnsAt puts it)
      dispatch "tkAction" to me with tList, "column", sTk[pName]["column"] & comma & pAt - the left of field tList of me - 3
   end if
end tkTellDivider

-- The divider that the pointer is over is lit, and the pointer shows which
-- way it goes
private command tkPointAt pName
   if pName is sTkOver then
      exit tkPointAt
   end if
   if sTkOver is not empty then
      unlock cursor
      if there is a graphic (sTkOver & "_mark") of me then
         set the backgroundColor of graphic (sTkOver & "_mark") of me to tkMarkColour(sTkOver)
      end if
   end if
   put pName into sTkOver
   if pName is not empty then
      lkHoverOn empty
      lock cursor
      if sTk[pName]["way"] is "across" then
         set the cursor to 31
      else
         set the cursor to 30
      end if
      set the backgroundColor of graphic (pName & "_mark") of me to tkAccent()
   end if
end tkPointAt

on returnKey
   if not tkOpenLine() then
      pass returnKey
   end if
end returnKey

on enterKey
   if not tkOpenLine() then
      pass enterKey
   end if
end enterKey

private function tkOpenLine
   local tName
   put the short name of the target into tName
   if word 1 of the target is not "field" or sTk[tName]["kind"] is not "list" then
      return false
   end if
   if the hilitedLines of field tName of me is not empty then
      dispatch "tkAction" to me with tName, "open", item 1 of the hilitedLines of field tName of me
   end if
   return true
end tkOpenLine

-- The ring round the control that has the keyboard's focus. A click that
-- gives a button the focus needs none.
on openField
   local tName
   put the short name of the target into tName
   tkRing tName
   -- (what is in an entry field is selected when the Tab key comes to it, so
   -- that typing takes its place)
   if sTk[tName]["kind"] is "input" and sTk[tName]["lines"] is not true and the milliseconds - sTkTabbed < 400 then
      select the text of field tName of me
   end if
   pass openField
end openField

on closeField
   tkRing empty
   pass closeField
end closeField

on exitField
   tkRing empty
   pass exitField
end exitField

on focusIn
   local tName, tLines, tTabbed
   put the short name of the target into tName
   put the milliseconds - sTkTabbed < 400 into tTabbed
   -- (a button gets a ring when the Tab key brought the focus to it)
   if word 1 of the target is "field" or tTabbed then
      tkRing tName
   end if
   -- (a list that gets the focus with no line chosen chooses one, and sends
   -- nothing. By the Tab key one is the start for the arrow keys, and the
   -- window is told; by the mouse it is a line that nobody clicked.)
   if word 1 of the target is "field" and sTk[tName]["kind"] is "list" and sTk[tName]["lines"] is empty then
      put the hilitedLines of field tName of me into tLines
      if tLines is not empty then
         if tTabbed and the text of field tName of me is not empty then
            -- (the first one that is seen)
            put min(the number of lines of field tName of me, \
                  (the vScroll of field tName of me + kLineHeight - 6) div kLineHeight + 1) into tLines
            tkChoose tName, tLines
            dispatch "tkAction" to me with tName, tLines
         else
            set the hilitedLines of field tName of me to empty
         end if
      end if
   end if
   if word 1 of the target is "field" and sTk[tName]["kind"] is "list" then
      -- (of several lists this is the one that is worked in now)
      dispatch "tkFocused" to me with tName
   end if
   pass focusIn
end focusIn

on focusOut
   tkRing empty
   pass focusOut
end focusOut

private command tkRing pName
   local tOld
   if pName is sTkRinged then
      exit tkRing
   end if
   if sTkRinged is not empty then
      put sTkRinged into tOld
      put empty into sTkRinged
      tkDrawRing tOld, false
   end if
   if pName is not empty and sTk[pName]["kind"] is among the items of "button,check,menu,input,list" then
      put pName into sTkRinged
      tkDrawRing pName, true
   end if
end tkRing

private command tkDrawRing pName, pRinged
   local tBox, tLine, tHome
   if sTk[pName]["kind"] is "check" then
      if there is a button pName of me then
         tkCheckPictures pName, pRinged
      end if
      exit tkDrawRing
   end if
   if there is no graphic (pName & "_bg") of me then
      exit tkDrawRing
   end if
   put the long id of graphic (pName & "_bg") of me into tBox
   put "tk_" & pName into tHome
   if pRinged then
      set the lineSize of tBox to 2
      if sTk[pName]["style"] is among the items of "dark,primary,nav" or sTk[pName]["dark"] is true then
         put lkMix(tkAccent(), "255,255,255", 0.6) into tLine
      else
         put tkAccent() into tLine
      end if
      set the foregroundColor of tBox to tLine
      exit tkDrawRing
   end if
   switch sTk[pName]["kind"]
      case "input"
         set the lineSize of tBox to 1
         if sTk[pName]["dark"] then
            set the foregroundColor of tBox to lkColor("sideLine")
         else
            set the foregroundColor of tBox to tkEdge()
         end if
         break
      case "list"
         set the lineSize of tBox to 1
         set the foregroundColor of tBox to lkColor("line")
         break
      default
         if sTk[pName]["style"] is "nav" and sTk[pName]["on"] is true then
            set the lineSize of tBox to 1
            set the foregroundColor of tBox to lkColor("sideLine")
         else if lkLook(tHome, "line0") is empty then
            set the lineSize of tBox to 0
         else
            set the lineSize of tBox to 1
            lkApply tHome
         end if
   end switch
end tkDrawRing

################################################################################
#
# Frames, while something moves
#

-- Frames come from now until pFor milliseconds (or kMoveFor) from now
command tkMove pFor
   if pFor is empty then
      put kMoveFor into pFor
   end if
   put max(sTkMoveUntil, the milliseconds + pFor) into sTkMoveUntil
   if sTkMoving is not true then
      put true into sTkMoving
      lkStartTicking
      tkLookForRest
   end if
end tkMove

private command tkLookForRest
   if sTkRest is not empty then
      cancel sTkRest
   end if
   send "tkRest" to me in max(50, sTkMoveUntil - the milliseconds) milliseconds
   put the result into sTkRest
end tkLookForRest

on tkRest
   put empty into sTkRest
   if the mode of me is not 0 and (the milliseconds < sTkMoveUntil or the mouse is down) then
      tkLookForRest
      exit tkRest
   end if
   -- (a button of the mouse that went up where nobody was told of it)
   tkLetGo
   tkStop
end tkRest

command tkStop
   if sTkRest is not empty then
      cancel sTkRest
      put empty into sTkRest
   end if
   if sTkMoving is true then
      put false into sTkMoving
      lkStopTicking
   end if
   put 0 into sTkMoveUntil
end tkStop

-- Whether frames come now (for the tests)
function tkMoving
   return sTkMoving is true
end tkMoving

on mouseMove pX, pY
   local tName
   tkMove
   put sTkHeld["name"] into tName
   if tName is not empty then
      if sTk[tName]["way"] is "across" then
         tkTellDivider tName, "drag", pX - sTkHeld["off"]
      else
         tkTellDivider tName, "drag", pY - sTkHeld["off"]
      end if
      exit mouseMove
   end if
   put the short name of the target into tName
   if sTk[tName]["kind"] is "divider" and word 1 of the target is "button" then
      tkPointAt tName
      exit mouseMove
   end if
   tkPointAt empty
   -- (a disabled button lets the pointer through to the box under it, which
   -- is part of a lit thing)
   put lkLiveOf(the long id of the target) into tName
   if tName begins with "tk_" and there is a button (char 4 to -1 of tName) of me \
         and not the enabled of button (char 4 to -1 of tName) of me then
      lkHoverOn empty
      exit mouseMove
   end if
   pass mouseMove
end mouseMove

on mouseLeave
   -- (what was lit goes dark)
   if sTkHeld["name"] is empty then
      tkPointAt empty
   end if
   tkMove 300
   pass mouseLeave
end mouseLeave

on rawKeyDown pKey
   local tName
   put the short name of the target into tName
   if the menuButton is not empty then
      -- (a menu is open, and its keys come through its button)
      pass rawKeyDown
   end if
   if word 1 of the target is "button" and sTk[tName]["kind"] is "menu" then
      -- (Space, Return, Enter and Up; with Control and so on they are shortcuts)
      if pKey is among the items of "32,65293,65421,65362" \
            and the altKey is up and the controlKey is up and the commandKey is up then
         tkOpenMenu tName
         exit rawKeyDown
      end if
      tkPullDown tName
   end if
   if pKey is 65308 or pKey is 65309 then
      tkMove 900
   else if pKey is among the items of "65360,65361,65362,65363,65364,65365,65366,65367" then
      -- (Home, End, the arrows, Page Up and Page Down in a list)
      tkMove 300
   else if pKey is 65289 or pKey is 65056 then
      put the milliseconds into sTkTabbed
   end if
   pass rawKeyDown
end rawKeyDown

-- The Escape key closes the menu that is open, which the engine does after
-- this. With none open it is the window's: its handler "tkEscape".
on escapeKey
   if the menuButton is not empty then
      pass escapeKey
   end if
   dispatch "tkEscape" to me
   if it is not "handled" then
      pass escapeKey
   end if
end escapeKey

-- Asks something in a window of the same look, and returns the button that
-- was chosen. pSpec is as oxtIDEKitDialog has it: ["title"] of the window,
-- ["heading"], ["subheading"], ["text"], ["buttons"], one a line with the
-- default one last, ["cancel"] the one that Escape is, ["icon"] and ["tone"].
-- Where that window cannot be shown, "answer" asks the same.
function tkAsk pSpec
   local tChoice, tWords, tButtons
   if pSpec["title"] is empty then
      put the label of me into pSpec["title"]
   end if
   if oxtIDEKitDialog(pSpec, tChoice) is true then
      return tChoice
   end if
   put pSpec["heading"] into tWords
   if pSpec["subheading"] is not empty then
      put return & return & pSpec["subheading"] after tWords
   end if
   if pSpec["text"] is not empty then
      put return & return & pSpec["text"] after tWords
   end if
   put pSpec["buttons"] into tButtons
   switch the number of lines of tButtons
      case 0
      case 1
         answer information tWords with (line 1 of tButtons) titled pSpec["title"]
         break
      case 2
         answer question tWords with (line 1 of tButtons) or (line 2 of tButtons) titled pSpec["title"]
         break
      default
         answer question tWords with (line 1 of tButtons) or (line 2 of tButtons) or (line 3 of tButtons) titled pSpec["title"]
   end switch
   return it
end tkAsk

-- Puts each list's thumb where the list is
command tkScrollSync
   local tName, tSaved
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   repeat for each line tName in sTkNames
      if sTk[tName]["kind"] is among the items of "list,page" then
         lkScrollSync tName & "_thumb"
      end if
   end repeat
   if tSaved is not empty and there is a stack tSaved then
      set the defaultStack to tSaved
   end if
end tkScrollSync
