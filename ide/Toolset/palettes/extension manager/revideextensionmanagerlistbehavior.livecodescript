script "revIDEExtensionManagerListBehavior"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026) and Paul McClernan (2026); its Git history and
-- CHANGELOG.md say what changed.

local sSection, sDisplayArray
command setSection pSection
   if pSection is empty then
      if sSection is empty then
         put "widget" into sSection
      end if
   else
      put pSection into sSection
   end if
end setSection

on showList pSection
   if the short name of this card of this stack is not "list" then
      go card "list"
   end if
   setSection pSection
   refreshList
end showList

on resizeStack
   set the rect of group "extensionList" of me to the contentRect of this stack of me
   pass resizeStack
end resizeStack

on preOpenCard
   oxtIDESubscribe "ideExtensionsChanged"
   oxtIDESubscribe "ideExtensionStatusChanged"
   oxtIDESubscribe "idePreferenceChanged:ideExtensionManager_showInactiveExtensions"
   -- OXT-Beyond: the rows' colours follow a switch between light and dark
   oxtIDESubscribe "ideSystemAppearanceChanged"
   -- OXT-Beyond Experimental: and another colour chosen for the IDE
   oxtIDESubscribe "ideLookColorChanged"

   lock screen
   setSection
   setUpExtensionList
   set the rect of group "extensionList" of me to the contentRect of this stack of me
   send "resetView" to group "extensionList" of me
   unlock screen
end preOpenCard

on openCard
   lock screen
   refreshList
   unlock screen
end openCard

on refreshList
   hiliteFrameItem sSection
   refreshExtensionList sSection
end refreshList

on idePreferenceChanged pPreference, pValue
   local tValue

   put oxtIDEGetPreference(pPreference) into tValue
   switch pPreference
      case "ideExtensionManager_showInactiveExtensions"
         refreshExtensionList
         break
   end switch
end idePreferenceChanged

on ideExtensionsChanged
   refreshExtensionList
end ideExtensionsChanged

-- OXT-Beyond: the desktop switched between light and dark. The rows take
-- their colours and their text's when the list is set up and drawn, so
-- the list is set up and drawn again as it is (as the Project Browser
-- and the Message Box do); before, it kept the other appearance's
-- colours until it was opened again. (This arrives in 0 milliseconds,
-- with another stack perhaps the defaultStack.)
on ideSystemAppearanceChanged
   local tOldDefault
   if the short name of this card of this stack is not "list" then
      exit ideSystemAppearanceChanged
   end if
   put the defaultStack into tOldDefault
   set the defaultStack to the short name of this stack
   lock screen
   setUpExtensionList
   set the rect of group "extensionList" of me to the contentRect of this stack of me
   refreshList
   unlock screen
   if there is a stack tOldDefault then set the defaultStack to tOldDefault
end ideSystemAppearanceChanged

-- OXT-Beyond Experimental: another colour was chosen for the IDE
on ideLookColorChanged
   ideSystemAppearanceChanged
end ideLookColorChanged

on setUpExtensionList
   local theStylesA

   set the behavior of group "extensionList" of card "list" of this stack to oxtIDEDataViewBehavior()
   send "ResetView" to group "extensionList" of card "list" of this stack

   put the long id of group "extensionRow" of card "templates" of this stack into theStylesA["extension"]

   set the viewProp["row style templates"] of group "extensionList" of card "list" of this stack to theStylesA
   -- set the viewProp["hilite color"] of group "extensionList" of card "list" of this stack to ideColorGet("pb_line_selected")
   -- set the viewProp["hilite color"] of group "extensionList" of card "list" of this stack to "Gray40"
   -- set the viewProp["background color"] of group "extensionList" of card "list" of this stack to empty

   -- set the viewProp["row color"] of group "extensionList" of card "list" of this stack to "Gray60"
   -- set the viewProp["row color"] of group "extensionList" of card "list" of this stack to oxtIDEColor("dataView_rowColor")
   -- set the viewProp["alternate row color"] of group "extensionList" of card "list" of this stack to "Gray70"
   -- set the viewProp["alternate row color"] of group "extensionList" of card "list" of this stack to oxtIDEColor("dataView_rowAlternateColor")
   -- OXT-Beyond: the rows white and light grey, as before 0.2.7-rc.4, and
   -- in the dark appearance (oxtIDEAppearanceIsDark, Linux's dark GTK
   -- themes too) dark, under the light text the row behavior gives them
   -- OXT-Beyond: the selected row too: the edition's light selection
   -- colour under the dark appearance's white name left it unreadable
   -- (bwmilby, forum, 2026-11-07, on the Mac); there it is darkened
   -- (extensionsHiliteColor). The light appearance is unchanged.
   -- OXT-Beyond Experimental: with a colour chosen for the IDE it is a tint
   -- of that, as light and as dark as these
   set the viewProp["hilite color"] of group "extensionList" of card "list" of this stack to \
         oxtIDELookColor("row", oxtIDEAppearanceIsDark(), extensionsHiliteColor(ideColorGet("pb_line_selected"), oxtIDEAppearanceIsDark()))
   set the viewProp["background color"] of group "extensionList" of card "list" of this stack to \
         oxtIDEListGround(the long id of this stack)
   if oxtIDEAppearanceIsDark() then
      set the viewProp["row color"] of group "extensionList" of card "list" of this stack to "30,30,30"
      set the viewProp["alternate row color"] of group "extensionList" of card "list" of this stack to "42,42,42"
   else
      set the viewProp["row color"] of group "extensionList" of card "list" of this stack to oxtIDEColor("dataView_rowColor")
      set the viewProp["alternate row color"] of group "extensionList" of card "list" of this stack to oxtIDEColor("dataView_rowAlternateColor")
   end if

   set the viewProp["fixed row height"] of group "extensionList" of card "list" of this stack to "true"
   set the viewProp["row height"] of group "extensionList" of card "list" of this stack to 41
   set the viewProp["cache"] of group "extensionList" of card "list" of this stack to "none"
end setUpExtensionList

-- OXT-Beyond: the colour the selected row is drawn in: pColor, the
-- edition's selection colour, as it is in the light appearance; in the
-- dark one (pDark true) each of its channels at four tenths, so it keeps
-- its hue, stays apart from the dark rows (30 and 42) and leaves the white
-- name on it readable (as Standalone Settings' inclusionsHiliteColor,
-- which takes three tenths, its rows being lighter). A
-- colour that is not three numbers is returned as it is
function extensionsHiliteColor pColor, pDark
   local tDark, tChannel
   if pDark is not true then return pColor
   if the number of items of pColor is not 3 then return pColor
   repeat for each item tChannel in pColor
      if tChannel is not a number then return pColor
      put round(tChannel * 4 / 10) & comma after tDark
   end repeat
   delete the last char of tDark
   return tDark
end extensionsHiliteColor

-- OXT-Beyond: the colour of an extension's icon on its row: pColor, the
-- row template's, as it is in the light appearance; in the dark one (pDark
-- true) each of its channels six tenths of the way to white, so it keeps
-- its hue and stands out on the dark rows (30 and 42) and on the dark
-- selected row (extensionsHiliteColor). The template's 96,87,127 becomes
-- 191,188,204: about 3.6 to 1 on the Mac's dark selection colour, where
-- 96,87,127 was 1 to 1 (bwmilby, forum, 2026-11-09). A colour that is not
-- three numbers is returned as it is
function extensionsIconColor pColor, pDark
   local tLight, tChannel
   if pDark is not true then return pColor
   if the number of items of pColor is not 3 then return pColor
   repeat for each item tChannel in pColor
      if tChannel is not a number then return pColor
      put round(tChannel + (255 - tChannel) * 6 / 10) & comma after tLight
   end repeat
   delete the last char of tLight
   return tLight
end extensionsIconColor

function NumberOfRows
   # return the number of rows in the data view
   -- return the number of lines in the keys of sDisplayArray
   return the number of items in sDisplayArray["visible object keys"]
end NumberOfRows

command DataForRow pRow, @pDataA, @pTemplateStyle
   local theID
   # Fill in pDataA with the values for this pRow and specify the row style.
   put item pRow of sDisplayArray["visible object keys"] into theId
   put sDisplayArray["objects"][theId] into pDataA
   put "extension" into pTemplateStyle
end DataForRow

function CacheKeyForRow pRow
   # [OPTIONAL unless data is a tree] Specify a unique key for pRow.
   # Only define if you will be reordering rows in the dataview
   # By default the row number is used to cache the control for a row.
   # If you will be reordering rows in your dataview then you need to provide
   # a unique value for the cache key by defining this function and returning a value.
   # A database id can work nicely.
   local theID
   put item pRow of sDisplayArray["visible object keys"] into theId
   return sDisplayArray["objects"][theId]["name"]
end CacheKeyForRow

on refreshExtensionList
   local tExtensionArray, tVisibleRows, tShowInactive
   local tIndex, tFilteredArray

   ## Check preference for showing inactive
   put oxtIDEGetPreference("ideExtensionManager_showInactiveExtensions") into tShowInactive
   if tShowInactive is empty or tShowInactive is not among the items of "true,false" then
      put "true" into tShowInactive
      oxtIDESetPreference "ideExtensionManager_showInactiveExtensions",true
   end if

   if sSection is empty then
      setSection
   end if

   # AL-2015-03-20: [[ Bug 15048 ]] Pass type to oxtIDEExtensions
   put oxtIDEExtensions(sSection) into tExtensionArray

   # AL-2015-05-26: [[ Bug 14561 ]] Order extensions alphabetically
   local tExtensionList
   put the keys of tExtensionArray into tExtensionList
   sort tExtensionList by tExtensionArray[each]["title"]

   ## Filter the list
   repeat for each line tExtension in tExtensionList
      if tExtensionArray[tExtension]["type"] = sSection then
         add 1 to tIndex
         put tExtensionArray[tExtension] into tFilteredArray[tIndex]
      end if
   end repeat

   put the keys of tFilteredArray into tVisibleRows
   replace return with comma in tVisibleRows
   sort items of tVisibleRows ascending numeric

   ## Filter based on type
   put tFilteredArray into sDisplayArray["objects"]
   put tVisibleRows into sDisplayArray["visible object keys"]

   send "renderView" to group "extensionList" of me
end refreshExtensionList

on refreshExtensionListStatus
   send "renderView" to group "extensionList" of me
end refreshExtensionListStatus

command uninstallExtension pTypeID
   oxtIDEExtensionUninstall pTypeID
end uninstallExtension

command unloadExtension pTypeID
   oxtIDEExtensionUnload pTypeID
end unloadExtension

command loadExtension pTypeID
   oxtIDEExtensionReload pTypeID
end loadExtension

command toggleUserVisibility pTypeID
   oxtIDEExtensionToggleUserVisibility pTypeID
   refreshList
end toggleUserVisibility

command toggleLoadOnStartup pTypeID
   oxtIDEExtensionToggleLoadOnStartup pTypeID
   refreshList
end toggleLoadOnStartup

on updateExtension pExtensionIdentifier, pLatestVersion
   ## Don't do anything for now becuase renaming a zip doesn't work
   ## manifest/enumerated files don't get updated when you do this
   revIDEUpdateExtension pExtensionIdentifier, pLatestVersion
end updateExtension

on cancelExtensionInstall pExtensionIdentifier
   revIDECancelInstallExtension pExtensionIdentifier
end cancelExtensionInstall

on launchExtensionSampleStack pParam
   -- changed because pExtensionId was NOT an Extension Identifier,
   -- it was recieving a filePath instead
   if there is a file pParam then
      -- OXT-Beyond: through the launcher, not "go stack": it empties the
      -- opened sample's file name, so saving it asks for a new place
      -- rather than overwriting the copy inside the installed extension
      oxtIDEExtensionLaunchSampleStack pParam
   else
      local tSourceFolder, tSourceFile
      put oxtIDEExtensionProperty(pParam, "install_path") into tSourceFolder
      put oxtIDEExtensionProperty(pParam, "source_file") into tSourceFile
      -- put pExtensionId && tSourceFolder & slash & tSourceFile
      oxtIDEExtensionLaunchSampleStack tSourceFolder & slash & tSourceFile
   end if
end launchExtensionSampleStack

on showExtensionSnippet pExtensionId
   local tSourceFolder, tSourceFile
   put oxtIDEExtensionProperty(pExtensionId, "install_path") into tSourceFolder
   put oxtIDEExtensionProperty(pExtensionId, "source_file") into tSourceFile
   oxtIDEExtensionShowSnippet tSourceFolder & slash & tSourceFile
end showExtensionSnippet

on ideExtensionStatusChanged pStatus
   local tElement, tRow, tIdentifier, tStatus, tProgress
   put item 1 of pStatus into tIdentifier
   put item 2 of pStatus into tStatus
   put item 3 of pStatus into tProgress

   dispatch function "TreeFindElement" to group "extensionList" of me with sDisplayArray,"name",tIdentifier
   put the result into tElement

   put tElement["row"] into tRow
   put tStatus into sDisplayArray["objects"][tRow]["status"]
   put tProgress into sDisplayArray["objects"][tRow]["progress"]
   refreshExtensionListStatus
end ideExtensionStatusChanged
