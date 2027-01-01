script "revComponentsProgress"
-- OXT-Beyond Experimental: the small window of Install All. When a stack
-- that opens calls extensions this Core install does not have yet, the
-- IDE asks (oxtComponentsCheckStack, in the library oxtComponents), and
-- Install All installs every one of them on the spot, with the members of
-- the suite they need first (oxtComponentsInstallForStack). This window
-- shows how far that has got, "2 of 5: Box3Dxt" over a bar, and then what
-- was installed, and what was not and why; Open Components opens Tools >
-- Components... with the ones that were not ticked, to try again.
--
-- The installing is the library's (oxtComponentsInstallAll): it sends
-- this window oxtComponentsStep before each component and
-- oxtComponentsProgress while each downloads, and
-- oxtComponentsProgressDone at the end. Closing the window does not stop
-- an install: the library goes on, and checks the window is there before
-- each message.
--
-- It is drawn by revLearnKit, which is its behavior, as Tools >
-- Components... is. It is a script-only stack, so it keeps no controls:
-- this script builds them, when it opens and again when the install is
-- done. Its name begins with "rev", so the IDE treats it as one of its own
-- windows.
--
-- tools/ci/tests/test_components_ide.py holds its wiring, and the IDE
-- tour's step components runs it on a release folder.

constant kWidth = 520
constant kHeroHeight = 96
constant kPad = 24
constant kButtonHeight = 34
constant kMaxPanel = 220

-- "running" or "done"; the stack it installs for, or the part of the IDE
-- (sFeature true); how many it was asked for; the step in front, of how
-- many; what the step line and the line under the bar say
local sState, sFor, sFeature, sAsked, sStep, sSteps, sStepText, sDetail
-- When done: the library's array (oxtComponentsInstallAll), why nothing
-- was installed (a problem with the release's list), and the ids asked
-- for
local sOut, sProblem, sIds
-- What it is doing, for the bar: the share of the step downloaded
local sShare

################################################################################
#
# What the library calls
#

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

-- Opens the window for an install of pCount components for the stack
-- pFor (its name), or, pFeature true, for the part of the IDE pFor
-- ("xTalk Chat")
command oxtComponentsProgressOpen pCount, pFor, pFeature
   put "running" into sState
   put pFor into sFor
   put pFeature is true into sFeature
   put pCount into sAsked
   put 0 into sStep
   put pCount into sSteps
   put 0 into sShare
   put "Asking this version's release for its list of components" into sStepText
   put empty into sDetail
   put empty into sOut
   put empty into sProblem
   put empty into sIds
   if the mode of me is 0 then
      modeless me
   else
      pbBuild
      go me
   end if
end oxtComponentsProgressOpen

-- Before each component: the pNumber-th of pCount, pTitle, of pSize bytes
on oxtComponentsStep pNumber, pCount, pTitle, pSize
   if sState is not "running" or the mode of me is 0 then
      exit oxtComponentsStep
   end if
   put pNumber into sStep
   put pCount into sSteps
   put 0 into sShare
   if pCount > 1 then
      put pNumber && "of" && pCount & ":" && pTitle into sStepText
   else
      put pTitle into sStepText
   end if
   put "Downloading" && pbSize(pSize) into sDetail
   pbShowProgress
end oxtComponentsStep

-- While a component downloads (oxtComponentsFetch): pBytes of pTotal
on oxtComponentsProgress pBytes, pTotal
   if sState is not "running" or the mode of me is 0 then
      exit oxtComponentsProgress
   end if
   if pTotal is a number and pTotal > 0 then
      put "Downloading" && pbSize(pBytes) && "of" && pbSize(pTotal) into sDetail
      put min(1, pBytes / pTotal) into sShare
   else
      put "Downloading" && pbSize(pBytes) into sDetail
   end if
   pbShowProgress
end oxtComponentsProgress

-- The install is done: pOut is the library's array, or pProblem says why
-- nothing could be installed; pIds were asked for (a comma apart)
command oxtComponentsProgressDone pOut, pProblem, pIds
   put "done" into sState
   put pOut into sOut
   put pProblem into sProblem
   put pIds into sIds
   if the mode of me is 0 then
      exit oxtComponentsProgressDone
   end if
   pbBuild
   go me
end oxtComponentsProgressDone

-- "running" or "done" (a test's)
function oxtComponentsProgressState
   return sState
end oxtComponentsProgressState

-- What the window says: its heading, and the line under the bar or the
-- text of the result (a test's)
function oxtComponentsProgressText
   if there is no field "heroTitle" of me then
      return empty
   end if
   if there is a field "panel" of me then
      return field "heroTitle" of me & return & field "panel" of me
   end if
   return field "heroTitle" of me & return & field "stepLine" of me & return & field "detail" of me
end oxtComponentsProgressText

################################################################################
#
# Opening and closing
#

on preOpenStack
   local tSaved, tError
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   try
      pbUseKit
      get lkReadAppearance()
      pbBuild
      pbPlace
      -- (a script-only stack is made invisible when it is loaded)
      show me
   catch tError
      pbRestore tSaved
      throw tError
   end try
   pbRestore tSaved
end preOpenStack

private command pbRestore pSaved
   if pSaved is not empty and there is a stack pSaved then
      set the defaultStack to pSaved
   end if
end pbRestore

on openStack
   lkStartTicking
   lkEnter "side"
   lkFollowAppearance
end openStack

on closeStack
   lkStopTicking
end closeStack

-- The desktop switched between light and dark (revLearnKit): built again
-- in the other colours, showing what it showed
on lkAppearanceChanged
   if sState is empty then
      exit lkAppearanceChanged
   end if
   pbBuild
end lkAppearanceChanged

-- Escape and Return close it once it is done
on rawKeyDown pKey
   if pKey is 65307 and sState is "done" then
      close me
   else
      pass rawKeyDown
   end if
end rawKeyDown

on returnKey
   if sState is "done" then
      close me
   end if
end returnKey

on enterKey
   if sState is "done" then
      close me
   end if
end enterKey

-- The kit is this stack's behavior (see revLearnKit)
private command pbUseKit
   local tKit
   if the behavior of me is not empty then
      exit pbUseKit
   end if
   if there is no stack "revLearnKit" then
      put pbToolset() & "/palettes/learn/revlearnkit.livecodescript" into tKit
      if there is no file tKit then
         throw "no revLearnKit"
      end if
      -- (naming the file loads the stack)
      get the short name of stack tKit
   end if
   set the behavior of me to the long id of stack "revLearnKit"
end pbUseKit

-- The IDE's Toolset folder, from this stack's file
private function pbToolset
   set the itemDelimiter to slash
   return item 1 to -4 of the filename of me
end pbToolset

-- In the middle of the screen, a little above it
private command pbPlace
   local tScreen
   put the screenRect into tScreen
   set the topLeft of me to (item 1 of tScreen + item 3 of tScreen - the width of me) div 2, lkMiddleTop(the height of me, 60)
end pbPlace

################################################################################
#
# What a click does
#

on lkAction pAction
   local tFailed, tLine
   switch pAction
      case "done"
         close me
         break
      case "components"
         -- Tools > Components..., with the ones not installed ticked
         set the itemDelimiter to tab
         repeat for each line tLine in sOut["failed"]
            put item 1 of tLine & comma after tFailed
         end repeat
         if tFailed is empty then
            put sIds into tFailed
         end if
         if the last char of tFailed is comma then
            delete the last char of tFailed
         end if
         set the itemDelimiter to comma
         oxtComponentsShow "extensions", item 1 of tFailed, tFailed
         close me
         break
   end switch
end lkAction

################################################################################
#
# Building
#

private command pbBuild
   local tSaved, tTone, tIcon, tHeading, tObj, tTop, tHeight, tText
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   lock screen
   lock messages
   -- (built again when the install is done, and when the desktop turns
   -- light or dark: the kit forgets the controls that are about to go)
   lkForget "side"
   repeat while the number of controls of this card > 0
      delete control 1 of this card
   end repeat
   set the label of me to "Install All"
   set the resizable of me to false
   set the destroyStack of me to true
   set the backgroundColor of me to lkColor("bg")

   put pbHeading() into tHeading
   put "violet" into tTone
   put "package" into tIcon
   if sState is "done" then
      if sProblem is not empty or sOut["failed"] is not empty then
         put "amber" into tTone
         put "triangle-alert" into tIcon
      else
         put "emerald" into tTone
         put "check" into tIcon
      end if
   end if

   -- The header
   put lkBox("heroBg", lkR(0, 0, kWidth, kHeroHeight), lkColor("side"), 0, empty) into tObj
   lkGradient tObj, lkSideRamp(), "0,0", kWidth & "," & kHeroHeight
   put lkBox("heroMark", lkR(kPad, 22, kPad + 52, 74), lkColor(tTone), 26, empty) into tObj
   lkGradient tObj, lkMix(lkColor(tTone), "255,255,255", 0.2) & "|" & lkMix(lkColor(tTone), "15,23,42", 0.15), \
         kPad & ",22", (kPad + 52) & ",74"
   lkGlow tObj, lkColor(tTone), 16, 80
   get lkIcon("heroMarkIcon", tIcon, "255,255,255", lkR(kPad + 13, 35, kPad + 39, 61), empty)
   put lkLabel("heroTitle", lkR(kPad + 72, 22, kWidth - kPad, 50), tHeading, 21, "255,255,255", empty) into tObj
   lkEllipsize tObj
   put lkLabel("heroSub", lkR(kPad + 72, 54, kWidth - kPad, 74), pbSubheading(), 13, lkColor("sideInk"), empty) into tObj
   lkEllipsize tObj

   put kHeroHeight + 22 into tTop
   if sState is "running" then
      -- What it is doing, over a bar of how far it has got
      put lkLabel("stepLine", lkR(kPad, tTop, kWidth - kPad, tTop + 22), empty, 15, lkColor("ink"), empty) into tObj
      set the dontWrap of tObj to true
      add 32 to tTop
      put lkBox("barTrack", lkR(kPad, tTop, kWidth - kPad, tTop + 8), lkColor("line"), 4, empty) into tObj
      put lkBox("barFill", lkR(kPad, tTop, kPad + 8, tTop + 8), lkColor("violet"), 4, empty) into tObj
      lkGradient tObj, lkAccentRamp("139,92,246|20,184,166", "tile"), kPad & "," & tTop, (kWidth - kPad) & "," & tTop
      add 20 to tTop
      put lkLabel("detail", lkR(kPad, tTop, kWidth - kPad, tTop + 20), empty, 13, lkColor("muted"), empty) into tObj
      set the dontWrap of tObj to true
      add 34 to tTop
      put lkLabel("hint", lkR(kPad, tTop, kWidth - kPad, tTop + 36), \
            "Each one is checked against the size and SHA-256 that this version's release lists before it is installed.", \
            12, lkColor("muted"), empty) into tObj
      add 48 to tTop
      pbResize tTop
      pbShowProgress
   else
      -- What was installed, and what was not and why
      put pbResultText() into tText
      put lkBox("panelBg", lkR(kPad - 6, tTop, kWidth - kPad + 6, tTop + 100), lkColor("panel"), 14, empty) into tObj
      lkBorder tObj, lkColor("line")
      put lkLabel("panel", lkR(kPad + 8, tTop + 12, kWidth - kPad - 14, tTop + 88), empty, 13, lkColor("soft"), empty) into tObj
      set the textHeight of tObj to 19
      set the htmlText of tObj to pbTextHtml(tText)
      put max(40, min(kMaxPanel, the formattedHeight of tObj + 5)) into tHeight
      set the rect of tObj to item 1 of the rect of tObj, tTop + 8, item 3 of the rect of tObj, tTop + 8 + tHeight
      set the rect of graphic "panelBg" to kPad - 6, tTop, kWidth - kPad + 6, tTop + tHeight + 20
      if the formattedHeight of tObj > tHeight then
         set the vScrollbar of tObj to true
         lkPageEnd tObj
         if lkDark() then
            lkScroller "panelThumb", tObj, "148,163,184", 45, empty
         else
            lkScroller "panelThumb", tObj, "100,116,139", 45, empty
         end if
      end if
      put tTop + tHeight + 20 + 18 into tTop
      -- The foot: Done, and Open Components when one was not installed
      get lkButton("done", 0, tTop, kButtonHeight, "Done", empty, "primary", lkColor("violet"), empty, "done", 110)
      set the right of group "done" to kWidth - kPad + 6
      lkRestAt "done"
      if sProblem is not empty or sOut["failed"] is not empty then
         get lkButton("components", 0, tTop, kButtonHeight, "Open Components", "package", "ghost", \
               lkColor("violet"), empty, "components", 90)
         set the right of group "components" to the left of group "done" - 10
         lkRestAt "components"
      end if
      pbResize tTop + kButtonHeight + 20
   end if
   unlock messages
   unlock screen
   pbRestore tSaved
end pbBuild

-- The window pHeight tall, where it is
private command pbResize pHeight
   local tLeft, tTop
   put the left of me into tLeft
   put the top of me into tTop
   set the rect of me to tLeft, tTop, tLeft + kWidth, tTop + pHeight
end pbResize

-- The step line, the bar and the line under it, as they are
private command pbShowProgress
   local tDone, tLeft, tRight, tWidth
   if there is no field "stepLine" of me then
      exit pbShowProgress
   end if
   lock screen
   put sStepText into field "stepLine" of me
   lkEllipsize the long id of field "stepLine" of me
   put sDetail into field "detail" of me
   -- (the share of the whole: the steps done, and the share of this one)
   if sSteps is a number and sSteps > 0 and sStep is a number and sStep > 0 then
      put (sStep - 1 + sShare) / sSteps into tDone
   else
      put 0 into tDone
   end if
   put the left of graphic "barTrack" of me into tLeft
   put the right of graphic "barTrack" of me into tRight
   put max(8, round((tRight - tLeft) * max(0, min(1, tDone)))) into tWidth
   set the rect of graphic "barFill" of me to tLeft, the top of graphic "barTrack" of me, tLeft + tWidth, \
         the bottom of graphic "barTrack" of me
   unlock screen
end pbShowProgress

-- The line in large type: what it does, or what it did
private function pbHeading
   local tCount, tDone
   if sState is "running" then
      if sAsked is 1 then
         return "Installing 1 component"
      end if
      return "Installing" && sAsked && "components"
   end if
   if sProblem is not empty then
      return "Nothing was installed"
   end if
   put sOut["count"] into tCount
   set the itemDelimiter to comma
   put the number of items of sOut["installed"] into tDone
   if sOut["failed"] is empty then
      if tCount is 1 then
         return "Installed" && pbTitle(sOut["installed"])
      end if
      if tCount is 0 then
         return "Nothing to install"
      end if
      return "Installed" && tCount && "components"
   end if
   if tDone is 0 then
      return "Nothing was installed"
   end if
   return tDone && "of" && tCount && "installed"
end pbHeading

private function pbSubheading
   if sFor is empty then
      return "xTalk Suite extensions"
   end if
   if sFeature then
      return "For" && sFor
   end if
   return "For the stack" && sFor
end pbSubheading

-- "it" for one, "them" for more
private function pbItOrThem pCount
   if pCount is 1 then
      return "it"
   end if
   return "them"
end pbItOrThem

-- What was installed, and what was not and why: a paragraph a line, "- "
-- before a bullet
private function pbResultText
   local tText, tId, tTitles, tLine, tCount
   if sProblem is not empty then
      return "The components could not be installed: " & sProblem & return & return & \
            "Open Components to try again, or to install one from a file."
   end if
   set the itemDelimiter to comma
   repeat for each item tId in sOut["installed"]
      put pbTitle(tId) & comma after tTitles
   end repeat
   delete the last char of tTitles
   put the number of items of tTitles into tCount
   if tCount > 0 then
      if sOut["failed"] is empty and sFor is not empty and sFeature then
         put "Installed and ready: " & pbAndList(tTitles) & "." & return & return & \
               sFor && "can use" && pbItOrThem(tCount) && "now." into tText
      else if sOut["failed"] is empty and sFor is not empty and tCount is 1 then
         put "Installed and ready: " & tTitles & "." & return & return & \
               "The stack's scripts can call it now." into tText
      else if sOut["failed"] is empty and sFor is not empty then
         put "Installed and ready: " & pbAndList(tTitles) & "." & return & return & \
               "The stack's scripts can call them now." into tText
      else
         put "Installed: " & pbAndList(tTitles) & "." into tText
      end if
   else if sOut["failed"] is empty and sFeature then
      put "Everything" && sFor && "needs is installed already." into tText
   else if sOut["failed"] is empty then
      put "Everything the stack uses is installed already." into tText
   end if
   if sOut["failed"] is not empty then
      if tText is not empty then
         put return & return after tText
      end if
      put "Not installed:" after tText
      set the itemDelimiter to tab
      repeat for each line tLine in sOut["failed"]
         put return & "- " & item 2 of tLine & ": " & item 3 of tLine after tText
      end repeat
      put return & return & "Open Components to try again." after tText
   end if
   return tText
end pbResultText

-- A component's title, as the release's list gives it
private function pbTitle pId
   if sOut["titles"][pId] is not empty then
      return sOut["titles"][pId]
   end if
   return pId
end pbTitle

-- "a, b and c" of the items pItems
private function pbAndList pItems
   set the itemDelimiter to comma
   if the number of items of pItems <= 1 then
      return pItems
   end if
   replace comma with ", " in pItems
   return item 1 to -2 of pItems & " and" & item -1 of pItems
end pbAndList

-- The text as htmlText: a paragraph a line, a bullet for "- ", and a
-- heading for a line that ends with a colon (as the kit dialog's)
private function pbTextHtml pText
   local tHtml, tLine
   repeat for each line tLine in pText
      if tLine begins with "- " then
         put "<p>" & numToCodepoint(8226) & "  " & lkEscape(char 3 to -1 of tLine) & "</p>" after tHtml
      else if tLine is not empty and the last char of tLine is ":" then
         put "<p><font color=" & quote & lkHex(lkColor("ink")) & quote & "><b>" & lkEscape(tLine) & "</b></font></p>" after tHtml
      else
         put "<p>" & lkEscape(tLine) & "</p>" after tHtml
      end if
   end repeat
   return tHtml
end pbTextHtml

-- "41.2 MB"
private function pbSize pBytes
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
end pbSize
