script "oxt_ui_tour"
-- Screenshots of the IDE's own windows, run inside the real IDE by
-- tools/ci/ui_tour.py, which names this file on the command line: the
-- engine opens it once the IDE has started (home.livecodescript,
-- revInternal__openStack).
--
-- It waits for the IDE to finish starting, records the system's
-- appearance, which the IDE follows, then opens the IDE's
-- windows one by one: the Tools palette (also in its modern look, at its
-- first size, wide, with its names and with Large Icons, and checks of how that look
-- behaves: tools-modern-check, -sizes, -use, -drawn and -switch), the menu bar's
-- toolbar in its modern and classic looks (menubar-modern), on macOS the
-- menu bar stack told it was moved, and made a window (menubar-mac), on
-- Linux a pop-up menu whose ticks, dots and submenu arrows must stand out
-- from the menu (menu-marks), on Linux and Windows a menu longer than the
-- screen, whose arrows say that it goes on (menu-long), a stack of
-- the user with the usual controls (and a switch between light and dark
-- while it is the defaultStack: appearance-switch), a second one whose
-- controls the pixels of the screen are checked on (controls: the frames
-- of empty fields, the tabs, a scrollbar with nothing to scroll, sliders,
-- and on the Mac the useSystemWindowColor) (and stacks opened with their title
-- bars above the screen, which the IDE moves where they can be dragged:
-- title-bar, a card that must show at once each change a script makes
-- to its border: card-border, fields that must show what they showed
-- once they are scrolled down and back to the top, by a script and with
-- the system's mouse wheel: field-scroll, fields filled as they were
-- once their border is turned off: field-fill, and an animated GIF, which the
-- Object menu's Flip Image and Rotate Image must ask about before they
-- keep one of its frames: image-frames), the Property Inspector (each section for a
-- button, its section icons clicked with the system's mouse: inspector-tabs, the
-- Text section of a field, a field's Scrollbar width, which offers 12 and
-- Standard and sets the width the field has when its stack is opened again
-- (inspector-scrollbar), an image's ID, a number without the icon chooser
-- (inspector-image-id), a button's Gravity, which reads Default for the
-- empty value and sets it, and nothing for two buttons whose gravities
-- differ (inspector-gravity), the controls of a stack with HyperCard's
-- names, as an imported one has, with their own types, right-click menus
-- and Inspector sections (inspector-hypercard), the list of a disk image's
-- HyperCard stacks and the stack imported from it (hypercard-disk-image), the Colors section of a graphic and of several
-- objects, and the graphic's Fill gradient popup, which must open beside
-- the Inspector and off the graphic, and a player made with the IDE and
-- inspected, with the Player tool turned off and on again: player), the
-- Script Editor (and its results
-- of a Find All), the
-- Message Box, the Project Browser, LiveCode's Dictionary (with the
-- entries of both languages and of the extensions, which its page
-- reports) and its guides, the text dictionary, each pane of Preferences, each card
-- of the Standalone Settings (and mergJSON, which the IDE loads from its
-- Ext folder: ext-mergjson), the Menu Builder (on a stack with a menu
-- bar, which it must read whole), the
-- Extension Manager and Builder, the Message Watcher, Search, the Object
-- Library, the Card Navigator, the About window, the Release Notes
-- window, the IDE's own dialog in the look of Learn (revIDEKitDialog),
-- Learn's lessons, the xTalk Academy (its courses, and a lesson with an
-- example run in its playground), the xTalk Assistant's window, Settings
-- and Memory (no key, no request: only the windows), xTalk Chat before it
-- goes online, the answer and ask dialogs and the icon chooser, what a
-- function gives its caller while a window is minimized and restored on the
-- Mac (result-kept), and last,
-- on the Mac, a default button with the IDE put in the background, whose
-- label must still be seen (background-default). Not the Start Center: OpenXTalk Lite 1.15
-- turned it off (no menu opens it and its Preferences are greyed out),
-- and opened by a script it is an empty window. For each it
-- writes a snapshot of the screen around the window (the effective rect
-- of the stack, so with its title bar), and with the mouse over a tool of
-- the Tools palette and over a row of the inspector it snapshots the
-- tooltip. Moving the pointer makes no event on macOS
-- (CGWarpMouseCursorPosition), so there a mouse moved event is posted too
-- (osascript, CGEventPost).
--
-- A step still running after 20 seconds (a dialog it waits on) gets a
-- snapshot of the whole screen and its modal dialogs closed (a step of
-- several parts starts the 20 seconds again with each). Script errors
-- in the IDE's windows go to the log instead of a dialog.
--
-- Environment:
--    OXT_TOUR_OUT    the folder for the snapshots (PNG)
--    OXT_TOUR_LOG    the file for the lines below
--    OXT_TOUR_ONLY   comma-separated steps to run (empty: all)
--    OXT_TOUR_APPEARANCE  light or dark: the system's appearance, which
--                    ui_tour.py set (the inspector's inherited values are
--                    checked against it; empty: not checked)
--
-- Lines:
--    STARTED
--    INFO <key> <value>
--    ERROR <a script error, its lines joined with " | ">
--    SHOT <file> <rect>
--    STEP <name> ok | STEP <name> FAILED <error>
--    DONE
-- The script leaves the IDE running; tools/ci/ui_tour.py ends it.

constant kSteps = "appearance,screen,tools,tooltip-tools,hover-tools,tools-vector,tools-modern,tools-modern-wide,tools-modern-names,tools-modern-large,tools-modern-check,tools-modern-sizes,tools-modern-place,tools-modern-use,tools-modern-drawn,tools-modern-switch,tools-modern-default,tools-widget-install,tools-widget-builder,menubar,menubar-modern,menubar-mac,menu-marks,menu-words,menu-armed-words,menu-submenu-marks,menu-long,new-stack-sizes,sample,appearance-switch,controls,title-bar,card-border,field-scroll,field-fill,window-colours,image-frames,widget-appearance,icon-picker,svg-paths,svg-curves,svg-menu,svg-import,scrollbar-orientation,inspector,inspector-tabs,inspector-text,inspector-scrollbar,inspector-image-id,inspector-gravity,inspector-hypercard,hypercard-disk-image,edit-image-numbers,inspector-graphic,graphic-line-thin,inspector-gradient,inspector-clear-colour,inspector-reset-colour,inspector-clear-button,inspector-clear-pattern,inspector-button-menu,inspector-navbar,inspector-multiple,tooltip-inspector,player,script-editor,script-editor-search,script-editor-handlers,script-editor-text-size,message-box,project-browser,app-browser,project-browser-choices,dictionary,guides,text-dictionary,preferences,standalone-settings,ext-mergjson,menu-builder,extension-manager,extensions-theme-pass,extension-builder,extension-builder-errors,message-watcher,error-display,search,search-wide,replicate,object-library,resize-together,navigator,about,dictionary-online,release-notes,home,look-accent,look-menus,look-dictionary,kit-dialog,share-stack,deploy-to-server,community-stacks,community-libraries,components,learn,example,academy,home-ways-in,home-places,xtalk-assistant,xtalk-chat,answer,ask,rotate-by,icon-chooser,appearance-message,system-switch,minimize-restore,result-kept,code-font,ide-stacks,screen-end,background-default"
constant kSample = "OXT Tour Sample"
constant kControls = "OXT Tour Controls"
constant kMenuButtons = "OXT Tour Menu Buttons"
constant kEmptyField = "OXT Tour Empty Field"
-- the card's own colour in the step controls (tourNearCardColour)
constant kCardOwnColour = "60,170,90"
-- The inspector's sections for a button, as the icons in its header name
-- them (a section the object has not is skipped)
constant kButtonSections = "Basic,Icons,Colors,Text,Position,Effects,Custom,Advanced"
-- The learning windows new in 0.2.7 and the plugins' windows (the steps
-- learn, academy, xtalk-assistant and xtalk-chat)
constant kLearn = "revLearn"
constant kAcademy = "revAcademy"
-- OXT-Beyond Home (palettes/home, after 0.2.7-rc.6.11), the one window
-- that hosts Home, the Academy and Learn: in a release that has it, the
-- learn, academy and home steps find their windows there
constant kHub = "revHub"
constant kXtaMain = "org.openxtalk.plugin.xtalkassistant"
constant kXtaWindow = "revXTalkAssistant"
constant kXtaSettings = "revXTalkAssistantSettings"
constant kXtaMemory = "revXTalkAssistantMemory"
constant kChatMain = "org.openxtalk.plugin.xtalkchat"
constant kChatCore = "org.openxtalk.plugin.xtalkchat-core"
constant kChatWindow = "revXTalkChat"
-- The stack that the step search-wide searches
constant kSearched = "OXT Tour Customer Database"
-- The stack of the step background-default, with a default button
constant kBackground = "OXT Tour Background"
-- The colour of the mark on that stack's card (the brand's orange): the
-- background step's screen shot must show it where the card has it
constant kBgMark = "255,122,0"

local sOut, sLog, sOnly, sCount, sStarted, sWatchdog, sWatchdogCount, sReport, sStep

on openStack
   if sStarted is not true then
      put true into sStarted
      put $OXT_TOUR_OUT into sOut
      put $OXT_TOUR_LOG into sLog
      put $OXT_TOUR_ONLY into sOnly
      -- out of the way of the IDE's windows
      hide stack "oxt_ui_tour"
      send "tourWhenStarted 0" to me in 1 second
   end if
   pass openStack
end openStack

-- Waits until the IDE has finished starting (home.livecodescript sets the
-- cREVLaunching of stack "Home" while it opens its palettes), then a
-- little more for their deferred messages
on tourWhenStarted pTries
   local tLaunching
   put false into tLaunching
   if there is a stack "Home" then put the cREVLaunching of stack "Home" into tLaunching
   if tLaunching is true and pTries < 120 then
      send "tourWhenStarted" && pTries + 1 to me in 500 milliseconds
   else
      send "tourRun" to me in 2 seconds
   end if
end tourWhenStarted

-- pAfter: the step after which the tour goes on, when an error ended
-- every handler of it (tourWatchdog)
on tourRun pAfter
   local tStep, tHandler, tError, tSkip
   if pAfter is empty then
      put 0 into sCount
      tourRecord "STARTED"
      tourRecord "INFO platform" && the platform && the systemVersion && the processor
      tourRecord "INFO version" && the version && the buildNumber
      tourRecord "INFO screenRect" && the screenRect
      tourRecord "INFO openStacks" && tourJoin(the openStacks)
      tourCatchErrors
      -- The Tools palette opens in its modern look, the default; the steps
      -- before the modern look's take it in its classic look, as they always
      -- have, and the modern look's steps turn it on themselves
      tourRecord "INFO tools look at start" && quote & revIDEGetPreference("revTools_look") & quote
      tourToolsClassic
   else
      put true into tSkip
      tourRecord "INFO the tour goes on after" && pAfter
   end if
   repeat for each item tStep in kSteps
      if tSkip is true then
         if tStep is pAfter then put false into tSkip
         next repeat
      end if
      if sOnly is not empty and tStep is not among the items of sOnly then next repeat
      put "tour_" & tStep into tHandler
      replace "-" with "_" in tHandler
      put tStep into sStep
      tourStartWatchdog
      try
         dispatch tHandler to me
         tourRecord "STEP" && tStep && "ok"
      catch tError
         tourRecord "STEP" && tStep && "FAILED" && tourJoin(tError)
      end try
      cancel sWatchdog
      -- whatever a step left in the way
      tourCloseDialogs
   end repeat
   put empty into sStep
   tourRecord "INFO openStacks at the end" && tourJoin(the openStacks)
   tourRecord "DONE"
end tourRun

-- Errors in the IDE's scripts go to the log, not to the IDE's error dialog
-- or the debugger (revTestEnvironment, as the IDE's test runner sets it),
-- and the desktop stays shown when the IDE's windows get clicked
command tourCatchErrors
   local tError, tDefault
   try
      dispatch "revSetTestEnvironment" to stack "Home" with true
      revIDESetPreference "cDesktopClickToHide", false
      put the defaultStack into tDefault
      set the defaultStack to "oxt_ui_tour"
      lock messages
      create invisible button "oxt_ui_tour_errors"
      set the script of it to "on errorDialog pError" & return & \
            "   dispatch " & quote & "tourScriptError" & quote & " to stack " & quote & "oxt_ui_tour" & quote & " with pError" & return & \
            "end errorDialog"
      insert the script of it into front
      unlock messages
      set the defaultStack to tDefault
   catch tError
      unlock messages
      tourRecord "INFO catching errors:" && tourJoin(tError)
   end try
end tourCatchErrors

-- with the handlers running when it came, the error's own first: an
-- error with no text (Windows, the hypercard-disk-image step's first run)
-- said nothing of where it came from
on tourScriptError pError
   tourRecord "ERROR" && tourJoin(pError)
   tourRecord "INFO the handlers running at the error:" && tourJoin(the executionContexts)
end tourScriptError

----------------------------------------------------------------
-- Steps

on tour_appearance
   local tBad
   -- The IDE follows the system's appearance as OpenXTalk Lite 1.15 does
   tourWait 1000
   tourRecord "INFO systemAppearance" && the systemAppearance
   -- On macOS and Windows it is the appearance ui_tour.py set, wherever it
   -- is read (Linux's is light: a dark GTK theme comes in as its colours).
   -- The Mac engine wrote 16 of its 32 bits, so the rest was what the
   -- stack held, and it could come back empty: the Tools palette's modern
   -- look then took its light colours in the dark (Apple silicon)
   if the platform is among the items of "MacOS,Win32" and \
         $OXT_TOUR_APPEARANCE is among the items of "light,dark" then
      put tourAppearanceAtDepths($OXT_TOUR_APPEARANCE) into tBad
      if tBad is not empty then
         throw "the systemAppearance is not" && $OXT_TOUR_APPEARANCE && "at every depth of handler calls:" && tBad
      end if
   end if
end tour_appearance

-- The systemAppearance read from 1 to 40 handler calls deep, each time
-- after calls as deep that leave other values where it is made: the
-- depths where it is not pWant, with what it was there
function tourAppearanceAtDepths pWant
   local tBad, tSeen
   repeat with tDepth = 1 to 40
      tourLeaveValues tDepth
      put tourAppearanceAt(tDepth) into tSeen
      if tSeen is not pWant then put tDepth & ":" & quote & tSeen & quote & " " after tBad
   end repeat
   return word 1 to -1 of tBad
end tourAppearanceAtDepths

function tourAppearanceAt pDepth
   if pDepth > 1 then return tourAppearanceAt(pDepth - 1)
   return the systemAppearance
end tourAppearanceAt

command tourLeaveValues pDepth
   local tText
   if pDepth > 1 then
      tourLeaveValues pDepth - 1
   else
      put format("%s %d %f", the long id of me, the milliseconds, pi) into tText
      put the number of words of tText && the length of (tText & tText) into tText
   end if
end tourLeaveValues

on tour_screen
   tourShotScreen "00-screen-start"
end tour_screen

on tour_tools
   revIDEOpenPalette "tools"
   tourWait 500
   tourShotStack "revTools", "01-tools"
end tour_tools

on tour_tooltip_tools
   local tButton
   revIDEOpenPalette "tools"
   tourWait 300
   put tourControlNamed("revTools", "com.livecode.tool.Pointer") into tButton
   if tButton is empty or the tooltip of tButton is empty then put tourObjectWithTooltip("revTools") into tButton
   if tButton is empty then throw "no control of revTools has a tooltip"
   tourRecord "INFO tooltip" && the short name of tButton & ":" && tourJoin(the tooltip of tButton)
   tourHover tButton, "revTools"
   tourShotAround tButton, "revTools", "02-tooltip-tools"
   tourMouseAway
end tour_tooltip_tools

-- A shape of the Tools palette under the pointer: the palette turns the
-- icon of a classic object one colour (a colour overlay), which must not be
-- the colour of the palette
on tour_hover_tools
   local tButton
   revIDEOpenPalette "tools"
   tourWait 300
   put tourControlNamed("revTools", "com.livecode.interface.classic.RectangleGraphic") into tButton
   if tButton is empty then throw "no Rectangle Graphic in the Tools palette"
   tourHover tButton, "revTools"
   tourRecord "INFO hover" && the short name of tButton & ":" && tourJoin(the colorOverlay["color"] of tButton)
   tourShotAround tButton, "revTools", "02-hover-tools"
   tourMouseAway
end tour_hover_tools

-- Choosing one vector tool after another lights the one chosen (micmac,
-- openxtalk.org p=25846: the Line tile kept its light). Every vector tile
-- chooses the graphic tool, with the template graphic's style for its
-- shape, so going from one to another changes no tool and the engine
-- sends no newTool for the palette to follow. Line, Polygon, Curve and
-- Line again, by the palette's own mouseDown, in the classic look and in
-- the modern one
on tour_tools_vector
   local tFails, tShown
   revIDEOpenPalette "tools"
   tourToolsClassic
   tourWait 300
   put tourToolsVectorCheck("classic") into tFails
   dispatch function "tmIsModern" to stack "revTools"
   if it is "handled" then
      if tourToolsModern(260, false) is true then
         -- (the modern look shows the vector tools from its menu)
         put tourTmGroup("graphictools") is empty into tShown
         if tShown then dispatch "tmMenuPick" to stack "revTools" with "Vector Tools"
         put tourToolsVectorCheck("modern") after tFails
         if tShown then dispatch "tmMenuPick" to stack "revTools" with "Vector Tools"
      end if
      tourToolsClassic
   end if
   choose pointer tool
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_tools_vector

-- A line for each vector tile of the Tools palette, in the look pLook,
-- that does not choose its shape or is not lit once chosen after another
function tourToolsVectorCheck pLook
   local tName, tTile, tLight, tFails
   repeat for each item tName in "Line,Polygon,Curve,Line"
      put tourTmNamed("com.livecode.interface.classic." & tName & "Graphic") into tTile
      if tTile is empty or not the visible of tTile then
         put pLook & ": no" && tName && "tile shows" & return after tFails
         next repeat
      end if
      tourTmClick tTile
      tourWait 200
      put tourTmNamed("tool_hilite") into tLight
      tourRecord "INFO tools-vector" && pLook & ":" && tName && "chose the" && the tool && "with a" && \
            the style of the templateGraphic && "template; the light at" && the rect of tLight && "and the tile at" && the rect of tTile
      if the tool is not "graphic tool" or the style of the templateGraphic is not the cStyle of tTile then
         put pLook & ":" && tName && "chose the" && the tool && "with a" && the style of the templateGraphic && "template" & return after tFails
      end if
      if tLight is empty or not the visible of tLight or the rect of tLight is not the rect of tTile then
         put pLook & ":" && tName && "is not lit (the light is at" && the rect of tLight & ", the tile at" && the rect of tTile & ")" & return after tFails
      end if
   end repeat
   tourShotStack "revTools", "01b-tools-vector-" & pLook
   return tFails
end tourToolsVectorCheck

-- The Tools palette in its modern look (Tools > Modern Tools Palette):
-- at the size it first opens at, made wide, and wide with the names of
-- its objects. Each step puts the classic look back, which the other
-- steps expect. A release whose palette has no modern look is noted and
-- skipped.
on tour_tools_modern
   if tourToolsModern(empty, false) then
      tourShotStack "revTools", "01-tools-modern"
   end if
   tourToolsClassic
end tour_tools_modern

on tour_tools_modern_wide
   if tourToolsModern(340, false) then
      tourShotStack "revTools", "01-tools-modern-wide"
   end if
   tourToolsClassic
end tour_tools_modern_wide

on tour_tools_modern_names
   if tourToolsModern(380, true) then
      tourShotStack "revTools", "01-tools-modern-names"
      -- the vector and paint tools with their names, below the shapes,
      -- with the widgets and controls folded
      dispatch "tmMenuPick" to stack "revTools" with "Vector Tools"
      dispatch "tmMenuPick" to stack "revTools" with "Paint Tools"
      tourTmClick tourTmNamed("tmCapHit:widget")
      tourTmClick tourTmNamed("tmCapHit:classic")
      tourWait 300
      tourShotStack "revTools", "01-tools-modern-names-tools"
      tourTmClick tourTmNamed("tmCapHit:widget")
      tourTmClick tourTmNamed("tmCapHit:classic")
      dispatch "tmMenuPick" to stack "revTools" with "Vector Tools"
      dispatch "tmMenuPick" to stack "revTools" with "Paint Tools"
   end if
   tourToolsClassic
end tour_tools_modern_names

-- Large Icons, chosen in the palette's menu as a user does: the icons and
-- the tiles half as large again, and the palette as wide as two columns
-- need (a palette without the option is snapshotted as it is)
on tour_tools_modern_large
   if tourToolsModern(empty, false) then
      revIDESetPreference "revTools_modernLarge", false
      dispatch "tmMenuPick" to stack "revTools" with "Large Icons"
      tourWait 500
      tourRecord "INFO tools-modern-large" && revIDEGetPreference("revTools_modernLarge") && "rect" && the rect of stack "revTools"
      tourShotStack "revTools", "01-tools-modern-large"
      revIDESetPreference "revTools_modernLarge", false
   end if
   tourToolsClassic
end tour_tools_modern_large

-- Turns the modern look on, at its first size or pWidth wide, with or
-- without names; false when the palette has no modern look
function tourToolsModern pWidth, pNames
   revIDEOpenPalette "tools"
   tourWait 300
   dispatch function "tmIsModern" to stack "revTools"
   if it is not "handled" then
      tourRecord "INFO tools-modern: this palette has no modern look"
      return false
   end if
   revIDESetPreference "revTools_modernSize", empty
   revIDESetPreference "revTools_modernNames", pNames
   revIDESetPreference "revTools_modernFolded", empty
   revIDESetPreference "revTools_modernShow", empty
   revIDESetPreference "revTools_look", "modern"
   tourWait 800
   if pWidth is a number then
      set the width of stack "revTools" to pWidth
      set the left of stack "revTools" to item 1 of the working screenRect + 10
      tourWait 500
   end if
   tourRecord "INFO tools-modern rect" && the rect of stack "revTools" && "resizable" && the resizable of stack "revTools"
   return true
end tourToolsModern

command tourToolsClassic
   -- (an empty preference is the modern look, the default)
   if revIDEGetPreference("revTools_look") is not "classic" then
      revIDESetPreference "revTools_look", "classic"
      tourWait 500
   end if
end tourToolsClassic

-- Checks of the modern look, beside its snapshots: what it builds keeps
-- the classic look's names and properties (which the classic mouseDown,
-- the tutorial and Home use), its tiles fit the window at every size,
-- the filter, the folds, the sections, the names, choosing a tool and
-- making an object work, and switching back gives the classic look as it
-- was. Each check that fails is listed, and the step then fails.
-- A release whose palette has no modern look is noted and skipped.
local sTmClassic, sTmClassicPrefs, sTmChecks, sTmFails

-- The shapes and the vector tools in the order the palette shows them,
-- row by row from the left, the same on every disk: their names less
-- "com.livecode.interface.classic."
constant kTmShapeOrder = "FivePointStar,OvalGraphic,Arrow,TenPointStar,RectangleGraphic,RegularGraphic,RoundRectGraphic,SpeechBubble"
constant kTmVectorOrder = "CurveGraphic,PolygonGraphic,LineGraphic"

on tour_tools_modern_check
   local tModern, tName, tKey, tLine, tCount, tPlaced
   if not tourTmStart("tools-modern-check") then exit tour_tools_modern_check
   -- the classic look, as the other steps leave it
   tourToolsClassic
   put tourTmTiles() into sTmClassic
   put revIDEGetPreference("revTools_show") & "|" & revIDEGetPreference("revTools_columns") into sTmClassicPrefs
   tourTmCheck the number of elements of sTmClassic > 10, "the classic look has its tiles (" & the number of elements of sTmClassic & ")"
   tourTmCheck tourTmNamed("tmHeader") is empty, "the classic look has no modern controls"
   -- every shape and vector tool has its place. The palette took their
   -- order from the order the disk listed their definitions in, so on some
   -- Linux disks Rectangle and Speech Bubble stood in each other's place
   put tourTmShapesPlaced() into tPlaced
   tourRecord "INFO tools-modern-check: shapes" && tourTmReadingOrder("graphic") & "; vector tools" && tourTmReadingOrder("graphictools")
   if tPlaced then
      tourTmCheck tourTmReadingOrder("graphic") is kTmShapeOrder, \
            "the classic look's shapes stand in their order (" & tourTmReadingOrder("graphic") & ")"
      tourTmCheck tourTmReadingOrder("graphictools") is kTmVectorOrder, \
            "the classic look's vector tools stand in their order (" & tourTmReadingOrder("graphictools") & ")"
      -- and each has a number of its own for it, so that no two can change places
      tourTmCheck tourTmOwnOrders(revIDEGraphics()), "each shape has its own place in revIDEGraphics"
      tourTmCheck tourTmOwnOrders(revIDEGraphicTools()), "each vector tool has its own place in revIDEGraphicTools"
   else
      tourRecord "INFO tools-modern-check: this IDE gives the shapes no place of their own, they stand as its disk lists them; their order is not checked"
   end if

   if tourToolsModern(empty, false) is not true then throw "the modern look did not turn on"
   -- dark or light as the system is (on Apple silicon it took its light
   -- colours in the dark when the systemAppearance came back empty)
   if $OXT_TOUR_APPEARANCE is among the items of "light,dark" then
      tourTmCheck the cUsingTheme of stack "revTools" is $OXT_TOUR_APPEARANCE, \
            "the modern look is" && $OXT_TOUR_APPEARANCE && "as the system is (" & the cUsingTheme of stack "revTools" & ")"
   end if
   tourTmCheck the resizable of stack "revTools", "the modern look is resizable"
   tourTmCheck the minWidth of stack "revTools" >= 96 and the minHeight of stack "revTools" >= 160, \
         "the modern look has a smallest size (" & the minWidth of stack "revTools" & "," & the minHeight of stack "revTools" & ")"
   repeat for each item tName in "tmHeader,tmSearch,tmGrip,tmMenuBtn,tmFilter,contents,images,runedit,tool_hover,tool_hilite"
      tourTmCheck tourTmNamed(tName) is not empty, "the modern look has its" && tName
   end repeat
   repeat for each item tName in "toolsOVERRIDEmenu,divHeaderVectorShapes,divHeaderVectorTools,divHeaderPaintTools"
      tourTmCheck tourTmNamed(tName) is empty, "the classic" && tName && "is gone in the modern look"
   end repeat
   -- the sections it shows at first: widgets, controls and shapes
   repeat for each item tName in "widget,classic,graphic"
      tourTmCheck tourTmGroup(tName) is not empty, "the modern look shows the section" && tName && "at first"
   end repeat
   repeat for each item tName in "graphictools,paint"
      tourTmCheck tourTmGroup(tName) is empty, "the modern look hides the section" && tName && "at first"
   end repeat
   if tPlaced then
      tourTmCheck tourTmReadingOrder("graphic") is kTmShapeOrder, \
            "the modern look's shapes stand in their order (" & tourTmReadingOrder("graphic") & ")"
   end if
   -- the same names and properties as the classic look's
   put tourTmTiles() into tModern
   put 0 into tCount
   repeat for each key tKey in tModern
      if sTmClassic[tKey] is empty then next repeat
      add 1 to tCount
      tourTmCheck item 2 to -1 of tModern[tKey] is item 2 to -1 of sTmClassic[tKey], \
            tKey && "keeps its classic properties (" & item 2 to -1 of tModern[tKey] & " / " & item 2 to -1 of sTmClassic[tKey] & ")"
   end repeat
   repeat for each key tKey in sTmClassic
      if item 1 of sTmClassic[tKey] is among the items of "runedit,classic,graphic" then
         tourTmCheck tModern[tKey] is not empty, tKey && "of the classic section" && item 1 of sTmClassic[tKey] && "is in the modern look"
      end if
   end repeat
   tourTmCheck tCount >= 20, tCount && "tiles compared with the classic look's"
   repeat for each key tKey in tModern
      if item 1 of tModern[tKey] is "widget" then
         tourTmCheck tourTmNamed("tmIcon:" & tKey) is not empty or the icon of tourTmNamed(tKey) is not 0, "the widget" && tKey && "has an icon"
      end if
   end repeat
   -- a shape's icon is drawn, sharp at any size, where the classic look's
   -- is a picture of 12 to 14 points
   repeat for each key tKey in tModern
      if item 1 of tModern[tKey] is "graphic" then
         tourTmCheck tourTmShapeIcon(tKey) > 14, "the shape" && tKey && "has a drawn icon (" & tourTmShapeIcon(tKey) & ")"
      end if
   end repeat
   -- the icon images, which Home reads (the Browse tool's as a cursor)
   tourTmCheck tourTmNamed("com.livecode.tool.Browse.icon.png") is not empty, "the Browse tool's icon image is there"
   -- the tutorial's calls
   dispatch function "toolObjectName" to stack "revTools" with "Create Button"
   put the result into tName
   tourTmCheck tourTmNamed(tName) is not empty, "toolObjectName gives a tile (" & tName & ")"
   dispatch "disableTools" to stack "revTools"
   tourTmCheck the cDisabled of tourTmNamed("com.livecode.tool.Pointer") is true and \
         the cDisabled of tourTmNamed("com.livecode.interface.classic.Button") is true, "disableTools disables the tiles"
   dispatch "enableTools" to stack "revTools"
   tourTmCheck the cDisabled of tourTmNamed("com.livecode.tool.Pointer") is not true and \
         the cDisabled of tourTmNamed("com.livecode.interface.classic.Button") is not true, "enableTools enables them again"
   dispatch "isolateTool" to stack "revTools" with "com.livecode.interface.classic.Field"
   tourTmCheck the cDisabled of tourTmNamed("com.livecode.interface.classic.Field") is not true and \
         the cDisabled of tourTmNamed("com.livecode.interface.classic.Button") is true, "isolateTool leaves one tile enabled"
   dispatch "enableTools" to stack "revTools"
   tourTmLayoutOK "at its first size"
   tourTmFinish "tools-modern-check"
end tour_tools_modern_check

-- Sizes: the tiles fit the window at each width, in more columns when
-- wider; what doesn't fit its height scrolls; the size is kept
on tour_tools_modern_sizes
   local tW, tCols, tLast, tMax, tTop, tShape, tWidget
   if not tourTmStart("tools-modern-sizes") then exit tour_tools_modern_sizes
   if tourToolsModern(empty, false) is not true then throw "the modern look did not turn on"
   put 0 into tLast
   repeat for each item tW in "96,120,170,240,400,700"
      set the rect of stack "revTools" to 40, 120, 40 + tW, 120 + 520
      tourWait 150
      tourTmLayoutOK "at" && the width of stack "revTools" & "x" & the height of stack "revTools"
      put tourTmColumns("classic") into tCols
      tourTmCheck tCols >= tLast, "the controls take as many columns or more when wider (" & tCols && "at" && tW & ")"
      put tCols into tLast
   end repeat
   tourTmCheck tLast >= 6, "a wide palette shows its controls in many columns (" & tLast & ")"
   -- names: one column of names when narrow, more when wide
   revIDESetPreference "revTools_modernNames", true
   set the rect of stack "revTools" to 40, 120, 40 + 170, 120 + 520
   tourWait 200
   tourTmLayoutOK "with names, narrow"
   tourTmCheck tourTmColumns("classic") is 1, "names in one column when narrow (" & tourTmColumns("classic") & ")"
   tourTmNamesWhole "narrow"
   -- the width of the names snapshot, where two long names were cut off
   set the rect of stack "revTools" to 40, 120, 40 + 390, 120 + 520
   tourWait 200
   tourTmLayoutOK "with names, at 390"
   tourTmNamesWhole "at 390"
   set the rect of stack "revTools" to 40, 120, 40 + 640, 120 + 520
   tourWait 200
   tourTmLayoutOK "with names, wide"
   tourTmNamesWhole "wide"
   tourTmCheck tourTmColumns("classic") >= 3, "names in columns when wide (" & tourTmColumns("classic") & ")"
   -- every section, turned on as the menu's Vector Tools and Paint Tools
   -- do: a paint tool's name is its tooltip's first part, where the whole
   -- tooltip was cut off
   dispatch "tmMenuPick" to stack "revTools" with "Vector Tools"
   dispatch "tmMenuPick" to stack "revTools" with "Paint Tools"
   tourTmCheck tourTmGroup("graphictools") is not empty and tourTmGroup("paint") is not empty, \
         "the vector and paint tools are shown (" & revIDEGetPreference("revTools_modernShow") & ")"
   set the rect of stack "revTools" to 40, 120, 40 + 170, 120 + 520
   tourWait 300
   tourTmLayoutOK "with names and every section, narrow"
   tourTmNamesWhole "with every section, narrow"
   set the rect of stack "revTools" to 40, 120, 40 + 390, 120 + 520
   tourWait 200
   tourTmLayoutOK "with names and every section, at 390"
   tourTmNamesWhole "with every section, at 390"
   tourTmCheck the text of tourTmNamed("tmLabel:com.livecode.tool.Pencil") is "Pencil Tool", \
         "a paint tool's name is its tooltip's first part (" & the text of tourTmNamed("tmLabel:com.livecode.tool.Pencil") & ")"
   -- and a tool setting's is short, where its tooltip, a sentence, was
   -- cut off once the palette was made narrower (openxtalk.org p=25435)
   tourTmCheck the text of tourTmNamed("tmLabel:com.livecode.tool.PolygonSides") is "Polygon Sides" \
         and the text of tourTmNamed("tmLabel:com.livecode.tool.RoundRadius") is "Corner Radius", \
         "a tool setting's name is short (" & the text of tourTmNamed("tmLabel:com.livecode.tool.PolygonSides") & \
         "," && the text of tourTmNamed("tmLabel:com.livecode.tool.RoundRadius") & ")"
   dispatch "tmMenuPick" to stack "revTools" with "Vector Tools"
   dispatch "tmMenuPick" to stack "revTools" with "Paint Tools"
   revIDESetPreference "revTools_modernNames", false
   -- short: it scrolls with the wheel, and no further than its end
   set the rect of stack "revTools" to 40, 120, 40 + 120, 120 + 200
   tourWait 200
   tourTmLayoutOK "short"
   tourTmCheck the visible of tourTmNamed("tmThumb"), "a short palette shows its scroll thumb"
   send "rawKeyDown 65308" to card 1 of stack "revTools"
   tourTmCheck the vScroll of tourTmNamed("contents") > 0, "the wheel scrolls it (" & the vScroll of tourTmNamed("contents") & ")"
   repeat 200 times
      send "rawKeyDown 65308" to card 1 of stack "revTools"
   end repeat
   put the vScroll of tourTmNamed("contents") into tMax
   tourTmCheck tMax > 0 and tMax < 4000, "it scrolls no further than its end (" & tMax & ")"
   put the bottom of tourTmNamed("contents") into tTop
   tourTmCheck tourTmLowestTile() <= tTop + 2 and tourTmLowestTile() >= tTop - 120, \
         "scrolled to its end, its last tile is at the bottom (" & tourTmLowestTile() && tTop & ")"
   repeat 200 times
      send "rawKeyDown 65309" to card 1 of stack "revTools"
   end repeat
   tourTmCheck the vScroll of tourTmNamed("contents") is 0, "it scrolls back to its top"
   -- tall: no thumb
   set the rect of stack "revTools" to 40, 120, 40 + 400, 120 + 600
   tourWait 200
   tourTmCheck not the visible of tourTmNamed("tmThumb"), "a palette tall enough shows no thumb"
   -- Large Icons, from the menu: the tiles and the drawn icons half as
   -- large again, still fitting, and back again
   revIDESetPreference "revTools_modernLarge", false
   set the rect of stack "revTools" to 40, 120, 40 + 260, 120 + 520
   tourWait 200
   put tourTmShapeIcon("com.livecode.interface.classic.OvalGraphic") into tShape
   put the width of widget 1 of tourTmGroup("widget") into tWidget
   dispatch "tmMenuPick" to stack "revTools" with "Large Icons"
   tourWait 300
   tourTmCheck revIDEGetPreference("revTools_modernLarge") is true, "the menu turns Large Icons on"
   tourTmLayoutOK "with Large Icons"
   tourTmCheck tShape > 14 and tourTmShapeIcon("com.livecode.interface.classic.OvalGraphic") is round(tShape * 1.5), \
         "with Large Icons a shape's icon is drawn half as large again (" & tShape && "and" && \
         tourTmShapeIcon("com.livecode.interface.classic.OvalGraphic") & ")"
   tourTmCheck the width of widget 1 of tourTmGroup("widget") is round(tWidget * 1.5), \
         "and a widget's icon (" & tWidget && "and" && the width of widget 1 of tourTmGroup("widget") & ")"
   dispatch "tmMenuPick" to stack "revTools" with "Large Icons"
   tourWait 300
   tourTmCheck revIDEGetPreference("revTools_modernLarge") is false and \
         tourTmShapeIcon("com.livecode.interface.classic.OvalGraphic") is tShape, "the menu turns Large Icons off again"
   tourTmLayoutOK "after Large Icons"
   -- the size is kept for the next time
   set the rect of stack "revTools" to 40, 120, 40 + 260, 120 + 420
   tourWait 1200
   tourTmCheck revIDEGetPreference("revTools_modernSize") is "260,420", "its size is kept (" & revIDEGetPreference("revTools_modernSize") & ")"
   revIDESetPreference "revTools_look", "classic"
   tourWait 400
   revIDESetPreference "revTools_look", "modern"
   tourWait 600
   tourTmCheck the width of stack "revTools" is 260 and the height of stack "revTools" is 420, \
         "it opens again at the size kept (" & the width of stack "revTools" & "," & the height of stack "revTools" & ")"
   tourTmFinish "tools-modern-sizes"
end tour_tools_modern_sizes

-- The height the modern look takes when it first opens, at the place the
-- IDE gives the palette (revIDEPositionPalette; cToolsTopLeft in
-- home.livecodescript): as tall as there is room for below that, so that it
-- stays there. Up to 0.2.10 it took the height for where the palette was
-- before, higher up. It was too tall for its place then and was moved up,
-- where a tall title bar, as KDE's, covered the lower edge of the menu bar.
on tour_tools_modern_place
   local tPlace, tBottom, tWas, tRect
   if not tourTmStart("tools-modern-place") then exit tour_tools_modern_place
   if tourToolsModern(empty, true) is not true then throw "the modern look did not turn on"
   put the topLeft of stack "revTools" into tWas
   put revIDEGetPreference("cToolsTopLeft") into tPlace
   put item 4 of line (the screen of stack "revTools") of the working screenRects into tBottom
   -- higher up and as tall as the screen has room for there, then with no
   -- size and no place kept, as on a first start (the palette keeps its
   -- size 600 milliseconds after it changed)
   set the rect of stack "revTools" to 10, 60, 210, tBottom - 8
   tourWait 900
   close stack "revTools"
   tourWait 200
   revIDESetPreference "revTools_modernSize", empty
   revIDESetPreference "palette_rect_revTools", empty
   revIDEOpenPalette "tools"
   tourWait 500
   put the rect of stack "revTools" into tRect
   tourRecord "INFO tools-modern-place" && tRect & ", the place" && tPlace & ", the screen's bottom" && tBottom
   -- (a window manager may move it by the width of a frame)
   tourTmCheck item 2 of tRect >= item 2 of tPlace - 10, "it stays at its place (" & tRect & "; the place" && tPlace & ")"
   tourTmCheck item 4 of tRect <= tBottom, "it ends on the screen (" & tRect & "; the bottom" && tBottom & ")"
   tourTmCheck item 4 of tRect >= tBottom - 40 or not the visible of tourTmNamed("tmThumb"), \
         "it is as tall as there is room for (" & tRect & "; the bottom" && tBottom & ")"
   set the topLeft of stack "revTools" to tWas
   tourTmFinish "tools-modern-place"
end tour_tools_modern_place

-- Use: the filter, a fold, the sections, choosing a tool, the pointer
-- over a tile, a double click making an object, the Tools menu
on tour_tools_modern_use
   local tAll, tShown, tObj, tStack, tCount, tShow, tTime
   if not tourTmStart("tools-modern-use") then exit tour_tools_modern_use
   if tourToolsModern(260, false) is not true then throw "the modern look did not turn on"
   set the height of stack "revTools" to 600
   tourWait 200
   put tourTmShownTiles() into tAll
   dispatch "tmSetFilter" to stack "revTools" with "button"
   put tourTmShownTiles() into tShown
   tourTmCheck tShown > 0 and tShown < tAll, "the filter keeps only what matches (" & tShown && "of" && tAll & ")"
   tourTmCheck the visible of tourTmNamed("com.livecode.interface.classic.Button") and \
         not the visible of tourTmNamed("com.livecode.interface.classic.Field"), "the filter shows Button and not Field"
   tourTmCheck the visible of tourTmNamed("tmFilterClear") and not the visible of tourTmNamed("tmFilterHint"), "a filter shows its clear button"
   tourTmLayoutOK "filtered"
   dispatch "tmSetFilter" to stack "revTools" with "zzqq"
   tourTmCheck tourTmShownTiles() is 0 and the visible of tourTmNamed("tmEmpty"), "nothing matching says so"
   tourTmClick tourTmNamed("tmFilterClear")
   tourTmCheck tourTmShownTiles() is tAll and not the visible of tourTmNamed("tmEmpty") and field "tmFilter" of stack "revTools" is empty, \
         "clearing the filter shows everything again"
   -- typing in the filter
   put "graph" into field "tmFilter" of stack "revTools"
   dispatch "textChanged" to field "tmFilter" of stack "revTools"
   tourTmCheck tourTmShownTiles() > 0 and tourTmShownTiles() < tAll, "typing in the filter filters (" & tourTmShownTiles() & ")"
   send "rawKeyDown 65307" to field "tmFilter" of stack "revTools"
   tourTmCheck tourTmShownTiles() is tAll, "Esc clears the filter"
   -- a fold
   tourTmClick tourTmNamed("tmCapHit:classic")
   tourTmCheck not the visible of tourTmGroup("classic") and "classic" is among the items of revIDEGetPreference("revTools_modernFolded"), "a caption folds its section"
   tourTmLayoutOK "folded"
   tourTmClick tourTmNamed("tmCapHit:classic")
   tourTmCheck the visible of tourTmGroup("classic") and "classic" is not among the items of revIDEGetPreference("revTools_modernFolded"), "and unfolds it"
   -- the sections from its menu (a rebuild of the palette, timed)
   put the milliseconds into tTime
   dispatch "tmMenuPick" to stack "revTools" with "Paint Tools"
   tourRecord "INFO tools-modern-use: a section shown in" && the milliseconds - tTime && "ms"
   dispatch "tmMenuPick" to stack "revTools" with "Vector Tools"
   tourTmCheck tourTmGroup("paint") is not empty and tourTmGroup("graphictools") is not empty, "the menu shows the paint and vector tools"
   tourTmLayoutOK "with every section"
   dispatch "tmMenuPick" to stack "revTools" with "Widgets"
   tourTmCheck tourTmGroup("widget") is empty, "the menu hides the widgets"
   dispatch "tmMenuPick" to stack "revTools" with "Widgets"
   tourTmCheck tourTmGroup("widget") is not empty, "and shows them again"
   tourTmCheck revIDEGetPreference("revTools_show") & "|" & revIDEGetPreference("revTools_columns") is sTmClassicPrefs, \
         "the classic look's settings are untouched (" & revIDEGetPreference("revTools_show") & ")"
   tourTmCheck not the lockScreen, "the screen is not left locked (" & the lockScreen & ")"
   -- choosing a tool lights its tile, and Run and Edit theirs
   tourTmClick tourTmNamed("com.livecode.tool.Pencil")
   tourWait 100
   tourTmCheck the tool is "pencil tool", "the Pencil tile chooses the pencil tool (" & the tool & ")"
   tourTmCheck the visible of tourTmNamed("tool_hilite") and the rect of tourTmNamed("tool_hilite") is the rect of tourTmNamed("com.livecode.tool.Pencil"), \
         "the Pencil tile is lit (" & the visible of tourTmNamed("tool_hilite") && the rect of tourTmNamed("tool_hilite") && the rect of tourTmNamed("com.livecode.tool.Pencil") & ")"
   choose browse tool
   tourWait 100
   tourTmCheck not the visible of tourTmNamed("tool_hilite"), "no tool tile is lit in Run mode"
   tourTmCheck the visible of tourTmNamed("tmSegHilite") and the rect of tourTmNamed("tmSegHilite") is the rect of tourTmNamed("com.livecode.tool.Browse"), \
         "Run is lit in Run mode (" & the visible of tourTmNamed("tmSegHilite") && the rect of tourTmNamed("tmSegHilite") && the rect of tourTmNamed("com.livecode.tool.Browse") & ")"
   choose pointer tool
   tourWait 100
   tourTmCheck the rect of tourTmNamed("tmSegHilite") is the rect of tourTmNamed("com.livecode.tool.Pointer"), "Edit is lit in Edit mode"
   -- the pointer over a tile
   put tourTmNamed("com.livecode.interface.classic.Field") into tObj
   send "mouseEnter" to tObj
   tourTmCheck the visible of tourTmNamed("tool_hover") and the rect of tourTmNamed("tool_hover") is the rect of tObj, "the tile under the pointer shows"
   send "mouseLeave" to tObj
   tourTmCheck not the visible of tourTmNamed("tool_hover"), "and stops showing when it leaves"
   -- a double click makes the object on the stack in front
   put "OXT Tour Tools Check" into tStack
   if there is a stack tStack then delete stack tStack
   create stack tStack
   set the rect of stack tStack to 500, 200, 900, 500
   go stack tStack
   tourWait 300
   put the number of fields of card 1 of stack tStack into tCount
   send "mouseDoubleUp 1" to tObj
   tourWait 300
   tourTmCheck the number of fields of card 1 of stack tStack is tCount + 1, "a double click on Field makes a field (" & tCount && "then" && the number of fields of card 1 of stack tStack & ")"
   delete stack tStack
   choose pointer tool
   -- Tools > Paint and Draw Tools
   if there is a stack "revMenuBar" then
      put tourTmGroup("paint") is not empty into tShow
      tourTmCheck tourTmMenuChecked("Paint and Draw Tools") is tShow, "Tools > Paint and Draw Tools is checked when the paint tools show"
      tourTmCheck tourTmMenuChecked("Modern Tools Palette") is true, "Tools > Modern Tools Palette is checked"
      dispatch "revMenubarToolsMenuPick" to stack "revMenuBar" with "paint and draw tools"
      tourTmCheck (tourTmGroup("paint") is not empty) is not tShow, "Tools > Paint and Draw Tools shows or hides the paint tools"
      tourTmCheck tourTmMenuChecked("Paint and Draw Tools") is not tShow, "and its check follows"
      dispatch "revMenubarToolsMenuPick" to stack "revMenuBar" with "paint and draw tools"
      tourTmCheck (tourTmGroup("paint") is not empty) is tShow, "and again"
      tourTmCheck tourTmMenuChecked("Paint and Draw Tools") is tShow, "and its check again"
      tourTmCheck revIDEGetPreference("revTools_show") & "|" & revIDEGetPreference("revTools_columns") is sTmClassicPrefs, \
            "the classic look's settings are still untouched"
   end if
   tourTmFinish "tools-modern-use"
end tour_tools_modern_use

-- Drawn icons: every control and tool, in every section, has a drawn
-- icon (tmDrawnIconSvg) where it had a picture, at its size and half as
-- large again with Large Icons; the fill colour tool still shows the
-- colour chosen (revToolsOptionClicked's colorOverlay tints its white);
-- the pictures that Home reads are still there; and the menu's Drawn
-- Icons off puts the classic look's pictures back, and on draws again
on tour_tools_modern_drawn
   local tObj, tCount, tSize, tFill, tView
   if not tourTmStart("tools-modern-drawn") then exit tour_tools_modern_drawn
   if tourToolsModern(260, false) is not true then throw "the modern look did not turn on"
   revIDESetPreference "revTools_modernShow", "classic,graphictools,paint"
   dispatch "tmGenerate" to stack "revTools"
   dispatch "tmLayout" to stack "revTools"
   tourWait 300
   repeat for each item tView in "classic,graphictools,graphictoolscontrols,paint,paintcontrols"
      repeat for each line tObj in tourTmGroupTiles(tView)
         add 1 to tCount
         put tourTmDrawnIcon(tObj) into tSize
         if tView is "classic" then
            tourTmCheck tSize is 22, "the control" && the short name of tObj && "has a drawn icon of 22 (" & tSize & ")"
         else
            tourTmCheck tSize is 20, "the tool" && the short name of tObj && "of" && tView && "has a drawn icon of 20 (" & tSize & ")"
         end if
      end repeat
   end repeat
   tourTmCheck tCount >= 40, tCount && "controls and tools looked at"
   tourTmCheck tourTmNamed("com.livecode.tool.Browse.icon.png") is not empty and \
         tourTmNamed("com.livecode.interface.classic.Button.icon.png") is not empty, "the icon pictures are still there"
   -- the fill colour, as revToolsOptionClicked shows it
   put line 1 of tourTmGroupTiles("graphictoolscontrols") into tFill
   repeat for each line tObj in tourTmGroupTiles("graphictoolscontrols")
      if the cToolName of tObj is "graphic fill color tool" then put tObj into tFill
   end repeat
   tourTmCheck the cToolName of tFill is "graphic fill color tool", "the graphic fill colour tool is there"
   tourTmCheck tourRedness(tFill) < 40, "the fill colour tool is not red before a colour is chosen (" & tourRedness(tFill) & ")"
   set the colorOverlay["color"] of tFill to "255,0,0"
   set the colorOverlay["blendMode"] of tFill to "multiply"
   tourWait 200
   tourTmCheck tourRedness(tFill) > 100, "red chosen, the fill colour tool shows red (" & tourRedness(tFill) & ")"
   set the colorOverlay of tFill to empty
   -- Large Icons
   dispatch "tmMenuPick" to stack "revTools" with "Large Icons"
   tourWait 300
   tourTmCheck tourTmDrawnIcon(tourTmNamed("com.livecode.interface.classic.Field")) is 33 and \
         tourTmDrawnIcon(tourTmNamed("com.livecode.tool.Pencil")) is 30, "Large Icons draws them half as large again"
   tourTmLayoutOK "large, drawn"
   dispatch "tmMenuPick" to stack "revTools" with "Large Icons"
   tourWait 300
   -- Drawn Icons off and on
   dispatch "tmMenuPick" to stack "revTools" with "Drawn Icons"
   tourWait 300
   tourTmCheck revIDEGetPreference("revTools_modernPictures") is true, "the menu turns Drawn Icons off"
   put the long id of image "com.livecode.interface.classic.Field.icon.png" of stack "revTools" into tObj
   tourTmCheck tourTmDrawnIcon(tourTmNamed("com.livecode.interface.classic.Field")) is empty and \
         the icon of tourTmNamed("com.livecode.interface.classic.Field") is the short id of tObj, "off, a control shows its picture"
   tourTmCheck tourTmDrawnIcon(tourTmNamed("com.livecode.tool.Pencil")) is empty, "off, a tool shows its picture"
   tourTmLayoutOK "pictures"
   tourShotStack "revTools", "01-tools-modern-pictures"
   dispatch "tmMenuPick" to stack "revTools" with "Drawn Icons"
   tourWait 300
   tourTmCheck revIDEGetPreference("revTools_modernPictures") is false and \
         tourTmDrawnIcon(tourTmNamed("com.livecode.interface.classic.Field")) is 22, "and on, draws them again"
   tourShotStack "revTools", "01-tools-modern-drawn"
   tourTmFinish "tools-modern-drawn"
end tour_tools_modern_drawn

-- Switching: back and forth a few times, the modern look builds the same
-- each time, and the classic look comes back as it was
on tour_tools_modern_switch
   local tFirst, tN, tClassic, tKey, tDiff
   if not tourTmStart("tools-modern-switch") then exit tour_tools_modern_switch
   if tourToolsModern(empty, false) is not true then throw "the modern look did not turn on"
   put the number of controls of card 1 of stack "revTools" into tFirst
   repeat 3 times
      revIDESetPreference "revTools_look", "classic"
      tourWait 200
      revIDESetPreference "revTools_look", "modern"
      tourWait 200
   end repeat
   put the number of controls of card 1 of stack "revTools" into tN
   tourTmCheck tN is tFirst, "the modern look builds the same each time (" & tFirst && "then" && tN && "controls)"
   -- from the Tools menu
   if there is a stack "revMenuBar" then
      dispatch "revMenubarToolsMenuPick" to stack "revMenuBar" with "Modern Tools Palette"
      tourTmCheck revIDEGetPreference("revTools_look") is "classic", "Tools > Modern Tools Palette turns it off"
      dispatch "revMenubarToolsMenuPick" to stack "revMenuBar" with "Modern Tools Palette"
      tourTmCheck revIDEGetPreference("revTools_look") is "modern", "and on"
   end if
   -- the modern menu's Classic Look
   dispatch "tmMenuPick" to stack "revTools" with "Classic Look"
   tourWait 500
   tourTmCheck revIDEGetPreference("revTools_look") is "classic", "the menu's Classic Look turns it off"
   put tourTmTiles() into tClassic
   repeat for each key tKey in sTmClassic
      if tClassic[tKey] is not sTmClassic[tKey] then put tKey & ": " & tClassic[tKey] && "/" && sTmClassic[tKey] & "; " after tDiff
   end repeat
   repeat for each key tKey in tClassic
      if sTmClassic[tKey] is empty then put tKey & " is new; " after tDiff
   end repeat
   tourTmCheck tDiff is empty, "the classic look comes back as it was" && tDiff
   tourTmCheck tourTmNamed("tmHeader") is empty and tourTmNamed("tmGrip") is empty and tourTmNamed("tmThumb") is empty, "and with nothing of the modern look"
   tourTmCheck tourTmNamed("toolsOVERRIDEmenu") is not empty, "and with its own options button"
   tourTmCheck revIDEGetPreference("revTools_show") & "|" & revIDEGetPreference("revTools_columns") is sTmClassicPrefs, "and its own settings"
   -- a look changed while the palette is closed, when it hears no
   -- preference: it opens in that look, with nothing of the other one
   -- (the classic look stopped at an error on the modern look's controls)
   close stack "revTools"
   revIDESetPreference "revTools_look", "modern"
   revIDEOpenPalette "tools"
   tourWait 600
   tourTmCheck tourTmNamed("tmHeader") is not empty and tourTmNamed("toolsOVERRIDEmenu") is empty, \
         "a palette closed in the classic look opens in the modern look chosen meanwhile"
   close stack "revTools"
   revIDESetPreference "revTools_look", "classic"
   revIDEOpenPalette "tools"
   tourWait 600
   tourTmCheck tourTmNamed("tmHeader") is empty and tourTmNamed("toolsOVERRIDEmenu") is not empty, \
         "and one closed in the modern look opens in the classic look chosen meanwhile"
   tourTmFinish "tools-modern-switch"
   tourTmReset
end tour_tools_modern_switch

-- The names are on by default (0.2.7-rc.6.15): a fresh profile, which has
-- chosen nothing and kept no size, opens the modern look as one column of
-- icons with their names, kTmNamesWidth (200) wide, and saves the choice.
-- A profile that has used the modern look (a size kept) and never chose
-- keeps its icons alone, and a saved choice of either is kept as it is
on tour_tools_modern_default
   local tWidth
   if not tourTmStart("tools-modern-default") then exit tour_tools_modern_default
   -- a fresh profile
   tourToolsDefaultOpen empty, empty
   tourTmCheck revIDEGetPreference("revTools_modernNames") is true, \
         "a fresh profile shows the names, and saves it (" & revIDEGetPreference("revTools_modernNames") & ")"
   put the width of stack "revTools" into tWidth
   tourTmCheck tWidth is 200, "and opens 200 wide (" & tWidth & ")"
   tourTmCheck tourTmColumns("widget") is 1 and tourTmColumns("classic") is 1, \
         "in one column (" & tourTmColumns("widget") & "," && tourTmColumns("classic") & ")"
   tourTmLayoutOK "by default"
   tourTmNamesWhole "by default"
   tourShotStack "revTools", "01-tools-modern-default"
   -- opened again, with the size it kept, it is as it was
   close stack "revTools"
   revIDEOpenPalette "tools"
   tourWait 600
   tourTmCheck revIDEGetPreference("revTools_modernNames") is true and tourTmColumns("classic") is 1, \
         "opened again, it shows the names in one column"
   -- a profile that has used the modern look, at 120 wide, and never chose
   tourToolsDefaultOpen empty, "120,500"
   tourTmCheck revIDEGetPreference("revTools_modernNames") is false, \
         "a profile that used the modern look keeps its icons alone (" & revIDEGetPreference("revTools_modernNames") & ")"
   tourTmCheck the width of stack "revTools" is 120, "at its own width (" & the width of stack "revTools" & ")"
   -- a saved choice is kept, with no size kept as with one
   tourToolsDefaultOpen false, empty
   tourTmCheck revIDEGetPreference("revTools_modernNames") is false and the width of stack "revTools" is 120, \
         "a saved choice of no names is kept (" & revIDEGetPreference("revTools_modernNames") & "," && the width of stack "revTools" & ")"
   tourToolsDefaultOpen true, "380,500"
   tourTmCheck revIDEGetPreference("revTools_modernNames") is true and the width of stack "revTools" is 380, \
         "and one of names, at its own width (" & revIDEGetPreference("revTools_modernNames") & "," && the width of stack "revTools" & ")"
   tourTmFinish "tools-modern-default"
   tourTmReset
end tour_tools_modern_default

-- A widget installed or uninstalled shows, or goes, in the Tools palette
-- at once, in either look (bwmilby, forum, 2026-11-07): up to
-- 0.2.7-rc.6.18 the palette heard nothing of it, and only a switch of
-- look or a restart showed it. The Spinner, which no step of the tour
-- uses, is unloaded and loaded again as the Extension Manager's uninstall
-- and install do (revIDEExtensionUnload, revIDEExtensionReload), with the
-- palette open in each look and then while it is closed. A library
-- loaded again leaves the palette as it is: the tile is the same control
-- (not made again) afterwards. The Spinner is loaded again whatever fails
constant kTourWidgetID = "com.livecode.widget.spinner"
constant kTourWidgetLibrary = "com.livecode.library.diff"

on tour_tools_widget_install
   local tLook, tTile, tFirst, tError, tShowWas
   if not tourTmStart("tools-widget-install") then exit tour_tools_widget_install
   if revIDEExtensionProperty(kTourWidgetID, "status") is not "installed" then
      throw kTourWidgetID && "is not loaded (" & revIDEExtensionProperty(kTourWidgetID, "status") & ")"
   end if
   tourWidgetBatch
   try
      repeat for each item tLook in "modern,classic"
         if tLook is "modern" then
            if tourToolsModern(empty, false) is not true then throw "the modern look did not turn on"
            put kTourWidgetID into tTile
         else
            tourToolsClassic
            put tourClassicShowWidgets() into tShowWas
            put kTourWidgetID into tTile
         end if
         tourTmCheck tourTmNamed(tTile) is not empty, tLook && "look: the Spinner is on the palette to start with (" & \
               revIDEGetPreference("revTools_show") & ")"
         revIDEExtensionUnload kTourWidgetID
         tourWidgetBatch
         tourTmCheck revIDEExtensionProperty(kTourWidgetID, "status") is not "installed", \
               tLook && "look: the Spinner unloads (" & revIDEExtensionProperty(kTourWidgetID, "status") & ")"
         tourTmCheck tourTmNamed(tTile) is empty, tLook && "look: a widget uninstalled goes from the palette at once"
         revIDEExtensionReload kTourWidgetID
         tourWidgetBatch
         tourTmCheck revIDEExtensionProperty(kTourWidgetID, "status") is "installed", \
               tLook && "look: the Spinner loads again (" & revIDEExtensionProperty(kTourWidgetID, "status") & ":" && \
               revIDEExtensionProperty(kTourWidgetID, "error") & ")"
         tourTmCheck tourTmNamed(tTile) is not empty, tLook && "look: a widget installed shows on the palette at once"
         if tLook is "modern" then tourShotStack "revTools", "01-tools-widget-install"
         -- a library changes nothing the palette shows
         put tourTmNamed(tTile) into tFirst
         if revIDEExtensionProperty(kTourWidgetLibrary, "status") is "installed" then
            revIDEExtensionUnload kTourWidgetLibrary
            revIDEExtensionReload kTourWidgetLibrary
            tourWidgetBatch
            tourTmCheck tFirst is not empty and tourTmNamed(tTile) is tFirst, \
                  tLook && "look: a library loaded again leaves the palette as it was (" & tFirst && "then" && tourTmNamed(tTile) & ")"
         end if
      end repeat
      -- closed meanwhile (in the classic look): it hears nothing while it
      -- is closed, and shows what changed when it opens again
      close stack "revTools"
      revIDEExtensionUnload kTourWidgetID
      tourWidgetBatch
      revIDEOpenPalette "tools"
      tourWait 600
      tourTmCheck tourTmNamed(kTourWidgetID) is empty, "a widget uninstalled while the palette was closed is gone when it opens"
      close stack "revTools"
      revIDEExtensionReload kTourWidgetID
      tourWidgetBatch
      revIDEOpenPalette "tools"
      tourWait 600
      tourTmCheck tourTmNamed(kTourWidgetID) is not empty, "a widget installed while the palette was closed is there when it opens"
   catch tError
      tourTmCheck false, "error:" && tourJoin(tError)
   end try
   tourClassicShowRestore tShowWas
   if revIDEExtensionProperty(kTourWidgetID, "status") is not "installed" then
      revIDEExtensionReload kTourWidgetID
      tourWidgetBatch
   end if
   if revIDEExtensionProperty(kTourWidgetLibrary, "status") is "unloaded" then
      revIDEExtensionReload kTourWidgetLibrary
      tourWidgetBatch
   end if
   if there is not a stack "revTools" or the mode of stack "revTools" is 0 then revIDEOpenPalette "tools"
   tourTmFinish "tools-widget-install"
   tourTmReset
end tour_tools_widget_install

-- Brian's own way (bwmilby, forum, 2026-11-07): a widget made in the
-- Extension Builder and put in with its Install button
-- (revIDEDeveloperExtensionInstall, which packages the folder and installs
-- the package with revIDEExtensionInstall) shows on the Tools palette at
-- once, and the Extension Manager's Uninstall (revIDEExtensionUninstall,
-- which deletes it) takes it away at once, in each look. The widget is
-- written and compiled here, as the Extension Builder compiles a folder it
-- opens (revIDEDeveloperExtension); a build with no lc-compile beside the
-- IDE says so and skips the step
constant kTourBuilderWidget = "org.openxtalk.tour.palettewidget"

on tour_tools_widget_builder
   local tFolder, tLook, tTile, tTry, tError, tShowWas
   if not tourTmStart("tools-widget-builder") then exit tour_tools_widget_builder
   put tourBuilderWidgetFolder() into tFolder
   if tFolder is empty then
      tourRecord "INFO tools-widget-builder: the widget did not compile here (no lc-compile?); skipped"
      tourTmReset
      exit tour_tools_widget_builder
   end if
   try
      repeat for each item tLook in "modern,classic"
         if tLook is "modern" then
            if tourToolsModern(empty, false) is not true then throw "the modern look did not turn on"
            put kTourBuilderWidget into tTile
         else
            tourToolsClassic
            put tourClassicShowWidgets() into tShowWas
            put kTourBuilderWidget into tTile
         end if
         tourTmCheck tourTmNamed(tTile) is empty, tLook && "look: the test widget is not on the palette before it is installed"
         revIDEDeveloperExtensionInstall tFolder
         repeat with tTry = 1 to 50
            if revIDEExtensionProperty(kTourBuilderWidget, "status") is "installed" then exit repeat
            tourWait 100
         end repeat
         tourWidgetBatch
         tourTmCheck revIDEExtensionProperty(kTourBuilderWidget, "status") is "installed", \
               tLook && "look: the Extension Builder's Install installs it (" & revIDEExtensionProperty(kTourBuilderWidget, "status") & ")"
         tourTmCheck tourTmNamed(tTile) is not empty, tLook && "look: a widget installed from the Extension Builder shows on the palette at once"
         if tLook is "modern" then tourShotStack "revTools", "01-tools-widget-builder"
         revIDEExtensionUninstall kTourBuilderWidget
         tourWidgetBatch
         tourTmCheck tourTmNamed(tTile) is empty, tLook && "look: a widget uninstalled in the Extension Manager goes from the palette at once"
      end repeat
   catch tError
      tourTmCheck false, "error:" && tourJoin(tError)
   end try
   tourClassicShowRestore tShowWas
   if revIDEExtensionProperty(kTourBuilderWidget, "status") is not empty then
      revIDEExtensionUninstall kTourBuilderWidget
      tourWidgetBatch
   end if
   tourTmFinish "tools-widget-builder"
   tourTmReset
end tour_tools_widget_builder

-- The classic look shows widgets only when its Show Sections setting
-- (revTools_show) lists them, and a fresh profile's does not (Home's
-- default is classic,graphictools,runedit,graphic,paint), so the widget
-- steps show them for their classic checks and give the setting back
-- after (tools-modern-check holds it to what it was). Returns the setting
-- it changed, or empty when it changed nothing
function tourClassicShowWidgets
   local tShow
   put revIDEGetPreference("revTools_show") into tShow
   if tShow is empty or "widget" is among the items of tShow then return empty
   revIDESetPreference "revTools_show", "widget," & tShow
   tourWait 300
   return tShow
end tourClassicShowWidgets

command tourClassicShowRestore pShow
   if pShow is empty then exit tourClassicShowRestore
   if revIDEGetPreference("revTools_show") is not pShow then
      revIDESetPreference "revTools_show", pShow
      tourWait 300
   end if
end tourClassicShowRestore

-- A folder with the test widget's source, compiled as the Extension
-- Builder compiles one, or empty when it did not compile
function tourBuilderWidgetFolder
   local tFolder, tSource, tDetails, tError
   put specialFolderPath("temporary") & "/oxt_tour_palettewidget" into tFolder
   if there is not a folder tFolder then create folder tFolder
   put "widget" && kTourBuilderWidget & return & \
         "use com.livecode.canvas" & return & \
         "use com.livecode.widget" & return & \
         "metadata title is " & quote & "Palette Test Widget" & quote & return & \
         "metadata author is " & quote & "OXT-Beyond tests" & quote & return & \
         "metadata version is " & quote & "1.0.0" & quote & return & \
         "metadata svgicon is " & quote & "M0,0L10,0L10,10L0,10Z" & quote & return & \
         "public handler OnPaint()" & return & \
         "   fill rectangle [0, 0, 10, 10] on this canvas" & return & \
         "end handler" & return & \
         "end widget" & return into tSource
   put textEncode(tSource, "UTF-8") into URL ("binfile:" & tFolder & "/palettewidget.lcb")
   try
      put revIDEDeveloperExtension(tFolder) into tDetails
   catch tError
      tourRecord "INFO tools-widget-builder: compiling failed:" && tourJoin(tError)
      return empty
   end try
   if there is not a file (tFolder & "/manifest.xml") then return empty
   if there is not a file (tFolder & slash & revIDEExtensionBytecodeFilename(true)) and \
         there is not a file (tFolder & "/module.lcm") then return empty
   return tFolder
end tourBuilderWidgetFolder

-- Waits, at most 10 seconds, for the extension library's batch of changes
-- (and the ideExtensionsChanged it sends) to be over, then 300 ms more
command tourWidgetBatch
   local tLine, tWaiting
   repeat 100 times
      wait 100 milliseconds with messages
      put false into tWaiting
      repeat for each line tLine in the pendingMessages
         if item 3 of tLine is among the items of "doExtensionsChanged,doExtensionsChangedBatch" then put true into tWaiting
      end repeat
      if not tWaiting then exit repeat
   end repeat
   tourWait 300
end tourWidgetBatch

-- Opens the modern look as a profile with pNames and pSize saved finds it
command tourToolsDefaultOpen pNames, pSize
   close stack "revTools"
   revIDESetPreference "revTools_modernNames", pNames
   revIDESetPreference "revTools_modernSize", pSize
   revIDESetPreference "revTools_modernFolded", empty
   revIDESetPreference "revTools_modernShow", empty
   revIDESetPreference "revTools_modernLarge", empty
   revIDESetPreference "revTools_look", "modern"
   revIDEOpenPalette "tools"
   tourWait 800
end tourToolsDefaultOpen

-- A switch between light and dark as the IDE hears it: the engine's
-- systemAppearanceChanged, which the message handler frontscript turns into
-- ideSystemAppearanceChanged for the windows that subscribe to it, sent
-- in 0 milliseconds, with the sample the defaultStack, as the stack the
-- user last worked in. The Tools palette, in each look, and the Message
-- Box with its Front Scripts list shown are made again on themselves:
-- nothing made on the sample, nothing lost, and the defaultStack the
-- sample again after
on tour_appearance_switch
   local tSample, tName, tExpect, tBefore, tLook, tN, tId, tMB, tLines
   if not tourTmStart("appearance-switch") then exit tour_appearance_switch
   put tourSampleStack() into tSample
   put the short name of tSample into tName
   tourTmCheck tourHears("revTools", "ideSystemAppearanceChanged"), "the Tools palette hears ideSystemAppearanceChanged"
   repeat for each item tLook in "classic,modern"
      if tLook is "classic" then
         tourToolsClassic
      else if tourToolsModern(empty, false) is not true then
         throw "the modern look did not turn on"
      end if
      put the number of controls of card 1 of tSample into tBefore
      put the number of controls of card 1 of stack "revTools" into tN
      put the id of group "contents" of card 1 of stack "revTools" into tId
      set the defaultStack to tName
      put the defaultStack into tExpect
      tourAppearanceSwitch
      tourTmCheck the number of controls of card 1 of tSample is tBefore, \
            "a switch in the" && tLook && "look makes nothing on the defaultStack (" & \
            the number of controls of card 1 of tSample && "controls, were" && tBefore & ")"
      tourTmCheck there is a group "contents" of card 1 of stack "revTools" and \
            the id of group "contents" of card 1 of stack "revTools" is not tId, "and makes the palette again"
      tourTmCheck the number of controls of card 1 of stack "revTools" is tN, \
            "and whole (" & the number of controls of card 1 of stack "revTools" && "controls, were" && tN & ")"
      tourTmCheck the defaultStack is tExpect, "and leaves the defaultStack as it was (" & the defaultStack & ")"
   end repeat
   tourTmReset
   revIDEOpenPalette "message box"
   tourWait 800
   put revIDEPaletteToStackName("message box") into tMB
   if tMB is empty or there is not a stack tMB then throw "no Message Box"
   tourTmCheck tourHears(tMB, "ideSystemAppearanceChanged"), "the Message Box hears ideSystemAppearanceChanged"
   dispatch "showCard" to stack tMB with "Front Scripts"
   tourWait 500
   put the number of controls of card 1 of tSample into tBefore
   set the defaultStack to tName
   put the defaultStack into tExpect
   tourAppearanceSwitch
   tourTmCheck the number of controls of card 1 of tSample is tBefore, \
         "a switch with the Message Box's Front Scripts shown makes nothing on the defaultStack (" & \
         the number of controls of card 1 of tSample && "controls, were" && tBefore & ")"
   tourTmCheck the defaultStack is tExpect, "and leaves the defaultStack as it was (" & the defaultStack & ")"
   tourTmCheck the short name of this card of stack tMB is "Front Scripts", \
         "and the Message Box still shows its Front Scripts (" & the short name of this card of stack tMB & ")"
   dispatch "showCard" to stack tMB with "Single Line"
   close stack tMB
   tourTmFinish "appearance-switch"
end tour_appearance_switch

-- systemAppearanceChanged reaches a handler in the user's card or stack
-- when the engine sends it to an IDE stack, the defaultStack the palettes
-- and editors often leave: the IDE's message handler frontscript sends it
-- on to the current card of the frontmost stack that is not the IDE's, if
-- that card or its stack handles it, once (bwmilby, openxtalk.org p=25665).
-- Before, the user's handler ran only when the switch came while the
-- user's stack happened to be the default. Sent here as the engine sends
-- it, to the card of an IDE stack, and to the user's own card
on tour_appearance_message
   global gTourAppearanceSeen
   local tStack, tHandler, tFails, tError
   put "oxt_appearance_message" into tStack
   put "on systemAppearanceChanged" & return & \
         "global gTourAppearanceSeen" & return & \
         "put the short name of this stack & comma after gTourAppearanceSeen" & return & \
         "end systemAppearanceChanged" into tHandler
   revIDEOpenPalette "tools"
   tourWait 200
   lock messages
   if there is a stack tStack then delete stack tStack
   create stack tStack
   set the rect of it to "240,160,560,400"
   unlock messages
   go stack tStack
   tourWait 300
   try
      -- a handler in the card: one message, for a switch sent to the IDE
      set the script of card 1 of stack tStack to tHandler
      put empty into gTourAppearanceSeen
      send "systemAppearanceChanged" to card 1 of stack "revTools"
      tourAppearanceSettle
      if gTourAppearanceSeen is not (tStack & comma) then
         put "sent to the Tools palette, the card's handler got" && quote & gTourAppearanceSeen & quote && \
               "(the openStacks" && tourJoin(the openStacks) & ")" & return after tFails
      end if
      -- sent to the user's own card: once, as before
      put empty into gTourAppearanceSeen
      send "systemAppearanceChanged" to card 1 of stack tStack
      tourAppearanceSettle
      if gTourAppearanceSeen is not (tStack & comma) then
         put "sent to the user's card, its handler got" && quote & gTourAppearanceSeen & quote & return after tFails
      end if
      -- a handler in the stack script: also sent on
      set the script of card 1 of stack tStack to empty
      set the script of stack tStack to tHandler
      put empty into gTourAppearanceSeen
      send "systemAppearanceChanged" to card 1 of stack "revTools"
      tourAppearanceSettle
      if gTourAppearanceSeen is not (tStack & comma) then
         put "sent to the Tools palette, the stack's handler got" && quote & gTourAppearanceSeen & quote && \
               "(the openStacks" && tourJoin(the openStacks) & ")" & return after tFails
      end if
      -- a handler written "command systemAppearanceChanged": also sent on
      set the script of stack tStack to "command systemAppearanceChanged" & return & line 2 to -1 of tHandler
      put empty into gTourAppearanceSeen
      send "systemAppearanceChanged" to card 1 of stack "revTools"
      tourAppearanceSettle
      if gTourAppearanceSeen is not (tStack & comma) then
         put "sent to the Tools palette, a command handler got" && quote & gTourAppearanceSeen & quote && \
               "(the openStacks" && tourJoin(the openStacks) & ")" & return after tFails
      end if
      -- no handler of the user's: nothing is sent on
      set the script of stack tStack to empty
      put empty into gTourAppearanceSeen
      send "systemAppearanceChanged" to card 1 of stack "revTools"
      tourAppearanceSettle
      if gTourAppearanceSeen is not empty then
         put "with no handler, something got" && quote & gTourAppearanceSeen & quote & return after tFails
      end if
   catch tError
      put tError & return after tFails
   end try
   lock messages
   if there is a stack tStack then delete stack tStack
   unlock messages
   tourRecord "INFO appearance-message:" && the number of lines of tFails && "failed"
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_appearance_message

-- Waits, at most 8 seconds, until no systemAppearanceChanged and no
-- ideSystemAppearanceChanged is pending: the IDE remakes its palettes for
-- each one, which on a slow machine takes longer than a fixed wait
command tourAppearanceSettle
   local tWaited
   put 0 into tWaited
   repeat while tWaited < 8000
      tourWait 100
      add 100 to tWaited
      if not (the pendingMessages contains "systemAppearanceChanged") then exit repeat
   end repeat
   tourWait 200
end tourAppearanceSettle

-- Whether the stack pStack, or a card or control of it, subscribes to the
-- IDE's message pMessage
function tourHears pStack, pMessage
   local tObject
   repeat for each line tObject in revIDESubscribedObjects(pMessage)
      if tObject ends with the long id of stack pStack and exists(tObject) then return true
   end repeat
   return false
end tourHears

-- As the engine's systemAppearanceChanged reaches the IDE's windows
command tourAppearanceSwitch
   send "ideMessageSend ideSystemAppearanceChanged" to stack "revIDELibrary" in 0 milliseconds
   tourWait 1500
end tourAppearanceSwitch

function tourTmStart pStep
   put 0 into sTmChecks
   put empty into sTmFails
   revIDEOpenPalette "tools"
   tourWait 200
   dispatch function "tmIsModern" to stack "revTools"
   if it is not "handled" then
      tourRecord "INFO" && pStep & ": this palette has no modern look"
      return false
   end if
   if sTmClassicPrefs is empty then
      put revIDEGetPreference("revTools_show") & "|" & revIDEGetPreference("revTools_columns") into sTmClassicPrefs
   end if
   return true
end tourTmStart

command tourTmCheck pTrue, pWhat
   add 1 to sTmChecks
   if pTrue is not true then put pWhat & return after sTmFails
end tourTmCheck

command tourTmFinish pStep
   local tFails
   put sTmFails into tFails
   tourRecord "INFO" && pStep & ":" && sTmChecks && "checks," && the number of lines of tFails && "failed"
   if tFails is not empty then
      tourShotStack "revTools", "zz-" & pStep
      tourTmReset
      throw "failed:" && tourJoin(line 1 to -1 of tFails)
   end if
   tourToolsClassic
end tourTmFinish

command tourTmReset
   local tName
   revIDESetPreference "revTools_look", "classic"
   repeat for each item tName in "revTools_modernSize,revTools_modernNames,revTools_modernFolded,revTools_modernShow,revTools_modernLarge,revTools_modernPictures"
      revIDESetPreference tName, empty
   end repeat
   tourWait 300
end tourTmReset

-- A click on a control of the palette, as the IDE gets it: through the
-- IDE's front script, whose Linux window fix locks the screen without
-- unlocking it (a click ends at idle, which unlocks it; a sent message
-- does not)
command tourTmClick pObj
   send "mouseDown 1" to pObj
   repeat while the lockScreen
      unlock screen
   end repeat
   tourWait 50
end tourTmClick

-- Whether an item of the IDE's Tools menu is checked, as the menu bar
-- builds it; empty when the menu has no such item
function tourTmMenuChecked pItem
   local tLine
   dispatch function "revMenubarBuildMenu" to stack "revMenuBar" with "Tools"
   repeat for each line tLine in the result
      if tLine contains pItem then return char 1 to 2 of tLine is "!c"
   end repeat
   return empty
end tourTmMenuChecked

-- A control of the Tools palette by its name
function tourTmNamed pName
   return tourControlNamed("revTools", pName)
end tourTmNamed

-- The width of a control's or a tool's drawn icon (the palette's
-- tmDrawnIconSvg) on the tile pObj, or empty when it shows a picture
function tourTmDrawnIcon pObj
   local tID
   if pObj is empty then return empty
   put the icon of pObj into tID
   if tID is not an integer or tID is 0 then return empty
   if there is not an image id tID of stack "revTools" then return empty
   if the short name of image id tID of stack "revTools" is not ("tm.drawn:" & the short name of pObj) then return empty
   return the width of image id tID of stack "revTools"
end tourTmDrawnIcon

-- The tiles (their buttons) of a section's group, one long id a line
function tourTmGroupTiles pView
   local tGroup, i, tTiles
   put tourTmGroup(pView) into tGroup
   if tGroup is empty then return empty
   repeat with i = 1 to the number of buttons of tGroup
      if the cType of button i of tGroup is empty then next repeat
      put the long id of button i of tGroup & return after tTiles
   end repeat
   return line 1 to -1 of tTiles
end tourTmGroupTiles

-- The tiles of a section's group as a person reads them, row by row from
-- the left: their names less "com.livecode.interface.classic.", in items.
-- A row is the tiles whose tops are within half a tile of its first one's
function tourTmReadingOrder pView
   local tTiles, tTile, tRows, tRow, tRowTop, tPlaced, tName, tOrder
   put tourTmGroupTiles(pView) into tTiles
   if tTiles is empty then return empty
   repeat for each line tTile in tTiles
      put the top of tTile & tab & the left of tTile & tab & the height of tTile & tab & the short name of tTile & return after tRows
   end repeat
   set the itemDelimiter to tab
   sort lines of tRows numeric ascending by item 1 of each
   put 0 into tRow
   repeat for each line tTile in tRows
      if tRow is 0 or item 1 of tTile >= tRowTop + item 3 of tTile / 2 then
         add 1 to tRow
         put item 1 of tTile into tRowTop
      end if
      put tRow & tab & item 2 of tTile & tab & item 4 of tTile & return after tPlaced
   end repeat
   sort lines of tPlaced numeric ascending by item 2 of each
   sort lines of tPlaced numeric ascending by item 1 of each
   repeat for each line tTile in tPlaced
      put item 3 of tTile into tName
      replace "com.livecode.interface.classic." with empty in tName
      put tName & comma after tOrder
   end repeat
   delete the last char of tOrder
   return tOrder
end tourTmReadingOrder

-- Whether each tool of pData (revIDEGraphics, revIDEGraphicTools) has a
-- whole number for its place and no two tools share one
function tourTmOwnOrders pData
   local tKey, tSeen
   if the number of elements of pData is 0 then return false
   repeat for each key tKey in pData
      if pData[tKey]["order"] is not an integer then return false
      if tSeen[pData[tKey]["order"]] is not empty then return false
      put tKey into tSeen[pData[tKey]["order"]]
   end repeat
   return true
end tourTmOwnOrders

-- Whether this IDE gives the shapes a place of their own: its
-- classicToolsOrder.tsv names them (tools/ci/tests/test_tools_order.py
-- holds that it does). A release before 0.2.8 names only the controls
-- there, and its shapes stand as its disk lists their definitions
function tourTmShapesPlaced
   local tFile
   put revIDESpecialFolderPath("Object Property Definitions") & "/classicToolsOrder.tsv" into tFile
   if there is not a file tFile then return false
   return url ("file:" & tFile) contains "com.livecode.interface.classic.SpeechBubble"
end tourTmShapesPlaced

-- How red the middle of an object of the Tools palette is on the screen:
-- red less the mean of green and blue. (A snapshot from the object leaves
-- out its colorOverlay, which the screen shows.)
function tourRedness pObj
   local tData, tW, tH, tAt, tLoc
   tourUnlockScreen "redness of" && the short name of pObj
   put tourScreenLoc(pObj, "revTools") into tLoc
   export snapshot from rect (item 1 of tLoc - 2, item 2 of tLoc - 2, item 1 of tLoc + 3, item 2 of tLoc + 3) to tData as PNG
   create invisible image "oxt_tour_probe" in card 1 of stack "oxt_ui_tour"
   set the text of image "oxt_tour_probe" of stack "oxt_ui_tour" to tData
   put the width of image "oxt_tour_probe" of stack "oxt_ui_tour" into tW
   put the height of image "oxt_tour_probe" of stack "oxt_ui_tour" into tH
   put the imageData of image "oxt_tour_probe" of stack "oxt_ui_tour" into tData
   delete image "oxt_tour_probe" of stack "oxt_ui_tour"
   put ((tH div 2) * tW + tW div 2) * 4 into tAt
   return byteToNum(byte tAt + 2 of tData) - (byteToNum(byte tAt + 3 of tData) + byteToNum(byte tAt + 4 of tData)) / 2
end tourRedness

-- A section's group in the palette's group "contents"
function tourTmGroup pView
   if there is not a group "contents" of stack "revTools" then return empty
   if there is not a group pView of group "contents" of stack "revTools" then return empty
   return the long id of group pView of group "contents" of stack "revTools"
end tourTmGroup

-- The name of button pIndex of a section's group: its label in that group,
-- or empty. Two sections can hold a tool of the same type, as the vector
-- and paint tools' fill colour, line colour and line size do, so a label is
-- looked for in its tile's group, as the palette lays it out
function tourTmLabel pGroup, pIndex
   local tName
   put "tmLabel:" & the short name of button pIndex of pGroup into tName
   if there is not a field tName of pGroup then return empty
   return the long id of field tName of pGroup
end tourTmLabel

-- The width of a shape's drawn icon (the palette's tmShapeSvg), or empty
-- when its tile shows a picture
function tourTmShapeIcon pTypeID
   local tID
   if tourTmNamed(pTypeID) is empty then return empty
   put the icon of tourTmNamed(pTypeID) into tID
   if tID is not an integer or tID is 0 then return empty
   if there is not an image id tID of stack "revTools" then return empty
   if the short name of image id tID of stack "revTools" is not ("tm.shape:" & pTypeID) then return empty
   return the width of image id tID of stack "revTools"
end tourTmShapeIcon

-- The tiles: the controls with the classic properties, by name, as
-- "<their group>,<cType>,<cTool>,<cToolName>,<cStyle>,<cName>"; not
-- their rects, which each look lays out its own way
function tourTmTiles
   local tCard, i, tObj, tTiles, tToolName
   put the long id of card 1 of stack "revTools" into tCard
   repeat with i = 1 to the number of controls of tCard
      put the long id of control i of tCard into tObj
      if the cType of tObj is empty then next repeat
      if word 1 of tObj is "group" then next repeat
      -- (the classic look leaves an object's cToolName as the template
      -- button's last one; only a tool's is read)
      if the cTool of tObj is empty then
         put empty into tToolName
      else
         put the cToolName of tObj into tToolName
      end if
      put the short name of the owner of tObj & comma & the cType of tObj & comma & the cTool of tObj & comma & \
            tToolName & comma & the cStyle of tObj & comma & the cName of tObj into tTiles[the short name of tObj]
   end repeat
   return tTiles
end tourTmTiles

-- The tiles shown (in a section shown)
function tourTmShownTiles
   local tCount, tView, tGroup, i
   put 0 into tCount
   repeat for each item tView in "widget,classic,graphic,graphictools,graphictoolscontrols,paint,paintcontrols"
      put tourTmGroup(tView) into tGroup
      if tGroup is empty or not the visible of tGroup then next repeat
      repeat with i = 1 to the number of buttons of tGroup
         if the visible of button i of tGroup then add 1 to tCount
      end repeat
   end repeat
   return tCount
end tourTmShownTiles

-- In how many columns a section's tiles are laid out
function tourTmColumns pView
   local tGroup, i, tTop, tCols
   put tourTmGroup(pView) into tGroup
   if tGroup is empty then return 0
   put empty into tTop
   put 0 into tCols
   repeat with i = 1 to the number of buttons of tGroup
      if not the visible of button i of tGroup then next repeat
      if tTop is empty then put the top of button i of tGroup into tTop
      if the top of button i of tGroup is tTop then add 1 to tCols
   end repeat
   return tCols
end tourTmColumns

-- The bottom of the lowest tile shown
function tourTmLowestTile
   local tView, tGroup, i, tMax
   put 0 into tMax
   repeat for each item tView in "widget,classic,graphic,graphictools,graphictoolscontrols,paint,paintcontrols"
      put tourTmGroup(tView) into tGroup
      if tGroup is empty or not the visible of tGroup then next repeat
      repeat with i = 1 to the number of buttons of tGroup
         if the visible of button i of tGroup then put max(tMax, the bottom of button i of tGroup) into tMax
      end repeat
   end repeat
   return tMax
end tourTmLowestTile

-- Every name shown is whole: on one line it is no wider than its field, or
-- on two lines no taller, and never smaller than 10 points
command tourTmNamesWhole pWhere
   local tView, tGroup, i, tLabel, tBad
   repeat for each item tView in "widget,classic,graphic,graphictools,graphictoolscontrols,paint,paintcontrols"
      put tourTmGroup(tView) into tGroup
      if tGroup is empty or not the visible of tGroup then next repeat
      repeat with i = 1 to the number of buttons of tGroup
         if not the visible of button i of tGroup then next repeat
         put tourTmLabel(tGroup, i) into tLabel
         if tLabel is empty or not the visible of tLabel then next repeat
         if the textSize of tLabel < 10 then
            put the text of tLabel && "at" && the textSize of tLabel && "points; " after tBad
         else if the dontWrap of tLabel and the formattedWidth of tLabel > the width of tLabel then
            put the text of tLabel && "cut off (" & the formattedWidth of tLabel & ">" & the width of tLabel & "); " after tBad
         else if not the dontWrap of tLabel and the formattedHeight of tLabel > the height of tLabel then
            put the text of tLabel && "cut off below (" & the formattedHeight of tLabel & ">" & the height of tLabel & "); " after tBad
         else if tourTmTextCut(tLabel) is not empty then
            put the text of tLabel && "cut off," && tourTmTextCut(tLabel) & "; " after tBad
         end if
      end repeat
   end repeat
   tourTmCheck tBad is empty, "every name is whole" && pWhere & ":" && tBad
end tourTmNamesWhole

-- What of a label's text its field cuts off: the box of its first line
-- above the field's top, or of its last line below its bottom, from the
-- formattedRect of the lines, which is where they are drawn. (The
-- formattedHeight cannot tell: with margins of 0 it is 12 points short of
-- the lines, and sizing the labels by it was what cut the captions off.)
function tourTmTextCut pLabel
   local tFirst, tLast
   do "put the formattedRect of line 1 of" && pLabel && "into tFirst"
   do "put the formattedRect of line (the number of lines of the text of" && pLabel && ") of" && pLabel && "into tLast"
   if item 2 of tFirst < the top of pLabel then
      return "its first line above its top (" & item 2 of tFirst & "<" & the top of pLabel & ")"
   end if
   if item 4 of tLast > the bottom of pLabel then
      return "its last line below its bottom (" & item 4 of tLast & ">" & the bottom of pLabel & ")"
   end if
   return empty
end tourTmTextCut

-- The layout at its size: the header's controls and every tile shown
-- inside the window's width, below the filter, and no two tiles over
-- each other; a name inside its tile
command tourTmLayoutOK pWhen
   local tW, tView, tGroup, i, j, tRects, tR, tS, tBad, tTop, tLabel, tName
   put the width of stack "revTools" into tW
   repeat for each item tName in "tmHeadBg,tmMenuBtn,tmSearchBg,tmFilter,tmFilterClear,tmGrip"
      put the rect of tourTmNamed(tName) into tR
      if item 1 of tR < 0 or item 3 of tR > tW then put tName && tR & "; " after tBad
   end repeat
   put the right of tourTmNamed("com.livecode.tool.Pointer") into tR
   if tR >= the left of tourTmNamed("tmMenuBtn") then put "Edit runs into the menu button; " after tBad
   put the bottom of tourTmNamed("tmSearchBg") into tTop
   repeat for each item tView in "widget,classic,graphic,graphictools,graphictoolscontrols,paint,paintcontrols"
      put tourTmGroup(tView) into tGroup
      if tGroup is empty or not the visible of tGroup then next repeat
      repeat with i = 1 to the number of buttons of tGroup
         if not the visible of button i of tGroup then next repeat
         put the rect of button i of tGroup into tR
         if item 1 of tR < 0 or item 3 of tR > tW - 4 or item 3 of tR <= item 1 of tR then
            put the short name of button i of tGroup && tR & "; " after tBad
         end if
         if item 2 of tR < tTop and the vScroll of tourTmNamed("contents") is 0 then
            put the short name of button i of tGroup && "above the filter" && tR & "; " after tBad
         end if
         put tourTmLabel(tGroup, i) into tLabel
         if tLabel is not empty and the visible of tLabel then
            if the right of tLabel > item 3 of tR + 1 or the left of tLabel < item 1 of tR then
               put "the name of" && the short name of button i of tGroup && "outside its tile; " after tBad
            end if
         end if
         put tR into tRects[the number of elements of tRects + 1]
      end repeat
   end repeat
   -- the sections' captions, whole in their labels
   repeat for each item tName in "widget,classic,graphic,vector,paint"
      put tourTmNamed("tmCapLabel:" & tName) into tLabel
      if tLabel is empty or not the visible of tLabel or not the visible of the owner of tLabel then next repeat
      if tourTmTextCut(tLabel) is not empty then
         put "the caption" && the text of tLabel && "cut off," && tourTmTextCut(tLabel) & "; " after tBad
      end if
   end repeat
   repeat with i = 1 to the number of elements of tRects
      put tRects[i] into tR
      repeat with j = i + 1 to the number of elements of tRects
         put tRects[j] into tS
         if item 1 of tR < item 3 of tS and item 1 of tS < item 3 of tR and item 2 of tR < item 4 of tS and item 2 of tS < item 4 of tR then
            put "tiles over each other" && tR && tS & "; " after tBad
            exit repeat
         end if
      end repeat
   end repeat
   tourTmCheck tBad is empty, "the layout fits" && pWhen & ":" && tBad
end tourTmLayoutOK

on tour_menubar
   -- Windows and Linux: the IDE's menu bar and toolbar are a stack
   if there is a stack "revMenuBar" and the visible of stack "revMenuBar" then
      tourShotStack "revMenuBar", "03-menubar"
   else
      tourRecord "INFO menubar: no visible revMenuBar stack (the menu bar is the system's)"
   end if
end tour_menubar

-- The toolbar's modern look (revMenubar's mbRefreshLook, View > Modern
-- Toolbar) and its classic one: the same buttons, labels, places, states
-- and menus in both, every picture drawn in the modern look and given back
-- in the classic one, and the toggles on in both (Messages, Errors and
-- Select Grouped). The look the IDE started with is put back
on tour_menubar_modern
   local tMb, tStart, tModern, tClassic, tFails, tChecks, tImg, tName, tToggle
   put "revMenuBar" into tMb
   if there is not a stack tMb or not the visible of stack tMb then
      tourRecord "INFO menubar-modern: no visible revMenuBar stack"
      exit tour_menubar_modern
   end if
   dispatch function "revMenubarIsModern" to stack tMb
   if it is not "handled" then
      tourRecord "INFO menubar-modern: this toolbar has no modern look"
      exit tour_menubar_modern
   end if
   put revIDEGetPreference("revMenubar_look") into tStart
   try
      revIDESetPreference "revMenubar_look", "modern"
      tourWait 200
      put tourMbPrint() into tModern
      repeat for each line tImg in tourMbImages()
         add 1 to tChecks
         put the short name of tImg into tName
         if the filename of tImg is not empty or the text of tImg is empty then
            put "modern: the picture" && tName && "is not drawn" & return after tFails
         end if
      end repeat
      add 1 to tChecks
      if there is not a graphic "mbBackground" of card 1 of stack tMb or the backgroundColor of stack tMb is not empty then
         put "modern: the toolbar has no background of its own, or the window has a colour (the menus would take it)" & return after tFails
      end if
      tourShotStack tMb, "03-menubar-modern"
      -- (as the toggles' states read; Suppress Messages asks first)
      tourMbToggles true
      repeat for each item tToggle in "Messages,Errors,Select Grouped"
         add 1 to tChecks
         if not the hilite of button tToggle of group "toolbar" of stack tMb then
            put "modern: the toggle" && tToggle && "is not on" & return after tFails
         end if
      end repeat
      -- every button's labels whole in it, bold as a lit button draws them
      add 1 to tChecks
      get tourMbLabelsCut()
      if it is not empty then put "modern: a label is cut off:" && it & return after tFails
      tourShotStack tMb, "03-menubar-modern-on"
      tourMbToggles false
      -- the View menu's item turns the classic look on
      dispatch "revMenubarViewMenuPick" to stack tMb with "Modern Toolbar"
      tourWait 300
      add 1 to tChecks
      if revIDEGetPreference("revMenubar_look") is not "classic" then put "View > Modern Toolbar did not turn it off" & return after tFails
      put tourMbPrint() into tClassic
      add 1 to tChecks
      if tClassic is not tModern then
         put "classic: the buttons or menus differ from the modern look's:" && tourJoin(tourMbDiff(tModern, tClassic)) & return after tFails
      end if
      repeat for each line tImg in tourMbImages()
         add 1 to tChecks
         if the filename of tImg is empty then put "classic: the picture" && the short name of tImg && "has no file" & return after tFails
      end repeat
      add 1 to tChecks
      if the textColor of group "toolbar" of stack tMb is not empty or there is a graphic "mbBackground" of card 1 of stack tMb then
         put "classic: the labels have a colour, or the modern look's background is still there" & return after tFails
      end if
      add 1 to tChecks
      get tourMbLabelsCut()
      if it is not empty then put "classic: a label is cut off:" && it & return after tFails
      tourShotStack tMb, "03-menubar-classic"
      dispatch "revMenubarViewMenuPick" to stack tMb with "Modern Toolbar"
      tourWait 300
      add 1 to tChecks
      if tourMbPrint() is not tModern then put "modern again: not as it was" & return after tFails
   catch tError
      put "error:" && tourJoin(tError) & return after tFails
   end try
   revIDESetPreference "revMenubar_look", tStart
   tourWait 200
   tourRecord "INFO menubar-modern:" && tChecks && "checks," && the number of lines of tFails && "failed"
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_menubar_modern

-- What a script sees of the toolbar and the menus, one line each: every
-- control of the toolbar (name, label, rect, shown, enabled, lit, its
-- icon's ID), every picture's name and ID, the window's rect, and every
-- menu's text but the View menu's Modern Toolbar and Grid lines
function tourMbPrint
   local tMb, tOut, tCtl, tMenu, tText
   put "revMenuBar" into tMb
   dispatch "revMenubarBuildMenus" to stack tMb
   put "window" && the rect of stack tMb & return after tOut
   repeat with tCtl = 1 to the number of controls of group "toolbar" of stack tMb
      put the name of control tCtl of group "toolbar" of stack tMb && "|" && the rect of control tCtl of group "toolbar" of stack tMb \
            && "|" && the visible of control tCtl of group "toolbar" of stack tMb && "|" && the enabled of control tCtl of group "toolbar" of stack tMb after tOut
      if word 1 of the name of control tCtl of group "toolbar" of stack tMb is "button" then
         put "|" && the label of control tCtl of group "toolbar" of stack tMb && "|" && the hilite of control tCtl of group "toolbar" of stack tMb \
               && "|" && the icon of control tCtl of group "toolbar" of stack tMb && "|" && the textStyle of control tCtl of group "toolbar" of stack tMb after tOut
      end if
      put return after tOut
   end repeat
   repeat for each line tCtl in tourMbImages()
      put "picture" && the short name of tCtl && the short id of tCtl & return after tOut
   end repeat
   repeat with tMenu = 1 to the number of buttons of group "revMenuBar" of stack tMb
      put the text of button tMenu of group "revMenuBar" of stack tMb into tText
      -- (and the Grid line: the View menu sets the grid as a preference
      -- holds it when it is built, which an earlier step can leave apart)
      filter lines of tText without "*Modern Toolbar*"
      filter lines of tText without "*Grid*"
      put "menu" && the short name of button tMenu of group "revMenuBar" of stack tMb & return & tText & return after tOut
   end repeat
   return tOut
end tourMbPrint

-- The toolbar's buttons whose words are wider than the button, as the
-- button can show them: its label now and both of revMenubarButtonText's
-- (lit and not), each bold, as setButtonHilite draws a lit button's and
-- any button's while it is pressed. Each is measured as the button lays
-- it out (its formattedWidth) and put back as it was. The toolbar measured
-- only the plain labels, and on Linux (DejaVu Sans) cut a lit "Select
-- Grouped" off at its first letter
function tourMbLabelsCut
   local tMb, tCut, tN, tBtn, tName, tLabel, tStyle, tLabels, tHilite, tText, tNeed
   put "revMenuBar" into tMb
   lock screen
   lock messages
   repeat with tN = 1 to the number of buttons of group "toolbar" of stack tMb
      put the long id of button tN of group "toolbar" of stack tMb into tBtn
      if not the visible of tBtn or not the showName of tBtn then next repeat
      put the short name of tBtn into tName
      put the label of tBtn into tLabel
      put the textStyle of tBtn into tStyle
      put tLabel into tLabels
      repeat for each item tHilite in "true,false"
         dispatch function "revMenubarButtonText" to stack tMb with tName, tHilite
         if it is "handled" and the result is not among the lines of tLabels then put return & the result after tLabels
      end repeat
      repeat for each line tText in tLabels
         if tText is empty then next repeat
         set the label of tBtn to tText
         set the textStyle of tBtn to "bold"
         put the formattedWidth of tBtn into tNeed
         if tNeed > the width of tBtn then
            put tName && "is" && the width of tBtn && "wide," && quote & tText & quote && "bold needs" && tNeed & "; " after tCut
         end if
      end repeat
      set the textStyle of tBtn to tStyle
      set the label of tBtn to tLabel
   end repeat
   unlock messages
   unlock screen
   return tCut
end tourMbLabelsCut

-- Messages, Errors and Select Grouped on (pOn) or off, as the toolbar
-- reads them (updateButtonState)
command tourMbToggles pOn
   global gRevSuppressErrors, gRevSuppressMessages
   put pOn into gRevSuppressErrors
   put pOn into gRevSuppressMessages
   set the selectGroupedControls to pOn
   dispatch "updateButtonState" to stack "revMenuBar"
   tourWait 200
end tourMbToggles

function tourMbImages
   local tOut, tN
   repeat with tN = 1 to the number of images of group "icons" of stack "revMenuBar"
      put the long id of image tN of group "icons" of stack "revMenuBar" & return after tOut
   end repeat
   return line 1 to -1 of tOut
end tourMbImages

-- The first lines that differ, for the log
function tourMbDiff pA, pB
   local tN, tOut
   repeat with tN = 1 to max(the number of lines of pA, the number of lines of pB)
      if line tN of pA is not line tN of pB then
         put "<" && line tN of pA && "> <" && line tN of pB & ">" & return after tOut
         if the number of lines of tOut >= 3 then exit repeat
      end if
   end repeat
   return line 1 to -1 of tOut
end tourMbDiff

-- macOS, where the IDE keeps a stack moved under its menu bar stack from
-- staying there (revidemessagehandlerlibrary's moveStack sets it below).
-- The menu bar itself, told it was moved where it is, as a drag of its
-- title bar tells it, must stay there and stop on nothing: in rc.6.3 the
-- guard set it its own height and 20 lower, while a dragged window stays
-- where it is dragged, so its buttons stopped working, and the end of the
-- drag stopped on an error (mbCheckMacUp) (forum, bwmilby, rc.6.3). Another
-- stack told it was moved under the menu bar, with the mouse up, is set
-- below it at once, as before. Made a window with a title bar (Preferences
-- > Appearance), the menu bar must open with all of its title bar below the
-- Mac's menu bar (rc.6.3 put its top at 52, a pixel under a menu bar of
-- 25). Its settings are put back as they were, and it is docked again
on tour_menubar_mac
   local tMenuBar, tBefore, tSaved, tName, tExpected, tEffective, tWorking, tFails, tError
   if the platform is not "MacOS" then
      tourRecord "INFO menubar-mac: the IDE keeps stacks from under its menu bar on macOS only"
      exit tour_menubar_mac
   end if
   put revIDEPaletteToStackName("menubar") into tMenuBar
   if tMenuBar is empty or there is not a stack tMenuBar or not the visible of stack tMenuBar then
      tourRecord "INFO menubar-mac: no visible menu bar stack"
      exit tour_menubar_mac
   end if
   put the rect of stack tMenuBar into tBefore
   put the cMakeRevMenuBarStandard of stack "revPreferences" into tSaved["standard"]
   put the cTweakMenuBarOffset of stack "revPreferences" into tSaved["offset"]
   put the cTweakMenuBarL of stack "revPreferences" into tSaved["left"]
   put the cTweakMenuBarT of stack "revPreferences" into tSaved["top"]
   try
      -- the menu bar told it was moved where it is
      dispatch "moveStack" to card 1 of stack tMenuBar with item 1 of tBefore, item 2 of tBefore
      tourWait 1000
      if the rect of stack tMenuBar is not tBefore then
         put "the menu bar, told it was moved where it is, set itself at" && the rect of stack tMenuBar & return after tFails
         lock messages
         set the rect of stack tMenuBar to tBefore
         unlock messages
      end if
      -- another stack told it was moved under the menu bar
      put "OXT Tour Under The Menu Bar" into tName
      lock messages
      if there is a stack tName then delete stack tName
      create stack tName
      set the rect of stack tName to (item 1 of tBefore + 40), (item 4 of tBefore + 100), (item 1 of tBefore + 340), (item 4 of tBefore + 300)
      close stack tName
      unlock messages
      go stack tName
      tourWait 500
      lock messages
      set the top of stack tName to item 2 of tBefore + 10
      unlock messages
      tourWait 300
      dispatch "moveStack" to card 1 of stack tName with the left of stack tName, the top of stack tName
      tourWait 500
      put item 4 of the rect of stack tMenuBar + 20 into tExpected
      if the top of stack tName is not tExpected then
         put "a stack told it was moved under the menu bar has its top at" && the top of stack tName & ", not at" && tExpected & return after tFails
      end if
      close stack tName
      lock messages
      delete stack tName
      unlock messages
      -- the menu bar made a window with a title bar, as Preferences makes it
      set the cMakeRevMenuBarStandard of stack "revPreferences" to true
      send "mbWindowDecorations" to stack tMenuBar
      tourWait 1500
      put the effective rect of stack tMenuBar into tEffective
      put line (the screen of stack tMenuBar) of the working screenRects into tWorking
      tourRecord "INFO menubar-mac: as a window, rect" && the rect of stack tMenuBar & ", effective rect" && \
            tEffective & ", working screenRect" && tWorking
      tourShotStack tMenuBar, "03a-menubar-window"
      if item 2 of tEffective < item 2 of tWorking then
         put "made a window, the menu bar's title bar starts at" && item 2 of tEffective & \
               ", above the bottom of the Mac's menu bar at" && item 2 of tWorking & return after tFails
      end if
   catch tError
      unlock messages
      put "it stopped:" && tourJoin(tError) & return after tFails
   end try
   -- docked again, with its settings as they were (it records its place
   -- in them as it moves, mbRecordOffsets)
   tourMbMacSettings tSaved
   send "mbWindowDecorations" to stack tMenuBar
   tourWait 1500
   tourMbMacSettings tSaved
   if the rect of stack tMenuBar is not tBefore then
      tourRecord "INFO menubar-mac: docked again at" && the rect of stack tMenuBar & ", set back at" && tBefore
      lock messages
      set the rect of stack tMenuBar to tBefore
      unlock messages
   end if
   tourUnlockScreen "menubar-mac"
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_menubar_mac

-- The menu bar's settings in Preferences as tour_menubar_mac found them
command tourMbMacSettings pSaved
   set the cMakeRevMenuBarStandard of stack "revPreferences" to pSaved["standard"]
   set the cTweakMenuBarOffset of stack "revPreferences" to pSaved["offset"]
   set the cTweakMenuBarL of stack "revPreferences" to pSaved["left"]
   set the cTweakMenuBarT of stack "revPreferences" to pSaved["top"]
end tourMbMacSettings

-- The marks of a menu's items as the engine draws them on Linux, where the
-- IDE's menus are menu buttons of a stack too: the tick of a checked item,
-- the dot of a radio item and a submenu's arrow must stand out from the
-- menu behind them. Each is what differs between two snapshots of the same
-- pop-up menu, opened with the marks and without them, and the luma of one
-- of its pixels must differ from the menu's there by more than half the
-- way from black to white. In rc.6.3 they were black on a dark theme's
-- menu, so that File > Import Stack's HyperCard options looked unticked
-- (forum, rc.6.3 on Linux Mint). Linux only: macOS's menus are
-- the system's, and on Windows the engine draws the marks by the system's
-- appearance (tperry, January 2026). xdotool's Escape closes the menu, so
-- without xdotool the step is noted and skipped
constant kMarksRect = "600,400,900,640"

on tour_menu_marks
   local tName, tDefault, tFails, tObject, tColours, tColour, tPass
   if the platform is not "Linux" then
      tourRecord "INFO menu-marks: the engine draws its menus' marks so on Linux only"
      exit tour_menu_marks
   end if
   if shell("command -v xdotool") is empty then
      tourRecord "INFO menu-marks: there is no xdotool to close the menu with"
      exit tour_menu_marks
   end if
   put "OXT Tour Menu Marks" into tName
   put the defaultStack into tDefault
   lock messages
   if there is a stack tName then delete stack tName
   create stack tName
   set the rect of stack tName to "300,200,700,500"
   set the defaultStack to tName
   create button "Marks"
   set the style of it to "menu"
   set the menuMode of it to "popup"
   set the rect of it to "20,20,140,46"
   set the text of it to "The first item, plain" & return & "!cTicked" & return & "!rDotted" & return & \
         "Submenu" & return & tab & "Child" & return & "The last item, plain"
   create button "No marks"
   set the style of it to "menu"
   set the menuMode of it to "popup"
   set the rect of it to "160,20,280,46"
   set the text of it to "The first item, plain" & return & "!nTicked" & return & "!uDotted" & return & \
         "Submenu" & return & "The last item, plain"
   close stack tName
   set the defaultStack to tDefault
   unlock messages
   go stack tName
   tourWait 800
   tourMarksPopup tName, "Marks", "03b-menu-marks"
   tourMarksPopup tName, "No marks", "03c-menu-no-marks"
   put tourMarksCheck("03b-menu-marks", "03c-menu-no-marks", "the theme's colour") after tFails
   -- The same menus in a window with a colour of its own, dark and then
   -- light: a menu takes the first colour above its button, and its
   -- marks must stand out from it. Until rc.6.14 a menu that took a
   -- colour of its own kept black marks whatever the colour, so on a
   -- dark one they could hardly be seen until the item was hovered
   -- (openxtalk.org p=25972, MATE dark)
   put "48,52,58" & return & "236,236,236" into tColours
   put 0 into tPass
   repeat for each line tColour in tColours
      add 1 to tPass
      set the backgroundColor of stack tName to tColour
      tourWait 300
      tourMarksPopup tName, "Marks", "03d-menu-marks-own-colour-" & tPass
      tourMarksPopup tName, "No marks", "03e-menu-no-marks-own-colour-" & tPass
      put tourMarksCheck("03d-menu-marks-own-colour-" & tPass, "03e-menu-no-marks-own-colour-" & tPass, \
            "the window's own colour" && tColour) after tFails
   end repeat
   -- (closed, not deleted: the engine holds on to the button whose menu
   -- was open until the step is over)
   close stack tName
   -- The IDE's own menus, File > Import Stack's HyperCard options among
   -- them, are drawn as this step's are only if they take the theme's
   -- colour too: the engine draws the marks white only when nothing from
   -- the menu's button up has a background colour or pattern of its own
   -- (a stack read from a file goes on to the home stack)
   if there is a button "File" of group "revMenuBar" of stack "revMenubar" then
      put the long id of button "File" of group "revMenuBar" of stack "revMenubar" into tObject
      repeat while tObject is not empty
         if the backgroundColor of tObject is not empty or the backgroundPattern of tObject is not empty then
            put "the IDE's File menu has a background of its own, from" && the name of tObject & return after tFails
         end if
         if word 1 of tObject is "stack" then
            if the short name of tObject is "home" or there is not a stack "home" then exit repeat
            put the long id of stack "home" into tObject
         else
            put the long id of the owner of tObject into tObject
         end if
      end repeat
   else
      put "the IDE has no File menu (button File of group revMenuBar of stack revMenubar)" & return after tFails
   end if
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_menu_marks

-- The marks of a submenu's items when the menu's top level has none, as
-- the engine draws them on Linux. Until 0.2.7-rc.6.19 a menu's items were
-- check items only when a line of its top level began with a mark, so the
-- ticks and dots of a submenu under a menu with none were read and never
-- drawn, and File > Import Stack's HyperCard options looked off whatever
-- they were set to (seth, the web IDE; #425, whose web IDE tour step
-- import-stack-marks reads the web engine's menus: this is the same for
-- the menus the engine draws on Linux). As in tour_menu_marks, the marks
-- are what differs between two snapshots: a pop-up menu with no mark on
-- its top level, whose submenu has a ticked item, a dotted one and one
-- that opens a deeper submenu, and the same menu with the two unticked
-- and no deeper submenu. The tick, the dot and the arrow must each be
-- there and stand out from the menu (on rc.6.18 the arrow alone is). The
-- pointer opens the submenu; a step of its own, for the watchdog
constant kSubMarksRect = "600,400,1060,640"

on tour_menu_submenu_marks
   local tName, tDefault, tFails
   if the platform is not "Linux" then
      tourRecord "INFO menu-submenu-marks: the engine draws its menus' marks so on Linux only"
      exit tour_menu_submenu_marks
   end if
   if shell("command -v xdotool") is empty then
      tourRecord "INFO menu-submenu-marks: there is no xdotool to open the submenu and close the menu with"
      exit tour_menu_submenu_marks
   end if
   put "OXT Tour Submenu Marks" into tName
   put the defaultStack into tDefault
   lock messages
   if there is a stack tName then delete stack tName
   create stack tName
   set the rect of stack tName to "300,200,700,500"
   set the defaultStack to tName
   create button "Submenu marks"
   set the style of it to "menu"
   set the menuMode of it to "popup"
   set the rect of it to "20,20,140,46"
   set the text of it to "The first item, plain" & return & "Submenu" & return & \
         tab & "The first child, plain" & return & tab & "!cTicked" & return & tab & "!rDotted" & return & \
         tab & "Deeper" & return & tab & tab & "Leaf" & return & tab & "The last child, plain" & return & \
         "The last item, plain"
   create button "Submenu no marks"
   set the style of it to "menu"
   set the menuMode of it to "popup"
   set the rect of it to "160,20,280,46"
   set the text of it to "The first item, plain" & return & "Submenu" & return & \
         tab & "The first child, plain" & return & tab & "!nTicked" & return & tab & "!uDotted" & return & \
         tab & "Deeper" & return & tab & "The last child, plain" & return & \
         "The last item, plain"
   close stack tName
   set the defaultStack to tDefault
   unlock messages
   go stack tName
   tourWait 800
   tourSubMarksPopup tName, "Submenu marks", "03n-menu-submenu-marks"
   tourSubMarksPopup tName, "Submenu no marks", "03o-menu-submenu-no-marks"
   put tourMarksCheck("03n-menu-submenu-marks", "03o-menu-submenu-no-marks", \
         "a submenu under a top level with no mark") after tFails
   -- (the pointer back where the other menu steps leave it)
   get shell("xdotool mousemove 340 240")
   -- (closed, not deleted, as in tour_menu_marks)
   close stack tName
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_menu_submenu_marks

-- A menu that is longer than the screen. The engine ends it 8 points short
-- of the working screen's top and bottom (OXTStack::openrect) and puts an
-- arrow into a strip, 16 points high, at each end where the menu goes on;
-- with the pointer on a strip it scrolls (OXTStack::clipmenu). Each arrow
-- must be there, on a strip of the menu's own colour, and stand out from
-- it by more than half the way from black to white, as a mark must. Up to
-- 0.2.10 the menu was painted over both on Windows, so that nothing showed
-- that it went on (the Object menu, on a small or a scaled screen); on
-- Linux the strip at the top was black, and so was the arrow in it, and on
-- a dark theme's menu the arrow at the bottom could hardly be seen.
-- macOS's menus are the system's. Escape closes the menu, so on Linux
-- without xdotool the step is noted and skipped
local sLongMenu

on tour_menu_long
   local tName, tDefault, tText, tFails, i
   if the platform is "MacOS" then
      tourRecord "INFO menu-long: macOS's menus are the system's"
      exit tour_menu_long
   end if
   if the platform is "Linux" and shell("command -v xdotool") is empty then
      tourRecord "INFO menu-long: there is no xdotool to close the menu with"
      exit tour_menu_long
   end if
   -- (longer than a screen, and than it scrolls while it is looked at)
   repeat with i = 1 to 200
      put "A line of a long menu, number" && i & return after tText
   end repeat
   delete the last char of tText
   put "OXT Tour Long Menu" into tName
   put the defaultStack into tDefault
   lock messages
   if there is a stack tName then delete stack tName
   create stack tName
   set the rect of stack tName to "300,200,700,500"
   set the defaultStack to tName
   create button "Long menu"
   set the style of it to "menu"
   set the menuMode of it to "popup"
   set the rect of it to "20,20,140,46"
   set the text of it to tText
   close stack tName
   set the defaultStack to tDefault
   unlock messages
   go stack tName
   tourWait 800
   set the defaultStack to tName
   tourMoveMouse "640,440"
   tourWait 300
   put empty into sLongMenu
   send "tourLongMenuShots" to me in 700 milliseconds
   popup button "Long menu" of stack tName at 340,240
   repeat 150 times
      if sLongMenu is not empty then exit repeat
      tourWait 100
   end repeat
   tourMouseAway
   -- (closed, not deleted, as in tour_menu_marks)
   close stack tName
   if sLongMenu is not "done" then
      put "the menu's snapshots were not taken:" && sLongMenu & return after tFails
   else
      put tourMenuArrow("03p-menu-long", "bottom") after tFails
      put tourMenuArrow("03q-menu-long-scrolled", "top") after tFails
      put tourMenuArrow("03q-menu-long-scrolled", "bottom") after tFails
   end if
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_menu_long

-- The long menu's two snapshots, as it opens and once it has scrolled, and
-- then Escape: a message of its own, for the menu is open meanwhile. The
-- snapshots are as high as the working screen, and the menu's left edge is
-- 40 points in
on tourLongMenuShots
   local tArea, tShot, tStrip, tOpen, tNow, tError
   set the caseSensitive to true
   put line 1 of the working screenRects into tArea
   put "600," & item 2 of tArea & ",1000," & item 4 of tArea into tShot
   try
      tourShotRect tShot, "03p-menu-long"
      -- onto the strip at the bottom, in two moves, so that the engine sees
      -- the pointer arrive: the menu scrolls for as long as it stays there
      tourMoveMouse "690," & (item 4 of tArea - 18)
      tourWait 100
      tourMoveMouse "700," & (item 4 of tArea - 16)
      tourWait 800
      -- and off the menu, so that it holds still, onto the stack beside it:
      -- with no window manager, as in CI, Linux gives a key to the window
      -- that the pointer is on
      tourMoveMouse "620,440"
      tourWait 300
      tourShotRect tShot, "03q-menu-long-scrolled"
   catch tError
   end try
   -- closed once the strip at its bottom shows something else (on Windows
   -- the key comes when PowerShell has started)
   put "650," & (item 4 of tArea - 24) & ",830," & (item 4 of tArea - 8) into tStrip
   export snapshot from rect tStrip to tOpen as PNG
   tourPressEscape
   repeat 40 times
      tourWait 250
      export snapshot from rect tStrip to tNow as PNG
      if base64Encode(tNow) is not base64Encode(tOpen) then exit repeat
   end repeat
   if base64Encode(tNow) is base64Encode(tOpen) then
      tourRecord "INFO menu-long: Escape has not closed the menu in 10 seconds"
   end if
   if tError is empty then
      put "done" into sLongMenu
   else
      put tourJoin(tError) into sLongMenu
   end if
end tourLongMenuShots

-- What is wrong with the arrow at pEnd (top or bottom) of the long menu in
-- the snapshot pFile, a line for each fault, or empty. An arrow is 3 to 7
-- rows of pixels that differ from their strip by more than half the range
-- of luma, narrow toward the menu's end and 5 to 14 wide at the other side
function tourMenuArrow pFile, pEnd
   local tDefault, tData, tWidth, tHeight, tError, tMenuLuma, tStripLuma, tFirst
   local tX, tY, tRow, tRows, tSeen, tFails
   put the defaultStack into tDefault
   lock messages
   try
      if there is a stack "oxt_ui_tour_pixels" then delete stack "oxt_ui_tour_pixels"
      create invisible stack "oxt_ui_tour_pixels"
      set the defaultStack to "oxt_ui_tour_pixels"
      import paint from file (sOut & slash & pFile & ".png")
      put the imageData of the last image into tData
      put the width of the last image into tWidth
      put the height of the last image into tHeight
   catch tError
   end try
   if there is a stack "oxt_ui_tour_pixels" then delete stack "oxt_ui_tour_pixels"
   set the defaultStack to tDefault
   unlock messages
   if tError is not empty then throw "the snapshot" && pFile && "could not be read:" && tourJoin(tError)
   if tHeight < 300 then throw "the snapshot" && pFile && "is only" && tHeight && "high"
   -- the ten rows of the strip that hold the arrow, clear of the menu's edge
   if pEnd is "top" then put 8 + 3 into tFirst
   else put tHeight - 8 - 12 into tFirst
   -- (150 points across, inside the menu: its lines are wider)
   put tourCommonLuma(tData, tWidth, 50, tHeight div 2 - 50, 200, tHeight div 2 + 50) into tMenuLuma
   put tourCommonLuma(tData, tWidth, 50, tFirst, 200, tFirst + 10) into tStripLuma
   repeat with tY = tFirst to tFirst + 9
      put 0 into tRow
      repeat with tX = 50 to 199
         if abs(tourLumaAt(tData, tWidth, tX, tY) - tStripLuma) > 127 then add 1 to tRow
      end repeat
      if tRow > 0 then put tRow & comma after tRows
   end repeat
   if the last char of tRows is comma then delete the last char of tRows
   put "on the menu at the" && pEnd && "in" && pFile into tSeen
   tourRecord "INFO menu-long:" && tSeen & ": the menu's luma is" && tMenuLuma & ", the strip's" && tStripLuma & \
         ", and the pixels that stand out in its rows are" && quote & tRows & quote
   if abs(tStripLuma - tMenuLuma) > 16 then
      put tSeen & ", the strip has not the menu's colour (" & tStripLuma && "and" && tMenuLuma && "in luma)" & return after tFails
   end if
   -- (the bottom one's rows from its point up, as the top one's are)
   if pEnd is "bottom" then put tourReversed(tRows) into tRows
   if the number of items of tRows < 3 or the number of items of tRows > 7 or item 1 of tRows > 4 or \
         item -1 of tRows < 5 or item -1 of tRows > 14 then
      put tSeen & ", there is no arrow (rows of" && quote & tRows & quote && "pixels that stand out)" & return after tFails
   end if
   return tFails
end tourMenuArrow

-- The luma (Rec. 601, 0 to 255) of a pixel of an image's imageData, and the
-- one that most pixels of a rectangle in it have
function tourLumaAt @pData, pWidth, pX, pY
   local tAt
   put (pY * pWidth + pX) * 4 into tAt
   return round((299 * byteToNum(byte tAt + 2 of pData) + 587 * byteToNum(byte tAt + 3 of pData) + \
         114 * byteToNum(byte tAt + 4 of pData)) / 1000)
end tourLumaAt

function tourCommonLuma @pData, pWidth, pLeft, pTop, pRight, pBottom
   local tCounts, tKey, tBest, tX, tY
   repeat with tY = pTop to pBottom - 1
      repeat with tX = pLeft to pRight - 1
         add 1 to tCounts[tourLumaAt(pData, pWidth, tX, tY)]
      end repeat
   end repeat
   put the first line of the keys of tCounts into tBest
   repeat for each key tKey in tCounts
      if tCounts[tKey] > tCounts[tBest] then put tKey into tBest
   end repeat
   return tBest
end tourCommonLuma

-- The items of a list, the last one first
function tourReversed pItems
   local tItem, tResult
   repeat for each item tItem in pItems
      put tItem & comma before tResult
   end repeat
   return char 1 to -2 of tResult
end tourReversed

-- The words of a menu's items as the engine draws them on Linux, as for
-- tour_menu_marks: they must stand out from the menu behind them, on the
-- theme's colour and on a window's own colours, dark and light. A menu
-- takes the first colour above its button, and until rc.6.16 its words
-- were the theme's whatever that colour was: the theme's dark grey on a
-- dark window in the light appearance (Adwaita's on 48,52,58 differed by
-- 2 in luma) and its light grey on a light window in the dark one. What
-- differs between two snapshots of a menu with an item of words and the
-- same menu with that item blank is the words, and the most one of their
-- pixels differs from the menu there must be more than half the range of
-- luma, as for a mark. A step of its own, so that the two take less than
-- the watchdog's 20 seconds each
on tour_menu_words
   local tName, tDefault, tFails, tColours, tColour, tPass
   if the platform is not "Linux" then
      tourRecord "INFO menu-words: the engine draws its menus' words so on Linux only"
      exit tour_menu_words
   end if
   if shell("command -v xdotool") is empty then
      tourRecord "INFO menu-words: there is no xdotool to close the menu with"
      exit tour_menu_words
   end if
   put "OXT Tour Menu Words" into tName
   put the defaultStack into tDefault
   lock messages
   if there is a stack tName then delete stack tName
   create stack tName
   set the rect of stack tName to "300,200,700,500"
   set the defaultStack to tName
   create button "Words"
   set the style of it to "menu"
   set the menuMode of it to "popup"
   set the rect of it to "20,20,140,46"
   set the text of it to "The first item, plain" & return & "Readable words" & return & "The last item, plain"
   create button "No words"
   set the style of it to "menu"
   set the menuMode of it to "popup"
   set the rect of it to "160,20,280,46"
   set the text of it to "The first item, plain" & return & space & return & "The last item, plain"
   close stack tName
   set the defaultStack to tDefault
   unlock messages
   go stack tName
   tourWait 800
   tourMarksPopup tName, "Words", "03f-menu-words"
   tourMarksPopup tName, "No words", "03g-menu-no-words"
   put tourWordsCheck("03f-menu-words", "03g-menu-no-words", "the theme's colour") after tFails
   put "48,52,58" & return & "236,236,236" into tColours
   put 0 into tPass
   repeat for each line tColour in tColours
      add 1 to tPass
      set the backgroundColor of stack tName to tColour
      tourWait 300
      tourMarksPopup tName, "Words", "03h-menu-words-own-colour-" & tPass
      tourMarksPopup tName, "No words", "03i-menu-no-words-own-colour-" & tPass
      put tourWordsCheck("03h-menu-words-own-colour-" & tPass, "03i-menu-no-words-own-colour-" & tPass, \
            "the window's own colour" && tColour) after tFails
   end repeat
   -- (closed, not deleted, as in tour_menu_marks)
   close stack tName
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_menu_words

-- Empty if the words of an item stand out from the menu: the snapshot
-- pWords (a menu with an item of words) against pNoWords (the same menu
-- with that item blank), the menu's colour named pWhat; else a line that
-- says by how little they do
function tourWordsCheck pWords, pNoWords, pWhat
   local tGroups, tGroup, tMost, tPixels
   put tourMarksGroups(sOut & slash & pWords & ".png", sOut & slash & pNoWords & ".png") into tGroups
   put 0 into tMost
   put 0 into tPixels
   repeat for each line tGroup in tGroups
      add item 5 of tGroup to tPixels
      put max(tMost, item 6 of tGroup) into tMost
   end repeat
   tourRecord "INFO menu-words:" && pWhat & ": an item's words," && tPixels && \
         "pixels, differ from the menu by at most" && tMost && "in luma"
   -- the words are some hundreds of pixels
   if tPixels < 20 then
      return "on" && pWhat & ", the menus' snapshots differ in" && tPixels && \
            "pixels, not in an item's words" & return
   end if
   if tMost <= 127 then
      return "on" && pWhat & ", an item's words differ from the menu by" && tMost && \
            "in luma (0 to 255): they cannot be read" & return
   end if
   return empty
end tourWordsCheck

-- The words of the item a menu opens with hilited (the one under the
-- mouse), as the engine draws them on Linux on the theme's hilite: GTK's
-- selection colour. The theme draws its own hilited words lighter than
-- its hilite (Adwaita's white on 74,144,217, Adwaita-dark's on 33,93,156),
-- and on a window's own colour the item's must be lighter too, and by at
-- least half as much. Until rc.6.17 they were the first background
-- colour from the item up (the engine's DI_PSEUDO_BUTTON_TEXT_SEL
-- inherits as a background does), so in a window of a dark colour of its
-- own they were that colour on the selection blue: 48,52,58, darker than
-- the hilite in both appearances (rc.6.16's screenshots 03h, own colour
-- 1). On the theme's own colour they must be 60 or more from the hilite:
-- the first GTK 3 builds drew the white of selected text on the light grey
-- of Yaru's menus, 34 from it, and a check beside the theme's own words
-- alone cannot see that. The two menus differ in that item's words alone.
-- A step of its own, as tour_menu_words, for the watchdog's 20 seconds
on tour_menu_armed_words
   local tName, tDefault, tFails, tColours, tColour, tPass, tTheme
   if the platform is not "Linux" then
      tourRecord "INFO menu-armed-words: the engine draws its menus' words so on Linux only"
      exit tour_menu_armed_words
   end if
   if shell("command -v xdotool") is empty then
      tourRecord "INFO menu-armed-words: there is no xdotool to close the menu with"
      exit tour_menu_armed_words
   end if
   put "OXT Tour Menu Armed Words" into tName
   put the defaultStack into tDefault
   lock messages
   if there is a stack tName then delete stack tName
   create stack tName
   set the rect of stack tName to "300,200,700,500"
   set the defaultStack to tName
   create button "Armed words"
   set the style of it to "menu"
   set the menuMode of it to "popup"
   set the rect of it to "20,20,140,46"
   set the text of it to "Readable words" & return & "The second item, plain" & return & "The last item, plain"
   create button "No armed words"
   set the style of it to "menu"
   set the menuMode of it to "popup"
   set the rect of it to "160,20,280,46"
   set the text of it to space & return & "The second item, plain" & return & "The last item, plain"
   close stack tName
   set the defaultStack to tDefault
   unlock messages
   go stack tName
   tourWait 800
   tourMarksPopup tName, "Armed words", "03j-menu-armed-words"
   tourMarksPopup tName, "No armed words", "03k-menu-armed-no-words"
   put tourArmedWords("03j-menu-armed-words", "03k-menu-armed-no-words") into tTheme
   tourRecord "INFO menu-armed-words: the theme's colour: the hilited item's words," && item 1 of tTheme && \
         "pixels, differ from the hilite by at most" && item 2 of tTheme && "in luma (signed, words less hilite)"
   if item 1 of tTheme < 20 or item 2 of tTheme is 0 then
      put "on the theme's colour, the menus' snapshots differ in" && item 1 of tTheme && \
            "pixels, not in the hilited item's words" & return after tFails
   else
      if abs(item 2 of tTheme) < 60 then
         put "on the theme's colour, the hilited item's words differ from the hilite by" && item 2 of tTheme && \
               "in luma (0 to 255): they cannot be read" & return after tFails
      end if
      put "48,52,58" & return & "236,236,236" into tColours
      put 0 into tPass
      repeat for each line tColour in tColours
         add 1 to tPass
         set the backgroundColor of stack tName to tColour
         tourWait 300
         tourMarksPopup tName, "Armed words", "03l-menu-armed-words-own-colour-" & tPass
         tourMarksPopup tName, "No armed words", "03m-menu-armed-no-words-own-colour-" & tPass
         put tourArmedWordsCheck(tourArmedWords("03l-menu-armed-words-own-colour-" & tPass, \
               "03m-menu-armed-no-words-own-colour-" & tPass), item 2 of tTheme, \
               "the window's own colour" && tColour) after tFails
      end repeat
   end if
   -- (closed, not deleted, as in tour_menu_marks)
   close stack tName
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_menu_armed_words

-- What differs between the snapshot pWords (a menu whose hilited item has
-- words) and pNoWords (the same menu with that item blank): the number of
-- pixels that differ, and the difference in luma (Rec. 601, 0 to 255) of
-- the one that differs most, signed: the words' luma less the hilite's
-- there, so above 0 where the words are the lighter
function tourArmedWords pWords, pNoWords
   local tGroups, tGroup, tPixels, tMost
   put tourMarksGroups(sOut & slash & pWords & ".png", sOut & slash & pNoWords & ".png") into tGroups
   put 0 into tPixels
   put 0 into tMost
   repeat for each line tGroup in tGroups
      add item 5 of tGroup to tPixels
      if abs(item 8 of tGroup) > abs(tMost) then put item 8 of tGroup into tMost
   end repeat
   return tPixels & "," & tMost
end tourArmedWords

-- Empty if the hilited item's words, as tourArmedWords measured them
-- (pSeen) on the colour named pWhat, are on the same side of the hilite as
-- the theme's own (pTheme, signed) and at least half as far from it; else
-- a line that says how they are not
function tourArmedWordsCheck pSeen, pTheme, pWhat
   tourRecord "INFO menu-armed-words:" && pWhat & ": the hilited item's words," && item 1 of pSeen && \
         "pixels, differ from the hilite by at most" && item 2 of pSeen && "in luma (the theme's own by" && pTheme & ")"
   if item 1 of pSeen < 20 then
      return "on" && pWhat & ", the menus' snapshots differ in" && item 1 of pSeen && \
            "pixels, not in the hilited item's words" & return
   end if
   if (item 2 of pSeen > 0) is not (pTheme > 0) or abs(item 2 of pSeen) * 2 < abs(pTheme) then
      return "on" && pWhat & ", the hilited item's words differ from the hilite by" && item 2 of pSeen && \
            "in luma, where the theme's own differ by" && pTheme & ": they cannot be read as the theme's" & return
   end if
   return empty
end tourArmedWordsCheck

-- File > New Stack's preset sizes, the ones Preferences lists with "Show a
-- list of preset new stack sizes in File menu > New Stack": among them
-- SVGA's 800 x 600 and three quarters of the main screen's width and
-- height (richmond62, openxtalk.org p=25902), each making a stack of its
-- size, and the sizes there were before; without the preference, none of
-- them. The preference and the question that names a new stack are put
-- back as they were, and the stacks made are deleted
on tour_new_stack_sizes
   local tMb, tPresets, tRename, tW, tH, tSizes, tFails, tWant, tBefore, tStack, tNew, tError
   put "revMenuBar" into tMb
   if there is not a stack tMb or there is not a button "File" of group "revMenuBar" of stack tMb then
      throw "failed: the IDE has no File menu (button File of group revMenuBar of stack revMenubar)"
   end if
   put the cShowPresetSizes of stack "revPreferences" into tPresets
   put the cAskForNewStackRename of stack "revPreferences" into tRename
   put round((item 3 of the screenRect - item 1 of the screenRect) * 3 / 4) into tW
   put round((item 4 of the screenRect - item 2 of the screenRect) * 3 / 4) into tH
   try
      set the cAskForNewStackRename of stack "revPreferences" to false
      set the cShowPresetSizes of stack "revPreferences" to false
      put tourNewStackSizes() into tSizes
      tourRecord "INFO new-stack-sizes without the preference:" && tourJoin(tSizes)
      if "Default Size" is not in line 1 of tSizes then
         put "File > New Stack has no Default Size" & return after tFails
      end if
      if "SVGA (800x600)" is among the lines of tSizes or "Three Quarters" is in tSizes then
         put "File > New Stack lists preset sizes when Preferences says not to" & return after tFails
      end if
      set the cShowPresetSizes of stack "revPreferences" to true
      put tourNewStackSizes() into tSizes
      tourRecord "INFO new-stack-sizes with the preference:" && tourJoin(tSizes)
      repeat for each item tWant in "VGA (640x480),XGA (1024x768),WXGA HD 16:9 (1366x768),SVGA (800x600)"
         if tWant is not among the lines of tSizes then
            put "File > New Stack has no" && quote & tWant & quote & return after tFails
         end if
      end repeat
      put "Three Quarters of the Screen (" & tW & "x" & tH & ")" into tWant
      if tWant is not among the lines of tSizes then
         put "File > New Stack has no" && quote & tWant & quote && "for the screenRect" && the screenRect & return after tFails
      end if
      -- each new size makes a stack of that size
      repeat for each item tWant in "SVGA (800x600)," & "Three Quarters of the Screen (" & tW & "x" & tH & ")"
         if tWant is not among the lines of tSizes then next repeat
         put the mainStacks into tBefore
         dispatch "revMenubarFileMenuPick" to stack tMb with "New Stack|" & tWant
         tourWait 300
         put empty into tNew
         repeat for each line tStack in the mainStacks
            if tStack is not among the lines of tBefore then put tStack & return after tNew
         end repeat
         put line 1 to -1 of tNew into tNew
         if the number of lines of tNew is not 1 then
            put "File > New Stack >" && tWant && "made" && the number of lines of tNew && "stacks:" && tourJoin(tNew) & return after tFails
         else
            tourRecord "INFO new-stack-sizes:" && tWant && "made" && quote & tNew & quote && \
                  the width of stack tNew & "x" & the height of stack tNew
            if the width of stack tNew & "x" & the height of stack tNew is not char 2 to -2 of the last word of tWant then
               put "File > New Stack >" && tWant && "made a stack of" && the width of stack tNew & "x" & the height of stack tNew & return after tFails
            end if
         end if
         repeat for each line tStack in tNew
            delete stack tStack
         end repeat
      end repeat
   catch tError
   end try
   set the cShowPresetSizes of stack "revPreferences" to tPresets
   set the cAskForNewStackRename of stack "revPreferences" to tRename
   dispatch "revMenubarBuildMenus" to stack tMb
   if tError is not empty then throw tError
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_new_stack_sizes

-- The items of File > New Stack, as the IDE's menu bar builds them now
function tourNewStackSizes
   local tLine, tIn, tSizes
   dispatch "revMenubarBuildMenus" to stack "revMenuBar"
   put false into tIn
   repeat for each line tLine in the text of button "File" of group "revMenuBar" of stack "revMenuBar"
      if char 1 of tLine is not tab then
         put tLine contains "New Stack" into tIn
      else if tIn then
         put char 2 to -1 of tLine & return after tSizes
      end if
   end repeat
   return line 1 to -1 of tSizes
end tourNewStackSizes

-- Opens the pop-up menu of the button pButton of the stack pStack where
-- the step's snapshots are taken, takes the snapshot pFile while it is
-- open, and closes it. The long names of the first and last items make
-- the menus as wide with a submenu as without (an item with a submenu
-- needs its name's width and 16 more)
local sMarksShot

-- Empty if each mark in the snapshot pMarks (a menu with a tick, a dot
-- and a submenu's arrow) stands out from the menu, by more than half the
-- range of luma, against pNoMarks (the same menu without them), the
-- menu's colour named pWhat; else a line for each that does not
function tourMarksCheck pMarks, pNoMarks, pWhat
   local tGroups, tGroup, tMarks, tFails
   put tourMarksGroups(sOut & slash & pMarks & ".png", sOut & slash & pNoMarks & ".png") into tGroups
   -- a group of a few pixels is not a mark
   put 0 into tMarks
   repeat for each line tGroup in tGroups
      if item 5 of tGroup < 4 then next repeat
      -- the submenu's name, a pixel or two further right in a submenu's
      -- item: not a mark. Wider than any mark (the tick is 7 pixels, the
      -- dot and the arrow 4), or in pieces where the menu without marks
      -- shows its letters too. Its colour is the theme's text colour,
      -- which can be close to a window's own colour: the theme's black on
      -- a dark window in the light appearance, its white on a light one
      -- in the dark appearance
      if item 3 of tGroup - item 1 of tGroup >= 16 or item 7 of tGroup > 16 then
         tourRecord "INFO menu-marks:" && pWhat & ": the submenu's name moved at" && item 1 to 4 of tGroup & \
               ", not a mark (the menu without marks has text there)"
         next repeat
      end if
      add 1 to tMarks
      tourRecord "INFO menu-marks:" && pWhat & ": a mark at" && item 1 to 4 of tGroup & "," && item 5 of tGroup && \
            "pixels, which differ from the menu by" && item 6 of tGroup && "in luma"
      if item 6 of tGroup <= 127 then
         put "on" && pWhat & ", the mark at" && item 1 to 4 of tGroup && "differs from the menu by" && \
               item 6 of tGroup && "in luma (0 to 255)" & return after tFails
      end if
   end repeat
   -- the tick, the dot and the arrow
   if tMarks < 3 then
      put "on" && pWhat & ", the menus' snapshots differ in" && tMarks && \
            "places, not in the tick, the dot and the arrow" & return after tFails
   end if
   return tFails
end tourMarksCheck

command tourMarksPopup pStack, pButton, pFile
   set the defaultStack to pStack
   get shell("xdotool mousemove 340 240")
   tourWait 300
   put empty into sMarksShot
   send "tourMarksShot" && quote & pFile & quote to me in 700 milliseconds
   popup button pButton of stack pStack at 340,240
   repeat 50 times
      if sMarksShot is not empty then exit repeat
      tourWait 100
   end repeat
   tourWait 500
end tourMarksPopup

on tourMarksShot pFile
   local tError
   try
      tourShotRect kMarksRect, pFile
   catch tError
      tourRecord "INFO" && pFile && "FAILED" && tourJoin(tError)
   end try
   get shell("xdotool key Escape")
   put "done" into sMarksShot
end tourMarksShot

-- As tourMarksPopup, for a menu whose second item opens a submenu: once
-- the menu is open the pointer moves onto that item, which opens the
-- submenu (the menu opens with its corner at 640,440 of the screen, and
-- its items are 21 pixels apart, as the marks of 03b-menu-marks show),
-- the snapshot pFile is taken of the menu with its submenu, and Escape
-- closes them. Each part comes as a message of its own, as the menu is
-- open inside the popup command
command tourSubMarksPopup pStack, pButton, pFile
   set the defaultStack to pStack
   get shell("xdotool mousemove 340 240")
   tourWait 300
   put empty into sMarksShot
   send "tourSubMarksOpen" && quote & pFile & quote to me in 700 milliseconds
   popup button pButton of stack pStack at 340,240
   repeat 50 times
      if sMarksShot is not empty then exit repeat
      tourWait 100
   end repeat
   tourWait 500
end tourSubMarksPopup

on tourSubMarksOpen pFile
   -- (in two moves: the engine opens a submenu as the pointer moves on
   -- its item)
   get shell("xdotool mousemove 690 470")
   get shell("xdotool mousemove 700 474")
   send "tourSubMarksShot" && quote & pFile & quote to me in 800 milliseconds
end tourSubMarksOpen

on tourSubMarksShot pFile
   local tError
   try
      tourShotRect kSubMarksRect, pFile
   catch tError
      tourRecord "INFO" && pFile && "FAILED" && tourJoin(tError)
   end try
   get shell("xdotool key Escape")
   send "tourSubMarksClose" to me in 300 milliseconds
end tourSubMarksShot

-- (the first Escape may close the submenu alone)
on tourSubMarksClose
   get shell("xdotool key Escape")
   put "done" into sMarksShot
end tourSubMarksClose

-- What differs between two snapshots of the same size (PNG files): the
-- pixels that are not the same in both, in groups of neighbours (a pixel
-- at most 2 away from one of a group is in it). Returns a line for each
-- group: its left, top, right and bottom in the snapshots, its number of
-- pixels, the largest difference in luma (Rec. 601, 0 to 255) of one of
-- its pixels between the two snapshots, how far apart in luma its pixels
-- are in the second snapshot (0 where that one shows only the menu's own
-- colour, as under a mark), and the largest difference again with its
-- sign: the first snapshot's luma less the second's (tourArmedWords)
function tourMarksGroups pFileA, pFileB
   local tDefault, tA, tB, tW, tH, tAt, tLumaA, tLumaB, tDiff, tKey, tSeen
   local tQueue, tHead, tTail, tPoint, tX, tY, tNext, tBounds, tCount, tMax, tGroups, tError, i, dx, dy
   local tLumaOfB, tLeast, tMost, tSigned, tSignedMost
   if there is not a file pFileA or there is not a file pFileB then
      throw "there are not both snapshots," && pFileA && "and" && pFileB
   end if
   put the defaultStack into tDefault
   lock messages
   try
      if there is a stack "oxt_ui_tour_pixels" then delete stack "oxt_ui_tour_pixels"
      create invisible stack "oxt_ui_tour_pixels"
      set the defaultStack to "oxt_ui_tour_pixels"
      import paint from file pFileA
      put the imageData of the last image into tA
      put the width of the last image into tW
      put the height of the last image into tH
      import paint from file pFileB
      put the imageData of the last image into tB
      if the width of the last image is not tW or the height of the last image is not tH then
         put empty into tA
      end if
   catch tError
      put empty into tA
   end try
   if there is a stack "oxt_ui_tour_pixels" then delete stack "oxt_ui_tour_pixels"
   set the defaultStack to tDefault
   unlock messages
   if tError is not empty then throw "the snapshots could not be read:" && tourJoin(tError)
   if tA is empty or tW * tH is 0 then throw "the snapshots" && pFileA && "and" && pFileB && "are not of the same size"
   repeat with i = 0 to tW * tH - 1
      put i * 4 into tAt
      if byteToNum(byte tAt + 2 of tA) is byteToNum(byte tAt + 2 of tB) and \
            byteToNum(byte tAt + 3 of tA) is byteToNum(byte tAt + 3 of tB) and \
            byteToNum(byte tAt + 4 of tA) is byteToNum(byte tAt + 4 of tB) then next repeat
      put 299 * byteToNum(byte tAt + 2 of tA) + 587 * byteToNum(byte tAt + 3 of tA) + 114 * byteToNum(byte tAt + 4 of tA) into tLumaA
      put 299 * byteToNum(byte tAt + 2 of tB) + 587 * byteToNum(byte tAt + 3 of tB) + 114 * byteToNum(byte tAt + 4 of tB) into tLumaB
      put round(abs(tLumaA - tLumaB) / 1000) into tDiff[(i mod tW) & "," & (i div tW)]
      put round((tLumaA - tLumaB) / 1000) into tSigned[(i mod tW) & "," & (i div tW)]
      put round(tLumaB / 1000) into tLumaOfB[(i mod tW) & "," & (i div tW)]
   end repeat
   repeat for each key tKey in tDiff
      if tSeen[tKey] is true then next repeat
      put true into tSeen[tKey]
      put tKey into tQueue[1]
      put 1 into tHead
      put 1 into tTail
      put tKey & "," & tKey into tBounds
      put 0 into tCount
      put 0 into tMax
      put 255 into tLeast
      put 0 into tMost
      put 0 into tSignedMost
      repeat while tHead <= tTail
         put tQueue[tHead] into tPoint
         add 1 to tHead
         add 1 to tCount
         put max(tMax, tDiff[tPoint]) into tMax
         if abs(tSigned[tPoint]) > abs(tSignedMost) then put tSigned[tPoint] into tSignedMost
         put min(tLeast, tLumaOfB[tPoint]) into tLeast
         put max(tMost, tLumaOfB[tPoint]) into tMost
         put item 1 of tPoint into tX
         put item 2 of tPoint into tY
         put min(item 1 of tBounds, tX) into item 1 of tBounds
         put min(item 2 of tBounds, tY) into item 2 of tBounds
         put max(item 3 of tBounds, tX) into item 3 of tBounds
         put max(item 4 of tBounds, tY) into item 4 of tBounds
         repeat with dx = -2 to 2
            repeat with dy = -2 to 2
               put (tX + dx) & "," & (tY + dy) into tNext
               if tDiff[tNext] is empty or tSeen[tNext] is true then next repeat
               put true into tSeen[tNext]
               add 1 to tTail
               put tNext into tQueue[tTail]
            end repeat
         end repeat
      end repeat
      delete variable tQueue
      put tBounds & "," & tCount & "," & tMax & "," & (tMost - tLeast) & "," & tSignedMost & return after tGroups
   end repeat
   return line 1 to -1 of tGroups
end tourMarksGroups

on tour_sample
   local tStack
   put tourSampleStack() into tStack
   go tStack
   tourWait 800
   tourShotStack kSample, "04-sample-stack"
end tour_sample

-- The controls whose drawing went wrong on macOS 10.14 and later, where
-- the engine draws them with AppKit (engine/src/mac-theme-draw.mm), checked by
-- the pixels on the screen, on every platform: an empty text field and an
-- empty list field have a frame that shows on the card (it was white on
-- white), a tabbed button draws its tabs (only the names showed), a
-- scrollbar whose thumbSize is its whole range draws its track (nothing of
-- it showed), a slider draws all its knob (the top and bottom were cut
-- off), and a disabled one is drawn too, with its knob. On the Mac the global
-- useSystemWindowColor makes the card the system's window colour and
-- back. A check that fails names what it saw, and fails the step.
local sCtlChecks, sCtlFails, sPixWidth, sPixHeight, sPixData
on tour_controls
   local tStack, tBack, tInside, tWhere, tMax, tExtent, tOn, tOff, tTool, tFocused, tError
   put 0 into sCtlChecks
   put empty into sCtlFails
   put tourControlsStack() into tStack
   go tStack
   tourWait 800
   tourShotStack kControls, "04b-controls"
   
   -- The card's own colour, where nothing is
   tourGrab "Back"
   put tourLum(10, 10) into tBack
   tourRecord "INFO controls: the card is" && tBack && "(the luminance of its pixels, 0 to 255)"
   
   repeat for each item tWhere in "Empty,EmptyList"
      tourGrab tWhere
      -- the frame: a point of the outer three along the left and top edges
      -- that differs both from the card and from the field's inside (in
      -- the dark the inside is darker than the card)
      put tourLum(sPixWidth div 2, sPixHeight div 2) into tInside
      put max(tourFramePoints(0, 0, 3, sPixHeight, tBack, tInside), \
            tourFramePoints(0, 0, sPixWidth, 3, tBack, tInside)) into tMax
      tourCtlCheck tMax > 0, "the field" && tWhere && "has a frame that shows on the card (the card" && tBack & ", the inside" && tInside & ")"
   end repeat
   
   -- The tabs: the column three points in from the left of the first tab,
   -- left of its name, from the top to below the tabs. Undrawn tabs read
   -- 0; Windows' light tabs, near white on its light grey card, read 23
   tourGrab "Tabs"
   put tourMaxDiff(3, 0, 4, 30, tBack) into tMax
   tourCtlCheck tMax >= 16, "the tabs are drawn (" & tMax & ")"
   -- On a dark card the pane under the tabs is dark too: Windows' theme
   -- drew it white, under the names in the dark mode's white
   if tBack < 100 then
      put tourLum(sPixWidth div 2, sPixHeight * 2 div 3) into tInside
      tourRecord "INFO controls: the tabs' pane is" && tInside && "on the card's" && tBack
      tourCtlCheck tInside < 100, "the tabs' pane is dark on the dark card (" & tInside & ")"
   end if

   tourGrab "Track"
   put tourMaxDiff(0, 0, sPixWidth, sPixHeight, tBack) into tMax
   tourCtlCheck tMax >= 12, "a scrollbar with nothing to scroll draws its track (" & tMax & ")"
   
   tourGrab "Scroll"
   put tourMaxDiff(0, 0, sPixWidth, sPixHeight, tBack) into tMax
   tourCtlCheck tMax >= 24, "a scrollbar with something to scroll is drawn (" & tMax & ")"
   -- On a dark card a scrollbar's track is dark too: in Windows' dark
   -- mode the theme drew it light grey, with white arrows, whatever the
   -- appearance (engine/src/w32theme.cpp, OXTWin32DrawDarkScrollPart). A
   -- point of the track three quarters along, clear of the thumb (from 30
   -- to 50) and of the arrows
   if tBack < 100 then
      put tourLum(sPixWidth * 3 div 4, sPixHeight div 2) into tInside
      tourRecord "INFO controls: a scrollbar's track is" && tInside && "on the card's" && tBack
      tourCtlCheck tInside < 100, "a scrollbar's track is dark on the dark card (" & tInside & ")"
   end if
   
   repeat for each item tWhere in "Slider,SliderOff"
      tourGrab tWhere
      put tourMaxDiff(0, 0, sPixWidth, sPixHeight, tBack) into tMax
      -- 12, not 24: the light knob is white on the white card, and only
      -- its edge and its shadow below show, by 15 or more
      put tourRowsDrawn(tBack, 12) into tExtent
      tourRecord "INFO controls:" && tWhere && "differs by" && tMax && "and is drawn in rows" && tExtent && "of 0 to" && sPixHeight - 1
      tourCtlCheck tMax >= 24, "the slider" && tWhere && "is drawn (" & tMax & ")"
      -- Its knob is there, and not the track alone, which is 4 points high:
      -- the GTK 3 build drew a disabled slider with no knob. The rows are 13
      -- (the Mac's disabled one, in the light) or more
      tourCtlCheck tExtent is not empty and item 2 of tExtent - item 1 of tExtent + 1 >= 10, \
            "the slider" && tWhere && "has its knob (rows" && tExtent & ")"
      -- The knob of a slider is taller than its track: cut off on the Mac,
      -- the drawing ended two points in from the top and bottom, 14 high
      if tWhere is "Slider" and the platform is "MacOS" then
         tourCtlCheck tExtent is not empty and item 2 of tExtent - item 1 of tExtent + 1 >= 16, \
               "the knob of the slider is drawn whole (rows" && tExtent & ")"
      end if
      -- Windows' theme says how large the knob is in pixels of the screen,
      -- and those were taken for points: 27 rows at 150 percent, where it
      -- has 19 at 100 (engine/src/theme-pixels.h)
      if tWhere is "Slider" and the platform is "Win32" then
         tourCtlCheck tExtent is not empty and item 2 of tExtent - item 1 of tExtent + 1 <= 22, \
               "the knob of the slider has its usual height (rows" && tExtent & ")"
      end if
   end repeat
   
   -- A standard button taller than the Mac's push button (50 points to
   -- its 21) is drawn its whole height, as Windows and Linux draw it: on
   -- the Mac the push button's rounded bezel stayed 21 points high in the
   -- middle of it, the rest of its rect the card (Skids, openxtalk.org
   -- p=25824; engine/src/mac-theme-draw.mm, kOXTMacFlexiblePushHeight). The rows
   -- where it differs from the card, its edges included, span four fifths
   -- of its height or more
   tourGrab "Tall"
   put tourRowsDrawn(tBack, 12) into tExtent
   tourRecord "INFO controls: the tall standard button is drawn in rows" && tExtent && "of 0 to" && sPixHeight - 1
   tourCtlCheck tExtent is not empty and item 2 of tExtent - item 1 of tExtent + 1 >= sPixHeight * 4 div 5, \
         "the tall standard button is drawn its whole height (rows" && tExtent && "of 0 to" && sPixHeight - 1 & ")"
   
   -- A disabled label is fainter than an enabled one, and still seen. On
   -- Windows' dark mode it was etched in the theme's white and grey, and
   -- read as an enabled one (the menu bar's Group); on a dark GTK theme it
   -- all but vanished (engine/src/buttondraw.cpp,
   -- OXTButtonDisabledInkOnDarkTheme). The most a label's points differ
   -- from its button's face: 223 and 223 on Windows' dark, 210 and 16 on
   -- Linux's, 225 and 51 on Windows' light, 164 and 72 on the Mac's dark
   put tourLabelInk("LabelOn", 12) into tOn
   put tourLabelInk("LabelOff", 12) into tOff
   tourRecord "INFO controls: a standard button's label differs from its face by" && tOn & ", a disabled one's by" && tOff
   tourCtlCheck tOff <= tOn * 0.7, "a disabled label is fainter than an enabled one (" & tOff && "to" && tOn & ")"
   tourCtlCheck tOff >= 24, "a disabled label is seen on its button (" & tOff & ")"
   
   -- A hilited standard button's label is seen on it: from macOS 11 the
   -- Mac draws a hilited push button light grey in the light appearance,
   -- and its label was forced white on it (15; the Dictionary's chosen
   -- syntax, "xTalk Script")
   put tourLabelInk("Hilited", 12) into tMax
   tourRecord "INFO controls: a hilited standard button's label differs from its face by" && tMax
   tourCtlCheck tMax >= 72, "a hilited standard button's label is seen on it (" & tMax & ")"
   
   -- An option menu and a combo box show the arrow that says they open a
   -- menu, in their right 20 points: Windows' dark mode drew them as plain
   -- boxes (engine/src/w32theme.cpp, drawwidget). The most a point there
   -- differs from the button's face: 0 there, 139 or more elsewhere
   repeat for each item tWhere in "Option,Combo"
      tourGrab tWhere
      put tourLum(8, sPixHeight div 2) into tInside
      put tourMaxDiff(sPixWidth - 20, 3, sPixWidth - 3, sPixHeight - 3, tInside) into tMax
      tourRecord "INFO controls: the right of the" && tWhere && "button differs from its face (" & tInside & ") by" && tMax
      tourCtlCheck tMax >= 48, "the" && tWhere && "button shows its arrow (" & tMax & ")"
   end repeat

   -- The arrow of a combo box points down. macOS 26 drew the Mac's combo
   -- boxes upside down, the shadow of their frame at the top (engine/src/
   -- mac-theme-draw.mm, OXTMacThemeDrawButton); held on the Mac, logged elsewhere
   tourGrab "Combo"
   put tourArrowSpans(sPixWidth - 17, 6, sPixWidth - 5, sPixHeight - 6) into tExtent
   tourRecord "INFO controls: the arrow of the combo box is" && tExtent && "points wide, row by row"
   if the platform is "MacOS" then
      tourCtlCheck item 1 of tExtent > item -1 of tExtent, "the arrow of the combo box points down (its rows are" && tExtent && "points wide)"
   end if

   -- An option menu keeps the keyboard focus after a choice, and its words
   -- are read with it as without. On Linux they turned the white that goes
   -- with the hilite, and the GTK theme draws the menu over that: white on
   -- light grey (engine/src/buttondraw.cpp). Clear of the arrow, and of the
   -- line that the theme draws around the words. A Mac's option menu takes
   -- no keyboard focus (OXTButton::kfocus). With the browse tool, as a person
   -- has it then: with another one a window that the system gives the focus
   -- gives it to none of its controls (OXTStack::kfocus), and on Windows,
   -- which tells of its focus later, the menu had lost it again
   if the platform is not "MacOS" then
      tourGrab "Option"
      put tourMaxDiff(8, 6, sPixWidth - 50, sPixHeight - 6, tourLum(8, sPixHeight div 2)) into tOff
      put the tool into tTool
      choose browse tool
      go stack kControls
      tourWait 500
      focus on button "Option" of card 1 of stack kControls
      tourWait 300
      put the focusedObject is the long id of button "Option" of card 1 of stack kControls into tFocused
      if not tFocused then
         tourRecord "INFO controls: the option menu has not got the focus, but" && the focusedObject
         tourCtlCheck the platform is not "Linux", "the option menu takes the focus (" & the focusedObject & ")"
      end if
      tourGrab "Option"
      put tourMaxDiff(8, 6, sPixWidth - 50, sPixHeight - 6, tourLum(8, sPixHeight div 2)) into tOn
      tourShotStack kControls, "04d-controls-menu-focus"
      focus on nothing
      choose tTool
      tourRecord "INFO controls: the words of the option menu differ from its face by" && tOff & \
            ", and while it has the focus (" & tFocused & ") by" && tOn
      tourCtlCheck tOn >= tOff * 0.75, "an option menu that has the focus can be read (" & tOn && "to" && tOff && "without it)"
      tourCheckMenuButton
   end if
   tourCheckEmptyField

   -- The window colour: on the Mac in light mode the card turns the
   -- system's window colour and back; in dark mode it is that colour
   -- already, and elsewhere nothing changes
   try
      do "set the useSystemWindowColor to true"
      tourWait 500
      tourGrab "Back"
      put tourLum(10, 10) into tOn
      tourShotStack kControls, "04c-controls-window-color"
      do "set the useSystemWindowColor to false"
      tourWait 500
      tourGrab "Back"
      put tourLum(10, 10) into tOff
      tourRecord "INFO controls: the card with the useSystemWindowColor:" && tOn & ", without:" && tOff
      if the platform is "MacOS" and tBack >= 128 then
         tourCtlCheck abs(tOn - tBack) >= 6, "the useSystemWindowColor makes the card the window colour (" & tBack && "to" && tOn & ")"
      else
         tourCtlCheck abs(tOn - tBack) < 3, "the useSystemWindowColor changes nothing here (" & tBack && "to" && tOn & ")"
      end if
      tourCtlCheck abs(tOff - tBack) < 3, "the card is its own colour again without the useSystemWindowColor (" & tBack && "to" && tOff & ")"
   catch tError
      tourCtlCheck false, "the useSystemWindowColor:" && tourJoin(tError)
   end try
   
   -- A colour of the card's own (TerryL, openxtalk.org p=25957: "the
   -- card's backgroundColor bleeds into buttons and the tab panel"; on
   -- Windows, by the reporter's reading of a picture, p=25982). A control
   -- with no colour of its own takes its owner's, as in LiveCode, but one
   -- a theme draws, such as a push button or a tab pane, has the theme's
   -- face. A snapshot for the review, and what the standard button's face
   -- and the tab panel's inside are drawn in, logged: measured, not held,
   -- until the snapshots show which platform draws what
   try
      set the backgroundColor of card 1 of stack kControls to kCardOwnColour
      tourWait 500
      tourShotStack kControls, "04c-controls-card-color"
      tourGrab "Tall"
      put tourRgbAt(sPixWidth div 2, 6) into tOn
      tourRecord "INFO controls: on a card of" && kCardOwnColour & ", the standard button's face is" && tOn && \
            "(" & tourNearCardColour(tOn) & ")"
      tourGrab "Tabs"
      put tourRgbAt(sPixWidth div 2, sPixHeight - 12) into tOn
      tourRecord "INFO controls: on a card of" && kCardOwnColour & ", the tab panel's inside is" && tOn && \
            "(" & tourNearCardColour(tOn) & ")"
      set the backgroundColor of card 1 of stack kControls to empty
      tourWait 300
   catch tError
      tourCtlCheck false, "the card's own colour:" && tourJoin(tError)
   end try
   
   tourRecord "INFO controls:" && sCtlChecks && "checks," && the number of lines of sCtlFails && "failed"
   delete stack kControls
   if sCtlFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of sCtlFails)
end tour_controls

-- The colour of a point of the pixels tourGrab read (x and y from their
-- top left), as red, green and blue
function tourRgbAt pX, pY
   local tAt
   put max(0, min(pX, sPixWidth - 1)) into pX
   put max(0, min(pY, sPixHeight - 1)) into pY
   put (pY * sPixWidth + pX) * 4 into tAt
   return byteToNum(byte tAt + 2 of sPixData) & comma & byteToNum(byte tAt + 3 of sPixData) & comma & byteToNum(byte tAt + 4 of sPixData)
end tourRgbAt

-- Whether the colour pRGB is the card's own colour of the step controls
-- (within 24 in each of red, green and blue)
function tourNearCardColour pRGB
   local i
   repeat with i = 1 to 3
      if abs(item i of pRGB - item i of kCardOwnColour) > 24 then return "not the card's colour"
   end repeat
   return "the card's colour"
end tourNearCardColour

-- The most a point of the label of the button pName of the controls
-- stack differs from the button's face: the face at pFace points in from
-- its left, half way down, and the label in the button less pFace + 4
-- points either side and 5 above and below (clear of the frame and of the
-- Mac's bezel's edge)
function tourLabelInk pName, pFace
   local tFace
   tourGrab pName
   put tourLum(pFace, sPixHeight div 2) into tFace
   return tourMaxDiff(pFace + 4, 5, sPixWidth - pFace - 4, sPixHeight - 5, tFace)
end tourLabelInk

-- The menuButton is the button whose menu is open, and with no menu open
-- there is none. A button whose menu Escape had closed, or a second click on
-- the button, was it still: a stack menu that two buttons show, as in the
-- Dictionary's entry, was told the wrong one, and neither the button nor its
-- stack could be deleted (engine/src/button.cpp). The clicks and the key are
-- a script's, which the engine takes as it takes a person's. Not on the Mac,
-- which opens the menus of these buttons itself and has no menuButton for them
command tourCheckMenuButton
   local tDefault, tTool, tNumber, tError
   put the defaultStack into tDefault
   put the tool into tTool
   lock messages
   create stack kMenuButtons
   set the rect of stack kMenuButtons to "240,160,520,260"
   set the defaultStack to kMenuButtons
   repeat with tNumber = 1 to 2
      create button ("Menu" && tNumber)
      set the style of it to "menu"
      set the menuMode of it to "pulldown"
      -- (a key that a script types goes to the control with the focus)
      set the traversalOn of it to true
      set the text of it to "One" & return & "Two"
      set the rect of it to tNumber * 130 - 110, 20, tNumber * 130, 45
   end repeat
   unlock messages
   go stack kMenuButtons
   choose browse tool
   tourWait 500
   set the defaultStack to kMenuButtons

   focus on button "Menu 1"
   click at the loc of button "Menu 1"
   tourCtlCheck the menuButton is the name of button "Menu 1", "a button whose menu is open is the menuButton (" & the menuButton & ")"
   type numToChar(27)
   tourCtlCheck the menuButton is empty, "after Escape there is no menuButton (" & the menuButton & ")"
   click at the loc of button "Menu 2"
   tourCtlCheck the menuButton is the name of button "Menu 2", "the next menu's button is the menuButton (" & the menuButton & ")"
   click at the loc of button "Menu 2"
   tourCtlCheck the menuButton is empty, "after a second click on the button there is no menuButton (" & the menuButton & ")"

   choose tTool
   set the defaultStack to tDefault
   -- (the stack of a button that is the menuButton cannot be deleted either)
   try
      delete stack kMenuButtons
   catch tError
      tourCtlCheck false, "a stack whose menus are closed can be deleted (" & tourJoin(tError) & ")"
      close stack kMenuButtons
   end try
   tourRecord "INFO controls: the menuButton was looked at after Escape and after a second click"
end tourCheckMenuButton

-- An empty field that has the keyboard focus takes keys again when it is
-- clicked, after a click in a list that takes no focus (its traversalOn is
-- false). The field keeps the focus and its caret through that click, but it
-- is not the selectedField any more, and up to 0.2.10 a click in it changed
-- that only if it had text: it stayed deaf (engine/src/field.cpp,
-- OXTField::mdown)
command tourCheckEmptyField
   local tDefault, tTool, tText, tLine
   put the defaultStack into tDefault
   put the tool into tTool
   lock messages
   create stack kEmptyField
   set the rect of stack kEmptyField to "240,160,520,300"
   set the defaultStack to kEmptyField
   create field "Name"
   set the rect of field "Name" to "10,10,130,36"
   create field "Rows"
   set the rect of field "Rows" to "150,10,270,120"
   put "One" & return & "Two" & return & "Three" into field "Rows"
   set the lockText of field "Rows" to true
   set the listBehavior of field "Rows" to true
   set the traversalOn of field "Rows" to false
   unlock messages
   go stack kEmptyField
   choose browse tool
   tourWait 500
   set the defaultStack to kEmptyField

   click at the loc of field "Name"
   type "a"
   put field "Name" into tText
   tourCtlCheck tText is "a", "an empty field that is clicked takes a key (" & tText & ")"
   put empty into field "Name"
   put the formattedRect of line 2 of field "Rows" into tLine
   click at item 1 of tLine + 4, (item 2 of tLine + item 4 of tLine) div 2
   tourCtlCheck the hilitedLine of field "Rows" is 2, "a click in a list that takes no focus chooses its line (" & the hilitedLine of field "Rows" & ")"
   tourCtlCheck the focusedObject is the long id of field "Name", "and leaves the field the focus (" & the focusedObject & ")"
   click at the loc of field "Name"
   type "b"
   put field "Name" into tText
   tourCtlCheck tText is "b", "the empty field takes a key when it is clicked after that (" & tText & ")"

   choose tTool
   set the defaultStack to tDefault
   delete stack kEmptyField
   tourRecord "INFO controls: an empty field was clicked before and after a list that takes no focus"
end tourCheckEmptyField

command tourCtlCheck pTrue, pWhat
   add 1 to sCtlChecks
   if pTrue is not true then put pWhat & return after sCtlFails
end tourCtlCheck

-- The stack of the step controls, each control on the card's own colour
-- (no colours of their own, as a user's stack has them)
function tourControlsStack
   local tDefault
   if there is a stack kControls then return the long id of stack kControls
   put the defaultStack into tDefault
   lock screen
   lock messages
   create stack kControls
   set the rect of it to "240,160,700,500"
   set the defaultStack to kControls
   -- where nothing is, for the card's colour
   create graphic "Back"
   set the style of it to "rectangle"
   set the rect of it to "420,300,450,330"
   set the visible of it to false
   create field "Empty"
   set the rect of it to "20,20,200,80"
   create field "EmptyList"
   set the listBehavior of it to true
   set the rect of it to "220,20,400,80"
   create button "Tabs"
   set the style of it to "menu"
   set the menuMode of it to "tabbed"
   set the text of it to "One" & return & "Two" & return & "Three"
   set the rect of it to "20,100,260,190"
   create scrollbar "Track"
   set the rect of it to "280,100,440,116"
   set the endValue of it to 100
   set the thumbSize of it to 100
   create scrollbar "Scroll"
   set the rect of it to "280,130,440,146"
   set the endValue of it to 100
   set the thumbSize of it to 20
   set the thumbPosition of it to 30
   create scrollbar "Slider"
   set the style of it to "scale"
   set the showValue of it to false
   set the rect of it to "20,210,260,240"
   set the endValue of it to 100
   set the thumbPosition of it to 40
   create scrollbar "SliderOff"
   set the style of it to "scale"
   set the showValue of it to false
   set the rect of it to "20,250,260,280"
   set the endValue of it to 100
   set the thumbPosition of it to 70
   set the enabled of it to false
   -- a standard button taller than the Mac's push button
   create button "Tall"
   set the rect of it to "280,210,440,260"
   -- a standard button's label, enabled and disabled
   create button "LabelOn"
   set the label of it to "Group"
   set the rect of it to "280,156,356,182"
   create button "LabelOff"
   set the label of it to "Group"
   set the rect of it to "364,156,440,182"
   set the enabled of it to false
   -- a hilited standard button of the usual height
   create button "Hilited"
   set the label of it to "Script"
   set the rect of it to "280,268,400,290"
   set the hilite of it to true
   -- an option menu and a combo box, which open a menu
   create button "Option"
   set the style of it to "menu"
   set the menuMode of it to "option"
   set the text of it to "One" & return & "Two"
   set the label of it to "One"
   set the rect of it to "20,296,200,320"
   create button "Combo"
   set the style of it to "menu"
   set the menuMode of it to "comboBox"
   set the text of it to "One" & return & "Two"
   set the label of it to empty
   set the rect of it to "220,296,400,320"
   unlock messages
   unlock screen
   set the defaultStack to tDefault
   return the long id of stack kControls
end tourControlsStack

-- The pixels of the screen where the control pName of the controls stack
-- is: sPixWidth by sPixHeight points, sPixData their imageData (four bytes
-- a point: one unused, then red, green and blue)
command tourGrab pName
   local tDefault, tRect, tTopLeft, tImage
   tourUnlockScreen "controls"
   put the defaultStack into tDefault
   set the defaultStack to kControls
   put the rect of control pName of card 1 of stack kControls into tRect
   put globalLoc(item 1 to 2 of tRect) into tTopLeft
   put item 1 of tTopLeft, item 2 of tTopLeft, \
         item 1 of tTopLeft + item 3 of tRect - item 1 of tRect, \
         item 2 of tTopLeft + item 4 of tRect - item 2 of tRect into tRect
   set the defaultStack to "oxt_ui_tour"
   lock messages
   import snapshot from rect tRect
   put the long id of last image of card 1 of stack "oxt_ui_tour" into tImage
   put the width of tImage into sPixWidth
   put the height of tImage into sPixHeight
   put the imageData of tImage into sPixData
   delete tImage
   unlock messages
   set the defaultStack to tDefault
   if sPixWidth < 1 or the number of bytes of sPixData < sPixWidth * sPixHeight * 4 then throw "no pixels for" && pName && "(" & tRect & ")"
end tourGrab

-- The luminance (0 to 255) of the point pX, pY of the pixels tourGrab got
function tourLum pX, pY
   local tAt
   put max(0, min(pX, sPixWidth - 1)) into pX
   put max(0, min(pY, sPixHeight - 1)) into pY
   put (pY * sPixWidth + pX) * 4 into tAt
   return round((byteToNum(byte tAt + 2 of sPixData) + byteToNum(byte tAt + 3 of sPixData) + byteToNum(byte tAt + 4 of sPixData)) / 3)
end tourLum

-- The most any point of the rect pLeft, pTop to pRight, pBottom (right and
-- bottom not included) of the pixels differs from the luminance pRef
function tourMaxDiff pLeft, pTop, pRight, pBottom, pRef
   local tMax, tX, tY
   put 0 into tMax
   repeat with tY = max(0, pTop) to min(pBottom, sPixHeight) - 1
      repeat with tX = max(0, pLeft) to min(pRight, sPixWidth) - 1
         put max(tMax, abs(tourLum(tX, tY) - pRef)) into tMax
      end repeat
   end repeat
   return tMax
end tourMaxDiff

-- How wide the mark in the rect pLeft, pTop to pRight, pBottom of the
-- pixels is, row by row: from its first point to its last, in each row
-- that has some. The mark is what differs from the luminance that most of
-- the rect's points have by more than half of the most that one does
function tourArrowSpans pLeft, pTop, pRight, pBottom
   local tCounts, tLum, tFace, tHalf, tX, tY, tFirst, tLast, tSpans
   repeat with tY = pTop to pBottom - 1
      repeat with tX = pLeft to pRight - 1
         add 1 to tCounts[tourLum(tX, tY)]
      end repeat
   end repeat
   repeat for each key tLum in tCounts
      if tFace is empty or tCounts[tLum] > tCounts[tFace] then put tLum into tFace
   end repeat
   put tourMaxDiff(pLeft, pTop, pRight, pBottom, tFace) / 2 into tHalf
   repeat with tY = pTop to pBottom - 1
      put empty into tFirst
      repeat with tX = pLeft to pRight - 1
         if abs(tourLum(tX, tY) - tFace) > tHalf then
            if tFirst is empty then put tX into tFirst
            put tX into tLast
         end if
      end repeat
      if tFirst is not empty then put tLast - tFirst + 1 & comma after tSpans
   end repeat
   return char 1 to -2 of tSpans
end tourArrowSpans

-- The number of points in the rect pLeft, pTop to pRight, pBottom of the
-- pixels that differ by 16 or more from the luminance pBack and by 6 or
-- more from pInside
function tourFramePoints pLeft, pTop, pRight, pBottom, pBack, pInside
   local tCount, tX, tY, tLum
   put 0 into tCount
   repeat with tY = max(0, pTop) to min(pBottom, sPixHeight) - 1
      repeat with tX = max(0, pLeft) to min(pRight, sPixWidth) - 1
         put tourLum(tX, tY) into tLum
         if abs(tLum - pBack) >= 16 and abs(tLum - pInside) >= 6 then add 1 to tCount
      end repeat
   end repeat
   return tCount
end tourFramePoints

-- The first and last rows of the pixels with a point that differs from
-- the luminance pRef by pBy or more ("first,last"), or empty
function tourRowsDrawn pRef, pBy
   local tFirst, tLast, tX, tY
   repeat with tY = 0 to sPixHeight - 1
      repeat with tX = 0 to sPixWidth - 1
         if abs(tourLum(tX, tY) - pRef) >= pBy then
            if tFirst is empty then put tY into tFirst
            put tY into tLast
            exit repeat
         end if
      end repeat
   end repeat
   if tFirst is empty then return empty
   return tFirst & "," & tLast
end tourRowsDrawn

-- A stack opened with its title bar above the top of the screen (a
-- HyperCard stack at 0,0, or a stack whose own preOpenStack puts it there)
-- is moved down just far enough to be dragged (revIDEKeepTitleBarOnScreen,
-- sent by the front script); one whose title bar shows stays where it is,
-- and a window with no title bar is left alone. None is marked as changed.
on tour_title_bar
   local tArea, tName, tFails, tRect, tFrame, tTitle, tEdited, tWant
   put line 1 of the working screenRects into tArea
   tourTbMake "oxt_tb_above", item 1 of tArea + 40, item 2 of tArea - 200, empty
   tourTbMake "oxt_tb_script", item 1 of tArea + 80, item 2 of tArea + 120, \
         "on preOpenStack" & return & "   set the topLeft of this stack to 0,0" & return & "end preOpenStack"
   tourTbMake "oxt_tb_fine", item 1 of tArea + 120, item 2 of tArea + 140, empty
   tourTbMake "oxt_tb_plain", item 1 of tArea + 160, item 2 of tArea - 100, empty
   lock messages
   set the decorations of stack "oxt_tb_plain" to empty
   unlock messages
   repeat for each item tName in "oxt_tb_above,oxt_tb_script,oxt_tb_fine,oxt_tb_plain"
      put revIDEStackIsEdited(tName) into tEdited[tName]
      go stack tName
   end repeat
   tourWait 1000
   repeat for each item tName in "oxt_tb_above,oxt_tb_script,oxt_tb_fine,oxt_tb_plain"
      put the rect of stack tName into tRect
      put the effective rect of stack tName into tFrame
      put max(32, item 2 of tRect - item 2 of tFrame) into tTitle
      tourRecord "INFO title-bar" && tName & ": rect" && tRect & ", effective rect" && tFrame & ", working screenRect" && tArea
      if revIDEStackIsEdited(tName) is not tEdited[tName] then
         put tName && "was marked as changed" & return after tFails
      end if
      switch tName
         case "oxt_tb_above"
         case "oxt_tb_script"
            if item 2 of tRect - tTitle < item 2 of tArea or item 2 of tRect > item 2 of tArea + tTitle + 40 then
               put tName && "has its title bar off the screen or was moved too far (" & tRect & ")" & return after tFails
            end if
            break
         case "oxt_tb_fine"
            put item 1 of tArea + 120, item 2 of tArea + 140 into tWant
            if item 1 to 2 of tRect is not tWant then
               put tName && "was moved from" && tWant && "to" && item 1 to 2 of tRect & return after tFails
            end if
            break
      end switch
   end repeat
   tourShotScreen "04b-title-bar"
   lock messages
   repeat for each item tName in "oxt_tb_above,oxt_tb_script,oxt_tb_fine,oxt_tb_plain"
      if there is a stack tName then delete stack tName
   end repeat
   unlock messages
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_title_bar

command tourTbMake pName, pLeft, pTop, pScript
   local tDefault
   put the defaultStack into tDefault
   lock messages
   if there is a stack pName then delete stack pName
   create stack pName
   set the rect of stack pName to pLeft, pTop, pLeft + 320, pTop + 200
   set the script of stack pName to pScript
   -- create opens the stack (here with messages locked): closed, it opens
   -- again as a user's does, with preOpenStack
   close stack pName
   set the defaultStack to tDefault
   unlock messages
end tourTbMake

-- A card shows each change a script makes to its border at once. The
-- engine redrew a card for its colours but not for its showBorder,
-- borderWidth or threeD, so a border a script turned on stayed hidden
-- until something else redrew the card, and a 3D border stayed after
-- threeD was turned off (rc.6.4). After each change the screen
-- is read 2 and 10 points in from the left of the card, at its middle:
-- blue (the borderColor) where a flat border is, green (the topColor)
-- where a 3D one is, white (the backColor) where none is. A wrong colour
-- is logged with the colours the card has once it is redrawn, so that
-- each change starts from a card that shows the one before it
on tour_card_border
   local tArea, tName, tCard, tFails
   put "oxt_card_border" into tName
   put line 1 of the working screenRects into tArea
   tourTbMake tName, item 1 of tArea + 360, item 2 of tArea + 160, empty
   put the long id of card 1 of stack tName into tCard
   lock messages
   set the backColor of tCard to "255,255,255"
   set the borderColor of tCard to "0,0,255"
   set the topColor of tCard to "0,255,0"
   set the bottomColor of tCard to "255,0,0"
   set the borderWidth of tCard to 20
   set the threeD of tCard to false
   set the showBorder of tCard to false
   unlock messages
   go stack tName
   tourOnScreen tName
   put tourCbCheck(tName, "opened", "white,white", empty) after tFails
   set the showBorder of tCard to true
   put tourCbCheck(tName, "showBorder true", "blue,blue", empty) after tFails
   set the threeD of tCard to true
   put tourCbCheck(tName, "threeD true", "green,green", empty) after tFails
   set the threeD of tCard to false
   put tourCbCheck(tName, "threeD false", "blue,blue", "04c-card-border") after tFails
   set the borderWidth of tCard to 4
   put tourCbCheck(tName, "borderWidth 4", "blue,white", empty) after tFails
   set the showBorder of tCard to false
   put tourCbCheck(tName, "showBorder false", "white,white", empty) after tFails
   lock messages
   if there is a stack tName then delete stack tName
   unlock messages
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_card_border

-- After a change (pWhat) to the card of the stack pStack: empty if the
-- screen shows pWant 2 and 10 points in from the left of the card, else a
-- line with what it shows, and what it shows once the card is redrawn
-- (which a card's colour setters do). pShot, if not empty, is a snapshot
-- of the window, taken before that redraw
function tourCbCheck pStack, pWhat, pWant, pShot
   local tGot, tCard
   tourWait 600
   if pShot is not empty then tourShotStack pStack, pShot
   put tourCbColours(pStack) into tGot
   tourRecord "INFO card-border" && pWhat & ":" && tGot
   if tourCbNames(tGot) is pWant then return empty
   put the long id of card 1 of stack pStack into tCard
   set the backColor of tCard to the backColor of tCard
   tourWait 600
   return pWhat && "shows" && tGot & ", not" && pWant & "; redrawn," && tourCbColours(pStack) & return
end tourCbCheck

-- The colours of the screen 2 and 10 points in from the left of the card
-- of the stack pStack, at its middle, each as its name and its red, green
-- and blue ("blue 0 0 255,white 255 255 255")
function tourCbColours pStack
   local tColours, tX, tRGB
   repeat for each item tX in "2,10"
      put tourCbPixel(pStack, tX) into tRGB
      put tourCbName(tRGB) && item 1 of tRGB && item 2 of tRGB && item 3 of tRGB & comma after tColours
   end repeat
   return item 1 to -1 of tColours
end tourCbColours

-- The names alone of tourCbColours ("blue,white")
function tourCbNames pColours
   local tColour, tNames
   repeat for each item tColour in pColours
      put word 1 of tColour & comma after tNames
   end repeat
   return item 1 to -1 of tNames
end tourCbNames

-- The red, green and blue of the screen pX points in from the left of the
-- card of the stack pStack, at its middle: the middle point of a snapshot
-- 5 points square, so a point of the screen on a Retina display too
function tourCbPixel pStack, pX
   local tRect
   tourUnlockScreen "card-border"
   put the rect of stack pStack into tRect
   return tourPixelAt(item 1 of tRect + pX, (item 2 of tRect + item 4 of tRect) div 2)
end tourCbPixel

-- The red, green and blue of the screen at the point pX, pY of the
-- screen: the middle point of a snapshot 5 points square, so a point of
-- the screen on a Retina display too
function tourPixelAt pX, pY
   local tData, tW, tH, tAt
   export snapshot from rect (pX - 2, pY - 2, pX + 3, pY + 3) to tData as PNG
   lock messages
   create invisible image "oxt_tour_probe" in card 1 of stack "oxt_ui_tour"
   set the text of image "oxt_tour_probe" of stack "oxt_ui_tour" to tData
   put the width of image "oxt_tour_probe" of stack "oxt_ui_tour" into tW
   put the height of image "oxt_tour_probe" of stack "oxt_ui_tour" into tH
   put the imageData of image "oxt_tour_probe" of stack "oxt_ui_tour" into tData
   delete image "oxt_tour_probe" of stack "oxt_ui_tour"
   unlock messages
   put ((tH div 2) * tW + tW div 2) * 4 into tAt
   return byteToNum(byte tAt + 2 of tData) & comma & byteToNum(byte tAt + 3 of tData) & comma & byteToNum(byte tAt + 4 of tData)
end tourPixelAt

-- The nearest to the colour pRGB of the four the card is given
function tourCbName pRGB
   local tRef, tName, tDist, tBest, tBestName, i
   put "255,255,255" into tRef["white"]
   put "0,0,255" into tRef["blue"]
   put "0,255,0" into tRef["green"]
   put "255,0,0" into tRef["red"]
   repeat for each item tName in "white,blue,green,red"
      put 0 into tDist
      repeat with i = 1 to 3
         add (item i of pRGB - item i of tRef[tName]) ^ 2 to tDist
      end repeat
      if tBest is empty or tDist < tBest then
         put tDist into tBest
         put tName into tBestName
      end if
   end repeat
   return tBestName
end tourCbName

-- A scrolled field shows what it shows drawn whole, and once it is back
-- at the top what it showed before (rc.6.5: on macOS the top of
-- a field kept pieces of the lines scrolled past). Each field scrolls as
-- a mouse wheel scrolls it, 15 percent of its height at a time
-- (OXTField::fscroll), ten times down and then back to the top, waiting
-- between steps as a wheel does: by a script, which sets its vScroll, and
-- the first field also with the system's mouse wheel over it. The screen
-- of the field, but its scrollbar, is compared point for point with what
-- it shows once it is drawn whole (hidden and shown), and back at the top
-- with what it showed before. The fields: 2000 lines with the border a
-- new field has, where a step moves the scrollbar's thumb less than a
-- point, the same with 100 lines, where each step moves it, and 2000
-- lines with no border, which is also scrolled across (its hScroll) and
-- back
on tour_field_scroll
   local tName, tArea, tDefault, tFields, tField, tLeft, tFails, tLines, tText, i
   put "oxt_field_scroll" into tName
   put line 1 of the working screenRects into tArea
   put the defaultStack into tDefault
   lock messages
   if there is a stack tName then delete stack tName
   create stack tName
   set the rect of stack tName to item 1 of tArea + 360, item 2 of tArea + 120, \
         item 1 of tArea + 880, item 2 of tArea + 420
   set the defaultStack to tName
   put 10 into tLeft
   repeat for each item tLines in "2000,100,2000"
      create field
      put it into tField
      set the rect of tField to tLeft, 10, tLeft + 160, 290
      add 170 to tLeft
      set the vScrollbar of tField to true
      set the dontWrap of tField to true
      set the lockText of tField to true
      set the traversalOn of tField to false
      put empty into tText
      repeat with i = 1 to tLines
         put "Line" && i && "of" && tLines && "scrolled down and up" & return after tText
      end repeat
      delete the last char of tText
      set the text of tField to tText
      put tField & return after tFields
   end repeat
   put line 3 of tFields into tField
   set the borderWidth of tField to 0
   -- closed, it opens again as a user's does (tourTbMake)
   close stack tName
   set the defaultStack to tDefault
   unlock messages
   go stack tName
   tourOnScreen tName
   tourMouseAway
   repeat with i = 1 to 3
      put tourFsCheck(tName, line i of tFields, i, i is 1, i is 3) after tFails
   end repeat
   -- OXT-Beyond: the editor combines a hidden default-width border with
   -- both scrollbars. Its bottom strip was absent from the original test.
   set the borderWidth of tField to 2
   set the showBorder of tField to false
   set the hScrollbar of tField to true
   set the scrollbarWidth of tField to 17
   put tourFsCheck(tName, tField, 4, false, true) after tFails
   tourShotStack tName, "04d-field-scroll"
   lock messages
   if there is a stack tName then delete stack tName
   unlock messages
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_field_scroll

-- Empty if the field pField (the pIndex'th) of the stack pStack shows on
-- the screen what it shows drawn whole once it is scrolled down, and what
-- it showed before once it is back at the top, by its vScroll, if pWheel
-- with the system's mouse wheel too, and if pAcross across and back by
-- its hScroll too, else a line for each way it does not
function tourFsCheck pStack, pField, pIndex, pWheel, pAcross
   local tWhat, tStep, tBefore, tFails, tDown, tScrolled
   put the number of lines of the text of pField && "lines, border" && the borderWidth of pField into tWhat
   tourWait 400
   put tourFsScreen(pStack, pField) into tBefore
   -- as much as a notch of a mouse wheel (OXTField::fscroll)
   put (the height of pField - 2 * the borderWidth of pField) * 15 div 100 into tStep
   repeat 10 times
      set the vScroll of pField to the vScroll of pField + tStep
      tourWait 80
   end repeat
   tourWait 400
   put tourFsNote(pStack, tourFsWhole(pStack, pField), tWhat && "down to" && the vScroll of pField && "by its vScroll:", \
         "the field drawn whole", pIndex & "-vscroll-down") after tFails
   repeat 12 times
      set the vScroll of pField to max(0, the vScroll of pField - tStep)
      tourWait 80
   end repeat
   tourWait 400
   put tourFsNote(pStack, tourFsDiff(tBefore, tourFsScreen(pStack, pField)), tWhat && "back at the top by its vScroll:", \
         "before", pIndex & "-vscroll-up") after tFails
   if tFails is not empty then
      -- drawn whole, for what comes next
      get tourFsWhole(pStack, pField)
      put tourFsScreen(pStack, pField) into tBefore
   end if
   if pAcross then
      repeat 5 times
         set the hScroll of pField to the hScroll of pField + 10
         tourWait 80
      end repeat
      tourWait 400
      put tourFsNote(pStack, tourFsWhole(pStack, pField), tWhat && "across to" && the hScroll of pField && "by its hScroll:", \
            "the field drawn whole", pIndex & "-hscroll-across") after tFails
      repeat 7 times
         set the hScroll of pField to max(0, the hScroll of pField - 10)
         tourWait 80
      end repeat
      tourWait 400
      put tourFsNote(pStack, tourFsDiff(tBefore, tourFsScreen(pStack, pField)), tWhat && "back at the left by its hScroll:", \
            "before", pIndex & "-hscroll-back") after tFails
   end if
   if not pWheel then return tFails
   tourMoveMouse tourScreenLoc(pField, pStack)
   tourWait 300
   -- down, or if a notch down scrolls the other way here, up
   put true into tDown
   tourWheel tDown, 10
   tourFsStill pField
   if the vScroll of pField is 0 then
      put false into tDown
      tourWheel tDown, 10
      tourFsStill pField
   end if
   put the vScroll of pField into tScrolled
   if tScrolled is 0 then
      tourRecord "INFO field-scroll" && tWhat && "the system's mouse wheel did not scroll it"
   else
      put tourFsNote(pStack, tourFsWhole(pStack, pField), tWhat && "down to" && tScrolled && "by the system's mouse wheel:", \
            "the field drawn whole", pIndex & "-wheel-down") after tFails
      tourWheel not tDown, 14
      tourFsStill pField
      tourMouseAway
      if the vScroll of pField is not 0 then
         tourRecord "INFO field-scroll" && tWhat && "the system's mouse wheel scrolled it back up to" && \
               the vScroll of pField & ", not to the top"
      else
         put tourFsNote(pStack, tourFsDiff(tBefore, tourFsScreen(pStack, pField)), \
               tWhat && "back at the top by the system's mouse wheel:", "before", pIndex & "-wheel-up") after tFails
      end if
   end if
   tourMouseAway
   return tFails
end tourFsCheck

-- Waits until the vScroll of the field pField has stayed the same for
-- 600 milliseconds, at most 4 seconds: the engine can still be taking
-- the notches of a mouse wheel, and a field that scrolls between the
-- two snapshots of a comparison differs from itself
command tourFsStill pField
   local tLast, tStill
   put the vScroll of pField into tLast
   put 0 into tStill
   repeat 40 times
      tourWait 100
      if the vScroll of pField is not tLast then
         put the vScroll of pField into tLast
         put 0 into tStill
      else
         add 100 to tStill
         if tStill >= 600 then exit repeat
      end if
   end repeat
end tourFsStill

-- Empty if the field pField of the stack pStack shows on the screen what
-- it shows once it is drawn whole, else which rows differ; it is drawn
-- whole then, as when it is hidden and shown again
function tourFsWhole pStack, pField
   local tShown
   put tourFsScreen(pStack, pField) into tShown
   set the visible of pField to false
   set the visible of pField to true
   tourWait 400
   return tourFsDiff(tourFsScreen(pStack, pField), tShown)
end tourFsWhole

-- An INFO line for a comparison of the step (pWhat; pDiff, what
-- tourFsDiff gave; pAgainst, what with), and if pDiff is not empty a
-- snapshot of the stack pStack and a line for the step's failure
function tourFsNote pStack, pDiff, pWhat, pAgainst, pShot
   if pDiff is empty then
      tourRecord "INFO field-scroll" && pWhat && "the same as" && pAgainst
      return empty
   end if
   tourRecord "INFO field-scroll" && pWhat && pDiff && "from" && pAgainst
   tourShotStack pStack, "04d-field-scroll-failed-" & pShot
   return pWhat && pDiff && "from" && pAgainst & return
end tourFsNote

-- The field pField of the stack pStack on the screen, but its vertical
-- scrollbar, as PNG
function tourFsScreen pStack, pField
   local tWin, tRect, tRight, tData
   tourUnlockScreen "field-scroll"
   put the rect of stack pStack into tWin
   put the rect of pField into tRect
   put item 3 of tRect into tRight
   if the vScrollbar of pField then subtract the scrollbarWidth of pField from tRight
   export snapshot from rect (item 1 of tWin + item 1 of tRect, item 2 of tWin + item 2 of tRect, \
         item 1 of tWin + tRight, item 2 of tWin + item 4 of tRect) to tData as PNG
   return tData
end tourFsScreen

-- Empty if the PNGs pBefore and pAfter have the same points, else which
-- of their rows differ, counted from the top of the field
function tourFsDiff pBefore, pAfter
   local tProbe, tWidth, tHeight, tA, tB, tBytes, tRow, tFirst, tLast, tCount, tFrom, tTo
   set the caseSensitive to true
   if pBefore is pAfter then return empty
   put "oxt_tour_probe" into tProbe
   lock messages
   create invisible image tProbe in card 1 of stack "oxt_ui_tour"
   set the text of image tProbe of stack "oxt_ui_tour" to pBefore
   put the width of image tProbe of stack "oxt_ui_tour" into tWidth
   put the height of image tProbe of stack "oxt_ui_tour" into tHeight
   put the imageData of image tProbe of stack "oxt_ui_tour" into tA
   set the text of image tProbe of stack "oxt_ui_tour" to pAfter
   put the imageData of image tProbe of stack "oxt_ui_tour" into tB
   delete image tProbe of stack "oxt_ui_tour"
   unlock messages
   if the number of bytes of tA is not the number of bytes of tB then return "a snapshot of another size"
   put tWidth * 4 into tBytes
   put 0 into tCount
   repeat with tRow = 0 to tHeight - 1
      put tRow * tBytes + 1 into tFrom
      put tFrom + tBytes - 1 into tTo
      if byte tFrom to tTo of tA is not byte tFrom to tTo of tB then
         if tFirst is empty then put tRow into tFirst
         put tRow into tLast
         add 1 to tCount
      end if
   end repeat
   if tCount is 0 then return empty
   return tCount && "of its" && tHeight && "rows of points (rows" && tFirst && "to" && tLast & ") differ"
end tourFsDiff

-- pCount notches of the system's mouse wheel, down (toward the end of a
-- field's text) if pDown, else up, at a user's pace: the command runs
-- beside the engine, which handles each notch as it comes, and the
-- handler waits for them. CGEventPost on macOS (osascript, as tourClick),
-- xdotool on Linux, and mouse_event on Windows (PowerShell, which the
-- engine waits on: there the notches come together once it is back)
command tourWheel pDown, pCount
   local tLog, tCommand, tScript, tHide, tDelta
   put specialFolderPath("temporary") & "/oxt_tour_wheel.log" into tLog
   switch the platform
      case "MacOS"
         if pDown then put -1 into tDelta
         else put 1 into tDelta
         -- CGEventCreateScrollWheelEvent2 where the bridge has it, else
         -- an event made one (type 22, its two line deltas)
         put "ObjC.import(" & quote & "CoreGraphics" & quote & "); " & \
               "function wheel(d) { var e; " & \
               "if (typeof $.CGEventCreateScrollWheelEvent2 === " & quote & "function" & quote & ") " & \
               "e = $.CGEventCreateScrollWheelEvent2(null, 1, 1, d, 0, 0); " & \
               "else { e = $.CGEventCreate(null); $.CGEventSetType(e, 22); " & \
               "$.CGEventSetIntegerValueField(e, 11, d); $.CGEventSetDoubleValueField(e, 93, d); } " & \
               "$.CGEventPost(0, e); } " & \
               "for (var i = 0; i < " & pCount & "; i++) { wheel(" & tDelta & "); delay(0.08); }" into tScript
         put "(osascript -l JavaScript -e '" & tScript & "'; echo oxt-tour-wheel-done) > " & quote & tLog & quote & " 2>&1 &" into tCommand
         break
      case "Win32"
         if pDown then put -120 into tDelta
         else put 120 into tDelta
         put "Add-Type -Namespace OxtTour -Name Wheel -MemberDefinition '" & \
               "[DllImport(" & quote & "user32.dll" & quote & ")] public static extern void mouse_event(int f, int x, int y, int d, int e);'" & return & \
               "for ($i = 0; $i -lt " & pCount & "; $i++) { [OxtTour.Wheel]::mouse_event(2048, 0, 0, " & tDelta & ", 0); Start-Sleep -Milliseconds 80 }" into tScript
         put base64Encode(textEncode(tScript, "UTF-16LE")) into tScript
         replace return with empty in tScript
         put "powershell -NoProfile -NonInteractive -EncodedCommand" && tScript into tCommand
         break
      default
         if pDown then put 5 into tDelta
         else put 4 into tDelta
         put "(xdotool click --repeat" && pCount && "--delay 80" && tDelta & "; echo oxt-tour-wheel-done) > " & quote & tLog & quote & " 2>&1 &" into tCommand
         break
   end switch
   if there is a file tLog then delete file tLog
   if the platform is "Win32" then
      put the hideConsoleWindows into tHide
      set the hideConsoleWindows to true
   end if
   get shell(tCommand)
   if the platform is "Win32" then set the hideConsoleWindows to tHide
   if it is not empty then tourRecord "INFO wheel:" && tourJoin(it)
   if the platform is "Win32" then
      tourWait 900
      exit tourWheel
   end if
   -- the command runs on while the engine takes the notches, so until it
   -- has posted all of them (osascript can take seconds to start on a
   -- busy runner), and then a little longer
   repeat (pCount * 80 + 8000) div 100 times
      if there is a file tLog then
         get url ("file:" & tLog)
         if it contains "oxt-tour-wheel-done" then exit repeat
      end if
      tourWait 100
   end repeat
   tourWait 300
   if there is a file tLog then
      get url ("file:" & tLog)
      if "oxt-tour-wheel-done" is not in it then \
            tourRecord "INFO wheel: the command had not finished after" && (pCount * 80 + 8000) div 1000 && "s"
      replace "oxt-tour-wheel-done" with empty in it
      if word 1 to -1 of it is not empty then tourRecord "INFO wheel:" && tourJoin(word 1 to -1 of it)
   end if
end tourWheel

-- What fills an opaque field that has no colour of its own, with its
-- border and without. With its border it has the appearance's field colour
-- (white, or the dark one's), whatever it is on. Without, it has the
-- colour of the first group, card or stack above it that has one, as in
-- LiveCode Community (the Dictionary's showBorder), and where none has,
-- the one it has with its border. In the Mac's dark appearance that last
-- was a fixed 61,61,61, so turning the border off changed the colour of a
-- field in a stack with no colours, and so did disabling the field
-- (neville, openxtalk.org p=27935). Disabled, a field is checked on the
-- Mac alone: another system's theme may give it a colour of its own
on tour_field_fill
   local tName, tArea, tDefault, tFields, tWhat, tFills, tFails
   put "oxt_field_fill" into tName
   put line 1 of the working screenRects into tArea
   put the defaultStack into tDefault
   lock messages
   if there is a stack tName then delete stack tName
   create stack tName
   set the rect of stack tName to item 1 of tArea + 360, item 2 of tArea + 120, \
         item 1 of tArea + 880, item 2 of tArea + 320
   set the defaultStack to tName
   put tourFfField("With a border", "20,20,170,90", empty) into tFields["border"]
   put tourFfField("Without", "185,20,335,90", empty) into tFields["none"]
   set the showBorder of tFields["none"] to false
   put tourFfField("Disabled", "350,20,500,90", empty) into tFields["disabled"]
   set the disabled of tFields["disabled"] to true
   create group "Filled"
   set the opaque of group "Filled" to true
   set the backgroundColor of group "Filled" to "170,210,170"
   put tourFfField("With a border", "20,115,170,185", "Filled") into tFields["group border"]
   put tourFfField("Without", "185,115,335,185", "Filled") into tFields["group none"]
   set the showBorder of tFields["group none"] to false
   -- closed, it opens again as a user's does (tourTbMake)
   close stack tName
   set the defaultStack to tDefault
   unlock messages
   go stack tName
   tourMouseAway
   tourShotStack tName, "04d-field-fill"
   repeat for each key tWhat in tFields
      -- in from the corner, clear of the words and the border
      put tourFfPixel(tName, item 3 of the rect of tFields[tWhat] - 10, item 4 of the rect of tFields[tWhat] - 10) into tFills[tWhat]
   end repeat
   -- the group itself, between its two fields
   put tourFfPixel(tName, 178, 150) into tFills["group"]
   tourRecord "INFO field-fill with a border" && tFills["border"] & ", without" && tFills["none"] & \
         ", disabled" && tFills["disabled"] & "; in a group filled" && tFills["group"] & \
         ", with a border" && tFills["group border"] & ", without" && tFills["group none"]
   if not tourFfSame(tFills["none"], tFills["border"]) then
      put "in a stack with no colours a field is filled" && tFills["border"] && "with a border and" && \
            tFills["none"] && "without" & return after tFails
   end if
   if the platform is "MacOS" and not tourFfSame(tFills["disabled"], tFills["border"]) then
      put "in a stack with no colours a field is filled" && tFills["border"] && "and" && \
            tFills["disabled"] && "disabled" & return after tFails
   end if
   if not tourFfSame(tFills["group border"], tFills["border"]) then
      put "a field with a border is filled" && tFills["border"] && "on the card and" && \
            tFills["group border"] && "in a group with a colour" & return after tFails
   end if
   if not tourFfSame(tFills["group none"], tFills["group"]) then
      put "a field without a border is filled" && tFills["group none"] && "in a group filled" && \
            tFills["group"] & return after tFails
   end if
   if tourFfSame(tFills["group"], tFills["border"]) then
      put "the group is filled" && tFills["group"] & ", as the fields are" & return after tFails
   end if
   lock messages
   if there is a stack tName then delete stack tName
   unlock messages
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_field_fill

-- A new field of the defaultStack at pRect with the words pText, in the
-- group pGroup if not empty: its long id
function tourFfField pText, pRect, pGroup
   local tField
   if pGroup is empty then create field
   else create field in group pGroup
   put it into tField
   set the rect of tField to pRect
   set the text of tField to pText
   return tField
end tourFfField

-- The screen's colour at the point pX, pY of the card of the stack pStack
function tourFfPixel pStack, pX, pY
   tourUnlockScreen "field-fill"
   return tourPixelAt(item 1 of the rect of stack pStack + pX, item 2 of the rect of stack pStack + pY)
end tourFfPixel

-- Whether two colours of the screen are the same, but for its colour
-- profile: their red, green and blue each within 8
function tourFfSame pOne, pOther
   local i
   if the number of items of pOne is not 3 or the number of items of pOther is not 3 then return false
   repeat with i = 1 to 3
      if abs(item i of pOne - item i of pOther) > 8 then return false
   end repeat
   return true
end tourFfSame

-- A window with no colours of its own is drawn in those of the stack that
-- owns it, as in LiveCode Community: a substack in its main stack's, any
-- other main stack in the first one's, which in a standalone is the
-- program's own, so an answer dialog has the program's colours. On a Mac
-- only the words of fields and their selected lines did, since OpenXTalk
-- Lite's dark mode: in a program with white words on blue, the message of
-- an answer dialog was white on white. Here a substack is opened beside
-- its main stack, with the same controls, and both must show the same
-- colours; then Home, the IDE's first stack, has white on blue while an
-- answer dialog is open, which must be blue, with a message that can be
-- seen. (The engine's tests compare whole windows, one colour at a time:
-- tests/lcs/core/interface/inherited-stack-colours)
--
-- On a Mac those colours meet its own: the faces of its buttons and menus,
-- and, in a program that sets only a fill or only a words' colour, the
-- other of the two, the appearance's. Words that could not be read there
-- are black or white (engine/src/object.cpp, getreadablewords), so that no
-- window lost the words it had: for a program of each kind, those of the
-- dialog and its buttons, and of a window with each face that a Mac draws,
-- must be seen. So must the names on those faces in a main stack with a
-- colour of its own: up to 0.2.10 they were white in the dark appearance on
-- a light one, and a disabled button's could not be told from its face in
-- the light one on a dark one (getlegacywords)
--
-- One window of the IDE is such a substack, the one that shows a resource
-- of the Resource Center being downloaded, and the Resource Center is
-- white in the dark too. On a Mac the window was in the appearance's
-- colour all the same, and it stays so (its preOpenStack,
-- tools/oxt/ide-stack-patches/resource-center-download-window-mac.txt);
-- elsewhere it has always been white
constant kWcProgram = "30,50,110"
constant kWcLight = "235,222,190"
constant kWcDark = "14,17,32"
constant kWcWordsInk = 96
-- (a disabled button's are grey)
constant kWcOffInk = 40
local sWcDialog

on tour_window_colours
   local tMain, tSub, tArea, tDefault, tWhere, tWhat, tPlace, tOne, tOther, tFails
   put "oxt_window_colours" into tMain
   put "oxt_window_colours_substack" into tSub
   put line 1 of the working screenRects into tArea
   put the defaultStack into tDefault
   lock messages
   if there is a stack tMain then delete stack tMain
   tourWcMake tMain, "A main stack", item 1 of tArea + 360, item 2 of tArea + 120
   set the foregroundColor of stack tMain to "20,60,160"
   set the backgroundColor of stack tMain to "170,210,170"
   set the hiliteColor of stack tMain to "240,120,40"
   set the borderColor of stack tMain to "160,0,160"
   tourWcMake tSub, "Its substack", item 1 of tArea + 630, item 2 of tArea + 120
   set the mainStack of stack tSub to tMain
   set the defaultStack to tDefault
   unlock messages
   go stack tMain
   go stack tSub
   -- (a list loses its selected line as its stack closes)
   set the hilitedLine of field "list" of card 1 of stack tMain to 2
   set the hilitedLine of field "list" of card 1 of stack tSub to 2
   tourMouseAway
   tourInFront tMain
   tourInFront tSub
   -- (no caret in the field of the window in front: it is further from the
   -- fill than the words are, so while it showed it was taken for them)
   focus on nothing
   tourShotRect item 1 to 2 of the effective rect of stack tMain & "," & item 3 to 4 of the effective rect of stack tSub, \
         "04d-window-colours"
   -- points of the card, clear of any words (and of the edges, where the
   -- shadow of the window beside this one falls)
   put "85,75" into tWhere["the window"]
   put "45,55" into tWhere["a field without a border"]
   put "125,55" into tWhere["a graphic"]
   put "172,55" into tWhere["a border"]
   put "134,125" into tWhere["a button"]
   put the formattedRect of line 2 of field "list" of card 1 of stack tMain into tPlace
   put "112," & (item 2 of tPlace + item 4 of tPlace) div 2 into tWhere["a selected line"]
   -- and the rects of words
   put "10,10,240,34" into tWhere["a field's words"]
   put "130,80,240,104" into tWhere["a button's words"]
   repeat for each key tWhat in tWhere
      if the number of items of tWhere[tWhat] is 2 then
         put tourFfPixel(tMain, item 1 of tWhere[tWhat], item 2 of tWhere[tWhat]) into tOne
         put tourFfPixel(tSub, item 1 of tWhere[tWhat], item 2 of tWhere[tWhat]) into tOther
      else
         put tourWcInk(tMain, tWhere[tWhat]) into tOne
         put tourWcInk(tSub, tWhere[tWhat]) into tOther
      end if
      tourRecord "INFO window-colours" && tWhat & ":" && tOne && "in the main stack," && tOther && "in its substack"
      if not tourFfSame(tOne, tOther) then
         put tWhat && "is" && tOne && "in a main stack with colours and" && tOther && \
               "in its substack with none" & return after tFails
      end if
      if tWhat is "the window" and not tourFfSame(tOne, "170,210,170") then
         put "the main stack is" && tOne & ", not its backgroundColor" & return after tFails
      end if
   end repeat
   lock messages
   if there is a stack tMain then delete stack tMain
   unlock messages

   tourWcDownload
   if the result is not empty then put the result & return after tFails

   tourWcProgram "answer", "255,255,255", kWcProgram
   if the result is not empty then put the result & return after tFails
   if the platform is "MacOS" then
      tourWcProgram "answer-dark-fill", empty, kWcDark
      if the result is not empty then put the result & return after tFails
      tourWcProgram "answer-light-fill", empty, kWcLight
      if the result is not empty then put the result & return after tFails
      -- words that can't be read on the appearance's own window
      put "255,255,255" into tOne
      if the systemAppearance is "dark" then put "0,0,0" into tOne
      tourWcProgram "answer-words", tOne, empty
      if the result is not empty then put the result & return after tFails
      -- and a main stack with a light or a dark colour of its own
      tourWcFaces "own-light", "a stack filled" && kWcLight, kWcLight
      if the result is not empty then put the result & return after tFails
      tourWcFaces "own-dark", "a stack filled" && kWcDark, kWcDark
      if the result is not empty then put the result & return after tFails
   end if
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_window_colours

-- An answer dialog, and on a Mac a window with each face that it draws,
-- while Home has words in pFore on pBack (empty: no colour), their pictures
-- named by pShot: returns what is wrong with them
command tourWcProgram pShot, pFore, pBack
   local tFore, tBack, tProgram, tError, tWrong
   tourStartWatchdog
   put "a program" into tProgram
   if pBack is not empty then put " filled" && pBack after tProgram
   if pFore is not empty then put " with words in" && pFore after tProgram
   put the foregroundColor of stack "Home" into tFore
   put the backgroundColor of stack "Home" into tBack
   put empty into sWcDialog
   put pShot into sWcDialog["shot"]
   try
      set the foregroundColor of stack "Home" to pFore
      set the backgroundColor of stack "Home" to pBack
      if the platform is "MacOS" then
         tourWcFaces pShot, tProgram
         put the result into tWrong
      end if
      send "tourWcDialog" to me in 1500 milliseconds
      answer "The changes could not be saved. Try again?" with "Cancel" or "Try Again"
   catch tError
   end try
   set the foregroundColor of stack "Home" to tFore
   set the backgroundColor of stack "Home" to tBack
   if tError is not empty then throw tError
   tourRecord "INFO window-colours an answer dialog in" && tProgram & ": filled" && sWcDialog["fill"] & \
         ", its message" && sWcDialog["words"] & ", its Cancel" && sWcDialog["cancel"]
   if tWrong is not empty then put return after tWrong
   if pBack is not empty and not tourFfSame(sWcDialog["fill"], pBack) then
      put "an answer dialog is filled" && sWcDialog["fill"] && "in" && tProgram & return after tWrong
   end if
   if sWcDialog["ink"] is empty or sWcDialog["ink"] < kWcWordsInk then
      put "the message of an answer dialog can't be seen in" && tProgram & ": it is" && sWcDialog["words"] && "on" && \
            sWcDialog["fill"] & return after tWrong
   end if
   if the platform is "MacOS" and (sWcDialog["cancel ink"] is empty or sWcDialog["cancel ink"] < kWcWordsInk) then
      put "the Cancel of an answer dialog can't be seen in" && tProgram & ": it is" && sWcDialog["cancel"] & \
            return after tWrong
   end if
   return line 1 to -1 of tWrong
end tourWcProgram

-- A window with each button and menu whose face a Mac draws
-- (engine/src/buttondraw.cpp, getmacface), a combo box, whose field is the
-- appearance's, a check box and a pulldown with no border, whose words are
-- on the window, a list with a selected line, a disabled button, and a
-- button and a label in a frame, on a light panel and on a dark one
-- (getbehindcolor). It is filled with pOwnBack, or has no colours of its
-- own in the program that Home is made to be: returns those whose words
-- can't be seen
command tourWcFaces pShot, pProgram, pOwnBack
   local tName, tArea, tDefault, tTop, tWhats, tWhat, tRect, tWords, tInk, tWrong
   put "oxt_window_colours" into tName
   put line 1 of the working screenRects into tArea
   put the defaultStack into tDefault
   lock messages
   if there is a stack tName then delete stack tName
   create stack tName
   set the title of stack tName to "Another main stack"
   if pOwnBack is not empty then set the backgroundColor of stack tName to pOwnBack
   set the rect of stack tName to item 1 of tArea + 360, item 2 of tArea + 120, item 1 of tArea + 640, item 2 of tArea + 468
   set the defaultStack to tName
   create button "Push"
   set the rect of button "Push" to 10, 10, 130, 33
   create button "Bevel"
   set the style of button "Bevel" to "rectangle"
   set the rect of button "Bevel" to 150, 10, 270, 36
   create button "Option"
   set the style of button "Option" to "menu"
   set the menuMode of button "Option" to "option"
   set the text of button "Option" to "Option" & return & "Other"
   set the rect of button "Option" to 10, 46, 130, 70
   create button "Pulldown"
   set the style of button "Pulldown" to "menu"
   set the menuMode of button "Pulldown" to "pulldown"
   set the showBorder of button "Pulldown" to true
   set the text of button "Pulldown" to "One" & return & "Two"
   set the rect of button "Pulldown" to 150, 46, 270, 70
   create button "Combo"
   set the style of button "Combo" to "menu"
   set the menuMode of button "Combo" to "comboBox"
   set the text of button "Combo" to "Combo box" & return & "Other"
   set the label of button "Combo" to "Combo box"
   set the rect of button "Combo" to 10, 82, 130, 106
   create button "Check"
   set the style of button "Check" to "checkBox"
   set the rect of button "Check" to 150, 82, 270, 106
   create button "Tabs"
   set the style of button "Tabs" to "menu"
   set the menuMode of button "Tabs" to "tabbed"
   set the showName of button "Tabs" to false
   set the text of button "Tabs" to "One" & return & "Not selected"
   set the menuHistory of button "Tabs" to 1
   set the rect of button "Tabs" to 10, 120, 270, 180
   -- (on the pane of the tabs, which what is behind them shows through)
   create button "No border"
   set the style of button "No border" to "menu"
   set the menuMode of button "No border" to "pulldown"
   set the showBorder of button "No border" to false
   set the text of button "No border" to "One" & return & "Two"
   set the rect of button "No border" to 20, 148, 140, 172
   create field "List"
   set the rect of field "List" to 10, 190, 130, 230
   set the listBehavior of field "List" to true
   set the text of field "List" to "Selected" & return & "Other"
   create button "Off"
   set the disabled of button "Off" to true
   set the rect of button "Off" to 150, 200, 270, 223
   put 236 into tTop
   repeat for each item tWhat in "Frame,Light,Dark"
      create graphic tWhat
      set the style of graphic tWhat to "rectangle"
      set the filled of graphic tWhat to tWhat is not "Frame"
      set the rect of graphic tWhat to 10, tTop, 270, tTop + 34
      create button tWhat && "push"
      set the rect of button (tWhat && "push") to 20, tTop + 5, 130, tTop + 28
      create button tWhat && "label"
      set the style of button (tWhat && "label") to "transparent"
      set the rect of button (tWhat && "label") to 150, tTop + 5, 260, tTop + 28
      add 38 to tTop
   end repeat
   set the backgroundColor of graphic "Light" to "240,240,220"
   set the backgroundColor of graphic "Dark" to "40,30,60"
   close stack tName
   set the defaultStack to tDefault
   unlock messages
   go stack tName
   -- (it loses its selected line as its stack closes)
   set the hilitedLine of field "List" of card 1 of stack tName to 1
   tourMouseAway
   tourInFront tName
   tourShotStack tName, "04d-window-colours-" & pShot & "-buttons"
   put "Push,Bevel,Option,Pulldown,Combo,Tabs,List,Off,Frame push,Light push,Dark push" into tWhats
   -- and the words that are on the window or on a panel. (In a stack with a
   -- colour of its own these are as everywhere: black in the light on a dark
   -- one, and on a panel what they are on the stack. Where the program sets
   -- no colour for words, a label's are black in the light on a dark panel)
   if pOwnBack is empty then
      put ",Check,No border,Frame label,Light label" after tWhats
      if the foregroundColor of stack "Home" is not empty or the systemAppearance is "dark" then
         put ",Dark label" after tWhats
      end if
   else if pOwnBack is kWcLight or the systemAppearance is "dark" then
      put ",Check,No border,Frame label" after tWhats
   end if
   repeat for each item tWhat in tWhats
      -- the middle of its face, clear of its edges, of a menu's arrows and
      -- of the box to check; of the tabs, the second one's name; of the
      -- list, its selected line
      put the rect of control tWhat of card 1 of stack tName into tRect
      if tWhat is "Tabs" then
         put item 1 of tRect + 60, item 2 of tRect + 5, item 1 of tRect + 120, item 2 of tRect + 17 into tRect
      else if tWhat is "List" then
         put the formattedRect of line 1 of field "List" of card 1 of stack tName into tRect
      else if tWhat is "Check" then
         put item 1 of tRect + 24, item 2 of tRect + 6, item 3 of tRect - 6, item 4 of tRect - 6 into tRect
      else
         put item 1 of tRect + 12, item 2 of tRect + 6, item 3 of tRect - 30, item 4 of tRect - 7 into tRect
      end if
      put tourWcInk(tName, tRect) into tWords
      put tourMaxDiff(0, 0, sPixWidth, sPixHeight, tourMostLum()) into tInk
      tourRecord "INFO window-colours" && tWhat && "in" && pProgram & ": words" && tWords & "," && tInk && "from its face"
      if tInk < kWcWordsInk and (tWhat is not "Off" or tInk < kWcOffInk) then
         put "the words of the" && tWhat && "can't be seen in" && pProgram & ": they are" && tWords & return after tWrong
      end if
   end repeat
   lock messages
   if there is a stack tName then delete stack tName
   unlock messages
   return line 1 to -1 of tWrong
end tourWcFaces

-- The stack pStack, 250 by 150 at pLeft, pTop, whose controls show each
-- colour a window gives them. It is left closed, so that it opens as a
-- user's does (tourTbMake), and it is the defaultStack
command tourWcMake pStack, pTitle, pLeft, pTop
   create stack pStack
   set the title of stack pStack to pTitle
   set the rect of stack pStack to pLeft, pTop, pLeft + 250, pTop + 150
   set the defaultStack to pStack
   create field "words"
   set the rect of field "words" to 10, 10, 240, 34
   set the opaque of field "words" to false
   set the showBorder of field "words" to false
   set the text of field "words" to "Words with no color of their own"
   create field "plain"
   set the rect of field "plain" to 10, 40, 80, 70
   set the showBorder of field "plain" to false
   create graphic "shape"
   set the style of graphic "shape" to "rectangle"
   set the filled of graphic "shape" to true
   set the rect of graphic "shape" to 90, 40, 160, 70
   create button "border"
   set the style of button "border" to "rectangle"
   set the showName of button "border" to false
   set the threeD of button "border" to false
   set the borderWidth of button "border" to 4
   set the rect of button "border" to 170, 40, 240, 70
   create field "list"
   set the rect of field "list" to 10, 80, 120, 140
   set the listBehavior of field "list" to true
   set the text of field "list" to "One" & return & "Two" & return & "Three"
   create button "words"
   set the style of button "words" to "transparent"
   set the label of button "words" to "A button's words"
   set the rect of button "words" to 130, 80, 240, 104
   create button "opaque"
   set the style of button "opaque" to "opaque"
   set the label of button "opaque" to "A button"
   set the rect of button "opaque" to 130, 110, 240, 140
   close stack pStack
end tourWcMake

-- The window that shows a resource of the Resource Center being downloaded,
-- beside a stack with no colours at all: returns what is wrong with its
-- colours
command tourWcDownload
   local tPlain, tDownload, tFile, tLoaded, tArea, tDefault, tFill, tLike, tWords, tInk, tWrong
   put "oxt_window_colours" into tPlain
   put "revRCDownloadProgress" into tDownload
   put revEnvironmentToolsetPath() & "/palettes/revresourcecenter.rev" into tFile
   put line 1 of the working screenRects into tArea
   put the defaultStack into tDefault
   put "revResourceCenter" is among the lines of the mainStacks into tLoaded
   lock messages
   tourWcMake tPlain, "No colors", item 1 of tArea + 360, item 2 of tArea + 120
   set the defaultStack to tDefault
   unlock messages
   go stack tPlain
   go stack tDownload of stack tFile
   set the topLeft of stack tDownload to item 1 of tArea + 630, item 2 of tArea + 120
   set the defaultStack to tDefault
   tourMouseAway
   tourShotStack tDownload, "04d-window-colours-download"
   -- under its words, left of its button
   put tourFfPixel(tDownload, 100, 68) into tFill
   put tourFfPixel(tPlain, 85, 75) into tLike
   put tourWcInk(tDownload, the rect of field "Status" of card 1 of stack tDownload) into tWords
   put tourMaxDiff(0, 0, sPixWidth, sPixHeight, tourMostLum()) into tInk
   tourRecord "INFO window-colours the window of a download is filled" && tFill & ", its words" && tWords & \
         "; a stack with no colours is filled" && tLike
   if the platform is not "MacOS" then put "255,255,255" into tLike
   if not tourFfSame(tFill, tLike) then
      put "the window of a download is filled" && tFill & ", not" && tLike & return after tWrong
   end if
   -- (on Linux a dark GTK theme's words are white on the Resource Center's
   -- white too, in this window and in its own)
   if the platform is "MacOS" and tInk < kWcWordsInk then
      put "the words of the window of a download can't be seen: they are" && tWords && "on" && tFill & return after tWrong
   end if
   lock messages
   close stack tDownload
   if not tLoaded then delete stack "revResourceCenter"
   delete stack tPlain
   unlock messages
   return line 1 to -1 of tWrong
end tourWcDownload

-- The colour of the words in the rect pRect of the card of the stack
-- pStack: the point there whose luminance is the furthest from the one
-- most of them have
function tourWcInk pStack, pRect
   local tFill, tX, tY, tBy, tMost, tInk
   tourGrabRect pStack, pRect, "window-colours"
   put tourMostLum() into tFill
   put -1 into tMost
   repeat with tY = 0 to sPixHeight - 1
      repeat with tX = 0 to sPixWidth - 1
         put abs(tourLum(tX, tY) - tFill) into tBy
         if tBy > tMost then
            put tBy into tMost
            put tourRgbAt(tX, tY) into tInk
         end if
      end repeat
   end repeat
   return tInk
end tourWcInk

-- (sent) What the answer dialog open now is filled with, what its message
-- and its Cancel button are drawn in, and how far each is from what is
-- under it; then it is closed
on tourWcDialog
   local tDialog, tRect, tError
   put "Answer Dialog" into tDialog
   try
      tourShotStack tDialog, "04d-window-colours-" & sWcDialog["shot"]
      put tourFfPixel(tDialog, 6, 6) into sWcDialog["fill"]
      -- (its message is the field with this id)
      put tourWcInk(tDialog, the rect of field id 1006 of card 1 of stack tDialog) into sWcDialog["words"]
      put tourMaxDiff(0, 0, sPixWidth, sPixHeight, tourMostLum()) into sWcDialog["ink"]
      -- the middle of the button, clear of its edges
      put the rect of button "Cancel" of card 1 of stack tDialog into tRect
      put item 1 of tRect + 12, item 2 of tRect + 6, item 3 of tRect - 12, item 4 of tRect - 7 into tRect
      put tourWcInk(tDialog, tRect) into sWcDialog["cancel"]
      put tourMaxDiff(0, 0, sPixWidth, sPixHeight, tourMostLum()) into sWcDialog["cancel ink"]
   catch tError
      tourRecord "INFO window-colours the dialog FAILED" && tourJoin(tError)
   end try
   tourCloseDialogs
end tourWcDialog

-- A 4 by 2 animated GIF of two frames (red and blue, then green and
-- yellow), and a still GIF of the first
constant kFramesAnimated = "R0lGODlhBAACAIEAAP8AAAAA/wAAAAAAACH/C05FVFNDQVBFMi4wAwEAAAAh+QQEFAAAACwAAAAABAACAAAICQABAAgQQCDBgAAh+QQFFAACACwAAAAABAACAIEAoAD/yAAAAAAAAAAICQABAAgQQCDBgAA7"
constant kFramesStill = "R0lGODdhBAACAIEAAP8AAAAA/wAAAAAAACwAAAAABAACAAAICQABAAgQQCDBgAA7"
local sFramesAsked, sFramesShot

-- An animated GIF stored in its stack keeps only the frame it shows once
-- it is flipped or rotated (rc.6.5, p=25392), so the Object
-- menu's Flip Image and Rotate Image ask first (OpenXTalkPaul, p=25417):
-- Cancel leaves the image as it was, and Flip flips it, its one frame
-- left. A still image, and an animated GIF from a file, which flip draws
-- flipped from its file, are flipped with no question
on tour_image_frames
   local tName, tArea, tDefault, tFile, tAnimated, tStill, tReferenced, tFails, tError
   put "oxt_image_frames" into tName
   put line 1 of the working screenRects into tArea
   put the defaultStack into tDefault
   put specialFolderPath("temporary") & "/oxt_tour_frames.gif" into tFile
   put base64Decode(kFramesAnimated) into URL ("binfile:" & tFile)
   lock messages
   if there is a stack tName then delete stack tName
   create stack tName
   set the rect of stack tName to item 1 of tArea + 360, item 2 of tArea + 120, \
         item 1 of tArea + 680, item 2 of tArea + 320
   set the defaultStack to tName
   create image "animated"
   put it into tAnimated
   set the text of tAnimated to base64Decode(kFramesAnimated)
   set the topLeft of tAnimated to 40, 40
   create image "still"
   put it into tStill
   set the text of tStill to base64Decode(kFramesStill)
   set the topLeft of tStill to 140, 40
   create image "referenced"
   put it into tReferenced
   set the filename of tReferenced to tFile
   set the topLeft of tReferenced to 240, 40
   -- closed, it opens again as a user's does (tourTbMake)
   close stack tName
   set the defaultStack to tDefault
   unlock messages
   go stack tName
   tourOnScreen tName
   tourMouseAway
   put empty into sFramesShot
   try
      if the frameCount of tAnimated is not 2 or the frameCount of tReferenced is not 2 then
         put "the animated GIF has" && the frameCount of tAnimated && "frames, and from its file" && \
               the frameCount of tReferenced & return into tFails
      else
         put tourFramesChecks(tAnimated, tStill, tReferenced) into tFails
      end if
      tourShotStack tName, "04e-image-frames"
   catch tError
      put tourJoin(tError) & return after tFails
   end try
   revIDEDeselectAll
   lock messages
   if there is a stack tName then delete stack tName
   unlock messages
   if there is a file tFile then delete file tFile
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_image_frames

-- A line for each way the Object menu's Flip Image and Rotate Image of
-- the images of tour_image_frames do not do as it says: the animated
-- image pAnimated (two frames), the still image pStill and the animated
-- GIF from a file pReferenced
function tourFramesChecks pAnimated, pStill, pReferenced
   local tText, tData, tAsked, tPick, tFails
   -- the animated image: asked, and Cancel leaves it as it was
   put the text of pAnimated into tText
   repeat for each item tPick in "Flip Image|Horizontal,Rotate Image|90"
      put tourFramesPick(pAnimated, tPick, "Cancel") into tAsked
      if tAsked is empty then
         put tPick && "asked nothing about the animated image" & return after tFails
      else if "image" && quote & "animated" & quote & ": 2 frames" is not in tAsked then
         put tPick && "asked about the animated image without naming it and its frames:" && tourJoin(tAsked) & return after tFails
      end if
      if the text of pAnimated is not tText or the frameCount of pAnimated is not 2 then
         put tPick && "then Cancel changed the animated image: it has" && the frameCount of pAnimated && "frames" & return after tFails
      end if
   end repeat
   -- and Flip flips it
   put tourFramesPick(pAnimated, "Flip Image|Horizontal", "Flip") into tAsked
   if tAsked is empty then put "Flip Image asked nothing about the animated image the second time" & return after tFails
   if the frameCount of pAnimated is not 0 then
      put "Flip Image then Flip did not flip the animated image: it has" && the frameCount of pAnimated && "frames" & return after tFails
   end if
   -- the still image: flipped, no question
   put the imageData of pStill into tData
   put tourFramesPick(pStill, "Flip Image|Horizontal", "Cancel") into tAsked
   if tAsked is not empty then put "Flip Image asked about the still image:" && tourJoin(tAsked) & return after tFails
   if the imageData of pStill is tData then put "Flip Image did not flip the still image" & return after tFails
   -- the animated GIF from its file: no question, its frames kept
   put tourFramesPick(pReferenced, "Flip Image|Horizontal", "Cancel") into tAsked
   if tAsked is not empty then put "Flip Image asked about the animated GIF from a file:" && tourJoin(tAsked) & return after tFails
   if the frameCount of pReferenced is not 2 then
      put "Flip Image changed the animated GIF from a file: it has" && the frameCount of pReferenced && "frames" & return after tFails
   end if
   return tFails
end tourFramesChecks

-- The question the Object menu's pPick (as "Flip Image|Horizontal") asks
-- with the object pObject selected, answered with its button pButton:
-- empty when it asks nothing
function tourFramesPick pObject, pPick, pButton
   local tMessage
   put empty into sFramesAsked
   revIDESelectObjects pObject
   send "tourFramesAnswer" && quote & pButton & quote to me in 1500 milliseconds
   put the result into tMessage
   dispatch "revMenubarObjectMenuPick" to stack "revMenuBar" with pPick
   cancel tMessage
   revIDEDeselectAll
   tourUnlockScreen "image-frames"
   tourRecord "INFO image-frames" && pPick && "of" && the short name of pObject & ":" && \
         tourJoin(line 1 to -1 of sFramesAsked)
   return sFramesAsked
end tourFramesPick

-- (sent) The text of the Answer Dialog open now, and a snapshot of it the
-- first time, then its button pButton pressed, as a click on it does
on tourFramesAnswer pButton
   local tDialog, i, tError
   put "Answer Dialog" into tDialog
   if there is not a stack tDialog or the mode of stack tDialog is 0 then exit tourFramesAnswer
   put "asked" into sFramesAsked
   repeat with i = 1 to the number of fields of card 1 of stack tDialog
      put return & the text of field i of card 1 of stack tDialog after sFramesAsked
   end repeat
   if sFramesShot is empty then
      put "shot" into sFramesShot
      try
         tourShotStack tDialog, "04e-image-frames-question"
      catch tError
         tourRecord "INFO image-frames the question's snapshot FAILED" && tourJoin(tError)
      end try
   end if
   if there is a button pButton of stack tDialog then
      send "mouseUp" to button pButton of stack tDialog
   else
      put return & "with no button" && pButton after sFramesAsked
      tourCloseDialogs
   end if
end tourFramesAnswer

-- A widget whose colours nobody set by hand follows light and dark (seth's
-- choice 2A of 2026-10-31; bwmilby, openxtalk.org p=25665, p=25680). The
-- IDE gives a new segmented control its light defaults as colours of its
-- own (244,244,244 behind its labels): in the dark appearance, on a dark
-- card, it now draws them in the dark (64,64,64), while its properties
-- read what they did; one whose colour was set by hand draws that colour
-- in both. The screen is read in the first segment, left of its label.
-- The Mac's switch between the two while the IDE runs is checked as well
-- (system-switch)
local sSegmentsDark

on tour_widget_appearance
   local tArea, tName, tDefault, tMade, tHand, tFails, tError
   put "oxt_widget_appearance" into tName
   put line 1 of the working screenRects into tArea
   tourTbMake tName, item 1 of tArea + 360, item 2 of tArea + 160, empty
   go stack tName
   tourOnScreen tName
   put the defaultStack into tDefault
   try
      put tourSegmentsMake(tName, "Made", "10,10,310,50") into tMade
      put tourSegmentsMake(tName, "Hand", "10,70,310,110") into tHand
      set the backgroundColor of tHand to "200,120,40"
      tourWait 500
      put tourSegmentsCheck(tName, tMade, "244,244,244", "64,64,64", "the segmented control the IDE made") after tFails
      put tourSegmentsCheck(tName, tHand, "200,120,40", "200,120,40", "a segmented control with its backgroundColor set") after tFails
      put tourSegmentsProperties(tMade, "the segmented control the IDE made") after tFails
      -- on the Mac in the dark tour the card is dark (system-switch checks
      -- it), so a pass there is a pass of the dark appearance's colours
      if the platform is "MacOS" and $OXT_TOUR_APPEARANCE is "dark" and not sSegmentsDark then
         put "in the dark tour the segmented control was checked against the light colours" && \
               "(the systemAppearance" && the systemAppearance & ")" & return after tFails
      end if
      tourShotStack tName, "04f-widget-appearance"
   catch tError
      put tourJoin(tError) & return after tFails
   end try
   set the defaultStack to tDefault
   lock messages
   if there is a stack tName then delete stack tName
   unlock messages
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_widget_appearance

-- The icon picker (the Inspector's SVG icon chooser) draws its icons in
-- colours of its source's, with no colour properties of its own: black on
-- a dark Inspector in the dark appearance (bwmilby, openxtalk.org
-- p=26194). Now, in the dark appearance on a dark card, its icons are a
-- light grey (OXTWidgetGetMyAppearanceIsDark, as the other widgets decide
-- it), and in the light appearance black, as before. The screen over the
-- widget is read: some of it black in the light, some of it the light grey
-- in the dark (on main, black icons: none of it)
on tour_icon_picker
   local tArea, tName, tDefault, tPicker, tStack, tShown, tCard, tDark, tFails, tError
   put "oxt_icon_picker" into tName
   put line 1 of the working screenRects into tArea
   tourTbMake tName, item 1 of tArea + 360, item 2 of tArea + 160, empty
   go stack tName
   tourOnScreen tName
   put the defaultStack into tDefault
   try
      create widget "Picker" as "com.livecode.widget.iconpicker" in card 1 of stack tName
      put the long id of widget "Picker" of card 1 of stack tName into tPicker
      if word 1 of tPicker is not "widget" then throw "no icon picker could be made"
      set the rect of tPicker to "10,10,330,250"
      set the showFrameBorder of tPicker to false
      set the showSelectedElement of tPicker to false
      set the showNames of tPicker to false
      set the iconSize of tPicker to 40
      tourUnlockScreen "icon-picker"
      tourWait 500
      put tourPickerShown(tName, tPicker) into tShown
      put the rect of stack tName into tStack
      put tourPixelAt(item 1 of tStack + (item 3 of tStack - item 1 of tStack) div 2, item 4 of tStack - 20) into tCard
      put the systemAppearance is "dark" and tourSystemLight(tCard) is false into tDark
      tourRecord "INFO icon-picker: the systemAppearance" && the systemAppearance & ", the card" && tCard & \
            ", black and light grey pixels" && tShown
      if tDark then
         if item 2 of tShown < 20 then
            put "in the dark appearance on a dark card the icon picker drew" && item 2 of tShown && \
                  "light grey pixels, not 20 or more (its icons are not light)" & return after tFails
         end if
      else
         if item 1 of tShown < 20 then
            put "in the light appearance the icon picker drew" && item 1 of tShown && \
                  "black pixels, not 20 or more (its icons are not black, as they were)" & return after tFails
         end if
      end if
      tourShotStack tName, "04g-icon-picker"
   catch tError
      put tourJoin(tError) & return after tFails
   end try
   set the defaultStack to tDefault
   lock messages
   if there is a stack tName then delete stack tName
   unlock messages
   put tourIconChooserFails() after tFails
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_icon_picker

-- The Inspector's SVG icon chooser itself (the stack
-- com.livecode.pi.svgiconfilter, its behavior set as the Inspector sets it,
-- opened modeless rather than modal so that the tour goes on), read on the
-- screen. What decides is the card as it is drawn, not the
-- systemAppearance: on a dark card most of its icons must be the light
-- grey, on a light card black. On Linux with a dark GTK theme the
-- systemAppearance is light (unless Preferences > Appearance follows the
-- desktop) while the card is drawn dark, and the chooser drew black icons
-- on it (main 2f3775dc: "the card 51,57,59, black and light grey pixels
-- 9783,2"); the IDE now asks the widget for its dark colours there (its
-- darkIcons, svgIconFilterShowAppearance). Returns the failures, a line
-- each
function tourIconChooserFails
   local tChooser, tPath, tData, tDefault, tPicker, tCard, tShown, tFails, tError
   put "com.livecode.pi.svgiconfilter" into tChooser
   put the dialogData into tData
   put the defaultStack into tDefault
   try
      put revEnvironmentToolsetPath() & "/palettes/inspector/editors/" & tChooser into tPath
      if there is not a stack tChooser then get the long id of stack (tPath & ".livecode")
      if there is not a stack (tChooser & ".behavior") then get the long id of stack (tPath & ".behavior.livecodescript")
      set the behavior of stack tChooser to the long id of stack (tChooser & ".behavior")
      set the dialogData to empty
      put the long id of widget "iconList" of card 1 of stack tChooser into tPicker
      put line 1 of the working screenRects into tCard
      set the topLeft of stack tChooser to item 1 of tCard + 360, item 2 of tCard + 160
      palette stack tChooser
      tourOnScreen tChooser
      tourUnlockScreen "icon-chooser-picker"
      tourWait 500
      put tourCardPixel(tChooser) into tCard
      -- (the card's own pixels are not counted: a dark card can be black
      -- by the count's measure, as Windows' 32,32,32 is)
      put tourPickerShown(tChooser, tPicker, tCard) into tShown
      tourRecord "INFO icon-picker chooser: the systemAppearance" && the systemAppearance & \
            ", the IDE's dark" && revIDEAppearanceIsDark() & ", the card" && tCard & \
            ", black and light grey pixels" && tShown
      if tourSystemLight(tCard) is empty then
         put "the icon chooser's card could not be read (" & tCard & ")" & return after tFails
      else if tourSystemLight(tCard) then
         if item 1 of tShown < 20 then
            put "on its light card the icon chooser drew" && item 1 of tShown && \
                  "black pixels, not 20 or more (its icons are not black, as they were)" & return after tFails
         end if
      else if item 2 of tShown < 20 or item 1 of tShown > item 2 of tShown then
         put "on its dark card (" & tCard & ") the icon chooser drew" && item 2 of tShown && \
               "light grey pixels and" && item 1 of tShown && "black ones: its icons can hardly be seen" & \
               return after tFails
      end if
      tourShotStack tChooser, "04h-icon-chooser-picker"
   catch tError
      put "the icon chooser:" && tourJoin(tError) & return after tFails
   end try
   set the dialogData to tData
   set the defaultStack to tDefault
   if there is a stack tChooser then
      put the rect of stack tChooser into tShown
      lock messages
      close stack tChooser
      unlock messages
      -- (macOS fades a closed window out after close has returned: at the
      -- GM's 84516291 the chooser, still fading, showed through the next
      -- step's 04g-svg-paths picture on the Apple silicon runner, light,
      -- as that step's window opens where the chooser was. So the next
      -- picture waits until the screen where it was has stopped changing)
      tourScreenStill tShown, "the closed icon chooser"
   end if
   return tFails
end tourIconChooserFails

-- Waits until the screen in the rect pRect (screen coordinates) has
-- stayed the same for kStillFor milliseconds, at most kStillMax: a window
-- closed or hidden there can still be on the screen a moment after the
-- script has gone on (macOS's close and hide animations), and a picture
-- taken then shows it through the next window. It then takes the screen
-- there once more a second later and records whether that matches, the
-- proof that the wait was long enough (an INFO line: whatever is behind
-- the window, a caret blinking in a field, may change on its own)
constant kStillFor = 450
constant kStillMax = 3000
command tourScreenStill pRect, pWhat
   local tLast, tNow, tStill, tWaited, tLater
   if the number of items of pRect is not 4 then exit tourScreenStill
   export snapshot from rect pRect to tLast as PNG
   put 0 into tStill
   put 0 into tWaited
   repeat while tWaited < kStillMax
      tourWait 150
      add 150 to tWaited
      export snapshot from rect pRect to tNow as PNG
      -- (the inner if is a block of its own: a one-line if followed by
      -- an else takes that else, and the handler does not compile)
      if tNow is tLast then
         add 150 to tStill
         if tStill >= kStillFor then
            exit repeat
         end if
      else
         put tNow into tLast
         put 0 into tStill
      end if
   end repeat
   tourWait 1000
   export snapshot from rect pRect to tLater as PNG
   tourRecord "INFO screen-still:" && pWhat && "at" && pRect & ", still:" && (tStill >= kStillFor) && \
         "after" && tWaited && "ms, the same a second later:" && (tLater is tLast)
end tourScreenStill

-- The colour of the screen at a point of the card of the stack pStack
-- that no control covers: the first of its corners, 4 points in, that is
-- in none of its controls' rects
function tourCardPixel pStack
   local tStack, tWidth, tHeight, tX, tY, tFree, i
   put the rect of stack pStack into tStack
   put item 3 of tStack - item 1 of tStack into tWidth
   put item 4 of tStack - item 2 of tStack into tHeight
   repeat for each item tX in "4," & (tWidth - 5)
      repeat for each item tY in (tHeight - 5) & ",4"
         put true into tFree
         repeat with i = 1 to the number of controls of card 1 of stack pStack
            if (tX & comma & tY) is within the rect of control i of card 1 of stack pStack then
               put false into tFree
               exit repeat
            end if
         end repeat
         if tFree then return tourPixelAt(item 1 of tStack + tX, item 2 of tStack + tY)
      end repeat
   end repeat
   return empty
end tourCardPixel

-- How many pixels of the screen over the widget pWidget of the stack
-- pStack are black (each of red, green and blue 40 or less) and how many
-- the dark appearance's light grey of its icons (each within 16 of 219):
-- "black,light". The widget paints no background of its own, so what is
-- between its icons is the card: given the card's colour as pCard, a pixel
-- within 8 of it in each of red, green and blue is the card, and counted
-- as neither. Windows draws a dark card 32,32,32, itself "black" by the
-- 40: the chooser's light icons there were 6761 light grey pixels among
-- 74897 "black" ones, every one of them the card (#435's Windows build)
function tourPickerShown pStack, pWidget, pCard
   local tStack, tRect, tData, tBlack, tLight, tR, tG, tB, tCardR, tCardG, tCardB, i
   put the rect of stack pStack into tStack
   put the rect of pWidget into tRect
   export snapshot from rect (item 1 of tStack + item 1 of tRect, item 2 of tStack + item 2 of tRect, \
         item 1 of tStack + item 3 of tRect, item 2 of tStack + item 4 of tRect) to tData as PNG
   lock messages
   create invisible image "oxt_tour_probe" in card 1 of stack "oxt_ui_tour"
   set the text of image "oxt_tour_probe" of stack "oxt_ui_tour" to tData
   put the imageData of image "oxt_tour_probe" of stack "oxt_ui_tour" into tData
   delete image "oxt_tour_probe" of stack "oxt_ui_tour"
   unlock messages
   put 0 into tBlack
   put 0 into tLight
   -- (no card given: a card no pixel is near)
   put -1000 into tCardR
   put -1000 into tCardG
   put -1000 into tCardB
   if the number of items of pCard is 3 then
      put item 1 of pCard into tCardR
      put item 2 of pCard into tCardG
      put item 3 of pCard into tCardB
   end if
   repeat with i = 0 to (the number of bytes of tData) div 4 - 1
      put byteToNum(byte i * 4 + 2 of tData) into tR
      put byteToNum(byte i * 4 + 3 of tData) into tG
      put byteToNum(byte i * 4 + 4 of tData) into tB
      if abs(tR - tCardR) <= 8 and abs(tG - tCardG) <= 8 and abs(tB - tCardB) <= 8 then
         next repeat
      else if tR <= 40 and tG <= 40 and tB <= 40 then
         add 1 to tBlack
      else if abs(tR - 219) <= 16 and abs(tG - 219) <= 16 and abs(tB - 219) <= 16 then
         add 1 to tLight
      end if
   end repeat
   return tBlack & comma & tLight
end tourPickerShown

-- A segmented control made as the IDE makes one (revIDECreateObject, which
-- gives it its light defaults as colours of its own), named pName, at
-- pRect of the card of the stack pStack, none of its segments hilited;
-- its long id
function tourSegmentsMake pStack, pName, pRect
   local tResult, tError
   try
      revIDECreateObject "com.livecode.widget.segmented", the long id of card 1 of stack pStack, "160,30"
      put the result into tResult
   catch tError
      put tourJoin(tError) into tResult
   end try
   -- (revIDECreateObject leaves messages and the screen locked when it
   -- fails)
   unlock messages
   tourUnlockScreen "widget-appearance"
   if word 1 of tResult is not "widget" or not exists(tResult) then
      throw "the IDE made no segmented control (" & tResult & ")"
   end if
   set the name of tResult to pName
   put the long id of widget pName of card 1 of stack pStack into tResult
   set the rect of tResult to pRect
   set the hilitedItems of tResult to empty
   tourCloseInspectors
   return tResult
end tourSegmentsMake

-- Empty if the screen shows pLight in the first segment of the segmented
-- control pWidget of the stack pStack, or pDark when the systemAppearance
-- is dark and the card is drawn dark (read below the controls), within 16
-- of each of red, green and blue (the screen's colour profile); else a
-- line that says what it shows. sSegmentsDark: whether it wanted pDark
function tourSegmentsCheck pStack, pWidget, pLight, pDark, pWhat
   local tStack, tRect, tShown, tCard, tWant, i
   tourUnlockScreen "widget-appearance"
   put the rect of stack pStack into tStack
   put the rect of pWidget into tRect
   put tourPixelAt(item 1 of tStack + item 1 of tRect + 10, \
         item 2 of tStack + (item 2 of tRect + item 4 of tRect) div 2) into tShown
   put tourPixelAt(item 1 of tStack + (item 3 of tStack - item 1 of tStack) div 2, item 4 of tStack - 20) into tCard
   put the systemAppearance is "dark" and tourSystemLight(tCard) is false into sSegmentsDark
   if sSegmentsDark then put pDark into tWant
   else put pLight into tWant
   tourRecord "INFO widget-appearance:" && pWhat & ": the systemAppearance" && the systemAppearance & \
         ", the card" && tCard & ", the screen" && tShown & ", wanted" && tWant
   if the number of items of tShown is not 3 or the number of items of tCard is not 3 then
      return pWhat & ": no colours from the screen (" & tShown & "; the card" && tCard & ")" & return
   end if
   repeat with i = 1 to 3
      if abs(item i of tShown - item i of tWant) > 16 then
         return pWhat & ": the screen shows" && tShown & ", not" && tWant && \
               "(the systemAppearance" && the systemAppearance & ", the card" && tCard & ")" & return
      end if
   end repeat
   return empty
end tourSegmentsCheck

-- Empty if the segmented control pWidget's colours read the light
-- defaults the IDE gave it, whatever it is drawn in; else a line
function tourSegmentsProperties pWidget, pWhat
   local tRead
   put the foregroundColor of pWidget & "/" & the backgroundColor of pWidget & "/" & \
         the borderColor of pWidget into tRead
   if tRead is not "0,0,0/244,244,244/109,109,109" then
      return pWhat & ": its colours read" && tRead & ", not 0,0,0/244,244,244/109,109,109" & return
   end if
   return empty
end tourSegmentsProperties

-- The Object menu's Copy Graphics as SVG Paths puts the graphics selected
-- on the clipboard as an SVG document, a path for each (OpenXTalkPaul,
-- openxtalk.org p=25819: OpenXTalk Lite 1.01 added the item and its call,
-- never the command it calls, so it did nothing). A filled rectangle, a
-- polygon that ends where it starts and a line, selected as a user selects
-- them, each with colours of its own
on tour_svg_paths
   local tArea, tName, tDefault, tRect, tPolygon, tLine, tFails, tError
   put "oxt_svg_paths" into tName
   put line 1 of the working screenRects into tArea
   tourTbMake tName, item 1 of tArea + 360, item 2 of tArea + 160, empty
   go stack tName
   tourOnScreen tName
   put the defaultStack into tDefault
   try
      set the defaultStack to tName
      put tourSvgGraphic("rect", "rectangle", "10,10,110,60", empty, "255,0,0", "0,0,255", 2) into tRect
      put tourSvgGraphic("polygon", "polygon", empty, "130,10" & return & "180,60" & return & "130,60" & return & "130,10", \
            empty, "0,128,0", 1) into tPolygon
      put tourSvgGraphic("line", "line", empty, "200,10" & return & "280,60", empty, "0,0,0", 1) into tLine
      set the clipboardData["text"] to "nothing copied"
      revIDESelectObjects tRect & return & tPolygon & return & tLine
      dispatch "revMenubarObjectMenuPick" to stack "revMenuBar" with "Copy Graphics as SVG Paths"
      revIDEDeselectAll
      put tourSvgChecks(the clipboardData["text"]) into tFails
      put tourSvgRawChecks(the clipboardData["text"]) after tFails
      tourShotStack tName, "04g-svg-paths"
   catch tError
      put tourJoin(tError) & return after tFails
   end try
   revIDEDeselectAll
   set the defaultStack to tDefault
   lock messages
   if there is a stack tName then delete stack tName
   unlock messages
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_svg_paths

-- Copy Graphics as SVG Paths copies an oval, an arc of one and a rounded
-- rectangle as the curves the engine draws for them, not as the polygon
-- of their effective points (OpenXTalkPaul, openxtalk.org p=25837; seth,
-- 2026-11-01): a filled oval, a rounded rectangle, an open arc that
-- crosses two quadrants' ends and a filled arc that crosses 0 degrees,
-- which goes back to its centre as the engine fills it. The paths are
-- tools/ci/tests/test_svg_paths.py's, which draws them as the engine's
-- graphicscontext.cpp does
on tour_svg_curves
   local tArea, tName, tDefault, tOval, tRound, tArc, tWedge, tFails, tError
   put "oxt_svg_curves" into tName
   put line 1 of the working screenRects into tArea
   tourTbMake tName, item 1 of tArea + 360, item 2 of tArea + 160, empty
   go stack tName
   tourOnScreen tName
   put the defaultStack into tDefault
   try
      set the defaultStack to tName
      put tourSvgGraphic("oval", "oval", "10,10,110,60", empty, "255,0,0", "0,0,255", 2) into tOval
      put tourSvgGraphic("round", "roundrect", "130,10,230,60", empty, empty, "0,128,0", 1) into tRound
      set the roundRadius of tRound to 30
      put tourSvgGraphic("arc", "oval", "10,80,110,130", empty, empty, "0,0,0", 1) into tArc
      set the startAngle of tArc to 45
      set the arcAngle of tArc to 180
      put tourSvgGraphic("wedge", "oval", "130,80,230,130", empty, "255,200,0", "0,0,0", 1) into tWedge
      set the startAngle of tWedge to 300
      set the arcAngle of tWedge to 90
      set the clipboardData["text"] to "nothing copied"
      revIDESelectObjects tOval & return & tRound & return & tArc & return & tWedge
      dispatch "revMenubarObjectMenuPick" to stack "revMenuBar" with "Copy Graphics as SVG Paths"
      revIDEDeselectAll
      put tourSvgCurveChecks(the clipboardData["text"]) into tFails
      put tourSvgRawChecks(the clipboardData["text"]) after tFails
      tourShotStack tName, "04g-svg-curves"
   catch tError
      put tourJoin(tError) & return after tFails
   end try
   revIDEDeselectAll
   set the defaultStack to tDefault
   lock messages
   if there is a stack tName then delete stack tName
   unlock messages
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_svg_curves

-- Object > Copy Graphics as SVG Paths is enabled only when the selection
-- holds a graphic, the only thing it copies (OpenXTalkPaul, openxtalk.org
-- p=25841; seth, 2026-11-01): greyed out with nothing selected, an image,
-- a field, or both; enabled with a graphic alone or beside an image or a
-- field, of which it copies the graphic
on tour_svg_menu
   local tArea, tName, tDefault, tGraphic, tImage, tField, tFails, tError
   put "oxt_svg_menu" into tName
   put line 1 of the working screenRects into tArea
   tourTbMake tName, item 1 of tArea + 360, item 2 of tArea + 160, empty
   go stack tName
   tourOnScreen tName
   put the defaultStack into tDefault
   try
      set the defaultStack to tName
      put tourSvgGraphic("rect", "rectangle", "10,10,110,60", empty, "255,0,0", "0,0,255", 2) into tGraphic
      create image "picture"
      put it into tImage
      set the rect of tImage to "130,10,180,60"
      create field "words"
      put it into tField
      set the rect of tField to "200,10,300,40"
      put tourSvgMenuCheck("nothing", empty, false) into tFails
      put tourSvgMenuCheck("an image", tImage, false) after tFails
      put tourSvgMenuCheck("a field", tField, false) after tFails
      put tourSvgMenuCheck("an image and a field", tImage & return & tField, false) after tFails
      put tourSvgMenuCheck("a graphic", tGraphic, true) after tFails
      put tourSvgMenuCheck("a graphic and an image", tGraphic & return & tImage, true) after tFails
      put tourSvgMenuCheck("a field and a graphic", tField & return & tGraphic, true) after tFails
      -- and with the field and the graphic selected it copies the graphic alone
      set the clipboardData["text"] to "nothing copied"
      revIDESelectObjects tField & return & tGraphic
      dispatch "revMenubarObjectMenuPick" to stack "revMenuBar" with "Copy Graphics as SVG Paths"
      revIDEDeselectAll
      put tourSvgMenuCopied(the clipboardData["text"]) after tFails
   catch tError
      put tourJoin(tError) & return after tFails
   end try
   revIDEDeselectAll
   set the defaultStack to tDefault
   lock messages
   if there is a stack tName then delete stack tName
   unlock messages
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_svg_menu

-- A line when the menu bar's Object menu, with the objects pObjects
-- selected (pWhat), does not show pItem (Copy Graphics as SVG Paths when
-- empty) enabled when pEnabled is true, or greyed out when it is false;
-- else empty
function tourSvgMenuCheck pWhat, pObjects, pEnabled, pItem
   local tLine, tItem
   if pItem is empty then put "Copy Graphics as SVG Paths" into pItem
   if pObjects is empty then
      revIDEDeselectAll
   else
      revIDESelectObjects pObjects
   end if
   tourWait 200
   tourMenuBuildSettled pWhat
   dispatch "revMenubarBuildMenus" to stack "revMenuBar"
   repeat for each line tLine in the text of button "Object" of group "revMenuBar" of stack "revMenuBar"
      if tLine contains pItem then put word 1 to -1 of tLine into tItem
   end repeat
   tourRecord "INFO svg-menu with" && pWhat && "selected:" && tItem
   if tItem is empty then return "with" && pWhat && "selected, the Object menu has no" && pItem & return
   if (char 1 of tItem is not "(") is not pEnabled then
      return "with" && pWhat && "selected, the Object menu has" && quote & tItem & quote & return
   end if
   return empty
end tourSvgMenuCheck

-- Waits, at most 3 seconds, until the menu bar has no build of its menus
-- waiting, nor the IDE's message that asks for one. oxtMenubarBuildMenus
-- does nothing while a build of it waits ("if the pendingmessages
-- contains oxtMenubarBuildMenus then exit"), and on a Mac a selection
-- sends ideSelectedObjectChanged (ideMessageSend, in 0 ms), whose handler
-- in the menu bar sends a build in 1 ms: on an Intel Mac runner (#478,
-- a50a3a04) the tour's own build ran while that one still waited, built
-- nothing, and the Object menu it read was the one of the selection
-- before ("(Convert SVG Image to Graphics" with the SVG image selected).
-- A wait that ran out is recorded, and the build is asked for anyway
command tourMenuBuildSettled pWhat
   local tTry
   repeat with tTry = 1 to 30
      if not tourMenuBuildWaiting() then exit tourMenuBuildSettled
      wait 100 milliseconds with messages
   end repeat
   tourRecord "INFO svg-menu with" && pWhat && "selected, a menu build still waits after 3 s"
end tourMenuBuildSettled

-- Whether the menu bar's build, or the IDE message that leads to one,
-- still waits
function tourMenuBuildWaiting
   local tLine
   repeat for each line tLine in the pendingMessages
      if item 3 of tLine is among the items of "oxtMenubarBuildMenus,revMenubarBuildMenus,ideMessageSend" then return true
   end repeat
   return false
end tourMenuBuildWaiting

-- A line when pData, what Copy Graphics as SVG Paths put on the clipboard
-- with a field and a graphic selected, is not the graphic's one path in
-- its own box; else empty
function tourSvgMenuCopied pData
   local tPath
   tourRecord "INFO svg-menu the clipboard:" && tourJoin(pData)
   put "<path d=" & quote & "M10,10 L110,10 L110,60 L10,60 Z" & quote && \
         "fill=" & quote & "rgb(255,0,0)" & quote && "stroke=" & quote & "rgb(0,0,255)" & quote && \
         "stroke-width=" & quote & "2" & quote & "/>" into tPath
   if the number of lines in pData is not 3 or line 2 of pData is not tPath or \
         not (line 1 of pData contains "viewBox=" & quote & "9 9 102 52" & quote) then
      return "with a field and a graphic selected, Copy Graphics as SVG Paths copied" && quote & tourJoin(pData) & quote & return
   end if
   return empty
end tourSvgMenuCopied

-- An SVG imported as the IDE imports one, and its Convert to Graphics
-- (richmond62, openxtalk.org p=25843). The SVG has what the compiler left
-- out before: a style sheet's colour by class, an opacity, a gradient
-- whose id has a hyphen, and a clip path (rectangular, so the graphics
-- match the image exactly). The import must keep each one (read back
-- with drawingDecode, and the clip seen on screen), the image's right-click
-- menu must have Convert to Graphics and a plain picture's must not, and
-- the graphics must look like the image: fewer than 4% of their pixels
-- more than 64 apart in any channel, which antialiasing alone stays under.
-- The menu bar's Object > Convert SVG Image to Graphics (OpenXTalkPaul,
-- openxtalk.org p=25900) is enabled with the SVG image selected alone, not
-- with the picture, both, or nothing, and makes the same group, selected
on tour_svg_import
   local tArea, tName, tDefault, tFile, tImage, tPicture, tDecoded, tMenuBar, tMenu, tGroup, tFails, tError
   local tGroups, tMade, tResult
   local tRect, tImageShot, tGroupShot, tStats
   put "oxt_svg_import" into tName
   put line 1 of the working screenRects into tArea
   tourTbMake tName, item 1 of tArea + 360, item 2 of tArea + 160, empty
   go stack tName
   tourOnScreen tName
   put the defaultStack into tDefault
   put revIDEPaletteToStackName("menubar") into tMenuBar
   put specialFolderPath("temporary") & "/oxt-tour-import.svg" into tFile
   put "<svg xmlns='http://www.w3.org/2000/svg' width='200' height='120' viewBox='0 0 200 120'>" & \
         "<style>.leaf { fill: #2e8b57 }</style>" & \
         "<defs><linearGradient id='sky-1' x1='0' y1='0' x2='0' y2='1'><stop offset='0' stop-color='#4682b4'/>" & \
         "<stop offset='1' stop-color='#87ceeb'/></linearGradient>" & \
         "<clipPath id='frame-1'><rect x='10' y='10' width='180' height='100'/></clipPath></defs>" & \
         "<g clip-path='url(#frame-1)'><rect width='200' height='120' fill='url(#sky-1)'/>" & \
         "<circle class='leaf' cx='60' cy='110' r='50'/>" & \
         "<path d='M120 110 L150 40 L180 110 Z' fill='#8b4513' opacity='0.5'/></g>" & \
         "<rect width='10' height='10' fill='#ff0000'/></svg>" into url ("file:" & tFile)
   try
      set the defaultStack to tName
      revIDEImportControl "image", tFile, false
      put the long id of last image of card 1 of stack tName into tImage
      set the rect of tImage to "20,20,220,140"
      put drawingDecode(the text of tImage) into tDecoded
      if the result is not empty then
         put "the imported image is not a drawing:" && the result & return after tFails
      else
         if the number of elements in tDecoded["shapes"] is not 4 then
            put "the import has" && the number of elements in tDecoded["shapes"] && "shapes, not 4" & return after tFails
         end if
         if tDecoded["shapes"][1]["fill"]["type"] is not "linear" then
            put "the gradient with a hyphen in its id is" && tDecoded["shapes"][1]["fill"]["type"] & return after tFails
         end if
         if abs(item 1 of tDecoded["shapes"][2]["fill"]["color"] - 46 / 255) > 0.01 then
            put "the style sheet's colour is" && tDecoded["shapes"][2]["fill"]["color"] & return after tFails
         end if
         if abs(tDecoded["shapes"][3]["fill-opacity"] - 0.5) > 0.01 then
            put "the opacity is" && tDecoded["shapes"][3]["fill-opacity"] & return after tFails
         end if
         if the number of elements in tDecoded["clips"] is not 1 or tDecoded["shapes"][1]["clip"] is not 1 \
               or tDecoded["shapes"][4]["clip"] is not empty then
            put "the clip path is not kept:" && the number of elements in tDecoded["clips"] && "clips" & return after tFails
         end if
      end if
      -- drawn, the clip shows: the sky is inside the frame, not outside it
      put tourSvgPixel(20 + 100, 20 + 15) into tStats
      if not (item 3 of tStats > item 1 of tStats + 40) then
         put "inside the clip is not the sky:" && tStats & return after tFails
      end if
      put tourSvgPixel(20 + 100, 20 + 4) into tStats
      if item 3 of tStats > item 1 of tStats + 40 then
         put "outside the clip is the sky (the clip is not drawn):" && tStats & return after tFails
      end if
      -- the menus
      dispatch "revMenubarSetContextMenu" to stack tMenuBar with "image", tImage
      put the text of button "context" of stack tMenuBar into tMenu
      if lineOffset("Convert to Graphics", tMenu) is 0 then
         put "an SVG image's menu has no Convert to Graphics" & return after tFails
      end if
      create image "picture"
      put the long id of it into tPicture
      set the rect of tPicture to "240,20,260,40"
      dispatch "revMenubarSetContextMenu" to stack tMenuBar with "image", tPicture
      put the text of button "context" of stack tMenuBar into tMenu
      if lineOffset("Convert to Graphics", tMenu) is not 0 then
         put "a picture's menu has Convert to Graphics" & return after tFails
      end if
      put tourSvgMenuCheck("an SVG image", tImage, true, "Convert SVG Image to Graphics") after tFails
      put tourSvgMenuCheck("a picture", tPicture, false, "Convert SVG Image to Graphics") after tFails
      put tourSvgMenuCheck("an SVG image and a picture", tImage & return & tPicture, false, \
            "Convert SVG Image to Graphics") after tFails
      put tourSvgMenuCheck("nothing", empty, false, "Convert SVG Image to Graphics") after tFails
      revIDEDeselectAll
      delete tPicture
      tourShotStack tName, "04g2-svg-import"
      -- converted; tMade counts the groups it makes, the clip paths' groups
      -- inside the one it returns among them
      put the number of groups of card 1 of stack tName into tGroups
      put revIDEConvertDrawingToGraphics(tImage) into tGroup
      put the result into tResult
      put the number of groups of card 1 of stack tName - tGroups into tMade
      tourRecord "INFO svg-import Convert to Graphics made" && tMade && "groups"
      if tResult is not empty or tGroup is empty or there is not a tGroup then
         put "Convert to Graphics failed:" && tResult & return after tFails
      else
         if the number of graphics of tGroup < 4 then
            put "Convert to Graphics made" && the number of graphics of tGroup && "graphics" & return after tFails
         end if
         put the rect of tImage into tRect
         hide tGroup
         put tourSvgShot(tRect) into tImageShot
         show tGroup
         hide tImage
         put tourSvgShot(tRect) into tGroupShot
         put tourSvgCompare(tImageShot, tGroupShot) into tStats
         tourRecord "INFO svg-import graphics against image: mean" && item 1 of tStats && "far" && item 2 of tStats
         if item 2 of tStats >= 0.04 then
            put "the graphics differ from the image:" && tStats & return after tFails
         end if
         tourShotStack tName, "04g3-svg-convert"
         -- the menu bar's Object > Convert SVG Image to Graphics, with the
         -- image selected: another such group (as many groups, the clip
         -- paths' among them, as Convert to Graphics made), which it selects
         show tImage
         put the number of groups of card 1 of stack tName into tGroups
         revIDESelectObjects tImage
         tourWait 200
         dispatch "revMenubarObjectMenuPick" to stack "revMenuBar" with "Convert SVG Image to Graphics"
         tourRecord "INFO svg-import Object > Convert SVG Image to Graphics selected:" && the selObj
         if the number of groups of card 1 of stack tName is not tGroups + tMade then
            put "Object > Convert SVG Image to Graphics made" && \
                  (the number of groups of card 1 of stack tName - tGroups) && "groups, not" && tMade & return after tFails
         else if word 1 of the selObj is not "group" or word 1 of the long id of the owner of the selObj is not "card" \
               or the number of graphics of the selObj is not the number of graphics of tGroup then
            put "Object > Convert SVG Image to Graphics selected" && quote & the selObj & quote & \
                  ", not a group of" && the number of graphics of tGroup && "graphics" & return after tFails
         end if
         revIDEDeselectAll
      end if
   catch tError
      put tourJoin(tError) & return after tFails
   end try
   set the defaultStack to tDefault
   lock messages
   if there is a stack tName then delete stack tName
   unlock messages
   delete file tFile
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_svg_import

-- The imageData of the card of the default stack in pRect
function tourSvgShot pRect
   local tData
   import snapshot from rect pRect of this card
   put the imageData of it into tData
   delete it
   return tData
end tourSvgShot

-- The colour (r,g,b) on the card of the default stack at pX,pY
function tourSvgPixel pX, pY
   local tData
   put tourSvgShot(pX & comma & pY & comma & pX + 1 & comma & pY + 1) into tData
   return byteToNum(byte 2 of tData) & comma & byteToNum(byte 3 of tData) & comma & byteToNum(byte 4 of tData)
end tourSvgPixel

-- The mean difference of two imageDatas of a size, and the share of their
-- pixels more than 64 apart in some channel
function tourSvgCompare pA, pB
   local tPixel, tCount, tFar, tSum, tChannel, tDiff, tMax
   put 0 into tFar
   put 0 into tSum
   put the number of bytes of pA div 4 into tCount
   if tCount is 0 or the number of bytes of pB is not the number of bytes of pA then
      return "255,1"
   end if
   repeat with tPixel = 0 to tCount - 1
      put 0 into tMax
      repeat with tChannel = 2 to 4
         put abs(byteToNum(byte tPixel * 4 + tChannel of pA) - byteToNum(byte tPixel * 4 + tChannel of pB)) into tDiff
         add tDiff to tSum
         put max(tMax, tDiff) into tMax
      end repeat
      if tMax > 64 then
         add 1 to tFar
      end if
   end repeat
   return round(tSum / (tCount * 3), 2) & comma & round(tFar / tCount, 4)
end tourSvgCompare

-- The Inspector sets a scrollbar's Orientation (TerryL, openxtalk.org
-- p=25821): through revIDEPropertySet, the call the Inspector makes when
-- its Orientation menu is changed, a horizontal scrollbar turns vertical
-- about its centre and back again, a square one (vertical) turns
-- horizontal by a pixel, and choosing the orientation a scrollbar has
-- leaves it alone. Each check reads the orientation as the Inspector shows
-- it and as a script reads it (tourSbCheck)
on tour_scrollbar_orientation
   local tArea, tName, tDefault, tBar, tSquare, tFails, tError
   put "oxt_scrollbar_orientation" into tName
   put line 1 of the working screenRects into tArea
   tourTbMake tName, item 1 of tArea + 360, item 2 of tArea + 160, empty
   go stack tName
   tourOnScreen tName
   put the defaultStack into tDefault
   try
      set the defaultStack to tName
      create scrollbar "bar"
      put the long id of it into tBar
      set the rect of tBar to "40,92,240,108"
      create scrollbar "square"
      put the long id of it into tSquare
      set the rect of tSquare to "260,40,300,80"
      put tourSbCheck("as made", tBar, "horizontal", "40,92,240,108") after tFails
      revIDEPropertySet tBar, "orientation", "Vertical"
      put tourSbCheck("set to Vertical", tBar, "vertical", "132,0,148,200") after tFails
      tourShotStack tName, "04h-scrollbar-orientation"
      revIDEPropertySet tBar, "orientation", "Vertical"
      put tourSbCheck("set to Vertical again", tBar, "vertical", "132,0,148,200") after tFails
      revIDEPropertySet tBar, "orientation", "Horizontal"
      put tourSbCheck("set back to Horizontal", tBar, "horizontal", "40,92,240,108") after tFails
      put tourSbCheck("square, as made", tSquare, "vertical", "260,40,300,80") after tFails
      revIDEPropertySet tSquare, "orientation", "Horizontal"
      put tourSbCheck("square, set to Horizontal", tSquare, "horizontal", "260,40,301,80") after tFails
   catch tError
      put tourJoin(tError) & return after tFails
   end try
   set the defaultStack to tDefault
   lock messages
   if there is a stack tName then delete stack tName
   unlock messages
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_scrollbar_orientation

-- A line saying what is wrong when the scrollbar pBar (pWhen) does not
-- have the rect pRect, or does not show pOrientation in the Inspector at
-- once (revIDEPropertiesOfSection, the Inspector's read) or read it as a
-- script does once it has been drawn; empty when all is right. On macOS
-- the engine draws, and so works the orientation out, after the script
-- has finished, so that last read waits for a redraw, up to a second
function tourSbCheck pWhen, pBar, pOrientation, pRect
   local tShown, tPropsA, tGroup, tWait, tFails
   put "(not in the Inspector's Basic section)" into tShown
   put revIDEPropertiesOfSection(the long id of pBar, "Basic") into tPropsA
   repeat for each key tGroup in tPropsA
      if tPropsA[tGroup]["orientation"] is an array then
         put tPropsA[tGroup]["orientation"]["value"][the long id of pBar] into tShown
      end if
   end repeat
   repeat with tWait = 1 to 20
      if the orientation of pBar is pOrientation then exit repeat
      wait 50 milliseconds with messages
   end repeat
   tourRecord "INFO scrollbar-orientation" && pWhen & ":" && the short name of pBar && \
         "the Inspector shows" && tShown & ", the engine reads" && the orientation of pBar && \
         "at" && the rect of pBar
   if the rect of pBar is not pRect then
      put the short name of pBar && pWhen & ": at" && the rect of pBar & ", not" && pRect & return after tFails
   end if
   if tShown is not pOrientation then
      put the short name of pBar && pWhen & ": the Inspector shows" && quote & tShown & quote & ", not" && pOrientation & return after tFails
   end if
   if the orientation of pBar is not pOrientation then
      put the short name of pBar && pWhen & ": the engine reads" && the orientation of pBar & ", not" && pOrientation & return after tFails
   end if
   return tFails
end tourSbCheck

-- The same document under the clipboard types Adobe Illustrator reads
-- (revidelibrary's kSVGClipboardTypes), in UTF-8, beside the text: what
-- pastes as vector paths into Illustrator or VectorCraft (OpenXTalkPaul,
-- openxtalk.org p=25820). Trailing NULs are dropped, because Windows can
-- hand back a format's data rounded up to its allocation's size; empty
-- when all is as it should be, else a line for each thing wrong
function tourSvgRawChecks pSVG
   local tKeys, tType, tText, tFails, tError
   lock the clipboard
   try
      put the keys of the rawClipboardData into tKeys
      repeat for each item tType in "com.adobe.illustrator.svg,com.adobe.illustrator.svgm,com.adobe.svg"
         if tType is not among the lines of tKeys then
            put "the clipboard has no" && tType && "(it has:" && tourJoin(tKeys) & ")" & return after tFails
            next repeat
         end if
         put textDecode(the rawClipboardData[tType], "UTF-8") into tText
         repeat while tText is not empty and the last char of tText is numToCodepoint(0)
            delete the last char of tText
         end repeat
         if tText is not pSVG then
            put tType && "is not the SVG text:" && tourJoin(line 1 to 2 of tText) & return after tFails
         end if
      end repeat
   catch tError
      put "reading the raw clipboard:" && tourJoin(tError) & return after tFails
   end try
   unlock the clipboard
   return tFails
end tourSvgRawChecks

-- A graphic pName of the style pStyle made on the default stack's card,
-- at pRect or through pPoints, filled in pFill unless it is empty, its
-- line pLineSize wide in pStroke; its long id
function tourSvgGraphic pName, pStyle, pRect, pPoints, pFill, pStroke, pLineSize
   local tGraphic
   create graphic pName
   put it into tGraphic
   set the style of tGraphic to pStyle
   if pRect is not empty then set the rect of tGraphic to pRect
   if pPoints is not empty then set the points of tGraphic to pPoints
   set the filled of tGraphic to pFill is not empty
   if pFill is not empty then set the backgroundColor of tGraphic to pFill
   set the foregroundColor of tGraphic to pStroke
   set the lineSize of tGraphic to pLineSize
   return the long id of tGraphic
end tourSvgGraphic

-- A line for each way the SVG pSVG (the clipboard's text after Copy
-- Graphics as SVG Paths) is not the document of tour_svg_paths' graphics:
-- an svg element around a path each, the rectangle and the polygon that
-- ends where it starts closed, the line open, a box that holds them all
function tourSvgChecks pSVG
   local tPath, tBox, tFails
   tourRecord "INFO svg-paths the clipboard:" && tourJoin(pSVG)
   if pSVG is empty or pSVG is "nothing copied" then
      return "nothing was copied (the clipboard's text is" && quote & pSVG & quote & ")" & return
   end if
   if not (line 1 of pSVG begins with "<svg xmlns=" & quote & "http://www.w3.org/2000/svg" & quote) then
      put "its first line is not an svg element:" && line 1 of pSVG & return after tFails
   end if
   if line -1 of pSVG is not "</svg>" or the number of lines of pSVG is not 5 then
      put "it is not an svg element around three lines:" && the number of lines of pSVG && "lines" & return after tFails
   end if
   repeat for each line tPath in \
         "<path d=" & quote & "M10,10 L110,10 L110,60 L10,60 Z" & quote && "fill=" & quote & "rgb(255,0,0)" & quote && \
         "stroke=" & quote & "rgb(0,0,255)" & quote && "stroke-width=" & quote & "2" & quote & "/>" & return & \
         "<path d=" & quote & "M130,10 L180,60 L130,60 Z" & quote && "fill=" & quote & "none" & quote && \
         "stroke=" & quote & "rgb(0,128,0)" & quote && "stroke-width=" & quote & "1" & quote & "/>" & return & \
         "<path d=" & quote & "M200,10 L280,60" & quote && "fill=" & quote & "none" & quote && \
         "stroke=" & quote & "rgb(0,0,0)" & quote && "stroke-width=" & quote & "1" & quote & "/>"
      if tPath is not among the lines of pSVG then put "it has no line" && tPath & return after tFails
   end repeat
   -- the viewBox holds every line: the rectangle's, 2 wide, from 9,9 to
   -- 111,61, and the line's to 280.5
   put offset("viewBox=" & quote, line 1 of pSVG) into tBox
   if tBox is 0 then
      put "its svg element has no viewBox" & return after tFails
   else
      put char tBox + 9 to -1 of line 1 of pSVG into tBox
      put char 1 to offset(quote, tBox) - 1 of tBox into tBox
      if the number of words of tBox is not 4 or word 1 of tBox > 9 or word 2 of tBox > 9 or \
            word 1 of tBox + word 3 of tBox < 281 or word 2 of tBox + word 4 of tBox < 61 then
         put "its viewBox" && tBox && "does not hold 9,9 to 281,61" & return after tFails
      end if
   end if
   return tFails
end tourSvgChecks

-- A path element as Copy Graphics as SVG Paths writes it: the data pData,
-- filled in pFill (or "none") and stroked pWidth wide in pStroke
function tourSvgPathLine pData, pFill, pStroke, pWidth
   return "<path d=" & quote & pData & quote && "fill=" & quote & pFill & quote && \
         "stroke=" & quote & pStroke & quote && "stroke-width=" & quote & pWidth & quote & "/>"
end tourSvgPathLine

-- A line for each way the SVG pSVG (the clipboard's text after Copy
-- Graphics as SVG Paths) is not the document of tour_svg_curves' graphics:
-- an svg element around a path each, each the engine's curves (cubic
-- Beziers, C) to the hundredth, and a box that holds them all and their
-- lines, from 9,9 to 231,131
function tourSvgCurveChecks pSVG
   local tPath, tFails
   tourRecord "INFO svg-curves the clipboard:" && tourJoin(pSVG)
   if pSVG is empty or pSVG is "nothing copied" then
      return "nothing was copied (the clipboard's text is" && quote & pSVG & quote & ")" & return
   end if
   if not (line 1 of pSVG begins with "<svg xmlns=" & quote & "http://www.w3.org/2000/svg" & quote) then
      put "its first line is not an svg element:" && line 1 of pSVG & return after tFails
   end if
   if line -1 of pSVG is not "</svg>" or the number of lines of pSVG is not 6 then
      put "it is not an svg element around four lines:" && the number of lines of pSVG && "lines" & return after tFails
   end if
   if "viewBox=" & quote & "9 9 222 122" & quote is not in line 1 of pSVG then
      put "its box is not 9 9 222 122:" && line 1 of pSVG & return after tFails
   end if
   repeat for each line tPath in \
         tourSvgPathLine("M110,35 C110,21.19 87.61,10 60,10 C32.39,10 10,21.19 10,35 C10,48.81 32.39,60 60,60 " & \
         "C87.61,60 110,48.81 110,35 Z", "rgb(255,0,0)", "rgb(0,0,255)", 2) & return & \
         tourSvgPathLine("M215,10 C223.28,10 230,16.72 230,25 L230,45 C230,53.28 223.28,60 215,60 L145,60 " & \
         "C136.72,60 130,53.28 130,45 L130,25 C130,16.72 136.72,10 145,10 Z", "none", "rgb(0,128,0)", 1) & return & \
         tourSvgPathLine("M95.36,87.32 C85.98,82.63 73.26,80 60,80 C32.39,80 10,91.19 10,105 C10,111.63 15.27,117.99 24.64,122.68", \
         "none", "rgb(0,0,0)", 1) & return & \
         tourSvgPathLine("M205,126.65 C220.47,122.18 230,113.93 230,105 C230,100.61 227.69,96.3 223.3,92.5 L180,105 Z", \
         "rgb(255,200,0)", "rgb(0,0,0)", 1)
      if tPath is not among the lines of pSVG then put "it has no line" && tPath & return after tFails
   end repeat
   return tFails
end tourSvgCurveChecks

on tour_inspector
   local tPI, tSection, tShown, tIndex, tError
   put tourInspect(tourSample("Push")) into tPI
   tourInspectorHeaderCheck tPI
   put 0 into tIndex
   repeat for each item tSection in kButtonSections
      put tourInspectorSection(tPI, tSection) into tShown
      if tShown is not tSection then
         tourRecord "INFO" && tPI && "has no section" && tSection && "(it shows" && tShown & ")"
         next repeat
      end if
      add 1 to tIndex
      tourShotStack tPI, "05-inspector-button-" & tIndex & "-" & tourFileName(tSection)
      if tSection is "Text" then put tourInspectorInherited(tPI) into tError
   end repeat
   if tError is empty then put tourInspectorInheritedOnColour() into tError
   if tError is not empty then throw tError
end tour_inspector

-- The section icons in the inspector's header, clicked with the system's
-- mouse as a user clicks them (OpenXTalkPaul on rc.6.3, on the Mac and
-- the web: he "can't click the little category tab icons, which makes it
-- Inspector pretty much unusable"): the pointer rests on each of the
-- first few, so that its tooltip shows, then clicks it in its middle, and
-- the inspector must then show the icon's section. A click on a button
-- of a stack of the tour comes first, to see that the system's clicks
-- reach the IDE on this machine; when they do not, that is noted and the
-- header is not clicked
on tour_inspector_tabs
   local tPI, tHeader, tNav, tHeight, tLeft, tTop, tIndex, tLabel, tX, tY, tShown, tFails
   if not tourClickWorks() then exit tour_inspector_tabs
   put tourInspect(tourSample("Push")) into tPI
   tourInspectorHeaderCheck tPI
   tourOnScreen tPI
   put the long id of widget "header_background" of group "background" of stack tPI into tHeader
   put the navData of tHeader into tNav
   put the height of tHeader into tHeight
   -- the screen's point of the header's top left
   put the left of stack tPI + the left of tHeader into tLeft
   put the top of stack tPI + the top of tHeader into tTop
   tourRecord "INFO inspector-tabs header" && the rect of tHeader && "of" && tPI && "at" && \
         the rect of stack tPI & ";" && the number of elements of tNav && "tabs, icons" && the showNavIcons of tHeader
   tourUnlockScreen "click the inspector's header"
   repeat with tIndex = 2 to min(5, the number of elements of tNav)
      put tNav[tIndex]["label"] into tLabel
      -- a tab is as wide as the header is high, after a padding of 0.225
      -- of that (paletteactions.lcb, calculateRects)
      put round(tLeft + tHeight * (0.225 + tIndex - 0.5)) into tX
      put round(tTop + tHeight * 0.55) into tY
      if tX > tLeft + the navBarRight of tHeader then
         exit repeat
      end if
      tourMoveMouse (tX - 3) & "," & (tY - 2)
      tourWait 200
      tourMoveMouse tX & "," & tY
      tourWait 1500
      tourClick tX, tY
      -- the section the click shows, waited for (a read 1.5 s after the
      -- click saw Effects for Icons on macOS 26, #340's run 41757813518:
      -- the step's 20-second watchdog took its screenshot inside that
      -- wait, and the click was handled after the read)
      put tourInspectorSectionAfterClick(tPI, tLabel, 6000) into tShown
      tourRecord "INFO inspector-tabs clicked" && tLabel && "at" && tX & "," & tY & ": shows" && tShown
      if tShown is not tLabel then
         put tLabel & ":" && tShown & "; " after tFails
      end if
   end repeat
   tourShotStack tPI, "05-inspector-tabs"
   tourMouseAway
   if tFails is not empty then
      throw "a click on a section's icon in the inspector's header did not show it (the icon: the section shown):" && \
            char 1 to -3 of tFails
   end if
end tour_inspector_tabs

-- The section the inspector pStack shows once it shows pSection, or after
-- pMilliseconds: what a click on pSection's icon in its header showed.
-- Waits a quarter second at a time, each time back through the event
-- loop, so a click handled late still counts, and counts the turns, not
-- the clock: a 20-second watchdog's screenshot inside one wait runs the
-- clock down without the click being handled (the 1.5 s read it replaces
-- saw "Icons: Effects" on macOS 26 so). A click that never shows its
-- section returns the one shown at the end, and the step fails
function tourInspectorSectionAfterClick pStack, pSection, pMilliseconds
   local tShown
   repeat (pMilliseconds div 250) times
      tourWait 250
      dispatch function "inspectorSectionGetName" to stack pStack
      put the result into tShown
      if tShown is pSection then exit repeat
   end repeat
   return tShown
end tourInspectorSectionAfterClick

-- Whether a click of tourClick reaches the IDE here: a button of a stack
-- of the tour, clicked in Run mode, must get its mouseUp. Notes it when not
function tourClickWorks
   local tStack, tDefault, tLoc, tWorks
   put "OXT Tour Click Check" into tStack
   if there is a stack tStack then delete stack tStack
   put the defaultStack into tDefault
   lock messages
   create stack tStack
   set the rect of stack tStack to (item 3 of the screenRect - 380) & ",160," & (item 3 of the screenRect - 80) & ",320"
   set the defaultStack to tStack
   create button "Click"
   set the rect of it to "60,50,240,100"
   set the script of it to "on mouseUp" & return & "   set the cTourClicked of me to true" & return & "end mouseUp"
   unlock messages
   go stack tStack
   choose browse tool
   tourWait 800
   tourUnlockScreen "click a button"
   put tourScreenLoc(the long id of button "Click" of card 1 of stack tStack, tStack) into tLoc
   tourMoveMouse tLoc
   tourWait 300
   tourClick item 1 of tLoc, item 2 of tLoc
   -- its mouseUp, waited for up to 6 s, a quarter second at a time (as
   -- tourInspectorSectionAfterClick): one handled late, after a watchdog
   -- took the wait, would leave the header unclicked without a failure
   repeat 24 times
      tourWait 250
      if the cTourClicked of button "Click" of card 1 of stack tStack is true then exit repeat
   end repeat
   put the cTourClicked of button "Click" of card 1 of stack tStack is true into tWorks
   choose pointer tool
   delete stack tStack
   set the defaultStack to tDefault
   if not tWorks then
      tourRecord "INFO inspector-tabs: a click of the system's at" && tLoc && "did not reach a button there, so the inspector's header is not clicked"
   end if
   return tWorks
end tourClickWorks

-- A click of the system's left mouse button at the point pX,pY of the
-- screen, as a user's: CGEventPost on macOS, xdotool on Linux, and
-- SetCursorPos and mouse_event on Windows (PowerShell). The engine waits
-- on the command and handles the click once it is back. On Windows the
-- command's console window is hidden: shell opens one in front unless the
-- hideConsoleWindows is true, and on the CI runner's screen of 1024 by 768
-- the click at the check's button, most likely in that window, never
-- reached the IDE (rc.6.4's release tour)
command tourClick pX, pY
   local tCommand, tScript, tHide
   switch the platform
      case "MacOS"
         put "osascript -l JavaScript -e 'ObjC.import(" & quote & "CoreGraphics" & quote & "); " & \
               "function post(t) { var e = $.CGEventCreateMouseEvent(null, t, {x: " & pX & ", y: " & pY & "}, 0); " & \
               "$.CGEventSetIntegerValueField(e, 1, 1); $.CGEventPost(0, e); } " & \
               "post(1); delay(0.08); post(2);'" into tCommand
         break
      case "Win32"
         put "Add-Type -Namespace OxtTour -Name Mouse -MemberDefinition '" & \
               "[DllImport(" & quote & "user32.dll" & quote & ")] public static extern bool SetCursorPos(int x, int y); " & \
               "[DllImport(" & quote & "user32.dll" & quote & ")] public static extern void mouse_event(int f, int x, int y, int d, int e);'" & return & \
               "[OxtTour.Mouse]::SetCursorPos(" & pX & ", " & pY & ") | Out-Null" & return & \
               "[OxtTour.Mouse]::mouse_event(2, 0, 0, 0, 0)" & return & \
               "Start-Sleep -Milliseconds 80" & return & \
               "[OxtTour.Mouse]::mouse_event(4, 0, 0, 0, 0)" into tScript
         -- (encoded, as cmd.exe would take its quotes apart)
         put base64Encode(textEncode(tScript, "UTF-16LE")) into tScript
         replace return with empty in tScript
         put "powershell -NoProfile -NonInteractive -EncodedCommand" && tScript into tCommand
         break
      default
         put "xdotool mousemove" && pX && pY && "click 1" into tCommand
         break
   end switch
   if the platform is "Win32" then
      put the hideConsoleWindows into tHide
      set the hideConsoleWindows to true
   end if
   get shell(tCommand)
   if the platform is "Win32" then set the hideConsoleWindows to tHide
   if it is not empty then
      tourRecord "INFO click at" && pX & "," & pY & ":" && tourJoin(it)
   end if
end tourClick

on tour_inspector_text
   local tPI
   put tourInspect(tourSample("Text")) into tPI
   get tourInspectorSection(tPI, "Text")
   tourShotStack tPI, "06-inspector-field-text"
end tour_inspector_text

-- A field's Scrollbar width in the inspector offers 12 and Standard. The
-- engine takes 16 and 20 as one width, the look's standard, which a field
-- opened with either gets: offered both, on macOS (rc.6.4)
-- and on Windows 20 went back to 16, and on Linux both gave the GTK
-- theme's width or stuck until the stack was opened again. 12 must set
-- 12, and Standard the width the sample's list field opened with (16 on
-- macOS and Windows, the theme's on Linux), from 12 and from 16 and 20 set
-- by a script, and on a field with no scrollbar the look's 16 (20 in the
-- Motif and Macintosh looks), which a field takes as the standard width
-- when it shows one
on tour_inspector_scrollbar
   local tField, tStandard, tMarker, tPI, tEditor, tMenu, tFails, tFrom
   put tourSample("List") into tField
   put the scrollbarWidth of tField into tStandard
   if the lookAndFeel is "Motif" or the lookAndFeel is "Macintosh" then
      put 20 into tMarker
   else
      put 16 into tMarker
   end if
   tourRecord "INFO inspector-scrollbar the list field opened with" && tStandard && "in the look" && the lookAndFeel
   put tourInspect(tField) into tPI
   get tourInspectorSection(tPI, "Basic")
   put tourInspectorEditor(tPI, "scrollbarWidth") into tEditor
   if tEditor is empty then throw "the field's inspector has no Scrollbar width"
   put the text of button "pulldown" of tEditor into tMenu
   tourRecord "INFO inspector-scrollbar menu" && tourJoin(tMenu)
   if tMenu is not ("12" & return & "Standard") then
      put "the menu is" && tourJoin(tMenu) & return after tFails
   end if
   put tourSbPick(tEditor, tField, 1, 12, "12") after tFails
   put tourSbPick(tEditor, tField, 2, tStandard, "Standard from 12") after tFails
   repeat for each item tFrom in "16,20"
      set the scrollbarWidth of tField to 12
      set the scrollbarWidth of tField to tFrom
      put tourSbPick(tEditor, tField, 2, tStandard, "Standard from" && the scrollbarWidth of tField) after tFails
   end repeat
   tourShotStack tPI, "06b-inspector-field-scrollbar"
   put tourSample("Text") into tField
   put tourInspect(tField) into tPI
   get tourInspectorSection(tPI, "Basic")
   put tourInspectorEditor(tPI, "scrollbarWidth") into tEditor
   if tEditor is empty then throw "the inspector of a field with no scrollbar has no Scrollbar width"
   put tourSbPick(tEditor, tField, 1, 12, "12, no scrollbar") after tFails
   put tourSbPick(tEditor, tField, 2, tMarker, "Standard, no scrollbar") after tFails
   tourCloseInspectors
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_inspector_scrollbar

-- Chooses the item pItem of the Scrollbar width menu of the inspector's
-- editor pEditor as a click on it does: the menu's label becomes the item,
-- then the menu gets menuPick (OXTButton::mup; setting its menuHistory sends
-- menuPick before it changes the label, which the editor reads); empty if
-- the field pField then has the width pWant, else a line naming pWhat with
-- what it has. It first waits, as a person would, until the inspector
-- shows the field's width: an editor ignores a pick of the value it holds
-- (revInspectorEditorBehavior's editorValue), and it learns of a width a
-- script set only when the inspector refreshes, so on CI's Linux ARM
-- runner Standard picked straight after a script set 20 was ignored
function tourSbPick pEditor, pField, pItem, pWant, pWhat
   local tMenu, tGot
   repeat 30 times
      if the editorValue of pEditor is the scrollbarWidth of pField then exit repeat
      tourWait 100
   end repeat
   put the long id of button "pulldown" of pEditor into tMenu
   set the label of tMenu to line pItem of the text of tMenu
   dispatch "menuPick" to tMenu with line pItem of the text of tMenu
   tourWait 300
   put the scrollbarWidth of pField into tGot
   tourRecord "INFO inspector-scrollbar" && pWhat & ":" && tGot && "(shown" && the label of button "pulldown" of pEditor & ")"
   if tGot is pWant then return empty
   return pWhat && "gave" && tGot & ", not" && pWant & return
end tourSbPick

-- An image's ID in the inspector is a number, without the icon chooser:
-- a picture chosen there became the image's ID, so the image was given a
-- new ID and showed nothing (rc.6.4)
on tour_inspector_image_id
   local tDefault, tImage, tPI, tEditor, tFails
   get tourSampleStack()
   put the defaultStack into tDefault
   set the defaultStack to kSample
   lock messages
   create image "Picture"
   set the rect of it to "460,20,500,60"
   put the long id of it into tImage
   unlock messages
   set the defaultStack to tDefault
   put tourInspect(tImage) into tPI
   get tourInspectorSection(tPI, "Basic")
   put tourInspectorEditor(tPI, "id") into tEditor
   if tEditor is empty then throw "the image's inspector has no ID"
   tourRecord "INFO inspector-image-id the row shows" && quote & field 1 of tEditor & quote && \
         "for the image's ID" && the short id of tImage & "; an icon chooser:" && (there is a button "icon" of tEditor)
   if there is a button "icon" of tEditor then put "the ID has the icon chooser" & return after tFails
   if field 1 of tEditor is not the short id of tImage then
      put "the ID shows" && field 1 of tEditor & ", not" && the short id of tImage & return after tFails
   end if
   tourShotStack tPI, "06c-inspector-image-id"
   tourCloseInspectors
   lock messages
   delete image "Picture" of card 1 of stack kSample
   unlock messages
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_inspector_image_id

-- A button's Gravity in the Icons section of the inspector (its
-- iconGravity) reads Default for the empty value, which the menu showed
-- as a blank line (openxtalk.org p=25419): Default comes first
-- in the menu, before the values as they are, and the menu shows it for
-- the empty iconGravity. A pick of topLeft sets topLeft and shows it, and
-- a pick of Default sets the property empty again and shows Default. Two
-- buttons whose gravities differ (left and top) show nothing, as before
on tour_inspector_gravity
   local tButton, tOther, tPI, tEditor, tMenu, tWant, tFails
   put tourSample("Push") into tButton
   set the iconGravity of tButton to empty
   put tourInspect(tButton) into tPI
   get tourInspectorSection(tPI, "Icons")
   put tourInspectorEditor(tPI, "iconGravity") into tEditor
   if tEditor is empty then throw "the button's inspector has no Gravity"
   put the long id of button "pulldown" of tEditor into tMenu
   tourRecord "INFO inspector-gravity menu" && quote & tourJoin(the text of tMenu) & quote && \
         "showing" && quote & the label of tMenu & quote && "for the empty iconGravity"
   put "Default,left,top,right,bottom,topLeft,topRight,bottomLeft,bottomRight,center,resize" into tWant
   replace comma with return in tWant
   if the text of tMenu is not tWant then
      put "the menu is" && quote & tourJoin(the text of tMenu) & quote & return after tFails
   end if
   if the label of tMenu is not "Default" then
      put "the empty iconGravity shows" && quote & the label of tMenu & quote & ", not Default" & return after tFails
   end if
   tourShotStack tPI, "06d-inspector-button-gravity"
   put tourGravityPick(tEditor, tButton, "topLeft", "topLeft") after tFails
   put tourGravityPick(tEditor, tButton, "Default", empty) after tFails
   -- Two buttons whose gravities differ: the inspector gives the editor no
   -- value of theirs, and its menu shows nothing, as before, not Default
   put tourSample("Off") into tOther
   set the iconGravity of tButton to "left"
   set the iconGravity of tOther to "top"
   put tourInspect(tButton & return & tOther) into tPI
   get tourInspectorSection(tPI, "Icons")
   put tourInspectorEditor(tPI, "iconGravity") into tEditor
   if tEditor is empty then
      put "the two buttons' inspector has no Gravity" & return after tFails
   else
      put the label of button "pulldown" of tEditor into tWant
      tourRecord "INFO inspector-gravity two buttons, left and top: showing" && quote & tWant & quote
      if tWant is not empty then
         put "two buttons with different gravities show" && quote & tWant & quote & ", not nothing" & return after tFails
      end if
   end if
   tourCloseInspectors
   set the iconGravity of tButton to empty
   set the iconGravity of tOther to empty
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_inspector_gravity

-- Chooses the item pItem of the Gravity menu of the inspector's editor
-- pEditor as a click on it does (as tourSbPick does), once the inspector
-- shows the button pButton's iconGravity; empty if the button then has
-- the iconGravity pWant and the menu shows pItem, else a line saying what
-- it has and shows
function tourGravityPick pEditor, pButton, pItem, pWant
   local tMenu, tLine, tGot
   repeat 30 times
      if the editorValue of pEditor is the iconGravity of pButton then exit repeat
      tourWait 100
   end repeat
   put the long id of button "pulldown" of pEditor into tMenu
   set the wholeMatches to true
   put lineOffset(pItem, the text of tMenu) into tLine
   if tLine is 0 or line tLine of the text of tMenu is not pItem then
      return "the menu has no" && pItem & return
   end if
   set the label of tMenu to line tLine of the text of tMenu
   dispatch "menuPick" to tMenu with line tLine of the text of tMenu
   tourWait 300
   put the iconGravity of pButton into tGot
   tourRecord "INFO inspector-gravity" && pItem & ": iconGravity" && quote & tGot & quote && \
         "(shown" && quote & the label of tMenu & quote & ")"
   if tGot is not pWant then
      return pItem && "gave the iconGravity" && quote & tGot & quote & ", not" && quote & pWant & quote & return
   end if
   if the label of tMenu is not pItem then
      return pItem && "set" && quote & tGot & quote && "and shows" && quote & the label of tMenu & quote & return
   end if
   return empty
end tourGravityPick

-- An imported HyperCard stack's controls (OpenXTalkPaul, openxtalk.org
-- p=25462). In a stack whose hcAddressing is true, as File > Import Stack
-- makes it, the engine names a control as HyperCard did: card button id
-- 1003 of card id 1002 of stack "S", or bkgnd field id 1009 of group id
-- 1010 of ... for a background's. The IDE took the first word for the
-- type, so the Inspector of a card button showed a card's properties, its
-- right-click menu was the card's (no Launch Editor for an image, no Lock
-- Text for a field), and a background's control had a menu of nothing of
-- its own. Each control, a card's and a background's, has its own type
-- now (revIDETypeOfObject, and ideObjectTypeFromObject as in a stack whose
-- hcAddressing is false), its own right-click menu
-- (revMenubarSetContextMenu, as revMenubarPopupContextualMenu calls it
-- with that type), and the card button its Icons section in the
-- Inspector. A card named like a control ("field") stays a card
on tour_inspector_hypercard
   local tDefault, tStack, tObjects, i, tLine, tRef, tLong, tGot, tMenuBar, tMenu, tButton, tPI, tFails
   get tourSampleStack()
   put "OXT Tour HyperCard" into tStack
   put revIDEPaletteToStackName("menubar") into tMenuBar
   put the defaultStack into tDefault
   lock screen
   lock messages
   if there is a stack tStack then delete stack tStack
   create stack tStack
   set the rect of stack tStack to "240,160,640,420"
   set the defaultStack to tStack
   set the name of card 1 of stack tStack to "field"
   create button "B"
   set the rect of it to "20,20,120,46"
   create field "F"
   set the rect of it to "20,60,220,120"
   create image "Pic"
   set the rect of it to "240,20,280,60"
   create image "BgPic"
   set the rect of it to "240,140,280,180"
   create field "BgF"
   set the rect of it to "20,140,220,200"
   group image "BgPic" and field "BgF"
   set the backgroundBehavior of group 1 of card 1 of stack tStack to true
   -- each object's long id, type and type for the Inspector before the
   -- stack takes HyperCard's names
   put (the long id of button "B") & tab & "button" & return & \
         (the long id of field "F") & tab & "field" & return & \
         (the long id of image "Pic") & tab & "image" & return & \
         (the long id of image "BgPic") & tab & "image" & return & \
         (the long id of field "BgF") & tab & "field" & return & \
         (the long id of group 1 of card 1 of stack tStack) & tab & "group" & return & \
         (the long id of card 1 of stack tStack) & tab & "card" & return & \
         (the long id of stack tStack) & tab & "stack" into tObjects
   set the itemDelimiter to tab
   repeat with i = 1 to the number of lines of tObjects
      put item 1 of line i of tObjects into tLong
      put tab & ideObjectTypeFromObject(tLong) after line i of tObjects
   end repeat
   set the hcAddressing of stack tStack to true
   unlock messages
   unlock screen
   set the defaultStack to tDefault
   go stack tStack
   tourWait 300
   set the wholeMatches to true
   repeat for each line tLine in tObjects
      -- the object as the engine names it now (a field with no card
      -- before it is a background's)
      put item 1 of tLine into tRef
      if item 2 of tLine is "field" and " of group " is not in tRef then put "card " before tRef
      put the long id of tRef into tLong
      if item 2 of tLine is "button" then put tLong into tButton
      tourRecord "INFO inspector-hypercard" && item 2 of tLine & ":" && tLong
      if item 2 of tLine is among the words of "button field image" and word 1 of tLong is not among the words of "card bkgnd" then
         put "the engine names the" && item 2 of tLine && word 1 to 3 of tLong & ", not as HyperCard did" & return after tFails
      end if
      put revIDETypeOfObject(tLong) into tGot
      if tGot is not item 2 of tLine then
         put "the type of" && word 1 to 4 of tLong && "is" && quote & tGot & quote & return after tFails
      end if
      put the name of tLong into tRef
      put revIDETypeOfObject(tRef) into tGot
      if tGot is not item 2 of tLine then
         put "the type of" && tRef && "is" && quote & tGot & quote & return after tFails
      end if
      put ideObjectTypeFromObject(tLong) into tGot
      if tGot is not item 3 of tLine then
         put "the Inspector takes" && word 1 to 4 of tLong && "for" && tGot & ", not" && item 3 of tLine & return after tFails
      end if
      -- its right-click menu: a control's has a Card submenu, where the
      -- card's own has New Card
      if item 2 of tLine is among the words of "button field image" then
         dispatch "revMenubarSetContextMenu" to stack tMenuBar with revIDETypeOfObject(the name of tLong), tLong
         put the text of button "context" of stack tMenuBar into tMenu
         tourRecord "INFO inspector-hypercard" && word 1 to 4 of tLong && "menu" && quote & tourJoin(line 1 to 12 of tMenu) & quote
         if lineOffset("Card", tMenu) is 0 then
            put "the menu of" && word 1 to 4 of tLong && "is not a control's (no Card submenu)" & return after tFails
         end if
         if item 2 of tLine is "image" and "Launch Editor" is not among the lines of tMenu then
            put "the menu of" && word 1 to 4 of tLong && "has no Launch Editor" & return after tFails
         end if
         if item 2 of tLine is "field" and "!nLock Text" is not among the lines of tMenu \
               and "!cLock Text" is not among the lines of tMenu then
            put "the menu of" && word 1 to 4 of tLong && "has no Lock Text" & return after tFails
         end if
      end if
   end repeat
   set the wholeMatches to false
   set the itemDelimiter to comma
   -- the card button's Inspector shows a button's sections
   put tourInspect(tButton) into tPI
   put tourInspectorSection(tPI, "Icons") into tGot
   if tGot is not "Icons" then
      put "the Inspector of the card button shows" && quote & tGot & quote & ", not its Icons section" & return after tFails
   end if
   tourShotStack tPI, "06e-inspector-hypercard-button"
   tourCloseInspectors
   lock messages
   delete stack tStack
   unlock messages
   set the defaultStack to tDefault
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_inspector_hypercard

-- File > Import Stack > HyperCard Stack... with a disk image, after the
-- file dialog (revIDEActionImportHyperCardStack calls
-- revIDEImportHyperCardFromDiskImage with the file chosen): the list of
-- the image's stacks opens as a modal dialog, shown, with its first stack
-- picked (where it opens is logged: the engine may place a modal dialog
-- over the window in front), and Import imports that stack,
-- opened and marked with where it came from. Up to 0.2.7-rc.6.5 the list
-- was made invisible and modal neither showed it nor waited for it, so
-- the import did nothing at all, on every platform (OpenXTalkPaul, #261).
-- The image is the DiskCopy 4.2 image of the IDE's tests
-- (tests/lcs-input-files/hypercard/forks), which ui_tour.py names in
-- OXT_TOUR_HYPERCARD_IMAGE. The import runs in a message of its own
-- (tourHyperCardImageImport), as a menu item's does: once the imported
-- stack has opened, the dynamic path would take the tour's own handlers
-- to its card, where they are not found. The list is looked at and
-- answered from a timer (tourHyperCardImageAnswer), which runs in the
-- modal dialog's own wait: a wait of this step's would go on only once
-- the dialog had closed
local sHciDone, sHciResult, sHciSeen, sHciShotDone, sHciShotError

on tour_hypercard_disk_image
   local tImage, tChosen, tName, tStack, tFails, tSet
   put $OXT_TOUR_HYPERCARD_IMAGE into tImage
   if tImage is empty or there is not a file tImage then
      throw "no disk image at" && quote & tImage & quote && "(OXT_TOUR_HYPERCARD_IMAGE)"
   end if
   put false into sHciDone
   put empty into sHciResult
   put empty into sHciSeen
   send "tourHyperCardImageImport" && quote & tImage & quote to me in 0 milliseconds
   send "tourHyperCardImageAnswer 0" to me in 500 milliseconds
   repeat 160 times
      if sHciDone is true then exit repeat
      tourWait 250
   end repeat
   if sHciDone is not true then throw "the import did not end in 40 s"
   if sHciSeen["mode"] is empty then
      throw "the import ended without the list of stacks (result" && quote & tourJoin(sHciResult) & quote & ")"
   end if
   tourRecord "INFO hypercard-disk-image list: mode" && sHciSeen["mode"] && "loc" && sHciSeen["loc"] && \
         "screenLoc" && sHciSeen["screenLoc"] && "picked line" && sHciSeen["hilitedLine"] && \
         "title" && quote & sHciSeen["title"] & quote
   tourRecord "INFO hypercard-disk-image stacks:" && tourJoin(sHciSeen["list"])
   if sHciSeen["shot"] is not empty then tourRecord "INFO hypercard-disk-image list snapshot:" && tourJoin(sHciSeen["shot"])
   if sHciSeen["mode"] is not 5 then
      put "the list was open in mode" && sHciSeen["mode"] & ", not as a modal dialog (5)" & return after tFails
   end if
   if sHciSeen["visible"] is not true then put "the list was not shown" & return after tFails
   if sHciSeen["hilitedLine"] is not 1 then
      put "the list's picked line was" && quote & sHciSeen["hilitedLine"] & quote & ", not its first" & return after tFails
   end if
   put line 1 of sHciSeen["list"] into tChosen
   tourRecord "INFO hypercard-disk-image imported" && quote & tChosen & quote & ", result" && quote & tourJoin(sHciResult) & quote
   if sHciResult is not empty then put "the import's result is" && quote & tourJoin(sHciResult) & quote & return after tFails
   if there is a stack "revHyperCardImageChooser" then put "the list is still there" & return after tFails
   set the itemDelimiter to colon
   put the last item of tChosen into tName
   set the itemDelimiter to comma
   if tName is empty or there is not a stack tName then
      throw "failed:" && tourJoin(tFails & "no stack" && quote & tName & quote && "was imported (open:" && tourJoin(the openStacks) & ")")
   end if
   put the long id of stack tName into tStack
   if the mode of tStack is 0 then put "the imported stack" && tName && "is not open" & return after tFails
   -- the custom property set uHyperCard (revIDEImportHyperCardStack)
   put the customProperties["uHyperCard"] of tStack into tSet
   if tSet["image"] is not tImage then
      put "the imported stack's image is" && quote & tSet["image"] & quote & return after tFails
   end if
   if tSet["imagepath"] is not tChosen then
      put "the imported stack's path on the image is" && quote & tSet["imagepath"] & quote & return after tFails
   end if
   -- The snapshot of the imported stack is taken in a message of its own
   -- (tourHyperCardImageShot), waited for at most 20 s: on Windows
   -- (0.2.7-rc.6.15, the pull request's first run) the step went no
   -- further once it had unlocked the screen for it, with an empty error,
   -- until the job's 900 s ran out, and every step after it was lost. A
   -- snapshot that does not end is a failure of this step, and the stack
   -- is deleted all the same
   -- The import keeps HyperCard's dynamic path (the dynamicPaths of the
   -- stack): once its window comes to the front, as unlocking the screen
   -- for the snapshot brought it on Windows, a handler's call of another
   -- goes to the stack's card, not to the caller's own script, and the
   -- tour's tourWait was not found ("can't find handler", 0.2.7-rc.6.15,
   -- #377's second run). The snapshot is the tour's, not the import's: the
   -- path is turned off for it, after the checks above
   tourRecord "INFO hypercard-disk-image: the dynamicPaths of the imported stack" && the dynamicPaths of tStack
   set the dynamicPaths of tStack to false
   if the mode of tStack is not 0 and the visible of tStack then
      tourWait 500
      put false into sHciShotDone
      put empty into sHciShotError
      tourRecord "INFO hypercard-disk-image: the snapshot of the imported stack"
      send "tourHyperCardImageShot" && quote & tName & quote to me in 0 milliseconds
      repeat 80 times
         if sHciShotDone is true then exit repeat
         tourWait 250
      end repeat
      if sHciShotDone is not true then
         put "the snapshot of the imported stack did not end in 20 s" & return after tFails
      else if sHciShotError is not empty then
         put "the snapshot of the imported stack:" && tourJoin(sHciShotError) & return after tFails
      end if
   end if
   tourRecord "INFO hypercard-disk-image: the imported stack deleted"
   lock messages
   if there is a stack tName then delete stack tName
   unlock messages
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_hypercard_disk_image

-- The imported stack's snapshot, in a message of its own (see above)
on tourHyperCardImageShot pName
   local tError
   try
      tourShotStack pName, "06g-hypercard-disk-image-stack"
   catch tError
      put tError into sHciShotError
   end try
   put true into sHciShotDone
end tourHyperCardImageShot

-- The import, in a message of its own, as File > Import Stack's: a
-- handler of the tour's that finds the IDE's command through the message
-- path, then notes how it ended
on tourHyperCardImageImport pImage
   revIDEImportHyperCardFromDiskImage pImage
   put the result into sHciResult
   put true into sHciDone
end tourHyperCardImageImport

-- The list of stacks, once it is open: how it is open, a snapshot, then
-- Import, as a person clicks it. Tried every 250 ms for 10 s
on tourHyperCardImageAnswer pTries
   local tChooser, tError
   put "revHyperCardImageChooser" into tChooser
   if sHciDone is true then exit tourHyperCardImageAnswer
   if there is not a stack tChooser or the mode of stack tChooser is 0 then
      if pTries < 40 then send "tourHyperCardImageAnswer" && pTries + 1 to me in 250 milliseconds
      exit tourHyperCardImageAnswer
   end if
   put the mode of stack tChooser into sHciSeen["mode"]
   put the visible of stack tChooser into sHciSeen["visible"]
   put the loc of stack tChooser into sHciSeen["loc"]
   put the screenLoc into sHciSeen["screenLoc"]
   put the title of stack tChooser into sHciSeen["title"]
   put the hilitedLine of field "List" of stack tChooser into sHciSeen["hilitedLine"]
   put field "List" of stack tChooser into sHciSeen["list"]
   try
      tourShotStack tChooser, "06f-hypercard-disk-image-list"
   catch tError
      put tError into sHciSeen["shot"]
   end try
   send "mouseUp" to button "Import" of stack tChooser
end tourHyperCardImageAnswer

-- Launch Editor (an image's right-click menu, and revEditImage pImages
-- from a script) exports each image to a temporary file named after its
-- number, waits while the editor changes it, and on Update reads it back.
-- In a stack whose hcAddressing is true a card's image and a background's
-- can have one number, and both went to one temp<N>.png: Update gave the
-- first the second's picture and emptied the second. Each has its own file
-- now (temp<N>.png for the first, as before). Here a card image and a
-- background image of number 1 go to Launch Editor together, an editor
-- that does nothing (/bin/true) "edits" them by the tour writing a picture
-- of its own into each file, and after Update each image must show the
-- picture written into its own file. Linux only (an editor that does
-- nothing; the code is the same on every platform)
constant kTourEditStack = "OXT Tour Edit Image"
local sTourEditFiles, sTourEditImages, sTourEditFails, sTourEditFolder, sTourEditDone
on tour_edit_image_numbers
   local tDefault, tFolder, tOldFolder, tOldEditor, tCardImage, tBgImage, tFile, tFails, tError, i, tGot, tWant
   if the platform is not "Linux" then
      tourRecord "INFO edit-image-numbers: not checked on" && the platform && "(an editor that does nothing is Linux's /bin/true here)"
      exit tour_edit_image_numbers
   end if
   put specialFolderPath("temporary") & "/oxt_tour_edit_image" into tFolder
   if there is a folder tFolder then tourEditClearFolder tFolder
   else create folder tFolder
   put the defaultStack into tDefault
   lock screen
   lock messages
   if there is a stack kTourEditStack then delete stack kTourEditStack
   create stack kTourEditStack
   set the rect of stack kTourEditStack to "240,160,560,400"
   set the defaultStack to kTourEditStack
   create image "Pic"
   set the rect of it to "20,20,36,36"
   create image "BgPic"
   set the rect of it to "60,20,76,36"
   group image "BgPic"
   set the backgroundBehavior of group 1 of card 1 of stack kTourEditStack to true
   tourEditFill the long id of image "Pic", "200,0,0"
   tourEditFill the long id of image "BgPic", "0,0,200"
   set the hcAddressing of stack kTourEditStack to true
   unlock messages
   unlock screen
   set the defaultStack to tDefault
   put the long id of card image 1 of card 1 of stack kTourEditStack into tCardImage
   put the long id of bkgnd image 1 of card 1 of stack kTourEditStack into tBgImage
   tourRecord "INFO edit-image-numbers" && tCardImage && "number" && the number of tCardImage && "and" && tBgImage && "number" && the number of tBgImage
   if the number of tCardImage is not the number of tBgImage then
      throw "the two images do not have one number:" && the number of tCardImage && the number of tBgImage
   end if
   put revIDEGetPreference("cEditorPath") into tOldEditor
   put the directory into tOldFolder
   try
      revIDESetPreference "cEditorPath", "/bin/true"
      set the directory to tFolder
      put tCardImage & return & tBgImage into sTourEditImages
      put empty into sTourEditFiles
      put empty into sTourEditFails
      put tFolder into sTourEditFolder
      put false into sTourEditDone
      -- the dialog's own loop runs while it is open, so the editor's work
      -- and the click on Update come in a message sent into that loop
      send "tourEditAct 0" to me in 200 milliseconds
      send "tourEditLaunch" to me in 0 milliseconds
      repeat with i = 1 to 150
         wait 100 milliseconds with messages
         if sTourEditDone is true and not (there is a stack "Answer Dialog" and the mode of stack "Answer Dialog" is not 0) then exit repeat
      end repeat
      wait 300 milliseconds with messages
      put sTourEditFails after tFails
      if sTourEditDone is not true then put "Launch Editor asked nothing in 15 seconds" & return after tFails
      put tourEditFirstPixel(tCardImage) into tGot
      if tGot is not "0,200,0" then
         put "the card's image shows" && tGot && "after Update, not its own file's 0,200,0" & return after tFails
      end if
      put tourEditFirstPixel(tBgImage) into tGot
      if tGot is not "200,200,0" then
         put "the background's image shows" && quote & tGot & quote && "after Update, not its own file's 200,200,0" & return after tFails
      end if
      put files(tFolder) into tGot
      if tGot is not empty then
         put "temporary files left after Update:" && tourJoin(tGot) & return after tFails
      end if
   catch tError
      put "error:" && tourJoin(tError) & return after tFails
   end try
   tourCloseDialogs
   set the directory to tOldFolder
   revIDESetPreference "cEditorPath", tOldEditor
   tourEditClearFolder tFolder
   delete folder tFolder
   if there is a stack kTourEditStack then delete stack kTourEditStack
   if tFails is not empty then throw tourJoin(tFails)
end tour_edit_image_numbers

on tourEditLaunch
   revEditImage sTourEditImages
end tourEditLaunch

-- In the dialog's loop: the files Launch Editor made, the editor's work
-- (green into the first image's file, yellow into the second's if it has
-- one of its own), then Update
on tourEditAct pTries
   local tFile
   if not (there is a stack "Answer Dialog" and the mode of stack "Answer Dialog" is not 0) then
      if pTries < 50 then send "tourEditAct" && pTries + 1 to me in 200 milliseconds
      exit tourEditAct
   end if
   put files(sTourEditFolder) into sTourEditFiles
   sort lines of sTourEditFiles
   tourRecord "INFO edit-image-numbers temporary files:" && tourJoin(sTourEditFiles)
   if there is a file (sTourEditFolder & "/temp1.png") then
      tourEditPng sTourEditFolder & "/temp1.png", "0,200,0"
   else
      put "there is no temp1.png for the first image" & return after sTourEditFails
   end if
   if the number of lines of sTourEditFiles < 2 then
      put "the two images went to" && the number of lines of sTourEditFiles && "temporary file(s), not one each:" && tourJoin(sTourEditFiles) & return after sTourEditFails
   else
      repeat for each line tFile in sTourEditFiles
         if tFile is not "temp1.png" then tourEditPng sTourEditFolder & "/" & tFile, "200,200,0"
      end repeat
   end if
   put true into sTourEditDone
   send "mouseUp" to button "Update" of card 1 of stack "Answer Dialog"
end tourEditAct

command tourEditClearFolder pFolder
   local tFile
   repeat for each line tFile in files(pFolder)
      delete file (pFolder & "/" & tFile)
   end repeat
end tourEditClearFolder

-- A 16 x 16 picture of one colour, in an image or a PNG file
command tourEditFill pImage, pRGB
   local tData, i
   repeat 16 * 16 times
      put numToByte(255) & numToByte(item 1 of pRGB) & numToByte(item 2 of pRGB) & numToByte(item 3 of pRGB) after tData
   end repeat
   set the width of pImage to 16
   set the height of pImage to 16
   set the imageData of pImage to tData
end tourEditFill

command tourEditPng pFile, pRGB
   lock screen
   create invisible image "oxt_tour_edit_png" in card 1 of stack "oxt_ui_tour"
   tourEditFill the long id of it, pRGB
   export image "oxt_tour_edit_png" of card 1 of stack "oxt_ui_tour" to file pFile as png
   delete image "oxt_tour_edit_png" of card 1 of stack "oxt_ui_tour"
   unlock screen
end tourEditPng

function tourEditFirstPixel pImage
   local tData
   put the imageData of pImage into tData
   if tData is empty then return "empty"
   return byteToNum(byte 2 of tData) & "," & byteToNum(byte 3 of tData) & "," & byteToNum(byte 4 of tData)
end tourEditFirstPixel

on tour_inspector_graphic
   local tPI
   put tourInspect(tourSample("Box")) into tPI
   get tourInspectorSection(tPI, "Colors")
   tourShotStack tPI, "07-inspector-graphic-colors"
end tour_inspector_graphic

-- A horizontal line and a vertical one, each one pixel wide, dragged
-- across by a handle with the Pointer tool, as a person squashes one:
-- the line keeps room for its stroke and is still drawn. The rect of
-- such a line is as thick as its stroke, and a drag of the bottom handle
-- over the top one gave it no height at all: the rect clipped the stroke
-- away and the line could no longer be seen or clicked (micmac,
-- openxtalk.org p=27021; OXTControl::end). Then the same with the
-- centered on (resizing from the middle), for a line 20 pixels thick and
-- a button, the handle dragged past the middle in one move: the height
-- went below nothing and wrapped round to about 65,500 pixels
-- (OXTControl::continuesize); now the control closes up at its middle,
-- and the line keeps its stroke there.
on tour_graphic_line_thin
   local tStack, tDefault, tLine, tRect, tMid, tError, tShot, tCentered, tCentre
   put "OXT Tour Lines" into tStack
   put the defaultStack into tDefault
   lock messages
   create stack tStack
   set the rect of stack tStack to "300,200,700,500"
   set the defaultStack to tStack
   -- (black on white in either appearance, for tourLineDrawn)
   set the backgroundColor of stack tStack to "255,255,255"
   set the style of the templateGraphic to "line"
   set the foregroundColor of the templateGraphic to "0,0,0"
   set the lineSize of the templateGraphic to 1
   create graphic "Across"
   set the points of it to "60,100" & return & "300,100"
   create graphic "Down"
   set the points of it to "340,40" & return & "340,260"
   set the lineSize of the templateGraphic to 20
   create graphic "Thick"
   set the points of it to "60,200" & return & "300,200"
   reset the templateGraphic
   create button "Middle"
   set the rect of it to "60,240,200,270"
   unlock messages
   go stack tStack
   put the centered into tCentered
   try
      choose pointer tool
      -- the horizontal one: its bottom handle dragged up past its top
      put the long id of graphic "Across" of card 1 of stack tStack into tLine
      select tLine
      put the rect of tLine into tRect
      put (item 1 of tRect + item 3 of tRect) div 2 into tMid
      drag from tMid, item 4 of tRect to tMid, item 2 of tRect - 6
      tourWait 300
      tourRecord "INFO graphic-line-thin: across" && tRect && "->" && the rect of tLine && "points" && tourJoin(the points of tLine)
      if the height of tLine < 2 then throw "a line squashed by its handle is" && the height of tLine && "pixels high, " & the rect of tLine & ": its stroke is clipped away"
      -- the vertical one: its right handle dragged left past its left
      put the long id of graphic "Down" of card 1 of stack tStack into tLine
      select tLine
      put the rect of tLine into tRect
      put (item 2 of tRect + item 4 of tRect) div 2 into tMid
      drag from item 3 of tRect, tMid to item 1 of tRect - 6, tMid
      tourWait 300
      tourRecord "INFO graphic-line-thin: down" && tRect && "->" && the rect of tLine && "points" && tourJoin(the points of tLine)
      if the width of tLine < 2 then throw "a line squashed by its handle is" && the width of tLine && "pixels wide, " & the rect of tLine & ": its stroke is clipped away"
      -- with the centered on, the thick line's bottom handle dragged past
      -- its middle in one move: no taller than it was, about the same
      -- middle, and its stroke kept
      set the centered to true
      put the long id of graphic "Thick" of card 1 of stack tStack into tLine
      select tLine
      put the rect of tLine into tRect
      put (item 1 of tRect + item 3 of tRect) div 2 into tMid
      put (item 2 of tRect + item 4 of tRect) div 2 into tCentre
      drag from tMid, item 4 of tRect to tMid, item 2 of tRect - 6
      tourWait 300
      tourRecord "INFO graphic-line-thin: thick, centered" && tRect && "->" && the rect of tLine && "points" && tourJoin(the points of tLine)
      if the height of tLine > item 4 of tRect - item 2 of tRect then throw "a line resized from its middle past it is" && the height of tLine && "pixels high, " & the rect of tLine & ", from" && tRect
      if the height of tLine < 20 then throw "a 20-pixel line resized from its middle past it is" && the height of tLine && "pixels high, " & the rect of tLine & ": its stroke is clipped"
      if abs((item 2 of the rect of tLine + item 4 of the rect of tLine) div 2 - tCentre) > 2 then throw "a line resized from its middle moved its middle from" && tCentre & ":" && the rect of tLine
      -- and a button, which keeps no stroke: closed up at its middle
      put the long id of button "Middle" of card 1 of stack tStack into tLine
      select tLine
      put the rect of tLine into tRect
      put (item 1 of tRect + item 3 of tRect) div 2 into tMid
      put (item 2 of tRect + item 4 of tRect) div 2 into tCentre
      drag from tMid, item 4 of tRect to tMid, item 2 of tRect - 6
      tourWait 300
      tourRecord "INFO graphic-line-thin: button, centered" && tRect && "->" && the rect of tLine
      if the height of tLine > item 4 of tRect - item 2 of tRect then throw "a button resized from its middle past it is" && the height of tLine && "pixels high, " & the rect of tLine & ", from" && tRect
      if abs((item 2 of the rect of tLine + item 4 of the rect of tLine) div 2 - tCentre) > 2 then throw "a button resized from its middle moved its middle from" && tCentre & ":" && the rect of tLine
      set the centered to tCentered
      -- each line still drawn: a dark pixel inside its rect
      select empty
      tourWait 300
      repeat for each item tShot in "Across,Down,Thick"
         if not tourLineDrawn(the long id of graphic tShot of card 1 of stack tStack, tStack) then
            throw "the line" && quote & tShot & quote && "squashed by its handle is not drawn: no dark pixel in its rect" && the rect of graphic tShot of card 1 of stack tStack
         end if
      end repeat
      tourShotStack tStack, "07-graphic-line-thin"
   catch tError
   end try
   set the centered to tCentered
   choose browse tool
   choose pointer tool
   delete stack tStack
   set the defaultStack to tDefault
   if tError is not empty then throw tError
end tour_graphic_line_thin

-- Whether some pixel of the card inside the rect of the graphic pObject
-- (of the stack pStack) is dark: a snapshot of the rect, read
function tourLineDrawn pObject, pStack
   local tRect, tData, tImage, tIndex, tFound
   put the rect of pObject into tRect
   put false into tFound
   -- (a rect with no width or height has nothing in it to draw)
   if item 3 of tRect <= item 1 of tRect or item 4 of tRect <= item 2 of tRect then
      return false
   end if
   lock messages
   export snapshot from rect tRect of card 1 of stack pStack to tData as PNG
   create image "OXT Tour Line Shot" in card 1 of stack pStack
   put the long id of it into tImage
   set the visible of tImage to false
   set the text of tImage to tData
   put the imageData of tImage into tData
   delete tImage
   unlock messages
   repeat with tIndex = 1 to the number of bytes of tData - 3 step 4
      if byteToNum(byte tIndex + 1 of tData) + byteToNum(byte tIndex + 2 of tData) + byteToNum(byte tIndex + 3 of tData) < 240 then
         put true into tFound
         exit repeat
      end if
   end repeat
   return tFound
end tourLineDrawn

-- The Fill gradient popup, opened as a click on its row of the Colors
-- section opens it, with the Inspector right of the Tools palette and the
-- sample at the right of the screen. It must be all on the screen, and
-- where the screen has room for it beside the Inspector off the graphic
-- (to the Inspector's right or left, or below or above it), it must cover
-- neither (richmond62 on rc.6.3: it opened on top of the graphic; here
-- rc.6.3 put it left of the Inspector, two thirds of it off the screen).
-- Then with the graphic over the whole screen, so that every place covers
-- it: to the Inspector's left, as before, where it fits there.
on tour_inspector_gradient
   local tSampleRect, tBox, tBoxRect, tPI, tScreen, tLeft, tPopRect, tPIRect, tRoom, tError
   put tourSample("Box") into tBox
   put the rect of stack kSample into tSampleRect
   put the rect of tBox into tBoxRect
   put tourInspect(tBox) into tPI
   get tourInspectorSection(tPI, "Colors")
   put the working screenRect into tScreen
   put item 1 of tScreen + 10 into tLeft
   if there is a stack "revTools" and the mode of stack "revTools" is not 0 and the visible of stack "revTools" then
      put max(tLeft, the right of stack "revTools" + 20) into tLeft
   end if
   set the topLeft of stack tPI to tLeft, item 2 of tScreen + 40
   set the topRight of stack kSample to item 3 of tScreen - 10, item 2 of tScreen + 40
   tourWait 500
   try
      put tourGradientPopup(tPI) into tPopRect
      put the rect of stack tPI into tPIRect
      put tourScreenRectOf(tBox) into tBoxRect
      put tourRoomBeside(tPIRect, tPopRect, tBoxRect, tScreen) into tRoom
      tourRecord "INFO inspector-gradient popup" && tPopRect && "inspector" && tPIRect && "graphic" && tBoxRect && \
            "screen" && tScreen && "room off the graphic:" && tourJoin(tRoom)
      tourShotScreen "07-inspector-gradient"
      tourCloseGradientPopup
      if not tourRectWithin(tPopRect, tScreen) then throw "the popup" && tPopRect && "is not all on the screen" && tScreen
      if tRoom is not empty then
         if tourRectsOverlap(tPopRect, tPIRect) then throw "the popup" && tPopRect && "covers the Inspector" && tPIRect
         if tourRectsOverlap(tPopRect, tBoxRect) then throw "the popup" && tPopRect && "covers the graphic" && tBoxRect
      end if
      -- every place covers the graphic: the Inspector's left, as before
      set the rect of stack kSample to tScreen
      set the rect of tBox to the rect of card 1 of stack kSample
      set the topLeft of stack tPI to item 1 of tScreen + 400, item 2 of tScreen + 40
      tourWait 500
      put tourGradientPopup(tPI) into tPopRect
      put the rect of stack tPI into tPIRect
      put tourRoomBeside(tPIRect, tPopRect, tourScreenRectOf(tBox), tScreen) into tRoom
      tourRecord "INFO inspector-gradient over the graphic: popup" && tPopRect && "inspector" && tPIRect && \
            "room off the graphic:" && tourJoin(tRoom)
      tourCloseGradientPopup
      if tRoom is not empty then throw "the graphic leaves room beside the Inspector:" && tourJoin(tRoom)
      if not tourRectWithin(tPopRect, tScreen) then throw "the popup" && tPopRect && "is not all on the screen" && tScreen
      if item 3 of tPopRect > item 1 of tPIRect then
         throw "with the graphic everywhere, the popup" && tPopRect && "is not left of the Inspector" && tPIRect
      end if
   catch tError
   end try
   tourCloseGradientPopup
   tourCloseInspectors
   set the rect of tBox to tBoxRect
   set the rect of stack kSample to tSampleRect
   if tError is not empty then throw tError
end tour_inspector_gradient

-- Opens the Fill gradient popup of the inspector pPI, as a click on its
-- row of the Colors section does, and returns the popup's rect once it has
-- placed itself (as it opens, and again a moment later)
function tourGradientPopup pPI
   local tRow, tEditor, i
   put the long id of group "Fill gradient" of group "inspector" of card 1 of stack pPI into tRow
   repeat with i = 1 to the number of groups of tRow
      if the editorProperty["property_name"] of group i of tRow is "fillGradient" then
         put the long id of group i of tRow into tEditor
         exit repeat
      end if
   end repeat
   if tEditor is empty then throw "no Fill gradient editor in the row"
   send "mouseUp 1" to tEditor
   if not tourWaitOpen("revPropertyPopup fillGradient", 3000) then throw "the Fill gradient popup did not open"
   tourWait 1000
   return the rect of stack "revPropertyPopup fillGradient"
end tourGradientPopup

command tourCloseGradientPopup
   if there is a stack "revPropertyPopup fillGradient" then
      close stack "revPropertyPopup fillGradient"
      tourWait 500
   end if
end tourCloseGradientPopup

-- The rect of the control pObj on the screen
function tourScreenRectOf pObj
   local tRect, tStack
   put the rect of pObj into tRect
   put revIDEStackOfObject(pObj) into tStack
   return item 1 of tRect + the left of tStack, item 2 of tRect + the top of tStack, \
         item 3 of tRect + the left of tStack, item 4 of tRect + the top of tStack
end tourScreenRectOf

-- Whether two rects share any point
function tourRectsOverlap pA, pB
   return item 1 of pA < item 3 of pB and item 1 of pB < item 3 of pA and \
         item 2 of pA < item 4 of pB and item 2 of pB < item 4 of pA
end tourRectsOverlap

-- Whether the rect pA is all inside pB
function tourRectWithin pA, pB
   return item 1 of pA >= item 1 of pB and item 2 of pA >= item 2 of pB and \
         item 3 of pA <= item 3 of pB and item 4 of pA <= item 4 of pB
end tourRectWithin

-- The places, of right, left, below and above, where a window the size of
-- pWindow fits on the screen pScreen 5 points from the rect pBeside (at
-- its top, or at its left, moved to stay on the screen) without covering
-- the rect pAvoid
function tourRoomBeside pBeside, pWindow, pAvoid, pScreen
   local tW, tH, tTop, tLeft, tPlace, tRect, tRoom
   put item 3 of pWindow - item 1 of pWindow into tW
   put item 4 of pWindow - item 2 of pWindow into tH
   put max(item 2 of pScreen, min(item 2 of pBeside, item 4 of pScreen - tH)) into tTop
   put max(item 1 of pScreen, min(item 1 of pBeside, item 3 of pScreen - tW)) into tLeft
   repeat for each item tPlace in "right,left,below,above"
      switch tPlace
         case "right"
            put item 3 of pBeside + 5, tTop, item 3 of pBeside + 5 + tW, tTop + tH into tRect
            break
         case "left"
            put item 1 of pBeside - 5 - tW, tTop, item 1 of pBeside - 5, tTop + tH into tRect
            break
         case "below"
            put tLeft, item 4 of pBeside + 5, tLeft + tW, item 4 of pBeside + 5 + tH into tRect
            break
         case "above"
            put tLeft, item 2 of pBeside - 5 - tH, tLeft + tW, item 2 of pBeside - 5 into tRect
            break
      end switch
      if tourRectWithin(tRect, pScreen) and not tourRectsOverlap(tRect, pAvoid) then
         put tPlace & return after tRoom
      end if
   end repeat
   return line 1 to -1 of tRoom
end tourRoomBeside

-- A widget colour whose default is a colour of its own (the header bar's
-- text colour, 0,0,0) can be cleared in the inspector, so that the widget
-- inherits its colour again, as a script can do (OpenXTalkPaul,
-- openxtalk.org p=25683): its editor offers Clear while it has a colour,
-- and Clear sets the property to empty. A colour editor whose default is
-- empty offers no Clear (Reset to default does it)
on tour_inspector_clear_colour
   local tWidget, tPI, tEditor, tFails, tError
   get tourSampleStack()
   go stack kSample
   set the defaultStack to kSample
   create widget "oxtTourHeader" as "com.livecode.widget.headerbar"
   put it into tWidget
   set the foregroundColor of tWidget to "200,0,0"
   try
      put tourInspect(tWidget) into tPI
      get tourInspectorSection(tPI, "Colors")
      put tourInspectorEditor(tPI, "foregroundColor") into tEditor
      if tEditor is empty then throw "the header bar's inspector has no Text color"
      repeat 30 times
         if the editorValue of tEditor is "200,0,0" then exit repeat
         tourWait 100
      end repeat
      if the editorCanClear of tEditor is not true then
         put "Text color (200,0,0, default 0,0,0) offers no Clear" & return after tFails
      end if
      -- as a pick of Clear in the editor's menu (editorPopupMenu's button)
      if there is not a button "inspectMenu" of tEditor then create button "inspectMenu" in tEditor
      dispatch "menuPick" to button "inspectMenu" of tEditor with "Clear (no colour of its own)"
      tourWait 500
      tourRecord "INFO inspector-clear-colour the header bar's foregroundColor after Clear:" && \
            quote & the foregroundColor of tWidget & quote
      if the foregroundColor of tWidget is not empty then
         put "Clear left the foregroundColor" && the foregroundColor of tWidget & return after tFails
      end if
   catch tError
      put tError & return after tFails
   end try
   tourCloseInspectors
   if exists(tWidget) then delete tWidget
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_inspector_clear_colour

-- A button's background colour given in the inspector and then taken
-- away with Reset to default (LittleNemo, openxtalk.org p=25968 and
-- p=25970: in the web IDE and the IDE on a Raspberry Pi, the colour stayed
-- until the window was closed). The swatch shows a colour picked in the
-- colour dialog at once, but Reset only sets the property: the swatch
-- shows it again when the engine tells the IDE that the property changed
-- (its property listener, propertyChanged, then the IDE's
-- idePropertyChanged). So: a colour given through the swatch, as the
-- colour dialog gives it, is on the button and on the screen; after Reset
-- the button has no colour of its own, the swatch no longer shows the
-- colour and the screen shows the button without it; and a colour a
-- script sets is shown by the swatch, and so is its removal
on tour_inspector_reset_colour
   local tButton, tPI, tEditor, tSwatch, tPoint, tCover, tPixel, tFails, tError
   put tourSample("Push") into tButton
   set the backgroundColor of tButton to empty
   try
      put tourInspect(tButton) into tPI
      get tourInspectorSection(tPI, "Colors")
      put tourInspectorEditor(tPI, "backgroundColor") into tEditor
      if tEditor is empty then throw "the button's inspector has no Background fill"
      put the long id of control 1 of tEditor into tSwatch
      -- a point of the button's face, clear of its label, with no other
      -- window over it (the inspector moved aside if it is), or none
      put tourScreenLoc(tButton, kSample) into tPoint
      put item 1 of tPoint - (the width of tButton div 2) + 10 into item 1 of tPoint
      if tourCoverAt(tPoint, kSample) is tPI then
         set the left of stack tPI to the right of stack kSample + 20
         tourWait 500
      end if
      put tourCoverAt(tPoint, kSample) into tCover
      if tCover is not empty then
         tourRecord "INFO inspector-reset-colour the screen not read: the window of" && tCover && "is over the button"
         put empty into tPoint
      else
         -- the screen unlocked before each read, as when the IDE is idle:
         -- the Inspector leaves it locked, and a locked screen showed the
         -- face the button had before (42,46,48 dark on Linux with
         -- 0,160,0 set)
         tourUnlockScreen "inspector-reset-colour"
         tourRecord "INFO inspector-reset-colour the button's face before:" && tourPixelAt(item 1 of tPoint, item 2 of tPoint)
      end if
      -- as the colour dialog's answer does (com.livecode.pi.color.behavior)
      set the swatchColor of tSwatch to "0,160,0"
      dispatch "valueChanged" to tEditor
      tourWait 1000
      if tPoint is not empty then
         tourUnlockScreen "inspector-reset-colour"
         put tourPixelAt(item 1 of tPoint, item 2 of tPoint) into tPixel
      end if
      tourRecord "INFO inspector-reset-colour given 0,160,0: backgroundColor" && quote & the backgroundColor of tButton & quote && \
            "swatch" && quote & the swatchColor of tSwatch & quote && "face" && tPixel
      if the backgroundColor of tButton is not "0,160,0" then
         put "the colour given through the swatch is not on the button:" && quote & the backgroundColor of tButton & quote & return after tFails
      else if tPoint is not empty and not tourGreen(tPixel) then
         put "the button given 0,160,0 is" && tPixel && "on the screen" & return after tFails
      end if
      -- as a pick of Reset to default in the swatch's menu (editorPopupMenu's button)
      if there is not a button "inspectMenu" of tEditor then
         create invisible button "inspectMenu" in tEditor
      end if
      dispatch "menuPick" to button "inspectMenu" of tEditor with "Reset to default"
      repeat 30 times
         if item 1 to 3 of the swatchColor of tSwatch is not "0,160,0" then exit repeat
         tourWait 100
      end repeat
      tourWait 500
      if tPoint is not empty then
         tourUnlockScreen "inspector-reset-colour"
         put tourPixelAt(item 1 of tPoint, item 2 of tPoint) into tPixel
      end if
      tourRecord "INFO inspector-reset-colour after Reset: backgroundColor" && quote & the backgroundColor of tButton & quote && \
            "swatch" && quote & the swatchColor of tSwatch & quote && "face" && tPixel
      if the backgroundColor of tButton is not empty then
         put "Reset left the backgroundColor" && the backgroundColor of tButton & return after tFails
      end if
      if item 1 to 3 of the swatchColor of tSwatch is "0,160,0" then
         put "after Reset the swatch still shows 0,160,0" & return after tFails
      end if
      if tPoint is not empty and tourGreen(tPixel) then
         put "after Reset the button is still green on the screen (" & tPixel & ")" & return after tFails
      end if
      -- a colour that a script sets, and takes away
      set the backgroundColor of tButton to "0,0,200"
      repeat 30 times
         if item 1 to 3 of the swatchColor of tSwatch is "0,0,200" then exit repeat
         tourWait 100
      end repeat
      tourRecord "INFO inspector-reset-colour a script set 0,0,200: swatch" && quote & the swatchColor of tSwatch & quote
      if item 1 to 3 of the swatchColor of tSwatch is not "0,0,200" then
         put "the swatch does not show 0,0,200 that a script set (it shows" && quote & the swatchColor of tSwatch & quote & ")" & return after tFails
      end if
      set the backgroundColor of tButton to empty
      repeat 30 times
         if item 1 to 3 of the swatchColor of tSwatch is not "0,0,200" then exit repeat
         tourWait 100
      end repeat
      if item 1 to 3 of the swatchColor of tSwatch is "0,0,200" then
         put "the swatch still shows 0,0,200 after a script took it away" & return after tFails
      end if
      tourShotStack tPI, "08-inspector-reset-colour"
   catch tError
      put tError & return after tFails
   end try
   set the backgroundColor of tButton to empty
   tourCloseInspectors
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_inspector_reset_colour

-- The Clear button beside each colour swatch of the Colors section, as
-- LiveCode 7's Inspector had (LittleNemo, openxtalk.org p=25961 and
-- p=25967: right-click "Reset to default" is not something anyone finds).
-- It is beside its swatch, on the inspector's window and clear of the next
-- editor; it is disabled while the object has no colour of its own and
-- enabled once a script gives it one; a click on it (the engine's own
-- click, through the editor's mouseUp) takes the colour away, so the
-- button has no backgroundColor and the swatch shows none at once; the
-- swatch still opens nothing else on that click and is still control 1.
-- On a widget whose colour has a default of its own (the header bar's
-- text colour, 0,0,0) a click on Clear empties it too, as the menu's
-- Clear does
on tour_inspector_clear_button
   local tButton, tPI, tEditor, tSwatch, tClear, tNext, tDefault, tWidget, tFails, tError
   put tourSample("Push") into tButton
   set the backgroundColor of tButton to empty
   try
      put tourInspect(tButton) into tPI
      get tourInspectorSection(tPI, "Colors")
      put tourInspectorEditor(tPI, "backgroundColor") into tEditor
      if tEditor is empty then throw "the button's inspector has no Background fill"
      put the long id of control 1 of tEditor into tSwatch
      if word 1 of tSwatch is "button" and the short name of tSwatch is "clearColour" then
         throw "control 1 of the colour editor is the Clear button, not the swatch"
      end if
      if there is not a button "clearColour" of tEditor then throw "the Background fill has no Clear button"
      put the long id of button "clearColour" of tEditor into tClear
      tourRecord "INFO inspector-clear-button swatch" && the rect of tSwatch && "Clear" && the rect of tClear && \
            "label" && quote & the label of tClear & quote && "enabled" && the enabled of tClear
      if not the visible of tClear then put "the Clear button is hidden" & return after tFails
      if the label of tClear is not "Clear" then
         put "the Clear button's label is" && quote & the label of tClear & quote & return after tFails
      end if
      if the left of tClear < the right of tSwatch or the top of tClear > the bottom of tSwatch or \
            the bottom of tClear < the top of tSwatch then
         put "the Clear button" && the rect of tClear && "is not beside the swatch" && the rect of tSwatch & return after tFails
      end if
      if the right of tClear > the width of stack tPI then
         put "the Clear button" && the rect of tClear && "is off the inspector's window (width" && the width of stack tPI & ")" & return after tFails
      end if
      put tourInspectorEditor(tPI, "backgroundPattern") into tNext
      if tNext is not empty and the left of tNext < the right of tClear then
         put "the Clear button" && the rect of tClear && "is under the Fill pattern" && the rect of tNext & return after tFails
      end if
      if the enabled of tClear then
         put "Clear is enabled though the button has no colour of its own" & return after tFails
      end if
      -- a colour a script gives it: the button is enabled
      set the backgroundColor of tButton to "0,160,0"
      repeat 30 times
         if the enabled of tClear then exit repeat
         tourWait 100
      end repeat
      if not the enabled of tClear then
         put "Clear is not enabled once a script gave the button 0,160,0" & return after tFails
      end if
      -- a click on it, as a user's
      put the defaultStack into tDefault
      set the defaultStack to tPI
      tourUnlockScreen "inspector-clear-button"
      click at the loc of tClear
      set the defaultStack to tDefault
      repeat 30 times
         if the backgroundColor of tButton is empty then exit repeat
         tourWait 100
      end repeat
      tourRecord "INFO inspector-clear-button after a click on Clear: backgroundColor" && \
            quote & the backgroundColor of tButton & quote && "swatch" && quote & the swatchColor of tSwatch & quote && \
            "Clear enabled" && the enabled of tClear
      if the backgroundColor of tButton is not empty then
         put "a click on Clear left the backgroundColor" && the backgroundColor of tButton & return after tFails
      end if
      if item 1 to 3 of the swatchColor of tSwatch is "0,160,0" then
         put "after Clear the swatch still shows 0,160,0" & return after tFails
      end if
      if the enabled of tClear then
         put "Clear is still enabled after it cleared the colour" & return after tFails
      end if
      -- the colour the script gives it again, for the picture
      set the backgroundColor of tButton to "0,160,0"
      repeat 30 times
         if the enabled of tClear then exit repeat
         tourWait 100
      end repeat
      tourShotStack tPI, "08-inspector-clear-button"
   catch tError
      put tError & return after tFails
   end try
   set the backgroundColor of tButton to empty
   tourCloseInspectors
   -- a widget's colour whose default is 0,0,0
   try
      get tourSampleStack()
      go stack kSample
      set the defaultStack to kSample
      create widget "oxtTourHeaderClear" as "com.livecode.widget.headerbar"
      put it into tWidget
      set the foregroundColor of tWidget to "200,0,0"
      put tourInspect(tWidget) into tPI
      get tourInspectorSection(tPI, "Colors")
      put tourInspectorEditor(tPI, "foregroundColor") into tEditor
      if tEditor is empty then throw "the header bar's inspector has no Text color"
      if there is not a button "clearColour" of tEditor then throw "the header bar's Text color has no Clear button"
      put the long id of button "clearColour" of tEditor into tClear
      repeat 30 times
         if the enabled of tClear then exit repeat
         tourWait 100
      end repeat
      put the defaultStack into tDefault
      set the defaultStack to tPI
      tourUnlockScreen "inspector-clear-button"
      click at the loc of tClear
      set the defaultStack to tDefault
      tourWait 500
      tourRecord "INFO inspector-clear-button the header bar's foregroundColor after Clear:" && \
            quote & the foregroundColor of tWidget & quote
      if the foregroundColor of tWidget is not empty then
         put "Clear left the header bar's foregroundColor" && the foregroundColor of tWidget & return after tFails
      end if
   catch tError
      put tError & return after tFails
   end try
   tourCloseInspectors
   if tWidget is not empty and exists(tWidget) then delete tWidget
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_inspector_clear_button

-- The Inspector's Style menu offers "menu" (OpenXTalkPaul, openxtalk.org
-- p=26206): the style that turns a button into a popup, pulldown or
-- option menu was missing from the list, so the only way to choose it was
-- a script. Every button kind's Style row now lists it, and the menu kinds
-- show their Style row (it was hidden), so a button made a menu can be
-- made a push button again from the same row. Through revIDEPropertySet,
-- the call the Inspector makes when its Style menu is changed, a push
-- button becomes a menu and back. The menu kinds the Tools palette makes
-- are as they were: style menu, the same menuMode
on tour_inspector_button_menu
   local tCard, tKind, tMode, tMade, tButton, tType, tPI, tFails, tError
   get tourSampleStack()
   put the long id of card 1 of stack kSample into tCard
   try
      repeat for each line tKind in "PopupMenu,popup" & return & "PulldownMenu,Pulldown" & return & "OptionMenu,option"
         put item 2 of tKind into tMode
         put item 1 of tKind into tKind
         put tourBmMake(tCard, tKind) into tMade
         tourRecord "INFO inspector-button-menu a new" && tKind & ": style" && the style of tMade && \
               "menuMode" && the menuMode of tMade && "kind" && ideObjectTypeFromObject(tMade)
         if the style of tMade is not "menu" then
            put "a new" && tKind && "has the style" && the style of tMade & return after tFails
         end if
         if the menuMode of tMade is not tMode then
            put "a new" && tKind && "has the menuMode" && the menuMode of tMade & return after tFails
         end if
         if ideObjectTypeFromObject(tMade) is not "com.livecode.interface.classic." & tKind then
            put "a new" && tKind && "is a" && ideObjectTypeFromObject(tMade) & return after tFails
         end if
         put tourBmCheckRow(tKind, tMade) after tFails
         delete tMade
      end repeat
      put tourBmMake(tCard, "Button") into tButton
      set the name of tButton to "oxtTourStyleMenu"
      set the rect of tButton to "20,300,140,326"
      put tourBmCheckRow("push button", tButton) after tFails
      revIDEPropertySet tButton, "style", "menu"
      put ideObjectTypeFromObject(tButton) into tType
      tourRecord "INFO inspector-button-menu a push button set to menu: style" && the style of tButton && \
            "kind" && tType
      if the style of tButton is not "menu" then
         put "Style menu left the button's style" && the style of tButton & return after tFails
      end if
      if tType is not among the items of "com.livecode.interface.classic.PopupMenu,com.livecode.interface.classic.PulldownMenu,com.livecode.interface.classic.OptionMenu" then
         put "a push button set to menu is a" && tType & return after tFails
      end if
      put tourBmCheckRow("push button set to menu", tButton) after tFails
      put tourInspect(tButton) into tPI
      if tourInspectorEditor(tPI, "style") is empty then
         put "the Inspector of a button set to menu has no Style row" & return after tFails
      end if
      tourShotStack tPI, "08-inspector-button-menu"
      tourCloseInspectors
      revIDEPropertySet tButton, "style", "standard"
      tourRecord "INFO inspector-button-menu set back to standard: style" && the style of tButton && \
            "kind" && ideObjectTypeFromObject(tButton)
      if the style of tButton is not "standard" then
         put "Style standard left the button's style" && the style of tButton & return after tFails
      end if
      if ideObjectTypeFromObject(tButton) is not "com.livecode.interface.classic.Button" then
         put "a menu set back to standard is a" && ideObjectTypeFromObject(tButton) & return after tFails
      end if
   catch tError
      put tourJoin(tError) & return after tFails
   end try
   tourCloseInspectors
   if tButton is not empty and exists(tButton) then delete tButton
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_inspector_button_menu

-- A control of the classic kind pKind (PopupMenu, Button, ...) made on the
-- card pCard as the Tools palette makes one (revIDECreateObject, which
-- sets every property to the kind's default); its long id
function tourBmMake pCard, pKind
   local tResult, tError
   try
      revIDECreateObject "com.livecode.interface.classic." & pKind, pCard, "400,300"
      put the result into tResult
   catch tError
      put tourJoin(tError) into tResult
   end try
   -- (revIDECreateObject leaves messages and the screen locked when it
   -- fails)
   unlock messages
   tourUnlockScreen "inspector-button-menu"
   if word 1 of tResult is not "button" or not exists(tResult) then
      throw "the IDE made no" && pKind && "(" & tResult & ")"
   end if
   tourCloseInspectors
   return tResult
end tourBmMake

-- A line saying what is wrong when the Inspector's Style row for the
-- button pButton (pWhat) is hidden or does not offer menu; empty when all
-- is right
function tourBmCheckRow pWhat, pButton
   local tRow, tInfo
   -- (revIDEPropertiesInfo, the Inspector's own read)
   put revIDEPropertiesInfo(pButton) into tInfo
   put tourBmStyleRow(tInfo) into tRow
   tourRecord "INFO inspector-button-menu the Style row of a" && pWhat & ": user_visible" && \
         quote & tRow["user_visible"] & quote && "options" && tourJoin(tRow["options"])
   if tRow is not an array then return "a" && pWhat & "'s Inspector has no Style row" & return
   if tRow["user_visible"] is false then return "a" && pWhat & "'s Style row is hidden" & return
   if "menu" is not among the lines of tRow["options"] then
      return "a" && pWhat & "'s Style row does not offer menu" & return
   end if
   return tourBmCheckSection(pWhat, pButton, tInfo)
end tourBmCheckRow

-- A line saying what is wrong when revIDEPropertiesInfoOfSection, asked
-- for the section that holds the Style row of the button pButton (pWhat),
-- fails or gives other rows than that section has in the whole list pInfo
-- (revIDEPropertiesInfo); empty when all is right. Up to 0.2.7 the
-- section form called __orderPropSection, a handler the IDE library does
-- not have, and stopped with "can't find handler"
function tourBmCheckSection pWhat, pButton, pInfo
   local tKey, tSection, tGroups, tError
   repeat for each key tKey in pInfo
      if tourBmStyleRow(pInfo[tKey]) is an array then
         put pInfo[tKey]["label"] into tSection
         exit repeat
      end if
   end repeat
   if tSection is empty then return "a" && pWhat & "'s Style row is in no section" & return
   try
      put revIDEPropertiesInfoOfSection(pButton, tSection) into tGroups
   catch tError
      tourRecord "INFO inspector-button-menu the section" && tSection && "of a" && pWhat & ":" && \
            tourJoin(tError)
      return "revIDEPropertiesInfoOfSection of a" && pWhat & "'s" && tSection && "section failed:" && \
            tourJoin(line 1 of tError) & return
   end try
   tourRecord "INFO inspector-button-menu the section" && tSection && "of a" && pWhat & ":" && \
         the number of elements in tGroups && "groups"
   if tourBmStyleRow(tGroups) is not an array then
      return "revIDEPropertiesInfoOfSection of a" && pWhat & "'s" && tSection && "section has no Style row" & return
   end if
   if tGroups is not pInfo[tKey]["grouplist"] then
      return "revIDEPropertiesInfoOfSection of a" && pWhat & "'s" && tSection && \
            "section is not that section of revIDEPropertiesInfo" & return
   end if
   return empty
end tourBmCheckSection

-- The style property's row in the Inspector's property information pInfo,
-- wherever it is grouped; empty if there is none
function tourBmStyleRow pInfo
   local tKey, tRow
   if pInfo is not an array then return empty
   if pInfo["property_name"] is "style" or pInfo["name"] is "style" then return pInfo
   repeat for each key tKey in pInfo
      put tourBmStyleRow(pInfo[tKey]) into tRow
      if tRow is an array then return tRow
   end repeat
   return empty
end tourBmStyleRow

-- A navigation bar's items in the Inspector: the editor
-- com.livecode.pi.navbar, a navigation bar in its edit mode, which draws a
-- sheet with a row for each item: its label, its icon and its highlighted
-- icon. The icon was drawn in the Inspector's text colour, which is light
-- in the dark appearance: on a Mac only the highlighted icons could be
-- seen, and on Linux the others faintly (bwmilby, issue 568). The editor
-- now gives its widget the labels' black as its own colour. The sheet was
-- white with black labels in either appearance, a white slab in a dark
-- Inspector (0.2.8-dp.2's shots on a Mac and on Windows); in the dark
-- appearance (the systemAppearance dark, and the Inspector dark behind
-- it) it is now dark, its labels and icons light (sheetPaint in
-- extensions/widgets/navbar/navbar.lcb). A navigation bar is made as the
-- Tools palette makes one and inspected, the screen is read between the
-- first row's two icons, where it is the sheet, and over the icon of every
-- row that is on it: the sheet must be white, and some of each icon ink,
-- in the light appearance; in the dark one the sheet must be dark, and
-- some of each icon light (on Linux too: its systemAppearance is always
-- light, so the editor asks for the dark sheet itself, editModeDark). Then
-- the widget's colour is taken off for a moment, as it was, and what the
-- screen shows of the first row's icon is logged
on tour_inspector_navbar
   local tCard, tNav, tPI, tEditor, tWidget, tItems, tRows, tRow, tShown, tRead, tFails, tError, tDark, tSheet
   get tourSampleStack()
   put the long id of card 1 of stack kSample into tCard
   try
      put tourNbMake(tCard) into tNav
      put tourInspect(tNav) into tPI
      get tourInspectorSection(tPI, "Basic")
      put tourInspectorEditor(tPI, "itemArray") into tEditor
      if tEditor is empty then throw "the Inspector of a navigation bar has no Navigation data row"
      if there is not a widget 1 of tEditor then throw "the Navigation data row has no widget"
      put the long id of widget 1 of tEditor into tWidget
      tourOnScreen tPI
      tourInFront tPI
      tourUnlockScreen "inspector-navbar"
      tourWait 500
      put the itemArray of tWidget into tItems
      put the number of elements of tItems into tRows
      tourRecord "INFO inspector-navbar: the systemAppearance" && the systemAppearance & ", the IDE's dark" && \
            revIDEAppearanceIsDark() & ", rows" && tRows & ", the widget's foregroundColor" && \
            quote & the foregroundColor of tWidget & quote
      if the foregroundColor of tWidget is not "0,0,0" then
         put "the editor's widget has the foregroundColor" && quote & the foregroundColor of tWidget & quote & \
               ", not the labels' black" & return after tFails
      end if
      -- (the sheet, between the first row's icon and its highlighted icon)
      put revIDEAppearanceIsDark() into tDark
      put tourNbSheet(tPI, tWidget) into tSheet
      tourRecord "INFO inspector-navbar: the sheet on the screen" && tSheet & ", dark expected" && tDark
      if tSheet is not "hidden" then
         if tDark and max(item 1 to 3 of tSheet) > 80 then
            put "the sheet is" && tSheet && "in the dark appearance, not dark (each of red, green and blue 80 or less)" & \
                  return after tFails
         else if not tDark and min(item 1 to 3 of tSheet) < 240 then
            put "the sheet is" && tSheet && "in the light appearance, not white" & return after tFails
         end if
      end if
      put 0 into tRead
      repeat with tRow = 1 to tRows
         put tourNbIcon(tPI, tWidget, tRow) into tShown
         tourRecord "INFO inspector-navbar: row" && tRow & ": ink, paper and other pixels of its icon on the screen" && tShown
         if tShown is "hidden" then next repeat
         add 1 to tRead
         if tDark then
            -- (light on the dark sheet)
            if item 2 of tShown < 40 then
               put "the icon of row" && tRow && "cannot be seen on the dark sheet:" && item 2 of tShown && \
                     "light pixels, not 40 or more (ink" && item 1 of tShown & ", other" && item 3 of tShown & ")" & \
                     return after tFails
            end if
         else if item 1 of tShown < 40 then
            put "the icon of row" && tRow && "cannot be seen on the sheet:" && item 1 of tShown && \
                  "ink pixels, not 40 or more (paper" && item 2 of tShown & ", other" && item 3 of tShown & ")" & \
                  return after tFails
         end if
      end repeat
      if tRead is 0 then put "no row of the editor is on the screen" & return after tFails
      tourShotStack tPI, "08-inspector-navbar-items"
      set the foregroundColor of tWidget to empty
      tourWait 500
      tourRecord "INFO inspector-navbar: with no colour of the widget's own, as it was (the Inspector's" && \
            quote & the effective foregroundColor of tWidget & quote & "): row 1" && tourNbIcon(tPI, tWidget, 1)
      set the foregroundColor of tWidget to "0,0,0"
      tourWait 300
   catch tError
      put tourJoin(tError) & return after tFails
   end try
   tourCloseInspectors
   if tNav is not empty and exists(tNav) then delete tNav
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_inspector_navbar

-- A navigation bar made on the card pCard as the Tools palette makes one
-- (revIDECreateObject, which gives it its metadata's defaults); its long
-- id
function tourNbMake pCard
   local tResult, tError
   try
      revIDECreateObject "com.livecode.widget.navbar", pCard, "240,350"
      put the result into tResult
   catch tError
      put tourJoin(tError) into tResult
   end try
   -- (revIDECreateObject leaves messages and the screen locked when it
   -- fails)
   unlock messages
   tourUnlockScreen "inspector-navbar"
   if word 1 of tResult is not "widget" or not exists(tResult) then
      throw "the IDE made no navigation bar (" & tResult & ")"
   end if
   tourCloseInspectors
   return tResult
end tourNbMake

-- The screen over the icon of the row pRow of the Inspector's navigation
-- bar editor, the widget pWidget of the stack pStack: how many of its
-- pixels are ink (red, green and blue each 100 or less), how many paper
-- (each 240 or more) and how many neither, "ink,paper,other"; "hidden"
-- when the icon is not all inside the stack's window and on the screen.
-- The icon's rect is 30 points square, 145 points in from the widget's
-- right and 10 down its row of 50 (calculateEditModeIconRects in
-- extensions/widgets/navbar/navbar.lcb)
function tourNbIcon pStack, pWidget, pRow
   local tStack, tScreen, tRect, tLeft, tTop, tData, tInk, tPaper, tOther, tR, tG, tB, i
   put the rect of stack pStack into tStack
   put the screenRect into tScreen
   put the rect of pWidget into tRect
   put item 1 of tStack + item 3 of tRect - 145 into tLeft
   put item 2 of tStack + item 2 of tRect + (pRow - 1) * 50 + 10 into tTop
   if tLeft < max(item 1 of tStack, item 1 of tScreen) or tTop < max(item 2 of tStack, item 2 of tScreen) or \
         tLeft + 30 > min(item 3 of tStack, item 3 of tScreen) or tTop + 30 > min(item 4 of tStack, item 4 of tScreen) then
      return "hidden"
   end if
   export snapshot from rect (tLeft, tTop, tLeft + 30, tTop + 30) to tData as PNG
   lock messages
   create invisible image "oxt_tour_probe" in card 1 of stack "oxt_ui_tour"
   set the text of image "oxt_tour_probe" of stack "oxt_ui_tour" to tData
   put the imageData of image "oxt_tour_probe" of stack "oxt_ui_tour" into tData
   delete image "oxt_tour_probe" of stack "oxt_ui_tour"
   unlock messages
   put 0 into tInk
   put 0 into tPaper
   put 0 into tOther
   repeat with i = 0 to (the number of bytes of tData) div 4 - 1
      put byteToNum(byte i * 4 + 2 of tData) into tR
      put byteToNum(byte i * 4 + 3 of tData) into tG
      put byteToNum(byte i * 4 + 4 of tData) into tB
      if tR <= 100 and tG <= 100 and tB <= 100 then
         add 1 to tInk
      else if tR >= 240 and tG >= 240 and tB >= 240 then
         add 1 to tPaper
      else
         add 1 to tOther
      end if
   end repeat
   return tInk & comma & tPaper & comma & tOther
end tourNbIcon

-- The screen between the icon of the first row of the Inspector's
-- navigation bar editor (the widget pWidget of the stack pStack) and its
-- highlighted icon, where it is the sheet: 20 points from the widget's
-- right - 115 to its right - 95, of which the middle 6 points square, 22
-- down the row, are read; their red, green and blue, each the mean of the
-- pixels, "r,g,b", or "hidden" when that is not on the screen and in the
-- stack's window (tourNbIcon says where the icons are)
function tourNbSheet pStack, pWidget
   local tStack, tScreen, tRect, tLeft, tTop, tData, tCount, tR, tG, tB, i
   put the rect of stack pStack into tStack
   put the screenRect into tScreen
   put the rect of pWidget into tRect
   put item 1 of tStack + item 3 of tRect - 108 into tLeft
   put item 2 of tStack + item 2 of tRect + 22 into tTop
   if tLeft < max(item 1 of tStack, item 1 of tScreen) or tTop < max(item 2 of tStack, item 2 of tScreen) or \
         tLeft + 6 > min(item 3 of tStack, item 3 of tScreen) or tTop + 6 > min(item 4 of tStack, item 4 of tScreen) then
      return "hidden"
   end if
   export snapshot from rect (tLeft, tTop, tLeft + 6, tTop + 6) to tData as PNG
   lock messages
   create invisible image "oxt_tour_probe" in card 1 of stack "oxt_ui_tour"
   set the text of image "oxt_tour_probe" of stack "oxt_ui_tour" to tData
   put the imageData of image "oxt_tour_probe" of stack "oxt_ui_tour" into tData
   delete image "oxt_tour_probe" of stack "oxt_ui_tour"
   unlock messages
   put (the number of bytes of tData) div 4 into tCount
   if tCount is 0 then return "hidden"
   put 0 into tR
   put 0 into tG
   put 0 into tB
   repeat with i = 0 to tCount - 1
      add byteToNum(byte i * 4 + 2 of tData) to tR
      add byteToNum(byte i * 4 + 3 of tData) to tG
      add byteToNum(byte i * 4 + 4 of tData) to tB
   end repeat
   return round(tR / tCount) & comma & round(tG / tCount) & comma & round(tB / tCount)
end tourNbSheet

-- The Clear beside a colour takes away the pattern its row holds beside
-- it too (LittleNemo, openxtalk.org p=26076: in rc.6.15 Clear stayed
-- disabled while the Background fill was a pattern, so a pattern fill
-- could be taken away only from the pattern's right-click menu). The
-- button with no fill of its own: Clear is disabled; a pattern a script
-- gives it (which takes away its colour, so only the pattern can enable
-- Clear): Clear is enabled; a click on it, as a user's, leaves the button
-- with no backgroundPattern and no backgroundColor, Clear disabled and
-- the pattern's swatch empty. Built-in pattern 3, which the engine keeps
-- as an id of its own (136 + 3), needs no image
on tour_inspector_clear_pattern
   local tButton, tPI, tEditor, tPatternEditor, tClear, tDefault, tFails, tError
   put tourSample("Push") into tButton
   set the backgroundColor of tButton to empty
   set the backgroundPattern of tButton to empty
   try
      put tourInspect(tButton) into tPI
      get tourInspectorSection(tPI, "Colors")
      put tourInspectorEditor(tPI, "backgroundColor") into tEditor
      if tEditor is empty then throw "the button's inspector has no Background fill"
      put tourInspectorEditor(tPI, "backgroundPattern") into tPatternEditor
      if tPatternEditor is empty then throw "the button's Background fill has no Fill pattern"
      if there is not a button "clearColour" of tEditor then throw "the Background fill has no Clear button"
      put the long id of button "clearColour" of tEditor into tClear
      if the enabled of tClear then
         put "Clear is enabled though the button has no colour or pattern of its own" & return after tFails
      end if
      set the backgroundPattern of tButton to 3
      tourRecord "INFO inspector-clear-pattern a script set pattern 3: backgroundPattern" && \
            quote & the backgroundPattern of tButton & quote && "backgroundColor" && quote & the backgroundColor of tButton & quote
      repeat 30 times
         if the enabled of tClear then exit repeat
         tourWait 100
      end repeat
      tourRecord "INFO inspector-clear-pattern Clear enabled with a pattern:" && the enabled of tClear
      if not the enabled of tClear then
         put "Clear is not enabled once a script gave the button a pattern fill" & return after tFails
      else
         put the defaultStack into tDefault
         set the defaultStack to tPI
         tourUnlockScreen "inspector-clear-pattern"
         click at the loc of tClear
         set the defaultStack to tDefault
         repeat 30 times
            if the backgroundPattern of tButton is empty then exit repeat
            tourWait 100
         end repeat
         tourWait 200
         tourRecord "INFO inspector-clear-pattern after a click on Clear: backgroundPattern" && \
               quote & the backgroundPattern of tButton & quote && "backgroundColor" && \
               quote & the backgroundColor of tButton & quote && "Clear enabled" && the enabled of tClear
         if the backgroundPattern of tButton is not empty then
            put "a click on Clear left the backgroundPattern" && the backgroundPattern of tButton & return after tFails
         end if
         if the backgroundColor of tButton is not empty then
            put "a click on Clear gave the button a backgroundColor" && the backgroundColor of tButton & return after tFails
         end if
         if the enabled of tClear then
            put "Clear is still enabled after it cleared the pattern" & return after tFails
         end if
         if there is a graphic 1 of tPatternEditor and \
               the backgroundPattern of graphic 1 of tPatternEditor is not empty then
            put "after Clear the Fill pattern still shows" && the backgroundPattern of graphic 1 of tPatternEditor & return after tFails
         end if
      end if
      -- the pattern the script gives it again, for the picture
      set the backgroundPattern of tButton to 3
      repeat 30 times
         if the enabled of tClear then exit repeat
         tourWait 100
      end repeat
      tourShotStack tPI, "08-inspector-clear-pattern"
   catch tError
      put tError & return after tFails
   end try
   set the backgroundPattern of tButton to empty
   set the backgroundColor of tButton to empty
   tourCloseInspectors
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_inspector_clear_pattern

-- The first visible open stack but pStack whose window takes in the point
-- pPoint of the screen, in front of pStack or behind it, or empty
function tourCoverAt pPoint, pStack
   local tStack
   repeat for each line tStack in the openStacks
      if tStack is pStack or not the visible of stack tStack then next repeat
      if pPoint is within the effective rect of stack tStack then return tStack
   end repeat
   return empty
end tourCoverAt

-- Whether the red, green and blue pRGB are a clear green: the 0,160,0 the
-- step above gives a button, however a theme shades its face
function tourGreen pRGB
   return item 2 of pRGB - max(item 1 of pRGB, item 3 of pRGB) >= 60
end tourGreen

on tour_inspector_multiple
   local tPI
   put tourInspect(tourSample("Push") & return & tourSample("Text") & return & tourSample("Box")) into tPI
   get tourInspectorSection(tPI, "Colors")
   tourShotStack tPI, "08-inspector-multiple-colors"
end tour_inspector_multiple

on tour_tooltip_inspector
   local tPI, tControl, tError
   put tourInspect(tourSample("Push")) into tPI
   get tourInspectorSection(tPI, "Colors")
   try
      put the long id of field "rowlabel" of group "Text fill" of stack tPI into tControl
   catch tError
      put empty into tControl
   end try
   if tControl is empty or the tooltip of tControl is empty then put tourObjectWithTooltip(tPI) into tControl
   if tControl is empty then throw "no control of" && tPI && "has a tooltip"
   tourRecord "INFO tooltip" && the short name of tControl & ":" && tourJoin(the tooltip of tControl)
   tourOnScreen tPI
   tourHover tControl, tPI
   tourShotAround tControl, tPI, "09-tooltip-inspector"
   tourMouseAway
   tourCloseInspectors
end tour_tooltip_inspector

-- A player made with the IDE, as the Tools palette makes one, and the
-- Property Inspector on it, with its Source (the filename): as the IDE
-- started, then with the Player tool turned off and on again by the check
-- box in Preferences > Compatibility, which takes it out of the Tools
-- palette and Object > New Control at once and back again; a player can be
-- made either way. In rc.6.3 an IDE started with the tool off, as a first
-- start on Linux without mplayer leaves it, knew no player
-- (revIDECreateObject: "Invalid classic control type ID", and no Source
-- in the Inspector), and the check box changed the palette only at the
-- next start (forum, rc.6.3 on Linux Mint)
on tour_player
   local tName, tStart, tOff, tBefore, tPrefs, tFails, tError, i
   put "OXT Tour Player" into tName
   put revIDEGetPreference("cDisablePlayerTool") is true into tStart
   tourRecord "INFO player: the Player tool was turned off as the IDE started:" && tStart
   tourToolsClassic
   lock messages
   if there is a stack tName then delete stack tName
   create stack tName
   set the rect of stack tName to "300,200,800,600"
   close stack tName
   unlock messages
   go stack tName
   tourWait 500
   put tourPlayerCheck(tName, "as the IDE started", tStart, "09b-player-inspector") after tFails
   -- the check box's card shown, as its script expects. On Linux the card
   -- looks for what the player needs, and turns the tool off when
   -- something is missing; the check box then only says so (a dialog), so
   -- the setting is set as the check box sets it
   revIDEOpenPalette "preferences"
   tourWait 1000
   put revIDEPaletteToStackName("preferences") into tPrefs
   if tPrefs is not empty and there is a card "Compatibility" of stack tPrefs then
      go card "Compatibility" of stack tPrefs
      tourWait 1000
   end if
   put revIDEGetPreference("cDisablePlayerTool") is true into tOff
   put tOff into tBefore
   repeat with i = 1 to 2
      try
         if tPrefs is not empty and there is a button "disPlayerLin" of card "Compatibility" of stack tPrefs \
               and the hilite of button "Success" of card "Compatibility" of stack tPrefs then
            send "mouseUp" to button "disPlayerLin" of card "Compatibility" of stack tPrefs
         else
            tourRecord "INFO player: Preferences finds something the player needs missing; the setting is set"
            revIDESetPreference "cDisablePlayerTool", not tOff
         end if
      catch tError
         put "click" && i && "on the check box stopped:" && tourJoin(tError) & return after tFails
         exit repeat
      end try
      tourWait 1000
      put not tOff into tOff
      if (revIDEGetPreference("cDisablePlayerTool") is true) is not tOff then
         put "click" && i && "on the check box left the setting at" && \
               quote & revIDEGetPreference("cDisablePlayerTool") & quote & return after tFails
      end if
      put tourPlayerCheck(tName, "after click" && i && "on the check box", tOff, empty) after tFails
   end repeat
   tourUnlockScreen "player"
   if tPrefs is not empty and there is a stack tPrefs then close stack tPrefs
   if (revIDEGetPreference("cDisablePlayerTool") is true) is not tBefore then
      revIDESetPreference "cDisablePlayerTool", tBefore
   end if
   close stack tName
   lock messages
   delete stack tName
   unlock messages
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_player

-- What is wrong with the Player tool, turned off (pOff true) or on: it is
-- in the Tools palette and in Object > New Control only when it is on, a
-- player can be made with the IDE either way, and the Inspector on it has
-- its Source. pWhen names the moment in what is returned; pFile, when it
-- is not empty, is the Inspector's snapshot
function tourPlayerCheck pStack, pWhen, pOff, pFile
   local tFails, tTool, tControls, tTitle, tOffered, tBefore, tResult, tError, tPlayer, tPI
   put tourControlNamed("revTools", "com.livecode.interface.classic.Player") into tTool
   if tTool is not empty and not the visible of tTool then put empty into tTool
   if pOff and tTool is not empty then
      put pWhen & ": the Tools palette shows the Player tool, which is turned off" & return after tFails
   else if not pOff and tTool is empty then
      put pWhen & ": the Tools palette has no Player tool" & return after tFails
   end if
   put false into tOffered
   put revIDEAvailableControls() into tControls
   repeat for each key tTitle in tControls
      if tControls[tTitle]["kind"] is "com.livecode.interface.classic.Player" then put true into tOffered
   end repeat
   if pOff and tOffered then
      put pWhen & ": Object > New Control offers the Player, which is turned off" & return after tFails
   else if not pOff and not tOffered then
      put pWhen & ": Object > New Control does not offer the Player" & return after tFails
   end if
   put the number of players of card 1 of stack pStack into tBefore
   try
      revIDECreateObject "com.livecode.interface.classic.Player", the long id of card 1 of stack pStack, "250,200"
      put the result into tResult
   catch tError
      put tourJoin(tError) into tResult
   end try
   -- (revIDECreateObject leaves messages and the screen locked when it
   -- does not know the type)
   unlock messages
   tourUnlockScreen pWhen
   if the number of players of card 1 of stack pStack is not tBefore + 1 then
      put pWhen & ": a player could not be made with the IDE (" & tResult & ")" & return after tFails
      return tFails
   end if
   put the long id of the last player of card 1 of stack pStack into tPlayer
   tourCloseInspectors
   revIDESelectObjects tPlayer
   revIDEInspectObjects tPlayer
   tourWait 1500
   try
      put revIDEInspectorForObject(tPlayer) into tPI
   catch tError
      put empty into tPI
   end try
   if tPI is not empty and exists(tPI) then
      put the short name of tPI into tPI
   else
      put tourStackNamed("revPropertyInspector") into tPI
   end if
   if tPI is empty then
      put pWhen & ": no Inspector opened on the player" & return after tFails
   else
      if pFile is not empty then tourShotStack tPI, pFile
      if tourInspectorEditor(tPI, "filename") is empty then
         put pWhen & ": the Inspector on the player has no Source" & return after tFails
      end if
   end if
   tourCloseInspectors
   return tFails
end tourPlayerCheck

on tour_script_editor
   local tSE, tInk
   revIDEEditScriptOfObject tourSample("Push")
   tourWait 2000
   put tourStackNamed("revNewScriptEditor") into tSE
   if tSE is empty then throw "no script editor opened:" && tourJoin(the openStacks)
   tourShotStack tSE, "10-script-editor"
   -- The handler menu above the script has no text colour of its own: its
   -- words are the theme's, as every other menu's are. The stack held black
   -- for it, and on a Mac in the dark appearance the editor set black each
   -- time it opened ("at least you can see it"), on a face that is dark
   -- there now: the one menu with black words (the IDE screenshots of 0.2.7,
   -- seen in the review for 0.2.8-dp.1)
   put the foregroundColor of button "Fake Handler Menu" of stack tSE into tInk
   tourRecord "INFO script editor: the handler menu's own text colour" && quote & tInk & quote
   close stack tSE
   if tInk is not empty then
      throw "the script editor's handler menu has a text colour of its own (" & tInk & "), not the theme's"
   end if
end tour_script_editor

-- The Search Results pane, as Find All of the Find and Replace dialog
-- fills it: the matches of "mouse" in the scripts of the sample's card
on tour_script_editor_search
   local tSE
   revIDEEditScriptOfObject tourSample("Push")
   tourWait 2000
   put tourStackNamed("revNewScriptEditor") into tSE
   if tSE is empty then throw "no script editor opened:" && tourJoin(the openStacks)
   send "revSEFindAll" && quote & "mouse" & quote & ", false, false, false, true," && quote & "card" & quote to stack tSE
   tourWait 2000
   tourShotStack tSE, "10-script-editor-search"
   local tFails
   put tourSearchResultsInk(tSE) into tFails
   close stack tSE
   if tFails is not empty then throw tFails
end tour_script_editor_search

-- The Search Results pane's first result is readable on the pane, in the
-- light and the dark: its object and its line, in the colours the pane
-- wrote into its htmlText, against the pane's own colour just left of the
-- line (they were #505050 and #101010 on the dark pane too, all but
-- invisible). Empty, or why not.
function tourSearchResultsInk pSE
   local tLine, tRect, tBack, tInk, tRatio, tFails, tWhich, tDefault
   put the defaultStack into tDefault
   set the defaultStack to pSE
   if the number of lines of the text of field 1 of group "Search Results" of group "Panes" of card "Main" < 3 then
      put "the Search Results pane has no result:" && the text of field 1 of group "Search Results" of group "Panes" of card "Main" into tFails
      set the defaultStack to tDefault
      return tFails
   end if
   put the formattedRect of line 2 of field 1 of group "Search Results" of group "Panes" of card "Main" into tLine
   put the rect of stack pSE into tRect
   tourUnlockScreen "script-editor-search"
   put tourPixelAt(item 1 of tRect + item 1 of tLine - 3, item 2 of tRect + (item 2 of tLine + item 4 of tLine) div 2) into tBack
   repeat for each item tWhich in "object,line"
      if tWhich is "object" then
         put the textColor of char 1 of line 2 of field 1 of group "Search Results" of group "Panes" of card "Main" into tInk
      else
         put the textColor of char -2 of line 2 of field 1 of group "Search Results" of group "Panes" of card "Main" into tInk
      end if
      put tourRGB(tInk) into tInk
      put tourContrast(tInk, tBack) into tRatio
      tourRecord "INFO Search Results: the" && tWhich && "in" && tInk && "on" && tBack && "(contrast" && tRatio & ")"
      if tRatio < 4.5 then
         put "the Search Results pane's" && tWhich && "is" && tInk && "on" && tBack & ", contrast" && tRatio & "; " after tFails
      end if
   end repeat
   set the defaultStack to tDefault
   return char 1 to -3 of tFails
end tourSearchResultsInk

-- A colour as red, green and blue: from "#RRGGBB" or as it is
function tourRGB pColour
   if char 1 of pColour is "#" and the number of chars of pColour is 7 then
      return baseConvert(char 2 to 3 of pColour, 16, 10) & comma & baseConvert(char 4 to 5 of pColour, 16, 10) & \
            comma & baseConvert(char 6 to 7 of pColour, 16, 10)
   end if
   return pColour
end tourRGB

-- No sparkle of the banner at the top of the page of the window pStack is
-- drawn on its words: each shown sparkle (graphic p_heroStar1 to 6) is
-- clear of the text of each of its fields (p_hero... as far as their text
-- reaches), looked at five times as the sparkles drift. At fixed parts of
-- the banner's width they sat on words in a narrow window ("idea at a
-- time"). Empty, or why not; pWhat names the window.
function tourHeroSparklesClear pStack, pWhat
   local tDefault, tPass, tStar, tName, tS, tF, tFails, i
   put the defaultStack into tDefault
   set the defaultStack to pStack
   repeat with tPass = 1 to 5
      repeat with tStar = 1 to 6
         if there is not a graphic ("p_heroStar" & tStar) of this card then next repeat
         if not the visible of graphic ("p_heroStar" & tStar) of this card then next repeat
         put the rect of graphic ("p_heroStar" & tStar) of this card into tS
         repeat for each item tName in "p_heroEyebrow,p_heroTitle,p_heroText,p_heroCredit,p_heroStats"
            if there is not a field tName of this card or the text of field tName of this card is empty then next repeat
            put the left of field tName of this card, the top of field tName of this card, \
                  the left of field tName of this card + the formattedWidth of field tName of this card, \
                  the top of field tName of this card + the formattedHeight of field tName of this card into tF
            if item 1 of tS < item 3 of tF and item 3 of tS > item 1 of tF and item 2 of tS < item 4 of tF and item 4 of tS > item 2 of tF then
               put pWhat & "'s banner draws the sparkle p_heroStar" & tStar && "(" & tS & ") on its words" && quote & \
                     line 1 of field tName of this card & quote && "(" & tF & ")" into tFails
               exit repeat
            end if
         end repeat
         if tFails is not empty then exit repeat
      end repeat
      if tFails is not empty then exit repeat
      tourWait 300
   end repeat
   set the defaultStack to tDefault
   if tFails is empty then tourRecord "INFO" && pWhat & "'s banner: no sparkle on its words"
   return tFails
end tourHeroSparklesClear

-- The selected line of the sidebar's index (field "idx") of the window
-- pStack is readable on its hilite: the brightest point of its words (from
-- its first tab stop to the next, or to the field's right) against the
-- hilite. On Linux and Windows the engine draws selected text in the
-- field's background colour, and the index, with none, took the dark
-- window's in the dark appearance (dark words on violet). Empty, or why
-- not; pWhat names the window.
-- The Inclusions card of the Standalone Settings: each row's icon is seen
-- on its row. Its icon took the engine's colour, which on Linux is the GTK
-- theme's: white with a dark theme, on the light rows of the IDE's light
-- appearance (revstandalonesettingsinclusionsrowbehavior). For each icon
-- on the screen, the most a point of it differs from its row, a point
-- left of it: 64 or more. Empty, or what failed
function tourInclusionIcons pStack
   local tDefault, tRects, tTop, tRect, tData, tW, tH, tBack, tMax, tAt, tLum, tX, tY, tCount, tFails, i
   put the defaultStack into tDefault
   set the defaultStack to pStack
   put the bottom of group "cards" of this card into tTop
   repeat with i = 1 to the number of controls of this card
      if the name of control i is not ("widget" && quote & "icon" & quote) then next repeat
      if not the visible of control i then next repeat
      put the rect of control i into tRect
      -- the rows the list shows (the list keeps a row of its own off to
      -- the right)
      if item 2 of tRect < tTop + 2 or item 4 of tRect > the height of this stack - 2 then next repeat
      if item 1 of tRect < 0 or item 3 of tRect > the width of this stack then next repeat
      put item 1 of the rect of stack pStack + item 1 of tRect - 8, item 2 of the rect of stack pStack + item 2 of tRect, \
            item 1 of the rect of stack pStack + item 3 of tRect, item 2 of the rect of stack pStack + item 4 of tRect \
            & return after tRects
   end repeat
   set the defaultStack to tDefault
   if tRects is empty then return "the Inclusions card shows no icons"
   tourUnlockScreen "the Inclusions card's icons"
   put 0 into tCount
   repeat for each line tRect in tRects
      add 1 to tCount
      try
         export snapshot from rect tRect to tData as PNG
      catch tData
         put "icon" && tCount && "at" && tRect && "(no snapshot:" && tourJoin(tData) & ")" & return after tFails
         next repeat
      end try
      lock messages
      create invisible image "oxt_tour_probe" in card 1 of stack "oxt_ui_tour"
      set the text of image "oxt_tour_probe" of stack "oxt_ui_tour" to tData
      put the width of image "oxt_tour_probe" of stack "oxt_ui_tour" into tW
      put the height of image "oxt_tour_probe" of stack "oxt_ui_tour" into tH
      put the imageData of image "oxt_tour_probe" of stack "oxt_ui_tour" into tData
      delete image "oxt_tour_probe" of stack "oxt_ui_tour"
      unlock messages
      -- the row, left of the icon; the icon, from 8 points in (on a Mac's
      -- Retina screen the snapshot has two pixels a point)
      put ((tH div 2) * tW + 2) * 4 into tAt
      put (byteToNum(byte tAt + 2 of tData) + byteToNum(byte tAt + 3 of tData) + byteToNum(byte tAt + 4 of tData)) / 3 into tBack
      put 0 into tMax
      repeat with tY = 0 to tH - 1
         repeat with tX = (8 * tW) div (item 3 of tRect - item 1 of tRect) to tW - 1
            put (tY * tW + tX) * 4 into tAt
            put (byteToNum(byte tAt + 2 of tData) + byteToNum(byte tAt + 3 of tData) + byteToNum(byte tAt + 4 of tData)) / 3 into tLum
            put max(tMax, abs(tLum - tBack)) into tMax
         end repeat
      end repeat
      tourRecord "INFO Inclusions: icon" && tCount && "differs from its row (" & round(tBack) & ") by" && round(tMax)
      if tMax < 64 then put "icon" && tCount && "(" & round(tMax) && "on" && round(tBack) & ")" & return after tFails
   end repeat
   if tFails is not empty then return "an icon on the Inclusions card cannot be seen on its row:" && tourJoin(line 1 to -1 of tFails)
   return empty
end tourInclusionIcons

-- The Inclusions card of the Standalone Settings lists its rows in the
-- order of their titles. They followed the order the extensions were
-- loaded in, which changed from run to run (Palette Actions first in one
-- run, Clock in another). Empty, or what failed
function tourInclusionOrder pStack
   local tCard, tCount, tData, tStyle, tTitles, tSorted, i
   put the long id of card "Inclusions" of stack pStack into tCard
   dispatch function "NumberOfRows" to tCard
   put the result into tCount
   if tCount is not an integer or tCount < 1 then return "the Inclusions card lists no rows"
   repeat with i = 1 to tCount
      put empty into tData
      dispatch "DataForRow" to tCard with i, tData, tStyle
      put tData["title"] & return after tTitles
   end repeat
   delete the last char of tTitles
   put tTitles into tSorted
   sort lines of tSorted
   tourRecord "INFO Inclusions: first rows" && tourJoin(line 1 to 3 of tTitles)
   if tTitles is not tSorted then
      return "the Inclusions card's rows are not in the order of their titles:" && tourJoin(line 1 to 5 of tTitles)
   end if
   return empty
end tourInclusionOrder

function tourSelectedLineInk pStack, pWhat
   local tDefault, tLine, tTabs, tLeft, tRight, tRect, tHilite, tData, tW, tH, tAt, tBest, tBestRGB, tRGB, tLum, i, tRatio
   local tAside, tError
   put the defaultStack into tDefault
   set the defaultStack to pStack
   if there is not a field "idx" of this card then
      set the defaultStack to tDefault
      return pWhat && "has no index"
   end if
   put the hilitedLine of field "idx" of this card into tLine
   if tLine is empty then
      set the defaultStack to tDefault
      return pWhat & "'s index has no line selected"
   end if
   put the tabStops of field "idx" of this card into tTabs
   put the formattedRect of line tLine of field "idx" of this card into tRect
   put the left of field "idx" of this card + item 1 of the margins of field "idx" of this card + item 1 of tTabs + 2 into tLeft
   if the number of items of tTabs > 1 then
      put the left of field "idx" of this card + item 1 of the margins of field "idx" of this card + item 2 of tTabs - 4 into tRight
   else
      put the right of field "idx" of this card - 16 into tRight
   end if
   put tourRGB(the hiliteColor of field "idx" of this card) into tHilite
   put item 1 of the rect of stack pStack + tLeft, item 2 of the rect of stack pStack + item 2 of tRect + 2, \
         item 1 of the rect of stack pStack + tRight, item 2 of the rect of stack pStack + item 4 of tRect - 2 into tRect
   set the defaultStack to tDefault
   tourUnlockScreen "the selected line of" && pWhat
   put tourToolsAside(tRect) into tAside
   try
      export snapshot from rect tRect to tData as PNG
   catch tError
   end try
   if tAside then tourToolsBack
   if tError is not empty then throw tError
   lock messages
   create invisible image "oxt_tour_probe" in card 1 of stack "oxt_ui_tour"
   set the text of image "oxt_tour_probe" of stack "oxt_ui_tour" to tData
   put the width of image "oxt_tour_probe" of stack "oxt_ui_tour" into tW
   put the height of image "oxt_tour_probe" of stack "oxt_ui_tour" into tH
   put the imageData of image "oxt_tour_probe" of stack "oxt_ui_tour" into tData
   delete image "oxt_tour_probe" of stack "oxt_ui_tour"
   unlock messages
   put -1 into tBest
   repeat with i = 0 to tW * tH - 1
      put i * 4 into tAt
      put byteToNum(byte tAt + 2 of tData) & comma & byteToNum(byte tAt + 3 of tData) & comma & byteToNum(byte tAt + 4 of tData) into tRGB
      put tourLuminance(tRGB) into tLum
      if tLum > tBest then
         put tLum into tBest
         put tRGB into tBestRGB
      end if
   end repeat
   put tourContrast(tBestRGB, tHilite) into tRatio
   tourRecord "INFO" && pWhat & "'s selected index line (" & tLine & "): brightest" && tBestRGB && "on the hilite" && tHilite && "(contrast" && tRatio & ")"
   if tRatio < 3 then
      return pWhat & "'s selected index line is unreadable: its brightest point" && tBestRGB && "on the hilite" && tHilite & ", contrast" && tRatio
   end if
   return empty
end tourSelectedLineInk

-- The text of the selected line of pStack's index (a field "idx" with a
-- hilited line) is in the middle of the line's hilite, and the line is
-- wholly in view: the rows of the line's picture that have text, as
-- lighter or darker than the hilite as text is, have their middle within
-- an eighth of the line's height of the line's own. Empty, or what is
-- wrong. A name with no letter below the
-- baseline has its middle a little above the font's; one set at the bottom
-- of a line much taller than the font, as the engine sets it, is lower
-- than that by half of what the line has more than the font (6 points of
-- 30 in Community Stacks, a fifth).
function tourSelectedLineMiddle pStack, pWhat
   local tDefault, tLine, tRect, tHilite, tData, tW, tH, tAt, tX, tY, tFirst, tLast, tRGB, tOff, tAside, tError
   local tTop, tBottom, tAbove, tFull, tScale, tProblems
   put the defaultStack into tDefault
   set the defaultStack to pStack
   if there is not a field "idx" of this card or the hilitedLine of field "idx" of this card is empty then
      set the defaultStack to tDefault
      return pWhat && "has no index with a line selected"
   end if
   put the hilitedLine of field "idx" of this card into tLine
   put the formattedRect of line tLine of field "idx" of this card into tRect
   put the top of field "idx" of this card into tTop
   put the bottom of field "idx" of this card into tBottom
   if item 2 of tRect < tTop or item 4 of tRect > tBottom then
      put pWhat & "'s selected index line (" & tLine & ") is not wholly in view: it is" && item 2 of tRect && "to" && item 4 of tRect && \
            "and the index shows" && tTop && "to" && tBottom into tProblems
   end if
   -- (the line's height, and how much of it is above the part in view)
   put item 4 of tRect - item 2 of tRect into tFull
   put max(0, tTop - item 2 of tRect) into tAbove
   put tourRGB(the hiliteColor of field "idx" of this card) into tHilite
   put item 1 of the rect of stack pStack + the left of field "idx" of this card + item 1 of the margins of field "idx" of this card, \
         item 2 of the rect of stack pStack + max(tTop, item 2 of tRect), \
         item 1 of the rect of stack pStack + the right of field "idx" of this card - 16, \
         item 2 of the rect of stack pStack + min(tBottom, item 4 of tRect) into tRect
   set the defaultStack to tDefault
   if item 4 of tRect <= item 2 of tRect then
      return tProblems
   end if
   tourUnlockScreen "the selected line of" && pWhat
   put tourToolsAside(tRect) into tAside
   try
      export snapshot from rect tRect to tData as PNG
   catch tError
   end try
   if tAside then tourToolsBack
   if tError is not empty then throw tError
   lock messages
   create invisible image "oxt_tour_probe" in card 1 of stack "oxt_ui_tour"
   set the text of image "oxt_tour_probe" of stack "oxt_ui_tour" to tData
   put the width of image "oxt_tour_probe" of stack "oxt_ui_tour" into tW
   put the height of image "oxt_tour_probe" of stack "oxt_ui_tour" into tH
   put the imageData of image "oxt_tour_probe" of stack "oxt_ui_tour" into tData
   delete image "oxt_tour_probe" of stack "oxt_ui_tour"
   unlock messages
   repeat with tY = 0 to tH - 1
      repeat with tX = 0 to tW - 1
         put (tY * tW + tX) * 4 into tAt
         put byteToNum(byte tAt + 2 of tData) & comma & byteToNum(byte tAt + 3 of tData) & comma & byteToNum(byte tAt + 4 of tData) into tRGB
         if tourContrast(tRGB, tHilite) >= 3 then
            if tFirst is empty then put tY into tFirst
            put tY into tLast
            exit repeat
         end if
      end repeat
   end repeat
   if tFirst is empty then
      if tProblems is not empty then put "; " after tProblems
      return tProblems & pWhat & "'s selected index line (" & tLine & ") shows no text on its hilite" && tHilite
   end if
   -- (the picture's rows for a point of the stack: 1, or a screen's scale;
   -- then how far the text's middle is below the line's, in points)
   put tH / (item 4 of tRect - item 2 of tRect) into tScale
   put (tFirst + tLast + 1) / 2 / tScale + tAbove - tFull / 2 into tOff
   tourRecord "INFO" && pWhat & "'s selected index line (" & tLine & "): text in rows" && tFirst && "to" && tLast && "of" && tH & \
         ", its middle" && round(tOff, 1) && "below the middle of the line's" && tFull
   if abs(tOff) > tFull / 8 then
      if tProblems is not empty then put "; " after tProblems
      if tOff > 0 then
         put pWhat & "'s selected index line has its text low in the hilite: its middle is" && round(tOff, 1) && \
               "below the middle of the line's" && tFull after tProblems
      else
         put pWhat & "'s selected index line has its text high in the hilite: its middle is" && round(- tOff, 1) && \
               "above the middle of the line's" && tFull after tProblems
      end if
   end if
   return tProblems
end tourSelectedLineMiddle

-- The Handlers button above the script opens the list of its handlers,
-- which takes the focus, and so took the script's selection away; closed
-- with no handler picked, the list puts the selection back (
-- openxtalk.org p=25787). The list is closed twice: as a click elsewhere
-- closes it (its field loses the focus), and with Escape, which leaves
-- the focus in the hidden list's field.
on tour_script_editor_handlers
   local tSE, tField, tList, tBefore, tAfter, tShowing, tEscBefore, tEscAfter, tEscShowing, tProblems
   revIDEEditScriptOfObject tourSample("Push")
   tourWait 2000
   put tourStackNamed("revNewScriptEditor") into tSE
   if tSE is empty then throw "no script editor opened:" && tourJoin(the openStacks)
   put the long id of field "Script" of group "Editor" of card "Main" of stack tSE into tField
   put the long id of field "Handlers" of group "Handler List" of card "Main" of stack tSE into tList
   if the number of chars of tField < 12 then throw "the sample's script is too short:" && the text of tField
   -- closed by the focus going elsewhere
   focus on tField
   select char 4 to 11 of tField
   put the selectedChunk into tBefore
   send "mouseUp" to button "Handlers" of group "Toolbar" of card "Main" of stack tSE
   tourWait 800
   tourShotStack tSE, "10-script-editor-handlers"
   dispatch function "seHandlerListIsShowing" to stack tSE
   put the result into tShowing
   focus on nothing
   tourWait 800
   put the selectedChunk into tAfter
   -- closed with Escape
   focus on tField
   select char 2 to 6 of tField
   put the selectedChunk into tEscBefore
   send "mouseUp" to button "Handlers" of group "Toolbar" of card "Main" of stack tSE
   tourWait 800
   dispatch function "seHandlerListIsShowing" to stack tSE
   put the result into tEscShowing
   send "escapeKey" to tList
   tourWait 800
   put the selectedChunk into tEscAfter
   close stack tSE
   if tShowing is not true or tEscShowing is not true then
      throw "the Handlers button did not open the list of handlers"
   end if
   -- both cases are told, so a run shows which of them fails
   if tAfter is not tBefore then
      put "the script's selection was" && quote & tBefore & quote && "and is" && quote & tAfter & quote && "after the list of handlers lost the focus" into tProblems
   end if
   if tEscAfter is not tEscBefore then
      if tProblems is not empty then put "; " after tProblems
      put "the script's selection was" && quote & tEscBefore & quote && "and is" && quote & tEscAfter & quote && "after Escape closed the list of handlers" after tProblems
   end if
   if tProblems is not empty then throw tProblems
end tour_script_editor_handlers

-- "scriptTextSize 20" and Edit > Text Size change the size of the text
-- in an open Script Editor at once and keep it as the preference
-- (OpenXTalkPaul, openxtalk.org p=26645); a size that is no size is
-- refused and changes nothing; an option ticked in the editor and not
-- saved yet is still ticked afterwards. The size found is put back.
on tour_script_editor_text_size
   local tSE, tField, tWas, tProblems, tSeen, tError, tMenu, tLive
   put revIDEGetPreference("cScriptEditor,editor,fontsize") into tWas
   revIDEEditScriptOfObject tourSample("Push")
   tourWait 2000
   put tourStackNamed("revNewScriptEditor") into tSE
   if tSE is empty then throw "no script editor opened:" && tourJoin(the openStacks)
   put the long id of field "Script" of group "Editor" of card "Main" of stack tSE into tField
   -- an option changed in the editor, which is kept in memory
   dispatch function "sePrefGet" to stack tSE with "editor,liveerrors"
   put the result into tLive
   dispatch "sePrefSet" to stack tSE with "editor,liveerrors", (tLive is not true)
   -- the command
   scriptTextSize 20
   tourWait 800
   put the effective textSize of tField into tSeen
   if tSeen is not 20 then put "after scriptTextSize 20 the script's text is" && tSeen & "; " after tProblems
   if revIDEGetPreference("cScriptEditor,editor,fontsize") is not 20 then
      put "after scriptTextSize 20 the preference is" && revIDEGetPreference("cScriptEditor,editor,fontsize") & "; " after tProblems
   end if
   dispatch function "sePrefGet" to stack tSE with "editor,liveerrors"
   if the result is not (tLive is not true) then put "scriptTextSize undid an option ticked in the editor; " after tProblems
   tourShotStack tSE, "10-script-editor-text-size"
   -- a refused size
   try
      scriptTextSize "big"
      put "scriptTextSize took" && quote & "big" & quote & "; " after tProblems
   catch tError
   end try
   if revIDEGetPreference("cScriptEditor,editor,fontsize") is not 20 then
      put "a refused size changed the preference to" && revIDEGetPreference("cScriptEditor,editor,fontsize") & "; " after tProblems
   end if
   -- the menu: 14 picked, and ticked when the menu is next built
   put the long id of button "Edit" of group "Menubar" of card "Main" of stack tSE into tMenu
   dispatch "menuPick" to tMenu with "Text Size|14"
   tourWait 800
   put the effective textSize of tField into tSeen
   if tSeen is not 14 then put "after Edit > Text Size > 14 the script's text is" && tSeen & "; " after tProblems
   dispatch "update" to group "Menubar" of card "Main" of stack tSE
   if tab & "!c14" is not in the text of tMenu and "!c" & tab & "14" is not in the text of tMenu then
      put "the Edit menu does not tick the size in use: " & tourJoin(the text of tMenu) & "; " after tProblems
   end if
   tourRecord "INFO script editor text size: the Edit menu has" && the number of lines of the text of tMenu && "lines"
   -- as it was
   dispatch "sePrefSet" to stack tSE with "editor,liveerrors", tLive
   if tWas is an integer then scriptTextSize tWas
   tourWait 500
   close stack tSE
   if tProblems is not empty then throw tProblems
end tour_script_editor_text_size

-- Several selected controls sized together (micmac, openxtalk.org
-- p=27361): a handle of one dragged with the Command or Control key down
-- moves the same edges of the others by as much. The engine sizes the
-- control dragged; the IDE's handlers give its change to the others
-- (revIDEResizeTogetherTrack and Apply, which a drag calls while the mouse
-- is down). Here the first control's rectangle is set as a drag sets it:
-- the others follow its right and bottom edges; none gets smaller than a
-- pixel; a control moved, not sized, leaves the others where they are;
-- and with one control selected nothing is tracked.
on tour_resize_together
   local tStack, i, tProblems, tSeen
   put "OXT Tour Resize Together" into tStack
   if there is a stack tStack then delete stack tStack
   create invisible stack tStack
   set the rect of stack tStack to 200,200,600,500
   repeat with i = 1 to 3
      create button ("b" & i) in card 1 of stack tStack
      set the rect of button ("b" & i) of stack tStack to 20, (20 + (i - 1) * 50), 120, (50 + (i - 1) * 50)
   end repeat
   show stack tStack
   tourWait 400
   choose pointer tool
   set the defaultStack to tStack
   repeat with i = 1 to 3
      set the selected of button ("b" & i) of stack tStack to true
   end repeat
   -- wider and taller
   revIDEResizeTogetherTrack the long id of button "b1" of stack tStack
   set the rect of button "b1" of stack tStack to 20,20,160,60
   revIDEResizeTogetherApply
   put the rect of button "b2" of stack tStack && "|" && the rect of button "b3" of stack tStack into tSeen
   if tSeen is not "20,70,160,110 | 20,120,160,160" then put "sized 40 wider and 10 taller, the others are" && tSeen & "; " after tProblems
   -- far smaller than the others can get
   set the rect of button "b1" of stack tStack to 20,20,21,21
   revIDEResizeTogetherApply
   put the rect of button "b2" of stack tStack && "|" && the rect of button "b3" of stack tStack into tSeen
   if tSeen is not "20,70,21,71 | 20,120,21,121" then put "sized down to a pixel, the others are" && tSeen & "; " after tProblems
   -- moved, not sized
   set the rect of button "b1" of stack tStack to 20,20,160,60
   revIDEResizeTogetherApply
   revIDEResizeTogetherTrack the long id of button "b1" of stack tStack
   set the rect of button "b1" of stack tStack to 50,30,190,70
   revIDEResizeTogetherApply
   put the rect of button "b2" of stack tStack && "|" && the rect of button "b3" of stack tStack into tSeen
   if tSeen is not "20,70,160,110 | 20,120,160,160" then put "after the first was moved, the others are" && tSeen & "; " after tProblems
   -- a control whose lockLocation is true keeps its size, as it does
   -- under the mouse; the others still follow
   set the lockLocation of button "b3" of stack tStack to true
   revIDEResizeTogetherTrack the long id of button "b1" of stack tStack
   set the rect of button "b1" of stack tStack to 50,30,230,90
   revIDEResizeTogetherApply
   put the rect of button "b2" of stack tStack && "|" && the rect of button "b3" of stack tStack into tSeen
   if tSeen is not "20,70,200,130 | 20,120,160,160" then put "with the third control's lockLocation true, the others are" && tSeen & "; " after tProblems
   set the rect of button "b1" of stack tStack to 50,30,190,70
   revIDEResizeTogetherApply
   set the lockLocation of button "b3" of stack tStack to false
   put the rect of button "b2" of stack tStack && "|" && the rect of button "b3" of stack tStack into tSeen
   if tSeen is not "20,70,160,110 | 20,120,160,160" then put "sized back with the third control's lockLocation true, the others are" && tSeen & "; " after tProblems
   -- one control selected
   select button "b1" of stack tStack
   revIDEResizeTogetherTrack the long id of button "b1" of stack tStack
   set the rect of button "b1" of stack tStack to 50,30,250,90
   revIDEResizeTogetherApply
   put the rect of button "b2" of stack tStack && "|" && the rect of button "b3" of stack tStack into tSeen
   if tSeen is not "20,70,160,110 | 20,120,160,160" then put "with one control selected, the others are" && tSeen & "; " after tProblems
   select empty
   choose browse tool
   set the destroyStack of stack tStack to true
   lock messages
   close stack tStack
   unlock messages
   if there is a stack tStack then delete stack tStack
   if tProblems is not empty then throw tProblems
end tour_resize_together

on tour_message_box
   local tMB, tCard, tWaiting
   revIDEOpenPalette "message box"
   tourWait 800
   put revIDEPaletteToStackName("message box") into tMB
   -- opened again, it keeps the window it opened with. A moment after
   -- each openStack its tWDTroubleshooting set the systemWindow, to the
   -- value it had, and the engine made the window again: the Message Box
   -- was drawn twice (bwmilby on the forum, 0.2.8-dp.2 on Linux)
   tourMessageBoxOneWindow tMB
   tourShotStack tMB, "11-message-box"
   -- However often its card is laid out, one positionOpenStacksButton
   -- waits for it, and that one is delivered. Each layout sent one more,
   -- and the IDE lays the card out each time a control anywhere is named:
   -- on Windows the messages waiting came before a press of the mouse,
   -- which reached the Tools palette seconds late (found by the everyday
   -- tasks' drag of a tile, #532)
   put the long id of card "Single Line" of stack tMB into tCard
   repeat 3 times
      dispatch "layoutCard" to tCard
   end repeat
   put tourMessageBoxWaiting() into tWaiting
   tourRecord "INFO message-box after three layouts of its card" && tWaiting && "positionOpenStacksButton waiting"
   if tWaiting is not 1 then
      throw "after three layouts of the Message Box's card" && tWaiting && "positionOpenStacksButton messages wait for it, not one"
   end if
   tourWait 300
   put tourMessageBoxWaiting() into tWaiting
   if tWaiting is not 0 then throw "the positionOpenStacksButton that waited was not delivered:" && tWaiting && "wait still"
   if the right of button "Open Stacks" of group "Stacks" of tCard > the width of stack tMB or the left of button "Open Stacks" of group "Stacks" of tCard < 0 then
      throw "the Message Box's Open Stacks button is not on its card:" && the rect of button "Open Stacks" of group "Stacks" of tCard
   end if
   -- a palette, in front of the windows of the later steps
   close stack tMB
end tour_message_box

-- The Message Box, closed and opened again, has the window it opened
-- with once the messages its openStack sent have been delivered. (The
-- second open is the one checked: by then the stack has the systemWindow
-- of its platform and the preferences, which the first may have to set.)
private command tourMessageBoxOneWindow pMB
   local tOpened, tSettled
   close stack pMB
   revIDEOpenPalette "message box"
   put the windowId of stack pMB into tOpened
   tourWait 500
   put the windowId of stack pMB into tSettled
   tourRecord "INFO message-box opened with window" && tOpened && "and has" && tSettled && "half a second later"
   if tSettled is not tOpened then
      throw "the Message Box's window was made again after it opened (" & tOpened && "then" && tSettled & "): it is drawn twice"
   end if
end tourMessageBoxOneWindow

-- how many positionOpenStacksButton messages wait
function tourMessageBoxWaiting
   local tLine, tCount
   put 0 into tCount
   repeat for each line tLine in the pendingMessages
      if item 3 of tLine is "positionOpenStacksButton" then add 1 to tCount
   end repeat
   return tCount
end tourMessageBoxWaiting

-- the hilite of a Project Browser row while its list does not have the
-- focus (the data view's kDefaultDimmedHiliteColor)
constant kPBDimmed = "212,212,212"

-- With the sample's button shown in it, as Show In Project Browser does:
-- the rows of a stack, a card and controls, with their icons
-- The Project Browser's "Hide stacks" and "Open when OXT-Beyond starts"
-- (its Preferences menu; LittleNemo, openxtalk.org p=27532), both off
-- until chosen: with neither, every stack is listed and the browser is not
-- opened at the start, as before. ide/tests/projectbrowser/hidestacks
-- asks the same of the pieces.
on tour_project_browser_choices
   local tStack, tHidden, tOpen, tNames, tData, tChoices, tProblem
   put revIDEPaletteToStackName("project browser") into tStack
   put revIDEGetPreference("pb_hiddenStacks") into tHidden
   put revIDEGetPreference("pb_openAtStartup") into tOpen
   revIDESetPreference "pb_hiddenStacks", empty
   revIDESetPreference "pb_openAtStartup", empty
   create invisible stack "OXT Tour PB Hidden"
   revIDEOpenPalette "project browser"
   tourWait 800
   try
      if not tourPBListed("OXT Tour PB Hidden") then put "a new stack is not listed with nothing hidden" into tProblem
      if tProblem is empty then
         dispatch function "pbHideStacksChoices" to stack tStack
         put the result into tChoices
         if "OXT Tour PB Hidden" is not among the items of tChoices then \
               put "Hide stacks does not offer the new stack (" & tChoices & ")" into tProblem
      end if
      if tProblem is empty then
         dispatch "preferenceChanged" to stack tStack with "pb_hiddenStacks", "OXT Tour PB Hidden"
         tourWait 300
         if tourPBListed("OXT Tour PB Hidden") then put "a stack picked under Hide stacks is still listed" into tProblem
      end if
      if tProblem is empty then
         tourShotStack tStack, "12c-project-browser-hidden"
         dispatch "preferenceChanged" to stack tStack with "pb_hiddenStacks", "OXT Tour PB Hidden"
         tourWait 300
         if not tourPBListed("OXT Tour PB Hidden") then put "a stack picked again under Hide stacks is not listed again" into tProblem
      end if
      if tProblem is empty and there is a stack "home" then
         close stack tStack
         send "revInternal__OpenProjectBrowserAtStart" to stack "home"
         tourWait 300
         if revIDEPaletteIsVisible("project browser") is true then
            put "the Project Browser opened at the start without being asked to" into tProblem
         else
            revIDESetPreference "pb_openAtStartup", true
            send "revInternal__OpenProjectBrowserAtStart" to stack "home"
            tourWait 800
            if revIDEPaletteIsVisible("project browser") is not true then \
                  put "Open when OXT-Beyond starts did not open the Project Browser" into tProblem
         end if
      end if
   catch tError
      put "error:" && tError into tProblem
   end try
   revIDESetPreference "pb_hiddenStacks", tHidden
   revIDESetPreference "pb_openAtStartup", tOpen
   if there is a stack "OXT Tour PB Hidden" then delete stack "OXT Tour PB Hidden"
   if there is a stack tStack then close stack tStack
   tourRecord "INFO project-browser-choices" && (tProblem is empty)
   if tProblem is not empty then throw tProblem
end tour_project_browser_choices

-- whether the Project Browser's list of stacks has pName
function tourPBListed pName
   local tData
   put revIDEStacksForDataView(1) into tData
   repeat for each element tElement in tData
      if tElement["type"] is "stack" and tElement["name"] is pName then return true
   end repeat
   return false
end tourPBListed

on tour_project_browser
   local tStack, tButton
   put tourSample("Push") into tButton
   put revIDEPaletteToStackName("project browser") into tStack
   revIDEOpenPalette "project browser"
   tourWait 1000
   revIDEShowInProjectBrowser tButton
   tourWait 1000
   if tStack is empty or there is not a stack tStack then throw "no stack for the palette project browser"
   if not the visible of stack tStack then throw "the palette project browser (" & tStack & ") is not visible"
   tourShotStack tStack, "12-project-browser"
   -- OpenXTalk's dark mode inverts the list (the blendExclusion ink) when
   -- the window is dark: right for light rows (Linux), wrong for rows dark
   -- already (Windows), which it showed light grey under dark text
   local tInk, tRows
   put the ink of group "content" of card "list" of stack tStack into tInk
   put revIDEColor("dataView_themedRowColor") into tRows
   tourRecord "INFO the Project Browser's rows" && tRows && "under the ink" && tInk
   if tInk is "blendExclusion" and tRows is not "255,255,255" then
      throw "the Project Browser inverts rows that are dark already (" & tRows & "), so they show light"
   end if
   -- Linux: a hilited row's text stands out from the hilite, the GTK
   -- theme's selection colour, whatever it is (bwmilby, openxtalk.org
   -- p=25550: Ubuntu's yellow and purple): this desktop's, and those two
   local tHilite, tText, tRatio, tHilites
   if the platform is "Linux" then
      put "255,221,0;119,33,111;233,84,32" into tHilites
      if the number of items of the hiliteColor is 3 then put the hiliteColor & ";" before tHilites
      set the itemDelimiter to ";"
      repeat for each item tHilite in tHilites
         set the itemDelimiter to comma
         put revIDEHilitedTextColor(tHilite) into tText
         put tourContrast(tHilite, tText) into tRatio
         tourRecord "INFO the Project Browser's hilited text on" && tHilite & ":" && tText && "(contrast" && tRatio & ")"
         if tRatio < 4.5 then
            close stack tStack
            throw "a hilited Project Browser row's text" && tText && "is unreadable on its hilite" && tHilite && \
                  "(contrast" && tRatio & ")"
         end if
         set the itemDelimiter to ";"
      end repeat
      set the itemDelimiter to comma
   end if
   -- every platform: a selected row's names can be read on the hilites
   -- the Project Browser draws, and the sample's button's row, selected,
   -- shows them so (bwmilby, openxtalk.org p=26171: on macOS and Windows
   -- they were the accentColor, a blue, on the blue hilite; 0.2.7-rc.6.19)
   local tProblem
   put tourPBHiliteProblem(tStack, tButton) into tProblem
   -- its Refresh button: its own tooltip, and its icon, not a corner of
   -- the splash's art (littlenemo, openxtalk.org; 0.2.7-rc.6.19)
   if tProblem is empty then put tourRefreshProblem(tStack) into tProblem
   close stack tStack
   if tProblem is not empty then throw tProblem
end tour_project_browser

-- The Project Browser (pStack is its stack) and pObject, a control it
-- shows: empty when a selected row's names can be read on each hilite the
-- list draws (its own blue, its alternate, and kPBDimmed, the grey of a
-- list that does not have the focus; 2.9 to 1 at least, LiveCode's white
-- on its blue), and the row of pObject, selected, draws its names in the
-- colour revIDEHilitedTextColor gives for its hilite; else the problem.
-- The row's shot is taken while it is selected
function tourPBHiliteProblem pStack, pObject
   local tHilites, tHilite, tText, tRatio, tList, tRow, tControl, tName, tBack
   put revIDEColor("dataView_hiliteColor") & return & revIDEColor("dataView_alternateHiliteColor") & \
         return & kPBDimmed into tHilites
   repeat for each line tHilite in tHilites
      put revIDEHilitedTextColor(tHilite) into tText
      put tourContrast(tHilite, tText) into tRatio
      tourRecord "INFO a selected Project Browser row's names on" && tHilite & ":" && tText && "(contrast" && tRatio & ")"
      if the number of items of tText is not 3 or tRatio < 2.9 then
         return "a selected Project Browser row's names" && tText && "can hardly be read on its hilite" && tHilite && \
               "(contrast" && tRatio & ")"
      end if
   end repeat
   put the long id of group "objectList" of card "list" of stack pStack into tList
   dispatch function "getVisibleRow" to card "list" of stack pStack with pObject
   put the result into tRow
   if tRow is not an integer or tRow < 1 then
      return "the Project Browser shows no row for" && pObject && "(" & tRow & ")"
   end if
   set the dvHilitedRows of tList to tRow
   tourWait 500
   put the dvControlOfRow[tRow] of tList into tControl
   if tControl is empty or there is not a tControl then
      return "the Project Browser drew no row" && tRow && "for" && pObject
   end if
   put the foregroundColor of field "name" of tControl into tName
   put the backgroundColor of graphic "background" of tControl into tBack
   tourShotStack pStack, "12b-project-browser-selected"
   tourRecord "INFO the sample's button's row, selected: names" && tName && "on" && tBack
   set the dvHilitedRows of tList to empty
   if the number of items of tBack is not 3 then
      return "the selected row of" && pObject && "has no hilite of its own (" & tBack & ")"
   end if
   if tName is not revIDEHilitedTextColor(tBack) then
      return "the selected row of" && pObject && "draws its names" && tName && "on its hilite" && tBack & \
            ", not" && revIDEHilitedTextColor(tBack)
   end if
   put tourContrast(tBack, tName) into tRatio
   if tRatio < 2.9 then
      return "the selected row of" && pObject && "draws its names" && tName && "on its hilite" && tBack && \
            "(contrast" && tRatio & ")"
   end if
   return empty
end tourPBHiliteProblem

-- The Project Browser's Refresh button (pStack is its stack): empty when
-- its tooltip names the Project Browser and its icon is revIcons' image,
-- which no image of another stack in memory shadows; else the problem.
-- A button's icon is found by its ID in every stack in memory, and the
-- splash's art, which until 0.2.7-rc.6.19 took the ID of revIcons'
-- "dark-refresh", showed in its place while the splash was in memory, as
-- the web IDE keeps it (littlenemo, openxtalk.org)
function tourRefreshProblem pStack
   local tButton, tIcon, tMain, tSub, tHits, tWant
   put the long id of button "Refresh" of card "list" of stack pStack into tButton
   -- (the tooltip is a property patch of the binary stack, which the
   -- pull requests' screenshot jobs take from the last release: its old
   -- tooltip is recorded, not failed; tools/oxt/ide-stack-patch.sh --check
   -- holds the stack in the repository to the patch)
   if the toolTip of tButton is "Refresh the Application Browser" then
      tourRecord "INFO the Project Browser's Refresh tooltip is the release's stack's:" && the toolTip of tButton
   else if the toolTip of tButton is not "Refresh the Project Browser" then
      return "the Project Browser's Refresh button's tooltip is" && quote & the toolTip of tButton & quote
   end if
   put the icon of tButton into tIcon
   if there is not a stack "revIcons" or there is not an image id tIcon of stack "revIcons" then
      return "the Project Browser's Refresh icon" && tIcon && "is not an image of revIcons"
   end if
   -- white arrows in the dark appearance, dark ones in the light: on the
   -- Mac the stack's own choice, by the window's colour, left the black
   -- arrows in the dark (bwmilby, forum, 2026-11-09); Linux keeps that
   -- choice, which was right there
   if the platform is not "Linux" then
      if revIDEAppearanceIsDark() then put "white-refresh" into tWant
      else put "dark-refresh" into tWant
      tourRecord "INFO the Project Browser's Refresh icon is" && the short name of image id tIcon of stack "revIcons" && "(dark:" && revIDEAppearanceIsDark() & ")"
      if the short name of image id tIcon of stack "revIcons" is not tWant then
         return "the Project Browser's Refresh icon is" && the short name of image id tIcon of stack "revIcons" & ", not" && tWant
      end if
   end if
   repeat for each line tMain in the mainStacks
      repeat for each line tSub in (tMain & return & the substacks of stack tMain)
         if tSub is empty or tSub is "revIcons" then next repeat
         try
            if there is an image id tIcon of stack tSub then
               put tSub & ": " & the short name of image id tIcon of stack tSub & "; " after tHits
            end if
         catch tError
         end try
      end repeat
   end repeat
   if tHits is not empty then
      return "the Project Browser's Refresh icon" && tIcon && "is shadowed by an image of the same ID in" && tHits
   end if
   return empty
end tourRefreshProblem

-- The Application Browser, the App Browser plugin (Tools > Application
-- Browser since 0.2.7-rc.6.18, and Development > Plugins): it
-- lists the user's stacks and leaves itself out (until 0.2.7-rc.6.17 it
-- listed itself among them); its lists are in 13 points (richmond62,
-- openxtalk.org p=26048: they were 11); and its names, links in its
-- stack's linkColor, read on its list, light or dark: the plugin's own
-- mid grey was 4 to 1 on its white list, and on a dark one hardly read
on tour_app_browser
   local tStack, tLine, tCard, tListed, tRect, tTopLeft, tImage, tData, tCount, tBack, tMost, i, tKey, tLink, tRatio
   get tourSample("Push")
   go stack kSample
   tourWait 300
   put "App Browser" into tStack
   revIDEOpenPlugin tStack
   tourWait 1500
   if there is not a stack tStack or not the visible of stack tStack then throw "the App Browser did not open"
   -- the stacks it lists (a stack's line has no card number, its item 2)
   -- and the sample's first card, so that its controls show too
   set the itemDelimiter to tab
   put 0 into tCard
   repeat with tLine = 1 to the number of lines of field "Cards" of card 1 of stack tStack
      get line tLine of field "Cards" of card 1 of stack tStack
      if word 1 to -1 of item 2 of it is empty then
         put word 1 to -1 of item 1 of it & return after tListed
      else if tCard is 0 and kSample is among the lines of tListed then
         put tLine into tCard
      end if
   end repeat
   set the itemDelimiter to comma
   if tCard is not 0 then
      send "revSelectTree" && tCard to field "Cards" of card 1 of stack tStack
      tourWait 800
   end if
   tourShotStack tStack, "12b-app-browser"
   put line 1 to -1 of tListed into tLine
   replace return with ", " in tLine
   tourRecord "INFO the App Browser lists" && tLine & "; its lists in" && \
         the textSize of field "Cards" of card 1 of stack tStack && "and" && \
         the textSize of field "Controls" of card 1 of stack tStack && "points; its links" && the linkColor of stack tStack
   if kSample is not among the lines of tListed then
      close stack tStack
      throw "the App Browser does not list the stack" && kSample
   end if
   if tStack is among the lines of tListed then
      close stack tStack
      throw "the App Browser lists itself among the user's stacks"
   end if
   -- nor the stacks of the IDE's own extensions: until 0.2.7-rc.6.18 the
   -- web IDE's listed the layout guides' library (LittleNemo,
   -- openxtalk.org p=26169; the web tour's tourExtensionStacksNotUsers)
   get tourExtensionStacksListed(tListed)
   if it is not empty then
      close stack tStack
      throw "the App Browser lists the IDE's own extensions' stacks among the user's stacks:" && it
   end if
   if the textSize of field "Cards" of card 1 of stack tStack is not 13 or \
         the textSize of field "Controls" of card 1 of stack tStack is not 13 then
      close stack tStack
      throw "the App Browser's lists are in" && the textSize of field "Cards" of card 1 of stack tStack && \
            "and" && the textSize of field "Controls" of card 1 of stack tStack && "points, not 13"
   end if
   -- its icons larger (richmond62 again; until 0.2.7-rc.6.18 bitmaps 9
   -- to 14 points high): drawn, 20 points for a stack or a control, in
   -- its own stack, in rows 24 high
   tourRecord "INFO the App Browser's rows" && the textHeight of field "Cards" of card 1 of stack tStack && \
         "high; a stack's icon" && tourAppBrowserIcon(tStack, "cMainStackIcon") && \
         "and a button's" && tourAppBrowserIcon(tStack, "cButtonIcon")
   if tourAppBrowserIcon(tStack, "cMainStackIcon") is not "20x20" or \
         tourAppBrowserIcon(tStack, "cButtonIcon") is not "20x20" then
      close stack tStack
      throw "the App Browser's icons are not drawn at 20 points"
   end if
   if the textHeight of field "Cards" of card 1 of stack tStack is not 24 then
      close stack tStack
      throw "the App Browser's rows are" && the textHeight of field "Cards" of card 1 of stack tStack && "high, not 24"
   end if
   -- and in the Tools menu again (richmond62, p=26074), checked while
   -- it is shown
   if not (tourTmMenuChecked("Application Browser") is true) then
      close stack tStack
      throw "Tools > Application Browser is missing, or not checked with the App Browser shown"
   end if
   -- the list's colour, as drawn: the commonest colour inside it (its
   -- left 160 points, without its scroll bars), which its rows' words,
   -- icons and one hilited row leave the most of
   put the rect of field "Cards" of card 1 of stack tStack into tRect
   if the vScrollbar of field "Cards" of card 1 of stack tStack then
      subtract the scrollbarWidth of field "Cards" of card 1 of stack tStack from item 3 of tRect
   end if
   if the hScrollbar of field "Cards" of card 1 of stack tStack then
      subtract the scrollbarWidth of field "Cards" of card 1 of stack tStack from item 4 of tRect
   end if
   put item 1 of tRect + 3 into item 1 of tRect
   put item 2 of tRect + 3 into item 2 of tRect
   put min(item 3 of tRect - 3, item 1 of tRect + 160) into item 3 of tRect
   put item 4 of tRect - 3 into item 4 of tRect
   set the defaultStack to tStack
   put globalLoc(item 1 to 2 of tRect) into tTopLeft
   put item 1 of tTopLeft, item 2 of tTopLeft, item 1 of tTopLeft + item 3 of tRect - item 1 of tRect, \
         item 2 of tTopLeft + item 4 of tRect - item 2 of tRect into tRect
   set the defaultStack to "oxt_ui_tour"
   lock messages
   import snapshot from rect tRect
   put the long id of last image of card 1 of stack "oxt_ui_tour" into tImage
   put the imageData of tImage into tData
   delete tImage
   unlock messages
   repeat with i = 0 to the number of bytes of tData div 4 - 1
      put byteToNum(byte i * 4 + 2 of tData) & comma & byteToNum(byte i * 4 + 3 of tData) & comma & \
            byteToNum(byte i * 4 + 4 of tData) into tKey
      add 1 to tCount[tKey]
   end repeat
   put 0 into tMost
   repeat for each key tKey in tCount
      if tCount[tKey] > tMost then
         put tCount[tKey] into tMost
         put tKey into tBack
      end if
   end repeat
   put tourRGB(the effective linkColor of stack tStack) into tLink
   close stack tStack
   if tBack is empty or the number of items of tLink is not 3 then
      throw "no colour for the App Browser's list (" & tBack & ") or its links (" & tLink & ")"
   end if
   put tourContrast(tLink, tBack) into tRatio
   tourRecord "INFO the App Browser's links" && tLink && "on its list" && tBack && "(contrast" && tRatio & ")"
   if tRatio < 4.5 then
      throw "the App Browser's names" && tLink && "do not read on its list" && tBack && "(contrast" && tRatio & ")"
   end if
end tour_app_browser

-- the lines of pListed (stacks' names) whose stacks are in the IDE's own
-- Extensions folder, joined with commas
function tourExtensionStacksListed pListed
   local tExtensions, tStackName, tTheirs
   put revIDESpecialFolderPath("extensions") & slash into tExtensions
   repeat for each line tStackName in pListed
      if there is a stack tStackName and the effective filename of stack tStackName begins with tExtensions then
         put tStackName & ", " after tTheirs
      end if
   end repeat
   return char 1 to -3 of tTheirs
end tourExtensionStacksListed

-- The size of the App Browser's icon its property pProp names, as
-- "<width>x<height>", when it is the icon drawn in its own stack
-- (revIDEAppBrowserIcons); else empty
function tourAppBrowserIcon pStack, pProp
   local tId
   put the pProp of stack pStack into tId
   if tId is not an integer then return empty
   if there is not an image id tId of stack pStack then return empty
   if the short name of image id tId of stack pStack is not ("oxt" & pProp) then return empty
   return the width of image id tId of stack pStack & "x" & the height of image id tId of stack pStack
end tourAppBrowserIcon

-- The WCAG contrast ratio of two RGB colours
function tourContrast pOne, pTwo
   local tL1, tL2
   put tourLuminance(pOne) into tL1
   put tourLuminance(pTwo) into tL2
   return round((max(tL1, tL2) + 0.05) / (min(tL1, tL2) + 0.05), 2)
end tourContrast

function tourLuminance pColour
   local tL, i, tV
   put 0 into tL
   repeat with i = 1 to 3
      put item i of pColour / 255 into tV
      if tV <= 0.03928 then put tV / 12.92 into tV
      else put ((tV + 0.055) / 1.055) ^ 2.4 into tV
      add tV * item i of "0.2126,0.7152,0.0722" to tL
   end repeat
   return tL
end tourLuminance

-- As Help > Dictionary does: LiveCode's Dictionary, the default, in a
-- palette with a browser widget, or in the system's browser where there is
-- no browser widget (revIDEBrowserWidgetUnavailable); the text dictionary
-- when Preferences > Dictionary chooses it (cDictionaryDisplayMethod)
on tour_dictionary
   local tBefore, tNew, tBlank, tError
   put the openStacks into tBefore
   send "mbNewDictionaryDisplay" to stack "revMenuBar"
   if the cDictionaryDisplayMethod of stack "revPreferences" is not true and revIDEBrowserWidgetUnavailable() then
      tourDictionaryPage
      exit tour_dictionary
   end if
   repeat 40 times
      put tourNewStack(tBefore) into tNew
      if tNew is not empty then exit repeat
      tourWait 500
   end repeat
   if tNew is empty then throw "no dictionary window opened"
   tourWait 4000
   if tNew is revIDEPaletteToStackName("dictionary") then
      -- (a check that fails closes the Dictionary, as one that passes
      -- does, once the screen is snapped: left open, the next step,
      -- guides, saw no new window open and failed too, "no dictionary
      -- window opened", on the nightly build of 2026-12-12)
      try
         tourDictionaryData tNew
         tourDictionaryHistory tNew
      catch tError
         try
            tourShotScreen "zz-dictionary-failed"
         catch tBlank
         end try
         if there is a stack tNew and the mode of stack tNew is not 0 then close stack tNew
         throw tError
      end try
      put tourDictionaryBlank(tNew, "as it opened") into tBlank
   else
      tourDictionaryEntry tNew, "try control structure.txt"
   end if
   tourShotStack tNew, "13-dictionary"
   if tBlank is not empty then tourDictionaryWhy tNew
   close stack tNew
   if tBlank is not empty then throw tBlank
end tour_dictionary

-- The Dictionary opens where it was last, with the entries looked up
-- before in its history, the newest first (richmond62 and bwmilby,
-- openxtalk.org p=27234, p=27237): it opened on "$" every time with an
-- empty history, and listed its history oldest first. Two entries are
-- looked up, the window is closed and Help > Dictionary opens it again:
-- the page must show the last one, "try" (which the snapshot shows too),
-- and its History menu must list "try" above "answer". An IDE from
-- before this has no dictionaryHistory handler, and the check says so
-- and leaves it be.
command tourDictionaryHistory pStack
   local tKept, tReport, tError, tKnows
   if "dictionaryHistory" is not among the lines of the javascriptHandlers of widget "Dictionary" of stack pStack then
      tourRecord "INFO LiveCode's Dictionary keeps no history in this IDE: not checked"
      exit tourDictionaryHistory
   end if
   put revIDEGetPreference("cDictionaryHistory") into tKept
   try
      get tourPageReport(pStack, "goEntryName('livecode_script','answer','command');" & \
            "goEntryName('livecode_script','try','control structure');" & \
            "setTimeout(function(){liveCode.oxtTourReport('looked up');},500);")
      if it is not "looked up" then throw "the page did not look up two entries (" & it & ")"
      if "%22answer%22" is not in revIDEGetPreference("cDictionaryHistory") then
         throw "the IDE did not keep the entries looked up (" & revIDEGetPreference("cDictionaryHistory") & ")"
      end if
      close stack pStack
      tourWait 500
      send "mbNewDictionaryDisplay" to stack "revMenuBar"
      repeat 40 times
         if the mode of stack pStack is not 0 then exit repeat
         tourWait 500
      end repeat
      if the mode of stack pStack is 0 then throw "the Dictionary did not open again"
      -- the entry shown, then the History menu's lines from the top; the
      -- page gets its history once it has shown its first entry, which a
      -- slow machine takes a while to reach (the Intel Mac of the checks),
      -- so it is asked until it shows the entry, for half a minute
      repeat 10 times
         tourWait 3000
         try
            put tourPageReport(pStack, "liveCode.oxtTourReport(history_selected_entry().name+'\n'+" & \
                  "$('#lcdoc_history_list li').map(function(){return $(this).text();}).get().join('\n'))") into tReport
         catch tError
            put empty into tError
            put empty into tReport
         end try
         if line 1 of tReport is "try" then exit repeat
      end repeat
   catch tError
   end try
   if tError is not empty then
      revIDESetPreference "cDictionaryHistory", tKept
      throw "LiveCode's Dictionary, opened again: " & tourJoin(tError)
   end if
   if line 1 of tReport is not "try" then
      -- (what the page knows of its history says where it was lost: never
      -- given, given and not restored, or never asked for; a page from
      -- before history_debug says nothing more)
      try
         put tourPageReport(pStack, "liveCode.oxtTourReport(typeof history_debug === 'function' ? history_debug() : 'no history_debug')") into tKnows
      catch tError
         put "the page did not say (" & line 1 of tError & ")" into tKnows
      end try
      throw "LiveCode's Dictionary opened again on" && quote & line 1 of tReport & quote & ", not on the entry it showed last, try" \
            & "; the page: " & tKnows & "; the IDE keeps" && the number of chars of revIDEGetPreference("cDictionaryHistory") && "characters of history"
   end if
   if not (line 2 of tReport begins with "try ") or not (line 3 of tReport begins with "answer ") then
      throw "LiveCode's Dictionary's History does not list the newest first: " & line 2 of tReport & "; " & line 3 of tReport
   end if
   tourRecord "INFO LiveCode's Dictionary opened again on try, its History:" && line 2 of tReport & ";" && line 3 of tReport
end tourDictionaryHistory

-- LiveCode's Dictionary must draw its page, which on Windows in the dark
-- appearance it did not: its window was blank in the tour's 13-dictionary
-- from rc.6.11 to rc.6.15 (the window at 14,100, where it opens once a
-- run has moved it to fit the 1024-point screen), while the page's data
-- checks passed (tourDictionaryData reads the page, not the screen). The
-- page's part of the screen (the palette's contentRect, less the Tools
-- palette where it is in front) must hold more than one colour: a blank
-- page is a single one. Empty when it does; else what is wrong, with what
-- the window and its browser widget were (pWhen: when it was read)
function tourDictionaryBlank pStack, pWhen
   local tSpread
   tourUnlockScreen "dictionary"
   put tourDictionarySpread(pStack) into tSpread
   tourRecord "INFO LiveCode's Dictionary" && pWhen & ":" && tourDictionaryState(pStack) & \
         "; its page's lightness spreads over" && tSpread
   if tSpread is not a number then return "LiveCode's Dictionary: its page could not be read (" & tSpread & ")"
   if tSpread >= 48 then return empty
   return "LiveCode's Dictionary draws nothing where its page is" && pWhen && "(lightness spread" && \
         tSpread & ";" && tourDictionaryState(pStack) & ")"
end tourDictionaryBlank

-- The rects of the Dictionary's window and of its browser widget, whether
-- the widget is shown, the lockScreen and the page's address
function tourDictionaryState pStack
   local tWidget
   if there is not a widget "Dictionary" of stack pStack then return "no browser widget"
   put the long id of widget "Dictionary" of stack pStack into tWidget
   return "window" && the rect of stack pStack && "content" && the contentRect of stack pStack && \
         "widget" && the rect of tWidget && "visible" && the visible of tWidget && \
         "lockScreen" && the lockScreen && "url" && the url of tWidget
end tourDictionaryState

-- How far the lightness of the page's part of the screen spreads (the
-- lightest point less the darkest, of points 6 apart): 0 for one colour.
-- The part is the window's contentRect, on the screen, 8 points in, less
-- what the Tools palette covers at its left
function tourDictionarySpread pStack
   local tRect, tContent, tScreen, tTools, tDefault, tImage, tMin, tMax, tX, tY, tLum
   put the rect of stack pStack into tRect
   put the contentRect of stack pStack into tContent
   put the screenRect into tScreen
   put item 1 of tRect + item 1 of tContent + 8, item 2 of tRect + item 2 of tContent + 8, \
         min(item 1 of tRect + item 3 of tContent - 8, item 3 of tScreen - 4), \
         min(item 2 of tRect + item 4 of tContent - 8, item 4 of tScreen - 4) into tRect
   if there is a stack "revTools" and the mode of stack "revTools" is not 0 and the visible of stack "revTools" then
      put the effective rect of stack "revTools" into tTools
      if item 1 of tTools <= item 1 of tRect and item 3 of tTools > item 1 of tRect \
            and item 2 of tTools < item 4 of tRect and item 4 of tTools > item 2 of tRect then
         put item 3 of tTools + 4 into item 1 of tRect
      end if
   end if
   if item 3 of tRect - item 1 of tRect < 40 or item 4 of tRect - item 2 of tRect < 40 then
      return "no room: the page's part is" && tRect
   end if
   put the defaultStack into tDefault
   set the defaultStack to "oxt_ui_tour"
   lock messages
   import snapshot from rect tRect
   put the long id of last image of card 1 of stack "oxt_ui_tour" into tImage
   put the width of tImage into sPixWidth
   put the height of tImage into sPixHeight
   put the imageData of tImage into sPixData
   delete tImage
   unlock messages
   set the defaultStack to tDefault
   if sPixWidth < 1 or the number of bytes of sPixData < sPixWidth * sPixHeight * 4 then
      return "no pixels of" && tRect
   end if
   put 255 into tMin
   put 0 into tMax
   repeat with tY = 0 to sPixHeight - 1 step 6
      repeat with tX = 0 to sPixWidth - 1 step 6
         put tourLum(tX, tY) into tLum
         put min(tMin, tLum) into tMin
         put max(tMax, tLum) into tMax
      end repeat
   end repeat
   return tMax - tMin
end tourDictionarySpread

-- After a blank page's snapshot, for the record: whether the page draws
-- once the window gets a resizeStack, as browserNavigateComplete gives it
-- (revdictionarybehavior.livecodescript sets the widget's rect to 0,0,0,0
-- as the window opens, and to the contentRect on that message)
command tourDictionaryWhy pStack
   local tError
   try
      dispatch "resizeStack" to stack pStack
      tourWait 1500
      get tourDictionaryBlank(pStack, "after a resizeStack")
   catch tError
      tourRecord "INFO LiveCode's Dictionary after a resizeStack:" && tourJoin(tError)
   end try
end tourDictionaryWhy

-- The text dictionary, as Help > Dictionary opens it when
-- Preferences > Dictionary chooses it, on an entry that
-- tools/oxt/text_dictionary.py wrote; the preferences are restored after
on tour_text_dictionary
   local tMethod, tQuick, tBefore, tNew, tError
   put the cDictionaryDisplayMethod of stack "revPreferences" into tMethod
   put the cQuickDictionary of stack "revPreferences" into tQuick
   set the cDictionaryDisplayMethod of stack "revPreferences" to true
   set the cQuickDictionary of stack "revPreferences" to false
   try
      put the openStacks into tBefore
      send "mbNewDictionaryDisplay" to stack "revMenuBar"
      repeat 40 times
         put tourNewStack(tBefore) into tNew
         if tNew is not empty then exit repeat
         tourWait 500
      end repeat
      if tNew is empty then throw "no text dictionary window opened"
      if there is not a field "styledTextField" of card 1 of stack tNew then
         throw tNew && "opened, not the text dictionary"
      end if
      tourWait 2000
      tourDictionaryEntry tNew, "try control structure.txt"
      tourShotStack tNew, "13-dictionary-text"
      close stack tNew
   catch tError
   end try
   set the cDictionaryDisplayMethod of stack "revPreferences" to tMethod
   set the cQuickDictionary of stack "revPreferences" to tQuick
   if tError is not empty then throw tError
end tour_text_dictionary

-- LiveCode's Dictionary in the palette pStack: its page must list the
-- entries of both languages, with the docs of the extensions that the IDE
-- loaded (each a library of its own; the widgets' among them)
command tourDictionaryData pStack
   local tError, tData, tEntry, tLine, tScript, tBuilder
   try
      -- one line per API: its name, entries, libraries and widget libraries
      put tourPageReport(pStack, "liveCode.oxtTourReport(dictionary_data.docs.map(function(d){" & \
            "var n={};d.doc.forEach(function(e){n[e.library||'']=1;});var l=Object.keys(n);" & \
            "return [d.name,d.doc.length,l.length,l.filter(function(k){return k.indexOf('com.livecode.widget.')==0;}).length].join(' ');" & \
            "}).join('\n'))") into tData
      -- then the entry of the text dictionary's snapshot, as a click on it
      -- in the list shows it, so that each build's snapshot shows the
      -- same one: the page must show its text
      put tourPageReport(pStack, "goEntryName('livecode_script','try','control structure');" & \
            "setTimeout(function(){liveCode.oxtTourReport(document.body.innerText.indexOf(" & \
            "'series of statements and handle any error messages')>=0?'shown':'not shown');},1000);") into tEntry
   catch tError
      throw "LiveCode's Dictionary: " & tourJoin(tError)
   end try
   if tData is empty then throw "LiveCode's Dictionary did not report its data"
   if tEntry is not "shown" then throw "LiveCode's Dictionary does not show the entry try (" & tEntry & ")"
   tourRecord "INFO LiveCode's Dictionary shows the entry try"
   repeat for each line tLine in tData
      tourRecord "INFO LiveCode's Dictionary" && word 1 of tLine & ":" && word 2 of tLine && "entries," && \
            word 3 of tLine && "libraries (" & word 4 of tLine && "widgets)"
      if word 1 of tLine is "livecode_script" then put tLine into tScript
      if word 1 of tLine is "livecode_builder" then put tLine into tBuilder
   end repeat
   -- (OXT-Beyond 0.2.4: 3162 and 609 entries, 18 widgets)
   if not (word 2 of tScript >= 2500) then throw "LiveCode's Dictionary has too few xTalk Script entries:" && word 2 of tScript
   if not (word 4 of tScript >= 10) then throw "LiveCode's Dictionary has too few widgets:" && word 4 of tScript
   if not (word 2 of tBuilder >= 500) then throw "LiveCode's Dictionary has too few xTalk Builder entries:" && word 2 of tBuilder
end tourDictionaryData

-- The guides, in the Guide tab of LiveCode's Dictionary: each once (the
-- docs builder makes them from docs/guides and ide/Documentation/guides,
-- which had copies of the same guides), and the Printing guide with its
-- images, which are in Documentation/guides/images
on tour_guides
   local tBefore, tNew, tData, tError
   if the cDictionaryDisplayMethod of stack "revPreferences" is true or revIDEBrowserWidgetUnavailable() then
      tourRecord "INFO the guides are not checked: no browser widget shows LiveCode's Dictionary"
      exit tour_guides
   end if
   put the openStacks into tBefore
   send "mbNewDictionaryDisplay" to stack "revMenuBar"
   repeat 40 times
      put tourNewStack(tBefore) into tNew
      if tNew is not empty then exit repeat
      tourWait 500
   end repeat
   if tNew is empty then throw "no dictionary window opened"
   if tNew is not revIDEPaletteToStackName("dictionary") then throw tNew && "opened, not LiveCode's Dictionary"
   tourWait 4000
   dispatch "showGuides" to stack tNew
   -- (the guides' page, once the widget shows it: a fixed wait of 4 s was
   -- not always enough on Linux, and the page then did not report)
   repeat 40 times
      if tourGuidesPageIn(tNew) then exit repeat
      tourWait 500
   end repeat
   -- the guides (but those of extensions), the guides named twice, and the
   -- images of the Printing guide and how many of them loaded, once the
   -- page has its guides (looked for every 250 ms, for 15 s)
   try
      put tourPageReport(tNew, "(function(){var t0=Date.now();function go(){" & \
            "if(typeof tUserGuideData==='undefined'||typeof loadGuide!=='function'){" & \
            "if(Date.now()-t0<15000)setTimeout(go,250);return;}" & \
            "var g=tUserGuideData.guides,n={},t=[],d=[],p=-1;" & \
            "g.forEach(function(v,i){if(v.name=='printing')p=i;if(v.group=='Extensions')return;" & \
            "t.push(v['display name']);if(n[v['display name']])d.push(v['display name']);n[v['display name']]=1;});" & \
            "if(p<0){liveCode.oxtTourReport(t.length+' 0 0 '+(d.join(',')||'-'));}else{loadGuide(p);" & \
            "setTimeout(function(){var m=document.querySelectorAll('#documentation img'),k=0;" & \
            "for(var i=0;i<m.length;i++){if(m[i].complete&&m[i].naturalWidth>0)k++;}" & \
            "liveCode.oxtTourReport(t.length+' '+m.length+' '+k+' '+(d.join(',')||'-'));},2000);}" & \
            "}go();})();") into tData
   catch tError
      close stack tNew
      throw "the guides: " & tourJoin(tError)
   end try
   if tData is empty then
      -- (closed, as a step that passes closes it, for the steps after)
      close stack tNew
      throw "the guides: the page did not report them"
   end if
   tourRecord "INFO the guides:" && word 1 of tData && "guides; Printing shows" && word 3 of tData && "of its" && \
         word 2 of tData && "images"
   if word 4 to -1 of tData is not "-" then throw "the guides: named twice:" && word 4 to -1 of tData
   -- (OXT-Beyond 0.2.4: 16 guides; Printing has 11 images)
   if not (word 1 of tData >= 12) then throw "the guides: too few:" && word 1 of tData
   if not (word 2 of tData > 0) then throw "the guides: no Printing guide, or it shows no images"
   if word 3 of tData is not word 2 of tData then
      throw "the guides: the Printing guide shows" && word 3 of tData && "of its" && word 2 of tData && "images"
   end if
   tourShotStack tNew, "13-guides"
   close stack tNew
end tour_guides

-- Runs the JavaScript pJS in the page of the browser widget "Dictionary"
-- of pStack and returns the data it gives liveCode.oxtTourReport (empty
-- after 10 seconds without it): a JavaScript handler of the widget, which
-- a frontscript of this stack handles (do ... in widget returns nothing)
function tourPageReport pStack, pJS
   local tDefault, tHandlers, tError, tData, tTry
   if there is not a widget "Dictionary" of stack pStack then
      throw pStack && "has no browser widget"
   end if
   put the defaultStack into tDefault
   set the defaultStack to "oxt_ui_tour"
   lock messages
   if there is not a button "oxt_ui_tour_report" then create invisible button "oxt_ui_tour_report"
   set the script of button "oxt_ui_tour_report" to "on oxtTourReport pData" & return & \
         "   dispatch " & quote & "tourReported" & quote & " to stack " & quote & "oxt_ui_tour" & quote & " with pData" & return & \
         "end oxtTourReport"
   insert the script of button "oxt_ui_tour_report" into front
   unlock messages
   set the defaultStack to tDefault
   put the javascriptHandlers of widget "Dictionary" of stack pStack into tHandlers
   set the javascriptHandlers of widget "Dictionary" of stack pStack to tHandlers & return & "oxtTourReport"
   put empty into sReport
   -- (run up to three times, 20 s each: a script run in a page the widget
   -- is still loading, or leaving, is lost with it, and the guides step
   -- then failed with "the page did not report them" on Linux; an answer
   -- from any of the runs is taken)
   repeat with tTry = 1 to 3
      put empty into tError
      try
         do pJS in widget "Dictionary" of stack pStack
         repeat 80 times
            if sReport is not empty then exit repeat
            tourWait 250
         end repeat
      catch tError
         tourWait 1000
      end try
      if sReport is not empty then exit repeat
      if tError is empty then
         tourRecord "INFO" && pStack & "'s page did not answer (try" && tTry & ")"
      else
         tourRecord "INFO" && pStack & "'s page did not answer (try" && tTry & ":" && tourJoin(tError) & ")"
      end if
   end repeat
   put sReport into tData
   set the javascriptHandlers of widget "Dictionary" of stack pStack to tHandlers
   remove the script of button "oxt_ui_tour_report" of stack "oxt_ui_tour" from front
   if tData is empty and tError is not empty then throw tError
   return tData
end tourPageReport

on tourReported pData
   put pData into sReport
end tourReported

-- whether the Dictionary's widget shows the guides' page (its htmlText is
-- read from the page itself; an error, as a page loading may give, is no)
function tourGuidesPageIn pStack
   local tHtml
   try
      put the htmlText of widget "Dictionary" of stack pStack into tHtml
   catch tHtml
      return false
   end try
   return tHtml contains "id=" & quote & "documentation" & quote
end tourGuidesPageIn

-- LiveCode's Dictionary in the system's browser, where there is no browser
-- widget: the page the IDE wrote for it, and its data
command tourDictionaryPage
   local tPage, tData, tBytes
   put revIDEGetDictionaryUrl("api") into tPage
   put revIDESpecialFolderPath("documentation cache") & "/built_api.js" into tData
   if there is not a file tPage then throw "LiveCode's Dictionary: no page" && tPage
   if there is a file tData then put the number of bytes of URL ("binfile:" & tData) into tBytes
   -- (OXT-Beyond 0.2.4: about 6 MB)
   if not (tBytes > 1000000) then throw "LiveCode's Dictionary: no data in" && tData
   tourRecord "INFO LiveCode's Dictionary opens in the system's browser:" && tPage && "(data" && tBytes && "bytes)"
end tourDictionaryPage

-- The dictionary stack opens on an entry picked at random: it shows the
-- entry pFile instead, as a click on it in the list does, so that each
-- build's snapshot shows the same one. The entry has a parameter list,
-- whose bullets are UTF-8 in the file and showed as two or three wrong
-- characters each when the dictionary read it as native text, and a link
-- of one word and one of two in its description, which must be linked
-- whole: the link of two words was linked as "er[ror]".
command tourDictionaryEntry pStack, pFile
   local tPath, tText, tPhrase, tOffset, tLink, tStart
   if there is not a button "load" of card 1 of stack pStack \
         or there is not a field "path" of card 1 of stack pStack \
         or there is not a field "styledTextField" of card 1 of stack pStack then
      tourRecord "INFO" && pStack && "is not the dictionary stack: its entry stays"
      exit tourDictionaryEntry
   end if
   put the effective filename of stack pStack into tPath
   set the itemDelimiter to slash
   put item 1 to -2 of tPath & "/exports/xtalk/resaved/" & pFile into tPath
   set the itemDelimiter to comma
   if there is not a file tPath then throw "no dictionary entry" && tPath
   put tPath into field "path" of card 1 of stack pStack
   send "mouseDown" to button "load" of card 1 of stack pStack
   tourWait 1500
   if numToCodepoint(0x2022) is not in field "styledTextField" of card 1 of stack pStack then
      throw "the dictionary entry" && pFile && "shows no bullet: its text was not read as UTF-8"
   end if
   put the text of field "styledTextField" of card 1 of stack pStack into tText
   put "series of statements and handle any error messages" into tPhrase
   put offset(tPhrase, tText) into tOffset
   if tOffset is 0 then throw "the dictionary entry" && pFile && "does not say:" && tPhrase
   repeat for each item tLink in "statements,error messages"
      put tOffset + offset(tLink, tPhrase) - 1 into tStart
      if the textStyle of char tStart to tStart + the number of chars in tLink - 1 \
            of field "styledTextField" of card 1 of stack pStack is not "link" then
         throw "the dictionary entry" && pFile && "does not link" && quote & tLink & quote && "whole"
      end if
   end repeat
   tourRecord "INFO dictionary entry" && pFile
end tourDictionaryEntry

-- The Object Sizes pane's "Text size of a new stack" (micmac,
-- openxtalk.org p=27029): with none chosen the field shows 16 and a new
-- stack has a textSize of 16, as every new stack had before; a size typed
-- there is the next new stack's; what is no size is 16 again; and Reset
-- Object Sizes goes back to none chosen. The preference is left as found.
function tourNewStackTextSize pStack
   local tFails, tWas, tField, tSeen
   put revIDEGetPreference("cNewStackTextSize") into tWas
   if there is not a field "cNewStackTextSize" of group "Object Sizes" of card "Object Sizes" of stack pStack then
      return "the Object Sizes pane has no field for the text size of a new stack" & return
   end if
   put the long id of field "cNewStackTextSize" of group "Object Sizes" of card "Object Sizes" of stack pStack into tField
   -- none chosen
   revIDESetPreference "cNewStackTextSize", empty
   dispatch "updateDefaultSizeFields" to card "Object Sizes" of stack pStack
   if the text of tField is not 16 then put "with no size chosen the pane shows" && quote & the text of tField & quote & ", not 16" & return after tFails
   put tourNewStackTextSizeMade() into tSeen
   if tSeen is not 16 then put "with no size chosen a new stack's textSize is" && quote & tSeen & quote & ", not 16" & return after tFails
   -- a size typed in the pane
   set the text of tField to 13
   send "closeField" to tField
   put tourNewStackTextSizeMade() into tSeen
   if tSeen is not 13 then put "with 13 typed in the pane a new stack's textSize is" && quote & tSeen & quote & return after tFails
   -- what is no size
   set the text of tField to "huge"
   send "closeField" to tField
   put tourNewStackTextSizeMade() into tSeen
   if tSeen is not 16 then put "with a word typed in the pane a new stack's textSize is" && quote & tSeen & quote & ", not 16" & return after tFails
   -- Reset Object Sizes
   set the text of tField to 20
   send "closeField" to tField
   send "mouseUp" to button "Reset Object Sizes" of card "Object Sizes" of stack pStack
   if revIDEGetPreference("cNewStackTextSize") is not empty or the text of tField is not 16 then
      put "after Reset Object Sizes the size is" && quote & revIDEGetPreference("cNewStackTextSize") & quote && "and the pane shows" && quote & the text of tField & quote & return after tFails
   end if
   revIDESetPreference "cNewStackTextSize", tWas
   dispatch "updateDefaultSizeFields" to card "Object Sizes" of stack pStack
   tourRecord "INFO new stack text size: checked in the Object Sizes pane"
   return tFails
end tourNewStackTextSize

-- the textSize of a stack that File > New Stack makes, which is closed again
function tourNewStackTextSizeMade
   local tBefore, tStack, tSize
   put the openStacks into tBefore
   revIDENewMainstack 300, 200
   tourWait 600
   put "none made" into tSize
   repeat for each line tStack in the openStacks
      if tStack is among the lines of tBefore then next repeat
      if tStack begins with "Untitled" then
         put the textSize of stack tStack into tSize
         set the destroyStack of stack tStack to true
         lock messages
         close stack tStack
         unlock messages
         if there is a stack tStack then delete stack tStack
         exit repeat
      end if
   end repeat
   return tSize
end tourNewStackTextSizeMade

on tour_preferences
   local tStack, tPane, tIndex, tMenu, tItem, tNeed, tFails, tPath, tShown, tSeen
   put revIDEPaletteToStackName("preferences") into tStack
   tourLabelInksReset
   revIDEOpenPalette "preferences"
   tourWait 1500
   if there is not a stack tStack or not the visible of stack tStack then throw "Preferences did not open"
   -- each pane, as a click on its name in the list on the left does
   put 0 into tIndex
   repeat for each line tPane in the text of field "Menu" of stack tStack
      if tPane is empty then next repeat
      add 1 to tIndex
      dispatch "revPrefsGoSection" to stack tStack with tPane
      tourWait 700
      tourShotStack tStack, "14-preferences-" & format("%02d", tIndex) & "-" & tourFileName(tPane)
      -- two panes' words that the pictures of 0.2.7 showed wrong
      -- (a pane by its name as the picture's file has it: the list's lines
      -- are indented)
      if tourFileName(tPane) is "debug-properties" then
         put tourDebugPropertyNames(tStack) after tFails
         put true into tSeen["debug-properties"]
      end if
      if tourFileName(tPane) is "mobile-support" then
         put tourJDKTip(tStack) after tFails
         put true into tSeen["mobile-support"]
      end if
      if tourFileName(tPane) is "object-sizes" then
         put tourNewStackTextSize(tStack) after tFails
         put true into tSeen["object-sizes"]
      end if
      tourLabelInks tStack
      put tourButtonsWhole(tStack) after tFails
      put tourFieldsWhole(tStack) after tFails
   end repeat
   if tSeen["object-sizes"] is not true then put "Preferences has no object-sizes pane to look at" & return after tFails
   repeat for each item tPane in "debug-properties,mobile-support"
      if tSeen[tPane] is not true then put "Preferences has no" && tPane && "pane to look at" & return after tFails
   end repeat
   -- each disabled check box's and radio button's words fainter than an
   -- enabled one's, and seen (tourDisabledLabels)
   put tourDisabledLabels("Preferences") after tFails
   -- The Automatic Updates pane shows no "Summary of last update": the one
   -- it showed, from Toolset/palettes/updates/whatsnew.txt, was OpenXTalk
   -- Lite's notes of its own update ("respring implemented for updater"),
   -- which the package no longer carries. Release Notes, below it, has
   -- what each release changes
   if the visible of field "updNote" of card "Automatic Updates" of stack tStack and \
         field "updNote" of card "Automatic Updates" of stack tStack is not empty then
      put line 1 to 4 of field "updNote" of card "Automatic Updates" of stack tStack into tItem
      put "the Automatic Updates pane shows a summary of an update that is not this release's:" && tourJoin(tItem) & \
            return after tFails
   end if
   -- The Script Editor pane's colour scheme menu shows its longest choice,
   -- "Follow System Appearance", whole (bwmilby, openxtalk.org p=25582: it
   -- was cut off in 146 pixels): the text, measured in the button's own
   -- font, and what the engine adds for the menu's margins and its arrow
   -- (its formattedWidth less its label's text; on Linux the arrow takes
   -- more than the 16 pixels this step allowed before, and it ran over the
   -- last letter)
   -- (the formatted properties are of a control that is open: on the
   -- pane that shows)
   dispatch "revPrefsGoSection" to stack tStack with "Script Editor"
   tourWait 300
   put the long id of button "Colorization Scheme" of card "Script Editor" of stack tStack into tMenu
   put the formattedWidth of tMenu - measureText(the label of tMenu, tMenu) into tItem
   put 0 into tNeed
   repeat for each line tPane in the text of tMenu
      put max(tNeed, measureText(tPane, tMenu) + tItem) into tNeed
   end repeat
   tourRecord "INFO preferences colour scheme menu: width" && the width of tMenu & ", needs" && tNeed && \
         "(margins and arrow" && tItem & ")"
   if the width of tMenu < tNeed then
      put "the Script Editor pane's colour scheme menu is" && the width of tMenu && \
            "pixels wide; its longest choice needs" && tNeed & return after tFails
   end if
   -- and on Linux each choice ends clear of the menu's arrow, as it shows
   if the platform is "Linux" then
      repeat for each line tPane in the text of tMenu
         if tPane is empty or tPane begins with "-" then next repeat
         get tourMenuWordsClear(tMenu, tPane)
         if it is not empty then put "the Script Editor pane's colour scheme menu" && it & return after tFails
      end repeat
   end if
   -- The line under every pane that says where the preferences are saved
   -- (field "prefloc", filled by updPrefPath in field "Menu") shows a path
   -- too long for it with "..." for folders in its middle, and the whole
   -- path in its tooltip. On Windows, where the user's name is part of
   -- the path, it ran off the window's edge (the build of adc572e45 on
   -- GitHub's Windows machine: its words needed 473 pixels of 423). A
   -- long path is tried on every platform (prefPathFit), then updPrefPath
   -- puts the real one back
   put "/a-folder-with-a-long-name/another-folder-with-a-long-name/a-third-folder/preferences/oxt-beyond7.rev" \
         into tPath
   dispatch "prefPathFit" to field "Menu" of group "Navigation" of stack tStack with tPath
   put line 2 of field "prefloc" of group "Navigation" of stack tStack into tShown
   put the formattedWidth of line 2 of field "prefloc" of group "Navigation" of stack tStack into tNeed
   tourRecord "INFO preferences path: a long one is shown as" && tShown & "," && tNeed && "wide in" && \
         the width of field "prefloc" of group "Navigation" of stack tStack & ", tooltip" && \
         the tooltip of field "prefloc" of group "Navigation" of stack tStack
   if the tooltip of field "prefloc" of group "Navigation" of stack tStack is not tPath or \
         "/.../" is not in tShown or not (tShown ends with "/preferences/oxt-beyond7.rev") or \
         tNeed + 2 * item 1 of the margins of field "prefloc" of group "Navigation" of stack tStack > \
         the width of field "prefloc" of group "Navigation" of stack tStack then
      put "the line that says where the preferences are saved does not fit a long path:" && tShown && \
            "is" && tNeed && "pixels wide in" && the width of field "prefloc" of group "Navigation" of stack tStack & \
            ", its tooltip is" && quote & the tooltip of field "prefloc" of group "Navigation" of stack tStack & \
            quote & return after tFails
   end if
   dispatch "updPrefPath" to field "Menu" of group "Navigation" of stack tStack
   close stack tStack
   -- each that failed, the words of each pane's buttons and labels among
   -- them, together
   if tFails is not empty then throw line 1 to -1 of tFails
end tour_preferences

-- The Debug Properties pane's list draws each property's name, the part in
-- square brackets, on the IDE's selection blue, and the name's words stand
-- out from that blue. They were the accentColor on it: blue on blue, in the
-- light and the dark appearance (the IDE screenshots of 0.2.7, seen in the
-- review for 0.2.8-dp.1). They are the colour the IDE gives a selected
-- row's words now (revIDEHilitedTextColor: white on it on macOS and
-- Windows, 3 to 1, and black on Linux). Read from the first name of the
-- list, as the pane's script left it. Empty, or why not
function tourDebugPropertyNames pStack
   local tField, tText, tIndex, tLine, tFrom, tInk, tBack, tRatio
   put the long id of field "fPREFFS" of card "Debug Properties" of stack pStack into tField
   put 0 into tIndex
   repeat for each line tText in the text of tField
      add 1 to tIndex
      if offset("[", tText) > 0 and offset("]", tText) > offset("[", tText) then
         put tIndex into tLine
         put offset("[", tText) + 1 into tFrom
         exit repeat
      end if
   end repeat
   if tLine is empty then return "the Debug Properties pane lists no property with its name in brackets" & return
   put tourRGB(the foregroundColor of char tFrom of line tLine of tField) into tInk
   put tourRGB(the backgroundColor of char tFrom of line tLine of tField) into tBack
   if the number of items of tInk is not 3 or the number of items of tBack is not 3 then
      return "the Debug Properties pane's first property name (line" && tLine & ") has the text colour" && \
            quote & tInk & quote && "on the background" && quote & tBack & quote & ": not the colours of a name" & return
   end if
   put tourContrast(tInk, tBack) into tRatio
   tourRecord "INFO preferences debug properties: a name in" && tInk && "on" && tBack && "(contrast" && tRatio & ")"
   if tRatio < 2.5 then
      return "the Debug Properties pane's property names are" && tInk && "on" && tBack & ", contrast" && tRatio & return
   end if
   return empty
end tourDebugPropertyNames

-- The Mobile Support pane's note for a machine where the IDE finds no JDK
-- names the one the builder's Android tools need, JDK 17, on the one line
-- its field has room for. It named Java 8's installers (jdk-8u202), which
-- those tools do not run on (d8 of build-tools 35 refuses Java 8). Looked
-- at where the note shows; tools/ci/tests/test_dp1_review_fixes.py reads
-- the card's script for the others. Empty, or why not
function tourJDKTip pStack
   local tField, tText, tTop, tNeed
   put the long id of field "fmobtip" of card "Mobile Support" of stack pStack into tField
   put the text of tField into tText
   put the margins of tField into tTop
   if the number of items of tTop > 1 then put item 2 of tTop into tTop
   put 0 into tNeed
   if tText is not empty then put tTop + the formattedHeight of char 1 to -1 of tField into tNeed
   tourRecord "INFO preferences mobile support: the note for no JDK shows" && the visible of tField & "," && \
         quote & tourJoin(tText) & quote & ", its words end" && tNeed && "down a field" && the height of tField && "high"
   if not the visible of tField then return empty
   if "JDK 17" is not in tText or "8u" is in tText then
      return "the Mobile Support pane's note for no JDK does not name JDK 17:" && tourJoin(tText) & return
   end if
   if tNeed > the height of tField then
      return "the Mobile Support pane's note for no JDK ends" && tNeed && "pixels down a field" && \
            the height of tField && "high:" && tourJoin(tText) & return
   end if
   return empty
end tourJDKTip

on tour_standalone_settings
   local tStack, tFile, tCards, tCard, tIndex, tDefault, i, tMacWas, tMacNow, tFails
   tourLabelInksReset
   -- the settings are for a saved stack
   go stack kSample
   -- set up on a Mac to build for Apple Silicon and Intel, the stack keeps
   -- those targets when its OS X card is looked at on Linux or Windows,
   -- where they cannot be changed (it turned them all off)
   put tourMacTargets() into tMacWas
   set the cRevStandaloneSettings["MacOSX x86-32"] of stack kSample to false
   set the cRevStandaloneSettings["MacOSX x86-64"] of stack kSample to true
   set the cRevStandaloneSettings["MacOSX x64-ARM64"] of stack kSample to true
   put specialFolderPath("temporary") & "/oxt_tour_sample.oxtstack" into tFile
   save stack kSample as tFile
   revIDEStandaloneSettingsForStack the long id of stack kSample
   put "revStandaloneSettings" into tStack
   tourWait 2000
   if there is not a stack tStack or not the visible of stack tStack then throw "the Standalone Settings did not open"
   -- the HTML5 option shows when the IDE finds the web runtime
   -- (revEngineCheck in revsblibrary): what it looked at, for the log
   tourRecord "INFO web runtime check" && revEngineCheck("Emscripten") && \
         "installed" && revEnvironmentIsInstalled() && "runtime" && revEnvironmentRuntimePath() && \
         "user runtime" && revEnvironmentUserRuntimePath() && "folder" && \
         (there is a folder (revEnvironmentRuntimePath() & "/Emscripten/js"))
   if not revEngineCheck("Emscripten") then
      throw "the web runtime is not found (revEngineCheck), so the Web card has no HTML5 option; runtime" && \
            revEnvironmentRuntimePath() & ", user runtime" && revEnvironmentUserRuntimePath()
   end if
   -- each card, as a click on its button at the top does
   repeat with i = 1 to the number of buttons of group "cards" of stack tStack
      if the visible of button i of group "cards" of stack tStack then
         put the short name of button i of group "cards" of stack tStack & return after tCards
      end if
   end repeat
   put 0 into tIndex
   repeat for each line tCard in tCards
      add 1 to tIndex
      put the defaultStack into tDefault
      set the defaultStack to tStack
      dispatch "navigateToCard" to stack tStack with tCard
      set the defaultStack to tDefault
      tourWait 700
      tourShotStack tStack, "15-standalone-" & format("%02d", tIndex) & "-" & tourFileName(tCard)
      -- every label, check box, radio button, push button and option
      -- menu of the card shows whole (in Linux's DejaVu Sans, "the
      -- profile librar", "Write External Storag", "save report to fil")
      tourLabelInks tStack
      put tourButtonsWhole(tStack) after tFails
      put tourFieldsWhole(tStack) after tFails
      -- each row's icon is seen on its row
      if tCard is "Inclusions" then
         get tourInclusionIcons(tStack)
         if it is not empty then put it & return after tFails
         -- and the rows are in the order of their titles, the same every run
         get tourInclusionOrder(tStack)
         if it is not empty then put it & return after tFails
      end if
      -- the Android card's App Bundle, engine, edge to edge and large
      -- screens boxes: where each is, what it shows and what a click on it
      -- stores
      if tCard is "Android" then
         put tourAndroidAppBundle(tStack) after tFails
         put tourAndroidEngine(tStack) after tFails
         put tourAndroidEdgeToEdge(tStack) after tFails
         put tourAndroidLargeScreens(tStack) after tFails
         put tourAndroidTargetAPI(tStack) after tFails
      end if
      -- the Web card makes its page's settings when it first opens: the
      -- HTML5 option and those settings are there
      if tCard is "Emscripten" then
         if not the visible of button "Emscripten" of group "platforms" of card "Emscripten" of stack tStack then
            throw "the Web card shows no HTML5 option"
         end if
         if there is not a field "emscriptenTitle" of card "Emscripten" of stack tStack then
            throw "the Web card has no settings for its page"
         end if
         -- the Splash setting (bwmilby's request, openxtalk.org p=26115):
         -- its field and buttons in their row, above the pane's text, and
         -- empty for a stack that has none
         if there is not a field "emscriptenSplash" of card "Emscripten" of stack tStack or \
               there is not a button "emscriptenSplashNone" of card "Emscripten" of stack tStack or \
               there is not a button "emscriptenSplashChoose" of card "Emscripten" of stack tStack then
            throw "the Web card has no Splash setting"
         end if
         if not the visible of field "emscriptenSplash" of card "Emscripten" of stack tStack or \
               item 4 of the rect of button "emscriptenSplashChoose" of card "Emscripten" of stack tStack > \
               item 2 of the rect of field "emscriptenDeploymentInfoLabel" of card "Emscripten" of stack tStack then
            throw "the Splash setting is hidden or under the pane's text:" && \
                  the rect of button "emscriptenSplashChoose" of card "Emscripten" of stack tStack
         end if
         if the text of field "emscriptenSplash" of card "Emscripten" of stack tStack is not empty or \
               the cRevStandaloneSettings["emscripten,splash"] of stack kSample is not empty then
            throw "the Splash setting of a stack that has none is not empty:" && \
                  the text of field "emscriptenSplash" of card "Emscripten" of stack tStack
         end if
         -- the Fields setting (seth's choice 9A): white, or the card's grey
         if there is not a button "emscriptenFields" of card "Emscripten" of stack tStack then
            throw "the Web card has no Fields setting"
         end if
         if the text of button "emscriptenFields" of card "Emscripten" of stack tStack is not \
               ("White" & return & "The card's grey") then
            throw "the Fields setting offers" && tourJoin(the text of button "emscriptenFields" of card "Emscripten" of stack tStack)
         end if
         if not the visible of button "emscriptenFields" of card "Emscripten" of stack tStack or \
               item 4 of the rect of button "emscriptenFields" of card "Emscripten" of stack tStack > \
               item 2 of the rect of field "emscriptenDeploymentInfoLabel" of card "Emscripten" of stack tStack then
            throw "the Fields setting is hidden or under the pane's text:" && \
                  the rect of button "emscriptenFields" of card "Emscripten" of stack tStack
         end if
         -- a pick is the setting that the web builder reads: as a click
         -- on the menu does, its choice changes and it gets menuPick (sent
         -- here, since the pane's settings are disabled while the stack is
         -- not built for HTML5, and a disabled menu sends none)
         if the label of button "emscriptenFields" of card "Emscripten" of stack tStack is not "White" or \
               the cRevStandaloneSettings["emscripten,fieldBackground"] of stack kSample is not empty then
            throw "the Fields setting of a stack that has none is not White:" && \
                  the label of button "emscriptenFields" of card "Emscripten" of stack tStack
         end if
         lock messages
         set the menuHistory of button "emscriptenFields" of card "Emscripten" of stack tStack to 2
         unlock messages
         dispatch "menuPick" to button "emscriptenFields" of card "Emscripten" of stack tStack with "The card's grey"
         if the cRevStandaloneSettings["emscripten,fieldBackground"] of stack kSample is not "card" then
            throw "picking The card's grey set the Fields setting to" && \
                  quote & the cRevStandaloneSettings["emscripten,fieldBackground"] of stack kSample & quote
         end if
         lock messages
         set the menuHistory of button "emscriptenFields" of card "Emscripten" of stack tStack to 1
         unlock messages
         dispatch "menuPick" to button "emscriptenFields" of card "Emscripten" of stack tStack with "White"
         if the cRevStandaloneSettings["emscripten,fieldBackground"] of stack kSample is not empty then
            throw "picking White left the Fields setting at" && \
                  quote & the cRevStandaloneSettings["emscripten,fieldBackground"] of stack kSample & quote
         end if
         -- the Fonts setting: Droid Sans for every font, as before, or the
         -- desktop fonts; below Fields, above the pane's text
         if there is not a button "emscriptenFonts" of card "Emscripten" of stack tStack then
            throw "the Web card has no Fonts setting"
         end if
         if line 1 of the text of button "emscriptenFonts" of card "Emscripten" of stack tStack is not "Droid Sans for every font" or \
               the number of lines of the text of button "emscriptenFonts" of card "Emscripten" of stack tStack is not 2 or \
               not (line 2 of the text of button "emscriptenFonts" of card "Emscripten" of stack tStack begins with "Desktop fonts") then
            throw "the Fonts setting offers" && tourJoin(the text of button "emscriptenFonts" of card "Emscripten" of stack tStack)
         end if
         if not the visible of button "emscriptenFonts" of card "Emscripten" of stack tStack or \
               item 2 of the rect of button "emscriptenFonts" of card "Emscripten" of stack tStack < \
               item 4 of the rect of button "emscriptenFields" of card "Emscripten" of stack tStack or \
               item 4 of the rect of button "emscriptenFonts" of card "Emscripten" of stack tStack > \
               item 2 of the rect of field "emscriptenDeploymentInfoLabel" of card "Emscripten" of stack tStack then
            throw "the Fonts setting is hidden, over Fields or under the pane's text:" && \
                  the rect of button "emscriptenFonts" of card "Emscripten" of stack tStack
         end if
         if the label of button "emscriptenFonts" of card "Emscripten" of stack tStack is not "Droid Sans for every font" or \
               the cRevStandaloneSettings["emscripten,fonts"] of stack kSample is not empty then
            throw "the Fonts setting of a stack that has none is not Droid Sans:" && \
                  the label of button "emscriptenFonts" of card "Emscripten" of stack tStack
         end if
         lock messages
         set the menuHistory of button "emscriptenFonts" of card "Emscripten" of stack tStack to 2
         unlock messages
         dispatch "menuPick" to button "emscriptenFonts" of card "Emscripten" of stack tStack with \
               line 2 of the text of button "emscriptenFonts" of card "Emscripten" of stack tStack
         if the cRevStandaloneSettings["emscripten,fonts"] of stack kSample is not "desktop" then
            throw "picking Desktop fonts set the Fonts setting to" && \
                  quote & the cRevStandaloneSettings["emscripten,fonts"] of stack kSample & quote
         end if
         lock messages
         set the menuHistory of button "emscriptenFonts" of card "Emscripten" of stack tStack to 1
         unlock messages
         dispatch "menuPick" to button "emscriptenFonts" of card "Emscripten" of stack tStack with "Droid Sans for every font"
         if the cRevStandaloneSettings["emscripten,fonts"] of stack kSample is not empty then
            throw "picking Droid Sans left the Fonts setting at" && \
                  quote & the cRevStandaloneSettings["emscripten,fonts"] of stack kSample & quote
         end if
      end if
   end repeat
   -- each disabled check box's and radio button's words fainter than an
   -- enabled one's, and seen (tourDisabledLabels)
   put tourDisabledLabels("Standalone Settings") after tFails
   close stack tStack
   put tourMacTargets() into tMacNow
   tourRecord "INFO standalone settings: Mac targets (x86-32, x86-64, ARM64) after the cards:" && tMacNow
   tourSetMacTargets tMacWas
   if "Android" is not among the lines of tCards then
      throw "the Android card is not shown, so its App Bundle, engine, edge to edge and large screens boxes were not checked"
   end if
   if the platform is not "MacOS" then
      if "OS X" is not among the lines of tCards then
         throw "the OS X card is not shown, so its keeping the Mac targets was not checked"
      end if
      if tMacNow is not "false,true,true" then
         throw "the OS X card changed the stack's Mac targets (x86-32, x86-64, ARM64) from false,true,true to" && tMacNow
      end if
   end if
   if tFails is not empty then throw line 1 to -1 of tFails
end tour_standalone_settings

-- The Android card's "App Bundle" box (tools/oxt/ide-stack-patches/
-- android-card-app-bundle-*.txt), with which the Android builder makes an
-- Android App Bundle (.aab) beside the package: at the end of the build
-- targets' row, right of "Android x86_64" and inside the window; enabled
-- exactly when the card's settings are (the stack is built for Android);
-- ticked exactly when the stack's "android,app bundle" setting is true, so
-- not for a stack without it; and a click on it, as the box's group gets
-- one, stores the setting, true or false. The sample's settings are put
-- back as they were. Empty, or what is not so
private function tourAndroidAppBundle pStack
   local tCard, tBox, tTargets, tWas, tArch, tFails
   put the long id of card "Android" of stack pStack into tCard
   if there is not a group "Android Targets" of tCard then
      return "the Android card has no build targets' row" & return
   end if
   put the long id of group "Android Targets" of tCard into tTargets
   if there is not a button "App Bundle" of tTargets then
      return "the Android card has no App Bundle box" & return
   end if
   put the long id of button "App Bundle" of tTargets into tBox
   tourRecord "INFO standalone settings: the App Bundle box" && the rect of tBox && "enabled" && the enabled of tBox && \
         "ticked" && the hilited of tBox && "label" && the label of tBox && "needs" && the formattedWidth of tBox
   if the style of tBox is not "checkbox" or not the visible of tBox or the label of tBox is not "App Bundle" then
      put "the App Bundle box is not a check box labelled App Bundle that shows:" && the style of tBox && \
            the visible of tBox && the label of tBox & return after tFails
   end if
   if item 1 of the rect of tBox < item 3 of the rect of button "Android x86_64" of tTargets or \
         item 2 of the rect of tBox is not item 2 of the rect of button "Android x86_64" of tTargets then
      put "the App Bundle box is not right of Android x86_64 on its row:" && the rect of tBox && "beside" && \
            the rect of button "Android x86_64" of tTargets & return after tFails
   end if
   if item 3 of the rect of tBox > the width of stack pStack then
      put "the App Bundle box ends past the window:" && the rect of tBox && "in a window" && \
            the width of stack pStack && "wide" & return after tFails
   end if
   if the enabled of tBox is not the enabled of group "Android Settings" of tCard then
      put "the App Bundle box is" && tourEnabledWord(the enabled of tBox) && "while the Android settings are" && \
            tourEnabledWord(the enabled of group "Android Settings" of tCard) & return after tFails
   end if
   put the customProperties["cRevStandaloneSettings"] of stack kSample into tWas
   if (the hilited of tBox) is not (tWas["android,app bundle"] is true) then
      put "the App Bundle box is" && the hilited of tBox && "for a stack whose setting is" && \
            quote & tWas["android,app bundle"] & quote & return after tFails
   end if
   -- the card shows the setting
   set the cRevStandaloneSettings["android,app bundle"] of stack kSample to true
   dispatch "updateSettings" to tCard
   if not the hilited of tBox then put "the App Bundle box is not ticked for a stack whose setting is true" & return after tFails
   set the cRevStandaloneSettings["android,app bundle"] of stack kSample to false
   dispatch "updateSettings" to tCard
   if the hilited of tBox then put "the App Bundle box is ticked for a stack whose setting is false" & return after tFails
   -- a click stores it (sent, since a disabled box gets no click: the
   -- sample is not built for Android)
   set the hilited of tBox to true
   dispatch "mouseUp" to tBox with 1
   if the cRevStandaloneSettings["android,app bundle"] of stack kSample is not true then
      put "ticking the App Bundle box stored" && quote & \
            the cRevStandaloneSettings["android,app bundle"] of stack kSample & quote & return after tFails
   end if
   set the hilited of tBox to false
   dispatch "mouseUp" to tBox with 1
   if the cRevStandaloneSettings["android,app bundle"] of stack kSample is not false then
      put "unticking the App Bundle box stored" && quote & \
            the cRevStandaloneSettings["android,app bundle"] of stack kSample & quote & return after tFails
   end if
   -- and no architecture: the targets are the stack's as before
   repeat for each item tArch in "armv7,arm64,x86,x86_64"
      if the cRevStandaloneSettings["Android," & tArch] of stack kSample is not tWas["Android," & tArch] then
         put "a click on the App Bundle box changed the Android" && tArch && "target from" && \
               quote & tWas["Android," & tArch] & quote && "to" && \
               quote & the cRevStandaloneSettings["Android," & tArch] of stack kSample & quote & return after tFails
      end if
   end repeat
   set the customProperties["cRevStandaloneSettings"] of stack kSample to tWas
   dispatch "updateSettings" to tCard
   return tFails
end tourAndroidAppBundle

-- The Android card's "OXT-Beyond engine" box ("Beyond Engine",
-- tools/oxt/ide-stack-patches/android-card-engine-*.txt; "OXT-Beyond engine
-- (preview)" until 0.2.8), with which the Android builder takes OXT-Beyond's
-- own engine instead of LiveCode 9.6.3's: in the build targets' group, as
-- "App Bundle" is, but in the
-- right-hand column's free row, under the device table and above
-- "Application Permissions", lined up with "NFC Tag Reading" and inside
-- the window; enabled exactly when the card's settings are; ticked
-- exactly when the stack's "android,engine" setting is beyond, so not for
-- a stack without it or with 9.6.3; a click on it, as the box's group gets
-- one, stores beyond or empty, and nothing else; and the first
-- architecture a stack set up for Android now ticks ticks the box too when
-- the runtimes carry that engine (tourAndroidFirstTargetEngine). The
-- targets group grew
-- down to hold it, over the card's left-hand column and the device table:
-- the check boxes, radio buttons and menus of the Android settings it
-- covers still get their clicks (controlAtLoc names each at its middle,
-- with the settings and the box enabled for the look, as for a stack built
-- for Android: a disabled control takes no click, so a disabled box over
-- one would not show). The sample's settings, and the enabled state of the
-- settings and of the box, are put back as they were. Empty, or what is
-- not so
private function tourAndroidEngine pStack
   local tCard, tBox, tTargets, tSettings, tWas, tArch, tFails, tDefault, tEnabledWas
   local tLowest, tRow, tPermissions, tNfc, tHit, tCovered, tBoxEnabledWas
   put the long id of card "Android" of stack pStack into tCard
   if there is not a group "Android Targets" of tCard then
      return "the Android card has no build targets' row" & return
   end if
   put the long id of group "Android Targets" of tCard into tTargets
   if there is not a button "Beyond Engine" of tTargets then
      return "the Android card has no OXT-Beyond engine box" & return
   end if
   put the long id of button "Beyond Engine" of tTargets into tBox
   put the long id of group "Android Settings" of tCard into tSettings
   put 0 into tCovered
   tourRecord "INFO standalone settings: the OXT-Beyond engine box" && the rect of tBox && "enabled" && \
         the enabled of tBox && "ticked" && the hilited of tBox && "label" && the label of tBox && "needs" && \
         the formattedWidth of tBox
   if the style of tBox is not "checkbox" or not the visible of tBox or the label of tBox is not "OXT-Beyond engine" then
      put "the OXT-Beyond engine box is not a check box labelled OXT-Beyond engine that shows:" && \
            the style of tBox && the visible of tBox && the label of tBox & return after tFails
   end if
   -- under the device table's last row, above the permissions' title and
   -- in line with their boxes
   put 0 into tLowest
   repeat with tRow = 1 to the number of groups of group "Device Capabilities" of tSettings
      if the visible of group tRow of group "Device Capabilities" of tSettings then
         put max(tLowest, item 4 of the rect of group tRow of group "Device Capabilities" of tSettings) into tLowest
      end if
   end repeat
   put the long id of group "Application Permissions" of tSettings into tPermissions
   put the long id of button "NFC Tag Reading" of tPermissions into tNfc
   if item 2 of the rect of tBox < tLowest or item 1 of the rect of tBox is not item 1 of the rect of tNfc then
      put "the OXT-Beyond engine box is not under the device table (its last row ends at" && tLowest & \
            ") in line with NFC Tag Reading (" & the rect of tNfc & "):" && the rect of tBox & return after tFails
   end if
   repeat with tRow = 1 to the number of fields of tPermissions
      if the visible of field tRow of tPermissions and item 4 of the rect of tBox > item 2 of the rect of field tRow of tPermissions then
         put "the OXT-Beyond engine box reaches into the permissions' title" && the short name of field tRow of tPermissions && \
               "(" & the rect of field tRow of tPermissions & "):" && the rect of tBox & return after tFails
      end if
   end repeat
   if item 3 of the rect of tBox > the width of stack pStack then
      put "the OXT-Beyond engine box ends past the window:" && the rect of tBox && "in a window" && \
            the width of stack pStack && "wide" & return after tFails
   end if
   if the enabled of tBox is not the enabled of tSettings then
      put "the OXT-Beyond engine box is" && tourEnabledWord(the enabled of tBox) && "while the Android settings are" && \
            tourEnabledWord(the enabled of tSettings) & return after tFails
   end if
   -- what the targets group covers still gets its clicks
   put the defaultStack into tDefault
   set the defaultStack to pStack
   put the enabled of tSettings into tEnabledWas
   put the enabled of tBox into tBoxEnabledWas
   set the enabled of tSettings to true
   set the enabled of tBox to true
   repeat with tRow = 1 to the number of buttons of tSettings
      if not tourControlShown(the long id of button tRow of tSettings) then next repeat
      if the style of button tRow of tSettings is not among the items of "checkbox,radioButton,menu" then next repeat
      if not (the loc of button tRow of tSettings is within the rect of tTargets) then next repeat
      add 1 to tCovered
      put controlAtLoc(the loc of button tRow of tSettings) into tHit
      if word 1 of tHit is not "control" or the long id of control (word 2 of tHit) of this card is not the long id of button tRow of tSettings then
         if word 1 of tHit is "control" then put the name of control (word 2 of tHit) of this card into tHit
         put "the targets group, grown to hold the OXT-Beyond engine box, takes the clicks of" && \
               the short name of button tRow of tSettings && "(at" && the loc of button tRow of tSettings & \
               "), which go to" && quote & tHit & quote & return after tFails
      end if
   end repeat
   set the enabled of tBox to tBoxEnabledWas
   set the enabled of tSettings to tEnabledWas
   set the defaultStack to tDefault
   tourRecord "INFO standalone settings: the targets group covers" && tCovered && \
         "check boxes, radio buttons and menus of the Android settings, each looked at for its clicks"
   if tCovered < 2 then
      put "the targets group covers" && tCovered && \
            "check boxes, radio buttons and menus of the Android settings: the check of their clicks did not run" & return after tFails
   end if
   put the customProperties["cRevStandaloneSettings"] of stack kSample into tWas
   if (the hilited of tBox) is not (tWas["android,engine"] is "beyond") then
      put "the OXT-Beyond engine box is" && the hilited of tBox && "for a stack whose setting is" && \
            quote & tWas["android,engine"] & quote & return after tFails
   end if
   -- the card shows the setting
   set the cRevStandaloneSettings["android,engine"] of stack kSample to "beyond"
   dispatch "updateSettings" to tCard
   if not the hilited of tBox then put "the OXT-Beyond engine box is not ticked for a stack whose setting is beyond" & return after tFails
   set the cRevStandaloneSettings["android,engine"] of stack kSample to "9.6.3"
   dispatch "updateSettings" to tCard
   if the hilited of tBox then put "the OXT-Beyond engine box is ticked for a stack whose setting is 9.6.3" & return after tFails
   set the cRevStandaloneSettings["android,engine"] of stack kSample to empty
   dispatch "updateSettings" to tCard
   if the hilited of tBox then put "the OXT-Beyond engine box is ticked for a stack without the setting" & return after tFails
   -- a click stores it (sent, since a disabled box gets no click: the
   -- sample is not built for Android)
   set the hilited of tBox to true
   dispatch "mouseUp" to tBox with 1
   if the cRevStandaloneSettings["android,engine"] of stack kSample is not "beyond" then
      put "ticking the OXT-Beyond engine box stored" && quote & \
            the cRevStandaloneSettings["android,engine"] of stack kSample & quote & return after tFails
   end if
   set the hilited of tBox to false
   dispatch "mouseUp" to tBox with 1
   if the cRevStandaloneSettings["android,engine"] of stack kSample is not empty then
      put "unticking the OXT-Beyond engine box stored" && quote & \
            the cRevStandaloneSettings["android,engine"] of stack kSample & quote & return after tFails
   end if
   -- and no architecture, nor the App Bundle: those are the stack's as before
   repeat for each item tArch in "armv7,arm64,x86,x86_64"
      if the cRevStandaloneSettings["Android," & tArch] of stack kSample is not tWas["Android," & tArch] then
         put "a click on the OXT-Beyond engine box changed the Android" && tArch && "target from" && \
               quote & tWas["Android," & tArch] & quote && "to" && \
               quote & the cRevStandaloneSettings["Android," & tArch] of stack kSample & quote & return after tFails
      end if
   end repeat
   if the cRevStandaloneSettings["android,app bundle"] of stack kSample is not tWas["android,app bundle"] then
      put "a click on the OXT-Beyond engine box changed the App Bundle setting from" && \
            quote & tWas["android,app bundle"] & quote && "to" && \
            quote & the cRevStandaloneSettings["android,app bundle"] of stack kSample & quote & return after tFails
   end if
   set the customProperties["cRevStandaloneSettings"] of stack kSample to tWas
   dispatch "updateSettings" to tCard
   put tourAndroidFirstTargetEngine(tCard, tTargets, tBox, tWas) after tFails
   return tFails
end tourAndroidEngine

-- What the first architecture a stack ticks on the Android card does to
-- its engine (updateAndroidArch, androidEngineOnFirstTarget in the Android
-- builder): for a stack set up for Android now, it ticks the OXT-Beyond
-- engine box and stores beyond when the runtimes carry that engine
-- (Runtime/Android/Beyond), and leaves both alone when they do not; a
-- stack set up for Android before (an architecture saved, here armv7 off)
-- or that names 9.6.3 keeps its engine, and its box stays as it was. Each
-- tick is a click on the "Android arm64" box, as its group gets one (sent,
-- since a disabled box gets no click). The sample's settings, the
-- architectures' boxes, the engine box and the card's enabled settings
-- are put back as they were. Empty, or what is not so
private function tourAndroidFirstTargetEngine pCard, pTargets, pBox, pWas
   local tFails, tRuntime, tBeyond, tCase, tSettings, tWant, tArch, tKey
   try
      put revMobileRuntimeFolder("build") into tRuntime
   catch tRuntime
      return "the Android builder's revMobileRuntimeFolder cannot be called from the IDE:" && tRuntime & return
   end try
   put there is a folder (tRuntime & "/Beyond") into tBeyond
   tourRecord "INFO standalone settings: the runtimes" && tRuntime && "carry OXT-Beyond's Android engine:" && tBeyond
   repeat for each item tCase in "new,set up before,names 9.6.3"
      put pWas into tSettings
      repeat for each key tKey in tSettings
         if tKey is "android" or tKey begins with "android," then
            delete variable tSettings[tKey]
         end if
      end repeat
      switch tCase
         case "new"
            if tBeyond then
               put "beyond" into tWant
            else
               put empty into tWant
            end if
            break
         case "set up before"
            put false into tSettings["Android,armv7"]
            put empty into tWant
            break
         case "names 9.6.3"
            put "9.6.3" into tSettings["android,engine"]
            put "9.6.3" into tWant
            break
      end switch
      set the customProperties["cRevStandaloneSettings"] of stack kSample to tSettings
      dispatch "updateSettings" to pCard
      set the hilited of button "Android arm64" of pTargets to true
      dispatch "mouseUp" to button "Android arm64" of pTargets with 1
      if the cRevStandaloneSettings["Android,arm64"] of stack kSample is not true then
         put "ticking Android arm64 for a stack" && tCase && "stored" && \
               quote & the cRevStandaloneSettings["Android,arm64"] of stack kSample & quote & return after tFails
      end if
      if the cRevStandaloneSettings["android,engine"] of stack kSample is not tWant then
         put "the first architecture a stack" && tCase && "ticks gave it the engine" && \
               quote & the cRevStandaloneSettings["android,engine"] of stack kSample & quote & ", not" && \
               quote & tWant & quote && "(the runtimes carry OXT-Beyond's:" && tBeyond & ")" & return after tFails
      end if
      if the hilited of pBox is not (tWant is "beyond") then
         put "after the first architecture a stack" && tCase && "ticks, the OXT-Beyond engine box is" && \
               the hilited of pBox && "for the engine" && quote & tWant & quote & return after tFails
      end if
   end repeat
   set the customProperties["cRevStandaloneSettings"] of stack kSample to pWas
   repeat for each item tArch in "armv7,arm64,x86,x86_64"
      set the hilited of button ("Android" && tArch) of pTargets to (pWas["Android," & tArch] is true)
   end repeat
   dispatch "updateSettings" to pCard
   dispatch "updateAndroidSettingState" to pCard
   dispatch "buildForEnabled" to pCard with "android"
   return tFails
end tourAndroidFirstTargetEngine

-- The Android card's "Edge to edge" box ("Edge To Edge",
-- tools/oxt/ide-stack-patches/android-card-status-bar-edge-*.txt), with
-- which an app is drawn edge to edge on Android 11 and newer: in the build
-- targets' group, as "App Bundle" is, but at the end of the Status Bar row
-- of the User Interface Options, right of its radio buttons and in their
-- middle, before the "Application Permissions" group and inside the
-- window; enabled exactly when the card's settings are; ticked exactly when
-- the stack's "android,edge to edge" setting is true, so not for a stack
-- without it; and a click on it, as the box's group gets one, stores the
-- setting, true or false, and nothing else (no architecture, nor the App
-- Bundle or the engine). Its words show whole and the clicks of what the
-- targets group covers are looked at by tourButtonsWhole and
-- tourAndroidEngine. The sample's settings are put back as they were.
-- Empty, or what is not so
private function tourAndroidEdgeToEdge pStack
   local tCard, tBox, tTargets, tSettings, tStatus, tWas, tArch, tFails, tMiddle
   put the long id of card "Android" of stack pStack into tCard
   if there is not a group "Android Targets" of tCard then
      return "the Android card has no build targets' row" & return
   end if
   put the long id of group "Android Targets" of tCard into tTargets
   if there is not a button "Edge To Edge" of tTargets then
      return "the Android card has no Edge to edge box" & return
   end if
   put the long id of button "Edge To Edge" of tTargets into tBox
   put the long id of group "Android Settings" of tCard into tSettings
   put the long id of group "Status Bar" of group "User Interface Options" of tSettings into tStatus
   tourRecord "INFO standalone settings: the Edge to edge box" && the rect of tBox && "enabled" && the enabled of tBox && \
         "ticked" && the hilited of tBox && "label" && the label of tBox && "needs" && the formattedWidth of tBox
   if the style of tBox is not "checkbox" or not the visible of tBox or the label of tBox is not "Edge to edge" then
      put "the Edge to edge box is not a check box labelled Edge to edge that shows:" && the style of tBox && \
            the visible of tBox && the label of tBox & return after tFails
   end if
   -- right of the Status Bar row's radio buttons, in their middle
   put (item 2 of the rect of tBox + item 4 of the rect of tBox) / 2 into tMiddle
   if item 1 of the rect of tBox < item 3 of the rect of tStatus or \
         tMiddle < item 2 of the rect of button "true" of tStatus or tMiddle > item 4 of the rect of button "true" of tStatus then
      put "the Edge to edge box is not right of the Status Bar radio buttons on their row:" && the rect of tBox && \
            "beside" && the rect of tStatus & return after tFails
   end if
   if item 3 of the rect of tBox > item 1 of the rect of group "Application Permissions" of tSettings then
      put "the Edge to edge box reaches into the Application Permissions:" && the rect of tBox && "and" && \
            the rect of group "Application Permissions" of tSettings & return after tFails
   end if
   if item 3 of the rect of tBox > the width of stack pStack then
      put "the Edge to edge box ends past the window:" && the rect of tBox && "in a window" && \
            the width of stack pStack && "wide" & return after tFails
   end if
   if the enabled of tBox is not the enabled of tSettings then
      put "the Edge to edge box is" && tourEnabledWord(the enabled of tBox) && "while the Android settings are" && \
            tourEnabledWord(the enabled of tSettings) & return after tFails
   end if
   put the customProperties["cRevStandaloneSettings"] of stack kSample into tWas
   if (the hilited of tBox) is not (tWas["android,edge to edge"] is true) then
      put "the Edge to edge box is" && the hilited of tBox && "for a stack whose setting is" && \
            quote & tWas["android,edge to edge"] & quote & return after tFails
   end if
   -- the card shows the setting
   set the cRevStandaloneSettings["android,edge to edge"] of stack kSample to true
   dispatch "updateSettings" to tCard
   if not the hilited of tBox then put "the Edge to edge box is not ticked for a stack whose setting is true" & return after tFails
   set the cRevStandaloneSettings["android,edge to edge"] of stack kSample to false
   dispatch "updateSettings" to tCard
   if the hilited of tBox then put "the Edge to edge box is ticked for a stack whose setting is false" & return after tFails
   set the cRevStandaloneSettings["android,edge to edge"] of stack kSample to empty
   dispatch "updateSettings" to tCard
   if the hilited of tBox then put "the Edge to edge box is ticked for a stack without the setting" & return after tFails
   -- a click stores it (sent, since a disabled box gets no click: the
   -- sample is not built for Android)
   set the hilited of tBox to true
   dispatch "mouseUp" to tBox with 1
   if the cRevStandaloneSettings["android,edge to edge"] of stack kSample is not true then
      put "ticking the Edge to edge box stored" && quote & \
            the cRevStandaloneSettings["android,edge to edge"] of stack kSample & quote & return after tFails
   end if
   set the hilited of tBox to false
   dispatch "mouseUp" to tBox with 1
   if the cRevStandaloneSettings["android,edge to edge"] of stack kSample is not false then
      put "unticking the Edge to edge box stored" && quote & \
            the cRevStandaloneSettings["android,edge to edge"] of stack kSample & quote & return after tFails
   end if
   -- and no architecture, nor the App Bundle or the engine: those are the
   -- stack's as before
   repeat for each item tArch in "armv7,arm64,x86,x86_64"
      if the cRevStandaloneSettings["Android," & tArch] of stack kSample is not tWas["Android," & tArch] then
         put "a click on the Edge to edge box changed the Android" && tArch && "target from" && \
               quote & tWas["Android," & tArch] & quote && "to" && \
               quote & the cRevStandaloneSettings["Android," & tArch] of stack kSample & quote & return after tFails
      end if
   end repeat
   repeat for each item tArch in "app bundle,engine"
      if the cRevStandaloneSettings["android," & tArch] of stack kSample is not tWas["android," & tArch] then
         put "a click on the Edge to edge box changed the" && tArch && "setting from" && \
               quote & tWas["android," & tArch] & quote && "to" && \
               quote & the cRevStandaloneSettings["android," & tArch] of stack kSample & quote & return after tFails
      end if
   end repeat
   set the customProperties["cRevStandaloneSettings"] of stack kSample to tWas
   dispatch "updateSettings" to tCard
   return tFails
end tourAndroidEdgeToEdge

-- The Android card's "Fill large screens" box ("Fill Large Screens",
-- tools/oxt/ide-stack-patches/android-card-large-screens-1.txt), with which
-- an app fills tablets and open foldables in every position: in the build
-- targets' group, as the boxes above are, but right of the words "User
-- Interface Options", in their middle, above the line below them and not
-- past its end;
-- enabled exactly when the card's settings are; ticked exactly when the
-- stack's "android,fill large screens" setting is true, so not for a stack
-- without it; and a click on it, as the box's group gets one, stores the
-- setting, true or false, and no other. Its words show whole, which
-- tourButtonsWhole looks at. The sample's settings are put back as they
-- were. Empty, or what is not so
private function tourAndroidLargeScreens pStack
   local tCard, tBox, tTargets, tSettings, tTitle, tLine, tOver, tMiddle, tWas, tNow, tKey, tTick, tFails
   put the long id of card "Android" of stack pStack into tCard
   if there is not a button "Fill Large Screens" of group "Android Targets" of tCard then
      return "the Android card has no Fill large screens box" & return
   end if
   put the long id of group "Android Targets" of tCard into tTargets
   put the long id of button "Fill Large Screens" of tTargets into tBox
   put the long id of group "Android Settings" of tCard into tSettings
   put the long id of field "Icon Label" of group "User Interface Options" of tSettings into tTitle
   put the long id of graphic "New Graphic 1" of group "User Interface Options" of tSettings into tLine
   tourRecord "INFO standalone settings: the Fill large screens box" && the rect of tBox && "enabled" && the enabled of tBox && \
         "ticked" && the hilited of tBox && "label" && the label of tBox && "needs" && the formattedWidth of tBox
   if the style of tBox is not "checkbox" or not the visible of tBox or the label of tBox is not "Fill large screens" then
      put "the Fill large screens box is not a check box labelled Fill large screens that shows:" && the style of tBox && \
            the visible of tBox && the label of tBox & return after tFails
   end if
   -- right of the title's words, in their middle
   put item 1 of the rect of tTitle + the formattedWidth of tTitle into tOver
   put (item 2 of the rect of tBox + item 4 of the rect of tBox) / 2 into tMiddle
   if item 1 of the rect of tBox < tOver or \
         tMiddle < item 2 of the rect of tTitle or tMiddle > item 4 of the rect of tTitle then
      put "the Fill large screens box is not right of the words User Interface Options, which end at" && tOver & ":" && \
            the rect of tBox && "beside" && the rect of tTitle & return after tFails
   end if
   -- above the title's line, and its words (which may be narrower than the
   -- box) not past the line's end
   if item 4 of the rect of tBox > item 2 of the rect of tLine or \
         item 1 of the rect of tBox + the formattedWidth of tBox > item 3 of the rect of tLine then
      put "the Fill large screens box is not above the line of its title:" && the rect of tBox && "which needs" && \
            the formattedWidth of tBox && "and" && the rect of tLine & return after tFails
   end if
   if the enabled of tBox is not the enabled of tSettings then
      put "the Fill large screens box is" && tourEnabledWord(the enabled of tBox) && "while the Android settings are" && \
            tourEnabledWord(the enabled of tSettings) & return after tFails
   end if
   put the customProperties["cRevStandaloneSettings"] of stack kSample into tWas
   -- the card shows the setting: true, false and none
   repeat for each item tTick in "true,false,"
      set the cRevStandaloneSettings["android,fill large screens"] of stack kSample to tTick
      dispatch "updateSettings" to tCard
      if the hilited of tBox is not (tTick is true) then
         put "the Fill large screens box is" && the hilited of tBox && "for a stack whose setting is" && \
               quote & tTick & quote & return after tFails
      end if
   end repeat
   set the cRevStandaloneSettings["android,fill large screens"] of stack kSample to empty
   dispatch "updateSettings" to tCard
   if the hilited of tBox then put "the Fill large screens box is ticked for a stack without the setting" & return after tFails
   -- a click stores it (sent, since a disabled box gets no click: the
   -- sample is not built for Android), and nothing else: each other
   -- setting is the stack's as before
   repeat for each item tTick in "true,false"
      set the hilited of tBox to tTick
      dispatch "mouseUp" to tBox with 1
      put the customProperties["cRevStandaloneSettings"] of stack kSample into tNow
      if tNow["android,fill large screens"] is not tTick then
         put "setting the Fill large screens box to" && tTick && "stored" && \
               quote & tNow["android,fill large screens"] & quote & return after tFails
      end if
      repeat for each key tKey in tNow
         if tKey is not "android,fill large screens" and tNow[tKey] is not tWas[tKey] then
            put "a click on the Fill large screens box changed" && quote & tKey & quote && "from" && \
                  quote & tWas[tKey] & quote && "to" && quote & tNow[tKey] & quote & return after tFails
         end if
      end repeat
   end repeat
   set the customProperties["cRevStandaloneSettings"] of stack kSample to tWas
   dispatch "updateSettings" to tCard
   return tFails
end tourAndroidLargeScreens

-- The Android card's "Target" menu ("Target Android Version",
-- tools/oxt/ide-stack-patches/android-card-target-api-1.txt): where it is
-- (on the minimum Android version's row, after it, inside the window), what
-- it lists (Default and an API from the builder's first target to its
-- newest), what it shows for the stack's "android,target sdk" setting, and
-- what a pick stores (empty for Default, else the API), changing nothing
-- else of the stack's settings
private function tourAndroidTargetAPI pStack
   local tCard, tMenu, tRequirements, tMinimum, tWas, tFails, tMiddle, tFirst, tNewest, tExpected, tKey, tMinimumWas
   put the long id of card "Android" of stack pStack into tCard
   if there is not a group "Requirements and Restrictions" of group "Android Settings" of tCard then
      return "the Android card has no Requirements and Restrictions" & return
   end if
   put the long id of group "Requirements and Restrictions" of group "Android Settings" of tCard into tRequirements
   if there is not a button "Target Android Version" of tRequirements then
      return "the Android card has no Target menu" & return
   end if
   put the long id of button "Target Android Version" of tRequirements into tMenu
   put the long id of button "Minimum Android Version" of tRequirements into tMinimum
   tourRecord "INFO standalone settings: the Target menu" && the rect of tMenu && "label" && the label of tMenu && \
         "items" && the number of lines of the text of tMenu && "needs" && the formattedWidth of tMenu && \
         "label field" && the rect of field "Target Android Version Label" of tRequirements && \
         "minimum" && the rect of tMinimum
   if the style of tMenu is not "menu" or the menuMode of tMenu is not "option" or not the visible of tMenu then
      put "the Target menu is not an option menu that shows:" && the style of tMenu && the menuMode of tMenu && \
            the visible of tMenu & return after tFails
   end if
   -- after the minimum version's menu, on its row, inside the window
   put (item 2 of the rect of tMenu + item 4 of the rect of tMenu) / 2 into tMiddle
   if item 1 of the rect of tMenu < item 3 of the rect of tMinimum or \
         tMiddle < item 2 of the rect of tMinimum or tMiddle > item 4 of the rect of tMinimum then
      put "the Target menu is not after the minimum version's menu on its row:" && the rect of tMenu && \
            "beside" && the rect of tMinimum & return after tFails
   end if
   if item 3 of the rect of tMenu > the width of stack pStack then
      put "the Target menu ends past the window:" && the rect of tMenu && "in a window" && \
            the width of stack pStack && "wide" & return after tFails
   end if
   -- its words at the left of the menu, and the minimum version's beside it
   -- alike, as in the card's other menus: centred, "Default" lay against the
   -- menu's arrow on Linux, in a menu wide enough for its formattedWidth
   -- (tools/oxt/ide-stack-patches/android-card-target-api-6.txt)
   repeat for each item tKey in "Target Android Version,Minimum Android Version"
      if the textAlign of button tKey of tRequirements is not "left" then
         put "the words of the menu" && quote & tKey & quote && "are not at its left, as in the card's other menus, but" && \
               the textAlign of button tKey of tRequirements & return after tFails
      end if
   end repeat
   if the width of tMenu < the formattedWidth of tMenu then
      put "the Target menu is" && the width of tMenu && "wide and its label and arrow need" && \
            the formattedWidth of tMenu & return after tFails
   end if
   -- Default and each API the builder can target
   dispatch function "deployTargetSdkVersion" to stack "revDeployLibraryAndroid"
   put the result into tFirst
   dispatch function "deployNewestTargetSdkVersion" to stack "revDeployLibraryAndroid"
   put the result into tNewest
   put "Default" into tExpected
   repeat with tKey = tFirst to tNewest
      put return & "API" && tKey after tExpected
   end repeat
   put the customProperties["cRevStandaloneSettings"] of stack kSample into tWas
   set the cRevStandaloneSettings["android,target sdk"] of stack kSample to empty
   dispatch "updateSettings" to tCard
   if the text of tMenu is not tExpected then
      put "the Target menu lists" && quote & the text of tMenu & quote && "not" && quote & tExpected & quote & return after tFails
   end if
   if the label of tMenu is not "Default" then
      put "the Target menu shows" && the label of tMenu && "for a stack without the setting" & return after tFails
   end if
   -- showing the setting stores nothing (menuHistory sends menuPick)
   if the cRevStandaloneSettings["android,target sdk"] of stack kSample is not empty then
      put "showing the Target menu stored" && quote & the cRevStandaloneSettings["android,target sdk"] of stack kSample & \
            quote & return after tFails
   end if
   set the cRevStandaloneSettings["android,target sdk"] of stack kSample to tFirst
   dispatch "updateSettings" to tCard
   if the label of tMenu is not ("API" && tFirst) then
      put "the Target menu shows" && the label of tMenu && "for a stack pinned to" && tFirst & return after tFails
   end if
   -- a pin outside the range, which only a script sets, is shown, not hidden
   set the cRevStandaloneSettings["android,target sdk"] of stack kSample to 20
   dispatch "updateSettings" to tCard
   if the label of tMenu is not "API 20" then
      put "the Target menu shows" && the label of tMenu && "for a stack pinned to 20" & return after tFails
   end if
   -- a pick stores it (and nothing else: the card's update may store the
   -- minimum version, as it always has, so what it is now is compared)
   put the cRevStandaloneSettings["android,minimum version"] of stack kSample into tMinimumWas
   dispatch "menuPick" to tMenu with "API" && tNewest
   if the cRevStandaloneSettings["android,target sdk"] of stack kSample is not tNewest then
      put "picking API" && tNewest && "stored" && quote & the cRevStandaloneSettings["android,target sdk"] of stack kSample & \
            quote & return after tFails
   end if
   dispatch "menuPick" to tMenu with "Default"
   if the cRevStandaloneSettings["android,target sdk"] of stack kSample is not empty then
      put "picking Default stored" && quote & the cRevStandaloneSettings["android,target sdk"] of stack kSample & \
            quote & return after tFails
   end if
   if the cRevStandaloneSettings["android,minimum version"] of stack kSample is not tMinimumWas then
      put "the Target menu changed the minimum version from" && quote & tMinimumWas & quote && \
            "to" && quote & the cRevStandaloneSettings["android,minimum version"] of stack kSample & quote & return after tFails
   end if
   set the customProperties["cRevStandaloneSettings"] of stack kSample to tWas
   dispatch "updateSettings" to tCard
   return tFails
end tourAndroidTargetAPI

-- "enabled" or "disabled"
private function tourEnabledWord pEnabled
   if pEnabled then return "enabled"
   return "disabled"
end tourEnabledWord

-- The sample stack's three Mac targets, x86-32, x86-64 and ARM64, as one
-- line of what each setting holds
private function tourMacTargets
   local tLine, tKey
   repeat for each item tKey in "MacOSX x86-32,MacOSX x86-64,MacOSX x64-ARM64"
      put the cRevStandaloneSettings[tKey] of stack kSample & comma after tLine
   end repeat
   delete char -1 of tLine
   return tLine
end tourMacTargets

-- Put back what tourMacTargets read
private command tourSetMacTargets pLine
   local i, tKey
   put 0 into i
   repeat for each item tKey in "MacOSX x86-32,MacOSX x86-64,MacOSX x64-ARM64"
      add 1 to i
      set the cRevStandaloneSettings[tKey] of stack kSample to item i of pLine
   end repeat
end tourSetMacTargets

-- mergJSON, built from its source into Ext/mergJSON (tools/oxt/package.py
-- EXT_FILES), as LiveCode's installer put its mergExt collection there:
-- the IDE loads the folder's external and its library
-- (revInternal__SetupExternals and revInternal__InitialiseLibraries in
-- home.livecodescript), so JSONToArray and ArrayToJSON work, and the
-- standalone builder finds the external for this computer's platform. A
-- release before it was built has no such folder, and the step fails there.
on tour_ext_mergjson
   local tFolder, tFile, tTarget, tFails, tA, tJson, tLibrary, tIncluded
   put revEnvironmentExtPath() & "/mergJSON" into tFolder
   if there is not a folder tFolder then throw "there is no" && tFolder
   switch the platform
      case "Win32"
         if the processor is "x86_64" then
            put "mergJSON-x64.dll,Windows x86-64" into tFile
         else
            put "mergJSON-x86.dll,Windows" into tFile
         end if
         break
      case "MacOS"
         if the processor is "arm64" then
            put "mergJSON.bundle,MacOSX x64-ARM64" into tFile
         else
            put "mergJSON.bundle,MacOSX x86-64" into tFile
         end if
         break
      default
         if the processor is "x86_64" then
            put "mergJSON-x64.so,Linux x64" into tFile
         else if the processor is among the items of "arm64,aarch64" then
            put "mergJSON-arm64.so,Linux arm64" into tFile
         else
            put "mergJSON-x86.so,Linux" into tFile
         end if
         break
   end switch
   put item 2 of tFile into tTarget
   put tFolder & "/" & item 1 of tFile into tFile
   tourRecord "INFO ext-mergjson" && tFile && "target" && tTarget && "files" && tourJoin(files(tFolder) & return & folders(tFolder))
   if there is not a file tFile and there is not a folder tFile then
      put "there is no" && tFile & return after tFails
   end if

   -- the external
   if tFile is not among the lines of the externals of stack "Home" then
      put "Home's externals do not have it:" && tourJoin(the externals of stack "Home") & return after tFails
   end if
   if "mergJSONDecode" is not among the lines of the externalFunctions of stack "Home" or \
         "mergJSONEncode" is not among the lines of the externalFunctions of stack "Home" then
      put "its functions are not loaded:" && tourJoin(the externalFunctions of stack "Home") & return after tFails
   end if

   -- its library
   put "ws.goulding.script-library.mergjson" into tLibrary
   if there is not a stack tLibrary then
      put "its library is not loaded" & return after tFails
   else
      if the effective filename of stack tLibrary is not tFolder & "/mergJSONLibrary.livecodescript" then
         put "the library is" && the effective filename of stack tLibrary & return after tFails
      end if
      if the long id of stack tLibrary is not among the lines of the backScripts then
         put "the library is not in the back scripts" & return after tFails
      end if
   end if

   -- JSON both ways, through the library and the external
   put "{" & quote & "a" & quote & ":[1,{" & quote & "b" & quote & ":true}]}" into tJson
   try
      put JSONToArray(tJson) into tA
      if tA["a"][2]["b"] is not "true" then
         put "JSONToArray gives" && tourJoin(the keys of tA) & return after tFails
      end if
      if ArrayToJSON(tA) is not tJson then
         put "ArrayToJSON gives" && ArrayToJSON(tA) & return after tFails
      end if
   catch tA
      put "JSON both ways:" && tourJoin(tA) & return after tFails
   end try

   -- the standalone builder (revsblibrary): it offers the external for this
   -- platform, and would include this file for this computer's target. A
   -- Mac bundle is a folder, which the builder names with a slash at its
   -- end (__EnumerateFolder, __FilterExternalsForDesktop), as it did
   -- LiveCode's mergExt bundles in Ext
   try
      if "mergJSON" is not among the lines of revSBAdditionalExternalsList(revSBTargetToPlatform(tTarget)) then
         put "the standalone builder does not offer it:" && \
               tourJoin(revSBAdditionalExternalsList(revSBTargetToPlatform(tTarget))) & return after tFails
      else
         put revSBIncludedExternalPath(tTarget, "mergJSON") into tIncluded
         if the platform is "MacOS" and the last char of tIncluded is slash then
            delete the last char of tIncluded
         end if
         if tIncluded is not tFile then
            put "the standalone builder would include" && revSBIncludedExternalPath(tTarget, "mergJSON") & return after tFails
         end if
      end if
   catch tA
      put "the standalone builder:" && tourJoin(tA) & return after tFails
   end try

   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_ext_mergjson

-- The Menu Builder opened on a stack of the user's with a menu bar (it
-- edits the topStack's): it lists the menus and the first one's items,
-- ticks "MacOS Menu Bar", sets the stack's hcAddressing back and stops on
-- nothing (in rc.6.3 it stopped halfway, on revSetEdited, a handler that
-- does not exist: forum), and its lists of menus and items take
-- their text colour from the appearance (rc.6.3 saved them black, which
-- could not be read on the dark appearance). Its buttons and check boxes
-- show their words whole, and the lists, the check boxes under them and
-- the frames around them do not run into one another as the window is
-- laid out on opening (tourMbLayout): through rc.6.12 the Geometry
-- Manager's saved settings put the lists over "Disabled" and "Item Tag",
-- "Mnemonic" into "Mark:" and the frame of "Menu Items:" through Ctrl,
-- Shift and Alt, and Linux's font cut off "Delete Menu", "Delete Item",
-- "Auto Menu Bar Script" and "Mnemonic" (ide-stack-patches,
-- revmenumanager-geometry-saved-layout.txt and revmenumanager-fit-linux.txt)
on tour_menu_builder
   local tName, tMM, tFails, tError, tField
   put "OXT Tour Menus" into tName
   tourMbMake tName
   go stack tName
   tourWait 500
   if the short name of the topStack is not tName then
      throw "the stack with the menu bar is not the topStack (" & the short name of the topStack & ")"
   end if
   put revIDEPaletteToStackName("menu builder") into tMM
   try
      revIDEOpenPalette "menu builder"
   catch tError
      put "it stopped as it opened:" && tourJoin(tError) & return after tFails
   end try
   tourWait 1500
   if tMM is empty or there is not a stack tMM or not the visible of stack tMM then
      put "the Menu Builder did not open" & return before tFails
   else
      tourShotStack tMM, "16-menu-builder"
      if the text of field "Menu Buttons" of stack tMM is not ("File" & return & "Edit") then
         put "its menus are" && quote & tourJoin(the text of field "Menu Buttons" of stack tMM) & quote & return after tFails
      end if
      if "New" is not among the words of the text of field "Menu Items" of stack tMM then
         put "its items are" && quote & tourJoin(the text of field "Menu Items" of stack tMM) & quote & return after tFails
      end if
      if not the hilite of button "MacOS Menu Bar" of stack tMM then
         put "MacOS Menu Bar is not ticked" & return after tFails
      end if
      if the hcAddressing of stack tName is not true then
         put "the stack's hcAddressing was not set back" & return after tFails
      end if
      repeat for each item tField in "Menu Buttons,Menu Items"
         if the foregroundColor of field tField of stack tMM is not empty then
            put "its list" && tField && "has the text colour" && the foregroundColor of field tField of stack tMM & return after tFails
         end if
      end repeat
      put tourButtonsWhole(tMM) after tFails
      put tourMbLayout(tMM) after tFails
      put tourBareBoxes(tMM) after tFails
   end if
   -- The Menu Builder is closed and the stack deleted however it went, so
   -- that a Menu Builder stopped halfway (rc.6.3) is not left open for the
   -- steps after this one
   try
      if tMM is not empty and tMM is among the lines of the openStacks then close stack tMM
      if tName is among the lines of the openStacks then close stack tName
      lock messages
      delete stack tName
      unlock messages
   catch tError
      unlock messages
      put "it stopped as it closed:" && tourJoin(tError) & return after tFails
   end try
   tourUnlockScreen "menu-builder"
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_menu_builder

-- The Menu Builder (the stack pStack) as it is laid out: every control
-- that shows of the group of the menus' check boxes starts below the list
-- of menus; every one of the items' check boxes, "Mark:" and its menu
-- starts below the list of items; each ends above the bottom of the frame
-- around its list ("Menus:", "Menu Items:"), whose line it would cross;
-- and no two of one side overlap. Empty, or what is out of place
function tourMbLayout pStack
   local tDefault, tFails, tSide, tList, tFrame, tControls, tId, tOther, i, j
   put the defaultStack into tDefault
   set the defaultStack to pStack
   repeat for each item tSide in "menus,items"
      if tSide is "menus" then
         put the long id of field "Menu Buttons" of this card into tList
         put the long id of group "Button Menus:" of this card into tFrame
         put tourGroupShown(the long id of group "Menu Button Controls" of this card) into tControls
      else
         put the long id of field "Menu Items" of this card into tList
         put the long id of group "Menu Items:" of this card into tFrame
         put tourGroupShown(the long id of group "Menu Item Controls" of this card) into tControls
         put the long id of field "Mark Label" of this card into tOther
         if tourControlShown(tOther) then put tOther & return after tControls
         put the long id of button "Item Style" of this card into tOther
         if tourControlShown(tOther) then put tOther & return after tControls
      end if
      tourRecord "INFO" && pStack & ": the list of" && tSide && "ends at" && the bottom of tList & ", its frame at" && \
            the bottom of tFrame & "; under them" && the number of lines of tControls && "controls"
      if tControls is empty then
         put "the Menu Builder shows nothing under its list of" && tSide & return after tFails
         next repeat
      end if
      repeat with i = 1 to the number of lines of tControls
         put line i of tControls into tId
         if the top of tId < the bottom of tList then
            put "the Menu Builder's" && the name of tId && "is under its list of" && tSide && "(it starts at" && \
                  the top of tId & ", the list ends at" && the bottom of tList & ")" & return after tFails
         end if
         if the bottom of tId > the bottom of tFrame - 2 then
            put "the Menu Builder's" && the name of tId && "runs into the frame of its" && tSide && "(it ends at" && \
                  the bottom of tId & ", the frame at" && the bottom of tFrame & ")" & return after tFails
         end if
         repeat with j = i + 1 to the number of lines of tControls
            put line j of tControls into tOther
            if the left of tId < the right of tOther and the left of tOther < the right of tId and \
                  the top of tId < the bottom of tOther and the top of tOther < the bottom of tId then
               put "the Menu Builder's" && the name of tId && "(" & the rect of tId & ") and" && the name of tOther && \
                     "(" & the rect of tOther & ") overlap" & return after tFails
            end if
         end repeat
      end repeat
   end repeat
   set the defaultStack to tDefault
   if tFails is empty then return empty
   return tFails
end tourMbLayout

-- The long ids of the controls of the group pGroup, in groups in it too,
-- that show (tourControlShown), a line each; a group itself is left out
function tourGroupShown pGroup
   local tShown, i
   repeat with i = 1 to the number of controls of pGroup
      if word 1 of the name of control i of pGroup is "group" then next repeat
      if tourControlShown(the long id of control i of pGroup) then
         put the long id of control i of pGroup & return after tShown
      end if
   end repeat
   return tShown
end tourGroupShown

-- A stack of the user's with a menu bar of two menus, File and Edit, and
-- the hcAddressing of a HyperCard stack
command tourMbMake pName
   local tDefault
   put the defaultStack into tDefault
   lock messages
   if there is a stack pName then delete stack pName
   create stack pName
   set the rect of stack pName to "300,200,700,500"
   set the defaultStack to pName
   create group "Menubar 1"
   create button "File" in group "Menubar 1"
   set the style of it to "menu"
   set the menuMode of it to "pulldown"
   set the text of it to "New" & return & "Open..." & return & "-" & return & "Quit"
   create button "Edit" in group "Menubar 1"
   set the style of it to "menu"
   set the menuMode of it to "pulldown"
   set the text of it to "Undo" & return & "Cut" & return & "Copy" & return & "Paste"
   set the menubar of stack pName to "Menubar 1"
   set the hcAddressing of stack pName to true
   close stack pName
   set the defaultStack to tDefault
   unlock messages
end tourMbMake

-- The Extension Manager's list: white and light grey rows under dark
-- text in the light appearance, dark rows under white text in the dark
-- one; and set up and drawn again as a switch between the two does it
on tour_extension_manager
   local tStack, tWant, tSeen, tBefore, tAfter
   put revIDEPaletteToStackName("extension manager") into tStack
   revIDEOpenPalette "extension manager"
   tourWait 2500
   if tStack is empty or there is not a stack tStack then throw "no stack for the palette extension manager"
   if not the visible of stack tStack then throw "the palette extension manager (" & tStack & ") is not visible"
   tourClearOfTools tStack
   tourShotStack tStack, "17-extension-manager"
   if $OXT_TOUR_APPEARANCE is "dark" then
      put "255,255,255" into tWant
   else if $OXT_TOUR_APPEARANCE is "light" then
      put "0,0,0" into tWant
   end if
   put tourEmFirstInk(tStack) into tSeen
   tourRecord "INFO the Extension Manager's first row's name in" && tSeen
   if tWant is not empty and tSeen is not tWant then
      throw "the Extension Manager's first row's name is in" && tSeen & ", not" && tWant && "(" & $OXT_TOUR_APPEARANCE & ")"
   end if
   if not tourHears(tStack, "ideSystemAppearanceChanged") then
      throw "the Extension Manager's list does not hear ideSystemAppearanceChanged"
   end if
   put the number of controls of group "extensionList" of card "list" of stack tStack into tBefore
   dispatch "ideSystemAppearanceChanged" to card "list" of stack tStack
   tourWait 800
   put the number of controls of group "extensionList" of card "list" of stack tStack into tAfter
   if tAfter is not tBefore then
      throw "the Extension Manager drawn again has" && tAfter && "controls in its list, not" && tBefore
   end if
   if tWant is not empty and tourEmFirstInk(tStack) is not tWant then
      throw "the Extension Manager drawn again has its first row's name in" && tourEmFirstInk(tStack) & ", not" && tWant
   end if
   tourShotStack tStack, "17-extension-manager-redrawn"
   -- the selected row: a dark selection colour under the white name in
   -- the dark appearance (bwmilby, forum, 2026-11-07, on the Mac), the
   -- edition's own in the light one
   local tHilite, tSel, tSum
   put the viewProp["hilite color"] of group "extensionList" of card "list" of stack tStack into tHilite
   dispatch function "ideColorGet" to card "list" of stack tStack with "pb_line_selected"
   put the result into tSel
   tourRecord "INFO the Extension Manager's selected row is in" && tHilite && "(the selection colour" && tSel & ")"
   if $OXT_TOUR_APPEARANCE is "light" and tHilite is not tSel then
      throw "the Extension Manager's selected row is in" && tHilite & ", not the selection colour" && tSel && "(light)"
   end if
   if $OXT_TOUR_APPEARANCE is "dark" then
      if the number of items of tHilite is not 3 then
         throw "the Extension Manager's selected row is in" && tHilite && "(dark)"
      end if
      put item 1 of tHilite + item 2 of tHilite + item 3 of tHilite into tSum
      if 255 - tSum / 3 <= 150 then
         throw "the white name cannot be read on the Extension Manager's selected row," && tHilite && "(dark)"
      end if
   end if
   -- the extension's icon: seen on the selected row (3 to 1, the least
   -- for a graphic) in either appearance; the template's purple was 1 to 1
   -- on the dark one (bwmilby, forum, 2026-11-09, on the Mac)
   local tIcon, tRatio
   put tourEmFirstIconColor(tStack) into tIcon
   if the number of items of tIcon is not 3 or the number of items of tHilite is not 3 then
      throw "the Extension Manager's first row's icon is in" && tIcon && "on" && tHilite
   end if
   put tourContrast(tIcon, tHilite) into tRatio
   tourRecord "INFO the Extension Manager's first row's icon is in" && tIcon && "(contrast" && tRatio && "on the selected row)"
   if $OXT_TOUR_APPEARANCE is "dark" and tRatio < 3 then
      throw "the Extension Manager's icon" && tIcon && "can hardly be seen on its selected row" && tHilite && "(contrast" && tRatio & ")"
   end if
   close stack tStack
end tour_extension_manager

-- The colour of the icon in the Extension Manager's first row
function tourEmFirstIconColor pStack
   local tGroup, tC
   put the long id of group "extensionList" of card "list" of stack pStack into tGroup
   repeat with tC = 1 to the number of controls of tGroup
      if word 1 of the name of control tC of tGroup is "widget" and the short name of control tC of tGroup is "svgicon" then
         return the foregroundColor of control tC of tGroup
      end if
   end repeat
   return "no row"
end tourEmFirstIconColor

-- The colour of the name in the Extension Manager's first row
function tourEmFirstInk pStack
   local tGroup, tC
   put the long id of group "extensionList" of card "list" of stack pStack into tGroup
   repeat with tC = 1 to the number of fields of tGroup
      if the short name of field tC of tGroup is "description" and the visible of field tC of tGroup then
         return the textColor of line 1 of field tC of tGroup
      end if
   end repeat
   return "no row"
end tourEmFirstInk

-- Every extension loaded used to run the extension library's dark mode
-- hook on its own: a theme pass and an IDEToDarkMode or IDEToLightMode
-- waiting for each, hundreds of them in a slow start. Three libraries no
-- IDE window uses, unloaded and loaded again in a row (six changes), are
-- one batch: one hook message reaches the back of the message path, after
-- the batch, none is left waiting, and the three are loaded as before
constant kTourHookStack = "oxt_tour_extensions_hook"
local sTourHookCount
on tour_extensions_theme_pass
   local tIds, tId, tLine, tWaiting, tFails, tError, tTry
   put "com.livecode.library.diff,com.livecode.library.getopt,com.livecode.library.mime" into tIds
   repeat for each item tId in tIds
      if revIDEExtensionProperty(tId, "status") is not "installed" then
         throw tId && "is not loaded (" & revIDEExtensionProperty(tId, "status") & ")"
      end if
   end repeat
   -- whatever the start left waiting goes first
   wait 300 milliseconds with messages
   if there is a stack kTourHookStack then delete stack kTourHookStack
   create invisible stack kTourHookStack
   set the script of stack kTourHookStack to \
         "on IDEToDarkMode" & return & "   send " & quote & "tourHookCounted" & quote & " to stack " & quote & "oxt_ui_tour" & quote & return & "   pass IDEToDarkMode" & return & "end IDEToDarkMode" & return & \
         "on IDEToLightMode" & return & "   send " & quote & "tourHookCounted" & quote & " to stack " & quote & "oxt_ui_tour" & quote & return & "   pass IDEToLightMode" & return & "end IDEToLightMode"
   put 0 into sTourHookCount
   insert the script of stack kTourHookStack into back
   try
      repeat for each item tId in tIds
         revIDEExtensionUnload tId
         revIDEExtensionReload tId
      end repeat
      put 0 into tWaiting
      repeat for each line tLine in the pendingMessages
         if item 3 of tLine is among the items of "IDEToDarkMode,IDEToLightMode" then add 1 to tWaiting
      end repeat
      tourRecord "INFO extensions-theme-pass hook messages waiting after six changes:" && tWaiting
      if tWaiting > 0 then
         put tWaiting && "hook messages wait already, one per extension loaded (none should until the batch ends)" & return after tFails
      end if
      -- the batch, and the hook message it sends, can take a while on a
      -- slow machine (an Intel Mac runner had it still waiting after 500
      -- ms): wait for them for up to 10 seconds, then 300 ms more, in
      -- which a second hook message would come
      repeat with tTry = 1 to 100
         wait 100 milliseconds with messages
         if sTourHookCount > 0 and not tourHookWaiting() then exit repeat
      end repeat
      wait 300 milliseconds with messages
      tourRecord "INFO extensions-theme-pass hook messages sent for the batch:" && sTourHookCount && "(waited" && tTry * 100 + 300 && "ms)"
      if sTourHookCount is not 1 then
         put sTourHookCount && "hook messages were sent for one batch of six changes, not 1" & return after tFails
      end if
      repeat for each item tId in tIds
         if revIDEExtensionProperty(tId, "status") is not "installed" then
            put tId && "is" && revIDEExtensionProperty(tId, "status") && "after it was loaded again:" && revIDEExtensionProperty(tId, "error") & return after tFails
         end if
      end repeat
      repeat for each line tLine in the pendingMessages
         if item 3 of tLine is among the items of "IDEToDarkMode,IDEToLightMode,doExtensionsChanged,doExtensionsChangedBatch" then
            put "still waiting after the batch:" && tLine & return after tFails
         end if
      end repeat
   catch tError
      put "error:" && tourJoin(tError) & return after tFails
   end try
   remove the script of stack kTourHookStack from back
   delete stack kTourHookStack
   if tFails is not empty then throw tourJoin(tFails)
end tour_extensions_theme_pass

on tourHookCounted
   add 1 to sTourHookCount
end tourHookCounted

-- Whether the extension library's batch or its hook message still waits
function tourHookWaiting
   local tLine
   repeat for each line tLine in the pendingMessages
      if item 3 of tLine is among the items of "IDEToDarkMode,IDEToLightMode,doExtensionsChanged,doExtensionsChangedBatch" then return true
   end repeat
   return false
end tourHookWaiting

on tour_extension_builder
   tourPalette "extension builder", "18-extension-builder", 2000
end tour_extension_builder

-- Skids (forum p=26031): when a script library would not build, the
-- Extension Builder's messages were poor. Its log now says what is wrong
-- and where (extensionScriptLibraryProblems): the first compile error by
-- its line in the file, and docs with no library block. Two libraries are
-- built as the Builder's Test builds one (revIDEDeveloperExtension, then
-- revIDEDeveloperExtensionTest for the one with no id, which stops before
-- loading it) and the Builder's own log field is read
on tour_extension_builder_errors
   local tStack, tRoot, tFolder, tName, tLog, tLine, tText, tError
   -- An IDE from before the change (the release tour runs a release) has
   -- nothing to log, so the step says so and checks nothing
   if there is not a stack "com.livecode.library.extension-utils" or \
         "function extensionScriptLibraryProblems" is not in \
         the script of stack "com.livecode.library.extension-utils" then
      tourRecord "INFO extension-builder-errors: this IDE does not check script libraries; skipped"
      exit tour_extension_builder_errors
   end if
   put revIDEPaletteToStackName("extension builder") into tStack
   revIDEOpenPalette "extension builder"
   tourWait 1500
   if tStack is empty or there is not a stack tStack then throw "no Extension Builder stack"
   put specialFolderPath("temporary") & "/oxt_tour_scriptlib_" & the milliseconds into tRoot
   create folder tRoot
   try
      -- A library whose handler does not compile, at a known line
      put tRoot & "/broken" into tFolder
      create folder tFolder
      put "org.openxtalk.tour.brokenlib" into tName
      put "script" && quote & tName & quote & return & \
            "/**" & return & "Title: Tour Broken Library" & return & \
            "Version: 1.0.0" & return & "*/" & return & \
            "/**" & return & "Summary: Does not compile." & return & "*/" & return & \
            "function tourBroken" & return & "   put (1 into tX" & return & \
            "end tourBroken" & return into tText
      put lineOffset("put (1 into tX", tText) into tLine
      put textEncode(tText, "UTF-8") into URL ("binfile:" & tFolder & "/" & tName & ".livecodescript")
      put empty into field "console" of stack tStack
      get revIDEDeveloperExtension(tFolder)
      tourWait 300
      put field "console" of stack tStack into tLog
      tourRecord "INFO extension-builder-errors: log" && tourJoin(tLog)
      if not (", line" && tLine & ":" is in tLog) then throw "the compile error is not logged by its line (" & tLine & ")"
      if not ("none of its handlers" is in tLog) then throw "the log does not say what a compile error does"
      tourShotStack tStack, "18b-extension-builder-errors"
      
      -- A library with no library block
      put tRoot & "/noblock" into tFolder
      create folder tFolder
      put "org.openxtalk.tour.noblocklib" into tName
      put "script" && quote & tName & quote & return & \
            "/**" & return & "Summary: Says hello." & return & "*/" & return & \
            "function tourHello" & return & "   return 1" & return & \
            "end tourHello" & return into tText
      put textEncode(tText, "UTF-8") into URL ("binfile:" & tFolder & "/" & tName & ".livecodescript")
      put empty into field "console" of stack tStack
      revIDEDeveloperExtensionTest tFolder
      tourWait 300
      put field "console" of stack tStack into tLog
      tourRecord "INFO extension-builder-errors: log" && tourJoin(tLog)
      if not ("No library block was found" is in tLog) then throw "a library with no library block is not explained"
      if not ("Could not build script library" is in tLog) then throw "Test does not say the script library did not build"
   catch tError
   end try
   -- The two libraries stay in memory, as the Builder leaves a library it
   -- built: deleting them here made the next step's error dialog fail in
   -- Home's openStack (error-display, on Linux)
   close stack tStack
   if tError is not empty then throw tError
end tour_extension_builder_errors

on tour_message_watcher
   tourPalette "message watcher", "19-message-watcher", 1500
end tour_message_watcher

-- The window that shows an error in a script that ran (revErrorDisplay),
-- as an error in a user's handler opens it: its text black on white in
-- the light appearance, and light on the dark field in the dark one
on tour_error_display
   local tButton, tSaved, tError, tInk
   put tourSample("Push") into tButton
   put the script of tButton into tSaved
   set the script of tButton to "on tourFail" & return & "   put 1 into item 0 of field 1 of stack " & quote & "no such stack" & quote & return & "end tourFail"
   try
      dispatch "tourFail" to tButton
   catch tError
   end try
   if tError is empty then
      set the script of tButton to tSaved
      throw "the handler that fails did not fail"
   end if
   revIDEErrorDialog tError, empty
   tourWait 1500
   set the script of tButton to tSaved
   if there is not a stack "revErrorDisplay" or the mode of stack "revErrorDisplay" is 0 then
      throw "the error window did not open"
   end if
   put the textColor of line 2 of field "Error" of group "errorDisplay" of stack "revErrorDisplay" into tInk
   tourRecord "INFO the error window's text in" && tInk && "(" & the effective textColor of line 2 of field "Error" of group "errorDisplay" of stack "revErrorDisplay" & ")"
   -- (its lines are selected as it opens: unselected, the text shows)
   select empty
   tourWait 300
   tourShotStack "revErrorDisplay", "19b-error-display"
   close stack "revErrorDisplay"
   if $OXT_TOUR_APPEARANCE is "light" and tInk is not "black" and tInk is not "0,0,0" then
      throw "the error window's text is in" && tInk & ", not black, in the light appearance"
   end if
   if $OXT_TOUR_APPEARANCE is "dark" and tInk is not "255,255,255" then
      throw "the error window's text is in" && tInk & ", not white, in the dark appearance"
   end if
end tour_error_display

-- Search and Replace. Each check box shows its words whole, inside its
-- own rect and its group's: the "Search [Marked] cards only" row's words
-- after the menu lay beyond its group "Options", which cut them off on
-- Linux and the Mac ("card", "cards o"; ide-stack-patches,
-- revsearch-cards-only-width.txt)
on tour_search
   local tStack, tFails, tWas, tNow, tDefault
   put revIDEPaletteToStackName("search") into tStack
   revIDEOpenPalette "search"
   tourWait 1500
   if tStack is empty or there is not a stack tStack then throw "no stack for the palette search"
   if not the visible of stack tStack then throw "the palette search (" & tStack & ") is not visible"
   tourShotStack tStack, "20-search"
   put tourButtonsWhole(tStack) into tFails
   put tourFieldsWhole(tStack) after tFails
   -- the group "Options" now reaches over the right of the group
   -- "Properties": a click on one of its check boxes there still ticks it
   -- (and a second one unticks it)
   put the hilite of button "Custom Properties" of group "Properties" of card 1 of stack tStack into tWas
   put the defaultStack into tDefault
   set the defaultStack to tStack
   click at the loc of button "Custom Properties" of group "Properties" of card 1 of stack tStack
   tourWait 300
   put the hilite of button "Custom Properties" of group "Properties" of card 1 of stack tStack into tNow
   click at the loc of button "Custom Properties" of group "Properties" of card 1 of stack tStack
   tourWait 300
   tourRecord "INFO search: Custom was" && tWas & ", clicked" && tNow & ", clicked again" && \
         the hilite of button "Custom Properties" of group "Properties" of card 1 of stack tStack
   if tNow is tWas or the hilite of button "Custom Properties" of group "Properties" of card 1 of stack tStack is not tWas then
      put "a click on the check box Custom, under the group Options, did not tick and untick it" & return after tFails
   end if
   set the defaultStack to tDefault
   close stack tStack
   if tFails is not empty then throw line 1 to -1 of tFails
end tour_search

-- What the window that shows an error (revErrorDisplay) says, and closes it;
-- empty when it is not open. The IDE tells of a script that does not compile
-- once, when it is first asked for: that of the library which the step
-- extension-builder-errors leaves in memory, when the Project Browser is open
-- and a stack is made, several steps later
function tourErrorClosed
   local tSaid
   if there is not a stack "revErrorDisplay" or the mode of stack "revErrorDisplay" is 0 then return empty
   put field "Error" of group "errorDisplay" of stack "revErrorDisplay" into tSaid
   close stack "revErrorDisplay"
   return tourJoin(tSaid)
end tourErrorClosed

-- Find and Replace made wider (#793; tools/oxt/ide-stack-patches/
-- revsearch-wider-window-scripts.txt): what it finds in a stack with long
-- names, which its 450 pixels cut off, is whole at 900, as are its buttons'
-- words and its labels, and as narrow again as it was it looks as it did
-- (ide/tests/search/widerwindow.livecodescript compares every control)
on tour_search_wide
   local tStack, tCard, tFound, tFails, tDefault, tColumn, tNeed, tSaid, i
   put revIDEPaletteToStackName("search") into tStack
   revIDEOpenPalette "search"
   tourWait 1000
   if tStack is empty or there is not a stack tStack then throw "no stack for the palette search"
   put the long id of card 1 of stack tStack into tCard
   if the maxWidth of stack tStack <= 450 then
      close stack tStack
      throw "it cannot be made wider"
   end if

   put the defaultStack into tDefault
   -- (hidden, so that it covers nothing; the search finds it all the same)
   create invisible stack kSearched
   set the defaultStack to kSearched
   set the name of this card to "Invoices and their payments"
   create field "Invoice address: street, town"
   repeat with i = 1 to 9
      create button ("Show the invoice of customer" && i)
   end repeat
   set the defaultStack to tDefault

   try
      dispatch "menuPick" to button "Search In" of tCard with "Specific open stack file"
      put kSearched into field "Specific Stack" of tCard
      put "invoice" into field "Search Term" of tCard
      enable button "Search" of tCard
      dispatch "mouseUp" to button "Search" of tCard
      tourWait 500
      put the number of lines of field "Type" of tCard into tFound
      if tFound is not 11 then put "it found" && tFound && "objects, not 11" & return after tFails

      repeat for each item i in "450,900,450"
         set the width of stack tStack to i
         tourWait 500
         if i is 900 then
            put tourErrorClosed() into tSaid
            if tSaid is not empty then
               tourRecord "INFO search-wide: the error window was in front of it, and was closed:" && tSaid
               if "org.openxtalk.tour.brokenlib" is not in tSaid then put "an error was shown:" && tSaid & return after tFails
               tourWait 300
            end if
            tourShotStack tStack, "20b-search-wide"
            put tourButtonsWhole(tStack) after tFails
            put tourFieldsWhole(tStack) after tFails
         end if
         repeat for each item tColumn in "Name,Card,Stack"
            put the formattedWidth of field tColumn of tCard into tNeed
            -- (its lines go on, out of sight, with the objects' long ids)
            if tColumn is "Stack" then
               put the formattedWidth of word 1 to (the number of words of kSearched) of line 1 of field tColumn of tCard into tNeed
            end if
            tourRecord "INFO search-wide:" && i && "wide, the column" && tColumn && "needs" && tNeed & ", is" && the width of field tColumn of tCard
            if i is 900 and tNeed > the width of field tColumn of tCard then
               put "at 900 pixels the column" && tColumn && "cuts its names off: it is" && the width of field tColumn of tCard && \
                     "wide, they need" && tNeed & return after tFails
            end if
         end repeat
      end repeat
   catch tError
      put tError & return after tFails
   end try
   close stack tStack
   delete stack kSearched
   if tFails is not empty then throw line 1 to -1 of tFails
end tour_search_wide

-- The buttons of the card of the stack pStack whose words do not show
-- whole. A check box's or a radio button's words must fit in what shows
-- them: its own rect, each group it is in, the window, and the room left
-- by a button or a field to its right on the same line; they end at its
-- left and its formattedWidth (its box, its words and its margins) less its
-- right margin. A push button's words, or an option menu's with its arrow,
-- are in the middle of it and must fit in its width: its formattedWidth
-- (an icon button is left out). One in a group that is hidden is not
-- looked at. Empty, or what is cut off
function tourButtonsWhole pStack
   local tDefault, tFails, tRight, tNeed, tOwner, tMargin, tKind, tNext, i
   put the defaultStack into tDefault
   set the defaultStack to pStack
   repeat with i = 1 to the number of buttons of this card
      if the style of button i of this card is "checkbox" then
         put "check box" into tKind
      else if the style of button i of this card is "radioButton" then
         put "radio button" into tKind
      else if the style of button i of this card is among the items of "standard,default" then
         put "button" into tKind
      else if the style of button i of this card is "menu" and the menuMode of button i of this card is "option" then
         put "option menu" into tKind
      else
         next repeat
      end if
      if not tourControlShown(the long id of button i of this card) then next repeat
      -- a check box or a radio button that shows no name has no words to
      -- cut off (the Menu Builder's fold-out triangles, check boxes with
      -- an icon)
      if tKind is among the items of "check box,radio button" and not the showName of button i of this card then next repeat
      if tKind is among the items of "button,option menu" then
         if not the showName of button i of this card then next repeat
         if the showIcon of button i of this card and the icon of button i of this card is not 0 then next repeat
         put the formattedWidth of button i of this card into tNeed
         tourRecord "INFO" && pStack & ":" && tKind && the short name of button i of this card && "needs" && tNeed && \
               "wide, is" && the width of button i of this card
         if tNeed > the width of button i of this card + 2 then
            put "the" && tKind && the short name of button i of this card && "of" && pStack && "on its card" && \
                  the short name of this card && "is cut off: it is" && the width of button i of this card && \
                  "wide, its words need" && tNeed & return after tFails
         end if
         if tKind is "option menu" and the platform is "Linux" then
            get tourMenuWordsClear(the long id of button i of this card, the label of button i of this card)
            if it is not empty then
               put "the option menu" && the short name of button i of this card && "of" && pStack && "on its card" && \
                     the short name of this card && it & return after tFails
            end if
         end if
         next repeat
      end if
      put min(the right of button i of this card, the width of this stack) into tRight
      put the long owner of button i of this card into tOwner
      repeat while word 1 of tOwner is "group"
         put min(tRight, item 3 of the rect of group id (the id of tOwner) of this card) into tRight
         put the long owner of group id (the id of tOwner) of this card into tOwner
      end repeat
      put tourNextOnLine(the long id of button i of this card, false) into tNext
      if tNext is not empty then put min(tRight, item 1 of tNext) into tRight
      put the margins of button i of this card into tMargin
      if the number of items of tMargin is 4 then put item 3 of tMargin into tMargin
      put the left of button i of this card + the formattedWidth of button i of this card - tMargin into tNeed
      tourRecord "INFO" && pStack & ":" && tKind && the short name of button i of this card && "needs to" && tNeed & \
            ", shows to" && tRight && "(margins" && the margins of button i of this card & ")"
      -- (2 points to spare: the words end at tNeed less 1, and a letter's
      -- ink stops short of its advance)
      if tNeed > tRight + 2 then
         put "the" && tKind && the short name of button i of this card && "of" && pStack && "on its card" && \
               the short name of this card && "is cut off at" && tRight && "(it needs to" && tNeed & ")" into tNeed
         if tNext is not empty and item 1 of tNext is tRight then put "," && item 5 to -1 of tNext && "is there" after tNeed
         put tNeed & return after tFails
      end if
   end repeat
   set the defaultStack to tDefault
   if tFails is empty then return empty
   return tFails
end tourButtonsWhole

-- On Linux the engine puts an option menu's words where it puts a push
-- button's, in the middle of the menu when its text is centred or at its
-- left margin, and GTK draws the menu's arrow over the right of the menu:
-- on Ubuntu's theme from 22 to 13 pixels before its right. Where the words
-- pWords of the menu pMenu (its label when empty) end, by their advance,
-- against the arrow's room (kTourMenuArrowRoom: the arrow's 22 pixels less
-- the 2 by which a word's ink stops short of its advance): empty when they
-- end before it. The colour scheme menu's "Follow System Appearance" ran 6
-- pixels into the arrow in 204 pixels (the screenshots of the rc.6.12 pull
-- request: its advance ended 14 pixels before the menu's right); the sort
-- order menus' "Ascending" and Indents' "3", 4 pixels clear of it, end 22
-- and 23 before. A right-aligned menu is left out
constant kTourMenuArrowRoom = 20
function tourMenuWordsClear pMenu, pWords
   local tWords, tMargin, tEnd
   if pWords is empty then put the short name of pMenu into pWords
   put measureText(pWords, pMenu) into tWords
   put the margins of pMenu into tMargin
   if the number of items of tMargin is 4 then put item 1 of tMargin into tMargin
   switch the textAlign of pMenu
      case "left"
         put the left of pMenu + tMargin + 1 + tWords into tEnd
         break
      case "center"
         put the left of pMenu + round((the width of pMenu + tWords) / 2) into tEnd
         break
      default
         return empty
   end switch
   tourRecord "INFO menu words:" && the short name of pMenu && quote & pWords & quote && "end at" && tEnd & \
         ", the arrow's room starts at" && the right of pMenu - kTourMenuArrowRoom && "(" & the textAlign of pMenu & ")"
   if tEnd > the right of pMenu - kTourMenuArrowRoom then
      return "has its words" && quote & pWords & quote && "end at" && tEnd & ", into its arrow (" & \
            the right of pMenu - kTourMenuArrowRoom && "on, the menu is" && the textAlign of pMenu & ")"
   end if
   return empty
end tourMenuWordsClear

-- The buttons that show on the card of the stack pStack and draw nothing
-- but a box of their inherited background colour: opaque, of no style that
-- the theme draws, with no border, no words and no icon that can be found,
-- and no background colour or pattern of their own (a swatch has one). On
-- macOS's dark appearance that box is a light grey: the inherited colour
-- of a disabled control is not the theme's (engine/src/object.cpp). The
-- Menu Builder had two, 18 by 10, after the option menus of the menu's
-- and the item's Mnemonic letter: buttons once showing icon 200606, which
-- no stack has, their only use the tooltip "Unix and Windows systems
-- only" (ide-stack-patches, revmenumanager-mnemonic-boxes.txt). Empty,
-- or a line for each such button
function tourBareBoxes pStack
   local tDefault, tFails, tId, i
   put the defaultStack into tDefault
   set the defaultStack to pStack
   repeat with i = 1 to the number of buttons of this card
      put the long id of button i of this card into tId
      if not tourControlShown(tId) then next repeat
      if not the opaque of tId or the showBorder of tId then next repeat
      if the style of tId is among the items of "menu,checkbox,radioButton,standard" then next repeat
      if the backColor of tId is not empty or the backPattern of tId is not empty then next repeat
      if the showName of tId and (the label of tId is not empty or the short name of tId is not empty) then next repeat
      if the showIcon of tId and tourIconFound(the icon of tId, pStack) then next repeat
      put "the Menu Builder's" && the name of tId && "(" & the rect of tId & ") draws a bare box: opaque, with no words," && \
            "no border and no icon (icon" && the icon of tId & ")" & return after tFails
   end repeat
   set the defaultStack to tDefault
   if tFails is empty then return empty
   return tFails
end tourBareBoxes

-- Whether an image of the id pIcon is in the stack pStack, its main stack
-- and the substacks of that, or another open or main stack: where a
-- button's icon is looked for
function tourIconFound pIcon, pStack
   local tStacks, tStack
   if pIcon is empty or pIcon is 0 then return false
   put pStack & return & the mainStack of stack pStack & return & \
         the substacks of stack (the mainStack of stack pStack) & return & \
         the openStacks & return & the mainStacks into tStacks
   repeat for each line tStack in tStacks
      if tStack is empty or there is not a stack tStack then next repeat
      if there is an image id pIcon of stack tStack then return true
   end repeat
   return false
end tourIconFound

-- Whether the control pControl shows: it is visible, and so is each group
-- it is in, and it is in the window of the defaultStack (some palettes keep
-- controls out to the side, off the window)
function tourControlShown pControl
   local tOwner
   if not the visible of pControl then return false
   if the right of pControl <= 0 or the left of pControl >= the width of this stack or \
         the bottom of pControl <= 0 or the top of pControl >= the height of this stack then return false
   put the long owner of pControl into tOwner
   repeat while word 1 of tOwner is "group"
      if not the visible of tOwner then return false
      put the long owner of tOwner into tOwner
   end repeat
   return true
end tourControlShown

-- A disabled check box's or radio button's words are fainter than an
-- enabled one's on the same window, and still seen. Preferences' "Show
-- classic Start Center" and "Load Start Center when last user stack is
-- closed", and Standalone Settings' "Rename stackfiles generically", were
-- drawn on Windows' dark mode as if enabled, bold and white, beside
-- disabled ones drawn grey (the screenshots of the rc.6.12 release pull
-- request): each had a background colour or pattern saved on it, never
-- painted as it is not opaque, which made the engine keep the etched label
-- of the Windows look (engine/src/buttondraw.cpp,
-- OXTButtonDisabledInkOnDarkTheme). tourLabelInks measures the words of the
-- check boxes and radio buttons that show on the card of the stack pStack
-- (those that are not opaque, so that what is behind them is the window's,
-- with words, whole in the window, in each group they are in and in the
-- screen's working area), and keeps them in sLabelInks until
-- tourDisabledLabels compares them
local sLabelInks

-- A step that measures starts with none kept (one that stopped on an
-- error may have left some)
command tourLabelInksReset
   put empty into sLabelInks
end tourLabelInksReset

command tourLabelInks pStack
   local tDefault, tControl, tWords, tOwner, tRect, tTopLeft, tImage, tBack, tRight, i, tAside, tArea
   put the defaultStack into tDefault
   set the defaultStack to pStack
   put tourToolsAside(the rect of stack pStack) into tAside
   put line 1 of the working screenRects into tArea
   repeat with i = 1 to the number of buttons of this card
      if the style of button i of this card is not among the items of "checkbox,radioButton" then next repeat
      put the long id of button i of this card into tControl
      if the opaque of tControl or not the showName of tControl then next repeat
      if not tourControlShown(tControl) then next repeat
      put the label of tControl into tWords
      if tWords is empty then put the short name of tControl into tWords
      if the number of chars of tWords < 3 then next repeat
      -- whole in the window and in each group it is in (a scrolling
      -- group's controls may be partly out of it)
      put the rect of tControl into tRect
      if item 1 of tRect < 0 or item 2 of tRect < 0 or item 3 of tRect > the width of this stack or \
            item 4 of tRect > the height of this stack then next repeat
      put the long owner of tControl into tOwner
      repeat while word 1 of tOwner is "group"
         if item 1 of tRect < item 1 of the rect of tOwner or item 2 of tRect < item 2 of the rect of tOwner or \
               item 3 of tRect > item 3 of the rect of tOwner or item 4 of tRect > item 4 of the rect of tOwner then
            put empty into tRect
            exit repeat
         end if
         put the long owner of tOwner into tOwner
      end repeat
      if tRect is empty or item 4 of tRect - item 2 of tRect < 12 then next repeat
      put globalLoc(item 1 to 2 of tRect) into tTopLeft
      put item 1 of tTopLeft, item 2 of tTopLeft, item 1 of tTopLeft + item 3 of tRect - item 1 of tRect, \
            item 2 of tTopLeft + item 4 of tRect - item 2 of tRect into tRect
      -- whole in the screen's working area: the snapshot is of the screen,
      -- and on the Mac runners' 1024 x 768 screen the Dock covers the
      -- bottom of a window as tall as Standalone Settings' Android card,
      -- whose last check box ("NFC Tag Reading") then measured the Dock's
      -- icons, as bright as enabled words
      if item 1 of tRect < item 1 of tArea or item 2 of tRect < item 2 of tArea or \
            item 3 of tRect > item 3 of tArea or item 4 of tRect > item 4 of tArea then
         tourRecord "INFO labels:" && the short name of tControl && "on" && the short name of this card && \
               "at" && tRect && "is not whole in the working screenRect" && tArea & ", not measured"
         next repeat
      end if
      tourUnlockScreen "labels"
      set the defaultStack to "oxt_ui_tour"
      lock messages
      import snapshot from rect tRect
      put the long id of last image of card 1 of stack "oxt_ui_tour" into tImage
      put the width of tImage into sPixWidth
      put the height of tImage into sPixHeight
      put the imageData of tImage into sPixData
      delete tImage
      unlock messages
      set the defaultStack to pStack
      if sPixWidth < 1 or the number of bytes of sPixData < sPixWidth * sPixHeight * 4 then next repeat
      -- the window behind it at its top left corner; its words from 26
      -- points in (clear of the box), as far as they reach, 3 points in
      -- from its top and bottom
      put tourLum(1, 1) into tBack
      put min(sPixWidth, 26 + measureText(tWords, tControl) - 6) into tRight
      if tRight < 36 then next repeat
      put (not the enabled of tControl) & tab & tourMaxDiff(26, 3, tRight, sPixHeight - 3, tBack) & tab & \
            the short name of this card & tab & the short name of tControl & return after sLabelInks
   end repeat
   if tAside then tourToolsBack
   set the defaultStack to tDefault
end tourLabelInks

-- The disabled check boxes and radio buttons that tourLabelInks measured
-- whose words are not fainter than the enabled ones' (no more than 0.7 of
-- their median), or are hardly seen (less than 24 from the window behind
-- them), one line for each, and empties sLabelInks. Each measured is in
-- the log. Windows' dark: 223 to 223 (etched), grey ones half; its light,
-- etched, 51 or so to 225
function tourDisabledLabels pWhat
   local tOn, tCount, tMedian, tFails, tLine, tState
   set the itemDelimiter to tab
   repeat for each line tLine in sLabelInks
      if item 1 of tLine is true then
         put "disabled" into tState
      else
         put "enabled" into tState
         put item 2 of tLine & comma after tOn
      end if
      tourRecord "INFO" && pWhat & ": the words of" && item 4 of tLine && "on" && item 3 of tLine && \
            "(" & tState & ") differ from the window by" && item 2 of tLine
   end repeat
   set the itemDelimiter to comma
   delete the last char of tOn
   put the number of items of tOn into tCount
   if tCount > 0 then
      sort items of tOn numeric
      put item (tCount + 1) div 2 of tOn into tMedian
   end if
   tourRecord "INFO" && pWhat & ": the median of" && tCount && "enabled check boxes' and radio buttons' words" && tMedian
   set the itemDelimiter to tab
   repeat for each line tLine in sLabelInks
      if item 1 of tLine is not true then next repeat
      if tMedian is not empty and item 2 of tLine > tMedian * 0.7 then
         put "the disabled" && item 4 of tLine && "on" && item 3 of tLine && "of" && pWhat && \
               "is drawn as if enabled: its words differ from the window by" && item 2 of tLine & \
               ", the enabled ones' by" && tMedian & return after tFails
      else if item 2 of tLine < 24 then
         put "the disabled" && item 4 of tLine && "on" && item 3 of tLine && "of" && pWhat && \
               "is hardly seen: its words differ from the window by" && item 2 of tLine & return after tFails
      end if
   end repeat
   set the itemDelimiter to comma
   put empty into sLabelInks
   return tFails
end tourDisabledLabels

-- The rect and the name of the nearest button or field that shows to the
-- right of the control pControl on its card, on the same line (they share
-- more than half the height of the lower of the two), or empty. Its left
-- is where it starts to show: for a field with no border that is not
-- opaque, the left of its words (an empty one shows nothing and is left
-- out), so a label's words are not taken to run into the next label's
-- empty margin (the Android card's "Required" and "Used"). With pWithin
-- false, one that lies within pControl's width is left out: a check box
-- may hold a menu in a gap of its words on purpose (Search and Replace's
-- "Search [Marked] cards only")
function tourNextOnLine pControl, pWithin
   local tCard, tBest, tLeft, tTop, tBottom, tStart, tWords, j
   put the long owner of pControl into tCard
   repeat while word 1 of tCard is "group"
      put the long owner of tCard into tCard
   end repeat
   put the left of pControl into tLeft
   put the top of pControl into tTop
   put the bottom of pControl into tBottom
   repeat with j = 1 to the number of controls of tCard
      if word 1 of the name of control j of tCard is not among the items of "button,field" then next repeat
      if the long id of control j of tCard is the long id of pControl then next repeat
      if the left of control j of tCard <= tLeft + 8 then next repeat
      if not pWithin and the right of control j of tCard <= the right of pControl then next repeat
      if min(tBottom, the bottom of control j of tCard) - max(tTop, the top of control j of tCard) <= \
            min(tBottom - tTop, the height of control j of tCard) / 2 then next repeat
      if not tourControlShown(the long id of control j of tCard) then next repeat
      put the left of control j of tCard into tStart
      if word 1 of the name of control j of tCard is "field" and not the showBorder of control j of tCard \
            and not the opaque of control j of tCard then
         put tourWordsRect(the long id of control j of tCard) into tWords
         if tWords is empty then next repeat
         put max(tStart, item 1 of tWords) into tStart
      end if
      if tBest is empty or tStart < item 1 of tBest then
         put tStart & comma & item 2 to 4 of the rect of control j of tCard & comma & the name of control j of tCard into tBest
      end if
   end repeat
   return tBest
end tourNextOnLine

-- Where the words of the field pField show on its card: the left, top,
-- right and bottom of its text, with the spaces, tabs and returns at its
-- end left out (the formattedRect of that chunk, so after the field's
-- margins and its textAlign), or empty when it has none
function tourWordsRect pField
   local tText, tLast, tCard
   put the text of pField into tText
   put the number of chars of tText into tLast
   repeat while tLast > 0 and (char tLast of tText is space or char tLast of tText is tab or char tLast of tText is return)
      subtract 1 from tLast
   end repeat
   if tLast is 0 then return empty
   put the long owner of pField into tCard
   repeat while word 1 of tCard is "group"
      put the long owner of tCard into tCard
   end repeat
   return the formattedRect of char 1 to tLast of field id (the id of pField) of tCard
end tourWordsRect

-- The label fields of the card of the stack pStack whose words do not show
-- whole: a field without scrollbars or a border, locked or never focused,
-- whose words start above its top, go past its left or right (it does not
-- wrap) or are taller than it (it wraps), or, in one that does not wrap,
-- reach into a button or a field to their right on the same line. Its
-- words are where the engine lays them out (tourWordsRect), after its
-- margins and as it aligns them. A field with a border is a box that
-- shows a value, such as the Windows card's icon file, and may scroll it;
-- one whose border is 0 wide draws none, and is a label (the xTalk
-- Assistant's are); one in a group that is hidden is not looked at.
-- Empty, or what is cut off
function tourFieldsWhole pStack
   local tDefault, tFails, tNeed, tWords, tWhat, tNext, i
   put the defaultStack into tDefault
   set the defaultStack to pStack
   repeat with i = 1 to the number of fields of this card
      -- (a label: locked, or never takes the focus)
      if (not the lockText of field i of this card and the traversalOn of field i of this card) or \
            the vScrollbar of field i of this card or the hScrollbar of field i of this card or \
            the listBehavior of field i of this card or \
            (the showBorder of field i of this card and the borderWidth of field i of this card > 0) then next repeat
      if field i of this card is empty then next repeat
      if not tourControlShown(the long id of field i of this card) then next repeat
      put the short name of field i of this card && "(" & line 1 of field i of this card & ")" into tWhat
      -- the words start no higher than the field's top, or the field cuts
      -- the tops of their letters off: the xTalk Assistant's Settings,
      -- whose notes had a top margin of 4, had their words start two
      -- points above them, and on Linux the capitals of their first lines
      -- lost a row of pixels (rc.6.12c)
      if the vScroll of field i of this card is 0 then
         put tourWordsRect(the long id of field i of this card) into tWords
         if tWords is not empty and item 2 of tWords < the top of field i of this card then
            put "the field" && tWhat && "of" && pStack && "on its card" && the short name of this card && \
                  "cuts its words' tops off: it starts at" && the top of field i of this card & \
                  ", its words at" && item 2 of tWords & return after tFails
         end if
      end if
      if the dontWrap of field i of this card then
         put tourWordsRect(the long id of field i of this card) into tWords
         if tWords is empty then next repeat
         tourRecord "INFO" && pStack & ": field" && tWhat && "has its words from" && item 1 of tWords && "to" && \
               item 3 of tWords & ", is from" && the left of field i of this card && "to" && the right of field i of this card
         -- (2 points to spare: a letter's ink stops short of its advance)
         if item 3 of tWords > the right of field i of this card + 2 or item 1 of tWords < the left of field i of this card - 2 then
            put "the field" && tWhat && "of" && pStack && "on its card" && the short name of this card && \
                  "is cut off: it is from" && the left of field i of this card && "to" && the right of field i of this card & \
                  ", its words from" && item 1 of tWords && "to" && item 3 of tWords & return after tFails
         end if
         -- a button or a field to their right on the line starts at
         -- least a point after them: Search and Replace's "Replace with:"
         -- touched its box (they end at 205 and it starts there), while a
         -- version number's dots, one point clear of the next box, are as
         -- they should be
         put tourNextOnLine(the long id of field i of this card, true) into tNext
         if tNext is not empty and item 1 of tNext <= min(item 3 of tWords, the right of field i of this card) then
            put "the words of the field" && tWhat && "of" && pStack && "on its card" && the short name of this card && \
                  "end at" && min(item 3 of tWords, the right of field i of this card) & ", in" && item 5 to -1 of tNext && \
                  "(from" && item 1 of tNext & ")" & return after tFails
         end if
      else
         -- the words end at the bottom margin of what they need, and 2
         -- points lower (formattedHeight takes 2 off each margin), and the
         -- field cuts them off inside its border: a field one line too
         -- short showed its second line without its descenders
         put the formattedHeight of field i of this card - the bottomMargin of field i of this card + 2 into tNeed
         tourRecord "INFO" && pStack & ": field" && tWhat && "needs" && tNeed && "high, is" && the height of field i of this card
         if tNeed > the height of field i of this card then
            put "the field" && tWhat && "of" && pStack && "on its card" && the short name of this card && \
                  "is cut off: it is" && the height of field i of this card && "high, its words need" && tNeed & return after tFails
         end if
      end if
   end repeat
   set the defaultStack to tDefault
   if tFails is empty then return empty
   return tFails
end tourFieldsWhole

-- The pixels of the screen where the rect pRect of the card of the stack
-- pStack is, as tourGrab gets those of a control of the controls stack:
-- sPixWidth by sPixHeight points, sPixData their imageData
command tourGrabRect pStack, pRect, pWhat
   local tDefault, tTopLeft, tImage
   tourUnlockScreen pWhat
   put the defaultStack into tDefault
   set the defaultStack to pStack
   put globalLoc(item 1 to 2 of pRect) into tTopLeft
   put item 1 of tTopLeft, item 2 of tTopLeft, \
         item 1 of tTopLeft + item 3 of pRect - item 1 of pRect, \
         item 2 of tTopLeft + item 4 of pRect - item 2 of pRect into pRect
   set the defaultStack to "oxt_ui_tour"
   lock messages
   import snapshot from rect pRect
   put the long id of last image of card 1 of stack "oxt_ui_tour" into tImage
   put the width of tImage into sPixWidth
   put the height of tImage into sPixHeight
   put the imageData of tImage into sPixData
   delete tImage
   unlock messages
   set the defaultStack to tDefault
   if sPixWidth < 1 or the number of bytes of sPixData < sPixWidth * sPixHeight * 4 then throw "no pixels for" && pWhat && "(" & pRect & ")"
end tourGrabRect

-- The luminance most of the points tourGrabRect got have: what is behind
-- a label's words, which are the fewer points
function tourMostLum
   local tCount, tX, tY, tLum, tBest, tMost
   repeat with tY = 0 to sPixHeight - 1
      repeat with tX = 0 to sPixWidth - 1
         add 1 to tCount[tourLum(tX, tY)]
      end repeat
   end repeat
   put 0 into tMost
   repeat for each key tLum in tCount
      if tCount[tLum] > tMost then
         put tCount[tLum] into tMost
         put tLum into tBest
      end if
   end repeat
   return tBest
end tourMostLum

-- How far (of 255) the words of a label must be from the window behind
-- them. Black on the dark windows is 32 (Windows) to 57 (GTK's Adwaita
-- dark) from them, and the theme's light words 170 or more; the theme's
-- dark words on a light window 180 or more
constant kLabelWordsSeen = 100

-- The labels of the card of the stack pStack whose words cannot be made
-- out on the window: "<number measured>" on line 1, then a line for each
-- that is too near what is behind it. A label is a field that shows, is
-- enabled and not opaque (so the window is behind its words) and has
-- words, whole in the window. Its words are where the engine lays them
-- out (tourWordsRect); the points there and two round them are taken from
-- the screen, what most of them are is the window, and the one furthest
-- from that is the words' colour at its fullest
function tourLabelsFaint pStack
   local tDefault, i, tControl, tRect, tBack, tFar, tCount, tFaint, tWhat
   put the defaultStack into tDefault
   set the defaultStack to pStack
   put 0 into tCount
   repeat with i = 1 to the number of fields of this card
      put the long id of field i of this card into tControl
      if the opaque of tControl or the disabled of tControl or not tourControlShown(tControl) then next repeat
      put tourWordsRect(tControl) into tRect
      if tRect is empty then next repeat
      put item 1 of tRect - 2, item 2 of tRect - 2, item 3 of tRect + 2, item 4 of tRect + 2 into tRect
      if item 1 of tRect < 0 or item 2 of tRect < 0 or item 3 of tRect > the width of this stack or \
            item 4 of tRect > the height of this stack then next repeat
      put quote & tourJoin(the text of tControl) & quote into tWhat
      tourGrabRect pStack, tRect, "the label" && tWhat
      set the defaultStack to pStack
      put tourMostLum() into tBack
      put tourMaxDiff(0, 0, sPixWidth, sPixHeight, tBack) into tFar
      add 1 to tCount
      tourRecord "INFO" && pStack & ": the label" && tWhat && "is" && tFar && "of 255 from the" && tBack && "behind it"
      if tFar < kLabelWordsSeen then
         put "the label" && tWhat && "is" && tFar && "of 255 from the window behind it (" & tBack & \
               "), its text colour" && quote & the effective foregroundColor of tControl & quote & return after tFaint
      end if
   end repeat
   set the defaultStack to tDefault
   return tCount & return & tFaint
end tourLabelsFaint

-- Replicate, as Edit > Replicate... opens it for the selected controls
-- (mbOpenReplicate in revmenubar.livecodescript: replicate.oxtstack beside
-- the palettes, modal; here a palette, which shows the same card and lets
-- the tour go on). Up to 0.2.8-dp.1 the stack kept a black text colour of
-- its own and no background, so every word of the dialog was black on the
-- theme's window: on a dark one "Replicate", "times.", "Offset by:",
-- "Scale by:", "pixels" and the rest could hardly be made out (a picture
-- of it in the dark, 12 November 2026; nothing showed this window before).
-- Its labels' words are measured against the window on the screen
on tour_replicate
   local tFile, tStack, tFaint, tDelimiter
   put the itemDelimiter into tDelimiter
   set the itemDelimiter to slash
   put item 1 to -3 of the filename of stack "revMenubar" & slash & "replicate.oxtstack" into tFile
   set the itemDelimiter to tDelimiter
   if there is not a file tFile then throw "no Replicate stack at" && tFile
   put the short name of stack tFile into tStack
   palette stack tFile
   if not tourWaitOpen(tStack, 4000) then throw "Replicate (" & tStack & ") did not open"
   tourWait 600
   tourShotStack tStack, "21-replicate"
   put tourLabelsFaint(tStack) into tFaint
   close stack tStack
   tourRecord "INFO replicate:" && line 1 of tFaint && "labels measured"
   -- "Replicate", "times.", "Offset by:", "h:", "v:", "pixels", "Scale by:" and their like
   if line 1 of tFaint < 6 then throw "only" && line 1 of tFaint && "of Replicate's labels could be measured"
   delete line 1 of tFaint
   if tFaint is not empty then throw "Replicate's words cannot be made out:" && tourJoin(line 1 to -1 of tFaint)
end tour_replicate

on tour_object_library
   -- with Development > Object Library, which also selects the Objects tab
   -- (the stack was saved with the Images tab selected)
   dispatch "revMenubarDevelopmentMenuPick" to stack "revMenuBar" with "Object Library"
   tourWait 1500
   tourShotStack "revImageLibrary", "22-object-library"
   close stack "revImageLibrary"
end tour_object_library

on tour_navigator
   local tBefore, tNew, tFail
   put the openStacks into tBefore
   -- as Tools > Card Navigator does
   send "mbOpenNavigator" to stack "revMenuBar"
   tourWait 1500
   put tourNewStack(tBefore) into tNew
   if tNew is empty then throw "no Card Navigator opened"
   tourShotStack tNew, "23-navigator"
   -- one of the IDE's windows, not a user's stack: its name does not
   -- begin with "rev", and until 0.2.7-rc.6.17 the lists of the user's
   -- stacks (the App Browser's, Standalone Settings') showed it
   -- (OpenXTalkPaul, openxtalk.org p=26111)
   if tNew is among the lines of revFilterStacksList(the mainStacks) then
      close stack tNew
      throw "the IDE lists the Card Navigator among the user's stacks"
   end if
   put tourNavigatorClone(tNew) into tFail
   if tFail is empty then put tourNavigatorShowAll(tNew) into tFail
   close stack tNew
   if tFail is not empty then throw tFail
end tour_navigator

-- The Card Navigator's "Clone Card" (OpenXTalkPaul, openxtalk.org
-- p=26111: a flip-book is made card by card, each a copy of the last):
-- on a stack of two cards, the first named "Frame 1001" (a number that
-- is no card's id) and with a field, a click on it while
-- the first is in front makes a copy of it, with its field, as card 2 and
-- goes to it; the second card is now card 3. The window cannot be
-- changed, and the engine refuses "clone card" while such a stack is the
-- default, which the button's script works around: the default stack is
-- the same after the click. Returns empty, or what went wrong
function tourNavigatorClone pNav
   local tStack, tDefault, tFail
   if there is not a button "Clone Card" of stack pNav then return "the Card Navigator has no Clone Card button"
   put "OXT Tour Flip Book" into tStack
   if there is a stack tStack then delete stack tStack
   create stack tStack
   set the rect of stack tStack to 500, 200, 900, 500
   set the defaultStack to tStack
   create field "frame"
   put "frame 1" into field "frame" of card 1 of stack tStack
   -- a named card: the stack's currentCard is then its name, not its id
   set the name of card 1 of stack tStack to "Frame 1001"
   new card
   set the name of card 2 of stack tStack to "second"
   go card 1 of stack tStack
   put tStack into field "stackName" of stack pNav
   put the defaultStack into tDefault
   send "mouseDown" to button "Clone Card" of stack pNav
   tourWait 300
   if the number of cards of stack tStack is not 3 then
      put "Clone Card made no copy (" & the number of cards of stack tStack && "cards)" into tFail
   else if the number of this card of stack tStack is not 2 then
      put "Clone Card did not go to the copy (card" && the number of this card of stack tStack & ")" into tFail
   else if the number of fields of card 2 of stack tStack is not 1 or field 1 of card 2 of stack tStack is not "frame 1" then
      put "the copy is not the card it was made from" into tFail
   else if the short name of card 2 of stack tStack is not "Frame 1001" then
      put "the copy is not of the card in front (" & the short name of card 2 of stack tStack & ")" into tFail
   else if the short name of card 3 of stack tStack is not "second" then
      put "the copy is not right after the card it was made from" into tFail
   else if the defaultStack is not tDefault then
      put "Clone Card left the default stack" && the defaultStack into tFail
   end if
   delete stack tStack
   return tFail
end tourNavigatorClone

-- The Card Navigator's "Show All" (OpenXTalkPaul, p=26111: "show all
-- cards" flipping through the cards as HyperCard's did, which the engine's
-- does too fast to see): on a stack of four cards, red, green, blue and
-- yellow, a click on it while the red one is in front opens the others in
-- turn and comes back to the red one, at least 50 milliseconds apart (it
-- waits 66 between cards). The stack's openCard reads the middle of the
-- window: the card before the one opening, or that one, never an older
-- one, so each card was on the screen. The default stack is the same after
-- the click, and the buttons of the row do not overlap and fit the
-- window. Returns empty, or what went wrong
local sShowAllStack, sShowAllSeen

function tourNavigatorShowAll pNav
   local tStack, tDefault, tFail, tLast, tButton, tColours, tNames, tLine, tPrevious, tWhen, tWant, i
   if there is not a button "Show All" of stack pNav then return "the Card Navigator has no Show All button"
   put "OXT Tour Show All" into tStack
   put tStack into sShowAllStack
   if there is a stack tStack then delete stack tStack
   create stack tStack
   set the rect of stack tStack to 500, 200, 900, 500
   put "red,green,blue,yellow" into tNames
   put "255,0,0|0,255,0|0,0,255|255,255,0" into tColours
   lock messages
   repeat with i = 1 to 4
      if i > 1 then create card in stack tStack
      set the itemDelimiter to "|"
      set the backColor of card i of stack tStack to item i of tColours
      set the itemDelimiter to comma
      set the name of card i of stack tStack to item i of tNames
   end repeat
   set the script of stack tStack to "on openCard" & return & "send " & quote & "tourShowAllSeen" & quote & " to stack " & quote & "oxt_ui_tour" & quote & return & "end openCard"
   unlock messages
   go card 1 of stack tStack
   tourUnlockScreen "navigator"
   tourWait 300
   put tStack into field "stackName" of stack pNav
   put the defaultStack into tDefault
   put empty into sShowAllSeen
   send "mouseDown" to button "Show All" of stack pNav
   tourRecord "INFO navigator: Show All opened" && replaceText(word 1 to -1 of sShowAllSeen, return, " | ")
   if the number of lines of sShowAllSeen is not 4 then
      put "Show All opened" && the number of lines of sShowAllSeen && "cards, not 4" into tFail
   else if the short name of this card of stack tStack is not "red" then
      put "Show All did not come back to the card it began on" into tFail
   else if the defaultStack is not tDefault then
      put "Show All left the default stack" && the defaultStack into tFail
   else
      put "red" into tPrevious
      put empty into tWhen
      repeat with i = 1 to 4
         put line i of sShowAllSeen into tLine
         put (i mod 4) + 1 into tWant
         if item 1 of tLine is not item tWant of tNames then
            put "Show All opened" && item 1 of tLine && "as card" && i into tFail
            exit repeat
         end if
         if item 3 of tLine is not tPrevious and item 3 of tLine is not item 1 of tLine then
            put "the screen showed" && item 3 of tLine && "as" && item 1 of tLine && "opened, not" && tPrevious && "or" && item 1 of tLine into tFail
            exit repeat
         end if
         if tWhen is not empty and item 2 of tLine - tWhen < 50 then
            put "Show All opened" && item 1 of tLine && "only" && (item 2 of tLine - tWhen) && "ms after the card before it" into tFail
            exit repeat
         end if
         put item 1 of tLine into tPrevious
         put item 2 of tLine into tWhen
      end repeat
   end if
   delete stack tStack
   if tFail is not empty then return tFail
   put 0 into tLast
   repeat for each item tButton in "New Card,Clone Card,Show All,Delete Card"
      if the left of button tButton of stack pNav < tLast then return "the button" && tButton && "overlaps the one before it"
      put the right of button tButton of stack pNav into tLast
   end repeat
   if tLast > the width of stack pNav then return "Delete Card is past the window's right edge"
   return empty
end tourNavigatorShowAll

-- From the openCard of the stack of tourNavigatorShowAll: a line of the
-- card's name, the milliseconds and the colour the screen shows at the
-- middle of the window, as a word
on tourShowAllSeen
   local tRect, tPixel, tWord
   put the rect of stack sShowAllStack into tRect
   put tourPixelAt((item 1 of tRect + item 3 of tRect) div 2, (item 2 of tRect + item 4 of tRect) div 2) into tPixel
   put "other(" & replaceText(tPixel, comma, " ") & ")" into tWord
   if item 1 of tPixel > 200 and item 2 of tPixel < 60 and item 3 of tPixel < 60 then put "red" into tWord
   if item 1 of tPixel < 60 and item 2 of tPixel > 200 and item 3 of tPixel < 60 then put "green" into tWord
   if item 1 of tPixel < 60 and item 2 of tPixel < 60 and item 3 of tPixel > 200 then put "blue" into tWord
   if item 1 of tPixel > 200 and item 2 of tPixel > 200 and item 3 of tPixel < 60 then put "yellow" into tWord
   put the short name of this card of stack sShowAllStack & comma & the milliseconds & comma & tWord & return after sShowAllSeen
end tourShowAllSeen

on tour_about
   local tBefore, tNew
   put the openStacks into tBefore
   -- as Help > About does
   send "mbOpenAbout" to stack "revMenuBar"
   tourWait 2000
   put tourNewStack(tBefore) into tNew
   if tNew is empty then throw "no About window opened"
   tourShotStack tNew, "24-about"
   tourAboutMark tNew, "opened"
   tourRedrawCheck tNew, "lkAppearanceChanged", "24-about-redrawn"
   tourAboutMark tNew, "redrawn"
   close stack tNew
end tour_about

-- The About window's mark is the OXT-Beyond logo (seth, 2026-11-02: the new
-- logo in all the branding): image "heroMark", a copy of the logo the answer
-- and ask dialogs show, not the orange-to-pink tile with the "layers" icon
-- it drew before (that stays only for when the icon stack is missing, which
-- in the IDE it never is)
on tourAboutMark pStack, pWhen
   local tLogo
   if there is a control "heroMarkIcon" of stack pStack or there is a graphic "heroMark" of stack pStack then
      throw "the About window (" & pWhen & ") draws the old layers mark, not the logo"
   end if
   if there is not an image "heroMark" of stack pStack then
      throw "the About window (" & pWhen & ") has no logo (image heroMark)"
   end if
   put the text of image "oxt-l-64.png" of card "theAlertIcons" of stack "revGeneralIcons" into tLogo
   if tLogo is empty or the text of image "heroMark" of stack pStack is not tLogo then
      throw "the About window's mark (" & pWhen & ") is not the logo the dialogs show"
   end if
   if the rect of image "heroMark" of stack pStack is not "28,30,84,86" then
      throw "the About window's mark (" & pWhen & ") is at" && the rect of image "heroMark" of stack pStack & ", not 28,30,84,86"
   end if
end tourAboutMark

-- Help > Dictionary Online (seth's choice 12A of 2026-10-31): the Help
-- menu has the item, and picking it, as the menu bar's Help button does,
-- asks oxtGoURL for OXT-Beyond's own Dictionary on the project's web pages
-- (tools/pages/build_dictionary.py makes it from each release's web IDE,
-- and check_dictionary.py checks it in a browser), not the classic one
-- that calls itself the LiveCode Dictionary. A frontscript catches the
-- address, so no browser opens.
constant kTourOnlineDictionary = "https://sethmorrowsoftware.github.io/OpenXTalk-Beyond/dictionary/"

on tour_dictionary_online
   local tHelp, tDefault, tURL, tError, tScript
   put the text of button "Help" of group "revMenuBar" of stack "revMenuBar" into tHelp
   if "Dictionary Online" is not among the lines of tHelp then
      throw "the Help menu has no Dictionary Online:" && tourJoin(tHelp)
   end if
   put the defaultStack into tDefault
   set the defaultStack to "oxt_ui_tour"
   lock messages
   create invisible button "oxt_ui_tour_url"
   put "on oxtGoURL pURL" & return & \
         "   set the cTourURL of stack " & quote & "oxt_ui_tour" & quote & " to pURL" & return & \
         "end oxtGoURL" into tScript
   -- (a release from before the new names has the one with "rev")
   set the script of it to tScript & return & replaceText(tScript, "oxtGoURL", "revGoURL")
   unlock messages
   set the defaultStack to tDefault
   set the cTourURL of stack "oxt_ui_tour" to empty
   insert the script of button "oxt_ui_tour_url" of stack "oxt_ui_tour" into front
   -- (a click on the menu makes the menu bar's stack the default one, and
   -- its pick sends to "this stack")
   put the defaultStack into tDefault
   try
      set the defaultStack to "revMenuBar"
      dispatch "menuPick" to button "Help" of group "revMenuBar" of stack "revMenuBar" with "Dictionary Online"
   catch tError
   end try
   set the defaultStack to tDefault
   remove the script of button "oxt_ui_tour_url" of stack "oxt_ui_tour" from front
   put the cTourURL of stack "oxt_ui_tour" into tURL
   delete button "oxt_ui_tour_url" of stack "oxt_ui_tour"
   if tError is not empty then
      throw "Help > Dictionary Online failed:" && tourJoin(tError)
   end if
   tourRecord "INFO Help > Dictionary Online opens" && tURL
   if tURL is not kTourOnlineDictionary then
      throw "Help > Dictionary Online opens" && quote & tURL & quote & ", not" && kTourOnlineDictionary
   end if
end tour_dictionary_online

on tour_release_notes
   local tBefore, tNew
   put the openStacks into tBefore
   -- as Help > Release Notes does
   send "tOpenReleaseNotes" to card "Automatic Updates" of stack "revPreferencesGUI"
   tourWait 2000
   put tourNewStack(tBefore) into tNew
   if tNew is empty then throw "no Release Notes window opened"
   tourShotStack tNew, "24b-release-notes"
   local tFails
   put tourSelectedLineInk(tNew, "Release Notes") into tFails
   if tFails is not empty then
      close stack tNew
      throw tFails
   end if
   -- the index of releases, longer than the window shows: the release
   -- selected has its words in the middle of the hilite (measured first,
   -- while the list is as the window drew it), and the last line comes
   -- wholly into view at the end of the scroll
   try
      put tourSelectedLineMiddle(tNew, "Release Notes") into tFails
      if tFails is empty then
         tourIdxLastLine tNew, "Release Notes", "at the end of the scroll"
      end if
   catch tFails
   end try
   if tFails is not empty then
      close stack tNew
      throw tFails
   end if
   tourReleaseNotesSearch tNew
   close stack tNew
end tour_release_notes

-- Release Notes searching for "dark" (its sidebar's search box, as a user
-- types into it), snapshot with the words found marked, and then drawn
-- again as a switch between light and dark draws it: the same release in
-- front, the same search, the same place on the page
command tourReleaseNotesSearch pStack
   local tSaved, tTitle, tScroll, tError
   put the defaultStack into tSaved
   try
      set the defaultStack to the short name of stack pStack
      put "dark" into field "search" of stack pStack
      dispatch "textChanged" to field "search" of stack pStack
      set the vScroll of field "page" of stack pStack to 120
      put field "hdrTitle" of stack pStack into tTitle
      put the vScroll of field "page" of stack pStack into tScroll
   catch tError
   end try
   set the defaultStack to tSaved
   if tError is not empty then throw "Release Notes' search:" && tourJoin(tError)
   tourWait 800
   tourShotStack pStack, "24b-release-notes-search"
   tourRedrawCheck pStack, "lkAppearanceChanged", "24b-release-notes-redrawn"
   if the text of field "search" of stack pStack is not "dark" then
      throw "Release Notes drawn again searches for" && quote & the text of field "search" of stack pStack & quote & ", not dark"
   end if
   if field "hdrTitle" of stack pStack is not tTitle then
      throw "Release Notes drawn again shows" && quote & field "hdrTitle" of stack pStack & quote & ", not" && quote & tTitle & quote
   end if
   if the vScroll of field "page" of stack pStack is not tScroll then
      throw "Release Notes drawn again is scrolled to" && the vScroll of field "page" of stack pStack & ", not" && tScroll
   end if
end tourReleaseNotesSearch

-- The colour of the IDE (richmond62, openxtalk.org p=27245): with none
-- chosen the look's two purples are asked for and not replaced, and Home
-- draws in purple, as before; the swatch for "Teal" clicked in Preferences
-- > Appearance is the choice, and Home opened after it has next to nothing
-- drawn in the purple of its buttons, and a banner that does not run
-- through it; a name that is no choice is refused; and "Default" is the
-- purple again. The choice is left as found.
on tour_look_accent
   local tWas, tPrefs, tChooser, tLabel, tChoice, tProblems, tPurple, tTeal, tBack, tBanner
   put revIDELookAccent() into tWas
   revIDESetLookAccent "Default"
   if revIDELookAccentColor("indigo") is not empty or revIDELookAccentColor("violet") is not empty then
      put "with no colour chosen the purples are replaced; " after tProblems
   end if
   put tourLookAccentPurple("24b-home-accent-default", tBanner) into tPurple
   if tBanner is not true then put "Home's banner is not purple by default; " after tProblems
   -- picked in Preferences
   put revIDEPaletteToStackName("preferences") into tPrefs
   revIDEOpenPalette "preferences"
   tourWait 1200
   dispatch "revPrefsGoSection" to stack tPrefs with "Appearance"
   tourWait 500
   if there is not a group "lookChooser" of card "Appearance" of stack tPrefs then
      close stack tPrefs
      throw "the Appearance pane has no swatches for the colour of the IDE"
   end if
   put the long id of group "lookChooser" of card "Appearance" of stack tPrefs into tChooser
   put the long id of field "lookAccentLabel" of card "Appearance" of stack tPrefs into tLabel
   repeat for each item tChoice in revIDELookAccents() & ",Own"
      if there is not a button ("pick_" & tChoice) of tChooser then put "no swatch for" && tChoice & "; " after tProblems
   end repeat
   if the text of tLabel is not "Color of the IDE: Purple" then put "with no colour chosen the pane says" && quote & the text of tLabel & quote & "; " after tProblems
   if there is a button "lookAccent" of card "Appearance" of stack tPrefs then put "the menu of before is there too; " after tProblems
   tourInFront tPrefs
   set the defaultStack to tPrefs
   click at the loc of button "pick_Teal" of tChooser
   tourWait 300
   if revIDEGetPreference("cIDELookAccent") is not "Teal" or revIDELookAccentColor("indigo") is not a color then
      put "the swatch for Teal clicked: the choice is" && quote & revIDEGetPreference("cIDELookAccent") & quote & "; " after tProblems
   end if
   if the text of tLabel is not "Color of the IDE: Teal" then put "with Teal chosen the pane says" && quote & the text of tLabel & quote & "; " after tProblems
   tourShotStack tPrefs, "24b-preferences-accent"
   close stack tPrefs
   put tourLookAccentPurple("24b-home-accent-teal", tBanner) into tTeal
   if tBanner is not false then put "Home's banner is still purple in Teal; " after tProblems
   -- no choice
   revIDESetLookAccent "Octarine"
   if the result is empty or revIDELookAccent() is not "Teal" then put "a name that is no choice was taken; " after tProblems
   -- the default again
   revIDESetLookAccent "Default"
   if revIDEGetPreference("cIDELookAccent") is not empty then put "Default leaves the choice" && quote & revIDEGetPreference("cIDELookAccent") & quote & "; " after tProblems
   put tourLookAccentPurple(empty, tBanner) into tBack
   if tBanner is not true then put "Home's banner is not purple with Default chosen again; " after tProblems
   revIDESetLookAccent tWas
   tourRecord "INFO look accent: Home's purple points by default" && tPurple & ", in Teal" && tTeal & ", by default again" && tBack
   if tPurple < 20 then put "Home shows only" && tPurple && "points of its purple by default; " after tProblems
   if tTeal * 10 > tPurple then put "Home in Teal still shows" && tTeal && "points of purple (" & tPurple && "by default); " after tProblems
   if tBack < 20 then put "Home shows only" && tBack && "points of its purple with Default chosen again; " after tProblems
   if tProblems is not empty then throw tProblems
end tour_look_accent

-- Opens Home, counts the points of a grid over it that are drawn in the
-- look's indigo (79,70,229, within 40 in each of red, green and blue),
-- and closes it; with pFile, a picture of it is kept. The banner is not
-- counted: its colours and lights move, and with the shade behind its
-- words how much of it is this indigo was any number from 60 to 2600, by
-- the moment. rBanner is true when the banner's colours run through the
-- look's violet
function tourLookAccentPurple pFile, @rBanner
   local tBefore, tNew, tRect, tData, tWidth, tHeight, tX, tY, tAt, tCount, tHero, tScale
   put the openStacks into tBefore
   send "mbOpenHome" to stack "revMenuBar"
   tourWait 2500
   put tourNewStack(tBefore) into tNew
   if tNew is empty then throw "no Home window opened"
   if pFile is not empty then tourShotStack tNew, pFile
   tourInFront tNew
   tourWait 300
   put the rect of stack tNew into tRect
   put the rect of group "hero" of stack tNew into tHero
   put the fillGradient["ramp"] of graphic "heroBg" of stack tNew contains "124,58,237" into rBanner
   import snapshot from rect tRect
   put the imageData of last image into tData
   put the width of last image into tWidth
   put the height of last image into tHeight
   delete last image
   -- (the picture's points for one of the stack: 1, or a screen's scale)
   put tWidth / (item 3 of tRect - item 1 of tRect) into tScale
   put 0 into tCount
   repeat with tY = 2 to tHeight - 1 step 4
      repeat with tX = 2 to tWidth - 1 step 4
         if (tX / tScale, tY / tScale) is within tHero then next repeat
         put (tY * tWidth + tX) * 4 into tAt
         if abs(byteToNum(byte tAt + 2 of tData) - 79) < 40 and abs(byteToNum(byte tAt + 3 of tData) - 70) < 40 \
               and abs(byteToNum(byte tAt + 4 of tData) - 229) < 40 then add 1 to tCount
      end repeat
   end repeat
   close stack tNew
   tourWait 300
   return tCount
end tourLookAccentPurple

-- The menus of the IDE in its colour (oxtIDEColors): with Teal chosen, the
-- item pointed at in a pop-up menu and the name of a menu of the toolbar
-- have Teal behind them and white words on it; with no colour chosen there
-- is none of it in them, as before. The menu pops up as the IDE's do, right
-- after oxtIDELookMenu. On Windows a name in the toolbar is lit as soon as
-- the pointer is on it, on Linux once its menu is open, which a click does
-- here. macOS's menus are the system's
local sLookMenu

on tour_look_menus
   local tWas, tDefault, tName, tChoice, tButton, tAt, tRect, tFile, tBefore, tSeen, tFails
   if the platform is "MacOS" then
      tourRecord "INFO look-menus: macOS's menus are the system's"
      exit tour_look_menus
   end if
   if the platform is "Linux" and shell("command -v xdotool") is empty then
      tourRecord "INFO look-menus: there is no xdotool to open and close a menu with"
      exit tour_look_menus
   end if
   put "OXT Tour Look Menu" into tName
   put the defaultStack into tDefault
   lock messages
   if there is a stack tName then delete stack tName
   create stack tName
   set the rect of stack tName to "300,200,700,500"
   set the defaultStack to tName
   create button "Look menu"
   set the style of it to "menu"
   set the menuMode of it to "popup"
   set the rect of it to "20,20,140,46"
   set the text of it to "A line to point at" & return & "Another line of it" & return & "The last line of it"
   close stack tName
   set the defaultStack to tDefault
   unlock messages
   put the long id of button "View" of group "revMenuBar" of stack "revMenuBar" into tButton
   -- (in an install without the xTalk Suite the IDE says that this tour's own
   -- stack uses SodiumXT, and while that is open no click reaches the toolbar)
   if there is a stack "revKitDialog" and the mode of stack "revKitDialog" is not 0 then
      close stack "revKitDialog"
      tourWait 300
   end if
   put oxtIDELookAccent() into tWas
   repeat for each item tChoice in "Teal,Default"
      oxtIDESetLookAccent tChoice
      go stack tName
      tourWait 800
      -- the item of a pop-up menu
      tourMoveMouse "620,440"
      tourWait 300
      put "24c-menu-item-" & toLower(tChoice) into sLookMenu
      send "tourLookMenuPoint 690,452" to me in 700 milliseconds
      oxtIDELookMenu the long id of button "Look menu" of stack tName
      popup button "Look menu" of stack tName at 340,240
      tourLookMenuWait
      put tourLookMenuSeen("24c-menu-item-" & toLower(tChoice)) into tSeen
      tourRecord "INFO look-menus:" && tChoice & ", the item pointed at:" && item 1 of tSeen && "points in Teal," && item 2 of tSeen && "white ones beside them"
      if tChoice is "Teal" and (item 1 of tSeen < 400 or item 2 of tSeen < 20) then
         put "in Teal, the item pointed at has" && item 1 of tSeen && "points of it and" && item 2 of tSeen && "white ones" & return after tFails
      else if tChoice is "Default" and item 1 of tSeen > 0 then
         put "with no colour chosen, the item pointed at has" && item 1 of tSeen && "points of Teal" & return after tFails
      end if
      -- a name in the toolbar: its own points, without the line under it
      close stack tName
      tourInFront "revMenuBar"
      tourMouseAway
      put the rect of tButton into tRect
      put (item 1 of tRect + the left of stack "revMenuBar") & comma & (item 2 of tRect + the top of stack "revMenuBar") & comma & \
            (item 3 of tRect + the left of stack "revMenuBar") & comma & (item 4 of tRect + the top of stack "revMenuBar" - 3) into tRect
      put "24c-menu-name-" & toLower(tChoice) into tFile
      tourShotRect tRect, tFile
      put tourLookMenuPoints(tFile) into tBefore
      put tourScreenLoc(tButton, "revMenuBar") into tAt
      -- (the toolbar can miss the first time)
      repeat 4 times
         tourMoveMouse (item 1 of tAt - 3) & "," & (item 2 of tAt - 3)
         tourWait 200
         tourMoveMouse tAt
         tourWait 500
         if the platform is "Linux" then
            get shell("xdotool click 1")
            tourWait 500
         end if
         tourShotRect tRect, tFile
         if tourLookMenuPoints(tFile) is not tBefore then exit repeat
      end repeat
      if tourLookMenuPoints(tFile) is tBefore then
         put "with" && tChoice && "chosen, View in the toolbar was not lit" & return after tFails
      else if the platform is "Linux" then
         tourPressEscape
         tourWait 500
      end if
      put tourLookMenuSeen(tFile) into tSeen
      tourRecord "INFO look-menus:" && tChoice & ", the name in the toolbar:" && item 1 of tSeen && "points in Teal," && item 2 of tSeen && "white ones beside them"
      if tChoice is "Teal" and (item 1 of tSeen < 200 or item 2 of tSeen < 10) then
         put "in Teal, the name of the menu has" && item 1 of tSeen && "points of it and" && item 2 of tSeen && "white ones" & return after tFails
      else if tChoice is "Default" and item 1 of tSeen > 0 then
         put "with no colour chosen, the name of the menu has" && item 1 of tSeen && "points of Teal" & return after tFails
      end if
      tourMouseAway
   end repeat
   oxtIDESetLookAccent tWas
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_look_menus

-- LiveCode's Dictionary in the colour of the IDE (oxtIDEColors): its two
-- pages themselves say which colour a link, the line of a menu that is
-- chosen, and the guide that is read have. With no colour chosen they are as
-- they always were; with Teal chosen while a page is open it is in Teal at
-- once, and so is the page opened next; and Default brings back what was
on tour_look_dictionary
   local tWas, tBefore, tNew, tStock, tWant, tSaid, tFails, tError
   if the cDictionaryDisplayMethod of stack "revPreferences" is true or revIDEBrowserWidgetUnavailable() then
      tourRecord "INFO look-dictionary: no browser widget shows LiveCode's Dictionary"
      exit tour_look_dictionary
   end if
   put oxtIDELookAccent() into tWas
   try
      oxtIDESetLookAccent "Default"
      put the openStacks into tBefore
      send "mbNewDictionaryDisplay" to stack "revMenuBar"
      repeat 40 times
         put tourNewStack(tBefore) into tNew
         if tNew is not empty then exit repeat
         tourWait 500
      end repeat
      if tNew is empty then throw "no dictionary window opened"
      tourLookDictionaryPage tNew, "showGuides"
      put tourLookDictionarySaid(tNew) into tStock["guides"]
      tourLookDictionaryPage tNew, "showAPIs"
      put tourLookDictionarySaid(tNew) into tStock["entries"]
      -- Teal, chosen while the entries are open
      oxtIDESetLookAccent "Teal"
      put oxtIDELookColor("accentInk") && oxtIDELookColor("accent") && oxtIDELookColor("accentInk") into tWant
      tourWait 500
      put tourLookDictionarySaid(tNew) into tSaid
      tourRecord "INFO look-dictionary: a link, a chosen line, a guide that is read: by default" && tStock["entries"] & \
            ", of the guides" && tStock["guides"] & "; in Teal" && tSaid
      if tSaid is not tWant then put "with Teal chosen while it is open the page has" && tSaid & ", not" && tWant & return after tFails
      if tStock["entries"] is tWant or tStock["guides"] is tWant then put "the pages have the same colours with Teal and without" & return after tFails
      tourShotStack tNew, "24d-dictionary-teal"
      -- the page opened next
      tourLookDictionaryPage tNew, "showGuides"
      put tourLookDictionarySaid(tNew) into tSaid
      if tSaid is not tWant then put "the guides opened in Teal have" && tSaid & ", not" && tWant & return after tFails
      -- the default again
      oxtIDESetLookAccent "Default"
      tourWait 500
      put tourLookDictionarySaid(tNew) into tSaid
      if tSaid is not tStock["guides"] then put "with Default chosen again the guides have" && tSaid & ", not" && tStock["guides"] & return after tFails
      tourLookDictionaryPage tNew, "showAPIs"
      put tourLookDictionarySaid(tNew) into tSaid
      if tSaid is not tStock["entries"] then put "opened with Default chosen again the entries have" && tSaid & ", not" && tStock["entries"] & return after tFails
   catch tError
   end try
   if tNew is not empty and there is a stack tNew and the mode of stack tNew is not 0 then close stack tNew
   oxtIDESetLookAccent tWas
   if tError is not empty then throw "LiveCode's Dictionary in the colour of the IDE:" && tourJoin(tError)
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_look_dictionary

-- The page of LiveCode's Dictionary that pMessage ("showAPIs", "showGuides")
-- brings, once the widget shows it
command tourLookDictionaryPage pStack, pMessage
   local tMark, tHtml
   if pMessage is "showGuides" then
      put "documentation" into tMark
   else
      put "filters_container" into tMark
   end if
   dispatch pMessage to stack pStack
   repeat 60 times
      tourWait 500
      try
         put the htmlText of widget "Dictionary" of stack pStack into tHtml
      catch tHtml
         put empty into tHtml
      end try
      if tHtml contains "id=" & quote & tMark & quote then exit tourLookDictionaryPage
   end repeat
   throw "no page with" && tMark && "after" && pMessage
end tourLookDictionaryPage

-- The colours that the page of the Dictionary's widget draws in, as the page
-- works them out: a link, what is behind the line of a menu that is chosen,
-- and a guide that is read, each "r,g,b", with a space between them. Things
-- of those kinds are put into the page for it, and taken out again
function tourLookDictionarySaid pStack
   local tSaid
   put tourPageReport(pStack, "(function(){var d=document.createElement('div');d.className='bs-docs-container';" & \
         "d.innerHTML='<div id=" & quote & "lcdoc_body" & quote & "><a href=" & quote & "#" & quote & ">a</a></div><ul class=" & quote & "dropdown-menu" & quote & "><li class=" & quote & "active" & quote & "><a href=" & quote & "#" & quote & ">b</a></li></ul>" & \
         "<div class=" & quote & "bs-docs-sidebar" & quote & "><ul class=" & quote & "nav" & quote & "><li class=" & quote & "active" & quote & "><a href=" & quote & "#" & quote & ">c</a></li></ul></div>';" & \
         "document.body.appendChild(d);var a=d.querySelectorAll('a'),s=function(e,p){return window.getComputedStyle(e)[p].replace(/[^0-9,]/g,'');};" & \
         "var r=s(a[0],'color')+' '+s(a[1],'backgroundColor')+' '+s(a[2],'color');document.body.removeChild(d);liveCode.oxtTourReport(r);})();") into tSaid
   return tSaid
end tourLookDictionarySaid

-- With a menu open: the pointer goes to this place on the screen, in two
-- moves, so that the engine sees it arrive, a picture is taken of what is
-- round it, and Escape closes the menu. A message of its own, for the menu
-- is open meanwhile
on tourLookMenuPoint pX, pY
   tourMoveMouse (pX - 6) & comma & (pY - 2)
   tourWait 60
   tourMoveMouse pX & comma & pY
   send ("tourLookMenuShot" && pX & comma & pY) to me in 400 milliseconds
end tourLookMenuPoint

on tourLookMenuShot pX, pY
   local tError
   try
      tourShotRect (pX - 60) & comma & (pY - 16) & comma & (pX + 200) & comma & (pY + 60), sLookMenu
   catch tError
      tourRecord "INFO" && sLookMenu && "FAILED" && tourJoin(tError)
   end try
   tourPressEscape
   put "done" into sLookMenu
end tourLookMenuShot

-- Until the picture is taken and the menu has gone (on Windows the key
-- comes when PowerShell has started)
command tourLookMenuWait
   repeat 150 times
      if sLookMenu is "done" and the menuObject is empty then exit repeat
      tourWait 100
   end repeat
   if sLookMenu is not "done" then throw "the picture" && sLookMenu && "was not taken"
   if the menuObject is not empty then tourRecord "INFO look-menus: Escape has not closed the menu in 15 seconds"
   tourWait 300
end tourLookMenuWait

-- The picture pFile's own points: its width and height on the first line,
-- then its imageData
function tourLookMenuPoints pFile
   local tDefault, tData, tWidth, tHeight, tError
   put the defaultStack into tDefault
   lock messages
   try
      if there is a stack "oxt_ui_tour_pixels" then delete stack "oxt_ui_tour_pixels"
      create invisible stack "oxt_ui_tour_pixels"
      set the defaultStack to "oxt_ui_tour_pixels"
      import paint from file (sOut & slash & pFile & ".png")
      put the imageData of the last image into tData
      put the width of the last image into tWidth
      put the height of the last image into tHeight
   catch tError
   end try
   if there is a stack "oxt_ui_tour_pixels" then delete stack "oxt_ui_tour_pixels"
   set the defaultStack to tDefault
   unlock messages
   if tError is not empty then throw "the picture" && pFile && "cannot be read:" && tourJoin(tError)
   return tWidth & comma & tHeight & return & tData
end tourLookMenuPoints

-- How many points of the picture pFile are Teal (its first colour, which is
-- behind what is lit), and how many between those of a row are much lighter:
-- white words. (A thin line of a letter is not quite white where the system
-- smooths it, and on Windows not in each of its three colours alike)
function tourLookMenuSeen pFile
   local tData, tWidth, tHeight, tX, tY, tAt, tTeal, tWhite, tRowTeal, tSince
   put tourLookMenuPoints(pFile) into tData
   put item 1 of line 1 of tData into tWidth
   put item 2 of line 1 of tData into tHeight
   delete line 1 of tData
   put 0 into tTeal
   put 0 into tWhite
   repeat with tY = 0 to tHeight - 1
      put 0 into tRowTeal
      -- (light ones since the last in Teal)
      put 0 into tSince
      repeat with tX = 0 to tWidth - 1
         put (tY * tWidth + tX) * 4 into tAt
         if abs(byteToNum(byte tAt + 2 of tData) - 15) <= 3 and abs(byteToNum(byte tAt + 3 of tData) - 118) <= 3 \
               and abs(byteToNum(byte tAt + 4 of tData) - 110) <= 3 then
            if tRowTeal > 0 then add tSince to tWhite
            put 0 into tSince
            add 1 to tRowTeal
         else if byteToNum(byte tAt + 2 of tData) > 115 and byteToNum(byte tAt + 3 of tData) > 175 and byteToNum(byte tAt + 4 of tData) > 170 then
            add 1 to tSince
         end if
      end repeat
      add tRowTeal to tTeal
   end repeat
   return tTeal & comma & tWhite
end tourLookMenuSeen

-- Home on the desktop, as Help > Welcome to OXT-Beyond opens it, at the
-- size it opens at and made bigger, where its pages stay in the middle
on tour_home
   local tBefore, tNew, tRect
   put the openStacks into tBefore
   send "mbOpenHome" to stack "revMenuBar"
   tourWait 2500
   put tourNewStack(tBefore) into tNew
   if tNew is empty then throw "no Home window opened"
   tourShotStack tNew, "24a-home"
   tourHomeMark tNew, "opened"
   put the rect of stack tNew into tRect
   set the rect of stack tNew to item 1 of tRect, item 2 of tRect, item 1 of tRect + 1200, item 2 of tRect + 760
   tourWait 1500
   tourShotStack tNew, "24a-home-resized"
   -- (as the screen allowed it: a small screen keeps it smaller)
   put the rect of stack tNew into tRect
   tourRedrawCheck tNew, "hmAppearanceChanged", "24a-home-redrawn"
   tourHomeMark tNew, "redrawn"
   if the rect of stack tNew is not tRect then
      throw "Home drawn again is not the size it was (" & the rect of stack tNew & ", was" && tRect & ")"
   end if
   close stack tNew
end tour_home

-- Home's mark, at the top of its sidebar in every place (Home, the
-- Academy, How-to, Guides and Examples), is the OXT-Beyond logo, as the
-- About window's is (seth, 2026-11-02: the new logo in all the branding):
-- image "sideMark", a copy of the logo the answer and ask dialogs show,
-- not the orange-to-pink tile with the "layers" icon it drew before (that
-- stays only for when the icon stack is missing, which in the IDE it never
-- is). Learn and the Academy opened on their own, outside Home, keep their
-- own marks, so this looks at Home's window.
on tourHomeMark pStack, pWhen
   local tLogo
   if there is a control "sideMarkIcon" of stack pStack or there is a graphic "sideMark" of stack pStack then
      throw "Home's sidebar (" & pWhen & ") draws the old layers mark, not the logo"
   end if
   if there is not an image "sideMark" of stack pStack then
      throw "Home's sidebar (" & pWhen & ") has no logo (image sideMark)"
   end if
   put the text of image "oxt-l-64.png" of card "theAlertIcons" of stack "revGeneralIcons" into tLogo
   if tLogo is empty or the text of image "sideMark" of stack pStack is not tLogo then
      throw "Home's sidebar mark (" & pWhen & ") is not the logo the dialogs show"
   end if
   if the rect of image "sideMark" of stack pStack is not "20,22,56,58" then
      throw "Home's sidebar mark (" & pWhen & ") is at" && the rect of image "sideMark" of stack pStack & ", not 20,22,56,58"
   end if
end tourHomeMark

-- A window that follows light and dark (#221) hears the IDE's
-- ideSystemAppearanceChanged, and drawn again as a switch draws it (the
-- message pMessage, sent with it the defaultStack, as its recheck sends
-- it) is whole: the same number of controls, the defaultStack as it was,
-- and it is snapshot again as pShot. The tour cannot turn the desktop
-- dark between two shots, so it is drawn again in the same appearance.
command tourRedrawCheck pStack, pMessage, pShot
   local tBefore, tSaved, tAfter
   if not tourHears(pStack, "ideSystemAppearanceChanged") then
      throw pStack && "does not hear ideSystemAppearanceChanged"
   end if
   put the number of controls of this card of stack pStack into tBefore
   put the defaultStack into tSaved
   set the defaultStack to the short name of stack pStack
   dispatch pMessage to stack pStack
   set the defaultStack to tSaved
   tourWait 800
   put the number of controls of this card of stack pStack into tAfter
   tourRecord "INFO" && pShot & ":" && tAfter && "controls, were" && tBefore
   if tAfter is not tBefore then
      throw pStack && "drawn again has" && tAfter && "controls, not" && tBefore
   end if
   tourShotStack pStack, pShot
end tourRedrawCheck

-- The IDE's own dialog in the look of Learn (palettes/kitdialog), as the
-- update check and the warning before a stack opens show it: modal, so it
-- is snapshot and closed by a message sent before it opens
on tour_kit_dialog
   local tSpec, tChoice
   put "OXT-Beyond Updates" into tSpec["title"]
   put "A message from the screenshot tour" into tSpec["heading"]
   put "In the look of Learn" into tSpec["subheading"]
   put "rocket" into tSpec["icon"]
   put "What it says:" & return & "- A first line" & return & "- A second line" & return & return & \
         "A last paragraph, long enough to wrap onto a second line of the dialog's panel of text." into tSpec["text"]
   put "A tip, on Learn's tinted panel." into tSpec["callout"]
   put "tip" into tSpec["calloutKind"]
   put "on mouseUp" & return & "   answer " & quote & "Hello" & quote & " -- in Learn's colours" & return & "end mouseUp" into tSpec["code"]
   put "Later" & return & "Open Release Page" into tSpec["buttons"]
   put "Later" into tSpec["cancel"]
   send "tourShotKitDialog" to me in 1500 milliseconds
   if not revIDEKitDialog(tSpec, tChoice) then throw "the dialog did not open"
   if tChoice is not "Later" then throw "the dialog chose" && quote & tChoice & quote & ", not Later"
end tour_kit_dialog

on tourShotKitDialog
   local tError
   try
      tourShotStack "revKitDialog", "24c-kit-dialog"
   catch tError
      tourRecord "INFO 24c-kit-dialog FAILED" && tourJoin(tError)
   end try
   if there is a stack "revKitDialog" and the mode of stack "revKitDialog" is not 0 then
      close stack "revKitDialog"
   end if
end tourShotKitDialog

-- File > Share Stack... (palettes/share, revIDEActionShareStack), which
-- packs a stack for the OXT Community Stacks: its window, what it says
-- when Pack My Stack is pressed too soon, the package it writes (to a
-- folder of the tour's, not the Desktop) and the screen that says what
-- to do with it. Both are modal, so each is snapshot and answered by a
-- message sent before it opens.
local sShareNotes

on tour_share_stack
   local tFolder, tFile, tStack, tPackage, tItems, tWant, tItem, tListing, tSaved, tError, tAuthor, tLicence
   put empty into sShareNotes
   -- (the window remembers the name and the licence last given: the
   -- tour's are not left behind)
   put revIDEGetPreference("ShareStack_author") into tAuthor
   put revIDEGetPreference("ShareStack_licence") into tLicence
   revIDESetPreference "ShareStack_author", empty
   revIDESetPreference "ShareStack_licence", empty
   put specialFolderPath("temporary") & "/oxt_tour_share_" & the milliseconds into tFolder
   create folder tFolder
   if there is no folder tFolder then throw "no folder" && tFolder
   put tFolder & "/Tour Beat Box.oxtstack" into tFile
   put the defaultStack into tSaved
   try
      create stack "OXT Tour Share"
      put the long id of it into tStack
      set the label of tStack to "Tour Beat Box"
      set the rect of tStack to 240, 200, 720, 520
      set the defaultStack to "OXT Tour Share"
      create button "Play"
      set the script of button "Play" to "on mouseUp" & return & "   beep" & return & "end mouseUp"
      set the defaultStack to tSaved
      set the filename of tStack to tFile
      save tStack
      if there is no file tFile then throw "the stack to share was not saved"
      revIDESetUnedited "OXT Tour Share"
      tourWait 500

      send "tourShotShareStack" to me in 1500 milliseconds
      revIDEActionShareStack tStack, tFolder
      put the result into tPackage
      if sShareNotes is not empty then throw sShareNotes
      if tPackage is empty or there is no file tPackage then
         throw "Share Stack made no package:" && quote & tPackage & quote
      end if
      tourRecord "INFO share-stack: package" && tPackage

      -- What the gallery's tools/accept.py wants: one folder,
      -- stacks/<name>/<version>/, with the listing, the stack and the picture
      revZipOpenArchive tPackage, "read"
      if the result is not empty then throw "the package does not open:" && the result
      put revZipEnumerateItems(tPackage) into tItems
      put "stacks/tour-beat-box/1.0/listing.json,stacks/tour-beat-box/1.0/Tour Beat Box.oxtstack," & \
            "stacks/tour-beat-box/1.0/screenshot.png" into tWant
      repeat for each item tItem in tWant
         if tItem is not among the lines of tItems then
            revZipCloseArchive tPackage
            throw "the package has no" && tItem & ":" && tourJoin(tItems)
         end if
      end repeat
      if the number of lines of tItems is not 3 then
         revZipCloseArchive tPackage
         throw "the package has more than its three files:" && tourJoin(tItems)
      end if
      revZipExtractItemToVariable tPackage, "stacks/tour-beat-box/1.0/listing.json", "tListing"
      revZipCloseArchive tPackage
      put textDecode(tListing, "UTF-8") into tListing
      tourRecord "INFO share-stack: listing" && tourJoin(tListing)
      repeat for each item tItem in "title|Tour Beat Box,author|A. Tourist,licence|GPL-3.0-only,main|Tour Beat Box.oxtstack,screenshot|screenshot.png"
         set the itemDelimiter to "|"
         get quote & item 1 of tItem & quote & ": " & quote & item 2 of tItem & quote
         set the itemDelimiter to comma
         if it is not in tListing then throw "the listing has no" && it
      end repeat
      if url ("binfile:" & tFile) is empty then throw "the stack's own file is gone"
   catch tError
   end try
   set the defaultStack to tSaved
   repeat for each item tItem in "revShareStack,revKitDialog"
      if there is a stack tItem and the mode of stack tItem is not 0 then
         close stack tItem
      end if
   end repeat
   if there is a stack "OXT Tour Share" then
      delete stack "OXT Tour Share"
   end if
   if tPackage is not empty and there is a file tPackage then delete file tPackage
   if there is a file tFile then delete file tFile
   if there is a folder tFolder then delete folder tFolder
   revIDESetPreference "ShareStack_author", tAuthor
   revIDESetPreference "ShareStack_licence", tLicence
   if tError is not empty then throw tError
end tour_share_stack

-- The window is open: snapshot as it opens, Pack My Stack pressed with
-- nothing typed (it says what is missing and packs nothing), then filled
-- in, ticked and packed
on tourShotShareStack
   local tError, tWin
   put "revShareStack" into tWin
   try
      if there is not a stack tWin or the mode of stack tWin is 0 then
         throw "the Share Stack window did not open"
      end if
      if the text of field "title" of stack tWin is not "Tour Beat Box" then
         throw "the title is" && quote & the text of field "title" of stack tWin & quote & ", not the stack's label"
      end if
      tourShotStack tWin, "24c2-share-stack"
      send "lkAction pack" to stack tWin
      if field "problem" of stack tWin is empty or the mode of stack tWin is 0 then
         throw "Pack My Stack with no name given said nothing"
      end if
      tourRecord "INFO share-stack: too soon:" && field "problem" of stack tWin
      if field "problem" of stack tWin is not "Your name is missing." then
         throw "Pack My Stack with no name given said" && quote & field "problem" of stack tWin & quote
      end if
      put "A. Tourist" into field "author" of stack tWin
      put "A drum machine with sixteen steps. Click the squares to lay down a beat." into field "about" of stack tWin
      put "music, sound" into field "tags" of stack tWin
      send "lkAction pack" to stack tWin
      if field "problem" of stack tWin is empty or the mode of stack tWin is 0 then
         throw "Pack My Stack without the box ticked said nothing"
      end if
      send "lkAction agree" to stack tWin
      dispatch "textChanged" to field "about" of stack tWin
      tourWait 300
      tourShotStack tWin, "24c3-share-stack-filled"
      send "tourShotSharePacked" to me in 1500 milliseconds
      send "lkAction pack" to stack tWin
   catch tError
      put tourJoin(tError) into sShareNotes
      if there is a stack tWin and the mode of stack tWin is not 0 then
         close stack tWin
      end if
   end try
end tourShotShareStack

-- The package is made: the screen that says where it is and what to do
on tourShotSharePacked
   local tError
   try
      if there is not a stack "revKitDialog" or the mode of stack "revKitDialog" is 0 then
         throw "nothing said that the stack was packed"
      end if
      tourShotStack "revKitDialog", "24c4-share-stack-packed"
   catch tError
      put tourJoin(tError) into sShareNotes
   end try
   if there is a stack "revKitDialog" and the mode of stack "revKitDialog" is not 0 then
      close stack "revKitDialog"
   end if
end tourShotSharePacked

-- OXT-Beyond Experimental: File > Deploy to Server (Experimental)...
-- (revmenubar's revMenubarDeployToServer), Beyond Remote's Deploy window
-- of the kit the package carries (Toolset/remote-kit, tools/oxt/package.py
-- REMOTE_KIT), picked from the File menu as a user picks it: the window
-- opens modeless, fills in the kit it sits in, and its buttons work with
-- the Pointer tool chosen (a click on a button of a toplevel window would
-- select it). Its "Read the script" button, clicked with no script named,
-- says so. In a source tree it is the window of tools/remote/ide, which
-- has no kit around it.
on tour_deploy_to_server
   local tWin, tMb, tTool, tLine, tFound, tKit, tWant, tSaid, tDefault, tError, tName
   put "BeyondRemoteDeploy" into tWin
   put "revMenuBar" into tMb
   put the tool into tTool
   try
      if there is a stack tWin then throw "the Deploy window was open before the step"
      dispatch "revMenubarBuildMenus" to stack tMb
      repeat for each line tLine in the text of button "File" of group "revMenuBar" of stack tMb
         if tLine is "Deploy to Server (Experimental)..." then put true into tFound
      end repeat
      if tFound is not true then throw "the File menu has no Deploy to Server (Experimental)..., or it is greyed out"
      choose pointer tool
      dispatch "menuPick" to button "File" of group "revMenuBar" of stack tMb with "Deploy to Server (Experimental)..."
      tourWait 1000
      if there is not a stack tWin or the mode of stack tWin is 0 then throw "the Deploy window did not open"
      tourRecord "INFO deploy-to-server: opened from" && the effective filename of stack tWin && "in mode" && the mode of stack tWin
      if the mode of stack tWin is not 3 then throw "the Deploy window is in mode" && the mode of stack tWin & ", not modeless (3)"
      put revIDESpecialFolderPath("Toolset") & "/remote-kit" into tKit
      if there is a folder tKit then
         put tKit into tWant
      else
         tourRecord "INFO deploy-to-server: this layout has no Toolset/remote-kit (a source tree, or a package from before it)"
      end if
      if line 1 of field "kit" of stack tWin is not tWant then
         throw "the kit filled in is" && quote & line 1 of field "kit" of stack tWin & quote & ", not" && quote & tWant & quote
      end if
      if field "status" of stack tWin is not empty then
         throw "with the Pointer tool the window says:" && field "status" of stack tWin
      end if
      tourShotStack tWin, "24c5-deploy-to-server"
      -- (a click's point is in the default stack's window)
      put the defaultStack into tDefault
      set the defaultStack to tWin
      click at the loc of button "read" of stack tWin
      set the defaultStack to tDefault
      tourWait 500
      put field "status" of stack tWin into tSaid
      tourRecord "INFO deploy-to-server: Read the script, clicked with no script:" && tSaid
      if tSaid is empty then throw "a click on Read the script with the Pointer tool did nothing"
      -- and Try it here... opens the Try Out window beside it, modeless too
      set the defaultStack to tWin
      click at the loc of button "tryOut" of stack tWin
      set the defaultStack to tDefault
      tourWait 1000
      if there is not a stack "BeyondRemoteTryOut" or the mode of stack "BeyondRemoteTryOut" is 0 then
         throw "a click on Try it here... opened no Try Out window"
      end if
      tourRecord "INFO deploy-to-server: Try it here... opened the Try Out window in mode" && the mode of stack "BeyondRemoteTryOut"
      if the mode of stack "BeyondRemoteTryOut" is not 3 then
         throw "the Try Out window is in mode" && the mode of stack "BeyondRemoteTryOut" & ", not modeless (3)"
      end if
      -- and both, open, are the IDE's windows, not among the user's stacks
      -- (revFilterStacksList: the App Browser's list, Standalone
      -- Settings'), as revStackNameIsIDEStack knows them by their files.
      -- (Before it did, only the ide-stacks step could see it, and only
      -- when the clean-up below left a window in memory.)
      put revFilterStacksList(the mainStacks) into tSaid
      repeat for each item tName in "BeyondRemoteDeploy,BeyondRemoteTryOut"
         if tName is among the lines of tSaid then
            throw "the IDE lists its window" && tName && "among the user's stacks while it is open"
         end if
      end repeat
      tourRecord "INFO deploy-to-server: neither window is listed among the user's stacks"
      -- and so the Window menu lists them as the IDE's windows, by their
      -- titles (kWindowMenuIDEWindows), as it listed them before
      dispatch "revMenubarBuildMenus" to stack tMb
      put the text of button "Window" of group "revMenuBar" of stack tMb into tSaid
      repeat for each item tName in "BeyondRemoteDeploy,BeyondRemoteTryOut"
         if not (tSaid contains ("|stack" && quote & tName & quote)) then
            throw "the Window menu does not list the open window" && tName & ":" && tSaid
         end if
      end repeat
      if not (tSaid contains "Beyond Remote: Deploy to Server/|") then
         throw "the Window menu does not list the Deploy window by its title:" && tSaid
      end if
   catch tError
   end try
   repeat for each item tWin in "BeyondRemoteTryOut,BeyondRemoteDeploy"
      if there is a stack tWin then
         -- (nothing of it is to be saved: the IDE is not to ask)
         try
            revIDESetUnedited tWin
         catch tSaid
         end try
         close stack tWin
         if there is a stack tWin then delete stack tWin
      end if
   end repeat
   choose tTool
   if tError is not empty then throw tError
end tour_deploy_to_server

-- File > Community Stacks... (palettes/community,
-- revIDEActionCommunityStacks), the gallery of shared stacks in the IDE,
-- on a gallery of the tour's own: three stacks in a folder, their list
-- signed with a key made here. The window shows the list only with that
-- signature (a list that was changed after it was signed, and one with
-- no signature, are refused and say so); a copy is fetched, checked and
-- written; and it opens for looking at without any of its scripts
-- running. Get a Copy asks first, in a modal dialog, which is snapshot
-- and closed by a message sent before it opens.
--
-- The signature is checked by SodiumXT, which a packaged IDE has built
-- in. In a source tree without it the window must refuse every list,
-- and the step checks that it does.
local sCommunityNotes
global gTourCommunityRan

on tour_community_stacks
   local tFolder, tSite, tCopies, tHave, tPublic, tSecret, tKey, tError, tWin, tIndex, tStack, tZip, tNotes, tEntries, tSlug, tTitle
   local tLine, tSig, tEntry, tMain, tResult, tTool, tOut, tToolset, tInstalled, tWait
   local tFirstEntry, tLong, tLongSig, tMore, tCount
   put "revCommunityStacks" into tWin
   put empty into sCommunityNotes
   put empty into gTourCommunityRan
   put the tool into tTool
   put specialFolderPath("temporary") & "/oxt_tour_community_" & the milliseconds into tFolder
   put tFolder & "/site" into tSite
   put tFolder & "/copies" into tCopies
   create folder tFolder
   create folder tSite
   create folder (tSite & "/s")
   if there is no folder (tSite & "/s") then throw "no folder" && tSite
   try
      -- Is SodiumXT here? A packaged IDE has it; it must then be loaded
      put false into tHave
      try
         sxSignKeypair tPublic, tSecret
         put the number of bytes of tPublic is 32 into tHave
      catch tWait
         put false into tHave
      end try
      put revIDESpecialFolderPath("Toolset") into tToolset
      set the itemDelimiter to slash
      put there is a folder (item 1 to -2 of tToolset & "/Extensions/org.openxtalk.library.sodium") into tInstalled
      set the itemDelimiter to comma
      tourRecord "INFO community-stacks: SodiumXT loaded" && tHave & ", installed" && tInstalled
      if tInstalled and not tHave then
         throw "SodiumXT is installed in this IDE and is not loaded: the gallery's list could never be checked"
      end if
      if tHave then
         put base64Encode(tPublic) into tKey
      else
         -- (any key: nothing can be checked with it here)
         put base64Encode("0123456789abcdef0123456789abcdef") into tKey
      end if

      -- The tour's gallery: three stacks, one file each
      put empty into tEntries
      repeat for each line tLine in "tour-beat-box|Tour Beat Box|A drum machine with sixteen steps. Click the squares to lay down a beat.|" & \
            quote & "internet" & quote & return & \
            "tour-weather|Tour Weather|Today and the week ahead for any place. Type a town and press Return.|" & \
            quote & "internet" & quote & "," & quote & "files" & quote & return & \
            "tour-zen-garden|Tour Zen Garden|Rake the sand, place the stones, and breathe. It reaches for nothing.|"
         set the itemDelimiter to "|"
         put item 1 of tLine into tSlug
         put item 2 of tLine into tTitle
         create folder (tSite & "/s/" & tSlug)
         create folder (tSite & "/s/" & tSlug & "/1.0")
         -- (a stack whose opening scripts would say that they ran)
         lock messages
         create invisible stack ("OXT Tour Community" && tSlug)
         put it into tStack
         set the script of tStack to "global gTourCommunityRan" & return & \
               "on preOpenStack" & return & "put true into gTourCommunityRan" & return & "end preOpenStack" & return & \
               "on openStack" & return & "put true into gTourCommunityRan" & return & "end openStack" & return & \
               "on openCard" & return & "put true into gTourCommunityRan" & return & "end openCard"
         save tStack as (tFolder & "/" & tTitle & ".oxtstack")
         delete tStack
         unlock messages
         put url ("binfile:" & tFolder & "/" & tTitle & ".oxtstack") into tStack
         delete file (tFolder & "/" & tTitle & ".oxtstack")
         put "A file nobody listed" into tNotes
         put tSite & "/s/" & tSlug & "/1.0/" & tSlug & "-1.0.zip" into tZip
         revZipOpenArchive tZip, "write"
         revZipAddItemWithData tZip, tTitle & ".oxtstack", "tStack"
         revZipAddItemWithData tZip, "stowaway.txt", "tNotes"
         revZipCloseArchive tZip
         put url ("binfile:" & tZip) into tZip
         if tZip is empty then throw "the tour's gallery could not be made"
         if tEntries is not empty then put "," after tEntries
         put "{" & tourCsPair("slug", tSlug) & "," & tourCsPair("version", "1.0") & "," & tourCsPair("title", tTitle) & "," & \
               tourCsPair("author", "A. Tourist") & "," & tourCsPair("description", item 3 of tLine) & "," & \
               tourCsPair("licence", "MIT") & "," & tourCsPair("main", tTitle & ".oxtstack") & "," & \
               tourCsPair("download", "s/" & tSlug & "/1.0/" & tSlug & "-1.0.zip") & "," & \
               tourCsPair("page", "s/" & tSlug & "/index.html") & "," & tourCsPair("play", "s/" & tSlug & "/play.html") & "," & \
               tourCsPair("source", "s/" & tSlug & "/1.0/source.html") & "," & \
               quote & "script_lines" & quote & ":10," & \
               tourCsPair("sha256", tourCsSha(tZip)) & "," & quote & "size" & quote & ":" & the number of bytes of tZip & "," & \
               quote & "tags" & quote & ":[" & quote & "tour" & quote & "]," & quote & "uses" & quote & ":[" & item 4 of tLine & "]," & \
               quote & "versions" & quote & ":[{" & tourCsPair("version", "1.0") & "," & \
               tourCsPair("download", "s/" & tSlug & "/1.0/" & tSlug & "-1.0.zip") & "," & tourCsPair("sha256", tourCsSha(tZip)) & "," & \
               quote & "size" & quote & ":" & the number of bytes of tZip & "," & quote & "files" & quote & ":[{" & \
               tourCsPair("path", tTitle & ".oxtstack") & "," & tourCsPair("sha256", tourCsSha(tStack)) & "," & \
               quote & "size" & quote & ":" & the number of bytes of tStack & "}]}]}" after tEntries
         if tFirstEntry is empty then put tEntries into tFirstEntry
         set the itemDelimiter to comma
      end repeat
      put textEncode("{" & quote & "format" & quote & ":1," & tourCsPair("name", "Tour Gallery") & "," & \
            quote & "stacks" & quote & ":[" & tEntries & "]}" & return, "utf-8") into tIndex
      put tIndex into url ("binfile:" & tSite & "/index.json")

      -- With no signature: the window says that the list is not signed
      revIDEActionCommunityStacks tSite, tKey
      if the result is not empty then throw the result
      tourCsWait tWin
      dispatch function "revCommunityStacksState" to stack tWin
      if the result is not "problem" then throw "a list with no signature was shown: state" && the result
      if the htmlText of field "page" of stack tWin contains "Tour Beat Box" or field "idx" of stack tWin is not empty then
         throw "a list with no signature was shown"
      end if
      if not the visible of group "again" of stack tWin or the visible of group "copy" of stack tWin then
         throw "with no list, the buttons are not Try Again alone"
      end if
      tourRecord "INFO community-stacks: unsigned:" && tourJoin(the text of field "page" of stack tWin)
      -- The window's name and the words under it are whole. On a Linux
      -- system whose only font is DejaVu Sans, the build server's, "Made
      -- and shared by people like you" needed more than the label's 190
      -- pixels at size 11, went on to a second line and lost "you" to the
      -- label's bottom (the IDE screenshots of main at c77e5264, light
      -- and dark, x86_64 and arm64; Windows and macOS drew it whole)
      tourCsWhole tWin, "sideTitle"
      tourCsWhole tWin, "sideSub"
      tourShotStack tWin, "24c5-community-stacks-unsigned"

      if tHave then
         -- Signed: Try Again shows the list
         put base64Encode(sxSignDetached(tIndex, tSecret)) into tSig
         replace return with empty in tSig
         put tSig & return into url ("binfile:" & tSite & "/index.sig")
         send "lkAction again" to stack tWin
         tourCsWait tWin
         dispatch function "revCommunityStacksState" to stack tWin
         if the result is not "list" then
            throw "the signed list was not shown:" && tourJoin(the text of field "page" of stack tWin)
         end if
         if the number of lines of field "idx" of stack tWin is not 3 or line 1 of field "idx" of stack tWin is not "Tour Beat Box" then
            throw "the index is" && tourJoin(field "idx" of stack tWin)
         end if
         if field "hdrTitle" of stack tWin is not "Tour Beat Box" or field "navCount" of stack tWin is not "3 stacks" then
            throw "the window shows" && field "hdrTitle" of stack tWin & "," && field "navCount" of stack tWin
         end if
         if not the visible of group "play" of stack tWin or not the visible of group "copy" of stack tWin \
               or the visible of group "again" of stack tWin then
            throw "with a stack in front, the buttons are not Play in Browser, Read Its Scripts and Get a Copy"
         end if
         tourWait 400
         -- The name of the stack in front is in the middle of its line,
         -- and so of the hilite: the engine sets a line's text at the
         -- bottom of the line, and 14 point names in 30 point lines were
         -- 6 points low (bwmilby on the forum, with 0.2.8-dp.2's first
         -- builds, on macOS and Linux)
         get tourSelectedLineMiddle(tWin, "Community Stacks")
         if it is not empty then throw it
         tourShotStack tWin, "24c6-community-stacks"

         -- The search finds a stack by what it does
         put "town" into field "search" of stack tWin
         dispatch "textChanged" to field "search" of stack tWin
         if field "navCount" of stack tWin is not "1 stack found" or field "hdrTitle" of stack tWin is not "Tour Weather" then
            throw "the search for town shows" && field "hdrTitle" of stack tWin & "," && field "navCount" of stack tWin
         end if
         tourWait 300
         tourShotStack tWin, "24c7-community-stacks-search"

         -- Get a Copy asks first; closed, it fetches nothing
         dispatch function "revCommunityStacksShown" to stack tWin
         put the result into tEntry
         if tEntry["slug"] is not "tour-weather" then throw "the stack in front is" && tEntry["slug"]
         send "tourShotCommunityAsk" to me in 1500 milliseconds
         revIDECommunityStacksGetCopy tEntry, tSite, tCopies
         put the result into tResult
         if sCommunityNotes is not empty then throw sCommunityNotes
         if tResult is not empty or there is a folder tCopies then
            throw "Get a Copy, not agreed to, made a copy:" && tResult
         end if

         -- Agreed to: the copy is fetched, checked and written, only the
         -- listed file of it; the dialog that says so is snapshot, and
         -- Open It to Look opens it without any of it running
         send "tourCommunityAgree" to me in 1500 milliseconds
         revIDECommunityStacksGetCopy tEntry, tSite, tCopies
         put the result into tMain
         if sCommunityNotes is not empty then throw sCommunityNotes
         if tMain is not (tCopies & "/tour-weather-1.0/Tour Weather.oxtstack") or there is no file tMain then
            throw "the copy is" && tMain
         end if
         if there is a file (tCopies & "/tour-weather-1.0/stowaway.txt") then
            throw "a file the list does not name was written"
         end if
         tourWait 300
         if there is no stack "OXT Tour Community tour-weather" or the mode of stack "OXT Tour Community tour-weather" is 0 then
            throw "the copy did not open"
         end if
         if the effective filename of stack "OXT Tour Community tour-weather" is not tMain then
            throw "the stack that opened is not the copy"
         end if
         if gTourCommunityRan is not empty then throw "the copy's opening scripts ran"
         if the tool is not "pointer tool" then throw "the copy opened with the" && the tool
         tourRecord "INFO community-stacks: copy" && tMain & ", opened, nothing ran"
         lock messages
         close stack "OXT Tour Community tour-weather"
         delete stack "OXT Tour Community tour-weather"
         unlock messages

         -- A download that was changed on the site is thrown away
         put "x" after url ("binfile:" & tSite & "/s/tour-beat-box/1.0/tour-beat-box-1.0.zip")
         dispatch function "revCommunityStacksParse" to stack tWin with tIndex
         put the result into tOut
         dispatch "revCommunityStacksGet" to stack tWin with tOut["stacks"][1], tCopies, tSite
         if not (the result begins with "error:") or there is a folder (tCopies & "/tour-beat-box-1.0") then
            throw "a download that was changed was kept:" && the result
         end if

         -- A gallery with more stacks than the index shows at once: the
         -- last one's name comes wholly into view, at the end of the
         -- scroll and as the stack in front. The engine stops a field's
         -- scroll 12 points short of its text and margins; with margins
         -- of 2 the last line's lower 6 points stayed below the field
         -- (bwmilby on the forum, with 0.2.8-dp.2's first builds)
         put empty into field "search" of stack tWin
         dispatch "textChanged" to field "search" of stack tWin
         put tEntries into tLong
         repeat with tCount = 1 to 21
            put tFirstEntry into tMore
            replace "tour-beat-box" with "tour-more-" & tCount in tMore
            replace "Tour Beat Box" with "Tour More" && tCount in tMore
            put "," & tMore after tLong
         end repeat
         put textEncode("{" & quote & "format" & quote & ":1," & tourCsPair("name", "Tour Gallery") & "," & \
               quote & "stacks" & quote & ":[" & tLong & "]}" & return, "utf-8") into tLong
         put tLong into url ("binfile:" & tSite & "/index.json")
         put base64Encode(sxSignDetached(tLong, tSecret)) into tLongSig
         replace return with empty in tLongSig
         put tLongSig & return into url ("binfile:" & tSite & "/index.sig")
         send "lkAction again" to stack tWin
         tourCsWait tWin
         dispatch function "revCommunityStacksState" to stack tWin
         if the result is not "list" or the number of lines of field "idx" of stack tWin is not 24 then
            throw "the list of 24 stacks was not shown:" && the number of lines of field "idx" of stack tWin && "lines," && \
                  tourJoin(the text of field "page" of stack tWin)
         end if
         if the formattedHeight of field "idx" of stack tWin <= the height of field "idx" of stack tWin then
            throw "24 stacks fit the index (" & the formattedHeight of field "idx" of stack tWin && "of" && \
                  the height of field "idx" of stack tWin & "): the tour's list is too short to scroll"
         end if
         set the vScroll of field "idx" of stack tWin to 30000
         tourCsLastLine tWin, "at the end of the scroll"
         set the vScroll of field "idx" of stack tWin to 0
         -- (a click on the last line, as the index takes one)
         set the hilitedLine of field "idx" of stack tWin to 24
         dispatch "mouseUp" to field "idx" of stack tWin with 1
         tourWait 600
         if field "hdrTitle" of stack tWin is not "Tour More 21" then
            throw "the last stack of 24, clicked, is not in front:" && field "hdrTitle" of stack tWin
         end if
         tourCsLastLine tWin, "with the last stack in front"
         get tourSelectedLineMiddle(tWin, "Community Stacks")
         if it is not empty then throw it
         -- A page longer than the window (a long library's, the Easing
         -- library's): its last line comes wholly into view at the end of
         -- the scroll. The page had no bottom margin, and the end of the
         -- scroll left the lower 8 points of its last line below it
         -- (bwmilby on the forum, 0.2.8-dp.2 on Linux and macOS)
         tourCsPageEnd tWin
         tourShotStack tWin, "24c10-community-stacks-long"
         -- (the list of three and its signature again, for what follows)
         put tIndex into url ("binfile:" & tSite & "/index.json")
         put tSig & return into url ("binfile:" & tSite & "/index.sig")

         -- A list changed after it was signed is refused
         close stack tWin
         replace "A. Tourist" with "A. Stranger" in tIndex
         put tIndex into url ("binfile:" & tSite & "/index.json")
         revIDEActionCommunityStacks tSite, tKey
         tourCsWait tWin
         dispatch function "revCommunityStacksState" to stack tWin
         if the result is not "problem" or field "idx" of stack tWin is not empty then
            throw "a list changed after it was signed was shown"
         end if
         tourRecord "INFO community-stacks: changed list:" && tourJoin(the text of field "page" of stack tWin)
      else
         -- Without SodiumXT a signed list is refused too
         -- (64 bytes, as a signature is)
         put base64Encode("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef") into tSig
         replace return with empty in tSig
         put tSig & return into url ("binfile:" & tSite & "/index.sig")
         send "lkAction again" to stack tWin
         tourCsWait tWin
         dispatch function "revCommunityStacksState" to stack tWin
         if the result is not "problem" or field "idx" of stack tWin is not empty then
            throw "a list that could not be checked was shown"
         end if
         tourRecord "INFO community-stacks: no SodiumXT:" && tourJoin(the text of field "page" of stack tWin)
      end if
   catch tError
   end try
   repeat for each item tLine in "revCommunityStacks,revKitDialog"
      if there is a stack tLine and the mode of stack tLine is not 0 then
         close stack tLine
      end if
   end repeat
   repeat for each item tLine in "tour-beat-box,tour-weather,tour-zen-garden"
      if there is a stack ("OXT Tour Community" && tLine) then
         lock messages
         delete stack ("OXT Tour Community" && tLine)
         unlock messages
      end if
   end repeat
   tourCsRemove tFolder
   if tTool is not empty and the tool is not tTool then
      do "choose" && tTool
   end if
   if tError is not empty then throw tError
end tour_community_stacks

-- The same window with Libraries in front: a gallery of the tour's own,
-- in a folder, with one script library, Tour Tween. Its list is shown
-- only once it is signed; its page says what the library gives a stack
-- and what installing means; Install asks first, and closed it installs
-- nothing; agreed to, the package is fetched, checked and given to the
-- Extension Manager, after which the library's function answers, and the
-- Extension Manager uninstalls it. A package that is not the one listed
-- is never installed.
on tour_community_libraries
   local tFolder, tSite, tPublic, tSecret, tKey, tHave, tWin, tScript, tManifest, tPackage, tList, tSig, tEntry
   local tResult, tError, tOut, tLine, tInstalled, tToolset, tWait, tPing
   put "revCommunityStacks" into tWin
   put "tour.tween" into tPing
   put empty into sCommunityNotes
   put specialFolderPath("temporary") & "/oxt_tour_libraries_" & the milliseconds into tFolder
   put tFolder & "/site" into tSite
   create folder tFolder
   create folder tSite
   create folder (tSite & "/l")
   create folder (tSite & "/l/tour-tween")
   create folder (tSite & "/l/tour-tween/1.0")
   if there is no folder (tSite & "/l/tour-tween/1.0") then throw "no folder" && tSite
   try
      put false into tHave
      try
         sxSignKeypair tPublic, tSecret
         put the number of bytes of tPublic is 32 into tHave
      catch tWait
         put false into tHave
      end try
      put revIDESpecialFolderPath("Toolset") into tToolset
      set the itemDelimiter to slash
      put there is a folder (item 1 to -2 of tToolset & "/Extensions/org.openxtalk.library.sodium") into tInstalled
      set the itemDelimiter to comma
      if tInstalled and not tHave then
         throw "SodiumXT is installed in this IDE and is not loaded: the gallery's list could never be checked"
      end if
      if tHave then
         put base64Encode(tPublic) into tKey
      else
         put base64Encode("0123456789abcdef0123456789abcdef") into tKey
      end if
      if revIDEExtensionProperty(tPing, "status") is not empty then
         revIDEExtensionUninstall tPing
      end if

      -- The tour's library, packaged as the gallery packages one: its
      -- manifest first, then the script with the pair of handlers that
      -- put it in use when the IDE loads it
      put "script " & quote & tPing & quote & return & \
            "function tourTweenPing" & return & "   return " & quote & "pong" & quote & return & "end tourTweenPing" & return & \
            "on extensionInitialize" & return & "   if the target is not me then pass extensionInitialize" & return & \
            "   insert the script of me into back" & return & "end extensionInitialize" & return & \
            "on extensionFinalize" & return & "   if the target is not me then pass extensionFinalize" & return & \
            "   remove the script of me from back" & return & "end extensionFinalize" & return into tScript
      put textEncode(tScript, "utf-8") into tScript
      put textEncode("<package version=" & quote & "0.0" & quote & ">" & return & "  <name>" & tPing & "</name>" & return & \
            "  <title>Tour Tween</title>" & return & "  <author>A. Tourist</author>" & return & "  <version>1.0</version>" & return & \
            "  <type>library</type>" & return & "  <license>community</license>" & return & "</package>" & return, "utf-8") into tManifest
      put tSite & "/l/tour-tween/1.0/tour-tween-1.0.lce" into tPackage
      revZipOpenArchive tPackage, "write"
      revZipAddItemWithData tPackage, "manifest.xml", "tManifest"
      revZipAddItemWithData tPackage, "tour-tween.livecodescript", "tScript"
      revZipCloseArchive tPackage
      put url ("binfile:" & tPackage) into tPackage
      if tPackage is empty then throw "the tour's library could not be packaged"
      put "{" & tourCsPair("slug", "tour-tween") & "," & tourCsPair("version", "1.0") & "," & tourCsPair("title", "Tour Tween") & "," & \
            tourCsPair("author", "A. Tourist") & "," & \
            tourCsPair("description", "Smooth steps between two numbers. Give it a start, an end and a moment, and it answers.") & "," & \
            tourCsPair("licence", "MIT") & "," & tourCsPair("name", tPing) & "," & tourCsPair("main", "tour-tween.livecodescript") & "," & \
            quote & "handlers" & quote & ":[{" & tourCsPair("kind", "function") & "," & tourCsPair("name", "tourTweenPing") & "," & \
            tourCsPair("text", "function tourTweenPing") & "}]," & quote & "messages" & quote & ":[]," & \
            quote & "notes" & quote & ":[]," & tourCsPair("demo", "tour-beat-box") & "," & \
            tourCsPair("download", "l/tour-tween/1.0/tour-tween-1.0.lce") & "," & tourCsPair("page", "l/tour-tween/index.html") & "," & \
            tourCsPair("source", "l/tour-tween/1.0/source.html") & "," & quote & "script_lines" & quote & ":12," & \
            tourCsPair("sha256", tourCsSha(tPackage)) & "," & quote & "size" & quote & ":" & the number of bytes of tPackage & "," & \
            quote & "tags" & quote & ":[" & quote & "tour" & quote & "]," & quote & "uses" & quote & ":[]," & \
            quote & "versions" & quote & ":[{" & tourCsPair("version", "1.0") & "," & tourCsPair("name", tPing) & "," & \
            tourCsPair("download", "l/tour-tween/1.0/tour-tween-1.0.lce") & "," & tourCsPair("sha256", tourCsSha(tPackage)) & "," & \
            quote & "size" & quote & ":" & the number of bytes of tPackage & "," & quote & "files" & quote & ":[{" & \
            tourCsPair("path", "manifest.xml") & "," & tourCsPair("sha256", tourCsSha(tManifest)) & "," & \
            quote & "size" & quote & ":" & the number of bytes of tManifest & "},{" & \
            tourCsPair("path", "tour-tween.livecodescript") & "," & tourCsPair("sha256", tourCsSha(tScript)) & "," & \
            quote & "size" & quote & ":" & the number of bytes of tScript & "}]}]}" into tEntry
      put textEncode("{" & quote & "format" & quote & ":1," & tourCsPair("name", "Tour Libraries") & "," & \
            quote & "libraries" & quote & ":[" & tEntry & "]}" & return, "utf-8") into tList
      put tList into url ("binfile:" & tSite & "/libraries.json")
      put tPackage into url ("binfile:" & tSite & "/l/tour-tween/1.0/tour-tween-1.0.lce")

      -- With no signature: not shown
      revIDEActionCommunityStacks tSite, tKey, "libraries"
      if the result is not empty then throw the result
      tourCsWait tWin
      dispatch function "revCommunityStacksMode" to stack tWin
      if the result is not "libraries" then throw "the window did not open on its libraries:" && the result
      dispatch function "revCommunityStacksState" to stack tWin
      if the result is not "problem" or field "idx" of stack tWin is not empty then
         throw "a list of libraries with no signature was shown"
      end if
      if the visible of group "install" of stack tWin or not the visible of group "again" of stack tWin then
         throw "with no list of libraries, the buttons are not Try Again alone"
      end if
      tourRecord "INFO community-libraries: unsigned:" && tourJoin(the text of field "page" of stack tWin)
      tourCsWhole tWin, "modeStacks_label"
      tourCsWhole tWin, "modeLibraries_label"

      if tHave then
         put base64Encode(sxSignDetached(tList, tSecret)) into tSig
         replace return with empty in tSig
         put tSig & return into url ("binfile:" & tSite & "/libraries.sig")
         send "lkAction again" to stack tWin
         tourCsWait tWin
         dispatch function "revCommunityStacksState" to stack tWin
         if the result is not "list" then
            throw "the signed list of libraries was not shown:" && tourJoin(the text of field "page" of stack tWin)
         end if
         if field "idx" of stack tWin is not "Tour Tween" or field "navCount" of stack tWin is not "1 library" \
               or field "hdrTitle" of stack tWin is not "Tour Tween" then
            throw "the window shows" && tourJoin(field "idx" of stack tWin) & "," && field "navCount" of stack tWin
         end if
         if not the visible of group "install" of stack tWin or not the visible of group "demo" of stack tWin \
               or not the visible of group "script" of stack tWin or the visible of group "copy" of stack tWin \
               or the visible of group "play" of stack tWin then
            throw "with a library in front, the buttons are not Try the Demo, Read Its Script and Install"
         end if
         if not (the text of field "page" of stack tWin contains "function tourTweenPing") \
               or not (the text of field "page" of stack tWin contains "no box around it") then
            throw "the library's page does not say what it gives and what installing means:" && tourJoin(the text of field "page" of stack tWin)
         end if
         tourWait 400
         get tourSelectedLineMiddle(tWin, "Community Stacks")
         if it is not empty then throw it
         tourShotStack tWin, "24c11-community-libraries"

         -- Install asks first; closed, it installs nothing
         dispatch function "revCommunityStacksShown" to stack tWin
         put the result into tEntry
         if tEntry["name"] is not tPing then throw "the library in front is" && tEntry["name"]
         send "tourShotLibraryAsk" to me in 1500 milliseconds
         revIDECommunityLibraryInstall tEntry, tSite, tFolder & "/fetched"
         put the result into tResult
         if sCommunityNotes is not empty then throw sCommunityNotes
         if tResult is not empty or revIDEExtensionProperty(tPing, "status") is not empty then
            throw "Install, not agreed to, installed:" && tResult
         end if

         -- Agreed to: installed, and its function answers
         send "tourLibraryAgree" to me in 1500 milliseconds
         revIDECommunityLibraryInstall tEntry, tSite, tFolder & "/fetched"
         put the result into tResult
         if sCommunityNotes is not empty then throw sCommunityNotes
         if tResult is not "installed" or revIDEExtensionProperty(tPing, "status") is not "installed" then
            throw "the library was not installed:" && tResult && revIDEExtensionProperty(tPing, "status")
         end if
         if there is a file (tFolder & "/fetched/tour-tween-1.0.lce") then
            throw "the package was left behind once it was installed"
         end if
         put value("tourTweenPing()") into tOut
         if tOut is not "pong" then throw "the installed library's function answers" && tOut
         tourRecord "INFO community-libraries: installed, tourTweenPing() is" && tOut

         -- Back to the stacks and to the libraries again: each list is kept
         send "lkAction mode-stacks" to stack tWin
         tourCsWait tWin
         dispatch function "revCommunityStacksMode" to stack tWin
         if the result is not "stacks" then throw "the switch did not show the stacks"
         send "lkAction mode-libraries" to stack tWin
         tourWait 300
         if field "idx" of stack tWin is not "Tour Tween" then throw "the libraries were not kept:" && tourJoin(field "idx" of stack tWin)
         -- (and the library's page now says that it is installed)
         if not (the text of field "page" of stack tWin contains "Installed.") then
            throw "the page of an installed library does not say so:" && tourJoin(the text of field "page" of stack tWin)
         end if

         revIDEExtensionUninstall tPing
         if revIDEExtensionProperty(tPing, "status") is not empty then throw "the Extension Manager did not uninstall the library"

         -- A package changed on the site is never installed
         put "x" after url ("binfile:" & tSite & "/l/tour-tween/1.0/tour-tween-1.0.lce")
         dispatch "revCommunityLibrariesGet" to stack tWin with tEntry, tFolder & "/fetched", tSite
         if not (the result begins with "error:") or there is a file (tFolder & "/fetched/tour-tween-1.0.lce") then
            throw "a package that was changed was kept:" && the result
         end if
         if revIDEExtensionProperty(tPing, "status") is not empty then throw "a changed package was installed"
      end if
   catch tError
   end try
   if sCommunityNotes is not empty and tError is empty then put sCommunityNotes into tError
   repeat for each item tLine in "revCommunityStacks,revKitDialog"
      if there is a stack tLine and the mode of stack tLine is not 0 then
         close stack tLine
      end if
   end repeat
   try
      if revIDEExtensionProperty(tPing, "status") is not empty then
         revIDEExtensionUninstall tPing
      end if
   catch tWait
   end try
   tourCsRemove tFolder
   if tError is not empty then throw tError
end tour_community_libraries

-- OXT-Beyond Experimental: Tools > Components... (palettes/components,
-- the library oxtComponents), which adds the runtimes and extensions a
-- Core download leaves out, on a release of the tour's own: a folder with
-- a list of components for this IDE's version and one runtime pack, made
-- here. The window lists every runtime with what this install has of it,
-- reads the list, and installs the pack from its file, checked against
-- the list, where the standalone builders look (the runtime packs of the
-- user's Runtime folder); the step then removes it. In a full install
-- every extension is part of the program, which the Extensions page says.
on tour_components
   local tFolder, tVersion, tPack, tPackText, tEngine, tData, tHex, tIndex, tWin, tState, tTries, tListed, tError
   local tRoot, tShown, tWait, tSelected, tId, tTitle, tRel, tLine, tLacks
   put "revComponents" into tWin
   if there is not a stack "oxtComponents" then throw "the IDE did not load the library oxtComponents"
   put oxtComponentsVersion() into tVersion
   if tVersion is empty then throw "the library read no version of this IDE"
   -- a runtime this install does not have, so that Select All has a box
   -- to tick: Linux (ARM 64-bit) wherever that is not the program's own,
   -- and otherwise the next of them. The linux-arm64 package has all
   -- seven, so there the step installs Linux (ARM 64-bit) from its file
   -- as before and checks that Select All ticks none
   put false into tLacks
   repeat for each item tLine in "linux-arm64,linux-x86-32,windows-x86-32,windows-x86-64,linux-x86-64"
      if oxtComponentsRuntimeState(tLine) is "missing" then
         put tLine into tId
         put true into tLacks
         exit repeat
      end if
   end repeat
   if not tLacks then put "linux-arm64" into tId
   set the itemDelimiter to tab
   repeat for each line tLine in oxtComponentsRuntimes()
      if item 1 of tLine is tId then
         put item 2 of tLine into tTitle
         put item 3 of tLine into tRel
      end if
   end repeat
   set the itemDelimiter to comma
   if tRel is empty then throw "the library has no folder for the runtime" && tId
   if tLacks then
      tourRecord "INFO components: the tour installs" && tId && "(" & tTitle & ")"
   else
      tourRecord "INFO components: every runtime is part of this install; the tour installs" && tId && "(" & tTitle & ") from its file"
   end if
   put specialFolderPath("temporary") & "/oxt_tour_components_" & the milliseconds into tFolder
   create folder tFolder
   if there is no folder tFolder then throw "no folder" && tFolder
   try
      -- the release: one runtime pack and the list of it
      put tFolder & "/" & oxtComponentsPackName(tVersion, "runtime", tId) into tPack
      put "format" & tab & "1" & lf & "version" & tab & tVersion & lf & "kind" & tab & "runtime" & lf & \
            "id" & tab & tId & lf & "folder" & tab & tRel & lf & \
            "mode" & tab & "755" & tab & tRel & "/Standalone" & lf into tPackText
      put textEncode(tPackText, "utf-8") into tPackText
      put "tour-engine" into tEngine
      revZipOpenArchive tPack, "write"
      revZipAddItemWithData tPack, "PACK.txt", "tPackText"
      revZipAddItemWithData tPack, tRel & "/Standalone", "tEngine"
      revZipCloseArchive tPack
      put url ("binfile:" & tPack) into tData
      if tData is empty then throw "the tour's pack was not written"
      get binaryDecode("H*", messageDigest(tData, "sha-256"), tHex)
      put "format" & tab & "1" & lf & "version" & tab & tVersion & lf & \
            "runtime" & tab & tId & tab & tTitle & tab & oxtComponentsPackName(tVersion, "runtime", tId) & \
            tab & the number of bytes of tData & tab & toLower(tHex) & tab & tRel & tab & lf into tIndex
      put textEncode(tIndex, "utf-8") into url ("binfile:" & tFolder & "/" & oxtComponentsIndexName(tVersion))
      oxtComponentsSetSite tFolder
      if the result is not empty then throw "the library took no release folder:" && the result

      -- Tools > Components..., as the menu opens it
      if there is a stack tWin and the mode of stack tWin is not 0 then close stack tWin
      oxtComponentsShow "runtimes", tId
      if there is not a stack tWin or the mode of stack tWin is 0 then throw "Tools > Components... opened no window"
      repeat with tTries = 1 to 50
         dispatch function "revComponentsState" to stack tWin
         put the result into tState
         if tState is not "loading" then exit repeat
         tourWait 200
      end repeat
      if tState is not "ready" then throw "the window did not read the tour's list of components: it is" && tState && "(" & tourJoin(the text of field "page" of stack tWin) & ")"
      dispatch function "revComponentsListed" to stack tWin
      put the result into tListed
      tourRecord "INFO components: runtimes" && tourJoin(tListed)
      if the number of lines of tListed is not 7 then throw "the window lists" && the number of lines of tListed && "runtimes, not 7"
      if field "hdrTitle" of stack tWin is not tTitle then throw "the window is not on the runtime asked for: it shows" && field "hdrTitle" of stack tWin
      if the text of field "page" of stack tWin is empty then throw "the runtime's page is empty"
      tourRecord "INFO components: page" && tourJoin(the text of field "page" of stack tWin)
      tourShotStack tWin, "24c13-components"

      -- Install from File..., checked against the list
      dispatch "revComponentsInstallFromFile" to stack tWin with tPack, true
      if the result is not empty then throw "the runtime was not installed from its file:" && the result
      put oxtComponentsUserRoot() into tRoot
      if url ("binfile:" & tRoot & "/" & tRel & "/Standalone") is not "tour-engine" then throw "the runtime is not in" && tRoot & "/" & tRel
      put oxtComponentsRuntimeState(tId) into tState
      if tState is not among the items of "added,program" then throw "the runtime installed is" && tState
      tourRecord "INFO components: installed into" && tRoot & ", now" && tState
      tourShotStack tWin, "24c14-components-installed"
      oxtComponentsRemoveRuntime tId
      if the result is not empty then throw "the runtime installed was not removed:" && the result
      if there is a folder (tRoot & "/" & tRel) then throw "the runtime removed is still in" && tRoot & "/" & tRel

      -- Select All ticks every one the list has a box for (here the one
      -- this install does not have), and Install Selected installs them
      dispatch "revComponentsRefresh" to stack tWin
      dispatch "lkAction" to stack tWin with "select-all"
      dispatch function "revComponentsSelected" to stack tWin
      put the result into tSelected
      if not tLacks then
         -- every runtime has come with this install: no box to tick, so
         -- Select All ticks none and Install Selected stays hidden
         if tSelected is not empty then throw "Select All ticked" && quote & tSelected & quote & " in an install that has every runtime"
         if the visible of group "installSel" of stack tWin then throw "Install Selected shows with nothing ticked"
         tourRecord "INFO components: every runtime is part of this install, and Select All ticked none"
      else
         if tSelected is not tId then throw "Select All ticked" && quote & tSelected & quote & ", not the runtime this install does not have"
         if not the visible of group "installSel" of stack tWin then throw "nothing ticked shows Install Selected"
         tourRecord "INFO components: ticked" && tSelected & ";" && field "footInfo" of stack tWin
         tourShotStack tWin, "24c16-components-selected"
         dispatch "revComponentsInstallSelected" to stack tWin
         if the result is not empty then throw "Install Selected did not install:" && the result
         if oxtComponentsRuntimeState(tId) is not "added" then throw "Install Selected left the runtime" && oxtComponentsRuntimeState(tId)
         dispatch function "revComponentsSelected" to stack tWin
         if the result is not empty then throw "the runtime installed is still ticked"
         tourRecord "INFO components: Install Selected;" && field "footInfo" of stack tWin
         tourShotStack tWin, "24c17-components-installed-selected"
         oxtComponentsRemoveRuntime tId
         if the result is not empty then throw "the runtime installed was not removed:" && the result

         -- Install All, as a stack that uses what this install does not have
         -- asks for it: its own small window, which says what it installed
         oxtComponentsInstallForStack tId, "Tour Stack"
         if the result is not empty then throw "Install All did not install:" && the result
         if oxtComponentsRuntimeState(tId) is not "added" then throw "Install All left the runtime" && oxtComponentsRuntimeState(tId)
         if there is not a stack "revComponentsProgress" or the mode of stack "revComponentsProgress" is 0 then throw "Install All showed no window"
         dispatch function "revComponentsProgressState" to stack "revComponentsProgress"
         if the result is not "done" then throw "the window of Install All is" && the result & ", not done"
         dispatch function "revComponentsProgressText" to stack "revComponentsProgress"
         tourRecord "INFO components: Install All;" && tourJoin(the result)
         tourShotStack "revComponentsProgress", "24c18-components-install-all"
         close stack "revComponentsProgress"
         oxtComponentsRemoveRuntime tId
         if the result is not empty then throw "the runtime installed was not removed:" && the result
      end if

      -- the extensions
      dispatch "lkAction" to stack tWin with "mode-extensions"
      dispatch function "revComponentsMode" to stack tWin
      if the result is not "extensions" then throw "the window did not switch to the extensions"
      tourRecord "INFO components: extensions" && tourJoin(the text of field "page" of stack tWin)
      tourShotStack tWin, "24c15-components-extensions"

      -- The list stays where it was scrolled to when a box is ticked or
      -- the ticks are cleared, though the one in front is out of view
      -- (bwmilby on the forum, p27253: it jumped back to the one in
      -- front); a component newly in front is still brought into view.
      -- A package with the xTalk Suite's extensions lists none of them to
      -- add, so there the tour's release lists forty more (which nothing
      -- installs), read again as the window's Try Again reads it
      if the text of field "idx" of stack tWin is empty then
         repeat with tTries = 1 to 40
            put format("tour-ext-%02d", tTries) into tLine
            put "extension" & tab & tLine & tab & "Tour extension" && tTries & tab & \
                  oxtComponentsPackName(tVersion, "extension", tLine) & tab & "1" & tab & \
                  "0000000000000000000000000000000000000000000000000000000000000000" & tab & \
                  "org.openxtalk.tour." & tLine & tab & lf after tIndex
         end repeat
         put textEncode(tIndex, "utf-8") into url ("binfile:" & tFolder & "/" & oxtComponentsIndexName(tVersion))
         dispatch "lkAction" to stack tWin with "again"
         repeat with tTries = 1 to 50
            dispatch function "revComponentsState" to stack tWin
            put the result into tState
            if tState is not "loading" then exit repeat
            tourWait 200
         end repeat
         if tState is not "ready" then throw "the window did not read the tour's list again: it is" && tState && "(" & tourJoin(the text of field "page" of stack tWin) & ")"
         if the text of field "idx" of stack tWin is empty then throw "the tour's forty extensions are not in the list"
         tourRecord "INFO components: this install lists no extensions to add; the tour's release lists" && the number of lines of field "idx" of stack tWin
      end if
      dispatch "arrowKey" to stack tWin with "down"
      if field "hdrTitle" of stack tWin is "Components" then throw "the Down arrow put no extension in front"
      put the hilitedLine of field "idx" of stack tWin into tShown
      if tShown is not an integer then throw "the extension in front is not marked in the list"
      put the formattedHeight of field "idx" of stack tWin - the height of field "idx" of stack tWin into tWait
      if tWait < 60 then
         tourRecord "INFO components: the list of extensions does not scroll here (" & tWait & "), so the scroll is not checked"
      else
         set the vScroll of field "idx" of stack tWin to tWait
         put the vScroll of field "idx" of stack tWin into tWait
         dispatch "lkAction" to stack tWin with "select-none"
         if the vScroll of field "idx" of stack tWin is not tWait then throw "clearing the ticks scrolled the list from" && tWait && "to" && the vScroll of field "idx" of stack tWin
         dispatch "revComponentsSelect" to stack tWin with "no-such-component", true
         if the vScroll of field "idx" of stack tWin is not tWait then throw "a tick scrolled the list from" && tWait && "to" && the vScroll of field "idx" of stack tWin
         if the hilitedLine of field "idx" of stack tWin is not tShown then throw "the one in front (" & tShown & ") is no longer marked in the list:" && the hilitedLine of field "idx" of stack tWin
         dispatch "arrowKey" to stack tWin with "down"
         if the vScroll of field "idx" of stack tWin >= tWait then throw "the extension newly in front was not brought into view: the list stayed at" && the vScroll of field "idx" of stack tWin
         tourRecord "INFO components: a tick leaves the list at" && tWait & "; the next one in front scrolls it to" && the vScroll of field "idx" of stack tWin
      end if
   catch tError
   end try
   try
      oxtComponentsSetSite empty
      if there is a stack tWin and the mode of stack tWin is not 0 then close stack tWin
      if there is a stack "revComponentsProgress" and the mode of stack "revComponentsProgress" is not 0 then close stack "revComponentsProgress"
      if tRoot is not empty and there is a folder (tRoot & "/" & tRel) then oxtComponentsRemoveRuntime tId
   catch tWait
   end try
   tourCsRemove tFolder
   if tError is not empty then throw tError
end tour_components

-- Install has asked: the dialog that says what installing a library
-- means, closed without agreeing
on tourShotLibraryAsk
   local tError
   try
      if there is not a stack "revKitDialog" or the mode of stack "revKitDialog" is 0 then
         throw "Install did not ask first"
      end if
      tourShotStack "revKitDialog", "24c12-community-libraries-ask"
   catch tError
      put tourJoin(tError) into sCommunityNotes
   end try
   if there is a stack "revKitDialog" and the mode of stack "revKitDialog" is not 0 then
      close stack "revKitDialog"
   end if
end tourShotLibraryAsk

-- Install has asked again: this time Install is pressed, and the dialog
-- that says it is installed is snapshot and closed
on tourLibraryAgree
   local tError
   try
      if there is not a stack "revKitDialog" or the mode of stack "revKitDialog" is 0 then
         throw "Install did not ask first"
      end if
      send "tourShotLibraryInstalled" to me in 2500 milliseconds
      send "lkAction b:2" to stack "revKitDialog"
   catch tError
      put tourJoin(tError) into sCommunityNotes
      if there is a stack "revKitDialog" and the mode of stack "revKitDialog" is not 0 then
         close stack "revKitDialog"
      end if
   end try
end tourLibraryAgree

on tourShotLibraryInstalled
   local tError
   try
      if there is not a stack "revKitDialog" or the mode of stack "revKitDialog" is 0 then
         throw "nothing said that the library was installed"
      end if
      tourShotStack "revKitDialog", "24c13-community-libraries-installed"
      send "lkAction b:1" to stack "revKitDialog"
   catch tError
      put tourJoin(tError) into sCommunityNotes
      if there is a stack "revKitDialog" and the mode of stack "revKitDialog" is not 0 then
         close stack "revKitDialog"
      end if
   end try
end tourShotLibraryInstalled

-- "name":"value" for the tour's list (its values need no escaping)
private function tourCsPair pName, pValue
   return quote & pName & quote & ":" & quote & pValue & quote
end tourCsPair

private function tourCsSha pData
   local tHex
   get binaryDecode("H*", messageDigest(pData, "sha-256"), tHex)
   return toLower(tHex)
end tourCsSha

-- A label of the window's sidebar shows all its words: written on one
-- line they need no more than the label's width (a label that wraps puts
-- what does not fit on a line below, which the label's bottom cuts)
private command tourCsWhole pWin, pField
   local tWrap, tNeed, tHas
   if there is not a field pField of stack pWin then throw "the Community Stacks window has no label" && pField
   lock screen
   put the dontWrap of field pField of stack pWin into tWrap
   set the dontWrap of field pField of stack pWin to true
   put the formattedWidth of field pField of stack pWin into tNeed
   set the dontWrap of field pField of stack pWin to tWrap
   unlock screen
   put the width of field pField of stack pWin into tHas
   tourRecord "INFO community-stacks:" && pField && "needs" && tNeed && "of" && tHas && "pixels at size" && the textSize of field pField of stack pWin
   if tNeed > tHas then
      throw "the window's label" && pField && "(" & quote & the text of field pField of stack pWin & quote & ") needs" && tNeed && \
            "pixels on one line and has" && tHas & ": its last words are cut"
   end if
end tourCsWhole

-- The last line of the window's index is wholly in view: none of it above
-- the field's top or below its bottom
private command tourCsLastLine pWin, pWhen
   local tRect, tTop, tBottom
   put the formattedRect of line -1 of field "idx" of stack pWin into tRect
   put the top of field "idx" of stack pWin into tTop
   put the bottom of field "idx" of stack pWin into tBottom
   tourRecord "INFO community-stacks: the last line of" && the number of lines of field "idx" of stack pWin && pWhen & ":" && \
         item 2 of tRect && "to" && item 4 of tRect && "in the index's" && tTop && "to" && tBottom & ", scroll" && \
         the vScroll of field "idx" of stack pWin
   if item 2 of tRect < tTop or item 4 of tRect > tBottom then
      throw "the last stack of the index is cut" && pWhen & ": its line is" && item 2 of tRect && "to" && item 4 of tRect && \
            "and the index shows" && tTop && "to" && tBottom && "(scroll" && the vScroll of field "idx" of stack pWin & ")"
   end if
end tourCsLastLine

-- The last line of pStack's index (a field "idx"), when the index is
-- longer than the field shows, is wholly in view at the end of the
-- scroll: none of it below the field's bottom. The field's scroll is put
-- back after. A list that fits is recorded, not measured.
command tourIdxLastLine pStack, pWhat, pWhen
   local tScroll, tRect, tTop, tBottom
   if there is not a field "idx" of stack pStack then
      throw pWhat && "has no index"
   end if
   if the formattedHeight of field "idx" of stack pStack <= the height of field "idx" of stack pStack then
      tourRecord "INFO" && pWhat & ": its index of" && the number of lines of field "idx" of stack pStack && \
            "lines fits, with no scroll"
      exit tourIdxLastLine
   end if
   put the vScroll of field "idx" of stack pStack into tScroll
   set the vScroll of field "idx" of stack pStack to 30000
   put the formattedRect of line -1 of field "idx" of stack pStack into tRect
   put the top of field "idx" of stack pStack into tTop
   put the bottom of field "idx" of stack pStack into tBottom
   tourRecord "INFO" && pWhat & ": the last line of" && the number of lines of field "idx" of stack pStack && pWhen & ":" && \
         item 2 of tRect && "to" && item 4 of tRect && "in the index's" && tTop && "to" && tBottom & ", scroll" && \
         the vScroll of field "idx" of stack pStack
   set the vScroll of field "idx" of stack pStack to tScroll
   -- (and a moment for the window to draw it, before what follows looks)
   tourWait 300
   if item 2 of tRect < tTop or item 4 of tRect > tBottom then
      throw "the last line of" && pWhat & "'s index is cut" && pWhen & ": its line is" && item 2 of tRect && "to" && \
            item 4 of tRect && "and the index shows" && tTop && "to" && tBottom
   end if
end tourIdxLastLine

-- The last line of the window's page, made longer than the page shows,
-- is wholly in view at the end of the scroll: none of it below the page's
-- bottom. The page's own text is put back after.
private command tourCsPageEnd pWin
   local tSaved, tHtml, tRect, tTop, tBottom, tCount
   put the htmlText of field "page" of stack pWin into tSaved
   put tSaved into tHtml
   repeat with tCount = 1 to 60
      put "<p>Line" && tCount && "of a long page, with gypsy letters that reach below the line</p>" after tHtml
   end repeat
   set the htmlText of field "page" of stack pWin to tHtml
   if the formattedHeight of field "page" of stack pWin <= the height of field "page" of stack pWin then
      throw "the tour's long page fits the page (" & the formattedHeight of field "page" of stack pWin && "of" && \
            the height of field "page" of stack pWin & "): it is too short to scroll"
   end if
   set the vScroll of field "page" of stack pWin to 30000
   put the formattedRect of line -1 of field "page" of stack pWin into tRect
   put the top of field "page" of stack pWin into tTop
   put the bottom of field "page" of stack pWin into tBottom
   tourRecord "INFO community-stacks: the last line of a long page at the end of the scroll:" && item 2 of tRect && "to" && \
         item 4 of tRect && "in the page's" && tTop && "to" && tBottom & ", scroll" && the vScroll of field "page" of stack pWin & \
         ", margins" && the topMargin of field "page" of stack pWin & "," && the bottomMargin of field "page" of stack pWin
   if item 4 of tRect > tBottom then
      throw "the last line of a long page is cut at the end of the scroll: its line is" && item 2 of tRect && "to" && \
            item 4 of tRect && "and the page shows" && tTop && "to" && tBottom && "(scroll" && \
            the vScroll of field "page" of stack pWin & ")"
   end if
   set the htmlText of field "page" of stack pWin to tSaved
   set the vScroll of field "page" of stack pWin to 0
end tourCsPageEnd

-- Waits for the window to have asked its site, at most ten seconds
private command tourCsWait pWin
   local tUntil
   put the milliseconds + 10000 into tUntil
   if there is not a stack pWin or the mode of stack pWin is 0 then throw "the Community Stacks window did not open"
   repeat
      tourWait 200
      dispatch function "revCommunityStacksState" to stack pWin
      if the result is not "loading" then exit repeat
      if the milliseconds > tUntil then throw "the Community Stacks window is still asking for its list"
   end repeat
   tourWait 200
end tourCsWait

private command tourCsRemove pFolder
   local tName
   if pFolder is empty or there is no folder pFolder then exit tourCsRemove
   repeat for each line tName in files(pFolder)
      delete file (pFolder & slash & tName)
   end repeat
   repeat for each line tName in folders(pFolder)
      if tName is not "." and tName is not ".." then
         tourCsRemove pFolder & slash & tName
      end if
   end repeat
   delete folder pFolder
end tourCsRemove

-- Get a Copy has asked: the dialog that says what a copy is, closed
-- without agreeing
on tourShotCommunityAsk
   local tError
   try
      if there is not a stack "revKitDialog" or the mode of stack "revKitDialog" is 0 then
         throw "Get a Copy did not ask first"
      end if
      tourShotStack "revKitDialog", "24c8-community-stacks-ask"
   catch tError
      put tourJoin(tError) into sCommunityNotes
   end try
   if there is a stack "revKitDialog" and the mode of stack "revKitDialog" is not 0 then
      close stack "revKitDialog"
   end if
end tourShotCommunityAsk

-- Get a Copy has asked again: this time Get a Copy is pressed, and the
-- dialog that follows, when the copy is there, is snapshot and answered
on tourCommunityAgree
   local tError
   try
      if there is not a stack "revKitDialog" or the mode of stack "revKitDialog" is 0 then
         throw "Get a Copy did not ask first"
      end if
      send "tourShotCommunityReady" to me in 2500 milliseconds
      send "lkAction b:2" to stack "revKitDialog"
   catch tError
      put tourJoin(tError) into sCommunityNotes
      if there is a stack "revKitDialog" and the mode of stack "revKitDialog" is not 0 then
         close stack "revKitDialog"
      end if
   end try
end tourCommunityAgree

-- The copy is there: the dialog that says where, and Open It to Look,
-- its last button; Open and Run is the one before it (openxtalk.org
-- p=26654), and it is the engine tests' (tests/lcs/communitystacks)
on tourShotCommunityReady
   local tError
   try
      if there is not a stack "revKitDialog" or the mode of stack "revKitDialog" is 0 then
         throw "nothing said that the copy was ready"
      end if
      if there is not a field "button3_label" of stack "revKitDialog" or field "button3_label" of stack "revKitDialog" is not "Open and Run" then
         throw "the dialog's third button is not Open and Run"
      end if
      if there is not a field "button4_label" of stack "revKitDialog" or field "button4_label" of stack "revKitDialog" is not "Open It to Look" then
         throw "the dialog's last button is not Open It to Look"
      end if
      tourShotStack "revKitDialog", "24c9-community-stacks-copy"
      send "lkAction b:4" to stack "revKitDialog"
   catch tError
      put tourJoin(tError) into sCommunityNotes
      if there is a stack "revKitDialog" and the mode of stack "revKitDialog" is not 0 then
         close stack "revKitDialog"
      end if
   end try
end tourShotCommunityReady

-- Learn (palettes/learn), as Help > Lessons opens it: the first page of
-- the lessons, whose banner has "New to coding? Try the Academy", which
-- must be there, whole, where the page shows it
on tour_learn
   local tButton, tLabel, tOwner, tView, tRect, tError, tWin
   dispatch "revMenubarHelpMenuPick" to stack "revMenuBar" with "Lessons"
   put tourWaitHosted(kLearn, 10000) into tWin
   if tWin is empty then throw "Learn did not open"
   try
      -- (its first page, wherever Learn was left this session)
      dispatch "leShowSection" to stack tWin with "lessons", 1
      tourWait 1500
      tourShotStack tWin, "24d-learn"
      if tWin is kHub then tourHomeMark tWin, "the How-to"
      get tourSelectedLineInk(tWin, "the How-to")
      if it is not empty then throw it
      get tourHeroSparklesClear(tWin, "the How-to")
      if it is not empty then throw it
      if there is not a group "p_heroB3" of this card of stack tWin then
         throw "Learn's first page of the lessons has no third button (New to coding? Try the Academy)"
      end if
      put the long id of group "p_heroB3" of this card of stack tWin into tButton
      put field "p_heroB3_label" of this card of stack tWin into tLabel
      tourRecord "INFO Learn's Academy button:" && quote & tLabel & quote && "rect" && the rect of tButton
      if tLabel is not "New to coding? Try the Academy" then
         throw "Learn's third button says" && quote & tLabel & quote & ", not New to coding? Try the Academy"
      end if
      if not the visible of tButton then throw "Learn's Academy button is hidden"
      -- whole: inside each group that holds it (each clips what it holds:
      -- the banner, the page, the part of the window the page shows) and
      -- inside the window
      put the rect of tButton into tRect
      put the long id of the owner of tButton into tOwner
      repeat while word 1 of tOwner is "group"
         put the rect of tOwner into tView
         if item 1 of tRect < item 1 of tView or item 2 of tRect < item 2 of tView \
               or item 3 of tRect > item 3 of tView or item 4 of tRect > item 4 of tView then
            throw "Learn's Academy button (" & tRect & ") is cut off by the group" && the short name of tOwner && "(" & tView & ")"
         end if
         put the long id of the owner of tOwner into tOwner
      end repeat
      if item 3 of tRect > the width of stack tWin or item 4 of tRect > the height of stack tWin then
         throw "Learn's Academy button (" & tRect & ") is cut off by the window (" & the width of stack tWin & "x" & the height of stack tWin & ")"
      end if
      tourRedrawCheck tWin, "lkAppearanceChanged", "24d-learn-redrawn"
      if tWin is kHub then tourHomeMark tWin, "the How-to, redrawn"
      if there is not a group "p_heroB3" of this card of stack tWin or not the visible of group "p_heroB3" of this card of stack tWin then
         throw "Learn drawn again does not show its first page of the lessons"
      end if
   catch tError
   end try
   if there is a stack tWin and the mode of stack tWin is not 0 then close stack tWin
   if tError is not empty then throw tError
end tour_learn

-- A remastered example, as Learn's Examples open it: Animate a Letter,
-- its front page and a program card. Its page follows the desktop, light
-- or dark (openxtalk.org p=25438: it stayed light in the dark); the stage
-- a program runs on stays light in both
on tour_example
   local tPath, tStack, tWant, tSeen, tError
   set the itemDelimiter to slash
   put item 1 to -2 of revEnvironmentToolsetPath() & "/Resources/Examples/Remastered/Animate a Letter.oxtstack" into tPath
   set the itemDelimiter to comma
   if there is no file tPath then throw "no remastered example at" && tPath
   choose browse tool
   go stack tPath
   put the short name of stack tPath into tStack
   try
      tourWait 1500
      tourShotStack tStack, "24f-example"
      if $OXT_TOUR_APPEARANCE is "dark" then
         put "16,22,36" into tWant
      else
         put "241,245,249" into tWant
      end if
      put the backgroundColor of stack tStack into tSeen
      tourRecord "INFO the example's page" && tSeen && "(" & the uLook of stack tStack & ")"
      if $OXT_TOUR_APPEARANCE is not empty and tSeen is not tWant then
         throw "the example's page is" && tSeen & ", not" && tWant && "(" & $OXT_TOUR_APPEARANCE & ")"
      end if
      go card 2 of stack tStack
      tourWait 1000
      tourShotStack tStack, "24f-example-program"
      put the backgroundColor of graphic "Stage" of card 2 of stack tStack into tSeen
      if tSeen is not "255,255,255" then
         throw "the example's stage is" && tSeen & ", not white"
      end if
   catch tError
   end try
   choose pointer tool
   if there is a stack tStack then
      close stack tStack
      delete stack tStack
   end if
   if tError is not empty then throw tError
end tour_example

-- The xTalk Academy (palettes/academy), as Help > xTalk Academy opens it:
-- the first page of its first course, with the courses in the sidebar,
-- then the lesson "Hello, xTalk" with its first example tried in the
-- playground, as its Try it does, which must have run and put its line.
-- What the Academy keeps of a learner (the preferences cAcademy: the
-- place, the lessons done, the drafts) is put back as it was, and the
-- Message Box closed again when the step opened it.
on tour_academy
   local tSaved, tMsgOpen, tError, tCourses, tStatus, tOut, tExample, i, tWin
   if there is not a stack "revPreferences" then throw "no revPreferences stack"
   put the customProperties["cAcademy"] of stack "revPreferences" into tSaved
   put (there is a stack "Message Box" and the mode of stack "Message Box" is not 0) into tMsgOpen
   try
      dispatch "revMenubarHelpMenuPick" to stack "revMenuBar" with "xTalk Academy"
      put tourWaitHosted(kAcademy, 10000) into tWin
      if tWin is empty then throw "the Academy did not open"
      -- the first page of the first course, wherever a learner left it
      dispatch "acGoTo" to stack tWin with "basics", 0
      tourWait 1500
      tourShotStack tWin, "24e-academy"
      if tWin is kHub then tourHomeMark tWin, "the Academy"
      get tourSelectedLineInk(tWin, "the Academy")
      if it is not empty then throw it
      get tourHeroSparklesClear(tWin, "the Academy")
      if it is not empty then throw it
      -- the courses in the sidebar, one each
      dispatch function "revAcademyCourses" to stack tWin
      put the result into tCourses
      tourRecord "INFO the Academy's courses:" && tCourses["count"]
      if not (tCourses["count"] >= 3) then throw "the Academy has" && tCourses["count"] && "courses, not 3 or more"
      repeat with i = 1 to tCourses["count"]
         if there is not a control ("nav_" & i) of this card of stack tWin then
            throw "the Academy's sidebar does not list the course" && tCourses[i]["title"]
         end if
      end repeat
      if the number of lines of field "idx" of stack tWin < 3 then throw "the Academy's sidebar has no index of the lessons"
      -- a lesson, and its first example tried: its Try it button is
      -- p_c<N>_try, N the example's block of the lesson, and sends
      -- lkAction "try N" (acCodeBlock)
      dispatch "acGoTo" to stack tWin with "basics", "hello"
      tourWait 1200
      put empty into tExample
      repeat with i = 1 to 40
         if there is a control ("p_c" & i & "_try") of this card of stack tWin then
            put i into tExample
            exit repeat
         end if
      end repeat
      if tExample is empty then throw "the lesson Hello, xTalk has no Try it button"
      dispatch "lkAction" to stack tWin with "try" && tExample
      tourWait 1500
      put field "outStatus" of stack tWin into tStatus
      put the text of field "out" of stack tWin into tOut
      tourRecord "INFO the Academy's output:" && quote & tStatus & quote && "|" && tourJoin(tOut)
      -- What an example puts goes to the Academy's output only (the IDE's
      -- Message Box opened over the lesson until the IDE left the
      -- Academy's stage out of it)
      if not tMsgOpen and there is a stack "Message Box" and the mode of stack "Message Box" is not 0 then
         close stack "Message Box"
         throw "the Message Box opened over the Academy when the example ran"
      end if
      tourShotStack tWin, "24e-academy-lesson"
      if not (field "playWhat" of stack tWin begins with "An example from the lesson") then
         throw "the playground does not have the example (" & field "playWhat" of stack tWin & ")"
      end if
      if tStatus is "Stopped" or not (tStatus begins with "Ran") then
         throw "the example did not run:" && tStatus & ":" && tourJoin(tOut)
      end if
      if line 1 of tOut is not "Hello, world!" then
         throw "the example put" && quote & tourJoin(tOut) & quote & ", not Hello, world!"
      end if
      -- drawn again, the lesson, the playground and its output stay
      tourRedrawCheck tWin, "lkAppearanceChanged", "24e-academy-redrawn"
      if tWin is kHub then tourHomeMark tWin, "the Academy, redrawn"
      if not (field "playWhat" of stack tWin begins with "An example from the lesson") \
            or line 1 of the text of field "out" of stack tWin is not "Hello, world!" \
            or field "outStatus" of stack tWin is not tStatus then
         throw "the Academy drawn again lost its playground (" & field "playWhat" of stack tWin & "|" & \
               tourJoin(the text of field "out" of stack tWin) & "|" & field "outStatus" of stack tWin & ")"
      end if
      -- the lesson's text can be selected and copied, and its size changed
      -- (LittleNemo, openxtalk.org p=26121); an IDE before it skips this
      get tourAcademyText(tWin)
      if it is not empty then throw it
      close stack tWin
   catch tError
   end try
   if there is a stack tWin and the mode of stack tWin is not 0 then close stack tWin
   if not tMsgOpen and there is a stack "Message Box" and the mode of stack "Message Box" is not 0 then close stack "Message Box"
   set the customProperties["cAcademy"] of stack "revPreferences" to tSaved
   if tError is not empty then throw tError
end tour_academy

-- The Academy's reading text (LittleNemo, openxtalk.org p=26121), on the
-- lesson in front: its first block of text is a locked field that takes
-- the focus, so a drag over it selects words (and a translator or a
-- screen reader can read them), while it still cannot be typed in; with
-- the focus there, the arrow keys do not turn the page (they did until
-- 0.2.8-dp.2, and took a reader off the lesson); and A+ (a click),
-- the action "text bigger" and Ctrl+0 make it larger and give it its own
-- size again, its size kept in the preferences (cAcademy textScale). At
-- its own size, 100, the text is 15 points, as it always was. Empty, or
-- what went wrong. An Academy without the setting (0.2.7) is skipped.
function tourAcademyText pWin
   local tField, tName, i, tDefault, tSelected, tSelField, tTitle, tRect, tPrefs, tScale, tError
   try
      dispatch function "revAcademyTextScale" to stack pWin
      if it is not "handled" then
         tourRecord "INFO academy-text: this Academy has no text size; skipped"
         return empty
      end if
      put the result into tScale
      tourRecord "INFO academy-text: the text size is" && tScale
      if tScale is not 100 then return "the Academy's text size starts at" && tScale & ", not 100"
      repeat with i = 1 to 40
         if there is a field ("p_t" & i) of this card of stack pWin then
            put the long id of field ("p_t" & i) of this card of stack pWin into tField
            put "p_t" & i into tName
            exit repeat
         end if
      end repeat
      if tField is empty then return "the lesson Hello, xTalk has no field of text (p_t<N>)"
      tourRecord "INFO academy-text:" && the short name of tField && "size" && the textSize of tField && \
            "lockText" && the lockText of tField && "traversalOn" && the traversalOn of tField
      if the textSize of tField is not 15 then return "the lesson's text is" && the textSize of tField && "points at its own size, not 15"
      if not the lockText of tField then return "the lesson's text can be typed in"
      if not the traversalOn of tField then return "the lesson's text cannot be selected (traversalOn is false)"
      -- (its selected words white on the hilite: on Linux and Windows the
      -- engine draws them in the field's background colour, the dark
      -- window's when it has none)
      if the backgroundColor of tField is not "255,255,255" then return "the lesson's selected text is drawn in" && quote & the backgroundColor of tField & quote & ", not white"
      -- a drag over its first line, as a reader's
      put the rect of tField into tRect
      put the defaultStack into tDefault
      set the defaultStack to pWin
      select empty
      drag from (item 1 of tRect + 6), (item 2 of tRect + 14) to (item 1 of tRect + 160), (item 2 of tRect + 14)
      tourWait 300
      put the selectedText into tSelected
      put empty into tSelField
      if the selectedField is not empty then put the long id of the selectedField into tSelField
      set the defaultStack to tDefault
      tourRecord "INFO academy-text: a drag selected" && quote & tSelected & quote && "in" && tSelField
      if tSelected is empty then return "a drag over the lesson's text selected nothing"
      if tSelField is not tField then return "a drag over the lesson's text selected text in" && tSelField
      -- the arrow keys do not turn the page from it, nor sent to the window
      put field "hdrTitle" of stack pWin into tTitle
      send "arrowKey right" to tField
      tourWait 1200
      tourRecord "INFO academy-text: after the right arrow the lesson is" && quote & field "hdrTitle" of stack pWin & quote
      if field "hdrTitle" of stack pWin is not tTitle then return "the right arrow key turned the page from the lesson's selected text"
      send "arrowKey left" to stack pWin
      tourWait 600
      if field "hdrTitle" of stack pWin is not tTitle then return "the left arrow key, sent to the window, turned the page"
      dispatch "acGoTo" to stack pWin with "basics", "hello"
      tourWait 1200
      -- bigger by the action, then by a click on A+
      dispatch "lkAction" to stack pWin with "text bigger"
      tourWait 600
      dispatch function "revAcademyTextScale" to stack pWin
      put the result into tScale
      put the customProperties["cAcademy"] of stack "revPreferences" into tPrefs
      put the long id of field tName of this card of stack pWin into tField
      tourRecord "INFO academy-text: text bigger:" && tScale && "size" && the textSize of tField && "kept" && tPrefs["textScale"]
      if tScale is not 115 or the textSize of tField is not 17 then return "text bigger made the text" && tScale & "%," && the textSize of tField && "points, not 115%, 17 points"
      if tPrefs["textScale"] is not 115 then return "the text size was not kept in the preferences (" & tPrefs["textScale"] & ")"
      if there is not a group "textBigger" of stack pWin or not the visible of group "textBigger" of stack pWin then return "the lesson's header has no A+"
      set the defaultStack to pWin
      click at the loc of group "textBigger"
      set the defaultStack to tDefault
      tourWait 600
      dispatch function "revAcademyTextScale" to stack pWin
      put the result into tScale
      put the long id of field tName of this card of stack pWin into tField
      tourRecord "INFO academy-text: after a click on A+:" && tScale && "size" && the textSize of tField
      if tScale is not 130 or the textSize of tField is not 20 then return "a click on A+ made the text" && tScale & "%," && the textSize of tField && "points, not 130%, 20 points"
      tourShotStack pWin, "24e-academy-text-larger"
      -- Ctrl+0: its own size again
      send "commandKeyDown 0" to stack pWin
      tourWait 600
      dispatch function "revAcademyTextScale" to stack pWin
      put the result into tScale
      put the long id of field tName of this card of stack pWin into tField
      put the customProperties["cAcademy"] of stack "revPreferences" into tPrefs
      tourRecord "INFO academy-text: after Ctrl+0:" && tScale && "size" && the textSize of tField && "kept" && tPrefs["textScale"]
      if tScale is not 100 or the textSize of tField is not 15 then return "Ctrl+0 left the text" && tScale & "%," && the textSize of tField && "points, not 100%, 15 points"
   catch tError
      if tDefault is not empty then set the defaultStack to tDefault
      return "academy-text:" && tourJoin(tError)
   end try
   return empty
end tourAcademyText

-- OXT-Beyond Home (palettes/home/revhub.livecodescript): the one window
-- of Home's welcome, the xTalk Academy and Learn's how-to lessons, guides
-- and examples (0.2.7-rc.6.12). Each of the IDE's ways in, the names it
-- used before Home included, must bring up that one window at its place,
-- and never a window of the stacks it hosts; half of them find it closed
-- and half open, at another place. An IDE without Home (a release before
-- it) skips both steps.
on tour_home_ways_in
   local tWays, tWay, tWant, tIndex, tPlace, tError, tFile
   put tourHubFile() into tFile
   if tFile is empty then
      tourRecord "INFO home-ways-in: this IDE has no Home window"
      exit tour_home_ways_in
   end if
   -- kind|what|the place it must open
   put "help|Welcome to OXT-Beyond|home" & return & \
         "help|xTalk Academy|academy" & return & \
         "help|How-to|howto" & return & \
         "help|Guides|guides" & return & \
         "help|Examples|examples" & return & \
         "help|Lessons|howto" & return & \
         "help|Demos|examples" & return & \
         "toolbar|Tutorials|academy" & return & \
         "toolbar|Sample Stacks|examples" & return & \
         "menubar|mbOpenHome|home" & return & \
         "menubar|mbOpenAcademy|academy" & return & \
         "menubar|mbOpenNewGuides|howto" & return & \
         "menubar|mbOpenAllGuides|guides" & return & \
         "menubar|mbOpenDemos|examples" & return & \
         "stack|revLearnShow guides|guides" & return & \
         "stack|revLearnShow examples|examples" & return & \
         "stack|revAcademyShow|academy" & return & \
         "palette|welcome|home" & return & \
         "palette|start center|home" & return & \
         "ide|revIDEOpenHome academy|academy" & return & \
         "web|revWebIDEShowHome|home" into tWays
   tourHubClose
   put 0 into tIndex
   set the itemDelimiter to "|"
   repeat for each line tWay in tWays
      add 1 to tIndex
      put item 3 of tWay into tWant
      -- every other one finds the window closed
      if tIndex mod 2 is 0 then
         tourHubClose
      end if
      try
         switch item 1 of tWay
            case "help"
               dispatch "revMenubarHelpMenuPick" to stack "revMenuBar" with item 2 of tWay
               break
            case "toolbar"
               dispatch "revMenubarMenuButtonClicked" to stack "revMenuBar" with item 2 of tWay
               break
            case "menubar"
               send item 2 of tWay to stack "revMenuBar"
               break
            case "stack"
               if word 1 of item 2 of tWay is "revLearnShow" then
                  dispatch "revLearnShow" to stack tourToolsetFile("palettes/learn/revlearn.livecodescript") with word 2 of item 2 of tWay
               else
                  dispatch "revAcademyShow" to stack tourToolsetFile("palettes/academy/revacademy.livecodescript")
               end if
               break
            case "palette"
               revIDEOpenPalette item 2 of tWay
               break
            case "ide"
               get revIDEOpenHome(word 2 of item 2 of tWay)
               break
            case "web"
               if there is not a stack "revWebIDELibrary" then
                  tourRecord "INFO home-ways-in: no revWebIDELibrary here, revWebIDEShowHome not tried"
                  next repeat
               end if
               dispatch "revWebIDEShowHome" to stack "revWebIDELibrary"
               break
         end switch
      catch tError
         set the itemDelimiter to comma
         throw item 1 to 2 of tWay & ":" && tourJoin(tError)
      end try
      put tourHubWait(tWant, 8000) into tPlace
      set the itemDelimiter to comma
      tourRecord "INFO home-ways-in:" && item 1 of tWay & "|" & item 2 of tWay && "->" && tPlace
      set the itemDelimiter to "|"
      if tPlace is not tWant then
         throw item 1 to 2 of tWay && "opened" && quote & tPlace & quote & ", not" && tWant
      end if
      tourHubOnly item 1 to 2 of tWay
   end repeat
   set the itemDelimiter to comma
   -- Closed by a handler that goes on to open it again (no wait between:
   -- Learn's stack, still Home's behavior, is the one running), at a
   -- place Learn draws and at one it does not
   repeat for each item tWant in "guides,academy"
      tourHubClose
      if not tourHubOpen("howto") or tourHubWait("howto", 8000) is not "howto" then
         throw "Home did not open at How-to"
      end if
      tourWait 500
      close stack kHub
      if tWant is "guides" then
         dispatch "revLearnShow" to stack tourToolsetFile("palettes/learn/revlearn.livecodescript") with "guides"
      else
         -- (Learn's "New to coding? Try the Academy")
         dispatch "lkAction" to stack tourToolsetFile("palettes/learn/revlearn.livecodescript") with "academy"
      end if
      put tourHubWait(tWant, 8000) into tPlace
      tourRecord "INFO home-ways-in: closed and opened again by Learn ->" && tPlace
      if tPlace is not tWant then
         throw "Home closed and opened again by Learn is at" && quote & tPlace & quote & ", not" && tWant
      end if
      tourHubOnly "Home closed and opened again by Learn at" && tWant
      tourWait 800
      tourHubPendingCheck tWant
   end repeat
   tourHubClose
end tour_home_ways_in

-- Each of the five places, from Home's own sidebar (as a click on it
-- sends): each is drawn whole and only once (as many controls on a second
-- visit as on the first, a swap leaving nothing behind), leaves no
-- message waiting that the place in front cannot handle, is drawn again
-- whole as a switch of light and dark draws it, and fits the smallest
-- window. Closed, Home leaves nothing waiting, and opens again afresh.
on tour_home_places
   local tPlace, tCounts, tCount, tPass, tError, tRect, tWant, tPending
   if tourHubFile() is empty then
      tourRecord "INFO home-places: this IDE has no Home window"
      exit tour_home_places
   end if
   tourHubClose
   try
      if not tourHubOpen("home") then throw "Home did not open"
      if tourHubWait("home", 8000) is not "home" then throw "Home did not open at its welcome"
      if the label of stack kHub is not "OXT-Beyond Home" then
         throw "Home's window is titled" && quote & the label of stack kHub & quote
      end if
      tourWait 800
      repeat with tPass = 1 to 2
         repeat for each item tPlace in "home,academy,howto,guides,examples,guides,home,examples,academy,howto"
            dispatch "lkAction" to stack kHub with "hub" && tPlace
            if tourHubWait(tPlace, 8000) is not tPlace then
               throw "Home's sidebar did not go to" && tPlace && "(" & tourHubWait(empty, 0) & ")"
            end if
            tourWait 700
            tourHubOnly tPlace
            tourHubPendingCheck tPlace
            put the number of controls of this card of stack kHub into tCount
            if there is not a control ("hub_" & tPlace) of this card of stack kHub then
               throw "Home's sidebar at" && tPlace && "has no item hub_" & tPlace
            end if
            if tCounts[tPlace] is empty then
               put tCount into tCounts[tPlace]
               tourRecord "INFO home-places:" && tPlace && tCount && "controls"
               if tPass is 1 then
                  tourShotStack kHub, "24g-hub-" & tPlace
                  tourHomeMark kHub, tPlace
               end if
            else if tCount is not tCounts[tPlace] then
               throw "Home at" && tPlace && "has" && tCount && "controls, not" && tCounts[tPlace] && "as the first time"
            end if
         end repeat
      end repeat
      -- drawn again as a switch of light and dark draws it
      repeat for each item tPlace in "home,academy,howto,guides,examples"
         dispatch "lkAction" to stack kHub with "hub" && tPlace
         if tourHubWait(tPlace, 8000) is not tPlace then throw "Home did not go to" && tPlace
         tourWait 700
         if tPlace is "home" then
            tourRedrawCheck kHub, "hmAppearanceChanged", "24g-hub-" & tPlace & "-redrawn"
         else
            tourRedrawCheck kHub, "lkAppearanceChanged", "24g-hub-" & tPlace & "-redrawn"
         end if
         tourHomeMark kHub, tPlace & ", redrawn"
      end repeat
      -- the smallest window: every place's sidebar whole in it
      put the rect of stack kHub into tRect
      set the rect of stack kHub to item 1 of tRect, item 2 of tRect, \
            item 1 of tRect + the minWidth of stack kHub, item 2 of tRect + the minHeight of stack kHub
      tourWait 800
      tourRecord "INFO home-places: smallest" && the width of stack kHub & "x" & the height of stack kHub
      -- (the Tools palette away for the whole of the smallest window,
      -- whose sidebar it stands over on a screen 1024 wide: hidden and
      -- shown again for each place's picture of its selected line, on
      -- macOS it was still on the screen for the third place's, the
      -- Guides, and its pixels read as text 4 points high, CI on #668)
      tourToolsAway
      tourWait 800
      repeat for each item tPlace in "home,academy,howto,guides,examples"
         dispatch "lkAction" to stack kHub with "hub" && tPlace
         if tourHubWait(tPlace, 8000) is not tPlace then throw "Home did not go to" && tPlace && "(smallest)"
         tourWait 700
         tourHubFits tPlace
         -- the place's index, longer than the smallest window shows: the
         -- line selected has its words in the middle of the hilite, and
         -- the last line comes wholly into view at the end of the scroll
         -- (bwmilby on the forum, 2026-11-30: the bottom item cut off by a
         -- few pixels, as in Community Stacks before 0.2.8-dp.2.1). The
         -- middle is measured first, from a picture of the screen, while
         -- the list is as the place drew it: on macOS a picture taken just
         -- after the scroll was put back could show the list mid-redraw
         if tPlace is not "home" then
            if the hilitedLine of field "idx" of stack kHub is not empty then
               get tourSelectedLineMiddle(kHub, "Home at" && tPlace)
               if it is not empty then throw it
            end if
            tourIdxLastLine kHub, "Home at" && tPlace, "at the end of the scroll"
         end if
         if tPlace is among the items of "home,academy" then tourShotStack kHub, "24g-hub-" & tPlace & "-smallest"
      end repeat
      set the rect of stack kHub to tRect
      tourWait 500
   catch tError
   end try
   tourToolsBack
   tourHubClose
   if tError is not empty then throw tError
   -- closed: nothing left waiting for it, and nothing in front
   put tourHubPending() into tPending
   if tPending is not empty then throw "Home, closed, still has messages waiting:" && tourJoin(tPending)
   if tourHubWait(empty, 0) is not empty then throw "Home, closed, says it is at" && tourHubWait(empty, 0)
   -- opened again, at a place it was not closed at: afresh
   put "examples" into tWant
   if not tourHubOpen(tWant) then throw "Home did not open again"
   if tourHubWait(tWant, 8000) is not tWant then throw "Home did not open again at" && tWant
   tourWait 800
   put the number of controls of this card of stack kHub into tCount
   tourHubClose
   if tCount is not tCounts[tWant] then
      throw "Home opened again at" && tWant && "has" && tCount && "controls, not" && tCounts[tWant]
   end if
end tour_home_places

-- Opens Home at pPlace as the IDE's menus do (revMenubarOpenHub)
function tourHubOpen pPlace
   dispatch function "revMenubarOpenHub" to stack "revMenuBar" with pPlace
   return the result is true
end tourHubOpen

-- Home's file, if this IDE has Home
function tourHubFile
   local tFile
   put tourToolsetFile("palettes/home/revhub.livecodescript") into tFile
   if there is a file tFile then return tFile
   return empty
end tourHubFile

function tourToolsetFile pPath
   return revEnvironmentToolsetPath() & slash & pPath
end tourToolsetFile

-- Waits, at most pMilliseconds, for Home to be open at the place pWant;
-- returns the place it is at (empty when closed)
function tourHubWait pWant, pMilliseconds
   local tPlace
   repeat (pMilliseconds div 250) + 1 times
      put empty into tPlace
      if there is a stack kHub and the mode of stack kHub is not 0 and the visible of stack kHub then
         dispatch function "revHubCurrent" to stack kHub
         put item 1 of the result into tPlace
      end if
      if tPlace is pWant or pMilliseconds <= 0 then exit repeat
      tourWait 250
   end repeat
   return tPlace
end tourHubWait

command tourHubClose
   if there is a stack kHub and the mode of stack kHub is not 0 then
      close stack kHub
      tourWait 300
   end if
end tourHubClose

-- Home is the only window of the stacks it hosts that is open
command tourHubOnly pWhat
   local tName
   repeat for each item tName in "revWebHome,revAcademy,revLearn"
      if there is a stack tName and the mode of stack tName is not 0 then
         close stack tName
         throw pWhat && "opened" && tName && "in a window of its own"
      end if
   end repeat
end tourHubOnly

-- The messages waiting for Home
function tourHubPending
   local tLine, tLines, tId
   if there is not a stack kHub then return empty
   put the long id of stack kHub into tId
   repeat for each line tLine in the pendingMessages
      if item 4 to -1 of tLine is tId then put tLine & return after tLines
   end repeat
   delete the last char of tLines
   return tLines
end tourHubPending

-- Every message waiting for Home is one the place in front handles: a
-- timer of a place it left (hmTick, leKeepPlace) would run in the
-- wrong stack
command tourHubPendingCheck pPlace
   local tScripts, tLine, tName, tModule
   put the script of stack kHub into tScripts
   put the short name of the behavior of stack kHub into tModule
   if tModule is empty then throw "Home at" && pPlace && "has no behavior"
   put return & the script of stack tModule after tScripts
   if the behavior of stack tModule is not empty then
      put return & the script of the behavior of stack tModule after tScripts
   end if
   repeat for each line tLine in tourHubPending()
      put item 3 of tLine into tName
      if not matchText(tScripts, "(?m)^\s*(private\s+)?(on|command|function)\s+" & tName & "\b") then
         throw "Home at" && pPlace && "(" & tModule & ") has a message waiting that it does not handle:" && tName
      end if
   end repeat
end tourHubPendingCheck

-- At the smallest window, the sidebar's five places are whole in it
command tourHubFits pPlace
   local tPlace, tRect
   repeat for each item tPlace in "home,academy,howto,guides,examples"
      if there is not a control ("hub_" & tPlace) of this card of stack kHub then
         throw "Home at" && pPlace && "has no sidebar item for" && tPlace
      end if
      put the rect of control ("hub_" & tPlace) of this card of stack kHub into tRect
      if not the visible of control ("hub_" & tPlace) of this card of stack kHub \
            or item 1 of tRect < 0 or item 2 of tRect < 0 \
            or item 3 of tRect > the width of stack kHub or item 4 of tRect > the height of stack kHub then
         throw "Home at" && pPlace && "in its smallest window cuts off its sidebar item" && tPlace && "(" & tRect & ")"
      end if
   end repeat
end tourHubFits

-- The xTalk Assistant (ide/Extensions/org.openxtalk.plugin.xtalkassistant):
-- its window, its Settings dialog and its Memory window, in Learn's look.
-- Only the windows are opened: there is no key (the API keys of the
-- environment are put aside for the step) and no server of the user's
-- own, and a model is chosen, so it asks no provider for anything, and
-- Send is never pressed. With no key it asks for one in its Settings when
-- it opens, as it does for a user who has just turned it on. Both dialogs
-- are modal, so each is snapshot and closed (which saves nothing) by a
-- message sent before it opens. Then it is put back: turned off again as
-- its More menu does, its windows, error hook and libraries gone (the
-- frontScripts and the stacksInUse as they were, which the step checks),
-- and its preferences and the environment as they were.
local sXta

on tour_xtalk_assistant
   local tPrefs, tPref, tSaved, tWasOn, tWasOpen, tSockets, tFront, tInUse, tPending, tError
   if there is not a stack kXtaMain then
      tourRecord "INFO xtalk-assistant: this IDE has no xTalk Assistant"
      exit tour_xtalk_assistant
   end if
   if toLower($OXTBEYOND_XTALK_ASSISTANT) is among the items of "off,0,false,no" then
      tourRecord "INFO xtalk-assistant: turned off by OXTBEYOND_XTALK_ASSISTANT, so not opened"
      exit tour_xtalk_assistant
   end if
   put "cXTalkAssistant,enabled" & return & "cXTalkAssistant,provider" & return & \
         "cXTalkAssistant,model,anthropic" & return & "cXTalkAssistant,baseUrl,anthropic" into tPrefs
   repeat for each line tPref in tPrefs
      put revIDEGetPreference(tPref) into tSaved[tPref]
   end repeat
   put $ANTHROPIC_API_KEY into tSaved["$ANTHROPIC_API_KEY"]
   put $OPENAI_API_KEY into tSaved["$OPENAI_API_KEY"]
   dispatch function "xtaIsEnabled" to stack kXtaMain
   put (the result is true) into tWasOn
   put (there is a stack kXtaWindow and the mode of stack kXtaWindow is not 0) into tWasOpen
   put the openSockets into tSockets
   put the frontScripts into tFront
   put the stacksInUse into tInUse
   put empty into sXta
   try
      revIDESetPreference "cXTalkAssistant,enabled", true
      revIDESetPreference "cXTalkAssistant,provider", "anthropic"
      revIDESetPreference "cXTalkAssistant,baseUrl,anthropic", empty
      if revIDEGetPreference("cXTalkAssistant,model,anthropic") is empty then
         revIDESetPreference "cXTalkAssistant,model,anthropic", "claude-opus-5-5"
      end if
      put empty into $ANTHROPIC_API_KEY
      put empty into $OPENAI_API_KEY
      -- Development > Plugins > xTalk Assistant; with no key it asks for
      -- one in its Settings, over its window, at once
      send "tourShotXta" to me in 2500 milliseconds
      put the result into tPending
      dispatch "xtalkAssistantMenuPick" to stack kXtaMain
      if sXta["settings"] is empty then cancel tPending
      if not tourWaitOpen(kXtaWindow, 5000) then throw "the xTalk Assistant's window did not open"
      tourWait 500
      tourXtaLook kXtaWindow, "Send,Provider,Model,More"
      if the mode of stack kXtaWindow is not 4 then tourXtaProblem "the window is not a palette (mode" && the mode of stack kXtaWindow & ")"
      if field "Status" of stack kXtaWindow is empty then tourXtaProblem "the window's status line is empty"
      tourRecord "INFO xTalk Assistant status:" && field "Status" of stack kXtaWindow
      tourShotStack kXtaWindow, "24f-xtalk-assistant"
      -- More > Settings..., when it did not ask for a key as it opened
      if sXta["settings"] is empty then
         send "tourShotXta" to me in 1500 milliseconds
         dispatch "xtaMoreMenuPick" to stack kXtaMain with "Settings..."
      end if
      if sXta["settings"] is empty then throw "the xTalk Assistant's Settings did not open"
      -- More > Memory...
      send "tourShotXtaMemory" to me in 1500 milliseconds
      dispatch "xtaMoreMenuPick" to stack kXtaMain with "Memory..."
      if sXta["memory"] is empty then throw "the xTalk Assistant's Memory window did not open"
      if sXta["problems"] is not empty then throw "the xTalk Assistant:" && tourJoin(sXta["problems"])
      if the openSockets is not tSockets then
         throw "the xTalk Assistant opened a socket:" && tourJoin(the openSockets)
      end if
   catch tError
   end try
   -- put back
   if there is a stack kXtaSettings and the mode of stack kXtaSettings is not 0 then close stack kXtaSettings
   if there is a stack kXtaMemory and the mode of stack kXtaMemory is not 0 then close stack kXtaMemory
   -- turned off as it was, as More > Turn Off xTalk Assistant does once
   -- its question is answered Turn Off (xtaTurnOff: its windows, the
   -- error hook and its libraries go). Not with extensionFinalize, which
   -- the IDE's own frontscripts hear too: one of them took itself out of
   -- the message path.
   if not tWasOn then
      dispatch function "xtaIsEnabled" to stack kXtaMain
      if the result is true then
         send "tourXtaTurnOff" to me in 1000 milliseconds
         dispatch "xtaMoreMenuPick" to stack kXtaMain with "Turn Off xTalk Assistant"
      end if
   else if not tWasOpen and there is a stack kXtaWindow and the mode of stack kXtaWindow is not 0 then
      close stack kXtaWindow
   end if
   repeat for each line tPref in tPrefs
      revIDESetPreference tPref, tSaved[tPref]
   end repeat
   put tSaved["$ANTHROPIC_API_KEY"] into $ANTHROPIC_API_KEY
   put tSaved["$OPENAI_API_KEY"] into $OPENAI_API_KEY
   if tError is empty and not tWasOn then
      if there is a stack kXtaWindow then put "its window is still there" into tError
      if the frontScripts is not tFront then
         put "the frontScripts are not as they were:" && tourJoin(the frontScripts) into tError
      end if
      if the stacksInUse is not tInUse then
         put "the stacksInUse are not as they were:" && tourJoin(the stacksInUse) into tError
      end if
      if tError is not empty then put "the xTalk Assistant was not put back:" && tError into tError
   end if
   if tError is not empty then throw tError
end tour_xtalk_assistant

-- (sent) Answers the question of More > Turn Off xTalk Assistant with
-- Turn Off, as a click on that button of the Answer Dialog does
on tourXtaTurnOff
   if there is a stack "Answer Dialog" and the mode of stack "Answer Dialog" is not 0 \
         and there is a button "Turn Off" of stack "Answer Dialog" then
      send "mouseUp" to button "Turn Off" of stack "Answer Dialog"
   else
      tourXtaProblem "Turn Off xTalk Assistant asked nothing"
      tourCloseDialogs
   end if
end tourXtaTurnOff

-- (sent) The assistant's Settings dialog, then closed
on tourShotXta
   local tError
   try
      if not tourWaitOpen(kXtaSettings, 5000) then throw "the Settings did not open"
      tourWait 500
      tourXtaLook kXtaSettings, "Save,Cancel"
      -- every label's words whole (tourFieldsWhole): its notes under and
      -- beside the boxes lost their capitals' tops on Linux (rc.6.12c)
      get tourFieldsWhole(kXtaSettings)
      if it is not empty then tourXtaProblem it
      tourShotStack kXtaSettings, "24f-xtalk-assistant-settings"
      put true into sXta["settings"]
      if the platform is not "MacOS" then tourXtaEscape
   catch tError
      tourXtaProblem tourJoin(tError)
   end try
   -- (closed, as its close box does, it saves nothing: xtaSettingsDone)
   if there is a stack kXtaSettings and the mode of stack kXtaSettings is not 0 then close stack kXtaSettings
end tourShotXta

-- Escape with one of the Settings' menus open closes that menu, and not the
-- dialog with what was typed into it: the dialog's own handler for the key
-- took it first. The click and the key are a script's, which the engine
-- takes as it takes a person's. (Not on the Mac, whose menus are its own)
command tourXtaEscape
   local tDefault, tOpened
   put the defaultStack into tDefault
   set the defaultStack to kXtaSettings
   focus on button "Services"
   click at the loc of button "Services"
   put the menuButton is the name of button "Services" into tOpened
   type numToChar(27)
   set the defaultStack to tDefault
   if not tOpened then throw "a click on Services in the Settings opened no menu"
   if there is not a stack kXtaSettings or the mode of stack kXtaSettings is 0 then
      throw "Escape, with the menu Services open, closed the Settings"
   end if
   tourRecord "INFO xtalk-assistant: Escape closed the menu Services and left the Settings open"
end tourXtaEscape

on tourShotXtaMemory
   local tError
   try
      if not tourWaitOpen(kXtaMemory, 5000) then throw "the Memory window did not open"
      tourWait 500
      tourXtaLook kXtaMemory, "Save,Cancel,Forget"
      if there is not a field "You" of stack kXtaMemory then tourXtaProblem "the Memory window has no notes about you"
      get tourFieldsWhole(kXtaMemory)
      if it is not empty then tourXtaProblem it
      tourShotStack kXtaMemory, "24f-xtalk-assistant-memory"
      put true into sXta["memory"]
   catch tError
      tourXtaProblem tourJoin(tError)
   end try
   -- (closed, it answers Cancel: cXtaChoice)
   if there is a stack kXtaMemory and the mode of stack kXtaMemory is not 0 then close stack kXtaMemory
end tourShotXtaMemory

-- Learn's look (#167): the card on Learn's slate, the dark header with
-- the violet mark, and the buttons pButtons
command tourXtaLook pStack, pButtons
   local tName, tSlate
   -- (Learn's slate in the dark is the dark one, #221)
   put "241,245,249" into tSlate
   if $OXT_TOUR_APPEARANCE is "dark" then put "16,22,36" into tSlate
   if the backgroundColor of this card of stack pStack is not tSlate then
      tourXtaProblem pStack && "is not on Learn's slate, " & tSlate && "(" & the backgroundColor of this card of stack pStack & ")"
   end if
   repeat for each item tName in "uiBand,uiMark"
      if there is not a graphic tName of this card of stack pStack then tourXtaProblem pStack && "has no" && tName
   end repeat
   repeat for each item tName in pButtons
      if there is not a button tName of this card of stack pStack then tourXtaProblem pStack && "has no button" && tName
   end repeat
end tourXtaLook

command tourXtaProblem pText
   tourRecord "INFO xtalk-assistant:" && pText
   put pText & return after sXta["problems"]
end tourXtaProblem

-- xTalk Chat (ide/Extensions/org.openxtalk.plugin.xtalkchat), as
-- Development > Plugins > xTalk Chat opens it, before going online: its
-- welcome. It goes online only when the user presses Go online, or when
-- they were online as they last closed it (its preference autoOnline),
-- which is turned off for the step, so nothing connects; it must still be
-- offline, with no relay and no new socket, when it is snapshot. Its
-- preferences are put back as they were, and closing the window lets its
-- core go (xtchWindowClosed).
on tour_xtalk_chat
   local tPrefs, tPref, tSaved, tSockets, tOnline, tRelays, tError
   if there is not a stack kChatMain then
      tourRecord "INFO xtalk-chat: this IDE has no xTalk Chat"
      exit tour_xtalk_chat
   end if
   if toLower($OXTBEYOND_XTALK_CHAT) is among the items of "off,0,false,no" then
      tourRecord "INFO xtalk-chat: turned off by OXTBEYOND_XTALK_CHAT, so not opened"
      exit tour_xtalk_chat
   end if
   if there is a stack kChatWindow and the mode of stack kChatWindow is not 0 then
      tourRecord "INFO xtalk-chat: its window is open already, so not snapshot"
      exit tour_xtalk_chat
   end if
   put "autoOnline,showClient,relays,muted,lastView" into tPrefs
   repeat for each item tPref in tPrefs
      put revIDEGetPreference("cXTalkChat," & tPref) into tSaved[tPref]
   end repeat
   put the openSockets into tSockets
   try
      revIDESetPreference "cXTalkChat,autoOnline", false
      dispatch "xtalkChatMenuPick" to stack kChatMain
      if not tourWaitOpen(kChatWindow, 10000) then throw "xTalk Chat's window did not open"
      tourWait 1500
      dispatch function "xtcIsOnline" to stack kChatCore
      put the result into tOnline
      dispatch function "xtcRelayStatus" to stack kChatCore
      put the result into tRelays
      tourRecord "INFO xTalk Chat: online" && tOnline & "; relays" && quote & tourJoin(tRelays) & quote
      tourShotStack kChatWindow, "24g-xtalk-chat"
      tourRedrawCheck kChatWindow, "lkAppearanceChanged", "24g-xtalk-chat-redrawn"
      if tOnline is not false then throw "xTalk Chat is online (" & tOnline & ")"
      if tRelays is not empty then throw "xTalk Chat has relays:" && tourJoin(tRelays)
      if the openSockets is not tSockets then throw "xTalk Chat opened a socket:" && tourJoin(the openSockets)
      if there is not a group "welcome" of this card of stack kChatWindow then throw "xTalk Chat does not show its welcome"
   catch tError
   end try
   if there is a stack kChatWindow and the mode of stack kChatWindow is not 0 then close stack kChatWindow
   tourWait 300
   repeat for each item tPref in tPrefs
      revIDESetPreference "cXTalkChat," & tPref, tSaved[tPref]
   end repeat
   if tError is not empty then throw tError
end tour_xtalk_chat

on tour_answer
   send "tourShotDialog" && quote & "25-answer" & quote to me in 1500 milliseconds
   answer warning "A message from the screenshot tour." & return & "Second line." with "Cancel" and "OK"
end tour_answer

on tour_ask
   send "tourShotDialog" && quote & "26-ask" & quote to me in 1500 milliseconds
   ask question "A question from the screenshot tour:" with "An answer"
end tour_ask

-- Object > Rotate Image (or Rotate Graphic) > By... asks for the angle in
-- a dialog of its own, revRotate. The engine puts a dialog over the middle
-- of the window it is asked from, the menu bar at the top of the screen,
-- and the IDE moves its windows whole onto the screen as they open
-- (revIDEEnsureOnscreen, from the back script's preOpenStack). Up to
-- 0.2.10 this one kept that message to itself and stayed where it was: on
-- Windows with half of its title bar above the screen, in the web IDE with
-- the field for the degrees above the page. And Cancel turned an image by
-- the angle of the time before, which the dialog forgot for graphics only.
-- Here OK with 90 degrees makes a wide picture a tall one, and Cancel then
-- leaves it so. The dialog is looked at and answered from a timer
-- (tourRotateAnswer), which runs in the dialog's own wait. (The web IDE's
-- tour has the same step.)
constant kRotate = "OXT Tour Rotate"
local sRotateSeen

on tour_rotate_by
   local tDefault, tTool, tArea, tPicture, tPixels, tButton, tFails
   put the defaultStack into tDefault
   put the tool into tTool
   put the working screenRect into tArea
   lock messages
   create stack kRotate
   set the rect of stack kRotate to item 1 of tArea + 400, item 2 of tArea + 300, item 1 of tArea + 700, item 2 of tArea + 400
   set the defaultStack to kRotate
   create image "Wide"
   set the rect of image "Wide" to "10,10,50,30"
   put the long id of image "Wide" into tPicture
   repeat 40 * 20 times
      put numToByte(255) & numToByte(200) & numToByte(80) & numToByte(20) after tPixels
   end repeat
   set the imageData of tPicture to tPixels
   unlock messages
   go stack kRotate
   tourWait 300
   choose pointer tool
   put empty into sRotateSeen
   repeat for each item tButton in "OK,Cancel"
      select tPicture
      set the defaultStack to "revMenubar"
      send "tourRotateAnswer" && quote & tButton & quote to me in 700 milliseconds
      revIDEActionRotateImageBy
      put the width of tPicture & "," & the height of tPicture into sRotateSeen[tButton]["picture"]
      tourRecord "INFO rotate-by" && tButton & ": the dialog at" && sRotateSeen[tButton]["rect"] & \
            ", with its frame" && sRotateSeen[tButton]["frame"] & ", screen" && tArea & \
            "; the picture is" && sRotateSeen[tButton]["picture"] && "after it"
   end repeat
   lock messages
   delete stack kRotate
   unlock messages
   choose tTool
   if there is a stack tDefault then set the defaultStack to tDefault

   if sRotateSeen["error"] is not empty then throw sRotateSeen["error"]
   if sRotateSeen["OK"]["mode"] is not 5 then
      put "the dialog was not open as one (mode" && sRotateSeen["OK"]["mode"] & ")" & return after tFails
   end if
   -- (its frame, title bar and all; without a window manager, as on Linux
   -- in CI, the frame is the card alone)
   if item 2 of sRotateSeen["OK"]["frame"] < item 2 of tArea then
      put "the dialog's title bar is above the screen (" & sRotateSeen["OK"]["frame"] & ")" & return after tFails
   end if
   if sRotateSeen["OK"]["picture"] is not "20,40" then
      put "OK did not turn the picture (" & sRotateSeen["OK"]["picture"] & ")" & return after tFails
   end if
   if sRotateSeen["Cancel"]["picture"] is not sRotateSeen["OK"]["picture"] then
      put "Cancel turned the picture (" & sRotateSeen["Cancel"]["picture"] & ")" & return after tFails
   end if
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_rotate_by

-- Looks at the dialog and clicks its button pButton; for OK 90 degrees are
-- typed first and its picture is taken
on tourRotateAnswer pButton
   local tCard, tError
   try
      put the long id of card 1 of stack "revRotate" into tCard
      put the mode of stack "revRotate" into sRotateSeen[pButton]["mode"]
      put the rect of stack "revRotate" into sRotateSeen[pButton]["rect"]
      put the effective rect of stack "revRotate" into sRotateSeen[pButton]["frame"]
      if pButton is "OK" then
         put 90 into field "Rotate" of tCard
         tourShotRect sRotateSeen[pButton]["frame"], "26b-rotate-by"
      end if
      send "mouseUp" to button pButton of tCard
   catch tError
      put tourJoin(tError) into sRotateSeen["error"]
      close stack "revRotate"
   end try
end tourRotateAnswer

-- The icon chooser of the inspector's icon properties, which opens it as
-- a sheet; here a palette, so that the tour need not wait on it. The
-- words of its Image library menu stand out from the menu: OpenXTalk Lite
-- 1.15 saved the menu with black words on 86,84,93, and Windows and Linux
-- draw its box in the theme's colours and its words in the button's, so
-- in the dark appearance "Standard Icons" was black on dark grey
-- (light-icon-chooser-menu.txt). Its words, as far as they reach, differ
-- from the box beyond them, clear of the arrow, by 96 or more: on Linux
-- black on the light box by 246, the theme's light words on the dark one
-- by 174, and black on the dark one by 63.
constant kTourMenuWordsInk = 96

on tour_icon_chooser
   local tMenu, tInk, tError
   palette stack "revIconChooser"
   tourWait 1000
   put the long id of button "library chooser" of card 1 of stack "revIconChooser" into tMenu
   try
      put tourMenuWordsInk(tMenu) into tInk
      tourRecord "INFO icon-chooser: the words of the Image library menu (" & the label of tMenu & \
            ") differ from its box by" && tInk
      if tInk < kTourMenuWordsInk then
         put "the words of the icon chooser's Image library menu (" & the label of tMenu & \
               ") can hardly be seen on it: they differ from its box by" && tInk & \
               ", less than" && kTourMenuWordsInk into tError
      end if
   catch tError
   end try
   tourShotStack "revIconChooser", "27-icon-chooser"
   close stack "revIconChooser"
   if tError is not empty then throw tError
end tour_icon_chooser

-- The most a point of the words of the option menu pMenu differs from its
-- box: its box half way down, between the end of its words and the 24
-- points at its right where an arrow is drawn, and its words from 2 points
-- in, as far as measureText says they reach and 2 more (no further than
-- that box point), 4 points in from its top and bottom
function tourMenuWordsInk pMenu
   local tStack, tDefault, tRect, tTopLeft, tImage, tWords, tEnd, tFace
   put the long owner of pMenu into tStack
   repeat until word 1 of tStack is "stack"
      put the long owner of tStack into tStack
   end repeat
   tourUnlockScreen "menu words"
   put the defaultStack into tDefault
   -- (globalLoc is of the defaultStack's window)
   set the defaultStack to the short name of tStack
   put the rect of pMenu into tRect
   put globalLoc(item 1 to 2 of tRect) into tTopLeft
   put item 1 of tTopLeft, item 2 of tTopLeft, \
         item 1 of tTopLeft + item 3 of tRect - item 1 of tRect, \
         item 2 of tTopLeft + item 4 of tRect - item 2 of tRect into tRect
   put the label of pMenu into tWords
   if tWords is empty then put line 1 of the text of pMenu into tWords
   set the defaultStack to "oxt_ui_tour"
   lock messages
   import snapshot from rect tRect
   put the long id of last image of card 1 of stack "oxt_ui_tour" into tImage
   put the width of tImage into sPixWidth
   put the height of tImage into sPixHeight
   put the imageData of tImage into sPixData
   delete tImage
   unlock messages
   set the defaultStack to tDefault
   if sPixWidth < 1 or the number of bytes of sPixData < sPixWidth * sPixHeight * 4 then
      throw "no pixels for the menu" && the short name of pMenu && "(" & tRect & ")"
   end if
   put min(4 + measureText(tWords, pMenu) + 2, sPixWidth - 24) into tEnd
   put tourLum((tEnd + sPixWidth - 24) div 2, sPixHeight div 2) into tFace
   return tourMaxDiff(2, 4, tEnd, sPixHeight - 4, tFace)
end tourMenuWordsInk

-- macOS: the system switched between light and dark while the IDE runs,
-- as System Settings does it (the global AppleInterfaceStyle written, then
-- AppleInterfaceThemeChangedNotification posted), there and back. Each
-- switch must send systemAppearanceChanged, and the systemAppearance read
-- in its handler must already be the new one: NSUserDefaults' cached copy
-- of the setting once gave the old one, so the IDE stayed on the
-- appearance it left (bwmilby, openxtalk.org p=25665, p=25668). Other
-- platforms: skipped (Linux draws light; Windows is switched through the
-- registry by ui_tour.py only before the start)
-- After each switch a stack with no colours of its own must read and show
-- the Mac's own colours for that appearance (seth's choice 1A of
-- 2026-10-31): the effective backgroundColor and foregroundColor of its
-- card dark and light in the dark, light and dark in the light, and the
-- screen in the card's colour (tourSystemColors). Before, they never
-- changed after a switch, and the dark appearance drew a 61,61,61 the
-- effective backgroundColor did not give (bwmilby, the same posts)
on tour_system_switch
   global gTourSystemSeen
   local tStart, tOther, tTarget, tSeen, tFails, tWaited, tError
   local tArea, tColorsStack, tBacks, tSegments
   if the platform is not "MacOS" then
      tourRecord "INFO system-switch: macOS only"
      exit tour_system_switch
   end if
   put the systemAppearance into tStart
   if tStart is "dark" then put "light" into tOther
   else put "dark" into tOther
   if there is a button "oxtTourSystemWatch" of card 1 of stack "oxt_ui_tour" then \
         delete button "oxtTourSystemWatch" of card 1 of stack "oxt_ui_tour"
   create button "oxtTourSystemWatch" in card 1 of stack "oxt_ui_tour"
   set the script of it to "on systemAppearanceChanged" & return & \
         "global gTourSystemSeen" & return & \
         "put the systemAppearance & comma after gTourSystemSeen" & return & \
         "pass systemAppearanceChanged" & return & "end systemAppearanceChanged"
   insert the script of button "oxtTourSystemWatch" of card 1 of stack "oxt_ui_tour" into front
   put "oxt_system_colors" into tColorsStack
   put line 1 of the working screenRects into tArea
   tourTbMake tColorsStack, item 1 of tArea + 380, item 2 of tArea + 180, empty
   go stack tColorsStack
   tourOnScreen tColorsStack
   try
      -- a widget the IDE made follows the switch as well (2A), at the top
      -- of the card, clear of the point tourSystemColors reads
      put tourSegmentsMake(tColorsStack, "Segments", "10,10,310,50") into tSegments
      repeat for each item tTarget in tOther & comma & tStart
         put empty into gTourSystemSeen
         tourSystemSet tTarget
         put 0 into tWaited
         repeat while gTourSystemSeen is empty and tWaited < 5000
            tourWait 250
            add 250 to tWaited
         end repeat
         -- a second notification for one switch (NSSystemColorsDidChange)
         tourWait 750
         put gTourSystemSeen into tSeen
         if char -1 of tSeen is comma then delete char -1 of tSeen
         tourRecord "INFO system-switch to" && tTarget & ": systemAppearanceChanged with" && \
               quote & tSeen & quote & ", the systemAppearance now" && the systemAppearance
         if tSeen is empty then
            put "no systemAppearanceChanged for the switch to" && tTarget & return after tFails
         else if item 1 of tSeen is not tTarget then
            put "the switch to" && tTarget && "gave systemAppearanceChanged with the systemAppearance" && \
                  item 1 of tSeen & return after tFails
         end if
         if the systemAppearance is not tTarget then
            put "after the switch to" && tTarget && "the systemAppearance is" && the systemAppearance & return after tFails
         end if
         put tourSystemColors(tColorsStack, tTarget) after tFails
         put tourSegmentsCheck(tColorsStack, tSegments, "244,244,244", "64,64,64", \
               "after the switch to" && tTarget && "a segmented control the IDE made") after tFails
         -- the card is the appearance's (tourSystemColors), so the switch
         -- to the dark is checked against the dark colours
         if sSegmentsDark is not (tTarget is "dark") then
            put "after the switch to" && tTarget && "the segmented control was checked against the" && \
                  "other appearance's colours" & return after tFails
         end if
         put the effective backgroundColor of card 1 of stack tColorsStack into tBacks[tTarget]
      end repeat
      if tBacks[tOther] is tBacks[tStart] then
         put "the effective backgroundColor of a card was" && tBacks[tStart] && "in the light and the dark" & return after tFails
      end if
   catch tError
      put tError & return after tFails
   end try
   remove the script of button "oxtTourSystemWatch" of card 1 of stack "oxt_ui_tour" from front
   delete button "oxtTourSystemWatch" of card 1 of stack "oxt_ui_tour"
   lock messages
   if there is a stack tColorsStack then delete stack tColorsStack
   unlock messages
   if tFails is not empty then throw "failed:" && tourJoin(line 1 to -1 of tFails)
end tour_system_switch

-- The Mac's own colours in a stack with none of its own, pStack, after a
-- switch to pAppearance (light or dark): empty if its card's effective
-- backgroundColor is dark in the dark and light in the light, its
-- effective foregroundColor the other way round, the stack's own the
-- card's, and the screen shows the card's backgroundColor (within 8 of
-- each of red, green and blue, for the screen's colour profile) at the
-- card's middle; else a line for each that is not. (1A: before, the dark
-- appearance drew 61,61,61 and the effective colours stayed as they were
-- when the IDE started)
function tourSystemColors pStack, pAppearance
   local tCard, tBack, tFore, tShown, tFails, i
   put the long id of card 1 of stack pStack into tCard
   if the backgroundColor of tCard is not empty or the backgroundColor of stack pStack is not empty \
         or the foregroundColor of stack pStack is not empty then
      return "the stack" && pStack && "has colours of its own" & return
   end if
   put the effective backgroundColor of tCard into tBack
   put the effective foregroundColor of tCard into tFore
   put tourCbPixel(pStack, (item 3 of the rect of stack pStack - item 1 of the rect of stack pStack) div 2) into tShown
   tourRecord "INFO system-switch to" && pAppearance & ": a card's effective backgroundColor" && tBack & \
         ", foregroundColor" && tFore & ", on the screen" && tShown
   if tourSystemLight(tBack) is (pAppearance is "dark") then
      put "in the" && pAppearance && "a card's effective backgroundColor is" && tBack & return after tFails
   end if
   if tourSystemLight(tFore) is not (pAppearance is "dark") then
      put "in the" && pAppearance && "a card's effective foregroundColor is" && tFore & return after tFails
   end if
   if the effective backgroundColor of stack pStack is not tBack then
      put "in the" && pAppearance && "the stack's effective backgroundColor is" && \
            the effective backgroundColor of stack pStack & ", its card's" && tBack & return after tFails
   end if
   if the effective foregroundColor of stack pStack is not tFore then
      put "in the" && pAppearance && "the stack's effective foregroundColor is" && \
            the effective foregroundColor of stack pStack & ", its card's" && tFore & return after tFails
   end if
   if the number of items of tBack is not 3 or the number of items of tShown is not 3 then
      put "in the" && pAppearance && "no colours to compare: the card's" && tBack & ", the screen's" && tShown & return after tFails
   else
      repeat with i = 1 to 3
         if abs(item i of tShown - item i of tBack) > 8 then
            put "in the" && pAppearance && "the screen shows" && tShown && "where a card's effective backgroundColor is" && \
                  tBack & return after tFails
            exit repeat
         end if
      end repeat
   end if
   return tFails
end tourSystemColors

-- Whether the colour pRGB ("r,g,b") is light: the mean of the three 128
-- or more
function tourSystemLight pRGB
   if the number of items of pRGB is not 3 then return empty
   return (item 1 of pRGB + item 2 of pRGB + item 3 of pRGB) / 3 >= 128
end tourSystemLight

-- Sets the Mac to pAppearance (light or dark) as System Settings does.
-- The notification is posted by a small native program that stays alive
-- until it has gone: one posted through osascript (JavaScript for
-- Automation) never reached an observer on a CI Mac, an engine's or a
-- plain Swift program's, while the same post from a Swift program did
-- (probe on macos-15, 15.8.2, 2026-10-31)
command tourSystemSet pAppearance
   local tPoster
   if pAppearance is "dark" then
      get shell("defaults write -g AppleInterfaceStyle Dark")
   else
      get shell("defaults delete -g AppleInterfaceStyle 2>/dev/null; true")
   end if
   put tourThemePoster() into tPoster
   get shell(quote & tPoster & quote & " 2>&1")
   if it is not empty then tourRecord "INFO system-switch poster:" && tourJoin(it)
end tourSystemSet

-- The path of the program that posts AppleInterfaceThemeChangedNotification,
-- compiled with swiftc the first time it is wanted; throws when it cannot
-- be built, so that the step fails rather than checks nothing
local sThemePoster
function tourThemePoster
   local tSource, tBinary, tOut
   if sThemePoster is not empty and there is a file sThemePoster then return sThemePoster
   put specialFolderPath("temporary") & "/oxt_tour_theme_post.swift" into tSource
   put specialFolderPath("temporary") & "/oxt_tour_theme_post" into tBinary
   put "import Foundation" & return & \
         "DistributedNotificationCenter.default().postNotificationName(" & \
         "NSNotification.Name(" & quote & "AppleInterfaceThemeChangedNotification" & quote & ")," & \
         " object: nil, userInfo: nil, deliverImmediately: true)" & return & \
         "RunLoop.main.run(until: Date().addingTimeInterval(0.5))" & return into URL ("file:" & tSource)
   if there is a file tBinary then delete file tBinary
   put shell("xcrun swiftc -O -o " & quote & tBinary & quote && quote & tSource & quote & " 2>&1") into tOut
   if there is not a file tBinary then throw "could not build the theme poster:" && tourJoin(tOut)
   put tBinary into sThemePoster
   return sThemePoster
end tourThemePoster

-- No window of the IDE's is taken for one of the user's stacks. After the
-- tour has opened nearly every window, no stack in memory from the IDE's
-- own folders (Toolset, Plugins) is among the user's stacks as the IDE
-- lists them (revFilterStacksList: the App Browser's list, Standalone
-- Settings', the stacks the IDE hides its own from). On 0.2.7-rc.6.16 it
-- found four: the App Browser (listing itself), the Card Navigator
-- (openxtalk.org p=26111), and the lessons and the guides that Learn and
-- Home read their pages from (userguides, allguides)
on tour_ide_stacks
   local tToolset, tPlugins, tStack, tFile, tWrong, tCount
   put revEnvironmentToolsetPath() & slash into tToolset
   put revEnvironmentPluginsPath() & slash into tPlugins
   put 0 into tCount
   repeat for each line tStack in the mainStacks
      put the effective filename of stack tStack into tFile
      if not (tFile begins with tToolset or tFile begins with tPlugins) then
         next repeat
      end if
      add 1 to tCount
      if tStack is among the lines of revFilterStacksList(tStack) then
         put tStack & " (" & tFile & ")" & return after tWrong
      end if
   end repeat
   tourRecord "INFO ide-stacks" && tCount && "of the IDE's stacks in memory," && \
         the number of lines of tWrong && "listed as the user's"
   if tWrong is not empty then
      replace return with "; " in tWrong
      throw "the IDE lists its own stacks among the user's:" && char 1 to -3 of tWrong
   end if
end tour_ide_stacks

-- The IDE's code font. The IDE loads every font file in its fonts folder
-- as it starts (revIDEInitialiseIDELibrary): Source Code Pro, which the
-- Script Editor shows code in when it is among the fontNames
-- (revseutilities, sePrefGet), and its icon fonts. Up to 0.2.7-rc.6.18
-- on Linux no font a stack loaded was listed or drawn: each load made a
-- fontconfig configuration of that one file, and Pango kept the one it
-- first used (engine/src/lnxdc.cpp, libgraphics/src/lnxtext.cpp); on
-- Windows the collection of loaded fonts could be an old one: DirectWrite
-- keeps each collection under the bytes of its key, which was the address
-- of the list of files, so a new list at an old list's address was given
-- the old list's fonts (libgraphics/src/directwrite-skia.cpp). The step
-- reads Source Code Pro among the fontNames and measures ten i and ten M
-- in it, plain and bold: alike only in a monospaced face, so only when
-- Source Code Pro is what measures them, and unlike in the fallback face
-- (a font that is not there), which shows the probe can tell. Then it
-- loads and unloads two font files from the repository (OXT_TOUR_FONT_FILES)
-- three times over, reading after each step that each loaded file added a
-- family to the fontNames, that an unloaded one took its family away, and
-- that every font listed before stayed, and measures Source Code Pro again.
constant kCodeFontStack = "OXT Tour Code Font"
constant kCodeFontNone = "OXT Tour No Such Font"

-- "<ten i>,<ten M>" in pFont, pStyle, in the field of kCodeFontStack
function tourCodeWidths pFont, pStyle
   set the textFont of field "Code" of stack kCodeFontStack to pFont
   set the textStyle of field "Code" of stack kCodeFontStack to pStyle
   return the formattedWidth of line 1 of field "Code" of stack kCodeFontStack & comma & \
         the formattedWidth of line 2 of field "Code" of stack kCodeFontStack
end tourCodeWidths

-- Each line of pAfter that is not a line of pBefore
function tourCodeAdded pBefore, pAfter
   local tLine, tAdded
   repeat for each line tLine in pAfter
      if tLine is not among the lines of pBefore then
         put tLine & return after tAdded
      end if
   end repeat
   delete the last char of tAdded
   return tAdded
end tourCodeAdded

-- Throws unless Source Code Pro measures as a monospaced face, plain and
-- bold, and the fallback face does not
command tourCodeMeasure pWhen
   local tPlain, tBold, tNone
   put tourCodeWidths("Source Code Pro", "plain") into tPlain
   put tourCodeWidths("Source Code Pro", "bold") into tBold
   put tourCodeWidths(kCodeFontNone, "plain") into tNone
   tourRecord "INFO code-font:" && pWhen & ": ten i and ten M in Source Code Pro" && tPlain & \
         ", bold" && tBold & "; in the fallback face" && tNone
   if item 1 of tNone is item 2 of tNone then
      throw "the fallback face measures ten i as ten M (" & tNone & "): the step cannot tell a monospaced face"
   end if
   if item 1 of tPlain is not item 2 of tPlain or item 1 of tBold is not item 2 of tBold then
      throw pWhen & ", Source Code Pro is not what measures its text: ten i and ten M are" && tPlain & \
            ", bold" && tBold
   end if
end tourCodeMeasure

-- The IDE's Source Code Pro files other than its regular, italic, bold
-- and bold italic ones (Light, Medium, Semibold and the rest), one path
-- a line
function tourCodeOtherFaces
   local tFolder, tFile, tFaces
   put revIDESpecialFolderPath("fonts") into tFolder
   repeat for each line tFile in files(tFolder)
      if tFile begins with "SourceCodePro-" and tFile ends with ".ttf" and \
            tFile is not among the items of "SourceCodePro-Regular.ttf,SourceCodePro-It.ttf,SourceCodePro-Bold.ttf,SourceCodePro-BoldIt.ttf" then
         put tFolder & slash & tFile & return after tFaces
      end if
   end repeat
   delete the last char of tFaces
   return tFaces
end tourCodeOtherFaces

-- The field of kCodeFontStack in Source Code Pro, pStyle: "<ink>,<PNG>",
-- the ink being how far its points are from the colour of the point at
-- 4,4 (inside the border, above the text), added up
function tourCodeShot pStyle
   local tData, tPixels, tIndex, tR, tG, tB, tInk
   set the textFont of field "Code" of stack kCodeFontStack to "Source Code Pro"
   set the textStyle of field "Code" of stack kCodeFontStack to pStyle
   export snapshot from field "Code" of stack kCodeFontStack to tData as PNG
   set the text of image "Ink" of stack kCodeFontStack to tData
   put the imageData of image "Ink" of stack kCodeFontStack into tPixels
   put (3 * the width of image "Ink" of stack kCodeFontStack + 3) * 4 into tIndex
   put byteToNum(byte tIndex + 2 of tPixels) into tR
   put byteToNum(byte tIndex + 3 of tPixels) into tG
   put byteToNum(byte tIndex + 4 of tPixels) into tB
   put 0 into tInk
   repeat with tIndex = 1 to the number of bytes of tPixels - 3 step 4
      add abs(byteToNum(byte tIndex + 1 of tPixels) - tR) + abs(byteToNum(byte tIndex + 2 of tPixels) - tG) + \
            abs(byteToNum(byte tIndex + 3 of tPixels) - tB) to tInk
   end repeat
   return tInk & comma & tData
end tourCodeShot

-- Up to 0.2.7 on Windows, plain text asked DirectWrite for weight 500 (the
-- engine's plain weight is FW_MEDIUM in its LOGFONT, engine/src/w32flst.cpp),
-- so once the IDE had loaded Source Code Pro Medium, plain code was drawn
-- in that heavier face (libgraphics/src/directwrite-skia.cpp). Plain and
-- bold Source Code Pro are drawn the same, point for point, with the IDE's
-- other ten faces loaded as with only its four: those ten are unloaded,
-- the field is drawn again, and they are loaded again, all of them, so the
-- IDE keeps every face. Empty, or what differed
function tourCodeWeight
   local tOthers, tFile, tStyle, tAll, tFour, tUnloaded, tProblem, tError
   put tourCodeOtherFaces() into tOthers
   if the number of lines of tOthers is not 10 then
      return "the IDE's fonts folder has" && the number of lines of tOthers && \
            "Source Code Pro files besides its regular, italic, bold and bold italic, not 10"
   end if
   repeat for each item tStyle in "plain,bold"
      put tourCodeShot(tStyle) into tAll[tStyle]
   end repeat
   try
      repeat for each line tFile in tOthers
         stop using font file tFile
         if the result is not empty then throw tFile && "did not unload:" && the result
         put tFile & return after tUnloaded
      end repeat
      repeat for each item tStyle in "plain,bold"
         put tourCodeShot(tStyle) into tFour[tStyle]
      end repeat
   catch tError
      put tError & return after tProblem
   end try
   repeat for each line tFile in tUnloaded
      start using font file tFile
      if the result is not empty then
         put tFile && "did not load again:" && the result & return after tProblem
      end if
   end repeat
   if tProblem is not empty then return char 1 to -2 of tProblem
   repeat for each item tStyle in "plain,bold"
      tourRecord "INFO code-font:" && tStyle && "Source Code Pro's ink with all fourteen faces loaded" && \
            item 1 of tAll[tStyle] & ", with only the four" && item 1 of tFour[tStyle]
      if tAll[tStyle] is not tFour[tStyle] then
         put tStyle && "Source Code Pro is drawn in another face when the IDE's other faces are loaded (ink" && \
               item 1 of tAll[tStyle] && "with them," && item 1 of tFour[tStyle] && "without)" & return after tProblem
      end if
   end repeat
   if the number of lines of tourCodeOtherFaces() is not 10 then
      put "the IDE's fonts folder lost Source Code Pro files" & return after tProblem
   end if
   delete the last char of tProblem
   return tProblem
end tourCodeWeight

on tour_code_font
   local tDefault, tFiles, tBefore, tNow, tGone, tRound, tFile, tIndex, tFamily, tFails, tError, tWeight
   if "Source Code Pro" is not among the lines of the fontNames then
      throw "Source Code Pro, the IDE's code font, is not among the fontNames"
   end if
   put the defaultStack into tDefault
   lock messages
   if there is a stack kCodeFontStack then delete stack kCodeFontStack
   create stack kCodeFontStack
   set the rect of it to "240,160,640,280"
   set the defaultStack to kCodeFontStack
   create field "Code"
   set the rect of it to "20,20,380,100"
   set the dontWrap of it to true
   set the textSize of it to 13
   set the text of it to "iiiiiiiiii" & return & "MMMMMMMMMM"
   -- where tourCodeShot reads the field's points
   create image "Ink"
   hide it
   unlock messages
   set the defaultStack to tDefault
   try
      tourCodeMeasure "as the IDE starts"
      set the textFont of field "Code" of stack kCodeFontStack to "Source Code Pro"
      set the textStyle of field "Code" of stack kCodeFontStack to "plain"
      go stack kCodeFontStack
      tourWait 300
      tourShotStack kCodeFontStack, "98-code-font"
      put tourCodeWeight() into tWeight

      put $OXT_TOUR_FONT_FILES into tFiles
      replace "|" with return in tFiles
      if the number of lines of tFiles is not 2 then
         throw "OXT_TOUR_FONT_FILES names" && the number of lines of tFiles && "font files, not 2"
      end if
      repeat for each line tFile in tFiles
         if there is not a file tFile then
            throw "no font file at" && quote & tFile & quote && "(OXT_TOUR_FONT_FILES)"
         end if
      end repeat
      repeat with tRound = 1 to 3
         -- each file loaded adds a family, and every font listed stays
         put the fontNames into tBefore
         repeat with tIndex = 1 to 2
            put line tIndex of tFiles into tFile
            start using font file tFile
            if the result is not empty then
               throw "round" && tRound & ":" && tFile && "did not load:" && the result
            end if
            put the fontNames into tNow
            put tourCodeAdded(tNow, tBefore) into tGone
            if tGone is not empty then
               put "round" && tRound & ", loading" && tFile && "took away" && tourJoin(tGone) & return after tFails
            end if
            put tourCodeAdded(tBefore, tNow) into tFamily[tIndex]
            if tFamily[tIndex] is empty then
               put "round" && tRound & ":" && tFile && "loaded and added no family to the fontNames" & \
                     return after tFails
            end if
            put tNow into tBefore
         end repeat
         tourRecord "INFO code-font: round" && tRound & ", loaded" && tourJoin(tFamily[1]) && "and" && tourJoin(tFamily[2])
         -- each file unloaded takes its family away, and every other font stays
         repeat with tIndex = 1 to 2
            put line tIndex of tFiles into tFile
            stop using font file tFile
            if the result is not empty then
               throw "round" && tRound & ":" && tFile && "did not unload:" && the result
            end if
            put the fontNames into tNow
            put tourCodeAdded(tNow, tBefore) into tGone
            if tGone is not tFamily[tIndex] then
               put "round" && tRound & ", unloading" && tFile && "took away" && \
                     quote & tourJoin(tGone) & quote && "and not just" && quote & tourJoin(tFamily[tIndex]) & quote & \
                     return after tFails
            end if
            if tourCodeAdded(tBefore, tNow) is not empty then
               put "round" && tRound & ", unloading" && tFile && "added" && \
                     tourJoin(tourCodeAdded(tBefore, tNow)) & return after tFails
            end if
            put tNow into tBefore
         end repeat
         if "Source Code Pro" is not among the lines of the fontNames then
            put "round" && tRound & ": Source Code Pro is no longer among the fontNames" & return after tFails
         end if
      end repeat
      try
         tourCodeMeasure "after the font files were loaded and unloaded three times"
      catch tError
         put tError & return after tFails
      end try
   catch tError
      delete stack kCodeFontStack
      throw tError
   end try
   delete stack kCodeFontStack
   if tFails is not empty then
      throw "the fonts loaded are not the fonts listed:" && tourJoin(char 1 to -2 of tFails)
   end if
   if tWeight is not empty then
      throw "the code font's weight:" && tourJoin(tWeight)
   end if
end tour_code_font

-- Minimizing the IDE's menu bar hides every other window (its
-- iconifyStack), and restoring it shows them again (unIconifyStack):
-- the Tools palette, the Property Inspector and the user's stacks, but
-- not a window that was hidden already. OpenXTalk Lite 1.15 left out the
-- line that kept the list of what to show, so nothing came back
-- (LittleNemo, openxtalk.org p=27793). A second unIconifyStack, as
-- mbCheckMacUp sends after a drag, shows nothing the user hid since.
-- The handlers are sent as the engine sends them when the window is
-- minimized and restored, so that no window manager is needed. On a Mac
-- too since the menu bar is minimized there as everywhere (p=27815).
-- the stacks of pList that are shown, as one line
private function __tourShownOf pList
   local tShown
   repeat for each line tStack in pList
      if there is a stack tStack and the visible of stack tStack then put tStack & "," after tShown
   end repeat
   if tShown is empty then return "none"
   return char 1 to -2 of tShown
end __tourShownOf

on tour_minimize_restore
   local tPI, tShown, tHidden, tStack, tBad
   put tourInspect(tourSample("Push")) into tPI
   put "revTools" & return & tPI & return & kSample into tShown
   put "oxt_ui_tour" into tHidden
   repeat for each line tStack in tShown
      if not the visible of stack tStack then throw tStack && "is not shown before the menu bar is minimized"
   end repeat
   if the visible of stack tHidden then throw tHidden && "is shown before the menu bar is minimized"
   send "iconifyStack" to stack "revMenuBar"
   -- when each window came back, if one does (a Mac shows one that
   -- iconifyStack hid; nobody here has a Mac to see it on)
   local tTimeline, tSeen, tTick
   put "0 ms:" && __tourShownOf(tShown) into tTimeline
   put __tourShownOf(tShown) into tSeen
   repeat with tTick = 1 to 10
      wait 50 milliseconds with messages
      if __tourShownOf(tShown) is not tSeen then
         put __tourShownOf(tShown) into tSeen
         put " | about" && (tTick * 50) && "ms:" && tSeen && "(pending:" && tourJoin(the pendingMessages) & ")" after tTimeline
      end if
   end repeat
   repeat for each line tStack in tShown
      if the visible of stack tStack then put tStack & return after tBad
   end repeat
   -- the menu bar itself stays minimized, on a Mac too: OpenXTalk Lite
   -- un-minimized it there at once, and nothing brought the other windows
   -- back (bwmilby, openxtalk.org p=27815)
   if not the iconic of stack "revMenuBar" then put "revMenuBar (not minimized)" & return after tBad
   if tBad is not empty then
      -- what was shown, and by what, for a run on a machine nobody here has
      tourRecord "INFO minimize-restore: the menu bar iconic" && the iconic of stack "revMenuBar" \
            & ", mode" && the mode of stack "revMenuBar" & ", the topStack" && the short name of the topStack \
            & ", the defaultStack" && the defaultStack & ", the pending messages:" && tourJoin(the pendingMessages)
      repeat for each line tStack in tShown
         tourRecord "INFO minimize-restore:" && tStack && "visible" && the visible of stack tStack \
               && "mode" && the mode of stack tStack && "AlreadyHidden" \
               && revMetaDataGet(the name of stack tStack, "general", "AlreadyHidden")
      end repeat
      tourRecord "INFO minimize-restore: shown after iconifyStack," && tTimeline
      tourRecord "INFO minimize-restore: the list to show again:" && tourJoin(the cREVMaxList of stack "revMenuBar")
      send "unIconifyStack" to stack "revMenuBar"
      tourCloseInspectors
      throw "minimizing the menu bar left shown:" && tourJoin(line 1 to -1 of tBad)
   end if
   send "unIconifyStack" to stack "revMenuBar"
   wait 500 milliseconds with messages
   repeat for each line tStack in tShown
      if not the visible of stack tStack then put tStack & return after tBad
   end repeat
   if the visible of stack tHidden then put tHidden && "(hidden before)" & return after tBad
   repeat for each line tStack in tShown
      if not the visible of stack tStack then show stack tStack
   end repeat
   if tBad is not empty then
      tourCloseInspectors
      throw "restoring the menu bar left these wrong:" && tourJoin(line 1 to -1 of tBad)
   end if
   tourRecord "INFO minimize-restore: hidden and shown again:" && tourJoin(tShown)
   -- after a restore the list is spent: a stack hidden since stays hidden
   hide stack kSample
   send "unIconifyStack" to stack "revMenuBar"
   wait 200 milliseconds with messages
   local tShownAgain
   put the visible of stack kSample into tShownAgain
   show stack kSample
   if tShownAgain then
      tourCloseInspectors
      throw "a second unIconifyStack showed again a stack hidden after the restore"
   end if
   -- a window manager that hands the focus to another of the IDE's windows
   -- once the menu bar is minimized (labwc, the Raspberry Pi's) sends a
   -- resumeStack, and the IDE's resumeStack (mbFixUpRestoreState) showed
   -- the Tools palette and the Inspector again at once (LittleNemo's video,
   -- p=27793): they must stay hidden until the menu bar is restored
   send "iconifyStack" to stack "revMenuBar"
   wait 500 milliseconds with messages
   send "resumeStack" to this card of stack kSample
   wait 500 milliseconds with messages
   repeat for each line tStack in tShown
      if the visible of stack tStack then put tStack & return after tBad
   end repeat
   send "unIconifyStack" to stack "revMenuBar"
   wait 500 milliseconds with messages
   repeat for each line tStack in tShown
      if not the visible of stack tStack then show stack tStack
   end repeat
   if tBad is not empty then
      tourCloseInspectors
      throw "a resumeStack while the menu bar was minimized showed again:" && tourJoin(line 1 to -1 of tBad)
   end if
   -- a menu item chosen while the IDE is minimized brings it back first,
   -- as the Mac's Hide does: on a Mac the menu bar stays at the top of the
   -- screen, and its items worked on windows that stayed hidden (bwmilby,
   -- openxtalk.org p=27851). The item is one the Help menu does not have,
   -- so it does nothing else
   send "iconifyStack" to stack "revMenuBar"
   wait 500 milliseconds with messages
   send "menuPick" && quote & "OXT tour: no such item" & quote to button "Help" of group "revMenuBar" of stack "revMenuBar"
   wait 500 milliseconds with messages
   if the iconic of stack "revMenuBar" then put "revMenuBar (still minimized)" & return after tBad
   repeat for each line tStack in tShown
      if not the visible of stack tStack then put tStack & return after tBad
   end repeat
   if the visible of stack tHidden then put tHidden && "(hidden before)" & return after tBad
   if the iconic of stack "revMenuBar" then send "unIconifyStack" to stack "revMenuBar"
   repeat for each line tStack in tShown
      if not the visible of stack tStack then show stack tStack
   end repeat
   if tBad is not empty then
      tourCloseInspectors
      throw "a menu item chosen while the menu bar was minimized left these wrong:" && tourJoin(line 1 to -1 of tBad)
   end if
   tourRecord "INFO minimize-restore: a menu item brought the IDE back"
   tourCloseInspectors
end tour_minimize_restore

-- What a function gives its caller, and the result a command leaves, stay
-- what they were whatever runs while the screen is updated. On a Mac a
-- window update lets the system in for a moment (the run loop in
-- OXTMacPlatformWindow::DoUpdate, engine/src/mac-window.mm), and a handler
-- that ran there emptied the result. Since 0.2.4 an update can wait for a
-- later statement (OXTRedrawIsScreenUpdateDue, engine/src/redraw.cpp), so it
-- could come after a return and before the caller had the value: the step
-- minimize-restore once stopped on "invalid_type: general", because the
-- list of the IDE's metadata types had come back empty while the menu bar
-- was being restored, and the windows it shows took the focus in turn.
--
-- So here a window is minimized and restored by a script that waits for
-- nothing and calls a function at once, again and again, and then the same
-- with a command. What it changed in another window just before each call
-- has to wait for its turn (the first few changes after a wait are shown at
-- once, so there are more), and the return works for about as long as an
-- update is ever put off, so that the update comes in the return. macOS
-- moves the focus from one window to the other in one of the first updates,
-- most often in the second call's, and the windows' suspendStack and
-- resumeStack run there. The INFO lines say so: where the first of them did
-- not come in a return, there was nothing to catch. Without what
-- OXTRedrawKeepResult does, OXT-Beyond 0.2.10 lost the value every time it
-- did. The Mac alone: elsewhere an update lets nothing in
constant kKeptWindow = "oxt_result_kept"
constant kKeptScreen = "oxt_result_kept_screen"

on tour_result_kept
   global gTourKeptRan
   local tArea, tDefault, tScript, tMessage, tBytes, tKind, tIconic, tStarted, tCalls, tChange, tKept, tLost, tSaid, tFails, tError
   if the platform is not "MacOS" then
      tourRecord "INFO result-kept: the Mac only"
      exit tour_result_kept
   end if
   -- both windows note the first message that comes, and what was running
   repeat for each item tMessage in "suspendStack,resumeStack,focusIn,focusOut,iconifyStack,unIconifyStack"
      put "on" && tMessage & return & "global gTourKeptRan" & return & \
            "if gTourKeptRan is empty then put" && quote & tMessage & quote && \
            "& return & the executionContexts into gTourKeptRan" & return & \
            "pass" && tMessage & return & "end" && tMessage & return after tScript
   end repeat
   put line 1 of the working screenRects into tArea
   -- the window that is minimized, and the one whose field changes
   tourTbMake kKeptWindow, item 1 of tArea + 360, item 2 of tArea + 100, tScript
   tourTbMake kKeptScreen, item 1 of tArea + 360, item 2 of tArea + 360, tScript
   put the defaultStack into tDefault
   lock messages
   set the defaultStack to kKeptScreen
   create field "Count"
   set the rect of field "Count" to "20,20,300,60"
   set the defaultStack to tDefault
   unlock messages
   try
      go stack kKeptScreen
      go stack kKeptWindow
      put tourKeptBytes() into tBytes
      repeat for each item tKind in "function,command"
         repeat for each item tIconic in "true,false"
            tourWait 1000
            -- with the screen locked there is no update to come in a return
            tourUnlockScreen "result-kept"
            put empty into gTourKeptRan
            put 0 into tCalls
            put 0 into tLost
            put the milliseconds into tStarted
            -- no wait in here: a wait lets the messages in as well
            repeat while gTourKeptRan is empty and the milliseconds - tStarted < 4000
               add 1 to tCalls
               repeat with tChange = 1 to 6
                  set the text of field "Count" of stack kKeptScreen to tKind && tCalls && tChange
               end repeat
               if tCalls is 1 then set the iconic of stack kKeptWindow to tIconic
               if tKind is "function" then
                  put tourKeptValue(tBytes) into tKept
               else
                  tourKeptCommand tBytes
                  put the result into tKept
               end if
               if tKept is not "kept" then add 1 to tLost
            end repeat
            if tIconic then put "minimized" into tSaid
            else put "restored" into tSaid
            put ", the" && tKind & ": lost in" && tLost && "of" && tCalls && "calls," && \
                  tourKeptWhen(gTourKeptRan) & "," && the milliseconds - tStarted && "ms" after tSaid
            tourRecord "INFO result-kept:" && tSaid
            if tLost > 0 then put tSaid & return after tFails
         end repeat
      end repeat
   catch tError
      put tError & return after tFails
   end try
   lock messages
   if there is a stack kKeptWindow then delete stack kKeptWindow
   if there is a stack kKeptScreen then delete stack kKeptScreen
   unlock messages
   if tFails is not empty then throw "what a return gave was gone while a window was" && tourJoin(line 1 to -1 of tFails)
end tour_result_kept

-- "kept", from a return that works for a fifth of a second and more, with
-- the bytes of tourKeptBytes: a function's value, and a command's result
function tourKeptValue pBytes
   return char 1 to 4 of ("kept" & md5Digest(pBytes) & md5Digest(pBytes) & md5Digest(pBytes))
end tourKeptValue

command tourKeptCommand pBytes
   return char 1 to 4 of ("kept" & md5Digest(pBytes) & md5Digest(pBytes) & md5Digest(pBytes))
end tourKeptCommand

-- As many bytes as md5Digest works on for a tenth of a second, the first
-- time it is given them
function tourKeptBytes
   local tBytes, tStarted, tDigest
   put format("%1048576s", "x") into tBytes
   repeat 7 times
      put the milliseconds into tStarted
      put md5Digest(tBytes) into tDigest
      if the milliseconds - tStarted >= 100 then exit repeat
      put tBytes after tBytes
   end repeat
   return tBytes
end tourKeptBytes

-- When the first message came, from what its handler noted: its name, and
-- the executionContexts. These have a line for each handler that was
-- calling another, and one for the noting handler; so the last but one is
-- the step's own where the message came in a handler the step was calling
function tourKeptWhen pRan
   if pRan is empty then return "no message came"
   if line -2 of pRan contains ",tour_result_kept," then return line 1 of pRan && "came in the return"
   return line 1 of pRan && "came outside the return"
end tourKeptWhen

on tour_screen_end
   tourShotScreen "99-screen-end"
end tour_screen_end

-- The Mac's default buttons with the IDE in the background (Skids,
-- openxtalk.org p=26152). While the app is active a default button wears
-- the accent colour and a white label; in the background the Mac draws it
-- plain (engine/src/buttondraw.cpp, drawstandardbutton:
-- WTHEME_STATE_SUPPRESSDEFAULT), and the label of one with no text colour
-- of its own stayed white on it: after a script launched another app,
-- every default button was white on white. The step brings another app to
-- the front (launch, as the report's script launched its app) and waits
-- for the default button's face to turn grey, which says the IDE is in
-- the background (red, green and blue within 24 of each other; the accent
-- colour is far from grey); then it reads a snapshot of the button at the
-- usual height (21 points, which the engine's first rule paints white
-- while active) and taller (26, which only its second rule does), and
-- of an ordinary button beside it with the same label: the label's
-- colour farthest from the face must be 200 or more from it (red, green
-- and blue added; a white label on a white face is under 30). Where the
-- ordinary button's own label is under 230 from its face in the same
-- snapshot, the default button's needs to be no more than 30 nearer to
-- its face than that one's: what the step holds is that in the
-- background a default button's label is as easy to see as any other
-- button's. (The dark appearance: on the screen a button is a dark grey
-- with a light label, but a snapshot of a button alone draws its face
-- white, opaque: rc.6.17 and rc.6.18 read it so, and #420's run on Apple
-- silicon read 255,255,255 at alpha 255 in the snapshot where the screen
-- showed 91,91,91 on a card of 37,37,37. So the snapshot of a themed
-- button is drawn in the light appearance, which is not what the screen
-- shows; #420's first try, an engine change drawing it in its window's
-- appearance, read white too and was taken out. That is queued for after
-- the GM, and the step records it. The snapshot's pixels are measured
-- over the card's colour on the screen by their alphaData, as they would
-- show on the card. In the dark appearance the ordinary button's face
-- must be dark on the screen, no channel of it 160 or more.)
-- It is the tour's last step, since it leaves the IDE in the
-- background. The Mac only: elsewhere a default button has no accent
-- colour.
on tour_background_default
   local tDefault, tFace, tTries, tHeight, tMeasure, tPlain, tNeed, tFails, tError, tCard, tRaw, tScreen
   if the platform is not "MacOS" then
      tourRecord "INFO background-default: the Mac only"
      exit tour_background_default
   end if
   put the defaultStack into tDefault
   lock messages
   if there is a stack kBackground then delete stack kBackground
   create stack kBackground
   set the rect of it to "240,160,480,280"
   set the defaultStack to kBackground
   create button "OK"
   set the rect of it to "60,40,180,61"
   set the default of it to true
   create button "Plain"
   set the label of it to "OK"
   set the rect of it to "60,80,180,101"
   create graphic "Mark"
   set the style of it to "rectangle"
   set the opaque of it to true
   set the lineSize of it to 0
   set the backgroundColor of it to kBgMark
   set the rect of it to "200,48,224,72"
   unlock messages
   set the defaultStack to tDefault
   go stack kBackground
   tourWait 800
   put tourBgFace("OK") into tFace
   tourRecord "INFO background-default: the default button's face with the IDE in front" && tFace
   try
      launch tourInactiveApp()
      tourRecord "INFO background-default: launched the tour's app with no window (" & the result & ")"
   catch tError
      tourInactiveQuit
      delete stack kBackground
      throw tError
   end try
   repeat with tTries = 1 to 40
      tourWait 250
      put tourBgFace("OK") into tFace
      if tourBgGrey(tFace) then exit repeat
   end repeat
   if not tourBgGrey(tFace) then
      tourInactiveQuit
      delete stack kBackground
      throw "the IDE could not be put in the background: the default button's face is still" && tFace
   end if
   tourRecord "INFO background-default: the IDE is in the background after" && tTries * 250 && "ms (the face" && tFace & ")"
   tourShotStack kBackground, "99b-background-default"
   try
      tourBgShown
   catch tError
      tourInactiveQuit
      delete stack kBackground
      throw tError
   end try
   -- the card's colour on the screen, beside the buttons, which a pixel
   -- of a snapshot that is not opaque lets show through
   put tourBgScreenAt("30,50") into tCard
   tourRecord "INFO background-default: the card on the screen" && tCard
   repeat for each item tHeight in "21,26"
      set the rect of button "OK" of stack kBackground to "60,40,180," & (40 + tHeight)
      set the rect of button "Plain" of stack kBackground to "60,80,180," & (80 + tHeight)
      put tourBgLabel("OK", tCard) into tMeasure
      put tourBgLabel("Plain", tCard) into tPlain
      -- the ordinary button's face in its snapshot as it is (colour, then
      -- alpha) and on the screen, where the step's stack is drawn now
      put tourBgRawAt(sPixWidth div 6, sPixHeight div 2) into tRaw
      tourWait 300
      put tourBgScreenAt("80," & (80 + tHeight div 2)) into tScreen
      tourRecord "INFO background-default: a default button" && tHeight && "points high: the face" && \
            (item 1 to 3 of tMeasure) & ", the label's colour farthest from it" && (item 4 of tMeasure) && \
            "apart; an ordinary button: the face" && (item 1 to 3 of tPlain) & "," && (item 4 of tPlain) && \
            "apart (in its snapshot" && (item 1 to 3 of tRaw) && "at alpha" && (item 4 of tRaw) & "; on the screen" && tScreen & ")"
      if $OXT_TOUR_APPEARANCE is "dark" and max(item 1 of tScreen, item 2 of tScreen, item 3 of tScreen) >= 160 then
         put "in the dark appearance an ordinary button" && tHeight && "points high was drawn on the screen with a light face (" & \
               tScreen && "on the card" && tCard & "; in its snapshot" && (item 1 to 3 of tRaw) && \
               "at alpha" && (item 4 of tRaw) & "), not the dark appearance's" & return after tFails
      else if $OXT_TOUR_APPEARANCE is "dark" and max(item 1 of tPlain, item 2 of tPlain, item 3 of tPlain) >= 160 then
         -- the snapshot of a button alone, as it shows on the card, must
         -- be dark as the screen is: the theme drew it in the light
         -- appearance (an opaque white face under a light label) until
         -- 0.2.8 (mac-theme-draw.mm, OXTMacThemeDrawTurned)
         put "in the dark appearance the snapshot of an ordinary button" && tHeight && \
               "points high has a light face as it shows on the card (" & (item 1 to 3 of tPlain) & "; raw" && \
               (item 1 to 3 of tRaw) && "at alpha" && (item 4 of tRaw) & ") where the screen shows" && tScreen & return after tFails
      end if
      put min(200, item 4 of tPlain - 30) into tNeed
      if item 4 of tMeasure < tNeed then
         put "a default button" && tHeight && "points high has a label that cannot be seen in the background (" & \
               (item 4 of tMeasure) && "apart from its face" && (item 1 to 3 of tMeasure) & "; an ordinary button's" && \
               (item 4 of tPlain) && "apart from its face" && (item 1 to 3 of tPlain) & ")" & return after tFails
      end if
   end repeat
   tourInactiveQuit
   delete stack kBackground
   if tFails is not empty then throw tourJoin(line 1 to -1 of tFails)
end tour_background_default

-- The screen shows the stack kBackground: the colour on the screen at its
-- mark is the mark's (within 90, red, green and blue added); otherwise
-- another window covers the stack, and this throws
command tourBgShown
   local tDefault, tLoc, tImage, tRGB, tApart
   put the defaultStack into tDefault
   set the defaultStack to kBackground
   put globalLoc(the loc of graphic "Mark" of stack kBackground) into tLoc
   set the defaultStack to "oxt_ui_tour"
   lock messages
   import snapshot from rect ((item 1 of tLoc - 4) & comma & (item 2 of tLoc - 4) & comma & \
         (item 1 of tLoc + 4) & comma & (item 2 of tLoc + 4))
   put the long id of last image of card 1 of stack "oxt_ui_tour" into tImage
   put the width of tImage into sPixWidth
   put the height of tImage into sPixHeight
   put the imageData of tImage into sPixData
   delete tImage
   unlock messages
   set the defaultStack to tDefault
   put tourRgbAt(sPixWidth div 2, sPixHeight div 2) into tRGB
   put abs(item 1 of tRGB - item 1 of kBgMark) + abs(item 2 of tRGB - item 2 of kBgMark) + \
         abs(item 3 of tRGB - item 3 of kBgMark) into tApart
   tourRecord "INFO background-default: on the screen at the stack's mark" && tRGB && "(" & tApart && "from the mark's" && kBgMark & ")"
   if tApart > 90 then
      throw "something covers the stack in the background shot: the screen shows" && tRGB && \
            "where its mark of" && kBgMark && "is (" & tLoc & ")"
   end if
end tourBgShown

-- An app of the tour's own with no window, which the background step
-- launches to put the IDE in the background: macOS makes the app it
-- launches the active one, and this one shows nothing over the IDE's
-- windows. It quits after two minutes, or when tourInactiveQuit ends it.
-- Compiled with swiftc into a bundle the first time it is wanted, as the
-- theme poster is; throws when it cannot be built, so that the step fails
-- rather than checks nothing
local sInactiveApp
function tourInactiveApp
   local tSource, tApp, tOut
   if sInactiveApp is not empty and there is a folder sInactiveApp then return sInactiveApp
   put specialFolderPath("temporary") & "/oxt_tour_inactive.swift" into tSource
   put specialFolderPath("temporary") & "/OXTTourInactive.app" into tApp
   put "import AppKit" & return & \
         "let app = NSApplication.shared" & return & \
         "app.setActivationPolicy(.regular)" & return & \
         "Timer.scheduledTimer(withTimeInterval: 120, repeats: false) { _ in exit(0) }" & return & \
         "app.run()" & return into URL ("file:" & tSource)
   get shell("rm -rf " & quote & tApp & quote & "; mkdir -p " & quote & tApp & "/Contents/MacOS" & quote)
   put "<?xml version='1.0' encoding='UTF-8'?>" & return & "<plist version='1.0'><dict>" & return & \
         "<key>CFBundleExecutable</key><string>OXTTourInactive</string>" & return & \
         "<key>CFBundleIdentifier</key><string>org.openxtalk.tour.inactive</string>" & return & \
         "<key>CFBundleName</key><string>OXT Tour Inactive</string>" & return & \
         "<key>CFBundlePackageType</key><string>APPL</string>" & return & \
         "</dict></plist>" & return into URL ("file:" & tApp & "/Contents/Info.plist")
   put shell("xcrun swiftc -O -o " & quote & tApp & "/Contents/MacOS/OXTTourInactive" & quote && \
         quote & tSource & quote & " 2>&1") into tOut
   if there is not a file (tApp & "/Contents/MacOS/OXTTourInactive") then
      throw "could not build the app with no window:" && tourJoin(tOut)
   end if
   put tApp into sInactiveApp
   return sInactiveApp
end tourInactiveApp

-- The app with no window ends, if it runs
command tourInactiveQuit
   get shell("pkill -x OXTTourInactive 2>/dev/null; true")
end tourInactiveQuit

-- The snapshot of the button pButton of the stack kBackground, as it is
-- drawn now, in sPixWidth, sPixHeight and sPixData, and its alphaData in
-- sBgAlpha (a byte a pixel)
local sBgAlpha
command tourBgGrab pButton
   local tDefault, tImage
   put the defaultStack into tDefault
   set the defaultStack to "oxt_ui_tour"
   lock messages
   import snapshot from button pButton of stack kBackground
   put the long id of last image of card 1 of stack "oxt_ui_tour" into tImage
   put the width of tImage into sPixWidth
   put the height of tImage into sPixHeight
   put the imageData of tImage into sPixData
   put the alphaData of tImage into sBgAlpha
   delete tImage
   unlock messages
   set the defaultStack to tDefault
   if sPixWidth < 1 or the number of bytes of sPixData < sPixWidth * sPixHeight * 4 then throw "no pixels for the button" && pButton
end tourBgGrab

-- The colour of the face of the button pButton: left of its label, half
-- way down
function tourBgFace pButton
   tourBgGrab pButton
   return tourRgbAt(sPixWidth div 6, sPixHeight div 2)
end tourBgFace

-- Whether the colour pRGB is a grey: red, green and blue within 24
function tourBgGrey pRGB
   return max(item 1 of pRGB, item 2 of pRGB, item 3 of pRGB) - \
         min(item 1 of pRGB, item 2 of pRGB, item 3 of pRGB) <= 24
end tourBgGrey

-- The face of the button pButton and how far the label's colour
-- farthest from it is (red, green and blue added), within the middle of
-- the button, where "OK" is drawn: r,g,b,apart
function tourBgLabel pButton, pCard
   local tFace, tFarthest, tX, tY, tRGB
   tourBgGrab pButton
   put tourBgSeenAt(sPixWidth div 6, sPixHeight div 2, pCard) into tFace
   put 0 into tFarthest
   repeat with tY = sPixHeight div 4 to (3 * sPixHeight) div 4
      repeat with tX = (35 * sPixWidth) div 100 to (65 * sPixWidth) div 100
         put tourBgSeenAt(tX, tY, pCard) into tRGB
         put max(tFarthest, abs(item 1 of tRGB - item 1 of tFace) + abs(item 2 of tRGB - item 2 of tFace) + \
               abs(item 3 of tRGB - item 3 of tFace)) into tFarthest
      end repeat
   end repeat
   return tFace & comma & tFarthest
end tourBgLabel

-- The colour at pX, pY of the snapshot tourBgGrab took and its alpha:
-- r,g,b,alpha
function tourBgRawAt pX, pY
   put max(0, min(pX, sPixWidth - 1)) into pX
   put max(0, min(pY, sPixHeight - 1)) into pY
   return tourRgbAt(pX, pY) & comma & byteToNum(byte (pY * sPixWidth + pX + 1) of sBgAlpha)
end tourBgRawAt

-- The colour at pX, pY of the snapshot tourBgGrab took as it shows on a
-- card of the colour pCard (r,g,b): the snapshot's colour over the
-- card's, by its alpha. With pCard empty, the snapshot's colour as it is
function tourBgSeenAt pX, pY, pCard
   local tRaw, tSeen, i
   if pCard is empty then return tourRgbAt(pX, pY)
   put tourBgRawAt(pX, pY) into tRaw
   repeat with i = 1 to 3
      put round((item i of tRaw * item 4 of tRaw + item i of pCard * (255 - item 4 of tRaw)) / 255) into item i of tSeen
   end repeat
   return tSeen
end tourBgSeenAt

-- The colour on the screen at the point pPoint of the card of the stack
-- kBackground (r,g,b): what the screen shows there now, in a snapshot of
-- the screen around it
function tourBgScreenAt pPoint
   local tDefault, tLoc, tImage
   put the defaultStack into tDefault
   set the defaultStack to kBackground
   put globalLoc(pPoint) into tLoc
   set the defaultStack to "oxt_ui_tour"
   lock messages
   import snapshot from rect ((item 1 of tLoc - 4) & comma & (item 2 of tLoc - 4) & comma & \
         (item 1 of tLoc + 4) & comma & (item 2 of tLoc + 4))
   put the long id of last image of card 1 of stack "oxt_ui_tour" into tImage
   put the width of tImage into sPixWidth
   put the height of tImage into sPixHeight
   put the imageData of tImage into sPixData
   delete tImage
   unlock messages
   set the defaultStack to tDefault
   return tourRgbAt(sPixWidth div 2, sPixHeight div 2)
end tourBgScreenAt

----------------------------------------------------------------
-- Helpers

-- Opens a palette, snapshots it after pWait milliseconds and closes it
command tourPalette pPalette, pFile, pWait
   local tStack
   put revIDEPaletteToStackName(pPalette) into tStack
   revIDEOpenPalette pPalette
   tourWait pWait
   if tStack is empty or there is not a stack tStack then throw "no stack for the palette" && pPalette
   if not the visible of stack tStack then throw "the palette" && pPalette && "(" & tStack & ") is not visible"
   tourShotStack tStack, pFile
   close stack tStack
end tourPalette

-- The user's stack the inspector and the editors look at: the usual
-- controls, none with colours of its own
function tourSampleStack
   local tDefault
   if there is a stack kSample then return the long id of stack kSample
   put the defaultStack into tDefault
   lock screen
   lock messages
   create stack kSample
   set the rect of it to "220,140,700,520"
   set the defaultStack to kSample
   create button "Push"
   set the rect of it to "20,20,140,46"
   set the script of it to "on mouseUp pButton" & return & \
         "   -- a comment" & return & \
         "   put " & quote & "a string" & quote & " into tText" & return & \
         "   if pButton is 1 then answer tText" & return & \
         "end mouseUp"
   create button "Default"
   set the rect of it to "160,20,280,46"
   set the default of it to true
   create button "Off"
   set the rect of it to "300,20,420,46"
   set the enabled of it to false
   create button "Check"
   set the style of it to "checkbox"
   set the rect of it to "20,60,140,80"
   set the hilite of it to true
   create button "Radio"
   set the style of it to "radioButton"
   set the rect of it to "160,60,280,80"
   set the hilite of it to true
   create button "Option"
   set the style of it to "menu"
   set the menuMode of it to "option"
   set the text of it to "Choice one" & return & "Choice two"
   set the label of it to "Choice one"
   set the rect of it to "300,58,440,82"
   create field "Text"
   set the rect of it to "20,96,220,176"
   set the text of it to "Text in a field." & return & "A second line."
   create field "List"
   set the listBehavior of it to true
   set the vScrollbar of it to true
   set the rect of it to "240,96,440,176"
   set the text of it to "One" & return & "Two" & return & "Three" & return & "Four" & return & "Five" & return & "Six"
   set the hilitedLine of it to 2
   create scrollbar "Scroll"
   set the rect of it to "20,192,220,208"
   set the endValue of it to 100
   set the thumbPosition of it to 30
   create scrollbar "Progress"
   set the style of it to "progress"
   set the rect of it to "240,190,440,210"
   set the endValue of it to 100
   set the thumbPosition of it to 60
   create button "Tabs"
   set the style of it to "menu"
   set the menuMode of it to "tabbed"
   set the text of it to "First" & return & "Second"
   set the rect of it to "20,224,220,330"
   create graphic "Box"
   set the style of it to "rectangle"
   set the rect of it to "240,230,440,330"
   set the opaque of it to true
   create field "Label"
   set the rect of it to "240,340,440,362"
   set the lockText of it to true
   set the showBorder of it to false
   set the opaque of it to false
   set the text of it to "A label field"
   unlock messages
   unlock screen
   set the defaultStack to tDefault
   return the long id of stack kSample
end tourSampleStack

-- The long id of the control pName of the sample stack
function tourSample pName
   get tourSampleStack()
   return the long id of control pName of card 1 of stack kSample
end tourSample

-- Selects the objects pObjects (long ids, one a line) and opens the
-- inspector on them, as clicking them with the Pointer tool does; returns
-- the name of the inspector's stack
function tourInspect pObjects
   local tPI, tError
   tourCloseInspectors
   go stack kSample
   revIDESelectObjects pObjects
   revIDEInspectObjects pObjects
   tourWait 1500
   try
      put revIDEInspectorForObject(line 1 of pObjects) into tPI
   catch tError
      put empty into tPI
   end try
   if tPI is not empty and exists(tPI) then
      put the short name of tPI into tPI
   else
      put tourStackNamed("revPropertyInspector") into tPI
   end if
   if tPI is empty then throw "no inspector opened"
   return tPI
end tourInspect

command tourCloseInspectors
   local tStack
   repeat for each line tStack in the openStacks
      if tStack begins with "revPropertyInspector" then close stack tStack
   end repeat
   revIDEDeselectAll
   tourWait 300
end tourCloseInspectors

-- Shows the section pSection ("Colors", "Text", ...: the label of its
-- icon in the inspector's header) of the inspector pStack, as a click on
-- the icon does (revinspectorbehavior.livecodescript), and returns the
-- section it shows (the first one when the object has no pSection)
-- The inspector's header must show its sections as tabs: on macOS 26 a
-- forum report (viewtopic.php?p=25148) showed a button's inspector with
-- the header strip empty and no way to reach any section but Basic
command tourInspectorHeaderCheck pStack
   local tNav
   if there is not a widget "header_background" of group "background" of stack pStack then
      throw pStack && "has no header widget, so no section tabs"
   end if
   put the navData of widget "header_background" of group "background" of stack pStack into tNav
   if the number of elements of tNav < 2 then
      throw pStack && "shows" && the number of elements of tNav && "section tabs in its header"
   end if
   tourRecord "INFO" && pStack && "header:" && the number of elements of tNav && "section tabs"
end tourInspectorHeaderCheck

function tourInspectorSection pStack, pSection
   local tShown
   if pStack is empty or there is not a stack pStack then throw "no inspector stack"
   dispatch "inspectorSectionChanged" to stack pStack with pSection
   tourWait 1000
   dispatch function "inspectorSectionGetName" to stack pStack
   put the result into tShown
   tourRecord "INFO" && pStack && "section" && tShown
   return tShown
end tourInspectorSection

-- The push button's font and size in the Text section, which it takes
-- from the stack: inherited values, in italics. The size, in a field, is
-- in a grey that can be read on the control it is drawn on, 170,170,170
-- with the system dark and 100,100,100 with it light (richmond62 on
-- rc.6.3: grey 100 on the dark font menu). The font, in a menu, is in the
-- menu's own text colour (no textColor of its own), since on a menu grey
-- reads as disabled (richmond62 on rc.6.13, OpenXTalkPaul's p=25953). The
-- appearance is the one ui_tour.py set; without it nothing is checked.
-- Returns what is wrong, or empty
function tourInspectorInherited pStack
   local tWant, tProperty, tEditor, tControl, tShown, tFails
   switch $OXT_TOUR_APPEARANCE
      case "dark"
         put "170,170,170" into tWant
         break
      case "light"
         put "100,100,100" into tWant
         break
      default
         tourRecord "INFO inspector inherited values: not checked (no OXT_TOUR_APPEARANCE)"
         return empty
   end switch
   repeat for each item tProperty in "textFont,textSize"
      put tourInspectorEditor(pStack, tProperty) into tEditor
      if tEditor is empty then
         put tProperty & ": no editor in the Text section" & return after tFails
         next repeat
      end if
      -- the font menu, or the size's field (com.livecode.pi.font and
      -- com.livecode.pi.number)
      if tProperty is "textFont" then
         put the long id of button 1 of tEditor into tControl
         put the label of tControl into tShown
      else
         put the long id of field 1 of tEditor into tControl
         put the text of tControl into tShown
      end if
      tourRecord "INFO inspector inherited" && tProperty & ":" && quote & tourJoin(tShown) & quote && \
            "textColor" && the textColor of tControl && "italic" && the textStyle["italic"] of tControl && \
            "backgroundColor" && quote & the backgroundColor of tControl & quote && \
            "effective" && the effective backgroundColor of tControl
      if the textStyle["italic"] of tControl is not true then
         put tProperty & ": not shown as inherited (not in italics)" & return after tFails
      else if tProperty is "textFont" then
         if the textColor of tControl is not empty then
            put tProperty & ": the inherited font is in" && the textColor of tControl & \
                  ", not the menu's own text colour, so the menu looks disabled" & return after tFails
         end if
      else if the textColor of tControl is not tWant then
         put tProperty & ": the inherited value is" && the textColor of tControl & ", not" && tWant && \
               "(the system" && $OXT_TOUR_APPEARANCE & ")" & return after tFails
      end if
   end repeat
   if tFails is empty then return empty
   return "inherited values:" && tourJoin(line 1 to -1 of tFails)
end tourInspectorInherited

-- The same with the Inspector's window in a colour of the other darkness
-- (its background preference, in the Preferences): the grey follows the
-- control it is drawn on, which the theme colours whatever colour the
-- window has
function tourInspectorInheritedOnColour
   local tColour, tPI, tError
   switch $OXT_TOUR_APPEARANCE
      case "dark"
         put "225,225,225" into tColour
         break
      case "light"
         put "40,40,40" into tColour
         break
      default
         return empty
   end switch
   if there is not a stack "revPreferences" then
      tourRecord "INFO inspector inherited values on a window colour: no stack revPreferences"
      return empty
   end if
   set the cInspectorBackgroundColor of stack "revPreferences" to tColour
   try
      put tourInspect(tourSample("Push")) into tPI
      get tourInspectorSection(tPI, "Text")
      tourRecord "INFO inspector inherited values on the window colour" && the backgroundColor of stack tPI
      put tourInspectorInherited(tPI) into tError
   catch tError
   end try
   set the cInspectorBackgroundColor of stack "revPreferences" to empty
   tourCloseInspectors
   if tError is empty then return empty
   return "with the Inspector's window" && tColour & ":" && tError
end tourInspectorInheritedOnColour

-- The editor of the property pProperty in the inspector pStack: the group
-- revinspectorgroupbehavior.livecodescript names for it, in the row of
-- the section shown
function tourInspectorEditor pStack, pProperty
   local tCard, tControl, i
   put the long id of this card of stack pStack into tCard
   repeat with i = 1 to the number of controls of tCard
      put the long id of control i of tCard into tControl
      if word 1 of tControl is not "group" or the short name of tControl is not pProperty then next repeat
      if the editorProperty["property_name"] of tControl is pProperty then return tControl
   end repeat
   return empty
end tourInspectorEditor

-- The first visible open stack whose name starts with pPrefix
function tourStackNamed pPrefix
   local tStack
   repeat for each line tStack in the openStacks
      if tStack begins with pPrefix and the visible of stack tStack then return tStack
   end repeat
   return empty
end tourStackNamed

-- A visible stack in the openStacks that was not in pBefore
function tourNewStack pBefore
   local tStack
   repeat for each line tStack in the openStacks
      if tStack is not among the lines of pBefore and tStack is not "oxt_ui_tour" and the visible of stack tStack then return tStack
   end repeat
   return empty
end tourNewStack

-- The control named pName on the current card of the stack pStack
function tourControlNamed pStack, pName
   local tCard, i
   if there is not a stack pStack then return empty
   put the long id of this card of stack pStack into tCard
   repeat with i = 1 to the number of controls of tCard
      if the short name of control i of tCard is pName then return the long id of control i of tCard
   end repeat
   return empty
end tourControlNamed

-- A control of the stack pStack (its current card) with a tooltip, shown
-- and in the window
function tourObjectWithTooltip pStack
   local tCard, tControl, tOwner, tShown, i
   put the long id of this card of stack pStack into tCard
   repeat with i = 1 to the number of controls of tCard
      put the long id of control i of tCard into tControl
      if the tooltip of tControl is empty then next repeat
      put the visible of tControl into tShown
      put the long id of the owner of tControl into tOwner
      repeat while tShown and word 1 of tOwner is "group"
         put the visible of tOwner into tShown
         put the long id of the owner of tOwner into tOwner
      end repeat
      if not tShown then next repeat
      if item 1 of the loc of tControl < 0 or item 2 of the loc of tControl < 0 then next repeat
      if item 1 of the loc of tControl > the width of stack pStack or item 2 of the loc of tControl > the height of stack pStack then next repeat
      return tControl
   end repeat
   return empty
end tourObjectWithTooltip

-- Where pObject (a control of the stack pStack) is on the screen
function tourScreenLoc pObject, pStack
   return (item 1 of the loc of pObject + the left of stack pStack) & "," & \
         (item 2 of the loc of pObject + the top of stack pStack)
end tourScreenLoc

-- Moves the pointer onto pObject (of the stack pStack) and waits for its
-- tooltip
command tourHover pObject, pStack
   local tLoc
   -- the screen unlocked, as when the IDE is idle: on Linux a locked screen
   -- kept the Inspector's tooltip from showing
   tourUnlockScreen "hover over" && the short name of pObject
   put tourScreenLoc(pObject, pStack) into tLoc
   -- from just beside it, so that the engine sees the pointer arrive
   tourMoveMouse (item 1 of tLoc - 3) & "," & (item 2 of tLoc - 3)
   tourWait 200
   tourMoveMouse tLoc
   tourWait 2500
end tourHover

command tourMouseAway
   tourMoveMouse (item 3 of the screenRect - 5) & "," & (item 4 of the screenRect - 5)
   tourWait 600
end tourMouseAway

command tourMoveMouse pLoc
   local tCommand
   set the screenMouseLoc to pLoc
   if the platform is "MacOS" then
      -- warping the pointer makes no event on macOS: post a mouse moved one
      put "osascript -l JavaScript -e 'ObjC.import(" & quote & "CoreGraphics" & quote & "); " & \
            "$.CGEventPost(0, $.CGEventCreateMouseEvent(null, 5, {x: " & item 1 of pLoc & ", y: " & item 2 of pLoc & "}, 0));'" into tCommand
      get shell(tCommand)
      if it is not empty then tourRecord "INFO osascript" && tourJoin(it)
   end if
end tourMoveMouse

-- Escape on the system's keyboard, for a menu that is open now (Linux and
-- Windows). On Windows it comes a second or more later: PowerShell is
-- launched, not waited for, as SendWait returns only once the engine has
-- had the key
command tourPressEscape
   local tScript
   if the platform is "Win32" then
      put "Add-Type -AssemblyName System.Windows.Forms; [System.Windows.Forms.SendKeys]::SendWait('{ESC}')" into tScript
      put base64Encode(textEncode(tScript, "UTF-16LE")) into tScript
      replace return with empty in tScript
      launch "powershell -NoProfile -NonInteractive -WindowStyle Hidden -EncodedCommand" && tScript
   else
      get shell("xdotool key Escape")
   end if
end tourPressEscape

command tourWait pMilliseconds
   wait pMilliseconds milliseconds with messages
end tourWait

-- Waits, at most pMilliseconds, for the stack pStack to be open and shown
-- Waits for a learning window: OXT-Beyond Home (kHub), in a release that
-- has it, or pStack, its own window before Home. Returns the one that
-- opened, or empty.
function tourWaitHosted pStack, pMilliseconds
   repeat (pMilliseconds div 250) times
      if there is a stack kHub and the mode of stack kHub is not 0 and the visible of stack kHub then return kHub
      if there is a stack pStack and the mode of stack pStack is not 0 and the visible of stack pStack then return pStack
      tourWait 250
   end repeat
   return empty
end tourWaitHosted

function tourWaitOpen pStack, pMilliseconds
   repeat (pMilliseconds div 250) times
      if there is a stack pStack and the mode of stack pStack is not 0 and the visible of stack pStack then return true
      tourWait 250
   end repeat
   return there is a stack pStack and the mode of stack pStack is not 0 and the visible of stack pStack
end tourWaitOpen

-- Snapshot of the window of pStack with its frame, on screen
command tourShotStack pStack, pFile
   if pStack is empty or there is not a stack pStack then throw "no stack" && pStack
   if the mode of stack pStack is 0 or not the visible of stack pStack then throw "the stack" && pStack && "is not open"
   tourOnScreen pStack
   tourInFront pStack
   -- with the title, which Linux in CI, with no window manager, doesn't show
   tourRecord "INFO" && pFile && "stack" && pStack && "rect" && the rect of stack pStack && "effective" && the effective rect of stack pStack && "title" && quote & the title of stack pStack & quote
   tourShotRect the effective rect of stack pStack, pFile
end tourShotStack

-- The screens of the runners are small (1024 by 768 on Windows and the
-- Apple silicon Mac, 1440 by 900 on Linux), and a tall window, such as
-- the Standalone Settings on its Android card, went past the bottom: it
-- moves up, at most to the top of the screen, so that all of it, or as
-- much as fits, is in the snapshot. A window over the Tools palette, as
-- the Inspector and the answer and ask dialogs open, moves to the right
-- of it, as far as the screen allows: on Windows the palette is a system
-- window (tfixwindowsToolsDrag in revtools.livecodescript), in front of
-- every other window, and hid their left side
command tourOnScreen pStack
   local tScreen, tRect, tUp, tTools, tRight
   put the working screenRect into tScreen
   put the effective rect of stack pStack into tRect
   put min(item 4 of tRect - item 4 of tScreen, item 2 of tRect - item 2 of tScreen) into tUp
   if tUp > 0 then
      set the top of stack pStack to the top of stack pStack - tUp
      tourWait 300
   end if
   if pStack is "revTools" or there is not a stack "revTools" then exit tourOnScreen
   if the mode of stack "revTools" is 0 or not the visible of stack "revTools" then exit tourOnScreen
   put the rect of stack "revTools" into tTools
   put the rect of stack pStack into tRect
   if item 1 of tRect < item 3 of tTools and item 3 of tRect > item 1 of tTools \
         and item 2 of tRect < item 4 of tTools and item 4 of tRect > item 2 of tTools then
      -- 20 pixels clear, for the borders round both windows on Windows
      put min(item 3 of tTools + 20 - item 1 of tRect, \
            item 3 of tScreen - item 3 of the effective rect of stack pStack) into tRight
      if tRight > 0 then
         set the left of stack pStack to the left of stack pStack + tRight
         tourWait 300
      end if
   end if
end tourOnScreen

-- The window photographed, in front of the tour's own windows: in the
-- review of rc.6.13's snapshots the tour's window (oxt_ui_tour, hidden as
-- the tour starts) was over the top left of the Extension Manager in
-- 17-extension-manager-redrawn on the Apple silicon Mac, and on Windows
-- the sample stack sat over the xTalk Assistant in 24f, in both
-- appearances. The tour's window is hidden again; when the sample or the
-- controls stack is over the window and in front of it (the openStacks
-- list the frontmost first), the window is brought to the front, as
-- going to it does, in the mode it has (a palette stays a palette), and
-- the defaultStack is put back. A dialog (modal or a sheet) is left as
-- it is, and only the tour's own windows are looked at: the IDE's, such
-- as the Tools palette, are snapshot where they are
command tourInFront pStack
   local tName, tRect, tOther, tDefault, tFront
   put the short name of stack pStack into tName
   if tName is not "oxt_ui_tour" and there is a stack "oxt_ui_tour" \
         and the mode of stack "oxt_ui_tour" is not 0 and the visible of stack "oxt_ui_tour" then
      tourRecord "INFO the tour's own window was showing over the IDE's: hidden again"
      hide stack "oxt_ui_tour"
      tourWait 300
   end if
   if tName is kSample or tName is kControls then exit tourInFront
   if the mode of stack pStack is not among the items of "1,2,3,4" then exit tourInFront
   put the effective rect of stack pStack into tRect
   repeat for each line tOther in the openStacks
      if tOther is tName then exit repeat
      if tOther is not kSample and tOther is not kControls then next repeat
      if the mode of stack tOther is 0 or not the visible of stack tOther then next repeat
      get the effective rect of stack tOther
      if item 1 of it < item 3 of tRect and item 3 of it > item 1 of tRect \
            and item 2 of it < item 4 of tRect and item 4 of it > item 2 of tRect then
         put tOther into tFront
         exit repeat
      end if
   end repeat
   if tFront is empty then exit tourInFront
   tourRecord "INFO" && tFront && "(" & the effective rect of stack tFront & ") was in front of" && tName && "(" & tRect & "): brought to the front"
   tourUnlockScreen tName
   put the defaultStack into tDefault
   go stack pStack
   if there is a stack tDefault then set the defaultStack to tDefault
   tourWait 300
end tourInFront

-- A window wider than the screen right of the Tools palette is made that
-- wide, at most down to its minWidth, so that tourOnScreen can move it
-- clear of the palette. On the Apple silicon Mac's 1024 by 768 screen the
-- Extension Manager opened 1004 wide at left 20 (rc.6.14; rc.6.12: 866 at
-- 158), and the palette covered its left edge in 17-extension-manager in
-- the dark appearance. Only the tour's own snapshot is affected: the
-- window is the IDE's, as it opened, until this narrows it. When it could
-- be narrowed enough and is still under the palette, that is the tour's
-- fault, and it says so
command tourClearOfTools pStack
   local tScreen, tTools, tRect, tRoom, tFrame
   if there is not a stack "revTools" then exit tourClearOfTools
   if the mode of stack "revTools" is 0 or not the visible of stack "revTools" then exit tourClearOfTools
   put the working screenRect into tScreen
   put the effective rect of stack "revTools" into tTools
   put the effective rect of stack pStack into tRect
   if not (item 1 of tRect < item 3 of tTools and item 3 of tRect > item 1 of tTools \
         and item 2 of tRect < item 4 of tTools and item 4 of tRect > item 2 of tTools) then
      exit tourClearOfTools
   end if
   -- the window's frame, the effective rect less the rect, on both sides
   put (item 3 of tRect - item 1 of tRect) - the width of stack pStack into tFrame
   -- 20 pixels clear of the palette, as tourOnScreen moves it
   put item 3 of tScreen - (item 3 of tTools + 20) - tFrame into tRoom
   if the width of stack pStack > tRoom and tRoom >= the minWidth of stack pStack then
      tourRecord "INFO" && pStack && "is" && the width of stack pStack && "wide, more than the" \
            && tRoom && "right of the Tools palette: made" && tRoom && "wide"
      set the width of stack pStack to tRoom
      tourWait 500
   end if
   tourOnScreen pStack
   put the effective rect of stack pStack into tRect
   if item 1 of tRect < item 3 of tTools and item 3 of tRect > item 1 of tTools \
         and item 2 of tRect < item 4 of tTools and item 4 of tRect > item 2 of tTools then
      if the width of stack pStack <= tRoom then
         throw pStack && "(" & tRect & ") fits right of the Tools palette (" & tTools & ") but is still under it"
      end if
      tourRecord "INFO" && pStack && "cannot be narrowed below its minWidth" && the minWidth of stack pStack \
            && "to clear the Tools palette (" & tRoom && "room)"
   end if
end tourClearOfTools

-- A window as wide as the screen cannot move clear of the Tools palette
-- (tourOnScreen): OXT-Beyond Home is 1024 wide on the Apple silicon Mac's
-- 1024 by 768 screen, and the palette, which floats over every window,
-- covers its sidebar. A check that reads the screen's pixels of a window
-- would read the palette's: the Academy's selected index line read
-- 88,88,88, the palette's grey, on the Mac's dark appearance (the rc.6.12
-- release pull request, 1 November 2026). tourToolsAside puts the palette
-- away while such a check takes its snapshot, when the palette is over pRect
-- (global), and returns true if it did; tourToolsBack brings it back. The
-- snapshots a person looks through are taken as they are, palette and all.
-- It waits, at most two seconds, until the screen shows something else
-- where the palette was, and the same twice (a palette that is behind the
-- window, as one can be with no window manager, changes nothing there)
function tourToolsAside pRect
   local tTools, tOver, tWith, tNow, tLast, tStart, tHow
   if there is not a stack "revTools" then return false
   if the mode of stack "revTools" is 0 or not the visible of stack "revTools" then return false
   put the effective rect of stack "revTools" into tTools
   if item 1 of pRect < item 3 of tTools and item 3 of pRect > item 1 of tTools \
         and item 2 of pRect < item 4 of tTools and item 4 of pRect > item 2 of tTools then
      put max(item 1 of pRect, item 1 of tTools), max(item 2 of pRect, item 2 of tTools), \
            min(item 3 of pRect, item 3 of tTools), min(item 4 of pRect, item 4 of tTools) into tOver
      set the caseSensitive to true
      export snapshot from rect tOver to tWith as PNG
      tourToolsAway
      put the milliseconds into tStart
      put "the screen did not change there in" into tHow
      tourWait 200
      repeat while the milliseconds - tStart < 2000
         export snapshot from rect tOver to tNow as PNG
         if tNow is not tWith then
            put "gone after" into tHow
            if tNow is tLast then exit repeat
         end if
         put tNow into tLast
         tourWait 100
      end repeat
      tourRecord "INFO the Tools palette (" & tTools & ") is over" && pRect & ": away while the pixels are read," && \
            tHow && the milliseconds - tStart && "ms"
      return true
   end if
   return false
end tourToolsAside

-- The Tools palette's place, while tourToolsAway has it away
local sToolsPlace

-- Moves the Tools palette off the screen. Hidden, it came back at once:
-- whenever a window of the IDE gets the keyboard, the menu bar shows the
-- IDE's palettes again (mbFixUpRestoreState), and where the palette had
-- the keyboard, hiding it hands that to another window. On GitHub's Windows
-- machine it was on the screen again in every picture of Home's index, and
-- the check read the palette's icons, and passed or failed by where they
-- were. With messages locked, the IDE does not keep the new place in its
-- preferences
command tourToolsAway
   local tRight, tScreen, tLocked
   if there is not a stack "revTools" then exit tourToolsAway
   if the mode of stack "revTools" is 0 or not the visible of stack "revTools" then exit tourToolsAway
   if sToolsPlace is empty then put the topLeft of stack "revTools" into sToolsPlace
   put item 3 of the screenRect into tRight
   repeat for each line tScreen in the screenRects
      put max(tRight, item 3 of tScreen) into tRight
   end repeat
   put the lockMessages into tLocked
   lock messages
   set the topLeft of stack "revTools" to tRight + 40, item 2 of sToolsPlace
   set the lockMessages to tLocked
end tourToolsAway

command tourToolsBack
   local tLocked
   if sToolsPlace is empty then exit tourToolsBack
   put the lockMessages into tLocked
   lock messages
   if there is a stack "revTools" then set the topLeft of stack "revTools" to sToolsPlace
   set the lockMessages to tLocked
   put empty into sToolsPlace
end tourToolsBack

-- Snapshot of the screen around pObject (of the stack pStack), big enough
-- for its tooltip
command tourShotAround pObject, pStack, pFile
   local tRect
   put tourScreenLoc(pObject, pStack) into tRect
   put item 1 of tRect - 40, item 2 of tRect - 40, item 1 of tRect + 420, item 2 of tRect + 120 into tRect
   tourShotRect tRect, pFile
end tourShotAround

command tourShotScreen pFile
   local tRect, tWidth, tHeight
   put the screenRect into tRect
   put (item 3 of tRect - item 1 of tRect) div 2 into tWidth
   put (item 4 of tRect - item 2 of tRect) div 2 into tHeight
   tourShotRect tRect, pFile, tWidth & "," & tHeight
end tourShotScreen

-- A handler of the IDE that locked the screen and stopped on an error, or
-- left the unlock to the end of the event, leaves the screen locked until
-- no handler runs, which for a user is the next moment the IDE is idle,
-- but here not until the tour ends: unlocked, so that the windows show
-- what they hold
command tourUnlockScreen pWhat
   if the lockScreen then
      tourRecord "INFO" && pWhat & ": the screen was locked"
      -- at most 100 times: a loop that waits for nothing must end
      repeat 100 times
         if not the lockScreen then exit repeat
         unlock screen
      end repeat
      if the lockScreen then tourRecord "INFO" && pWhat & ": the screen is still locked after 100 unlocks"
      tourWait 300
   end if
end tourUnlockScreen

command tourShotRect pRect, pFile, pSize
   local tFile, tScreen
   tourUnlockScreen pFile
   put the screenRect into tScreen
   -- on the screen
   put max(item 1 of pRect, item 1 of tScreen) into item 1 of pRect
   put max(item 2 of pRect, item 2 of tScreen) into item 2 of pRect
   put min(item 3 of pRect, item 3 of tScreen) into item 3 of pRect
   put min(item 4 of pRect, item 4 of tScreen) into item 4 of pRect
   if item 3 of pRect <= item 1 of pRect or item 4 of pRect <= item 2 of pRect then throw "nothing of" && pFile && "is on the screen"
   put sOut & slash & pFile & ".png" into tFile
   if pSize is empty then
      export snapshot from rect pRect to file tFile as PNG
   else
      export snapshot from rect pRect at size pSize to file tFile as PNG
   end if
   if there is not a file tFile then throw "the snapshot" && pFile && "was not written (" & the result & ")"
   add 1 to sCount
   tourRecord "SHOT" && pFile & ".png" && pRect
end tourShotRect

-- "Files & Memory" -> "files-memory"
function tourFileName pName
   local tName, tChar
   repeat for each char tChar in toLower(pName)
      if tChar is among the chars of "abcdefghijklmnopqrstuvwxyz0123456789" then
         put tChar after tName
      else if the last char of tName is not "-" then
         put "-" after tName
      end if
   end repeat
   if the last char of tName is "-" then delete the last char of tName
   if the first char of tName is "-" then delete the first char of tName
   return tName
end tourFileName

-- Starts the 20 seconds after which tourWatchdog looks at the step that is
-- running. A step of several parts, each with a dialog of its own, starts
-- them again with each part: on a slow Mac its parts together last longer,
-- and the dialog open then was closed before the step had looked at it
-- (window-colours, on an Intel Mac)
command tourStartWatchdog
   if sWatchdog is not empty then cancel sWatchdog
   put 0 into sWatchdogCount
   send "tourWatchdog" && quote & sStep & quote to me in 20 seconds
   put the result into sWatchdog
end tourStartWatchdog

-- A step has run for 20 seconds: the screen and the open stacks, and any
-- modal dialog it waits on is closed. A step whose handlers have all
-- ended without the tour going on (an error that ends every handler
-- running, not one a try catches: Windows, the hypercard-disk-image
-- step's first run, which then sat until the job's 900 s ran out) is
-- failed, and the tour goes on after it. A watchdog of a step that is not
-- the one running does nothing
on tourWatchdog pStep
   local tError
   if pStep is not sStep then exit tourWatchdog
   if not tourRunning() then
      tourRecord "STEP" && pStep && "FAILED the tour stopped in it: an error ended every handler of the tour's"
      put empty into sStep
      tourCloseDialogs true
      send "tourRun" && quote & pStep & quote to me in 0 milliseconds
      exit tourWatchdog
   end if
   add 1 to sWatchdogCount
   tourRecord "INFO" && pStep && "still running after" && 20 * sWatchdogCount && "s; open stacks:" && tourJoin(the openStacks)
   try
      tourShotScreen "zz-" & pStep & "-" & sWatchdogCount
   catch tError
   end try
   tourCloseDialogs true
   if sWatchdogCount < 5 then
      send "tourWatchdog" && quote & pStep & quote to me in 20 seconds
      put the result into sWatchdog
   end if
end tourWatchdog

-- True while tourRun is among the handlers running, as it is under every
-- step, waits and all
function tourRunning
   local tContext
   repeat for each line tContext in the executionContexts
      if tContext contains ",tourRun," then return true
   end repeat
   return false
end tourRunning

-- Snapshot of the modal dialog on top, then closes it
on tourShotDialog pFile
   local tStack, tName, tError
   try
      -- the dialog open now: both stay loaded once used, hidden
      put line 1 of the openStacks into tStack
      repeat for each item tName in "Answer Dialog,Ask Dialog"
         if there is a stack tName and the mode of stack tName is not 0 and the visible of stack tName then put tName into tStack
      end repeat
      tourShotStack tStack, pFile
   catch tError
      tourRecord "INFO" && pFile && "FAILED" && tourJoin(tError)
   end try
   tourCloseDialogs
end tourShotDialog

-- Closes the answer and ask dialogs, and with pAnyModal every modal or
-- sheet stack
command tourCloseDialogs pAnyModal
   local tName
   repeat for each item tName in "Answer Dialog,Ask Dialog"
      if there is a stack tName and the mode of stack tName is not 0 then
         tourRecord "INFO closing" && tName
         close stack tName
      end if
   end repeat
   if pAnyModal is true then
      repeat for each line tName in the openStacks
         if there is a stack tName and the mode of stack tName is among the items of "5,6" then
            tourRecord "INFO closing the modal stack" && tName
            close stack tName
         end if
      end repeat
   end if
end tourCloseDialogs

command tourRecord pLine
   put textEncode(pLine & lf, "UTF-8") after URL ("binfile:" & sLog)
end tourRecord

function tourJoin pText
   replace return with " | " in pText
   return pText
end tourJoin
