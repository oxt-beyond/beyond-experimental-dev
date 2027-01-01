script "CoreFieldRtfColoursOfParagraphs"
/*
Copyright (C) 2026 OXT-Beyond contributors.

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

-- The colours of a paragraph in an RTF text: red and blue were the other way round on Windows,
-- where a pixel begins with its blue. (rtf-documents has the same with colours that are alike
-- both ways)
on TestTeardown
   if there is a stack "RtfColours" then
      delete stack "RtfColours"
   end if
end TestTeardown

on TestRtfColoursOfParagraphs
   create invisible stack "RtfColours"
   set the defaultStack to "RtfColours"
   create field "text"
   set the rtfText of field "text" to "{\rtf1\ansi{\colortbl;\red255\green0\blue0;\red0\green128\blue64;}\pard\cbpat1\brdrw40\brdrcf2 a\par\pard b}"
   TestAssertIs "behind it", the backgroundColor of line 1 of field "text", "255,0,0"
   TestAssertIs "around it", the borderColor of line 1 of field "text", "0,128,64"
end TestRtfColoursOfParagraphs
