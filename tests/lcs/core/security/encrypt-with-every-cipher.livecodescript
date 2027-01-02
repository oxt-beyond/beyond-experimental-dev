script "CoreSecurityEncryptWithEveryCipher"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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
"encrypt" and "decrypt" with each cipher that the cipherNames have, and data
of many lengths, with a password and with a key. What is encrypted comes back
as it was. Some ciphers cannot do that for every length, or not at all: what
comes back from those is the error, and "it" stays as it was.
*/

private function _Bytes pHowMany
   local tBytes, tIndex
   repeat with tIndex = 1 to pHowMany
      put numToByte((tIndex * 37 + 11) mod 256) after tBytes
   end repeat
   return tBytes
end _Bytes

-- The ciphers that have an error for some data or for all: those that say
-- whether what they decrypt was changed (they need a tag for that, which
-- "encrypt" does not give), those that encrypt keys, XTS, which needs 16
-- bytes, and those that make a digest too, for TLS, which pads its data itself
private function _CanFail pCipher
   local tKind
   repeat for each item tKind in "ccm,gcm,ocb,wrap,xts,hmac"
      if pCipher contains tKind then
         return true
      end if
   end repeat
   return false
end _CanFail

-- What is wrong with it, or empty
private function _WrongWith pCipher, pBits, pLength, pHow
   local tText, tKey, tGiven, tResult
   put _Bytes(pLength) into tText
   put _Bytes(pBits div 8) into tKey
   put "as it was" into it
   if pHow is "password" then
      encrypt tText using pCipher with password "secret"
   else
      encrypt tText using pCipher with key tKey and IV "0123456789abcdef"
   end if
   put the result into tResult
   put it into tGiven
   if tResult is empty then
      put "as it was" into it
      if pHow is "password" then
         decrypt tGiven using pCipher with password "secret"
      else
         decrypt tGiven using pCipher with key tKey and IV "0123456789abcdef"
      end if
      put the result into tResult
      if tResult is empty then
         if it is tText and the number of bytes of it is pLength then
            return empty
         end if
         return pLength && "bytes with a" && pHow & ": another text comes back" & return
      end if
   end if
   if _CanFail(pCipher) and it is "as it was" then
      return empty
   end if
   return pLength && "bytes with a" && pHow & ":" && tResult & return
end _WrongWith

on TestWhatEachCipherEncryptsComesBack
   local tLine, tLength, tHow, tWrong, tError
   repeat for each line tLine in the cipherNames
      put empty into tWrong
      repeat for each item tLength in "0,1,7,8,9,15,16,17,24,37,64,100"
         repeat for each item tHow in "password,key"
            try
               put _WrongWith(item 1 of tLine, item 2 of tLine, tLength, tHow) after tWrong
            catch tError
               -- (an error that OpenSSL has no words for)
               if not _CanFail(item 1 of tLine) then
                  put tLength && "bytes with a" && tHow && "throw" && line 1 of tError & return after tWrong
               end if
            end try
         end repeat
      end repeat
      TestAssertIs item 1 of tLine, tWrong, empty
   end repeat
end TestWhatEachCipherEncryptsComesBack
