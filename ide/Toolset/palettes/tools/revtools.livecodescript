script "revTools" with behavior "revPaletteBehavior"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026), Terry Little (2023), Tom Perry (2023-2026) and
-- Bernd Niggemann (2026); its Git history and CHANGELOG.md say what
-- changed.

﻿script "revTools" with behavior "revPaletteBehavior"
constant BLOCK_SIZE = 20

constant kToolsColumnCountDefault = 2

-- OXT-Beyond: the modern look's measures and state (see "the modern look",
-- at the end of this script)
constant kTmHeadHeight = 40
constant kTmSearchHeight = 28
constant kTmPad = 8
constant kTmGap = 4
constant kTmCaptionHeight = 24
constant kTmWideCell = 48
constant kTmSmallCell = 30
constant kTmCellHeight = 30
-- A widget's tile without its name: the widget's icon, an SVG path that
-- draws at any size, with 4 points around it. The controls' and the
-- tools' icons are drawn too (kTmControlIcon, kTmToolIcon), or with
-- Drawn Icons off are pictures at their own size. (The widgets'
-- icons were 20 points in tiles of 48 by 30, small and far apart:
-- openxtalk.org, October 2026.)
constant kTmWidgetIcon = 26
constant kTmWidgetCell = 34
-- A shape's icon, drawn as Run's and Edit's are (tmShapeSvg), in a tile
-- of kTmSmallCell; the classic look's pictures of the shapes are 12 to 14
-- points
constant kTmShapeIcon = 20
-- A control's or a tool's drawn icon (tmDrawnIconSvg): a control's in a
-- tile of kTmWideCell by kTmCellHeight, a tool's in one of kTmSmallCell,
-- as a shape's is
constant kTmControlIcon = 22
constant kTmToolIcon = 20
constant kTmNameCell = 150
-- A tile with its name: tall enough for a name on two lines of 10 points
-- (30, with the insets of kTmTextInset), one point over and under it;
-- at 28 the second line of "Mac Native Single-line Field" was cut off
constant kTmNameHeight = 32
constant kTmIconBox = 44
constant kTmMinWidth = 96
constant kTmMinHeight = 160
constant kTmDefaultWidth = 120
-- The first width with names: one column of icons with their names, which
-- two columns of kTmNameCell (with the pads, the thumb and the gap) would
-- take more than 300 points for
constant kTmNamesWidth = 200
constant kTmWheel = 36
-- How much larger Large Icons makes the icons and tiles
constant kTmLargeScale = 1.5
-- The engine draws a field's lines from 6 points (its TEXT_Y_OFFSET) above
-- the top margin, and counts the formattedHeight as if the text reached
-- that far into the top and bottom margins; so a label with margins of 0
-- was 12 points shorter than its line, drawn from 4 above its top and cut
-- off below. Margins of that much above and below put the line inside the
-- label and make the formattedHeight exact.
constant kTmTextInset = 6
-- The sections, top to bottom: a section's key, its title, and the
-- groups of group "contents" it shows, one after the other
constant kTmSections = "widget|Widgets|widget\nclassic|Controls|classic\ngraphic|Shapes|graphic\nvector|Vector Tools|graphictools,graphictoolscontrols\npaint|Paint Tools|paint,paintcontrols"

-- Dark or light, as the classic look decides it, for this generation
local sTmDark
-- What the filter holds, and the section keys that are folded
local sTmFilter, sTmFolded
-- The height of what group "contents" holds, as tmLayout last laid it out
local sTmContentHeight
-- Whether the window still has to take its kept or its first size
local sTmNeedSize
-- The pending save of the window's size
local sTmSaveMsg
-- The pending look again at macOS's appearance after a switch, and how
-- many looks are left (tmRecheckAppearance)
local sAppearanceMsg, sAppearanceTries
-- OXT-Beyond: the widgets the palette was last made with, either look
-- (toolsWidgetSignature): a widget installed, uninstalled or reloaded
-- since makes it again (ideExtensionsChanged, openStack)
local sToolsWidgetSig

on preOpenStack
   if the cREVLaunching of stack "Home" is true then set the blendlevel of this stack to 99 -- tperry 1/5/24
   
   dispatch "setAsBehavior" to revIDEFrameBehavior() with the long id of me
   
   set the title of me to "Tools"
   
   # Preferences
   if revIDEGetPreference("revTools_columns") is not a number then revIDESetPreference "revTools_columns", kToolsColumnCountDefault
   --addFrameItem "revTools_columns", "header", "preference", "View Columns", "enum","2,3,4", "framePreferenceSelected", the long id of me
   --addFrameItem "add_widget","header", "action", "Find More Widgets", "plus", "plus","findMoreWidgets", the long id of me
   
   # Look at the preference setting and validate the entries against the tool data
   local tAllViewList, tObjectData
   put objectTypes() into tObjectData
   repeat for each key tKey in tObjectData
      put tObjectData[tKey]["name"] & comma after tAllViewList
   end repeat
   delete the last char of tAllViewList
   
   local tObjectViewsPreferenceSetting, tObjectViewsToShow
   put revIDEGetPreference("revTools_show") into tObjectViewsPreferenceSetting
   
   # AL-2015-03-13: [[ Bug 14934 ]] Ensure empty preference results in all tools showing in the palette
   if tObjectViewsPreferenceSetting is empty then
      put tAllViewList into tObjectViewsToShow
   else
      repeat for each item tView in tObjectViewsPreferenceSetting
         if tView is among the items of tAllViewList then
            if tObjectViewsToShow is empty then
               put tView into tObjectViewsToShow
            else 
               put comma & tView after tObjectViewsToShow
            end if
         end if
      end repeat
   end if
   
   # Set the preference in the frame
   if tObjectViewsToShow is not tObjectViewsPreferenceSetting then 
      revIDESetPreference "revTools_show", tObjectViewsToShow
   end if
   --addFrameItem "revTools_show", "header", "preference", "Show Sections", "set","widget:Widgets Controls,classic:Classic Controls,graphic:Graphic Objects,graphictools:Graphic Tools,paint:Paint Tools", "framePreferenceSelected", the long id of me
   
   ### Properties
   set the resizable of me to false
   
   # Ensure paint defaults are set
   reset paint
   set the filled to true
end preOpenStack

on openStack
   lock screen
   -- OXT-Beyond: a palette closed and opened again keeps what it made,
   -- and it hears no ideExtensionsChanged while it is closed, so a widget
   -- installed or uninstalled meanwhile is shown, or taken away, now
   if there is a group "contents" of me and toolsWidgetsChanged() then
      generatePalette
   end if
   layoutpalette
   registerForMessages
   -- OXT-Beyond: not when it is opened to stay hidden (cOXTOpenHidden,
   -- revpalettebehavior.livecodescript)
   if the cOXTOpenHidden of me is not true then
      set the visible of me to true
   end if
   unlock screen
   
   -- is this the last thing that gets called?
   -- change the cursor state to show that we have finished loading the IDE
   set the defaultCursor to 0 -- sets to normal arrow
   
  tToolsFixup
  send "tfixwindowsToolsDrag" to me in 1 second
  pass openstack
end openStack

on tToolsFixup
   local tFixDistros
   if the platform contains "linux" then
      -- check to see if we need to adjust for problem distros?
      put "icewm,xubuntu,ubuntu,xfce" into tFixDistros -- these are the distros (sessions) to adjust
      set the itemdelimiter to ","
      -- OXT-Beyond: either variable named among them, as in the front
      -- script. OpenXTalk Lite (1.06) never looked $DESKTOP_SESSION_WM up
      if $DESKTOP_SESSION_WM is among the items of tFixDistros \
            or $DESKTOP_SESSION is among the items of tFixDistros then
         -- do I need to do anything for problematic distros?
         set the decorations of this stack to none
         if there is a stack "revMenubar" then set the top of this stack to the bottom of stack "revMenubar"
         set the left of this stack to "0"
      end if -- end linux session check
   end if
end tToolsFixup

on tfixwindowsToolsDrag
   if the platform contains "win" then set the systemwindow of this stack to true
end tfixwindowsToolsDrag

on ensureToolsIsDraggable
   -- make sure the tools are draggable (tperry 14-1-24)
   set the decorations of this wd to "title,menu,close"
   --set the style of stack "revTools" to "toplevel"
   set the cantmodify of stack "revTools" to true
end ensureToolsIsDraggable

on registerForMessages
   ### Messages
   revIDESubscribe "idePreferenceChanged:revTools_columns"
   revIDESubscribe "idePreferenceChanged:revTools_show"
   revIDESubscribe "idePreferenceOfSetChanged"
   revIDESubscribe "ideToolChanged"
   -- OXT-Beyond: Tools > Modern Tools Palette
   revIDESubscribe "idePreferenceChanged:revTools_look"
   -- OXT-Beyond: either look chooses dark or light when it is drawn, so
   -- it is drawn again when the desktop switches
   revIDESubscribe "ideSystemAppearanceChanged"
   -- OXT-Beyond: Preferences > Compatibility turns the Player tool on or off
   revIDESubscribe "idePreferenceChanged:cDisablePlayerTool"
   -- OXT-Beyond: a widget installed or uninstalled shows, or goes, at
   -- once, in either look, as in LiveCode (this was commented out, so it
   -- took a switch of look or a restart: bwmilby, forum, 2026-11-07).
   -- The extension library sends it once a batch of changes
   -- (revideextensionlibrary's __extensionsChanged), and the palette is
   -- made again only when its widgets changed (ideExtensionsChanged)
   revIDESubscribe "ideExtensionsChanged"
end registerForMessages

on findMoreWidgets
   lock screen
   revIDEFindMoreWidgets
   unlock screen
end findMoreWidgets

on ideExtensionsChanged
   -- OXT-Beyond: a library or other extension, or the batch at start-up
   -- that loads what the palette was just made with, leaves it as it is
   if not toolsWidgetsChanged() then exit ideExtensionsChanged
   lock screen
   generatePalette
   layoutPalette
   unlock screen
end ideExtensionsChanged

-- OXT-Beyond: what the palette shows of the installed widgets, both looks
-- (revIDEWidgets, as generatePalette and tmViewsData read it): each
-- widget's id, version, title and icons, in order
function toolsWidgetSignature
   local tData, tKeys, tKey, tSig
   put revIDEWidgets() into tData
   put the keys of tData into tKeys
   sort lines of tKeys
   repeat for each line tKey in tKeys
      put tKey & tab & tData[tKey]["version"] & tab & tData[tKey]["title"] & tab & \
            tData[tKey]["icon"] & tab & tData[tKey]["svgicon"] & return after tSig
   end repeat
   return tSig
end toolsWidgetSignature

-- Whether the widgets have changed since the palette was last made
function toolsWidgetsChanged
   return toolsWidgetSignature() is not sToolsWidgetSig
end toolsWidgetsChanged

on ideSystemAppearanceChanged
   lock screen
   generatePalette
   layoutPalette
   unlock screen
   -- OXT-Beyond: on macOS the systemAppearance, which both looks read
   -- to choose dark or light, comes from the user defaults, and they
   -- can still hold the old appearance when the switch is announced: the
   -- palette was drawn again in the old one, and only looked right once
   -- it was drawn again later (turning the modern look off and on). So
   -- it looks again for a few seconds, and draws itself once more if the
   -- appearance it was drawn in is no longer the system's
   if the platform is "MacOS" then
      if sAppearanceMsg is not empty then cancel sAppearanceMsg
      put 10 into sAppearanceTries
      send "tmRecheckAppearance" to me in 300 milliseconds
      put the result into sAppearanceMsg
   end if
end ideSystemAppearanceChanged

on tmRecheckAppearance
   local tDark
   put empty into sAppearanceMsg
   -- the palette was closed meanwhile: it is drawn when it opens
   if the mode of me is 0 then exit tmRecheckAppearance
   subtract 1 from sAppearanceTries
   put the systemAppearance is "dark" into tDark
   if tDark is not (the cUsingTheme of me is "dark") then
      lock screen
      generatePalette
      layoutPalette
      unlock screen
      exit tmRecheckAppearance
   end if
   if sAppearanceTries > 0 then
      send "tmRecheckAppearance" to me in 300 milliseconds
      put the result into sAppearanceMsg
   end if
end tmRecheckAppearance

on idePreferenceChanged pPreference
   switch pPreference
      case  "revTools_columns"
         # User has changed the number of columns they want to see
         resizeStack
         break
      case "revTools_show"
         # User has changed the sections of controls they want to see in their palette
         lock screen
         generatePalette
         resizeStack
         unlock screen
         break
      case "revTools_look"
         -- OXT-Beyond: the classic look or the modern one (below)
         tmSwitchLook
         break
      case "cDisablePlayerTool"
         -- OXT-Beyond: the Player tool is shown or hidden at once, in
         -- either look (revIDEClassicControls reads the setting)
         lock screen
         generatePalette
         resizeStack
         unlock screen
         break
   end switch
end idePreferenceChanged

on idePreferenceOfSetChanged pSet, pPreference
   switch pPreference
      case "uservisible"
         -- Regenerate tools palette after visible of widget changed
         generatePalette
         resizeStack
         break
   end switch
end idePreferenceOfSetChanged

constant kPolygonMenu = "Line Tool\nRectangle Tool\nRounded Rectangle Tool\nOval Tool\nRegular Polygon Tool\nPolygon Tool"
on ideToolChanged
   local tImgCmd
   local tTool
   put the tool into tTool
   set the itemdelimiter to "\n"
   if tTool is among the items of kPolygonMenu then
      put "paint polygon shape tool" into tTool
      put hCreateSuitableImage (tTool) into tImgCmd
      send "tDoImgCmd" to me in 1 ticks
   end if
   
   -- OXT-Beyond: the modern look lights its own tiles
   if tmIsModern() then
      tmToolChanged tTool
      exit ideToolChanged
   end if
   
   local tControlID
   repeat with x = 1 to the number of controls of group "contents"
      put the long id of control x of group "contents" into tControlID
      if the cToolName of tControlID is tTool then
         if tTool is "graphic tool" and the style of the templategraphic is not the cStyle of tControlID then
            next repeat
         end if
         set the loc of graphic "tool_hilite" of group "contents" to the loc of tControlID
         show graphic "tool_hilite" of group "contents" 
         exit ideToolChanged
      end if
   end repeat
end ideToolChanged 

on framePreferenceSelected pPreference, pValue
   switch pPreference
      case "revTools_columns"
         if pValue is not a number then exit framePreferenceSelected
         revIDESetPreference "revTools_columns", pValue
         break
      case "revTools_show"
         local tCurrentPreferenceValue, tPreferencePosition, tItemOffset
         put revIDEGetPreference("revTools_show") into tCurrentPreferenceValue
         put itemOffset(pValue, tCurrentPreferenceValue) into tItemOffset
         if tItemOffset is not 0 then
            delete item tItemOffset of tCurrentPreferenceValue
         else
            if tCurrentPreferenceValue is empty then
               put pValue into tCurrentPreferenceValue
            else
               put comma & pValue after tCurrentPreferenceValue
            end if
         end if
         revIDESetPreference "revTools_show", tCurrentPreferenceValue
         break
   end switch
end framePreferenceSelected

on resizeStack
   lock screen
   lock messages
   layoutPalette
   unlock messages
   unlock screen
end resizeStack

constant kNoSeparatorSections = "runedit,graphictoolscontrols,paintcontrols"
on generatePalette
   local tThemeClarify, tColourDecision, tOldDelim, tMaxColValues, myAccBtnNames, myAccName
   -- OXT-Beyond: the modern look (below) makes its own
   if tmIsModern() then
      tmGenerate
      exit generatePalette
   end if
   -- OXT-Beyond: what the modern look made, left when the look was
   -- changed while the palette was closed (tmDropModern)
   tmDropModern
   put toolsWidgetSignature() into sToolsWidgetSig
   lock screen
   # Clean up existing UI
   repeat while there is a group "contents"
      delete group "contents"
   end repeat
   reset the templateGroup
   create group "contents"
   
   # Clear the error group
   if there is a group "errors" then delete group "errors"
   
   # Get the appropriate platform theme folder
   local tThemePath
   put revIDEThemePath() into tThemePath
   -- tperry 19-1-24 (add in support for variable dark themes)
   put "" into tThemeClarify
   if the platform contains "mac" then 
      if the systemAppearance is "dark" then put "dark" into tThemeClarify
   end if
   --
   if the platform contains "linux" then
      -- we assess linux dark mode a bit differently
      put the effective Backgroundcolor of this stack into tColourDecision
      put the itemDelimiter into tOldDelim
      set the itemDelimiter to ","
      -- a colour name ("white" with no display, as with -ui) is light
      if item 1 of tColourDecision is a number and item 3 of tColourDecision is a number then
         put item 1 of tColourDecision + item 2 of tColourDecision + item 3 of tColourDecision into tMaxColValues
      else
         put 765 into tMaxColValues
      end if
      -- put tMaxColValues -- debug
      if tMaxColValues <234 then
         -- dark in dark mode
         put "dark" into tThemeClarify
      else
         -- linux in light mode
         put "" into tThemeClarify
      end if
   end  if
   --
   if tThemeClarify is "dark" then
      set the cUsingTheme of stack "revTools" to "dark"
   else
      set the cUsingTheme of stack "revTools" to "light"
   end if
   if tThemeClarify is not empty then put tThemePath & slash & tThemeClarify into tThemePath
   
   # Get the data used for generating the palette
   local tViews, sViewsData
   put revIDEGetPreference("revTools_show") into tViews
   
   put revIDERunEditTools() into sViewsData["runedit"]
   repeat for each item tView in tViews
      switch tView
         case "widget"
            put revIDEWidgets() into sViewsData["widget"]
            break
         case "classic"
            put revIDEClassicControls() into sViewsData["classic"]
            break
         case "graphic"
            put revIDEGraphics() into sViewsData["graphic"]
            break 
         case "graphictools"
            put revIDEGraphicTools() into sViewsData["graphictools"]
            put revIDEGraphicToolControllers() into sViewsData["graphictoolscontrols"]
            break 
         case "paint"
            put revIDEPaintTools() into sViewsData["paint"]
            put revIDEPaintToolControllers() into sViewsData["paintcontrols"]
            break
      end switch
   end repeat
   
   # Generate UI
   lock messages
   
   # Reset the templates we are going to use
   reset the templatebutton
   reset the templategraphic
   reset the templateimage
   
   # Setup the template button
   set the width of the templatebutton to BLOCK_SIZE * 2
   set the height of the templatebutton to BLOCK_SIZE
   set the showname of the templatebutton to false
   set the style of the templatebutton to "transparent"
   
   set the threed of the templatebutton to false
   set the borderwidth of the templatebutton to 0
   set the blendlevel of the templatebutton to 0
   
   # Set up the template graphic
   set the opaque of the templategraphic to true
   set the visible of the templategraphic to false
   set the linesize of the templategraphic to 0
   set the width of the templategraphic to BLOCK_SIZE
   set the height of the templategraphic to BLOCK_SIZE
   -- changes the hilited colour behind the paint and draw tools (tperry)
   set the backgroundcolor of the templategraphic to (the cToolSelectorColor of stack "revPreferences") -- was: revIDEColor("edition_color")
   
   # Create hilite and hover graphic for tools
   create graphic "tool_hover" in group "contents"
   -- this changes the colour behind the "pointer" and "browse" tool when chosen (tperry)
   set the backgroundcolor of the templategraphic to (the cToolSelectorColor of stack "revPreferences") -- was "175,175,175" which was grey
   create graphic "tool_hilite" in group "contents"
   
   set the visible of the templategraphic to true
   set the height of the templategraphic to 1
   -- this is the dividing line between sections in the tools palette (tperry)
   if the cUsingTheme of stack "revTools" is "dark" then
      set the backgroundcolor of the templategraphic to "60,60,60" -- dark grey
   else
      set the backgroundcolor of the templategraphic to "175,175,175" -- was "200,200,200" which was light grey
   end if
   
   set the itemdel to "."
   create group "images" in group "contents"
   
   repeat for each key tView in sViewsData
      if the number of elements of sViewsData[tView] is 0 then next repeat
      
      local tOrder
      put the keys of sViewsData[tView] into tOrder
      if tView is "widget" then
         # AL-2015-05-26: [[ Bug 14561 ]] Order extensions alphabetically
         sort tOrder by sViewsData[tView][each]["title"]
      else
         # Get a list of the ordered keys
         sort lines tOrder numeric ascending by sViewsData[tView][each]["order"]
         if tOrder contains "datagrid" then -- made loading of this conditional (tperry 13-4-24)
            if the cDisableDataGrid of stack "revPreferences" is true then
               replace "com.livecode.interface.classic.DataGrid" with "" in tOrder
               filter lines of tOrder without empty
            end if
         end if
      end if
      
      # Create the group to hold the controls
      create group tView in group "contents" 
      
      set the itemdel to ","
      if tView is not among the items of kNoSeparatorSections then
         create graphic tView in group "contents"
      end if
      
      repeat for each line tControlTypeID in tOrder
         # AL-2015-09-07: Don't show objects in tools palette if specified
         if sViewsData[tView][tControlTypeID]["userVisible"] is false then
            next repeat
         end if
         
         set the itemdel to ","
         put item 1 of tControlTypeID into tControlTypeID
         set the itemdel to "."
         
         # Setup the default button
         set the name of the templatebutton to the last item of tControlTypeID
         set the cType of the templatebutton to tView
         set the cStyle of the templatebutton to sViewsData[tView][tControlTypeID]["properties"]["style"]["default"]
         set the cName of the templatebutton to sViewsData[tView][tControlTypeID]["properties"]["name"]["default"]
         set the cStatus of the templatebutton to sViewsData[tView][tControlTypeID]["status"]
         
         if sViewsData[tView][tControlTypeID]["status"] is "error" then
            # Create a group to store the error icons
            if there is not a group "errors" of group "contents" then create group "errors" in group "contents"
            
            set the filename of the templateimage to revIDESpecialFolderPath("Toolset") & "/resources/supporting_files/images/warning.png"
            set the name of the templateimage to tControlTypeID
            set the visible of the templateimage to true
            create image in group "errors" of group "contents"
            set the id of it to revIDENewIconID()
         end if
         
         local tImageID, tFilename
         if sViewsData[tView][tControlTypeID]["icon"] is not empty then 
            put sViewsData[tView][tControlTypeID]["icon"] into tFilename
         else if there is a file (tThemePath & slash & tControlTypeID & ".icon.png") then 
            put tThemePath & slash & tControlTypeID & ".icon.png" into tFilename
         else
            -- put revIDEDefaultExtensionIcon("widget") into tFilename -- previously, replaced with a 'widget' graphic if it can't find the tool (19-1-24)
            put tThemePath & slash & tControlTypeID & ".icon.png" into tFilename
         end if
         set the name of the templateimage to tControlTypeID & ".icon.png"
         set the visible of the templateimage to false
         set the filename of the templateimage to tFilename
         create image in group "images" of group "contents"
         set the id of it to revIDENewIconID()
         put the long id of image (tControlTypeID & ".icon.png") of group "images" of group "contents" into tImageID
         revIDEResizeImageInBounds tImageID, BLOCK_SIZE * 2,BLOCK_SIZE
         set the icon of the templatebutton to the ID of tImageID
         
         # If the object is a tool, set the key custom properties to make it behave like a tool
         local tToolType
         put sViewsData[tView][tControlTypeID]["type"] into tToolType
         switch tToolType
            case "tool"
            case "option"
            case "paint tool"
               set the cTool of the templatebutton to tToolType
               set the cToolName of the templatebutton to sViewsData[tView][tControlTypeID]["tool"]
               break
            case "graphic tool"
               set the cTool of the templatebutton to tToolType
               set the cToolName of the templatebutton to "graphic tool"
               break
            default
               set the cTool of the templatebutton to empty
               break
         end switch
         
         local tTooltip
         put sViewsData[tView][tControlTypeID]["tooltip"] into tTooltip
         
         if tTooltip is empty then
            put sViewsData[tView][tControlTypeID]["title"] into tTooltip
         end if
         
         if tTooltip is empty then
            put item -1 of tControlTypeID into tTooltip
         end if
         
         set the tooltip of the templatebutton to tTooltip
         
         # Create the button
         if sViewsData[tView][tControlTypeID]["status"] is "error" then
            set the tooltip of the templatebutton to "There was an error while loading widget:" & return & tControlTypeID
            --set the blendlevel of the templatebutton to 50
         end if
         
         put "" into myAccBtnNames
         if sViewsData[tView][tControlTypeID]["svgicon"] is empty then
            create button tControlTypeID in group tView of group "contents"
            if the platform contains "mac" then
               -- we now need to support accent colours behind buttons! -- macOS only
               put the short name of button tControlTypeID of group tView of group "contents" into myAccName
               if there is a graphic myAccName then
                  -- accent colour already exists
               else
                  if myAccName contains "classic" then
                     if myAccName contains "Graphic" or myAccName contains "rectangleButton" or myAccName contains "scrollbar" or myAccName contains "classic.button" or myAccName contains "slider" or myAccName contains "classic.label" or myAccName contains "classic.arrow" or myAccName contains "star" or myAccName contains "image" or myAccName contains "player" or myAccName contains "textArea" or myAccName contains "bubble" or myAccName contains "classic.field" then
                        -- skip
                     else
                        create graphic myAccName
                        set the height of graphic myAccName to 10
                        set the width of graphic myAccName to 10
                        set the backgroundColor of graphic myAccName to the accentColor
                        put return & myAccName & return after myAccBtnNames
                     end if
                  end if
               end if
            end if
            -- end support for accent colour creation
            set the cType of button tControlTypeID to tView
         else
            create widget tControlTypeID as "com.livecode.widget.svgpath" in group tView of group "contents"
            set the width of widget tControlTypeID to BLOCK_SIZE * 2
            set the height of widget tControlTypeID to BLOCK_SIZE
            -- widget icons should be easier to see in dark mode
            if the systemAppearance is "dark" then
               set the foregroundColor of widget tControlTypeID to 210,210,210
            else
               set the foregroundColor of widget tControlTypeID to 100,100,100
            end if
            
            set the iconpath of widget tControlTypeID to sViewsData[tView][tControlTypeID]["svgicon"]
            set the cType of widget tControlTypeID to tView
            set the cStyle of widget tControlTypeID to sViewsData[tView][tControlTypeID]["properties"]["style"]["default"]
            set the cName of widget tControlTypeID to sViewsData[tView][tControlTypeID]["properties"]["name"]["default"]
            set the cStatus of widget tControlTypeID to sViewsData[tView][tControlTypeID]["status"]
            set the cTool of widget tControlTypeID to empty
            set the tooltip of widget tControlTypeID to tTooltip
         end if
      end repeat
   end repeat
   
   # Reset the templates back post use
   reset the templatebutton
   reset the templategraphic
   reset the templateimage
   
   -- ensure we have paint colours correctly set (tperry 5/5/24)
   initPaintCol
   
   unlock messages
   unlock screen
end generatePalette

on layoutPalette
   local tToolsOnShow, tOverideBtnMenu, tLongToolsName, tLongPopupName, tScriptToSet
   -- OXT-Beyond: the modern look (below) lays out its own
   if tmIsModern() then
      tmLayout
      exit layoutPalette
   end if
   lock screen
   
   -- OXT-Beyond: as in generatePalette (tmDropModern)
   tmDropModern
   if there is not a group "contents" of me then generatePalette  
   
   # Get the space that the content should fill
   unlock messages
   local tContentRect, tWidth, tPaletteMargin, tPalettePadding, tHeaderHeight
   put the paletteMargin of me into tPaletteMargin
   put the palettePadding of me into tPalettePadding
   put the contentrect of me into tContentRect
   # AL-2015-03-20: [[ Bug 14911 ]] Get the headerHeight with messages unlocked
   put the headerHeight of me into tHeaderHeight
   
   lock messages
   
   # Set the width based on the number of columns in the preference
   local tColumns
   put revIDEGetPreference("revTools_columns") into tColumns
   if tColumns < 2 or tColumns is not a number then put 2 into tColumns
   
   # Set the width of the palette based on number of columns in preference
   local tStackWidth, tStackLeft
   put  (tColumns * BLOCK_SIZE * 2) + (tPaletteMargin * 2) + (tPalettePadding * (tColumns - 1)) into tStackWidth
   set the maxwidth of me to tStackWidth
   set the minwidth of me to tStackWidth
   put the left of me into tStackLeft
   set the width of me to tStackWidth
   put tStackWidth - (tPaletteMargin * 2) into tWidth
   
   local tLeft,tTop, tLastView
   put item 2 of tContentRect + tPaletteMargin into tTop
   
   local tObjectTypeData, tView
   put objectTypes() into tObjectTypeData
   
   repeat with x = 1 to the number of elements of tObjectTypeData
      # Get the column count
      local tColumnCount, tBlockSize
      if  tObjectTypeData[x]["block size"] < 20 then
         put tColumns * 2 into tColumnCount
         put BLOCK_SIZE into tBlockSize
      else
         put tColumns into tColumnCount
         put BLOCK_SIZE * 2 into tBlockSize
      end if
      
      local tPadding
      put (tWidth - (tColumnCount * tBlockSize)) / (tColumnCount *2) into tPadding
      
      put tPaletteMargin  into tLeft
      
      # Check if the group of object type exists
      put tObjectTypeData[x]["name"] into tView
      if there is not a group tView of group "contents" then next repeat
      put tView into tLastView
      
      set the itemdel to ","
      if tView is not among the items of kNoSeparatorSections then        
         set the top of graphic tView of group "contents" to tTop
         set the width of graphic tView of group "contents" to tWidth - (tPadding * 2)
         set the left of graphic tView of group "contents" to tLeft
         add tPaletteMargin to tTop
      end if
      
      repeat with y = 1 to the number of controls of group tView of group "contents"
         # Get the short name of the object
         local tObjectID, tObjectName
         put the long id of control y of group tView of group "contents" into tObjectID
         put the short name of tObjectID into tObjectName
         
         set the width of tObjectID to tBlockSize
         set the topleft of tObjectID to tLeft, tTop
         put the right of tObjectID + (tPadding * 2) into tLeft
         
         # Check if there is an error icon
         if there is an image tObjectName of group "errors" of group "contents" then
            set the topright of image tObjectName of group "errors" of group "contents" to the topright of tObjectID
         end if
         
         if tLeft >= the width of me - tPaletteMargin - 5 then
            put tPaletteMargin  into tLeft
            add BLOCK_SIZE + (tPalettePadding) to tTop
         end if
      end repeat
      
      -- sections padding should now be conditional (tperry 15-1-25)
      if the cToolsSectionNames of stack "revPreferences" is true then
         put 10 into tExtraVertSpacing
      else 
         put 0 into tExtraVertSpacing
      end if
      put the bottom of tObjectID +tExtraVertSpacing + tPaletteMargin into tTop
   end repeat
   
   -- make section names conditional (tperry 15-1-25)
   if the cToolsSectionNames of stack "revPreferences" is true then
      
      -- added +10 on the line above to give a bit more space between sections (tperry 25-4-24)
      -- tweaking vertical spacing of things a bit here... and other bits (I will refine this)
      if there is a group "graphic" of stack "revTools" then 
         set the top of group "graphic" of stack "revTools" to the top of group "graphic" of stack "revTools" +20
      end if
      if there is a group "graphictoolscontrols" of stack "revTools" then 
         set the top of group "graphictoolscontrols" of stack "revTools" to the top of group "graphictoolscontrols" of stack "revTools" +20
      end if
      if there is a group "graphictools" of stack "revTools" then 
         set the top of group "graphictools" of stack "revTools" to the top of group "graphictools" of stack "revTools" +30
      end if
      if there is a graphic "graphictools" of stack "revTools" then
         set the top of graphic "graphictools" of stack "revTools" to the top of graphic "graphictools" of stack "revTools" +10
      end if
      if there is a group "paintcontrols" of stack "revTools" then 
         set the top of group "paintcontrols" of stack "revTools" to the top of group "paintcontrols" of stack "revTools" +20
      end if
      if there is a group "paint" of stack "revTools" then 
         set the top of group "paint" of stack "revTools" to the top of group "paint" of stack "revTools" +30
      end if
      if there is a graphic "paint" of stack "revTools" then
         set the top of graphic "paint" of stack "revTools" to the top of graphic "paint" of stack "revTools" +10
      end if
      -- fix for vector tools align section (tperry 29-12-24)
      local tVectorSectionHeightAdj
      put 0 into tVectorSectionHeightAdj
      if the revTools_columns of stack "revPreferences" >3 then
         if there is a group "graphictools" then
            if there is a group "graphictoolscontrols" then 
               set the left of group "graphictoolscontrols" to the right of group "graphictools" -6
               set the top of group "graphictoolscontrols" to the top of group "graphictools"
               put the height of group "graphictoolscontrols" into tVectorSectionHeightAdj
            end if
         end if
      end if
      -- create various fields if they don't exist
      put "divHeaderVectorShapes,divHeaderVectorTools,divHeaderPaintTools" into tToolSectionHeaders
      replace "," with return in tToolSectionHeaders
      filter lines of tToolSectionHeaders without empty
      put 0 into tToolSectionCount
      repeat the number of lines in tToolSectionHeaders
         add 1 to tToolSectionCount
         put line tToolSectionCount of tToolSectionHeaders into tFldName
         if not (there is a field tFldName) then create field tFldName
         hide fld tFldName
         set the dontwrap of fld tFldName to true
         set the locktext of fld tFldName to true
         set the Opaque of fld tFldName to false
         set the threeD of fld tFldName to false
         set the showBorder of fld tFldName to false
         set the height of fld tFldName to 23
         set the left of fld tFldName to 0
         set the textSize of fld tFldName to 11
         set the foregroundColor of fld tFldName to "127,127,127"
         set the traversalOn of fld tFldName to false
         set the showFocusBorder of fld tFldName to false
         -- conditional positioning
         if there is a graphic "graphic" then
            if tFldName is "divHeaderVectorShapes" then
               set the top of fld tFldName to the bottom of graphic "graphic"
               show fld tFldName
               put "Vector Shapes" into fld tFldName
            end if
         end if
         if there is a graphic "graphictools" then
            if tFldName is "divHeaderVectorTools" then
               set the top of fld tFldName to the bottom of graphic "graphictools"
               show fld tFldName
               put "Vector Tools" into fld tFldName
            end if
         end if
         if there is a graphic "paint" then
            if tFldName is "divHeaderPaintTools" then
               set the top of fld tFldName to the bottom of graphic "paint"
               show fld tFldName
               put "Paint Tools" into fld tFldName
            end if
         end if
      end repeat
   else
      -- section names are hidden (tperry 15-1-25)
      put "divHeaderVectorShapes,divHeaderVectorTools,divHeaderPaintTools" into tToolSectionHeaders
      replace "," with return in tToolSectionHeaders
      filter lines of tToolSectionHeaders without empty
      put 0 into tToolSectionCount
      repeat the number of lines in tToolSectionHeaders
         add 1 to tToolSectionCount
         put line tToolSectionCount of tToolSectionHeaders into tFldName
         if not (there is a field tFldName) then create field tFldName
         hide fld tFldName
      end repeat
   end if -- end conditional section headings (tperry 15-1-25)
   
   -- revTools_show
   put revIDEGetPreference("revTools_show") into tToolsOnShow
   if not (the last char of tToolsOnShow is ",") then put tToolsOnShow & "," into tToolsOnShow
   --tToolsOnShow
   
   
   reset the templatebutton
   set the rect of me to tStackLeft, the top of me, tStackLeft+tStackWidth, tTop + the top of me +10 -- added +10 tperry
   
   ideToolChanged
   --layoutFrame
   
   -- can I delete the widget without causing problems? (yes!)
   if there is a widget "header_background" of cd 1 of this stack then delete widget "header_background" of cd 1 of this stack
   
   -- better make sure we have a way to choose tool options
   ---------------------------------- revised popup menu button
   put "toolsOVERRIDEmenu" into tOverideBtnMenu
   if not(there is a btn tOverideBtnMenu of cd 1 of stack "revTools") then create btn tOverideBtnMenu in cd 1 of stack "revTools"
   set the icon of btn "toolsOVERRIDEmenu" of cd 1 of stack "revTools" to 205209 -- arrow > icon
   set the opaque of btn "toolsOVERRIDEmenu" of cd 1 of stack "revTools" to false
   set the showname of btn "toolsOVERRIDEmenu" of cd 1 of stack "revTools" to false
   set the showborder of btn "toolsOVERRIDEmenu" of cd 1 of stack "revTools" to false
   set the borderWidth of btn "toolsOVERRIDEmenu" of cd 1 of stack "revTools" to 0
   set the label of btn tOverideBtnMenu of cd 1 of stack "revTools" to "*"
   set the width of btn tOverideBtnMenu of cd 1 of stack "revTools" to "24"
   set the height of btn tOverideBtnMenu of cd 1 of stack "revTools" to "24"
   set the topright of btn tOverideBtnMenu of cd 1 of stack "revTools" to the width of stack "revTools",0
   put the long name of stack "revTools" into tLongToolsName
   if word 1 of tLongToolsName is "stack" then delete word 1 of tLongToolsName
   if char 1 of tLongToolsName is QUOTE then delete char 1 of tLongToolsName
   if last char of tLongToolsName is QUOTE then delete last char of tLongToolsName
   set the itemdelimiter to slash
   delete last item of tLongToolsName
   put tLongToolsName into tLongPopupName
   put tLongToolsName & SLASH & "toolsPopupOptions.oxtstack" into tLongPopupName
   set the cSpawnPopup of stack "revTools" to tLongPopupName
   put "on mousedown" & return &¬
   "   put the cSpawnPopup of this stack into tTargStack" & return &¬
   "   if the isViewing of stack tTargStack is true then"  & return &¬
   "   set the isViewing of stack tTargStack to false"  & return &¬
   "   set the blendLevel of stack tTargStack to 100"  & return &¬
   "   close stack tTargStack" & return &¬
"else"  & return &¬
"     set the isViewing of stack tTargStack to true" & return &¬
"   set the blendLevel of stack tTargStack to 1" & return &¬
"   open stack tTargStack" & return &¬
"   end if" & return &¬
"end mousedown" into tScriptToSet
set the script of btn tOverideBtnMenu of cd 1 of stack "revTools" to tScriptToSet
------------------------------ end revised popup menu button

if there is a button "toolsOVERRIDEmenu" of cd 1 of this stack then
   set the topright of btn tOverideBtnMenu of cd 1 of stack "revTools" to the width of stack "revTools",0
end if

-- OXT-Beyond: the way back to the modern look, on the palette itself as
-- the modern look's menu has its Classic Look (before, only Tools >
-- Modern Tools Palette brought it back, and it was hard to find)
tmClassicModernButton

--
-- if we adjusted the vertical position of things earlier, pick up on those adjustments now
if tVectorSectionHeightAdj > "0" then
   if there is a graphic "paint" then set the top of graphic "paint" to the top of graphic "paint" - tVectorSectionHeightAdj
   if there is a fld "divHeaderPaintTools" then set the top of fld "divHeaderPaintTools" to the top of fld "divHeaderPaintTools" - tVectorSectionHeightAdj
   if there is a group "paint" then set the top of group "paint" to the top of group "paint" - tVectorSectionHeightAdj
   if there is a group "paintcontrols" then set the top of group "paintcontrols" to the top of group "paintcontrols" - tVectorSectionHeightAdj
   set the height of this wd to the height of this wd - tVectorSectionHeightAdj
   if the revTools_columns of stack "revPreferences" is 8 then
      if there is a group "paintcontrols" then set the top of group "paintcontrols" to the top of group "paint"
      if there is a group "paintcontrols" then set the left of group "paintcontrols" to the right of group "paint" -6
      if the revTools_show of stack "revPreferences" contains "paint" then
         set the height of this wd to the height of this wd - tVectorSectionHeightAdj
      end if
   end if
end if
--

if the platform contains "mac" then hPositionAccentsInTools

unlock messages
unlock screen
end layoutPalette

function objectTypes
   local tData
   put "runedit" into tData[1]["name"]
   put 20 into tData[1]["block size"]
   
   put "widget" into tData[2]["name"]
   put 20 into tData[2]["block size"]
   
   put "classic" into tData[3]["name"]
   put 20 into tData[3]["block size"]
   
   put "graphic" into tData[4]["name"]
   put 10 into tData[4]["block size"]
   
   put "graphictools" into tData[5]["name"]
   put 10 into tData[5]["block size"]
   
   put "graphictoolscontrols" into tData[6]["name"]
   put 10 into tData[6]["block size"]
   
   put "paint" into tData[7]["name"]
   put 10 into tData[7]["block size"]
   
   put "paintcontrols" into tData[8]["name"]
   put 10 into tData[8]["block size"]
   
   return tData
end objectTypes

on mouseDoubleUp
   local tPopulateResult
   if the mode of the topStack is not 1 or the cantModify of the topStack then  exit mouseDoubleUp
   if the cType of the target is empty then exit mouseDoubleUp
   if the cTool of the target is not empty then exit mouseDoubleUp
   
   lock screen
   local tObject
   revIDECreateObject the short name of the target, the long ID of the topStack, the loc of this cd of the topStack
   put the result into tObject
   
         
   -- tperry (8/11/23) -- this is where we populate scripts for new objects that are added to the card, by double clicking
   -- (if that option is turned on in the preferences)
   if the cPrePopulateScripts of stack "revpreferences" is true then
      -- this is turned on, so adding script to the new object that has just been created (by double click)
      put tPopulateWithScript(tObject) into tPopulateResult -- store the result (we could do something if unsuccessful here)
   end if
   choose pointer tool
   select tObject
   unlock screen
end mouseDoubleUp

on mouseDown pButton
   local tImgCmd, tPopulateResult
   -- OXT-Beyond: the modern look's header, corner, thumb, captions and menu
   if tmIsModern() then
      if tmMouseDown(pButton, the long id of the target) then exit mouseDown
   end if
   if the cType of the target is empty then exit mouseDown
   if the target is disabled then exit mouseDown
   if the cStatus of the target is "error" then
      answer "Widget could not be created because there was an error while loading it. To resolve, please go to the extension manager." 
      exit mouseDown
   end if
   switch the cTool of the target
      case "tool"
         revIDESetTool the cToolName of the target
         break
      case "graphic tool"
         -- OXT-Beyond: every vector tile chooses the graphic tool, with the
         -- template graphic's style for its shape, so going from one to
         -- another changes no tool and the engine sends no newTool, and so
         -- no ideToolChanged: the tile chosen is lit here, or the light
         -- stayed on the one before (micmac, openxtalk.org p=25846)
         local tWasTool
         put the tool into tWasTool
         revToolsConfigureTemplateGraphic the cStyle of the target, the cName of the target
         revIDESetTool the cToolName of the target
         if tWasTool is the cToolName of the target then ideToolChanged
         break
      case "paint tool"
         local tTool
         put the cToolName of the target into tTool
         revToolsConfigurePaint
         revIDESetTool tTool
         put hCreateSuitableImage (tTool) into tImgCmd
         send "tDoImgCmd" to me in 1 ticks
         
         -- Set the tool cursor
         -- The tool does not actually work without doing this
         switch tTool
            case "spray tool"
               set the spray to the spray
               break
            case "eraser tool"
               set the eraser to the eraser
               break
            case "brush tool"
               set the brush to the brush
               break
            default
               break
         end switch
         break
      case "option"
         revToolsOptionClicked pButton, the long id of the target
         break
      default
         revIDESetCursor "com.livecode.cursor.grabclose"
         break
   end switch
   if the cTool of the target is not empty then 
      exit mouseDown
   end if
   
   reset the templategraphic
   
   if the tool is not "browse tool" and the tool is not "pointer tool" then 
      choose "pointer" tool
   end if
   
   lock messages
   
   # Wait until the mouse has moved a decent distance
   local tStartLoc
   put the screenMouseLoc into tStartLoc
   repeat -- check for some movement before drag
      local tNowLoc
      put the screenMouseLoc into tNowLoc
      if abs(item 1 of tNowLoc - item 1 of tStartLoc) < 8 then
         if the mouse is up then exit mouseDown
         next repeat
      else
         exit repeat
      end if
   end repeat
   unlock messages
   
   local tTarget, tObjectTypeID, tToolsStackID
   put the long ID of the target into tTarget
   put the short name of the target into tObjectTypeID
   put the long ID of this stack into tToolsStackID
   
   # Generate the drag stack
   if not (there is a stack "revDragControl") then hGenDragStack
   
   # Create a control and Generate a drag image
   
   revIDECreateObject tObjectTypeID, the long ID of card 1 of this stack, "0,0"
   if the result is false then exit mouseDown
   
   local tControlLongID
   put the result into tControlLongID
   
   set the width of this stack to the width of tControlLongID
   set the height of this stack to the height of tControlLongID
   set the topleft of tControlLongID to 0,0
   
   # AL-2015-09-25: [[ Bug 16025 ]] Use the actual created dg rather than snapshot
   if tObjectTypeID is not "com.livecode.interface.classic.datagrid" then
      # Create the image for the windowshape
      set the visible of the templateimage to false
      import snapshot from rect (the rect of tControlLongID) of tControlLongID
      reset the templateimage
      
      set the windowshape of this stack to the ID of image 1
      set the rect of this stack to the rect of image 1
   end if
   unlock messages
   unlock screen
   
   # AL-2015-03-26: [[ Bug 14892 ]] Simply set the visible of the revDragControl stack to true
   set the loc of stack "revDragControl" to the screenmouseloc
   show stack "revDragControl"
   
   # Let the user drag around
   local tValidDropStacks
   local tStackList,tStackName,tStackCount
   put revIDEEditableStacks() into tStackList
   put 1 into tStackCount
   repeat for each line tStackName in tStackList
      if tStackName begins with "revDataViewControl" then next repeat
      if tStackName is "revDragControl" then next repeat
      put the long ID of stack tStackName into tValidDropStacks[tStackCount]["long id"]
      put the rect of stack tStackName into tValidDropStacks[tStackCount]["rect"]
      add 1 to tStackCount
   end repeat
   
   local tTargetStack, tTargetStackIndex, tScreenmouseloc
   repeat while the mouse is down
      // Tickle the event queue to ensure screenmouseloc is always updated
      wait for 0
      put the screenmouseloc into tScreenmouseloc
      set the loc of this stack to tScreenmouseloc
      
      if tTargetStack is empty then
         # Find target to drop onto
         local tStackKeys, tStackID
         repeat with x = 1 to the number of elements in tValidDropStacks
            put tValidDropStacks[x]["long id"] into tStackID
            if tScreenmouseloc is within tValidDropStacks[x]["rect"] then
               put tStackID into tTargetStack
               put x into tTargetStackIndex
               # BB 18/2/2015 [[ Bug 14627 ]] - Part 1 - Removed the old way of highlighting the target stack
               __hiliteAdd tTargetStack
               exit repeat
            end if
         end repeat
      else
         if tScreenmouseloc is not within tValidDropStacks[x]["rect"] then
            put empty into tTargetStack
            put empty into tTargetStackIndex
            __hiliteRemove
         end if
      end if
      ## test if another stack at the screenmouseLoc is more relevant e.g. overlapping stacks
      local tTestID
      repeat with x = 1 to the number of elements in tValidDropStacks
         put tValidDropStacks[x]["long id"] into tStackID
         if tScreenmouseloc is within tValidDropStacks[x]["rect"] then
            put tStackID into tTestID
            if tTestID <> tTargetStack then
               put empty into tTargetStack
            end if
            exit repeat
         end if
      end repeat
      ## End test if another stack at the screenmouseLoc is more relevant
   end repeat
   
   # Change the cursor back
   revIDEResetCursor
   
   local tDropScreenLocation
   put the screenmouseloc into tDropScreenLocation
   
   # BB 18/2/2015 [[ Bug 14627 ]] - Removed the old way of unhighlighting all stacks and replaced with targetting a single stack
   # Clear any hilites
   __hiliteRemove
   
   # Delete the drag stack
   if there is a stack "revDragControl" then 
      delete stack "revDragControl"
   end if
   
   unlock messages
   
   # Check if mouse up occurred over a valid drop stack
   local tLeft, tTop, tCreateObjectID
   repeat with x = 1 to the number of elements in tValidDropStacks
      if tDropScreenLocation is within tValidDropStacks[x]["rect"] then
         put item 1 of tDropScreenLocation - item 1 of tValidDropStacks[x]["rect"] into tLeft
         put item 2 of tDropScreenLocation - item 2 of tValidDropStacks[x]["rect"] into tTop
         
         set the defaultstack to tValidDropStacks[x]["long id"]
         revIDECreateObject tObjectTypeID, tValidDropStacks[x]["long id"], tLeft & comma & tTop
         put the result into tCreateObjectID
         set the defaultstack to tToolsStackID
         revIDESetTool "pointer"
         select tCreateObjectID    
         
         -- this flat rectangle graphic doesn't seem to have an NS styles equivalent in MacOS
         -- we use a kind of hybrid approach of HIToolbox and NSStyles on MacOS
         if the platform contains "mac" then
            if the style of tCreateObjectID is "Rectangle" then
               set the threeD of tCreateObjectID to false
               set the borderWidth of tCreateObjectID to 1
               set the borderColor of tCreateObjectID to "137,137,137"
            end if
         end if
         
         -- tperry (8/11/23) -- this is where we populate scripts for new objects that are added to the card, by dragging
         -- (if that option is turned on in the preferences)
         if the cPrePopulateScripts of stack "revpreferences" is true then
            -- this is turned on, so adding script to the new object that has just been created (by double click)
            put tPopulateWithScript(tCreateObjectID) into tPopulateResult -- store the result (we could do something if unsuccessful here)
         end if
         
         exit repeat 
      end if
   end repeat
end mouseDown

on mouseEnter
   if not (the pendingmessages contains "mbConditionalDataGrid") then
      if the cDisableDataGrid of stack "revPreferences" is true then
         send "mbConditionalDataGrid" to stack "revMenubar" in 1 ticks
      end if
   end if
   --
   -- OXT-Beyond: the modern look shows a tile under the pointer instead
   if tmIsModern() then
      tmMouseEnter the long id of the target
      exit mouseEnter
   end if
   if the cType of the target is empty then exit mouseEnter
   if the cDisabled of the target is true then exit mouseEnter
   if word 1 of the target is "widget" then
      revIDESetCursor "com.livecode.cursor.grab"
      -- finally, found where the widgets get their hover colour from (tperry)
      set the foregroundColor of the target to (the cToolSelectorColor of stack "revPreferences") -- was revIDEColor("edition_color")
   else if the cTool of the target is empty and the cStatus of the target is not "error" then 
      # We are hovering over a draggable item
      revIDESetCursor "com.livecode.cursor.grab"
      set the coloroverlay["opacity"] of the target to "100" -- was 50 (tperry)
      set the coloroverlay["color"] of the target to "0,0,0"
   else if the cStatus of the target is "error" then
      # Not working on windows.. get the egg timer so disabling for now
      --revIDESetCursor "help"
   else if the cTool of the target is not empty then
      # We are hovering over a tool
      set the loc of graphic "tool_hover" of group "contents" to the loc of the target
      show graphic "tool_hover" of group "contents" 
   end if
end mouseEnter

on mouseLeave
   -- OXT-Beyond: the modern look hides its tile
   if tmIsModern() then
      tmMouseLeave the long id of the target
      exit mouseLeave
   end if
   if the cDisabled of the target is true then exit mouseLeave
   try
      if word 1 of the target is "widget" then
         -- widget icons should be easier to see in dark mode
         if the systemAppearance is "dark" then
            set the foregroundColor of the target to 210,210,210
         else
            set the foregroundColor of the target to 100,100,100
         end if
      else
         hide graphic "tool_hover" of group "contents" 
         if the cTool of the target is empty then
            set the coloroverlay of the target to empty
         end if
      end if
   end try
   revIDEResetCursor
end mouseLeave

on dragEnter
   set the dragAction to "copy"
end dragEnter

on dragDrop
   revIDEInstallExtension the dragData["files"]
end dragDrop

local sHighlightedCard, sOldBGColor, sOldBGPattern
private on __hiliteAdd pStackLongID
   lock screen
   lock messages
   # Store the new card being hilited
   local tCardID
   put the long id of this card of pStackLongID into tCardID
   
   if tCardID is sHighlightedCard then 
      exit __hiliteAdd
   end if
   
   # Remove previous hilite
   if sHighlightedCard is not empty then
      __hiliteRemove
   end if
   
   put tCardID into sHighlightedCard
   put the backcolor of tCardID into sOldBGColor
   put the backPattern of tCardID into sOldBGPattern
   -- the colour the card changes when you drag in a control from the tools palette (tperry)
   set the backgroundcolor of tCardID to "125,125,125" -- was: revIDEColor("edition_color")
   
   unlock messages
   unlock screen
end __hiliteAdd

private on __hiliteRemove
   if not exists(sHighlightedCard) then 
      exit __hiliteRemove
   end if
   
   lock messages
   if sOldBGPattern is not empty then
      set the backpattern of sHighlightedCard to sOldBGPattern
   else
      set the backcolor of sHighlightedCard to sOldBGColor
   end if
   put empty into sHighlightedCard
   put empty into sOldBGColor
   put empty into sOldBGPattern
   unlock messages
end __hiliteRemove

on isolateTool pWhich
   lock screen
   disableTools
   toolEnable pWhich
   unlock screen
end isolateTool

on enableTools
   lock screen
   repeat for each item tItem in "widget,classic,graphic,graphictools,paint"
      groupDisable tItem, false
   end repeat
   toolEnable "com.livecode.tool.Browse" 
   toolEnable "com.livecode.tool.Pointer"
   unlock screen
end enableTools

on disableTools
   lock screen
   repeat for each item tItem in "widget,classic,graphic,graphictools,paint"
      groupDisable tItem, true
   end repeat
   toolDisable "com.livecode.tool.Browse" 
   toolDisable "com.livecode.tool.Pointer"
   unlock screen
end disableTools

on groupDisable pWhich, pDisable
   lock screen
   local tTools
   switch pWhich
      case "widget"
         put revIDEWidgets() into tTools
         break
      case "classic"
         put revIDEClassicControls() into tTools
         break
      case "graphic"
         put revIDEGraphics() into tTools
         break 
      case "graphictools"
         put revIDEGraphicTools() into tTools
         break 
      case "paint"
         put revIDEPaintTools() into tTools
         break
   end switch
   
   repeat for each key tKey in tTools
      if pDisable then
         toolDisable tKey
      else
         toolEnable tKey
      end if
   end repeat
   unlock screen
end groupDisable

on toolDisable pWhich
   local tIsButton
   if there is a button pWhich of me  then
      put true into tIsButton
   else if there is a widget pWhich of me then
      put false into tIsButton
   else
      exit toolDisable
   end if
   
   if tIsButton then
      set the coloroverlay["opacity"] of button pWhich of me to "90"
      set the coloroverlay["color"] of  button pWhich of me to "255,255,255"
      set the cDisabled of button pWhich of me to true
      disable button pWhich of me
   else
      set the cDisabled of widget pWhich of me to true
      set the foregroundColor of widget pWhich of me to 200,200,200
   end if
end toolDisable

on toolEnable pWhich
   local tIsButton
   if there is a button pWhich of me  then
      put true into tIsButton
   else if there is a widget pWhich of me then
      put false into tIsButton
   else if tmIsModern() then
      -- OXT-Beyond: the modern look hides a section by leaving it out,
      -- so enableTools meets the tools of a hidden one
      exit toolEnable
   else
      throw "Invalid tool type" && pWhich
   end if
   if tIsButton then
      set the coloroverlay of button pWhich of me to empty
      set the cDisabled of button pWhich of me to false
      enable button pWhich of me
   else
      set the cDisabled of widget pWhich of me to false
      set the foregroundColor of widget pWhich of me to 100,100,100
   end if
end toolEnable

function absoluteRectOfObject pObject
   local tRect, tTool
   put toolObjectName(pObject) into tTool
   
   if there is a button tTool of me then
      put the rect of button tTool into tRect
   else if there is a widget tTool of me then
      put the rect of widget tTool into tRect
   end if
   return revIDERelativeRectToAbsolute(tRect, me)
end absoluteRectOfObject

on highlightObject pObject
   local tTool
   put toolObjectName(pObject) into tTool
   isolateTool tTool
end highlightObject

function toolObjectName pTool
   local tTool
   switch pTool
      case "Run Mode"
         put "com.livecode.tool.Browse" into tTool
         break
      case "Edit Mode"
         put "com.livecode.tool.Pointer" into tTool
         break
      case "Create Data Grid"
         put "com.livecode.interface.classic.DataGrid" into tTool
         break
      case "Create Label Field"
         put "com.livecode.interface.classic.LabelField" into tTool
         break
      case "Create Button"
         put "com.livecode.interface.classic.Button" into tTool
         break
      case "Create Text Area"
         put "com.livecode.interface.classic.TextArea" into tTool
         break
      case "Create Field"
         put "com.livecode.interface.classic.Field" into tTool
         break
      case "Create Combo Box"
         put "com.livecode.interface.classic.ComboBox" into tTool
         break
      case "Create Option Menu"
         put "com.livecode.interface.classic.OptionMenu" into tTool
         break
      case "Create Popup Menu"
         put "com.livecode.interface.classic.PopupMenu" into tTool
         break
      case "Create Radio Button"
         put "com.livecode.interface.classic.RadioButton" into tTool
         break
      case "Create Image"
         put "com.livecode.interface.classic.Image" into tTool
         break
      case "Create Rectangle Button"
         put "com.livecode.interface.classic.RectangleButton" into tTool
         break
      case "Create Slider"
         put "com.livecode.interface.classic.Slider" into tTool
         break
      case "Create Default Button"
         put "com.livecode.interface.classic.DefaultButton" into tTool
         break
      case "Create Scrollbar"
         put "com.livecode.interface.classic.Scrollbar" into tTool
         break
      case "Create Little Arrows"
         put "com.livecode.interface.classic.LittleArrows" into tTool
         break
      case "Create Tab Panel"
         put "com.livecode.interface.classic.TabPanel" into tTool
         break
      case "Create Checkbox"
         put "com.livecode.interface.classic.Checkbox" into tTool
         break
      case "Create Pulldown Menu"
         put "com.livecode.interface.classic.PulldownMenu" into tTool
         break
      case "Create Player"
         put "com.livecode.interface.classic.Player" into tTool
         break
      case "Create Table Field"
         put "com.livecode.interface.classic.TableField" into tTool
         break
      case "Create List Field"
         put "com.livecode.interface.classic.ListField" into tTool
         break
      case "Create Progress Bar"
         put "com.livecode.interface.classic.ProgressBar" into tTool
         break
      case "Create Regular Graphic"
         put "com.livecode.interface.classic.RegularGraphic" into tTool
         break
      case "Create Oval Graphic"
         put "com.livecode.interface.classic.OvalGraphic" into tTool
         break
      case "Create Round Rect Graphic"
         put "com.livecode.interface.classic.RoundRectGraphic" into tTool
         break
      case "Create Rectangle Graphic"
         put "com.livecode.interface.classic.RectangleGraphic" into tTool
         break
      case "Create Line Graphic"
         put "com.livecode.interface.classic.LineGraphic" into tTool
         break
      default
         # Try and resolve as a reference to a widget creation tool
         if word 1 of pTool is "Create" then
            return word 2 of pTool
         end if
   end switch
   return tTool
end toolObjectName

local sToolColors, sLineSizes, sBrushes, sPolygon, sPolygonSides

on revToolsOptionClicked pButton, pTarget
   local tNewCol, tSelObj
   local tToolName, tSection
   put the cToolName of the target into tToolName
   put segment 1 of tToolName into tSection
   
   switch tToolName
      case "paint fill color tool"
      case "paint line color tool"
         # Popup the system color dialog (this for the paint, not graphics)
         answer color with sToolColors[tToolName] -- this pops up the system colour select dialog
         -- richmond had talked about possibly replacing this with the old "revcolorchooser.rev"
         if the result is not "Cancel" then
            put it into sToolColors[tToolName]
            # We use a color overlay with the multiply blend mode
            # to just change the white part of the icon to the target color
            set the colorOverlay["color"] of pTarget to sToolColors[tToolName]
            set the colorOverlay["blendMode"] of pTarget to "multiply"
         end if
         break
      case "graphic fill color tool"
      case "graphic line color tool"
         # Popup the system color dialog (this for graphics, not paint)
         answer color with sToolColors[tToolName] -- this pops up the system colour select dialog
         -- richmond had talked about possibly replacing this with the old "revcolorchooser.rev"
         if the result is not "Cancel" then
            if tToolName is "graphic line color tool" then set the tNewGraphicLineCol of this card to it
            if tToolName is "graphic fill color tool" then set the tNewGraphicFillCol of this card to it
            put it into tNewCol
            put it into sToolColors[tToolName]
            # We use a color overlay with the multiply blend mode
            # to just change the white part of the icon to the target color
            set the colorOverlay["color"] of pTarget to sToolColors[tToolName]
            set the colorOverlay["blendMode"] of pTarget to "multiply"
            -- now check if there's a selection or not
            put the selectedObject into tSelObj
            if tSelObj is empty then
               -- no selected object
               revToolsConfigureTemplateGraphicProperties
            else
               -- we have a selection
               if word 1 of tSelObj is "graphic" then -- make sure it's a graphic
                  -- put tSelObj into cd fld "debug" of stack "untitled 1" -- debug
                  if tToolName is "graphic line color tool" then
                     -- we are setting line colour
                     put "set the foregroundColor of " & tSelObj & " to " & tNewCol into tLineColCmd
                     --put tLineColCmd into cd fld "debug" of stack "untitled 1" -- debug out
                     do tLineColCmd
                  end if
                  if tToolName is "graphic fill color tool" then
                     -- we are setting fill colour
                     put "set the backgroundColor of " & tSelObj & " to " & tNewCol into tLineColCmd
                     --put tLineColCmd into cd fld "debug" of stack "untitled 1" -- debug out
                     do tLineColCmd
                  end if
                  --
               end if
            end if
            --
         end if
         break
      case "paint line size tool"
      case "graphic line size tool"
         revToolsPopupLineSizeMenu tToolName
         break
      case "paint polygon shape tool"
         revToolsPopupPolygonMenu tToolName
         break
      case "paint polygon sides tool"
         revToolsPopupPolygonSidesMenu tToolName
         break
      case "paint polygon radius tool"
         revToolsPopupRadiusMenu tToolName
         break
      case "paint brush pattern tool"
         local tBrush, tTool
         put the tool into tTool
         switch tTool
            case "eraser tool"
               put the eraser into tBrush
               break
            case "spray tool"
               put the spray into tBrush
               break
            case "brush tool"
               put the brush into tBrush
               break
         end switch
         # revBrushpopup presents the brush image options
         set the cBrushShape of stack "revBrushpopup" to tBrush
         set the foregroundColor of graphic "marquee" of card 1 of stack "revBrushPopup" to the cToolSelectorColor of stack "revPreferences"
         modal stack "revBrushpopup" -- this doesn't work on linux
         put the cBrushShape of stack "revBrushpopup" into sBrushes[tTool]
         break
   end switch
   
   if tSection is "graphic" then
      revToolsConfigureTemplateGraphicProperties
   else if tSection is "paint" then
      revToolsConfigurePaint
   end if
end revToolsOptionClicked

-- tperry 23-4-24 (this is to fix a bug where brush size doesn't stick)
on reAffirmBrushChoice
   local tBrushSizeToSet
   put the cBrushShape of stack "revBrushpopup" into tBrushSizeToSet
   if tBrushSizeToSet is empty then put "1" into tBrushSizeToSet
   if isNumber(tBrushSizeToSet) is false then put "1" into tBrushSizeToSet
   --
   -- make sure the cursor gets set properly!
   -- (done with a mousemove handler in the "brushes card" of stack "revBrushPopup")
   set the penWidth to tBrushSizeToSet
   set the brush to tBrushSizeToSet
end reAffirmBrushChoice


local sPicksA
on menuPick pWhich
   -- don't need this, so deleted. (tperry 25-4-24)
   -- OXT-Beyond: the modern look's options menu
   if the short name of the target is "tmMenu" and tmIsModern() then
      -- (once the popup has closed and the click that opened it is over:
      -- a section turned on or off, or the classic look, makes the palette
      -- again, which deletes this menu and its button while the engine is
      -- still in them, and on Windows the palette came out empty)
      send "tmMenuPick pWhich" to me in 0 milliseconds
   end if
end menuPick

-- OXT-Beyond: the modern look scrolls with the wheel, and its filter
-- clears with Escape; the classic look passes every key
on rawKeyDown pKey
   if tmIsModern() then
      switch pKey
         case 65308
            tmScrollBy kTmWheel
            exit rawKeyDown
         case 65309
            tmScrollBy -kTmWheel
            exit rawKeyDown
         case 65307
            if the short name of the target is "tmFilter" then
               tmSetFilter empty
               exit rawKeyDown
            end if
            break
      end switch
   end if
   pass rawKeyDown
end rawKeyDown

-- OXT-Beyond: the modern look's filter follows what is typed in it
on rawKeyUp pKey
   if tmIsModern() and the short name of the target is "tmFilter" then
      tmSetFilter the text of the target
   end if
   pass rawKeyUp
end rawKeyUp

on textChanged
   if tmIsModern() and the short name of the target is "tmFilter" then
      tmSetFilter the text of the target
   end if
   pass textChanged
end textChanged

private command setChecked pTarget, pChecked
   
   local tText
   put the text of pTarget into tText
   replace "!c" with empty in tText
   put "!c" before line lineOffset(pChecked,tText) of tText
   set the text of pTarget to tText
   
end setChecked

constant kLineSizeMenu = "None\n1\n2\n3\n4\n6\n8\n10\n-\nOther..."
constant kPolygonSidesMenu = "3\n4\n5\n6\n7\n8\n9\n10\n-\nOther..."
constant kPolygonRadiusMenu = "0\n2\n4\n6\n8\n10\n12\n14\n16\n-\nOther..."

on revToolsPopupLineSizeMenu pTarget
   set the cChosenTool of this card to pTarget -- store tool in card props
   if there is a fld "debug" of stack "untitled 1" then
      put pTarget into cd fld "debug" of stack "Untitled 1"
   end if
   revToolsPopupMenu "lineSizeMenu", pTarget, kLineSizeMenu, 1
end revToolsPopupLineSizeMenu

on revToolsPopupPolygonMenu pTarget
   if there is a fld "debug" of stack "untitled 1" then
      put pTarget into cd fld "debug" of stack "Untitled 1"
   end if
   revToolsPopupMenu "polygonMenu", pTarget, kPolygonMenu, "Line Tool"
end revToolsPopupPolygonMenu

on revToolsPopupPolygonSidesMenu pTarget
   if there is a fld "debug" of stack "untitled 1" then
      put pTarget into cd fld "debug" of stack "Untitled 1"
   end if
   revToolsPopupMenu "polygonSidesMenu", pTarget, kPolygonSidesMenu, 4
end revToolsPopupPolygonSidesMenu

-- restoring the ability to set a radius on the roundRect paint tool
on revToolsPopupRadiusMenu pTarget
   if there is a fld "debug" of stack "untitled 1" then
      put pTarget into cd fld "debug" of stack "Untitled 1"
   end if
   set the cChosenTool of this card to pTarget -- store tool in card props
   revToolsPopupMenu "polygonRadiusMenu", pTarget, kPolygonRadiusMenu, 4
end revToolsPopupRadiusMenu

# Generic popup menu creation
on revToolsPopupMenu pButtonName, pTool, pMenuText, pDefault
   local tChosenPopupLine, tPopupItems
   -- tperry, rewriting all this 24-4-24
   
   local tLongID
   if there is a button pButtonName of me then delete button pButtonName of me -- delete the menu if it exists (tperry)
   if there is not a button pButtonName of me then
      set the style of the templatebutton to "menu"
      set the menumode of the templatebutton to "popup"
      set the visible of the templatebutton to false
      local tText
      put pMenuText into tText
      replace "\n" with return in tText
      create button pButtonName
      set the rect of it to -10,-10,-5,-5
      set the text of button pButtonName to tText
      reset the templatebutton
   end if
   
   -- conditional script setting
   set the script of button pButtonName of me to ¬
   "on menuPick" & return &¬
   "put the menuhistory of me into tChosenOption" & return &¬
   "--put tChosenOption" & return &¬
   "set the cPopupBtnName of this card to the short name of me" & return & ¬
   "set the cPopupBtnID of this card to the ID of me" & return & ¬
   "set the cChosenPopupLine of this card to tChosenOption" & QUOTE & return &¬
   "set the cChosenPopupItem of this card to (line tChosenOption of the text of me)" & QUOTE & return &¬
   "send hApplyThePopupSelection to stack " & QUOTE & "revTools" & QUOTE & return &¬
   "end menuPick"
   
   put the long id of button pButtonName of me into tLongID
   set the cName of tLongID to pTool
   put the cChosenPopupItem of this card into tChosenOption
   put the cChosenPopupLine of this card into tChosenPopupLine
   put the text of btn pButtonName into tPopupItems
   
   
   -- I've left the checkmarks out on purpose, (as I don't like them). Could put them back in if people ask
   --put "!c" & line tChosenPopupLine of tPopupItems into line tChosenPopupLine of tPopupItems
   --set the text of btn pButtonName to tPopupItems
   
   popup tLongID
end revToolsPopupMenu

on hApplyThePopupSelection
   local tPopupBtnName, tPopupBtnID, tChosenPopupLine, tChosenPopupItem, tChosenTool, tSelObj, tLineCmd, tPolySidesToSet, tRRectRadiusToSet
   -- actually apply what the user has chosen in the popup menu (tperry 25-4-24)
   put the cPopupBtnName of this card into tPopupBtnName
   put the cPopupBtnID of this card into tPopupBtnID
   put the cChosenPopupLine of this card into tChosenPopupLine
   put the cChosenPopupItem of this card into tChosenPopupItem
   put the cChosenTool of this card into tChosenTool
   replace "!c" with "" in tPopupBtnID
   replace "!c" with "" in tChosenPopupLine
   replace "!c" with "" in tChosenPopupItem
   -- output a debug
   -- make a new stack, called "untitled 1" and place a field called "debug" on it to see the following output
   if there is a fld "debug" of stack "untitled 1" then
      put "name: " & tPopupBtnName & return & tPopupBtnID & return & tChosenPopupLine & return & tChosenPopupItem & return & "Tool: " & tChosenTool into fld "debug" of stack "untitled 1"
      if the shiftkey is down then
         answer "name: " & tPopupBtnName & return & tPopupBtnID & return & tChosenPopupLine & return & tChosenPopupItem & return & "Tool: " & tChosenTool into fld "debug" of stack "untitled 1"
      end if
   end if
   -- choose the tool in the polygon menu
   if tChosenPopupItem is "Rectangle Tool" then
      choose Rectangle Tool
      exit hApplyThePopupSelection
   end if
   if tChosenPopupItem is "Rounded Rectangle Tool" then
      choose Rounded Rectangle Tool
      exit hApplyThePopupSelection
   end if
   if tChosenPopupItem is "Oval Tool" then
      choose Oval Tool
      exit hApplyThePopupSelection
   end if
   if tChosenPopupItem is "Regular Polygon Tool" then
      choose Regular Polygon Tool
      exit hApplyThePopupSelection
   end if
   if tChosenPopupItem is "Polygon Tool" then
      choose Polygon Tool
      exit hApplyThePopupSelection
   end if
   if tChosenPopupItem is "Line Tool" then
      choose Line Tool
      exit hApplyThePopupSelection
   end if
   if tChosenTool is "paint line size tool" then
      -- set line size for paint objects
      put tChosenPopupItem into tLineSizeToSet
      if tLineSizeToSet is "none" then put "0" into tLineSizeToSet
      if tLineSizeToSet contains "other" then
         ask "Please specify line size:" with the lineSize
         put it into tInputCheck
         if isNumber(tInputCheck) is false then exit hApplyThePopupSelection -- not a number!
         if tInputCheck > 32767 then exit hApplyThePopupSelection -- larger than maximum allowed value
         if tInputCheck < 0 then exit hApplyThePopupSelection -- smaller than minimum allowed value
         put tInputCheck into tLineSizeToSet
      end if
      set the tNewPaintLineSize of this card to tLineSizeToSet
      set the lineSize to tLineSizeToSet
      exit hApplyThePopupSelection
   end if
   if tChosenTool is "graphic line size tool" then
      -- we apply the line size to vector graphics
      put tChosenPopupItem into tLineSizeToSet
      if tLineSizeToSet contains "other" then
         ask "Please specify line size:" with the lineSize
         put it into tInputCheck
         if isNumber(tInputCheck) is false then exit hApplyThePopupSelection -- not a number!
         if tInputCheck > 32767 then exit hApplyThePopupSelection -- larger than maximum allowed value
         if tInputCheck < 0 then exit hApplyThePopupSelection -- smaller than minimum allowed value
         put tInputCheck into tLineSizeToSet
      end if
      -- now we check for any selected graphics to apply line size to
      put the selectedObject into tSelObj
      if tSelObj is empty then
         -- no selected object
         put false into cLineConErrors -- test for errors
         if isNumber(tLineSizeToSet) is false then put true into cLineConErrors -- not a number!
         if tLineSizeToSet < 0 then put true into cLineConErrors -- smaller than minimum allowed value
         if cLineConErrors is true then put "1" into tLineSizeToSet -- set default if was invalid
         set the tNewGraphicLineSize of card 1 of stack "revTools" to tLineSizeToSet
      else
         put false into cLineConErrors -- test for errors
         if isNumber(tLineSizeToSet) is false then put true into cLineConErrors -- not a number!
         if tLineSizeToSet < 0 then put true into cLineConErrors -- smaller than minimum allowed value
         if cLineConErrors is true then put "1" into tLineSizeToSet -- set default if was invalid
         put "set the linesize of " & tSelObj & " to " & tLineSizeToSet into tLineCmd
         -- put tLineCmd into cd fld "debug" of stack "untitled 1" -- debug out
         do tLineCmd
      end if
      -- see handler revToolsConfigureTemplateGraphicProperties
   end if
   if tPopupBtnName is "polygonSidesMenu" then
      -- we set polygon sides here (min 3)
      put tChosenPopupItem into tPolySidesToSet
      if tPolySidesToSet contains "other" then
         ask "Please specify number of polygon sides:" with the polySides
         put it into tInputCheck
         if isNumber(tInputCheck) is false then exit hApplyThePopupSelection -- not a number!
         if tInputCheck > 1000 then exit hApplyThePopupSelection -- larger than maximum allowed value
         if tInputCheck < 3 then exit hApplyThePopupSelection -- smaller than minimum allowed value
         put tInputCheck into tPolySidesToSet
      end if
      -- tperry 13-8-24 - fix bug setting correct number of polygon sides
      set the polySides to tPolySidesToSet
      repeat 2
         choose regular polygon tool
         set the polySides to tPolySidesToSet
      end repeat
      set the tPassVar of this stack to tPolySidesToSet
      send tDelayedPolysides to me in 3 ticks
   end if
   -- here we set radius of roundrect paint tool (tperry 14-8-2024)
   if tPopupBtnName contains "RadiusMenu" then
      -- we set roundRect radius here (for paint tool)
      put tChosenPopupItem into tRRectRadiusToSet
      if tRRectRadiusToSet contains "other" then
         ask "Please specify radius in pixels (max 400):" with the roundRadius
         put it into tInputCheck
         if isNumber(tInputCheck) is false then exit hApplyThePopupSelection -- not a number!
         if tInputCheck > 400 then exit hApplyThePopupSelection -- larger than maximum allowed value
         if tInputCheck < 3 then exit hApplyThePopupSelection -- smaller than minimum allowed value
         put tInputCheck into tRRectRadiusToSet
      end if
      repeat 2
         choose rounded rectangle tool
         set the roundRadius to tRRectRadiusToSet
      end repeat
   end if
end hApplyThePopupSelection

on revToolsConfigureTemplateGraphic pStyle, pName
   # Make sure the template graphic has the properties selected in the tools palette
   --reset the templategraphic
   if pStyle is not empty then
      set the style of the templategraphic to pStyle
   end if
   if pName is not empty then
      set the name of the templategraphic to pName
   end if
   revToolsConfigureTemplateGraphicProperties
end revToolsConfigureTemplateGraphic

on revToolsConfigureTemplateGraphicProperties
   local tLineSizeToSet, tLineColToSet, tFillColToSet
   -- set properties for unselected template graphics
   put the tNewGraphicLineSize of card 1 of stack "revTools" into tLineSizeToSet
   if tLineSizeToSet is "" then put "1" into tLineSizeToSet -- set default to 1 if not set
   set the lineSize of the templategraphic to tLineSizeToSet
   
   put the tNewGraphicLineCol of card 1 of stack "revTools" into tLineColToSet
   if tLineColToSet is "" then put "175,175,175" into tLineColToSet -- set default to neutral grey
   set the foregroundColor of the templategraphic to tLineColToSet
   
   put the tNewGraphicFillCol of card 1 of stack "revTools" into tFillColToSet
   if tFillColToSet is "" then put "120,120,120" into tFillColToSet -- set default to light grey
   set the backgroundColor of the templategraphic to tFillColToSet
   
   -- we are assuming it should be filled
   set the opaque of the templategraphic to true
end revToolsConfigureTemplateGraphicProperties

on revToolsConfigurePaint
   # Make sure the paint properties are those selected in the tools palette
   set the penColor to sToolColors["paint line color tool"]
   set the brushColor to sToolColors["paint fill color tool"]
   set the polysides to sPolygonSides["paint polygon shape tool"] -- tperry 24-4-24 (fixed)
   
   local tTool
   put the tool into tTool
   if there is a fld "debug" of stack "untitled 1" then put tTool into fld "debug" of stack "untitled 1"
   if sBrushes[tTool] is not empty then
      switch tTool
         case "eraser tool"
            set the eraser to sBrushes[tTool]
            break
         case "spray tool"
            set the spray to sBrushes[tTool]
            break
         case "brush tool"
            set the brush to sBrushes[tTool]
            break
      end switch      
   end if
end revToolsConfigurePaint

on revToolsConfigurePolygon pTool
   if the tool is "regular polygon tool" and sPolygonSides[pTool] is not empty then
      set the polysides to sPolygonSides[pTool]
   end if
   revToolsConfigurePaint
end revToolsConfigurePolygon

on moveStack
   ideSetWindowBoundingRect
   pass moveStack
end moveStack

function tPopulateWithScript tNewObject
   local tNewObjectStyle, tShortScriptFN, tNewObjectType, tScriptData
   set the itemdelimiter to "/"
   put "" into tNewObjectStyle
   put "" into tShortScriptFN
   delete the last item of tToolsPath
   -- conditional, depending on what is added
   put word 1 of tNewObject into tNewObjectType
   if tNewObjectType is "button" then -- work out what the script snippet path would be
      put "put the style of " & tNewObject & " into tNewObjectStyle" into tStyleFind
      do tStyleFind
      if word 1 of the short name of tNewObject is "option" then put "optionmenu" into tNewObjectStyle
      if word 1 of the short name of tNewObject is "pulldown" then put "pulldownmenu" into tNewObjectStyle
      if word 1 of the short name of tNewObject is "combobox" then put "combobox" into tNewObjectStyle
      put tNewObjectStyle & "_" & tNewObjectType into tShortScriptFN
   end if
   if tNewObjectType is "field" then -- work out what the script snippet path would be
      put "put word 1 of the short name of " & tNewObject & " into tNewObjectStyle" into tStyleFind
      do tStyleFind
      if the vScrollbar of tNewObject is true then 
         put "scrollingfield" into tNewObjectStyle
         if the lockText of tNewObject is true then
            put "scrollinglistfield" into tNewObjectStyle
            if word 1 of the short name of tNewObject is "table" then put "table" into tNewObjectStyle
         end if
      end if
      put tNewObjectStyle & "_" & tNewObjectType into tShortScriptFN
   end if
   if tNewObject contains "group" then
      put word 1 of the short name of  tNewObject  into tNewObjectStyle
      if tNewObjectStyle contains "datagrid" then put  "datagrid" & "_" & tNewObjectType into tShortScriptFN
   end if
   if tNewObjectType is "scrollbar" then -- scrollbars
      put word 1 of the short name of tNewObject & "_" & tNewObjectType into tShortScriptFN
   end if
   if word 1 of tNewObject is "image" then put "image"  into tShortScriptFN
   if word 1 of tNewObject is "player" then exit tPopulateWithScript -- player is broken as far as I'm concerned
   if word 1 of tNewObject is "graphic" then 
      put "graphic"  into tShortScriptFN
      send mouseup to tNewObject in 5 ticks -- send the mouseup message to the new graphic, but give it a few moments for the graphic to have it's script populated.
   end if
   
   put toLower(tShortScriptFN) into tShortScriptFN -- make sure it's always lowercase, as MacOS and Linux are case sensitive File systems
   -- set the script
   -- changed this, so instead of loading from files, it loads from stored custom properties instead (tperry 17-4-24)
   put the tShortScriptFN of btn "prePopulateScripts" of cd "Dictionary" of stack "revPreferencesGUI" into tScriptData
   if tScriptData is not "" then
      set the script of  tNewObject to tScriptData
   else
      -- snippet does not exist
      put "please create a snippet for: '" & tLongScriptFN & "'" -- note to user, for what snippet is missing
   end if
end tPopulateWithScript

function hCreateSuitableImage tTool
   local tTheCurrentStackName, tCardID, tImgCount, tNewPaintName, tSuitableImageSetup
   -- bug found (tperry, richmond62, & micmac 22-4-24)
   --put "the tool is: " & tTool -- debug (tperry 22-4-24)
   put the short name of the topStack into tTheCurrentStackName
   -- OXT-Beyond: with none of the user's stacks open, the front stack is one
   -- of the IDE's own (the menu bar), and an image made there was a script
   -- error that nobody saw. The tool is chosen all the same, and the first
   -- stroke on a card with no image makes one, as the engine always did.
   if revIDEStackNameIsIDEStack(tTheCurrentStackName) then
      set the tNewImgCmd of stack "revTools" to ""
      return true
   end if
   put the last word of the currentcard of stack tTheCurrentStackName into tCardID
   put the number of images of card id tCardID of stack tTheCurrentStackName into tImgCount
   put "suitable-paintimage" into tNewPaintName
   --
   if there is an image (tNewPaintName) of card id tCardID of stack tTheCurrentStackName then
      set the tNewImgCmd of stack "revTools" to ""
      return true
      exit hCreateSuitableImage
   else
      -- no suitable images on the card
      put "create image " & QUOTE & (tNewPaintName) & QUOTE & " in card id " & tCardID & " of stack " & QUOTE & tTheCurrentStackName & QUOTE into tSuitableImageSetup
      set the tNewImgCmd of stack "revTools" to tSuitableImageSetup
      return false
   end if
end hCreateSuitableImage

on tDoImgCmd -- handler to actually create the paint image we are missing (tperry 22-4-24)
   local tImgName, tImgID, tImgStack
   if tImgCmd is true then exit tDoImgCmd
   if the tNewImgCmd of stack "revTools" is "" then exit tDoImgCmd
   put the tNewImgCmd of stack "revTools" into tImgCmd
   do tImgCmd
   replace QUOTE with return in tImgCmd
   delete line 1 of tImgCmd
   put word 4 of line 2 of tImgCmd into line 2 of tImgCmd
   -- 
   put line 1 of tImgCmd into tImgName
   put line 2 of tImgCmd into tImgID
   put line 3 of tImgCmd into tImgStack
   --
   set the rect of image tImgName of card id tImgID of stack tImgStack to 0,0,the width of stack tImgStack, the height of stack tImgStack
   set the layer of image tImgName of card id tImgID of stack tImgStack to bottom -- just to make sure it doesn't obscure any buttons (tperry 23-4-24)
end tDoImgCmd


on initPaintCol
   -- default paint colours for when the IDE starts
   put 150,150,150 into sToolColors["paint fill color tool"]
   put 150,150,150 into sToolColors["paint line color tool"]
end initPaintCol


on tAdjWdRounding theStack
   local tRectsList, sMatchStack, tWdGrp, tCount, tDragScript, tLabelTitle, tWdID, tCustomWDImage
   if theStack is empty then exit tAdjWdRounding
   set the itemdelimiter to ","
   put "visArea,knockoutArea" into tRectsList -- specify rectangle graphics I want to make
   put theStack into sMatchStack -- this is the stack we are interested in
   if there is a stack sMatchStack then 
      put "_wdshape_" into tWdGrp
      if not(there is a group tWdGrp of cd 1 of stack sMatchStack) then create group tWdGrp in cd 1 of stack sMatchStack
      put 0 into tCount
      repeat the number of items in tRectsList -- make the rectangle graphics specified above
         add 1 to tCount
         put item tCount of tRectsList into tGra
         if not (there is a graphic tGra of group tWdGrp of card 1 of stack sMatchStack) then create graphic tGra in group tWdGrp of card 1 of stack sMatchStack -- ensure it exists, now set props
         set the opaque of graphic tGra of group tWdGrp of cd 1 of stack sMatchStack to true
         set the antialiased of graphic tGra of group tWdGrp of cd 1 of stack sMatchStack to false
         set the lineSize of graphic tGra of group tWdGrp of cd 1 of stack sMatchStack to 0
         set the backgroundcolor of graphic tGra of group tWdGrp of cd 1 of stack sMatchStack to none
         set the width of graphic tGra of group tWdGrp of cd 1 of stack sMatchStack to the width of stack sMatchStack
         set the height of graphic tGra of group tWdGrp of cd 1 of stack sMatchStack to the height of stack sMatchStack
         set the top of graphic tGra of group tWdGrp of cd 1 of stack sMatchStack to 0
         set the left of graphic tGra of group tWdGrp of cd 1 of stack sMatchStack to 0
         set the style of graphic tGra of group tWdGrp of cd 1 of stack sMatchStack to "roundRect"
         set the roundRadius of graphic tGra of group tWdGrp of cd 1 of stack sMatchStack to 14
      end repeat
      -- set properties of the group
      set the layer of group tWdGrp of cd 1 of stack sMatchStack to top
      set the margins of group tWdGrp of cd 1 of stack sMatchStack to 0
      set the topleft of group tWdGrp of cd 1 of stack sMatchStack to 0,0
      --
      set the decorations of stack sMatchStack to none -- now hide the normal window decorations
      --set the top of stack sMatchStack to the bottom of stack "revMenubar" +4 -- keep stack anchored to bottom of revmenubar
      -- we need to provide a way for the window to be dragged now, so prepare the drag script
      put "local sgDragging, sgLeftOffset, sgTopOffset" & return & "on mousedown" & return & "put item 1 of the mouseLoc into sgLeftOffset" & return & ¬
      "put item 2 of the mouseLoc into sgTopOffset" & return & "put true into sgDragging" & return &  ¬
      "if not (the pendingmessages contains " & QUOTE & "tDragMove" & QUOTE & ") then send tDragMove to me in 1 millisecond" & return &¬
      "end mousedown" & return & ¬ 
      "on tDragMove" & return & "lock screen" & return & "if sgDragging is true then" & return & "set the left of this stack to item 1 of globalloc(the mouseLoc) - sgLeftOffset" & return &¬
      "set the top of this stack to item 2 of globalloc(the mouseLoc) - sgTopOffset " & return & "end if"  & return & "unlock screen" & return & "if the mouse is up then" & return & ¬
      "put false into sgDragging" & return & "else" & return & "send tDragMove to me in 1 millisecond" & return & "end if" & return & "end tDragMove" into tDragScript
      -- now make the button that allows the drag
      if not (there  is a button "test-drag" of group tWdGrp of cd 1 of stack sMatchStack) then create button "test-drag" in group tWdGrp of cd 1 of stack sMatchStack
      -- set props of drag button
      set the autohilite of button "test-drag" of group tWdGrp of cd 1 of stack sMatchStack to false
      set the script of button "test-drag" of group tWdGrp of cd 1 of stack sMatchStack to tDragScript
      set the opaque of btn "test-drag"  of group tWdGrp of cd 1 of stack sMatchStack to false
      set the style of btn "test-drag"  of group tWdGrp of cd 1 of stack sMatchStack to "transparent"
      set the threeD of btn "test-drag"  of group tWdGrp of cd 1 of stack sMatchStack to false
      set the showBorder of btn "test-drag"  of group tWdGrp of cd 1 of stack sMatchStack to false
      set the borderWidth of btn "test-drag"  of group tWdGrp of cd 1 of stack sMatchStack to 0
      put theStack into tLabelTitle
      if char 1 to 3 of tLabelTitle is "rev" then delete char 1 to 3 of tLabelTitle
      set the label of btn "test-drag"  of group tWdGrp of cd 1 of stack sMatchStack to tLabelTitle
      set the width of btn "test-drag" of group tWdGrp of cd 1 of stack sMatchStack to the width of stack sMatchStack - 50
      if there is a widget "header_background" of cd 1 of stack sMatchStack then set the height of btn "test-drag" of group tWdGrp of cd 1 of stack sMatchStack to the height of widget "header_background" of cd 1 of stack sMatchStack
      set the top of btn "test-drag" of group tWdGrp of cd 1 of stack sMatchStack to 0
      set the left of btn "test-drag" of group tWdGrp of cd 1 of stack sMatchStack to 0
      set the script of btn "test-drag" of group tWdGrp of cd 1 of stack sMatchStack to tDragScript
      set the textSize of btn "test-drag" of group tWdGrp of cd 1 of stack sMatchStack to 12
      set the textAlign of btn "test-drag" of group tWdGrp of cd 1 of stack sMatchStack to left
      -- now we set the window shape
      put the windowshape of this stack into tWdID
      if tWDID is "0" then
         -- set to custom shape
         put "_maskholder_" into tCustomWDImage
         if not (there is an image tCustomWDImage of cd 1 of stack sMatchStack) then create image tCustomWDImage in card 1 of stack sMatchStack
         hide image tCustomWDImage of cd 1 of stack sMatchStack
         export snapshot from group tWdGrp of cd 1 of stack sMatchStack to image tCustomWDImage of cd 1 of this stack as png -- with mask
         set the windowShape of stack sMatchStack to (the ID of image tCustomWDImage of cd 1 of this stack)
         put 0 into tCount
         repeat the number of items in tRectsList -- now we clean up our rects
            add 1 to tCount
            put item tCount of tRectsList into tGra
            if there is a graphic tGra of group tWdGrp of card 1 of stack sMatchStack then hide graphic tGra of group tWdGrp of card 1 of stack sMatchStack
         end repeat
      else
         -- window is already a custom shape (?)
      end if
   end if
end tAdjWdRounding


on tDelayedPolysides
   local tPolySidesToSet
   -- we do this for MacOS, because it's being stubborn!
   put the tPassVar of this stack into tPolySidesToSet
   set the polysides to tPolySidesToSet
   set the tPassVar of this stack to ""
end tDelayedPolysides

on hGenDragStack
   --generate the drag stack
   lock screen
   lock messages
   
   reset the templatestack
   set the name of the templateStack to "revDragControl"
   set the visible of the templateStack to false
   set the backGroundColor of the templateStack to the hiliteColor
   set the decorations of the templateStack to "noShadow"
   set the blendLevel of the templateStack to 25
   set the loc of the templatestack to -500,-500
   
   create invisible stack
   reset the templatestack
   set the defaultStack to "revDragControl"
   --show stack "revDragControl"
   unlock messages
   unlock screen
end hGenDragStack

on hPositionAccentsInTools
   local mycount, myRpt, myAcc
   if the platform contains "mac" then
      put 0 into mycount
      put the number of graphics of stack "revTools" into myRpt
      repeat myRpt
         add 1 to mycount
         if the short name of graphic mycount of stack "revTools" contains "com.livecode.interface.classic" then
            put the short name of graphic mycount of stack "revTools" & return after myaccBtnNames
         end if
      end repeat
      filter lines of myaccBtnNames without empty
      put 0 into mycount
      repeat the number of lines of myaccBtnNames
         add 1 to mycount
         put line mycount of myaccBtnNames into myAcc
         set the layer of graphic myAcc of stack "revTools" to top
         -----------------------------------------
         -- conditional adjustment (for each one!)
         -----------------------------------------
         if myAcc contains "classic.checkbox" then
            set the width of graphic myAcc of stack "revTools" to 14
            set the height of graphic myAcc of stack "revTools" to 14
            set the style of graphic myAcc of stack "revTools" to "roundrect"
            set the roundRadius of graphic myAcc of stack "revTools" to 8
            set the layer of graphic myAcc of stack "revTools" to bottom
            set the loc of graphic myAcc of stack "revTools" to the loc of button myAcc of stack "revTools"
         end if
         if myAcc contains "classic.defaultButton" then
            set the width of graphic myAcc of stack "revTools" to 30
            set the height of graphic myAcc of stack "revTools" to 18
            set the style of graphic myAcc of stack "revTools" to "roundrect"
            set the roundRadius of graphic myAcc of stack "revTools" to 8
            set the layer of graphic myAcc of stack "revTools" to bottom
            set the loc of graphic myAcc of stack "revTools" to the loc of button myAcc of stack "revTools"
         end if
         if myAcc contains "classic.radio" then
            set the width of graphic myAcc of stack "revTools" to 16
            set the height of graphic myAcc of stack "revTools" to 16
            set the style of graphic myAcc of stack "revTools" to "oval"
            set the layer of graphic myAcc of stack "revTools" to bottom
            set the loc of graphic myAcc of stack "revTools" to the loc of button myAcc of stack "revTools"
         end if
         if myAcc contains "classic.tabPanel" then
            set the width of graphic myAcc of stack "revTools" to 7
            set the height of graphic myAcc of stack "revTools" to 6
            set the style of graphic myAcc of stack "revTools" to "roundrect"
            set the roundRadius of graphic myAcc of stack "revTools" to 4
            set the layer of graphic myAcc of stack "revTools" to bottom
            set the loc of graphic myAcc of stack "revTools" to the loc of button myAcc of stack "revTools"
            set the top of graphic myAcc of stack "revTools" to the top of graphic myAcc of stack "revTools" -6
            set the right of graphic myAcc of stack "revTools" to the right of graphic myAcc of stack "revTools" +4
         end if
         if myAcc contains "classic.TableField" then
            set the width of graphic myAcc of stack "revTools" to 9
            set the height of graphic myAcc of stack "revTools" to 5
            set the style of graphic myAcc of stack "revTools" to "rectangle"
            set the roundRadius of graphic myAcc of stack "revTools" to 8
            set the layer of graphic myAcc of stack "revTools" to bottom
            set the loc of graphic myAcc of stack "revTools" to the loc of button myAcc of stack "revTools"
            set the top of graphic myAcc of stack "revTools" to the top of graphic myAcc of stack "revTools" -3
            set the left of graphic myAcc of stack "revTools" to the left of graphic myAcc of stack "revTools" -3
         end if
         if myAcc contains "listField" then
            set the width of graphic myAcc of stack "revTools" to 13
            set the height of graphic myAcc of stack "revTools" to 3
            set the style of graphic myAcc of stack "revTools" to "rectangle"
            set the layer of graphic myAcc of stack "revTools" to top
            set the loc of graphic myAcc of stack "revTools" to the loc of button myAcc of stack "revTools"
            set the top of graphic myAcc of stack "revTools" to the top of graphic myAcc of stack "revTools" -4
            set the left of graphic myAcc of stack "revTools" to the left of graphic myAcc of stack "revTools" -6
         end if
         if myAcc contains "datagrid" then
            set the width of graphic myAcc of stack "revTools" to 22
            set the height of graphic myAcc of stack "revTools" to 5
            set the layer of graphic myAcc of stack "revTools" to bottom
            set the loc of graphic myAcc of stack "revTools" to the loc of button myAcc of stack "revTools"
            set the top of graphic myAcc of stack "revTools" to the top of graphic myAcc of stack "revTools" +2
            set the left of graphic myAcc of stack "revTools" to the left of graphic myAcc of stack "revTools" -2
         end if
         if myAcc contains "optionmenu" then
            set the width of graphic myAcc of stack "revTools" to 14
            set the height of graphic myAcc of stack "revTools" to 18
            set the style of graphic myAcc of stack "revTools" to "roundrect"
            set the roundRadius of graphic myAcc of stack "revTools" to 4
            set the layer of graphic myAcc of stack "revTools" to bottom
            set the loc of graphic myAcc of stack "revTools" to the loc of button myAcc of stack "revTools"
            set the top of graphic myAcc of stack "revTools" to the top of graphic myAcc of stack "revTools" +1
            set the right of graphic myAcc of stack "revTools" to the right of graphic myAcc of stack "revTools" +8
         end if
         if myAcc contains "pulldown" then
            set the width of graphic myAcc of stack "revTools" to 12
            set the height of graphic myAcc of stack "revTools" to 13
            set the style of graphic myAcc of stack "revTools" to "roundrect"
            set the roundRadius of graphic myAcc of stack "revTools" to 4
            set the layer of graphic myAcc of stack "revTools" to bottom
            set the loc of graphic myAcc of stack "revTools" to the loc of button myAcc of stack "revTools"
            set the top of graphic myAcc of stack "revTools" to the top of graphic myAcc of stack "revTools" -1
            set the right of graphic myAcc of stack "revTools" to the right of graphic myAcc of stack "revTools" +6
         end if
         if myAcc contains "combobox" then
            set the width of graphic myAcc of stack "revTools" to 17
            set the height of graphic myAcc of stack "revTools" to 19
            set the style of graphic myAcc of stack "revTools" to "roundrect"
            set the roundRadius of graphic myAcc of stack "revTools" to 8
            set the layer of graphic myAcc of stack "revTools" to bottom
            set the loc of graphic myAcc of stack "revTools" to the loc of button myAcc of stack "revTools"
            set the right of graphic myAcc of stack "revTools" to the right of graphic myAcc of stack "revTools" +7
         end if
         if myAcc contains "popup" then
            set the width of graphic myAcc of stack "revTools" to 12
            set the height of graphic myAcc of stack "revTools" to 5
            set the style of graphic myAcc of stack "revTools" to "rectangle"
            set the layer of graphic myAcc of stack "revTools" to bottom
            set the loc of graphic myAcc of stack "revTools" to the loc of button myAcc of stack "revTools"
            set the top of graphic myAcc of stack "revTools" to the top of graphic myAcc of stack "revTools" -1
         end if
         if myAcc contains "progressbar" then
            set the width of graphic myAcc of stack "revTools" to 18
            set the height of graphic myAcc of stack "revTools" to 8
            set the style of graphic myAcc of stack "revTools" to "roundrect"
            set the roundRadius of graphic myAcc of stack "revTools" to 8
            set the layer of graphic myAcc of stack "revTools" to bottom
            set the loc of graphic myAcc of stack "revTools" to the loc of button myAcc of stack "revTools"
            set the left of graphic myAcc of stack "revTools" to the left of graphic myAcc of stack "revTools" -7
         end if
         if myAcc contains "littlearrows" then
            set the width of graphic myAcc of stack "revTools" to 12
            set the height of graphic myAcc of stack "revTools" to 18
            set the style of graphic myAcc of stack "revTools" to "roundrect"
            set the roundRadius of graphic myAcc of stack "revTools" to 8
            set the layer of graphic myAcc of stack "revTools" to bottom
            set the loc of graphic myAcc of stack "revTools" to the loc of button myAcc of stack "revTools"
         end if
         -----------------------------------------
         -- end conditional adjustment
         -----------------------------------------
      end repeat
   end if
end hPositionAccentsInTools



################################################################################
#
# OXT-Beyond: the modern look
#
-- Tools > Modern Tools Palette (the preference revTools_look, "modern",
-- or empty: it is the default) draws this palette in the look of Learn
-- and the About window: a dark header with Run and Edit and a menu, a
-- filter, and the objects and tools in sections that fold, as rounded
-- tiles, with or without their names. The window can be made any size: the tiles fill its width in as
-- many columns as fit, and what does not fit its height scrolls, with the
-- wheel or the slim thumb at its right. A drag on the header moves it and
-- a drag on the corner at its foot sizes it, also where the window has
-- no frame of its own (tToolsFixup), and its size is kept
-- (revTools_modernSize).
--
-- It is the same stack, "revTools", and every control another script can
-- reach keeps its name and its properties: each object or tool is a
-- button named for its type, as "com.livecode.tool.Pointer" or
-- "com.livecode.interface.classic.Button", with the same cType, cTool,
-- cToolName, cStyle, cName and cStatus, in a group of group "contents"
-- named for its section, so the classic mouseDown, mouseDoubleUp,
-- revToolsOptionClicked, isolateTool, toolObjectName and the rest work on
-- it unchanged; group "images" holds the same icons by the same names
-- (Home reads the Browse tool's for a cursor). A widget's SVG icon and a
-- name are drawn below its button, which is transparent, so a click
-- anywhere on a tile is a click on the button. What the classic look
-- adds of its own (the "*" button, the section titles, the macOS accent
-- dots) is taken away while this look is on, and made again by the
-- classic code when it is off. When it is off (revTools_look "classic",
-- which a user who turns it off keeps) nothing of this runs: each
-- classic handler that leads here does so on its first line, only when
-- tmIsModern() is true, and the classic look's own code and settings
-- (revTools_show, revTools_columns) are as they were.
--
-- Run and Edit, the menu, the filter, the folds and some of the controls
-- and tools (tmDrawnIconSvg) are drawn with Lucide's
-- icons (lucide-static 0.469.0), the inside of each icon's <svg>, under
-- Lucide's licence:
--
-- ISC License
--
-- Copyright (c) for portions of Lucide are held by Cole Bemis 2013-2022 as
-- part of Feather (MIT). All other copyright (c) for Lucide are held by
-- Lucide Contributors 2022.
--
-- Permission to use, copy, modify, and/or distribute this software for any
-- purpose with or without fee is hereby granted, provided that the above
-- copyright notice and this permission notice appear in all copies.
--
-- THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
-- WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
-- MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
-- ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
-- WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
-- ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
-- OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
--
-- The corner's grip (two short strokes) is not Lucide's, nor are the
-- shapes' icons, which are drawn from the shapes themselves (tmShapeSvg),
-- nor the rest of the controls' and tools' (tmDrawnIconSvg says which).

-- kTmSections as an array, 1 to n, of ["key"], ["title"] and ["views"]
private function tmSections
   local tOut, tLine, tN, tText
   -- (a backslash and n in a constant is two characters, not a return)
   put kTmSections into tText
   replace "\n" with return in tText
   set the itemDelimiter to "|"
   repeat for each line tLine in tText
      add 1 to tN
      put item 1 of tLine into tOut[tN]["key"]
      put item 2 of tLine into tOut[tN]["title"]
      put item 3 of tLine into tOut[tN]["views"]
   end repeat
   set the itemDelimiter to comma
   return tOut
end tmSections

-- The modern look is the default: only "classic", which Tools > Modern
-- Tools Palette and the menu's Classic Look save, gives the classic one
function tmIsModern
   return revIDEGetPreference("revTools_look") is not "classic"
end tmIsModern

-- The colours: Learn's (revLearnKit's lkColor), light or dark
private function tmColor pName
   if sTmDark then
      switch pName
         case "bg"
            return "15,23,42"
         case "head"
            return "2,6,23"
         case "seg"
            return "30,41,59"
         case "headInk"
            return "203,213,225"
         case "panel"
            return "30,41,59"
         case "line"
            return "51,65,85"
         case "ink"
            return "226,232,240"
         case "muted"
            return "148,163,184"
         case "hover"
            return "30,41,59"
         case "hilite"
            return "46,16,101"
         case "hiliteLine"
            return "167,139,250"
         case "icon"
            -- OXT-Beyond: stronger edges for small and retina icons.
            return "255,255,255"
         case "accent"
            return "124,58,237"
      end switch
   else
      -- (the window a shade darker than the panels: the classic look's
      -- control icons are white and pale grey, made for a grey palette,
      -- and on 241,245,249 a checkbox or a radio button was all but
      -- invisible; the tiles under the pointer a shade darker again)
      switch pName
         case "bg"
            return "226,232,240"
         case "head"
            return "15,23,42"
         case "seg"
            return "30,41,59"
         case "headInk"
            return "203,213,225"
         case "panel"
            return "255,255,255"
         case "line"
            return "226,232,240"
         case "ink"
            return "15,23,42"
         case "muted"
            return "100,116,139"
         case "hover"
            return "203,213,225"
         case "hilite"
            return "237,233,254"
         case "hiliteLine"
            return "124,58,237"
         case "icon"
            return "15,23,42"
         case "accent"
            return "124,58,237"
      end switch
   end if
   return "15,23,42"
end tmColor

private function tmIconPaths pName
   switch pName
      case "play"
         return "<polygon points='6 3 20 12 6 21 6 3'/>"
      case "mouse-pointer-2"
         return "<path d='M4.037 4.688a.495.495 0 0 1 .651-.651l16 6.5a.5.5 0 0 1-.063.947l-6.124 1.58a2 2 0 0 0-1" & \
               ".438 1.435l-1.579 6.126a.5.5 0 0 1-.947.063z'/>"
      case "ellipsis"
         return "<circle cx='12' cy='12' r='1'/><circle cx='19' cy='12' r='1'/><circle cx='5' cy='12' r='1'/>"
      case "search"
         return "<circle cx='11' cy='11' r='8'/><path d='m21 21-4.3-4.3'/>"
      case "x"
         return "<path d='M18 6 6 18'/><path d='m6 6 12 12'/>"
      case "chevron-down"
         return "<path d='m6 9 6 6 6-6'/>"
      case "chevron-right"
         return "<path d='m9 18 6-6-6-6'/>"
      case "grip"
         -- not Lucide's: two strokes across the corner
         return "<path d='M21 11 11 21'/><path d='M21 17 17 21'/>"
   end switch
   return empty
end tmIconPaths

-- An icon image in the hidden group "tmIcons", with an ID in the IDE's
-- reserved range (revIDENewIconID), as the classic icons have, so that no
-- user's image of the same ID is drawn in its place; returns its ID
private function tmIcon pName, pIcon, pColor, pSize
   return tmSvgIcon(pName, tmIconPaths(pIcon), pColor, pSize)
end tmIcon

-- The same, for the inside of an <svg> of 24 by 24 drawn with a stroke
-- of 2, as Lucide's icons are; "@ink" in pPaths is the colour too, for a
-- part filled with it (a radio button's dot)
private function tmSvgIcon pName, pPaths, pColor, pSize
   local tHex, tSvg, tObj, tID
   put "#" & format("%02x%02x%02x", item 1 of pColor, item 2 of pColor, item 3 of pColor) into tHex
   replace "@ink" with tHex in pPaths
   put "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='" & tHex & \
         "' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>" & \
         pPaths & "</svg>" into tSvg
   create image pName in group "tmIcons" of me
   put it into tObj
   set the text of tObj to drawingSvgCompile(tSvg)
   -- (a new ID makes the long id in tObj name nothing)
   put revIDENewIconID() into tID
   set the id of tObj to tID
   set the lockLoc of image id tID of me to true
   set the rect of image id tID of me to 0, 0, pSize, pSize
   return tID
end tmSvgIcon

-- A shape's icon (the Shapes section): the shape its tile makes, drawn as
-- the other icons are, at any size and in the icons' colour. The classic
-- look's pictures of the shapes are 12 to 14 points of thin grey lines,
-- which Large Icons blurred and the dark look's background all but hid.
-- A polygon is drawn from the points it is made with, so that the star is
-- the star the tile makes. Empty for a shape of another kind, which keeps
-- its picture.
private function tmShapeSvg @pItem
   local tPoints, tLine, tMinX, tMinY, tMaxX, tMaxY, tScale, tMidX, tMidY, tOut
   switch pItem["properties"]["style"]["default"]
      case "oval"
         return "<circle cx='12' cy='12' r='9'/>"
      case "rectangle"
         return "<rect x='3' y='5' width='18' height='14'/>"
      case "roundrect"
         return "<rect x='3' y='5' width='18' height='14' rx='4'/>"
      case "regular"
         -- (a diamond, as the classic look's picture draws it)
         return "<path d='M12 2.5 21.5 12 12 21.5 2.5 12z'/>"
      case "polygon"
         put pItem["properties"]["points"]["default"] into tPoints
         filter lines of tPoints with "*,*"
         if the number of lines of tPoints < 3 then return empty
         repeat for each line tLine in tPoints
            if item 1 of tLine is not a number or item 2 of tLine is not a number then return empty
            if tMinX is empty then
               put item 1 of tLine into tMinX
               put item 1 of tLine into tMaxX
               put item 2 of tLine into tMinY
               put item 2 of tLine into tMaxY
            end if
            put min(tMinX, item 1 of tLine) into tMinX
            put max(tMaxX, item 1 of tLine) into tMaxX
            put min(tMinY, item 2 of tLine) into tMinY
            put max(tMaxY, item 2 of tLine) into tMaxY
         end repeat
         if max(tMaxX - tMinX, tMaxY - tMinY) <= 0 then return empty
         -- (19 across at most, centred, as the diamond is)
         put 19 / max(tMaxX - tMinX, tMaxY - tMinY) into tScale
         put (tMinX + tMaxX) / 2 into tMidX
         put (tMinY + tMaxY) / 2 into tMidY
         repeat for each line tLine in tPoints
            put round(12 + (item 1 of tLine - tMidX) * tScale, 2) & comma & \
                  round(12 + (item 2 of tLine - tMidY) * tScale, 2) & space after tOut
         end repeat
         delete the last char of tOut
         return "<polygon points='" & tOut & "'/>"
   end switch
   return empty
end tmShapeSvg

-- A control's or a tool's icon (Controls, Vector Tools, Paint Tools),
-- drawn as Run's and Edit's are, at any size and in the icons' colour,
-- light or dark: what the control looks like, or the tool as other
-- programs draw it. The classic look's pictures of them are made for its
-- grey palette: white and pale grey, 12 to 20 points, which Large Icons
-- blurred and the light look all but hid (tmInkPaleIcon only inked the
-- palest). Those of the paint tools and the image are
-- Lucide's (pencil, brush, paint-bucket, spray-can, square-dashed,
-- eraser, hexagon, image; and square-check, with a larger tick,
-- for the check box), the
-- rest are drawn here. The fill and line colour tools are white where
-- the colour chosen goes: revToolsOptionClicked tints that white with a
-- colorOverlay, as it tinted the pictures'. Empty for any other type,
-- which keeps its picture (tmMakeItem), as does every type when the
-- menu's Drawn Icons is off (tmDrawnIcons).
private function tmDrawnIconSvg pTypeID
   switch pTypeID
      -- (the buttons: a face tinted with the ink, as a button's is shaded,
      -- and "OK" on it; an empty box with a dash did not read as a button:
      -- openxtalk.org, October 2026)
      case "com.livecode.interface.classic.Button"
         return "<rect x='1.5' y='5.5' width='21' height='13' rx='3.5' fill='@ink' fill-opacity='0.15'/>" & \
               "<ellipse cx='8.75' cy='12' rx='2.25' ry='3' stroke-width='1.75'/>" & \
               "<path d='M14 9v6M17.5 9 14 12.4M15.4 11l2.3 4' stroke-width='1.75'/>"
      case "com.livecode.interface.classic.DefaultButton"
         return "<rect x='2' y='6' width='20' height='12' rx='3' stroke-width='3' fill='@ink' fill-opacity='0.15'/>" & \
               "<ellipse cx='8.75' cy='12' rx='2.25' ry='3' stroke-width='1.75'/>" & \
               "<path d='M14 9v6M17.5 9 14 12.4M15.4 11l2.3 4' stroke-width='1.75'/>"
      case "com.livecode.interface.classic.RectangleButton"
         return "<rect x='1.5' y='5.5' width='21' height='13' fill='@ink' fill-opacity='0.15'/>" & \
               "<ellipse cx='8.75' cy='12' rx='2.25' ry='3' stroke-width='1.75'/>" & \
               "<path d='M14 9v6M17.5 9 14 12.4M15.4 11l2.3 4' stroke-width='1.75'/>"
      case "com.livecode.interface.classic.Checkbox"
         return "<rect x='3' y='3' width='18' height='18' rx='2'/><path d='m8 12 3 3 5-6'/>"
      case "com.livecode.interface.classic.RadioButton"
         return "<circle cx='12' cy='12' r='9'/>" & \
               "<circle cx='12' cy='12' r='3.5' fill='@ink' stroke='none'/>"
      case "com.livecode.interface.classic.TabPanel"
         -- (three tabs, the first one open onto the panel; two tabs, one
         -- shorter, read as a folder)
         return "<path d='M3 19V5a1 1 0 0 1 1-1h4a1 1 0 0 1 1 1v4h12v10a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z'/>" & \
               "<path d='M9 9V6a1 1 0 0 1 1-1h4a1 1 0 0 1 1 1v3z' fill='@ink' fill-opacity='0.15'/>" & \
               "<path d='M15 9V6a1 1 0 0 1 1-1h4a1 1 0 0 1 1 1v3z' fill='@ink' fill-opacity='0.15'/>"
      case "com.livecode.interface.classic.LabelField"
         -- OXT-Beyond: an unboxed static caption reading "Label", outlined
         -- as SVG paths so no font is needed. The editable field below
         -- has a box and caret; this caption has neither.
         return "<g transform='translate(1 6) scale(0.46)' stroke-width='3'>" & \
               "<path d='M1 1v16h7M11 9c0-3 7-3 7 0v8M18 12h-4c-4 0-4 5 0 5h4'/>" & \
               "<path d='M22 1v16M22 11c0-5 8-5 8 0v2c0 5-8 5-8 0'/>" & \
               "<path d='M34 12h8v-1c0-6-8-6-8 0v2c0 5 6 5 8 2M46 1v16'/></g>" & \
               "<path d='M2 18h20' stroke-width='1.5'/>"
      case "com.livecode.interface.classic.Field"
         return "<rect x='2' y='6' width='20' height='12' rx='2'/><path d='M6.5 9v6'/>"
      case "com.livecode.interface.classic.TextArea"
         return "<rect x='2' y='3' width='20' height='18' rx='2'/><path d='M16 3v18'/>" & \
               "<path d='M6 8h6'/><path d='M6 12h6'/><path d='M6 16h4'/><path d='M19 7v3'/>"
      case "com.livecode.interface.classic.TableField"
         return "<rect x='3' y='3' width='18' height='18' rx='2'/><path d='M3 9h18'/>" & \
               "<path d='M3 15h18'/><path d='M9 3v18'/><path d='M15 3v18'/>"
      case "com.livecode.interface.classic.ListField"
         return "<rect x='2' y='3' width='20' height='18' rx='2'/><path d='M16 3v18'/>" & \
               "<path d='M6 7.5h6'/>" & \
               "<rect x='5' y='10' width='8' height='4' rx='1' fill='@ink' stroke='none'/>" & \
               "<path d='M6 16.5h6'/><path d='M19 7v3'/>"
      case "com.livecode.interface.classic.DataGrid"
         return "<path d='M3 9V5a2 2 0 0 1 2-2h14a2 2 0 0 1 2 2v4z' fill='@ink'/>" & \
               "<path d='M3 9h18v10a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z'/><path d='M3 15h18'/>" & \
               "<path d='M9 9v12'/><path d='M15 9v12'/>"
      case "com.livecode.interface.classic.OptionMenu"
         return "<rect x='2' y='6' width='20' height='12' rx='3'/><path d='M6 12h6'/>" & \
               "<path d='m15.5 10.5 1.5-1.5 1.5 1.5'/><path d='m15.5 13.5 1.5 1.5 1.5-1.5'/>"
      case "com.livecode.interface.classic.PulldownMenu"
         return "<path d='M3 4h7'/><path d='m13 3 1.5 1.5L16 3'/>" & \
               "<rect x='3' y='8' width='18' height='13' rx='2'/><path d='M7 12.5h10'/>" & \
               "<path d='M7 16.5h6'/>"
      case "com.livecode.interface.classic.ComboBox"
         return "<rect x='2' y='6' width='20' height='12' rx='2'/><path d='M15 6v12'/>" & \
               "<path d='M6 9v6'/><path d='m17 11 1.5 1.5L20 11'/>"
      case "com.livecode.interface.classic.PopupMenu"
         -- (a menu open where the pointer clicked, one item chosen)
         return "<rect x='3' y='3' width='14' height='16' rx='2'/><path d='M6 7h8'/>" & \
               "<rect x='5' y='9.5' width='10' height='3' rx='1' fill='@ink' stroke='none'/>" & \
               "<path d='M6 15.5h6'/><path d='m14.5 13.5 7 3-3 1-1 3z' fill='@ink' stroke-width='1.5'/>"
      case "com.livecode.interface.classic.Progressbar"
         return "<rect x='2' y='8' width='20' height='8' rx='4'/>" & \
               "<path d='M6 12h6' stroke-width='4'/>"
      case "com.livecode.interface.classic.Slider"
         return "<path d='M2 12h9'/><path d='M17 12h5'/><circle cx='14' cy='12' r='3'/>"
      case "com.livecode.interface.classic.LittleArrows"
         return "<rect x='7' y='2' width='10' height='20' rx='3'/>" & \
               "<path d='m9.5 9.5 2.5-2.5 2.5 2.5'/><path d='m9.5 14.5 2.5 2.5 2.5-2.5'/>"
      case "com.livecode.interface.classic.Scrollbar"
         return "<rect x='2' y='8' width='20' height='8' rx='2'/>" & \
               "<path d='M6 10.5 4.5 12 6 13.5'/><path d='m18 10.5 1.5 1.5-1.5 1.5'/>" & \
               "<path d='M10 12h4' stroke-width='3'/>"
      case "com.livecode.interface.classic.Image"
         return "<rect x='3' y='3' width='18' height='18' rx='2'/><circle cx='9' cy='9' r='2'/>" & \
               "<path d='m21 15-3.086-3.086a2 2 0 0 0-2.828 0L6 21'/>"
      case "com.livecode.interface.classic.Player"
         -- (a movie with its play button and the controller's bar under it,
         -- as a player shows one)
         return "<rect x='3' y='3' width='18' height='18' rx='2'/><path d='M3 16h18'/>" & \
               "<path d='M10 6.5v6l5-3z' fill='@ink' stroke-width='1.5'/>" & \
               "<path d='M6.5 18.5h5' stroke-width='2.5'/>"
      case "com.livecode.interface.classic.LineGraphic"
         return "<path d='M5 19 19 5'/>"
      case "com.livecode.interface.classic.CurveGraphic"
      case "com.livecode.tool.Curve"
         return "<path d='M3 17c2-6 4-9 6.5-6s3 7 6 3.5S19 6 21 5'/>"
      case "com.livecode.interface.classic.PolygonGraphic"
      case "com.livecode.tool.Polygon"
         return "<path d='M4 19 6 6l10 2 4 11z'/>"
      case "com.livecode.tool.FillColor"
         return "<rect x='3' y='3' width='18' height='18' rx='3' fill='#ffffff'/>"
      case "com.livecode.tool.LineColor"
         return "<rect x='5' y='5' width='14' height='14' rx='2' stroke='#ffffff' stroke-width='4'/>" & \
               "<rect x='2.5' y='2.5' width='19' height='19' rx='3.5' stroke-width='1.5'/>" & \
               "<rect x='7.5' y='7.5' width='9' height='9' rx='1' stroke-width='1.5'/>"
      case "com.livecode.tool.LineSize"
         return "<path d='M4 6h16' stroke-width='1'/><path d='M4 12h16' stroke-width='2.5'/>" & \
               "<path d='M4 18.5h16' stroke-width='4'/>"
      case "com.livecode.tool.Pencil"
         return "<path d='M21.174 6.812a1 1 0 0 0-3.986-3.987L3.842 16.174a2 2 0 0 0-.5.83l-1.321" & \
               " 4.352a.5.5 0 0 0 .623.622l4.353-1.32a2 2 0 0 0 .83-.497z'/>" & \
               "<path d='m15 5 4 4'/>"
      case "com.livecode.tool.Brush"
         return "<path d='m9.06 11.9 8.07-8.06a2.85 2.85 0 1 1 4.03 4.03l-8.06 8.08'/>" & \
               "<path d='M7.07 14.94c-1.66 0-3 1.35-3 3.02 0 1.33-2.5 1.52-2 2.02 1.08 1.1 2.49 2.02 4" & \
               " 2.02 2.2 0 4-1.8 4-4.04a3.01 3.01 0 0 0-3-3.02z'/>"
      case "com.livecode.tool.Bucket"
         return "<path d='m19 11-8-8-8.6 8.6a2 2 0 0 0 0 2.8l5.2 5.2c.8.8 2 .8 2.8 0L19 11Z'/>" & \
               "<path d='m5 2 5 5'/><path d='M2 13h15'/>" & \
               "<path d='M22 20a2 2 0 1 1-4 0c0-1.6 1.7-2.4 2-4 .3 1.6 2 2.4 2 4Z'/>"
      case "com.livecode.tool.SprayCan"
         return "<path d='M3 3h.01'/><path d='M7 5h.01'/><path d='M11 7h.01'/>" & \
               "<path d='M3 7h.01'/><path d='M7 9h.01'/><path d='M3 11h.01'/>" & \
               "<rect width='4' height='4' x='15' y='5'/>" & \
               "<path d='m19 9 2 2v10c0 .6-.4 1-1 1h-6c-.6 0-1-.4-1-1V11l2-2'/>" & \
               "<path d='m13 14 8-2'/><path d='m13 19 8-2'/>"
      case "com.livecode.tool.Select"
         return "<path d='M5 3a2 2 0 0 0-2 2'/><path d='M19 3a2 2 0 0 1 2 2'/>" & \
               "<path d='M21 19a2 2 0 0 1-2 2'/><path d='M5 21a2 2 0 0 1-2-2'/>" & \
               "<path d='M9 3h1'/><path d='M9 21h1'/><path d='M14 3h1'/><path d='M14 21h1'/>" & \
               "<path d='M3 9v1'/><path d='M21 9v1'/><path d='M3 14v1'/><path d='M21 14v1'/>"
      case "com.livecode.tool.Eraser"
         return "<path d='m7 21-4.3-4.3c-1-1-1-2.5 0-3.4l9.6-9.6c1-1 2.5-1 3.4 0l5.6 5.6c1 1 1 2.5 0" & \
               " 3.4L13 21'/>" & \
               "<path d='M22 21H7'/><path d='m5 11 9 9'/>"
      case "com.livecode.tool.BrushPattern"
         return "<circle cx='4.5' cy='12' r='1.5' fill='@ink' stroke='none'/>" & \
               "<circle cx='10.5' cy='12' r='2.5' fill='@ink' stroke='none'/>" & \
               "<circle cx='18' cy='12' r='4' fill='@ink' stroke='none'/>"
      case "com.livecode.tool.PolygonSides"
         return "<path d='M21 16V8a2 2 0 0 0-1-1.73l-7-4a2 2 0 0 0-2 0l-7 4A2 2 0 0 0 3 8v8a2 2 0 0 0 1" & \
               " 1.73l7 4a2 2 0 0 0 2 0l7-4A2 2 0 0 0 21 16z'/>"
      case "com.livecode.tool.RoundRadius"
         return "<path d='M4 21v-9a8 8 0 0 1 8-8h9'/><path d='M4 4h.01'/><path d='M8 4h.01'/>" & \
               "<path d='M4 8h.01'/>"
   end switch
   return empty
end tmDrawnIconSvg

-- The menu's Drawn Icons (revTools_modernPictures false or empty, the
-- default): the controls and tools drawn (tmDrawnIconSvg); off, the
-- classic look's pictures, as 0.2.7-rc.6.4 and before showed them
private function tmDrawnIcons
   return revIDEGetPreference("revTools_modernPictures") is not true
end tmDrawnIcons

private function tmField pName, pText, pSize, pColor, pGroup
   local tObj
   if pGroup is empty then
      create field pName
   else
      create field pName in group pGroup of me
   end if
   put it into tObj
   set the lockText of tObj to true
   set the traversalOn of tObj to false
   set the opaque of tObj to false
   set the showBorder of tObj to false
   set the threeD of tObj to false
   set the showFocusBorder of tObj to false
   set the dontWrap of tObj to true
   -- (top and bottom margins, see kTmTextInset; none at the sides)
   set the margins of tObj to "0," & kTmTextInset & ",0," & kTmTextInset
   set the textSize of tObj to pSize
   set the textColor of tObj to pColor
   set the text of tObj to pText
   set the height of tObj to the formattedHeight of tObj
   return tObj
end tmField

private function tmBox pName, pColor, pRadius, pGroup
   local tObj
   if pGroup is empty then
      create graphic pName
   else
      create graphic pName in group pGroup of me
   end if
   put it into tObj
   if pRadius > 0 then
      set the style of tObj to "roundrect"
      set the roundRadius of tObj to pRadius
   else
      set the style of tObj to "rectangle"
   end if
   set the lineSize of tObj to 0
   set the antialiased of tObj to true
   set the opaque of tObj to true
   set the backgroundColor of tObj to pColor
   return tObj
end tmBox

-- A transparent button: the thing a click lands on
private function tmHitButton pName, pGroup
   local tObj
   if pGroup is empty then
      create button pName
   else
      create button pName in group pGroup of me
   end if
   put it into tObj
   set the style of tObj to "transparent"
   set the showName of tObj to false
   set the showBorder of tObj to false
   set the threeD of tObj to false
   set the borderWidth of tObj to 0
   set the autoHilite of tObj to false
   set the traversalOn of tObj to false
   set the hiliteBorder of tObj to false
   set the iconGravity of tObj to "center"
   return tObj
end tmHitButton

-- The sections the modern look shows (revTools_modernShow), its own so
-- that the classic look's (revTools_show) stay as they are: the widgets,
-- the controls and the shapes until they are changed, and "none" when
-- every one is turned off
function tmShownSections
   local tShow
   put revIDEGetPreference("revTools_modernShow") into tShow
   if tShow is empty then return "widget,classic,graphic"
   if tShow is "none" then return empty
   return tShow
end tmShownSections

-- Turns a section of the modern look on or off: "widget", "classic",
-- "graphic", "graphictools" or "paint"
command tmToggleSection pView
   local tShow
   put tmShownSections() into tShow
   if pView is among the items of tShow then
      delete item itemOffset(pView, tShow) of tShow
   else if tShow is empty then
      put pView into tShow
   else
      put comma & pView after tShow
   end if
   if tShow is empty then put "none" into tShow
   revIDESetPreference "revTools_modernShow", tShow
   if tmIsModern() then
      lock screen
      tmGenerate
      tmLayout
      unlock screen
   end if
end tmToggleSection

-- The data the classic generatePalette reads, read the same way, for the
-- sections the modern look shows
private function tmViewsData
   local tViews, tData
   put tmShownSections() into tViews
   put revIDERunEditTools() into tData["runedit"]
   repeat for each item tView in tViews
      switch tView
         case "widget"
            put revIDEWidgets() into tData["widget"]
            break
         case "classic"
            put revIDEClassicControls() into tData["classic"]
            break
         case "graphic"
            put revIDEGraphics() into tData["graphic"]
            break
         case "graphictools"
            put revIDEGraphicTools() into tData["graphictools"]
            put revIDEGraphicToolControllers() into tData["graphictoolscontrols"]
            break
         case "paint"
            put revIDEPaintTools() into tData["paint"]
            put revIDEPaintToolControllers() into tData["paintcontrols"]
            break
      end switch
   end repeat
   return tData
end tmViewsData

-- The keys of a view's data in the classic order
private function tmViewOrder pView, @pData
   local tOrder
   put the keys of pData into tOrder
   if pView is "widget" then
      sort tOrder by pData[each]["title"]
   else
      sort lines tOrder numeric ascending by pData[each]["order"]
      if tOrder contains "datagrid" and the cDisableDataGrid of stack "revPreferences" is true then
         replace "com.livecode.interface.classic.DataGrid" with "" in tOrder
         filter lines of tOrder without empty
      end if
   end if
   return tOrder
end tmViewOrder

-- Takes away what either look made, and puts the window back as the
-- classic look opens it, unless pKeepWindow is true: then the modern look
-- is made again at once and sets the window up itself, and the window is
-- left as it is (on Windows, turning resizable off and on again redrew
-- the window, empty, while the palette was being made again)
command tmTeardown pKeepWindow
   local tCard, i, tName
   lock screen
   lock messages
   repeat while there is a group "contents" of me
      delete group "contents" of me
   end repeat
   repeat for each item tName in "tmHeader,tmSearch,tmIcons"
      if there is a group tName of me then delete group tName of me
   end repeat
   repeat for each item tName in "tmThumb,tmGrip,tmEmpty"
      if there is a control tName of me then delete control tName of me
   end repeat
   if there is a group "errors" of me then delete group "errors" of me
   -- the classic look's own: its section titles, its "*" button and the
   -- macOS accent dots (graphics on the card named for a classic object)
   repeat for each item tName in "divHeaderVectorShapes,divHeaderVectorTools,divHeaderPaintTools"
      if there is a field tName of me then delete field tName of me
   end repeat
   if there is a button "toolsOVERRIDEmenu" of me then delete button "toolsOVERRIDEmenu" of me
   if there is a button "tmModernLook" of me then delete button "tmModernLook" of me
   put the long id of card 1 of me into tCard
   repeat with i = the number of graphics of tCard down to 1
      if the short name of graphic i of tCard contains "com.livecode.interface.classic" and \
            word 1 of the long name of the owner of graphic i of tCard is "card" then
         delete graphic i of tCard
      end if
   end repeat
   if pKeepWindow is not true then
      set the backgroundColor of me to empty
      set the resizable of me to false
      set the minHeight of me to 32
      set the maxHeight of me to 65535
      set the minWidth of me to 32
      set the maxWidth of me to 65535
   end if
   unlock messages
   unlock screen
end tmTeardown

-- The palette hears no preference while it is closed (the palette
-- behavior's closeStack unsubscribes it), so a look changed then finds
-- the other look's controls when it opens again: the classic look takes
-- away what the modern one made, as tmGenerate takes away the classic
-- look's, and the modern look gives the window its kept size again
-- rather than the size the classic look left it at
command tmDropModern
   if there is a group "tmHeader" of me then tmTeardown
end tmDropModern

on closeStack
   -- OXT-Beyond: the modern look sizes the window again when it next opens
   put true into sTmNeedSize
   pass closeStack
end closeStack

-- The classic look's "Modern look" button, left of its options arrow in
-- the row above the tools, made (as the arrow's button is) whenever the
-- classic look lays the palette out
command tmClassicModernButton
   local tBtn
   if there is not a button "tmModernLook" of card 1 of stack "revTools" then
      reset the templateButton
      create button "tmModernLook" in card 1 of stack "revTools"
   end if
   put the long id of button "tmModernLook" of card 1 of stack "revTools" into tBtn
   set the style of tBtn to "transparent"
   set the showBorder of tBtn to false
   set the opaque of tBtn to false
   set the showFocusBorder of tBtn to false
   set the traversalOn of tBtn to false
   set the textSize of tBtn to 10
   set the textAlign of tBtn to "left"
   set the label of tBtn to "Modern look"
   set the tooltip of tBtn to "Show the Tools palette in its modern look (Tools > Modern Tools Palette)"
   set the script of tBtn to "on mouseUp" & return & \
         "   send " & quote & "tmChooseModern" & quote & " to stack " & quote & "revTools" & quote & " in 0 milliseconds" & return & \
         "end mouseUp"
   set the rect of tBtn to 2, 2, max(40, the width of stack "revTools" - 26), 22
end tmClassicModernButton

-- (once the click is over: the palette is made again)
command tmChooseModern
   revIDESetPreference "revTools_look", "modern"
end tmChooseModern

-- Tools > Modern Tools Palette, or the menu's Classic Look
command tmSwitchLook
   lock screen
   tmTeardown tmIsModern()
   put true into sTmNeedSize
   -- the modern look takes its kept size before it is made, rather than
   -- being drawn at the classic look's size first
   if tmIsModern() and tmKeptSize() is not empty then
      put false into sTmNeedSize
      -- (the classic look's fixed width would hold it)
      lock messages
      tmWindowLimits
      tmApplySize false
   end if
   generatePalette
   layoutPalette
   unlock screen
end tmSwitchLook

command tmGenerate
   local tThemePath, tData, tView, tOrder, tTypeID, tImageID, tSection
   local tTooltip, tSum, tName, tSections
   lock screen
   tmTeardown true
   lock messages

   -- Dark or light as the classic look decides it (its generatePalette):
   -- macOS's appearance, or on Linux how dark the window's own colour is
   put false into sTmDark
   if the platform contains "mac" then
      put the systemAppearance is "dark" into sTmDark
   else if the platform contains "linux" then
      -- the theme's colour, not the one this look gave the window when it
      -- was last made (kept, as the window is), which would keep the
      -- look it had when the desktop switched between light and dark
      set the backgroundColor of me to empty
      put the effective backgroundColor of me into tSum
      -- a colour name ("white" with no display, as with -ui) stays light,
      -- as the other palettes' checks do
      if item 1 of tSum is a number and item 3 of tSum is a number then
         put item 1 of tSum + item 2 of tSum + item 3 of tSum < 234 into sTmDark
      end if
   else
      put the systemAppearance is "dark" into sTmDark
   end if
   if sTmDark then
      set the cUsingTheme of me to "dark"
   else
      set the cUsingTheme of me to "light"
   end if
   put revIDEThemePath() into tThemePath
   if sTmDark and there is a folder (tThemePath & "/dark") then put tThemePath & "/dark" into tThemePath

   set the backgroundColor of me to tmColor("bg")
   if sTmFolded is empty then put revIDEGetPreference("revTools_modernFolded") into sTmFolded

   reset the templateButton
   reset the templateGraphic
   reset the templateImage
   reset the templateField
   reset the templateGroup

   create group "tmIcons"
   hide group "tmIcons" of me
   create group "contents"
   set the lockLoc of group "contents" of me to true
   set the margins of group "contents" of me to 0
   set the showBorder of group "contents" of me to false
   set the opaque of group "contents" of me to false
   set the vScrollbar of group "contents" of me to false
   set the hScrollbar of group "contents" of me to false
   create group "images" in group "contents" of me
   hide group "images" of me

   -- the tiles behind: under the pointer, and the tool chosen
   get tmBox("tool_hover", tmColor("hover"), 8, "contents")
   hide it
   get tmBox("tool_hilite", tmColor("hilite"), 8, "contents")
   set the lineSize of it to 1
   set the foregroundColor of it to tmColor("hiliteLine")
   hide it

   put toolsWidgetSignature() into sToolsWidgetSig
   put tmViewsData() into tData

   -- the sections' captions: a fold mark and a title
   put tmIcon("tm.chevDown", "chevron-down", tmColor("muted"), 12) into tImageID
   put tmIcon("tm.chevRight", "chevron-right", tmColor("muted"), 12) into tImageID
   put tmSections() into tSections
   repeat with tSection = 1 to the number of elements of tSections
      put tSections[tSection]["key"] into tName
      create group ("tmCap:" & tName) in group "contents" of me
      get tmField("tmCapLabel:" & tName, toUpper(tSections[tSection]["title"]), 10, tmColor("muted"), "tmCap:" & tName)
      set the textStyle of it to "bold"
      set the cTmSection of it to tName
      get tmHitButton("tmCapHit:" & tName, "tmCap:" & tName)
      set the iconGravity of it to "left"
      set the cTmSection of it to tName
      set the tooltip of it to "Show or hide" && tSections[tSection]["title"]
   end repeat

   -- the objects and tools, a section's groups in the classic order
   repeat for each item tView in "widget,classic,graphic,graphictools,graphictoolscontrols,paint,paintcontrols"
      if the number of elements of tData[tView] is 0 then next repeat
      create group tView in group "contents" of me
      put tmViewOrder(tView, tData[tView]) into tOrder
      repeat for each line tTypeID in tOrder
         put item 1 of tTypeID into tTypeID
         tmMakeItem tView, tTypeID, tData[tView][tTypeID], tThemePath
      end repeat
   end repeat

   -- the header: Run and Edit, and the menu
   create group "tmHeader"
   get tmBox("tmHeadBg", tmColor("head"), 0, "tmHeader")
   get tmBox("tmSegBg", tmColor("seg"), 8, "tmHeader")
   get tmBox("tmSegHilite", tmColor("accent"), 6, "tmHeader")
   hide it
   create group "runedit" in group "tmHeader" of me
   put tmOrderRunEdit(tData["runedit"]) into tOrder
   repeat for each line tTypeID in tOrder
      tmMakeItem "runedit", tTypeID, tData["runedit"][tTypeID], tThemePath
   end repeat
   get tmHitButton("tmMenuBtn", "tmHeader")
   set the icon of it to tmIcon("tm.menu", "ellipsis", tmColor("headInk"), 18)
   set the tooltip of it to "Tools palette options"
   create button "tmMenu" in group "tmHeader" of me
   set the style of it to "menu"
   set the menuMode of it to "popup"
   set the visible of it to false

   -- the filter
   create group "tmSearch"
   get tmBox("tmSearchBg", tmColor("panel"), 8, "tmSearch")
   set the lineSize of it to 1
   set the foregroundColor of it to tmColor("line")
   get tmHitButton("tmSearchIcon", "tmSearch")
   set the icon of it to tmIcon("tm.search", "search", tmColor("muted"), 14)
   get tmField("tmFilterHint", "Filter", 12, tmColor("muted"), "tmSearch")
   get tmField("tmFilter", sTmFilter, 12, tmColor("ink"), "tmSearch")
   set the lockText of it to false
   set the traversalOn of it to true
   set the tooltip of it to "Show only the objects and tools whose names have this in them"
   get tmHitButton("tmFilterClear", "tmSearch")
   set the icon of it to tmIcon("tm.clear", "x", tmColor("muted"), 14)
   set the tooltip of it to "Clear the filter"

   -- the scroll thumb, the corner's grip and the note when nothing matches
   get tmBox("tmThumb", tmColor("muted"), 2, empty)
   set the blendLevel of it to 40
   hide it
   get tmHitButton("tmGrip", empty)
   set the icon of it to tmIcon("tm.grip", "grip", tmColor("muted"), 12)
   set the tooltip of it to "Drag to size the palette"
   get tmField("tmEmpty", "Nothing matches", 11, tmColor("muted"), empty)
   hide it

   reset the templateButton
   reset the templateGraphic
   reset the templateImage
   reset the templateField
   reset the templateGroup

   -- the paint colours, as the classic look starts them
   initPaintCol

   unlock messages
   unlock screen
end tmGenerate

-- Run before Edit, as the classic look shows them
private function tmOrderRunEdit @pData
   local tOrder
   put the keys of pData into tOrder
   sort lines tOrder numeric ascending by pData[each]["order"]
   return tOrder
end tmOrderRunEdit

-- One object or tool: its icon in group "images", as the classic look
-- makes it, and its button, named for its type with the classic
-- properties; a widget's SVG icon and a name below the button
private command tmMakeItem pView, pTypeID, @pItem, pThemePath
   local tFilename, tImage, tObj, tTooltip, tToolType, tGroup, tShape, tDrawn, tDrawnID, tError
   if pItem["userVisible"] is false then exit tmMakeItem

   -- the icon, as the classic look makes it (Home reads the Browse tool's)
   if pItem["icon"] is not empty then
      put pItem["icon"] into tFilename
   else
      put pThemePath & slash & pTypeID & ".icon.png" into tFilename
   end if
   create image (pTypeID & ".icon.png") in group "images" of group "contents" of me
   put it into tImage
   set the visible of tImage to false
   set the filename of tImage to tFilename
   -- (a white glyph, such as the macOS and Linux check box's and radio
   -- button's, made for the classic look's grey, inked for the light one)
   if not sTmDark then tmInkPaleIcon tImage
   set the id of tImage to revIDENewIconID()
   put the long id of image (pTypeID & ".icon.png") of group "images" of group "contents" of me into tImage
   revIDEResizeImageInBounds tImage, BLOCK_SIZE * 2, BLOCK_SIZE
   -- Large Icons: half as large again (revIDEResizeImageInBounds only
   -- makes an image smaller)
   if tmLarge() then
      set the resizeQuality of tImage to "best"
      set the width of tImage to round(the width of tImage * kTmLargeScale)
      set the height of tImage to round(the height of tImage * kTmLargeScale)
   end if
   -- (which ends with unlock messages: without them locked again, each
   -- control made below sends the IDE its new-object messages, and a
   -- rebuild takes about ten times as long)
   lock messages

   put pItem["tooltip"] into tTooltip
   if tTooltip is empty then put pItem["title"] into tTooltip
   if tTooltip is empty then
      set the itemDelimiter to "."
      put item -1 of pTypeID into tTooltip
      set the itemDelimiter to comma
   end if

   if pView is "runedit" then
      put "runedit" into tGroup
   else
      put pView into tGroup
   end if

   -- the name, shown when Show Names is on
   get tmField("tmLabel:" & pTypeID, tmItemTitle(pTypeID, pItem, tTooltip), 12, tmColor("ink"), tGroup)
   set the cTmLabelFor of it to pTypeID
   if pView is "runedit" then
      set the textColor of it to tmColor("headInk")
      set the textStyle of it to "bold"
   end if
   if pItem["status"] is "error" then set the textColor of it to tmColor("muted")

   -- a widget's SVG icon
   if pItem["svgicon"] is not empty and pView is not "runedit" then
      create widget ("tmIcon:" & pTypeID) as "com.livecode.widget.svgpath" in group tGroup of me
      put it into tObj
      set the width of tObj to tmSize(kTmWidgetIcon)
      set the height of tObj to tmSize(kTmWidgetIcon)
      set the iconPath of tObj to pItem["svgicon"]
      set the foregroundColor of tObj to tmColor("icon")
      if pItem["status"] is "error" then set the blendLevel of tObj to 50
   end if

   -- a shape's icon is drawn (tmShapeSvg); its picture is still made,
   -- above, as every tile's is
   if pView is "graphic" then put tmShapeSvg(pItem) into tShape
   -- so is a control's or a tool's (tmDrawnIconSvg), unless Drawn Icons
   -- is off; one that cannot be drawn keeps its picture
   if pView is not among the items of "runedit,widget,graphic" and tmDrawnIcons() then
      put tmDrawnIconSvg(pTypeID) into tDrawn
   end if
   if tDrawn is not empty then
      try
         if pView is "classic" then
            put tmSvgIcon("tm.drawn:" & pTypeID, tDrawn, tmColor("icon"), tmSize(kTmControlIcon)) into tDrawnID
         else
            put tmSvgIcon("tm.drawn:" & pTypeID, tDrawn, tmColor("icon"), tmSize(kTmToolIcon)) into tDrawnID
         end if
      catch tError
         -- (what tmSvgIcon made before it failed: the last image made)
         put empty into tDrawnID
         if the number of images of group "tmIcons" of me > 0 then
            delete image (the number of images of group "tmIcons" of me) of group "tmIcons" of me
         end if
      end try
   end if

   put tmHitButton(pTypeID, tGroup) into tObj
   set the cType of tObj to pView
   set the cStyle of tObj to pItem["properties"]["style"]["default"]
   set the cName of tObj to pItem["properties"]["name"]["default"]
   set the cStatus of tObj to pItem["status"]
   if pView is "runedit" then
      if pItem["tool"] is "browse tool" then
         set the icon of tObj to tmIcon("tm.run", "play", tmColor("headInk"), 16)
      else
         set the icon of tObj to tmIcon("tm.edit", "mouse-pointer-2", tmColor("headInk"), 16)
      end if
   else if tShape is not empty then
      set the icon of tObj to tmSvgIcon("tm.shape:" & pTypeID, tShape, tmColor("icon"), tmSize(kTmShapeIcon))
   else if tDrawnID is an integer and there is an image id tDrawnID of me then
      set the icon of tObj to tDrawnID
   else if pItem["svgicon"] is empty then
      set the icon of tObj to the id of tImage
   end if

   put pItem["type"] into tToolType
   switch tToolType
      case "tool"
      case "option"
      case "paint tool"
         set the cTool of tObj to tToolType
         set the cToolName of tObj to pItem["tool"]
         break
      case "graphic tool"
         set the cTool of tObj to tToolType
         set the cToolName of tObj to "graphic tool"
         break
      default
         set the cTool of tObj to empty
         set the cToolName of tObj to empty
         break
   end switch

   set the tooltip of tObj to tTooltip
   if pItem["status"] is "error" then
      set the tooltip of tObj to "There was an error while loading widget:" & return & pTypeID
      set the blendLevel of tObj to 50
   end if
end tmMakeItem

-- An icon drawn in white or near-white with no darker outline, which on
-- the light look's pale tiles cannot be seen (the macOS and Linux check
-- box's tick and radio button's dot, the little arrows), is drawn again in
-- the light look's icon colour: white becomes that colour, black becomes
-- white, and what is between goes between, with the same transparency.
-- An icon with an outline (a push button, a field: a twentieth or more of
-- what it draws darker than 215 of 255) is left as it is. Only what is
-- drawn on this palette changes: the image is the palette's own copy.
private command tmInkPaleIcon pImage
   local tData, tAlpha, tN, tI, tL, tLums, tStep, tInk, tOut, tC
   put the alphaData of pImage into tAlpha
   put the imageData of pImage into tData
   put the number of bytes of tAlpha into tN
   if tN is 0 or the number of bytes of tData is not tN * 4 then exit tmInkPaleIcon
   -- how light it is where it is drawn, from about 600 of its pixels
   put max(1, tN div 600) into tStep
   repeat with tI = 1 to tN step tStep
      if byteToNum(byte tI of tAlpha) < 160 then next repeat
      put (byteToNum(byte tI * 4 - 2 of tData) + byteToNum(byte tI * 4 - 1 of tData) + \
            byteToNum(byte tI * 4 of tData)) / 3 & return after tLums
   end repeat
   if tLums is empty then exit tmInkPaleIcon
   sort lines of tLums numeric ascending
   if line (the number of lines of tLums div 20 + 1) of tLums < 215 then exit tmInkPaleIcon
   put tmColor("icon") into tInk
   repeat with tI = 1 to tN
      put (byteToNum(byte tI * 4 - 2 of tData) + byteToNum(byte tI * 4 - 1 of tData) + \
            byteToNum(byte tI * 4 of tData)) / 3 / 255 into tL
      put numToByte(0) after tOut
      repeat for each item tC in tInk
         put numToByte(round(255 - (255 - tC) * tL)) after tOut
      end repeat
   end repeat
   set the imageData of pImage to tOut
   set the alphaData of pImage to tAlpha
end tmInkPaleIcon

-- A short name for a tile: the title, else the tooltip up to its " - ".
-- The paint tools have no title, and their tooltips go on to say what
-- each does ("Pencil Tool - Draw a freehand line on an image"), which in
-- a tile was cut off at the top and the bottom (OpenXTalkPaul,
-- openxtalk.org, October 2026); the filter still finds the rest of it.
-- The vector and paint tools' settings have no title and no " - " either,
-- and their tooltips are sentences ("Set number of paint polygon sides"),
-- which were cut off as the palette was made narrower, where the tools'
-- names still fitted (openxtalk.org p=25435): each has a short
-- name, and its tooltip, which the filter finds too, says the rest
private function tmItemTitle pTypeID, @pItem, pTooltip
   local tDash
   if pTypeID is "com.livecode.tool.Browse" then return "Run"
   if pTypeID is "com.livecode.tool.Pointer" then return "Edit"
   if pItem["title"] is not empty then return pItem["title"]
   switch pTypeID
      case "com.livecode.tool.FillColor"
         return "Fill Color"
      case "com.livecode.tool.LineColor"
         return "Line Color"
      case "com.livecode.tool.LineSize"
         return "Line Size"
      case "com.livecode.tool.BrushPattern"
         return "Brush Pattern"
      case "com.livecode.tool.PolygonSides"
         return "Polygon Sides"
      case "com.livecode.tool.RoundRadius"
         return "Corner Radius"
   end switch
   put offset(" - ", pTooltip) into tDash
   if tDash > 1 then return char 1 to tDash - 1 of pTooltip
   return pTooltip
end tmItemTitle

-- A name too long for its tile, such as "Mac Native Single-line Field" in
-- two columns, gets a smaller size, down to 10 points, and then a second
-- line, so that it is never cut off; each layout starts again from 12
-- points on one line, as the tile may have grown
private command tmFitLabel pLabel, pCellH
   set the dontWrap of pLabel to true
   set the textSize of pLabel to 12
   repeat with tSize = 11 down to 10
      if the formattedWidth of pLabel <= the width of pLabel then exit repeat
      set the textSize of pLabel to tSize
   end repeat
   if the formattedWidth of pLabel > the width of pLabel then
      set the dontWrap of pLabel to false
   end if
   set the height of pLabel to min(pCellH, the formattedHeight of pLabel)
end tmFitLabel

-- OXT-Beyond 0.2.7-rc.6.15: the names are on by default. A profile that
-- never chose (revTools_modernNames empty) is settled once, and the
-- choice saved: a fresh one, which has kept no size of the modern look
-- either, shows the names; one that has used the modern look already
-- (a size kept) keeps the icons alone it has always shown. A saved true
-- or false is the user's own, and is kept as it is
private function tmShowNames
   local tNames
   put revIDEGetPreference("revTools_modernNames") into tNames
   if tNames is empty then
      put revIDEGetPreference("revTools_modernSize") is empty into tNames
      revIDESetPreference "revTools_modernNames", tNames
   end if
   return tNames is true
end tmShowNames

-- The menu's Large Icons (revTools_modernLarge): the icons and the tiles
-- half as large again, for a screen where they are too small to make out
private function tmLarge
   return revIDEGetPreference("revTools_modernLarge") is true
end tmLarge

-- A tile's or an icon's measure, at the size Large Icons chooses
private function tmSize pSize
   if tmLarge() then return round(pSize * kTmLargeScale)
   return pSize
end tmSize

-- Whether a tile's button matches the filter
private function tmMatches pObj
   if sTmFilter is empty then return true
   if the tooltip of pObj contains sTmFilter then return true
   if the short name of pObj contains sTmFilter then return true
   if there is a field ("tmLabel:" & the short name of pObj) of the owner of pObj then
      if the text of field ("tmLabel:" & the short name of pObj) of the owner of pObj contains sTmFilter then return true
   end if
   return false
end tmMatches

command tmLayout
   local tW, tH, tTop, tObj, tNames, tSegW, tX, tY, tContentTop, tScroll
   local tSection, tKey, tViews, tView, tAvail, tCols, tCellW, tCellH, tCol, tRow, tShown
   local tAny, tGroupObj, tI, tTypeID, tWide, tLabel, tIcon, tIconBox, tCount, tSections, tFolded
   if there is not a group "tmHeader" of me or there is not a group "contents" of me then
      tmGenerate
   end if
   lock screen
   lock messages
   tmWindowLimits

   -- a size kept from before is taken now, so that the window is not
   -- laid out and drawn at the size the classic look left it at first,
   -- then sized and laid out again (the first size, which depends on what
   -- the palette shows, is still taken after the layout, below)
   if sTmNeedSize is not false and tmKeptSize() is not empty then
      put false into sTmNeedSize
      tmApplySize false
      -- (which unlocks them)
      lock messages
   end if

   put the width of me into tW
   put the height of me into tH
   put tmShowNames() into tNames

   -- the header
   set the rect of graphic "tmHeadBg" of me to 0, 0, tW, kTmHeadHeight
   -- Run and Edit with their names when there is room, else their icons,
   -- narrower still in the narrowest window, to leave room for the menu
   if tW >= 170 then
      put 60 into tSegW
   else
      put max(20, min(28, (tW - kTmPad * 2 - 24 - 10) div 2)) into tSegW
   end if
   set the rect of graphic "tmSegBg" of me to kTmPad, 7, kTmPad + tSegW * 2 + 4, kTmHeadHeight - 7
   put kTmPad + 2 into tX
   repeat with tI = 1 to the number of buttons of group "runedit" of me
      put the long id of button tI of group "runedit" of me into tObj
      set the rect of tObj to tX, 9, tX + tSegW, kTmHeadHeight - 9
      put the long id of field ("tmLabel:" & the short name of tObj) of group "runedit" of me into tLabel
      if tSegW > 28 then
         set the iconGravity of tObj to "left"
         set the leftMargin of tObj to 8
         -- (the width first: setting it keeps the centre)
         set the width of tLabel to tSegW - 30
         set the topLeft of tLabel to tX + 28, (kTmHeadHeight - the height of tLabel) div 2
         show tLabel
      else
         set the iconGravity of tObj to "center"
         set the leftMargin of tObj to 0
         hide tLabel
      end if
      add tSegW to tX
   end repeat
   set the rect of button "tmMenuBtn" of me to tW - kTmPad - 24, 8, tW - kTmPad, kTmHeadHeight - 8

   -- the filter
   put kTmHeadHeight + kTmPad into tTop
   set the rect of graphic "tmSearchBg" of me to kTmPad, tTop, tW - kTmPad, tTop + kTmSearchHeight
   set the rect of button "tmSearchIcon" of me to kTmPad + 4, tTop, kTmPad + 24, tTop + kTmSearchHeight
   set the rect of field "tmFilter" of me to kTmPad + 26, tTop + (kTmSearchHeight - the height of field "tmFilter" of me) div 2, \
         tW - kTmPad - 24, tTop + (kTmSearchHeight - the height of field "tmFilter" of me) div 2 + the height of field "tmFilter" of me
   set the rect of field "tmFilterHint" of me to the rect of field "tmFilter" of me
   set the visible of field "tmFilterHint" of me to field "tmFilter" of me is empty
   set the rect of button "tmFilterClear" of me to tW - kTmPad - 22, tTop, tW - kTmPad - 4, tTop + kTmSearchHeight
   set the visible of button "tmFilterClear" of me to field "tmFilter" of me is not empty
   put tTop + kTmSearchHeight + kTmPad div 2 into tContentTop

   -- the sections, laid out from the top with the group scrolled back
   put the vScroll of group "contents" of me into tScroll
   set the vScroll of group "contents" of me to 0
   set the rect of group "contents" of me to 0, tContentTop, tW, tH
   set the rect of group "images" of me to 0, tContentTop, 1, tContentTop + 1
   hide graphic "tool_hover" of me
   put tW - kTmPad * 2 - 4 into tAvail
   put tContentTop + 2 into tY
   put false into tAny
   put tmSections() into tSections
   repeat with tSection = 1 to the number of elements of tSections
      put tSections[tSection]["key"] into tKey
      put tSections[tSection]["views"] into tViews
      -- what of the section is there and matches
      put 0 into tShown
      repeat for each item tView in tViews
         if there is not a group tView of group "contents" of me then next repeat
         repeat with tI = 1 to the number of buttons of group tView of group "contents" of me
            if tmMatches(the long id of button tI of group tView of group "contents" of me) then add 1 to tShown
         end repeat
      end repeat
      put the long id of group ("tmCap:" & tKey) of me into tGroupObj
      if tShown is 0 then
         hide tGroupObj
         repeat for each item tView in tViews
            if there is a group tView of group "contents" of me then hide group tView of group "contents" of me
         end repeat
         next repeat
      end if
      put true into tAny
      put tKey is among the items of sTmFolded into tFolded

      -- the caption
      show tGroupObj
      set the rect of button ("tmCapHit:" & tKey) of me to kTmPad, tY, tW - kTmPad, tY + kTmCaptionHeight
      if tFolded then
         set the icon of button ("tmCapHit:" & tKey) of me to the id of image "tm.chevRight" of me
      else
         set the icon of button ("tmCapHit:" & tKey) of me to the id of image "tm.chevDown" of me
      end if
      put the long id of field ("tmCapLabel:" & tKey) of me into tLabel
      set the width of tLabel to max(10, tW - kTmPad * 2 - 18)
      set the topLeft of tLabel to kTmPad + 16, tY + (kTmCaptionHeight - the height of tLabel) div 2
      add kTmCaptionHeight to tY

      if tFolded then
         repeat for each item tView in tViews
            if there is a group tView of group "contents" of me then hide group tView of group "contents" of me
         end repeat
         add kTmGap to tY
         next repeat
      end if

      -- the tiles, in as many columns as fit
      put tKey is among the items of "widget,classic" into tWide
      if tNames then
         put kTmNameCell into tCellW
         put tmSize(kTmNameHeight) into tCellH
      else if tKey is "widget" then
         put tmSize(kTmWidgetCell) into tCellW
         put tmSize(kTmWidgetCell) into tCellH
      else if tWide then
         put tmSize(kTmWideCell) into tCellW
         put tmSize(kTmCellHeight) into tCellH
      else
         put tmSize(kTmSmallCell) into tCellW
         put tmSize(kTmCellHeight) into tCellH
      end if
      put max(1, (tAvail + kTmGap) div (tCellW + kTmGap)) into tCols
      put max(tCellW div 2, (tAvail - (tCols - 1) * kTmGap) / tCols) into tCellW
      if tNames and tCols is 1 then put tAvail into tCellW
      put 0 into tCount
      repeat for each item tView in tViews
         if there is not a group tView of group "contents" of me then next repeat
         show group tView of group "contents" of me
         repeat with tI = 1 to the number of buttons of group tView of group "contents" of me
            put the long id of button tI of group tView of group "contents" of me into tObj
            put the short name of tObj into tTypeID
            put the long id of field ("tmLabel:" & tTypeID) of group tView of group "contents" of me into tLabel
            put empty into tIcon
            if there is a widget ("tmIcon:" & tTypeID) of group tView of group "contents" of me then
               put the long id of widget ("tmIcon:" & tTypeID) of group tView of group "contents" of me into tIcon
            end if
            if not tmMatches(tObj) then
               hide tObj
               hide tLabel
               if tIcon is not empty then hide tIcon
               next repeat
            end if
            put tCount mod tCols into tCol
            put tCount div tCols into tRow
            add 1 to tCount
            put round(kTmPad + 2 + tCol * (tCellW + kTmGap)) into tX
            set the rect of tObj to tX, tY + tRow * (tCellH + kTmGap), round(tX + tCellW), tY + tRow * (tCellH + kTmGap) + tCellH
            show tObj
            if tNames then
               if tWide then
                  put tmSize(kTmIconBox) into tIconBox
                  set the leftMargin of tObj to 4
               else
                  put tmSize(28) into tIconBox
                  set the leftMargin of tObj to 4
               end if
               set the iconGravity of tObj to "left"
               set the width of tLabel to max(10, round(tCellW) - tIconBox - 6)
               tmFitLabel tLabel, tCellH
               set the topLeft of tLabel to tX + tIconBox + 4, the top of tObj + (tCellH - the height of tLabel) div 2
               show tLabel
               if tIcon is not empty then
                  set the loc of tIcon to tX + 4 + (tIconBox - 8) div 2, item 2 of the loc of tObj
               end if
            else
               set the iconGravity of tObj to "center"
               set the leftMargin of tObj to 0
               hide tLabel
               if tIcon is not empty then
                  set the loc of tIcon to the loc of tObj
               end if
            end if
            if tIcon is not empty then show tIcon
         end repeat
      end repeat
      if tCount > 0 then
         add ((tCount - 1) div tCols + 1) * (tCellH + kTmGap) to tY
      end if
      add kTmGap to tY
   end repeat

   -- nothing matches the filter
   if tAny then
      hide field "tmEmpty" of me
   else
      set the topLeft of field "tmEmpty" of me to kTmPad + 4, tContentTop + 2
      show field "tmEmpty" of me
   end if

   -- how far it scrolls
   put tY - tContentTop + kTmPad into sTmContentHeight
   put max(0, min(tScroll, sTmContentHeight - (tH - tContentTop))) into tScroll
   set the vScroll of group "contents" of me to tScroll
   tmSyncThumb

   set the rect of button "tmGrip" of me to tW - 14, tH - 14, tW - 1, tH - 1
   set the layer of button "tmGrip" of me to top

   unlock messages
   unlock screen

   tmToolChanged the tool

   -- the window's first size, or the one it was given before
   if sTmNeedSize is not false then
      put false into sTmNeedSize
      tmApplySize
   else
      tmKeepSize
   end if
end tmLayout

-- The window can be sized, between these limits; each is set only when
-- it changes (see tmTeardown)
private command tmWindowLimits
   if not the resizable of me then set the resizable of me to true
   if the minWidth of me is not kTmMinWidth then set the minWidth of me to kTmMinWidth
   if the minHeight of me is not kTmMinHeight then set the minHeight of me to kTmMinHeight
   if the maxWidth of me is not 4000 then set the maxWidth of me to 4000
   if the maxHeight of me is not 4000 then set the maxHeight of me to 4000
end tmWindowLimits

-- The size kept from before (revTools_modernSize), or empty
private function tmKeptSize
   local tSize
   put revIDEGetPreference("revTools_modernSize") into tSize
   if item 1 of tSize is a number and item 2 of tSize is a number then
      return max(kTmMinWidth, item 1 of tSize) & comma & max(kTmMinHeight, item 2 of tSize)
   end if
   return empty
end tmKeptSize

-- The size the window opens at: the one kept, else as wide as two
-- columns (with names, one: kTmNamesWidth) and as tall as what it shows,
-- on the screen; it lays the palette out again only when it changed the
-- size and pLayout is not false
private command tmApplySize pLayout
   local tSize, tW, tH, tRect, tScreen
   put tmKeptSize() into tSize
   if tSize is not empty then
      put item 1 of tSize into tW
      put item 2 of tSize into tH
   else
      if tmShowNames() then put kTmNamesWidth into tW
      else put kTmDefaultWidth into tW
      put kTmHeadHeight + kTmSearchHeight + kTmPad * 2 + sTmContentHeight into tH
   end if
   put line (the screen of me) of the working screenRects into tScreen
   if tScreen is empty then put the working screenRect into tScreen
   put min(tH, item 4 of tScreen - max(item 2 of tScreen, the top of me) - 8) into tH
   put max(kTmMinHeight, tH) into tH
   put the rect of me into tRect
   if item 3 of tRect - item 1 of tRect is tW and item 4 of tRect - item 2 of tRect is tH then exit tmApplySize
   lock messages
   set the rect of me to item 1 of tRect, item 2 of tRect, item 1 of tRect + tW, item 2 of tRect + tH
   unlock messages
   if pLayout is not false then tmLayout
end tmApplySize

-- OXT-Beyond: the IDE has put the palette in its place
-- (revIDEPositionPalette). The modern look's first height is taken again,
-- for the room there is below that; a size kept from before stays
on toolsFitPlace
   if tmIsModern() and tmKeptSize() is empty and sTmContentHeight is a number then tmApplySize
end toolsFitPlace

-- OXT-Beyond: on Linux, moves the palette down when its title bar covers
-- the lower edge of the menu bar, as it did on KDE at the place 0.2.10
-- kept for it. The window manager makes the title bar there, and how tall
-- it is shows only once the palette is on the screen, so the IDE calls this
-- when it has started (revInternal__ShowStartupPalettes in
-- home.livecodescript)
on toolsBelowMenuBar
   local tMenuBar, tBottom, tRect
   if the platform is not "linux" then exit toolsBelowMenuBar
   put revIDEPaletteToStackName("menubar") into tMenuBar
   if the mode of me is 0 or not the visible of me or there is not a stack tMenuBar then exit toolsBelowMenuBar
   if the mode of stack tMenuBar is 0 or not the visible of stack tMenuBar then exit toolsBelowMenuBar
   put item 4 of line (the screen of me) of the working screenRects into tBottom
   put toolsRectBelowMenuBar(the rect of me, item 2 of the effective rect of me, \
         the rect of stack tMenuBar, tBottom, tmIsModern()) into tRect
   if tRect is the rect of me then exit toolsBelowMenuBar
   set the rect of me to tRect
   revIDESetPaletteRectPreference the short name of me
end toolsBelowMenuBar

-- OXT-Beyond: pRect, the palette's, moved down so that its title bar is
-- below the menu bar. pFrameTop is the top of its window with the title bar
-- (item 2 of its effective rect), pBarRect the menu bar's rect and pBottom
-- the bottom of the screen's working area. pCanShrink says whether the
-- palette may be made less tall to fit there (the modern look scrolls).
-- pRect comes back as it was when the title bar is clear of the menu bar,
-- when the palette's contents are over the menu bar too (the user put it
-- there), when it has no room, and when a title bar would be 100 or more
-- tall (that is not this window's)
function toolsRectBelowMenuBar pRect, pFrameTop, pBarRect, pBottom, pCanShrink
   local tTop, tBottom
   if pFrameTop is not an integer or pBottom is not an integer then return pRect
   if pFrameTop >= item 4 of pBarRect or item 2 of pRect < item 4 of pBarRect then return pRect
   if item 1 of pRect >= item 3 of pBarRect or item 3 of pRect <= item 1 of pBarRect then return pRect
   if item 2 of pRect - pFrameTop >= 100 then return pRect
   put item 4 of pBarRect + item 2 of pRect - pFrameTop into tTop
   put tTop + item 4 of pRect - item 2 of pRect into tBottom
   if tBottom > pBottom then
      put pBottom - 8 into tBottom
      if pCanShrink is not true or tBottom - tTop < kTmMinHeight then return pRect
   end if
   return item 1 of pRect, tTop, item 3 of pRect, tBottom
end toolsRectBelowMenuBar

-- Keeps the window's size for the next time, once the user stops sizing
private command tmKeepSize
   if the width of me & comma & the height of me is revIDEGetPreference("revTools_modernSize") then exit tmKeepSize
   if sTmSaveMsg is not empty then cancel sTmSaveMsg
   send "tmSaveSize" to me in 600 milliseconds
   put the result into sTmSaveMsg
end tmKeepSize

on tmSaveSize
   put empty into sTmSaveMsg
   if not tmIsModern() then exit tmSaveSize
   revIDESetPreference "revTools_modernSize", the width of me & comma & the height of me
end tmSaveSize

-- The slim thumb at the right, when what the palette shows is taller than
-- the window
private command tmSyncThumb
   local tView, tTop, tH, tThumbH, tMax, tY
   if there is not a graphic "tmThumb" of me then exit tmSyncThumb
   put the top of group "contents" of me into tTop
   put the height of group "contents" of me into tView
   if sTmContentHeight <= tView or tView <= 0 then
      hide graphic "tmThumb" of me
      exit tmSyncThumb
   end if
   put max(24, round(tView * tView / sTmContentHeight)) into tThumbH
   put sTmContentHeight - tView into tMax
   put tTop + 2 + round((tView - tThumbH - 18) * the vScroll of group "contents" of me / tMax) into tY
   set the rect of graphic "tmThumb" of me to the width of me - 6, tY, the width of me - 2, tY + tThumbH
   set the layer of graphic "tmThumb" of me to top
   show graphic "tmThumb" of me
end tmSyncThumb

private command tmScrollBy pDelta
   local tMax, tScroll
   put max(0, sTmContentHeight - the height of group "contents" of me) into tMax
   put max(0, min(tMax, the vScroll of group "contents" of me + pDelta)) into tScroll
   lock screen
   set the vScroll of group "contents" of me to tScroll
   hide graphic "tool_hover" of me
   tmSyncThumb
   unlock screen
end tmScrollBy

-- The tool chosen: Run or Edit lit in the header, a tool's tile lit
command tmToolChanged pTool
   local tView, tI, tObj, tFound
   if there is not a group "tmHeader" of me then exit tmToolChanged
   lock screen
   hide graphic "tmSegHilite" of me
   repeat with tI = 1 to the number of buttons of group "runedit" of me
      put the long id of button tI of group "runedit" of me into tObj
      if the cToolName of tObj is pTool then
         set the rect of graphic "tmSegHilite" of me to the rect of tObj
         show graphic "tmSegHilite" of me
      end if
   end repeat
   put false into tFound
   repeat for each item tView in "graphictools,paint"
      if there is not a group tView of group "contents" of me then next repeat
      repeat with tI = 1 to the number of buttons of group tView of group "contents" of me
         put the long id of button tI of group tView of group "contents" of me into tObj
         if the cToolName of tObj is not pTool or not the visible of tObj then next repeat
         if pTool is "graphic tool" and the style of the templategraphic is not the cStyle of tObj then next repeat
         set the rect of graphic "tool_hilite" of me to the rect of tObj
         put true into tFound
         exit repeat
      end repeat
      if tFound then exit repeat
   end repeat
   set the visible of graphic "tool_hilite" of me to tFound
   unlock screen
end tmToolChanged

-- The pointer over a tile: its tile shows, and the hand for a thing to
-- drag
command tmMouseEnter pTarget
   if the cType of pTarget is empty or the cDisabled of pTarget is true then exit tmMouseEnter
   if the cType of pTarget is not "runedit" then
      set the rect of graphic "tool_hover" of me to the rect of pTarget
      show graphic "tool_hover" of me
   end if
   if the cTool of pTarget is empty and the cStatus of pTarget is not "error" then
      revIDESetCursor "com.livecode.cursor.grab"
   end if
end tmMouseEnter

command tmMouseLeave pTarget
   if there is a graphic "tool_hover" of me then hide graphic "tool_hover" of me
   revIDEResetCursor
end tmMouseLeave

-- A click on the look's own controls (the header, the corner, the thumb,
-- a caption, the menu, the filter's clear button); false for the rest,
-- which the classic mouseDown handles
function tmMouseDown pButton, pTarget
   local tName
   put the short name of pTarget into tName
   if pButton is not 1 then
      return tName begins with "tm" and tName is not "tmFilter"
   end if
   switch
      case tName is "tmHeadBg" or tName is "tmSegBg"
         tmDragWindow
         return true
      case tName is "tmGrip"
         tmDragSize
         return true
      case tName is "tmThumb"
         tmDragThumb
         return true
      case tName begins with "tmCap"
         tmFold the cTmSection of pTarget
         return true
      case tName is "tmMenuBtn"
         tmPopupMenu
         return true
      case tName is "tmFilterClear"
         tmSetFilter empty
         return true
      case tName is "tmSearchIcon" or tName is "tmFilterHint" or tName is "tmSearchBg"
         focus on field "tmFilter" of me
         return true
      case tName is "tmEmpty"
         return true
   end switch
   return false
end tmMouseDown

private command tmDragWindow
   local tStart, tTopLeft, tNow
   put the screenMouseLoc into tStart
   put the topLeft of me into tTopLeft
   repeat while the mouse is down
      put the screenMouseLoc into tNow
      set the topLeft of me to item 1 of tTopLeft + item 1 of tNow - item 1 of tStart, \
            item 2 of tTopLeft + item 2 of tNow - item 2 of tStart
      wait 10 milliseconds with messages
   end repeat
end tmDragWindow

private command tmDragSize
   local tStart, tRect, tNow, tW, tH
   put the screenMouseLoc into tStart
   put the rect of me into tRect
   repeat while the mouse is down
      put the screenMouseLoc into tNow
      put max(kTmMinWidth, item 3 of tRect - item 1 of tRect + item 1 of tNow - item 1 of tStart) into tW
      put max(kTmMinHeight, item 4 of tRect - item 2 of tRect + item 2 of tNow - item 2 of tStart) into tH
      if tW is not the width of me or tH is not the height of me then
         -- resizeStack lays it out
         set the rect of me to item 1 of tRect, item 2 of tRect, item 1 of tRect + tW, item 2 of tRect + tH
      end if
      wait 10 milliseconds with messages
   end repeat
end tmDragSize

private command tmDragThumb
   local tStart, tScroll, tNow, tView, tRatio, tTravel
   put item 2 of the screenMouseLoc into tStart
   put the vScroll of group "contents" of me into tScroll
   put the height of group "contents" of me into tView
   if tView <= 0 or sTmContentHeight <= tView then exit tmDragThumb
   -- how far it scrolls for each pixel the thumb moves on its track, as
   -- tmSyncThumb places it
   put tView - max(24, round(tView * tView / sTmContentHeight)) - 18 into tTravel
   if tTravel <= 0 then exit tmDragThumb
   put (sTmContentHeight - tView) / tTravel into tRatio
   repeat while the mouse is down
      put item 2 of the screenMouseLoc into tNow
      tmScrollBy tScroll + round((tNow - tStart) * tRatio) - the vScroll of group "contents" of me
      wait 10 milliseconds with messages
   end repeat
end tmDragThumb

-- A caption folds its section, or unfolds it
private command tmFold pKey
   local tOffset
   if pKey is empty then exit tmFold
   put itemOffset(pKey, sTmFolded) into tOffset
   if tOffset > 0 then
      delete item tOffset of sTmFolded
   else if sTmFolded is empty then
      put pKey into sTmFolded
   else
      put comma & pKey after sTmFolded
   end if
   revIDESetPreference "revTools_modernFolded", sTmFolded
   tmLayout
end tmFold

command tmSetFilter pText
   if pText is sTmFilter then exit tmSetFilter
   put pText into sTmFilter
   lock messages
   if field "tmFilter" of me is not pText then put pText into field "tmFilter" of me
   unlock messages
   tmLayout
end tmSetFilter

-- The options: names, sections, more widgets and the classic look
private command tmPopupMenu
   local tText, tShow
   put tmShownSections() into tShow
   put tmCheck("Show Names", tmShowNames()) & return after tText
   put tmCheck("Large Icons", tmLarge()) & return after tText
   put tmCheck("Drawn Icons", tmDrawnIcons()) & return after tText
   put "-" & return after tText
   put tmCheck("Widgets", "widget" is among the items of tShow) & return after tText
   put tmCheck("Controls", "classic" is among the items of tShow) & return after tText
   put tmCheck("Shapes", "graphic" is among the items of tShow) & return after tText
   put tmCheck("Vector Tools", "graphictools" is among the items of tShow) & return after tText
   put tmCheck("Paint Tools", "paint" is among the items of tShow) & return after tText
   put "-" & return after tText
   put "Find More Widgets..." & return after tText
   put "-" & return after tText
   put "Classic Look" after tText
   set the text of button "tmMenu" of me to tText
   popup button "tmMenu" of me
end tmPopupMenu

private function tmCheck pLabel, pChecked
   if pChecked then return "!c" & pLabel
   return pLabel
end tmCheck

command tmMenuPick pWhich
   switch pWhich
      case "Show Names"
         revIDESetPreference "revTools_modernNames", not tmShowNames()
         tmLayout
         break
      case "Large Icons"
         revIDESetPreference "revTools_modernLarge", not tmLarge()
         -- (the icons are sized when they are made)
         lock screen
         -- wide enough for the widgets and controls in two columns, as
         -- the palette starts
         -- (by its right edge: setting the width keeps the centre)
         if tmLarge() and the width of me < kTmPad * 2 + 4 + tmSize(kTmWideCell) * 2 + kTmGap then
            local tRect
            put the rect of me into tRect
            put item 1 of tRect + kTmPad * 2 + 4 + tmSize(kTmWideCell) * 2 + kTmGap into item 3 of tRect
            set the rect of me to tRect
         end if
         tmGenerate
         tmLayout
         unlock screen
         break
      case "Drawn Icons"
         revIDESetPreference "revTools_modernPictures", tmDrawnIcons()
         lock screen
         tmGenerate
         tmLayout
         unlock screen
         break
      case "Widgets"
         tmToggleSection "widget"
         break
      case "Controls"
         tmToggleSection "classic"
         break
      case "Shapes"
         tmToggleSection "graphic"
         break
      case "Vector Tools"
         tmToggleSection "graphictools"
         break
      case "Paint Tools"
         tmToggleSection "paint"
         break
      case "Find More Widgets..."
         findMoreWidgets
         break
      case "Classic Look"
         revIDESetPreference "revTools_look", "classic"
         break
   end switch
end tmMenuPick
