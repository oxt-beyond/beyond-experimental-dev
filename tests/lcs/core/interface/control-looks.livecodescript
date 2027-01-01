script "CoreInterfaceControlLooks"
/*
Copyright (C) 2026 OXT-Beyond contributors.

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
The controls that the engine draws itself: in the looks of a Mac before OS X, of Motif and
of Windows 95, which any system can show, and in every state that a script can give them.
What a picture of one looks like is not held here to the last dot. What is held is that each
state can be seen, that a control stays in its place, and that the thumb of a scale is where
its value is.
*/

constant kLooks = "Macintosh,Motif,Windows 95"
constant kPlace = "40,40,200,80"

local sLook, sEmpty

on TestSetup
   put the lookAndFeel into sLook
   create invisible stack "ControlLooks"
   set the rect of stack "ControlLooks" to 0,0,300,200
   set the backgroundColor of stack "ControlLooks" to "192,192,192"
end TestSetup

on TestTeardown
   set the lookAndFeel to sLook
   delete stack "ControlLooks"
end TestTeardown

-- What is drawn in a place of the card
private function PictureOf pRect
   local tData
   import snapshot from rect pRect of this card
   put the imageData of the last image into tData
   delete the last image
   return base64Encode(md5Digest(tData))
end PictureOf

-- With what is round it
private function Picture
   return PictureOf("28,5,212,198")
end Picture

private command StartLook pLook
   set the lookAndFeel to pLook
   set the defaultStack to "ControlLooks"
   repeat while there is a control 1
      delete control 1
   end repeat
   put Picture() into sEmpty["picture"]
   put PictureOf("5,30,26,90") into sEmpty["beside"]
end StartLook

-- pStates: what can be seen of a control, one in each line, as "what it is: property=value; property=value".
-- pOthers: what some of the looks do not show, but draw and take back
private command CheckStates pWhat, pObject, pStates, pOthers
   local tPlain, tState, tSetting, tBefore, tPicture, tProperty, tValue, tShown
   put the lookAndFeel & ":" & space before pWhat
   put Picture() into tPlain
   TestAssert pWhat && "is drawn", tPlain is not sEmpty["picture"]
   put true into tShown
   repeat for each line tState in pStates & return & "-" & return & pOthers
      if tState is "-" then
         put false into tShown
         next repeat
      end if
      put empty into tBefore
      set the itemDelimiter to ":"
      get item 2 of tState
      set the itemDelimiter to ";"
      repeat for each item tSetting in it
         put char 1 to offset("=", tSetting) - 1 of tSetting into tProperty
         put char offset("=", tSetting) + 1 to -1 of tSetting into tValue
         put the tProperty of pObject into tBefore[tProperty]
         set the tProperty of pObject to tValue
      end repeat
      put Picture() into tPicture
      set the itemDelimiter to ":"
      if tShown then
         TestAssert pWhat && "that is" && item 1 of tState, tPicture is not tPlain
      end if
      repeat for each key tProperty in tBefore
         set the tProperty of pObject to tBefore[tProperty]
      end repeat
      TestAssert pWhat && "that is no longer" && item 1 of tState, Picture() is tPlain
   end repeat
   TestAssert pWhat && "stays in its place", PictureOf("5,30,26,90") is sEmpty["beside"]
end CheckStates

private command MakeButton pStyle
   create button "one"
   set the rect of button "one" to kPlace
   set the style of button "one" to pStyle
   set the label of button "one" to "A label"
end MakeButton

on TestLooksOfButtons
   local tLook, tStyle, tStates
   repeat for each item tLook in kLooks
      repeat for each item tStyle in "standard,rectangle,roundrect,oval,shadow,opaque,transparent,checkBox,radioButton"
         StartLook tLook
         MakeButton tStyle
         put "disabled:disabled=true" & return & \
               "hilited:hilite=true" & return & \
               "hilited in a color:hilite=true;hiliteColor=255,0,0" & return & \
               "disabled and hilited:disabled=true;hilite=true" & return & \
               "written in blue:foregroundColor=0,0,255" & return & \
               "with a shadow to the left:shadow=true;shadowOffset=-6" & return & \
               "with a shadow to the right:shadow=true;shadowOffset=6" & return & \
               "without a name:showName=false" into tStates
         -- (on a Mac these two are the system's)
         if tLook is not "Macintosh" or tStyle is not "radioButton" then
            put return & "red:opaque=true;backgroundColor=255,0,0" after tStates
         end if
         if tLook is not "Macintosh" or tStyle is not "standard" then
            put return & "with a wide border:showBorder=true;borderWidth=6" after tStates
         end if
         CheckStates "a button of style" && tStyle, the long id of button "one", tStates, \
               "in relief or not:showBorder=true;threeD=" & not (the threeD of button "one") & return & \
               "armed:armed=true" & return & "red without relief:threeD=false;backgroundColor=255,0,0;hilite=true"
      end repeat
   end repeat
end TestLooksOfButtons

-- The button that the return key presses
on TestLooksOfDefaultButtons
   local tLook
   repeat for each item tLook in kLooks
      StartLook tLook
      MakeButton "standard"
      CheckStates "a button", the long id of button "one", "the default:default=true" & return & \
            "the default and disabled:default=true;disabled=true"
   end repeat
end TestLooksOfDefaultButtons

on TestLooksOfMenus
   local tLook, tMode, tOthers
   repeat for each item tLook in kLooks
      repeat for each item tMode in "pulldown,popup,option,comboBox,cascade,tabbed"
         StartLook tLook
         MakeButton "menu"
         set the menuMode of button "one" to tMode
         set the text of button "one" to "one" & return & "two" & return & "three"
         put "armed:armed=true" & return & \
               "with a border or not:showBorder=" & not (the showBorder of button "one") & return & \
               "in relief or not:threeD=" & not (the threeD of button "one") & return & \
               "in relief or not, and disabled:disabled=true;threeD=" & not (the threeD of button "one") into tOthers
         if tMode is among the items of "option,tabbed" then
            put return & "on another line:menuHistory=2" after tOthers
         end if
         CheckStates "a menu of mode" && tMode, the long id of button "one", \
               "disabled:disabled=true" & return & \
               "red:opaque=true;backgroundColor=255,0,0" & return & \
               "written in blue:foregroundColor=0,0,255", tOthers
      end repeat
   end repeat
end TestLooksOfMenus

on TestLooksOfScrollbars
   local tLook, tStyle, tWay, tStates, tOthers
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
            put "at its start:thumbPosition=0" & return & "at its end:thumbPosition=100" into tStates
            put "disabled:disabled=true" & return & \
                  "in relief or not:threeD=" & not (the threeD of scrollbar "one") & return & \
                  "in relief or not, and disabled:disabled=true;threeD=" & not (the threeD of scrollbar "one") & return & \
                  "red:backgroundColor=255,0,0" & return & \
                  "with a border or not:showBorder=" & not (the showBorder of scrollbar "one") & return & \
                  "hilited in a color:hiliteColor=255,0,0" into tOthers
            if tStyle is "scale" then
               put return & "with its value:showValue=true" after tStates
               put return & "with its value and disabled:showValue=true;disabled=true" after tOthers
            end if
            CheckStates "a" && tWay && "scrollbar of style" && tStyle, the long id of scrollbar "one", tStates, tOthers
         end repeat
      end repeat
   end repeat
end TestLooksOfScrollbars
