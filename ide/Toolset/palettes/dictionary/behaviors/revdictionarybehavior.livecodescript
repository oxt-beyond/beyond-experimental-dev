script "revDictionaryBehavior" with behavior "revPaletteBehavior"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
-- its Git history and CHANGELOG.md say what changed.

-- The dictionary starts to hide elements at lower than 992 pixels
-- *TODO* Tweak the CSS to rearrange things appropriately
constant kDictionaryMinWidth = 992

-- Some browsers have a built-in scrollbar. Add a fudge factor to
-- take this into account
constant kScrollbarFudge = 18

-- The background colour for the dictionary stack
constant kBackColor = "Gray75"

local sTab, sEntry
-- OXT-Beyond: true in the dark appearance (dictReadAppearance); the
-- pending look again at macOS's appearance after a switch, and how many
-- looks are left
local sDark, sAppearanceMsg, sAppearanceTries
-- OXT-Beyond: the preference that keeps the entries looked up, whether
-- and whether the window was opened on a word (dictRestoreHistory)
constant kHistoryPreference = "cDictionaryHistory"
local sOpenedOnEntry
-- OXT-Beyond: how many more times the page loaded is offered its
-- history, half a second apart (a minute), and whether it has said it
-- has it
constant kHistoryOffers = 120
local sHistoryOffersLeft, sHistoryTaken
on setAsBehavior pTarget
   dispatch "setAsBehavior" to stack oxtIDEFrameBehavior() with the long id of this me
   set the behavior of pTarget to the long id of this me
end setAsBehavior

on openStack
   local tMinWidth
   put kDictionaryMinWidth + kScrollbarFudge into tMinWidth
   lock screen
   --Force the browser to actually resize
   set the rect of widget "Dictionary" of me to 0,0,0,0
   -- OXT-Beyond: and dictionaryHistory, by which the page says what was
   -- looked up (dictRestoreHistory below)
   set the javascripthandlers of widget "Dictionary" of me to "linkClicked" & return & "showUpgradeOptions" \
         & return & "dictionaryHistory" & return & "dictionaryHistoryWanted"
   set the width of me to tMinWidth
   set the minWidth of me to tMinWidth
   set the title of me to "Dictionary"
   -- set the backColor of me to kBackColor
   if sTab is empty then
      put "api" into sTab
   end if
   -- OXT-Beyond: the pages follow the desktop between light and dark
   get dictReadAppearance()
   if there is a stack "revIDELibrary" then
      oxtIDESubscribe "ideSystemAppearanceChanged"
      -- OXT-Beyond Experimental: and have the colour chosen for the IDE
      oxtIDESubscribe "ideLookColorChanged"
   end if
   oxtIDEGenerateDictionaryHTML sTab, sEntry["library"], sEntry["entry"], sEntry["type"]
   -- OXT-Beyond: (the page made opens on that word, and keeps it)
   put sEntry["entry"] is not empty into sOpenedOnEntry
   put empty into sEntry
   showTab sTab
   set the cantModify of me to true
   unlock screen
   -- OXT-Beyond: the page fills the window once it is open
   send "dictFitPage" to me in 0 milliseconds
end openStack

on resizeStack
   set the rect of widget "Dictionary" of me to the contentRect of me
end resizeStack

-- OXT-Beyond: the browser widget is set to 0,0,0,0 as the window opens,
-- and was given the window's contentRect only by a resizeStack, which
-- comes when the width set above changes the window's, or by
-- browserNavigateComplete. A window that opened at the width it already
-- had (where it was last, as the IDE keeps a palette's place) got neither
-- on Windows, and its page stayed a point at the top left: the Dictionary
-- was blank, the window's own colour (the IDE tour's 13-dictionary in the
-- dark, rc.6.11 to rc.6.15; its widget read 0,0,1,1, and a resizeStack
-- drew the page). The page is now fitted once the window is open. A
-- window that got a resizeStack is given the same rect again
on dictFitPage
   if the mode of me is not 0 then
      resizeStack
   end if
end dictFitPage

on showAPIs
   showTab "api"
end showAPIs

on showGuides
   showTab "guide"
end showGuides

on showTab pTab
   hiliteFrameItem pTab
   put pTab into sTab
   -- OXT-Beyond: makes the page and its data first if they are missing
   -- (with the text dictionary chosen in Preferences they never were)
   oxtIDEEnsureBrowserDictionary pTab
   local tUrl
   put "file://" & oxtIDEGetDictionaryUrl(pTab) into tUrl
   replace " " with "%20" in tUrl
   -- (the page puts itself in the dark before it is first drawn)
   if sDark is true then
      put "?appearance=dark" after tUrl
   end if
   -- OXT-Beyond Experimental: (and in the colour chosen for the IDE)
   if dictAccent() is not empty then
      if sDark is true then
         put "&" after tUrl
      else
         put "?" after tUrl
      end if
      put "accent=" & dictAccent() after tUrl
   end if
   -- (in the web IDE it cannot read that, and reads the IDE's page)
   dictMarkWebPage
   -- (a page loaded again gets its history again)
   put false into sHistoryTaken
   put kHistoryOffers into sHistoryOffersLeft
   set the url of widget "Dictionary" of me to tUrl
end showTab

on browserNavigateComplete
   -- OXT-Beyond: in the web IDE a page that has loaded is given the
   -- appearance as a switch gives it too, so one that could not read the
   -- IDE's page as it opened (dictMarkWebPage) is not left light
   if the platform is "HTML5" then
      dictApplyAppearance
   end if
   if sEntry is not empty then
      do "goEntryName('" & sEntry["library"] & "','" & sEntry["entry"] & "','" & sEntry["type"] & "')" in widget "Dictionary" of me
      put empty into sEntry
      -- OXT-Beyond: opened on a word, the page keeps it and gets its
      -- history back; opened without one it shows the last entry
      put true into sOpenedOnEntry
   end if
   dictRestoreHistory
   if the mode of me is not 0 then
      resizeStack
   end if
end browserNavigateComplete

-- OXT-Beyond: the Dictionary opens where it was last, with the entries
-- looked up before in its history (richmond62 and bwmilby, openxtalk.org
-- p=27234, p=27237). It opened on its first entry, "$", every time, with
-- an empty history. The API page reports its library and history after
-- each entry shown (history_report in dictionary_functions.js), as
-- URI-encoded text that is kept with the preferences and handed back to
-- the page once it has loaded. The text goes back inside a quoted
-- JavaScript string, so it is passed only when it is made of the
-- characters that encoding leaves: anything else is dropped.
on dictionaryHistory pState
   if sTab is not "api" then exit dictionaryHistory
   -- (the page reports only once it has been given its history: it has
   -- it, and is offered it no more, see dictRestoreHistory)
   put true into sHistoryTaken
   put false into sOpenedOnEntry
   if not dictHistoryIsSafe(pState) then exit dictionaryHistory
   if pState is oxtIDEGetPreference(kHistoryPreference) then exit dictionaryHistory
   oxtIDESetPreference kHistoryPreference, pState
end dictionaryHistory

function dictHistoryIsSafe pState
   if pState is empty or the number of chars of pState > 20000 then return false
   return matchText(pState, "^[A-Za-z0-9%._~!*()-]+$")
end dictHistoryIsSafe

-- The page is offered its history every half second until it says it
-- has it, or its offers run out: the page takes it once (history_restore
-- keeps what it was given first) and reports its history from then on
-- (dictionaryHistory above), and that report is how the IDE knows. The
-- call itself cannot say: "do ... in widget" hands back nothing the page
-- answered, and on Windows it throws for a page that has just loaded.
-- Before this the first call that did not throw was taken as delivered,
-- also to a page that had no history_restore yet; such a page had its
-- history only if it asked for it itself (dictionaryHistoryWanted), and
-- on a slow Windows machine the Dictionary opened on "$" (the IDE tour's
-- dictionary step, 2026-12-22).
private command dictRestoreHistory
   local tState, tShow, tError
   if sTab is not "api" or sHistoryTaken is true then
      put false into sOpenedOnEntry
      exit dictRestoreHistory
   end if
   put sOpenedOnEntry is not true into tShow
   -- (with nothing kept, the call still tells the page it may report)
   put oxtIDEGetPreference(kHistoryPreference) into tState
   if not dictHistoryIsSafe(tState) then put empty into tState
   try
      -- (the script answers a string whatever happens in the page: the
      -- browser widget refuses any other answer as a script error, and in
      -- the web IDE that error comes later, outside this try, when the
      -- page throws; a page that has not loaded its functions yet is
      -- left alone)
      do "try { if (typeof history_restore === 'function') history_restore('" & tState & "'," & tShow & "); } catch (e) {} 'ok'" in widget "Dictionary" of me
   catch tError
      -- (a page asked as it has just loaded answers nothing on Windows,
      -- which the widget refuses, see dictApplyAppearance)
   end try
   dictOfferHistoryAgain
end dictRestoreHistory

-- The page has shown its first entry and has not been given its history:
-- it is given it now, not at the next offer
on dictionaryHistoryWanted
   send "dictGiveHistory" to me in 50 milliseconds
end dictionaryHistoryWanted

on dictGiveHistory
   dictRestoreHistory
end dictGiveHistory

-- OXT-Beyond: offer the page its history again in half a second, while
-- it has not said it has it and offers are left for this page
private command dictOfferHistoryAgain
   if sHistoryTaken is true then exit dictOfferHistoryAgain
   -- (the window was closed: nothing to offer it to)
   if the mode of me is 0 then exit dictOfferHistoryAgain
   if sHistoryOffersLeft is not a number or sHistoryOffersLeft < 1 then
      exit dictOfferHistoryAgain
   end if
   subtract 1 from sHistoryOffersLeft
   if "dictGiveHistory" is not in the pendingMessages then
      send "dictGiveHistory" to me in 500 milliseconds
   end if
end dictOfferHistoryAgain

on navigateToEntry pLibrary, pEntry, pType
   put pLibrary into sEntry["library"]
   put pEntry into sEntry["entry"]
   put pType into sEntry["type"]
   if the mode of me is not 0 then
      browserNavigateComplete
   end if
   toplevel me
end navigateToEntry

on linkClicked pLink
   launch url pLink
end linkClicked

on showUpgradeOptions pEdition, pDisplayName
   -- OXT-Beyond: no LiveCode Ltd sales page and no tracking parameters;
   -- every edition's address is the OpenXTalk forum
   launch url oxtEnvironmentEditionProperty("edition_external_url", pEdition)
end showUpgradeOptions

# bug 17819 enable cmd+c in dictionary
on commandKeyDown pWhich
   switch pWhich
      case "A"
         -- trap Cmd + A for select all
      case "C"
         -- trap Cmd + C for copy
         break
      case "W"
         close me
         break
      default
         pass commandKeyDown
   end switch
end commandKeyDown

################################################################################
#
# OXT-Beyond: light and dark
#

-- Reads the desktop's appearance, as the Tools palette reads it (revTools'
-- tmGenerate): macOS's and Windows' systemAppearance, and on Linux, where
-- the systemAppearance is always light, how dark the GTK theme's window
-- colour is. True when it changed. The stack's own colour is put back.
private function dictReadAppearance
   local tDark, tSaved, tSum, tError
   put false into tDark
   try
      if the platform contains "linux" then
         put the backgroundColor of me into tSaved
         lock screen
         set the backgroundColor of me to empty
         put the effective backgroundColor of me into tSum
         set the backgroundColor of me to tSaved
         unlock screen
         if item 1 of tSum is a number and item 3 of tSum is a number then
            put item 1 of tSum + item 2 of tSum + item 3 of tSum < 234 into tDark
         end if
      else
         put the systemAppearance is "dark" into tDark
      end if
   catch tError
      -- (an engine without the property: light, as before)
   end try
   if tDark is (sDark is true) then
      return false
   end if
   put tDark into sDark
   return true
end dictReadAppearance

-- The page in the browser in the appearance read, after a switch: its
-- html element has the class oxt-dark in the dark (html_viewer/css/
-- oxt-dark.css), so a switch needs no new page and loses no place. (A page
-- as it opens takes it from its URL, ?appearance=dark: showTab. Asked as
-- the page has just loaded, the browser widget on Windows answered
-- nothing, which it refuses as a script error. In the web IDE, where the
-- URL cannot say it, the page is asked as it has loaded:
-- browserNavigateComplete.)
private command dictApplyAppearance
   local tError
   dictMarkWebPage
   if there is not a widget "Dictionary" of me then
      exit dictApplyAppearance
   end if
   try
      -- (the script answers a string: the browser widget refuses any
      -- other answer, as a script error)
      -- (OXT-Beyond Experimental: and the colour chosen for the IDE, whose
      -- shades are others in the dark)
      do "document.documentElement.classList.toggle('oxt-dark', " & (sDark is true) & "); " & \
            "if (typeof oxtAccent === 'function') oxtAccent('" & dictAccent() & "'); 'ok'" in widget "Dictionary" of me
   catch tError
   end try
end dictApplyAppearance

-- OXT-Beyond Experimental: the colour chosen for the IDE (oxtIDEColors) as
-- the pages take it: the colour of words and the one behind white words, for
-- the appearance read, as six hex digits each with a "-" between them
-- (html_viewer/css/oxt-accent.css). Empty by default: the pages are as they
-- were
private function dictAccent
   local tInk, tSolid, tError
   try
      if oxtIDELookAccent() is "Default" then
         return empty
      end if
      put oxtIDELookColor("accentInk", sDark is true) into tInk
      put oxtIDELookColor("accent", sDark is true) into tSolid
   catch tError
      return empty
   end try
   if tInk is not a color or tSolid is not a color then
      return empty
   end if
   return format("%02x%02x%02x-%02x%02x%02x", item 1 of tInk, item 2 of tInk, item 3 of tInk, \
         item 1 of tSolid, item 2 of tSolid, item 3 of tSolid)
end dictAccent

-- OXT-Beyond Experimental: another colour was chosen for the IDE
on ideLookColorChanged
   if the mode of me is not 0 then
      dictApplyAppearance
   end if
end ideLookColorChanged

-- In the web IDE the page cannot take the dark from its URL: the web
-- engine's browser widget shows a file from an object URL, which carries
-- no "?appearance=dark" (em-browser.js, _fileOf), so in a dark browser the
-- page opened light, white in the dark IDE (0.2.7-rc.6.10 to 0.2.7). There
-- the appearance read is said on the IDE's own page, which holds the
-- Dictionary's in a frame, and the page reads it as it opens (html_viewer's
-- templates), before it is first drawn. It is said again at each switch,
-- for the next page
private command dictMarkWebPage
   local tAppearance, tAccent, tError
   if the platform is not "HTML5" then
      exit dictMarkWebPage
   end if
   if sDark is true then
      put "dark" into tAppearance
   else
      put "light" into tAppearance
   end if
   try
      -- (OXT-Beyond Experimental: and the colour chosen for the IDE)
      put "document.documentElement.setAttribute('data-oxt-dictionary-accent', '" & dictAccent() & "'); " into tAccent
      do tAccent & "document.documentElement.setAttribute('data-oxt-dictionary-appearance', '" & tAppearance & "'); 'ok'" as "JavaScript"
   catch tError
   end try
end dictMarkWebPage

-- On macOS the systemAppearance comes from the user defaults, which can
-- still hold the old appearance when the switch is announced: it is read
-- again every 300 milliseconds, ten times, until it has changed (as the
-- Tools palette does, tmRecheckAppearance)
on ideSystemAppearanceChanged
   if the mode of me is 0 then
      exit ideSystemAppearanceChanged
   end if
   if sAppearanceMsg is not empty then
      cancel sAppearanceMsg
      put empty into sAppearanceMsg
   end if
   put 10 into sAppearanceTries
   dictRecheckAppearance
end ideSystemAppearanceChanged

on dictRecheckAppearance
   put empty into sAppearanceMsg
   if the mode of me is 0 then
      exit dictRecheckAppearance
   end if
   if dictReadAppearance() then
      dictApplyAppearance
      exit dictRecheckAppearance
   end if
   subtract 1 from sAppearanceTries
   if sAppearanceTries > 0 then
      send "dictRecheckAppearance" to me in 300 milliseconds
      put the result into sAppearanceMsg
   end if
end dictRecheckAppearance
