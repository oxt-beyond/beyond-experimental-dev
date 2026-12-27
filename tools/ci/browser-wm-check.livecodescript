script "OXTBrowserWMCheck"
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

-- The stacks for tools/ci/browser_wm_check.py (see there), which runs
--
--    <standalone engine> tools/ci/browser-wm-check.livecodescript
--
-- on Linux under Xvfb and a window manager, and checks from outside what
-- is on the screen and where the keys go. Environment:
--    OXT_WM_DIR         a folder: the script appends its lines (READY n,
--                       RECT ..., PAGE ..., EVENT ..., FIELD ..., CLOSE and
--                       CLOSED around the closing of a stack, ERROR ...,
--                       DONE) to log.txt and goes on from step n once go-n
--                       exists there
--    OXT_WM_URL         the test page (one colour all over, with a text box
--                       that calls wmPage with what is typed into it)
--    OXT_WM_BROWSER     what shows the page: "widget", the browser widget, or
--                       "revbrowser"
--    OXT_WM_EXTENSIONS  the Extensions folder with the browser widget
--    OXT_WM_REVBROWSER  the external revBrowser

local sEvents
-- revBrowser's browsers, by the names of their stacks
local sBrowsers

command logLine pText
   put pText & return after URL ("binfile:" & $OXT_WM_DIR & "/log.txt")
end logLine

-- Called by the test stacks' scripts
command wmCheckEvent pEvent
   put pEvent & return after sEvents
   if pEvent begins with "suspend" or pEvent begins with "resume" then logLine "EVENT " & pEvent
   -- The page's calls: its scale, and what is typed into its text box
   if pEvent begins with "wmPage" then logLine "PAGE " & word 2 to -1 of pEvent
end wmCheckEvent

-- Where the stack's card is on the screen, in points (the check multiplies
-- them by the desktop's scale): the same under every window manager, which
-- frame the window differently
command logRect pName
   logLine "RECT" && pName && the rect of stack pName
end logRect

-- The page says at what scale it is drawn (its devicePixelRatio)
command logPageScale pName
   put "liveCode.wmPage('dpr=' + window.devicePixelRatio)" into tScript
   if $OXT_WM_BROWSER is "revbrowser" then
      get revBrowserExecuteScript(sBrowsers[pName], tScript)
   else
      do tScript in widget "Browser" of stack pName
   end if
   wait 500 milliseconds with messages
end logPageScale

function waitFor pEvent, pSeconds
   put the milliseconds + pSeconds * 1000 into tEnd
   repeat while the milliseconds < tEnd
      if sEvents contains pEvent then return true
      wait 100 milliseconds with messages
   end repeat
   return sEvents contains pEvent
end waitFor

-- Until browser_wm_check.py has done its checks of step pStep
command waitGo pStep
   put the milliseconds + 120000 into tEnd
   repeat while the milliseconds < tEnd
      if there is a file ($OXT_WM_DIR & "/go-" & pStep) then exit waitGo
      wait 100 milliseconds with messages
   end repeat
   logLine "ERROR no go-" & pStep
end waitGo

private function stackScript
   local tScript, tParameter
   -- (revBrowser's messages have the id of the browser first)
   put "p1" into tParameter
   if $OXT_WM_BROWSER is "revbrowser" then put "p2" into tParameter
   repeat for each item tMessage in "browserDocumentLoadComplete,browserDocumentLoadFailed,browserDocumentComplete,browserDocumentFailed,suspend,resume,wmPage"
      put "on" && tMessage && "p1, p2" & return after tScript
      put "   dispatch" && quote & "wmCheckEvent" & quote && "to stack" && quote & "OXTBrowserWMCheck" & quote && "with" && quote & tMessage & ":" & quote && "&& the short name of this stack &&" && tParameter & return after tScript
      put "   pass" && tMessage & return after tScript
      put "end" && tMessage & return after tScript
   end repeat
   return tScript
end stackScript

-- A stack with a browser at 10,10,400,340 of its card and a field at
-- 410,20,490,50
command makeStack pName, pRect
   create stack pName
   set the script of stack pName to stackScript()
   set the title of stack pName to pName
   set the rect of stack pName to pRect
   if $OXT_WM_BROWSER is not "revbrowser" then
      create widget "Browser" as "com.livecode.widget.browser" in card 1 of stack pName
      set the rect of widget "Browser" of stack pName to 10,10,400,340
      set the javascriptHandlers of widget "Browser" of stack pName to "wmPage"
   end if
   create field "Typing" in card 1 of stack pName
   set the rect of field "Typing" of stack pName to 410,20,490,50
   set the traversalOn of field "Typing" of stack pName to true
end makeStack

-- The test page in the browser of an open stack. (revBrowser is given its
-- window, so that has to be there; and the page's handler before the page.)
command openPage pName
   if $OXT_WM_BROWSER is not "revbrowser" then
      set the url of widget "Browser" of stack pName to $OXT_WM_URL
      exit openPage
   end if
   put revBrowserOpenCef(the windowID of stack pName) into sBrowsers[pName]
   if sBrowsers[pName] is not an integer then
      logLine "ERROR revBrowser made no browser: " & sBrowsers[pName]
      exit openPage
   end if
   revBrowserSet sBrowsers[pName], "rect", "10,10,400,340"
   revBrowserAddJavaScriptHandler sBrowsers[pName], "wmPage"
   revBrowserNavigate sBrowsers[pName], $OXT_WM_URL
end openPage

-- What the message is that says that the page is there
private function loadedMessage
   if $OXT_WM_BROWSER is "revbrowser" then return "browserDocumentComplete"
   return "browserDocumentLoadComplete"
end loadedMessage

-- The external is loaded by a stack whose externals property lists it, as a
-- standalone's mainstack does
private command loadRevBrowser
   put $OXT_WM_DIR & "/externals.livecode" into tFile
   create stack "WMExternals"
   set the externals of stack "WMExternals" to $OXT_WM_REVBROWSER
   save stack "WMExternals" as tFile
   delete stack "WMExternals"
   start using stack tFile
   if "revBrowser" is not among the lines of the externalPackages of stack "WMExternals" then logLine "ERROR revBrowser does not load"
end loadRevBrowser

on startup
   put empty into sEvents
   logLine "INFO platform=" & the platform & " version=" & the version
   try
      load extension from file ($OXT_WM_EXTENSIONS & "/com.livecode.library.widgetutils/module.lcm")
      load extension from file ($OXT_WM_EXTENSIONS & "/com.livecode.widget.browser/module.lcm")
      if the result is not empty then
         logLine "ERROR the browser widget does not load: " & the result
      else
         if $OXT_WM_BROWSER is "revbrowser" then loadRevBrowser
         
         -- A stack that stays open, so that closing the test stack in
         -- step 2 does not close the last window
         create stack "WMKeeper"
         set the rect of stack "WMKeeper" to 100,700,300,780
         go stack "WMKeeper"
         
         -- 1: a browser in a new stack
         makeStack "WMCheckA", "100,100,600,450"
         go stack "WMCheckA"
         openPage "WMCheckA"
         if not waitFor(loadedMessage() & ": WMCheckA", 30) then logLine "ERROR the page did not load: " & sEvents
         wait 1 second with messages
         logRect "WMCheckA"
         logPageScale "WMCheckA"
         logLine "READY 1"
         waitGo 1
         logLine "FIELD 1 " & field "Typing" of stack "WMCheckA"

         -- 2: the same stack closed and opened again (the browser is made
         -- again and loads the page again)
         put empty into sEvents
         if $OXT_WM_BROWSER is "revbrowser" then revBrowserClose sBrowsers["WMCheckA"]
         logLine "CLOSE WMCheckA"
         close stack "WMCheckA"
         wait 1 second with messages
         logLine "CLOSED WMCheckA"
         go stack "WMCheckA"
         if $OXT_WM_BROWSER is "revbrowser" then openPage "WMCheckA"
         if not waitFor(loadedMessage() & ": WMCheckA", 30) then logLine "ERROR the page did not load again: " & sEvents
         wait 1 second with messages
         logRect "WMCheckA"
         logLine "READY 2"
         waitGo 2

         -- 3: a second stack with a browser of its own
         put empty into sEvents
         makeStack "WMCheckB", "700,100,1200,450"
         go stack "WMCheckB"
         openPage "WMCheckB"
         if not waitFor(loadedMessage() & ": WMCheckB", 30) then logLine "ERROR the page did not load in the second stack: " & sEvents
         wait 1 second with messages
         logRect "WMCheckB"
         logLine "READY 3"
         waitGo 3
         logLine "FIELD 3 " & field "Typing" of stack "WMCheckB"

         -- 4: the second stack at a scaleFactor of 2: the browser is drawn
         -- at twice its size and place, as the rest of the card (revBrowser
         -- is no part of the card: its rect is in the window's pixels)
         if $OXT_WM_BROWSER is not "revbrowser" then
            set the scaleFactor of stack "WMCheckB" to 2
            wait 2 seconds with messages
            logRect "WMCheckB"
            logLine "READY 4"
            waitGo 4
         end if
      end if
   catch tError
      replace return with " | " in tError
      logLine "ERROR script error: " & tError
   end try
   logLine "DONE"
   quit 0
end startup
