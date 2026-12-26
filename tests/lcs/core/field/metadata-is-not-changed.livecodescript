script "CoreFieldMetadataIsNotChanged"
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

-- A piece of metadata is there once for all text in fields that has it. When it
-- was left to a variable only, and the variable was changed and changed back, the
-- next text that got this metadata got the variable's own text. From then on it
-- changed with the variable.

private command _SetUp
   create invisible stack "TestStack"
   set the defaultStack to "TestStack"
   create field "Test"
   put "hello world" into field "Test"
end _SetUp

on TestTeardown
   if there is a stack "TestStack" then delete stack "TestStack"
end TestTeardown

on TestMetadataIsNotChangedByAVariable
   local tText
   _SetUp
   -- (put together, so that no script has this text as a whole)
   set the metadata of word 1 of field "Test" to ("no" & "te")
   put the metadata of word 1 of field "Test" into tText
   set the metadata of word 1 of field "Test" to ("oth" & "er")
   put "d" after tText
   delete the last char of tText
   set the metadata of word 1 of field "Test" to ("no" & "te")
   put "X" after tText
   TestAssertIs "the variable", tText, "noteX"
   TestAssertIs "the metadata", the metadata of word 1 of field "Test", "note"
end TestMetadataIsNotChangedByAVariable

on TestLinkTextIsNotChangedByAVariable
   local tText
   _SetUp
   set the linkText of word 1 of field "Test" to ("no" & "te")
   put the linkText of word 1 of field "Test" into tText
   set the linkText of word 1 of field "Test" to ("oth" & "er")
   put "d" after tText
   delete the last char of tText
   set the linkText of word 1 of field "Test" to ("no" & "te")
   put "X" after tText
   TestAssertIs "the variable", tText, "noteX"
   TestAssertIs "the linkText", the linkText of word 1 of field "Test", "note"
end TestLinkTextIsNotChangedByAVariable
