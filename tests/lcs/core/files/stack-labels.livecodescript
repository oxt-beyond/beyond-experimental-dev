script "CoreFilesStackLabels"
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

-- The formats of stack files before 7.0 have the label of a control as native
-- characters or as UTF-16, and the font of the control says which. The fonts are
-- in a table before the controls. These tests are of labels with characters that
-- are not native, of the fonts of what has them, and of what is near it.
-- (stack-objects has one of each with everything else that a control has.)

constant kFormats = "2.4,2.7,5.5,7.0,8.0,8.1"
constant kOlderFormats = "2.4,2.7,5.5"

local sFiles

on TestTearDown
   local tFile
   if there is a stack "Labels" then
      delete stack "Labels"
   end if
   repeat for each element tFile in sFiles
      if there is a file tFile then
         delete file tFile
      end if
   end repeat
   put empty into sFiles
end TestTearDown

private function _TempFile
   local tFile
   put the tempName into tFile
   put tFile into sFiles[the number of elements of sFiles + 1]
   return tFile
end _TempFile

private command _MakeStack
   if there is a stack "Labels" then
      delete stack "Labels"
   end if
   create invisible stack "Labels"
   set the defaultStack to "Labels"
end _MakeStack

private function _Omega
   return numToCodepoint(0x03A9) & "mega" && numToCodepoint(0x65E5) & numToCodepoint(0x1F600)
end _Omega

-- The stack as it comes back from a file of format pFormat
private command _SaveAndRead pFormat
   local tFile
   put _TempFile() into tFile
   save stack "Labels" as tFile with format pFormat
   TestAssertIs "it is saved as" && pFormat, the result, empty
   delete stack "Labels"
   get the short name of stack tFile
   TestAssertIs "it is read from" && pFormat, it, "Labels"
   set the defaultStack to "Labels"
end _SaveAndRead

private command _SetFont pObject, pFont, pSize, pStyle
   set the textFont of pObject to pFont
   set the textSize of pObject to pSize
   set the textStyle of pObject to pStyle
end _SetFont

private function _Font pObject
   return the textFont of pObject & "/" & the textSize of pObject & "/" & the textStyle of pObject
end _Font

-- Each has a font that no other has, so none can come from another
on TestFontsOfLabels
   TestSkipIfNot "write"
   local tFormat, tKind
   repeat for each item tFormat in kFormats
      _MakeStack
      create graphic "it"
      create button "it"
      create group "it"
      _SetFont the long id of graphic "it", "Courier", 24, "bold"
      _SetFont the long id of button "it", "Times", 25, "italic"
      _SetFont the long id of group "it", "Helvetica", 26, "underline"
      create button "the last"
      _SetFont the long id of button "the last", "Arial", 27, "strikeout"
      repeat for each item tKind in "graphic,button,group"
         do "set the label of" && tKind && quote & "it" & quote && "to _Omega()"
      end repeat
      _SaveAndRead tFormat
      repeat for each item tKind in "graphic,button,group"
         get value("the label of" && tKind && quote & "it" & quote)
         TestAssertIs "format" && tFormat & ": the label of the" && tKind, it, _Omega()
      end repeat
      TestAssertIs "format" && tFormat & ": the font of the graphic", _Font(the long id of graphic "it"), "Courier/24/bold"
      TestAssertIs "format" && tFormat & ": the font of the button", _Font(the long id of button "it"), "Times/25/italic"
      TestAssertIs "format" && tFormat & ": the font of the group", _Font(the long id of group "it"), "Helvetica/26/underline"
      TestAssertIs "format" && tFormat & ": the font of the last", _Font(the long id of button "the last"), "Arial/27/strikeout"
   end repeat
end TestFontsOfLabels

-- A label that was of such characters when it was saved, and is not any more
on TestFontsWhenALabelIsNativeAgain
   TestSkipIfNot "write"
   local tFormat, tKind
   repeat for each item tFormat in kFormats
      _MakeStack
      create graphic "it"
      create button "it"
      create group "it"
      _SetFont the long id of graphic "it", "Courier", 24, "bold"
      _SetFont the long id of button "it", "Times", 25, "italic"
      _SetFont the long id of group "it", "Helvetica", 26, "underline"
      create button "the last"
      _SetFont the long id of button "the last", "Arial", 27, "strikeout"
      repeat for each item tKind in "graphic,button,group"
         do "set the label of" && tKind && quote & "it" & quote && "to _Omega()"
      end repeat
      _SaveAndRead tFormat
      repeat for each item tKind in "graphic,button,group"
         do "set the label of" && tKind && quote & "it" & quote && "to" && quote & "plain" & quote
      end repeat
      _SaveAndRead tFormat
      repeat for each item tKind in "graphic,button,group"
         get value("the label of" && tKind && quote & "it" & quote)
         TestAssertIs "format" && tFormat & ": the label of the" && tKind, it, "plain"
      end repeat
      TestAssertIs "format" && tFormat & ": the font of the graphic", _Font(the long id of graphic "it"), "Courier/24/bold"
      TestAssertIs "format" && tFormat & ": the font of the button", _Font(the long id of button "it"), "Times/25/italic"
      TestAssertIs "format" && tFormat & ": the font of the group", _Font(the long id of group "it"), "Helvetica/26/underline"
   end repeat
end TestFontsWhenALabelIsNativeAgain

-- What has no font of its own takes that of its group, but not whether it is
-- UTF-16
on TestWhatIsInAGroupWithSuchALabel
   TestSkipIfNot "write"
   local tFormat
   repeat for each item tFormat in kFormats
      _MakeStack
      create group "outer"
      set the label of group "outer" to _Omega()
      set the textFont of group "outer" to "Courier"
      set the vScrollbar of group "outer" to true
      create button "plain" in group "outer"
      set the text of button "plain" to "one" & return & "caf" & numToCodepoint(233)
      create button "not plain" in group "outer"
      set the text of button "not plain" to "one" & return & _Omega()
      create graphic "plain" in group "outer"
      set the label of graphic "plain" to "a graphic"
      create field "plain" in group "outer"
      set the text of field "plain" to "one" && _Omega() & return & "two"
      create group "inner" in group "outer"
      set the label of group "inner" to "a group"
      create button "within" in group "inner"
      set the label of button "within" to "deep"
      _SaveAndRead tFormat
      TestAssertIs "format" && tFormat & ": the label of the group", the label of group "outer", _Omega()
      TestAssertIs "format" && tFormat & ": of a group in it", the label of group "inner", "a group"
      TestAssertIs "format" && tFormat & ": of a button in that", the label of button "within", "deep"
      TestAssertIs "format" && tFormat & ": of a graphic", the label of graphic "plain", "a graphic"
      TestAssertIs "format" && tFormat & ": the text of a button", the text of button "plain", "one" & return & "caf" & numToCodepoint(233)
      TestAssertIs "format" && tFormat & ": of a button with other characters", the text of button "not plain", "one" & return & _Omega()
      TestAssertIs "format" && tFormat & ": of a field", the text of field "plain", "one" && _Omega() & return & "two"
      TestAssertIs "format" && tFormat & ": what they have no font of their own for", \
            the textFont of button "plain" & the textFont of button "not plain" & the textFont of button "within", empty
      TestAssertIs "format" && tFormat & ": the font that they take", the effective textFont of button "within", "Courier"
   end repeat
end TestWhatIsInAGroupWithSuchALabel

-- The label, the text and the accelerator's text of a button are in the file in
-- one way, so one of them with such characters is enough
on TestEachTextOfAButton
   TestSkipIfNot "write"
   local tFormat, tProperty, tOther
   repeat for each item tFormat in kFormats
      _MakeStack
      repeat for each item tProperty in "label,text,accelText"
         create button tProperty
         set the label of button tProperty to "a label"
         set the text of button tProperty to "one" & return & "two"
         set the accelText of button tProperty to "Ctrl+A"
         set the tProperty of button tProperty to _Omega()
      end repeat
      _SaveAndRead tFormat
      repeat for each item tProperty in "label,text,accelText"
         TestAssertIs "format" && tFormat & ": the" && tProperty, the tProperty of button tProperty, _Omega()
         if tProperty is not "label" then
            TestAssertIs "format" && tFormat & ": the label next to it", the label of button tProperty, "a label"
         end if
         if tProperty is not "text" then
            TestAssertIs "format" && tFormat & ": the text next to it", the text of button tProperty, "one" & return & "two"
         end if
         if tProperty is not "accelText" then
            TestAssertIs "format" && tFormat & ": the accelText next to it", the accelText of button tProperty, "Ctrl+A"
         end if
      end repeat
   end repeat
end TestEachTextOfAButton

-- Such a text is at most 65,534 bytes long in the older formats. A button with a
-- longer one than that as UTF-16 keeps all of it, native
on TestLongTextsOfButtons
   TestSkipIfNot "write"
   local tFormat, tLong, tLonger
   put "0123456789" & numToCodepoint(0x65E5) into tLong
   repeat until the number of chars of tLong > 32767
      put tLong after tLong
   end repeat
   put char 1 to 32767 of tLong into tLong
   put tLong & "x" into tLonger
   repeat for each item tFormat in kFormats
      _MakeStack
      create button "long"
      set the text of button "long" to tLong
      create button "longer"
      set the text of button "longer" to tLonger
      create button "after them"
      _SaveAndRead tFormat
      TestAssert "format" && tFormat & ": as long as it can be", the text of button "long" is tLong
      if tFormat is among the items of kOlderFormats then
         replace numToCodepoint(0x65E5) with "?" in tLonger
      end if
      TestAssert "format" && tFormat & ": one longer", the text of button "longer" is tLonger
      TestAssertIs "format" && tFormat & ": the button after them", the label of button "after them", empty
   end repeat
end TestLongTextsOfButtons

-- What is typed into a combo box is its label when it is saved
on TestWhatIsTypedIntoAComboBox
   TestSkipIfNot "write"
   TestSkipIfNot "ui"
   local tFormat
   repeat for each item tFormat in kFormats
      _MakeStack
      create button "it"
      set the style of button "it" to "menu"
      set the menuMode of button "it" to "comboBox"
      set the text of button "it" to "one" & return & "two"
      _SetFont the long id of button "it", "Times", 25, "italic"
      create button "the last"
      _SetFont the long id of button "the last", "Arial", 27, "strikeout"
      set the visible of stack "Labels" to true
      focus on button "it"
      select text of button "it"
      type _Omega()
      _SaveAndRead tFormat
      TestAssertIs "format" && tFormat & ": the label", the label of button "it", _Omega()
      TestAssertIs "format" && tFormat & ": its font", _Font(the long id of button "it"), "Times/25/italic"
   end repeat
end TestWhatIsTypedIntoAComboBox
