script "CoreEngineMacPrograms"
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
/*
What a script is told on a Mac about apps that it opens, documents that it gives them, and
scripts in the system's other languages.

The apps are made here, by macOS' own osacompile. They stay open until they are told to
quit, and each writes the path of every document that it is given.
*/

local sFolder

on TestSetup
   if the platform is not "MacOS" then
      exit TestSetup
   end if
   put the temporary folder & "/oxt-programs-" & the seconds & "-" & random(1000000) into sFolder
   create folder sFolder
   -- (the temporary folder is behind a link, and the system says where that leads)
   put line 1 of shell("cd '" & sFolder & "' && pwd -P") into sFolder
end TestSetup

on TestTeardown
   if sFolder is empty then
      exit TestTeardown
   end if
   get shell("pkill -9 -f '" & sFolder & "/'")
   get shell("rm -rf '" & sFolder & "'")
   put empty into sFolder
end TestTeardown

private function __MakeApp pName
   local tApp
   put sFolder & "/" & pName & ".app" into tApp
   put "on open theFiles" & lf & \
         "repeat with theFile in theFiles" & lf & \
         "do shell script" && quote & "echo " & quote && "& quoted form of POSIX path of theFile &" && \
         quote & " >> '" & sFolder & "/got'" & quote & lf & \
         "end repeat" & lf & "end open" & lf & "on run" & lf & "end run" & lf into URL ("binfile:" & sFolder & "/source")
   get shell("osacompile -s -o '" & tApp & "' '" & sFolder & "/source' 2>&1")
   if there is no folder (tApp & "/Contents/MacOS") then
      throw "no app:" && it
   end if
   return tApp
end __MakeApp

-- The process IDs of the app's program, as the system has them
private function __Running pApp
   return word 1 to -1 of shell("pgrep -f '" & pApp & "/Contents/MacOS/'")
end __Running

private function __WaitUntilEnded pApp
   repeat 100 times
      if __Running(pApp) is empty then
         return true
      end if
      wait 100 milliseconds
   end repeat
   return false
end __WaitUntilEnded

-- What the app was given since the last time
private function __Given
   local tFile, tGiven
   put sFolder & "/got" into tFile
   repeat 200 times
      if there is a file tFile then
         put textDecode(URL ("binfile:" & tFile), "UTF-8") into tGiven
         if the last char of tGiven is lf then
            delete file tFile
            -- (an accented letter may come as two characters, as AppleScript has it)
            return normalizeText(line 1 to -1 of tGiven, "NFC")
         end if
      end if
      wait 100 milliseconds
   end repeat
   return "nothing"
end __Given

-- (A command that says nothing, so that the result is empty after it)
private command __SayNothing
end __SayNothing

on TestOpenAndKillAnApp
   TestSkipIfNot "platform", "MacOS"
   local tApp, tLink, tBefore, tId
   put the openProcesses into tBefore
   put __MakeApp("Stays Open") into tApp
   open process tApp
   TestAssertIs "open: the result", the result, empty
   TestAssertIs "it runs", the number of words of __Running(tApp), 1
   TestAssert "it is in the list", tApp is among the lines of the openProcesses
   put the last line of the openProcessIds into tId
   TestAssert "its ID is one of the engine's own", tId is an integer and tId > 2^29

   open process tApp
   TestAssertIs "again: the result", the result, "process is already open"

   -- The same app by another name is in the list once
   put sFolder & "/Link.app" into tLink
   get shell("ln -s '" & tApp & "' '" & tLink & "'")
   open process tLink
   TestAssertIs "through a link: the result", the result, empty
   TestAssertIs "through a link: it runs once", the number of words of __Running(tApp), 1
   TestAssert "through a link: it is in the list by its first name", \
         tApp is among the lines of the openProcesses and tLink is not among the lines of the openProcesses
   TestAssertIs "through a link: the ID", the last line of the openProcessIds, tId

   -- (The engine is not told that an app has ended)
   kill process tApp
   TestAssertIs "kill: the result", the result, "process didn't die"
   TestAssert "the app has quit", __WaitUntilEnded(tApp)
   TestAssertIs "the list", the openProcesses, tBefore
end TestOpenAndKillAnApp

-- An app that had ended by itself is in the list until "kill process", which then does
-- nothing to another one of its name
on TestKillAnAppThatHasEnded
   TestSkipIfNot "platform", "MacOS"
   local tApp, tLink
   put __MakeApp("Ends Itself") into tApp
   open process tApp
   TestAssertIs "open: the result", the result, empty
   get shell("kill -9" && __Running(tApp))
   TestAssert "it has ended", __WaitUntilEnded(tApp)
   TestAssert "it is still in the list", tApp is among the lines of the openProcesses

   put sFolder & "/Another Name.app" into tLink
   get shell("ln -s '" & tApp & "' '" & tLink & "'")
   open process tLink
   TestAssertIs "open again: the result", the result, empty
   TestAssert "the second one is in the list too", tLink is among the lines of the openProcesses
   kill process tApp
   TestAssertIs "the first one is killed: the second one runs", the number of words of __Running(tApp), 1
   kill process tLink
   TestAssert "the second one is killed", __WaitUntilEnded(tApp)
end TestKillAnAppThatHasEnded

on TestOpenWhatIsNoApp
   TestSkipIfNot "platform", "MacOS"
   local tBefore, tError
   put the openProcesses into tBefore
   open process (sFolder & "/Missing.app")
   put the result into tError
   TestAssertIs "missing: words of the result", word 1 of tError && (word 2 of tError is an integer) && (word 2 of tError < 0), "error true true"

   create folder sFolder & "/Empty.app"
   open process (sFolder & "/Empty.app")
   TestAssertIs "an empty folder", the result, "error -10827"

   create folder sFolder & "/Text.app"
   create folder sFolder & "/Text.app/Contents"
   create folder sFolder & "/Text.app/Contents/MacOS"
   put "this is no program" & lf into URL ("binfile:" & sFolder & "/Text.app/Contents/MacOS/Text")
   get shell("chmod 755 '" & sFolder & "/Text.app/Contents/MacOS/Text'")
   open process (sFolder & "/Text.app")
   put the result into tError
   TestAssertIs "no program in it", word 1 of tError && (word 2 of tError is an integer) && (word 2 of tError < 0), "error true true"
   TestAssertIs "the list", the openProcesses, tBefore
end TestOpenWhatIsNoApp

on TestLaunchADocumentWithAnApp
   TestSkipIfNot "platform", "MacOS"
   local tApp, tDocument, tLink, tBefore
   put the openProcesses into tBefore
   put __MakeApp("Opens") into tApp
   put sFolder & "/caf" & numToCodepoint(0xE9) && "%20 #1?.txt" into tDocument
   put "x" into URL ("file:" & tDocument)
   __SayNothing
   launch tDocument with tApp
   TestAssertIs "the result", the result, empty
   TestAssertIs "the document", __Given(), tDocument

   put sFolder & "/link.txt" into tLink
   get shell("ln -s '" & tDocument & "' '" & tLink & "'")
   launch tLink with tApp
   TestAssertIs "through a link, the file it leads to", __Given(), tDocument

   __SayNothing
   launch (sFolder & "/missing.txt") with tApp
   TestAssertIs "a document that is not there", the result, "no such document"
   __SayNothing
   launch tDocument with (sFolder & "/Missing.app")
   TestAssertIs "an app that is not there", the result, "no such program"
   TestAssertIs "the list of processes", the openProcesses, tBefore
end TestLaunchADocumentWithAnApp

on TestLaunchADocument
   TestSkipIfNot "platform", "MacOS"
   __SayNothing
   launch document (sFolder & "/missing.txt")
   TestAssertIs "one that is not there", the result, "can't open file"
   -- (not written by the engine, which says of its files that they are text)
   get shell("echo x > '" & sFolder & "/document.oxt-unknown-kind'")
   __SayNothing
   launch document (sFolder & "/document.oxt-unknown-kind")
   TestAssertIs "one that no app opens", the result, "no association"
   __SayNothing
   launch document __MakeApp("Document")
   TestAssertIs "an app", the result, empty
end TestLaunchADocument

private function __TextIn pFile
   repeat 300 times
      if there is a file pFile and the last char of URL ("binfile:" & pFile) is lf then
         return normalizeText(textDecode(URL ("binfile:" & pFile), "UTF-8"), "NFC")
      end if
      wait 100 milliseconds
   end repeat
   return "nothing"
end __TextIn

private command __WriteScript pFile, pScript
   replace "'" with quote in pScript
   put textEncode(pScript, "UTF-8") into URL ("binfile:" & pFile)
end __WriteScript

-- The system tells another copy of this engine which documents to open, as it does when they
-- are opened in the Finder. That engine writes down what it learns of them, and opens the app
-- that it is in, which runs already.
on TestOpenDocumentsEvent
   TestSkipIfNot "platform", "MacOS"
   local tApp, tEngine, tFirst, tSecond, tEvent
   put specialFolderPath("engine") into tApp
   set the itemDelimiter to "/"
   if not (item -3 of tApp ends with ".app") then
      throw "SKIP the engine is not in an app"
   end if
   delete item -2 to -1 of tApp
   put sFolder & "/Engine.app" into tEngine
   get shell("cp -Rc '" & tApp & "' '" & tEngine & "' || cp -R '" & tApp & "' '" & tEngine & "'")

   __WriteScript sFolder & "/waits.livecodescript", "script 'WaitsForEvents'" & lf & \
         "on preOpenStack" & lf & \
         "   set the visible of me to false" & lf & \
         "   put 'ready' & lf into URL 'binfile:" & sFolder & "/ready'" & lf & \
         "end preOpenStack" & lf & \
         "on appleEvent pClass, pId" & lf & \
         "   if pId is 'odoc' then" & lf & \
         "      local tText" & lf & \
         "      request appleEvent class" & lf & \
         "      put it & space into tText" & lf & \
         "      request appleEvent id" & lf & \
         "      put it & return after tText" & lf & \
         "      request appleEvent data" & lf & \
         "      put it & return after tText" & lf & \
         "      local tReturnId" & lf & \
         "      request appleEvent returnID" & lf & \
         "      put it into tReturnId" & lf & \
         "      open process '" & tEngine & "'" & lf & \
         "      put 'opened:' && the result & return & (the openProcesses is '" & tEngine & "') & return after tText" & lf & \
         "      put (tReturnId is an integer) & return after tText" & lf & \
         "      put textEncode(tText, 'UTF-8') into URL 'binfile:" & sFolder & "/event'" & lf & \
         "   end if" & lf & \
         "   pass appleEvent" & lf & \
         "end appleEvent" & lf
   put sFolder & "/caf" & numToCodepoint(0xE9) && "%20 #1.livecodescript" into tFirst
   put sFolder & "/second.livecodescript" into tSecond
   __WriteScript tFirst, "script 'TheFirst'" & lf & "on preOpenStack" & lf & \
         "   set the visible of me to false" & lf & \
         "   put textEncode(the effective filename of me & lf, 'UTF-8') into URL 'binfile:" & sFolder & "/first'" & lf & \
         "end preOpenStack" & lf
   __WriteScript tSecond, "script 'TheSecond'" & lf & "on preOpenStack" & lf & \
         "   set the visible of me to false" & lf & \
         "   put textEncode(the effective filename of me & lf, 'UTF-8') into URL 'binfile:" & sFolder & "/second'" & lf & \
         "end preOpenStack" & lf

   get shell("open -n -g '" & tEngine & "' --args '" & sFolder & "/waits.livecodescript' 2>&1")
   TestAssertIs "the other engine runs", __TextIn(sFolder & "/ready"), "ready" & return
   get shell("open -g -a '" & tEngine & "' '" & tFirst & "' '" & tSecond & "' 2>&1")
   put __TextIn(sFolder & "/event") into tEvent
   TestAssertIs "the event and its data", line 1 to 3 of tEvent, "aevt odoc" & return & tFirst & return & tSecond
   TestAssertIs "the app that it is in, opened by itself", line 4 to 5 of tEvent, "opened: " & return & "true"
   -- (It was the letter that stands for the kind of number)
   TestAssertIs "the number of its answer is one", line 6 of tEvent, "true"
   TestAssertIs "the first document is open", __TextIn(sFolder & "/first"), tFirst & return
   TestAssertIs "the second document is open", __TextIn(sFolder & "/second"), tSecond & return
end TestOpenDocumentsEvent

on TestOtherLanguages
   TestSkipIfNot "platform", "MacOS"
   TestAssertIs "the languages", line 1 to 2 of the alternateLanguages, "applescript" & return & "javascript"

   do "1 + 1" as "AppleScript"
   TestAssertIs "AppleScript: a number", the result, "2"
   do "set x to 3" & return & "return {x, " & quote & "caf" & numToCodepoint(0xE9) & quote & "}" as "applescript"
   TestAssertIs "AppleScript: a list", the result, "{3, " & quote & "caf" & numToCodepoint(0xE9) & quote & "}"
   do "this is no script (" as "AppleScript"
   TestAssertIs "AppleScript: no script", the result, "compiler error"
   do "error " & quote & "no" & quote as "AppleScript"
   TestAssertIs "AppleScript: an error", the result, "execution error"

   do "1 + 1" as "JavaScript"
   TestAssertIs "JavaScript: a number", the result, "2"
   do "var x = 3;" & return & "[x, 'caf" & numToCodepoint(0xE9) & "']" as "javascript"
   TestAssertIs "JavaScript: a list", the result, "[3, " & quote & "caf" & numToCodepoint(0xE9) & quote & "]"
   do "this is no script (" as "JavaScript"
   TestAssertIs "JavaScript: no script", the result, "compiler error"
   do "throw new Error('no')" as "JavaScript"
   TestAssertIs "JavaScript: an error", the result, "execution error"
end TestOtherLanguages
