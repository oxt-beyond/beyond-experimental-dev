script "CoreFieldTakenFromText"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- What a script gave to some words of a field and takes away again: they are as they were, and so are those beside them

on TestSetup
   create invisible stack "TakenFromText"
   create field "f" in card 1 of stack "TakenFromText"
   set the text of field "f" of stack "TakenFromText" to "one two three" & return & "four"
end TestSetup

on TestTeardown
   if there is a stack "TakenFromText" then
      delete stack "TakenFromText"
   end if
end TestTeardown

on TestLinksPicturesAndData
   local tBefore
   set the defaultStack to "TakenFromText"
   put the htmlText of field "f" into tBefore
   set the linkText of word 2 of field "f" to "x"
   set the metadata of word 2 of field "f" to "m"
   set the imageSource of char 1 of word 2 of field "f" to "1000"
   TestAssertIs "all three", line 1 of the htmlText of field "f", "<p>one <a name=" & quote & "x" & quote & "><span metadata=" & quote & "m" & quote & \
         "><img src=" & quote & "1000" & quote & " char=" & quote & "t" & quote & ">wo</span></a> three</p>"
   set the linkText of word 2 of field "f" to empty
   TestAssertIs "without the link", line 1 of the htmlText of field "f", "<p>one <span metadata=" & quote & "m" & quote & \
         "><img src=" & quote & "1000" & quote & " char=" & quote & "t" & quote & ">wo</span> three</p>"
   TestAssertIs "its text", the linkText of word 2 of field "f", empty
   set the imageSource of char 1 of word 2 of field "f" to empty
   TestAssertIs "without the picture", line 1 of the htmlText of field "f", "<p>one <span metadata=" & quote & "m" & quote & ">two</span> three</p>"
   set the metadata of word 2 of field "f" to empty
   TestAssertIs "without anything", the htmlText of field "f", tBefore
   TestAssertIs "nothing is left of it", the metadata of word 2 of field "f" & the imageSource of char 1 of word 2 of field "f", empty
end TestLinksPicturesAndData

-- A line end that does not end a paragraph, and a line through the text, as other programs read them
on TestRtfOfLineEndsAndStrikeout
   set the defaultStack to "TakenFromText"
   set the text of field "f" to "a" & numToChar(11) & "bcd"
   set the textStyle of char 4 of field "f" to "strikeout"
   TestAssertIs "a line end in a paragraph, and a line through a char", "a\line b\strike c\strike0 d" is in the rtfText of field "f", true
   set the rtfText of field "f" to the rtfText of field "f"
   TestAssertIs "the styles that come back", the textStyle of char 3 of field "f" & comma & the textStyle of char 4 of field "f" & comma & \
         the textStyle of char 5 of field "f", "plain,strikeout,plain"
end TestRtfOfLineEndsAndStrikeout
