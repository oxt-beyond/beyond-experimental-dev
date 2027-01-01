script "TestMcpBridgeTools"
-- OXT-Beyond: tests of the OXT side of the xTalk MCP Bridge
-- (ide/Extensions/org.openxtalk.plugin.mcpbridge/mcpbridge-tools.livecodescript),
-- loaded with the xTalk Assistant's core and build library as the plugin
-- loads them, with a stand-in for the IDE handlers they tell and for the
-- plugin's main stack, which asks the user: that the server listens on
-- 127.0.0.1, writes its port and token and deletes them when it stops,
-- that a request without the token is refused, that the tools read, build,
-- run and undo through the requests the MCP server sends, that code runs
-- only when the user says yes (every run), that a long script is read in
-- parts and edited by handler or by lines, and that a real socket gets its
-- answer. And the web IDE's link (mcbLinkStart): the same tools without a
-- socket or token, never on with the server, asking before a run, and a
-- yes given after its connection was lost doing nothing. And the user's
-- choice not to be asked (mcbSetUnasked): off until set, runs and saves
-- going ahead and noted in a log once set, undoing the user's own changes
-- still asked about, and off again when the bridge stops. And end to end,
-- where Node is installed: the real MCP server (mcp/server.js) against
-- this side over its socket, as Claude's app talks to it. And what long
-- work away from the desk needs: the file that names this IDE's own
-- server.js, a call that came too late doing nothing, a script set from a
-- file (asked about, compiled as the engine does, undone), waiting for a
-- property with no code run, the engine's sounds off and back, and the
-- restart (asked about, with the script that starts the IDE again run
-- here by the system's own shell).

constant kTools = "org.openxtalk.plugin.mcpbridge-tools"
constant kUserStack = "mcbTestUserStack"

local sInfoFile, sReply
-- The copies close_stack kept of the stacks this test's calls closed (their
-- paths, one per line): TestTeardown removes them
local sClosedCopies
-- What close_stack answered while a script of the stack was running
local sCloseReply

on TestSetup
   local tFolder, tStub, tName
   -- Every test talks to the bridge's server
   TestSkipIfNot "sockets"
   -- which, off Windows, makes its token's file the user's alone with
   -- chmod, through a shell (mcbOwnerOnly): an Android app has none, and
   -- the bridge is the IDE's, which does not run there
   TestSkipIfNot "shell"
   put TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.mcpbridge" into tFolder
   start using stack (tFolder & "/mcpbridge-tools.livecodescript")
   -- The IDE's handlers the assistant's build library calls, and the
   -- plugin's two functions the bridge asks: mcbConfirm answers as
   -- mcbTestSetAnswer says, and records what it was asked
   put "local sAnswer, sAsked, sAskedDetails, sDeleteDuringAsk" & return & \
         "on mcbTestDeleteDuringAsk pObject" & return & "put pObject into sDeleteDuringAsk" & return & "end mcbTestDeleteDuringAsk" & return & \
         "on ideMessageSend pMessage, pTarget" & return & "global gMcbTestToldIDE" & return & "put pMessage && pTarget & return after gMcbTestToldIDE" & return & "end ideMessageSend" & return & "function mcbTestToldIDE" & return & "global gMcbTestToldIDE" & return & "return gMcbTestToldIDE" & return & "end mcbTestToldIDE" & return & \
         "on revIDESetEdited pStack" & return & "end revIDESetEdited" & return & \
         "function revIDEGetPreference pName" & return & "global gMcbTestPreferences" & return & "return gMcbTestPreferences[pName]" & return & "end revIDEGetPreference" & return & \
         "on mcbTestSetAnswer pAnswer" & return & "put pAnswer into sAnswer" & return & "end mcbTestSetAnswer" & return & \
         "function mcbConfirm pTitle, pDetail, pYes" & return & "put pTitle & return after sAsked" & return & \
         "put pDetail & return after sAskedDetails" & return & \
         "global gMcbTestDuringAsk, gMcbTestDuringReply" & return & \
         "repeat for each line tLine in gMcbTestDuringAsk" & return & "put mcbHandleLine(tLine) & return after gMcbTestDuringReply" & return & "end repeat" & return & \
         "global gMcbTestGoDuringAsk" & return & "if gMcbTestGoDuringAsk is not empty then" & return & "go stack gMcbTestGoDuringAsk" & return & "end if" & return & \
         "if sDeleteDuringAsk is not empty then" & return & "delete sDeleteDuringAsk" & return & "put empty into sDeleteDuringAsk" & return & "end if" & return & \
         "if sAnswer is " & quote & "lose" & quote & " then" & return & "mcbLinkLost" & return & "return true" & return & "end if" & return & \
         "if sAnswer is " & quote & "slow" & quote & " then" & return & "wait 1500 milliseconds with messages" & return & "return true" & return & "end if" & return & \
         "return sAnswer" & return & "end mcbConfirm" & return & \
         "on mcbTooLate" & return & "put " & quote & "too late" & quote & " & return after sAsked" & return & "end mcbTooLate" & return & \
         "function mcbRestartCommand" & return & "global gMcbTestRestart" & return & "return gMcbTestRestart" & return & "end mcbRestartCommand" & return & \
         "on mcbQuitForRestart" & return & "put " & quote & "quit for restart" & quote & " & return after sAsked" & return & "end mcbQuitForRestart" & return & \
         "function mcbEditorStack" & return & "global gMcbTestEditorStack" & return & "return gMcbTestEditorStack" & return & "end mcbEditorStack" & return & \
         "function mcbTestAsked" & return & "return sAsked" & return & "end mcbTestAsked" & return & \
         "function revIDEStackIsEdited pName" & return & "global gMcbTestEdited" & return & \
         "if gMcbTestEdited is empty then throw " & quote & "no IDE here" & quote & return & \
         "return pName is among the lines of gMcbTestEdited" & return & "end revIDEStackIsEdited" & return & \
         "function mcbTestAskedDetails" & return & "return sAskedDetails" & return & "end mcbTestAskedDetails" & return & \
         "on revIDEImportHyperCardStack pFile" & return & "lock messages" & return & "import stack from file pFile" & return & "unlock messages" & return & \
         "end revIDEImportHyperCardStack" & return & \
         "on revIDEImportHyperCardFromDiskImage pImage, pPath" & return & "local tFolder" & return & \
         "put the temporary folder & " & quote & "/mcbtest-hc-" & quote & " & the milliseconds into tFolder" & return & "create folder tFolder" & return & \
         "revIDEImportHyperCardStack revHyperCardImageExtract(pImage, pPath, tFolder)" & return & "end revIDEImportHyperCardFromDiskImage" & return & \
         "function revHyperCardImportSummary pStack, pLog" & return & "return " & quote & "The summary of " & quote & " & the short name of pStack" & return & \
         "end revHyperCardImportSummary" & return into tStub
   create invisible stack "mcbTestIDE"
   set the script of stack "mcbTestIDE" to tStub
   start using stack "mcbTestIDE"
   -- The test runner's stacks and this stand-in are not the user's, as
   -- the IDE's own stacks are not
   repeat for each line tName in the mainStacks
      if there is a stack tName then
         set the _ideoverride of stack tName to true
      end if
   end repeat
   -- A folder of this test's own, which TestTeardown removes: the engine's
   -- process id is in its name, since tests run several at a time, each in
   -- an engine of its own, and two may begin in the same millisecond
   put specialFolderPath("temporary") & "/mcbtest-" & the milliseconds & "-" & the processID & "/mcp-bridge.json" into sInfoFile
   put empty into sClosedCopies
end TestSetup

on TestTeardown
   local tFile
   if the long id of stack kTools is among the lines of TestStacksInUse() then
      mcbServerStop
      mcbLinkStop
   end if
   -- What this test made in the temporary folder, and nothing of a test
   -- that runs at the same time: the folder of the bridge's file (the file
   -- that names the server, and the log of what ran unasked, stay in it
   -- when the bridge stops), and the copies close_stack kept of the stacks
   -- this test's own calls closed (TestCall)
   set the itemDelimiter to slash
   TestRemoveTree item 1 to -2 of sInfoFile
   repeat for each line tFile in sClosedCopies
      if tFile begins with (specialFolderPath("temporary") & "/oxt-mcp-closed-") and there is a file tFile then
         delete file tFile
      end if
   end repeat
   put empty into sClosedCopies
end TestTeardown

private function TestStacksInUse
   local tList, tName
   repeat for each line tName in the stacksInUse
      if there is a stack tName then
         put the long id of stack tName & return after tList
      end if
   end repeat
   return tList
end TestStacksInUse

private command TestStart
   local tPort
   put mcbServerStart(TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.xtalkassistant", \
         the long id of stack "mcbTestIDE", sInfoFile) into tPort
end TestStart

private function TestToken
   local tInfo
   put xtaJsonParse(textDecode(url ("binfile:" & sInfoFile), "UTF-8")) into tInfo
   return xtaJsonText(xtaJsonMember(tInfo, "token"))
end TestToken

-- A call as the MCP server sends it, answered: the parsed answer
private function TestCall pTool, pArgumentsJson
   local tLine, tReply, tCopy
   if pArgumentsJson is empty then
      put "{}" into pArgumentsJson
   end if
   replace "`" with quote in pArgumentsJson
   put "{" & quote & "id" & quote & ":7," & quote & "token" & quote & ":" & quote & TestToken() & quote & "," & \
         quote & "method" & quote & ":" & quote & "call" & quote & "," & quote & "tool" & quote & ":" & quote & pTool & quote & "," & \
         quote & "arguments" & quote & ":" & pArgumentsJson & "}" into tLine
   put xtaJsonParse(mcbHandleLine(tLine)) into tReply
   -- (the copy close_stack keeps of a stack it closed, for TestTeardown)
   if pTool is "close_stack" and matchText(xtaJsonText(xtaJsonMember(tReply, "text")), "A copy is in (.+\.oxtstack), in case", tCopy) then
      put tCopy & return after sClosedCopies
   end if
   return tReply
end TestCall

private function TestText pReply
   return xtaJsonText(xtaJsonMember(pReply, "text"))
end TestText

private function TestIsError pReply
   return xtaJsonText(xtaJsonMember(pReply, "isError")) is "true"
end TestIsError

private function TestUserStack
   local tStack
   create stack kUserStack
   put the long id of stack kUserStack into tStack
   set the rect of tStack to "100,100,500,400"
   set the name of card 1 of tStack to "Main"
   create button "Go" in card 1 of tStack
   go stack kUserStack
   return tStack
end TestUserStack

--------------------------------------------------------------------------------

on TestServerWritesAndDeletesItsFile
   local tInfo, tPort
   TestStart
   put mcbServerPort() into tPort
   TestAssert "it listens on a port", tPort is an integer and tPort > 0
   TestAssert "it wrote its file", there is a file sInfoFile
   put xtaJsonParse(textDecode(url ("binfile:" & sInfoFile), "UTF-8")) into tInfo
   TestAssert "the file has the port", xtaJsonText(xtaJsonMember(tInfo, "port")) is tPort
   TestAssert "the file has a token of 32 hex digits", \
         matchText(xtaJsonText(xtaJsonMember(tInfo, "token")), "^[0-9a-f]{32}$")
   TestAssert "the file has the protocol", xtaJsonText(xtaJsonMember(tInfo, "protocol")) is 1
   mcbServerStop
   TestAssert "stopping deletes the file", there is not a file sInfoFile
   TestAssert "stopping forgets the port", mcbServerPort() is empty
end TestServerWritesAndDeletesItsFile

on TestRefusesARequestWithoutTheToken
   local tReply
   TestStart
   put xtaJsonParse(mcbHandleLine("{" & quote & "id" & quote & ":1," & quote & "method" & quote & ":" & quote & "hello" & quote & "}")) into tReply
   TestAssert "no token", xtaJsonText(xtaJsonMember(tReply, "ok")) is "false"
   put xtaJsonParse(mcbHandleLine("{" & quote & "id" & quote & ":2," & quote & "token" & quote & ":" & quote & "0123" & quote & "," & \
         quote & "method" & quote & ":" & quote & "call" & quote & "," & quote & "tool" & quote & ":" & quote & "list_stacks" & quote & "}")) into tReply
   TestAssert "a wrong token", xtaJsonText(xtaJsonMember(tReply, "ok")) is "false" and xtaJsonText(xtaJsonMember(tReply, "error")) contains "token"
   TestAssert "the id comes back", xtaJsonText(xtaJsonMember(tReply, "id")) is 2
   put xtaJsonParse(mcbHandleLine("not json")) into tReply
   TestAssert "not JSON", xtaJsonText(xtaJsonMember(tReply, "ok")) is "false"
   mcbServerStop
   -- The assistant's libraries, which this loaded, are gone with it: the
   -- refusal is read as text
   put mcbHandleLine("{" & quote & "id" & quote & ":3," & quote & "token" & quote & ":" & quote & quote & "," & \
         quote & "method" & quote & ":" & quote & "hello" & quote & "}") into tReply
   TestAssert "nothing is answered once stopped", tReply contains (quote & "ok" & quote & ":false") and tReply contains "turned off"
end TestRefusesARequestWithoutTheToken

on TestHello
   local tReply
   TestStart
   put xtaJsonParse(mcbHandleLine("{" & quote & "id" & quote & ":" & quote & "a" & quote & "," & quote & "token" & quote & ":" & quote & TestToken() & quote & "," & \
         quote & "method" & quote & ":" & quote & "hello" & quote & "}")) into tReply
   TestAssert "hello", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true"
   TestAssert "a string id comes back", xtaJsonText(xtaJsonMember(tReply, "id")) is "a"
   TestAssert "the protocol", xtaJsonText(xtaJsonMember(tReply, "protocol")) is 1
   TestAssert "the tools", xtaJsonText(xtaJsonMember(tReply, "tools")) contains "make_changes"
end TestHello

on TestReadingTools
   local tReply
   TestStart
   put TestCall("list_stacks") into tReply
   TestAssert "no stacks of the user's yet", not TestIsError(tReply) and TestText(tReply) contains "no stack of their own"
   get TestUserStack()
   put TestCall("list_stacks") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the user's stack is listed", TestText(tReply) contains kUserStack
   TestAssert "the bridge's own stacks are not", not (TestText(tReply) contains "mcpbridge") and not (TestText(tReply) contains "mcbTestIDE")
   put TestCall("read_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "an outline", not TestIsError(tReply) and TestText(tReply) contains "Go"
   put TestCall("read_stack", "{`stack`:`nowhere`}") into tReply
   TestAssert "a stack that is not open", TestIsError(tReply)
   put TestCall("check_code", "{`code`:`put 1 into x`}") into tReply
   TestAssert "code that compiles", not TestIsError(tReply) and TestText(tReply) contains "compiles"
   put TestCall("check_code", "{`code`:`put 1 intoo x`}") into tReply
   TestAssert "code that does not", TestText(tReply) contains "does not compile"
   put TestCall("xtalk_guide") into tReply
   TestAssert "the guide", not TestIsError(tReply) and TestText(tReply) contains "xTalk"
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "a picture of the card", not TestIsError(tReply) and xtaJsonText(xtaJsonMember(tReply, "imageType")) is "image/png" \
         and xtaJsonText(xtaJsonMember(tReply, "image")) is not empty
   put TestCall("no_such_tool") into tReply
   TestAssert "a tool there is not", TestIsError(tReply) and TestText(tReply) contains "no tool"
end TestReadingTools

on TestChangesAndUndo
   local tReply, tStack
   TestStart
   put TestUserStack() into tStack
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Added`," & \
         "`script`:`on mouseUp\n  beep\nend mouseUp`}]}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the change is made", not TestIsError(tReply) and there is a button "Added" of tStack
   TestAssert "it says how to undo it", TestText(tReply) contains "undo_changes"
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`create`,`kind`:`button`,`properties`:{`lable`:`x`}}]}") into tReply
   TestAssert "a mistake changes nothing", TestIsError(tReply) and TestText(tReply) contains "Nothing was changed"
   put TestCall("make_changes", "{`stack`:`mcbTestIDE`,`changes`:[{`action`:`create`,`kind`:`button`}]}") into tReply
   TestAssert "the IDE's stacks are not changed", TestIsError(tReply)
   put TestCall("list_changes") into tReply
   TestAssert "the change is listed", TestText(tReply) contains "1:"
   put TestCall("undo_changes") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "undone", not TestIsError(tReply) and there is not a button "Added" of tStack
   put TestCall("undo_changes") into tReply
   TestAssert "nothing more to undo", TestIsError(tReply)
   put TestCall("undo_changes", "{`entry`:99}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a change there never was is not called undone already", TestIsError(tReply) \
         and TestText(tReply) contains "There is no change 99" and not (TestText(tReply) contains "already")
end TestChangesAndUndo

-- Code longer than the question before a run shows in full does not run:
-- the user would have allowed code they could not read
on TestARunTooLongToShowIsRefused
   local tStack, tReply, tCode
   TestStart
   put TestUserStack() into tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put "set the cLong of this stack to 1" into tCode
   repeat 100
      put "\nset the cLong of this stack to the cLong of this stack + 1" after tCode
   end repeat
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & kUserStack & "`,`code`:`" & tCode & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "refused, with what to do instead", TestIsError(tReply) and TestText(tReply) contains "too long for the user to read" \
         and TestText(tReply) contains "make_changes"
   TestAssert "and nothing ran", the cLong of tStack is empty
end TestARunTooLongToShowIsRefused

on TestUndoAsksWhenTheUserChangedIt
   local tReply, tStack
   TestStart
   put TestUserStack() into tStack
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`title`:`Before`}}]}") into tReply
   TestAssert "the change is made", not TestIsError(tReply)
   set the title of tStack to "The user's"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("undo_changes") into tReply
   TestAssert "the user is asked, says no, and nothing is undone", TestIsError(tReply) and the title of tStack is "The user's" \
         and mcbTestAsked() contains "Undo"
   TestAssert "the question names the change, and says what Undo and Cancel do", mcbTestAsked() contains "Undo Claude's change 1" \
         and mcbTestAskedDetails() contains "Cancel: keep the stack as it is now" and mcbTestAskedDetails() contains "Undo: put it all back"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("undo_changes") into tReply
   TestAssert "says yes, and it is undone", not TestIsError(tReply) and the title of tStack is empty
end TestUndoAsksWhenTheUserChangedIt

on TestRunsAndWhatTheUserIsAsked
   local tReply, tFile
   TestStart
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("run_code", "{`code`:`put 6 * 7`}") into tReply
   TestAssert "every run is asked about, and refused, does not run", TestIsError(tReply) and not (TestText(tReply) contains "42") \
         and mcbTestAsked() contains "run code"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("run_code", "{`code`:`put 6 * 7`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "allowed, a run in the sandbox", not TestIsError(tReply) and TestText(tReply) contains "42"
   put specialFolderPath("temporary") & "/mcbtest-nothing-" & the milliseconds into tFile
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("run_code", "{`code`:`put \`x\` into url (\`file:" & tFile & "\`)`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "code that writes a file is asked about, and refused, does not run", TestIsError(tReply) \
         and mcbTestAsked() contains "run code" and there is not a file tFile
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("run_code", "{`code`:`put \`x\` into url (\`file:" & tFile & "\`)`}") into tReply
   TestAssert "allowed, it runs", not TestIsError(tReply) and there is a file tFile
   delete file tFile
end TestRunsAndWhatTheUserIsAsked

-- Code worded so that a reading of its text does not see what it does
-- (here "the shell of", which xtaRiskScan does not know) is asked about
-- all the same
on TestCodeTheScanMissesIsAskedAbout
   local tReply
   TestStart
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("run_code", "{`code`:`get the shell of \`echo mcbtest\``}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "asked, refused, it does not run", TestIsError(tReply) and TestText(tReply) contains "Nothing ran" \
         and mcbTestAsked() contains "run code"
end TestCodeTheScanMissesIsAskedAbout

-- The token is text: the same letters in another case, or a number equal
-- to it as a number, is not it
on TestTheTokenIsComparedAsText
   local tToken, tReply
   TestStart
   put TestToken() into tToken
   TestAssert "there is a token", tToken is not empty
   -- is ignores case here, so ask matchText whether there is a letter
   if matchText(tToken, "[a-z]") then
      put xtaJsonParse(mcbHandleLine("{" & quote & "id" & quote & ":3," & quote & "token" & quote & ":" & quote & toUpper(tToken) & quote & "," & \
            quote & "method" & quote & ":" & quote & "hello" & quote & "}")) into tReply
      TestAssert "the token in capitals is refused", xtaJsonText(xtaJsonMember(tReply, "ok")) is "false"
   end if
   put xtaJsonParse(mcbHandleLine("{" & quote & "id" & quote & ":4," & quote & "token" & quote & ":" & quote & "0" & tToken & quote & "," & \
         quote & "method" & quote & ":" & quote & "hello" & quote & "}")) into tReply
   TestAssert "the token with a 0 before it is refused", xtaJsonText(xtaJsonMember(tReply, "ok")) is "false"
end TestTheTokenIsComparedAsText

-- The file names this process, is the user's alone (off Windows), and is
-- left alone when another IDE has written its own there since
on TestTheFileNamesThisProcessAndIsKeptByItsOwner
   local tInfo, tMode, tOther
   TestStart
   put xtaJsonParse(textDecode(url ("binfile:" & sInfoFile), "UTF-8")) into tInfo
   TestAssert "the file has this process's id", xtaJsonText(xtaJsonMember(tInfo, "pid")) is the processID
   if the platform is "Linux" then
      put word 1 of shell("stat -c %a" && quote & sInfoFile & quote) into tMode
   else if the platform is "MacOS" then
      put word 1 of shell("stat -f %Lp" && quote & sInfoFile & quote) into tMode
   end if
   if tMode is not empty then
      TestAssert "only the user can read it", tMode is "600"
   end if
   put "{" & quote & "protocol" & quote & ":1," & quote & "port" & quote & ":1," & quote & "token" & quote & ":" & quote & "another" & quote & "}" into tOther
   put textEncode(tOther, "UTF-8") into url ("binfile:" & sInfoFile)
   mcbServerStop
   TestAssert "another IDE's file is kept", there is a file sInfoFile
   delete file sInfoFile
end TestTheFileNamesThisProcessAndIsKeptByItsOwner

-- A script too long for read_stack: read in parts, with line numbers and
-- its handlers, and one handler by name
on TestALongScriptIsReadInParts
   local tStack, tScript, tIndex, tReply, tId
   TestStart
   put TestUserStack() into tStack
   repeat with tIndex = 1 to 600
      put "on h" & tIndex & return & "  put" && tIndex && "into tValue -- a comment long enough that 600 of these pass the read_stack cut" & return & "end h" & tIndex & return after tScript
   end repeat
   set the script of button "Go" of tStack to tScript
   put the short id of button "Go" of tStack into tId
   put TestCall("read_stack", "{`stack`:`" & kUserStack & "`,`id`:" & tId & "}") into tReply
   TestAssert "read_stack cuts it, and says how to read the rest", TestText(tReply) contains "more lines left out" and TestText(tReply) contains "read_script"
   put TestCall("read_script", "{`stack`:`" & kUserStack & "`,`id`:" & tId & "}") into tReply
   TestAssert "the first part, numbered, with the handlers", not TestIsError(tReply) and TestText(tReply) contains "1: on h1" \
         and TestText(tReply) contains "- on h600, lines 1798 to 1800" and TestText(tReply) contains "read on with from_line"
   put TestCall("read_script", "{`stack`:`" & kUserStack & "`,`id`:" & tId & ",`from_line`:1795}") into tReply
   TestAssert "the rest", TestText(tReply) contains "1800: end h600" and not (TestText(tReply) contains "read on")
   put TestCall("read_script", "{`stack`:`" & kUserStack & "`,`id`:" & tId & ",`handler`:`H300`}") into tReply
   TestAssert "one handler", TestText(tReply) contains "898: on h300" and TestText(tReply) contains "900: end h300" \
         and not (TestText(tReply) contains "901:")
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`set`,`object`:" & tId & \
         ",`script`:`on h1\nend h1\n... (10 more lines left out)`}]}") into tReply
   TestAssert "a cut script is not sent back", TestIsError(tReply) and the number of lines of the script of button "Go" of tStack is 1800
end TestALongScriptIsReadInParts

-- edit_script: a handler replaced, added and deleted, lines replaced only
-- when they read as old_text, a mistake changing nothing, and undo
on TestEditScript
   local tStack, tReply, tId, tCall
   TestStart
   put TestUserStack() into tStack
   set the script of button "Go" of tStack to "on mouseUp" & return & "  beep" & return & "end mouseUp" & return & return & \
         "function twice pX" & return & "  return pX * 2" & return & "end twice"
   put the short id of button "Go" of tStack into tId
   put "{`stack`:`" & kUserStack & "`,`id`:" & tId & "," into tCall
   put TestCall("edit_script", tCall & "`handler`:`twice`,`code`:`function twice pX\n  return pX + pX\nend twice`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a handler replaced, the rest kept", not TestIsError(tReply) and the script of button "Go" of tStack contains "pX + pX" \
         and line 2 of the script of button "Go" of tStack is "  beep"
   put TestCall("edit_script", tCall & "`handler`:`mouseDown`,`code`:`on mouseDown\n  beep 2\nend mouseDown`}") into tReply
   TestAssert "a handler added at the end", not TestIsError(tReply) and line -3 of the script of button "Go" of tStack is "on mouseDown"
   put TestCall("edit_script", tCall & "`handler`:`mouseUp`,`code`:`on mouseUp\n  put into\nend mouseUp`}") into tReply
   TestAssert "a script that would not compile changes nothing", TestIsError(tReply) and line 2 of the script of button "Go" of tStack is "  beep"
   put TestCall("edit_script", tCall & "`handler`:`mouseUp`,`code`:`on mouseDown\nend mouseDown`}") into tReply
   TestAssert "code that is another handler is refused", TestIsError(tReply)
   put TestCall("edit_script", tCall & "`from_line`:2,`to_line`:2,`old_text`:`  beep 3`,`code`:`  beep 4`}") into tReply
   TestAssert "lines that do not read as old_text are not changed", TestIsError(tReply) and line 2 of the script of button "Go" of tStack is "  beep"
   put TestCall("edit_script", tCall & "`from_line`:2,`to_line`:2,`old_text`:`  beep`,`code`:`  beep 4`}") into tReply
   TestAssert "lines replaced", not TestIsError(tReply) and line 2 of the script of button "Go" of tStack is "  beep 4"
   put TestCall("edit_script", tCall & "`handler`:`twice`,`delete`:true}") into tReply
   TestAssert "a handler deleted", not TestIsError(tReply) and not (the script of button "Go" of tStack contains "twice")
   put TestCall("undo_changes", "{`entry`:1}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "undo puts the script back", not TestIsError(tReply) and the script of button "Go" of tStack contains "return pX * 2" \
         and line 2 of the script of button "Go" of tStack is "  beep"
   TestAssert "with no message waiting, nothing is said of one", not (TestText(tReply) contains "waiting")
end TestEditScript

-- A script with a message on its way (send ... in) goes on with the new
-- text. Its script-local variables were empty then, and the next message
-- failed, with no word of it: the Script Editor keeps them
on TestEditScriptWhileMessagesWait
   global gMcbTestPreferences
   local tStack, tReply, tId, tCall, tNote, tOld
   TestStart
   put empty into gMcbTestPreferences
   put the preserveVariables into tOld
   put TestUserStack() into tStack
   set the script of button "Go" of tStack to "local sCount" & return & "local sStep = 1" & return & "on beginMoves" & return & "  put 5 into sCount" & return & "  put 2 into sStep" & return & \
         "  send " & quote & "moveOn" & quote & " to me in 3600 seconds" & return & "end beginMoves" & return & return & \
         "on moveOn" & return & "  add sStep to sCount" & return & "end moveOn" & return & return & \
         "function countNow" & return & "  return sCount" & return & "end countNow" & return & "function stepNow" & return & "  return sStep" & return & "end stepNow"
   dispatch "beginMoves" to button "Go" of tStack
   put the short id of button "Go" of tStack into tId
   put "{`stack`:`" & kUserStack & "`,`id`:" & tId & "," into tCall

   put TestCall("edit_script", tCall & "`from_line`:1,`to_line`:1,`old_text`:`local sCount`,`code`:`local sCount, sSpeed`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the script is edited", not TestIsError(tReply) and line 1 of the script of button "Go" of tStack is "local sCount, sSpeed"
   TestAssertIs "its variable has its value still", TestCountNow(tStack), 5
   put "Messages (send ... in) are waiting for" into tNote
   TestAssert "the answer names the message that waits", TestText(tReply) contains tNote and TestText(tReply) contains ": moveOn. They go to the new script."
   TestAssert "and says what is of the variables", TestText(tReply) contains "have kept their values"
   -- (the engine gives such a variable its first value whenever the script is set)
   dispatch function "stepNow" to button "Go" of tStack
   TestAssertIs "one that is given a value where it is declared has that one again", the result, 1
   TestAssert "and the answer says so", TestText(tReply) contains "given a value where it is declared"

   put TestCall("undo_changes", "{`entry`:1}") into tReply
   TestAssert "undone", not TestIsError(tReply) and line 1 of the script of button "Go" of tStack is "local sCount"
   TestAssertIs "the variable has its value after that too", TestCountNow(tStack), 5

   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`set`,`object`:" & tId & \
         ",`script`:`local sCount\non moveOn\n  add 2 to sCount\nend moveOn\nfunction countNow\n  return sCount\nend countNow`}]}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "make_changes says it too", not TestIsError(tReply) and TestText(tReply) contains tNote
   TestAssertIs "and keeps the variable", TestCountNow(tStack), 5
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`set`,`object`:" & tId & ",`properties`:{`hilite`:true}}]}") into tReply
   TestAssert "a change that is none of its script says nothing", not TestIsError(tReply) and not (TestText(tReply) contains tNote)

   -- The user has turned it off in the Script Editor's settings
   put false into gMcbTestPreferences["cScriptEditor,preserveVariables"]
   put TestCall("edit_script", tCall & "`handler`:`mouseDown`,`code`:`on mouseDown\nend mouseDown`}") into tReply
   put empty into gMcbTestPreferences
   TestDiagnostic TestText(tReply)
   TestAssertIs "the variables are empty where the user has it so", TestCountNow(tStack), empty
   TestAssert "and the answer says so", TestText(tReply) contains tNote and TestText(tReply) contains "are empty now"
   TestAssertIs "the preserveVariables is as it was", the preserveVariables, tOld

   -- A script that is the behavior of the object the message is for
   create button "Child" in card 1 of tStack
   set the behavior of button "Child" of tStack to the long id of button "Go" of tStack
   send "tock" to button "Child" of tStack in 3600 seconds
   put TestCall("edit_script", tCall & "`handler`:`tock`,`code`:`on tock\nend tock`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "its messages wait for the behavior's script", TestText(tReply) contains "tock"
end TestEditScriptWhileMessagesWait

private function TestCountNow pStack
   dispatch function "countNow" to button "Go" of pStack
   return the result
end TestCountNow

-- check_code gives each problem on a line of its own
on TestCheckCodeGivesOneProblemALine
   local tReply, tLine, tCount
   TestStart
   put TestCall("check_code", "{`code`:`put 1\non x\n  put into\nend x`}") into tReply
   TestDiagnostic TestText(tReply)
   repeat for each line tLine in TestText(tReply)
      if tLine begins with "- " then
         add 1 to tCount
      end if
   end repeat
   TestAssert "two problems, two lines", tCount is 2
end TestCheckCodeGivesOneProblemALine

-- What the user has in front of them: the stack, the selection, the last
-- error the IDE showed them (noted by the bridge's own error hook)
on TestIdeContext
   local tStack, tReply
   TestStart
   put TestUserStack() into tStack
   put TestCall("ide_context") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the stack the user works on", not TestIsError(tReply) and TestText(tReply) contains ("working on the stack" && quote & kUserStack & quote)
   TestAssert "no error yet", TestText(tReply) contains "no error since the bridge was turned on"
   TestAssert "a run or a save waits for the user's answer", TestText(tReply) contains "asks the user before each run of code and each save"
   TestAssert "the hook is in the message path", the long id of stack "org.openxtalk.plugin.mcpbridge-errors" is among the lines of the frontScripts
   -- As the engine sends it on its way to the IDE's debugger
   dispatch "traceError" to button "Go" of tStack with "mouseUp", 4, 7, "219,4,7,frobnicate"
   put TestCall("ide_context") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the error, and where", TestText(tReply) contains "The last error the IDE showed the user" and TestText(tReply) contains "Go"

   -- The lines around it. Once the script has another text, the line of that
   -- number is another line: it was marked as the error's still
   set the script of button "Go" of tStack to "on mouseUp" & return & "  local tX" & return & "  put 1 into tX" & return & "  frobnicate tX" & return & "end mouseUp"
   dispatch "traceError" to button "Go" of tStack with "mouseUp", 4, 3, "573,4,3,frobnicate" & return & "353,0,0," & the long id of button "Go" of tStack
   put TestCall("ide_context") into tReply
   TestAssert "the lines around it", TestText(tReply) contains ">4:   frobnicate tX" and not (TestText(tReply) contains "has changed since")
   set the script of button "Go" of tStack to "-- a note" & return & the script of button "Go" of tStack
   put TestCall("ide_context") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a script that has changed since is said to have", TestText(tReply) contains "has changed since the error"
   TestAssert "and the line is the one that failed", TestText(tReply) contains ">4:   frobnicate tX" and not (TestText(tReply) contains ">4:   put 1 into tX")
   mcbServerStop
   TestAssert "the hook is taken out", there is not a stack "org.openxtalk.plugin.mcpbridge-errors"
end TestIdeContext

on TestSearchScripts
   local tStack, tReply
   TestStart
   put TestUserStack() into tStack
   set the script of button "Go" of tStack to "on mouseUp" & return & "  doThing 1" & return & "end mouseUp" & return & return & \
         "on doThing pCount" & return & "  beep" & return & "end doThing"
   set the script of card 1 of tStack to "on openCard" & return & "  doThing 2" & return & "end openCard"
   put TestCall("search_scripts", "{`text`:`doThing`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "every line, with its handler", not TestIsError(tReply) and TestText(tReply) contains "line 2 (in on mouseUp): doThing 1" \
         and TestText(tReply) contains "line 5 (in on doThing, defines it)" and TestText(tReply) contains "line 2 (in on openCard): doThing 2"
   TestAssert "four lines", TestText(tReply) contains "Found in 4 lines"
   put TestCall("search_scripts", "{`stack`:`" & kUserStack & "`,`text`:`^\\s*BEEP$`,`regex`:true}") into tReply
   TestAssert "a pattern, whatever the case", TestText(tReply) contains "line 6 (in on doThing): beep"
   put TestCall("search_scripts", "{`text`:`(`,`regex`:true}") into tReply
   TestAssert "a pattern that cannot be read", TestIsError(tReply)
   put TestCall("search_scripts", "{`text`:`nowhere at all`}") into tReply
   TestAssert "nothing found", not TestIsError(tReply) and TestText(tReply) contains "No script contains"
end TestSearchScripts

on TestReadStackIsLeanAndReadsSeveral
   local tStack, tReply, tGo, tCard
   TestStart
   put TestUserStack() into tStack
   set the cNote of button "Go" of tStack to "hello"
   put the short id of button "Go" of tStack into tGo
   put the short id of card 1 of tStack into tCard
   put TestCall("read_stack", "{`stack`:`" & kUserStack & "`,`ids`:[" & tGo & "," & tCard & ",99999]}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "both, and the one there is not", not TestIsError(tReply) and TestText(tReply) contains ("button" && quote & "Go" & quote) \
         and TestText(tReply) contains ("card" && quote & "Main" & quote) and TestText(tReply) contains "no card or control with the id 99999"
   TestAssert "custom values, not the defaults", TestText(tReply) contains "cNote: hello" and TestText(tReply) contains "that a new button does not have"
   put TestCall("read_stack", "{`stack`:`" & kUserStack & "`,`id`:" & tGo & ",`all_properties`:true}") into tReply
   TestAssert "every property when asked", TestText(tReply) contains "Properties (those with a short value):"
end TestReadStackIsLeanAndReadsSeveral

on TestLookAtCardWithIds
   local tStack, tReply, tPlain
   TestStart
   put TestUserStack() into tStack
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`}") into tReply
   put xtaJsonText(xtaJsonMember(tReply, "image")) into tPlain
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`labels`:true}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a picture with the ids drawn", not TestIsError(tReply) and TestText(tReply) contains "with its id" \
         and xtaJsonText(xtaJsonMember(tReply, "image")) is not empty and xtaJsonText(xtaJsonMember(tReply, "image")) is not tPlain
   TestAssert "the stack it was drawn in is gone", there is not a stack "org.openxtalk.plugin.mcpbridge-overlay"
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`id`:" & the short id of button "Go" of tStack & "}") into tReply
   TestAssert "one control", not TestIsError(tReply) and TestText(tReply) contains ("button" && quote & "Go" & quote)
end TestLookAtCardWithIds

-- The id of a card, given as id (or as target or object, which the server
-- reads as id), is that card: it was refused, as no control's
on TestLookAtCardTakesACardsIdAsId
   local tStack, tSecond, tCard, tReply, tPicture
   TestStart
   put TestUserStack() into tStack
   put the short id of card 1 of tStack into tCard
   lock messages
   set the defaultStack to kUserStack
   create card "Second"
   put the short id of card "Second" of tStack into tSecond
   go card 1 of stack kUserStack
   unlock messages
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`card`:" & tSecond & "}") into tReply
   put xtaJsonText(xtaJsonMember(tReply, "image")) into tPicture
   TestAssert "the card by its own parameter", not TestIsError(tReply) and TestText(tReply) contains ("card" && quote & "Second" & quote)
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`id`:" & tSecond & "}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the same card by id", not TestIsError(tReply) and TestText(tReply) contains ("card" && quote & "Second" & quote) \
         and xtaJsonText(xtaJsonMember(tReply, "image")) is tPicture
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`id`:" & tSecond & ",`labels`:true}") into tReply
   TestAssert "with its ids drawn", not TestIsError(tReply) and TestText(tReply) contains "with its id"
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`card`:" & tSecond & ",`id`:" & tSecond & "}") into tReply
   TestAssert "by both", not TestIsError(tReply) and TestText(tReply) contains ("card" && quote & "Second" & quote)
   -- A control's id is that control, on whichever card, and two cards at
   -- once, 0 and an id that nothing has are refused as before
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`id`:" & the short id of button "Go" of card 1 of tStack & "}") into tReply
   TestAssert "a control", not TestIsError(tReply) and TestText(tReply) contains ("button" && quote & "Go" & quote)
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`card`:" & tCard & ",`id`:" & tSecond & "}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "one card and another", TestIsError(tReply) and TestText(tReply) contains ("has no control with the id" && tSecond)
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`id`:0}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "no id at all: 0 is the current card to the engine", TestIsError(tReply) and TestText(tReply) contains "has no control with the id 0"
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`id`:999999}") into tReply
   TestAssert "no object's id", TestIsError(tReply) and TestText(tReply) contains "has no control with the id 999999"
end TestLookAtCardTakesACardsIdAsId

-- 0, and a number past the largest id, name no object, though the engine
-- takes them for the current card or the first control: edit_script with id
-- 0 changed the script of the current card
on TestAnIdThatIsNoneIsRefusedByEachTool
   local tStack, tReply, tId, tScript, tGo
   TestStart
   put TestUserStack() into tStack
   put the script of card 1 of tStack into tScript
   put the script of button "Go" of card 1 of tStack into tGo
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   repeat for each item tId in "0,-1,4294967296"
      put TestCall("read_stack", "{`stack`:`" & kUserStack & "`,`id`:" & tId & "}") into tReply
      TestAssert "read_stack" && tId, TestIsError(tReply) and TestText(tReply) contains "An id is a whole number from 1"
      put TestCall("read_script", "{`stack`:`" & kUserStack & "`,`id`:" & tId & "}") into tReply
      TestAssert "read_script" && tId, TestIsError(tReply) and TestText(tReply) contains "An id is a whole number from 1"
      put TestCall("edit_script", "{`stack`:`" & kUserStack & "`,`id`:" & tId & ",`handler`:`openCard`,`code`:`on openCard\nend openCard`}") into tReply
      TestAssert "edit_script" && tId, TestIsError(tReply) and TestText(tReply) contains "Nothing was changed: An id is a whole number from 1"
      put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`id`:" & tId & "}") into tReply
      TestAssert "look_at_card" && tId, TestIsError(tReply) and TestText(tReply) contains ("has no control with the id" && tId)
      put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`card`:" & tId & "}") into tReply
      TestAssert "look_at_card, its card" && tId, TestIsError(tReply) and TestText(tReply) contains ("has no card with the id" && tId)
      put TestCall("wait_until", "{`stack`:`" & kUserStack & "`,`id`:" & tId & ",`exists`:true,`timeout_seconds`:1}") into tReply
      TestAssert "wait_until" && tId, TestIsError(tReply) and TestText(tReply) contains "An id is a whole number from 1"
   end repeat
   TestAssert "no script was changed", the script of card 1 of tStack is tScript and the script of button "Go" of card 1 of tStack is tGo
end TestAnIdThatIsNoneIsRefusedByEachTool

on TestARunThatChangesNothingKeepsNoCheckpoint
   local tStack, tReply
   TestStart
   put TestUserStack() into tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & kUserStack & "`,`code`:`put the short name of this stack`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "it ran, and says there is nothing to undo", not TestIsError(tReply) and TestText(tReply) contains "nothing to undo" \
         and not (TestText(tReply) contains "This is change")
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & kUserStack & "`,`code`:`set the cMark of this stack to 1`}") into tReply
   TestAssert "one that changes it can be undone", TestText(tReply) contains "This is change 1"
end TestARunThatChangesNothingKeepsNoCheckpoint

on TestAMisspeltPropertyGetsTheNearest
   local tReply
   TestStart
   get TestUserStack()
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`titel`:`x`}}]}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the nearest names", TestIsError(tReply) and TestText(tReply) contains "the nearest properties are" and TestText(tReply) contains "title"
end TestAMisspeltPropertyGetsTheNearest

on TestTheGuideIsTheBridges
   local tReply
   TestStart
   put TestCall("xtalk_guide") into tReply
   TestAssert "its own sections, and the assistant's on the language", TestText(tReply) contains "## 7. Your tools" \
         and TestText(tReply) contains "## 2." and TestText(tReply) contains "## 5." and not (TestText(tReply) contains "<!--") \
         and not (TestText(tReply) contains "Insert Code")
end TestTheGuideIsTheBridges

-- Claude desktop's settings file, with the bridge's entry added and the
-- rest kept as it was written
on TestDesktopConfig
   local tOld, tNew, tParsed
   TestStart
   put mcbDesktopConfigText(empty, "oxt-beyond", "C:\OXT\server.js") into tNew
   put xtaJsonParse(tNew["text"]) into tParsed
   TestAssert "a new file", tNew["problem"] is empty and \
         xtaJsonText(xtaJsonItem(xtaJsonGet(tParsed, "mcpServers/oxt-beyond/args"), 1)) is "C:\OXT\server.js"
   put "{" & quote & "mcpServers" & quote & ": {" & quote & "other" & quote & ": {" & quote & "command" & quote & ": " & quote & "x" & quote & "}," & \
         quote & "oxt-beyond" & quote & ": {" & quote & "command" & quote & ": " & quote & "old" & quote & "}}, " & \
         quote & "globalShortcut" & quote & ": " & quote & "Ctrl+Space" & quote & "}" into tOld
   put mcbDesktopConfigText(tOld, "oxt-beyond", "/opt/server.js") into tNew
   TestDiagnostic tNew["text"]
   put xtaJsonParse(tNew["text"]) into tParsed
   TestAssert "the other server and setting are kept", xtaJsonText(xtaJsonGet(tParsed, "mcpServers/other/command")) is "x" \
         and xtaJsonText(xtaJsonMember(tParsed, "globalShortcut")) is "Ctrl+Space"
   TestAssert "the older entry is replaced", xtaJsonText(xtaJsonGet(tParsed, "mcpServers/oxt-beyond/command")) is "node" \
         and xtaJsonCount(xtaJsonMember(tParsed, "mcpServers")) is 2
   put mcbDesktopConfigText("{" & quote & "theme" & quote & ": 1}", "oxt-beyond", "/opt/server.js") into tNew
   TestAssert "mcpServers added to a file without it", xtaJsonText(xtaJsonGet(xtaJsonParse(tNew["text"]), "mcpServers/oxt-beyond/command")) is "node"
   put mcbDesktopConfigText("{" & quote & "a" & quote & ": ", "oxt-beyond", "/opt/server.js") into tNew
   TestAssert "a broken file is left alone", tNew["problem"] is not empty and tNew["text"] is empty
   -- A package of the bridge in another xTalk's IDE names its bridge file
   put mcbDesktopConfigText(empty, "livecode", "/opt/server.js", "/home/me/.oxt-beyond/mcp-bridge-livecode.json") into tNew
   TestDiagnostic tNew["text"]
   put xtaJsonParse(tNew["text"]) into tParsed
   TestAssert "the bridge file in the entry's env", tNew["problem"] is empty and \
         xtaJsonText(xtaJsonGet(tParsed, "mcpServers/livecode/env/OXT_MCP_BRIDGE_FILE")) is "/home/me/.oxt-beyond/mcp-bridge-livecode.json" \
         and xtaJsonText(xtaJsonGet(tParsed, "mcpServers/livecode/command")) is "node"
   put mcbDesktopConfigText(empty, "oxt-beyond", "/opt/server.js") into tNew
   TestAssert "no env without one", not (tNew["text"] contains "env")
end TestDesktopConfig

on TestSaveIsAskedAbout
   local tReply, tStack, tFile
   TestStart
   put TestUserStack() into tStack
   put specialFolderPath("temporary") & "/mcbtest-" & the milliseconds & ".livecode" into tFile
   set the fileName of tStack to tFile
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "refused, nothing is saved", TestIsError(tReply) and there is not a file tFile
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "allowed, it is saved", not TestIsError(tReply) and there is a file tFile
   if there is a file tFile then
      delete file tFile
   end if
end TestSaveIsAskedAbout

-- save_stack with a file: Save As with no dialog, asked about with the
-- path; it replaces no file but the stack's own, and takes only a full
-- path in a folder that exists
on TestSaveAsAFile
   local tReply, tStack, tFolder, tFile, tOther
   TestStart
   put TestUserStack() into tStack
   put specialFolderPath("temporary") & "/mcbtest-saveas-" & the milliseconds into tFolder
   create folder tFolder
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`file`:`" & tFolder & "/My Lab`}") into tReply
   TestAssert "asked as a new file, refused, nothing is saved", TestIsError(tReply) and mcbTestAsked() contains "as a new file" \
         and there is not a file (tFolder & "/My Lab.oxtstack")
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`file`:`" & tFolder & "/My Lab`}") into tReply
   TestDiagnostic TestText(tReply)
   put tFolder & "/My Lab.oxtstack" into tFile
   TestAssert "allowed, saved there with the extension added", not TestIsError(tReply) and there is a file tFile \
         and the effective filename of tStack is tFile
   -- Its own file again: saved over, as File > Save would
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`file`:`" & tFile & "`}") into tReply
   TestAssert "its own file is saved again", not TestIsError(tReply)
   -- Another file there is never replaced
   put tFolder & "/notes.livecode" into tOther
   put "keep me" into url ("file:" & tOther)
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`file`:`" & tOther & "`}") into tReply
   TestAssert "another file is not replaced", TestIsError(tReply) and TestText(tReply) contains "already a file" \
         and url ("file:" & tOther) is "keep me" and the effective filename of tStack is tFile
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`file`:`relative/My Lab.oxtstack`}") into tReply
   TestAssert "a path that is not full is refused", TestIsError(tReply) and TestText(tReply) contains "full path"
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`file`:`" & tFolder & "/no/such/My Lab.oxtstack`}") into tReply
   TestAssert "a folder that is not there is refused", TestIsError(tReply) and TestText(tReply) contains "there is no folder"
   delete file tOther
   delete file tFile
   delete folder tFolder
end TestSaveAsAFile

-- close_stack: a stack Claude's calls made and nobody saved closes with
-- no question (a copy kept); any other is asked about, and one with
-- changes not saved always, even with asking off
on TestCloseStack
   local tReply, tStack, tAsked, tFile, tCopy
   TestStart
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("close_stack") into tReply
   TestAssert "a stack must be named", TestIsError(tReply) and TestText(tReply) contains "name the stack"
   put TestCall("make_changes", "{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`mcbMadeStack`,`rect`:[100,100,400,300]}," & \
         "{`action`:`create`,`kind`:`button`,`name`:`B`}]}") into tReply
   TestAssert "a stack is made", not TestIsError(tReply) and there is a stack "mcbMadeStack"
   put mcbTestAsked() into tAsked
   put TestCall("close_stack", "{`stack`:`mcbMadeStack`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the stack Claude made is closed without a question", not TestIsError(tReply) and there is not a stack "mcbMadeStack" \
         and mcbTestAsked() is tAsked
   put word -1 of TestText(tReply) into tCopy
   if char -1 of tCopy is "," then
      delete char -1 of tCopy
   end if
   put char 1 to offset(".oxtstack", TestText(tReply)) + 8 of TestText(tReply) into tCopy
   put word -1 of tCopy into tCopy
   TestAssert "and a copy is kept", there is a file tCopy
   if there is a file tCopy then
      delete file tCopy
   end if
   -- One made by a run on the sandbox
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("run_code", "{`code`:`create invisible stack \`mcbRunMade\``}") into tReply
   TestAssert "a run made a stack", there is a stack "mcbRunMade"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put mcbTestAsked() into tAsked
   put TestCall("close_stack", "{`stack`:`mcbRunMade`}") into tReply
   TestAssert "a stack a run made is closed without a question", not TestIsError(tReply) and there is not a stack "mcbRunMade" \
         and mcbTestAsked() is tAsked
   -- The user's own
   put TestUserStack() into tStack
   put TestCall("close_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "the user's stack is asked about, and a no keeps it", TestIsError(tReply) and there is a stack kUserStack \
         and mcbTestAsked() contains ("close the stack" && quote & kUserStack & quote)
   -- Asking off: one with changes not saved is still asked about
   put specialFolderPath("temporary") & "/mcbtest-close-" & the milliseconds & ".livecode" into tFile
   set the fileName of tStack to tFile
   mcbSetUnasked true
   put mcbTestAsked() into tAsked
   put TestCall("close_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "changes not saved are always asked about", TestIsError(tReply) and there is a stack kUserStack \
         and mcbTestAsked() is not tAsked
   mcbSetUnasked false
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("close_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "a yes closes it, and its file is not made", not TestIsError(tReply) and there is not a stack kUserStack \
         and there is not a file tFile
   put TestCall("close_stack", "{`stack`:`mcbTestIDE`}") into tReply
   TestAssert "the IDE's stacks are not closed", TestIsError(tReply) and there is a stack "mcbTestIDE"
end TestCloseStack

-- The engine closes no stack that is set not to be deleted. close_stack
-- asked the user all the same, and then answered with the numbers of the
-- engine's error.
on TestCloseOfAStackSetNotToBeDeleted
   local tReply, tStack, tAsked
   TestStart
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestUserStack() into tStack
   set the cantDelete of tStack to true
   put mcbTestAsked() into tAsked
   put TestCall("close_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "it is refused, and the reason named", TestIsError(tReply) and TestText(tReply) contains "its cantDelete is true"
   TestAssert "without a question", mcbTestAsked() is tAsked
   TestAssert "and the stack is there", there is a stack kUserStack
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`cantDelete`:false}}]}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "what it says to do can be done", not TestIsError(tReply) and the cantDelete of tStack is false
   put TestCall("close_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "and then it closes", not TestIsError(tReply) and there is not a stack kUserStack
end TestCloseOfAStackSetNotToBeDeleted

-- One whose script is running is refused by the engine, which is told in
-- words
on TestCloseOfAStackWhoseScriptRuns
   local tReply, tStack
   TestStart
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestUserStack() into tStack
   set the script of tStack to "on mcbTestCloseMe pTo" & return & "dispatch " & quote & "mcbTestCloseNow" & quote & " to pTo" & return & "end mcbTestCloseMe"
   dispatch "mcbTestCloseMe" to tStack with the long id of me
   put sCloseReply into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "it is not closed", TestIsError(tReply) and there is a stack kUserStack
   -- (the message itself is in the IDE's engine alone)
   TestAssert "and the reason is in words", TestText(tReply) contains "was not closed:" and TestText(tReply) contains "error 347" \
         and not (TestText(tReply) contains "347,0")
   TestAssert "with no messages locked", the lockMessages is false
end TestCloseOfAStackWhoseScriptRuns

on mcbTestCloseNow
   put TestCall("close_stack", "{`stack`:`" & kUserStack & "`}") into sCloseReply
end mcbTestCloseNow

-- close_stack asks whether a saved stack loses changes in any of its
-- stacks: the IDE marks the stack an object is in, so a substack's changes
-- are the substack's own
on TestCloseAsksWhenASubstackHasChanges
   global gMcbTestEdited
   local tReply, tStack, tFile, tAsked
   TestStart
   put TestUserStack() into tStack
   put specialFolderPath("temporary") & "/mcbtest-closesub-" & the milliseconds & ".livecode" into tFile
   set the fileName of tStack to tFile
   create stack "mcbTestSub"
   set the mainStack of stack "mcbTestSub" to kUserStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   mcbSetUnasked true
   put "mcbTestSub" into gMcbTestEdited
   put mcbTestAsked() into tAsked
   put TestCall("close_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a substack's changes are asked about, even with asking off", TestIsError(tReply) and there is a stack kUserStack \
         and mcbTestAsked() is not tAsked
   put "nothing edited" into gMcbTestEdited
   put mcbTestAsked() into tAsked
   put TestCall("close_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "with nothing to lose and asking off, it closes", not TestIsError(tReply) and there is not a stack kUserStack \
         and mcbTestAsked() is tAsked
   put empty into gMcbTestEdited
   mcbSetUnasked false
end TestCloseAsksWhenASubstackHasChanges

-- save_stack with a name: a stack never saved is named at its first save,
-- and undo still finds what was made in it; a saved stack is not renamed
on TestSaveNamesAStackNeverSaved
   local tReply, tStack, tFolder, tFile, tValue
   TestStart
   put TestUserStack() into tStack
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Added`}]}") into tReply
   TestAssert "a button is made", not TestIsError(tReply)
   -- The user's value that ends as an object reference does: undo must
   -- give it back as it was, whatever the stack is named by then
   put "button id 1003 of stack" && quote & kUserStack & quote into tValue
   set the cRef of button "Go" of tStack to tValue
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`set`,`object`:1003,`custom_properties`:{`cRef`:`x`}}]}") into tReply
   TestAssert "a custom property is set", not TestIsError(tReply) and the cRef of button "Go" of tStack is "x"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & kUserStack & "`,`code`:`set the cRun of this stack to 1`}") into tReply
   TestAssert "a run changes the stack", not TestIsError(tReply) and the cRun of tStack is 1
   put specialFolderPath("temporary") & "/mcbtest-name-" & the milliseconds into tFolder
   create folder tFolder
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`name`:`mcb Lab`,`file`:`" & tFolder & "/lab`}") into tReply
   TestAssert "a no keeps its name", TestIsError(tReply) and there is a stack kUserStack and there is not a stack "mcb Lab"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`name`:`mcbTestIDE`,`file`:`" & tFolder & "/lab`}") into tReply
   TestAssert "not the name of a stack that is open", TestIsError(tReply) and TestText(tReply) contains "is open already"
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`name`:`mcb Lab`,`file`:`" & tFolder & "/lab`}") into tReply
   TestDiagnostic TestText(tReply)
   put tFolder & "/lab.oxtstack" into tFile
   TestAssert "named and saved", not TestIsError(tReply) and there is a stack "mcb Lab" and there is not a stack kUserStack \
         and there is a file tFile and mcbTestAskedDetails() contains "It is named"
   put TestCall("undo_changes") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "undoing the run keeps the new name and file", not TestIsError(tReply) and there is a stack "mcb Lab" \
         and there is not a stack kUserStack and the cRun of stack "mcb Lab" is empty and the effective filename of stack "mcb Lab" is tFile
   put TestCall("undo_changes") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "undo gives the user's value back as it was", not TestIsError(tReply) and the cRef of button "Go" of stack "mcb Lab" is tValue \
         and the short name of stack "mcb Lab" is "mcb Lab"
   put TestCall("undo_changes") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "undo still finds the button it made", not TestIsError(tReply) and there is not a button "Added" of stack "mcb Lab"
   put TestCall("save_stack", "{`stack`:`mcb Lab`,`name`:`mcb Other`}") into tReply
   TestAssert "a saved stack is not renamed", TestIsError(tReply) and TestText(tReply) contains "only a stack never saved" \
         and there is a stack "mcb Lab"
   delete stack "mcb Lab"
   delete file tFile
   delete folder tFolder
end TestSaveNamesAStackNeverSaved

-- read_stack lists the sounds a stack keeps, and reads one by its id
on TestReadStackListsSounds
   local tStack, tReply, tWav, tFile, tId, tData
   TestStart
   put TestUserStack() into tStack
   -- A WAV of 8 samples: 1 channel, 8000 Hz, 8 bits, every number
   -- written byte by byte, little-endian as the format has it
   put "fmt " & numToByte(16) & numToByte(0) & numToByte(0) & numToByte(0) & numToByte(1) & numToByte(0) & numToByte(1) & numToByte(0) & \
         numToByte(64) & numToByte(31) & numToByte(0) & numToByte(0) & numToByte(64) & numToByte(31) & numToByte(0) & numToByte(0) & \
         numToByte(1) & numToByte(0) & numToByte(8) & numToByte(0) & "data" & numToByte(8) & numToByte(0) & numToByte(0) & numToByte(0) & \
         "abcdefgh" into tData
   put "RIFF" & numToByte(the number of bytes of tData + 4) & numToByte(0) & numToByte(0) & numToByte(0) & "WAVE" & tData into tWav
   put specialFolderPath("temporary") & "/mcbtest-sound-" & the milliseconds & ".wav" into tFile
   put tWav into url ("binfile:" & tFile)
   set the defaultStack to kUserStack
   import audioclip from file tFile
   put the id of last audioclip of tStack into tId
   delete file tFile
   put TestCall("read_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the outline lists the sound", not TestIsError(tReply) and TestText(tReply) contains "Sounds and videos" \
         and TestText(tReply) contains ("(id" && tId & ",")
   put TestCall("read_stack", "{`stack`:`" & kUserStack & "`,`id`:" & tId & "}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "read by its id, with its size and loudness", not TestIsError(tReply) and TestText(tReply) contains "size: 8 bytes" \
         and TestText(tReply) contains ("playLoudness:" && the playLoudness of audioClip id tId of tStack)
end TestReadStackListsSounds

-- The user's "Stop Asking" (mcbSetUnasked): off until set, so every run
-- and save is asked about as before; once set, a run and a save go ahead
-- with no question, each noted in the log beside the bridge's file, while
-- undoing what the user changed since is still asked about
on TestNotAskingIsOffUntilTheUserSetsIt
   local tReply
   TestStart
   TestAssert "asking is on when the bridge starts", not mcbIsUnasked()
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("run_code", "{`code`:`put 6 * 7`}") into tReply
   TestAssert "so a run is asked about, and a no stops it", TestIsError(tReply) and not (TestText(tReply) contains "42") \
         and mcbTestAsked() contains "run code"
   TestAssert "and nothing is noted", there is not a file mcbUnaskedLogPath()
end TestNotAskingIsOffUntilTheUserSetsIt

on TestNotAskingRunsAndSavesWithoutAQuestion
   local tReply, tStack, tFile, tAskedBefore, tLog
   TestStart
   put TestUserStack() into tStack
   -- The stand-in would say no: anything that still runs was not asked
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   mcbSetUnasked true
   TestAssert "asking is off", mcbIsUnasked()
   TestAssert "the log is beside the bridge's file", mcbUnaskedLogPath() begins with (char 1 to -17 of sInfoFile) \
         and mcbUnaskedLogPath() ends with "/mcp-bridge-unasked.log"
   put mcbTestAsked() into tAskedBefore
   put TestCall("run_code", "{`code`:`put 6 * 7 & \`mcbtest-unasked\``}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a run goes ahead", not TestIsError(tReply) and TestText(tReply) contains "42"
   put specialFolderPath("temporary") & "/mcbtest-unasked-" & the milliseconds & ".livecode" into tFile
   set the fileName of tStack to tFile
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a save goes ahead", not TestIsError(tReply) and there is a file tFile
   TestAssert "and neither was asked about", mcbTestAsked() is tAskedBefore
   put TestCall("ide_context") into tReply
   TestAssert "ide_context says runs and saves are not asked about", TestText(tReply) contains "go ahead without asking the user"
   put textDecode(url ("binfile:" & mcbUnaskedLogPath()), "UTF-8") into tLog
   TestDiagnostic tLog
   TestAssert "both are in the log, the run with its code", tLog contains "Claude asks to run code." \
         and tLog contains "mcbtest-unasked" and tLog contains "Claude asks to save the stack"
   if there is a file tFile then
      delete file tFile
   end if
   delete file mcbUnaskedLogPath()
end TestNotAskingRunsAndSavesWithoutAQuestion

on TestNotAskingStillAsksBeforeUndoingTheUsersChanges
   local tReply, tStack
   TestStart
   put TestUserStack() into tStack
   mcbSetUnasked true
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`title`:`Before`}}]}") into tReply
   TestAssert "the change is made", not TestIsError(tReply)
   set the title of tStack to "The user's"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("undo_changes") into tReply
   TestAssert "the user is still asked, says no, and their change stays", TestIsError(tReply) and the title of tStack is "The user's" \
         and mcbTestAsked() contains "Undo"
end TestNotAskingStillAsksBeforeUndoingTheUsersChanges

-- Not shown to anyone, a run is not held to what fits in the question
on TestNotAskingLetsALongRunThrough
   local tReply, tStack, tCode
   TestStart
   put TestUserStack() into tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   mcbSetUnasked true
   put "set the cLong of this stack to 1" into tCode
   repeat 1000
      put "\nset the cLong of this stack to the cLong of this stack + 1" after tCode
   end repeat
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & kUserStack & "`,`code`:`" & tCode & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "it runs", not TestIsError(tReply) and the cLong of tStack is 1001
   if there is a file mcbUnaskedLogPath() then
      delete file mcbUnaskedLogPath()
   end if
end TestNotAskingLetsALongRunThrough

-- Stopping the bridge puts asking back on, and a bridge with no asker
-- (no IDE to answer) refuses a run whatever was set
on TestNotAskingEndsWithTheBridgeAndNeedsAnAsker
   local tReply
   TestStart
   mcbSetUnasked true
   mcbServerStop
   TestAssert "stopping puts asking back on", not mcbIsUnasked()
   get mcbServerStart(TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.xtalkassistant", empty, sInfoFile)
   mcbSetUnasked true
   put TestCall("run_code", "{`code`:`put 6 * 7`}") into tReply
   TestAssert "with no asker, a run is refused", TestIsError(tReply) and not (TestText(tReply) contains "42")
   mcbSetUnasked "yes"
   TestAssert "only true turns asking off", not mcbIsUnasked()
end TestNotAskingEndsWithTheBridgeAndNeedsAnAsker

-- set_asking: Claude can put the question back on at once, but turning it
-- off is the user's answer in a window, which a no ends
on TestSetAskingNeedsTheUsersYes
   local tReply
   TestStart
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("set_asking", "{`ask`:false}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the user is asked, says no, and asking stays on", TestIsError(tReply) and not mcbIsUnasked() \
         and mcbTestAsked() contains "stop asking"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("set_asking", "{`ask`:false}") into tReply
   TestAssert "says yes, and asking is off", not TestIsError(tReply) and mcbIsUnasked()
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("run_code", "{`code`:`put 6 * 7`}") into tReply
   TestAssert "so a run goes ahead", not TestIsError(tReply) and TestText(tReply) contains "42"
   put TestCall("set_asking", "{`ask`:true}") into tReply
   TestAssert "ask true puts asking back on", not TestIsError(tReply) and not mcbIsUnasked()
   put TestCall("run_code", "{`code`:`put 6 * 7`}") into tReply
   TestAssert "and the next run is asked about, and a no stops it", TestIsError(tReply) and not (TestText(tReply) contains "42")
   put TestCall("set_asking", "{`ask`:`no`}") into tReply
   TestAssert "ask is only true or false", TestIsError(tReply) and not mcbIsUnasked()
   if there is a file mcbUnaskedLogPath() then
      delete file mcbUnaskedLogPath()
   end if
end TestSetAskingNeedsTheUsersYes

on TestSetAskingIsRefusedOnTheWeb
   local tReply
   TestStartLink
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestLinkCall("set_asking", "{`ask`:false}") into tReply
   TestAssert "the web IDE always asks", TestIsError(tReply) and not mcbIsUnasked()
end TestSetAskingIsRefusedOnTheWeb

-- A real socket from this engine to the bridge in it: the request goes
-- out, the answer comes back as one line
on TestOverASocket
   local tSocket, tStart
   TestStart
   put "127.0.0.1:" & mcbServerPort() into tSocket
   open socket to tSocket
   write textEncode("{" & quote & "id" & quote & ":5," & quote & "token" & quote & ":" & quote & TestToken() & quote & "," & \
         quote & "method" & quote & ":" & quote & "hello" & quote & "}" & numToChar(10), "UTF-8") to socket tSocket
   put empty into sReply
   read from socket tSocket until numToChar(10) with message "TestReplyRead"
   put the milliseconds into tStart
   repeat while sReply is empty and the milliseconds - tStart < 10000
      wait 20 milliseconds with messages
   end repeat
   TestDiagnostic sReply
   TestAssert "one line comes back", the last char of sReply is numToChar(10)
   TestAssert "it is the answer", xtaJsonText(xtaJsonMember(xtaJsonParse(line 1 of textDecode(sReply, "UTF-8")), "ok")) is "true"
   TestAssert "one client", mcbServerClients() is 1
   close socket tSocket
end TestOverASocket

on TestReplyRead pSocket, pData
   put pData into sReply
end TestReplyRead

--------------------------------------------------------------------------------
-- End to end: the real MCP server (mcp/server.js, run by Node) against
-- this side over its socket, as Claude's client talks to them: the
-- server finds the bridge's file, says hello with the token, lists the
-- tools, sends a call, and answers early with pending_result while the
-- user is still being asked, then gives the result when it comes

local sServerOut

on TestTheRealServerEndToEnd
   local tNode, tProcess, tReply, tStack, tRelay, tAt, tNumber
   if the platform is "Win32" then
      -- where.exe by its full path: a PATH without System32 (seen on a
      -- user's PC) still finds node, but not where
      if $SystemRoot is not empty and there is a file ($SystemRoot & "/System32/where.exe") then
         put line 1 of shell(quote & $SystemRoot & "\System32\where.exe" & quote && "node") into tNode
      else
         put line 1 of shell("where node") into tNode
      end if
      replace numToChar(13) with empty in tNode
      if tNode is not empty and there is not a file tNode then
         put empty into tNode
      end if
   else if the platform is "macos" or the platform contains "linux" then
      put line 1 of shell("command -v node") into tNode
   else
      TestSkip "the real server end to end", "a shell to find Node in"
      exit TestTheRealServerEndToEnd
   end if
   if tNode is empty then
      TestSkip "the real server end to end", "Node is not installed"
      exit TestTheRealServerEndToEnd
   end if
   TestStart
   put TestUserStack() into tStack
   put sInfoFile into $OXT_MCP_BRIDGE_FILE
   put "300" into $OXT_MCP_ANSWER_WAIT_MS
   -- An engine before #342 writes to a process two bytes a character on
   -- Linux and macOS (seen 2026-11-04 on rc.6.13), so a relay drops the
   -- zero bytes on the way in: the requests are ASCII, and it passes the
   -- UTF-8 a fixed engine writes through as it is. The server itself is
   -- run as it ships.
   put specialFolderPath("temporary") & "/mcbtest-relay-" & the milliseconds & ".js" into tRelay
   put "const child = require('child_process').spawn(process.execPath, [process.argv[2]], { stdio: ['pipe', 'inherit', 'inherit'] });" & numToChar(10) & \
         "process.stdin.on('data', (d) => child.stdin.write(Buffer.from(d.toString('latin1').replace(/\u0000/g, ''), 'latin1')));" & numToChar(10) & \
         "process.stdin.on('end', () => child.stdin.end());" & numToChar(10) & \
         "child.on('exit', (code) => process.exit(code || 0));" & numToChar(10) into url ("binfile:" & tRelay)
   put tNode && quote & tRelay & quote && quote & TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.mcpbridge/mcp/server.js" & quote into tProcess
   open process tProcess for binary update
   TestAssert "the server starts", the result is empty
   put empty into sServerOut
   TestServerSend tProcess, "{`jsonrpc`:`2.0`,`id`:1,`method`:`initialize`,`params`:{`protocolVersion`:`2025-06-18`,`capabilities`:{},`clientInfo`:{`name`:`mcbtest`,`version`:`1`}}}"
   put TestServerReply(tProcess, 1) into tReply
   TestAssert "it answers initialize", tReply contains "serverInfo"
   TestServerSend tProcess, "{`jsonrpc`:`2.0`,`method`:`notifications/initialized`}"
   TestServerSend tProcess, "{`jsonrpc`:`2.0`,`id`:2,`method`:`tools/list`}"
   put TestServerReply(tProcess, 2) into tReply
   TestAssert "it lists the tools", tReply contains (quote & "close_stack" & quote) and tReply contains (quote & "pending_result" & quote)
   TestServerSend tProcess, "{`jsonrpc`:`2.0`,`id`:3,`method`:`tools/call`,`params`:{`name`:`read_stack`,`arguments`:{`stack`:`" & kUserStack & "`}}}"
   put TestServerReply(tProcess, 3) into tReply
   TestDiagnostic tReply
   TestAssert "a call reaches this side with the token and comes back", tReply contains ("Stack \" & quote & kUserStack) \
         and not (tReply contains (quote & "isError" & quote & ":true"))
   -- The user takes a while to answer: the server answers first, and
   -- pending_result gives what the run gave once they said yes
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with "slow"
   TestServerSend tProcess, "{`jsonrpc`:`2.0`,`id`:4,`method`:`tools/call`,`params`:{`name`:`run_code`,`arguments`:{`code`:`put 6 * 7`}}}"
   put TestServerReply(tProcess, 4) into tReply
   TestDiagnostic tReply
   TestAssert "a call waiting for the user is answered early", tReply contains "Not done yet" and tReply contains "pending_result"
   -- The number the answer gives, which is the server's own, not the id
   put offset("pending_result with request ", tReply) into tAt
   put word 1 of (char (tAt + 28) to (tAt + 40) of tReply) into tNumber
   TestAssert "it says which number to ask for", tAt > 0 and tNumber is an integer
   TestServerSend tProcess, "{`jsonrpc`:`2.0`,`id`:5,`method`:`tools/call`,`params`:{`name`:`pending_result`,`arguments`:{`request`:" & tNumber & ",`wait_seconds`:10}}}"
   put TestServerReply(tProcess, 5) into tReply
   TestDiagnostic tReply
   TestAssert "pending_result gives the run's result", tReply contains "42" and not (tReply contains (quote & "isError" & quote & ":true"))
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   close process tProcess
   delete file tRelay
   put empty into $OXT_MCP_ANSWER_WAIT_MS
   put empty into $OXT_MCP_BRIDGE_FILE
end TestTheRealServerEndToEnd

private command TestServerSend pProcess, pJson
   replace "`" with quote in pJson
   -- One encode for the whole line: data joined to text is text again,
   -- which a binary write would send two bytes a character
   write textEncode(pJson & numToChar(10), "UTF-8") to process pProcess
end TestServerSend

-- The server's answer to request pId: read while this side keeps serving
-- its socket, as the IDE does (a read from a process alone does not)
private function TestServerReply pProcess, pId
   local tStart, tLine, tAt
   put the milliseconds into tStart
   repeat while the milliseconds - tStart < 20000
      wait 20 milliseconds with messages
      read from process pProcess until numToChar(10) in 10 milliseconds
      put it after sServerOut
      repeat while numToChar(10) is in sServerOut
         put offset(numToChar(10), sServerOut) into tAt
         put textDecode(char 1 to tAt - 1 of sServerOut, "UTF-8") into tLine
         delete char 1 to tAt of sServerOut
         if tLine contains (quote & "id" & quote & ":" & pId & ",") or tLine contains (quote & "id" & quote & ":" & pId & "}") then
            return tLine
         end if
      end repeat
   end repeat
   return empty
end TestServerReply

--------------------------------------------------------------------------------
-- The web IDE's link

private command TestStartLink
   get mcbLinkStart(TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.xtalkassistant", \
         the long id of stack "mcbTestIDE")
end TestStartLink

-- A call as the web IDE's page hands it on: no token
private function TestLinkCall pTool, pArgumentsJson
   if pArgumentsJson is empty then
      put "{}" into pArgumentsJson
   end if
   replace "`" with quote in pArgumentsJson
   return xtaJsonParse(mcbLinkHandle("{" & quote & "id" & quote & ":9," & quote & "method" & quote & ":" & quote & "call" & quote & "," & \
         quote & "tool" & quote & ":" & quote & pTool & quote & "," & quote & "arguments" & quote & ":" & pArgumentsJson & "}"))
end TestLinkCall

on TestTheLinkAnswersWithoutAToken
   local tReply, tStack
   TestStartLink
   TestAssert "it is on", mcbLinkIsOn()
   TestAssert "no port, no file", mcbServerPort() is empty and there is not a file sInfoFile
   put xtaJsonParse(mcbLinkHandle("{" & quote & "id" & quote & ":1," & quote & "method" & quote & ":" & quote & "hello" & quote & "}")) into tReply
   TestAssert "hello, with no token", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true" \
         and xtaJsonText(xtaJsonMember(tReply, "protocol")) is 1 and xtaJsonText(xtaJsonMember(tReply, "id")) is 1
   put TestUserStack() into tStack
   put TestLinkCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Added`}]}") into tReply
   TestDiagnostic xtaJsonText(xtaJsonMember(tReply, "text"))
   TestAssert "a change is made", not TestIsError(tReply) and there is a button "Added" of tStack
   put TestLinkCall("list_stacks") into tReply
   TestAssert "a reading tool", not TestIsError(tReply) and TestText(tReply) contains kUserStack
   put xtaJsonParse(mcbHandleLine("{" & quote & "id" & quote & ":2," & quote & "method" & quote & ":" & quote & "hello" & quote & "}")) into tReply
   TestAssert "a line from a socket still needs a token", xtaJsonText(xtaJsonMember(tReply, "ok")) is "false"
   put xtaJsonParse(mcbLinkHandle("not json")) into tReply
   TestAssert "not JSON", xtaJsonText(xtaJsonMember(tReply, "ok")) is "false"
   mcbLinkStop
   TestAssert "it is off", not mcbLinkIsOn()
   put mcbLinkHandle("{" & quote & "id" & quote & ":3," & quote & "method" & quote & ":" & quote & "hello" & quote & "}") into tReply
   TestAssert "nothing is answered once stopped", tReply contains (quote & "ok" & quote & ":false") and tReply contains "turned off"
end TestTheLinkAnswersWithoutAToken

-- Without the assistant's files the link does not come on, and its caller
-- hears why (where a throw inside a catch is lost, as in LiveCode 9.6.3 and
-- HyperXTalk, it came on with nothing behind it)
on TestTheLinkIsNotOnWithoutItsFiles
   local tError
   try
      get mcbLinkStart(TestGetIDERepositoryPath() & "/Extensions/no-such-folder", the long id of stack "mcbTestIDE")
   catch tError
   end try
   TestDiagnostic tError
   TestAssert "the caller is told", tError contains "files are not in"
   TestAssert "and the link is off", not mcbLinkIsOn()
   TestStartLink
   TestAssert "with its files it comes on", mcbLinkIsOn()
   mcbLinkStop
end TestTheLinkIsNotOnWithoutItsFiles

on TestTheLinkAndTheServerAreNeverOnTogether
   local tError
   TestStartLink
   try
      TestStart
   catch tError
   end try
   TestAssert "the server does not start while the link is on", tError is not empty and mcbServerPort() is empty
   mcbLinkStop
   put empty into tError
   TestStart
   try
      TestStartLink
   catch tError
   end try
   TestAssert "the link does not start while the server is on", tError is not empty and not mcbLinkIsOn()
   TestAssert "the server is still on", mcbServerPort() is not empty
end TestTheLinkAndTheServerAreNeverOnTogether

on TestTheLinkAsksBeforeARun
   local tReply
   TestStartLink
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestLinkCall("run_code", "{`code`:`put 6 * 7`}") into tReply
   TestAssert "asked, refused, it does not run", TestIsError(tReply) and not (TestText(tReply) contains "42") \
         and mcbTestAsked() contains "run code"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestLinkCall("run_code", "{`code`:`put 6 * 7`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "allowed, it runs", not TestIsError(tReply) and TestText(tReply) contains "42"
end TestTheLinkAsksBeforeARun

-- The page's connection closed (or was made again) while the user was
-- asked: their yes reaches no one, so nothing runs and they are told
on TestAYesAfterTheLinkWasLostDoesNothing
   local tReply
   TestStartLink
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with "lose"
   put TestLinkCall("run_code", "{`code`:`put 6 * 7`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "nothing ran", TestIsError(tReply) and not (TestText(tReply) contains "42")
   -- Told once the call is over: told during it, the notice held the
   -- bridge busy until the user closed it
   TestAssert "not told while the call goes on", not (mcbTestAsked() contains "too late")
   wait 50 milliseconds with messages
   TestAssert "the user was told", mcbTestAsked() contains "too late"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestLinkCall("run_code", "{`code`:`put 6 * 7`}") into tReply
   TestAssert "the next request, on the new connection, runs", not TestIsError(tReply) and TestText(tReply) contains "42"
end TestAYesAfterTheLinkWasLostDoesNothing

-- A line of a request as the MCP server sends it, with the token
private function TestRequestLine pMethod, pTool, pArgumentsJson
   if pArgumentsJson is empty then
      put "{}" into pArgumentsJson
   end if
   replace "`" with quote in pArgumentsJson
   return "{" & quote & "id" & quote & ":9," & quote & "token" & quote & ":" & quote & TestToken() & quote & "," & \
         quote & "method" & quote & ":" & quote & pMethod & quote & "," & quote & "tool" & quote & ":" & quote & pTool & quote & "," & \
         quote & "arguments" & quote & ":" & pArgumentsJson & "}"
end TestRequestLine

-- What the bridge waits for: nothing, then the user's answer to its
-- question, which a status and a call refused as busy both say, while
-- the tools that unblock still answer
on TestTheStatusSaysWhatItWaitsFor
   local tReply, tReplies
   global gMcbTestDuringAsk, gMcbTestDuringReply
   TestStart
   put xtaJsonParse(mcbHandleLine(TestRequestLine("status"))) into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a status, not busy", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true" and xtaJsonText(xtaJsonMember(tReply, "busy")) is "false" \
         and TestText(tReply) contains "not busy"
   TestAssert "and not asking", xtaJsonText(xtaJsonMember(tReply, "asking")) is "false"
   -- While the user is asked before a run: a status, a call, and one that
   -- unblocks, each read inside the question as the engine reads them
   put TestRequestLine("status") & return & TestRequestLine("call", "list_stacks") & return & \
         TestRequestLine("call", "stop_paused_script") into gMcbTestDuringAsk
   put empty into gMcbTestDuringReply
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("run_code", "{`code`:`put 6 * 7`}") into tReply
   put empty into gMcbTestDuringAsk
   put gMcbTestDuringReply into tReplies
   TestDiagnostic tReplies
   put xtaJsonParse(line 1 of tReplies) into tReply
   TestAssert "the status names the question", xtaJsonText(xtaJsonMember(tReply, "busy")) is "true" \
         and TestText(tReply) contains "waiting for the user to answer its question" and TestText(tReply) contains "Claude asks to run code."
   TestAssert "and says it is asking (the server answers the call early)", xtaJsonText(xtaJsonMember(tReply, "asking")) is "true"
   put xtaJsonParse(line 2 of tReplies) into tReply
   TestAssert "a call is refused as busy, and told why", xtaJsonText(xtaJsonMember(tReply, "ok")) is "false" \
         and xtaJsonText(xtaJsonMember(tReply, "error")) contains "still busy" \
         and xtaJsonText(xtaJsonMember(tReply, "error")) contains "Claude asks to run code."
   put xtaJsonParse(line 3 of tReplies) into tReply
   TestAssert "stop_paused_script answers while it waits", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true" and TestText(tReply) contains "nothing to stop"
   put xtaJsonParse(mcbHandleLine(TestRequestLine("status"))) into tReply
   TestAssert "and once answered, not busy", TestText(tReply) contains "not busy"
end TestTheStatusSaysWhatItWaitsFor

-- The tools for what holds a call up, with nothing holding it up
on TestNothingPausedAndNoDialog
   local tReply
   TestStart
   put TestCall("stop_paused_script") into tReply
   TestAssert "nothing to stop", not TestIsError(tReply) and TestText(tReply) contains "nothing to stop"
   put TestCall("answer_dialog", "{`button`:`OK`}") into tReply
   TestAssert "no dialog to answer", TestIsError(tReply) and TestText(tReply) contains "No dialog is open"
end TestNothingPausedAndNoDialog

-- Sends the bridge the call pTool on pSocket, with the id pId, and reads on
private command TestSendCall pSocket, pId, pTool, pArguments
   replace "`" with quote in pArguments
   write textEncode("{" & quote & "id" & quote & ":" & pId & "," & quote & "token" & quote & ":" & quote & TestToken() & quote & "," & \
         quote & "method" & quote & ":" & quote & "call" & quote & "," & quote & "tool" & quote & ":" & quote & pTool & quote & "," & \
         quote & "arguments" & quote & ":" & pArguments & "}" & numToChar(10), "UTF-8") to socket pSocket
end TestSendCall

-- A run whose code leaves every handler with exit to top (many stacks do
-- where the user cancels) is answered as any other, at once, with what it
-- had put. It never came back to the bridge: the call was answered for
-- only when the next request came, with nothing of the run in it.
on TestARunThatExitsToTopIsAnswered
   local tSocket, tStart, tReply
   TestStart
   mcbSetUnasked true
   put "127.0.0.1:" & mcbServerPort() into tSocket
   open socket to tSocket
   put empty into sReply
   TestSendCall tSocket, 9, "run_code", "{`code`:`put 42\nexit to top\nput 43`}"
   read from socket tSocket until numToChar(10) with message "TestReplyRead"
   put the milliseconds into tStart
   repeat while sReply is empty and the milliseconds - tStart < 10000
      wait 20 milliseconds with messages
   end repeat
   TestDiagnostic sReply
   put xtaJsonParse(line 1 of textDecode(sReply, "UTF-8")) into tReply
   TestAssert "the run is answered, with no other request", xtaJsonText(xtaJsonMember(tReply, "id")) is "9" and xtaJsonText(xtaJsonMember(tReply, "isError")) is "false"
   TestAssert "it says that the code left, and what it put", TestText(tReply) contains "exit to top" and TestText(tReply) contains "42" and not (TestText(tReply) contains "43")
   put xtaJsonParse(mcbHandleLine(TestRequestLine("status"))) into tReply
   TestAssert "and the bridge is not busy", TestText(tReply) contains "not busy"
   mcbSetUnasked false
   close socket tSocket
end TestARunThatExitsToTopIsAnswered

-- Puts a script in front that leaves every handler that is running when
-- the IDE is told of a change (true), or takes it away (false)
private command TestListenerThatLeaves pOn
   if pOn then
      create invisible stack "mcbTestListener"
      set the _ideoverride of stack "mcbTestListener" to true
      set the script of stack "mcbTestListener" to "on ideMessageSend" & return & "exit to top" & return & "end ideMessageSend"
      insert the script of stack "mcbTestListener" into front
   else if there is a stack "mcbTestListener" then
      remove the script of stack "mcbTestListener" from front
      delete stack "mcbTestListener"
   end if
end TestListenerThatLeaves

-- A call can still be left: a script that hears of what a tool did leaves
-- every handler with exit to top, the bridge's with it, and the call never
-- comes back. Every later call was refused as busy then, until the bridge
-- was turned off. The next request finds the call ended, answers it on its
-- socket, and is carried out itself.
on TestACallThatExitsToTopIsAnsweredFor
   local tSocket, tStart, tReply
   TestStart
   put TestUserStack() into tReply
   TestListenerThatLeaves true
   put "127.0.0.1:" & mcbServerPort() into tSocket
   open socket to tSocket
   put empty into sReply
   TestSendCall tSocket, 9, "make_changes", "{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`New`}]}"
   read from socket tSocket until numToChar(10) with message "TestReplyRead"
   -- (the change is made, and leaves its socket's handler with it)
   put the milliseconds into tStart
   repeat while the milliseconds - tStart < 1500
      wait 20 milliseconds with messages
   end repeat
   TestListenerThatLeaves false
   TestAssert "the change was made", there is a button "New" of card 1 of stack kUserStack
   TestAssert "the call gave no answer of its own", sReply is empty
   put TestCall("list_changes") into tReply
   TestDiagnostic xtaJsonText(xtaJsonMember(tReply, "error")) & TestText(tReply)
   TestAssert "the next call is carried out, not refused as busy", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true"
   TestAssert "and has the change, to undo", TestText(tReply) contains "Applied 1 change"
   put the milliseconds into tStart
   repeat while sReply is empty and the milliseconds - tStart < 10000
      wait 20 milliseconds with messages
   end repeat
   TestDiagnostic sReply
   put xtaJsonParse(line 1 of textDecode(sReply, "UTF-8")) into tReply
   TestAssert "the call that ended is answered for, on its socket", xtaJsonText(xtaJsonMember(tReply, "id")) is "9" \
         and xtaJsonText(xtaJsonMember(tReply, "isError")) is "true" and TestText(tReply) contains "exit to top" and TestText(tReply) contains "list_changes"
   put xtaJsonParse(mcbHandleLine(TestRequestLine("status"))) into tReply
   TestAssert "and the bridge is not busy", TestText(tReply) contains "not busy"
   close socket tSocket
end TestACallThatExitsToTopIsAnsweredFor

-- A stack imported from HyperCard names its controls as HyperCard did
-- (hcAddressing): "card button", "bkgnd field". They are buttons and
-- fields, not cards.
on TestHyperCardAddressingLabels
   local tStack, tReply, tGroup
   TestStart
   put TestUserStack() into tStack
   set the script of button "Go" of tStack to "on mouseUp" & return & "  doThing 1" & return & "end mouseUp"
   create group "Bg" in card 1 of tStack
   put the long id of group "Bg" of card 1 of tStack into tGroup
   create button "Shared" in tGroup
   set the script of button "Shared" of tGroup to "on mouseUp" & return & "  doThing 2" & return & "end mouseUp"
   set the backgroundBehavior of tGroup to true
   create card in tStack
   create card in tStack
   put TestCall("search_scripts", "{`text`:`doThing`}") into tReply
   TestAssert "without hcAddressing, as before", TestText(tReply) contains ("the button" && quote & "Shared" & quote) \
         and TestText(tReply) contains "Found in 2 lines"
   set the hcAddressing of tStack to true
   TestAssert "names are HyperCard's here", word 1 of the name of button "Go" of card 1 of tStack is "card"
   put TestCall("search_scripts", "{`text`:`doThing`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a card button is a button", TestText(tReply) contains ("the button" && quote & "Go" & quote) \
         and not (TestText(tReply) contains ("the card" && quote & "Go" & quote))
   -- The long id of a background's control names the stack's current
   -- card whichever card it is reached from, so it is listed once
   TestAssert "a background's button is a background button, listed once", \
         TestText(tReply) contains ("the background button" && quote & "Shared" & quote) \
         and TestText(tReply) contains "Found in 2 lines"
end TestHyperCardAddressingLabels

-- A run on the stack whose own code fails gives the engine's error and
-- its line: it said only "it stopped at an error."
on TestARunOnTheStackGivesItsError
   local tReply, tStack
   TestStart
   put TestUserStack() into tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("run_code", "{`code`:`put 1 into tA\nput fld \`Account\``,`where`:`stack`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "an error, with its line", TestIsError(tReply) and TestText(tReply) contains "it stopped at an error." \
         and TestText(tReply) contains "line 2 of the code"
   TestAssert "and the line", TestText(tReply) contains (">2: put fld" && quote & "Account" & quote)
end TestARunOnTheStackGivesItsError

-- HyperCard stacks: a stack's file, and a disk image listed and then a
-- stack of it imported, with messages locked (the IDE's import; here a
-- stand-in for it, as the IDE is not loaded)
on TestImportHyperCard
   local tReply, tStack
   TestStart
   put TestCall("import_hypercard", "{`file`:`/no/such/file`}") into tReply
   TestAssert "no file", TestIsError(tReply) and TestText(tReply) contains "There is no file"
   put TestCall("import_hypercard", "{`file`:`" & TestGetInputFile("hypercard/TestCardsBackgrounds.stack") & "`}") into tReply
   TestAssert "without the IDE's HyperCard libraries, nothing", TestIsError(tReply) and TestText(tReply) contains "not loaded"
   start using stack (TestGetIDERepositoryPath() & "/Toolset/libraries/revhypercarddiskimagelibrary.livecodescript")
   put TestCall("import_hypercard", "{`file`:`" & TestGetInputFile("hypercard/TestCardsBackgrounds.stack") & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a stack's file", not TestIsError(tReply) and TestText(tReply) contains "Imported" and TestText(tReply) contains "The summary of"
   put TestCall("import_hypercard", "{`file`:`" & TestGetInputFile("hypercard/forks/Stacks.dc42") & "`,`list`:true}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a disk image's stacks", not TestIsError(tReply) and TestText(tReply) contains "The HyperCard stacks on the disk image"
   put TestCall("import_hypercard", "{`file`:`" & TestGetInputFile("hypercard/forks/Stacks.dc42") & "`,`stack_path`:`No:Such`}") into tReply
   TestAssert "a stack the image has not", TestIsError(tReply) and TestText(tReply) contains "has no stack"
   put TestCall("import_hypercard", "{`file`:`" & TestGetInputFile("hypercard/forks/Stacks.dc42") & "`}") into tReply
   TestAssert "an image with no stack_path lists, and imports nothing", not TestIsError(tReply) and TestText(tReply) contains "Nothing was imported"
   -- an HFS+ volume (here the HFS one with its signature changed) is a
   -- disk image the library does not read, not "not a disk image"
   local tData, tFile
   put url ("binfile:" & TestGetInputFile("hypercard/forks/Stacks.hfs")) into tData
   put "H+" into byte 1025 to 1026 of tData
   put the temporary folder & "/mcb-test-hfsplus-" & the milliseconds & ".hfs" into tFile
   put tData into url ("binfile:" & tFile)
   put TestCall("import_hypercard", "{`file`:`" & tFile & "`,`list`:true}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "an HFS+ volume, listed", TestIsError(tReply) and TestText(tReply) contains "The disk image cannot be read: an HFS+ volume"
   put TestCall("import_hypercard", "{`file`:`" & tFile & "`}") into tReply
   TestAssert "an HFS+ volume, imported", TestIsError(tReply) and TestText(tReply) contains "The disk image cannot be read: an HFS+ volume"
   delete file tFile
   -- After a HyperCard stack was imported, the engine no longer finds the
   -- handlers of this script that it had not called before, and a dispatch
   -- to it comes back unhandled (seen here; the cause is not known, and
   -- the bridge's own handlers are found as before). So the runner's
   -- TestTearDown does not run after this test, and what the test made
   -- (TestTeardown) is removed here, by statements alone
   local tFolder, tName
   mcbServerStop
   mcbLinkStop
   set the itemDelimiter to slash
   put item 1 to -2 of sInfoFile into tFolder
   repeat for each line tName in files(tFolder)
      delete file (tFolder & slash & tName)
   end repeat
   delete folder tFolder
end TestImportHyperCard

--------------------------------------------------------------------------------
-- Which server.js, and a call that came too late

-- Beside the bridge's file, a file names the server.js of this plugin's
-- folder: the MCP server Claude's app runs, which may be an old copy,
-- serves from it (server.js's installedServer)
on TestTheBridgeNamesItsOwnServer
   local tFile, tNote, tServer
   TestStart
   put sInfoFile into tFile
   delete char -5 to -1 of tFile
   put "-server.json" after tFile
   TestAssert "the file is beside the bridge's", there is a file tFile
   put xtaJsonParse(textDecode(url ("binfile:" & tFile), "UTF-8")) into tNote
   put xtaJsonText(xtaJsonMember(tNote, "server")) into tServer
   TestDiagnostic tServer
   TestAssert "it names the server.js of the plugin's folder", tServer ends with "/org.openxtalk.plugin.mcpbridge/mcp/server.js" \
         and there is a file tServer
   mcbServerStop
   TestAssert "and stays when the bridge is turned off", there is a file tFile and there is not a file sInfoFile
end TestTheBridgeNamesItsOwnServer

-- A call's "until" is when the server stops waiting for it: read after
-- that (the engine was held up meanwhile), it does nothing
on TestACallThatCameTooLateDoesNothing
   local tLine, tReply, tLate
   TestStart
   put "{" & quote & "id" & quote & ":" & quote & "0a1b2c3d4e5f-7" & quote & "," & quote & "token" & quote & ":" & quote & TestToken() & quote & "," & \
         quote & "method" & quote & ":" & quote & "call" & quote & "," & quote & "tool" & quote & ":" & quote & "make_changes" & quote & "," & \
         quote & "until" & quote & ":@UNTIL@," & quote & "arguments" & quote & ":{" & quote & "changes" & quote & ":[{" & \
         quote & "action" & quote & ":" & quote & "create" & quote & "," & quote & "kind" & quote & ":" & quote & "stack" & quote & "," & \
         quote & "name" & quote & ":" & quote & "mcbTestLate" & quote & "}]}}" into tLine
   put tLine into tLate
   replace "@UNTIL@" with (the milliseconds - 1000) in tLate
   put xtaJsonParse(mcbHandleLine(tLate)) into tReply
   TestDiagnostic xtaJsonText(xtaJsonMember(tReply, "error"))
   TestAssert "refused, with its id", xtaJsonText(xtaJsonMember(tReply, "ok")) is "false" \
         and xtaJsonText(xtaJsonMember(tReply, "error")) contains "stopped waiting" \
         and xtaJsonText(xtaJsonMember(tReply, "id")) is "0a1b2c3d4e5f-7"
   TestAssert "and nothing was made", there is not a stack "mcbTestLate"
   replace "@UNTIL@" with (the milliseconds + 60000) in tLine
   put xtaJsonParse(mcbHandleLine(tLine)) into tReply
   TestAssert "in time, it is carried out", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true" and there is a stack "mcbTestLate"
   delete stack "mcbTestLate"
end TestACallThatCameTooLateDoesNothing

--------------------------------------------------------------------------------
-- set_script_from_file

private function TestScriptFile pText
   local tFile
   put specialFolderPath("temporary") & "/mcbtest-script-" & the milliseconds & "-" & random(100000) & ".livecodescript" into tFile
   put textEncode(pText, "UTF-8") into url ("binfile:" & tFile)
   return tFile
end TestScriptFile

on TestSetScriptFromAFile
   local tStack, tFile, tText, tReply, tHex, tDetails, tBefore
   TestStart
   put TestUserStack() into tStack
   set the script of tStack to "on mouseUp" & return & "end mouseUp"
   put the script of tStack into tBefore
   -- As a script-only stack's file is: its first line names the stack, its
   -- line ends are Windows's, and it uses a name it does not declare
   put "script " & quote & "Harness" & quote & crlf & "on TestMe" & crlf & "   put 5 into undeclaredThing" & crlf & \
         "   return undeclaredThing * 2" & crlf & "end TestMe" & crlf into tText
   put TestScriptFile(tText) into tFile
   get binaryDecode("H*", messageDigest(textEncode(tText, "UTF-8"), "SHA-256"), tHex)
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("set_script_from_file", "{`stack`:`" & kUserStack & "`,`file`:`" & tFile & "`}") into tReply
   TestDiagnostic TestText(tReply)
   put mcbTestAskedDetails() into tDetails
   TestAssert "asked, with the file, its digest and its text", mcbTestAsked() contains "set a script from a file" \
         and tDetails contains tFile and tDetails contains tHex and tDetails contains "put 5 into undeclaredThing"
   TestAssert "refused, nothing is set", TestIsError(tReply) and the script of tStack is tBefore
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("set_script_from_file", "{`stack`:`" & kUserStack & "`,`file`:`" & tFile & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "allowed, the script is the file's", not TestIsError(tReply) and line 2 of the script of tStack is "on TestMe" \
         and the number of lines of the script of tStack is 5
   TestAssert "its first line is left empty, and said so", line 1 of the script of tStack is empty and TestText(tReply) contains "names a script-only stack"
   TestAssert "its line ends are the engine's", numToChar(13) is not in the script of tStack
   TestAssert "the answer has the digest, and that nothing ran", TestText(tReply) contains tHex and TestText(tReply) contains "Nothing ran"
   dispatch "TestMe" to tStack
   TestAssert "a script the engine takes is taken, undeclared names and all", the result is 10
   put TestCall("undo_changes") into tReply
   TestAssert "and undone", not TestIsError(tReply) and the script of tStack is tBefore
   delete file tFile
   -- A control, by its id
   put TestScriptFile("on mouseUp" & return & "   beep" & return & "end mouseUp" & return) into tFile
   put TestCall("set_script_from_file", "{`stack`:`" & kUserStack & "`,`id`:" & the short id of button "Go" of tStack & ",`file`:`" & tFile & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a control's script", not TestIsError(tReply) and line 2 of the script of button "Go" of tStack contains "beep" \
         and TestText(tReply) contains "button"
   delete file tFile
   -- What make_changes checks is as it was: code the model wrote must
   -- declare its names
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`set`,`object`:`stack`,`script`:`on TestMe\n   put 5 into undeclaredThing\nend TestMe`}]}") into tReply
   TestAssert "make_changes still refuses a name that is not declared", TestIsError(tReply) and TestText(tReply) contains "explicitVariables"
end TestSetScriptFromAFile

-- The question is open for as long as the user takes. The stack whose
-- script is set is the one the question was about, also when the call
-- named none and another stack has come to the front meanwhile: its ids
-- can be the same ones
on TestSetScriptFromAFileKeepsTheStackAskedAbout
   global gMcbTestGoDuringAsk
   local tStack, tOther, tFile, tReply, tBefore, tOtherBefore
   TestStart
   create stack "mcbTestOtherStack"
   put the long id of stack "mcbTestOtherStack" into tOther
   set the rect of tOther to "120,120,420,320"
   set the script of tOther to "on mouseUp" & return & "   -- the other stack's" & return & "end mouseUp"
   put the script of tOther into tOtherBefore
   go stack "mcbTestOtherStack"
   put TestUserStack() into tStack
   set the script of tStack to "on mouseUp" & return & "end mouseUp"
   put the script of tStack into tBefore
   put TestScriptFile("on TestMe" & return & "   return 3" & return & "end TestMe" & return) into tFile
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put "mcbTestOtherStack" into gMcbTestGoDuringAsk
   put TestCall("set_script_from_file", "{`file`:`" & tFile & "`}") into tReply
   put empty into gMcbTestGoDuringAsk
   TestDiagnostic TestText(tReply)
   TestAssert "the other stack came to the front while the question was open", the short name of the topStack is "mcbTestOtherStack"
   TestAssert "asked about the stack the user was working on", mcbTestAskedDetails() contains kUserStack \
         and not (mcbTestAskedDetails() contains "mcbTestOtherStack")
   TestAssert "that stack's script is set", not TestIsError(tReply) and line 1 of the script of tStack is "on TestMe" \
         and TestText(tReply) contains kUserStack
   TestAssert "the stack in front is left as it was", the script of tOther is tOtherBefore
   -- Gone while the question was open: nothing is set anywhere
   put "mcbTestOtherStack" into gMcbTestGoDuringAsk
   put the script of tStack into tBefore
   go stack kUserStack
   put the short id of button "Go" of tStack into tReply
   put "{`id`:" & tReply & ",`file`:`" & tFile & "`}" into tReply
   dispatch "mcbTestDeleteDuringAsk" to stack "mcbTestIDE" with the long id of button "Go" of tStack
   put TestCall("set_script_from_file", tReply) into tReply
   put empty into gMcbTestGoDuringAsk
   TestDiagnostic TestText(tReply)
   TestAssert "a control deleted meanwhile: nothing is changed, and it says so", TestIsError(tReply) \
         and TestText(tReply) contains "no longer there" and the script of tStack is tBefore and the script of tOther is tOtherBefore
   delete file tFile
   delete stack "mcbTestOtherStack"
end TestSetScriptFromAFileKeepsTheStackAskedAbout

on TestSetScriptFromAFileRefusals
   local tStack, tFile, tReply, tBefore
   TestStart
   put TestUserStack() into tStack
   set the script of tStack to "on mouseUp" & return & "end mouseUp"
   put the script of tStack into tBefore
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("set_script_from_file", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "no file given", TestIsError(tReply) and TestText(tReply) contains "give the file"
   put TestCall("set_script_from_file", "{`stack`:`" & kUserStack & "`,`file`:`/no/such/mcbtest.livecodescript`}") into tReply
   TestAssert "a file that is not there", TestIsError(tReply) and TestText(tReply) contains "there is no file"
   put TestScriptFile("on mouseUp" & return & "   put 1 +" & return & "end mouseUp" & return) into tFile
   put TestCall("set_script_from_file", "{`stack`:`" & kUserStack & "`,`file`:`" & tFile & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a script that does not compile, with its line", TestIsError(tReply) and TestText(tReply) contains "does not compile" \
         and TestText(tReply) contains "line 2"
   delete file tFile
   put specialFolderPath("temporary") & "/mcbtest-binary-" & the milliseconds into tFile
   put numToByte(1) & numToByte(0) & numToByte(2) & "on mouseUp" into url ("binfile:" & tFile)
   put TestCall("set_script_from_file", "{`stack`:`" & kUserStack & "`,`file`:`" & tFile & "`}") into tReply
   TestAssert "a file that is not text", TestIsError(tReply) and TestText(tReply) contains "not a text file"
   put empty into url ("binfile:" & tFile)
   put TestCall("set_script_from_file", "{`stack`:`" & kUserStack & "`,`file`:`" & tFile & "`}") into tReply
   TestAssert "an empty file", TestIsError(tReply) and TestText(tReply) contains "is empty"
   delete file tFile
   put TestScriptFile("on mouseUp" & return & "end mouseUp" & return) into tFile
   put TestCall("set_script_from_file", "{`stack`:`" & kUserStack & "`,`id`:99999,`file`:`" & tFile & "`}") into tReply
   TestAssert "an id that is not there", TestIsError(tReply) and TestText(tReply) contains "99999"
   delete file tFile
   TestAssert "and through all of them the script is as it was", the script of tStack is tBefore
end TestSetScriptFromAFileRefusals

-- With Stop Asking on, it goes ahead and the log has the file and its digest
on TestSetScriptFromAFileUnasked
   local tStack, tFile, tText, tReply, tHex, tLog, tAsked
   TestStart
   put TestUserStack() into tStack
   put "on TestMe" & return & "   return 3" & return & "end TestMe" & return into tText
   put TestScriptFile(tText) into tFile
   get binaryDecode("H*", messageDigest(textEncode(tText, "UTF-8"), "SHA-256"), tHex)
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   mcbSetUnasked true
   put mcbTestAsked() into tAsked
   put TestCall("set_script_from_file", "{`stack`:`" & kUserStack & "`,`file`:`" & tFile & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "not asked, and set", not TestIsError(tReply) and mcbTestAsked() is tAsked and the script of tStack contains "return 3"
   put textDecode(url ("binfile:" & mcbUnaskedLogPath()), "UTF-8") into tLog
   TestAssert "noted in the log with the file and its digest", tLog contains tFile and tLog contains tHex
   mcbSetUnasked false
   delete file tFile
end TestSetScriptFromAFileUnasked

on TestSetScriptFromAFileIsRefusedOnTheWeb
   local tReply
   TestStartLink
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestLinkCall("set_script_from_file", "{`file`:`/tmp/x.livecodescript`}") into tReply
   TestAssert "the web IDE has no files of this computer", TestIsError(tReply) and TestText(tReply) contains "web IDE"
end TestSetScriptFromAFileIsRefusedOnTheWeb

--------------------------------------------------------------------------------
-- wait_until

global gMcbTestGetProp

on McbWaitChangesTheField
   set the text of field "Report" of stack kUserStack to "RUN FINISHED: 3 passed"
end McbWaitChangesTheField

on TestWaitUntil
   local tStack, tField, tButton, tReply, tAsked, tStarted
   TestStart
   put TestUserStack() into tStack
   create field "Report" in card 1 of tStack
   put the short id of field "Report" of tStack into tField
   put the short id of button "Go" of tStack into tButton
   set the text of field "Report" of tStack to "Running..." & return & "RUN NOT FINISHED"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put mcbTestAsked() into tAsked
   put TestCall("wait_until", "{`stack`:`" & kUserStack & "`,`id`:" & tField & ",`contains`:`run not`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "so already: at once, with the value", not TestIsError(tReply) and TestText(tReply) begins with "It is so" \
         and TestText(tReply) contains "the text of the field" and TestText(tReply) contains "RUN NOT FINISHED"
   put the milliseconds into tStarted
   put TestCall("wait_until", "{`stack`:`" & kUserStack & "`,`id`:" & tField & ",`lacks`:`RUN NOT FINISHED`,`timeout_seconds`:1}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "not so in time: said, not an error, with the value and what to do", not TestIsError(tReply) \
         and TestText(tReply) begins with "Not yet" and TestText(tReply) contains "still contains" \
         and TestText(tReply) contains "Call wait_until again" and TestText(tReply) contains "Running..."
   TestAssert "after the time given", the milliseconds - tStarted >= 900 and the milliseconds - tStarted < 5000
   -- What goes on by itself goes on while it waits
   send "McbWaitChangesTheField" to me in 300 milliseconds
   put the milliseconds into tStarted
   put TestCall("wait_until", "{`stack`:`" & kUserStack & "`,`id`:" & tField & ",`lacks`:`RUN NOT FINISHED`,`timeout_seconds`:10}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "messages go on while it waits, and it answers when it is so", not TestIsError(tReply) and TestText(tReply) begins with "It is so" \
         and TestText(tReply) contains "3 passed" and the milliseconds - tStarted < 5000
   put TestCall("wait_until", "{`stack`:`" & kUserStack & "`,`id`:" & tField & ",`equals`:` run finished: 3 PASSED `,`timeout_seconds`:0}") into tReply
   TestAssert "equals, but for case and the spaces around", TestText(tReply) begins with "It is so"
   put TestCall("wait_until", "{`stack`:`" & kUserStack & "`,`id`:" & tButton & ",`equals`:`Go`,`timeout_seconds`:0}") into tReply
   TestAssert "a button's label, its name when it has none", TestText(tReply) begins with "It is so" and TestText(tReply) contains "the label of the button"
   put TestCall("wait_until", "{`stack`:`" & kUserStack & "`,`id`:" & tButton & ",`property`:`hilite`,`equals`:`false`,`timeout_seconds`:0}") into tReply
   TestAssert "a property by name", TestText(tReply) begins with "It is so" and TestText(tReply) contains "the hilite of"
   put TestCall("wait_until", "{`stack`:`" & kUserStack & "`,`exists`:true,`timeout_seconds`:0}") into tReply
   TestAssert "a stack that is there", TestText(tReply) begins with "It is so" and TestText(tReply) contains "is there"
   put TestCall("wait_until", "{`stack`:`mcbTestNoSuchStack`,`exists`:true,`timeout_seconds`:0}") into tReply
   TestAssert "a stack that is not", not TestIsError(tReply) and TestText(tReply) begins with "Not yet" and TestText(tReply) contains "is not there"
   put TestCall("wait_until", "{`stack`:`mcbTestNoSuchStack`,`exists`:false,`timeout_seconds`:0}") into tReply
   TestAssert "waiting for it to be gone", TestText(tReply) begins with "It is so"
   put TestCall("wait_until", "{`stack`:`" & kUserStack & "`,`id`:99999,`contains`:`x`,`timeout_seconds`:0}") into tReply
   TestAssert "a control not there yet is waited for", not TestIsError(tReply) and TestText(tReply) begins with "Not yet" \
         and TestText(tReply) contains "99999"
   TestAssert "none of it asked the user anything", mcbTestAsked() is tAsked
   -- Mistakes no wait mends
   put TestCall("wait_until", "{`stack`:`" & kUserStack & "`,`id`:" & tField & "}") into tReply
   TestAssert "nothing to wait for", TestIsError(tReply) and TestText(tReply) contains "only one"
   put TestCall("wait_until", "{`stack`:`" & kUserStack & "`,`id`:" & tField & ",`contains`:`a`,`lacks`:`b`}") into tReply
   TestAssert "two things to wait for", TestIsError(tReply) and TestText(tReply) contains "only one"
   put TestCall("wait_until", "{`stack`:`" & kUserStack & "`,`id`:" & tField & ",`property`:`the text of field 1 & quit()`,`contains`:`a`}") into tReply
   TestAssert "a property is one word, never an expression", TestIsError(tReply) and TestText(tReply) contains "one word"
   put TestCall("wait_until", "{`stack`:`" & kUserStack & "`,`id`:" & tField & ",`contains`:`a`,`timeout_seconds`:-1}") into tReply
   TestAssert "a time that is not one", TestIsError(tReply) and TestText(tReply) contains "timeout_seconds"
end TestWaitUntil

-- No code of the stack's runs to read a property: a custom property's
-- getProp handler does not
on TestWaitUntilRunsNoGetProp
   local tStack, tReply
   TestStart
   put TestUserStack() into tStack
   set the script of tStack to "global gMcbTestGetProp" & return & "getProp cWatched" & return & \
         "   put true into gMcbTestGetProp" & return & "   return " & quote & "computed" & quote & return & "end cWatched"
   set the cWatched of tStack to "stored"
   put false into gMcbTestGetProp
   put TestCall("wait_until", "{`stack`:`" & kUserStack & "`,`property`:`cWatched`,`equals`:`stored`,`timeout_seconds`:0}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the stored value is read", TestText(tReply) begins with "It is so"
   TestAssert "and the getProp handler did not run", gMcbTestGetProp is false
   TestAssert "messages are as they were", the lockMessages is false
end TestWaitUntilRunsNoGetProp

--------------------------------------------------------------------------------
-- set_quiet

private function TestQuietNote
   set the itemDelimiter to slash
   return item 1 to -2 of sInfoFile & "/mcp-bridge-quiet.txt"
end TestQuietNote

on TestSetQuiet
   local tReply, tWas, tQuiet, tAsked
   TestStart
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put mcbTestAsked() into tAsked
   put the playLoudness into tWas
   put TestCall("set_quiet", "{`quiet`:false}") into tReply
   TestAssert "nothing to put back at first", not TestIsError(tReply) and TestText(tReply) contains "had not turned"
   put TestCall("set_quiet", "{`quiet`:true}") into tReply
   TestDiagnostic TestText(tReply)
   put the playLoudness into tQuiet
   TestAssert "quiet: said, with what it was", not TestIsError(tReply) and TestText(tReply) contains "sounds are off" \
         and TestText(tReply) contains ("it was" && tWas)
   -- A computer with no sound device may keep no loudness at all
   TestAssert "the playLoudness is silent, where the system keeps one", mcbIsSilent(tQuiet, the platform) or tQuiet is tWas
   TestAssert "what it was is noted beside the bridge's file", there is a file TestQuietNote() \
         and url ("file:" & TestQuietNote()) contains ("play=" & tWas)
   TestAssert "ide_context says so", TestText(TestCall("ide_context")) contains "set_quiet"
   put TestCall("set_quiet", "{`quiet`:true}") into tReply
   TestAssert "twice is once", not TestIsError(tReply) and TestText(tReply) contains "already off"
   put TestCall("set_quiet", "{`quiet`:false}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "back: as it was, and the note is gone", not TestIsError(tReply) and the playLoudness is tWas \
         and there is not a file TestQuietNote()
   TestAssert "ide_context no longer says so", not (TestText(TestCall("ide_context")) contains "set_quiet")
   put TestCall("set_quiet", "{}") into tReply
   TestAssert "quiet is true or false", TestIsError(tReply)
   TestAssert "never asked about", mcbTestAsked() is tAsked
   -- Turning the bridge off puts it back
   put TestCall("set_quiet", "{`quiet`:true}") into tReply
   mcbServerStop
   TestAssert "the bridge turned off: as it was, and the note is gone", the playLoudness is tWas and there is not a file TestQuietNote()
end TestSetQuiet

-- An IDE that quit or crashed while quiet left its note: the next start
-- of the bridge puts the loudness back
on TestQuietIsPutBackAfterACrash
   local tWas, tFolder, tOwn
   put the playLoudness into tWas
   set the itemDelimiter to slash
   put item 1 to -2 of sInfoFile into tFolder
   create folder tFolder
   set the playLoudness to 0
   put "play=" & max(tWas, 40) & numToChar(10) & "beep=" & numToChar(10) into url ("file:" & TestQuietNote())
   TestStart
   TestDiagnostic "the playLoudness was" && tWas & ", is" && the playLoudness
   TestAssert "the note is gone", there is not a file TestQuietNote()
   -- Where the system keeps a loudness, it is the note's again
   set the playLoudness to 55
   if the playLoudness is 55 then
      set the playLoudness to 0
      TestAssert "what the engine gives for 0 is silent", mcbIsSilent(the playLoudness, the platform)
      put "play=55" & numToChar(10) into url ("file:" & TestQuietNote())
      mcbServerStop
      TestStart
      TestAssert "the loudness is the note's", the playLoudness is 55
      -- One that the user has set since stays
      set the playLoudness to 30
      put the playLoudness into tOwn
      put "play=55" & numToChar(10) into url ("file:" & TestQuietNote())
      mcbServerStop
      TestStart
      TestDiagnostic "set to 30 the playLoudness is" && tOwn
      TestAssert "but not where the user has set another", the playLoudness is tOwn
   end if
   set the playLoudness to tWas
end TestQuietIsPutBackAfterACrash

-- Windows' engine gives a playLoudness of 0 back as 1 where the computer
-- has a sound device, which no machine that only runs tests has: asked
-- whether it is 0, the bridge never put the sounds back there (up to
-- 0.2.10), and Windows kept them off from one launch to the next
on TestWhatIsSilentOnEachPlatform
   local tPlatform
   repeat for each item tPlatform in "Win32,MacOS,Linux"
      TestAssert "a level of 0 is silent on" && tPlatform, mcbIsSilent(0, tPlatform) is true
      TestAssert "one of 2 is not on" && tPlatform, mcbIsSilent(2, tPlatform) is false
   end repeat
   TestAssert "a level of 1 is what 0 gives on Windows", mcbIsSilent(1, "Win32") is true
   TestAssert "and a level of its own elsewhere", mcbIsSilent(1, "MacOS") is false and mcbIsSilent(1, "Linux") is false
end TestWhatIsSilentOnEachPlatform

--------------------------------------------------------------------------------
-- restart_ide

global gMcbTestRestart

on TestRestartIsRefusedWhereItCannotBe
   local tReply
   put empty into gMcbTestRestart
   TestStart
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("restart_ide") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "an IDE that cannot say how it is started is not restarted", TestIsError(tReply) and TestText(tReply) contains "cannot be restarted" \
         and not (mcbTestAsked() contains "restart")
   if the platform is "Win32" then
      put "rem" into gMcbTestRestart
   else
      put "true" into gMcbTestRestart
   end if
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("restart_ide") into tReply
   TestAssert "asked, and refused, nothing is done", TestIsError(tReply) and TestText(tReply) contains "did not allow" \
         and mcbTestAsked() contains "restart"
   wait 900 milliseconds with messages
   TestAssert "and nothing quits", not (mcbTestAsked() contains "quit for restart")
   put empty into gMcbTestRestart
end TestRestartIsRefusedWhereItCannotBe

on TestRestartQuitsAfterItsAnswer
   local tReply, tFile
   TestStart
   if the platform is "Win32" then
      put "rem" into gMcbTestRestart
      put specialFolderPath("temporary") & "/oxt-beyond-restart-" & the processID & ".cmd" into tFile
   else
      put "true" into gMcbTestRestart
      put specialFolderPath("temporary") & "/oxt-beyond-restart-" & the processID & ".sh" into tFile
   end if
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("restart_ide") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "allowed: it says it is quitting", not TestIsError(tReply) and TestText(tReply) contains "is quitting" \
         and mcbTestAsked() contains "restart"
   TestAssert "the script that starts it again waits for this process", there is a file tFile \
         and url ("binfile:" & tFile) contains the processID and url ("binfile:" & tFile) contains gMcbTestRestart
   TestAssert "the quit comes after the answer", not (mcbTestAsked() contains "quit for restart")
   wait 1200 milliseconds with messages
   TestAssert "then the IDE is asked to quit, as the user's Quit does", mcbTestAsked() contains "quit for restart"
   put empty into gMcbTestRestart
end TestRestartQuitsAfterItsAnswer

on TestRestartIsRefusedOnTheWeb
   local tReply
   put "true" into gMcbTestRestart
   TestStartLink
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestLinkCall("restart_ide") into tReply
   TestAssert "the web IDE's page is reloaded by the user", TestIsError(tReply) and TestText(tReply) contains "reload"
   put empty into gMcbTestRestart
end TestRestartIsRefusedOnTheWeb

-- The script restart_ide leaves running, run here by the system's own
-- shell: for a process that has gone it runs the line that starts the IDE,
-- for one still there after its wait it runs nothing, and either way it
-- deletes its own file
private function TestRunRelaunch pPid, pWait, pMarker
   local tScript, tFile, tStart, tOut
   if the platform is "Win32" then
      put pMarker into tStart
      replace slash with backslash in tStart
      put "echo started> " & quote & tStart & quote into tStart
      put specialFolderPath("temporary") & "/mcbtest-relaunch-" & the milliseconds & ".cmd" into tFile
   else
      put "echo started > '" & pMarker & "'" into tStart
      put specialFolderPath("temporary") & "/mcbtest-relaunch-" & the milliseconds & ".sh" into tFile
   end if
   put mcbRelaunchScript(the platform, tStart, pPid, pWait) into tScript
   put textEncode(tScript, "UTF-8") into url ("binfile:" & tFile)
   if the platform is "Win32" then
      replace slash with backslash in tFile
      put shell(quote & tFile & quote) into tOut
      replace backslash with slash in tFile
   else
      put shell("/bin/sh" && quote & tFile & quote) into tOut
   end if
   TestDiagnostic tOut
   return tFile
end TestRunRelaunch

on TestTheRelaunchScriptWaitsForTheProcess
   local tMarker, tFile, tStarted, tHide
   put specialFolderPath("temporary") & "/mcbtest-relaunched-" & the milliseconds & ".txt" into tMarker
   put the hideConsoleWindows into tHide
   set the hideConsoleWindows to true
   -- No process has this id (Windows gives multiples of 4; Unix none so high)
   put TestRunRelaunch(4194301, 5, tMarker) into tFile
   TestAssert "a process that has gone: the IDE is started", there is a file tMarker
   TestAssert "and the script deleted its own file", there is not a file tFile
   delete file tMarker
   put the milliseconds into tStarted
   put TestRunRelaunch(the processID, 2, tMarker) into tFile
   TestAssert "a process still there after the wait: nothing is started", there is not a file tMarker
   TestAssert "after waiting for it", the milliseconds - tStarted >= 1000
   TestAssert "and the script deleted its own file then too", there is not a file tFile
   set the hideConsoleWindows to tHide
end TestTheRelaunchScriptWaitsForTheProcess

on TestTheRelaunchScriptForEachSystem
   local tWin, tUnix
   put mcbRelaunchScript("Win32", "start " & quote & quote & " " & quote & "C:\Program Files\OXT-Beyond\OXT-Beyond.exe" & quote, 4242, 120) into tWin
   TestAssert "Windows: a .cmd with its line ends, which looks for the process by its id", tWin contains (crlf & ":wait" & crlf) \
         and tWin contains ("PID eq 4242" & quote) and tWin contains "OXT-Beyond.exe" and tWin contains "GEQ 120"
   put mcbRelaunchScript("Linux", "'/opt/oxt/OXT-Beyond' >/dev/null 2>&1 &", 4242, 120) into tUnix
   TestAssert "elsewhere: a sh script", line 1 of tUnix is "#!/bin/sh" and tUnix contains "kill -0 4242" \
         and tUnix contains "-ge 120" and numToChar(13) is not in tUnix and line -1 of tUnix contains "/opt/oxt/OXT-Beyond"
end TestTheRelaunchScriptForEachSystem

-- The plugin's main stack says how its IDE is started (the engine's own
-- file, from the address), as a line of the system's shell
on TestTheIDESaysHowItIsStarted
   local tPlugin, tStart, tEngine
   put TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.mcpbridge/mcpbridge.livecodescript" into tPlugin
   dispatch function "mcbRestartCommand" to stack tPlugin
   put the result into tStart
   TestDiagnostic tStart
   put the address into tEngine
   delete char 1 to offset(":", tEngine) of tEngine
   TestAssert "the engine's own file is found", there is a file tEngine
   TestAssert "one line", tStart is not empty and the number of lines of tStart is 1
   set the itemDelimiter to slash
   if the platform is "Win32" then
      replace slash with backslash in tEngine
      TestAssert "Windows: cmd's start, with the engine's file between quotes", tStart is ("start" && quote & quote && quote & tEngine & quote)
   else if the platform is "MacOS" and tEngine contains ".app/Contents/MacOS/" then
      TestAssert "a Mac: the application's bundle is opened", tStart begins with "open -n '" and tStart ends with ".app'"
   else
      TestAssert "elsewhere: the engine, in the background", tStart is ("'" & tEngine & "' >/dev/null 2>&1 &")
   end if
   delete stack "org.openxtalk.plugin.mcpbridge"
end TestTheIDESaysHowItIsStarted

--------------------------------------------------------------------------------
-- Which stacks are the IDE's own and which the user's (the build library's
-- xtaBuildIsIDEStack, which the bridge answers through), which stack the
-- user works on, and what "open" means

-- A folder for a test's files, with a stand-in for the IDE's Toolset
-- folder in it, which the build library is told to take for the IDE's (the
-- tests have no IDE to ask where its own is), and a Documents folder that
-- stands for the user's
private function TestIDEFolders
   local tFolder
   -- (by its real path, as a question about a file in it shows it)
   put TestRealTemporary() & "/mcbtest-ide-" & the milliseconds & "-" & random(100000) into tFolder
   create folder tFolder
   create folder (tFolder & "/Toolset")
   create folder (tFolder & "/Toolset/palettes")
   create folder (tFolder & "/Documents")
   xtaBuildTestOnlyIDEFolders tFolder & "/Toolset"
   return tFolder
end TestIDEFolders

-- A stack named pName saved as a file in pFolder, with a handler named
-- pHandler in its script: the long id of the stack
private function TestSavedStack pName, pFolder, pHandler
   local tStack
   create invisible stack pName
   put the long id of stack pName into tStack
   set the script of tStack to "on" && pHandler & return & "  beep" & return & "end" && pHandler
   save tStack as (pFolder & "/" & pName & ".livecode")
   return the long id of stack pName
end TestSavedStack

private command TestDeleteFolder pFolder
   local tFile, tSub
   if pFolder is empty or there is not a folder pFolder then
      exit TestDeleteFolder
   end if
   repeat for each line tSub in folders(pFolder)
      if tSub is not "." and tSub is not ".." then
         TestDeleteFolder pFolder & "/" & tSub
      end if
   end repeat
   repeat for each line tFile in files(pFolder)
      delete file (pFolder & "/" & tFile)
   end repeat
   delete folder pFolder
end TestDeleteFolder

-- One of the IDE's own stacks that is on no list of names and carries no
-- mark, as its autocomplete library and the Tools palette's pop-up are, is
-- known by where its file is: it is not listed, searched, read, changed,
-- run on, saved or closed
on TestAStackInTheIDEsFoldersIsNotTheUsers
   local tFolder, tStack, tReply, tAsked
   TestStart
   put TestIDEFolders() into tFolder
   get TestUserStack()
   put TestSavedStack("mcbTestPalette", tFolder & "/Toolset/palettes", "mcbTestPaletteThing") into tStack
   TestAssert "the stand-in is in the stand-in Toolset, with no mark", \
         the effective filename of tStack is (tFolder & "/Toolset/palettes/mcbTestPalette.livecode") and the _ideoverride of tStack is not true
   put TestCall("list_stacks") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "list_stacks leaves it out", TestText(tReply) contains kUserStack and not (TestText(tReply) contains "mcbTestPalette")
   put TestCall("search_scripts", "{`text`:`mcbTestPaletteThing`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "search_scripts does not look in it", TestText(tReply) contains "No script contains"
   put TestCall("search_scripts", "{`stack`:`mcbTestPalette`,`text`:`mcbTestPaletteThing`}") into tReply
   TestAssert "nor when it is named", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's"
   put TestCall("read_stack", "{`stack`:`mcbTestPalette`}") into tReply
   TestAssert "read_stack refuses it", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's"
   put TestCall("read_script", "{`stack`:`mcbTestPalette`}") into tReply
   TestAssert "read_script refuses it", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's" \
         and not (TestText(tReply) contains "beep")
   put TestCall("edit_script", "{`stack`:`mcbTestPalette`,`handler`:`mcbTestPaletteThing`," & \
         "`code`:`on mcbTestPaletteThing\n  beep 2\nend mcbTestPaletteThing`}") into tReply
   TestAssert "edit_script refuses it", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's" \
         and not (the script of tStack contains "beep 2")
   put TestCall("make_changes", "{`stack`:`mcbTestPalette`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Planted`}]}") into tReply
   TestAssert "make_changes refuses it", TestIsError(tReply) and there is not a button "Planted" of tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put mcbTestAsked() into tAsked
   put TestCall("run_code", "{`where`:`stack`,`stack`:`mcbTestPalette`,`code`:`set the cRan of this stack to 1`}") into tReply
   TestAssert "run_code does not run on it", TestIsError(tReply) and the cRan of tStack is empty
   put TestCall("save_stack", "{`stack`:`mcbTestPalette`}") into tReply
   TestAssert "save_stack refuses it", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's"
   put TestCall("close_stack", "{`stack`:`mcbTestPalette`}") into tReply
   TestAssert "close_stack refuses it", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's" \
         and there is a stack "mcbTestPalette"
   TestAssert "and the user was asked nothing about it", mcbTestAsked() is tAsked
   -- A substack of it is the IDE's too
   create invisible stack "mcbTestPaletteSub"
   set the mainStack of stack "mcbTestPaletteSub" to "mcbTestPalette"
   put TestCall("read_stack", "{`stack`:`mcbTestPaletteSub`}") into tReply
   TestAssert "a substack of it is refused too", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's"
   -- The same file's twin among the user's documents is the user's
   put TestSavedStack("mcbTestMine", tFolder & "/Documents", "mcbTestMineThing") into tStack
   put TestCall("list_stacks") into tReply
   TestAssert "a stack saved among the user's documents is listed", TestText(tReply) contains "mcbTestMine"
   put TestCall("read_stack", "{`stack`:`mcbTestMine`}") into tReply
   TestAssert "and read", not TestIsError(tReply)
   delete stack "mcbTestPalette"
   delete stack "mcbTestMine"
   TestDeleteFolder tFolder
end TestAStackInTheIDEsFoldersIsNotTheUsers

-- A stack of the user's whose name begins with "rev" (the IDE's own
-- prefix) is theirs when its file is outside every folder of the IDE's,
-- even with the mark the IDE gives every stack named so when it opens;
-- one never saved, or in the IDE's folders, stays the IDE's
on TestAUsersStackNamedRevIsTheirsByItsFile
   local tFolder, tStack, tReply, tLine
   TestStart
   put TestIDEFolders() into tFolder
   put TestSavedStack("Revenue Tracker", tFolder & "/Documents", "revenueThing") into tStack
   -- (as the IDE's preOpenStack leaves it, for its name)
   set the _ideoverride of tStack to true
   put TestCall("list_stacks") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a saved Revenue Tracker is listed", not TestIsError(tReply) and TestText(tReply) contains ("stack" && quote & "Revenue Tracker" & quote)
   put line lineOffset("Revenue Tracker", TestText(tReply)) of TestText(tReply) into tLine
   TestAssert "with a word on why the IDE's own lists may leave it out", tLine contains "left out of some of the IDE's own lists"
   put TestCall("read_stack", "{`stack`:`Revenue Tracker`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "and read", not TestIsError(tReply) and TestText(tReply) contains "Revenue Tracker"
   put TestCall("search_scripts", "{`text`:`revenueThing`}") into tReply
   TestAssert "and searched", not TestIsError(tReply) and TestText(tReply) contains "Found in"
   -- Never saved: nothing says it is not the IDE's
   create invisible stack "revThing"
   put TestCall("list_stacks") into tReply
   TestAssert "a stack named rev... and never saved is still the IDE's", not (TestText(tReply) contains "revThing")
   put TestCall("read_stack", "{`stack`:`revThing`}") into tReply
   TestAssert "and refused", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's"
   -- In the IDE's folders
   put TestSavedStack("revTestPalette", tFolder & "/Toolset/palettes", "revPaletteThing") into tStack
   put TestCall("read_stack", "{`stack`:`revTestPalette`}") into tReply
   TestAssert "one saved in the IDE's folders is the IDE's", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's"
   -- A new stack still cannot take such a name: it has no file yet
   get TestUserStack()
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`name`:`revMine`,`file`:`" & tFolder & "/Documents/mine`}") into tReply
   TestAssert "save_stack still names no stack rev...", TestIsError(tReply) and TestText(tReply) contains "a name of the IDE's own stacks" \
         and there is a stack kUserStack
   -- While the IDE's folders are not known, the name decides, as before
   xtaBuildTestOnlyIDEFolders empty
   put TestCall("list_stacks") into tReply
   TestAssert "with the IDE's folders not known, a stack named rev... is the IDE's", not (TestText(tReply) contains "Revenue Tracker")
   delete stack "Revenue Tracker"
   delete stack "revThing"
   delete stack "revTestPalette"
   TestDeleteFolder tFolder
end TestAUsersStackNamedRevIsTheirsByItsFile

-- Every stack that is the IDE's by its name or its mark stays so, wherever
-- its file is; a launcher that a plugin's package wrote into the user's
-- Plugins folder is no stack of the user's; and an error in an object that
-- is gone is the IDE's when its stack's file was in the IDE's folders
on TestTheIDEsStacksByNameAndMarkStayTheIDEs
   local tFolder, tStack, tReply, tName, tFile, tText
   TestStart
   put TestIDEFolders() into tFolder
   get TestUserStack()
   repeat for each item tName in "com.livecode.mcbtest,org.openxtalk.mcbtest,Answer Dialog,mcbTestMarked"
      put TestSavedStack(tName, tFolder & "/Documents", "mcbNamedThing") into tStack
      if tName is "mcbTestMarked" then
         set the _ideoverride of tStack to true
      end if
      put TestCall("read_stack", "{`stack`:`" & tName & "`}") into tReply
      TestAssert tName && "is the IDE's, wherever it is saved", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's"
   end repeat
   put TestCall("list_stacks") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "none of them is listed", TestText(tReply) contains kUserStack and not (TestText(tReply) contains ".mcbtest") \
         and not (TestText(tReply) contains "Answer Dialog") and not (TestText(tReply) contains "mcbTestMarked")
   -- The launcher, as tools/plugins/plugin-compat.livecodescript.in writes it
   put tFolder & "/Documents/xTalk Test Launcher.livecodescript" into tFile
   put "script" && quote & "xTalk Test Launcher" & quote & return & "-- xtalk-plugin-launcher: org.openxtalk.plugin.mcbtest" & return & \
         "on openStack" & return & "end openStack" & return into tText
   put textEncode(tText, "UTF-8") into url ("binfile:" & tFile)
   lock messages
   get the short name of stack tFile
   unlock messages
   TestAssert "the launcher is loaded, with no mark", it is "xTalk Test Launcher" and the _ideoverride of stack "xTalk Test Launcher" is not true
   put TestCall("list_stacks") into tReply
   TestAssert "a plugin's launcher in the user's Plugins folder is not listed", not (TestText(tReply) contains "xTalk Test Launcher")
   put TestCall("read_stack", "{`stack`:`xTalk Test Launcher`}") into tReply
   TestAssert "nor read", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's"
   -- A script-only stack of the user's with no such line is theirs
   put tFolder & "/Documents/mcbTestLibrary.livecodescript" into tFile
   put "script" && quote & "mcbTestLibrary" & quote & return & "on mcbLibraryThing" & return & "end mcbLibraryThing" & return into tText
   put textEncode(tText, "UTF-8") into url ("binfile:" & tFile)
   lock messages
   get the short name of stack tFile
   unlock messages
   put TestCall("list_stacks") into tReply
   TestAssert "a script-only stack of the user's is listed", TestText(tReply) contains "mcbTestLibrary"
   -- An object that is gone, of a stack whose file was in a folder of the
   -- IDE's (one that is known only because the IDE says it is its own)
   create folder (tFolder & "/Documentation")
   xtaBuildTestOnlyIDEFolders tFolder & "/Toolset" & return & tFolder & "/Documentation"
   put TestSavedStack("mcbTestGone", tFolder & "/Documentation", "mcbGoneThing") into tStack
   create button "Gone" in card 1 of tStack
   put the long id of button "Gone" of card 1 of tStack into tName
   delete stack "mcbTestGone"
   delete file (tFolder & "/Documentation/mcbTestGone.livecode")
   dispatch "traceError" to stack "mcbTestIDE" with "mouseUp", 4, 7, "219,4,7,frobnicate" & return & "353,0,0," & tName
   put TestCall("ide_context") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "an error in an object of the IDE's that is gone is not the user's", TestText(tReply) contains "no error since the bridge was turned on"
   repeat for each item tName in "com.livecode.mcbtest,org.openxtalk.mcbtest,Answer Dialog,mcbTestMarked,xTalk Test Launcher,mcbTestLibrary"
      delete stack tName
   end repeat
   TestDeleteFolder tFolder
end TestTheIDEsStacksByNameAndMarkStayTheIDEs

--------------------------------------------------------------------------------
-- The stack the user works on, what "open" means, and a stack file that a
-- tool names

-- The Script Editor showing a script of the IDE's own said nothing of the
-- user's stack, and yet hid it: with their stack in front, they had "no
-- stack of their own open"
on TestAnIDEScriptInTheEditorDoesNotHideTheUsersStack
   global gMcbTestEditorStack
   local tReply, tStack
   TestStart
   put TestUserStack() into tStack
   put the long id of stack "mcbTestIDE" into gMcbTestEditorStack
   put TestCall("ide_context") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the stack in front is the one the user works on", TestText(tReply) contains ("working on the stack" && quote & kUserStack & quote)
   put TestCall("read_stack") into tReply
   TestAssert "and a tool with no stack named reads it", not TestIsError(tReply) and TestText(tReply) contains kUserStack
   put TestCall("make_changes", "{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Made`}]}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "and changes it, with no word of making a new one", not TestIsError(tReply) and there is a button "Made" of card 1 of tStack
   -- A script of the user's own in the Script Editor still says which
   -- stack they work on, in front or not
   create stack "mcbTestSecond"
   go stack "mcbTestSecond"
   put tStack into gMcbTestEditorStack
   put TestCall("ide_context") into tReply
   TestAssert "the Script Editor's stack, when it is the user's, is still the one", TestText(tReply) contains ("working on the stack" && quote & kUserStack & quote)
   put empty into gMcbTestEditorStack
   put TestCall("ide_context") into tReply
   TestAssert "and with no script open, the one in front", TestText(tReply) contains ("working on the stack" && quote & "mcbTestSecond" & quote)
end TestAnIDEScriptInTheEditorDoesNotHideTheUsersStack

-- A stack with no window on the screen is not "the one the user is working
-- on"; the list says which stacks have a window and which are only in
-- memory; and with none in a window, ide_context names the loaded ones
on TestAStackWithNoWindowIsLoadedNotOpen
   local tReply, tStack, tText, tLine, tHidden, tShown
   TestStart
   create stack "mcbTestHidden"
   go stack "mcbTestHidden"
   set the visible of stack "mcbTestHidden" to false
   TestDiagnostic "the topStack is" && the short name of the topStack
   put TestCall("list_stacks") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   TestAssert "the list is of the stacks in memory", line 1 of tText contains "stacks in memory"
   put line lineOffset(quote & "mcbTestHidden" & quote, tText) of tText into tHidden
   TestAssert "a stack with no window is loaded", tHidden contains "loaded, no window" and not (tHidden contains "open in a window")
   TestAssert "and is not the one the user is working on", not (tHidden contains "working on")
   put TestCall("ide_context") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "ide_context says no stack is open", TestText(tReply) contains "no stack of their own open"
   TestAssert "and names the loaded ones, and how to reach them", TestText(tReply) contains (quote & "mcbTestHidden" & quote) \
         and TestText(tReply) contains "stack parameter"
   put TestCall("read_stack", "{`stack`:`mcbTestHidden`}") into tReply
   TestAssert "which its name does", not TestIsError(tReply) and TestText(tReply) contains "mcbTestHidden"
   -- With one in a window too
   put TestUserStack() into tStack
   close stack kUserStack
   go stack kUserStack
   create stack "mcbTestClosed"
   close stack "mcbTestClosed"
   go stack kUserStack
   put TestCall("list_stacks") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   put line lineOffset(quote & kUserStack & quote, tText) of tText into tShown
   TestAssert "a stack in a window is open, and the one worked on", tShown contains "open in a window" and tShown contains "working on" \
         and not (tShown contains "loaded, no window")
   put line lineOffset(quote & "mcbTestClosed" & quote, tText) of tText into tLine
   TestAssert "a stack the user closed is still in memory, and says so", tLine contains "loaded, no window"
   put TestCall("ide_context") into tReply
   TestAssert "with one open, ide_context does not list the loaded ones", TestText(tReply) contains ("working on the stack" && quote & kUserStack & quote) \
         and not (TestText(tReply) contains "Loaded, with no window")
   -- The stack with no window, made the topStack again, is in front of
   -- nothing: the stack in a window is the one worked on, and in front
   go stack "mcbTestHidden"
   TestDiagnostic "the topStack is" && the short name of the topStack && "and its visible is" && the visible of the topStack
   put TestCall("ide_context") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a stack with no window is not said to be in front", TestText(tReply) contains ("working on the stack" && quote & kUserStack & quote) \
         and not (TestText(tReply) contains ("In front: the stack" && quote & "mcbTestHidden" & quote))
end TestAStackWithNoWindowIsLoadedNotOpen

-- A stack file on the disk, saved from a stack named pName whose script
-- has a handler FromTheFile, and not in memory: its path
private function TestStackFileNotInMemory pName, pFolder
   local tStack
   put TestSavedStack(pName, pFolder, "FromTheFile") into tStack
   delete stack pName
   return pFolder & "/" & pName & ".livecode"
end TestStackFileNotInMemory

-- A tool's stack given as a file's path loaded that file unasked, and left
-- it in memory. The user is asked first, once for each file
on TestAStackFileIsOpenedOnlyWhenTheUserSaysSo
   local tReply, tFolder, tFile, tAsked, tOther, tText, tOldFolder, tStack
   TestStart
   put TestIDEFolders() into tFolder
   put TestStackFileNotInMemory("mcbTestOnDisk", tFolder & "/Documents") into tFile
   TestAssert "the file is there, and its stack is not in memory", there is a file tFile and "mcbTestOnDisk" is not among the lines of the mainStacks
   -- No
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("read_stack", "{`stack`:`" & tFile & "`,`details`:true}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the user is asked, and shown the path", mcbTestAsked() contains "open a stack file" and mcbTestAskedDetails() contains tFile
   TestAssert "a no leaves the file unloaded", "mcbTestOnDisk" is not among the lines of the mainStacks
   TestAssert "and the tool says so", TestIsError(tReply) and TestText(tReply) contains "was not opened" and TestText(tReply) contains tFile \
         and not (TestText(tReply) contains "FromTheFile")
   put TestCall("list_stacks") into tReply
   TestAssert "nor is it listed", not (TestText(tReply) contains "mcbTestOnDisk")
   -- The tools that plan a batch or a run ask as well
   put mcbTestAsked() into tAsked
   put TestCall("make_changes", "{`stack`:`" & tFile & "`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Made`}]}") into tReply
   TestAssert "make_changes asks too, and a no changes nothing", TestIsError(tReply) and TestText(tReply) contains "was not opened" \
         and mcbTestAsked() is not tAsked and "mcbTestOnDisk" is not among the lines of the mainStacks
   put mcbTestAsked() into tAsked
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & tFile & "`,`code`:`put 1`}") into tReply
   TestAssert "a run on a stack asks too", TestIsError(tReply) and TestText(tReply) contains "was not opened" \
         and mcbTestAsked() is not tAsked and "mcbTestOnDisk" is not among the lines of the mainStacks
   -- Yes
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put mcbTestAsked() into tAsked
   put TestCall("read_stack", "{`stack`:`" & tFile & "`,`details`:true}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a yes opens it, and the tool reads it", not TestIsError(tReply) and TestText(tReply) contains "FromTheFile" \
         and "mcbTestOnDisk" is among the lines of the mainStacks and mcbTestAsked() is not tAsked
   -- Once for each file: not while it is in memory, and not when it has
   -- left memory and is named again
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put mcbTestAsked() into tAsked
   put TestCall("read_stack", "{`stack`:`" & tFile & "`}") into tReply
   TestAssert "in memory, it is read with no question", not TestIsError(tReply) and mcbTestAsked() is tAsked
   delete stack "mcbTestOnDisk"
   put TestCall("read_stack", "{`stack`:`" & tFile & "`}") into tReply
   TestAssert "and the user is asked once for a file", not TestIsError(tReply) and mcbTestAsked() is tAsked \
         and "mcbTestOnDisk" is among the lines of the mainStacks
   delete stack "mcbTestOnDisk"
   -- Another file is another question
   put TestStackFileNotInMemory("mcbTestOther", tFolder & "/Documents") into tOther
   put TestCall("read_stack", "{`stack`:`" & tOther & "`}") into tReply
   TestAssert "another file is asked about", TestIsError(tReply) and mcbTestAsked() is not tAsked and mcbTestAskedDetails() contains tOther \
         and "mcbTestOther" is not among the lines of the mainStacks
   -- A name alone is looked for among the stacks in memory, never on the
   -- disk: the engine looked in the current folder, and loaded what it found
   put the defaultFolder into tOldFolder
   set the defaultFolder to (tFolder & "/Documents")
   put mcbTestAsked() into tAsked
   put TestCall("read_stack", "{`stack`:`mcbTestOther`}") into tReply
   TestAssert "a name that no stack in memory has loads nothing", TestIsError(tReply) and TestText(tReply) contains "There is no stack named" \
         and mcbTestAsked() is tAsked and "mcbTestOther" is not among the lines of the mainStacks
   put mcbTestAskedDetails() into tText
   put TestCall("read_stack", "{`stack`:`mcbTestOther.livecode`}") into tReply
   -- (what this question showed, after what the ones before it did; the
   -- current folder may read back spelt another way than it was set)
   put char (the number of chars of tText + 1) to -1 of mcbTestAskedDetails() into tText
   TestDiagnostic tText
   TestAssert "a file named from the current folder is asked about with its whole path", TestIsError(tReply) \
         and mcbTestAsked() is not tAsked and tText contains "/Documents/mcbTestOther.livecode" and "mcbTestOther" is not among the lines of the mainStacks
   set the defaultFolder to tOldFolder
   -- A run in the sandbox takes no stack, so it asks nothing about one
   put mcbTestAsked() into tAsked
   put TestCall("run_code", "{`stack`:`" & tOther & "`,`code`:`put 1`}") into tReply
   put char (the number of chars of tAsked + 1) to -1 of mcbTestAsked() into tText
   TestAssert "a run in the sandbox is asked about as a run only", tText contains "run code" and not (tText contains "open a stack file") \
         and "mcbTestOther" is not among the lines of the mainStacks
   -- A file of the IDE's own is not opened, and nobody is asked
   put TestStackFileNotInMemory("mcbTestPalette", tFolder & "/Toolset/palettes") into tOther
   put mcbTestAsked() into tAsked
   put TestCall("read_stack", "{`stack`:`" & tOther & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a file in the IDE's folders is refused with no question", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's" \
         and mcbTestAsked() is tAsked and "mcbTestPalette" is not among the lines of the mainStacks
   -- A file that is no stack: asked about, and then there is no such stack
   put "not a stack" into url ("file:" & tFolder & "/Documents/notes.txt")
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("read_stack", "{`stack`:`" & tFolder & "/Documents/notes.txt`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a file that is no stack is no stack", TestIsError(tReply) and TestText(tReply) contains "There is no stack named"
   -- A new name for a stack is looked for among the stacks in memory
   -- only: the engine also found a file of that name in the current
   -- folder (the name in small letters, with .rev), and loaded it
   put TestSavedStack("mcbTestInRev", tFolder & "/Documents", "FromTheFile") into tStack
   save tStack as (tFolder & "/Documents/mcbtestnamed.rev")
   delete stack "mcbTestInRev"
   put TestUserStack() into tStack
   set the defaultFolder to (tFolder & "/Documents")
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`file`:`" & tFolder & "/Documents/renamed.livecode`,`name`:`mcbTestNamed`}") into tReply
   set the defaultFolder to tOldFolder
   TestDiagnostic TestText(tReply)
   TestAssert "a new name loads no file of that name", not TestIsError(tReply) and there is a stack "mcbTestNamed" \
         and "mcbTestInRev" is not among the lines of the mainStacks
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestAStackFileIsOpenedOnlyWhenTheUserSaysSo

-- Stop Asking covers the question as it covers a run, and notes the file
-- in its log; and the rule is one switch with three values
on TestAStackFileWithAskingOffAndTheOtherRules
   local tReply, tFolder, tFile, tAsked, tLog, tTarget
   TestStart
   put TestIDEFolders() into tFolder
   put TestStackFileNotInMemory("mcbTestOnDisk", tFolder & "/Documents") into tFile
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   mcbSetUnasked true
   put mcbTestAsked() into tAsked
   put TestCall("read_stack", "{`stack`:`" & tFile & "`,`details`:true}") into tReply
   TestAssert "with asking off, the file is opened with no question", not TestIsError(tReply) and TestText(tReply) contains "FromTheFile" \
         and mcbTestAsked() is tAsked
   put textDecode(url ("binfile:" & mcbUnaskedLogPath()), "UTF-8") into tLog
   TestAssert "and the log has the file", tLog contains "open a stack file" and tLog contains tFile
   mcbSetUnasked false
   delete stack "mcbTestOnDisk"
   -- "refuse": never loaded, and nobody is asked
   xtaBuildTestOnlyStackFileRule "refuse"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put mcbTestAsked() into tAsked
   put TestCall("read_stack", "{`stack`:`" & tFile & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the rule refuse: not opened, not asked, and said plainly", TestIsError(tReply) and TestText(tReply) contains "is not open" \
         and TestText(tReply) contains tFile and mcbTestAsked() is tAsked and "mcbTestOnDisk" is not among the lines of the mainStacks
   -- "load": as it was, with no question
   xtaBuildTestOnlyStackFileRule "load"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("read_stack", "{`stack`:`" & tFile & "`}") into tReply
   TestAssert "the rule load: opened with no question, as it was", not TestIsError(tReply) and mcbTestAsked() is tAsked \
         and "mcbTestOnDisk" is among the lines of the mainStacks
   delete stack "mcbTestOnDisk"
   -- "ask", the rule as shipped: what the assistant's tools get, which have
   -- no such question
   xtaBuildTestOnlyStackFileRule empty
   put xtaTargetStack(tFile, empty) into tTarget
   TestAssert "the rule as shipped is ask", tTarget["stack"] is empty and tTarget["file"] is tFile and tTarget["problem"] contains "is not open" \
         and "mcbTestOnDisk" is not among the lines of the mainStacks
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestAStackFileWithAskingOffAndTheOtherRules

-- list_stacks says which stacks hold changes that their files do not, as
-- the IDE knows them, so that Claude can say so before a stack is closed
-- or the IDE restarted
on TestTheStackListMarksChangesNotSaved
   global gMcbTestEdited
   local tReply, tStack, tFolder, tText, tLine, tNew
   TestStart
   put TestIDEFolders() into tFolder
   put TestUserStack() into tStack
   save tStack as (tFolder & "/Documents/" & kUserStack & ".livecode")
   create stack "mcbTestSub"
   set the mainStack of stack "mcbTestSub" to kUserStack
   create stack "mcbTestNew"
   -- No IDE to ask: nothing is said, rather than every stack called changed
   put empty into gMcbTestEdited
   put TestCall("list_stacks") into tReply
   put TestText(tReply) into tText
   TestAssert "where the IDE cannot be asked, no stack is called changed", not (tText contains "changes not saved")
   -- The IDE knows of none
   put "nothing edited" into gMcbTestEdited
   put TestCall("list_stacks") into tReply
   put TestText(tReply) into tText
   TestAssert "a saved stack with no changes has no mark", not (tText contains "changes not saved")
   -- The stack itself
   put kUserStack into gMcbTestEdited
   put TestCall("list_stacks") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   put line lineOffset(quote & kUserStack & quote, tText) of tText into tLine
   TestAssert "a saved stack with changes says so", tLine contains "with changes not saved"
   put line lineOffset(quote & "mcbTestNew" & quote, tText) of tText into tNew
   TestAssert "a stack never saved says that, as before", tNew contains "never saved" and not (tNew contains "changes not saved")
   -- One of its substacks
   put "mcbTestSub" into gMcbTestEdited
   put TestCall("list_stacks") into tReply
   put TestText(tReply) into tText
   put line lineOffset(quote & kUserStack & quote, tText) of tText into tLine
   TestAssert "a substack's changes are its main stack's to save", tLine contains "with changes not saved"
   put empty into gMcbTestEdited
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestTheStackListMarksChangesNotSaved

-- A substack that two main stacks have by one name is reached with its
-- main stack's name, and list_stacks says how
on TestASubstackOfOneNameInTwoStacks
   local tReply, tStack, tText
   TestStart
   put TestUserStack() into tStack
   create invisible stack "mcbTestPrefs"
   set the mainStack of stack "mcbTestPrefs" to kUserStack
   put TestCall("list_stacks") into tReply
   TestAssert "with one substack of a name, the list says no more than before", not (TestText(tReply) contains "Sub of Main")
   create stack "mcbTestSecond"
   create invisible stack "mcbTestPrefsToo"
   set the mainStack of stack "mcbTestPrefsToo" to "mcbTestSecond"
   set the name of stack "mcbTestPrefsToo" of stack "mcbTestSecond" to "mcbTestPrefs"
   set the script of stack "mcbTestPrefs" of stack "mcbTestSecond" to "on inTheSecond" & return & "end inTheSecond"
   go stack kUserStack
   put TestCall("list_stacks") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "with two, it says how to name one", TestText(tReply) contains "Sub of Main"
   put TestCall("read_stack", "{`stack`:`mcbTestPrefs of mcbTestSecond`,`details`:true}") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   TestAssert "the substack of the other main stack is read", not TestIsError(tReply) and tText contains "inTheSecond"
   put TestCall("read_stack", "{`stack`:`mcbTestPrefs`,`details`:true}") into tReply
   TestAssert "the name alone reads the one of the stack worked on, as before", not TestIsError(tReply) and not (TestText(tReply) contains "inTheSecond")
end TestASubstackOfOneNameInTwoStacks

-- A stack that Claude's calls made and nobody saved is closed without a
-- question. It was known by its name alone: the user deleted it, made a
-- stack of their own under that name, and close_stack closed theirs unasked
on TestAStackOfAMadeStacksNameIsNotTakenForIt
   local tReply, tAsked, tDefault
   TestStart
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("make_changes", "{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`mcbTestMade`},{`action`:`create`,`kind`:`button`,`name`:`Claudes`}]}") into tReply
   TestAssert "a call made a stack", not TestIsError(tReply) and there is a stack "mcbTestMade"
   -- The user deletes it and makes their own, with their own work in it
   delete stack "mcbTestMade"
   create stack "mcbTestMade"
   put the defaultStack into tDefault
   set the defaultStack to "mcbTestMade"
   create field "TheUsersOwn"
   set the defaultStack to tDefault
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put mcbTestAsked() into tAsked
   put TestCall("close_stack", "{`stack`:`mcbTestMade`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the user's stack of that name is asked about, and a no keeps it", TestIsError(tReply) and there is a stack "mcbTestMade" \
         and mcbTestAsked() is not tAsked
   delete stack "mcbTestMade"

   -- One that Claude's calls made, and went on changing, is still closed
   -- without a question
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("make_changes", "{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`mcbTestMadeToo`},{`action`:`create`,`kind`:`button`,`name`:`One`}]}") into tReply
   put TestCall("make_changes", "{`stack`:`mcbTestMadeToo`,`changes`:[{`action`:`create`,`kind`:`field`,`name`:`Two`}]}") into tReply
   TestAssert "a later call changed the stack it made", not TestIsError(tReply) and there is a field "Two" of stack "mcbTestMadeToo"
   put TestCall("run_code", "{`where`:`stack`,`stack`:`mcbTestMadeToo`,`code`:`create button \`Three\``}") into tReply
   TestAssert "and a run changed it", not TestIsError(tReply) and there is a button "Three" of stack "mcbTestMadeToo"
   put TestCall("edit_script", "{`stack`:`mcbTestMadeToo`,`id`:`stack`,`handler`:`mouseUp`,`code`:`on mouseUp\n  beep\nend mouseUp`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "and its script was edited", not TestIsError(tReply) and the script of stack "mcbTestMadeToo" contains "beep"
   -- An undo takes away what the last change made, which the mark has
   put TestCall("make_changes", "{`stack`:`mcbTestMadeToo`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Four`}]}") into tReply
   put TestCall("undo_changes") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "and its last change was undone", not TestIsError(tReply) and there is not a button "Four" of stack "mcbTestMadeToo"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put mcbTestAsked() into tAsked
   put TestCall("close_stack", "{`stack`:`mcbTestMadeToo`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "it is closed without a question, as before", not TestIsError(tReply) and there is not a stack "mcbTestMadeToo" \
         and mcbTestAsked() is tAsked

   -- One that Claude's calls made and the user then worked in is theirs
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("make_changes", "{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`mcbTestMadeThen`}]}") into tReply
   set the defaultStack to "mcbTestMadeThen"
   create field "TheUsersWork"
   set the defaultStack to tDefault
   put TestCall("make_changes", "{`stack`:`mcbTestMadeThen`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Later`}]}") into tReply
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put mcbTestAsked() into tAsked
   put TestCall("close_stack", "{`stack`:`mcbTestMadeThen`}") into tReply
   TestAssert "a made stack the user worked in is asked about", TestIsError(tReply) and there is a stack "mcbTestMadeThen" \
         and mcbTestAsked() is not tAsked
end TestAStackOfAMadeStacksNameIsNotTakenForIt

--------------------------------------------------------------------------------
-- close_stack and the journal: what a review found

-- close_stack deleted the stack with messages locked and told the IDE
-- nothing, so the Script Editor, the Inspector and the Application Browser
-- went on showing a stack that was gone, and its mark of changes not saved
-- stayed for the next stack of its name. It now tells the IDE what the
-- IDE's own close tells it: the first while the stack is still there, the
-- rest once it has gone. The IDE's handlers are stand-ins here that record
-- what they were told, and whether the stack was there then.
on TestCloseStackTellsTheIDE
   local tReply, tStack, tCalls, tBack
   global gMcbTestEdited, gMcbTestCloseCalls
   TestStart
   put "global gMcbTestCloseCalls" & return & \
         "on revIDEHandleObjectDeleted pObject" & return & \
         "put " & quote & "deleted" & quote & " && pObject && (there is a pObject) & return after gMcbTestCloseCalls" & return & \
         "end revIDEHandleObjectDeleted" & return & \
         "on revIDEAppBrowserStacksRemoved pStacks" & return & "replace return with comma in pStacks" & return & \
         "put " & quote & "removed" & quote & " && pStacks && (there is a stack (item 1 of pStacks)) & return after gMcbTestCloseCalls" & return & \
         "end revIDEAppBrowserStacksRemoved" & return & \
         "on revIDESetUnedited pName" & return & \
         "put " & quote & "unedited" & quote & " && pName & return after gMcbTestCloseCalls" & return & \
         "end revIDESetUnedited" & return into tBack
   create invisible stack "mcbTestBack"
   set the script of stack "mcbTestBack" to tBack
   insert the script of stack "mcbTestBack" into back
   put TestUserStack() into tStack
   create invisible stack "mcbTestSub"
   set the mainStack of stack "mcbTestSub" to kUserStack
   put kUserStack into gMcbTestEdited
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put empty into gMcbTestCloseCalls
   put TestCall("close_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the stack is closed", not TestIsError(tReply) and there is not a stack kUserStack
   put gMcbTestCloseCalls into tCalls
   TestDiagnostic tCalls
   TestDiagnostic mcbTestToldIDE()
   TestAssert "the Script Editor and the Inspector hear of it while it is still there", line 1 of tCalls is ("deleted" && tStack && "true")
   TestAssert "those who asked are told that it has gone", ("ideDestroyStack" && tStack) is among the lines of mcbTestToldIDE()
   TestAssert "the Application Browser is given its name and its substacks', once it has gone", \
         ("removed" && kUserStack & ",mcbTestSub" && "false") is among the lines of tCalls
   TestAssert "the mark of changes not saved is taken off the stack and its substack", \
         ("unedited" && kUserStack) is among the lines of tCalls and ("unedited mcbTestSub") is among the lines of tCalls
   -- A stack that is kept is not said to be gone
   put TestUserStack() into tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put empty into gMcbTestCloseCalls
   put TestCall("close_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "a stack the user keeps is not said to be gone", TestIsError(tReply) and there is a stack kUserStack \
         and gMcbTestCloseCalls is empty
   put empty into gMcbTestEdited
end TestCloseStackTellsTheIDE

-- The changes made to a stack stayed in the journal when close_stack
-- closed it, still "applied": the next undo_changes took them back in
-- whatever stack had that name by then, and one that had made the stack
-- deleted the user's new stack of that name. They are closed with the
-- stack now: listed as such, and never undone.
on TestCloseStackEndsWhatWasChangedInIt
   local tReply
   TestStart
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("make_changes", "{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`mcbMadeStack`,`rect`:[100,100,400,300]}," & \
         "{`action`:`create`,`kind`:`button`,`name`:`B`}]}") into tReply
   TestAssert "a stack is made", not TestIsError(tReply) and there is a stack "mcbMadeStack"
   put TestCall("close_stack", "{`stack`:`mcbMadeStack`}") into tReply
   TestAssert "and closed", not TestIsError(tReply) and there is not a stack "mcbMadeStack"
   -- The user makes one of the same name, with work of their own in it
   create invisible stack "mcbMadeStack"
   create button "Mine" in card 1 of stack "mcbMadeStack"
   put TestCall("list_changes") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the change is listed as closed with its stack", TestText(tReply) contains "1: " and TestText(tReply) contains "its stack was closed" \
         and not (TestText(tReply) contains "(applied)")
   put TestCall("undo_changes") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "there is nothing to undo", TestIsError(tReply) and TestText(tReply) contains "nothing to undo"
   put TestCall("undo_changes", "{`entry`:1}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "and the change itself says why", TestIsError(tReply) and TestText(tReply) contains "Nothing was undone" \
         and TestText(tReply) contains "closed"
   TestAssert "the user's new stack is as they made it", there is a stack "mcbMadeStack" \
         and there is a button "Mine" of card 1 of stack "mcbMadeStack"
   delete stack "mcbMadeStack"
end TestCloseStackEndsWhatWasChangedInIt

-- The user renames a stack never saved after Claude changed it. Its ids
-- then named nothing: undo_changes skipped every step, answered that the
-- change was undone and spent it. It now says that the stack is not open
-- under its name, and the change stays listed.
on TestUndoSaysWhenTheStackIsNotThere
   local tReply, tStack
   TestStart
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestUserStack() into tStack
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Made`}]}") into tReply
   TestAssert "a button is made", not TestIsError(tReply) and there is a button "Made" of card 1 of stack kUserStack
   lock messages
   set the name of stack kUserStack to "mcbTestRenamedByUser"
   unlock messages
   put TestCall("undo_changes") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "undo says that the stack is not there", TestIsError(tReply) and TestText(tReply) begins with "Not undone:" \
         and TestText(tReply) contains kUserStack and TestText(tReply) contains "not open any more"
   TestAssert "the button is still there", there is a button "Made" of card 1 of stack "mcbTestRenamedByUser"
   put TestCall("list_changes") into tReply
   TestAssert "and the change is still listed as applied", TestText(tReply) contains "(applied)"
   delete stack "mcbTestRenamedByUser"
end TestUndoSaysWhenTheStackIsNotThere

-- The undo asked for while a handler of the stack waits, for the test below
local sLateReply
on mcbTestUndoNow
   put TestCall("undo_changes", "{`entry`:1}") into sLateReply
end mcbTestUndoNow

-- A change whose script could not be put back, because a handler of that
-- script waits, is left for later while the change after it is undone.
-- The reply says both, and does not say that the change left cannot be
-- undone again: it is still listed as applied, and is undone afterwards.
on TestUndoSaysWhatWasLeftForLater
   local tReply, tStack, tButton
   TestStart
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestUserStack() into tStack
   put the long id of button "Go" of card 1 of stack kUserStack into tButton
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`set`,`object`:" & the id of tButton & \
         ",`script`:`on mcbTestWait\n   wait 600 milliseconds with messages\nend mcbTestWait`}]}") into tReply
   TestAssert "a script is set", not TestIsError(tReply) and the script of tButton contains "mcbTestWait"
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Made`}]}") into tReply
   TestAssert "a button is made", not TestIsError(tReply) and there is a button "Made" of card 1 of stack kUserStack
   put empty into sLateReply
   send "mcbTestUndoNow" to me in 100 milliseconds
   send "mcbTestWait" to tButton
   put sLateReply into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "undo was asked for while the handler waited", tReply is not empty
   TestAssert "the reply says what was undone and what was left", TestIsError(tReply) \
         and TestText(tReply) begins with "Undid 1 set of changes, but not all that was asked for:" \
         and TestText(tReply) contains "is running" and TestText(tReply) contains "can be undone later" \
         and not (TestText(tReply) contains "cannot be undone again")
   TestAssert "with no empty line in it", not (TestText(tReply) contains (return & return))
   TestAssert "the later change is undone, the first is not", there is not a button "Made" of card 1 of stack kUserStack \
         and the script of tButton contains "mcbTestWait"
   put TestCall("list_changes") into tReply
   TestAssert "the first is still listed as applied", line 2 of TestText(tReply) contains "(applied)" and line 3 of TestText(tReply) contains "(undone)"
   put TestCall("undo_changes", "{`entry`:1}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "and is undone once the handler has ended", not TestIsError(tReply) and not (the script of tButton contains "mcbTestWait")
   delete stack kUserStack
end TestUndoSaysWhatWasLeftForLater

--------------------------------------------------------------------------------
-- What a run can reach, and what its question and its answer say

-- The sandbox does not keep code from the user's stacks, and the scan
-- cannot see into a handler that the code calls: the question says both,
-- and what the scripts that make_changes installed seem to use
on TestTheRunQuestionSaysWhatTheCheckCannotSee
   local tReply, tStack, tDetails
   TestStart
   put TestUserStack() into tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("run_code", "{`code`:`delete button \`Go\` of card 1 of stack \`" & kUserStack & "\``}") into tReply
   put mcbTestAskedDetails() into tDetails
   TestDiagnostic tDetails
   TestAssert "sandbox code that names the user's stack", \
         tDetails contains "It seems to use your open stacks. A copy of each one it can change is saved first (3 at most), and what it changes there can be undone."
   TestAssert "refused, it did not run", TestIsError(tReply) and there is a button "Go" of card 1 of tStack
   put TestCall("run_code", "{`code`:`mcbTestHelper 1`}") into tReply
   TestAssert "a handler that is not in the code", \
         mcbTestAskedDetails() contains "The check cannot see all that it does: it calls handlers that are not in this code (mcbTestHelper)."
   TestAssert "no script installed yet, none named", not (mcbTestAskedDetails() contains "Scripts that Claude put")
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Fetch`," & \
         "`script`:`on mouseUp\n  get url \`https://example.com/\`\nend mouseUp`}]}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a script that uses the network is installed, as before", not TestIsError(tReply) and there is a button "Fetch" of tStack
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & kUserStack & "`,`code`:`send \`mouseUp\` to button \`Fetch\``}") into tReply
   put mcbTestAskedDetails() into tDetails
   TestDiagnostic tDetails
   TestAssert "the question before a run that may run it says what the script uses", \
         tDetails contains "The check cannot see all that it does: it sends messages." \
         and tDetails contains "Scripts that Claude put into your stacks earlier seem to use the network, and this code may run them."
   TestAssert "refused, it did not run", TestIsError(tReply)
end TestTheRunQuestionSaysWhatTheCheckCannotSee

-- "stack" with no "where" is a run in the sandbox, which does not read
-- it: the answer says so
on TestARunSaysWhenItsStackWasNotUsed
   local tReply
   TestStart
   get TestUserStack()
   create card "Second" in stack kUserStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("run_code", "{`stack`:`" & kUserStack & "`,`code`:`put the number of cards of this stack`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "it ran in the sandbox, as before", not TestIsError(tReply) and TestText(tReply) begins with "Ran in a sandbox" \
         and TestText(tReply) contains ("It put into the Message Box:" & return & "1")
   TestAssert "and says that the stack was not used", TestText(tReply) contains "Note: stack and target count only with where"
   put TestCall("run_code", "{`code`:`put 6 * 7`}") into tReply
   TestAssert "nothing is added to a run without it", not (TestText(tReply) contains "Note:")
end TestARunSaysWhenItsStackWasNotUsed

-- A member that make_changes does not read is left out as before, and
-- its answer says so
on TestChangesNameAMemberThatIsNotRead
   local tReply, tStack
   TestStart
   put TestUserStack() into tStack
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Added`," & \
         "`propertys`:{`label`:`Hi`}}]}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the change is made as before", not TestIsError(tReply) and there is a button "Added" of tStack
   TestAssert "and the answer names the member and the nearest", TestText(tReply) contains \
         ("Note: change 1: the member" && quote & "propertys" & quote && "is not one that create reads, so it was left out (the nearest that it reads is" && quote & "properties" & quote & ")")
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Plain`}]}") into tReply
   TestAssert "nothing is added to an answer without one", not (TestText(tReply) contains "Note:")
end TestChangesNameAMemberThatIsNotRead

--------------------------------------------------------------------------------
-- lookup_dictionary, which had no test. It read xTalk Script's entries
-- alone, so a library's handler (JsonImport), the data grid's dgData and an
-- extension's tsNetGet had "no entry", and for a term with none it named
-- whatever was a letter or two away (icon, on and asin for "json").

-- A Dictionary made up for these tests, in place of the IDE's documentation
-- library: the ideDocsFetch... functions the lookup calls, over entries a
-- test adds (dictTestAdd: library, name, type, summary, synonyms, the
-- version it came in), each call noted (dictTestCalls). With
-- dictTestSetOlder true the functions that read other libraries than xTalk
-- Script's throw, as in an IDE that does not have them.
private command TestMakeDictionary
   local tStub
   put "local sEntries, sCount, sCalls, sOlder" & return & \
         "on dictTestAdd pLibrary, pName, pType, pSummary, pSynonyms, pIntroduced" & return & \
         "local tEntry, tSynonym, tAt" & return & \
         "put pName into tEntry[`display name`]" & return & "put pType into tEntry[`Type`]" & return & \
         "put pSummary into tEntry[`Summary`]" & return & "put pName && `<thing>` into tEntry[`Syntax`][1]" & return & \
         "put 0 into tAt" & return & "repeat for each item tSynonym in pSynonyms" & return & "add 1 to tAt" & return & \
         "put word 1 to -1 of tSynonym into tEntry[`Synonyms`][tAt]" & return & "end repeat" & return & \
         "put pIntroduced into tEntry[`Introduced`]" & return & "put pLibrary into tEntry[`library`]" & return & \
         "add 1 to sCount" & return & "put tEntry into sEntries[sCount]" & return & "end dictTestAdd" & return & \
         "on dictTestSetOlder pOlder" & return & "put pOlder into sOlder" & return & "end dictTestSetOlder" & return & \
         "function dictTestCalls" & return & "return sCalls" & return & "end dictTestCalls" & return & \
         "on dictTestForgetCalls" & return & "put empty into sCalls" & return & "end dictTestForgetCalls" & return & \
         "private function dictTestPick pLibrary, pName, pNotLibrary" & return & "local tFound, tAt, tIndex" & return & "put 0 into tAt" & return & \
         "repeat with tIndex = 1 to sCount" & return & \
         "if pLibrary is not empty and sEntries[tIndex][`library`] is not pLibrary then next repeat" & return & \
         "if pNotLibrary is not empty and sEntries[tIndex][`library`] is pNotLibrary then next repeat" & return & \
         "if pName is not empty and sEntries[tIndex][`display name`] is not pName then next repeat" & return & \
         "add 1 to tAt" & return & "put sEntries[tIndex] into tFound[tAt]" & return & "end repeat" & return & \
         "return tFound" & return & "end dictTestPick" & return & \
         "function ideDocsFetchLCSData pName" & return & "put `LCSData ` & pName & return after sCalls" & return & \
         "return dictTestPick(`LiveCode Script`, pName)" & return & "end ideDocsFetchLCSData" & return & \
         "function ideDocsFetchLCSEntries" & return & "put `LCSEntries` & return after sCalls" & return & \
         "return dictTestPick(`LiveCode Script`)" & return & "end ideDocsFetchLCSEntries" & return & \
         "function ideDocsFetchScriptData pName" & return & "if sOlder is true then throw `no such function here`" & return & \
         "put `ScriptData ` & pName & return after sCalls" & return & \
         "return dictTestPick(empty, pName, `LiveCode Builder`)" & return & "end ideDocsFetchScriptData" & return & \
         "function ideDocsFetchLibraryNames" & return & "local tNames, tIndex" & return & "if sOlder is true then throw `no such function here`" & return & \
         "put `LibraryNames` & return after sCalls" & return & "repeat with tIndex = 1 to sCount" & return & \
         "if sEntries[tIndex][`library`] is not among the lines of tNames then put sEntries[tIndex][`library`] & return after tNames" & return & \
         "end repeat" & return & "return tNames" & return & "end ideDocsFetchLibraryNames" & return & \
         "function ideDocsFetchLibraryEntries pLibrary" & return & "if sOlder is true then throw `no such function here`" & return & \
         "put `LibraryEntries ` & pLibrary & return after sCalls" & return & \
         "return dictTestPick(pLibrary)" & return & "end ideDocsFetchLibraryEntries" into tStub
   replace "`" with quote in tStub
   if there is not a stack "mcbTestDocs" then
      create invisible stack "mcbTestDocs"
   end if
   set the script of stack "mcbTestDocs" to tStub
   set the _ideoverride of stack "mcbTestDocs" to true
   start using stack "mcbTestDocs"
   -- (where every test runs in one process, an index kept from another
   -- test's Dictionary is not this one's)
   xtaDictionaryForget
   dictTestAdd "LiveCode Script", "put", "command", "Places a <value> into a <container>.", empty, "1.0"
   dictTestAdd "LiveCode Script", "topStack", "function", "<return|Returns> the name of the topmost <stack>.", empty, "1.0"
   dictTestAdd "LiveCode Script", "length", "function", "<return|Returns> the number of characters in a string.", "len", "1.0"
   dictTestAdd "LiveCode Script", "icon", "property", "Specifies an image to display in a button.", empty, "1.0"
   dictTestAdd "LiveCode Script", "asin", "function", "Returns the arc sine of a number, in radians.", empty, "1.0"
   dictTestAdd "LiveCode Script", "on", "control structure", "Defines a message handler.", empty, "1.0"
   dictTestAdd "LiveCode Script", "ArrayToJSON", "function", "Parse an array to JSON", empty, "6.7"
   dictTestAdd "LiveCode Script", "microseconds", "function", "<return|Returns> the number of microseconds since the start of the <eon>.", "microsecond, microsec", "9.7.1"
   dictTestAdd "LiveCode Script", "matches", "operator", "Returns true if a string matches a wildcard pattern.", empty, "9.7.1"
   dictTestAdd "JSON Library", "JsonImport", "handler", "Parse JSON text into a LiveCode value.", empty, empty
   dictTestAdd "JSON Library", "JsonExport", "handler", "Format a LiveCode value as JSON text", empty, empty
   dictTestAdd "Data Grid", "dgData", "property", "Get or set the data array that the data grid will display.", empty, empty
   dictTestAdd "tsNet", "tsNetGet", "command", "Gets a URL without blocking.", empty, empty
   dictTestAdd "LiveCode Builder", "put", "statement", "Puts a value into a container.", empty, empty
   dictTestAdd "LiveCode Builder", "unsafe", "statement", "Marks statements that may call foreign handlers.", empty, empty
end TestMakeDictionary

-- Takes the made-up Dictionary away again, where tests share a process
private command TestRemoveDictionary
   if there is a stack "mcbTestDocs" then
      stop using stack "mcbTestDocs"
      delete stack "mcbTestDocs"
   end if
   xtaDictionaryForget
end TestRemoveDictionary

-- A term of xTalk Script answers as it always did, and reads nothing but
-- the entries of its name (a library's too, to say when there is one)
on TestLookupDictionaryOfXTalkScript
   local tReply, tText
   TestStart
   TestMakeDictionary
   put TestCall("lookup_dictionary", "{`term`:`put`}") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   TestAssert "the entry", not TestIsError(tReply) and line 1 of tText begins with ("The Dictionary's entry for" && quote & "put" & quote) \
         and "put (command)" is among the lines of tText and "Summary: Places a <value> into a <container>." is among the lines of tText
   TestAssert "xTalk Script's alone, with nothing of xTalk Builder's", not (tText contains "Builder") and not (tText contains "statement")
   TestAssert "only the entries of that name were read", dictTestCalls() is ("LCSData put" & return & "ScriptData put" & return)
   TestAssert "the text is what it was", tText is xtaDictionaryText("put", ideDocsFetchLCSData("put"))
   put TestText(TestCall("lookup_dictionary", "{`term`:`the topStack`}")) into tText
   TestAssert "the topStack is topStack", "topStack (function)" is among the lines of tText \
         and tText is xtaDictionaryText("topStack", ideDocsFetchLCSData("topStack"))
end TestLookupDictionaryOfXTalkScript

-- A term that is not of xTalk Script: a library's handler, the data grid's
-- property, an extension's command, a word of xTalk Builder
on TestLookupDictionaryOfALibrary
   local tReply, tText
   TestStart
   TestMakeDictionary
   put TestCall("lookup_dictionary", "{`term`:`JsonImport`}") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   TestAssert "a library's handler, with its library", not TestIsError(tReply) and "JsonImport (handler, JSON Library)" is among the lines of tText \
         and "Summary: Parse JSON text into a LiveCode value." is among the lines of tText and not (tText contains "no entry")
   put TestText(TestCall("lookup_dictionary", "{`term`:`dgData`}")) into tText
   TestAssert "the data grid's property", "dgData (property, Data Grid)" is among the lines of tText
   put TestText(TestCall("lookup_dictionary", "{`term`:`the dgData`}")) into tText
   TestAssert "with the before it", "dgData (property, Data Grid)" is among the lines of tText
   put TestText(TestCall("lookup_dictionary", "{`term`:`tsNetGet`}")) into tText
   TestAssert "an extension's command", "tsNetGet (command, tsNet)" is among the lines of tText
   put TestText(TestCall("lookup_dictionary", "{`term`:`unsafe`}")) into tText
   TestDiagnostic tText
   TestAssert "a word of xTalk Builder alone, which is said", "unsafe (statement, xTalk Builder)" is among the lines of tText \
         and line -1 of tText begins with "xTalk Builder is the language extensions are written in, not xTalk Script"
end TestLookupDictionaryOfALibrary

-- A term with no entry anywhere: what that does not mean, the entries
-- nearest it, and where it was looked for
on TestLookupDictionaryOfNoEntry
   local tReply, tText
   TestStart
   TestMakeDictionary
   put TestCall("lookup_dictionary", "{`term`:`json`}") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   TestAssert "no entry is not an error", not TestIsError(tReply)
   TestAssert "says so, and what that does not mean", line 1 of tText is ("The Dictionary has no entry for" && quote & "json" & quote & \
         ". That does not mean there is no such thing: a handler of a library that is not installed, or of the user's own stacks, is not in the Dictionary.")
   TestAssert "the nearest entries, each with its type, library and summary", line 2 to 5 of tText is ("The nearest entries:" & return & \
         "JsonExport (handler, JSON Library): Format a LiveCode value as JSON text" & return & \
         "JsonImport (handler, JSON Library): Parse JSON text into a LiveCode value." & return & \
         "ArrayToJSON (function, xTalk Script): Parse an array to JSON")
   TestAssert "and nothing a letter or two away", not (tText contains "icon") and not (tText contains "asin")
   TestAssert "the libraries it was looked for in", \
         line -1 of tText is "It was looked for in the 5 libraries the Dictionary has here: xTalk Script, JSON Library, Data Grid, tsNet, xTalk Builder."
   put TestText(TestCall("lookup_dictionary", "{`term`:`zzzzzz`}")) into tText
   TestAssert "nothing near: none named", not (tText contains "nearest") and the number of lines of tText is 3
end TestLookupDictionaryOfNoEntry

-- The index of every library is made when a term is first not found, and
-- again only when the Dictionary has other libraries than it had
on TestLookupDictionaryIndexIsMadeOnce
   local tText, tCalls
   TestStart
   TestMakeDictionary
   put TestText(TestCall("lookup_dictionary", "{`term`:`put`}")) into tText
   TestAssert "not for a term of xTalk Script", not (dictTestCalls() contains "Library")
   put TestText(TestCall("lookup_dictionary", "{`term`:`json`}")) into tText
   put dictTestCalls() into tCalls
   TestDiagnostic tCalls
   TestAssert "every library is read", "LibraryEntries LiveCode Script" is among the lines of tCalls and "LibraryEntries JSON Library" is among the lines of tCalls \
         and "LibraryEntries Data Grid" is among the lines of tCalls and "LibraryEntries tsNet" is among the lines of tCalls \
         and "LibraryEntries LiveCode Builder" is among the lines of tCalls
   dictTestForgetCalls
   put TestText(TestCall("lookup_dictionary", "{`term`:`zip`}")) into tText
   TestAssert "and not again", not (dictTestCalls() contains "LibraryEntries") and not (tText contains "nearest")
   -- An extension is installed
   dictTestAdd "Zip Library", "zipList", "handler", "Lists the files in a zip archive.", empty, empty
   dictTestForgetCalls
   put TestText(TestCall("lookup_dictionary", "{`term`:`zip`}")) into tText
   TestDiagnostic tText
   TestAssert "until the Dictionary has another library", dictTestCalls() contains "LibraryEntries Zip Library" \
         and "zipList (handler, Zip Library): Lists the files in a zip archive." is among the lines of tText \
         and line -1 of tText contains "the 6 libraries"
   dictTestForgetCalls
   xtaDictionaryForget
   put TestText(TestCall("lookup_dictionary", "{`term`:`zip`}")) into tText
   TestAssert "or the index is forgotten", dictTestCalls() contains "LibraryEntries LiveCode Script" and dictTestCalls() contains "LibraryEntries Zip Library"
end TestLookupDictionaryIndexIsMadeOnce

-- An IDE whose documentation library gives xTalk Script's entries only:
-- the lookup does what it did, and says that no other library was read
on TestLookupDictionaryOnAnOlderIDE
   local tReply, tText
   TestStart
   TestMakeDictionary
   dictTestSetOlder true
   put TestText(TestCall("lookup_dictionary", "{`term`:`put`}")) into tText
   TestAssert "xTalk Script's entry, as ever", "put (command)" is among the lines of tText
   put TestCall("lookup_dictionary", "{`term`:`JsonImport`}") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   TestAssert "a library's handler has no entry there", not TestIsError(tReply) \
         and line 1 of tText begins with ("The Dictionary has no entry for" && quote & "JsonImport" & quote)
   TestAssert "which is said", line -1 of tText is "It was looked for in xTalk Script alone: no other library of the Dictionary can be read in this IDE."
   put TestText(TestCall("lookup_dictionary", "{`term`:`json`}")) into tText
   TestAssert "the nearest of xTalk Script's entries", "ArrayToJSON (function, xTalk Script): Parse an array to JSON" is among the lines of tText \
         and not (tText contains "JsonImport")
end TestLookupDictionaryOnAnOlderIDE

-- Where there is no Dictionary at all, and with nothing asked for
on TestLookupDictionaryWithNoDictionary
   local tReply
   TestStart
   TestRemoveDictionary
   put TestCall("lookup_dictionary", "{`term`:`put`}") into tReply
   TestAssert "it cannot be read, which is an error", TestIsError(tReply) and TestText(tReply) is "The Dictionary cannot be read here."
   put TestCall("lookup_dictionary", "{}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "nothing to look up", TestIsError(tReply) and TestText(tReply) begins with "Give term, the name of an entry to read (topStack, not the topStack)"
end TestLookupDictionaryWithNoDictionary

-- search: a short list of the entries that have the words, the best first

on TestLookupDictionarySearch
   local tReply, tText
   TestStart
   TestMakeDictionary
   put TestCall("lookup_dictionary", "{`search`:`json`}") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   TestAssert "a list, best first", not TestIsError(tReply) and tText is ("3 entries of the Dictionary for" && quote & "json" & quote & ", best first:" & return & \
         "JsonExport (handler, JSON Library): Format a LiveCode value as JSON text" & return & \
         "JsonImport (handler, JSON Library): Parse JSON text into a LiveCode value." & return & \
         "ArrayToJSON (function, xTalk Script): Parse an array to JSON" & return & \
         "Give an entry's name as term, with its library, to read it whole.")
   put TestText(TestCall("lookup_dictionary", "{`search`:`parse json text`}")) into tText
   TestAssert "several words: the entry that has them all, then those that have some", line 1 of tText begins with "3 entries of the Dictionary for" \
         and line 2 of tText begins with "JsonImport (handler, JSON Library)"
   put TestText(TestCall("lookup_dictionary", "{`search`:`json banana`}")) into tText
   TestDiagnostic tText
   TestAssert "no entry with every word: those with the most", \
         line 1 of tText is ("No entry of the Dictionary has all of the words" && quote & "json banana" & quote & ". 3 entries with 1 of them, best first:")
   put TestCall("lookup_dictionary", "{`search`:`frobnicate`}") into tReply
   put TestText(tReply) into tText
   TestAssert "nothing found is said, and is not an error", not TestIsError(tReply) \
         and line 1 of tText is ("No entry of the Dictionary has" && quote & "frobnicate" & quote && "in its name or summary.") \
         and line -1 of tText is "Try one word, or another word for the same thing."
   put TestText(TestCall("lookup_dictionary", "{`search`:`lenght`}")) into tText
   TestDiagnostic tText
   TestAssert "a word spelt wrong: the nearest names", line 2 of tText is "The entries with the nearest names:" \
         and line 3 of tText is "length (function, xTalk Script): Returns the number of characters in a string."
   put TestText(TestCall("lookup_dictionary", "{`term`:`put`,`search`:`json`}")) into tText
   TestAssert "a term wins over a search", "put (command)" is among the lines of tText and not (tText contains "JsonImport")
   put TestCall("lookup_dictionary", "{}") into tReply
   TestAssert "nothing asked for: what to give", TestIsError(tReply) \
         and TestText(tReply) is "Give term, the name of an entry to read (topStack, not the topStack), or search, a word or two to find entries by."
end TestLookupDictionarySearch

-- type, library and new_only narrow a search, and with no words list what
-- they leave
on TestLookupDictionarySearchNarrowed
   local tReply, tText
   TestStart
   TestMakeDictionary
   put TestText(TestCall("lookup_dictionary", "{`search`:`json`,`type`:`handler`}")) into tText
   TestDiagnostic tText
   TestAssert "of a type", line 1 of tText is ("2 entries of the Dictionary for" && quote & "json" & quote && "(of type handler), best first:") \
         and not (tText contains "ArrayToJSON")
   put TestText(TestCall("lookup_dictionary", "{`search`:`url`,`library`:`tsnet`}")) into tText
   TestDiagnostic tText
   TestAssert "of a library", line 1 of tText is ("1 entry of the Dictionary for" && quote & "url" & quote && "(of a library named like" && quote & "tsnet" & quote & "), best first:") \
         and line 2 of tText is "tsNetGet (command, tsNet): Gets a URL without blocking."
   put TestText(TestCall("lookup_dictionary", "{`library`:`json`}")) into tText
   TestAssert "a library alone: its entries, by name", line 1 of tText is ("2 entries of the Dictionary (of a library named like" && quote & "json" & quote & "), by name:") \
         and line 2 of tText begins with "JsonExport" and line 3 of tText begins with "JsonImport"
   put TestCall("lookup_dictionary", "{`new_only`:true}") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   TestAssert "new in OXT-Beyond's engine", not TestIsError(tReply) and line 1 of tText is "2 entries of the Dictionary (new in OXT-Beyond's engine), by name:" \
         and line 2 of tText begins with "matches (operator, xTalk Script)" and line 3 of tText begins with "microseconds (function, xTalk Script)"
   TestAssert "which is explained", line -1 of tText begins with "New in OXT-Beyond's engine: introduced in version 9.7 or later"
   put TestText(TestCall("lookup_dictionary", "{`search`:`number`,`new_only`:true}")) into tText
   TestAssert "a word among the new", line 1 of tText begins with "1 entry of the Dictionary for" and line 2 of tText begins with "microseconds"
   put TestText(TestCall("lookup_dictionary", "{`search`:`number`,`new_only`:false}")) into tText
   TestAssert "new_only false does not narrow", line 1 of tText begins with "3 entries of the Dictionary for" and not (tText contains "New in")
   put TestText(TestCall("lookup_dictionary", "{`search`:`json`,`new_only`:true}")) into tText
   TestAssert "none left", line 1 of tText is ("No entry of the Dictionary has" && quote & "json" & quote && "in its name or summary (new in OXT-Beyond's engine).")
   put TestText(TestCall("lookup_dictionary", "{`type`:`widget`}")) into tText
   TestAssert "none of a type", line 1 of tText is "No entry of the Dictionary is of type widget."
   put TestText(TestCall("lookup_dictionary", "{`term`:`put`,`type`:`function`,`library`:`json`,`new_only`:true}")) into tText
   TestAssert "a term is read whatever would narrow a search", "put (command)" is among the lines of tText
end TestLookupDictionarySearchNarrowed

-- A search that finds many gives the first 25 and says how many more
on TestLookupDictionarySearchOfMany
   local tText, tIndex
   TestStart
   TestMakeDictionary
   repeat with tIndex = 1 to 30
      dictTestAdd "Made Up Library", "sample" & tIndex, "handler", "Does thing" && tIndex & ".", empty, empty
   end repeat
   put TestText(TestCall("lookup_dictionary", "{`search`:`sample`}")) into tText
   TestDiagnostic tText
   TestAssert "how many, and the first 25", line 1 of tText is ("30 entries of the Dictionary for" && quote & "sample" & quote & ", best first. The first 25:") \
         and the number of lines of tText is 28
   TestAssert "the shortest names first", line 2 of tText is "sample1 (handler, Made Up Library): Does thing 1."
   TestAssert "how many more, and how to narrow it", line 27 of tText is "And 5 more. Give a type or a library to narrow it, or other words to bring other entries first."
end TestLookupDictionarySearchOfMany

-- An IDE with xTalk Script's entries only, and one with no Dictionary
on TestLookupDictionarySearchOnAnOlderIDE
   local tReply, tText
   TestStart
   TestRemoveDictionary
   put TestCall("lookup_dictionary", "{`search`:`json`}") into tReply
   TestAssert "no Dictionary: it cannot be read, which is an error", TestIsError(tReply) and TestText(tReply) is "The Dictionary cannot be read here."
   TestMakeDictionary
   dictTestSetOlder true
   put TestCall("lookup_dictionary", "{`search`:`json`}") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   TestAssert "xTalk Script's entries are searched", not TestIsError(tReply) and line 1 of tText begins with "1 entry of the Dictionary for" \
         and line 2 of tText begins with "ArrayToJSON (function, xTalk Script)"
   TestAssert "and it says no other library was", line -1 of tText is "Only xTalk Script's entries can be read in this IDE, so no other library was searched."
end TestLookupDictionarySearchOnAnOlderIDE

-- A name that xTalk Script and a library both have (a widget's label):
-- term alone reads xTalk Script's entry, as ever, and says that the library
-- has one, and with its library the library's, which could not be read
-- whole at all
on TestLookupDictionaryOfANameTwoLibrariesHave
   local tText
   TestStart
   TestMakeDictionary
   dictTestAdd "LiveCode Script", "label", "property", "Specifies the text shown on a button.", empty, "1.0"
   dictTestAdd "Switch Button", "label", "property", "The text beside the switch.", empty, empty
   put TestText(TestCall("lookup_dictionary", "{`term`:`label`}")) into tText
   TestAssert "term alone: xTalk Script's entry, then which library has one too", tText is (xtaDictionaryText("label", ideDocsFetchLCSData("label")) & return & \
         "The library" && quote & "Switch Button" & quote && "has an entry named" && quote & "label" & quote && \
         "too. To read it, give library" && quote & "Switch Button" & quote && "with the term.")
   put TestText(TestCall("lookup_dictionary", "{`term`:`label`,`library`:`switch`}")) into tText
   TestDiagnostic tText
   TestAssert "with its library: the library's entry", "label (property, Switch Button)" is among the lines of tText \
         and "Summary: The text beside the switch." is among the lines of tText and not (tText contains "shown on a button")
   put TestText(TestCall("lookup_dictionary", "{`term`:`the label`,`library`:`Switch Button`}")) into tText
   TestAssert "with the before it", "label (property, Switch Button)" is among the lines of tText
   put TestText(TestCall("lookup_dictionary", "{`term`:`label`,`library`:`xtalk script`}")) into tText
   TestAssert "xTalk Script by its name", tText is xtaDictionaryText("label", ideDocsFetchLCSData("label"))
   put TestText(TestCall("lookup_dictionary", "{`term`:`put`,`library`:`builder`}")) into tText
   TestAssert "xTalk Builder's entry of a name xTalk Script has", "put (statement, xTalk Builder)" is among the lines of tText \
         and not ("put (command)" is among the lines of tText)
   put TestText(TestCall("lookup_dictionary", "{`term`:`label`,`library`:`json`}")) into tText
   TestDiagnostic line -1 of tText
   TestAssert "a library with no entry of the name: as without it, which is said", tText begins with xtaDictionaryText("label", ideDocsFetchLCSData("label")) \
         and line -1 of tText is ("No library named like" && quote & "json" & quote && "has an entry named" && quote & "label" & quote & \
         ", so this is the answer for" && quote & "label" & quote && "alone.")
   put TestText(TestCall("lookup_dictionary", "{`term`:`JsonImport`,`library`:`nosuch`}")) into tText
   TestAssert "the same for a library's own entry", "JsonImport (handler, JSON Library)" is among the lines of tText \
         and line -1 of tText begins with ("No library named like" && quote & "nosuch" & quote)
   put TestText(TestCall("lookup_dictionary", "{`term`:`zzzzzz`,`library`:`json`}")) into tText
   TestAssert "and for a name with no entry", line 1 of tText begins with "The Dictionary has no entry for" \
         and line -1 of tText begins with ("No library named like" && quote & "json" & quote)
   dictTestSetOlder true
   put TestText(TestCall("lookup_dictionary", "{`term`:`label`,`library`:`switch`}")) into tText
   TestAssert "an IDE that reads xTalk Script alone gives its entry", "label (property)" is among the lines of tText
end TestLookupDictionaryOfANameTwoLibrariesHave

--------------------------------------------------------------------------------
-- The handler index and block comments (read_script, edit_script,
-- search_scripts): a line inside /* */ is not code

-- A header comment with a line that begins "on Windows" was read as a
-- handler that held the whole script
on TestACommentIsNotAHandler
   local tStack, tReply, tScript
   TestStart
   put TestUserStack() into tStack
   put "/*" & return & "This library does things." & return & "on Windows it uses the registry, elsewhere a file." & return & "*/" & return & return & \
         "on first" & return & "  put 1" & return & "end first" & return & return & \
         "function second pA" & return & "  return pA + 1" & return & "end second" into tScript
   set the script of tStack to tScript
   put TestCall("read_script", "{`stack`:`" & kUserStack & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the handlers are the two real ones", TestText(tReply) contains "- on first, lines 6 to 8" \
         and TestText(tReply) contains "- function second, lines 10 to 12" and not (TestText(tReply) contains "on Windows, lines")
   put TestCall("read_script", "{`stack`:`" & kUserStack & "`,`handler`:`second`}") into tReply
   TestAssert "a handler after the comment is read by its name", not TestIsError(tReply) and TestText(tReply) contains "10: function second pA" \
         and not (TestText(tReply) contains "6: on first")
   put TestCall("search_scripts", "{`stack`:`" & kUserStack & "`,`text`:`return pA`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a line found is in its own handler", TestText(tReply) contains "line 11 (in function second): return pA + 1"
   put TestCall("search_scripts", "{`stack`:`" & kUserStack & "`,`text`:`registry`}") into tReply
   TestAssert "a line of the comment is in no handler", TestText(tReply) contains "line 3: on Windows it uses the registry"
   put TestCall("edit_script", "{`stack`:`" & kUserStack & "`,`handler`:`second`,`code`:`function second pA\n  return pA + 2\nend second`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "and it is replaced by its name", not TestIsError(tReply) and TestText(tReply) contains "Replaced the handler second" \
         and line 11 of the script of tStack is "  return pA + 2" and the number of lines of the script of tStack is 12
end TestACommentIsNotAHandler

-- A handler that is only inside a comment is not there: edit_script
-- changed the comment and said it had replaced the handler, and with
-- delete it emptied the comment
on TestACommentedOutHandlerIsLeftAlone
   local tStack, tReply, tScript
   TestStart
   put TestUserStack() into tStack
   put "/*" & return & "on oldThing" & return & "  put 0" & return & "end oldThing" & return & "*/" & return & \
         "on newThing" & return & "  put 1" & return & "end newThing" into tScript
   set the script of tStack to tScript
   put TestCall("read_script", "{`stack`:`" & kUserStack & "`,`handler`:`oldThing`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "it is not read as a handler", TestIsError(tReply) and TestText(tReply) contains "no handler named" \
         and TestText(tReply) contains "- on newThing, lines 6 to 8"
   put TestCall("edit_script", "{`stack`:`" & kUserStack & "`,`handler`:`oldThing`,`delete`:true}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "deleting it changes nothing", TestIsError(tReply) and TestText(tReply) contains "no handler named" \
         and line 1 to 8 of the script of tStack is tScript and the number of lines of the script of tStack is 8
   put TestCall("edit_script", "{`stack`:`" & kUserStack & "`,`handler`:`oldThing`,`code`:`on oldThing\n  put 5\nend oldThing`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a handler of its name is added, and the comment stays as it was", not TestIsError(tReply) \
         and TestText(tReply) contains "Added the handler oldThing" and line 1 to 8 of the script of tStack is tScript \
         and line -3 of the script of tStack is "on oldThing" and line -2 of the script of tStack is "  put 5"
end TestACommentedOutHandlerIsLeftAlone

-- What opens a comment and what does not: one that opens and closes on
-- one line, a /* inside a quoted literal, and a /* after --, # or //
on TestWhereABlockCommentBegins
   local tStack, tReply, tScript
   TestStart
   put TestUserStack() into tStack
   put "/* one line */ on a" & return & "  put " & quote & "/*" & quote & " into tOpen" & return & "end a" & return & \
         "-- not this either: /*" & return & "on b" & return & "  put 1 /* inside */ + 2 into tSum /* and" & return & \
         "on notOne" & return & "end notOne" & return & "*/" & return & "end b" & return & \
         "# nor this /*" & return & "// nor this /*" & return & "function c" & return & "  return 3" & return & "end c" & return & \
         "/*/ on d" & return & "end d" & return & "on e" & return & "  put 1 + \ /* nor here" & return & "  2 into tSum" & return & "end e" & return & \
         "on f" & return & "end f" into tScript
   set the script of tStack to tScript
   put TestCall("read_script", "{`stack`:`" & kUserStack & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a handler after a comment on its own line", TestText(tReply) contains "- on a, lines 1 to 3"
   TestAssert "a literal and a line comment open nothing, and a comment's handler is not one", \
         TestText(tReply) contains "- on b, lines 5 to 10" and not (TestText(tReply) contains "notOne, lines")
   TestAssert "the handler after them all", TestText(tReply) contains "- function c, lines 13 to 15"
   TestAssert "a comment closed by its own star, and a /* after the backslash that carries a line on", \
         TestText(tReply) contains "- on d, lines 16 to 17" and TestText(tReply) contains "- on f, lines 22 to 23"
   -- The engine reads the script the same way
   dispatch "a" to tStack
   TestAssert "the engine has them as handlers too", it is "handled"
   dispatch "d" to tStack
   TestAssert "the one after /*/", it is "handled"
   dispatch "f" to tStack
   TestAssert "and the one after the backslash", it is "handled"
   dispatch "notOne" to tStack
   TestAssert "but not the one in the comment", it is "unhandled"
end TestWhereABlockCommentBegins

--------------------------------------------------------------------------------
-- ide_info: which IDE, engine and platform this is, and what is installed

-- The fonts the engine names that are fonts: its own stand-in names, such
-- as "(Default)", are not
private function TestRealFonts
   local tName, tFonts
   repeat for each line tName in the fontNames
      if tName is not empty and char 1 of tName is not "(" then
         put tName & return after tFonts
      end if
   end repeat
   return tFonts
end TestRealFonts

-- With no IDE (as here), what the engine itself knows, and nothing made up
-- for the rest
on TestIdeInfoSaysWhatTheEngineKnows
   local tReply, tText, tFonts, tHello
   TestStart
   put TestCall("ide_info") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   TestAssert "the IDE by its name, and the engine's version and build", not TestIsError(tReply) and tText contains "- IDE: OXT-Beyond" \
         and tText contains ("- Engine: version" && the version & ", build" && the buildNumber)
   TestAssert "the platform, as the engine names it", tText contains "- Platform:" and tText contains the platform \
         and tText contains ("- Processor:" && the processor) and tText contains ("- System version:" && the systemVersion)
   TestAssert "no IDE here: no version of it and no extensions are made up", not (tText contains "- IDE: OXT-Beyond, version") \
         and not (tText contains "Extensions installed")
   put TestRealFonts() into tFonts
   if tFonts is empty then
      TestAssert "no fonts, no word of them", not (tText contains "Fonts")
   else
      TestAssert "how many fonts, and how to get their names", tText contains ("-" && the number of lines of tFonts && "fonts are installed") \
            and tText contains "fonts true" and not (tText contains (return & line 1 of tFonts & return))
      put TestCall("ide_info", "{`fonts`:true}") into tReply
      TestAssert "their names when asked", not TestIsError(tReply) and (TestText(tReply) & return) contains (return & line 1 of tFonts & return) \
            and (TestText(tReply) & return) contains (return & line -1 of tFonts & return) and not (TestText(tReply) contains "(Default)")
   end if
   -- The tool's place among the others, which the MCP server's list follows
   put xtaJsonParse(mcbHandleLine("{" & quote & "id" & quote & ":1," & quote & "token" & quote & ":" & quote & TestToken() & quote & "," & \
         quote & "method" & quote & ":" & quote & "hello" & quote & "}")) into tHello
   TestAssert "it is listed right after ide_context", xtaJsonText(xtaJsonMember(tHello, "tools")) contains ",ide_context,ide_info,read_stack," \
         and "ide_info" is among the lines of mcbToolNames()
   put TestCall("ide_context") into tReply
   TestAssert "ide_context says what it said before", not (TestText(tReply) contains "Engine:") and not (TestText(tReply) contains "fonts")
end TestIdeInfoSaysWhatTheEngineKnows

-- With an IDE to ask (a stand-in of the test's own): its version, and the
-- extensions it has installed, widget kinds and libraries apart
on TestIdeInfoAsksTheIDE
   local tReply, tText, tStub
   TestStart
   put "function oxtComponentsVersion" & return & "return " & quote & "0.9.9-test" & quote & return & "end oxtComponentsVersion" & return & \
         "function revIDEExtensions pType, pStatus" & return & "local tAll" & return & \
         "if pType is not empty or pStatus is not " & quote & "installed" & quote & " then return empty" & return & \
         "mcbTestExtension tAll, " & quote & "com.livecode.widget.svgpath,SVG Icon,widget,1.0.2" & quote & return & \
         "mcbTestExtension tAll, " & quote & "com.livecode.library.json,JSON Library,library,1.0.0" & quote & return & \
         "mcbTestExtension tAll, " & quote & "com.livecode.widget.clock,Clock,widget," & quote & return & \
         "mcbTestExtension tAll, " & quote & "org.example.module.thing,,module,2.1" & quote & return & \
         "return tAll" & return & "end revIDEExtensions" & return & \
         "on mcbTestExtension @xAll, pRecord" & return & "put item 1 of pRecord into xAll[item 1 of pRecord][" & quote & "name" & quote & "]" & return & \
         "put item 2 of pRecord into xAll[item 1 of pRecord][" & quote & "title" & quote & "]" & return & \
         "put item 3 of pRecord into xAll[item 1 of pRecord][" & quote & "type" & quote & "]" & return & \
         "put item 4 of pRecord into xAll[item 1 of pRecord][" & quote & "version" & quote & "]" & return & \
         "end mcbTestExtension" into tStub
   create invisible stack "mcbTestInfoIDE"
   set the script of stack "mcbTestInfoIDE" to tStub
   set the _ideoverride of stack "mcbTestInfoIDE" to true
   start using stack "mcbTestInfoIDE"
   put TestCall("ide_info") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   stop using stack "mcbTestInfoIDE"
   delete stack "mcbTestInfoIDE"
   TestAssert "the IDE's version", not TestIsError(tReply) and tText contains "- IDE: OXT-Beyond, version 0.9.9-test"
   TestAssert "the widget kinds, by name, with title and version", tText contains "Extensions installed (4)" \
         and tText contains ("Widgets (a widget's widget_kind in make_changes):" & return & "- com.livecode.widget.clock: Clock" & return & \
         "- com.livecode.widget.svgpath: SVG Icon, version 1.0.2" & return)
   TestAssert "the libraries", tText contains ("Libraries:" & return & "- com.livecode.library.json: JSON Library, version 1.0.0")
   TestAssert "and the rest, each with its kind", tText contains ("Other extensions:" & return & "- org.example.module.thing (module), version 2.1")
end TestIdeInfoAsksTheIDE

-- The report from what was found (mcbInfoText), with facts of the test's
-- own: the screens, and a part that was not found left out
on TestIdeInfoLeavesOutWhatIsNotKnown
   local tFacts, tText
   TestStart
   put "OtherTalk" into tFacts["ide"]
   put "9.6.3" into tFacts["engine"]
   put "15000" into tFacts["build"]
   put "Win32" into tFacts["platform"]
   put "x86_64" into tFacts["processor"]
   put "NT 10.0" into tFacts["system"]
   put "0,0,1920,1080" & return & "1920,0,3200,1024" into tFacts["screens"]
   put "0,0,1920,1040" & return & "1920,0,3200,1024" into tFacts["working"]
   put "Arial" & return & "(Default)" & return & "Courier New" into tFacts["fonts"]
   put mcbInfoText(tFacts, false) into tText
   TestDiagnostic tText
   TestAssert "the IDE and engine as given", tText contains "- IDE: OtherTalk" & return and tText contains "- Engine: version 9.6.3, build 15000"
   TestAssert "Windows by its name and by the engine's word", tText contains "- Platform: Windows (the platform is Win32)"
   TestAssert "each screen, its size and its place", tText contains "- Screen 1: 1920 by 1080 pixels (rect 0,0,1920,1080; without the system's bars 0,0,1920,1040)" \
         and tText contains "- Screen 2: 1280 by 1024 pixels (rect 1920,0,3200,1024)"
   TestAssert "the fonts counted, without the engine's stand-in names", tText contains "- 2 fonts are installed" and not (tText contains "Courier New")
   TestAssert "extensions that were not read are not spoken of", not (tText contains "Extensions") and not (tText contains "Widgets")
   put mcbInfoText(tFacts, true) into tText
   TestAssert "the fonts by name when asked", tText contains ("Arial" & return & "Courier New") and not (tText contains "(Default)")
   -- An IDE that was asked and has none installed says so
   put true into tFacts["extensionsRead"]
   put empty into tFacts["screens"]
   put empty into tFacts["fonts"]
   put mcbInfoText(tFacts, false) into tText
   TestAssert "none installed is said, when the IDE was asked", tText contains "Extensions installed (0)"
   TestAssert "no screens and no fonts known: neither part is there", not (tText contains "Screen") and not (tText contains "Fonts") \
         and not (tText contains "fonts")
end TestIdeInfoLeavesOutWhatIsNotKnown

--------------------------------------------------------------------------------
-- Read Only, and a switch per tool: the user's two choices in the bridge's
-- menu, which the bridge honours where a call is dispatched

constant kTestChangingTools = "make_changes,edit_script,run_code,save_stack,undo_changes,stop_paused_script,answer_dialog,import_hypercard,set_asking,close_stack,set_script_from_file,set_quiet,restart_ide"
constant kTestReadingTools = "xtalk_guide,list_stacks,ide_context,ide_info,read_stack,read_script,search_scripts,look_at_card,lookup_dictionary,check_code,list_changes,debug_state,wait_until,open_stack,show_in_ide"

-- The IDE's preferences, for the plugin's own stack: a stack in use that
-- keeps them in memory. Stopped and deleted by TestPrefsGone.
private command TestPrefsStandIn
   create invisible stack "mcbTestPrefs"
   set the _ideoverride of stack "mcbTestPrefs" to true
   set the script of stack "mcbTestPrefs" to "local sPrefs" & return & \
         "function revIDEGetPreference pName" & return & "return sPrefs[pName]" & return & "end revIDEGetPreference" & return & \
         "on revIDESetPreference pName, pValue" & return & "put pValue into sPrefs[pName]" & return & "end revIDESetPreference" & return
   start using stack "mcbTestPrefs"
end TestPrefsStandIn

private command TestPrefsGone
   stop using stack "mcbTestPrefs"
   delete stack "mcbTestPrefs"
end TestPrefsGone

on TestReadOnlyRefusesWhatChanges
   local tStack, tReply, tTool, tRefused, tLetThrough, tNames
   TestStart
   put TestUserStack() into tStack
   mcbTestSetAnswer true
   TestAssert "off until the user turns it on", mcbIsReadOnly() is false and mcbToolsOff() is empty
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & kUserStack & "`,`code`:`set the cRan of this stack to 1`}") into tReply
   TestAssert "a run goes ahead while it is off", not TestIsError(tReply) and the cRan of tStack is 1
   mcbSetReadOnly true
   TestAssert "on", mcbIsReadOnly()
   put mcbChangingTools() into tNames
   replace return with comma in tNames
   TestAssert "the tools that change things, every one named", the number of items of tNames is the number of items of kTestChangingTools
   repeat for each item tTool in kTestChangingTools
      put TestCall(tTool) into tReply
      if tTool is not among the items of tNames or not TestIsError(tReply) or not (TestText(tReply) contains "the user turned changes off") \
            or not (TestText(tReply) contains "Read Only") or not (TestText(tReply) contains tTool) then
         put tTool & space after tRefused
      end if
   end repeat
   TestDiagnostic TestText(tReply)
   TestAssert "each tool that can change something is refused:" && tRefused, tRefused is empty
   TestAssert "the refusal is one sentence", the number of lines of TestText(tReply) is 1
   repeat for each item tTool in kTestReadingTools
      put TestCall(tTool) into tReply
      if TestText(tReply) begins with "Nothing was done: the user turned" then
         put tTool & space after tLetThrough
      end if
   end repeat
   TestAssert "each tool that reads goes on working:" && tLetThrough, tLetThrough is empty
   put TestCall("read_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "a stack is still read", not TestIsError(tReply) and TestText(tReply) contains kUserStack
   -- Every tool is on one side or the other: one that is not known to
   -- read is refused
   put empty into tLetThrough
   repeat for each line tTool in mcbToolNames()
      if tTool is not among the items of kTestReadingTools and tTool is not among the items of tNames then
         put tTool & space after tLetThrough
      end if
   end repeat
   TestAssert "no tool is on neither side:" && tLetThrough, tLetThrough is empty
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & kUserStack & "`,`code`:`set the cRan of this stack to 2`}") into tReply
   TestAssert "code does not run", TestIsError(tReply) and the cRan of tStack is 1
   put TestCall("edit_script", "{`stack`:`" & kUserStack & "`,`handler`:`mouseUp`,`code`:`on mouseUp\nbeep\nend mouseUp`}") into tReply
   TestAssert "a script is not changed", TestIsError(tReply) and the script of tStack is empty
   TestAssert "and the user is asked nothing about what is refused", the number of lines of mcbTestAsked() is 1
   put TestCall("no_such_tool") into tReply
   TestAssert "a tool that does not exist is still said not to exist", TestText(tReply) contains "There is no tool named"
   put TestCall("ide_info") into tReply
   TestAssert "ide_info says that Read Only is on, and what is refused", TestText(tReply) contains "Read Only is on" and TestText(tReply) contains "run_code"
   mcbSetReadOnly false
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & kUserStack & "`,`code`:`set the cRan of this stack to 3`}") into tReply
   TestAssert "changes allowed again: a run goes ahead", not TestIsError(tReply) and the cRan of tStack is 3
   put TestCall("ide_info") into tReply
   TestAssert "ide_info says nothing of the switches while none is used", not (TestText(tReply) contains "Read Only") and not (TestText(tReply) contains "The bridge")
end TestReadOnlyRefusesWhatChanges

on TestAToolTurnedOffIsRefused
   local tStack, tReply
   TestStart
   put TestUserStack() into tStack
   mcbTestSetAnswer true
   mcbSetToolsOff "read_script, save_stack" & return & "no_such_tool,read_script"
   TestAssert "the tools turned off are kept by name, once each", mcbToolsOff() is "read_script,save_stack"
   put TestCall("read_script", "{`stack`:`" & kUserStack & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a tool turned off is refused, in one sentence that says who turned it off", TestIsError(tReply) \
         and TestText(tReply) contains "the user turned the tool read_script off" and the number of lines of TestText(tReply) is 1
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "so is one that changes things, without a question", TestIsError(tReply) and TestText(tReply) contains "turned the tool save_stack off" \
         and mcbTestAsked() is empty
   put TestCall("read_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "the other tools go on working", not TestIsError(tReply)
   put TestCall("ide_info") into tReply
   TestAssert "ide_info names the tools turned off", TestText(tReply) contains "Tools the user turned off, which are refused: read_script, save_stack"
   -- set_asking is the one tool that changes a choice of the user's: it
   -- changes neither of these
   put TestCall("set_asking", "{`ask`:false}") into tReply
   TestAssert "set_asking stops the asking, on the user's yes", not TestIsError(tReply) and mcbIsUnasked()
   put TestCall("set_asking", "{`ask`:true}") into tReply
   TestAssert "and starts it again", not TestIsError(tReply) and not mcbIsUnasked()
   TestAssert "set_asking leaves the tools turned off as they were", mcbToolsOff() is "read_script,save_stack" and not mcbIsReadOnly()
   mcbSetReadOnly true
   put TestCall("set_asking", "{`ask`:false}") into tReply
   TestAssert "with Read Only on, set_asking is refused and Read Only stays", TestIsError(tReply) and TestText(tReply) contains "Read Only" \
         and mcbIsReadOnly() and not mcbIsUnasked()
   put TestCall("read_script", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "a tool turned off says so, with Read Only on too", TestText(tReply) contains "turned the tool read_script off"
   -- Stopping the bridge is not the user's menu: both stay
   mcbServerStop
   TestStart
   TestAssert "a bridge stopped and started keeps both", mcbIsReadOnly() and mcbToolsOff() is "read_script,save_stack"
   put TestCall("read_script", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "and refuses as before", TestIsError(tReply) and TestText(tReply) contains "turned the tool read_script off"
   mcbSetReadOnly false
   mcbSetToolsOff empty
   put TestCall("read_script", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "turned on again, the tool works", not TestIsError(tReply) and mcbToolsOff() is empty
end TestAToolTurnedOffIsRefused

on TestTheLinkHonoursTheSwitches
   local tStack, tReply
   TestStartLink
   put TestUserStack() into tStack
   mcbTestSetAnswer true
   mcbSetReadOnly true
   put TestLinkCall("run_code", "{`where`:`stack`,`stack`:`" & kUserStack & "`,`code`:`set the cRan of this stack to 1`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the web IDE's link refuses a run while Read Only is on", TestIsError(tReply) and TestText(tReply) contains "the user turned changes off" \
         and the cRan of tStack is empty and mcbTestAsked() is empty
   put TestLinkCall("list_stacks") into tReply
   TestAssert "and still reads", not TestIsError(tReply) and TestText(tReply) contains kUserStack
   mcbSetToolsOff "list_stacks"
   put TestLinkCall("list_stacks") into tReply
   TestAssert "a tool turned off is refused over the link", TestIsError(tReply) and TestText(tReply) contains "turned the tool list_stacks off"
   mcbSetReadOnly false
   mcbSetToolsOff empty
end TestTheLinkHonoursTheSwitches

-- The plugin's own stack keeps the two choices as preferences and gives
-- them to the bridge: at once when the user chooses, and before a bridge
-- that starts takes its first request
on TestTheMenusSwitchesAreKept
   local tPlugin, tWindow, tIndex, tTicks, tOff, tNames, tFramed
   TestStart
   TestPrefsStandIn
   put TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.mcpbridge/mcpbridge.livecodescript" into tPlugin
   dispatch "mcbApplySwitches" to stack tPlugin
   TestAssert "nothing chosen: every tool is on", it is "handled" and not mcbIsReadOnly() and mcbToolsOff() is empty
   dispatch "mcbChooseReadOnly" to stack tPlugin with true
   TestAssert "Read Only is kept, and the bridge has it at once", revIDEGetPreference("cMcpBridge,readOnly") is true and mcbIsReadOnly()
   dispatch "mcbChooseToolsOff" to stack tPlugin with "save_stack" & return & "run_code"
   TestAssert "so are the tools turned off", revIDEGetPreference("cMcpBridge,toolsOff") is "save_stack,run_code" and mcbToolsOff() is "save_stack,run_code"
   -- A new session: the bridge's library is loaded with nothing set, and
   -- the plugin gives it what was kept
   mcbSetReadOnly false
   mcbSetToolsOff empty
   dispatch "mcbApplySwitches" to stack tPlugin
   TestAssert "both reach a bridge that starts", mcbIsReadOnly() and mcbToolsOff() is "save_stack,run_code"
   dispatch "mcbChooseReadOnly" to stack tPlugin with false
   TestAssert "Allow Changes puts Read Only off, and leaves the tools", revIDEGetPreference("cMcpBridge,readOnly") is false and not mcbIsReadOnly() \
         and mcbToolsOff() is "save_stack,run_code"

   -- The Tools window: a tick per tool
   dispatch function "mcbBuildToolsWindow" to stack tPlugin with mcbToolNames(), mcbToolsOff(), mcbChangingTools(), true
   put the result into tWindow
   TestAssert "the window is built, not yet shown", there is a tWindow and the visible of tWindow is false
   repeat with tIndex = 1 to the number of buttons of card 1 of tWindow
      if the cTool of button tIndex of card 1 of tWindow is not empty then
         put the cTool of button tIndex of card 1 of tWindow & return after tNames
         if the hilite of button tIndex of card 1 of tWindow then
            add 1 to tTicks
         end if
         if the hiliteBorder of button tIndex of card 1 of tWindow then
            put true into tFramed
         end if
      end if
   end repeat
   sort lines of tNames
   put mcbToolNames() into tOff
   sort lines of tOff
   TestAssert "a tick box for every tool", line 1 to -1 of tNames is tOff
   TestAssert "ticked, but for the two turned off", tTicks is the number of lines of mcbToolNames() - 2 \
         and the hilite of button "Tool save_stack" of card 1 of tWindow is false and the hilite of button "Tool read_script" of card 1 of tWindow
   TestAssert "drawn as the Tools palette's are, with no frame around a tick", tFramed is empty
   TestAssert "it says that Read Only is on", there is a field "Read Only" of card 1 of tWindow
   set the hilite of button "Tool run_code" of card 1 of tWindow to true
   set the hilite of button "Tool look_at_card" of card 1 of tWindow to false
   dispatch function "mcbToolsWindowOff" to stack tPlugin
   put the result into tOff
   TestAssert "the ticks are read back", the number of items of tOff is 2 and "save_stack" is among the items of tOff and "look_at_card" is among the items of tOff
   -- Cancel keeps nothing
   dispatch "mcbToolsWindowDone" to stack tPlugin with false
   TestAssert "Cancel leaves the choice as it was", revIDEGetPreference("cMcpBridge,toolsOff") is "save_stack,run_code" and the mode of tWindow is 0
   wait 100 milliseconds with messages
   TestAssert "and the window goes", there is not a stack "revMcpBridgeTools"
   -- OK keeps the ticks
   dispatch function "mcbBuildToolsWindow" to stack tPlugin with mcbToolNames(), mcbToolsOff(), mcbChangingTools(), false
   put the result into tWindow
   TestAssert "without Read Only it does not speak of it", there is not a field "Read Only" of card 1 of tWindow
   set the hilite of button "Tool run_code" of card 1 of tWindow to true
   dispatch "mcbToolsWindowDone" to stack tPlugin with true
   TestAssert "OK keeps the ticks, and the bridge has them at once", revIDEGetPreference("cMcpBridge,toolsOff") is "save_stack" and mcbToolsOff() is "save_stack"
   wait 100 milliseconds with messages
   TestAssert "and the window goes again", there is not a stack "revMcpBridgeTools"
   mcbSetToolsOff empty
   delete stack "org.openxtalk.plugin.mcpbridge"
   TestPrefsGone
end TestTheMenusSwitchesAreKept

--------------------------------------------------------------------------------
-- Add to Claude Desktop: where Claude keeps its settings, where Node.js
-- is when it is not on the PATH, and the copy kept of the user's own
-- file. With stand-in folders: the Windows and Mac places are not run on
-- those systems here.

-- Creates the folder pFolder and those above it
private command TestMakeFolders pFolder
   local tAbove
   if pFolder is empty or there is a folder pFolder then
      exit TestMakeFolders
   end if
   set the itemDelimiter to slash
   put item 1 to -2 of pFolder into tAbove
   TestMakeFolders tAbove
   create folder pFolder
end TestMakeFolders

private command TestMakeFile pFile
   set the itemDelimiter to slash
   TestMakeFolders item 1 to -2 of pFile
   put "x" into url ("binfile:" & pFile)
end TestMakeFile

-- Deletes a stand-in folder and all in it: only one of these tests' own,
-- in the temporary folder
private command TestRemoveTree pFolder
   local tName
   if not (pFolder begins with (specialFolderPath("temporary") & "/mcbtest-")) or there is not a folder pFolder then
      exit TestRemoveTree
   end if
   repeat for each line tName in files(pFolder)
      delete file (pFolder & slash & tName)
   end repeat
   repeat for each line tName in folders(pFolder)
      if tName is not ".." and tName is not "." then
         TestRemoveTree pFolder & slash & tName
      end if
   end repeat
   delete folder pFolder
end TestRemoveTree

on TestClaudesSettingsFilesAreFound
   local tPlugin, tRoot, tFolders, tFiles, tStore
   put TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.mcpbridge/mcpbridge.livecodescript" into tPlugin
   put specialFolderPath("temporary") & "/mcbtest-claude-" & the milliseconds into tRoot
   put tRoot & "/Roaming" into tFolders["appData"]
   put tRoot & "/Local" into tFolders["localAppData"]
   put tRoot & "/home" into tFolders["home"]
   TestMakeFolders tRoot & "/Roaming"
   TestMakeFolders tRoot & "/Local"
   -- Windows with Claude's own installer, or no Claude yet: the usual file
   dispatch function "mcbClaudeConfigFiles" to stack tPlugin with "Win32", tFolders
   put the result into tFiles
   TestAssert "Windows: the usual file, as before", it is "handled" and tFiles is (tRoot & "/Roaming/Claude/claude_desktop_config.json")
   -- Claude from the Microsoft Store keeps its settings in its package
   TestMakeFolders tRoot & "/Local/Packages/Claude_pzs8sxrjxfjjc"
   TestMakeFolders tRoot & "/Local/Packages/Clipchamp.Clipchamp_yxz26nhyzhsrt"
   TestMakeFolders tRoot & "/Local/Packages/NotClaude_abc"
   put tRoot & "/Local/Packages/Claude_pzs8sxrjxfjjc/LocalCache/Roaming/Claude/claude_desktop_config.json" into tStore
   dispatch function "mcbClaudeConfigFiles" to stack tPlugin with "Win32", tFolders
   put the result into tFiles
   TestDiagnostic tFiles
   TestAssert "Windows, Claude from the Store: the file in its package, and only that", tFiles is tStore
   -- Both installs: both files, the Store's first
   TestMakeFolders tRoot & "/Roaming/Claude"
   dispatch function "mcbClaudeConfigFiles" to stack tPlugin with "Win32", tFolders
   put the result into tFiles
   TestAssert "Windows, both installs: both files", tFiles is (tStore & return & tRoot & "/Roaming/Claude/claude_desktop_config.json")
   dispatch function "mcbClaudeConfigFiles" to stack tPlugin with "MacOS", tFolders
   TestAssert "a Mac: in the user's Library, as before", the result is (tRoot & "/home/Library/Application Support/Claude/claude_desktop_config.json")
   dispatch function "mcbClaudeConfigFiles" to stack tPlugin with "Linux", tFolders
   TestAssert "elsewhere: in .config, as before", the result is (tRoot & "/home/.config/Claude/claude_desktop_config.json")
   put tRoot & "/xdg" into tFolders["xdgConfig"]
   dispatch function "mcbClaudeConfigFiles" to stack tPlugin with "Linux", tFolders
   TestAssert "or where XDG_CONFIG_HOME says", the result is (tRoot & "/xdg/Claude/claude_desktop_config.json")
   delete stack "org.openxtalk.plugin.mcpbridge"
   TestRemoveTree tRoot
end TestClaudesSettingsFilesAreFound

on TestNodeIsFoundWhereInstallersPutIt
   local tPlugin, tRoot, tFolders, tNode
   put TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.mcpbridge/mcpbridge.livecodescript" into tPlugin
   put specialFolderPath("temporary") & "/mcbtest-node-" & the milliseconds into tRoot
   put tRoot into tFolders["root"]
   put tRoot & "/home" into tFolders["home"]
   TestMakeFolders tRoot & "/home"
   dispatch function "mcbNodeByPath" to stack tPlugin with "MacOS", tFolders
   TestAssert "no Node.js anywhere: none is named", it is "handled" and the result is empty
   -- nvm keeps a folder per version: the newest by its numbers, which
   -- sorted as text would be 9.11.2
   TestMakeFile tRoot & "/home/.nvm/versions/node/v9.11.2/bin/node"
   TestMakeFile tRoot & "/home/.nvm/versions/node/v20.11.1/bin/node"
   TestMakeFile tRoot & "/home/.nvm/versions/node/v18.20.4/bin/node"
   TestMakeFolders tRoot & "/home/.nvm/versions/node/v22.1.0"
   dispatch function "mcbNodeByPath" to stack tPlugin with "Linux", tFolders
   put the result into tNode
   TestDiagnostic tNode
   TestAssert "nvm: its newest version that has a node program", tNode is (tRoot & "/home/.nvm/versions/node/v20.11.1/bin/node")
   -- fnm's default version and Volta come before a guess at nvm's
   TestMakeFile tRoot & "/home/.local/share/fnm/aliases/default/bin/node"
   dispatch function "mcbNodeByPath" to stack tPlugin with "Linux", tFolders
   TestAssert "fnm: its default version", the result is (tRoot & "/home/.local/share/fnm/aliases/default/bin/node")
   TestMakeFile tRoot & "/home/.volta/bin/node"
   dispatch function "mcbNodeByPath" to stack tPlugin with "Linux", tFolders
   TestAssert "Volta", the result is (tRoot & "/home/.volta/bin/node")
   -- A Mac's installers, which an app opened from the Finder does not
   -- have on its PATH
   TestMakeFile tRoot & "/opt/homebrew/bin/node"
   dispatch function "mcbNodeByPath" to stack tPlugin with "MacOS", tFolders
   TestAssert "a Mac: Homebrew's", the result is (tRoot & "/opt/homebrew/bin/node")
   dispatch function "mcbNodeByPath" to stack tPlugin with "Linux", tFolders
   TestAssert "which is not looked for elsewhere", the result is (tRoot & "/home/.volta/bin/node")
   TestMakeFile tRoot & "/usr/local/bin/node"
   dispatch function "mcbNodeByPath" to stack tPlugin with "MacOS", tFolders
   TestAssert "nodejs.org's installer first", the result is (tRoot & "/usr/local/bin/node")
   -- Windows
   put empty into tFolders
   put tRoot & "/Roaming" into tFolders["appData"]
   put tRoot & "/Local" into tFolders["localAppData"]
   put tRoot & "/Program Files" into tFolders["programFiles"]
   dispatch function "mcbNodeByPath" to stack tPlugin with "Win32", tFolders
   TestAssert "Windows, no Node.js: none is named", the result is empty
   TestMakeFile tRoot & "/Roaming/nvm/v18.20.4/node.exe"
   TestMakeFile tRoot & "/Roaming/nvm/v20.11.1/node.exe"
   dispatch function "mcbNodeByPath" to stack tPlugin with "Win32", tFolders
   TestAssert "Windows: nvm's newest version", the result is (tRoot & "/Roaming/nvm/v20.11.1/node.exe")
   TestMakeFile tRoot & "/Program Files/nodejs/node.exe"
   dispatch function "mcbNodeByPath" to stack tPlugin with "Win32", tFolders
   TestAssert "Windows: nodejs.org's installer first", the result is (tRoot & "/Program Files/nodejs/node.exe")
   delete stack "org.openxtalk.plugin.mcpbridge"
   TestRemoveTree tRoot
end TestNodeIsFoundWhereInstallersPutIt

on TestTheFirstCopyOfClaudesSettingsIsKept
   local tPlugin, tRoot, tFile, tOriginal, tSecond, tDone, tParsed, tNew
   TestStart
   put TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.mcpbridge/mcpbridge.livecodescript" into tPlugin
   put specialFolderPath("temporary") & "/mcbtest-config-" & the milliseconds into tRoot
   put tRoot & "/a/Claude/claude_desktop_config.json" into tFile
   TestMakeFile tFile
   put "{" & quote & "globalShortcut" & quote & ": " & quote & "Ctrl+Space" & quote & "}" into tOriginal
   put tOriginal into url ("binfile:" & tFile)
   dispatch function "mcbWriteClaudeConfig" to stack tPlugin with tFile, "oxt-beyond", "/opt/server.js", empty, "node"
   put the result into tDone
   TestAssert "the entry is added", it is "handled" and tDone["problem"] is empty
   put xtaJsonParse(textDecode(url ("binfile:" & tFile), "UTF-8")) into tParsed
   TestAssert "node by its name, and the user's setting kept", xtaJsonText(xtaJsonGet(tParsed, "mcpServers/oxt-beyond/command")) is "node" \
         and xtaJsonText(xtaJsonMember(tParsed, "globalShortcut")) is "Ctrl+Space"
   TestAssert "a copy of the user's file is kept, and named", tDone["backup"] is (tFile & ".bak") and url ("binfile:" & tFile & ".bak") is tOriginal
   -- The user changes a setting in Claude, and adds the IDE again (it
   -- moved, or found Node.js somewhere else)
   put textDecode(url ("binfile:" & tFile), "UTF-8") into tSecond
   replace "Ctrl+Space" with "Alt+Space" in tSecond
   put textEncode(tSecond, "UTF-8") into url ("binfile:" & tFile)
   dispatch function "mcbWriteClaudeConfig" to stack tPlugin with tFile, "oxt-beyond", "/new/server.js", empty, "/opt/homebrew/bin/node"
   put the result into tDone
   TestAssert "the second Add leaves the first copy as it was", tDone["problem"] is empty and url ("binfile:" & tFile & ".bak") is tOriginal
   TestAssert "and keeps the file as it was before it in a second copy", tDone["backup"] is (tFile & ".bak2") \
         and textDecode(url ("binfile:" & tFile & ".bak2"), "UTF-8") is tSecond
   put xtaJsonParse(textDecode(url ("binfile:" & tFile), "UTF-8")) into tParsed
   TestAssert "node by its full path where it was found by path", xtaJsonText(xtaJsonGet(tParsed, "mcpServers/oxt-beyond/command")) is "/opt/homebrew/bin/node" \
         and xtaJsonText(xtaJsonItem(xtaJsonGet(tParsed, "mcpServers/oxt-beyond/args"), 1)) is "/new/server.js" \
         and xtaJsonText(xtaJsonMember(tParsed, "globalShortcut")) is "Alt+Space"
   -- A file that is not JSON is left alone, with no copy made
   put tRoot & "/b/claude_desktop_config.json" into tFile
   TestMakeFile tFile
   put "{" & quote & "a" & quote & ": " into url ("binfile:" & tFile)
   dispatch function "mcbWriteClaudeConfig" to stack tPlugin with tFile, "oxt-beyond", "/opt/server.js", empty, "node"
   put the result into tDone
   TestAssert "a file that cannot be read is left as it was", tDone["problem"] is not empty and url ("binfile:" & tFile) is ("{" & quote & "a" & quote & ": ") \
         and there is not a file (tFile & ".bak")
   -- No file yet, in folders that are not there yet (the Store's)
   put tRoot & "/c/LocalCache/Roaming/Claude/claude_desktop_config.json" into tFile
   dispatch function "mcbWriteClaudeConfig" to stack tPlugin with tFile, "oxt-beyond", "C:\OXT\server.js", empty, "C:\Program Files\nodejs\node.exe"
   put the result into tDone
   put xtaJsonParse(textDecode(url ("binfile:" & tFile), "UTF-8")) into tParsed
   TestAssert "a new file is made, with its folders, and no copy", tDone["problem"] is empty and tDone["backup"] is empty and there is not a file (tFile & ".bak")
   TestAssert "a Windows path of node is written as JSON takes it", xtaJsonText(xtaJsonGet(tParsed, "mcpServers/oxt-beyond/command")) is "C:\Program Files\nodejs\node.exe"
   -- The bridge's own function still names node as it did
   put mcbDesktopConfigText(empty, "oxt-beyond", "/opt/server.js") into tNew
   TestAssert "without a path, node by its name", xtaJsonText(xtaJsonGet(xtaJsonParse(tNew["text"]), "mcpServers/oxt-beyond/command")) is "node"
   delete stack "org.openxtalk.plugin.mcpbridge"
   TestRemoveTree tRoot
   TestAssert "the stand-in files are cleared away", there is not a folder tRoot
end TestTheFirstCopyOfClaudesSettingsIsKept

--------------------------------------------------------------------------------
-- The connection: who counts as a client, the token before a line is
-- parsed, and a line too long to read. And three smaller things of the
-- tools: a pattern's case, the labels of a hidden group, and .oxtscript.

-- What each of these tests' sockets was last sent, and the ones the
-- bridge closed
local sLines, sClosed

on mcbTestLineBack pSocket, pData
   put pData into sLines[pSocket]
end mcbTestLineBack

on socketClosed pSocket
   put pSocket & return after sClosed
   pass socketClosed
end socketClosed

-- Sends pLine on pSocket and gives back the line that answers it, parsed;
-- empty when none came in pSeconds
private function TestAskOnSocket pSocket, pLine, pSeconds
   local tStart
   put empty into sLines[pSocket]
   write textEncode(pLine & numToChar(10), "UTF-8") to socket pSocket
   read from socket pSocket until numToChar(10) with message "mcbTestLineBack"
   put the milliseconds into tStart
   repeat while sLines[pSocket] is empty and the milliseconds - tStart < pSeconds * 1000 and not (pSocket is among the lines of sClosed)
      wait 20 milliseconds with messages
   end repeat
   if sLines[pSocket] is empty then
      return empty
   end if
   return xtaJsonParse(line 1 of textDecode(sLines[pSocket], "UTF-8"))
end TestAskOnSocket

private function TestHelloLine pId, pToken
   return "{" & quote & "id" & quote & ":" & pId & "," & quote & "token" & quote & ":" & quote & pToken & quote & "," & \
         quote & "method" & quote & ":" & quote & "hello" & quote & "}"
end TestHelloLine

on TestOnlyAClientWithTheTokenIsCounted
   local tSilent, tClaude, tReply, tStart
   TestStart
   put "127.0.0.1:" & mcbServerPort() & "|silent" into tSilent
   put "127.0.0.1:" & mcbServerPort() & "|claude" into tClaude
   put empty into sClosed
   open socket to tSilent
   open socket to tClaude
   wait 300 milliseconds with messages
   TestAssert "a connection that has said nothing is not a client", mcbServerClients() is 0
   -- A line without the token is refused before it is read as JSON,
   -- which this one is not, and to its id
   put TestAskOnSocket(tSilent, "{" & quote & "id" & quote & ":3," & quote & "token" & quote & ":" & quote & "0123" & quote & "," & quote & "method" & quote & ":", 10) into tReply
   TestAssert "a line without the token is refused for its token, unread", xtaJsonText(xtaJsonMember(tReply, "ok")) is "false" \
         and xtaJsonText(xtaJsonMember(tReply, "error")) contains "token" and xtaJsonText(xtaJsonMember(tReply, "id")) is 3
   put TestAskOnSocket(tSilent, "{" & quote & "id" & quote & ":" & quote & "0f3a-12" & quote & "," & quote & "method" & quote & ":" & quote & "hello" & quote & "}", 10) into tReply
   TestAssert "its id comes back when it is a string too", xtaJsonText(xtaJsonMember(tReply, "id")) is "0f3a-12" \
         and xtaJsonText(xtaJsonMember(tReply, "error")) contains "token"
   TestAssert "and its sender is still not a client", mcbServerClients() is 0
   read from socket tSilent until numToChar(10) with message "mcbTestLineBack"
   put TestAskOnSocket(tClaude, TestHelloLine(5, TestToken()), 10) into tReply
   TestAssert "a hello with the token is answered", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true"
   TestAssert "and its sender is a client", mcbServerClients() is 1
   put TestAskOnSocket(tClaude, "{" & quote & "id" & quote & ":6," & quote & "token" & quote & ":" & quote & TestToken() & quote & "," & quote & "method" & quote & ":", 10) into tReply
   TestAssert "with the token, a line that is not JSON is said to be that", xtaJsonText(xtaJsonMember(tReply, "error")) contains "not JSON"
   -- The one that never sent the token is closed after a few seconds
   put the milliseconds into tStart
   repeat while not (tSilent is among the lines of sClosed) and the milliseconds - tStart < 15000
      wait 50 milliseconds with messages
   end repeat
   TestDiagnostic "closed after" && the milliseconds - tStart && "ms more"
   TestAssert "the connection without the token is closed by the bridge", tSilent is among the lines of sClosed
   TestAssert "the client's is not", not (tClaude is among the lines of sClosed) and mcbServerClients() is 1
   put TestAskOnSocket(tClaude, TestHelloLine(7, TestToken()), 10) into tReply
   TestAssert "and is still answered", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true" and xtaJsonText(xtaJsonMember(tReply, "id")) is 7
   close socket tClaude
   put the milliseconds into tStart
   repeat while mcbServerClients() is not 0 and the milliseconds - tStart < 5000
      wait 50 milliseconds with messages
   end repeat
   TestDiagnostic "gone after" && the milliseconds - tStart && "ms"
   TestAssert "a client that goes is no longer counted", mcbServerClients() is 0
end TestOnlyAClientWithTheTokenIsCounted

on TestALineTooLongIsAnswered
   local tSocket, tReply, tBig, tStart
   TestStart
   put "127.0.0.1:" & mcbServerPort() & "|long" into tSocket
   put empty into sClosed
   open socket to tSocket
   put TestAskOnSocket(tSocket, TestHelloLine(1, TestToken()), 10) into tReply
   TestAssert "connected", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true" and mcbServerClients() is 1
   -- More than the 8 MB the bridge reads in a line
   put "0123456789" into tBig
   repeat 20 times
      put tBig & tBig into tBig
   end repeat
   put TestAskOnSocket(tSocket, "{" & quote & "id" & quote & ":" & quote & "abc-2" & quote & "," & quote & "token" & quote & ":" & quote & TestToken() & quote & "," & \
         quote & "method" & quote & ":" & quote & "call" & quote & "," & quote & "tool" & quote & ":" & quote & "make_changes" & quote & "," & \
         quote & "arguments" & quote & ":{" & quote & "x" & quote & ":" & quote & tBig & quote & "}}", 60) into tReply
   TestDiagnostic xtaJsonText(xtaJsonMember(tReply, "error"))
   TestAssert "a line too long is answered, to its id", xtaJsonText(xtaJsonMember(tReply, "ok")) is "false" and xtaJsonText(xtaJsonMember(tReply, "id")) is "abc-2"
   TestAssert "and told what to do in its place", xtaJsonText(xtaJsonMember(tReply, "error")) contains "too long" \
         and xtaJsonText(xtaJsonMember(tReply, "error")) contains "set_script_from_file"
   read from socket tSocket until numToChar(10) with message "mcbTestLineBack"
   put the milliseconds into tStart
   repeat while not (tSocket is among the lines of sClosed) and the milliseconds - tStart < 10000
      wait 50 milliseconds with messages
   end repeat
   TestAssert "then its connection is closed, as before", tSocket is among the lines of sClosed and mcbServerClients() is 0
   -- The web IDE's link says the same
   mcbServerStop
   TestStartLink
   put xtaJsonParse(mcbLinkHandle("{" & quote & "id" & quote & ":1," & quote & "method" & quote & ":" & quote & "hello" & quote & "," & quote & "x" & quote & ":" & quote & tBig & quote & "}")) into tReply
   TestAssert "the link names the way round too", xtaJsonText(xtaJsonMember(tReply, "error")) contains "set_script_from_file"
end TestALineTooLongIsAnswered

on TestAPatternsCaseIsIgnoredUnlessItSaysSo
   local tStack, tReply
   TestStart
   put TestUserStack() into tStack
   set the script of tStack to "on mouseUp" & return & "  Beep" & return & "  ask " & quote & "Name?" & quote & return & "end mouseUp"
   put TestCall("search_scripts", "{`stack`:`" & kUserStack & "`,`text`:`(?:beep|answer)`,`regex`:true}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a pattern that begins with a group ignores case like any other", TestText(tReply) contains "line 2 (in on mouseUp): Beep"
   put TestCall("search_scripts", "{`stack`:`" & kUserStack & "`,`text`:`(?=beep)`,`regex`:true}") into tReply
   TestAssert "so does one that begins by looking ahead", TestText(tReply) contains "line 2 (in on mouseUp): Beep"
   put TestCall("search_scripts", "{`stack`:`" & kUserStack & "`,`text`:`(?-i)beep`,`regex`:true}") into tReply
   TestAssert "a pattern that sets the case flag itself keeps its own", TestText(tReply) contains "No script contains"
   put TestCall("search_scripts", "{`stack`:`" & kUserStack & "`,`text`:`(?-i)Beep`,`regex`:true}") into tReply
   TestAssert "and finds what matches in its case", TestText(tReply) contains "line 2 (in on mouseUp): Beep"
   put TestCall("search_scripts", "{`stack`:`" & kUserStack & "`,`text`:`(?i)BEEP`,`regex`:true}") into tReply
   TestAssert "(?i) as before", TestText(tReply) contains "line 2 (in on mouseUp): Beep"
   put TestCall("search_scripts", "{`stack`:`" & kUserStack & "`,`text`:`BEEP|ASK`,`regex`:true}") into tReply
   TestAssert "a plain pattern as before", TestText(tReply) contains "Found in 2 lines"
   put TestCall("search_scripts", "{`stack`:`" & kUserStack & "`,`text`:`(beep`,`regex`:true}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a pattern that cannot be read is said so in words, not in numbers", TestIsError(tReply) \
         and TestText(tReply) contains "regular expression" and not matchText(TestText(tReply), "[0-9]+,[0-9]+")
end TestAPatternsCaseIsIgnoredUnlessItSaysSo

on TestLabelsLeaveOutAControlInAHiddenGroup
   local tStack, tReply, tHidden, tEmpty
   TestStart
   put TestUserStack() into tStack
   delete button "Go" of tStack
   set the defaultStack to kUserStack
   create group "Box"
   create button "In" in group "Box"
   set the rect of button "In" of tStack to 40, 40, 200, 80
   set the visible of group "Box" of tStack to false
   TestAssert "a control in a hidden group is visible by its own property, and not by the effective one", \
         the visible of button "In" of tStack and not the effective visible of button "In" of tStack
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`labels`:true}") into tReply
   put xtaJsonText(xtaJsonMember(tReply, "image")) into tHidden
   delete group "Box" of tStack
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`labels`:true}") into tReply
   put xtaJsonText(xtaJsonMember(tReply, "image")) into tEmpty
   TestAssert "both pictures were taken", tHidden is not empty and tEmpty is not empty
   TestAssert "nothing is outlined for a control nobody can see", tHidden is tEmpty
   -- A control that is seen is still outlined
   create button "Seen"
   put TestCall("look_at_card", "{`stack`:`" & kUserStack & "`,`labels`:true}") into tReply
   TestAssert "one that is seen is outlined, as before", xtaJsonText(xtaJsonMember(tReply, "image")) is not tEmpty
end TestLabelsLeaveOutAControlInAHiddenGroup

on TestSaveKnowsOxtscript
   local tStack, tReply, tFolder, tFile
   TestStart
   put TestUserStack() into tStack
   delete button "Go" of tStack
   set the script of tStack to "on doIt" & return & "end doIt"
   set the scriptOnly of tStack to true
   put specialFolderPath("temporary") & "/mcbtest-oxtscript-" & the milliseconds into tFolder
   create folder tFolder
   put tFolder & "/lib.oxtscript" into tFile
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`file`:`" & tFile & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a script only stack is saved as .oxtscript, with nothing added", not TestIsError(tReply) and there is a file tFile \
         and there is not a file (tFile & ".livecodescript") and the effective filename of tStack is tFile
   TestAssert "as a script only stack's file", url ("file:" & tFile) begins with "script "
   if there is a file tFile then
      delete file tFile
   end if
   if there is a file (tFile & ".livecodescript") then
      delete file (tFile & ".livecodescript")
   end if
   delete folder tFolder
end TestSaveKnowsOxtscript

--------------------------------------------------------------------------------
-- ide_context and the Message Box: what scripts put there is noted while
-- the bridge is on, and the Message Box gets it as it did

on TestIdeContextSaysWhatTheMessageBoxShowed
   local tStack, tGo, tReply, tScript, tIndex
   TestStart
   put TestUserStack() into tStack
   put the long id of button "Go" of tStack into tGo
   put TestCall("ide_context") into tReply
   TestAssert "nothing put yet: nothing is said of the Message Box", not TestIsError(tReply) and not (TestText(tReply) contains "Message Box")
   put "on mouseUp" & return & "  put " & quote & "first line" & quote & " & return & " & quote & "second line" & quote & return & "end mouseUp" & return & \
         "on putSix" & return into tScript
   repeat with tIndex = 1 to 6
      put "  put " & quote & "alpha-" & tIndex & quote & return after tScript
   end repeat
   put "end putSix" & return & \
         "on putCount" & return & "  repeat with i = 1 to 50" & return & "    put " & quote & "count" & quote & " && i" & return & "  end repeat" & return & "end putCount" & return & \
         "on putLong" & return & "  local tText" & return & "  repeat with i = 1 to 30" & return & "    put " & quote & "row" & quote & " && i & return after tText" & return & \
         "  end repeat" & return & "  put tText" & return & "end putLong" after tScript
   set the script of tGo to tScript
   -- The Message Box's own end of it: a handler further along the path
   -- than the bridge's hook, as the IDE's is
   set the script of tStack to "on msgChanged pHandler, pLine" & return & "  set the cSeen of me to pHandler & comma & pLine & comma & msg" & return & "end msgChanged"
   send "mouseUp" to tGo
   TestAssert "the Message Box's text is as the script put it", msg is ("first line" & return & "second line")
   TestAssert "and the message went on, as it came", the cSeen of tStack is ("mouseUp,2,first line" & return & "second line")
   put TestCall("ide_context") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "ide_context says what was put", TestText(tReply) contains "put into the Message Box" and TestText(tReply) contains "first line" \
         and TestText(tReply) contains "second line"
   TestAssert "and what put it", TestText(tReply) contains ("button" && quote & "Go" & quote) and TestText(tReply) contains "(mouseUp, line 2)"
   send "putSix" to tGo
   put TestCall("ide_context") into tReply
   TestAssert "only the last few are kept", TestText(tReply) contains "alpha-6" and TestText(tReply) contains "alpha-2" \
         and not (TestText(tReply) contains "alpha-1") and not (TestText(tReply) contains "first line")
   send "putCount" to tGo
   put TestCall("ide_context") into tReply
   TestAssert "one line that puts again and again is one text, its newest", TestText(tReply) contains "count 50" and not (TestText(tReply) contains "count 49") \
         and TestText(tReply) contains "alpha-3" and not (TestText(tReply) contains "alpha-2")
   send "putLong" to tGo
   put TestCall("ide_context") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "of a long text, its end", TestText(tReply) contains "row 30" and TestText(tReply) contains "row 27" and not (TestText(tReply) contains "row 26") \
         and TestText(tReply) contains "the end of a longer text"
   -- A run in the sandbox keeps what it puts from the Message Box
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("run_code", "{`code`:`put \`sandbox-out\``}") into tReply
   TestAssert "a run in the sandbox gives its own output", not TestIsError(tReply) and TestText(tReply) contains "sandbox-out"
   put TestCall("ide_context") into tReply
   TestAssert "which the Message Box did not show, and ide_context does not give", not (TestText(tReply) contains "sandbox-out") and TestText(tReply) contains "row 30"
   -- The run empties the Message Box first and puts back what it held:
   -- that is no script's of the user's, and the texts of theirs that were
   -- kept are kept
   TestAssert "nor what the run itself put there", not (TestText(tReply) contains "xtalkassistant-build")
   TestAssert "and what the user's scripts put is still there", TestText(tReply) contains "alpha-4" and TestText(tReply) contains "count 50"
   -- What a run on the user's stack puts, the Message Box shows
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & the short name of tStack & "`,`code`:`put \`stack-out\``}") into tReply
   TestAssert "a run on the stack", not TestIsError(tReply) and TestText(tReply) contains "stack-out"
   put TestCall("ide_context") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "ide_context gives what that put, and not how it was begun", TestText(tReply) contains "stack-out" and not (TestText(tReply) contains "xtalkassistant-build")
   -- Only while the bridge is on
   mcbServerStop
   send "mouseUp" to tGo
   TestStart
   put TestCall("ide_context") into tReply
   TestAssert "turned off and on: nothing is kept", not (TestText(tReply) contains "Message Box")
end TestIdeContextSaysWhatTheMessageBoxShowed

--------------------------------------------------------------------------------
-- The desktop extension the bridge saves: its picture goes in when the
-- bridge has one

on TestTheDesktopExtensionCarriesItsPicture
   local tPlugin, tRoot, tArchive, tItems, tIcon, tProblem
   TestSkipIfNot "external", "revzip"
   TestLoadExternal "revzip"
   -- (TestLoadExternal leaves the external with the templateStack)
   reset the templateStack
   put TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.mcpbridge/mcpbridge.livecodescript" into tPlugin
   put specialFolderPath("temporary") & "/mcbtest-mcpb-" & the milliseconds into tRoot
   TestMakeFolders tRoot
   put "{}" into url ("binfile:" & tRoot & "/manifest.json")
   put "// the server" into url ("binfile:" & tRoot & "/server.js")
   -- A stand-in picture: the bytes a PNG begins with, and some more
   put numToByte(137) & "PNG" & numToByte(13) & numToByte(10) & numToByte(26) & numToByte(10) & "stand-in" into tIcon
   put tIcon into url ("binfile:" & tRoot & "/icon.png")
   put tRoot & "/with.mcpb" into tArchive
   dispatch function "mcbZipExtension" to stack tPlugin with tArchive, tRoot & "/manifest.json", tRoot & "/server.js", tRoot & "/icon.png"
   put the result into tProblem
   TestAssert "the extension is written", it is "handled" and tProblem is empty and there is a file tArchive
   revZipOpenArchive tArchive, "read"
   put revZipEnumerateItems(tArchive) into tItems
   TestDiagnostic tItems
   TestAssert "with the manifest, the server and the picture", the number of lines of tItems is 3 and "manifest.json" is among the lines of tItems \
         and "server.js" is among the lines of tItems and "icon.png" is among the lines of tItems
   put empty into tProblem
   revZipExtractItemToVariable tArchive, "icon.png", "tProblem"
   revZipCloseArchive tArchive
   TestAssert "the picture byte for byte", tProblem is tIcon
   -- A bridge with no picture makes the extension as it did
   put tRoot & "/without.mcpb" into tArchive
   dispatch function "mcbZipExtension" to stack tPlugin with tArchive, tRoot & "/manifest.json", tRoot & "/server.js", tRoot & "/no-such-icon.png"
   put the result into tProblem
   revZipOpenArchive tArchive, "read"
   put revZipEnumerateItems(tArchive) into tItems
   revZipCloseArchive tArchive
   TestAssert "without a picture: the manifest and the server, as before", tProblem is empty and the number of lines of tItems is 2 \
         and "manifest.json" is among the lines of tItems and "server.js" is among the lines of tItems
   delete stack "org.openxtalk.plugin.mcpbridge"
   TestRemoveTree tRoot
end TestTheDesktopExtensionCarriesItsPicture

--------------------------------------------------------------------------------
-- A client whose hello waits unread while a script keeps the engine busy
-- is not taken for a connection that said nothing

on TestAClientKeptWaitingIsNotDropped
   local tClaude, tStart, tReply, tLine, tDue
   TestStart
   put "127.0.0.1:" & mcbServerPort() & "|waiting" into tClaude
   put empty into sClosed
   put empty into sLines[tClaude]
   open socket to tClaude
   -- Until the bridge has taken the connection and counts its seconds
   put the milliseconds into tStart
   repeat until the pendingMessages contains "mcbDropSilent" or the milliseconds - tStart > 5000
      wait 20 milliseconds with messages
   end repeat
   set the itemDelimiter to comma
   repeat for each line tLine in the pendingMessages
      if item 3 of tLine is "mcbDropSilent" then
         put item 2 of tLine * 1000 into tDue
      end if
   end repeat
   TestAssert "the bridge counts the seconds of a new connection", tDue is a number
   -- Its hello is sent, and before the bridge can read it a script keeps
   -- the engine from its messages and its sockets until just after those
   -- seconds. The engine then handles the message that is due before it
   -- reads the socket.
   write textEncode(TestHelloLine(9, TestToken()) & numToChar(10), "UTF-8") to socket tClaude
   read from socket tClaude until numToChar(10) with message "mcbTestLineBack"
   if tDue is a number then
      repeat until the milliseconds > tDue + 400
      end repeat
   end if
   put the milliseconds into tStart
   repeat while sLines[tClaude] is empty and the milliseconds - tStart < 10000 and not (tClaude is among the lines of sClosed)
      wait 20 milliseconds with messages
   end repeat
   TestDiagnostic "answered or closed after" && the milliseconds - tStart && "ms"
   TestAssert "its connection is not closed", not (tClaude is among the lines of sClosed)
   put empty into tReply
   if sLines[tClaude] is not empty then
      put xtaJsonParse(line 1 of textDecode(sLines[tClaude], "UTF-8")) into tReply
   end if
   TestAssert "its hello is answered", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true" and xtaJsonText(xtaJsonMember(tReply, "id")) is 9
   TestAssert "and it is a client", mcbServerClients() is 1
   if not (tClaude is among the lines of sClosed) then
      close socket tClaude
   end if
end TestAClientKeptWaitingIsNotDropped

--------------------------------------------------------------------------------
-- The guide names the IDE it is given in
--
-- The bridge also runs in LiveCode Community 9.6's IDE and in HyperXTalk's
-- (tools/plugins), so the guide's two files do not say which IDE they are
-- in: xtalk_guide's answer ends with a line that does, and holds what is
-- true of OXT-Beyond alone only there.

-- The platform as the guide's last line names it
private function TestGuidePlatform
   if the platform is "Win32" then
      return "Windows"
   end if
   if the platform is "MacOS" then
      return "macOS"
   end if
   return the platform
end TestGuidePlatform

-- How many times pPart is in pText
private function TestGuideCount pPart, pText
   local tCount, tAt, tSkip
   put 0 into tCount
   put 0 into tSkip
   repeat forever
      put offset(pPart, pText, tSkip) into tAt
      if tAt is 0 then
         exit repeat
      end if
      add 1 to tCount
      add tAt to tSkip
   end repeat
   return tCount
end TestGuideCount

on TestTheGuideNamesTheIDE
   local tText, tLine, tOther, tDefault, tRaw, tOtherRaw
   TestStart
   put TestText(TestCall("xtalk_guide")) into tText
   put "This IDE is OXT-Beyond, with engine " & the version & ", on " & TestGuidePlatform() & "." into tLine
   TestAssert "the last line names the IDE, its engine's version and the platform", line -1 of tText is tLine and line -2 of tText is empty \
         and line -3 of tText is not empty
   TestAssert "once", TestGuideCount(return & "This IDE is OXT-Beyond, with engine", tText) is 1
   TestAssert "the same for every call", TestText(TestCall("xtalk_guide")) is tText
   TestAssert "the guide says where to find it, and no longer that it is in OXT-Beyond", \
         tText contains "The last line of this guide names the IDE" and not (tText contains "You are working in OXT-Beyond")
   TestAssert "what OXT-Beyond adds is given in OXT-Beyond, in the part on this engine", \
         offset("## 4. This engine", tText) > 0 and offset("**What OXT-Beyond adds.**", tText) > offset("## 4. This engine", tText) \
         and offset("**What OXT-Beyond adds.**", tText) < offset("## 5.", tText)
   TestAssert "no marker line is left for Claude to read", not (tText contains "<!--")
   -- In another IDE: a package of the plugin has a compatibility stack
   -- that names it (tools/plugins/plugin-compat.livecodescript.in)
   put the defaultStack into tDefault
   create invisible stack "org.openxtalk.plugin.mcpbridge-compat"
   set the script of stack "org.openxtalk.plugin.mcpbridge-compat" to \
         "function xtpcHostName" & return & "return " & quote & "LiveCode" & quote & return & "end xtpcHostName"
   set the _ideoverride of stack "org.openxtalk.plugin.mcpbridge-compat" to true
   set the defaultStack to tDefault
   put TestText(TestCall("xtalk_guide")) into tOther
   put "a" & return & return & "<!-- OXT-Beyond only: from here -->" & return & "b" & return & return & \
         "<!-- OXT-Beyond only: to here -->" & return & "c" into tRaw
   put mcbGuideForHost(tRaw) into tOtherRaw
   delete stack "org.openxtalk.plugin.mcpbridge-compat"
   -- The assistant's core has done this to what it read, before the
   -- bridge sees it. An older core in use has not: the bridge does it to
   -- a text as the files have it, to the same result
   TestAssert "the bridge itself leaves out what is OXT-Beyond's alone in another IDE", \
         tOtherRaw is ("a" & return & return & "c" & return & return & "This IDE is LiveCode, with engine " & the version & ", on " & TestGuidePlatform() & ".")
   TestAssert "and keeps it in OXT-Beyond, without the marker lines", \
         mcbGuideForHost(tRaw) is ("a" & return & return & "b" & return & return & "c" & return & return & tLine)
   TestAssert "a text the core has ended with the line gets it once", mcbGuideForHost("a" & return & return & tLine) is ("a" & return & return & tLine)
   TestAssert "wherever the core's line is, the line ends the text", \
         mcbGuideForHost("a" & return & return & tLine & return & return & "b") is ("a" & return & return & "b" & return & return & tLine)
   TestAssert "there the last line names that IDE", \
         line -1 of tOther is ("This IDE is LiveCode, with engine " & the version & ", on " & TestGuidePlatform() & ".")
   TestAssert "once", TestGuideCount(return & "This IDE is LiveCode, with engine", tOther) is 1 \
         and not (tOther contains "This IDE is OXT-Beyond")
   TestAssert "and what OXT-Beyond adds is left out", not (tOther contains "What OXT-Beyond adds") and not (tOther contains "<!--") \
         and tOther contains "## 4. This engine" and tOther contains "## 5." and tOther contains "## 7. Your tools"
   TestAssert "nothing else is", the number of lines of tOther < the number of lines of tText \
         and the number of lines of tText - the number of lines of tOther < 40
end TestTheGuideNamesTheIDE

-- A run in the sandbox that changes stacks of the user's can be undone
-- (xtaRunCode): Claude is told the change of each stack, and undo_changes
-- takes one stack back by its number
on TestASandboxRunSaysTheChangeOfEachStack
   local tStack, tReply, tText, tNamed
   TestStart
   put TestUserStack() into tStack
   create stack "mcbTestSecond"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("run_code", "{`code`:`set the cMark of stack \`" & kUserStack & "\` to 1`}") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   TestAssert "a run in the sandbox that changes a stack says so", not TestIsError(tReply) and the cMark of tStack is 1 \
         and tText contains ("The run changed the user's stack" && quote & kUserStack & quote & ".")
   TestAssert "with its change, and nothing about others", tText contains "This is change 1; undo_changes with entry 1 takes the stack back to before the run." \
         and not (tText contains "the first of these stacks")
   put TestCall("list_changes") into tReply
   TestAssert "list_changes has it", TestText(tReply) contains ("Ran code in a sandbox that changed the stack" && quote & kUserStack & quote)
   put TestCall("undo_changes", "{`entry`:1}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "and undo_changes takes it back", not TestIsError(tReply) and the cMark of tStack is empty
   put TestCall("run_code", "{`code`:`set the cMark of stack \`" & kUserStack & "\` to 2\nset the cMark of stack \`mcbTestSecond\` to 2`}") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   TestAssert "a run that changes two stacks says which change is whose", not TestIsError(tReply) \
         and tText contains "The run changed 2 of the user's stacks:" and tText contains (quote & kUserStack & quote) \
         and tText contains (quote & "mcbTestSecond" & quote) \
         and tText contains "This is change 2; undo_changes with entry 2 takes the stack back to before the run." \
         and tText contains "That change is the first of these stacks alone. The next, in the order they are named, is change 3: undo_changes takes each stack back by its own number, given as entry."
   -- The stacks in the order the run's answer names them
   if offset(quote & kUserStack & quote, tText) < offset(quote & "mcbTestSecond" & quote, tText) then
      put kUserStack & return & "mcbTestSecond" into tNamed
   else
      put "mcbTestSecond" & return & kUserStack into tNamed
   end if
   put TestCall("undo_changes", "{`entry`:3}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "each stack goes back by its own number", not TestIsError(tReply) and the cMark of stack (line 2 of tNamed) is empty \
         and the cMark of stack (line 1 of tNamed) is 2
   put TestCall("undo_changes", "{`entry`:2}") into tReply
   TestAssert "the other one too", not TestIsError(tReply) and the cMark of stack (line 1 of tNamed) is empty
   -- The question before such a run says what can be undone and what cannot
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("run_code", "{`code`:`put URL \`file:/tmp/mcb-test-none.txt\` into field 1 of stack \`" & kUserStack & "\``}") into tReply
   put mcbTestAskedDetails() into tText
   TestDiagnostic tText
   TestAssert "the question says that the stacks are saved first, and that what else it uses cannot be undone", TestIsError(tReply) \
         and tText contains ("It seems to use your open stacks. A copy of each one it can change is saved first (3 at most), and what it changes there can be undone." & \
         return & "It also seems to use files, and what it does there cannot be undone." & return)
   TestAssert "and nothing ran", the cMark of tStack is empty
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & kUserStack & "`,`code`:`set the cMark of stack \`mcbTestSecond\` to 3`}") into tReply
   put mcbTestAskedDetails() into tText
   TestAssert "a run on a stack that names another says that it is saved first too", \
         tText contains "It seems to use your open stacks. A copy of each one it can change is saved first (3 at most), and what it changes there can be undone." \
         and not (tText contains "It seems to use your open stacks, and what it does there cannot be undone.")
   delete stack "mcbTestSecond"
end TestASandboxRunSaysTheChangeOfEachStack

--------------------------------------------------------------------------------
-- Claude's settings file where it cannot be read, or names two settings
-- alike but for their capitals; and an answer for a connection that has
-- gone while another has its name.

-- A file that is there and cannot be read was taken for an empty one, and
-- written over with the bridge's entry alone and no copy kept: the
-- user's other servers and settings were gone. (A program that holds the
-- file can do this on Windows; here its rights do.)
on TestASettingsFileThatCannotBeReadIsNotWrittenOver
   local tPlugin, tRoot, tFile, tOriginal, tDone, tError
   TestStart
   put TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.mcpbridge/mcpbridge.livecodescript" into tPlugin
   put specialFolderPath("temporary") & "/mcbtest-unread-" & the milliseconds into tRoot
   put tRoot & "/Claude/claude_desktop_config.json" into tFile
   TestMakeFile tFile
   put "{" & quote & "mcpServers" & quote & ": {" & quote & "mine" & quote & ": {" & quote & "command" & quote & ": " & quote & "mine" & quote & "}}}" into tOriginal
   put tOriginal into url ("binfile:" & tFile)
   -- It may be written and not read
   try
      get shell("chmod 200 " & quote & tFile & quote)
   catch tError
   end try
   get url ("binfile:" & tFile)
   if the result is empty then
      try
         get shell("chmod 600 " & quote & tFile & quote)
      catch tError
      end try
      TestRemoveTree tRoot
      TestSkip "a settings file that cannot be read is not written over", "this process reads a file it has no right to read (root, or no chmod here)"
      exit TestASettingsFileThatCannotBeReadIsNotWrittenOver
   end if
   dispatch function "mcbWriteClaudeConfig" to stack tPlugin with tFile, "oxt-beyond", "/opt/server.js", empty, "node"
   put the result into tDone
   get shell("chmod 600 " & quote & tFile & quote)
   TestDiagnostic tDone["problem"]
   TestAssert "the user is told that it could not be read", tDone["problem"] contains "read" and tDone["why"] is "unread"
   TestAssert "a settings file that cannot be read is left as it was", url ("binfile:" & tFile) is tOriginal
   TestAssert "and no copy is made of nothing", there is not a file (tFile & ".bak")
   delete stack "org.openxtalk.plugin.mcpbridge"
   TestRemoveTree tRoot
end TestASettingsFileThatCannotBeReadIsNotWrittenOver

-- JSON's names count their capitals, and the keys of an array here do
-- not: of two servers named "Notes" and "notes" the file was written
-- back with the second one's entry under both names.
on TestSettingsNamedAlikeButForCapitalsAreLeftToTheUser
   local tOld, tNew
   TestStart
   put "{" & quote & "mcpServers" & quote & ": {" & quote & "Notes" & quote & ": {" & quote & "command" & quote & ": " & quote & "one" & quote & "}, " & \
         quote & "notes" & quote & ": {" & quote & "command" & quote & ": " & quote & "two" & quote & "}}}" into tOld
   put mcbDesktopConfigTextWith(tOld, "oxt-beyond", "/opt/server.js", empty, "node") into tNew
   TestDiagnostic tNew["problem"]
   TestAssert "two servers named alike but for capitals: the file is left to the user", tNew["problem"] is not empty and tNew["text"] is empty
   put "{" & quote & "Theme" & quote & ": 1, " & quote & "theme" & quote & ": 2}" into tOld
   put mcbDesktopConfigTextWith(tOld, "oxt-beyond", "/opt/server.js", empty, "node") into tNew
   TestAssert "two settings named alike but for capitals: the same", tNew["problem"] is not empty and tNew["text"] is empty
   -- One name twice is no trouble: the later one counts, in Claude too
   put "{" & quote & "theme" & quote & ": 1, " & quote & "theme" & quote & ": 2}" into tOld
   put mcbDesktopConfigTextWith(tOld, "oxt-beyond", "/opt/server.js", empty, "node") into tNew
   TestAssert "one name twice is written as before", tNew["problem"] is empty \
         and xtaJsonText(xtaJsonMember(xtaJsonParse(tNew["text"]), "theme")) is 2 \
         and xtaJsonText(xtaJsonGet(xtaJsonParse(tNew["text"]), "mcpServers/oxt-beyond/command")) is "node"
end TestSettingsNamedAlikeButForCapitalsAreLeftToTheUser

-- The second connection of the test below: what it is opened from and as
local sTwinLocal, sTwinFirst, sTwinSecond, sTwinOpened
global gMcbTwinRan

on mcbTestTwinCloses
   close socket sTwinFirst
end mcbTestTwinCloses

-- (With a message, so that the engine goes on while it connects: the
-- bridge is in the middle of a call here)
on mcbTestTwinOpens
   local tError
   try
      -- Windows names a connection by a number, whatever its port
      if the platform is "Win32" then
         open socket to sTwinSecond with message "mcbTestTwinOpened"
      else
         open socket from (":" & sTwinLocal) to sTwinSecond with message "mcbTestTwinOpened"
      end if
   catch tError
   end try
end mcbTestTwinOpens

on mcbTestTwinOpened pSocket
   put the milliseconds into sTwinOpened
   read from socket pSocket until numToChar(10) with message "mcbTestLineBack"
end mcbTestTwinOpened

-- While a handler waits, the engine hands out what its sockets brought
-- when the next message is due: these keep them coming
on mcbTestTwinTick
end mcbTestTwinTick

-- The one socket open now that was not among pBefore and is not pOwn:
-- the bridge's end of the connection pOwn
private function TestBridgeEnd pBefore, pOwn
   local tName
   repeat for each line tName in the openSockets
      if tName is not pOwn and tName is not among the lines of pBefore then
         return tName
      end if
   end repeat
   return empty
end TestBridgeEnd

-- The engine names a connection the bridge accepts by the port it comes
-- from (on Windows by a number the system gives again), so a connection
-- made after another has closed can have its name. The bridge knew a
-- connection by its name alone: a client asked for a run and went away
-- while the user was asked, another program connected from the same
-- port without the token, and the user's yes ran the code nobody was
-- waiting for and sent its result to that program.
on TestAnAnswerGoesOnlyToTheConnectionThatAsked
   local tBefore, tReply, tFirstEnd, tSecondEnd, tStart, tTick
   TestStart
   put empty into sClosed
   put empty into gMcbTwinRan
   put empty into sTwinOpened
   put the openSockets into tBefore
   put 20000 + random(20000) into sTwinLocal
   put "127.0.0.1:" & mcbServerPort() & "|first" into sTwinFirst
   put "127.0.0.1:" & mcbServerPort() & "|second" into sTwinSecond
   open socket from (":" & sTwinLocal) to sTwinFirst
   put TestAskOnSocket(sTwinFirst, TestHelloLine(1, TestToken()), 10) into tReply
   TestAssert "connected", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true" and mcbServerClients() is 1
   put TestBridgeEnd(tBefore, sTwinFirst) into tFirstEnd
   -- The user says yes after a second and a half. By then the client has
   -- gone, and the other program has connected
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with "slow"
   repeat with tTick = 1 to 24
      send "mcbTestTwinTick" to me in (tTick * 100) milliseconds
   end repeat
   send "mcbTestTwinCloses" to me in 300 milliseconds
   send "mcbTestTwinOpens" to me in 700 milliseconds
   put empty into sLines[sTwinSecond]
   write textEncode("{" & quote & "id" & quote & ":2," & quote & "token" & quote & ":" & quote & TestToken() & quote & "," & \
         quote & "method" & quote & ":" & quote & "call" & quote & "," & quote & "tool" & quote & ":" & quote & "run_code" & quote & "," & \
         quote & "arguments" & quote & ":{" & quote & "code" & quote & ":" & quote & "global gMcbTwinRan\nput true into gMcbTwinRan" & quote & "}}" & numToChar(10), "UTF-8") to socket sTwinFirst
   put the milliseconds into tStart
   repeat while the milliseconds - tStart < 2500
      wait 50 milliseconds with messages
   end repeat
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestBridgeEnd(tBefore, sTwinSecond) into tSecondEnd
   TestDiagnostic "the bridge's ends:" && tFirstEnd && "and" && tSecondEnd & ", the second one" && sTwinOpened - tStart && "ms after the call"
   try
      close socket sTwinSecond
   catch tReply
   end try
   if tFirstEnd is empty or tSecondEnd is not tFirstEnd then
      TestSkip "an answer goes only to the connection that asked", "the second connection was not given the first one's name here"
      exit TestAnAnswerGoesOnlyToTheConnectionThatAsked
   end if
   TestAssert "the user was asked", mcbTestAsked() contains "run code"
   TestAssert "a yes for a client that has gone runs nothing, whoever has its name now", gMcbTwinRan is empty
   TestAssert "the user is told so", mcbTestAsked() contains "too late"
   TestAssert "and the other connection is sent nothing", sLines[sTwinSecond] is empty
end TestAnAnswerGoesOnlyToTheConnectionThatAsked

-- A stack whose file is in one of the IDE's own folders counts as the
-- IDE's. save_stack saved the user's stack as a file there and said only
-- that it was saved: from then on no tool would read, change, save or
-- close the stack the user was working on, and list_stacks left it out.
on TestSaveStackKeepsOutOfTheIDEsFolders
   local tReply, tFolder, tStack, tFile, tAsked
   TestStart
   put TestIDEFolders() into tFolder
   put TestUserStack() into tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put tFolder & "/Toolset/palettes/mine.oxtstack" into tFile
   put mcbTestAsked() into tAsked
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`file`:`" & tFile & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a file in a folder of the IDE's is refused, and says why", TestIsError(tReply) and TestText(tReply) contains "Nothing was saved" \
         and TestText(tReply) contains "the IDE's own"
   TestAssert "the user is not asked about it", mcbTestAsked() is tAsked
   TestAssert "nothing is saved there", there is not a file tFile and the effective filename of tStack is empty
   put TestCall("read_script", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "and the stack is still the user's to work on", not TestIsError(tReply)
   -- In a folder of the user's it is saved as before
   put tFolder & "/Documents/mine.oxtstack" into tFile
   put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`file`:`" & tFile & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "in another folder it is saved as before", not TestIsError(tReply) and there is a file tFile and mcbTestAsked() is not tAsked
   put TestCall("read_script", "{`stack`:`" & kUserStack & "`}") into tReply
   TestAssert "and stays the user's", not TestIsError(tReply)
   delete stack kUserStack
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestSaveStackKeepsOutOfTheIDEsFolders

-- When the bridge's next look at a silent connection is due, in the
-- milliseconds; empty when none is waiting
private function TestSilentLookDue
   local tLine
   set the itemDelimiter to comma
   repeat for each line tLine in the pendingMessages
      if item 3 of tLine is "mcbDropSilent" then
         return item 2 of tLine * 1000
      end if
   end repeat
   return empty
end TestSilentLookDue

-- A connection that never sends the token is closed at a look that comes
-- on time, and a late look was followed by another without end. Data sent
-- with no line end makes every look late, the engine being busy reading
-- it, so the program that sent it was never closed and the engine held
-- all it sent. Here each look is made late by keeping the engine busy.
on TestASilentConnectionIsClosedThoughEveryLookIsLate
   local tSilent, tStart, tDue, tLooks, tOpenAtSecond
   TestStart
   put "127.0.0.1:" & mcbServerPort() & "|late" into tSilent
   put empty into sClosed
   open socket to tSilent
   read from socket tSilent until numToChar(10) with message "mcbTestLineBack"
   put 0 into tLooks
   put the milliseconds into tStart
   repeat while not (tSilent is among the lines of sClosed) and tLooks < 14 and the milliseconds - tStart < 40000
      put TestSilentLookDue() into tDue
      if tDue is empty then
         wait 20 milliseconds with messages
         next repeat
      end if
      -- Kept from its messages until a moment after the look is due
      repeat until the milliseconds > tDue + 120
      end repeat
      add 1 to tLooks
      -- The look, and what the sockets brought
      repeat while TestSilentLookDue() is tDue and the milliseconds - tStart < 40000
         wait 20 milliseconds with messages
      end repeat
      wait 20 milliseconds with messages
      if tLooks is 2 then
         put not (tSilent is among the lines of sClosed) into tOpenAtSecond
      end if
   end repeat
   TestDiagnostic "closed:" && (tSilent is among the lines of sClosed) && "after" && tLooks && "late looks and" && the milliseconds - tStart && "ms"
   TestAssert "one late look does not close it: a hello may be waiting unread", tOpenAtSecond is true
   TestAssert "it is closed after a few late looks all the same", tSilent is among the lines of sClosed and tLooks < 12
   TestAssert "and is no client", mcbServerClients() is 0
   if not (tSilent is among the lines of sClosed) then
      close socket tSilent
   end if
end TestASilentConnectionIsClosedThoughEveryLookIsLate

--------------------------------------------------------------------------------
-- The web IDE's menu says when the MCP server Claude's app runs for the
-- page is older than the one the page gives for download: that server is
-- a file downloaded once, and nothing brings it up to date. It says its
-- version when it says hello (server.js's "server"); one from before that
-- says none, and nothing is said of it.

-- A hello as the web IDE's page hands it on: no token. pMore is what else
-- the line holds, as JSON members, with ` for a quote
private function TestLinkHello pMore
   replace "`" with quote in pMore
   if pMore is not empty then
      put "," before pMore
   end if
   return xtaJsonParse(mcbLinkHandle("{" & quote & "id" & quote & ":4," & quote & "method" & quote & ":" & quote & "hello" & quote & pMore & "}"))
end TestLinkHello

on TestTheLinkKeepsWhatTheServerSaysOfItsVersion
   local tReply, tNot
   TestStartLink
   TestAssert "nothing is known before the server says hello", mcbLinkServerVersion() is empty
   put TestLinkHello("`server`:`0.3.9+0a1b2c3d`") into tReply
   TestAssert "a hello that says the server's version is answered as any hello is", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true" \
         and xtaJsonText(xtaJsonMember(tReply, "protocol")) is 1 and xtaJsonText(xtaJsonMember(tReply, "id")) is 4 \
         and xtaJsonText(xtaJsonMember(tReply, "tools")) contains "make_changes"
   TestAssert "and what the server said is kept", mcbLinkServerVersion() is "0.3.9+0a1b2c3d"
   put TestLinkCall("list_stacks") into tReply
   TestAssert "a call leaves it as it is", not TestIsError(tReply) and mcbLinkServerVersion() is "0.3.9+0a1b2c3d"
   -- An older server says no version: nothing is known of it
   put TestLinkHello(empty) into tReply
   TestAssert "a hello without a version is answered as before", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true" \
         and xtaJsonText(xtaJsonMember(tReply, "protocol")) is 1
   TestAssert "and the version of the server before it is not kept for it", mcbLinkServerVersion() is empty
   -- Only what a version is written with is kept
   repeat for each line tNot in "`server`:7" & return & "`server`:true" & return & "`server`:[`0.4.0`]" & return & "`server`:{`version`:`0.4.0`}" & return & \
         "`server`:`0.4.0 <b>now</b>`" & return & "`server`:`0.4.0\n1.0`" & return & "`server`:``" & return & \
         "`server`:`0.4.0+0123456789012345678901234567890123456789`"
      get TestLinkHello("`server`:`0.4.0`")
      put TestLinkHello(tNot) into tReply
      if xtaJsonText(xtaJsonMember(tReply, "ok")) is not "true" or mcbLinkServerVersion() is not empty then
         TestAssert "what is not a version is not kept:" && tNot, false
      end if
   end repeat
   TestAssert "the hellos that said no version were answered, and none was kept", mcbLinkServerVersion() is empty
   -- The connection made again may be another server's
   get TestLinkHello("`server`:`0.4.0+89abcdef`")
   TestAssert "kept again", mcbLinkServerVersion() is "0.4.0+89abcdef"
   mcbLinkLost
   TestAssert "forgotten when the page's connection closes or is made again", mcbLinkServerVersion() is empty
   get TestLinkHello("`server`:`0.4.0+89abcdef`")
   mcbLinkStop
   TestAssert "and when the link ends", mcbLinkServerVersion() is empty
   TestStartLink
   TestAssert "a link started again knows nothing yet", mcbLinkServerVersion() is empty
   mcbLinkStop
   -- The desktop IDE's server says it too, and there it is not the link's
   TestStart
   put xtaJsonParse(mcbHandleLine("{" & quote & "id" & quote & ":5," & quote & "token" & quote & ":" & quote & TestToken() & quote & "," & \
         quote & "method" & quote & ":" & quote & "hello" & quote & "," & quote & "server" & quote & ":" & quote & "0.4.0+89abcdef" & quote & "}")) into tReply
   TestAssert "a hello over the socket with a version is answered as before", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true" \
         and xtaJsonText(xtaJsonMember(tReply, "protocol")) is 1
   TestAssert "and is not the web IDE's server", mcbLinkServerVersion() is empty
end TestTheLinkKeepsWhatTheServerSaysOfItsVersion

on TestTheWebMenuSaysWhenTheServerIsOlder
   local tPlugin, tText, tPair, tSaid, tOffered, tManifest
   -- (the bridge on, for the JSON reader this test reads the manifest with)
   TestStart
   put TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.mcpbridge/mcpbridge.livecodescript" into tPlugin
   dispatch function "mcbWebOlderServerText" to stack tPlugin with "0.3.9+0a1b2c3d", "0.4.0"
   put the result into tText
   TestDiagnostic tText
   TestAssert "an older server is said, in one line", it is "handled" and tText is not empty and the number of lines of tText is 1
   TestAssert "with both versions, as numbers alone", tText contains "0.3.9" and tText contains "0.4.0" and not (tText contains "0a1b2c3d")
   TestAssert "and what to press", tText contains "Download Desktop Extension" and tText contains "in place of the old one" \
         and tText contains "Claude Setup..." and tText contains "Download Server"
   TestAssert "in plain words", not (tText contains "!") and not (tText contains numToCodepoint(8212))
   -- Older by its numbers, whichever of them
   set the itemDelimiter to space
   repeat for each line tPair in "0.9.0 0.10.0" & return & "0.4 0.4.1" & return & "0.4.0 1.0" & return & "0.4.0+ffffffff 0.4.1" & return & "0.04.9 0.5.0"
      dispatch function "mcbWebOlderServerText" to stack tPlugin with item 1 of tPair, item 2 of tPair
      if the result is empty then
         put tPair & "; " after tSaid
      end if
   end repeat
   TestAssert "older by its numbers is said:" && tSaid, tSaid is empty
   -- The same, a newer one, and what cannot be told say nothing
   put empty into tSaid
   repeat for each line tPair in "0.4.0 0.4.0" & return & "0.4.0+0a1b2c3d 0.4.0" & return & "0.4 0.4.0" & return & "0.5.0 0.4.9" & return & "0.10.0 0.9.0" & return & \
         "1.0 0.99.99" & return & " 0.4.0" & return & "0.4.0 " & return & "new 0.4.0" & return & "0.4.0 next" & return & "v0.3 0.4.0"
      dispatch function "mcbWebOlderServerText" to stack tPlugin with item 1 of tPair, item 2 of tPair
      if the result is not empty then
         put tPair & "; " after tSaid
      end if
   end repeat
   TestAssert "nothing is said when it is not older, or not known:" && tSaid, tSaid is empty
   -- What the page gives for download is the server.js beside it, by the
   -- version that file calls its own, which is the manifest's
   dispatch function "mcbWebOfferedVersion" to stack tPlugin
   put the result into tOffered
   TestDiagnostic "the server offered is" && tOffered
   TestAssert "the version of the server the page gives is read from it", it is "handled" and matchText(tOffered, "^[0-9]+\.[0-9]+\.[0-9]+$")
   put xtaJsonParse(textDecode(url ("binfile:" & TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.mcpbridge/mcp/manifest.json"), "UTF-8")) into tManifest
   TestAssert "and is the one its manifest names", tOffered is xtaJsonText(xtaJsonMember(tManifest, "version"))
   -- The server that says the version the page gives is not older
   dispatch function "mcbWebOlderServerText" to stack tPlugin with tOffered & "+0a1b2c3d", tOffered
   TestAssert "the server the page gives is not older than itself", the result is empty
   delete stack "org.openxtalk.plugin.mcpbridge"
end TestTheWebMenuSaysWhenTheServerIsOlder

--------------------------------------------------------------------------------
-- The tests remove what they make
--
-- Each test's bridge writes its file in a folder of the temporary folder,
-- and the file that names the server stays there when the bridge stops:
-- nothing removed the folder, and the temporary folder came to hold
-- thousands of them. TestTeardown removes it, and the copies close_stack
-- kept of the stacks the test closed. Tests run several at a time, each in
-- an engine of its own, so the folder's name has that engine's process id,
-- and nothing that another test made is touched.
on TestTheTestsRemoveWhatTheyMake
   local tFolder, tOther, tOtherCopy, tReply, tCopy
   TestStart
   set the itemDelimiter to slash
   put item 1 to -2 of sInfoFile into tFolder
   TestAssert "the bridge's file is in a folder of this test's own", there is a file sInfoFile \
         and tFolder begins with (specialFolderPath("temporary") & "/mcbtest-") and tFolder ends with ("-" & the processID)
   -- What another test, running now, would have in the temporary folder
   -- (under a process id that no engine has, so that it is nobody's)
   put specialFolderPath("temporary") & "/mcbtest-" & the milliseconds & "-0" into tOther
   create folder tOther
   put "x" into url ("binfile:" & tOther & "/mcp-bridge-server.json")
   put specialFolderPath("temporary") & "/oxt-mcp-closed-" & the seconds & "-other" & random(100000) & ".oxtstack" into tOtherCopy
   put "x" into url ("binfile:" & tOtherCopy)
   -- A stack this test's calls made, closed: the bridge keeps a copy
   put TestCall("make_changes", "{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`mcbCleanMade`,`rect`:[100,100,400,300]}]}") into tReply
   put TestCall("close_stack", "{`stack`:`mcbCleanMade`}") into tReply
   put empty into tCopy
   get matchText(TestText(tReply), "A copy is in (.+\.oxtstack), in case", tCopy)
   TestAssert "a stack the test made is closed, and a copy kept", not TestIsError(tReply) and tCopy is not empty and there is a file tCopy
   TestAssert "the folder holds what stays when the bridge stops", there is a file (tFolder & "/mcp-bridge-server.json")
   -- The end of a test, as the runner calls it (it calls it once more
   -- after this handler, which then finds nothing left to do)
   TestTeardown
   TestAssert "the test's folder is removed, with all in it", there is not a folder tFolder
   TestAssert "the copy of the stack it closed is removed", tCopy is not empty and there is not a file tCopy
   TestAssert "another test's folder is left alone", there is a file (tOther & "/mcp-bridge-server.json")
   TestAssert "another test's copy is left alone", there is a file tOtherCopy
   delete file (tOther & "/mcp-bridge-server.json")
   delete folder tOther
   delete file tOtherCopy
end TestTheTestsRemoveWhatTheyMake

-- What the guide tells Claude of close_stack is what close_stack does: the
-- user is asked before a stack that Claude did not make is closed
on TestTheGuideSaysWhenCloseStackAsks
   local tText
   TestStart
   put TestText(TestCall("xtalk_guide")) into tText
   replace return & "  " with space in tText
   TestAssert "asked first for any other stack, and for changes even with asking off", \
         tText contains "For any other stack the user is asked first, and when it has changes it would lose, even with asking turned off."
   TestAssert "and no longer only when it has changes", not (tText contains "Any other stack is closed only after the user says yes")
end TestTheGuideSaysWhenCloseStackAsks

-- What the guide tells Claude of run_code and stack files is what they do:
-- a run in the sandbox that changed the user's stack has a change number as
-- a run on the stack has, return gives its value in both, and the user is
-- asked before a stack file is opened, unless they turned asking off
-- (TestAStackFileWithAskingOffAndTheOtherRules)
on TestTheGuideSaysWhatRunsAndStackFilesDo
   local tText, tReply, tStack
   TestStart
   put TestText(TestCall("xtalk_guide")) into tText
   replace return & "  " with space in tText
   TestAssert "a run that changed the user's stack can be undone, in the sandbox too", \
         tText contains "A run that changed the user's stack, in the sandbox too, can be undone: the answer gives the number of the change, for `undo_changes`." \
         and not (tText contains "after a checkpoint")
   TestAssert "nothing against return", not (tText contains "gives nothing back")
   TestAssert "the keys that stop a run, on a Mac too", tText contains "(Control-period, Command-period on a Mac)"
   TestAssert "a stack file is asked about", tText contains "before saving a stack, before opening a stack file that is not open, and before undoing what they have changed since"
   TestAssert "and not with asking off, as runs and saves are not", tText contains "The user can turn off the question before runs, saves and stack files (Stop Asking"
   put TestUserStack() into tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & kUserStack & "`,`code`:`set the cMark of this stack to 1\nreturn 5`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "on the stack: the value and the change", TestText(tReply) contains "It returned: 5" and TestText(tReply) contains "This is change 1; undo_changes"
   put TestCall("run_code", "{`code`:`set the cMark of stack \`" & kUserStack & "\` to 2\nreturn 6`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "in the sandbox: the same", TestText(tReply) contains "It returned: 6" and TestText(tReply) contains "This is change 2; undo_changes"
   put TestCall("undo_changes", "{}") into tReply
   TestAssert "and it is undone", not TestIsError(tReply) and the cMark of tStack is 1
end TestTheGuideSaysWhatRunsAndStackFilesDo

-- What the guide tells Claude of the stacks that close at once is what
-- close_stack does with one Claude made and nobody saved: a card or a
-- control the user added to it is asked about; what they typed in it, or a
-- script they changed, is not noticed, and it closes at once
on TestTheGuideSaysWhichStacksCloseAtOnce
   local tText, tReply, tStack, tAsked, tKind, tName
   TestStart
   put TestText(TestCall("xtalk_guide")) into tText
   replace return & "  " with space in tText
   TestAssert "what closes at once, and what does not", tText contains "One you made here and never saved closes at once, with a copy kept in the temporary folder (its path is in the answer), unless the user added a card or a control to it."
   TestAssert "and what is not noticed", tText contains "Text they typed in it, or a script they changed, is not noticed: ask them first if they have worked in it."
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   repeat for each item tKind in "control,card,text,script"
      put "mcbMade" & tKind into tName
      put TestCall("make_changes", "{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`" & tName & "`,`rect`:[100,100,400,300]}," & \
            "{`action`:`create`,`kind`:`button`,`name`:`B`},{`action`:`create`,`kind`:`field`,`name`:`F`}]}") into tReply
      TestAssert tKind & ": a stack is made", not TestIsError(tReply) and there is a stack tName
      put the long id of stack tName into tStack
      switch tKind
         case "control"
            create button "Mine" in card 1 of tStack
            break
         case "card"
            set the defaultStack to tName
            create card "Second"
            break
         case "text"
            put "what the user typed" into field "F" of card 1 of tStack
            break
         case "script"
            set the script of button "B" of card 1 of tStack to "on mouseUp" & return & "beep" & return & "end mouseUp"
            break
      end switch
      put mcbTestAsked() into tAsked
      put TestCall("close_stack", "{`stack`:`" & tName & "`}") into tReply
      TestDiagnostic TestText(tReply)
      if tKind is among the items of "control,card" then
         TestAssert tKind & ": the user is asked, and a no keeps the stack", mcbTestAsked() is not tAsked and TestIsError(tReply) and there is a stack tName
         delete stack tName
      else
         TestAssert tKind & ": closed at once, with a copy", mcbTestAsked() is tAsked and not TestIsError(tReply) and there is not a stack tName \
               and TestText(tReply) contains "A copy is in"
      end if
   end repeat
end TestTheGuideSaysWhichStacksCloseAtOnce

--------------------------------------------------------------------------------
-- Which stack files a tool may load, and by which path a file is known

-- A stack that one of the user's stacks in memory names in its stackFiles
-- is a stack of the user's program. The engine loaded its file at the
-- mention of the name, unasked; then no name loaded a file, and the tool
-- said there was no such stack. Its file is asked about as a path given
-- outright is, and loaded after a yes.
on TestAStackTheUsersStackFilesNameIsAskedAbout
   local tFolder, tStack, tFile, tPart, tAlias, tReply, tAsked, tText, tOldFolder
   TestStart
   put TestIDEFolders() into tFolder
   put TestUserStack() into tStack
   save tStack as (tFolder & "/Documents/" & kUserStack & ".livecode")
   put TestStackFileNotInMemory("mcbTestListed", tFolder & "/Documents") into tFile
   create folder (tFolder & "/Documents/parts")
   put TestStackFileNotInMemory("mcbTestPart", tFolder & "/Documents/parts") into tPart
   put TestStackFileNotInMemory("mcbTestRealName", tFolder & "/Documents") into tAlias
   set the stackFiles of tStack to "mcbTestListed," & tFile & return & "mcbTestPart,parts/mcbTestPart.livecode" & return & \
         "mcbTestOtherName," & tAlias & return & "mcbTestGone,gone.livecode"
   -- No
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("read_stack", "{`stack`:`mcbTestListed`,`details`:true}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the user is asked about the file the name stands for", mcbTestAsked() contains "open a stack file" and mcbTestAskedDetails() contains tFile
   TestAssert "a no leaves it unloaded, and the tool says so", TestIsError(tReply) and TestText(tReply) contains "was not opened" \
         and TestText(tReply) contains tFile and "mcbTestListed" is not among the lines of the mainStacks
   -- Yes
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("read_stack", "{`stack`:`mcbTestListed`,`details`:true}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a yes loads it, and the tool reads it", not TestIsError(tReply) and TestText(tReply) contains "FromTheFile" \
         and "mcbTestListed" is among the lines of the mainStacks
   -- A file that is not given whole is beside the stack that lists it,
   -- wherever the current folder is
   put the defaultFolder into tOldFolder
   set the defaultFolder to specialFolderPath("temporary")
   put mcbTestAskedDetails() into tText
   put mcbTestAsked() into tAsked
   put TestCall("read_script", "{`stack`:`mcbTestPart`}") into tReply
   set the defaultFolder to tOldFolder
   put char (the number of chars of tText + 1) to -1 of mcbTestAskedDetails() into tText
   TestDiagnostic tText
   TestAssert "a file named in part is beside the stack that lists it", not TestIsError(tReply) and TestText(tReply) contains "FromTheFile" \
         and mcbTestAsked() is not tAsked and tText contains tPart and "mcbTestPart" is among the lines of the mainStacks
   -- The name in the list need not be the stack's own, as for the engine
   put TestCall("read_script", "{`stack`:`mcbTestOtherName`}") into tReply
   TestAssert "a name that only the list gives the file's stack reaches it", not TestIsError(tReply) and TestText(tReply) contains "FromTheFile" \
         and "mcbTestRealName" is among the lines of the mainStacks
   put mcbTestAsked() into tAsked
   put TestCall("read_script", "{`stack`:`mcbTestOtherName`}") into tReply
   TestAssert "and again with no question, once it is in memory", not TestIsError(tReply) and mcbTestAsked() is tAsked
   -- What is not there, and what is not the user's
   put mcbTestAsked() into tAsked
   put TestCall("read_stack", "{`stack`:`mcbTestGone`}") into tReply
   TestAssert "a listed file that is not there is no stack, and nobody is asked", TestIsError(tReply) and TestText(tReply) contains "There is no stack named" \
         and mcbTestAsked() is tAsked
   put TestStackFileNotInMemory("mcbTestPalette", tFolder & "/Toolset/palettes") into tFile
   set the stackFiles of tStack to "mcbTestPalette," & tFile
   put TestCall("read_stack", "{`stack`:`mcbTestPalette`}") into tReply
   TestAssert "a listed file of the IDE's is refused with no question", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's" \
         and mcbTestAsked() is tAsked and "mcbTestPalette" is not among the lines of the mainStacks
   -- The stackFiles of a stack of the IDE's are not read
   put TestStackFileNotInMemory("mcbTestOfTheIDE", tFolder & "/Documents") into tFile
   set the stackFiles of tStack to empty
   create invisible stack "mcbTestIDELister"
   set the _ideoverride of stack "mcbTestIDELister" to true
   set the stackFiles of stack "mcbTestIDELister" to "mcbTestOfTheIDE," & tFile
   put TestCall("read_stack", "{`stack`:`mcbTestOfTheIDE`}") into tReply
   TestAssert "a name that only a stack of the IDE's lists is not found", TestIsError(tReply) and TestText(tReply) contains "There is no stack named" \
         and mcbTestAsked() is tAsked and "mcbTestOfTheIDE" is not among the lines of the mainStacks
   -- A name that only a file in the current folder has stays not found
   set the defaultFolder to (tFolder & "/Documents")
   put TestCall("read_stack", "{`stack`:`mcbTestOfTheIDE`}") into tReply
   set the defaultFolder to tOldFolder
   TestAssert "nor is a name that only a file in the current folder has", TestIsError(tReply) and TestText(tReply) contains "There is no stack named" \
         and mcbTestAsked() is tAsked and "mcbTestOfTheIDE" is not among the lines of the mainStacks
   repeat for each item tText in "mcbTestListed,mcbTestPart,mcbTestRealName,mcbTestIDELister," & kUserStack
      if tText is among the lines of the mainStacks then
         delete stack tText
      end if
   end repeat
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestAStackTheUsersStackFilesNameIsAskedAbout

-- The temporary folder by its real path: on macOS the way to it goes
-- through a link, and on Windows its name may be the short form of a long
-- one
private function TestRealTemporary
   local tFolder, tBefore
   put the defaultFolder into tBefore
   set the defaultFolder to the longFilePath of specialFolderPath("temporary")
   put the defaultFolder into tFolder
   set the defaultFolder to tBefore
   return tFolder
end TestRealTemporary

-- A file of the IDE's named by another path than its own (through a link,
-- with ".." or "//" in it, on Linux under /proc/self/root) was asked about
-- as if it were the user's, loaded, listed as the user's, and could be
-- saved over. By each path it is refused, and nobody is asked
on TestAFileOfTheIDEsIsRefusedByEveryPath
   local tFolder, tFile, tMine, tReply, tAsked, tText, tWay, tWays, tBefore, tLinked, tStack
   TestStart
   put TestIDEFolders() into tFolder
   put TestUserStack() into tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestStackFileNotInMemory("mcbTestPalette", tFolder & "/Toolset/palettes") into tFile
   put TestStackFileNotInMemory("mcbTestMine", tFolder & "/Documents") into tMine
   put the defaultFolder into tBefore
   put tFolder & "/Documents/../Toolset/palettes/mcbTestPalette.livecode" & return & tFolder & "//Toolset/palettes/mcbTestPalette.livecode" into tWays
   if the platform is "Linux" then
      put return & "/proc/self/root" & tFile after tWays
   end if
   put false into tLinked
   if the platform is "Linux" or the platform is "MacOS" then
      get shell("ln -s" && quote & tFolder & "/Toolset" & quote && quote & tFolder & "/Documents/tools" & quote & "; ln -s" && \
            quote & tFolder & "/Documents" & quote && quote & tFolder & "/mine" & quote)
      put there is a folder (tFolder & "/Documents/tools") and there is a folder (tFolder & "/mine") into tLinked
   end if
   if tLinked then
      put return & tFolder & "/Documents/tools/palettes/mcbTestPalette.livecode" after tWays
   else
      TestSkip "a file of the IDE's named through a link", "no link is made here"
   end if
   put mcbTestAsked() into tAsked
   repeat for each line tWay in tWays
      put TestCall("read_script", "{`stack`:`" & tWay & "`}") into tReply
      TestDiagnostic TestText(tReply)
      TestAssert "a file of the IDE's is refused as" && tWay, TestIsError(tReply) and TestText(tReply) contains "one of the IDE's" \
            and mcbTestAsked() is tAsked and "mcbTestPalette" is not among the lines of the mainStacks
   end repeat
   put TestCall("list_stacks") into tReply
   TestAssert "nor is it listed", not (TestText(tReply) contains "mcbTestPalette")
   TestAssert "the current folder is as it was", the defaultFolder is tBefore
   if tLinked then
      -- A new file in the IDE's folder, through the link
      put TestCall("save_stack", "{`stack`:`" & kUserStack & "`,`file`:`" & tFolder & "/Documents/tools/mcbTestNew.livecode`}") into tReply
      TestDiagnostic TestText(tReply)
      TestAssert "no stack is saved into the IDE's folder through a link", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's own" \
            and there is not a file (tFolder & "/Toolset/mcbTestNew.livecode")
      -- The user's file, through a link of theirs: asked about once, and
      -- the question says where it is
      put mcbTestAskedDetails() into tText
      put TestCall("read_script", "{`stack`:`" & tFolder & "/mine/mcbTestMine.livecode`}") into tReply
      put char (the number of chars of tText + 1) to -1 of mcbTestAskedDetails() into tText
      TestDiagnostic tText
      TestAssert "a file of the user's is asked about by its real path, and read", not TestIsError(tReply) and TestText(tReply) contains "FromTheFile" \
            and tText contains tMine
      delete stack "mcbTestMine"
      put mcbTestAsked() into tAsked
      put TestCall("read_script", "{`stack`:`" & tMine & "`}") into tReply
      TestAssert "and by its own path with no second question", not TestIsError(tReply) and mcbTestAsked() is tAsked
      delete stack "mcbTestMine"
      get shell("rm -f" && quote & tFolder & "/Documents/tools" & quote && quote & tFolder & "/mine" & quote)
   end if
   -- And after a yes, a file that is no stack is said to be none
   put "not a stack" into url ("file:" & tFolder & "/Documents/notes.txt")
   put the mainStacks into tText
   put TestCall("read_stack", "{`stack`:`" & tFolder & "/Documents/notes.txt`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a file that is no stack is said to be none", TestIsError(tReply) and TestText(tReply) contains "is not a stack file" \
         and TestText(tReply) contains (tFolder & "/Documents/notes.txt")
   TestAssert "and nothing of it is in memory", the mainStacks is tText
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestAFileOfTheIDEsIsRefusedByEveryPath

-- A stack of the user's own, saved in one of the IDE's folders, is refused
-- with the folder's name and what can be done, by the tools that read and
-- those that change; one named as the IDE's own are as it was
on TestTheToolsSayWhyAStackIsTakenForTheIDEs
   local tFolder, tReply, tWay, tWhy, tFile
   TestStart
   put TestIDEFolders() into tFolder
   get TestUserStack()
   get TestSavedStack("mcbTestTheirs", tFolder & "/Toolset", "Theirs")
   get TestSavedStack("revMcbTestTools", tFolder & "/Toolset", "NotTheirs")
   put "is in one of the IDE's own folders (" & tFolder & "/Toolset)" into tWhy
   repeat for each item tWay in "read_script,read_stack,make_changes,save_stack"
      if tWay is "make_changes" then
         put TestCall(tWay, "{`stack`:`mcbTestTheirs`,`changes`:[{`action`:`create`,`kind`:`button`}]}") into tReply
      else
         put TestCall(tWay, "{`stack`:`mcbTestTheirs`}") into tReply
      end if
      TestDiagnostic TestText(tReply)
      TestAssert tWay && "says that the folder is why, and what can be done", TestIsError(tReply) and TestText(tReply) contains "one of the IDE's" \
            and TestText(tReply) contains tWhy and TestText(tReply) contains "outside the IDE's folders can be worked on"
   end repeat
   put TestCall("read_script", "{`stack`:`revMcbTestTools`}") into tReply
   TestAssert "a stack named as the IDE's own are is refused as it was", TestIsError(tReply) and TestText(tReply) contains "is one of the IDE's;" \
         and not (TestText(tReply) contains "outside the IDE's folders")
   delete stack "mcbTestTheirs"
   put tFolder & "/Toolset/mcbTestTheirs.livecode" into tFile
   put TestCall("read_script", "{`stack`:`" & tFile & "`}") into tReply
   TestAssert "and so is its file, when it is not in memory", TestIsError(tReply) and TestText(tReply) contains tWhy \
         and "mcbTestTheirs" is not among the lines of the mainStacks
   delete stack "revMcbTestTools"
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestTheToolsSayWhyAStackIsTakenForTheIDEs

-- A call that a script left with exit to top is answered for when the next
-- request comes. Its client may have gone by then, and another connection
-- been given its name: that one was sent the answer.
on TestAnEndedCallIsAnsweredForToItsOwnConnectionOnly
   local tBefore, tReply, tFirstEnd, tSecondEnd, tStart
   TestStart
   put TestUserStack() into tReply
   TestListenerThatLeaves true
   put empty into sClosed
   put empty into sTwinOpened
   put the openSockets into tBefore
   put 20000 + random(20000) into sTwinLocal
   put "127.0.0.1:" & mcbServerPort() & "|first" into sTwinFirst
   put "127.0.0.1:" & mcbServerPort() & "|second" into sTwinSecond
   open socket from (":" & sTwinLocal) to sTwinFirst
   put TestAskOnSocket(sTwinFirst, TestHelloLine(1, TestToken()), 10) into tReply
   TestAssert "connected", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true"
   put TestBridgeEnd(tBefore, sTwinFirst) into tFirstEnd
   TestSendCall sTwinFirst, 2, "make_changes", "{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`New`}]}"
   -- The change is made, and leaves its socket's handler with it; then the
   -- client goes, and another program connects from its port (which Linux
   -- gives again only a second after it was closed)
   put the milliseconds into tStart
   repeat while there is not a button "New" of card 1 of stack kUserStack and the milliseconds - tStart < 10000
      wait 20 milliseconds with messages
   end repeat
   TestListenerThatLeaves false
   TestAssert "the change was made", there is a button "New" of card 1 of stack kUserStack
   mcbTestTwinCloses
   wait 1200 milliseconds with messages
   put empty into sLines[sTwinSecond]
   mcbTestTwinOpens
   put the milliseconds into tStart
   repeat while (sTwinOpened is empty or TestBridgeEnd(tBefore, sTwinSecond) is empty) and the milliseconds - tStart < 3000
      wait 20 milliseconds with messages
   end repeat
   put TestBridgeEnd(tBefore, sTwinSecond) into tSecondEnd
   TestDiagnostic "the bridge's ends:" && tFirstEnd && "and" && tSecondEnd
   put TestCall("list_stacks") into tReply
   TestAssert "the next call is carried out", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true"
   put the milliseconds into tStart
   repeat while sLines[sTwinSecond] is empty and the milliseconds - tStart < 700
      wait 20 milliseconds with messages
   end repeat
   TestDiagnostic "the other connection has read:" && sLines[sTwinSecond]
   try
      close socket sTwinSecond
   catch tReply
   end try
   if tFirstEnd is empty or tSecondEnd is not tFirstEnd then
      TestSkip "an ended call is answered for to its own connection only", "the second connection was not given the first one's name here"
      exit TestAnEndedCallIsAnsweredForToItsOwnConnectionOnly
   end if
   TestAssert "the other connection is not sent the ended call's answer", sLines[sTwinSecond] is empty
end TestAnEndedCallIsAnsweredForToItsOwnConnectionOnly

-- The connection that the test below has send sFloodData in a moment
local sFloodSocket, sFloodData

-- (with a message, so that the engine goes on while it is sent)
on mcbTestFloodGoes
   local tError
   try
      write sFloodData to socket sFloodSocket with message "mcbTestFloodSent"
      read from socket sFloodSocket until numToChar(10) with message "mcbTestLineBack"
   catch tError
   end try
end mcbTestFloodGoes

on mcbTestFloodSent
end mcbTestFloodSent

-- A connection that gives no token and sends data with no line end was
-- read for as long as it went on, and all of it was kept in memory. It is
-- closed as soon as it has sent more than a hello can be, also while a
-- tool waits, and the client's connection goes on.
on TestAConnectionWithNoTokenIsClosedOnceItSentTooMuch
   local tClaude, tLines, tReply, tStart, tAfter, tIndex, tPart
   TestStart
   put empty into sClosed
   put "127.0.0.1:" & mcbServerPort() & "|claude" into tClaude
   put "127.0.0.1:" & mcbServerPort() & "|lines" into tLines
   open socket to tClaude
   put TestAskOnSocket(tClaude, TestHelloLine(1, TestToken()), 10) into tReply
   TestAssert "a client is connected", xtaJsonText(xtaJsonMember(tReply, "ok")) is "true" and mcbServerClients() is 1
   put "0123456789" into tPart
   repeat 11 times
      put tPart & tPart into tPart
   end repeat
   -- (20 KB; its start has an id as a request has it, which the refusal
   -- then names)
   put "{" & quote & "id" & quote & ":4," & quote & "x" & quote & ":" & quote & tPart into sFloodData
   put "127.0.0.1:" & mcbServerPort() & "|flood" into sFloodSocket
   put empty into sLines[sFloodSocket]
   open socket to sFloodSocket
   put the milliseconds into tStart
   mcbTestFloodGoes
   repeat while not (sFloodSocket is among the lines of sClosed) and the milliseconds - tStart < 4000
      wait 10 milliseconds with messages
   end repeat
   put the milliseconds - tStart into tAfter
   TestDiagnostic "20 KB with no line end: closed after" && tAfter && "ms, and told" && sLines[sFloodSocket]
   -- (a connection that says nothing is closed after five seconds)
   TestAssert "it is closed as soon as it has sent more than a hello can be", sFloodSocket is among the lines of sClosed and tAfter < 3000
   -- One line after another, none with the token: each is refused, and the
   -- connection is closed once they are as much
   open socket to tLines
   repeat with tIndex = 1 to 20
      put TestAskOnSocket(tLines, "{" & quote & "id" & quote & ":" & tIndex & "," & quote & "x" & quote & ":" & quote & char 1 to 1000 of tPart & quote & "}", 2) into tReply
      if tIndex is 1 then
         TestAssert "a line without the token is refused as before", xtaJsonText(xtaJsonMember(tReply, "error")) contains "The token is not the bridge's" \
               and xtaJsonText(xtaJsonMember(tReply, "id")) is 1
      end if
      wait 50 milliseconds with messages
      if tLines is among the lines of sClosed then
         exit repeat
      end if
   end repeat
   TestDiagnostic "1000 characters a line: closed after line" && tIndex
   TestAssert "a connection that sent as much in lines is closed too", tLines is among the lines of sClosed and tIndex > 5 and tIndex < 12
   -- While a tool waits: the user takes a second and a half to say yes to
   -- a run, whose code then says which connections are open
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with "slow"
   put "127.0.0.1:" & mcbServerPort() & "|second" into sFloodSocket
   open socket to sFloodSocket
   repeat with tIndex = 1 to 20
      send "mcbTestTwinTick" to me in (tIndex * 100) milliseconds
   end repeat
   send "mcbTestFloodGoes" to me in 300 milliseconds
   put TestAskOnSocket(tClaude, "{" & quote & "id" & quote & ":2," & quote & "token" & quote & ":" & quote & TestToken() & quote & "," & \
         quote & "method" & quote & ":" & quote & "call" & quote & "," & quote & "tool" & quote & ":" & quote & "run_code" & quote & "," & \
         quote & "arguments" & quote & ":{" & quote & "code" & quote & ":" & quote & "put the openSockets" & quote & "}}", 20) into tReply
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   TestDiagnostic TestText(tReply)
   TestAssert "the client's call is carried out", xtaJsonText(xtaJsonMember(tReply, "id")) is 2 and TestText(tReply) contains "|claude"
   TestAssert "and the other was closed while it waited", not (TestText(tReply) contains "|second")
   TestAssert "the client is still one", mcbServerClients() is 1 and not (tClaude is among the lines of sClosed)
   try
      close socket sFloodSocket
   catch tReply
   end try
   close socket tClaude
end TestAConnectionWithNoTokenIsClosedOnceItSentTooMuch

on mcbTestLinesBack pSocket, pData
   put pData after sLines[pSocket]
   read from socket pSocket until numToChar(10) with message "mcbTestLinesBack"
end mcbTestLinesBack

-- Sends the parts of pParts (numbered from 1, as bytes) on a new
-- connection, each a moment after the one before it, and gives back the
-- first pCount lines that answer them
private function TestAskInParts pName, pParts, pCount
   local tSocket, tIndex, tStart
   put "127.0.0.1:" & mcbServerPort() & "|" & pName into tSocket
   put empty into sLines[tSocket]
   open socket to tSocket
   read from socket tSocket until numToChar(10) with message "mcbTestLinesBack"
   repeat with tIndex = 1 to the number of elements of pParts
      write pParts[tIndex] to socket tSocket
      wait 150 milliseconds with messages
   end repeat
   put the milliseconds into tStart
   repeat while the number of lines of sLines[tSocket] < pCount and the milliseconds - tStart < 10000
      wait 20 milliseconds with messages
   end repeat
   close socket tSocket
   return textDecode(sLines[tSocket], "UTF-8")
end TestAskInParts

-- A client is answered the same however its first lines come: in pieces,
-- several at once, or as one long line that begins with the token
on TestAClientsFirstLinesMayComeInAnyPieces
   local tHello, tLine, tParts, tReplies, tReply, tAt, tPart, tEnd
   TestStart
   put numToChar(10) into tEnd
   put textEncode(TestHelloLine(1, TestToken()) & tEnd, "UTF-8") into tHello
   -- The token itself cut in two
   put byte 1 to 24 of tHello into tParts[1]
   put byte 25 to -1 of tHello into tParts[2]
   put TestAskInParts("pieces", tParts, 1) into tReplies
   TestAssert "a hello in two pieces is answered", tReplies contains (quote & "id" & quote & ":1," & quote & "ok" & quote & ":true")
   -- Three requests at once
   put empty into tParts
   put tHello & textEncode(TestRequestLine("status") & tEnd & TestRequestLine("call", "list_stacks") & tEnd, "UTF-8") into tParts[1]
   put TestAskInParts("together", tParts, 3) into tReplies
   TestDiagnostic tReplies
   TestAssert "three requests sent together are each answered, in turn", the number of lines of tReplies is 3 \
         and line 1 of tReplies contains "protocol" and line 2 of tReplies contains "asking" and line 3 of tReplies contains "isError"
   -- A hello, and with it the start of a call, cut inside a letter that is
   -- two bytes long
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put textEncode(TestRequestLine("call", "run_code", "{`code`:`put toUpper(\`caf" & numToCodepoint(233) & "\`)`}") & tEnd, "UTF-8") into tLine
   put byteOffset(numToByte(195), tLine) into tAt
   put empty into tParts
   put tHello & byte 1 to tAt of tLine into tParts[1]
   put byte tAt + 1 to -1 of tLine into tParts[2]
   put TestAskInParts("cut", tParts, 2) into tReplies
   TestDiagnostic tReplies
   put xtaJsonParse(line 2 of tReplies) into tReply
   TestAssert "a call cut inside a letter is read whole", tAt > 0 and the number of lines of tReplies is 2 \
         and TestText(tReply) contains ("CAF" & numToCodepoint(201))
   -- No hello, and a first line far longer than one, in three pieces: the
   -- server sends some calls so, on a connection of their own
   put "0123456789" into tPart
   repeat 13 times
      put tPart & tPart into tPart
   end repeat
   put textEncode(TestRequestLine("call", "list_stacks", "{`x`:`" & tPart & "`}") & tEnd, "UTF-8") into tLine
   put empty into tParts
   put byte 1 to 9000 of tLine into tParts[1]
   put byte 9001 to 50000 of tLine into tParts[2]
   put byte 50001 to -1 of tLine into tParts[3]
   put TestAskInParts("long", tParts, 1) into tReplies
   TestAssert "a long first line with the token is read whole", tReplies contains (quote & "ok" & quote & ":true") and tReplies contains "isError"
end TestAClientsFirstLinesMayComeInAnyPieces

--------------------------------------------------------------------------------
-- Undo: what it says of a run whose checkpoint is gone, of how many
-- changes it takes, and of the change it goes on to

-- A run on the user's stack that sets its cMark to pValue, through the
-- bridge: the path of the checkpoint the run took
private function TestRunKeepingACheckpoint pStack, pValue
   local tFile, tFolder, tBefore, tReply, tName, tNew
   -- (a checkpoint taken here shows the folder they are kept in)
   put xtaCheckpointSave(pStack) into tFile
   set the itemDelimiter to "/"
   put item 1 to -2 of tFile into tFolder
   set the itemDelimiter to comma
   delete file tFile
   put files(tFolder) into tBefore
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & the short name of pStack & "`,`code`:`set the cMark of this stack to " & pValue & "`}") into tReply
   repeat for each line tName in files(tFolder)
      if tName is not among the lines of tBefore then
         put tFolder & "/" & tName into tNew
      end if
   end repeat
   return tNew
end TestRunKeepingACheckpoint

-- A run whose checkpoint was gone was answered "Undid 1 set of changes,
-- but some of it could not be put back" and listed as undone, with
-- nothing undone. It is said not to be undone now, with the reason, and
-- listed as what cannot be undone.
on TestUndoSaysWhenARunsCheckpointIsGone
   local tStack, tFile, tReply
   TestStart
   put TestUserStack() into tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestRunKeepingACheckpoint(tStack, 1) into tFile
   TestAssert "a run on the stack keeps a checkpoint", the cMark of tStack is 1 and tFile is not empty and there is a file tFile
   delete file tFile
   put TestCall("undo_changes", "{`entry`:1}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "nothing is said to be undone", TestIsError(tReply) and TestText(tReply) begins with "Nothing was undone:" \
         and not (TestText(tReply) contains "Undid")
   TestAssert "and the reason is given", TestText(tReply) contains "saved before the run is gone" and TestText(tReply) contains kUserStack
   TestAssert "what the run did stays", the cMark of tStack is 1
   put TestCall("list_changes") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the run is listed as what cannot be undone", TestText(tReply) contains "1: " \
         and TestText(tReply) contains "(its saved copy is gone, so it cannot be undone)" \
         and not (TestText(tReply) contains "(undone)") and not (TestText(tReply) contains "(applied)") and not (TestText(tReply) contains "(lost)")
   put TestCall("undo_changes", "{`entry`:1}") into tReply
   TestAssert "asked again, it is not called undone already", TestIsError(tReply) and TestText(tReply) contains "is gone" \
         and not (TestText(tReply) contains "already")
   put TestCall("undo_changes") into tReply
   TestAssert "and with no number there is nothing to undo", TestIsError(tReply) and TestText(tReply) contains "nothing to undo"
   delete stack kUserStack
end TestUndoSaysWhenARunsCheckpointIsGone

-- Turning the bridge on deleted every folder of checkpoints whose name was
-- more than a day old: also that of an IDE that had been running since
-- yesterday, whose runs could then not be undone any more, this one with
-- the Assistant on among them. What is left over is for the Assistant's
-- library to delete, which looks at when it was last touched.
on TestTurningTheBridgeOnKeepsTheCheckpointsOfARunningIDE
   local tFolder
   put specialFolderPath("temporary") & "/xtalkassistant-" & the seconds - 2 * 86400 & "-" & the processID & "1" into tFolder
   create folder tFolder
   put "a stack" into url ("binfile:" & tFolder & "/checkpoint-1.livecode")
   TestStart
   TestAssert "a checkpoint made now, in the folder of an IDE started two days ago, stays when the server starts", \
         there is a file (tFolder & "/checkpoint-1.livecode")
   mcbServerStop
   TestStartLink
   TestAssert "and when the link does", there is a file (tFolder & "/checkpoint-1.livecode")
   mcbLinkStop
   if there is a file (tFolder & "/checkpoint-1.livecode") then
      delete file (tFolder & "/checkpoint-1.livecode")
   end if
   delete folder tFolder
end TestTurningTheBridgeOnKeepsTheCheckpointsOfARunningIDE

-- Undo of a change takes every later one on its stack with it, and neither
-- the question nor the answer said how many: Claude read "Undid 38 sets of
-- changes" and could not tell which.
on TestUndoSaysHowManyChangesAndWhich
   local tStack, tReply, tName, tAsked, tDetails
   TestStart
   put TestUserStack() into tStack
   create stack "mcbTestOther"
   repeat for each item tName in "First,There,Second,Third"
      put TestCall("make_changes", "{`stack`:`" & item (offset("There", tName) + 1) of (kUserStack & ",mcbTestOther") & "`," & \
            "`changes`:[{`action`:`create`,`kind`:`button`,`name`:`" & tName & "`}]}") into tReply
      TestAssert tName && "is made", not TestIsError(tReply)
   end repeat
   set the label of button "First" of card 1 of tStack to "The user's"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("undo_changes", "{`entry`:1}") into tReply
   put mcbTestAsked() into tAsked
   put mcbTestAskedDetails() into tDetails
   TestDiagnostic tAsked & tDetails
   TestAssert "the question says how many go", tAsked contains "Undo Claude's change 1 and the 2 after it?" and tDetails contains "3 changes in all"
   TestAssert "with No nothing is undone", TestIsError(tReply) and there is a button "Third" of card 1 of tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("undo_changes", "{`entry`:1}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the answer says how many were undone, and which", not TestIsError(tReply) \
         and TestText(tReply) begins with "Undid 3 sets of changes: numbers 4, 3 and 1." and TestText(tReply) contains "read it again before changing it"
   set the label of button "There" of card 1 of stack "mcbTestOther" to "The user's"
   put TestCall("undo_changes", "{`entry`:2}") into tReply
   put char (the number of chars of tAsked + 1) to -1 of mcbTestAsked() into tAsked
   put char (the number of chars of tDetails + 1) to -1 of mcbTestAskedDetails() into tDetails
   TestDiagnostic line -1 of tAsked & return & tDetails & return & TestText(tReply)
   TestAssert "one alone is asked about as one", tAsked ends with ("Undo Claude's change 2?" & return) and tDetails contains "take back its change 2 to this stack, and no other"
   TestAssert "and answered as one", not TestIsError(tReply) and TestText(tReply) begins with "Undid 1 set of changes: number 2."
   delete stack "mcbTestOther"
end TestUndoSaysHowManyChangesAndWhich

-- When only some of it could be undone, the answer says which was, and
-- which was not
on TestUndoSaysWhichWasUndoneAndWhichWasNot
   local tStack, tFile, tReply
   TestStart
   put TestUserStack() into tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Before`}]}") into tReply
   put TestRunKeepingACheckpoint(tStack, 1) into tFile
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`After`}]}") into tReply
   TestAssert "a change, a run and a change", there is a file tFile and there is a button "After" of card 1 of tStack
   delete file tFile
   put TestCall("undo_changes", "{`entry`:1}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the changes are undone, the run is not", TestIsError(tReply) and the cMark of tStack is 1 \
         and there is not a button "Before" of card 1 of tStack and there is not a button "After" of card 1 of tStack
   TestAssert "the answer says so, by number", TestText(tReply) begins with "Undid 2 sets of changes, but" \
         and TestText(tReply) contains "Undone: numbers 3 and 1. Not undone: number 2."
end TestUndoSaysWhichWasUndoneAndWhichWasNot

-- A window that the user has moved since a change moved it stays where it
-- is when the change is undone. The answer says so, as "the stack is as it
-- was before" is not all of it then.
on TestUndoSaysThatTheWindowStaysWhereTheUserPutIt
   local tStack, tReply, tUndone
   TestStart
   put TestUserStack() into tStack
   set the rect of tStack to 100, 100, 500, 400
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`rect`:[50,60,650,460]}}]}") into tReply
   put TestCall("undo_changes") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "left alone, it goes back", not TestIsError(tReply) and the rect of tStack is "100,100,500,400" and not (TestText(tReply) contains "window")
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`rect`:[50,60,650,460]}}]}") into tReply
   set the topLeft of tStack to 300, 200
   put TestCall("undo_changes") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "moved since, it stays, and Claude is told", not TestIsError(tReply) and the rect of tStack is "300,200,700,500" \
         and TestText(tReply) contains ("The window of the stack" && quote & kUserStack & quote && "keeps the place or the size that the user gave it since.")
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`rect`:[50,60,650,460]}}]}") into tReply
   set the topLeft of tStack to 310, 210
   put mcbUndoLast() into tUndone
   TestDiagnostic tUndone["text"]
   TestAssert "and so is the user, in their own words", tUndone["ok"] is true and the rect of tStack is "310,210,710,510" \
         and tUndone["text"] ends with "Its window keeps the place or the size that you gave it since."
end TestUndoSaysThatTheWindowStaysWhereTheUserPutIt

-- The newest change was made to a stack that is not open any more, and
-- nobody told the bridge (it was closed, or renamed, with the messages
-- locked). Undo Last Change stayed on it: the changes before it could not
-- be reached from the menu. It goes on to the newest that can be undone,
-- after the user says yes to that one, and says which it was.
on TestUndoLastChangeGoesPastAStackThatIsNotOpen
   local tStack, tReply, tUndone, tAsked, tDetails
   TestStart
   put TestUserStack() into tStack
   create stack "mcbTestOther"
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`First`}]}") into tReply
   put TestCall("make_changes", "{`stack`:`" & kUserStack & "`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Second`}]}") into tReply
   put TestCall("make_changes", "{`stack`:`mcbTestOther`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Theirs`}]}") into tReply
   lock messages
   set the name of stack "mcbTestOther" to "mcbTestRenamed"
   unlock messages

   -- Claude can name a change, so nothing it did not ask for is undone: it
   -- is told which one it could name
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put mcbTestAsked() into tAsked
   put TestCall("undo_changes") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "Claude is told that the newest cannot be undone now", TestIsError(tReply) and TestText(tReply) begins with "Not undone:" \
         and TestText(tReply) contains "mcbTestOther" and TestText(tReply) contains "can be undone later"
   TestAssert "and which is the newest that can be", TestText(tReply) contains "The newest change that can be undone now is number 2" \
         and TestText(tReply) contains ("(Applied 1 change to the stack" && quote & kUserStack & quote & ")")
   TestAssert "nothing is undone, and the user is not asked", there is a button "Second" of card 1 of tStack and mcbTestAsked() is tAsked

   -- The user is asked before a change other than the last goes
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put mcbUndoLast() into tUndone
   put char (the number of chars of tAsked + 1) to -1 of mcbTestAsked() into tAsked
   put mcbTestAskedDetails() into tDetails
   TestDiagnostic tAsked & tDetails & tUndone["text"]
   TestAssert "the menu asks about the one before it, by name", tAsked contains "Undo Claude's change 2 instead?" \
         and tDetails contains "mcbTestOther" and tDetails contains kUserStack
   TestAssert "with Cancel nothing is undone", tUndone["ok"] is false and tUndone["text"] begins with "Nothing was undone." \
         and there is a button "Second" of card 1 of tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put mcbUndoLast() into tUndone
   TestDiagnostic tUndone["text"]
   TestAssert "with Undo it is undone, and no other", tUndone["ok"] is true and there is not a button "Second" of card 1 of tStack \
         and there is a button "First" of card 1 of tStack
   TestAssert "and the user is told which it was", tUndone["text"] contains "It was change 2: Applied 1 change to the stack" and tUndone["text"] contains kUserStack
   put TestCall("list_changes") into tReply
   TestAssert "the newest is still listed, as one to undo", line -1 of TestText(tReply) begins with "3:" and line -1 of TestText(tReply) ends with "(applied)"
   put mcbUndoLast() into tUndone
   TestAssert "then the one before that", tUndone["ok"] is true and there is not a button "First" of card 1 of tStack

   -- Nothing else is left: why it cannot be is said, as before
   put mcbTestAsked() into tAsked
   put mcbUndoLast() into tUndone
   TestDiagnostic tUndone["text"]
   TestAssert "nothing else is left, so the reason is given, and nothing asked", tUndone["ok"] is false and mcbTestAsked() is tAsked \
         and tUndone["text"] begins with "It could not be undone:" and tUndone["text"] contains "mcbTestOther"
   -- Under its name again, it is undone, with no question
   lock messages
   set the name of stack "mcbTestRenamed" to "mcbTestOther"
   unlock messages
   put mcbUndoLast() into tUndone
   TestDiagnostic tUndone["text"]
   TestAssert "back under its name, the newest is undone, with no question", tUndone["ok"] is true and mcbTestAsked() is tAsked \
         and there is not a button "Theirs" of card 1 of stack "mcbTestOther"
   delete stack "mcbTestOther"
end TestUndoLastChangeGoesPastAStackThatIsNotOpen

-- A run on a stack that changes another one has a change for each, and
-- Claude is told whose is whose
on TestAStackRunSaysTheChangeOfTheOtherStack
   local tStack, tReply, tText
   TestStart
   put TestUserStack() into tStack
   create stack "mcbTestSecond"
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("run_code", "{`where`:`stack`,`stack`:`" & kUserStack & "`,`code`:`set the cMark of this stack to 1\nset the cMark of stack \`mcbTestSecond\` to 1`}") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   TestAssert "both changed", not TestIsError(tReply) and the cMark of tStack is 1 and the cMark of stack "mcbTestSecond" is 1
   TestAssert "the answer names the other stack", tText contains ("The run changed the user's stack" && quote & "mcbTestSecond" & quote & ".")
   TestAssert "and says whose each change is", tText contains "This is change 1; undo_changes with entry 1 takes the stack back to before the run." \
         and tText contains "The next, in the order they are named, is change 2"
   put TestCall("undo_changes", "{`entry`:2}") into tReply
   TestAssert "the other stack goes back by its number", not TestIsError(tReply) and the cMark of stack "mcbTestSecond" is empty and the cMark of stack kUserStack is 1
   delete stack "mcbTestSecond"
end TestAStackRunSaysTheChangeOfTheOtherStack

--------------------------------------------------------------------------------
-- Opening a stack, and showing one (open_stack and show_in_ide)

-- The handlers of the stacks below that ran, in order
global gMcbTestMarks

-- The file of a stack named pName, which is not in memory: the card "Main"
-- with the button "Go" and the field "Notes", and the card "Other" with the
-- button "Far". Its handlers for each message that opens or closes it, or
-- goes to a card, leave a mark. With pSubstack it has a substack of that
-- name.
private function TestFileWithMarks pName, pFolder, pSubstack
   local tStack, tCard, tMessage, tScript, tOldDefault, tFile
   put the defaultStack into tOldDefault
   lock messages
   create invisible stack pName
   put the long id of stack pName into tStack
   set the rect of tStack to "300,300,700,600"
   put the long id of card 1 of tStack into tCard
   set the name of tCard to "Main"
   create button "Go" in tCard
   set the script of it to "on mouseUp" & return & "   put 1 into tOne" & return & "end mouseUp"
   create field "Notes" in tCard
   set the defaultStack to pName
   create card "Other"
   put the long id of card "Other" of tStack into tCard
   create button "Far" in tCard
   put the long id of card "Main" of tStack into tCard
   go tCard
   repeat for each item tMessage in "preOpenStack,openStack,preOpenCard,openCard,closeCard,closeStack,closeStackRequest"
      put "on" && tMessage & return & "global gMcbTestMarks" & return & \
            "put" && quote & tMessage & space & quote && "after gMcbTestMarks" & return & "end" && tMessage & return after tScript
   end repeat
   set the script of tStack to tScript
   set the visible of tStack to true
   if pSubstack is not empty then
      create invisible stack pSubstack
      set the mainStack of stack pSubstack to pName
   end if
   set the defaultStack to tOldDefault
   put pFolder & "/" & pName & ".livecode" into tFile
   save tStack as tFile
   delete stack pName
   unlock messages
   put empty into gMcbTestMarks
   return tFile
end TestFileWithMarks

-- What a call that is refused leaves as it was: the stacks in memory and
-- their windows, the card each shows, what is selected, the defaultStack
-- and lockMessages
private function TestShownNow
   local tState, tName, tList
   put "defaultStack" && the short name of the defaultStack & return & "lockMessages" && the lockMessages & return into tState
   put the selectedObjects into tList
   replace return with "; " in tList
   put "selected" && tList & return after tState
   put the openStacks into tList
   replace return with "; " in tList
   put "open" && tList & return after tState
   repeat for each line tName in the mainStacks
      put tName && the mode of stack tName && the short id of this card of stack tName & return after tState
   end repeat
   return tState
end TestShownNow

-- What the user was asked since they were asked pBefore
private function TestAskedSince pBefore
   return char (the number of chars of pBefore + 1) to -1 of mcbTestAsked()
end TestAskedSince

private command TestTakeAway pName
   if pName is among the lines of the mainStacks then
      lock messages
      -- (LiveCode 9.6.3 crashes when the defaultStack is deleted)
      set the defaultStack to "mcbTestIDE"
      delete stack pName
      unlock messages
   end if
end TestTakeAway

-- open_stack opens a stack file after the user said yes to it, once for
-- each file, with none of its handlers run; and then it is the stack that
-- the tools work on when none is named, until the user turns to another
on TestOpenStackOpensAFileWithNoneOfItsHandlers
   global gMcbTestEditorStack
   local tReply, tFolder, tFile, tAsked, tBefore, tText, tStack
   TestStart
   put TestIDEFolders() into tFolder
   put TestFileWithMarks("mcbTestProject", tFolder & "/Documents") into tFile
   put TestUserStack() into tStack
   -- (a script of the user's own stack is open in the Script Editor)
   put kUserStack into gMcbTestEditorStack
   put TestShownNow() into tBefore

   -- No
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("open_stack", "{`path`:`" & tFile & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestDiagnostic mcbTestAskedDetails()
   TestAssert "the user is asked, and shown the path", mcbTestAsked() is ("Claude asks to open a stack file." & return) and mcbTestAskedDetails() contains tFile \
         and mcbTestAskedDetails() contains "Its opening handlers (preOpenStack, openStack, openCard) do not run. Once it is open its other handlers can" \
         and mcbTestAskedDetails() contains "say yes only if you know where the stack is from"
   TestAssert "a no is told to Claude", TestIsError(tReply) and TestText(tReply) contains "was not opened" and TestText(tReply) contains tFile
   TestAssert "and nothing is loaded or changed", TestShownNow() is tBefore and gMcbTestMarks is empty

   -- Yes
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("open_stack", "{`path`:`" & tFile & "`}") into tReply
   put TestText(tReply) into tText
   TestDiagnostic tText
   wait 150 milliseconds with messages
   TestAssert "a yes opens it, to be edited", not TestIsError(tReply) and "mcbTestProject" is among the lines of the openStacks and the mode of stack "mcbTestProject" is 1
   TestAssert "with none of its handlers run" && gMcbTestMarks, gMcbTestMarks is empty and the lockMessages is false
   TestAssert "the answer says so, and what it is", tText begins with ("Opened the stack" && quote & "mcbTestProject" & quote && "(" & tFile & ")") \
         and tText contains "Messages were locked as it opened, so its opening handlers (preOpenStack, openStack, openCard) did not run." and tText contains "2 cards" and tText contains "read_stack gives its outline"
   TestAssert "the defaultStack is the user's", the short name of the defaultStack is kUserStack

   -- The stack the other tools work on, though a script of another one is
   -- open in the Script Editor
   put TestText(TestCall("read_stack")) into tText
   TestAssert "read_stack reads it when none is named", tText contains "mcbTestProject" and tText contains "Notes"
   put TestText(TestCall("list_stacks")) into tText
   TestDiagnostic tText
   TestAssert "and list_stacks says so", tText contains "mcbTestProject"
   put TestText(TestCall("ide_context")) into tText
   TestAssert "ide_context too", tText contains ("working on the stack" && quote & "mcbTestProject" & quote)

   -- Again, and by its path in another tool: no question
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put mcbTestAsked() into tAsked
   put TestCall("open_stack", "{`path`:`" & tFile & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "opened twice, it is said to be open", not TestIsError(tReply) and TestText(tReply) contains "was open already" and TestText(tReply) contains "2 cards"
   put TestCall("open_stack", "{`path`:`mcbTestProject`,`run_handlers`:true}") into tReply
   TestAssert "nor do its handlers run then", not TestIsError(tReply) and TestText(tReply) contains "none of its handlers ran" and gMcbTestMarks is empty
   TestTakeAway "mcbTestProject"
   put TestCall("read_stack", "{`stack`:`" & tFile & "`}") into tReply
   TestAssert "a file the user said yes to is asked about once", not TestIsError(tReply) and mcbTestAsked() is tAsked

   -- It is in memory now, with no window: its name opens it
   TestAssert "read_stack opens no window", the mode of stack "mcbTestProject" is 0
   put TestCall("open_stack", "{`path`:`mcbTestProject`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "one in memory opens by its name, with no question", not TestIsError(tReply) and the mode of stack "mcbTestProject" is 1 \
         and mcbTestAsked() is tAsked and gMcbTestMarks is empty

   -- The user turns to another stack
   put TestText(TestCall("read_stack")) into tText
   TestAssert "it is worked on again", tText contains "mcbTestProject"
   go stack kUserStack
   put TestText(TestCall("read_stack")) into tText
   TestAssert "until the user turns to another", tText contains kUserStack and not (tText contains "mcbTestProject")
   put empty into gMcbTestEditorStack
   lock messages
   go stack "mcbTestProject"
   unlock messages
   put TestText(TestCall("read_stack")) into tText
   TestAssert "and then it is the one in front, as before", tText contains "mcbTestProject"
   TestTakeAway "mcbTestProject"
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestOpenStackOpensAFileWithNoneOfItsHandlers

-- With run_handlers the code of the file runs, so the user is asked each
-- time, in words that say so, and it is refused where run_code is
on TestOpenStackRunsHandlersAsRunCodeDoes
   local tReply, tFolder, tFile, tAsked, tMark, tBefore, tText, tPath, tCase
   TestStart
   put TestIDEFolders() into tFolder
   put TestFileWithMarks("mcbTestProject", tFolder & "/Documents") into tFile
   put "{`path`:`" & tFile & "`,`run_handlers`:true}" into tPath
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestCall("open_stack", tPath) into tReply
   TestDiagnostic TestText(tReply)
   TestDiagnostic mcbTestAskedDetails()
   TestAssert "the question says that its handlers run, and shows the path", mcbTestAsked() is ("Claude asks to open and run a stack." & return) \
         and mcbTestAskedDetails() contains tFile and mcbTestAskedDetails() contains "preOpenStack, openStack, openCard" and mcbTestAskedDetails() contains "can do anything"
   repeat for each item tMark in "preOpenStack,openStack,preOpenCard,openCard"
      TestAssert tMark && "ran", tMark is among the words of gMcbTestMarks
   end repeat
   TestAssert "and the answer says so", not TestIsError(tReply) and TestText(tReply) contains "let its own handlers (preOpenStack, openStack, openCard) run" \
         and the mode of stack "mcbTestProject" is 1
   -- Each time
   TestTakeAway "mcbTestProject"
   put empty into gMcbTestMarks
   put mcbTestAsked() into tAsked
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestShownNow() into tBefore
   put TestCall("open_stack", tPath) into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "it is asked about again, and a no opens nothing", TestAskedSince(tAsked) is ("Claude asks to open and run a stack." & return) \
         and TestIsError(tReply) and TestText(tReply) begins with "Nothing was opened:" and TestShownNow() is tBefore and gMcbTestMarks is empty

   -- One in memory with no window: only its handlers are asked about
   put TestCall("read_stack", "{`stack`:`" & tFile & "`}") into tReply
   put mcbTestAskedDetails() into tText
   put TestCall("open_stack", "{`path`:`mcbTestProject`,`run_handlers`:true}") into tReply
   put char (the number of chars of tText + 1) to -1 of mcbTestAskedDetails() into tText
   TestDiagnostic tText
   TestAssert "one in memory is asked about as such", TestIsError(tReply) and tText contains "is in memory, with no window" and tText contains tFile \
         and the mode of stack "mcbTestProject" is 0 and gMcbTestMarks is empty
   TestTakeAway "mcbTestProject"

   -- Read Only, and run_code turned off: refused with no question. Without
   -- its handlers the stack opens all the same.
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   repeat for each item tCase in "Read Only,run_code"
      if tCase is "Read Only" then
         mcbSetReadOnly true
      else
         mcbSetToolsOff "run_code"
      end if
      put mcbTestAsked() into tAsked
      put TestCall("open_stack", tPath) into tReply
      TestDiagnostic TestText(tReply)
      TestAssert tCase & ": refused, with the reason and what works", TestIsError(tReply) and TestText(tReply) contains tCase and TestText(tReply) contains "Without it, open_stack opens the stack"
      TestAssert tCase & ": nobody is asked, and nothing is opened", mcbTestAsked() is tAsked and TestShownNow() is tBefore and gMcbTestMarks is empty
      put TestCall("open_stack", "{`path`:`" & tFile & "`}") into tReply
      TestAssert tCase & ": it opens without them", not TestIsError(tReply) and the mode of stack "mcbTestProject" is 1 and gMcbTestMarks is empty
      TestTakeAway "mcbTestProject"
      mcbSetReadOnly false
      mcbSetToolsOff empty
   end repeat
   mcbSetToolsOff "open_stack"
   put TestCall("open_stack", "{`path`:`" & tFile & "`}") into tReply
   TestAssert "turned off itself, it opens nothing", TestIsError(tReply) and TestText(tReply) contains "open_stack off" and TestShownNow() is tBefore
   mcbSetToolsOff empty

   -- Stop Asking covers it, as it covers a run, and the log has it
   mcbSetUnasked true
   put mcbTestAsked() into tAsked
   put TestCall("open_stack", tPath) into tReply
   TestAssert "with asking off it goes ahead", not TestIsError(tReply) and mcbTestAsked() is tAsked and "openStack" is among the words of gMcbTestMarks
   put textDecode(url ("binfile:" & mcbUnaskedLogPath()), "UTF-8") into tText
   TestAssert "and is noted in the log", tText contains "Claude asks to open and run a stack." and tText contains tFile
   mcbSetUnasked false
   TestTakeAway "mcbTestProject"
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestOpenStackRunsHandlersAsRunCodeDoes

-- What open_stack cannot open is told in words. Where it is known before
-- the file is read, nobody is asked.
on TestOpenStackSaysWhatItCannotOpen
   local tReply, tFolder, tFile, tAsked, tBefore, tStack, tPath, tCase, tExpect
   TestStart
   put TestIDEFolders() into tFolder
   put TestUserStack() into tStack
   create folder (tFolder & "/Documents/other")
   put TestStackFileNotInMemory(kUserStack & "2", tFolder & "/Documents/other") into tFile
   put "not a stack" into url ("file:" & tFolder & "/Documents/notes.txt")
   put numToByte(0) & numToByte(0) & numToByte(8) & numToByte(0) & "STAK" & "xxxxxxxxxxxxxxxx" into url ("binfile:" & tFolder & "/Documents/Old Stack")
   get TestStackFileNotInMemory("mcbTestPalette", tFolder & "/Toolset/palettes")
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   put TestShownNow() into tBefore

   put mcbTestAsked() into tAsked
   repeat for each item tCase in "none,file,folder,IDE,name"
      switch tCase
         case "none"
            put "{}" into tPath
            put "Give the full path of a stack file" into tExpect
            break
         case "file"
            put "{`path`:`" & tFolder & "/Documents/nowhere.livecode`}" into tPath
            put "There is no file" into tExpect
            break
         case "folder"
            put "{`path`:`" & tFolder & "/Documents`}" into tPath
            put "is a folder" into tExpect
            break
         case "IDE"
            put "{`path`:`" & tFolder & "/Toolset/palettes/mcbTestPalette.livecode`}" into tPath
            put "one of the IDE's" into tExpect
            break
         case "name"
            put "{`path`:`No Such Stack`}" into tPath
            put "There is no stack named" into tExpect
      end switch
      put TestCall("open_stack", tPath) into tReply
      TestDiagnostic tCase & ":" && TestText(tReply)
      TestAssert tCase & ": refused, with the reason", TestIsError(tReply) and TestText(tReply) begins with "Nothing was opened:" and TestText(tReply) contains tExpect
      TestAssert tCase & ": with no question, and nothing changed", mcbTestAsked() is tAsked and TestShownNow() is tBefore
   end repeat
   -- (a call that names the stack as the other tools do, which the MCP
   -- server reads as path, is not asked about for nothing)
   put TestCall("open_stack", "{`stack`:`" & tFile & "`}") into tReply
   TestAssert "a call without a path asks nothing", TestIsError(tReply) and TestText(tReply) contains "Give the full path" and mcbTestAsked() is tAsked

   put TestCall("open_stack", "{`path`:`" & tFolder & "/Documents/Old Stack`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a HyperCard stack is for import_hypercard", TestIsError(tReply) and TestText(tReply) contains "HyperCard" and TestText(tReply) contains "import_hypercard" \
         and TestShownNow() is tBefore
   put TestCall("open_stack", "{`path`:`" & tFolder & "/Documents/notes.txt`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a file that is no stack", TestIsError(tReply) and TestText(tReply) begins with "Nothing was opened:" and TestShownNow() is tBefore
   -- A stack of that name is in memory already, from another file
   save tStack as (tFolder & "/Documents/" & kUserStack & ".livecode")
   lock messages
   put the long id of stack kUserStack into tStack
   set the name of tStack to (kUserStack & "2")
   unlock messages
   put TestShownNow() into tBefore
   put TestCall("open_stack", "{`path`:`" & tFile & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a name that is taken in memory", TestIsError(tReply) and TestText(tReply) contains (kUserStack & "2") and TestShownNow() is tBefore
   TestAssert "the user's stack is as it was", there is a button "Go" of card 1 of stack (kUserStack & "2")
   TestTakeAway kUserStack & "2"
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestOpenStackSaysWhatItCannotOpen

-- The Script Editor's part for close_stack: one window of it, whose
-- cUnapplied names the objects with changes not applied, and cTyped the one
-- whose changed script does not compile (which its own list leaves out)
private command TestStartEditorStandIn
   local tDefault
   create invisible stack "revMcbTestEditor"
   set the script of stack "revMcbTestEditor" to "command revSEGetModifiedObjects" & return & "return the cUnapplied of me" & return & "end revSEGetModifiedObjects"
   put the short name of the defaultStack into tDefault
   set the defaultStack to "revMcbTestEditor"
   create group "Script Tabs"
   set the script of group "Script Tabs" to "command listTabs" & return & "return the cTyped of the owner of the owner of me" & return & "end listTabs"
   create group "Editor"
   set the script of group "Editor" to "command getDirty pObject" & return & "return (pObject is the cTyped of the owner of the owner of me)" & return & "end getDirty"
   set the defaultStack to tDefault
   create invisible stack "mcbTestEditors"
   set the script of stack "mcbTestEditors" to "function revListScriptEditors" & return & \
         "return the long id of stack" && quote & "revMcbTestEditor" & quote & return & "end revListScriptEditors"
   set the _ideoverride of stack "revMcbTestEditor" to true
   set the _ideoverride of stack "mcbTestEditors" to true
   start using stack "mcbTestEditors"
end TestStartEditorStandIn

-- close_stack asks before it closes a stack of the user's. One that
-- open_stack brought in, and that is still just as its file has it, loses
-- nothing when it closes, so it closes with no question; whatever was
-- changed in it since, it is the user's.
on TestCloseStackClosesWhatOpenStackOpened
   global gMcbTestEdited
   local tReply, tFolder, tFile, tAsked, tDetails, tCase, tStack, tKept, tCard
   TestStart
   TestStartEditorStandIn
   put TestIDEFolders() into tFolder
   put TestFileWithMarks("mcbTestProject", tFolder & "/Documents", "mcbTestProjectLibrary") into tFile
   put url ("binfile:" & tFile) into tKept
   put "nothing edited" into gMcbTestEdited
   repeat for each item tCase in "as it was,scrolled away,resized,typed,edited,unapplied,being written,library,a substack as a library,in the back,in the front," & \
         "changed by Claude,no IDE,its handlers,in memory"
      dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
      if tCase is "in memory" then
         put TestCall("read_stack", "{`stack`:`" & tFile & "`}") into tReply
      end if
      put TestCall("open_stack", "{`path`:`" & tFile & "`,`run_handlers`:" & (tCase is "its handlers") & "}") into tReply
      TestAssert tCase & ": it is open", not TestIsError(tReply) and the mode of stack "mcbTestProject" is 1
      put the long id of stack "mcbTestProject" into tStack
      switch tCase
         case "scrolled away"
            -- (what the user looks at is no change of the stack)
            put the long id of card "Other" of tStack into tCard
            lock messages
            go tCard
            set the loc of tStack to "320,330"
            unlock messages
            break
         case "resized"
            lock messages
            set the width of tStack to the width of tStack + 40
            unlock messages
            break
         case "typed"
            put "what the user typed" into field "Notes" of card "Main" of tStack
            break
         case "edited"
            put "mcbTestProject" into gMcbTestEdited
            break
         case "unapplied"
            set the cUnapplied of stack "revMcbTestEditor" to the long id of button "Far" of card "Other" of tStack
            break
         case "being written"
            set the cTyped of stack "revMcbTestEditor" to the long id of button "Far" of card "Other" of tStack
            break
         case "library"
            start using tStack
            break
         case "a substack as a library"
            start using stack "mcbTestProjectLibrary"
            break
         case "in the back"
            insert the script of button "Far" of card "Other" of tStack into back
            break
         case "in the front"
            insert the script of button "Far" of card "Other" of tStack into front
            break
         case "changed by Claude"
            put TestCall("make_changes", "{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Added`}]}") into tReply
            TestAssert "a button is made in it", not TestIsError(tReply) and there is a button "Added" of card 1 of tStack
            break
         case "no IDE"
            put empty into gMcbTestEdited
      end switch
      dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
      put mcbTestAsked() into tAsked
      put the number of chars of mcbTestAskedDetails() into tDetails
      put empty into gMcbTestMarks
      put TestCall("close_stack", "{`stack`:`mcbTestProject`}") into tReply
      TestDiagnostic tCase & ":" && TestText(tReply)
      if tCase is among the items of "as it was,scrolled away" then
         TestAssert tCase & ": it closes with no question", not TestIsError(tReply) and mcbTestAsked() is tAsked and "mcbTestProject" is not among the lines of the mainStacks
         TestAssert tCase & ": and the answer says why, and where its file is", TestText(tReply) contains "which open_stack opened" and TestText(tReply) contains tFile
         TestAssert tCase & ": none of its handlers ran" && gMcbTestMarks, gMcbTestMarks is empty
      else
         TestAssert tCase & ": the user is asked, and a no keeps it", TestIsError(tReply) and TestAskedSince(tAsked) contains "Claude asks to close the stack" \
               and "mcbTestProject" is among the lines of the mainStacks
         TestAssert tCase & ": and is told of typing that is lost where there is some", \
               (char tDetails + 1 to -1 of mcbTestAskedDetails() contains "What you typed into its scripts and have not applied is lost.") is (tCase is among the items of "unapplied,being written")
      end if
      switch tCase
         case "library"
            stop using tStack
            break
         case "a substack as a library"
            stop using stack "mcbTestProjectLibrary"
            break
         case "in the back"
            remove the script of button "Far" of card "Other" of tStack from back
            break
         case "in the front"
            remove the script of button "Far" of card "Other" of tStack from front
      end switch
      put "nothing edited" into gMcbTestEdited
      set the cUnapplied of stack "revMcbTestEditor" to empty
      set the cTyped of stack "revMcbTestEditor" to empty
      TestTakeAway "mcbTestProject"
      TestAssert tCase & ": its file is as it was", url ("binfile:" & tFile) is tKept
   end repeat
   -- With asking off, what is typed there is still asked about, as other
   -- changes not saved are (the IDE does not count it as one)
   mcbSetUnasked true
   put TestCall("open_stack", "{`path`:`" & tFile & "`}") into tReply
   put the long id of stack "mcbTestProject" into tStack
   put "what the user typed" into field "Notes" of card "Main" of tStack
   set the cTyped of stack "revMcbTestEditor" to the long id of button "Far" of card "Other" of tStack
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put the number of chars of mcbTestAskedDetails() into tDetails
   put TestCall("close_stack", "{`stack`:`mcbTestProject`}") into tReply
   TestAssert "with asking off, a script that is being written is asked about", TestIsError(tReply) \
         and char tDetails + 1 to -1 of mcbTestAskedDetails() contains "have not applied is lost" and "mcbTestProject" is among the lines of the mainStacks
   set the cTyped of stack "revMcbTestEditor" to empty
   put mcbTestAsked() into tAsked
   put TestCall("close_stack", "{`stack`:`mcbTestProject`}") into tReply
   TestAssert "and without one, the stack is closed as any stack of the user's is", not TestIsError(tReply) and mcbTestAsked() is tAsked \
         and "mcbTestProject" is not among the lines of the mainStacks
   mcbSetUnasked false
   put empty into gMcbTestEdited
   stop using stack "mcbTestEditors"
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestCloseStackClosesWhatOpenStackOpened

-- The plugin asks the Script Editor which object's script it shows. The id
-- of one in a stack whose name has a call in it would make that call: such
-- an object is taken for none.
on TestTheScriptEditorsObjectCallsNothing
   global gMcbTestShown, gMcbTestCalled
   local tPlugin, tCase, tShown, tGo
   TestStart
   get TestUserStack()
   create button "Shown" in card 1 of stack kUserStack
   put the long id of button "Shown" of card 1 of stack kUserStack into tGo
   create invisible stack "revMcbTestEditor"
   set the script of stack "revMcbTestEditor" to "command revSEGetCurrentObject" & return & "global gMcbTestShown" & return & "return gMcbTestShown" & return & "end revSEGetCurrentObject" & return & \
         "command revSEGetModifiedObjects" & return & "global gMcbTestShown" & return & "return gMcbTestShown" & return & "end revSEGetModifiedObjects" & return & \
         "function revSEGetLastSelectedLine" & return & "return 3" & return & "end revSEGetLastSelectedLine"
   create invisible stack "mcbTestEditors"
   set the script of stack "mcbTestEditors" to "function revTopMostScriptEditor" & return & "return the long id of stack" && quote & "revMcbTestEditor" & quote & return & "end revTopMostScriptEditor" & return & \
         "function revIDEStackOfObject pObject" & return & "return the short name of the owner of the owner of pObject" & return & "end revIDEStackOfObject" & return & \
         "function mcbTestCall" & return & "global gMcbTestCalled" & return & "add 1 to gMcbTestCalled" & return & "return" && quote & kUserStack & quote & return & "end mcbTestCall"
   start using stack "mcbTestEditors"
   put TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.mcpbridge/mcpbridge.livecodescript" into tPlugin

   put 0 into gMcbTestCalled
   put tGo into gMcbTestShown
   dispatch function "mcbEditorStack" to stack tPlugin
   TestAssert "the stack of the script that is shown" && the result, the result is kUserStack
   dispatch function "mcbEditorContext" to stack tPlugin
   put the result into tShown
   TestAssert "and its object, line and state", tShown["object"] is tGo and tShown["line"] is 3 and tShown["unapplied"] is true

   repeat for each line tCase in "button id 1003 of stack `a` of stack the value of `mcbTestCall()`" & return & "stack the value of `mcbTestCall()`"
      put tCase into gMcbTestShown
      replace "`" with quote in gMcbTestShown
      dispatch function "mcbEditorStack" to stack tPlugin
      TestAssert "none for" && tCase, the result is empty
      dispatch function "mcbEditorContext" to stack tPlugin
      TestAssert "and no context", the result is empty
   end repeat
   TestAssert "nothing was called" && gMcbTestCalled, gMcbTestCalled is 0
   stop using stack "mcbTestEditors"
   delete stack "mcbTestEditors"
   delete stack "revMcbTestEditor"
end TestTheScriptEditorsObjectCallsNothing

-- What is shown in a question may be somebody else's words: a character
-- that turns the letters around, or begins a new line without being seen,
-- is shown as one that is
on TestAQuestionShowsWhatCannotBeSeen
   local tReply, tCode, tMark, tTurn
   TestStart
   put numToCodepoint(8238) into tTurn
   put numToCodepoint(65533) into tMark
   put "put 1 into tOne -- " & tTurn & "abc" & numToCodepoint(8232) & "def" into tCode
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false
   put TestCall("run_code", "{`code`:`" & tCode & "`}") into tReply
   TestDiagnostic mcbTestAskedDetails()
   TestAssert "the user is asked", TestIsError(tReply) and mcbTestAsked() is not empty
   TestAssert "and sees where they are", mcbTestAskedDetails() contains ("-- " & tMark & "abc" & tMark & "def")
   TestAssert "none of them is left", not (mcbTestAskedDetails() contains tTurn) and not (mcbTestAskedDetails() contains numToCodepoint(8232))
end TestAQuestionShowsWhatCannotBeSeen

-- show_in_ide shows the user a stack, a card and controls with no question
-- and none of the stack's handlers run, also with Read Only on. A wrong id
-- moves nothing, and it opens no file.
on TestShowInIDEShowsAndAsksNothing
   local tReply, tFolder, tFile, tOther, tStack, tCard, tFar, tGo, tNotes, tBefore, tCase, tInput, tExpect, tText
   TestStart
   put TestIDEFolders() into tFolder
   put TestFileWithMarks("mcbTestProject", tFolder & "/Documents") into tFile
   put TestFileWithMarks("mcbTestClosed", tFolder & "/Documents") into tOther
   xtaBuildAllowStackFile tFile
   put TestCall("open_stack", "{`path`:`" & tFile & "`}") into tReply
   put the long id of stack "mcbTestProject" into tStack
   put the long id of card "Other" of tStack into tCard
   put the short id of button "Far" of tCard into tFar
   put the short id of button "Go" of card "Main" of tStack into tGo
   put the short id of field "Notes" of card "Main" of tStack into tNotes
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with false

   put TestCall("show_in_ide", "{`stack`:`mcbTestProject`,`card`:" & the short id of tCard & "}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "the card is shown", not TestIsError(tReply) and the short name of this card of tStack is "Other"
   TestAssert "with none of its handlers run, and the answer says so" && gMcbTestMarks, gMcbTestMarks is empty and TestText(tReply) contains "with messages locked"

   -- The ids as a list of numbers, a list of text, and one text; the stack
   -- the user works on when none is named
   mcbSetReadOnly true
   repeat for each item tCase in "numbers,texts,one text"
      select empty
      switch tCase
         case "numbers"
            put "{`select`:[" & tGo & "," & tNotes & "]}" into tInput
            break
         case "texts"
            put "{`select`:[`" & tGo & "`,`" & tNotes & "`]}" into tInput
            break
         default
            put "{`select`:`" & tGo & ", " & tNotes & "`}" into tInput
      end switch
      put TestCall("show_in_ide", tInput) into tReply
      TestDiagnostic tCase & ":" && TestText(tReply)
      put the selectedObjects into tText
      TestAssert "ids as" && tCase & ", with Read Only on: they are selected, on their card", not TestIsError(tReply) and the number of lines of tText is 2 \
            and the short name of this card of tStack is "Main"
   end repeat
   mcbSetReadOnly false
   TestAssert "none of its handlers ran for that either" && gMcbTestMarks, gMcbTestMarks is empty

   -- What is wrong moves nothing, though the rest of the call is right
   put TestShownNow() into tBefore
   repeat for each item tCase in "card 0,no such card,not an id,nothing,two cards,line,not in memory,no such stack"
      switch tCase
         case "card 0"
            put "{`card`:0,`select`:[" & tGo & "]}" into tInput
            put "a whole number from 1" into tExpect
            break
         case "no such card"
            put "{`card`:999999}" into tInput
            put "999999" into tExpect
            break
         case "not an id"
            put "{`card`:" & the short id of tCard & ",`select`:[`Far`]}" into tInput
            put "a whole number from 1" into tExpect
            break
         case "nothing"
            put "{`card`:" & the short id of tCard & ",`select`:[" & tFar & ",null]}" into tInput
            put "a whole number from 1" into tExpect
            break
         case "two cards"
            put "{`select`:[" & tFar & "," & tGo & "]}" into tInput
            put "is on" into tExpect
            break
         case "line"
            put "{`card`:" & the short id of tCard & ",`line`:2}" into tInput
            put "script_of" into tExpect
            break
         case "not in memory"
            put "{`stack`:`" & tOther & "`}" into tInput
            put "open_stack" into tExpect
            break
         case "no such stack"
            put "{`stack`:`No Such Stack`}" into tInput
            put "There is no stack named" into tExpect
      end switch
      put TestCall("show_in_ide", tInput) into tReply
      TestDiagnostic tCase & ":" && TestText(tReply)
      TestAssert tCase & ": refused, with the reason", TestIsError(tReply) and TestText(tReply) begins with "Nothing was shown:" and TestText(tReply) contains tExpect
      TestAssert tCase & ": and nothing moved", TestShownNow() is tBefore
   end repeat
   TestAssert "nobody was asked anything", mcbTestAsked() is empty
   TestTakeAway "mcbTestProject"
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestShowInIDEShowsAndAsksNothing

--------------------------------------------------------------------------------
-- Names that do not read back (the core's xtaIsPlainId)

global gMcbTestCalled

-- In the main stack pStack (a long id), a substack for each line of
-- pNames, with a button "In It" whose script holds "oddWord"
private command TestAddSubstacks pStack, pNames
   local tName, tMain
   put the short name of pStack into tMain
   repeat for each line tName in pNames
      create invisible stack "mcbTestSub"
      create button "In It" in card 1 of stack "mcbTestSub"
      set the script of button "In It" of card 1 of stack "mcbTestSub" to "on mouseUp" & return & "   get " & quote & "oddWord" & quote & return & "end mouseUp"
      set the mainStack of stack "mcbTestSub" to tMain
      set the name of stack "mcbTestSub" of stack tMain to tName
   end repeat
end TestAddSubstacks

-- The engine takes a stack's name in a long id to end at the first
-- quotation mark and reads on, so a substack can have a name that calls a
-- function wherever its long id is used. Up to 0.2.10 read_stack,
-- search_scripts, make_changes and run_code made that call; and a name
-- that only has quotation marks, or is a number, kept some of them from
-- doing anything with the stack.
on TestNoToolRunsWhatASubstacksNameHolds
   local tStack, tReply, tText, tCalls, tBig, tName, tJson, tCase, tInput, tAsked, tId, tGo, tError
   TestStart
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   create invisible stack "mcbTestCalled"
   set the script of stack "mcbTestCalled" to "function mcbTestCall" & return & "global gMcbTestCalled" & return & "add 1 to gMcbTestCalled" & return & \
         "return " & quote & kUserStack & quote & return & "end mcbTestCall"
   set the _ideoverride of stack "mcbTestCalled" to true
   start using stack "mcbTestCalled"
   put "a` of stack the value of `mcbTestCall()" into tCalls
   replace "`" with quote in tCalls
   put "The" && quote & "Big" & quote && "One" into tBig
   put TestUserStack() into tStack
   put the short id of button "Go" of tStack into tGo
   TestAddSubstacks tStack, tCalls & return & tBig & return & "2024" & return & "Plain One"
   put the long id of stack tCalls of tStack into tId
   put 0 into gMcbTestCalled
   try
      get there is a tId
   catch tError
   end try
   TestAssert "(its long id does make the call)", gMcbTestCalled > 0
   put 0 into gMcbTestCalled

   repeat for each line tCase in "list_stacks" & return & "ide_context" & return & \
         "read_stack {}" & return & "read_stack {`details`:true}" & return & "read_stack {`stack`:`Plain One`,`details`:true}" & return & \
         "read_script {}" & return & "search_scripts {`text`:`oddWord`}" & return & "search_scripts {`stack`:`" & kUserStack & "`,`text`:`oddWord`}" & return & \
         "make_changes {`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Added`}]}" & return & \
         "edit_script {`id`:" & tGo & ",`handler`:`mouseUp`,`code`:`on mouseUp\n   beep\nend mouseUp`}" & return & \
         "run_code {`where`:`stack`,`code`:`set the cRan of this stack to 1`}" & return & \
         "run_code {`code`:`get the cRan of stack \`" & kUserStack & "\``}" & return & \
         "list_changes" & return & "look_at_card {}" & return & "debug_state" & return & "undo_changes" & return & "undo_changes"
      put word 1 of tCase into tName
      put word 2 to -1 of tCase into tInput
      put TestCall(tName, tInput) into tReply
      put TestText(tReply) into tText
      TestDiagnostic tCase & ":" && tText
      TestAssert tCase & ": does its work", not TestIsError(tReply)
      TestAssert tCase & ": and calls nothing", gMcbTestCalled is 0
      put 0 into gMcbTestCalled
      switch tName
         case "list_stacks"
            TestAssert "the ones not reached are named, with the reason", tText contains ("(Not reached by these tools:" && quote & tCalls & quote & "," && \
                  quote & tBig & quote & "," && quote & "2024" & quote & ". A substack's name must not be a number")
            break
         case "read_stack"
            if tInput is "{}" then
               TestAssert "the outline has the others, and names those", tText contains ("Substack" && quote & "Plain One" & quote) \
                     and tText contains "(Not reached by these tools:" and not (tText contains ("Substack" && quote & "2024"))
            end if
            break
         case "search_scripts"
            TestAssert "the text is found where it can be looked for", tText contains "Found in 1 lines" and tText contains ("of stack" && quote & "Plain One" & quote) \
                  and tText contains "(Not reached by these tools:"
            break
         case "make_changes"
            TestAssert "the button is there", there is a button "Added" of tStack
            break
         case "run_code"
            TestAssert "the run was one", the cRan of tStack is 1
            if not (tInput contains "where") then
               TestAssert "whether the stack was changed is not claimed", tText contains ("(It may have changed nothing in" && quote & kUserStack & quote)
            end if
            break
         case "look_at_card"
            TestAssert "with a picture", xtaJsonText(xtaJsonMember(tReply, "image")) is not empty
      end switch
   end repeat

   -- Named, each is refused with the reason, and nothing is asked
   put mcbTestAsked() into tAsked
   repeat for each line tName in tCalls & return & tBig & return & "2024"
      put tName into tJson
      replace quote with "\`" in tJson
      repeat for each line tCase in "read_stack {`stack`:`NAME`}" & return & "read_stack {`stack`:`NAME of " & kUserStack & "`}" & return & \
            "read_script {`stack`:`NAME`}" & return & "search_scripts {`stack`:`NAME`,`text`:`oddWord`}" & return & \
            "look_at_card {`stack`:`NAME`}" & return & "make_changes {`stack`:`NAME`,`changes`:[{`action`:`create`,`kind`:`button`}]}" & return & \
            "run_code {`where`:`stack`,`stack`:`NAME`,`code`:`beep`}" & return & "save_stack {`stack`:`NAME`}" & return & \
            "close_stack {`stack`:`NAME`}" & return & "show_in_ide {`stack`:`NAME`}" & return & "open_stack {`path`:`NAME`}"
         put word 2 to -1 of tCase into tInput
         replace "NAME" with tJson in tInput
         put TestCall(word 1 of tCase, tInput) into tReply
         put TestText(tReply) into tText
         TestDiagnostic tName & "," && tCase & ":" && tText
         TestAssert "for" && tName & "," && tCase & ": refused with the reason", TestIsError(tReply) and (tText contains "has a quotation mark or a line break in its name" \
               or tText contains "a number, for the id of a stack" or tText contains "The engine cannot find the stack")
         TestAssert "for" && tName & "," && tCase & ": and calls nothing", gMcbTestCalled is 0
         put 0 into gMcbTestCalled
      end repeat
   end repeat
   TestAssert "nobody was asked about any of them", mcbTestAsked() is tAsked

   -- Taken back to before a run, the stack has them all, and closed it is
   -- closed with them
   put TestCall("run_code", "{`where`:`stack`,`code`:`delete button \`Go\` of this card`}") into tReply
   TestAssert "a run took a button away", there is not a button "Go" of tStack
   put TestCall("undo_changes") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "undone", there is a button "Go" of tStack and the number of lines of the substacks of tStack is 4 and gMcbTestCalled is 0
   put TestCall("close_stack", "{`stack`:`" & kUserStack & "`}") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "closed", not TestIsError(tReply) and there is not a stack kUserStack and gMcbTestCalled is 0
end TestNoToolRunsWhatASubstacksNameHolds

-- One such substack in front of the user, or a stack never saved whose own
-- name is such a one
on TestAStackInFrontWhoseNameWouldRun
   local tStack, tReply, tText, tCalls, tTool
   TestStart
   dispatch "mcbTestSetAnswer" to stack "mcbTestIDE" with true
   create invisible stack "mcbTestCalled"
   set the script of stack "mcbTestCalled" to "function mcbTestCall" & return & "global gMcbTestCalled" & return & "add 1 to gMcbTestCalled" & return & \
         "return " & quote & kUserStack & quote & return & "end mcbTestCall"
   set the _ideoverride of stack "mcbTestCalled" to true
   start using stack "mcbTestCalled"
   put "a` of stack the value of `mcbTestCall()" into tCalls
   replace "`" with quote in tCalls
   put TestUserStack() into tStack
   TestAddSubstacks tStack, tCalls
   go stack tCalls of stack kUserStack
   show stack tCalls of tStack
   put 0 into gMcbTestCalled
   put TestCall("read_stack") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "a substack in front: its main stack is worked on", not TestIsError(tReply) and TestText(tReply) begins with ("Stack" && quote & kUserStack & quote)
   TestAssert "and nothing is called", gMcbTestCalled is 0
   put TestCall("ide_context") into tReply
   TestDiagnostic TestText(tReply)
   TestAssert "ide_context says the same", TestText(tReply) begins with ("The user is working on the stack" && quote & kUserStack & quote) and gMcbTestCalled is 0
   lock messages
   delete stack kUserStack
   unlock messages

   create stack "mcbTestSub"
   set the name of stack "mcbTestSub" to tCalls
   go stack tCalls
   put 0 into gMcbTestCalled
   repeat for each word tTool in "list_stacks read_stack ide_context"
      put TestCall(tTool) into tReply
      put TestText(tReply) into tText
      TestDiagnostic tTool & ":" && tText
      TestAssert "a main stack of such a name," && tTool & ": nothing is called", gMcbTestCalled is 0
      put 0 into gMcbTestCalled
      if tTool is "list_stacks" then
         TestAssert "it is listed, with why it is not used", tText contains ("- stack" && quote & tCalls & quote & ", which these tools do not work with")
      end if
   end repeat
   lock messages
   delete stack tCalls
   unlock messages
end TestAStackInFrontWhoseNameWouldRun
