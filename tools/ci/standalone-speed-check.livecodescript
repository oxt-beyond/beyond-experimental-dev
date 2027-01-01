script "oxt_standalone_speed"
-- How long the IDE's standalone builder takes, step by step, run inside
-- the real IDE by tools/ci/standalone_speed_check.py (through
-- tools/ci/ui_tour.py --script, which names this file on the command
-- line: the engine opens it once the IDE has started).
--
-- A build for Mac Intel, Windows and Linux 64 at once took a very long
-- time on an Intel Mac with macOS 12 (openxtalk.org, Richmond,
-- 2026-11-29). This builds, with the builder's progress window on as a
-- person has it, a one-button stack for every one of those targets the
-- IDE has an engine for (64-bit Intel Mac, 64-bit Windows, 64-bit Linux):
--
--   plain    the stack alone ("Search for required inclusions")
--   scripts  the same with kScriptedButtons buttons, each with a script,
--            whose search for inclusions ("Auto detecting library
--            inclusions...") looks at every script
--   browser  with revBrowser ("Browser (CEF)"), whose CEF files the
--            builder copies into each Windows and Linux standalone
--
-- and writes, for the Python side to check and report:
--
--   TARGETS <targets>
--   CASE <case> start | end <ms> | error <what>
--   PROGRESS <case> <ms since the build began> <step>
--   FILES <case> <files in the build folder> <bytes>
--   STEP <case> ok | FAILED <why>
--   DONE
--
-- and "CASE <case> start" and "CASE <case> end" lines into the file
-- $OXT_SPEED_SHELL_LOG, between which the commands the build runs on
-- macOS and Linux (chmod, chown, readlink, codesign, ...) write their
-- names there (the Python side puts a folder of stand-ins for them first
-- in PATH). It only builds: nothing is run.

local sStarted, sLog, sShellLog, sCase, sCaseStart, sDir

-- (the buttons of the "scripts" case, and the lines of each one's script)
constant kScriptedButtons = 200
constant kScriptLines = 40

on openStack
   if sStarted is not true and $OXT_TOUR_LOG is not empty then
      put true into sStarted
      put $OXT_TOUR_LOG into sLog
      put $OXT_SPEED_SHELL_LOG into sShellLog
      hide stack "oxt_standalone_speed"
      send "spWhenStarted 0" to me in 1 second
   end if
   pass openStack
end openStack

-- as the tour: until the IDE has finished starting
on spWhenStarted pTries
   local tLaunching
   put false into tLaunching
   if there is a stack "Home" then put the cREVLaunching of stack "Home" into tLaunching
   if tLaunching is true and pTries < 120 then
      send "spWhenStarted" && pTries + 1 to me in 500 milliseconds
   else
      send "spRun" to me in 2 seconds
   end if
end spWhenStarted

command spRecord pLine
   put textEncode(pLine & lf, "UTF-8") after URL ("binfile:" & sLog)
end spRecord

command spShellMark pLine
   if sShellLog is not empty then
      put textEncode(pLine & lf, "UTF-8") after URL ("binfile:" & sShellLog)
   end if
end spShellMark

-- The builder's progress steps (oxtStandaloneProgress sends them to the
-- Standalone Settings stack when its dialogs are on), as they come
on oxtUpdateStandaloneProgress pMessage
   if sCase is not empty then
      spRecord "PROGRESS" && sCase && the milliseconds - sCaseStart && pMessage
   end if
   pass oxtUpdateStandaloneProgress
end oxtUpdateStandaloneProgress

on spRun
   local tError, tTargets, tCase
   spRecord "STARTED"
   spRecord "INFO platform" && the platform && the systemVersion && the processor
   spRecord "INFO version" && the version && the buildNumber
   put specialFolderPath("temporary") & "/oxt-standalone-speed-" & the milliseconds into sDir
   create folder sDir
   try
      put spTargets() into tTargets
      spRecord "TARGETS" && tTargets
      if tTargets is empty then throw "the IDE has an engine for none of the targets"
      insert the script of me into front
      repeat for each item tCase in "plain,scripts,browser"
         try
            spBuild tCase, tTargets
            spRecord "STEP" && tCase && "ok"
         catch tError
            spRecord "STEP" && tCase && "FAILED" && spJoin(tError)
         end try
      end repeat
   catch tError
      spRecord "STEP setup FAILED" && spJoin(tError)
   end try
   remove the script of me from front
   spRecord "DONE"
end spRun

-- The targets of Richmond's build that this IDE has an engine for
function spTargets
   local tTarget, tTargets
   repeat for each item tTarget in "MacOSX x86-64,Windows x86-64,Linux x64"
      if there is a file oxtSBEnginePath(tTarget) or there is a folder oxtSBEnginePath(tTarget) then
         put tTarget & comma after tTargets
      end if
   end repeat
   delete the last char of tTargets
   return tTargets
end spTargets

command spBuild pCase, pTargets
   global gREVStackStatus
   local tStack, tFile, tOut, tSet, tTarget, tResult, tWarnings, tCount, tBytes
   put "Speed" & toUpper(char 1 of pCase) & char 2 to -1 of pCase into tStack
   put sDir & slash & tStack & ".oxtstack" into tFile
   put sDir & slash & pCase into tOut
   create folder tOut
   create stack tStack
   set the defaultStack to tStack
   create button "Go"
   if pCase is "scripts" then spAddScriptedButtons
   put tStack into tSet["name"]
   repeat for each item tTarget in oxtSBDesktopTargets()
      put tTarget is among the items of pTargets into tSet[tTarget]
   end repeat
   if pCase is "browser" then
      put "select" into tSet["inclusions"]
      put "Browser (CEF)" into tSet["scriptLibraries"]
   else
      put "search" into tSet["inclusions"]
   end if
   -- (the folder it is built in, as the builder keeps it: one it is not
   -- would mark the stack edited, and the build would ask to save it)
   put tOut into tSet["defaultBuildFolder"]
   set the customProperties["cRevStandaloneSettings"] of stack tStack to tSet
   save stack tStack as tFile
   -- (saved: the IDE's mark of an edited stack, which a script's save
   -- does not take off, would have the build ask to save it)
   delete variable gREVStackStatus[tStack]

   put pCase into sCase
   spShellMark "CASE" && pCase && "start"
   put the milliseconds into sCaseStart
   spRecord "CASE" && pCase && "start"
   -- the builder's dialogs on, as a person has them, with its success
   -- message left out (pSuppressSuccessMsg)
   dispatch "oxtSetTestEnvironment" to stack "Home" with false
   try
      dispatch "revSaveAsStandalone" to stack "revSaveAsStandalone" with tStack, tOut, false, true
      put the result into tResult
   finally
      dispatch "oxtSetTestEnvironment" to stack "Home" with true
   end try
   spRecord "CASE" && pCase && "end" && the milliseconds - sCaseStart
   spShellMark "CASE" && pCase && "end"
   put empty into sCase
   put oxtStandaloneGetWarnings() into tWarnings
   if there is a stack "revBuildResults" then close stack "revBuildResults"
   if there is a stack "revStandaloneProgress" then close stack "revStandaloneProgress"

   spCountFiles tOut, tCount, tBytes
   spRecord "FILES" && pCase && tCount && tBytes
   if tStack is among the lines of the openStacks then close stack tStack
   if tResult is not empty then throw "the build said" && quote & spJoin(tResult) & quote
   if tWarnings is not empty then spRecord "INFO warnings" && pCase & ":" && spJoin(tWarnings)
   if tCount is 0 then throw "the build wrote nothing into" && tOut
end spBuild

-- kScriptedButtons buttons on the default stack, each with a script of
-- kScriptLines lines that names no library, widget or dialog
command spAddScriptedButtons
   local tScript
   repeat kScriptLines div 3
      put "on mouseUp" & return & "   put the long id of me into tTarget" & return & "end mouseUp" & return after tScript
   end repeat
   repeat kScriptedButtons
      create button
      set the script of it to tScript
   end repeat
end spAddScriptedButtons

-- The files under pFolder and their bytes, not into packages' symbolic
-- links
command spCountFiles pFolder, @rCount, @rBytes
   local tLine, tFolder
   if rCount is empty then put 0 into rCount
   if rBytes is empty then put 0 into rBytes
   repeat for each line tLine in files(pFolder, "detailed")
      add 1 to rCount
      set the itemDelimiter to comma
      add item 2 of tLine to rBytes
   end repeat
   repeat for each line tFolder in folders(pFolder)
      if tFolder is among the items of ".,.." then next repeat
      spCountFiles pFolder & slash & tFolder, rCount, rBytes
   end repeat
end spCountFiles

function spJoin pText
   replace return with " | " in pText
   return pText
end spJoin
