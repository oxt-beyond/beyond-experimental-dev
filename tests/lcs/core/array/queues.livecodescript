script "CoreArrayQueues"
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
Arrays that keys go into and out of all the time. The places of keys that are
removed ran out, and then each search for a key that is not there went through
all of the array. How long that takes, and that the keys keep their order, is
tested in libfoundation/test/test_array.cpp; this is about what is in them.
*/

on TestQueue
   local tQueue, tFirst, tWrong
   put 1 into tFirst
   repeat with i = 1 to 30000
      put "value" && i into tQueue[i]
      if i > 2000 then
         if tQueue[tFirst] is not "value" && tFirst then add 1 to tWrong
         delete variable tQueue[tFirst]
         add 1 to tFirst
      end if
   end repeat
   TestAssert "each value was there when its turn came", tWrong is empty
   TestAssert "the last ones are left", the number of elements in tQueue is 2000

   repeat with i = 1 to 30100
      if (tQueue[i] is empty) is (i >= tFirst and i <= 30000) then add 1 to tWrong
   end repeat
   TestAssert "none that was removed, and each that was not", tWrong is empty
end TestQueue

on TestKeysThatComeAndGo
   -- The same keys again and again, in an array that has others
   local tArray, tWrong
   repeat with i = 1 to 300
      put i into tArray["stays" & i]
   end repeat
   repeat with i = 1 to 200
      repeat with j = 1 to 100
         put i into tArray["goes" & (i * 7 + j) mod 1000]
      end repeat
      repeat with j = 1 to 100
         if tArray["goes" & (i * 7 + j) mod 1000] is not i then add 1 to tWrong
         delete variable tArray["goes" & (i * 7 + j) mod 1000]
      end repeat
   end repeat
   repeat with i = 1 to 300
      if tArray["stays" & i] is not i then add 1 to tWrong
   end repeat
   TestAssert "each had its value", tWrong is empty
   TestAssert "none is left behind", the number of elements in tArray is 300
end TestKeysThatComeAndGo

on TestCopyOfAQueue
   -- A copy shares what is in the array until one of the two is changed
   local tQueue, tCopy, tWrong
   repeat with i = 1 to 3000
      put i into tQueue[i]
      if i > 500 then delete variable tQueue[i - 500]
      if i = 2000 then put tQueue into tCopy
   end repeat
   TestAssert "the array went on", the number of elements in tQueue is 500 and tQueue[3000] is 3000 and tQueue[2000] is empty
   TestAssert "the copy stayed", the number of elements in tCopy is 500 and tCopy[2000] is 2000 and tCopy[2001] is empty
   repeat with i = 2001 to 4000
      put i into tCopy[i]
      delete variable tCopy[i - 500]
   end repeat
   repeat with i = 1 to 4000
      if (tCopy[i] is i) is not (i > 3500) then add 1 to tWrong
      if (tQueue[i] is i) is not (i > 2500 and i <= 3000) then add 1 to tWrong
   end repeat
   TestAssert "and each has its own", tWrong is empty
end TestCopyOfAQueue
