script "revStandaloneProgress"
-- OXT-Beyond: what the standalone builder is doing now, while it builds. The
-- builder says it through Standalone Settings (oxtUpdateStandaloneProgress),
-- and closes this window when it is done (oxtStandaloneProgressFinished in
-- revSBLibrary).
--
-- The builder works with messages locked, so nothing here counts on
-- preOpenStack. It is made with revToolKit, which is its behavior.

constant kWidth = 440
constant kHeight = 112
constant kSide = 20
-- How long the part is that goes along the line, and how often it moves
constant kPart = 90
constant kStep = 60

-- Where that part is, and the message that moves it
local sAt, sNext

on preOpenStack
   spBuild
end preOpenStack

on openStack
   tkOpened
end openStack

on closeStack
   cancel sNext
   put empty into sNext
   tkClosed
end closeStack

-- Shows pMessage, and opens the window if it is closed
command oxtShowProgress pMessage
   local tLocked, tSaved
   -- (the builder has a stack of its own in front, and the kit draws in the
   -- defaultStack)
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   if the mode of me is 0 then
      put the lockMessages into tLocked
      lock messages
      spBuild
      modeless me
      set the lockMessages to tLocked
   end if
   set the text of field "message" of me to tkFit(pMessage, kWidth - 2 * kSide, the long id of field "message" of me)
   if sNext is empty or sNext is not among the items of spPending() then
      spMove
   end if
   if there is a stack tSaved then
      set the defaultStack to tSaved
   end if
end oxtShowProgress

private command spBuild
   local tRect
   oxtIDEUseKit the long id of me, "revToolKit"
   set the label of me to "Building"
   if the mode of me is not 0 then
      put the rect of me into tRect
   end if
   tkOpen tRect, kWidth, kHeight, kWidth, kHeight
   set the resizable of me to false
end spBuild

-- The ids of the messages that wait
private function spPending
   local tLine, tIds
   repeat for each line tLine in the pendingMessages
      put item 1 of tLine & comma after tIds
   end repeat
   return tIds
end spPending

on tkBuild
   -- (the first field: older scripts put the words into field 1)
   tkLabel "message", empty, 13, "text"
   tkHeader "Building your application", "hammer"
   get lkBox("line", lkR(kSide, 90, kWidth - kSide, 94), lkColor("line"), 4, empty)
   get lkBox("part", lkR(kSide, 90, kSide + kPart, 94), tkAccent(), 4, empty)
   put 0 into sAt
end tkBuild

on tkLayout
   tkPlaceHeader the width of me, kSide
   tkPlace "message", kSide, 64, the width of me - 2 * kSide, 20
end tkLayout

-- The part goes along the line for as long as the window is open
on spMove
   local tRoom, tLeft
   if the mode of me is 0 then
      put empty into sNext
      exit spMove
   end if
   put kWidth - 2 * kSide - kPart into tRoom
   put (sAt + 12) mod (2 * tRoom) into sAt
   put sAt into tLeft
   if tLeft > tRoom then
      put 2 * tRoom - tLeft into tLeft
   end if
   set the left of graphic "part" of me to kSide + tLeft
   send "spMove" to me in kStep milliseconds
   put the result into sNext
end spMove
