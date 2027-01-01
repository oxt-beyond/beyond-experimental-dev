script "CoreInterfaceImageEditing"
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

/*
The tool that is chosen, and what the paint tools make of an image: a stroke of
each, what the select tool selects, and what cut, paste, flip, rotate and undo
do with it.

An image is looked at ten points apart: "." is white, "F" what is filled (blue),
"L" a line (red), "-" nothing at all.
*/

constant kStack = "ImageEditingTest"
constant kNumbers = "lineSize,polySides,roundRadius,gridSize,dragSpeed"
constant kOthers = "filled,centered,roundEnds,grid,dashes,penColor,brushColor,brush,eraser,spray"

-- White paper, and paper with a rectangle of 20 by 10 at 20,20
constant kWhite = "........../........../........../........../........../........../........../........../........../.........."
constant kDrawn = "........../........../..FF....../........../........../........../........../........../........../.........."

local sBefore

private function _Setting pName
   local tValue
   do "put the" && pName && "into tValue"
   return tValue
end _Setting

private command _Set pName, pValue
   try
      do "set the" && pName && "to pValue"
   end try
end _Set

on TestSetup
   local tName
   repeat for each item tName in kNumbers & comma & kOthers
      put _Setting(tName) into sBefore[tName]
   end repeat
end TestSetup

on TestTeardown
   local tName
   choose browse tool
   repeat for each item tName in kNumbers & comma & kOthers
      _Set tName, sBefore[tName]
   end repeat
   if there is a stack kStack then
      delete stack kStack
   end if
end TestTeardown

-- A stack with an image "Paper" of 100 by 100 in its corner, and an image
-- "Other" beside it
private command _Prepare
   create stack kStack
   set the defaultStack to kStack
   set the rect of stack kStack to 50,50,350,250
   create image "Paper"
   set the rect of image "Paper" to 0,0,100,100
   create image "Other"
   set the rect of image "Other" to 120,0,220,100
   _Clean "Paper"
   _Clean "Other"

   set the penColor to "255,0,0"
   set the brushColor to "0,0,255"
   set the lineSize to 1
   set the filled to true
   set the centered to false
   set the roundEnds to false
   set the grid to false
   set the dashes to empty
   -- The mouse goes at once to where it is dragged
   set the dragSpeed to 0
end _Prepare

private command _Clean pName
   local tPaper, tOpaque
   repeat 100 * 100
      put numToByte(255) & numToByte(255) & numToByte(255) & numToByte(255) after tPaper
      put numToByte(255) after tOpaque
   end repeat
   set the alphaData of image pName to tOpaque
   set the imageData of image pName to tPaper
end _Clean

-- A clean image with a rectangle in it
private command _Draw pName
   local tLeft
   _Clean pName
   put the left of image pName into tLeft
   choose rectangle tool
   drag from tLeft + 20, 20 to tLeft + 40, 30
   choose browse tool
end _Draw

-- And a part of it selected
private command _DrawAndSelect pName
   local tLeft
   _Draw pName
   put the left of image pName into tLeft
   choose select tool
   drag from tLeft + 10, 10 to tLeft + 60, 60
end _DrawAndSelect

-- What an image shows, rows from the top with "/" between
private function _Map pName
   local tData, tAlpha, tRow, tColumn, tAt, tMap
   put the imageData of image pName into tData
   put the alphaData of image pName into tAlpha
   repeat with tRow = 1 to the height of image pName div 10
      repeat with tColumn = 1 to the width of image pName div 10
         put (tRow * 10 - 5) * the width of image pName + tColumn * 10 - 5 into tAt
         if byteToNum(byte tAt + 1 of tAlpha) is 0 then
            put "-" after tMap
            next repeat
         end if
         put tAt * 4 into tAt
         switch byteToNum(byte tAt + 2 of tData) & comma & byteToNum(byte tAt + 3 of tData) & comma & byteToNum(byte tAt + 4 of tData)
            case "255,255,255"
               put "." after tMap
               break
            case "255,0,0"
               put "L" after tMap
               break
            case "0,0,255"
               put "F" after tMap
               break
            default
               put "?" after tMap
         end switch
      end repeat
      put "/" after tMap
   end repeat
   delete the last char of tMap
   return tMap
end _Map

----------------------------------------------------------------
-- The tool

private command _TestTool pName, pReads
   local tError
   try
      do "choose" && pName && "tool"
   catch tError
   end try
   TestAssertIs "the" && pName && "tool can be chosen", tError, empty
   TestAssertIs "   and is the tool", the tool, pReads
end _TestTool

on TestImageEditingEachTool
   local tName, tError
   repeat for each item tName in "browse,pointer,button,field,scrollbar,graphic,image,player,select,pencil,bucket,brush,eraser,spray,rectangle,line,oval,polygon,curve,regular polygon,dropper,text"
      _TestTool tName, tName && "tool"
   end repeat
   _TestTool "spray can", "spray tool"
   _TestTool "rect", "rectangle tool"
   _TestTool "round rect", "rounded rectangle tool"
   _TestTool "regular", "regular polygon tool"

   try
      choose hand tool
   catch tError
   end try
   TestAssert "there is no hand tool", TestErrorMatches(tError, "EE_CHOOSE_BADTOOL")
   TestAssertIs "   and the tool stays", the tool, "regular polygon tool"
end TestImageEditingEachTool

on TestImageEditingNewTool
   _Prepare
   set the script of this card to "on newTool pTool" & return & \
         "set the uTools of me to the uTools of me & pTool & slash" & return & "end newTool"
   send "choose oval tool" to this card
   TestAssertIs "the card whose script chooses a tool gets newTool", the uTools of this card, "oval/"
   send "choose oval tool" to this card
   TestAssertIs "   but not for the tool that it is", the uTools of this card, "oval/"
   send "choose browse tool" to this card
   TestAssertIs "   and for the next one again", the uTools of this card, "oval/browse/"
end TestImageEditingNewTool

----------------------------------------------------------------
-- A stroke of each

private command _TestStroke pTool, pFrom, pTo, pMap
   _Clean "Paper"
   do "choose" && pTool && "tool"
   drag from pFrom to pTo
   choose browse tool
   TestAssertIs "a stroke of the" && pTool && "tool", _Map("Paper"), pMap
end _TestStroke

-- Brushes are pictures: this one is a square of 11 by 11
private command _MakeBrush
   local tDot
   create image "Dot"
   set the rect of image "Dot" to 240,150,251,161
   repeat 11 * 11
      put numToByte(0) & numToByte(0) & numToByte(0) & numToByte(0) after tDot
   end repeat
   set the imageData of image "Dot" to tDot
   set the brush to the id of image "Dot"
   set the eraser to the id of image "Dot"
   set the spray to the id of image "Dot"
end _MakeBrush

-- A click with the dropper on the card takes the colour of the screen there. (Without a
-- screen there is none to take: the engine ended then)
on TestImageEditingDropper
   _Prepare
   set the script of this card to "on colorChanged" & return & \
         "set the uTold of me to the uTold of me & the short name of the target & slash" & return & "end colorChanged"
   set the name of this card to "Table"
   choose dropper tool
   drag from 50,150 to 50,150
   TestAssertIs "the card hears of the colour", the uTold of this card, "Table/"
   TestAssertIs "   and the dropper stays the tool", the tool, "dropper tool"
   drag from 50,50 to 50,50
   TestAssertIs "a click on an image leaves what it shows", _Map("Paper"), kWhite
   TestAssertIs "   and the dropper stays the tool", the tool, "dropper tool"
end TestImageEditingDropper

on TestImageEditingStrokes
   _Prepare
   _MakeBrush
   set the lineSize to 5
   _TestStroke "bucket", "25,25", "25,25", replaceText(kWhite, "\.", "F")
   _TestStroke "brush", "25,25", "55,55", "........../........../..FF....../...FF...../....FF..../.....FF.../........../........../........../.........."
   _TestStroke "eraser", "25,25", "55,55", "........../........../..--....../...--...../....--..../.....--.../........../........../........../.........."
   _TestStroke "spray", "25,25", "55,55", "........../........../..FF....../..FF....../........../.....FF.../.....FF.../........../........../.........."
   _TestStroke "pencil", "25,25", "55,55", "........../........../..L......./...L....../....L...../.....L..../........../........../........../.........."
   _TestStroke "line", "25,25", "55,55", "........../........../..L......./...L....../....L...../.....L..../........../........../........../.........."
   _TestStroke "rectangle", "25,25", "75,55", "........../........../..LLLLLL../..LFFFFL../..LFFFFL../..LLLLLL../........../........../........../.........."
   _TestStroke "round rect", "25,25", "75,55", "........../........../...LLLL.../..LFFFFL../..LFFFFL../...LLLL.../........../........../........../.........."
   _TestStroke "oval", "25,25", "75,55", "........../........../....LL..../..LFFFFL../..LFFFFL../....LL..../........../........../........../.........."

   -- With the mouse on its way for a while
   set the dragSpeed to 1000
   _TestStroke "brush", "25,25", "55,55", "........../........../..FF....../...FF...../....FF..../.....FF.../........../........../........../.........."
   _TestStroke "pencil", "25,25", "55,55", "........../........../..L......./...L....../....L...../.....L..../........../........../........../.........."
   _TestStroke "line", "25,25", "55,55", "........../........../..L......./...L....../....L...../.....L..../........../........../........../.........."
   _TestStroke "rectangle", "25,25", "75,55", "........../........../..LLLLLL../..LFFFFL../..LFFFFL../..LLLLLL../........../........../........../.........."
end TestImageEditingStrokes

on TestImageEditingStrokesInTwoImages
   _Prepare
   choose rectangle tool
   drag from 20,20 to 40,30
   drag from 160,60 to 190,90
   drag from 60,60 to 90,90
   choose browse tool
   TestAssertIs "what is drawn in one image is there", _Map("Paper"), "........../........../..FF....../........../........../........../......FFF./......FFF./......FFF./.........."
   TestAssertIs "   and what is drawn in another is in that", _Map("Other"), "........../........../........../........../........../........../....FFF.../....FFF.../....FFF.../.........."
end TestImageEditingStrokesInTwoImages

----------------------------------------------------------------
-- The select tool

on TestImageEditingSelection
   _Prepare
   _Draw "Paper"
   choose select tool
   TestAssertIs "nothing is selected at first", the selectedImage, empty
   drag from 10,10 to 60,60
   TestAssertIs "a part of an image is selected, and that is the selectedImage", the selectedImage, "image 1"
   TestAssertIs "   which changes nothing in it", _Map("Paper"), kDrawn

   drag from 30,30 to 60,60
   TestAssertIs "what is selected can be moved", the selectedImage, "image 1"
   choose browse tool
   TestAssertIs "   and stays there when another tool is chosen", _Map("Paper"), "........../.-----..../.-----..../.-----..../.---....../.---.FF.../........../........../........../.........."
   TestAssertIs "   and then nothing is selected", the selectedImage, empty

   _DrawAndSelect "Paper"
   set the dragSpeed to 1000
   drag from 30,30 to 60,60
   set the dragSpeed to 0
   choose browse tool
   TestAssertIs "what is selected can be moved slowly", _Map("Paper"), "........../.-----..../.-----..../.-----..../.---....../.---.FF.../........../........../........../.........."

   _DrawAndSelect "Paper"
   drag from 130,10 to 160,40
   TestAssertIs "a part of another image is selected", the selectedImage, "image 2"
   delete image "Other"
   TestAssertIs "   and nothing once that is deleted", the selectedImage, empty
end TestImageEditingSelection

on TestImageEditingSelectedPart
   _Prepare
   _DrawAndSelect "Paper"
   flip horizontal
   choose browse tool
   TestAssertIs "what is selected can be flipped", _Map("Paper"), "........../........../...FF...../........../........../........../........../........../........../.........."

   _DrawAndSelect "Paper"
   flip vertical
   choose browse tool
   TestAssertIs "   upside down too", _Map("Paper"), "........../........../........../........../..FF....../........../........../........../........../.........."

   _DrawAndSelect "Paper"
   rotate by 90
   choose browse tool
   TestAssertIs "   and rotated", _Map("Paper"), "........../........../........../..F......./..F......./........../........../........../........../.........."

   _DrawAndSelect "Paper"
   delete
   TestAssertIs "   and deleted", _Map("Paper"), "........../.-----..../.-----..../.-----..../.-----..../.-----..../........../........../........../.........."
   TestAssertIs "   which leaves the image", the number of images, 2
   choose browse tool

   _DrawAndSelect "Paper"
   type numToChar(8)
   TestAssertIs "   also with the backspace key", _Map("Paper"), "........../.-----..../.-----..../.-----..../.-----..../.-----..../........../........../........../.........."
   TestAssertIs "   which leaves the image", the number of images, 2
   choose browse tool

   -- With nothing selected
   _Draw "Paper"
   rotate by 90
   TestAssertIs "nothing is rotated when nothing is selected", _Map("Paper"), kDrawn
   flip vertical
   TestAssertIs "   nor flipped", _Map("Paper"), kDrawn
end TestImageEditingSelectedPart

on TestImageEditingCopyAndPaste
   _Prepare
   lock the clipboard
   _DrawAndSelect "Paper"
   copy
   TestAssertIs "what is selected can be copied", the clipboard, "image"
   TestAssertIs "   and stays as it is", _Map("Paper"), kDrawn
   paste
   TestAssertIs "   and pasted", the number of images, 2
   TestAssertIs "   which chooses the select tool", the tool, "select tool"
   TestAssertIs "   and selects it", the selectedImage, "image 1"
   drag from 30,30 to 60,60
   choose browse tool
   TestAssertIs "   to be moved", _Map("Paper"), "........../........../..FF....../........../........../.....FF.../........../........../........../.........."

   _DrawAndSelect "Paper"
   cut
   TestAssertIs "what is selected can be cut", _Map("Paper"), "........../.-----..../.-----..../.-----..../.-----..../.-----..../........../........../........../.........."
   choose select tool
   drag from 130,10 to 200,80
   paste
   choose browse tool
   TestAssertIs "   and pasted in another image", _Map("Other"), "........../........../........../...FF...../........../........../........../........../........../.........."
   TestAssertIs "   which makes no new one", the number of images, 2
   paste
   TestAssertIs "but one is made when nothing is selected", the number of images, 3
   TestAssertIs "   as large as what was cut", the width of image 3 & "x" & the height of image 3, "51x51"
   TestAssertIs "   and the tool stays", the tool, "browse tool"
   unlock the clipboard
end TestImageEditingCopyAndPaste

on TestImageEditingCopyAndPasteWithKeys
   TestSkipIfNot "ui"
   _Prepare
   _DrawAndSelect "Paper"
   type "x" with commandKey
   TestAssertIs "what is selected can be cut with a key", _Map("Paper"), "........../.-----..../.-----..../.-----..../.-----..../.-----..../........../........../........../.........."
   type "v" with commandKey
   choose browse tool
   TestAssertIs "   and pasted", _Map("Paper"), kDrawn
   choose select tool
   drag from 10,10 to 60,60
   type "c" with commandKey
   drag from 130,10 to 200,80
   type "v" with commandKey
   choose browse tool
   TestAssertIs "   and copied to another image", _Map("Other"), "........../........../........../...FF...../........../........../........../........../........../.........."
end TestImageEditingCopyAndPasteWithKeys

----------------------------------------------------------------
-- The whole image

on TestImageEditingWholeImage
   _Prepare
   _Draw "Paper"
   flip image "Paper" horizontal
   TestAssertIs "an image can be flipped", _Map("Paper"), "........../........../......FF../........../........../........../........../........../........../.........."
   TestAssertIs "   and nothing is selected then", the selectedImage, empty
   TestAssertIs "   and the tool is the one that it was", the tool, "browse tool"
   flip image "Paper" vertical
   TestAssertIs "   and flipped upside down", _Map("Paper"), "........../........../........../........../........../........../........../......FF../........../.........."

   _Draw "Paper"
   rotate image "Paper" by 90
   TestAssertIs "an image can be rotated", _Map("Paper"), "........../........../........../........../........../........../..F......./..F......./........../.........."
   TestAssertIs "   and has its size when it is a square", the rect of image "Paper", "0,0,100,100"

   _Draw "Paper"
   crop image "Paper" to 10, 10, 60, 40
   TestAssertIs "an image can be cropped", _Map("Paper"), "...../.FF../....."
   TestAssertIs "   and has that rect", the rect of image "Paper", "10,10,60,40"
end TestImageEditingWholeImage

----------------------------------------------------------------
-- Undo

on TestImageEditingUndo
   _Prepare
   choose rectangle tool
   drag from 20,20 to 40,30
   undo
   TestAssertIs "a stroke can be undone", _Map("Paper"), kWhite
   undo
   TestAssertIs "   and the undo too", _Map("Paper"), kDrawn
   drag from 60,60 to 90,90
   undo
   TestAssertIs "only the last stroke is undone", _Map("Paper"), kDrawn
   choose browse tool
   undo
   TestAssertIs "   and none once another tool is chosen", _Map("Paper"), kDrawn

   flip image "Paper" vertical
   undo
   TestAssertIs "an image that was flipped can be flipped back", _Map("Paper"), kDrawn
end TestImageEditingUndo

-- (what was moved stays selected, so it is in both places at the end)
on TestImageEditingUndoAMove
   _Prepare
   _DrawAndSelect "Paper"
   drag from 30,30 to 60,60
   undo
   TestAssertIs "what was moved is back where it was", _Map("Paper"), kDrawn
   choose browse tool
   TestAssertIs "   and where it was moved to when another tool is chosen", _Map("Paper"), "........../........../..FF....../........../........../.....FF.../........../........../........../.........."
end TestImageEditingUndoAMove

-- What a stroke can be undone after: the image has another picture then than the
-- one that was drawn in, which stopped the engine or left nothing to undo
on TestImageEditingUndoAfterwards
   local tWay, tFile
   put the tempName into tFile
   repeat for each item tWay in "text,save,copy,clone,card,group,data,filename"
      if there is a stack kStack then
         delete stack kStack
      end if
      _Prepare
      choose rectangle tool
      drag from 20,20 to 40,30
      switch tWay
         case "text"
            get the text of image "Paper"
            break
         case "save"
            save stack kStack as tFile
            delete file tFile
            break
         case "copy"
            copy image "Paper" to this card
            break
         case "clone"
            clone image "Paper"
            break
         case "card"
            create card
            go card 1
            break
         case "group"
            group image "Paper" and image "Other"
            break
         case "data"
            set the imageData of image "Paper" to the imageData of image "Paper"
            break
         case "filename"
            set the filename of image "Paper" to "none.png"
            break
      end switch
      if tWay is "filename" then
         undo
         TestAssertIs "nothing is undone in an image that has a filename since", the filename of image "Paper", "none.png"
         next repeat
      end if
      undo
      TestAssertIs "a stroke is undone after:" && tWay, _Map("Paper"), kWhite
      undo
      TestAssertIs "   and the undo too", _Map("Paper"), kDrawn
      TestAssertIs "   which leaves the other image", _Map("Other"), kWhite
   end repeat
end TestImageEditingUndoAfterwards

on TestImageEditingUndoAfterItsSize
   local tCropped
   _Prepare
   choose rectangle tool
   drag from 20,20 to 40,30
   crop image "Paper" to 10, 10, 60, 40
   put _Map("Paper") into tCropped
   undo
   TestAssertIs "nothing is undone in an image that was cropped since", _Map("Paper"), tCropped
   TestAssertIs "   and it keeps its rect", the rect of image "Paper", "10,10,60,40"

   delete stack kStack
   _Prepare
   choose rectangle tool
   drag from 20,20 to 40,30
   set the angle of image "Paper" to 180
   create card
   go card 1
   undo
   TestAssertIs "a stroke is undone in an image that has an angle since", _Map("Paper"), kWhite
   TestAssertIs "   and it keeps the angle", the angle of image "Paper", 180
   undo
   TestAssertIs "   and the undo too", _Map("Paper"), "........../........../........../........../........../........../........../......FF../........../.........."
end TestImageEditingUndoAfterItsSize

----------------------------------------------------------------
-- Handlers of undoChanged, which is sent as a stroke or a change begins

-- Does pDo when undoChanged is sent, once
private command _OnUndoChanged pDo
   set the script of stack kStack to "on undoChanged" & return & \
         "if the uDo of me is empty then pass undoChanged" & return & \
         "get the uDo of me" & return & "set the uDo of me to empty" & return & \
         "do it" & return & "end undoChanged"
   set the uDo of stack kStack to pDo
end _OnUndoChanged

constant kTools = "bucket,brush,eraser,spray,pencil,line,rectangle,oval,round rect,regular polygon,polygon,curve,select"

private command _BeginStroke pTool, pDo
   if there is a stack kStack then
      delete stack kStack
   end if
   _Prepare
   _MakeBrush
   create card
   go card 1
   do "choose" && pTool && "tool"
   if pTool is "select" then
      drag from 10,10 to 60,60
   end if
   _OnUndoChanged pDo
   drag from 25,25 to 55,55
end _BeginStroke

private command _TestStillDraws pWhat
   choose browse tool
   if there is no stack kStack then
      _Prepare
   end if
   set the defaultStack to kStack
   go card 1 of stack kStack
   if there is not an image "Other" then
      TestAssert pWhat, true
      exit _TestStillDraws
   end if
   _Clean "Other"
   choose rectangle tool
   drag from 140,20 to 160,30
   choose browse tool
   TestAssertIs pWhat, _Map("Other"), kDrawn
end _TestStillDraws

on TestImageEditingDeletedByUndoChanged
   local tTool, tWhat
   repeat for each item tTool in kTools
      repeat for each item tWhat in "image `Paper`,this card,this stack"
         replace "`" with quote in tWhat
         _BeginStroke tTool, "delete" && tWhat
         replace quote with "" in tWhat
         _TestStillDraws "a stroke of the" && tTool && "tool ends when undoChanged deletes" && tWhat
      end repeat
   end repeat
end TestImageEditingDeletedByUndoChanged

on TestImageEditingLeftByUndoChanged
   local tTool, tWhat
   repeat for each item tTool in kTools
      repeat for each item tWhat in "close this stack,go card 2,hide this stack"
         _BeginStroke tTool, tWhat
         _TestStillDraws "a stroke of the" && tTool && "tool ends when undoChanged does:" && tWhat
      end repeat
   end repeat
end TestImageEditingLeftByUndoChanged

-- (In several tests, as an emulated phone takes long over so many strokes)
on TestImageEditingToolChosenByUndoChanged
   _TestToolChosenByUndoChanged item 1 to 2 of kTools
end TestImageEditingToolChosenByUndoChanged

on TestImageEditingToolChosenByUndoChangedOfAnEraser
   _TestToolChosenByUndoChanged item 3 to 4 of kTools
end TestImageEditingToolChosenByUndoChangedOfAnEraser

on TestImageEditingToolChosenByUndoChangedOfALine
   _TestToolChosenByUndoChanged item 5 to 8 of kTools
end TestImageEditingToolChosenByUndoChangedOfALine

on TestImageEditingToolChosenByUndoChangedOfAPolygon
   _TestToolChosenByUndoChanged item 9 to -1 of kTools
end TestImageEditingToolChosenByUndoChangedOfAPolygon

private command _TestToolChosenByUndoChanged pTools
   local tTool, tOther, tThen
   repeat for each item tTool in pTools
      repeat for each item tOther in "browse,pointer,help," & kTools
         _BeginStroke tTool, "choose" && tOther && "tool"
         -- (The help tool gives way to the one before it as the button is let go)
         put tOther into tThen
         if tOther is "help" then
            put tTool into tThen
         end if
         TestAssert "undoChanged can choose the" && tOther && "tool as a stroke of" && tTool && "begins", \
               the tool begins with char 1 to 3 of tThen
         _TestStillDraws "   and then an image can be drawn in"
      end repeat
   end repeat
end _TestToolChosenByUndoChanged

on TestImageEditingChangedByUndoChanged
   _TestChangedByUndoChanged item 1 to 4 of kTools
end TestImageEditingChangedByUndoChanged

on TestImageEditingChangedByUndoChangedOfALine
   _TestChangedByUndoChanged item 5 to 8 of kTools
end TestImageEditingChangedByUndoChangedOfALine

on TestImageEditingChangedByUndoChangedOfAPolygon
   _TestChangedByUndoChanged item 9 to -1 of kTools
end TestImageEditingChangedByUndoChangedOfAPolygon

private command _TestChangedByUndoChanged pTools
   local tTool, tWhat
   repeat for each item tTool in pTools
      repeat for each line tWhat in "set the width of image `Paper` to 30" & return & \
            "set the height of image `Paper` to 300" & return & \
            "set the rect of image `Paper` to 40,40,41,41" & return & \
            "set the angle of image `Paper` to 30" & return & \
            "set the imageData of image `Paper` to the imageData of image `Other`" & return & \
            "set the filename of image `Paper` to `none.png`" & return & \
            "get the text of image `Paper`" & return & \
            "crop image `Paper` to 20,20,50,50" & return & \
            "flip image `Paper` horizontal" & return & \
            "rotate image `Paper` by 45" & return & \
            "select image `Other`" & return & \
            "undo"
         _BeginStroke tTool, replaceText(tWhat, "`", quote)
         _TestStillDraws "a stroke of the" && tTool && "tool can be drawn when undoChanged does:" && tWhat
      end repeat
   end repeat
end _TestChangedByUndoChanged

----------------------------------------------------------------
-- Polygons, which are begun with one press of the button and go on with others

on TestImageEditingPolygonsInTwoImages
   local tTool
   repeat for each item tTool in "brush,line,rectangle"
      if there is a stack kStack then
         delete stack kStack
      end if
      _Prepare
      _MakeBrush
      set the lineSize to 5
      choose polygon tool
      drag from 25,85 to 85,85
      drag from 145,85 to 205,85
      do "choose" && tTool && "tool"
      drag from 25,25 to 45,45
      drag from 145,25 to 165,45
      choose browse tool
      TestAssertIs "with a polygon begun in two images, a stroke of the" && tTool && "tool", _Map("Paper"), _LeftPolygon(tTool)
      TestAssertIs "   and one in the other", _Map("Other"), _LeftPolygon(tTool)
   end repeat
end TestImageEditingPolygonsInTwoImages

-- A side of a polygon, and a stroke above it
private function _LeftPolygon pTool
   switch pTool
      case "brush"
         return "........../........../..FF....../...FF...../....FF..../........../........../........../..LLLLLLL./.........."
      case "line"
         return "........../........../..L......./...L....../....L...../........../........../........../..LLLLLLL./.........."
      case "rectangle"
         return "........../........../..LLL...../..LFL...../..LLL...../........../........../........../..LLLLLLL./.........."
   end switch
end _LeftPolygon

on TestImageEditingLeftPolygon
   local tTool
   repeat for each item tTool in "brush,line,rectangle"
      if there is a stack kStack then
         delete stack kStack
      end if
      _Prepare
      _MakeBrush
      set the lineSize to 5
      choose polygon tool
      drag from 25,85 to 85,85
      -- (what a color begins ends what is being drawn)
      set the brushColor to "0,0,255"
      do "choose" && tTool && "tool"
      drag from 25,25 to 45,45
      choose browse tool
      TestAssertIs "with a polygon left, a stroke of the" && tTool && "tool", _Map("Paper"), _LeftPolygon(tTool)
      delete image "Paper"
      _TestStillDraws "   and its image can be deleted"
   end repeat
end TestImageEditingLeftPolygon

----------------------------------------------------------------
-- A part that was moved with the select tool is where it was put

on TestImageEditingMovedPartStays
   local tWay, tFile
   put the tempName into tFile
   repeat for each item tWay in "text,save,copy,clone,card,group,close"
      if there is a stack kStack then
         delete stack kStack
      end if
      _Prepare
      _DrawAndSelect "Paper"
      drag from 30,30 to 60,60
      switch tWay
         case "text"
            get the text of image "Paper"
            break
         case "save"
            save stack kStack as tFile
            delete file tFile
            break
         case "copy"
            copy image "Paper" to this card
            break
         case "clone"
            clone image "Paper"
            break
         case "card"
            create card
            go card 1
            break
         case "group"
            group image "Paper" and image "Other"
            break
         case "close"
            close stack kStack
            break
      end switch
      set the defaultStack to kStack
      TestAssertIs "what was moved stays where it was put after:" && tWay, _Map("Paper"), "........../.-----..../.-----..../.-----..../.---....../.---.FF.../........../........../........../.........."
   end repeat
end TestImageEditingMovedPartStays

-- The dashes around what is selected are on the screen for as long as it is
on TestImageEditingDashesGo
   TestSkipIfNot "ui"
   -- (The screen can't be read without being asked first on others)
   TestSkipIfNot "platform", "Linux"

   local tWay, tFile
   _Prepare
   create image "Screen"
   set the visible of image "Screen" to false
   wait 300 milliseconds with messages
   repeat for each item tWay in "browse,other,text,save"
      _DrawAndSelect "Paper"
      TestAssert "dashes are around what is selected", _Dashes() > 20
      switch tWay
         case "browse"
            choose browse tool
            break
         case "other"
            drag from 160,20 to 190,50
            break
         case "text"
            get the text of image "Paper"
            break
         case "save"
            put the tempName into tFile
            save stack kStack as tFile
            delete file tFile
            break
      end switch
      TestAssertIs "   and go when that ends:" && tWay, _Dashes(), 0
      choose browse tool
   end repeat
end TestImageEditingDashesGo

-- How many black points the screen shows in Paper
private function _Dashes
   local tPicture, tData, tAt, tCount
   wait 100 milliseconds with messages
   export snapshot from rect (globalLoc("10,10") & comma & globalLoc("110,110")) to tPicture as PNG
   set the text of image "Screen" to tPicture
   put the imageData of image "Screen" into tData
   put 0 into tCount
   repeat with tAt = 1 to length(tData) step 4
      if byte tAt + 1 to tAt + 3 of tData is numToByte(0) & numToByte(0) & numToByte(0) then
         add 1 to tCount
      end if
   end repeat
   return tCount
end _Dashes

----------------------------------------------------------------
-- What is larger than the image that it goes into, or beside it

on TestImageEditingPasteLarger
   _Prepare
   create image "Large"
   set the rect of image "Large" to 0,100,140,240
   choose bucket tool
   drag from 50,150 to 50,150
   choose browse tool
   lock the clipboard
   copy image "Large"
   delete image "Large"

   -- Its middle comes where the middle of the selection is
   choose select tool
   drag from 80,80 to 100,100
   paste
   choose browse tool
   TestAssertIs "a picture that is larger than the image can be pasted in it", _Map("Paper"), "........../........../..FFFFFFFF/..FFFFFFFF/..FFFFFFFF/..FFFFFFFF/..FFFFFFFF/..FFFFFFFF/..FFFFFFFF/..FFFFFFFF"

   _Clean "Paper"
   choose select tool
   drag from 80,80 to 100,100
   paste
   drag from 50,50 to 80,60
   choose browse tool
   -- (It can't be moved out of the image, so it goes to its top left)
   TestAssertIs "   and moved", _Map("Paper"), "FFFFFFFFFF/FFFFFFFFFF/FFFFFFFFFF/FFFFFFFFFF/FFFFFFFFFF/FFFFFFFFFF/FFFFFFFFFF/FFFFFFFFFF/FFFFFFFFFF/FFFFFFFFFF"

   _Clean "Paper"
   choose select tool
   drag from 80,80 to 100,100
   paste
   flip horizontal
   rotate by 90
   cut
   TestAssertIs "   and flipped, rotated and cut", _Map("Paper"), kWhite
   TestAssertIs "   which leaves the other image", _Map("Other"), kWhite
   unlock the clipboard
end TestImageEditingPasteLarger

on TestImageEditingCropBesideIt
   _Prepare
   _Draw "Paper"
   crop image "Paper" to 80,80,120,120
   TestAssertIs "an image can be cropped to what is partly beside it", _Map("Paper"), "..--/..--/----/----"
   TestAssertIs "   and has that rect", the rect of image "Paper", "80,80,120,120"
   crop image "Paper" to 10,10,50,50
   TestAssertIs "   or all of it", _Map("Paper"), "----/----/----/----"
   TestAssertIs "   and has that rect", the rect of image "Paper", "10,10,50,50"
end TestImageEditingCropBesideIt

----------------------------------------------------------------
-- An image that gets another size or an angle after it was drawn in

on TestImageEditingAfterItsSize
   _Prepare
   choose rectangle tool
   drag from 20,20 to 40,30
   set the left of image "Other" to 220
   set the rect of image "Paper" to 0,0,200,100
   TestAssertIs "the imageData is as large as the image", the length of the imageData of image "Paper", 200 * 100 * 4
   TestAssertIs "   and the alphaData", the length of the alphaData of image "Paper", 200 * 100
   TestAssertIs "   and the maskData", the length of the maskData of image "Paper", 200 * 100
   TestAssertIs "   and has the picture at that size", _Map("Paper"), "..................../..................../....FFFF............/..................../..................../..................../..................../..................../..................../...................."
   drag from 120,60 to 150,90
   choose browse tool
   TestAssertIs "the next stroke is where the mouse is", _Map("Paper"), "..................../..................../....FFFF............/..................../..................../..................../............FFF...../............FFF...../............FFF...../...................."

   delete stack kStack
   _Prepare
   choose rectangle tool
   drag from 20,20 to 40,30
   set the rect of image "Paper" to 0,0,100,50
   TestAssertIs "the imageData is as small as the image", the length of the imageData of image "Paper", 100 * 50 * 4
   drag from 60,10 to 90,40
   choose browse tool
   TestAssertIs "   and the next stroke is where the mouse is", _Map("Paper"), "........../..FF..FFF./......FFF./......FFF./.........."
end TestImageEditingAfterItsSize

on TestImageEditingAfterItsAngle
   _Prepare
   choose rectangle tool
   drag from 20,20 to 40,30
   set the angle of image "Paper" to 180
   TestAssertIs "the imageData is that of the turned picture", _Map("Paper"), "........../........../........../........../........../........../........../......FF../........../.........."
   create card
   go card 1
   TestAssertIs "   also after the card changes", _Map("Paper"), "........../........../........../........../........../........../........../......FF../........../.........."
   TestAssertIs "   and it keeps its angle", the angle of image "Paper", 180
   drag from 20,20 to 40,30
   choose browse tool
   TestAssertIs "the next stroke is where the mouse is", _Map("Paper"), "........../........../..FF....../........../........../........../........../......FF../........../.........."
   TestAssertIs "   in the picture as it was turned", the angle of image "Paper", 0
end TestImageEditingAfterItsAngle

----------------------------------------------------------------
-- An image on another card, which isn't open

private command _TestOnAnotherCard pDo, pMap
   local tFile
   if there is a stack kStack then
      delete stack kStack
   end if
   _Prepare
   _Draw "Paper"
   create card
   do pDo
   put the tempName into tFile
   save stack kStack as tFile
   delete stack kStack
   go stack tFile
   delete file tFile
   set the defaultStack to kStack
   go card 1
   TestAssertIs "what an image on another card has is saved after:" && replaceText(pDo, quote, ""), _Map("Paper"), pMap
end _TestOnAnotherCard

on TestImageEditingOnAnotherCard
   _TestOnAnotherCard "flip image" && quote & "Paper" & quote && "of card 1 vertical", "........../........../........../........../........../........../........../..FF....../........../.........."
   _TestOnAnotherCard "rotate image" && quote & "Paper" & quote && "of card 1 by 180", "........../........../........../........../........../........../........../......FF../........../.........."
end TestImageEditingOnAnotherCard

----------------------------------------------------------------
-- An image that a field shows in its text too. The text closes its images when it
-- is laid out anew, as it is when one of them changes, and that ended the editing
-- that had just begun. (The engine went on with a picture that was not there any
-- more, and could end)

private command _ShowInText
   create field "Text"
   set the rect of field "Text" to 120,110,340,190
   set the text of field "Text" to "a picture"
   set the imageSource of char 2 of field "Text" to the id of image "Paper" of card 1
end _ShowInText

on TestImageEditingShownInAField
   _Prepare
   _ShowInText
   _Draw "Paper"
   TestAssertIs "an image that a field shows can be painted on", _Map("Paper"), kDrawn
   choose select tool
   drag from 10,10 to 60,60
   TestAssertIs "a part of it can be selected", the short name of the selectedImage, "Paper"
   flip vertical
   TestAssertIs "   and flipped", _Map("Paper"), "........../........../........../........../..FF....../........../........../........../........../.........."
   put "the " before field "Text"
   TestAssertIs "   and stays selected when the text changes", the short name of the selectedImage, "Paper"
   type numToChar(8)
   TestAssertIs "   and deleted", char 1 to 28 of _Map("Paper"), "........../.-----..../.-----"
   undo
   choose browse tool
   TestAssertIs "   and the field shows it still", the imageSource of char 6 of field "Text", the id of image "Paper"
end TestImageEditingShownInAField

on TestImageEditingShownInAFieldOfAnotherCard
   local tPaper, tWas
   _Prepare
   _Draw "Paper"
   create card
   _ShowInText
   flip image "Paper" of card 1 vertical
   rotate image "Paper" of card 1 by 180
   go card 1
   TestAssertIs "a picture on another card that a field shows can be turned", _Map("Paper"), "........../........../......FF../........../........../........../........../........../........../.........."

   put the paintCompression into tWas
   set the paintCompression to "none"
   put the imageData of image "Other" into tPaper
   go card 2
   set the imageData of image "Paper" of card 1 to tPaper
   put "the " before field "Text"
   delete char 6 of field "Text"
   put "a" after field "Text"
   set the paintCompression to tWas
   go card 1
   TestAssertIs "   and given other image data", _Map("Paper"), kWhite
end TestImageEditingShownInAFieldOfAnotherCard

-- A button that lets go of its icon ends what was done to it, which is compressed
-- then. What is being painted or is selected goes on
on TestImageEditingShownInAButton
   local tWas, tID
   _Prepare
   _Draw "Paper"
   put the id of image "Paper" into tID
   create button "Shows"
   set the icon of button "Shows" to tID
   put the paintCompression into tWas
   set the paintCompression to "png"

   flip image "Paper" vertical
   set the icon of button "Shows" to the id of image "Other"
   TestAssertIs "a picture that is flipped is compressed when a button shows another icon", the paintCompression of image "Paper", "png"
   TestAssertIs "   and is right", _Map("Paper"), "........../........../........../........../........../........../........../..FF....../........../.........."

   set the icon of button "Shows" to tID
   flip image "Paper" vertical
   delete button "Shows"
   TestAssertIs "   and when the button is deleted", the paintCompression of image "Paper", "png"
   TestAssertIs "   and is right", _Map("Paper"), kDrawn

   create button "Shows"
   set the icon of button "Shows" to tID
   choose select tool
   drag from 10,10 to 60,60
   set the icon of button "Shows" to empty
   TestAssertIs "a part that is selected stays so when a button lets go of the picture", the short name of the selectedImage, "Paper"
   type numToChar(8)
   TestAssertIs "   and can be deleted", char 1 to 28 of _Map("Paper"), "........../.-----..../.-----"
   choose browse tool
   set the paintCompression to tWas
end TestImageEditingShownInAButton

----------------------------------------------------------------
-- An image without a size, which is what the image tool makes of a drag to the
-- left or up. (The engine stood still when it was given alphaData)

on TestImageEditingWithoutASize
   local tProperty, tData, tError
   create stack kStack
   set the defaultStack to kStack
   set the rect of stack kStack to 50,50,350,250
   set the dragSpeed to 0
   set the grid to false
   choose image tool
   drag from 100,100 to 60,60
   choose browse tool
   TestAssertIs "a drag to the left and up makes an image without a size", the rect of image 1, "100,100,100,100"
   repeat for each item tProperty in "alphaData,maskData,imageData,alphaData,maskData"
      try
         do "set the" && tProperty && "of image 1 to" && quote & "abcdefgh" & quote
      catch tError
      end try
      TestAssertIs "   it has none with" && tProperty, tError & the rect of image 1, "100,100,100,100"
      do "put the" && tProperty && "of image 1 into tData"
      TestAssertIs "   and no data either", tData, empty
   end repeat

   set the rect of image 1 to 0,0,2,2
   set the imageData of image 1 to TestBytes("0,255,0,0,0,0,255,0,0,0,0,255,0,1,2,3")
   set the alphaData of image 1 to TestBytes("0,255,128,255")
   TestAssert "with a size, it is an image like any other", the alphaData of image 1 is TestBytes("0,255,128,255")
end TestImageEditingWithoutASize

private function TestBytes pNumbers
   local tNumber, tBytes
   repeat for each item tNumber in pNumbers
      put numToByte(tNumber) after tBytes
   end repeat
   return tBytes
end TestBytes
