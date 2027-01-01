script "CoreEngineHandlerAliases"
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
A line between the handlers of a script gives them other names, so that a library whose
handlers get new names goes on answering to the old ones:

   alias "rev*" for "oxt*"
   alias "revCopyFile" for "oxtCopyFile"

An engine without it leaves the line out, as every line there that declares nothing.
*/

local sLog

on TestSetup
   create button "Library"
   create button "Test"
end TestSetup

on TestTeardown
   delete button "Test"
   delete button "Library"
end TestTeardown

-- what the handlers of the scripts under test report
command aliasLog pWhat
   put pWhat & comma after sLog
end aliasLog

-- pLines, one of them a line, with a quote for each '
private function _Script pLines
   replace "'" with quote in pLines
   replace ";;" with return in pLines
   return pLines
end _Script

on TestTheOldNameOfACommand
   local tValue
   set the script of button "Library" to _Script("alias 'rev*' for 'oxt*';;" & \
         "command oxtOne @pValue, pOther;;put pValue && pOther && the paramCount into pValue;;return 'done';;end oxtOne;;" & \
         "command oxtOther;;return param(0) && the params;;end oxtOther")
   put "a" into tValue
   dispatch "revOne" to button "Library" with tValue, "b"
   TestAssertIs "it is handled, with its result", it && the result, "handled done"
   TestAssertIs "and changes its caller's variable", tValue, "a b 2"
   send "REVOTHER" to button "Library"
   TestAssertIs "in any case of letters", the result, "oxtOther oxtOther "
   dispatch "oxtOther" to button "Library"
   TestAssertIs "and the new name is there", it, "handled"
end TestTheOldNameOfACommand

on TestTheOldNameOfAFunction
   set the script of button "Library" to _Script("alias 'rev*' for 'oxt*';;" & \
         "function oxtTwo pValue;;return pValue & pValue;;end oxtTwo")
   dispatch function "revTwo" to button "Library" with "ab"
   TestAssertIs "dispatch", the result, "abab"
   TestAssertIs "value", value("revTwo(12)", button "Library"), "1212"
   TestAssertIs "of the new name", value("oxtTwo(12)", button "Library"), "1212"
   -- a command is not a function
   dispatch "revTwo" to button "Library"
   TestAssertIs "but no command", it, "unhandled"
end TestTheOldNameOfAFunction

on TestTheOldNameInItsOwnScript
   set the script of button "Library" to _Script("alias 'rev*' for 'oxt*';;" & \
         "command oxtOne pValue;;return revTwo(pValue);;end oxtOne;;function oxtTwo pValue;;return pValue + 1;;end oxtTwo")
   dispatch "revOne" to button "Library" with 4
   TestAssertIs "a script calls its own handler by the old name", the result, 5
end TestTheOldNameInItsOwnScript

on TestOldNamesOfPropertyHandlers
   set the script of button "Library" to _Script("alias 'rev*' for 'oxt*';;" & \
         "getProp oxtThree;;return 'got';;end oxtThree;;setProp oxtThree pValue;;aliasLog 'set' && pValue;;end oxtThree")
   put empty into sLog
   TestAssertIs "getProp", the revThree of button "Library", "got"
   set the revThree of button "Library" to "5"
   TestAssertIs "setProp", sLog, "set 5,"
end TestOldNamesOfPropertyHandlers

on TestOldNamesInABehavior
   set the script of button "Library" to _Script("alias 'rev*' for 'oxt*';;local sCount;;" & \
         "command oxtOne;;add 1 to sCount;;return sCount;;end oxtOne;;" & \
         "before oxtFour;;aliasLog 'before';;end oxtFour;;after oxtFour;;aliasLog 'after';;end oxtFour")
   set the behavior of button "Test" to the long id of button "Library"
   set the script of button "Test" to _Script("on revFour;;aliasLog 'own';;end revFour")
   dispatch "revOne" to button "Test"
   dispatch "revOne" to button "Test"
   TestAssertIs "with the variables of the object that uses it", the result, 2
   dispatch "revOne" to button "Library"
   TestAssertIs "   and not those of the behavior", the result, 1
   put empty into sLog
   dispatch "revFour" to button "Test"
   TestAssertIs "before and after", sLog, "before,own,after,"
   set the behavior of button "Test" to empty
end TestOldNamesInABehavior

on TestAPrivateHandlerHasNoOtherName
   set the script of button "Library" to _Script("alias 'rev*' for 'oxt*';;" & \
         "private command oxtOne;;return 1;;end oxtOne;;command oxtFive;;revOne;;end oxtFive")
   dispatch "revOne" to button "Library"
   TestAssertIs "from outside", it, "unhandled"
   try
      dispatch "revFive" to button "Library"
      get "no error"
   catch tError
      get "error"
   end try
   TestAssertIs "from its own script", it, "error"
end TestAPrivateHandlerHasNoOtherName

on TestAHandlerOfThatNameComesFirst
   set the script of button "Library" to _Script("alias 'rev*' for 'oxt*';;" & \
         "command oxtOne;;return 'new';;end oxtOne;;command revOne;;return 'old';;end revOne")
   dispatch "revOne" to button "Library"
   TestAssertIs "in the same script", the result, "old"
   dispatch "oxtOne" to button "Library"
   TestAssertIs "   and the other one by its name", the result, "new"
end TestAHandlerOfThatNameComesFirst

on TestAlongTheMessagePath
   -- a stack in use with the new name, and a script that has a handler of its own
   local tStack
   put "alias test library" into tStack
   create invisible stack tStack
   set the script of stack tStack to _Script("alias 'rev*' for 'oxt*';;" & \
         "command oxtOne pValue;;return 'library' && pValue;;end oxtOne;;function oxtTwo;;return 'library';;end oxtTwo")
   set the defaultStack to the short name of me
   start using stack tStack
   set the script of button "Test" to _Script("command callIt;;revOne 1;;return the result && revTwo();;end callIt")
   dispatch "callIt" to button "Test"
   TestAssertIs "a stack in use", the result, "library 1 library"

   -- the old name, taken by a script before it and passed on
   set the script of button "Test" to _Script("command callIt;;revOne 1;;return the result && revTwo();;end callIt;;" & \
         "command revOne pValue;;aliasLog 'own';;pass revOne;;end revOne")
   put empty into sLog
   dispatch "callIt" to button "Test"
   TestAssertIs "taken and passed on", sLog && the result, "own, library 1 library"

   -- a handler of the new name that calls the old one: what was written around a
   -- library before it had the new names. It has no other name, so it does not call itself
   set the script of button "Test" to _Script("command callIt;;oxtOne 1;;return the result;;end callIt;;" & \
         "command oxtOne pValue;;revOne pValue + 1;;return 'own' && the result;;end oxtOne")
   dispatch "callIt" to button "Test"
   TestAssertIs "a wrapper of the new name", the result, "own library 2"

   stop using stack tStack
   dispatch "revOne" to button "Test"
   TestAssertIs "not in use any more", it, "unhandled"
   delete stack tStack
end TestAlongTheMessagePath

on TestOneNameForOneHandler
   set the script of button "Library" to _Script("alias 'goodbye' for 'farewell';;alias 'so long' for 'farewell';;" & \
         "command farewell;;return 'yes';;end farewell;;command farewellAll;;end farewellAll")
   dispatch "goodbye" to button "Library"
   TestAssertIs "the other name", the result, "yes"
   dispatch "goodbyeAll" to button "Library"
   TestAssertIs "is of that handler alone", it, "unhandled"
end TestOneNameForOneHandler

-- What the script editor finds a handler by
on TestTheDescriptionOfTheScript
   local tDescription
   set the script of button "Library" to _Script("alias 'rev*' for 'oxt*';;alias 'other' for 'oxtOne';;" & \
         "command oxtOne;;end oxtOne;;private command oxtTwo;;end oxtTwo;;function oxtThree;;end oxtThree;;command revFour;;end revFour;;command oxtFour;;end oxtFour")
   put the revScriptDescription of button "Library" into tDescription
   TestAssertIs "each name that is not a handler's own", tDescription["aliases"]["revOne"], "oxtOne"
   TestAssertIs "   of a function", tDescription["aliases"]["REVTHREE"], "oxtThree"
   TestAssertIs "   and of one handler alone", tDescription["aliases"]["other"], "oxtOne"
   TestAssertIs "but for private handlers and names that there are", the number of elements of tDescription["aliases"], 3
   TestAssertIs "and the handlers have the names they are written with", tDescription["handlers"]["revOne"], empty
   put the effective revScriptDescription of button "Library" into tDescription
   TestAssertIs "along the message path", tDescription[1]["description"]["aliases"]["revOne"], "oxtOne"
   set the script of button "Library" to _Script("command oxtOne;;end oxtOne")
   put the revScriptDescription of button "Library" into tDescription
   TestAssertIs "a script without such a line has none", "aliases" is among the keys of tDescription, false
end TestTheDescriptionOfTheScript

on TestTheScriptIsSetAgain
   set the script of button "Library" to _Script("alias 'rev*' for 'oxt*';;command oxtOne;;end oxtOne")
   dispatch "revOne" to button "Library"
   TestAssertIs "with the line", it, "handled"
   set the script of button "Library" to _Script("command oxtOne;;end oxtOne")
   dispatch "revOne" to button "Library"
   TestAssertIs "without it", it, "unhandled"
end TestTheScriptIsSetAgain

on TestTheLineAfterTheHandlers
   set the script of button "Library" to _Script("command oxtOne;;end oxtOne;;ALIAS 'rev*' FOR 'oxt*' -- the old names")
   dispatch "revOne" to button "Library"
   TestAssertIs "it may stand anywhere between them", it, "handled"
end TestTheLineAfterTheHandlers

-- Each of these compiled before there was such a line, and did nothing
on TestLinesThatAreNoAlias
   local tLine
   set the itemDelimiter to "/"
   repeat for each item tLine in "alias/alias 'rev*'/alias 'rev*' for/alias 'rev*' for oxtOne/alias 'rev*' to 'oxt*'/" & \
         "alias 'rev*' for 'oxt'/alias 'rev' for 'oxt*'/alias '' for ''/alias '*' for '*'/alias '*' for 'oxt*'/" & \
         "alias rev for oxt/alias 'rev*/alias (/alias 'rev*' for 'oxt*/alias revOne for oxtOne/" & \
         "an alias 'rev*' for 'oxt*'/alias 'rev*' for 'oxt*' too/alias 'revOne' 'oxtOne'"
      set the script of button "Library" to _Script(tLine & ";;command oxtOne;;return 7;;end oxtOne")
      TestAssertIs "it compiles:" && tLine, the result, empty
      dispatch "oxtOne" to button "Library"
      TestAssertIs "   and the handler is there", the result, 7
      dispatch "revOne" to button "Library"
      TestAssertIs "   with its name alone", it, "unhandled"
   end repeat
end TestLinesThatAreNoAlias
