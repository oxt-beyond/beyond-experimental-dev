script "CoreInterfaceScrollbarMouse"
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

-- What a scrollbar and a slider do when the mouse presses them, and what they
-- tell their script: an arrow, the place before and behind the thumb, an arrow
-- with the Shift key, and a button that is held down. The looks are those that the
-- engine draws itself, so that the parts are at the same places on each system.
-- (The keys: tools/ci/field-keys-check.livecodescript)
--
-- The last tests are about a script that takes the scrollbar away, or what it is
-- in, while it is told of this. That ended the engine.

constant kStack = "Scrollbar mouse"
constant kLooks = "Motif,Windows 95"
-- The first value, the last one and the size of the thumb. The second begins
-- below 0, and the third runs backwards
constant kRanges = "0,1000,100;-100,100,20;100,0,10"
constant kLength = 300
constant kMessages = "scrollbarBeginning,scrollbarEnd,scrollbarLineInc,scrollbarLineDec,scrollbarPageInc,scrollbarPageDec,scrollbarDrag"

global gScrollbarLog, gScrollbarAct

local sLook, sTarget

on TestSetup
   local tScript, tMessage
   TestSkipIfNot "desktop"
   TestSkipIfNot "ui"
   put the lookAndFeel into sLook
   put empty into gScrollbarLog
   put empty into gScrollbarAct
   -- (a press is one step, however long a busy computer takes for it)
   set the repeatDelay to 10000
   create stack kStack
   set the defaultStack to kStack
   set the rect of stack kStack to 60,60,560,560
   put "global gScrollbarLog, gScrollbarAct" & return into tScript
   repeat for each item tMessage in kMessages
      put format("on %s pValue\n   put \"%s\" && pValue & return after gScrollbarLog\n   act\nend %s\n", \
            tMessage, tMessage, tMessage) after tScript
   end repeat
   -- (once: what it does can send such a message again)
   put "command act" & return & "local tAct" & return & "put gScrollbarAct into tAct" & return & \
         "put empty into gScrollbarAct" & return & "do tAct" & return & "end act" & return after tScript
   set the script of stack kStack to tScript
end TestSetup

on TestTeardown
   set the lookAndFeel to sLook
   set the dragSpeed to 0
   set the repeatRate to 50
   set the repeatDelay to 250
   if there is a stack kStack then
      set the script of stack kStack to empty
      delete stack kStack
   end if
end TestTeardown

private command _Create pStyle, pVertical, pRange
   set the defaultStack to kStack
   create scrollbar "Bar"
   put the long id of scrollbar "Bar" into sTarget
   set the style of sTarget to pStyle
   if pVertical then set the rect of sTarget to 50, 50, 70, 50 + kLength
   else set the rect of sTarget to 50, 50, 50 + kLength, 70
   set the startValue of sTarget to item 1 of pRange
   set the endValue of sTarget to item 2 of pRange
   set the thumbSize of sTarget to item 3 of pRange
   set the lineIncrement of sTarget to 5
   set the pageIncrement of sTarget to 20
end _Create

private function _Place pVertical, pAlong
   if pVertical then return 60 & comma & (50 + pAlong)
   return (50 + pAlong) & comma & 60
end _Place

-- Presses at a place with the thumb in the middle, and returns what the script was
-- told, and where the thumb is
private function _Press pVertical, pRange, pAlong, pShift
   set the thumbPosition of sTarget to (item 1 of pRange + item 2 of pRange) / 2
   put empty into gScrollbarLog
   if pShift is true then click at _Place(pVertical, pAlong) with shiftKey
   else click at _Place(pVertical, pAlong)
   if gScrollbarLog is empty then put "nothing" & return into gScrollbarLog
   return replaceText(gScrollbarLog, return, ";") && "at" && the thumbPosition of sTarget
end _Press

private function _Told pMessage, pValue
   return pMessage && pValue & "; at" && pValue
end _Told

-- Both looks, lying and standing, with each range: <look>;<vertical>;<range>
private function _Cases
   local tCases, tLook, tVertical, tRange
   repeat for each item tLook in kLooks
      repeat for each item tVertical in "false,true"
         repeat for each line tRange in replaceText(kRanges, ";", return)
            put tLook & ";" & tVertical & ";" & tRange & return after tCases
         end repeat
      end repeat
   end repeat
   return tCases
end _Cases

private function _Name pCase, pStyle
   local tName
   set the itemDelimiter to ";"
   put pStyle & ", look" && item 1 of pCase after tName
   if item 2 of pCase then put ", standing" after tName
   put ", range" && item 3 of pCase & ":" after tName
   return tName
end _Name

private command _CreateFor pCase, pStyle, @rVertical, @rRange, @rName
   set the itemDelimiter to ";"
   set the lookAndFeel to item 1 of pCase
   put item 2 of pCase into rVertical
   put item 3 of pCase into rRange
   put _Name(pCase, pStyle) into rName
   _Create pStyle, rVertical, rRange
end _CreateFor

on TestPressesOnAScrollbar
   local tCase, tVertical, tRange, tName, tMiddle, tWay
   repeat for each line tCase in _Cases()
      _CreateFor tCase, "scrollbar", tVertical, tRange, tName
      put (item 1 of tRange + item 2 of tRange) / 2 into tMiddle
      -- (the values of the last range become less towards its end)
      if item 2 of tRange > item 1 of tRange then put 1 into tWay
      else put -1 into tWay
      TestAssertIs tName && "the first arrow is a line", _Press(tVertical, tRange, 3), \
            _Told("scrollbarLineDec", tMiddle - 5 * tWay)
      TestAssertIs tName && "before the thumb is a page without a line", _Press(tVertical, tRange, 60), \
            _Told("scrollbarPageDec", tMiddle - 15 * tWay)
      TestAssertIs tName && "the thumb stays", _Press(tVertical, tRange, kLength / 2), "nothing; at" && tMiddle
      TestAssertIs tName && "behind the thumb is a page without a line", _Press(tVertical, tRange, 240), \
            _Told("scrollbarPageInc", tMiddle + 15 * tWay)
      TestAssertIs tName && "the last arrow is a line", _Press(tVertical, tRange, kLength - 3), \
            _Told("scrollbarLineInc", tMiddle + 5 * tWay)
      delete sTarget
   end repeat
end TestPressesOnAScrollbar

-- It has no arrows: its ends are as the place beside the thumb
on TestPressesOnASlider
   local tCase, tVertical, tRange, tName, tMiddle, tWay
   repeat for each line tCase in _Cases()
      _CreateFor tCase, "scale", tVertical, tRange, tName
      put (item 1 of tRange + item 2 of tRange) / 2 into tMiddle
      if item 2 of tRange > item 1 of tRange then put 1 into tWay
      else put -1 into tWay
      TestAssertIs tName && "at its first end", _Press(tVertical, tRange, 3), \
            _Told("scrollbarPageDec", tMiddle - 20 * tWay)
      TestAssertIs tName && "before the thumb", _Press(tVertical, tRange, 60), \
            _Told("scrollbarPageDec", tMiddle - 20 * tWay)
      TestAssertIs tName && "the thumb stays", _Press(tVertical, tRange, kLength / 2), "nothing; at" && tMiddle
      TestAssertIs tName && "behind the thumb", _Press(tVertical, tRange, 240), \
            _Told("scrollbarPageInc", tMiddle + 20 * tWay)
      TestAssertIs tName && "at its last end", _Press(tVertical, tRange, kLength - 3), \
            _Told("scrollbarPageInc", tMiddle + 20 * tWay)
      delete sTarget
   end repeat
end TestPressesOnASlider

-- The first arrow took each scrollbar to 0: the middle of one from -100 to 100,
-- and the end of one from 100 to 0
on TestArrowsWithTheShiftKey
   local tCase, tVertical, tRange, tName, tEnd
   repeat for each line tCase in _Cases()
      _CreateFor tCase, "scrollbar", tVertical, tRange, tName
      -- (the thumb ends at the last value, so it begins its size before that)
      if item 2 of tRange > item 1 of tRange then put item 2 of tRange - item 3 of tRange into tEnd
      else put item 2 of tRange + item 3 of tRange into tEnd
      TestAssertIs tName && "the first arrow and Shift", _Press(tVertical, tRange, 3, true), \
            _Told("scrollbarBeginning", item 1 of tRange)
      TestAssertIs tName && "the last arrow and Shift", _Press(tVertical, tRange, kLength - 3, true), \
            _Told("scrollbarEnd", tEnd)
      delete sTarget
   end repeat
end TestArrowsWithTheShiftKey

-- Whether one lies or stands was known only when it had been drawn. Before that, a press on
-- one that a script had just made or turned did something else, and the orientation was wrong
on TestAPressBeforeItIsDrawn
   local tCase, tVertical, tRange, tName, tMiddle, tWay, tWhich
   repeat for each line tCase in _Cases()
      lock screen
      _CreateFor tCase, "scrollbar", tVertical, tRange, tName
      put (item 1 of tRange + item 2 of tRange) / 2 into tMiddle
      if item 2 of tRange > item 1 of tRange then put 1 into tWay
      else put -1 into tWay
      put _Orientation(tVertical) into tWhich
      TestAssertIs tName && "the orientation", the orientation of sTarget, tWhich
      TestAssertIs tName && "before the thumb", _Press(tVertical, tRange, 60), \
            _Told("scrollbarPageDec", tMiddle - 15 * tWay)
      TestAssertIs tName && "the last arrow", _Press(tVertical, tRange, kLength - 3), \
            _Told("scrollbarLineInc", tMiddle + 5 * tWay)

      set the style of sTarget to "scale"
      put not tVertical into tVertical
      if tVertical then set the rect of sTarget to 50, 50, 70, 50 + kLength
      else set the rect of sTarget to 50, 50, 50 + kLength, 70
      put _Orientation(tVertical) into tWhich
      TestAssertIs tName && "turned, the orientation", the orientation of sTarget, tWhich
      TestAssertIs tName && "turned, before the thumb", _Press(tVertical, tRange, 60), \
            _Told("scrollbarPageDec", tMiddle - 20 * tWay)
      TestAssertIs tName && "turned, behind the thumb", _Press(tVertical, tRange, 240), \
            _Told("scrollbarPageInc", tMiddle + 20 * tWay)
      delete sTarget
      unlock screen
   end repeat
end TestAPressBeforeItIsDrawn

private function _Orientation pVertical
   if pVertical then return "vertical"
   return "horizontal"
end _Orientation

-- A press beside the thumb moves it by the pageIncrement without the lineIncrement. The
-- dictionary says so, and that a pageIncrement of less than that makes it go the other way
on TestAPageOfALineOrLess
   local tCase, tVertical, tRange, tName, tMiddle, tWay
   repeat for each line tCase in _Cases()
      _CreateFor tCase, "scrollbar", tVertical, tRange, tName
      put (item 1 of tRange + item 2 of tRange) / 2 into tMiddle
      if item 2 of tRange > item 1 of tRange then put 1 into tWay
      else put -1 into tWay
      -- (the line is 5)
      set the pageIncrement of sTarget to 5
      TestAssertIs tName && "before the thumb, a page of 5", _Press(tVertical, tRange, 60), "nothing; at" && tMiddle
      TestAssertIs tName && "behind the thumb, a page of 5", _Press(tVertical, tRange, 240), "nothing; at" && tMiddle
      set the pageIncrement of sTarget to 2
      TestAssertIs tName && "before the thumb, a page of 2", _Press(tVertical, tRange, 60), \
            _Told("scrollbarPageDec", tMiddle + 3 * tWay)
      TestAssertIs tName && "behind the thumb, a page of 2", _Press(tVertical, tRange, 240), \
            _Told("scrollbarPageInc", tMiddle - 3 * tWay)
      delete sTarget
   end repeat
end TestAPageOfALineOrLess

-- The increments of a new scrollbar, and those that its thumbSize gives it, are more
-- than 0 also where it runs backwards: only one that a script set there is less. So a
-- press went the other way, or at that end did nothing
on TestIncrementsThatNoScriptHasSet
   local tLook, tVertical, tSet, tName, tPage, tLine
   repeat for each item tLook in kLooks
      set the lookAndFeel to tLook
      repeat for each item tVertical in "false,true"
         repeat for each item tSet in "nothing,the thumbSize,both before it ran backwards"
            _CreateRange "scale", tVertical, tSet, tPage, tLine
            put "slider, look" && tLook & ", with" && tSet && "set:" into tName
            if tVertical then put "standing" && tName into tName
            TestAssertIs tName && "before the thumb", _Press(tVertical, "100,0", 60), \
                  _Told("scrollbarPageDec", min(100, 50 + tPage))
            TestAssertIs tName && "behind the thumb", _Press(tVertical, "100,0", 240), \
                  _Told("scrollbarPageInc", max(0, 50 - tPage))
            TestAssertIs tName && "the pageIncrement is what it was", the pageIncrement of sTarget, tPage
            TestAssertIs tName && "the lineIncrement too", the lineIncrement of sTarget, tLine
            delete sTarget

            _CreateRange "scrollbar", tVertical, tSet, tPage, tLine
            -- (the first one's thumb is as large as it can be: it stays)
            if tSet is not "nothing" then
               replace "slider" with "scrollbar" in tName
               TestAssertIs tName && "the first arrow", _Press(tVertical, "100,0", 3), _Told("scrollbarLineDec", 50 + tLine)
               TestAssertIs tName && "before the thumb", _Press(tVertical, "100,0", 60), _Told("scrollbarPageDec", 50 + tPage - tLine)
               TestAssertIs tName && "behind the thumb", _Press(tVertical, "100,0", 240), _Told("scrollbarPageInc", 50 - tPage + tLine)
               TestAssertIs tName && "the last arrow", _Press(tVertical, "100,0", kLength - 3), _Told("scrollbarLineInc", 50 - tLine)
            end if
            delete sTarget
         end repeat
      end repeat
   end repeat
end TestIncrementsThatNoScriptHasSet

-- A scrollbar from 100 to 0, with pSet of its increments set
private command _CreateRange pStyle, pVertical, pSet, @rPage, @rLine
   set the defaultStack to kStack
   create scrollbar "Bar"
   put the long id of scrollbar "Bar" into sTarget
   set the style of sTarget to pStyle
   if pVertical then set the rect of sTarget to 50, 50, 70, 50 + kLength
   else set the rect of sTarget to 50, 50, 50 + kLength, 70
   if pSet begins with "both" then
      set the startValue of sTarget to 0
      set the endValue of sTarget to 100
      set the thumbSize of sTarget to 10
      set the pageIncrement of sTarget to 20
      set the lineIncrement of sTarget to 5
   end if
   -- (never from a value to the same: the thumb is no larger than the way there)
   set the startValue of sTarget to 200
   set the endValue of sTarget to 0
   set the startValue of sTarget to 100
   if pSet is "the thumbSize" then set the thumbSize of sTarget to 16
   put the pageIncrement of sTarget into rPage
   put the lineIncrement of sTarget into rLine
end _CreateRange

-- `drag` with a slow dragSpeed holds the button down for a while. The thumb comes to
-- the mouse page by page and stays there. A standing one went a page too far
on TestAButtonHeldDown
   local tCase, tVertical, tRange, tName, tFrom, tAt, tTo, tPlace, tBefore, tAfter, tWay, tFar, tSpeed
   repeat for each line tCase in _Cases()
      _CreateFor tCase, "scale", tVertical, tRange, tName
      set the pageIncrement of sTarget to abs(item 2 of tRange - item 1 of tRange) / 10
      set the repeatDelay to 10
      set the repeatRate to 10
      put item 2 of tRange - item 1 of tRange into tFar
      repeat for each item tFrom in "0,1"
         repeat for each item tAt in "75,225"
            put tAt / kLength * 10 into tTo
            -- (longer, where the computer has too much else to do for it to get there)
            repeat for each item tSpeed in "5,1"
               set the thumbPosition of sTarget to item 1 of tRange + tFrom * tFar
               put _Place(tVertical, tAt) into tPlace
               set the dragSpeed to tSpeed
               if tVertical then drag from tPlace to 62 & comma & item 2 of tPlace
               else drag from tPlace to item 1 of tPlace & comma & 62
               set the dragSpeed to 0
               -- how much of the way it has gone, in tenths
               put 10 * (the thumbPosition of sTarget - item 1 of tRange) / tFar into tAfter
               if abs(tAfter - tTo) <= 1 then exit repeat
            end repeat
            TestAssert tName && "from" && tFrom & ", held down at" && tAt & ": it stops there, at" && tAfter && "of 10", \
                  abs(tAfter - tTo) <= 1
         end repeat
      end repeat
      delete sTarget
   end repeat
end TestAButtonHeldDown

----------------------------------------------------------------------

-- What is scrolled, in a group: a scrollbar or a slider of its own, or a field or a
-- group with a scrollbar at its right
private command _CreateInAGroup pWhat
   local tGroup
   set the defaultStack to kStack
   create group "Owner"
   put it into tGroup
   switch pWhat
      case "scrollbar"
      case "scale"
         create scrollbar "Bar" in tGroup
         put it into sTarget
         set the style of sTarget to pWhat
         set the rect of sTarget to 50,50,70,350
         set the endValue of sTarget to 1000
         set the thumbSize of sTarget to 100
         set the lineIncrement of sTarget to 10
         set the pageIncrement of sTarget to 100
         break
      case "field"
         create field "Scrolled" in tGroup
         put it into sTarget
         set the rect of sTarget to 50,50,250,350
         set the dontWrap of sTarget to true
         set the text of sTarget to _LongText()
         break
      case "group"
         create group "Scrolled" in tGroup
         put it into sTarget
         create graphic in sTarget
         set the rect of it to 50,50,800,1200
         set the rect of sTarget to 50,50,250,350
         set the lockLoc of sTarget to true
         break
   end switch
   if pWhat is among the items of "field,group" then
      set the scrollbarWidth of sTarget to 20
      set the hScrollbar of sTarget to true
      set the vScrollbar of sTarget to true
   end if
end _CreateInAGroup

private function _LongText
   local tLine, tText
   repeat with tLine = 1 to 80
      put "Line" && tLine && "is long enough to be wider than the field that it is in" & return after tText
   end repeat
   return tText
end _LongText

-- The place of the scrollbar that stands, and what the mouse does there
private command _MouseDoes pHow, pWhat
   local tAcross, tThumb, tEnd
   -- (a slider has no arrow before it)
   if pWhat is "scale" then put 56 into tThumb
   else put 78 into tThumb
   if pWhat is among the items of "field,group" then
      put 240 into tAcross
      put 330 into tEnd
   else
      put 60 into tAcross
      put 350 into tEnd
   end if
   switch pHow
      case "press at its end"
         click at tAcross & comma & (tEnd - 6)
         break
      case "press beside its thumb"
         click at tAcross & comma & (tEnd - 60)
         break
      case "drag its thumb"
         drag from tAcross & comma & tThumb to tAcross & comma & 180
         break
      case "hold it down"
         set the dragSpeed to 20
         drag from tAcross & comma & (tEnd - 60) to (tAcross + 2) & comma & (tEnd - 60)
         set the dragSpeed to 0
         break
   end switch
   -- (what the engine still has to do about it)
   wait 20 milliseconds with messages
end _MouseDoes

-- In each of these ways the mouse scrolls it once, and the first message of that does this
private command _WhileItIsScrolled pWhat, pDoes, pAct, pStays
   local tHow, tOwner, tName
   set the lookAndFeel to "Windows 95"
   set the repeatDelay to 10
   set the repeatRate to 10
   repeat for each item tHow in "press at its end,press beside its thumb,drag its thumb,hold it down"
      put pWhat & "," && tHow & ", and its script" && pDoes & ":" into tName
      _CreateInAGroup pWhat
      put empty into gScrollbarLog
      put replaceText(pAct, "TARGET", sTarget) into gScrollbarAct
      _MouseDoes tHow, pWhat
      TestAssert tName && "the script was told of it", gScrollbarLog is not empty
      TestAssertIs tName && "it is there", there is a sTarget, pStays
      if there is a stack kStack then
         set the defaultStack to kStack
         if there is a group "Owner" then delete group "Owner"
      end if
   end repeat
end _WhileItIsScrolled

on TestAScrollbarThatItsScriptDeletes
   local tWhat
   repeat for each item tWhat in "scrollbar,scale"
      _WhileItIsScrolled tWhat, "deletes it", "delete TARGET", false
      _WhileItIsScrolled tWhat, "deletes its group", "delete the owner of TARGET", false
   end repeat
end TestAScrollbarThatItsScriptDeletes

on TestAFieldThatItsScriptDeletes
   _WhileItIsScrolled "field", "deletes it", "delete TARGET", false
   _WhileItIsScrolled "field", "deletes its group", "delete the owner of TARGET", false
end TestAFieldThatItsScriptDeletes

on TestAGroupThatItsScriptDeletes
   _WhileItIsScrolled "group", "deletes it", "delete TARGET", false
   _WhileItIsScrolled "group", "deletes its group", "delete the owner of TARGET", false
end TestAGroupThatItsScriptDeletes

on TestScrollbarsThatAreTakenAway
   local tWhat, tAway, tBack
   put "set the vScrollbar of TARGET to false" & return & "set the hScrollbar of TARGET to false" & return into tAway
   put "set the vScrollbar of TARGET to true" & return & "set the hScrollbar of TARGET to true" & return into tBack
   repeat for each item tWhat in "field,group"
      _WhileItIsScrolled tWhat, "takes its scrollbars away", tAway, true
      _WhileItIsScrolled tWhat, "makes its scrollbars anew", tAway & tBack, true
   end repeat
   -- (the style of a field that does not scroll takes them away too)
   _WhileItIsScrolled "field", "makes it one that does not scroll", "set the style of TARGET to" && quote & "rectangle" & quote, true
end TestScrollbarsThatAreTakenAway
