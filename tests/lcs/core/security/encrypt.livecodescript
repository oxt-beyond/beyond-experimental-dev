script "CoreSecurity"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

/*
Copyright (C) 2017 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- OXT-Beyond: these run in the web engine (HTML5) too, which links OpenSSL
-- into itself; they used to skip there

on TestRSA
   
   local tPublicPKCS8, tPublicPKCS1, tPrivatePKCS8, tPrivatePKCS1
   put url ("binfile:" & TestGetInputFile("/public_key.pkcs8")) into tPublicPKCS8
   put url ("binfile:" & TestGetInputFile("/public_key.pkcs1")) into tPublicPKCS1
   put url ("binfile:" & TestGetInputFile("/private_key.pkcs8")) into tPrivatePKCS8
   put url ("binfile:" & TestGetInputFile("/private_key.pkcs1")) into tPrivatePKCS1
   
   __TestRoundTripRSA "foo", tPublicPKCS1, "PKCS1", tPrivatePKCS1, "PKCS1"
   __TestRoundTripRSA "foo", tPublicPKCS8, "PKCS8", tPrivatePKCS8, "PKCS8"
   __TestRoundTripRSA "foo", tPublicPKCS1, "PKCS1", tPrivatePKCS8, "PKCS8"
   __TestRoundTripRSA "foo", tPublicPKCS8, "PKCS8", tPrivatePKCS1, "PKCS1"
end TestRSA

on TestRSAPass
   local tPublicPKCS8, tPrivatePKCS1
   put url ("binfile:" & TestGetInputFile("/public_key_pass.pkcs8")) into tPublicPKCS8
   put url ("binfile:" & TestGetInputFile("/private_key_pass.pkcs1")) into tPrivatePKCS1
   
   encrypt "foo" using rsa with private key tPrivatePKCS1 and passphrase "foobar"
   decrypt it using rsa with public key tPublicPKCS8
   TestAssert "decrypt with public key good pass", it is "foo"
   
   get empty
   encrypt "foo" using rsa with public key tPublicPKCS8
   decrypt it using rsa with private key tPrivatePKCS1 and passphrase "foobar"
   TestAssert "decrypt with private key good pass", it is "foo"
   
   get empty
   encrypt "foo" using rsa with private key tPrivatePKCS1 and passphrase "baz"
   TestAssert "encrypt with private key bad pass", it is empty and the result is not empty
   
   get empty
   encrypt "foo" using rsa with public key tPublicPKCS8
   decrypt it using rsa with private key tPrivatePKCS1 and passphrase "baz"
   TestAssert "decrypt with private key bad pass", it is not "foo" and the result is not empty
end TestRSAPass

private command __TestRoundTripRSA pString, pPublicKey, pPublicKeyFormat, pPrivateKey, pPrivateKeyFormat
   local tResult
   encrypt pString using rsa with private key pPrivateKey
   put the result into tResult
   TestAssert "encrypt with private key" & tPass && pPrivateKeyFormat, tResult is empty
   
   -- skipping test because encrypt failed
   if tResult is empty then
      decrypt it using rsa with public key pPublicKey
      put the result into tResult
      TestAssert "decrypt with public key" & tPass && pPublicKeyFormat, it is pString
      TestDiagnostic tResult
   end if
   
   encrypt pString using rsa with public key pPublicKey
   put the result into tResult
   TestAssert "encrypt with public key" & tPass && pPublicKeyFormat, tResult is empty
   TestDiagnostic tResult

   -- skipping test because encrypt failed
   if tResult is empty then
      decrypt it using rsa with private key pPrivateKey
      TestAssert "decrypt with private key" & tPass && pPrivateKeyFormat, it is pString
   end if
end __TestRoundTripRSA

-- A key of more than 2048 bit is an error. Its number was whatever was in
-- memory (0, 32765...), and so could be the text of any other error here
on TestEncryptWithTooManyBits
   local tKey, tError, tText
   put "0123456789abcdef" into tKey
   repeat for each item tBits in "2049,4096,65535"
      repeat for each item tCipher in "aes-128-cbc,nosuchcipher"
         repeat for each item tCommand in "encrypt,decrypt"
            put empty into tError
            put "as it was" into it
            try
               if tCommand is "encrypt" then
                  encrypt "text" using tCipher with key tKey at tBits bit
               else
                  decrypt "text" using tCipher with key tKey at tBits bit
               end if
            catch tError
            end try
            put tCommand && tCipher && "at" && tBits && "bit" into tText
            TestAssert tText && "is error 368", item 1 of line 1 of tError is 368
            TestAssert tText && "leaves it alone", it is "as it was"
         end repeat
      end repeat
   end repeat
end TestEncryptWithTooManyBits

-- The same when something was wrong before: a key that is none, and a wrong
-- passphrase, leave two errors with OpenSSL, and the second came into the
-- result here, in place of the error
on TestEncryptWithTooManyBitsAfterAnError
   local tPrivate, tError, tResult, tBefore, tCommand, tText
   put url ("binfile:" & TestGetInputFile("/private_key_pass.pkcs1")) into tPrivate
   repeat for each item tBefore in "no key,a wrong passphrase"
      repeat for each item tCommand in "encrypt,decrypt"
         if tBefore is "no key" then
            encrypt "foo" using rsa with public key "no key at all"
         else
            encrypt "foo" using rsa with private key tPrivate and passphrase "baz"
         end if
         TestAssert tBefore && "is told", the result is not empty
         put empty into tError
         put "none" into tResult
         try
            if tCommand is "encrypt" then
               encrypt "text" using "aes-128-cbc" with key "0123456789abcdef" at 4096 bit
            else
               decrypt "text" using "aes-128-cbc" with key "0123456789abcdef" at 4096 bit
            end if
            put the result into tResult
         catch tError
         end try
         put tCommand && "at 4096 bit after" && tBefore into tText
         TestAssertIs tText && "is error 368", item 1 of line 1 of tError, 368
         TestAssertIs tText && "has no result", tResult, "none"
      end repeat
   end repeat
end TestEncryptWithTooManyBitsAfterAnError

-- What is wrong is told in the same way whatever was wrong with the call
-- before. (Not which error of OpenSSL's: that is the oldest that it still
-- holds, so it can be one that another test left, where the tests all run in
-- one program, as on Android.)
on TestEncryptErrorsInTurn
   local tKey, tErrors
   put "0123456789abcdef" into tKey
   repeat 2 times
      encrypt "text" using "nosuchcipher" with key tKey
      TestAssert "no such cipher", the result is "invalid cipher name"
      decrypt "not whole" using "aes-128-cbc" with key tKey
      put the result into tErrors[1]
      encrypt "text" using "aes-128-cbc" with key "short"
      TestAssert "a short key", the result is "invalid keystring for specified keysize"
      decrypt "not whole" using "aes-128-cbc" with key tKey
      put the result into tErrors[2]
      TestAssert "data that is not whole after no such cipher", tErrors[1] contains "SSL error"
      TestAssert "data that is not whole after a short key", tErrors[2] contains "SSL error"
      encrypt "text" using "aes-128-cbc" with key tKey
      TestAssert "nothing wrong", the result is empty
   end repeat
end TestEncryptErrorsInTurn
