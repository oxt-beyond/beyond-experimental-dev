script "MessageBoxRowWords"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- OXT-Beyond: the words in the Message Box's lists (front scripts, back
-- scripts, stacks in use and pending messages) and in its strip. A long
-- name ran into the number of lines beside it, a pending message was cut
-- off in the middle of a letter, and the names stood lower than their
-- numbers. On a Mac the name of the stack in the strip stood higher than
-- its picture.

constant kStack = "TestMessageBoxRowWords"
constant kLong = "net.example.a-library-with-quite-a-long-name.for-the-message-box"
constant kHost = "TestMessageBoxHost"

local sBox, sPending

on TestSetup
   local tKind
   put empty into sPending
   put revIDEPaletteToStackName("message box") into sBox
   lock messages
   create invisible stack kStack
   -- (what the rows call is in the Message Box's own behavior; the lists
   -- themselves are not here, so nothing is to be brought up to date)
   set the behavior of stack kStack to the behavior of stack sBox
   set the script of stack kStack to "on oxtIDEUpdateStacksInUse" & return & "end oxtIDEUpdateStacksInUse" & return & \
         "on oxtIDEPendingMessagesRefresh" & return & "end oxtIDEPendingMessagesRefresh"
   set the width of stack kStack to 700
   set the defaultStack to kStack
   -- (a copy of what the lists copy for each of their rows)
   repeat for each item tKind in "frontScriptsRow,stacksRow,pendingMessagesRow"
      copy group tKind of card "templates" of stack sBox to card 1 of stack kStack
   end repeat
   copy group "Stacks" of card "Single Line" of stack sBox to card 1 of stack kStack
   go invisible stack kStack
   unlock messages
end TestSetup

on TestTeardown
   if sPending is not empty then cancel sPending
   lock messages
   if there is a stack kStack then
      set the behavior of stack kStack to empty
      delete stack kStack
   end if
   if there is a stack kLong then
      if kLong is among the lines of the stacksInUse then stop using stack kLong
      delete stack kLong
   end if
   unlock messages
end TestTeardown

-- The row pKind with pName in it, pLines the number of lines of its script
-- and pParents that of its behavior's ("-": it has none), pWidth wide
private function __Row pKind, pName, pLines, pParents, pWidth
   local tRow, tData
   put the long id of group pKind of card 1 of stack kStack into tRow
   if pKind is "stacksRow" then
      put pName into tData["library stack"]
      put pLines into tData["script lines"]
      put pParents into tData["behavior script lines"]
   else if pKind is "frontScriptsRow" then
      put "stack" && quote & pName & quote & comma & the long id of stack kStack & comma & pLines & comma & pParents into tData
   else
      put pName into tData
   end if
   dispatch "FillInData" to tRow with tData, 1
   dispatch "LayoutControl" to tRow with "0,40," & pWidth & ",64"
   return tRow
end __Row

-- The field that a row of the kind has its words in, and what they are
private function __Words pKind
   switch pKind
      case "frontScriptsRow"
         return "control name"
      case "stacksRow"
         return "stack name"
      default
         return "message"
   end switch
end __Words

private function __Whole pKind, pName
   if pKind is "frontScriptsRow" then return "stack" && quote & pName & quote
   return pName
end __Whole

on TestALongNameEndsBeforeItsNumbers
   local tKind, tParents, tWidth, tRow, tField, tNumber, tWhole, tShown, tFull, tCut
   repeat for each item tKind in "frontScriptsRow,stacksRow"
      repeat for each item tParents in "-,12345"
         put 0 into tFull
         put 0 into tCut
         repeat for each item tWidth in "200,300,420,690"
            put __Row(tKind, kLong, 2277, tParents, tWidth) into tRow
            put the long id of field __Words(tKind) of tRow into tField
            put __Whole(tKind, kLong) into tWhole
            put the text of tField into tShown
            put the left of field "scriptLines" of tRow into tNumber
            if tParents is not "-" then
               TestAssert tKind && tWidth & ": the behavior's lines are shown", the visible of field "behaviorScriptLines" of tRow
               put the left of field "behaviorScriptLines" of tRow into tNumber
            end if
            TestDiagnostic tKind && tWidth && tParents & ":" && tShown && the rect of tField && tNumber
            TestAssert tKind && tWidth && tParents & ": the name ends before the number", the right of tField <= tNumber
            TestAssert tKind && tWidth && tParents & ": and has room for what is shown of it", \
                  the formattedWidth of tField <= the width of tField
            if tShown is tWhole then
               add 1 to tFull
               TestAssert tKind && tWidth && tParents & ": a whole name needs no tooltip", the tooltip of tField is empty
            else
               add 1 to tCut
               TestAssert tKind && tWidth && tParents & ": it ends in an ellipsis", \
                     the last char of tShown is numToCodepoint(8230) and tWhole begins with char 1 to -2 of tShown
               TestAssert tKind && tWidth && tParents & ": as late as there is room", __OneMoreIsTooMany(tField, tWhole)
               TestAssert tKind && tWidth && tParents & ": and the tooltip is the whole name", the tooltip of tField is tWhole
            end if
         end repeat
         TestAssert tKind && tParents & ": both were seen, a whole name and one that is cut off", tFull > 0 and tCut > 0
      end repeat
   end repeat
end TestALongNameEndsBeforeItsNumbers

-- Whether the field would be too narrow with one more letter
private function __OneMoreIsTooMany pField, pWhole
   local tShown, tWidth
   put the text of pField into tShown
   set the text of pField to char 1 to the number of chars of tShown of pWhole & numToCodepoint(8230)
   put the formattedWidth of pField into tWidth
   set the text of pField to tShown
   -- (the field is as wide as its words; what it could have is up to the
   -- number at its right)
   return tWidth > the width of pField
end __OneMoreIsTooMany

-- A row that is made wider has its whole name again, and one with another
-- name nothing of the first
on TestARowIsFilledAndLaidOutAgain
   local tKind, tRow, tField
   repeat for each item tKind in "frontScriptsRow,stacksRow"
      put __Row(tKind, kLong, 5, "-", 200) into tRow
      put the long id of field __Words(tKind) of tRow into tField
      TestAssert tKind & ": too narrow for the name", the text of tField is not __Whole(tKind, kLong)
      dispatch "LayoutControl" to tRow with "0,40,690,64"
      TestAssert tKind & ": made wider it has the whole name", the text of tField is __Whole(tKind, kLong) and the tooltip of tField is empty
      dispatch "LayoutControl" to tRow with "0,40,200,64"
      put __Row(tKind, "short", 5, "-", 200) into tRow
      TestAssert tKind & ": another name", the text of tField is __Whole(tKind, "short") and the tooltip of tField is empty
   end repeat
end TestARowIsFilledAndLaidOutAgain

on TestAPendingMessageEndsBeforeItsNumber
   local tMessage, tRow, tField, tShown, tWidth
   put "12345,1798313181.966294," & "aMessageWithALongName" & comma & the long id of button "Open Stacks" of card 1 of stack kStack into tMessage
   repeat for each item tWidth in "260,420"
      put __Row("pendingMessagesRow", tMessage, 0, "-", tWidth) into tRow
      put the long id of field "message" of tRow into tField
      put the text of tField into tShown
      TestDiagnostic tWidth && tShown && the rect of tField
      TestAssert "at" && tWidth & ": the message ends in an ellipsis", the last char of tShown is numToCodepoint(8230) and tMessage begins with char 1 to -2 of tShown
      TestAssert "at" && tWidth & ": before its number", the right of tField <= the left of field "scriptLines" of tRow
      TestAssert "at" && tWidth & ": and has room for what is shown", the formattedWidth of tField <= the width of tField
      TestAssert "at" && tWidth & ": the tooltip is the whole message", the tooltip of tField is tMessage
   end repeat
end TestAPendingMessageEndsBeforeItsNumber

-- What a click does goes by the whole name, not by what is shown of it
on TestAClickOnARowWithACutName
   local tRow, tData, tName
   lock messages
   create invisible stack kLong
   set the defaultStack to kStack
   start using stack kLong
   unlock messages
   put line 1 of the stacksInUse into tName
   TestAssert "the stack is in use", tName is kLong
   put __Row("stacksRow", kLong, 5, "-", 200) into tRow
   TestAssert "its name is cut off", the text of field "stack name" of tRow is not kLong
   dispatch "mouseUp" to button "remove selected" of tRow with 1
   TestAssert "its button takes it out of use", kLong is not among the lines of the stacksInUse
end TestAClickOnARowWithACutName

on TestAClickOnAPendingMessageThatIsCut
   local tLine, tRow
   send "aMessageOfTheMessageBoxTestThatNeverComesAsItIsCancelled" to me in 1000 seconds
   put the result into sPending
   repeat for each line tLine in the pendingMessages
      if item 1 of tLine is sPending then exit repeat
   end repeat
   TestAssert "the message waits", item 1 of tLine is sPending
   -- (so narrow that not even its number is whole)
   put __Row("pendingMessagesRow", tLine, 0, "-", 110) into tRow
   TestDiagnostic the text of field "message" of tRow
   TestAssert "it is cut off", the text of field "message" of tRow is not tLine
   dispatch "mouseUp" to button "remove selected" of tRow with 1
   TestAssert "its button cancels it", sPending is not among the items of __PendingIDs()
end TestAClickOnAPendingMessageThatIsCut

private function __PendingIDs
   local tLine, tIDs
   repeat for each line tLine in the pendingMessages
      put item 1 of tLine & comma after tIDs
   end repeat
   return tIDs
end __PendingIDs

-- The words of a row stand on one line with its numbers. (Those are in the
-- middle of the row in the fonts that the IDE has on each system.)
on TestARowsWordsAreLevel
   local tKind, tRow, tWords, tNumber
   repeat for each item tKind in "frontScriptsRow,stacksRow,pendingMessagesRow"
      if tKind is "pendingMessagesRow" then
         put __Row(tKind, "1,2,H," & the long id of stack kStack, 0, "-", 420) into tRow
      else
         put __Row(tKind, "H", 5, "-", 420) into tRow
      end if
      set the text of field __Words(tKind) of tRow to "H"
      set the text of field "scriptLines" of tRow to "1"
      put __RowsOf(the long id of field __Words(tKind) of tRow) into tWords
      put __RowsOf(the long id of field "scriptLines" of tRow) into tNumber
      TestDiagnostic tKind & ":" && tWords && "and" && tNumber
      TestAssert tKind & ": the name and the number stand on one line", item 2 of tWords is item 2 of tNumber
   end repeat
end TestARowsWordsAreLevel

-- The first and the last row of the card that something of the field is
-- drawn in
private function __RowsOf pField
   local tDrawn
   set the opaque of pField to false
   put line 1 of __Drawn(pField) into tDrawn
   return (item 1 of tDrawn + the top of pField) & comma & (item 2 of tDrawn + the top of pField)
end __RowsOf

-- The strip on a Mac: the stack's name 2 points lower than the engine puts
-- it there, its picture where it was. (Here the engine draws the words in
-- the button's middle, so they are 2 points under it afterwards.)
on TestTheStacksNameOnAMac
   local tScript, tPart, tButton, tSize, tPicture, tHeight, tBefore, tAfter, i
   put the script of stack (the behavior of stack sBox) into tScript
   put "private command __LevelStackName" into tPart
   put char offset(tPart, tScript) to (offset("end __LevelStackName", tScript) + 19) of tScript into tScript
   TestAssert "the script has the part for the Mac", tScript contains "the platform"
   replace "private command" with "command" in tScript
   put tScript into tAfter
   replace "the platform" with quote & "MacOS" & quote in tScript
   TestAssert "it leaves every other system as it was", tAfter contains "if the platform is not" && quote & "MacOS" & quote && "then exit"

   lock messages
   set the defaultStack to kStack
   create button kHost
   set the script of button kHost of card 1 of stack kStack to tScript
   unlock messages
   put the long id of button "Open Stacks" of card 1 of stack kStack into tButton
   set the label of tButton to "H"
   -- (the strip's three heights and the size of the picture in each)
   repeat for each line tSize in "10 21" & return & "12 25" & return & "14 30"
      put empty into tPicture
      repeat with i = 1 to the number of images of group "Stacks" of card 1 of stack kStack
         if the height of image i of group "Stacks" of card 1 of stack kStack is word 1 of tSize then
            put the long id of image i of group "Stacks" of card 1 of stack kStack into tPicture
         end if
      end repeat
      put word 2 of tSize into tHeight
      TestAssert "a strip of" && tHeight & ": it has a picture", tPicture is not empty
      set the borderWidth of tButton to 2
      set the iconGravity of tButton to empty
      set the margins of tButton to 4
      set the icon of tButton to the short id of tPicture
      set the height of tButton to tHeight
      -- (as wide as the Message Box makes it, positionOpenStacksButton)
      set the width of tButton to the formattedWidth of tButton + 18
      put __Drawn(tButton) into tBefore
      dispatch "__LevelStackName" to button kHost of card 1 of stack kStack with tButton, tPicture
      set the width of tButton to the formattedWidth of tButton + 18
      put __Drawn(tButton) into tAfter
      TestDiagnostic tHeight & ": before" && tBefore & ", after" && tAfter && the margins of tButton
      TestAssert "a strip of" && tHeight & ": the picture stays where it was", line 1 of tBefore is line 1 of tAfter
      TestAssert "a strip of" && tHeight & ": the name is 2 points lower", item 1 of line 2 of tAfter is item 1 of line 2 of tBefore + 2 \
            and item 2 of line 2 of tAfter is item 2 of line 2 of tBefore + 2
      TestAssert "a strip of" && tHeight & ": and as far from the picture", item 3 of line 2 of tAfter is item 3 of line 2 of tBefore
      TestAssert "a strip of" && tHeight & ": and whole", item 2 of line 2 of tAfter < tHeight
   end repeat
end TestTheStacksNameOnAMac

-- What is drawn of a control: line 1 what is at its left up to the first
-- gap (a button's picture), line 2 the rest (its label), each as the first
-- and the last row and the first column that have something
private function __Drawn pControl
   local tPixels, tMask, tWidth, tHeight, x, y, tColumns, tPart, tTop, tBottom, tLeft, tSplit, tFrom, tTo, tResult
   put the width of pControl into tWidth
   put the height of pControl into tHeight
   lock messages
   set the defaultStack to kStack
   import snapshot from pControl
   -- (it is not opaque: what is not drawn is transparent)
   put the alphaData of last image of card 1 of stack kStack into tPixels
   delete last image of card 1 of stack kStack
   unlock messages
   repeat with x = 0 to tWidth - 1
      repeat with y = 0 to tHeight - 1
         if byteToNum(byte y * tWidth + x + 1 of tPixels) > 60 then put true into tColumns[x][y]
      end repeat
   end repeat
   put 0 into tSplit
   repeat while tColumns[tSplit] is empty and tSplit < tWidth
      add 1 to tSplit
   end repeat
   repeat while tColumns[tSplit] is not empty and tSplit < tWidth
      add 1 to tSplit
   end repeat
   repeat with tPart = 1 to 2
      put tHeight into tTop
      put -1 into tBottom
      put empty into tLeft
      put 0 into tFrom
      put tSplit - 1 into tTo
      if tPart is 2 then
         put tSplit into tFrom
         put tWidth - 1 into tTo
      end if
      repeat with x = tFrom to tTo
         repeat for each key y in tColumns[x]
            put min(tTop, y) into tTop
            put max(tBottom, y) into tBottom
            if tLeft is empty then put x into tLeft
         end repeat
      end repeat
      put tTop & comma & tBottom & comma & tLeft & return after tResult
   end repeat
   return tResult
end __Drawn
