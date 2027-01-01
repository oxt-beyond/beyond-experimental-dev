script "ScriptEditorPrintColours"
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

-- OXT-Beyond: a script printed from a dark Script Editor. Paper is white, and
-- the page had the light words of that editor, most of them too light to
-- read. The page has the light scheme's colours now. A light editor prints
-- the colours it shows, as before.
--
-- The tests use the real editor, with a script in front of the IDE's. It takes
-- what the editor hands to the printing library, which is what gets on the
-- page, and says which appearance the system has.

constant kBackground = "cScriptEditor,editor,backgroundcolor"
constant kScheme = "cScriptEditor,colorization,scheme"

local sTarget, sEditor, sFront, sStored

on TestSetup
   local tLine, tEnd
   put the customProperties of stack "revPreferences" into sStored

   -- a word of each kind that the schemes have colours for
   create invisible stack "ScriptEditorPrintColoursTarget"
   put the long id of it into sTarget
   set the script of sTarget to "-- a comment" & return & \
         "/* a comment" & return & "of two lines */" & return & \
         "local sText" & return & return & \
         "on mouseUp pButton" & return & \
         "   put the width of me & " & quote & "points" & quote && "into sText # wide" & return & \
         "   if sText is not empty and pButton is 12 then" & return & \
         "      put toUpper(sText) into field 1" & return & \
         "   else" & return & "      exit mouseUp" & return & "   end if" & return & \
         "end mouseUp"

   create invisible stack "ScriptEditorPrintColoursFront"
   create button "Front" in card 1 of stack "ScriptEditorPrintColoursFront"
   put the long id of it into sFront
   set the script of sFront to "on oxtPrintText pText" & return & \
         "   set the cPrinted of me to pText" & return & "end oxtPrintText" & return & \
         "on oxtShowPrintDialog" & return & "end oxtShowPrintDialog" & return & \
         "function oxtIDEAppearanceIsDark" & return & \
         "   return the cDark of me is true" & return & "end oxtIDEAppearanceIsDark"
   insert the script of sFront into front

   -- The IDE opens the editor when it has time: half a second here, and on a
   -- slow machine what it takes
   edit the script of sTarget
   put empty into sEditor
   put the milliseconds + 60000 into tEnd
   repeat while the milliseconds < tEnd
      repeat for each line tLine in the openStacks
         if tLine begins with "revNewScriptEditor" then
            if the text of field "Script" of group "Editor" of stack tLine contains "of two lines" then
               put the long id of stack tLine into sEditor
               exit repeat
            end if
         end if
      end repeat
      if sEditor is not empty then exit repeat
      wait 50 milliseconds with messages
   end repeat
end TestSetup

on TestTeardown
   local tPreference, tNow
   __Editor sStored[kBackground], sStored[kScheme]
   remove the script of sFront from front
   if sEditor is not empty then close stack (the short name of sEditor)
   delete stack "ScriptEditorPrintColoursFront"
   delete stack "ScriptEditorPrintColoursTarget"

   -- (a preference that was not stored is not stored again)
   put the customProperties of stack "revPreferences" into tNow
   repeat for each line tPreference in kBackground & return & kScheme
      if tPreference is not among the lines of the keys of sStored then delete variable tNow[tPreference]
   end repeat
   set the customProperties of stack "revPreferences" to tNow
end TestTeardown

-- The editor with this background and scheme from the preferences, on a system
-- with this appearance
private command __Editor pBackground, pScheme, pAppearance
   revIDESetPreference kBackground, pBackground
   revIDESetPreference kScheme, pScheme
   set the cDark of sFront to pAppearance is "dark"
   if sEditor is not empty then dispatch "revSEUpdate" to sEditor
end __Editor

private function __Shown
   return the htmlText of field "Script" of group "Editor" of sEditor
end __Shown

-- What the editor hands to the printer
private function __Printed
   set the cPrinted of sFront to empty
   dispatch "actionPrint" to sEditor
   return the cPrinted of sFront
end __Printed

-- The brightness of the lightest words, from 0 to 255
private function __Lightest pHtmlText
   local tColour, tLightest, tOffset, tSkip
   put 0 into tLightest
   put 0 into tSkip
   repeat forever
      put offset("<font color=" & quote & "#", pHtmlText, tSkip) into tOffset
      if tOffset is 0 then exit repeat
      add tOffset + 13 to tSkip
      put char tSkip + 1 to tSkip + 6 of pHtmlText into tColour
      put max(tLightest, (baseConvert(char 1 to 2 of tColour, 16, 10) * 299 + \
            baseConvert(char 3 to 4 of tColour, 16, 10) * 587 + \
            baseConvert(char 5 to 6 of tColour, 16, 10) * 114) div 1000) into tLightest
   end repeat
   return tLightest
end __Lightest

-- Whether the editor opened, for the tests that need it
private function __Opened pTest
   TestAssert "the editor opens:" && pTest, sEditor is not empty
   return sEditor is not empty
end __Opened

private command __PrintsAsLight pWhat, pLight
   local tShown, tPrinted
   put __Shown() into tShown
   TestAssert "the editor has light words:" && pWhat, __Lightest(tShown) > 200
   put __Printed() into tPrinted
   TestAssert "the page is a light editor's:" && pWhat, tPrinted is pLight and tPrinted is not empty
   TestAssert "the editor keeps its own colours:" && pWhat, __Shown() is tShown
   -- (the engine colours what is typed next with the scheme it was given last)
   dispatch "scriptColorize" to group "Editor" of sEditor with "script"
   TestAssert "and has them for what is typed next:" && pWhat, __Shown() is tShown
end __PrintsAsLight

on TestDarkEditors
   local tLight
   if not __Opened("dark editors") then exit TestDarkEditors

   __Editor "255,255,255", "default"
   put __Shown() into tLight
   TestAssert "a light editor's words are dark", __Lightest(tLight) < 128

   __Editor "default", "default", "dark"
   __PrintsAsLight "the dark appearance", tLight
   __Editor "30,30,30", "default"
   __PrintsAsLight "a dark background", tLight
   __Editor "0,0,0", "vibrant"
   __PrintsAsLight "a scheme for a dark background", tLight
end TestDarkEditors

-- These have always printed the colours they show
on TestLightEditors
   local tScheme, tShown
   if not __Opened("light editors") then exit TestLightEditors

   repeat for each item tScheme in "default,revolution classic,oxt lite light,vibrant"
      __Editor "default", tScheme
      put __Shown() into tShown
      TestAssert "the page has what the editor shows:" && tScheme, __Printed() is tShown and tShown is not empty
      TestAssert "the editor keeps its colours:" && tScheme, __Shown() is tShown
   end repeat
end TestLightEditors
