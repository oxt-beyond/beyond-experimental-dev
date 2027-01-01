script "revSettingsKit" with behavior "revToolKit"
-- OXT-Beyond: a window of settings, in the look of Home and Learn: the
-- sections at the left in a dark sidebar, a search over all of them above,
-- and at the right the section's page, with a row for each setting: its
-- name, a few words that explain it, and its switch, menu or field.
--
-- Preferences is the first of these windows. revToolKit is this kit's
-- behavior, so a window that uses it has every tk... and lk... handler.
--
-- A window uses it as its behavior, and says what it has with one array
-- (skTake), before it opens. With skTakeAgain it takes another one while it
-- is open, for rows that come and go.
--
--    ["title"], ["text"], ["icon"]       of the window
--    ["hint"]                            what the search says while it is empty
--    ["sections"]                        their keys, one a line, and of each
--    ["section"][key]["label"], ["icon"], ["text"], ["cards"], and ["mark"]:
--                                        the key of a setting; while it is on
--                                        the section has a small check mark
--    ["many"]                            true when there can be more of them
--                                        than the window is high: they scroll,
--                                        and a search leaves only those it
--                                        found something in
--    ["card"][key]["title"], ["text"], ["rows"]
--    ["row"][key]["kind"], ["label"], ["help"], and what its kind needs:
--
--    "switch"
--    "menu"      ["items"]: lines of value|words; ["ask"] as below for one
--                more item, "Other...", that asks for a file
--    "number"    ["min"], ["max"], ["unit"]
--    "size"      two numbers, a width and a height; ["min"], ["max"],
--                ["sign"]: what stands between them, when not a times sign
--    "text"      ["hint"], ["wide"] true for a long one
--    "path"      ["ask"]: "file" or "folder", or "own" when its button asks
--                the window (skDo); ["hint"]; ["types"] for a file, one a line:
--                its words|the ends of the files' names, by commas|; and
--                ["folder"], where a path begins that is not a whole one
--    "list"      its value is lines, each of them words, and after a tab a note
--                at its right, and after another the name of the note's color.
--                ["note"]: how wide the notes are, if there are any;
--                ["many"] true when several lines can be chosen; ["hint"]: what
--                it says while it is empty; ["least"], ["most"]: how many
--                lines are seen; ["drop"] true when files can be dropped on
--                it (skDropped); ["buttons"] below it, one a line:
--                key|words|icon|"chosen" when it is for the lines that are
--                chosen; ["delete"]: the one that the Delete key presses
--    "color"     ["items"]: lines of colour|words
--    "button"    ["button"]: its words, ["icon"]
--    "words"     its value is words that only say something, or nothing;
--                ["beside"]: true when they are beside the label, not below
--    "own"       the window draws it: skHeight and skDraw
--
--    of any row  ["also"]: other words the search finds it by
--                ["needs"]: the key of a switch that has to be on for it, or
--                "not" and the key of one that has to be off
--                ["restart"]: true when it takes a restart
--                ["free"]: true when it has no first value, so that no
--                button puts it back
--                ["none"]: what it is called when it has no value, in the
--                words of that button ("nothing" otherwise)
--
-- The window has these handlers:
--
--    function skGet pKey            a setting's value now (and of a button below
--                                   a list false when it is off)
--    function skDefault pKey        what it was to begin with: a row that is
--                                   something else has a small button that puts
--                                   it back, and so has its section
--    function skSet pKey, pValue    sets it, and returns nothing, or why not
--    command skDo pKey              the button of a row, or one of the sidebar
--    function skHeight pKey, pWidth how high its own row is in that width
--    command skDraw pKey, pGroup, pRect
--                                   makes or places what is in it
--
-- It can have skShown (a section has come), skAction (something was done with a
-- control of its own), skRefreshOwn, skRebuilt and skEscape; for its lists
-- skDropped pKey, pFiles, skPicked pKey, pLines (other lines are chosen:
-- skChosen says which) and skOpen pKey, pLine (a double click, or Return).
--
-- A change is kept at once. What is typed is kept when the field is left,
-- with Return, or when the window or the page is.

-- The sidebar's width, and where its parts are
constant kSideWidth = 236
constant kSearchTop = 76
constant kNavTop = 122
-- From one section to the next: as it should be, and when the window is low
constant kNavStep = 34
constant kNavLeast = 27
-- How many of them are seen at the least when they scroll (["many"])
constant kNavSeen = 5
-- The page: how far down it begins, the room at its sides, and how wide its
-- rows are at the most
constant kPageTop = 88
constant kPageSide = 28
constant kPageWidest = 780
-- A row: the room at its sides and above and below its words, and how high
-- it is at the least
constant kRowSide = 16
constant kRowAbove = 10
constant kRowLeast = 46
-- (the lines of a label are this much higher than its formattedHeight says:
-- its margins, see lkLabel, are less than the engine takes for none)
constant kInset = 4
constant kGap = 22
-- The room between a row's words and its control for the button that puts
-- the setting back
constant kBack = 28
-- How high the line at the foot of the page is that speaks of a restart
constant kFoot = 52
-- How many rows a search shows at the most
constant kMostFound = 40
-- How many lines of a list are seen, when its row does not say
constant kListLeast = 3
constant kListMost = 9

-- What the window has (skTake)
local sSk
-- The rows that have their controls, and the row and the part of it that
-- each control is: ["row"], ["part"]
local sSkMade, sSkPart
-- The rows on the page now, one a line, and its cards: of each its title,
-- its text and its rows
local sSkRows, sSkCards
-- How many cards there are for a page: as many as a section has at the most,
-- or as there are sections, as what a search finds is a card for each
local sSkMost
-- The section in front, and the words that are searched for
local sSkSection, sSkWords
-- The sections that the sidebar shows now, when they scroll (["many"]), and
-- whether they are others, so that the one in front is to come into view
local sSkNav, sSkNavNew
-- The row whose field has something in it that was not kept yet
local sSkTyped
-- What is wrong with what was typed, by row, and what was said of a row in
-- the place of its explanation (skSay)
local sSkWrong, sSkSays
-- Whether something was changed that takes a restart
local sSkRestart
-- Whether a row has other words now, so that the page is to be laid out again
local sSkAgain
-- What the page is about, or what was found: the line under its title
local sSkAbout

################################################################################
#
# What the window has
#

-- Takes what the window has (the array is described above), and the section
-- it opens with
command skTake pArray, pSection
   local tSection, tCard, tRow
   if pArray["sections"] is not sSk["sections"] then
      put true into sSkNavNew
   end if
   put pArray into sSk
   -- what the search looks in
   repeat for each line tSection in sSk["sections"]
      repeat for each line tCard in sSk["section"][tSection]["cards"]
         repeat for each line tRow in sSk["card"][tCard]["rows"]
            put tSection into sSk["row"][tRow]["section"]
            put tCard into sSk["row"][tRow]["card"]
            put sSk["row"][tRow]["label"] & return & sSk["row"][tRow]["help"] & return & sSk["row"][tRow]["also"] & return & \
                  sSk["card"][tCard]["title"] & return & sSk["section"][tSection]["label"] & return & \
                  sSk["row"][tRow]["button"] & return & sSk["row"][tRow]["hint"] into sSk["row"][tRow]["find"]
         end repeat
      end repeat
   end repeat
   if pSection is among the lines of sSk["sections"] then
      put pSection into sSkSection
   else if sSkSection is not among the lines of sSk["sections"] then
      put line 1 of sSk["sections"] into sSkSection
   end if
end skTake

-- Takes what the window has now, while it is open: another stack's settings,
-- or other rows. A row that is the same keeps its controls, and one that has
-- other words has those. With other sections the window is built anew.
command skTakeAgain pArray
   local tWas, tKey, tLocked
   if there is no graphic "sk_side" of me then
      skTake pArray
      exit skTakeAgain
   end if
   skKeep
   put sSk into tWas
   lock screen
   skTake pArray
   if skSideOf(tWas) is not skSideOf(sSk) then
      tkRebuild true
      unlock screen
      exit skTakeAgain
   end if
   put the lockMessages into tLocked
   lock messages
   repeat for each line tKey in the keys of sSkMade
      if sSkMade[tKey]["made"] is true and skMadeOf(tWas["row"][tKey]) is not skMadeOf(sSk["row"][tKey]) then
         skTakeRowOut tKey
      end if
   end repeat
   skNameWindow
   skMakeCards
   set the lockMessages to tLocked
   skShow true
   unlock screen
end skTakeAgain

-- What the sidebar is made of
private function skSideOf pArray
   local tKey, tPart, tAll
   repeat for each item tPart in "icon,hint,many,sections,foot"
      put pArray[tPart] & numToChar(1) after tAll
   end repeat
   repeat for each line tKey in pArray["sections"]
      repeat for each item tPart in "label,icon,mark"
         put pArray["section"][tKey][tPart] & numToChar(1) after tAll
      end repeat
   end repeat
   repeat for each line tKey in pArray["foot"]
      repeat for each item tPart in "button,icon,help,style"
         put pArray["row"][tKey][tPart] & numToChar(1) after tAll
      end repeat
   end repeat
   return tAll
end skSideOf

-- What a row's controls are made of: not its name and its explanation, which
-- are written again. (A row that is not there any more is made of nothing.)
private function skMadeOf pRow
   local tPart, tAll
   repeat for each item tPart in "kind,items,button,icon,hint,ask,unit,sign,wide,beside,buttons,note,many,drop"
      put pRow[tPart] & numToChar(1) after tAll
   end repeat
   return tAll
end skMadeOf

-- Takes a row's controls out
private command skTakeRowOut pKey
   local tName, tObj
   repeat for each line tName in sSkMade[pKey]["controls"]
      tkTakeOut tName
      delete variable sSkPart[tName]
   end repeat
   repeat for each item tName in "_l,_h,_back"
      if sSkMade[pKey]["back"] is true or tName is not "_back" then
         tkTakeOut pKey & tName
         delete variable sSkPart[pKey & tName]
      end if
   end repeat
   put pKey & "_own" into tName
   if there is a group tName of me then
      repeat for each line tObj in tkIn(tName)
         tkTakeOut tObj
      end repeat
      delete group tName of me
   end if
   delete graphic (pKey & "_line") of me
   delete variable sSkMade[pKey]
   delete variable sSkWrong[pKey]
   delete variable sSkSays[pKey]
   if sSkTyped is pKey then
      put empty into sSkTyped
   end if
   set the wholeMatches to true
   get lineOffset(pKey, sSkRows)
   if it > 0 then
      delete line it of sSkRows
   end if
end skTakeRowOut

-- The section in front
function skSection
   return sSkSection
end skSection

-- The words that are searched for, and nothing when a section is shown
function skWords
   return sSkWords
end skWords

-- The rows that are on the page now, one a line
function skRows
   return sSkRows
end skRows

-- The rows that have every word of pWords in them
function skFind pWords
   local tFound, tSection, tCard, tRow, tWord, tAll
   repeat for each line tSection in sSk["sections"]
      repeat for each line tCard in sSk["section"][tSection]["cards"]
         repeat for each line tRow in sSk["card"][tCard]["rows"]
            put true into tAll
            repeat for each word tWord in pWords
               if tWord is not in sSk["row"][tRow]["find"] then
                  put false into tAll
                  exit repeat
               end if
            end repeat
            if tAll then
               put tRow & return after tFound
            end if
         end repeat
      end repeat
   end repeat
   delete the last char of tFound
   return tFound
end skFind

################################################################################
#
# The window
#

on tkBuild
   put empty into sSkMade
   put empty into sSkPart
   put empty into sSkRows
   put empty into sSkWrong
   put empty into sSkSays
   put empty into sSkNav
   skBuildSide
   skBuildPage
   skShow
end tkBuild

private command skBuildSide
   local tObj, tSection, tButton, tHome, tLabel
   get lkBox("sk_side", lkR(0, 0, kSideWidth, 100), lkColor("side"), 0, empty)
   put lkBox("sk_tile", lkR(18, 20, 54, 56), tkAccent(), 11, empty) into tObj
   lkGradient tObj, lkMix(tkAccent(), "255,255,255", 0.2) & "|" & tkAccent(), "18,20", "54,56"
   get tkDrawing("sk_tile_icon", tkIcon(sSk["icon"], "255,255,255"), lkR(26, 28, 46, 48), empty)
   put lkLabel("sk_name", lkR(64, 20, kSideWidth - 8, 42), empty, 18, "255,255,255", empty) into tObj
   set the dontWrap of tObj to true
   put lkLabel("sk_line", lkR(64, 43, kSideWidth - 8, 59), empty, 11, lkColor("sideMuted"), empty) into tObj
   set the dontWrap of tObj to true
   skNameWindow
   tkInput "sk_search", sSk["hint"], "search", empty, sSkWords, false, true
   if sSk["many"] is true then
      put "sk_nav" into tHome
      tkPage tHome, empty, lkColor("sideMuted")
      -- (what makes it begin and end where it does)
      get lkBox("sk_navground", lkR(0, 0, 10, 30), empty, 0, tHome)
   end if
   repeat for each line tSection in sSk["sections"]
      put sSk["section"][tSection]["label"] into tLabel
      tkButton "nav_" & tSection, tLabel, sSk["section"][tSection]["icon"], "nav", tHome
      put the long id of button ("nav_" & tSection) of me into tObj
      set the label of tObj to skNavLabel(tSection, tObj)
      if the label of tObj is not tLabel then
         set the toolTip of tObj to tLabel
      end if
      -- (one of them is in the Tab key's way: the one in front)
      set the traversalOn of button ("nav_" & tSection) of me to false
   end repeat
   repeat for each line tButton in sSk["foot"]
      put sSk["row"][tButton]["style"] into tLabel
      if tLabel is empty then
         put "dark" into tLabel
      end if
      tkButton tButton, sSk["row"][tButton]["button"], sSk["row"][tButton]["icon"], tLabel, empty, sSk["row"][tButton]["help"]
   end repeat
end skBuildSide

-- The window's name above the sections, and the line below it: as much of
-- them as there is room for, as the name may be a stack's
private command skNameWindow
   local tPair, tObj, tText
   repeat for each item tPair in "sk_name|title,sk_line|text"
      set the itemDelimiter to "|"
      put the long id of field (item 1 of tPair) of me into tObj
      put sSk[item 2 of tPair] into tText
      set the itemDelimiter to comma
      set the text of tObj to tkFit(tText, the width of tObj - 4, tObj)
      if the text of tObj is tText then
         set the toolTip of tObj to empty
      else
         set the toolTip of tObj to tText
      end if
   end repeat
end skNameWindow

-- A section's name, as much of it as the sidebar is wide for
private function skNavLabel pSection, pObj
   if sSk["many"] is not true then
      return sSk["section"][pSection]["label"]
   end if
   return tkFit(sSk["section"][pSection]["label"], kSideWidth - 20 - 50, pObj)
end skNavLabel

private command skBuildPage
   local tObj
   put lkLabel("sk_title", lkR(0, 0, 100, 30), empty, 22, lkColor("ink"), empty) into tObj
   set the dontWrap of tObj to true
   put lkLabel("sk_about", lkR(0, 0, 100, 18), empty, 13, lkColor("soft"), empty) into tObj
   set the dontWrap of tObj to true
   tkButton "sk_back", "Reset Section", "rotate-ccw", "plain", empty, "Puts the settings on this page back to what they were in the beginning"
   tkShow "sk_back", false
   tkNotice "sk_restart", "info", "accent"
   tkSetText "sk_restart", "Some of this takes effect when the IDE starts again."
   tkShow "sk_restart", false
   tkPage "sk_page"
   -- (what makes the page begin and end where it does)
   get lkBox("sk_ground", lkR(0, 0, 30, 30), empty, 0, "sk_page")
   put 0 into sSkMost
   skMakeCards
   put lkLabel("sk_nothing", lkR(0, 0, 100, 40), empty, 13, lkColor("soft"), "sk_page", "center") into tObj
   hide tObj
end skBuildPage

-- The cards, as many as a page can have
private command skMakeCards
   local tMost, tSection, tNumber, tObj
   put min(kMostFound, the number of lines of sSk["sections"]) into tMost
   repeat for each line tSection in sSk["sections"]
      put max(tMost, the number of lines of sSk["section"][tSection]["cards"]) into tMost
   end repeat
   repeat with tNumber = sSkMost + 1 to tMost
      put lkLabel("sk_card" & tNumber, lkR(0, 0, 100, 18), empty, 13, lkColor("ink"), "sk_page") into tObj
      set the textStyle of tObj to "bold"
      hide tObj
      put lkLabel("sk_cardtext" & tNumber, lkR(0, 0, 100, 18), empty, 12, lkColor("soft"), "sk_page") into tObj
      hide tObj
      put lkBox("sk_panel" & tNumber, lkR(0, 0, 30, 30), lkColor("panel"), 10, "sk_page") into tObj
      lkBorder tObj, lkColor("line")
      hide tObj
      if sSkMost > 0 then
         -- (one that comes later: its panel goes behind the rows)
         set the relayerGroupedControls to true
         set the layer of tObj to the layer of graphic "sk_ground" of me + 1
      end if
   end repeat
   put max(sSkMost, tMost) into sSkMost
end skMakeCards

-- How high the window has to be for its sections, and what is at the foot of
-- the sidebar. A window takes this, or more, for its minHeight.
function skLeastHeight
   return skSideHeight(kNavLeast)
end skLeastHeight

private function skSideHeight pStep
   local tCount
   put the number of lines of sSk["sections"] into tCount
   if sSk["many"] is true then
      put kNavSeen into tCount
      put kNavStep into pStep
   end if
   return kNavTop + pStep * tCount + 38 * the number of lines of sSk["foot"] + 14
end skSideHeight

on tkLayout
   local tWidth, tHeight, tObj, tTop, tSection, tButton, tLeft, tWide, tBack, tPage, tLocked, tStep
   put the width of me into tWidth
   put the height of me into tHeight
   lock screen
   put the lockMessages into tLocked
   lock messages
   -- the sidebar
   put the long id of graphic "sk_side" of me into tObj
   set the rect of tObj to 0, 0, kSideWidth, tHeight
   lkGradient tObj, lkSideRamp(), "0,0", 0 & comma & tHeight
   tkPlace "sk_search", 14, kSearchTop, kSideWidth - 28, 32
   if sSk["many"] is true then
      tkPlace "sk_nav", 0, kNavTop - 2, kSideWidth, tHeight - 14 - 38 * the number of lines of sSk["foot"] - kNavTop
      skPlaceNav
   else
      put kNavTop into tTop
      put kNavStep into tStep
      if skSideHeight(kNavStep) > tHeight then
         put max(kNavLeast, (tHeight - skSideHeight(0)) div the number of lines of sSk["sections"]) into tStep
      end if
      repeat for each line tSection in sSk["sections"]
         tkPlace "nav_" & tSection, 10, tTop, kSideWidth - 20, tStep - 2
         add tStep to tTop
      end repeat
   end if
   put tHeight - 14 into tTop
   repeat for each line tButton in sSk["foot"]
      subtract 30 from tTop
      tkPlace tButton, 14, tTop, kSideWidth - 28, 30
      subtract 8 from tTop
   end repeat
   -- the page
   put kSideWidth + kPageSide into tLeft
   put min(kPageWidest, tWidth - kSideWidth - 2 * kPageSide) into tWide
   put tkWidth("sk_back") into tBack
   set the rect of field "sk_title" of me to tLeft, 14, tLeft + tWide - tBack - 12, 48
   set the rect of field "sk_about" of me to tLeft, 48, tWidth - kPageSide, 70
   skSayAbout
   tkPlace "sk_back", tLeft + tWide - tBack, 18, tBack, 28
   put tHeight - kPageTop into tPage
   if sSkRestart is true then
      subtract kFoot from tPage
      tkPlace "sk_restart", tLeft, tHeight - 46, tWide, 34
   end if
   tkShow "sk_restart", sSkRestart is true
   tkPlace "sk_page", kSideWidth, kPageTop, tWidth - kSideWidth, tPage
   set the lockMessages to tLocked
   skPlacePage
   unlock screen
end tkLayout

################################################################################
#
# The page
#

-- Goes to a section, and to a card or a row of it
command skGo pSection, pKey
   skQuiet
   skKeep
   if pSection is not among the lines of sSk["sections"] then
      exit skGo
   end if
   put pSection into sSkSection
   if sSkWords is not empty then
      put empty into sSkWords
      tkSetText "sk_search", empty
   end if
   skShow
   dispatch "skShown" to me with sSkSection
   if pKey is not empty then
      skReveal pKey
   end if
end skGo

-- Shows the rows that have pWords in them, or the section again
command skSearch pWords
   put word 1 to -1 of pWords into pWords
   if pWords is sSkWords then
      exit skSearch
   end if
   skQuiet
   skKeep
   put pWords into sSkWords
   if the text of field "sk_search" of me is not pWords and word 1 to -1 of the text of field "sk_search" of me is not pWords then
      tkSetText "sk_search", pWords
   end if
   skShow
end skSearch

-- Brings a row, or a card, into view
command skReveal pKey
   local tNumber
   if sSkMade[pKey]["made"] is true and pKey is among the lines of sSkRows then
      tkReveal "sk_page", sSkMade[pKey]["top"] - 12, sSkMade[pKey]["bottom"] + 12
      exit skReveal
   end if
   repeat with tNumber = 1 to the number of elements of sSkCards
      if sSkCards[tNumber]["key"] is pKey then
         tkReveal "sk_page", sSkCards[tNumber]["top"] - 8, sSkCards[tNumber]["top"] + the height of group "sk_page" of me - 8
         exit repeat
      end if
   end repeat
end skReveal

-- What is on the page: the section's cards, or one card for each section
-- with rows that were found
private command skWhatIsShown
   local tCard, tNumber, tFound, tRow, tSection, tLast, tCount, tShown
   put empty into sSkCards
   put 0 into tNumber
   if sSkWords is empty then
      repeat for each line tCard in sSk["section"][sSkSection]["cards"]
         add 1 to tNumber
         put tCard into sSkCards[tNumber]["key"]
         put sSk["card"][tCard]["title"] into sSkCards[tNumber]["title"]
         put sSk["card"][tCard]["text"] into sSkCards[tNumber]["text"]
         put sSk["card"][tCard]["rows"] into sSkCards[tNumber]["rows"]
      end repeat
      set the text of field "sk_title" of me to sSk["section"][sSkSection]["label"]
      skSayAbout sSk["section"][sSkSection]["text"]
      exit skWhatIsShown
   end if
   put skFind(sSkWords) into tFound
   put the number of lines of tFound into tCount
   put 0 into tShown
   repeat for each line tRow in tFound
      add 1 to tShown
      if tShown > kMostFound then
         exit repeat
      end if
      put sSk["row"][tRow]["section"] into tSection
      if tSection is not tLast then
         add 1 to tNumber
         put tSection into sSkCards[tNumber]["key"]
         put sSk["section"][tSection]["label"] into sSkCards[tNumber]["title"]
         put tSection into tLast
         put tRow into sSkCards[tNumber]["rows"]
      else
         put return & tRow after sSkCards[tNumber]["rows"]
      end if
   end repeat
   set the text of field "sk_title" of me to "Search"
   if tCount is 0 then
      skSayAbout "Nothing has " & skQuoted(sSkWords) & " in it"
   else if tCount is 1 then
      skSayAbout "1 setting with " & skQuoted(sSkWords)
   else if tCount > kMostFound then
      skSayAbout "The first " & kMostFound & " of " & tCount & " settings with " & skQuoted(sSkWords)
   else
      skSayAbout tCount & " settings with " & skQuoted(sSkWords)
   end if
end skWhatIsShown

-- The line under the page's title, as much of it as there is room for
private command skSayAbout pWords
   local tObj
   if pWords is not empty then
      put pWords into sSkAbout
   end if
   put the long id of field "sk_about" of me into tObj
   if the width of tObj > 100 then
      set the text of tObj to tkFit(sSkAbout, the width of tObj - 4, tObj)
   else
      set the text of tObj to sSkAbout
   end if
end skSayAbout

private function skQuoted pText
   return numToCodepoint(8220) & pText & numToCodepoint(8221)
end skQuoted

-- Makes the page what it has to be now. With pStay it stays scrolled as it
-- is: it is the same page, with other rows.
private command skShow pStay
   local tNew, tNumber, tRow, tSection, tLocked
   lock screen
   put the lockMessages into tLocked
   lock messages
   skWhatIsShown
   repeat with tNumber = 1 to the number of elements of sSkCards
      if sSkCards[tNumber]["rows"] is not empty then
         put sSkCards[tNumber]["rows"] & return after tNew
      end if
   end repeat
   delete the last char of tNew
   if pStay is not true then
      set the vScroll of group "sk_page" of me to 0
   end if
   repeat for each line tRow in sSkRows
      if tRow is not among the lines of tNew then
         skShowRow tRow, false
      end if
   end repeat
   put tNew into sSkRows
   repeat for each line tRow in sSkRows
      if sSkMade[tRow]["made"] is not true then
         skMakeRow tRow
      end if
      skNameRow tRow
      if pStay is true then
         skExplain tRow
      end if
      skShowRow tRow, true
   end repeat
   repeat for each line tSection in sSk["sections"]
      tkMark "nav_" & tSection, sSkWords is empty and tSection is sSkSection
   end repeat
   if sSkWords is not empty then
      -- (the Tab key's way to the sections)
      set the traversalOn of button ("nav_" & sSkSection) of me to true
   end if
   if sSk["many"] is true then
      skShowNav
   end if
   set the lockMessages to tLocked
   skRefreshRows
   put false into sSkAgain
   if the width of group "sk_page" of me > 100 then
      skPlacePage
   end if
   skMarkWords
   unlock screen
end skShow

-- The sections that a sidebar that scrolls has to show: all of them, or those
-- that a search found something in. The one in front comes into view.
private command skShowNav
   local tSection, tShown, tRow, tHas
   if sSkWords is empty then
      put sSk["sections"] into tShown
   else
      repeat for each line tRow in skFind(sSkWords)
         put sSk["row"][tRow]["section"] into tSection
         if tHas[tSection] is not true then
            put true into tHas[tSection]
            put tSection & return after tShown
         end if
      end repeat
      delete the last char of tShown
   end if
   if tShown is not sSkNav then
      repeat for each line tSection in sSk["sections"]
         tkShow "nav_" & tSection, tSection is among the lines of tShown
      end repeat
      put tShown into sSkNav
      if the height of group "sk_nav" of me > 30 then
         set the vScroll of group "sk_nav" of me to 0
         skPlaceNav
      end if
   end if
   if sSkWords is empty then
      skNavReveal
   end if
end skShowNav

-- Lays that sidebar out: the sections it shows below each other
private command skPlaceNav
   local tObj, tScroll, tSection, tTop
   put the long id of group "sk_nav" of me into tObj
   put the vScroll of tObj into tScroll
   set the vScroll of tObj to 0
   put kNavTop into tTop
   repeat for each line tSection in sSkNav
      tkPlace "nav_" & tSection, 10, tTop, kSideWidth - 20, kNavStep - 2
      add kNavStep to tTop
   end repeat
   set the rect of graphic "sk_navground" of me to 0, kNavTop - 2, 10, max(tTop, kNavTop + 2)
   set the vScroll of tObj to min(tScroll, max(0, the formattedHeight of tObj - the height of tObj))
   lkScrollSync "sk_nav_thumb"
end skPlaceNav

private command skNavReveal
   local tSection, tTop
   put kNavTop into tTop
   repeat for each line tSection in sSkNav
      if tSection is sSkSection then
         tkReveal "sk_nav", tTop - 2, tTop + kNavStep
         exit repeat
      end if
      add kNavStep to tTop
   end repeat
end skNavReveal

-- Lays the page out: its cards below each other, and each card's rows
private command skPlacePage
   local tLeft, tWidth, tTop, tNumber, tCount, tRow, tCardTop, tScroll, tObj, tFirst, tGroup, tHigh, tLocked
   put the long id of group "sk_page" of me into tGroup
   put the lockMessages into tLocked
   lock messages
   put the vScroll of tGroup into tScroll
   set the vScroll of tGroup to 0
   put kSideWidth + kPageSide into tLeft
   put min(kPageWidest, the width of me - kSideWidth - 2 * kPageSide) into tWidth
   put kPageTop + 4 into tTop
   put the number of elements of sSkCards into tCount
   repeat with tNumber = 1 to sSkMost
      if tNumber > tCount then
         if the visible of graphic ("sk_panel" & tNumber) of me or the visible of field ("sk_card" & tNumber) of me then
            hide graphic ("sk_panel" & tNumber) of me
            hide field ("sk_card" & tNumber) of me
            hide field ("sk_cardtext" & tNumber) of me
         end if
         next repeat
      end if
      put tTop into sSkCards[tNumber]["top"]
      -- (its name, and a word about it)
      put the long id of field ("sk_card" & tNumber) of me into tObj
      if sSkCards[tNumber]["title"] is not empty then
         set the text of tObj to sSkCards[tNumber]["title"]
         set the rect of tObj to tLeft + 2, tTop - 4, tLeft + tWidth, tTop + 18
         show tObj
         add 22 to tTop
      else
         hide tObj
      end if
      put the long id of field ("sk_cardtext" & tNumber) of me into tObj
      if sSkCards[tNumber]["text"] is not empty then
         set the text of tObj to sSkCards[tNumber]["text"]
         put skHigh(tObj, tWidth - 4) into tHigh
         set the rect of tObj to tLeft + 2, tTop - 4, tLeft + tWidth - 2, tTop - 4 + tHigh
         show tObj
         add tHigh + 6 to tTop
      else
         hide tObj
      end if
      put tTop into tCardTop
      put true into tFirst
      repeat for each line tRow in sSkCards[tNumber]["rows"]
         skPlaceRow tRow, tLeft, tTop, tWidth, tFirst
         put sSkMade[tRow]["bottom"] into tTop
         put false into tFirst
      end repeat
      put the long id of graphic ("sk_panel" & tNumber) of me into tObj
      if sSkCards[tNumber]["rows"] is empty then
         hide tObj
      else
         set the rect of tObj to tLeft, tCardTop, tLeft + tWidth, tTop
         show tObj
      end if
      add kGap to tTop
   end repeat
   put the long id of field "sk_nothing" of me into tObj
   if tCount is 0 then
      set the text of tObj to "Try another word for it, or fewer of them."
      set the rect of tObj to tLeft, tTop + 40, tLeft + tWidth, tTop + 70
      show tObj
      add 100 to tTop
   else
      hide tObj
   end if
   set the rect of graphic "sk_ground" of me to kSideWidth, kPageTop, kSideWidth + 20, max(tTop + 6, kPageTop + 20)
   set the vScroll of tGroup to min(tScroll, max(0, the formattedHeight of tGroup - the height of tGroup))
   set the lockMessages to tLocked
   lkScrollSync "sk_page_thumb"
end skPlacePage

################################################################################
#
# Rows
#

-- Remembers that the control pName is the part pPart of the row pKey
private command skPart pName, pKey, pPart
   put pKey into sSkPart[pName]["row"]
   put pPart into sSkPart[pName]["part"]
   put pName & return after sSkMade[pKey]["controls"]
end skPart

-- Makes a row's controls
private command skMakeRow pKey
   local tRow, tObj, tLine, tItems
   put sSk["row"][pKey] into tRow
   put lkBox(pKey & "_line", lkR(0, 0, 30, 1), lkColor("line"), 0, "sk_page") into tObj
   tkLabel pKey & "_l", tRow["label"], 13, "ink", "sk_page", false, true
   if tRow["help"] is not empty then
      tkLabel pKey & "_h", tRow["help"], 12, "muted", "sk_page", false, true
   end if
   switch tRow["kind"]
      case "switch"
         tkCheck pKey, empty, false, "sk_page", "switch"
         skPart pKey, pKey, "switch"
         put skWidest(pKey) into sSkMade[pKey]["wide"]
         break
      case "color"
         tkButton pKey & "_swatch", empty, empty, "swatch", "sk_page", "Choose a color"
         skPart pKey & "_swatch", pKey, "swatch"
      case "menu"
         repeat for each line tLine in tRow["items"]
            put char (offset("|", tLine) + 1) to -1 of tLine & return after tItems
         end repeat
         if tRow["kind"] is "color" or tRow["ask"] is not empty then
            put "Other" & numToCodepoint(8230) & return after tItems
         end if
         delete the last char of tItems
         tkMenu pKey, tItems, empty, "sk_page"
         skPart pKey, pKey, "menu"
         put tItems into sSkMade[pKey]["items"]
         break
      case "size"
         tkInput pKey & "_2", empty, empty, "sk_page"
         skPart pKey & "_2", pKey, "height"
         -- (what stands between the two: a times sign, or the row's own)
         if tRow["sign"] is empty then
            put numToCodepoint(215) into tRow["sign"]
         end if
         tkLabel pKey & "_x", tRow["sign"], 13, "muted", "sk_page"
         skPart pKey & "_x", pKey, empty
      case "number"
         tkInput pKey, empty, empty, "sk_page"
         skPart pKey, pKey, "value"
         if tRow["unit"] is not empty then
            tkLabel pKey & "_u", tRow["unit"], 12, "muted", "sk_page"
            skPart pKey & "_u", pKey, empty
         end if
         break
      case "path"
         tkButton pKey & "_choose", "Choose" & numToCodepoint(8230), "folder-open", "ghost", "sk_page"
         skPart pKey & "_choose", pKey, "choose"
      case "text"
         tkInput pKey, tRow["hint"], empty, "sk_page"
         skPart pKey, pKey, "value"
         if tRow["kind"] is "path" and tRow["ask"] is not "own" then
            tkTakesFiles pKey
         end if
         break
      case "button"
         tkButton pKey, tRow["button"], tRow["icon"], "ghost", "sk_page"
         skPart pKey, pKey, "button"
         break
      case "list"
         skMakeList pKey
         break
      case "words"
         tkLabel pKey, empty, 13, "text", "sk_page", false, true
         skPart pKey, pKey, empty
         break
      case "own"
         get lkGroup(pKey & "_own", lkR(0, 0, 30, 30), "sk_page")
         break
   end switch
   -- (a screen reader says the setting's name for its control)
   if tRow["kind"] is "switch" then
      set the label of button pKey of me to tRow["label"]
   end if
   if tRow["help"] is not empty and there is a button pKey of me then
      set the toolTip of button pKey of me to empty
   end if
   put true into sSkMade[pKey]["made"]
end skMakeRow

-- A list, what it says while it is empty, and the buttons below it
private command skMakeList pKey
   local tRow, tLine, tObj
   put sSk["row"][pKey] into tRow
   tkList pKey, "sk_page", empty, tRow["many"] is true, tRow["note"] is a number
   skPart pKey, pKey, "list"
   tkLabel pKey & "_none", tRow["hint"], 12, "muted", "sk_page", false, true
   set the textAlign of field (pKey & "_none") of me to "center"
   skPart pKey & "_none", pKey, empty
   if tRow["drop"] is true then
      tkTakesFiles pKey
      tkTakesFiles pKey & "_none", true, pKey
   end if
   set the itemDelimiter to "|"
   repeat for each line tLine in tRow["buttons"]
      tkButton item 1 of tLine, item 2 of tLine, item 3 of tLine, "ghost", "sk_page"
      skPart item 1 of tLine, pKey, "press"
   end repeat
end skMakeList

-- A row's name. In what a search finds, the card it comes from stands behind
-- it: rows of different cards can have the same name.
private command skNameRow pKey
   local tObj, tName, tCard, tText
   put the long id of field (pKey & "_l") of me into tObj
   put sSk["row"][pKey]["label"] into tName
   put tName into tText
   put sSk["card"][sSk["row"][pKey]["card"]]["title"] into tCard
   if sSkWords is not empty and tCard is not empty and tCard is not tName then
      put "  " & numToCodepoint(183) & "  " & tCard after tText
   end if
   if the text of tObj is tText then
      exit skNameRow
   end if
   set the text of tObj to tText
   if the number of chars of tText > the number of chars of tName then
      set the textColor of char (the number of chars of tName + 1) to -1 of tObj to lkColor("muted")
   end if
end skNameRow

private command skShowRow pKey, pShown
   local tName
   set the visible of graphic (pKey & "_line") of me to pShown
   tkShow pKey & "_l", pShown
   if there is a field (pKey & "_h") of me then
      tkShow pKey & "_h", pShown and the text of field (pKey & "_h") of me is not empty
   end if
   repeat for each line tName in sSkMade[pKey]["controls"]
      tkShow tName, pShown
   end repeat
   if sSkMade[pKey]["back"] is true and pShown is not true then
      tkShow pKey & "_back", false
   end if
   if sSk["row"][pKey]["kind"] is "own" then
      set the visible of group (pKey & "_own") of me to pShown
   else if sSk["row"][pKey]["kind"] is "list" then
      tkShow pKey & "_none", pShown and sSkMade[pKey]["value"] is empty
   end if
end skShowRow

-- The width of what is at the right of a row: 0 when it is below the words
private function skWidest pKey
   local tWidth, tLine
   switch sSk["row"][pKey]["kind"]
      case "switch"
         return 38
      case "menu"
         put 0 into tWidth
         repeat for each line tLine in sSkMade[pKey]["items"]
            put max(tWidth, item 1 of measureText(tLine, the long id of button pKey of me, "size")) into tWidth
         end repeat
         return max(110, min(250, ceiling(tWidth) + 44))
      case "color"
         return 190
      case "number"
         if sSk["row"][pKey]["unit"] is not empty then
            return 74 + 6 + the formattedWidth of field (pKey & "_u") of me
         end if
         return 74
      case "size"
         return 64 + 16 + 64
      case "text"
         if sSk["row"][pKey]["wide"] is true then
            return 0
         end if
         return 220
      case "button"
         return tkWidth(pKey)
      case "words"
         -- (words with more than half the row's width go below its name)
         if sSk["row"][pKey]["beside"] is true and the text of field pKey of me is not empty then
            put measureText(the text of field pKey of me, the long id of field pKey of me, "size") into tWidth
            put ceiling(item 1 of tWidth) + 4 into tWidth
            if tWidth <= 300 then
               return tWidth
            end if
         end if
   end switch
   return 0
end skWidest

-- How high the lines of a field are in a width. The field gets the width.
private function skHigh pField, pWidth
   set the width of pField to pWidth
   return the formattedHeight of pField + kInset
end skHigh

-- Puts a row in its place. Its top and bottom are kept, for skReveal.
private command skPlaceRow pKey, pLeft, pTop, pWidth, pFirst
   local tControl, tText, tHigh, tHelp, tY, tRight, tObj, tMiddle, tX, tKind, tDeep, tLine, tWide
   put sSk["row"][pKey]["kind"] into tKind
   if sSkMade[pKey]["wide"] is empty then
      put skWidest(pKey) into sSkMade[pKey]["wide"]
   end if
   put sSkMade[pKey]["wide"] into tControl
   put pLeft + pWidth - kRowSide into tRight
   put pWidth - 2 * kRowSide into tText
   if tControl > 0 then
      subtract tControl + 20 from tText
   end if
   if tKind is not among the items of "button,words,own,list" then
      subtract kBack from tText
   end if
   -- the words: how high they are, and where they begin
   put the long id of field (pKey & "_l") of me into tObj
   put skHigh(tObj, tText) into tHigh
   put 0 into tHelp
   if there is a field (pKey & "_h") of me and the text of field (pKey & "_h") of me is not empty then
      put skHigh(the long id of field (pKey & "_h") of me, tText) into tHelp
   end if
   put pTop + kRowAbove into tY
   if tControl > 0 and tHigh + tHelp + 2 * kRowAbove < kRowLeast then
      put pTop + (kRowLeast - tHigh - tHelp) div 2 + 1 into tY
   end if
   set the rect of tObj to pLeft + kRowSide, tY, pLeft + kRowSide + tText, tY + tHigh
   add tHigh to tY
   if tHelp > 0 then
      set the rect of field (pKey & "_h") of me to pLeft + kRowSide, tY + 1, pLeft + kRowSide + tText, tY + 1 + tHelp
      add tHelp + 1 to tY
   end if
   add kRowAbove to tY
   if tControl > 0 then
      put max(tY, pTop + kRowLeast) into tY
   end if
   put pTop + (tY - pTop) div 2 into tMiddle
   -- what it is changed with
   switch tKind
      case "switch"
         tkPlace pKey, tRight - 36, tMiddle - 11, 38, 22
         break
      case "menu"
         tkPlace pKey, tRight - tControl, tMiddle - 15, tControl, 30
         break
      case "color"
         tkPlace pKey & "_swatch", tRight - tControl, tMiddle - 15, 34, 30
         tkPlace pKey, tRight - tControl + 42, tMiddle - 15, tControl - 42, 30
         break
      case "number"
         tkPlace pKey, tRight - tControl, tMiddle - 15, 74, 30
         if sSk["row"][pKey]["unit"] is not empty then
            tkPlaceBeside pKey & "_u", tRight - tControl + 81, tMiddle, tControl - 78
         end if
         break
      case "size"
         tkPlace pKey, tRight - tControl, tMiddle - 15, 64, 30
         tkPlaceBeside pKey & "_x", tRight - tControl + 68, tMiddle, 12
         tkPlace pKey & "_2", tRight - 64, tMiddle - 15, 64, 30
         break
      case "button"
         tkPlace pKey, tRight - tControl, tMiddle - 15, tControl, 30
         break
      case "text"
         if tControl > 0 then
            tkPlace pKey, tRight - tControl, tMiddle - 15, tControl, 30
         else
            tkPlace pKey, pLeft + kRowSide, tY - 4, pWidth - 2 * kRowSide, 30
            add 38 to tY
         end if
         break
      case "path"
         put tkWidth(pKey & "_choose") into tX
         tkPlace pKey, pLeft + kRowSide, tY - 4, pWidth - 2 * kRowSide - tX - 8, 30
         tkPlace pKey & "_choose", tRight - tX, tY - 4, tX, 30
         add 38 to tY
         break
      case "words"
         put the long id of field pKey of me into tObj
         if the text of tObj is empty then
            break
         end if
         if tControl > 0 then
            put skHigh(tObj, tControl + 4) into tHigh
            set the textAlign of tObj to "right"
            set the rect of tObj to tRight - tControl - 4, tMiddle - tHigh div 2 + 1, tRight, tMiddle - tHigh div 2 + 1 + tHigh
            break
         end if
         put skHigh(tObj, tText) into tHigh
         set the rect of tObj to pLeft + kRowSide, tY - 6, pLeft + kRowSide + tText, tY - 6 + tHigh
         add tHigh + 3 to tY
         break
      case "own"
         dispatch function "skHeight" to me with pKey, tText
         put the result into tDeep
         if tDeep is not a number then
            put 0 into tDeep
         end if
         put the long id of group (pKey & "_own") of me into tObj
         set the rect of tObj to pLeft + kRowSide, tY - 4, pLeft + kRowSide + tText, tY - 4 + tDeep
         dispatch "skDraw" to me with pKey, tObj, the rect of tObj
         add tDeep + 8 to tY
         break
      case "list"
         put skListHeight(pKey) into tDeep
         tkPlace pKey, pLeft + kRowSide, tY - 4, tText, tDeep
         skDrawList pKey
         put the long id of field (pKey & "_none") of me into tObj
         put skHigh(tObj, tText - 24) into tHigh
         set the rect of tObj to pLeft + kRowSide + 12, tY - 6 + (tDeep - tHigh) div 2, \
               pLeft + kRowSide + tText - 12, tY - 6 + (tDeep - tHigh) div 2 + tHigh
         add tDeep + 6 to tY
         -- (the buttons for what is chosen are at the right)
         put pLeft + kRowSide into tX
         put tRight into tWide
         set the itemDelimiter to "|"
         repeat for each line tLine in sSk["row"][pKey]["buttons"]
            put tkWidth(item 1 of tLine) into tHigh
            if item 4 of tLine is "chosen" then
               subtract tHigh from tWide
               tkPlace item 1 of tLine, tWide, tY, tHigh, 30
               subtract 8 from tWide
            else
               tkPlace item 1 of tLine, tX, tY, tHigh, 30
               add tHigh + 8 to tX
            end if
         end repeat
         set the itemDelimiter to comma
         if sSk["row"][pKey]["buttons"] is not empty then
            add 42 to tY
         end if
         break
   end switch
   put pTop into sSkMade[pKey]["top"]
   put tY into sSkMade[pKey]["bottom"]
   -- (where the button that puts it back is, when it has one)
   if tControl > 0 then
      put tRight - tControl - kBack - 2 & comma & tMiddle - 12 into sSkMade[pKey]["backAt"]
   else
      put tRight - 24 & comma & pTop + 8 into sSkMade[pKey]["backAt"]
   end if
   if sSkMade[pKey]["back"] is true then
      tkPlace pKey & "_back", item 1 of sSkMade[pKey]["backAt"], item 2 of sSkMade[pKey]["backAt"], 24, 24
   end if
   put the long id of graphic (pKey & "_line") of me into tObj
   set the rect of tObj to pLeft + kRowSide, pTop, pLeft + pWidth, pTop + 1
   set the visible of tObj to not pFirst
end skPlaceRow

################################################################################
#
# What the settings are
#

-- Shows what the settings are now: of the rows on the page, or of pKeys
command skRefresh pKeys
   lock screen
   skRefreshRows pKeys
   if sSkAgain is true then
      put false into sSkAgain
      skPlacePage
   end if
   if sSkNavNew is true and sSk["many"] is true then
      put false into sSkNavNew
      skNavReveal
   end if
   unlock screen
end skRefresh

private command skRefreshRows pKeys
   local tKey, tValue, tOn
   if pKeys is empty then
      put sSkRows into pKeys
   end if
   lock screen
   repeat for each line tKey in pKeys
      if sSkMade[tKey]["made"] is not true then
         next repeat
      end if
      put skValue(tKey) into tValue
      if tKey is not sSkTyped then
         skPut tKey, tValue
      end if
      put skCanBe(tKey) into tOn
      skEnableRow tKey, tOn
      if sSk["row"][tKey]["kind"] is "list" then
         skListButtons tKey, tOn
      end if
      skShowBack tKey, tValue, tOn
   end repeat
   skShowSectionBack
   skTicks
   unlock screen
end skRefreshRows

-- The check marks of the sections in the sidebar
private command skTicks
   local tSection
   repeat for each line tSection in sSk["sections"]
      if sSk["section"][tSection]["mark"] is not empty then
         tkTick "nav_" & tSection, skValue(sSk["section"][tSection]["mark"]) is true
      end if
   end repeat
end skTicks

-- What a setting was to begin with. rHas says whether the window knows.
private function skFirst pKey, @rHas
   local tFirst
   put false into rHas
   if sSk["row"][pKey]["kind"] is among the items of "button,words,list" or sSk["row"][pKey]["free"] is true then
      return empty
   end if
   dispatch function "skDefault" to me with pKey
   if it is "unhandled" then
      return empty
   end if
   put the result into tFirst
   if tFirst is empty and sSk["row"][pKey]["kind"] is "own" then
      return empty
   end if
   put true into rHas
   return tFirst
end skFirst

-- The small button that puts a setting back: it is there when the setting
-- is not what it was to begin with
private command skShowBack pKey, pValue, pOn
   local tFirst, tHas, tChanged
   put skFirst(pKey, tHas) into tFirst
   put tHas and ("x" & tFirst) is not ("x" & pValue) into tChanged
   put tChanged into sSkMade[pKey]["changed"]
   if tChanged and pOn and sSkMade[pKey]["back"] is not true then
      tkButton pKey & "_back", empty, "rotate-ccw", "plain", "sk_page", "Back to" && skSaid(pKey, tFirst)
      skPart pKey & "_back", pKey, "back"
      -- (skPart names it among the row's controls, which are always seen)
      delete line -1 of sSkMade[pKey]["controls"]
      put true into sSkMade[pKey]["back"]
      if sSkMade[pKey]["backAt"] is not empty then
         -- (the page may be scrolled, and its place was taken when it was not)
         tkPlace pKey & "_back", item 1 of sSkMade[pKey]["backAt"], \
               item 2 of sSkMade[pKey]["backAt"] - the vScroll of group "sk_page" of me, 24, 24
      end if
   end if
   if sSkMade[pKey]["back"] is true then
      tkShow pKey & "_back", tChanged and pOn and pKey is among the lines of sSkRows
   end if
end skShowBack

-- And the section's, when one of its settings is
private command skShowSectionBack
   local tKey, tAny
   put false into tAny
   if sSkWords is empty then
      repeat for each line tKey in sSkRows
         if sSkMade[tKey]["changed"] is true then
            put true into tAny
            exit repeat
         end if
      end repeat
   end if
   tkShow "sk_back", tAny
end skShowSectionBack

-- A value in the words its row has for it
private function skSaid pKey, pValue
   switch sSk["row"][pKey]["kind"]
      case "switch"
         if pValue is true then
            return "On"
         end if
         return "Off"
      case "menu"
         return skWordsOf(pKey, pValue)
      case "color"
         return skColourWords(pKey, pValue)
      case "size"
         return item 1 of pValue && numToCodepoint(215) && item 2 of pValue
      case "number"
         return word 1 to -1 of (pValue && sSk["row"][pKey]["unit"])
   end switch
   if pValue is empty then
      if sSk["row"][pKey]["none"] is not empty then
         return sSk["row"][pKey]["none"]
      end if
      return "nothing"
   end if
   return pValue
end skSaid

-- A setting's value, as the window says it
private function skValue pKey
   local tValue
   dispatch function "skGet" to me with pKey
   put the result into tValue
   return tValue
end skValue

-- Whether a setting can be changed now: what it needs is on
private function skCanBe pKey
   local tNeeds
   put sSk["row"][pKey]["needs"] into tNeeds
   if tNeeds is empty then
      return true
   end if
   if word 1 of tNeeds is "not" then
      return skValue(word 2 of tNeeds) is not true
   end if
   return skValue(tNeeds) is true
end skCanBe

private command skEnableRow pKey, pOn
   local tName, tInk
   if sSkMade[pKey]["on"] is pOn then
      exit skEnableRow
   end if
   put pOn into sSkMade[pKey]["on"]
   repeat for each line tName in sSkMade[pKey]["controls"]
      tkEnable tName, pOn
   end repeat
   if pOn then
      put lkColor("ink") into tInk
   else
      put lkColor("muted") into tInk
   end if
   set the textColor of field (pKey & "_l") of me to tInk
end skEnableRow

-- Puts a value into a row's controls. The window is not told.
private command skPut pKey, pValue
   local tWords, tLine, tObj
   switch sSk["row"][pKey]["kind"]
      case "switch"
         if the hilite of button pKey of me is not (pValue is true) then
            tkSetCheck pKey, pValue is true
         end if
         break
      case "color"
         -- (nothing chosen has no colour to show)
         tkShow pKey & "_swatch", pValue is a color
         tkSetSwatch pKey & "_swatch", pValue
         put skColourWords(pKey, pValue) into tWords
         if tWords is not among the lines of sSkMade[pKey]["items"] then
            -- (a colour of the user's own: its numbers are the last line but one)
            put line 1 to -2 of skFirstItems(pKey) & return & tWords & return & line -1 of skFirstItems(pKey) into tLine
            tkSetItems pKey, tLine, tWords
            put tLine into sSkMade[pKey]["items"]
         else if tkChosen(pKey) is not tWords then
            tkSetItems pKey, sSkMade[pKey]["items"], tWords
         end if
         break
      case "menu"
         put skWordsOf(pKey, pValue) into tWords
         if tkChosen(pKey) is not tWords then
            if tWords is among the lines of sSkMade[pKey]["items"] then
               tkSetItems pKey, sSkMade[pKey]["items"], tWords
            else if sSk["row"][pKey]["ask"] is not empty then
               put tWords & return before line -1 of sSkMade[pKey]["items"]
               tkSetItems pKey, sSkMade[pKey]["items"], tWords
            else
               -- (a value that is not one of them is shown as it is)
               put sSkMade[pKey]["items"] & return & tWords into sSkMade[pKey]["items"]
               tkSetItems pKey, sSkMade[pKey]["items"], tWords
            end if
         end if
         break
      case "size"
         if ("x" & the text of field (pKey & "_2") of me) is not ("x" & item 2 of pValue) then
            tkSetText pKey & "_2", item 2 of pValue
         end if
         put item 1 of pValue into pValue
      case "number"
      case "text"
      case "path"
         -- (007 is not written like 7)
         if ("x" & the text of field pKey of me) is not ("x" & pValue) then
            tkSetText pKey, pValue
         end if
         break
      case "words"
         put tkBreakable(pValue) into tWords
         if ("x" & the text of field pKey of me) is not ("x" & tWords) then
            set the text of field pKey of me to tWords
            put empty into sSkMade[pKey]["wide"]
            put true into sSkAgain
         end if
         break
      case "own"
         dispatch "skRefreshOwn" to me with pKey, the long id of group (pKey & "_own") of me
         break
      case "list"
         skPutList pKey, pValue
         break
   end switch
end skPut

-- Other lines for a list. Those that were chosen and are still there stay so.
private command skPutList pKey, pValue
   local tWas, tLine, tChosen, tHigh
   put sSkMade[pKey]["value"] into tWas
   if ("x" & tWas) is ("x" & pValue) then
      exit skPutList
   end if
   set the wholeMatches to true
   set the caseSensitive to true
   repeat for each item tLine in tkChosenLines(pKey)
      get lineOffset(line tLine of tWas, pValue)
      if it > 0 then
         put it & comma after tChosen
      end if
   end repeat
   set the caseSensitive to false
   delete the last char of tChosen
   put the height of graphic (pKey & "_bg") of me into tHigh
   put pValue into sSkMade[pKey]["value"]
   skDrawList pKey
   tkChoose pKey, tChosen
   tkShow pKey & "_none", pValue is empty and pKey is among the lines of sSkRows
   if skListHeight(pKey) is not tHigh then
      put true into sSkAgain
   end if
end skPutList

private function skListHeight pKey
   local tLeast, tMost
   put sSk["row"][pKey]["least"] into tLeast
   if tLeast is not a number then
      put kListLeast into tLeast
   end if
   put sSk["row"][pKey]["most"] into tMost
   if tMost is not a number then
      put kListMost into tMost
   end if
   return tkListHeight(pKey, tLeast, tMost)
end skListHeight

-- Writes the lines of a list, each as far as there is room for it. What is
-- cut is its beginning: of a path the end says more. The notes are in a
-- column at the right.
private command skDrawList pKey
   local tObj, tNote, tRoom, tLine, tText, tNumber, tInks, tChosen, tScroll, tFirst
   put the long id of field pKey of me into tObj
   if sSkMade[pKey]["drawn"] is ("x" & the width of tObj & return & sSkMade[pKey]["value"]) then
      exit skDrawList
   end if
   put "x" & the width of tObj & return & sSkMade[pKey]["value"] into sSkMade[pKey]["drawn"]
   put the width of tObj - the leftMargin of tObj - 14 into tRoom
   put sSk["row"][pKey]["note"] into tNote
   if tNote is a number then
      subtract tNote from tRoom
      if tRoom > 20 then
         set the tabStops of tObj to trunc(tRoom)
      end if
      subtract 12 from tRoom
   end if
   put 0 into tNumber
   set the itemDelimiter to tab
   repeat for each line tLine in sSkMade[pKey]["value"]
      add 1 to tNumber
      put item 1 of tLine into tFirst
      if tRoom > 40 then
         put tkFitEnd(tFirst, tRoom, tObj) into tFirst
      end if
      if item 2 of tLine is not empty then
         put tab & item 2 of tLine after tFirst
         put item 3 of tLine into tInks[tNumber]
      end if
      put tFirst & return after tText
   end repeat
   delete the last char of tText
   put tkChosenLines(pKey) into tChosen
   put the vScroll of tObj into tScroll
   tkSetText pKey, tText
   repeat for each key tNumber in tInks
      if tInks[tNumber] is empty then
         put "muted" into tInks[tNumber]
      end if
      set the textColor of item 2 of line tNumber of tObj to lkAccentInk(lkColor(tInks[tNumber]))
   end repeat
   tkChoose pKey, tChosen
   set the vScroll of tObj to tScroll
end skDrawList

-- The buttons below a list: those for the lines that are chosen are off while
-- none is, and the window can have one that is off now
private command skListButtons pKey, pOn
   local tLine, tName, tOn
   repeat for each line tLine in sSk["row"][pKey]["buttons"]
      set the itemDelimiter to "|"
      put item 1 of tLine into tName
      put pOn and (item 4 of tLine is not "chosen" or tkChosenLines(pKey) is not empty) into tOn
      set the itemDelimiter to comma
      tkEnable tName, tOn and skValue(tName) is not false
   end repeat
end skListButtons

-- The numbers of the lines that are chosen in a list, by commas
function skChosen pKey
   return tkChosenLines(pKey)
end skChosen

-- Chooses lines of a list, as a click does
command skChoose pKey, pLines
   if sSkMade[pKey]["made"] is not true then
      exit skChoose
   end if
   -- (it may have lines that are not written yet)
   skRefresh pKey
   tkChoose pKey, pLines
   dispatch "skPicked" to me with pKey, tkChosenLines(pKey)
   skRefresh
end skChoose

-- The words of a menu for a value, and the value of its words
private function skWordsOf pKey, pValue
   local tLine, tAt
   repeat for each line tLine in sSk["row"][pKey]["items"]
      put offset("|", tLine) into tAt
      if ("x" & char 1 to (tAt - 1) of tLine) is ("x" & pValue) then
         return char (tAt + 1) to -1 of tLine
      end if
   end repeat
   if pValue is empty then
      return char (offset("|", line 1 of sSk["row"][pKey]["items"]) + 1) to -1 of line 1 of sSk["row"][pKey]["items"]
   end if
   return pValue
end skWordsOf

private function skValueOf pKey, pWords
   local tLine, tAt
   repeat for each line tLine in sSk["row"][pKey]["items"]
      put offset("|", tLine) into tAt
      if ("x" & char (tAt + 1) to -1 of tLine) is ("x" & pWords) then
         return char 1 to (tAt - 1) of tLine
      end if
   end repeat
   return pWords
end skValueOf

-- The menu of a colour as it was made
private function skFirstItems pKey
   local tLine, tItems
   repeat for each line tLine in sSk["row"][pKey]["items"]
      put char (offset("|", tLine) + 1) to -1 of tLine & return after tItems
   end repeat
   return tItems & "Other" & numToCodepoint(8230)
end skFirstItems

private function skColourWords pKey, pValue
   local tWords
   put skWordsOf(pKey, pValue) into tWords
   if tWords is pValue and the number of items of pValue is 3 then
      replace comma with ", " in tWords
      replace "  " with space in tWords
   end if
   return tWords
end skColourWords

################################################################################
#
# What the user does
#

on tkAction pName, pValue, pNumber
   local tKey, tWords
   if pName is "sk_search" then
      skSearch pValue
      exit tkAction
   end if
   if pName begins with "nav_" then
      skGo char 5 to -1 of pName
      exit tkAction
   end if
   if pName is among the lines of sSk["foot"] then
      skKeep
      dispatch "skDo" to me with pName
      exit tkAction
   end if
   if pName is "sk_back" then
      skKeep
      skAskSectionBack
      exit tkAction
   end if
   put sSkPart[pName]["row"] into tKey
   if tKey is empty then
      -- (a control of the window's own)
      dispatch "skAction" to me with pName, pValue, pNumber
      exit tkAction
   end if
   if sSkPart[pName]["part"] is among the items of "value,height" then
      if tKey is not sSkTyped then
         skKeep tKey
      end if
      exit tkAction
   end if
   if tKey is not sSkTyped then
      skKeep
   end if
   switch sSkPart[pName]["part"]
      case "switch"
         skChange tKey, pValue
         break
      case "menu"
         if sSk["row"][tKey]["kind"] is "menu" and sSk["row"][tKey]["ask"] is not empty and pValue is "Other" & numToCodepoint(8230) then
            skAskPath tKey
            break
         end if
         if sSk["row"][tKey]["kind"] is "color" then
            if pValue is "Other" & numToCodepoint(8230) then
               skAskColour tKey
            else
               put skValueOf(tKey, pValue) into tWords
               if tWords is pValue then
                  -- (the user's own, as its numbers)
                  replace space with empty in tWords
               end if
               skChange tKey, tWords
            end if
         else
            skChange tKey, skValueOf(tKey, pValue)
         end if
         break
      case "swatch"
         skAskColour tKey
         break
      case "choose"
         skAskPath tKey
         break
      case "button"
         dispatch "skDo" to me with tKey
         skRefresh
         break
      case "press"
         dispatch "skDo" to me with pName
         skRefresh
         break
      case "list"
         if pValue is "open" then
            dispatch "skOpen" to me with tKey, pNumber
         else
            dispatch "skPicked" to me with tKey, tkChosenLines(tKey)
         end if
         skRefresh
         break
      case "back"
         skPutBack tKey
         break
   end switch
end tkAction

-- Files were dropped on a list, or on the field of a path
on tkDropped pName, pFiles
   local tKey, tFile, tWrong
   put sSkPart[pName]["row"] into tKey
   if tKey is empty then
      pass tkDropped
   end if
   skKeep
   if sSk["row"][tKey]["kind"] is "list" then
      dispatch "skDropped" to me with tKey, pFiles
      skRefresh
      exit tkDropped
   end if
   -- (a path is one of them)
   put line 1 of pFiles into tFile
   if sSk["row"][tKey]["ask"] is "folder" then
      if there is no folder tFile then
         put "That takes a folder." into tWrong
      end if
   else if there is a folder tFile then
      put "That takes a file." into tWrong
   else if not skIsOfTypes(tFile, skTypes(tKey)) then
      put "That takes a file whose name ends in " & skEitherOf(skTypes(tKey)) & "." into tWrong
   end if
   if tWrong is not empty then
      skSayWrong tKey, tWrong
      exit tkDropped
   end if
   skChange tKey, tFile
end tkDropped

-- The ends of the names of the files that a path can be, by commas, and
-- nothing when it can be any
private function skTypes pKey
   local tLine, tEnds
   set the itemDelimiter to "|"
   repeat for each line tLine in sSk["row"][pKey]["types"]
      if item 2 of tLine is empty or item 2 of tLine is "*" then
         return empty
      end if
      put item 2 of tLine & comma after tEnds
   end repeat
   delete the last char of tEnds
   return tEnds
end skTypes

private function skIsOfTypes pFile, pEnds
   local tEnd
   if pEnds is empty then
      return true
   end if
   repeat for each item tEnd in pEnds
      if pFile ends with ("." & tEnd) then
         return true
      end if
   end repeat
   return false
end skIsOfTypes

-- .png, .jpg or .gif
private function skEitherOf pEnds
   local tEnd, tWords, tNumber
   put 0 into tNumber
   repeat for each item tEnd in pEnds
      add 1 to tNumber
      if tNumber > 1 then
         if tNumber is the number of items of pEnds then
            put " or " after tWords
         else
            put ", " after tWords
         end if
      end if
      put "." & tEnd after tWords
   end repeat
   return tWords
end skEitherOf

-- The Delete key in a list
on deleteKey
   if not skDeleted() then
      pass deleteKey
   end if
end deleteKey

on backspaceKey
   if not skDeleted() then
      pass backspaceKey
   end if
end backspaceKey

private function skDeleted
   local tName, tButton
   put the short name of the target into tName
   if word 1 of the target is not "field" or sSkPart[tName]["part"] is not "list" then
      return false
   end if
   put sSk["row"][sSkPart[tName]["row"]]["delete"] into tButton
   if tButton is not empty and the enabled of button tButton of me then
      dispatch "tkAction" to me with tButton
   end if
   return true
end skDeleted

-- Hands a value to the window, which keeps it or says why not
private command skChange pKey, pValue
   skHand pKey, pValue
   skRefresh
end skChange

private command skHand pKey, pValue
   local tWrong
   dispatch function "skSet" to me with pKey, pValue
   put the result into tWrong
   skSayWrong pKey, tWrong
   if tWrong is empty and sSk["row"][pKey]["restart"] is true then
      skRestart
   end if
end skHand

-- Says at the foot of the page that a restart is needed
command skRestart
   if sSkRestart is not true then
      put true into sSkRestart
      tkLayout
   end if
end skRestart

-- Puts a setting back to what it was to begin with
command skPutBack pKey
   local tFirst, tHas, tFocused, tName
   put skFirst(pKey, tHas) into tFirst
   if tHas then
      if pKey is sSkTyped then
         put empty into sSkTyped
      end if
      put the short name of the focusedObject is (pKey & "_back") into tFocused
      skChange pKey, tFirst
      if tFocused and not tkCanFocus(pKey & "_back") then
         -- (the button is gone, and the keyboard goes on in its row)
         repeat for each line tName in skControls(pKey)
            if tkCanFocus(tName) then
               tkFocus tName
               exit repeat
            end if
         end repeat
      end if
   end if
end skPutBack

-- The settings of the page that are not what they were to begin with
function skChanged
   local tKey, tChanged
   repeat for each line tKey in sSkRows
      if sSkMade[tKey]["changed"] is true then
         put tKey & return after tChanged
      end if
   end repeat
   delete the last char of tChanged
   return tChanged
end skChanged

-- Puts all of them back
command skPutSectionBack
   local tKey, tFirst, tHas
   lock screen
   put empty into sSkTyped
   repeat for each line tKey in skChanged()
      put skFirst(tKey, tHas) into tFirst
      if tHas then
         skHand tKey, tFirst
      end if
   end repeat
   skRefresh
   unlock screen
end skPutSectionBack

-- ...after a question that says which they are
private command skAskSectionBack
   local tSpec, tKey, tNames, tCount
   put the number of lines of skChanged() into tCount
   repeat for each line tKey in skChanged()
      put numToCodepoint(8226) && sSk["row"][tKey]["label"] & return after tNames
   end repeat
   delete the last char of tNames
   if the number of lines of tNames > 10 then
      put line 1 to 9 of tNames & return & "and" && tCount - 9 && "more" into tNames
   end if
   put sSk["title"] into tSpec["title"]
   put "Reset" && sSk["section"][sSkSection]["label"] & "?" into tSpec["heading"]
   put "These go back to what they were in the beginning:" into tSpec["subheading"]
   put tNames into tSpec["text"]
   put "Cancel" & return & "Reset" into tSpec["buttons"]
   put "Cancel" into tSpec["cancel"]
   put "undo-2" into tSpec["icon"]
   if tkAsk(tSpec) is "Reset" then
      skPutSectionBack
   end if
end skAskSectionBack

-- Says something in a row, in the place of its explanation: until it is
-- changed the next time, until its page is left, or until this is called
-- with nothing
command skSay pKey, pWords
   put pWords into sSkSays[pKey]
   skExplainNow pKey
end skSay

-- Other items for a row's menu
command skSetItems pKey, pItems
   local tLine, tItems
   put pItems into sSk["row"][pKey]["items"]
   if sSkMade[pKey]["made"] is not true then
      exit skSetItems
   end if
   repeat for each line tLine in pItems
      put char (offset("|", tLine) + 1) to -1 of tLine & return after tItems
   end repeat
   if sSk["row"][pKey]["kind"] is "color" or sSk["row"][pKey]["ask"] is not empty then
      put "Other" & numToCodepoint(8230) & return after tItems
   end if
   delete the last char of tItems
   put tItems into sSkMade[pKey]["items"]
   put empty into sSkMade[pKey]["wide"]
   tkSetItems pKey, tItems, skWordsOf(pKey, skValue(pKey))
   skPlacePage
end skSetItems

-- Keeps what was typed. pNext is the row that is typed in now, if there is
-- one: what its field shows already is not written over.
command skKeep pNext
   local tKey, tValue, tWrong, tPart, tNumbers
   put sSkTyped into tKey
   put pNext into sSkTyped
   if tKey is empty then
      exit skKeep
   end if
   if sSkMade[tKey]["made"] is not true then
      exit skKeep
   end if
   put word 1 to -1 of the text of field tKey of me into tValue
   if sSk["row"][tKey]["kind"] is "size" then
      put comma & word 1 to -1 of the text of field (tKey & "_2") of me after tValue
   end if
   put skNumberWrong(tKey, tValue) into tWrong
   if tWrong is not empty then
      skSayWrong tKey, tWrong
      skRefresh tKey
      exit skKeep
   end if
   if sSk["row"][tKey]["kind"] is among the items of "number,size" then
      -- (007 is 7)
      repeat for each item tPart in tValue
         put tPart + 0 & comma after tNumbers
      end repeat
      put char 1 to -2 of tNumbers into tValue
   end if
   if ("x" & tValue) is ("x" & skValue(tKey)) then
      skSayWrong tKey, empty
      skRefresh tKey
      exit skKeep
   end if
   skChange tKey, tValue
end skKeep

-- What is wrong with a number that was typed
private function skNumberWrong pKey, pValue
   local tPart, tLeast, tMost
   if sSk["row"][pKey]["kind"] is not among the items of "number,size" then
      return empty
   end if
   put sSk["row"][pKey]["min"] into tLeast
   put sSk["row"][pKey]["max"] into tMost
   repeat for each item tPart in pValue
      if not matchText(tPart, "^-?[0-9]{1,10}$") or tPart < tLeast or tPart > tMost then
         return "That takes a whole number from " & tLeast & " to " & tMost & "."
      end if
   end repeat
   if pValue is empty or (sSk["row"][pKey]["kind"] is "size" and the number of items of pValue < 2) then
      return "That takes a whole number from " & tLeast & " to " & tMost & "."
   end if
   return empty
end skNumberWrong

-- Says what was wrong, or that nothing is
private command skSayWrong pKey, pWrong
   if sSkWrong[pKey] is empty and sSkSays[pKey] is empty and pWrong is empty then
      exit skSayWrong
   end if
   put pWrong into sSkWrong[pKey]
   put empty into sSkSays[pKey]
   skExplainNow pKey
end skSayWrong

-- What was said on the page is not news any more when it is left
private command skQuiet
   local tKey
   repeat for each line tKey in sSkRows
      skSayWrong tKey, empty
   end repeat
end skQuiet

-- Writes what stands under a row's name: what was wrong, in red, or what was
-- said of it, or its explanation. The page is laid out again after it when
-- that became something else (sSkAgain).
private command skExplain pKey
   local tWords, tInk, tObj
   if there is no field (pKey & "_l") of me then
      exit skExplain
   end if
   if sSkWrong[pKey] is not empty then
      put tkBreakable(sSkWrong[pKey]) into tWords
      put lkAccentInk(lkColor("bad")) into tInk
   else
      put tkBreakable(sSkSays[pKey]) into tWords
      if tWords is empty then
         put sSk["row"][pKey]["help"] into tWords
      end if
      put lkColor("muted") into tInk
   end if
   if there is no field (pKey & "_h") of me then
      if tWords is empty then
         exit skExplain
      end if
      tkLabel pKey & "_h", empty, 12, "muted", "sk_page", false, true
   end if
   put the long id of field (pKey & "_h") of me into tObj
   if ("x" & the text of tObj) is not ("x" & tWords) then
      set the text of tObj to tWords
      tkShow pKey & "_h", tWords is not empty and pKey is among the lines of sSkRows
      put true into sSkAgain
   end if
   set the textColor of tObj to tInk
end skExplain

private command skExplainNow pKey
   lock screen
   skExplain pKey
   if sSkAgain is true then
      put false into sSkAgain
      skPlacePage
   end if
   unlock screen
end skExplainNow

-- What is wrong with a row's value, if anything (for the tests)
function skWrong pKey
   return sSkWrong[pKey]
end skWrong

private command skAskColour pKey
   local tNow
   put skValue(pKey) into tNow
   if tNow is empty then
      answer color
   else
      answer color with tNow
   end if
   if it is empty then
      -- (the menu says "Other" now)
      tkSetItems pKey, sSkMade[pKey]["items"], skColourWords(pKey, tNow)
      exit skAskColour
   end if
   skChange pKey, it
end skAskColour

private command skAskPath pKey
   local tNow, tPrompt, tTypes
   if sSk["row"][pKey]["ask"] is "own" then
      dispatch "skDo" to me with pKey
      skRefresh
      exit skAskPath
   end if
   put skValue(pKey) into tNow
   put sSk["row"][pKey]["prompt"] into tPrompt
   if tPrompt is empty then
      put sSk["row"][pKey]["label"] into tPrompt
   end if
   put skWholePath(pKey, tNow) into tNow
   put sSk["row"][pKey]["types"] into tTypes
   if sSk["row"][pKey]["ask"] is "folder" then
      answer folder tPrompt with tNow
   else if tTypes is not empty then
      answer file tPrompt with tNow with type tTypes
   else
      answer file tPrompt with tNow
   end if
   if it is not empty then
      skChange pKey, it
   else if sSk["row"][pKey]["kind"] is "menu" then
      -- (the menu says "Other" now)
      tkSetItems pKey, sSkMade[pKey]["items"], skWordsOf(pKey, skValue(pKey))
   end if
end skAskPath

-- A path from where its row says that it begins, for the window that asks for
-- a file. With none it begins in that folder.
function skWholePath pKey, pPath
   local tFolder
   put sSk["row"][pKey]["folder"] into tFolder
   if tFolder is empty or char 1 of pPath is "/" or char 2 of pPath is ":" or char 1 of pPath is "\" then
      return pPath
   end if
   return tFolder & "/" & pPath
end skWholePath

-- A click on a switch's name is a click on the switch
on mouseUp pButton
   local tName, tKey
   if word 1 of the target is "field" and pButton is among the items of ",1" then
      put the short name of the target into tName
      if tName ends with "_l" or tName ends with "_h" then
         put char 1 to -3 of tName into tKey
         if sSk["row"][tKey]["kind"] is "switch" and sSkMade[tKey]["made"] is true and the enabled of button tKey of me then
            skKeep
            tkSetCheck tKey, not the hilite of button tKey of me
            skChange tKey, the hilite of button tKey of me
            exit mouseUp
         end if
      end if
   end if
   pass mouseUp
end mouseUp

on closeField
   skKeep
   pass closeField
end closeField

on exitField
   skKeep
   pass exitField
end exitField

on returnInField
   skReturn
end returnInField

on enterInField
   skReturn
end enterInField

private command skReturn
   local tName
   put the short name of the target into tName
   if tName is "sk_search" then
      exit skReturn
   end if
   skKeep
   if sSkPart[tName]["row"] is not empty then
      select the text of the target
   end if
end skReturn

on suspendStack
   skKeep
   pass suspendStack
end suspendStack

-- Another window may have changed a setting
on resumeStack
   if sSkRows is not empty then
      skRefresh
   end if
   pass resumeStack
end resumeStack

-- The Escape key ends a search. The window has it otherwise.
on tkEscape
   if sSkWords is not empty or the text of field "sk_search" of me is not empty then
      tkSetText "sk_search", empty
      skSearch empty
      exit tkEscape
   end if
   dispatch "skEscape" to me
   if it is not "handled" then
      pass tkEscape
   end if
end tkEscape

-- The arrow keys go from one section to the next
on rawKeyDown pKey
   local tName, tFrom
   if (pKey is 65362 or pKey is 65364) and the menuButton is empty then
      put the short name of the target into tName
      if word 1 of the target is "button" and tName begins with "nav_" then
         put char 5 to -1 of tName into tFrom
      else if tName is "sk_search" and sSkWords is empty then
         put sSkSection into tFrom
      end if
      if tFrom is not empty then
         skGoBeside tFrom, pKey is 65364
         if tName begins with "nav_" then
            focus on button ("nav_" & sSkSection) of me
         end if
         exit rawKeyDown
      end if
   end if
   pass rawKeyDown
end rawKeyDown

-- Goes to the section below the one named, or to the one above it. (From one
-- that a search found it goes on among all of them.)
private command skGoBeside pSection, pBelow
   local tAt
   set the wholeMatches to true
   put lineOffset(pSection, sSk["sections"]) into tAt
   if pBelow then
      add 1 to tAt
   else
      subtract 1 from tAt
   end if
   skGo line (max(1, min(tAt, the number of lines of sSk["sections"]))) of sSk["sections"]
end skGoBeside

-- The Tab key goes through the window in the order in which it is read: the
-- search, the sections, the page's rows, and what is at the foot. (By itself
-- it would go by layer, and a row is made when it is first shown.)
on tabKey
   local tAll, tNow, tAt, tCount, tStep
   if the menuButton is not empty or the focusedObject is empty then
      pass tabKey
   end if
   put skOrder() into tAll
   put the short name of the focusedObject into tNow
   set the wholeMatches to true
   put lineOffset(tNow, tAll) into tAt
   put the number of lines of tAll into tCount
   if the shiftKey is down then
      put -1 into tStep
   else
      put 1 into tStep
   end if
   repeat tCount times
      put (tAt + tStep - 1 + 2 * tCount) mod tCount + 1 into tAt
      if tkCanFocus(line tAt of tAll) then
         tkFocus line tAt of tAll
         exit tabKey
      end if
   end repeat
   pass tabKey
end tabKey

-- A row's controls in the order in which they are read
private function skControls pKey
   local tName, tAll
   if sSk["row"][pKey]["kind"] is not among the items of "size,path" then
      return sSkMade[pKey]["controls"]
   end if
   -- (these are made from the right to the left)
   repeat for each line tName in sSkMade[pKey]["controls"]
      put tName & return before tAll
   end repeat
   return tAll
end skControls

-- The names of the controls in that order, those that cannot have the
-- keyboard now among them
function skOrder
   local tAll, tName
   put "sk_search" & return & "nav_" & sSkSection & return into tAll
   repeat for each line tName in sSkRows
      put skControls(tName) & return after tAll
      if sSk["row"][tName]["kind"] is "own" then
         put tkIn(tName & "_own") & return after tAll
      end if
      put tName & "_back" & return after tAll
   end repeat
   put "sk_back" & return & sSk["foot"] after tAll
   filter lines of tAll without empty
   return tAll
end skOrder

-- A control that gets the keyboard is brought into view
on focusIn
   skSeen the short name of the target
   pass focusIn
end focusIn

on openField
   skSeen the short name of the target
   pass openField
end openField

private command skSeen pName
   local tKey
   put sSkPart[pName]["row"] into tKey
   if tKey is not empty and sSkMade[tKey]["bottom"] is a number then
      tkReveal "sk_page", sSkMade[tKey]["top"] - 6, sSkMade[tKey]["bottom"] + 6
   end if
end skSeen

-- The words that were searched for are marked where they are in the rows
private command skMarkWords
   local tRow, tName, tObj, tWord, tFrom, tAt
   repeat for each line tRow in sSkRows
      repeat for each item tName in "_l,_h"
         put tRow & tName into tName
         if there is no field tName of me then
            next repeat
         end if
         put the long id of field tName of me into tObj
         if sSkMade[tRow]["marked"] is true then
            set the backgroundColor of char 1 to -1 of tObj to empty
         end if
         repeat for each word tWord in sSkWords
            put 0 into tFrom
            repeat forever
               put offset(tWord, the text of tObj, tFrom) into tAt
               if tAt is 0 then
                  exit repeat
               end if
               set the backgroundColor of char (tFrom + tAt) to (tFrom + tAt + the number of chars of tWord - 1) of tObj to tkMarker()
               add tAt + the number of chars of tWord - 1 to tFrom
            end repeat
         end repeat
      end repeat
      put sSkWords is not empty into sSkMade[tRow]["marked"]
   end repeat
end skMarkWords

################################################################################
#
# The window is built again (light and dark, another colour)
#

on tkRebuilt
   local tKey, tName
   -- (the controls were given what they had before: what a row needs may be
   -- another now, and a section may have another name)
   repeat for each line tKey in sSkRows
      put empty into sSkMade[tKey]["on"]
      if sSk["row"][tKey]["kind"] is "list" then
         -- (the kit wrote its words again, and not the notes' colours)
         put empty into sSkMade[tKey]["drawn"]
         skDrawList tKey
      end if
   end repeat
   repeat for each line tKey in sSk["sections"]
      put "nav_" & tKey into tName
      tkSetLabel tName, skNavLabel(tKey, the long id of button tName of me)
   end repeat
   skRefresh
   dispatch "skRebuilt" to me
end tkRebuilt
