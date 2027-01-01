script "CoreSecurityEncryptWithRsa"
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
"encrypt ... using rsa" and "decrypt ... using rsa", with what another
program makes of the same keys: what the private key encrypts is the same
each time, and is worked out here from PKCS#1 (the message behind 0, 1, the
bytes 255 and 0, to the power of the key's private exponent). What the
public key encrypts has random bytes, so one such text is here, made by

  openssl pkeyutl -encrypt -pubin -inkey public_key.pkcs8 -in foo

The result is compared up to what OpenSSL calls the error, which another
version of it can word in another way.
*/

constant kFooForThePrivateKey = "MuF5j6gZEKK1zi0ckKAoLG+jtkoKbVA9UJjE/SwtT1OCqUXBdED3fmxvhkXgy/6nsqcNGFQrg8UCPinwIbSR28xLeIre9u+k97x7VPQwr1wPfDe2qnuxD/MITbEQJ2hjNdBLiGjD6B60lnqEQiw8Sj0sVL+Tn4PCBjJl/c6EDXZMlflnAdndnCscZGMgCzF3vvkr2Cs9cAc97GSaBaPhryRcnMKi5fUKVeFLyRzSdZ/CFXy0zdD8+tfpRyMAj8BFaaHeAKV5R10Ea/pfRKk/ie0DAuviDAUyQqCC14nH6THpP59VZoFmvzDQ4RHxrCR1FPXAoFgYdKRfy5unXkhq9Q=="

-- A pair of keys for RSA-PSS (512 bit, for SHA-256 alone), and one for the
-- curve P-256. They are good for nothing but this.
constant kPssPrivate = "MIIBgwIBADA8BgkqhkiG9w0BAQowL6APMA0GCWCGSAFlAwQCAQUAoRwwGgYJKoZIhvcNAQEIMA0GCWCGSAFlAwQCAQUABIIBPjCCAToCAQACQQCa5fuWEVf2oAc6GuU/M0uIN19rpgTq7D0rn9EQpXPGVbuHXy6pk5a7cJXU+9Erqu7p41JCdzUAJJImDt794nfnAgMBAAECQHSQeUE3EADx8D5TmwxyZ3a8ZLw3lR/MY0P+4m8qcvNeySGEycjeop8QcoWeG5QxzcPBTnw7dqSpKYqeBwq8IDECIQDJ7oegKUObZKR3BzwtAqrCYZ9Nztb+vniNfN176Fz/KwIhAMRfiTXVbdTgc658GrkmczPNPErPaOzjmvB9l6hzMuw1AiBmhsiv5iOgc3IZyT+hbtg6h4x12g5JG3ZkCEEAV5NYLwIhAJpnK/HCMSuymALX3gM6slZGx2NjFfM9OzRg7AAtJBsJAiBVjpRoN64ZQi70SVguyZUp14t8QpbLZteNIbinJHVnYQ=="
constant kPssPublic = "MIGLMDwGCSqGSIb3DQEBCjAvoA8wDQYJYIZIAWUDBAIBBQChHDAaBgkqhkiG9w0BAQgwDQYJYIZIAWUDBAIBBQADSwAwSAJBAJrl+5YRV/agBzoa5T8zS4g3X2umBOrsPSuf0RClc8ZVu4dfLqmTlrtwldT70Suq7unjUkJ3NQAkkiYO3v3id+cCAwEAAQ=="
constant kCurvePrivate = "MIGHAgEAMBMGByqGSM49AgEGCCqGSM49AwEHBG0wawIBAQQg9FQBvaoQ8m268bTtv04oOe+pjr6OQb9OLk+CHmj8XzmhRANCAASI47PbtSgDGxXdlyG9xKxJDm2er5NWMA8KaLdtxPgDm40ApfkiumZ+fsYrij4W8JfUncXubXaXYrCva8lmdW4q"
constant kCurvePublic = "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEiOOz27UoAxsV3ZchvcSsSQ5tnq+TVjAPCmi3bcT4A5uNAKX5Irpmfn7GK4o+FvCX1J3F7m12l2Kwr2vJZnVuKg=="

-- One of 64 bit: fewer bytes than the padding of a message has
constant kTinyPrivate = "MEACAQACCQCxJlB9xf16ZQIDAQABAghTm6Sy3m9wxQIFAOFWCScCBQDJQZ+TAgUAm00goQIFAI9zOAMCBQC3Hmgh"

private function _Key pFile
   return url ("binfile:" & TestGetInputFile("/" & pFile))
end _Key

private function _Pem pKind, pBase64
   local tPem
   put "-----BEGIN" && pKind & "-----" & return into tPem
   repeat while pBase64 is not empty
      put char 1 to 64 of pBase64 & return after tPem
      delete char 1 to 64 of pBase64
   end repeat
   return tPem & "-----END" && pKind & "-----" & return
end _Pem

private function _Bytes pHowMany
   local tBytes, tIndex
   repeat with tIndex = 1 to pHowMany
      put numToByte((tIndex * 37 + 11) mod 256) after tBytes
   end repeat
   return tBytes
end _Bytes

private function _Md5 pBytes
   local tHex
   get binaryDecode("H*", md5Digest(pBytes), tHex)
   return tHex
end _Md5

-- The result, without OpenSSL's own words for it
private function _Error pResult
   local tAt
   put offset(" (SSL error: ", pResult) into tAt
   if tAt > 0 then
      return char 1 to tAt - 1 of pResult
   end if
   return pResult
end _Error

on TestWhatThePrivateKeyEncrypts
   local tFile, tLine, tMessage
   repeat for each item tFile in "private_key.pkcs1,private_key.pkcs8"
      repeat for each line tLine in "0,d58e5b03240e8804173f7cc7f43c71d6" & return & "3,e0827401e28258b7452bb8b1838eeab1" & return & "244,ffc4354608c48b1349951ff872d3c044"
         if item 1 of tLine is 3 then
            put "foo" into tMessage
         else
            put _Bytes(item 1 of tLine) into tMessage
         end if
         encrypt tMessage using rsa with private key _Key(tFile)
         TestAssertIs tFile & "," && item 1 of tLine && "bytes: no error", the result, empty
         TestAssertIs "   what it gives", _Md5(it), item 2 of tLine
         decrypt it using rsa with public key _Key("public_key.pkcs1")
         TestAssertIs "   the public key reads it", the result, empty
         TestAssert "   and gives the message", it is tMessage
      end repeat
   end repeat
end TestWhatThePrivateKeyEncrypts

on TestWhatThePublicKeyEncrypts
   local tFile, tSize, tOne, tOther
   decrypt base64Decode(kFooForThePrivateKey) using rsa with private key _Key("private_key.pkcs1")
   TestAssertIs "what another program encrypted: no error", the result, empty
   TestAssertIs "   and is read", it, "foo"
   repeat for each item tFile in "public_key.pkcs1,public_key.pkcs8"
      repeat for each item tSize in "0,1,244"
         encrypt _Bytes(tSize) using rsa with public key _Key(tFile)
         TestAssertIs tFile & "," && tSize && "bytes: no error", the result, empty
         put it into tOne
         encrypt _Bytes(tSize) using rsa with public key _Key(tFile)
         put it into tOther
         TestAssertIs "   how long it is", the number of bytes of tOne, 256
         TestAssert "   another one each time", tOne is not tOther
         decrypt tOne using rsa with private key _Key("private_key.pkcs8")
         TestAssertIs "   the private key reads it", the result, empty
         TestAssert "   and gives the message", it is _Bytes(tSize)
      end repeat
   end repeat
end TestWhatThePublicKeyEncrypts

on TestAMessageOfAWrongSize
   local tSize
   put "as it was" into it
   repeat for each item tSize in "245,246,256,400"
      encrypt _Bytes(tSize) using rsa with private key _Key("private_key.pkcs1")
      TestAssertIs "with" && tSize && "bytes for the private key", the result, "error: message too large"
      encrypt _Bytes(tSize) using rsa with public key _Key("public_key.pkcs8")
      TestAssertIs "with" && tSize && "bytes for the public key", the result, "error: message too large"
   end repeat
   repeat for each item tSize in "0,1,255,257"
      decrypt _Bytes(tSize) using rsa with private key _Key("private_key.pkcs1")
      TestAssertIs "with" && tSize && "bytes to read with the private key", the result, "error: invalid message size"
      decrypt _Bytes(tSize) using rsa with public key _Key("public_key.pkcs8")
      TestAssertIs "with" && tSize && "bytes to read with the public key", the result, "error: invalid message size"
   end repeat
   TestAssertIs "nothing is given", it, "as it was"
end TestAMessageOfAWrongSize

on TestWhatWasNotEncryptedWithTheKey
   local tTooLarge
   put "as it was" into it
   decrypt _Bytes(256) using rsa with public key _Key("public_key.pkcs8")
   TestAssertIs "read with the public key", _Error(the result), "error: SSL operation failed"
   repeat 256 times
      put numToByte(255) after tTooLarge
   end repeat
   decrypt tTooLarge using rsa with public key _Key("public_key.pkcs8")
   TestAssertIs "a larger number than the public key's", _Error(the result), "error: SSL operation failed"
   decrypt tTooLarge using rsa with private key _Key("private_key.pkcs8")
   TestAssertIs "a larger number than the private key's", _Error(the result), "error: SSL operation failed"
   TestAssertIs "nothing is given", it, "as it was"
end TestWhatWasNotEncryptedWithTheKey

-- What was encrypted for somebody else. LiveCode 9.6.3 has an error for it. With
-- OpenSSL 3 there is none, and "it" has random bytes, so that an error tells
-- nobody anything about the message. They are the same each time for a message,
-- and never the message
on TestWhatWasEncryptedForAnotherKey
   local tGiven, tIndex, tSecret
   repeat with tIndex = 1 to 20
      put "message" && tIndex into tSecret
      encrypt tSecret using rsa with public key _Key("public_key_pass.pkcs8")
      TestAssertIs "encrypted for the other key", the result, empty
      put it into tGiven
      put "as it was" into it
      decrypt tGiven using rsa with private key _Key("private_key.pkcs8")
      TestAssert "it is not the message", it is not tSecret
   end repeat
   decrypt tGiven using rsa with private key _Key("private_key_pass.pkcs1") and passphrase "foobar"
   TestAssertIs "the right key still reads it", it, tSecret
end TestWhatWasEncryptedForAnotherKey

-- There is no message that such a key can read. OpenSSL 3 had no error for most of
-- them, and what it gave was something else each time
on TestAKeyThatIsTooSmallForAnyMessage
   local tKey, tByte
   put _Pem("RSA PRIVATE KEY", kTinyPrivate) into tKey
   put "as it was" into it
   repeat with tByte = 0 to 100
      decrypt numToByte(tByte) & "1234567" using rsa with private key tKey
      if _Error(the result) is not "error: SSL operation failed" then
         exit repeat
      end if
   end repeat
   TestAssertIs "each is an error", _Error(the result), "error: SSL operation failed"
   TestAssertIs "nothing is given", it, "as it was"
end TestAKeyThatIsTooSmallForAnyMessage

on TestWhatIsNoKeyForRsa
   local tKey, tName, tRole, tCommand
   put _Pem("PRIVATE KEY", kCurvePrivate) into tKey["private"]["a private key of a curve"]
   put _Pem("PUBLIC KEY", kCurvePublic) into tKey["public"]["a public key of a curve"]
   put _Key("public_key.pkcs8") into tKey["private"]["the public key for the private one"]
   put _Key("private_key.pkcs8") into tKey["public"]["the private key for the public one"]
   put _Pem("RSA PUBLIC KEY", "MAA=") into tKey["public"]["a key without numbers"]
   put line 1 to 3 of _Key("public_key.pkcs1") into tKey["public"]["a public key that is cut off"]
   put line 1 to 3 of _Key("private_key.pkcs1") into tKey["private"]["a private key that is cut off"]
   repeat for each item tRole in "private,public"
      put "no key at all" into tKey[tRole]["words"]
      put empty into tKey[tRole]["nothing"]
   end repeat
   put "as it was" into it
   repeat for each item tRole in "private,public"
      repeat for each key tName in tKey[tRole]
         repeat for each item tCommand in "encrypt,decrypt"
            if tRole is "private" and tCommand is "encrypt" then
               encrypt "foo" using rsa with private key tKey[tRole][tName]
            else if tRole is "private" then
               decrypt _Bytes(256) using rsa with private key tKey[tRole][tName]
            else if tCommand is "encrypt" then
               encrypt "foo" using rsa with public key tKey[tRole][tName]
            else
               decrypt _Bytes(256) using rsa with public key tKey[tRole][tName]
            end if
            TestAssertIs tName && "(" & tRole & "," && tCommand & ")", _Error(the result), "error: invalid key"
         end repeat
      end repeat
   end repeat
   TestAssertIs "nothing is given", it, "as it was"
end TestWhatIsNoKeyForRsa

-- Such a key says that it is for signatures of a newer kind. Its numbers are
-- those of any RSA key, and that is what was always made of it.
on TestAKeyForPss
   encrypt "foo" using rsa with private key _Pem("PRIVATE KEY", kPssPrivate)
   TestAssertIs "the private key encrypts", the result, empty
   TestAssertIs "   what it gives", _Md5(it), "40a1064d92f9cf7562093b4bf67a4c9f"
   decrypt it using rsa with public key _Pem("PUBLIC KEY", kPssPublic)
   TestAssertIs "   the public key reads it", the result, empty
   TestAssertIs "   and gives the message", it, "foo"
   encrypt "foo" using rsa with public key _Pem("PUBLIC KEY", kPssPublic)
   TestAssertIs "the public key encrypts", the result, empty
   decrypt it using rsa with private key _Pem("PRIVATE KEY", kPssPrivate)
   TestAssertIs "   the private key reads it", the result, empty
   TestAssertIs "   and gives the message", it, "foo"
end TestAKeyForPss

on TestWordsAroundAKey
   local tPublic
   put _Key("public_key.pkcs1") into tPublic
   encrypt "foo" using rsa with private key ("Mine:" & return & return & _Key("private_key.pkcs1") & "That was it" & return)
   TestAssertIs "around the private key", the result, empty
   decrypt it using rsa with public key ("Yours:" & return & return & tPublic & "That was it" & return)
   TestAssertIs "around the public key", the result, empty
   TestAssertIs "   and it gives the message", it, "foo"
end TestWordsAroundAKey
