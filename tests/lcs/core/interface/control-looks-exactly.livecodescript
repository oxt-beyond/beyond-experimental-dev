script "CoreInterfaceControlLooksExactly"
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
The controls that the engine draws itself in the looks of a Mac before OS X, of Motif and of Windows 95, to the last dot, so
that a stack that was made for one of them looks as it always did. control-looks.livecodescript has what each state must show
on every system. Here it is the pictures themselves, without any text, as fonts differ.

Each of the tables below has a line for each look, with the start of the digest of the pictures of each control in all of its
states. They are those of the engine of OXT-Beyond 0.2.10, but for two repairs since then: a standing progress bar fills from
the bottom up, and the box of a tabbed button without tabs has no stray line with the look of a Mac. When one differs, take
the pictures of both engines (PictureOf) and compare them.
*/

constant kLooks = "Macintosh,Motif,Windows 95"
constant kPlace = "40,40,200,80"

local sLook, sFont

on TestSetup
   -- (The colours and the curves of other systems and processors can be a little different)
   TestSkipIfNot "platform", "Linux"
   if the processor is not "x86_64" then
      throw "SKIP the pictures are those of x86_64"
   end if
   put the lookAndFeel into sLook
   create invisible stack "LooksExactly"
   set the rect of stack "LooksExactly" to 0,0,300,200
   set the backgroundColor of stack "LooksExactly" to "192,192,192"
end TestSetup

on TestTeardown
   if there is a stack "LooksExactly" then
      set the lookAndFeel to sLook
      delete stack "LooksExactly"
   end if
   if sFont is not empty then
      stop using font file sFont
   end if
end TestTeardown

private function PictureOf
   local tData
   import snapshot from rect "28,5,212,198" of this card
   put the imageData of the last image into tData
   delete the last image
   return tData
end PictureOf

-- The start of the digest of the pictures of a control: as it is, and in each of these states, one in each line, as
-- "property=value;property=value"
private function DigestOf pObject, pStates
   local tState, tSetting, tBefore, tProperty, tAll, tHex
   put md5Digest(PictureOf()) into tAll
   repeat for each line tState in pStates
      put empty into tBefore
      set the itemDelimiter to ";"
      repeat for each item tSetting in tState
         put char 1 to offset("=", tSetting) - 1 of tSetting into tProperty
         put the tProperty of pObject into tBefore[tProperty]
         set the tProperty of pObject to char offset("=", tSetting) + 1 to -1 of tSetting
      end repeat
      put md5Digest(PictureOf()) after tAll
      repeat for each key tProperty in tBefore
         set the tProperty of pObject to tBefore[tProperty]
      end repeat
   end repeat
   get binaryDecode("H8", md5Digest(tAll), tHex)
   return tHex
end DigestOf

private command StartLook pLook
   set the lookAndFeel to pLook
   set the defaultStack to "LooksExactly"
   repeat while there is a control 1
      delete control 1
   end repeat
end StartLook

-- pShown: a line for each picture, as "look:control:digest". pExpected: a line for each look, with the digests in the same order
private command CheckTable pShown, pExpected
   local tLine, tDigest, tNumber
   set the itemDelimiter to ":"
   repeat for each line tLine in pExpected
      repeat for each word tDigest in item 2 of tLine
         add 1 to tNumber
         TestAssertIs item 1 to 2 of line tNumber of pShown, item 1 of tLine & ":" & item 3 of line tNumber of pShown, item 1 of tLine & ":" & tDigest
      end repeat
   end repeat
   TestAssertIs "pictures", the number of lines of pShown, tNumber
end CheckTable

on TestButtons
   local tLook, tStyle, tShown
   repeat for each item tLook in kLooks
      repeat for each item tStyle in "standard,rectangle,roundrect,oval,shadow,opaque,transparent,checkBox,radioButton"
         StartLook tLook
         create button "one"
         set the rect of button "one" to kPlace
         set the style of button "one" to tStyle
         set the showName of button "one" to false
         put tLook & ":" & tStyle & ":" & DigestOf(the long id of button "one", "disabled=true" & return & "hilite=true" & return & \
               "hilite=true;hiliteColor=255,0,0" & return & "disabled=true;hilite=true" & return & "shadow=true;shadowOffset=-6" & return & \
               "shadow=true;shadowOffset=6" & return & "opaque=true;backgroundColor=255,0,0" & return & "showBorder=true;borderWidth=6" & return & \
               "showBorder=true;threeD=true" & return & "showBorder=true;threeD=false" & return & "armed=true" & return & \
               "threeD=false;backgroundColor=255,0,0;hilite=true" & return & "default=true" & return & "default=true;disabled=true") & return after tShown
      end repeat
   end repeat
   CheckTable tShown, "Macintosh:df549e54 28b25b9b 2ba84466 30c720d2 20efc62c ebbd5154 d38a87a7 d8b8e50c be896d80" & return & \
         "Motif:6abb49fb 6abb49fb 1af4e005 cdbc545d 99e033af 34eaba60 f2be8910 a52a9be4 4220fd47" & return & \
         "Windows 95:1351c4d4 103d5331 9ba6c41c 4e44e8bf f3770805 eea6d8d1 fa67e671 ca4fb8f3 925714e9"
end TestButtons

private function StatesOfMenus
   return "disabled=true" & return & "opaque=true;backgroundColor=255,0,0" & return & "armed=true" & return & "showBorder=true;threeD=true" & return & \
         "showBorder=true;threeD=false" & return & "showBorder=false" & return & "disabled=true;threeD=true" & return & "disabled=true;threeD=false" & return & \
         "hilite=true"
end StatesOfMenus

on TestMenus
   local tLook, tMode, tShown
   repeat for each item tLook in kLooks
      repeat for each item tMode in "pulldown,popup,option,comboBox,cascade"
         StartLook tLook
         create button "one"
         set the style of button "one" to "menu"
         set the menuMode of button "one" to tMode
         set the rect of button "one" to kPlace
         set the showName of button "one" to false
         put tLook & ":" & tMode & ":" & DigestOf(the long id of button "one", StatesOfMenus()) & return after tShown
      end repeat
   end repeat
   CheckTable tShown, "Macintosh:f0cf05d5 97273f4a 1fa0a8c3 19df15d6 97273f4a" & return & \
         "Motif:16019863 97273f4a 7e5a6f5e a1103074 97273f4a" & return & \
         "Windows 95:f0cf05d5 97273f4a 7190769c 75d68be0 97273f4a"
end TestMenus

-- Above the box of a tabbed button is room for its tabs, which is as high as the font wants it, even where there is none. So
-- the font is one that the tests bring along, which takes a screen; and there the colours that nobody has set are those of
-- the desktop, so all of them are set
on TestTabs
   local tLook, tProperty, tShown
   TestSkipIfNot "ui"
   put TestGetEngineRepositoryPath() & "/engine/rsrc/emscripten-desktop-fonts/Arimo-Regular.ttf" into sFont
   start using font file sFont
   TestAssertIs "the font", the result, empty
   set the textFont of stack "LooksExactly" to "Arimo"
   set the textSize of stack "LooksExactly" to 12
   repeat for each item tProperty in "foregroundColor,bottomColor,shadowColor,borderColor,focusColor"
      set the tProperty of stack "LooksExactly" to "0,0,0"
   end repeat
   set the topColor of stack "LooksExactly" to "255,255,255"
   set the hiliteColor of stack "LooksExactly" to "0,0,128"
   repeat for each item tLook in kLooks
      StartLook tLook
      create button "one"
      set the style of button "one" to "menu"
      set the menuMode of button "one" to "tabbed"
      set the rect of button "one" to kPlace
      set the showName of button "one" to false
      put tLook & ":tabbed:" & DigestOf(the long id of button "one", StatesOfMenus()) & return after tShown
   end repeat
   CheckTable tShown, "Macintosh:6ddde4a9" & return & "Motif:26b07722" & return & "Windows 95:26b07722"
end TestTabs

-- A menu in a menu has an arrow when it has a text: a space, here
on TestArrowsOfMenusInMenus
   local tLook, tShown
   repeat for each item tLook in kLooks
      StartLook tLook
      create button "one"
      set the style of button "one" to "menu"
      set the menuMode of button "one" to "cascade"
      set the rect of button "one" to kPlace
      set the label of button "one" to space
      put tLook & ":arrow:" & DigestOf(the long id of button "one", "disabled=true" & return & "armed=true" & return & \
            "foregroundColor=255,0,0" & return & "borderWidth=4" & return & "rect=40,40,120,60") & return after tShown
   end repeat
   CheckTable tShown, "Macintosh:bf1276b6" & return & "Motif:8d431459" & return & "Windows 95:44030510"
end TestArrowsOfMenusInMenus

on TestScrollbars
   local tLook, tStyle, tWay, tShown
   repeat for each item tLook in kLooks
      repeat for each item tStyle in "scrollbar,scale,progress"
         repeat for each item tWay in "lying,standing"
            StartLook tLook
            create scrollbar "one"
            set the style of scrollbar "one" to tStyle
            if tWay is "lying" then
               set the rect of scrollbar "one" to kPlace
            else
               set the rect of scrollbar "one" to "60,20,90,190"
            end if
            set the startValue of scrollbar "one" to 0
            set the endValue of scrollbar "one" to 100
            set the thumbSize of scrollbar "one" to 10
            set the thumbPosition of scrollbar "one" to 50
            put tLook & ":" & tWay && tStyle & ":" & DigestOf(the long id of scrollbar "one", "thumbPosition=0" & return & "thumbPosition=100" & return & \
                  "disabled=true" & return & "threeD=true" & return & "threeD=false" & return & "disabled=true;threeD=true" & return & \
                  "disabled=true;threeD=false" & return & "backgroundColor=255,0,0" & return & "showBorder=true" & return & "showBorder=false" & return & \
                  "hiliteColor=255,0,0" & return & "thumbSize=60") & return after tShown
         end repeat
      end repeat
   end repeat
   CheckTable tShown, "Macintosh:0937f918 89efd1cd 122338c4 2702e51d ce364095 b89b08e1" & return & \
         "Motif:1da4a4e0 b2afa625 1f9492b5 4e28a9a4 30f2306b ddceba0f" & return & \
         "Windows 95:5d760368 f8f9a975 63820d1b 0ad3e08a 4760d5dd fb1514bd"
end TestScrollbars
