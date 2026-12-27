script "SearchWiderWindow"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- OXT-Beyond: Find and Replace (the stack revSearch of Toolset/palettes)
-- can be made wider than the 450 pixels that it always had (#793). Its
-- results' columns grow with it, what is at its right edge stays there,
-- nothing that it keeps out of sight comes into view, and as narrow again as
-- it was, every control is where it was.

constant kNarrow = 450

local sStack, sCard

-- (the window stays in memory when it is closed, with the width that it had,
-- so each test takes it from its file)
on TestSetup
   put revIDEPaletteToStackName("search") into sStack
   if sStack is among the lines of the mainStacks then delete stack sStack
   __Open
end TestSetup

private command __Open
   revIDEOpenPalette "search"
   wait 300 milliseconds with messages
   put the long id of card 1 of stack sStack into sCard
end __Open

on TestTeardown
   if sStack is not empty and there is a stack sStack then close stack sStack
end TestTeardown

-- Makes the window this wide, and waits until its card has laid itself out
private command __SetWidth pWidth
   set the width of stack sStack to pWidth
   repeat 60 times
      wait 20 milliseconds with messages
      if the right of button "Search" of sCard is pWidth - 28 then exit repeat
   end repeat
end __SetWidth

-- The widths of the columns Type, Name, Card and Stack
private function __Columns
   return the width of button "Type" of sCard, \
         the width of button "Name" of group "Tabs" of sCard, \
         the width of button "Card" of sCard, \
         the left of scrollbar "Results" of sCard - the left of button "Stack" of sCard
end __Columns

-- The columns whose field or divider is not under its header, or whose
-- header does not start where the one before it ends
private function __ColumnsOutOfLine
   local tName, tEdge, tFaults
   put the left of button "Type" of sCard into tEdge
   repeat for each item tName in "Type,Name,Card"
      if the left of button tName of group "Tabs" of sCard is not tEdge then put tName && "header" & return after tFaults
      put the right of button tName of group "Tabs" of sCard into tEdge
      if the right of field tName of sCard is not tEdge then put tName && "field" & return after tFaults
      if the right of button (tName && "Resize") of sCard is not tEdge then put tName && "divider" & return after tFaults
   end repeat
   if the left of button "Stack" of sCard is not tEdge then put "Stack header" & return after tFaults
   if the right of button "Stack" of sCard < the width of sCard then put "Stack header's end" & return after tFaults
   if the left of field "Stack" of sCard is not tEdge - 2 then put "Stack field" & return after tFaults
   if the right of field "Stack" of sCard < the left of scrollbar "Results" of sCard then put "Stack field's end" & return after tFaults
   return tFaults
end __ColumnsOutOfLine

-- Every control's rectangle, a line for each
private function __Rects
   local tRects, i
   repeat with i = 1 to the number of controls of sCard
      put the name of control i of sCard && the rect of control i of sCard & return after tRects
   end repeat
   return tRects
end __Rects

-- The controls of the card itself that the window shows some of, a line for
-- each (a group cuts off what is outside it)
private function __Shown
   local tShown, tRect, i
   repeat with i = 1 to the number of controls of sCard
      if word 1 of the owner of control i of sCard is not "card" then next repeat
      if not the visible of control i of sCard then next repeat
      put the rect of control i of sCard into tRect
      if item 1 of tRect < the width of sCard and item 3 of tRect > 0 and \
            item 2 of tRect < the height of sCard and item 4 of tRect > 0 then
         put the id of control i of sCard && the short name of control i of sCard & return after tShown
      end if
   end repeat
   return tShown
end __Shown

on TestItCanBeMadeWider
   TestAssert "it opens 450 pixels wide", the width of stack sStack is kNarrow
   TestAssert "it is never narrower", the minWidth of stack sStack is kNarrow
   TestAssert "it can be as wide as any window", the maxWidth of stack sStack is 65535
   TestAssert "its height is free, as it was", the maxHeight of stack sStack is 65535
end TestItCanBeMadeWider

on TestTheColumnsGrow
   local tBefore, tAfter
   put __Columns() into tBefore
   TestAssert "at 450 pixels the columns have the widths they always had", tBefore is "118,113,138,66"
   TestAssert "at 450 pixels they are in line", __ColumnsOutOfLine() is empty

   __SetWidth 900
   put __Columns() into tAfter
   TestDiagnostic "at 900 pixels:" && tAfter && __ColumnsOutOfLine()
   TestAssert "at 900 pixels Name, Card and Stack are 150 wider, Type is as it was", tAfter is "118,263,288,216"
   TestAssert "at 900 pixels they are in line", __ColumnsOutOfLine() is empty

   __SetWidth 3800
   TestDiagnostic "at 3800 pixels:" && __Columns() && __ColumnsOutOfLine()
   TestAssert "at 3800 pixels they are in line", __ColumnsOutOfLine() is empty
   TestAssert "an object's long id, after a tab in the column Stack, stays out of sight", \
         the tabStops of field "Stack" of sCard >= the width of field "Stack" of sCard
end TestTheColumnsGrow

on TestWhatIsAtTheRightEdgeStaysThere
   local tObject, tBefore, tAfter
   repeat for each item tObject in "button 'Search',field 'Feedback',scrollbar 'Results',button 'Replace',field 'Search Term',field 'Replace',field 'Item Info'"
      replace "'" with quote in tObject
      put tObject & comma & the left of (tObject && "of" && sCard) & comma & kNarrow - the right of (tObject && "of" && sCard) & return after tBefore
   end repeat

   __SetWidth 900
   repeat for each line tObject in tBefore
      put item 1 of tObject & comma & the left of (item 1 of tObject && "of" && sCard) & comma & 900 - the right of (item 1 of tObject && "of" && sCard) into tAfter
      TestDiagnostic "before:" && tObject & "; at 900 pixels:" && tAfter
      TestAssert item 1 of tObject && "ends as far from the right edge as it did", item 3 of tAfter is item 3 of tObject
      if item 1 of tObject begins with "field" and "Feedback" is not in item 1 of tObject then
         TestAssert item 1 of tObject && "starts where it did, and is longer", item 2 of tAfter is item 2 of tObject
      else
         TestAssert item 1 of tObject && "moved with the edge", item 2 of tAfter is item 2 of tObject + 450
      end if
   end repeat
end TestWhatIsAtTheRightEdgeStaysThere

on TestNarrowAgainItIsAsItWas
   local tBefore, tWidth
   put __Rects() into tBefore
   __SetWidth 1300
   TestAssert "at 1300 pixels it is laid out for them", __Rects() is not tBefore
   __SetWidth kNarrow
   TestAssert "wide and narrow again, every control is where it was", __Rects() is tBefore

   -- as when its edge is dragged
   repeat for each item tWidth in "451,463,502,559,611,687,640,583,517,470,452"
      __SetWidth tWidth
   end repeat
   __SetWidth kNarrow
   TestAssert "through many widths and back, every control is where it was", __Rects() is tBefore

   -- its height alone, as always
   set the height of stack sStack to the height of stack sStack + 100
   wait 200 milliseconds with messages
   set the height of stack sStack to the height of stack sStack - 100
   wait 200 milliseconds with messages
   TestAssert "higher and back, every control is where it was", __Rects() is tBefore
end TestNarrowAgainItIsAsItWas

on TestItComesBackAsItWasClosed
   local tRects
   __SetWidth 900
   put __Rects() into tRects
   close stack sStack
   wait 100 milliseconds with messages
   __Open
   TestAssert "closed and opened again, it is as wide as it was", the width of stack sStack is 900
   TestAssert "and every control is where it was", __Rects() is tRects
end TestItComesBackAsItWasClosed

on TestNothingKeptOutOfSightComesIntoView
   local tNarrow
   put __Shown() into tNarrow
   TestDiagnostic "at 450 pixels:" && tNarrow
   -- (the furthest of what was kept to the right of the window was at 1059)
   __SetWidth 1400
   TestDiagnostic "at 1400 pixels:" && __Shown()
   TestAssert "at 1400 pixels it shows the controls that it shows at 450", __Shown() is tNarrow
end TestNothingKeptOutOfSightComesIntoView

on TestASearchShowsItsProgressUnderTheButton
   local tBar, tArrows
   put "scrollbar" && quote & "Progress" & quote && "of" && sCard into tBar
   put "image" && quote & "indeterminate" & quote && "of" && sCard into tArrows
   TestAssert "between searches the bar waits left of the window", the right of tBar < 0
   TestAssert "and so do the arrows", the right of tArrows < 0
   TestAssert "at 450 pixels the bar's place is where it always was", the cOnScreenLoc of tBar is "356,85"
   TestAssert "at 450 pixels so is the arrows'", the cOnScreenLoc of tArrows is "378,78"

   __SetWidth 900
   TestAssert "at 900 pixels the bar's place moved with the button Find", the cOnScreenLoc of tBar is "806,85"
   TestAssert "at 900 pixels so did the arrows'", the cOnScreenLoc of tArrows is "828,78"
   TestAssert "at 900 pixels between searches the bar waits left of the window", the right of tBar < 0

   -- one that shows moves along
   set the loc of tBar to the cOnScreenLoc of tBar
   __SetWidth 700
   TestAssert "a bar that shows moves with its place", the loc of tBar is "606,85"
end TestASearchShowsItsProgressUnderTheButton

-- Moves a column's divider until its right edge is at pRight, with the
-- messages that a drag of it sends (its script takes the distance that it
-- keeps from the pointer from where the pointer is at the mouseDown)
private command __DragDivider pName, pRight
   local tDefault, tDivider, tPointer
   put the defaultStack into tDefault
   set the defaultStack to sStack
   put the long id of button (pName && "Resize") of sCard into tDivider
   put the mouseH into tPointer
   send "mouseDown 1" to tDivider
   send "mouseMove" && tPointer + pRight - the right of tDivider to tDivider
   send "mouseUp 1" to tDivider
   set the defaultStack to tDefault
   -- (the IDE's own mouseDown locks the screen until the next event)
   repeat 10 times
      if not the lockScreen then exit repeat
      unlock screen
   end repeat
end __DragDivider

on TestADividerThatWasMovedIsKept
   local tMoved
   __DragDivider "Name", 270
   put __Columns() into tMoved
   TestDiagnostic "Name's divider moved to 270:" && tMoved
   TestAssert "the divider moves its column", tMoved is "118,153,138,26"
   __SetWidth 750
   TestDiagnostic "at 750 pixels:" && __Columns() && __ColumnsOutOfLine()
   TestAssert "wider, the columns grow from there", __Columns() is "118,253,238,126" and __ColumnsOutOfLine() is empty
   __SetWidth kNarrow
   TestDiagnostic "at 450 pixels again:" && __Columns()
   TestAssert "narrow again, the columns are as the divider left them", __Columns() is tMoved and __ColumnsOutOfLine() is empty
end TestADividerThatWasMovedIsKept

on TestNarrowNoColumnIsLost
   local tColumn, tNarrowest
   __SetWidth 1000
   __DragDivider "Name", 700
   TestDiagnostic "at 1000 pixels, Name's divider moved to 700:" && __Columns()
   TestAssert "the divider moves its column", item 2 of __Columns() is 583
   __SetWidth kNarrow
   TestDiagnostic "at 450 pixels:" && __Columns() && __ColumnsOutOfLine()
   put 1000 into tNarrowest
   repeat for each item tColumn in __Columns()
      put min(tColumn, tNarrowest) into tNarrowest
   end repeat
   TestAssert "every column shows, none narrower than a divider leaves one", tNarrowest >= 40
   TestAssert "Type is as it was", item 1 of __Columns() is 118
   TestAssert "they fill the window", sum(__Columns()) is 435 and __ColumnsOutOfLine() is empty

   -- Type wider than all the room there is at 450 pixels
   __SetWidth 1000
   __DragDivider "Type", 800
   TestAssert "the divider moves the column Type", item 1 of __Columns() is 801
   __SetWidth kNarrow
   TestDiagnostic "at 450 pixels, after Type was 801:" && __Columns() && __ColumnsOutOfLine()
   TestAssert "Type gives way, and the others show", __Columns() is "315,40,40,40"
end TestNarrowNoColumnIsLost
