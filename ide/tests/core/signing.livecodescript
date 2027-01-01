script "SigningAWindowsApp"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- OXT-Beyond: "_internal sign windows" signs a Windows app with a certificate
-- and the key that belongs to it. The key is in a file of the kind that
-- Microsoft's tools make (PVK): as it is, or encrypted with a password, in a
-- strong way or in the weak one that was once the law. A wrong password, or a
-- file that is no such key, is an error, which the engine did not survive.

-- (made for this test, and good for nothing else. The password is "secret")
constant kCertificate = "MIIBrgYJKoZIhvcNAQcCoIIBnzCCAZsCAQExADALBgkqhkiG9w0BBwGgggGDMIIBfzCCASmgAwIBAgIUbNh9gg/pFbzxYc0jA9HNBUNkN2wwDQYJKoZIhvcNAQELBQAwEzERMA8GA1UEAwwIT1hUIHRlc3QwIBcNMjYxMjI3MjIzMzA5WhgPMjEyNjEyMDMyMjMzMDlaMBMxETAPBgNVBAMMCE9YVCB0ZXN0MFwwDQYJKoZIhvcNAQEBBQADSwAwSAJBAMK5+plAnHLCpR5GqZPM7jnBYwbaWntym4VBblFc7M6M9ZmyvFwW5O0vQUm80HgUm2LvkPp6lgpxPY6be8fFA5sCAwEAAaNTMFEwHQYDVR0OBBYEFEP3X7ONKV/QNoJkEJraknDuBiwmMB8GA1UdIwQYMBaAFEP3X7ONKV/QNoJkEJraknDuBiwmMA8GA1UdEwEB/wQFMAMBAf8wDQYJKoZIhvcNAQELBQADQQB5ZBPfoQ78bGYti+5iHVOPoG/pFZHojTMV/NQBUnIPdjbhNiquW9vg2tf+6wgVtKw7B7xqelODsa4cbaT9+BwUMQA="
constant kKey = "HvG1sAAAAAABAAAAAAAAAAAAAAA0AQAABwIAAACkAABSU0EyAAIAAAEAAQCbA8XHe5uOPXEKlnr6kO9imxR40LxJQS/t5BZcvLKZ9YzO7FxRbkGFm3J7WtoGY8E57syTqUYepcJynECZ+rnCo31u6fLhQfev1ztJzkA9Km+GZ82oza2eTmMivu/ql/Kp0dbxA5agWQIhOtXSozjkejKT1Fr9WDmsFiHBet18zUPEymNtF+pcaj4W1jej+Cxf6ti0MfyGwRfDzY/WjCpdwar9+OL1zaZleRY5DzKOqhqRoumpjCBZIgqlTM52mrwbg0xLywcKWAm5fpx3AauiuYDhBW4MZ/qJHKMrr9tRJJERrmdQwYLNIIi6fScS7AMmUmjHLgk/+Qhrwo3mMvHPvF813JJvGnRsES/C2gPOYHvHCZFFErgACDz73z0lhA0="
constant kStrongKey = "HvG1sAAAAAABAAAAAQAAABAAAAA0AQAAOj7Rd5cMWIqdv15C+0sqUwcCAAAApAAAu5B77O1Is9XPF/y0nBUD1nlGiszhFWe/flzjFYoudukkUxRUhSuKRBXjinN3+saU0a91u3NltUyhh0LPEEQynzGLbKpl/qEOncIuMxzwoh2JpZWUSD7g3frx67H//UkKZxUKrS6UNes/YJLH3W29eufdIOg6p4RIzXK0iDOsB/Qfny2eLLrwd+srdYwwGJzlhMUGhVSzr8JzTUxuJm8BMH+0zPxTbcnlIo/orfy8sykt/yCC0SkqNxa8ZWezMbICwrp4iKpgfdVTgibNnB00/94ku2PtS0+31m5JsgNAfzlgOT4j7lX7MRzl03YyrC5WEBm2sGheRU8D9vghwJGFRECw4BJVGKr4fm4eMz6RolgptaXaUgYLlWhJMMuFOiHlVupmZMVte7VjEGXK"
constant kWeakKey = "HvG1sAAAAAABAAAAAQAAABAAAAA0AQAADsj0JyR53sr0IXjENO6VQwcCAAAApAAA42q44Ajku9Mle6JHVwaOT98N8lCnYvuhgc0X27CR0ffvwNXm22UKWX3ZqpYzpRLzVGmw9BiOdOLdUpamlQsYhqdeLv6nnNriZHbLGQP0LpJYKd8GFESNcsqvyZDNEBErmP+wnbgplo80XL84S6SbXVtZe+hG92DD7wYeDxHhB5gNX33QZYnvLXYvNu7hQYW4uU8KRWs6U7BN/1tcbiFzVnY5H12h7/7RWdtfqVH2qHlsAj7C7zts/QppUzFL85BlBeHGbsbVP+Fs2EbKthBisunnTaj6pzwlvBIagoKs7leTt46BhSfcdNx5yvwTF/ZcRrdr/4+qRWA6uGGeO2mSlDl6/RkWua4QFCYFwkzgGH61Cw/mzZVUWFU2SirP1kyzCVQ+PyPfOYtzzERB"

constant kPublicKey = "MFwwDQYJKoZIhvcNAQEBBQADSwAwSAJBAMK5+plAnHLCpR5GqZPM7jnBYwbaWntym4VBblFc7M6M9ZmyvFwW5O0vQUm80HgUm2LvkPp6lgpxPY6be8fFA5sCAwEAAQ=="

-- The same of a key of 520 bit, whose half is no whole number of bytes
constant kOddCertificate = "MIIBsAYJKoZIhvcNAQcCoIIBoTCCAZ0CAQExADALBgkqhkiG9w0BBwGgggGFMIIBgTCCASqgAwIBAgIUFqUjMq5qttx/QMgWkZgLbeu2d0kwDQYJKoZIhvcNAQELBQAwEzERMA8GA1UEAwwIT1hUIHRlc3QwIBcNMjcwMTAxMDEyNjM5WhgPMjEyNjEyMDgwMTI2MzlaMBMxETAPBgNVBAMMCE9YVCB0ZXN0MF0wDQYJKoZIhvcNAQEBBQADTAAwSQJCAOmmlrGb/XU+eKwcnas57thp7NqrR6tfMHYJYEL882y1CcDuvI4gxszDkRLDJOzmlBHqdFAU3RmXLC1gsQXFmQA9AgMBAAGjUzBRMB0GA1UdDgQWBBR92ICfA7AQBQpHPjadfthfTywnNjAfBgNVHSMEGDAWgBR92ICfA7AQBQpHPjadfthfTywnNjAPBgNVHRMBAf8EBTADAQH/MA0GCSqGSIb3DQEBCwUAA0IAQOmaZwvXNMgGwvUyvc1xD5Q9YOWoevw2a2WhsY9jGWv79mfH+1BSDwdDvLzNW4ZkRktMzEw7+9eo+FHs9FVzCT8xAA=="
constant kOddKey = "HvG1sAAAAAABAAAAAAAAAAAAAAA7AQAABwIAAACkAABSU0EyCAIAAAEAAQA9AJnFBbFgLSyXGd0UUHTqEZTm7CTDEpHDzMYgjrzuwAm1bPP8QmAJdjBfq0er2uxp2O45q50crHg+df2bsZam6QXLjeSjq9h5sh2pknvLT64UMKAXvcVPDnJj7LoHpdmtD9mVpvlVqMmMJ93Ssae3/JeL54A64lJDAXM18Qf/oOzmDk3m5VAedDbJai9EgaiPzFsLJeTImNZuMI/Sm7C9w9EVDCnPxcEVDhB+B4QFmBBdtW1p9ns3+V9lHMmktou97QzeC1+50znR4V301IUcovLH6gh3SOsNY0t2QtesrC1JPnGbCwF5VPRpV4fd5XrAH2e+6NS9J6pnU43taCsAmpO4G9bRm/QR8/XO91YfhRxXqiAP4/a0r6BJlL6SDH99nNKcSIPU"
constant kOddPublicKey = "MF0wDQYJKoZIhvcNAQEBBQADTAAwSQJCAOmmlrGb/XU+eKwcnas57thp7NqrR6tfMHYJYEL882y1CcDuvI4gxszDkRLDJOzmlBHqdFAU3RmXLC1gsQXFmQA9AgMBAAE="

-- The digest of what is signed, up to the time of the signature, as
-- OpenXTalk Beyond 0.2.10 made it
constant kUpToTheTime = "7177174f1876ae0bbf2e35502c7a5cf1"
constant kTimeAt = 1194

local sFolder, sTimeStamp

on TestSetup
   put the tempname into sFolder
   create folder sFolder
   _Write "certificate.spc", base64Decode(kCertificate)
   _Write "plain.pvk", base64Decode(kKey)
   _Write "strong.pvk", base64Decode(kStrongKey)
   _Write "weak.pvk", base64Decode(kWeakKey)
   _Write "odd.spc", base64Decode(kOddCertificate)
   _Write "odd.pvk", base64Decode(kOddKey)
   _Write "app.exe", _App()
end TestSetup

on TestTeardown
   local tFile
   repeat for each line tFile in files(sFolder)
      delete file sFolder & "/" & tFile
   end repeat
   delete folder sFolder
end TestTeardown

private command _Write pFile, pBytes
   put pBytes into url ("binfile:" & sFolder & "/" & pFile)
end _Write

private function _Zeros pHowMany
   local tZeros
   repeat pHowMany times
      put numToByte(0) after tZeros
   end repeat
   return tZeros
end _Zeros

-- The least that can be signed: the header for DOS, which says where that of
-- Windows is (at 64), that one's marks for an app of 32 bits, and some bytes
private function _App
   return "MZ" & _Zeros(58) & numToByte(64) & _Zeros(3) \
         & "PE" & _Zeros(2) & numToByte(76) & numToByte(1) & _Zeros(18) & numToByte(11) & numToByte(1) \
         & _Zeros(400) & "What the app does"
end _App

-- What signing the app gives: the error, or nothing. pMore are more of the
-- parameters
private function _Sign pKeyFile, pPassword, pApp, pCertificate, pMore
   local tParameters, tWhich
   repeat for each key tWhich in pMore
      put pMore[tWhich] into tParameters[tWhich]
   end repeat
   if there is a file (sFolder & "/signed.exe") then
      delete file sFolder & "/signed.exe"
   end if
   put sFolder & "/" & pKeyFile into tParameters["privatekey"]
   if pPassword is not empty then
      put pPassword into tParameters["passphrase"]
   end if
   if pApp is empty then
      put "app.exe" into pApp
   end if
   put sFolder & "/" & pApp into tParameters["input"]
   if pCertificate is empty then
      put "certificate.spc" into pCertificate
   end if
   put sFolder & "/" & pCertificate into tParameters["certificate"]
   put sFolder & "/signed.exe" into tParameters["output"]
   _internal sign windows tParameters
   return the result
end _Sign

-- What is before the time of the signature is the same each time
private function _UpToTheTime
   local tHex
   get binaryDecode("H*", md5Digest(byte 1 to kTimeAt - 1 of url ("binfile:" & sFolder & "/signed.exe")), tHex)
   return tHex
end _UpToTheTime

-- Whether the signature was made with the key that belongs to the
-- certificate: with the public one it is a digest again (SHA-1's, as DER has
-- it). It is the last thing in the PKCS#7 message, whose length is in its
-- bytes 3 and 4, behind the app and 8 bytes about it
private function _IsSignedWithTheKey pPublicKey, pKeyBytes
   local tFrom, tMessage, tKey
   put (the number of bytes of _App() + 7) div 8 * 8 + 9 into tFrom
   put byte tFrom to -1 of url ("binfile:" & sFolder & "/signed.exe") into tMessage
   put byte 1 to byteToNum(byte 3 of tMessage) * 256 + byteToNum(byte 4 of tMessage) + 4 of tMessage into tMessage
   put "-----BEGIN PUBLIC KEY-----" & return & pPublicKey & return & "-----END PUBLIC KEY-----" & return into tKey
   decrypt (byte (- pKeyBytes) to -1 of tMessage) using rsa with public key tKey
   return the result is empty and the number of bytes of it is 35 \
         and byte 1 to 15 of it is base64Decode("MCEwCQYFKw4DAhoFAAQU")
end _IsSignedWithTheKey

private command _TestSigned pWhat, pKeyFile, pPassword
   TestAssertIs pWhat, _Sign(pKeyFile, pPassword), empty
   TestAssertIs "   the app is signed", _UpToTheTime(), kUpToTheTime
   TestAssert "   with the key", _IsSignedWithTheKey(kPublicKey, 64)
end _TestSigned

on TestAnAppIsSigned
   _TestSigned "with a key as it is", "plain.pvk"
   _TestSigned "with an encrypted key and its password", "strong.pvk", "secret"
   _TestSigned "with one that is encrypted in the weak way", "weak.pvk", "secret"
end TestAnAppIsSigned

-- Its parts were taken from the wrong places, and the signature was no one's
on TestAKeyWhoseHalfIsNoWholeNumberOfBytes
   TestAssertIs "no error", _Sign("odd.pvk", empty, "app.exe", "odd.spc"), empty
   TestAssert "   signed with the key", _IsSignedWithTheKey(kOddPublicKey, 65)
   _Write "short.pvk", byte 1 to -2 of base64Decode(kOddKey)
   TestAssertIs "one byte of it is missing", _Sign("short.pvk", empty, "app.exe", "odd.spc"), "could not decode private key"
end TestAKeyWhoseHalfIsNoWholeNumberOfBytes

on TestWhatCannotBeSignedWithIsAnError
   TestAssertIs "a wrong password", _Sign("strong.pvk", "Secret"), "bad password specified"
   TestAssertIs "   for one in the weak way", _Sign("weak.pvk", "Secret"), "bad password specified"
   TestAssertIs "no password", _Sign("strong.pvk"), "bad password specified"
   TestAssertIs "a key that is not there", _Sign("none.pvk"), "could not load private key"
   TestAssertIs "a file that is no key", _Sign("certificate.spc"), "could not decode private key"
   _Write "short.pvk", byte 1 to 200 of base64Decode(kKey)
   TestAssertIs "a key that is cut off", _Sign("short.pvk"), "could not decode private key"
   _Write "short.pvk", byte 1 to 20 of base64Decode(kKey)
   TestAssertIs "   in its header", _Sign("short.pvk"), "could not decode private key"
   -- (the last two numbers of the header are the lengths of the salt and the key)
   local tKey, tFirst, tLength
   repeat for each item tFirst in "17,21"
      repeat for each item tLength in "4294967295,2147483648,1000000,4"
         put base64Decode(kKey) into tKey
         put binaryEncode("I", tLength) into byte tFirst to tFirst + 3 of tKey
         _Write "short.pvk", tKey
         TestAssertIs "the length" && tLength && "at" && tFirst, _Sign("short.pvk"), "could not decode private key"
      end repeat
   end repeat
   TestAssertIs "the key of another certificate", _Sign("odd.pvk"), "private key does not match certificate"
end TestWhatCannotBeSignedWithIsAnError

on TestWhatCannotBeSignedIsAnError
   TestAssertIs "a file that is no app", _Sign("plain.pvk", empty, "plain.pvk"), "invalid windows standalone engine file"
   TestAssertIs "a certificate that is not there", _Sign("plain.pvk", empty, "app.exe", "none.spc"), "could not load certificate"
   TestAssertIs "a file that is no certificate", _Sign("plain.pvk", empty, "app.exe", "plain.pvk"), "could not decode certificate"
end TestWhatCannotBeSignedIsAnError

-- The file of a certificate and the time stamp server's reply are "signed data"
-- of PKCS #7. It has other objects, too: these are data, and signed data of
-- which nothing is there
constant kData = "MBMGCSqGSIb3DQEHAaAGBAR0ZXh0"
constant kNothingSigned = "MAsGCSqGSIb3DQEHAg=="
constant kNothingEncrypted = "MAsGCSqGSIb3DQEHBg=="

on TestACertificateFileThatHasNoCertificateIsAnError
   local tObject
   repeat for each item tObject in kData & "," & kNothingSigned & "," & kNothingEncrypted
      _Write "other.spc", base64Decode(tObject)
      TestAssertIs tObject, _Sign("plain.pvk", empty, "app.exe", "other.spc"), "certificate chain empty"
   end repeat
end TestACertificateFileThatHasNoCertificateIsAnError

-- A signature of some other text, with its certificate, as the time stamp server
-- sends it (made for this test, too)
constant kTimeStamp = "MIICVwYJKoZIhvcNAQcCoIICSDCCAkQCAQExDzANBglghkgBZQMEAgEFADAaBgkqhkiG9w0BBwGgDQQLYSBzaWduYXR1cmWgggF9MIIBeTCCASOgAwIBAgIUHXiP0hpfOfjBrhopy11wM9qqWBowDQYJKoZIhvcNAQELBQAwEDEOMAwGA1UEAwwFc3RhbXAwIBcNMjcwMTAxMDc0MTI0WhgPMjEyNjEyMDgwNzQxMjRaMBAxDjAMBgNVBAMMBXN0YW1wMFwwDQYJKoZIhvcNAQEBBQADSwAwSAJBAKVVP+gT1slHQ5RbZ0NnPitC9odIBnQt2WGgakEDt71q5isSMmIsABIqaekLeib6nP2laJHY9mOwxLfqngwfo7cCAwEAAaNTMFEwHQYDVR0OBBYEFL9gnL7nJRhPjdGot2teE2aU/klpMB8GA1UdIwQYMBaAFL9gnL7nJRhPjdGot2teE2aU/klpMA8GA1UdEwEB/wQFMAMBAf8wDQYJKoZIhvcNAQELBQADQQAODrUoWzkCNqcJhaqd0uhxJMkwFVvuvxrwhbdJczBVSaNHlxlR1D9Phjk5dvluGlhLiRS2E/Enc2ZRBhTjL1QxMYGQMIGNAgEBMCgwEDEOMAwGA1UEAwwFc3RhbXACFB14j9IaXzn4wa4aKctdcDPaqlgaMA0GCWCGSAFlAwQCAQUAMA0GCSqGSIb3DQEBAQUABECIBS7tQEROHeqyiEPqv+Cfc3VnbhtInp4C5X3xS+EOMYpau7AKpqduBwPInYDl5Yosgk7Jyh1qajqOz2OXrNzX"

-- What the time stamp server replies. (The engine sends the message for a url
-- to the object whose script is running)
on postURL pData, pUrl
   return empty with urlResult sTimeStamp
end postURL

on TestAnAppIsSignedWithATimeStamp
   local tMore, tReply
   put "http://timestamp.example/" into tMore["timestamper"]
   put kTimeStamp into sTimeStamp
   TestAssertIs "with a time stamp", _Sign("plain.pvk", empty, empty, empty, tMore), empty
   TestAssert "   which is in the file", \
         url ("binfile:" & sFolder & "/signed.exe") contains byte -64 to -1 of base64Decode(kTimeStamp)
   repeat for each item tReply in kData & "," & kNothingSigned & "," & kNothingEncrypted & ",bm90IGEgdGltZQ==,,?"
      put tReply into sTimeStamp
      TestAssertIs "the reply" && quote & tReply & quote, \
            _Sign("plain.pvk", empty, empty, empty, tMore), "invalid timestamp returned"
   end repeat
end TestAnAppIsSignedWithATimeStamp

-- An app's web address is in its signature when it has ASCII characters alone.
-- With others it is left out
on TestTheUrlOfAnApp
   local tMore, tUrl, tWithout
   put "http://openxtalk.example/" into tMore["url"]
   TestAssertIs "a url", _Sign("plain.pvk", empty, empty, empty, tMore), empty
   TestAssert "   which is in the file", url ("binfile:" & sFolder & "/signed.exe") contains tMore["url"]
   repeat for each item tUrl in "228,20013,128512"
      put "http://" & numToCodepoint(tUrl) & ".example/" into tMore["url"]
      TestAssertIs "one with character" && tUrl, _Sign("plain.pvk", empty, empty, empty, tMore), empty
      TestAssert "   which is not", not (url ("binfile:" & sFolder & "/signed.exe") contains ".example/")
   end repeat
end TestTheUrlOfAnApp

-- Its description can have the characters of most scripts, but none beyond the
-- first 65536: one with such a character is left out
on TestTheDescriptionOfAnApp
   local tMore
   put "Ein Programm f" & numToCodepoint(252) & "r " & numToCodepoint(20013) into tMore["description"]
   TestAssertIs "a description", _Sign("plain.pvk", empty, empty, empty, tMore), empty
   TestAssert "   which is in the file", \
         url ("binfile:" & sFolder & "/signed.exe") contains textEncode(tMore["description"], "UTF-16BE")
   put "A program" && numToCodepoint(128512) into tMore["description"]
   TestAssertIs "one with an emoji", _Sign("plain.pvk", empty, empty, empty, tMore), empty
   TestAssert "   which is not", \
         not (url ("binfile:" & sFolder & "/signed.exe") contains textEncode("A program", "UTF-16BE"))
end TestTheDescriptionOfAnApp

-- The numbers of a key belong together. With one of them damaged it still
-- matched the certificate, and the signature was one that nobody could check
on TestAKeyWithADamagedNumberIsAnError
   local tKey
   put base64Decode(kKey) into tKey
   -- (byte 120 is one of the first prime, and the twentieth from the end one of
   -- the private number. With only one of them damaged, OpenSSL makes the right
   -- signature from the other)
   put numToByte(byteToNum(byte 120 of tKey) bitXor 1) into byte 120 of tKey
   put numToByte(byteToNum(byte -20 of tKey) bitXor 1) into byte -20 of tKey
   _Write "damaged.pvk", tKey
   TestAssertIs "a damaged key", _Sign("damaged.pvk"), "signature build error"
end TestAKeyWithADamagedNumberIsAnError
