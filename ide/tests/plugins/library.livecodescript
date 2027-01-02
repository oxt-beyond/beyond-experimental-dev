script "IDEPluginsLibrary"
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

-- OXT-Beyond: what the IDE knows of its plugins (Development > Plugins):
-- the settings that each plugin's stack has, those that are kept in the
-- preferences as its file cannot have them, and how a stack becomes one.

constant kName = "TestPlugin"

local sFolder, sElsewhere, sTools, sLoaded, sSettings, sShutDown

on TestSetup
   global gREVShutDownList
   put the mainStacks into sLoaded
   put the long id of stack (item 1 to -3 of the filename of this me & "/_toolwindows.livecodescript") into sTools
   insert the script of sTools into back
   put oxtEnvironmentUserPluginsPath() into sFolder
   if there is no folder sFolder then
      create folder sFolder
   end if
   put the tempName into sElsewhere
   create folder sElsewhere
   put the customProperties["cOXTPluginSettings"] of stack "revPreferences" into sSettings
   put gREVShutDownList into sShutDown
end TestSetup

on TestTeardown
   global gREVShutDownList
   local tFile, tStack, tFolder, tPlace
   repeat for each line tStack in the mainStacks
      if tStack begins with kName then
         lock messages
         delete stack tStack
         unlock messages
      end if
   end repeat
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
      get shell("rm -f '" & sFolder & "'/" & kName & "* '" & sElsewhere & "'/" & kName & "*")
   end if
   delete folder sElsewhere
   set the customProperties["cOXTPluginSettings"] of stack "revPreferences" to sSettings
   oxtIDEUpdatePlugins
   put sShutDown into gREVShutDownList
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
   local tValue
   lock messages
   put the cREVLoadInfo[pKey] of stack pFile into tValue
   delete stack pFile
   unlock messages
   return tValue
end __InFile

private command __AssertSame pWhat, pIs, pShould
   local tSame
   put ("x" & pIs) is ("x" & pShould) into tSame
   if not tSame then
      TestDiagnostic "is:" && pIs
      TestDiagnostic "should be:" && pShould
   end if
   TestAssert pWhat, tSame
end __AssertSame

-- What the IDE knows of one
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

on TestWhenAPluginOpens
   global gREVShutDownList
   __Make __Mine("TestPluginA"), "TestPluginA"
   __Make __Mine("TestPluginB"), "TestPluginB", "load=startup"
   __Make __Mine("TestPluginC"), "TestPluginC", "load=startup inMenu=true"
   __Make __Mine("TestPluginD"), "TestPluginD", "load=shutdown"
   __Make __Mine("TestPluginE"), "TestPluginE", "load=shutdown inMenu=true"
   __Make __Mine("TestPluginF"), "TestPluginF", "load=chosen"
   oxtIDEUpdatePlugins
   __AssertSame "one that says nothing is in the menu", __Known("TestPluginA"), "menu"
   __AssertSame "one that opens when the IDE starts", __Known("TestPluginB"), "startup"
   __AssertSame "and is in the menu too", __Known("TestPluginC"), "menu startup"
   __AssertSame "one that opens when the IDE quits", __Known("TestPluginD"), "shutdown"
   __AssertSame "and is in the menu too, like the other", __Known("TestPluginE"), "menu shutdown"
   __AssertSame "one that is chosen", __Known("TestPluginF"), "menu"
   TestAssert "the IDE has a list of those to open when it quits", __Mine("TestPluginD") is among the lines of gREVShutDownList and __Mine("TestPluginE") is among the lines of gREVShutDownList
   TestAssert "and none of the others is in it", __Mine("TestPluginA") is not in gREVShutDownList and __Mine("TestPluginB") is not in gREVShutDownList
   oxtIDEUpdatePlugins
   get gREVShutDownList
   filter it with "*TestPlugin*"
   __AssertSame "each of them once", the number of lines of it, 2
end TestWhenAPluginOpens

-- They are read with the stacks that are in memory left alone
on TestWhatIsInMemoryStays
   __Make __Mine("TestPluginA"), "TestPluginA"
   __Make __Mine("TestPluginB"), "TestPluginB"
   get the number of cards of stack __Mine("TestPluginA")
   set the uNew of stack "TestPluginA" to "not saved"
   oxtIDEUpdatePlugins
   TestAssert "one that is closed and has changes", "TestPluginA" is among the lines of the mainStacks and the uNew of stack "TestPluginA" is "not saved"
   TestAssert "one that was not there is not there now", "TestPluginB" is not among the lines of the mainStacks
   __AssertSame "both are known", __Known("TestPluginA") & __Known("TestPluginB"), "menumenu"
end TestWhatIsInMemoryStays

-- While a stack of another file is in memory that has a plugin's name, the
-- engine gives that stack for the plugin's file
on TestAnotherStackWithAPluginsName
   global gREVShutDownList
   local tInfo
   __Make __Mine("TestPluginA"), "TestPluginA", "load=shutdown"
   __Make __Mine("TestPluginB"), "TestPluginB", "load=startup"
   oxtIDEUpdatePlugins
   __Make __Other("TestPluginA"), "TestPluginA"
   get the number of cards of stack __Other("TestPluginA")
   set the uNew of stack "TestPluginA" to "not saved"
   oxtIDEUpdatePlugins
   TestAssert "it stays in memory", "TestPluginA" is among the lines of the mainStacks and the uNew of stack "TestPluginA" is "not saved" and the filename of stack "TestPluginA" is __Other("TestPluginA")
   __AssertSame "the plugin is what it was", __Known("TestPluginA"), "shutdown"
   TestAssert "and still opens when the IDE quits", __Mine("TestPluginA") is among the lines of gREVShutDownList
   -- one that the IDE has not read before
   __Make __Mine("TestPluginC"), "TestPluginC", "load=startup"
   __Make __Other("TestPluginC"), "TestPluginC"
   get the number of cards of stack __Other("TestPluginC")
   oxtIDEUpdatePlugins
   __AssertSame "one that is not known yet is in the menu", __Known("TestPluginC"), "menu"
   -- what the preferences have for the plugin is not for that stack
   put "startup" into tInfo["load"]
   oxtIDESetPreferenceOfSet "cOXTPluginSettings", __Mine("TestPluginA"), arrayEncode(tInfo)
   oxtIDEApplyPluginSettings __Mine("TestPluginA")
   __AssertSame "nothing is written into that stack", the cREVLoadInfo["load"] of stack "TestPluginA", empty
   lock messages
   delete stack "TestPluginA"
   delete stack "TestPluginC"
   unlock messages
   oxtIDEUpdatePlugins
   __AssertSame "when it is gone the plugins are read again", __Known("TestPluginA") && __Known("TestPluginC"), "startup startup"
end TestAnotherStackWithAPluginsName

-- A plugin can be a symbolic link to a stack somewhere else. The filename of
-- its stack is the file that the link points to, and it was taken for another
-- stack with the plugin's name: it stayed in memory and never opened.
on TestPluginsThatAreLinks
   global gTestPluginsAsked
   local tKind, tLink, tTarget, tName, tInfo
   TestSkipIf "platform", "Win32"
   TestSkipIf "platform", "web"
   create invisible stack "TestPluginQuestion"
   set the script of stack "TestPluginQuestion" to "on reloadStack" & return & "global gTestPluginsAsked" & return & \
         "add 1 to gTestPluginsAsked" & return & "end reloadStack"
   insert the script of stack "TestPluginQuestion" into front
   put 0 into gTestPluginsAsked
   repeat for each item tKind in "whole,relative,chain"
      put "TestPlugin" & tKind into tName
      put __Mine(tName) into tLink
      __Make __Other(tName), tName, "load=startup mode=modeless"
      put __Other(tName) into tTarget
      switch tKind
         case "relative"
            put "../" & __UpFrom(sFolder) & char 2 to -1 of tTarget into tTarget
            break
         case "chain"
            get shell("ln -s '" & tTarget & "' '" & sElsewhere & "/TestPluginMiddle'")
            put sElsewhere & "/TestPluginMiddle" into tTarget
            break
      end switch
      get shell("ln -s '" & tTarget & "' '" & tLink & "'")
      oxtIDEUpdatePlugins
      __AssertSame tKind & ": its settings are read", __Known(tName), "startup"
      TestAssert tKind & ": it is not left in memory", tName is not among the lines of the mainStacks
      oxtIDEOpenPlugin tName
      __AssertSame tKind & ": it opens as it is set", tName is among the lines of the openStacks and the mode of stack tName is 3, true
      oxtIDEUpdatePlugins
      __AssertSame tKind & ": and is known while it is open", __Known(tName), "startup"
      if tName is not among the lines of the openStacks then
         next repeat
      end if
      close stack tName
      oxtIDEOpenPlugin tName
      __AssertSame tKind & ": and again", tName is among the lines of the openStacks, true
      put "chosen" into tInfo["load"]
      put "modeless" into tInfo["mode"]
      set the customProperties["cREVLoadInfo"] of stack tName to tInfo
      oxtIDESavePluginSettings tLink
      lock messages
      delete stack tName
      unlock messages
      __AssertSame tKind & ": settings go into the file it points to", __InFile(__Other(tName), "load"), "chosen"
      __AssertSame tKind & ": and it is still a link", word 1 of shell("test -L '" & tLink & "' && echo link"), "link"
   end repeat
   remove the script of stack "TestPluginQuestion" from front
   __AssertSame "the IDE does not ask about a stack with the same name", gTestPluginsAsked, 0
   -- another stack with the name is still another one
   if "TestPluginwhole" is among the lines of the mainStacks then
      lock messages
      delete stack "TestPluginwhole"
      unlock messages
   end if
   __Make sElsewhere & "/TestPluginNot.oxtstack", "TestPluginwhole"
   get the number of cards of stack (sElsewhere & "/TestPluginNot.oxtstack")
   TestAssert "another stack with its name is not it", not oxtIDEIsStackOfFile("TestPluginwhole", __Mine("TestPluginwhole"))
   -- the file it points to can be added: nothing is to be copied
   lock messages
   delete stack "TestPluginwhole"
   unlock messages
   oxtIDEAddPlugin __Other("TestPluginwhole")
   __AssertSame "adding the file it points to", the result & word 1 of shell("test -L '" & __Mine("TestPluginwhole") & "' && echo link"), "link"
end TestPluginsThatAreLinks

-- "../" for each folder that a folder is in, but one
private function __UpFrom pFolder
   local tUp
   set the itemDelimiter to slash
   repeat the number of items of pFolder - 2
      put "../" after tUp
   end repeat
   return tUp
end __UpFrom

on TestWhatALinkPointsTo
   local tName, tFile, tLink
   TestSkipIf "platform", "Win32"
   TestSkipIf "platform", "web"
   put "TestPlugin it's $(x) " & quote & numToCodepoint(233) & numToCodepoint(26085) & quote & " \n 100%.txt" into tName
   put sElsewhere & slash & tName into tFile
   put "x" into url ("file:" & tFile)
   put sElsewhere & "/TestPluginLink" into tLink
   -- (the shell finds the file, so that its name does not go through it here)
   get shell("cd '" & sElsewhere & "' && for f in *it*100*; do ln -s " & quote & "$PWD/$f" & quote && "TestPluginLink; done")
   TestAssert "any characters in its name", url ("file:" & oxtIDELinkedFile(tLink)) is "x" and oxtIDELinkedFile(tLink) ends with tName
   __AssertSame "a file that is no link", oxtIDELinkedFile(tFile), tFile
   __AssertSame "one that is not there", oxtIDELinkedFile(sElsewhere & "/TestPluginNone"), sElsewhere & "/TestPluginNone"
   __AssertSame "no file", oxtIDELinkedFile(empty), empty
   get shell("ln -s nothing '" & sElsewhere & "/TestPluginNowhere'; ln -s TestPluginRound '" & sElsewhere & "/TestPluginRound'")
   __AssertSame "a link that points nowhere", oxtIDELinkedFile(sElsewhere & "/TestPluginNowhere"), sElsewhere & "/TestPluginNowhere"
   __AssertSame "a link to itself", oxtIDELinkedFile(sElsewhere & "/TestPluginRound"), sElsewhere & "/TestPluginRound"
   get shell("rm -f '" & sElsewhere & "'/TestPlugin*")
end TestWhatALinkPointsTo

-- The settings of a stack that is a script and nothing else are not in its
-- file: they are kept in the preferences
on TestTheSettingsOfAScript
   local tFile, tText, tInfo
   put sFolder & "/TestPluginScript.livecodescript" into tFile
   put "script" && quote & "TestPluginScript" & quote & return & "on openStack" & return & "end openStack" & return into tText
   put tText into url ("file:" & tFile)
   oxtIDEUpdatePlugins
   __AssertSame "it is a plugin", __Known("TestPluginScript"), "menu"
   put "startup" into tInfo["load"]
   put "modeless" into tInfo["mode"]
   lock messages
   set the customProperties["cREVLoadInfo"] of stack tFile to tInfo
   unlock messages
   oxtIDESavePluginSettings tFile
   __AssertSame "where they are kept", the result, "preferences"
   __AssertSame "the script's file is as it was", url ("file:" & tFile), tText
   lock messages
   delete stack tFile
   unlock messages
   get oxtIDEPluginSettingsSaved(tFile)
   __AssertSame "what is kept", it["load"] && it["mode"], "startup modeless"
   oxtIDEUpdatePlugins
   __AssertSame "the IDE has them from there", __Known("TestPluginScript"), "startup"
   TestAssert "and the stack is not left in memory", "TestPluginScript" is not among the lines of the mainStacks
end TestTheSettingsOfAScript

-- Those of a stack go into its file, and into the preferences when that
-- cannot be written
on TestWhereSettingsAreKept
   local tFile, tInfo
   __Make __Mine("TestPluginA"), "TestPluginA"
   put __Mine("TestPluginA") into tFile
   put "startup" into tInfo["load"]
   lock messages
   set the customProperties["cREVLoadInfo"] of stack tFile to tInfo
   unlock messages
   oxtIDESavePluginSettings tFile
   __AssertSame "kept in the file", the result & oxtIDEPluginSettingsSaved(tFile), empty
   lock messages
   delete stack "TestPluginA"
   unlock messages
   __AssertSame "where they are read from", __InFile(tFile, "load"), "startup"
   -- a file whose folder is gone cannot be written
   create folder (sElsewhere & "/gone")
   put sElsewhere & "/gone/TestPluginB.oxtstack" into tFile
   __Make tFile, "TestPluginB"
   get the number of cards of stack tFile
   delete file tFile
   delete folder (sElsewhere & "/gone")
   lock messages
   set the customProperties["cREVLoadInfo"] of stack "TestPluginB" to tInfo
   unlock messages
   oxtIDESavePluginSettings the filename of stack "TestPluginB"
   __AssertSame "or else in the preferences", the result, "preferences"
   get oxtIDEPluginSettingsSaved(tFile)
   __AssertSame "with what they are", it["load"], "startup"
end TestWhereSettingsAreKept

on TestAddingAPlugin
   __Make __Other("TestPluginA"), "TestPluginA", "load=chosen", "-- the first"
   oxtIDEAddPlugin __Other("TestPluginA")
   __AssertSame "nothing is said when it went well", the result, empty
   TestAssert "its file is in the folder of the plugins", there is a file __Mine("TestPluginA")
   TestAssert "and where it was", there is a file __Other("TestPluginA")
   __AssertSame "the menu has it", __Known("TestPluginA"), "menu"
   TestAssert "it is not left in memory", "TestPluginA" is not among the lines of the mainStacks

   -- another one in its place, while it is open
   go invisible stack __Mine("TestPluginA")
   __Make __Other("TestPluginX"), "TestPluginX"
   delete file __Other("TestPluginA")
   lock messages
   get the number of cards of stack __Other("TestPluginX")
   delete stack "TestPluginX"
   unlock messages
   -- (the same file name, and another stack's name in it would do as well)
   put url ("binfile:" & __Other("TestPluginX")) into url ("binfile:" & __Other("TestPluginA"))
   oxtIDEAddPlugin __Other("TestPluginA")
   __AssertSame "it takes the other's place", the result & (url ("binfile:" & __Mine("TestPluginA")) is url ("binfile:" & __Other("TestPluginA"))), true
   TestAssert "which is closed, so that it is not saved over it", "TestPluginA" is not among the lines of the mainStacks
   __AssertSame "and the menu has the new one", __Known("TestPluginA") & comma & __Known("TestPluginX"), ",menu"
end TestAddingAPlugin

on TestAddingWhatIsNoPlugin
   local tFile
   oxtIDEAddPlugin sElsewhere & "/TestPluginNone.oxtstack"
   TestAssert "a file that is not there", the result begins with "There is no such file:"
   put sElsewhere & "/TestPluginNotes.txt" into tFile
   put "some notes" into url ("file:" & tFile)
   oxtIDEAddPlugin tFile
   __AssertSame "a file that is no stack", the result, "TestPluginNotes.txt is not a stack that the IDE can open."
   TestAssert "is not put into the folder", there is no file (sFolder & "/TestPluginNotes.txt")
   __Make __Mine("TestPluginA"), "TestPluginA"
   oxtIDEAddPlugin __Mine("TestPluginA")
   __AssertSame "one that is in the folder already", the result & comma & __Known("TestPluginA"), ",menu"
end TestAddingWhatIsNoPlugin

-- A stack that is open can be added: its file is copied
on TestAddingAStackThatIsOpen
   __Make __Other("TestPluginA"), "TestPluginA"
   go invisible stack __Other("TestPluginA")
   set the uNew of stack "TestPluginA" to "not saved"
   oxtIDEAddPlugin __Other("TestPluginA")
   __AssertSame "nothing is wrong with it", the result, empty
   TestAssert "the file is there", there is a file __Mine("TestPluginA")
   __AssertSame "and in the menu", __Known("TestPluginA"), "menu"
   TestAssert "the stack stays open, as it was", the mode of stack "TestPluginA" > 0 and the uNew of stack "TestPluginA" is "not saved" and the filename of stack "TestPluginA" is __Other("TestPluginA")
end TestAddingAStackThatIsOpen

-- A front script stands in for the IDE's question about the stack that is
-- there already: it counts, and takes that one out of memory when told to
on TestOpeningOneWhoseNameAnotherStackHas
   global gTestPluginsAsked, gTestPluginsPurge
   local tScript
   put "global gTestPluginsAsked, gTestPluginsPurge" & return & \
         "on reloadStack pName" & return & \
         "add 1 to gTestPluginsAsked" & return & \
         "if gTestPluginsPurge is true then" & return & \
         "lock messages" & return & \
         "delete stack pName" & return & \
         "unlock messages" & return & \
         "end if" & return & \
         "end reloadStack" into tScript
   __Make __Mine("TestPluginA"), "TestPluginA", "mode=modeless"
   oxtIDEUpdatePlugins
   __Make __Other("TestPluginA"), "TestPluginA"
   get the number of cards of stack __Other("TestPluginA")
   create invisible stack "TestPluginQuestion"
   set the script of stack "TestPluginQuestion" to tScript
   insert the script of stack "TestPluginQuestion" into front
   put 0 into gTestPluginsAsked
   put false into gTestPluginsPurge
   oxtIDEOpenPlugin "TestPluginA"
   __AssertSame "the IDE asks once", gTestPluginsAsked, 1
   TestAssert "the other one stays as it is when that is the answer", the filename of stack "TestPluginA" is __Other("TestPluginA") and the mode of stack "TestPluginA" is 0
   __AssertSame "the plugin stays in the menu", __Known("TestPluginA"), "menu"
   put 0 into gTestPluginsAsked
   put true into gTestPluginsPurge
   oxtIDEOpenPlugin "TestPluginA"
   __AssertSame "and asks once again", gTestPluginsAsked, 1
   TestAssert "the plugin opens when the other one goes, as it is set", the filename of stack "TestPluginA" is __Mine("TestPluginA") and the mode of stack "TestPluginA" is 3
   put 0 into gTestPluginsAsked
   close stack "TestPluginA"
   oxtIDEOpenPlugin "TestPluginA"
   __AssertSame "nothing is asked when it is the plugin that is there", gTestPluginsAsked && the mode of stack "TestPluginA", "0 3"
   remove the script of stack "TestPluginQuestion" from front
end TestOpeningOneWhoseNameAnotherStackHas

-- What was set for the time the IDE quits
on TestWhatOpensWhenTheIDEQuits
   global gREVShutDown, gREVShutDownList, gTestPluginsOpened
   local tStack, tInfo, tScript, tEdited, tMade
   put "global gTestPluginsOpened" & return & "on openStack" & return & "put the short name of me && the mode of me & return after gTestPluginsOpened" & return & "end openStack" into tScript
   __Make __Mine("TestPluginA"), "TestPluginA", "load=shutdown mode=palette", tScript
   __Make __Mine("TestPluginB"), "TestPluginB", "load=shutdown", tScript
   __Make __Mine("TestPluginC"), "TestPluginC", "load=startup mode=palette", tScript
   __Make __Mine("TestPluginD"), "TestPluginD", "load=shutdown mode=palette", tScript
   __Make __Mine("TestPluginE"), "TestPluginE", "load=shutdown mode=palette", tScript
   oxtIDEUpdatePlugins
   delete file __Mine("TestPluginD")
   -- (while another stack has its name)
   __Make __Other("TestPluginE"), "TestPluginE"
   get the number of cards of stack __Other("TestPluginE")
   -- (one of the preferences' settings)
   put "modeless" into tInfo["mode"]
   put "shutdown" into tInfo["load"]
   oxtIDESetPreferenceOfSet "cOXTPluginSettings", __Mine("TestPluginA"), arrayEncode(tInfo)
   repeat for each line tStack in the mainStacks
      if oxtIDEStackIsEdited(tStack) then
         put tStack & space after tEdited
      end if
   end repeat
   __AssertSame "nothing has to be saved first", tEdited, empty
   if tEdited is not empty then
      -- (it would ask, and wait for an answer)
      exit TestWhatOpensWhenTheIDEQuits
   end if
   put empty into gTestPluginsOpened
   send "oxtCheckQuit" to stack "revBackScriptLibrary"
   put the result into tMade
   put false into gREVShutDown
   __AssertSame "the IDE can quit, also with one whose file is gone", tMade, "quit"
   sort lines of gTestPluginsOpened
   filter lines of gTestPluginsOpened without empty
   replace return with comma in gTestPluginsOpened
   __AssertSame "the others have opened, each as it is set", gTestPluginsOpened, "TestPluginA 3,TestPluginB 4,TestPluginE 4"
end TestWhatOpensWhenTheIDEQuits
