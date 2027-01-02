script "CoreInterfaceDarkDesktop"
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
What a desktop with a dark look does to stacks. One that gives a field, a button, a group, a card
or itself a light colour and says nothing of its words has them in black there too, as they were
when it was made, and everything else has the look's own.

Another program runs with such a look, and says what colour the words have.
*/

local sLibrary, sFolder, sWords

on TestSetup
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_other-program.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put TestMakeFolder() into sFolder
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      OtherProgramStop
      stop using stack sLibrary
      delete stack sLibrary
   end if
   if sFolder is not empty then
      TestRemoveFolder sFolder
      put empty into sFolder
   end if
end TestTeardown

-- A program with this look. GTK 2 takes the colours from a file. GTK 3 has such looks of its own, and the name that the
-- user has chosen from another file
private command ProgramWith pName, pWindow, pField, pWords, pGtk3
   local tStyle, tState
   put "gtk-theme-name =" && Quoted(pName) & return & "style" && Quoted("all") && "{" & return into tStyle
   repeat for each item tState in "NORMAL,ACTIVE,PRELIGHT,INSENSITIVE"
      put "bg[" & tState & "] =" && Quoted(pWindow) & return & "base[" & tState & "] =" && Quoted(pField) & return & \
            "fg[" & tState & "] =" && Quoted(pWords) & return & "text[" & tState & "] =" && Quoted(pWords) & return after tStyle
   end repeat
   put "}" & return & "class" && Quoted("GtkWidget") && "style" && Quoted("all") & return after tStyle
   put tStyle into URL ("file:" & sFolder & "/look")
   create folder (sFolder & "/gtk-3.0")
   put "[Settings]" & return & "gtk-theme-name=" & pName & return into URL ("file:" & sFolder & "/gtk-3.0/settings.ini")
   get OtherProgramStart("env GTK_THEME=" & pGtk3 && "XDG_CONFIG_HOME=" & sFolder && "GTK2_RC_FILES=" & sFolder & "/look")
   if it is not empty then
      throw it
   end if
end ProgramWith

private function Quoted pText
   return quote & pText & quote
end Quoted

-- what a script returns there. It is in one line: with a slash between its lines, and ' in place of "
private function OnIt pScript
   replace slash with return in pScript
   replace "'" with quote in pScript
   OtherProgram pScript
   return the result
end OnIt

-- the colour of the words of a control that this script makes
private function WordsOf pScript, pControl
   return OnIt("local tWords/create stack 'Old'/set the rect of stack 'Old' to 100,100,500,400/set the defaultStack to 'Old'/" & \
         pScript & "/put the effective foregroundColor of" && pControl && "into tWords/delete stack 'Old'/return tWords")
end WordsOf

private function IsLight pColor
   return item 1 of pColor + item 2 of pColor + item 3 of pColor > 500
end IsLight

private command TestWords pWhat, pScript, pControl, pExpected
   local tKind
   put "button" into tKind
   if pControl contains "field" then
      put "field" into tKind
   end if
   if pExpected is "the look's" then
      put sWords[tKind] into pExpected
   end if
   TestAssertIs pWhat, WordsOf(pScript, pControl), pExpected
end TestWords

-- what an old stack can have, and what colour its words are in then
private command TestOldStacks
   local tField, tButton, tPattern
   put "create field 'it'/set the rect of field 'it' to 50,50,250,150/put 'Ab Cd' & return & 'Ef Gh' into field 'it'" into tField
   put "create button 'it'/set the rect of button 'it' to 50,50,250,80" into tButton
   put WordsOf(tField, "field 'it'") into sWords["field"]
   put WordsOf(tButton, "button 'it'") into sWords["button"]
   TestDiagnostic "the words of this look:" && sWords["field"] && sWords["button"]
   TestWords "a field that is white", tField & "/set the backgroundColor of field 'it' to 'white'", "field 'it'", "0,0,0"
   TestWords "one that is dark", tField & "/set the backgroundColor of field 'it' to '40,48,64'", "field 'it'", "the look's"
   TestWords "one that says what its words are", tField & "/set the backgroundColor of field 'it' to 'white'/set the foregroundColor of field 'it' to '200,0,0'", \
         "field 'it'", "200,0,0"
   -- it shows what is behind it
   put "/set the opaque of field 'it' to false" after tField
   TestWords "a light stack behind it", tField & "/set the backgroundColor of this stack to '250,250,240'", "field 'it'", "0,0,0"
   TestWords "a light card", tField & "/set the backgroundColor of this card to '250,250,240'", "field 'it'", "0,0,0"
   TestWords "a dark card on a light stack", tField & "/set the backgroundColor of this card to '40,48,64'/set the backgroundColor of this stack to '250,250,240'", \
         "field 'it'", "the look's"
   TestWords "a light group", tField & "/group field 'it'/set the opaque of group 1 to true/set the backgroundColor of group 1 to '250,250,240'", \
         "field 'it'", "0,0,0"
   TestWords "a light group that shows what is behind it", tField & "/group field 'it'/set the opaque of group 1 to false/set the backgroundColor of group 1 to '250,250,240'", \
         "field 'it'", "the look's"
   TestWords "a light group that is not its own", tField & "/create button 'other'/group button 'other'/set the opaque of group 1 to true/" & \
         "set the backgroundColor of group 1 to '250,250,240'", "field 'it'", "the look's"
   -- a picture says nothing of how light it is
   put "/create image 'picture'/set the width of image 'picture' to 8/set the height of image 'picture' to 8/hide image 'picture'" & \
         "/set the backgroundPattern of this stack to the id of image 'picture'" into tPattern
   TestWords "a picture behind it", tField & tPattern, "field 'it'", "the look's"
   -- buttons
   TestWords "a light button", tButton & "/set the backgroundColor of button 'it' to '225,229,236'", "button 'it'", "0,0,0"
   TestWords "a dark button", tButton & "/set the backgroundColor of button 'it' to '40,48,64'", "button 'it'", "the look's"
   TestWords "a button that the look draws, on a light card", tButton & "/set the backgroundColor of this card to '250,250,240'", "button 'it'", "the look's"
   TestWords "a check box on a light card", tButton & "/set the style of button 'it' to 'checkbox'/set the backgroundColor of this card to '250,250,240'", "button 'it'", "0,0,0"
   TestWords "a menu", tButton & "/set the style of button 'it' to 'menu'/set the menuMode of button 'it' to 'option'/" & \
         "set the backgroundColor of button 'it' to '225,229,236'", "button 'it'", "the look's"
   -- a line and a word with a colour of their own
   replace "/set the opaque of field 'it' to false" with empty in tField
   TestWords "a light line in a dark field", tField & "/set the backgroundColor of field 'it' to '40,48,64'/set the backgroundColor of line 1 of field 'it' to 'white'", \
         "word 1 of field 'it'", "0,0,0"
   TestWords "and the one below", tField & "/set the backgroundColor of field 'it' to '40,48,64'/set the backgroundColor of line 1 of field 'it' to 'white'", \
         "word 3 of field 'it'", "the look's"
   TestWords "a dark word in a white field", tField & "/set the backgroundColor of field 'it' to 'white'/set the backgroundColor of word 2 of field 'it' to '20,20,20'", \
         "word 2 of field 'it'", "the look's"
   TestWords "and the one before", tField & "/set the backgroundColor of field 'it' to 'white'/set the backgroundColor of word 2 of field 'it' to '20,20,20'", \
         "word 1 of field 'it'", "0,0,0"
end TestOldStacks

on TestDarkDesktop
   ProgramWith "Night-Dark", "#2b2b2b", "#1e1e1e", "#e6e6e6", "Adwaita:dark"
   TestOldStacks
   TestAssert "the look is a dark one", IsLight(sWords["field"]) and IsLight(sWords["button"])
   TestAssertIs "what a script is told", OnIt("local tSaid/put the systemAppearance into tSaid/set the useDesktopAppearance to true/" & \
         "put space & the systemAppearance after tSaid/return tSaid"), "light dark"
end TestDarkDesktop

on TestLightDesktop
   ProgramWith "Day", "#dcdad5", "#ffffff", "#000000", "Adwaita"
   TestOldStacks
   TestAssertIs "what a script is told", OnIt("local tSaid/put the systemAppearance into tSaid/set the useDesktopAppearance to true/" & \
         "put space & the systemAppearance after tSaid/return tSaid"), "light light"
end TestLightDesktop
