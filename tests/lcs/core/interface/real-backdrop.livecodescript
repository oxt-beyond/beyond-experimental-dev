script "CoreInterfaceRealBackdrop"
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
The backdrop, which covers the screen behind all stacks.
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
   create stack "RealBackdrop"
   set the defaultStack to "RealBackdrop"
   set the rect of stack "RealBackdrop" to 100,100,700,600
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "RealBackdrop"
   get WhatWasSaid()
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   choose browse tool
   if there is a stack "RealBackdrop" then
      delete stack "RealBackdrop"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "RealBackdrop"
end UseMouse


-- the mouse goes to a place of the card
private function Over pLoc
   return "move" && PlaceOnTheScreen(pLoc)
end Over

-- the colours of the screen at these places
private function ColorsAt
   local tColors, tIndex, tPlace
   wait 100 milliseconds with messages
   repeat with tIndex = 1 to the paramCount
      put param(tIndex) into tPlace
      import snapshot from rect (item 1 of tPlace, item 2 of tPlace, item 1 of tPlace + 1, item 2 of tPlace + 1)
      get the imageData of the last image
      put byteToNum(byte 2 of it) & comma & byteToNum(byte 3 of it) & comma & byteToNum(byte 4 of it) & space after tColors
      delete the last image
   end repeat
   return word 1 to -1 of tColors
end ColorsAt

-- (in colours that screens with fewer of them have too)
on TestColorsOfTheBackdrop
   set the defaultStack to "RealBackdrop"
   set the backgroundColor of stack "RealBackdrop" to "0,255,0"
   TestAssertIs "before", the backdrop & ":" && ColorsAt("20,20", "300,300"), "none: 0,0,0 0,255,0"
   set the backdrop to "255,0,0"
   TestAssertIs "a colour", the backdrop & ":" && ColorsAt("20,20", "300,300", "900,700"), "255,0,0: 255,0,0 0,255,0 255,0,0"
   set the backdrop to "blue"
   TestAssertIs "another", the backdrop & ":" && ColorsAt("20,20", "300,300", "900,700"), "blue: 0,0,255 0,255,0 0,0,255"
   create image "pattern"
   set the width of image "pattern" to 8
   set the height of image "pattern" to 8
   set the imageData of image "pattern" to RowsOf(8, 8, 255, 255, 0)
   set the backdrop to the id of image "pattern"
   TestAssertIs "a pattern", (the backdrop is the id of image "pattern") & ":" && ColorsAt("20,20", "300,300", "900,700"), "true: 255,255,0 0,255,0 255,255,0"
   -- (stacks of every kind stay in front of it)
   create stack "BackdropPalette"
   set the rect of stack "BackdropPalette" to 750,100,850,200
   set the backgroundColor of stack "BackdropPalette" to "255,0,255"
   palette stack "BackdropPalette"
   set the defaultStack to "RealBackdrop"
   TestAssertIs "and a palette", ColorsAt("20,20", "300,300", "800,150"), "255,255,0 0,255,0 255,0,255"
   UseMouse "move 20 20; down 1; up 1; wait 50"
   TestAssertIs "it is clicked", ColorsAt("20,20", "300,300", "800,150"), "255,255,0 0,255,0 255,0,255"
   set the backdrop to "none"
   TestAssertIs "and none", the backdrop & ":" && ColorsAt("20,20", "300,300", "800,150"), "none: 0,0,0 0,255,0 255,0,255"
   delete stack "BackdropPalette"
end TestColorsOfTheBackdrop

private function RowsOf pWidth, pHeight, pRed, pGreen, pBlue
   local tData
   repeat pWidth * pHeight
      put numToByte(0) & numToByte(pRed) & numToByte(pGreen) & numToByte(pBlue) after tData
   end repeat
   return tData
end RowsOf
