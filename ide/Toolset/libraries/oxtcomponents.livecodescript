script "oxtComponents"
-- OXT-Beyond Experimental: the components that a Core download leaves out,
-- and Tools > Components..., which adds them.
--
-- A Core download is the whole program without the standalone runtimes
-- for other platforms and without the xTalk Suite extensions
-- (tools/oxt/components.py core). Each of those is a component on the
-- release, one zip a runtime and one an xTalk Suite member, listed with
-- its size and SHA-256 in the release's <root>-components.txt (the
-- index). This library reads the index, checks a download against it,
-- and installs and removes components:
--
--  * a runtime pack is unpacked into oxtEnvironmentUserRuntimePackPath()
--    ("<user Runtime folder>/<version>"), where the standalone builders
--    look for a target's runtime when the program's Runtime folder has
--    none (oxtSBRuntimeRootFor in revsblibrary). It serves this version
--    of the IDE only, as a runtime must match the IDE's engine. What it
--    put there is recorded in _components/<id>.txt beside it, and only a
--    runtime recorded there is ever removed;
--  * an extension pack holds one .lce a extension, which the IDE installs
--    as the Extension Manager installs any package
--    (oxtIDEExtensionInstall), into the user's extensions folder.
--
-- What it believes, and why:
--
--  * The index is read from this version's own release, at an address
--    made here (kReleases); every component's file name is the one the
--    release tools give it, so no address is ever taken from the index.
--    Before the version is released, a nightly build reads the index
--    and the packs of its own nightly, which carries them too
--    (tools/ci/nightly.py): the nightly whose notes name the commit the
--    IDE was built from (its .commit, which tools/oxt/package.py
--    writes), found in the site's list of releases, and only by a tag
--    of a nightly's shape (oxtComponentsNightlyTag). A nightly is
--    replaced by the next one, and another night's packs are another
--    build's, so an IDE whose nightly is gone is told to download the
--    newest one, never given another's.
--  * A download is used only when it is the size and the SHA-256 the
--    index gives. A file installed with Install from File... is checked
--    against the index too when there is one; without one, the IDE asks
--    first.
--  * Every pack is read before anything of it is written: its PACK.txt
--    must name this version, this kind and this component, a runtime
--    pack may only hold files in its own folder, by paths with no "..",
--    and an extension pack only the .lce files its PACK.txt lists.
--
-- A stack whose scripts call a missing extension's handlers is told of
-- once a session (oxtComponentsCheckStack, sent by the IDE's front script
-- when a stack opens), with a button that installs every one it is
-- missing on the spot (Install All, oxtComponentsInstallForStack). In a
-- full download, which has every component, nothing of this shows: there
-- is no Extensions/XTALK-COMPONENTS.txt (the catalog of the extensions a
-- Core left out), so oxtComponentsIsCore() is false.
--
-- The window is Toolset/palettes/components/revcomponents.livecodescript.
-- tests/lcs/components runs the reading, the checking and the installing
-- in the engine; tools/ci/tests/test_components_ide.py holds this script
-- to tools/oxt/components.py's formats; and the everyday IDE task
-- components-install installs a runtime pack in a real IDE.

constant kFormat = 1
constant kProduct = "OXT-Beyond"
constant kReleases = "https://github.com/SethMorrowSoftware/beyond-experimental/releases/download/v"
-- A nightly's own files (tools/ci/nightly.py): the address of its
-- release, before its tag; the list of releases that says which nightly
-- is this IDE's, at most kMaxListBytes; and where the newest nightly is
constant kNightlyFiles = "https://github.com/SethMorrowSoftware/beyond-experimental/releases/download/"
constant kReleaseList = "https://api.github.com/repos/SethMorrowSoftware/beyond-experimental/releases?per_page=20"
constant kNightlyPage = "https://github.com/SethMorrowSoftware/beyond-experimental/releases?q=nightly&expanded=true"
constant kMaxListBytes = 8388608
constant kCatalogName = "XTALK-COMPONENTS.txt"
constant kRecords = "_components"
-- No index is larger than this, and no pack
constant kMaxIndexBytes = 1048576
constant kMaxPackBytes = 2147483647
-- No pack holds more files than this
constant kMaxItems = 50000
-- Give up on the site after this many milliseconds without a byte
constant kTimeoutMilliseconds = 30000
-- A handler name shorter than this is not looked for in a stack's
-- scripts (it would be found in too many)
constant kMinHandlerChars = 5
-- What the index says a component is, at most (components.py ABOUT_MAX)
constant kMaxAboutChars = 400
-- The most characters of a dialog's heading that names extensions, which
-- has one line (a longer one says how many, cpHeading)
constant kHeadingChars = 40

-- The catalog of the extensions a Core left out (oxtComponentsCatalog),
-- read once; the stacks told of already, by file; the pack being
-- unpacked
local sCatalog, sCatalogRead, sTold, sUnpacked
-- True while oxtComponentsInstallAll installs
local sInstalling
-- Where the index and the packs come from: this version's release when
-- empty, else a folder holding a release's files (oxtComponentsSetSite)
local sSite
-- The nightly whose components this IDE takes, by version: its tag, set
-- when this version has no release (cpFindNightly)
local sNightly

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

on extensionInitialize
   if the target is not me then
      pass extensionInitialize
   end if
   set the _ideoverride of me to true
   if the long id of me is not among the lines of the backScripts then
      insert the script of me into back
   end if
end extensionInitialize

on extensionFinalize
   if the target is not me then
      pass extensionFinalize
   end if
   remove the script of me from back
end extensionFinalize

################################################################################
#
# What there is
#

-- The runtime packs, a line each: id, title and the folder under a
-- Runtime folder, separated by tabs (tools/oxt/components.py
-- RUNTIME_PACKS, which tools/ci/tests/test_components_ide.py holds this
-- to)
function oxtComponentsRuntimes
   local tOut
   put "windows-x86-64" & tab & "Windows (64-bit)" & tab & "Windows/x86-64" & return after tOut
   put "windows-x86-32" & tab & "Windows (32-bit)" & tab & "Windows/x86-32" & return after tOut
   put "linux-x86-64" & tab & "Linux (64-bit)" & tab & "Linux/x86-64" & return after tOut
   put "linux-x86-32" & tab & "Linux (32-bit)" & tab & "Linux/x86-32" & return after tOut
   put "linux-arm64" & tab & "Linux (ARM 64-bit)" & tab & "Linux/arm64" & return after tOut
   put "android" & tab & "Android" & tab & "Android" & return after tOut
   put "web" & tab & "Web (HTML5)" & tab & "Emscripten/js" after tOut
   return tOut
end oxtComponentsRuntimes

-- The folder of the runtime pId ("Windows/x86-64"), empty when there is
-- no such runtime
function oxtComponentsRuntimeFolder pId
   local tLine
   set the itemDelimiter to tab
   repeat for each line tLine in oxtComponentsRuntimes()
      if item 1 of tLine is pId then
         return item 3 of tLine
      end if
   end repeat
   return empty
end oxtComponentsRuntimeFolder

-- The version of this IDE, from the .version file of its tools folder
-- (as oxtEnvironmentUserRuntimePackPath reads it)
function oxtComponentsVersion
   local tFile, tVersion
   put oxtEnvironmentToolsPath() & "/.version" into tFile
   if there is no file tFile then
      return empty
   end if
   put url ("binfile:" & tFile) into tVersion
   try
      put textDecode(tVersion, "utf-8") into tVersion
   end try
   if tVersion is not empty and codepointToNum(codepoint 1 of tVersion) is 0xFEFF then
      delete codepoint 1 of tVersion
   end if
   replace numToCodepoint(13) with empty in tVersion
   put word 1 of line 1 of tVersion into tVersion
   if tVersion is empty or not matchText(tVersion, "^[0-9A-Za-z][0-9A-Za-z._+-]*$") then
      return empty
   end if
   return tVersion
end oxtComponentsVersion

-- The commit this IDE was built from: the .commit file of its tools
-- folder, beside .version (tools/oxt/package.py writes it), 40 hex
-- digits; empty when there is none (a source checkout, or a package made
-- before packages had one)
function oxtComponentsCommit
   local tFile, tCommit
   put oxtEnvironmentToolsPath() & "/.commit" into tFile
   if there is no file tFile then
      return empty
   end if
   put url ("binfile:" & tFile) into tCommit
   put textDecode(tCommit, "utf-8") into tCommit
   replace numToCodepoint(13) with empty in tCommit
   put word 1 of line 1 of tCommit into tCommit
   if not matchText(tCommit, "^[0-9a-f]{40}$") then
      return empty
   end if
   return tCommit
end oxtComponentsCommit

-- The address of the file pFile of the release of version pVersion
function oxtComponentsReleaseUrl pVersion, pFile
   return kReleases & pVersion & "/" & pFile
end oxtComponentsReleaseUrl

-- The address of the file pFile of the nightly tagged pTag, or empty when
-- pTag is not a nightly's tag (tools/ci/nightly.py: "nightly-" and the
-- cutoff's date and time, UTC)
function oxtComponentsNightlyUrl pTag, pFile
   if not matchText(pTag, "^nightly-[0-9]{4}-[0-9]{2}-[0-9]{2}-[0-9]{4}$") then
      return empty
   end if
   return kNightlyFiles & pTag & "/" & pFile
end oxtComponentsNightlyUrl

-- The tag of the nightly built from the commit pCommit, or empty: of the
-- releases pReleases (as oxtBeyondParseReleaseList gives them: "tag",
-- "notes", "draft"), the one that is not a draft, whose tag is a
-- nightly's and whose notes name pCommit as a commit its packages were
-- built from (the line tools/ci/nightly.py built writes: a platform's
-- build can be of an earlier commit than the night's, when only files it
-- leaves out changed since) or as the nightly's own (mark)
function oxtComponentsNightlyTag pReleases, pCommit
   local tKey, tTag
   if not matchText(pCommit, "^[0-9a-f]{40}$") then
      return empty
   end if
   repeat for each key tKey in pReleases
      put pReleases[tKey]["tag"] into tTag
      if pReleases[tKey]["draft"] is true or oxtComponentsNightlyUrl(tTag, "x") is empty then
         next repeat
      end if
      if pReleases[tKey]["notes"] contains ("<!-- nightly: built from " & pCommit & " -->") \
            or pReleases[tKey]["notes"] contains ("<!-- nightly: commit=" & pCommit & " cutoff=") then
         return tTag
      end if
   end repeat
   return empty
end oxtComponentsNightlyTag

-- The name of the index of version pVersion
function oxtComponentsIndexName pVersion
   return kProduct & "-" & pVersion & "-components.txt"
end oxtComponentsIndexName

-- The name the release gives the pack of kind pKind ("runtime" or
-- "extension") and id pId
function oxtComponentsPackName pVersion, pKind, pId
   return kProduct & "-" & pVersion & "-" & pKind & "-" & pId & ".zip"
end oxtComponentsPackName

################################################################################
#
# The index
#

-- The index pText (its text) of version pVersion, read. Returns an array:
-- "format", "version", "count" and each component by number, an array of
-- "kind", "id", "title", "file", "size", "sha256", "contents",
-- "requires", "about" (what it is), "home" and "docs" (for an extension,
-- the pages of its repository and of its documentation; empty for a
-- runtime, and in an index without them), "versions" (for an extension,
-- the version of each of its extensions in the order of "contents", a
-- comma apart; empty for a runtime, and in an index without them); or
-- "problem", a sentence that
-- says why it cannot be used.
function oxtComponentsParseIndex pText, pVersion
   local tOut, tLine, tEntry, tCount, tIds, tProblem
   put 0 into tCount
   if pText is empty then
      put "The list of components is empty." into tOut["problem"]
      return tOut
   end if
   if the number of bytes of pText > kMaxIndexBytes then
      put "The list of components is too long to be one." into tOut["problem"]
      return tOut
   end if
   replace numToCodepoint(13) with empty in pText
   set the itemDelimiter to tab
   repeat for each line tLine in pText
      if tLine is empty or char 1 of tLine is "#" then
         next repeat
      end if
      switch item 1 of tLine
         case "format"
            put item 2 of tLine into tOut["format"]
            break
         case "version"
            put item 2 of tLine into tOut["version"]
            break
         case "runtime"
         case "extension"
            if tOut["format"] is not kFormat or tOut["version"] is empty then
               put "The list of components does not say its format and version first." into tProblem
               exit repeat
            end if
            put cpIndexEntry(tLine, tOut["version"]) into tEntry
            if tEntry is not an array then
               put "The list of components has a line this IDE cannot read:" && tEntry into tProblem
               exit repeat
            end if
            if tIds[tEntry["id"]] is not empty then
               put "The list of components names" && tEntry["id"] && "twice." into tProblem
               exit repeat
            end if
            put true into tIds[tEntry["id"]]
            add 1 to tCount
            put tEntry into tOut[tCount]
            break
         default
            put "The list of components has a line this IDE cannot read." into tProblem
            exit repeat
      end switch
   end repeat
   if tProblem is empty and tOut["format"] is not kFormat then
      put "The list of components is of a format this IDE does not read." into tProblem
   end if
   if tProblem is empty and pVersion is not empty and tOut["version"] is not pVersion then
      put "The list of components is for version" && tOut["version"] & ", not for this IDE's" && pVersion & "." into tProblem
   end if
   if tProblem is not empty then
      put empty into tOut
      put tProblem into tOut["problem"]
      return tOut
   end if
   put tCount into tOut["count"]
   return tOut
end oxtComponentsParseIndex

-- One component line of the index, held to what the release tools write;
-- an array, or (not an array) the field that is not
private function cpIndexEntry pLine, pVersion
   local tEntry, tId, tPart
   set the itemDelimiter to tab
   -- (a last field that is empty is not an item; the release tools
   -- write eight fields, or eleven with what the component is and,
   -- for an extension, its repository and documentation, or twelve with
   -- its extensions' versions)
   if the number of items of pLine < 7 or the number of items of pLine > 12 then
      return "the number of fields"
   end if
   put item 1 of pLine into tEntry["kind"]
   put item 2 of pLine into tId
   put tId into tEntry["id"]
   put item 3 of pLine into tEntry["title"]
   put item 4 of pLine into tEntry["file"]
   put item 5 of pLine into tEntry["size"]
   put item 6 of pLine into tEntry["sha256"]
   put item 7 of pLine into tEntry["contents"]
   put item 8 of pLine into tEntry["requires"]
   put item 9 of pLine into tEntry["about"]
   put item 10 of pLine into tEntry["home"]
   put item 11 of pLine into tEntry["docs"]
   put item 12 of pLine into tEntry["versions"]
   if not matchText(tId, "^[a-z0-9][a-z0-9-]{0,63}$") then
      return "id"
   end if
   if the number of chars of tEntry["about"] > kMaxAboutChars or not matchText(tEntry["about"], "^[ -~]*$") then
      return "about"
   end if
   if not oxtComponentsIsLink(tEntry["home"]) then
      return "home"
   end if
   if not oxtComponentsIsLink(tEntry["docs"]) then
      return "docs"
   end if
   if tEntry["title"] is empty or the number of chars of tEntry["title"] > 80 or matchText(tEntry["title"], "[[:cntrl:]]") then
      return "title"
   end if
   if tEntry["file"] is not oxtComponentsPackName(pVersion, tEntry["kind"], tId) then
      return "file"
   end if
   if tEntry["size"] is not an integer or tEntry["size"] < 1 or tEntry["size"] > kMaxPackBytes then
      return "size"
   end if
   if not matchText(tEntry["sha256"], "^[0-9a-f]{64}$") then
      return "sha256"
   end if
   if tEntry["kind"] is "runtime" then
      if tEntry["contents"] is not oxtComponentsRuntimeFolder(tId) or tEntry["requires"] is not empty then
         return "contents"
      end if
      if tEntry["versions"] is not empty then
         return "versions"
      end if
   else
      set the itemDelimiter to comma
      if tEntry["contents"] is empty then
         return "contents"
      end if
      repeat for each item tPart in tEntry["contents"]
         if not cpIsExtensionId(tPart) then
            return "contents"
         end if
      end repeat
      repeat for each item tPart in tEntry["requires"]
         if not matchText(tPart, "^[a-z0-9][a-z0-9-]{0,63}$") then
            return "requires"
         end if
      end repeat
      -- (one version an extension, as the release tools write them,
      -- components.py VERSION_RE)
      if tEntry["versions"] is not empty then
         if the last char of tEntry["versions"] is comma or \
               the number of items of tEntry["versions"] is not the number of items of tEntry["contents"] then
            return "versions"
         end if
         repeat for each item tPart in tEntry["versions"]
            if not matchText(tPart, "^[0-9A-Za-z][0-9A-Za-z.+_-]{0,31}$") then
               return "versions"
            end if
         end repeat
      end if
   end if
   return tEntry
end cpIndexEntry

-- Whether pUrl is empty or a link the Components window opens: a page of
-- the xTalk Suite's repositories on GitHub, and nothing else (as the
-- release tools check it, tools/oxt/components.py LINK_RE). No ".."
-- anywhere: a browser resolves one, which would leave those pages.
function oxtComponentsIsLink pUrl
   return pUrl is empty or matchText(pUrl, "^(?!.*\.\.)https://github\.com/SethMorrowSoftware/[A-Za-z0-9._-]+(/[A-Za-z0-9._/-]*)?$")
end oxtComponentsIsLink

private function cpIsExtensionId pId
   return matchText(pId, "^[A-Za-z0-9][A-Za-z0-9._-]{0,127}$") and not (pId contains "..")
end cpIsExtensionId

-- The component pId of the read index pIndex, empty when it has none
function oxtComponentsEntry pIndex, pId
   local tIndex
   if pIndex["count"] is not an integer then
      return empty
   end if
   repeat with tIndex = 1 to pIndex["count"]
      if pIndex[tIndex]["id"] is pId then
         return pIndex[tIndex]
      end if
   end repeat
   return empty
end oxtComponentsEntry

-- The order to install the components pIds (ids, a comma or a line
-- apart) of the read index pIndex in, one id a line: each one after the
-- members its extensions need, and theirs (the index's "requires" names
-- only a member's own, so a member that one needs is looked at too),
-- none twice, and none this install has already. An id the index does
-- not list is left out. pHave, an array, says by id what this install
-- has (true or false) where a test gives it; for any other id the state
-- is asked (oxtComponentsHas).
function oxtComponentsPlan pIndex, pIds, pHave
   local tOut, tSeen, tId
   replace return with comma in pIds
   set the itemDelimiter to comma
   repeat for each item tId in pIds
      cpPlanAdd pIndex, word 1 to -1 of tId, pHave, tSeen, tOut, 0
   end repeat
   if the last char of tOut is return then
      delete the last char of tOut
   end if
   return tOut
end oxtComponentsPlan

private command cpPlanAdd pIndex, pId, pHave, @rSeen, @rOut, pDepth
   local tEntry, tNeed
   -- (a list that named a cycle is cut where it comes round)
   if pId is empty or rSeen[pId] is true or pDepth > 32 then
      exit cpPlanAdd
   end if
   put true into rSeen[pId]
   put oxtComponentsEntry(pIndex, pId) into tEntry
   if tEntry is not an array then
      exit cpPlanAdd
   end if
   if pHave[pId] is true or (pHave[pId] is not false and oxtComponentsHas(tEntry)) then
      exit cpPlanAdd
   end if
   set the itemDelimiter to comma
   repeat for each item tNeed in tEntry["requires"]
      cpPlanAdd pIndex, tNeed, pHave, rSeen, rOut, pDepth + 1
   end repeat
   put pId & return after rOut
end cpPlanAdd

-- Whether this install has the whole of the component pEntry (an entry
-- of the index, or of the window's list): a runtime the program has or
-- one added here, an extension component all of whose extensions are
-- installed
function oxtComponentsHas pEntry
   if pEntry["kind"] is "runtime" then
      return oxtComponentsRuntimeState(pEntry["id"]) is among the items of "added,program"
   end if
   return oxtComponentsExtensionState(pEntry) is among the items of "added,program"
end oxtComponentsHas

-- Empty when pData is the component pEntry (an entry of the index): its
-- size and its SHA-256; else a sentence that says it is not
function oxtComponentsCheck pData, pEntry
   if pEntry is not an array then
      return "There is no list to check the file against."
   end if
   if the number of bytes of pData is not pEntry["size"] then
      return "The file is not the" && pEntry["title"] && "component that the release lists: its size is not the listed one."
   end if
   if cpSha256(pData) is not pEntry["sha256"] then
      return "The file is not the" && pEntry["title"] && "component that the release lists: its SHA-256 is not the listed one."
   end if
   return empty
end oxtComponentsCheck

private function cpSha256 pData
   local tHex
   get binaryDecode("H*", messageDigest(pData, "sha-256"), tHex)
   return toLower(tHex)
end cpSha256

################################################################################
#
# A pack's PACK.txt
#

-- The text of a PACK.txt, read. Returns an array: "format", "version",
-- "kind", "id"; for a runtime pack "folder" and "modes" (a line a file
-- that is executable: its mode, a tab, its path); for an extension pack
-- "lces" (a line a package: its file, a tab, the extension's id, in the
-- order they are installed); or "problem".
function oxtComponentsParsePack pText
   local tOut, tLine, tProblem
   replace numToCodepoint(13) with empty in pText
   set the itemDelimiter to tab
   repeat for each line tLine in pText
      if tLine is empty then
         next repeat
      end if
      switch item 1 of tLine
         case "format"
         case "version"
         case "kind"
         case "id"
         case "folder"
            if tOut[item 1 of tLine] is not empty or the number of items of tLine is not 2 then
               put "PACK.txt names its" && item 1 of tLine && "more than once." into tProblem
            else
               put item 2 of tLine into tOut[item 1 of tLine]
            end if
            break
         case "mode"
            if the number of items of tLine is not 3 or not matchText(item 2 of tLine, "^[0-7]{3,4}$") then
               put "PACK.txt has a mode line this IDE cannot read." into tProblem
            else
               put item 2 to 3 of tLine & return after tOut["modes"]
            end if
            break
         case "lce"
            if the number of items of tLine is not 3 or item 2 of tLine is not (item 3 of tLine & ".lce") \
                  or not cpIsExtensionId(item 3 of tLine) then
               put "PACK.txt has a package line this IDE cannot read." into tProblem
            else
               put item 2 to 3 of tLine & return after tOut["lces"]
            end if
            break
         default
            put "PACK.txt has a line this IDE cannot read." into tProblem
      end switch
      if tProblem is not empty then
         exit repeat
      end if
   end repeat
   if tProblem is empty then
      if tOut["format"] is not kFormat then
         put "The file is a component of a format this IDE does not read." into tProblem
      else if tOut["kind"] is not "runtime" and tOut["kind"] is not "extension" then
         put "The file is not a component." into tProblem
      else if not matchText(tOut["id"], "^[a-z0-9][a-z0-9-]{0,63}$") or tOut["version"] is empty then
         put "The file is not a component." into tProblem
      else if tOut["kind"] is "runtime" and (tOut["lces"] is not empty or tOut["folder"] is empty) then
         put "The file is not a runtime." into tProblem
      else if tOut["kind"] is "extension" and (tOut["modes"] is not empty or tOut["folder"] is not empty or tOut["lces"] is empty) then
         put "The file is not an extension component." into tProblem
      end if
   end if
   if tProblem is not empty then
      put empty into tOut
      put tProblem into tOut["problem"]
      return tOut
   end if
   delete the last char of tOut["modes"]
   delete the last char of tOut["lces"]
   return tOut
end oxtComponentsParsePack

-- True when pPath, a path in a runtime pack, is a file in the runtime's
-- folder pFolder: no "..", no folder of its own, nothing a shell would
-- read as more than a name
private function cpIsRuntimePath pPath, pFolder
   local tPart
   if not (pPath begins with (pFolder & "/")) or char -1 of pPath is "/" then
      return false
   end if
   if pPath contains "\" or pPath contains ":" or pPath contains "'" or pPath contains quote \
         or matchText(pPath, "[[:cntrl:]]") then
      return false
   end if
   set the itemDelimiter to "/"
   repeat for each item tPart in pPath
      if tPart is empty or tPart is "." or tPart is ".." then
         return false
      end if
   end repeat
   return true
end cpIsRuntimePath

-- The kind and id of the pack in the zip file pZip, without installing
-- anything: an array of "kind", "id" and "version" as its PACK.txt says,
-- or "problem"
function oxtComponentsPackInfo pZip
   local tOut, tPack, tProblem, tError
   put cpOpen(pZip) into tProblem
   if tProblem is not empty then
      put tProblem into tOut["problem"]
      return tOut
   end if
   try
      put cpReadPack(pZip, tPack) into tProblem
   catch tError
      put "The file could not be read as a component." into tProblem
   end try
   cpClose pZip
   if tProblem is not empty then
      put tProblem into tOut["problem"]
      return tOut
   end if
   put tPack["kind"] into tOut["kind"]
   put tPack["id"] into tOut["id"]
   put tPack["version"] into tOut["version"]
   return tOut
end oxtComponentsPackInfo

private function cpOpen pZip
   local tResult, tError
   if there is no file pZip then
      return "There is no file" && pZip & "."
   end if
   try
      oxtZipOpenArchive pZip, "read"
      put the result into tResult
   catch tError
      put "error" into tResult
   end try
   if tResult is not empty then
      return "The file could not be opened as a component (it is not a zip file)."
   end if
   return empty
end cpOpen

private command cpClose pZip
   local tError
   try
      oxtZipCloseArchive pZip
   catch tError
   end try
end cpClose

-- The PACK.txt of the open zip pZip into rPack (oxtComponentsParsePack);
-- empty, or a sentence that says why it is not a component
private function cpReadPack pZip, @rPack
   local tItems, tData
   put oxtZipEnumerateItems(pZip) into tItems
   if line 1 of tItems is not "PACK.txt" then
      return "The file is not a component: it does not begin with PACK.txt."
   end if
   put empty into tData
   oxtZipExtractItemToVariable pZip, "PACK.txt", "tData"
   if the result is not empty or tData is empty then
      return "The file's PACK.txt could not be read."
   end if
   put oxtComponentsParsePack(textDecode(tData, "utf-8")) into rPack
   if rPack["problem"] is not empty then
      return rPack["problem"]
   end if
   put tData into rPack["text"]
   put tItems into rPack["items"]
   return empty
end cpReadPack

################################################################################
#
# Runtimes
#

-- "added" when the runtime pId was added (Tools > Components...),
-- "program" when the program's own Runtime folder has it, else "missing".
-- pRoot is the folder of the runtime packs (oxtEnvironmentUserRuntimePackPath()
-- when empty)
function oxtComponentsRuntimeState pId, pRoot, pProgramRoot
   local tFolder
   put oxtComponentsRuntimeFolder(pId) into tFolder
   if tFolder is empty then
      return "missing"
   end if
   if pRoot is empty then
      put cpPackRoot() into pRoot
   end if
   if pProgramRoot is empty then
      put oxtEnvironmentRuntimePath() into pProgramRoot
   end if
   if cpHasRuntime(pProgramRoot & "/" & tFolder) then
      return "program"
   end if
   if pRoot is not empty and there is a file (pRoot & "/" & kRecords & "/" & pId & ".txt") \
         and cpHasRuntime(pRoot & "/" & tFolder) then
      return "added"
   end if
   return "missing"
end oxtComponentsRuntimeState

-- A folder with a runtime in it, or in a folder directly inside it: a
-- name that begins with "Standalone" (as revsblibrary's oxtSBRuntimeIn)
private function cpHasRuntime pFolder
   local tSub, tNames
   if there is no folder pFolder then
      return false
   end if
   put files(pFolder) & return & folders(pFolder) into tNames
   filter tNames with "Standalone*"
   if tNames is not empty then
      return true
   end if
   repeat for each line tSub in folders(pFolder)
      if tSub is "." or tSub is ".." then
         next repeat
      end if
      put files(pFolder & "/" & tSub) & return & folders(pFolder & "/" & tSub) into tNames
      filter tNames with "Standalone*"
      if tNames is not empty then
         return true
      end if
   end repeat
   return false
end cpHasRuntime

-- The folder the runtimes added here are in (empty when the IDE has none)
function oxtComponentsUserRoot
   return cpPackRoot()
end oxtComponentsUserRoot

private function cpPackRoot
   local tRoot, tError
   try
      put oxtEnvironmentUserRuntimePackPath() into tRoot
   catch tError
      put empty into tRoot
   end try
   return tRoot
end cpPackRoot

-- Installs the runtime pack in the zip file pZip into pRoot (the folder
-- of the runtime packs, oxtEnvironmentUserRuntimePackPath() when empty).
-- pEntry is its entry in the index, or empty (Install from File... with
-- no index); pVersion is the IDE's version (oxtComponentsVersion() when
-- empty). The pack must be a runtime of that version, and of pEntry when
-- there is one. Its files are unpacked into a folder of their own
-- first, and put in place only when all of them are there, over the same
-- runtime added before. Returns in the result empty, or "error: " and a
-- sentence; nothing is changed then.
command oxtComponentsInstallRuntime pZip, pEntry, pVersion, pRoot
   local tProblem, tError, tStage, tPack, tFolder, tTarget, tLine, tParent
   if pVersion is empty then
      put oxtComponentsVersion() into pVersion
   end if
   if pRoot is empty then
      put cpPackRoot() into pRoot
   end if
   if pRoot is empty or pVersion is empty then
      return "error: This IDE's version could not be read, so it has no folder for runtimes."
   end if
   put pRoot & "/" & kRecords & "/staging" into tStage
   put cpOpen(pZip) into tProblem
   if tProblem is not empty then
      return "error:" && tProblem
   end if
   put empty into sUnpacked
   try
      put cpUnpackRuntime(pZip, pEntry, pVersion, tStage) into tProblem
   catch tError
      put "The file could not be unpacked." into tProblem
   end try
   cpClose pZip
   if tProblem is not empty then
      cpRemoveTree tStage, pRoot
      return "error:" && tProblem && "Nothing was installed."
   end if
   put sUnpacked into tPack
   put tPack["folder"] into tFolder
   -- executable again (revZip keeps no modes)
   if the platform is not "Win32" then
      set the itemDelimiter to tab
      repeat for each line tLine in tPack["modes"]
         get shell("chmod" && item 1 of tLine && cpShellQuote(tStage & "/" & item 2 of tLine))
      end repeat
   end if
   -- In place, over the runtime added before (and only one that was)
   put pRoot & "/" & tFolder into tTarget
   if there is a folder tTarget then
      if there is no file (pRoot & "/" & kRecords & "/" & tPack["id"] & ".txt") then
         cpRemoveTree tStage, pRoot
         return "error: There is a runtime in" && tTarget && "that was not added here, so it is left as it is. Nothing was installed."
      end if
      cpRemoveTree tTarget, pRoot
   end if
   set the itemDelimiter to "/"
   put item 1 to -2 of tTarget into tParent
   cpMakeFolder tParent
   rename folder (tStage & "/" & tFolder) to tTarget
   if there is no folder tTarget then
      cpRemoveTree tStage, pRoot
      return "error: The runtime could not be put in" && tTarget & "."
   end if
   put tPack["text"] into url ("binfile:" & pRoot & "/" & kRecords & "/" & tPack["id"] & ".txt")
   cpRemoveTree tStage, pRoot
   return empty
end oxtComponentsInstallRuntime

-- Unpacks the open runtime pack pZip into pStage; empty, or a sentence
private function cpUnpackRuntime pZip, pEntry, pVersion, pStage
   local tPack, tProblem, tItem, tDest, tCount, tLine
   put cpReadPack(pZip, tPack) into tProblem
   if tProblem is not empty then
      return tProblem
   end if
   if tPack["kind"] is not "runtime" then
      return "The file is an extension component, not a runtime."
   end if
   if tPack["version"] is not pVersion then
      return "The file is a runtime for OXT-Beyond Experimental" && tPack["version"] & ", not for this version (" & pVersion & ")."
   end if
   if oxtComponentsRuntimeFolder(tPack["id"]) is empty or tPack["folder"] is not oxtComponentsRuntimeFolder(tPack["id"]) then
      return "The file is not a runtime this IDE knows."
   end if
   if pEntry is an array and (pEntry["kind"] is not "runtime" or pEntry["id"] is not tPack["id"]) then
      return "The file is another component than" && pEntry["title"] & "."
   end if
   if the number of lines of tPack["items"] > kMaxItems + 1 then
      return "The file holds more files than a runtime does."
   end if
   cpRemoveTree pStage, pStage
   cpMakeFolder pStage
   if there is no folder pStage then
      return "The folder to unpack it in could not be made."
   end if
   put 0 into tCount
   repeat for each line tItem in tPack["items"]
      if tItem is "PACK.txt" then
         next repeat
      end if
      if not cpIsRuntimePath(tItem, tPack["folder"]) then
         return "The file holds a path that a runtime may not have."
      end if
      put pStage & "/" & tItem into tDest
      set the itemDelimiter to "/"
      cpMakeFolder item 1 to -2 of tDest
      oxtZipExtractItemToFile pZip, tItem, tDest
      if the result is not empty or there is no file tDest then
         return "The file could not be unpacked."
      end if
      add 1 to tCount
   end repeat
   if tCount is 0 then
      return "The file holds no runtime."
   end if
   set the itemDelimiter to tab
   repeat for each line tLine in tPack["modes"]
      if not cpIsRuntimePath(item 2 of tLine, tPack["folder"]) or there is no file (pStage & "/" & item 2 of tLine) then
         return "The file's PACK.txt names a file it does not hold."
      end if
   end repeat
   put tPack into sUnpacked
   return empty
end cpUnpackRuntime

-- Removes the runtime pId that was added (only one that was), from pRoot
-- (oxtEnvironmentUserRuntimePackPath() when empty). Returns in the result
-- empty, or "error: " and a sentence.
command oxtComponentsRemoveRuntime pId, pRoot
   local tFolder, tRecord, tParent
   put oxtComponentsRuntimeFolder(pId) into tFolder
   if tFolder is empty then
      return "error: There is no runtime" && pId & "."
   end if
   if pRoot is empty then
      put cpPackRoot() into pRoot
   end if
   put pRoot & "/" & kRecords & "/" & pId & ".txt" into tRecord
   if pRoot is empty or there is no file tRecord then
      return "error: This runtime was not added with Tools > Components..., so it is not removed here."
   end if
   cpRemoveTree pRoot & "/" & tFolder, pRoot
   if there is a folder (pRoot & "/" & tFolder) then
      return "error: The runtime's folder" && pRoot & "/" & tFolder && "could not be removed."
   end if
   delete file tRecord
   -- (and the platform's folder when nothing else is in it)
   set the itemDelimiter to "/"
   if the number of items of tFolder > 1 then
      put pRoot & "/" & item 1 of tFolder into tParent
      if cpIsEmpty(tParent) then
         delete folder tParent
      end if
   end if
   return empty
end oxtComponentsRemoveRuntime

-- The title of the runtime whose folder holds pEnginePath, a runtime the
-- standalone builder looked for in the program's Runtime folder or in the
-- runtime packs' and did not find: what Tools > Components... can add.
-- Empty when it is in no runtime's folder.
function oxtComponentsRuntimeTitleFor pEnginePath
   local tLine, tRoots, tRoot
   put oxtEnvironmentRuntimePath() into tRoots
   if cpPackRoot() is not empty then
      put return & cpPackRoot() after tRoots
   end if
   set the itemDelimiter to tab
   repeat for each line tLine in oxtComponentsRuntimes()
      repeat for each line tRoot in tRoots
         if tRoot is not empty and pEnginePath begins with (tRoot & "/" & item 3 of tLine & "/") then
            return item 2 of tLine
         end if
      end repeat
   end repeat
   return empty
end oxtComponentsRuntimeTitleFor

################################################################################
#
# Extensions
#

-- "added" when the IDE has every extension of pEntry (an extension
-- component) from the user's extensions folder, "program" when it has
-- them as part of the program, "part" when it has some of them, else
-- "missing"; "update" in place of "added" when the release lists a newer
-- version of one of them than the one installed (pEntry["versions"], an
-- entry of the index; the catalog of a Core install has no versions, so
-- an entry made from it is never "update")
function oxtComponentsExtensionState pEntry
   local tAll, tId, tHave, tCount, tOwn, tUser, tError
   try
      put oxtIDEExtensions() into tAll
      put oxtIDESpecialFolderPath("user extensions") into tUser
   catch tError
      return "missing"
   end try
   put 0 into tHave
   put 0 into tCount
   put 0 into tOwn
   set the itemDelimiter to comma
   repeat for each item tId in pEntry["contents"]
      add 1 to tCount
      if tAll[tId] is an array and tAll[tId]["status"] is "installed" then
         add 1 to tHave
         if tUser is not empty and tAll[tId]["install_path"] begins with tUser then
            add 1 to tOwn
         end if
      end if
   end repeat
   if tCount is 0 or tHave is 0 then
      return "missing"
   end if
   if tHave < tCount then
      return "part"
   end if
   if tOwn is tCount then
      if oxtComponentsUpdates(pEntry, tAll) is not empty then
         return "update"
      end if
      return "added"
   end if
   return "program"
end oxtComponentsExtensionState

-- The installed versions of the extensions of pEntry (an extension
-- component), a comma apart in the order of its contents: an empty item
-- for one not installed. pAll is oxtIDEExtensions(), when the caller has
-- it
function oxtComponentsInstalledVersions pEntry, pAll
   local tId, tOut, tError
   if pAll is not an array then
      try
         put oxtIDEExtensions() into pAll
      catch tError
         put empty into pAll
      end try
   end if
   set the itemDelimiter to comma
   repeat for each item tId in pEntry["contents"]
      if pAll[tId] is an array and pAll[tId]["status"] is "installed" then
         put pAll[tId]["version"] after tOut
      end if
      put comma after tOut
   end repeat
   delete the last char of tOut
   return tOut
end oxtComponentsInstalledVersions

-- The extensions of pEntry (an extension component of the index) that
-- are installed at an older version than the release lists, a line
-- each: the extension, a tab, the version installed, a tab, the
-- release's. Empty when the index gives no versions. pAll as for
-- oxtComponentsInstalledVersions
function oxtComponentsUpdates pEntry, pAll
   local tHave, tIndex, tOut, tIds
   if pEntry["versions"] is empty then
      return empty
   end if
   put oxtComponentsInstalledVersions(pEntry, pAll) into tHave
   put pEntry["contents"] into tIds
   set the itemDelimiter to comma
   repeat with tIndex = 1 to the number of items of tIds
      if item tIndex of tHave is not empty and \
            oxtComponentsNewer(item tIndex of pEntry["versions"], item tIndex of tHave) then
         put item tIndex of tIds & tab & item tIndex of tHave & tab & item tIndex of pEntry["versions"] & return after tOut
      end if
   end repeat
   delete the last char of tOut
   return tOut
end oxtComponentsUpdates

-- Whether the version pA is newer than pB: part by part, a "." or a "-"
-- apart, as whole numbers where both parts are, else as text, a part
-- that is not there counting as 0 ("1.2" is "1.2.0"). An empty pA is
-- never newer; any other pA is newer than an empty pB. (The xTalk Suite's
-- versions are whole numbers a "." apart; a pre-release part such as
-- "-rc.1" is compared as text, not as semantic versioning orders it.)
function oxtComponentsNewer pA, pB
   local tCount, tIndex, tA, tB
   if pA is empty then
      return false
   end if
   if pB is empty then
      return true
   end if
   replace "-" with "." in pA
   replace "-" with "." in pB
   set the itemDelimiter to "."
   put max(the number of items of pA, the number of items of pB) into tCount
   repeat with tIndex = 1 to tCount
      put item tIndex of pA into tA
      put item tIndex of pB into tB
      if tA is empty then
         put 0 into tA
      end if
      if tB is empty then
         put 0 into tB
      end if
      if tA is an integer and tB is an integer then
         if tA > tB then
            return true
         else if tA < tB then
            return false
         end if
      else if tA is not tB then
         return tA > tB
      end if
   end repeat
   return false
end oxtComponentsNewer

-- Installs the extension pack in the zip file pZip: its .lce packages, in
-- the order its PACK.txt gives, as the Extension Manager installs a
-- package (oxtIDEExtensionInstall). pEntry and pVersion as for
-- oxtComponentsInstallRuntime. Returns in the result empty, or "error: "
-- and a sentence.
command oxtComponentsInstallExtensions pZip, pEntry, pVersion
   local tProblem, tError, tFolder, tLces, tLine, tFile, tAll, tId
   if pVersion is empty then
      put oxtComponentsVersion() into pVersion
   end if
   put specialFolderPath("temporary") & "/OXT-Beyond Components" into tFolder
   put cpOpen(pZip) into tProblem
   if tProblem is not empty then
      return "error:" && tProblem
   end if
   try
      put cpUnpackExtensions(pZip, pEntry, pVersion, tFolder, tLces) into tProblem
   catch tError
      put "The file could not be unpacked." into tProblem
   end try
   cpClose pZip
   if tProblem is empty then
      set the itemDelimiter to tab
      repeat for each line tLine in tLces
         put tFolder & "/" & item 1 of tLine into tFile
         put item 2 of tLine into tId
         try
            oxtIDEExtensionInstall tFile
         catch tError
         end try
         put oxtIDEExtensions() into tAll
         if not (tAll[tId] is an array and tAll[tId]["status"] is "installed") then
            put "The extension" && tId && "could not be installed." into tProblem
            exit repeat
         end if
      end repeat
   end if
   cpRemoveTree tFolder, tFolder
   if tProblem is not empty then
      return "error:" && tProblem
   end if
   return empty
end oxtComponentsInstallExtensions

-- The .lce packages of the open extension pack pZip, into pFolder;
-- rLces their lines of its PACK.txt. Empty, or a sentence
private function cpUnpackExtensions pZip, pEntry, pVersion, pFolder, @rLces
   local tPack, tProblem, tLine, tItems, tWant, tDest
   put cpReadPack(pZip, tPack) into tProblem
   if tProblem is not empty then
      return tProblem
   end if
   if tPack["kind"] is not "extension" then
      return "The file is a runtime, not an extension component."
   end if
   if tPack["version"] is not pVersion then
      return "The file is an extension component for OXT-Beyond Experimental" && tPack["version"] & ", not for this version (" & pVersion & ")."
   end if
   if pEntry is an array and (pEntry["kind"] is not "extension" or pEntry["id"] is not tPack["id"]) then
      return "The file is another component than" && pEntry["title"] & "."
   end if
   -- PACK.txt and the packages it lists, and nothing else
   put "PACK.txt" into tWant
   set the itemDelimiter to tab
   repeat for each line tLine in tPack["lces"]
      put return & item 1 of tLine after tWant
   end repeat
   put tPack["items"] into tItems
   filter tItems without empty
   sort lines of tItems
   sort lines of tWant
   if tItems is not tWant then
      return "The file holds other files than the packages it lists."
   end if
   cpRemoveTree pFolder, pFolder
   cpMakeFolder pFolder
   repeat for each line tLine in tPack["lces"]
      put pFolder & "/" & item 1 of tLine into tDest
      oxtZipExtractItemToFile pZip, item 1 of tLine, tDest
      if the result is not empty or there is no file tDest then
         return "The file could not be unpacked."
      end if
   end repeat
   put tPack["lces"] into rLces
   return empty
end cpUnpackExtensions

-- Uninstalls the extensions of pEntry that the user's extensions folder
-- has, the last one first (as the Extension Manager uninstalls one).
-- Returns in the result empty, or "error: " and a sentence.
command oxtComponentsRemoveExtensions pEntry
   local tAll, tIds, tIndex, tId, tUser, tError
   put oxtIDEExtensions() into tAll
   put oxtIDESpecialFolderPath("user extensions") into tUser
   put pEntry["contents"] into tIds
   set the itemDelimiter to comma
   repeat with tIndex = the number of items of tIds down to 1
      put item tIndex of tIds into tId
      if tAll[tId] is an array and tAll[tId]["install_path"] begins with tUser then
         try
            oxtIDEExtensionUninstall tId
         catch tError
         end try
      end if
   end repeat
   put oxtIDEExtensions() into tAll
   repeat for each item tId in tIds
      if tAll[tId] is an array and tAll[tId]["install_path"] begins with tUser then
         return "error: The extension" && tId && "could not be removed."
      end if
   end repeat
   return empty
end oxtComponentsRemoveExtensions

################################################################################
#
# What a stack uses
#

-- True when this is a Core install: its Extensions folder has the
-- catalog of the xTalk Suite extensions it left out
function oxtComponentsIsCore
   local tCatalog
   put oxtComponentsCatalog() into tCatalog
   return tCatalog["count"] is an integer and tCatalog["count"] > 0
end oxtComponentsIsCore

-- The catalog of the extensions a Core left out
-- (Extensions/XTALK-COMPONENTS.txt), read once: as
-- oxtComponentsParseCatalog gives it
function oxtComponentsCatalog
   local tFile, tError
   if sCatalogRead is not true then
      put true into sCatalogRead
      put empty into sCatalog
      try
         put oxtEnvironmentToolsPath() & "/Extensions/" & kCatalogName into tFile
         if there is a file tFile then
            put oxtComponentsParseCatalog(textDecode(url ("binfile:" & tFile), "utf-8")) into sCatalog
         end if
      catch tError
         put empty into sCatalog
      end try
   end if
   return sCatalog
end oxtComponentsCatalog

-- The text of a catalog, read. Returns an array: "count", and each
-- member by number, an array of "id" (the member's component id),
-- "name", "extensions" and "handlers" (comma lists, the handlers a
-- script calls each extension's by); an empty array when it cannot be
-- read
function oxtComponentsParseCatalog pText
   local tOut, tLine, tCount, tAt, tMember, tFormat
   put false into tFormat
   replace numToCodepoint(13) with empty in pText
   set the itemDelimiter to tab
   put 0 into tCount
   repeat for each line tLine in pText
      if tLine is empty or char 1 of tLine is "#" then
         next repeat
      end if
      -- (its format first, and one this IDE reads)
      if not tFormat then
         if tLine is not ("format" & tab & kFormat) then
            return empty
         end if
         put true into tFormat
         next repeat
      end if
      if item 1 of tLine is not "extension" or not matchText(item 2 of tLine, "^[a-z0-9][a-z0-9-]{0,63}$") then
         next repeat
      end if
      put tAt[item 2 of tLine] into tMember
      if tMember is empty then
         add 1 to tCount
         put tCount into tMember
         put tMember into tAt[item 2 of tLine]
         put item 2 of tLine into tOut[tMember]["id"]
         put item 3 of tLine into tOut[tMember]["name"]
      end if
      put item 4 of tLine & comma after tOut[tMember]["extensions"]
      if item 5 of tLine is not empty then
         put item 5 of tLine & comma after tOut[tMember]["handlers"]
      end if
   end repeat
   repeat with tMember = 1 to tCount
      delete the last char of tOut[tMember]["extensions"]
      if tOut[tMember]["handlers"] is not empty then
         delete the last char of tOut[tMember]["handlers"]
      end if
   end repeat
   put tCount into tOut["count"]
   return tOut
end oxtComponentsParseCatalog

-- The members of pCatalog (oxtComponentsParseCatalog) whose handlers the
-- script text pScripts calls, a line each: the member's id, a tab, its
-- name, a tab, the handlers it calls (a comma list, the first few).
-- pSkip is a comma list of member ids not to look for (those installed)
function oxtComponentsUsedIn pScripts, pCatalog, pSkip
   local tWords, tOut, tMember, tHandler, tFound, tCount
   if pScripts is empty or pCatalog["count"] is not an integer then
      return empty
   end if
   put replaceText(pScripts, "[^A-Za-z0-9_]+", " ") into tWords
   split tWords by space as set
   repeat with tMember = 1 to pCatalog["count"]
      if pCatalog[tMember]["id"] is among the items of pSkip then
         next repeat
      end if
      put empty into tFound
      put 0 into tCount
      repeat for each item tHandler in pCatalog[tMember]["handlers"]
         if the number of chars of tHandler >= kMinHandlerChars and tWords[tHandler] is true then
            add 1 to tCount
            if tCount <= 3 then
               put tHandler & comma after tFound
            end if
         end if
      end repeat
      if tCount > 0 then
         delete the last char of tFound
         put pCatalog[tMember]["id"] & tab & pCatalog[tMember]["name"] & tab & tFound & return after tOut
      end if
   end repeat
   delete the last char of tOut
   return tOut
end oxtComponentsUsedIn

-- The scripts of the stack pStack, its substacks, their cards and every
-- control on them (up to a few thousand objects: enough to see what a
-- stack uses), as one text
function oxtComponentsScriptsOf pStack
   local tOut, tFile, tMain, tRefs, tStack, tRef, tCard, tControl, tCount, tError
   put 0 into tCount
   try
      -- the main stack by its file where it has one, as a name can be
      -- another open stack's too (the mainStack is a name)
      put the effective filename of pStack into tFile
      if tFile is not empty then
         put the long id of stack tFile into tMain
      else
         put the long id of stack (the mainStack of pStack) into tMain
      end if
      put tMain into tRefs
      repeat for each line tStack in the substacks of tMain
         if tStack is not empty then
            put return & the long id of stack tStack of tMain after tRefs
         end if
      end repeat
      repeat for each line tRef in tRefs
         put the script of tRef & return after tOut
         repeat with tCard = 1 to the number of cards of tRef
            put the script of card tCard of tRef & return after tOut
            repeat with tControl = 1 to the number of controls of card tCard of tRef
               put the script of control tControl of card tCard of tRef & return after tOut
               add 1 to tCount
               if tCount > 5000 then
                  return tOut
               end if
            end repeat
         end repeat
      end repeat
   catch tError
   end try
   return tOut
end oxtComponentsScriptsOf

-- Sent by the IDE's front script once a stack of the user's has opened:
-- in a Core install, when its scripts call an extension that is not
-- installed, the IDE says so, once a session a stack file, and offers to
-- add it
command oxtComponentsCheckStack pStack
   local tCatalog, tSkip, tMember, tUsed, tFile, tLine, tNames, tCalls, tSpec, tChoice, tEntry, tError
   local tIds, tThem, tAdd
   try
      if pStack is empty or not exists(pStack) then
         exit oxtComponentsCheckStack
      end if
      put oxtComponentsCatalog() into tCatalog
      if tCatalog["count"] is not an integer or tCatalog["count"] is 0 then
         exit oxtComponentsCheckStack
      end if
      -- (once a stack file; a stack not saved yet, by its main stack's name)
      put the effective filename of pStack into tFile
      if tFile is empty then
         put the mainStack of pStack into tFile
      end if
      if sTold[tFile] is true then
         exit oxtComponentsCheckStack
      end if
      put true into sTold[tFile]
      -- (the members whose extensions are all installed are not looked for)
      repeat with tMember = 1 to tCatalog["count"]
         put tCatalog[tMember]["extensions"] into tEntry["contents"]
         if oxtComponentsExtensionState(tEntry) is not "missing" and oxtComponentsExtensionState(tEntry) is not "part" then
            put tCatalog[tMember]["id"] & comma after tSkip
         end if
      end repeat
      put oxtComponentsUsedIn(oxtComponentsScriptsOf(pStack), tCatalog, tSkip) into tUsed
   catch tError
      exit oxtComponentsCheckStack
   end try
   if tUsed is empty then
      exit oxtComponentsCheckStack
   end if
   set the itemDelimiter to tab
   repeat for each line tLine in tUsed
      put item 1 of tLine & comma after tIds
      put item 2 of tLine & comma after tNames
      if tCalls is empty then
         put item 3 of tLine into tCalls
      end if
   end repeat
   delete the last char of tIds
   delete the last char of tNames
   replace comma with ", " in tCalls
   -- One button installs every one of them on the spot, with what they
   -- need (oxtComponentsInstallForStack): before, it opened Tools >
   -- Components... on the first, and each of the others had to be found
   -- and installed there one by one
   if the number of lines of tUsed > 1 then
      put "them" into tThem
      put "Install All" into tAdd
   else
      put "it" into tThem
      put "Install" into tAdd
   end if
   put "Components" into tSpec["title"]
   put cpHeading("This stack uses", tNames) into tSpec["heading"]
   put the short name of pStack into tSpec["subheading"]
   put "package" into tSpec["icon"]
   put "violet" into tSpec["tone"]
   if tSpec["heading"] is not ("This stack uses" && cpAndList(tNames)) then
      put "They are" && cpAndList(tNames) & "." & return & return into tSpec["text"]
   end if
   if tThem is "them" then
      put "Its scripts call" && tCalls && "and more from the xTalk Suite, which this Core install of OXT-Beyond Experimental does not have yet. " & \
            "Until they are installed, those calls stop the scripts with an error." & return & return & \
            "Install All installs all" && the number of lines of tUsed && "now, from this version's release, each checked before it is installed." after tSpec["text"]
   else
      put "Its scripts call" && tCalls && "from the xTalk Suite, which this Core install of OXT-Beyond Experimental does not have yet. " & \
            "Until it is installed, those calls stop the scripts with an error." & return & return & \
            "Install installs it now, from this version's release, checked before it is installed." into tSpec["text"]
   end if
   put "Not Now" & return & tAdd into tSpec["buttons"]
   put "Not Now" into tSpec["cancel"]
   if not oxtIDEKitDialog(tSpec, tChoice) then
      answer information "This stack uses" && cpAndList(tNames) & ", which this Core install does not have yet." & return & return & \
            tAdd && "installs" && tThem && "now." with "Not Now" or tAdd
      put it into tChoice
   end if
   if tChoice is tAdd then
      oxtComponentsInstallForStack tIds, the short name of pStack
      return the result
   end if
   return empty
end oxtComponentsCheckStack

-- The members of pIds (component ids, a comma list) that this install
-- leaves out and does not have yet, a comma list in pIds's order. Only a
-- Core install leaves any out (its catalog names them), so in a full
-- install this is empty: there, an extension that is not loaded was
-- turned off in the Extension Manager.
function oxtComponentsMissing pIds
   local tCatalog, tMember, tId, tEntry, tState, tOut
   put oxtComponentsCatalog() into tCatalog
   if tCatalog["count"] is not an integer then
      return empty
   end if
   set the itemDelimiter to comma
   repeat for each item tId in pIds
      put word 1 to -1 of tId into tId
      repeat with tMember = 1 to tCatalog["count"]
         if tCatalog[tMember]["id"] is not tId then
            next repeat
         end if
         put tCatalog[tMember]["extensions"] into tEntry["contents"]
         put oxtComponentsExtensionState(tEntry) into tState
         if (tState is "missing" or tState is "part") and tId is not among the items of tOut then
            put tId & comma after tOut
         end if
         exit repeat
      end repeat
   end repeat
   delete the last char of tOut
   return tOut
end oxtComponentsMissing

-- For a part of the IDE built on xTalk Suite extensions, pFeature (its
-- name: "xTalk Chat", "This game"): when this install leaves out members
-- of pIds (oxtComponentsMissing), says which, and why pFeature needs them
-- (pWhy, a sentence), and offers to install them on the spot, with what
-- they need (oxtComponentsInstallForStack). In a full install it says
-- nothing. Returns in the result empty when none is missing any longer
-- (none was, or they were installed), "not now" when the user chose not
-- to install them, or "error: " and a sentence.
command oxtComponentsOffer pIds, pFeature, pWhy
   local tMissing, tNames, tSpec, tChoice, tAdd, tThem, tEach
   put oxtComponentsMissing(pIds) into tMissing
   if tMissing is empty then
      return empty
   end if
   put cpNamesOf(tMissing) into tNames
   set the itemDelimiter to comma
   if the number of items of tMissing > 1 then
      put "Install All" into tAdd
      put "them" into tThem
      put "each checked before it is installed" into tEach
   else
      put "Install" into tAdd
      put "it" into tThem
      put "checked before it is installed" into tEach
   end if
   put "Components" into tSpec["title"]
   put cpHeading(pFeature && "needs", tNames) into tSpec["heading"]
   if tSpec["heading"] is (pFeature && "needs" && cpAndList(tNames)) then
      put "From the xTalk Suite" into tSpec["subheading"]
   else
      put cpAndList(tNames) into tSpec["subheading"]
   end if
   put "package" into tSpec["icon"]
   put "violet" into tSpec["tone"]
   put pWhy && "This Core install of OXT-Beyond Experimental leaves" && tThem && "out." & return & return & \
         tAdd && "installs" && tThem && "now, from this version's release," && tEach & "." into tSpec["text"]
   put "Not Now" & return & tAdd into tSpec["buttons"]
   put "Not Now" into tSpec["cancel"]
   if not oxtIDEKitDialog(tSpec, tChoice) then
      answer information pFeature && "needs" && cpAndList(tNames) & ", which this Core install leaves out." && pWhy & return & return & \
            tAdd && "installs" && tThem && "now." with "Not Now" or tAdd
      put it into tChoice
   end if
   if tChoice is not tAdd then
      return "not now"
   end if
   oxtComponentsInstallForStack tMissing, pFeature, true
   if the result is not empty then
      return the result
   end if
   put oxtComponentsMissing(pIds) into tMissing
   if tMissing is not empty then
      return "error:" && pFeature && "still needs" && cpAndList(cpNamesOf(tMissing)) & "."
   end if
   return empty
end oxtComponentsOffer

-- The names the catalog gives the members pIds (a comma list), a comma
-- list; an id it does not name stands for itself
private function cpNamesOf pIds
   local tCatalog, tMember, tId, tName, tOut
   put oxtComponentsCatalog() into tCatalog
   set the itemDelimiter to comma
   repeat for each item tId in pIds
      put tId into tName
      if tCatalog["count"] is an integer then
         repeat with tMember = 1 to tCatalog["count"]
            if tCatalog[tMember]["id"] is tId then
               put tCatalog[tMember]["name"] into tName
               exit repeat
            end if
         end repeat
      end if
      put tName & comma after tOut
   end repeat
   delete the last char of tOut
   return tOut
end cpNamesOf

-- The heading of a dialog that names the extensions pNames (a comma
-- list): pLead and their names, or, where those would not fit on the
-- heading's one line (kHeadingChars), pLead and how many
private function cpHeading pLead, pNames
   set the itemDelimiter to comma
   if the number of items of pNames > 1 and the number of chars of (pLead && cpAndList(pNames)) > kHeadingChars then
      return pLead && the number of items of pNames && "extensions"
   end if
   return pLead && cpAndList(pNames)
end cpHeading

-- "a, b and c" of the items pItems
private function cpAndList pItems
   local tHead
   set the itemDelimiter to comma
   if the number of items of pItems <= 1 then
      return pItems
   end if
   put item 1 to -2 of pItems into tHead
   replace comma with ", " in tHead
   return tHead & " and " & item -1 of pItems
end cpAndList

-- Forgets which stacks were told of (a test's)
command oxtComponentsForget
   put empty into sTold
   put false into sCatalogRead
   put empty into sCatalog
end oxtComponentsForget

################################################################################
#
# Fetching
#

-- Fetches the address pUrl, at most pMaxBytes. While it waits, sends
-- "oxtComponentsProgress pBytes, pTotal" to pTarget (when not empty).
-- Returns an array: "data", or "problem", a sentence ("missing" when the
-- site has no such file).
function oxtComponentsFetch pUrl, pMaxBytes, pTarget
   local tOldHeaders, tOldTimeout, tStatus, tLast, tDeadline, tProblem, tData, tOut, tError, tBytes, tTotal
   put the httpHeaders into tOldHeaders
   put the socketTimeoutInterval into tOldTimeout
   set the httpHeaders to "User-Agent: OXT-Beyond" & return & "Connection: close"
   set the socketTimeoutInterval to kTimeoutMilliseconds
   put empty into tProblem
   try
      try
         unload url pUrl
      catch tError
      end try
      load url pUrl
      put the milliseconds + 2 * kTimeoutMilliseconds into tDeadline
      repeat
         put urlStatus(pUrl) into tStatus
         if item 1 of tStatus is among the items of "cached,error,timeout" then
            exit repeat
         end if
         if item 1 of tStatus is "loading" and item 2 of tStatus is a number and item 2 of tStatus > pMaxBytes then
            put "The site sent more than the component's size." into tProblem
            exit repeat
         end if
         if tStatus is not tLast then
            put tStatus into tLast
            put the milliseconds + 2 * kTimeoutMilliseconds into tDeadline
            if pTarget is not empty and item 1 of tStatus is "loading" and item 2 of tStatus is a number then
               put item 2 of tStatus into tBytes
               put item 3 of tStatus into tTotal
               try
                  send "oxtComponentsProgress tBytes, tTotal" to pTarget
               catch tError
               end try
            end if
         end if
         if the milliseconds > tDeadline then
            put "The release's site did not answer in time." into tProblem
            exit repeat
         end if
         wait 40 milliseconds with messages
      end repeat
      if tProblem is empty then
         switch item 1 of urlStatus(pUrl)
            case "cached"
               put url pUrl into tData
               break
            case "timeout"
               put "The release's site did not answer in time." into tProblem
               break
            default
               put libUrlErrorData(pUrl) into tProblem
               if word 1 of tProblem is "error" and word 2 of tProblem is "404" then
                  put "missing" into tProblem
               else if word 1 of tProblem is "error" and word 2 of tProblem is an integer then
                  put "The release's site answered with an error (" & word 2 of tProblem & ")." into tProblem
               else
                  put "The release's site could not be reached. Check the internet connection." into tProblem
               end if
         end switch
      end if
   catch tError
      put "The release's site could not be reached. Check the internet connection." into tProblem
   end try
   try
      unload url pUrl
   catch tError
   end try
   set the httpHeaders to tOldHeaders
   set the socketTimeoutInterval to tOldTimeout
   if tProblem is empty and the number of bytes of tData > pMaxBytes then
      put "The site sent more than the component's size." into tProblem
   end if
   if tProblem is not empty then
      put tProblem into tOut["problem"]
      return tOut
   end if
   put tData into tOut["data"]
   return tOut
end oxtComponentsFetch

-- Where the components come from: pSite a folder that holds the files of
-- a release (a test's, or a release downloaded whole), or empty for this
-- version's release on its site. Nothing else is taken: an address is
-- always made here.
command oxtComponentsSetSite pSite
   if pSite is not empty and there is no folder pSite then
      return "error: There is no folder" && pSite & "."
   end if
   put pSite into sSite
   return empty
end oxtComponentsSetSite

function oxtComponentsSite
   return sSite
end oxtComponentsSite

-- The file pFile of the release of version pVersion, at most pMaxBytes:
-- as oxtComponentsFetch, from the release's site or the folder
-- oxtComponentsSetSite gave
private function cpFetchFile pVersion, pFile, pMaxBytes, pTarget
   local tOut, tPath
   if sSite is empty and sNightly[pVersion] is not empty then
      return oxtComponentsFetch(oxtComponentsNightlyUrl(sNightly[pVersion], pFile), pMaxBytes, pTarget)
   end if
   if sSite is empty then
      return oxtComponentsFetch(oxtComponentsReleaseUrl(pVersion, pFile), pMaxBytes, pTarget)
   end if
   put sSite & "/" & pFile into tPath
   if there is no file tPath then
      put "missing" into tOut["problem"]
      return tOut
   end if
   put url ("binfile:" & tPath) into tOut["data"]
   if the number of bytes of tOut["data"] > pMaxBytes then
      put empty into tOut
      put "The site sent more than the component's size." into tOut["problem"]
   end if
   return tOut
end cpFetchFile

-- This version's index, fetched and read (oxtComponentsParseIndex), or
-- "problem"
function oxtComponentsLoadIndex pVersion
   local tOut, tGot
   if pVersion is empty then
      put oxtComponentsVersion() into pVersion
   end if
   if pVersion is empty then
      put "This IDE's version could not be read." into tOut["problem"]
      return tOut
   end if
   -- (each load asks again which nightly is this IDE's: the one found
   -- before may have been replaced since)
   put empty into sNightly[pVersion]
   put cpFetchFile(pVersion, oxtComponentsIndexName(pVersion), kMaxIndexBytes, empty) into tGot
   if tGot["problem"] is "missing" and sSite is empty then
      -- (no release of this version: a nightly build's are on its nightly)
      put cpFindNightly(pVersion) into tOut["problem"]
      if tOut["problem"] is not empty then
         return tOut
      end if
      put cpFetchFile(pVersion, oxtComponentsIndexName(pVersion), kMaxIndexBytes, empty) into tGot
   end if
   if tGot["problem"] is "missing" then
      put "This version's release has no components to add. It may not be published yet, or it is a version made by hand." into tOut["problem"]
      return tOut
   end if
   if tGot["problem"] is not empty then
      put tGot["problem"] into tOut["problem"]
      return tOut
   end if
   return oxtComponentsParseIndex(textDecode(tGot["data"], "utf-8"), pVersion)
end oxtComponentsLoadIndex

-- The nightly of this IDE, for version pVersion, which has no release:
-- sets sNightly[pVersion] to its tag and returns empty, or returns a
-- sentence that says why there is none. The site's list of releases
-- says which nightly was built from this IDE's commit (its notes name
-- it); the newest nightly of another commit is another build, whose
-- runtimes need not match this IDE's engine, so it is never taken
private function cpFindNightly pVersion
   local tCommit, tGot, tList, tError, tTag
   put empty into sNightly[pVersion]
   put oxtComponentsCommit() into tCommit
   if tCommit is empty then
      return "This version's release has no components to add. It may not be published yet, or it is a version made by hand."
   end if
   put oxtComponentsFetch(kReleaseList, kMaxListBytes, empty) into tGot
   if tGot["problem"] is "missing" then
      return "This version's release has no components to add. It may not be published yet, or it is a version made by hand."
   end if
   if tGot["problem"] is not empty then
      return tGot["problem"]
   end if
   try
      put oxtBeyondParseReleaseList(textDecode(tGot["data"], "utf-8")) into tList
   catch tError
      put empty into tList
   end try
   put oxtComponentsNightlyTag(tList, tCommit) into tTag
   if tTag is empty then
      return "This version is not released yet, and the nightly this IDE came from is no longer on the site: each nightly replaces the one before, and components come only from an IDE's own release or nightly. Download the newest nightly (" & kNightlyPage & ") to add them, or a full download, which has them all."
   end if
   put tTag into sNightly[pVersion]
   return empty
end cpFindNightly

-- Downloads the component pEntry of version pVersion, checks it against
-- pEntry and installs it (and only then). pTarget gets
-- "oxtComponentsProgress" as for oxtComponentsFetch. Returns in the
-- result empty, or "error: " and a sentence.
command oxtComponentsDownloadAndInstall pEntry, pVersion, pTarget
   local tGot, tProblem, tFile, tResult
   if pVersion is empty then
      put oxtComponentsVersion() into pVersion
   end if
   put cpFetchFile(pVersion, pEntry["file"], pEntry["size"], pTarget) into tGot
   if tGot["problem"] is "missing" then
      return "error: The release does not have" && pEntry["file"] & "."
   end if
   if tGot["problem"] is not empty then
      return "error:" && tGot["problem"]
   end if
   put oxtComponentsCheck(tGot["data"], pEntry) into tProblem
   if tProblem is not empty then
      return "error:" && tProblem && "It was thrown away: nothing was installed."
   end if
   put specialFolderPath("temporary") & "/" & pEntry["file"] into tFile
   put tGot["data"] into url ("binfile:" & tFile)
   if the result is not empty then
      return "error: The download could not be kept for installing."
   end if
   put empty into tGot
   oxtComponentsInstallFile tFile, pEntry, pVersion
   put the result into tResult
   delete file tFile
   return tResult
end oxtComponentsDownloadAndInstall

-- Installs the component in the zip file pFile: a runtime or an
-- extension component, as its PACK.txt says. pEntry as for
-- oxtComponentsInstallRuntime. Returns in the result empty, or "error: "
-- and a sentence.
command oxtComponentsInstallFile pFile, pEntry, pVersion
   local tInfo
   put oxtComponentsPackInfo(pFile) into tInfo
   if tInfo["problem"] is not empty then
      return "error:" && tInfo["problem"]
   end if
   if tInfo["kind"] is "runtime" then
      oxtComponentsInstallRuntime pFile, pEntry, pVersion
   else
      oxtComponentsInstallExtensions pFile, pEntry, pVersion
   end if
   return the result
end oxtComponentsInstallFile

-- Removes the component pEntry that was added. Returns in the result
-- empty, or "error: " and a sentence.
command oxtComponentsRemove pEntry
   if pEntry["kind"] is "runtime" then
      oxtComponentsRemoveRuntime pEntry["id"]
   else
      oxtComponentsRemoveExtensions pEntry
   end if
   return the result
end oxtComponentsRemove

-- Opens Tools > Components..., on pMode ("runtimes" or "extensions") and
-- the component pId when given, with the components pSelect (ids, a
-- comma apart) ticked when given. Not in the web IDE.
command oxtComponentsShow pMode, pId, pSelect
   local tFile, tError
   if oxtEnvironmentIsWeb() then
      return empty
   end if
   put oxtIDESpecialFolderPath("Toolset") & "/palettes/components/revcomponents.livecodescript" into tFile
   try
      if there is no file tFile then
         throw "missing"
      end if
      dispatch "oxtComponentsShow" to stack tFile with pMode, pId, pSelect
      if it is not "handled" then
         throw "unhandled"
      end if
   catch tError
      answer error "The Components window could not open." with "OK"
      return "error: The Components window could not open."
   end try
   return empty
end oxtComponentsShow

-- Installs the components pIds (ids, a comma or a line apart) of the
-- release of pVersion, whose read index is pIndex, and the members they
-- need first (oxtComponentsPlan), one after the other: each is
-- downloaded, checked and installed as oxtComponentsDownloadAndInstall
-- does. One that fails does not stop the others, but one that needs it
-- is not installed. Before each, pTarget (when not empty) is sent
-- "oxtComponentsStep pNumber, pCount, pTitle, pSize", and while each
-- downloads "oxtComponentsProgress pBytes, pTotal". Returns an array:
-- "plan", the ids in the order they were taken; "installed", the ids
-- installed, a comma apart; "failed", a line for each that was not, as
-- id, tab, title, tab, why; "titles", the title of each by id; and
-- "count", "bytes", the plan's. One install at a time: while one is
-- going on, another is refused, with "problem" saying so and nothing
-- else done.
function oxtComponentsInstallAll pIndex, pIds, pVersion, pTarget
   local tOut, tError
   if sInstalling is true then
      put "Components are being installed already. Try again once that is done." into tOut["problem"]
      put 0 into tOut["count"]
      put 0 into tOut["bytes"]
      return tOut
   end if
   put true into sInstalling
   try
      put cpInstallAll(pIndex, pIds, pVersion, pTarget) into tOut
   catch tError
      put false into sInstalling
      throw tError
   end try
   put false into sInstalling
   return tOut
end oxtComponentsInstallAll

private function cpInstallAll pIndex, pIds, pVersion, pTarget
   local tOut, tPlan, tId, tEntry, tNumber, tNeed, tFailed, tResult, tWhy, tError
   if pVersion is empty then
      put oxtComponentsVersion() into pVersion
   end if
   put oxtComponentsPlan(pIndex, pIds) into tPlan
   put tPlan into tOut["plan"]
   put the number of lines of tPlan into tOut["count"]
   put 0 into tOut["bytes"]
   repeat for each line tId in tPlan
      put oxtComponentsEntry(pIndex, tId) into tEntry
      put tEntry["title"] into tOut["titles"][tId]
      if tEntry["size"] is an integer then
         add tEntry["size"] to tOut["bytes"]
      end if
   end repeat
   put 0 into tNumber
   repeat for each line tId in tPlan
      add 1 to tNumber
      put oxtComponentsEntry(pIndex, tId) into tEntry
      put empty into tWhy
      set the itemDelimiter to comma
      repeat for each item tNeed in tEntry["requires"]
         if tFailed[tNeed] is not empty then
            put "It needs" && tFailed[tNeed] & ", which was not installed." into tWhy
            exit repeat
         end if
      end repeat
      if tWhy is empty then
         -- (a window closed in the meantime is not told)
         if pTarget is not empty and exists(pTarget) then
            try
               dispatch "oxtComponentsStep" to pTarget with tNumber, tOut["count"], tEntry["title"], tEntry["size"]
            catch tError
            end try
         end if
         oxtComponentsDownloadAndInstall tEntry, pVersion, pTarget
         put the result into tResult
         if tResult begins with "error:" then
            put word 2 to -1 of tResult into tWhy
         end if
      end if
      if tWhy is empty then
         put tId & comma after tOut["installed"]
      else
         put tEntry["title"] into tFailed[tId]
         put tId & tab & tEntry["title"] & tab & tWhy & return after tOut["failed"]
      end if
   end repeat
   if the last char of tOut["installed"] is comma then
      delete the last char of tOut["installed"]
   end if
   if the last char of tOut["failed"] is return then
      delete the last char of tOut["failed"]
   end if
   return tOut
end cpInstallAll

-- Install All of the question a stack's missing extensions ask
-- (oxtComponentsCheckStack): installs the components pIds (a comma
-- apart) on the spot, in the small window
-- Toolset/palettes/components/revcomponentsprogress.livecodescript, which
-- shows how far it has got and then what was installed. pFor is the
-- stack's name, which the window shows. Where that window cannot open,
-- Tools > Components... opens with them ticked. Returns in the result
-- empty, or "error: " and a sentence.
command oxtComponentsInstallForStack pIds, pFor, pFeature
   local tFile, tError, tWin, tIndex, tVersion, tOut, tCount
   if oxtEnvironmentIsWeb() then
      return empty
   end if
   put oxtIDESpecialFolderPath("Toolset") & "/palettes/components/revcomponentsprogress.livecodescript" into tFile
   try
      if there is no file tFile then
         throw "missing"
      end if
      set the itemDelimiter to comma
      put the number of items of pIds into tCount
      dispatch "oxtComponentsProgressOpen" to stack tFile with tCount, pFor, pFeature
      if it is not "handled" then
         throw "unhandled"
      end if
      put the long id of stack tFile into tWin
   catch tError
      set the itemDelimiter to comma
      oxtComponentsShow "extensions", item 1 of pIds, pIds
      return the result
   end try
   put oxtComponentsVersion() into tVersion
   put oxtComponentsLoadIndex(tVersion) into tIndex
   if tIndex["problem"] is not empty then
      if exists(tWin) then
         dispatch "oxtComponentsProgressDone" to tWin with empty, tIndex["problem"], pIds
      end if
      return "error:" && tIndex["problem"]
   end if
   put oxtComponentsInstallAll(tIndex, pIds, tVersion, tWin) into tOut
   if exists(tWin) then
      dispatch "oxtComponentsProgressDone" to tWin with tOut, tOut["problem"], pIds
   end if
   if tOut["problem"] is not empty then
      return "error:" && tOut["problem"]
   end if
   -- (Tools > Components..., if it is open, shows what is here now)
   if there is a stack "revComponents" and the mode of stack "revComponents" is not 0 then
      dispatch "oxtComponentsRefresh" to stack "revComponents"
   end if
   if tOut["failed"] is not empty then
      set the itemDelimiter to tab
      return "error:" && item 2 of line 1 of tOut["failed"] && "was not installed:" && item 3 of line 1 of tOut["failed"]
   end if
   return empty
end oxtComponentsInstallForStack

################################################################################
#
# Files
#

private command cpMakeFolder pFolder
   local tPart, tAt
   set the itemDelimiter to "/"
   put empty into tAt
   repeat for each item tPart in pFolder
      if tAt is empty and tPart is empty then
         put "/" into tAt
         next repeat
      end if
      if tAt is empty or tAt is "/" then
         put tPart after tAt
      else
         put "/" & tPart after tAt
      end if
      if there is no folder tAt then
         create folder tAt
      end if
   end repeat
end cpMakeFolder

-- Deletes the folder pFolder and all in it, as the IDE's oxtDeleteFolder
-- does (rm -rf, rmdir /s /q: neither follows a link out of it), and only
-- a folder in pWithin (itself, or a folder inside it)
private command cpRemoveTree pFolder, pWithin
   if pFolder is empty or pWithin is empty or there is no folder pFolder then
      exit cpRemoveTree
   end if
   if pFolder is not pWithin and not (pFolder begins with (pWithin & "/")) then
      exit cpRemoveTree
   end if
   if pFolder contains "/../" or pFolder ends with "/.." or the number of chars of pFolder < 4 then
      exit cpRemoveTree
   end if
   if the platform is "Win32" then
      set the hideConsoleWindows to true
      replace "/" with "\" in pFolder
      get shell("rmdir /s /q" && quote & pFolder & quote)
   else
      get shell("rm -rf" && cpShellQuote(pFolder))
   end if
end cpRemoveTree

private function cpShellQuote pPath
   replace "'" with ("'" & "\" & "'" & "'") in pPath
   return "'" & pPath & "'"
end cpShellQuote

private function cpIsEmpty pFolder
   local tNames
   if there is no folder pFolder then
      return false
   end if
   put files(pFolder) into tNames
   if tNames is not empty then
      return false
   end if
   put folders(pFolder) into tNames
   filter tNames without "."
   filter tNames without ".."
   return tNames is empty
end cpIsEmpty
