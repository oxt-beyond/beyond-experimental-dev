script "CoreInterfaceMenuKeysWithNames"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
The keys of the items of a menu when a key has a name (Run/F5) and when words say what is held down with it
(Three/shift alt F3), and the marks in an item that are not read as marks as they are doubled (a//b). The keys are real
ones on the screen. menu-keys.livecodescript has the keys that are letters, with the command "type".
*/

local sLibrary

on TestSetup
   local tProblem, tName
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put KeysAndMouseStart() into tProblem
   if tProblem is not empty then
      throw "there are no keys:" && tProblem
   end if
   create stack "NamedKeys"
   set the defaultStack to "NamedKeys"
   create group "Bar"
   set the itemDelimiter to comma
   repeat for each item tName in "File,Edit"
      create button tName in group "Bar"
      set the style of button tName of group "Bar" to "menu"
      set the menuMode of button tName of group "Bar" to "pulldown"
      set the script of button tName of group "Bar" to "on menuPick pWhat" & return & \
            "Say" && quote & tName & ":" & quote && "& pWhat" & return & "end menuPick"
   end repeat
   wait 50 milliseconds with messages
   KeysAndMouse "focus" && the windowId of stack "NamedKeys"
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   if there is a stack "NamedKeys" then
      delete stack "NamedKeys"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

-- What is picked with a key, such as Shift_L+F5
private function PickedWith pKeys
   local tDo, tKey, tUp
   set the itemDelimiter to "+"
   repeat for each item tKey in item 1 to -2 of pKeys
      put "press" && tKey & ";" & space after tDo
      put ";" && "release" && tKey after tUp
   end repeat
   get WhatWasSaid()
   KeysAndMouse tDo & "key" && item -1 of pKeys & tUp
   TestAssertIs "done:" && pKeys, the result, empty
   set the defaultStack to "NamedKeys"
   return WhatWasSaid()
end PickedWith

-- (Shift counts for letters only, so the item that asks for it here is picked without it)
on TestKeysWithNames
   local tCase
   set the defaultStack to "NamedKeys"
   put "Run/F5" & return & "Next/^Tab" & return & "Three/shift alt F3" & return & "Cut/shift Delete" & return & \
         "End/command End" & return & "Gap/^space" & return & "Enter/#Return" & return & "Up/^ up|tagged" into button "File" of group "Bar"
   put "More" & return & tab & "Down/cmd pgdown" & return & tab & "Plus/^KP_add" & return & "Insert/opt Insert" & return & \
         "None/^nothing" & return & "(Off/F7" into button "Edit" of group "Bar"
   repeat for each item tCase in "F5 File:Run,Shift_L+F5,Control_L+F5,Control_L+Tab File:Next,Tab,Alt_L+F3 File:Three,Shift_L+Alt_L+F3,F3," & \
         "Delete File:Cut,Shift_L+Delete,Control_L+End File:End,End,Control_L+space File:Gap,Alt_L+Return File:Enter,Return," & \
         "Control_L+Up File:tagged,Up,Control_L+Next Edit:More|Down,Control_L+KP_Add Edit:More|Plus,Alt_L+Insert Edit:Insert,Control_L+n,F7"
      TestAssertIs word 1 of tCase, PickedWith(word 1 of tCase), word 2 of tCase
   end repeat
end TestKeysWithNames

-- A mark that is there twice is one in the text, and \ makes the next character one
on TestMarksThatAreText
   local tCase
   repeat for each line tCase in "a//b=Edit:a/b" & return & "Tom && Jerry=Edit:Tom & Jerry" & return & "((x))=Edit:(x))" & return & \
         "!r!!x=Edit:!x" & return & "!!x=Edit:!x" & return & "!cx=Edit:x" & return & "x!y(z=Edit:x!y(z" & return & "\(x=Edit:(x" & return & "a\/b=Edit:a/b" & return & \
         "a\\b=Edit:a\b" & return & "&File=Edit:File" & return & "F&&&ile=Edit:F&ile" & return & "(!cx=" & return & "!n(x="
      set the defaultStack to "NamedKeys"
      set the itemDelimiter to "="
      put item 1 of tCase & "/^J" into button "Edit" of group "Bar"
      TestAssertIs item 1 of tCase, PickedWith("Control_L+j"), item 2 of tCase
   end repeat
end TestMarksThatAreText
