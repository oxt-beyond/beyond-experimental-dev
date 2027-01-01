script "CoreGraphicsOwnerPatterns"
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

-- What is inside a field or a combo box when its stack, card or group has a
-- pattern and it has none itself. A field with a pattern of its own draws its
-- words with it, and so does a button with its card's; an opaque field never
-- drew them with its owner's (but in the Motif look): they were in whatever
-- colour was in memory, which was not the same in any two builds. They are now
-- as they are without the pattern, so the two pictures are the same. The colour
-- can come from further up: from the stack past a card's pattern, or from the
-- home stack past a stack's.

local sLook

on TestSetup
   put the lookAndFeel into sLook
end TestSetup

on TestTeardown
   set the lookAndFeel to sLook
end TestTeardown

-- A stack with a group and a hidden picture of two colours, the pattern
private command __Stack
   local tPixels
   create stack "Test"
   set the defaultStack to "Test"
   set the width of this stack to 400
   set the height of this stack to 300
   create image "Pattern"
   set the width of image "Pattern" to 8
   set the height of image "Pattern" to 8
   repeat with i = 1 to 64
      if (i div 2) mod 2 is 0 then
         put numToByte(0) & numToByte(200) & numToByte(30) & numToByte(40) after tPixels
      else
         put numToByte(0) & numToByte(20) & numToByte(230) & numToByte(40) after tPixels
      end if
   end repeat
   set the imageData of image "Pattern" to tPixels
   hide image "Pattern"
   create group "Owner"
   set the rect of group "Owner" to 10,10,390,290
end __Stack

-- The colours inside an object: its frame, and a combo box's arrow at the
-- right, do take the owner's pattern, as before
private function __Pixels pObject
   local tData, tWidth, tHeight, tPixels, tFrom
   do "import snapshot from" && pObject
   put the imageData of the last image into tData
   put the width of the last image into tWidth
   put the height of the last image into tHeight
   delete the last image
   repeat with tRow = 6 to tHeight - 6
      put (tRow * tWidth + 6) * 4 + 1 into tFrom
      put byte tFrom to tFrom + (tWidth - 46) * 4 - 1 of tData after tPixels
   end repeat
   return tPixels
end __Pixels

private function __Owner pKind
   switch pKind
      case "stack"
         return "stack" && quote & "Test" & quote
      case "card"
         return "card 1 of stack" && quote & "Test" & quote
      case "group"
         return "group" && quote & "Owner" & quote && "of card 1 of stack" && quote & "Test" & quote
   end switch
end __Owner

-- Every pattern of every owner, one at a time
private command __TestObject pLook, pWhat, pObject, pPatterns, pOwners
   local tWithout, tOwner
   if pOwners is empty then put "stack,card,group" into pOwners
   put __Pixels(pObject) into tWithout
   repeat for each item tOwnerKind in pOwners
      put __Owner(tOwnerKind) into tOwner
      repeat for each item tPattern in pPatterns
         do "set the" && tPattern && "of" && tOwner && "to the id of image" && quote & "Pattern" & quote
         TestAssert pLook & ":" && pWhat && "under the" && tPattern && "of its" && tOwnerKind, \
               __Pixels(pObject) is tWithout
         do "set the" && tPattern && "of" && tOwner && "to empty"
      end repeat
   end repeat
end __TestObject

on TestFieldUnderAPattern
   repeat for each item tLook in "Appearance Manager,Windows 95,Macintosh"
      set the lookAndFeel to tLook
      -- Android has no look of the system's: it is still the Motif one there,
      -- which is not one of these (TestTheMotifLook)
      if the lookAndFeel is "Motif" then next repeat
      __Stack
      create field "Words" in group "Owner"
      set the rect of field "Words" to 20,20,320,200
      set the style of field "Words" to "rectangle"
      set the text of field "Words" to "one two three" & return & "four five six" & return & "seven"
      set the textStyle of word 2 of line 1 of field "Words" to "underline"
      set the textStyle of word 2 of line 2 of field "Words" to "box"
      __TestObject tLook, "words", "field" && quote & "Words" & quote, "forePattern,backPattern,hilitePattern"
      set the borderWidth of line 2 of field "Words" to 3
      set the listStyle of line 3 of field "Words" to "disc"
      __TestObject tLook, "a border and a list", "field" && quote & "Words" & quote, "forePattern,borderPattern"
      set the listBehavior of field "Words" to true
      set the hilitedLine of field "Words" to 1
      __TestObject tLook, "a hilited line", "field" && quote & "Words" & quote, "forePattern,backPattern,hilitePattern"
      delete stack "Test"
   end repeat
end TestFieldUnderAPattern

on TestComboBoxUnderAPattern
   repeat for each item tLook in "Appearance Manager,Windows 95,Macintosh"
      set the lookAndFeel to tLook
      -- Android has no look of the system's: it is still the Motif one there,
      -- which is not one of these (TestTheMotifLook)
      if the lookAndFeel is "Motif" then next repeat
      __Stack
      create button "Words" in group "Owner"
      set the style of button "Words" to "menu"
      set the menuMode of button "Words" to "comboBox"
      set the text of button "Words" to "one" & return & "two"
      set the rect of button "Words" to 20,20,320,60
      set the label of button "Words" to "HHHH"
      __TestObject tLook, "a combo box", "button" && quote & "Words" & quote, "forePattern"
      delete stack "Test"
   end repeat
end TestComboBoxUnderAPattern

-- (a stack that is given a pattern has no colour of its own any more)
on TestColoursFromFurtherUp
   local tDefault
   repeat for each item tLook in "Appearance Manager,Windows 95,Macintosh"
      set the lookAndFeel to tLook
      if the lookAndFeel is "Motif" then next repeat
      __Stack
      create field "Words" in group "Owner"
      set the rect of field "Words" to 20,20,320,200
      set the text of field "Words" to "one two three" & return & "four five six" & return & "seven"
      put __Pixels("field" && quote & "Words" & quote) into tDefault
      set the foregroundColor of stack "Test" to "200,30,40"
      set the backgroundColor of stack "Test" to "20,230,40"
      TestAssert tLook & ": the words of a field are in the stack's colour", \
            __Pixels("field" && quote & "Words" & quote) is not tDefault
      __TestObject tLook, "words in the stack's colour", "field" && quote & "Words" & quote, \
            "forePattern,backPattern,hilitePattern", "card,group"
      set the listBehavior of field "Words" to true
      set the hilitedLine of field "Words" to 1
      __TestObject tLook, "a hilited line in the stack's colours", "field" && quote & "Words" & quote, \
            "forePattern,backPattern,hilitePattern", "card,group"
      delete field "Words"
      create button "Words" in group "Owner"
      set the style of button "Words" to "menu"
      set the menuMode of button "Words" to "comboBox"
      set the rect of button "Words" to 20,20,320,60
      set the label of button "Words" to "HHHH"
      __TestObject tLook, "a combo box in the stack's colour", "button" && quote & "Words" & quote, \
            "forePattern", "card,group"
      delete stack "Test"
   end repeat
end TestColoursFromFurtherUp

private function __InThePattern pPixels
   return numToByte(200) & numToByte(30) & numToByte(40) is in pPixels and \
         numToByte(20) & numToByte(230) & numToByte(40) is in pPixels
end __InThePattern

-- As before: the Motif look, which is Android's, draws the words of a field and
-- of a combo box with the pattern of their owner
on TestTheMotifLook
   local tObject
   set the lookAndFeel to "Motif"
   repeat for each item tKind in "a field,a combo box"
      repeat for each item tOwnerKind in "stack,card,group"
         __Stack
         if tKind is "a field" then
            create field "Words" in group "Owner"
            put it into tObject
            set the text of tObject to "HHHH"
         else
            create button "Words" in group "Owner"
            put it into tObject
            set the style of tObject to "menu"
            set the menuMode of tObject to "comboBox"
            set the label of tObject to "HHHH"
         end if
         set the opaque of tObject to true
         set the textSize of tObject to 48
         set the rect of tObject to 20,20,320,200
         TestAssert "Motif:" && tKind && "with no pattern", not __InThePattern(__Pixels(tObject))
         do "set the forePattern of" && __Owner(tOwnerKind) && "to the id of image" && quote & "Pattern" & quote
         TestAssert "Motif:" && tKind && "under the forePattern of its" && tOwnerKind, \
               __InThePattern(__Pixels(tObject))
         delete stack "Test"
      end repeat
   end repeat
end TestTheMotifLook

-- As before: a pattern of the object's own, and a card's for a button
on TestPatternsThatAreDrawn
   __Stack
   create field "Words" in group "Owner"
   set the rect of field "Words" to 20,20,320,200
   set the opaque of field "Words" to true
   set the textSize of field "Words" to 48
   set the text of field "Words" to "HHHH"
   TestAssert "words of a field with no pattern", \
         not __InThePattern(__Pixels("field" && quote & "Words" & quote))
   set the forePattern of field "Words" to the id of image "Pattern"
   TestAssert "words of a field with a pattern of its own", \
         __InThePattern(__Pixels("field" && quote & "Words" & quote))
   -- (this look compares the colours of the words and of the hilite)
   set the lookAndFeel to "Macintosh"
   set the listBehavior of field "Words" to true
   set the hilitedLine of field "Words" to 1
   TestAssert "Macintosh: the hilited words of a field with a pattern of its own", \
         __InThePattern(__Pixels("field" && quote & "Words" & quote))
   set the lookAndFeel to sLook
   create button "Label" in group "Owner"
   set the rect of button "Label" to 20,220,320,280
   set the style of button "Label" to "transparent"
   set the textSize of button "Label" to 48
   set the label of button "Label" to "HHHH"
   TestAssert "the words of a button with no pattern", \
         not __InThePattern(__Pixels("button" && quote & "Label" & quote))
   set the forePattern of card 1 of stack "Test" to the id of image "Pattern"
   TestAssert "the words of a button under its card's pattern", \
         __InThePattern(__Pixels("button" && quote & "Label" & quote))
   delete stack "Test"
end TestPatternsThatAreDrawn

private function __Card
   local tPicture
   export snapshot from rect "0,0,200,100" of card 1 of stack "Test" to tPicture as PNG
   return tPicture
end __Card

-- A pattern whose image is missing, as a picture of the IDE's is in an app. The card and the
-- window had a colour then that nothing had set, and another one each time
on TestAPatternWithoutAnImage
   local tWithout, tColour, tPattern
   __Stack
   put __Card() into tWithout
   set the backgroundPattern of stack "Test" to 1234567
   TestAssertIs "the image of the pattern", there is an image id 1234567, false
   TestAssert "a stack's: the card has the colour that it has without it", __Card() is tWithout
   set the backgroundPattern of card 1 of stack "Test" to 1234567
   TestAssert "the card's too", __Card() is tWithout

   set the backgroundColor of stack "Test" to "200,220,240"
   put __Card() into tColour
   TestAssert "a card's: it has the stack's colour", tColour is not tWithout
   set the backgroundPattern of card 1 of stack "Test" to empty
   TestAssert "as it has without it", __Card() is tColour

   set the backgroundPattern of stack "Test" to the id of image "Pattern"
   put __Card() into tPattern
   TestAssert "the stack has a pattern", tPattern is not tWithout and tPattern is not tColour
   set the backgroundPattern of card 1 of stack "Test" to 1234567
   TestAssert "a card's: it has the stack's pattern", __Card() is tPattern
   delete stack "Test"
end TestAPatternWithoutAnImage
