script "revComponents"
-- OXT-Beyond Experimental: Tools > Components..., which adds what a Core
-- download leaves out: the standalone runtimes for other platforms, and
-- the xTalk Suite's extensions.
--
-- A switch above the list shows the runtimes or the extensions. Each has
-- a page that says whether this install has it (as part of the program,
-- or added here), what it is, and where it comes from. Install downloads
-- it from this version's release and installs it once it is the size and
-- the SHA-256 the release's list of components gives; an extension that
-- needs another member of the suite gets that one first. Remove takes
-- away one that was added here (never one that is part of the program).
-- Install from File... installs a component downloaded before, checked
-- against the release's list when it is at hand; when it is not, the
-- window asks first.
--
-- Each one this install does not have has a box in the list: a click on
-- the box (or Space, for the one in front) ticks it, Select All ticks
-- every one of the list, and Clear none. Install Selected installs all
-- that are ticked, in the runtimes and the extensions, with the members
-- they need first, one after the other ("2 of 5: Box3Dxt"); one that
-- fails does not stop the others, and the window says at the end which
-- were not installed and why (oxtComponentsInstallAll). Install, for the
-- one in front, is the same with one.
--
-- The reading, the checking and the installing are the library
-- oxtComponents' (Toolset/libraries/oxtcomponents.livecodescript); this
-- script lists and asks. The list needs nothing from the site: the
-- runtimes are the library's table and the extensions a Core left out
-- are in its catalog. The release's list is asked for when the window
-- opens, for the sizes and for Install.
--
-- It is drawn by revLearnKit, which is its behavior, as the Community
-- Stacks window is. It is a script-only stack, so it keeps no controls:
-- this script builds them when it opens. Its name begins with "rev", so
-- the IDE treats it as one of its own windows.
--
-- tests/lcs/components runs the library in the engine;
-- tools/ci/tests/test_components_ide.py holds this window's wiring; and
-- the IDE tour's step components runs the window on a release folder.

constant kWidth = 900
constant kHeight = 600
constant kSide = 264
constant kHeaderHeight = 96
constant kFootHeight = 66
constant kPad = 32
constant kIndexLine = 30
-- The boxes in the list, square
constant kTick = 16
-- Where the foot's buttons start
constant kFootLeft = 288

-- What the window lists ("runtimes" or "extensions"), the components of
-- it (an array by number, each an entry as the library's index gives
-- one), how many, and the one in front, by number
local sMode, sList, sCount, sPage
-- The release's list of components: "loading", "ready" or "problem";
-- the list read, and why there is none
local sIndexState, sIndex, sIndexProblem
-- This IDE's version; true while something is fetched or installed;
-- what the foot says meanwhile, and what is being downloaded
local sVersion, sBusy, sProgress, sDoing
-- The components ticked, by id (true), in the runtimes and the
-- extensions; what the foot says after an install
local sSelected, sNote
-- While Install Selected installs: the step in front, of how many, and
-- the share of it downloaded, for the bar
local sStep, sSteps, sShare
-- The component the list last brought into view, by number: the list
-- scrolls only to show a component newly in front, never because a box
-- was ticked (empty: the next one is brought into view)
local sFollowed

################################################################################
#
# Opening
#

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

-- Opens the window on pMode ("runtimes" or "extensions"), and on the
-- component pId when given, with the components pSelect (ids, a comma or
-- a line apart) ticked when given
command oxtComponentsShow pMode, pId, pSelect
   if pMode is not "extensions" then
      put "runtimes" into pMode
   end if
   if the mode of me is 0 then
      put pMode into sMode
      put empty into sPage
      put empty into sIndex
      put empty into sIndexProblem
      put "loading" into sIndexState
      put false into sBusy
      put empty into sProgress
      put empty into sSelected
      put empty into sNote
      put oxtComponentsVersion() into sVersion
      put empty into sFollowed
      cpTick pSelect, true
      cpFillList
      cpGoId pId
      modeless me
   else
      go me
      cpTick pSelect, true
      cpSwitch pMode
      cpGoId pId
      cpRenderAll
   end if
end oxtComponentsShow

-- Shows what this install has now: after an install the window did not
-- make (Install All, oxtComponentsInstallForStack)
command oxtComponentsRefresh
   if the mode of me is 0 or sBusy is true then
      exit oxtComponentsRefresh
   end if
   cpRenderAll
end oxtComponentsRefresh

-- Ticks the components pIds (ids, a comma or a line apart), or, with
-- pOn false, unticks them (a test's, as a click on their boxes)
command oxtComponentsSelect pIds, pOn
   if pOn is not false then
      put true into pOn
   end if
   cpTick pIds, pOn
   put empty into sNote
   cpRenderAll
end oxtComponentsSelect

-- The components ticked that Install Selected would install, a comma
-- apart, in the order of the release's list
function oxtComponentsSelected
   return cpSelectedIds()
end oxtComponentsSelected

-- Install Selected, as its button (a test's). Returns in the result
-- empty, or "error: " and a sentence.
command oxtComponentsInstallSelected
   cpInstallIds cpSelectedIds()
   return the result
end oxtComponentsInstallSelected

-- What the window lists: "runtimes" or "extensions"
function oxtComponentsMode
   return sMode
end oxtComponentsMode

-- The component in front (an entry; empty when there is none)
function oxtComponentsShown
   if sPage is an integer and sList[sPage] is an array then
      return sList[sPage]
   end if
   return empty
end oxtComponentsShown

-- The state of the release's list: "loading", "ready" or "problem"
function oxtComponentsState
   return sIndexState
end oxtComponentsState

-- The components listed, a line each: id, a tab and its state
function oxtComponentsListed
   local tOut, tIndex
   repeat with tIndex = 1 to sCount
      put sList[tIndex]["id"] & tab & cpStateOf(sList[tIndex]) & return after tOut
   end repeat
   delete the last char of tOut
   return tOut
end oxtComponentsListed

on preOpenStack
   local tSaved, tError
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   try
      cpUseKit
      get lkReadAppearance()
      cpBuild
      cpPlace
      cpRenderAll
      -- (a script-only stack is made invisible when it is loaded)
      show me
   catch tError
      cpRestore tSaved
      throw tError
   end try
   cpRestore tSaved
end preOpenStack

private command cpRestore pSaved
   if pSaved is not empty and there is a stack pSaved then
      set the defaultStack to pSaved
   end if
end cpRestore

on openStack
   lkStartTicking
   lkEnter "side"
   lkFollowAppearance
   if sIndexState is "loading" then
      send "cpLoadIndex" to me in 60 milliseconds
   end if
end openStack

on closeStack
   lkStopTicking
end closeStack

-- The desktop switched between light and dark (revLearnKit): built again
-- in the other colours, showing what it showed
on lkAppearanceChanged
   if there is no field "page" of me then
      exit lkAppearanceChanged
   end if
   lock screen
   lkClear
   cpBuild
   cpRenderAll
   lkEnter "side"
   unlock screen
end lkAppearanceChanged

-- A link of a component's page: its repository or its documentation,
-- opened in the browser. Only a page of the xTalk Suite's repositories
-- on GitHub is opened (oxtComponentsIsLink), as the index is checked to
-- give no other
on linkClicked pLink
   local tError
   if pLink is empty then
      exit linkClicked
   end if
   try
      if oxtComponentsIsLink(pLink) then
         launch url pLink
      end if
   catch tError
   end try
end linkClicked

-- Escape closes it; Space ticks the component in front, or unticks it
on rawKeyDown pKey
   if pKey is 65307 then
      close me
   else if pKey is 32 and sBusy is not true and sPage is an integer and cpCanTick(sList[sPage]) then
      cpTick sList[sPage]["id"], sSelected[sList[sPage]["id"]] is not true
      put empty into sNote
      cpRenderAll
   else
      pass rawKeyDown
   end if
end rawKeyDown

on arrowKey pKey
   switch pKey
      case "up"
      case "left"
         cpStep -1
         break
      case "down"
      case "right"
         cpStep 1
         break
      default
         pass arrowKey
   end switch
end arrowKey

-- The kit is this stack's behavior (see revLearnKit)
private command cpUseKit
   local tKit
   if the behavior of me is not empty then
      exit cpUseKit
   end if
   if there is no stack "revLearnKit" then
      put cpToolset() & "/palettes/learn/revlearnkit.livecodescript" into tKit
      if there is no file tKit then
         throw "no revLearnKit"
      end if
      -- (naming the file loads the stack)
      get the short name of stack tKit
   end if
   set the behavior of me to the long id of stack "revLearnKit"
end cpUseKit

-- The IDE's Toolset folder, from this stack's file
private function cpToolset
   set the itemDelimiter to slash
   return item 1 to -4 of the filename of me
end cpToolset

-- In the middle of the screen, a little above it
private command cpPlace
   local tScreen
   put the screenRect into tScreen
   set the rect of me to 0, 0, kWidth, kHeight
   set the topLeft of me to (item 1 of tScreen + item 3 of tScreen - the width of me) div 2, lkMiddleTop(the height of me, 20)
end cpPlace

################################################################################
#
# The list
#

-- The components of sMode, from what this install knows: the runtimes'
-- table, and the catalog of the extensions a Core left out (or, in a full
-- install, which has no catalog, the release's list's). The release's
-- list adds the size and the file of each.
private command cpFillList
   local tLine, tEntry, tCatalog, tMember, tIndex, tKeep
   put sList[sPage]["id"] into tKeep
   put empty into sList
   put 0 into sCount
   if sMode is "runtimes" then
      set the itemDelimiter to tab
      repeat for each line tLine in oxtComponentsRuntimes()
         put empty into tEntry
         put "runtime" into tEntry["kind"]
         put item 1 of tLine into tEntry["id"]
         put item 2 of tLine into tEntry["title"]
         put item 3 of tLine into tEntry["contents"]
         cpAdd tEntry
      end repeat
   else
      put oxtComponentsCatalog() into tCatalog
      if tCatalog["count"] is an integer and tCatalog["count"] > 0 then
         repeat with tMember = 1 to tCatalog["count"]
            put empty into tEntry
            put "extension" into tEntry["kind"]
            put tCatalog[tMember]["id"] into tEntry["id"]
            put tCatalog[tMember]["name"] into tEntry["title"]
            put tCatalog[tMember]["extensions"] into tEntry["contents"]
            put tCatalog[tMember]["handlers"] into tEntry["handlers"]
            cpAdd tEntry
         end repeat
      else if sIndexState is "ready" then
         repeat with tIndex = 1 to sIndex["count"]
            if sIndex[tIndex]["kind"] is "extension" then
               cpAdd sIndex[tIndex]
            end if
         end repeat
      end if
   end if
   put empty into sPage
   if sCount > 0 then
      put 1 into sPage
   end if
   cpGoId tKeep
end cpFillList

-- Lists pEntry, with what the release's list says of it when it is read
private command cpAdd pEntry
   local tListed, tKey
   if sIndexState is "ready" then
      put oxtComponentsEntry(sIndex, pEntry["id"]) into tListed
      if tListed is an array and tListed["kind"] is pEntry["kind"] then
         repeat for each key tKey in tListed
            put tListed[tKey] into pEntry[tKey]
         end repeat
         put true into pEntry["listed"]
      end if
   end if
   add 1 to sCount
   put pEntry into sList[sCount]
end cpAdd

-- To the component pId, when it is listed
private command cpGoId pId
   local tIndex
   if pId is empty then
      exit cpGoId
   end if
   repeat with tIndex = 1 to sCount
      if sList[tIndex]["id"] is pId then
         put tIndex into sPage
         exit cpGoId
      end if
   end repeat
end cpGoId

-- "added", "program", "part" (an extension component some of whose
-- extensions are installed), "update" (one added whose release has a
-- newer version, oxtComponentsUpdates) or "missing"
private function cpStateOf pEntry
   if pEntry["kind"] is "runtime" then
      return oxtComponentsRuntimeState(pEntry["id"])
   end if
   return oxtComponentsExtensionState(pEntry)
end cpStateOf

-- The release's list of components, asked for; then the list again
on cpLoadIndex
   local tOut
   if sBusy is true or the mode of me is 0 then
      exit cpLoadIndex
   end if
   put true into sBusy
   put "loading" into sIndexState
   put "Asking this version's release for its list of components" into sProgress
   cpRenderAll
   put oxtComponentsLoadIndex(sVersion) into tOut
   put false into sBusy
   put empty into sProgress
   if the mode of me is 0 then
      exit cpLoadIndex
   end if
   if tOut["problem"] is not empty then
      put "problem" into sIndexState
      put tOut["problem"] into sIndexProblem
      put empty into sIndex
   else
      put "ready" into sIndexState
      put empty into sIndexProblem
      put tOut into sIndex
   end if
   cpFillList
   cpRenderAll
end cpLoadIndex

-- Lists the runtimes (pMode "runtimes") or the extensions ("extensions")
private command cpSwitch pMode
   if pMode is not "extensions" then
      put "runtimes" into pMode
   end if
   if pMode is sMode or sBusy is true then
      exit cpSwitch
   end if
   put pMode into sMode
   put empty into sPage
   put empty into sFollowed
   -- (what an install or a removal did is said on the list it was done
   -- from, and not under the other one)
   put empty into sNote
   cpFillList
   if there is a field "idx" of me then
      set the vScroll of field "idx" of me to 0
   end if
   cpRenderAll
end cpSwitch

################################################################################
#
# Building the window
#

private command cpBuild
   local tSaved, tObj
   if there is a field "page" of me then
      exit cpBuild
   end if
   -- (a new list starts at its top: it brings the one in front into view)
   put empty into sFollowed
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   lock screen
   lock messages
   set the label of me to "Components"
   set the resizable of me to false
   set the destroyStack of me to true
   set the rect of me to 0, 0, kWidth, kHeight
   set the backgroundColor of me to lkColor("bg")
   -- (a component's links: its repository and its documentation)
   set the linkColor of me to lkAccentInk(lkColor("violet"))
   set the linkHiliteColor of me to lkAccentInk(lkColor("pink"))
   set the linkVisitedColor of me to lkAccentInk(lkColor("violet"))
   set the underlineLinks of me to false
   cpBuildSide
   cpBuildHeader

   -- The page
   put lkBox("pageBg", lkR(kSide + kPad - 8, kHeaderHeight + 4, kWidth - kPad + 8, kHeight - kFootHeight), \
         lkColor("panel"), 16, empty) into tObj
   lkBorder tObj, lkColor("line")
   put lkLabel("page", lkR(kSide + kPad + 8, kHeaderHeight + 18, kWidth - kPad - 18, kHeight - kFootHeight - 12), \
         empty, 14, lkColor("soft"), empty) into tObj
   set the textHeight of tObj to 21
   set the vScrollbar of tObj to true
   set the rightMargin of tObj to 14
   lkPageEnd tObj
   if lkDark() then
      lkScroller "pageThumb", tObj, "148,163,184", 45, empty
   else
      lkScroller "pageThumb", tObj, "100,116,139", 45, empty
   end if
   lkScroller "idxThumb", the long id of field "idx", "255,255,255", 70, empty

   -- The foot: Install Selected for the ones ticked, and what to do with
   -- the component in front (cpRender shows the ones that fit and lines
   -- them up from the left)
   get lkButton("installSel", kFootLeft, kHeight - kFootHeight + 16, 34, "Install Selected", "package", "primary", \
         lkColor("violet"), empty, "install-selected", 0)
   get lkButton("install", kFootLeft, kHeight - kFootHeight + 16, 34, "Install", "package", "primary", \
         lkColor("violet"), empty, "install", 0)
   get lkButton("remove", kFootLeft, kHeight - kFootHeight + 16, 34, "Remove", "x", "ghost", \
         lkColor("violet"), empty, "remove", 0)
   get lkButton("again", kFootLeft, kHeight - kFootHeight + 16, 34, "Try Again", "rotate-cw", "ghost", \
         lkColor("violet"), empty, "again", 0)
   -- (how many are ticked, a hint, or what an install did)
   put lkLabel("footInfo", lkR(kFootLeft, kHeight - kFootHeight + 24, kWidth - kPad + 8, kHeight - kFootHeight + 44), \
         empty, 13, lkColor("muted"), empty) into tObj
   set the dontWrap of tObj to true
   put lkLabel("progress", lkR(kFootLeft, kHeight - kFootHeight + 18, kWidth - kPad + 8, kHeight - kFootHeight + 38), \
         empty, 13, lkColor("soft"), empty) into tObj
   set the dontWrap of tObj to true
   -- (how far Install Selected has got)
   put lkBox("barTrack", lkR(kFootLeft, kHeight - kFootHeight + 44, kWidth - kPad + 8, kHeight - kFootHeight + 50), \
         lkColor("line"), 3, empty) into tObj
   put lkBox("barFill", lkR(kFootLeft, kHeight - kFootHeight + 44, kFootLeft + 6, kHeight - kFootHeight + 50), \
         lkColor("violet"), 3, empty) into tObj
   lkGradient tObj, lkAccentRamp("139,92,246|20,184,166", "tile"), kFootLeft & "," & (kHeight - kFootHeight + 44), \
         (kWidth - kPad + 8) & "," & (kHeight - kFootHeight + 44)
   unlock messages
   unlock screen
   cpRestore tSaved
end cpBuild

private command cpBuildSide
   local tObj, tHalf
   put lkBox("sideBg", lkR(0, 0, kSide, kHeight), lkColor("side"), 0, empty) into tObj
   lkGradient tObj, lkSideRamp(), "0,0", "0," & kHeight
   -- The mark
   put lkBox("sideMark", "20,22,56,58", lkColor("violet"), 22, empty) into tObj
   lkGradient tObj, lkAccentRamp("139,92,246|20,184,166", "tile"), "20,22", "56,58"
   lkGlow tObj, lkAccentFor("139,92,246"), 16, 110
   get lkIcon("sideMarkIcon", "package", "255,255,255", "28,30,48,50", empty)
   get lkLabel("sideTitle", lkR(66, 21, kSide - 8, 45), "Components", 18, "255,255,255", empty)
   put lkLabel("sideSub", lkR(66, 45, kSide - 8, 61), "What this install can add", 11, lkColor("sideMuted"), empty) into tObj
   set the dontWrap of tObj to true
   repeat while the formattedWidth of tObj > the width of tObj and the textSize of tObj > 9
      set the textSize of tObj to the textSize of tObj - 1
   end repeat

   -- Runtimes or extensions. (Two buttons side by side are each half the
   -- side bar wide: "Extensions" was wider, and ended at the bar's edge.)
   put (kSide - 36) div 2 into tHalf
   get lkButton("modeRuntimes", 14, 80, 30, "Runtimes", "hard-drive", "dark", lkColor("violet"), empty, "mode-runtimes", \
         tHalf, empty, tHalf)
   get lkButton("modeExtensions", kSide - 14 - tHalf, 80, 30, "Extensions", "puzzle", "dark", \
         lkColor("violet"), empty, "mode-extensions", tHalf, empty, tHalf)

   -- The index: a component a line, with a box before each one this
   -- install does not have
   put lkLabel("idx", lkR(8, 122, kSide - 8, kHeight - 98), empty, 14, lkColor("sideInk"), empty) into tObj
   set the autoHilite of tObj to true
   lkSelectedInk tObj, "255,255,255"
   set the dontWrap of tObj to true
   lkListLines tObj, kIndexLine, 12
   set the threeDHilite of tObj to false
   set the hiliteColor of tObj to lkMix(lkColor("side2"), lkColor("violet"), 0.45)
   cpBuildTicks

   -- Tick all of the list, or none
   get lkButton("selAll", 14, kHeight - 88, 30, "Select All", "check", "dark", lkColor("violet"), empty, "select-all", \
         tHalf, empty, tHalf)
   get lkButton("selNone", kSide - 14 - tHalf, kHeight - 88, 30, "Clear", "x", "dark", \
         lkColor("violet"), empty, "select-none", tHalf, empty, tHalf)

   get lkLabel("navCount", lkR(0, kHeight - 42, kSide, kHeight - 26), empty, 12, lkColor("sideMuted"), empty, "center")
end cpBuildSide

-- The boxes the list shows (cpTickHtml), hidden images it shows inline:
-- one not ticked, one ticked, a check for one this install has, and
-- nothing (for one the release does not list), all as wide, so the names
-- line up. OXT-Beyond Experimental: a ticked one is purple, or has the
-- colour chosen for the IDE
private command cpBuildTicks
   local tObj, tName, tSvg, tHead, tFill, tEdge
   put lkAccentFor("139,92,246") into tFill
   put "196,181,253" into tEdge
   if tFill is not "139,92,246" then
      put lkMix(tFill, "255,255,255", 0.5) into tEdge
   end if
   put "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16' fill='none'>" into tHead
   repeat for each item tName in "tickOff,tickOn,tickHave,tickNone"
      switch tName
         case "tickOff"
            put tHead & "<rect x='1.75' y='1.75' width='12.5' height='12.5' rx='3.5' stroke='#94a3b8' stroke-width='1.5'/></svg>" into tSvg
            break
         case "tickOn"
            put tHead & "<rect x='1' y='1' width='14' height='14' rx='4' fill='" & lkHex(tFill) & "' stroke='" & lkHex(tEdge) & "' stroke-width='1'/>" & \
                  "<path d='M4.5 8.2l2.3 2.3 4.7-4.9' stroke='#ffffff' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'/></svg>" into tSvg
            break
         case "tickHave"
            put tHead & "<path d='M3.5 8.4l2.9 2.9 6.1-6.3' stroke='#64748b' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'/></svg>" into tSvg
            break
         default
            put tHead & "</svg>" into tSvg
      end switch
      put lkDrawing(tName, tSvg, lkR(0, 0, kTick, kTick), empty) into tObj
      set the visible of tObj to false
   end repeat
end cpBuildTicks

private command cpBuildHeader
   local tObj
   put lkLabel("hdrTitle", lkR(kSide + kPad, 16, kWidth - 230, 50), empty, 26, lkColor("ink"), empty) into tObj
   set the dontWrap of tObj to true
   put lkLabel("hdrTag", lkR(kSide + kPad, 52, kWidth - 230, 70), empty, 13, lkColor("soft"), empty) into tObj
   set the dontWrap of tObj to true
   put lkBox("hdrLine", lkR(kSide + kPad, 78, kSide + kPad + 56, 81), lkAccentInk(lkColor("violet")), 3, empty) into tObj
   get lkButton("file", 0, 24, 32, "Install from File...", "folder-open", "ghost", lkColor("violet"), \
         empty, "file", 0)
   set the right of group "file" to kWidth - kPad + 8
   lkRestAt "file"
end cpBuildHeader

-- The switch shows which list is in front
private command cpSyncSwitch
   local tName, tOn
   repeat for each item tName in "modeRuntimes,modeExtensions"
      put (tName is "modeExtensions") is (sMode is "extensions") into tOn
      if tOn then
         lkSetLook tName, "bg0", lkMix(lkColor("side2"), lkColor("violet"), 0.45)
         lkSetLook tName, "bg1", lkMix(lkColor("side2"), lkColor("violet"), 0.55)
         lkSetLook tName, "ink0", "255,255,255"
      else
         lkSetLook tName, "bg0", lkColor("side2")
         lkSetLook tName, "bg1", lkColor("sideLine")
         lkSetLook tName, "ink0", lkColor("sideInk")
      end if
      lkApply tName
   end repeat
end cpSyncSwitch

################################################################################
#
# The sidebar
#

-- The index: every component of the list, with its box (cpTickHtml) and
-- a word for one this install has
private command cpFillIndex
   local tHtml, tIndex, tState, tHave, tMuted, tShift, tScroll
   put 0 into tHave
   put lkHex(lkColor("sideMuted")) into tMuted
   repeat with tIndex = 1 to sCount
      put cpStateOf(sList[tIndex]) into tState
      put "<p>" & cpTickHtml(sList[tIndex], tState) & "  " & lkEscape(sList[tIndex]["title"]) into tHtml[tIndex]
      if tState is "added" or tState is "program" or tState is "update" then
         add 1 to tHave
         put "  <font color=" & quote & tMuted & quote & ">" & cpStateWord(tState) & "</font>" after tHtml[tIndex]
      end if
      put "</p>" after tHtml[tIndex]
   end repeat
   lock screen
   -- (the list is filled again after every tick: it stays where it was
   -- scrolled to, bwmilby's report on the forum, p27253)
   put the vScroll of field "idx" of me into tScroll
   set the htmlText of field "idx" of me to cpJoin(tHtml, sCount)
   set the vScroll of field "idx" of me to tScroll
   lkListCentre the long id of field "idx" of me
   -- (the engine stands an image on the baseline, its middle half its
   -- height above it, which is above the middle of the name's letters: the
   -- boxes go down to it)
   if sCount > 0 then
      put the textShift of char 2 of line 1 of field "idx" of me into tShift
      if tShift is an integer then
         repeat with tIndex = 1 to sCount
            set the textShift of char 1 of line tIndex of field "idx" of me to tShift + 3
         end repeat
      end if
   end if
   if sCount is 0 then
      put empty into field "navCount" of me
   else if sMode is "runtimes" then
      put tHave && "of" && sCount && "runtimes here" into field "navCount" of me
   else
      put tHave && "of" && sCount && "extensions here" into field "navCount" of me
   end if
   unlock screen
   cpSyncIndex
end cpFillIndex

-- The box before a component in the list: ticked or not, for one that
-- can be installed or updated; a check, for one this install has;
-- nothing else
private function cpTickHtml pEntry, pState
   local tName
   if pState is "added" or pState is "program" then
      put "tickHave" into tName
   else if cpCanTick(pEntry, pState) then
      if sSelected[pEntry["id"]] is true then
         put "tickOn" into tName
      else
         put "tickOff" into tName
      end if
   else
      put "tickNone" into tName
   end if
   return "<img src=" & quote & the short id of image tName of me & quote & ">"
end cpTickHtml

private function cpJoin pParts, pCount
   local tOut, tIndex
   repeat with tIndex = 1 to pCount
      put pParts[tIndex] after tOut
   end repeat
   return tOut
end cpJoin

-- The index marks the component in front, and scrolls to it when it is
-- newly in front and out of view. A tick, which leaves the one in front
-- where it was, scrolls nothing: setting the hilitedLine scrolls a list
-- field to the line (MCField::sethilitedlines), so the scroll is put back
private command cpSyncIndex
   local tTop, tScroll
   lock screen
   put the vScroll of field "idx" of me into tScroll
   if sPage is not an integer then
      set the hilitedLine of field "idx" of me to empty
      set the vScroll of field "idx" of me to tScroll
   else
      set the hilitedLine of field "idx" of me to sPage
      put (sPage - 1) * kIndexLine into tTop
      if sPage is not sFollowed and (tTop < tScroll or tTop + kIndexLine > tScroll + the height of field "idx" of me - 8) then
         set the vScroll of field "idx" of me to max(0, tTop - (the height of field "idx" of me div 2) + kIndexLine)
      else
         set the vScroll of field "idx" of me to tScroll
      end if
   end if
   put sPage into sFollowed
   unlock screen
   lkScrollSync "idxThumb"
end cpSyncIndex

-- A click on a line of the list shows that component; on its box, it
-- ticks it or unticks it, and the one in front stays
on mouseUp pButton
   local tLine
   if word 1 of the name of the target is "field" and the short name of the target is "idx" then
      if pButton is 1 then
         put the hilitedLine of field "idx" of me into tLine
         if tLine is an integer and tLine <= sCount and sBusy is not true and cpCanTick(sList[tLine]) \
               and the clickH < the left of field "idx" of me + the leftMargin of field "idx" of me + kTick + 10 then
            cpTick sList[tLine]["id"], sSelected[sList[tLine]["id"]] is not true
            put empty into sNote
            cpRenderAll
         else if tLine is an integer and tLine <= sCount then
            cpGo tLine
         else
            cpSyncIndex
         end if
      end if
      exit mouseUp
   end if
   pass mouseUp
end mouseUp

################################################################################
#
# What a click does
#

on lkAction pAction
   switch pAction
      case "mode-runtimes"
         cpSwitch "runtimes"
         break
      case "mode-extensions"
         cpSwitch "extensions"
         break
      case "install"
         if sPage is an integer then
            cpInstallIds sList[sPage]["id"]
         end if
         break
      case "install-selected"
         cpInstallIds cpSelectedIds()
         break
      case "select-all"
         cpTickAll true
         break
      case "select-none"
         cpTickAll false
         break
      case "remove"
         cpRemove
         break
      case "again"
         if sBusy is not true then
            put "loading" into sIndexState
            cpLoadIndex
         end if
         break
      case "file"
         cpFromFile
         break
   end switch
end lkAction

-- Goes to a component of the list, by its number
private command cpGo pPage
   local tSaved
   if pPage is empty or pPage is sPage then
      cpSyncIndex
      exit cpGo
   end if
   put pPage into sPage
   -- (what an install or a removal did is said until another component
   -- is shown: the foot then says what is ticked, as it does before any)
   put empty into sNote
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   lock screen for visual effect in rect lkR(kSide, 0, the width of me, the height of me)
   cpRender
   cpSyncIndex
   unlock screen with visual effect "dissolve" very fast
   cpRestore tSaved
end cpGo

private command cpStep pBy
   local tNext
   if sPage is an integer then
      put sPage + pBy into tNext
   else
      put 1 into tNext
   end if
   if tNext >= 1 and tNext <= sCount then
      cpGo tNext
   end if
end cpStep

################################################################################
#
# Ticking and installing
#

-- Whether the component pEntry of the list has a box: the release's list
-- has it, and this install does not (pState, its state, when known)
private function cpCanTick pEntry, pState
   if sIndexState is not "ready" or pEntry["listed"] is not true then
      return false
   end if
   if pState is empty then
      put cpStateOf(pEntry) into pState
   end if
   return pState is "missing" or pState is "part" or pState is "update"
end cpCanTick

-- Ticks the components pIds (ids, a comma or a line apart), or, with pOn
-- false, unticks them
private command cpTick pIds, pOn
   local tId
   replace return with comma in pIds
   set the itemDelimiter to comma
   repeat for each item tId in pIds
      put word 1 to -1 of tId into tId
      if tId is empty then
         next repeat
      end if
      if pOn is true then
         put true into sSelected[tId]
      else
         delete variable sSelected[tId]
      end if
   end repeat
end cpTick

-- Select All (pOn true) ticks every component of the list that has a
-- box; Clear (false) unticks them all, of both lists
private command cpTickAll pOn
   local tIndex
   if sBusy is true then
      exit cpTickAll
   end if
   if pOn then
      repeat with tIndex = 1 to sCount
         if cpCanTick(sList[tIndex]) then
            put true into sSelected[sList[tIndex]["id"]]
         end if
      end repeat
   else
      put empty into sSelected
   end if
   put empty into sNote
   cpRenderAll
end cpTickAll

-- The components ticked that can be installed (the release's list has
-- them, and this install does not), a comma apart, in the list's order
private function cpSelectedIds
   local tOut, tIndex
   if sIndexState is not "ready" or sSelected is not an array then
      return empty
   end if
   repeat with tIndex = 1 to sIndex["count"]
      if sSelected[sIndex[tIndex]["id"]] is true and not oxtComponentsHas(sIndex[tIndex]) then
         put sIndex[tIndex]["id"] & comma after tOut
      end if
   end repeat
   delete the last char of tOut
   return tOut
end cpSelectedIds

-- Install and Install Selected: downloads the components pIds (a comma
-- apart) and the members they need that are not here yet, first; checks
-- and installs each (oxtComponentsInstallAll). Says at the end which were
-- not installed, and why. Returns in the result empty, or "error: " and
-- a sentence.
private command cpInstallIds pIds
   local tOut, tId, tLine, tText, tFailed, tCount, tHeading
   if sBusy is true or sIndexState is not "ready" or pIds is empty then
      exit cpInstallIds
   end if
   put true into sBusy
   put empty into sNote
   put 0 into sStep
   put 0 into sSteps
   put 0 into sShare
   put "Getting ready" into sDoing
   put sDoing into sProgress
   cpRenderAll
   put oxtComponentsInstallAll(sIndex, pIds, sVersion, the long id of me) into tOut
   put false into sBusy
   put empty into sProgress
   put empty into sDoing
   -- (the ones installed are not ticked any longer)
   set the itemDelimiter to comma
   repeat for each item tId in tOut["installed"]
      delete variable sSelected[tId]
   end repeat
   put the number of items of tOut["installed"] into tCount
   if tCount is 1 then
      put "Installed" && tOut["titles"][tOut["installed"]] & "." into sNote
   else if tCount > 1 then
      put "Installed" && tCount && "components (" & cpSize(tOut["bytes"]) & ")." into sNote
   end if
   if the mode of me is not 0 then
      cpRenderAll
   end if
   if tOut["problem"] is not empty then
      cpTell "Nothing was installed", tOut["problem"], "amber"
      return "error:" && tOut["problem"]
   end if
   if tOut["failed"] is empty then
      return empty
   end if
   set the itemDelimiter to tab
   put the number of lines of tOut["failed"] into tFailed
   if tOut["count"] is 1 then
      put item 2 of line 1 of tOut["failed"] && "was not installed" into tHeading
      put item 3 of line 1 of tOut["failed"] into tText
   else
      if tFailed is 1 then
         put item 2 of line 1 of tOut["failed"] && "was not installed" into tHeading
      else
         put tFailed && "of" && tOut["count"] && "were not installed" into tHeading
      end if
      if tCount > 0 then
         put "The others were installed." & return & return into tText
      end if
      put "Not installed:" after tText
      repeat for each line tLine in tOut["failed"]
         put return & "- " & item 2 of tLine & ": " & item 3 of tLine after tText
      end repeat
      put return & return & "They are still ticked: Install Selected tries them again." after tText
   end if
   cpTell tHeading, tText, "amber"
   set the itemDelimiter to tab
   return "error:" && item 2 of line 1 of tOut["failed"] && "was not installed:" && item 3 of line 1 of tOut["failed"]
end cpInstallIds

-- Before each component Install Selected installs: the pNumber-th of
-- pCount, pTitle, of pSize bytes (oxtComponentsInstallAll)
on oxtComponentsStep pNumber, pCount, pTitle, pSize
   if sBusy is not true or the mode of me is 0 then
      exit oxtComponentsStep
   end if
   put pNumber into sStep
   put pCount into sSteps
   put 0 into sShare
   if pCount > 1 then
      put pNumber && "of" && pCount & ":" && "Downloading" && pTitle into sDoing
   else
      put "Downloading" && pTitle into sDoing
   end if
   put sDoing && "(" & cpSize(pSize) & ")" into sProgress
   -- (the list shows the ones done as added)
   cpRenderAll
end oxtComponentsStep

-- While a component downloads (oxtComponentsFetch): pBytes of pTotal
on oxtComponentsProgress pBytes, pTotal
   if sBusy is not true or sDoing is empty or the mode of me is 0 then
      exit oxtComponentsProgress
   end if
   if pTotal is a number and pTotal > 0 then
      put sDoing && "(" & cpSize(pBytes) && "of" && cpSize(pTotal) & ")" into sProgress
      put min(1, pBytes / pTotal) into sShare
   else
      put sDoing && "(" & cpSize(pBytes) & ")" into sProgress
   end if
   put sProgress into field "progress" of me
   cpSyncBar
end oxtComponentsProgress

-- The bar under the foot's line: how far Install Selected has got, the
-- steps done and the share of the one in front
private command cpSyncBar
   local tDone, tLeft, tRight
   if there is no graphic "barTrack" of me then
      exit cpSyncBar
   end if
   if sSteps is a number and sSteps > 0 and sStep is a number and sStep > 0 then
      put (sStep - 1 + sShare) / sSteps into tDone
   else
      put 0 into tDone
   end if
   put the left of graphic "barTrack" of me into tLeft
   put the right of graphic "barTrack" of me into tRight
   set the rect of graphic "barFill" of me to tLeft, the top of graphic "barTrack" of me, \
         tLeft + max(6, round((tRight - tLeft) * max(0, min(1, tDone)))), the bottom of graphic "barTrack" of me
end cpSyncBar

-- Remove: takes away the component in front, which was added here
private command cpRemove
   local tEntry, tSpec, tChoice, tText
   if sBusy is true or sPage is not an integer then
      exit cpRemove
   end if
   put sList[sPage] into tEntry
   if cpStateOf(tEntry) is not among the items of "added,update" then
      exit cpRemove
   end if
   if tEntry["kind"] is "runtime" then
      put "Standalones for" && tEntry["title"] && "cannot be built until it is installed again." into tText
   else
      put "Stacks that call its handlers stop with an error until it is installed again." into tText
   end if
   put "Components" into tSpec["title"]
   put "Remove" && tEntry["title"] & "?" into tSpec["heading"]
   put cpKindWords(tEntry) into tSpec["subheading"]
   put "x" into tSpec["icon"]
   put "amber" into tSpec["tone"]
   put tText into tSpec["text"]
   put "Cancel" & return & "Remove" into tSpec["buttons"]
   put "Cancel" into tSpec["cancel"]
   if not oxtIDEKitDialog(tSpec, tChoice) then
      answer warning "Remove" && tEntry["title"] & "?" && tText with "Cancel" or "Remove"
      put it into tChoice
   end if
   if tChoice is not "Remove" then
      exit cpRemove
   end if
   put true into sBusy
   put empty into sNote
   oxtComponentsRemove tEntry
   put the result into tText
   put false into sBusy
   -- (the foot says what was done, as after an install, in place of what
   -- the last install did)
   if not (tText begins with "error:") then
      put "Removed" && tEntry["title"] & "." into sNote
   end if
   if the mode of me is not 0 then
      cpRenderAll
   end if
   if tText begins with "error:" then
      cpTell tEntry["title"] && "was not removed", word 2 to -1 of tText, "amber"
   end if
end cpRemove

-- Install from File...: a component downloaded before
private command cpFromFile
   if sBusy is true then
      exit cpFromFile
   end if
   answer file "Choose a component of OXT-Beyond Experimental" with type ("Component|zip|")
   if it is empty then
      exit cpFromFile
   end if
   oxtComponentsInstallFromFile it, false
end cpFromFile

-- Installs the component in the file pFile. It is checked against the
-- release's list when the list is at hand and has it; when not, the
-- window asks first, unless pAsked is true (the caller asked). Returns
-- in the result empty, or "error: " and a sentence (which it has told).
command oxtComponentsInstallFromFile pFile, pAsked
   local tInfo, tEntry, tProblem, tSpec, tChoice, tResult, tName
   set the itemDelimiter to slash
   put the last item of pFile into tName
   set the itemDelimiter to comma
   put oxtComponentsPackInfo(pFile) into tInfo
   if tInfo["problem"] is not empty then
      cpTell tName && "was not installed", tInfo["problem"], "amber"
      return "error:" && tInfo["problem"]
   end if
   if sIndexState is "ready" then
      put oxtComponentsEntry(sIndex, tInfo["id"]) into tEntry
   end if
   if tEntry is an array and tEntry["kind"] is tInfo["kind"] then
      put oxtComponentsCheck(url ("binfile:" & pFile), tEntry) into tProblem
      if tProblem is not empty then
         put "It is not the" && tEntry["title"] && "that this version's release lists:" && tProblem && "Nothing was installed." into tProblem
         cpTell tName && "was not installed", tProblem, "amber"
         return "error:" && tProblem
      end if
   else
      put empty into tEntry
      if pAsked is not true then
         put "Components" into tSpec["title"]
         put "Install a file that cannot be checked?" into tSpec["heading"]
         put tName into tSpec["subheading"]
         put "triangle-alert" into tSpec["icon"]
         put "amber" into tSpec["tone"]
         put "This version's list of components is not at hand, or does not list this file's component, so it cannot be checked for its size and SHA-256." & return & return & \
               "Install it only if it came from this version's release." into tSpec["text"]
         put "Cancel" & return & "Install" into tSpec["buttons"]
         put "Cancel" into tSpec["cancel"]
         if not oxtIDEKitDialog(tSpec, tChoice) then
            answer warning tSpec["text"] with "Cancel" or "Install"
            put it into tChoice
         end if
         if tChoice is not "Install" then
            return empty
         end if
      end if
   end if
   put true into sBusy
   put "Installing" && tName into sProgress
   if the mode of me is not 0 then
      cpRenderAll
   end if
   oxtComponentsInstallFile pFile, tEntry, sVersion
   put the result into tResult
   put false into sBusy
   put empty into sProgress
   if the mode of me is not 0 then
      if tInfo["kind"] is "extension" then
         cpSwitch "extensions"
      else
         cpSwitch "runtimes"
      end if
      cpGoId tInfo["id"]
      cpRenderAll
   end if
   if tResult begins with "error:" then
      cpTell tName && "was not installed", word 2 to -1 of tResult, "amber"
   end if
   return tResult
end oxtComponentsInstallFromFile

-- Says something in the IDE's kit dialog (answer where it cannot open)
private command cpTell pHeading, pText, pTone
   local tSpec, tChoice
   put "Components" into tSpec["title"]
   put pHeading into tSpec["heading"]
   put "info" into tSpec["icon"]
   put pTone into tSpec["tone"]
   put pText into tSpec["text"]
   put "OK" into tSpec["buttons"]
   put "OK" into tSpec["cancel"]
   if not oxtIDEKitDialog(tSpec, tChoice) then
      answer information pHeading & "." && pText with "OK"
   end if
end cpTell

################################################################################
#
# The page
#

private command cpRenderAll
   local tSaved
   if there is no field "page" of me then
      exit cpRenderAll
   end if
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   lock screen
   cpSyncSwitch
   cpFillIndex
   cpRender
   unlock screen
   cpRestore tSaved
end cpRenderAll

private command cpRender
   local tSaved, tEntry, tState, tShown, tCanInstall, tSelected, tX, tName, tBar
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   lock screen
   put sPage is an integer and sList[sPage] is an array into tShown
   if tShown then
      put sList[sPage] into tEntry
      put cpStateOf(tEntry) into tState
      put tEntry["title"] into field "hdrTitle"
      put cpTagLine(tEntry, tState) into field "hdrTag"
      set the htmlText of field "page" to cpEntryHtml(tEntry, tState)
   else
      put "Components" into field "hdrTitle"
      if sMode is "extensions" then
         put "The xTalk Suite's extensions" into field "hdrTag"
      else
         put "The standalone runtimes" into field "hdrTag"
      end if
      set the htmlText of field "page" to cpNothingHtml()
   end if
   set the vScroll of field "page" to 0
   lkScrollSync "pageThumb"
   lkEllipsize the long id of field "hdrTitle"
   lkEllipsize the long id of field "hdrTag"
   -- The buttons that fit what is shown: Install Selected when any is
   -- ticked, else Install for the one in front; then Remove, or Try
   -- Again; lined up from the left, with a line after them
   put cpSelectedIds() into tSelected
   put tShown and sBusy is not true and cpCanTick(tEntry, tState) into tCanInstall
   set the visible of group "installSel" to sBusy is not true and tSelected is not empty
   set the visible of group "install" to tCanInstall and tSelected is empty
   set the visible of group "remove" to tShown and sBusy is not true and (tState is "added" or tState is "update")
   set the visible of group "again" to sBusy is not true and sIndexState is "problem" and not tCanInstall \
         and (not tShown or tState is "missing" or tState is "part")
   put kFootLeft into tX
   repeat for each item tName in "installSel,install,again,remove"
      if the visible of group tName then
         set the left of group tName to tX
         put the right of group tName + 14 into tX
      end if
   end repeat
   set the rect of field "footInfo" to tX, the top of field "footInfo", kWidth - kPad + 8, the bottom of field "footInfo"
   put cpFootInfo(tSelected) into field "footInfo"
   lkEllipsize the long id of field "footInfo"
   set the visible of field "footInfo" to sBusy is not true
   -- While something is fetched or installed: what, and for Install
   -- Selected a bar of how far it has got
   put sBusy is true and sSteps is a number and sSteps > 0 into tBar
   put sProgress into field "progress"
   if tBar then
      set the top of field "progress" to kHeight - kFootHeight + 14
   else
      set the top of field "progress" to kHeight - kFootHeight + 22
   end if
   set the visible of field "progress" to sProgress is not empty
   set the visible of graphic "barTrack" to tBar
   set the visible of graphic "barFill" to tBar
   cpSyncBar
   set the enabled of group "file" to sBusy is not true
   -- Select All when the list has one to tick, Clear when one is ticked
   cpDim "selAll", sBusy is true or not cpAnyToTick()
   cpDim "selNone", sBusy is true or sSelected is not an array
   unlock screen
   cpRestore tSaved
end cpRender

-- The button pName looks as if it does nothing when pDim is true (and
-- then does nothing)
private command cpDim pName, pDim
   if pDim then
      set the blendLevel of group pName to 60
   else
      set the blendLevel of group pName to 0
   end if
end cpDim

-- Whether the list has a component with a box that is not ticked
private function cpAnyToTick
   local tIndex
   repeat with tIndex = 1 to sCount
      if sSelected[sList[tIndex]["id"]] is not true and cpCanTick(sList[tIndex]) then
         return true
      end if
   end repeat
   return false
end cpAnyToTick

-- The line in the foot after its buttons: what an install did; or how
-- many are ticked, with the members they need and the size of all; or,
-- when the list has boxes, how to install several
private function cpFootInfo pSelected
   local tPlan, tCount, tMore, tBytes, tId, tEntry, tOut, tDot, tIndex
   if sBusy is true then
      return empty
   end if
   if sNote is not empty then
      return sNote
   end if
   put "  " & numToCodepoint(0x00B7) & "  " into tDot
   if pSelected is not empty then
      set the itemDelimiter to comma
      put the number of items of pSelected into tCount
      put oxtComponentsPlan(sIndex, pSelected) into tPlan
      put the number of lines of tPlan - tCount into tMore
      put 0 into tBytes
      repeat for each line tId in tPlan
         put oxtComponentsEntry(sIndex, tId) into tEntry
         if tEntry["size"] is an integer then
            add tEntry["size"] to tBytes
         end if
      end repeat
      put tCount && "selected" into tOut
      if tMore > 0 and tCount is 1 then
         put ", plus" && tMore && "it needs" after tOut
      else if tMore > 0 then
         put ", plus" && tMore && "they need" after tOut
      end if
      return tOut & tDot & cpSize(tBytes)
   end if
   repeat with tIndex = 1 to sCount
      if cpCanTick(sList[tIndex]) then
         return "Tick the boxes in the list to install several at once."
      end if
   end repeat
   return empty
end cpFootInfo

-- "Standalone runtime, 41.2 MB, Not added yet", with a raised dot between
private function cpTagLine pEntry, pState
   local tDot, tOut
   put "  " & numToCodepoint(0x00B7) & "  " into tDot
   put cpKindWords(pEntry) into tOut
   -- (an extension's version: its first extension's, the member's own)
   set the itemDelimiter to comma
   if item 1 of pEntry["versions"] is not empty then
      put tDot & "version" && item 1 of pEntry["versions"] after tOut
   end if
   if pEntry["size"] is an integer then
      put tDot & cpSize(pEntry["size"]) after tOut
   end if
   put tDot & cpStateWords(pState) after tOut
   return tOut
end cpTagLine

private function cpKindWords pEntry
   if pEntry["kind"] is "runtime" then
      return "Standalone runtime"
   end if
   return "xTalk Suite extension"
end cpKindWords

-- The word the index puts after a component this install has
private function cpStateWord pState
   if pState is "program" then
      return "built in"
   end if
   if pState is "update" then
      return "update"
   end if
   return "added"
end cpStateWord

private function cpStateWords pState
   switch pState
      case "added"
         return "Added"
      case "program"
         return "Part of this install"
      case "part"
         return "Partly added"
      case "update"
         return "Update available"
   end switch
   return "Not added yet"
end cpStateWords

-- The page of a component: whether this install has it, what it is, and
-- where it comes from
private function cpEntryHtml pEntry, pState
   local tHtml, tInk, tSoft, tText, tCount, tHandlers, tItem, tNeed, tTitles
   put lkHex(lkColor("ink")) into tInk
   put lkHex(lkColor("muted")) into tSoft
   -- Whether it is here
   if pEntry["kind"] is "runtime" then
      switch pState
         case "added"
            put "Added. Standalones for" && pEntry["title"] && "can be built. It serves this version of OXT-Beyond Experimental, as a runtime must match the IDE's engine." into tText
            break
         case "program"
            put "Part of this install. Standalones for" && pEntry["title"] && "can be built." into tText
            break
         default
            put "Not added yet. Standalones for" && pEntry["title"] && "are built on this runtime: once it is added, the Standalone Application Settings offer" && pEntry["title"] & "." into tText
      end switch
   else
      switch pState
         case "added"
            put "Added. It is installed in your extensions, as the Extension Manager installs one, and stacks can call it." into tText
            break
         case "program"
            put "Part of this install, and stacks can call it." into tText
            break
         case "part"
            put "Partly added: some of its extensions are installed. Install adds the rest." into tText
            break
         case "update"
            put "Added, and this version's release has a newer version of it. Install updates it." into tText
            break
         default
            put "Not added yet. A stack that calls its handlers stops with an error until it is." into tText
      end switch
   end if
   put "<p><font size=" & quote & "16" & quote & " color=" & quote & tInk & quote & ">" & lkEscape(tText) & "</font></p>" into tHtml

   -- What it is
   put "<p></p>" after tHtml
   put "<p><font color=" & quote & tInk & quote & "><b>What it is</b></font></p>" after tHtml
   if pEntry["about"] is not empty then
      put "<p><font color=" & quote & tInk & quote & ">" & lkEscape(pEntry["about"]) & "</font></p>" after tHtml
   end if
   if pEntry["kind"] is "runtime" then
      put "<p>The engine that OXT-Beyond Experimental builds standalones for" && lkEscape(pEntry["title"]) && "on: the folder Runtime/" & \
            lkEscape(pEntry["contents"]) & ".</p>" after tHtml
      if pState is "added" then
         -- A field breaks a line only at a space, and a folder path has
         -- none, so a long one ran off the page; it is cut after a "/"
         -- into lines short enough to show whole
         put "<p>It is in the folder:</p>" after tHtml
         put cpPathHtml(oxtComponentsUserRoot() & "/" & pEntry["contents"], tSoft) after tHtml
      end if
   else
      set the itemDelimiter to comma
      put "<p>From the xTalk Suite: " & lkEscape(cpWordList(pEntry["contents"])) & ".</p>" after tHtml
      if pEntry["handlers"] is not empty then
         put 0 into tCount
         repeat for each item tItem in pEntry["handlers"]
            add 1 to tCount
            if tCount > 8 then
               exit repeat
            end if
            put tItem & comma after tHandlers
         end repeat
         delete the last char of tHandlers
         put "<p>A script calls it with " & lkEscape(cpWordList(tHandlers)) & " and more.</p>" after tHtml
      end if
      if pEntry["requires"] is not empty then
         repeat for each item tItem in pEntry["requires"]
            put oxtComponentsEntry(sIndex, tItem) into tNeed
            if tNeed is an array then
               put tNeed["title"] & comma after tTitles
            else
               put tItem & comma after tTitles
            end if
         end repeat
         delete the last char of tTitles
         put "<p>It needs " & lkEscape(cpWordList(tTitles)) & ", which Install adds first.</p>" after tHtml
      end if
      put cpVersionsHtml(pEntry, pState) after tHtml
      put cpLinksHtml(pEntry) after tHtml
   end if

   -- Where it comes from
   put "<p></p>" after tHtml
   put "<p><font color=" & quote & tInk & quote & "><b>Where it comes from</b></font></p>" after tHtml
   if pState is "program" then
      put "<p>It came with this install. There is nothing to add.</p>" after tHtml
   else if sIndexState is "ready" and pEntry["listed"] is true then
      put "<p>Install downloads it from this version's release (" & cpSize(pEntry["size"]) & \
            "), checks it against the size and SHA-256 the release lists, and only then installs it.</p>" after tHtml
   else if sIndexState is "ready" then
      put "<p>This version's release does not list it.</p>" after tHtml
   else if sIndexState is "problem" then
      put "<p>This version's release, where Install gets it, did not answer: " & lkEscape(sIndexProblem) & "</p>" after tHtml
   else
      put "<p>Asking this version's release for its list of components.</p>" after tHtml
   end if
   put "<p><font color=" & quote & tSoft & quote & ">Install from File... installs one downloaded before from the release.</font></p>" after tHtml
   return tHtml
end cpEntryHtml

-- The versions of an extension component's extensions, as a paragraph:
-- the release's, and the one installed where it differs (empty when the
-- release's list gives none, as an index before 0.2.8-experimental.5)
private function cpVersionsHtml pEntry, pState
   local tHave, tIds, tIndex, tLine, tOut, tCount
   if pEntry["versions"] is empty then
      return empty
   end if
   put pEntry["contents"] into tIds
   set the itemDelimiter to comma
   put the number of items of tIds into tCount
   if pState is "missing" then
      put empty into tHave
   else
      put oxtComponentsInstalledVersions(pEntry) into tHave
   end if
   repeat with tIndex = 1 to tCount
      put item tIndex of pEntry["versions"] into tLine
      if item tIndex of tHave is not empty and item tIndex of tHave is not item tIndex of pEntry["versions"] then
         put tLine && "(installed:" && item tIndex of tHave & ")" into tLine
      end if
      if tCount > 1 then
         put item tIndex of tIds & ":" && tLine into tLine
      end if
      put "<p>" & lkEscape(tLine) & "</p>" after tOut
   end repeat
   if tCount > 1 then
      return "<p>Versions in this release:</p>" & tOut
   end if
   return "<p>Version in this release: " & char 4 to -5 of tOut & "</p>"
end cpVersionsHtml

-- The links of an extension's page, its repository and its
-- documentation on GitHub, as a paragraph (empty when the index gives
-- neither)
private function cpLinksHtml pEntry
   local tOut, tDot
   put "  " & numToCodepoint(0x00B7) & "  " into tDot
   if oxtComponentsIsLink(pEntry["docs"]) and pEntry["docs"] is not empty then
      put "<a href=" & quote & lkEscape(pEntry["docs"]) & quote & ">Documentation</a>" after tOut
   end if
   if oxtComponentsIsLink(pEntry["home"]) and pEntry["home"] is not empty then
      if tOut is not empty then
         put tDot after tOut
      end if
      put "<a href=" & quote & lkEscape(pEntry["home"]) & quote & ">Source code on GitHub</a>" after tOut
   end if
   if tOut is empty then
      return empty
   end if
   return "<p></p><p>" & tOut & "</p>"
end cpLinksHtml

-- The page when nothing is listed
private function cpNothingHtml
   if sMode is "extensions" then
      if sIndexState is "loading" then
         return "<p>Asking this version's release for its list of components.</p>"
      end if
      return "<p>The xTalk Suite's extensions are part of this install. There is nothing to add.</p>"
   end if
   return "<p>There are no runtimes to list.</p>"
end cpNothingHtml

-- A folder path as paragraphs of at most 60 characters each, cut after a
-- "/" (a part longer than that is a line of its own), in pColor
private function cpPathHtml pPath, pColor
   local tHtml, tLine, tPart, tParts, tCount, tIndex
   put pPath into tParts
   split tParts by "/"
   put the number of elements of tParts into tCount
   repeat with tIndex = 1 to tCount
      put tParts[tIndex] into tPart
      if tIndex < tCount then
         put "/" after tPart
      end if
      if tLine is not empty and the number of chars of (tLine & tPart) > 60 then
         put "<p><font color=" & quote & pColor & quote & ">" & lkEscape(tLine) & "</font></p>" after tHtml
         put empty into tLine
      end if
      put tPart after tLine
   end repeat
   if tLine is not empty then
      put "<p><font color=" & quote & pColor & quote & ">" & lkEscape(tLine) & "</font></p>" after tHtml
   end if
   return tHtml
end cpPathHtml

-- "a, b and c"
private function cpWordList pItems
   local tCount
   set the itemDelimiter to comma
   put the number of items of pItems into tCount
   if tCount <= 1 then
      return pItems
   end if
   replace comma with ", " in pItems
   return item 1 to -2 of pItems & " and" & item -1 of pItems
end cpWordList

-- "41.2 MB"
private function cpSize pBytes
   if pBytes is not a number then
      return empty
   end if
   if pBytes < 1024 then
      return pBytes && "bytes"
   end if
   if pBytes < 1048576 then
      return round(pBytes / 1024) && "KB"
   end if
   return format("%.1f", pBytes / 1048576) && "MB"
end cpSize
