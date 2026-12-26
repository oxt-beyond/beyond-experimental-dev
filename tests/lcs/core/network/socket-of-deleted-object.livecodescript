script "CoreNetworkSocketOfDeletedObject"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
A socket belongs to the object whose script has opened it, and closes when that object is
deleted: at once, and not when the handler has ended that deleted it. A script can see by it
when the engine gives back the memory of an object. A handler that runs on, such as the loop
of a game, makes and deletes thousands of them, and each has to go.
*/

constant kStack = "CoreNetworkSocketOfDeletedObjectStack"
constant kOther = "CoreNetworkSocketOfDeletedObjectOther"

local sPort, sOldInterface

on TestSetup
   -- a browser's page cannot listen on a socket
   TestSkipIf "platform", "HTML5"
   -- the server engine does not watch its sockets
   TestSkipIf "environment", "server"

   put the defaultNetworkInterface into sOldInterface
   accept connections on port 0 with message "gotOne"
   put it into sPort

   create invisible stack kStack
end TestSetup

on TestTeardown
   local tSocket
   if there is a stack kOther then delete stack kOther
   if there is a stack kStack then delete stack kStack
   repeat for each line tSocket in the openSockets
      close socket tSocket
   end repeat
   if sOldInterface is not empty then
      set the defaultNetworkInterface to sOldInterface
   end if
   wait 20 milliseconds with messages
end TestTeardown

on gotOne pSocket
end gotOne

-- pObject opens a socket. The name of that
private function _Opened pObject
   local tSocket
   put "127.0.0.1:" & sPort & "|" & the number of lines of the openSockets into tSocket
   set the script of pObject to "command openOne pSocket" & return & \
         "open socket to pSocket" & return & "end openOne"
   dispatch "openOne" to pObject with tSocket
   if tSocket is not among the lines of the openSockets then
      throw "the socket did not open:" && the result
   end if
   return tSocket
end _Opened

-- The socket of pObject is closed soon after pStatement, which has ' for a quote, and MINE and
-- OTHER for the names of the two stacks
private command _Goes pDescription, pObject, pStatement
   local tSocket, tEnd
   put _Opened(pObject) into tSocket
   replace "'" with quote in pStatement
   replace "MINE" with quote & kStack & quote in pStatement
   replace "OTHER" with quote & kOther & quote in pStatement
   -- (send script has to have an end of the line)
   do pStatement & return
   put the milliseconds + 2000 into tEnd
   repeat while tSocket is among the lines of the openSockets and the milliseconds < tEnd
      wait 5 milliseconds with messages
   end repeat
   TestAssert pDescription, tSocket is not among the lines of the openSockets
end _Goes

on TestControls
   local tKind
   repeat for each item tKind in "button,field,graphic,image,scrollbar,player,EPS,group"
      set the defaultStack to kStack
      do "create" && tKind && quote & "it" & quote
      _Goes "delete" && tKind, the long id of it, "delete" && tKind && "'it'"
   end repeat
end TestControls

on TestCardsAndStacks
   set the defaultStack to kStack
   create card "it"
   _Goes "delete card", the long id of it, "delete card 'it' of stack MINE"

   create invisible stack kOther
   _Goes "delete stack", the long id of stack kOther, "delete stack OTHER"

   create invisible stack kOther
   set the mainStack of stack kOther to kStack
   _Goes "delete a substack", the long id of stack kOther, "delete stack OTHER"
end TestCardsAndStacks

on TestWhatIsInIt
   set the defaultStack to kStack
   create group "it"
   create button "in" in group "it"
   _Goes "a button in the group", the long id of it, "delete group 'it'"

   create card "it"
   create button "in"
   _Goes "a button on the card", the long id of button "in" of card "it" of stack kStack, \
         "delete card 'it' of stack MINE"

   create invisible stack kOther
   set the defaultStack to kOther
   create button "in"
   set the defaultStack to kStack
   _Goes "a button in the stack", the long id of button "in" of card 1 of stack kOther, \
         "delete stack OTHER"

   create invisible stack kOther
   _Goes "a card of the stack", the long id of card 1 of stack kOther, "delete stack OTHER"
end TestWhatIsInIt

on TestSeveral
   local tOne
   set the defaultStack to kStack
   create button "a"
   create button "b"
   put _Opened(the long id of button "a") into tOne
   _Goes "two in one command, the second one", the long id of button "b", \
         "delete button 'a' and button 'b'"
   TestAssert "   and the first one", tOne is not among the lines of the openSockets

   -- the second time it is not there
   create button "a"
   _Goes "one that is named twice", the long id of button "a", \
         "try" & return & "delete button 'a' and button 'a'" & return & "catch tError" & return & "end try"
   TestAssert "   is deleted", there is not a button "a"
end TestSeveral

on TestCut
   -- (With -ui there is no clipboard on Linux)
   set the defaultStack to kStack
   create button "it"
   copy button "it"
   if the clipboardData["objects"] is empty then
      throw "SKIP test needs a clipboard"
   end if
   _Goes "cut button", the long id of button "it", "cut button 'it'"

   create button "a"
   create button "b"
   _Goes "cut two of them", the long id of button "a", \
         "cut button 'a' and button 'b'"

   create card "it"
   _Goes "cut card", the long id of it, "cut card 'it' of stack MINE"
end TestCut

-- A statement that is sent to an object may be what deletes it, or what it is on
on TestSentStatements
   set the defaultStack to kStack
   create button "it"
   _Goes "a control", the long id of it, "send script 'delete me' to button 'it'"

   create group "it"
   create button "in" in group "it"
   _Goes "the group of the control", the long id of it, \
         "send script 'delete the owner of me' to button 'in' of group 'it'"

   create group "it"
   create button "in" in group "it"
   _Goes "the control with its group", the long id of button "in" of group "it", \
         "send script 'delete the owner of me' to button 'in' of group 'it'"

   create card "it"
   _Goes "a card", the long id of it, "send script 'delete me' to card 'it' of stack MINE"

   create card "it"
   create button "in"
   _Goes "the control with its card", the long id of button "in" of card "it" of stack kStack, \
         "send script 'delete the owner of me' to button 'in' of card 'it' of stack MINE"

   create invisible stack kOther
   _Goes "a stack", the long id of stack kOther, "send script 'delete me' to stack OTHER"
end TestSentStatements

-- A clip's own handler can delete the stack that the clip is in. The clip has to stay in
-- memory until that handler is done, and the stack with it, but no longer
on TestAClipDeletesItsStack
   local tKind, tType, tHow, tFile, tClip, tScript
   put the tempName & ".wav" into tFile
   -- (a sound of one sample; a video clip takes any file)
   put binaryEncode("a4Ia4a4IssIIssa4Is", "RIFF", 38, "WAVE", "fmt ", \
         16, 1, 1, 8000, 16000, 2, 16, "data", 2, 0) into url ("binfile:" & tFile)
   repeat for each item tType in "getProp,setProp,function,on"
      put tType && "gone" & return & "delete stack" && quote & kOther & quote & return \
            & "end gone" & return after tScript
   end repeat
   repeat for each item tKind in "audioClip,videoClip"
      put tKind && "1 of stack OTHER" into tClip
      repeat for each line tHow in "get the gone of" && tClip & return & \
            "set the gone of" && tClip && "to 1" & return & \
            "get value('gone()', the long id of" && tClip & ")" & return & \
            "dispatch 'gone' to" && tClip
         create invisible stack kOther
         set the defaultStack to kOther
         create button "in"
         do "import" && tKind && "from file tFile"
         do "set the script of" && tKind && "1 to tScript"
         _Goes tHow, the long id of button "in" of card 1 of stack kOther, tHow
      end repeat
   end repeat
   delete file tFile
end TestAClipDeletesItsStack
