script "CoreFieldTextOfEachCard"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- A field of a group that is on several cards has a text of its own on each of
-- them, with its own fonts, sizes and styles (unless its sharedText is true).
-- The text of a card that isn't shown has them as well when the card is copied
-- or saved.

constant kFrom = "TextOfEachCard"
constant kTo = "TextOfEachCardTo"

on TestSetup
   TestSkipIf "environment", "server"
   TestSkipIfNot "desktop"
   -- (without a display no font is there, and every text has the same one)
   if the platform is "Linux" then
      TestSkipIfNot "ui"
   end if
end TestSetup

on TestTearDown
   local tStack
   lock messages
   repeat for each item tStack in kFrom & comma & kTo
      if there is a stack tStack then
         delete stack tStack
      end if
   end repeat
end TestTearDown

-- A stack with three cards. Each has the group "G" with the field "F", and each
-- its own text in it. The card pShown is shown, and field "F" is open on it
private command _Make pShown
   local tCard
   create invisible stack kFrom
   set the defaultStack to kFrom
   create field "F"
   set the sharedText of field "F" to false
   group field "F"
   set the name of last group to "G"
   set the backgroundBehavior of group "G" to true
   create card
   create card
   repeat with tCard = 1 to 3
      go card tCard of stack kFrom
      put "text" && tCard && "here" into field "F"
      _Style tCard
   end repeat
   go card pShown of stack kFrom
   create invisible stack kTo
end _Make

-- Each word of field "F" of the card that is shown gets what no other one has
private command _Style pNumber
   set the textFont of word 1 of field "F" to item pNumber of "Courier,Times,Verdana,Georgia"
   set the textStyle of word 2 of field "F" to item pNumber of "bold,italic,underline,strikeout"
   set the textSize of word 3 of field "F" to 20 + pNumber
end _Style

-- The text of the last field of a card, with the font, the size and the style of each word
private function _Look pCard, pStack
   local tLook, tWord
   if there is no field 1 of card pCard of stack pStack then
      return "no field"
   end if
   put the text of last field of card pCard of stack pStack into tLook
   repeat with tWord = 1 to the number of words of last field of card pCard of stack pStack
      put return & the effective textFont of word tWord of last field of card pCard of stack pStack & comma & \
            the effective textSize of word tWord of last field of card pCard of stack pStack & comma & \
            the effective textStyle of word tWord of last field of card pCard of stack pStack after tLook
   end repeat
   return tLook
end _Look

private command _CheckLook pHow, pLook, pNumber
   local tText
   TestAssertIs pHow && "has the text of its card", line 1 of pLook, "text" && pNumber && "here"
   TestAssertIs pHow && "has the font of it", item 1 of line 2 of pLook, item pNumber of "Courier,Times,Verdana,Georgia"
   TestAssertIs pHow && "has the style of it", item 3 of line 3 of pLook, item pNumber of "bold,italic,underline,strikeout"
   TestAssertIs pHow && "has the size of it", item 2 of line 4 of pLook, 20 + pNumber
end _CheckLook

on TestPasteFromEachCard
   local tShown, tCard, tWhat, tHow
   repeat for each item tShown in "1,3"
      repeat with tCard = 1 to 3
         repeat for each item tWhat in "field,group,card"
            repeat for each item tHow in "copied,cut"
               _Make tShown
               if tHow is "cut" then
                  if tWhat is "field" then cut field "F" of card tCard of stack kFrom
                  else if tWhat is "group" then cut group "G" of card tCard of stack kFrom
                  else cut card tCard of stack kFrom
               else
                  if tWhat is "field" then copy field "F" of card tCard of stack kFrom
                  else if tWhat is "group" then copy group "G" of card tCard of stack kFrom
                  else copy card tCard of stack kFrom
               end if
               set the defaultStack to kTo
               paste
               _CheckLook "a" && tWhat && "that is" && tHow && "from card" && tCard && "while card" && tShown && "is shown", \
                     _Look(the number of this card of stack kTo, kTo), tCard
               TestTearDown
            end repeat
         end repeat
      end repeat
   end repeat
end TestPasteFromEachCard

-- The field had a text on each card, and then one for all of them, while it wasn't open
private command _ShareLater
   _Make 1
   set the defaultStack to kFrom
   lock messages
   go last card of stack kFrom
   create card
   if there is a group "G" then
      remove group "G" from this card
   end if
   unlock messages
   TestAssertIs "the card that is shown hasn't the field", the number of controls of card 4 of stack kFrom, 0
   set the sharedText of field "F" of card 2 of stack kFrom to true
   put "text 4 here" into field "F" of card 2 of stack kFrom
   set the textFont of word 1 of field "F" of card 2 of stack kFrom to "Georgia"
   set the textStyle of word 2 of field "F" of card 2 of stack kFrom to "strikeout"
   set the textSize of word 3 of field "F" of card 2 of stack kFrom to 24
end _ShareLater

on TestSharedLater
   local tCard
   _ShareLater
   repeat with tCard = 1 to 3
      _CheckLook "card" && tCard, _Look(tCard, kFrom), 4
   end repeat
end TestSharedLater

on TestCopySharedLater
   _ShareLater
   copy field "F" of card 2 of stack kFrom
   set the defaultStack to kTo
   paste
   _CheckLook "the field that is pasted", _Look(1, kTo), 4
   delete last field of card 1 of stack kTo
   copy field "F" of card 2 of stack kFrom to card 1 of stack kTo
   _CheckLook "the field that is copied to a card", _Look(1, kTo), 4
end TestCopySharedLater

on TestSaveSharedLater
   local tFolder, tFormat, tPath, tCard
   TestSkipIfNot "write"
   _ShareLater
   put TestMakeFolder() into tFolder
   repeat for each item tFormat in "8.1,8.0,7.0,5.5,2.7"
      put tFolder & "/shared-later-" & tFormat & ".oxtstack" into tPath
      save stack kFrom as tPath with format tFormat
      set the filename of stack kFrom to empty
      set the name of stack kFrom to "Before"
      go invisible stack tPath
      repeat with tCard = 1 to 3
         _CheckLook "card" && tCard && "in format" && tFormat, _Look(tCard, kFrom), 4
      end repeat
      delete stack kFrom
      set the name of stack "Before" to kFrom
   end repeat
   TestRemoveFolder tFolder
end TestSaveSharedLater
