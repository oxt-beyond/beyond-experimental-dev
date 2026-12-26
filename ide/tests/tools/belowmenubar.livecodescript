script "ToolsBelowMenuBar"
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

-- OXT-Beyond: the Tools palette's title bar is clear of the menu bar. On
-- Linux the window manager makes the title bar, and KDE's is 36 to 40 tall:
-- it covered the lower edge of the menu bar where 0.2.10 kept the palette's
-- place, so the IDE moves the palette down once it has started
-- (toolsBelowMenuBar in revtools.livecodescript). That it opens at its place
-- and ends on the screen is the tour's to see
-- (tools/ci/ui-tour.livecodescript, tour_tools_place).

-- The menu bar of these: 926 wide, 75 tall, at the top left
constant kBar = "0,0,926,75"

private function __Place pRect, pFrameTop, pBottom, pCanShrink
   dispatch function "toolsRectBelowMenuBar" to stack revIDEPaletteToStackName("tools") \
         with pRect, pFrameTop, kBar, pBottom, pCanShrink
   return the result
end __Place

-- A title bar over the lower edge of the menu bar: the palette moves down by
-- as much as that, and stays as tall as it is where there is room
on TestTitleBarBelowMenuBar
   TestAssert "a title bar of 40", __Place("13,104,213,500", 64, 1000, true) is "13,115,213,511"
   TestAssert "a title bar of 36", __Place("13,104,213,500", 68, 1000, true) is "13,111,213,507"
   TestAssert "the classic look, with room", __Place("13,104,77,500", 64, 1000, false) is "13,115,77,511"
end TestTitleBarBelowMenuBar

-- Where it would end below the screen, the modern look is made less tall,
-- and the classic look, which cannot be, stays
on TestTitleBarNoRoom
   TestAssert "the modern look is made less tall", \
         __Place("13,104,213,1000", 64, 1000, true) is "13,115,213,992"
   TestAssert "the classic look stays", __Place("13,104,77,1000", 64, 1000, false) is "13,104,77,1000"
   TestAssert "a screen with no room for it", __Place("13,104,213,240", 64, 240, true) is "13,104,213,240"
end TestTitleBarNoRoom

-- Everywhere else the palette stays where it is
on TestToolsPlaceStays
   TestAssert "a title bar that is clear of the menu bar", \
         __Place("13,125,213,992", 85, 1000, true) is "13,125,213,992"
   TestAssert "no title bar, right below the menu bar", \
         __Place("0,75,200,900", 75, 1000, true) is "0,75,200,900"
   TestAssert "over the menu bar, where the user put it", \
         __Place("700,30,900,900", 0, 1000, true) is "700,30,900,900"
   TestAssert "beside the menu bar", __Place("930,50,1130,900", 10, 1000, true) is "930,50,1130,900"
   TestAssert "a frame that is not this window's", \
         __Place("13,300,213,900", 16, 1000, true) is "13,300,213,900"
   TestAssert "a frame that is not known", __Place("13,104,213,900", empty, 1000, true) is "13,104,213,900"
   TestAssert "a screen that is not known", __Place("13,104,213,900", 64, empty, true) is "13,104,213,900"
end TestToolsPlaceStays
