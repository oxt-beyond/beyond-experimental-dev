script "CoreChunksBytePut"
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

-- Putting into, or deleting, a byte of a line, item or word of a variable
-- ("put "X" into byte 1 of word 2 of tText"). The engine marked the
-- variable as data and then looked for the word in the data as if it were
-- a string: 32-bit engines crashed (signal 11), and "last word" or
-- "word -1" counted bytes instead of words, so the byte went on the end.
-- The results that were right before (a word, item or line by number) are
-- checked here unchanged, on text and on binary data.

on TestPutIntoByteOfAWord
	local tText
	put "alpha beta gamma" into tText
	put "X" into byte 1 of word 2 of tText
	TestAssert "byte 1 of word 2", tText is "alpha Xeta gamma"

	put "alpha beta gamma" into tText
	put "XY" into byte 2 to 3 of word 2 of tText
	TestAssert "byte 2 to 3 of word 2", tText is "alpha bXYa gamma"

	put "alpha beta gamma" into tText
	put "X" after byte 1 of word 2 of tText
	TestAssert "after byte 1 of word 2", tText is "alpha bXeta gamma"

	put "alpha beta gamma" into tText
	put "X" before byte 1 of word 1 of tText
	TestAssert "before byte 1 of word 1", tText is "Xalpha beta gamma"
end TestPutIntoByteOfAWord

on TestPutIntoByteOfAnItemOrLine
	local tText
	put "a1,b2,c3" into tText
	put "X" into byte 2 of item 2 of tText
	TestAssert "byte 2 of item 2", tText is "a1,bX,c3"

	put "one" & return & "two" & return & "three" into tText
	put "X" into byte 1 of line 2 of tText
	TestAssert "byte 1 of line 2", tText is ("one" & return & "Xwo" & return & "three")

	put "a,b" & return & "cd,ef" into tText
	put "X" into byte 2 of item 2 of line 2 of tText
	TestAssert "byte 2 of item 2 of line 2", tText is ("a,b" & return & "cd,eX")
end TestPutIntoByteOfAnItemOrLine

on TestPutIntoByteOfAnOrdinalWord
	local tText
	put "alpha beta gamma" into tText
	put "X" into byte 1 of the last word of tText
	TestAssert "byte 1 of the last word", tText is "alpha beta Xamma"

	put "alpha beta gamma" into tText
	put "X" into byte 1 of word -1 of tText
	TestAssert "byte 1 of word -1", tText is "alpha beta Xamma"

	put "alpha beta gamma" into tText
	put "X" into byte 1 of the middle word of tText
	TestAssert "byte 1 of the middle word", tText is "alpha Xeta gamma"

	put "a,b,c" into tText
	put "X" into byte 1 of the last item of tText
	TestAssert "byte 1 of the last item", tText is "a,b,X"
end TestPutIntoByteOfAnOrdinalWord

on TestDeleteByteOfAWord
	local tText
	put "alpha beta gamma" into tText
	delete byte 1 of word 2 of tText
	TestAssert "delete byte 1 of word 2", tText is "alpha eta gamma"

	put "alpha beta gamma" into tText
	delete byte 1 of the last word of tText
	TestAssert "delete byte 1 of the last word", tText is "alpha beta amma"
end TestDeleteByteOfAWord

on TestPutIntoByteOfALineOfData
	local tData
	put numToByte(0) & numToByte(200) & numToByte(10) & numToByte(1) & numToByte(255) into tData
	put numToByte(7) into byte 2 of line 2 of tData
	TestAssert "binary data keeps its length", the number of bytes of tData is 5
	TestAssert "byte 2 of line 2 of binary data", byteToNum(byte 5 of tData) is 7
	TestAssert "line 1 of binary data unchanged", byteToNum(byte 2 of tData) is 200
	TestAssert "the rest unchanged", byteToNum(byte 1 of tData) is 0 and byteToNum(byte 3 of tData) is 10 and byteToNum(byte 4 of tData) is 1
end TestPutIntoByteOfALineOfData

on TestPutIntoByteOfTheWholeVariable
	local tText
	put "abc" into tText
	put "X" into byte 2 of tText
	TestAssert "byte 2 of the variable", tText is "aXc"
end TestPutIntoByteOfTheWholeVariable

-- A byte of a button or of a file. The engine marked its text as data and then
-- read the data as if it were a string, past the end of its memory: a program
-- made at random found it ("put tText into byte 0 of line 5 of me"). What comes
-- out is the same as before
private function _ByteOf pWhat, pDo, pText
	local tFile
	if pWhat is "button" then
		set the text of button "CoreChunksBytePut" of stack "CoreChunksBytePut Bytes" to pText
		replace "IT" with "button " & quote & "CoreChunksBytePut" & quote & " of stack " & quote & "CoreChunksBytePut Bytes" & quote in pDo
		do pDo
		return the text of button "CoreChunksBytePut" of stack "CoreChunksBytePut Bytes"
	end if
	put the tempName into tFile
	put pText into URL ("binfile:" & tFile)
	replace "IT" with "URL " & quote & "binfile:" & tFile & quote in pDo
	do pDo
	put URL ("binfile:" & tFile) into pText
	delete file tFile
	return pText
end _ByteOf

on TestPutIntoByteOfAButtonOrAFile
	local tWhat, tText
	create invisible stack "CoreChunksBytePut Bytes"
	set the defaultStack to "CoreChunksBytePut Bytes"
	create button "CoreChunksBytePut"
	put "a4cd" & return & "efgh" into tText
	repeat for each item tWhat in "button,file"
		TestAssertIs tWhat & ": into byte 2", _ByteOf(tWhat, "put 77 into byte 2 of IT", tText), "a77cd" & return & "efgh"
		TestAssertIs tWhat & ": after byte 2", _ByteOf(tWhat, "put 77 after byte 2 of IT", tText), "a477cd" & return & "efgh"
		TestAssertIs tWhat & ": before byte 2", _ByteOf(tWhat, "put 77 before byte 2 of IT", tText), "a774cd" & return & "efgh"
		TestAssertIs tWhat & ": into byte 0", _ByteOf(tWhat, "put 77 into byte 0 of IT", tText), "77a4cd" & return & "efgh"
		TestAssertIs tWhat & ": into byte 2 to 3", _ByteOf(tWhat, "put 77 into byte 2 to 3 of IT", tText), "a77d" & return & "efgh"
		TestAssertIs tWhat & ": into byte 1 of line 2", _ByteOf(tWhat, "put 77 into byte 1 of line 2 of IT", tText), "a4cd" & return & "77fgh"
		TestAssertIs tWhat & ": into byte 3 of a line that is not there", _ByteOf(tWhat, "put 77 into byte 3 of line 4 of IT", tText), tText & return & return & 77
		TestAssertIs tWhat & ": into byte 1 of no text", _ByteOf(tWhat, "put 77 into byte 1 of IT", empty), 77
		TestAssertIs tWhat & ": add to byte 2", _ByteOf(tWhat, "add 1 to byte 2 of IT", tText), "a5cd" & return & "efgh"
	end repeat
	TestAssertIs "button: delete byte 2", _ByteOf("button", "delete byte 2 of IT", tText), "acd" & return & "efgh"
	delete stack "CoreChunksBytePut Bytes"
end TestPutIntoByteOfAButtonOrAFile
