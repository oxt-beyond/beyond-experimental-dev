-- The IDE tour's added steps: what no step of ui-tour.livecodescript and
-- none of the everyday tasks photographs. The menus of the menu bar and of
-- the Script Editor, open, and the right-click menus; the Script Editor's
-- panes and small dialogs; the Message Box's other pages; the windows
-- Preferences, the standalone builder, the Menu Builder and the others
-- open; every section of the Property Inspector for each kind of object;
-- the answer and ask dialogs in their other forms; the engine's own file,
-- colour and print dialogs and the system's; the questions the IDE asks;
-- and the IDE with its tools put away.
--
-- tools/ci/ui_tour_more.py runs them, by hand (no build does): it puts
-- this file after the tour's own handlers, which these steps use
-- (tourShotStack, tourWait, tourSample, ...), and the names below in place
-- of the tour's kSteps. This file alone is not a script.
--
-- The pictures' names begin with g and a number, a group of steps each,
-- so none is a name of the tour's: g01 the menu bar's menus, g02 the
-- right-click menus, g03 to g05 the Script Editor, g06 the Message Box,
-- g07 Preferences, g08 the standalone builder, g09 small windows, g10 the
-- Tools palette, g11 the Inspector, g12 answer and ask, g13 the engine's
-- own dialogs, g14 the system's, g15 plugins and questions, g16 the tools
-- put away, g17 what was left, g18 the xTalk Assistant's menus.
constant kMoreSteps = "more-menu-file,more-menu-edit,more-menu-tools,more-menu-object,more-menu-text,more-menu-development,more-menu-view,more-menu-window,more-menu-help,more-submenu-import-stack,more-submenu-import-control,more-submenu-new-control,more-submenu-new-widget,more-submenu-plugins,more-submenu-ide-color,more-menu-window-two,more-menu-object-selected,more-menu-text-selected,more-context-card,more-context-push,more-context-text,more-context-list,more-context-box,more-context-scroll,more-context-image,more-context-group,more-context-polygon,more-context-widget,more-context-several,more-se-menu-file,more-se-menu-edit,more-se-menu-debug,more-se-menu-handler,more-se-menu-window,more-se-menu-help,more-se-context,more-se-gutter,more-se-tab-menu,more-se-pane-errors,more-se-pane-variables,more-se-pane-breakpoints,more-se-goto,more-se-entry,more-se-breakpoint,more-se-watch,more-se-unapplied,more-se-modified,more-se-ambiguity,more-se-clear-breakpoints,more-mb-multiple-lines,more-mb-global-properties,more-mb-global-variables,more-mb-pending-messages,more-mb-front-scripts,more-mb-back-scripts,more-mb-stacks-in-use,more-mb-add-library,more-prefs-colours,more-recent-gallery,more-standalone-progress,more-standalone-inclusion,more-standalone-error,more-menu-builder-new,more-menu-builder-edit,more-suppress,more-plugin-settings,more-rotate,more-rulers,more-backdrop,more-saving,more-snippet,more-image-library,more-tools-options,more-tools-paint,more-tools-brush,more-inspector-stack,more-inspector-card,more-inspector-field,more-inspector-graphic,more-inspector-scrollbar,more-inspector-option-menu,more-inspector-image,more-inspector-group,more-inspector-slider,more-inspector-combo-box,more-inspector-polygon,more-inspector-w-browser,more-inspector-w-calendar,more-inspector-w-clock,more-inspector-w-headerbar,more-inspector-w-linegraph,more-inspector-w-piechart,more-inspector-w-segmented,more-inspector-w-spinner,more-inspector-w-svgdrawing,more-inspector-w-svgpath,more-inspector-w-switchbutton,more-inspector-w-treeview,more-inspector-data-grid,more-inspector-data-grid-form,more-answer-plain,more-answer-information,more-answer-question,more-answer-error,more-answer-program,more-answer-long,more-answer-many,more-answer-titled,more-ask-password,more-ask-plain,more-ask-long,more-own-file,more-own-colour,more-own-print,more-own-page,more-plugin-dictionary,more-plugin-report,more-mcp-bridge,more-caution,more-caution-classic,more-splash,more-se-completions,more-se-variables,more-magnify,more-assistant-menus,more-suspend,more-system-open,more-system-open-several,more-system-save,more-system-folder,more-system-colour,more-system-printer,more-system-page-setup"

-- a second stack of the tour's, with the kinds of objects the sample has
-- not; one with a data grid; and one whose button stops in the debugger
constant kMoreObjects = "OXT Tour Objects"
constant kMoreGrid = "OXT Tour Grid"
constant kMoreStops = "OXT Tour Stops"

local sMoreHand, sMoreDone, sMoreFile, sMoreTimer, sMoreClose, sMoreWant, sMoreVisual, sMoreScale, sMoreBusy

-- Before each step (ui_tour_more.py puts it in tourRun): the same state,
-- whatever the steps before it did, so that a picture is the same in a run
-- of all of them and in one of a few. The steps' stacks are gone, and a step
-- makes the one it wants anew: some steps change them, and a stack that was
-- closed has lost the chosen line of its list. The tour's own is closed,
-- not hidden: the IDE shows the top stack each time its menu bar gets the
-- keyboard, and that one's empty window was under the menus. A script editor
-- that a failed step left open is closed too. The mouse is in the screen's
-- corner, the pointer tool is chosen, a caret stays shown for a minute
-- instead of blinking, and no tooltip opens where the mouse rests
command moreStart pStep
   local tStack
   if sMoreScale is empty then
      put the screenPixelScale into sMoreScale
      tourRecord "INFO the screen has" && sMoreScale && "pixels to a point"
   end if
   if not (pStep begins with "more-") then
      -- (a step of the tour's own, which runs as it does there. One of them
      -- takes the sample stack from the steps before it, which have run in
      -- another session of the IDE when a step has ended that one)
      if pStep is "standalone-settings" then get tourSampleStack()
      exit moreStart
   end if
   moreCloseEditor tourStackNamed("revNewScriptEditor")
   moreClose "oxt_ui_tour" & return & kSample & return & kMoreObjects & return & kMoreGrid & return & kMoreStops
   lock messages
   repeat for each item tStack in (kSample & comma & kMoreObjects & comma & kMoreGrid)
      if there is a stack tStack then delete stack tStack
   end repeat
   unlock messages
   choose pointer tool
   set the blinkRate to 65535
   set the toolTipDelay to 0
   tourMoveMouse (item 3 of the screenRect - 5) & "," & (item 4 of the screenRect - 5)
   tourWait 200
end moreStart

----------------------------------------------------------------
-- The hand: a menu or a dialog of the system's holds the engine while it
-- is open, so ui_tour_more.py, beside the IDE, opens it, takes its picture
-- and closes it (its class Hand, which says what each act does). The acts
-- go to it in a file, a line an act, and it answers in two: .ready, when
-- it has looked at the screen and what it waits for may open, and .done

command moreHand pActs
   local tFolder, tActs, tScale
   moreGoesOn
   put sOut & "/../hand" into tFolder
   if there is not a folder tFolder then create folder tFolder
   if the platform is "Linux" then put "display" && $DISPLAY && $XAUTHORITY & return into tActs
   put 1 into tScale
   if the platform is not "MacOS" then put the screenPixelScale into tScale
   put "scale" && tScale & return & pActs & return after tActs
   add 1 to sMoreHand
   put textEncode(tActs, "UTF-8") into URL ("binfile:" & tFolder & slash & sMoreHand & ".part")
   rename file (tFolder & slash & sMoreHand & ".part") to (tFolder & slash & sMoreHand & ".acts")
end moreHand

command moreHandReady
   local tFile
   put sOut & "/../hand/" & sMoreHand into tFile
   repeat 150 times
      if there is a file (tFile & ".ready") then exit moreHandReady
      if there is a file (tFile & ".done") then moreHandDone
      tourWait 100
   end repeat
   throw "the hand did not look at the screen in 15 s"
end moreHandReady

-- What the hand says of the acts once they are done: until then it waits,
-- with the events they make handled. An act has a limit of its own: the one
-- here, 100 seconds, is for a hand that says nothing any more. (A menu and
-- its submenu can take a slow Mac with a large screen longer than the 20
-- seconds of the tour's watchdog, and it is not stuck: moreGoesOn)
function moreHandSaid
   local tFile, tTenth, tStart
   put sOut & "/../hand/" & sMoreHand & ".done" into tFile
   put 0 into sMoreBusy
   repeat with tTenth = 1 to 1000
      if there is a file tFile then exit repeat
      if tTenth mod 100 is 0 then moreGoesOn
      put the milliseconds into tStart
      tourWait 100
      put max(sMoreBusy, the milliseconds - tStart - 100) into sMoreBusy
   end repeat
   if there is not a file tFile then throw "the hand was not done in 100 s"
   return textDecode(URL ("binfile:" & tFile), "UTF-8")
end moreHandSaid

-- Waits for the acts to be done; an act that failed is the step's error
command moreHandDone
   local tSaid, tLine, tFailed
   put moreHandSaid() into tSaid
   repeat for each line tLine in tSaid
      switch word 1 of tLine
         case "took"
            add 1 to sCount
            tourRecord "SHOT" && word 2 of tLine & ".png" && word 3 of tLine
            break
         case "said"
            tourRecord "INFO the hand:" && word 2 to -1 of tLine
            break
         case "failed"
            put word 2 to -1 of tLine into tFailed
            break
      end switch
   end repeat
   if tFailed is not empty then
      moreWhatHolds
      throw tFailed
   end if
   tourWait 200
end moreHandDone

-- What the IDE was about when something the hand did had no effect: a press
-- goes to a menu that is still open, a window in front takes it, or a
-- handler runs for seconds and the IDE takes no event until it is done
command moreWhatHolds
   local tStart, tStack, tMessage
   put the milliseconds into tStart
   wait 0 milliseconds with messages
   tourRecord "INFO nothing came of it: at most" && sMoreBusy && "ms without an event taken, now" && the milliseconds - tStart && \
         "ms; the tool is the" && the tool & ", the mouse is at" && the screenMouseLoc && "over" && word 1 to 3 of the mouseStack
   repeat for each line tStack in the openStacks
      if there is a stack tStack then tourRecord "INFO    open:" && tStack & ", mode" && the mode of stack tStack & ", shown" && \
            the visible of stack tStack & ", at" && the rect of stack tStack
   end repeat
   repeat for each line tMessage in the pendingMessages
      tourRecord "INFO    to come in" && round(1000 * (item 2 of tMessage - the long seconds)) && "ms:" && item 3 of tMessage && \
            "to" && item 4 to -1 of tMessage
   end repeat
end moreWhatHolds

-- A step that goes on is not stuck: the tour's watchdog, which after 20
-- seconds takes a picture of the screen and closes any dialog the step
-- waits on, counts from here again (a kind of object with many sections in
-- the Inspector takes longer than that on a busy computer)
command moreGoesOn
   if sStep is empty then exit moreGoesOn
   cancel sWatchdog
   send "tourWatchdog" && quote & sStep & quote to me in 20 seconds
   put the result into sWatchdog
end moreGoesOn

-- On the Mac the IDE must be the program in front for its menus to be in
-- the menu bar and for its dialogs to open in front, and on Windows for the
-- keyboard to be its own: Escape closes no menu that opened without it
function moreInFront
   if the platform is among the items of "MacOS,Win32" then return "front" && the processID & return
   return empty
end moreInFront

-- The point pX,pY of the card of the stack pStack, on the screen. (On the
-- Mac the card of a window with menus is scrolled up by their height)
function moreOnScreen pStack, pX, pY
   return (the left of stack pStack + pX) & "," & (the top of stack pStack + pY - the vScroll of stack pStack)
end moreOnScreen

-- Opens a menu with a press of the system's mouse at the point pPoint of
-- the screen, takes its picture as pFile and closes it. pRight true: with
-- the right button. pOnto, a point: with the submenu of the item there.
-- pBeside, a point: it is closed with a press there and not with Escape,
-- which a window's own script may take for its own (up to 0.2.10 the
-- Settings of the xTalk Assistant closed with their menu). pLeast: the size
-- it has at least, as 60x20, when that is less than any menu's (60x36).
-- (As a person does it: the mouse comes onto the menu's name first, for
-- which the IDE builds its menus, and presses a moment later. What the
-- mouse's coming changes is not of the menu: the look is after it)
command moreMenuAt pPoint, pFile, pRight, pOnto, pBeside, pLeast
   local tActs, tX, tY
   put item 1 of pPoint into tX
   put item 2 of pPoint into tY
   tourUnlockScreen pFile
   put moreInFront() & "move" && tX - 6 & "," & tY & return & "move" && tX - 3 & "," & tY & return & \
         "wait 500" & return & "look" & return into tActs
   if pRight is true then
      put "rightpress" && tX & "," & tY & return after tActs
   else
      put "press" && tX & "," & tY & return after tActs
   end if
   put word 1 to 3 of ("opened 5000" && pLeast) & return after tActs
   if pOnto is not empty then put "onto" && pOnto & return after tActs
   put "take" && pFile & return after tActs
   if pBeside is empty then
      put "away" after tActs
   else
      put "press" && pBeside & return & "wait 300" after tActs
   end if
   moreHand tActs
   moreHandDone
end moreMenuAt

-- The same for a menu of the Mac's menu bar, by its name, and an item's
-- submenu by the item's
command moreMacMenu pMenu, pFile, pItem
   local tActs
   tourUnlockScreen pFile
   put moreInFront() & "look" & return & "menu" && the processID && pMenu & return & "opened 5000" & return into tActs
   if pItem is not empty then put "item" && the processID && pMenu & slash & pItem & return after tActs
   put "take" && pFile & return & "away" after tActs
   moreHand tActs
   moreHandDone
end moreMacMenu

----------------------------------------------------------------
-- Windows of the IDE's own: the engine takes their pictures, as the tour's

-- The next modal dialog is photographed as pFile and closed, pMilliseconds
-- from now: called before the handler that opens it. pClose: a line of
-- script to run before its stack is closed
command moreModalNext pFile, pMilliseconds, pClose
   put pFile into sMoreFile
   put empty into sMoreDone
   put pClose into sMoreClose
   send "moreModalGrab" to me in pMilliseconds milliseconds
   put the result into sMoreTimer
end moreModalNext

on moreModalGrab
   local tStack, tTop, tError
   repeat for each line tStack in the openStacks
      if there is a stack tStack and the mode of stack tStack is among the items of "5,6" and the visible of stack tStack then
         put tStack into tTop
         exit repeat
      end if
   end repeat
   -- (a window that is not modal, when a step names it)
   if tTop is empty and sMoreWant is not empty and there is a stack sMoreWant and the mode of stack sMoreWant is not 0 then put sMoreWant into tTop
   try
      if tTop is empty then
         tourRecord "INFO" && sMoreFile && "no modal dialog is open:" && tourJoin(the openStacks)
         tourShotScreen sMoreFile
      else
         moreShotStack tTop, sMoreFile
      end if
   catch tError
      tourRecord "INFO" && sMoreFile && "FAILED" && tourJoin(tError)
   end try
   try
      if sMoreClose is not empty then do sMoreClose
      if tTop is not empty and the mode of stack tTop is not 0 then close stack tTop
   catch tError
      tourRecord "INFO" && sMoreFile && "closing:" && tourJoin(tError)
   end try
   put "done" into sMoreDone
end moreModalGrab

command moreModalEnd
   if sMoreDone is empty then
      cancel sMoreTimer
      throw "nothing modal opened for" && sMoreFile
   end if
   tourWait 300
end moreModalEnd

command moreWaitDone pMilliseconds
   repeat (pMilliseconds div 100) times
      if sMoreDone is not empty then exit repeat
      tourWait 100
   end repeat
   if sMoreDone is empty then throw sMoreFile && "was not taken in" && pMilliseconds && "ms"
   tourWait 300
end moreWaitDone

-- Puts the window of the stack pStack in front of the others, and gives it
-- the keyboard unless it is a palette: on the screen of a Linux run there
-- is no window manager to do it, and whether a dialog has the keyboard (its
-- first control shows it) would depend on the windows closed before it
command moreRaise pStack
   local tDo
   if the platform is not "Linux" then exit moreRaise
   put "xdotool windowraise" && the windowId of stack pStack into tDo
   if the mode of stack pStack is among the items of "1,2,3,5" then put " windowfocus" && the windowId of stack pStack after tDo
   get shell(tDo)
   tourWait 250
end moreRaise

-- Photographs the stack pStack as pFile, in front (with no window manager
-- the order of the windows on the screen need not be the engine's: one an
-- earlier step left open can cover it)
command moreShotStack pStack, pFile
   moreRaise pStack
   tourShotStack pStack, pFile
end moreShotStack

-- The same once pStack is open, and then closes it
command moreShotAndClose pStack, pFile
   local tError
   if not tourWaitOpen(pStack, 4000) then throw pStack && "did not open"
   tourWait 600
   try
      moreShotStack pStack, pFile
   catch tError
   end try
   if there is a stack pStack and the mode of stack pStack is not 0 then close stack pStack
   if tError is not empty then throw tError
end moreShotAndClose

-- Closes the stacks pStacks that are open, whatever their scripts say
command moreClose pStacks
   local tStack, tError
   lock messages
   repeat for each line tStack in pStacks
      try
         if there is a stack tStack and the mode of stack tStack is not 0 then close stack tStack
      catch tError
         tourRecord "INFO" && tStack && "not closed:" && tourJoin(tError)
      end try
   end repeat
   unlock messages
end moreClose

-- The IDE's window whose name begins with pName, pMilliseconds after it was
-- asked for. On a busy computer one has opened later than the tour gives it:
-- it is waited for, and then has as long again to be complete
function moreWindow pName, pMilliseconds
   local tTry, tStack
   repeat with tTry = 1 to 6
      tourWait pMilliseconds
      put tourStackNamed(pName) into tStack
      if tStack is not empty then exit repeat
   end repeat
   if tTry > 1 and tStack is not empty then tourWait pMilliseconds
   return tStack
end moreWindow

-- The stacks open now that were not in pBefore, shown, the frontmost first
function moreOpened pBefore
   local tStack, tNew
   repeat for each line tStack in the openStacks
      if tStack is among the lines of pBefore then next repeat
      if there is a stack tStack and the visible of stack tStack then put tStack & return after tNew
   end repeat
   return line 1 to -1 of tNew
end moreOpened

----------------------------------------------------------------
-- The words of a window: the room they need, and the room they have

-- With each picture (ui_tour_more.py puts it in the tour's tourShotRect):
-- a line in words.txt for each button and field with words in the picture's
-- window, for ui_tour_words.py, which says which of them do not fit, lie
-- over others or can hardly be read. The window is the one the picture is
-- as large as, which the tour has put in front, or the first that takes up
-- most of it: a picture of the whole screen has none. What is before that
-- one, a palette or a menu's window, may cover some of its words, and on the
-- Mac the card of a window with menus is scrolled up by their height. A step
-- does not fail for what is not measured
command moreWords pRect, pFile
   local tStack, tIn, tBoth, tOf, tFront, tLines, tError, i
   if pFile begins with "zz-" then exit moreWords
   try
      repeat for each line tStack in the openStacks
         if there is not a stack tStack or tStack is "oxt_ui_tour" then next repeat
         if the mode of stack tStack is 0 or not the visible of stack tStack then next repeat
         put the effective rect of stack tStack into tIn
         put moreArea(moreMeet(tIn, pRect)) into tBoth
         if tBoth >= 0.97 * (moreArea(tIn) + moreArea(pRect) - tBoth) then
            put tStack into tOf
            put empty into tFront
            exit repeat
         end if
         if tBoth is 0 or tOf is not empty then next repeat
         if tBoth >= 0.8 * moreArea(pRect) then
            put tStack into tOf
         else
            put tIn & space after tFront
         end if
      end repeat
      if tOf is empty then exit moreWords
      put "PICTURE" & tab & pFile & tab & pRect & tab & the rect of stack tOf & tab & the vScroll of stack tOf & \
            tab & word 1 to -1 of tFront & return into tLines
      repeat with i = 1 to min(1500, the number of controls of this card of stack tOf)
         try
            put moreWordsOf(the long id of control i of this card of stack tOf) after tLines
         catch tError
            put "ERROR" & tab & tourJoin(tError) & return after tLines
         end try
      end repeat
      put textEncode(tLines, "UTF-8") after URL ("binfile:" & sOut & "/../words.txt")
   catch tError
      tourRecord "INFO the words of" && pFile & ":" && tourJoin(tError)
   end try
end moreWords

-- The line of the control pControl (a long id), or empty when it shows no
-- words: its kind, the part of it that shows (the groups it is in can cut
-- it off), all of it, the width and the height its words need, where they
-- are drawn (a field knows), how it is drawn, its name, and the words
function moreWordsOf pControl
   local tKind, tShows, tOwner, tText, tLine, tSize, tWidth, tHeight, tWhere, tHow, tKey
   put word 1 of pControl into tKind
   if tKind is not among the items of "button,field" then return empty
   if not the effective visible of pControl then return empty
   put the rect of pControl into tShows
   put word 5 to -1 of pControl into tOwner
   repeat while word 1 of tOwner is "group"
      put moreMeet(tShows, the rect of tOwner) into tShows
      put word 5 to -1 of tOwner into tOwner
   end repeat
   if moreArea(tShows) is 0 then return empty
   if tKind is "button" then
      if not the showName of pControl then return empty
      put the label of pControl into tText
      -- (a button without a label shows its name, if it has one; a combo box
      -- shows neither)
      if tText is empty and the menuMode of pControl is not "comboBox" then put the short name of pControl into tText
      if tText is empty or tText begins with "button id " then return empty
      put 0 into tWidth
      put 0 into tHeight
      repeat for each line tLine in tText
         put measureText(tLine, pControl, "size") into tSize
         put max(tWidth, item 1 of tSize) into tWidth
         add item 2 of tSize to tHeight
      end repeat
      put "icon=" & (the showIcon of pControl and the icon of pControl is not empty and the icon of pControl is not 0) into tHow
      repeat for each item tKey in "style,menuMode,textAlign,margins,opaque,disabled"
         put ";" & tKey & "=" & the tKey of pControl after tHow
      end repeat
   else
      put the text of pControl into tText
      -- (a script of thousands of lines is not measured for this)
      if tText is empty or the number of lines of tText > 300 then return empty
      put the formattedWidth of pControl into tWidth
      put the formattedHeight of pControl into tHeight
      put the formattedRect of line 1 to -1 of pControl into tWhere
      repeat for each item tKey in "textAlign,dontWrap,vScrollbar,hScrollbar,scroll,opaque,disabled"
         put ";" & tKey & "=" & the tKey of pControl after tHow
      end repeat
      delete char 1 of tHow
   end if
   replace tab with space in tText
   return tKind & tab & tShows & tab & the rect of pControl & tab & tWidth & tab & tHeight & tab & tWhere & tab & tHow & tab & \
         the short name of pControl & tab & char 1 to 160 of tourJoin(tText) & return
end moreWordsOf

-- The part that two rectangles share, one of no size when they do not meet
function moreMeet pOne, pOther
   return max(item 1 of pOne, item 1 of pOther) & "," & max(item 2 of pOne, item 2 of pOther) & "," & \
         min(item 3 of pOne, item 3 of pOther) & "," & min(item 4 of pOne, item 4 of pOther)
end moreMeet

function moreArea pRect
   return max(0, item 3 of pRect - item 1 of pRect) * max(0, item 4 of pRect - item 2 of pRect)
end moreArea

----------------------------------------------------------------
-- g01: the menu bar's menus

-- the menu pMenu of the menu bar, open; with pItem, its item that begins
-- so and that item's submenu. A stack is open, as a person has one: with
-- none, most of the items are off
command moreMenubar pMenu, pFile, pItem
   local tButton, tOnto
   if there is not a stack kSample then
      get tourSampleStack()
      go stack kSample
      tourWait 500
   end if
   if the platform is "MacOS" then
      moreMacMenu pMenu, pFile, pItem
      exit moreMenubar
   end if
   -- (the IDE writes the menus as the mouse comes onto the menu bar, and
   -- after another step it can be there already)
   tourMouseAway
   if pItem is not empty then put moreItemPoint(pMenu, pItem) into tOnto
   put the long id of button pMenu of group "revMenuBar" of stack "revMenuBar" into tButton
   moreMenuAt moreOnScreen("revMenuBar", item 1 of the loc of tButton, item 2 of the loc of tButton), pFile, false, tOnto
end moreMenubar

-- The point of the screen on the item pItem of the menu bar's menu pMenu
-- once it is open. The engine draws these menus, on Linux 21 points an
-- item and 6 a line between (as the pictures show), in a browser 22 and 6,
-- and on Windows (OXTButton::makemenu) the text's height and 6, and 10 a
-- line between. A wrong point opens no submenu, and the step fails
function moreItemPoint pMenu, pItem
   local tButton, tLine, tY, tRow, tBetween
   put the long id of button pMenu of group "revMenuBar" of stack "revMenuBar" into tButton
   -- (the IDE writes the menu's items as the mouse is pressed on it)
   dispatch "mouseDown" to tButton with 1
   tourWait 800
   switch the platform
      case "Win32"
         put round(the effective textHeight of tButton) + 6 into tRow
         put 10 into tBetween
         break
      case "HTML5"
         put 22 into tRow
         put 6 into tBetween
         break
      default
         put 21 into tRow
         put 6 into tBetween
   end switch
   put the top of stack "revMenuBar" + the bottom of tButton + 3 into tY
   repeat for each line tLine in the text of tButton
      if tab is in char 1 to 6 of tLine then next repeat
      replace "&" with empty in tLine
      if char 1 of tLine is "(" then delete char 1 of tLine
      if tLine begins with pItem then
         return (the left of stack "revMenuBar" + the left of tButton + 60) & "," & (tY + tRow div 2)
      end if
      if tLine is "-" then
         add tBetween to tY
      else
         add tRow to tY
      end if
   end repeat
   throw "no item" && pItem && "in the menu" && pMenu
end moreItemPoint

on tour_more_menu_file
   moreMenubar "File", "g01-menu-file"
end tour_more_menu_file

on tour_more_menu_edit
   moreMenubar "Edit", "g01-menu-edit"
end tour_more_menu_edit

on tour_more_menu_tools
   moreMenubar "Tools", "g01-menu-tools"
end tour_more_menu_tools

on tour_more_menu_object
   moreMenubar "Object", "g01-menu-object"
end tour_more_menu_object

on tour_more_menu_text
   moreMenubar "Text", "g01-menu-text"
end tour_more_menu_text

on tour_more_menu_development
   moreMenubar "Development", "g01-menu-development"
end tour_more_menu_development

on tour_more_menu_view
   moreMenubar "View", "g01-menu-view"
end tour_more_menu_view

on tour_more_menu_window
   moreMenubar "Window", "g01-menu-window"
end tour_more_menu_window

on tour_more_menu_help
   moreMenubar "Help", "g01-menu-help"
end tour_more_menu_help

on tour_more_submenu_import_stack
   moreMenubar "File", "g01-submenu-file-import-stack", "Import Stack"
end tour_more_submenu_import_stack

on tour_more_submenu_import_control
   moreMenubar "File", "g01-submenu-file-import-control", "Import As Control"
end tour_more_submenu_import_control

on tour_more_submenu_new_control
   moreMenubar "Object", "g01-submenu-object-new-control", "New Control"
end tour_more_submenu_new_control

on tour_more_submenu_new_widget
   moreMenubar "Object", "g01-submenu-object-new-widget", "New Widget"
end tour_more_submenu_new_widget

on tour_more_submenu_plugins
   moreMenubar "Development", "g01-submenu-development-plugins", "Plugins"
end tour_more_submenu_plugins

on tour_more_submenu_ide_color
   moreMenubar "View", "g01-submenu-view-ide-color", "IDE Color"
end tour_more_submenu_ide_color

-- the Window menu with two of the user's stacks open
on tour_more_menu_window_two
   get tourSampleStack()
   go stack kSample
   get moreObjects()
   go stack kMoreObjects
   tourWait 500
   moreMenubar "Window", "g01-menu-window-two-stacks"
end tour_more_menu_window_two

on tour_more_menu_object_selected
   moreSelectTwo
   moreMenubar "Object", "g01-menu-object-selected"
   select empty
end tour_more_menu_object_selected

on tour_more_menu_text_selected
   moreSelectTwo
   moreMenubar "Text", "g01-menu-text-selected"
   select empty
end tour_more_menu_text_selected

command moreSelectTwo
   get tourSampleStack()
   go stack kSample
   choose pointer tool
   select button "Push" of card 1 of stack kSample and button "Default" of card 1 of stack kSample
   tourWait 500
end moreSelectTwo

----------------------------------------------------------------
-- g02: the right-click menus

-- The right-click menu of pTargets (long ids) at the point pX,pY of the
-- stack pStack's card, opened as the IDE opens it for a right click. (A
-- press of the system's right button opens it too, but the IDE's handler
-- of the press ends with exit to top, which ended the tour's handlers
-- under it. It opens where the mouse is, whatever it is of: a menu there
-- is no room for below the mouse is moved up on Windows and Linux, but the
-- Mac cuts it off and scrolls it, so there the mouse is high enough)
command moreContextAt pStack, pX, pY, pFile, pTargets
   local tPoint
   tourUnlockScreen pFile
   put moreOnScreen(pStack, pX, pY) into tPoint
   if the platform is "MacOS" then put min(item 2 of tPoint, item 4 of the working screenRect - 440) into item 2 of tPoint
   tourMoveMouse tPoint
   tourWait 300
   moreHand moreInFront() & "look" & return & "ready" & return & "opened 6000" & return & "take" && pFile & return & "away"
   moreHandReady
   dispatch "revMenubarPopupContextualMenu" to stack "revMenuBar" with pTargets
   moreHandDone
end moreContextAt

-- of the sample's control pName
command moreContextOn pName, pFile
   local tObject, tLoc
   put tourSample(pName) into tObject
   go stack kSample
   choose pointer tool
   select empty
   tourWait 300
   put the loc of tObject into tLoc
   select tObject
   tourWait 200
   moreContextAt kSample, item 1 of tLoc, item 2 of tLoc, pFile, tObject
end moreContextOn

-- of the control pObject ("image 1") of the stack with the other kinds
command moreContextObject pObject, pFile
   local tObject, tLoc
   put moreObject(pObject) into tObject
   go stack kMoreObjects
   choose pointer tool
   select empty
   tourWait 300
   put the loc of tObject into tLoc
   select tObject
   tourWait 200
   moreContextAt kMoreObjects, item 1 of tLoc, item 2 of tLoc, pFile, the selObj
end moreContextObject

on tour_more_context_card
   get tourSampleStack()
   go stack kSample
   choose pointer tool
   select empty
   moreContextAt kSample, 470, 360, "g02-context-card", the long id of card 1 of stack kSample
end tour_more_context_card

on tour_more_context_push
   moreContextOn "Push", "g02-context-push"
end tour_more_context_push

on tour_more_context_text
   moreContextOn "Text", "g02-context-text"
end tour_more_context_text

on tour_more_context_list
   moreContextOn "List", "g02-context-list"
end tour_more_context_list

on tour_more_context_box
   moreContextOn "Box", "g02-context-box"
end tour_more_context_box

on tour_more_context_scroll
   moreContextOn "Scroll", "g02-context-scroll"
end tour_more_context_scroll

on tour_more_context_image
   moreContextObject "image" && quote & "Image" & quote, "g02-context-image"
end tour_more_context_image

on tour_more_context_group
   -- (without the clock beside it, whose face is another one by night)
   get moreObject("widget" && quote & "w-clock" & quote)
   hide it
   moreContextObject "group" && quote & "Group" & quote, "g02-context-group"
end tour_more_context_group

on tour_more_context_polygon
   moreContextObject "graphic" && quote & "Polygon" & quote, "g02-context-polygon"
end tour_more_context_polygon

on tour_more_context_widget
   moreContextObject "widget" && quote & "w-piechart" & quote, "g02-context-widget"
end tour_more_context_widget

on tour_more_context_several
   get tourSampleStack()
   go stack kSample
   choose pointer tool
   select button "Push" of card 1 of stack kSample and button "Default" of card 1 of stack kSample and button "Off" of card 1 of stack kSample
   tourWait 300
   moreContextAt kSample, 80, 33, "g02-context-several", the selObj
   select empty
end tour_more_context_several

-- The long id of the control pObject ("image 1") of the stack with the
-- kinds of objects the sample has not
function moreObject pObject
   get moreObjects()
   return value("the long id of" && pObject && "of card 1 of stack" && quote & kMoreObjects & quote)
end moreObject

function moreObjects
   local tDefault, tKind, tX, tY, tError
   if there is a stack kMoreObjects then return the long id of stack kMoreObjects
   put the defaultStack into tDefault
   lock screen
   lock messages
   create stack kMoreObjects
   set the rect of it to "240,160,900,620"
   set the defaultStack to kMoreObjects
   create image "Image"
   set the rect of it to "20,20,84,84"
   set the text of it to morePicture()
   set the lockLoc of it to true
   create button "In group 1"
   set the rect of it to "110,20,210,44"
   create button "In group 2"
   set the rect of it to "110,54,210,78"
   select button "In group 1" of card 1 and button "In group 2" of card 1
   group
   set the name of it to "Group"
   select empty
   create graphic "Polygon"
   set the style of it to "polygon"
   set the points of it to "240,80" & return & "270,20" & return & "300,80" & return & "240,80"
   set the opaque of it to true
   create scrollbar "Slider"
   set the style of it to "scale"
   set the rect of it to "320,20,460,60"
   create button "Combo"
   set the style of it to "menu"
   set the menuMode of it to "comboBox"
   set the text of it to "One" & return & "Two"
   set the rect of it to "480,20,620,44"
   create button "Pulldown"
   set the style of it to "menu"
   set the menuMode of it to "pulldown"
   set the text of it to "One" & return & "Two"
   set the rect of it to "480,54,620,78"
   put 20 into tX
   put 110 into tY
   unlock messages
   repeat for each item tKind in "com.livecode.widget.browser,com.livecode.widget.calendar,com.livecode.widget.clock,com.livecode.widget.headerbar,com.livecode.widget.linegraph,com.livecode.widget.navbar,com.livecode.widget.piechart,com.livecode.widget.segmented,com.livecode.widget.spinner,org.openxtalk.widget.svgdrawing,com.livecode.widget.svgpath,com.livecode.widget.switchbutton,com.livecode.widget.treeview"
      try
         create widget (moreWidgetName(tKind)) as tKind
         set the rect of widget (moreWidgetName(tKind)) of card 1 of stack kMoreObjects to tX, tY, tX + 140, tY + 90
         add 155 to tX
         if tX > 520 then
            put 20 into tX
            add 100 to tY
         end if
      catch tError
         tourRecord "INFO" && tKind && "not made:" && tourJoin(tError)
      end try
   end repeat
   unlock screen
   set the defaultStack to tDefault
   return the long id of stack kMoreObjects
end moreObjects

-- "com.livecode.widget.clock": "w-clock"
function moreWidgetName pKind
   set the itemDelimiter to "."
   return "w-" & the last item of pKind
end moreWidgetName

-- a small picture (PNG), of the screen's corner
function morePicture
   local tFile
   put sOut & "/../picture.png" into tFile
   export snapshot from rect "0,0,64,64" to file tFile as PNG
   return URL ("binfile:" & tFile)
end morePicture

----------------------------------------------------------------
-- g03 to g05: the Script Editor

command moreScriptEditor @rSE
   choose pointer tool
   moreEditScript tourSample("Push"), rSE
end moreScriptEditor

-- The Script Editor's window with the script of pObject, a long id. Opening
-- it leaves the screen locked until no handler runs, which is when the tour
-- is over (tourUnlockScreen). Meanwhile a window that is moved stays where
-- it was, for the globalLoc too, by which the IDE places its list of
-- completions; and on the Mac one that is opened is not to be seen
command moreEditScript pObject, @rSE
   local tTry, tUntil
   repeat with tTry = 1 to 2
      revIDEEditScriptOfObject pObject
      put moreWindow("revNewScriptEditor", 1800) into rSE
      if rSE is empty then throw "no script editor opened:" && tourJoin(the openStacks)
      -- (it gets its script in a message of its own. Once, of hundreds of
      -- times, it was open without one: no line of it could be stopped at.
      -- The script asked for again goes to the same window)
      put the milliseconds + 4000 into tUntil
      repeat while moreEdited(rSE) is empty and the milliseconds < tUntil
         tourWait 200
      end repeat
      if moreEdited(rSE) is not empty then exit repeat
      tourRecord "INFO the script editor opened without a script, try" && tTry
   end repeat
   tourUnlockScreen sStep
   tourOnScreen rSE
end moreEditScript

-- The object whose script the editor pSE shows
function moreEdited pSE
   local tError
   try
      dispatch "revSEGetCurrentObject" to stack pSE
      return the result
   catch tError
      return empty
   end try
end moreEdited

-- Closes the Script Editor's window without its question about a script that
-- was changed. It brings its panes up to date half a second after the last
-- key: closed by hand it takes that message back, but a script that closes
-- it has to, or the message comes when the next step has deleted the stack
command moreCloseEditor pSE
   if pSE is empty or there is not a stack pSE then exit moreCloseEditor
   send "cancelPendingMessages" to group "Editor" of card "Main" of stack pSE
   close stack pSE
end moreCloseEditor

-- (Help is one line on Windows, 28 pixels high; the menu's name, which
-- lights up first, is less than 60 wide)
command moreEditorMenu pMenu, pFile
   local tSE, tButton, tLeast, tError
   if pMenu is "Help" then put "60x20" into tLeast
   moreScriptEditor tSE
   try
      if the platform is "MacOS" then
         moreMacMenu pMenu, pFile
      else
         put the long id of button pMenu of group "Menubar" of card "Main" of stack tSE into tButton
         moreMenuAt moreOnScreen(tSE, item 1 of the loc of tButton, item 2 of the loc of tButton), pFile, false, empty, empty, tLeast
      end if
   catch tError
   end try
   moreCloseEditor tSE
   if tError is not empty then throw tError
end moreEditorMenu

on tour_more_se_menu_file
   moreEditorMenu "File", "g03-se-menu-file"
end tour_more_se_menu_file

on tour_more_se_menu_edit
   moreEditorMenu "Edit", "g03-se-menu-edit"
end tour_more_se_menu_edit

on tour_more_se_menu_debug
   moreEditorMenu "Debug", "g03-se-menu-debug"
end tour_more_se_menu_debug

on tour_more_se_menu_handler
   moreEditorMenu "Handler", "g03-se-menu-handler"
end tour_more_se_menu_handler

on tour_more_se_menu_window
   moreEditorMenu "Window", "g03-se-menu-window"
end tour_more_se_menu_window

on tour_more_se_menu_help
   moreEditorMenu "Help", "g03-se-menu-help"
end tour_more_se_menu_help

-- the right-click menus of the script, of a breakpoint's mark in the
-- gutter and of a script's tab
on tour_more_se_context
   local tSE, tField, tError
   moreScriptEditor tSE
   put the long id of field "Script" of group "Editor" of card "Main" of stack tSE into tField
   try
      moreMenuAt moreOnScreen(tSE, the left of tField + 60, the top of tField + 40), "g04-se-context", true
   catch tError
   end try
   moreCloseEditor tSE
   if tError is not empty then throw tError
end tour_more_se_context

on tour_more_se_gutter
   local tSE, tGutter, tMark, i, tError
   moreScriptEditor tSE
   moreBreakpoint tSE, 2
   put the long id of group "Gutter" of group "Editor" of card "Main" of stack tSE into tGutter
   repeat with i = 1 to the number of controls of tGutter
      if the cBreakpoint of control i of tGutter is not empty and the visible of control i of tGutter then
         put the long id of control i of tGutter into tMark
         exit repeat
      end if
   end repeat
   try
      if tMark is empty then throw "the gutter shows no breakpoint"
      moreMenuAt moreOnScreen(tSE, item 1 of the loc of tMark, item 2 of the loc of tMark), "g04-se-gutter-menu", true
   catch tError
   end try
   moreNoBreakpoint tourSample("Push"), 2
   moreCloseEditor tSE
   if tError is not empty then throw tError
end tour_more_se_gutter

on tour_more_se_tab_menu
   local tSE, tTabs, tError
   moreScriptEditor tSE
   put the long id of group "Script Tabs" of card "Main" of stack tSE into tTabs
   try
      moreMenuAt moreOnScreen(tSE, the left of tTabs + 40, the top of tTabs + 11), "g04-se-tab-menu", true
   catch tError
   end try
   moreCloseEditor tSE
   if tError is not empty then throw tError
end tour_more_se_tab_menu

command moreEditorPane pPane, pFile
   local tSE, tError
   moreScriptEditor tSE
   if pPane is "Breakpoints" then moreBreakpoint tSE, 2
   try
      send "setCurrentTab" && quote & pPane & quote to group "Pane Tabs" of stack tSE
      tourWait 1200
      moreShotStack tSE, pFile
   catch tError
   end try
   if pPane is "Breakpoints" then moreNoBreakpoint tourSample("Push"), 2
   moreCloseEditor tSE
   if tError is not empty then throw tError
end moreEditorPane

on tour_more_se_pane_errors
   moreEditorPane "Errors", "g04-se-pane-errors"
end tour_more_se_pane_errors

on tour_more_se_pane_variables
   moreEditorPane "Variables", "g04-se-pane-variables"
end tour_more_se_pane_variables

on tour_more_se_pane_breakpoints
   moreEditorPane "Breakpoints", "g04-se-pane-breakpoints"
end tour_more_se_pane_breakpoints

-- A breakpoint on the line pLine of the script the editor pSE shows, as a
-- person sets one: the insertion point there, then Toggle Breakpoint
command moreBreakpoint pSE, pLine
   local tError
   try
      select before line pLine of field "Script" of group "Editor" of card "Main" of stack pSE
      send "actionToggleBreakpoint" to stack pSE
   catch tError
      tourRecord "INFO no breakpoint set:" && tourJoin(tError)
   end try
   tourWait 700
end moreBreakpoint

command moreNoBreakpoint pObject, pLine
   local tError
   try
      revDebuggerRemoveBreakpoint pObject, pLine
   catch tError
      tourRecord "INFO the breakpoint stays:" && tourJoin(tError)
   end try
end moreNoBreakpoint

-- a modal dialog of the Script Editor's, which pCommand opens
command moreEditorModal pCommand, pFile
   local tSE, tError
   moreScriptEditor tSE
   moreModalNext pFile, 1500
   try
      send pCommand to stack tSE
   catch tError
      tourRecord "INFO" && pFile && pCommand & ":" && tourJoin(tError)
   end try
   moreCloseEditor tSE
   moreModalEnd
end moreEditorModal

on tour_more_se_goto
   moreEditorModal "actionGoDialog", "g05-se-go-to-line"
end tour_more_se_goto

on tour_more_se_entry
   moreEditorModal "actionEditDebugEntry", "g05-se-debug-entry"
end tour_more_se_entry

on tour_more_se_breakpoint
   moreEditorModal "seNewBreakpointDialog" && quote & "breakpoint" & quote, "g05-se-new-breakpoint"
end tour_more_se_breakpoint

on tour_more_se_watch
   moreEditorModal "seNewBreakpointDialog" && quote & "watch" & quote, "g05-se-new-watch"
end tour_more_se_watch

on tour_more_se_unapplied
   set the cObjects of stack "revSEUnappliedDialog" to tourSample("Push") & return & tourSample("Default")
   set the cChoice of stack "revSEUnappliedDialog" to "cancel"
   moreModalNext "g05-se-save-changes", 1500
   modal stack "revSEUnappliedDialog"
   moreModalEnd
end tour_more_se_unapplied

on tour_more_se_modified
   set the cObjects of stack "revSEModifiedExternallyDialog" to tourSample("Push") & return & tourSample("Default")
   moreModalNext "g05-se-modified-outside", 1500
   modal stack "revSEModifiedExternallyDialog"
   moreModalEnd
end tour_more_se_modified

on tour_more_se_ambiguity
   -- (as seMatchingDefinitions gives them: handler, its icon, its name, the
   -- line, the object)
   set the cSymbols of stack "revSEDisambiguator" to "handler,M,mouseUp,1," & tourSample("Push") & return & \
         "handler,C,mouseUp,1," & tourSample("Default") & return & "variable,,tCount," & tourSample("Text")
   send "update" to stack "revSEDisambiguator"
   moreModalNext "g05-se-ambiguity", 1500
   modal stack "revSEDisambiguator"
   moreModalEnd
end tour_more_se_ambiguity

on tour_more_se_clear_breakpoints
   moreAnswer "revIDEActionClearAllBreakpoints", "g05-se-clear-breakpoints"
end tour_more_se_clear_breakpoints

----------------------------------------------------------------
-- g06: the Message Box's other pages

command moreMessageBox pPage, pFile
   local tMB, tError, tHeader, tNav, tKey, tIndex, tHeight, tX, tY
   put revIDEPaletteToStackName("message box") into tMB
   if the mode of stack tMB is 0 then
      revIDEOpenPalette "message box"
      tourWait 800
   end if
   try
      tourOnScreen tMB
      -- a click on the page's icon in the header (as tour_inspector_tabs)
      put the long id of widget "header_background" of group "background" of stack tMB into tHeader
      put the navData of tHeader into tNav
      repeat for each key tKey in tNav
         if tNav[tKey]["label"] is pPage then put tKey into tIndex
      end repeat
      if tIndex is empty then throw "the Message Box's header has no" && pPage
      put the height of tHeader into tHeight
      put round(the left of stack tMB + the left of tHeader + tHeight * (0.225 + tIndex - 0.5)) into tX
      put round(the top of stack tMB + the top of tHeader + tHeight * 0.55) into tY
      tourUnlockScreen pFile
      tourMoveMouse (tX - 3) & "," & (tY - 2)
      tourWait 200
      tourClick tX, tY
      tourWait 1100
      tourMouseAway
      tourWait 300
      moreShotStack tMB, pFile
   catch tError
   end try
   send "showCard" && quote & "Single Line" & quote to stack tMB
   close stack tMB
   if tError is not empty then throw tError
end moreMessageBox

on tour_more_mb_multiple_lines
   moreMessageBox "Multiple Lines", "g06-mb-multiple-lines"
end tour_more_mb_multiple_lines

on tour_more_mb_global_properties
   moreMessageBox "Global Properties", "g06-mb-global-properties"
end tour_more_mb_global_properties

on tour_more_mb_global_variables
   moreMessageBox "Global Variables", "g06-mb-global-variables"
end tour_more_mb_global_variables

on tour_more_mb_pending_messages
   moreMessageBox "Pending Messages", "g06-mb-pending-messages"
end tour_more_mb_pending_messages

on tour_more_mb_front_scripts
   moreMessageBox "Front Scripts", "g06-mb-front-scripts"
end tour_more_mb_front_scripts

on tour_more_mb_back_scripts
   moreMessageBox "Back Scripts", "g06-mb-back-scripts"
end tour_more_mb_back_scripts

on tour_more_mb_stacks_in_use
   moreMessageBox "Stacks in Use", "g06-mb-stacks-in-use"
end tour_more_mb_stacks_in_use

on tour_more_mb_add_library
   moreModalNext "g06-mb-add-library", 1500
   modal stack "revAddLibraryStack"
   moreModalEnd
end tour_more_mb_add_library

----------------------------------------------------------------
-- g07: the Script Editor's colors in Preferences, and File > Browse Recent
-- Files..., an item of the menu's when Preferences ask for it

on tour_more_prefs_colours
   local tError, tStack, tMenu, tOwn
   put revIDEPaletteToStackName("preferences") into tStack
   revIDEOpenPalette "preferences"
   tourWait 1200
   tourPrefsRow tStack, "editor", "editorTheme"
   tourWait 300
   try
      tourOnScreen tStack
      put the long id of button "editorTheme" of stack tStack into tMenu
      moreMenuAt moreOnScreen(tStack, item 1 of the loc of tMenu, item 2 of the loc of tMenu), "g07-script-colours-menu"
      -- its last item brings the colors of the user's own, each with its
      -- button, and a piece of a script that is drawn in them
      put lineOffset("Your own colors", tourMenuWords(tMenu)) into tOwn
      if tOwn is 0 then throw "the menu has no colors of the user's own"
      set the menuHistory of tMenu to tOwn
      tourWait 300
      dispatch "skReveal" to stack tStack with "editorColors"
      tourWait 300
      if not the visible of group "editorColors_own" of stack tStack then throw "the colors of the user's own are not shown"
      moreShotStack tStack, "g07-script-colours"
   catch tError
   end try
   -- (to choose them is to have them in every script after it)
   if tMenu is not empty then
      try
         put the long id of button "editorTheme" of stack tStack into tMenu
         set the menuHistory of tMenu to 1
         tourWait 100
      catch tOwn
         put return & "the colors were not put back:" && tourJoin(tOwn) after tError
      end try
   end if
   moreClose tStack
   if tError is not empty then throw tError
end tour_more_prefs_colours

on tour_more_recent_gallery
   local tWas, tError
   put the cRecentstacksAsGallery of stack "revPreferences" into tWas
   set the cRecentstacksAsGallery of stack "revPreferences" to true
   send "menuPick" && quote & "Browse Recent Files..." & quote to button "File" of group "revMenuBar" of stack "revMenuBar" in 0 milliseconds
   try
      moreShotAndClose "revRecentStacks", "g07-recent-files"
   catch tError
   end try
   set the cRecentstacksAsGallery of stack "revPreferences" to tWas
   moreClose "revRecentStacks"
   if tError is not empty then throw tError
end tour_more_recent_gallery

----------------------------------------------------------------
-- g08: the standalone builder

-- the settings of the sample stack, which the builder's windows belong to
-- (as tour_standalone_settings: they are for a saved stack)
command moreStandaloneSettings
   get tourSampleStack()
   go stack kSample
   save stack kSample as (sOut & "/../sample.oxtstack")
   revIDEStandaloneSettingsForStack the long id of stack kSample
   tourWait 1800
end moreStandaloneSettings

on tour_more_standalone_progress
   local tError
   moreStandaloneSettings
   try
      dispatch "revUpdateStandaloneProgress" to stack "revStandaloneSettings" with "Auto detecting library inclusions..."
      moreShotAndClose "revStandaloneProgress", "g08-standalone-progress"
   catch tError
   end try
   moreClose "revStandaloneProgress" & return & "revStandaloneSettings"
   if tError is not empty then throw tError
end tour_more_standalone_progress

on tour_more_standalone_inclusion
   local tInclude, tSilence, tError
   moreStandaloneSettings
   put "revStandaloneInclusionWarning" into sMoreWant
   moreModalNext "g08-standalone-inclusion", 1500
   try
      dispatch "revConfirmInclusion" to stack "revStandaloneSettings" with "Browser", tInclude, tSilence
      if there is a stack sMoreWant and not the visible of stack sMoreWant then
         tourRecord "INFO g08-standalone-inclusion: the question's window was hidden; shown for its picture"
         show stack sMoreWant
      end if
      moreWaitDone 4000
   catch tError
   end try
   put empty into sMoreWant
   moreClose "revStandaloneInclusionWarning" & return & "revStandaloneSettings"
   if tError is not empty then throw tError
end tour_more_standalone_inclusion

-- the window a built application shows for a script error: the builder
-- puts a copy of this stack into the application, once its controls are made
on tour_more_standalone_error
   local tName, tError
   moreStandaloneSettings
   put "copy of revErrorReport" into tName
   try
      dispatch "oxtBuildErrorReport" to stack "revErrorReport"
      lock messages
      clone invisible stack "revErrorReport"
      set the name of it to tName
      close stack tName
      unlock messages
      set the uObject of stack tName to tourSample("Push")
      set the executionError of stack tName to "219,3,4,noSuchFunction" & return & "241,3,1,mouseUp" & return & "353,0,0," & tourSample("Push")
      moreModalNext "g08-standalone-error-report", 1500
      show stack tName
      modal stack tName
      moreModalEnd
   catch tError
   end try
   unlock messages
   if there is a stack tName then delete stack tName
   moreClose "revStandaloneSettings"
   if tError is not empty then throw tError
end tour_more_standalone_error

----------------------------------------------------------------
-- g09: small windows of the Menu Builder, the Message Watcher and others

command moreMenuBuilderModal pStack, pFile
   local tMM, tError
   put revIDEPaletteToStackName("menu builder") into tMM
   get tourSampleStack()
   go stack kSample
   revIDEOpenPalette "menu builder"
   tourWait 1500
   moreModalNext pFile, 1500
   try
      modal stack pStack
   catch tError
   end try
   close stack tMM
   moreModalEnd
   if tError is not empty then throw tError
end moreMenuBuilderModal

on tour_more_menu_builder_new
   moreMenuBuilderModal "revNewMenu", "g09-menu-builder-new"
end tour_more_menu_builder_new

on tour_more_menu_builder_edit
   moreMenuBuilderModal "revMenuDialog", "g09-menu-builder-edit"
end tour_more_menu_builder_edit

on tour_more_suppress
   local tMW, tError
   put revIDEPaletteToStackName("message watcher") into tMW
   revIDEOpenPalette "message watcher"
   tourWait 1200
   try
      -- (the list of what is left out, in the window's own place for it)
      send "mouseUp" to button "Suppress..." of stack tMW
      tourWait 600
      if not the visible of field "Suppressed Messages" of stack tMW then throw "what is left out is not shown"
      tourShotStack tMW, "g09-message-watcher-suppress"
   catch tError
   end try
   -- the Message Watcher with the messages that moreClose holds back: it
   -- ends the watching in one of them. A function of the IDE's that is
   -- called while the engine reports every message can answer for another
   -- window than it was asked about, and then a later picture had the IDE's
   -- own breakpoint among the user's
   if there is a stack tMW and the mode of stack tMW is not 0 then close stack tMW
   if tError is not empty then throw tError
   if the messageMessages then throw "the messages are still watched"
end tour_more_suppress

on tour_more_plugin_settings
   tourPalette "plugin preferences", "g09-plugin-settings", 1500
end tour_more_plugin_settings

on tour_more_rotate
   moreModalNext "g09-rotate-by", 1500
   modal stack "revRotate"
   moreModalEnd
end tour_more_rotate

on tour_more_rulers
   local tRect, tError
   get tourSampleStack()
   go stack kSample
   tourWait 300
   revIDEToggle "Rulers"
   tourWait 1000
   put the effective rect of stack kSample into tRect
   try
      tourShotRect (item 1 of tRect - 60) & "," & (item 2 of tRect - 40) & "," & (item 3 of tRect + 60) & "," & (item 4 of tRect + 60), "g09-rulers"
   catch tError
   end try
   revIDEToggle "Rulers"
   if tError is not empty then throw tError
end tour_more_rulers

on tour_more_backdrop
   local tError
   get tourSampleStack()
   go stack kSample
   revIDEToggle "Backdrop"
   tourWait 1200
   try
      tourShotScreen "g09-backdrop"
   catch tError
   end try
   revIDEToggle "Backdrop"
   tourWait 500
   if tError is not empty then throw tError
end tour_more_backdrop

on tour_more_saving
   get tourSampleStack()
   palette stack "revSaving"
   set the cSavingStack of card 1 of stack "revSaving" to kSample
   show stack "revSaving"
   moreShotAndClose "revSaving", "g09-saving"
end tour_more_saving

on tour_more_snippet
   local tStack
   put revIDEPaletteToStackName("snippet viewer") into tStack
   revIDEOpenPalette "snippet viewer"
   tourWait 800
   dispatch "revIDESnippetViewerSetSnippet" to stack tStack with ("on mouseUp" & return & "   answer " & quote & "Hello" & quote & return & "end mouseUp")
   moreShotAndClose tStack, "g09-snippet-viewer"
end tour_more_snippet

on tour_more_image_library
   dispatch "revMenubarDevelopmentMenuPick" to stack "revMenuBar" with "Image Library"
   moreShotAndClose "revImageLibrary", "g09-image-library"
end tour_more_image_library

----------------------------------------------------------------
-- g10: the Tools palette's own popups and the paint tools

on tour_more_tools_options
   local tFile, tStack
   choose pointer tool
   put the cSpawnPopup of stack "revTools" into tFile
   if tFile is empty then throw "the Tools palette names no options window"
   put the short name of stack tFile into tStack
   send "mouseDown" to button "toolsOVERRIDEmenu" of card 1 of stack "revTools"
   tourWait 1200
   tourShotScreen "g10-tools-options-screen"
   moreShotAndClose tStack, "g10-tools-options"
   set the isViewing of stack tFile to false
end tour_more_tools_options

-- (the palette has its paint tools at first, as in the tour's pictures:
-- this is the one without them)
on tour_more_tools_paint
   local tError
   choose pointer tool
   revIDETogglePaintAndDrawTools
   tourWait 1200
   try
      moreShotStack "revTools", "g10-tools-paint"
   catch tError
   end try
   revIDETogglePaintAndDrawTools
   tourWait 600
   if tError is not empty then throw tError
end tour_more_tools_paint

-- the brushes, as the classic palette's paint option opens them: the
-- window hides itself first and shows a tick later
on tour_more_tools_brush
   local tBrush
   put the brush into tBrush
   set the cBrushShape of stack "revBrushpopup" to tBrush
   put "g10-tools-brush" into sMoreFile
   put empty into sMoreDone
   tourMoveMouse "500,300"
   send "moreBrushGrab" to me in 1500 milliseconds
   modal stack "revBrushpopup"
   moreWaitDone 4000
end tour_more_tools_brush

on moreBrushGrab
   local tError
   try
      moreShotStack "revBrushpopup", sMoreFile
      put "done" into sMoreDone
   catch tError
      tourRecord "INFO" && sMoreFile && tourJoin(tError)
   end try
   close stack "revBrushpopup"
end moreBrushGrab

----------------------------------------------------------------
-- g11: the Property Inspector for each kind of object, every section

-- a closed Inspector opens again where it was, as wide as what it has
-- shown needed: each step starts from a new one's size, whatever the steps
-- before it showed
command moreInspectorAsNew
   local tPI, i
   repeat with i = 1 to 9
      revIDESetPreference "palette_rect_revPropertyInspector_" & i, empty
      put "revPropertyInspector" && i into tPI
      if there is not a stack tPI then next repeat
      set the minWidth of stack tPI to the minWidth of stack "revInspectorTemplate"
      set the width of stack tPI to the width of stack "revInspectorTemplate"
      set the height of stack tPI to the height of stack "revInspectorTemplate"
   end repeat
end moreInspectorAsNew

command moreInspect pObject, pName
   local tPI, tNav, tNames, tName, tShown, tSeen, tNumber, i
   tourCloseInspectors
   moreInspectorAsNew
   go stack (revIDEStackOfObject(pObject))
   if word 1 of pObject is not among the items of "stack,card" then revIDESelectObjects pObject
   revIDEInspectObjects pObject
   put moreWindow("revPropertyInspector", 1200) into tPI
   if tPI is empty then throw "no inspector opened for" && pName
   -- (each opens in a place of its own, and the lower it is, the less of a
   -- long section fits on the screen: one place, and its height from there)
   set the topLeft of stack tPI to (item 3 of the screenRect - 560) & ",100"
   dispatch "resizeInspector" to stack tPI
   moreRaise tPI
   -- the sections its header has
   put the navData of widget "header_background" of group "background" of stack tPI into tNav
   repeat with i = 1 to the number of elements of tNav
      put tNav[i]["label"] & return after tNames
   end repeat
   put 0 into tNumber
   repeat for each line tName in tNames
      if tName is empty then next repeat
      moreGoesOn
      dispatch "inspectorSectionChanged" to stack tPI with tName
      tourWait 700
      dispatch function "inspectorSectionGetName" to stack tPI
      put the result into tShown
      if tShown is not tName or tShown is among the lines of tSeen then next repeat
      put tShown & return after tSeen
      add 1 to tNumber
      tourShotStack tPI, "g11-inspector-" & pName & "-" & tNumber & "-" & tourFileName(tShown)
   end repeat
   tourRecord "INFO" && pName && "sections" && tourJoin(tSeen) & "; the header's" && tourJoin(tNames)
   tourCloseInspectors
   if tNumber is 0 then throw "no section shown for" && pName
end moreInspect

on tour_more_inspector_stack
   get tourSampleStack()
   moreInspect the long id of stack kSample, "stack"
end tour_more_inspector_stack

on tour_more_inspector_card
   get tourSampleStack()
   moreInspect the long id of card 1 of stack kSample, "card"
end tour_more_inspector_card

on tour_more_inspector_field
   moreInspect tourSample("Text"), "field"
end tour_more_inspector_field

on tour_more_inspector_graphic
   moreInspect tourSample("Box"), "graphic"
end tour_more_inspector_graphic

on tour_more_inspector_scrollbar
   moreInspect tourSample("Scroll"), "scrollbar"
end tour_more_inspector_scrollbar

on tour_more_inspector_option_menu
   moreInspect tourSample("Option"), "option-menu"
end tour_more_inspector_option_menu

on tour_more_inspector_image
   moreInspect moreObject("image" && quote & "Image" & quote), "image"
end tour_more_inspector_image

on tour_more_inspector_group
   moreInspect moreObject("group" && quote & "Group" & quote), "group"
end tour_more_inspector_group

on tour_more_inspector_slider
   moreInspect moreObject("scrollbar" && quote & "Slider" & quote), "slider"
end tour_more_inspector_slider

on tour_more_inspector_combo_box
   moreInspect moreObject("button" && quote & "Combo" & quote), "combo-box"
end tour_more_inspector_combo_box

on tour_more_inspector_polygon
   moreInspect moreObject("graphic" && quote & "Polygon" & quote), "polygon"
end tour_more_inspector_polygon

-- the widget pKind ("clock") of the stack with the other kinds
command moreInspectWidget pKind
   moreInspect moreObject("widget" && quote & "w-" & pKind & quote), "widget-" & pKind
end moreInspectWidget

on tour_more_inspector_w_browser
   moreInspectWidget "browser"
end tour_more_inspector_w_browser

on tour_more_inspector_w_calendar
   moreInspectWidget "calendar"
end tour_more_inspector_w_calendar

on tour_more_inspector_w_clock
   moreInspectWidget "clock"
end tour_more_inspector_w_clock

on tour_more_inspector_w_headerbar
   moreInspectWidget "headerbar"
end tour_more_inspector_w_headerbar

on tour_more_inspector_w_linegraph
   moreInspectWidget "linegraph"
end tour_more_inspector_w_linegraph

on tour_more_inspector_w_piechart
   moreInspectWidget "piechart"
end tour_more_inspector_w_piechart

on tour_more_inspector_w_segmented
   moreInspectWidget "segmented"
end tour_more_inspector_w_segmented

on tour_more_inspector_w_spinner
   moreInspectWidget "spinner"
end tour_more_inspector_w_spinner

on tour_more_inspector_w_svgdrawing
   moreInspectWidget "svgdrawing"
end tour_more_inspector_w_svgdrawing

on tour_more_inspector_w_svgpath
   moreInspectWidget "svgpath"
end tour_more_inspector_w_svgpath

on tour_more_inspector_w_switchbutton
   moreInspectWidget "switchbutton"
end tour_more_inspector_w_switchbutton

on tour_more_inspector_w_treeview
   moreInspectWidget "treeview"
end tour_more_inspector_w_treeview

on tour_more_inspector_data_grid
   local tGrid
   moreGrid "table"
   put the result into tGrid
   moreShotStack kMoreGrid, "g17-data-grid"
   moreInspect tGrid, "data-grid"
end tour_more_inspector_data_grid

on tour_more_inspector_data_grid_form
   local tGrid
   moreGrid "form"
   put the result into tGrid
   moreInspect tGrid, "data-grid-form"
end tour_more_inspector_data_grid_form

command moreGrid pStyle
   local tGrid, tDefault
   put the defaultStack into tDefault
   create stack kMoreGrid
   set the rect of stack kMoreGrid to "300,200,820,560"
   go stack kMoreGrid
   set the defaultStack to kMoreGrid
   AddDataGridToStack kMoreGrid, "20,20,500,340", empty, empty, tGrid
   set the name of tGrid to "Grid"
   tourWait 500
   put the long id of group "Grid" of card 1 of stack kMoreGrid into tGrid
   set the dgProps["style"] of tGrid to pStyle
   if pStyle is "table" then
      set the dgProp["columns"] of tGrid to "Name" & return & "Kind"
      set the dgText[true] of tGrid to "Name" & tab & "Kind" & return & "Push" & tab & "button" & return & "Text" & tab & "field" & return & "Box" & tab & "graphic"
   end if
   tourWait 700
   set the defaultStack to tDefault
   return tGrid
end moreGrid

----------------------------------------------------------------
-- g12: the answer and ask dialogs in their other forms

constant kMoreLong = "The stack could not be saved, because the folder it was opened from is not there any more. Choose Save As from the File menu and save it somewhere else, or put the folder back and try again. Nothing in the stack was lost: it is still open, as you left it."

command moreAnswer pScript, pFile
   send "tourShotDialog" && quote & pFile & quote to me in 1300 milliseconds
   do pScript
   tourWait 300
end moreAnswer

on tour_more_answer_plain
   send "tourShotDialog" && quote & "g12-answer-plain" & quote to me in 1300 milliseconds
   answer "A message from the screenshot tour."
end tour_more_answer_plain

on tour_more_answer_information
   send "tourShotDialog" && quote & "g12-answer-information" & quote to me in 1300 milliseconds
   answer information "A message from the screenshot tour." with "OK"
end tour_more_answer_information

on tour_more_answer_question
   send "tourShotDialog" && quote & "g12-answer-question" & quote to me in 1300 milliseconds
   answer question "Save the changes before closing?" with "Cancel" or "Don't Save" or "Save"
end tour_more_answer_question

on tour_more_answer_error
   send "tourShotDialog" && quote & "g12-answer-error" & quote to me in 1300 milliseconds
   answer error "The file could not be opened." with "OK"
end tour_more_answer_error

on tour_more_answer_program
   send "tourShotDialog" && quote & "g12-answer-program" & quote to me in 1300 milliseconds
   answer program "A message from the screenshot tour." with "OK"
end tour_more_answer_program

on tour_more_answer_long
   send "tourShotDialog" && quote & "g12-answer-long" & quote to me in 1300 milliseconds
   answer warning kMoreLong with "Cancel" or "Save As..."
end tour_more_answer_long

on tour_more_answer_many
   send "tourShotDialog" && quote & "g12-answer-many" & quote to me in 1300 milliseconds
   answer "Which one?" with "One" or "Two" or "Three" or "Four" or "Five" or "Six" or "Seven"
end tour_more_answer_many

on tour_more_answer_titled
   send "tourShotDialog" && quote & "g12-answer-titled" & quote to me in 1300 milliseconds
   answer information "A message with a title." with "OK" titled "The title"
end tour_more_answer_titled

on tour_more_ask_password
   send "tourShotDialog" && quote & "g12-ask-password" & quote to me in 1300 milliseconds
   ask password "The password:"
end tour_more_ask_password

on tour_more_ask_plain
   send "tourShotDialog" && quote & "g12-ask-plain" & quote to me in 1300 milliseconds
   ask "What is the name of the new stack?" with "Untitled 1"
end tour_more_ask_plain

on tour_more_ask_long
   send "tourShotDialog" && quote & "g12-ask-long" & quote to me in 1300 milliseconds
   ask question kMoreLong
end tour_more_ask_long

----------------------------------------------------------------
-- g13: the engine's own file, colour and print dialogs, which a stack
-- gets with the system's turned off (pSelector: the property that does)

-- (A dialog that has a script error as it opens stays open and is not
-- modal, as the print dialog on a computer without a printer: its picture
-- is taken and it is closed all the same, or it would be in front of the
-- windows of every step after it; and the error is the step's)
command moreOwnDialog pSelector, pScript, pFile
   local tWas, tBefore, tError
   put the openStacks into tBefore
   do "put the" && pSelector && "into tWas"
   do "set the" && pSelector && "to false"
   moreModalNext pFile, 1800
   try
      do pScript
   catch tError
      tourRecord "INFO" && pFile && tourJoin(tError)
   end try
   do "set the" && pSelector && "to tWas"
   if tError is not empty then
      put line 1 of moreOpened(tBefore) into sMoreWant
      repeat 40 times
         if sMoreDone is not empty or sMoreWant is empty then exit repeat
         tourWait 100
      end repeat
      put empty into sMoreWant
   end if
   moreModalEnd
   if tError is not empty then throw "the dialog had a script error as it opened:" && line 1 of tError
end moreOwnDialog

on tour_more_own_file
   local tWas, tFolder, tName, tError
   -- a folder of the step's own: a run's has other files by now and then
   put sOut & "/../files" into tFolder
   if there is not a folder tFolder then
      create folder tFolder
      create folder (tFolder & "/A folder")
      repeat for each item tName in "A stack.oxtstack,Another.livecode,Notes.txt"
         put "A file of the screenshot tour's" into URL ("file:" & tFolder & slash & tName)
      end repeat
   end if
   put the defaultFolder into tWas
   set the defaultFolder to tFolder
   try
      moreOwnDialog "systemFileSelector", "answer file" && quote & "Open a stack:" & quote, "g13-own-file-dialog"
   catch tError
   end try
   set the defaultFolder to tWas
   if tError is not empty then throw tError
end tour_more_own_file

on tour_more_own_colour
   moreOwnDialog "systemColorSelector", "answer color", "g13-own-colour-chooser"
end tour_more_own_colour

on tour_more_own_print
   moreOwnDialog "systemPrintSelector", "answer printer", "g13-own-print-dialog"
end tour_more_own_print

on tour_more_own_page
   moreOwnDialog "systemPrintSelector", "answer page setup", "g13-own-page-setup"
end tour_more_own_page

----------------------------------------------------------------
-- g15: plugins, and the questions the IDE asks

command morePlugin pName, pFile
   local tBefore, tNew
   put the openStacks into tBefore
   revIDEOpenPlugin pName
   tourWait 5000
   put moreOpened(tBefore) into tNew
   tourRecord "INFO" && pName && "opened" && tourJoin(tNew)
   if tNew is empty then throw pName && "opened no window"
   moreShotStack line 1 of tNew, pFile
   moreClose tNew
end morePlugin

on tour_more_plugin_dictionary
   morePlugin "Quick Dictionary", "g15-plugin-quick-dictionary"
end tour_more_plugin_dictionary

on tour_more_plugin_report
   morePlugin "Report Builder", "g15-plugin-report-builder"
end tour_more_plugin_report

on tour_more_mcp_bridge
   moreModalNext "g15-mcp-bridge", 2000
   dispatch "mcpBridgeMenuPick" to stack "org.openxtalk.plugin.mcpbridge"
   moreModalEnd
end tour_more_mcp_bridge

-- the question before a stack opens (Preferences, "Use caution when
-- opening stacks"), as the IDE asks it now and in its classic window
on tour_more_caution
   local tSpec, tChoice
   put "Before the stack opens" into tSpec["title"]
   put "Open this stack?" into tSpec["heading"]
   put "A stack from somewhere.oxtstack" into tSpec["subheading"]
   put "triangle-alert" into tSpec["icon"]
   put "amber" into tSpec["tone"]
   put "Opening a stack starts its scripts, and they can do anything a program on this computer can do." into tSpec["callout"]
   put "caution" into tSpec["calloutKind"]
   put "If you are not sure you trust the scripts in this stack, press Peek. It reads the stack's file as text, to give you an idea of the scripts it contains, and runs none of them." & return & return & \
         "Once you are happy, press Continue to open: the stack opens as usual, and its scripts run." into tSpec["text"]
   put the filename of stack "revAbout" into tSpec["peek"]
   put "Cancel" & return & "Continue to open" into tSpec["buttons"]
   put "Cancel" into tSpec["cancel"]
   moreModalNext "g15-caution-before-opening", 1800
   get revIDEKitDialog(tSpec, tChoice)
   moreModalEnd
end tour_more_caution

on tour_more_caution_classic
   local tFolder
   put the filename of stack "revMenubar" into tFolder
   set the itemDelimiter to slash
   open stack (item 1 to -3 of tFolder & "/cautionUponOpening.oxtstack")
   moreShotAndClose "cautionUponOpening", "g15-caution-classic"
end tour_more_caution_classic

----------------------------------------------------------------
-- g17: the splash, the Script Editor's completions and a variable's own
-- window, an image magnified

-- the start-up window, which the IDE has put away by the time a step runs
-- (with its behavior, which it puts away too)
on tour_more_splash
   local tFolder, tError
   put revIDESpecialFolderPath("Toolset") & "/palettes/splash/" into tFolder
   if there is not a file (tFolder & "revSplash.livecode") then throw "there is no splash in" && tFolder
   try
      get the name of stack (tFolder & "revsplashstackbehavior.livecodescript")
      palette stack (tFolder & "revSplash.livecode")
      tourWait 800
      moreShotStack "revSplash", "g17-splash"
   catch tError
   end try
   if there is a stack "revSplash" then close stack "revSplash"
   if tError is not empty then throw tError
end tour_more_splash

-- the list of completions, off until Edit > Options > Autocomplete is
-- ticked, for the first letters of a property typed
on tour_more_se_completions
   local tSE, tField, tEdit, tUntil, tError, tRect
   moreScriptEditor tSE
   put the long id of field "Script" of group "Editor" of card "Main" of stack tSE into tField
   put the long id of button "Edit" of group "Menubar" of card "Main" of stack tSE into tEdit
   dispatch "menuPick" to tEdit with "Options|Autocomplete"
   try
      put the rect of stack tSE into tRect
      moreHand moreInFront() & "press" && moreOnScreen(tSE, the left of tField + 200, the top of tField + 8)
      moreHandDone
      tourWait 300
      select after line 1 of tField
      moreHand "key Return" & return & "type set the vis"
      moreHandDone
      -- (a slow machine looks the words up for longer the first time)
      put the milliseconds + 15000 into tUntil
      repeat until moreListOpen() or the milliseconds > tUntil
         tourWait 250
      end repeat
      tourWait 1500
      tourRecord "INFO more-se-completions: the line typed is" && tourJoin(line 2 of the text of tField) & "; open" && tourJoin(the openStacks)
      tourShotRect (item 1 of tRect) & "," & (item 2 of tRect) & "," & (item 3 of tRect + 60) & "," & (item 4 of tRect), "g17-se-completions"
      moreHand "key Escape"
      moreHandDone
   catch tError
   end try
   -- (a list that comes late would stay: nothing closes it once it is off)
   if there is a stack "ideautocompletelibrary" then
      dispatch "ideAutocompleteCancelFind" to stack "ideautocompletelibrary" with the long id of group "Editor" of card "Main" of stack tSE, true
   end if
   dispatch "menuPick" to tEdit with "Options|Autocomplete"
   moreCloseEditor tSE
   if tError is not empty then throw tError
end tour_more_se_completions

-- Whether the list of completions is to be seen: on Windows it is moved off
-- the screen in place of being hidden
function moreListOpen
   if there is not a stack "ideAutoCompletePopup" then return false
   return the visible of stack "ideAutoCompletePopup" and the right of stack "ideAutoCompletePopup" > 0
end moreListOpen

-- the Script Editor while a script is stopped at a breakpoint, with the
-- line it stands on chosen and its variables below, and a variable's own
-- window, opened from there: a value, an array and an item of the array
on tour_more_se_variables
   local tButton, tSE, tUntil, tError
   if there is not a stack kMoreStops then
      create stack kMoreStops
      set the rect of stack kMoreStops to item 3 of the screenRect - 200, item 4 of the screenRect - 200, item 3 of the screenRect - 60, item 4 of the screenRect - 140
      create button "Stops" in card 1 of stack kMoreStops
      set the rect of button "Stops" of card 1 of stack kMoreStops to "20,18,120,42"
      set the script of button "Stops" of card 1 of stack kMoreStops to "on mouseUp" & return & "   local tList, tCount" & return & \
            "   put 12 into tCount" & return & "   put" && quote & "One,Two,Three" & quote && "into tList[" & quote & "short" & quote & "]" & return & \
            "   put" && quote & "A longer text" & quote && "& return &" && quote & "of two lines" & quote && "into tList[" & quote & "long" & quote & "]" & return & \
            "   get tCount" & return & "end mouseUp"
   end if
   put the long id of button "Stops" of card 1 of stack kMoreStops into tButton
   choose browse tool
   moreEditScript tButton, tSE
   moreBreakpoint tSE, 6
   put empty into sMoreVisual
   put the milliseconds + 15000 into tUntil
   go stack kMoreStops
   moreRaise kMoreStops
   tourWait 400
   send "moreVariablesNow" && quote & tSE & quote & ",0" to me in 500 milliseconds
   -- (the debugger stops no script while the IDE is told that it is tested)
   dispatch "revSetTestEnvironment" to stack "Home" with false
   moreHand moreInFront() & "press" && moreOnScreen(kMoreStops, item 1 of the loc of tButton, item 2 of the loc of tButton)
   repeat while sMoreVisual is empty and the milliseconds < tUntil
      tourWait 250
   end repeat
   tourWait 500
   dispatch "revSetTestEnvironment" to stack "Home" with true
   moreNoBreakpoint tButton, 6
   moreCloseEditor tSE
   if there is a stack kMoreStops then close stack kMoreStops
   choose pointer tool
   if sMoreVisual is empty then throw "the button's press stopped no script"
   if sMoreVisual is not "done" then throw sMoreVisual
end tour_more_se_variables

on moreVariablesNow pSE, pTries
   local tPane, tPath, tStack, tDelimiter, tLine, tContext, tDefault, tError
   if there is a stack pSE and not the enabled of button "Step Over" of group "Toolbar" of card "Main" of stack pSE then
      if pTries < 40 then
         send "moreVariablesNow" && quote & pSE & quote & "," & (pTries + 1) to me in 250 milliseconds
      else
         -- (what the button's press met, say)
         tourRecord "INFO more-se-variables: the mouse is over" && the mouseStack & "; open" && tourJoin(the openStacks)
         tourShotScreen "g17-se-variables-failed"
         put "the script never stopped at its breakpoint" into sMoreVisual
      end if
      exit moreVariablesNow
   end if
   put the defaultStack into tDefault
   try
      -- the stopped handler's variables, as if it were chosen in the
      -- toolbar's list of handlers: of its own the pane takes the handler
      -- that runs, which can be this one
      repeat for each line tLine in revDebuggerContexts()
         if tLine contains kMoreStops then
            put tLine into tContext
            exit repeat
         end if
      end repeat
      if tContext is empty then throw "the stopped handler is not among" && tourJoin(revDebuggerContexts())
      set the defaultStack to the short name of stack pSE
      send "setCurrentTab" && quote & "Variables" & quote to group "Pane Tabs" of stack pSE
      dispatch "seSetDebugContext" to stack pSE with tContext
      tourWait 600
      moreShotStack pSE, "g17-se-stopped"
      put the long id of group "Variables" of group "Panes" of card "Main" of stack pSE into tPane
      put the pathDelimiter of widget "tree" of tPane into tDelimiter
      repeat for each item tPath in "tCount,tList,long"
         if tPath is "long" then put "tList" & tDelimiter & "long" into tPath
         dispatch "actionDoubleClick" to tPane with tPath
         put moreWindow("revVariableVisualizer", 900) into tStack
         if tStack is empty then throw "no window opened for" && tPath
         if tPath is "tCount" and the cValue of stack tStack is not 12 then throw "the value of tCount is shown as" && quote & the cValue of stack tStack & quote
         moreShotStack tStack, "g17-se-variable-" & tourFileName(tPath)
         close stack tStack
         tourWait 200
      end repeat
      put "done" into sMoreVisual
   catch tError
      put tError into sMoreVisual
   end try
   set the defaultStack to tDefault
   send "actionDebugRun" to stack pSE
end moreVariablesNow

on tour_more_magnify
   local tImage, i, tError
   put moreObject("image" && quote & "Image" & quote) into tImage
   go stack kMoreObjects
   -- (without the clock, the calendar and the spinner, which are other ones
   -- each time)
   repeat with i = 1 to the number of widgets of card 1 of stack kMoreObjects
      hide widget i of card 1 of stack kMoreObjects
   end repeat
   revIDEToggleMagnifyOfImage tImage
   tourWait 1000
   try
      tourShotScreen "g17-magnify-screen"
      moreShotStack kMoreObjects, "g17-magnify"
   catch tError
   end try
   revIDEToggleMagnifyOfImage tImage
   choose pointer tool
   if tError is not empty then throw tError
end tour_more_magnify

----------------------------------------------------------------
-- g18: the xTalk Assistant's menus, which the tour's own step leaves closed

-- More in its window, with the provider whose name is the longest, and
-- Services and Local in its Settings. As in the tour's step, nothing is
-- asked of a provider: a model is chosen, the key is none, and Send is not
-- pressed. The Settings are modal: their menus are opened by a message sent
-- before they open. Then the Assistant is off again, as it was
on tour_more_assistant_menus
   local tPrefs, tPref, tSaved, tWasOn, tWasOpen, tKey, tAt, tFirst, tError
   if there is not a stack kXtaMain or toLower($OXTBEYOND_XTALK_ASSISTANT) is among the items of "off,0,false,no" then
      tourRecord "INFO more-assistant-menus: this IDE has no xTalk Assistant, or it is turned off"
      exit tour_more_assistant_menus
   end if
   put "cXTalkAssistant,enabled" & return & "cXTalkAssistant,provider" & return & "cXTalkAssistant,model,openai" & return & \
         "cXTalkAssistant,baseUrl,openai" into tPrefs
   repeat for each line tPref in tPrefs
      put revIDEGetPreference(tPref) into tSaved[tPref]
   end repeat
   put $OPENAI_API_KEY into tKey
   dispatch function "xtaIsEnabled" to stack kXtaMain
   put (the result is true) into tWasOn
   put (there is a stack kXtaWindow and the mode of stack kXtaWindow is not 0) into tWasOpen
   try
      revIDESetPreference "cXTalkAssistant,enabled", true
      revIDESetPreference "cXTalkAssistant,provider", "openai"
      revIDESetPreference "cXTalkAssistant,model,openai", "gpt-example"
      revIDESetPreference "cXTalkAssistant,baseUrl,openai", empty
      -- (with no key it would ask for one in its Settings at once)
      put "none" into $OPENAI_API_KEY
      dispatch "xtalkAssistantMenuPick" to stack kXtaMain
      if not tourWaitOpen(kXtaWindow, 5000) then throw "the xTalk Assistant's window did not open"
      tourWait 600
      moreShotStack kXtaWindow, "g18-assistant-openai"
      put the loc of button "More" of stack kXtaWindow into tAt
      try
         moreMenuAt moreOnScreen(kXtaWindow, item 1 of tAt, item 2 of tAt), "g18-assistant-more", false, empty, moreOnScreen(kXtaWindow, 300, 14)
      catch tFirst
      end try
      if tFirst is not empty then
         -- (after 20 minutes of other steps it did not open within 5 seconds
         -- of a press, on Windows and the Mac, 27 December 2026: does it at
         -- a second one?)
         moreMenuAt moreOnScreen(kXtaWindow, item 1 of tAt, item 2 of tAt), "g18-assistant-more-second-press", false, empty, moreOnScreen(kXtaWindow, 300, 14)
         throw tFirst & "; a second press opened it"
      end if
      moreModalNext "g18-assistant-settings", 1500, "moreAssistantSettings"
      dispatch "xtaMoreMenuPick" to stack kXtaMain with "Settings..."
      moreModalEnd
      if sMoreVisual is not empty then throw sMoreVisual
   catch tError
   end try
   if not tWasOn then
      dispatch function "xtaIsEnabled" to stack kXtaMain
      if the result is true then
         send "tourXtaTurnOff" to me in 1000 milliseconds
         dispatch "xtaMoreMenuPick" to stack kXtaMain with "Turn Off xTalk Assistant"
      end if
   else if not tWasOpen then
      -- (left open, it lay over the stack of the tour's step background-default)
      moreClose kXtaSettings & return & kXtaWindow
   end if
   repeat for each line tPref in tPrefs
      revIDESetPreference tPref, tSaved[tPref]
   end repeat
   put tKey into $OPENAI_API_KEY
   if tError is not empty then throw tError
end tour_more_assistant_menus

-- (while the Settings are open, before they are closed)
command moreAssistantSettings
   local tMenu, tAt
   put empty into sMoreVisual
   try
      repeat for each item tMenu in "Services,Local"
         put the loc of button tMenu of stack kXtaSettings into tAt
         moreMenuAt moreOnScreen(kXtaSettings, item 1 of tAt, item 2 of tAt), "g18-assistant-" & toLower(tMenu), false, empty, moreOnScreen(kXtaSettings, 400, 14)
      end repeat
   catch sMoreVisual
   end try
end moreAssistantSettings

----------------------------------------------------------------
-- g16: the development tools put away, and back

on tour_more_suspend
   local tError
   get tourSampleStack()
   go stack kSample
   tourWait 300
   revIDESuspendDevelopmentTools
   tourWait 1500
   try
      tourShotScreen "g16-suspended-screen"
      if there is a stack "revRestore" and the mode of stack "revRestore" is not 0 then moreShotStack "revRestore", "g16-suspended"
   catch tError
   end try
   revIDERestoreDevelopmentTools
   tourWait 2000
   tourShotScreen "g16-restored-screen"
   if tError is not empty then throw tError
end tour_more_suspend

----------------------------------------------------------------
-- g14: the system's own dialogs, which hold the engine: last, since one
-- that nothing closes ends the session of the IDE

-- pAnswer: how long to wait on the Mac, in milliseconds, for a question that
-- the system asks in front of the dialog. (macOS 26 asks as a print dialog
-- opens whether the program may look for devices on the local network. Until
-- it is told, it has the keyboard, and is in every picture from then on)
command moreSystemDialog pScript, pFile, pAnswer
   local tActs, tError, tLeast
   put "200x120" into tLeast
   -- GTK 2 draws its dialogs as large on a scaled screen as on another
   if the platform is "Linux" then put round(200 / sMoreScale) & "x" & round(120 / sMoreScale) into tLeast
   get tourSampleStack()
   go stack kSample
   tourMouseAway
   tourUnlockScreen pFile
   put moreInFront() & "look" & return & "ready" & return & "opened 9000" && tLeast & return & "wait 600" & return into tActs
   if pAnswer is not empty and the platform is "MacOS" then put "answer" && pAnswer & return & moreInFront() after tActs
   put "take" && pFile & return & "away" after tActs
   moreHand tActs
   moreHandReady
   try
      do pScript
   catch tError
      tourRecord "INFO" && pFile && tourJoin(tError)
   end try
   moreHandDone
end moreSystemDialog

on tour_more_system_open
   moreSystemDialog "answer file" && quote & "Open a stack:" & quote && "with type" && quote & "OpenXTalk Stack|oxtstack livecode|" & quote && "or type" && quote & "All files|*|" & quote, "g14-native-open"
end tour_more_system_open

on tour_more_system_open_several
   moreSystemDialog "answer files" && quote & "Open some files:" & quote, "g14-native-open-several"
end tour_more_system_open_several

on tour_more_system_save
   moreSystemDialog "ask file" && quote & "Save this stack as:" & quote && "with" && quote & "Untitled 1.oxtstack" & quote, "g14-native-save"
end tour_more_system_save

on tour_more_system_folder
   moreSystemDialog "answer folder" && quote & "Choose a folder:" & quote, "g14-native-folder"
end tour_more_system_folder

on tour_more_system_colour
   moreSystemDialog "answer color", "g14-native-colour"
end tour_more_system_colour

on tour_more_system_printer
   moreSystemDialog "answer printer", "g14-native-printer", 4000
end tour_more_system_printer

on tour_more_system_page_setup
   moreSystemDialog "answer page setup", "g14-native-page-setup"
end tour_more_system_page_setup
