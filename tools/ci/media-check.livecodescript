script "OXTMediaCheck"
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

-- Checks that the browser widget, revBrowser and the player work in a
-- standalone engine with a user interface: a page loads, its JavaScript
-- runs and calls back into the script, and media files play, pause and
-- reach their end. tools/ci/media_check.py copies a runtime of an
-- installed layout to a folder of its own (as a standalone has it), serves
-- the test page, writes the media files and runs
--
--    <standalone engine> tools/ci/media-check.livecodescript
--
-- (on Linux under Xvfb). Environment:
--    OXT_MEDIA_LOG        the file to append the result lines to (PASS,
--                         FAIL, INFO, DONE); a standalone with a user
--                         interface has no reliable stdout on Windows
--    OXT_MEDIA_WHAT       comma-separated: widget, revbrowser, player
--    OXT_MEDIA_URL        the test page (tools/ci/media_check.py PAGE)
--    OXT_MEDIA_WEBGL_URL  the page that draws with WebGL (WEBGL_PAGE there)
--    OXT_MEDIA_WEBGL_COLOUR  the colour that page draws, as it reports it
--    OXT_MEDIA_FILES      comma-separated media files to play
--    OXT_MEDIA_EXTENSIONS the Extensions folder with the browser widget
--                         and com.livecode.library.widgetutils
--    OXT_MEDIA_REVBROWSER the revbrowser external (.so, .dll or .bundle)
--    OXT_MEDIA_LOGIN      on Windows, where to ask media_check.py for what
--                         only it can do with the browser's login box
--                         (tools/ci/login_box.py)
--    OXT_MEDIA_SNAPSHOTS  a folder for the snapshots of the player's
--                         controller (Linux) and of the browser's login
--                         box (Windows), if set
--
-- Quits with the number of failed checks.

local sFails, sEvents
-- checkOverlap and the handler it has run meanwhile
local sScriptsEnd, sScripts, sOverlaps, sAsking, sScriptError
-- How often loginBox has asked
local sLoginAsks

command logLine pText
   put pText & return after URL ("binfile:" & $OXT_MEDIA_LOG)
end logLine

command check pName, pOK, pDetail
   replace return with " | " in pDetail
   if pOK then
      logLine "PASS " & pName & ": " & pDetail
   else
      add 1 to sFails
      logLine "FAIL " & pName & ": " & pDetail
   end if
end check

-- Called by the test stack's script with what happened
command mediaCheckEvent pEvent
   put pEvent & return after sEvents
end mediaCheckEvent

function waitFor pEvent, pSeconds
   put the milliseconds + pSeconds * 1000 into tEnd
   repeat while the milliseconds < tEnd
      if sEvents contains pEvent then return true
      wait 100 milliseconds with messages
   end repeat
   return sEvents contains pEvent
end waitFor

-- The handlers of the test stack, which report every message to this one
private function stackScript
   local tScript
   repeat for each item tMessage in "browserDocumentLoadComplete,browserDocumentLoadFailed,browserDocumentComplete,browserDocumentFailed,oxtReport,playStopped,currentTimeChanged"
      put "on" && tMessage && "p1, p2" & return after tScript
      put "   dispatch" && quote & "mediaCheckEvent" & quote && "to stack" && quote & "OXTMediaCheck" & quote && "with" && quote & tMessage & ":" & quote && "&& p1 && p2" & return after tScript
      put "end" && tMessage & return after tScript
   end repeat
   return tScript
end stackScript

on startup
   put 0 into sFails
   put empty into sEvents
   put $OXT_MEDIA_WHAT into tWhat
   if tWhat is empty then put "widget,revbrowser,player" into tWhat
   logLine "INFO platform=" & the platform & " version=" & the version & " processor=" & the processor & " environment=" & the environment
   try
      create stack "MediaCheck"
      set the script of stack "MediaCheck" to stackScript()
      set the rect of stack "MediaCheck" to 100,100,740,580
      go stack "MediaCheck"
      wait 500 milliseconds with messages
      if "widget" is among the items of tWhat then checkWidget $OXT_MEDIA_URL
      if "revbrowser" is among the items of tWhat then checkRevBrowser $OXT_MEDIA_URL
      if "player" is among the items of tWhat then
         repeat for each item tFile in $OXT_MEDIA_FILES
            checkPlayer tFile
         end repeat
         -- On Linux the engine draws the controller (mplayer only draws the
         -- video): it is checked with the first AVI file, whose frames are
         -- all key frames (mplayer seeks an MP4 file to its key frame
         -- before the time, and the MP4 files have one)
         if the platform is "Linux" then
            repeat for each item tFile in $OXT_MEDIA_FILES
               if tFile ends with ".avi" then
                  checkController tFile
                  exit repeat
               end if
            end repeat
         end if
      end if
   catch tError
      check "no script error", false, tError
   end try
   logLine "DONE " & sFails
   quit sFails
end startup

command checkWidget pUrl
   put empty into sEvents
   put $OXT_MEDIA_EXTENSIONS into tExtensions
   load extension from file (tExtensions & "/com.livecode.library.widgetutils/module.lcm")
   load extension from file (tExtensions & "/com.livecode.widget.browser/module.lcm")
   put the result into tResult
   check "browser widget: extension loads", tResult is empty, tResult
   if tResult is not empty then exit checkWidget
   create widget "Browser" as "com.livecode.widget.browser" in card 1 of stack "MediaCheck"
   set the rect of widget "Browser" of stack "MediaCheck" to 0,0,640,400
   set the javascriptHandlers of widget "Browser" of stack "MediaCheck" to "oxtReport"
   set the url of widget "Browser" of stack "MediaCheck" to pUrl
   check "browser widget: the page loads", waitFor("browserDocumentLoadComplete:", 30), sEvents
   check "browser widget: its JavaScript calls a handler of the script", waitFor("oxtReport: loaded", 15), sEvents
   logWaited "browser widget"
   put the htmlText of widget "Browser" of stack "MediaCheck" into tHtml
   check "browser widget: htmlText is the page after its JavaScript ran", tHtml contains "script ran: 3", char 1 to 120 of tHtml
   checkWidgetScale
   -- The page again: with CEF (Windows; Linux when OXT_BROWSER_BACKEND is
   -- cef) its script finds liveCode as it is read, not only once the page
   -- has loaded. Until 0.2.8-dp.2 the handlers came only with a message
   -- the browser sent when the page started to load, which CEF 156 could
   -- deliver after the page's script had run, or to the page before it
   -- (OXTCefRenderApp::OnContextCreated, libbrowser_cefprocess.cpp)
   if the platform is "Win32" or $OXT_BROWSER_BACKEND is "cef" then
      put empty into sEvents
      set the url of widget "Browser" of stack "MediaCheck" to pUrl & "?again"
      check "browser widget: the page loads again", waitFor("browserDocumentLoadComplete:", 30), sEvents
      check "browser widget: its JavaScript calls a handler as the page is read", waitFor("oxtReport: inline ?again", 5), sEvents
      check "browser widget: its JavaScript calls a handler after the page loaded again", waitFor("oxtReport: loaded", 15), sEvents
      logWaited "browser widget, the page again"
      checkOverlap
      checkPageGone pUrl
      checkClosedInCall
      checkWebGL
   end if
   checkDesktopName "browser widget"
   delete widget "Browser" of card 1 of stack "MediaCheck"
   if the platform is "Win32" and $OXT_MEDIA_LOGIN is not empty then checkLogin pUrl
end checkWidget

-- Two handlers that ask the page at once each get their own answer. A
-- handler that asks the page something waits for the answer while others
-- run, and one of those can ask it too: the IDE's Dictionary runs a script
-- in its page every half second until the page reports. Up to
-- 0.2.9-experimental.1 CEF's browser had one place for all of a page's
-- answers. An htmlText asked for so was the value of the other handler's
-- script, and on Windows, where the answers come on a thread of CEF's, the
-- engine now and then ended with an access violation, as one answer was
-- freed while it was copied (libbrowser_cef_result.h; the IDE tour of main
-- at af5a7037, 2026-12-25, run 51808961727).
command checkOverlap
   local tHtml, tAsked, tWrong, tSuch, tError
   put 0 into tAsked
   put 0 into tWrong
   put 0 into sScripts
   put 0 into sOverlaps
   put false into sAsking
   put empty into sScriptError
   put the milliseconds + 3000 into sScriptsEnd
   send "runPageScript" to me in 5 milliseconds
   repeat while the milliseconds < sScriptsEnd
      put true into sAsking
      try
         put the htmlText of widget "Browser" of card 1 of stack "MediaCheck" into tHtml
      catch tError
         put "it threw" && tError into tHtml
      end try
      put false into sAsking
      add 1 to tAsked
      if not (tHtml contains "script ran: 3") then
         add 1 to tWrong
         put ", such as" && char 1 to 60 of tHtml into tSuch
      end if
      wait 0 milliseconds with messages
   end repeat
   check "browser widget: htmlText is the page while another handler runs scripts in it", tWrong is 0 and sOverlaps > 0 and sScriptError is empty, \
         tAsked && "asked," && sOverlaps && "scripts run while one waited;" && tWrong && "were not the page" & tSuch && sScriptError
end checkOverlap

on runPageScript
   local tError
   if the milliseconds >= sScriptsEnd then exit runPageScript
   if sAsking then add 1 to sOverlaps
   try
      do "'the value of a script'" in widget "Browser" of card 1 of stack "MediaCheck"
   catch tError
      put "a script threw" && tError into sScriptError
   end try
   send "runPageScript" to me in 5 milliseconds
end runPageScript

-- A page can draw with WebGL: on Windows always, on the graphics card or
-- on Windows' stand-in for one. The page's shaders go through Direct3D's
-- compiler, d3dcompiler_47.dll, which is Windows' own (the packages bring
-- none, tools/oxt/package.py). Elsewhere Chromium wants a graphics card
-- for it, which a CI runner has not, so what came of it is only written
-- down.
command checkWebGL
   local tLine, tDrawn
   -- the widget makes a browser as its card opens
   put empty into sEvents
   go card 1 of stack "MediaCheck"
   if not waitFor("oxtReport: loaded", 30) then
      check "browser widget: the page loads before the one with WebGL", false, sEvents
      exit checkWebGL
   end if
   put empty into sEvents
   set the url of widget "Browser" of card 1 of stack "MediaCheck" to $OXT_MEDIA_WEBGL_URL
   get waitFor("oxtReport: webgl ", 60)
   repeat for each line tLine in sEvents
      if tLine begins with "oxtReport: webgl " then put word 3 to -1 of tLine into tDrawn
   end repeat
   if tDrawn is empty then put "the page reported nothing" & return & sEvents into tDrawn
   if the platform is "Win32" then
      check "browser widget: a page draws with WebGL", tDrawn begins with $OXT_MEDIA_WEBGL_COLOUR, tDrawn
   else
      logLine "INFO browser widget: a page that draws with WebGL reported" && line 1 of tDrawn
   end if
end checkWebGL

-- A handler that waits for the page's answer goes on when the page is gone
-- without one. Up to 0.2.9-experimental.1 it waited for good. When another
-- page has replaced it, the htmlText is that one's; when the browser was
-- closed, there is none.
command checkPageGone pUrl
   local tName, tHtml, tOther
   -- a page of another site, so that the busy one cannot hold it up
   put pUrl into tOther
   replace "127.0.0.1" with "localhost" in tOther
   put empty into sEvents
   put "browser widget: htmlText is the next page's when the page is replaced first" into tName
   put htmlTextMeanwhile(tName, "openPage" && quote & tOther & quote) into tHtml
   check tName, not (tHtml contains "too busy to answer"), char 1 to 120 of tHtml
   check "browser widget: that next page loads", waitFor("browserDocumentLoadComplete: http://localhost", 30), sEvents

   put "browser widget: htmlText is empty when the browser is closed first" into tName
   put htmlTextMeanwhile(tName, "closeBrowser") into tHtml
   check tName, tHtml is empty, char 1 to 120 of tHtml
end checkPageGone

-- The htmlText asked for while the page is too busy to answer, with
-- pMessage sent to this script meanwhile
function htmlTextMeanwhile pName, pMessage
   local tHtml, tId, tError
   do "document.getElementById('h').textContent = 'too busy to answer';" && \
         "setTimeout(function() { var t = Date.now(); while (Date.now() - t < 10000); }, 0)" in widget "Browser" of card 1 of stack "MediaCheck"
   send pMessage to me in 100 milliseconds
   send "stillWaiting" && quote & pName & quote to me in 20 seconds
   put the result into tId
   try
      put the htmlText of widget "Browser" of card 1 of stack "MediaCheck" into tHtml
   catch tError
      put "it threw" && tError into tHtml
   end try
   cancel tId
   return tHtml
end htmlTextMeanwhile

on openPage pUrl
   set the url of widget "Browser" of card 1 of stack "MediaCheck" to pUrl
end openPage

-- (its card is left)
on closeBrowser
   if the number of cards of stack "MediaCheck" is 1 then create card in stack "MediaCheck"
   go card 2 of stack "MediaCheck"
end closeBrowser

-- Said here, as the handler that waits for good never can;
-- media_check.py's time limit then ends the engine
on stillWaiting pName
   check pName, false, "still waiting for the page after 20 seconds"
end stillWaiting

-- A browser can be closed while its page calls a handler. Up to
-- 0.2.9-experimental.1 it was deleted on Windows while a thread of CEF's
-- still used it for the call (OXTCefBrowserClient's m_owner,
-- libbrowser_cef.cpp), and the engine ended with an access violation: with
-- calls that take as long as these, within a few closings.
command checkClosedInCall
   local tClosed
   put 0 into tClosed
   closeBrowser
   repeat 12 times
      put empty into sEvents
      -- the widget makes a browser as its card opens, and loads its page
      go card 1 of stack "MediaCheck"
      if not waitFor("oxtReport: loaded", 30) then exit repeat
      -- (the test stack's handler takes no third parameter. A hundred
      -- calls, as on Linux CEF works on the engine's thread, where a page
      -- that never stopped calling would leave the script no turn)
      do "var oxtLong = new Array(2000001).join('x'), oxtCalls = 0;" && \
            "setInterval(function() { if (oxtCalls++ < 100) liveCode.oxtReport('long', 'call', oxtLong); }, 10)" in widget "Browser" of card 1 of stack "MediaCheck"
      if not waitFor("oxtReport: long call", 15) then exit repeat
      closeBrowser
      add 1 to tClosed
   end repeat
   check "browser widget: it can be closed while its page calls a handler", tClosed is 12, tClosed && "of 12 closed" & return & sEvents
end checkClosedInCall

-- On Windows a page that needs a name and a password asks for them in a
-- box (libbrowser_cef_win.cpp). Up to 0.2.10 there never was one, and since
-- CEF 156 the page did not load at all. The box must hold nothing up: opened
-- where CEF asks for the login, on a thread of CEF's own, it let no browser
-- load anything until it was answered, a handler that asked one for its
-- htmlText waited too, and an engine that quit meanwhile hung.
command checkLogin pUrl
   local tServer, tPage, tBox, tName, tId, tHtml, tClosed
   set the itemDelimiter to "/"
   put item 1 to 3 of pUrl into tServer
   set the itemDelimiter to comma
   go card 1 of stack "MediaCheck"
   create widget "Login" as "com.livecode.widget.browser" in card 1 of stack "MediaCheck"
   set the rect of widget "Login" of card 1 of stack "MediaCheck" to 0,0,640,240
   create widget "Other" as "com.livecode.widget.browser" in card 1 of stack "MediaCheck"
   set the rect of widget "Other" of card 1 of stack "MediaCheck" to 0,240,640,480
   put empty into sEvents
   set the url of widget "Login" of card 1 of stack "MediaCheck" to pUrl
   get waitFor("browserDocumentLoadComplete:", 30)

   put tServer & "/login/north/" into tPage
   put empty into sEvents
   set the url of widget "Login" of card 1 of stack "MediaCheck" to tPage
   put loginBox("look") into tBox
   check "browser widget: a page that needs a login asks for it in a box", line 1 of tBox is "box", tBox & return & sEvents
   if line 1 of tBox is not "box" then exit checkLogin
   check "browser widget: the login box says what the login is for and hides the password", \
         tBox contains char 8 to -1 of tServer and tBox contains "the area north" and tBox contains "password=hidden", tBox
   if $OXT_MEDIA_SNAPSHOTS is not empty then
      -- (the stack on the screen, with the box in its middle)
      export snapshot from rectangle (the rect of stack "MediaCheck") to file ($OXT_MEDIA_SNAPSHOTS & "/login-box.png") as PNG
   end if

   put empty into sEvents
   set the url of widget "Other" of card 1 of stack "MediaCheck" to pUrl & "?other"
   check "browser widget: another browser loads its page while the login box is open", \
         waitFor("browserDocumentLoadComplete:" && pUrl & "?other", 15), sEvents
   put "browser widget: htmlText does not wait for the login box" into tName
   send "stillWaiting" && quote & tName & quote to me in 20 seconds
   put the result into tId
   put the htmlText of widget "Login" of card 1 of stack "MediaCheck" into tHtml
   cancel tId
   check tName, tHtml contains "script ran: 3", char 1 to 120 of tHtml

   put empty into sEvents
   put loginBox("login oxt wrong") into tClosed
   put loginBox("look") into tBox
   check "browser widget: a wrong login is asked for again", tClosed is "closed" and line 1 of tBox is "box", tClosed & return & tBox & return & sEvents
   put loginBox("login oxt sesame") into tClosed
   checkLoginPage "the right login opens the page", tPage, "welcome to north", tClosed

   put tServer & "/login/south/" into tPage
   put empty into sEvents
   set the url of widget "Login" of card 1 of stack "MediaCheck" to tPage
   put loginBox("cancel") into tClosed
   -- (a picture on that page needs the same login: a second box for it would
   -- keep the page from being loaded)
   checkLoginPage "without a login it is the page the server has for that, which asks no more", tPage, "no entry to south", tClosed

   set the url of widget "Login" of card 1 of stack "MediaCheck" to tServer & "/login/east/"
   put loginBox("look") into tBox
   closeBrowser
   put loginBox("gone") into tClosed
   check "browser widget: the login box closes with its browser", line 1 of tBox is "box" and tClosed is "gone", tBox & return & tClosed

   -- The browser is made again and loads its page. This box stays open:
   -- whether the engine quits all the same, media_check.py sees.
   go card 1 of stack "MediaCheck"
   put loginBox("look") into tBox
   check "browser widget: the login box is open as the engine quits", line 1 of tBox is "box", tBox
end checkLogin

private command checkLoginPage pName, pPage, pText, pClosed
   local tLoaded, tHtml
   put waitFor("browserDocumentLoadComplete:" && pPage, 30) into tLoaded
   put the htmlText of widget "Login" of card 1 of stack "MediaCheck" into tHtml
   check "browser widget:" && pName, pClosed is "closed" and tLoaded and tHtml contains pText, \
         pClosed & return & sEvents & char 1 to 120 of tHtml
end checkLoginPage

-- What tools/ci/login_box.py says when it is asked to look at the login box
-- or to answer it (its header has the words). The box is the engine's
-- window, so messages are handled meanwhile.
private function loginBox pAsk
   local tFile, tEnd, tAnswer
   add 1 to sLoginAsks
   put $OXT_MEDIA_LOGIN & "." & sLoginAsks into tFile
   put pAsk & return into URL ("binfile:" & tFile)
   put the milliseconds + 30000 into tEnd
   repeat while the milliseconds < tEnd
      -- No answer is empty. A file that was just renamed can be there and yet
      -- closed to others for a moment more, on Windows
      if there is a file (tFile & ".done") then
         put URL ("binfile:" & tFile & ".done") into tAnswer
         if tAnswer is not empty then return tAnswer
      end if
      wait 50 milliseconds with messages
   end repeat
   return "no answer"
end loginBox

-- How long the page looked for liveCode before it could call a handler
-- (the page of tools/ci/media_check.py, "waited"): a page in a browser
-- process of its own gets it a moment after its script has started
command logWaited pWhat
   local tLine
   repeat for each line tLine in sEvents
      if tLine begins with "oxtReport: waited " then
         logLine "INFO" && pWhat & ": the page had liveCode" && word 3 of tLine && "ms after its script ran"
         exit logWaited
      end if
   end repeat
end logWaited

-- The desktop's name after a browser was made: as the session gave it
-- (tools/ci/media_check.py --desktop). The engine keeps the name from
-- Chromium while Chromium starts (libbrowser_cef_desktop_lnx.h: named
-- GNOME or Xfce, Chromium 156 loaded GTK 3 into the GTK 2 engine and
-- ended it, 0.2.8-dp.2), and puts it back for scripts and for the
-- programs the engine starts.
command checkDesktopName pWhat
   if $OXT_MEDIA_DESKTOP is empty then exit checkDesktopName
   check pWhat & ": the desktop's name is as it was once the browser is made", $XDG_CURRENT_DESKTOP is $OXT_MEDIA_DESKTOP and \
         shell("printf %s " & quote & "$XDG_CURRENT_DESKTOP" & quote) is $OXT_MEDIA_DESKTOP, \
         "XDG_CURRENT_DESKTOP=" & $XDG_CURRENT_DESKTOP && "DESKTOP_SESSION=" & $DESKTOP_SESSION
end checkDesktopName

-- The page is drawn at the stack's scale: as many CSS pixels wide as the
-- widget is points (window.innerWidth), at the screen's pixels a point
-- (window.devicePixelRatio). On a Linux desktop scaled as GNOME scales
-- one (tools/ci/media_check.py --desktop-scale), WebKitGTK up to
-- 0.2.8-dp.2 drew a page at four times its size in a widget of twice the
-- size: innerWidth was half the widget's width and devicePixelRatio 4,
-- the Dictionary's page double (bwmilby on the forum, Ubuntu 26.04). The
-- helper was given the scale (GDK_SCALE) and GTK 3 then took the
-- desktop's Xft/DPI, which has the scale in it already
-- (libbrowser_webkitprocess_lnx.cpp, OXTUseUnscaledFontDpi). Checked on
-- Linux; elsewhere the numbers are only written down.
command checkWidgetScale
   local tLine, tSize, tWidth, tRatio, tScale
   repeat for each line tLine in sEvents
      if tLine begins with "oxtReport: size " then put word 3 to 4 of tLine into tSize
   end repeat
   put word 1 of tSize into tWidth
   put word 2 of tSize into tRatio
   put the screenPixelScale into tScale
   if the platform is not "Linux" then
      logLine "INFO browser widget: the page is" && tWidth && "CSS pixels wide in a widget of" && the width of widget "Browser" of stack "MediaCheck" && \
            "points, devicePixelRatio" && tRatio & ", screenPixelScale" && tScale
      exit checkWidgetScale
   end if
   if $OXT_MEDIA_DESKTOP_SCALE is not empty then
      check "browser widget: the engine has the desktop's scale", tScale is $OXT_MEDIA_DESKTOP_SCALE, "screenPixelScale=" & tScale && "desktop=" & $OXT_MEDIA_DESKTOP_SCALE
   end if
   check "browser widget: the page is as wide as the widget", tWidth is a number and abs(tWidth - the width of widget "Browser" of stack "MediaCheck") <= 1, \
         "innerWidth=" & tWidth && "widget=" & the width of widget "Browser" of stack "MediaCheck" && "screenPixelScale=" & tScale
   check "browser widget: the page has the screen's pixels", tRatio is a number and abs(tRatio - tScale) < 0.01, \
         "devicePixelRatio=" & tRatio && "screenPixelScale=" & tScale
end checkWidgetScale

command checkRevBrowser pUrl
   put empty into sEvents
   -- A stack whose externals property lists revbrowser, as a standalone's
   -- mainstack does
   put specialFolderPath("temporary") & "/oxt-media-check-externals.livecode" into tFile
   create stack "RevBrowserHost"
   set the externals of stack "RevBrowserHost" to $OXT_MEDIA_REVBROWSER
   save stack "RevBrowserHost" as tFile
   delete stack "RevBrowserHost"
   start using stack tFile
   check "revBrowser: the external loads", "revBrowser" is among the lines of the externalPackages of stack "RevBrowserHost", the externalPackages of stack "RevBrowserHost"
   try
      if the platform is "MacOS" then
         put revBrowserOpen(the windowID of stack "MediaCheck", pUrl) into tId
      else
         put revBrowserOpenCef(the windowID of stack "MediaCheck", pUrl) into tId
      end if
   catch tError
      put tError into tId
   end try
   check "revBrowser: a browser opens", tId is an integer, tId
   if tId is not an integer then exit checkRevBrowser
   revBrowserSet tId, "rect", "0,0,640,400"
   check "revBrowser: the page loads", waitFor("browserDocumentComplete:", 30), sEvents
   -- (htmltext is the page's source on macOS, the document after its
   -- JavaScript ran with CEF)
   put revBrowserGet(tId, "htmltext") into tHtml
   check "revBrowser: htmltext is the page", tHtml contains "<title>OXT media check</title>", char 1 to 120 of tHtml
   put revBrowserExecuteScript(tId, "result = document.getElementById('h').textContent;") into tText
   check "revBrowser: the page's JavaScript ran (revBrowserExecuteScript)", tText is "script ran: 3", tText
   checkRevBrowserTexts tId
   checkRevBrowserParameters tId
   checkDesktopName "revBrowser"
   revBrowserClose tId
end checkRevBrowser

-- A text of the page comes to a handler as it is, with the quotes and the
-- lines that it has, and so does an address
command checkRevBrowserTexts pId
   local tText, tAddress
   put "say" && quote & "hi" & quote into tText
   revBrowserAddJavaScriptHandler pId, "oxtReport"
   put empty into sEvents
   get revBrowserExecuteScript(pId, "liveCode.oxtReport('say \x22hi\x22'); liveCode.oxtReport('two\nlines');")
   check "revBrowser: a page's text with quotes comes as it is", waitFor("oxtReport:" && tText & space & return, 10), sEvents
   check "revBrowser: and one with two lines", waitFor("oxtReport: two" & return & "lines" & space & return, 10), sEvents
   put empty into sEvents
   put "data:text/html,<title>x</title>" & tText into tAddress
   revBrowserNavigate pId, tAddress
   -- (a browser can write a space and a quote in an address as %20 and %22)
   check "revBrowser: an address with quotes comes too", waitFor("browserDocumentComplete:" && pId && "data:text/html,", 30), sEvents
end checkRevBrowserTexts

-- A call that lacks a parameter is an error that a script can catch, and the
-- browser goes on
command checkRevBrowserParameters pId
   local tResult, tErrors
   put 0 into tErrors
   try
      put revBrowserGet(pId) into tResult
   catch tResult
      if tResult contains "wrong number of parameters" then add 1 to tErrors
   end try
   try
      revBrowserNavigate pId
   catch tResult
      if tResult contains "wrong number of parameters" then add 1 to tErrors
   end try
   try
      XBrowser_Navigate
   catch tResult
      if tResult contains "wrong number of parameters" then add 1 to tErrors
   end try
   put revBrowserExecuteScript(pId, "result = 6 * 7;") into tResult
   check "revBrowser: a call that lacks a parameter is an error", \
         tErrors is 3 and tResult is 42, tErrors && "of 3 errors," && tResult
end checkRevBrowserParameters

command checkPlayer pFile
   put empty into sEvents
   set the itemdelimiter to "/"
   put "player " & item -1 of pFile into tName
   set the itemdelimiter to comma
   create player "Player" in card 1 of stack "MediaCheck"
   set the rect of player "Player" of stack "MediaCheck" to 0,0,320,260
   set the filename of player "Player" of stack "MediaCheck" to pFile
   if the result is not empty then logLine "INFO " & tName & ": setting the filename: " & the result
   start player "Player" of stack "MediaCheck"
   -- until it has played for a while (a player may take a moment to start)
   put the milliseconds + 4000 into tEnd
   repeat while the milliseconds < tEnd
      wait 250 milliseconds with messages
      if the currentTime of player "Player" of stack "MediaCheck" > 0 then exit repeat
   end repeat
   wait 500 milliseconds with messages
   put the duration of player "Player" of stack "MediaCheck" into tDuration
   put the timeScale of player "Player" of stack "MediaCheck" into tScale
   check tName & ": duration and timeScale", tDuration > 0 and tScale > 0, "duration=" & tDuration && "timeScale=" & tScale
   put the currentTime of player "Player" of stack "MediaCheck" into tTime
   -- (each movie in tools/ci/media is of this size, and a sound has none)
   if the platform is "Linux" then
      put the formattedWidth of player "Player" of stack "MediaCheck" & comma & the formattedHeight of player "Player" of stack "MediaCheck" into tSize
      if pFile ends with ".wav" then
         check tName & ": a sound has no size", tSize is "0,0", tSize
      else
         check tName & ": the size of the movie (formattedWidth, formattedHeight)", tSize is "160,120", tSize
      end if
   end if
   check tName & ": it plays (currentTime moves on)", tTime > 0 and tTime < tDuration and not the paused of player "Player" of stack "MediaCheck", "currentTime=" & tTime && "paused=" & the paused of player "Player" of stack "MediaCheck"
   -- Paused, the currentTime must stop: at once with a sound device, or
   -- once the sound already sent has drained without one (mplayer with
   -- ao=null keeps counting that for a moment), and then stay put
   set the paused of player "Player" of stack "MediaCheck" to true
   put the currentTime of player "Player" of stack "MediaCheck" into tTime
   put the milliseconds + 2000 into tEnd
   repeat while the milliseconds < tEnd
      wait 200 milliseconds with messages
      put the currentTime of player "Player" of stack "MediaCheck" into tLater
      if tLater = tTime then exit repeat
      put tLater into tTime
   end repeat
   wait 600 milliseconds with messages
   put the currentTime of player "Player" of stack "MediaCheck" into tLater
   check tName & ": it pauses", the paused of player "Player" of stack "MediaCheck" and tScale > 0 and abs(tLater - tTime) / tScale < 0.05, "currentTime " & tTime & " then " & tLater && "paused=" & the paused of player "Player" of stack "MediaCheck"
   put empty into sEvents
   start player "Player" of stack "MediaCheck"
   if tScale > 0 then put tDuration / tScale + 10 into tWait
   else put 15 into tWait
   check tName & ": playStopped at the end", waitFor("playStopped:", tWait), sEvents
   delete player "Player" of stack "MediaCheck"
end checkPlayer

-- The controller of the Linux player (engine/src/player-legacy.cpp): its
-- play button plays and pauses the movie and shows which it does, a click
-- in its well seeks there (with currentTimeChanged) and moves the thumb.
-- The controller is the bottom 26 pixels of the player: the play button
-- the 26 on the left, the well from there to 8 pixels from the right.
command checkController pFile
   put empty into sEvents
   set the itemdelimiter to "/"
   put "player controller (" & item -1 of pFile & ")" into tName
   set the itemdelimiter to comma
   set the defaultStack to "MediaCheck"
   create player "Player" in card 1 of stack "MediaCheck"
   set the showBorder of player "Player" of stack "MediaCheck" to false
   set the rect of player "Player" of stack "MediaCheck" to 0,0,320,260
   set the showController of player "Player" of stack "MediaCheck" to true
   -- (the part played is drawn in the hiliteColor)
   set the hiliteColor of player "Player" of stack "MediaCheck" to 255,0,0
   set the filename of player "Player" of stack "MediaCheck" to pFile
   wait 500 milliseconds with messages
   put 247 into tY
   check tName & ": it is drawn, paused (the play button)", controllerPixels(tY, "2,13") is "dark,light", controllerPixels(tY, "2,13")
   controllerSnapshot "paused"

   click at 13, tY
   put the milliseconds + 4000 into tEnd
   repeat while the milliseconds < tEnd
      wait 250 milliseconds with messages
      if the currentTime of player "Player" of stack "MediaCheck" > 0 then exit repeat
   end repeat
   wait 300 milliseconds with messages
   put the currentTime of player "Player" of stack "MediaCheck" into tTime
   check tName & ": its play button plays the movie", tTime > 0 and not the paused of player "Player" of stack "MediaCheck", "currentTime=" & tTime && "paused=" & the paused of player "Player" of stack "MediaCheck"
   check tName & ": it shows the pause button while the movie plays", item 2 of controllerPixels(tY, "2,13") is "dark", controllerPixels(tY, "2,13")
   controllerSnapshot "playing"

   click at 13, tY
   wait 300 milliseconds with messages
   check tName & ": its pause button pauses the movie", the paused of player "Player" of stack "MediaCheck", "paused=" & the paused of player "Player" of stack "MediaCheck"
   check tName & ": it shows the play button while paused", item 2 of controllerPixels(tY, "2,13") is "light", controllerPixels(tY, "2,13")

   -- The middle of the well (26 to 312, its thumb 10 wide) is half the
   -- movie
   put empty into sEvents
   click at 169, tY
   wait 500 milliseconds with messages
   put the duration of player "Player" of stack "MediaCheck" into tDuration
   put the timeScale of player "Player" of stack "MediaCheck" into tScale
   put the currentTime of player "Player" of stack "MediaCheck" into tTime
   check tName & ": a click in its well seeks there", tDuration > 0 and tScale > 0 and abs(tTime - tDuration / 2) / tScale < 0.3, "currentTime=" & tTime && "duration=" & tDuration && "timeScale=" & tScale
   check tName & ": currentTimeChanged after the seek", waitFor("currentTimeChanged:", 2), sEvents
   check tName & ": the thumb is at the middle of the well", controllerPixels(tY, "100,169,250") is "played,light,dark", controllerPixels(tY, "100,169,250")
   controllerSnapshot "seeked"

   put empty into sEvents
   click at 13, tY
   if tScale > 0 then put tDuration / tScale + 10 into tWait
   else put 15 into tWait
   check tName & ": playStopped at the end", waitFor("playStopped:", tWait), sEvents
   wait 300 milliseconds with messages
   check tName & ": at the end, the play button and the thumb at the end", controllerPixels(tY, "13,250,306") is "light,played,light", controllerPixels(tY, "13,250,306")
   controllerSnapshot "ended"
   delete player "Player" of stack "MediaCheck"
end checkController

-- What the controller shows at x, y for each x of pXs (in the snapshot of
-- the player the engine draws): dark (its background or the well), light
-- (an icon or the thumb, white), played (red, the hiliteColor), or the
-- color
private function controllerPixels pY, pXs
   create invisible image "Snapshot" in card 1 of stack "MediaCheck"
   export snapshot from player "Player" of stack "MediaCheck" to image "Snapshot" of stack "MediaCheck" as PNG
   put the width of image "Snapshot" of stack "MediaCheck" into tWidth
   put the imageData of image "Snapshot" of stack "MediaCheck" into tData
   delete image "Snapshot" of stack "MediaCheck"
   repeat for each item tX in pXs
      put (pY * tWidth + tX) * 4 into tOffset
      put byteToNum(byte tOffset + 2 of tData) & comma & byteToNum(byte tOffset + 3 of tData) & comma & byteToNum(byte tOffset + 4 of tData) into tRGB
      if max(item 1 of tRGB, item 2 of tRGB, item 3 of tRGB) < 60 then
         put "dark" into tWhat
      else if min(item 1 of tRGB, item 2 of tRGB, item 3 of tRGB) > 200 then
         put "light" into tWhat
      else if item 1 of tRGB > 200 and max(item 2 of tRGB, item 3 of tRGB) < 60 then
         put "played" into tWhat
      else
         put tRGB into tWhat
      end if
      put tWhat & comma after tResult
   end repeat
   delete the last char of tResult
   return tResult
end controllerPixels

-- The player as the engine draws it and as the screen shows it (with
-- mplayer's video), when OXT_MEDIA_SNAPSHOTS names a folder for them
private command controllerSnapshot pName
   if $OXT_MEDIA_SNAPSHOTS is empty then exit controllerSnapshot
   export snapshot from player "Player" of stack "MediaCheck" to file ($OXT_MEDIA_SNAPSHOTS & "/controller-" & pName & ".png") as PNG
   put globalLoc(the topLeft of player "Player" of stack "MediaCheck") into tTopLeft
   put globalLoc(the bottomRight of player "Player" of stack "MediaCheck") into tBottomRight
   set the JPEGQuality to 60
   export snapshot from rectangle (tTopLeft & comma & tBottomRight) to file ($OXT_MEDIA_SNAPSHOTS & "/screen-" & pName & ".jpg") as JPEG
end controllerSnapshot
