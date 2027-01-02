script "MessageWatcherWindow"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- OXT-Beyond: the Message Watcher's window. The engine tells the IDE's
-- front script of each message, which hands it to recordMessage here; most
-- of these tests do the same, so that the list has these messages and no
-- others.

constant kWindow = "revMessageWatcher"
constant kUsers = "message watcher list test"
constant kPreferences = "suppressedMessages,suppressedTypes,suppressedActions,suppressIDE,cMessageWatcherRect"

local sSaved, sButton, sClipboard

on TestSetup
   local tName
   repeat for each item tName in kPreferences
      put the tName of stack "revPreferences" into sSaved[tName]
   end repeat
   set the suppressedMessages of stack "revPreferences" to "mouseMove"
   set the suppressedTypes of stack "revPreferences" to empty
   set the suppressedActions of stack "revPreferences" to empty
   set the suppressIDE of stack "revPreferences" to true
   set the cMessageWatcherRect of stack "revPreferences" to "457,430,853,680"
   create invisible stack kUsers
   set the defaultStack to kUsers
   create button "Save"
   put the long id of button "Save" of stack kUsers into sButton
   revIDEOpenPalette "message watcher"
   wait 100 milliseconds with messages
   -- (only what the tests record, and no name cut to its column)
   set the messageMessages to false
   set the width of stack kWindow to 1000
   dispatch "tkLayout" to stack kWindow
   dispatch "clearMessages" to stack kWindow
end TestSetup

on TestTeardown
   local tName
   if kWindow is among the lines of the openStacks then close stack kWindow
   set the messageMessages to false
   if there is a stack kUsers then delete stack kUsers
   repeat for each item tName in kPreferences
      set the tName of stack "revPreferences" to sSaved[tName]
   end repeat
end TestTeardown

-- As the front script hands a message on
private command __Record pType, pMessage, pHandled, pObject
   if pObject is empty then put sButton into pObject
   dispatch "recordMessage" to card 1 of stack kWindow with pType, pMessage, pObject, (pHandled is true)
end __Record

-- What the list shows, once it has been drawn
private function __List
   __Settle
   return the text of field "Messages" of stack kWindow
end __List

-- Until the window has drawn what it has put off for a moment. How long that
-- takes depends on what else the computer does.
private command __Settle
   local tLine, tLeft
   repeat 500 times
      wait 10 milliseconds with messages
      put empty into tLeft
      repeat for each line tLine in the pendingMessages
         if item 3 of tLine is among the items of "mwFlush,mwRelist" then
            put tLine into tLeft
            exit repeat
         end if
      end repeat
      if tLeft is empty then exit repeat
   end repeat
end __Settle

private command __Do pName, pValue
   dispatch "tkAction" to stack kWindow with pName, pValue
end __Do

-- The preference pName, as the other windows and the next session find it
private function __Kept pName
   return the pName of stack "revPreferences"
end __Kept

on TestWhatAMessageLooksLike
   local tList
   __Record "message", "mouseUp", true
   __Record "function", "total", true
   __Record "getProp", "cColor", false
   __Record "before", "mouseUp", true
   put __List() into tList
   TestDiagnostic tList
   set the itemDelimiter to tab
   TestAssert "a line for each", the number of lines of tList is 4
   TestAssert "a message by its name", word 2 to -1 of item 1 of line 1 of tList is "mouseUp"
   TestAssert "a function with its brackets", word 2 to -1 of item 1 of line 2 of tList is "total()"
   TestAssert "a getProp", word 2 to -1 of item 1 of line 3 of tList is "getProp cColor"
   TestAssert "a before handler", word 2 to -1 of item 1 of line 4 of tList is "before mouseUp"
   TestAssert "a disc when it was handled", char 1 of line 1 of tList is numToCodepoint(0x25CF)
   TestAssert "a ring when it was not", char 1 of line 3 of tList is numToCodepoint(0x25CB)
   TestAssert "its object", item 2 of line 1 of tList is "button" && quote & "Save" & quote
   TestAssert "the time", matchText(item 3 of line 1 of tList, "^[0-2][0-9]:[0-5][0-9]:[0-5][0-9][.][0-9]{3}$")
   TestAssert "nothing came before the first", item 4 of line 1 of tList is 0
   TestAssert "the milliseconds since the one before", item 4 of line 2 of tList is an integer
end TestWhatAMessageLooksLike

on TestItIsToldByTheEngine
   local tList, tLine, tMine
   set the script of stack kUsers to "on findMe" & return & "get findMyFunction()" & return & "end findMe" & return & "function findMyFunction" & return & "return 1" & return & "end findMyFunction"
   set the messageMessages to true
   dispatch "findMe" to stack kUsers
   set the messageMessages to false
   put __List() into tList
   set the itemDelimiter to tab
   repeat for each line tLine in tList
      if tLine contains "find" then put word 2 to -1 of item 1 of tLine & comma & char 1 of tLine & return after tMine
   end repeat
   TestDiagnostic tMine
   TestAssert "the message and the function it called, both handled", line 1 to -1 of tMine is \
         "findMe," & numToCodepoint(0x25CF) & return & "findMyFunction()," & numToCodepoint(0x25CF)
   TestAssert "nothing of the IDE's", not (tList contains "revMessageWatcher")
end TestItIsToldByTheEngine

on TestWhatIsLeftOut
   __Record "message", "mouseMove", false
   TestAssert "mouseMove is left out", __List() is empty
   __Record "message", "mouseUp", true, the long id of stack "revTools"
   TestAssert "the IDE's own windows are left out", __List() is empty
   __Record "message", "mouseUp", true, the long id of stack kWindow
   TestAssert "and its own", __List() is empty

   __Record "message", "mouseUp", true
   __Record "message", "mouseDown", false
   __Record "function", "total", true
   TestAssert "three are listed", the number of lines of __List() is 3
   __Do "Suppress..."
   TestAssert "the choices are seen in the window", the visible of field "Suppressed Messages" of stack kWindow and not the visible of field "Messages" of stack kWindow
   TestAssert "the IDE's box is ticked", the hilite of button "IDE Messages" of stack kWindow
   send "mouseUp" to button "false" of stack kWindow
   set the hilite of button "false" of stack kWindow to true
   send "mouseUp" to button "false" of stack kWindow
   TestAssert "messages that no script handled", __Kept("suppressedActions") is "false"
   set the hilite of button "function" of stack kWindow to true
   send "mouseUp" to button "function" of stack kWindow
   TestAssert "and functions", __Kept("suppressedTypes") is "function"
   __Do "Suppress..."
   TestAssert "the list is there again", the visible of field "Messages" of stack kWindow
   TestAssert "without them", the number of lines of __List() is 1 and __List() contains "mouseUp"
   __Record "function", "total", true
   __Record "message", "mouseDown", false
   TestAssert "nor new ones", the number of lines of __List() is 1
   __Do "Suppress..."
   set the hilite of button "function" of stack kWindow to false
   send "mouseUp" to button "function" of stack kWindow
   __Do "Suppress..."
   TestAssert "what was noted comes back", the number of lines of __List() is 2
end TestWhatIsLeftOut

on TestNamesThatAreLeftOut
   __Record "message", "mouseUp", true
   __Record "message", "keyDown", true
   get __List()
   dispatch "selectMessage" to stack kWindow with 2
   __Do "without"
   TestAssert "the chosen message's name is left out", __Kept("suppressedMessages") is "mouseMove" & return & "keyDown"
   TestAssert "and its messages go from the list", the number of lines of __List() is 1

   __Do "Suppress..."
   set the text of field "name" of stack kWindow to "  mouseUp "
   __Do "Add..."
   TestAssert "a name that is typed", __Kept("suppressedMessages") is "mouseMove" & return & "keyDown" & return & "mouseUp"
   TestAssert "the field is empty for the next", field "name" of stack kWindow is empty
   set the text of field "name" of stack kWindow to "mouseUp"
   __Do "Add..."
   TestAssert "the same again changes nothing", the number of lines of __Kept("suppressedMessages") is 3
   set the hilitedLines of field "Suppressed Messages" of stack kWindow to 2
   __Do "Delete"
   TestAssert "a name is taken out", __Kept("suppressedMessages") is "mouseMove" & return & "mouseUp"
   __Do "Suppress..."
   TestAssert "and its messages come back", the number of lines of __List() is 1 and __List() contains "keyDown"
end TestNamesThatAreLeftOut

on TestLookingForWords
   __Record "message", "mouseUp", true
   __Record "message", "openCard", true, the long id of stack kUsers
   __Record "function", "total", true
   get __List()
   __Do "filter", "TOT"
   TestAssert "part of a name, in any case", the number of lines of __List() is 1 and __List() contains "total()"
   __Do "filter", "save mouse"
   TestAssert "two words, of the message and of its object", the number of lines of __List() is 1 and __List() contains "mouseUp"
   __Record "message", "mouseDown", true
   __Record "message", "keyDown", true
   TestAssert "new ones are looked at too", the number of lines of __List() is 2 and line 2 of __List() contains "mouseDown"
   __Do "filter", empty
   TestAssert "all of them again", the number of lines of __List() is 5
end TestLookingForWords

on TestTheEscapeKey
   __Record "message", "mouseUp", true
   __Record "message", "mouseDown", false
   __Do "Suppress..."
   send "escapeKey" to button "Add..." of stack kWindow
   TestAssert "Escape goes back from the choices to the list", the visible of field "Messages" of stack kWindow \
         and not the visible of field "Suppressed Messages" of stack kWindow
   put "down" into field "filter" of stack kWindow
   __Do "filter", "down"
   TestAssert "one is looked for", the number of lines of __List() is 1
   send "escapeKey" to field "filter" of stack kWindow
   TestAssert "Escape takes back what was looked for", the text of field "filter" of stack kWindow is empty and the number of lines of __List() is 2
   dispatch "escapeKey" to field "filter" of stack kWindow
   TestAssert "and is nobody's after that", it is not "handled" and the mode of stack kWindow is not 0
end TestTheEscapeKey

on TestTheChosenMessage
   local i, tObject
   __Record "message", "mouseUp", true
   __Record "function", "total", false
   get __List()
   TestAssert "nothing is chosen: nothing to open", not the enabled of button "edit" of stack kWindow and not the enabled of button "inspect" of stack kWindow
   dispatch "selectMessage" to stack kWindow with 2
   dispatch "tkChoose" to stack kWindow with "Messages", 2
   TestAssert "its name", field "what" of stack kWindow is "total()"
   TestAssert "what kind it is, and whether a script handled it", field "Message Type" of stack kWindow begins with "function, not handled, at "
   TestAssert "its object's long id", field "Object Name" of stack kWindow is sButton
   TestAssert "its script can be opened", the enabled of button "edit" of stack kWindow
   repeat with i = 1 to 30
      __Record "message", "later" & i, true
   end repeat
   get __List()
   TestAssert "it stays chosen while others come", the hilitedLines of field "Messages" of stack kWindow is 2 and field "what" of stack kWindow is "total()"

   __Do "copy"
   set the itemDelimiter to tab
   put item -1 of the clipboardData["text"] into tObject
   TestAssert "it is copied with its object", item 1 to 3 of the clipboardData["text"] is "total" & tab & "function" & tab & "false" and tObject is sButton
   __Do "newest"
   TestAssert "the newest again, with nothing chosen", the hilitedLines of field "Messages" of stack kWindow is empty and not the enabled of button "edit" of stack kWindow
   __Do "copy"
   TestAssert "then all are copied, with a line of what is what", the number of lines of the clipboardData["text"] is 33 and line 1 of the clipboardData["text"] begins with "message" & tab & "type"
end TestTheChosenMessage

on TestAnObjectThatIsGone
   local tGone
   set the defaultStack to kUsers
   create button "Gone"
   put the long id of button "Gone" of stack kUsers into tGone
   __Record "message", "mouseUp", true, tGone
   delete button "Gone" of stack kUsers
   TestAssert "its message is listed", the number of lines of __List() is 1
   dispatch "selectMessage" to stack kWindow with 1
   TestAssert "but it cannot be opened", not the enabled of button "edit" of stack kWindow
   __Do "edit"
   __Do "inspect"
   TestAssert "its long id is still told", field "Object Name" of stack kWindow is tGone
end TestAnObjectThatIsGone

-- Words of the user's that could be taken for something else
on TestNamesWithMarksInThem
   local tList
   set the defaultStack to kUsers
   set the name of button "Save" of stack kUsers to "a" & tab & "b" & return & "c, d"
   __Record "message", "mouseUp", true
   __Record "message", "mouseDown", true
   put __List() into tList
   TestDiagnostic tList
   set the itemDelimiter to tab
   TestAssert "each message has one line", the number of lines of tList is 2
   TestAssert "and its four columns", the number of items of line 1 of tList is 4 and item 2 of line 1 of tList contains "a b" and item 2 of line 1 of tList contains "c, d"
end TestNamesWithMarksInThem

on TestStoppedAndOnAgain
   __Do "Active", false
   TestAssert "stopped, the engine is not asked to tell", not the messageMessages
   set the hilite of button "Active" of stack kWindow to false
   __Record "message", "mouseUp", true
   TestAssert "and nothing is noted", __List() is empty
   set the hilite of button "Active" of stack kWindow to true
   __Do "Active", true
   TestAssert "on again", the messageMessages
   set the messageMessages to false
   dispatch "clearMessages" to stack kWindow
   dispatch "suppressRecording" to stack kWindow with 1
   __Record "message", "mouseUp", true
   TestAssert "a script can hold it up", __List() is empty
   dispatch "suppressRecording" to stack kWindow with 0
   __Record "message", "mouseUp", true
   TestAssert "and let it go on", the number of lines of __List() is 1
end TestStoppedAndOnAgain

-- As the shortcut of the IDE's for it does
on TestClear
   __Record "message", "mouseUp", true
   get __List()
   send "mouseUp" to button "clear" of stack kWindow
   TestAssert "nothing is listed", __List() is empty
   __Record "message", "mouseUp", true
   send "mouseUp" to button "clear" of stack kWindow
   TestAssert "nor what was not drawn yet", __List() is empty
end TestClear

-- More messages than it keeps: the newest are there, and the window goes on
on TestVeryManyMessages
   local i, tList, tTime
   put the milliseconds into tTime
   repeat with i = 1 to 12500
      __Record "message", "many" & i, true
   end repeat
   put __List() into tList
   TestDiagnostic "12,500 messages in" && the milliseconds - tTime && "ms"
   TestAssert "the newest is the last", line -1 of tList contains "many12500"
   TestAssert "the list is no longer than it may be", the number of lines of tList <= 2200 and the number of lines of tList >= 2000
   __Do "filter", "many3"
   TestAssert "the oldest are not kept", not (__List() contains ("many300" & tab))
   __Do "filter", "many5001"
   TestAssert "but more than are listed", __List() contains "many5001"
end TestVeryManyMessages

on TestWhereItOpens
   local tRect
   set the rect of stack kWindow to "100,120,700,620"
   close stack kWindow
   TestAssert "its place is kept", __Kept("cMessageWatcherRect") is "100,120,700,620"
   TestAssert "closed, the engine is not asked to tell", not the messageMessages
   TestAssert "and nothing of it is waiting", not (the pendingMessages contains "mwFlush")
   revIDEOpenPalette "message watcher"
   wait 50 milliseconds with messages
   put the rect of stack kWindow into tRect
   TestDiagnostic tRect && "on a screen of" && the screenRect
   TestAssert "and it opens as large again", item 3 of tRect - item 1 of tRect is 600 and item 4 of tRect - item 2 of tRect is 500
   -- (an engine without a screen puts it where that would end)
   if the screenRect is not "0,0,0,0" then
      TestAssert "in the same place", tRect is "100,120,700,620"
   end if
   TestAssert "watching", the messageMessages and the hilite of button "Active" of stack kWindow
   set the messageMessages to false
end TestWhereItOpens

-- The controls that are seen and are over another one, or out of the window
-- (a label begins four points above its words: lkLabel)
private function __Meet
   local tName, tNames, tRect, tRects, tOne, tTwo, tMeet, i, j
   put 0 into i
   repeat for each item tName in "Active,Clear,Suppress...,filter,Messages,newest,what,Message Type,where,Object Name,edit,inspect,copy,without,choicesTitle,choicesKinds,IDE Messages,true,false,message,function,getProp,setProp,choicesNames,name,Add...,Suppressed Messages,Delete"
      if there is a button tName of stack kWindow then
         if not the visible of button tName of stack kWindow or not the visible of the owner of button tName of stack kWindow then next repeat
         put the rect of button tName of stack kWindow into tRect
      else
         if not the visible of field tName of stack kWindow then next repeat
         put the rect of field tName of stack kWindow into tRect
      end if
      if item 1 of tRect < 0 or item 2 of tRect < 0 or item 3 of tRect > the width of stack kWindow or item 4 of tRect > the height of stack kWindow then
         put tName && "is out of the window" & return after tMeet
      end if
      add 1 to i
      put tName into tNames[i]
      put tRect into tRects[i]
   end repeat
   repeat with i = 1 to the number of elements of tRects - 1
      repeat with j = i + 1 to the number of elements of tRects
         put tRects[i] into tOne
         put tRects[j] into tTwo
         if min(item 3 of tOne, item 3 of tTwo) > max(item 1 of tOne, item 1 of tTwo) and min(item 4 of tOne, item 4 of tTwo) - max(item 2 of tOne, item 2 of tTwo) > 4 then
            put tNames[i] && "and" && tNames[j] & return after tMeet
         end if
      end repeat
   end repeat
   return tMeet
end __Meet

on TestItsWordsHaveRoom
   local tWords, tLine, tView, tSize, tBad
   put the long id of stack (item 1 to -3 of the filename of this me & "/_windowwords.livecodescript") into tWords
   insert the script of tWords into back
   __Record "message", "mouseUp", true
   get __List()
   dispatch "selectMessage" to stack kWindow with 1
   repeat for each item tSize in "560 440,484 340"
      lock messages
      set the width of stack kWindow to word 1 of tSize
      set the height of stack kWindow to word 2 of tSize
      unlock messages
      repeat for each item tView in "list,choices"
         if the visible of field "Messages" of stack kWindow is not (tView is "list") then __Do "Suppress..."
         dispatch "tkLayout" to stack kWindow
         put empty into tBad
         repeat for each line tLine in wordsWithoutRoom(kWindow)
            -- (a button's formatted size has room for its picture twice)
            if not matchText(tLine, "Watching|From the IDE|andled by|commands|calls") then put tLine & return after tBad
         end repeat
         if tBad is not empty then TestDiagnostic tSize && tView & ":" && tBad
         TestAssert "the words have room," && tSize && tView, tBad is empty
         put __Meet() into tBad
         if tBad is not empty then TestDiagnostic tSize && tView & ":" && tBad
         TestAssert "each has a place of its own in the window," && tSize && tView, tBad is empty
      end repeat
   end repeat
   remove the script of tWords from back
end TestItsWordsHaveRoom
