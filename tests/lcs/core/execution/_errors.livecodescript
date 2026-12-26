script "_errors"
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

-- Errors in an engine of its own, for TestErrorsWithNoTryAround in
-- errors.livecodescript: the test runner has a try around each test, so there an
-- error in a message that the engine sends is not told. It writes a line for each
-- thing that a script gets, with "> " before it.

on startup
   create invisible stack "Errors"
   set the script of stack "Errors" to \
         "on openCard" & return & "   get 1 / 0" & return & "end openCard" & return & \
         "on errorDialog pWhat" & return & \
         "   dispatch" && quote & "Say" & quote && "to stack" && quote & "_errors" & quote && \
         "with" && quote & "errorDialog" & quote & ", pWhat" & return & "end errorDialog"
   create button "a" in card 1 of stack "Errors"
   set the script of button "a" of card 1 of stack "Errors" to \
         "on x" & return & "   throw" && quote & "mine" & quote & return & "end x"
   send "Begin" to me in 0 seconds
   send "quit" to me in 20 seconds
end startup

on Begin
   local tError
   -- The engine sends openCard. What follows has nothing to do with it.
   set the defaultStack to "Errors"
   create card
   try
      put 1 into field "none"
   catch tError
   end try
   Say "caught", tError

   create card
   send "x" to button "a" of card 1 of stack "Errors" in 0 seconds
   wait 100 milliseconds with messages

   lock messages
   go card 1 of stack "Errors"
   unlock messages
   Say "idle"
   set the script of button "a" of card 1 of stack "Errors" to \
         "on idle" & return & "   put 1 into field" && quote & "none" & quote & return & "end idle"
   wait 1 second with messages
   Say "end"
   quit
end Begin

-- The numbers of an error's lines, or what was thrown
on Say pWhat, pError
   local tLine, tNumbers
   repeat for each line tLine in pError
      put item 1 of tLine & comma after tNumbers
   end repeat
   delete the last char of tNumbers
   write ">" && pWhat & ":" && tNumbers & LF to stdout
end Say
