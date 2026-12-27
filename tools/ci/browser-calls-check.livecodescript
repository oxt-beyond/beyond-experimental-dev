script "OXTBrowserCallsCheck"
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

-- The program for tools/ci/browser_calls_check.py (see there), which runs
--
--    <standalone engine> tools/ci/browser-calls-check.livecodescript
--
-- three times at once: a stack with one browser, which shows a page until the
-- check has seen enough. Environment:
--    OXT_CALLS_DIR         a folder: the script appends its lines (BROWSER,
--                          PAGE and the page's address, ERROR ..., DONE) to
--                          log.txt there, and quits once "quit" is there
--    OXT_CALLS_NAME        the name of the stack, and of its window
--    OXT_CALLS_RECT        where the stack is on the screen
--    OXT_CALLS_URL         the page
--    OXT_CALLS_BROWSER     what shows it: "widget", the browser widget, or
--                          "revbrowser"
--    OXT_CALLS_EXTENSIONS  the Extensions folder with the browser widget
--    OXT_CALLS_REVBROWSER  the external revBrowser

command logLine pText
   put pText & return after URL ("binfile:" & $OXT_CALLS_DIR & "/log.txt")
end logLine

-- Called by the stack's script
command callsPage pUrl
   logLine "PAGE " & pUrl
end callsPage

private function stackScript
   local tScript
   -- (revBrowser's messages have the id of the browser first)
   put "on browserDocumentLoadComplete pUrl" & return into tScript
   put "   dispatch" && quote & "callsPage" & quote && "to stack" && quote & "OXTBrowserCallsCheck" & quote && "with pUrl" & return after tScript
   put "end browserDocumentLoadComplete" & return after tScript
   put "on browserDocumentComplete pBrowser, pUrl" & return after tScript
   put "   dispatch" && quote & "callsPage" & quote && "to stack" && quote & "OXTBrowserCallsCheck" & quote && "with pUrl" & return after tScript
   put "end browserDocumentComplete" & return after tScript
   return tScript
end stackScript

-- The external is loaded by a stack whose externals property lists it, as a
-- standalone's mainstack does
private command loadRevBrowser
   local tFile
   put $OXT_CALLS_DIR & "/externals.livecode" into tFile
   create stack "CallsExternals"
   set the externals of stack "CallsExternals" to $OXT_CALLS_REVBROWSER
   save stack "CallsExternals" as tFile
   delete stack "CallsExternals"
   start using stack tFile
   if "revBrowser" is not among the lines of the externalPackages of stack "CallsExternals" then logLine "ERROR revBrowser does not load"
end loadRevBrowser

private command makeWidget pStack
   load extension from file ($OXT_CALLS_EXTENSIONS & "/com.livecode.library.widgetutils/module.lcm")
   load extension from file ($OXT_CALLS_EXTENSIONS & "/com.livecode.widget.browser/module.lcm")
   if the result is not empty then
      logLine "ERROR the browser widget does not load: " & the result
      exit makeWidget
   end if
   create widget "Browser" as "com.livecode.widget.browser" in card 1 of stack pStack
   set the rect of widget "Browser" of stack pStack to 0, 0, the width of stack pStack, the height of stack pStack
   set the url of widget "Browser" of stack pStack to $OXT_CALLS_URL
   logLine "BROWSER"
end makeWidget

private command makeRevBrowser pStack
   local tBrowser
   put revBrowserOpenCef(the windowID of stack pStack) into tBrowser
   if tBrowser is not an integer then
      logLine "ERROR revBrowser made no browser: " & tBrowser && the result
      exit makeRevBrowser
   end if
   revBrowserSet tBrowser, "rect", "0,0," & the width of stack pStack & comma & the height of stack pStack
   revBrowserNavigate tBrowser, $OXT_CALLS_URL
   logLine "BROWSER"
end makeRevBrowser

on startup
   local tStack, tEnd
   put $OXT_CALLS_NAME into tStack
   try
      create stack tStack
      set the script of stack tStack to stackScript()
      set the title of stack tStack to tStack
      set the rect of stack tStack to $OXT_CALLS_RECT
      if $OXT_CALLS_BROWSER is "revbrowser" then loadRevBrowser
      go stack tStack
      if $OXT_CALLS_BROWSER is "revbrowser" then
         makeRevBrowser tStack
      else
         makeWidget tStack
      end if
      put the milliseconds + 300000 into tEnd
      repeat until there is a file ($OXT_CALLS_DIR & "/quit") or the milliseconds > tEnd
         wait 100 milliseconds with messages
      end repeat
   catch tError
      replace return with " | " in tError
      logLine "ERROR script error: " & tError
   end try
   logLine "DONE"
   quit 0
end startup
