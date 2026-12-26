script "CoreEngineSend"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

/*
Copyright (C) 2016 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

on TestSendParams
	local tScript, tStack
	put "on testParameters p1, p2; return p2; end testParameters" \
		into tScript
	create stack
	put it into tStack
	set the script of tStack to tScript
	
	local tSendScript
	put "--ensure this is executed as script not a handler name" \
		into tSendScript
	put return & "testParameters 1, 2" after tSendScript
	
	send tSendScript to tStack
	TestAssert "send script with multiple params", the result is "2"
end TestSendParams

/*
It is known that there is code in the wild relying on the following 
(undocumented) form of the send command, so we add a test here to ensure 
backwards compatibility until such a point as it is deemed possible or 
necessary to break.
*/
on TestSendLegacy
	local tStack
	create stack
	put it into tStack
	set the defaultStack to the short name of tStack
	
	local tButton
	create button
	put it into tButton
	
	local tSendScript
	put "delete tButton" into tSendScript
	
	send tSendScript to tStack
	TestAssert "send script as chunk of script legacy", \
		there is not a button 1 of tStack
end TestSendLegacy

private function MessageExists pId
	repeat for each line tLine in the pendingMessages
		if item 1 of tLine is pId then
			return true
		end if
	end repeat
	return false
end MessageExists


on TestSendToSubobj
	local tStack, tMsgId
	create stack
	put the short name of it into tStack
	set the defaultStack to tStack
	create button
	send "mouseUp" to it in 5 millisecs
	put the result into tMsgId
	delete stack tStack

	TestAssert "message canceled on delete", not MessageExists(tMsgId)
end TestSendToSubobj

on __SendError
	send "--execute this" & return & "put the name of stack nonexistent"
end __SendError

on TestSendError
	TestAssertThrow "send throws correct error", __SendError, \ 
		the long id of me, "EE_CHUNK_NOSTACK"
end TestSendError

on TestSendDeleteMe
	local tStack
	create stack
	send "--execute this" & return & "delete me" to it

	TestAssert "execute 'delete me' using send", there is not a stack it
end TestSendDeleteMe

-- What follows in the same script still has the object as me. (It crashed)
on TestSendDeleteMeAndGoOn
	local tStack
	global gSendGoesOn
	create stack
	put it into tStack
	set the defaultStack to the short name of tStack

	put empty into gSendGoesOn
	create button "goes"
	send "delete me;global gSendGoesOn;put the short name of me into gSendGoesOn;" & \
		"create button;put comma & word 1 of it after gSendGoesOn" to button "goes"
	TestAssertIs "after the button is deleted", gSendGoesOn, "goes,button"
	TestAssert "it is deleted", there is not a button "goes"

	-- with the stack that it is on
	put empty into gSendGoesOn
	create button "goes"
	send "delete" && tStack & ";global gSendGoesOn;put the short name of me into gSendGoesOn" to button "goes"
	TestAssertIs "after the stack is deleted", gSendGoesOn, "goes"
	TestAssert "that is deleted", there is not a tStack
end TestSendDeleteMeAndGoOn

on TestSendScript
	local tStack
	create stack
	put it into tStack
	set the defaultStack to the short name of tStack
	create button
	
	local tSendScript
	put "delete button 1 of me" into tSendScript
	
	send script tSendScript to tStack
	TestAssert "send script to object", \
		there is not a button 1 of tStack
end TestSendScript

-- What "do" runs has no end of the line behind its last statement, as a rule. (send script
-- did not compile there)
on TestSendScriptAsTheLastStatement
	local tStack
	create stack
	put it into tStack
	set the script of tStack to "on takes pWhat; set the cTook of me to pWhat; end takes"

	do "send script" && quote & "takes cat" & quote && "to" && tStack
	TestAssertIs "the only one that do runs", the cTook of tStack, "cat"

	do "get 1" & return & "send script" && quote & "takes dog" & quote && "to" && tStack
	TestAssertIs "the last line", the cTook of tStack, "dog"

	do "get 1; send script" && quote & "takes cow" & quote && "to" && tStack
	TestAssertIs "the last one in a line", the cTook of tStack, "cow"

	do "send script" && quote & "takes pig" & quote && "to" && tStack && "-- and a comment"
	TestAssertIs "with a comment", the cTook of tStack, "pig"

	do "send script" && quote & "takes hen" & quote && "to" && tStack & "; set the cAfter of" && tStack && "to the cTook of" && tStack
	TestAssertIs "with another one behind it", the cAfter of tStack, "hen"

	send "send script" && quote & "takes fox" & quote && "to me;" to tStack
	TestAssertIs "in a statement that is sent", the cTook of tStack, "fox"
end TestSendScriptAsTheLastStatement

on TestSendScriptEvaluation
	local tVar
	put "Something" into tVar
	
	local tStack
	create stack 
	put it into tStack
	set the script of tStack to "on setVar pValue; set the cVar of me to pValue; end setVar"
	-- tVar should be treated as UQL in target context
	send script "setVar tVar" to tStack
	TestAssert "send script param evaluated in target context", \
		the cVar of tStack is "tVar"
		
	-- tVar should be evaluated in the current context
	send "setVar tVar" to tStack
	TestAssert "send param evaluated in current context", \
		the cVar of tStack is "Something"
end TestSendScriptEvaluation

-- OXT-Beyond: the test library's own command. It lets through what is due and
-- what that sends in turn, and leaves what is for later
local sCame, sAgain

on __WaitingMessage pNumber
	put pNumber & comma after sCame
	if pNumber < 3 then send "__WaitingMessage" && (pNumber + 1) to me in 0 milliseconds
end __WaitingMessage

on __AgainAndAgain
	add 1 to sAgain
	send "__AgainAndAgain" to me in 0 milliseconds
end __AgainAndAgain

on __CancelMine
	local tLine
	repeat for each line tLine in the pendingMessages
		if item 3 of tLine is among the items of "__WaitingMessage,__AgainAndAgain" then cancel item 1 of tLine
	end repeat
end __CancelMine

on TestSendWaitingMessagesUntilNoneIsDue
	local tStart, tLater
	put empty into sCame
	send "__WaitingMessage 1" to me in 0 milliseconds
	send "__WaitingMessage 9" to me in 60 seconds
	put the result into tLater
	TestSendWaitingMessages
	TestAssert "what was due has come, and what it sent", sCame is "1,2,3,"
	TestAssert "what is for later waits still", MessageExists(tLater)
	__CancelMine

	-- one that sends itself again each time does not hold it for ever
	put 0 into sAgain
	send "__AgainAndAgain" to me in 0 milliseconds
	put the milliseconds into tStart
	TestSendWaitingMessages 200
	__CancelMine
	TestAssert "it gives up when its time is over", the milliseconds - tStart < 10000
	TestAssert "after it has let the message through", sAgain > 0
end TestSendWaitingMessagesUntilNoneIsDue
