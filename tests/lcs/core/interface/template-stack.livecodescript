script "CoreInterfaceTemplateStack"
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

-- The templateStack has no card: it is never opened, and a stack made
-- from it (create stack) is given one when it opens. What went to its
-- current card went to none, and the engine crashed: this, next and
-- previous background of it, and saving it (December 2026, beside a
-- fuzzed stack file with no card, damaged-stacks' TestNoCardOpens). A
-- stack with no card has no background, and the templateStack is not
-- saved, with the result saying why.

on TestTemplateStackHasNoBackground
   local tError
   try
      get the long id of this background of the templateStack
   catch tError
   end try
   TestAssert "this background of the templateStack is no object", tError is not empty

   put empty into tError
   try
      get the long id of next background of the templateStack
   catch tError
   end try
   TestAssert "nor is the next one", tError is not empty

   put empty into tError
   try
      get the long id of prev background of the templateStack
   catch tError
   end try
   TestAssert "nor the previous one", tError is not empty
end TestTemplateStackHasNoBackground

on TestTemplateStackIsNotSaved
   local tFile, tResult
   put the tempName into tFile
   save the templateStack as tFile
   TestAssert "the result says why", the result is "stack does not have a card"
   TestAssert "no file is written", there is no file tFile
   if there is a file tFile then
      delete file tFile
   end if

   -- (this crashed, as it looked for the stack that the templateStack is in)
   create card "TemplateStackCard" in the templateStack
   save the templateStack as tFile
   put the result into tResult
   reset the templateStack
   TestAssertIs "with a card in it, the result says why", tResult, "can't save the templateStack"
   TestAssert "and no file is written", there is no file tFile
   if there is a file tFile then
      delete file tFile
   end if
end TestTemplateStackIsNotSaved

-- It is in no stack, and no stack is in it. To look for one, or for an object by its id,
-- ended the engine
on TestTemplateStackHasNoSubstacks
   local tReference, tError, tName
   repeat for each item tReference in "stack 'TemplateStackNone',stack id 1234567,stack 2,audioClip id 1234567,videoClip id 1234567,audioClip 'None'"
      replace "'" with quote in tReference
      put empty into tError
      try
         do "get the long id of" && tReference && "of the templateStack"
      catch tError
      end try
      TestAssert tReference && "of the templateStack is an error", tError is not empty
      try
         put value("there is a" && tReference && "of the templateStack") into tName
      catch tError
         put "error" && item 1 of tError into tName
      end try
      TestAssertIs tReference && "of the templateStack: there is none", tName, false
   end repeat
end TestTemplateStackHasNoSubstacks

-- It has no file and no cards: "revert" crashed, and "sort cards" never ended
-- (in LiveCode 9.6.3 too)
on _RevertTheTemplateStack
   revert the templateStack
end _RevertTheTemplateStack

on _SortTheCardsOfTheTemplateStack
   sort cards of the templateStack by the short name of this card
end _SortTheCardsOfTheTemplateStack

on TestTemplateStackIsNotRevertedOrSorted
   TestAssertThrow "revert the templateStack", "_RevertTheTemplateStack", the long id of me, "EE_REVERT_NOSTACK"
   TestAssertThrow "sort cards of the templateStack", "_SortTheCardsOfTheTemplateStack", the long id of me, "EE_SORT_CANTSORT"
   TestAssert "it is still there", the short name of the templateStack is not empty
end TestTemplateStackIsNotRevertedOrSorted

on TestStacksMadeFromItHaveACard
   -- as before: a stack made from the templateStack has its card, and
   -- counts and saves as any other
   local tFile
   create invisible stack "TemplateStackChild"
   TestAssert "a new stack has a card", the number of cards of stack "TemplateStackChild" is 1
   create button "B" in card 1 of stack "TemplateStackChild"
   TestAssert "its controls are counted", the number of controls of stack "TemplateStackChild" is 1
   put the tempName into tFile
   save stack "TemplateStackChild" as tFile
   TestAssert "it saves", the result is empty and there is a file tFile
   delete stack "TemplateStackChild"
   if there is a file tFile then
      delete file tFile
   end if
end TestStacksMadeFromItHaveACard
