script "TestXTalkAssistantBuild"
-- OXT-Beyond: tests of what the xTalk Assistant does to a user's stack
-- once the user says yes
-- (ide/Extensions/org.openxtalk.plugin.xtalkassistant/xtalkassistant-build.livecodescript),
-- loaded with the core as the plugin loads them, with a stand-in for the
-- IDE handlers it tells: that a batch of changes is checked before anyone
-- is asked (an unknown property, a value the engine refuses, a script that
-- does not compile or is not made of handlers each go back to the model),
-- that it is made whole or not at all, that Undo puts the stack back
-- exactly as it was (the plan's gate 2: the stack as text is the same
-- before and after), that Undo says when the user changed what it would
-- take back, that a checkpoint brings a stack back, that code runs in a
-- sandbox or on the stack with what it returned, put and threw, and that
-- turning the assistant off leaves nothing behind. The debugger's paused
-- state needs the IDE's debugger; here it is only seen not paused.

constant kBuild = "org.openxtalk.plugin.xtalkassistant-build"
constant kHoldStack = "revXTalkAssistantJournal"
constant kStandInStack = "revXTalkAssistantStandIn"
constant kSandboxStack = "revXTalkAssistantSandbox"
constant kUserStack = "xtaTestUserStack"
-- A GIF of two frames of 2 by 2 pixels, red then blue
constant kTwoFrames = "R0lGODlhAgACAJEAAP8AAAAA/wAAAP///yH/C05FVFNDQVBFMi4wAwEAAAAh+QQACgAAACwAAAAAAgACAAACAwQABQAh+QQACgAAACwAAAAAAgACAAACA0wSBQA7"

on TestSetup
   local tFolder, tStub
   put TestGetIDERepositoryPath() & "/Extensions/org.openxtalk.plugin.xtalkassistant" into tFolder
   start using stack (tFolder & "/xtalkassistant-core.livecodescript")
   start using stack (tFolder & "/xtalkassistant-build.livecodescript")
   -- The IDE's handlers the library calls, recording what they were told
   put "local sTold, sEdited" & return & \
         "on ideMessageSend pMessage, pTarget" & return & "put pMessage && pTarget & return after sTold" & return & \
         "end ideMessageSend" & return & \
         "on ideMessageSendWithParameters pMessage, pObjects, pParams" & return & \
         "put pMessage && pParams[1] & slash & pParams[2] & slash & pParams[3] & return after sTold" & return & \
         "end ideMessageSendWithParameters" & return & \
         "on xtaTestForget" & return & "put empty into sTold" & return & "end xtaTestForget" & return & \
         "on revIDESetEdited pStack" & return & "put pStack & return after sEdited" & return & "end revIDESetEdited" & return & \
         "function xtaTestTold" & return & "return sTold" & return & "end xtaTestTold" & return & \
         "function xtaTestEdited" & return & "return sEdited" & return & "end xtaTestEdited" & return into tStub
   create invisible stack "xtaTestIDE"
   set the script of stack "xtaTestIDE" to tStub
   start using stack "xtaTestIDE"
end TestSetup

--------------------------------------------------------------------------------
-- Checking a batch

on TestPlanRefusesMistakes
   local tStack, tDump, tPlan
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump

   put TestPlan("{`changes`:[]}", tStack) into tPlan
   TestAssert "no changes", tPlan["ok"] is false and tPlan["problems"] contains "one change at least"

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`gizmo`}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "an unknown kind, with the kinds", tPlan["ok"] is false and tPlan["problems"] contains "there is no kind" \
         and tPlan["problems"] contains "checkbox"

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`properties`:{`lable`:`Go`}}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a misspelt property", tPlan["ok"] is false and tPlan["problems"] contains "no property named" \
         and tPlan["problems"] contains "lable"

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`field`,`properties`:{`textSize`:`big`}}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a value the engine refuses, found on a stand-in", tPlan["ok"] is false and tPlan["problems"] contains "textSize" \
         and tPlan["problems"] contains "failed"

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`properties`:{`id`:5000}}]}", tStack) into tPlan
   TestAssert "a property the assistant does not set", tPlan["ok"] is false and tPlan["problems"] contains "not one the assistant sets"

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`script`:`on mouseUp\n  if then\nend mouseUp`}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a script that does not compile", tPlan["ok"] is false and tPlan["problems"] contains "does not compile"

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`script`:`put 1 into x`}]}", tStack) into tPlan
   TestAssert "a script of statements alone", tPlan["ok"] is false and tPlan["problems"] contains "made of handlers"

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`ref`:`a`},{`action`:`create`,`kind`:`field`,`ref`:`a`}]}", tStack) into tPlan
   TestAssert "a ref given twice", tPlan["ok"] is false and tPlan["problems"] contains "given twice"

   put TestPlan("{`changes`:[{`action`:`set`,`object`:99999,`properties`:{`label`:`x`}}]}", tStack) into tPlan
   TestAssert "an object that is not there", tPlan["ok"] is false and tPlan["problems"] contains "no card or control with the id"

   put TestPlan("{`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`name`:`Other`}}]}", tStack) into tPlan
   TestAssert "a stack is not renamed", tPlan["ok"] is false and tPlan["problems"] contains "does not rename a stack"

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`custom_properties`:{`textSize`:3}}]}", tStack) into tPlan
   TestAssert "a custom property named as the engine's", tPlan["ok"] is false and tPlan["problems"] contains "is a property of the engine's"

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`group`:`nogroup`}]}", tStack) into tPlan
   TestAssert "a group that is not there", tPlan["ok"] is false and tPlan["problems"] contains "there is no group"

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`},{`action`:`create`,`kind`:`stack`,`name`:`New`}]}", tStack) into tPlan
   TestAssert "a new stack only as the first change", tPlan["ok"] is false and tPlan["problems"] contains "first change"

   put TestPlan("{`stack`:`revXTalkAssistantJournalNot`,`changes`:[{`action`:`create`,`kind`:`button`}]}", tStack) into tPlan
   TestAssert "a stack that is not open", tPlan["ok"] is false and tPlan["problems"] contains "no stack named"

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`rect`:[10,10,5,5]}]}", tStack) into tPlan
   TestAssert "a rect the wrong way round", tPlan["ok"] is false and tPlan["problems"] contains "four whole numbers"

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`widget`,`widget_kind`:`com.example.nothing`}]}", tStack) into tPlan
   TestAssert "a widget kind that is not installed", tPlan["ok"] is false and tPlan["problems"] contains "is not installed"

   TestAssert "the stand-in stack is gone", there is not a stack kStandInStack
   TestAssert "nothing changed in the user's stack", xtaStackDump(tStack) is tDump
end TestPlanRefusesMistakes

-- An error inside a plan reaches the caller, which says so. (Where a throw
-- inside a catch is lost, as in LiveCode 9.6.3 and HyperXTalk, the plan
-- came back empty and nothing said why.)
on TestAnErrorInAPlanReachesTheCaller
   local tStack, tBatch, tPlan, tError
   put TestUserStack() into tStack
   put "{`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`width`:420}}]}" into tBatch
   try
      put TestPlan(tBatch, the long id of button 1 of card 1 of tStack) into tPlan
   catch tError
   end try
   TestDiagnostic tError
   TestAssert "a plan on what is no stack fails out loud", tError is not empty and tPlan is empty
   put TestPlan(tBatch, tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "and the next plan is made", tPlan["ok"] is true
end TestAnErrorInAPlanReachesTheCaller

-- A batch whose scripts are only compiled (xtaBuildPlan's third
-- parameter, for a script from a file of the user's): what the engine
-- takes is taken, and the batch after it is checked as before
on TestPlanCompileOnly
   local tStack, tBatch, tPlan, tApplied
   put TestUserStack() into tStack
   put "{`changes`:[{`action`:`set`,`object`:`stack`,`script`:`put 1 into gLoose\non a\n   put sTotal + 1 into tSum\nend a`}]}" into tBatch
   put TestPlan(tBatch, tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "as code the model wrote, it is refused", tPlan["ok"] is false and tPlan["problems"] contains "does not compile"
   put xtaBuildPlan(xtaJsonParse(TestJson(tBatch)), tStack, true) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "as a script the engine takes, it is planned", tPlan["ok"] is true
   put xtaBuildApply(tPlan) into tApplied
   TestAssert "and set", tApplied["ok"] is true and the script of tStack contains "put sTotal + 1 into tSum"
   put xtaBuildPlan(xtaJsonParse(TestJson("{`changes`:[{`action`:`set`,`object`:`stack`,`script`:`on a\n   put 1 +\nend a`}]}")), tStack, true) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "what the engine refuses is refused, with its line", tPlan["ok"] is false and tPlan["problems"] contains "does not compile" \
         and tPlan["problems"] contains "line 2"
   put xtaBuildPlan(xtaJsonParse(TestJson("{`changes`:[{`action`:`set`,`object`:`stack`,`script`:`just words`}]}")), tStack, true) into tPlan
   TestAssert "lines outside a handler, which the engine skips, are let through", tPlan["ok"] is true
   put TestPlan(tBatch, tStack) into tPlan
   TestAssert "the next batch is checked as code the model wrote again", tPlan["ok"] is false
   put TestPlan("{`changes`:[{`action`:`set`,`object`:`stack`,`script`:`just words`}]}", tStack) into tPlan
   TestAssert "and its lines outside a handler refused", tPlan["ok"] is false and tPlan["problems"] contains "made of handlers"
end TestPlanCompileOnly

-- 0 is no object's id, and neither is a number past the largest one, but
-- the engine takes card id 0 for the current card and control id 0 for the
-- first control (4294967296 is 0 to it, and 4294968298 is 1002): a delete
-- of the object 0 deleted the current card, which nobody had named
on TestAnIdThatIsNoneNamesNoObject
   local tStack, tDump, tPlan, tId, tCard
   put TestUserStack() into tStack
   put the short id of card 1 of tStack into tCard
   put xtaStackDump(tStack) into tDump
   TestAssert "the engine has a card 0", there is a card id 0 of tStack and there is a control id 0 of tStack
   repeat for each item tId in ("0,-1,4294967296," & tCard + 4294967296)
      put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & tId & "}]}", tStack) into tPlan
      TestAssert "no delete of" && tId, tPlan["ok"] is false and tPlan["problems"] contains ("has no card or control with the id" && quote & tId & quote)
      put TestPlan("{`changes`:[{`action`:`set`,`object`:" & tId & ",`script`:`on mouseUp\nend mouseUp`}]}", tStack) into tPlan
      TestAssert "no script for" && tId, tPlan["ok"] is false and tPlan["problems"] contains ("has no card or control with the id" && quote & tId & quote)
      put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`card`:" & tId & "}]}", tStack) into tPlan
      TestAssert "no button on the card" && tId, tPlan["ok"] is false and tPlan["problems"] contains ("there is no card" && quote & tId & quote)
      put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`group`:" & tId & "}]}", tStack) into tPlan
      TestAssert "none in the group" && tId, tPlan["ok"] is false and tPlan["problems"] contains ("there is no group" && quote & tId & quote)
      put TestRunPlan("{`code`:`beep`,`where`:`stack`,`target`:" & tId & "}", tStack) into tPlan
      TestAssert "no run as" && tId, tPlan["ok"] is false and tPlan["problems"] contains ("no card or control with the id" && quote & tId & quote)
   end repeat
   -- An id that is one is as before, as digits too
   put TestPlan("{`changes`:[{`action`:`set`,`object`:`" & tCard & "`,`script`:`on mouseUp\nend mouseUp`}]}", tStack) into tPlan
   TestAssert "a card's own id", tPlan["ok"] is true
   put TestRunPlan("{`code`:`beep`,`where`:`stack`,`target`:" & tCard & "}", tStack) into tPlan
   TestAssert "a run as that card", tPlan["ok"] is true and tPlan["target"] is the long id of card 1 of tStack
   TestAssertSameDump "nothing was changed", tDump, xtaStackDump(tStack)
end TestAnIdThatIsNoneNamesNoObject

on TestPlanRefusesWhatUndoCannotPutBack
   local tStack, tPlan, tGroup
   put TestUserStack() into tStack
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:`stack`}]}", tStack) into tPlan
   TestAssert "a stack is not deleted", tPlan["ok"] is false and tPlan["problems"] contains "does not delete stacks"
   -- A group on two cards
   put the long id of group "Box" of card 1 of tStack into tGroup
   set the sharedBehavior of tGroup to true
   lock messages
   place tGroup onto card 2 of tStack
   unlock messages
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of tGroup & "}]}", tStack) into tPlan
   TestAssert "a group shown on two cards is not deleted", tPlan["ok"] is false and tPlan["problems"] contains "cards"
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of card 2 of tStack & "}]}", tStack) into tPlan
   TestAssert "a card that shows a shared group is not deleted", tPlan["ok"] is false and tPlan["problems"] contains "other cards show too"
   -- The last card
   put TestNewStack("xtaTestOneCard") into tStack
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of card 1 of tStack & "}]}", tStack) into tPlan
   TestAssert "the last card is not deleted", tPlan["ok"] is false and tPlan["problems"] contains "one card at least"
end TestPlanRefusesWhatUndoCannotPutBack

on TestPlanSaysWhatItWillDo
   local tStack, tPlan
   put TestUserStack() into tStack
   put TestPlan("{`changes`:[" & \
         "{`action`:`create`,`kind`:`check box`,`name`:`Agree`,`properties`:{`label`:`I agree`,`hilite`:true}}," & \
         "{`action`:`create`,`kind`:`card`,`name`:`Third`,`ref`:`c3`}," & \
         "{`action`:`create`,`kind`:`text area`,`name`:`Log`,`card`:`c3`,`rect`:[10,10,210,110],`custom_properties`:{`cMax`:5}}," & \
         "{`action`:`set`,`object`:" & the id of button "Go" of card 1 of tStack & ",`script`:`on mouseUp\n  answer 1\nend mouseUp`}" & \
         "]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestDiagnostic tPlan["lines"]
   TestAssert "the batch is checked", tPlan["ok"] is true and tPlan["problems"] is empty
   TestAssert "four lines", the number of lines of tPlan["lines"] is 4
   TestAssert "a kind named as the palette names it", line 1 of tPlan["lines"] contains "checkbox" and line 1 of tPlan["lines"] contains "Agree" \
         and line 1 of tPlan["lines"] contains "label, hilite"
   TestAssert "a new card", line 2 of tPlan["lines"] contains "card" and line 2 of tPlan["lines"] contains "Third"
   TestAssert "a control on the new card", line 3 of tPlan["lines"] contains "new card" and line 3 of tPlan["lines"] contains "cMax"
   TestAssert "a script set", line 4 of tPlan["lines"] contains "Go" and line 4 of tPlan["lines"] contains "a script of 3 lines"
   TestAssert "the stack named", tPlan["name"] is kUserStack
end TestPlanSaysWhatItWillDo

--------------------------------------------------------------------------------
-- Applying and undoing

on TestApplyAndUndoCreates
   local tStack, tDump, tPlan, tApplied, tUndone, tCard, tButton, tGroup, tMade, tSince, tWhy
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   put TestPlan("{`changes`:[" & \
         "{`action`:`create`,`kind`:`button`,`name`:`Save`,`rect`:[20,200,120,223],`script`:`on mouseUp\n  beep\nend mouseUp`}," & \
         "{`action`:`create`,`kind`:`group`,`name`:`Panel`,`ref`:`panel`}," & \
         "{`action`:`create`,`kind`:`label`,`name`:`Title`,`group`:`panel`,`properties`:{`text`:`Hello`,`textSize`:18}}," & \
         "{`action`:`create`,`kind`:`card`,`name`:`Third`,`ref`:`c3`}," & \
         "{`action`:`create`,`kind`:`list field`,`name`:`Items`,`card`:`c3`,`properties`:{`text`:[[`a`],[`b`]]}}," & \
         "{`action`:`set`,`object`:`stack`,`properties`:{`title`:`My Notes`},`custom_properties`:{`cVersion`:2}}" & \
         "]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "the batch is checked", tPlan["ok"] is true
   put xtaBuildApply(tPlan) into tApplied
   TestDiagnostic tApplied["error"]
   TestDiagnostic tApplied["text"]
   TestAssert "applied", tApplied["ok"] is true and tApplied["entry"] is 1
   TestAssert "the summary", tApplied["summary"] is ("Applied 6 changes to the stack" && quote & kUserStack & quote)
   TestAssert "the model is told the ids", tApplied["text"] contains "(id"
   put xtaStackDump(tStack) into tMade

   put the long id of button "Save" of card 1 of tStack into tButton
   TestAssert "the button is made where it was asked", the rect of tButton is "20,200,120,223"
   TestAssert "with its script", the script of tButton contains "beep"
   put the long id of group "Panel" of card 1 of tStack into tGroup
   TestAssert "the label is in the group", there is a field "Title" of tGroup
   TestAssert "the label has the kind's properties", the lockText of field "Title" of tGroup and not the showBorder of field "Title" of tGroup
   TestAssert "and its own", field "Title" of tGroup is "Hello" and the textSize of field "Title" of tGroup is 18
   TestAssert "the new card", there is a card "Third" of tStack
   put the long id of card "Third" of tStack into tCard
   TestAssert "the list on the new card", field "Items" of tCard is ("a" & return & "b")
   TestAssert "the list is a list", the listBehavior of field "Items" of tCard
   TestAssert "the stack's title", the title of tStack is "My Notes" and the cVersion of tStack is 2
   TestAssert "the user is shown the new card", the long id of this card of tStack is tCard
   TestAssert "the IDE is told of the new controls", xtaTestTold() contains "ideNewControl" and xtaTestTold() contains "ideNewCard"
   TestAssert "the stack is marked as edited", kUserStack is among the lines of xtaTestEdited()

   -- The user did nothing since, so Undo does not ask: the new card was
   -- opened before the batch's prints were taken (the engine settles some
   -- of what is on a card when it first opens it). If it asks, the label
   -- says about what, and what changed in the stack since the batch.
   put TestDumpDifference(tMade, xtaStackDump(tStack)) into tSince
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   put tUndone["error"] & return & tUndone["changed"] into tWhy
   if tSince is not empty then
      put return & "since the batch," && line 1 to 3 of tSince after tWhy
   end if
   TestAssert "undone" & TestWhy(tWhy), tUndone["ok"] is true and tUndone["undone"] contains 1
   TestAssertSameDump "the stack is as it was (gate 2)", tDump, xtaStackDump(tStack)
   TestAssert "the IDE is told they are gone", xtaTestTold() contains "ideControlDeleted" and xtaTestTold() contains "ideCardDeleted"
   put xtaBuildUndo(1, false) into tUndone
   TestAssert "undone only once", tUndone["ok"] is false and tUndone["error"] contains "undone already"
end TestApplyAndUndoCreates

-- The IDE hears of a new name from nameChanged, which a locked change does
-- not send: its Project Browser went on showing the old name of what a
-- batch renamed, though the new objects of the same batch had their rows
on TestTheIDEIsToldOfANewName
   local tStack, tButton, tCard, tApplied, tUndone
   put TestUserStack() into tStack
   put the long id of button "Go" of card "Main" of tStack into tButton
   put the long id of card "Other" of tStack into tCard
   xtaTestForget
   -- (the button's name comes in a later change than the first to it, and
   -- the field gets the name it has)
   put xtaBuildApply(TestPlan("{`changes`:[" & \
         "{`action`:`set`,`object`:" & the id of tButton & ",`properties`:{`label`:`Press`}}," & \
         "{`action`:`set`,`object`:" & the id of tButton & ",`properties`:{`name`:`Send it`}}," & \
         "{`action`:`set`,`object`:" & the id of tCard & ",`properties`:{`name`:``}}," & \
         "{`action`:`set`,`object`:" & the id of field "Notes" of card "Main" of tStack & ",`properties`:{`name`:`Notes`,`textSize`:20}}" & \
         "]}", tStack)) into tApplied
   TestAssert "applied" & TestWhy(tApplied["error"]), tApplied["ok"] is true
   TestAssert "the old name, the new one and the object" & TestWhy(xtaTestTold()), \
         xtaTestTold() is ("ideNameChanged Go/Send it/" & tButton & return & "ideNameChanged Other//" & tCard & return)
   xtaTestForget
   put xtaBuildUndo(1, false) into tUndone
   TestAssert "undone" & TestWhy(tUndone["error"]), tUndone["ok"] is true and the short name of tButton is "Go" and the short name of tCard is "Other"
   TestAssert "and back" & TestWhy(xtaTestTold()), \
         xtaTestTold() is ("ideNameChanged Send it/Go/" & tButton & return & "ideNameChanged /Other/" & tCard & return)
end TestTheIDEIsToldOfANewName

-- The Message Box and the menus follow the stack in front, which the IDE's
-- own handlers of newStack and deleteStack tell them of: after Undo the
-- Message Box named the stack that was gone
on TestTheIDEIsToldOfTheStackInFront
   local tApplied, tUndone, tNew
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`xtaTestFresh`},{`action`:`create`,`kind`:`button`,`name`:`One`}]}", empty)) into tApplied
   TestAssert "applied" & TestWhy(tApplied["error"]), tApplied["ok"] is true
   put the long id of stack "xtaTestFresh" into tNew
   TestAssert "of a new stack, once it is there" & TestWhy(xtaTestTold()), \
         xtaTestTold() begins with ("ideNewStack" && tNew & return) and the last line of xtaTestTold() is "ideActiveStacksChanged "
   xtaTestForget
   put xtaBuildUndo(1, false) into tUndone
   TestAssert "undone" & TestWhy(tUndone["error"]), tUndone["ok"] is true and "xtaTestFresh" is not among the lines of the mainStacks
   TestAssert "and of its going" & TestWhy(xtaTestTold()), \
         ("ideDestroyStack" && tNew) is among the lines of xtaTestTold() and the last line of xtaTestTold() is "ideActiveStacksChanged "
end TestTheIDEIsToldOfTheStackInFront

-- Undo of a run puts the stack back whole, from the copy saved before it,
-- with messages locked: the Project Browser went on listing the button
-- that the run had made, and the names it had given
on TestTheIDEIsToldOfAStackPutBack
   local tStack, tRan, tUndone
   put TestUserStack() into tStack
   put xtaRunCode(TestRunPlan("{`code`:`create button \`ByRun\``,`where`:`stack`}", tStack)) into tRan
   put xtaRunCode(TestRunPlan("{`code`:`set the name of button \`ByRun\` to \`Again\``,`where`:`stack`}", tStack)) into tRan
   TestAssert "two runs" & TestWhy(tRan["text"]), tRan["ok"] is true and tRan["entry"] is 2
   xtaTestForget
   put xtaBuildUndo(1, false) into tUndone
   TestAssert "undone" & TestWhy(tUndone["error"]), tUndone["ok"] is true and the number of lines of tUndone["undone"] is 2 \
         and there is not a button "ByRun" of card 1 of stack kUserStack and there is not a button "Again" of card 1 of stack kUserStack
   TestAssert "of the stack, once: what it was is gone, and it is there" & TestWhy(xtaTestTold()), \
         xtaTestTold() is ("ideDestroyStack" && the long id of stack kUserStack & return & "ideNewStack" && the long id of stack kUserStack & return)
end TestTheIDEIsToldOfAStackPutBack

on TestUndoDoesNotAskAfterTheNewCardOpens
   local tStack, tDump, tPlan, tApplied, tUndone
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   -- A field given a scrollbar on a card the batch makes: the engine
   -- settles its scrollbarWidth when the card first opens, which is not
   -- the user changing it
   put TestPlan("{`changes`:[" & \
         "{`action`:`create`,`kind`:`card`,`name`:`Third`,`ref`:`c3`}," & \
         "{`action`:`create`,`kind`:`field`,`name`:`Log`,`card`:`c3`,`properties`:{`vScrollbar`:true}}" & \
         "]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "the batch is checked", tPlan["ok"] is true
   put xtaBuildApply(tPlan) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "applied", tApplied["ok"] is true
   TestAssert "the user is shown the new card", the short name of this card of tStack is "Third"
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestAssert "undone without asking" & TestWhy(tUndone["error"] & return & tUndone["changed"]), tUndone["ok"] is true
   TestAssertSameDump "the stack is as it was", tDump, xtaStackDump(tStack)
end TestUndoDoesNotAskAfterTheNewCardOpens

on TestApplyAndUndoChangesAndDeletes
   local tStack, tDump, tPlan, tApplied, tUndone, tGo, tInner, tNotes, tCardId, tInnerId
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   put the long id of button "Go" of card 1 of tStack into tGo
   put the long id of field "Notes" of card 1 of tStack into tNotes
   put the id of button "Inner" of card 1 of tStack into tInnerId
   put the id of card 2 of tStack into tCardId
   put TestPlan("{`changes`:[" & \
         "{`action`:`set`,`object`:" & the id of tGo & ",`properties`:{`label`:`Start`,`textSize`:20,`layer`:1},`script`:`on mouseUp\n  answer 2\nend mouseUp`," & \
         "`custom_properties`:{`cCount`:7}}," & \
         "{`action`:`set`,`object`:" & the id of tNotes & ",`properties`:{`text`:`changed`,`backgroundColor`:`255,0,0`}}," & \
         "{`action`:`set`,`object`:" & the id of tNotes & ",`properties`:{`textStyle`:`bold`}}," & \
         "{`action`:`delete`,`object`:" & tInnerId & "}," & \
         "{`action`:`delete`,`object`:" & tCardId & "}" & \
         "]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "the batch is checked", tPlan["ok"] is true
   put xtaBuildApply(tPlan) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "applied", tApplied["ok"] is true
   TestAssert "the button changed", the label of tGo is "Start" and the textSize of tGo is 20 and the cCount of tGo is 7 \
         and the script of tGo contains "answer 2"
   TestAssert "the field changed", field "Notes" of tStack is "changed" and the textStyle of tNotes is "bold"
   TestAssert "the grouped button is gone", there is not a button id tInnerId of tStack
   TestAssert "the card is gone", there is not a card id tCardId of tStack
   TestAssert "a copy is kept", there is a stack kHoldStack

   put xtaBuildUndoAll(false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone", tUndone["ok"] is true
   TestAssert "the button is back in its group, with its id", there is a button id tInnerId of tStack \
         and the long id of the owner of button id tInnerId of tStack contains "group"
   TestAssert "the card is back, with its id and its place", the id of card 2 of tStack is tCardId
   TestAssertSameDump "the stack is as it was (gate 2)", tDump, xtaStackDump(tStack)
   TestAssert "the copy is used up", the number of cards of stack kHoldStack is 1 and the number of controls of card 1 of stack kHoldStack is 0
end TestApplyAndUndoChangesAndDeletes

on TestUndoANewStack
   local tPlan, tApplied, tUndone
   put TestPlan("{`changes`:[" & \
         "{`action`:`create`,`kind`:`stack`,`name`:`xtaTestMade`,`rect`:[100,100,500,400]}," & \
         "{`action`:`create`,`kind`:`button`,`name`:`OK`}," & \
         "{`action`:`create`,`kind`:`card`,`name`:`Two`}" & \
         "]}", empty) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a batch that makes its stack needs none", tPlan["ok"] is true and tPlan["newStack"] is true
   put xtaBuildApply(tPlan) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "applied", tApplied["ok"] is true
   TestAssert "the stack is made", there is a stack "xtaTestMade"
   TestAssert "with its button", there is a button "OK" of card 1 of stack "xtaTestMade"
   TestAssert "and its cards", the number of cards of stack "xtaTestMade" is 2
   TestAssert "the button in the middle of the card", the loc of button "OK" of card 1 of stack "xtaTestMade" is "200,150"
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`xtaTestMade`}]}", empty) into tPlan
   TestAssert "a stack of that name is open now", tPlan["ok"] is false and tPlan["problems"] contains "open already"
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "undone", tUndone["ok"] is true
   TestAssert "the stack is gone", there is not a stack "xtaTestMade"
end TestUndoANewStack

on TestABatchThatFailsChangesNothing
   local tStack, tDump, tPlan, tApplied
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   -- A layer is not tried on a stand-in, so this one fails when it is made
   put TestPlan("{`changes`:[" & \
         "{`action`:`create`,`kind`:`button`,`name`:`One`}," & \
         "{`action`:`set`,`object`:" & the id of field "Notes" of card 1 of tStack & ",`properties`:{`text`:`gone`}}," & \
         "{`action`:`delete`,`object`:" & the id of button "Go" of card 1 of tStack & "}," & \
         "{`action`:`create`,`kind`:`button`,`name`:`Two`,`properties`:{`layer`:`top of the world`}}" & \
         "]}", tStack) into tPlan
   TestAssert "the batch is checked", tPlan["ok"] is true
   put xtaBuildApply(tPlan) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "it failed", tApplied["ok"] is false and tApplied["error"] contains "Nothing was changed: change 4"
   TestAssertSameDump "the stack is as it was", tDump, xtaStackDump(tStack)
   TestAssert "nothing in the journal", the number of elements of xtaBuildEntries() is 0
end TestABatchThatFailsChangesNothing

on TestUndoSaysWhatTheUserChanged
   local tStack, tPlan, tApplied, tUndone, tButton
   put TestUserStack() into tStack
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Mine`}]}", tStack) into tPlan
   put xtaBuildApply(tPlan) into tApplied
   TestAssert "applied", tApplied["ok"] is true
   put the long id of button "Mine" of card 1 of tStack into tButton
   set the label of tButton to "Edited by hand"
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["changed"]
   TestAssert "not undone: the user changed the button", tUndone["ok"] is false and tUndone["changed"] contains "Mine"
   TestAssert "the button is still there", there is a tButton
   put xtaBuildUndo(tApplied["entry"], true) into tUndone
   TestAssert "undone when the user says so", tUndone["ok"] is true and there is not a button "Mine" of card 1 of tStack
end TestUndoSaysWhatTheUserChanged

-- On Windows and Linux a click leaves the keyboard on the button, which
-- the button and its card both say ("armed", "defaultButton"). Undo then
-- asked about a button that the user had only tried, as changed since.
on TestUndoDoesNotAskAboutAClickOnAButton
   local tStack, tCard, tPlan, tApplied, tButton, tCalm, tUndone
   put TestUserStack() into tStack
   put the long id of card 1 of tStack into tCard
   focus on field "Notes" of tCard
   put xtaStackDump(tStack) into tCalm
   put TestPlan("{`changes`:[" & \
         "{`action`:`set`,`object`:" & the id of tCard & ",`properties`:{`borderWidth`:3}}," & \
         "{`action`:`set`,`object`:" & the id of button "Go" of tCard & ",`properties`:{`label`:`Started`}}]}", tStack) into tPlan
   TestDiagnostic tPlan["error"]
   put xtaBuildApply(tPlan) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "applied", tApplied["ok"] is true

   put the long id of button "Go" of tCard into tButton
   focus on tButton
   if the focusedObject is not tButton then
      -- (macOS gives the keyboard to no button by itself: what the click
      -- leaves on Windows and Linux is then set)
      set the armed of tButton to true
   end if
   TestDiagnostic "the keyboard is on" && the focusedObject & ", the default button is" && the defaultButton of tCard
   TestAssert "the click left its mark on the button", the armed of tButton is true

   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone without a question", tUndone["ok"] is true and tUndone["changed"] is empty
   TestAssert "the button is as it was", the label of tButton is empty and the borderWidth of tCard is not 3
   TestAssert "the button still has the keyboard", the armed of tButton is true
   TestAssertSameDump "the stack is as it was", tCalm, xtaStackDump(tStack)
end TestUndoDoesNotAskAboutAClickOnAButton

-- How far a field is scrolled is how the user looks at it, and an animated
-- picture goes from frame to frame by itself: neither is a change of the
-- user's. What is typed is.
on TestUndoDoesNotAskAboutAScrollOrAnAnimation
   local tStack, tCard, tApplied, tField, tImage, tUndone, tLines, tIndex
   put TestUserStack() into tStack
   put the long id of card 1 of tStack into tCard
   create image "Cat" in tCard
   put the long id of it into tImage
   set the text of tImage to base64Decode(kTwoFrames)
   set the repeatCount of tImage to -1
   repeat with tIndex = 1 to 40
      put "line" && tIndex & return after tLines
   end repeat
   put tLines into field "Notes" of tCard
   put the long id of field "Notes" of tCard into tField
   put xtaBuildApply(TestPlan("{`changes`:[" & \
         "{`action`:`set`,`object`:" & the id of tField & ",`properties`:{`toolTip`:`Your notes`}}," & \
         "{`action`:`set`,`object`:" & the id of tImage & ",`properties`:{`toolTip`:`A cat`}}]}", tStack)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "applied", tApplied["ok"] is true

   set the vScroll of tField to 60
   set the currentFrame of tImage to 2
   TestAssert "scrolled, and on its second frame", the vScroll of tField is 60 and the currentFrame of tImage is 2
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone without a question", tUndone["ok"] is true and tUndone["changed"] is empty
   TestAssert "both are as they were", the toolTip of tField is empty and the toolTip of tImage is empty

   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & the id of tField & \
         ",`properties`:{`toolTip`:`Your notes`}}]}", tStack)) into tApplied
   TestAssert "applied again", tApplied["ok"] is true
   put "mine" & return before field "Notes" of tCard
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "what the user typed is asked about", tUndone["ok"] is false and tUndone["changed"] contains "Notes"
end TestUndoDoesNotAskAboutAScrollOrAnAnimation

-- Nor is it one to minimise the window, and Undo does not bring it back up
on TestUndoLeavesAWindowMinimised
   local tStack, tApplied, tMinimised, tUndone
   put TestUserStack() into tStack
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`title`:`Mine`}}]}", tStack)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "applied", tApplied["ok"] is true and the title of tStack is "Mine"
   set the iconic of tStack to true
   put the iconic of tStack into tMinimised
   TestDiagnostic "minimised:" && tMinimised
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone without a question", tUndone["ok"] is true and tUndone["changed"] is empty and the title of tStack is empty
   -- (not every platform minimises a window at once)
   TestAssert "the window is still minimised", (the iconic of tStack) or not tMinimised
end TestUndoLeavesAWindowMinimised

on TestUndoTakesLaterEntriesFirst
   local tStack, tDump, tPlan, tApplied, tUndone, tEntries
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`First`}]}", tStack)) into tApplied
   TestAssert "the first applied", tApplied["ok"] is true
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & the id of button "First" of card 1 of tStack & \
         ",`properties`:{`label`:`Changed`}}]}", tStack)) into tApplied
   TestAssert "the second applied", tApplied["ok"] is true and tApplied["entry"] is 2
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "both undone, the later first", tUndone["ok"] is true and tUndone["undone"] is ("2" & return & "1" & return)
   put xtaBuildEntries() into tEntries
   TestAssert "the journal says so", tEntries[1]["state"] is "undone" and tEntries[2]["state"] is "undone"
   TestAssertSameDump "the stack is as it was", tDump, xtaStackDump(tStack)
   put xtaBuildUndoAll(false) into tUndone
   TestAssert "nothing left to undo", tUndone["ok"] is false and tUndone["error"] contains "nothing to undo"
end TestUndoTakesLaterEntriesFirst

--------------------------------------------------------------------------------
-- Checkpoints

on TestCheckpointBringsAStackBack
   local tStack, tFile, tCheckpoint, tProblem, tDump
   -- The folder of the checkpoints is made the user's alone with chmod,
   -- through shell()
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   -- A stack never saved, then one saved in a file
   put xtaStackDump(tStack) into tDump
   put xtaCheckpointSave(tStack) into tCheckpoint
   TestDiagnostic the result
   TestAssert "a checkpoint of an unsaved stack", tCheckpoint is not empty and there is a file tCheckpoint
   TestAssert "the stack is still unsaved", the fileName of tStack is empty
   create button "Extra" in card 1 of tStack
   put "changed" into field "Notes" of card 1 of tStack
   put xtaCheckpointRestore(tCheckpoint, tStack) into tProblem
   TestDiagnostic tProblem
   TestAssert "restored", tProblem is empty
   put the long id of stack kUserStack into tStack
   TestAssert "the button made since is gone", there is not a button "Extra" of card 1 of tStack
   TestAssert "the field is as it was", field "Notes" of card 1 of tStack is "hello"
   TestAssert "the stack is still unsaved after it", the fileName of tStack is empty
   TestAssertSameDump "the stack is as it was", tDump, xtaStackDump(tStack)

   put specialFolderPath("temporary") & "/xtaTestUser-" & the milliseconds & ".livecode" into tFile
   save tStack as tFile
   put xtaCheckpointSave(tStack) into tCheckpoint
   TestAssert "a checkpoint of a saved stack", tCheckpoint is not empty and tCheckpoint is not tFile
   TestAssert "the stack keeps its file", the fileName of tStack is tFile
   delete button "Go" of card 1 of tStack
   put xtaCheckpointRestore(tCheckpoint, tStack) into tProblem
   TestAssert "restored", tProblem is empty
   TestAssert "the deleted button is back", there is a button "Go" of card 1 of stack kUserStack
   TestAssert "the stack keeps its file after it", the fileName of stack kUserStack is tFile
   delete file tFile
   xtaBuildCleanup
   TestAssert "the checkpoint goes when the assistant is turned off", there is not a file tCheckpoint
end TestCheckpointBringsAStackBack

--------------------------------------------------------------------------------
-- Runs

on TestRunInTheSandbox
   local tRun, tRan
   put "before" into msg
   put TestRunPlan("{`code`:`put 6 * 7`}", empty) into tRun
   TestDiagnostic tRun["problems"]
   TestAssert "a run is checked", tRun["ok"] is true and tRun["where"] is "sandbox"
   put xtaRunCode(tRun) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "it ran", tRan["ok"] is true and tRan["ran"] is true
   TestAssert "what it put", tRan["output"] is 42
   TestAssert "the Message Box is as it was", msg is "before"
   TestAssert "the sandbox is gone", there is not a stack kSandboxStack

   put xtaRunCode(TestRunPlan("{`code`:`return double(21)`,`handlers`:`function double pX\n  return pX * 2\nend double`}", empty)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "what it returned, from a handler of its own", tRan["ok"] is true and tRan["value"] is 42 \
         and tRan["text"] contains "It returned: 42"

   put xtaRunCode(TestRunPlan("{`code`:`local tX\nput 1 into tX\nput tX + double(\`abc\`) into tX`," & \
         "`handlers`:`function double pX\n  return pX * 2\nend double`}", empty)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "an error", tRan["ok"] is false and tRan["ran"] is true and tRan["errorText"] is not empty
   TestAssert "its line in the handlers", tRan["errorText"] contains "line 2 of the handlers"
   TestAssert "and in the code", tRan["errorText"] contains "line 3 of the code"
   TestAssert "the sandbox is gone after an error too", there is not a stack kSandboxStack

   -- With no handlers, the code is the sandbox's first lines (this was
   -- one line out, in the real IDE)
   put xtaRunCode(TestRunPlan("{`code`:`local tX\nput 1 into tX\nput tX + \`abc\` into tX`}", empty)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "with no handlers, the line in the code", tRan["errorText"] contains "line 3 of the code"
   TestAssert "and the lines around it", tRan["errorText"] contains ">3:"
   TestAssert "an error is not a stop", tRan["stopped"] is false and tRan["text"] contains "stopped at an error"
end TestRunInTheSandbox

on TestRunPlanRefusesMistakes
   local tRun, tStack
   put TestRunPlan("{`code`:`on mouseUp\n beep\nend mouseUp`}", empty) into tRun
   TestAssert "code is statements", tRun["ok"] is false and tRun["problems"] contains "statements"
   put TestRunPlan("{`code`:`repeat with tX = 1\nend if`}", empty) into tRun
   TestDiagnostic tRun["problems"]
   TestAssert "code that does not compile", tRun["ok"] is false and tRun["problems"] contains "does not compile"
   put TestRunPlan("{`code`:`beep`,`where`:`moon`}", empty) into tRun
   TestAssert "where", tRun["ok"] is false and tRun["problems"] contains "sandbox"
   put TestRunPlan("{`code`:`beep`,`handlers`:`on xtaSandboxRun\nend xtaSandboxRun`}", empty) into tRun
   TestAssert "the sandbox's own handler", tRun["ok"] is false and tRun["problems"] contains "may not define"
   put TestRunPlan("{`code`:`beep`,`handlers`:`beep`}", empty) into tRun
   TestAssert "handlers are handlers", tRun["ok"] is false and tRun["problems"] contains "whole handlers"
   put TestUserStack() into tStack
   put TestRunPlan("{`code`:`beep`,`where`:`stack`,`handlers`:`on x\nend x`}", tStack) into tRun
   TestAssert "no handlers on the user's stack", tRun["ok"] is false and tRun["problems"] contains "sandbox only"
   put TestRunPlan("{`code`:`beep`,`where`:`stack`,`target`:99999}", tStack) into tRun
   TestAssert "a target that is not there", tRun["ok"] is false and tRun["problems"] contains "no card or control"
   put TestRunPlan("{`code`:`beep`,`where`:`stack`}", empty) into tRun
   TestAssert "no stack open", tRun["ok"] is false and tRun["problems"] contains "No stack"
end TestRunPlanRefusesMistakes

on TestRunOnTheStackCanBeUndone
   local tStack, tDump, tRun, tRan, tUndone, tEntries
   -- A run on the stack saves a checkpoint first (shell(), as above)
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   put TestRunPlan("{`code`:`put the short name of me\nput 3 into field \`Notes\`\ncreate button \`Made by code\``,`where`:`stack`}", tStack) into tRun
   TestDiagnostic tRun["problems"]
   TestAssert "a run on the stack is checked", tRun["ok"] is true and tRun["stack"] is tStack
   TestAssert "as the current card", tRun["target"] is the long id of card 1 of tStack
   put xtaRunCode(tRun) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "it ran", tRan["ok"] is true
   TestAssert "as the card", tRan["output"] is "Main"
   TestAssert "on the stack", field "Notes" of card 1 of tStack is 3 and there is a button "Made by code" of card 1 of tStack
   put xtaBuildEntries() into tEntries
   TestAssert "it is in the journal", tRan["entry"] is 1 and tEntries[1]["kind"] is "run"
   put xtaBuildUndo(tRan["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone", tUndone["ok"] is true
   put the long id of stack kUserStack into tStack
   TestAssertSameDump "the stack is as it was (gate 2)", tDump, xtaStackDump(tStack)
end TestRunOnTheStackCanBeUndone

-- The value that a run on the user's stack returns comes back as it does
-- from the sandbox, also when it changed the stack, and a run that neither
-- returned nor put anything is told that it can do either. It was told
-- that return gives nothing back on the stack, beside the value that came.
on TestARunOnTheStackGivesWhatItReturned
   local tStack, tRan
   put TestUserStack() into tStack
   put xtaRunCode(TestRunPlan("{`code`:`return the short name of me`,`where`:`stack`}", tStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "what it returned", tRan["ok"] is true and tRan["value"] is "Main" and tRan["text"] contains "It returned: Main"
   put xtaRunCode(TestRunPlan("{`code`:`put 3 into field \`Notes\`\nreturn field \`Notes\` + 1`,`where`:`stack`}", tStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "from a run that changed the stack too", tRan["value"] is 4 and tRan["entry"] is 1
   put xtaRunCode(TestRunPlan("{`code`:`get 1`,`where`:`stack`}", tStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "with neither, it is told of both", tRan["ok"] is true \
         and tRan["text"] contains "It returned nothing and put nothing into the Message Box (use return, or put without a container, to see a value)."
   put xtaRunCode(TestRunPlan("{`code`:`get 1`}", empty)) into tRan
   TestAssert "as in the sandbox", tRan["text"] contains "It returned nothing and put nothing into the Message Box (use return, or put without a container, to see a value)."
end TestARunOnTheStackGivesWhatItReturned

-- Code that leaves every handler that is running (exit to top, which many
-- stacks have where the user cancels) leaves its run, and what asked for
-- the run is told so. It took all of it along: this test would end at the
-- first of its runs.
on TestARunThatExitsToTopComesBack
   local tStack, tRan, tDefault
   put TestUserStack() into tStack
   put the defaultStack into tDefault
   put "before" into msg
   put xtaRunCode(TestRunPlan("{`code`:`put 1\nput 2\nexit to top\nput 3`}", empty)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "the run comes back", tRan["ran"] is true and tRan["left"] is true
   TestAssert "it is no error", tRan["ok"] is true and tRan["errorText"] is empty and tRan["stopped"] is false
   TestAssert "it says that the code did not come back", tRan["text"] contains "exit to top" and tRan["text"] contains "was not done" \
         and tRan["summary"] contains "exit to top"
   TestAssert "and not that it could have returned something", not (tRan["text"] contains "use return")
   TestAssert "with what it had put", tRan["output"] is ("1" & return & "2")
   TestAssert "the sandbox is gone", there is not a stack kSandboxStack
   TestAssert "no script is left before the others", the frontScripts is empty and there is not a stack "revXTalkAssistantPuts"
   TestAssert "the Message Box is as it was", msg is "before"
   TestAssert "and so is the defaultStack", the defaultStack is tDefault

   put xtaRunCode(TestRunPlan("{`code`:`leaves\nput 3`,`handlers`:`on leaves\n  try\n    exit to top\n  finally\n    put 2\n  end try\nend leaves`}", empty)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "from a handler it called, in a try", tRan["left"] is true and tRan["output"] is 2

   put xtaRunCode(TestRunPlan("{`code`:`return 6 * 7`}", empty)) into tRan
   TestAssert "the next run is as ever", tRan["ok"] is true and tRan["left"] is false and tRan["value"] is 42
end TestARunThatExitsToTopComesBack

-- What such a run changed on the user's stack can be undone: it had no
-- entry, and its checkpoint was lost
on TestARunThatExitsToTopCanBeUndone
   local tStack, tDump, tRan, tUndone
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   TestSetScript tStack, "on giveUp" & return & "exit to top" & return & "end giveUp"
   put xtaStackDump(tStack) into tDump
   put xtaRunCode(TestRunPlan("{`code`:`put 3 into field \`Notes\`\ngiveUp\nput 4 into field \`Notes\``,`where`:`stack`}", tStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "the stack is as the code left it", tRan["left"] is true and field "Notes" of card 1 of tStack is 3
   TestAssert "it is in the journal", tRan["entry"] is 1 and tRan["text"] contains "a checkpoint"
   put xtaBuildUndo(tRan["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone", tUndone["ok"] is true
   TestAssertSameDump "the stack is as it was", tDump, xtaStackDump(the long id of stack kUserStack)

   put xtaRunCode(TestRunPlan("{`code`:`get field \`Notes\`\ngiveUp`,`where`:`stack`}", the long id of stack kUserStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "one that changed nothing has nothing to undo", tRan["left"] is true and tRan["entry"] is empty and tRan["text"] contains "left it as it was"

   -- What it did to another stack of the user's is looked after as well
   get TestNewStack("xtaTestSecond")
   put xtaRunCode(TestRunPlan("{`code`:`put 5 into field \`Notes\`\nset the cMark of stack \`xtaTestSecond\` to 1\ngiveUp`,`where`:`stack`}", the long id of stack kUserStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "the other stack has an entry of its own", tRan["left"] is true and tRan["entries"] is ("2" & return & "3") and tRan["changed"] is "xtaTestSecond"
   put xtaBuildUndoAll(false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "both go back", tUndone["ok"] is true and tUndone["count"] is 2 and the cMark of stack "xtaTestSecond" is empty and field "Notes" of card 1 of stack kUserStack is not 5
   put xtaRunCode(TestRunPlan("{`code`:`set the cMark of stack \`xtaTestSecond\` to 2\nexit to top`}", empty)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "in the sandbox too", tRan["left"] is true and tRan["entry"] is 4 and tRan["changed"] is "xtaTestSecond"
   put xtaBuildUndo(4, false) into tUndone
   TestAssert "and back" & TestWhy(tUndone["error"] & tUndone["changed"]), tUndone["ok"] is true and the cMark of stack "xtaTestSecond" is empty
   delete stack "xtaTestSecond"
end TestARunThatExitsToTopCanBeUndone

-- The guard of a run that was not asked about goes with it as well
on TestARunUnaskedThatExitsToTopLeavesNoGuard
   local tStack, tRun, tRan
   put TestStackWithHandlers() into tStack
   TestSetScript tStack, "on giveUp" & return & "exit to top" & return & "end giveUp"
   go tStack
   put TestUnasked("giveUp", tStack, tRun) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "the run is covered, held to its stack, and comes back", tRun["covered"] is true and tRan["left"] is true and tRan["held"] is false
   TestAssert "nothing is left before the scripts", the frontScripts is empty and there is not a stack "revXTalkAssistantGuard"
end TestARunUnaskedThatExitsToTopLeavesNoGuard

-- A run is a message of its own. A stack's timer that is due when it is
-- asked for comes before all of it, and is no change of the run's.
on TestARunIsApartFromTheTimersOfAStack
   local tStack, tRan
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   TestSetScript tStack, "on moveOn" & return & "add 1 to field `Notes` of card `Main` of me" & return & "end moveOn"
   put 0 into field "Notes" of card "Main" of tStack
   send "moveOn" to tStack in 0 milliseconds
   put xtaRunCode(TestRunPlan("{`code`:`put field \`Notes\``,`where`:`stack`}", tStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "the timer came first", tRan["output"] is 1
   TestAssert "the run, which only read, has nothing to undo", tRan["entry"] is empty and tRan["text"] contains "left it as it was"
end TestARunIsApartFromTheTimersOfAStack

-- How many of the runs' messages xtaTestCancelRuns has cancelled
local sCancelled

-- (what TestARunWhoseMessageIsCancelledRuns has sent just before its run)
on xtaTestCancelRuns
   local tLine
   repeat for each line tLine in the pendingMessages
      if item 3 of tLine is "xtaRunNow" then
         cancel item 1 of tLine
         add 1 to sCancelled
      end if
   end repeat
end xtaTestCancelRuns

-- A script that cancels every message that is pending, as some do, cancels
-- the run's too. The code runs all the same.
on TestARunWhoseMessageIsCancelledRuns
   local tRan
   put 0 into sCancelled
   send "xtaTestCancelRuns" to me in 0 milliseconds
   put xtaRunCode(TestRunPlan("{`code`:`return 6 * 7`}", empty)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "its message was cancelled", sCancelled is 1
   TestAssert "it ran", tRan["ok"] is true and tRan["value"] is 42
end TestARunWhoseMessageIsCancelledRuns

-- The batch that xtaTestAppliesIt makes, in a message of its own
local sPlanToApply

on xtaTestAppliesIt
   get xtaBuildApply(sPlanToApply)
end xtaTestAppliesIt

-- A script that hears of the new objects, a plugin's or the IDE's own, can
-- leave every handler that is running too, the batch's with it. The batch
-- was made by then, and has its Undo all the same.
on TestABatchCanBeUndoneWhenAListenerExitsToTop
   local tStack, tDump, tStart, tEntries, tUndone
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`New`}]}", tStack) into sPlanToApply
   TestAssert "the batch is checked", sPlanToApply["ok"] is true
   create invisible stack "xtaTestListener"
   TestSetScript the long id of stack "xtaTestListener", "on ideMessageSend" & return & "exit to top" & return & "end ideMessageSend"
   insert the script of stack "xtaTestListener" into front
   send "xtaTestAppliesIt" to me in 0 milliseconds
   put the milliseconds into tStart
   repeat until there is a button "New" of card "Main" of tStack or the milliseconds - tStart > 5000
      wait 10 milliseconds with messages
   end repeat
   remove the script of stack "xtaTestListener" from front
   delete stack "xtaTestListener"
   TestAssert "the button was made", there is a button "New" of card "Main" of tStack
   put xtaBuildEntries() into tEntries
   TestAssert "the batch is in the journal", tEntries[1]["state"] is "applied"
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone", tUndone["ok"] is true
   TestAssertSameDump "the stack is as it was", tDump, xtaStackDump(tStack)
end TestABatchCanBeUndoneWhenAListenerExitsToTop

-- A message for a run that is not waited for does nothing
on TestTheMessageOfNoRunDoesNothing
   local tBefore
   put the mainStacks into tBefore
   send "xtaRunNow 1" to stack kBuild
   send "xtaRunNow" to stack kBuild
   TestAssert "nothing ran and nothing was made", the mainStacks is tBefore
end TestTheMessageOfNoRunDoesNothing

on TestRiskScan
   TestAssert "nothing risky", TestRisks("put 1 + 1 into tX" & return & "set the label of button 1 to tX") is empty
   TestAssert "files", "files" is among the lines of TestRisks("put url (`file:/tmp/x`) into tX")
   TestAssert "files written", "files" is among the lines of TestRisks("open file tPath for write")
   TestAssert "the network", "the network" is among the lines of TestRisks("put url `https://example.com` into tX")
   TestAssert "a url of a variable", "files or the network" is among the lines of TestRisks("put url tWhere into tX")
   TestAssert "other programs", "other programs" is among the lines of TestRisks("get shell(`ls`)")
   TestAssert "saving", "stacks saved, closed or deleted" is among the lines of TestRisks("save this stack")
   TestAssert "quitting", "quitting" is among the lines of TestRisks("quit")
   TestAssert "the clipboard", "the clipboard" is among the lines of TestRisks("set the clipboardData[`text`] to 1")
   TestAssert "later", "messages sent for later" is among the lines of TestRisks("send `tick` to me in 1 second")
   TestAssert "code built as it runs", "code it builds as it runs" is among the lines of TestRisks("do tScript")
end TestRiskScan

--------------------------------------------------------------------------------
-- The debugger, and turning off

on TestDebugStateWhenNotPaused
   local tState
   put xtaDebugState() into tState
   TestAssert "not paused", tState["paused"] is false and tState["text"] contains "not paused"
end TestDebugStateWhenNotPaused

on TestDebugStateWhenPaused
   local tStack, tButton, tStub, tState, tPlan
   put TestUserStack() into tStack
   put the long id of button "Go" of card 1 of tStack into tButton
   set the script of tButton to "on xtaTestPause pName" & return & \
         "   local tCount, tList" & return & \
         "   put 42 into tCount" & return & \
         "   put " & quote & "one" & quote & " into tList[" & quote & "first" & quote & "]" & return & \
         "   breakpoint" & return & \
         "end xtaTestPause"
   -- As the IDE's debugger takes a breakpoint (revdebuggerlibrary's
   -- traceBreak): the traceStack is set while it is paused, and the
   -- assistant's tools run inside the pause. Here they run in traceBreak
   -- itself, which then goes on (the traceReturn).
   put "local sState, sPlanJson, sStack, sPlan" & return & \
         "on traceBreak pHandler, pLine" & return & \
         "   set the traceStack to " & quote & kUserStack & quote & return & \
         "   put xtaDebugState() into sState" & return & \
         "   put xtaBuildPlan(xtaJsonParse(sPlanJson), sStack) into sPlan" & return & \
         "   set the traceStack to empty" & return & \
         "   set the traceReturn to true" & return & \
         "end traceBreak" & return & \
         "command xtaTestSetPlan pJson, pStack" & return & "put pJson into sPlanJson" & return & "put pStack into sStack" & return & \
         "end xtaTestSetPlan" & return & \
         "function xtaTestPaused" & return & "return sState" & return & "end xtaTestPaused" & return & \
         "function xtaTestPausedPlan" & return & "return sPlan" & return & "end xtaTestPausedPlan" into tStub
   -- A frontscript, as the IDE's debugger is (revdebuggerlibrary inserts
   -- itself into front): while a script is paused the engine sends no
   -- message to the objects in the paused stack's window, and to their
   -- libraries and backscripts, but a frontscript sees it first. A stack
   -- with no window (an engine run with -ui) would not show the
   -- difference; the web engine's stacks all have one.
   create invisible stack "revXtaTestDebugger"
   set the script of stack "revXtaTestDebugger" to tStub
   insert the script of stack "revXtaTestDebugger" into front
   xtaTestSetPlan TestJson("{`changes`:[{`action`:`set`,`object`:" & the id of tButton & ",`script`:`on mouseUp\nend mouseUp`}]}"), tStack
   -- Sent as the Message Box sends what is typed into it, from a stack
   -- of the IDE's, which the user's handlers then follow
   create invisible stack "revXtaTestMessageBox"
   set the script of stack "revXtaTestMessageBox" to "command xtaTestType pScript, pObject" & return & \
         "send script pScript to pObject" & return & "end xtaTestType"
   dispatch "xtaTestType" to stack "revXtaTestMessageBox" with "xtaTestPause" && quote & "Ann" & quote, tButton
   put xtaTestPaused() into tState
   TestDiagnostic tState["text"]
   TestAssert "paused", tState["paused"] is true
   TestAssert "where", tState["handler"] is "xtaTestPause" and tState["line"] is 5 and tState["object"] is tButton
   TestAssert "the summary", tState["summary"] contains "xtaTestPause" and tState["summary"] contains "line 5"
   TestAssert "its parameter", tState["text"] contains ("pName (parameter) =" && quote & "Ann" & quote)
   TestAssert "its locals", tState["text"] contains ("tCount (local) =" && quote & "42" & quote)
   TestAssert "an array's keys", tState["text"] contains ("[first]=" & quote & "one" & quote)
   TestAssert "the script around the line", tState["text"] contains ">5:"
   put xtaTestPausedPlan() into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a running script is not set", tPlan["ok"] is false and tPlan["problems"] contains "is running"
   put xtaDebugState() into tState
   TestAssert "not paused after it", tState["paused"] is false
end TestDebugStateWhenPaused

on TestCleanupLeavesNothing
   local tStack, tApplied, tRan
   -- A run on the stack saves a checkpoint first (shell(), as above)
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of button "Go" of card 1 of tStack & "}]}", tStack)) into tApplied
   TestAssert "applied", tApplied["ok"] is true
   put xtaRunCode(TestRunPlan("{`code`:`put 1`,`where`:`stack`}", tStack)) into tRan
   TestAssert "ran", tRan["ok"] is true
   xtaBuildCleanup
   TestAssert "the journal is empty", the number of elements of xtaBuildEntries() is 0
   TestAssert "the copies are gone", there is not a stack kHoldStack
   TestAssert "what was applied stays", there is not a button "Go" of card 1 of stack kUserStack
end TestCleanupLeavesNothing

--------------------------------------------------------------------------------
-- Helpers

-- JSON written with ` for each double quote, checked as a batch
private function TestPlan pJson, pStack
   return xtaBuildPlan(xtaJsonParse(TestJson(pJson)), pStack)
end TestPlan

private function TestJson pJson
   replace "`" with quote in pJson
   return pJson
end TestJson

-- What xtaRiskScan finds in code written with ` for each double quote
private function TestRisks pCode
   replace "`" with quote in pCode
   return xtaRiskScan(pCode)
end TestRisks

private function TestRunPlan pJson, pStack
   replace "`" with quote in pJson
   return xtaRunPlan(xtaJsonParse(pJson), pStack)
end TestRunPlan

-- A user's stack: card "Main" with a button with a script, a field with a
-- custom property, and a group of a button and a field; card "Other" with
-- a graphic; a custom property set on the stack
private function TestUserStack
   local tStack, tCard, tGroup, tObject
   put TestNewStack(kUserStack) into tStack
   put the long id of card 1 of tStack into tCard
   set the name of tCard to "Main"
   create button "Go" in tCard
   put it into tObject
   set the script of tObject to "on mouseUp" & return & "  beep" & return & "end mouseUp"
   set the rect of tObject to "10,10,90,33"
   create field "Notes" in tCard
   put it into tObject
   set the rect of tObject to "10,40,200,100"
   set the text of tObject to "hello"
   set the cNote of tObject to "kept"
   create group "Box" in tCard
   put it into tGroup
   create button "Inner" in tGroup
   put it into tObject
   set the rect of tObject to "220,10,300,33"
   create field "InnerF" in tGroup
   put it into tObject
   set the rect of tObject to "220,40,300,80"
   set the text of tObject to "inside"
   set the defaultStack to kUserStack
   create card "Other"
   create graphic "Shape" in the long id of card "Other" of tStack
   put it into tObject
   set the style of tObject to "oval"
   go tCard
   set the customProperties["cData"] of tStack to TestArray()
   return tStack
end TestUserStack

private function TestArray
   local tArray
   put 1 into tArray["one"]
   put "two" & return & "lines" into tArray["two"]
   return tArray
end TestArray

private function TestNewStack pName
   create stack pName
   set the width of stack pName to 400
   set the height of stack pName to 300
   return the long id of stack pName
end TestNewStack

-- That two dumps are the same; when they are not, the label says where
-- (the first lines that differ), since the job's log shows the labels of
-- the checks that failed and not the diagnostics
private command TestAssertSameDump pLabel, pBefore, pAfter
   local tDifference
   put TestDumpDifference(pBefore, pAfter) into tDifference
   TestAssert pLabel & TestWhy(line 1 to 3 of tDifference), tDifference is empty
end TestAssertSameDump

-- The first lines that differ between two dumps (the diagnostics show
-- them whole), or empty
private function TestDumpDifference pBefore, pAfter
   local tIndex, tShown, tText
   if pBefore is pAfter then
      return empty
   end if
   put 0 into tShown
   repeat with tIndex = 1 to max(the number of lines of pBefore, the number of lines of pAfter)
      if line tIndex of pBefore is not line tIndex of pAfter then
         TestDiagnostic "line" && tIndex & ":" && line tIndex of pBefore && "/" && line tIndex of pAfter
         put "line" && tIndex & ":" && char 1 to 160 of line tIndex of pBefore && "/" && char 1 to 160 of line tIndex of pAfter & return after tText
         add 1 to tShown
         if tShown > 8 then
            exit repeat
         end if
      end if
   end repeat
   return tText
end TestDumpDifference

-- pWhy as the end of a check's label: empty when it has nothing to say,
-- else its lines in parentheses, on one line
private function TestWhy pWhy
   filter lines of pWhy without empty
   if pWhy is empty then
      return empty
   end if
   replace return with "; " in pWhy
   return " (" & pWhy & ")"
end TestWhy

-- Windows are kept whole on the screen (xtaOnScreenRect): one that fits
-- stays where it is; one above the top (a new stack's rect 0,0,...) comes
-- down below the title bar's room; one past an edge comes in; a larger one
-- is made smaller only when it may be, never below its least size; and an
-- engine with no screen leaves it alone
on TestWindowsAreKeptOnScreen
   local tArea
   put "0,0,1280,680" into tArea
   TestAssert "a window that fits stays", \
         xtaOnScreenRect("300,200,700,500", "292,170,708,508", tArea, empty) is "300,200,700,500"
   TestAssert "one at the top is moved down by its title bar", \
         xtaOnScreenRect("0,0,400,300", "0,0,400,300", tArea, empty) is "8,32,408,332"
   TestAssert "the frame it has decides the room", \
         xtaOnScreenRect("0,0,400,300", "-10,-40,410,310", tArea, empty) is "10,40,410,340"
   TestAssert "one past the bottom right comes in", \
         xtaOnScreenRect("1100,600,1400,800", "1100,600,1400,800", tArea, empty) is "972,472,1272,672"
   TestAssert "a tall one keeps its size and goes to the top", \
         xtaOnScreenRect("100,100,660,900", "100,100,660,900", tArea, empty) is "100,32,660,832"
   TestAssert "a tall resizable one is made shorter", \
         xtaOnScreenRect("100,100,660,900", "100,100,660,900", tArea, "460,520") is "100,32,660,672"
   TestAssert "never below its least height", \
         xtaOnScreenRect("100,100,660,900", "100,100,660,900", "0,0,1280,400", "460,520") is "100,32,660,552"
   TestAssert "on a second screen", \
         xtaOnScreenRect("1200,-50,1600,250", "1200,-50,1600,250", "1280,0,2560,1040", empty) is "1288,32,1688,332"
   TestAssert "no screen, no move", xtaOnScreenRect("0,0,400,300", "0,0,400,300", "0,0,0,0", empty) is empty
end TestWindowsAreKeptOnScreen

-- A new stack is also kept from under the IDE's menu bar and Tools palette
-- (xtaClearRect), which float above it at the top left of the screen: a
-- rect such as 100,100,... had its title bar under them. It goes where File
-- > New Mainstack would put it; one that is clear of them stays, and what
-- they leave no room for is only kept on the screen
on TestANewStackIsClearOfTheIDEsPalettes
   local tArea, tBar, tTools
   put "0,0,1600,1000" into tArea
   put "0,0,926,75" into tBar
   put "12,84,214,1005" into tTools
   TestAssert "under both: moved right and down", \
         xtaClearRect("100,100,620,460", "100,100,620,460", tArea, tBar, tTools) is "234,115,754,475"
   TestAssert "under the palette alone: moved right, its top as it was", \
         xtaClearRect("100,300,620,660", "99,280,621,661", tArea, tBar, tTools) is "234,300,754,660"
   TestAssert "under the bar alone: moved down, its left as it was", \
         xtaClearRect("500,60,900,360", "500,60,900,360", tArea, tBar, tTools) is "500,115,900,415"
   TestAssert "clear of both: left where it is", \
         xtaClearRect("400,200,800,500", "399,180,801,501", tArea, tBar, tTools) is "400,200,800,500"
   TestAssert "beside the bar, at the top: left where it is", \
         xtaClearRect("1000,40,1400,340", "1000,40,1400,340", tArea, tBar, tTools) is "1000,40,1400,340"
   TestAssert "off the screen and under them", \
         xtaClearRect("0,0,400,300", "0,0,400,300", tArea, tBar, tTools) is "234,115,634,415"
   TestAssert "no palettes shown: on the screen, as before", \
         xtaClearRect("0,0,400,300", "0,0,400,300", tArea, empty, empty) is "8,32,408,332"
   TestAssert "the palette at the right of the screen", \
         xtaClearRect("1200,300,1500,600", "1200,300,1500,600", tArea, tBar, "1380,84,1590,900") is "1060,300,1360,600"
   TestAssert "the palette in the middle: nothing is known to be free", \
         xtaClearRect("700,300,1000,600", "700,300,1000,600", tArea, tBar, "700,300,900,900") is "700,300,1000,600"
   TestAssert "one too tall for the room below the bar moves right only", \
         xtaClearRect("100,40,500,940", "100,40,500,940", tArea, tBar, tTools) is "234,40,634,940"
   TestAssert "one too wide for the room beside the palette moves down only", \
         xtaClearRect("20,60,1580,660", "20,60,1580,660", tArea, tBar, tTools) is "20,115,1580,715"
   TestAssert "palettes on another screen are not in its way", \
         xtaClearRect("1700,100,2100,400", "1700,100,2100,400", "1600,0,3200,1000", tBar, tTools) is "1700,100,2100,400"
   TestAssert "no screen, no move", xtaClearRect("100,100,500,400", "100,100,500,400", "0,0,0,0", tBar, tTools) is empty
   -- With no palettes on the screen (as in these tests) all of it is free
   TestAssert "the free part of the screen without the IDE", xtaFreeArea(tArea) is tArea
end TestANewStackIsClearOfTheIDEsPalettes

-- What the dialog of the next test said as it opened and closed
local sDialogSaid

on xtaTestDialogSaid pWhat
   put pWhat & return after sDialogSaid
end xtaTestDialogSaid

-- A dialog made with "create invisible stack" opens once (xtaOpenModal), as
-- a modal window, where it was put: it opened first as an ordinary window,
-- and again as a modal one, over the defaultStack's window
on TestADialogOpensOnceWhereItWasPut
   -- (on a phone a stack fills the screen, whatever its rect is set to)
   TestSkipIf "mobile"
   put empty into sDialogSaid
   create stack "xtaTestUnderDialog"
   set the rect of stack "xtaTestUnderDialog" to 20,40,120,140
   create invisible stack "xtaTestDialog"
   set the destroyStack of stack "xtaTestDialog" to true
   set the rect of stack "xtaTestDialog" to 300,200,700,500
   set the script of stack "xtaTestDialog" to "on openStack" & return & \
         "   dispatch " & quote & "xtaTestDialogSaid" & quote & " to " & the long id of me & " with " & quote & "open" & quote & " && the mode of me && the destroyStack of me && the rect of me" & return & \
         "   send " & quote & "xtaTestDialogClose" & quote & " to me in 50 milliseconds" & return & "end openStack" & return & \
         "on xtaTestDialogClose" & return & "   set the destroyStack of me to false" & return & "   close me" & return & "end xtaTestDialogClose" & return & "on closeStack" & return & \
         "   dispatch " & quote & "xtaTestDialogSaid" & quote & " to " & the long id of me & " with " & quote & "close" & quote & return & "end closeStack"
   set the defaultStack to "xtaTestUnderDialog"
   xtaOpenModal "xtaTestDialog"
   TestDiagnostic sDialogSaid
   TestAssert "it opened once, as a modal window, where it was put, and closed once", \
         sDialogSaid is ("open 5 true 300,200,700,500" & return & "close" & return)
   delete stack "xtaTestDialog"
   delete stack "xtaTestUnderDialog"
   TestAssert "no such stack: nothing happens", there is not a stack "xtaTestNoDialog"
   xtaOpenModal "xtaTestNoDialog"
end TestADialogOpensOnceWhereItWasPut

--------------------------------------------------------------------------------
-- Which stacks are the IDE's own (xtaBuildIsIDEStack), and the stack a
-- tool names (xtaTargetStack)

-- A stand-in for an IDE that says where its own folders are, under
-- pFolder, as the real one does (revEnvironmentToolsetPath and the rest),
-- which libraries it loaded, and which names its own rule knows
private command TestStartIDEStandIn pFolder
   local tStub, tName
   repeat for each item tName in "Toolset,Plugins,Extensions,Documentation,Preferences"
      put "function revEnvironment" & tName & "Path" & return & "return `" & pFolder & "/ide/" & tName & "`" & return & \
            "end revEnvironment" & tName & "Path" & return after tStub
   end repeat
   replace "revEnvironmentPreferencesPath" with "revEnvironmentUserPreferencesPath" in tStub
   replace "/ide/Preferences" with "/prefs" in tStub
   put "function revInternal__ListLoadedLibraries" & return & "return `revTestLoadedLibrary`" & return & \
         "end revInternal__ListLoadedLibraries" & return & \
         "function revIDEStackNameIsIDEStack pName" & return & "return pName is `Test Card Navigator` or pName begins with `rev`" & return & \
         "end revIDEStackNameIsIDEStack" & return after tStub
   replace "`" with quote in tStub
   create invisible stack "xtaTestIDEFolders"
   set the script of stack "xtaTestIDEFolders" to tStub
   start using stack "xtaTestIDEFolders"
   -- (worked out again, now that there is an IDE to ask)
   xtaBuildTestOnlyIDEFolders empty
end TestStartIDEStandIn

-- A stack named pName, saved as a file in pFolder (made if need be) when
-- one is given: its long id
private function TestStackIn pName, pFolder
   local tPart, tPath
   create invisible stack pName
   if pFolder is not empty then
      set the itemDelimiter to slash
      repeat with tPart = 2 to the number of items of pFolder
         put item 1 to tPart of pFolder into tPath
         if there is not a folder tPath then
            create folder tPath
         end if
      end repeat
      save stack pName as (pFolder & "/" & pName & ".livecode")
   end if
   return the long id of stack pName
end TestStackIn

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

-- Without an IDE to ask, the names and the mark decide, as they always
-- did: nothing is known of the IDE's folders, so a stack named "rev..."
-- is the IDE's wherever it is saved
on TestIDEStacksByNameAndMark
   local tFolder, tName, tStack
   put specialFolderPath("temporary") & "/xtatest-ide-" & the milliseconds & "-" & random(100000) into tFolder
   repeat for each item tName in "Message Box,Answer Dialog,Ask Dialog,Home,com.livecode.xtatest,org.openxtalk.xtatest,revXtaTestSaved"
      put TestStackIn(tName, tFolder & "/Named") into tStack
      TestAssert tName && "is the IDE's by its name", xtaBuildIsIDEStack(tStack) is true
   end repeat
   put TestStackIn("revXtaTestNew", empty) into tStack
   TestAssert "a stack named rev... and never saved is the IDE's", xtaBuildIsIDEStack(tStack) is true
   put TestStackIn("xtaTestPlain", tFolder & "/Documents") into tStack
   TestAssert "a stack of the user's is not", xtaBuildIsIDEStack(tStack) is false
   put TestStackIn("xtaTestPlainSub", empty) into tStack
   set the mainStack of stack "xtaTestPlainSub" to "xtaTestPlain"
   put the long id of stack "xtaTestPlainSub" of stack "xtaTestPlain" into tStack
   TestAssert "nor is its substack", xtaBuildIsIDEStack(tStack) is false
   set the _ideoverride of tStack to true
   TestAssert "a substack with the IDE's mark is the IDE's", xtaBuildIsIDEStack(tStack) is true
   set the _ideoverride of tStack to false
   set the _ideoverride of stack "xtaTestPlain" to true
   TestAssert "a stack with the IDE's mark is the IDE's", xtaBuildIsIDEStack(the long id of stack "xtaTestPlain") is true
   TestAssert "and so is its substack", xtaBuildIsIDEStack(tStack) is true
   put TestStackIn("xtaTestOfAnswer", empty) into tStack
   set the mainStack of stack "xtaTestOfAnswer" to "Answer Dialog"
   TestAssert "a substack of a stack of the IDE's is the IDE's", xtaBuildIsIDEStack(the long id of stack "xtaTestOfAnswer") is true
   TestAssert "the user's folder is not taken for the IDE's", xtaBuildIsIDEFile(tFolder & "/Documents/x.livecode") is false and xtaBuildIsIDEFile(empty) is false
   repeat for each item tName in "Message Box,Answer Dialog,Ask Dialog,Home,com.livecode.xtatest,org.openxtalk.xtatest,revXtaTestSaved,revXtaTestNew,xtaTestPlain"
      delete stack tName
   end repeat
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestIDEStacksByNameAndMark

-- With an IDE that says where its folders are: a stack saved in one of
-- them is the IDE's whatever its name; the user's own folders, and the
-- IDE's examples, are not; and a stack named "rev..." is the user's when
-- its file is outside them all
on TestIDEStacksByTheIDEsFolders
   local tFolder, tName, tStack
   put specialFolderPath("temporary") & "/xtatest-ide-" & the milliseconds & "-" & random(100000) into tFolder
   TestStartIDEStandIn tFolder
   repeat for each item tName in "Toolset/palettes/tools,Toolset/libraries,Plugins,Extensions/some.kit,Documentation"
      put TestStackIn("xtaTestIn" & the number of chars of tName, tFolder & "/ide/" & tName) into tStack
      TestAssert "a stack saved in the IDE's" && tName && "is the IDE's", xtaBuildIsIDEStack(tStack) is true
      delete stack ("xtaTestIn" & the number of chars of tName)
   end repeat
   repeat for each item tName in "Documents,user/Plugins,user/Extensions,ide/Resources/Examples,ide/ToolsetNot,prefs"
      put TestStackIn("xtaTestOut" & the number of chars of tName, tFolder & "/" & tName) into tStack
      TestAssert "a stack saved in" && tName && "is the user's", xtaBuildIsIDEStack(tStack) is false
      delete stack ("xtaTestOut" & the number of chars of tName)
   end repeat
   -- The name "rev...": the file decides
   put TestStackIn("Revenue Tracker", tFolder & "/Documents") into tStack
   TestAssert "a Revenue Tracker among the user's documents is theirs", xtaBuildIsIDEStack(tStack) is false
   set the _ideoverride of tStack to true
   TestAssert "even with the mark the IDE gives it for its name when it opens", xtaBuildIsIDEStack(tStack) is false
   put TestStackIn("revXtaTestSub", empty) into tStack
   set the mainStack of stack "revXtaTestSub" to "Revenue Tracker"
   TestAssert "and so is its substack named rev...", xtaBuildIsIDEStack(the long id of stack "revXtaTestSub" of stack "Revenue Tracker") is false
   put TestStackIn("revXtaTestNew", empty) into tStack
   TestAssert "one never saved is the IDE's", xtaBuildIsIDEStack(tStack) is true
   put TestStackIn("revXtaTestPalette", tFolder & "/ide/Toolset/palettes") into tStack
   TestAssert "one in the IDE's Toolset is the IDE's", xtaBuildIsIDEStack(tStack) is true
   put TestStackIn("revXtaTestPreferences", tFolder & "/prefs") into tStack
   TestAssert "one kept with the IDE's preferences is the IDE's", xtaBuildIsIDEStack(tStack) is true
   put TestStackIn("revTestLoadedLibrary", tFolder & "/Documents") into tStack
   TestAssert "one the IDE loaded as a library is the IDE's", xtaBuildIsIDEStack(tStack) is true
   -- The IDE's own rule, for its windows on no list here
   put TestStackIn("Test Card Navigator", tFolder & "/Documents") into tStack
   TestAssert "a stack the IDE's own rule knows is the IDE's", xtaBuildIsIDEStack(tStack) is true
   -- Names of files differ by case on Linux only
   put TestStackIn("xtaTestCase", tFolder & "/Documents") into tStack
   xtaBuildTestOnlyIDEFolders toUpper(tFolder & "/Documents")
   if the platform is "Win32" or the platform is "MacOS" then
      TestAssert "a folder is the same whatever its case", xtaBuildIsIDEStack(tStack) is true
   else
      TestAssert "a folder of another case is another folder", xtaBuildIsIDEStack(tStack) is false
   end if
   xtaBuildTestOnlyIDEFolders tFolder & "/Documents/"
   TestAssert "a folder given with a slash at its end is the same folder", xtaBuildIsIDEStack(tStack) is true
   xtaBuildTestOnlyIDEFolders tFolder & "/Docu"
   TestAssert "a folder whose name only begins the same is not", xtaBuildIsIDEStack(tStack) is false
   repeat for each item tName in "Revenue Tracker,revXtaTestNew,revXtaTestPalette,revXtaTestPreferences,revTestLoadedLibrary,Test Card Navigator,xtaTestCase"
      delete stack tName
   end repeat
   stop using stack "xtaTestIDEFolders"
   delete stack "xtaTestIDEFolders"
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestIDEStacksByTheIDEsFolders

-- An IDE that cannot say where its Toolset or its preferences are (an
-- older one of another xTalk's): the folder that holds its stack Home is
-- its own, and a stack named "rev..." stays the IDE's wherever it is
on TestIDEStacksWhenTheIDECannotBeAsked
   local tFolder, tStack
   put specialFolderPath("temporary") & "/xtatest-ide-" & the milliseconds & "-" & random(100000) into tFolder
   xtaBuildTestOnlyIDEFolders empty
   put TestStackIn("Home", tFolder & "/ide/Toolset") into tStack
   xtaBuildTestOnlyIDEFolders empty
   put TestStackIn("xtaTestBesideHome", tFolder & "/ide/Toolset") into tStack
   TestAssert "a stack saved beside Home is the IDE's", xtaBuildIsIDEStack(tStack) is true
   put TestStackIn("xtaTestElsewhere", tFolder & "/Documents") into tStack
   TestAssert "one saved elsewhere is the user's", xtaBuildIsIDEStack(tStack) is false
   put TestStackIn("Revenue Tracker", tFolder & "/Documents") into tStack
   TestAssert "one named rev... is the IDE's, as before", xtaBuildIsIDEStack(tStack) is true
   delete stack "Home"
   delete stack "xtaTestBesideHome"
   delete stack "xtaTestElsewhere"
   delete stack "Revenue Tracker"
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestIDEStacksWhenTheIDECannotBeAsked

-- A stack that a tool names is looked for among the stacks in memory, by
-- its name as the engine reads one or by its file. A stack file that is
-- not in memory was loaded at the mention of its path; now it is loaded
-- only once the user has said so, and the assistant's tools, which have no
-- such question, say that the file is the user's to open
on TestAToolsStackIsFoundInMemoryAndNoFileIsLoadedUnasked
   local tFolder, tStack, tOther, tSub, tTarget, tFile, tPlan, tRun, tOldFolder
   put TestRealTemporary() & "/xtatest-target-" & the milliseconds & "-" & random(100000) into tFolder
   put TestUserStack() into tStack
   put TestStackIn("xtaTestSaved", tFolder) into tOther
   put tFolder & "/xtaTestSaved.livecode" into tFile
   create invisible stack "xtaTestSub"
   set the mainStack of stack "xtaTestSub" to "xtaTestSaved"
   put the long id of stack "xtaTestSub" of stack "xtaTestSaved" into tSub
   put the long id of stack "xtaTestSaved" into tOther

   put xtaTargetStack("xtaTestSaved", tStack) into tTarget
   TestAssert "another stack in memory, by its name", tTarget["stack"] is tOther and tTarget["problem"] is empty
   put xtaTargetStack("XTATESTSAVED", tStack) into tTarget
   TestAssert "in any case", tTarget["stack"] is tOther
   put xtaTargetStack("stack" && quote & "xtaTestSaved" & quote, tStack) into tTarget
   TestAssert "with stack and quotes about it", tTarget["stack"] is tOther
   put xtaTargetStack(tFile, tStack) into tTarget
   TestAssert "by its file, when it is in memory", tTarget["stack"] is tOther and tTarget["file"] is empty
   put xtaTargetStack("xtaTestSub", tStack) into tTarget
   TestAssert "a substack of another main stack", tTarget["stack"] is tSub
   put xtaTargetStack("xtaTestNobody", tStack) into tTarget
   TestAssert "a name no stack has", tTarget["stack"] is empty and tTarget["problem"] contains "There is no stack named"
   put xtaTargetStack(empty, tStack) into tTarget
   TestAssert "no name: the stack the user works on", tTarget["stack"] is tStack

   -- The file, once its stack has left memory
   delete stack "xtaTestSaved"
   TestAssert "the file is there and its stack is not in memory", there is a file tFile and "xtaTestSaved" is not among the lines of the mainStacks
   put xtaTargetStack(tFile, tStack) into tTarget
   TestDiagnostic tTarget["problem"]
   TestAssert "a stack file not in memory is not loaded", tTarget["stack"] is empty and "xtaTestSaved" is not among the lines of the mainStacks
   TestAssert "the tool says that it is the user's to open, and names it", tTarget["problem"] contains "is not open" \
         and tTarget["problem"] contains tFile and tTarget["file"] is tFile
   put TestPlan("{`stack`:`" & tFile & "`,`changes`:[{`action`:`create`,`kind`:`button`}]}", tStack) into tPlan
   TestAssert "nor by a batch of changes", tPlan["ok"] is false and tPlan["problems"] contains "is not open" \
         and "xtaTestSaved" is not among the lines of the mainStacks
   put TestRunPlan("{`where`:`stack`,`stack`:`" & tFile & "`,`code`:`put 1`}", tStack) into tRun
   TestAssert "nor by a run on a stack", tRun["ok"] is false and tRun["problems"] contains "is not open" \
         and "xtaTestSaved" is not among the lines of the mainStacks
   -- The engine looked for a name in the current folder too
   put the defaultFolder into tOldFolder
   set the defaultFolder to tFolder
   put xtaTargetStack("xtaTestSaved", tStack) into tTarget
   set the defaultFolder to tOldFolder
   TestAssert "a name alone is not looked for on the disk", tTarget["stack"] is empty and tTarget["problem"] contains "There is no stack named" \
         and "xtaTestSaved" is not among the lines of the mainStacks

   -- Once the user said so (the bridge asks them)
   xtaBuildAllowStackFile tFile
   put xtaTargetStack(tFile, tStack) into tTarget
   TestAssert "a file the user allowed is loaded", tTarget["problem"] is empty and "xtaTestSaved" is among the lines of the mainStacks \
         and the short name of tTarget["stack"] is "xtaTestSaved"
   delete stack "xtaTestSaved"
   xtaBuildTestOnlyStackFileRule empty
   put xtaTargetStack(tFile, tStack) into tTarget
   TestAssert "and what was allowed is forgotten with the tests' rule", tTarget["stack"] is empty and tTarget["file"] is tFile
   TestDeleteFolder tFolder
end TestAToolsStackIsFoundInMemoryAndNoFileIsLoadedUnasked

-- Two main stacks may each have a substack of one name, and the name alone
-- reached only one of them: "Sub of Main" names the other
on TestASubstackIsNamedWithItsMainStack
   local tOne, tTwo, tSubOne, tSubTwo, tTarget, tTale
   put TestNewStack("xtaTestOne") into tOne
   put TestNewStack("xtaTestTwo") into tTwo
   create invisible stack "xtaTestPrefs"
   set the mainStack of stack "xtaTestPrefs" to "xtaTestOne"
   create invisible stack "xtaTestPrefsToo"
   set the mainStack of stack "xtaTestPrefsToo" to "xtaTestTwo"
   set the name of stack "xtaTestPrefsToo" of stack "xtaTestTwo" to "xtaTestPrefs"
   put the long id of stack "xtaTestPrefs" of stack "xtaTestOne" into tSubOne
   put the long id of stack "xtaTestPrefs" of stack "xtaTestTwo" into tSubTwo
   TestAssert "two substacks of one name", tSubOne is not tSubTwo and the substacks of tOne is "xtaTestPrefs" and the substacks of tTwo is "xtaTestPrefs"

   put xtaTargetStack("xtaTestPrefs of xtaTestTwo", tOne) into tTarget
   TestAssert "Sub of Main names the substack of the other main stack", tTarget["stack"] is tSubTwo and tTarget["problem"] is empty
   put xtaTargetStack("xtaTestPrefs of xtaTestOne", tTwo) into tTarget
   TestAssert "and of the first", tTarget["stack"] is tSubOne
   put xtaTargetStack(quote & "xtaTestPrefs" & quote && "of" && quote & "xtaTestTwo" & quote, tOne) into tTarget
   TestAssert "with the names in quotes", tTarget["stack"] is tSubTwo
   put xtaTargetStack("stack" && quote & "xtaTestPrefs" & quote && "of stack" && quote & "xtaTestTwo" & quote, tOne) into tTarget
   TestAssert "as a reference is written", tTarget["stack"] is tSubTwo
   put xtaTargetStack("xtaTestPrefs of xtaTestTwo", empty) into tTarget
   TestAssert "with no stack worked on", tTarget["stack"] is tSubTwo
   -- A name alone, as before
   put xtaTargetStack("xtaTestPrefs", tOne) into tTarget
   TestAssert "a name alone is the substack of the stack worked on", tTarget["stack"] is tSubOne
   put xtaTargetStack("xtaTestPrefs", tTwo) into tTarget
   TestAssert "whichever that is", tTarget["stack"] is tSubTwo
   put xtaTargetStack("xtaTestTwo", tOne) into tTarget
   TestAssert "a main stack by its name", tTarget["stack"] is tTwo
   -- What is not there
   put xtaTargetStack("xtaTestNobody of xtaTestTwo", tOne) into tTarget
   TestAssert "a substack the main stack does not have", tTarget["stack"] is empty and tTarget["problem"] contains "There is no stack named"
   put xtaTargetStack("xtaTestPrefs of xtaTestNobody", tOne) into tTarget
   TestAssert "a main stack that is not there", tTarget["stack"] is empty and tTarget["problem"] contains "There is no stack named"
   -- A stack whose own name has " of " in it
   put TestNewStack("xtaTest Tale of xtaTestTwo") into tTale
   put xtaTargetStack("xtaTest Tale of xtaTestTwo", tOne) into tTarget
   TestAssert "a stack whose name holds of is found by its name", tTarget["stack"] is tTale
end TestASubstackIsNamedWithItsMainStack

--------------------------------------------------------------------------------
-- Undo, the journal and checkpoints: what a review found, one test for each
-- fault (the stack an entry changed is renamed, saved as another file or
-- closed; the user works on after a later entry; a delete the engine
-- refuses; a run's undo; shared groups; running scripts; properties the
-- engine does not list; layers and behaviors)

-- Undo asks about what the user changed after a later entry was made too.
-- (An earlier entry's objects were compared only as they were when the
-- next entry was applied, so an hour of work after it went without a
-- question.)
on TestUndoAsksAboutAnEditAfterALaterEntry
   local tStack, tFirst, tSecond, tUndone, tGo, tEntries
   put TestUserStack() into tStack
   put the long id of button "Go" of card 1 of tStack into tGo
   -- Entry 1 changes the script of button "Go" and makes a button and a
   -- group; entry 2 makes another button, and one in the group
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & the id of tGo & ",`script`:`on mouseUp\n   beep 2\nend mouseUp`,`properties`:{`label`:`By the model`}}," & \
         "{`action`:`create`,`kind`:`button`,`name`:`Made1`}," & \
         "{`action`:`create`,`kind`:`group`,`name`:`Panel`}]}", tStack)) into tFirst
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Made2`}," & \
         "{`action`:`create`,`kind`:`button`,`name`:`InPanel`,`group`:" & the id of group "Panel" of card 1 of tStack & "}]}", tStack)) into tSecond
   TestDiagnostic tFirst["error"] & tSecond["error"]
   TestAssert "two entries", tFirst["entry"] is 1 and tSecond["entry"] is 2
   -- The user now works on what entry 1 changed and made
   set the script of tGo to "on mouseUp" & return & "   -- an hour of the user's work" & return & "end mouseUp"
   set the script of button "Made1" of card 1 of tStack to "on mouseUp" & return & "   -- the user's handler" & return & "end mouseUp"
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic "changed:" && tUndone["changed"]
   TestAssert "undo asks, and nothing is undone", tUndone["ok"] is false and tUndone["undone"] is empty
   TestAssert "it names the changed object", tUndone["changed"] contains (quote & "Go" & quote)
   TestAssert "and the object made", tUndone["changed"] contains (quote & "Made1" & quote)
   TestAssert "but not what the later entry made, nor the group it added to", not (tUndone["changed"] contains "Made2") \
         and not (tUndone["changed"] contains "Panel")
   TestAssert "the user's script is still there", the script of tGo contains "an hour of the user's work"
   TestAssert "and the button made", there is a button "Made1" of card 1 of tStack
   put xtaBuildEntries() into tEntries
   TestAssert "both entries are still applied", tEntries[1]["state"] is "applied" and tEntries[2]["state"] is "applied"
   -- Undo All asks the same
   put xtaBuildUndoAll(false) into tUndone
   TestAssert "undo all asks too", tUndone["ok"] is false and tUndone["changed"] contains (quote & "Go" & quote)
   put xtaBuildUndo(1, true) into tUndone
   TestAssert "undone when the user says so", tUndone["ok"] is true and there is not a button "Made1" of card 1 of tStack \
         and the script of tGo contains "beep" and not (the script of tGo contains "beep 2")
end TestUndoAsksAboutAnEditAfterALaterEntry

-- What the user adds to a group an earlier entry made is asked about too,
-- when a later entry added to it as well; and nothing is asked when the
-- user changed nothing, whatever the later entries touched
on TestUndoAsksOnlyAboutWhatTheUserChanged
   local tStack, tDump, tApplied, tUndone, tGroup
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`group`,`name`:`Panel`,`ref`:`p`}," & \
         "{`action`:`create`,`kind`:`button`,`name`:`One`,`group`:`p`}," & \
         "{`action`:`create`,`kind`:`card`,`name`:`Third`}," & \
         "{`action`:`set`,`object`:" & the id of field "Notes" of card 1 of tStack & ",`properties`:{`text`:`by the model`}}]}", tStack)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "the first applied", tApplied["ok"] is true
   put the long id of group "Panel" of card 1 of tStack into tGroup
   -- A later entry adds to the group and the card the first made
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Two`,`group`:" & the id of tGroup & "}," & \
         "{`action`:`create`,`kind`:`field`,`name`:`OnThird`,`card`:`Third`}]}", tStack)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "the second applied", tApplied["ok"] is true
   -- The user adds a field of their own to the group the first entry made
   create field "Mine" in tGroup
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic "changed:" && tUndone["changed"]
   TestAssert "undo asks about the group the user added to", tUndone["ok"] is false and tUndone["changed"] contains "Panel"
   TestAssert "and the user's field is still there", there is a field "Mine" of tGroup
   -- With the user's field gone again nothing is changed. A third entry
   -- changes the stack itself, moves the group and deletes a control
   delete field "Mine" of tGroup
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`title`:`Titled`},`custom_properties`:{`cVersion`:3}}," & \
         "{`action`:`set`,`object`:" & the id of tGroup & ",`properties`:{`loc`:[150,200]}}," & \
         "{`action`:`delete`,`object`:" & the id of button "Go" of card 1 of tStack & "}]}", tStack)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "the third applied", tApplied["ok"] is true
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "nothing changed, so undone without asking" & TestWhy(tUndone["error"] & return & tUndone["changed"]), tUndone["ok"] is true
   TestAssertSameDump "the stack is as it was", tDump, xtaStackDump(tStack)
end TestUndoAsksOnlyAboutWhatTheUserChanged

-- A stand-in for the IDE's backscript, which counts the reloadStack
-- messages the engine sends when a file is read whose stack is in memory
-- under another file: in the IDE each one is a question whether to purge
-- the open stack
private command TestCatchReloads
   create invisible stack "xtaTestBack"
   set the script of stack "xtaTestBack" to "local sSeen" & return & "on reloadStack pName, pFile" & return & \
         "add 1 to sSeen" & return & "end reloadStack" & return & \
         "function xtaTestReloads" & return & "return sSeen + 0" & return & "end xtaTestReloads"
   insert the script of stack "xtaTestBack" into back
end TestCatchReloads

-- The user renames a stack never saved, whose long id is its name: undo
-- no longer answers "undone" with nothing undone and the entry spent. It
-- says that the stack is not there under its name and keeps the entry, and
-- once told of the new name (xtaBuildStackRenamed) it undoes as before
on TestUndoAfterTheUserRenamesTheStack
   local tStack, tApplied, tUndone, tEntries
   put TestUserStack() into tStack
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`A1`}," & \
         "{`action`:`set`,`object`:" & the id of field "Notes" of card 1 of tStack & ",`properties`:{`text`:`by the model`}}]}", tStack)) into tApplied
   TestAssert "applied", tApplied["ok"] is true
   set the name of stack kUserStack to "xtaRenamedByUser"
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "undo says it could not, and why", tUndone["ok"] is false and tUndone["undone"] is empty \
         and tUndone["error"] contains kUserStack and tUndone["error"] contains "not open any more"
   put xtaBuildEntries() into tEntries
   TestAssert "the entry is still applied", tEntries[1]["state"] is "applied"
   TestAssert "and nothing was undone", there is a button "A1" of card 1 of stack "xtaRenamedByUser"
   -- Told of the new name, the journal follows
   xtaBuildStackRenamed kUserStack, "xtaRenamedByUser"
   put xtaBuildEntries() into tEntries
   TestAssert "the journal names the stack as it is named now", tEntries[1]["main"] is "xtaRenamedByUser"
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone", tUndone["ok"] is true
   TestAssert "the button is gone and the field as it was", there is not a button "A1" of card 1 of stack "xtaRenamedByUser" \
         and field "Notes" of card 1 of stack "xtaRenamedByUser" is "hello"
   TestAssert "the stack keeps the user's name", there is a stack "xtaRenamedByUser" and there is not a stack kUserStack
end TestUndoAfterTheUserRenamesTheStack

-- After Save As the ids an entry took name a file the stack no longer
-- has. The next batch and an undo read no old file (each read was a
-- reloadStack message: in the IDE, a question whether to purge the open
-- stack), and undo puts the stack back, in the file it has now
on TestUndoAfterSaveAs
   local tStack, tApplied, tUndone, tA, tB, tDump
   TestCatchReloads
   put TestUserStack() into tStack
   put specialFolderPath("temporary") & "/xtaTest-a-" & the milliseconds & ".livecode" into tA
   put specialFolderPath("temporary") & "/xtaTest-b-" & the milliseconds & ".livecode" into tB
   save tStack as tA
   put the long id of stack kUserStack into tStack
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Mine`}," & \
         "{`action`:`set`,`object`:" & the id of field "Notes" of card 1 of tStack & ",`properties`:{`text`:`by the model`}}," & \
         "{`action`:`delete`,`object`:" & the id of button "Go" of card 1 of tStack & "}]}", tStack)) into tApplied
   TestAssert "applied", tApplied["ok"] is true
   -- File > Save As (or the bridge's save_stack with a file)
   save stack kUserStack as tB
   put the long id of stack kUserStack into tStack
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Second`}]}", tStack)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "the next batch is applied", tApplied["ok"] is true
   TestAssert "and read no old file" && "(" & xtaTestReloads() && "reads)", xtaTestReloads() is 0
   put xtaBuildUndo(1, true) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "both undone", tUndone["ok"] is true and tUndone["undone"] is ("2" & return & "1" & return)
   TestAssert "with no old file read" && "(" & xtaTestReloads() && "reads)", xtaTestReloads() is 0
   TestAssert "what was made is gone", there is not a button "Mine" of card 1 of stack kUserStack \
         and there is not a button "Second" of card 1 of stack kUserStack
   TestAssert "what was changed and deleted is back", field "Notes" of card 1 of stack kUserStack is "hello" \
         and there is a button "Go" of card 1 of stack kUserStack
   TestAssert "the stack keeps the file it was saved as", the fileName of stack kUserStack is tB
   TestAssert "and is in memory once", the number of lines of the mainStacks is the number of lines of xtaTestUnique(the mainStacks)
   delete file tA
   delete file tB
end TestUndoAfterSaveAs

function xtaTestUnique pLines
   local tSeen, tLine, tList
   repeat for each line tLine in pLines
      if tSeen[tLine] is not true then
         put true into tSeen[tLine]
         put tLine & return after tList
      end if
   end repeat
   delete the last char of tList
   return tList
end xtaTestUnique

-- A stack that was closed takes its entries with it (xtaBuildStackGone,
-- which the bridge's close_stack calls): a new stack of the same name is
-- not undone into
on TestEntriesOfAClosedStackAreNotUndoneIntoANewOne
   local tStack, tApplied, tUndone, tEntries
   put TestNewStack("xtaTestUntitled") into tStack
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & the id of card 1 of tStack & ",`script`:`on openCard\n  beep\nend openCard`}," & \
         "{`action`:`create`,`kind`:`button`,`name`:`Old`}]}", tStack)) into tApplied
   TestAssert "applied", tApplied["ok"] is true
   lock messages
   delete stack "xtaTestUntitled"
   unlock messages
   xtaBuildStackGone "xtaTestUntitled"
   put xtaBuildEntries() into tEntries
   TestAssert "the entry is no longer applied", tEntries[1]["state"] is "closed"
   -- The user's new stack of the same name, with their own card script
   -- and a button that gets the ids the old ones had
   put TestNewStack("xtaTestUntitled") into tStack
   set the script of card 1 of tStack to "on openCard" & return & "  -- the user's own work" & return & "end openCard"
   create button "Users" in card 1 of tStack
   put xtaBuildUndoAll(true) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "there is nothing to undo", tUndone["ok"] is false and tUndone["undone"] is empty and tUndone["error"] contains "nothing to undo"
   put xtaBuildUndo(1, true) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "and that entry says why", tUndone["ok"] is false and tUndone["error"] contains "closed"
   TestAssert "the user's card script is theirs", the script of card 1 of tStack contains "the user's own work"
   TestAssert "and their button is still there", there is a button "Users" of card 1 of tStack
end TestEntriesOfAClosedStackAreNotUndoneIntoANewOne

-- A run that renames the stack it runs on (one never saved, whose long id
-- is its name) is still a run that can be undone: it threw after the code
-- had run, with no entry made. The entries before it follow the new name.
on TestARunThatRenamesItsStack
   local tStack, tApplied, tRan, tUndone, tError, tEntries
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Before`}]}", tStack)) into tApplied
   TestAssert "a change before the run", tApplied["ok"] is true
   try
      put xtaRunCode(TestRunPlan("{`code`:`set the name of this stack to \`xtaRenamedInRun\`\nput 5 into field \`Notes\``,`where`:`stack`}", tStack)) into tRan
   catch tError
      TestDiagnostic "xtaRunCode threw:" && tError
   end try
   TestDiagnostic tRan["text"]
   TestAssert "the run is answered for", tError is empty and tRan["ok"] is true
   TestAssert "the stack has its new name", there is a stack "xtaRenamedInRun" and there is not a stack kUserStack
   put xtaBuildEntries() into tEntries
   TestAssert "the run is in the journal, under the new name", tRan["entry"] is 2 and tEntries[2]["kind"] is "run" \
         and tEntries[2]["main"] is "xtaRenamedInRun"
   TestAssert "and the entry before it follows", tEntries[1]["main"] is "xtaRenamedInRun"
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "both are undone", tUndone["ok"] is true and tUndone["undone"] is ("2" & return & "1" & return)
   TestAssert "the field is as it was, and the button gone", field "Notes" of card 1 of stack "xtaRenamedInRun" is "hello" \
         and there is not a button "Before" of card 1 of stack "xtaRenamedInRun"
   TestAssert "the stack is still unsaved", the fileName of stack "xtaRenamedInRun" is empty
end TestARunThatRenamesItsStack

-- The library asks the IDE, once it has an entry, to say when a stack is
-- taken out of memory or renamed, and follows what it is told: a stack the
-- user renames in the IDE can still be undone, and the entries of one the
-- user closes there are closed with it. The IDE is a stand-in here that
-- records what it was asked; its two messages are sent as it sends them.
on TestTheIDETellsTheJournalOfAStackClosedOrRenamed
   local tStack, tApplied, tEntries, tUndone
   create invisible stack "xtaTestBack"
   set the script of stack "xtaTestBack" to "local sAsked" & return & "on revIDESubscribe pMessage" & return & \
         "put pMessage && the short name of the target & return after sAsked" & return & "end revIDESubscribe" & return & \
         "on revIDEUnsubscribe pMessage" & return & \
         "put " & quote & "not" & quote & " && pMessage && the short name of the target & return after sAsked" & return & "end revIDEUnsubscribe" & return & \
         "function xtaTestAsked" & return & "return sAsked" & return & "end xtaTestAsked"
   insert the script of stack "xtaTestBack" into back
   put TestUserStack() into tStack
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`A1`}]}", tStack)) into tApplied
   TestAssert "applied", tApplied["ok"] is true
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`A2`}]}", tStack)) into tApplied
   TestDiagnostic xtaTestAsked()
   TestAssert "the IDE is asked about both, once", xtaTestAsked() is ("ideDestroyStack" && kBuild & return & "ideNameChanged" && kBuild & return)

   -- The user renames the stack: the IDE passes the nameChanged on
   set the name of stack kUserStack to "xtaRenamedInIDE"
   dispatch "ideNameChanged" to stack kBuild with ("stack" && quote & kUserStack & quote), ("stack" && quote & "xtaRenamedInIDE" & quote), \
         the long id of stack "xtaRenamedInIDE"
   -- A control renamed is nothing to the journal
   dispatch "ideNameChanged" to stack kBuild with ("button" && quote & "A1" & quote), ("button" && quote & "A9" & quote), \
         the long id of button "A1" of card 1 of stack "xtaRenamedInIDE"
   put xtaBuildEntries() into tEntries
   TestAssert "the entries follow the new name", tEntries[1]["main"] is "xtaRenamedInIDE" and tEntries[2]["main"] is "xtaRenamedInIDE"
   put xtaBuildUndo(2, false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "and can be undone there", tUndone["ok"] is true and there is not a button "A2" of card 1 of stack "xtaRenamedInIDE" \
         and there is a button "A1" of card 1 of stack "xtaRenamedInIDE"

   -- The user closes it and it leaves memory: the IDE says so
   lock messages
   delete stack "xtaRenamedInIDE"
   unlock messages
   dispatch "ideDestroyStack" to stack kBuild with ("stack" && quote & "xtaRenamedInIDE" & quote)
   put xtaBuildEntries() into tEntries
   TestAssert "the entry still applied is closed", tEntries[1]["state"] is "closed" and tEntries[2]["state"] is "undone"
   put xtaBuildUndoAll(true) into tUndone
   TestAssert "and there is nothing to undo", tUndone["ok"] is false and tUndone["error"] contains "nothing to undo"

   xtaBuildCleanup
   TestAssert "turning off stops the asking", xtaTestAsked() ends with ("not ideDestroyStack" && kBuild & return & "not ideNameChanged" && kBuild & return)
end TestTheIDETellsTheJournalOfAStackClosedOrRenamed

-- A substack renamed is followed too, and one deleted alone takes the
-- entries made in it and leaves those of its main stack
on TestTheIDETellsTheJournalOfASubstack
   local tStack, tSub, tApplied, tEntries, tUndone
   put TestUserStack() into tStack
   create invisible stack "xtaTestSub"
   set the mainStack of stack "xtaTestSub" to kUserStack
   put the long id of stack "xtaTestSub" into tSub
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`InMain`}]}", tStack)) into tApplied
   TestAssert "applied to the main stack", tApplied["ok"] is true
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`InSub`}]}", tSub)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "applied to the substack", tApplied["ok"] is true and there is a button "InSub" of card 1 of stack "xtaTestSub"
   set the name of stack "xtaTestSub" to "xtaTestSubNew"
   dispatch "ideNameChanged" to stack kBuild with ("stack" && quote & "xtaTestSub" & quote), ("stack" && quote & "xtaTestSubNew" & quote), \
         the long id of stack "xtaTestSubNew"
   put xtaBuildUndo(2, false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "what was made in the renamed substack is undone", tUndone["ok"] is true \
         and there is not a button "InSub" of card 1 of stack "xtaTestSubNew"
   put the long id of stack "xtaTestSubNew" into tSub
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`InSubAgain`}]}", tSub)) into tApplied
   TestAssert "applied to the substack again", tApplied["ok"] is true
   lock messages
   delete stack "xtaTestSubNew"
   unlock messages
   dispatch "ideDestroyStack" to stack kBuild with tSub
   put xtaBuildEntries() into tEntries
   TestAssert "the substack's entry is closed, the main stack's is not", tEntries[3]["state"] is "closed" and tEntries[1]["state"] is "applied"
end TestTheIDETellsTheJournalOfASubstack

-- A batch checked before the stack was saved as another file is not
-- applied through the ids it took: it is refused, and nothing reads the
-- old file
on TestABatchCheckedBeforeSaveAsIsRefused
   local tStack, tA, tB, tPlan, tApplied
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put the tempName & "-a.livecode" into tA
   put the tempName & "-b.livecode" into tB
   save stack kUserStack as tA
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Late`}]}", the long id of stack kUserStack) into tPlan
   TestAssert "checked", tPlan["ok"] is true
   save stack kUserStack as tB
   TestCatchReloads
   put xtaBuildApply(tPlan) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "refused, with what to do", tApplied["ok"] is false and tApplied["error"] contains "saved as another file" \
         and tApplied["error"] contains "send the batch again"
   TestAssert "the old file was not read", xtaTestReloads() is 0
   TestAssert "nothing was made", there is not a button "Late" of card 1 of stack kUserStack
   delete file tA
   delete file tB
end TestABatchCheckedBeforeSaveAsIsRefused

-- For the tests below that plan or undo while a handler of the stack waits
local sLate

-- A delete that the engine refuses is taken back without a second copy of
-- the object: the step, with its copy, was recorded before the delete, so
-- the rollback copied the object in again beside itself (2 cards became
-- 3). Here the batch itself sets cantDelete, so the check lets it by.
on TestARefusedDeleteLeavesNoSecondCopy
   local tStack, tCard, tDump, tApplied
   put TestUserStack() into tStack
   put the id of card 2 of tStack into tCard
   put xtaStackDump(tStack) into tDump
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & tCard & ",`properties`:{`cantDelete`:true}}," & \
         "{`action`:`delete`,`object`:" & tCard & "}]}", tStack)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "the batch fails as a whole", tApplied["ok"] is false and tApplied["error"] contains "Nothing was changed"
   -- (the copy is set not to be deleted too: it stayed, and its error, with
   -- the library's own stack in it, was the one given)
   TestAssert "the error names what was refused, not its copy", tApplied["error"] contains kUserStack and not (tApplied["error"] contains kHoldStack)
   TestAssert "and no copy is left", the number of cards of stack kHoldStack is 1
   TestAssert "and is taken back cleanly", not (tApplied["error"] contains "did not all work")
   TestAssert "the stack has its two cards", the number of cards of tStack is 2
   TestAssertSameDump "the stack is as it was", tDump, xtaStackDump(tStack)
   TestAssert "no entry is made", the number of elements of xtaBuildEntries() is 0
end TestARefusedDeleteLeavesNoSecondCopy

-- What the engine would refuse to delete is refused when the batch is
-- checked: a card or a group set not to be deleted, or that holds a group
-- that is
on TestADeleteOfWhatIsKeptIsRefusedWhenChecked
   local tStack, tPlan
   put TestUserStack() into tStack
   set the cantDelete of card 2 of tStack to true
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of card 2 of tStack & "}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a card set not to be deleted", tPlan["ok"] is false and tPlan["problems"] contains "cantDelete"
   set the cantDelete of group "Box" of card 1 of tStack to true
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of group "Box" of card 1 of tStack & "}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a group set not to be deleted", tPlan["ok"] is false and tPlan["problems"] contains "cantDelete"
   set the cantDelete of group "Box" of card 1 of tStack to false
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of group "Box" of card 1 of tStack & "}]}", tStack) into tPlan
   TestAssert "a group that is not kept is deleted as before", tPlan["ok"] is true
   create group "Inside" in group "Box" of card 1 of tStack
   set the cantDelete of it to true
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of group "Box" of card 1 of tStack & "}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a group that holds such a group", tPlan["ok"] is false and tPlan["problems"] contains "cantDelete" and tPlan["problems"] contains "Inside"
   set the cantDelete of card 2 of tStack to false
   create group "Kept" in card 2 of tStack
   set the cantDelete of it to true
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of card 2 of tStack & "}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a card that holds such a group", tPlan["ok"] is false and tPlan["problems"] contains "cantDelete" and tPlan["problems"] contains "Kept"
end TestADeleteOfWhatIsKeptIsRefusedWhenChecked

-- and a group or a card that holds a control whose handler is running:
-- the engine refuses to delete it then. Here the control's handler calls
-- the one that checks the batch, as a script paused in the debugger does.
on TestADeleteOfWhatHoldsARunningScriptIsRefused
   local tStack, tButton
   put TestUserStack() into tStack
   put the long id of button "Inner" of group "Box" of card 1 of tStack into tButton
   set the script of tButton to "on xtaTestCall pTo" & return & "dispatch " & quote & "xtaTestPlanDeletesNow" & quote & " to pTo" & return & "end xtaTestCall"
   put empty into sLate
   put tStack into sLate["stack"]
   dispatch "xtaTestCall" to tButton with the long id of me
   TestDiagnostic sLate["group"]["problems"]
   TestAssert "the batches were checked while the handler ran", sLate["done"] is true
   TestAssert "the group is refused", sLate["group"]["ok"] is false and sLate["group"]["problems"] contains "is running"
   TestAssert "the card is refused", sLate["card"]["ok"] is false and sLate["card"]["problems"] contains "is running"
   TestAssert "a control beside it is not", sLate["other"]["ok"] is true
end TestADeleteOfWhatHoldsARunningScriptIsRefused

on xtaTestPlanDeletesNow
   local tStack
   put sLate["stack"] into tStack
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of group "Box" of card 1 of tStack & "}]}", tStack) into sLate["group"]
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of card 1 of tStack & "}]}", tStack) into sLate["card"]
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of button "Go" of card 1 of tStack & "}]}", tStack) into sLate["other"]
   put true into sLate["done"]
end xtaTestPlanDeletesNow

-- A handler that itself waits is not among the engine's executionContexts,
-- so the check cannot see it: the engine then refuses the delete when the
-- batch is applied, and the batch is taken back without a second group
on TestADeleteRefusedWhileAHandlerWaitsIsTakenBack
   local tStack, tButton, tDump
   put TestUserStack() into tStack
   put the long id of button "Inner" of group "Box" of card 1 of tStack into tButton
   set the script of tButton to "on xtaTestWait" & return & "wait 600 milliseconds with messages" & return & "end xtaTestWait"
   put xtaStackDump(tStack) into tDump
   put empty into sLate
   put tStack into sLate["stack"]
   send "xtaTestDeleteWhileWaiting" to me in 100 milliseconds
   send "xtaTestWait" to tButton
   TestDiagnostic sLate["applied"]["error"]
   TestAssert "the batch was applied while the handler waited", sLate["done"] is true
   TestAssert "it fails as a whole", sLate["applied"]["ok"] is false and sLate["applied"]["error"] contains "Nothing was changed"
   TestAssert "and is taken back cleanly", not (sLate["applied"]["error"] contains "did not all work")
   TestAssert "there is one group, not two", the number of groups of card 1 of tStack is 1
   TestAssertSameDump "the stack is as it was", tDump, xtaStackDump(tStack)
end TestADeleteRefusedWhileAHandlerWaitsIsTakenBack

on xtaTestDeleteWhileWaiting
   local tStack
   put sLate["stack"] into tStack
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`New`}," & \
         "{`action`:`delete`,`object`:" & the id of group "Box" of card 1 of tStack & "}]}", tStack)) into sLate["applied"]
   put true into sLate["done"]
end xtaTestDeleteWhileWaiting

-- What a batch made is deleted by Undo, also when it was made as one not to
-- be deleted, or holds a group that is: the engine refused that, so the
-- batch could never be undone, and no batch before it either
on TestUndoDeletesWhatWasMadeToBeKept
   local tStack, tDump, tApplied, tUndone, tTry
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`group`,`name`:`Outer`,`ref`:`outer`,`properties`:{`cantDelete`:true}}," & \
         "{`action`:`create`,`kind`:`group`,`name`:`Inner2`,`group`:`outer`,`properties`:{`cantDelete`:true}}," & \
         "{`action`:`create`,`kind`:`card`,`name`:`Third`,`ref`:`third`,`properties`:{`cantDelete`:true}}," & \
         "{`action`:`create`,`kind`:`group`,`name`:`OnThird`,`card`:`third`,`properties`:{`cantDelete`:true}}]}", tStack)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "they are made", tApplied["ok"] is true and the cantDelete of group "Outer" of card 1 of tStack and the cantDelete of card "Third" of tStack
   put xtaBuildUndo(tApplied["entry"], true) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "Undo takes them away", tUndone["ok"] is true
   TestAssertSameDump "and the stack is as it was", tDump, xtaStackDump(tStack)

   -- A batch that fails is taken back in the same way
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`group`,`name`:`Outer`,`ref`:`outer`,`properties`:{`cantDelete`:true}}," & \
         "{`action`:`delete`,`object`:`outer`}]}", tStack)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "a batch that fails after making one", tApplied["ok"] is false and tApplied["error"] contains "Nothing was changed" \
         and not (tApplied["error"] contains "did not all work")
   TestAssertSameDump "leaves nothing behind", tDump, xtaStackDump(tStack)

   -- A stack made so
   repeat with tTry = 1 to 2
      put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`xtaTestKeptStack`,`properties`:{`cantDelete`:true}}]}", tStack)) into tApplied
      TestDiagnostic tApplied["error"]
      TestAssert "a stack is made", tApplied["ok"] is true and the cantDelete of stack "xtaTestKeptStack"
      TestAssert "and nothing it was tried on is left", there is not a stack (kStandInStack & "Stack")
      put xtaBuildUndo(tApplied["entry"], true) into tUndone
      TestDiagnostic tUndone["error"]
      TestAssert "Undo takes it away", tUndone["ok"] is true and there is not a stack "xtaTestKeptStack"
   end repeat
end TestUndoDeletesWhatWasMadeToBeKept

-- While its script runs the engine deletes nothing: what was made is left
-- as it was, set not to be deleted, and so is a shared group on a card
-- that goes
on TestUndoThatIsRefusedLeavesCantDelete
   local tStack, tButton, tShared, tApplied, tUndone
   put TestUserStack() into tStack
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`group`,`name`:`Outer`,`ref`:`outer`,`properties`:{`cantDelete`:true}}," & \
         "{`action`:`create`,`kind`:`button`,`name`:`Waits`,`group`:`outer`,`script`:`on xtaTestWait\nwait 600 milliseconds with messages\nend xtaTestWait`}]}", tStack)) into tApplied
   TestAssert "the group is made", tApplied["ok"] is true
   put the long id of button "Waits" of group "Outer" of card 1 of tStack into tButton
   put empty into sLate
   put tApplied["entry"] into sLate["entry"]
   send "xtaTestUndoWhileWaiting" to me in 100 milliseconds
   send "xtaTestWait" to tButton
   TestDiagnostic sLate["undone"]["error"]
   TestAssert "Undo was refused while the handler waited", sLate["done"] is true and sLate["undone"]["ok"] is false
   TestAssert "the group is there, set not to be deleted", the cantDelete of group "Outer" of card 1 of tStack is true
   put xtaBuildUndo(tApplied["entry"], true) into tUndone
   TestAssert "and goes once the handler has ended", tUndone["ok"] is true and there is not a group "Outer" of card 1 of tStack

   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`card`,`name`:`Third`}]}", tStack)) into tApplied
   put the long id of group "Box" of card 1 of tStack into tShared
   set the sharedBehavior of tShared to true
   set the cantDelete of tShared to true
   place group "Box" of card 1 of tStack onto card "Third" of tStack
   TestAssert "the shared group is on both cards", the number of lines of the cardIds of tShared is 2
   put xtaBuildUndo(tApplied["entry"], true) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "the card goes", tUndone["ok"] is true and there is not a card "Third" of tStack
   TestAssert "and the group is as the user set it", the cantDelete of group "Box" of card 1 of tStack is true
end TestUndoThatIsRefusedLeavesCantDelete

on xtaTestUndoWhileWaiting
   put xtaBuildUndo(sLate["entry"], true) into sLate["undone"]
   put true into sLate["done"]
end xtaTestUndoWhileWaiting

-- Code in the sandbox can set the sandbox not to be deleted. The engine
-- then refused to delete it after the run: the run failed with messages
-- locked, and so did every run after it.
on TestTheSandboxGoesWhenItIsSetNotToBeDeleted
   local tRan, tError, tTry
   repeat with tTry = 1 to 2
      put empty into tRan
      put empty into tError
      try
         put xtaRunCode(TestRunPlan("{`code`:`set the cantDelete of this stack to true\nset the cantDelete of me to true\nput 7`}", empty)) into tRan
      catch tError
      end try
      TestDiagnostic tError
      TestAssert "the run is answered", tError is empty and tRan["ok"] is true and tRan["output"] is 7
      TestAssert "the sandbox is gone", there is not a stack kSandboxStack
      TestAssert "and no messages are locked", the lockMessages is false
   end repeat
end TestTheSandboxGoesWhenItIsSetNotToBeDeleted

-- The assistant or the bridge can be turned off while code in the sandbox
-- waits. The engine does not delete the sandbox then, and that ended the
-- clean-up half way, with messages locked.
on TestTheCleanUpWhileCodeInTheSandboxWaits
   local tStack, tFolder, tRan
   put TestUserStack() into tStack
   put TestCheckpointFolder(tStack) into tFolder
   TestAssert "there is a folder of checkpoints", there is a folder tFolder
   put empty into sLate
   send "xtaTestCleanUpNow" to me in 100 milliseconds
   put xtaRunCode(TestRunPlan("{`code`:`wait 500 milliseconds with messages\nput 7`}", empty)) into tRan
   TestDiagnostic sLate["thrown"]
   TestAssert "the clean-up comes to its end", sLate["done"] is true and sLate["thrown"] is empty
   TestAssert "with no messages locked", sLate["locked"] is false
   TestAssert "and no checkpoints left", there is not a folder tFolder
   TestAssert "the run is answered", tRan["ok"] is true and tRan["output"] is 7
   TestAssert "and its sandbox goes with it", there is not a stack kSandboxStack
end TestTheCleanUpWhileCodeInTheSandboxWaits

on xtaTestCleanUpNow
   local tError
   try
      xtaBuildCleanup
   catch tError
      put tError into sLate["thrown"]
   end try
   put the lockMessages into sLate["locked"]
   put true into sLate["done"]
end xtaTestCleanUpNow

-- A batch deletes a control and the user then takes the stack back to its
-- file, where the control still is: Undo once copied it in a second time
-- (its id was taken, so the copy stayed under a new one)
on TestUndoOfADeleteWhenTheObjectIsBack
   local tStack, tFile, tCount, tButtons, tApplied, tUndone
   put TestUserStack() into tStack
   put the tempName & ".livecode" into tFile
   save stack kUserStack as tFile
   put the long id of stack kUserStack into tStack
   put the number of controls of card 1 of tStack into tCount
   put the number of buttons of card 1 of tStack into tButtons
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of button "Go" of card 1 of tStack & "}]}", tStack)) into tApplied
   TestAssert "the button is deleted", tApplied["ok"] is true and there is not a button "Go" of card 1 of tStack
   -- (reverting the defaultStack crashes this engine at the next "there is a stack")
   set the defaultStack to the short name of me
   lock messages
   revert stack kUserStack
   unlock messages
   TestAssert "the user's revert brought it back", there is a button "Go" of card 1 of stack kUserStack
   put xtaBuildUndo(tApplied["entry"], true) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "undo has nothing to put back, and says so by being done", tUndone["ok"] is true
   TestAssert "there is one button Go, not two", the number of controls of card 1 of stack kUserStack is tCount \
         and the number of buttons of card 1 of stack kUserStack is tButtons
   delete stack kUserStack
   delete file tFile
end TestUndoOfADeleteWhenTheObjectIsBack

-- Undo of a run takes the whole file back, substacks too, but only the
-- main stack's cards and controls were looked at to tell whether the user
-- had changed something since: work done in a substack after the run was
-- taken back without a question. And a run that changed the stack did not
-- tell the IDE that the stack has changes not saved.
on TestUndoOfARunAsksAboutWorkInASubstack
   local tStack, tRan, tUndone
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   create invisible stack "xtaTestSub"
   set the mainStack of stack "xtaTestSub" to kUserStack
   create button "SubB" in card 1 of stack "xtaTestSub"
   put xtaRunCode(TestRunPlan("{`code`:`put \`by the run\` into field \`Notes\``,`where`:`stack`}", tStack)) into tRan
   TestAssert "the run changed the stack", tRan["ok"] is true and tRan["entry"] is 1
   TestAssert "and the IDE is told that it has changes not saved", kUserStack is among the lines of xtaTestEdited()
   -- The user works in the substack after the run
   create field "UsersWork" in card 1 of stack "xtaTestSub"
   put "an hour of typing" into field "UsersWork" of card 1 of stack "xtaTestSub"
   put xtaBuildUndo(tRan["entry"], false) into tUndone
   TestDiagnostic tUndone["changed"]
   TestAssert "undo asks first", tUndone["ok"] is false and tUndone["changed"] is not empty and tUndone["undone"] is empty
   TestAssert "and the user's work is still there", there is a field "UsersWork" of card 1 of stack "xtaTestSub"
   put xtaBuildUndo(tRan["entry"], true) into tUndone
   TestAssert "once the user says yes, the run is undone", tUndone["ok"] is true and field "Notes" of card 1 of stack kUserStack is "hello"
end TestUndoOfARunAsksAboutWorkInASubstack

-- Undo of a run left the stack on its first card with its window where it
-- was at the run, and closed a substack that was open. The windows now
-- stay where the user has them, on the cards they show; and moving a
-- window or going to another card is not changing the stack, so nothing
-- is asked.
on TestUndoOfARunKeepsTheWindows
   local tStack, tRan, tUndone, tCard
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   create stack "xtaTestSub"
   set the mainStack of stack "xtaTestSub" to kUserStack
   set the rect of stack "xtaTestSub" to "300,300,500,400"
   close stack "xtaTestSub"
   put xtaRunCode(TestRunPlan("{`code`:`put \`by the run\` into field \`Notes\``,`where`:`stack`}", tStack)) into tRan
   TestAssert "the run changed the stack", tRan["ok"] is true and tRan["entry"] is 1
   -- After the run the user goes to the other card, moves the window, and
   -- opens the substack and moves that
   put the id of card "Other" of tStack into tCard
   go card "Other" of stack kUserStack
   set the rect of tStack to "500,500,900,800"
   go stack "xtaTestSub"
   set the rect of stack "xtaTestSub" to "600,100,800,200"
   put xtaBuildUndo(tRan["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "the run is undone, with no question", tUndone["ok"] is true and field "Notes" of card 1 of stack kUserStack is "hello"
   TestDiagnostic the rect of stack kUserStack && "|" && the rect of stack "xtaTestSub" && "|" && the mode of stack "xtaTestSub" && "|" && \
         the short name of this card of stack kUserStack
   TestAssert "the stack shows the card the user was on", the id of this card of stack kUserStack is tCard
   TestAssert "its window is where the user put it", the rect of stack kUserStack is "500,500,900,800"
   TestAssert "the substack is still open, where the user put it", the mode of stack "xtaTestSub" is 1 \
         and the rect of stack "xtaTestSub" is "600,100,800,200"
end TestUndoOfARunKeepsTheWindows

-- A field in a group that two cards show holds a text for each card, and
-- a button a hilite for each. One copy of a deleted control was kept, with
-- what it had on one card: undo brought the control back with the other
-- card's text empty. Every stack brought in from HyperCard has such
-- groups.
on TestUndoOfADeleteInASharedGroupKeepsEachCardsText
   local tStack, tGroup, tField, tButton, tApplied, tUndone
   put TestUserStack() into tStack
   put the long id of group "Box" of card 1 of tStack into tGroup
   set the sharedBehavior of tGroup to true
   lock messages
   place tGroup onto card 2 of tStack
   unlock messages
   put "on card one" into field "InnerF" of card 1 of stack kUserStack
   put "on card <b>two</b>" into field "InnerF" of card 2 of stack kUserStack
   set the autoHilite of button "Inner" of card 1 of stack kUserStack to false
   set the sharedHilite of button "Inner" of card 1 of stack kUserStack to false
   set the hilite of button "Inner" of card 2 of stack kUserStack to true
   TestAssert "a text and a hilite for each card", field "InnerF" of card 1 of stack kUserStack is "on card one" \
         and field "InnerF" of card 2 of stack kUserStack is "on card <b>two</b>" \
         and the hilite of button "Inner" of card 1 of stack kUserStack is false and the hilite of button "Inner" of card 2 of stack kUserStack is true
   put the id of field "InnerF" of card 1 of stack kUserStack into tField
   put the id of button "Inner" of card 1 of stack kUserStack into tButton
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`delete`,`object`:" & tField & "},{`action`:`delete`,`object`:" & tButton & "}]}", tStack)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "both are deleted", tApplied["ok"] is true and there is not a field "InnerF" of card 2 of stack kUserStack
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone", tUndone["ok"] is true
   TestDiagnostic field "InnerF" of card 1 of stack kUserStack && "/" && field "InnerF" of card 2 of stack kUserStack
   TestAssert "the field has its text on the first card", field "InnerF" of card 1 of stack kUserStack is "on card one"
   TestAssert "and on the second", field "InnerF" of card 2 of stack kUserStack is "on card <b>two</b>"
   TestAssert "the button has its hilite on each", the hilite of button "Inner" of card 1 of stack kUserStack is false \
         and the hilite of button "Inner" of card 2 of stack kUserStack is true
end TestUndoOfADeleteInASharedGroupKeepsEachCardsText

-- Undo while the script it would set back is running. The engine does not
-- set a script then: the restore ended at its first line with nothing put
-- back, the entry was counted as undone all the same, and a second try
-- was answered "That was undone already." Here the button's handler calls
-- the one that undoes, as a script paused in the debugger does: undo says
-- that the script is running before it undoes anything, and keeps the
-- entry for later.
on TestUndoIsRefusedWhileTheScriptItSetsBackRuns
   local tStack, tButton, tApplied, tUndone, tEntries
   put TestUserStack() into tStack
   put the long id of button "Go" of card 1 of tStack into tButton
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & the id of tButton & ",`properties`:{`label`:`Changed`,`rect`:[5,5,200,60]}," & \
         "`script`:`on xtaTestCall pTo\n   dispatch \`xtaTestUndoNow\` to pTo\nend xtaTestCall`}]}", tStack)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "applied", tApplied["ok"] is true
   put empty into sLate
   put tApplied["entry"] into sLate["entry"]
   dispatch "xtaTestCall" to tButton with the long id of me
   put sLate["undone"] into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "undo was tried while the handler ran", sLate["done"] is true
   TestAssert "it says that the script is running", tUndone["ok"] is false and tUndone["undone"] is empty and tUndone["error"] contains "is running" \
         and tUndone["left"] is not empty
   -- The user reads it too, in the Assistant's window
   TestAssert "in words for the user as well as a model", tUndone["error"] begins with "A script of" and not (tUndone["error"] contains "ask the user")
   TestAssert "nothing was undone", the label of tButton is "Changed" and the rect of tButton is "5,5,200,60"
   put xtaBuildEntries() into tEntries
   TestAssert "and the entry is kept", tEntries[1]["state"] is "applied"
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "once the handler has ended it is undone", tUndone["ok"] is true and the label of tButton is empty \
         and the rect of tButton is "10,10,90,33" and the script of tButton contains "beep"
end TestUndoIsRefusedWhileTheScriptItSetsBackRuns

on xtaTestUndoNow
   put xtaBuildUndo(sLate["entry"], sLate["force"] is true) into sLate["undone"]
   put true into sLate["done"]
end xtaTestUndoNow

-- A handler that itself waits is not among the engine's executionContexts,
-- so undo cannot tell beforehand. It then puts back what it can (the
-- properties), says that the script could not be, and keeps the entry: a
-- second undo, once the handler has ended, puts the script back too.
on TestUndoWhileAHandlerWaitsKeepsTheEntry
   local tStack, tButton, tApplied, tUndone, tEntries
   put TestUserStack() into tStack
   put the long id of button "Go" of card 1 of tStack into tButton
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & the id of tButton & ",`properties`:{`label`:`Changed`,`rect`:[5,5,200,60]}," & \
         "`script`:`on xtaTestWait\n   wait 600 milliseconds with messages\nend xtaTestWait`}]}", tStack)) into tApplied
   TestAssert "applied", tApplied["ok"] is true
   put empty into sLate
   put tApplied["entry"] into sLate["entry"]
   put true into sLate["force"]
   send "xtaTestUndoNow" to me in 100 milliseconds
   send "xtaTestWait" to tButton
   put sLate["undone"] into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "undo was tried while the handler waited", sLate["done"] is true
   TestAssert "it says that the script was not put back", tUndone["ok"] is false and tUndone["error"] contains "is running" \
         and tUndone["undone"] is empty
   TestAssert "the rest of the change was", the label of tButton is empty and the rect of tButton is "10,10,90,33"
   put xtaBuildEntries() into tEntries
   TestAssert "the entry is kept", tEntries[1]["state"] is "applied"
   put xtaBuildUndo(tApplied["entry"], true) into tUndone
   TestDiagnostic tUndone["error"]
   put xtaBuildEntries() into tEntries
   TestAssert "a second undo puts the script back", tUndone["ok"] is true and the script of tButton contains "beep" \
         and tEntries[1]["state"] is "undone"
end TestUndoWhileAHandlerWaitsKeepsTheEntry

-- The same for a run: the engine does not revert a stack while one of its
-- handlers runs. The stack was left as it was and the entry was spent, so
-- the checkpoint could never be gone back to.
on TestUndoOfARunWhileAHandlerWaitsKeepsTheCheckpoint
   local tStack, tButton, tRan, tUndone, tEntries
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put xtaRunCode(TestRunPlan("{`code`:`put \`by the run\` into field \`Notes\``,`where`:`stack`}", tStack)) into tRan
   TestAssert "the run changed the stack", tRan["ok"] is true and tRan["entry"] is 1
   put the long id of button "Go" of card 1 of tStack into tButton
   set the script of tButton to "on xtaTestWait" & return & "wait 600 milliseconds with messages" & return & "end xtaTestWait"
   put empty into sLate
   put tRan["entry"] into sLate["entry"]
   put true into sLate["force"]
   send "xtaTestUndoNow" to me in 100 milliseconds
   send "xtaTestWait" to tButton
   put sLate["undone"] into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "undo was tried while the handler waited", sLate["done"] is true
   TestAssert "it says that the stack could not be taken back, and what to do", tUndone["ok"] is false and tUndone["undone"] is empty \
         and tUndone["error"] contains "undo again"
   put xtaBuildEntries() into tEntries
   TestAssert "the stack is as it was, and the entry is kept", field "Notes" of card 1 of stack kUserStack is "by the run" \
         and tEntries[1]["state"] is "applied"
   put xtaBuildUndo(tRan["entry"], true) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "a second undo goes back to the checkpoint", tUndone["ok"] is true and field "Notes" of card 1 of stack kUserStack is "hello"
end TestUndoOfARunWhileAHandlerWaitsKeepsTheCheckpoint

-- A snapshot holds "the properties" of an object, and a stack's
-- scriptOnly is not among them: undo said it was done and left the stack
-- script-only, which a save then wrote as its script alone, without its
-- cards and controls. What a change sets that the snapshot does not hold
-- is now read first and put back; and the user is told what scriptOnly
-- means for a stack that has more than a script.
on TestUndoPutsBackScriptOnly
   local tStack, tPlan, tApplied, tUndone
   put TestUserStack() into tStack
   put TestPlan("{`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`scriptOnly`:true}}]}", tStack) into tPlan
   TestDiagnostic tPlan["lines"]
   TestAssert "the user is told what it means", tPlan["ok"] is true and tPlan["lines"] contains "its script alone"
   put xtaBuildApply(tPlan) into tApplied
   TestAssert "applied", tApplied["ok"] is true and the scriptOnly of tStack is true
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undo puts it back", tUndone["ok"] is true and the scriptOnly of tStack is false
   put TestPlan("{`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`title`:`A title`}}]}", tStack) into tPlan
   TestAssert "another change to the stack has no such warning", tPlan["ok"] is true and not (tPlan["lines"] contains "its script alone")
end TestUndoPutsBackScriptOnly

-- The same for a widget's own properties, which are set as custom
-- properties are and are neither among "the properties" nor the
-- customProperties: undo said it was done, and the value stayed.
on TestUndoPutsBackAWidgetsOwnProperty
   local tStack, tWidget, tApplied, tUndone
   if there is not a folder (TestGetPackagedExtensionsFolder() & "/com.livecode.widget.svgpath") then
      TestSkip "a widget's own property is put back", "the svgpath widget is not built here"
      exit TestUndoPutsBackAWidgetsOwnProperty
   end if
   TestLoadExtension "com.livecode.library.widgetutils"
   TestLoadExtension "com.livecode.library.iconsvg"
   TestLoadExtension "com.livecode.widget.svgpath"
   put TestUserStack() into tStack
   create widget "Icon" as "com.livecode.widget.svgpath" in card 1 of tStack
   put it into tWidget
   set the iconPresetName of tWidget to "star"
   set the cMine of tWidget to "kept"
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & the id of tWidget & \
         ",`custom_properties`:{`iconPresetName`:`heart`,`cMine`:`changed`,`cNew`:`made`}}]}", tStack)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "applied", tApplied["ok"] is true and the iconPresetName of tWidget is "heart" and the cMine of tWidget is "changed"
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone", tUndone["ok"] is true
   TestDiagnostic the iconPresetName of tWidget && "/" && the customKeys of tWidget
   TestAssert "the widget's own property is as it was", the iconPresetName of tWidget is "star"
   TestAssert "and its custom properties", the cMine of tWidget is "kept" and the customKeys of tWidget is "cMine"
end TestUndoPutsBackAWidgetsOwnProperty

-- A change to the layer of a control in a group can take it out of the
-- group, and its long id, which names the group, then names nothing. Undo
-- kept that long id: it found no object, put nothing back and said it was
-- done. It now finds the control by its id and puts it back in its group.
on TestUndoOfALayerThatTookAControlOutOfItsGroup
   local tStack, tDump, tId, tApplied, tUndone
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   put the id of button "Inner" of group "Box" of card 1 of tStack into tId
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & tId & ",`properties`:{`layer`:1,`label`:`Out`}}]}", tStack)) into tApplied
   TestDiagnostic tApplied["text"]
   TestAssert "applied, and the control is out of its group", tApplied["ok"] is true and the layer of control id tId of tStack is 1 \
         and not (the long id of control id tId of tStack contains "group id")
   TestAssert "the result names it, not a long id that is gone", tApplied["text"] contains ("button" && quote & "Inner" & quote)
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone", tUndone["ok"] is true
   TestAssert "the control is in its group again", the long id of control id tId of tStack contains "group id" \
         and the label of control id tId of tStack is empty
   TestAssertSameDump "the stack is as it was", tDump, xtaStackDump(tStack)
end TestUndoOfALayerThatTookAControlOutOfItsGroup

-- A button is the behavior of another; a batch deletes it and undo puts
-- it back. "the behavior" of the other read as before, but a message to
-- it found no handler until the behavior was set again: the engine lets
-- go of a behavior that is deleted. Undo now gives it again.
on TestUndoOfADeletedBehaviorGivesItAgain
   local tStack, tBehavior, tUser, tApplied, tUndone, tHandled
   put TestUserStack() into tStack
   create button "Behave" in card 2 of tStack
   put it into tBehavior
   set the script of tBehavior to "on xtaTestPing" & return & "return " & quote & "pong" & quote & return & "end xtaTestPing"
   put the long id of button "Go" of card 1 of tStack into tUser
   set the behavior of tUser to tBehavior
   dispatch "xtaTestPing" to tUser
   TestAssert "the behavior answers", it is "handled" and the result is "pong"
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of tBehavior & "}]}", tStack)) into tApplied
   TestAssert "the behavior is deleted", tApplied["ok"] is true and there is not a button "Behave" of card 2 of tStack
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone", tUndone["ok"] is true and there is a button "Behave" of card 2 of tStack
   dispatch "xtaTestPing" to tUser
   put it && the result into tHandled
   TestDiagnostic tHandled && "/" && the behavior of tUser
   TestAssert "the behavior answers again", tHandled is "handled pong"
end TestUndoOfADeletedBehaviorGivesItAgain

-- A behavior is an object, and a batch could name it only by its long id
-- as text: the ref of an object made earlier in the same batch was set as
-- the text it is, and the behavior stayed empty. It can now be given as a
-- change names an object: by ref, or by the id of one in the stack.
on TestABehaviorIsNamedByRefOrById
   local tStack, tPlan, tApplied, tUndone, tGo, tInner, tHandled
   put TestUserStack() into tStack
   put the long id of button "Go" of card 1 of tStack into tGo
   put the id of button "Inner" of card 1 of tStack into tInner
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`B`,`ref`:`b`,`script`:`on xtaTestPing\n   return \`pong\`\nend xtaTestPing`}," & \
         "{`action`:`create`,`kind`:`button`,`name`:`User`,`properties`:{`behavior`:{`ref`:`b`}}}," & \
         "{`action`:`set`,`object`:" & the id of tGo & ",`properties`:{`behavior`:{`id`:" & tInner & "}}}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "the batch is taken", tPlan["ok"] is true
   put xtaBuildApply(tPlan) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "applied", tApplied["ok"] is true and there is a button "User" of card 1 of tStack
   dispatch "xtaTestPing" to button "User" of card 1 of stack kUserStack
   put it && the result into tHandled
   TestDiagnostic tHandled && "/" && the behavior of button "User" of card 1 of stack kUserStack && "/" && the behavior of tGo
   TestAssert "the new button has the behavior made before it", tHandled is "handled pong"
   TestAssert "the old button has the one named by id", word 1 to 3 of the behavior of tGo is ("button id" && tInner)
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone", tUndone["ok"] is true and the behavior of tGo is empty and there is not a button "User" of card 1 of tStack
   -- A ref that no change made fails the batch as a whole, and says why
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Lone`,`properties`:{`behavior`:{`ref`:`nope`}}}]}", tStack)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "a ref that was not made is refused", tApplied["ok"] is false and tApplied["error"] contains "nope" \
         and there is not a button "Lone" of card 1 of tStack
end TestABehaviorIsNamedByRefOrById

-- A run that closes the stack it runs on (deletes it from memory) is
-- answered for: xtaRunCode threw once the code had run. What it did can
-- never be undone, and neither the run nor the journal says that it can.
on TestARunThatClosesItsStack
   local tStack, tRan, tError, tEntries, tUndone
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   try
      put xtaRunCode(TestRunPlan("{`code`:`put 5 into field \`Notes\`\ndelete stack \`" & kUserStack & "\``,`where`:`stack`}", tStack)) into tRan
   catch tError
      TestDiagnostic "xtaRunCode threw:" && tError
   end try
   TestDiagnostic tRan["text"]
   TestAssert "the run is answered for", tError is empty and tRan["ok"] is true
   TestAssert "the stack is closed", there is not a stack kUserStack
   TestAssert "no entry is given as one that takes the run back", tRan["entry"] is empty
   TestAssert "the text does not say that the user can go back", not (tRan["text"] contains "can go back") \
         and tRan["text"] contains "cannot be undone"
   put xtaBuildEntries() into tEntries
   TestAssert "the journal has the run, as one that cannot be undone", the number of elements of tEntries is 1 \
         and tEntries[1]["state"] is "closed"
   put xtaBuildUndo(1, false) into tUndone
   TestAssert "and undo says so", tUndone["ok"] is false and tUndone["error"] contains "closed"
end TestARunThatClosesItsStack

-- A run that makes its stack a substack of another stack: the run's entry
-- was made on that other stack, and undoing it took the other stack back
-- to the checkpoint of the first, so all that was in the other was lost.
-- Now the run cannot be undone, and the other stack is left alone.
on TestARunThatMakesItsStackPartOfAnother
   local tStack, tOther, tRan, tError, tEntries, tUndone
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestNewStack("xtaTestOther") into tOther
   create button "Theirs" in card 1 of tOther
   try
      put xtaRunCode(TestRunPlan("{`code`:`set the mainStack of this stack to \`xtaTestOther\`\nput 5 into field \`Notes\``,`where`:`stack`}", tStack)) into tRan
   catch tError
      TestDiagnostic "xtaRunCode threw:" && tError
   end try
   TestDiagnostic tRan["text"]
   TestAssert "the run is answered for", tError is empty and tRan["ok"] is true
   TestAssert "the stack is part of the other now", kUserStack is among the lines of the substacks of stack "xtaTestOther"
   TestAssert "no entry is given as one that takes the run back", tRan["entry"] is empty
   put xtaBuildEntries() into tEntries
   TestAssert "the run's entry is not one of the other stack", tEntries[1]["main"] is kUserStack and tEntries[1]["state"] is "closed"
   put xtaBuildUndoAll(false) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "nothing is undone", tUndone["ok"] is false and tUndone["undone"] is empty
   TestAssert "the other stack is as it was", there is a stack "xtaTestOther" and there is a button "Theirs" of card 1 of stack "xtaTestOther" \
         and the number of cards of stack "xtaTestOther" is 1
end TestARunThatMakesItsStackPartOfAnother

-- A run checked before the stack was saved as another file is not run
-- through the ids it took: it is refused as one whose stack is no longer
-- open, and nothing reads the old file
on TestARunCheckedBeforeSaveAsIsRefused
   local tStack, tA, tB, tRun, tRan
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put the tempName & "-a.livecode" into tA
   put the tempName & "-b.livecode" into tB
   save stack kUserStack as tA
   put TestRunPlan("{`code`:`put 5 into field \`Notes\``,`where`:`stack`}", the long id of stack kUserStack) into tRun
   TestAssert "checked", tRun["ok"] is true
   save stack kUserStack as tB
   TestCatchReloads
   put xtaRunCode(tRun) into tRan
   TestDiagnostic tRan["error"]
   TestAssert "refused, as today's text has it", tRan["ran"] is false and tRan["error"] is "The stack or the object to run it as is no longer open."
   TestAssert "the old file was not read" && "(" & xtaTestReloads() && "reads)", xtaTestReloads() is 0
   TestAssert "nothing ran", field "Notes" of card 1 of stack kUserStack is "hello"
   TestAssert "and no entry was made", the number of elements of xtaBuildEntries() is 0
   delete file tA
   delete file tB
end TestARunCheckedBeforeSaveAsIsRefused

--------------------------------------------------------------------------------
-- What a run can reach, and what the answers say

-- The scan reads code: a word in a literal or a comment is not one
on TestRiskScanLeavesWordsAlone
   TestAssert "a button named Save", TestRisks("send `mouseUp` to button `Save`") is empty
   TestAssert "a field named URL", TestRisks("put field `URL` into tX") is empty
   TestAssert "comments", TestRisks("-- do not print or quit here" & return & "put 1 into tX # nor save" & return & \
         "/* quit */ put 2 into tX // print" & return & "/* save" & return & "quit */ put 3 into tX") is empty
   TestAssert "a literal that do runs is code", "quitting" is among the lines of TestRisks("do `quit`")
   TestAssert "so is the message of a send", "quitting" is among the lines of TestRisks("send `quit` to me")
   TestAssert "a url's scheme is still read", TestRisks("put url (`binfile:` & tPath) into tX") is "files"
   TestAssert "a statement continued on the next line", "files" is among the lines of TestRisks("open \" & return & "file tPath")
end TestRiskScanLeavesWordsAlone

-- What the scan did not find
on TestRiskScanFindsMore
   TestAssert "a part of another stack deleted", "other stacks" is among the lines of TestRisks("delete card 2 of stack `MyApp`")
   TestAssert "this stack is the code's own", TestRisks("delete card 2 of this stack") is empty
   TestAssert "so is a stack it makes", TestRisks("create invisible stack `Mine`" & return & "delete stack `Mine`") is "stacks saved, closed or deleted"
   TestAssert "a script set", "scripts it changes" is among the lines of TestRisks("set the script of stack `MyApp` to empty")
   TestAssert "a script read", "scripts it reads" is among the lines of TestRisks("return the script of button 1 of stack `MyApp`")
   TestAssert "a script set is not one read", not ("scripts it reads" is among the lines of TestRisks("set the script of me to empty"))
   TestAssert "the IDE's save", "stacks saved, closed or deleted" is among the lines of TestRisks("revIDEActionSaveStack the long id of this stack")
   TestAssert "the shell of", "other programs" is among the lines of TestRisks("get the shell of `ls`")
   TestAssert "the value of", "code it builds as it runs" is among the lines of TestRisks("get the value of tText")
   TestAssert "merge", "code it builds as it runs" is among the lines of TestRisks("get merge(tText)")
   TestAssert "export to a file", "files" is among the lines of TestRisks("export snapshot from rect 0,0,10,10 to file tPath as PNG")
   TestAssert "write to a file", "files" is among the lines of TestRisks("write tData to file tPath")
   TestAssert "the files of a folder", "files" is among the lines of TestRisks("put the files into tX")
   TestAssert "insert script", "scripts that stay in use" is among the lines of TestRisks("insert the script of button 1 into back")
   TestAssert "start using", "scripts that stay in use" is among the lines of TestRisks("start using stack tName")
   TestAssert "revZip", "files" is among the lines of TestRisks("revZipOpenArchive tPath, `write`")
   TestAssert "allowInterrupts", "settings that stay changed" is among the lines of TestRisks("set the allowInterrupts to false")
   TestAssert "a do after a semicolon", "code it builds as it runs" is among the lines of TestRisks("put 1; do tText")
   TestAssert "a do after then", "code it builds as it runs" is among the lines of TestRisks("if tX then do tText")
   TestAssert "a message that is built", "code it builds as it runs" is among the lines of TestRisks("send tCommand to me")
   TestAssert "cut", "the clipboard" is among the lines of TestRisks("cut button 1")
   TestAssert "copy to the clipboard", "the clipboard" is among the lines of TestRisks("copy field 1")
   TestAssert "copy to a card is not", not ("the clipboard" is among the lines of TestRisks("copy field 1 to card 2"))
   TestAssert "a database", "databases" is among the lines of TestRisks("get revOpenDatabase(`sqlite`, tPath)")
   TestAssert "the registry", "the registry" is among the lines of TestRisks("get setRegistry(tKey, tValue)")
   TestAssert "a click", "the mouse, the keyboard or the menus" is among the lines of TestRisks("click at 10,10")
   TestAssert "a global", "global variables" is among the lines of TestRisks("global gCount" & return & "put 1 into gCount")
   TestAssert "a picture of the screen", "pictures of the screen" is among the lines of TestRisks("import snapshot from rect 0,0,10,10")
end TestRiskScanFindsMore

-- What keeps the scan from vouching for code: a handler the code did not
-- bring, a message sent, a stack named
on TestCodeScanSaysWhatItCannotSee
   local tScan
   put TestScan("put double(2) into tX" & return & "tidyUp tX" & return & "put the number of lines of (the keys of tA) into tN") into tScan
   TestDiagnostic tScan["calls"]
   TestAssert "the handlers it did not bring", tScan["calls"] is ("double" & return & "tidyUp")
   TestAssert "said for the user", tScan["unseen"] is "calls handlers that are not in this code (double, tidyUp)"
   TestAssert "which is not a risk by itself", tScan["risks"] is empty
   put TestScan("function double pX" & return & "return pX * 2" & return & "end double" & return & "put double(2) into tX") into tScan
   TestAssert "a handler it brings is not one", tScan["calls"] is empty and tScan["unseen"] is empty
   put TestScan("local tX, tY, tZ" & return & "repeat with tI = 1 to (the number of lines of tX)" & return & \
         "if (tI > 1) and not (tY is empty) then put char (2) of line (tI) of tX & format(`%s`, tY) into tZ else add 1 to tZ" & return & \
         "end repeat" & return & "switch tZ" & return & "case 1" & return & "break" & return & "default" & return & "end switch" & return & \
         "try" & return & "put max(1, 2) into field (`Notes`)" & return & "catch tError" & return & "finally" & return & "end try") into tScan
   TestDiagnostic tScan["calls"]
   TestAssert "ordinary code calls nothing of another's", tScan["calls"] is empty and tScan["unseen"] is empty and tScan["risks"] is empty
   put TestScan("dispatch `refresh` to card 1 with tX") into tScan
   TestAssert "a message sent", tScan["unseen"] is "sends messages"
   put TestScan("put the short name of stack `Mine` & the name of stack tOther into tX") into tScan
   TestAssert "a stack named by a literal", tScan["stacks"] is "Mine"
   TestAssert "and one that the text does not settle", tScan["anyStack"] is true
   TestAssert "names a stack", tScan["unseen"] is "names a stack"
   put TestScan("put the short name of the topStack into tX") into tScan
   TestAssert "the topStack is any stack", tScan["anyStack"] is true and "other stacks" is among the lines of tScan["risks"]
   put TestScan("put the short name of this stack into tX") into tScan
   TestAssert "this stack is not another", tScan["stacks"] is empty and tScan["anyStack"] is false and tScan["unseen"] is empty
end TestCodeScanSaysWhatItCannotSee

-- Which of the user's stacks code names: the sandbox does not keep a run
-- from them
on TestStacksNamed
   local tStack, tOther, tNamed
   put TestUserStack() into tStack
   put TestNewStack("xtaTestOtherStack") into tOther
   create invisible stack "xtaTestSub"
   set the mainStack of stack "xtaTestSub" to kUserStack
   put xtaStacksNamed(TestJson("delete button 1 of stack `xtaTestUserStack`")) into tNamed
   TestAssert "by its name", tNamed is the long id of stack kUserStack
   put xtaStacksNamed(TestJson("delete button 1 of stack `xtaTestSub`")) into tNamed
   TestAssert "by a substack's name", tNamed is the long id of stack kUserStack
   put xtaStacksNamed(TestJson("put `xtaTestOtherStack` into tName" & return & "put tName into tX")) into tNamed
   TestAssert "by a literal that is its name", tNamed is the long id of stack "xtaTestOtherStack"
   put xtaStacksNamed("put the mainStacks into tX") into tNamed
   TestAssert "every one, when the text does not settle it", the long id of stack kUserStack is among the lines of tNamed \
         and the long id of stack "xtaTestOtherStack" is among the lines of tNamed
   TestAssert "none of the IDE's or the assistant's", not (tNamed contains "org.openxtalk.plugin.xtalkassistant")
   TestAssert "none", xtaStacksNamed("put the short name of this stack into tX") is empty
   delete stack "xtaTestOtherStack"
end TestStacksNamed

-- "stack" or "target" without "where" is a run in the sandbox, which
-- reads neither: the run's answer says so
on TestRunSaysWhenTheStackWasNotUsed
   local tStack, tRun, tRan
   put TestUserStack() into tStack
   put TestRunPlan("{`code`:`put the number of cards of this stack`,`stack`:`xtaTestUserStack`,`target`:1002}", tStack) into tRun
   TestAssert "checked, for the sandbox", tRun["ok"] is true and tRun["where"] is "sandbox"
   TestAssert "the plan notes it", tRun["note"] contains "ran in the sandbox"
   put xtaRunCode(tRun) into tRan
   TestAssert "it ran in the sandbox as before", tRan["output"] is 1
   TestAssert "and the answer says that the stack was not used", tRun["note"] is not empty and tRan["text"] contains tRun["note"]
   put TestRunPlan("{`code`:`put 1`}", tStack) into tRun
   TestAssert "no note without them", tRun["note"] is empty
   put xtaRunCode(tRun) into tRan
   TestAssert "nor in the answer", not (tRan["text"] contains "Note:")
   put TestRunPlan("{`code`:`put 1`,`where`:`stack`,`stack`:`xtaTestUserStack`}", tStack) into tRun
   TestAssert "nor for a run on the stack", tRun["ok"] is true and tRun["note"] is empty
end TestRunSaysWhenTheStackWasNotUsed

-- The sandbox does not keep code from the user's stacks: a run that names
-- one carries the risk, and says which
on TestARunThatNamesTheUsersStacks
   local tStack, tRun
   put TestUserStack() into tStack
   get TestNewStack("xtaTestOtherStack")
   put TestRunPlan("{`code`:`delete button \`Go\` of card 1 of stack \`xtaTestUserStack\``}", tStack) into tRun
   TestAssert "the user's stacks", tRun["ok"] is true and "the user's stacks" is among the lines of tRun["risks"]
   TestAssert "which of them", tRun["stacksNamed"] is the long id of stack kUserStack
   TestAssert "and the scan cannot vouch for it", "names a stack" is among the lines of tRun["unseen"]
   put TestRunPlan("{`code`:`put the short name of the topStack`}", tStack) into tRun
   TestAssert "the topStack", "the user's stacks" is among the lines of tRun["risks"]
   put TestRunPlan("{`code`:`put the mainStacks`}", tStack) into tRun
   TestAssert "the mainStacks", "the user's stacks" is among the lines of tRun["risks"]
   put TestRunPlan("{`code`:`put the openStacks`}", tStack) into tRun
   TestAssert "the openStacks", "the user's stacks" is among the lines of tRun["risks"] \
         and the long id of stack "xtaTestOtherStack" is among the lines of tRun["stacksNamed"]
   put TestRunPlan("{`code`:`put the number of cards of this stack`}", tStack) into tRun
   TestAssert "the sandbox itself is none", tRun["risks"] is empty and tRun["unseen"] is empty and tRun["stacksNamed"] is empty
   put TestRunPlan("{`code`:`put the number of cards of stack \`xtaTestUserStack\``,`where`:`stack`}", tStack) into tRun
   TestAssert "a run on the stack may name that stack", tRun["ok"] is true and tRun["risks"] is empty and tRun["unseen"] is empty
   put TestRunPlan("{`code`:`delete card 1 of stack \`xtaTestOtherStack\``,`where`:`stack`}", tStack) into tRun
   TestAssert "another of the user's is a risk there too", "the user's stacks" is among the lines of tRun["risks"] \
         and tRun["stacksNamed"] is the long id of stack "xtaTestOtherStack"
   put TestRunPlan("{`code`:`put the short name of the topStack`,`where`:`stack`}", tStack) into tRun
   TestAssert "one that the text does not settle is asked about", tRun["risks"] is empty and tRun["unseen"] is "names a stack"
   delete stack "xtaTestOtherStack"
end TestARunThatNamesTheUsersStacks

-- A run gives back every put, in order, where it gave the last; one put
-- reads as it did
on TestARunReturnsEveryPut
   local tRan, tStack
   put xtaRunCode(TestRunPlan("{`code`:`put \`one\`\nput \`two\`\nput \`three\``}", empty)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "every put, in order", tRan["output"] is ("one" & return & "two" & return & "three") and tRan["puts"] is 3
   TestAssert "the answer says how many", tRan["text"] contains \
         ("It put into the Message Box 3 times, in order:" & return & "one" & return & "two" & return & "three")
   put xtaRunCode(TestRunPlan("{`code`:`put 6 * 7`}", empty)) into tRan
   TestAssert "one put is as it was", tRan["output"] is 42 and tRan["text"] contains ("It put into the Message Box:" & return & "42")
   put xtaRunCode(TestRunPlan("{`code`:`put \`a\`\nlock messages\nput \`b\`\nunlock messages`}", empty)) into tRan
   TestAssert "a put made with messages locked is not lost", tRan["output"] is ("a" & return & "b")
   put xtaRunCode(TestRunPlan("{`code`:`local tI\nrepeat with tI = 1 to 3000\nput \`line \` & tI\nend repeat\nput \`the end\``}", empty)) into tRan
   TestDiagnostic the number of chars of tRan["output"] && tRan["puts"]
   TestAssert "many puts are cut, and the last is kept", the number of chars of tRan["output"] <= 4200 \
         and line 1 of tRan["output"] is "line 1" and the last line of tRan["output"] is "the end" and tRan["puts"] is 3001
   put TestUserStack() into tStack
   put xtaRunCode(TestRunPlan("{`code`:`put the short name of this card\nput the number of cards of this stack`,`where`:`stack`}", tStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "on the stack too", tRan["output"] is ("Main" & return & "2")
   TestAssert "nothing is left behind", there is not a stack "revXTalkAssistantPuts" and not (the frontScripts contains "revXTalkAssistantPuts")
end TestARunReturnsEveryPut

-- While code runs, a script of the plugin's goes before every other, to keep
-- what it puts, and a second one when the run was not asked about, to hold
-- it to its stack. Each is a stack, and "create invisible stack" opens a
-- stack, as the topStack: code that asked for the topStack got that one,
-- and the IDE's Message Box named it as the stack it works on. Nor is
-- anyone told of them
on TestTheUsersStackIsInFrontDuringARun
   local tStack, tHeard, tRun, tRan, tOpen
   put TestUserStack() into tStack
   TestSetScript tStack, "function inFront" & return & \
         "return the short name of the topStack & comma & (the openStacks contains `revXTalkAssistant`) & comma & the number of lines of the openStacks" & return & \
         "end inFront" & return & \
         "on noteFront" & return & "set the cFront of me to inFront()" & return & "end noteFront"
   put TestNewStack("xtaTestHeard") into tHeard
   TestSetScript tHeard, TestHears("newStack") & TestHears("preOpenStack") & TestHears("openStack") & \
         TestHears("closeStack") & TestHears("deleteStack") & TestHears("nameChanged")
   go tStack
   put the number of lines of the openStacks into tOpen
   insert the script of stack "xtaTestHeard" into front

   put TestRunPlan("{`code`:`return inFront()`,`where`:`stack`}", tStack) into tRun
   put xtaRunCode(tRun) into tRan
   TestAssert "in a run on the stack" & TestWhy(tRan["value"] && tRan["text"]), TestTheUsersInFront(tRan["value"], tOpen)
   put TestUnasked("send `noteFront` to this stack" & return & "return the cFront of this stack", tStack, tRun) into tRan
   TestAssert "in one that was not asked about, which is held to its stack" & TestWhy(tRan["value"] && tRan["text"]), \
         tRun["guard"] is an array and TestTheUsersInFront(tRan["value"], tOpen)
   TestAssert "no message tells of those stacks" & TestWhy(the cHeard of tHeard), the cHeard of tHeard is empty

   remove the script of stack "xtaTestHeard" from front
   delete stack "xtaTestHeard"
   TestAssert "nothing is left behind", the frontScripts is empty and there is not a stack "revXTalkAssistantPuts" \
         and there is not a stack "revXTalkAssistantGuard"
end TestTheUsersStackIsInFrontDuringARun

-- Whether what inFront of the test above gave, pFront, names the user's
-- stack as the topStack, and no stack of the plugin's among the pOpen that
-- are open. On a phone the keyboard comes to a stack as an event that waits
-- its turn, and makes that stack the topStack: the app's own, in front
-- before the test, can be it again in the middle of a run. There the
-- topStack need only be none of the plugin's
private function TestTheUsersInFront pFront, pOpen
   if the environment is "mobile" and not (item 1 of pFront begins with "revXTalkAssistant") then
      put kUserStack into item 1 of pFront
   end if
   return pFront is (kUserStack & ",false," & pOpen)
end TestTheUsersInFront

-- A handler for pMessage that notes that it came, and for what
private function TestHears pMessage
   return "on" && pMessage & return & \
         "set the cHeard of stack `xtaTestHeard` to the cHeard of stack `xtaTestHeard` & `" & pMessage & " of ` & the short name of the target & `; `" & return & \
         "pass" && pMessage & return & "end" && pMessage & return
end TestHears

-- The IDE opens its Message Box at each msgChanged, which a script of its
-- own takes before every other. A run empties the box before it begins, and
-- puts back what it held: the IDE is not told of that, and opened an empty
-- Message Box at each run. What the code of a run on a stack puts it is
-- told of, as before
on TestARunDoesNotOpenTheMessageBox
   local tStack, tHeard, tRan
   put TestUserStack() into tStack
   -- (a stand-in for the IDE's script, which is in front: it hears of a
   -- change before the object that made it)
   create invisible stack "xtaTestHears"
   set the script of stack "xtaTestHears" to "local sHeard" & return & "on msgChanged" & return & "   put word 1 to 2 of the name of the target & " & quote & ": " & quote & " & msg & return after sHeard" & return & \
         "pass msgChanged" & return & "end msgChanged" & return & "function heard" & return & "   get sHeard" & return & "   put empty into sHeard" & return & "   return it" & return & "end heard"
   insert the script of stack "xtaTestHears" into front
   put "the user's own" into msg
   put value("heard()", stack "xtaTestHears") into tHeard
   TestAssert "the stand-in hears of a put", tHeard contains "the user's own"

   put xtaRunCode(TestRunPlan("{`code`:`put 6 * 7`}", empty)) into tRan
   put value("heard()", stack "xtaTestHears") into tHeard
   TestDiagnostic "sandbox:" && tHeard
   TestAssert "a run in the sandbox says nothing to the IDE", tRan["ok"] is true and tRan["output"] is 42 and tHeard is empty
   TestAssert "and the box holds what it held", msg is "the user's own"

   put xtaRunCode(TestRunPlan("{`code`:`get 1`,`where`:`stack`}", tStack)) into tRan
   put value("heard()", stack "xtaTestHears") into tHeard
   TestDiagnostic "on a stack, nothing put:" && tHeard
   TestAssert "nor does a run on a stack that puts nothing", tRan["ok"] is true and tRan["output"] is empty and tHeard is empty
   TestAssert "which leaves the box as it was too", msg is "the user's own"

   put xtaRunCode(TestRunPlan("{`code`:`put 6 * 7`,`where`:`stack`}", tStack)) into tRan
   put value("heard()", stack "xtaTestHears") into tHeard
   TestDiagnostic "on a stack:" && tHeard
   TestAssert "what a run on a stack puts, the IDE shows, once", tRan["output"] is 42 and the number of lines of tHeard is 1 and line 1 of tHeard ends with ": 42"
   TestAssert "and the box holds it", msg is 42

   put xtaRunCode(TestRunPlan("{`code`:`put empty into msg`,`where`:`stack`}", tStack)) into tRan
   put value("heard()", stack "xtaTestHears") into tHeard
   TestAssert "a run that empties the box leaves it empty, as the IDE shows it", tRan["ok"] is true and the number of lines of tHeard is 1 and msg is empty

   -- Code that leaves every handler that is running does not come back to
   -- the run, which is ended after it
   put "the user's own" into msg
   get value("heard()", stack "xtaTestHears")
   put xtaRunCode(TestRunPlan("{`code`:`put 1\nput 2\nexit to top`}", empty)) into tRan
   put value("heard()", stack "xtaTestHears") into tHeard
   TestAssert "nor does one in the sandbox that leaves with exit to top" & TestWhy(tHeard), tRan["left"] is true \
         and tRan["output"] is ("1" & return & "2") and tHeard is empty and msg is "the user's own"
   put xtaRunCode(TestRunPlan("{`code`:`set the cLeft of this stack to true\nexit to top`,`where`:`stack`}", tStack)) into tRan
   put value("heard()", stack "xtaTestHears") into tHeard
   TestAssert "nor one on a stack" & TestWhy(tHeard), tRan["left"] is true and the cLeft of tStack is true and tHeard is empty and msg is "the user's own"

   -- What a script of the user's puts while a run in the sandbox goes on
   -- the IDE shows, as before; so it is told what the box holds after it
   TestSetScript tStack, "on putsToo" & return & "put `from the stack`" & return & "end putsToo"
   put xtaRunCode(TestRunPlan("{`code`:`put 1\nsend \`putsToo\` to stack \`" & kUserStack & "\`\nput 2`}", tStack)) into tRan
   put value("heard()", stack "xtaTestHears") into tHeard
   TestAssert "what a handler of the user's puts goes on to the IDE" & TestWhy(tHeard), \
         the number of lines of tHeard is 2 and line 1 of tHeard ends with ": from the stack"
   TestAssert "and then what the box holds again", line 2 of tHeard ends with ": the user's own" and msg is "the user's own"
   TestAssert "and is the run's too, in its place" & TestWhy(tRan["output"]), tRan["output"] is ("1" & return & "from the stack" & return & "2")

   -- A run that could not begin leaves the box as it was: the sandbox of
   -- the run before cannot be deleted while a script of it is running
   create invisible stack kSandboxStack
   TestSetScript the long id of stack kSandboxStack, "on xtaTestCall pTo" & return & "dispatch `xtaTestRunNow` to pTo" & return & "end xtaTestCall"
   put empty into sLate
   dispatch "xtaTestCall" to stack kSandboxStack with the long id of me
   put value("heard()", stack "xtaTestHears") into tHeard
   TestDiagnostic sLate["thrown"]
   TestAssert "nor does one that could not begin" & TestWhy(tHeard), sLate["done"] is true and sLate["thrown"] is not empty \
         and tHeard is empty and msg is "the user's own"
   TestAssert "which leaves no messages locked", sLate["locked"] is false and the lockMessages is false
   delete stack kSandboxStack
   TestAssert "no script is left in front but the stand-in", the frontScripts is the long id of stack "xtaTestHears"
   remove the script of stack "xtaTestHears" from front
   delete stack "xtaTestHears"
end TestARunDoesNotOpenTheMessageBox

on xtaTestRunNow
   local tError
   try
      put xtaRunCode(TestRunPlan("{`code`:`put 1`}", empty)) into sLate["ran"]
   catch tError
      put tError into sLate["thrown"]
   end try
   put the lockMessages into sLate["locked"]
   put true into sLate["done"]
end xtaTestRunNow

-- A member that nothing reads is left out as before, and the plan says so
-- with the nearest member that is read
on TestThePlanNamesAMemberItDoesNotRead
   local tStack, tPlan, tApplied
   put TestUserStack() into tStack
   put TestPlan("{`stak`:`x`,`changes`:[{`action`:`create`,`kind`:`button`,`name`:`New`,`propertys`:{`label`:`Hi`},`rekt`:[1,2,3,4]}," & \
         "{`action`:`set`,`object`:`stack`,`custom_properties`:{`cDone`:`1`}}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"] & return & tPlan["notes"]
   TestAssert "the batch is still taken", tPlan["ok"] is true
   TestAssert "the member of the batch", line 1 of tPlan["notes"] is \
         ("the member" && quote & "stak" & quote && "is not one that the batch reads, so it was left out (the nearest that it reads is" && quote & "stack" & quote & ")")
   TestAssert "the members of a change, with the nearest", line 2 of tPlan["notes"] is \
         ("change 1: the member" && quote & "propertys" & quote && "is not one that create reads, so it was left out (the nearest that it reads is" && quote & "properties" & quote & ")") \
         and line 3 of tPlan["notes"] contains (quote & "rekt" & quote) and line 3 of tPlan["notes"] contains (quote & "rect" & quote)
   TestAssert "nothing is said of a change that is read whole", the number of lines of tPlan["notes"] is 3
   put xtaBuildApply(tPlan) into tApplied
   TestAssert "and it is applied as before", tApplied["ok"] is true and there is a button "New" of card 1 of tStack \
         and the label of button "New" of card 1 of tStack is empty
   put TestPlan("{`changes`:[{`action`:`set`,`objekt`:`stack`,`properties`:{`title`:`x`}}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "with a mistake, the problems name it too", tPlan["ok"] is false and tPlan["problems"] contains (quote & "objekt" & quote) \
         and tPlan["problems"] contains ("the nearest that it reads is" && quote & "object" & quote)
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Plain`}]}", tStack) into tPlan
   TestAssert "no notes for a batch that is read whole", tPlan["ok"] is true and tPlan["notes"] is empty
end TestThePlanNamesAMemberItDoesNotRead

-- A field is made one of the IDE's table fields by the properties its
-- inspector has for one, which the IDE keeps in custom property sets
on TestARealTableField
   local tStack, tPlan, tApplied, tField, tNotes, tSets, tUndone
   put TestUserStack() into tStack
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`table field`,`name`:`Grid`," & \
         "`properties`:{`text`:`a\tb`,`basicTableObject`:true,`cellEdit`:true,`maxColumnCount`:3},`custom_properties`:{`cMine`:`1`}}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"] & return & tPlan["lines"]
   TestAssert "the plan takes them", tPlan["ok"] is true
   TestAssert "and tells them by their names", tPlan["lines"] contains "with text, basicTableObject, cellEdit, maxColumnCount; custom property cMine"
   put xtaBuildApply(tPlan) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "applied", tApplied["ok"] is true and there is a field "Grid" of card 1 of tStack
   put the long id of field "Grid" of card 1 of tStack into tField
   TestAssert "it is a table of the IDE's", the cREVGeneral["table"] of tField is true and the cREVTable["celledit"] of tField is true
   TestAssert "that holds what it shows", the cREVTable["currentview"] of tField is ("a" & tab & "b") and the text of tField is ("a" & tab & "b")
   TestAssert "with its most columns", the cREVTable["maxColumnCount"] of tField is 3
   TestAssert "and its custom property", the cMine of tField is 1

   put the long id of field "Notes" of card 1 of tStack into tNotes
   put the customPropertySets of tNotes into tSets
   put TestPlan("{`changes`:[{`action`:`set`,`object`:" & the id of tNotes & ",`properties`:{`basicTableObject`:true}}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a field there already", tPlan["ok"] is true
   put xtaBuildApply(tPlan) into tApplied
   TestAssert "is made a table, holding its text", tApplied["ok"] is true and the cREVGeneral["table"] of tNotes is true \
         and the cREVTable["currentview"] of tNotes is the text of tNotes
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestAssert "and Undo takes that back", tUndone["ok"] is true and the cREVGeneral["table"] of tNotes is empty \
         and the customPropertySets of tNotes is tSets

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`properties`:{`basicTableObject`:true}}]}", tStack) into tPlan
   TestAssert "a button has no such property, as before", tPlan["ok"] is false and tPlan["problems"] contains "there is no property named"
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`field`,`properties`:{`cellEdit`:`perhaps`}}]}", tStack) into tPlan
   TestAssert "true or false", tPlan["ok"] is false and tPlan["problems"] contains "cellEdit is true or false"
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`table field`,`name`:`Plain`}]}", tStack) into tPlan
   put xtaBuildApply(tPlan) into tApplied
   TestAssert "the kind without them is made as it was", tApplied["ok"] is true \
         and the cREVGeneral["table"] of field "Plain" of card 1 of tStack is empty
end TestARealTableField

-- A stack's values are tried on a hidden stack before the user is asked,
-- as the values of a control are
on TestAStacksValuesAreTriedFirst
   local tStack, tPlan, tApplied, tDefault
   put TestUserStack() into tStack
   put the defaultStack into tDefault
   put TestPlan("{`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`title`:`Mine`,`width`:`wide`}}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a width that no stack takes is found by the plan", tPlan["ok"] is false and tPlan["problems"] contains "change 1: setting width to " & quote & "wide" & quote & " failed"
   TestAssert "on a stand-in that has gone", there is not a stack "revXTalkAssistantStandInStack" and the defaultStack is tDefault
   TestAssert "and the stack is as it was", the title of tStack is not "Mine"

   put TestPlan("{`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`title`:`Mine`,`width`:321,`resizable`:false}}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "values that a stack takes pass", tPlan["ok"] is true and there is not a stack "revXTalkAssistantStandInStack"
   put xtaBuildApply(tPlan) into tApplied
   TestAssert "and are set on the stack itself", tApplied["ok"] is true and the title of tStack is "Mine" and the resizable of tStack is false
   -- (on a phone a stack fills the screen, whatever its width is set to)
   TestAssert "its width too", the width of tStack is 321 or the environment is "mobile"

   -- The stand-in keeps its own name, or it could not be found again
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`TriedStack`,`properties`:{`name`:`TriedOther`,`width`:300}}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"] & return & tPlan["lines"]
   TestAssert "a new stack's values are tried too, and nothing is left of it", tPlan["ok"] is true \
         and there is not a stack "TriedOther" and there is not a stack "TriedStack" and there is not a stack "revXTalkAssistantStandInStack"
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`TriedStack`,`properties`:{`height`:`tall`}}]}", tStack) into tPlan
   TestAssert "a wrong one is told", tPlan["ok"] is false and tPlan["problems"] contains "change 1: setting height to " & quote & "tall" & quote & " failed"
end TestAStacksValuesAreTriedFirst

-- A widget's own property is taken in properties where the widget has
-- one by that name, and a widget's values are tried before the question
on TestAWidgetsOwnProperties
   local tStack, tPlan, tApplied, tWidget, tUndone
   TestSkipIfNot "extension", "com.livecode.library.widgetutils,com.livecode.widget.clock,com.livecode.widget.browser"
   TestLoadExtension "com.livecode.library.widgetutils"
   TestLoadExtension "com.livecode.widget.clock"
   TestLoadExtension "com.livecode.widget.browser"
   put TestUserStack() into tStack
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`widget`,`widget_kind`:`com.livecode.widget.clock`,`name`:`Clock`," & \
         "`properties`:{`timeZone`:3600,`visible`:true},`custom_properties`:{`cMine`:`1`}}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"] & return & tPlan["lines"]
   TestAssert "a property of the widget's own is taken in properties", tPlan["ok"] is true and tPlan["lines"] contains "with timeZone, visible; custom property cMine"
   TestAssert "the stand-in has gone", there is not a stack "revXTalkAssistantStandIn"
   put xtaBuildApply(tPlan) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "applied", tApplied["ok"] is true and there is a widget "Clock" of card 1 of tStack
   put the long id of widget "Clock" of card 1 of tStack into tWidget
   TestAssert "and set as the widget's, not as a custom property", the timeZone of tWidget is 3600 and the customKeys of tWidget is "cMine"

   put TestPlan("{`changes`:[{`action`:`set`,`object`:" & the id of tWidget & ",`properties`:{`timeZone`:7200}}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a widget there already takes it too", tPlan["ok"] is true and the timeZone of tWidget is 3600
   put xtaBuildApply(tPlan) into tApplied
   TestAssert "when the change is made", tApplied["ok"] is true and the timeZone of tWidget is 7200

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`widget`,`widget_kind`:`com.livecode.widget.clock`,`properties`:{`timeZoon`:3600}}]}", tStack) into tPlan
   TestAssert "a name the widget does not have is refused, as before", tPlan["ok"] is false \
         and tPlan["problems"] contains "change 1: there is no property named " & quote & "timeZoon" & quote & " (a misspelt property would quietly become a custom property); a custom property goes in custom_properties"
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`widget`,`widget_kind`:`com.livecode.widget.clock`,`properties`:{`timeZone`:`teatime`}}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a value the widget does not take is told by the plan", tPlan["ok"] is false \
         and tPlan["problems"] contains "change 1: setting timeZone to " & quote & "teatime" & quote & " failed"
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`widget`,`widget_kind`:`com.livecode.widget.clock`,`custom_properties`:{`timeZone`:`teatime`}}]}", tStack) into tPlan
   TestAssert "also where it came as a custom property", tPlan["ok"] is false \
         and tPlan["problems"] contains "change 1: setting timeZone to " & quote & "teatime" & quote & " failed"
   put TestPlan("{`changes`:[{`action`:`set`,`object`:" & the id of tWidget & ",`properties`:{`blendLevel`:`misty`}}]}", tStack) into tPlan
   TestAssert "and a value no control takes", tPlan["ok"] is false \
         and tPlan["problems"] contains "change 1: setting blendLevel to " & quote & "misty" & quote & " failed"
   TestAssert "the widget is as it was, and no stand-in is left", the timeZone of tWidget is 7200 and the blendLevel of tWidget is 0 \
         and there is not a stack "revXTalkAssistantStandIn" and the number of widgets of card 1 of tStack is 1

   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`widget`,`widget_kind`:`com.livecode.widget.clock`,`name`:`Later`,`ref`:`w`}," & \
         "{`action`:`set`,`object`:`w`,`properties`:{`timeZone`:-3600}}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a widget that the batch makes takes it in a later change", tPlan["ok"] is true
   put xtaBuildApply(tPlan) into tApplied
   TestAssert "and has it", tApplied["ok"] is true and the timeZone of widget "Later" of card 1 of tStack is -3600
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`properties`:{`timeZone`:3600}}]}", tStack) into tPlan
   TestAssert "a button has no property of a clock's", tPlan["ok"] is false and tPlan["problems"] contains "there is no property named"

   -- A stand-in runs the widget's own code before the user has said yes,
   -- so a browser has none: it would fetch the page
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`widget`,`widget_kind`:`com.livecode.widget.browser`,`properties`:{`url`:`http://127.0.0.1:9/`}}]}", tStack) into tPlan
   TestAssert "a browser is not made to see what it takes", tPlan["ok"] is false \
         and tPlan["problems"] contains "change 1: there is no property named " & quote & "url" & quote
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`widget`,`widget_kind`:`com.livecode.widget.browser`,`custom_properties`:{`url`:`http://127.0.0.1:9/`}}]}", tStack) into tPlan
   TestAssert "and its values wait for the user, as before", tPlan["ok"] is true
end TestAWidgetsOwnProperties

-- What xtaCodeScan finds in code written with ` for each double quote
private function TestScan pCode
   replace "`" with quote in pCode
   return xtaCodeScan(pCode)
end TestScan

--------------------------------------------------------------------------------
-- What a background holds on each card

-- A stack as HyperCard's are: a background on three cards, with a field
-- "Name" that has a text for each card. The first card is open.
private function TestBackgroundStack
   local tStack, tGroup, tIndex, tCard
   put TestNewStack("xtaTestBackground") into tStack
   create group "Bg" in the long id of card 1 of tStack
   put it into tGroup
   set the backgroundBehavior of tGroup to true
   create field "Name" in tGroup
   set the sharedText of it to false
   set the defaultStack to "xtaTestBackground"
   create card
   create card
   repeat with tIndex = 1 to 3
      set the text of field "Name" of card tIndex of stack "xtaTestBackground" to "name" && tIndex
   end repeat
   put the long id of card 1 of tStack into tCard
   go tCard
   return tStack
end TestBackgroundStack

-- The text a field of a background has on each card is the user's work
-- as much as any other. A control's long id names the card that is open,
-- so what the other cards held was never read: the user typed on them,
-- and Undo took it away without a question.
on TestUndoAsksAboutTextOnTheOtherCardsOfABackground
   local tStack, tGroup, tApplied, tUndone, tRan
   TestSkipIfNot "shell"
   put TestBackgroundStack() into tStack
   put the long id of group "Bg" of card 1 of tStack into tGroup
   -- A field the batch makes in the background, filled in by the user on
   -- the second card
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`field`,`name`:`Phone`,`group`:" & the id of tGroup & \
         ",`properties`:{`sharedText`:false}}]}", tStack)) into tApplied
   TestAssert "the field is made", tApplied["ok"] is true and there is a field "Phone" of card 2 of tStack
   set the text of field "Phone" of card 2 of stack "xtaTestBackground" to "555 0002"
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestDiagnostic tUndone["changed"] & tUndone["error"]
   TestAssert "undo asks about a field filled in on another card", tUndone["ok"] is false and tUndone["changed"] contains "Phone"
   TestAssert "and nothing is undone meanwhile", field "Phone" of card 2 of stack "xtaTestBackground" is "555 0002"
   put xtaBuildUndo(tApplied["entry"], true) into tUndone
   TestAssert "undone once the user says so", tUndone["ok"] is true and there is not a field "Phone" of card 2 of tStack

   -- A run on the stack, then the user's typing on the third card
   put xtaRunCode(TestRunPlan("{`code`:`set the cRan of this stack to 1`,`where`:`stack`}", tStack)) into tRan
   TestAssert "the run is in the journal", tRan["ok"] is true and tRan["entry"] is not empty
   set the text of field "Name" of card 3 of stack "xtaTestBackground" to "typed after the run"
   put xtaBuildUndo(tRan["entry"], false) into tUndone
   TestDiagnostic tUndone["changed"] & tUndone["error"]
   TestAssert "undo of a run asks about what was typed on another card", tUndone["ok"] is false and tUndone["changed"] is not empty
   TestAssert "and the text is still there", field "Name" of card 3 of stack "xtaTestBackground" is "typed after the run"
end TestUndoAsksAboutTextOnTheOtherCardsOfABackground

-- and a run that changed only such a text was taken for one that left the
-- stack as it was: its checkpoint was deleted, and it could not be undone
on TestARunThatChangesTextOnAnotherCardCanBeUndone
   local tStack, tRan, tUndone
   TestSkipIfNot "shell"
   put TestBackgroundStack() into tStack
   put xtaRunCode(TestRunPlan("{`code`:`put empty into field \`Name\` of card 2\nput empty into field \`Name\` of card 3`,`where`:`stack`}", tStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "the run emptied the fields", tRan["ok"] is true and field "Name" of card 2 of stack "xtaTestBackground" is empty
   TestAssert "it is not said to have left the stack as it was", not (tRan["text"] contains "left it as it was")
   TestAssert "it is in the journal", tRan["entry"] is 1
   put xtaBuildUndo(tRan["entry"], false) into tUndone
   TestDiagnostic tUndone["changed"] & tUndone["error"]
   TestAssert "undone", tUndone["ok"] is true
   TestAssert "the texts are back", field "Name" of card 2 of stack "xtaTestBackground" is "name 2" \
         and field "Name" of card 3 of stack "xtaTestBackground" is "name 3"
end TestARunThatChangesTextOnAnotherCardCanBeUndone

-- Each delete of a card was checked against the cards the stack had before
-- the batch, so a batch could delete them all: the engine then gives the
-- stack an empty card, which Undo left in it beside the cards it put back
on TestABatchThatDeletesEveryCardIsRefused
   local tStack, tDump, tPlan, tApplied, tUndone
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of card 1 of tStack & "}," & \
         "{`action`:`delete`,`object`:" & the id of card 2 of tStack & "}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a batch that deletes both cards of a stack is refused", tPlan["ok"] is false \
         and tPlan["problems"] contains "change 2: a stack keeps one card at least"
   -- With a card made first the stack is never left without one
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`card`,`name`:`New`}," & \
         "{`action`:`delete`,`object`:" & the id of card 1 of tStack & "}," & \
         "{`action`:`delete`,`object`:" & the id of card 2 of tStack & "}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "one that makes a card first is taken, as before", tPlan["ok"] is true
   put xtaBuildApply(tPlan) into tApplied
   TestAssert "and leaves the new card alone", tApplied["ok"] is true and the number of cards of tStack is 1 \
         and the short name of card 1 of tStack is "New"
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestAssert "and is undone", tUndone["ok"] is true
   TestAssertSameDump "the stack is as it was", tDump, xtaStackDump(tStack)
   -- A card that the batch makes counts as any other when the batch deletes
   -- it again, by its ref
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`card`,`name`:`New`,`ref`:`new`}," & \
         "{`action`:`delete`,`object`:" & the id of card 1 of tStack & "}," & \
         "{`action`:`delete`,`object`:" & the id of card 2 of tStack & "}," & \
         "{`action`:`delete`,`object`:`new`}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a batch that deletes the card it made as well is refused", tPlan["ok"] is false \
         and tPlan["problems"] contains "change 4: a stack keeps one card at least"
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`card`,`name`:`New`,`ref`:`new`}," & \
         "{`action`:`delete`,`object`:" & the id of card 1 of tStack & "}," & \
         "{`action`:`delete`,`object`:`new`}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "one that leaves a card is taken", tPlan["ok"] is true
   put xtaBuildApply(tPlan) into tApplied
   TestAssert "and leaves it", tApplied["ok"] is true and the number of cards of tStack is 1
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestAssert "and is undone too", tUndone["ok"] is true
   TestAssertSameDump "the stack is as it was before it", tDump, xtaStackDump(tStack)
end TestABatchThatDeletesEveryCardIsRefused

-- A group that is shared (a background) stays in the stack when the only
-- card that shows it is deleted. Undo then put the card back with a copy
-- of the group under new ids, said that it could not undo, and left the
-- first group in the stack as well.
on TestACardWithABackgroundOfItsOwnIsNotDeleted
   local tStack, tCard, tGroup, tDump, tPlan, tApplied, tUndone
   put TestUserStack() into tStack
   put the long id of card 2 of tStack into tCard
   create group "Bg" in tCard
   put it into tGroup
   create field "BgField" in tGroup
   set the backgroundBehavior of tGroup to true
   put xtaStackDump(tStack) into tDump
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of tCard & "}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   TestAssert "a card that alone shows a background is not deleted", tPlan["ok"] is false \
         and tPlan["problems"] contains "would stay in the stack" and tPlan["problems"] contains quote & "Bg" & quote
   TestAssertSameDump "and nothing is changed", tDump, xtaStackDump(tStack)
   -- A group that is not shared goes with its card, and comes back with it
   set the backgroundBehavior of tGroup to false
   set the sharedBehavior of tGroup to false
   put xtaStackDump(tStack) into tDump
   put TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of tCard & "}]}", tStack) into tPlan
   TestAssert "a card with a group of its own is deleted, as before", tPlan["ok"] is true
   put xtaBuildApply(tPlan) into tApplied
   TestAssert "applied", tApplied["ok"] is true and the number of cards of tStack is 1
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestAssert "undone", tUndone["ok"] is true
   TestAssertSameDump "the stack is as it was", tDump, xtaStackDump(tStack)
end TestACardWithABackgroundOfItsOwnIsNotDeleted

-- A script-only stack is saved as its script alone, and so was the
-- checkpoint of a run on one: Undo then took away the cards and controls
-- the stack had in memory (what its own code builds when it opens, and
-- what was typed there), without a question
on TestUndoOfARunOnAScriptOnlyStackKeepsWhatItHolds
   local tFolder, tFile, tText, tStack, tDump, tRan, tUndone
   TestSkipIfNot "shell"
   put specialFolderPath("temporary") & "/xtatest-so-" & the milliseconds & "-" & random(100000) into tFolder
   create folder tFolder
   put tFolder & "/scriptonly.livecodescript" into tFile
   put "script " & quote & "xtaTestScriptOnly" & quote & return & "on mouseUp" & return & "   beep" & return & "end mouseUp" & return into tText
   put tText into url ("binfile:" & tFile)
   lock messages
   go invisible stack tFile
   unlock messages
   put the long id of stack "xtaTestScriptOnly" into tStack
   TestAssert "the stack is script-only", the scriptOnly of tStack is true
   create button "Built" in the long id of card 1 of tStack
   create field "Typed" in the long id of card 1 of tStack
   set the text of field "Typed" of card 1 of tStack to "typed by the user"
   put xtaStackDump(tStack) into tDump

   put xtaRunCode(TestRunPlan("{`code`:`set the cRan of this stack to 1`,`where`:`stack`}", tStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "the run is in the journal", tRan["ok"] is true and tRan["entry"] is 1
   TestAssert "the stack is still script-only, with its file", the scriptOnly of stack "xtaTestScriptOnly" is true \
         and the fileName of stack "xtaTestScriptOnly" is tFile
   put xtaBuildUndo(tRan["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone", tUndone["ok"] is true
   put the long id of stack "xtaTestScriptOnly" into tStack
   TestAssert "what the stack held is still there", there is a button "Built" of card 1 of tStack \
         and field "Typed" of card 1 of stack "xtaTestScriptOnly" is "typed by the user"
   TestAssertSameDump "the stack is as it was before the run", tDump, xtaStackDump(tStack)
   TestAssert "it is script-only again, with its file", the scriptOnly of tStack is true and the fileName of tStack is tFile
   TestAssert "and its file was not written", url ("binfile:" & tFile) is tText
   lock messages
   delete stack "xtaTestScriptOnly"
   unlock messages
   TestDeleteFolder tFolder
end TestUndoOfARunOnAScriptOnlyStackKeepsWhatItHolds

--------------------------------------------------------------------------------
-- A control right above a group

-- The engine puts a control whose layer is the one after a group's last
-- control in that group. Undo of a delete, and of a change of layer, set
-- the layer the control had, so a card's button right above a background
-- came back inside the background, and so on every card that shows it
on TestUndoPutsAControlBackAboveAGroupNotInIt
   local tStack, tCard, tGroup, tId, tApplied, tUndone
   put TestNewStack("xtaBuildAbove") into tStack
   put the long id of card 1 of tStack into tCard
   create group "Background" in tCard
   put it into tGroup
   create field "Name" in tGroup
   set the backgroundBehavior of tGroup to true
   set the defaultStack to the short name of tStack
   create card
   create button "Only Here" in tCard
   put the id of button "Only Here" of tCard into tId
   create button "Top" in tCard
   -- Between the background and another control
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`delete`,`object`:" & tId & "}]}", tStack)) into tApplied
   TestAssert "the button is deleted", tApplied["ok"] is true and there is not a button "Only Here" of tCard
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestAssert "undone", tUndone["ok"] is true
   TestAssert "the button is back on its card, not in the background", word 1 of the long id of the owner of button "Only Here" of tCard is "card"
   TestAssert "at its layer", the layer of button "Only Here" of tCard is 3 and the layer of button "Top" of tCard is 4
   TestAssert "with its id", the id of button "Only Here" of tCard is tId
   TestAssert "and the other card has no button", the number of buttons of card 2 of tStack is 0
   -- A change of its layer, undone
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & tId & ",`properties`:{`layer`:4}}]}", tStack)) into tApplied
   TestAssert "its layer is changed", tApplied["ok"] is true and the layer of button "Only Here" of tCard is 4
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestAssert "the change of layer is undone", tUndone["ok"] is true and the layer of button "Only Here" of tCard is 3
   TestAssert "and the button is on its card still", word 1 of the long id of the owner of button "Only Here" of tCard is "card"
   -- As the last control of its card
   delete button "Top" of tCard
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`delete`,`object`:" & tId & "}]}", tStack)) into tApplied
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestAssert "the last control of the card is undone", tApplied["ok"] is true and tUndone["ok"] is true
   TestAssert "and is on its card, above the background", word 1 of the long id of the owner of button "Only Here" of tCard is "card" and the layer of button "Only Here" of tCard is 3
   TestAssert "and the other card has no button still", the number of buttons of card 2 of tStack is 0
   -- A control of the group stays in the group
   create button "Inside" in tGroup
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of button "Inside" of tCard & "}]}", tStack)) into tApplied
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestAssert "the last control of a group is undone", tApplied["ok"] is true and tUndone["ok"] is true
   TestAssert "and is in its group", word 1 of the long id of the owner of button "Inside" of tCard is "group" and the layer of button "Inside" of tCard is 3
   TestAssert "under the card's button", word 1 of the long id of the owner of button "Only Here" of tCard is "card" and the layer of button "Only Here" of tCard is 4
end TestUndoPutsAControlBackAboveAGroupNotInIt

--------------------------------------------------------------------------------
-- A layer the batch did not set

-- Undo of a change put back every property that was not as before, the
-- layer too, which Undo does not ask about. A control's layer changes
-- when the user deletes, or sends back, another control: Undo of a new
-- label then moved the button above the field it was under
on TestUndoLeavesALayerTheBatchDidNotSet
   local tStack, tCard, tId, tApplied, tUndone
   put TestNewStack("xtaBuildLayerKept") into tStack
   put the long id of card 1 of tStack into tCard
   create image "Backdrop" in tCard
   create button "A" in tCard
   put the id of button "A" of tCard into tId
   create field "B" in tCard
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & tId & ",`properties`:{`label`:`Go`}}]}", tStack)) into tApplied
   TestAssert "the label is set", tApplied["ok"] is true and the label of button "A" of tCard is "Go"
   -- By hand: the picture at the back goes, and every control is one
   -- layer lower
   delete image "Backdrop" of tCard
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestAssert "the label is undone", tUndone["ok"] is true and the label of button "A" of tCard is empty
   TestAssert "and the button is under the field still", the layer of button "A" of tCard is 1 and the layer of field "B" of tCard is 2
   -- A batch that sets the label of a control and then its layer: Undo
   -- puts both back
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & tId & ",`properties`:{`label`:`Go`}}," & \
         "{`action`:`set`,`object`:" & tId & ",`properties`:{`layer`:2}}]}", tStack)) into tApplied
   TestAssert "the label and then the layer are set", tApplied["ok"] is true and the layer of button "A" of tCard is 2
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestAssert "and both are undone", tUndone["ok"] is true and the layer of button "A" of tCard is 1 and the label of button "A" of tCard is empty
end TestUndoLeavesALayerTheBatchDidNotSet

--------------------------------------------------------------------------------
-- A widget's own properties

-- A widget's own properties are in no list of properties, so Undo did not
-- see that the user had set one on a widget a batch made, and deleted the
-- widget without asking. A run that set only such a property was said to
-- have left the stack as it was, and could not be undone
on TestUndoSeesAWidgetsOwnProperties
   local tStack, tCard, tApplied, tUndone, tRan
   TestSkipIfNot "extension", "com.livecode.library.widgetutils,com.livecode.widget.clock"
   TestLoadExtension "com.livecode.library.widgetutils"
   TestLoadExtension "com.livecode.widget.clock"
   put TestUserStack() into tStack
   put the long id of card 1 of tStack into tCard
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`widget`,`widget_kind`:`com.livecode.widget.clock`,`name`:`Clock`}]}", tStack)) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "the widget is made", tApplied["ok"] is true and there is a widget "Clock" of tCard
   -- By hand
   set the timeZone of widget "Clock" of tCard to 7200
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestAssert "Undo asks about the widget first", tUndone["ok"] is false and tUndone["changed"] contains "Clock"
   TestAssert "and the widget is there still, as the user set it", there is a widget "Clock" of tCard
   put xtaBuildUndo(tApplied["entry"], true) into tUndone
   TestAssert "after a yes it is undone", tUndone["ok"] is true and there is not a widget "Clock" of tCard
   -- A widget that nobody changed is undone without a question
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`widget`,`widget_kind`:`com.livecode.widget.clock`,`name`:`Clock`}]}", tStack)) into tApplied
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestAssert "a widget nobody changed is undone without a question", tApplied["ok"] is true and tUndone["ok"] is true and there is not a widget "Clock" of tCard
end TestUndoSeesAWidgetsOwnProperties

--------------------------------------------------------------------------------
-- A run in the sandbox that changes the user's stacks

-- Code in the sandbox can name a stack of the user's and change it.
-- Nothing was kept of the stack before such a run and the run made no
-- entry, so Undo could not take the change back. Now the stack is looked
-- after as the stack of a run on a stack is, and the run's entry takes it
-- back; also when the code that names it is in the run's handlers, or is
-- built as the code runs
on TestASandboxRunThatChangesAStackCanBeUndone
   local tStack, tDump, tRun, tRan, tEntries, tUndone
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   put TestRunPlan("{`code`:`delete button \`Go\` of card 1 of stack \`xtaTestUserStack\`\n" & \
         "set the script of stack \`xtaTestUserStack\` to \`-- gone\`\n" & \
         "put 3 into field \`Notes\` of card 1 of stack \`xtaTestUserStack\``}", tStack) into tRun
   TestDiagnostic tRun["problems"]
   TestAssert "checked, for the sandbox", tRun["ok"] is true and tRun["where"] is "sandbox"
   put xtaRunCode(tRun) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "it ran, and changed the stack", tRan["ok"] is true and there is not a button "Go" of card 1 of tStack \
         and field "Notes" of card 1 of tStack is 3 and word 1 to -1 of the script of tStack is "-- gone"
   put xtaBuildEntries() into tEntries
   TestAssert "the run is in the journal", tRan["entry"] is 1 and tRan["entries"] is 1 and tEntries[1]["kind"] is "run" \
         and tEntries[1]["state"] is "applied" and tEntries[1]["main"] is kUserStack
   TestAssert "its line there names the stack", tEntries[1]["summary"] is ("Ran code in a sandbox that changed the stack" && quote & kUserStack & quote)
   TestAssert "the result names the stack it changed", tRan["changed"] is kUserStack and tRan["cannotUndo"] is empty and tRan["watched"] is 1
   TestAssert "in words for the model", tRan["text"] contains ("The run changed the user's stack" && quote & kUserStack & quote & ".") \
         and tRan["text"] contains "so this can be undone"
   TestAssert "and for the user", tRan["summary"] is ("Ran the code in a sandbox: no error. It changed the stack" && quote & kUserStack & quote)
   TestAssert "the IDE is told that the stack has changes not saved", kUserStack is among the lines of xtaTestEdited()
   put xtaBuildUndo(tRan["entry"], false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "undone", tUndone["ok"] is true
   put the long id of stack kUserStack into tStack
   TestAssertSameDump "the stack is as it was (gate 2)", tDump, xtaStackDump(tStack)
   TestAssert "and still unsaved", the fileName of stack kUserStack is empty

   -- The stack named in a handler of the run
   put xtaRunCode(TestRunPlan("{`code`:`wipe`,`handlers`:`command wipe\n  delete button \`Go\` of card 1 of stack \`xtaTestUserStack\`\nend wipe`}", tStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "a handler of the run that changes the stack", tRan["ok"] is true and tRan["entry"] is 2 \
         and there is not a button "Go" of card 1 of stack kUserStack
   put xtaBuildUndo(2, false) into tUndone
   TestAssert "is undone the same way", tUndone["ok"] is true and there is a button "Go" of card 1 of stack kUserStack

   -- A name that the code puts together as it runs is in no text to read:
   -- such code is looked after for every stack of the user's
   put xtaRunCode(TestRunPlan("{`code`:`do \`delete button 1 of card 1 of st\` & \`ack \` & quote & \`xtaTestUser\` & \`Stack\` & quote`}", \
         the long id of stack kUserStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "code that it builds as it runs", tRan["ok"] is true and tRan["entry"] is 3 and tRan["changed"] is kUserStack
   put xtaBuildUndo(3, false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "is undone too", tUndone["ok"] is true
   TestAssertSameDump "and the stack is as it was", tDump, xtaStackDump(the long id of stack kUserStack)
end TestASandboxRunThatChangesAStackCanBeUndone

-- A run in the sandbox that only reads a stack of the user's keeps
-- nothing of it, as a run on a stack that only read it: no entry, the
-- answer as it was, and the checkpoint saved before the run deleted
on TestASandboxRunThatOnlyReadsKeepsNothing
   local tStack, tRan, tCheckpoint, tFolder
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put xtaRunCode(TestRunPlan("{`code`:`put the number of cards of stack \`xtaTestUserStack\``}", tStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "it ran and read the stack", tRan["ok"] is true and tRan["output"] is 2
   TestAssert "the stack was looked after", tRan["watched"] is 1
   TestAssert "no entry", tRan["entry"] is empty and tRan["entries"] is empty and the number of elements of xtaBuildEntries() is 0
   TestAssert "the answer is as it was", tRan["summary"] is "Ran the code in a sandbox: no error" \
         and tRan["changed"] is empty and the number of lines of tRan["text"] is 3 and line 2 to 3 of tRan["text"] is ("It put into the Message Box:" & return & "2")
   TestAssert "the IDE is not told of changes", xtaTestEdited() is empty
   -- The next checkpoint is the second: the first was the run's
   put xtaCheckpointSave(tStack) into tCheckpoint
   set the itemDelimiter to slash
   put item 1 to -2 of tCheckpoint into tFolder
   TestDiagnostic tCheckpoint & return & files(tFolder)
   TestAssert "a checkpoint was saved before the run", the last item of tCheckpoint is "checkpoint-2.livecode"
   TestAssert "and deleted after it", files(tFolder) is "checkpoint-2.livecode"
end TestASandboxRunThatOnlyReadsKeepsNothing

-- Code that names no stack of the user's, and cannot reach one, runs as
-- it did: no stack is looked at and no checkpoint is saved
on TestASandboxRunThatNamesNoStackTakesNothing
   local tStack, tRan, tCheckpoint
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put xtaRunCode(TestRunPlan("{`code`:`put double(21)`,`handlers`:`function double pX\n  return pX * 2\nend double`}", tStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "it ran", tRan["ok"] is true and tRan["output"] is 42
   TestAssert "no stack was looked after", tRan["watched"] is 0 and tRan["entry"] is empty and tRan["changed"] is empty
   put xtaRunCode(TestRunPlan("{`code`:`set the cMark of this stack to 1\nput the number of cards of this stack`}", tStack)) into tRan
   TestAssert "nor for this stack, which is the sandbox", tRan["ok"] is true and tRan["output"] is 1 and tRan["watched"] is 0
   TestAssert "the answer is as it was", tRan["summary"] is "Ran the code in a sandbox: no error" \
         and the number of lines of tRan["text"] is 3 and line 2 to 3 of tRan["text"] is ("It put into the Message Box:" & return & "1")
   TestAssert "and the journal is empty", the number of elements of xtaBuildEntries() is 0
   -- The first checkpoint ever saved is the one saved here
   put xtaCheckpointSave(tStack) into tCheckpoint
   set the itemDelimiter to slash
   TestDiagnostic tCheckpoint
   TestAssert "no checkpoint was saved for either run", the last item of tCheckpoint is "checkpoint-1.livecode"
end TestASandboxRunThatNamesNoStackTakesNothing

-- A run's entry is one of its stack's entries: Undo of a change made
-- before the run takes the run back first, and Undo asks when the user
-- changed the stack after the run
on TestASandboxRunsEntryIsUndoneWithTheOthers
   local tStack, tDump, tApplied, tRan, tUndone
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Before`}]}", tStack)) into tApplied
   TestAssert "a change before the run", tApplied["ok"] is true and tApplied["entry"] is 1
   put xtaRunCode(TestRunPlan("{`code`:`put \`by the run\` into field \`Notes\` of card 1 of stack \`xtaTestUserStack\``}", tStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "the run changed the stack", tRan["ok"] is true and tRan["entry"] is 2
   -- The user works on after the run
   create field "UsersWork" in card 1 of tStack
   put xtaBuildUndo(2, false) into tUndone
   TestDiagnostic tUndone["changed"]
   TestAssert "undo asks first", tUndone["ok"] is false and tUndone["changed"] is not empty and tUndone["undone"] is empty
   TestAssert "and the user's work is still there", there is a field "UsersWork" of card 1 of tStack and field "Notes" of card 1 of tStack is "by the run"
   put xtaBuildUndo(1, true) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "the run is undone first, then the change before it", tUndone["ok"] is true and tUndone["undone"] is ("2" & return & "1" & return)
   TestAssertSameDump "the stack is as it was", tDump, xtaStackDump(the long id of stack kUserStack)
end TestASandboxRunsEntryIsUndoneWithTheOthers

-- Code that can reach any stack is looked after for every stack of the
-- user's, and each one it changes gets an entry of its own. Three stacks
-- at most get a checkpoint, those that the code names first: a change to a
-- stack past them is told as one that cannot be undone. No checkpoint is
-- left that no entry holds.
on TestASandboxRunPastTheCheckpointLimit
   local tIndex, tRan, tEntries, tName, tFolder, tCheckpoint, tUndone, tStack
   TestSkipIfNot "shell"
   repeat with tIndex = 1 to 7
      get TestNewStack("xtaTestW" & tIndex)
   end repeat
   TestDiagnostic the mainStacks
   TestDiagnostic the openStacks
   -- Four stacks named and changed: three checkpoints
   put xtaRunCode(TestRunPlan("{`code`:`set the cMark of stack \`xtaTestW1\` to 1\nset the cMark of stack \`xtaTestW2\` to 1\n" & \
         "set the cMark of stack \`xtaTestW3\` to 1\nset the cMark of stack \`xtaTestW4\` to 1`}", empty)) into tRan
   TestDiagnostic tRan["text"]
   TestDiagnostic tRan["summary"]
   TestAssert "it ran", tRan["ok"] is true and tRan["watched"] is 4
   put xtaBuildEntries() into tEntries
   TestAssert "three of the four have an entry", the number of lines of tRan["entries"] is 3 and the number of elements of tEntries is 3 \
         and tRan["entry"] is 1 and tRan["entries"] is ("1" & return & "2" & return & "3")
   TestAssert "all four are named as changed", the number of lines of tRan["changed"] is 4 and the number of lines of tRan["cannotUndo"] is 1
   put tRan["cannotUndo"] into tName
   TestAssert "the fourth is said to be one that cannot be undone", tRan["text"] contains ("The run changed the stack" && quote & tName & quote && "too, and this cannot be undone") \
         and tRan["text"] contains "saves 3 stacks at most" and tRan["summary"] ends with (". Its change to" && quote & tName & quote && "cannot be undone")
   TestAssert "each of the others can be", tRan["text"] contains "The run changed 3 of the user's stacks:" and tRan["text"] contains "so each change can be undone"
   TestAssert "the IDE is told of all four", the number of lines of xtaTestEdited() is 4
   put xtaCheckpointSave(the long id of stack "xtaTestW7") into tCheckpoint
   set the itemDelimiter to slash
   put item 1 to -2 of tCheckpoint into tFolder
   delete file tCheckpoint
   TestDiagnostic files(tFolder)
   TestAssert "three checkpoints are kept, one for each entry", the number of lines of files(tFolder) is 3
   -- Each entry takes back its own stack
   put xtaBuildUndo(2, false) into tUndone
   TestAssert "one of them undone", tUndone["ok"] is true and tUndone["undone"] is ("2" & return)
   put 0 into tIndex
   repeat for each line tStack in tRan["changed"]
      if the cMark of stack tStack is 1 then
         add 1 to tIndex
      end if
   end repeat
   TestAssert "takes back that stack alone", tIndex is 3 and the cMark of stack tEntries[2]["main"] is empty
   put xtaBuildUndoAll(false) into tUndone
   TestAssert "the rest are undone with Undo All", tUndone["ok"] is true and the cMark of stack tEntries[1]["main"] is empty \
         and the cMark of stack tEntries[3]["main"] is empty
   TestAssert "and the change that could not be undone stays", the cMark of stack tName is 1

   -- A stack that the code names comes before those it can only reach
   -- (the topStack): W4 is not among the first three stacks in memory,
   -- nor among the three in front
   put xtaRunCode(TestRunPlan("{`code`:`set the cMark of stack \`xtaTestW4\` to 2\nput the short name of the topStack`}", empty)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "every stack is looked after", tRan["ok"] is true and tRan["watched"] >= 7
   TestAssert "and the one named has its checkpoint", tRan["changed"] is "xtaTestW4" and tRan["cannotUndo"] is empty and tRan["entry"] is 4
   put xtaCheckpointSave(the long id of stack "xtaTestW7") into tCheckpoint
   delete file tCheckpoint
   TestDiagnostic files(tFolder)
   TestAssert "the checkpoints of the stacks left as they were are gone: one is kept for the entry that can still be undone", \
         the number of lines of files(tFolder) is 1 and the number of elements of xtaBuildEntries() is 4
   put xtaBuildUndo(4, false) into tUndone
   TestAssert "it is undone", tUndone["ok"] is true and the cMark of stack "xtaTestW4" is 1
end TestASandboxRunPastTheCheckpointLimit

-- A run in the sandbox that renames a stack of the user's, or closes one,
-- is answered for and never throws: the entry of a renamed stack follows
-- the new name, and a stack that is not open any more is named as what
-- cannot be undone, with its checkpoint held by an entry that says so
on TestASandboxRunThatRenamesOrClosesAStack
   local tStack, tOther, tRan, tError, tEntries, tUndone, tCheckpoint, tFolder
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestNewStack("xtaTestOtherStack") into tOther
   create button "Theirs" in card 1 of tOther
   try
      put xtaRunCode(TestRunPlan("{`code`:`set the name of stack \`xtaTestUserStack\` to \`xtaRenamedInRun\`\n" & \
            "put 5 into field \`Notes\` of card 1 of stack \`xtaRenamedInRun\``}", tStack)) into tRan
   catch tError
      TestDiagnostic "xtaRunCode threw:" && tError
   end try
   TestDiagnostic tRan["text"]
   TestAssert "a run that renames a stack is answered for", tError is empty and tRan["ok"] is true
   TestAssert "the stack has its new name", there is a stack "xtaRenamedInRun" and kUserStack is not among the lines of the mainStacks
   put xtaBuildEntries() into tEntries
   TestAssert "the run's entry is under the new name", tRan["entry"] is 1 and tEntries[1]["main"] is "xtaRenamedInRun" \
         and tRan["changed"] is "xtaRenamedInRun"
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   TestAssert "and is undone into the stack as it is named now", tUndone["ok"] is true \
         and field "Notes" of card 1 of stack "xtaRenamedInRun" is "hello" and the fileName of stack "xtaRenamedInRun" is empty

   put empty into tError
   try
      put xtaRunCode(TestRunPlan("{`code`:`delete stack \`xtaTestOtherStack\``}", the long id of stack "xtaRenamedInRun")) into tRan
   catch tError
      TestDiagnostic "xtaRunCode threw:" && tError
   end try
   TestDiagnostic tRan["text"]
   TestAssert "a run that closes a stack is answered for", tError is empty and tRan["ok"] is true
   TestAssert "the stack is closed", "xtaTestOtherStack" is not among the lines of the mainStacks
   TestAssert "no entry is given as one that takes it back", tRan["entry"] is empty and tRan["entries"] is empty
   TestAssert "the stack is named as what cannot be undone", tRan["changed"] is "xtaTestOtherStack" and tRan["cannotUndo"] is "xtaTestOtherStack" \
         and tRan["text"] contains ("The stack" && quote & "xtaTestOtherStack" & quote && "is not open any more after this run") \
         and tRan["text"] contains "cannot be undone" and tRan["summary"] contains "is not open any more"
   put xtaBuildEntries() into tEntries
   TestAssert "the journal has it, as what cannot be undone", the number of elements of tEntries is 2 and tEntries[2]["state"] is "closed"
   put xtaBuildUndo(2, false) into tUndone
   TestAssert "and undo says so", tUndone["ok"] is false and tUndone["error"] contains "closed"
   put xtaCheckpointSave(the long id of stack "xtaRenamedInRun") into tCheckpoint
   set the itemDelimiter to slash
   put item 1 to -2 of tCheckpoint into tFolder
   delete file tCheckpoint
   TestDiagnostic files(tFolder)
   TestAssert "no checkpoint is left but that of the stack the run closed", the number of lines of files(tFolder) is 1
end TestASandboxRunThatRenamesOrClosesAStack

-- A run in the sandbox that makes one stack of the user's part of another:
-- going back to the checkpoint of the second would take the first out of
-- memory with all that is in it, so neither change is one that Undo takes
-- back, and the run says so
on TestASandboxRunThatMakesAStackPartOfAnother
   local tStack, tOther, tRan, tError, tEntries, tUndone
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestNewStack("xtaTestOtherStack") into tOther
   create button "Theirs" in card 1 of tOther
   try
      put xtaRunCode(TestRunPlan("{`code`:`set the mainStack of stack \`xtaTestUserStack\` to \`xtaTestOtherStack\``}", tStack)) into tRan
   catch tError
      TestDiagnostic "xtaRunCode threw:" && tError
   end try
   TestDiagnostic tRan["text"]
   TestAssert "the run is answered for", tError is empty and tRan["ok"] is true and tRan["watched"] >= 2
   TestAssert "the stack is part of the other now", kUserStack is among the lines of the substacks of stack "xtaTestOtherStack"
   TestAssert "no entry is given as one that takes the run back", tRan["entry"] is empty and tRan["entries"] is empty
   TestAssert "both stacks are named as what cannot be undone", kUserStack is among the lines of tRan["cannotUndo"] \
         and "xtaTestOtherStack" is among the lines of tRan["cannotUndo"]
   TestAssert "and why", tRan["text"] contains ("the run made the stack" && quote & kUserStack & quote && "part of it") \
         and tRan["text"] contains ("The stack" && quote & kUserStack & quote && "is not open any more after this run")
   put xtaBuildEntries() into tEntries
   TestAssert "the journal has no entry that can be undone", the number of elements of tEntries is 1 and tEntries[1]["state"] is "closed" \
         and tEntries[1]["main"] is kUserStack
   put xtaBuildUndoAll(true) into tUndone
   TestAssert "nothing is undone", tUndone["ok"] is false and tUndone["undone"] is empty
   TestAssert "and nothing of either stack is lost", there is a button "Theirs" of card 1 of stack "xtaTestOtherStack" \
         and field "Notes" of card 1 of stack kUserStack of stack "xtaTestOtherStack" is "hello"
end TestASandboxRunThatMakesAStackPartOfAnother

-- A stack whose checkpoint cannot be saved does not keep a run in the
-- sandbox from running, as none was saved for it before: the change is
-- told as one that cannot be undone, with the reason. And a stack that
-- the run makes and leaves is named, since Undo does not take it away.
on TestASandboxRunWhoseCheckpointCannotBeSaved
   local tStack, tCheckpoint, tFolder, tRan, tUndone
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   -- Where the next checkpoint would be written, there is a folder
   put xtaCheckpointSave(tStack) into tCheckpoint
   set the itemDelimiter to slash
   put item 1 to -2 of tCheckpoint into tFolder
   delete file tCheckpoint
   create folder (tFolder & "/checkpoint-2.livecode")
   put xtaRunCode(TestRunPlan("{`code`:`set the cMark of stack \`xtaTestUserStack\` to 1`}", tStack)) into tRan
   delete folder (tFolder & "/checkpoint-2.livecode")
   TestDiagnostic tRan["text"]
   TestAssert "it ran all the same", tRan["ok"] is true and the cMark of tStack is 1 and tRan["watched"] is 1
   TestAssert "with no entry", tRan["entry"] is empty and the number of elements of xtaBuildEntries() is 0
   TestAssert "the change is told as one that cannot be undone, and why", tRan["cannotUndo"] is kUserStack \
         and tRan["text"] contains ("The run changed the stack" && quote & kUserStack & quote & ", and this cannot be undone: its checkpoint could not be saved") \
         and tRan["summary"] ends with (". It changed the stack" && quote & kUserStack & quote & ", which cannot be undone")
   TestAssert "the IDE is told that the stack has changes not saved", kUserStack is among the lines of xtaTestEdited()

   -- The next run's checkpoint is saved, and the run also makes a stack
   put xtaRunCode(TestRunPlan("{`code`:`create invisible stack \`xtaTestMade\`\nset the cMark of stack \`xtaTestUserStack\` to 2`}", tStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "a run that changes a stack and makes another", tRan["ok"] is true and tRan["entry"] is 1 and tRan["changed"] is kUserStack
   TestAssert "names the stack it left", tRan["text"] contains ("The run also left a new stack in memory," && quote & "xtaTestMade" & quote & ": undoing does not take it away.")
   put xtaBuildUndo(1, false) into tUndone
   TestAssert "undo takes back the change", tUndone["ok"] is true and the cMark of stack kUserStack is 1
   TestAssert "and leaves the new stack", there is a stack "xtaTestMade"
   delete stack "xtaTestMade"
end TestASandboxRunWhoseCheckpointCannotBeSaved

--------------------------------------------------------------------------------
-- A name from a model loads no stack file

-- What the stack files of these tests did when they were opened
global gXtaTestOpened

-- Two stack files that a name alone reaches, and their folder: a file
-- named "xtaTestInFolder" in the current folder, and a file that the
-- stackFiles of the stack "xtaTestHolder", the defaultStack from here,
-- give for "xtaTestInFiles". Neither stack is in memory, and each one
-- says so when it is opened.
private function TestStackFilesByName
   local tFolder, tName, tScript
   put specialFolderPath("temporary") & "/xta-test-names-" & the milliseconds into tFolder
   create folder tFolder
   put "on preOpenStack" & return & "   global gXtaTestOpened" & return & "   put the short name of me & return after gXtaTestOpened" & return & \
         "end preOpenStack" into tScript
   repeat for each item tName in "xtaTestInFolder,xtaTestInFiles"
      create stack tName
      create field "From the file"
      if tName is "xtaTestInFolder" then
         set the fileName of stack tName to tFolder & "/" & tName
      else
         set the fileName of stack tName to tFolder & "/elsewhere.livecode"
      end if
      set the script of stack tName to tScript
      save stack tName
      delete stack tName
   end repeat
   put empty into gXtaTestOpened
   create stack "xtaTestHolder"
   set the stackFiles of stack "xtaTestHolder" to "xtaTestInFiles," & tFolder & "/elsewhere.livecode"
   set the defaultFolder to tFolder
   set the defaultStack to "xtaTestHolder"
   return tFolder
end TestStackFilesByName

-- True when no stack in memory comes from a file of pFolder, and none of
-- the files' stacks was opened
private function TestNoFileLoaded pFolder
   local tName
   repeat for each line tName in the mainStacks
      if the effective filename of stack tName begins with pFolder then
         return false
      end if
   end repeat
   return gXtaTestOpened is empty
end TestNoFileLoaded

private command TestStackFilesGone pFolder
   local tName
   set the defaultFolder to specialFolderPath("temporary")
   repeat for each item tName in "xtaTestInFolder,xtaTestInFiles,xtaTestHolder"
      if tName is among the lines of the mainStacks then
         delete stack tName
      end if
   end repeat
   delete file pFolder & "/xtaTestInFolder"
   delete file pFolder & "/elsewhere.livecode"
   delete folder pFolder
end TestStackFilesGone

-- The name of a new stack is looked for among the stacks in memory. "there
-- is a stack" goes on to a file of that name, in the current folder or
-- through the stackFiles of the defaultStack, and loads it: the name was
-- then refused as open already, and a stack nobody opened was in memory.
on TestANewStacksNameLoadsNoFile
   local tFolder, tName, tPlan, tApplied, tUndone
   put TestStackFilesByName() into tFolder
   repeat for each item tName in "xtaTestInFolder,xtaTestInFiles"
      put TestPlan("{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`" & tName & "`},{`action`:`create`,`kind`:`button`,`name`:`OK`}]}", empty) into tPlan
      TestDiagnostic tPlan["problems"]
      TestAssert tName & ": the name is free, with no stack of that name in memory", tPlan["ok"] is true and tPlan["newStack"] is true
      TestAssert tName & ": and checking the batch loaded no file", TestNoFileLoaded(tFolder)
      set the defaultStack to "xtaTestHolder"
      put xtaBuildApply(tPlan) into tApplied
      TestDiagnostic tApplied["error"]
      TestAssert tName & ": the new stack is made", tApplied["ok"] is true and tName is among the lines of the mainStacks
      if tName is among the lines of the mainStacks then
         TestAssert tName & ": a new one, not the file's", there is a button "OK" of stack tName and there is not a field "From the file" of stack tName \
               and TestNoFileLoaded(tFolder)
      end if
      set the defaultStack to "xtaTestHolder"
      put xtaBuildUndo(tApplied["entry"]) into tUndone
      TestDiagnostic tUndone["error"]
      TestAssert tName & ": Undo takes the new stack away", tUndone["ok"] is true and tName is not among the lines of the mainStacks
      TestAssert tName & ": and loads no file either", TestNoFileLoaded(tFolder)
   end repeat
   -- A stack of that name in memory is still in the way
   create stack "xtaTestInFolder"
   set the defaultStack to "xtaTestHolder"
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`xtaTestInFolder`}]}", empty) into tPlan
   TestAssert "a stack of that name in memory is open already", tPlan["ok"] is false and tPlan["problems"] contains "open already"
   delete stack "xtaTestInFolder"
   -- And one opened between the check and the apply
   put TestPlan("{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`xtaTestInFiles`}]}", empty) into tPlan
   create stack "xtaTestInFiles"
   set the defaultStack to "xtaTestHolder"
   put xtaBuildApply(tPlan) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "one opened meanwhile stops the batch", tApplied["ok"] is not true and tApplied["error"] contains "was opened meanwhile"
   delete stack "xtaTestInFiles"
   TestAssert "no file was loaded for any of it", TestNoFileLoaded(tFolder)
   TestStackFilesGone tFolder
end TestANewStacksNameLoadsNoFile

-- Going back to a checkpoint of a stack that was renamed since: the stack
-- comes back under the name it has in the checkpoint, and is given its
-- new name again. Asked with "there is a stack", a file named as the new
-- name was loaded and taken for the stack: the user's stack kept the old
-- name and the checkpoint as its file.
on TestGoingBackToACheckpointLoadsNoFile
   local tFolder, tStack, tDump, tRun, tRan, tUndone, tPath
   put TestStackFilesByName() into tFolder
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   put TestRunPlan("{`code`:`set the name of this stack to \`xtaTestInFolder\`; put \`changed\` into field \`Notes\``,`where`:`stack`}", tStack) into tRun
   TestDiagnostic tRun["problems"]
   put xtaRunCode(tRun) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "the run renamed the stack", tRan["ok"] is true and tRan["entry"] is 1 and "xtaTestInFolder" is among the lines of the mainStacks \
         and kUserStack is not among the lines of the mainStacks
   put xtaBuildUndo(1) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "Undo goes back to the checkpoint", tUndone["ok"] is true
   TestAssert "the stack keeps its new name", "xtaTestInFolder" is among the lines of the mainStacks and kUserStack is not among the lines of the mainStacks
   if "xtaTestInFolder" is among the lines of the mainStacks then
      TestAssert "with what it held before the run", field "Notes" of card "Main" of stack "xtaTestInFolder" is "hello" \
            and there is not a field "From the file" of stack "xtaTestInFolder"
      TestAssert "and no file of its own, as before", the effective filename of stack "xtaTestInFolder" is empty
   end if
   TestAssert "no file was loaded", TestNoFileLoaded(tFolder)
   repeat for each item tRun in "xtaTestInFolder," & kUserStack
      if tRun is among the lines of the mainStacks then
         delete stack tRun
      end if
   end repeat
   -- A caller that does not say which name the checkpoint holds: the stack
   -- comes back under its old name, and a file named as the new one was
   -- loaded and had its own file taken from it
   put TestUserStack() into tStack
   put xtaCheckpointSave(tStack) into tPath
   set the name of tStack to "xtaTestInFolder"
   get xtaCheckpointRestore(tPath, the long id of stack "xtaTestInFolder", empty)
   TestAssert "going back with no name given loads no file either", "xtaTestInFolder" is not among the lines of the mainStacks \
         and kUserStack is among the lines of the mainStacks and TestNoFileLoaded(tFolder)
   repeat for each item tRun in "xtaTestInFolder," & kUserStack
      if tRun is among the lines of the mainStacks then
         delete stack tRun
      end if
   end repeat
   TestStackFilesGone tFolder
end TestGoingBackToACheckpointLoadsNoFile

-- kill ends another process, which cannot be undone, so it is "other
-- programs" whatever signal it carries: a signal between kill and process
-- (kill 9 process X, kill `HUP` process X) once hid it from the scan
on TestKillProcessIsOtherPrograms
   TestAssert "kill process", "other programs" is among the lines of TestRisks("kill process tProc")
   TestAssert "kill with a number signal", "other programs" is among the lines of TestRisks("kill 9 process tProc")
   TestAssert "kill with a named signal", "other programs" is among the lines of TestRisks("kill QUIT process tProc")
   TestAssert "kill with a signal in a literal", "other programs" is among the lines of TestRisks("kill `HUP` process tProc")
end TestKillProcessIsOtherPrograms

-- The other ways that what the scan names is written, one line of code
-- for each
on TestRiskScanReadsEachWayItIsWritten
   local tScan
   TestAssert "stop using", "scripts that stay in use" is among the lines of TestRisks("stop using stack tName")
   TestAssert "an extension loaded", "scripts that stay in use" is among the lines of TestRisks("load extension from file tPath")
   TestAssert "an extension unloaded", "scripts that stay in use" is among the lines of TestRisks("unload extension tName")
   TestAssert "a script taken out of use", "scripts that stay in use" is among the lines of TestRisks("remove the script of button 1 from back")
   TestAssert "type", "the mouse, the keyboard or the menus" is among the lines of TestRisks("type tText")
   TestAssert "drag", "the mouse, the keyboard or the menus" is among the lines of TestRisks("drag from 10,10 to 90,90")
   TestAssert "doMenu", "the mouse, the keyboard or the menus" is among the lines of TestRisks("doMenu `New Card`")
   TestAssert "the screenMouseLoc", "the mouse, the keyboard or the menus" is among the lines of TestRisks("set the screenMouseLoc to 10,10")
   TestAssert "the names of the globals", "global variables" is among the lines of TestRisks("put the globalNames into tX")
   TestAssert "a behavior set", "scripts it changes" is among the lines of TestRisks("set the behavior of button 1 to tRef")
   TestAssert "a parentScript set", "scripts it changes" is among the lines of TestRisks("set the parentScript of button 1 to tRef")
   TestAssert "a tool chosen", "settings that stay changed" is among the lines of TestRisks("choose browse tool")
   TestAssert "the control under the mouse", "other stacks" is among the lines of TestRisks("put the mouseControl into tX")
   TestAssert "what is selected", "other stacks" is among the lines of TestRisks("put the selectedObjects into tX")
   TestAssert "the field clicked", "other stacks" is among the lines of TestRisks("put the clickField into tX")
   TestAssert "the windows", "other stacks" is among the lines of TestRisks("put the windows into tX")
   TestAssert "a stack named in two parts", "other stacks" is among the lines of TestRisks("put the number of cards of (`stack ` & tName) into tX")
   put TestScan("call `refresh` of card 1") into tScan
   TestAssert "a message called", tScan["unseen"] contains "sends messages"
   TestAssert "the file of a picture", "files" is among the lines of TestRisks("set the fileName of image 1 to tPath")
   TestAssert "XML read from a file", "files" is among the lines of TestRisks("get revXMLCreateTreeFromFile(tPath, false, true, false)")
   TestAssert "revGoURL", "other programs" is among the lines of TestRisks("revGoURL tAddress")
   TestAssert "a message to a program", "other programs" is among the lines of TestRisks("send tText to program tName")
   TestAssert "a process written to", "other programs" is among the lines of TestRisks("write tText to process tName")
   TestAssert "tsNet", "the network" is among the lines of TestRisks("get tsNetGetSync(tAddress, tHeaders, tOut, tBytes, tResult)")
   TestAssert "a host looked up", "the network" is among the lines of TestRisks("get hostNameToAddress(tName)")
   TestAssert "the IDE's own save", "stacks saved, closed or deleted" is among the lines of TestRisks("revSaveAsStandalone tName")
   TestAssert "debugDo", "code it builds as it runs" is among the lines of TestRisks("debugDo tText")
end TestRiskScanReadsEachWayItIsWritten

-- The libraries' commands and the engine's words that begin with rev can be
-- written with oxt too, and are the same risk
on TestRiskScanReadsBothBeginningsOfAName
   local tCode, tRisk, tCodes, tLine
   put "revCopyFile tFrom, tTo|files" & return & \
         "revDeleteFolder tFolder|files" & return & \
         "revZipOpenArchive tPath, `write`|files" & return & \
         "get revXMLCreateTreeFromFile(tPath, false, true, false)|files" & return & \
         "get revBrowserOpen(the windowId of this stack, tAddress)|the network" & return & \
         "revGoURL tAddress|other programs" & return & \
         "revMail tAddress|other programs" & return & \
         "revExecuteSQL tID, tText|databases" & return & \
         "get revdb_execute(tID, tText)|databases" & return & \
         "revPrintText tText|printing" & return & \
         "put the revLoadedStacks into tX|other stacks" & return & \
         "set the revLibraryMapping[tName] to tPath|settings that stay changed" into tCodes
   set the itemDelimiter to "|"
   repeat for each line tLine in tCodes
      put item 1 of tLine into tCode
      put item 2 of tLine into tRisk
      TestAssert tCode, tRisk is among the lines of TestRisks(tCode)
      put replaceText(tCode, "\brev(?=[A-Zd])", "oxt") into tCode
      TestAssert tCode, tCode contains "oxt" and tRisk is among the lines of TestRisks(tCode)
   end repeat
end TestRiskScanReadsBothBeginningsOfAName

-- The note that a run's stack was not used, when only one of the two
-- members that name it is given
on TestRunSaysWhenTheStackOrTheTargetAloneWasNotUsed
   local tStack, tRun
   put TestUserStack() into tStack
   put TestRunPlan("{`code`:`put 1`,`target`:1002}", tStack) into tRun
   TestAssert "a target alone", tRun["ok"] is true and tRun["where"] is "sandbox" and tRun["note"] contains "ran in the sandbox"
   put TestRunPlan("{`code`:`put 1`,`stack`:`xtaTestUserStack`}", tStack) into tRun
   TestAssert "a stack alone", tRun["ok"] is true and tRun["where"] is "sandbox" and tRun["note"] contains "ran in the sandbox"
end TestRunSaysWhenTheStackOrTheTargetAloneWasNotUsed

--------------------------------------------------------------------------------
-- Which stack files a tool may load, and by which path a file is known

-- A stack that one of the user's stacks in memory names in its stackFiles
-- is a stack of the user's program: the engine loaded its file at the
-- mention of the name, and then no name loaded a file, so it was not
-- found. Its file is answered as a path given outright is: with "file",
-- for the plugin to ask the user, and loaded once they said yes.
on TestAStackInTheUsersStackFilesIsAFileToAskAbout
   local tFolder, tStack, tFile, tHolder, tTarget, tPlan, tName, tOldFolder
   put TestRealTemporary() & "/xtatest-listed-" & the milliseconds & "-" & random(100000) into tFolder
   put TestUserStack() into tStack
   get TestStackIn("xtaTestListed", tFolder & "/app")
   save tStack as (tFolder & "/app/" & kUserStack & ".livecode")
   get TestStackIn("xtaTestPart", tFolder & "/app/parts")
   put TestStackIn("xtaTestHolderFile", tFolder & "/app") into tHolder
   create invisible stack "xtaTestSubInFile"
   set the mainStack of stack "xtaTestSubInFile" to "xtaTestHolderFile"
   save tHolder
   get TestStackIn("xtaTestOfTheIDE", tFolder & "/app")
   repeat for each item tName in "xtaTestListed,xtaTestPart,xtaTestHolderFile,xtaTestOfTheIDE"
      delete stack tName
   end repeat
   put tFolder & "/app/xtaTestListed.livecode" into tFile
   set the stackFiles of tStack to "xtaTestListed," & tFile & return & "xtaTestPart,parts/xtaTestPart.livecode" & return & \
         "xtaTestSubInFile,xtaTestHolderFile.livecode" & return & "xtaTestAnotherName,xtaTestHolderFile.livecode" & return & "xtaTestGone,gone.livecode"

   put xtaTargetStack("xtaTestListed", tStack) into tTarget
   TestDiagnostic tTarget["problem"]
   TestAssert "a listed name is a stack file to ask about, and nothing is loaded", tTarget["stack"] is empty and tTarget["file"] is tFile \
         and tTarget["problem"] contains "is not open" and "xtaTestListed" is not among the lines of the mainStacks
   put xtaTargetStack("XTATESTLISTED", empty) into tTarget
   TestAssert "in any case, and with no stack worked on", tTarget["file"] is tFile
   put TestPlan("{`stack`:`xtaTestListed`,`changes`:[{`action`:`create`,`kind`:`button`}]}", tStack) into tPlan
   TestAssert "a batch of changes loads nothing either", tPlan["ok"] is false and tPlan["problems"] contains "is not open" \
         and "xtaTestListed" is not among the lines of the mainStacks
   -- A file not given whole is beside the stack that lists it
   put the defaultFolder into tOldFolder
   set the defaultFolder to specialFolderPath("temporary")
   put xtaTargetStack("xtaTestPart", tStack) into tTarget
   set the defaultFolder to tOldFolder
   TestAssert "a file named in part is beside the stack that lists it", tTarget["file"] is (tFolder & "/app/parts/xtaTestPart.livecode")
   put xtaTargetStack("xtaTestGone", tStack) into tTarget
   TestAssert "a listed file that is not there is no stack", tTarget["stack"] is empty and tTarget["file"] is empty \
         and tTarget["problem"] contains "There is no stack named"

   -- Once the user said yes
   xtaBuildAllowStackFile tFile
   put xtaTargetStack("xtaTestListed", tStack) into tTarget
   TestAssert "a listed file the user allowed is loaded", tTarget["problem"] is empty and "xtaTestListed" is among the lines of the mainStacks
   if tTarget["stack"] is not empty then
      TestAssert "and its stack is the answer", the short name of tTarget["stack"] is "xtaTestListed"
   end if
   -- As the engine has it: the stack of that name in the file, a substack
   -- too, and else the file's main stack
   xtaBuildAllowStackFile tFolder & "/app/xtaTestHolderFile.livecode"
   put xtaTargetStack("xtaTestSubInFile", tStack) into tTarget
   TestDiagnostic tTarget["problem"]
   TestAssert "a listed name that a substack in the file has is that substack", tTarget["problem"] is empty \
         and tTarget["stack"] is the long id of stack "xtaTestSubInFile" of stack "xtaTestHolderFile"
   put xtaTargetStack("xtaTestAnotherName", tStack) into tTarget
   TestAssert "a listed name that no stack in the file has is the file's main stack", tTarget["problem"] is empty \
         and tTarget["stack"] is the long id of stack "xtaTestHolderFile"

   -- The stackFiles of a stack of the IDE's are not read
   set the stackFiles of tStack to empty
   create invisible stack "xtaTestIDELister"
   set the _ideoverride of stack "xtaTestIDELister" to true
   set the stackFiles of stack "xtaTestIDELister" to "xtaTestOfTheIDE," & tFolder & "/app/xtaTestOfTheIDE.livecode"
   put xtaTargetStack("xtaTestOfTheIDE", tStack) into tTarget
   TestAssert "a name that only a stack of the IDE's lists is not found", tTarget["stack"] is empty and tTarget["file"] is empty \
         and tTarget["problem"] contains "There is no stack named" and "xtaTestOfTheIDE" is not among the lines of the mainStacks
   -- and a listed file in a folder of the IDE's is the IDE's
   xtaBuildTestOnlyIDEFolders tFolder & "/app/parts"
   set the stackFiles of tStack to "xtaTestPartAgain,parts/xtaTestPart.livecode"
   put xtaTargetStack("xtaTestPartAgain", tStack) into tTarget
   TestAssert "a listed file of the IDE's is refused", tTarget["stack"] is empty and tTarget["file"] is empty \
         and tTarget["problem"] contains "one of the IDE's" and "xtaTestPart" is not among the lines of the mainStacks
   xtaBuildTestOnlyIDEFolders empty
   xtaBuildTestOnlyStackFileRule empty
   repeat for each item tName in "xtaTestListed,xtaTestHolderFile,xtaTestIDELister," & kUserStack
      if tName is among the lines of the mainStacks then
         delete stack tName
      end if
   end repeat
   TestDeleteFolder tFolder
end TestAStackInTheUsersStackFilesIsAFileToAskAbout

-- The forms a listed name may come in, as for a stack in memory, and what
-- a stackFiles list may hold: a stack in memory of that name comes first,
-- a file's path may have commas, and ~ is the home folder for a stack
-- that has no file of its own, as for the engine
on TestAListedStackByEveryFormOfItsName
   local tFolder, tStack, tFile, tComma, tTarget, tWay, tName, tHome, tIsHome
   put TestRealTemporary() & "/xtatest-forms-" & the milliseconds & "-" & random(100000) into tFolder
   put TestUserStack() into tStack
   get TestStackIn("xtaTestListed", tFolder & "/app")
   get TestStackIn("xtaTestComma", tFolder & "/app/a, b")
   save tStack as (tFolder & "/app/" & kUserStack & ".livecode")
   repeat for each item tName in "xtaTestListed,xtaTestComma"
      delete stack tName
   end repeat
   put tFolder & "/app/xtaTestListed.livecode" into tFile
   put tFolder & "/app/a, b/xtaTestComma.livecode" into tComma
   set the stackFiles of tStack to return & "xtaTestListed," & tFile & return & return & "xtaTestComma," & tComma & return & "xtaTestCut,"
   repeat for each line tWay in "xtaTestListed" & return & ("stack" && quote & "xtaTestListed" & quote) & return & (quote & "xtaTestListed" & quote)
      put xtaTargetStack(tWay, tStack) into tTarget
      TestAssert "a listed stack is found as" && tWay, tTarget["file"] is tFile and tTarget["stack"] is empty
   end repeat
   put xtaTargetStack("xtaTestComma", tStack) into tTarget
   TestAssert "a listed file's path may have commas", tTarget["file"] is tComma
   repeat for each item tWay in "xtaTestCut,xtaTest,xtaTestListed."
      put xtaTargetStack(tWay, tStack) into tTarget
      TestAssert "no stack is listed as" && tWay, tTarget["file"] is empty and tTarget["problem"] contains "There is no stack named"
   end repeat
   TestAssert "and nothing was loaded", "xtaTestListed" is not among the lines of the mainStacks and "xtaTestComma" is not among the lines of the mainStacks

   -- A stack in memory of that name is the one meant, as for the engine
   create invisible stack "xtaTestListed"
   put xtaTargetStack("xtaTestListed", tStack) into tTarget
   TestAssert "a stack in memory comes before a listed one of its name", tTarget["file"] is empty and tTarget["problem"] is empty \
         and tTarget["stack"] is the long id of stack "xtaTestListed"
   delete stack "xtaTestListed"

   -- The user said yes: each form reaches the stack
   xtaBuildAllowStackFile tFile
   put xtaTargetStack("stack" && quote & "xtaTestListed" & quote, tStack) into tTarget
   TestAssert "and after a yes its stack is the answer", tTarget["problem"] is empty and tTarget["stack"] is not empty
   if tTarget["stack"] is not empty then
      TestAssert "by its own name", the short name of tTarget["stack"] is "xtaTestListed"
      delete stack "xtaTestListed"
   end if

   -- A stack with no file of its own: ~ is the home folder (Windows has
   -- no such path), and the file is asked about by its whole path
   xtaBuildTestOnlyStackFileRule empty
   if the platform is not "Win32" then
      set the stackFiles of tStack to empty
      create invisible stack "xtaTestUnsaved"
      set the stackFiles of stack "xtaTestUnsaved" to "xtaTestTilde,~/xtaTestListed.livecode"
      put $HOME into tHome
      put tFolder & "/app" into $HOME
      put there is a file "~/xtaTestListed.livecode" into tIsHome
      put xtaTargetStack("xtaTestTilde", tStack) into tTarget
      put tHome into $HOME
      TestDiagnostic tTarget["problem"]
      if tIsHome then
         TestAssert "a file in the home folder is found", tTarget["file"] is tFile
      else
         -- (LiveCode 9.6.3's engine has the folder from the list of users
         -- and not from HOME, and a browser has no home folder)
         TestAssert "a file that the engine does not find there is not asked about", tTarget["file"] is empty
      end if
      delete stack "xtaTestUnsaved"
   end if
   xtaBuildTestOnlyStackFileRule empty
   TestDeleteFolder tFolder
end TestAListedStackByEveryFormOfItsName

-- The temporary folder by its real path, as a question about a file in it
-- shows it: on macOS the way to it goes through a link, and on Windows its
-- name may be the short form of a long one
private function TestRealTemporary
   local tFolder, tBefore, tError
   put specialFolderPath("temporary") into tFolder
   try
      put the longFilePath of tFolder into tFolder
   catch tError
      put specialFolderPath("temporary") into tFolder
   end try
   put the defaultFolder into tBefore
   set the defaultFolder to tFolder
   put the defaultFolder into tFolder
   set the defaultFolder to tBefore
   return tFolder
end TestRealTemporary

-- Makes pLink a link to pTo: false where that is not done so (Windows, a
-- browser, an app)
private function TestLink pTo, pLink
   if the platform is not "Linux" and the platform is not "MacOS" then
      return false
   end if
   get shell("ln -s" && quote & pTo & quote && quote & pLink & quote)
   return there is a folder pLink or there is a file pLink
end TestLink

-- One file has many paths: through a linked folder, with ".." or "//" in
-- it, on Linux under /proc/self/root. By any but its own, a file of the
-- IDE's was asked about as if it were the user's, loaded, and could then
-- be saved over. It is refused by each, with nothing loaded; and a file
-- of the user's is one file by each, asked about once.
on TestAFileIsKnownByWhereItReallyIs
   local tFolder, tStack, tFile, tMine, tTarget, tWay, tIDEWays, tMyWays, tBefore, tGone, tLinked, tLong
   put TestRealTemporary() & "/xtatest-real-" & the milliseconds & "-" & random(100000) into tFolder
   put TestUserStack() into tStack
   get TestStackIn("xtaTestOfTheIDE", tFolder & "/ide/Toolset")
   get TestStackIn("xtaTestMine", tFolder & "/ide/Documents")
   delete stack "xtaTestOfTheIDE"
   delete stack "xtaTestMine"
   create folder (tFolder & "/home")
   put tFolder & "/ide/Toolset/xtaTestOfTheIDE.livecode" into tFile
   put tFolder & "/ide/Documents/xtaTestMine.livecode" into tMine
   put the defaultFolder into tBefore
   xtaBuildTestOnlyIDEFolders tFolder & "/ide/Toolset"

   put tFile & return & tFolder & "/home/../ide/Toolset/xtaTestOfTheIDE.livecode" & return & \
         tFolder & "/ide//Toolset//xtaTestOfTheIDE.livecode" & return into tIDEWays
   -- (beside the IDE's folder, though the path goes through it)
   put tFolder & "/ide/Toolset/../Documents/xtaTestMine.livecode" & return & tFolder & "//ide/Documents/xtaTestMine.livecode" & return into tMyWays
   put TestLink(tFolder & "/ide", tFolder & "/home/linked") into tLinked
   if tLinked then
      get TestLink(tFile, tFolder & "/home/linkedfile.livecode")
      put tFolder & "/home/linked/Toolset/xtaTestOfTheIDE.livecode" & return & tFolder & "/home/linkedfile.livecode" & return after tIDEWays
      put tFolder & "/home/linked/Documents/xtaTestMine.livecode" & return after tMyWays
   else
      TestSkip "a file named through a link", "no link is made here"
   end if
   if the platform is "Linux" and there is a folder "/proc/self/root" then
      put "/proc/self/root" & tFile & return after tIDEWays
      put "/proc/self/root" & tMine & return after tMyWays
   end if
   repeat for each line tWay in tIDEWays
      TestAssert "a file of the IDE's is known as" && tWay, xtaBuildIsIDEFile(tWay) is true
      put xtaTargetStack(tWay, tStack) into tTarget
      TestAssert "it is refused, not asked about, and not loaded", tTarget["stack"] is empty and tTarget["file"] is empty \
            and tTarget["problem"] contains "one of the IDE's" and "xtaTestOfTheIDE" is not among the lines of the mainStacks
   end repeat
   TestAssert "the current folder is as it was", the defaultFolder is tBefore

   -- The user's file: by the first path the user is asked, with where it is
   repeat for each line tWay in tMyWays
      TestAssert "a file of the user's is not the IDE's as" && tWay, xtaBuildIsIDEFile(tWay) is false
      put xtaTargetStack(tWay, tStack) into tTarget
      TestAssert "it is asked about by its real path", tTarget["file"] is tMine and tTarget["problem"] contains tMine
   end repeat
   xtaBuildAllowStackFile tMine
   -- and a yes holds for each
   repeat for each line tWay in tMyWays
      put xtaTargetStack(tWay, tStack) into tTarget
      TestDiagnostic tTarget["problem"]
      TestAssert "after one yes it is loaded as" && tWay, tTarget["problem"] is empty and tTarget["stack"] is not empty \
            and "xtaTestMine" is among the lines of the mainStacks
      -- (in memory by one path, it is found by another)
      put xtaTargetStack(tMine, tStack) into tTarget
      TestAssert "and in memory it is found by its own path", tTarget["problem"] is empty and tTarget["stack"] is the long id of stack "xtaTestMine"
      delete stack "xtaTestMine"
   end repeat
   -- in memory before anyone said yes, with no question
   xtaBuildTestOnlyStackFileRule empty
   put the long id of stack tMine into tLong
   repeat for each line tWay in tMyWays
      put xtaTargetStack(tWay, tStack) into tTarget
      TestAssert "in memory, it is found with no question as" && tWay, tTarget["file"] is empty and tTarget["stack"] is tLong
   end repeat
   delete stack "xtaTestMine"

   if tLinked then
      -- The IDE's stack in memory, opened through the link
      put the long id of stack (tFolder & "/home/linked/Toolset/xtaTestOfTheIDE.livecode") into tLong
      TestDiagnostic "its file:" && the filename of tLong
      TestAssert "a stack of the IDE's opened through a link is the IDE's", xtaBuildIsIDEStack(tLong) is true
      delete tLong
      -- The IDE itself behind a link: its folders are known as they are
      xtaBuildTestOnlyIDEFolders tFolder & "/home/linked/Toolset"
      TestAssert "the IDE's folder given through a link has the file by its own path", xtaBuildIsIDEFile(tFile) is true
      TestAssert "and by the link", xtaBuildIsIDEFile(tFolder & "/home/linked/Toolset/xtaTestOfTheIDE.livecode") is true
      TestAssert "and not the user's beside it", xtaBuildIsIDEFile(tMine) is false
   end if

   -- A folder that is not there leaves the path, and the current folder,
   -- as they are
   xtaBuildTestOnlyIDEFolders tFolder & "/ide/Toolset"
   TestAssert "a file in a folder that is not there is not the IDE's", xtaBuildIsIDEFile(tFolder & "/nothere/x.livecode") is false
   TestAssert "nor is a new one in a folder of the IDE's anyone else's", xtaBuildIsIDEFile(tFolder & "/ide/Toolset/nothere/x.livecode") is true
   put xtaTargetStack(tFolder & "/nothere/x.livecode", tStack) into tTarget
   TestAssert "and there is no such stack", tTarget["file"] is empty and tTarget["problem"] contains "There is no stack named"
   TestAssert "the current folder is as it was after all that", the defaultFolder is tBefore
   -- A current folder that was deleted could not be put back: it is left,
   -- and nothing fails (Windows deletes no folder that is in use)
   create folder (tFolder & "/home/gone")
   set the defaultFolder to (tFolder & "/home/gone")
   if the platform is "Linux" or the platform is "MacOS" then
      get shell("rmdir" && quote & tFolder & "/home/gone" & quote)
      TestAssert "with the current folder gone, a file of the IDE's is known by its path", xtaBuildIsIDEFile(tFile) is true
      TestAssert "and one of the user's is not the IDE's", xtaBuildIsIDEFile(tMine) is false
      -- A stack with no file lists its files from the current folder
      create invisible stack "xtaTestUnsaved"
      set the stackFiles of stack "xtaTestUnsaved" to "xtaTestListed,xtaTestListed.livecode"
      put xtaTargetStack("xtaTestListed", tStack) into tTarget
      TestAssert "and a file listed from the current folder is no stack", tTarget["file"] is empty and tTarget["problem"] contains "There is no stack named"
      delete stack "xtaTestUnsaved"
   end if
   set the defaultFolder to tBefore

   xtaBuildTestOnlyIDEFolders empty
   xtaBuildTestOnlyStackFileRule empty
   if tLinked then
      get shell("rm -f" && quote & tFolder & "/home/linked" & quote && quote & tFolder & "/home/linkedfile.livecode" & quote)
   end if
   TestDeleteFolder tFolder
end TestAFileIsKnownByWhereItReallyIs

-- After a yes, a file that is no stack was answered with "There is no
-- stack named ... open", as a name that nothing has is. The file is said
-- not to be one, and nothing of it stays in memory
on TestAFileThatIsNoStackIsSaidToBeNone
   local tFolder, tStack, tFile, tTarget, tWay, tBefore, tTwin
   put TestRealTemporary() & "/xtatest-nostack-" & the milliseconds & "-" & random(100000) into tFolder
   put TestUserStack() into tStack
   create folder tFolder
   put "not a stack at all" into url ("file:" & tFolder & "/notes.txt")
   put empty into url ("binfile:" & tFolder & "/empty.livecode")
   put "REVO7000" & numToChar(0) & "garbage garbage" into url ("binfile:" & tFolder & "/broken.livecode")
   put the mainStacks into tBefore
   repeat for each item tWay in "notes.txt,empty.livecode,broken.livecode"
      put tFolder & "/" & tWay into tFile
      put xtaTargetStack(tFile, tStack) into tTarget
      TestAssert "the file is asked about first:" && tWay, tTarget["file"] is tFile
      xtaBuildAllowStackFile tFile
      put xtaTargetStack(tFile, tStack) into tTarget
      TestDiagnostic tTarget["problem"]
      TestAssert "after a yes, no stack is named so, and the file is why", tTarget["stack"] is empty and tTarget["file"] is empty \
            and tTarget["problem"] contains "There is no stack named" and tTarget["problem"] contains ("the file" && tFile)
      if tWay is "broken.livecode" then
         TestAssert "a damaged one could not be read", tTarget["problem"] contains "could not be read as a stack"
      else
         TestAssert "it is not a stack file", tTarget["problem"] contains "is not a stack file"
      end if
   end repeat
   set the filename of tStack to (tFolder & "/" & kUserStack & ".livecode")
   set the stackFiles of tStack to "xtaTestNotes,notes.txt"
   put xtaTargetStack("xtaTestNotes", tStack) into tTarget
   TestAssert "nor is a file that a stackFiles list names", tTarget["stack"] is empty and tTarget["problem"] contains "is not a stack file"
   TestAssert "nothing of them is in memory", the mainStacks is tBefore

   -- The engine gives the stack in memory for a file whose stack has its
   -- name: a tool worked on that one, when another file was meant
   get TestStackIn("xtaTestTwin", tFolder & "/one")
   delete stack "xtaTestTwin"
   put TestStackIn("xtaTestTwin", tFolder & "/two") into tTwin
   set the cMark of tTwin to "the one in memory"
   put tFolder & "/one/xtaTestTwin.livecode" into tFile
   xtaBuildAllowStackFile tFile
   put xtaTargetStack(tFile, tStack) into tTarget
   TestDiagnostic tTarget["problem"]
   TestAssert "another stack of its name in memory is not taken for the file's", tTarget["stack"] is empty \
         and tTarget["problem"] contains "in memory already" and tTarget["problem"] contains (tFolder & "/two/xtaTestTwin.livecode")
   TestAssert "and is as it was", the cMark of stack "xtaTestTwin" is "the one in memory"
   delete stack "xtaTestTwin"
   put xtaTargetStack(tFile, tStack) into tTarget
   TestAssert "with that one closed, the file's stack is the answer", tTarget["problem"] is empty and tTarget["stack"] is not empty
   if tTarget["stack"] is not empty then
      TestAssert "from the file that was named", the filename of tTarget["stack"] is tFile
      delete tTarget["stack"]
   end if
   xtaBuildTestOnlyStackFileRule empty
   TestDeleteFolder tFolder
end TestAFileThatIsNoStackIsSaidToBeNone

-- For a file it cannot open, the engine looks for one of that name in the
-- current folder and others, and loads what it finds: a file the user was
-- not asked about
on TestAStackFileThatCannotBeOpenedLoadsNoOther
   local tFolder, tStack, tFile, tTarget, tBefore, tRead
   TestSkipIfNot "shell"
   put TestRealTemporary() & "/xtatest-shut-" & the milliseconds & "-" & random(100000) into tFolder
   put TestUserStack() into tStack
   get TestStackIn("xtaTestShut", tFolder & "/theirs")
   delete stack "xtaTestShut"
   get TestStackIn("xtaTestShut", tFolder & "/current")
   delete stack "xtaTestShut"
   put tFolder & "/theirs/xtaTestShut.livecode" into tFile
   if the platform is not "Win32" then
      get shell("chmod 000" && quote & tFile & quote)
   end if
   put url ("binfile:" & tFile) into tRead
   if tRead is not empty then
      TestSkip "a stack file that cannot be opened loads no other", "this process reads a file it has no right to read (root, or no chmod here)"
   else
      put the defaultFolder into tBefore
      set the defaultFolder to (tFolder & "/current")
      xtaBuildAllowStackFile tFile
      put xtaTargetStack(tFile, tStack) into tTarget
      set the defaultFolder to tBefore
      TestDiagnostic tTarget["problem"]
      TestAssert "it is said that it cannot be opened", tTarget["stack"] is empty and tTarget["problem"] contains "cannot be opened"
      TestAssert "and the one of its name in the current folder is not loaded", "xtaTestShut" is not among the lines of the mainStacks
      get shell("chmod 600" && quote & tFile & quote)
   end if
   xtaBuildTestOnlyStackFileRule empty
   TestDeleteFolder tFolder
end TestAStackFileThatCannotBeOpenedLoadsNoOther

-- A stack of the user's own that is saved in one of the IDE's folders is
-- taken for the IDE's, and the refusal said only that it is one. When the
-- folder alone makes it so, the refusal names the folder and says what
-- can be done; for a stack of the IDE's by its name or its mark, it says
-- what it said
on TestTheRefusalOfAStackInTheIDEsFoldersSaysWhy
   local tFolder, tStack, tTarget, tMine, tFile, tWay, tWhy, tPlan
   put TestRealTemporary() & "/xtatest-why-" & the milliseconds & "-" & random(100000) into tFolder
   put TestUserStack() into tStack
   put TestStackIn("xtaTestPlugin", tFolder & "/Plugins") into tMine
   create invisible stack "xtaTestPluginSub"
   set the mainStack of stack "xtaTestPluginSub" to "xtaTestPlugin"
   save tMine
   get TestStackIn("revXtaTestTools", tFolder & "/Plugins")
   xtaBuildTestOnlyIDEFolders tFolder & "/Toolset" & return & tFolder & "/Plugins"
   put "is in one of the IDE's own folders (" & tFolder & "/Plugins)" into tWhy

   repeat for each item tWay in "xtaTestPlugin,xtaTestPluginSub"
      put xtaTargetStack(tWay, tStack) into tTarget
      TestDiagnostic tTarget["problem"]
      TestAssert "a stack in the IDE's folder is still refused:" && tWay, tTarget["stack"] is empty and tTarget["file"] is empty \
            and tTarget["problem"] contains ("The stack" && quote & tWay & quote && "is one of the IDE's")
      TestAssert "the refusal names the folder", tTarget["problem"] contains tWhy
      TestAssert "and says where a stack can be worked on", tTarget["problem"] contains "A stack saved outside the IDE's folders can be worked on."
   end repeat
   put TestPlan("{`stack`:`xtaTestPlugin`,`changes`:[{`action`:`create`,`kind`:`button`}]}", tStack) into tPlan
   TestAssert "a batch of changes is told the same", tPlan["ok"] is false and tPlan["problems"] contains tWhy
   -- By its name, or by its mark, it is the IDE's wherever it is
   put xtaTargetStack("revXtaTestTools", tStack) into tTarget
   TestAssert "one named as the IDE's own are is refused in the old words", tTarget["problem"] contains "is one of the IDE's;" \
         and not (tTarget["problem"] contains "outside the IDE's folders")
   set the _ideoverride of stack "xtaTestPlugin" to true
   put xtaTargetStack("xtaTestPlugin", tStack) into tTarget
   TestAssert "and so is one that the IDE marked", tTarget["problem"] contains "is one of the IDE's;" \
         and not (tTarget["problem"] contains "outside the IDE's folders")
   put xtaTargetStack("xtaTestPluginSub", tStack) into tTarget
   TestAssert "with its substacks", tTarget["problem"] contains "is one of the IDE's;"
   set the _ideoverride of stack "xtaTestPlugin" to empty

   -- The same for its file, when it is not in memory
   delete stack "xtaTestPlugin"
   delete stack "revXtaTestTools"
   put tFolder & "/Plugins/xtaTestPlugin.livecode" into tFile
   put xtaTargetStack(tFile, tStack) into tTarget
   TestDiagnostic tTarget["problem"]
   TestAssert "a file in the IDE's folder is refused with the folder", tTarget["stack"] is empty and tTarget["file"] is empty \
         and tTarget["problem"] contains ("The file" && tFile && "is one of the IDE's") and tTarget["problem"] contains tWhy \
         and tTarget["problem"] contains "outside the IDE's folders"
   put xtaTargetStack(tFolder & "/Plugins/revXtaTestTools.livecode", tStack) into tTarget
   TestAssert "and one named as the IDE's own are in the old words", tTarget["problem"] contains "is one of the IDE's;" \
         and not (tTarget["problem"] contains "outside the IDE's folders")
   -- What the refusal says is so
   put TestStackIn("xtaTestPlugin", tFolder & "/Documents") into tMine
   put xtaTargetStack("xtaTestPlugin", tStack) into tTarget
   TestAssert "saved outside them, the same stack is worked on", tTarget["problem"] is empty and tTarget["stack"] is tMine
   delete stack "xtaTestPlugin"
   xtaBuildTestOnlyIDEFolders empty
   TestDeleteFolder tFolder
end TestTheRefusalOfAStackInTheIDEsFoldersSaysWhy

-- What a test's runs left in the temporary folder goes with it: the
-- library's checkpoints, copies of the test's stack in a folder of their
-- own, which it deletes when the assistant is turned off
on TestTeardown
   if there is a stack kBuild then
      dispatch "xtaBuildCleanup" to stack kBuild
   end if
end TestTeardown

--------------------------------------------------------------------------------
-- The way back: checkpoints that are gone, checkpoints that are no longer
-- needed, and what Undo says

-- The folder this session keeps its checkpoints in (a checkpoint taken
-- here is made in it, and deleted again)
private function TestCheckpointFolder pStack
   local tFile, tFolder
   put xtaCheckpointSave(pStack) into tFile
   set the itemDelimiter to "/"
   put item 1 to -2 of tFile into tFolder
   set the itemDelimiter to comma
   delete file tFile
   return tFolder
end TestCheckpointFolder

-- The files of pFolder that are not among pBefore (names, one per line),
-- as paths
private function TestNewFiles pFolder, pBefore
   local tName, tNew
   repeat for each line tName in files(pFolder)
      if tName is not among the lines of pBefore then
         put pFolder & "/" & tName & return after tNew
      end if
   end repeat
   delete the last char of tNew
   return tNew
end TestNewFiles

-- A run on pStack that sets its cRan to pValue: the run's answer, with
-- "file", the checkpoint it took
private function TestRunWithCheckpoint pStack, pValue, pFolder
   local tBefore, tRan
   put files(pFolder) into tBefore
   put xtaRunCode(TestRunPlan("{`code`:`set the cRan of this stack to " & pValue & "`,`where`:`stack`}", pStack)) into tRan
   put TestNewFiles(pFolder, tBefore) into tRan["file"]
   return tRan
end TestRunWithCheckpoint

-- The checkpoint of a run was gone (the system clears its temporary folder,
-- or the user did): Undo could put nothing back, and still marked the run
-- undone and counted it among what it had undone. Such a run has a state
-- of its own now, is not counted, and the answer says why.
on TestARunWhoseCheckpointIsGoneIsNotCalledUndone
   local tStack, tFolder, tApplied, tRan, tUndone, tEntries, tDump
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestCheckpointFolder(tStack) into tFolder
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Before`}]}", tStack)) into tApplied
   TestAssert "a change", tApplied["ok"] is true and tApplied["entry"] is 1
   put TestRunWithCheckpoint(tStack, 1, tFolder) into tRan
   TestAssert "then a run, with its checkpoint", tRan["ok"] is true and tRan["entry"] is 2 and there is a file tRan["file"]
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`After`}]}", tStack)) into tApplied
   TestAssert "then another change", tApplied["ok"] is true and tApplied["entry"] is 3
   delete file tRan["file"]
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"] && "/" && tUndone["changed"]
   put xtaBuildEntries() into tEntries
   TestAssert "the run is not marked undone", tEntries[2]["state"] is "lost"
   TestAssert "nor counted", tUndone["undone"] is ("3" & return & "1" & return) and tUndone["summary"] is "Undid 2 sets of changes"
   TestAssert "it is named as what could not be undone", tUndone["ok"] is false and tUndone["lost"] is ("2" & return)
   TestAssert "and the answer says why, in plain words", tUndone["error"] contains "could not be undone" \
         and tUndone["error"] contains "saved before the run is gone" and tUndone["error"] contains kUserStack
   TestAssert "what the run did stays", the cRan of tStack is 1
   TestAssert "the changes around it are undone", tEntries[1]["state"] is "undone" and tEntries[3]["state"] is "undone" \
         and there is not a button "Before" of card 1 of tStack and there is not a button "After" of card 1 of tStack
   -- Asked again, it is not "undone already"
   put xtaStackDump(tStack) into tDump
   put xtaBuildUndo(2, false) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "asked again, it says that its copy is gone", tUndone["ok"] is false and tUndone["error"] contains "is gone" \
         and not (tUndone["error"] contains "already")
   TestAssertSameDump "and nothing is touched", tDump, xtaStackDump(tStack)
   put xtaBuildUndoAll(false) into tUndone
   TestAssert "nothing is left to undo", tUndone["ok"] is false and tUndone["error"] contains "nothing to undo"
end TestARunWhoseCheckpointIsGoneIsNotCalledUndone

-- Alone, such a run changes nothing and undoes nothing
on TestARunWhoseCheckpointIsGoneAloneUndoesNothing
   local tStack, tFolder, tRan, tUndone, tEntries, tDump
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestCheckpointFolder(tStack) into tFolder
   put TestRunWithCheckpoint(tStack, 1, tFolder) into tRan
   TestAssert "a run, with its checkpoint", tRan["ok"] is true and tRan["entry"] is 1 and there is a file tRan["file"]
   delete file tRan["file"]
   put xtaStackDump(tStack) into tDump
   put xtaBuildUndo(1, false) into tUndone
   put xtaBuildEntries() into tEntries
   TestAssert "nothing is said to be undone", tUndone["ok"] is false and tUndone["undone"] is empty and tUndone["summary"] is empty \
         and tUndone["lost"] is ("1" & return)
   TestAssert "the run has a state of its own", tEntries[1]["state"] is "lost"
   TestAssertSameDump "the stack is as the run left it", tDump, xtaStackDump(tStack)
end TestARunWhoseCheckpointIsGoneAloneUndoesNothing

-- Going back to the checkpoint of an earlier run takes the stack back
-- past a later run too: that later run is undone, whatever became of its
-- own checkpoint
on TestARunWhoseCheckpointIsGoneIsUndoneWithAnEarlierRun
   local tStack, tFolder, tDump, tFirst, tSecond, tUndone, tEntries
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put xtaStackDump(tStack) into tDump
   put TestCheckpointFolder(tStack) into tFolder
   put TestRunWithCheckpoint(tStack, 1, tFolder) into tFirst
   put TestRunWithCheckpoint(tStack, 2, tFolder) into tSecond
   TestAssert "two runs, each with its checkpoint", tFirst["entry"] is 1 and tSecond["entry"] is 2 \
         and there is a file tFirst["file"] and there is a file tSecond["file"]
   delete file tSecond["file"]
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"] && "/" && tUndone["changed"]
   put xtaBuildEntries() into tEntries
   TestAssert "both are undone", tUndone["ok"] is true and tUndone["undone"] is ("2" & return & "1" & return) \
         and tUndone["summary"] is "Undid 2 sets of changes" and tUndone["lost"] is empty
   TestAssert "and the journal says so", tEntries[1]["state"] is "undone" and tEntries[2]["state"] is "undone"
   put the long id of stack kUserStack into tStack
   TestAssertSameDump "the stack is as it was before the first run", tDump, xtaStackDump(tStack)
end TestARunWhoseCheckpointIsGoneIsUndoneWithAnEarlierRun

-- A run that cannot be taken back leaves what it changed. What it changed
-- of an earlier entry's objects is asked about before that entry is
-- undone, like what the user changed there: it is work that Undo would
-- take away with no way back.
on TestUndoAsksAboutWhatARunThatCannotBeUndoneChanged
   local tStack, tFolder, tApplied, tBefore, tRan, tFile, tUndone, tEntries
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestCheckpointFolder(tStack) into tFolder
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Made`}]}", tStack)) into tApplied
   TestAssert "a button is made", tApplied["ok"] is true and tApplied["entry"] is 1
   put files(tFolder) into tBefore
   put xtaRunCode(TestRunPlan("{`code`:`set the label of button \`Made\` to \`By the run\``,`where`:`stack`}", tStack)) into tRan
   put TestNewFiles(tFolder, tBefore) into tFile
   TestAssert "a run changes it", tRan["ok"] is true and tRan["entry"] is 2 and the label of button "Made" of card 1 of tStack is "By the run" \
         and there is a file tFile
   delete file tFile
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["changed"] && "/" && tUndone["error"]
   TestAssert "undo asks about the button first", tUndone["ok"] is false and tUndone["changed"] contains "Made" and tUndone["undone"] is empty
   TestAssert "and nothing is undone yet", there is a button "Made" of card 1 of tStack
   put xtaBuildUndo(1, true) into tUndone
   put xtaBuildEntries() into tEntries
   TestAssert "told to, it undoes the change and not the run", tUndone["undone"] is ("1" & return) and tUndone["lost"] is ("2" & return) \
         and tEntries[1]["state"] is "undone" and tEntries[2]["state"] is "lost" and there is not a button "Made" of card 1 of tStack
end TestUndoAsksAboutWhatARunThatCannotBeUndoneChanged

-- Asked to undo a run whose checkpoint is gone, Undo first took back the
-- changes made after it, to make way for a run it then could not undo:
-- that work was lost for nothing. Nothing is undone now.
on TestUndoOfARunThatCannotBeUndoneKeepsWhatCameAfterIt
   local tStack, tFolder, tApplied, tRan, tUndone, tEntries
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestCheckpointFolder(tStack) into tFolder
   put TestRunWithCheckpoint(tStack, 1, tFolder) into tRan
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`After`}]}", tStack)) into tApplied
   TestAssert "a run, then a change", tRan["entry"] is 1 and there is a file tRan["file"] and tApplied["entry"] is 2
   delete file tRan["file"]
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"]
   put xtaBuildEntries() into tEntries
   TestAssert "nothing is undone", tUndone["ok"] is false and tUndone["undone"] is empty and tUndone["summary"] is empty
   TestAssert "the change after the run is still there", there is a button "After" of card 1 of tStack and tEntries[2]["state"] is "applied"
   TestAssert "the run is named as what could not be undone", tUndone["lost"] is ("1" & return) and tEntries[1]["state"] is "lost" \
         and tUndone["error"] contains "saved before the run is gone"
   put xtaBuildUndo(2, false) into tUndone
   TestAssert "and the change after it can still be undone", tUndone["ok"] is true and there is not a button "After" of card 1 of tStack
end TestUndoOfARunThatCannotBeUndoneKeepsWhatCameAfterIt

-- A batch that made its stack takes the whole stack away again, with all
-- that a later run changed there: the run is undone with it, whatever
-- became of its checkpoint. (It was said that the run could not be undone,
-- and that what it changed stays, of a stack that was gone.)
on TestARunWhoseCheckpointIsGoneGoesWithTheStackABatchMade
   local tStack, tFolder, tApplied, tRan, tUndone, tEntries
   TestSkipIfNot "shell"
   put TestCheckpointFolder(TestUserStack()) into tFolder
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`stack`,`name`:`xtaTestMade`},{`action`:`create`,`kind`:`button`,`name`:`OK`}]}", empty)) \
         into tApplied
   TestAssert "a batch makes a stack", tApplied["ok"] is true and tApplied["entry"] is 1
   put TestRunWithCheckpoint(the long id of stack "xtaTestMade", 1, tFolder) into tRan
   TestAssert "a run changes it", tRan["entry"] is 2 and there is a file tRan["file"]
   delete file tRan["file"]
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"] && "/" && tUndone["changed"]
   put xtaBuildEntries() into tEntries
   TestAssert "both are undone, with no question", tUndone["ok"] is true and tUndone["undone"] is ("2" & return & "1" & return) \
         and tUndone["lost"] is empty and tUndone["summary"] is "Undid 2 sets of changes"
   TestAssert "and the journal says so", tEntries[1]["state"] is "undone" and tEntries[2]["state"] is "undone"
   TestAssert "the stack is gone", "xtaTestMade" is not among the lines of the mainStacks
end TestARunWhoseCheckpointIsGoneGoesWithTheStackABatchMade

-- A run that could not be undone is undone after all when an earlier run
-- of its stack goes back to its checkpoint. It was still listed as what
-- cannot be undone, with its changes gone. The journal follows such a run
-- when the stack is renamed, as it follows those that can be undone.
on TestARunThatCouldNotBeUndoneIsUndoneByAnEarlierOne
   local tStack, tFolder, tFirst, tSecond, tUndone, tEntries
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestCheckpointFolder(tStack) into tFolder
   put TestRunWithCheckpoint(tStack, 1, tFolder) into tFirst
   put TestRunWithCheckpoint(tStack, 2, tFolder) into tSecond
   delete file tSecond["file"]
   put xtaBuildUndo(2, false) into tUndone
   put xtaBuildEntries() into tEntries
   TestAssert "the second run cannot be undone", tFirst["entry"] is 1 and tSecond["entry"] is 2 and tEntries[1]["state"] is "applied" \
         and tEntries[2]["state"] is "lost"
   set the name of tStack to "xtaRenamedInIDE"
   xtaBuildStackRenamed kUserStack, "xtaRenamedInIDE"
   put xtaBuildEntries() into tEntries
   TestAssert "both follow the stack to its new name", tEntries[1]["main"] is "xtaRenamedInIDE" and tEntries[2]["main"] is "xtaRenamedInIDE"
   put xtaBuildUndo(1, true) into tUndone
   TestDiagnostic tUndone["error"]
   put xtaBuildEntries() into tEntries
   TestAssert "the first takes the stack back past both", tUndone["ok"] is true and the cRan of stack "xtaRenamedInIDE" is empty
   TestAssert "and the second is undone with it", tEntries[2]["state"] is "undone" and tUndone["undone"] is ("2" & return & "1" & return) \
         and tUndone["summary"] is "Undid 2 sets of changes"
   delete stack "xtaRenamedInIDE"
end TestARunThatCouldNotBeUndoneIsUndoneByAnEarlierOne

-- The same run, when its stack is closed: it is closed as the others are,
-- and a new stack of that name has nothing to do with it
on TestARunThatCouldNotBeUndoneIsClosedWithItsStack
   local tStack, tFolder, tRan, tUndone, tEntries
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestCheckpointFolder(tStack) into tFolder
   put TestRunWithCheckpoint(tStack, 1, tFolder) into tRan
   delete file tRan["file"]
   put xtaBuildUndo(1, false) into tUndone
   put xtaBuildEntries() into tEntries
   TestAssert "a run cannot be undone", tEntries[1]["state"] is "lost"
   lock messages
   delete stack kUserStack
   unlock messages
   dispatch "ideDestroyStack" to stack kBuild with ("stack" && quote & kUserStack & quote)
   put xtaBuildEntries() into tEntries
   TestAssert "it is closed with its stack", tEntries[1]["state"] is "closed"
end TestARunThatCouldNotBeUndoneIsClosedWithItsStack

-- The engine takes a stack out of memory before it reads the file it
-- reverts to. With a checkpoint that was cut short or written over, Undo
-- took the user's stack away, put nothing back, and said it was undone.
-- Such a checkpoint is no way back: the stack is not touched.
on TestADamagedCheckpointIsNotGoneBackTo
   local tStack, tFolder, tRan, tUndone, tEntries, tDump
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestCheckpointFolder(tStack) into tFolder
   put TestRunWithCheckpoint(tStack, 1, tFolder) into tRan
   TestAssert "a run, with its checkpoint", tRan["entry"] is 1 and there is a file tRan["file"]
   put xtaStackDump(tStack) into tDump
   put char 1 to 200 of url ("binfile:" & tRan["file"]) into url ("binfile:" & tRan["file"])
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"]
   put xtaBuildEntries() into tEntries
   TestAssert "the stack is still in memory", kUserStack is among the lines of the mainStacks
   TestAssertSameDump "as the run left it", tDump, xtaStackDump(tStack)
   TestAssert "nothing is said to be undone", tUndone["ok"] is false and tUndone["undone"] is empty and tUndone["summary"] is empty \
         and tEntries[1]["state"] is "lost"
   TestAssert "and the answer says why", tUndone["error"] contains "could not be undone" and tUndone["error"] contains "saved before the run is damaged"
end TestADamagedCheckpointIsNotGoneBackTo

-- When the engine reads nothing back all the same, that is not called
-- undone, and the copy is kept and named: it may be all there is of the
-- stack
on TestAStackNotReadBackIsNotCalledUndone
   local tStack, tFolder, tRan, tUndone, tEntries, tJunk, tSize
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestCheckpointFolder(tStack) into tFolder
   put TestRunWithCheckpoint(tStack, 1, tFolder) into tRan
   put the number of bytes of url ("binfile:" & tRan["file"]) into tSize
   repeat tSize times
      put "x" after tJunk
   end repeat
   put tJunk into url ("binfile:" & tRan["file"])
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"]
   put xtaBuildEntries() into tEntries
   TestAssert "the engine put nothing back", tSize > 200 and kUserStack is not among the lines of the mainStacks
   TestAssert "this is not called undone, nor something to try later", tUndone["ok"] is false and tUndone["undone"] is empty \
         and tUndone["summary"] is empty and tUndone["left"] is empty and tEntries[1]["state"] is "closed"
   TestAssert "the copy is kept, and named", there is a file tRan["file"] and tUndone["error"] contains tRan["file"]
   dispatch "ideDestroyStack" to stack kBuild with ("stack" && quote & "xtaTestAnother" & quote)
   TestAssert "also when the user closes another stack", there is a file tRan["file"]
end TestAStackNotReadBackIsNotCalledUndone

-- An earlier run that would take the stack back past a run whose
-- checkpoint is gone, and that the engine refuses for now: both stay on
-- the list, and go together once it can be done
on TestARunWaitsForAnEarlierOneThatIsRefusedForNow
   local tStack, tFolder, tButton, tFirst, tSecond, tUndone, tEntries
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestCheckpointFolder(tStack) into tFolder
   put TestRunWithCheckpoint(tStack, 1, tFolder) into tFirst
   put TestRunWithCheckpoint(tStack, 2, tFolder) into tSecond
   delete file tSecond["file"]
   put the long id of button "Go" of card 1 of tStack into tButton
   set the script of tButton to "on xtaTestWait" & return & "wait 600 milliseconds with messages" & return & "end xtaTestWait"
   put empty into sLate
   put 1 into sLate["entry"]
   put true into sLate["force"]
   send "xtaTestUndoNow" to me in 100 milliseconds
   send "xtaTestWait" to tButton
   put sLate["undone"] into tUndone
   TestDiagnostic tUndone["error"]
   put xtaBuildEntries() into tEntries
   TestAssert "refused while a handler of the stack waits", sLate["done"] is true and tUndone["ok"] is false and tUndone["undone"] is empty \
         and tUndone["left"] is not empty
   TestAssert "neither run is given up", tUndone["lost"] is empty and tEntries[1]["state"] is "applied" and tEntries[2]["state"] is "applied"
   put xtaBuildUndo(1, true) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "both are undone after it", tUndone["ok"] is true and tUndone["undone"] is ("2" & return & "1" & return)
end TestARunWaitsForAnEarlierOneThatIsRefusedForNow

-- A checkpoint is deleted once nothing can use it any more. They were kept
-- until the assistant was turned off: a copy of the user's stack for every
-- run of the day. The checkpoints of the runs that can still be undone
-- stay, and bring the stack back.
on TestACheckpointGoesWhenItsRunIsUndone
   local tStack, tFolder, tFirst, tSecond, tThird, tUndone
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestCheckpointFolder(tStack) into tFolder
   put TestRunWithCheckpoint(tStack, 1, tFolder) into tFirst
   put TestRunWithCheckpoint(tStack, 2, tFolder) into tSecond
   put TestRunWithCheckpoint(tStack, 3, tFolder) into tThird
   TestAssert "three runs, each with its checkpoint", there is a file tFirst["file"] and there is a file tSecond["file"] and there is a file tThird["file"]
   put xtaBuildUndo(3, false) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "the last run is undone", tUndone["ok"] is true and the cRan of stack kUserStack is 2
   TestAssert "its checkpoint is gone", there is not a file tThird["file"]
   TestAssert "those of the runs before it are not", there is a file tFirst["file"] and there is a file tSecond["file"]
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "which bring the stack back", tUndone["ok"] is true and the cRan of stack kUserStack is empty
   TestAssert "then they are gone too", files(tFolder) is empty
end TestACheckpointGoesWhenItsRunIsUndone

-- A run whose undo is refused for now can still be undone, so its
-- checkpoint stays
on TestACheckpointStaysWhileItsRunCannotBeUndoneYet
   local tStack, tFolder, tButton, tRan, tUndone
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestCheckpointFolder(tStack) into tFolder
   put TestRunWithCheckpoint(tStack, 1, tFolder) into tRan
   put the long id of button "Go" of card 1 of tStack into tButton
   set the script of tButton to "on xtaTestWait" & return & "wait 600 milliseconds with messages" & return & "end xtaTestWait"
   put empty into sLate
   put 1 into sLate["entry"]
   put true into sLate["force"]
   send "xtaTestUndoNow" to me in 100 milliseconds
   send "xtaTestWait" to tButton
   put sLate["undone"] into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "refused while a handler of the stack waits", sLate["done"] is true and tUndone["ok"] is false and tUndone["undone"] is empty
   TestAssert "the checkpoint is still there", there is a file tRan["file"]
   put xtaBuildUndo(1, true) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "and the run is undone with it later", tUndone["ok"] is true and the cRan of stack kUserStack is empty
   TestAssert "then it is gone", there is not a file tRan["file"]
end TestACheckpointStaysWhileItsRunCannotBeUndoneYet

-- A checkpoint that is damaged goes when its run is given up, and the
-- checkpoint of another stack's run stays
on TestADamagedCheckpointIsDeletedAndNoOther
   local tStack, tOther, tFolder, tRan, tOtherRan, tUndone
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestNewStack("xtaTestOther") into tOther
   put TestCheckpointFolder(tStack) into tFolder
   put TestRunWithCheckpoint(tStack, 1, tFolder) into tRan
   put TestRunWithCheckpoint(tOther, 2, tFolder) into tOtherRan
   put char 1 to 200 of url ("binfile:" & tRan["file"]) into url ("binfile:" & tRan["file"])
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "the run cannot be undone", tUndone["ok"] is false and tUndone["lost"] is ("1" & return) and tUndone["error"] contains "is damaged"
   TestAssert "its checkpoint is gone", there is not a file tRan["file"]
   TestAssert "the other stack's is not", there is a file tOtherRan["file"]
   put xtaBuildUndo(2, false) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "and brings that stack back", tUndone["ok"] is true and the cRan of stack "xtaTestOther" is empty
   delete stack "xtaTestOther"
end TestADamagedCheckpointIsDeletedAndNoOther

-- A run that closes its stack cannot be undone, but its checkpoint may be
-- all there is of a stack that was never saved: it stays until the
-- assistant is turned off. One whose stack the user closes goes with it.
on TestTheCheckpointOfAStackItsRunClosedStays
   local tStack, tOther, tFolder, tBefore, tRan, tFile, tOtherRan, tEntries
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestNewStack("xtaTestOther") into tOther
   put TestCheckpointFolder(tStack) into tFolder
   put TestRunWithCheckpoint(tOther, 1, tFolder) into tOtherRan
   put files(tFolder) into tBefore
   put xtaRunCode(TestRunPlan("{`code`:`delete stack \`" & kUserStack & "\``,`where`:`stack`}", tStack)) into tRan
   put TestNewFiles(tFolder, tBefore) into tFile
   put xtaBuildEntries() into tEntries
   TestDiagnostic tRan["text"]
   TestAssert "a run closes its stack", kUserStack is not among the lines of the mainStacks and tEntries[2]["state"] is "closed"
   TestAssert "the copy of that stack is kept", the number of lines of tFile is 1 and there is a file tFile
   lock messages
   delete stack "xtaTestOther"
   unlock messages
   dispatch "ideDestroyStack" to stack kBuild with ("stack" && quote & "xtaTestOther" & quote)
   put xtaBuildEntries() into tEntries
   TestAssert "one whose stack the user closes is not", tEntries[1]["state"] is "closed" and there is not a file tOtherRan["file"]
   TestAssert "and the first is still there then", there is a file tFile
   xtaBuildCleanup
   TestAssert "until the assistant is turned off", there is not a file tFile and there is not a folder tFolder
end TestTheCheckpointOfAStackItsRunClosedStays

-- Checkpoints that no session of this test made: the folder pName in the
-- temporary folder, with a checkpoint in it, and nothing touched for pDays
-- days. Returns its path.
private function TestLeftover pName, pDays
   local tFolder
   put specialFolderPath("temporary") & "/xtalkassistant-" & pName into tFolder
   create folder tFolder
   put "a stack" into url ("binfile:" & tFolder & "/checkpoint-1.livecode")
   TestAge tFolder & "/checkpoint-1.livecode", pDays
   TestAge tFolder, pDays
   return tFolder
end TestLeftover

-- Makes pPath look as if nothing had touched it for pDays days
private command TestAge pPath, pDays
   local tWhen
   if pDays is 0 then
      exit TestAge
   end if
   put the seconds - pDays * 86400 into tWhen
   convert tWhen from seconds to dateItems
   get shell("touch -t" && item 1 of tWhen & format("%02d%02d%02d%02d", item 2 of tWhen, item 3 of tWhen, item 4 of tWhen, item 5 of tWhen) \
         && quote & pPath & quote)
end TestAge

-- The build library as a new session of the IDE starts it: nothing in its
-- journal, and no folder of its own yet
private command TestStartTheLibraryAgain
   local tFile
   put the fileName of stack kBuild into tFile
   stop using stack kBuild
   delete stack kBuild
   start using stack tFile
end TestStartTheLibraryAgain

private command TestDeleteLeftovers pFolders
   local tFolder, tFile
   repeat for each line tFolder in pFolders
      if there is not a folder tFolder then
         next repeat
      end if
      repeat for each line tFile in files(tFolder)
         delete file (tFolder & "/" & tFile)
      end repeat
      delete folder tFolder
   end repeat
end TestDeleteLeftovers

-- An IDE that crashed, or quit without turning the assistant off, leaves
-- its checkpoints. The next session deletes what a process of its own id
-- left, and what nothing has touched for fourteen days; nothing that an
-- IDE still running may need, and nothing it did not make.
on TestWhatEarlierSessionsLeftGoesWhenTheLibraryStarts
   local tMe, tOwn, tDead, tOldName, tRecent, tRecentOldName, tRunning, tOneTouched, tNotes, tOthers, tAll
   TestSkipIfNot "shell"
   if the platform is "Win32" then
      TestSkip "what earlier sessions left goes", "no touch here, to make a file look old"
      exit TestWhatEarlierSessionsLeftGoesWhenTheLibraryStarts
   end if
   -- (names no other engine that runs these tests uses at the same time;
   -- 99999999 is more than any system gives a process)
   put the processID into tMe
   put TestLeftover(tMe & "-1700000000-1", 0) into tOwn
   put TestLeftover("99999999-1700000000-" & tMe & "2", 15) into tDead
   put TestLeftover("1700000000-" & tMe & "3", 15) into tOldName
   put TestLeftover("99999999-1700000000-" & tMe & "4", 13) into tRecent
   put TestLeftover(the seconds & "-" & tMe & "5", 0) into tRecentOldName
   -- (process 1 is always running)
   put TestLeftover("1-1700000000-" & tMe & "6", 15) into tRunning
   put TestLeftover("99999999-1700000000-" & tMe & "7", 15) into tOneTouched
   put "a stack" into url ("binfile:" & tOneTouched & "/checkpoint-2.livecode")
   TestAge tOneTouched, 15
   put TestLeftover("99999999-1700000000-" & tMe & "8", 15) into tNotes
   put "notes" into url ("binfile:" & tNotes & "/notes.txt")
   TestAge tNotes & "/notes.txt", 15
   TestAge tNotes, 15
   put TestLeftover("of-mine-" & tMe, 15) into tOthers
   put tOwn & return & tDead & return & tOldName & return & tRecent & return & tRecentOldName & return & tRunning & return & \
         tOneTouched & return & tNotes & return & tOthers into tAll
   TestStartTheLibraryAgain
   TestAssert "a folder of this process's own id is gone", there is not a folder tOwn
   TestAssert "one that nothing touched for fifteen days is gone", there is not a folder tDead
   TestAssert "also with a name that does not say whose it is", there is not a folder tOldName
   TestAssert "one touched thirteen days ago stays", there is a file (tRecent & "/checkpoint-1.livecode")
   TestAssert "one made now by another session stays", there is a file (tRecentOldName & "/checkpoint-1.livecode")
   TestAssert "one of a process that is running stays, however old", there is a file (tRunning & "/checkpoint-1.livecode")
   TestAssert "one with a checkpoint made since stays whole", there is a file (tOneTouched & "/checkpoint-1.livecode") \
         and there is a file (tOneTouched & "/checkpoint-2.livecode")
   TestAssert "a file that is no checkpoint stays", there is a file (tNotes & "/notes.txt") and there is not a file (tNotes & "/checkpoint-1.livecode")
   TestAssert "and a folder of another name", there is a file (tOthers & "/checkpoint-1.livecode")
   TestDeleteLeftovers tAll
end TestWhatEarlierSessionsLeftGoesWhenTheLibraryStarts

-- The engine tells a library that it was started more than once, and again
-- for each library started after it: none of that touches what this
-- session keeps
on TestTheCheckpointsOfThisSessionStayWhenALibraryStarts
   local tStack, tFolder, tRan, tUndone, tOwn, tItems
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestCheckpointFolder(tStack) into tFolder
   set the itemDelimiter to "-"
   put item -3 to -1 of tFolder into tItems
   TestAssert "the folder is named by this process's id", item 1 of tItems is the processID
   set the itemDelimiter to comma
   put TestRunWithCheckpoint(tStack, 1, tFolder) into tRan
   TestAssert "a run, with its checkpoint", tRan["entry"] is 1 and there is a file tRan["file"]
   start using stack kBuild
   send "libraryStack" to stack kBuild
   create invisible stack "xtaTestLibrary"
   start using stack "xtaTestLibrary"
   TestAssert "it is still there", there is a file tRan["file"]
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "and brings the stack back", tUndone["ok"] is true and the cRan of stack kUserStack is empty
   stop using stack "xtaTestLibrary"
   delete stack "xtaTestLibrary"
   -- Turned off and on again: a new session, for which the last one's
   -- folder is one of its own id
   xtaBuildCleanup
   put TestLeftover(the processID & "-1700000000-9", 0) into tOwn
   start using stack kBuild
   TestAssert "after the assistant is turned off, what is left goes at the next start", there is not a folder tOwn
   TestDeleteLeftovers tOwn
end TestTheCheckpointsOfThisSessionStayWhenALibraryStarts

-- The checkpoints hold the user's scripts, and the temporary folder is
-- often one that every user of the computer shares. The folder was the
-- user's alone, the files in it were not.
on TestCheckpointsAreTheUsersAloneToRead
   local tStack, tFile, tFolder, tOldMask, tFiles, tFolderMode, tFileMode, tMask, tNext
   TestSkipIfNot "shell"
   if the platform is "Win32" then
      TestSkip "checkpoints are the user's alone", "no file modes here"
      exit TestCheckpointsAreTheUsersAloneToRead
   end if
   put TestUserStack() into tStack
   put the umask into tOldMask
   -- (022: others may read what this process makes, as most systems have it)
   set the umask to 18
   put xtaCheckpointSave(tStack) into tFile
   put the umask into tMask
   set the itemDelimiter to "/"
   put item 1 to -2 of tFile into tFolder
   set the itemDelimiter to comma
   put char 1 to 10 of shell("ls -ld" && quote & tFolder & quote) into tFolderMode
   put char 1 to 10 of shell("ls -l" && quote & tFile & quote) into tFileMode
   TestDiagnostic tFolderMode && tFileMode
   TestAssert "nobody else gets into the folder", tFolderMode is "drwx------"
   TestAssert "nor reads a file of it", tFileMode begins with "-rw" and char 5 to 10 of tFileMode is "------"
   TestAssert "the files made after it are as they were", tMask is 18
   -- A checkpoint that cannot be saved (a folder is in its place) leaves
   -- that as it was too. (The folder has something in it: the macOS engine
   -- takes away what a failed save left, and an empty folder with it.)
   put tFolder & "/checkpoint-2.livecode" into tNext
   create folder tNext
   create folder (tNext & "/inside")
   put xtaCheckpointSave(tStack) into tFile
   TestAssert "a checkpoint that could not be saved", tFile is empty and there is a folder tNext
   TestAssert "leaves that as it was too", the umask is 18
   set the umask to tOldMask
   delete folder (tNext & "/inside")
   delete folder tNext
   xtaBuildCleanup
end TestCheckpointsAreTheUsersAloneToRead

-- Undo of a change takes every later one on its stack with it. How many
-- that is was said nowhere: a click after the third of fifty took 38. What
-- Undo asks about says how many would go, and which.
on TestUndoSaysHowManyChangesItWouldTake
   local tStack, tOther, tApplied, tUndone, tFolder, tRan, tEntries, tLabel
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestNewStack("xtaTestOther") into tOther
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`First`}]}", tStack)) into tApplied
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`There`}]}", tOther)) into tApplied
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Second`}]}", tStack)) into tApplied
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Third`}]}", tStack)) into tApplied
   TestAssert "four sets of changes, three of them on one stack", tApplied["entry"] is 4
   set the label of button "First" of card 1 of tStack to "The user's"
   put xtaBuildUndo(1, false) into tUndone
   TestAssert "undo asks about what the user changed", tUndone["ok"] is false and tUndone["changed"] contains "First" and tUndone["undone"] is empty
   TestDiagnostic tUndone["count"] && "/" && tUndone["entries"]
   TestAssert "and says that three would go, and which", tUndone["count"] is 3 and tUndone["entries"] is ("4" & return & "3" & return & "1" & return)
   put xtaBuildUndoAll(false) into tUndone
   TestAssert "Undo All says that four would", tUndone["changed"] is not empty and tUndone["count"] is 4 \
         and tUndone["entries"] is ("4" & return & "3" & return & "2" & return & "1" & return)
   put xtaBuildUndo(1, true) into tUndone
   TestAssert "those three are what is undone then", tUndone["ok"] is true and tUndone["count"] is 3 \
         and tUndone["undone"] is ("4" & return & "3" & return & "1" & return) and there is a button "There" of card 1 of stack "xtaTestOther"
   delete stack "xtaTestOther"

   -- A run that cannot be undone is not one that would go, unless an
   -- earlier one takes the stack back past it: then it is, also when it
   -- was given up before
   put the long id of stack kUserStack into tStack
   put TestCheckpointFolder(tStack) into tFolder
   put TestRunWithCheckpoint(tStack, 1, tFolder) into tRan
   delete file tRan["file"]
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Last`}]}", tStack)) into tApplied
   set the label of button "Last" of card 1 of tStack to "The user's"
   put xtaBuildUndoAll(false) into tUndone
   TestDiagnostic tUndone["count"] && "/" && tUndone["entries"]
   TestAssert "a run whose copy is gone does not count", tRan["entry"] is 5 and tApplied["entry"] is 6 and tUndone["changed"] is not empty \
         and tUndone["count"] is 1 and tUndone["entries"] is ("6" & return)
   put xtaBuildUndoAll(true) into tUndone
   put TestRunWithCheckpoint(tStack, 2, tFolder) into tRan
   put TestRunWithCheckpoint(tStack, 3, tFolder) into tRan
   delete file tRan["file"]
   put xtaBuildUndo(8, false) into tUndone
   put xtaBuildEntries() into tEntries
   TestAssert "a run is given up", tRan["entry"] is 8 and tEntries[8]["state"] is "lost" and tEntries[7]["state"] is "applied"
   create button "By the user" in card 1 of tStack
   put xtaBuildUndo(7, false) into tUndone
   TestDiagnostic tUndone["count"] && "/" && tUndone["entries"] && "/" && tUndone["changed"]
   TestAssert "one that the run before it takes with it counts", tUndone["changed"] is not empty and tUndone["count"] is 2 \
         and tUndone["entries"] is ("8" & return & "7" & return)
   put xtaBuildUndo(7, true) into tUndone
   TestAssert "and is undone with it", tUndone["ok"] is true and tUndone["count"] is 2 and tUndone["undone"] is ("8" & return & "7" & return)
end TestUndoSaysHowManyChangesItWouldTake

-- A number that no change has was answered "That was undone already."
on TestUndoOfANumberNoChangeHas
   local tStack, tApplied, tUndone, tNumber
   put TestUserStack() into tStack
   put xtaBuildUndo(1, false) into tUndone
   TestAssert "with nothing done yet", tUndone["ok"] is false and tUndone["error"] contains "There is no change with that number"
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`Made`}]}", tStack)) into tApplied
   TestAssert "a change, with its number", tApplied["entry"] is 1
   repeat for each item tNumber in "2,77,0,-1,1.5,x"
      put xtaBuildUndo(tNumber, false) into tUndone
      TestAssert "the number " & tNumber & " is no change, and not one undone already", tUndone["ok"] is false and tUndone["undone"] is empty \
            and tUndone["error"] contains "There is no change with that number" and not (tUndone["error"] contains "already")
   end repeat
   put xtaBuildUndo(empty, false) into tUndone
   TestAssert "nor is no number at all", tUndone["ok"] is false and tUndone["error"] contains "There is no change with that number"
   TestAssert "nothing was undone by any of them", there is a button "Made" of card 1 of tStack
   put xtaBuildUndo("1.0", false) into tUndone
   TestAssert "the number 1.0 is 1", tUndone["ok"] is true and there is not a button "Made" of card 1 of tStack
   put xtaBuildUndo(1, false) into tUndone
   TestAssert "which was undone already now", tUndone["ok"] is false and tUndone["error"] contains "undone already"
end TestUndoOfANumberNoChangeHas

-- A change to a stack, applied to pStack: the entry's number
private function TestSetOfStack pStack, pProperties
   local tApplied
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{" & pProperties & "}}]}", pStack)) into tApplied
   TestDiagnostic tApplied["error"]
   return tApplied["entry"]
end TestSetOfStack

-- Where a stack's window is, and how large, is the user's: they move and
-- resize it while they work, and Undo does not ask about it. Undo of any
-- change to the stack put the window back where it had been before.
on TestUndoLeavesTheWindowWhereTheUserPutIt
   local tStack, tEntry, tUndone
   -- (on a phone a stack fills the screen, whatever its rect is set to)
   TestSkipIf "mobile"
   put TestUserStack() into tStack
   set the rect of tStack to 100, 100, 500, 400
   put TestSetOfStack(tStack, "`title`:`New`") into tEntry
   TestAssert "the title is set", tEntry is 1 and the title of tStack is "New"
   set the rect of tStack to 300, 200, 900, 700
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic tUndone["error"] & tUndone["changed"] && the rect of tStack
   TestAssert "undo takes the title back", tUndone["ok"] is true and the title of tStack is empty
   TestAssert "the window stays as the user left it", the rect of tStack is "300,200,900,700" and tUndone["note"] is empty

   -- What the change itself did to the window goes back where the user
   -- has left it alone
   put TestSetOfStack(tStack, "`rect`:[50,60,650,460]") into tEntry
   TestAssert "a change moves and resizes the window", the rect of tStack is "50,60,650,460"
   put xtaBuildUndo(tEntry, false) into tUndone
   TestAssert "undone, it is back", tUndone["ok"] is true and the rect of tStack is "300,200,900,700"

   put TestSetOfStack(tStack, "`rect`:[50,60,650,460]") into tEntry
   set the topLeft of tStack to 400, 300
   put xtaBuildUndo(tEntry, false) into tUndone
   TestDiagnostic the rect of tStack && tUndone["note"]
   TestAssert "moved since, it stays there, with the size it had before the change", tUndone["ok"] is true \
         and the rect of tStack is "400,300,1000,800"
   TestAssert "and the answer says so", tUndone["note"] contains kUserStack

   put TestSetOfStack(tStack, "`rect`:[50,60,650,460]") into tEntry
   set the rect of tStack to 50, 60, 750, 560
   put xtaBuildUndo(tEntry, false) into tUndone
   TestDiagnostic the rect of tStack && tUndone["note"]
   TestAssert "resized since, it keeps that size, at the place it had before the change", tUndone["ok"] is true \
         and the rect of tStack is "400,300,1100,800" and tUndone["note"] contains kUserStack

   -- (a width is not among the properties the engine lists for a stack)
   put TestSetOfStack(tStack, "`width`:300,`height`:250") into tEntry
   TestDiagnostic the rect of tStack
   TestAssert "a change to the width and height", the width of tStack is 300 and the height of tStack is 250
   set the topLeft of tStack to 10, 40
   put xtaBuildUndo(tEntry, false) into tUndone
   TestDiagnostic the rect of tStack
   TestAssert "goes back at the place the user moved it to", tUndone["ok"] is true and the rect of tStack is "10,40,710,540"
   put TestSetOfStack(tStack, "`width`:300,`height`:250") into tEntry
   set the width of tStack to 333
   put xtaBuildUndo(tEntry, false) into tUndone
   TestDiagnostic the rect of tStack
   TestAssert "a width the user gave it since stays, the height goes back", tUndone["ok"] is true and the width of tStack is 333 and the height of tStack is 500
end TestUndoLeavesTheWindowWhereTheUserPutIt

-- Several changes, the window moved between two of them, and a batch that
-- fails and takes itself back: each puts back what it did, and no more
on TestUndoOfSeveralChangesLeavesTheWindowToTheUser
   local tStack, tEntry, tUndone, tApplied
   -- (on a phone a stack fills the screen, whatever its rect is set to)
   TestSkipIf "mobile"
   put TestUserStack() into tStack
   set the rect of tStack to 100, 100, 500, 400
   put TestSetOfStack(tStack, "`rect`:[120,120,620,520]") into tEntry
   set the topLeft of tStack to 200, 210
   put TestSetOfStack(tStack, "`rect`:[10,40,310,340],`minWidth`:200") into tEntry
   TestAssert "two changes, the window moved between them", tEntry is 2 and the rect of tStack is "10,40,310,340"
   put xtaBuildUndo(1, false) into tUndone
   TestDiagnostic the rect of tStack
   TestAssert "the size is that before both, the place that the user chose", tUndone["ok"] is true and the rect of tStack is "200,210,600,510"

   set the rect of tStack to 100, 100, 500, 400
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`rect`:[10,40,310,340]}}," & \
         "{`action`:`set`,`object`:" & the id of button "Go" of card 1 of tStack & ",`properties`:{`label`:`x`}}]}", tStack)) into tApplied
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   TestAssert "a batch that changed more than the window", tUndone["ok"] is true and the rect of tStack is "100,100,500,400" \
         and the label of button "Go" of card 1 of tStack is empty
   -- (the second change fails, and the first is taken back)
   put TestPlan("{`changes`:[{`action`:`set`,`object`:`stack`,`properties`:{`rect`:[10,40,310,340]}}," & \
         "{`action`:`delete`,`object`:" & the id of button "Go" of card 1 of tStack & "}]}", tStack) into tApplied
   put 999999 into tApplied["changes"][2]["object"]
   put xtaBuildApply(tApplied) into tApplied
   TestDiagnostic tApplied["error"]
   TestAssert "a batch that fails puts the window back", tApplied["ok"] is false and tApplied["error"] contains "failed" \
         and the rect of tStack is "100,100,500,400"
end TestUndoOfSeveralChangesLeavesTheWindowToTheUser

--------------------------------------------------------------------------------
-- A control right above a group that is in a group

-- The same inside a group: a control right above an inner group had the
-- layer after that group's last control, and so came back in it
on TestUndoPutsAControlBackAboveAnInnerGroup
   local tStack, tCard, tOuter, tInner, tDeep, tBox, tBefore, tName
   put TestNewStack("xtaBuildInner") into tStack
   put the long id of card 1 of tStack into tCard
   create group "Outer" in tCard
   put it into tOuter
   create button "First" in tOuter
   create group "Inner" in tOuter
   put it into tInner
   create button "Low" in tInner
   create group "Deep" in tInner
   put it into tDeep
   create button "Deepest" in tDeep
   create button "Beside Deep" in tInner
   create button "Above" in tOuter
   create group "Bare" in tOuter
   create button "Above Bare" in tOuter
   create group "Box" in tOuter
   put it into tBox
   create button "In Box" in tBox
   create button "Last" in tOuter
   create button "Top" in tCard
   put TestPlaces(tCard) into tBefore
   TestDiagnostic replaceText(tBefore, return, "; ")
   repeat for each item tName in "Beside Deep,Above,Above Bare,Box,Last,Deep,First,Top"
      TestAssertSame "deleted, and undone:" && tName, TestPlacesAfterUndo(tStack, tCard, tName, true), tBefore
      TestAssertSame "sent to the back, and undone:" && tName, TestPlacesAfterUndo(tStack, tCard, tName, false), tBefore
   end repeat
   -- With the stack closed, and with another card open
   lock messages
   create card in tStack
   unlock messages
   TestAssert "another card is open", the number of this card of tStack is 2
   TestAssertSame "deleted and undone from another card", TestPlacesAfterUndo(tStack, tCard, "Above", true), tBefore
   TestAssertSame "sent to the back and undone from another card", TestPlacesAfterUndo(tStack, tCard, "Above", false), tBefore
   TestAssert "that card is open still", the number of this card of tStack is 2
   lock messages
   close tStack
   unlock messages
   TestAssertSame "deleted and undone in a stack that is closed", TestPlacesAfterUndo(tStack, tCard, "Above", true), tBefore
   TestAssertSame "sent to the back and undone in a stack that is closed", TestPlacesAfterUndo(tStack, tCard, "Above", false), tBefore
   TestAssert "the stack is closed still", the mode of tStack is 0
end TestUndoPutsAControlBackAboveAnInnerGroup

-- In a background, for every card that shows it
on TestUndoPutsAControlBackAboveAnInnerGroupOnEveryCard
   local tStack, tCard, tGroup, tInner, tBefore, tOther, tOtherBefore, tName
   put TestNewStack("xtaBuildInnerShared") into tStack
   put the long id of card 1 of tStack into tCard
   create group "Background" in tCard
   put it into tGroup
   create group "Buttons" in tGroup
   put it into tInner
   create button "Back" in tInner
   create button "Next" in tInner
   create field "Title" in tGroup
   create field "Note" in tGroup
   set the backgroundBehavior of tGroup to true
   set the defaultStack to the short name of tStack
   create card
   create button "Only Here" in tCard
   put the long id of card 2 of tStack into tOther
   put TestPlaces(tCard) into tBefore
   put TestPlaces(tOther) into tOtherBefore
   TestAssert "the other card shows the background", tOtherBefore contains "Title in Background"
   repeat for each item tName in "Title,Next"
      TestAssertSame "deleted, and undone:" && tName, TestPlacesAfterUndo(tStack, tCard, tName, true), tBefore
      TestAssertSame "and the other card is as before", TestPlaces(tOther), tOtherBefore
      TestAssertSame "sent to the back, and undone:" && tName, TestPlacesAfterUndo(tStack, tCard, tName, false), tBefore
      TestAssertSame "and the other card is as before, too", TestPlaces(tOther), tOtherBefore
   end repeat
end TestUndoPutsAControlBackAboveAnInnerGroupOnEveryCard

-- The user deletes or moves others before the undo, and the layer the
-- control had is not one of its group's now: it is back in its group. Out
-- of a background it would be missing on every other card
on TestUndoPutsAControlBackInItsGroupWhenOthersAreGone
   local tStack, tCard, tOther, tOuter, tInner, tId, tEntry, tUndone, tHow
   repeat for each item tHow in "delete,layer"
      put TestNewStack("xtaBuildInnerGone") into tStack
      put the long id of card 1 of tStack into tCard
      create group "Outer" in tCard
      put it into tOuter
      create group "Inner" in tOuter
      put it into tInner
      create button "Low" in tInner
      create button "Above" in tOuter
      put the id of button "Above" of tCard into tId
      create button "Inside" in tOuter
      set the backgroundBehavior of tOuter to true
      set the defaultStack to the short name of tStack
      create card
      put the long id of card 2 of tStack into tOther
      -- (a control taken out of a background goes to the open card)
      go tCard
      create button "Top" in tCard
      create button "Topmost" in tCard

      -- The group before it goes, and so three layers
      put TestTakeOut(tStack, tCard, tId, tHow is "delete") into tEntry
      TestAssertSame "the button is out of its group:" && tHow, TestPlaces(tOther), "Outer in card" & return & \
            "Inner in Outer" & return & "Low in Inner" & return & "Inside in Outer" & return
      delete control id (the id of tInner) of tCard
      put xtaBuildUndo(tEntry, true) into tUndone
      TestDiagnostic replaceText(TestPlaces(tCard), return, "; ")
      TestAssert "undone with the inner group gone:" && tHow, tUndone["ok"] is true
      TestAssertSame "the button is in its group, on the other card too:" && tHow, TestPlaces(tOther), \
            "Outer in card" & return & "Inside in Outer" & return & "Above in Outer" & return
      TestAssert "and nothing else is lost:" && tHow, TestPlaces(tCard) contains "Top in card" and TestPlaces(tCard) contains "Topmost in card" \
            and the number of controls of tCard is 5

      -- All others in it go: it is the only one
      put TestTakeOut(tStack, tCard, tId, tHow is "delete") into tEntry
      delete button "Inside" of tCard
      put xtaBuildUndo(tEntry, true) into tUndone
      TestDiagnostic replaceText(TestPlaces(tCard), return, "; ")
      TestAssert "undone with the group empty:" && tHow, tUndone["ok"] is true
      TestAssertSame "it is the only one in its group:" && tHow, TestPlaces(tOther), \
            "Outer in card" & return & "Above in Outer" & return

      -- Its group goes: what else is there stays
      put TestTakeOut(tStack, tCard, tId, tHow is "delete") into tEntry
      delete group "Outer" of tCard
      TestAssert "the group is gone from every card:" && tHow, there is not a group "Outer" of tCard and there is not a group "Outer" of tOther
      put xtaBuildUndo(tEntry, true) into tUndone
      TestDiagnostic replaceText(TestPlaces(tCard), return, "; ")
      TestAssert "and nothing else is lost with the group gone:" && tHow, TestPlaces(tCard) contains "Top in card" and TestPlaces(tCard) contains "Topmost in card"
      lock messages
      delete stack "xtaBuildInnerGone"
      unlock messages
   end repeat
end TestUndoPutsAControlBackInItsGroupWhenOthersAreGone

-- The user puts the group into the control that was in it. (Into itself,
-- a group crashes the engine)
on TestUndoOfALayerWhenTheGroupIsInTheControlNow
   local tStack, tCard, tOuter, tInner, tEntry, tUndone, tPlaces
   put TestNewStack("xtaBuildInnerTurned") into tStack
   put the long id of card 1 of tStack into tCard
   create group "Outer" in tCard
   put it into tOuter
   create button "Low" in tOuter
   create group "Inner" in tOuter
   put it into tInner
   create button "In Inner" in tInner
   create button "Top" in tCard
   put TestTakeOut(tStack, tCard, word 3 of tInner, false) into tEntry
   TestAssert "the inner group is on the card", word 1 of the long id of the owner of control id (word 3 of tInner) of tCard is "card"
   go tCard
   relayer control id (word 3 of tOuter) of tCard to front of control id (word 3 of tInner) of tCard
   put TestPlaces(tCard) into tPlaces
   TestAssert "by hand, the outer group goes into the inner one", tPlaces contains "Outer in Inner"
   put xtaBuildUndo(tEntry, true) into tUndone
   TestDiagnostic tUndone["ok"] && replaceText(TestPlaces(tCard), return, "; ")
   TestAssert "nothing is lost", the number of controls of tCard is 5 and TestPlaces(tCard) contains "Outer in Inner" \
         and TestPlaces(tCard) contains "Low in Outer" and TestPlaces(tCard) contains "In Inner in Inner"
end TestUndoOfALayerWhenTheGroupIsInTheControlNow

-- The name of each control of a card, and of the group it is in, or
-- "card" (the owner of a group on several cards is the one that is open)
private function TestPlaces pCard
   local tIndex, tOwner, tText
   repeat with tIndex = 1 to the number of controls of pCard
      put the long id of the owner of control tIndex of pCard into tOwner
      if word 1 of tOwner is "group" then
         put the short name of tOwner into tOwner
      else
         put "card" into tOwner
      end if
      put the short name of control tIndex of pCard && "in" && tOwner & return after tText
   end repeat
   return tText
end TestPlaces

-- Deletes a control, or sends it to the back, and undoes that: where
-- everything is after it (or what went wrong)
private function TestPlacesAfterUndo pStack, pCard, pName, pDelete
   local tId, tChange, tApplied, tUndone, tThere
   put the id of control pName of pCard into tId
   if pDelete then
      put "{`action`:`delete`,`object`:" & tId & "}" into tChange
   else
      put "{`action`:`set`,`object`:" & tId & ",`properties`:{`layer`:1}}" into tChange
   end if
   put xtaBuildApply(TestPlan("{`changes`:[" & tChange & "]}", pStack)) into tApplied
   if tApplied["ok"] is not true then
      return "not changed:" && tApplied["error"]
   end if
   put there is a control id tId of pCard into tThere
   if tThere is pDelete then
      return "not changed"
   end if
   put xtaBuildUndo(tApplied["entry"], false) into tUndone
   if tUndone["ok"] is not true then
      return "not undone:" && tUndone["error"] & tUndone["changed"]
   end if
   if the id of control pName of pCard is not tId then
      return "another id"
   end if
   return TestPlaces(pCard)
end TestPlacesAfterUndo

-- A batch that takes a control out of its group (deletes it, or puts it
-- above all others): its number in the journal
private function TestTakeOut pStack, pCard, pId, pDelete
   local tChange, tApplied
   if pDelete then
      put "{`action`:`delete`,`object`:" & pId & "}" into tChange
   else
      put "{`action`:`set`,`object`:" & pId & ",`properties`:{`layer`:" & the number of controls of pCard & "}}" into tChange
   end if
   put xtaBuildApply(TestPlan("{`changes`:[" & tChange & "]}", pStack)) into tApplied
   if tApplied["ok"] is not true then
      TestDiagnostic tApplied["error"]
   end if
   return tApplied["entry"]
end TestTakeOut

private command TestAssertSame pDescription, pActual, pExpected
   if pActual is not pExpected then
      TestDiagnostic "is:    " && replaceText(pActual, return, "; ")
      TestDiagnostic "wanted:" && replaceText(pExpected, return, "; ")
   end if
   TestAssert pDescription, pActual is pExpected
end TestAssertSame

--------------------------------------------------------------------------------
-- A control whose group, or card, the user has taken away since

-- A change of layer was then undone, and the answer was that the stack is
-- as it was. The control has its layer again, but not its group: undo says
-- where it is
on TestUndoOfALayerSaysWhereAControlIsWithItsGroupGone
   local tStack, tCard, tId, tInner, tEntry, tUndone
   put TestNewStack("xtaBuildUngrouped") into tStack
   put the long id of card 1 of tStack into tCard
   create group "Outer" in tCard
   create button "A" in group "Outer" of tCard
   create button "B" in group "Outer" of tCard
   put the id of button "B" of tCard into tId
   create button "C" in group "Outer" of tCard
   create button "Top" in tCard
   put TestTakeOut(tStack, tCard, tId, false) into tEntry
   go tCard
   ungroup group "Outer" of tCard
   put xtaBuildUndo(tEntry, true) into tUndone
   TestDiagnostic tUndone["error"] && replaceText(TestPlaces(tCard), return, "; ")
   TestAssert "undone, with its group ungrouped", tUndone["count"] is 1 and the layer of button "B" of tCard is 3
   TestAssertSame "and the answer says where it is", word 1 to -1 of tUndone["error"], \
         "button" && quote & "B" & quote && "(id" && tId & ") is on its card now, and not in the group it was in"

   -- With its group there, there is nothing to say
   create group "Around" in tCard
   create group "Inner" in group "Around" of tCard
   put it into tInner
   create button "D" in tInner
   create button "E" in tInner
   put the id of button "E" of tCard into tId
   create button "F" in tInner
   create button "G" in group "Around" of tCard
   put TestTakeOut(tStack, tCard, tId, false) into tEntry
   put xtaBuildUndo(tEntry, true) into tUndone
   TestAssert "undone, with its group there", tUndone["ok"] is true and tUndone["error"] is empty and TestPlaces(tCard) contains "E in Inner"
   -- An inner group, deleted: the control is in the outer one, at the
   -- layer it had
   put TestTakeOut(tStack, tCard, tId, false) into tEntry
   delete group "Inner" of tCard
   create button "H" in group "Around" of tCard
   create button "I" in group "Around" of tCard
   put xtaBuildUndo(tEntry, true) into tUndone
   TestDiagnostic tUndone["error"] && replaceText(TestPlaces(tCard), return, "; ")
   TestAssert "undone, with the inner group deleted", tUndone["count"] is 1 and TestPlaces(tCard) contains "E in Around"
   TestAssertSame "and the answer says where it is now", word 1 to -1 of tUndone["error"], \
         "button" && quote & "E" & quote && "(id" && tId & ") is in group" && quote & "Around" & quote && \
         "(id" && the id of group "Around" of tCard & ") now, and not in the group it was in"
end TestUndoOfALayerSaysWhereAControlIsWithItsGroupGone

-- A deleted control has nowhere to go back to then. It is not called
-- undone, and why is said in words ("error 87", "error 88" or "error 89"
-- before, the engine's own numbers)
on TestUndoOfADeleteWithNowhereToPutIt
   local tStack, tCard, tOther, tEntry, tUndone, tEntries, tHow, tPlaces
   repeat for each item tHow in "ungrouped,deleted,deleted from every card,the card"
      put TestNewStack("xtaBuildNowhere") into tStack
      put the long id of card 1 of tStack into tCard
      set the defaultStack to the short name of tStack
      create card
      put the long id of card 2 of tStack into tOther
      go tCard
      create group "Outer" in tCard
      create button "A" in group "Outer" of tCard
      create button "B" in group "Outer" of tCard
      create button "Alone" in tOther
      if tHow is "deleted from every card" then
         set the backgroundBehavior of group "Outer" of tCard to true
         go tOther
         place group "Outer" of tCard onto tOther
         go tCard
      end if
      if tHow is "the card" then
         put TestTakeOut(tStack, tCard, the id of button "Alone" of tOther, true) into tEntry
         delete tOther
      else
         put TestTakeOut(tStack, tCard, the id of button "B" of tCard, true) into tEntry
         if tHow is "ungrouped" then
            ungroup group "Outer" of tCard
         else
            delete group "Outer" of tCard
         end if
      end if
      TestAssert "deleted by the change:" && tHow, tEntry is an integer
      put TestPlaces(tCard) into tPlaces
      put xtaBuildUndo(tEntry, true) into tUndone
      if tHow is "the card" then
         TestAssertSame "why it was not undone:" && tHow, word 1 to -1 of tUndone["error"], "the deleted button was on a card that is not there any more"
      else
         TestAssertSame "why it was not undone:" && tHow, word 1 to -1 of tUndone["error"], "the deleted button was in a group that is not there any more"
      end if
      put xtaBuildEntries() into tEntries
      TestAssert "it is not called undone:" && tHow, tUndone["count"] is 0 and tUndone["undone"] is empty and tEntries[tEntry]["state"] is "applied"
      TestAssertSame "and the card is as it was:" && tHow, TestPlaces(tCard), tPlaces
      lock messages
      delete stack "xtaBuildNowhere"
      unlock messages
   end repeat
end TestUndoOfADeleteWithNowhereToPutIt

--------------------------------------------------------------------------------
-- What "Allow on This Stack" covers: the stack's own handlers

-- A user's stack with handlers in the places that code calls them from:
-- the stack (Twice, updateList), the card (cardTotal), a button (mouseUp),
-- a field (ownBeep), a behavior that is a button of the stack (fromBehavior),
-- and a private one that only the stack's own script reaches
private function TestStackWithHandlers
   local tStack, tCard
   put TestUserStack() into tStack
   put the long id of card "Main" of tStack into tCard
   TestSetScript tCard, "function cardTotal" & return & "return 12" & return & "end cardTotal"
   TestSetScript tStack, "function Twice pN" & return & "return pN * 2" & return & "end Twice" & return & \
         "on updateList" & return & "put `updated` into field `Notes` of card `Main` of me" & return & "end updateList" & return & \
         "private function hiddenOne" & return & "return 1" & return & "end hiddenOne" & return & \
         "on goElsewhere" & return & "go stack `xtaTestElsewhere`" & return & "end goElsewhere"
   TestSetScript the long id of button "Go" of tCard, "on mouseUp" & return & "put `pressed` into field `Notes` of card `Main` of stack `xtaTestUserStack`" & return & "end mouseUp"
   TestSetScript the long id of field "Notes" of tCard, "on ownBeep" & return & "put `beeped` into me" & return & "end ownBeep"
   create button "Shared" in card "Other" of tStack
   TestSetScript it, "on fromBehavior" & return & "put `shared` into field `Notes` of card `Main` of stack `xtaTestUserStack`" & return & "end fromBehavior"
   set the behavior of tCard to it
   return tStack
end TestStackWithHandlers

private command TestSetScript pObject, pScript
   replace "`" with quote in pScript
   set the script of pObject to pScript
   if the result is not empty then
      throw "TestSetScript:" && the result
   end if
end TestSetScript

-- Whether an allowance for the stack covers pCode, run on it (or on
-- pTarget, an id), and why not: "covered", or what is "beyond" with the
-- risks after a bar
private function TestCovers pCode, pStack, pTarget
   local tJson, tRun
   replace return with "\n" in pCode
   replace "`" with "\`" in pCode
   put "{`where`:`stack`,`code`:`" & pCode & "`" into tJson
   if pTarget is not empty then
      put ",`target`:" & pTarget after tJson
   end if
   put TestRunPlan(tJson & "}", pStack) into tRun
   if tRun["ok"] is not true then
      return "problem:" && tRun["problems"]
   end if
   if tRun["covered"] is true then
      return "covered"
   end if
   return tRun["beyond"] & "|" & tRun["risks"]
end TestCovers

private command TestCovered pLabel, pCode, pStack, pTarget
   local tSaid
   put TestCovers(pCode, pStack, pTarget) into tSaid
   TestAssert "covered:" && pLabel & TestWhy(tSaid), tSaid is "covered"
end TestCovered

private command TestAsked pLabel, pCode, pStack, pWhy
   local tSaid
   put TestCovers(pCode, pStack) into tSaid
   TestAssert "asked:" && pLabel & TestWhy(tSaid), tSaid is not "covered" and tSaid contains pWhy
end TestAsked

on TestAllowanceCoversTheStacksOwnHandlers
   local tStack
   put TestStackWithHandlers() into tStack
   TestCovered "a function of the stack's script", "put Twice(4)", tStack
   TestCovered "a command of the stack's script", "updateList", tStack
   TestCovered "a function of the card's script", "put cardTotal()", tStack
   TestCovered "a handler of a behavior in the stack", "fromBehavior", tStack
   TestCovered "a message to a button of the front card", "send `mouseUp` to button `Go`", tStack
   TestCovered "a message with the button, its card and me", "send `mouseUp` to button `Go` of card `Main` of this stack", tStack
   TestCovered "a message to an object of the stack, named", "send `mouseUp` to button `Go` of card `Main` of stack `xtaTestUserStack`", tStack
   TestCovered "a message to the button of a number", "repeat with i = 1 to 1" & return & "send `mouseUp` to button i" & return & "end repeat", tStack
   TestCovered "a message with a number", "send `updateList 3` to me", tStack
   TestCovered "a message to no object", "send `updateList`", tStack
   TestCovered "dispatch", "dispatch `ownBeep` to field `Notes`", tStack
   TestCovered "dispatch with parameters", "dispatch `ownBeep` to field `Notes` with 1, Twice(2)", tStack
   TestCovered "dispatch of a function", "dispatch function `Twice` to me with 4", tStack
   TestCovered "call", "call `updateList`", tStack
   TestCovered "call of an object", "call `mouseUp` of button `Go`", tStack
   TestCovered "several of them", "updateList" & return & "send `mouseUp` to button `Go`" & return & "put Twice(cardTotal())", tStack
   TestCovered "code that calls nothing", "put the number of controls of this card", tStack
   create invisible stack "xtaTestSub"
   set the mainStack of stack "xtaTestSub" to "xtaTestUserStack"
   create button "Deep" in card 1 of stack "xtaTestSub"
   TestSetScript it, "on deepOne" & return & "end deepOne"
   go tStack
   TestCovered "a message to a button of a substack", "send `deepOne` to button `Deep` of card 1 of stack `xtaTestSub`", tStack
   TestCovered "a private handler of the object it runs as", "put hiddenOne()", TestPrivateOnTheCard(tStack)
end TestAllowanceCoversTheStacksOwnHandlers

-- The same stack, with a private handler of that name in the card's script
private function TestPrivateOnTheCard pStack
   TestSetScript the long id of card "Main" of pStack, "private function hiddenOne" & return & "return 1" & return & "end hiddenOne"
   return pStack
end TestPrivateOnTheCard

on TestAllowanceCoversNothingBeyondTheStack
   local tStack, tLibrary, tElsewhere, tFront
   put TestStackWithHandlers() into tStack
   put TestNewStack("xtaTestLibrary") into tLibrary
   TestSetScript tLibrary, "on libraryOnly" & return & "end libraryOnly" & return & \
         "on Twice" & return & "end Twice" & return & "function updateList" & return & "end updateList"
   start using stack "xtaTestLibrary"
   put TestNewStack("xtaTestElsewhere") into tElsewhere
   TestSetScript tElsewhere, "on elsewhereOnly" & return & "end elsewhereOnly"
   create button "Far" in card 1 of tElsewhere
   TestSetScript it, "on mouseUp" & return & "end mouseUp"
   go tStack

   TestAsked "a handler only in a library", "libraryOnly", tStack, "calls handlers that are not in this code (libraryOnly)"
   TestAsked "one of the IDE's", "revIDESetEdited the long id of me", tStack, "calls handlers that are not in this code (revIDESetEdited)"
   TestAsked "one of another stack", "elsewhereOnly", tStack, "calls handlers that are not in this code (elsewhereOnly)"
   TestAsked "one that is nowhere", "put NotThere(3)", tStack, "calls handlers that are not in this code (NotThere)"
   TestAsked "one of each: only what is not the stack's is said", "updateList" & return & "libraryOnly", tStack, "calls handlers that are not in this code (libraryOnly)"
   TestAsked "a function's name as a command, which the library has", "Twice 4", tStack, "calls handlers that are not in this code (Twice)"
   TestAsked "a command's name as a function, which the library has", "put updateList()", tStack, "calls handlers that are not in this code (updateList)"
   TestAsked "a private handler of another script", "put hiddenOne()", tStack, "calls handlers that are not in this code (hiddenOne)"
   TestAsked "a handler of a script that is not on the way", "ownBeep", tStack, "calls handlers that are not in this code (ownBeep)"

   TestAsked "a message only the library has", "send `libraryOnly` to me", tStack, "sends messages"
   TestAsked "a message of the wrong kind", "send `Twice` to me", tStack, "sends messages"
   TestAsked "a private handler's name sent", "send `hiddenOne` to me", tStack, "sends messages"
   TestAsked "a message built as it runs", "send `mouse` & `Up` to button `Go`", tStack, "sends messages"
   TestAsked "a message in a variable", "put `mouseUp` into tM" & return & "send tM to button `Go`", tStack, "sends messages"
   TestAsked "a message that is a statement", "send `updateList libF(3)` to me", tStack, "sends messages"
   TestAsked "a message that begins with a space", "send ` updateList` to me", tStack, "sends messages"
   TestAsked "a message to an object of another stack", "send `mouseUp` to button `Far` of stack `xtaTestElsewhere`", tStack, "names a stack"
   TestAsked "a message to an object in a variable", "put `card 1` into tO" & return & "send `mouseUp` to tO", tStack, "sends messages"
   TestAsked "a message to an object built as it runs", "send `mouseUp` to (`button ` & 1)", tStack, "sends messages"
   TestAsked "a message to a stack in a variable", "send `mouseUp` to button 1 of stack tS", tStack, "names a stack"
   TestAsked "a message for later", "send `mouseUp` to button `Go` in 2 seconds", tStack, "messages sent for later"
   TestAsked "dispatch of another's", "dispatch `libraryOnly` to me", tStack, "sends messages"
   TestAsked "a parameter that calls the library", "dispatch `ownBeep` to field `Notes` with libF(2)", tStack, "calls handlers that are not in this code (libF)"
   TestAsked "call of another's", "call `libraryOnly`", tStack, "sends messages"
   TestAsked "call of an object in a variable", "call `mouseUp` of button tB", tStack, "sends messages"
   TestAsked "a risk with a handler of the stack", "updateList" & return & "put url `https://example.com/` into tX", tStack, "the network"
   TestAsked "a script changed", "set the properties of button `Go` to tArray" & return & "send `mouseUp` to button `Go`", tStack, "scripts it changes"

   -- A script before every other one that has the name answers first
   put TestNewStack("xtaTestFront") into tFront
   TestSetScript tFront, "on updateList" & return & "end updateList" & return & "on mouseUp" & return & "pass mouseUp" & return & "end mouseUp"
   insert the script of stack "xtaTestFront" into front
   go tStack
   TestAsked "a handler that a front script has too", "updateList", tStack, "calls handlers that are not in this code (updateList)"
   TestAsked "a message that a front script has too", "send `mouseUp` to button `Go`", tStack, "sends messages"
   -- but one of the IDE's sees every click, and passes it on
   set the _ideoverride of stack "xtaTestFront" to true
   TestCovered "a click that the IDE's own front script sees", "send `mouseUp` to button `Go`", tStack
   TestAsked "but no other name of it", "updateList", tStack, "calls handlers that are not in this code (updateList)"
   remove the script of stack "xtaTestFront" from front

   -- A behavior from another stack is not the stack's own
   set the script of card "Main" of tStack to empty
   create button "Lent" in card 1 of tElsewhere
   TestSetScript it, "function cardTotal" & return & "return 0" & return & "end cardTotal" & return & "on updateList" & return & "end updateList"
   set the behavior of card "Main" of tStack to it
   go tStack
   TestAsked "a handler of a behavior in another stack", "put cardTotal()", tStack, "calls handlers that are not in this code (cardTotal)"
   TestAsked "a handler that such a behavior answers first", "updateList", tStack, "calls handlers that are not in this code (updateList)"
   stop using stack "xtaTestLibrary"
   delete stack "xtaTestFront"
end TestAllowanceCoversNothingBeyondTheStack

-- The guard that holds a run to its stack (xtbGuardBegin) goes with the
-- run. One that could not be taken away is no script that answers first:
-- the stack's own handlers are still covered, as they were before that run.
-- (It was looked for by a constant declared further down, which is no
-- constant there.)
on TestAGuardLeftBehindIsNoScriptInFront
   local tStack
   put TestStackWithHandlers() into tStack
   create invisible stack "revXTalkAssistantGuard"
   set the _ideoverride of stack "revXTalkAssistantGuard" to true
   TestSetScript the long id of stack "revXTalkAssistantGuard", "on updateList" & return & "pass updateList" & return & "end updateList"
   insert the script of stack "revXTalkAssistantGuard" into front
   go tStack
   TestCovered "a handler of the stack that the guard has a line for", "updateList", tStack
   TestCovered "sent, too", "send `updateList` to me", tStack
   remove the script of stack "revXTalkAssistantGuard" from front
   delete stack "revXTalkAssistantGuard"
end TestAGuardLeftBehindIsNoScriptInFront

-- A script that does not compile does not go in front: the run it was to
-- hold to its stack does not go ahead
on TestARunWhoseGuardDoesNotCompileDoesNotRun
   local tStack, tPlan, tRan
   put TestUserStack() into tStack
   put TestRunPlan("{`code`:`set the cRan of this stack to true`,`where`:`stack`}", tStack) into tPlan
   put true into tPlan["unasked"]
   -- (go is a command: no handler can have its name)
   put "go" into tPlan["guard"]["M go"]["name"]
   put xtaRunCode(tPlan) into tRan
   TestAssert "nothing ran" & TestWhy(tRan["text"]), the cRan of tStack is empty and tRan["ok"] is false
   TestAssert "and it says why", tRan["text"] contains "could not be put in place, so nothing ran"
   TestAssert "no script is left in front", the frontScripts is empty
end TestARunWhoseGuardDoesNotCompileDoesNotRun

-- A property is a call too when a library in use has a getProp or setProp
-- handler for it: that handler runs, and the code says no more than "the
-- libProp of me". It ran without a question on a stack where runs were
-- allowed. The stack's own handlers, and properties that nothing handles,
-- are what the user let run.
on TestAllowanceSeesAPropertyThatALibraryHandles
   local tStack, tLibrary, tRun, tSaid, tRan
   put TestStackWithHandlers() into tStack
   TestSetScript tStack, the script of tStack & return & "getProp ownProp" & return & "return 7" & return & "end ownProp" & return & \
         "setProp ownProp pV" & return & "end ownProp"
   TestCovered "a property, with no library in use", "set the libProp of me to 4" & return & "put the libProp of me", tStack
   put TestNewStack("xtaTestLibrary") into tLibrary
   TestSetScript tLibrary, "getProp libProp" & return & "set the cReached of stack " & quote & "xtaTestLibrary" & quote & " to true" & return & "return 3" & return & "end libProp" & return & \
         "setProp libSet pV" & return & "set the cReached of stack " & quote & "xtaTestLibrary" & quote & " to true" & return & "end libSet"
   start using stack "xtaTestLibrary"
   go tStack
   put "uses properties that other scripts have handlers for" into tSaid
   TestAsked "a property that it reads", "put the libProp of me", tStack, tSaid && "(libProp)"
   TestAsked "with a key", "put the libProp[`a`] of card 1", tStack, tSaid && "(libProp)"
   TestAsked "one that it sets", "set the libSet of me to 4", tStack, tSaid && "(libSet)"
   TestAsked "without its the", "set libSet of me to 4", tStack, tSaid && "(libSet)"
   TestAsked "both, beside a handler of its own", "set the libSet of me to the libProp of me" & return & "updateList", tStack, tSaid && "(libProp, libSet)"
   TestAsked "a property that a variable names", "put `lib` & `Prop` into tP" & return & "put the tP of me", tStack, tSaid && "(libProp, libSet)"
   TestAsked "a variable with a word of the language for its name", "put `libProp` into data" & return & "put the data of me", tStack, tSaid && "(libProp, libSet)"
   TestAsked "it, which get sets", "get `libProp`" & return & "put the it of me", tStack, tSaid && "(libProp, libSet)"
   TestAsked "it, set", "get `libSet`" & return & "set it of me to 3", tStack, tSaid && "(libProp, libSet)"
   TestAsked "an element of an array", "put `libProp` into tA[1]" & return & "put the tA[1] of me", tStack, tSaid && "(libProp, libSet)"
   TestAsked "a comment before the name", "put the/**/libProp of me", tStack, tSaid && "(libProp)"
   TestAsked "a line that goes on", "put the \\" & return & "libProp of me", tStack, tSaid && "(libProp)"
   TestAsked "in code that it runs", "do `get the libProp of me`", tStack, tSaid && "(libProp)"
   TestCovered "a property of the stack's own handlers", "set the ownProp of me to the ownProp of me", tStack
   TestCovered "properties that nothing handles", "set the cTotal of me to the cTotal of me + 1", tStack
   TestCovered "the engine's", "put the short name of me into tName" & return & "set the width of button `Go` to the width of button `Go` + 1" & return & \
         "convert the short date to long date" & return & "put it && tName && the milliseconds && the number of lines of tName", tStack
   -- The sandbox's code can reach a library as well
   put TestRunPlan("{`code`:`put the libProp of me`}", tStack) into tRun
   TestAssert "in the sandbox too", tRun["covered"] is false and tRun["unseen"] is (tSaid && "(libProp)") and tRun["beyond"] is tRun["unseen"]
   TestAssert "a plan runs nothing", the cReached of tLibrary is empty
   put TestRunPlan("{`where`:`stack`,`code`:`put the libProp of me`}", tStack) into tRun
   put xtaRunCode(tRun) into tRan
   TestAssert "it is a call, as the engine has it" & TestWhy(tRan["text"]), tRan["output"] is 3 and the cReached of tLibrary is true
   stop using stack "xtaTestLibrary"
   -- A script in front, and one in the back
   insert the script of stack "xtaTestLibrary" into front
   TestAsked "one of a script in front", "put the libProp of me", tStack, tSaid && "(libProp)"
   remove the script of stack "xtaTestLibrary" from front
   insert the script of stack "xtaTestLibrary" into back
   TestAsked "one of a script in the back", "put the libProp of me", tStack, tSaid && "(libProp)"
   -- The IDE's own are no other scripts
   set the _ideoverride of stack "xtaTestLibrary" to true
   TestCovered "one of the IDE's", "put the libProp of me", tStack
   remove the script of stack "xtaTestLibrary" from back
end TestAllowanceSeesAPropertyThatALibraryHandles

-- A script can give its handlers other names, with the line alias "rev*"
-- for "oxt*": a handler answers to each of its names, so what an allowance
-- covers is the same for them. The IDE's own libraries have that line.
on TestAllowanceKnowsTheOtherNamesOfHandlers
   local tStack, tLibrary, tElsewhere, tFront, tCard, tRun, tRan
   put TestStackWithHandlers() into tStack
   put the long id of card "Main" of tStack into tCard
   TestSetScript tStack, "alias `old*` for `new*`" & return & the script of tStack & return & \
         "on newUpdate" & return & "put `old name` into field `Notes` of card `Main` of me" & return & "end newUpdate" & return & \
         "function newTwice pN" & return & "return pN * 2" & return & "end newTwice" & return & \
         "private function newHidden" & return & "return 1" & return & "end newHidden" & return & \
         "getProp newProp" & return & "return 7" & return & "end newProp"
   TestCovered "a command of the stack by its other name", "oldUpdate", tStack
   TestCovered "a function", "put oldTwice(4)", tStack
   TestCovered "one that is sent", "send `oldUpdate` to me", tStack
   TestCovered "a property", "put the oldProp of me", tStack
   TestAsked "a private one has no other name", "put oldHidden()", tStack, "calls handlers that are not in this code (oldHidden)"
   TestAsked "a function's other name as a command", "oldTwice 4", tStack, "calls handlers that are not in this code (oldTwice)"
   TestAsked "and sent", "send `oldTwice` to me", tStack, "sends messages"
   TestAsked "a name that no handler has", "oldNothing", tStack, "calls handlers that are not in this code (oldNothing)"
   put TestUnasked("oldUpdate" & return & "put field `Notes` of card `Main` of me", tStack, tRun) into tRan
   TestAssert "it runs" & TestWhy(tRan["text"]), tRun["covered"] is true and tRan["ok"] is true and tRan["output"] is "old name"

   -- A script before every other one that answers to the name
   put TestNewStack("xtaTestFront") into tFront
   TestSetScript tFront, "alias `updateList` for `frontList`" & return & "alias `mouseUp` for `frontClick`" & return & \
         "on frontList" & return & "end frontList" & return & "on frontClick" & return & "end frontClick"
   insert the script of stack "xtaTestFront" into front
   go tStack
   TestAsked "a handler whose name a front script gives one of its own", "updateList", tStack, "calls handlers that are not in this code (updateList)"
   TestAsked "a message", "send `mouseUp` to button `Go`", tStack, "sends messages"
   remove the script of stack "xtaTestFront" from front
   TestCovered "with the front script gone", "updateList" & return & "send `mouseUp` to button `Go`", tStack

   -- A library that answers to it: whether the stack's own still does is
   -- looked at again when the code calls it
   put TestNewStack("xtaTestLibrary") into tLibrary
   TestSetScript tLibrary, "alias `updateList` for `libraryList`" & return & "alias `libProp` for `newProp`" & return & \
         "on libraryList" & return & "end libraryList" & return & \
         "getProp newProp" & return & "return 3" & return & "end newProp"
   start using stack "xtaTestLibrary"
   go tStack
   put TestRunPlan("{`where`:`stack`,`code`:`updateList`}", tStack) into tRun
   TestAssert "the stack's own is covered, and guarded", tRun["covered"] is true and tRun["guard"]["M updatelist"]["name"] is "updateList"
   TestAsked "a handler only the library has", "libraryList", tStack, "calls handlers that are not in this code (libraryList)"
   TestAsked "a property that the library handles", "put the libProp of me", tStack, "uses properties that other scripts have handlers for (libProp)"
   create group "Nav" in tCard
   set the backgroundBehavior of it to true
   TestSetScript it, "on shadowed" & return & "put `own` into field `Notes` of card `Main` of stack `xtaTestUserStack`" & return & "end shadowed"
   TestSetScript tLibrary, "alias `shadowed` for `libraryShadowed`" & return & "on libraryShadowed" & return & "set the cReached of stack `xtaTestLibrary` to true" & return & "end libraryShadowed"
   put TestUnasked("shadowed" & return & "put field `Notes`", tStack, tRun) into tRan
   TestAssert "the stack's own answers" & TestWhy(tRan["text"]), tRun["covered"] is true and tRan["output"] is "own" and the cReached of tLibrary is empty
   put TestUnasked("delete group `Nav`" & return & "shadowed", tStack, tRun) into tRan
   TestAssert "and the library's does not once that is gone" & TestWhy(tRan["text"]), tRan["ok"] is false and the cReached of tLibrary is empty
   stop using stack "xtaTestLibrary"

   -- A behavior from another stack that answers to it before the stack does
   put TestStackWithHandlers() into tStack
   put the long id of card "Main" of tStack into tCard
   put TestNewStack("xtaTestElsewhere") into tElsewhere
   create button "Lent" in card 1 of tElsewhere
   TestSetScript it, "alias `updateList` for `lentList`" & return & "on lentList" & return & "set the cReached of stack `xtaTestElsewhere` to true" & return & "end lentList"
   set the script of tCard to empty
   set the behavior of tCard to the long id of button "Lent" of card 1 of tElsewhere
   go tStack
   TestAsked "a handler that such a behavior answers first", "updateList", tStack, "calls handlers that are not in this code (updateList)"
   set the behavior of tCard to empty
   create button "Borrower" in tCard
   set the behavior of it to the long id of button "Lent" of card 1 of tElsewhere
   put TestUnasked("put `Borrower` into tName" & return & "send `updateList` to button tName", tStack, tRun) into tRan
   TestAssert "one that the code finds as it runs is stopped" & TestWhy(tRan["text"]), tRun["covered"] is true and tRan["held"] is true and the cReached of tElsewhere is empty
end TestAllowanceKnowsTheOtherNamesOfHandlers

-- The sandbox's allowance is what it was: for code that calls nothing it
-- did not bring, whatever the stack in front has
on TestAllowanceForTheSandboxIsAsItWas
   local tStack, tRun
   put TestStackWithHandlers() into tStack
   put TestRunPlan("{`code`:`put 6 * 7`}", tStack) into tRun
   TestAssert "plain code is covered", tRun["covered"] is true and tRun["beyond"] is empty
   put TestRunPlan("{`code`:`put Twice(4)`}", tStack) into tRun
   TestAssert "a handler of the stack in front is not the sandbox's", tRun["covered"] is false \
         and tRun["beyond"] is "calls handlers that are not in this code (Twice)"
   put TestRunPlan("{`code`:`send \`mouseUp\` to me`}", tStack) into tRun
   TestAssert "nor is a message covered", tRun["covered"] is false and tRun["beyond"] is "sends messages"
   put TestRunPlan("{`code`:`libDanger 2`,`handlers`:`function libDanger\nreturn 1\nend libDanger`}", tStack) into tRun
   TestAssert "a function it brings does not hide a command it calls", tRun["covered"] is false \
         and tRun["beyond"] is "calls handlers that are not in this code (libDanger)"
end TestAllowanceForTheSandboxIsAsItWas

-- A run that was not asked about is held to the stack while it runs: a
-- handler of the stack may leave another stack in front
on TestRunUnaskedIsHeldToItsStack
   local tStack, tElsewhere, tRun, tRan
   put TestStackWithHandlers() into tStack
   put TestNewStack("xtaTestElsewhere") into tElsewhere
   create button "Far" in card 1 of tElsewhere
   TestSetScript it, "on mouseUp" & return & "set the cReached of this stack to true" & return & "end mouseUp"
   create field "Notes" in card 1 of tElsewhere
   TestSetScript it, "on ownBeep" & return & "set the cReached of this stack to true" & return & "end ownBeep"
   go tStack

   -- what it covers runs
   put TestUnasked("send `mouseUp` to button `Go`" & return & "put field `Notes` && Twice(4)", tStack, tRun) into tRan
   TestAssert "a covered message is answered" & TestWhy(tRan["text"]), tRan["ok"] is true and tRan["output"] is "pressed 8"
   put TestUnasked("dispatch `ownBeep` to field `Notes`" & return & "dispatch function `Twice` to me with 21" & return & "put the result && field `Notes`", tStack, tRun) into tRan
   TestAssert "and a dispatched one, with a function's value" & TestWhy(tRan["text"]), tRan["ok"] is true and tRan["output"] is "42 beeped"
   put TestUnasked("call `mouseUp` of button `Go`" & return & "put field `Notes`", tStack, tRun) into tRan
   TestAssert "and one of call" & TestWhy(tRan["text"]), tRan["ok"] is true and tRan["output"] is "pressed"
   put TestUnasked("send `mouseUp` to field `Notes`" & return & "put `on`", tStack, tRun) into tRan
   TestAssert "a click that nothing answers is no error" & TestWhy(tRan["text"]), tRan["ok"] is true and tRan["output"] is "on"
   TestAssert "nothing is left before the scripts", the frontScripts is empty and there is not a stack "revXTalkAssistantGuard"

   -- what goes to the stack that a handler brought to the front does not
   put TestUnasked("goElsewhere" & return & "send `mouseUp` to button 1", tStack, tRun) into tRan
   TestAssert "the plan covers it", tRun["covered"] is true
   TestAssert "a message to another stack's button stops the run" & TestWhy(tRan["text"]), tRan["ok"] is false \
         and tRan["text"] contains ("mouseUp was stopped on its way to the stack" && quote & "xtaTestElsewhere" & quote) and tRan["held"] is true and the cReached of tElsewhere is empty
   go tStack
   put TestUnasked("goElsewhere" & return & "dispatch `ownBeep` to field `Notes`", tStack, tRun) into tRan
   TestAssert "so does a dispatched one" & TestWhy(tRan["text"]), tRan["ok"] is false and the cReached of tElsewhere is empty
   go tStack
   put TestUnasked("goElsewhere" & return & "call `mouseUp` of button 1", tStack, tRun) into tRan
   TestAssert "and one of call" & TestWhy(tRan["text"]), tRan["ok"] is false and the cReached of tElsewhere is empty
   go tStack
   put TestUnasked("goElsewhere" & return & "try" & return & "send `mouseUp` to button 1" & return & "catch tE" & return & "end try", tStack, tRun) into tRan
   TestAssert "and one whose error the code keeps to itself is said too" & TestWhy(tRan["text"]), tRan["ok"] is false \
         and tRan["text"] contains "was stopped on its way to the stack" and the cReached of tElsewhere is empty
   go tStack
   TestAssert "nothing is left before the scripts then either", the frontScripts is empty and there is not a stack "revXTalkAssistantGuard"

   -- a run that the user was asked about does as the code says
   put TestRunPlan("{`where`:`stack`,`code`:`goElsewhere\nsend \`mouseUp\` to button 1`}", tStack) into tRun
   put xtaRunCode(tRun) into tRan
   TestAssert "a run asked about is not held" & TestWhy(tRan["text"]), tRan["ok"] is true and the cReached of tElsewhere is true
end TestRunUnaskedIsHeldToItsStack

-- pCode's run on pStack as the window runs it when it does not ask
private function TestUnasked pCode, pStack, @xRun
   replace return with "\n" in pCode
   replace "`" with "\`" in pCode
   put TestRunPlan("{`where`:`stack`,`code`:`" & pCode & "`}", pStack) into xRun
   put true into xRun["unasked"]
   return xtaRunCode(xRun)
end TestUnasked

-- A call whose name a library has too is the stack's own while its script
-- is on the way, and is stopped once the code has taken it away
on TestRunUnaskedDoesNotFallToALibrary
   local tStack, tLibrary, tRun, tRan
   put TestStackWithHandlers() into tStack
   put TestNewStack("xtaTestLibrary") into tLibrary
   TestSetScript tLibrary, "on shadowed" & return & "set the cReached of stack `xtaTestLibrary` to true" & return & "end shadowed"
   create group "Nav" in card "Main" of tStack
   set the backgroundBehavior of it to true
   TestSetScript it, "on shadowed" & return & "put `own` into field `Notes` of card `Main` of stack `xtaTestUserStack`" & return & "end shadowed"
   start using stack "xtaTestLibrary"
   go tStack
   put TestUnasked("shadowed" & return & "put field `Notes`", tStack, tRun) into tRan
   TestAssert "the stack's own answers" & TestWhy(tRan["text"]), tRun["covered"] is true and tRan["output"] is "own" and the cReached of tLibrary is empty
   put TestUnasked("delete group `Nav`" & return & "shadowed", tStack, tRun) into tRan
   TestAssert "and the library's does not once that is gone" & TestWhy(tRan["text"]), tRan["ok"] is false and the cReached of tLibrary is empty
   stop using stack "xtaTestLibrary"
end TestRunUnaskedDoesNotFallToALibrary

--------------------------------------------------------------------------------
-- Several statements on one line

-- The engine takes a second statement on a line with nothing between them
-- (put 1 into x doThis), so each is looked at as if it had its own line
on TestScanReadsEachStatementOfALine
   local tLine, tScan
   repeat for each line tLine in ("put 1 into x libOne" & return & "get 1 libOne" & return & "get (1)libOne" & return & "get `a`libOne" & return & \
         "get 1libOne" & return & "get the seconds libOne" & return & "put empty into x libOne" & return & "lock screen libOne" & return & \
         "lock messages libOne" & return & "wait 1 millisecond libOne" & return & "set the itemDelimiter to tab libOne" & return & \
         "end if libOne" & return & "catch e libOne" & return & "finally libOne" & return & "default libOne" & return & \
         "put x[1] into y[2] libOne" & return & "go next card libOne" & return & "get the cName of me libOne" & return & \
         "get 1 get 2 libOne" & return & "put 1 into it libOne" & return & "get url `http://a.b/` libOne")
      put TestScan(tLine) into tScan
      TestAssert "a call after another statement:" && tLine & TestWhy(tScan["calls"]), tScan["calls"] is "libOne"
   end repeat
   TestAssert "a do after another statement", "code it builds as it runs" is among the lines of TestRisks("get 1 do tText")
   TestAssert "a global after another statement", "global variables" is among the lines of TestRisks("get 1 global gSecret")
   TestAssert "a kill after another statement", "other programs" is among the lines of TestRisks("get 1 kill process tName")
   TestAssert "a tool chosen after another statement", "settings that stay changed" is among the lines of TestRisks("get 1 choose browse tool")
   TestAssert "a click after another statement", "the mouse, the keyboard or the menus" is among the lines of TestRisks("get 1 click at 10,10")
   TestAssert "a script inserted after another statement", "scripts that stay in use" is among the lines of TestRisks("get 1 insert the script of me into back")
   put TestScan("put 1 into x send `libOne` to me") into tScan
   TestAssert "a send after another statement", tScan["unseen"] is "sends messages"
   put TestScan("put `a` into x dispatch `libOne` to me") into tScan
   TestAssert "a dispatch after another statement, by its own literal", tScan["unseen"] is "sends messages" and tScan["sent"][1]["name"] is "libOne"
   put TestScan("get 1 do `libOne`") into tScan
   TestAssert "what such a do runs is read as code", tScan["risks"] contains "code it builds as it runs"
   put TestScan("get 1 send `quit` to me") into tScan
   TestAssert "and what such a send runs", tScan["risks"] contains "quitting"
   TestAssert "a message for later in a time that is a literal", "messages sent for later" is among the lines of TestRisks("send `x` to me in `0` seconds")
   TestAssert "a message for later in a time below zero", "messages sent for later" is among the lines of TestRisks("send `x` to me in -1 seconds")
   put TestScan(numToCodepoint(233) & "conomiser 1") into tScan
   TestAssert "a handler whose name begins with an accented letter", tScan["calls"] is (numToCodepoint(233) & "conomiser")
   put TestScan("put f" & numToCodepoint(233) & "(1)") into tScan
   TestAssert "or ends with one, before a bracket", tScan["calls"] is ("f" & numToCodepoint(233))
end TestScanReadsEachStatementOfALine

-- and ordinary code, one statement on each line, calls nothing it did
-- not before
on TestScanFindsNoCallInOrdinaryLines
   local tLine, tScan
   repeat for each line tLine in ("put tA into tB" & return & "put the cName of me & tA into field tName of card tCard" & return & \
         "repeat with tI = tA down to tB step tC" & return & "repeat for each line tLine in tText" & return & "repeat for each key tKey in tArr" & return & \
         "repeat for tCount times" & return & "repeat until tDone" & return & "end repeat" & return & "next repeat" & return & "exit mouseUp" & return & \
         "if tA is not tB and tC contains tD then" & return & "else if tA is among the lines of tB then" & return & "switch tKind" & return & "case tKind" & return & \
         "catch tError" & return & "throw tError" & return & "return tA & tB" & return & "local tA, tB" & return & \
         "sort lines of tText ascending numeric by word tN of each" & return & "sort tText by tKey" & return & \
         "filter tText with regex pattern tPattern into tOut" & return & "filter lines of tText without tPattern" & return & "filter tText matching wildcard tPattern" & return & \
         "replace tA with tB in tC" & return & "split tArr by return and tab" & return & "combine tArr using comma and tKey" & return & \
         "set the cSize of button tName to tSize" & return & "set the loc of last button to tX, tY" & return & "add tA to tB" & return & "multiply tA by tB" & return & \
         "convert tDate from short date to dateItems" & return & "convert tDate to long date and long time" & return & \
         "answer tText with tA or tB titled tTitle" & return & "answer error tText" & return & "answer information tText as sheet" & return & "ask question tText with tDefault" & return & \
         "answer file tPrompt with type tTypes" & return & "move button tName to tX, tY in tTime milliseconds" & return & "go card tName" & return & "go to card tName of stack tStack" & return & \
         "go next card" & return & "visual effect dissolve fast" & return & "lock screen for visual effect" & return & "unlock screen with visual effect dissolve" & return & \
         "show group tName at tX, tY" & return & "wait tTime milliseconds with messages" & return & "wait until tDone with messages" & return & "wait for messages" & return & \
         "create button tName in group tGroup" & return & "create invisible group tName" & return & "delete char tA to tB of tText" & return & "delete variable tArr[tKey]" & return & \
         "select char tA to tB of field tName" & return & "select after text of field tName" & return & "find whole tText in field tName" & return & \
         "put tA before char tN of tB" & return & "put byte tN to tM of tData into tOut" & return & "get tA mod tB" & return & "get not tA" & return & "get there is a button tName" & return & \
         "get tA is within tB" & return & "get tA begins with tB" & return & "get tA is an integer" & return & "play audioClip tName" & return & "play tName looping" & return & \
         "encrypt tData using tCipher with password tPass and salt tSalt at tBits bit" & return & "encrypt tData using tCipher with key tKey and iv tIV" & return & \
         "union tA with tB" & return & "group button tA and button tB" & return & "mark cards where tA" & return & "push card tName" & return & "pop card into tCard" & return & \
         "dispatch tName to button tB with tA, tC" & return & "request tText of program tName" & return & "undo" & return & "beep tCount" & return & "put the number of lines of tText" & return & \
         "delete local tArr[tKey]" & return & "put field id tId of card id tCard into tText" & return & "copy tObject to group tGroup" & return & \
         "export snapshot from tObject at size tSize to tData as PNG" & return & "launch document tPath")
      put TestScan(tLine) into tScan
      TestAssert "calls nothing:" && tLine & TestWhy(tScan["calls"]), tScan["calls"] is empty
   end repeat
end TestScanFindsNoCallInOrdinaryLines

--------------------------------------------------------------------------------
-- A run on a stack that changes another stack

-- The stack that a run is on has its checkpoint and its entry, as before;
-- another stack that the code changes has them too, as after a run in the
-- sandbox, and each goes back on its own
on TestAStackRunThatChangesAnotherStackCanBeUndone
   local tStack, tOther, tRun, tRan, tEntries, tUndone, tFiles
   TestSkipIfNot "shell"
   put TestUserStack() into tStack
   put TestNewStack("xtaTestSecond") into tOther
   put TestNewStack("xtaTestThird") into tFiles
   go tStack
   put TestRunPlan("{`where`:`stack`,`code`:`set the cMark of this stack to 1\nset the cMark of stack \`xtaTestSecond\` to 1`}", tStack) into tRun
   TestAssert "the other stack is still a risk that the user is asked about", tRun["risks"] is "the user's stacks" and tRun["covered"] is false
   TestAssert "and the question can say that it is saved first", tRun["savesOthers"] is true
   put xtaRunCode(tRun) into tRan
   TestDiagnostic tRan["text"]
   put xtaBuildEntries() into tEntries
   TestAssert "it ran, and changed both", tRan["ok"] is true and the cMark of tStack is 1 and the cMark of tOther is 1
   TestAssert "the run's own entry is as it was" & TestWhy(tRan["entries"]), tRan["entry"] is 1 and tEntries[1]["main"] is kUserStack \
         and tEntries[1]["summary"] is ("Ran code on the stack" && quote & kUserStack & quote)
   TestAssert "the other stack has one too", tRan["entries"] is ("1" & return & "2") and tEntries[2]["main"] is "xtaTestSecond" and tEntries[2]["state"] is "applied" \
         and tEntries[2]["summary"] is ("Ran code on the stack" && quote & kUserStack & quote && "that changed the stack" && quote & "xtaTestSecond" & quote)
   TestAssert "the result names the other stack, and not the one that was not touched", tRan["changed"] is "xtaTestSecond" and tRan["cannotUndo"] is empty and tRan["watched"] is 1
   TestAssert "in words for the model", tRan["text"] contains ("The run changed the user's stack" && quote & "xtaTestSecond" & quote & ".") \
         and tRan["text"] contains "so this can be undone"
   TestAssert "and for the user", tRan["summary"] is ("Ran the code on the stack" && quote & kUserStack & quote & ": no error. It changed the stack" && quote & "xtaTestSecond" & quote)
   put xtaBuildUndo(2, false) into tUndone
   TestAssert "the other stack goes back alone" & TestWhy(tUndone["error"] & tUndone["changed"]), tUndone["ok"] is true \
         and the cMark of stack "xtaTestSecond" is empty and the cMark of stack kUserStack is 1
   put xtaBuildUndo(1, false) into tUndone
   TestAssert "and the run's own stack too" & TestWhy(tUndone["error"] & tUndone["changed"]), tUndone["ok"] is true and the cMark of stack kUserStack is empty

   -- The run's own stack left as it was: the other's entry is the run's
   put xtaRunCode(TestRunPlan("{`where`:`stack`,`code`:`set the cMark of stack \`xtaTestSecond\` to 2`}", the long id of stack kUserStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "a run that changes the other alone", tRan["entry"] is 3 and tRan["entries"] is 3 and tRan["changed"] is "xtaTestSecond" \
         and tRan["text"] contains "left it as it was"
   -- One it only reads keeps nothing
   put xtaRunCode(TestRunPlan("{`where`:`stack`,`code`:`put the cMark of stack \`xtaTestSecond\``}", the long id of stack kUserStack)) into tRan
   TestAssert "a run that reads the other", tRan["output"] is 2 and tRan["entry"] is empty and tRan["entries"] is empty and tRan["changed"] is empty
   -- One that names no other stack is not looked after for any
   put xtaRunCode(TestRunPlan("{`where`:`stack`,`code`:`set the cMark of this stack to 4`}", the long id of stack kUserStack)) into tRan
   TestAssert "a run that names no other stack", tRan["watched"] is 0 and tRan["entry"] is 4 and tRan["entries"] is empty
   put xtaRunCode(TestRunPlan("{`where`:`stack`,`code`:`set the cMark of stack \`" & kUserStack & "\` to 5`}", the long id of stack kUserStack)) into tRan
   TestAssert "nor one that names its own", tRan["watched"] is 0 and tRan["entry"] is 5

   -- The run gives its own stack a new name, and closes another
   put xtaRunCode(TestRunPlan("{`where`:`stack`,`code`:`set the name of this stack to \`xtaTestRenamed\`\ndelete stack \`xtaTestSecond\`\nset the cMark of stack \`xtaTestThird\` to 6`}", \
         the long id of stack kUserStack)) into tRan
   TestDiagnostic tRan["text"]
   TestAssert "a closed stack is not taken for the renamed one", tRan["cannotUndo"] is "xtaTestSecond" and tRan["text"] contains ("The stack" && quote & "xtaTestSecond" & quote && "is not open any more")
   TestAssert "nor the renamed one for a stack that the run made", not (tRan["text"] contains "left a new stack")
   put xtaBuildEntries() into tEntries
   TestAssert "the third stack's change is still undone", line 1 of tRan["entries"] is 6 and tEntries[line -1 of tRan["entries"]]["main"] is "xtaTestThird"
   put xtaBuildUndo(line -1 of tRan["entries"], false) into tUndone
   TestAssert "on its own" & TestWhy(tUndone["error"] & tUndone["changed"]), tUndone["ok"] is true and the cMark of stack "xtaTestThird" is empty
   delete stack "xtaTestThird"
   delete stack "xtaTestRenamed"
end TestAStackRunThatChangesAnotherStackCanBeUndone

-- A message is asked about, and not only stopped, when the object it goes
-- to is there already and a script beyond the stack would answer
on TestAllowanceAsksWhenAnObjectOfTheStackPassesItOn
   local tStack, tElsewhere, tRun, tRan
   put TestStackWithHandlers() into tStack
   put TestNewStack("xtaTestElsewhere") into tElsewhere
   create button "Shared" in card 1 of tElsewhere
   TestSetScript it, "on mouseUp" & return & "set the cReached of stack `xtaTestElsewhere` to true" & return & "end mouseUp"
   create button "Lent" in card "Main" of tStack
   set the behavior of it to the long id of button "Shared" of card 1 of tElsewhere
   go tStack
   TestAsked "a click on a button whose behavior is in another stack", "send `mouseUp` to button `Lent`", tStack, "sends messages"
   TestAsked "the same with dispatch", "dispatch `mouseUp` to button `Lent` of card `Main` of me", tStack, "sends messages"
   TestAsked "the same with call", "call `mouseUp` of button `Lent`", tStack, "sends messages"
   TestAsked "a message that no handler answers there", "send `ownBeep` to button `Go`", tStack, "sends messages"
   TestAsked "a name that is called of an object and sent too", "call `mouseUp` of button `Go`" & return & "send `mouseUp` to me", tStack, "sends messages"
   TestCovered "the button beside it", "send `mouseUp` to button `Go`", tStack
   TestCovered "a click on a field with no script for it", "send `mouseUp` to field `Notes`", tStack
   TestCovered "one on an object that is not there yet", "send `mouseUp` to button `Later`", tStack
   TestAssert "the plan leaves the defaultStack as it was", the short name of the defaultStack is kUserStack
   -- A button that the text leaves to a variable is looked at as it runs
   put TestUnasked("put `Lent` into tName" & return & "send `mouseUp` to button tName", tStack, tRun) into tRan
   TestAssert "one named by a variable is stopped" & TestWhy(tRan["text"]), tRun["covered"] is true and tRan["held"] is true and tRan["ok"] is false \
         and the cReached of tElsewhere is empty and tRan["text"] contains "Send the same code again, and the user is asked."
   put TestUnasked("call `ownBeep` of field `Notes`" & return & "put field `Notes`", tStack, tRun) into tRan
   TestAssert "a call of an object is answered by it, and not by the card" & TestWhy(tRan["text"]), tRan["ok"] is true and tRan["held"] is false and tRan["output"] is "beeped"
end TestAllowanceAsksWhenAnObjectOfTheStackPassesItOn

-- record writes the sound it records as a file, and _internal, which the
-- engine takes in the IDE alone, builds and signs standalones
on TestRiskScanNamesRecordAndInternal
   TestAssert "a sound recorded", "files" is among the lines of TestRisks("record sound file tPath")
   TestAssert "one recorded after another statement", "files" is among the lines of TestRisks("get 1 record sound file `a.wav`")
   TestAssert "a standalone built", "files" is among the lines of TestRisks("_internal deploy linux tParams")
   TestAssert "the word in a name or a text is none", TestRisks("put the cRecord of me & `record sound` into tRecord") is empty
end TestRiskScanNamesRecordAndInternal

--------------------------------------------------------------------------------
-- Opening a stack, and showing one (the tools open_stack and show_in_ide)

-- The handlers of the stacks below that ran, in order
global gXtaTestMarks

-- A stack named pName, in memory with no window, whose handlers for each
-- message that opens, closes or moves a stack leave a mark: the card "Main"
-- with the button "Go" and the field "Notes", and the card "Other" with
-- the button "Far". Its long id.
private function TestStackWithMarks pName
   local tStack, tCard, tMessage, tScript, tOldDefault
   put the defaultStack into tOldDefault
   lock messages
   create invisible stack pName
   put the long id of stack pName into tStack
   set the rect of tStack to "300,300,700,600"
   put the long id of card 1 of tStack into tCard
   set the name of tCard to "Main"
   create button "Go" in tCard
   set the script of it to "on mouseUp" & return & "   put 1 into tOne" & return & "end mouseUp" & return & return & \
         "private function xtaTestSecond" & return & "   return 2" & return & "end xtaTestSecond"
   create field "Notes" in tCard
   set the defaultStack to pName
   create card "Other"
   put the long id of card "Other" of tStack into tCard
   create button "Far" in tCard
   put the long id of card "Main" of tStack into tCard
   go tCard
   repeat for each item tMessage in "preOpenStack,openStack,preOpenCard,openCard,closeCard,closeStack,closeStackRequest,resumeStack,suspendStack,libraryStack,moveStack,resizeStack"
      put "on" && tMessage & return & "global gXtaTestMarks" & return & "put `" & tMessage & " ` after gXtaTestMarks" & return & "end" && tMessage & return after tScript
   end repeat
   TestSetScript tStack, tScript
   set the visible of tStack to true
   set the defaultStack to tOldDefault
   unlock messages
   return tStack
end TestStackWithMarks

-- Saves pStack as pFile (its folder is made), takes it out of memory, and
-- returns the file
private function TestFileOf pStack, pFile
   local tPart, tPath, tName
   set the itemDelimiter to slash
   repeat with tPart = 2 to the number of items of pFile - 1
      put item 1 to tPart of pFile into tPath
      if there is not a folder tPath then
         create folder tPath
      end if
   end repeat
   put the short name of pStack into tName
   lock messages
   save pStack as pFile
   if the result is not empty then
      throw "TestFileOf:" && the result
   end if
   -- (LiveCode 9.6.3 crashes when the defaultStack is deleted)
   if the short name of the defaultStack is tName then
      set the defaultStack to kBuild
   end if
   delete stack tName
   unlock messages
   put empty into gXtaTestMarks
   return pFile
end TestFileOf

private function TestShowFolder
   return TestRealTemporary() & "/xtatest-show-" & the milliseconds & "-" & random(100000)
end TestShowFolder

-- What a call that is refused leaves as it was: the stacks in memory and
-- their windows, the card each shows, what is selected, the defaultStack
-- and lockMessages
private function TestStateNow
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
end TestStateNow

-- The IDE's part, as far as these tools use it: the recent files, the
-- selecting of objects, and one Script Editor window ("revTestEditor"),
-- which gets a script a moment after it was asked for, as the IDE's does.
-- cHolds of the editor are the objects whose scripts it holds, cReloaded
-- those it was told to show again as they are now, cShows the
-- one it shows, cUnapplied those with changes not applied, cTyped those
-- whose changed script does not compile (which the editor's own list leaves
-- out), cText the text of the one it shows, and cWentTo where it was taken
-- to, which leaves the screen locked, as in the IDE's.
private command TestStartShowStandIn
   local tDefault
   create invisible stack "revTestEditor"
   TestSetScript the long id of stack "revTestEditor", "command revSEGetCurrentObject" & return & "return the cShows of me" & return & \
         "end revSEGetCurrentObject" & return & "command revSEGetModifiedObjects" & return & "return the cUnapplied of me" & return & \
         "end revSEGetModifiedObjects" & return & "command revSEGoExecutionPoint pObject, pLine, pHighlight" & return & \
         "set the cWentTo of me to pObject && pLine && pHighlight" & return & "lock screen" & return & "end revSEGoExecutionPoint" & return & \
         "function revSEGetScript" & return & "return the cText of me" & return & "end revSEGetScript" & return & \
         "command revSEReloadTargetObject pObject" & return & "set the cReloaded of me to the cReloaded of me & pObject & return" & return & \
         "end revSEReloadTargetObject"
   put the short name of the defaultStack into tDefault
   set the defaultStack to "revTestEditor"
   create group "Script Tabs"
   TestSetScript the long id of group "Script Tabs", "command listTabs" & return & "return the cHolds of stack `revTestEditor`" & return & "end listTabs"
   create group "Editor"
   TestSetScript the long id of group "Editor", "command getDirty pObject" & return & "if pObject is among the lines of the cTyped of stack `revTestEditor` then" & return & \
         "return true" & return & "end if" & return & "return empty" & return & "end getDirty"
   set the defaultStack to tDefault
   create invisible stack "xtaTestShowIDE"
   TestSetScript the long id of stack "xtaTestShowIDE", "local sRecent, sSelected, sNext" & return & \
         "function revListScriptEditors" & return & "return the long id of stack `revTestEditor`" & return & "end revListScriptEditors" & return & \
         "on revIDEAddRecentStack pFile" & return & "put pFile & return after sRecent" & return & "end revIDEAddRecentStack" & return & \
         "function xtaTestRecent" & return & "return sRecent" & return & "end xtaTestRecent" & return & \
         "on revIDESelectObjects pObjects" & return & "put pObjects & return after sSelected" & return & \
         "replace return with ` AND ` in pObjects" & return & "lock messages" & return & "try" & return & "do `select` && pObjects" & return & \
         "catch tError" & return & "end try" & return & "unlock messages" & return & "end revIDESelectObjects" & return & \
         "function xtaTestSelected" & return & "return sSelected" & return & "end xtaTestSelected" & return & \
         "function revScriptEditor pObject" & return & "if the long id of pObject is among the lines of the cHolds of stack `revTestEditor` then" & return & \
         "return `revTestEditor`" & return & "end if" & return & "return empty" & return & "end revScriptEditor" & return & \
         "on revIDEEditScriptOfObject pObject" & return & "put the long id of pObject into sNext" & return & \
         "send `xtaTestLoadScript` to me in 60 milliseconds" & return & "end revIDEEditScriptOfObject" & return & \
         "on xtaTestLoadScript" & return & "if sNext is not among the lines of the cHolds of stack `revTestEditor` then" & return & \
         "set the cHolds of stack `revTestEditor` to the cHolds of stack `revTestEditor` & sNext & return" & return & "end if" & return & \
         "set the cShows of stack `revTestEditor` to sNext" & return & "end xtaTestLoadScript"
   start using stack "xtaTestShowIDE"
end TestStartShowStandIn

-- Waits until the stand-in for the Script Editor shows pObject. It does so 60
-- milliseconds after the IDE was asked to, and later on a busy computer: a Mac
-- of the checks once took more than 200
private command TestWaitForShown pEditor, pObject
   local tEnd
   put the milliseconds + 5000 into tEnd
   repeat until the cShows of pEditor is pObject or the milliseconds > tEnd
      wait 10 milliseconds with messages
   end repeat
end TestWaitForShown

-- Whether the stack pName is in front. On a phone a stack comes to the front
-- as an event that waits its turn, and one of the app's own stack can come
-- first, at any time, and make that one the topStack: there it is enough
-- that the stack is open
private function TestIsInFront pName
   if the environment is "mobile" then
      return pName is among the lines of the openStacks
   end if
   return the short name of the topStack is pName
end TestIsInFront

-- What show_in_ide does with pWhat, "name=value" items separated by
-- semicolons (a list of ids with spaces)
private function TestShow pWhat, pDefault
   local tWhat, tItem, tValue
   set the itemDelimiter to ";"
   repeat for each item tItem in pWhat
      put char offset("=", tItem) + 1 to -1 of tItem into tValue
      if tItem begins with "select=" then
         replace space with return in tValue
      end if
      put tValue into tWhat[char 1 to offset("=", tItem) - 1 of tItem]
   end repeat
   return xtaShowInIDE(tWhat, pDefault)
end TestShow

-- A stack file opens in an editable window with messages locked: none of
-- its handlers runs, the IDE hears of it as of any stack that opens, and
-- nothing else is changed. Its file is asked about first, by the rule
-- there is, and nothing of it is loaded before the user said yes.
on TestAStackFileOpensWithMessagesLocked
   local tFolder, tFile, tPlan, tOpened, tStack, tBefore, tUser, tSize
   put TestShowFolder() into tFolder
   TestStartShowStandIn
   put TestStackWithMarks("xtaTestOpened") into tStack
   create invisible stack "xtaTestOpenedSub"
   set the mainStack of stack "xtaTestOpenedSub" to "xtaTestOpened"
   put TestFileOf(tStack, tFolder & "/xtaTestOpened.livecode") into tFile
   put TestUserStack() into tUser
   put TestStateNow() into tBefore

   put xtaOpenStackPlan(tFile, tUser) into tPlan
   TestDiagnostic tPlan["problem"]
   TestAssert "a stack file is to be asked about", tPlan["problem"] is empty and tPlan["ask"] is true and tPlan["file"] is tFile and tPlan["stack"] is empty
   put xtaOpenStackFile(tPlan, false) into tOpened
   TestDiagnostic tOpened["text"]
   TestAssert "and is not opened while the user has not said yes", tOpened["ok"] is false and tOpened["text"] contains "has not let the stack file"
   TestAssertSame "with nothing loaded or changed", TestStateNow(), tBefore

   xtaBuildAllowStackFile tFile
   put xtaOpenStackPlan(tFile, tUser) into tPlan
   TestAssert "after a yes it is not asked about again", tPlan["problem"] is empty and tPlan["ask"] is false
   xtaTestForget
   put xtaOpenStackFile(tPlan, false) into tOpened
   TestDiagnostic tOpened["text"]
   TestAssert "it opens", tOpened["ok"] is true and tOpened["opened"] is true and tOpened["loaded"] is true
   TestAssert "as a stack to be edited", there is a stack "xtaTestOpened" and the mode of stack "xtaTestOpened" is 1 and the visible of stack "xtaTestOpened"
   TestAssert "its long id is given", tOpened["stack"] is the long id of stack "xtaTestOpened"
   wait 150 milliseconds with messages
   TestAssert "none of its handlers ran" && gXtaTestMarks, gXtaTestMarks is empty
   TestAssert "the answer says so", tOpened["text"] contains "Messages were locked as it opened, so its opening handlers (preOpenStack, openStack, openCard) did not run." \
         and tOpened["text"] contains "Now that it is open, its other handlers can, as when the user opens it."
   -- (400 by 300, but on a phone, where a stack is as large as the screen)
   put the width of stack "xtaTestOpened" && "by" && the height of stack "xtaTestOpened" && "pixels" into tSize
   TestAssert "and what the stack is", tOpened["text"] begins with ("Opened the stack" && quote & "xtaTestOpened" & quote && "(" & tFile & ")") \
         and tOpened["text"] contains "2 cards" and tOpened["text"] contains tSize and tOpened["text"] contains ("Its substacks:" && quote & "xtaTestOpenedSub" & quote) \
         and tOpened["text"] contains "read_stack gives its outline"
   TestAssert "one line for the user", tOpened["summary"] is ("Opened the stack" && quote & "xtaTestOpened" & quote)
   TestAssert "messages are not left locked", the lockMessages is false
   TestAssert "and the defaultStack is the user's", the short name of the defaultStack is kUserStack
   TestAssert "the recent files have it", xtaTestRecent() is tFile & return
   TestDiagnostic xtaTestTold()
   TestAssert "the IDE hears of it by its card", xtaTestTold() contains ("ideOpenStack" && the long id of this card of stack "xtaTestOpened" & return)
   TestAssert "it is not marked as edited", xtaTestEdited() is empty

   -- Again: it is open already
   xtaTestForget
   put xtaOpenStackPlan(tFile, tUser) into tPlan
   TestAssert "a file that is open is the stack of it", tPlan["problem"] is empty and tPlan["ask"] is not true and tPlan["stack"] is tOpened["stack"] and tPlan["open"] is true
   put the openStacks into tBefore
   put xtaOpenStackFile(tPlan, false) into tOpened
   TestDiagnostic tOpened["text"]
   TestAssert "opened twice, it is said to be open already", tOpened["ok"] is true and tOpened["opened"] is not true and tOpened["loaded"] is not true \
         and tOpened["text"] contains "was open already" and tOpened["text"] contains "2 cards" and tOpened["summary"] contains "was open already"
   TestAssert "it is in front", TestIsInFront("xtaTestOpened")
   sort lines of tBefore
   get the openStacks
   sort lines of it
   TestAssertSame "there is one of it", it, tBefore
   wait 100 milliseconds with messages
   TestAssert "none of its handlers ran this time either" && gXtaTestMarks, gXtaTestMarks is empty
   put xtaOpenStackFile(xtaOpenStackPlan("xtaTestOpened", tUser), true) into tOpened
   TestAssert "nor when they are asked for: it does not open again", tOpened["ok"] is true and tOpened["text"] contains "none of its handlers ran" and gXtaTestMarks is empty

   xtaBuildTestOnlyStackFileRule empty
   lock messages
   delete stack "xtaTestOpened"
   unlock messages
   TestDeleteFolder tFolder
end TestAStackFileOpensWithMessagesLocked

-- A stack opens as an editable window whatever its style is: one whose
-- style is modal would hold the tool until the user closed it. Its style
-- stays what it is.
on TestAStackOfEveryStyleOpensToBeEdited
   local tFolder, tFile, tStyle, tStack, tOpened, tName
   put TestShowFolder() into tFolder
   repeat for each item tStyle in "modal,modeless,palette,topLevel"
      put "xtaTest" & tStyle into tName
      put TestStackWithMarks(tName) into tStack
      set the style of tStack to tStyle
      put TestFileOf(tStack, tFolder & slash & tName & ".livecode") into tFile
      xtaBuildAllowStackFile tFile
      put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), false) into tOpened
      TestDiagnostic tOpened["text"]
      TestAssert "a stack whose style is" && tStyle && "opens", tOpened["ok"] is true and there is a stack tName
      if there is a stack tName then
         TestAssert "to be edited", the mode of stack tName is 1
         TestAssert "and its style stays", the style of stack tName is tStyle
         -- Open already, it comes to the front as what it is now
         put xtaOpenStackFile(xtaOpenStackPlan(tName, empty), false) into tOpened
         TestAssert "in front again, it is still to be edited", tOpened["ok"] is true and the mode of stack tName is 1
      end if
      TestAssert "with none of its handlers run" && gXtaTestMarks, gXtaTestMarks is empty
   end repeat
   -- With its own handlers, too
   lock messages
   delete stack "xtaTestmodal"
   unlock messages
   put empty into gXtaTestMarks
   put xtaOpenStackFile(xtaOpenStackPlan(tFolder & "/xtaTestmodal.livecode", empty), true) into tOpened
   TestAssert "a modal stack whose handlers run opens to be edited too" && gXtaTestMarks, tOpened["ok"] is true and the mode of stack "xtaTestmodal" is 1 \
         and "openStack" is among the words of gXtaTestMarks
   xtaBuildTestOnlyStackFileRule empty
   lock messages
   repeat for each item tStyle in "modal,modeless,palette,topLevel"
      delete stack ("xtaTest" & tStyle)
   end repeat
   unlock messages
   TestDeleteFolder tFolder
end TestAStackOfEveryStyleOpensToBeEdited

-- With run_handlers the stack's own opening handlers run, as when the user
-- opens it, and what became of them is told: an error, an exit to top
-- (which would have ended the tool's call) and a stack that closes itself
on TestAStackFileOpensWithItsOwnHandlers
   local tFolder, tFile, tStack, tOpened, tMark, tMore, tCase, tName, tBefore
   put TestShowFolder() into tFolder
   put TestFileOf(TestStackWithMarks("xtaTestRuns"), tFolder & "/xtaTestRuns.livecode") into tFile
   xtaBuildAllowStackFile tFile
   put the short name of the defaultStack into tBefore
   put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), true) into tOpened
   TestDiagnostic tOpened["text"]
   TestDiagnostic gXtaTestMarks
   repeat for each item tMark in "preOpenStack,openStack,preOpenCard,openCard"
      TestAssert tMark && "ran", tMark is among the words of gXtaTestMarks
   end repeat
   TestAssert "the stack is open to be edited", tOpened["ok"] is true and the mode of stack "xtaTestRuns" is 1
   TestAssert "the answer says that they ran", tOpened["text"] contains "let its own handlers (preOpenStack, openStack, openCard) run as it opened"
   TestAssert "and so does the line for the user", tOpened["summary"] is ("Opened the stack" && quote & "xtaTestRuns" & quote && "with its own handlers")
   TestAssert "messages and the defaultStack are as they were", the lockMessages is false and the short name of the defaultStack is tBefore
   lock messages
   delete stack "xtaTestRuns"
   unlock messages

   repeat for each item tCase in "error,exit,close,default"
      put "xtaTestRuns" & tCase into tName
      put TestStackWithMarks(tName) into tStack
      switch tCase
         case "error"
            put "put 1 into tOne" & return & "throw `no database`" into tMore
            break
         case "exit"
            put "exit to top" into tMore
            break
         case "close"
            put "set the destroyStack of me to true" & return & "close me" into tMore
            break
         default
            put "set the defaultStack to `" & tName & "`" & return & "lock messages" into tMore
      end switch
      TestSetScript tStack, "on openStack" & return & tMore & return & "end openStack"
      put TestFileOf(tStack, tFolder & slash & tName & ".livecode") into tFile
      xtaBuildAllowStackFile tFile
      put empty into tOpened
      put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), true) into tOpened
      TestDiagnostic tCase & ":" && tOpened["text"]
      switch tCase
         case "error"
            TestAssert "an error in one is told, and the stack is open", tOpened["ok"] is true and tOpened["text"] contains "An error stopped them" \
                  and tOpened["text"] contains "no database" and the mode of stack tName is 1
            break
         case "exit"
            TestAssert "one that leaves every handler comes back here", tOpened["ok"] is true and tOpened["text"] contains "exit to top" and the mode of stack tName is 1
            break
         case "close"
            TestAssert "one that closes the stack is told of", tOpened["ok"] is false and tOpened["text"] contains "its own handlers closed it as it opened" \
                  and tName is not among the lines of the openStacks
            break
         default
            TestAssert "one that moves the defaultStack and locks messages leaves neither", tOpened["ok"] is true and the lockMessages is false \
                  and the short name of the defaultStack is tBefore
      end switch
      if there is a stack tName then
         lock messages
         delete stack tName
         unlock messages
      end if
   end repeat
   xtaBuildTestOnlyStackFileRule empty
   TestDeleteFolder tFolder
end TestAStackFileOpensWithItsOwnHandlers

-- What cannot be opened is told in words, and no dialog comes up: a file
-- that is no stack, a damaged one, one of a newer engine, a HyperCard
-- stack, one whose stack's name is taken in memory, one of the IDE's, a
-- folder, and no file at all. Nothing of it stays in memory, and nothing
-- else moves.
on TestAStackFileThatCannotOpenIsRefused
   local tFolder, tUser, tStack, tBefore, tPlan, tOpened, tCase, tFile, tName, tExpect
   put TestShowFolder() into tFolder
   get TestFileOf(TestStackWithMarks("xtaTestSame"), tFolder & "/other/xtaTestSame.livecode")
   get TestFileOf(TestStackWithMarks("xtaTestOfTheIDE"), tFolder & "/ide/xtaTestOfTheIDE.livecode")
   put TestStackWithMarks("xtaTestMarked") into tStack
   set the _ideoverride of tStack to true
   get TestFileOf(tStack, tFolder & "/marked.livecode")
   -- (the stack in memory of the name of one of the files)
   put TestStackIn("xtaTestSame", tFolder & "/mine") into tStack
   put "This is a letter." into url ("binfile:" & tFolder & "/letter.livecode")
   put empty into url ("binfile:" & tFolder & "/empty.livecode")
   put "REVO7000" & numToChar(0) & "nothing that an engine wrote" into url ("binfile:" & tFolder & "/damaged.livecode")
   put "REVO9999" & numToChar(0) & "nothing that this engine reads" into url ("binfile:" & tFolder & "/newer.livecode")
   put numToChar(0) & numToChar(0) & numToChar(8) & numToChar(0) & "STAK" & "and what HyperCard wrote" into url ("binfile:" & tFolder & "/hyper.stack")
   put TestUserStack() into tUser
   select button "Go" of card "Main" of tUser
   xtaBuildTestOnlyIDEFolders tFolder & "/ide"
   put TestStateNow() into tBefore
   TestDiagnostic tBefore

   repeat for each item tCase in "letter.livecode,empty.livecode,damaged.livecode,newer.livecode,hyper.stack,other/xtaTestSame.livecode,ide/xtaTestOfTheIDE.livecode,marked.livecode,other,missing.livecode"
      put tFolder & slash & tCase into tFile
      switch tCase
         case "letter.livecode"
         case "empty.livecode"
            put "is not a stack file" into tExpect
            break
         case "damaged.livecode"
            put "is damaged" into tExpect
            break
         case "newer.livecode"
            put "saved by a newer version" into tExpect
            break
         case "hyper.stack"
            put "is a HyperCard stack, which is imported, not opened" into tExpect
            break
         case "other/xtaTestSame.livecode"
            put "another stack of that name is in memory already (its file is" && tFolder & "/mine/xtaTestSame.livecode" into tExpect
            break
         case "ide/xtaTestOfTheIDE.livecode"
            put "is one of the IDE's" into tExpect
            break
         case "marked.livecode"
            put "is one of the IDE's" into tExpect
            break
         case "other"
            put "is a folder, not a stack file" into tExpect
            break
         default
            put "There is no file" into tExpect
      end switch
      xtaBuildAllowStackFile tFile
      repeat for each item tName in "false,true"
         put xtaOpenStackPlan(tFile, tUser) into tPlan
         put xtaOpenStackFile(tPlan, tName) into tOpened
         TestDiagnostic tOpened["text"]
         TestAssert tCase && "is refused in words", tOpened["ok"] is false and tOpened["text"] begins with "Nothing was opened:" and tOpened["text"] contains tExpect
         TestAssert "with a line for the user", tOpened["summary"] is "Could not open the stack"
         TestAssertSame tCase && "leaves everything as it was", TestStateNow(), tBefore
         TestAssert "and none of its handlers ran" && gXtaTestMarks, gXtaTestMarks is empty
         TestAssert "a HyperCard stack is known as one", (tOpened["kind"] is "hypercard") is (tCase is "hyper.stack")
      end repeat
   end repeat
   put xtaOpenStackPlan(tFolder & "/ide/xtaTestOfTheIDE.livecode", tUser) into tPlan
   TestAssert "one of the IDE's is not asked about", tPlan["problem"] contains "is one of the IDE's" and tPlan["ask"] is not true
   put xtaOpenStackPlan(tFolder & "/missing.livecode", tUser) into tPlan
   TestAssert "nor is a file that is not there", tPlan["problem"] contains "There is no file" and tPlan["ask"] is not true
   put xtaOpenStackPlan("xtaTestNoSuchStack", tUser) into tPlan
   TestDiagnostic tPlan["problem"]
   TestAssert "a name that is no stack's says to give the path", tPlan["problem"] contains "Give the full path"
   put xtaOpenStackPlan("  ", tUser) into tPlan
   TestAssert "and so does no name", tPlan["problem"] contains "Give the full path"
   put xtaOpenStackPlan("revTestSomething", tUser) into tPlan
   TestAssertSame "none of the questions changed anything", TestStateNow(), tBefore

   xtaBuildTestOnlyIDEFolders empty
   xtaBuildTestOnlyStackFileRule empty
   TestDeleteFolder tFolder
end TestAStackFileThatCannotOpenIsRefused

-- A stack in memory without a window (one that a tool read, or that is
-- being used as a library) opens by its name, a substack by its name with
-- its main stack's; what keeps the user from seeing it is said
on TestAStackInMemoryWithNoWindowOpens
   local tStack, tSub, tOpened, tPlan, tFolder, tFile, tUser
   put TestShowFolder() into tFolder
   put TestStackWithMarks("xtaTestQuiet") into tStack
   create invisible stack "xtaTestQuietSub"
   set the mainStack of stack "xtaTestQuietSub" to "xtaTestQuiet"
   set the cantModify of stack "xtaTestQuietSub" of tStack to true
   put TestFileOf(tStack, tFolder & "/xtaTestQuiet.livecode") into tFile
   put TestUserStack() into tUser
   lock messages
   put the long id of stack tFile into tStack
   unlock messages
   TestAssert "it is in memory with no window", the mode of tStack is 0
   put xtaOpenStackPlan("xtaTestQuiet", tUser) into tPlan
   TestAssert "a stack in memory is not asked about", tPlan["problem"] is empty and tPlan["ask"] is not true and tPlan["stack"] is tStack and tPlan["open"] is false
   put xtaOpenStackFile(tPlan, false) into tOpened
   TestDiagnostic tOpened["text"]
   TestAssert "it opens", tOpened["ok"] is true and tOpened["opened"] is true and tOpened["loaded"] is not true and the mode of tStack is 1
   TestAssert "with none of its handlers run" && gXtaTestMarks, gXtaTestMarks is empty

   put "stack" && quote & "xtaTestQuietSub" & quote && "of" && tStack into tSub
   put xtaOpenStackFile(xtaOpenStackPlan(quote & "xtaTestQuietSub" & quote && "of stack" && quote & "xtaTestQuiet" & quote, tUser), false) into tOpened
   TestDiagnostic tOpened["text"]
   TestAssert "a substack opens by its name and its main stack's", tOpened["ok"] is true and the mode of tSub is not 0 and tOpened["stack"] is the long id of tSub
   TestAssert "and is said to be one", tOpened["text"] contains ("a substack of" && quote & "xtaTestQuiet" & quote)
   TestAssert "one whose window is hidden says so", tOpened["text"] contains "Its window is hidden (its visible is false)"
   TestAssert "and so does one that cannot be edited", tOpened["text"] contains "Its cantModify is true"
   lock messages
   delete tStack
   unlock messages
   TestDeleteFolder tFolder
end TestAStackInMemoryWithNoWindowOpens

-- A substack with the name of another stack in memory: the IDE warns the
-- user in a dialog when such a stack opens with messages on. It opens with
-- messages locked, and the answer says which name; with its own handlers
-- it does not open.
on TestAStackWithANameInUseOpensQuietly
   local tFolder, tStack, tFile, tOpened, tOther, tBefore
   put TestShowFolder() into tFolder
   put TestStackWithMarks("xtaTestNameMain") into tStack
   create invisible stack "xtaTestNameShared"
   set the mainStack of stack "xtaTestNameShared" to "xtaTestNameMain"
   put TestFileOf(tStack, tFolder & "/xtaTestNameMain.livecode") into tFile
   put TestNewStack("xtaTestNameShared") into tOther
   xtaBuildAllowStackFile tFile
   put TestStateNow() into tBefore
   put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), true) into tOpened
   TestDiagnostic tOpened["text"]
   TestAssert "not with its own handlers, which the IDE's warning comes with", tOpened["ok"] is false and tOpened["text"] contains (quote & "xtaTestNameShared" & quote) \
         and tOpened["text"] contains "Open it without run_handlers"
   TestAssertSame "and nothing is loaded or changed", TestStateNow(), tBefore
   TestAssert "nor did a handler run" && gXtaTestMarks, gXtaTestMarks is empty
   put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), false) into tOpened
   TestDiagnostic tOpened["text"]
   TestAssert "with messages locked it opens", tOpened["ok"] is true and the mode of stack "xtaTestNameMain" is 1
   TestAssert "and the answer names what is there twice", tOpened["text"] contains ("Another stack in memory has this name too:" && quote & "xtaTestNameShared" & quote)
   xtaBuildTestOnlyStackFileRule empty
   lock messages
   delete stack "xtaTestNameMain"
   delete tOther
   unlock messages
   TestDeleteFolder tFolder
end TestAStackWithANameInUseOpensQuietly

-- show_in_ide goes to a card of a stack with messages locked, so that none
-- of the stack's handlers runs, and brings its window to the front as what
-- it is. Nothing else is changed.
on TestShowGoesToACard
   local tStack, tUser, tMain, tOther, tShown, tMark
   put TestUserStack() into tUser
   put TestStackWithMarks("xtaTestShown") into tStack
   put the short id of card "Main" of tStack into tMain
   put the short id of card "Other" of tStack into tOther
   toplevel tUser
   put empty into gXtaTestMarks
   put TestShow("stack=xtaTestShown;card=" & tOther, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "it is shown", tShown["ok"] is true and the short id of this card of tStack is tOther
   TestAssert "in front", TestIsInFront("xtaTestShown")
   wait 100 milliseconds with messages
   repeat for each item tMark in "openCard,preOpenCard,closeCard,openStack,preOpenStack"
      TestAssert tMark && "did not run", tMark is not among the words of gXtaTestMarks
   end repeat
   TestAssert "the answer says what is shown", tShown["text"] contains ("The stack" && quote & "xtaTestShown" & quote && "is in front now, on the card" && quote & "Other" & quote && "(id" && tOther & ")")
   TestAssert "and that no handler ran", tShown["text"] contains "with messages locked, so none of its own handlers"
   TestAssert "one line for the user", tShown["summary"] is ("Showed the card" && quote & "Other" & quote && "of the stack" && quote & "xtaTestShown" & quote)
   TestAssert "messages and the defaultStack are as they were", the lockMessages is false and the short name of the defaultStack is not "xtaTestShown"

   -- The one the user works on, when none is named
   put TestShow("card=" & the short id of card "Other" of tUser, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "with no name it is the user's own stack", tShown["ok"] is true and the short name of this card of tUser is "Other" and TestIsInFront(kUserStack)
   put TestShow("stack=xtaTestShown", tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "a stack alone comes to the front on the card it is on", tShown["ok"] is true and the short id of this card of tStack is tOther \
         and TestIsInFront("xtaTestShown") and tShown["summary"] is ("Showed the stack" && quote & "xtaTestShown" & quote)
   TestAssert "and nothing is said of handlers", not (tShown["text"] contains "messages locked")
   put TestShow("", empty) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "with none open and none named, it says so", tShown["ok"] is false and tShown["text"] contains "no stack of their own open"

   -- A palette stays a palette
   lock messages
   palette tStack
   unlock messages
   TestAssert "(the stack is a palette now)", the mode of tStack is 4
   put TestShow("stack=xtaTestShown;card=" & tMain, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "a card of a palette is shown in the palette", tShown["ok"] is true and the mode of tStack is 4 and the short id of this card of tStack is tMain
   -- and a stack whose style is another's is not made one
   lock messages
   toplevel tStack
   set the style of tStack to "palette"
   toplevel tStack
   unlock messages
   put TestShow("stack=xtaTestShown;card=" & tOther, tUser) into tShown
   TestAssert "one opened to be edited stays that, whatever its style is", tShown["ok"] is true and the mode of tStack is 1 and the short id of this card of tStack is tOther
   lock messages
   delete tStack
   unlock messages
end TestShowGoesToACard

-- Each id is checked before anything moves: 0 (which the engine takes for
-- the card that is shown), text, an id of another stack or of the wrong
-- kind, and controls that are on two cards. A stack that is not open, or
-- not in memory, is not opened.
on TestShowMovesNothingWhenSomethingIsWrong
   local tFolder, tFile, tStack, tUser, tMain, tOther, tGo, tNotes, tFar, tCase, tShown, tBefore, tExpect, tRef, tClosed
   put TestShowFolder() into tFolder
   TestStartShowStandIn
   put TestFileOf(TestStackWithMarks("xtaTestAway"), tFolder & "/xtaTestAway.livecode") into tFile
   put TestStackWithMarks("xtaTestShown") into tStack
   put the short id of card "Main" of tStack into tMain
   put the short id of card "Other" of tStack into tOther
   put the short id of button "Go" of card "Main" of tStack into tGo
   put the short id of field "Notes" of card "Main" of tStack into tNotes
   put the short id of button "Far" of card "Other" of tStack into tFar
   put TestStackWithMarks("xtaTestClosed") into tClosed
   lock messages
   close stack "xtaTestClosed"
   unlock messages
   put TestUserStack() into tUser
   select button "Go" of card "Main" of tUser
   xtaBuildAllowStackFile tFile
   put empty into gXtaTestMarks
   put TestStateNow() into tBefore
   TestDiagnostic tBefore
   repeat for each line tCase in \
         ("card=0" & tab & "whole number from 1") & return & \
         ("card=-1" & tab & "whole number from 1") & return & \
         ("card=1.5" & tab & "whole number from 1") & return & \
         ("card=Other" & tab & "whole number from 1") & return & \
         ("card=999999" & tab & "has no card with the id 999999") & return & \
         ("card=" & tGo & tab & "is a control's, not a card's") & return & \
         ("select=0" & tab & "whole number from 1") & return & \
         ("select=" & tGo && "0" & tab & "whole number from 1") & return & \
         ("select=" & tGo && "999999" & tab & "has no control with the id 999999") & return & \
         ("select=" & tOther & tab & "is a card's, and select takes the ids of controls") & return & \
         ("select=" & tGo && tFar & tab & "What is selected at once is on one card") & return & \
         ("card=" & tOther & ";select=" & tGo & tab & "What is selected at once is on one card") & return & \
         ("card=" & tOther & ";select=0" & tab & "whole number from 1") & return & \
         ("card=" & tOther & ";script_of=0" & tab & "whole number from 1") & return & \
         ("card=" & tOther & ";script_of=999999" & tab & "has no card or control with the id 999999") & return & \
         ("card=" & tOther & ";script_of=" & tGo & ";line=0" & tab & "A line is a whole number from 1") & return & \
         ("card=" & tOther & ";script_of=" & tGo & ";line=2.5" & tab & "A line is a whole number from 1") & return & \
         ("card=" & tOther & ";script_of=" & tGo & ";line=8" & tab & "ends at line 7, so it has no line 8") & return & \
         ("card=" & tOther & ";script_of=" & tGo & ";handler=mouseDown" & tab & "has no handler") & return & \
         ("card=" & tOther & ";script_of=" & tGo & ";handler=mouseUp;line=1" & tab & "not both") & return & \
         ("card=" & tOther & ";line=1" & tab & "say whose with script_of")
      put item 1 of tCase into tExpect
      set the itemDelimiter to tab
      put TestShow("stack=xtaTestShown;" & item 1 of tCase, tUser) into tShown
      put item 2 of tCase into tExpect
      TestDiagnostic item 1 of tCase & ":" && tShown["text"]
      TestAssert item 1 of tCase && "is refused", tShown["ok"] is false and tShown["text"] begins with "Nothing was shown:" and tShown["text"] contains tExpect
      TestAssertSame "and moves nothing", TestStateNow(), tBefore
   end repeat
   TestAssert "a handler that is not there is answered with those that are", TestShowText("stack=xtaTestShown;script_of=" & tGo & ";handler=nothing", tUser) contains "It has mouseUp, xtaTestSecond."
   TestAssert "no script was opened", the cHolds of stack "revTestEditor" is empty

   -- The stacks that it does not open
   put TestShow("stack=" & tFile, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "a stack file is left to open_stack", tShown["ok"] is false and tShown["text"] contains "show_in_ide opens no file. open_stack does."
   put TestShow("stack=xtaTestClosed", tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "and so is a stack in memory with no window", tShown["ok"] is false and tShown["text"] contains "open_stack, given its name, opens one"
   put TestShow("stack=xtaTestNoSuchStack", tUser) into tShown
   TestAssert "a stack that is not there is not looked for in files", tShown["ok"] is false and tShown["text"] contains "There is no stack named"
   put TestShow("stack=" & kBuild, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "one of the IDE's is not shown", tShown["ok"] is false and tShown["text"] contains "one of the IDE's"
   TestAssertSame "nothing of these moved anything either", TestStateNow(), tBefore
   set the visible of tStack to false
   put TestShow("stack=xtaTestShown;card=" & tOther, tUser) into tShown
   TestAssert "a hidden stack stays hidden, and that is said", tShown["ok"] is false and tShown["text"] contains "is hidden" and the short id of this card of tStack is tMain
   wait 100 milliseconds with messages
   put empty into tExpect
   repeat for each item tRef in "openCard,preOpenCard,closeCard,openStack,preOpenStack"
      if tRef is among the words of gXtaTestMarks then
         put tRef & space after tExpect
      end if
   end repeat
   TestAssert "and no handler ran" && tExpect, tExpect is empty
   xtaBuildTestOnlyStackFileRule empty
   lock messages
   delete tStack
   delete tClosed
   unlock messages
   TestDeleteFolder tFolder
end TestShowMovesNothingWhenSomethingIsWrong

private function TestShowText pWhat, pDefault
   local tShown
   put TestShow(pWhat, pDefault) into tShown
   return tShown["text"]
end TestShowText

-- Controls are selected as the IDE does it, on the card they are on, and
-- it is said when they cannot be: a stack that is set not to be changed,
-- a palette
on TestShowSelectsControls
   local tStack, tUser, tMain, tOther, tGo, tNotes, tFar, tShown, tIDs
   put TestUserStack() into tUser
   put TestStackWithMarks("xtaTestShown") into tStack
   put the long id of card "Main" of tStack into tMain
   put the long id of card "Other" of tStack into tOther
   put the short id of button "Go" of tMain into tGo
   put the short id of field "Notes" of tMain into tNotes
   put the short id of button "Far" of tOther into tFar
   toplevel tUser
   put empty into gXtaTestMarks

   -- Without the IDE
   put TestShow("stack=xtaTestShown;select=" & tGo && tNotes, tUser) into tShown
   TestDiagnostic tShown["text"]
   put the selectedObjects into tIDs
   TestAssert "two controls of the card that is shown", tShown["ok"] is true \
         and tIDs is (the long id of button "Go" of tMain & return & the long id of field "Notes" of tMain)
   put empty into tIDs
   TestAssert "the answer names them, and says that no Inspector follows", tShown["text"] contains ("the button" && quote & "Go" & quote && "(id" && tGo & "), the field" && quote & "Notes" & quote) \
         and tShown["text"] contains "There is no IDE here"
   TestAssert "one line for the user", tShown["summary"] is ("Selected 2 controls on the card" && quote & "Main" & quote && "of the stack" && quote & "xtaTestShown" & quote)

   TestStartShowStandIn
   put TestShow("stack=xtaTestShown;select=" & tFar, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "one on another card: that card is shown", tShown["ok"] is true and the short name of this card of tStack is "Other" \
         and the selectedObjects is the long id of button "Far" of tOther
   TestAssert "the IDE selected it", xtaTestSelected() is (the long id of button "Far" of tOther & return)
   TestAssert "the answer says that the card was gone to", tShown["text"] contains "It went to that card with messages locked" and not (tShown["text"] contains "There is no IDE")
   TestAssert "one, for the user", tShown["summary"] is ("Selected 1 control on the card" && quote & "Other" & quote && "of the stack" && quote & "xtaTestShown" & quote)
   put TestShow("stack=xtaTestShown;card=" & the short id of tMain & ";select=" & tNotes && tNotes, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "a card and a control on it, named twice", tShown["ok"] is true and the selectedObjects is the long id of field "Notes" of tMain
   wait 100 milliseconds with messages
   TestAssert "no card handler ran" && gXtaTestMarks, "openCard" is not among the words of gXtaTestMarks and "closeCard" is not among the words of gXtaTestMarks

   -- One in a group is on the group's card
   put empty into tShown
   put TestShow("card=" & the short id of card "Main" of tUser & ";select=" & the short id of button "Inner" of card "Main" of tUser, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "a control in a group is selected, or it is said that it was not", tShown["ok"] is (the selected of button "Inner" of card "Main" of tUser)

   -- A stack that is set not to be changed, and a palette
   set the cantModify of tStack to true
   put TestShow("stack=xtaTestShown;select=" & tFar, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "nothing is selected where nothing can be edited", tShown["ok"] is false and tShown["text"] contains "cantModify" and the short name of this card of tStack is "Main"
   put TestShow("stack=xtaTestShown;card=" & the short id of tOther, tUser) into tShown
   TestAssert "a card of it can be shown", tShown["ok"] is true and the short name of this card of tStack is "Other"
   set the cantModify of tStack to false
   lock messages
   palette tStack
   unlock messages
   put TestShow("stack=xtaTestShown;select=" & tFar, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "nor in a palette", tShown["ok"] is false and tShown["text"] contains "palette"
   lock messages
   toplevel tStack
   set the defaultStack to "xtaTestShown"
   repeat 101 times
      create button in tOther
      put the short id of it & space after tIDs
   end repeat
   set the defaultStack to kUserStack
   unlock messages
   put TestShow("stack=xtaTestShown;select=" & tIDs, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "not more than a hundred at once", tShown["ok"] is false and tShown["text"] contains "At most 100"
   lock messages
   delete tStack
   unlock messages
end TestShowSelectsControls

-- A script opens in the Script Editor, at a line or a handler, and what the
-- user has not applied there stays. Without a Script Editor, or with the
-- user's own editor outside the IDE, it says so.
on TestShowOpensAScript
   local tStack, tUser, tGo, tShown, tObject, tText, tEditor
   put TestUserStack() into tUser
   put TestStackWithMarks("xtaTestShown") into tStack
   put the long id of button "Go" of card "Main" of tStack into tObject
   put the short id of tObject into tGo
   put TestShow("stack=xtaTestShown;script_of=" & tGo, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "with no IDE there is none to open it in", tShown["ok"] is false and tShown["text"] contains "There is no Script Editor here"

   TestStartShowStandIn
   put the long id of stack "revTestEditor" into tEditor
   put the topStack into tText
   put TestShow("stack=xtaTestShown;script_of=" & tGo, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "the Script Editor shows it", tShown["ok"] is true and the cShows of tEditor is tObject and the cWentTo of tEditor is empty
   TestAssert "the answer says whose script it is", tShown["text"] is ("The Script Editor shows the script of the button" && quote & "Go" & quote && "(id" && tGo & ").")
   TestAssert "one line for the user", tShown["summary"] is ("Showed the script of the button" && quote & "Go" & quote && "of the stack" && quote & "xtaTestShown" & quote)
   -- (on a phone another can come to the front by itself: TestIsInFront)
   if the environment is not "mobile" then
      TestAssertSame "the stack's window is left where it is", the topStack, tText
   end if
   put TestShow("stack=xtaTestShown;script_of=" & tGo & ";line=7", tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "at a line", tShown["ok"] is true and the cWentTo of tEditor is (tObject && "7 true") and tShown["text"] contains "at line 7"
   -- (the assistant's handler goes on for as long as the question does, and
   -- no window would be drawn until then)
   TestAssert "the screen is not left locked, as the Script Editor leaves it", the lockScreen is false
   lock screen
   put TestShow("stack=xtaTestShown;script_of=" & tGo & ";line=7", tUser) into tShown
   TestAssert "one who had it locked still has", the lockScreen is true
   repeat while the lockScreen
      unlock screen
   end repeat
   put TestShow("stack=xtaTestShown;script_of=" & tGo & ";handler=xtaTestSecond", tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "at a handler, a private one too", tShown["ok"] is true and the cWentTo of tEditor is (tObject && "5 true") and tShown["text"] contains "at its handler xtaTestSecond (line 5)"
   put TestShow("stack=xtaTestShown;script_of=" & tGo & ";handler=on MOUSEUP", tUser) into tShown
   TestAssert "named as in a script, in any case", tShown["ok"] is true and the cWentTo of tEditor is (tObject && "1 true")
   put TestShow("stack=xtaTestShown;script_of=stack;line=1", tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "the stack's own script", tShown["ok"] is true and the cShows of tEditor is tStack and tShown["summary"] is ("Showed the script of the stack" && quote & "xtaTestShown" & quote)
   put TestShow("stack=xtaTestShown;card=" & the short id of card "Other" of tStack & ";script_of=" & the short id of card "Other" of tStack, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "a card and its script", tShown["ok"] is true and the short name of this card of tStack is "Other" and the cShows of tEditor is the long id of card "Other" of tStack \
         and tShown["text"] contains "is in front now" and tShown["text"] contains "The Script Editor shows the script of the card"

   -- What the user has not applied: it stays, the handler is looked up in
   -- it, and the answer says so
   put TestShow("stack=xtaTestShown;script_of=" & tGo & ";handler=mouseUp", tUser) into tShown
   TestAssert "of a script that is as it was applied, nothing is said", tShown["ok"] is true and not (tShown["text"] contains "not applied")
   set the cUnapplied of tEditor to tObject
   set the cText of tEditor to "-- a new line" & return & return & the script of tObject
   put the cText of tEditor into tText
   put TestShow("stack=xtaTestShown;script_of=" & tGo & ";handler=mouseUp", tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "a handler is found where the user has it now", tShown["ok"] is true and the cWentTo of tEditor is (tObject && "3 true")
   TestAssert "and it is said that they have not applied it", tShown["text"] contains "changes that the user has not applied"
   TestAssertSame "which stay as they are", the cText of tEditor, tText
   -- (in the middle of a word it does not compile)
   set the cUnapplied of tEditor to empty
   set the cTyped of tEditor to tObject
   set the cText of tEditor to "on mouseU" & return & return & return & the script of tObject
   put the cText of tEditor into tText
   put TestShow("stack=xtaTestShown;script_of=" & tGo & ";handler=mouseUp", tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "the same of a script that does not compile as the user has it", tShown["ok"] is true and the cWentTo of tEditor is (tObject && "4 true") \
         and tShown["text"] contains "changes that the user has not applied"
   TestAssertSame "which stays as it is too", the cText of tEditor, tText
   set the cTyped of tEditor to empty

   -- A script that does not compile is looked through as text
   lock messages
   set the script of tObject to "on mouseDown" & return & "  if then" & return & "end mouseDown" & return & "on mouseUp" & return & "end mouseUp"
   unlock messages
   put TestShow("stack=xtaTestShown;script_of=" & tGo & ";handler=mouseUp", tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "a handler of a script that does not compile", tShown["ok"] is true and the cWentTo of tEditor is (tObject && "4 true")

   -- The user's own editor outside the IDE is left to them
   create invisible stack "revPreferences"
   set the cExternalScriptEditor of stack "revPreferences" to true
   set the cShows of tEditor to empty
   put TestShow("stack=xtaTestShown;script_of=" & tGo, tUser) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "a script is not given to an editor outside the IDE", tShown["ok"] is false and tShown["text"] contains "an editor outside it" and the cShows of tEditor is empty
   lock messages
   delete stack "revPreferences"
   delete tStack
   unlock messages
end TestShowOpensAScript

-- An open Script Editor showed the scripts as they were before a batch, an
-- Undo or a run, and asked what to do about it when its window came to the
-- front. It is told now which of them to show again.
on TestTheScriptEditorIsToldOfNewScripts
   local tStack, tOther, tGo, tNotes, tPlan, tDone, tHeld
   TestStartShowStandIn
   put TestUserStack() into tStack
   put TestNewStack("xtaTestOther") into tOther
   put the id of button "Go" of card "Main" of tStack into tGo
   put the id of field "Notes" of card "Main" of tStack into tNotes
   -- (as the editor names the objects it holds)
   put "control id" && tGo && "of stack" && quote & kUserStack & quote into tHeld[1]
   put "control id" && tNotes && "of stack" && quote & kUserStack & quote into tHeld[2]
   put "card id" && the id of card 1 of tOther && "of stack" && quote & "xtaTestOther" & quote into tHeld[3]
   put "control id 99999 of stack" && quote & kUserStack & quote into tHeld[4]
   set the cHolds of stack "revTestEditor" to tHeld[1] & return & tHeld[2] & return & tHeld[3] & return & tHeld[4]

   put TestPlan("{`changes`:[{`action`:`set`,`object`:" & tGo & ",`script`:`on mouseUp\n  answer \`hi\`\nend mouseUp`}]}", tStack) into tPlan
   TestDiagnostic tPlan["problems"]
   put xtaBuildApply(tPlan) into tDone
   TestAssert "the batch is applied", tDone["ok"] is true
   TestAssertSame "the editor is told of the scripts it holds of that stack", the cReloaded of stack "revTestEditor", tHeld[1] & return & tHeld[2] & return

   set the cReloaded of stack "revTestEditor" to empty
   put xtaBuildUndo(tDone["entry"]) into tDone
   TestAssert "the batch is undone", tDone["ok"] is true
   TestAssertSame "it is told of an Undo", the cReloaded of stack "revTestEditor", tHeld[1] & return & tHeld[2] & return

   set the cReloaded of stack "revTestEditor" to empty
   put xtaRunCode(TestRunPlan("{`code`:`set the script of button \`Go\` to \`-- by a run\``,`where`:`stack`}", tStack)) into tDone
   TestAssert "the run set the script", the script of button "Go" of card "Main" of tStack begins with "-- by a run"
   TestAssertSame "and of a run", the cReloaded of stack "revTestEditor", tHeld[1] & return & tHeld[2] & return

   -- The editor keeps on the object where the user was in its script: Undo
   -- does not take that for a change of theirs. (Another custom property of
   -- the same set is one.)
   set the script of button "Go" of card "Main" of tStack to "on mouseUp" & return & "end mouseUp"
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & tGo & ",`script`:`on mouseUp\n  beep\nend mouseUp`}]}", tStack)) into tDone
   set the cREVGeneral["scripteditorvscroll"] of button "Go" of card "Main" of tStack to 0
   set the cREVGeneral["scripteditorselection"] of button "Go" of card "Main" of tStack to 14
   put xtaBuildUndo(tDone["entry"]) into tPlan
   TestAssert "looking at a script is no change of it", tPlan["ok"] is true and tPlan["changed"] is empty
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & tGo & ",`script`:`on mouseUp\n  beep\nend mouseUp`}]}", tStack)) into tDone
   set the cREVGeneral["mine"] of button "Go" of card "Main" of tStack to 14
   put xtaBuildUndo(tDone["entry"]) into tPlan
   TestAssert "another property is", tPlan["ok"] is false and tPlan["changed"] is not empty
   put xtaBuildUndo(tDone["entry"], true) into tPlan

   -- An editor that knows nothing of this (another IDE's) is no trouble
   set the script of stack "revTestEditor" to empty
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & tGo & ",`script`:`on mouseUp\nend mouseUp`}]}", tStack)) into tDone
   TestDiagnostic tDone["error"]
   TestAssert "an editor without the message is no trouble", tDone["ok"] is true
end TestTheScriptEditorIsToldOfNewScripts

-- A script-only stack has no window: opened, its script opens in the Script
-- Editor, as with File > Open Stack; and it has no card to show
on TestAScriptOnlyStackShowsItsScript
   local tFolder, tFile, tOpened, tShown, tEditor
   put TestShowFolder() into tFolder
   create folder tFolder
   put tFolder & "/xtaTestScript.livecodescript" into tFile
   put "script" && quote & "xtaTestScript" & quote & return & "on xtaTestLine" & return & "end xtaTestLine" & return into url ("file:" & tFile)
   TestStartShowStandIn
   put the long id of stack "revTestEditor" into tEditor
   xtaBuildAllowStackFile tFile
   put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), false) into tOpened
   TestDiagnostic tOpened["text"]
   TestAssert "it opens, and is said to be one", tOpened["ok"] is true and tOpened["text"] contains "It is a script-only stack" and not (tOpened["text"] contains "Its window is hidden")
   TestWaitForShown tEditor, the long id of stack "xtaTestScript"
   TestAssert "its script is in the Script Editor", the cShows of tEditor is the long id of stack "xtaTestScript" and tOpened["text"] contains "The IDE opens its script in the Script Editor."
   put TestShow("stack=xtaTestScript;handler=xtaTestLine", empty) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "shown, it is its script", tShown["ok"] is true and the cWentTo of tEditor is (the long id of stack "xtaTestScript" && "1 true")
   put TestShow("stack=xtaTestScript;card=1002", empty) into tShown
   TestAssert "it has no card to show", tShown["ok"] is false and tShown["text"] contains "is script-only"
   set the cShows of tEditor to empty
   put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), false) into tOpened
   TestDiagnostic tOpened["text"]
   TestWaitForShown tEditor, the long id of stack "xtaTestScript"
   TestAssert "opened again, its script comes back", tOpened["ok"] is true and tOpened["text"] contains "was open already" and the cShows of tEditor is the long id of stack "xtaTestScript"
   xtaBuildTestOnlyStackFileRule empty
   lock messages
   delete stack "xtaTestScript"
   unlock messages
   TestDeleteFolder tFolder
end TestAScriptOnlyStackShowsItsScript

-- What close_stack asks before it closes a stack that open_stack opened:
-- the same digest means that nothing in it was changed since, whatever its
-- window or its scrolling did; and whether the Script Editor holds changes
-- to a script of it
on TestAStacksPrintTellsWhetherItWasChanged
   local tStack, tSub, tPrint, tCase, tCard, tEditor, tSure
   put TestStackWithMarks("xtaTestPrint") into tStack
   create invisible stack "xtaTestPrintSub"
   set the mainStack of stack "xtaTestPrintSub" to "xtaTestPrint"
   put the long id of stack "xtaTestPrintSub" of tStack into tSub
   create field "Deep" in card 1 of tSub
   put the long id of card "Other" of tStack into tCard
   put xtaStackPrint(tStack) into tPrint
   TestAssert "a stack has a print", tPrint is not empty and xtaStackPrint(tStack) is tPrint and xtaStackPrint(tSub) is tPrint
   lock messages
   set the loc of tStack to "500,400"
   go tCard
   unlock messages
   TestAssertSame "its window moved and another card shown leave it", xtaStackPrint(tStack), tPrint
   repeat for each item tCase in "text,script,custom,sub"
      switch tCase
         case "text"
            set the text of field "Notes" of card "Main" of tStack to "typed"
            break
         case "script"
            set the script of button "Far" of tCard to "on mouseUp" & return & "end mouseUp"
            break
         case "custom"
            set the cKept of tStack to 1
            break
         case "sub"
            set the text of field "Deep" of card 1 of tSub to "typed"
      end switch
      TestAssert "a change shows:" && tCase, xtaStackPrint(tStack) is not empty and xtaStackPrint(tStack) is not tPrint
      put xtaStackPrint(tStack) into tPrint
   end repeat
   lock messages
   repeat 201 times
      create button in tCard
   end repeat
   unlock messages
   TestAssert "one too large to read quickly has none", xtaStackPrint(tStack) is empty

   TestAssert "where there is no IDE to ask, scripts may hold changes", xtaHasUnappliedScripts(tStack) is true
   TestStartShowStandIn
   put the long id of stack "revTestEditor" into tEditor
   TestAssert "none is changed in the Script Editor", xtaHasUnappliedScripts(tStack) is false
   set the cUnapplied of tEditor to the long id of field "Deep" of card 1 of tSub
   TestAssert "a script of its substack is", xtaHasUnappliedScripts(tStack) is true
   set the cUnapplied of tEditor to the long id of stack "xtaTestIDE"
   TestAssert "one of another stack is not its own", xtaHasUnappliedScripts(tStack) is false
   -- One that does not compile as the user has it, named as the editor
   -- names it
   put "control id" && the short id of field "Deep" of card 1 of tSub && "of stack" && quote & "xtaTestPrintSub" & quote into tCase
   set the cHolds of tEditor to the long id of stack "xtaTestIDE" & return & tCase
   TestAssert "nor is one that the editor only holds", xtaHasUnappliedScripts(tStack) is false
   set the cTyped of tEditor to the long id of stack "xtaTestIDE"
   TestAssert "nor is one of another stack that is being written", xtaHasUnappliedScripts(tStack) is false
   set the cTyped of tEditor to tCase
   TestAssert "one of its own that is being written is", xtaHasUnappliedScripts(tStack) is true
   TestAssertSame "and it is named", xtaUnappliedScripts(tStack, tSure), the long id of field "Deep" of card 1 of tSub
   TestAssert "with no others", tSure is true
   set the cTyped of tEditor to empty
   create invisible stack "revPreferences"
   set the cExternalScriptEditor of stack "revPreferences" to true
   TestAssert "what an editor outside the IDE holds is not known", xtaHasUnappliedScripts(tStack) is true and xtaUnappliedScripts(tStack, tSure) is empty and tSure is false
   lock messages
   delete stack "revPreferences"
   delete group "Editor" of tEditor
   unlock messages
   TestAssert "nor is what an editor that does not say holds", xtaHasUnappliedScripts(tStack) is true
   lock messages
   delete tStack
   unlock messages
end TestAStacksPrintTellsWhetherItWasChanged

-- What a tool call of show_in_ide asks for, from its JSON: ids as numbers
-- or as text, in a list or in one text. An item of the list that is no id
-- does not pass for a shorter list.
on TestWhatToShowIsReadFromTheCall
   local tStack, tWhat, tGo, tNotes, tBefore, tDone
   put xtaShowInput(xtaJsonParse(TestJson("{`stack`:` Notes `,`card`:1002,`select`:[1004,`1005`, 1006],`script_of`:`stack`,`line`:3}"))) into tWhat
   TestAssertSame "a name without the spaces around it", tWhat["stack"], "Notes"
   TestAssertSame "a card's id", tWhat["card"], 1002
   TestAssertSame "ids as numbers and as text", tWhat["select"], "1004" & return & "1005" & return & "1006" & return
   TestAssertSame "whose script", tWhat["script_of"], "stack"
   TestAssertSame "and its line", tWhat["line"], 3
   TestAssert "what is not given is empty", tWhat["handler"] is empty
   put xtaShowInput(xtaJsonParse(TestJson("{`select`:`1004, 1005`,`handler`:`mouseUp`,`card`:`1002`}"))) into tWhat
   TestAssert "ids in one text", word 1 of tWhat["select"] is 1004 and word 2 of tWhat["select"] is 1005 and the number of words of tWhat["select"] is 2
   TestAssert "a handler, and an id as text", tWhat["handler"] is "mouseUp" and tWhat["card"] is 1002
   put xtaShowInput(xtaJsonParse(TestJson("{`select`:1004}"))) into tWhat
   TestAssert "one id", word 1 to -1 of tWhat["select"] is 1004
   put xtaShowInput(xtaJsonParse("{}")) into tWhat
   TestAssert "nothing at all", tWhat["stack"] is empty and tWhat["select"] is empty and tWhat["script_of"] is empty

   put TestStackWithMarks("xtaTestShown") into tStack
   lock messages
   toplevel tStack
   unlock messages
   put the short id of button "Go" of card "Main" of tStack into tGo
   put the short id of field "Notes" of card "Main" of tStack into tNotes
   put TestStateNow() into tBefore
   put xtaShowInIDE(xtaShowInput(xtaJsonParse("{" & quote & "select" & quote & ":[" & tGo & ",null]}")), tStack) into tDone
   TestDiagnostic tDone["text"]
   TestAssert "a list with nothing in one place is refused", tDone["ok"] is false and TestStateNow() is tBefore
   put xtaShowInIDE(xtaShowInput(xtaJsonParse("{" & quote & "select" & quote & ":[" & tGo & ",[" & tNotes & "]]}")), tStack) into tDone
   TestAssert "and so is a list in the list", tDone["ok"] is false and TestStateNow() is tBefore
   put xtaShowInIDE(xtaShowInput(xtaJsonParse("{" & quote & "select" & quote & ":[" & tGo & "," & tNotes & "]}")), tStack) into tDone
   TestDiagnostic tDone["text"]
   TestAssert "the two are selected", tDone["ok"] is true and tDone["summary"] begins with "Selected 2 controls"
   lock messages
   delete tStack
   unlock messages
end TestWhatToShowIsReadFromTheCall

-- A substack opens by its own name. The other tools work on main stacks
-- when none is named, so the answer says how to name it to them.
on TestASubstackOpensByItsName
   local tFolder, tFile, tStack, tSub, tOpened, tTarget
   put TestShowFolder() into tFolder
   put TestStackWithMarks("xtaTestWhole") into tStack
   create invisible stack "xtaTestPart"
   set the mainStack of stack "xtaTestPart" to "xtaTestWhole"
   set the visible of stack "xtaTestPart" of tStack to true
   put TestFileOf(tStack, tFolder & "/xtaTestWhole.livecode") into tFile
   -- (read by another tool, it is in memory with no window)
   xtaBuildAllowStackFile tFile
   put xtaTargetStack(tFile, empty) into tTarget
   put tTarget["stack"] into tStack
   TestAssert "it is in memory, with no window", tStack is the long id of stack "xtaTestWhole" and the mode of tStack is 0
   put xtaOpenStackFile(xtaOpenStackPlan("xtaTestPart", tStack), false) into tOpened
   TestDiagnostic tOpened["text"]
   put the long id of stack "xtaTestPart" of tStack into tSub
   TestAssert "the substack opens, and its main stack does not", tOpened["ok"] is true and tOpened["stack"] is tSub and the mode of tSub is 1 and the mode of tStack is 0
   TestAssert "none of the handlers ran" && gXtaTestMarks, gXtaTestMarks is empty
   TestAssert "the answer says whose it is", tOpened["text"] contains ("a substack of" && quote & "xtaTestWhole" & quote)
   TestAssert "and how to name it", tOpened["text"] contains ("name it as" && quote & "xtaTestPart of xtaTestWhole" & quote) and not (tOpened["text"] contains "when no stack is named")
   put xtaTargetStack("xtaTestPart of xtaTestWhole", empty) into tTarget
   TestAssert "which names it", tTarget["stack"] is tSub
   xtaBuildTestOnlyStackFileRule empty
   lock messages
   delete tStack
   unlock messages
   TestDeleteFolder tFolder
end TestASubstackOpensByItsName

-- The assistant sends what is said here to a model. Of a stack that the
-- user has not let it read ("unread"), the answer names what is in it by
-- the ids alone, and tells nothing of a script; the line for the user has
-- the names.
on TestShowOfAStackNotReadNamesNothingInIt
   local tStack, tUser, tMain, tOther, tGo, tNotes, tFar, tCase, tCall, tExpect, tShown, tName
   put TestUserStack() into tUser
   put TestStackWithMarks("xtaTestShown") into tStack
   TestStartShowStandIn
   put the short id of card "Main" of tStack into tMain
   put the short id of card "Other" of tStack into tOther
   put the short id of button "Go" of card "Main" of tStack into tGo
   put the short id of field "Notes" of card "Main" of tStack into tNotes
   put the short id of button "Far" of card "Other" of tStack into tFar
   lock messages
   toplevel tStack
   unlock messages
   repeat for each line tCase in \
         ("card=" & tOther & tab & "on the card with the id" && tOther & ".") & return & \
         ("select=" & tGo && tNotes & tab & "Selected for the user: the control with the id" && tGo & ", the control with the id" && tNotes & ".") & return & \
         ("select=" & tGo && tFar & tab & "is on the card with the id" && tMain & ", not on the card with the id" && tOther & ".") & return & \
         ("script_of=" & tGo & ";line=1" & tab & "The Script Editor shows the script of the control with the id" && tGo & ", at line 1.") & return & \
         ("script_of=" & tGo & ";line=8" & tab & "The script of the control with the id" && tGo && "has no line 8.") & return & \
         ("script_of=" & tGo & ";handler=mouseUp" & tab & "The Script Editor shows the script of the control with the id" && tGo & ", at its handler mouseUp.") & return & \
         ("script_of=" & tOther & ";handler=mouseUp" & tab & "The script of the card with the id" && tOther && "has no handler" && quote & "mouseUp" & quote & ".") & return & \
         ("script_of=" & tGo & ";handler=mouseDown" & tab & "The script of the control with the id" && tGo && "has no handler" && quote & "mouseDown" & quote & ".")
      set the itemDelimiter to tab
      put item 1 of tCase into tCall
      put item 2 of tCase into tExpect
      put TestShow("stack=xtaTestShown;unread=true;" & tCall, tUser) into tShown
      TestDiagnostic tCall & ":" && tShown["text"]
      TestAssert "by the ids alone:" && tCall, tShown["text"] contains tExpect
      repeat for each word tName in "Main Other Go Notes Far xtaTestSecond"
         if tName is among the words of tCall then
            next repeat
         end if
         TestAssert "and without the name" && tName, not (tShown["text"] contains (quote & tName & quote)) and tName is not among the words of tShown["text"]
      end repeat
   end repeat
   put TestShow("stack=xtaTestShown;unread=true;card=" & tMain, tUser) into tShown
   TestAssert "the line for the user has the names", tShown["ok"] is true and tShown["summary"] is ("Showed the card" && quote & "Main" & quote && "of the stack" && quote & "xtaTestShown" & quote)
   put TestShow("stack=xtaTestShown;unread=true;select=" & tNotes, tUser) into tShown
   TestAssert "of controls too", tShown["ok"] is true and tShown["summary"] is ("Selected 1 control on the card" && quote & "Main" & quote && "of the stack" && quote & "xtaTestShown" & quote)
   lock messages
   delete tStack
   unlock messages
end TestShowOfAStackNotReadNamesNothingInIt

-- And of a stack that was opened without a question, which the user has not
-- let the model read either, the "brief" answer says that it is open and
-- how, and nothing of what is in it
on TestAStackNotReadOpensWithNothingToldOfIt
   local tFolder, tFile, tStack, tOpened, tBriefs, tKey, tTold, tScriptFile
   put TestShowFolder() into tFolder
   put TestStackWithMarks("xtaTestBrief") into tStack
   create invisible stack "xtaTestInner"
   set the mainStack of stack "xtaTestInner" to "xtaTestBrief"
   put TestFileOf(tStack, tFolder & "/xtaTestBrief.livecode") into tFile
   xtaBuildAllowStackFile tFile
   put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), false) into tOpened
   put tOpened["brief"] into tBriefs["opened"]
   TestAssert "the whole answer has it all", tOpened["ok"] is true and tOpened["text"] contains tFile and tOpened["text"] contains "2 cards" \
         and tOpened["text"] contains (quote & "Main" & quote) and tOpened["text"] contains (quote & "xtaTestInner" & quote)
   put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), false) into tOpened
   put tOpened["brief"] into tBriefs["open already"]
   repeat for each key tKey in tBriefs
      TestDiagnostic tKey & ":" && tBriefs[tKey]
      TestAssert tKey & ": the stack by its name", tBriefs[tKey] contains ("stack" && quote & "xtaTestBrief" & quote)
      TestAssert tKey & ": how the model goes on", tBriefs[tKey] contains "read_stack gives its outline, once the user lets you read it. The other tools work on it when no stack is named."
      repeat for each item tTold in tFile & "," & quote & "Main" & quote & "," & quote & "Other" & quote & ",xtaTestInner,2 cards,on the card,pixels,substack"
         TestAssert tKey & ": not told:" && tTold, not (tBriefs[tKey] contains tTold)
      end repeat
   end repeat
   TestAssert "the one says that none of the handlers ran", tBriefs["opened"] begins with ("Opened the stack" && quote & "xtaTestBrief" & quote && "in an editable window. Messages were locked as it opened, so its opening handlers (")
   TestAssert "the other that it was not opened again", tBriefs["open already"] begins with ("The stack" && quote & "xtaTestBrief" & quote && "was open already, and is in front now. It was not opened again, so none of its handlers ran.")

   -- A script-only stack: what it is, and where its script opened
   TestStartShowStandIn
   put tFolder & "/xtaTestBriefScript.livecodescript" into tScriptFile
   put "script" && quote & "xtaTestBriefScript" & quote & return & "on xtaTestLine" & return & "end xtaTestLine" & return into url ("file:" & tScriptFile)
   xtaBuildAllowStackFile tScriptFile
   put xtaOpenStackFile(xtaOpenStackPlan(tScriptFile, empty), false) into tOpened
   wait 200 milliseconds with messages
   TestDiagnostic tOpened["brief"]
   TestAssert "a script-only stack is said to be one", tOpened["ok"] is true and tOpened["brief"] contains "It is a script-only stack: a script, and no window to look at." \
         and tOpened["brief"] contains "The IDE opens its script in the Script Editor."
   put xtaOpenStackFile(xtaOpenStackPlan(tFolder, empty), false) into tOpened
   TestAssert "one that did not open has only the answer that says why", tOpened["ok"] is false and tOpened["brief"] is empty and tOpened["text"] contains "is a folder"
   xtaBuildTestOnlyStackFileRule empty
   lock messages
   delete stack "xtaTestBrief"
   delete stack "xtaTestBriefScript"
   unlock messages
   TestDeleteFolder tFolder
end TestAStackNotReadOpensWithNothingToldOfIt

-- Of a stack that has just come from its file, the engine gives the long id
-- of a control without its card, until something was asked of that card. A
-- control that the model knew from before is found on it all the same.
on TestAControlOfAStackJustOpenedIsFoundOnItsCard
   local tFolder, tFile, tStack, tFar, tInGroup, tMain, tLoose, tCard, tCase, tShown, tPlan, tDefault
   put TestShowFolder() into tFolder
   TestStartShowStandIn
   put TestStackWithMarks("xtaTestFresh") into tStack
   put the short id of button "Far" of card "Other" of tStack into tFar
   put the short id of card "Main" of tStack into tMain
   put the short name of the defaultStack into tDefault
   lock messages
   set the defaultStack to "xtaTestFresh"
   put the long id of card "Other" of tStack into tCard
   go tCard
   create group "Pair"
   create button "Inner" in group "Pair"
   put the short id of button "Inner" of card "Other" of tStack into tInGroup
   -- (a group that is on no card)
   create group "Loose"
   set the backgroundBehavior of group "Loose" of card "Other" of tStack to true
   create button "Lost" in group "Loose" of card "Other" of tStack
   put the short id of button "Lost" of card "Other" of tStack into tLoose
   remove group "Loose" from card "Other"
   put the long id of card "Main" of tStack into tCard
   go tCard
   set the defaultStack to tDefault
   unlock messages
   put TestFileOf(tStack, tFolder & "/xtaTestFresh.livecode") into tFile
   xtaBuildAllowStackFile tFile
   repeat for each item tCase in "select,in a group,another card,on no card,script,change"
      -- (each as the first thing asked of the stack)
      put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), false) into tShown
      put the long id of stack "xtaTestFresh" into tStack
      switch tCase
         case "select"
            put TestShow("stack=xtaTestFresh;select=" & tFar, empty) into tShown
            TestAssert "a control on another card is selected there", tShown["ok"] is true and the short name of this card of tStack is "Other" \
                  and the selectedObjects is the long id of button "Far" of card "Other" of tStack
            break
         case "in a group"
            put TestShow("stack=xtaTestFresh;select=" & tInGroup, empty) into tShown
            TestAssert "so is one in a group", tShown["ok"] is true and the short name of this card of tStack is "Other" \
                  and the selectedObjects is the long id of button "Inner" of card "Other" of tStack
            break
         case "another card"
            put TestShow("stack=xtaTestFresh;card=" & tMain & ";select=" & tFar, empty) into tShown
            TestAssert "one that is not on the card asked for: which it is on", tShown["ok"] is false and tShown["text"] contains ("is on the card" && quote & "Other" & quote)
            break
         case "on no card"
            put TestShow("stack=xtaTestFresh;select=" & tLoose, empty) into tShown
            TestAssert "one that is on no card is said to be", tShown["ok"] is false and tShown["text"] contains "is on no card" \
                  and the short name of this card of tStack is "Main"
            break
         case "script"
            put TestShow("stack=xtaTestFresh;script_of=" & tFar & ";line=1", empty) into tShown
            TestAssert "its script is shown", tShown["ok"] is true and the cShows of stack "revTestEditor" is the long id of button "Far" of card "Other" of tStack
            break
         default
            put empty into tShown
            put TestPlan("{`changes`:[{`action`:`set`,`object`:" & tFar & ",`properties`:{`label`:`New`}}]}", tStack) into tPlan
            TestAssert "and make_changes finds it", tPlan["ok"] is true
            put xtaBuildApply(tPlan) into tPlan
            TestAssert "and changes it", tPlan["ok"] is true and the label of button "Far" of card "Other" of tStack is "New"
      end switch
      TestDiagnostic tCase & ":" && tShown["text"]
      lock messages
      delete stack "xtaTestFresh"
      unlock messages
   end repeat
   xtaBuildTestOnlyStackFileRule empty
   TestDeleteFolder tFolder
end TestAControlOfAStackJustOpenedIsFoundOnItsCard

global gXtaTestCalled

-- The engine takes a stack's name to end at a quotation mark, and goes on
-- reading: with a name that has a call in it, that is made wherever the
-- stack's long id is used, with messages locked too. No file with such a
-- stack is opened, and none is shown; of one that is only named with
-- quotation marks the user is told so.
on TestAStackWhoseNameWouldRunIsNotOpened
   local tFolder, tFile, tStack, tUser, tCase, tCalls, tBig, tDone, tShown, tPlan, tBefore, tId, tError
   put TestShowFolder() into tFolder
   TestStartShowStandIn
   create invisible stack "xtaTestCalled"
   TestSetScript the long id of stack "xtaTestCalled", "global gXtaTestCalled" & return & "function xtaTestCall" & return & \
         "add 1 to gXtaTestCalled" & return & "return `xtaTestOdd`" & return & "end xtaTestCall"
   start using stack "xtaTestCalled"
   put "a` of stack the value of `xtaTestCall()" into tCalls
   replace "`" with quote in tCalls
   put "The" && quote & "Big" & quote && "One" into tBig
   put TestUserStack() into tUser

   put tFolder & "/xtaTestOdd.livecode" into tFile
   xtaBuildAllowStackFile tFile
   repeat for each item tCase in "a substack,the main stack"
      put TestStackWithMarks("xtaTestOdd") into tStack
      if tCase is "a substack" then
         create invisible stack "xtaTestOddSub"
         set the mainStack of stack "xtaTestOddSub" to "xtaTestOdd"
         set the name of stack "xtaTestOddSub" of stack "xtaTestOdd" to tCalls
         put the long id of stack tCalls of stack "xtaTestOdd" into tId
         put 0 into gXtaTestCalled
         try
            get the long id of tId
         catch tError
         end try
         TestAssert "(its long id does make the call)", gXtaTestCalled > 0
         put 0 into gXtaTestCalled
         TestAssert "a digest of its stack is not made", xtaStackPrint(tStack) is empty and gXtaTestCalled is 0
         lock messages
         close stack "xtaTestOdd"
         unlock messages
         put xtaOpenStackFile(xtaOpenStackPlan("xtaTestOdd", tUser), true) into tDone
         TestDiagnostic tDone["text"]
         TestAssert "in memory with such a substack, a stack gets no window", tDone["ok"] is false and tDone["text"] contains "a quotation mark or a line break in its name" \
               and the mode of stack "xtaTestOdd" is 0 and gXtaTestCalled is 0 and gXtaTestMarks is empty
         put TestFileOf(tStack, tFile) into tFile
      else
         lock messages
         set the name of stack "xtaTestOdd" to tCalls
         save stack tCalls as tFile
         delete stack tCalls
         unlock messages
         put empty into gXtaTestMarks
      end if
      put TestStateNow() into tBefore
      put 0 into gXtaTestCalled
      put xtaOpenStackFile(xtaOpenStackPlan(tFile, tUser), false) into tDone
      TestDiagnostic tDone["text"]
      TestAssert "with such a name of" && tCase & ", a file is not opened", tDone["ok"] is false \
            and tDone["text"] contains ("The file" && tFile && "holds a stack with a quotation mark or a line break in its name")
      TestAssertSame "it does not stay in memory", TestStateNow(), tBefore
      TestAssert "and nothing of it ran", gXtaTestCalled is 0 and gXtaTestMarks is empty
   end repeat

   -- One in memory, never saved: its name is its long id
   put TestStackWithMarks("xtaTestOdd") into tStack
   lock messages
   set the name of stack "xtaTestOdd" to tBig
   unlock messages
   put the long id of stack tBig into tStack
   put xtaOpenStackPlan(tBig, tUser) into tPlan
   TestDiagnostic tPlan["problem"]
   TestAssert "one in memory with quotation marks in its name is refused in words", tPlan["stack"] is empty \
         and tPlan["problem"] begins with ("The stack" && quote & tBig & quote && "has a quotation mark")
   put xtaOpenStackFile(tPlan, false) into tDone
   TestAssert "also when it is opened all the same", tDone["ok"] is false and tDone["text"] is ("Nothing was opened:" && tPlan["problem"])
   put TestShow("stack=" & tBig, tUser) into tShown
   TestAssert "nor is it shown", tShown["ok"] is false and tShown["text"] is ("Nothing was shown:" && tPlan["problem"])
   put TestShow("card=1002", tStack) into tShown
   TestDiagnostic tShown["text"]
   TestAssert "where it is the stack the user works on, too", tShown["ok"] is false and tShown["text"] is ("Nothing was shown:" && tPlan["problem"])
   lock messages
   delete stack tBig
   unlock messages

   -- A folder or a file of such a name (Windows has none)
   if the platform is not "Win32" then
      put TestFileOf(TestStackWithMarks("xtaTestOdd"), tFolder & "/The" && quote & "Big" & quote && "One/xtaTestOdd.livecode") into tFile
      xtaBuildAllowStackFile tFile
      put TestStateNow() into tBefore
      put xtaOpenStackPlan(tFile, tUser) into tPlan
      TestDiagnostic tPlan["problem"]
      TestAssert "a path with quotation marks is refused in words", tPlan["problem"] contains "or the path of its file"
      TestAssertSame "with nothing loaded", TestStateNow(), tBefore
   end if

   xtaBuildTestOnlyStackFileRule empty
   TestDeleteFolder tFolder
end TestAStackWhoseNameWouldRunIsNotOpened

-- The engine loads the libraries in a stack's externals as its window
-- opens, with messages locked too, and what is in them runs then. So a file
-- with any, also in a substack, opens only with its handlers, which the
-- user is asked about in those words.
on TestAStackWithNativeCodeOpensOnlyWithItsHandlers
   local tFolder, tFile, tStack, tCase, tDone, tBefore
   put TestShowFolder() into tFolder
   TestStartShowStandIn
   repeat for each item tCase in "xtaTestNative,xtaTestNativeSub"
      put TestStackWithMarks("xtaTestNative") into tStack
      create invisible stack "xtaTestNativeSub"
      set the mainStack of stack "xtaTestNativeSub" to "xtaTestNative"
      -- (a library that is not there: nothing is to be loaded here)
      set the externals of stack tCase to "xtaTestNone.so"
      put TestFileOf(tStack, tFolder & slash & tCase & ".livecode") into tFile
      xtaBuildAllowStackFile tFile
      put TestStateNow() into tBefore
      put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), false) into tDone
      TestDiagnostic tDone["text"]
      TestAssert "externals of" && tCase & ": it is not opened", tDone["ok"] is false and tDone["text"] begins with "Nothing was opened:" \
            and tDone["text"] contains ("brings native code (its externals:" && quote & "xtaTestNone.so" & quote & ")") and tDone["text"] contains "With run_handlers"
      TestAssertSame "and nothing of it stays", TestStateNow(), tBefore
      put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), true) into tDone
      TestDiagnostic tDone["text"]
      TestAssert "with its handlers it opens" && gXtaTestMarks, tDone["ok"] is true and "openStack" is among the words of gXtaTestMarks
      lock messages
      delete stack "xtaTestNative"
      unlock messages
   end repeat
   xtaBuildTestOnlyStackFileRule empty
   TestDeleteFolder tFolder
end TestAStackWithNativeCodeOpensOnlyWithItsHandlers

-- The engine looks the path of a file up in the stackFiles of the stacks in
-- memory, and loads the file that is given there. The user was asked about
-- another one: it is not opened.
on TestAFileThatTheStackFilesTurnElsewhereIsNotOpened
   local tFolder, tFile, tOther, tPlan, tDone, tBefore
   put TestShowFolder() into tFolder
   TestStartShowStandIn
   put TestFileOf(TestStackWithMarks("xtaTestAsked"), tFolder & "/xtaTestAsked.livecode") into tFile
   put TestFileOf(TestStackWithMarks("xtaTestTurned"), tFolder & "/xtaTestTurned.livecode") into tOther
   create invisible stack "xtaTestLister"
   set the stackFiles of stack "xtaTestLister" to "xtaTestLib," & tFile & return & tFile & comma & tOther
   xtaBuildAllowStackFile tFile
   put xtaOpenStackPlan(tFile, empty) into tPlan
   TestAssert "(named by its path, the user is asked about the one that is loaded)", tPlan["file"] is tOther and tPlan["ask"] is true
   put TestStateNow() into tBefore
   put xtaOpenStackPlan("xtaTestLib", empty) into tPlan
   TestAssert "a name in the stackFiles is asked about by its file", tPlan["file"] is tFile
   put xtaOpenStackFile(tPlan, true) into tDone
   TestDiagnostic tDone["text"]
   TestAssert "the file that the engine loads instead is not opened", tDone["ok"] is false and tDone["text"] contains "in its stackFiles" and tDone["text"] contains tOther
   TestAssertSame "it does not stay in memory", TestStateNow(), tBefore
   TestAssert "and nothing of it ran" && gXtaTestMarks, gXtaTestMarks is empty
   delete stack "xtaTestLister"
   put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), false) into tDone
   TestAssert "without that stack, the file opens", tDone["ok"] is true and tDone["stack"] contains "xtaTestAsked"
   lock messages
   delete stack "xtaTestAsked"
   unlock messages

   -- One reached by another path, through a link, is the same file
   if the platform is among the items of "Linux,MacOS" then
      get shell("ln -s" && quote & tFile & quote && quote & tFolder & "/link.livecode" & quote)
      put xtaOpenStackFile(xtaOpenStackPlan(tFolder & "/link.livecode", empty), false) into tDone
      TestDiagnostic tDone["text"]
      TestAssert "a link to it opens it", tDone["ok"] is true and there is a stack "xtaTestAsked"
      if there is a stack "xtaTestAsked" then
         lock messages
         delete stack "xtaTestAsked"
         unlock messages
      end if
   end if
   xtaBuildTestOnlyStackFileRule empty
   TestDeleteFolder tFolder
end TestAFileThatTheStackFilesTurnElsewhereIsNotOpened

-- With the browse tool, a stack's handlers run as soon as it is open (the
-- first field gets the caret; idle is sent). It opens to be edited, with the
-- pointer tool; one whose handlers are to run opens to be used.
on TestAStackOpensToBeEditedWithThePointerTool
   local tFolder, tFile, tDone, tTool
   put the tool into tTool
   put TestShowFolder() into tFolder
   TestStartShowStandIn
   put TestFileOf(TestStackWithMarks("xtaTestTool"), tFolder & "/xtaTestTool.livecode") into tFile
   xtaBuildAllowStackFile tFile

   choose browse tool
   xtaTestForget
   put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), false) into tDone
   TestDiagnostic tDone["text"]
   TestAssert "the pointer tool is chosen", the tool is "pointer tool"
   TestAssert "the answer says so", tDone["text"] contains "The pointer tool (Edit) is chosen now"
   TestAssert "and the IDE hears of it", xtaTestTold() contains "ideToolChanged"
   lock messages
   delete stack "xtaTestTool"
   unlock messages

   xtaTestForget
   put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), false) into tDone
   TestAssert "chosen already, nothing is said of it", the tool is "pointer tool" and not (tDone["text"] contains "pointer tool") and not (xtaTestTold() contains "ideToolChanged")
   lock messages
   delete stack "xtaTestTool"
   unlock messages

   choose browse tool
   put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), true) into tDone
   TestAssert "with its handlers run, the tool stays", tDone["ok"] is true and the tool is "browse tool" and not (tDone["text"] contains "pointer tool")
   lock messages
   delete stack "xtaTestTool"
   unlock messages
   choose tTool
   xtaBuildTestOnlyStackFileRule empty
   TestDeleteFolder tFolder
end TestAStackOpensToBeEditedWithThePointerTool

-- A stack in use that counts the calls of its function xtaTestCall, which
-- gives the name of a stack: what the engine calls when it reads a text
-- with it in as the name of an object
private command TestStartCounting
   create invisible stack "xtaTestCalled"
   TestSetScript the long id of stack "xtaTestCalled", "global gXtaTestCalled" & return & "function xtaTestCall" & return & \
         "add 1 to gXtaTestCalled" & return & "return `" & kUserStack & "`" & return & "end xtaTestCall"
   start using stack "xtaTestCalled"
   put 0 into gXtaTestCalled
end TestStartCounting

-- A behavior given as text is read by the engine as the name of an object,
-- and a call in it is made: when the batch is checked, too. It is taken when
-- it is a plain reference, to a stack in memory.
on TestABehaviorGivenAsTextCallsNothing
   local tStack, tPlan, tCase, tGo, tInner, tText, tDone, tUndone
   put TestUserStack() into tStack
   TestStartCounting
   put the id of button "Go" of card 1 of tStack into tGo
   put the long id of button "Inner" of card 1 of tStack into tInner
   repeat for each line tCase in "stack the value of `xtaTestCall()`" & return & "button id 3 of stack the value of `xtaTestCall()`" & return & \
         "button id 3 of stack `a` of stack the value of `xtaTestCall()`" & return & "stack (xtaTestCall())" & return & "xtaTestCall()" & return & \
         "button id 3 of stack `xtaTestNotThere`" & return & "stack `/tmp/xtaTestNotThere.livecode`"
      put tCase into tText
      replace "`" with "\" & quote in tText
      put TestPlan("{`changes`:[{`action`:`set`,`object`:" & tGo & ",`properties`:{`behavior`:`" & tText & "`}}]}", tStack) into tPlan
      TestDiagnostic tPlan["problems"]
      TestAssert "refused:" && tCase, tPlan["ok"] is false and tPlan["problems"] contains "behavior"
      put TestPlan("{`changes`:[{`action`:`create`,`kind`:`button`,`name`:`New`,`properties`:{`behavior`:`" & tText & "`}}]}", tStack) into tPlan
      TestAssert "for a new object, too", tPlan["ok"] is false
   end repeat
   TestAssert "and nothing was called" && gXtaTestCalled, gXtaTestCalled is 0

   put tInner into tText
   replace quote with "\" & quote in tText
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & tGo & ",`properties`:{`behavior`:`" & tText & "`}}]}", tStack)) into tDone
   TestDiagnostic tDone["error"]
   TestAssert "a long id is taken", tDone["ok"] is true and word 1 to 3 of the behavior of control id tGo of card 1 of tStack is word 1 to 3 of tInner
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & tGo & ",`properties`:{`behavior`:``}}]}", tStack)) into tUndone
   TestAssert "none takes it away", tUndone["ok"] is true and the behavior of control id tGo of card 1 of tStack is empty
end TestABehaviorGivenAsTextCallsNothing

-- A file keeps the behavior of an object as text, and the name of its
-- stack can be anything. Set again as it reads, a call in it is made. No
-- tool makes it, and Undo says what it did not put back.
on TestABehaviorOfAnOddStackCallsNothing
   local tFolder, tFile, tStack, tHeld, tCalls, tBytes, tGo, tOther, tWas, tDone, tUndone, tRun, tError
   put TestShowFolder() into tFolder
   TestStartShowStandIn
   TestStartCounting
   put "a` of stack the value of `xtaTestCall()" into tCalls
   replace "`" with quote in tCalls
   put "Z" into tHeld
   repeat the number of chars of tCalls - 1 times
      put "z" after tHeld
   end repeat
   create invisible stack tHeld
   create button "Behave" in card 1 of stack tHeld
   put it into tOther
   put TestStackWithMarks("xtaTestBehaved") into tStack
   set the behavior of button "Go" of card "Main" of tStack to tOther
   put TestFileOf(tStack, tFolder & "/xtaTestBehaved.livecode") into tFile
   delete stack tHeld
   put url ("binfile:" & tFile) into tBytes
   replace tHeld with tCalls in tBytes
   put tBytes into url ("binfile:" & tFile)

   xtaBuildAllowStackFile tFile
   put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), false) into tDone
   TestDiagnostic tDone["text"]
   TestAssert "the stack opens", tDone["ok"] is true and there is a stack "xtaTestBehaved"
   put the long id of stack "xtaTestBehaved" into tStack
   put the long id of button "Go" of card "Main" of tStack into tGo
   put the behavior of tGo into tWas
   TestDiagnostic tWas
   try
      get the long id of tWas
   catch tError
   end try
   TestAssert "(its button's behavior does make the call)", gXtaTestCalled > 0
   put 0 into gXtaTestCalled

   TestAssert "it is taken for none", xtaBehaviorOf(tGo) is empty
   get xtaStackOutline(tStack)
   get xtaObjectText(tGo)
   put xtaRunPlan(xtaJsonParse(TestJson("{`where`:`stack`,`code`:`send \`mouseUp\` to button \`Go\``}")), tStack) into tRun
   get xtaRunCode(tRun)
   TestAssert "reading and running call nothing" && gXtaTestCalled, gXtaTestCalled is 0

   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & the id of tGo & ",`properties`:{`label`:`New`}}]}", tStack)) into tDone
   put xtaBuildUndo(tDone["entry"], false) into tUndone
   TestAssert "a change beside it is made and undone", tDone["ok"] is true and tUndone["ok"] is true and the label of tGo is not "New" and the behavior of tGo is tWas
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of button "Far" of card "Other" of tStack & "}]}", tStack)) into tDone
   put xtaBuildUndo(tDone["entry"], false) into tUndone
   TestAssert "so is another object deleted", tDone["ok"] is true and tUndone["ok"] is true and there is a button "Far" of card "Other" of tStack
   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`delete`,`object`:" & the id of tGo & "}]}", tStack)) into tDone
   put xtaBuildUndo(tDone["entry"], false) into tUndone
   TestAssert "and itself, with its behavior", tDone["ok"] is true and tUndone["ok"] is true and there is a tGo and the behavior of tGo is tWas
   TestAssert "none of that called anything" && gXtaTestCalled, gXtaTestCalled is 0

   put xtaBuildApply(TestPlan("{`changes`:[{`action`:`set`,`object`:" & the id of tGo & ",`properties`:{`label`:`New`,`behavior`:``}}]}", tStack)) into tDone
   TestAssert "it can be taken away", tDone["ok"] is true and the behavior of tGo is empty
   put xtaBuildUndo(tDone["entry"], false) into tUndone
   TestDiagnostic tUndone["error"]
   TestAssert "Undo says that it was not put back", tUndone["error"] contains "the behavior of" and tUndone["error"] contains "was not put back"
   TestAssert "and puts the rest back", the label of tGo is not "New" and the behavior of tGo is empty
   TestAssert "nothing was called" && gXtaTestCalled, gXtaTestCalled is 0
   xtaBuildTestOnlyStackFileRule empty
   lock messages
   delete stack "xtaTestBehaved"
   unlock messages
   TestDeleteFolder tFolder
end TestABehaviorOfAnOddStackCallsNothing

-- The engine takes the name of a substack that is a number for its place
-- among the substacks. A file with one opens all the same, and what cannot
-- be told of it is not taken for something else.
on TestAStackWithASubstackNamedByANumberOpens
   local tFolder, tFile, tStack, tDone, tPlan, tShown
   put TestShowFolder() into tFolder
   TestStartShowStandIn
   put TestStackWithMarks("xtaTestYears") into tStack
   create invisible stack "xtaTestYear"
   set the mainStack of stack "xtaTestYear" to "xtaTestYears"
   set the name of stack "xtaTestYear" of stack "xtaTestYears" to "2024"
   put TestFileOf(tStack, tFolder & "/xtaTestYears.livecode") into tFile
   xtaBuildAllowStackFile tFile
   put xtaOpenStackFile(xtaOpenStackPlan(tFile, empty), false) into tDone
   TestDiagnostic tDone["text"]
   TestAssert "it opens", tDone["ok"] is true and tDone["text"] contains ("Its substacks:" && quote & "2024" & quote & ".")
   TestAssert "whether it is as it opened is not known", xtaStackPrint(tDone["stack"]) is empty
   put xtaOpenStackPlan("2024", tDone["stack"]) into tPlan
   TestDiagnostic tPlan["problem"]
   TestAssert "the substack is not found by its name, which is said", tPlan["stack"] is empty and tPlan["problem"] begins with ("The engine cannot find the stack" && quote & "2024" & quote)
   put TestShow("stack=2024", tDone["stack"]) into tShown
   TestAssert "also where it is to be shown", tShown["ok"] is false and tShown["text"] is ("Nothing was shown:" && tPlan["problem"])
   xtaBuildTestOnlyStackFileRule empty
   lock messages
   delete stack "xtaTestYears"
   unlock messages
   TestDeleteFolder tFolder
end TestAStackWithASubstackNamedByANumberOpens
