script "CoreEngineAndroidBrowsers"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- What a page tells a script on Android: the handlers that it calls in a
-- browser widget, with their values, and that it has done the JavaScript
-- which a script gave it, in the widget and in the older browser control,
-- with what came out of it.
--
-- Java says all of this in a thread of the WebView's own, and the engine
-- takes it up in its own (libbrowser_android.cpp, mblandroidbrowser.cpp).
-- Before, both were at work at the same time, which could end the app, and an
-- answer that was there before its question was noted kept the script waiting
-- for 30 seconds. A page's whole numbers from 2147483648 on came as empty, and
-- a tab in a script's JavaScript was the end of a line in the page.
-- (tools/ci/tests/test_browser_android.py has what only a Java that is made
-- up can show.)

-- What came from the page, a line each
global gPageSaid

local sLoaded

on TestSetup
   TestSkipIfNot "platform", "android"
   put empty into gPageSaid
   put empty into sLoaded
end TestSetup

on TestTeardown
   if there is a stack "Pages" then delete stack "Pages"
end TestTeardown

-- The handlers that the page calls. They are in the widget's script, as the
-- messages of a widget go there first
private function widgetScript
   local tScript
   put "global gPageSaid" & return into tScript
   repeat for each item tMessage in "browserDocumentLoadBegin,browserDocumentLoadComplete"
      put "on" && tMessage && return & "put" && quote & tMessage & quote && "& return after gPageSaid" & return & "end" && tMessage & return after tScript
   end repeat
   put "on pageSays pFirst, pSecond, pThird, pFourth, pFifth" & return & \
         "put pFirst && pSecond && pThird && pFourth && pFifth & return after gPageSaid" & return & \
         "end pageSays" & return after tScript
   put "on pageNests pWhat, pValue" & return & \
         "local tLevels" & return & \
         "put 0 into tLevels" & return & \
         "repeat while pValue is an array" & return & \
         "add 1 to tLevels" & return & \
         "put pValue[1] into pValue" & return & \
         "end repeat" & return & \
         "put pWhat && tLevels && pValue & return after gPageSaid" & return & \
         "end pageNests" & return after tScript
   return tScript
end widgetScript

-- Shows a page that does pScript once its handlers are there, which on Android
-- is after it has loaded, and waits until it says "done"
private command showPage pScript
   local tPage
   TestLoadExtension "com.livecode.library.widgetutils"
   TestLoadExtension "com.livecode.widget.browser"
   create stack "Pages"
   set the defaultStack to "Pages"
   set the rect of stack "Pages" to 0,0,400,300
   go stack "Pages"
   create widget "page" as "com.livecode.widget.browser"
   set the rect of widget "page" to 0,0,400,300
   set the script of widget "page" to widgetScript()
   set the javascriptHandlers of widget "page" to "pageSays" & return & "pageNests"
   put "<html><body><script>" & return & \
         "function nested(n) { var v = 'end'; for (var i = 0; i < n; i++) v = i % 2 ? {1: v} : [v]; return v; }" & return & \
         "function go() {" & return & \
         "  if (!(window.liveCode && liveCode.pageSays && liveCode.pageNests)) { setTimeout(go, 20); return; }" & return & \
         pScript & return & \
         "  liveCode.pageSays('done', '', '', '', '');" & return & \
         "}" & return & \
         "go();" & return & \
         "</script></body></html>" into tPage
   put base64Encode(tPage) into tPage
   replace return with empty in tPage
   set the url of widget "page" to "data:text/html;base64," & tPage
   waitUntilPageSays "done"
end showPage

private command waitUntilPageSays pWord
   local tEnd
   put the milliseconds + 40000 into tEnd
   repeat until pWord is among the words of gPageSaid or the milliseconds > tEnd
      wait 20 milliseconds with messages
   end repeat
end waitUntilPageSays

-- How many lines of gPageSaid from line pFirst on are pWord and 1, 2, 3 ...
private function countedLines pWord, pFirst
   local tCount
   put 0 into tCount
   repeat while word 1 to -1 of line (pFirst + tCount) of gPageSaid is pWord && (tCount + 1)
      add 1 to tCount
   end repeat
   return tCount
end countedLines

on TestWhatAPageCalls
   showPage "liveCode.pageSays('numbers', 7, -2147483648, 2147483647, 0.5);" & return & \
         "liveCode.pageSays('beyond', 2147483648, 4294967296, -2147483649, 9007199254740991);" & return & \
         "liveCode.pageNests('deep', nested(198));" & return & \
         "try { liveCode.pageNests('too deep', nested(199)); } catch (e) { liveCode.pageSays('error', '', '', '', ''); }" & return & \
         "try { liveCode.pageNests('far too deep', nested(5000)); } catch (e) { liveCode.pageSays('error', '', '', '', ''); }" & return & \
         "for (var i = 1; i <= 300; i++) liveCode.pageSays('call', i, '', '', '');"
   
   TestDiagnostic "the page said:" && line 1 to 7 of gPageSaid
   TestAssert "the page begins to load first", line 1 of gPageSaid is "browserDocumentLoadBegin"
   filter gPageSaid without "browserDocument*"
   TestAssert "numbers that an int can hold", line 1 of gPageSaid is "numbers 7 -2147483648 2147483647 0.5"
   TestAssert "whole numbers beyond it", line 2 of gPageSaid is "beyond 2147483648 4294967296 -2147483649 9007199254740991"
   TestAssert "lists and objects, 198 of them one in the other", line 3 of gPageSaid is "deep 198 end"
   TestAssert "more than 198 are an error in the page", word 1 to -1 of line 4 of gPageSaid is "error"
   TestAssert "far more as well", word 1 to -1 of line 5 of gPageSaid is "error"
   TestAssert "the 300 calls after them, in their order", countedLines("call", 6) is 300
   TestAssert "nothing else", the number of lines of gPageSaid is 306
end TestWhatAPageCalls

on TestJavaScriptInAWidget
   local tStart, tCount
   showPage empty
   put empty into gPageSaid
   put the milliseconds into tStart
   repeat with tCount = 1 to 100
      do "liveCode.pageSays('did'," && tCount & ", '', '', '')" in widget "page"
   end repeat
   do "liveCode.pageSays('tab', 'a" & tab & "b'.length, 'a" & tab & "b'.charCodeAt(1), '', '')" in widget "page"
   -- (As the dictionary says of Android)
   do "liveCode.pageSays('percent', '%41', '%2541', 7 % 41, '')" in widget "page"
   -- (Letters of other languages, and a script of two lines)
   do "liveCode.pageSays('letters'," & return & "String.fromCharCode(228, 8364) + '" & numToCodepoint(228) & numToCodepoint(8364) & "', '', '', '')" in widget "page"
   waitUntilPageSays "letters"
   TestDiagnostic "it took" && the milliseconds - tStart && "ms"
   TestAssert "a hundred times, one after the other", countedLines("did", 1) is 100
   TestAssert "a tab in a text", word 1 to -1 of line 101 of gPageSaid is "tab 3 9"
   TestAssert "a percent sign and two digits are one character, %25 is a percent sign", word 1 to -1 of line 102 of gPageSaid is "percent A %41 7"
   TestAssert "letters of other languages", word 2 of line 103 of gPageSaid is numToCodepoint(228) & numToCodepoint(8364) & numToCodepoint(228) & numToCodepoint(8364)
   TestAssert "none was waited for in vain", the milliseconds - tStart < 30000
end TestJavaScriptInAWidget

on browserFinishedLoading pUrl
   put pUrl into sLoaded
end browserFinishedLoading

private command waitUntilControlHasLoaded
   local tEnd
   put the milliseconds + 40000 into tEnd
   repeat until sLoaded is not empty or the milliseconds > tEnd
      wait 20 milliseconds with messages
   end repeat
end waitUntilControlHasLoaded

on TestJavaScriptInABrowserControl
   local tStart, tCount, tRight
   mobileControlCreate "browser", "the page"
   TestAssert "the control is there", "the page" is among the lines of mobileControls()
   mobileControlSet "the page", "rect", "0,0,300,300"
   mobileControlDo "the page", "load", "http://localhost/", "<html><body>Hello</body></html>"
   waitUntilControlHasLoaded
   TestAssert "the page has loaded", sLoaded is not empty
   
   put the milliseconds into tStart
   mobileControlDo "the page", "execute", "6 * 7"
   TestAssert "a number", the result is 42
   mobileControlDo "the page", "execute", "document.body.textContent + String.fromCharCode(228, 8364)"
   TestAssert "letters of other languages", the result is "Hello" & numToCodepoint(228) & numToCodepoint(8364)
   mobileControlDo "the page", "execute", "'a" & tab & "b'.length + ' ' + 'a" & tab & "b'.charCodeAt(1)"
   TestAssert "a tab in a text", the result is "3 9"
   mobileControlDo "the page", "execute", "'%41' + '%2541' + 7 % 41"
   TestAssert "a percent sign and two digits are one character, %25 is a percent sign", the result is "A%417"
   put 0 into tRight
   repeat with tCount = 1 to 100
      mobileControlDo "the page", "execute", "'n' +" && tCount
      if the result is "n" & tCount then add 1 to tRight
   end repeat
   TestAssert "a hundred times, one after the other", tRight is 100
   TestDiagnostic "it took" && the milliseconds - tStart && "ms"
   TestAssert "none was waited for in vain", the milliseconds - tStart < 30000
   mobileControlDelete "the page"
   
   -- A control that is made after one is gone gets its answers too
   mobileControlCreate "browser", "another"
   put empty into sLoaded
   mobileControlDo "another", "load", "http://localhost/", "<html><body>Hello</body></html>"
   waitUntilControlHasLoaded
   mobileControlDo "another", "execute", "'again'"
   TestAssert "a control made later", the result is "again"
   mobileControlDelete "another"
end TestJavaScriptInABrowserControl
