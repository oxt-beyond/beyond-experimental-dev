script "ToolsPaintImage"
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

-- OXT-Beyond: when a paint tool is chosen, the Tools palette puts an image to
-- paint on over the front stack's card. With none of the user's stacks open,
-- the front stack is one of the IDE's own, and the image could not be made: a
-- script error that nobody saw. No image is asked for then. The engine makes
-- one itself at the first stroke on a card that has none.

constant kStack = "ToolsPaintImageProbe"
constant kImage = "suitable-paintimage"

local sTools, sDefaultStack

on TestSetup
   put the defaultStack into sDefaultStack
   put the long id of stack (TestGetIDERepositoryPath() & "/Toolset/palettes/tools/revtools.livecodescript") into sTools
end TestSetup

on TestTeardown
   if there is a stack kStack then delete stack kStack
   set the tNewImgCmd of sTools to empty
   set the defaultStack to sDefaultStack
end TestTeardown

-- What choosing a paint tool does about the image: the palette's two
-- handlers, the second a moment after the first. Returns the script error, or
-- empty
private function __Choose
   local tError
   try
      dispatch function "hCreateSuitableImage" to sTools with "brush tool"
      send "tDoImgCmd" to sTools
   catch tError
      return tError
   end try
   return empty
end __Choose

-- When nothing of the user's is open, the IDE's menu bar is in front, which
-- is locked and takes no image. The window in front here gets the mark by
-- which the IDE knows a window of its own once it is open: with the mark, it
-- would open behind a stack that is open already.
on TestPaintToolWithOnlyTheIDE
   local tError
   create stack kStack
   go stack kStack
   set the _ideoverride of stack kStack to true
   TestAssert "the IDE's window is in front", the short name of the topStack is kStack and revIDEStackNameIsIDEStack(kStack)
   put __Choose() into tError
   TestAssert "no script error", tError is empty
   if tError is not empty then TestDiagnostic line 1 to 3 of tError
   TestAssert "nothing is left to be done", the tNewImgCmd of sTools is empty
   TestAssert "the window has no image", the number of images of stack kStack is 0
end TestPaintToolWithOnlyTheIDE

on TestPaintToolWithAStackOfTheUsers
   create stack kStack
   set the rect of stack kStack to 100,100,340,280
   set the defaultStack to kStack
   create button "On top"
   set the defaultStack to sDefaultStack
   go stack kStack
   TestAssert "the user's stack is in front", the short name of the topStack is kStack

   get __Choose()
   TestAssert "the card has an image to paint on", it is empty and there is an image kImage of stack kStack
   TestAssert "the image is as large as the card", the rect of image kImage of stack kStack is "0,0,240,180"
   TestAssert "the image is behind the rest", the layer of image kImage of stack kStack is 1

   get __Choose()
   TestAssert "a second choice makes no second image", it is empty and the number of images of stack kStack is 1
end TestPaintToolWithAStackOfTheUsers
