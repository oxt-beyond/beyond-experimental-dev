script "CoreInterfaceNativeViews"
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
Widgets that show a window of the system: where it is when the widget is moved, hidden or cut off by
its group, which one is in front, and that it is let go again. The windows are of one colour each,
and come from _keys-and-mouse.py
*/

constant kKind = "com.livecode.lcs_tests.core.interface.native_view"
constant kStack = "NativeViews"

local sLibrary

on TestSetup
   TestSkipIfNot "lcb"
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   get KeysAndMouseStart()
   if it is not empty then
      throw "SKIP" && it
   end if
   TestLoadAuxiliaryExtension "_native_view"
   create invisible stack kStack
   set the rect of stack kStack to 100,100,500,400
   set the backgroundColor of stack kStack to "white"
   set the defaultStack to kStack
   create widget "one" as kKind
   set the rect of widget "one" to 20,20,120,80
   show stack kStack
   wait 100 milliseconds with messages
end TestSetup

on TestTeardown
   if there is a stack kStack then
      delete stack kStack
   end if
   if there is a stack sLibrary then
      KeysAndMouseStop
      stop using stack sLibrary
      delete stack sLibrary
   end if
   if kKind is among the lines of the loadedExtensions then
      unload extension kKind
   end if
end TestTeardown

private function NewView pColor
   return KeysAndMouseAsked("view" && pColor)
end NewView

private function Where pView
   wait 100 milliseconds with messages
   return KeysAndMouseAsked("where" && pView)
end Where

-- what is at this point of the stack, on the screen
private function ColorAt pX, pY
   local tData
   wait 100 milliseconds with messages
   set the defaultStack to kStack
   import snapshot from rect (100 + pX, 100 + pY, 101 + pX, 101 + pY)
   put the imageData of the last image into tData
   delete the last image
   return byteToNum(byte 2 of tData) & comma & byteToNum(byte 3 of tData) & comma & byteToNum(byte 4 of tData)
end ColorAt

on TestViewIsWhereItsWidgetIs
   local tView
   set the defaultStack to kStack
   put NewView("0xff0000") into tView
   TestAssertIs "the widget itself", ColorAt(50, 50), "0,0,255"
   TestAssertIs "a window of its own", Where(tView), empty
   set the view of widget "one" to tView
   TestAssertIs "in the widget", Where(tView), "120,120,220,180"
   TestAssertIs "on the screen", ColorAt(50, 50), "255,0,0"
   set the rect of widget "one" to 40,50,200,150
   TestAssertIs "moved", Where(tView), "140,150,300,250"
   hide widget "one"
   TestAssertIs "hidden", Where(tView), empty
   TestAssertIs "what is there then", ColorAt(50, 60), "255,255,255"
   set the rect of widget "one" to 20,20,120,80
   show widget "one"
   TestAssertIs "shown in another place", Where(tView), "120,120,220,180"
   set the topLeft of stack kStack to 200,150
   TestAssertIs "with its stack", Where(tView), "220,170,320,230"
   set the topLeft of stack kStack to 100,100
   set the view of widget "one" to 0
   TestAssertIs "let go", Where(tView), empty
   TestAssertIs "the widget again", ColorAt(50, 50), "0,0,255"
end TestViewIsWhereItsWidgetIs

on TestToolsHideViews
   local tView
   set the defaultStack to kStack
   put NewView("0xff0000") into tView
   set the view of widget "one" to tView
   choose pointer tool
   TestAssertIs "away for the tool that selects", Where(tView) & ColorAt(50, 50), "0,0,255"
   choose browse tool
   TestAssertIs "and back", Where(tView) && ColorAt(50, 50), "120,120,220,180 255,0,0"
end TestToolsHideViews

on TestViewsInGroups
   local tView
   set the defaultStack to kStack
   put NewView("0xff0000") into tView
   set the view of widget "one" to tView
   create button "far"
   set the rect of button "far" to 20,300,120,320
   group widget "one" and button "far"
   set the name of the last group to "both"
   set the vScrollbar of group "both" to true
   set the lockLocation of group "both" to true
   set the rect of group "both" to 10,10,160,110
   TestAssertIs "in a group", Where(tView), "112,112,212,172"
   set the vScroll of group "both" to 30
   -- (with GTK 3 the window is only as large as what is seen of it)
   TestAssertIs "scrolled", item 3 to 4 of Where(tView) && ColorAt(50, 30), "214,144 255,0,0"
   TestAssertIs "above the group", ColorAt(50, 5), "255,255,255"
   set the vScroll of group "both" to 200
   TestAssertIs "scrolled away", ColorAt(50, 30), "255,255,255"
   delete group "both"
   TestAssertIs "gone with its group", Where(tView), empty
end TestViewsInGroups

on TestViewsOverEachOther
   local tRed, tGreen
   set the defaultStack to kStack
   put NewView("0xff0000") into tRed
   put NewView("0x00ff00") into tGreen
   set the view of widget "one" to tRed
   create widget "two" as kKind
   set the rect of widget "two" to 60,40,160,100
   set the view of widget "two" to tGreen
   TestAssertIs "the newer one in front", ColorAt(80, 60), "0,255,0"
   set the layer of widget "one" to top
   TestAssertIs "to the front", ColorAt(80, 60), "255,0,0"
   set the layer of widget "two" to top
   TestAssertIs "the other to the front", ColorAt(80, 60), "0,255,0"
   set the layer of widget "two" to bottom
   TestAssertIs "and behind", ColorAt(80, 60), "255,0,0"
   show widget "two"
   set the layer of widget "one" to bottom
   TestAssertIs "the other one behind", ColorAt(80, 60), "0,255,0"
   create card "next"
   go card "next" of stack kStack
   TestAssertIs "on another card", Where(tRed) & Where(tGreen), empty
   go card 1 of stack kStack
   TestAssertIs "on theirs again", Where(tRed) && Where(tGreen), "120,120,220,180 160,140,260,200"
   KeysAndMouse "no view" && tRed
   TestAssert "one that its program took away", ColorAt(30, 30) is not "255,0,0"
   delete widget "one"
   TestAssertIs "the one that is left", Where(tGreen), "160,140,260,200"
end TestViewsOverEachOther

-- those of a group are where the group is, and those beside it
on TestViewsInGroupsOverOthers
   local tRed, tGreen
   set the defaultStack to kStack
   put NewView("0xff0000") into tRed
   put NewView("0x00ff00") into tGreen
   set the view of widget "one" to tRed
   create widget "two" as kKind
   set the rect of widget "two" to 60,40,160,100
   set the view of widget "two" to tGreen
   create button "far"
   set the rect of button "far" to 20,300,120,320
   group widget "one" and button "far"
   set the name of the last group to "both"
   TestAssertIs "a new group is in front", ColorAt(80, 60), "255,0,0"
   set the layer of widget "two" to top
   TestAssertIs "the other in front of it", ColorAt(80, 60), "0,255,0"
   set the relayerGroupedControls to true
   set the layer of widget "one" to (the layer of button "far")
   TestAssertIs "to the front of the group, and no further", ColorAt(80, 60), "0,255,0"
end TestViewsInGroupsOverOthers
