script "revMessageWatcher"
-- OXT-Beyond: the Message Watcher, in the look of Home and Learn.
--
-- It lists the messages and function calls that scripts get, as they
-- happen: what was called, on which object, when, and how long after the
-- one before. The engine tells of each while the messageMessages is true,
-- and the IDE's front script passes it on (messageHandled and
-- messageNotHandled in revfrontscriptlibrary) with
--
--    recordMessage <type>, <message>, <long id of the target>, <handled>
--
-- This is a new window for the one LiveCode had (revmessagewatcher.rev).
-- What scripts and the rest of the IDE knew of that one is the same here:
-- the stack's name, recordMessage, suppressRecording, clearMessages and
-- selectMessage; the buttons "Active", "Clear" and "Suppress..."; the
-- fields "Messages", "Object Name" and "Message Type"; and what is left
-- out is kept in the same places of stack "revPreferences"
-- (suppressedMessages, suppressedTypes, suppressedActions, suppressIDE).
--
-- What is new:
--  - It keeps up. The old window wrote each message into two fields and
--    scrolled one, and the script being watched waited for it. Here
--    recordMessage only notes it, and the list is drawn up to twenty times
--    a second with all that has come (mwFlush).
--  - It keeps the last kKeep messages, where the old one kept a hundred.
--  - The list can be searched while it grows.
--  - A message that is chosen stays chosen, and what it was stays to be
--    read: the list does not run on under the pointer. At its end, with
--    nothing chosen, it follows the newest.
--  - What is left out is chosen in the window itself, at once, and the
--    chosen message can be left out from now on with one click.
--
-- The window's own messages are never listed: it would be watching itself.
--
-- It is a script-only stack, so it keeps no controls: this script makes
-- them when it opens (see revToolKit).

-- The most messages kept, and how many more there may be before the oldest
-- are let go (all at once, as each time costs)
constant kKeep = 10000
constant kSlack = 1000
-- The most lines in the list
constant kLines = 2000
-- How long a message waits for the list to be drawn, and how long a script
-- that does not pause can go on before it is drawn all the same
constant kDrawAfter = 50
constant kDrawWhileBusy = 250
-- The size the window opens at the first time, its smallest, and the
-- rectangle the preference held before it had ever been moved
constant kWidth = 560
constant kHeight = 440
constant kMinWidth = 484
constant kMinHeight = 340
constant kOldRect = "457,430,853,680"
constant kPad = 12
constant kDetailHeight = 104
-- "getProp, not handled, at 23:59:59.999"
constant kTypeWidth = 226

-- What has been recorded and not yet drawn, how much that is, and the
-- message that will draw it
local sNew, sPending, sDrawnAt
-- The messages kept, by number: type, message, handled, depth, time in
-- milliseconds, milliseconds since the last, long id of the target; each
-- one's line in the list; and the first and last of their numbers
local sRows, sTexts, sFirst, sLast
-- The numbers of the messages in the list, one a line
local sShown
-- When the last message came
local sLastTime
-- The time here less the time at Greenwich, in milliseconds
local sZone
-- What is left out (mwReadChoices): the lists as the preferences have
-- them, whether the IDE's messages are, and for each stack met whether it
-- is the IDE's
local sNotNames, sNotTypes, sNotActions, sNotIDE, sIDEStacks
-- Names of the objects met (mwName), and when they were last asked for
local sNames, sNamesAt
-- suppressRecording's argument; the end of the long id of everything in
-- this window
local sStopped, sOwnEnd
-- The words looked for; the number of the message chosen; whether the list
-- follows the newest, and the scroll it was last given
local sWanted, sChosen, sFollow, sScrolledTo
-- Whether the choices of what to leave out are shown
local sChoosing
-- The widths of the list's first two columns, and the words that have been
-- cut to them (mwCut); the pending listing after the widths have changed
local sWidths, sCuts, sRelist

################################################################################
#
# Opening and closing
#

on preOpenStack
   oxtIDEUseKit the long id of me, "revToolKit"
   put empty into sStopped
   put false into sChoosing
   put " of stack " & quote & the effective filename of me & quote into sOwnEnd
   set the label of me to "Message Watcher"
   mwForget
   mwReadChoices
   mwReadZone
   tkOpen mwOpenRect(), kWidth, kHeight, kMinWidth, kMinHeight
   -- (watching when it opens, as it always was: bug 6010)
   tkSetCheck "Active", true
   set the label of button "Active" of me to "Watching"
   tkSetText "filter", empty
   put empty into sWanted
   mwShowView
   tkLayout
end preOpenStack

on openStack
   tkOpened
   lkEnter "side"
   set the messageMessages to true
end openStack

on closeStack
   global gREVVerboseDebug
   if gREVVerboseDebug is not true then
      set the messageMessages to false
   end if
   tkClosed
   mwForget
   mwKeepRect
end closeStack

on resizeStack
   mwKeepRect
   pass resizeStack
end resizeStack

on moveStack
   mwKeepRect
   pass moveStack
end moveStack

on suspendStack
   oxtSEShowPalettes
   pass suspendStack
end suspendStack

private command mwKeepRect
   if there is a stack "revPreferences" and the mode of me is not 0 then
      set the cMessageWatcherRect of stack "revPreferences" to the rect of me
   end if
end mwKeepRect

-- Where it was last; or, if it has never been moved, where the old window
-- opened, at the size this one needs, and wholly on the screen
private function mwOpenRect
   local tRect, tScreen
   put the cMessageWatcherRect of stack "revPreferences" into tRect
   if tRect is not kOldRect and tRect is not empty then
      return tRect
   end if
   put the working screenRect into tScreen
   put min(item 1 of kOldRect, item 3 of tScreen - kWidth - 8) into item 1 of tRect
   put min(item 2 of kOldRect, item 4 of tScreen - kHeight - 8) into item 2 of tRect
   put item 1 of tRect + kWidth into item 3 of tRect
   put item 2 of tRect + kHeight into item 4 of tRect
   return tRect
end mwOpenRect

################################################################################
#
# Its controls
#

on tkBuild
   local tObj
   tkHeader "Message Watcher", "activity"
   tkCheck "Active", "Watching", true, empty, "switch", empty, true
   tkButton "Clear", empty, "eraser", "dark", empty, "Clear the list"
   tkButton "Suppress...", "Leave Out", "filter", "dark", empty, "Choose the messages that are not listed"
   -- The list
   tkInput "filter", "Find a message or an object", "search"
   tkList "Messages"
   tkColumns "Messages", "Message" & return & "Object" & return & "Time" & return & "ms"
   tkButton "newest", "Newest", "arrow-down", "primary", empty, "Go to the newest message and follow the list"
   -- The message chosen
   tkPanel "detail"
   tkLabel "what", empty, 14, "ink", empty, true
   tkLabel "where", empty, 12, "text"
   tkLabel "Message Type", empty, 12, "soft"
   tkLabel "Object Name", empty, 11, "muted"
   set the textAlign of field "Message Type" to "right"
   -- (drawn at twice its size, or on a screen that is, the last letter of
   -- such a line ends a little beyond where it was measured)
   set the rightMargin of field "Message Type" to 6
   tkButton "edit", "Edit Script", "code", "ghost", empty, "Open the script of the object that got the message"
   tkButton "inspect", "Inspect", "sliders-horizontal", "ghost", empty, "Open the Property Inspector on the object"
   tkButton "copy", "Copy", "copy", "ghost", empty, "Copy the message, or all that are listed when none is chosen"
   tkButton "without", "Leave Out", "filter", "ghost", empty, "Do not list messages of this name from now on"
   -- What is left out
   tkPanel "choices"
   tkLabel "choicesTitle", "What is left out of the list", 14, "ink", empty, true
   tkLabel "choicesKinds", "Kinds", 11, "muted", empty, true
   tkCheck "IDE Messages", "From the IDE's own windows", sNotIDE
   tkCheck "true", "Handled by a script", ("true" is among the lines of sNotActions)
   tkCheck "false", "Not handled by a script", ("false" is among the lines of sNotActions)
   tkCheck "message", "Messages and commands", ("message" is among the lines of sNotTypes)
   tkCheck "function", "Function calls", ("function" is among the lines of sNotTypes)
   tkCheck "getProp", "getProp calls", ("getProp" is among the lines of sNotTypes)
   tkCheck "setProp", "setProp calls", ("setProp" is among the lines of sNotTypes)
   tkLabel "choicesNames", "Names", 11, "muted", empty, true
   tkInput "name", "Name"
   tkButton "Add...", "Add", "plus", "ghost", empty, "Leave messages of this name out"
   tkList "Suppressed Messages"
   tkButton "Delete", "List It Again", empty, "ghost", empty, "List messages of the chosen name again"
   tkSetText "Suppressed Messages", sNotNames
end tkBuild

on tkLayout
   local tWidth, tHeight, tX, tTop, tBottom, tRoom, tLeft, tColumn
   put the width of me into tWidth
   put the height of me into tHeight
   if there is no button "Active" of me then
      exit tkLayout
   end if
   -- The header: its buttons from the right
   put tWidth - kPad into tX
   subtract tkWidth("Suppress...") from tX
   tkPlace "Suppress...", tX, 11, tkWidth("Suppress..."), 28
   subtract 36 from tX
   tkPlace "Clear", tX, 11, 30, 28
   subtract tkWidth("Active") + 10 from tX
   tkPlace "Active", tX, 14, tkWidth("Active"), 22
   tkPlaceHeader tWidth, tWidth - tX + 8
   put tkHeadHeight() + kPad into tTop
   put tWidth - 2 * kPad into tRoom
   if sChoosing then
      tkPlace "choices", kPad, tTop, tRoom, tHeight - tTop - kPad
      put kPad + 16 into tLeft
      tkPlace "choicesTitle", tLeft, tTop + 12, tRoom - 32, 20
      -- (the check boxes have the width of their words, and the names the rest)
      put 0 into tColumn
      repeat for each item tBottom in "IDE Messages,true,false,message,function,getProp,setProp"
         put max(tColumn, tkWidth(tBottom)) into tColumn
      end repeat
      put min(max(tColumn, (tRoom - 52) div 2), 280) into tColumn
      tkPlace "choicesKinds", tLeft, tTop + 42, tColumn, 14
      put tTop + 60 into tX
      repeat for each item tBottom in "IDE Messages,true,false,message,function,getProp,setProp"
         tkPlace tBottom, tLeft - 3, tX, tkWidth(tBottom), 22
         add 26 to tX
      end repeat
      add tColumn + 20 to tLeft
      put tRoom - 52 - tColumn into tColumn
      tkPlace "choicesNames", tLeft, tTop + 42, tColumn, 14
      tkPlace "name", tLeft, tTop + 60, tColumn - tkWidth("Add...") - 6, 28
      tkPlace "Add...", tLeft + tColumn - tkWidth("Add..."), tTop + 60, tkWidth("Add..."), 28
      tkPlace "Suppressed Messages", tLeft, tTop + 96, tColumn, tHeight - kPad - 52 - tTop - 96
      tkPlace "Delete", tLeft, tHeight - kPad - 42, tkWidth("Delete"), 28
      exit tkLayout
   end if
   mwPlaceFilter
   add 30 + 8 to tTop
   put tHeight - kPad - kDetailHeight into tBottom
   tkPlace "Messages", kPad, tTop, tRoom, tBottom - 8 - tTop
   -- (the time and the milliseconds keep their width)
   put tRoom - 30 into tLeft
   put round((tLeft - 150) * 0.46) into tColumn
   tkColumnsAt "Messages", "0," & tColumn & comma & (tLeft - 142) & comma & (tLeft - 46)
   mwSetWidths tColumn - 10 & comma & tLeft - 142 - tColumn - 10
   -- The message chosen
   tkPlace "detail", kPad, tBottom, tRoom, kDetailHeight
   put kPad + 14 into tLeft
   tkPlace "what", tLeft, tBottom + 10, tRoom - 28 - kTypeWidth, 20
   tkPlace "Message Type", tLeft + tRoom - 28 - kTypeWidth, tBottom + 12, kTypeWidth + 6, 18
   tkPlace "where", tLeft, tBottom + 30, tRoom - 28, 18
   tkPlace "Object Name", tLeft, tBottom + 48, tRoom - 28, 16
   put tLeft into tX
   repeat for each item tColumn in "edit,inspect,copy,without"
      tkPlace tColumn, tX, tBottom + 68, tkWidth(tColumn), 28
      add tkWidth(tColumn) + 8 to tX
   end repeat
   mwShowChosen
end tkLayout

-- The field for the words looked for; beside it, when the list does not
-- follow the newest, the button that makes it
private command mwPlaceFilter
   local tTop, tRoom
   put tkHeadHeight() + kPad into tTop
   put the width of me - 2 * kPad into tRoom
   if the visible of group "tk_newest" of me then
      subtract tkWidth("newest") + 8 from tRoom
      tkPlace "newest", kPad + tRoom + 8, tTop, tkWidth("newest"), 30
   end if
   tkPlace "filter", kPad, tTop, tRoom, 30
end mwPlaceFilter

-- The widths of the columns of the message and the object. Once they have
-- stopped changing the list is made again, with its words cut to them.
private command mwSetWidths pWidths
   if pWidths is sWidths then
      exit mwSetWidths
   end if
   put pWidths into sWidths
   put empty into sCuts
   if sShown is not empty and sRelist is empty then
      send "mwRelist" to me in 120 milliseconds
      put the result into sRelist
   end if
end mwSetWidths

on mwRelist
   put empty into sRelist
   if the mode of me is not 0 and not sChoosing then
      mwListAgain true
   end if
end mwRelist

-- The list, or the choices of what to leave out
private command mwShowView
   local tName
   lock screen
   repeat for each item tName in "filter,Messages,detail,what,where,Message Type,Object Name,edit,inspect,copy,without"
      tkShow tName, not sChoosing
   end repeat
   repeat for each item tName in "choices,choicesTitle,choicesKinds,IDE Messages,true,false,message,function,getProp,setProp,choicesNames,name,Add...,Suppressed Messages,Delete"
      tkShow tName, sChoosing
   end repeat
   mwShowNewest
   if sChoosing then
      set the label of button "Suppress..." of me to "Done"
      tkSetIcon "Suppress...", "check"
   else
      set the label of button "Suppress..." of me to "Leave Out"
      tkSetIcon "Suppress...", "filter"
   end if
   unlock screen
end mwShowView

################################################################################
#
# What the user does
#

on tkAction pName, pValue, pNumber
   switch pName
      case "Active"
         mwWatch pValue
         break
      case "Clear"
         clearMessages
         break
      case "Suppress..."
         put not sChoosing into sChoosing
         if sChoosing then
            mwReadChoices
            mwTickChoices
         end if
         mwShowView
         tkLayout
         if not sChoosing then
            mwListAgain
         end if
         break
      case "filter"
         put word 1 to -1 of pValue into sWanted
         mwListAgain
         break
      case "Messages"
         if pValue is a number then
            selectMessage pValue
         end if
         break
      case "newest"
         mwFollow
         break
      case "edit"
         mwEdit
         break
      case "inspect"
         mwInspect
         break
      case "copy"
         mwCopy
         break
      case "without"
         if sChosen is not empty then
            set the itemDelimiter to tab
            mwLeaveOut item 2 of sRows[sChosen]
         end if
         break
      case "name"
         break
      case "Add..."
         mwLeaveOut word 1 to -1 of the text of field "name" of me
         tkSetText "name", empty
         break
      case "Delete"
         mwListName the hilitedText of field "Suppressed Messages" of me
         break
      case "Suppressed Messages"
         tkEnable "Delete", pValue is a number
         break
      case "IDE Messages"
      case "true"
      case "false"
      case "message"
      case "function"
      case "getProp"
      case "setProp"
         mwKeepChoices
         break
   end switch
end tkAction

-- Return in the field for a name adds it
on returnInField
   if the short name of the target is "name" then
      tkAction "Add..."
   else
      pass returnInField
   end if
end returnInField

on enterInField
   if the short name of the target is "name" then
      tkAction "Add..."
   else
      pass enterInField
   end if
end enterInField

-- Escape empties the search, or goes back to the list
on tkEscape
   if sChoosing then
      tkAction "Suppress..."
   else if sWanted is not empty then
      tkSetText "filter", empty
      tkAction "filter", empty
   else
      pass tkEscape
   end if
end tkEscape

on mouseDoubleUp pButton
   if the short name of the target is "Messages" and pButton is 1 then
      mwEdit
   else
      pass mouseDoubleUp
   end if
end mouseDoubleUp

-- Stops and goes on. Stopped, the engine is not asked to tell of messages,
-- so scripts run as fast as with the window closed.
private command mwWatch pOn
   global gREVVerboseDebug
   set the messageMessages to (pOn is true or gREVVerboseDebug is true)
   if pOn is true then
      set the label of button "Active" of me to "Watching"
      put empty into sLastTime
   else
      set the label of button "Active" of me to "Paused"
   end if
   mwSay
end mwWatch

-- The long id of the chosen message's object, or empty when it is gone
private function mwObject
   local tObject
   if sChosen is empty then
      return empty
   end if
   set the itemDelimiter to tab
   put item 7 to -1 of sRows[sChosen] into tObject
   try
      if exists(tObject) then
         return tObject
      end if
   catch tObject
   end try
   return empty
end mwObject

private command mwEdit
   local tObject
   put mwObject() into tObject
   if tObject is not empty then
      edit the script of tObject
   end if
end mwEdit

private command mwInspect
   local tObject
   put mwObject() into tObject
   if tObject is not empty then
      oxtIDEOpenInspectorForObjects tObject
   end if
end mwInspect

-- The chosen message, or every one that is listed, as text with tabs
private command mwCopy
   local tText, tNumber
   if sChosen is not empty then
      put mwTextOf(sChosen) into tText
   else
      put "message" & tab & "type" & tab & "handled" & tab & "time" & tab & "milliseconds" & tab & "object" into tText
      repeat for each line tNumber in sShown
         put return & mwTextOf(tNumber) after tText
      end repeat
   end if
   set the clipboardData["text"] to tText
end mwCopy

private function mwTextOf pNumber
   local tRow
   put sRows[pNumber] into tRow
   set the itemDelimiter to tab
   return item 2 of tRow & tab & item 1 of tRow & tab & item 3 of tRow & tab & mwTime(item 5 of tRow) & tab & \
         item 6 of tRow & tab & item 7 to -1 of tRow
end mwTextOf

################################################################################
#
# What is left out
#

-- Reads the choices from the preferences, where the window before this one
-- kept them too
private command mwReadChoices
   put the suppressedMessages of stack "revPreferences" into sNotNames
   put the suppressedTypes of stack "revPreferences" into sNotTypes
   put the suppressedActions of stack "revPreferences" into sNotActions
   put the suppressIDE of stack "revPreferences" is true into sNotIDE
   -- (asked again now and then, as a stack can be given another name)
   put empty into sIDEStacks
end mwReadChoices

private command mwTickChoices
   local tName
   tkSetCheck "IDE Messages", sNotIDE
   repeat for each item tName in "true,false"
      tkSetCheck tName, tName is among the lines of sNotActions
   end repeat
   repeat for each item tName in "message,function,getProp,setProp"
      tkSetCheck tName, tName is among the lines of sNotTypes
   end repeat
   tkSetText "Suppressed Messages", sNotNames
   tkChoose "Suppressed Messages", empty
   tkEnable "Delete", false
end mwTickChoices

private command mwKeepChoices
   local tName, tActions, tTypes
   repeat for each item tName in "true,false"
      if the hilite of button tName of me then
         put tName & return after tActions
      end if
   end repeat
   repeat for each item tName in "message,function,getProp,setProp"
      if the hilite of button tName of me then
         put tName & return after tTypes
      end if
   end repeat
   set the suppressedActions of stack "revPreferences" to line 1 to -1 of tActions
   set the suppressedTypes of stack "revPreferences" to line 1 to -1 of tTypes
   set the suppressIDE of stack "revPreferences" to the hilite of button "IDE Messages" of me
   set the suppressedMessages of stack "revPreferences" to sNotNames
   mwReadChoices
end mwKeepChoices

-- Messages named pName are not listed from now on, and those in the list
-- go from it
private command mwLeaveOut pName
   if pName is empty then
      exit mwLeaveOut
   end if
   if pName is not among the lines of sNotNames then
      if sNotNames is not empty then
         put return after sNotNames
      end if
      put pName after sNotNames
      set the suppressedMessages of stack "revPreferences" to sNotNames
   end if
   tkSetText "Suppressed Messages", sNotNames
   if not sChoosing then
      mwListAgain
   end if
end mwLeaveOut

private command mwListName pName
   if pName is empty then
      exit mwListName
   end if
   set the wholeMatches to true
   get lineOffset(pName, sNotNames)
   if it > 0 then
      delete line it of sNotNames
      if the last char of sNotNames is return then
         delete the last char of sNotNames
      end if
   end if
   set the suppressedMessages of stack "revPreferences" to sNotNames
   mwTickChoices
end mwListName

################################################################################
#
# Recording
#

command suppressRecording pHow
   put pHow is 1 into sStopped
end suppressRecording

-- One message. The script that is watched waits while this runs, so it
-- notes the message and no more; mwFlush does the rest.
on recordMessage pType, pMessage, pTarget, pHandled
   local tNow, tSince
   if sStopped is true or the mode of me is 0 or not the hilite of button "Active" of me then
      exit recordMessage
   end if
   if pTarget ends with sOwnEnd or pMessage is among the lines of sNotNames or pType is among the lines of sNotTypes \
         or pHandled is among the lines of sNotActions then
      exit recordMessage
   end if
   if sNotIDE and mwIsOfIDE(pTarget) then
      exit recordMessage
   end if
   put the milliseconds into tNow
   if sLastTime is empty then
      put 0 into tSince
   else
      put tNow - sLastTime into tSince
   end if
   put tNow into sLastTime
   put pType & tab & pMessage & tab & pHandled & tab & the number of lines of the executionContexts - 2 & tab & tNow & \
         tab & tSince & tab & pTarget & return after sNew
   if sPending is empty then
      put tNow into sDrawnAt
      send "mwFlush" to me in kDrawAfter milliseconds
      put the result into sPending
   else if tNow - sDrawnAt > kDrawWhileBusy then
      -- (a long script that never pauses: no message sent in time comes)
      mwDraw
      put the milliseconds into sDrawnAt
   end if
end recordMessage

-- Is the object in one of the IDE's own windows? What is after the first
-- "of stack" says so, and is asked once.
private function mwIsOfIDE pObject
   local tStack, tError
   put char offset(" of stack ", pObject) to -1 of pObject into tStack
   if sIDEStacks[tStack] is empty then
      put false into sIDEStacks[tStack]
      try
         put oxtOKTarget(pObject) is true into sIDEStacks[tStack]
      catch tError
         -- (an object that is gone)
      end try
   end if
   return sIDEStacks[tStack]
end mwIsOfIDE

on mwFlush
   local tTold, tError
   put empty into sPending
   -- (what this does is not told: it would be for nothing)
   put the messageMessages into tTold
   set the messageMessages to false
   try
      mwDraw
      tkDrawCheck "Active"
   catch tError
      put empty into sNew
   end try
   set the messageMessages to tTold
end mwFlush

-- Puts what has come into the list
private command mwDraw
   local tNew, tRow, tText, tNumbers, tCount, tSaved
   if sNew is empty or the mode of me is 0 then
      exit mwDraw
   end if
   put sNew into tNew
   put empty into sNew
   if the milliseconds - sNamesAt > 1000 then
      put empty into sNames
      put the milliseconds into sNamesAt
      mwReadChoices
   end if
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   put 0 into tCount
   repeat for each line tRow in tNew
      add 1 to sLast
      put tRow into sRows[sLast]
      put mwLine(tRow) into sTexts[sLast]
      if sWanted is empty or mwFound(sLast) then
         put mwShort(sTexts[sLast]) & return after tText
         put sLast & return after tNumbers
         add 1 to tCount
      end if
   end repeat
   if sLast - sFirst >= kKeep + kSlack then
      repeat while sLast - sFirst >= kKeep
         delete variable sRows[sFirst]
         delete variable sTexts[sFirst]
         add 1 to sFirst
      end repeat
   end if
   if tCount > 0 then
      mwAddLines tText, tNumbers, tCount
   end if
   mwSay
   if tSaved is not empty and there is a stack tSaved then
      set the defaultStack to tSaved
   end if
end mwDraw

-- Adds lines at the end of the list, and takes as many from its beginning
-- as are more than kLines
private command mwAddLines pText, pNumbers, pCount
   local tHad, tGone, tScroll, tField, tLine
   put the long id of field "Messages" of me into tField
   put the number of lines of sShown into tHad
   put 0 into tGone
   if pCount > kLines then
      put (line - kLines to -1 of pText) & return into pText
      put (line - kLines to -1 of pNumbers) & return into pNumbers
      put kLines into pCount
   end if
   mwLookAtScroll tField
   lock screen
   lock messages
   put the hilitedLines of tField into tLine
   put the vScroll of tField into tScroll
   if tHad + pCount > kLines + 200 or (tHad > 0 and pCount is kLines) then
      put min(tHad, tHad + pCount - kLines) into tGone
      delete line 1 to tGone of sShown
      delete line 1 to tGone of field "Messages" of me
      put max(0, tScroll - tGone * the textHeight of tField) into tScroll
   end if
   put pNumbers after sShown
   delete the last char of pText
   if tHad - tGone > 0 then
      put return before pText
   end if
   put the number of chars of field "Messages" of me into tHad
   put pText after field "Messages" of me
   mwCentre tField, tHad + 1
   -- (a list whose text changes forgets the line that was chosen, or has
   -- another one)
   if tLine is not empty then
      subtract tGone from tLine
      if tLine < 1 then
         put empty into tLine
      end if
   end if
   tkChoose "Messages", tLine
   if sFollow is true then
      set the vScroll of tField to 10000000
   else
      set the vScroll of tField to tScroll
   end if
   put the vScroll of tField into sScrolledTo
   lkScrollSync "Messages_thumb"
   mwShowNewest
   if sChoosing is not true and not the enabled of button "copy" of me then
      -- (there is something to copy now)
      tkEnable "copy", true
   end if
   unlock messages
   unlock screen
end mwAddLines

-- The text in the middle of its lines (lkListCentre, for a part of it)
private command mwCentre pField, pFrom
   local tBounds, tRoom
   put measureText("Xg", pField, "bounds") into tBounds
   put (the textHeight of pField - (item 4 of tBounds - item 2 of tBounds)) div 2 into tRoom
   if tRoom > 0 and pFrom <= the number of chars of field "Messages" of me then
      set the textShift of char pFrom to -1 of pField to (- (tRoom + item 4 of tBounds))
   end if
end mwCentre

-- Has the user scrolled the list? Away from its end it stays where it is,
-- and back at the end it follows the newest again.
private command mwLookAtScroll pField
   local tAt, tEnd
   if sChosen is not empty then
      put false into sFollow
      exit mwLookAtScroll
   end if
   put the vScroll of pField into tAt
   if tAt is sScrolledTo then
      exit mwLookAtScroll
   end if
   put max(0, the formattedHeight of pField - the height of pField) into tEnd
   put tAt >= tEnd - 12 into sFollow
end mwLookAtScroll

private command mwShowNewest
   local tShown
   put sFollow is not true and sShown is not empty and sChoosing is not true into tShown
   if the visible of group "tk_newest" of me is not tShown then
      tkShow "newest", tShown
      if sChoosing is not true then
         mwPlaceFilter
      end if
   end if
end mwShowNewest

-- To the end of the list, with nothing chosen
private command mwFollow
   put empty into sChosen
   put true into sFollow
   lock screen
   lock messages
   tkChoose "Messages", empty
   set the vScroll of field "Messages" of me to 10000000
   put the vScroll of field "Messages" of me into sScrolledTo
   unlock messages
   mwShowChosen
   mwShowNewest
   tkScrollSync
   unlock screen
end mwFollow

-- The list made again from all that is kept: the words looked for, or what
-- is left out, have changed
-- (pStay true keeps the list where it is scrolled to)
private command mwListAgain pStay
   local tNumber, tText, tNumbers, tCount, tRow, tChosenLine, tScroll
   put the vScroll of field "Messages" of me into tScroll
   put 0 into tCount
   set the itemDelimiter to tab
   repeat with tNumber = sFirst to sLast
      put sRows[tNumber] into tRow
      if item 2 of tRow is among the lines of sNotNames or item 1 of tRow is among the lines of sNotTypes \
            or item 3 of tRow is among the lines of sNotActions then
         next repeat
      end if
      if sNotIDE and mwIsOfIDE(item 7 to -1 of tRow) then
         next repeat
      end if
      if sWanted is not empty and not mwFound(tNumber) then
         next repeat
      end if
      put tNumber & return after tNumbers
      add 1 to tCount
      if tNumber is sChosen then
         put tCount into tChosenLine
      end if
   end repeat
   if tCount > kLines then
      put (line - kLines to -1 of tNumbers) & return into tNumbers
      subtract tCount - kLines from tChosenLine
   end if
   repeat for each line tNumber in tNumbers
      put mwShort(sTexts[tNumber]) & return after tText
   end repeat
   delete the last char of tText
   lock screen
   put tNumbers into sShown
   tkSetText "Messages", tText
   lock messages
   if tChosenLine > 0 then
      tkChoose "Messages", tChosenLine
      if pStay is not true then
         set the vScroll of field "Messages" of me to max(0, (tChosenLine - 4) * the textHeight of field "Messages" of me)
      end if
   else
      put empty into sChosen
      tkChoose "Messages", empty
      if pStay is not true then
         put true into sFollow
      end if
   end if
   if sFollow then
      set the vScroll of field "Messages" of me to 10000000
   else if pStay is true then
      set the vScroll of field "Messages" of me to tScroll
   end if
   put the vScroll of field "Messages" of me into sScrolledTo
   unlock messages
   mwShowChosen
   mwShowNewest
   mwSay
   tkScrollSync
   unlock screen
end mwListAgain

-- Every word looked for is in the message's line or in its object's long id
private function mwFound pNumber
   local tWord, tIn
   put sTexts[pNumber] & tab & sRows[pNumber] into tIn
   repeat for each word tWord in sWanted
      if not (tIn contains tWord) then
         return false
      end if
   end repeat
   return true
end mwFound

command clearMessages
   mwForget
   if there is a field "Messages" of me then
      tkSetText "Messages", empty
      tkChoose "Messages", empty
      mwShowChosen
      mwShowNewest
      mwSay
      tkScrollSync
   end if
end clearMessages

private command mwForget
   put empty into sNew
   put empty into sRows
   put empty into sTexts
   put empty into sShown
   put 1 into sFirst
   put 0 into sLast
   put empty into sLastTime
   put empty into sChosen
   put true into sFollow
   put 0 into sScrolledTo
   put empty into sNames
   put 0 into sNamesAt
   put 0 into sDrawnAt
   put empty into sCuts
   if sPending is not empty then
      cancel sPending
      put empty into sPending
   end if
   if sRelist is not empty then
      cancel sRelist
      put empty into sRelist
   end if
end mwForget

################################################################################
#
# What a message looks like
#

-- Its line in the list: a mark (a disc when a script handled it, a ring
-- when none did), set in by how deep the call was; the object; the time;
-- and the milliseconds since the message before
private function mwLine pRow
   local tLine, tDepth
   set the itemDelimiter to tab
   put item 4 of pRow into tDepth
   if item 3 of pRow is true then
      put numToCodepoint(0x25CF) into tLine
   else
      put numToCodepoint(0x25CB) into tLine
   end if
   put "  " after tLine
   repeat min(12, max(0, tDepth)) times
      put "  " after tLine
   end repeat
   return tLine & mwSigned(item 1 of pRow, item 2 of pRow) & tab & mwName(item 7 to -1 of pRow) & tab & \
         mwTime(item 5 of pRow) & tab & item 6 of pRow
end mwLine

-- A line as the list shows it: the message and the object cut to their
-- columns, or the words after them would move to the next ones
private function mwShort pLine
   set the itemDelimiter to tab
   return mwCut(item 1 of pLine, 1) & tab & mwCut(item 2 of pLine, 2) & tab & item 3 to 4 of pLine
end mwShort

-- (the same few words come again and again, so each is measured once)
private function mwCut pText, pColumn
   local tCut
   put sCuts[pColumn & pText] into tCut
   if tCut is empty then
      set the itemDelimiter to comma
      put tkFit(pText, item pColumn of sWidths, the long id of field "Messages" of me) into tCut
      put tCut into sCuts[pColumn & pText]
   end if
   return tCut
end mwCut

-- The message with what it is: total() for a function, "getProp colour"
private function mwSigned pType, pMessage
   switch pType
      case "function"
         return pMessage & "()"
      case "getProp"
         return "getProp" && pMessage
      case "setProp"
         return "setProp" && pMessage
      case "before"
      case "after"
      case "private"
         return pType && pMessage
   end switch
   return pMessage
end mwSigned

-- An object by its name, if it has one that says more than its id
private function mwName pObject
   local tName
   if sNames[pObject] is not empty then
      return sNames[pObject]
   end if
   try
      if word 1 of pObject is "stack" then
         put "stack" && quote & the short name of pObject & quote into tName
      else
         put the abbreviated name of pObject into tName
      end if
   catch tName
      -- (the object is gone)
      put word 1 to 3 of pObject into tName
   end try
   replace return with space in tName
   replace tab with space in tName
   put tName into sNames[pObject]
   return tName
end mwName

-- The object and all it is in, by name: button "OK" of card "Main" of ...
private function mwPlace pObject
   local tPlace, tError
   try
      repeat 12 times
         if tPlace is not empty then
            put " of " after tPlace
         end if
         put mwName(pObject) after tPlace
         if word 1 of pObject is "stack" then
            exit repeat
         end if
         put the long owner of pObject into pObject
      end repeat
   catch tError
   end try
   return tPlace
end mwPlace

private command mwReadZone
   local tZone
   put the last word of the internet date into tZone
   put (char 2 to 3 of tZone * 60 + char 4 to 5 of tZone) * 60000 into sZone
   if char 1 of tZone is "-" then
      put - sZone into sZone
   end if
end mwReadZone

-- 14:05:27.083
private function mwTime pMilliseconds
   local tDay
   put (pMilliseconds + sZone) mod 86400000 into tDay
   return format("%02d:%02d:%02d.%03d", tDay div 3600000, (tDay div 60000) mod 60, (tDay div 1000) mod 60, tDay mod 1000)
end mwTime

-- The line under the window's name
private command mwSay
   local tText, tKept, tListed
   put sLast - sFirst + 1 into tKept
   put the number of lines of sShown into tListed
   if tKept is 0 then
      if the hilite of button "Active" of me then
         put "Waiting for a message" into tText
      else
         put "Nothing listed" into tText
      end if
   else
      put mwCount(tKept) into tText
      if tListed < tKept then
         put ", " & mwNumber(tListed) && "listed" after tText
      end if
   end if
   tkSay tText
end mwSay

private function mwCount pNumber
   if pNumber is 1 then
      return "1 message"
   end if
   return mwNumber(pNumber) && "messages"
end mwCount

-- 12,345
private function mwNumber pNumber
   local tText
   repeat while the number of chars of pNumber > 3
      put comma & char -3 to -1 of pNumber before tText
      delete char -3 to -1 of pNumber
   end repeat
   return pNumber & tText
end mwNumber

-- The message on line pLine of the list is chosen (selectMessage is its
-- name from before)
command selectMessage pLine
   local tNumber
   put line pLine of sShown into tNumber
   if tNumber is empty then
      exit selectMessage
   end if
   put tNumber into sChosen
   put false into sFollow
   mwShowChosen
   mwShowNewest
end selectMessage

private command mwShowChosen
   local tRow, tObject, tThere, tName, tText
   if sChoosing is true then
      exit mwShowChosen
   end if
   put sChosen is not empty and sRows[sChosen] is not empty into tThere
   if not tThere then
      set the text of field "what" of me to empty
      set the text of field "Message Type" of me to empty
      set the text of field "where" of me to "Choose a message to see its object here."
      set the text of field "Object Name" of me to empty
      tkEnable "edit", false
      tkEnable "inspect", false
      tkEnable "without", false
      tkEnable "copy", sShown is not empty
      exit mwShowChosen
   end if
   set the itemDelimiter to tab
   put sRows[sChosen] into tRow
   put item 7 to -1 of tRow into tObject
   set the text of field "what" of me to tkFit(mwSigned(item 1 of tRow, item 2 of tRow), the width of field "what" of me - 4, the long id of field "what" of me)
   -- (the engine says getprop and setprop)
   put item 1 of tRow into tText
   replace "prop" with "Prop" in tText
   if item 3 of tRow is true then
      put ", handled at " after tText
   else
      put ", not handled, at " after tText
   end if
   set the text of field "Message Type" of me to tText & mwTime(item 5 of tRow)
   set the text of field "where" of me to tkFit(mwPlace(tObject), the width of field "where" of me - 4, the long id of field "where" of me)
   set the text of field "Object Name" of me to tObject
   set the toolTip of field "where" of me to mwPlace(tObject)
   put mwObject() is not empty into tThere
   tkEnable "edit", tThere
   tkEnable "inspect", tThere
   tkEnable "without", true
   tkEnable "copy", true
end mwShowChosen
