script "OXTWindowLeaks"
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

-- The part of tools/ci/window_leak_check.py that runs in the engine. Each case is a thing
-- that a script does with windows, and takes back at once: after it all is as before. It
-- is done $OXT_TIMES times in one handler, and that $OXT_ROUNDS times over. After each round,
-- when the handler has ended, that program counts what the engine has.
-- A case is a handler "case<name>", and "case<name>Before" makes what it needs. Each has an
-- engine of its own. The rounds of one whose name ends with "InOneHandler" are all in one
-- handler, which goes on while it is counted.

local sCount, sRound, sStart

on startup
   send "doBefore" to me in 1 millisecond
end startup

on doBefore
   local tError
   try
      dispatch "case" & $OXT_CASE & "Before"
   catch tError
      failed tError
   end try
   put 0 into sRound
   if $OXT_CASE ends with "InOneHandler" then
      send "doRounds" to me in 100 milliseconds
   else
      send "doRound" to me in 100 milliseconds
   end if
end doBefore

on doRound
   add 1 to sRound
   if sRound > $OXT_ROUNDS then
      say "over"
      quit 0
      exit doRound
   end if
   doTimes
   -- What a system does later: a window that goes, or what belongs to an event. A Mac keeps
   -- much of it until the handler has ended
   send "doSay" to me in 300 milliseconds
end doRound

on doRounds
   repeat $OXT_ROUNDS times
      add 1 to sRound
      doTimes
      say sRound
      put the milliseconds into sStart
      repeat until there is a file ($OXT_FOLDER & "/seen" & sCount)
         if the milliseconds - sStart > 60000 then
            quit 2
            exit to top
         end if
         wait 5 milliseconds
      end repeat
   end repeat
   say "over"
   quit 0
end doRounds

private command doTimes
   local tError
   try
      repeat $OXT_TIMES times
         dispatch "case" & $OXT_CASE
         if it is "unhandled" then throw "no such case"
         wait 1 millisecond with messages
      end repeat
   catch tError
      failed tError
   end try
end doTimes

on doSay
   say sRound
   put the milliseconds into sStart
   send "doWait" to me in 5 milliseconds
end doSay

-- Until the other program has counted
on doWait
   if there is a file ($OXT_FOLDER & "/seen" & sCount) then
      send "doRound" to me in 1 millisecond
   else if the milliseconds - sStart > 60000 then
      quit 2
   else
      send "doWait" to me in 5 milliseconds
   end if
end doWait

private command failed pError
   say "ERROR" && replaceText(pError, return, " | ")
   quit 1
end failed

private command say pText
   add 1 to sCount
   put pText into url ("binfile:" & $OXT_FOLDER & "/new")
   rename file ($OXT_FOLDER & "/new") to ($OXT_FOLDER & "/said" & sCount)
end say

-- A stack that is open
private command openOne pName, pRect
   create stack pName
   set the title of stack pName to pName
   set the rect of stack pName to pRect
end openOne

-- One that is there but not open, as if it were on disk
private command makeOne pName, pRect
   create invisible stack pName
   set the title of stack pName to pName
   set the rect of stack pName to pRect
   close stack pName
   set the visible of stack pName to true
   set the defaultStack to the short name of me
end makeOne

-- One that is not taken back: a check that says nothing of this one cannot count
on caseLeftOpen
   create stack ("Left" && the milliseconds)
end caseLeftOpen

-- Opens and closes

on caseOpenAndClose
   openOne "One", "100,100,400,300"
   close stack "One"
   delete stack "One"
end caseOpenAndClose

-- And in a program with a handler that never ends. All others run while it waits
on caseInAWaitBefore
   send "waitOn" to me in 1 millisecond
end caseInAWaitBefore

on waitOn
   repeat forever
      wait 1 second with messages
   end repeat
end waitOn

on caseInAWait
   caseOpenAndClose
end caseInAWait

on caseCloseAndOpenBefore
   makeOne "One", "100,100,400,300"
end caseCloseAndOpenBefore

on caseCloseAndOpen
   go stack "One"
   close stack "One"
end caseCloseAndOpen

on caseHideAndShowBefore
   openOne "One", "100,100,400,300"
end caseHideAndShowBefore

on caseHideAndShow
   hide stack "One"
   show stack "One"
end caseHideAndShow

on caseEachKindBefore
   makeOne "One", "100,100,400,300"
end caseEachKindBefore

on caseEachKind
   topLevel stack "One"
   palette stack "One"
   modeless stack "One"
   close stack "One"
end caseEachKind

on caseDialogBefore
   makeOne "One", "100,100,400,300"
end caseDialogBefore

on caseDialog
   send "closeStack_One" to me in 5 milliseconds
   modal stack "One"
end caseDialog

on closeStack_One
   close stack "One"
end closeStack_One

on caseSheetBefore
   openOne "One", "100,100,500,400"
   makeOne "Two", "100,100,300,200"
end caseSheetBefore

on caseSheet
   send "closeStack_Two" to me in 5 milliseconds
   sheet stack "Two" in stack "One"
end caseSheet

on closeStack_Two
   close stack "Two"
end closeStack_Two

on casePopupAndCloseBefore
   openOne "One", "100,100,500,400"
   makeOne "Menu", "100,100,200,300"
end casePopupAndCloseBefore

on casePopupAndClose
   send "closeStack_Menu" to me in 5 milliseconds
   popup stack "Menu" at 150,150
   if there is a stack "Menu" and the mode of stack "Menu" is not 0 then close stack "Menu"
end casePopupAndClose

on closeStack_Menu
   close stack "Menu"
end closeStack_Menu

on caseInTheSameWindowBefore
   openOne "One", "100,100,400,300"
   makeOne "Two", "100,100,400,300"
end caseInTheSameWindowBefore

on caseInTheSameWindow
   go stack "Two" in window "One"
   go stack "One" in window "Two"
end caseInTheSameWindow

-- What a window is like

on caseMoveAndSizeBefore
   openOne "One", "100,100,400,300"
end caseMoveAndSizeBefore

on caseMoveAndSize
   set the rect of stack "One" to 120,130,520,480
   set the topLeft of stack "One" to 200,150
   set the rect of stack "One" to 100,100,400,300
end caseMoveAndSize

on caseTitlesBefore
   openOne "One", "100,100,400,300"
end caseTitlesBefore

on caseTitles
   set the title of stack "One" to "Another title " & numToCodepoint(0x263A)
   set the title of stack "One" to "One"
end caseTitles

on caseDecoratedBefore
   openOne "One", "100,100,400,300"
end caseDecoratedBefore

on caseDecorated
   set the decorations of stack "One" to "title"
   set the decorations of stack "One" to empty
   set the decorations of stack "One" to "title,minimize,close"
   set the decorations of stack "One" to "default"
end caseDecorated

on caseSizableBefore
   openOne "One", "100,100,400,300"
end caseSizableBefore

on caseSizable
   set the resizable of stack "One" to true
   set the minWidth of stack "One" to 200
   set the maxHeight of stack "One" to 500
   set the resizable of stack "One" to false
end caseSizable

on caseShapedBefore
   openOne "One", "100,100,300,300"
   create image "Shape" in card 1 of stack "One"
   set the width of image "Shape" of stack "One" to 200
   set the height of image "Shape" of stack "One" to 200
   local tData, tMask, tRow
   repeat with tRow = 1 to 200
      repeat with tColumn = 1 to 200
         put numToByte(255) & numToByte(tRow) & numToByte(100) & numToByte(200) after tData
         if (tRow - 100) ^ 2 + (tColumn - 100) ^ 2 < 9000 then
            put numToByte(255) after tMask
         else
            put numToByte(0) after tMask
         end if
      end repeat
   end repeat
   set the imageData of image "Shape" of stack "One" to tData
   set the alphaData of image "Shape" of stack "One" to tMask
end caseShapedBefore

on caseShaped
   set the windowShape of stack "One" to the short id of image "Shape" of stack "One"
   set the windowShape of stack "One" to empty
end caseShaped

on caseSeeThroughBefore
   openOne "One", "100,100,400,300"
end caseSeeThroughBefore

on caseSeeThrough
   set the blendLevel of stack "One" to 50
   set the blendLevel of stack "One" to 0
end caseSeeThrough

on caseMinimizedBefore
   openOne "One", "100,100,400,300"
end caseMinimizedBefore

on caseMinimized
   set the iconic of stack "One" to true
   wait 10 milliseconds with messages
   set the iconic of stack "One" to false
end caseMinimized

on caseScaledBefore
   openOne "One", "100,100,400,300"
end caseScaledBefore

on caseScaled
   set the scaleFactor of stack "One" to 1.5
   set the scaleFactor of stack "One" to 1
end caseScaled

on caseAccelerated
   openOne "One", "100,100,400,300"
   set the acceleratedRendering of stack "One" to true
   wait 1 millisecond with messages
   set the acceleratedRendering of stack "One" to false
   close stack "One"
   delete stack "One"
end caseAccelerated

-- What is in one

on caseMenusBefore
   openOne "One", "100,100,400,300"
   create group "Bar" in card 1 of stack "One"
   set the defaultStack to "One"
   repeat for each item tName in "File,Edit,Help"
      create button tName in group "Bar"
      set the style of button tName to "menu"
      set the menuMode of button tName to "pulldown"
      set the text of button tName to "New/N" & return & "-" & return & "(Close"
   end repeat
   set the defaultStack to the short name of me
end caseMenusBefore

on caseMenus
   set the defaultStack to "One"
   set the menubar of stack "One" to "Bar"
   set the text of button "Edit" to "Undo/Z" & return & "-" & return & "!cCut/X" & return & "Copy/C"
   disable menuItem 1 of button "Edit"
   enable menuItem 1 of button "Edit"
   set the text of button "Edit" to "One" & return & "Two"
   set the menubar of stack "One" to empty
   set the defaultStack to the short name of me
end caseMenus

on caseControlsBefore
   local tKind, tLeft, tTop
   openOne "One", "100,100,700,500"
   set the defaultStack to "One"
   put 10 into tTop
   repeat for each item tKind in "standard,default,checkbox,radiobutton,menu-option,menu-combobox,menu-tabbed,menu-pulldown"
      create button tKind
      set the itemDelimiter to "-"
      if tKind is "default" then
         set the default of button tKind to true
      else
         set the style of button tKind to item 1 of tKind
      end if
      if item 2 of tKind is not empty then
         set the menuMode of button tKind to item 2 of tKind
         set the text of button tKind to "one" & return & "two"
      end if
      set the rect of button tKind to 10,tTop,200,tTop + 30
      add 40 to tTop
      set the itemDelimiter to comma
   end repeat
   create field "Text"
   set the rect of field "Text" to 220,10,400,150
   set the vScrollbar of field "Text" to true
   set the hScrollbar of field "Text" to true
   set the text of field "Text" to "some words"
   create scrollbar "Bar"
   set the rect of scrollbar "Bar" to 220,160,400,180
   create scrollbar "Scale"
   set the style of scrollbar "Scale" to "scale"
   set the rect of scrollbar "Scale" to 220,190,400,230
   create scrollbar "Progress"
   set the style of scrollbar "Progress" to "progress"
   set the rect of scrollbar "Progress" to 220,240,400,260
   set the defaultStack to the short name of me
end caseControlsBefore

on caseControls
   set the backgroundColor of card 1 of stack "One" to "200,210,220"
   wait 1 millisecond with messages
   set the backgroundColor of card 1 of stack "One" to empty
   disable button "standard" of stack "One"
   wait 1 millisecond with messages
   enable button "standard" of stack "One"
end caseControls

-- And in a handler that goes on: what the system lends to draw a control is given back then
on casePicturesInOneHandlerBefore
   caseControlsBefore
end casePicturesInOneHandlerBefore

on casePicturesInOneHandler
   local tPicture
   export snapshot from card 1 of stack "One" to tPicture as PNG
end casePicturesInOneHandler

on caseEffectsBefore
   openOne "One", "100,100,400,300"
   set the effectRate to 20
end caseEffectsBefore

on caseEffects
   set the defaultStack to "One"
   lock screen for visual effect
   set the backgroundColor of card 1 of stack "One" to "255,0,0"
   unlock screen with visual effect dissolve
   lock screen for visual effect
   set the backgroundColor of card 1 of stack "One" to "0,255,0"
   unlock screen with visual effect wipe left
   set the defaultStack to the short name of me
end caseEffects

on caseTypedBefore
   openOne "One", "100,100,400,300"
   set the typingRate to 1
   create field "Text" in card 1 of stack "One"
end caseTypedBefore

on caseTyped
   set the defaultStack to "One"
   select after text of field "Text"
   type "abc"
   select empty
   put empty into field "Text"
   set the defaultStack to the short name of me
end caseTyped

on casePlayersBefore
   openOne "One", "100,100,400,300"
end casePlayersBefore

on casePlayers
   set the defaultStack to "One"
   create player "Movie"
   set the rect of player "Movie" to 10,10,200,150
   wait 1 millisecond with messages
   delete player "Movie"
   set the defaultStack to the short name of me
end casePlayers

-- The screen and the mouse

on caseCursorsBefore
   local tData
   openOne "One", "100,100,400,300"
   create image "Pointer" in card 1 of stack "One"
   set the width of image "Pointer" of stack "One" to 32
   set the height of image "Pointer" of stack "One" to 32
   repeat 1024 times
      put numToByte(255) & numToByte(200) & numToByte(random(255)) & numToByte(40) after tData
   end repeat
   set the imageData of image "Pointer" of stack "One" to tData
   set the visible of image "Pointer" of stack "One" to false
end caseCursorsBefore

on caseCursors
   set the cursor to watch
   set the cursor to the short id of image "Pointer" of stack "One"
   set the cursor to arrow
   set the cursor to empty
end caseCursors

on caseOwnCursor
   local tId
   create invisible stack "Two"
   create image "Pointer" in card 1 of stack "Two"
   set the width of image "Pointer" of stack "Two" to 16
   set the height of image "Pointer" of stack "Two" to 16
   set the cursor to the short id of image "Pointer" of stack "Two"
   set the cursor to empty
   delete stack "Two"
end caseOwnCursor

on caseScreenshotsBefore
   openOne "One", "100,100,400,300"
end caseScreenshotsBefore

on caseScreenshots
   local tPicture
   export snapshot from rect "50,50,450,350" to tPicture as PNG
   set the defaultStack to "One"
   import snapshot from rect "100,100,200,200"
   delete image 1 of card 1 of stack "One"
   export snapshot from rect "0,0,100,100" of window (the windowId of stack "One") to tPicture as JPEG
   export snapshot from rect "0,0,100,100" of card 1 of stack "One" to tPicture as GIF
   export snapshot from card 1 of stack "One" to tPicture as PNG
   set the defaultStack to the short name of me
end caseScreenshots

on caseBackdropped
   set the backdrop to "0,0,128"
   wait 1 millisecond with messages
   set the backdrop to "none"
end caseBackdropped

on caseCopied
   set the clipboardData["text"] to "some words"
   get the clipboardData["text"]
   set the clipboardData to empty
end caseCopied
