script "WebWindowCheck"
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

-- The main stack of the web standalone that tools/ci/web_window_check.py makes. What
-- clipboard-exchange-check.livecodescript does on a desktop, with files: it does the steps
-- of the check, lines of script that the page has for it (window.oxtSteps), and gives the
-- page what each says. window-check.livecodescript, which the standalone has beside it, is
-- its library, as on a desktop.

local sSaid

on startup
   create stack "Exchange"
   set the rect of stack "Exchange" to 0,0,1280,1024
   set the defaultStack to "Exchange"
   insert the script of me into back
   -- The first stack that opens has the page's own canvas for its window, and each one after
   -- it a window in the page. So "Exchange" has the canvas, but not where the address ends
   -- in "?page": there the check is about the stack that has it
   do "window.location.search" as "JavaScript"
   if the result is not "?page" then
      go stack "Exchange"
   end if
   repeat forever
      doStep
   end repeat
end startup

-- Does the next steps too, while a stack is open: the "modal" command that opened it
-- does not go on before it is closed, nor does what waits for a step below it.
on doStepsWhileOpen pStack
   repeat while there is a stack pStack and the mode of stack pStack is not 0
      doStep pStack
   end repeat
end doStepsWhileOpen

private command doStep pWhileOpen
   local tStep, tError
   repeat forever
      do "window.oxtSteps.next()" as "JavaScript"
      put the result into tStep
      if tStep is not empty then
         exit repeat
      end if
      if pWhileOpen is not empty and (there is no stack pWhileOpen or the mode of stack pWhileOpen is 0) then
         exit doStep
      end if
      wait 10 milliseconds with messages
   end repeat
   put empty into sSaid
   try
      do textDecode(urlDecode(tStep), "UTF-8")
   catch tError
      say "ERROR" && line 1 of tError
   end try
   do "window.oxtSteps.said('" & urlEncode(textEncode(sSaid, "UTF-8")) & "')" as "JavaScript"
end doStep

command say pText
   put pText & return after sSaid
end say
