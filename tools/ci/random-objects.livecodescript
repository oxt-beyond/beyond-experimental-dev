script "Runner"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- Run by tools/ci/random_programs.py: the programs of random_objects.py.
-- $RANDOM_PROGRAMS is a file with them, each after a line "@@@ number how". A program is
-- a list of statements. Each is run on its own, so that the others are run as well when it
-- throws an error, and with the stack "S" as the defaultStack. "when closeCard in card 2:" in
-- front of one gives the card a handler that runs it, and "during 3:" is for "during(3, x)" and
-- "later 3" in others. What each program gives is
-- written to stdout after a line "### number": a line for each statement, then what is in
-- the stacks, how the cards are drawn after another one was there, and what is in the
-- stacks when "S" comes from the file that it was saved in.

local sOut, sFile, sPicture
local sHandled, sDuring, sDepth, sTurns, sDialogs

on startup
   local tAll, tProgram, tError
   try
      set the typingRate to 0
      set the dragSpeed to 0
      set the moveSpeed to 0
      put textDecode(url ("binfile:" & $RANDOM_PROGRAMS), "utf-8") into tAll
      put $RANDOM_PROGRAMS & ".stack" into sFile
      -- (The first cut in a process with -ui does nothing, and "go back" goes to this stack
      -- once it was open. This is that one, so that it is the same for every program)
      makeAll
      cut button "B" of card 1 of stack "S"
      go stack "Runner"
      set the lineDelimiter to return & "@@@ "
      repeat for each line tProgram in tAll
         if tProgram is empty then next repeat
         runOne tProgram
      end repeat
   catch tError
      write "The programs were not run:" && tError & return to stderr
      quit 2
      exit startup
   end try
   removeFile
   quit 0
end startup

private command runOne pProgram
   local tNumber, tLine
   set the lineDelimiter to return
   put word 1 of line 1 of pProgram into tNumber
   delete line 1 of pProgram
   put tNumber into url ("binfile:" & $RANDOM_PROGRAMS & ".at")
   write return & "### " & tNumber & return to stdout
   put empty into sOut
   put empty into sHandled
   put empty into sDuring
   put 0 into sDepth
   put 0 into sTurns
   put 0 into sDialogs
   makeAll
   repeat for each line tLine in pProgram
      switch word 1 of tLine
         case "when"
         case "passing"
            addHandler tLine
            break
         case "during"
            put word 3 to -1 of tLine into sDuring[char 1 to -2 of word 2 of tLine]
            break
         default
            runStatement tLine
      end switch
   end repeat
   tell "left", state()
   put 0 into sTurns
   runStatement "unlock screen|undo|go card 2 of stack 'S'|go card 1 of stack 'S'|wait 0 milliseconds with messages"
   tell "drawn", looks()
   runStatement "save stack 'S' as sFile|lock messages|delete stack 'S'|unlock messages|go stack sFile"
   tell "read", state()
   removeAll
   write textEncode(sOut, "utf-8") to stdout
end runOne

-- pLine: "when closeCard in card 2: delete card 1", with "passing" in the place of "when"
-- if the handler passes the message
private command addHandler pLine
   local tWords, tMessage, tObject, tNumber, tPass, tError
   put char 1 to (offset(": ", pLine) - 1) of pLine into tWords
   put word 2 of tWords into tMessage
   put the number of elements of sHandled + 1 into tNumber
   put char (offset(": ", pLine) + 2) to -1 of pLine into sHandled[tNumber]
   put word 4 to -1 of tWords into tObject
   replace "'" with quote in tObject
   if word 1 of tWords is "passing" then put "pass" && tMessage & return into tPass
   try
      do "put the long id of" && tObject && "into tObject"
      set the script of tObject to the script of tObject & return & "on" && tMessage & return & \
            "dispatch" && quote & "handle" & quote && "to stack" && quote & "Runner" & quote && "with" && \
            tNumber & ", the long id of me" & return & tPass & "end" && tMessage
      tell "ok", the result
   catch tError
      tell "error", item 1 of line 1 of tError
   end try
end addHandler

-- What a handler of the program does, in the middle of what the engine is doing
on handle pNumber, pItself
   local tStatement
   put sHandled[pNumber] into tStatement
   replace "itself" with pItself in tStatement
   runWithin "handler" && pNumber, tStatement
end handle

-- A value in a statement, and what is done when the engine asks for it
function during pNumber, pValue
   runWithin "during" && pNumber, sDuring[pNumber]
   return pValue
end during

on later pNumber
   send "doLater" && pNumber to me in 0 milliseconds
   return empty
end later

on doLater pNumber
   runWithin "later" && pNumber, sDuring[pNumber]
end doLater

private command runWithin pWhat, pStatement
   local tStack
   -- (It can come to itself again)
   if pStatement is empty or sDepth > 2 or sTurns > 30 then exit runWithin
   add 1 to sDepth
   add 1 to sTurns
   put the defaultStack into tStack
   tell "within", pWhat
   runStatement pStatement
   if there is a stack tStack then set the defaultStack to tStack
   subtract 1 from sDepth
end runWithin

private command runStatement pStatement
   local tError, tOut, tIsDialog
   if there is a stack "S" then
      set the defaultStack to "S"
   else
      set the defaultStack to "Nowhere"
   end if
   put word 1 of pStatement is among the items of "modal,sheet" into tIsDialog
   if tIsDialog then
      add 1 to sDialogs
      send "endDialog" to me in 0 milliseconds
   end if
   replace "'" with quote in pStatement
   replace "|" with return in pStatement
   try
      do pStatement
      put the result into tOut
      if tOut is an array then put "array" into tOut
      tell "ok", tOut
   catch tError
      tell "error", item 1 of line 1 of tError
   end try
   if not tIsDialog then exit runStatement
   subtract 1 from sDialogs
   if sDialogs > 0 then exit runStatement
   cancelAll "endDialog"
end runStatement

private command cancelAll pMessages
   local tMessage
   repeat for each line tMessage in the pendingMessages
      if item 3 of tMessage is among the items of pMessages then cancel item 1 of tMessage
   end repeat
end cancelAll

-- "modal" and "sheet" go on once the stack is closed (12 is the mode of one that is iconic)
on endDialog
   local tStack
   repeat for each line tStack in the openStacks
      -- (A program can give two stacks the same name. The one that is found then may be closed.
      -- It gets another name, so that the next turn finds the one that is open)
      if the mode of stack tStack is 0 then
         lock messages
         set the name of stack tStack to tStack & "2"
         unlock messages
      else if the mode of stack tStack is among the items of "5,6,12" then
         close stack tStack
      end if
   end repeat
   send "endDialog" to me in 10 milliseconds
   -- (The number of that message is no result of the statement)
   return empty
end endDialog

-- What a program changes: the stacks "S", with its substack "Sub", and "T"
private command makeAll
   local tName
   removeAll
   set the randomSeed to 1
   lock messages
   create stack "Nowhere"
   set the defaultStack to "Nowhere"
   -- What was ungrouped comes back with the next "group"
   set the name of the templateGroup to "new"
   repeat until tName is "new"
      create button
      group button 1
      put the short name of group 1 into tName
      delete group 1
   end repeat
   reset the templateGroup
   create stack "S"
   set the defaultStack to "S"
   set the rect of stack "S" to 20,20,340,320
   create field "F"
   set the rect of field "F" to 10,10,210,110
   set the htmlText of field "F" to "<p>one <b>two</b> three</p>" & \
         "<p listStyle=disc>aleph " & numToCodepoint(1488) & " next</p>" & \
         "<p>tab" & tab & "stop" & tab & "here</p><p></p>" & \
         "<p>last <a>link</a> is a longer line, that wraps in the field, since it has so many words</p>"
   create field "G"
   set the rect of field "G" to 10,120,210,150
   put "gee" into field "G"

   create image "I"
   set the rect of image "I" to 220,10,284,58
   set the imageData of image "I" to the imageData of image "I"
   create graphic "P"
   set the style of graphic "P" to "polygon"
   set the points of graphic "P" to "225,65" & return & "270,70" & return & "250,100" & return & "225,65"

   create button "B"
   create group "outer"
   create button "low" in group "outer"
   create group "inner" in group "outer"
   create button "deep" in group "inner"
   create group "bg"
   create button "bb" in group "bg"
   create field "text" in group "bg"
   set the sharedText of field "text" to false
   set the backgroundBehavior of group "bg" to true
   create group "none"
   create button "shared" in group "none"
   set the backgroundBehavior of group "none" to true
   remove background "none" from card 1

   repeat for each item tName in "Popup,Option,Combo,Tabs"
      create button tName
      set the style of button tName to "menu"
      set the text of button tName to "one" & return & "two" & return & tab & "under" & return & "-" & return & "(three"
      set the height of button tName to 20
   end repeat
   set the menuMode of button "Popup" to "popup"
   set the menuMode of button "Option" to "option"
   set the menuMode of button "Combo" to "comboBox"
   set the menuMode of button "Tabs" to "tabbed"
   create scrollbar "V"
   create group "Bar"
   create button "File" in group "Bar"
   set the style of button "File" to "menu"
   set the menuMode of button "File" to "pulldown"
   set the text of button "File" to "Open/O" & return & "Quit"

   create card "Two"
   create button "top"
   create image "J"
   create card "Three"
   go card 1

   create stack "T"
   create button "bt" in card 1 of stack "T"
   create stack "Sub"
   create button "bs" in card 1 of stack "Sub"
   set the mainStack of stack "Sub" to "S"
   close stack "T"
   close stack "Sub"
   close stack "Nowhere"
   unlock messages
   put empty into sPicture
   removeFile
end makeAll

-- Nothing that a program has left is there for the next one
private command removeAll
   local tStack, tName
   cancelAll "doLater,endDialog"
   set the defaultStack to "Runner"
   lock messages
   if the mode of stack "Runner" is not 0 then close stack "Runner"
   stop editing
   unlock screen
   repeat for each item tName in "Stack,Card,Group,Button,Field,Image,Graphic,Scrollbar,Player"
      do "reset the template" & tName
   end repeat
   choose browse tool
   -- ("reset paint" has others)
   set the grid to true
   set the gridSize to 4
   repeat for each line tStack in the mainStacks
      if tStack is among the items of "Runner,Home" then next repeat
      set the defaultStack to tStack
      stop editing
      closeMenus
      set the defaultStack to "Runner"
      set the cantDelete of stack tStack to false
      delete stack tStack
   end repeat
   set the lockMenus to false
   try
      set the clipboardData to empty
   catch tStack
      -- (0.2.10 has no clipboard without windows)
   end try
   unlock messages
end removeAll

-- A menu that is open holds the defaultStack. It takes the key while its button has the focus
private command closeMenus
   local tButton
   type numToChar(27)
   repeat with tButton = 1 to the number of buttons of this card
      if the style of button tButton of this card is "menu" and the focusedObject is not empty then
         focus on button tButton of this card
         type numToChar(27)
      end if
   end repeat
end closeMenus

private command removeFile
   try
      if there is a file sFile then delete file sFile
   end try
end removeFile

-- What is in the stacks: each object, with some of its properties, and a digest of all of them
private function state
   local tOut, tStack, tCard, tControl
   repeat for each line tStack in "S" & return & "Sub" & return & "T"
      if there is not a stack tStack then next repeat
      put return & object(the long id of stack tStack) after tOut
      repeat with tCard = 1 to the number of cards of stack tStack
         put return & object(the long id of card tCard of stack tStack) after tOut
         repeat with tControl = 1 to the number of controls of card tCard of stack tStack
            put return & object(the long id of control tControl of card tCard of stack tStack) after tOut
         end repeat
      end repeat
   end repeat
   return tOut & return & "open:" && the openStacks & return & "selected:" && the selectedObject & return & \
         "chunk:" && the selectedChunk & return & "focused:" && the focusedObject
end state

private function object pId
   local tError
   try
      return the abbreviated name of pId && "id" && the short id of pId && "number" && the number of pId && \
            "at" && the rect of pId && digest(shown(the properties of pId))
   catch tError
      -- (There can be another stack "S" by now, and no object with this id is in it)
      return "error" && item 1 of line 1 of tError
   end try
end object

private function shown pValue
   local tKeys, tKey, tOut
   if pValue is not an array then return pValue
   put the keys of pValue into tKeys
   sort lines of tKeys
   repeat for each line tKey in tKeys
      put tKey & "=" & shown(pValue[tKey]) & ";" after tOut
   end repeat
   return "{" & tOut & "}"
end shown

-- How the cards are drawn
private function looks
   local tOut, tCard, tPicture, tError
   if there is not a stack "S" then return "nothing"
   repeat with tCard = 1 to min(3, the number of cards of stack "S")
      try
         export snapshot from card tCard of stack "S" to tPicture as paint
         put space & digest(tPicture) after tOut
      catch tError
         put space & "error" && item 1 of line 1 of tError after tOut
      end try
   end repeat
   return tOut
end looks

private function digest pValue
   -- (The folder has another name each time)
   replace sFile with "FILE" in pValue
   replace the defaultFolder with "FOLDER" in pValue
   return char 1 to 10 of base64Encode(md5Digest(textEncode(pValue, "utf-8")))
end digest

private command tell pWhat, pValue
   put pWhat & ": " & pValue & return after sOut
end tell
