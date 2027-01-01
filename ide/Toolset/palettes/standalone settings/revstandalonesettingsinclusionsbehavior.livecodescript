script "revStandaloneSettingsInclusionsBehavior"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
-- say what changed.

local sExtensionData
constant kLineHeight = 41
constant kNumberOfRows = 12

local sHasOpened = false

on preOpenCard
   lock screen
   local tScroll
   if sHasOpened then
      put the viewProp["vscroll"] of group "extensionList" of me into tScroll
   end if
   
   -- OXT-Beyond: in the order of their titles, the same every run (the
   -- list followed the order the extensions were loaded in)
   put oxtSBInclusionsByTitle(oxtSBAvailableInclusions()) into sExtensionData
   setUpExtensionList
   
   send "renderView" to group "extensionList" of me
   if sHasOpened then
      set the viewProp["vscroll"] of group "extensionList" of me to tScroll
   end if
   
   setExtensionList
   
   local tHeight
   put the bottom of group "cards" of me \
         + kLineHeight * kNumberOfRows into tHeight
   set the cSize of this card to 568, tHeight
   
   unlock screen
   
   put true into sHasOpened
   
   pass preOpenCard
end preOpenCard

on resizeStack
   local tRect
   put the rect of this card of this stack into tRect
   put the bottom of group "cards" of this stack into item 2 of tRect
   set the rect of group "extensionList" of card "inclusions" of this stack to tRect
end resizeStack

on setUpExtensionList
   local theStylesA, tGroupLongID
   put the long id of group "extensionList" of card "inclusions" of this stack into tGroupLongID
   
   set the behavior of tGroupLongID to oxtIDEDataViewBehavior()
   send "ResetView" to tGroupLongID
   
   put the long id of group "extensionRow" of card "inclusions" of this stack into theStylesA["extension"]
   
   set the viewProp["row style templates"] of tGroupLongID to theStylesA
   -- OXT-Beyond: the ticked rows are drawn in the hilite colour, under the
   -- row's name and icon in oxtIDEColor("text_1"), which is white when the
   -- systemAppearance is dark. The edition's light selection colour
   -- (240,200,180 in the community edition) left those two unreadable in
   -- the dark appearance; there it is darkened (inclusionsHiliteColor)
   set the viewProp["hilite color"] of tGroupLongID to \
         inclusionsHiliteColor(ideColorGet("pb_line_selected"), oxtIDEAppearanceIsDark())
   set the viewProp["background color"] of tGroupLongID to oxtIDEListGround(the long id of this stack)
   
   --set the viewProp["row color"] of tGroupLongID to oxtIDEColor("dataView_rowColor")
   --set the viewProp["alternate row color"] of tGroupLongID to oxtIDEColor("dataView_rowAlternateColor")  
   
   -- other place to set conditional datagrid colours, based on system appearance
   -- tperry 8/5/2026
   -- OXT-Beyond: oxtIDEAppearanceIsDark, not the systemAppearance, which is
   -- always light on Linux: under a dark GTK theme the rows stayed light in
   -- the dark window (and so did the hilite colour above)
   -- OXT-Beyond: the rows were middle grey (126 and 97) in the dark window.
   -- They are dark, but not as dark as those of the Extension Manager (30
   -- and 42), on which the frame of a dark theme's check box is lost
   if oxtIDEAppearanceIsDark() then
      set the viewProp["row color"] of tGroupLongID to "50,50,50"
      set the viewProp["alternate row color"] of tGroupLongID to "62,62,62"
   else
      set the viewProp["row color"] of tGroupLongID to  216,216,216
      set the viewProp["alternate row color"] of tGroupLongID to 255,255,255
   end if     
   
   set the viewProp["fixed row height"] of tGroupLongID to "true"
   set the viewProp["row height"] of tGroupLongID to kLineHeight
   set the viewProp["cache"] of tGroupLongID to "none"
   
   set the viewProp["scroll selections into view"] of tGroupLongID to false
end setUpExtensionList

-- The colour the ticked rows are drawn in: pColor, the edition's selection
-- colour, as it is in the light appearance; in the dark one (pDark true)
-- each of its channels at four tenths, so it keeps its hue, stays apart
-- from the dark rows (50 and 62) and leaves the white name and icon on it
-- readable. A colour that is not three numbers is returned as it is
function inclusionsHiliteColor pColor, pDark
   local tDark, tChannel
   if pDark is not true then return pColor
   if the number of items of pColor is not 3 then return pColor
   repeat for each item tChannel in pColor
      if tChannel is not a number then return pColor
      put round(tChannel * 4 / 10) & comma after tDark
   end repeat
   delete the last char of tDark
   return tDark
end inclusionsHiliteColor

command DataForRow pRow, @pDataA, @pTemplateStyle
   put sExtensionData[pRow] into pDataA
   put "extension" into pTemplateStyle
end DataForRow

function NumberOfRows
   return the number of elements in sExtensionData
end NumberOfRows


private command addToList pElement, @xArray
   put pElement into xArray[the number of elements in xArray + 1]
end addToList

local sHilitedExtensions
command updateInclusions
   local tInclusions, tExclusions
   repeat for each key tIndex in sExtensionData
      if sHilitedExtensions[tIndex] then
         addToList sExtensionData[tIndex], tInclusions
      else
         addToList sExtensionData[tIndex], tExclusions
      end if
   end repeat
   oxtSBUpdateInclusions tInclusions, tExclusions, getTargetStackName()
end updateInclusions

on setExtensionList
   lock screen
   put getExtensionHiliteList(sExtensionData) into sHilitedExtensions
   setHilited
   unlock screen 
end setExtensionList

on setHilited
   lock screen
   local tHilited
   repeat for each key tIndex in sHilitedExtensions
      if sHilitedExtensions[tIndex] then
         put tIndex & comma after tHilited
      end if
   end repeat
   delete the last char of tHilited
   set the dvHilitedRows[true] of group "extensionList" of me to tHilited
   unlock screen
end setHilited

on rowClicked pRow
   lock screen
   put not sHilitedExtensions[pRow] into sHilitedExtensions[pRow]
   setHilited
   updateInclusions
   unlock screen
end rowClicked

function getExtensionHiliteList pExtensionData
   local tHiliteList, tId, tShouldHilite, tTitle, tElement, tSettings
   put the customProperties["cRevStandaloneSettings"] of \ 
         stack the cRevTargetStack of this stack into tSettings
   
   repeat for each key tIndex in pExtensionData
      put pExtensionData[tIndex] into tElement
      put false into tShouldHilite
      put tElement["id"] into tId
      put tElement["title"] into tTitle
      
      switch tElement["type"]
         case "widget"
         case "library"
            put tId is among the lines of tSettings["extensions"] into tShouldHilite
            break
         case "script library"
            put tTitle is among the lines of tSettings["scriptLibraries"] into tShouldHilite
            break
         case "external"
            put tTitle is among the lines of tSettings["scriptLibraries"] or \ 
                  tTitle is among the lines of tSettings["externals"] into tShouldHilite
            
            repeat for each item tItem in "ios,android"
               if tSettings[tItem & ",include" && tId] then
                  put true into tShouldHilite
               end if
            end repeat
            break
         case "inclusion"
            put tTitle is among the lines of tSettings["scriptLibraries"] or \
                  tSettings[tTitle] into tShouldHilite
            
            repeat for each item tItem in "ios,android"
               if tSettings[oxtSBInclusionToMobileKey(tTitle, "external", tItem)] then
                  put true into tShouldHilite
               end if
            end repeat
            break
         case "database driver"
            put tTitle is among the lines of tSettings["databaseDrivers"] into tShouldHilite
            
            repeat for each item tItem in "ios,android"
               if tSettings[oxtSBInclusionToMobileKey(tTitle, "database driver", tItem)] then
                  put true into tShouldHilite
               end if
            end repeat
            break
         case "resource"
            put tSettings[tID] into tShouldHilite
            
            repeat for each item tItem in "ios,android"
               if tSettings[oxtSBInclusionToMobileKey(tID, "external", tItem)] then
                  put true into tShouldHilite
               end if
            end repeat
            break
      end switch
      put tShouldHilite into tHiliteList[tIndex]
   end repeat
   
   return tHiliteList
end getExtensionHiliteList
