script "StandaloneSettingsRows"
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

-- OXT-Beyond: the settings of Standalone Settings (revStandaloneSettingsRows):
-- that each is kept in the stack under the name it has had since LiveCode,
-- that none that people could set before has gone, and that what the window
-- does not know of stays as it is.

constant kSettings = "revStandaloneSettingsRows"
constant kStack = "OXTStandaloneRows"
-- What the classic window could set, by name; but the password of a stack,
-- which this engine does not have
constant kClassic = "name;defaultBuildFolder;automaticallyBuildInDefaultFolder;setToProfile;includeProfiles;files;CopyReferencedFiles;ReferencedFilesDestination;moveSubstacks;renameGeneric;substackFolder;inclusions;Windows;Windows x86-64;MacOSX x86-64;MacOSX x64-ARM64;Linux;Linux x64;Linux arm64;Linux ARMv6-HF;Emscripten;Windows,iconFile;Windows,documentIconFile;Windows,usePixelScaling;Windows,uacExecutionLevel;Windows,productversion;Windows,fileversion;Windows,Comments;Windows,companyname;Windows,FileDescription;Windows,InternalName;Windows,LegalCopyright;Windows,LegalTrademarks;Windows,OriginalFilename;Windows,PrivateBuild;Windows,ProductName;Windows,SpecialBuild;OSX,iconFile;OSX,documentIconFile;OSX,appicon;OSX,smallappicon;OSX,plist;OSX,name;OSX,shortVersion;OSX,longVersion;OSX,info;OSX,copyright;OSX,identifier;OSX,signature;OSX,documentType;OSX,documentExtension;UNIX,fileSelector;UNIX,colorChooser;UNIX,printerChooser;UNIX,pageSetup;android,label;android,identifier;android,version code;android,version name;android,installLocation;android,signing;android,key;android,icon;android,adaptive icon;android,adaptive icon background;android,themed icon;android,splash;android,statusBarIcon;android,initial orientation;android,status bar hidden;android,minimum version;android,target sdk;android,app bundle;android,engine;android,edge to edge;android,fill large screens;android,hardware accelerated;android,customUrlScheme;android,pushSenderID;android,inAppPurchasing;android,billingProvider;android,storeKey;emscripten,title;emscripten,icon;emscripten,splash;emscripten,backgroundColor;errorDialog;errorDialog,htmltext;errorDialog,icon;errorDialog,email;errorDialog,comments;errorDialog,save"

local sLoaded, sFolder

on TestSetup
   put the mainStacks into sLoaded
   start using stack "revSBLibrary"
   put the tempName into sFolder
   create folder sFolder
   create stack kStack
   save stack kStack as sFolder & slash & kStack & ".oxtstack"
   __Take empty
end TestSetup

on TestTeardown
   local tName
   lock messages
   repeat for each item tName in kStack & comma & kSettings
      if tName is among the lines of the mainStacks and tName is not among the lines of sLoaded then
         oxtIDESetUnedited tName
         delete stack tName
      end if
   end repeat
   unlock messages
   revDeleteFolder sFolder
end TestTeardown

-- Gives the stack the settings pSettings, and the script the stack
private command __Take pSettings
   set the customProperties["cRevStandaloneSettings"] of stack kStack to pSettings
   get __Ask("saTake", kStack)
   get __Ask("saSettings")
end __Take

private function __Ask pName, p1, p2
   dispatch function pName to stack kSettings with p1, p2
   return the result
end __Ask

private function __Has pName
   return the cRevStandaloneSettings[pName] of stack kStack
end __Has

private command __AssertSame pWhat, pIs, pShould
   if ("x" & pIs) is not ("x" & pShould) then
      TestDiagnostic pWhat & ": is" && quote & replaceText(pIs, return, " | ") & quote && "and should be" && \
            quote & replaceText(pShould, return, " | ") & quote
   end if
   TestAssert pWhat, ("x" & pIs) is ("x" & pShould)
end __AssertSame

private command __AssertNone pWhat, pWrong
   local tLine
   repeat for each line tLine in pWrong
      TestDiagnostic pWhat & ":" && tLine
   end repeat
   TestAssert pWhat, pWrong is empty
end __AssertNone

-- Everything on, so that there is every row
private command __TakeAll
   local tAll
   put "select" into tAll["inclusions"]
   put "one" into tAll["setToProfile"]
   put true into tAll["Android"]
   put true into tAll["Android,arm64"]
   put true into tAll["Emscripten"]
   __Take tAll
end __TakeAll

on TestEachIsDescribed
   local tAll, tSection, tCard, tRow, tWrong, tThere, tName, tNames, tSeen
   __TakeAll
   put __Ask("saSettings") into tAll
   repeat for each line tSection in tAll["sections"]
      repeat for each line tCard in tAll["section"][tSection]["cards"]
         if tAll["card"][tCard]["title"] is empty then
            put tCard && "has no title" & return after tWrong
         end if
         repeat for each line tRow in tAll["card"][tCard]["rows"]
            if tSeen[tRow] is true then
               put tRow && "is there twice" & return after tWrong
            end if
            put true into tSeen[tRow]
            if tAll["row"][tRow]["label"] is empty then
               put tRow && "has no name" & return after tWrong
            end if
            if tAll["row"][tRow]["kind"] is "menu" and tAll["row"][tRow]["items"] is empty then
               put tRow && "has no items" & return after tWrong
            end if
            if tAll["row"][tRow]["needs"] is not empty and tAll["row"][word -1 of tAll["row"][tRow]["needs"]] is not an array and \
                  __Ask("saValue", word -1 of tAll["row"][tRow]["needs"]) is not a boolean then
               put tRow && "needs" && tAll["row"][tRow]["needs"] && "which there is not" & return after tWrong
            end if
            put true into tThere[tAll["row"][tRow]["set"]]
         end repeat
      end repeat
   end repeat
   __AssertNone "each row is whole", tWrong
   put kClassic into tNames
   replace ";" with return in tNames
   put empty into tWrong
   repeat for each line tName in tNames
      if tThere[tName] is not true then
         put tName & return after tWrong
      end if
   end repeat
   __AssertNone "none that could be set before has gone", tWrong
end TestEachIsDescribed

-- A value for each, and it is the setting of the name that the row says
on TestEachIsKept
   local tAll, tRow, tKind, tName, tValue, tWrong, tSays, tKeys
   __TakeAll
   put __Ask("saSettings") into tAll
   put the keys of tAll["row"] into tKeys
   sort tKeys
   repeat for each line tRow in tKeys
      put tAll["row"][tRow]["kind"] into tKind
      put tAll["row"][tRow]["set"] into tName
      if tName is empty or tKind is among the items of "words,button,list" or \
            tRow is among the items of "name,folder,inclusionsWay,profiles,setProfile,android_engine,win_fileVersion,win_productVersion,android_backColor,web_color,android_bought" or \
            tRow begins with "target_" then
         next repeat
      end if
      switch tKind
         case "switch"
            put not __Ask("saValue", tRow) into tValue
            break
         case "menu"
            set the itemDelimiter to "|"
            put item 1 of line 2 of tAll["row"][tRow]["items"] into tValue
            set the itemDelimiter to comma
            break
         case "number"
            put 7 into tValue
            break
         default
            put "some words" into tValue
            if tRow ends with "Icon" and tAll["row"][tRow]["ask"] is "own" or tRow is "error_icon" then
               put 1234 into tValue
            end if
            if tRow is "mac_signature" then put "ABCD" into tValue
            if tRow ends with "_identifier" then put "org.example.one" into tValue
            if tRow is "android_documents" then put "image/*" into tValue
      end switch
      put __Ask("saSet", tRow, tValue) into tSays
      if tSays is not empty then
         put tRow && "says" && tSays & return after tWrong
      else if ("x" & __Has(tName)) is not ("x" & tValue) then
         put tRow & ":" && tName && "is" && __Has(tName) && "and not" && tValue & return after tWrong
      else if ("x" & __Ask("saValue", tRow)) is not ("x" & tValue) then
         put tRow && "shows" && __Ask("saValue", tRow) && "and not" && tValue & return after tWrong
      end if
   end repeat
   __AssertNone "each is kept under its name", tWrong
   TestAssert "the stack is to be saved", oxtIDEStackIsEdited(kStack)
end TestEachIsKept

-- What the window does not know of, and looking alone, change nothing
on TestTheRestStays
   local tSettings, tWas
   put "older" into tSettings["some,setting"]
   put "always" into tSettings["emscripten,xtalklibraries"]
   put "org.example.whole" into tSettings["OSX,identifier"]
   put true into tSettings["ios"]
   put "2019 me" into tSettings["OSX,copyright"]
   put "2019 me" into tSettings["Windows,LegalCopyright"]
   set the customProperties["cRevStandaloneSettings"] of stack kStack to tSettings
   oxtIDESetUnedited kStack
   put arrayEncode(the customProperties["cRevStandaloneSettings"] of stack kStack) into tWas
   TestAssert "nothing is missing that the builder takes in another way", __Ask("saTake", kStack) is false
   get __Ask("saSettings")
   TestAssert "looking changes nothing", arrayEncode(the customProperties["cRevStandaloneSettings"] of stack kStack) is tWas
   TestAssert "and leaves nothing to save", not oxtIDEStackIsEdited(kStack)
   get __Ask("saSet", "win_company", "Example")
   __AssertSame "a change is kept", __Has("Windows,companyname"), "Example"
   __AssertSame "and what it has not to do with", __Has("some,setting") & comma & __Has("emscripten,xtalklibraries") & comma & __Has("ios"), "older,always,true"
end TestTheRestStays

on TestTheName
   __AssertSame "a new one is the stack's", __Ask("saValue", "name"), kStack
   TestAssert "a name that is no file's is refused", __Ask("saSet", "name", "a/b") is not empty
   TestAssert "and no name", __Ask("saSet", "name", empty) is not empty
   get __Ask("saSet", "win_description", "My own words")
   __AssertSame "another one", __Ask("saSet", "name", "Foo Bar.exe"), empty
   __AssertSame "without what a system adds", __Has("name"), "Foo Bar"
   __AssertSame "the names made of it follow", __Has("Windows,ProductName") & comma & __Has("OSX,name"), "Foo Bar,Foo Bar"
   __AssertSame "but not what somebody wrote", __Has("Windows,FileDescription"), "My own words"
end TestTheName

-- LiveCode's words for the identifier had a gap where the company's name was
on TestANewStack
   local tLibrary
   revSBDefaultStandaloneSettings kStack, tLibrary
   TestAssert "the library gives scripts what it gave them", tLibrary["OSX,identifier"] is "com.." & toLower(kStack)
   __AssertSame "a new stack's identifier has no gap", __Has("OSX,identifier"), "com.yourcompany." & toLower(kStack)
   TestAssert "nor have its copyright notices", __Has("OSX,copyright") ends with " All rights reserved worldwide" and \
         __Has("OSX,copyright") is __Has("Windows,LegalCopyright") and not (__Has("OSX,copyright") contains "  ")
   local tSettings
   put "com..kept" into tSettings["OSX,identifier"]
   put "2019  All rights reserved worldwide" into tSettings["OSX,copyright"]
   __Take tSettings
   __AssertSame "an identifier that a stack has is kept", __Has("OSX,identifier"), "com..kept"
   __AssertSame "and its copyright notice", __Has("OSX,copyright"), "2019  All rights reserved worldwide"
   set the cUserOrganisation of stack "Home" to "Ex Ample"
   __Take empty
   __AssertSame "a company's name is where it was", __Ask("saValue", "mac_identifier"), "com.example." & toLower(kStack)
   set the cUserOrganisation of stack "Home" to empty
end TestANewStack

on TestTheMac
   local tSettings
   put true into tSettings["MacOSX x86-32"]
   put true into tSettings["MacOSX PowerPC-32"]
   __Take tSettings
   TestAssert "a stack of 32-bit Macs is built for Intel Macs", __Ask("saValue", "target_MacOSX x86-64")
   -- (they could not be turned off but on a Mac)
   __AssertSame "which can be turned off on each system", __Ask("saSet", "target_MacOSX x86-64", false), empty
   TestAssert "and is off then", not __Ask("saValue", "mac_on")
   __AssertSame "with no old one left", __Has("MacOSX x86-32") & __Has("MacOSX PowerPC-32"), empty
   if the platform is "macos" then
      __AssertSame "Apple silicon on a Mac", __Ask("saSet", "target_MacOSX x64-ARM64", true), empty
   else
      TestAssert "Apple silicon needs a Mac", __Ask("saSet", "target_MacOSX x64-ARM64", true) is not empty
      put true into tSettings["MacOSX x64-ARM64"]
      __Take tSettings
      TestAssert "what was chosen on one is shown", __Ask("saValue", "target_MacOSX x64-ARM64")
      TestAssert "and only that", not __Ask("saValue", "target_MacOSX x86-64")
   end if
   __AssertSame "one turns the other off", __Ask("saSet", "target_MacOSX x86-64", true) & __Has("MacOSX x64-ARM64"), "false"
   TestAssert "an identifier needs its dots", __Ask("saSet", "mac_identifier", "mine") is not empty
end TestTheMac

on TestWindows
   -- (the two boxes of the classic window for it showed what was not so)
   TestAssert "it is sharp to begin with, as the builder has it", __Ask("saValue", "win_scaling") is (__Ask("saDefault", "win_scaling"))
   __AssertSame "a version", __Ask("saSet", "win_fileVersion", "2.10"), empty
   __AssertSame "has four parts", __Has("Windows,fileversion1") & comma & __Has("Windows,fileversion2") & comma & \
         __Has("Windows,fileversion3") & comma & __Has("Windows,fileversion4"), "2,10,0,0"
   __AssertSame "and is shown so", __Ask("saValue", "win_fileVersion"), "2.10.0.0"
   TestAssert "no words", __Ask("saSet", "win_fileVersion", "1.beta") is not empty
   TestAssert "nor too much", __Ask("saSet", "win_fileVersion", "70000") is not empty
   __AssertSame "the standard icon has no path", __Ask("saValue", "win_icon"), empty
end TestWindows

on TestAndroid
   local tSettings, tNames
   __AssertSame "one processor", __Ask("saSet", "arch_arm64", true), empty
   TestAssert "turns Android on", __Has("Android") is true and __Has("Android,arm64") is true
   get __Ask("saSet", "arch_x86_64", true)
   TestAssert "two", __Has("Android,arm64") is true and __Has("Android,x86_64") is true
   get __Ask("saSet", "arch_arm64", false)
   get __Ask("saSet", "arch_x86_64", false)
   TestAssert "none turns it off", __Has("Android") is false

   -- what a script asked for stays, also when the window does not know it
   put true into tNames["INTERNET"]
   put true into tNames["SOMETHING_NEW"]
   put tNames into tSettings["android,application permissions"]
   put true into tSettings["Android"]
   __Take tSettings
   TestAssert "a stack that chose no processor has the one it always had", __Ask("saValue", "arch_armv7")
   get __Ask("saSet", "perm_2", true)
   put the cRevStandaloneSettings["android,application permissions"] of stack kStack into tNames
   TestAssert "another permission", tNames["CAMERA"] is true
   TestAssert "with the ones it had", "INTERNET" is among the keys of tNames and "SOMETHING_NEW" is among the keys of tNames
   get __Ask("saSet", "perm_2", false)
   put the cRevStandaloneSettings["android,application permissions"] of stack kStack into tNames
   TestAssert "one that is off is not there", "CAMERA" is not among the keys of tNames

   get __Ask("saSet", "need_1", "required")
   put the cRevStandaloneSettings["android,device capabilities"] of stack kStack into tNames
   __AssertSame "what it needs of a device", tNames["hardware.camera"], "required"
   get __Ask("saSet", "need_1", "none")
   put the cRevStandaloneSettings["android,device capabilities"] of stack kStack into tNames
   TestAssert "and no more", "hardware.camera" is not among the keys of tNames

   get __Ask("saSet", "android_bought", true)
   __AssertSame "selling", __Has("android,inAppPurchasing") & comma & __Has("android,billingProvider"), "true,Google"
   get __Ask("saSet", "android_backColor", "255,128,0")
   __AssertSame "a color as the builder takes it", __Has("android,adaptive icon background"), "#FF8000"
   __AssertSame "and as it is shown", __Ask("saValue", "android_backColor"), "255,128,0"
   TestAssert "kinds of documents", __Ask("saSet", "android_documents", "pictures") is not empty
   TestAssert "an identifier", __Ask("saSet", "android_identifier", "com.1st") is not empty
   get __Ask("saSet", "android_engine", true)
   __AssertSame "the engine", __Has("android,engine"), "beyond"
end TestAndroid

-- A switch for each, and only its own line is changed
on TestTheInclusions
   local tAll, tRow, tKeys, tTitle, tWrong, tSettings, tBefore, tCount
   put "select" into tSettings["inclusions"]
   put "com.example.notInstalled" into tSettings["extensions"]
   put "Somebody's Library" into tSettings["scriptLibraries"]
   put false into tSettings["answerDialog"]
   __Take tSettings
   put __Ask("saSettings") into tAll
   put the keys of tAll["row"] into tKeys
   filter lines of tKeys with "include_*"
   put the number of lines of tKeys into tCount
   TestAssert "there are some", tCount > 10
   repeat for each line tRow in tKeys
      put tAll["row"][tRow]["label"] into tTitle
      put __Ask("saValue", tRow) into tBefore
      if tTitle is "Answer Dialog" then
         TestAssert "the Answer dialog can be left out", tBefore is false
      end if
      get __Ask("saSet", tRow, not tBefore)
      if __Ask("saValue", tRow) is tBefore then
         put tTitle && "does not change" & return after tWrong
      end if
      get __Ask("saSet", tRow, tBefore)
      if __Ask("saValue", tRow) is not tBefore then
         put tTitle && "does not change back" & return after tWrong
      end if
   end repeat
   __AssertNone "each goes on and off", tWrong
   TestAssert "what is not installed here stays", "com.example.notInstalled" is among the lines of __Has("extensions") and \
         "Somebody's Library" is among the lines of __Has("scriptLibraries")
   -- in the order of their titles
   local tTitles, tSorted, tCard
   put tAll["card"]["inclusions_parts"]["rows"] into tCard
   repeat for each line tRow in tCard
      put tAll["row"][tRow]["label"] & return after tTitles
   end repeat
   put tTitles into tSorted
   sort lines of tSorted
   __AssertSame "in the order of their titles", tTitles, tSorted
end TestTheInclusions

on TestTheSearch
   local tSettings
   set the script of stack kStack to "on mouseUp" & return & "put revXMLTree(1,,,,,) into x" & return & "answer x" & return & "end mouseUp"
   put "search" into tSettings["inclusions"]
   __Take tSettings
   __AssertSame "it says what it finds", __Ask("saDo", "find"), empty
   TestDiagnostic __Ask("saValue", "found")
   TestAssert "what the scripts use", __Ask("saValue", "found") contains "XML"
   TestAssert "nothing is kept", __Has("externals") is empty and __Has("extensions") is empty
   __AssertSame "the way stays", __Has("inclusions"), "search"
   get __Ask("saSet", "inclusionsWay", "select")
   get __Ask("saSettings")
   __AssertSame "chosen from it", __Ask("saDo", "find"), "Chosen: what your stacks use now."
   TestAssert "it is kept then", __Has("externals") & __Has("extensions") & __Has("scriptLibraries") contains "XML"
end TestTheSearch

on TestTheFiles
   local tFile
   put sFolder & "/words.txt" into tFile
   put "x" into url("file:" & tFile)
   create folder sFolder & "/more"
   __AssertSame "a file and a folder", __Ask("saAdd", "files", tFile & return & sFolder & "/more"), empty
   __AssertSame "are kept from the stack's folder", __Has("files"), "words.txt" & return & "more/*"
   TestAssert "one that is there is not added twice", __Ask("saAdd", "files", tFile) is not empty and the number of lines of __Has("files") is 2
   delete file tFile
   TestAssert "one that has gone is marked", line 1 of __Ask("saValue", "files") contains "Not found"
   get __Ask("saDo", "filesRemove", 1)
end TestTheFiles
