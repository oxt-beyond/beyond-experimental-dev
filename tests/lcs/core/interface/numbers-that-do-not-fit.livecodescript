script "CoreInterfaceNumbersThatDoNotFit"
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

/*
Each kind of object is given numbers that have no room in the integers the
engine keeps, in every property that can be set of it
(_property-tables.txt), and is drawn with them. A script can set any number,
and nobody will look at what most of these give; but the engine must go on,
and what it makes of them must not be left to the compiler. So this test
tells most in the engine with UndefinedBehaviorSanitizer
(.github/workflows/asan.yml), which reported some twenty places when it did
this first, in January 2027.
*/

constant kStack = "NumbersThatDoNotFit"

-- Not numbers, or they change the run itself
constant kNotSet = "altid,backgroundbehavior,behavior,customkeys,customproperties,customproperty,destroystack,destroywindow,editbackground,externals,filename,id,imagesource,key,name,parentscript,password,passkey,properties,script,stackfiles,text,windowshape,xid"

on TestSetup
   create invisible stack kStack
   set the rect of stack kStack to 50,50,450,450
end TestSetup

on TestTeardown
   if there is a stack kStack then delete stack kStack
end TestTeardown

-- The properties that can be set of a kind of object
private function _SettableOf pKind
   local tFile, tTable, tLine, tName, tKinds, tNames
   put the filename of me into tFile
   set the itemDelimiter to "/"
   put "_property-tables.txt" into item -1 of tFile
   put url ("binfile:" & tFile) into tTable
   -- (Git for Windows ends the lines of the file with two characters)
   replace numToChar(13) with empty in tTable
   repeat for each line tLine in tTable
      set the itemDelimiter to tab
      put item 1 of tLine into tName
      put item 3 of tLine into tKinds
      set the itemDelimiter to comma
      if pKind is among the items of tKinds and "[" is not in tName and tName is not among the items of kNotSet then
         put tName & return after tNames
      end if
   end repeat
   return tNames
end _SettableOf

-- Makes an object and says how to name it, and which control it is
private command _Make pKind, pStyle, @rObject, @rControl
   local tKind
   put pKind into tKind
   if pKind is among the items of "char,line" then put "field" into tKind
   if tKind is "stack" then
      put "stack" && quote & kStack & quote into rControl
   else if tKind is "card" then
      put "card 1 of stack" && quote & kStack & quote into rControl
   else
      if tKind is "group" then
         create group "some"
         create button "inside" in group "some"
      else
         do "create" && tKind && quote & "some" & quote
      end if
      put tKind && quote & "some" & quote into rControl
      if pStyle is not empty then
         do "set the style of" && rControl && "to" && quote & pStyle & quote
      end if
      if tKind is "field" then
         set the rect of field "some" to 10,10,200,150
         set the text of field "some" to "hello there" & return & "two" & tab & "three" & return & "four"
      else if pStyle is "polygon" then
         set the points of graphic "some" to "10,10" & return & "100,40" & return & "30,90"
      else if pStyle is "menu" then
         set the menuMode of button "some" to "option"
         set the text of button "some" to "one" & return & "two"
      end if
   end if
   put rControl into rObject
   if pKind is "char" then put "char 2 to 4 of" && rControl into rObject
   if pKind is "line" then put "line 2 of" && rControl into rObject
end _Make

-- Sets and reads every property of an object, which is made anew for each, so
-- that what one does is not hidden by another
private command _TestKind pKind, pStyle
   local tNames, tName, tValue, tObject, tControl, tCount, tPicture
   set the defaultStack to kStack
   put _SettableOf(pKind) into tNames
   put 0 into tCount
   repeat for each line tName in tNames
      _Make pKind, pStyle, tObject, tControl
      set the itemDelimiter to ";"
      repeat for each item tValue in "3000000000;-3000000000;1e300;nan;65536;-32769;3000000000,-1e300;1e300,-1e300,70000,nan"
         try
            do "set the" && tName && "of" && tObject && "to" && quote & tValue & quote
         end try
         try
            do "get the" && tName && "of" && tObject
         end try
      end repeat
      set the itemDelimiter to comma
      if pKind is not among the items of "stack,card" then
         try
            if value("the width of" && tControl) <= 1000 and value("the height of" && tControl) <= 1000 then
               do "export snapshot from" && tControl && "to tPicture as PNG"
            end if
         end try
      end if
      if value("there is a" && tControl) then
         add 1 to tCount
         if pKind is not among the items of "stack,card" then do "delete" && tControl
      end if
   end repeat
   TestAssert pKind && pStyle & ": the list has its properties", the number of lines of tNames > 10
   TestAssertIs pKind && pStyle & ": is there after each of them", tCount, the number of lines of tNames
end _TestKind

on TestStacksAndCards
   _TestKind "stack"
   _TestKind "card"
end TestStacksAndCards

on TestGroups
   _TestKind "group"
end TestGroups

on TestButtons
   _TestKind "button"
   _TestKind "button", "menu"
   _TestKind "button", "checkbox"
end TestButtons

on TestFields
   _TestKind "field"
   _TestKind "char"
   _TestKind "line"
end TestFields

on TestGraphics
   _TestKind "graphic", "polygon"
   _TestKind "graphic", "oval"
   _TestKind "graphic", "roundrect"
end TestGraphics

on TestImagesAndScrollbars
   _TestKind "image"
   _TestKind "scrollbar"
end TestImagesAndScrollbars

on TestPlayers
   _TestKind "player"
end TestPlayers

-- (Places in a field were kept in integers of 16 bits in between. Those down a paragraph have
-- more now, see core/field/tall-paragraphs)
on TestAParagraphThatIsVeryHigh
   local tText, tTop
   set the defaultStack to kStack
   create field "high"
   set the rect of field "high" to 10,10,100,300
   set the fixedLineHeight of field "high" to false
   set the textSize of field "high" to 200
   repeat 400 times
      put "a " after tText
   end repeat
   set the text of field "high" to tText
   go stack kStack
   select after char 700 of field "high"
   TestAssert "the insertion point some 80,000 pixels down is shown", the scroll of field "high" > 32767
   set the scroll of field "high" to 0
   put the formattedTop of char 700 of field "high" into tTop
   TestDiagnostic tTop && the formattedHeight of field "high"
   TestAssert "the place of a char some 80,000 pixels down", tTop > 32767
   delete field "high"
end TestAParagraphThatIsVeryHigh

-- (As wide as that, where the engine lays out a line with tabs)
on TestALineThatIsVeryWide
   local tText
   set the defaultStack to kStack
   create field "wide"
   set the rect of field "wide" to 10,10,100,300
   set the dontWrap of field "wide" to true
   set the textSize of field "wide" to 200
   repeat 1500 times
      put "a" after tText
   end repeat
   set the text of field "wide" to tText & tab & "b" & return & "c" & tab & tText
   go stack kStack
   TestDiagnostic the formattedWidth of field "wide"
   set the textAlign of field "wide" to "right"
   get the formattedRect of char 1502 of field "wide"
   TestDiagnostic it
   TestAssert "the place of a char after the tab", the number of items of it is 4
   delete field "wide"
end TestALineThatIsVeryWide

-- What a group shows after each of these scrolls, one after the other
private function _Scrolls pScrolls
   local tScroll, tSeen
   repeat for each item tScroll in pScrolls
      set the hScroll of group "far" to tScroll
      set the vScroll of group "far" to tScroll
      put the hScroll of group "far" & "/" & the vScroll of group "far" & space after tSeen
   end repeat
   return tSeen
end _Scrolls

-- (From one scroll to the next it can be farther than an integer has room for. That way is
-- what the controls in the group are moved by, and it must lead there all the same)
on TestAScrollThatIsVeryFar
   local tPlace
   set the defaultStack to kStack
   create group "far"
   create button "inside" in group "far"
   set the rect of button "inside" to 10,10,610,610
   set the margins of group "far" to 0
   set the rect of group "far" to 10,10,110,110
   go stack kStack
   put the topLeft of button "inside" into tPlace

   TestAssertIs "a group keeps within its content", \
         _Scrolls("15,-2147483648,15,2147483647,-1,40"), "15/15 0/0 15/15 500/500 0/0 40/40 "
   set the unboundedHScroll of group "far" to true
   set the unboundedVScroll of group "far" to true
   TestAssertIs "and one without limits goes as far as it is told", \
         _Scrolls("15,-2147483648,15,2147483647,-2147483648"), \
         "15/15 -2147483648/-2147483648 15/15 2147483647/2147483647 -2147483648/-2147483648 "
   set the rect of group "far" to 20,10,140,120
   TestAssertIs "also when it is moved and made larger", \
         the hScroll of group "far" & "/" & the vScroll of group "far", "-2147483648/-2147483648"
   set the rect of group "far" to 10,10,110,110
   get _Scrolls(0)
   TestAssertIs "its content is where it was after that", the topLeft of button "inside", tPlace
   delete group "far"

   create field "far"
   set the rect of field "far" to 10,10,110,110
   set the dontWrap of field "far" to true
   set the text of field "far" to "a line that is wider than the field is" & return & return & return & \
         return & return & return & return & return & return & return & return & return & "the last one"
   set the hScroll of field "far" to 15
   set the hScroll of field "far" to -2147483648
   set the vScroll of field "far" to 15
   set the vScroll of field "far" to -2147483648
   TestAssertIs "a field keeps within its text", the hScroll of field "far" & "/" & the vScroll of field "far", "0/0"
   delete field "far"
end TestAScrollThatIsVeryFar

-- The card as a picture, from its upper left corner down to this place
private function _PictureOfCard pRight, pBottom
   local tPicture
   export snapshot from rect ("0,0," & pRight & comma & pBottom) of card 1 of stack kStack to tPicture as PNG
   return tPicture
end _PictureOfCard

-- The lower edge of a control can be farther down than a point can be. The edges of its border
-- with a 3D look went up from the control then, so it had none at its left and its right.
on TestTheBorderOfAVeryHighControl
   local tPicture, tUsual, tHigh
   set the defaultStack to kStack
   create field "high"
   set the threeD of field "high" to true
   set the borderWidth of field "high" to 6
   set the rect of field "high" to 20,20,180,420
   put _PictureOfCard(200, 300) into tUsual
   set the height of field "high" to 40000
   set the topLeft of field "high" to 20,20
   TestAssertIs "it is as high as it was told", the height of field "high", 40000
   put _PictureOfCard(200, 300) into tHigh
   TestAssert "its border is that of a field that ends below the card", tHigh is tUsual
   delete field "high"
end TestTheBorderOfAVeryHighControl

-- (A curve of it was worked out with a number of more than 2147483647. The oval showed a
-- line across, inside of its border)
on TestAnOvalThatIsVeryWide
   local tPixels, tRow, tColumn, tInside, tWrong
   set the defaultStack to kStack
   create graphic "oval"
   set the style of graphic "oval" to "oval"
   set the filled of graphic "oval" to true
   set the backgroundColor of graphic "oval" to "255,0,0"
   set the foregroundColor of graphic "oval" to "0,0,0"
   set the rect of graphic "oval" to "-30000,100,30400,300"
   TestAssertIs "it is as wide as it can be", the width of graphic "oval", 60400
   create image "picture"
   export snapshot from rect "0,0,400,400" of card 1 of stack kStack to image "picture" as PNG
   put the imageData of image "picture" into tPixels
   put 0 into tWrong
   put byte (200 * 400 + 200) * 4 + 2 to (200 * 400 + 200) * 4 + 4 of tPixels into tInside
   repeat with tRow = 104 to 295
      repeat for each item tColumn in "10,200,390"
         if byte (tRow * 400 + tColumn) * 4 + 2 to (tRow * 400 + tColumn) * 4 + 4 of tPixels is not tInside then add 1 to tWrong
      end repeat
   end repeat
   TestAssertIs "its inside is red", tInside, numToByte(255) & numToByte(0) & numToByte(0)
   TestAssertIs "and nothing else is inside of it", tWrong, 0
   delete image "picture"
   delete graphic "oval"
end TestAnOvalThatIsVeryWide

-- (Data of another size than the image's. Its rows begin where no integer may)
on TestImageDataThatIsTooShort
   local tData, tNumber
   set the defaultStack to kStack
   create image "short"
   set the rect of image "short" to 10,10,12,12
   repeat with tNumber = 1 to 10
      put numToByte(tNumber) after tData
   end repeat
   set the imageData of image "short" to tData
   put the imageData of image "short" into tData
   TestAssertIs "the first pixel of each row", \
         binaryEncode("H*H*", "020304", "070809"), \
         byte 2 to 4 of tData & byte 10 to 12 of tData
   TestAssertIs "and the second", binaryEncode("H*", "000000000000"), byte 6 to 8 of tData & byte 14 to 16 of tData
   delete image "short"
end TestImageDataThatIsTooShort

-- (Cards that are printed so large that no integer has room for the place of the next one)
on TestPrintedVeryLarge
   local tFolder, tFile, tScale, tRowsFirst, tRows, tSize
   TestSkipIfNot "external", "revpdfprinter"
   TestSkipIfNot "write"
   set the defaultStack to kStack
   put TestMakeFolder() into tFolder
   put tFolder & "/large.pdf" into tFile
   put the printScale into tScale
   put the printRowsFirst into tRowsFirst
   open printing to pdf tFile
   repeat for each item tRows in "true,false"
      set the printRowsFirst to tRows
      repeat for each item tSize in "2147483648,5000000,1"
         set the printScale to tSize
         repeat 3 times
            print card 1 of stack kStack
         end repeat
      end repeat
   end repeat
   close printing
   set the printScale to tScale
   set the printRowsFirst to tRowsFirst
   TestAssert "they are printed", url ("binfile:" & tFile) begins with "%PDF"
   TestRemoveFolder tFolder
end TestPrintedVeryLarge

-- Each style of a graphic that is partly to the left of the page and above it, and those
-- with a curve as wide as they can be
on TestPrintedBesideThePage
   local tFolder, tFile, tStyle, tRect
   TestSkipIfNot "external", "revpdfprinter"
   TestSkipIfNot "write"
   set the defaultStack to kStack
   put TestMakeFolder() into tFolder
   put tFolder & "/beside.pdf" into tFile
   create graphic "beside"
   set the filled of graphic "beside" to true
   open printing to pdf tFile
   set the itemDelimiter to ";"
   repeat for each item tRect in "-90,-80,50,60;-30000,-20,30400,60"
      repeat for each word tStyle in "rectangle roundrect oval regular"
         set the style of graphic "beside" to tStyle
         set the rect of graphic "beside" to tRect
         print card 1 of stack kStack
      end repeat
   end repeat
   repeat for each word tStyle in "line polygon curve"
      set the style of graphic "beside" to tStyle
      set the points of graphic "beside" to "-90,-80" & return & "50,-10" & return & "20,60"
      print card 1 of stack kStack
   end repeat
   close printing
   TestAssert "it is printed", url ("binfile:" & tFile) begins with "%PDF"
   delete graphic "beside"
   TestRemoveFolder tFolder
end TestPrintedBesideThePage
