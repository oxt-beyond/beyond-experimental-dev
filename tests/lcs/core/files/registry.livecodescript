script "CoreFilesRegistry"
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
The registry of Windows: queryRegistry(), setRegistry(), deleteRegistry()
and listRegistry(). Each test has a key of its own below this one, and
deletes it when it is done.
*/

constant kKeys = "HKEY_CURRENT_USER\Software\OXT-Beyond tests"

local sKey

on TestSetup
   TestSkipIfNot "platform", "win32"
   put kKeys && the processId & "\" into sKey
end TestSetup

on TestTeardown
   if the platform is "Win32" then
      get deleteRegistry(kKeys && the processId)
   end if
end TestTeardown

-- What a value of a type is when it is read again, and its type then
private function _RoundTrip pValue, pType
   local tType, tValue
   if not setRegistry(sKey & "value", pValue, pType) then return "not set:" && the result
   put queryRegistry(sKey & "value", tType) into tValue
   if the result is not empty then return "not read:" && the result
   return tType & ":" & tValue
end _RoundTrip

on TestText
   TestAssertIs "with no type", _RoundTrip("one two", empty), "string:one two"
   TestAssertIs "string", _RoundTrip("one two", "string"), "string:one two"
   TestAssertIs "sz", _RoundTrip("one two", "sz"), "string:one two"
   TestAssertIs "a type in any case", _RoundTrip("one two", "ExpandSZ"), "expandsz:one two"
   TestAssertIs "a type that there is not", _RoundTrip("one two", "words"), "string:one two"
   TestAssertIs "a variable is not looked up", _RoundTrip("%PATH%", "expandsz"), "expandsz:%PATH%"
   TestAssertIs "a number", _RoundTrip(1.50, "string"), "string:1.50"
   TestAssertIs "lines", _RoundTrip("one" & return & "two", "string"), "string:one" & return & "two"

   local tText
   put numToCodepoint(0x4E2D) & numToCodepoint(0x1F600) into tText
   TestAssertIs "letters of any language", _RoundTrip(tText, "string"), "string:" & tText
end TestText

on TestSeveralTexts
   -- Each ends with a null
   TestAssertIs "two", _RoundTrip("one" & null & "two" & null, "multisz"), \
         "multisz:one" & null & "two" & null
   TestAssertIs "one", _RoundTrip("one", "multisz"), "multisz:one" & null
end TestSeveralTexts

on TestBinary
   local tBytes, tType
   put numToByte(0) & numToByte(255) & "x" & numToByte(0) into tBytes
   repeat for each item tType in "binary,dword,dwordbigendian,resourcelist,qword"
      TestAssertIs tType, _RoundTrip(tBytes, tType), tType & ":" & tBytes
   end repeat
   TestAssertIs "dwordlittleendian", _RoundTrip(tBytes, "dwordlittleendian"), "dword:" & tBytes
   TestAssertIs "qwordlittleendian", _RoundTrip(tBytes, "qwordlittleendian"), "qword:" & tBytes

   local tNumber
   get setRegistry(sKey & "number", binaryEncode("I", 305419896), "dword")
   get binaryDecode("I", queryRegistry(sKey & "number"), tNumber)
   TestAssertIs "a number", tNumber, 305419896
   TestAssertIs "is four bytes", the length of queryRegistry(sKey & "number"), 4
end TestBinary

-- Values that have a type and no data, of which Windows itself has many
on TestValuesWithNoData
   TestSkipIfNot "shell"
   local tFile, tText, tType, tValue
   put the tempName & ".reg" into tFile
   put "REGEDIT4" & return & return into tText
   put "[" & char 1 to -2 of sKey & "]" & return after tText
   put quote & "binary" & quote & "=hex:" & return after tText
   put quote & "string" & quote & "=hex(1):" & return after tText
   put quote & "expandsz" & quote & "=hex(2):" & return after tText
   put quote & "none" & quote & "=hex(0):" & return after tText
   put quote & "multisz" & quote & "=hex(7):" & return after tText
   put tText into url ("file:" & tFile)
   set the hideConsoleWindows to true
   get "reg import" && quote & tFile & quote
   replace "/" with "\" in it
   get shell(it)
   delete file tFile

   repeat for each item tName in "binary,string,expandsz,none,multisz"
      put "as it was" into tType
      put queryRegistry(sKey & tName, tType) & "," & the result into tValue
      TestAssertIs tName, tValue & tType, "," & tName
      TestAssert "with no variable for the type," && tName, queryRegistry(sKey & tName) is empty
   end repeat
end TestValuesWithNoData

on TestTheTypeNone
   TestAssertIs "a value with that type has no data", _RoundTrip("x", "none"), "none:"
   TestAssertIs "empty deletes it", setRegistry(sKey & "value", empty, "none"), true
   get queryRegistry(sKey & "value")
   TestAssertIs "it is gone", the result, "can't find key"
end TestTheTypeNone

on TestDeleteAValue
   get setRegistry(sKey & "one", "x")
   get setRegistry(sKey & "two", "y")
   TestAssertIs "set to empty", setRegistry(sKey & "one", empty), true
   TestAssertIs "the result", the result, empty
   get queryRegistry(sKey & "one")
   TestAssertIs "it is gone", the result, "can't find key"
   TestAssertIs "the other is not", queryRegistry(sKey & "two"), "y"
   get setRegistry(sKey & "one", empty)
   put it & "," & the result into tSaid
   TestAssertIs "once more", tSaid, "false,can't delete value"
end TestDeleteAValue

on TestTheDefaultValue
   local tType, tValue, tResult
   TestAssertIs "set", setRegistry(sKey & "key\", "the default"), true
   TestAssertIs "read", queryRegistry(sKey & "key\"), "the default"
   -- The name of a key, and not of a value
   put queryRegistry(sKey & "key", tType) into tValue
   put the result into tResult
   TestAssertIs "the key itself has no value", tValue, empty
   TestAssertIs "its type", tType, "none"
   TestAssertIs "which is no error", tResult, empty
end TestTheDefaultValue

on TestWhatThereIsNot
   get _Query(sKey & "nothing")
   TestAssertIs "a key that is not there", it, "[],bad key,[]"
   get setRegistry(sKey & "one", "x")
   get _Query(sKey & "nothing")
   TestAssertIs "a value that is not there", it, "[],can't find key,[]"
   get _Query("HKEY_NOBODY\Software\x")
   TestAssertIs "no such root", it, "[],bad key,[]"
   get _Query("HKEY_CURRENT_USER")
   TestAssertIs "only a root", it, "[],no key,[]"
   get _Query(empty)
   TestAssertIs "nothing", it, "[],no key,[]"
end TestWhatThereIsNot

private function _Query pKey
   local tValue, tType, tResult
   put "as it was" into tType
   put queryRegistry(pKey, tType) into tValue
   put the result into tResult
   return "[" & tValue & "]," & tResult & ",[" & tType & "]"
end _Query

on TestWhatCannotBeSet
   get setRegistry("HKEY_NOBODY\Software\x", "x")
   put it & "," & the result into tSaid
   TestAssertIs "no such root", tSaid, "false,bad key"
   get setRegistry("HKEY_CURRENT_USER\x", "x")
   put it & "," & the result into tSaid
   TestAssertIs "a value of a root", tSaid, "false,bad key specified"
   get setRegistry("HKEY_CURRENT_USER", "x")
   put it & "," & the result into tSaid
   TestAssertIs "only a root", tSaid, "false,bad key specified"
end TestWhatCannotBeSet

on TestDeleteAKey
   get setRegistry(sKey & "key\below\value", "x")
   get deleteRegistry(sKey & "key")
   put it & "," & the result into tSaid
   TestAssertIs "with a key below it", tSaid, "true,"
   get listRegistry(sKey & "key")
   TestAssertIs "it is gone", the result, "bad key"
   get deleteRegistry(sKey & "key")
   put it & "," & the result into tSaid
   TestAssertIs "once more", tSaid, "false,could not delete key"
   get deleteRegistry("HKEY_NOBODY\key")
   put it & "," & the result into tSaid
   TestAssertIs "no such root", tSaid, "false,bad key"
   get deleteRegistry("HKEY_CURRENT_USER")
   put it & "," & the result into tSaid
   TestAssertIs "never a whole root", tSaid, "false,no key"
end TestDeleteAKey

on TestListTheKeys
   get setRegistry(sKey & "b\value", "x")
   get setRegistry(sKey & "A longer name\value", "x")
   get setRegistry(sKey & "c\below\value", "x")
   get setRegistry(sKey & "value", "x")
   TestAssertIs "in the order of the alphabet, and no values", listRegistry(sKey), \
         "A longer name" & return & "b" & return & "c"
   TestAssertIs "the result", the result, empty
   TestAssertIs "with no backslash at the end", listRegistry(sKey & "c"), "below"
   TestAssertIs "none", listRegistry(sKey & "b"), empty
   TestAssertIs "which is no error", the result, empty
   get listRegistry(sKey & "nothing")
   put it & "," & the result into tSaid
   TestAssertIs "a key that is not there", tSaid, ",bad key"
   TestAssert "a root", return & listRegistry("HKEY_CURRENT_USER") & return contains \
         return & "Software" & return
end TestListTheKeys

on TestNamesInAnyLanguage
   local tName
   put numToCodepoint(0x4E2D) & numToCodepoint(0x6587) into tName
   TestAssertIs "set", setRegistry(sKey & tName & "\" & tName, tName), true
   TestAssertIs "read", queryRegistry(sKey & tName & "\" & tName), tName
   TestAssertIs "list", listRegistry(sKey), tName
   TestAssertIs "delete", deleteRegistry(sKey & tName), true
   get listRegistry(sKey)
   TestAssertIs "it is gone", it, empty

   put "Gr" & numToCodepoint(0xFC) & numToCodepoint(0xDF) & "e" into tName
   get setRegistry(sKey & tName & "\value", "x")
   TestAssertIs "German", listRegistry(sKey), tName
end TestNamesInAnyLanguage

-- The 32-bit programs' part of the registry, and the 64-bit ones'
on TestBothParts
   TestSkipIfNot "platform", "win32"
   local tKey
   put "\SOFTWARE\Microsoft\Windows\CurrentVersion\ProgramFilesDir" into tKey
   TestAssert "this engine's own", queryRegistry("HKEY_LOCAL_MACHINE" & tKey) is not empty
   TestAssert "the 64-bit ones'", queryRegistry("HKEY_LOCAL_MACHINE_64" & tKey) is not empty
end TestBothParts
