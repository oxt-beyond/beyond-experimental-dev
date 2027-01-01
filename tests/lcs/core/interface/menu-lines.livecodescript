script "CoreInterfaceMenuLines"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */


/*
The text of a menu says how each line of it looks: "(" before a line disables it, and
"!n" and "!u" before it are a check mark and a diamond that are off, "!c" and "!r" the
same that are on. To disable, enable, hilite or unhilite a line is to change these
marks.
*/

on TestSetup
   create invisible stack "MenuLines"
end TestSetup

on TestTeardown
   if there is a stack "MenuLines" then delete stack "MenuLines"
end TestTeardown

private command __Make pText
   set the defaultStack to "MenuLines"
   create button "menu"
   set the style of button "menu" to "menu"
   set the text of button "menu" to replaceText(pText, "/", return)
end __Make

private command __AssertText pExpected, pWhat
   TestAssertIs pWhat, replaceText(the text of button "menu", return, "/"), pExpected
end __AssertText

private command __AssertRefused pLine, pName, pWhat
   local tError
   try
      do pLine
   catch tError
   end try
   TestAssert pWhat, TestErrorMatches(tError, pName)
end __AssertRefused

on TestDisabledLines
   __Make "One/Two/Three"
   disable line 2 of button "menu"
   __AssertText "One/(Two/Three", "disabled"
   disable line 2 of button "menu"
   __AssertText "One/(Two/Three", "and once more"
   disable menuItem 1 of button "menu"
   __AssertText "(One/(Two/Three", "a menuItem"
   enable line 2 of button "menu"
   __AssertText "(One/Two/Three", "enabled"
   enable line 2 of button "menu"
   __AssertText "(One/Two/Three", "and once more"
   set the disabled of line 3 of button "menu" to true
   __AssertText "(One/Two/(Three", "by the property disabled"
   set the enabled of line 1 of button "menu" to true
   __AssertText "One/Two/(Three", "by the property enabled"
   set the enabled of line 1 of button "menu" to false
   __AssertText "(One/Two/(Three", "enabled is false"
end TestDisabledLines

on TestLinesWithAMark
   __Make "Copy/!nSmart Quotes/!uSmall"
   hilite line 2 of button "menu"
   __AssertText "Copy/!cSmart Quotes/!uSmall", "a check mark"
   hilite line 3 of button "menu"
   __AssertText "Copy/!cSmart Quotes/!rSmall", "a diamond"
   hilite line 3 of button "menu"
   __AssertText "Copy/!cSmart Quotes/!rSmall", "and once more"
   disable line 2 of button "menu"
   unhilite line 2 of button "menu"
   __AssertText "Copy/(!nSmart Quotes/!rSmall", "a line that is disabled"
   set the hilited of line 2 of button "menu" to true
   __AssertText "Copy/(!cSmart Quotes/!rSmall", "by the property hilited"
   set the hilited of line 3 of button "menu" to false
   __AssertText "Copy/(!cSmart Quotes/!uSmall", "hilited is false"
   hilite line 1 of button "menu"
   __AssertText "Copy/(!cSmart Quotes/!uSmall", "a line without a mark"
end TestLinesWithAMark

-- (the engine once looked for the marks past the end of the text)
on TestALineThatIsNotThere
   __Make "One/Two/Three"
   enable line 9 of button "menu"
   hilite line 9 of button "menu"
   unhilite line 9 of button "menu"
   __AssertText "One/Two/Three", "enabled and hilited"
   disable line 9 of button "menu"
   __AssertText "One/Two/Three(", "disabled"
   set the text of button "menu" to empty
   enable line 1 of button "menu"
   hilite line 1 of button "menu"
   __AssertText empty, "no line at all"
   disable line 1 of button "menu"
   __AssertText "(", "no line at all, disabled"
end TestALineThatIsNotThere

on TestTheMarksAreNotRead
   __Make "One/(Two/Three"
   repeat for each item tWord in "disabled,enabled,hilited"
      __AssertRefused "get the" && tWord && "of line 2 of button" && quote & "menu" & quote, \
            "EE_OBJECT_GETNOPROP", tWord && "of a line"
   end repeat
end TestTheMarksAreNotRead

on TestOldWordsOfAMenuButton
   __Make "One/Two"
   TestAssertIs "unicodeText", textDecode(the unicodeText of button "menu", "UTF-16"), "One" & return & "Two"
   set the unicodeText of button "menu" to textEncode("Eins" & return & "Zwei", "UTF-16")
   __AssertText "Eins/Zwei", "unicodeText is set"

   TestAssertIs "acceleratorText", the acceleratorText of button "menu", empty
   set the acceleratorText of button "menu" to "Ctrl+K"
   TestAssertIs "acceleratorText is set", the acceleratorText of button "menu", "Ctrl+K"
   TestAssertIs "unicodeAcceleratorText", \
         textDecode(the unicodeAcceleratorText of button "menu", "UTF-16"), "Ctrl+K"

   repeat for each item tWord in "armed,visited"
      TestAssertIs tWord, value("the" && tWord && "of button 1"), false
      do "set the" && tWord && "of button 1 to true"
      TestAssertIs tWord && "is set", value("the" && tWord && "of button 1"), true
   end repeat
end TestOldWordsOfAMenuButton

-- What menuPick is told when a line of a popup menu is chosen by a script: the line,
-- after those that it is in, which are the ones before it with a tab less each. Where
-- there is none of them it is "(null)". (A first line that began with a tab ended the
-- engine.)
global gMenuLinesPicked

private function __Picks pText
   local tPicks
   put replaceText(pText, "/", return) into pText
   set the text of button "menu" to replaceText(pText, ">", tab)
   repeat with tLine = 1 to the number of lines of pText
      put empty into gMenuLinesPicked
      set the menuHistory of button "menu" to tLine
      put gMenuLinesPicked & "/" after tPicks
   end repeat
   delete global gMenuLinesPicked
   return tPicks
end __Picks

on TestWhatAPopupMenuPicks
   __Make "One/Two"
   set the menuMode of button "menu" to "popup"
   set the script of button "menu" to "on menuPick pWhat" & return & "global gMenuLinesPicked" & return & \
         "put pWhat into gMenuLinesPicked" & return & "end menuPick"
   TestAssertIs "lines", __Picks("a/b"), "a/b/"
   TestAssertIs "lines in lines", __Picks("a/>b/>>c/>>>d/e"), "a/a|b/a|b|c/a|b|c|d/e/"
   TestAssertIs "the last one before it counts", __Picks("a/>b/>c/d/>e"), "a/a|b/a|c/d/d|e/"
   TestAssertIs "tags", __Picks("a|x/>b|y/>>c|z"), "a|x/a|x|b|y/a|x|b|y|c|z/"
   TestAssertIs "marks", __Picks("(a/>b/-/c"), "a/a|b/-/c/"
   TestAssertIs "one that is left out", __Picks("a/>>b/c"), "a/a|(null)|b/c/"
   TestAssertIs "two that are left out", __Picks("a/>>>b"), "a/a|(null)|(null)|b/"
   TestAssertIs "one in the middle", __Picks("a/>b/>>>c"), "a/a|b/a|b|(null)|c/"
   TestAssertIs "the first line has a tab", __Picks(">b"), "(null)|b/"
   TestAssertIs "the first line has two", __Picks(">>b/a"), "(null)|(null)|b/a/"
end TestWhatAPopupMenuPicks
