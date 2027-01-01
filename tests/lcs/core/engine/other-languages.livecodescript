script "CoreEngineOtherLanguages"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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
"do ... as" in the languages of Windows. Windows 11 is to come with VBScript turned off
from 2027 on, and to lose it later. A script is then told "alternate language not found",
as LiveCode tells it, and VBScript is not among the alternateLanguages. JScript stays.

The engine has these languages only when it has windows, so the Windows builds run this
with them (--with-windows), and the job with Windows Server 2025 once more after it has
taken VBScript away (build-windows.yml).
*/

-- (A command that says nothing, so that the result is empty after it)
private command __SayNothing
end __SayNothing

private function __DoAs pScript, pLanguage
   __SayNothing
   do pScript as pLanguage
   return the result
end __DoAs

private command __NeedLanguages
   TestSkipIfNot "platform", "Win32"
   TestSkipIfNot "ui"
end __NeedLanguages

on TestJScript
   __NeedLanguages
   TestAssert "it is in the list", "JScript" is among the lines of the alternateLanguages
   TestAssertIs "what the script puts into result", __DoAs("result = 1 + 1", "JScript"), 2
   TestAssertIs "capitals do not matter", __DoAs("result = 1 + 1", "jscript"), 2
   TestAssertIs "JavaScript is another name of it", __DoAs("result = 1 + 1", "JavaScript"), 2
   TestAssertIs "a script without result", __DoAs("x = 1", "JScript"), empty
end TestJScript

-- The example that the dictionary gives for VBScript's CreateObject, word for word
on TestJScriptWithAnObjectOfWindows
   __NeedLanguages
   local tScript
   put "var tFiles = new ActiveXObject('Scripting.FileSystemObject');" & return & \
        "result = tFiles.GetFileName('C:\\folder\\name.txt');" into tScript
   TestAssertIs "GetFileName", __DoAs(tScript, "JScript"), "name.txt"
end TestJScriptWithAnObjectOfWindows

-- As in LiveCode 9.6.3: a mistake in the script leaves the result empty
on TestAMistakeInTheScript
   __NeedLanguages
   TestAssertIs "it cannot be read", __DoAs("result = = (", "JScript"), empty
   TestAssertIs "it stops before its end", __DoAs("result = 1; noSuchThing.go()", "JScript"), empty
end TestAMistakeInTheScript

on TestVBScriptWhetherWindowsHasItOrNot
   __NeedLanguages
   local tResult
   put __DoAs("result = 1 + 1", "VBScript") into tResult
   if "VBScript" is among the lines of the alternateLanguages then
      TestDiagnostic "this Windows has VBScript"
      TestAssertIs "VBScript", tResult, 2
   else
      TestDiagnostic "this Windows has no VBScript"
      TestAssertIs "no VBScript", tResult, "alternate language not found"
   end if
end TestVBScriptWhetherWindowsHasItOrNot

on TestALanguageThatWindowsDoesNotHave
   __NeedLanguages
   TestAssertIs "do", __DoAs("result = 1 + 1", "no such language"), "alternate language not found"
   TestAssertIs "it is not in the list", "no such language" is among the lines of the alternateLanguages, false
end TestALanguageThatWindowsDoesNotHave
