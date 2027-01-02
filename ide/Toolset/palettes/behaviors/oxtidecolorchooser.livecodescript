script "oxtIDEColorChooser"
-- OXT-Beyond Experimental: the chooser of the IDE's colour: a swatch for
-- each choice with its name under it, and one for a colour of the user's
-- own. It is made in a group of any window, whose behavior this stack is:
--
--    oxtIDEColorChooser the long id of group "colors", "24,80,384,220"
--
-- (oxtIDEColorChooserHeight says how high that is for a width.) A click on
-- a swatch draws the IDE in its colour. So does the keyboard: Tab comes to
-- the swatches, the arrow keys go from one to the next, and Space or Return
-- chooses. The window does nothing for that: the chooser hears of every
-- choice, its own and one made anywhere else, and marks it.
--
-- Where there is little room it is small: smaller swatches, and the names
-- only as their tooltips. The window then says the name of the choice made
-- itself (oxtIDELookAccentLabel), as colours alone do not tell everyone.
--
-- What is in the group, for a choice called Teal: graphic "swatch_Teal",
-- field "name_Teal" (not in a small one), and over both button "pick_Teal",
-- which is what is clicked. Once each: graphic "ring" and "tick" on the
-- choice made, graphic "over" round the one that the pointer is on, and
-- "focus" round the one that the keyboard is at.
--
-- The colours and their names are the library's (oxtIDEColors). It is a
-- behavior, and not handlers of that library, so that a click goes no
-- further than the group, in a window whose scripts answer clicks too.

-- How many choices there are, and how many go in a row: as many of these
-- as there is room for
constant kChoices = 12
constant kColumns = "12,6,4,3,2"

-- The sizes, for a chooser and for a small one: the swatch, from it to the
-- outside of its ring, how high a choice is with its name, from one row to
-- the next, and the narrowest that a choice can be (the longest name goes
-- into it) and the widest
constant kSizes = "34,5,66,8,56,84"
constant kSmallSizes = "22,4,32,2,32,40"
constant kNameTop = 48

-- The choices, in their order, how many there are in a row, and the sizes
local sChoices, sColumns, sSizes

-- How high the chooser is when it is pWidth wide
function oxtColorChooserHeight pWidth, pSmall
   local tRows, tSizes
   put chooserSizes(pSmall) into tSizes
   put chooserColumns(pWidth, tSizes) into tRows
   put (kChoices + tRows - 1) div tRows into tRows
   return tRows * item 3 of tSizes + (tRows - 1) * item 4 of tSizes
end oxtColorChooserHeight

private function chooserSizes pSmall
   if pSmall is true then
      return kSmallSizes
   end if
   return kSizes
end chooserSizes

private function chooserColumns pWidth, pSizes
   local tColumns
   repeat for each item tColumns in kColumns
      if pWidth >= tColumns * item 5 of pSizes then
         return tColumns
      end if
   end repeat
   return 1
end chooserColumns

-- Makes the swatches, in place of whatever is in the group. pInk is the
-- colour of the names; with none they are in the window's own. With pSmall
-- there are no names
on oxtColorChooserDraw pRect, pInk, pSmall
   local tChoice, tIndex, tCell, tLeft, tTop, tMiddle, tObj, tCells
   lock screen
   lock messages
   repeat while the number of controls of me > 0
      delete control 1 of me
   end repeat
   set the showBorder of me to false
   set the opaque of me to false
   set the margins of me to 0
   set the lockLocation of me to true
   set the rect of me to pRect
   put oxtIDELookAccents() & ",Own" into sChoices
   put chooserSizes(pSmall) into sSizes
   put chooserColumns(item 3 of pRect - item 1 of pRect, sSizes) into sColumns
   put min(item 6 of sSizes, (item 3 of pRect - item 1 of pRect) div sColumns) into tCell
   put 0 into tIndex
   repeat for each item tChoice in sChoices
      put item 1 of pRect + (tIndex mod sColumns) * tCell into tLeft
      put item 2 of pRect + (tIndex div sColumns) * (item 3 of sSizes + item 4 of sSizes) into tTop
      put tLeft + tCell div 2 into tMiddle
      put tLeft, tTop, tLeft + tCell, tTop + item 3 of sSizes into tCells[tChoice]
      add 1 to tIndex
      create graphic ("swatch_" & tChoice) in me
      put the long id of it into tObj
      set the style of tObj to "oval"
      set the filled of tObj to true
      set the lineSize of tObj to 0
      set the antialiased of tObj to true
      set the rect of tObj to tMiddle - item 1 of sSizes div 2, tTop + item 2 of sSizes, \
            tMiddle + item 1 of sSizes div 2, tTop + item 2 of sSizes + item 1 of sSizes
      if pSmall is true then
         next repeat
      end if
      create field ("name_" & tChoice) in me
      put the long id of it into tObj
      set the lockText of tObj to true
      set the traversalOn of tObj to false
      set the showBorder of tObj to false
      set the opaque of tObj to false
      set the threeD of tObj to false
      set the dontWrap of tObj to true
      -- (a field starts its first line a few points above its top margin)
      set the margins of tObj to "0,5,0,0"
      set the textAlign of tObj to "center"
      if pInk is not empty then
         set the textColor of tObj to pInk
      end if
      set the rect of tObj to tLeft, tTop + kNameTop - 3, tLeft + tCell, tTop + item 3 of sSizes
      set the text of tObj to oxtIDELookAccentLabel(tChoice)
   end repeat
   repeat for each item tChoice in "over,ring,focus"
      create graphic tChoice in me
      put the long id of it into tObj
      set the style of tObj to "oval"
      set the filled of tObj to false
      set the lineSize of tObj to 2
      set the antialiased of tObj to true
      set the visible of tObj to false
   end repeat
   -- (a grey that shows on a light window and on a dark one)
   set the foregroundColor of graphic "over" of me to "148,163,184"
   set the lineSize of graphic "focus" of me to 1
   set the dashes of graphic "focus" of me to "3,2"
   create graphic "tick" in me
   put the long id of it into tObj
   set the style of tObj to "polygon"
   set the filled of tObj to false
   set the lineSize of tObj to item 1 of sSizes div 11
   set the antialiased of tObj to true
   set the capStyle of tObj to "round"
   set the joinStyle of tObj to "round"
   set the foregroundColor of tObj to "255,255,255"
   repeat for each item tChoice in sChoices
      create button ("pick_" & tChoice) in me
      put the long id of it into tObj
      set the style of tObj to "transparent"
      set the showName of tObj to false
      set the autoHilite of tObj to false
      set the showFocusBorder of tObj to false
      set the rect of tObj to tCells[tChoice]
   end repeat
   if pSmall is not true then
      chooserNames
   end if
   oxtColorChooserSync
   unlock messages
   unlock screen
   -- (the group itself is what hears of a choice: the sender is subscribed)
   send "oxtColorChooserFollow" to me
end oxtColorChooserDraw

-- The names, all in one size: 12 points, or the largest in which the
-- longest goes into its cell in this system's font
private command chooserNames
   local tChoice, tSize, tFits
   repeat with tSize = 12 down to 9
      put true into tFits
      repeat for each item tChoice in sChoices
         set the textSize of field ("name_" & tChoice) of me to tSize
         if the formattedWidth of field ("name_" & tChoice) of me > the width of field ("name_" & tChoice) of me then
            put false into tFits
            exit repeat
         end if
      end repeat
      if tFits then
         exit repeat
      end if
   end repeat
end chooserNames

on oxtColorChooserFollow
   local tError
   try
      oxtIDESubscribe "ideLookColorChanged"
      oxtIDESubscribe "ideSystemAppearanceChanged"
   catch tError
   end try
end oxtColorChooserFollow

on ideLookColorChanged
   oxtColorChooserSync
end ideLookColorChanged

on ideSystemAppearanceChanged
   oxtColorChooserSync
end ideSystemAppearanceChanged

-- Draws every swatch in its colours, and the mark on the choice made
on oxtColorChooserSync
   local tChoice, tChosen, tPair, tColor, tRect, tObj, tLeft, tTop, tPart, tPoints, tPoint
   if sChoices is empty then
      -- (nothing is drawn yet)
      exit oxtColorChooserSync
   end if
   put oxtIDELookAccent() into tChosen
   lock screen
   lock messages
   repeat for each item tChoice in sChoices
      put the long id of graphic ("swatch_" & tChoice) of me into tObj
      put oxtIDELookSwatch(tChoice) into tPair
      put the rect of tObj into tRect
      if tPair is empty then
         -- (no colour of one's own yet: every one there is)
         set the backgroundColor of tObj to "148,163,184"
         set the fillGradient["type"] of tObj to "conical"
         set the fillGradient["ramp"] of tObj to "0.0,220,38,38" & return & "0.17,202,138,4" & return & "0.34,22,163,74" & return & \
               "0.5,8,145,178" & return & "0.67,37,99,235" & return & "0.84,192,38,211" & return & "1.0,220,38,38"
         set the fillGradient["from"] of tObj to the loc of tObj
         set the fillGradient["to"] of tObj to item 3 of tRect, item 2 of the loc of tObj
         set the fillGradient["via"] of tObj to item 1 of the loc of tObj, item 4 of tRect
      else
         set the backgroundColor of tObj to line 1 of tPair
         set the fillGradient["type"] of tObj to "linear"
         set the fillGradient["ramp"] of tObj to "0.0," & line 1 of tPair & return & "1.0," & line 2 of tPair
         set the fillGradient["from"] of tObj to item 1 of tRect, item 2 of tRect
         set the fillGradient["to"] of tObj to item 3 of tRect, item 4 of tRect
         set the fillGradient["via"] of tObj to item 3 of tRect, item 2 of tRect
      end if
      put the long id of button ("pick_" & tChoice) of me into tObj
      if tChoice is "Own" then
         set the tooltip of tObj to "Choose a color of your own"
      else
         set the tooltip of tObj to oxtIDELookAccentLabel(tChoice)
      end if
      -- (Tab comes to the choice made, and the arrow keys go on from it)
      set the traversalOn of tObj to (tChoice is tChosen)
   end repeat
   put oxtIDELookColor("mark", empty, oxtIDELookColor("accentInk")) into tColor
   set the foregroundColor of graphic "ring" of me to tColor
   set the foregroundColor of graphic "focus" of me to tColor
   chooserRing "ring", tChosen
   -- (the keyboard, when it is here, goes with the choice)
   if the visible of graphic "focus" of me then
      focus on button ("pick_" & tChosen) of me
      chooserRing "focus", tChosen
   end if
   put the rect of graphic ("swatch_" & tChosen) of me into tRect
   put item 1 of tRect into tLeft
   put item 2 of tRect into tTop
   put item 1 of sSizes / 34 into tPart
   repeat for each item tPoint in "11:17,15:22,23:12"
      set the itemDelimiter to ":"
      put round(tLeft + item 1 of tPoint * tPart) & "," & round(tTop + item 2 of tPoint * tPart) & return after tPoints
      set the itemDelimiter to comma
   end repeat
   set the points of graphic "tick" of me to char 1 to -2 of tPoints
   unlock messages
   unlock screen
end oxtColorChooserSync

-- Puts a ring round a choice's swatch, or takes it away
private command chooserRing pRing, pChoice
   local tRect
   if pChoice is empty then
      hide graphic pRing of me
      exit chooserRing
   end if
   put the rect of graphic ("swatch_" & pChoice) of me into tRect
   set the rect of graphic pRing of me to item 1 of tRect - item 2 of sSizes, item 2 of tRect - item 2 of sSizes, \
         item 3 of tRect + item 2 of sSizes, item 4 of tRect + item 2 of sSizes
   show graphic pRing of me
end chooserRing

-- The choice whose button a message is for
private function chooserTarget
   local tName
   put the short name of the target into tName
   if tName begins with "pick_" then
      return char 6 to -1 of tName
   end if
   return empty
end chooserTarget

on oxtColorChooserPick pChoice
   if pChoice is "Own" then
      oxtIDEChooseLookColor
   else
      oxtIDESetLookAccent pChoice
   end if
   oxtColorChooserSync
end oxtColorChooserPick

on mouseEnter
   chooserRing "over", chooserTarget()
end mouseEnter

on mouseLeave
   chooserRing "over", empty
end mouseLeave

on mouseDown
   -- (not the window's: a window that moves by a drag on its background
   -- would take the click)
end mouseDown

on mouseUp pButton
   if pButton is 1 and chooserTarget() is not empty then
      -- (where the keyboard is shows again when it is used)
      chooserRing "focus", empty
      oxtColorChooserPick chooserTarget()
   end if
end mouseUp

on focusIn
   chooserRing "focus", chooserTarget()
end focusIn

on focusOut
   chooserRing "focus", empty
end focusOut

on arrowKey pKey
   local tChoice, tIndex
   put chooserTarget() into tChoice
   if tChoice is empty then
      pass arrowKey
   end if
   put itemOffset(tChoice, sChoices) into tIndex
   switch pKey
      case "left"
         subtract 1 from tIndex
         break
      case "right"
         add 1 to tIndex
         break
      case "up"
         subtract sColumns from tIndex
         break
      case "down"
         add sColumns to tIndex
         break
   end switch
   if tIndex < 1 or tIndex > the number of items of sChoices then
      exit arrowKey
   end if
   -- (Tab comes to one of them: the one the keyboard is at)
   set the traversalOn of button ("pick_" & item tIndex of sChoices) of me to true
   focus on button ("pick_" & item tIndex of sChoices) of me
   set the traversalOn of button ("pick_" & tChoice) of me to false
end arrowKey

on keyDown pKey
   if pKey is space and chooserTarget() is not empty then
      oxtColorChooserPick chooserTarget()
   else
      pass keyDown
   end if
end keyDown

on returnKey
   if chooserTarget() is empty then
      pass returnKey
   end if
   oxtColorChooserPick chooserTarget()
end returnKey

on enterKey
   if chooserTarget() is empty then
      pass enterKey
   end if
   oxtColorChooserPick chooserTarget()
end enterKey
