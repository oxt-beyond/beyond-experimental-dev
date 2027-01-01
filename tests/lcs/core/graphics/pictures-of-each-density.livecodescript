script "CoreGraphicsPicturesOfEachDensity"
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

-- A picture that comes in several files, one for each density of the screen: "one.png",
-- "one@2x.png", "one@high.png" and so on. An image that is given the plain name has the
-- size of the plain file, whether it is there or not, and shows the file that is made for
-- the size in which it is drawn: the smallest one that is large enough, else the largest.

local sFolder

on TestSetup
   TestSkipIfNot "write"
   put TestMakeFolder() into sFolder
end TestSetup

private command _Start
   create stack "Densities"
   set the defaultStack to "Densities"
   set the rect of stack "Densities" to 100, 100, 300, 300
   set the backgroundColor of stack "Densities" to "255,255,255"
end _Start

on TestTeardown
   if there is a stack "Densities" then delete stack "Densities"
   if sFolder is not empty then TestRemoveFolder sFolder
end TestTeardown

-- A file with one colour
private command _Write pName, pSize, pColour
   local tData
   repeat pSize * pSize
      put binaryEncode("CCCC", 0, item 1 of pColour, item 2 of pColour, item 3 of pColour) after tData
   end repeat
   create image "Work"
   set the rect of image "Work" to 0, 0, pSize, pSize
   set the imageData of image "Work" to tData
   export image "Work" to file (sFolder & "/" & pName) as PNG
   delete image "Work"
end _Write

-- (the result is that of the filename)
private command _Show pName
   local tResult
   if there is not an image "Shown" then create image "Shown"
   set the filename of image "Shown" to empty
   set the filename of image "Shown" to sFolder & "/" & pName
   put the result into tResult
   set the topLeft of image "Shown" to 10, 10
   return tResult
end _Show

-- The colour of the image when 8 dots of it are drawn as pSize
private function _ColourAt pSize
   local tPicture
   export snapshot from rect "12,12,20,20" of card 1 of stack "Densities" at size pSize, pSize to tPicture as PNG
   create image "Work"
   set the text of image "Work" to tPicture
   get the imageData of image "Work"
   delete image "Work"
   return byteToNum(byte 2 of it) & "," & byteToNum(byte 3 of it) & "," & byteToNum(byte 4 of it)
end _ColourAt

on TestTheOneForTheSize
   local tCase
   _Start
   _Write "one.png", 20, "200,0,0"
   _Write "one@2x.png", 40, "0,200,0"
   _Write "one@high.png", 30, "0,0,200"
   _Write "one@extra-low.png", 10, "200,200,0"
   _Show "one.png"
   TestAssertIs "its size is the plain one's", the width of image "Shown", 20
   set the itemDelimiter to ":"
   repeat for each item tCase in "2=200,200,0:4=200,200,0:6=200,0,0:8=200,0,0:10=0,0,200:12=0,0,200:14=0,200,0:16=0,200,0:32=0,200,0"
      set the itemDelimiter to "="
      TestAssertIs "drawn as" && item 1 of tCase && "dots instead of 8", _ColourAt(item 1 of tCase), item 2 of tCase
      set the itemDelimiter to ":"
   end repeat
   -- (the other one alone is a picture like any other)
   _Show "one@2x.png"
   TestAssertIs "the size of one that is named with its density", the width of image "Shown", 40
   TestAssertIs "which is not changed for another", _ColourAt(4), "0,200,0"
end TestTheOneForTheSize

on TestWithoutThePlainOne
   _Start
   _Write "two@extra-high.png", 40, "0,200,0"
   _Write "two@low.png", 15, "0,0,200"
   _Show "two.png"
   TestAssertIs "it is found", the result, empty
   TestAssertIs "its size is that of the plain one", the width of image "Shown", 20
   TestAssertIs "drawn small", _ColourAt(4), "0,0,200"
   TestAssertIs "drawn as it is", _ColourAt(8), "0,200,0"
   TestAssertIs "drawn large", _ColourAt(32), "0,200,0"
end TestWithoutThePlainOne

on TestNamesWithMore
   _Start
   _Write "a@b@ultra-high.png", 80, "100,200,200"
   _Write "a@b@ultra-low.png", 5, "100,100,200"
   _Show "a@b.png"
   TestAssertIs "a name with another @ in it", the width of image "Shown", 20
   TestAssertIs "drawn very small", _ColourAt(2), "100,100,200"
   TestAssertIs "drawn small", _ColourAt(4), "100,200,200"
   _Write "three@cheese.png", 16, "0,200,200"
   _Show "three@cheese.png"
   TestAssertIs "an @ that is no density", the width of image "Shown", 16
   TestAssertIs "is shown", _ColourAt(8), "0,200,200"
   _Show "three.png"
   TestAssertIs "and is no file for another name", the result, "could not open image"
   _Show "none@2x.png"
   TestAssertIs "one that is not there", the result, "could not open image"
end TestNamesWithMore
