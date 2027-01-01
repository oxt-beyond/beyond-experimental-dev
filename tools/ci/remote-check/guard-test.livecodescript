script "ServerOnlyGuardTest"
-- Beyond Remote: the Standalone Builder's guard against building a
-- server's script into a standalone (oxtSBServerOnlyScripts of
-- ide-support/revsaveasstandalone.livecodescript), with the builder's
-- script as it is (tools/ci/remote_check.py runs this with a standalone
-- engine and -ui). REMOTE_CHECK_REPO is the checkout, REMOTE_CHECK_KIT a
-- kit laid out by remote_kit.py make, REMOTE_CHECK_WORK an empty folder.
-- The builder's handlers that the IDE's other libraries have are stood
-- in for by the ones at the end, in the back of the message path.

local sSettingsFiles

on startup
   local tError
   try
      insert the script of me into back
      loadBuilder
      runChecks
   catch tError
      replace return with " / " in tError
      emit "FAIL guard run:" && tError
   end try
   emit "DONE"
   emit "NOTE guard: quitting"
   quit 0
end startup

-- The builder's script, as the script of a stack in use. (Its file
-- begins with a byte order mark, which the IDE's own loading takes off.)
command loadBuilder
   local tScript
   put textDecode(url ("binfile:" & $REMOTE_CHECK_REPO & "/ide-support/revsaveasstandalone.livecodescript"), "UTF-8") into tScript
   if codepointToNum(char 1 of tScript) is 65279 then delete char 1 of tScript
   if not (line 1 of tScript begins with "script ") then throw "the builder's file does not begin as a script-only stack"
   delete line 1 of tScript
   create invisible stack "GuardBuilder"
   set the script of stack "GuardBuilder" to tScript
   if the result is not empty then throw "the builder's script does not compile:" && the result
   start using stack "GuardBuilder"
end loadBuilder

command emit pLine
   write pLine & return to stdout
end emit

command check pName, pOk, pWhy
   if pOk is true then
      emit "PASS" && pName
   else
      replace return with " / " in pWhy
      emit "FAIL" && pName & ":" && pWhy
   end if
end check

function theMark
   return "-- beyond-remote:" && "server-only"
end theMark

command writeFile pFile, pText
   put pText into url ("binfile:" & pFile)
end writeFile

command runChecks
   local tWork, tKit, tFound, tMain, tSaid

   put $REMOTE_CHECK_WORK into tWork
   put $REMOTE_CHECK_KIT into tKit
   create folder (tWork & "/assets")
   create folder (tWork & "/assets/deep")
   create folder (tWork & "/back")
   create folder (tWork & "/back/inner")
   writeFile tWork & "/assets/notes.txt", "pictures and sounds"
   writeFile tWork & "/assets/deep/helper.livecodescript", "script " & quote & "Helper" & quote & return & "on help" & return & "end help" & return
   -- the words in a sentence, in a string and with more on the line: not a mark
   writeFile tWork & "/assets/about.livecodescript", "script " & quote & "About" & quote & return & \
         "-- see the line " & theMark() & " in the manual" & return & \
         "constant kMark = " & quote & theMark() & quote & return & \
         theMark() && "or not" & return
   writeFile tWork & "/back/inner/rules.livecodescript", "script " & quote & "Rules" & quote & return & theMark() & return & "function price" & return & "return 1" & return & "end price" & return
   writeFile tWork & "/back/page.lc", "<?lc" & return & "  " & theMark() & "  " & numToChar(13) & return & "?>"
   writeFile tWork & "/back/picture.png", theMark() & return

   create invisible stack "GuardMain"
   set the script of stack "GuardMain" to "on mouseUp" & return & "   beep" & return & "end mouseUp"
   create invisible stack "GuardSub"
   set the mainStack of stack "GuardSub" to "GuardMain"
   put tWork & "/guard-main.livecode" into tMain
   save stack "GuardMain" as tMain

   -- nothing marked: nothing found, whatever is listed
   set the stackFiles of stack "GuardMain" to "Helper,assets/deep/helper.livecodescript" & return & "Gone,no/such/file.livecodescript"
   put oxtSBServerOnlyScripts("GuardMain", "assets/*" & return & "assets/about.livecodescript" & return & "!revxml" & return & "no-such-folder") into tFound
   check "guard a stack with no marked script builds as before", tFound is empty, tFound
   check "guard the mark in a sentence or a string marks nothing", \
         oxtSBServerOnlyScripts("GuardMain", tWork & "/assets/about.livecodescript") is empty, "found"
   check "guard no settings at all", oxtSBServerOnlyScripts("GuardMain", empty) is empty, "found"

   -- a file in the Copy Files, by each way to list one
   put oxtSBServerOnlyScripts("GuardMain", "back/inner/rules.livecodescript") into tFound
   check "guard a marked file in Copy Files", tFound is (tWork & "/back/inner/rules.livecodescript"), tFound
   put oxtSBServerOnlyScripts("GuardMain", tWork & "/back/inner/rules.livecodescript") into tFound
   check "guard a marked file by its full path", tFound is (tWork & "/back/inner/rules.livecodescript"), tFound
   put oxtSBServerOnlyScripts("GuardMain", "assets" & return & "back") into tFound
   check "guard marked files in a folder of Copy Files, however deep", \
         the number of lines of tFound is 2 and (tWork & "/back/inner/rules.livecodescript") is among the lines of tFound \
         and (tWork & "/back/page.lc") is among the lines of tFound, tFound
   put oxtSBServerOnlyScripts("GuardMain", "back/*") into tFound
   check "guard the same with folder/*", the number of lines of tFound is 2, tFound
   check "guard a picture is not read", not (tFound contains "picture.png"), tFound

   -- however a file's lines end and wherever the mark's line is
   local tCase, tCases, tName
   create folder (tWork & "/ends")
   put "script " & quote & "E" & quote into tName
   put tName & numToChar(13) & numToChar(10) & theMark() & numToChar(13) & numToChar(10) & "on x" into tCases["crlf.livecodescript"]
   put tName & numToChar(13) & theMark() & numToChar(13) & "on x" into tCases["cr.livecodescript"]
   put theMark() & return & tName into tCases["first-line.lc"]
   put tName & return & theMark() into tCases["last-line-no-end.livecodescript"]
   put tName & return & tab & " " & theMark() & " " & tab & return into tCases["indented.livecodescript"]
   put numToByte(239) & numToByte(187) & numToByte(191) & theMark() & return & tName into tCases["bom.txt"]
   put tName & return & theMark() & return into tCases["UPPER.LIVECODESCRIPT"]
   put tName & return & theMark() & return & "-- " & textEncode("pre" & numToCodepoint(231) & "o " & numToCodepoint(20385), "UTF-8") into tCases["with accents " & numToCodepoint(233) & ".livecodescript"]
   repeat for each key tCase in tCases
      writeFile tWork & "/ends/" & tCase, tCases[tCase]
      -- (where the system's locale gives the engine no way to name a
      -- file with such a letter, there is no such file to find)
      if there is no file (tWork & "/ends/" & tCase) and tCase begins with "with accents" then next repeat
      put oxtSBServerOnlyScripts("GuardMain", "ends/" & tCase) into tFound
      check "guard marked:" && tCase, tFound is (tWork & "/ends/" & tCase), tFound
      delete file (tWork & "/ends/" & tCase)
   end repeat
   put empty into tCases
   put tName & return & "--beyond-remote: server-only" & return into tCases["no-space.livecodescript"]
   put tName & return & toUpper(theMark()) & return into tCases["other-case.livecodescript"]
   put tName & return & theMark() & "s" & return into tCases["longer-word.livecodescript"]
   put tName & return & "x" && theMark() & return into tCases["after-code.livecodescript"]
   put tName & return & theMark() & return into tCases["not-a-script.jpg"]
   put textEncode(tName & return & theMark() & return, "UTF-16") into tCases["utf16.livecodescript"]
   repeat for each key tCase in tCases
      writeFile tWork & "/ends/" & tCase, tCases[tCase]
      put oxtSBServerOnlyScripts("GuardMain", "ends/" & tCase) into tFound
      check "guard not marked:" && tCase, tFound is empty, tFound
      delete file (tWork & "/ends/" & tCase)
   end repeat
   -- the first line of the script of a card or a control, in a saved
   -- stack file: no line end is before it, but the script's length
   -- (found by hand on 2026-12-11: such a stack was built)
   local tFormat, tWhere, tSaved
   create invisible stack "GuardFirst"
   set the defaultStack to "GuardFirst"
   create button "b"
   repeat for each item tFormat in "8.1,7.0,5.5,2.7"
      repeat for each item tWhere in "button,card,indented,long,accents"
         set the script of button "b" of stack "GuardFirst" to empty
         set the script of card 1 of stack "GuardFirst" to empty
         switch tWhere
            case "button"
               set the script of button "b" of stack "GuardFirst" to theMark() & return & "on mouseUp" & return & "end mouseUp"
               break
            case "card"
               set the script of card 1 of stack "GuardFirst" to theMark()
               break
            case "indented"
               set the script of card 1 of stack "GuardFirst" to tab & "  " & theMark() & "  " & return & "-- more"
               break
            case "long"
               -- (longer than two bytes count)
               local tLong
               put theMark() & return into tLong
               repeat 3000
                  put "-- a line of a long script, one of three thousand" & return after tLong
               end repeat
               set the script of button "b" of stack "GuardFirst" to tLong
               break
            case "accents"
               set the script of button "b" of stack "GuardFirst" to theMark() & return & "-- pre" & numToCodepoint(231) & "o"
               break
         end switch
         put tWork & "/first-" & tWhere & "-" & tFormat & ".livecode" into tSaved
         save stack "GuardFirst" as tSaved with format tFormat
         put oxtSBServerOnlyScripts("GuardFirst", empty) into tFound
         check "guard marked on the first line of a script in a stack file:" && tWhere & ", format" && tFormat, tFound is tSaved, tFound
      end repeat
      -- and words before it on that first line still mark nothing
      set the script of card 1 of stack "GuardFirst" to empty
      set the script of button "b" of stack "GuardFirst" to "x" && theMark() & return & "-- see" && theMark() && "above"
      put tWork & "/first-not-" & tFormat & ".livecode" into tSaved
      save stack "GuardFirst" as tSaved with format tFormat
      put oxtSBServerOnlyScripts("GuardFirst", empty) into tFound
      check "guard not marked: words before it on a script's first line, format" && tFormat, tFound is empty, tFound
   end repeat
   set the defaultStack to "GuardMain"
   delete stack "GuardFirst"

   -- the in-memory look agrees with the look through a file
   set the script of stack "GuardSub" to toUpper(theMark()) & return & "-- x" && theMark()
   check "guard not marked in memory: another case, after other words", oxtSBServerOnlyScripts("GuardMain", empty) is empty, "found"
   set the script of stack "GuardSub" to empty

   -- 32 MB is read, more is not (said in the builder's comment)
   local tBig
   put tName & return & theMark() & return into tBig
   put tBig into tCase
   repeat until the number of bytes of tBig >= 33554432 - 4096
      if the number of bytes of tBig < 1048576 then
         put "-- padding padding padding padding padding padding padding" & return after tBig
      else
         put byte 1 to 1048576 of tBig after tBig
         if the number of bytes of tBig > 33554432 - 4096 then put byte 1 to 33554432 - 4096 of tBig into tBig
      end if
   end repeat
   writeFile tWork & "/ends/big.txt", tBig & return & theMark() & return
   check "guard a mark at the end of a file just under 32 MB", \
         oxtSBServerOnlyScripts("GuardMain", "ends/big.txt") is (tWork & "/ends/big.txt"), "not found"
   writeFile tWork & "/ends/big.txt", tBig & tBig
   check "guard a file over 32 MB is not read", oxtSBServerOnlyScripts("GuardMain", "ends/big.txt") is empty, "found"
   delete file (tWork & "/ends/big.txt")
   put empty into tBig

   -- a control's script with letters outside ASCII, in a saved stack file
   set the defaultStack to "GuardMain"
   create button "accented"
   set the script of button "accented" of stack "GuardMain" to "-- " & numToCodepoint(233) & numToCodepoint(20385) & return & theMark() & return & "on mouseUp" & return & "end mouseUp"
   save stack "GuardMain"
   check "guard a marked control script with letters outside ASCII, saved", oxtSBServerOnlyScripts("GuardMain", empty) is tMain, "not found"
   delete button "accented" of stack "GuardMain"
   save stack "GuardMain"

   -- a stack file
   set the stackFiles of stack "GuardMain" to "Rules,back/inner/rules.livecodescript"
   put oxtSBServerOnlyScripts("GuardMain", empty) into tFound
   check "guard a marked script among the stackFiles", tFound is (tWork & "/back/inner/rules.livecodescript"), tFound
   set the stackFiles of stack "GuardMain" to empty

   -- the stack's own scripts
   set the script of stack "GuardSub" to theMark() & return & "on mouseUp" & return & "end mouseUp"
   put oxtSBServerOnlyScripts("GuardMain", empty) into tFound
   check "guard a marked substack", tFound is ("the script of stack" && quote & "GuardSub" & quote), tFound
   set the script of stack "GuardSub" to empty
   set the script of stack "GuardMain" to "on mouseUp" & return & "end mouseUp" & return & "   " & theMark()
   put oxtSBServerOnlyScripts("GuardMain", empty) into tFound
   check "guard a marked stack script", tFound is ("the script of stack" && quote & "GuardMain" & quote), tFound
   set the script of stack "GuardMain" to "on mouseUp" & return & "   beep" & return & "end mouseUp"

   -- a control's script, in the stack's file as it was saved
   set the defaultStack to "GuardMain"
   create button "priced"
   set the script of button "priced" of stack "GuardMain" to "on mouseUp" & return & theMark() & return & "end mouseUp"
   put oxtSBServerOnlyScripts("GuardMain", empty) into tFound
   check "guard an unsaved control script is not seen (said in the builder's comment)", tFound is empty, tFound
   save stack "GuardMain"
   put oxtSBServerOnlyScripts("GuardMain", empty) into tFound
   check "guard a marked control script in the saved stack file", tFound is tMain, tFound
   delete button "priced" of stack "GuardMain"
   save stack "GuardMain"
   check "guard and gone when the control is", oxtSBServerOnlyScripts("GuardMain", empty) is empty, "found"

   -- the builder says so and builds nothing
   put "back" into sSettingsFiles
   revSaveAsStandalone "GuardMain", tWork & "/out"
   put the result into tSaid
   check "guard the builder refuses the build", tSaid begins with "This standalone was not built" \
         and tSaid contains (tWork & "/back/inner/rules.livecodescript") and tSaid contains theMark(), tSaid
   check "guard and builds nothing", there is no folder (tWork & "/out"), "there is a folder"
   check "guard and leaves the stack as it was", the script of stack "GuardMain" contains "beep" \
         and the effective filename of stack "GuardMain" is tMain and the stackFiles of stack "GuardMain" is empty, \
         the effective filename of stack "GuardMain"

   -- the kit: the sample's application script is marked, and nothing a
   -- user is given is
   set the stackFiles of stack "GuardMain" to empty
   put oxtSBServerOnlyScripts("GuardMain", tKit & "/private") into tFound
   check "guard the sample's application script is marked", tFound is (tKit & "/private/quote-app.livecodescript"), tFound
   check "guard nothing of the kit's client folder is marked", oxtSBServerOnlyScripts("GuardMain", tKit & "/client") is empty, "found"
   -- (in steps, each said before it is taken: on an Intel Mac the IDE's
   -- engine ended here on signal 11, twice of twice, and its last words
   -- were the check before this one)
   local tBuilder
   put $REMOTE_CHECK_REPO & "/ide-support/revsaveasstandalone.livecodescript" into tBuilder
   emit "NOTE guard the builder's own script:" && tBuilder
   emit "NOTE guard the builder's own script: there is a file" && (there is a file tBuilder)
   put oxtSBServerOnlyScripts("GuardMain", tBuilder) into tFound
   emit "NOTE guard the builder's own script: looked through"
   check "guard the builder's own script is not marked", tFound is empty, tFound
   emit "NOTE guard: the checks are done"
end runChecks

----------------------------------------------------------------------
-- In place of the IDE's libraries, for revSaveAsStandalone up to the guard

function oxtSBGetSettings pStack
   local tSettings
   put "Guard" into tSettings["name"]
   put true into tSettings["Linux x64"]
   put sSettingsFiles into tSettings["files"]
   return tSettings
end oxtSBGetSettings

function oxtSBNoPlatforms pSettings
   return false
end oxtSBNoPlatforms

function oxtSBSuppressDialogs
   return true
end oxtSBSuppressDialogs
