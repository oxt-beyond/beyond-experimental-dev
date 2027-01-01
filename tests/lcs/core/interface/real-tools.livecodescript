script "CoreInterfaceRealTools"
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
The tools that make, move, size and reshape controls, with a mouse that is moved and clicked on
the screen.
*/

local sLibrary

on TestSetup
   local tProblem
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put KeysAndMouseStart() into tProblem
   if tProblem is not empty then
      throw "there is no mouse:" && tProblem
   end if
   create stack "RealTools"
   set the defaultStack to "RealTools"
   set the rect of stack "RealTools" to 100,100,700,600
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "RealTools"
   get WhatWasSaid()
   -- (so that no click counts as the second half of the last one)
   set the doubleClickInterval to 40
   -- controls go by steps of 4
   set the gridSize to 4
   set the grid to true
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   choose browse tool
   set the doubleClickInterval to 500
   if there is a stack "RealTools" then
      delete stack "RealTools"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "RealTools"
end UseMouse


-- the mouse goes to a place of the card
private function Over pLoc
   return "move" && PlaceOnTheScreen(pLoc)
end Over

-- where the pointer goes down, where it goes then, and where it is let go
private function Dragged pFrom, pBetween, pTo
   return Over(pFrom) & "; down 1;" && Over(pBetween) & ";" && Over(pTo) & "; wait 20; up 1; wait 20"
end Dragged

private function PointsOf pName
   return replaceText(the points of graphic pName, return, "/")
end PointsOf

private function ShortNamesOf pObjects
   local tObject, tNames
   repeat for each line tObject in pObjects
      put the short name of tObject & comma after tNames
   end repeat
   return item 1 to -1 of tNames
end ShortNamesOf

-- the end, the start and the side of a gradient
private function GradientOf pName
   return the fillGradient["from"] of graphic pName && the fillGradient["to"] of graphic pName && the fillGradient["via"] of graphic pName
end GradientOf

on TestControlsAreDrawn
   local tTool
   set the defaultStack to "RealTools"
   do "choose button tool"
   UseMouse Dragged("50,60", "80,90", "170,140")
   TestAssertIs "a button", the rect of the last control, "52,60,172,140"
   delete the last control
   -- a click alone
   UseMouse Over("300,200") & "; down 1; up 1; wait 20"
   TestAssertIs "a click of the button tool", the number of controls && the rect of the last control, "1 300,200,300,200"
   if there is a control 1 then
      delete control 1
   end if
   do "choose field tool"
   UseMouse Dragged("50,60", "80,90", "170,140")
   TestAssertIs "a field", the rect of the last control, "52,60,172,140"
   delete the last control
   -- a click alone
   UseMouse Over("300,200") & "; down 1; up 1; wait 20"
   TestAssertIs "a click of the field tool", the number of controls && the rect of the last control, "1 300,200,300,200"
   if there is a control 1 then
      delete control 1
   end if
   do "choose scrollbar tool"
   UseMouse Dragged("50,60", "80,90", "170,140")
   TestAssertIs "a scrollbar", the rect of the last control, "52,60,172,140"
   delete the last control
   -- a click alone
   UseMouse Over("300,200") & "; down 1; up 1; wait 20"
   TestAssertIs "a click of the scrollbar tool", the number of controls && the rect of the last control, "1 300,200,300,200"
   if there is a control 1 then
      delete control 1
   end if
   do "choose graphic tool"
   UseMouse Dragged("50,60", "80,90", "170,140")
   TestAssertIs "a graphic", the rect of the last control, "52,60,172,140"
   delete the last control
   -- a click alone
   UseMouse Over("300,200") & "; down 1; up 1; wait 20"
   TestAssertIs "a click of the graphic tool", the number of controls && the rect of the last control, "1 299,199,301,201"
   if there is a control 1 then
      delete control 1
   end if
   do "choose image tool"
   UseMouse Dragged("50,60", "80,90", "170,140")
   TestAssertIs "a image", the rect of the last control, "52,60,172,140"
   delete the last control
   -- a click alone
   UseMouse Over("300,200") & "; down 1; up 1; wait 20"
   TestAssertIs "a click of the image tool", the number of controls && the rect of the last control, "1 300,200,300,200"
   if there is a control 1 then
      delete control 1
   end if
   do "choose player tool"
   UseMouse Dragged("50,60", "80,90", "170,140")
   TestAssertIs "a player", the rect of the last control, "52,60,172,140"
   delete the last control
   -- a click alone
   UseMouse Over("300,200") & "; down 1; up 1; wait 20"
   TestAssertIs "a click of the player tool", the number of controls && the rect of the last control, "1 300,200,300,200"
   if there is a control 1 then
      delete control 1
   end if
end TestControlsAreDrawn

on TestShapesAreDrawn
   local tStyle
   set the defaultStack to "RealTools"
   -- all the shapes, to the left and up
   choose graphic tool
   set the style of the templateGraphic to "rectangle"
   UseMouse Dragged("170,140", "80,90", "50,60")
   TestAssertIs "a shape: rectangle", the style of the last graphic && the rect of the last graphic, "rectangle 48,60,172,140"
   delete the last graphic
   set the style of the templateGraphic to "roundrect"
   UseMouse Dragged("170,140", "80,90", "50,60")
   TestAssertIs "a shape: roundrect", the style of the last graphic && the rect of the last graphic, "roundrect 48,60,172,140"
   delete the last graphic
   set the style of the templateGraphic to "oval"
   UseMouse Dragged("170,140", "80,90", "50,60")
   TestAssertIs "a shape: oval", the style of the last graphic && the rect of the last graphic, "oval 48,60,172,140"
   delete the last graphic
   set the style of the templateGraphic to "regular"
   UseMouse Dragged("170,140", "80,90", "50,60")
   TestAssertIs "a shape: regular", the style of the last graphic && the rect of the last graphic, "regular 48,60,172,140"
   delete the last graphic
   set the style of the templateGraphic to "line"
   UseMouse Dragged("170,140", "80,90", "50,60")
   TestAssertIs "a shape: line", the style of the last graphic && replaceText(the points of the last graphic, return, "/"), "line 172,140/52,60"
   delete the last graphic
   set the style of the templateGraphic to "curve"
   UseMouse Dragged("170,140", "80,90", "50,60")
   TestAssertIs "a shape: curve", the style of the last graphic && replaceText(the points of the last graphic, return, "/"), "curve 172,140/80,90/50,60"
   delete the last graphic
   -- a polygon gets a corner with each click, and two at one place end it
   set the style of the templateGraphic to "polygon"
   UseMouse Over("50,60") & "; down 1; up 1;" && Over("150,60") & "; wait 60; down 1; up 1;" && Over("150,160") & "; wait 60; down 1; up 1; down 1; up 1; wait 20"
   TestAssertIs "a polygon", the number of graphics && replaceText(the points of the last graphic, return, "/"), "1 52,60/152,60/152,160"
   reset the templateGraphic
end TestShapesAreDrawn

on TestControlsAreMoved
   set the defaultStack to "RealTools"
   create button "one"
   set the script of this card to ScriptThatSays("mouseDown,mouseUp,selectedObjectChanged,moveControl,resizeControl,mouseRelease")
   choose pointer tool
   set the rect of button "one" to "100,100,200,150"
   get WhatWasSaid()
   UseMouse Dragged("150,125", "160,130", "170,145")
   TestAssertIs "moved", the rect of button "one", "120,120,220,170"
   TestAssertIs "and says so", WhatWasSaid(), "mouseDown 1 one, selectedObjectChanged one, moveControl one, mouseUp 1 one"
   set the rect of button "one" to "100,100,200,150"
   UseMouse Over("150,125") & "; down 1; press Shift_L;" && Over("155,130") & ";" && Over("190,135") & "; wait 20; up 1; release Shift_L; wait 20"
   TestAssertIs "with shift", the rect of button "one", "140,112,240,162"
   -- a copy of it
   set the rect of button "one" to "100,100,200,150"
   get WhatWasSaid()
   UseMouse Over("150,125") & "; press Control_L; down 1;" && Over("155,130") & ";" && Over("150,325") & "; wait 20; up 1; release Control_L; wait 20"
   TestAssertIs "with the control key", the number of buttons && the rect of button 1 && the rect of button 2, "2 100,100,200,150 100,300,200,350"
   TestAssertIs "and a copy says so", WhatWasSaid(), "mouseDown 1 one, selectedObjectChanged one, moveControl one, mouseUp 1 one"
end TestControlsAreMoved

on TestControlsAreSized
   local tKey, tHandle, tDown, tUp, tSizes
   set the defaultStack to "RealTools"
   create button "one"
   choose pointer tool
   put empty into tDown
   put empty into tUp
   put empty into tSizes
   set the centered to "none" is "centered"
   if "none" ends with "_L" then
      put "press none" & "; " into tDown
      put "release none" & "; " into tUp
   end if
   repeat for each word tHandle in "99,99 150,99 200,99 99,125 200,125 99,150 150,150 200,150"
      set the rect of button "one" to "100,100,200,150"
      select button "one"
      UseMouse Over(tHandle) & "; down 1;" && tDown & Over((item 1 of tHandle + 20) & comma & (item 2 of tHandle + 10)) & ";" && \
            Over((item 1 of tHandle - 30) & comma & (item 2 of tHandle - 20)) & "; wait 20; up 1;" && tUp & "wait 20"
      put the rect of button "one" & slash after tSizes
   end repeat
   TestAssertIs "sized with none", tSizes, "72,80,200,150/100,80,200,150/100,80,172,150/72,100,200,150/100,100,172,150/72,100,200,132/100,100,200,132/100,100,172,132/"
   put empty into tDown
   put empty into tUp
   put empty into tSizes
   set the centered to "Shift_L" is "centered"
   if "Shift_L" ends with "_L" then
      put "press Shift_L" & "; " into tDown
      put "release Shift_L" & "; " into tUp
   end if
   repeat for each word tHandle in "99,99 150,99 200,99 99,125 200,125 99,150 150,150 200,150"
      set the rect of button "one" to "100,100,200,150"
      select button "one"
      UseMouse Over(tHandle) & "; down 1;" && tDown & Over((item 1 of tHandle + 20) & comma & (item 2 of tHandle + 10)) & ";" && \
            Over((item 1 of tHandle - 30) & comma & (item 2 of tHandle - 20)) & "; wait 20; up 1;" && tUp & "wait 20"
      put the rect of button "one" & slash after tSizes
   end repeat
   TestAssertIs "sized with Shift_L", tSizes, "72,86,200,150/100,112,176,150/100,114,172,150/120,100,200,140/100,100,172,136/136,100,200,132/100,100,164,132/100,100,164,132/"
   put empty into tDown
   put empty into tUp
   put empty into tSizes
   set the centered to "Alt_L" is "centered"
   if "Alt_L" ends with "_L" then
      put "press Alt_L" & "; " into tDown
      put "release Alt_L" & "; " into tUp
   end if
   repeat for each word tHandle in "99,99 150,99 200,99 99,125 200,125 99,150 150,150 200,150"
      set the rect of button "one" to "100,100,200,150"
      select button "one"
      UseMouse Over(tHandle) & "; down 1;" && tDown & Over((item 1 of tHandle + 20) & comma & (item 2 of tHandle + 10)) & ";" && \
            Over((item 1 of tHandle - 30) & comma & (item 2 of tHandle - 20)) & "; wait 20; up 1;" && tUp & "wait 20"
      put the rect of button "one" & slash after tSizes
   end repeat
   TestAssertIs "sized with Alt_L", tSizes, "130,80,200,150/100,112,138,150/100,80,170,150/150,100,200,150/100,100,150,150/168,100,200,132/100,100,132,132/100,100,132,132/"
   put empty into tDown
   put empty into tUp
   put empty into tSizes
   set the centered to "centered" is "centered"
   if "centered" ends with "_L" then
      put "press centered" & "; " into tDown
      put "release centered" & "; " into tUp
   end if
   repeat for each word tHandle in "99,99 150,99 200,99 99,125 200,125 99,150 150,150 200,150"
      set the rect of button "one" to "100,100,200,150"
      select button "one"
      UseMouse Over(tHandle) & "; down 1;" && tDown & Over((item 1 of tHandle + 20) & comma & (item 2 of tHandle + 10)) & ";" && \
            Over((item 1 of tHandle - 30) & comma & (item 2 of tHandle - 20)) & "; wait 20; up 1;" && tUp & "wait 20"
      put the rect of button "one" & slash after tSizes
   end repeat
   TestAssertIs "sized with centered", tSizes, "72,80,228,170/100,80,200,170/128,80,172,170/72,100,228,150/128,100,172,150/72,118,228,132/100,118,200,132/128,118,172,132/"
   set the centered to false
end TestControlsAreSized

on TestControlsAreTurnedOver
   set the defaultStack to "RealTools"
   create graphic "shape"
   choose pointer tool
   set the style of graphic "shape" to "polygon"
   set the points of graphic "shape" to "300,100" & return & "400,100" & return & "400,180"
   select graphic "shape"
   UseMouse Over("401,181") & "; down 1;" && Over("310,110") & ";" && Over("290,90") & ";" && Over("260,60") & "; wait 20; up 1; wait 20"
   TestAssertIs "a shape, past its other side", PointsOf("shape"), "298,98/261,98/261,61"
   select graphic "shape"
   UseMouse Over("260,60") & "; down 1;" && Over("290,90") & ";" && Over("310,110") & ";" && Over("401,181") & "; wait 20; up 1; wait 20"
   TestAssertIs "and back", PointsOf("shape"), "300,100/399,100/399,179"
   -- a line that lies flat keeps the place for its line
   set the points of graphic "shape" to "100,100" & return & "200,100"
   select graphic "shape"
   UseMouse Dragged("200,100", "210,95", "240,80")
   TestAssertIs "a line that lies flat", the rect of graphic "shape" && PointsOf("shape"), "99,76,240,100 100,86/239,89"
end TestControlsAreTurnedOver

on TestSeveralAreSelected
   set the defaultStack to "RealTools"
   create button "one"
   create button "two"
   set the rect of button "one" to "100,100,200,150"
   set the rect of button "two" to "300,100,400,150"
   set the script of this card to ScriptThatSays("mouseDown,mouseUp,mouseDoubleDown,mouseDoubleUp,selectedObjectChanged,moveControl,mouseRelease")
   choose pointer tool
   select empty
   get WhatWasSaid()
   UseMouse Dragged("50,50", "100,100", "480,300")
   TestAssertIs "around both", ShortNamesOf(the selectedObjects), "one,two"
   TestAssertIs "and the card says so", WhatWasSaid(), "mouseDown 1, selectedObjectChanged one, selectedObjectChanged two, mouseUp 1"
   UseMouse Dragged("350,125", "360,130", "370,135")
   TestAssertIs "both are moved", the rect of button "one" && the rect of button "two", "120,112,220,162 320,112,420,162"
   UseMouse Over("370,135") & "; press Shift_L; down 1; up 1; release Shift_L; wait 20"
   TestAssertIs "one of them less", ShortNamesOf(the selectedObjects), "one"
   UseMouse Over("370,135") & "; press Shift_L; down 1; up 1; release Shift_L; wait 20"
   TestAssertIs "and one more", ShortNamesOf(the selectedObjects), "one,two"
   UseMouse Over("500,400") & "; down 1; up 1; wait 20"
   TestAssertIs "a click beside them", the selectedObjects, empty
   get WhatWasSaid()
   set the doubleClickInterval to 500
   UseMouse Over("370,135") & "; down 1; up 1; down 1; up 1; wait 20"
   TestAssertIs "two clicks", WhatWasSaid(), "mouseDown 1 two, selectedObjectChanged two, mouseUp 1 two, mouseDoubleDown 1 two, mouseDoubleUp 1 two"
   UseMouse Over("510,410") & "; down 1; up 1; down 1; up 1; wait 20"
   TestAssertIs "two clicks beside them", WhatWasSaid(), "mouseDown 1, selectedObjectChanged two, mouseUp 1, mouseDoubleDown 1, selectedObjectChanged, mouseDoubleUp 1"
   UseMouse Over("370,135") & "; down 3; up 3; wait 20; down 2; up 2;" && Over("500,400") & "; down 3; up 3; wait 20; down 2; up 2; wait 20"
   TestAssertIs "with the other mouse buttons", WhatWasSaid(), "mouseDown 3 two, mouseUp 3 two, mouseDown 2 two, mouseUp 2 two, mouseDown 3, mouseUp 3, mouseDown 2, mouseUp 2"
end TestSeveralAreSelected

on TestPointsAreMoved
   set the defaultStack to "RealTools"
   create graphic "shape"
   set the style of graphic "shape" to "polygon"
   set the points of graphic "shape" to "100,100" & return & "200,100" & return & "200,180" & return & "100,100"
   choose pointer tool
   select graphic "shape"
   set the editMode of graphic "shape" to "polygon"
   UseMouse Dragged("200,100", "210,90", "220,80")
   TestAssertIs "a point is moved", PointsOf("shape"), "100,100/220,80/200,180/100,100"
   UseMouse Dragged("100,100", "90,110", "80,120")
   TestAssertIs "the first, which is the last too", PointsOf("shape"), "80,120/220,80/200,180/80,120"
   UseMouse Dragged("150,140", "160,150", "170,160")
   TestAssertIs "no point", PointsOf("shape"), "101,141/241,101/221,201/101,141"
   set the editMode of graphic "shape" to "none"
end TestPointsAreMoved

on TestGradientsAreMoved
   set the defaultStack to "RealTools"
   create graphic "shape"
   set the style of graphic "shape" to "rectangle"
   set the filled of graphic "shape" to true
   set the rect of graphic "shape" to 100,100,300,300
   set the fillGradient["type"] of graphic "shape" to "linear"
   set the fillGradient["from"] of graphic "shape" to "120,120"
   set the fillGradient["to"] of graphic "shape" to "220,120"
   set the fillGradient["via"] of graphic "shape" to "120,220"
   choose pointer tool
   select graphic "shape"
   set the editMode of graphic "shape" to "fillGradient"
   -- where it starts takes the two others with it, and alone with the shift key
   UseMouse Dragged("120,120", "125,130", "130,140")
   TestAssertIs "where it starts", GradientOf("shape"), "130,140 230,140 130,240"
   UseMouse Over("130,140") & "; press Shift_L; down 1;" && Over("125,130") & ";" && Over("120,120") & "; wait 20; up 1; release Shift_L; wait 20"
   TestAssertIs "that alone", GradientOf("shape"), "120,120 230,140 130,240"
   -- where it ends turns the side with it, and not with the shift key
   set the fillGradient["to"] of graphic "shape" to "220,120"
   set the fillGradient["via"] of graphic "shape" to "120,220"
   UseMouse Dragged("220,120", "200,200", "120,170")
   TestAssertIs "where it ends", GradientOf("shape"), "120,120 120,170 70,120"
   UseMouse Over("120,170") & "; press Shift_L; down 1;" && Over("150,180") & ";" && Over("220,120") & "; wait 20; up 1; release Shift_L; wait 20"
   TestAssertIs "that end alone", GradientOf("shape"), "120,120 220,120 70,120"
   UseMouse Dragged("70,120", "100,200", "120,220")
   TestAssertIs "its side", GradientOf("shape"), "120,120 220,120 120,220"
   set the editMode of graphic "shape" to "none"
end TestGradientsAreMoved
