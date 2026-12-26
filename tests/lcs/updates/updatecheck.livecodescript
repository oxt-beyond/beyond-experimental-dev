script "TestUpdateCheck"
-- OXT-Beyond: tests of the update check
-- (ide/Toolset/libraries/oxtbeyondupdater.livecodescript): which of two
-- versions is the later one, and which release a copy of the IDE is
-- offered. Its answer is final for every copy that is out: a release
-- whose number an earlier copy took for a lower one would never be
-- offered to it. So the numbers with two digits (0.2.10 after 0.2.9) and
-- the parts of a pre-release (rc.10 after rc.9) are held here.
--
-- No test asks GitHub. The check runs from a copy of the library in a
-- folder of the test's own, beside a .version of its own, where the
-- library's one handler that asks is replaced by one that answers what
-- the test says GitHub does (__Check).

-- Every version comes after all those before it
constant kInOrder = "0.0.1,0.0.2,0.1.0-beta.1,0.1.0,0.2.0,0.2.1-rc.1,0.2.1,0.2.2,0.2.4-rc.7,0.2.7-rc.6,0.2.7-rc.6.2,0.2.7-rc.6.9,0.2.7-rc.6.10,0.2.7-rc.6.19,0.2.7,0.2.8-dp.2,0.2.8-dp.2.1,0.2.8-dp.3,0.2.8-rc.1,0.2.8-rc.2,0.2.8-rc.10,0.2.8,0.2.9-experimental.1,0.2.9,0.2.10-dp.1,0.2.10-experimental.1,0.2.10-experimental.2,0.2.10-experimental.10,0.2.10-rc.1,0.2.10,0.2.11,0.2.20,0.2.100,0.3.0-dp.1,0.3.0,0.10.0,1.0.0,1.0.10,1.10.0,10.0.0"

local sLib, sFolder, sCopies, sPage

on TestSetup
   TestSkipIfNot "ide"
   put TestGetIDERepositoryPath() & "/Toolset/libraries/oxtbeyondupdater.livecodescript" into sLib
   put the tempName & "-updatecheck" into sFolder
   create folder sFolder
   create folder sFolder & "/Toolset"
   create folder sFolder & "/Toolset/libraries"
   put 0 into sCopies
   put __ReleasesPage() into sPage
end TestSetup

on TestTeardown
   local tFile
   repeat for each line tFile in files(sFolder & "/Toolset/libraries")
      delete file (sFolder & "/Toolset/libraries/" & tFile)
   end repeat
   delete folder sFolder & "/Toolset/libraries"
   delete folder sFolder & "/Toolset"
   if there is a file (sFolder & "/.version") then
      delete file (sFolder & "/.version")
   end if
   delete folder sFolder
end TestTeardown

--------------------------------------------------------------------------------
-- Helpers

-- The page of the releases, as the library has it: the check opens no
-- address outside it
private function __ReleasesPage
   local tText
   put textDecode(url ("binfile:" & sLib), "utf-8") into tText
   filter lines of tText with "constant kReleasesPageUrl = *"
   return char 2 to -2 of word 4 of tText
end __ReleasesPage

-- What GitHub says of one release
private function __Release pTag
   local tOut
   put "{`tag_name`: `" & pTag & "`, `name`: `OXT-Beyond " & pTag & "`, `draft`: false, `prerelease`: " & \
         (pTag contains "-") & ", `assets`: [{`name`: `SHA256SUMS`, `size`: 10}], " & \
         "`html_url`: `" & sPage & "/tag/" & pTag & "`, " & \
         "`body`: `The notes of " & pTag & "`}" into tOut
   replace "`" with quote in tOut
   return tOut
end __Release

-- What a copy of pVersion says when GitHub's latest release is pLatest
-- and its list of releases is pList (tags, in GitHub's order)
private function __Check pVersion, pLatest, pList
   local tScript, tList, tTag, tName, tInfo, tGitHub
   put textDecode(url ("binfile:" & sLib), "utf-8") into tScript
   -- (a checkout on Windows has CRLF line ends)
   replace crlf with return in tScript
   add 1 to sCopies
   put "TestUpdateCheckCopy" & sCopies into tName

   -- The one handler that asks GitHub keeps its place under another name
   replace ("script" && quote & "oxtBeyondUpdater" & quote) with ("script" && quote & tName & quote) in tScript
   replace "private command oxtbHttpGet pUrl," with "private command oxtbHttpGetFromGitHub pUrl," in tScript
   replace "end oxtbHttpGet" & return with "end oxtbHttpGetFromGitHub" & return in tScript
   repeat for each item tTag in pList
      if tList is not empty then put ", " after tList
      put __Release(tTag) after tList
   end repeat
   put return & "private command oxtbHttpGet pUrl, @rStatus, @rBody, @rHeaders, @rError" & return & \
         "put empty into rHeaders" & return & "put empty into rError" & return & "put 200 into rStatus" & return & \
         "if pUrl ends with `/latest` then" & return & "put the cLatest of me into rBody" & return & \
         "else" & return & "put the cList of me into rBody" & return & "end if" & return & \
         "end oxtbHttpGet" & return into tGitHub
   replace "`" with quote in tGitHub
   put tGitHub after tScript
   put textEncode(tScript, "utf-8") into url ("binfile:" & sFolder & "/Toolset/libraries/" & tName & ".livecodescript")
   put pVersion & return into url ("binfile:" & sFolder & "/.version")

   start using stack (sFolder & "/Toolset/libraries/" & tName & ".livecodescript")
   set the cLatest of stack tName to __Release(pLatest)
   set the cList of stack tName to "[" & tList & "]"
   put oxtBeyondLatestRelease() into tInfo
   stop using stack tName
   delete stack tName
   return tInfo["status"] && tInfo["current"] && tInfo["latest"] && tInfo["url"]
end __Check

private function __Offered pVersion, pTag
   return "update" && pVersion && char 2 to -1 of pTag && sPage & "/tag/" & pTag
end __Offered

--------------------------------------------------------------------------------
-- The order

on TestEveryVersionComesAfterTheOnesBeforeIt
   local tA, tB, tI, tJ, tWrong, tCount, tOrder
   start using stack sLib
   put the number of items of kInOrder into tCount
   repeat with tI = 1 to tCount
      put item tI of kInOrder into tA
      repeat with tJ = 1 to tCount
         put item tJ of kInOrder into tB
         if tI < tJ then
            put -1 into tOrder
         else if tI > tJ then
            put 1 into tOrder
         else
            put 0 into tOrder
         end if
         if oxtBeyondCompareVersions(tA, tB) is not tOrder then
            put tA && "and" && tB & ":" && oxtBeyondCompareVersions(tA, tB) & "; " after tWrong
         end if
      end repeat
   end repeat
   stop using stack "oxtBeyondUpdater"
   TestAssert "every version comes after all those before it" && tWrong, tWrong is empty
end TestEveryVersionComesAfterTheOnesBeforeIt

on TestTheSameVersionWrittenOtherwise
   start using stack sLib
   TestAssert "a tag's v does not count", oxtBeyondCompareVersions("v0.2.10", "0.2.10") is 0
   TestAssert "a tag comes after the version before it", oxtBeyondCompareVersions("v0.2.10", "0.2.9") is 1
   TestAssert "version 0.2 is 0.2.0", oxtBeyondCompareVersions("0.2", "0.2.0") is 0
   TestAssert "what follows a + does not count", oxtBeyondCompareVersions("0.2.10+202612260100", "0.2.10") is 0
   stop using stack "oxtBeyondUpdater"
end TestTheSameVersionWrittenOtherwise

on TestWhatIsNoVersion
   local tWhat, tWrong
   start using stack sLib
   repeat for each item tWhat in "runtimes-0.2.10,nightly-2026-12-26-0615,web-2026.11.28,prebuilts-v1,0.2.10.1,0.2.x,0.2.-1,0.2.10-,v"
      if oxtBeyondCompareVersions(tWhat, "0.2.9") is not empty then
         put tWhat & "; " after tWrong
      end if
      if oxtBeyondCompareVersions("0.2.9", tWhat) is not empty then
         put "0.2.9 and" && tWhat & "; " after tWrong
      end if
   end repeat
   stop using stack "oxtBeyondUpdater"
   TestAssert "what is no version has no place in the order" && tWrong, tWrong is empty
end TestWhatIsNoVersion

--------------------------------------------------------------------------------
-- The check

on TestAnEarlierCopyIsOfferedTheRelease
   local tVersion, tSaid
   repeat for each item tVersion in "0.2.9,0.2.8,0.2.1,0.2.0,0.1.0,0.0.2"
      put __Check(tVersion, "v0.2.10", "v0.2.10,v0.2.9,v0.2.8") into tSaid
      TestAssert "a copy of" && tVersion && "is offered 0.2.10:" && tSaid, tSaid is __Offered(tVersion, "v0.2.10")
   end repeat
end TestAnEarlierCopyIsOfferedTheRelease

on TestTheReleasesPage
   TestAssert "the library names the releases' page:" && sPage, sPage begins with "https://github.com/" and sPage ends with "/releases"
end TestTheReleasesPage

on TestTheReleaseAndLaterCopiesAreOfferedNothing
   local tSaid
   put __Check("0.2.10", "v0.2.10", "v0.2.10,v0.2.9") into tSaid
   TestAssert "a copy of 0.2.10 is the latest:" && tSaid, word 1 to 3 of tSaid is "current 0.2.10 0.2.10"
   put __Check("0.2.11", "v0.2.10", "v0.2.10,v0.2.9") into tSaid
   TestAssert "a copy of 0.2.11 is later:" && tSaid, word 1 to 3 of tSaid is "newer 0.2.11 0.2.10"
   put __Check("0.3.0", "v0.2.10", "v0.2.10,v0.2.9") into tSaid
   TestAssert "a copy of 0.3.0 is later:" && tSaid, word 1 to 3 of tSaid is "newer 0.3.0 0.2.10"
end TestTheReleaseAndLaterCopiesAreOfferedNothing

on TestAStableCopyIsOfferedNoPreRelease
   local tSaid
   put __Check("0.2.10", "v0.2.10", "v0.2.11-rc.1,v0.2.10,v0.2.9") into tSaid
   TestAssert "a copy of 0.2.10 is not told of 0.2.11-rc.1:" && tSaid, word 1 to 3 of tSaid is "current 0.2.10 0.2.10"
   -- (GitHub's latest release is one of the repository's others)
   put __Check("0.2.9", "runtimes-0.2.10", "runtimes-0.2.10,v0.2.11-rc.1,nightly-2026-12-26-0615,v0.2.9,v0.2.10") into tSaid
   TestAssert "the highest version of the list is found:" && tSaid, tSaid is __Offered("0.2.9", "v0.2.10")
end TestAStableCopyIsOfferedNoPreRelease

on TestAPreReleaseIsOfferedTheHighestOfBoth
   local tSaid, tVersion
   repeat for each item tVersion in "0.2.8-rc.2,0.2.9-experimental.1,0.2.10-rc.1,0.2.10-rc.9"
      put __Check(tVersion, "v0.2.10", "v0.2.9,v0.2.10-rc.9,v0.2.10,v0.2.10-rc.10") into tSaid
      TestAssert "a copy of" && tVersion && "is offered 0.2.10:" && tSaid, tSaid is __Offered(tVersion, "v0.2.10")
   end repeat
   put __Check("0.2.10-rc.9", "v0.2.9", "v0.2.10-rc.9,v0.2.10-rc.2,v0.2.10-rc.10,v0.2.9") into tSaid
   TestAssert "rc.9 is offered rc.10:" && tSaid, tSaid is __Offered("0.2.10-rc.9", "v0.2.10-rc.10")
   put __Check("0.2.9-experimental.1", "v0.2.9", "v0.2.9-experimental.1,v0.2.10-experimental.1,v0.2.9") into tSaid
   TestAssert "the next experimental is offered:" && tSaid, tSaid is __Offered("0.2.9-experimental.1", "v0.2.10-experimental.1")
   put __Check("0.2.10-rc.1", "v0.2.10", "v0.2.10,v0.2.11-dp.1,v0.2.10-rc.1") into tSaid
   TestAssert "and the next preview after the release:" && tSaid, tSaid is __Offered("0.2.10-rc.1", "v0.2.11-dp.1")
end TestAPreReleaseIsOfferedTheHighestOfBoth
