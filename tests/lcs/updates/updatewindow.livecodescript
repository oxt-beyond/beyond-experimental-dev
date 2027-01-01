script "TestUpdateWindow"
-- OXT-Beyond Experimental: tests of what the update check
-- (ide/Toolset/libraries/oxtbeyondupdater.livecodescript) says of a release:
-- its window's words, and that on Linux a copy is told the release's file that
-- keeps it on the GTK it uses, where the release's first download for Linux
-- uses the other one, and that no other copy is told of a file. (Which release
-- a copy is offered is held by updatecheck, beside this file.)
--
-- The library runs from a made-up install (TestMakeFolder), whose .version
-- and linux/libraries.txt each test writes. Only what asks GitHub is stood
-- in for, by answers of the test's own; the IDE's window and its list of
-- components are too (kStub).

constant kStub = "TestUpdateWindowIDE"
constant kLibrary = "oxtBeyondUpdater"
constant kPage = "https://github.com/SethMorrowSoftware/beyond-experimental/releases"
constant kAsks = "private command oxtbHttpGet pUrl, @rStatus, @rBody, @rHeaders, @rError"
constant kDownloads = "The release page has the downloads and the full notes."

local sFolder, sAppDir

on TestSetup
   local tSource, tStub, tFile
   TestSkipIfNot "ide"
   put $APPDIR into sAppDir
   put TestMakeFolder() into sFolder
   create folder (sFolder & "/Toolset")
   create folder (sFolder & "/Toolset/libraries")
   create folder (sFolder & "/linux")

   put textDecode(url ("binfile:" & TestGetIDERepositoryPath() & "/Toolset/libraries/oxtbeyondupdater.livecodescript"), "utf-8") into tSource
   -- (a checkout on Windows has CRLF line ends)
   replace crlf with return in tSource
   if not (tSource contains kAsks) then
      throw "the library asks GitHub in another way: this test's answers do not reach it"
   end if
   replace kAsks with "private command oxtbHttpGetFromGitHub pUrl, @rStatus, @rBody, @rHeaders, @rError" in tSource
   replace "end oxtbHttpGet" with "end oxtbHttpGetFromGitHub" in tSource
   put return & kAsks & return & \
         "put testUpdateWindowStatus(pUrl) into rStatus" & return & \
         "put testUpdateWindowAnswer(pUrl) into rBody" & return & \
         "put empty into rHeaders" & return & \
         "put empty into rError" & return & \
         "end oxtbHttpGet" & return after tSource
   put sFolder & "/Toolset/libraries/oxtbeyondupdater.livecodescript" into tFile
   put textEncode(tSource, "utf-8") into url ("binfile:" & tFile)

   put "function testUpdateWindowStatus pUrl" & return & \
         "if pUrl ends with `/latest` then return the cLatestStatus of me" & return & \
         "return the cListStatus of me" & return & "end testUpdateWindowStatus" & return & \
         "function testUpdateWindowAnswer pUrl" & return & \
         "if pUrl ends with `/latest` then return the cLatest of me" & return & \
         "return the cList of me" & return & "end testUpdateWindowAnswer" & return & \
         "function oxtComponentsIsCore" & return & "return the cCore of me" & return & "end oxtComponentsIsCore" & return & \
         "function oxtIDEKitDialog pSpec, @rChoice" & return & \
         "set the cAsked of me to pSpec" & return & \
         "put `Later` into rChoice" & return & \
         "return true" & return & "end oxtIDEKitDialog" & return into tStub
   replace "`" with quote in tStub
   if there is a stack kStub then
      delete stack kStub
   end if
   reset the templateStack
   create invisible stack kStub
   set the script of stack kStub to tStub
   start using stack kStub
   __GitHub empty, empty
   __Install "1.2.3", 2, false
   -- (from now on by its name)
   get there is a stack tFile
end TestSetup

on TestTeardown
   put sAppDir into $APPDIR
   -- (skipped, there is no folder: the IDE's own library stays)
   if sFolder is not empty and there is a stack kLibrary and the filename of stack kLibrary begins with sFolder then
      delete stack kLibrary
   end if
   if there is a stack kStub then
      stop using stack kStub
      delete stack kStub
   end if
   TestRemoveFolder sFolder
end TestTeardown

-- The install that the library runs in: its version, the GTK its engine
-- uses, and whether it is a Core one
private command __Install pVersion, pGTK, pCore
   local tList
   put pVersion & numToCodepoint(10) into url ("binfile:" & sFolder & "/.version")
   put "# the list's own words name libgtk-3.so.0 too" & return & "libglib-2.0.so.0 core libglib2.0-0 glib2" & return into tList
   if pGTK is 3 then
      put "libgdk-3.so.0 gui libgtk-3-0 gtk3" & return & "libgtk-3.so.0 gui libgtk-3-0 gtk3" & return after tList
   else
      put "libgdk-x11-2.0.so.0 gui libgtk2.0-0 gtk2" & return & "libgtk-x11-2.0.so.0 gui libgtk2.0-0 gtk2" & return after tList
   end if
   replace return with numToCodepoint(10) in tList
   put tList into url ("binfile:" & sFolder & "/linux/libraries.txt")
   set the cCore of stack kStub to pCore
end __Install

-- What GitHub answers: the latest release, or none, and the list
private command __GitHub pLatest, pList
   if pLatest is empty then
      set the cLatestStatus of stack kStub to 404
   else
      set the cLatestStatus of stack kStub to 200
   end if
   set the cLatest of stack kStub to pLatest
   set the cListStatus of stack kStub to 200
   set the cList of stack kStub to "[" & pList & "]"
   set the cAsked of stack kStub to empty
end __GitHub

-- A release as GitHub gives it, with the files of the kinds pKinds
private function __Release pTag, pPrerelease, pKinds
   local tOut, tKind, tFiles
   repeat for each item tKind in pKinds
      if tFiles is not empty then
         put "," after tFiles
      end if
      put "{`id`:7,`name`:`OXT-Beyond-" & char 2 to -1 of pTag & "-" & tKind & "`,`uploader`:{`login`:`x`}}" after tFiles
   end repeat
   put "{`html_url`:`" & kPage & "/tag/" & pTag & "`,`id`:1,`author`:{`login`:`x`},`tag_name`:`" & pTag & "`," & \
         "`name`:`OXT-Beyond Experimental " & char 2 to -1 of pTag & "`,`draft`:false,`prerelease`:" & pPrerelease & "," & \
         "`assets`:[" & tFiles & "],`body`:`One fix`}" into tOut
   replace "`" with quote in tOut
   return tOut
end __Release

-- (pSecond: what the second download for Linux has in its names)
private function __LinuxFiles pSecond
   local tOut, tProcessor, tKind, tWhich
   if pSecond is empty then
      put "-gtk3" into pSecond
   end if
   repeat for each item tProcessor in "x86_64,arm64"
      repeat for each item tWhich in comma & pSecond
         repeat for each item tKind in ".tar.xz,-core.tar.xz,.AppImage"
            put "linux-" & tProcessor & tWhich & tKind & comma after tOut
         end repeat
      end repeat
   end repeat
   return "windows-x86_64-setup.exe," & char 1 to -2 of tOut
end __LinuxFiles

private function __Latest
   local tInfo
   dispatch function "oxtBeyondLatestRelease" to stack kLibrary
   put the result into tInfo
   return tInfo
end __Latest

-- What the window says, for a check from the Help menu
private function __Window
   set the cAsked of stack kStub to empty
   dispatch "oxtBeyondCheckForUpdates" to stack kLibrary with true
   return the cAsked of stack kStub
end __Window

on TestWhatIsKnownOfARelease
   local tInfo
   __GitHub __Release("v1.2.4", false, "windows-x86_64-setup.exe"), empty
   put __Latest() into tInfo
   TestAssertIs "a newer release", tInfo["status"], "update"
   TestAssertIs "its page", tInfo["url"], kPage & "/tag/v1.2.4"
   TestAssertIs "its notes", tInfo["notes"], "One fix"

   __GitHub empty, __Release("v1.3.0-rc.1", true, empty)
   put __Latest() into tInfo
   TestAssertIs "nothing but a pre-release, to a release's user", tInfo["status"], "norelease"

   __Install "1.2.3-experimental.4", 2, false
   __GitHub empty, __Release("v1.2.3-experimental.5", true, empty) & "," & __Release("nightly-2026-12-24", true, empty)
   put __Latest() into tInfo
   TestAssertIs "to a pre-release's user", tInfo["latest"], "1.2.3-experimental.5"

   set the cListStatus of stack kStub to 500
   put __Latest() into tInfo
   TestAssertIs "GitHub answers with an error", tInfo["status"], "error"
end TestWhatIsKnownOfARelease

-- A copy that uses the GTK of the first download: no file is named, and the
-- window's words are the ones they were before there were two downloads
on TestNoFileNamed
   local tInfo, tAsked
   __GitHub __Release("v1.2.4", false, __LinuxFiles()), empty
   put __Latest() into tInfo
   TestAssert "no file for a copy that uses GTK 2", tInfo["download"] is empty
   put __Window() into tAsked
   TestAssertIs "the window's heading", tAsked["heading"], "OXT-Beyond Experimental 1.2.4 is available"
   TestAssertIs "the window's text", tAsked["text"], "What's new:" & return & "One fix" & return & return & kDownloads

   -- (a checkout of the source has no such list)
   delete file (sFolder & "/linux/libraries.txt")
   put __Latest() into tInfo
   TestAssert "nor for a copy with no list of libraries", tInfo["download"] is empty
   TestAssertIs "which is told of the release", tInfo["status"], "update"

   if the platform is not "Linux" then
      __Install "1.2.3", 3, false
      put __Latest() into tInfo
      TestAssert "nor on another system than Linux", tInfo["download"] is empty
   end if
end TestNoFileNamed

on TestGTK3
   local tInfo, tAsked, tFile
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "processor", "x86_64,arm64"
   put "OXT-Beyond-1.2.4-linux-" & the processor & "-gtk3" into tFile
   put empty into $APPDIR
   __Install "1.2.3", 3, false
   __GitHub __Release("v1.2.4", false, __LinuxFiles()), empty
   put __Latest() into tInfo
   TestAssertIs "the GTK 3 download", tInfo["download"], tFile & ".tar.xz"
   put __Window() into tAsked
   TestAssertIs "the window names it, first of all", tAsked["text"], \
         "This copy uses GTK 3. To stay on GTK 3, take" && tFile & ".tar.xz from the release page." & return & return & \
         "What's new:" & return & "One fix" & return & return & kDownloads

   __Install "1.2.3", 3, true
   put __Latest() into tInfo
   TestAssertIs "a Core copy's", tInfo["download"], tFile & "-core.tar.xz"

   put sFolder into $APPDIR
   __Install "1.2.3", 3, false
   put __Latest() into tInfo
   -- (its program folder is in the image, not the image's own folder)
   TestAssertIs "another AppImage's APPDIR", tInfo["download"], tFile & ".tar.xz"
   put __Folder(sFolder) into $APPDIR
   put __Latest() into tInfo
   TestAssertIs "an AppImage's", tInfo["download"], tFile & ".AppImage"
   put empty into $APPDIR

   -- The list of releases names the files too
   __Install "1.2.3-experimental.4", 3, false
   __GitHub __Release("v1.2.2", false, __LinuxFiles()), __Release("v1.2.4", true, __LinuxFiles())
   put __Latest() into tInfo
   TestAssertIs "from the list of releases", tInfo["download"], tFile & ".tar.xz"

   -- A release without it: no file is named that is not there
   __GitHub empty, __Release("v1.2.4", true, "linux-x86_64.tar.xz,linux-arm64.tar.xz,linux-x86_64-gtk3.tar.xz.txt,linux-arm64-gtk3.tar.xz.txt")
   put __Latest() into tInfo
   TestAssertIs "a release without it", tInfo["status"], "update"
   TestAssert "names no file", tInfo["download"] is empty
   __GitHub empty, __Release("v1.2.4", true, empty) & "," & __Release("v1.2.3", true, __LinuxFiles())
   put __Latest() into tInfo
   TestAssert "nor another release's", tInfo["download"] is empty
end TestGTK3

-- A release whose first download for Linux uses GTK 3: now a copy that uses
-- GTK 2 is told of its own file, and one that uses GTK 3 is not
on TestGTK3First
   local tInfo, tAsked, tFile
   TestSkipIfNot "platform", "Linux"
   TestSkipIfNot "processor", "x86_64,arm64"
   put "OXT-Beyond-1.2.4-linux-" & the processor & "-gtk2" into tFile
   put empty into $APPDIR
   __GitHub __Release("v1.2.4", false, __LinuxFiles("-gtk2")), empty
   __Install "1.2.3", 2, false
   put __Latest() into tInfo
   TestAssertIs "the GTK 2 download", tInfo["download"], tFile & ".tar.xz"
   put __Window() into tAsked
   TestAssertIs "the window names it, first of all", tAsked["text"], \
         "This copy uses GTK 2, and the first download for Linux uses GTK 3 now. To stay on GTK 2, take" && \
         tFile & ".tar.xz from the release page." & return & return & \
         "What's new:" & return & "One fix" & return & return & kDownloads
   __Install "1.2.3", 2, true
   put __Latest() into tInfo
   TestAssertIs "a Core copy's", tInfo["download"], tFile & "-core.tar.xz"
   put __Folder(sFolder) into $APPDIR
   __Install "1.2.3", 2, false
   put __Latest() into tInfo
   TestAssertIs "an AppImage's", tInfo["download"], tFile & ".AppImage"
   put empty into $APPDIR

   __Install "1.2.3", 3, false
   put __Latest() into tInfo
   TestAssert "no file for a copy that uses GTK 3", tInfo["download"] is empty
   put __Window() into tAsked
   TestAssertIs "nor a word about one", tAsked["text"], "What's new:" & return & "One fix" & return & return & kDownloads
end TestGTK3First

-- The folder that a folder is in
private function __Folder pPath
   set the itemDelimiter to slash
   return item 1 to -2 of pPath
end __Folder
