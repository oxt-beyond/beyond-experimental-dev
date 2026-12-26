script "TestComponents"
-- OXT-Beyond Experimental: tests of the components a Core download leaves
-- out (ide/Toolset/libraries/oxtcomponents.livecodescript, the library of
-- Tools > Components...): that the release's list of components is read
-- only as the release tools write it, that a download is used only when
-- it is the listed bytes, that a pack is read whole before anything of it
-- is written and writes only into its own folder, that a runtime is
-- removed only when it was added here, that an extension pack installs
-- its packages in order, that several are installed at once with what
-- they need first and past one that fails, and that a stack which calls
-- missing extensions is told of once, with Install All installing them;
-- that what each component is, and its links, are read only as the
-- release tools write them; and that a part of the IDE built on xTalk
-- Suite extensions is told what is missing and offered it.
--
-- The files are tests/lcs-input-files/components, which
-- tools/ci/tests/test_components_ide.py holds to what tools/oxt/components.py
-- makes now. The IDE's handlers that the library calls are stood in for
-- by a stack of this test's (kStub), over folders of the test's own, so
-- nothing of the user's is touched. The window is run by the IDE tour's
-- step components (tools/ci/ui-tour.livecodescript).

constant kVersion = "1.2.3-experimental.4"
constant kStub = "TestComponentsIDE"

local sLib, sFound, sFolder, sFixtures, sRoot, sProgram, sUser, sTools

on TestSetup
   local tStub
   TestSkipIfNot "ide"
   TestLoadExternal "revzip"
   put there is a stack "oxtComponents" into sFound
   put TestGetIDERepositoryPath() & "/Toolset/libraries/oxtcomponents.livecodescript" into sLib
   put TestGetInputFile("components") into sFixtures
   put the tempName & "-components" into sFolder
   put sFolder & "/runtime-packs" into sRoot
   put sFolder & "/program-runtime" into sProgram
   put sFolder & "/user-extensions" into sUser
   put sFolder & "/tools" into sTools
   create folder sFolder
   create folder sRoot
   create folder sProgram
   create folder sUser
   create folder sTools
   create folder sTools & "/Extensions"
   put url ("binfile:" & sFixtures & "/XTALK-COMPONENTS.txt") into url ("binfile:" & sTools & "/Extensions/XTALK-COMPONENTS.txt")

   -- The IDE's handlers the library calls: the folders of this test, and
   -- an Extension Manager that keeps what it installs in cInstalled
   put "function revEnvironmentToolsPath" & return & "return the cTools of me" & return & "end revEnvironmentToolsPath" & return & \
         "function revEnvironmentRuntimePath" & return & "return the cProgram of me" & return & "end revEnvironmentRuntimePath" & return & \
         "function revEnvironmentUserRuntimePackPath" & return & "return the cRoot of me" & return & "end revEnvironmentUserRuntimePackPath" & return & \
         "function revEnvironmentIsWeb" & return & "return false" & return & "end revEnvironmentIsWeb" & return & \
         "function revIDESpecialFolderPath pWhat" & return & "if pWhat is `user extensions` then return the cUser of me" & return & \
         "if pWhat is `Toolset` then return the cToolset of me" & return & \
         "return empty" & return & "end revIDESpecialFolderPath" & return & \
         "function revIDEExtensions" & return & "local tOut, tId" & return & \
         "repeat for each item tId in the cInstalled of me" & return & \
         "put `installed` into tOut[tId][`status`]" & return & \
         "put the cVersion[tId] of me into tOut[tId][`version`]" & return & \
         "put the cUser of me & `/` & tId into tOut[tId][`install_path`]" & return & \
         "end repeat" & return & "return tOut" & return & "end revIDEExtensions" & return & \
         "command revIDEExtensionInstall pFile" & return & "local tName" & return & \
         "if there is no file pFile then exit revIDEExtensionInstall" & return & \
         "set the itemDelimiter to `/`" & return & "put the last item of pFile into tName" & return & \
         "set the cLog of me to the cLog of me & tName & comma" & return & \
         "set the itemDelimiter to `.`" & return & "put item 1 to -2 of tName into tName" & return & \
         "set the cInstalled of me to the cInstalled of me & tName & comma" & return & \
         "end revIDEExtensionInstall" & return & \
         "command revIDEExtensionUninstall pId" & return & "local tAll" & return & \
         "put the cInstalled of me into tAll" & return & \
         "replace (comma & pId & comma) with comma in tAll" & return & \
         "if tAll begins with (pId & comma) then delete char 1 to (the number of chars of pId + 1) of tAll" & return & \
         "set the cInstalled of me to tAll" & return & "end revIDEExtensionUninstall" & return & \
         "function revIDEKitDialog pSpec, @rChoice" & return & \
         "set the cAsked of me to the cAsked of me & pSpec[`heading`] & return" & return & \
         "set the cButtons of me to pSpec[`buttons`]" & return & \
         "set the cSub of me to pSpec[`subheading`]" & return & \
         "set the cText of me to pSpec[`text`]" & return & \
         "put `Not Now` into rChoice" & return & \
         "if the cAnswer of me is not empty then put the cAnswer of me into rChoice" & return & \
         "return true" & return & "end revIDEKitDialog" & return & \
         "on oxtComponentsStep pNumber, pCount, pTitle, pSize" & return & \
         "set the cSteps of me to the cSteps of me & pNumber & `/` & pCount && pTitle & comma" & return & \
         "if the cReenter of me is true then" & return & \
         "set the cReenter of me to false" & return & \
         "local tOut" & return & "put oxtComponentsInstallAll(empty, `alphaxt`, empty, empty) into tOut" & return & \
         "set the cReentered of me to tOut[`problem`]" & return & \
         "end if" & return & "end oxtComponentsStep" & return into tStub
   replace "`" with quote in tStub
   if there is a stack kStub then
      delete stack kStub
   end if
   reset the templateStack
   create invisible stack kStub
   set the script of stack kStub to tStub
   set the cTools of stack kStub to sTools
   set the cProgram of stack kStub to sProgram
   set the cRoot of stack kStub to sRoot
   set the cUser of stack kStub to sUser
   set the cInstalled of stack kStub to empty
   set the customProperties["cVersion"] of stack kStub to empty
   set the cLog of stack kStub to empty
   set the cAsked of stack kStub to empty
   set the cToolset of stack kStub to empty
   set the cAnswer of stack kStub to empty
   set the cSteps of stack kStub to empty
   start using stack kStub
   start using stack sLib
   oxtComponentsForget
   oxtComponentsSetSite empty
end TestSetup

on TestTeardown
   local tName
   -- (the window of Install All, when it is this test's)
   if there is a stack "revComponentsProgress" and the filename of stack "revComponentsProgress" begins with sFolder then
      delete stack "revComponentsProgress"
   end if
   repeat for each item tName in "TestComponentsSample,TestComponentsSub"
      if there is a stack tName then
         lock messages
         delete stack tName
         unlock messages
      end if
   end repeat
   if there is a stack "oxtComponents" then
      oxtComponentsSetSite empty
      oxtComponentsForget
      stop using stack "oxtComponents"
      if sFound is not true then
         delete stack "oxtComponents"
      end if
   end if
   if there is a stack kStub then
      stop using stack kStub
      delete stack kStub
   end if
   __RemoveFolder sFolder
end TestTeardown

private command __RemoveFolder pFolder
   local tName
   if pFolder is empty or there is no folder pFolder then
      exit __RemoveFolder
   end if
   repeat for each line tName in files(pFolder)
      delete file (pFolder & slash & tName)
   end repeat
   repeat for each line tName in folders(pFolder)
      if tName is not "." and tName is not ".." then
         __RemoveFolder pFolder & slash & tName
      end if
   end repeat
   delete folder pFolder
end __RemoveFolder

--------------------------------------------------------------------------------
-- Helpers

private function __Index
   return oxtComponentsParseIndex(__IndexText(), kVersion)
end __Index

private function __IndexText
   return textDecode(url ("binfile:" & sFixtures & "/" & oxtComponentsIndexName(kVersion)), "utf-8")
end __IndexText

private function __Problem pText, pVersion
   local tIndex
   put oxtComponentsParseIndex(pText, pVersion) into tIndex
   return tIndex["problem"]
end __Problem

private function __Entry pId
   return oxtComponentsEntry(__Index(), pId)
end __Entry

private function __Pack pKind, pId
   return sFixtures & "/" & oxtComponentsPackName(kVersion, pKind, pId)
end __Pack

private function __Read pFile
   return url ("binfile:" & pFile)
end __Read

private function __Installed
   return the cInstalled of stack kStub
end __Installed

--------------------------------------------------------------------------------
-- The release's list of components

on TestIndex
   local tIndex, tText
   put __Index() into tIndex
   TestAssert "the list is read", tIndex["problem"] is empty
   TestDiagnostic tIndex["problem"]
   TestAssert "every component", tIndex["count"] is 9
   TestAssert "its version", tIndex["version"] is kVersion
   TestAssert "a runtime", tIndex[3]["kind"] is "runtime" and tIndex[3]["id"] is "linux-x86-64" \
         and tIndex[3]["title"] is "Linux (64-bit)" and tIndex[3]["contents"] is "Linux/x86-64"
   TestAssert "its file", tIndex[3]["file"] is oxtComponentsPackName(kVersion, "runtime", "linux-x86-64")
   TestAssert "its size", tIndex[3]["size"] is the number of bytes of __Read(__Pack("runtime", "linux-x86-64"))
   TestAssert "an extension member", tIndex[8]["kind"] is "extension" and tIndex[8]["id"] is "alphaxt" \
         and tIndex[8]["contents"] is "org.example.library.alpha,alphaHelpers" and tIndex[8]["requires"] is empty
   TestAssert "what a member needs", tIndex[9]["requires"] is "alphaxt"
   TestAssert "an entry by id", oxtComponentsEntry(tIndex, "web") is an array
   TestAssert "no such entry", oxtComponentsEntry(tIndex, "macos") is empty
   TestAssert "what a runtime is", tIndex[3]["about"] begins with "Builds applications for 64-bit Linux" \
         and tIndex[3]["home"] is empty and tIndex[3]["docs"] is empty
   TestAssert "what a member is", tIndex[8]["about"] is "Alpha does the first things."
   TestAssert "its repository", tIndex[8]["home"] is "https://github.com/SethMorrowSoftware/AlphaXT"
   TestAssert "its documentation", tIndex[8]["docs"] is \
         "https://github.com/SethMorrowSoftware/AlphaXT/blob/main/docs/getting-started.md"

   put __IndexText() into tText
   TestAssert "another version's list", __Problem(tText, "9.9.9") contains "9.9.9"
   replace "runtime-web.zip" with "runtime-web2.zip" in tText
   TestAssert "a file named otherwise", __Problem(tText, kVersion) contains "file"
   put __IndexText() into tText
   replace (tab & "Emscripten/js") with (tab & "../js") in tText
   TestAssert "a runtime in another folder", __Problem(tText, kVersion) is not empty
   put __IndexText() into tText
   replace ("format" & tab & "1") with ("format" & tab & "2") in tText
   TestAssert "another format", __Problem(tText, kVersion) is not empty
   put __IndexText() into tText
   put tText & return & line -1 of tText into tText
   TestAssert "a component twice", __Problem(tText, kVersion) contains "twice"
   put __IndexText() into tText
   set the itemDelimiter to tab
   put "zz" & char 3 to -1 of item 6 of line -1 of tText into item 6 of line -1 of tText
   set the itemDelimiter to comma
   TestAssert "a SHA-256 that is none", __Problem(tText, kVersion) is not empty
   TestAssert "an empty list", __Problem(empty, kVersion) is not empty
   put __IndexText() into tText
   replace numToCodepoint(10) with numToCodepoint(13) & numToCodepoint(10) in tText
   TestAssert "a list with CR LF lines is read", __Problem(tText, kVersion) is empty

   -- an older release's list, of eight fields a line, is read as before
   put oxtComponentsParseIndex(__EightFields(__IndexText()), kVersion) into tIndex
   TestDiagnostic tIndex["problem"]
   TestAssert "a list of eight fields", tIndex["problem"] is empty and tIndex["count"] is 9 \
         and tIndex[9]["requires"] is "alphaxt" and tIndex[9]["about"] is empty and tIndex[9]["home"] is empty

   -- what a component is, and its links, as the release tools write them
   put __IndexText() into tText
   replace (tab & "https://github.com/SethMorrowSoftware/AlphaXT" & tab) with (tab & "https://example.com/AlphaXT" & tab) in tText
   TestAssert "a link to another site", __Problem(tText, kVersion) contains "home"
   put __IndexText() into tText
   replace "/AlphaXT/blob/main/docs/" with "/AlphaXT/../../other/docs/" in tText
   TestAssert "a link that climbs out", __Problem(tText, kVersion) contains "docs"
   put __IndexText() into tText
   replace "Alpha does the first things." with ("Alpha does " & numToCodepoint(233) & " things.") in tText
   TestAssert "what it is, in ASCII", __Problem(tText, kVersion) contains "about"
   put __IndexText() into tText
   replace "Alpha does the first things." with (char 1 to 401 of __Repeat("Alpha. ", 60)) in tText
   TestAssert "what it is, in 400 characters at most", __Problem(tText, kVersion) contains "about"
   put __IndexText() into tText
   replace "Alpha does the first things." with (char 1 to 400 of __Repeat("Alpha. ", 60)) in tText
   TestAssert "just 400 characters", __Problem(tText, kVersion) is empty
   -- the versions of a member's extensions, one an extension
   put __Index() into tIndex
   TestAssert "a member's versions", tIndex[8]["versions"] is "1.0.0,2.1.0"
   TestAssert "a runtime has none", tIndex[3]["versions"] is empty
   put __IndexText() into tText
   replace (tab & "1.0.0,2.1.0") with (tab & "1.0.0") in tText
   TestAssert "a version for each extension", __Problem(tText, kVersion) contains "versions"
   put __IndexText() into tText
   replace (tab & "1.0.0,2.1.0") with (tab & "1.0.0,2.1 0") in tText
   TestAssert "a version as the release tools write one", __Problem(tText, kVersion) contains "versions"
   put __IndexText() into tText
   set the itemDelimiter to tab
   put tab & "x" after line -1 of tText
   set the itemDelimiter to comma
   TestAssert "a thirteenth field", __Problem(tText, kVersion) contains "fields"
   -- a list of eleven fields, as 0.2.8-experimental.4's, is read as before
   put __IndexText() into tText
   replace (tab & "1.0.0,2.1.0") with empty in tText
   put oxtComponentsParseIndex(tText, kVersion) into tIndex
   TestAssert "a list of eleven fields", tIndex["problem"] is empty and tIndex[8]["versions"] is empty \
         and tIndex[8]["docs"] ends with "getting-started.md"
end TestIndex

-- pText with every component line cut to its first eight fields, as
-- releases before 0.2.8-experimental.3 wrote them
private function __EightFields pText
   local tLine, tOut
   set the itemDelimiter to tab
   repeat for each line tLine in pText
      if item 1 of tLine is "runtime" or item 1 of tLine is "extension" then
         put item 1 to 8 of tLine into tLine
      end if
      put tLine & return after tOut
   end repeat
   return tOut
end __EightFields

private function __Repeat pText, pTimes
   local tOut
   repeat pTimes times
      put pText after tOut
   end repeat
   return tOut
end __Repeat

-- The links the Components window opens
on TestIsLink
   TestAssert "none", oxtComponentsIsLink(empty)
   TestAssert "a repository", oxtComponentsIsLink("https://github.com/SethMorrowSoftware/SodiumXT")
   TestAssert "its documentation", oxtComponentsIsLink("https://github.com/SethMorrowSoftware/OnionXT/blob/main/docs/10-usage-guide.md")
   TestAssert "not over plain HTTP", not oxtComponentsIsLink("http://github.com/SethMorrowSoftware/SodiumXT")
   TestAssert "not another owner's", not oxtComponentsIsLink("https://github.com/someone/SodiumXT")
   TestAssert "not another site", not oxtComponentsIsLink("https://github.com.example.com/SethMorrowSoftware/SodiumXT")
   TestAssert "not one that climbs out", not oxtComponentsIsLink("https://github.com/SethMorrowSoftware/X/../../someone/y")
   TestAssert "not with a query", not oxtComponentsIsLink("https://github.com/SethMorrowSoftware/X?tab=readme")
   TestAssert "not a script", not oxtComponentsIsLink("javascript:alert(1)")
   TestAssert "not a file", not oxtComponentsIsLink("file:///etc/passwd")
   TestAssert "not the owner alone", not oxtComponentsIsLink("https://github.com/SethMorrowSoftware/")
end TestIsLink

on TestCheck
   local tEntry, tData
   put __Entry("linux-x86-64") into tEntry
   put __Read(__Pack("runtime", "linux-x86-64")) into tData
   TestAssert "the listed bytes", oxtComponentsCheck(tData, tEntry) is empty
   put "x" into byte 40 of tData
   TestAssert "a byte changed", oxtComponentsCheck(tData, tEntry) contains "SHA-256"
   TestAssert "fewer bytes", oxtComponentsCheck(byte 1 to 10 of tData, tEntry) contains "size"
end TestCheck

on TestPackInfo
   local tInfo
   put oxtComponentsPackInfo(__Pack("runtime", "linux-x86-64")) into tInfo
   TestAssert "a runtime pack", tInfo["kind"] is "runtime" and tInfo["id"] is "linux-x86-64" and tInfo["version"] is kVersion
   TestDiagnostic tInfo["problem"]
   put oxtComponentsPackInfo(__Pack("extension", "alphaxt")) into tInfo
   TestAssert "an extension pack", tInfo["kind"] is "extension" and tInfo["id"] is "alphaxt"
   put oxtComponentsPackInfo(sFixtures & "/XTALK-COMPONENTS.txt") into tInfo
   TestAssert "not a zip", tInfo["problem"] is not empty
   put oxtComponentsPackInfo(sFolder & "/no-such.zip") into tInfo
   TestAssert "no file", tInfo["problem"] is not empty
end TestPackInfo

--------------------------------------------------------------------------------
-- Runtimes

on TestRuntimeInstall
   local tEntry, tMode
   put __Entry("linux-x86-64") into tEntry
   TestAssert "not here yet", oxtComponentsRuntimeState("linux-x86-64", sRoot, sProgram) is "missing"
   oxtComponentsInstallRuntime __Pack("runtime", "linux-x86-64"), tEntry, kVersion, sRoot
   TestAssert "installed", the result is empty
   TestDiagnostic the result
   TestAssert "its engine", __Read(sRoot & "/Linux/x86-64/Standalone") is "lin64-engine"
   TestAssert "its externals", __Read(sRoot & "/Linux/x86-64/Externals/revxml.so") is "xml-so"
   TestAssert "its licences", __Read(sRoot & "/Linux/x86-64/Licenses/LICENSE") begins with "the text of LICENSE" \
         and __Read(sRoot & "/Linux/x86-64/Licenses/Open Source Licenses.txt") begins with "the text of Open Source"
   if the platform is not "Win32" then
      if the platform is "MacOS" then
         put shell("stat -f %Lp" && quote & sRoot & "/Linux/x86-64/Standalone" & quote) into tMode
      else
         put shell("stat -c %a" && quote & sRoot & "/Linux/x86-64/Standalone" & quote) into tMode
      end if
      TestAssert "its engine can run", word 1 of tMode is "755"
      TestDiagnostic tMode
   end if
   TestAssert "recorded", there is a file (sRoot & "/_components/linux-x86-64.txt")
   TestAssert "nothing left over", there is no folder (sRoot & "/_components/staging")
   TestAssert "added", oxtComponentsRuntimeState("linux-x86-64", sRoot, sProgram) is "added"
   TestAssert "added, where the IDE looks", oxtComponentsRuntimeState("linux-x86-64") is "added"

   oxtComponentsInstallRuntime __Pack("runtime", "linux-x86-64"), tEntry, kVersion, sRoot
   TestAssert "installed again, over itself", the result is empty
   TestAssert "still its engine", __Read(sRoot & "/Linux/x86-64/Standalone") is "lin64-engine"

   oxtComponentsInstallRuntime __Pack("runtime", "linux-x86-64"), __Entry("windows-x86-64"), kVersion, sRoot
   TestAssert "not as another component", the result contains "another component"
   oxtComponentsInstallRuntime __Pack("runtime", "linux-x86-64"), tEntry, "9.9.9", sRoot
   TestAssert "not for another version", the result contains "9.9.9"
   oxtComponentsInstallRuntime __Pack("extension", "alphaxt"), empty, kVersion, sRoot
   TestAssert "an extension pack is not a runtime", the result contains "extension"
end TestRuntimeInstall

on TestRuntimeOwnFolderOnly
   oxtComponentsInstallRuntime sFixtures & "/climbing.zip", empty, kVersion, sRoot
   TestAssert "a path that climbs out is refused", the result contains "path"
   TestDiagnostic the result
   TestAssert "nothing escaped", there is no file (sFolder & "/escaped.txt") and there is no file (sRoot & "/escaped.txt") \
         and there is no file (sFixtures & "/escaped.txt")
   TestAssert "nothing installed", there is no folder (sRoot & "/Linux")
end TestRuntimeOwnFolderOnly

on TestRuntimeNotAddedHere
   -- a runtime folder that this window did not add is left as it is
   create folder sRoot & "/Windows"
   create folder sRoot & "/Windows/x86-32"
   put "mine" into url ("binfile:" & sRoot & "/Windows/x86-32/Standalone")
   oxtComponentsInstallRuntime __Pack("runtime", "windows-x86-32"), empty, kVersion, sRoot
   TestAssert "not installed over it", the result contains "not added here"
   TestAssert "it is kept", __Read(sRoot & "/Windows/x86-32/Standalone") is "mine"
   oxtComponentsRemoveRuntime "windows-x86-32", sRoot
   TestAssert "not removed", the result contains "not added"
   TestAssert "still kept", __Read(sRoot & "/Windows/x86-32/Standalone") is "mine"
end TestRuntimeNotAddedHere

on TestRuntimeTwoDeep
   oxtComponentsInstallRuntime __Pack("runtime", "web"), __Entry("web"), kVersion, sRoot
   TestAssert "the web runtime", the result is empty and there is a file (sRoot & "/Emscripten/js/standalone-community-9.js")
   TestAssert "the web runtime is added", oxtComponentsRuntimeState("web", sRoot, sProgram) is "added"
   -- the program's own comes first
   create folder sProgram & "/Emscripten"
   create folder sProgram & "/Emscripten/js"
   put "x" into url ("binfile:" & sProgram & "/Emscripten/js/standalone-community-9.js")
   TestAssert "part of the program", oxtComponentsRuntimeState("web", sRoot, sProgram) is "program"
   oxtComponentsRemoveRuntime "web", sRoot
   TestAssert "removed", the result is empty
   TestAssert "its folders are gone", there is no folder (sRoot & "/Emscripten")
   TestAssert "the program's is kept", there is a file (sProgram & "/Emscripten/js/standalone-community-9.js")
end TestRuntimeTwoDeep

on TestRuntimeRemove
   oxtComponentsInstallRuntime __Pack("runtime", "linux-x86-64"), __Entry("linux-x86-64"), kVersion, sRoot
   oxtComponentsInstallRuntime __Pack("runtime", "linux-x86-32"), __Entry("linux-x86-32"), kVersion, sRoot
   oxtComponentsRemoveRuntime "linux-x86-64", sRoot
   TestAssert "removed", the result is empty
   TestDiagnostic the result
   TestAssert "its folder is gone", there is no folder (sRoot & "/Linux/x86-64")
   TestAssert "the other is kept", there is a file (sRoot & "/Linux/x86-32/Standalone")
   TestAssert "its record is gone", there is no file (sRoot & "/_components/linux-x86-64.txt")
   TestAssert "not here", oxtComponentsRuntimeState("linux-x86-64", sRoot, sProgram) is "missing"
   oxtComponentsRemoveRuntime "linux-x86-64", sRoot
   TestAssert "not removed twice", the result begins with "error:"
   oxtComponentsRemoveRuntime "linux-x86-32", sRoot
   TestAssert "the last one removed", the result is empty and there is no folder (sRoot & "/Linux")
end TestRuntimeRemove

on TestRuntimeTitleFor
   TestAssert "the program's", oxtComponentsRuntimeTitleFor(sProgram & "/Linux/x86-64/Standalone") is "Linux (64-bit)"
   TestAssert "one added", oxtComponentsRuntimeTitleFor(sRoot & "/Windows/x86-32/Standalone") is "Windows (32-bit)"
   TestAssert "one two deep", oxtComponentsRuntimeTitleFor(sRoot & "/Emscripten/js/standalone-community-9.js") is "Web (HTML5)"
   TestAssert "no runtime of the list", oxtComponentsRuntimeTitleFor("/somewhere/else/Standalone") is empty
   TestAssert "a Mac one is no component", oxtComponentsRuntimeTitleFor(sProgram & "/Mac OS X/arm64/Standalone") is empty
end TestRuntimeTitleFor

--------------------------------------------------------------------------------
-- Extensions

on TestExtensions
   local tEntry
   put __Entry("alphaxt") into tEntry
   TestAssert "not here yet", oxtComponentsExtensionState(tEntry) is "missing"
   oxtComponentsInstallExtensions __Pack("extension", "alphaxt"), tEntry, kVersion
   TestAssert "installed", the result is empty
   TestDiagnostic the result
   TestAssert "in the order the pack gives", the cLog of stack kStub is "org.example.library.alpha.lce,alphaHelpers.lce,"
   TestAssert "added", oxtComponentsExtensionState(tEntry) is "added"
   TestAssert "nothing left over", there is no folder (specialFolderPath("temporary") & "/OXT-Beyond Components")

   oxtComponentsInstallExtensions sFixtures & "/extra.zip", empty, kVersion
   TestAssert "a pack with another file is refused", the result contains "other files"
   oxtComponentsInstallExtensions __Pack("extension", "alphaxt"), __Entry("betaxt"), kVersion
   TestAssert "not as another component", the result contains "another component"
   oxtComponentsInstallExtensions __Pack("extension", "alphaxt"), tEntry, "9.9.9"
   TestAssert "not for another version", the result contains "9.9.9"
   oxtComponentsInstallExtensions __Pack("runtime", "web"), empty, kVersion
   TestAssert "a runtime pack is not an extension", the result contains "runtime"

   oxtComponentsRemoveExtensions tEntry
   TestAssert "removed", the result is empty and __Installed() is empty
   TestAssert "not here", oxtComponentsExtensionState(tEntry) is "missing"
   set the cInstalled of stack kStub to "alphaHelpers,"
   TestAssert "partly here", oxtComponentsExtensionState(tEntry) is "part"
end TestExtensions

-- An extension component installed at an older version than the release
-- lists is "update", and Install takes it again (bwmilby, openxtalk.org
-- p=27366); one at the release's version, or newer, is "added"
on TestUpdates
   local tEntry, tVersions
   put __Entry("alphaxt") into tEntry
   set the cInstalled of stack kStub to "org.example.library.alpha,alphaHelpers,"
   put "1.0.0" into tVersions["org.example.library.alpha"]
   put "2.0.0" into tVersions["alphaHelpers"]
   set the customProperties["cVersion"] of stack kStub to tVersions
   TestAssert "an older one installed", oxtComponentsExtensionState(tEntry) is "update"
   TestAssert "which, and from what to what", \
         oxtComponentsUpdates(tEntry) is ("alphaHelpers" & tab & "2.0.0" & tab & "2.1.0")
   TestAssert "the versions installed", oxtComponentsInstalledVersions(tEntry) is "1.0.0,2.0.0"
   TestAssert "an update is not had", not oxtComponentsHas(tEntry)
   TestAssert "and Install takes it", oxtComponentsPlan(__Index(), "alphaxt") is "alphaxt"
   put "2.1.0" into tVersions["alphaHelpers"]
   set the customProperties["cVersion"] of stack kStub to tVersions
   TestAssert "the release's version", oxtComponentsExtensionState(tEntry) is "added"
   TestAssert "nothing to update", oxtComponentsUpdates(tEntry) is empty
   put "2.10.0" into tVersions["alphaHelpers"]
   set the customProperties["cVersion"] of stack kStub to tVersions
   TestAssert "a newer one installed", oxtComponentsExtensionState(tEntry) is "added"
   -- an entry with no versions (the catalog's, or an older list's)
   delete variable tEntry["versions"]
   put "0.1" into tVersions["alphaHelpers"]
   set the customProperties["cVersion"] of stack kStub to tVersions
   TestAssert "no versions, no update", oxtComponentsExtensionState(tEntry) is "added"
   set the cInstalled of stack kStub to "alphaHelpers,"
   TestAssert "partly here is still partly", oxtComponentsExtensionState(__Entry("alphaxt")) is "part"
   set the cInstalled of stack kStub to empty
   set the customProperties["cVersion"] of stack kStub to empty
end TestUpdates

on TestNewer
   TestAssert "a later part", oxtComponentsNewer("1.2.1", "1.2.0")
   TestAssert "as numbers", oxtComponentsNewer("1.10.0", "1.9.3")
   TestAssert "not older", not oxtComponentsNewer("1.9.3", "1.10.0")
   TestAssert "not the same", not oxtComponentsNewer("1.2.0", "1.2.0")
   TestAssert "a part not there is 0", not oxtComponentsNewer("1.2", "1.2.0") and not oxtComponentsNewer("1.2.0", "1.2")
   TestAssert "a longer one", oxtComponentsNewer("1.2.0.1", "1.2")
   TestAssert "none installed", oxtComponentsNewer("1.0", empty)
   TestAssert "none listed", not oxtComponentsNewer(empty, "1.0")
end TestNewer

on TestInstallFile
   oxtComponentsInstallFile __Pack("extension", "betaxt"), empty, kVersion
   TestAssert "an extension pack", the result is empty and "beta" is among the items of __Installed()
   oxtComponentsInstallFile __Pack("runtime", "android"), empty, kVersion
   TestAssert "a runtime pack, where the IDE looks", the result is empty and there is a folder (sRoot & "/Android")
   oxtComponentsRemove __Entry("android")
   TestAssert "removed by its entry", the result is empty and there is no folder (sRoot & "/Android")
   oxtComponentsInstallFile sFixtures & "/XTALK-COMPONENTS.txt", empty, kVersion
   TestAssert "not a pack", the result begins with "error:"
end TestInstallFile

-- A release in a folder (oxtComponentsSetSite): the list and the packs
-- come from there, checked as a download is
on TestFromAFolder
   local tIndex
   oxtComponentsSetSite sFolder & "/no-such-folder"
   TestAssert "no such folder", the result begins with "error:"
   oxtComponentsSetSite sFixtures
   TestAssert "the folder", the result is empty and oxtComponentsSite() is sFixtures
   put oxtComponentsLoadIndex(kVersion) into tIndex
   TestAssert "its list", tIndex["problem"] is empty and tIndex["count"] is 9
   put oxtComponentsLoadIndex("9.9.9") into tIndex
   TestAssert "another version has none", tIndex["problem"] contains "no components"
   oxtComponentsDownloadAndInstall oxtComponentsEntry(oxtComponentsLoadIndex(kVersion), "linux-arm64"), kVersion, empty
   TestAssert "a runtime from it", the result is empty and there is a file (sRoot & "/Linux/arm64/Standalone")
   TestDiagnostic the result
   put oxtComponentsLoadIndex(kVersion) into tIndex
   put "99" into tIndex[1]["size"]
   oxtComponentsDownloadAndInstall tIndex[1], kVersion, empty
   TestAssert "one that is not the listed bytes is not installed", the result contains "size" \
         and there is no folder (sRoot & "/Windows")
   put "OXT-Beyond-" & kVersion & "-runtime-none.zip" into tIndex[2]["file"]
   oxtComponentsDownloadAndInstall tIndex[2], kVersion, empty
   TestAssert "one the release does not have", the result contains "does not have"
   oxtComponentsSetSite empty
   TestAssert "back to the release", oxtComponentsSite() is empty
end TestFromAFolder

-- A nightly's own components: before its version is released, a nightly
-- build takes them from the nightly it came from (bwmilby, openxtalk.org
-- t=2420), found by the commit its tools folder names (.commit) in the
-- first line of the nightly's notes (tools/ci/nightly.py mark), and from
-- no other nightly
on TestNightly
   local tCommit, tOther, tList, tUrl
   put "0123456789abcdef0123456789abcdef01234567" into tCommit
   put "fedcba9876543210fedcba9876543210fedcba98" into tOther

   put oxtComponentsNightlyUrl("nightly-2026-12-24-1347", "x-components.txt") into tUrl
   TestAssert "a nightly's file", tUrl begins with "https://github.com/" \
         and tUrl ends with "/releases/download/nightly-2026-12-24-1347/x-components.txt"
   TestDiagnostic tUrl
   TestAssert "of this IDE's releases", (char 1 to (the number of chars of tUrl - the number of chars of "nightly-2026-12-24-1347/x-components.txt") of tUrl) & "v" is \
         char 1 to -2 of oxtComponentsReleaseUrl(empty, empty)
   TestAssert "not a release's tag", oxtComponentsNightlyUrl("v1.2.3", "x") is empty
   TestAssert "not a tag that climbs out", oxtComponentsNightlyUrl("nightly-2026-12-24-1347/../v1.2.3", "x") is empty
   TestAssert "not a tag with more after it", oxtComponentsNightlyUrl("nightly-2026-12-24-13470", "x") is empty
   TestAssert "not no tag", oxtComponentsNightlyUrl(empty, "x") is empty

   put "nightly-2026-12-23-1347" into tList[1]["tag"]
   put "<!-- nightly: commit=" & tOther & " cutoff=2026-12-23T13:47:00Z -->" & return & "Notes" into tList[1]["notes"]
   put false into tList[1]["draft"]
   put "v1.2.2" into tList[2]["tag"]
   put "Notes" into tList[2]["notes"]
   put false into tList[2]["draft"]
   put "nightly-2026-12-24-1347" into tList[3]["tag"]
   put "<!-- nightly: commit=" & tCommit & " cutoff=2026-12-24T13:47:00Z -->" & return & "Notes" into tList[3]["notes"]
   put false into tList[3]["draft"]
   TestAssert "the nightly of this commit", oxtComponentsNightlyTag(tList, tCommit) is "nightly-2026-12-24-1347"
   TestAssert "the nightly of the other", oxtComponentsNightlyTag(tList, tOther) is "nightly-2026-12-23-1347"
   TestAssert "none of a third", oxtComponentsNightlyTag(tList, "1111111111111111111111111111111111111111") is empty
   TestAssert "not a commit that is not whole", oxtComponentsNightlyTag(tList, char 1 to 12 of tCommit) is empty
   TestAssert "not no commit", oxtComponentsNightlyTag(tList, empty) is empty
   TestAssert "not no list", oxtComponentsNightlyTag(empty, tCommit) is empty
   put true into tList[3]["draft"]
   TestAssert "not a draft", oxtComponentsNightlyTag(tList, tCommit) is empty
   put false into tList[3]["draft"]
   put "v1.2.3" into tList[3]["tag"]
   TestAssert "not a release that names the commit", oxtComponentsNightlyTag(tList, tCommit) is empty
   put "nightly-2026-12-24-1347" into tList[3]["tag"]
   put "Built from " & tCommit into tList[3]["notes"]
   TestAssert "only in the nightly's own line", oxtComponentsNightlyTag(tList, tCommit) is empty
   -- (a platform's build of an earlier commit, when only files it leaves
   -- out changed since: its line names that commit)
   put "<!-- nightly: commit=" & tOther & " cutoff=2026-12-24T13:47:00Z -->" & return & \
         "<!-- nightly: built from " & tCommit & " -->" & return & "Notes" into tList[3]["notes"]
   put empty into tList[1]
   TestAssert "the nightly of a build of an earlier commit", oxtComponentsNightlyTag(tList, tCommit) is "nightly-2026-12-24-1347"
   TestAssert "and of the night's", oxtComponentsNightlyTag(tList, tOther) is "nightly-2026-12-24-1347"
   put "<!-- nightly: built from " & tCommit & "0 -->" into tList[3]["notes"]
   TestAssert "not a longer commit", oxtComponentsNightlyTag(tList, tCommit) is empty

   TestAssert "no .commit, no commit", oxtComponentsCommit() is empty
   put tCommit & numToCodepoint(10) into url ("binfile:" & sTools & "/.commit")
   TestAssert "the commit it is built from", oxtComponentsCommit() is tCommit
   put tCommit & numToCodepoint(13) & numToCodepoint(10) into url ("binfile:" & sTools & "/.commit")
   TestAssert "with a Windows line end", oxtComponentsCommit() is tCommit
   put "abc123" into url ("binfile:" & sTools & "/.commit")
   TestAssert "not a commit that is not whole", oxtComponentsCommit() is empty
   put "../../" & char 7 to -1 of tCommit into url ("binfile:" & sTools & "/.commit")
   TestAssert "not one that climbs out", oxtComponentsCommit() is empty
   delete file (sTools & "/.commit")
end TestNightly

--------------------------------------------------------------------------------
-- What a stack uses

on TestCatalog
   local tCatalog, tUsed
   put oxtComponentsParseCatalog(textDecode(__Read(sFixtures & "/XTALK-COMPONENTS.txt"), "utf-8")) into tCatalog
   TestAssert "the members", tCatalog["count"] is 2 and tCatalog[1]["id"] is "alphaxt" and tCatalog[2]["id"] is "betaxt"
   TestAssert "a member's name", tCatalog[1]["name"] is "AlphaXT"
   TestAssert "a member's extensions", tCatalog[1]["extensions"] is "org.example.library.alpha,alphaHelpers"
   TestAssert "a member's handlers", tCatalog[1]["handlers"] is "alphaOpen,alphaClose,alphaHelp,alphaHelped"
   TestAssert "another format", oxtComponentsParseCatalog("format" & tab & "7" & return & "extension" & tab & "x") is empty
   TestAssert "this is a Core install", oxtComponentsIsCore()
   TestAssert "its catalog", oxtComponentsCatalog() is an array

   put oxtComponentsUsedIn("on mouseUp" & return & "  put alphaOpen(" & quote & "x" & quote & ") into t" & return & \
         "  betaThing" & return & "end mouseUp", tCatalog, empty) into tUsed
   TestAssert "what a script calls", line 1 of tUsed is ("alphaxt" & tab & "AlphaXT" & tab & "alphaOpen") \
         and line 2 of tUsed is ("betaxt" & tab & "BetaXT" & tab & "betaThing")
   TestDiagnostic tUsed
   TestAssert "a member skipped", oxtComponentsUsedIn("put alphaOpen() into t", tCatalog, "alphaxt") is empty
   TestAssert "any case", oxtComponentsUsedIn("ALPHAOPEN", tCatalog, empty) begins with "alphaxt"
   TestAssert "a whole word", oxtComponentsUsedIn("put alphaOpener into x", tCatalog, empty) is empty
   TestAssert "nothing", oxtComponentsUsedIn("on mouseUp" & return & "beep" & return & "end mouseUp", tCatalog, empty) is empty
end TestCatalog

on TestNotCore
   delete file (sTools & "/Extensions/XTALK-COMPONENTS.txt")
   oxtComponentsForget
   TestAssert "a full install is not a Core one", not oxtComponentsIsCore()
end TestNotCore

-- A stack with a button and a substack with a field, each calling an
-- extension's handler
private function __Sample
   local tSaved, tStack
   put the defaultStack into tSaved
   reset the templateStack
   create invisible stack "TestComponentsSample"
   put the long id of it into tStack
   set the script of tStack to "on openStack" & return & "end openStack"
   set the defaultStack to "TestComponentsSample"
   create button "b"
   set the script of button "b" to "on mouseUp" & return & "get alphaClose()" & return & "end mouseUp"
   create invisible stack "TestComponentsSub"
   set the mainStack of stack "TestComponentsSub" to "TestComponentsSample"
   set the defaultStack to "TestComponentsSub"
   create field "f"
   set the script of field "f" to "on x" & return & "betaThing" & return & "end x"
   if tSaved is not empty and there is a stack tSaved then
      set the defaultStack to tSaved
   end if
   return tStack
end __Sample

on TestScriptsOf
   local tStack, tScripts, tFile
   put __Sample() into tStack
   put oxtComponentsScriptsOf(tStack) into tScripts
   TestAssert "the stack's", tScripts contains "openStack"
   TestAssert "a control's", tScripts contains "alphaClose"
   TestAssert "a substack's control's", tScripts contains "betaThing"
   put oxtComponentsScriptsOf(the long id of stack "TestComponentsSub") into tScripts
   TestAssert "from a substack, all of them", tScripts contains "alphaClose" and tScripts contains "betaThing"
   -- saved, as a stack the user opens is
   put sFolder & "/sample.livecode" into tFile
   save stack "TestComponentsSample" as tFile
   put oxtComponentsScriptsOf(the long id of stack "TestComponentsSample") into tScripts
   TestAssert "a saved stack's", tScripts contains "alphaClose" and tScripts contains "betaThing"
end TestScriptsOf

on TestCheckStack
   local tStack
   put __Sample() into tStack
   oxtComponentsCheckStack tStack
   TestAssert "told", line 1 of the cAsked of stack kStub is "This stack uses AlphaXT and BetaXT"
   TestAssert "the stack", the cSub of stack kStub is "TestComponentsSample"
   TestAssert "what it calls", the cText of stack kStub begins with "Its scripts call alphaClose"
   TestDiagnostic the cAsked of stack kStub
   TestAssert "Install All, for them all", the cButtons of stack kStub is ("Not Now" & return & "Install All")
   oxtComponentsCheckStack tStack
   TestAssert "told once", the number of lines of the cAsked of stack kStub is 1
   oxtComponentsCheckStack the long id of stack "TestComponentsSub"
   TestAssert "once a stack file", the number of lines of the cAsked of stack kStub is 1

   -- what is installed is not told of
   oxtComponentsForget
   set the cAsked of stack kStub to empty
   set the cInstalled of stack kStub to "org.example.library.alpha,alphaHelpers,"
   oxtComponentsCheckStack tStack
   TestAssert "only what is missing", line 1 of the cAsked of stack kStub is "This stack uses BetaXT"
   TestAssert "Install, for one", the cButtons of stack kStub is ("Not Now" & return & "Install")
   oxtComponentsForget
   set the cAsked of stack kStub to empty
   set the cInstalled of stack kStub to "org.example.library.alpha,alphaHelpers,beta,"
   oxtComponentsCheckStack tStack
   TestAssert "nothing missing", the cAsked of stack kStub is empty

   -- nor in a full install
   oxtComponentsForget
   set the cInstalled of stack kStub to empty
   delete file (sTools & "/Extensions/XTALK-COMPONENTS.txt")
   oxtComponentsCheckStack tStack
   TestAssert "not in a full install", the cAsked of stack kStub is empty
   oxtComponentsCheckStack "stack" && quote & "TestComponentsNoSuch" & quote
   TestAssert "no such stack", the cAsked of stack kStub is empty
end TestCheckStack

-- Install All: every extension the stack uses that is missing, with what
-- they need first, on the spot, in the window of Install All (here a
-- stand-in that writes down what it is told)
on TestCheckStackInstallAll
   local tStack, tWindow
   __UseVersion
   __FakeProgressWindow
   oxtComponentsSetSite sFixtures
   set the cAnswer of stack kStub to "Install All"
   put __Sample() into tStack
   oxtComponentsCheckStack tStack
   TestAssert "asked once", the number of lines of the cAsked of stack kStub is 1
   TestDiagnostic the result
   put the cWindow of stack kStub into tWindow
   TestDiagnostic tWindow
   TestAssert "the window, for the stack", line 1 of tWindow is "open 2 TestComponentsSample"
   TestAssert "a step for each, what it needs first", line 2 of tWindow is "step 1 2 AlphaXT" \
         and line 3 of tWindow is "step 2 2 BetaXT"
   TestAssert "then what was installed", line 4 of tWindow is ("done" & tab & "alphaxt,betaxt" & tab & tab & "alphaxt,betaxt")
   TestAssert "both added", oxtComponentsExtensionState(__Entry("alphaxt")) is "added" \
         and oxtComponentsExtensionState(__Entry("betaxt")) is "added"
   TestAssert "in order", the cLog of stack kStub is "org.example.library.alpha.lce,alphaHelpers.lce,beta.lce,"

   -- a release with no list: the window says why, and nothing is installed
   oxtComponentsForget
   set the cWindow of stack kStub to empty
   set the cInstalled of stack kStub to empty
   oxtComponentsSetSite sFolder
   oxtComponentsCheckStack tStack
   TestAssert "no list", the result begins with "error:"
   put the cWindow of stack kStub into tWindow
   TestAssert "the window says why", line 2 of tWindow begins with ("done" & tab) and line 2 of tWindow contains "no components"
   TestAssert "nothing installed", __Installed() is empty
end TestCheckStackInstallAll

-- What a part of the IDE built on xTalk Suite extensions (xTalk Chat, the
-- Academy's games, Community Stacks) finds this install leaves out
on TestMissing
   TestAssert "both", oxtComponentsMissing("alphaxt,betaxt") is "alphaxt,betaxt"
   TestAssert "in the order asked", oxtComponentsMissing("betaxt,alphaxt") is "betaxt,alphaxt"
   TestAssert "none twice, a space no matter", oxtComponentsMissing(" betaxt , betaxt") is "betaxt"
   TestAssert "none the catalog does not name", oxtComponentsMissing("gammaxt,betaxt") is "betaxt"
   TestAssert "nothing", oxtComponentsMissing(empty) is empty
   oxtComponentsForget
   set the cInstalled of stack kStub to "org.example.library.alpha,alphaHelpers,"
   TestAssert "not one that is here", oxtComponentsMissing("alphaxt,betaxt") is "betaxt"
   oxtComponentsForget
   set the cInstalled of stack kStub to "org.example.library.alpha,"
   TestAssert "one that is here in part", oxtComponentsMissing("alphaxt") is "alphaxt"
   oxtComponentsForget
   set the cInstalled of stack kStub to "org.example.library.alpha,alphaHelpers,beta,"
   TestAssert "all here", oxtComponentsMissing("alphaxt,betaxt") is empty
   -- a full install leaves nothing out
   oxtComponentsForget
   set the cInstalled of stack kStub to empty
   delete file (sTools & "/Extensions/XTALK-COMPONENTS.txt")
   TestAssert "a full install", oxtComponentsMissing("alphaxt,betaxt") is empty
end TestMissing

on TestOffer
   local tWindow, tResult
   -- what is missing is named, with why, and Not Now installs nothing
   oxtComponentsOffer "betaxt", "This game", "Its world moves with Beta."
   put the result into tResult
   TestAssert "not now", tResult is "not now"
   TestAssert "told what it needs", line 1 of the cAsked of stack kStub is "This game needs BetaXT"
   TestDiagnostic the cAsked of stack kStub
   TestAssert "Install, for one", the cButtons of stack kStub is ("Not Now" & return & "Install")
   TestAssert "nothing installed", __Installed() is empty
   set the cAsked of stack kStub to empty
   oxtComponentsOffer "alphaxt,betaxt", "xTalk Chat", "It signs every message with them."
   TestAssert "told of both", line 1 of the cAsked of stack kStub is "xTalk Chat needs AlphaXT and BetaXT"
   TestAssert "from the suite", the cSub of stack kStub is "From the xTalk Suite"
   TestAssert "Install All, for them all", the cButtons of stack kStub is ("Not Now" & return & "Install All")
   TestAssert "and why", the cText of stack kStub begins with "It signs every message with them."
   -- (a heading has one line: one that would be too long for it says
   -- how many, and the names are under it)
   set the cAsked of stack kStub to empty
   oxtComponentsOffer "alphaxt,betaxt", "The Part With A Long Name", "It needs them."
   TestAssert "how many, when the names do not fit", line 1 of the cAsked of stack kStub is "The Part With A Long Name needs 2 extensions"
   TestDiagnostic the cAsked of stack kStub
   TestAssert "and their names under it", the cSub of stack kStub is "AlphaXT and BetaXT"

   -- Install installs it on the spot, with what it needs first
   __UseVersion
   __FakeProgressWindow
   oxtComponentsSetSite sFixtures
   set the cAsked of stack kStub to empty
   set the cAnswer of stack kStub to "Install"
   oxtComponentsOffer "betaxt", "This game", "Its world moves with Beta."
   put the result into tResult
   TestDiagnostic tResult
   TestAssert "installed", tResult is empty
   put the cWindow of stack kStub into tWindow
   TestDiagnostic tWindow
   TestAssert "the window, for the game", line 1 of tWindow is "open 1 This game" and line 2 of tWindow is "for a part of the IDE"
   TestAssert "what it needs first", line 3 of tWindow is "step 1 2 AlphaXT" and line 4 of tWindow is "step 2 2 BetaXT"
   TestAssert "in order", the cLog of stack kStub is "org.example.library.alpha.lce,alphaHelpers.lce,beta.lce,"
   oxtComponentsForget
   set the cAsked of stack kStub to empty
   oxtComponentsOffer "betaxt", "This game", "Its world moves with Beta."
   put the result into tResult
   TestAssert "then nothing is asked", tResult is empty and the cAsked of stack kStub is empty

   -- an install that cannot be done says so
   oxtComponentsForget
   set the cInstalled of stack kStub to empty
   set the cLog of stack kStub to empty
   oxtComponentsSetSite sFolder
   oxtComponentsOffer "betaxt", "This game", "Its world moves with Beta."
   put the result into tResult
   TestDiagnostic tResult
   TestAssert "why not", tResult begins with "error:"
   TestAssert "nothing of it installed", __Installed() is empty

   -- a full install asks nothing
   oxtComponentsForget
   delete file (sTools & "/Extensions/XTALK-COMPONENTS.txt")
   set the cAsked of stack kStub to empty
   oxtComponentsOffer "betaxt", "This game", "Its world moves with Beta."
   put the result into tResult
   TestAssert "a full install", tResult is empty and the cAsked of stack kStub is empty
   oxtComponentsSetSite empty
end TestOffer

-- This IDE's version, as the test's release has it
private command __UseVersion
   put kVersion into url ("binfile:" & sTools & "/.version")
end __UseVersion

-- A window of Install All that writes down what it is told, in the
-- cWindow of the stand-in stack, a line each
private command __FakeProgressWindow
   local tFolder, tScript, tLog
   put sFolder & "/toolset" into tFolder
   create folder tFolder
   create folder tFolder & "/palettes"
   create folder tFolder & "/palettes/components"
   put "set the cWindow of stack `" & kStub & "` to the cWindow of stack `" & kStub & "` & " into tLog
   put "script `revComponentsProgress`" & return & \
         "command revComponentsProgressOpen pCount, pFor, pFeature" & return & \
         tLog & "`open` && pCount && pFor & return" & return & \
         "if pFeature is true then" & return & tLog & "`for a part of the IDE` & return" & return & "end if" & return & \
         "end revComponentsProgressOpen" & return & \
         "on oxtComponentsStep pNumber, pCount, pTitle, pSize" & return & \
         tLog & "`step` && pNumber && pCount && pTitle & return" & return & \
         "end oxtComponentsStep" & return & \
         "on oxtComponentsProgress pBytes, pTotal" & return & "end oxtComponentsProgress" & return & \
         "command revComponentsProgressDone pOut, pProblem, pIds" & return & \
         tLog & "`done` & tab & pOut[`installed`] & tab & pProblem & tab & pIds & return" & return & \
         "end revComponentsProgressDone" & return into tScript
   replace "`" with quote in tScript
   put tScript into url ("binfile:" & tFolder & "/palettes/components/revcomponentsprogress.livecodescript")
   set the cToolset of stack kStub to tFolder
   set the cWindow of stack kStub to empty
end __FakeProgressWindow

--------------------------------------------------------------------------------
-- Several at once

-- The number of the component pId in the read index pIndex
private function __Number pIndex, pId
   local tIndex
   repeat with tIndex = 1 to pIndex["count"]
      if pIndex[tIndex]["id"] is pId then
         return tIndex
      end if
   end repeat
   return empty
end __Number

on TestPlan
   local tIndex, tHave
   put __Index() into tIndex
   put false into tHave["alphaxt"]
   put false into tHave["betaxt"]
   put false into tHave["web"]
   TestAssert "what it needs first", oxtComponentsPlan(tIndex, "betaxt", tHave) is ("alphaxt" & return & "betaxt")
   TestAssert "none twice", oxtComponentsPlan(tIndex, "betaxt,alphaxt", tHave) is ("alphaxt" & return & "betaxt")
   TestAssert "in the order asked", oxtComponentsPlan(tIndex, "web" & return & "alphaxt", tHave) is ("web" & return & "alphaxt")
   TestAssert "a space is no matter", oxtComponentsPlan(tIndex, " web , alphaxt ", tHave) is ("web" & return & "alphaxt")
   TestAssert "none the list does not have", oxtComponentsPlan(tIndex, "gammaxt,web", tHave) is "web"
   TestAssert "nothing", oxtComponentsPlan(tIndex, empty, tHave) is empty
   put true into tHave["alphaxt"]
   TestAssert "not one that is here", oxtComponentsPlan(tIndex, "betaxt", tHave) is "betaxt"

   -- what it needs, and what that needs (the list names only a member's own)
   put false into tHave["alphaxt"]
   put "web" into tIndex[__Number(tIndex, "alphaxt")]["requires"]
   TestAssert "what that needs too", oxtComponentsPlan(tIndex, "betaxt", tHave) is ("web" & return & "alphaxt" & return & "betaxt")
   -- a list that names a cycle
   put "betaxt" into tIndex[__Number(tIndex, "alphaxt")]["requires"]
   TestAssert "a cycle is cut", oxtComponentsPlan(tIndex, "betaxt", tHave) is ("alphaxt" & return & "betaxt")

   -- what this install has, when the test does not say
   TestAssert "asked", oxtComponentsPlan(__Index(), "betaxt") is ("alphaxt" & return & "betaxt")
   set the cInstalled of stack kStub to "org.example.library.alpha,alphaHelpers,"
   TestAssert "one that is installed is not", oxtComponentsPlan(__Index(), "betaxt") is "betaxt"
   TestAssert "has", oxtComponentsHas(__Entry("alphaxt")) and not oxtComponentsHas(__Entry("betaxt"))
   TestAssert "a runtime", not oxtComponentsHas(__Entry("web"))
end TestPlan

on TestInstallAll
   local tIndex, tOut, tAlpha
   oxtComponentsSetSite sFixtures
   put oxtComponentsLoadIndex(kVersion) into tIndex
   put oxtComponentsInstallAll(tIndex, "betaxt,linux-arm64", kVersion, the long id of stack kStub) into tOut
   TestDiagnostic tOut["failed"]
   TestAssert "the plan", tOut["plan"] is ("alphaxt" & return & "betaxt" & return & "linux-arm64")
   TestAssert "all installed", tOut["installed"] is "alphaxt,betaxt,linux-arm64" and tOut["failed"] is empty \
         and tOut["problem"] is empty
   TestAssert "how many, and their size", tOut["count"] is 3 and tOut["bytes"] is \
         the number of bytes of __Read(__Pack("extension", "alphaxt")) + \
         the number of bytes of __Read(__Pack("extension", "betaxt")) + \
         the number of bytes of __Read(__Pack("runtime", "linux-arm64"))
   TestAssert "their titles", tOut["titles"]["betaxt"] is "BetaXT" and tOut["titles"]["linux-arm64"] is "Linux (ARM 64-bit)"
   TestAssert "told before each", the cSteps of stack kStub is "1/3 AlphaXT,2/3 BetaXT,3/3 Linux (ARM 64-bit),"
   TestAssert "what it needs first", the cLog of stack kStub is "org.example.library.alpha.lce,alphaHelpers.lce,beta.lce,"
   TestAssert "the runtime", there is a file (sRoot & "/Linux/arm64/Standalone")
   put oxtComponentsInstallAll(tIndex, "betaxt,linux-arm64", kVersion, empty) into tOut
   TestAssert "nothing twice", tOut["count"] is 0 and tOut["installed"] is empty and tOut["failed"] is empty

   -- one that fails does not stop the others; one that needs it is not
   -- installed
   set the cInstalled of stack kStub to empty
   set the cLog of stack kStub to empty
   put __Number(tIndex, "alphaxt") into tAlpha
   put "99" into tIndex[tAlpha]["size"]
   put oxtComponentsInstallAll(tIndex, "betaxt,web", kVersion, empty) into tOut
   TestDiagnostic tOut["failed"]
   set the itemDelimiter to tab
   TestAssert "the one that failed, and why", item 1 of line 1 of tOut["failed"] is "alphaxt" \
         and item 2 of line 1 of tOut["failed"] is "AlphaXT" and item 3 of line 1 of tOut["failed"] contains "size"
   TestAssert "the one that needs it", item 1 of line 2 of tOut["failed"] is "betaxt" \
         and item 3 of line 2 of tOut["failed"] contains "AlphaXT"
   TestAssert "the others", tOut["installed"] is "web" and there is a folder (sRoot & "/Emscripten")
   TestAssert "nothing of the ones that failed", the cLog of stack kStub is empty

   -- one at a time: an install asked for while one is going on is refused
   set the cSteps of stack kStub to empty
   set the cReenter of stack kStub to true
   put oxtComponentsInstallAll(__Index(), "android", kVersion, the long id of stack kStub) into tOut
   TestAssert "the first", tOut["installed"] is "android"
   TestAssert "the second refused", the cReentered of stack kStub contains "already"
   put oxtComponentsInstallAll(__Index(), "android", kVersion, empty) into tOut
   TestAssert "and the next one runs", tOut["problem"] is empty
   oxtComponentsSetSite empty
end TestInstallAll
