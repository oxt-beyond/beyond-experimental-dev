script "revRecentStacks"
-- OXT-Beyond: the stacks that were opened last, each with a picture of its
-- first card: File > Browse Recent Files, which the File menu has when
-- Preferences > Files & Memory > "Recent stacks as pictures" is on. (It was a
-- substack of the classic Preferences.) The IDE takes the pictures when a
-- stack is opened (generateThumbOfStack in revIDELibrary).
--
-- A click opens a stack, and so does Return on the one with the focus; the
-- arrow keys go from one to the next, and Delete takes it off the list.
--
-- It is made with revToolKit, which is its behavior.

constant kWidth = 900
constant kHeight = 620
constant kMinWidth = 480
constant kMinHeight = 340
-- The room at the sides and between the tiles, and how wide a tile is at the
-- least, and how high
constant kSide = 20
constant kGap = 14
constant kTileLeast = 190
constant kTileHigh = 178
-- How large a picture is kept, in pixels: twice what a wide tile shows, so
-- that it is sharp on a dense screen
constant kPictureWide = 540
constant kPictureHigh = 260

-- The stacks, by number: ["file"], ["name"], ["folder"], and ["there"], which
-- is false when the file is not where it was; and how many
local sStacks, sCount
-- The numbers of those that are shown, one a line, in the order of the tiles,
-- and how many are in a row
local sShown, sColumns
-- What is searched for
local sWords
-- The pictures by file: the data, and after a tab the size in points; and
-- the files that have none
local sPicture, sBare
-- The number of the tile that the Tab key goes to
local sFront

on preOpenStack
   oxtIDEUseKit the long id of me, "revToolKit"
   set the label of me to "Recent Stacks"
   put empty into sWords
   -- (a stack may have been opened since, which takes another picture of it)
   put empty into sPicture
   put empty into sBare
   rsTake
   if there is a group "page" of me then
      -- (the tiles of the list as it was)
      tkRebuild true
   end if
   tkOpen oxtIDEGetPaletteRectPreference(the short name of me), kWidth, kHeight, kMinWidth, kMinHeight
end preOpenStack

on openStack
   tkOpened
   lkEnter "side"
   oxtIDESubscribe "idePreferenceChanged:cRecentStackPaths"
   focus on field "Search" of me
   send "rsNextPicture" to me in 10 milliseconds
end openStack

on closeStack
   oxtIDEUnsubscribe "idePreferenceChanged:cRecentStackPaths"
   if the mode of me is not 0 then
      oxtIDESetPaletteRectPreference the short name of me
   end if
   tkClosed
   put empty into sPicture
end closeStack

on closeStackRequest
   oxtIDESetPaletteRectPreference the short name of me
   pass closeStackRequest
end closeStackRequest

-- The list has changed: a stack was opened
on idePreferenceChanged
   if the mode of me is not 0 then
      rsTake
      tkRebuild
      dispatch "tkLayout" to me
      send "rsNextPicture" to me in 10 milliseconds
   end if
end idePreferenceChanged

################################################################################
#
# The stacks
#

private command rsTake
   local tRecent, tNumber, tFile
   put empty into sStacks
   put 0 into sCount
   put oxtIDERecentStacks() into tRecent
   set the itemDelimiter to slash
   repeat with tNumber = 1 to the number of elements of tRecent
      put tRecent[tNumber]["filename"] into tFile
      if tFile is empty then
         next repeat
      end if
      add 1 to sCount
      put tFile into sStacks[sCount]["file"]
      put the last item of tFile into sStacks[sCount]["name"]
      -- (the folder it is in, and the one above)
      put item -3 to -2 of tFile into sStacks[sCount]["folder"]
      put there is a file tFile into sStacks[sCount]["there"]
   end repeat
   put min(max(1, sFront), max(1, sCount)) into sFront
end rsTake

-- Which of them have every word that is searched for
private command rsFind
   local tNumber, tWord, tAll
   put empty into sShown
   repeat with tNumber = 1 to sCount
      put true into tAll
      repeat for each word tWord in sWords
         if tWord is not in sStacks[tNumber]["file"] then
            put false into tAll
            exit repeat
         end if
      end repeat
      if tAll then
         put tNumber & return after sShown
      end if
   end repeat
   delete the last char of sShown
end rsFind

-- The stacks that are shown, by their files (for the tests)
function rsFiles
   local tNumber, tFiles
   repeat for each line tNumber in sShown
      put sStacks[tNumber]["file"] & return after tFiles
   end repeat
   delete the last char of tFiles
   return tFiles
end rsFiles

################################################################################
#
# The window
#

on tkBuild
   local tNumber, tName, tWords
   tkHeader "Recent Stacks", "history"
   tkInput "Search", "Search names and folders", "search", empty, sWords, false, true
   tkButton "Clear", "Clear List", "eraser", "dark", empty, "Forget all of them. The stacks stay where they are."
   tkPage "page"
   -- (what makes the page begin and end where it does)
   get lkBox("page_ground", lkR(0, 0, 30, 30), empty, 0, "page")
   repeat with tNumber = 1 to sCount
      put "stack" & tNumber into tName
      tkButton tName, empty, "app-window", "tile", "page"
      if sStacks[tNumber]["there"] then
         put sStacks[tNumber]["folder"] into tWords
      else
         put "Not there any more" into tWords
      end if
      tkSetTile tName, sStacks[tNumber]["name"], tWords, sStacks[tNumber]["file"]
      -- (one of them is in the Tab key's way)
      set the traversalOn of button tName of me to (tNumber is sFront)
   end repeat
   tkLabel "nothing", empty, 13, "soft", empty, false, true
   set the textAlign of field "nothing" of me to "center"
end tkBuild

on tkLayout
   local tWidth, tHeight, tTop, tWide, tNumber, tAt, tLeft, tRow, tScroll, tObj, tHead, tLocked
   if there is no button "Clear" of me then
      exit tkLayout
   end if
   put the width of me into tWidth
   put the height of me into tHeight
   lock screen
   put the lockMessages into tLocked
   lock messages
   rsFind
   put tkHeadHeight() into tHead
   put tkWidth("Clear") into tWide
   tkPlaceHeader tWidth, tWide + 40 + min(260, tWidth - tWide - 250)
   tkPlace "Clear", tWidth - tWide - 16, (tHead - 30) div 2, tWide, 30
   tkShow "Clear", sCount > 0
   tkPlace "Search", tWidth - tWide - 28 - min(260, tWidth - tWide - 250), (tHead - 30) div 2, min(260, tWidth - tWide - 250), 30
   tkShow "Search", sCount > 0
   -- The tiles, as many in a row as there is room for
   put max(1, (tWidth - 2 * kSide + kGap) div (kTileLeast + kGap)) into sColumns
   put (tWidth - 2 * kSide - (sColumns - 1) * kGap) div sColumns into tWide
   put the long id of group "page" of me into tObj
   put the vScroll of tObj into tScroll
   set the vScroll of tObj to 0
   tkPlace "page", 0, tHead, tWidth, tHeight - tHead
   put 0 into tAt
   put tHead + kSide into tTop
   repeat for each line tNumber in sShown
      put tAt mod sColumns into tRow
      put kSide + tRow * (tWide + kGap) into tLeft
      if tRow is 0 and tAt > 0 then
         add kTileHigh + kGap to tTop
      end if
      tkPlace "stack" & tNumber, tLeft, tTop, tWide, kTileHigh
      tkShow "stack" & tNumber, true
      add 1 to tAt
   end repeat
   repeat with tNumber = 1 to sCount
      if tNumber is not among the lines of sShown then
         tkShow "stack" & tNumber, false
      end if
   end repeat
   set the rect of graphic "page_ground" of me to 0, tHead, tWidth - 20, tTop + kTileHigh + kSide
   set the vScroll of tObj to tScroll
   tkScrollSync
   -- What is said when there is nothing
   if sCount is 0 then
      tkSetText "nothing", "No stack was opened yet. Those you open are shown here, the last one first."
   else
      tkSetText "nothing", "No stack has " & numToCodepoint(8220) & sWords & numToCodepoint(8221) & " in its name or its folder."
   end if
   tkPlace "nothing", kSide, tHead + 80, tWidth - 2 * kSide, 40
   tkShow "nothing", sShown is empty
   set the lockMessages to tLocked
   rsSay
   rsFrontIsShown
   unlock screen
end tkLayout

private command rsSay
   local tShown
   put the number of lines of sShown into tShown
   if sCount is 0 then
      tkSay "What you open is listed here"
   else if sWords is not empty then
      tkSay tShown && "of" && sCount
   else if sCount is 1 then
      tkSay "1 stack"
   else if oxtIDEGetPreference("cRecentSort") is "alphabetically" then
      tkSay sCount && "stacks, by name"
   else
      tkSay sCount && "stacks, the last one first"
   end if
end rsSay

-- The tile that the Tab key goes to is one that is shown
private command rsFrontIsShown
   if sShown is not empty and sFront is not among the lines of sShown then
      rsSetFront line 1 of sShown
   end if
end rsFrontIsShown

private command rsSetFront pNumber
   if there is a button ("stack" & sFront) of me then
      set the traversalOn of button ("stack" & sFront) of me to false
   end if
   put pNumber into sFront
   if there is a button ("stack" & sFront) of me then
      set the traversalOn of button ("stack" & sFront) of me to true
   end if
end rsSetFront

################################################################################
#
# The pictures: one after the other, once the window is there
#

-- Where the IDE keeps the picture of a stack (as generateThumbOfStack has it)
private function rsPictureFile pFile
   local tName
   set the itemDelimiter to slash
   put the last item of pFile into tName
   set the itemDelimiter to "."
   replace "livecode" with "png" in the last item of tName
   replace "oxtstack" with "png" in the last item of tName
   replace "rev" with "png" in the last item of tName
   return specialFolderPath("Documents") & "/OXTRecentStacks/" & tName
end rsPictureFile

on rsNextPicture
   local tNumber, tFile, tDone
   if the mode of me is 0 then
      exit rsNextPicture
   end if
   repeat for each line tNumber in sShown
      put sStacks[tNumber]["file"] into tFile
      if sStacks[tNumber]["pictured"] is not true then
         put true into sStacks[tNumber]["pictured"]
         if sPicture[tFile] is empty and sBare[tFile] is not true then
            rsReadPicture tFile
         end if
         if sPicture[tFile] is not empty then
            rsShowPicture tNumber
            put true into tDone
            exit repeat
         end if
      end if
   end repeat
   if tDone then
      send "rsNextPicture" to me in 5 milliseconds
   end if
end rsNextPicture

-- A picture as it is kept: no larger than a tile needs
private command rsReadPicture pFile
   local tPath, tData, tObj, tWide, tHigh, tScale, tSmall, tSaved, tError
   put rsPictureFile(pFile) into tPath
   put true into sBare[pFile]
   if there is no file tPath then
      exit rsReadPicture
   end if
   put url ("binfile:" & tPath) into tData
   if tData is empty then
      exit rsReadPicture
   end if
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   lock screen
   try
      if there is no image "rs_work" then
         create invisible image "rs_work"
      end if
      put the long id of image "rs_work" into tObj
      set the lockLoc of tObj to false
      -- (it would keep the picture before when this is none)
      set the text of tObj to empty
      set the text of tObj to tData
      put the formattedWidth of tObj into tWide
      put the formattedHeight of tObj into tHigh
      if tWide > 1 and tHigh > 1 then
         put min(kPictureWide / tWide, kPictureHigh / tHigh) into tScale
         if tScale < 1 then
            set the resizeQuality of tObj to "best"
            export snapshot from tObj at size max(1, round(tWide * tScale)), max(1, round(tHigh * tScale)) to tSmall as PNG
         else
            put tData into tSmall
         end if
         put tSmall into sPicture[pFile]["data"]
         put tWide & comma & tHigh into sPicture[pFile]["size"]
         delete variable sBare[pFile]
      end if
      set the text of tObj to empty
   catch tError
      -- (a picture that cannot be read is none)
   end try
   unlock screen
   if tSaved is not empty and there is a stack tSaved then
      set the defaultStack to tSaved
   end if
end rsReadPicture

private command rsShowPicture pNumber
   tkSetPicture "stack" & pNumber, sPicture[sStacks[pNumber]["file"]]["data"], sPicture[sStacks[pNumber]["file"]]["size"]
end rsShowPicture

################################################################################
#
# What the user does
#

on tkAction pName, pValue
   switch pName
      case "Search"
         put pValue into sWords
         set the vScroll of group "page" of me to 0
         dispatch "tkLayout" to me
         send "rsNextPicture" to me in 10 milliseconds
         break
      case "Clear"
         rsClear
         break
      default
         if pName begins with "stack" then
            rsOpen char 6 to -1 of pName
         end if
   end switch
end tkAction

on tkEscape
   if sWords is not empty then
      tkSetText "Search", empty
      tkAction "Search", empty
      exit tkEscape
   end if
   close me
end tkEscape

private command rsOpen pNumber
   local tFile
   put sStacks[pNumber]["file"] into tFile
   rsSetFront pNumber
   if there is no file tFile then
      rsIsGone tFile
      exit rsOpen
   end if
   oxtIDEOpenStack tFile
   -- (and a new picture of it)
   send "generateThumbOfStack" to stack "revIDELibrary"
end rsOpen

-- The file is not where it was
private command rsIsGone pFile
   local tSpec
   put "Recent Stacks" into tSpec["title"]
   put "This stack is not there any more" into tSpec["heading"]
   put pFile into tSpec["text"]
   put "Keep It" & return & "Take It off the List" into tSpec["buttons"]
   put "Keep It" into tSpec["cancel"]
   put "circle-help" into tSpec["icon"]
   if tkAsk(tSpec) is "Take It off the List" then
      rsTakeOff pFile
   end if
end rsIsGone

-- (the change is told to this window too)
private command rsTakeOff pFile
   local tPaths, tLine, tLeft
   put oxtIDEGetPreference("cRecentStackPaths") into tPaths
   repeat for each line tLine in tPaths
      if tLine is not pFile then
         put tLine & return after tLeft
      end if
   end repeat
   delete the last char of tLeft
   oxtIDESetPreference "cRecentStackPaths", tLeft
   ideMessageSend "ideRecentFilesChanged"
end rsTakeOff

private command rsClear
   local tSpec
   put "Recent Stacks" into tSpec["title"]
   put "Forget all of them?" into tSpec["heading"]
   put "The list begins anew. The stacks themselves stay where they are." into tSpec["text"]
   put "Cancel" & return & "Clear List" into tSpec["buttons"]
   put "Cancel" into tSpec["cancel"]
   put "circle-help" into tSpec["icon"]
   if tkAsk(tSpec) is "Clear List" then
      oxtIDESetPreference "cRecentStackPaths", empty
      ideMessageSend "ideRecentFilesChanged"
   end if
end rsClear

-- The arrow keys, and Home and End, go from tile to tile. Down in the search
-- field goes to the first.
on rawKeyDown pKey
   local tName, tAt, tCount, tTo
   put the short name of the target into tName
   set the wholeMatches to true
   put the number of lines of sShown into tCount
   if pKey is 65364 and tName is "Search" and tCount > 0 then
      rsGoTo 1
      exit rawKeyDown
   end if
   if word 1 of the target is not "button" or tName is not ("stack" & sFront) then
      pass rawKeyDown
   end if
   put lineOffset(sFront, sShown) into tAt
   switch pKey
      case 65361
         put tAt - 1 into tTo
         break
      case 65363
         put tAt + 1 into tTo
         break
      case 65362
         put tAt - sColumns into tTo
         break
      case 65364
         put tAt + sColumns into tTo
         break
      case 65360
         put 1 into tTo
         break
      case 65367
         put tCount into tTo
         break
      case 65288
      case 65535
         rsTakeOff sStacks[sFront]["file"]
         -- (the one that took its place is next)
         put the number of lines of sShown into tCount
         if tCount > 0 then
            rsGoTo min(tAt, tCount)
         else if tkVisible("Search") then
            tkFocus "Search"
         end if
         exit rawKeyDown
      default
         pass rawKeyDown
   end switch
   if tTo >= 1 and tTo <= tCount then
      rsGoTo tTo
   end if
end rawKeyDown

private command rsGoTo pAt
   local tObj
   rsSetFront line pAt of sShown
   tkFocus "stack" & sFront
   put the long id of graphic ("stack" & sFront & "_bg") of me into tObj
   tkReveal "page", the top of tObj - 10 + the vScroll of group "page" of me, the bottom of tObj + 10 + the vScroll of group "page" of me
end rsGoTo
