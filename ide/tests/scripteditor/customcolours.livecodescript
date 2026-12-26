script "ScriptEditorCustomColours"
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

-- OXT-Beyond: the script colours a person picks (Preferences > Script
-- Editor, the scheme Custom) are kept on every desktop system. Their file is
-- two folders down from the person's preferences. "create folder" makes only
-- the last folder of a path, so on Windows and macOS the file had no place,
-- and was neither written nor read, unless there was an "xtalk" folder
-- (OpenXTalk Lite's) already.
--
-- The scripts ask which system they are on, where its folders are and which
-- colour the person picks. Each test gives them the answers of one system,
-- with new folders of its own, and leaves the rest of the scripts alone.

constant kPicked = "1,2,3"
constant kPickedLine = 5

local sFolder, sPopup, sUtilities, sSwatchScript, sUpdateScript, sScheme

on TestSetup
   put the temporary folder & "/oxt-custom-colours-" & the milliseconds into sFolder
   create folder sFolder
   create folder sFolder & "/Roaming"
   create folder sFolder & "/Library-Preferences"
   create folder sFolder & "/Home"

   put revIDEGetPreference("cScriptEditor,colorization,scheme") into sScheme

   -- the popup is a substack of the preferences' stack file
   get the short name of stack "revPreferencesGUI"
   put the long id of card 1 of stack "CustomScriptCol" into sPopup
   put the script of graphic "cSwatch" of sPopup into sSwatchScript
   put the script of button "update" of sPopup into sUpdateScript
   set the cClickedPart of graphic "cSwatch" of sPopup to empty
   -- (its card would fill it once more when nothing else happens)
   set the hasFired of sPopup to true

   create invisible stack "customcolours utilities"
   put the long id of it into sUtilities
end TestSetup

on TestTeardown
   close stack "CustomScriptCol"
   set the script of graphic "cSwatch" of sPopup to sSwatchScript
   set the script of button "update" of sPopup to sUpdateScript
   delete sUtilities
   revIDESetPreference "cScriptEditor,colorization,scheme", sScheme
   revDeleteFolder sFolder
end TestTeardown

-- The script, with the answers that system would give it
private function __On pPlatform, pScript
   replace "the platform" with quote & pPlatform & quote in pScript
   replace "specialFolderPath(0x001a)" with quote & sFolder & "/Roaming" & quote in pScript
   replace "specialFolderPath(" & quote & "Preferences" & quote & ")" \
         with quote & sFolder & "/Library-Preferences" & quote in pScript
   replace "specialFolderPath(" & quote & "Home" & quote & ")" with quote & sFolder & "/Home" & quote in pScript
   replace "answer color with (the backgroundColor of me)" with "put" && quote & kPicked & quote && "into it" in pScript
   return pScript
end __On

-- What the script editor loads for the scheme Custom, or "its own" when it
-- keeps the colours it has
private function __Loaded
   local tPrefs
   put "its own" into tPrefs["colorization,config"]
   dispatch "seColorizationLoadScheme" to sUtilities with "Custom", tPrefs
   return tPrefs["colorization,config"]
end __Loaded

private command __ColoursAreKept pPlatform, pFile
   local tKept, tLine

   set the script of sUtilities to __On(pPlatform, the script of stack "revSEUtilities")
   set the script of graphic "cSwatch" of sPopup to __On(pPlatform, sSwatchScript)
   set the script of button "update" of sPopup to __On(pPlatform, sUpdateScript)

   -- The editor may be the first to ask. There are no colours yet
   TestAssert "no colours before any are picked:" && pPlatform, __Loaded() is "its own"

   -- The window opens with the colours to start from, and keeps them
   lock messages
   open stack "CustomScriptCol"
   unlock messages
   send "mousedown" to button "update" of sPopup
   repeat 60 times
      if the cClickedPart of graphic "cSwatch" of sPopup is not empty then exit repeat
      wait 50 milliseconds with messages
   end repeat
   put URL ("file:" & sFolder & pFile) into tKept
   TestAssert "the colours to start from are kept:" && pPlatform, \
         the number of lines of tKept > kPickedLine and tKept is field "defaultCustom" of sPopup

   TestAssert "the first line is picked:" && pPlatform, \
         the hilitedLine of field "iHateArrays" of sPopup is 1 and the cClickedPart of graphic "cSwatch" of sPopup is 1

   -- A colour that is picked is kept, and is what the editor loads
   set the cClickedPart of graphic "cSwatch" of sPopup to kPickedLine
   send "mouseUp" to graphic "cSwatch" of sPopup
   put URL ("file:" & sFolder & pFile) into tKept
   put line kPickedLine of tKept into tLine
   TestAssert "a picked colour is kept:" && pPlatform, the last word of tLine is kPicked
   TestAssert "the other colours are as they were:" && pPlatform, \
         line 1 to kPickedLine - 1 of tKept is line 1 to kPickedLine - 1 of field "defaultCustom" of sPopup
   TestAssert "the script editor loads the picked colour:" && pPlatform, \
         __Loaded() is tKept and tKept is not empty
end __ColoursAreKept

on TestCustomColoursOnWindows
   __ColoursAreKept "Win32", "/Roaming/xtalk/Preferences/customScriptColours.dat"
end TestCustomColoursOnWindows

on TestCustomColoursOnMacOS
   __ColoursAreKept "MacOS", "/Library-Preferences/xtalk/Preferences/customScriptColours.dat"
end TestCustomColoursOnMacOS

-- The file's name begins with "Preferences" here, and stays so: it is where
-- the colours are that people have
on TestCustomColoursOnLinux
   __ColoursAreKept "Linux", "/Home/.runrev/xtalk/PreferencescustomScriptColours.dat"
end TestCustomColoursOnLinux

-- With the folder there already, as after OpenXTalk Lite, nothing changes:
-- the colours in it are the ones that load
on TestColoursThatAreThereAlready
   local tFile, tColours
   put sFolder & "/Roaming/xtalk/Preferences" into tFile
   create folder sFolder & "/Roaming/xtalk"
   create folder tFile
   put "/customScriptColours.dat" after tFile
   put "class comment none 1,1,1" & return & "class identifier none 2,2,2" & return & \
         "class literal none 3,3,3" & return into tColours
   put tColours into URL ("file:" & tFile)

   set the script of sUtilities to __On("Win32", the script of stack "revSEUtilities")
   TestAssert "the colours that are there are loaded", __Loaded() is tColours
   TestAssert "and are left as they are", URL ("file:" & tFile) is tColours
end TestColoursThatAreThereAlready
