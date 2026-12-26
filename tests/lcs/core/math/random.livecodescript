script "CoreMathRandom"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
What scripts get from random(), "any" and the randomSeed, and from
randomBytes() and uuid(), which take their numbers from the system.

The numbers of a seed are the same in every engine since LiveCode's, on every
platform: a stack can deal the same cards again with it, or make the same
level of a game. So these tests know them by heart.
*/

-- The first numbers of random(pLimit) after the seed pSeed
private function _Numbers pSeed, pLimit, pCount
   local tNumbers
   set the randomSeed to pSeed
   repeat pCount times
      put random(pLimit) & comma after tNumbers
   end repeat
   delete the last char of tNumbers
   return tNumbers
end _Numbers

private function _RandomError pLimit
   try
      get random(pLimit)
   catch tError
      return item 1 of tError
   end try
   return empty
end _RandomError

on TestRandomSeed
   TestAssertIs "the seed 0", _Numbers(0, 1000000, 4), "170829,749902,96372,870466"
   TestAssertIs "the seed 1", _Numbers(1, 1000000, 4), "41631,454493,834818,335987"
   TestAssertIs "the seed 4570422", _Numbers(4570422, 1000000, 4), "200005,508672,941223,390494"
   TestAssertIs "a seed below 0", _Numbers(-1, 1000000, 4), "300026,45312,357927,404945"
   TestAssertIs "the largest seed", _Numbers(2147483647, 1000000, 4), "800026,545312,857927,904945"
   TestAssertIs "the smallest seed", _Numbers(-2147483648, 1000000, 4), "670829,249902,596372,370466"
   TestAssertIs "the seed 0 again", _Numbers(0, 1000000, 4), "170829,749902,96372,870466"
end TestRandomSeed

on TestTheRandomSeedAsAProperty
   local tNumber
   set the randomSeed to 4570422
   TestAssertIs "it is what it was set to", the randomSeed, 4570422
   get random(10)
   TestAssertIs "also after a number was taken", the randomSeed, 4570422
   set the randomSeed to -7
   TestAssertIs "below 0 too", the randomSeed, -7
   set the randomSeed to 3.7
   TestAssertIs "it is a whole number", the randomSeed, 4
   put random(1000000) into tNumber
   TestAssertIs "and the numbers are those of the whole number", _Numbers(4, 1000000, 1), tNumber
end TestTheRandomSeedAsAProperty

on TestRandomLimits
   local tMany
   TestAssertIs "with 1 there is no choice", _Numbers(0, 1, 3), "1,1,1"
   TestAssertIs "with 0.5 it is 1", _Numbers(0, 0.5, 3), "1,1,1"
   TestAssertIs "with 2.5 it is up to 3", _Numbers(0, 2.5, 6), "1,3,1,3,2,3"
   TestAssertIs "more than 32 bits", _Numbers(0, 3000000000, 2), "512484109,2249705942"
   -- (a 32-bit engine for Linux multiplies with more places than a number has,
   -- and rounds later: these were always 1 less there)
   if the platform is "linux" and the processor is "x86" then
      put "1538682159505440,6754516559752960" into tMany
   else
      put "1538682159505441,6754516559752961" into tMany
   end if
   TestAssertIs "as many as a number has places for", _Numbers(0, 9007199254740991, 2), tMany
   TestAssertIs "with 0 it is an error", _RandomError(0), 469
   TestAssertIs "less than a half is", _RandomError(0.49), 469
   TestAssertIs "a number below 0 is", _RandomError(-1), 469
   TestAssertIs "too large a number is", _RandomError(1e300), 469
end TestRandomLimits

-- Each number comes about as often as every other
on TestRandomIsEven
   local tCount, tNumber
   set the randomSeed to 1
   repeat 6000 times
      add 1 to tCount[random(6)]
   end repeat
   TestAssertIs "random(6) is one of six", the number of elements of tCount, 6
   repeat with tNumber = 1 to 6
      TestAssert "and" && tNumber && "comes often enough (" & tCount[tNumber] & " of 6000)", \
            tCount[tNumber] > 900 and tCount[tNumber] < 1100
   end repeat
end TestRandomIsEven

-- "any" and "sort by random()" take the next numbers
on TestAny
   local tList, tGot
   put "a,b,c,d,e,f,g,h,i,j" into tList
   set the randomSeed to 0
   repeat 4 times
      put any item of tList after tGot
   end repeat
   TestAssertIs "any item", tGot, "bhai"

   put empty into tGot
   set the randomSeed to 0
   put any char of "abcdefghij" after tGot
   put any word of "a b c d e f g h i j" after tGot
   replace comma with LF in tList
   put any line of tList after tGot
   put random(1000000) after tGot
   TestAssertIs "each takes one number, whatever it is of", tGot, "bha870466"

   put "a b c" into tGot
   set the randomSeed to 0
   put "x" into any word of tGot
   TestAssertIs "into any word", tGot, "x b c"

   put "a,b,c,d,e,f,g,h,i,j" into tGot
   set the randomSeed to 0
   sort items of tGot by random(1000)
   TestAssertIs "sorted by random()", tGot, "a,h,e,g,j,b,f,d,i,c"
end TestAny

on TestAnyObject
   local tStack, tGot, tNumber
   put "CoreMathRandomAny" into tStack
   create invisible stack tStack
   set the defaultStack to tStack
   repeat with tNumber = 1 to 10
      create button ("b" & tNumber)
   end repeat
   set the randomSeed to 0
   repeat 4 times
      put the short name of any button & space after tGot
   end repeat
   TestAssertIs "any button", tGot, "b2 b8 b1 b9 "
   set the randomSeed to 0
   TestAssertIs "any control", the short name of any control, "b2"
   repeat 9 times
      create card
   end repeat
   put empty into tGot
   set the randomSeed to 0
   repeat 4 times
      put the number of any card & space after tGot
   end repeat
   TestAssertIs "any card", tGot, "2 8 1 9 "
   delete stack tStack
end TestAnyObject

-- The first use of encryption set the randomSeed to whatever a piece of memory
-- held. (The numbers themselves went on as before.)
on TestEncryptionLeavesTheSeedAlone
   TestSkipIfNot "security"
   local tNumber
   set the randomSeed to 5
   get the cipherNames
   put random(1000000) into tNumber
   TestAssert "encryption was used", it is not empty
   TestAssertIs "the randomSeed is what it was set to", the randomSeed, 5
   TestAssertIs "and its numbers come", tNumber, 524840
end TestEncryptionLeavesTheSeedAlone

on TestRandomBytes
   TestSkipIfNot "security"
   local tFirst, tSecond, tError
   put randomBytes(32) into tFirst
   put randomBytes(32) into tSecond
   TestAssertIs "as many as were asked for", the number of bytes in tFirst, 32
   TestAssert "others every time", tFirst is not tSecond
   TestAssertIs "none", the number of bytes in randomBytes(0), 0
   TestAssertIs "many", the number of bytes in randomBytes(100000), 100000

   -- They have nothing to do with the randomSeed
   set the randomSeed to 0
   put randomBytes(32) into tFirst
   TestAssertIs "no number of random() is taken for them", random(1000000), 170829
   set the randomSeed to 0
   TestAssert "nor do they come again with the seed", randomBytes(32) is not tFirst
end TestRandomBytes

on TestUUID
   local tForm
   put "^[0-9a-f]{8}-[0-9a-f]{4}-V[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$" into tForm
   TestAssert "one of version 4", matchText(uuid(), replaceText(tForm, "V", "4"))
   TestAssert "the same with its name", matchText(uuid("random"), replaceText(tForm, "V", "4"))
   TestAssert "another every time", uuid() is not uuid()
   -- The two that are made from a name are not those that others make from it
   -- (RFC 9562: "...-3515-..." and "...-568b-..."): two bytes of the third group
   -- have changed places. It has been so since LiveCode 6, and what a stack has
   -- stored under such a name must be found again.
   TestAssertIs "of a name, with MD5", \
         uuid("md5", "6ba7b810-9dad-11d1-80b4-00c04fd430c8", "www.example.com"), \
         "5df41881-3aed-3505-88a7-2f4a814cf09e"
   TestAssertIs "and with SHA-1", \
         uuid("sha1", "6ba7b810-9dad-11d1-80b4-00c04fd430c8", "www.example.com"), \
         "2ed6657d-e927-5b46-95e1-2665a8aea6a2"
   set the randomSeed to 0
   get uuid()
   TestAssertIs "it takes no number of random()", random(1000000), 170829
end TestUUID
