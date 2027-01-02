script "IDEPluginsWindow"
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

-- OXT-Beyond: the window of Plugin Settings: what it says of each plugin,
-- that what is changed is kept in the plugin and heard by the IDE at once,
-- and that looking at the plugins changes none of them.

constant kWindow = "revPlugInEditor"
constant kName = "TestPlugin"
-- The one in the folder of the IDE that the tests look at
constant kOfTheIDE = "App Browser"

local sFolder, sElsewhere, sTools, sLoaded, sTool, sAtFirst

on TestSetup
   global gTestPluginsTold
   put empty into gTestPluginsTold
   put the mainStacks into sLoaded
   put the tool into sTool
   put the long id of stack (item 1 to -3 of the filename of this me & "/_toolwindows.livecodescript") into sTools
   insert the script of sTools into back
   waitForStartedIDE
   keepPreferences
   put oxtEnvironmentUserPluginsPath() into sFolder
   if there is no folder sFolder then
      create folder sFolder
   end if
   put the tempName into sElsewhere
   create folder sElsewhere
   __Make __Mine("TestPluginA"), "TestPluginA"
   __Make __Mine("TestPluginB"), "TestPluginB", "load=startup mode=modeless revNewTool=true revMouseMove=true"
   put "script" && quote & "TestPluginS" & quote & return & "on openStack" & return & "end openStack" & return into url ("file:" & sFolder & "/TestPluginS.livecodescript")
   oxtIDESetPreference "cPluginSettingsSection", __Mine("TestPluginA")
   put __AllFiles() into sAtFirst
   __Open
end TestSetup

on TestTeardown
   local tStack, tFile, tFolder, tPlace
   if kWindow is among the lines of the openStacks then
      close stack kWindow
   end if
   lock messages
   repeat for each line tStack in the mainStacks
      if tStack is kWindow or tStack begins with kName then
         delete stack tStack
      end if
   end repeat
   unlock messages
   repeat for each item tPlace in "1,2"
      put item tPlace of (sFolder & comma & sElsewhere) into tFolder
      repeat for each line tFile in files(tFolder)
         if tFile begins with kName then
            delete file (tFolder & slash & tFile)
         end if
      end repeat
   end repeat
   if the platform is among the items of "MacOS,Linux" then
      -- (links that point nowhere are not among the files)
      get shell("rm -f '" & sFolder & "'/" & kName & "*")
   end if
   delete folder sElsewhere
   answerNoMore
   putPreferencesBack
   oxtIDEUpdatePlugins
   send "oxtCloseUpdate" to stack "revFrontScriptLibrary"
   choose sTool
   remove the script of sTools from back
   lock messages
   if "TestToolWindows" is not among the lines of sLoaded and "TestToolWindows" is among the lines of the mainStacks then
      delete stack "TestToolWindows"
   end if
   unlock messages
end TestTeardown

-- A stack in a file, with what it says of itself as a plugin: items of
-- key=value
private command __Make pFile, pName, pInfo, pScript
   local tPart, tInfo
   set the itemDelimiter to "="
   repeat for each word tPart in pInfo
      put item 2 of tPart into tInfo[item 1 of tPart]
   end repeat
   lock messages
   create invisible stack pName
   set the customProperties["cREVLoadInfo"] of stack pName to tInfo
   set the script of stack pName to pScript
   save stack pName as pFile
   delete stack pName
   unlock messages
end __Make

private function __Mine pName
   return sFolder & slash & pName & ".oxtstack"
end __Mine

private function __Other pName
   return sElsewhere & slash & pName & ".oxtstack"
end __Other

-- What is in a plugin's file
private function __InFile pFile, pKey
   local tValue, tThere
   lock messages
   put the mainStacks into tThere
   put the cREVLoadInfo[pKey] of stack pFile into tValue
   if the short name of stack pFile is not among the lines of tThere then
      delete stack pFile
   end if
   unlock messages
   return tValue
end __InFile

-- Every plugin's file, as it is
private function __AllFiles
   local tFile, tAll
   repeat for each line tFile in oxtIDEGetAllPlugins()
      if there is a file tFile then
         put tFile & tab & the md5Digest of url ("binfile:" & tFile) & return after tAll
      end if
   end repeat
   return tAll
end __AllFiles

private command __Open
   oxtIDEOpenPalette "plugin preferences"
   __Settle
end __Open

-- Until what was put off for a moment is done
private command __Settle
   local tLine, tLeft
   repeat 500 times
      wait 10 milliseconds with messages
      put empty into tLeft
      repeat for each line tLine in the pendingMessages
         if item 3 of tLine is among the items of "plKeepNow,lkEnterStep" or item 3 of tLine begins with "ideMessageSend" then
            put tLine into tLeft
            exit repeat
         end if
      end repeat
      if tLeft is empty then exit repeat
   end repeat
end __Settle

private command __Say pName, p1, p2, p3, p4, p5, p6
   set the defaultStack to kWindow
   dispatch pName to stack kWindow with p1, p2, p3, p4, p5, p6
end __Say

private function __Kit pName, p1, p2
   set the defaultStack to kWindow
   dispatch function pName to stack kWindow with p1, p2
   return the result
end __Kit

-- The name that the window has for a plugin
private function __Key pName
   local tNumber
   repeat with tNumber = 1 to 60
      if there is a button ("nav_p" & tNumber) of stack kWindow and the label of button ("nav_p" & tNumber) of stack kWindow is pName then
         return "p" & tNumber
      end if
   end repeat
   return empty
end __Key

-- The plugins that the sidebar has, from the top
private function __Listed
   local tNumber, tAll, tNames, tLine
   repeat with tNumber = 1 to 60
      if there is a button ("nav_p" & tNumber) of stack kWindow then
         put the top of button ("nav_p" & tNumber) of stack kWindow & tab & the label of button ("nav_p" & tNumber) of stack kWindow & return after tAll
      end if
   end repeat
   sort lines of tAll numeric by word 1 of each
   set the itemDelimiter to tab
   repeat for each line tLine in tAll
      put item 2 of tLine & comma after tNames
   end repeat
   return char 1 to -2 of tNames
end __Listed

private function __Chosen pRow
   return __Kit("tkChosen", pRow)
end __Chosen

private function __IsOn pRow
   return the hilite of button pRow of stack kWindow
end __IsOn

private function __Words pField
   local tWords
   put the text of field pField of stack kWindow into tWords
   replace numToCodepoint(8203) with empty in tWords
   return tWords
end __Words

private function __CanBe pRow
   return __Kit("tkCanFocus", pRow) is true
end __CanBe

-- As a click does it
private command __Click pName
   local tObj
   set the defaultStack to kWindow
   put the long id of button pName of stack kWindow into tObj
   if the style of tObj is "checkbox" then
      set the hilite of tObj to not the hilite of tObj
   end if
   send "mouseUp" to tObj
end __Click

private command __Pick pName, pNumber
   set the defaultStack to kWindow
   send "menuPick" && pNumber to button pName of stack kWindow
end __Pick

-- What the IDE knows of a plugin
private function __Known pName
   local tAll, tKey, tWords
   put oxtIDEPlugins() into tAll
   repeat for each item tKey in "menu,startup,shutdown"
      if tAll[pName][tKey] is true then
         put tKey & space after tWords
      end if
   end repeat
   return word 1 to -1 of tWords
end __Known

private command __AssertSame pWhat, pIs, pShould
   local tSame
   put ("x" & pIs) is ("x" & pShould) into tSame
   if not tSame then
      repeat for each line pIs in pIs
         TestDiagnostic "is:" && pIs
      end repeat
      repeat for each line pShould in pShould
         TestDiagnostic "should be:" && pShould
      end repeat
   end if
   TestAssert pWhat, tSame
end __AssertSame

private command __AssertNone pWhat, pWrong
   local tLine
   repeat for each line tLine in pWrong
      TestDiagnostic pWhat & ":" && tLine
   end repeat
   TestAssert pWhat, pWrong is empty
end __AssertNone

on TestWhatItBeginsWith
   local tA, tB
   put __Key("TestPluginA") into tA
   __AssertSame "its name", the label of stack kWindow, "Plugin Settings"
   TestAssert "the plugins of the IDE and of the user, by name", kOfTheIDE is among the items of __Listed() and __Listed() contains "TestPluginA,TestPluginB,TestPluginS"
   __AssertSame "the one that was in front last time", __Kit("skSection"), tA
   __AssertSame "its page", __Words("sk_title") & return & __Words("sk_about"), "TestPluginA" & return & "In the folder of your plugins"
   __AssertSame "what one is set to that says nothing", __Chosen(tA & "_when") & comma & __Chosen(tA & "_as") & comma & __IsOn(tA & "_menu"), "When you choose it,A palette,true"
   TestAssert "it is in the menu anyway", not __CanBe(tA & "_menu")
   __AssertSame "its file", __Words(tA & "_path"), __Mine("TestPluginA")
   __AssertSame "and that it has the settings", __Words(tA & "_kept"), "In the plugin itself"
   put __Key("TestPluginB") into tB
   __Click "nav_" & tB
   __AssertSame "another", __Chosen(tB & "_when") & comma & __Chosen(tB & "_as") & comma & __IsOn(tB & "_menu"), "When the IDE starts,A window,false"
   TestAssert "it can be in the menu too", __CanBe(tB & "_menu")
   TestAssert "the message it gets, and one it does not", __IsOn(tB & "_m2") and not __IsOn(tB & "_m1")
   __Click "nav_" & __Key(kOfTheIDE)
   __AssertSame "one that is not the user's", __Words("sk_about"), "Comes with the IDE"
end TestWhatItBeginsWith

-- Fourteen messages, each by the name that the IDE sends it by. (Three that
-- nothing sends any more are not offered.)
on TestTheMessages
   local tA, tNumber, tAll
   put __Key("TestPluginA") into tA
   repeat with tNumber = 1 to 20
      if there is a button (tA & "_m" & tNumber) of stack kWindow then
         put word 1 of __Words(tA & "_m" & tNumber & "_h") & comma after tAll
      end if
   end repeat
   __AssertSame "what arrives", tAll, "revSelectedObjectChanged,revNewTool,revNameChanged,revIDChanged,revMoveControl,revResizeControl,revEditScript,revPreOpenStack,revPreOpenCard,revResumeStack,revResizeStack,revSaveStackRequest,revCloseStack,revShutdown,"
   repeat with tNumber = 1 to 14
      __Click tA & "_m" & tNumber
   end repeat
   __Settle
   put empty into tAll
   repeat for each item tNumber in "revSelectedObjectChanged,revNewTool,revNameChanged,revIDChanged,revMoveControl,revResizeControl,revEditScript,revPreOpenStack,revPreOpenCard,revResumeStack,revChangeWindowSize,revSaveStackRequest,revCloseStack,revShutdown"
      if __InFile(__Mine("TestPluginA"), tNumber) is not true then
         put tNumber & return after tAll
      end if
   end repeat
   __AssertNone "each is kept by the name that the plugin asks for it by", tAll
   TestAssert "none of those that nothing sends", __InFile(__Mine("TestPluginA"), "revResizeStack") is empty and __InFile(__Mine("TestPluginA"), "revMouseMove") is empty
   -- what was there stays there
   __Click "nav_" & __Key("TestPluginB")
   __Click __Key("TestPluginB") & "_m1"
   __Settle
   __AssertSame "one that is stored and not offered stays", __InFile(__Mine("TestPluginB"), "revMouseMove") & comma & __InFile(__Mine("TestPluginB"), "revSelectedObjectChanged"), "true,true"
end TestTheMessages

on TestWhatIsChangedIsKeptSoon
   local tA, tWas
   put __Key("TestPluginA") into tA
   put the md5Digest of url ("binfile:" & __Mine("TestPluginA")) into tWas
   __Pick tA & "_when", 2
   __AssertSame "what was chosen", __Chosen(tA & "_when"), "When the IDE starts"
   TestAssert "now it can be out of the menu, and is not yet", __CanBe(tA & "_menu") and __IsOn(tA & "_menu")
   __AssertSame "nothing is written for a moment", the md5Digest of url ("binfile:" & __Mine("TestPluginA")), tWas
   __Pick tA & "_as", 3
   __Click tA & "_menu"
   __Settle
   __AssertSame "then all of it is", __InFile(__Mine("TestPluginA"), "load") & comma & __InFile(__Mine("TestPluginA"), "mode") & comma & __InFile(__Mine("TestPluginA"), "inMenu"), "startup,modal,false"
   __AssertSame "and the IDE has it", __Known("TestPluginA"), "startup"
   __Click tA & "_menu"
   __Pick tA & "_when", 3
   __Settle
   __AssertSame "when it quits", __InFile(__Mine("TestPluginA"), "load") & comma & __Known("TestPluginA"), "shutdown,menu shutdown"
   __Pick tA & "_when", 1
   __Settle
   __AssertSame "when it is chosen", __InFile(__Mine("TestPluginA"), "load") & comma & __Known("TestPluginA"), "chosen,menu"
   TestAssert "which is in the menu anyway", __IsOn(tA & "_menu") and not __CanBe(tA & "_menu")
   __AssertSame "the window goes on as it was", __Kit("skSection") & comma & __Chosen(tA & "_as"), tA & ",A dialog"
   TestAssert "the plugin is not left in memory", "TestPluginA" is not among the lines of the mainStacks
end TestWhatIsChangedIsKeptSoon

-- A plugin that is a symbolic link was taken for another stack with its name:
-- nothing of it could be changed
on TestAPluginThatIsALink
   local tKey
   TestSkipIf "platform", "Win32"
   TestSkipIf "platform", "web"
   close stack kWindow
   __Make __Other("TestPluginLinked"), "TestPluginLinked", "load=startup mode=modeless"
   get shell("ln -s '" & __Other("TestPluginLinked") & "' '" & __Mine("TestPluginLinked") & "'")
   oxtIDEUpdatePlugins
   __Open
   put __Key("TestPluginLinked") into tKey
   __Click "nav_" & tKey
   __AssertSame "when it opens", __Chosen(tKey & "_when"), "When the IDE starts"
   TestAssert "it can be changed", __CanBe(tKey & "_when") and __CanBe(tKey & "_as")
   __Pick tKey & "_when", 1
   __Settle
   close stack kWindow
   __AssertSame "what is changed is in the file that the link points to", __InFile(__Other("TestPluginLinked"), "load"), "chosen"
   __AssertSame "and the link is still one", word 1 of shell("test -L '" & __Mine("TestPluginLinked") & "' && echo link"), "link"
   TestAssert "it is not left in memory", "TestPluginLinked" is not among the lines of the mainStacks
end TestAPluginThatIsALink

on TestWhatIsChangedIsKeptWhenTheWindowCloses
   local tA
   put __Key("TestPluginA") into tA
   __Pick tA & "_when", 2
   close stack kWindow
   __AssertSame "at once", __InFile(__Mine("TestPluginA"), "load") & comma & __Known("TestPluginA"), "startup,menu startup"
   __Settle
   __Open
   __AssertSame "and it is there the next time", __Chosen(__Key("TestPluginA") & "_when"), "When the IDE starts"
end TestWhatIsChangedIsKeptWhenTheWindowCloses

-- A plugin that is open gets a message from the moment it is switched on
on TestAPluginThatIsOpenGetsThem
   global gTestPluginsTold, gREVMessageDispatch
   local tKey
   __Make __Mine("TestPluginC"), "TestPluginC", empty, "global gTestPluginsTold" & return & "on revNewTool" & return & "put the tool & return after gTestPluginsTold" & return & "end revNewTool"
   __Say "resumeStack"
   __Settle
   put __Key("TestPluginC") into tKey
   __Click "nav_" & tKey
   __Click tKey & "_now"
   TestAssert "the button opens it", "TestPluginC" is among the lines of the openStacks and the mode of stack "TestPluginC" is 4
   choose browse tool
   choose pointer tool
   wait 50 milliseconds with messages
   __AssertSame "it is told nothing yet", gTestPluginsTold, empty
   __Click tKey & "_m2"
   __Settle
   TestAssert "the IDE knows that it wants it", "TestPluginC" is among the lines of gREVMessageDispatch["revNewTool"]
   choose browse tool
   wait 50 milliseconds with messages
   __AssertSame "now it is", gTestPluginsTold, "browse tool" & return
   TestAssert "it stays open", "TestPluginC" is among the lines of the openStacks
   __Click tKey & "_m2"
   __Settle
   choose pointer tool
   wait 50 milliseconds with messages
   __AssertSame "and then no more", gTestPluginsTold, "browse tool" & return
   __Pick tKey & "_as", 2
   __Settle
   close stack "TestPluginC"
   __Click tKey & "_now"
   __AssertSame "it opens as it is set", the mode of stack "TestPluginC", 3
end TestAPluginThatIsOpenGetsThem

on TestAScript
   local tKey, tFile, tText
   put sFolder & "/TestPluginS.livecodescript" into tFile
   put url ("file:" & tFile) into tText
   put __Key("TestPluginS") into tKey
   __Click "nav_" & tKey
   TestAssert "it says where its settings are kept", __Words(tKey & "_kept") begins with "In your preferences, as its file is a script"
   __Pick tKey & "_when", 2
   __Settle
   get oxtIDEPluginSettingsSaved(tFile)
   __AssertSame "there they are", it["load"] & comma & __Known("TestPluginS"), "startup,menu startup"
   __AssertSame "its file is as it was", url ("file:" & tFile), tText
   close stack kWindow
   __Open
   __AssertSame "the next time", __Chosen(__Key("TestPluginS") & "_when"), "When the IDE starts"
end TestAScript

on TestAddingAPlugin
   local tAsked
   __Make __Other("TestPluginN"), "TestPluginN"
   __Say "plAddFile", __Other("TestPluginN")
   TestAssert "it is in the folder", there is a file __Mine("TestPluginN")
   __AssertSame "and in front", __Words("sk_title") & comma & __Kit("skSection"), "TestPluginN," & __Key("TestPluginN")
   __AssertSame "the menu has it", __Known("TestPluginN"), "menu"
   -- again: it is asked first
   __Make __Other("TestPluginA"), "TestPluginA", "load=shutdown"
   answerQuestionsWith "Cancel"
   __Say "plAddFile", __Other("TestPluginA")
   __AssertSame "a name that is there already is asked about", questionAsked("heading") & return & questionAsked("text") & return & questionAsked("buttons"), "There is a plugin with this name already" & return & "TestPluginA.oxtstack" & return & "Cancel" & return & "Replace It"
   __AssertSame "and nothing was done", __InFile(__Mine("TestPluginA"), "load"), empty
   answerQuestionsWith "Replace It"
   __Say "plAddFile", __Other("TestPluginA")
   __AssertSame "or it is replaced", __InFile(__Mine("TestPluginA"), "load") & comma & __Words("sk_title") & comma & __Chosen(__Key("TestPluginA") & "_when"), "shutdown,TestPluginA,When the IDE quits"
   put "notes" into url ("file:" & sElsewhere & "/TestPluginNotes.txt")
   answerQuestionsWith "OK"
   __Say "plAddFile", sElsewhere & "/TestPluginNotes.txt"
   __AssertSame "what is no stack", questionAsked("heading") & return & questionAsked("text"), "This did not become a plugin" & return & "TestPluginNotes.txt is not a stack that the IDE can open."
   __AssertSame "leaves the window as it is", __Words("sk_title"), "TestPluginA"
   -- what was changed and not kept yet is kept first
   __Pick __Key("TestPluginA") & "_when", 1
   __Make __Other("TestPluginM"), "TestPluginM"
   __Say "plAddFile", __Other("TestPluginM")
   __Settle
   __AssertSame "what was changed before is kept", __InFile(__Mine("TestPluginA"), "load"), "chosen"
end TestAddingAPlugin

-- A stack of another file that has a plugin's name: the engine gives that
-- one for the plugin's file, so nothing of the plugin can be read or kept
on TestAnotherStackWithAPluginsName
   local tB, tText
   put __Key("TestPluginB") into tB
   put "A stack with the same name is open. Close it and remove it from memory first." into tText
   __Click "nav_" & tB
   __AssertSame "before", __Chosen(tB & "_when"), "When the IDE starts"
   __Make __Other("TestPluginB"), "TestPluginB"
   get the number of cards of stack __Other("TestPluginB")
   set the uNew of stack "TestPluginB" to "not saved"
   __Say "resumeStack"
   put __Key("TestPluginB") into tB
   __AssertSame "the window says it when it comes to the front", __Words("sk_title") & return & __Words("sk_about"), "TestPluginB" & return & tText
   TestAssert "and nothing can be changed", not __CanBe(tB & "_when") and not __CanBe(tB & "_as") and not __CanBe(tB & "_menu") and not __CanBe(tB & "_m1")
   __Settle
   close stack kWindow
   __Open
   put __Key("TestPluginB") into tB
   __AssertSame "nor when it was open when the window opens", __Words("sk_about") & return & __CanBe(tB & "_when"), tText & return & "false"
   TestAssert "that stack is as it was", the uNew of stack "TestPluginB" is "not saved" and the customKeys["cREVLoadInfo"] of stack "TestPluginB" is empty and the filename of stack "TestPluginB" is __Other("TestPluginB")
   lock messages
   delete stack "TestPluginB"
   unlock messages
   __Say "resumeStack"
   put __Key("TestPluginB") into tB
   __AssertSame "then it is as before", __Words("sk_about") & return & __CanBe(tB & "_when") & return & __Chosen(tB & "_when"), "In the folder of your plugins" & return & "true" & return & "When the IDE starts"
   __AssertSame "its file too", __InFile(__Mine("TestPluginB"), "load"), "startup"
end TestAnotherStackWithAPluginsName

-- The folder can be open beside the window
on TestAFileThatComesOrGoes
   local tA
   put __Key("TestPluginA") into tA
   __Make __Mine("TestPluginK"), "TestPluginK"
   __Say "resumeStack"
   TestAssert "one that came is there when the window comes to the front", __Listed() contains "TestPluginB,TestPluginK,TestPluginS"
   __AssertSame "the one in front stays there", __Kit("skSection") & comma & __Words("sk_title"), tA & ",TestPluginA"
   __AssertSame "the menu has it too", __Known("TestPluginK"), "menu"
   delete file __Mine("TestPluginA")
   __Say "resumeStack"
   TestAssert "one that is gone is not", "TestPluginA" is not among the items of __Listed()
   __AssertSame "the first is in front then", __Words("sk_title"), item 1 of __Listed()
end TestAFileThatComesOrGoes

-- The window stayed as it was when it was closed
on TestAFileThatComesOrGoesWhileTheWindowIsClosed
   close stack kWindow
   __Make __Mine("TestPluginK"), "TestPluginK"
   __Open
   TestAssert "one that came is there when the window opens again", __Listed() contains "TestPluginB,TestPluginK,TestPluginS"
   close stack kWindow
   delete file __Mine("TestPluginK")
   __Open
   TestAssert "one that is gone is not", __Listed() contains "TestPluginB,TestPluginS"
   __AssertSame "the one that was in front is again", __Words("sk_title"), "TestPluginA"
end TestAFileThatComesOrGoesWhileTheWindowIsClosed

on TestNoPlugins
   create invisible stack "TestPluginNone"
   set the script of stack "TestPluginNone" to "function oxtIDEPlugins" & return & "return empty" & return & "end oxtIDEPlugins"
   insert the script of stack "TestPluginNone" into front
   __Say "idePluginsChanged"
   __AssertSame "it says so", __Words("sk_title") & return & __Words("sk_about"), "No plugins" & return & "A plugin is a stack that helps you work: add one, or put it into the folder."
   TestAssert "and one can be added", __Kit("tkVisible", "add") and __Kit("tkVisible", "folder")
   remove the script of stack "TestPluginNone" from front
   __Say "idePluginsChanged"
   TestAssert "then they are there", __Listed() contains "TestPluginA,TestPluginB,TestPluginS"
end TestNoPlugins

-- Looking at them changes nothing
on TestLookingChangesNothing
   local tName, tKept
   put allPreferences("cPluginSettingsSection") into tKept
   filter lines of tKept without "*palette_rect_*"
   repeat for each item tName in __Listed()
      __Click "nav_" & __Key(tName)
   end repeat
   __Say "skSearch", "selected"
   __Say "tkEscape"
   close stack kWindow
   __Settle
   __AssertSame "the plugins' files", __AllFiles(), sAtFirst
   get allPreferences("cPluginSettingsSection")
   filter lines of it without "*palette_rect_*"
   __AssertSame "the preferences", it, tKept
   __AssertNone "none is left in memory", __InMemory()
end TestLookingChangesNothing

private function __InMemory
   local tFile, tFiles, tStack, tLeft
   put oxtIDEGetAllPlugins() into tFiles
   repeat for each line tStack in the mainStacks
      if tStack is not among the lines of sLoaded and the filename of stack tStack is among the lines of tFiles then
         put tStack & return after tLeft
      end if
   end repeat
   return tLeft
end __InMemory

-- By the name of a plugin, by what can be set, and by a message's name
on TestSearching
   __Say "skSearch", "TestPluginB"
   TestAssert "a plugin's name", __Kit("skRows") is not empty and line 1 of __Kit("skRows") is (__Key("TestPluginB") & "_when")
   __Say "skSearch", "revMoveControl"
   TestAssert "a message's name finds it in every plugin", the number of lines of __Kit("skRows") is the number of items of __Listed()
   __Say "skSearch", "revChangeWindowSize"
   TestAssert "also by the name that it is kept under", the number of lines of __Kit("skRows") is the number of items of __Listed()
   __Say "skSearch", "TestPluginA another tool"
   __AssertSame "one setting of one plugin", __Kit("skRows"), __Key("TestPluginA") & "_m2"
   __Click __Key("TestPluginA") & "_m2"
   __Settle
   __AssertSame "which can be changed there", __InFile(__Mine("TestPluginA"), "revNewTool"), "true"
end TestSearching

on TestTheLayout
   local tWidth, tDark, tName, tHead, tSection
   repeat for each item tDark in "false,true"
      __Say "lkSetDark", tDark
      __Say "tkRebuild"
      repeat for each item tWidth in "720,860,1300"
         set the rect of stack kWindow to 100, 100, 100 + tWidth, 100 + 440 + (tWidth - 720)
         __Say "resizeStack", the width of stack kWindow, the height of stack kWindow
         repeat for each item tName in "TestPluginA,TestPluginS," & kOfTheIDE
            put "dark" && tDark && tWidth && tName into tHead
            put __Key(tName) into tSection
            __Say "skGo", tSection
            __AssertNone tHead & ": nothing meets", controlsThatMeet(kWindow)
            __AssertNone tHead & ": the words have room", wordsWithoutRoom(kWindow)
            __AssertNone tHead & ": the words can be read", wordsHardToRead(kWindow)
         end repeat
      end repeat
   end repeat
end TestTheLayout
