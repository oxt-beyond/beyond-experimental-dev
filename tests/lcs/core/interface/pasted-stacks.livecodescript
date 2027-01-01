script "CoreInterfacePastedStacks"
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

-- A whole stack on the clipboard, and what a copy of a stack is called

on TestTeardown
   local tName
   repeat for each item tName in "PastedFrom,PastedTo,Copy of PastedFrom,Copy (2) of PastedFrom,Copy (3) of PastedFrom,Copy of PastedTo"
      if there is a stack tName then
         delete stack tName
      end if
   end repeat
end TestTeardown

on TestPastedStacks
   create invisible stack "PastedFrom"
   create button "b" in card 1 of stack "PastedFrom"
   set the cOwn of stack "PastedFrom" to "kept"
   create invisible stack "PastedTo"
   copy stack "PastedFrom"
   TestAssertIs "what is on the clipboard", the clipboard, "objects"
   set the defaultStack to "PastedTo"
   paste
   TestAssertIs "the name of the first copy", it, "stack" && quote & "Copy of PastedFrom" & quote
   TestAssertIs "it has what the stack has", the cOwn of stack "Copy of PastedFrom" && (there is a button "b" of stack "Copy of PastedFrom"), "kept true"
   TestAssertIs "it is a stack of its own", the mainStack of stack "Copy of PastedFrom", "Copy of PastedFrom"
   set the defaultStack to "PastedTo"
   paste
   TestAssertIs "of the second", it, "stack" && quote & "Copy (2) of PastedFrom" & quote
   set the defaultStack to "PastedTo"
   paste
   TestAssertIs "of the third", it, "stack" && quote & "Copy (3) of PastedFrom" & quote
   delete stack "Copy (2) of PastedFrom"
   set the defaultStack to "PastedTo"
   paste
   TestAssertIs "a name that is free again", it, "stack" && quote & "Copy (2) of PastedFrom" & quote
   set the defaultStack to "PastedTo"
   delete stack "PastedFrom"
   paste
   TestAssertIs "when there is no other one of its name", it, "stack" && quote & "PastedFrom" & quote
   TestAssertIs "the result", the result, empty
end TestPastedStacks

-- (A stack keeps the files that it was told of. None is another thing than an empty one)
on TestNoMoreStackFiles
   create invisible stack "PastedFrom"
   set the stackFiles of stack "PastedFrom" to "a,/no/a.livecode" & return & "b,/no/b.livecode"
   TestAssertIs "two", the stackFiles of stack "PastedFrom", "a,/no/a.livecode" & return & "b,/no/b.livecode"
   clone invisible stack "PastedFrom"
   TestAssertIs "a copy of the stack has them", the stackFiles of stack "Copy of PastedFrom", "a,/no/a.livecode" & return & "b,/no/b.livecode"
   set the stackFiles of stack "PastedFrom" to empty
   TestAssertIs "none", the stackFiles of stack "PastedFrom", empty
   TestAssertIs "the copy still has them", the number of lines of the stackFiles of stack "Copy of PastedFrom", 2
   set the stackFiles of stack "PastedFrom" to "c,/no/c.livecode"
   TestAssertIs "one again", the stackFiles of stack "PastedFrom", "c,/no/c.livecode"
end TestNoMoreStackFiles
