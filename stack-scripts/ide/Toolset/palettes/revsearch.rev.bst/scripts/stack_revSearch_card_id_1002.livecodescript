script "stack_revSearch_card_id_1002"
-- Stack file: ide/Toolset/palettes/revsearch.rev
-- Object: stack "revSearch" > card (id 1002)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

on preOpenCard
   
   #Don't use dividers in option menus on PCs
   if the platform is "MacOS"
   then set the text of btn "Search In" to the cMacOSText of btn "Search In"
   else set the text of btn "Search In" to the cPCText of btn "Search In"
   pass preOpenCard
end preOpenCard

on resizeStack
   local tHilited
   put the hilitedLines of fld "stack" of stack "revSearch" into tHilited
   revUpdateGeometry
   layoutWidth
   
   set the hilitedLines of fld "type" of stack "revSearch" to tHilited
   set the hilitedLines of fld "name" of stack "revSearch" to tHilited
   set the hilitedLines of fld "card" of stack "revSearch" to tHilited
   set the hilitedLines of fld "stack" of stack "revSearch" to tHilited
   set the scroll of fld "type" of stack "revSearch" to the scroll of fld "stack" of stack "revSearch"
   set the scroll of fld "name" of stack "revSearch" to the scroll of fld "stack" of stack "revSearch"
   set the scroll of fld "card" of stack "revSearch" to the scroll of fld "stack" of stack "revSearch"
   set the thumbPosition of sb "results" of stack "revSearch" to the scroll of fld "stack" of stack "revSearch"
end resizeStack

-- OXT-Beyond: the window can be made wider than the 450 pixels that it always
-- had (#793). The Geometry Manager (revUpdateGeometry) has settings for its
-- height alone, so its width is laid out here.

-- The narrowest that the dividers' scripts leave a column
constant kLeastColumn = 40

-- The widths of the columns Type, Name, Card and Stack as the stack has them
-- or as a divider left them, and the right edges of the first three as
-- layoutWidth last set them
local sColumns, sColumnEdges

private command layoutWidth
   local tGained, tEdges
   -- The width laid out so far is where the empty end of the columns' headers
   -- ends (button id 1183, over the scrollbar, whose own width is not the
   -- same on every system)
   put the width of me - the right of button id 1183 of me into tGained
   if tGained is 0 then exit layoutWidth
   
   -- The first time, or when a divider was moved since the last time, the
   -- columns start from what they are now. Otherwise they start from the same
   -- widths again, so a window made wider and narrow again is as it was.
   put the right of button "Type" of me, the right of button "Name" of group "Tabs" of me, the right of button "Card" of me into tEdges
   if tEdges is not sColumnEdges then
      put item 1 of tEdges - the left of button "Type" of me, item 2 of tEdges - item 1 of tEdges, item 3 of tEdges - item 2 of tEdges, \
            the left of scrollbar "Results" of me - item 3 of tEdges into sColumns
   end if
   
   lock screen
   -- These stay at the right edge
   moveSides the long id of button "Search" of me, tGained, tGained
   moveSides the long id of field "Feedback" of me, tGained, tGained
   moveSides the long id of button id 1183 of me, tGained, tGained
   moveSides the long id of scrollbar "Results" of me, tGained, tGained
   moveSides the long id of button "Replace" of me, tGained, tGained
   moveProgress the long id of scrollbar "Progress" of me, tGained
   moveProgress the long id of image "indeterminate" of me, tGained
   -- These reach to it from where they start (a group cuts off what is past
   -- its edge)
   moveSides the long id of field "Search Term" of me, 0, tGained
   moveSides the long id of group "Tabs" of me, 0, tGained
   moveSides the long id of group id 1384 of me, 0, tGained
   moveSides the long id of group "Controls" of me, 0, tGained
   moveSides the long id of field "Item Info" of me, 0, tGained
   moveSides the long id of field "Replace" of me, 0, tGained
   placeColumns columnsInRoom(sColumns, the left of scrollbar "Results" of me - the left of button "Type" of me)
   unlock screen
end layoutWidth

private command moveSides pObject, pLeft, pRight
   local tRect
   put the rect of pObject into tRect
   add pLeft to item 1 of tRect
   add pRight to item 3 of tRect
   set the rect of pObject to tRect
end moveSides

-- What a search shows while it works has its place under the button Search
private command moveProgress pObject, pGained
   local tLoc, tIsThere
   put the cOnScreenLoc of pObject into tLoc
   put the loc of pObject is tLoc into tIsThere
   add pGained to item 1 of tLoc
   set the cOnScreenLoc of pObject to tLoc
   if tIsThere then set the loc of pObject to tLoc
end moveProgress

-- The widths of the four columns in pRoom pixels, from their widths in the
-- room that they had. More room goes to Name, Card and Stack, the same to
-- each: the name of a type is short. In less room these three keep their
-- proportions, none narrower than kLeastColumn (a divider can push the last
-- ones under the scrollbar), and Type gives way once all three are that
-- narrow.
private function columnsInRoom pColumns, pRoom
   local tMore, tRest, tScale, i
   put pRoom - sum(pColumns) into tMore
   if tMore >= 0 then
      add tMore div 3 to item 2 of pColumns
      add tMore div 3 to item 3 of pColumns
      put pRoom - sum(item 1 to 3 of pColumns) into item 4 of pColumns
      return pColumns
   end if
   
   put max(kLeastColumn, item 4 of pColumns) into item 4 of pColumns
   put max(pRoom - item 1 of pColumns, 3 * kLeastColumn) into tRest
   put (tRest - 3 * kLeastColumn) / max(1, sum(item 2 to 4 of pColumns) - 3 * kLeastColumn) into tScale
   repeat with i = 2 to 3
      put kLeastColumn + trunc((item i of pColumns - kLeastColumn) * tScale) into item i of pColumns
   end repeat
   put tRest - item 2 of pColumns - item 3 of pColumns into item 4 of pColumns
   put pRoom - tRest into item 1 of pColumns
   return pColumns
end columnsInRoom

-- Gives the columns' headers, fields and dividers these widths
private command placeColumns pColumns
   local tName, tLeft, tRight, i
   put empty into sColumnEdges
   put the left of button "Type" of me into tLeft
   repeat with i = 1 to 3
      put item i of "Type,Name,Card" into tName
      put tLeft + item i of pColumns into tRight
      set the rect of button tName of group "Tabs" of me to tLeft, the top of button tName of group "Tabs" of me, tRight, the bottom of button tName of group "Tabs" of me
      -- (each field starts on the border of the one before it)
      set the rect of field tName of me to max(tLeft - 2, the left of field "Type" of me), the top of field tName of me, tRight, the bottom of field tName of me
      set the right of button (tName && "Resize") of me to tRight
      put tRight into item i of sColumnEdges
      put tRight into tLeft
   end repeat
   -- The last column ends under the scrollbar. Its header goes on past the
   -- right edge, where the group cuts it off: the dividers' scripts move it
   -- and never widen it, so it is wider than the window, as it always was.
   set the rect of button "Stack" of me to tLeft, the top of button "Stack" of me, tLeft + the width of me + 345, the bottom of button "Stack" of me
   set the rect of field "Stack" of me to tLeft - 2, the top of field "Stack" of me, the left of scrollbar "Results" of me + 1, the bottom of field "Stack" of me
   -- Its lines go on with the object's long id, after a tab that keeps it out
   -- of sight
   set the tabStops of field "Stack" of me to max(1000, the width of field "Stack" of me)
end placeColumns

on returnInField
   -- MM-2011-08-08: Accept return characters in replace field allowing for multiline replace
   if the short name of the target is "Replace" then
      pass returnInField
   end if
   click at the loc of btn "search"
end returnInField

on enterInField 
   click at the loc of btn "search"
end enterInField

command updateScrollbar
   if the formattedHeight of field "Type" of me <= the height of field "Type" of me then
      set the enabled of scrollbar "Results" of me to false
      exit updateScrollbar
   end if
   
   local tThumbPosition
   put the thumbPosition of scrollbar "Results" of me into tThumbPosition
   
   set the enabled of scrollbar "Results" of me to true
   set the startValue of scrollbar "Results" of me to 0
   set the endValue of scrollbar "Results" of me to the formattedHeight of field "Type" of me
   set the thumbSize of scrollbar "Results" of me to the height of field "Type" of me
   set the thumbPosition of scrollbar "Results" of me to tThumbPosition
end updateScrollbar
