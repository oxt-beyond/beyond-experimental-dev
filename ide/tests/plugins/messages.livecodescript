script "IDEPluginsMessages"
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

-- OXT-Beyond: the messages that Plugin Settings offers, each of them when
-- what it says happens: a plugin that is open and asks for it is told. The
-- one for another tool came only when the browse tool was the one before, as
-- the IDE's shortcuts took it while they were in front.

constant kPlugin = "TestPluginMessages"
constant kStack = "TestPluginMessagesStack"

local sTools, sLoaded, sTool, sFile, sShutDown

on TestSetup
   global gREVShutDownList, gTestPluginsTold
   local tInfo, tName, tScript
   put the mainStacks into sLoaded
   put the tool into sTool
   put gREVShutDownList into sShutDown
   put the long id of stack (item 1 to -3 of the filename of this me & "/_toolwindows.livecodescript") into sTools
   insert the script of sTools into back
   waitForStartedIDE
   put the tempName into sFile
   choose pointer tool
   create invisible stack kStack
   set the defaultStack to kStack
   create button "One"
   create button "Two"
   -- the plugin, which asks for all of them and writes down what it is told
   put "global gTestPluginsTold" & return into tScript
   repeat for each item tName in "revSelectedObjectChanged,revNewTool,revNameChanged,revIDChanged,revMoveControl,revResizeControl,revEditScript,revPreOpenStack,revPreOpenCard,revResumeStack,revChangeWindowSize,revSaveStackRequest,revCloseStack,revShutdown"
      put true into tInfo[tName]
      if tName is "revChangeWindowSize" then
         -- (it is asked for by this name, and comes by another)
         put "revResizeStack" into tName
      end if
      put "on" && tName && "p1, p2" & return & "put word 1 to -1 of (" & quote & tName & quote && "&& p1 && p2) & return after gTestPluginsTold" & return & "end" && tName & return after tScript
   end repeat
   create invisible stack kPlugin
   set the customProperties["cREVLoadInfo"] of stack kPlugin to tInfo
   set the script of stack kPlugin to tScript
   palette stack kPlugin
   send "oxtCloseUpdate" to stack "revFrontScriptLibrary"
   set the defaultStack to kStack
   toplevel stack kStack
   wait 300 milliseconds with messages
   put empty into gTestPluginsTold
end TestSetup

on TestTeardown
   global gREVShutDownList, gREVShutDown
   local tStack
   lock messages
   repeat for each item tStack in kPlugin & comma & kStack & comma & "TestPluginMessagesNew"
      if tStack is among the lines of the mainStacks then
         delete stack tStack
      end if
   end repeat
   unlock messages
   if there is a file sFile then
      delete file sFile
   end if
   send "oxtCloseUpdate" to stack "revFrontScriptLibrary"
   put sShutDown into gREVShutDownList
   put false into gREVShutDown
   choose sTool
   remove the script of sTools from back
   lock messages
   if "TestToolWindows" is not among the lines of sLoaded and "TestToolWindows" is among the lines of the mainStacks then
      delete stack "TestToolWindows"
   end if
   unlock messages
end TestTeardown

-- What the plugin was told since the last time, without what comes by the way
-- Waits until the plugin has been told pName, for 10 seconds at the most
private command __WaitFor pName
   global gTestPluginsTold
   local tUntil
   put the milliseconds + 10000 into tUntil
   repeat while the milliseconds < tUntil and not (return & gTestPluginsTold contains return & pName)
      wait 20 milliseconds with messages
   end repeat
   -- (what comes with it)
   wait 100 milliseconds with messages
end __WaitFor

private function __Told pName
   global gTestPluginsTold
   local tLine, tTold
   wait 10 milliseconds with messages
   repeat for each line tLine in gTestPluginsTold
      if word 1 of tLine is pName then
         put tLine & return after tTold
      end if
   end repeat
   put empty into gTestPluginsTold
   return line 1 to -1 of tTold
end __Told

private command __AssertSame pWhat, pIs, pShould
   local tSame
   put ("x" & pIs) is ("x" & pShould) into tSame
   if not tSame then
      TestDiagnostic "is:" && pIs
      TestDiagnostic "should be:" && pShould
   end if
   TestAssert pWhat, tSame
end __AssertSame

on TestAnotherTool
   get __Told("revNewTool")
   choose browse tool
   __AssertSame "from the pointer to the browse tool", __Told("revNewTool"), "revNewTool"
   choose pointer tool
   __AssertSame "and back", __Told("revNewTool"), "revNewTool"
   choose button tool
   __AssertSame "and to one that makes an object", __Told("revNewTool"), "revNewTool"
   -- the IDE's own libraries get it too
   TestAssert "the shortcuts are before the stack's scripts while it is edited", the frontScripts contains "revshortcutslibrary"
   choose browse tool
   TestAssert "and behind them while it is used", not (the frontScripts contains "revshortcutslibrary") and the backScripts contains "revshortcutslibrary"
   choose pointer tool
   TestAssert "and before them again", the frontScripts contains "revshortcutslibrary"
end TestAnotherTool

on TestObjects
   local tId
   select button "One" of stack kStack
   -- (the IDE says it a moment later, and on a busy computer that is longer)
   __WaitFor "revSelectedObjectChanged"
   TestAssert "something else is selected", __Told("revSelectedObjectChanged") is not empty
   set the name of button "One" of stack kStack to "Three"
   __AssertSame "another name, and the one before", __Told("revNameChanged"), "revNameChanged Three One"
   put the id of button "Two" of stack kStack into tId
   set the id of button "Two" of stack kStack to tId + 500
   __AssertSame "the ID before, and another", __Told("revIDChanged"), "revIDChanged" && tId && tId + 500
   send "moveControl" to button "Two" of stack kStack
   __AssertSame "one is moved", __Told("revMoveControl"), "revMoveControl"
   send "resizeControl" to button "Two" of stack kStack
   __AssertSame "one gets another size", __Told("revResizeControl"), "revResizeControl"
end TestObjects

on TestStacks
   local tAll
   send "resumeStack" to card 1 of stack kStack
   __AssertSame "a window comes to the front", __Told("revResumeStack"), "revResumeStack"
   set the height of stack kStack to the height of stack kStack + 40
   wait 100 milliseconds with messages
   TestAssert "a window gets another size", line 1 of __Told("revResizeStack") is "revResizeStack"
   set the defaultStack to kStack
   create card
   go to card 1 of stack kStack
   TestAssert "a card opens", line 1 of __Told("revPreOpenCard") is "revPreOpenCard"
   -- (a new stack is open from the start, so that it has to be closed first)
   create invisible stack "TestPluginMessagesNew"
   close stack "TestPluginMessagesNew"
   wait 200 milliseconds with messages
   get __Told("revCloseStack")
   get __Told("revPreOpenStack")
   toplevel stack "TestPluginMessagesNew"
   wait 200 milliseconds with messages
   put line 1 of __Told("revPreOpenStack") into tAll
   close stack "TestPluginMessagesNew"
   __AssertSame "a stack opens, and is closed", tAll & comma & line 1 of __Told("revCloseStack"), "revPreOpenStack,revCloseStack"
   save stack kStack as sFile
   get __Told("revSaveStackRequest")
   oxtIDESaveStack the long id of stack kStack
   __AssertSame "a stack is going to be saved", line 1 of __Told("revSaveStackRequest"), "revSaveStackRequest"
end TestStacks

on TestTheScriptEditor
   local tTold, tObject
   edit the script of button "Two" of stack kStack
   wait 300 milliseconds with messages
   put __Told("revEditScript") into tTold
   __AssertSame "a script is opened", word 1 of tTold, "revEditScript"
   put word 2 to -1 of tTold into tObject
   __AssertSame "and whose it is", the long id of tObject, the long id of button "Two" of stack kStack
   close stack (the short name of oxtScriptEditorMain())
end TestTheScriptEditor

on TestTheIDEQuits
   global gREVShutDownList
   local tStack, tEdited
   repeat for each line tStack in the mainStacks
      if oxtIDEStackIsEdited(tStack) then
         put tStack & space after tEdited
      end if
   end repeat
   __AssertSame "nothing has to be saved first", tEdited, empty
   if tEdited is not empty then
      -- (it would ask, and wait for an answer)
      exit TestTheIDEQuits
   end if
   put empty into gREVShutDownList
   send "oxtCheckQuit" to stack "revBackScriptLibrary"
   __AssertSame "the plugin is told", __Told("revShutdown"), "revShutdown"
end TestTheIDEQuits
