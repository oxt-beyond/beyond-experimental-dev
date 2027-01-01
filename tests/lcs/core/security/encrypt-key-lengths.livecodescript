script "CoreSecurityEncryptKeyLengths"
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
"encrypt" and "decrypt" with a cipher whose key can have any length (bf,
cast5, rc2 and rc4), "at" another number of bits than the cipherNames have.
LiveCode took such a key, and then encrypted with the 16 bytes that are the
cipher's own length: the first 16 of a longer key, zeros behind a shorter
one, and with a password the same whatever the number was. So that is how
what it encrypted is read. With OpenSSL 3 each of these was the error "no
key set".

The encrypted texts are those of LiveCode's calls of OpenSSL 1.1.1.
*/

constant kText = "abcdefgh12345"
constant kDigits = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"

private command _Test pCipher, pBits, pKey, pExpected
   local tName, tGiven
   put pCipher && "at" && pBits && "bit" into tName
   encrypt kText using pCipher with key pKey at pBits bit
   put it into tGiven
   TestAssertIs tName & ": no error", the result, empty
   TestAssertIs "   what it gives", base64Encode(tGiven), pExpected
   put "unread" into it
   decrypt tGiven using pCipher with key pKey at pBits bit
   TestAssertIs "   no error as it is read", the result, empty
   TestAssertIs "   and it is the text", it, kText
end _Test

on TestKeysOfOtherLengths
   _Test "bf", 40, "01234", "I1jN4ENbVJbW8GxbJZDOsA=="
   _Test "bf", 64, "01234567", "g8pLF0B+DjDKJzxwpcQMug=="
   _Test "bf", 192, char 1 to 24 of kDigits, "PYaYta8cu3gDkwpXE6/lTQ=="
   _Test "bf", 256, char 1 to 32 of kDigits, "PYaYta8cu3gDkwpXE6/lTQ=="
   _Test "bf", 448, char 1 to 56 of kDigits, "PYaYta8cu3gDkwpXE6/lTQ=="
   _Test "bf-ecb", 256, char 1 to 32 of kDigits, "PYaYta8cu3gOtt66YQ82dg=="
   _Test "cast5-cbc", 40, "01234", "rehLmynl8zRfpJCmT0opLA=="
   _Test "cast5-cbc", 256, char 1 to 32 of kDigits, "UYcc2PQNaz+xzpxmJ0KaBQ=="
   _Test "rc2", 40, "01234", "nhHuKt/Bcnj1UubohQjF1Q=="
   _Test "rc2", 256, char 1 to 32 of kDigits, "jujifDimsY3dQ9n+fo/irQ=="
   _Test "rc4", 40, "01234", "oDzOm5awt3zof9Oubw=="
   _Test "rc4", 256, char 1 to 32 of kDigits, "5QojPZgox/A4xGmq9Q=="
end TestKeysOfOtherLengths

on TestThePasswordGivesTheKeyOfTheCipher
   local tLine, tCipher, tBits
   repeat for each line tLine in "bf,U2FsdGVkX18xMjM0NTY3OIZeOcAv6DzHJxiL6iBF/Oc=" & return & \
         "cast5-cbc,U2FsdGVkX18xMjM0NTY3OM99ksnBIthRNEkix8VqVYQ=" & return & \
         "rc2,U2FsdGVkX18xMjM0NTY3OIG3Hv8Q+wuOYcSWKIfEe8E=" & return & \
         "rc4,U2FsdGVkX18xMjM0NTY3OHOKptX2E7ExmVf57B4="
      put item 1 of tLine into tCipher
      repeat for each item tBits in "0,40,128,256,448"
         encrypt kText using tCipher with password "secret" and salt "12345678" at tBits bit
         TestAssertIs tCipher && "at" && tBits && "bit: no error", the result, empty
         TestAssertIs "   what it gives", base64Encode(it), item 2 of tLine
         put "unread" into it
         decrypt base64Decode(item 2 of tLine) using tCipher with password "secret" at tBits bit
         TestAssertIs "   no error as it is read", the result, empty
         TestAssertIs "   and it is the text", it, kText
      end repeat
   end repeat
end TestThePasswordGivesTheKeyOfTheCipher

-- Each of these has the one length that the cipherNames say, and no cipher
-- has a key of less than a byte
on TestALengthThatTheCipherDoesNotHave
   local tLine, tCipher, tBits, tWhat
   put "as it was" into it
   repeat for each line tLine in "aes-128-cbc,256" & return & "aes-256-cbc,128" & return & \
         "des-ede3-cbc,128" & return & "aes-256-cbc,4" & return & "bf,4" & return & "rc4,7" & return & \
         "aes-128-xts,128" & return & "aes-256-xts,256"
      put item 1 of tLine into tCipher
      put item 2 of tLine into tBits
      put tCipher && "at" && tBits && "bit" into tWhat
      encrypt kText using tCipher with password "secret" at tBits bit
      TestAssert tWhat && "is an error", the result contains "invalid key length"
      decrypt "Salted__12345678" & kText using tCipher with password "secret" at tBits bit
      TestAssert "   and to decrypt", the result contains "invalid key length"
      encrypt kText using tCipher with key (char 1 to (tBits div 8) of kDigits) at tBits bit
      TestAssert "   and with a key", the result contains "invalid key length"
   end repeat
   TestAssertIs "nothing is given", it, "as it was"
end TestALengthThatTheCipherDoesNotHave
