script "CoreInterfaceStackWindows"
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

-- The windows of stacks on a desktop, as a script sees them. What is on the
-- screen, and what a user does with a window, is for tools/ci/window_check.py.

constant kRect = "200,150,500,350"
-- (how long a system may take to do what it is asked for)
constant kMoment = 200

on TestSetup
   TestSkipIfNot "desktop"
   TestSkipIfNot "ui"
end TestSetup

on TestTearDown
   local tName
   set the statusIcon to 0
   set the statusIconMenu to empty
   repeat for each item tName in "StackWindow,StackWindowApp"
      if there is a stack tName then
         delete stack tName
      end if
   end repeat
end TestTearDown

private command _OpenWindow
   create stack "StackWindow"
   set the rect of stack "StackWindow" to kRect
   wait kMoment milliseconds with messages
end _OpenWindow

private function _Frame
   return the effective rect of stack "StackWindow"
end _Frame

private function _FrameWidth
   local tFrame
   put _Frame() into tFrame
   return item 3 of tFrame - item 1 of tFrame
end _FrameWidth

-- (it was that of the size the stack had before, or that of its card without the
-- scale, until the screen was unlocked)
on TestEffectiveRectWhileTheScreenIsLocked
   local tScale, tFrame
   _OpenWindow
   repeat for each item tScale in "2,1.5,0.5,1"
      lock screen
      set the scaleFactor of stack "StackWindow" to tScale
      put _Frame() into tFrame
      unlock screen
      TestAssertIs "while the screen is locked, scaleFactor" && tScale, tFrame, _Frame()
      wait kMoment milliseconds with messages
      TestAssertIs "and on the screen, scaleFactor" && tScale, _Frame(), tFrame
   end repeat

   lock screen
   set the rect of stack "StackWindow" to 220,170,420,320
   put _Frame() into tFrame
   unlock screen
   TestAssertIs "while the screen is locked, another rect", tFrame, _Frame()
   wait kMoment milliseconds with messages
   TestAssertIs "and on the screen, another rect", _Frame(), tFrame
end TestEffectiveRectWhileTheScreenIsLocked

-- (the stack stayed where it was on Windows)
on TestRectSetToTheEffectiveRect
   local tFrame
   _OpenWindow
   put _Frame() into tFrame
   set the rect of stack "StackWindow" to tFrame
   wait kMoment milliseconds with messages
   TestAssertIs "the rect", the rect of stack "StackWindow", tFrame
   if the platform is "Win32" then
      TestAssert "and its frame is around it", _Frame() is not tFrame
   end if
end TestRectSetToTheEffectiveRect

-- (a window that was made translucent was made with the stack's rect for its place on
-- the screen on Windows, which is not the same with a scale)
on TestBlendLevelLeavesTheWindowWhereItIs
   local tScale, tLevel, tRect, tFrame
   _OpenWindow
   repeat for each item tScale in "1,1.5"
      set the scaleFactor of stack "StackWindow" to tScale
      wait kMoment milliseconds with messages
      put the rect of stack "StackWindow" into tRect
      put _Frame() into tFrame
      repeat for each item tLevel in "50,90,0"
         set the blendLevel of stack "StackWindow" to tLevel
         wait kMoment milliseconds with messages
         TestAssertIs "the rect, scaleFactor" && tScale & ", blendLevel" && tLevel, \
               the rect of stack "StackWindow", tRect
         TestAssertIs "its frame, scaleFactor" && tScale & ", blendLevel" && tLevel, _Frame(), tFrame
      end repeat
   end repeat
end TestBlendLevelLeavesTheWindowWhereItIs

-- (a stack that a script gave a rect while it was full screen stayed as large as the
-- screen, and was saved so. With a fullscreenMode a stack has a rect of its own, which a
-- script can change, in full screen too)
on TestRectAfterFullScreen
   local tMode, tFile, tRect
   put the temporary folder & slash & "stack-windows-" & random(1000000) & ".livecode" into tFile
   repeat for each item tMode in "none,letterbox"
      _OpenWindow
      put kRect into tRect
      if tMode is not "none" then
         set the fullscreenMode of stack "StackWindow" to tMode
      end if
      set the fullscreen of stack "StackWindow" to true
      wait kMoment milliseconds with messages
      set the fullscreen of stack "StackWindow" to false
      wait kMoment milliseconds with messages
      TestAssertIs "after full screen, mode" && tMode, the rect of stack "StackWindow", tRect

      set the fullscreen of stack "StackWindow" to true
      wait kMoment milliseconds with messages
      set the rect of stack "StackWindow" to 100,100,300,250
      wait kMoment milliseconds with messages
      if tMode is not "none" then
         put "100,100,300,250" into tRect
      end if
      save stack "StackWindow" as tFile
      set the fullscreen of stack "StackWindow" to false
      wait kMoment milliseconds with messages
      TestAssertIs "given another rect in full screen, and after that, mode" && tMode, \
            the rect of stack "StackWindow", tRect
      delete stack "StackWindow"
      TestAssertIs "saved in full screen, mode" && tMode, the rect of stack tFile, tRect
      delete stack tFile
      delete file tFile
   end repeat
end TestRectAfterFullScreen

-- (it stayed as large as the screen)
on TestRectOfAStackClosedInFullScreen
   _OpenWindow
   set the fullscreen of stack "StackWindow" to true
   wait kMoment milliseconds with messages
   close stack "StackWindow"
   set the fullscreen of stack "StackWindow" to false
   TestAssertIs "closed in full screen, and not full screen any more", the rect of stack "StackWindow", kRect
   open stack "StackWindow"
   wait kMoment milliseconds with messages
   TestAssertIs "and open again", the rect of stack "StackWindow", kRect
   TestAssert "in a window", the effective rect of stack "StackWindow" is not the screenRect
end TestRectOfAStackClosedInFullScreen

-- (on a Mac, a stack that was full screen when it opened stays in a window as large as
-- the screen when it leaves full screen, until a script gives it a rect or it opens
-- again. Elsewhere it has the window for its rect at once)
on TestWindowOfAStackThatOpenedInFullScreen
   local tHow, tWidth
   repeat for each item tHow in "closed,preOpenStack"
      _OpenWindow
      close stack "StackWindow"
      if tHow is "preOpenStack" then
         set the script of stack "StackWindow" to "on preOpenStack" & return & \
               "set the fullscreen of me to true" & return & "end preOpenStack"
      else
         set the fullscreen of stack "StackWindow" to true
      end if
      open stack "StackWindow"
      wait kMoment milliseconds with messages
      TestAssert "as large as the screen," && tHow, _FrameWidth() >= item 3 of the screenRect

      set the fullscreen of stack "StackWindow" to false
      wait kMoment milliseconds with messages
      TestAssertIs "its rect after full screen," && tHow, the rect of stack "StackWindow", kRect
      put _FrameWidth() into tWidth
      if the platform is "MacOS" then
         TestAssert "its window is as large as the screen," && tHow, tWidth >= item 3 of the screenRect
      else
         TestAssert "its window has the rect," && tHow, tWidth < 400
      end if

      set the script of stack "StackWindow" to empty
      close stack "StackWindow"
      open stack "StackWindow"
      wait kMoment milliseconds with messages
      TestAssert "in a window for its rect when it opens again," && tHow, _FrameWidth() < 400
      delete stack "StackWindow"
   end repeat
end TestWindowOfAStackThatOpenedInFullScreen

-- (one that a script gives a rect while it is full screen has a window for its own rect
-- afterwards, on a Mac too)
on TestRectGivenToAStackThatOpenedInFullScreen
   _OpenWindow
   close stack "StackWindow"
   set the fullscreen of stack "StackWindow" to true
   open stack "StackWindow"
   wait kMoment milliseconds with messages
   set the rect of stack "StackWindow" to 100,100,300,250
   wait kMoment milliseconds with messages
   set the fullscreen of stack "StackWindow" to false
   wait kMoment milliseconds with messages
   TestAssertIs "its rect", the rect of stack "StackWindow", kRect
   TestAssert "its window", _FrameWidth() < 400
end TestRectGivenToAStackThatOpenedInFullScreen

-- (a closed stack keeps its window, which had the old frame when the stack opened again)
on TestDecorationsOfAClosedStack
   TestSkipIf "platform", "Linux" -- (a frame is made by a window manager, and tests have none)
   _OpenWindow
   TestAssert "it has a frame", _Frame() is not kRect
   close stack "StackWindow"
   set the decorations of stack "StackWindow" to empty
   open stack "StackWindow"
   wait kMoment milliseconds with messages
   TestAssertIs "without decorations", _Frame(), the rect of stack "StackWindow"
   close stack "StackWindow"
   set the decorations of stack "StackWindow" to "default"
   open stack "StackWindow"
   wait kMoment milliseconds with messages
   TestAssert "and with them", _Frame() is not the rect of stack "StackWindow"
end TestDecorationsOfAClosedStack

-- (Windows: the app ended with one that is minimized)
on TestIgnoreMouseEventsOfAStackWithoutAWindowToSee
   local tHow
   repeat for each item tHow in "closed,minimized"
      _OpenWindow
      if tHow is "closed" then
         close stack "StackWindow"
      else
         set the iconic of stack "StackWindow" to true
      end if
      wait kMoment milliseconds with messages
      set the ignoreMouseEvents of stack "StackWindow" to true
      TestAssertIs tHow, the ignoreMouseEvents of stack "StackWindow", true
      if tHow is "closed" then
         go stack "StackWindow"
      else
         set the iconic of stack "StackWindow" to false
      end if
      wait kMoment milliseconds with messages
      TestAssertIs tHow & ", and on the screen again", the rect of stack "StackWindow", kRect
      set the ignoreMouseEvents of stack "StackWindow" to false
      delete stack "StackWindow"
   end repeat
end TestIgnoreMouseEventsOfAStackWithoutAWindowToSee

-- (the memory of the shape was given back in another way than it was taken, which the run
-- with AddressSanitizer reports)
on TestWindowShapeOfAnImage
   local tAlpha, tAlphas, tShape, tShapes
   _OpenWindow
   set the defaultStack to "StackWindow"
   repeat with tShape = 1 to 2
      put empty into tAlpha
      repeat 150
         put numToByte(255) after tAlpha
      end repeat
      repeat 150
         put numToByte(tShape - 1) after tAlpha
      end repeat
      put empty into tAlphas
      repeat 200
         put tAlpha after tAlphas
      end repeat
      create invisible image
      set the rect of it to 0,0,300,200
      set the alphaData of it to tAlphas
      put the id of it into item tShape of tShapes
   end repeat
   repeat for each item tShape in tShapes & ",0," & item 1 of tShapes
      set the windowShape of stack "StackWindow" to tShape
      wait kMoment milliseconds with messages
      TestAssertIs "the windowShape", the windowShape of stack "StackWindow", tShape
      TestAssertIs "the stack stays where it is", the rect of stack "StackWindow", kRect
   end repeat
   close stack "StackWindow"
   wait kMoment milliseconds with messages
   go stack "StackWindow"
   wait kMoment milliseconds with messages
   TestAssertIs "opened again, the windowShape", the windowShape of stack "StackWindow", item 1 of tShapes
   TestAssertIs "opened again, the rect", the rect of stack "StackWindow", kRect
end TestWindowShapeOfAnImage

-- (its places on the way came back from the window manager as if a user had moved it)
on TestManySmallSteps
   local tWait, tScript
   _OpenWindow
   put "on moveStack" & return & "set the uMoves of me to the uMoves of me + 1" & return & \
         "end moveStack" & return into tScript
   put "on resizeStack" & return & "set the uSizes of me to the uSizes of me + 1" & return & \
         "end resizeStack" & return after tScript
   set the script of stack "StackWindow" to tScript
   repeat for each item tWait in "0,1"
      set the rect of stack "StackWindow" to kRect
      wait kMoment milliseconds with messages
      set the uMoves of stack "StackWindow" to 0
      set the uSizes of stack "StackWindow" to 0
      repeat 100
         set the left of stack "StackWindow" to the left of stack "StackWindow" + 1
         wait tWait milliseconds with messages
      end repeat
      wait kMoment milliseconds with messages
      TestAssertIs "moved in 100 steps, waiting" && tWait && "ms", the rect of stack "StackWindow", "300,150,600,350"
      TestAssertIs "without a resizeStack", the uSizes of stack "StackWindow", 0
      repeat 100
         set the width of stack "StackWindow" to the width of stack "StackWindow" + 1
         wait tWait milliseconds with messages
      end repeat
      wait kMoment milliseconds with messages
      TestAssertIs "widened in 100 steps, waiting" && tWait && "ms", the width of stack "StackWindow", 400
      TestAssertIs "each with one resizeStack", the uSizes of stack "StackWindow", 100
   end repeat
end TestManySmallSteps

-- The last rows of a window that is higher than 32767 pixels are further down than an
-- integer of 16 bits goes. When they had to be drawn together with others, as when a
-- handler of the resizeStack changes something, the engine ended.
on TestAWindowThatIsVeryHigh
   if the platform is not "Linux" then
      TestSkip "drawing a window that is very high", "only a window on Linux is drawn so"
      exit TestAWindowThatIsVeryHigh
   end if
   create stack "StackWindow"
   set the rect of stack "StackWindow" to kRect
   create button "Mover" in card 1 of stack "StackWindow"
   set the script of stack "StackWindow" to "on resizeStack" & return & \
         "set the topLeft of button 1 of me to 10,10 + random(200)" & return & "end resizeStack" & return & \
         "on moveStack" & return & "set the topLeft of button 1 of me to 20,10 + random(200)" & return & \
         "end moveStack" & return
   wait kMoment milliseconds with messages
   -- (Its last three rows are on the screen)
   set the rect of stack "StackWindow" to 3,-32768,103,3
   wait kMoment milliseconds with messages
   set the rect of stack "StackWindow" to kRect
   wait kMoment milliseconds with messages
   set the rect of stack "StackWindow" to 3,-32768,103,3
   wait kMoment milliseconds with messages
   TestAssertIs "it is as high as it was made", the height of stack "StackWindow", 32771
end TestAWindowThatIsVeryHigh

-- (it came where the mouse was, though the script gave it a place. In an engine of its
-- own, as the menu stays attached to the object that opens it until the mouse is clicked)
on TestPopupStackAtAPlace
   TestSkipIfNot "shell"
   TestSkipIf "standalone"
   local tStack, tFile
   put the effective filename of me into tStack
   set the itemDelimiter to slash
   put "_stack-windows.livecodescript" into item -1 of tStack
   set the itemDelimiter to comma
   put the temporary folder & slash & "stack-windows-" & random(1000000) & ".txt" into tFile
   TestRunStack empty, tStack, quote & tFile & quote
   TestDiagnostic "the engine said:" && the result
   TestAssertIs "at that place of the stack that opened it", URL ("file:" & tFile), \
         "mouseStack" && quote & quote & ", mode 8, at 240,180"
   delete file tFile
end TestPopupStackAtAPlace

-- An app that a script minimized ends when its last stack closes. (It went on, without
-- a window. It is a stack from a file, as an engine that was started with a script file
-- does not end by itself.)
on TestMinimizedAppEndsWithItsLastStack
   TestSkipIfNot "shell"
   TestSkipIf "standalone"
   local tFile, tLog, tScript, tEngine, tCommand, tIconic, tStart, tEnd
   put the temporary folder & slash & "stack-windows-" & random(1000000) into tLog
   put tLog & ".livecode" into tFile
   put ".txt" after tLog
   create stack "StackWindowApp"
   set the rect of stack "StackWindowApp" to kRect
   put "on openStack" & return & "send" && quote & "minimizeIt" & quote && "to me in 200 milliseconds" & return & \
         "end openStack" & return into tScript
   put "on minimizeIt" & return & "set the iconic of me to the uIconic of me" & return & \
         "send" && quote & "closeIt" & quote && "to me in 200 milliseconds" & return & \
         "end minimizeIt" & return after tScript
   put "on closeIt" & return & "close me" & return & "end closeIt" & return after tScript
   put "on shutDown" & return & "put the iconic of me into URL the uLog of me" & return & \
         "pass shutDown" & return & "end shutDown" & return after tScript
   set the script of stack "StackWindowApp" to tScript
   set the uLog of stack "StackWindowApp" to "file:" & tLog
   set the itemDelimiter to ":"
   put item 2 to -1 of the address into tEngine
   set the itemDelimiter to comma
   put quote & tEngine & quote && quote & tFile & quote into tCommand
   repeat for each item tIconic in "false,true"
      set the uIconic of stack "StackWindowApp" to tIconic
      lock messages
      save stack "StackWindowApp" as tFile
      unlock messages
      TestAssertIs "the app is saved", the result, empty
      open process tCommand for neither
      put the milliseconds into tStart
      repeat until there is a file tLog or the milliseconds - tStart > 10000
         wait 50 milliseconds with messages
      end repeat
      TestAssert "it ends, its iconic" && tIconic, there is a file tLog
      kill process tCommand
      close process tCommand
      delete file tLog
      delete file tFile
   end repeat
end TestMinimizedAppEndsWithItsLastStack

-- (setting the menu anew frees the one before it. On 64-bit Windows the engine kept
-- half of the address of each item's tag, and freed what was at the other half: it
-- ended there and then)
on TestStatusIconMenuSetAnew
   local tMenu, tPicture
   _OpenWindow
   set the defaultStack to "StackWindow"
   create image "Icon"
   set the rect of image "Icon" to 0,0,32,32
   repeat 32 * 32 times
      put numToByte(0) & numToByte(200) & numToByte(40) & numToByte(40) after tPicture
   end repeat
   set the imageData of image "Icon" to tPicture
   put "First|one" & return & "-" & return & "More|more" & return & tab & "Inside|in" & return & \
         tab & "(Greyed" & return & "Last" into tMenu
   set the statusIconMenu to tMenu
   set the statusIcon to the id of image "Icon"
   TestAssertIs "the icon", the statusIcon, the id of image "Icon"
   repeat 3 times
      set the statusIconMenu to tMenu & return & "Another|another"
      set the statusIconMenu to tMenu
   end repeat
   TestAssertIs "the menu", the statusIconMenu, tMenu
   set the statusIcon to 0
   TestAssertIs "the icon taken away", the statusIcon, 0
end TestStatusIconMenuSetAnew
