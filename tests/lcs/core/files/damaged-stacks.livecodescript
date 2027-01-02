script "CoreFilesDamagedStacks"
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

-- Damaged stack files (lcs-input-files/damaged-stacks, whose README says
-- what each one is and what it did): stacks of this repository, each
-- with the one change of a mutation fuzzer that crashed OXT-Beyond
-- 0.2.8-dp.4 (the stack with no card and the EPS object: 0.2.9) when it was opened and read,
-- so such a test failed by the engine ending, before any assertion. A
-- stack the engine cannot read is refused, as it always was, and leaves
-- nothing behind; the others open with the text their fields had, and
-- the stack with no card with a card. The readers are also given the damage
-- itself, from memory (engine/test/test_stackfile.cpp), and a stack the
-- engine wrote opens as before, in every format (stack-formats).

-- A damaged stack file, as a script names one: "refused" when the engine
-- cannot read it (the reference throws, as for any stack file it cannot
-- read), else the name of its stack, now in memory
private function _Open pFile
   return _OpenFile(TestGetInputFile("damaged-stacks/" & pFile))
end _Open

-- The same for a stack file at pPath
private function _OpenFile pPath
   local tName, tError
   lock messages
   try
      put the short name of stack pPath into tName
   catch tError
      put "refused" into tName
   end try
   unlock messages
   return tName
end _OpenFile

private command _Refused pFile, pWhat
   local tStacks, tName
   put the mainStacks into tStacks
   put _Open(pFile) into tName
   TestDiagnostic pFile & ":" && tName
   TestAssert pWhat & ": the stack is refused", tName is "refused"
   TestAssert pWhat & ": nothing of it is left in memory", the mainStacks is tStacks
   if tName is not "refused" then
      delete stack tName
   end if
end _Refused

on TestSetIndexPastTheEndIsRefused
   -- it made empty custom property sets up to 1,836,077,923 until memory
   -- ran out, and went on with the one it could not make
   _Refused "set-index-past-the-end.livecode", "a custom property set index past the end of the file"
end TestSetIndexPastTheEndIsRefused

on TestEffectsOnAStackAreRefused
   -- the stack's bitmap effects and layerMode, which only a control has,
   -- were written into it as if it were one, over its list of substacks
   _Refused "effects-on-a-stack.rev", "bitmap effects on a stack"
end TestEffectsOnAStackAreRefused

on TestSetThatIsNotAnArrayIsRefused
   -- the set, an empty name, was copied as if it were an array
   _Refused "set-not-an-array.livecode", "a custom property set that is not an array"
end TestSetThatIsNotAnArrayIsRefused

on TestUnreadableArrayKeyIsRefused
   -- the element after the key was stored with no key
   _Refused "unreadable-array-key.livecode", "an array key that cannot be read"
end TestUnreadableArrayKeyIsRefused

on TestEPSOf4GiBIsRefused
   -- the length of the EPS object's PostScript was 4,294,967,295 bytes,
   -- and the nul after it made that 0: the rest of the file was read past
   -- the end of an empty block
   _Refused "eps-of-4-gib.rev", "an EPS object longer than the file"
end TestEPSOf4GiBIsRefused

on TestNamedSetFirstOpens
   -- a card's named set came without the set with no name before it, and
   -- the loader went on from that set, which was not there. It is made
   -- first now, as it is when there is one
   local tName
   put _Open("named-set-first.rev") into tName
   TestAssert "a card's named set without the set with no name: the stack opens", tName is "Printer Chooser"
   if tName is not "Printer Chooser" then
      exit TestNamedSetFirstOpens
   end if
   TestAssert "its card's sets", the customPropertySets of card 1 of stack tName is "cREVGeneral"
   TestAssert "the set with no name is empty", the customKeys of card 1 of stack tName is empty
   TestAssert "its fields' text", the text of field 1 of card 1 of stack tName is "Command:" \
         and the text of field "Command" of card 1 of stack tName is empty
   delete stack tName
end TestNamedSetFirstOpens

on TestPatternThatIsNotThere
   -- the flags of the same stack's card say that it has a focusPattern,
   -- and no pattern follows. Getting it, or the card's properties, read it
   -- from the list of patterns, which there was none of. The card does not
   -- have it
   local tName, tProperties
   put _Open("named-set-first.rev") into tName
   if tName is not "Printer Chooser" then
      TestAssert "a card's pattern that is not in the file: the stack opens", false
      exit TestPatternThatIsNotThere
   end if
   TestAssert "a card's pattern that is not in the file: it has none", \
         the focusPattern of card 1 of stack tName is empty
   put the properties of card 1 of stack tName into tProperties
   TestAssert "nor among its properties", tProperties is an array and tProperties["focusPattern"] is empty
   delete stack tName
end TestPatternThatIsNotThere

-- The colors and patterns of the object of the tests below, a line for each
private function _ColorsAndPatterns pObject
   local tProperty, tThey
   repeat for each item tProperty in "foreColor,backColor,hiliteColor,borderColor,topColor,bottomColor,shadowColor,focusColor," & \
         "forePattern,backPattern,hilitePattern,borderPattern,topPattern,bottomPattern,shadowPattern,focusPattern"
      put tProperty & ":" && the tProperty of pObject & return after tThey
   end repeat
   return tThey
end _ColorsAndPatterns

on TestColorsAndPatternsThatAreNotThere
   -- a stack with a button that has two colors and a pattern, in whose file
   -- its flags then say that it has all eight of both. It has as many as are
   -- there, the first ones
   TestSkipIfNot "write"
   local tFile, tFormat, tBytes, tColors, tAt, tName, tThey
   put the tempName into tFile
   repeat for each item tFormat in "2.7,5.5,7.0,8.1"
      create invisible stack "Damaged"
      create button "Colored" in card 1 of stack "Damaged"
      set the foreColor of button 1 of stack "Damaged" to "1,2,3"
      set the backColor of button 1 of stack "Damaged" to "4,5,6"
      set the borderPattern of button 1 of stack "Damaged" to 7
      save stack "Damaged" as tFile with format tFormat
      delete stack "Damaged"

      -- the flags are the two bytes before the number of colors, 2, and the
      -- first color follows
      put URL ("binfile:" & tFile) into tBytes
      put binaryEncode("nnnn", 2, 257, 514, 771) into tColors
      put byteOffset(tColors, tBytes) into tAt
      TestAssert "a button's colors are in the file of the format" && tFormat, tAt > 2
      if tAt > 2 then
         TestAssert "and its flags are before them", byte tAt - 2 to tAt - 1 of tBytes is binaryEncode("n", 2051)
         put numToByte(255) & numToByte(255) into byte tAt - 2 to tAt - 1 of tBytes
         put tBytes into URL ("binfile:" & tFile)
         put _OpenFile(tFile) into tName
         TestAssert "flags for colors that are not there: the stack opens", tName is "Damaged"
         if tName is "Damaged" then
            put _ColorsAndPatterns(the long id of button 1 of stack tName) into tThey
            TestAssertIs "the button has the colors that are there", line 1 to 2 of tThey, \
                  "foreColor: 1,2,3" & return & "backColor: 4,5,6"
            TestAssertIs "and the pattern, as the first one", line 9 of tThey, "forePattern: 7"
            filter lines of tThey with "*: ?*"
            TestAssertIs "and no other", the number of lines of tThey, 3
            delete stack tName
         end if
      end if
   end repeat
   delete file tFile
end TestColorsAndPatternsThatAreNotThere

-- Saves a stack with an image that has a color and a pattern of its own, and
-- returns where they are in the file: the number of its colors, two bytes,
-- then its flags, two more, and the color
private function _SaveAnImage pFile, pFormat
   local tPixels
   repeat 64
      put numToByte(255) after tPixels
   end repeat
   create invisible stack "Damaged"
   create image "Colored" in card 1 of stack "Damaged"
   set the width of image 1 of stack "Damaged" to 4
   set the height of image 1 of stack "Damaged" to 4
   set the imageData of image 1 of stack "Damaged" to tPixels
   set the foreColor of image 1 of stack "Damaged" to "1,2,3"
   set the borderPattern of image 1 of stack "Damaged" to 7
   save stack "Damaged" as pFile with format pFormat
   delete stack "Damaged"
   return byteOffset(binaryEncode("nnnnn", 1, 2049, 257, 514, 771), URL ("binfile:" & pFile))
end _SaveAnImage

on TestImageColorsAndPatternsThatAreNotThere
   -- the same for an image, whose own colors and patterns are in a record
   -- of their own
   TestSkipIfNot "write"
   local tFile, tFormat, tBytes, tAt, tName, tThey
   put the tempName into tFile
   repeat for each item tFormat in "2.7,5.5,7.0,8.1"
      put _SaveAnImage(tFile, tFormat) into tAt
      TestAssert "an image's own color is in the file of the format" && tFormat, tAt > 0
      if tAt > 0 then
         put URL ("binfile:" & tFile) into tBytes
         put numToByte(255) & numToByte(255) into byte tAt + 2 to tAt + 3 of tBytes
         put tBytes into URL ("binfile:" & tFile)
         put _OpenFile(tFile) into tName
         TestAssert "flags for colors that an image does not have: the stack opens", tName is "Damaged"
         if tName is "Damaged" then
            put _ColorsAndPatterns(the long id of image 1 of stack tName) into tThey
            TestAssertIs "the image has the color that is there", line 1 of tThey, "foreColor: 1,2,3"
            TestAssertIs "and the pattern, as the first one", line 9 of tThey, "forePattern: 7"
            filter lines of tThey with "*: ?*"
            TestAssertIs "and no other", the number of lines of tThey, 2
            delete stack tName
         end if
      end if
   end repeat
   delete file tFile
end TestImageColorsAndPatternsThatAreNotThere

on TestImageAfterADamagedOne
   -- an image that says that it has more colors than its file has: its stack
   -- is refused. The next image that was read, of whatever stack, gave the
   -- colors of the damaged one back a second time, and the engine ended
   TestSkipIfNot "write"
   local tFile, tFormat, tGood, tDamaged, tAt, tName
   put the tempName into tFile
   repeat for each item tFormat in "2.7,5.5,7.0,8.1"
      put _SaveAnImage(tFile, tFormat) into tAt
      TestAssert "an image's own color is in the file of the format" && tFormat, tAt > 0
      if tAt > 0 then
         put URL ("binfile:" & tFile) into tGood
         put tGood into tDamaged
         put numToByte(255) & numToByte(255) into byte tAt to tAt + 1 of tDamaged
         put tDamaged into URL ("binfile:" & tFile)
         TestAssertIs "an image with more colors than there are: the stack is refused", _OpenFile(tFile), "refused"
         put tGood into URL ("binfile:" & tFile)
         put _OpenFile(tFile) into tName
         TestAssertIs "a stack with an image that is opened after it", tName, "Damaged"
         if tName is "Damaged" then
            TestAssertIs "and the image's color", the foreColor of image 1 of stack tName, "1,2,3"
            delete stack tName
         end if
      end if
   end repeat
   delete file tFile
end TestImageAfterADamagedOne

on TestCardIdWithTheCompactBitOpens
   -- the top bit of a field's text's card id marks the compact text of
   -- old stack files: the empty text of a field on a card whose id had
   -- that bit was taken for compact text with no string, and strtok went
   -- on from the string it had read last, or from none. It is an empty
   -- field now, as it was before the change
   local tName
   put _Open("card-id-with-the-compact-bit.rev") into tName
   TestAssert "a card id with the compact bit: the stack opens", tName is "Printer Chooser"
   if tName is not "Printer Chooser" then
      exit TestCardIdWithTheCompactBitOpens
   end if
   TestAssert "the empty field is empty", the text of field "Command" of card 1 of stack tName is empty
   TestAssert "its htmlText", the htmlText of field "Command" of card 1 of stack tName is "<p></p>"
   TestAssert "the other field keeps its text", the text of field 1 of card 1 of stack tName is "Command:"
   delete stack tName
end TestCardIdWithTheCompactBitOpens

on TestTextPastItsParagraphIsCut
   -- a style run of 524,294 characters in a paragraph of 6, and the
   -- htmlText read on past the end of the text. The run is cut at its end
   local tName, tField, tStyled
   put _Open("text-past-its-paragraph.livecode") into tName
   TestAssert "a style past its paragraph: the stack opens", tName is "com.livecode.pi.svgiconfilter"
   if tName is not "com.livecode.pi.svgiconfilter" then
      exit TestTextPastItsParagraphIsCut
   end if
   put the long id of field "filterText" of card 1 of stack tName into tField
   TestAssert "the field keeps its text", the text of tField is "Search"
   TestAssert "its htmlText", the htmlText of tField is "<p>Search</p>"
   put the styledText of tField into tStyled
   TestAssert "its styledText: one run, of the text", \
         the number of elements of tStyled[1]["runs"] is 1 and tStyled[1]["runs"][1]["text"] is "Search"
   delete stack tName
end TestTextPastItsParagraphIsCut

on TestNoCardOpens
   -- the length of a key of the stack's custom properties ran on over its
   -- card and first control, and the loading went on from the controls
   -- after them: a stack with controls and no card. Counting its controls
   -- went to the card it did not have, and so did this background and
   -- saving it. It is given a card from the template card now, as the
   -- engine gives a stack one where it first needs it
   local tName, tError, tCopy
   put _Open("no-card.livecode") into tName
   TestAssert "a stack with no card: the stack opens", tName is "com.livecode.pi.svgiconfilter"
   if tName is not "com.livecode.pi.svgiconfilter" then
      exit TestNoCardOpens
   end if
   TestAssert "it has a card", the number of cards of stack tName is 1
   TestAssert "no control is on it", the number of controls of stack tName is 0 \
         and the number of controls of card 1 of stack tName is 0
   TestAssert "no image or field either", the number of images of stack tName is 0 \
         and the number of fields of stack tName is 0
   try
      get the long id of this background of stack tName
   catch tError
   end try
   TestAssert "this background of it is no object", tError is not empty

   -- saved, it is a stack with its card, as any other
   put the tempName into tCopy
   save stack tName as tCopy
   TestAssert "it saves", the result is empty
   delete stack tName
   put _OpenFile(tCopy) into tName
   TestAssert "the saved stack opens", tName is "com.livecode.pi.svgiconfilter"
   if tName is not "refused" then
      TestAssert "with its card", the number of cards of stack tName is 1
      delete stack tName
   end if
   delete file tCopy
end TestNoCardOpens

-- The stacks of the tests below are made and saved here, and then one thing
-- of the file is changed. Showing them, or saving them again, ended OXT-Beyond
-- 0.2.10, or went on for ever: reading them did not.

-- Saves the stack "Damaged" at pFile and deletes it; its bytes
private function _Saved pFile, pFormat
   save stack "Damaged" as pFile with format pFormat
   delete stack "Damaged"
   return URL ("binfile:" & pFile)
end _Saved

-- Opens the stack file with pBytes, and shows its stack; its name
private function _Shown pFile, pBytes, pWhat
   local tName
   put pBytes into URL ("binfile:" & pFile)
   put _OpenFile(pFile) into tName
   TestAssertIs pWhat & ": the stack opens", tName, "Damaged"
   if tName is "Damaged" then
      lock messages
      go invisible stack tName
      unlock messages
   end if
   return tName
end _Shown

on TestAGroupWithoutItsEnd
   -- the stack ends with a group, and the byte that says that the group does is
   -- not there: it ends all the same
   TestSkipIfNot "write"
   local tFile, tFormat, tName, tBytes, tWhat
   put the tempName into tFile
   repeat for each item tFormat in "2.7,5.5,7.0,8.1"
      create invisible stack "Damaged"
      create field "TheField" in card 1 of stack "Damaged"
      set the text of field "TheField" of stack "Damaged" to "Some text"
      group field "TheField" of card 1 of stack "Damaged"
      set the name of group 1 of stack "Damaged" to "TheGroup"
      put _Saved(tFile, tFormat) into tBytes

      put "the format" && tFormat into tWhat
      TestAssert tWhat & ": the group ends, and then the stack", byte -2 to -1 of tBytes is numToByte(6) & numToByte(0)
      delete byte -2 of tBytes
      put _Shown(tFile, tBytes, tWhat) into tName
      if tName is "Damaged" then
         TestAssertIs tWhat & ": what is in the group", the number of controls of group "TheGroup" of stack tName && \
               the text of field "TheField" of group "TheGroup" of stack tName, "1 Some text"
         TestAssertIs tWhat & ": the cards", the number of cards of stack tName, 1
         delete stack tName
      end if
   end repeat
   delete file tFile
end TestAGroupWithoutItsEnd

on TestScrollbarsThatAreNotThere
   -- the flags of a field, or of a group, say that it has both scroll bars,
   -- and none follows: opening its card went to the one that was not there
   TestSkipIfNot "write"
   local tFile, tFormat, tWhich, tName, tBytes, tAt, tWhat, tControl
   put the tempName into tFile
   repeat for each item tFormat in "2.7,5.5,7.0,8.1"
      repeat for each item tWhich in "TheField,TheGroup"
         create invisible stack "Damaged"
         create field "TheField" in card 1 of stack "Damaged"
         set the text of field "TheField" of stack "Damaged" to "Some text"
         group field "TheField" of card 1 of stack "Damaged"
         set the name of group 1 of stack "Damaged" to "TheGroup"
         put _Saved(tFile, tFormat) into tBytes

         -- the flags are the four bytes after the name (which ends with a nul
         -- before 7.0); the bars are the top two bits of the second of them
         put byteOffset(tWhich, tBytes) + the length of tWhich + 1 into tAt
         if tFormat < 7 then
            add 1 to tAt
         end if
         put tWhich && "with scroll bars that are not in the file of the format" && tFormat into tWhat
         TestAssert tWhat & ": it had none", byteToNum(byte tAt of tBytes) < 64
         put numToByte(byteToNum(byte tAt of tBytes) + 192) into byte tAt of tBytes
         put _Shown(tFile, tBytes, tWhat) into tName
         if tName is "Damaged" then
            if tWhich is "TheField" then
               put the long id of field "TheField" of stack tName into tControl
            else
               put the long id of group "TheGroup" of stack tName into tControl
            end if
            TestAssert tWhat & ": it has none", not the vScrollbar of tControl and not the hScrollbar of tControl
            set the width of tControl to 77
            TestAssertIs tWhat & ": its width can be set", the width of tControl, 77
            set the vScrollbar of tControl to true
            set the hScrollbar of tControl to true
            TestAssert tWhat & ": it can be given both", the vScrollbar of tControl and the hScrollbar of tControl
            TestAssertIs tWhat & ": the field's text", the text of field "TheField" of stack tName, "Some text"
            delete stack tName
         end if
      end repeat
   end repeat
   delete file tFile
end TestScrollbarsThatAreNotThere

on TestTextThatNoStyleRunHas
   -- a paragraph of two style runs, "abcd" and "efgh", whose second run does
   -- not go as far as the text, or begins later. A paragraph that its runs
   -- did not cover was laid out for ever (or the engine ended). It has the
   -- text that they have: what a paragraph with one run had already
   TestSkipIfNot "write"
   local tFile, tFormat, tBytes, tAt, tRun, tCase, tDamaged, tWhat, tName, tHtml
   put the tempName into tFile
   repeat for each item tFormat in "2.7,5.5,7.0,8.1"
      create invisible stack "Damaged"
      create field "TheField" in card 1 of stack "Damaged"
      set the text of field "TheField" of stack "Damaged" to "abcdefgh"
      set the textStyle of char 1 to 4 of field "TheField" of stack "Damaged" to "bold"
      put _Saved(tFile, tFormat) into tBytes

      -- where a run begins and how long it is are two numbers, two bytes each,
      -- in bytes of UTF-16: 8 and 8 for the second one
      -- (the field's margins are the same bytes, before its text)
      if tFormat < 7 then
         put byteOffset("g" & numToByte(0) & "h" & numToByte(0), tBytes) into tAt
      else
         put byteOffset("gh", tBytes) into tAt
      end if
      put byteOffset(binaryEncode("nn", 8, 8), tBytes, tAt) into tRun
      TestAssert "the second run is in the file of the format" && tFormat, tAt > 0 and tRun > 0
      if tAt is 0 or tRun is 0 then
         next repeat
      end if
      add tAt to tRun
      repeat for each line tCase in "8,4,<p><b>abcd</b>ef</p>" & return & "8,0,<p><b>abcd</b></p>" & return & \
            "12,4,<p><b>abcd</b>gh</p>"
         put tBytes into tDamaged
         put binaryEncode("nn", item 1 of tCase, item 2 of tCase) into byte tRun to tRun + 3 of tDamaged
         put "a second run at byte" && item 1 of tCase && "of" && item 2 of tCase && "bytes, in the format" && tFormat into tWhat
         put _Shown(tFile, tDamaged, tWhat) into tName
         if tName is "Damaged" then
            put item 3 of tCase into tHtml
            TestAssertIs tWhat & ": its htmlText", the htmlText of field "TheField" of stack tName, tHtml
            TestAssertIs tWhat & ": its text", the text of field "TheField" of stack tName, \
                  replaceText(tHtml, "<[^>]*>", empty)
            put "xyz" after field "TheField" of stack tName
            TestAssertIs tWhat & ": text put after it", the text of field "TheField" of stack tName, \
                  replaceText(tHtml, "<[^>]*>", empty) & "xyz"
            delete stack tName
         end if
      end repeat
   end repeat
   delete file tFile
end TestTextThatNoStyleRunHas

on TestNamedSetAloneIsSaved
   -- a button's custom property set with no name was given one: saving the
   -- stack in a format before 7.0, which always has the set with no name,
   -- went past the button's last set to look for it
   TestSkipIfNot "write"
   local tFile, tFormat, tBytes, tAt, tName, tSet
   put the tempName into tFile
   create invisible stack "Damaged"
   create button "TheButton" in card 1 of stack "Damaged"
   set the theKey of button 1 of stack "Damaged" to "theValue"
   put _Saved(tFile, "7.0") into tBytes

   -- the type of a set, 24, the length of its name, and its type, an array
   put byteOffset(numToByte(24) & numToByte(0) & numToByte(0) & numToByte(13), tBytes) into tAt
   TestAssert "the button's set with no name is in the file", tAt > 0
   if tAt > 0 then
      put numToByte(0) & numToByte(6) & "theSet" into byte tAt + 1 to tAt + 2 of tBytes
      repeat for each item tFormat in "2.7,5.5,7.0,8.1"
         put tBytes into URL ("binfile:" & tFile)
         put _OpenFile(tFile) into tName
         TestAssertIs "a button with a named set alone: the stack opens", tName, "Damaged"
         if tName is not "Damaged" then
            next repeat
         end if
         save stack tName as tFile with format tFormat
         TestAssertIs "and is saved in the format" && tFormat, the result, empty
         delete stack tName
         put _OpenFile(tFile) into tName
         TestAssertIs "the saved stack opens", tName, "Damaged"
         if tName is "Damaged" then
            put the customProperties["theSet"] of button 1 of stack tName into tSet
            TestAssertIs "with the named set", tSet["theKey"], "theValue"
            set the customPropertySet of button 1 of stack tName to empty
            TestAssertIs "and the set with no name is empty", the customKeys of button 1 of stack tName, empty
            delete stack tName
         end if
      end repeat
   end if
   delete file tFile
end TestNamedSetAloneIsSaved

on TestListInACustomPropertyIsSaved
   -- a list, which only an extension's own values have, as the value of a
   -- custom property: no engine writes one there, but a damaged file can
   -- have it. Saving its stack in a format before 7.0, which has nothing for
   -- a list, ended the engine, and so did arrayEncode with such a version
   TestSkipIfNot "write"
   local tFile, tFormat, tBytes, tAt, tName, tSet, tBack
   put the tempName into tFile
   create invisible stack "Damaged"
   create button "TheButton" in card 1 of stack "Damaged"
   set the theKey of button 1 of stack "Damaged" to "abc"
   set the theOther of button 1 of stack "Damaged" to "theValue"
   put _Saved(tFile, "7.0") into tBytes

   -- after the key, the type of its value, a text, 2 bytes for its length,
   -- and the text: a list of two values, neither of them anything, instead
   put byteOffset("theKey", tBytes) into tAt
   TestAssert "the custom property is in the file", tAt > 0 and byte tAt + 9 to tAt + 11 of tBytes is "abc"
   if tAt > 0 then
      put numToByte(15) & binaryEncode("N", 2) & numToByte(0) & numToByte(0) into byte tAt + 6 to tAt + 11 of tBytes
      repeat for each item tFormat in "2.7,5.5,7.0,8.1"
         put tBytes into URL ("binfile:" & tFile)
         put _OpenFile(tFile) into tName
         TestAssertIs "a custom property that is a list: the stack opens", tName, "Damaged"
         if tName is not "Damaged" then
            next repeat
         end if
         put the customProperties of button 1 of stack tName into tSet
         put arrayDecode(arrayEncode(tSet, tFormat)) into tBack
         TestAssertIs "arrayEncode with the version" && tFormat & ": the other property", tBack["theOther"], "theValue"
         save stack tName as tFile with format tFormat
         TestAssertIs "and is saved in the format" && tFormat, the result, empty
         delete stack tName
         put _OpenFile(tFile) into tName
         TestAssertIs "the saved stack opens", tName, "Damaged"
         if tName is "Damaged" then
            TestAssertIs "with the button's other property", the theOther of button 1 of stack tName, "theValue"
            TestAssert "and the key of the list", "theKey" is among the lines of the customKeys of button 1 of stack tName
            delete stack tName
         end if
      end repeat
   end if
   delete file tFile
end TestListInACustomPropertyIsSaved

on TestFontThatIsNotThere
   -- a button with a textSize of its own, whose flags then say that it has no
   -- font, which is not in the file. What is there says still that the size is
   -- its own, and asking for it, or showing it, ended the engine
   TestSkipIfNot "write"
   local tFile, tFormat, tBytes, tAt, tFlags, tName, tButton
   put the tempName into tFile
   repeat for each item tFormat in "2.7,5.5,7.0,8.1"
      create invisible stack "Damaged"
      create button "TheButton" in card 1 of stack "Damaged"
      set the textSize of button 1 of stack "Damaged" to 31
      put _Saved(tFile, tFormat) into tBytes

      -- the flags are the four bytes after the name (which ends with a nul
      -- before 7.0), 8 in the last of them says that there is a font, and the
      -- font is the four bytes after them
      put byteOffset("TheButton", tBytes) + the length of "TheButton" into tAt
      if tFormat < 7 then
         add 1 to tAt
      end if
      put byteToNum(byte tAt + 3 of tBytes) into tFlags
      TestAssert "the button has a font in the format" && tFormat, (tFlags bitAnd 8) > 0
      put numToByte(tFlags - 8) into byte tAt + 3 to tAt + 7 of tBytes
      put _Shown(tFile, tBytes, "a button whose font is not in the file of the format" && tFormat) into tName
      if tName is "Damaged" then
         put the long id of button 1 of stack tName into tButton
         TestAssertIs "it has no size of its own", the textSize of tButton, empty
         TestAssertIs "but that of its stack", the effective textSize of tButton, the effective textSize of stack tName
         TestAssertIs "and its name", the short name of tButton, "TheButton"
         delete stack tName
      end if
   end repeat
   delete file tFile
end TestFontThatIsNotThere

-- What the card of the next test was told, in order
local sTold

on TestSameGroupTwiceIsToldOnce
   -- a card that has the same background group twice, and not its second one:
   -- the messages that open and close the backgrounds went to the group again
   -- and again
   TestSkipIfNot "write"
   local tFile, tFormat, tBytes, tAt, tName, tFirst, tSecond, tThird, tScript, tWhat, tError
   put the tempName into tFile
   repeat for each item tWhat in "preOpenBackground,openBackground,closeBackground"
      put "on" && tWhat && "pId" & return & \
            "send" && quote & "_Told" && tWhat & "," & quote && "& pId to stack" && quote & the short name of me & quote & return & \
            "end" && tWhat & return after tScript
   end repeat
   repeat for each item tFormat in "2.7,5.5,7.0,8.1"
      create invisible stack "Damaged"
      repeat for each item tWhat in "First,Second,Third"
         create field (tWhat && "field") in card 1 of stack "Damaged"
         group field (tWhat && "field") of card 1 of stack "Damaged"
         set the name of it to tWhat
         set the backgroundBehavior of group tWhat of card 1 of stack "Damaged" to true
      end repeat
      put the id of group "First" of stack "Damaged" into tFirst
      put the id of group "Second" of stack "Damaged" into tSecond
      put the id of group "Third" of stack "Damaged" into tThird
      put _Saved(tFile, tFormat) into tBytes

      -- what is on a card is a list of 7 and the id, for each
      put byteOffset(numToByte(7) & binaryEncode("N", tSecond), tBytes) into tAt
      TestAssert "the second group is on the card in the format" && tFormat, tAt > 0
      if tAt > 0 then
         put binaryEncode("N", tFirst) into byte tAt + 1 to tAt + 4 of tBytes
         put tBytes into URL ("binfile:" & tFile)
         put _OpenFile(tFile) into tName
         TestAssertIs "a card with the same group twice: the stack opens", tName, "Damaged"
         if tName is "Damaged" then
            set the script of card 1 of stack tName to tScript
            put empty into sTold
            go invisible stack tName
            close stack tName
            TestAssertIs "each group is told once", sTold, \
                  "preOpenBackground," & tFirst & return & "preOpenBackground," & tThird & return & \
                  "openBackground," & tFirst & return & "openBackground," & tThird & return & \
                  "closeBackground," & tFirst & return & "closeBackground," & tThird & return
            if there is a stack tName then
               delete stack tName
            end if
         end if
      end if
   end repeat
   delete file tFile
end TestSameGroupTwiceIsToldOnce

on _Told pWhat, pId
   put pWhat & comma & pId & return after sTold
end _Told
