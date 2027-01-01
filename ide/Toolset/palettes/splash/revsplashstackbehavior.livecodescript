script "revSplashStackBehavior"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026), Tom Perry (2023-2026) and
-- Emily-Elizabeth Howard (2026); its Git history and CHANGELOG.md say what
-- changed.

-- The loading bar fills by one step for each status the IDE shows: the
-- number of oxtInternal__setSplashStatus calls in ide/Toolset/home.livecodescript
-- (tools/ci/tests/test_branding.py counts them). A start that skips a few
-- ends a little short; the splash closes a moment later all the same.
constant kSplashSteps = 22
local sSplashSteps
on preOpenStack
   local tSplashPath
   -- OXT-Beyond: a dark Linux desktop has the dark splash as well, where
   -- the systemAppearance says "light" whatever the theme (splashIsDark)
   local tDark
   
   lock messages
   put splashIsDark() into tDark
   if tDark then
      put oxtEnvironmentEditionProperty("skin") & "/splash.png" into tSplashPath
      set the foregroundColor of this card to "white"
   else
      put oxtEnvironmentEditionProperty("skin") & "/splash-light.png" into tSplashPath
      set the foregroundColor of this card to "black"
   end if
   --
   set the textfont of stack "revSplash" to "(Default)"
   set the textfont of field "moreinfo" of stack "revSplash" to "(Default)"
   set the textfont of field "Status" of stack "revSplash" to "(Default)"
      set the textfont of field "Info" of stack "revSplash" to "(Text)"
   
   --
   set the filename of image "Splash" to tSplashPath
   -- OXT-Beyond: the image gets an ID no icon of the IDE has, as it did
   -- from revIcons' ID alone until 0.2.7-rc.6.19. That ID is not always
   -- past revIcons' images: it is 225203, the ID of its "dark-refresh",
   -- the Project Browser's Refresh icon (OpenXTalk Lite's, 2024), so while
   -- the splash was in memory the button showed a corner of the splash
   -- art instead (the web IDE keeps it in memory: littlenemo,
   -- openxtalk.org). See splashImageId
   set the id of image "Splash" to splashImageId()
   set the location of me to the screenLoc
   set the htmlText of field "License" to oxtEnvironmentEditionProperty("splash_strap")
   -- OXT-Beyond, from 0.2.7-rc.6.14: the splash looks like the web IDE's
   -- loading screen (tools/web-ide/index.html). The art, drawn by
   -- Installer/oxt-beyond/branding/draw_branding.py, carries the logo,
   -- "OXT-Beyond", the release's name and the loading bar's track, all
   -- centred; under them go, centred too, "<version> · Say it in xTalk.
   -- Make it so." (0.2.7 "Make It So", draw_branding.py's TAGLINE;
   -- "Happy hunting!" in its release candidates)
   -- (field "moreinfo"), the bar's orange fill (graphic "progress", which
   -- the statusMessage setProp below moves on) and the loading status
   -- (field "Status"). The places are draw_branding.py's SPLASH_MOREINFO,
   -- SPLASH_TRACK and SPLASH_STATUS, and tools/ci/tests/test_branding.py
   -- holds this script to them. Field "Info", which the stack script fills
   -- with the product and version, and OpenXTalk Lite's line in "moreinfo"
   -- are not shown.
   local tVersion
   set the itemDelimiter to "/"
   put item 1 to -3 of the filename of stack "home" & "/.version" into tVersion
   set the itemDelimiter to comma
   if there is a file tVersion then
      put textDecode(url ("binfile:" & tVersion), "utf-8") into tVersion
      replace numToCodepoint(13) with empty in tVersion
      put word 1 to -1 of line 1 of tVersion into tVersion
   else
      put empty into tVersion
   end if
   if tVersion is not empty then put " " & numToCodepoint(0x00B7) & " " after tVersion
   hide field "Info" of me
   set the dontWrap of field "moreinfo" of me to true
   set the textAlign of field "moreinfo" of me to "center"
   set the textSize of field "moreinfo" of me to 13
   set the textStyle of field "moreinfo" of me to "plain"
   set the rect of field "moreinfo" of me to 0,199,591,225
   if tDark then
      set the foregroundColor of field "moreinfo" of me to 174,184,196
   else
      set the foregroundColor of field "moreinfo" of me to 91,102,114
   end if
   put tVersion & "Say it in xTalk. Make it so." into field "moreinfo" of me
   -- The field's text keeps the size and style it was saved with
   set the textSize of char 1 to -1 of field "moreinfo" of me to 13
   set the textStyle of char 1 to -1 of field "moreinfo" of me to "plain"
   set the foregroundColor of char 1 to -1 of field "moreinfo" of me to empty
   --
   set the dontWrap of field "Status" of me to true
   set the textAlign of field "Status" of me to "center"
   set the textSize of field "Status" of me to 11
   set the rect of field "Status" of me to 0,252,591,276
   if tDark then
      set the foregroundColor of field "Status" of me to 255,216,194
   else
      set the foregroundColor of field "Status" of me to 150,72,16
   end if
   put 0 into sSplashSteps
   splashProgressBar

   unlock messages
end preOpenStack

-- OXT-Beyond: true when the desktop is dark: the systemAppearance, and on
-- Linux, where that is always "light", how dark the GTK theme's window
-- colour is (the effective colour of a stack that sets none). It answers as
-- the IDE library's oxtIDEAppearanceIsDark does, which is not loaded yet
-- when the splash opens
private function splashIsDark
   local tColor, tSaved, tError
   try
      if the platform contains "linux" then
         put the backgroundColor of me into tSaved
         set the backgroundColor of me to empty
         put the effective backgroundColor of me into tColor
         set the backgroundColor of me to tSaved
         if item 1 of tColor is a number and item 3 of tColor is a number then
            return item 1 of tColor + item 2 of tColor + item 3 of tColor < 234
         end if
         return false
      end if
      return the systemAppearance is "dark"
   catch tError
      -- (an engine without the property: light)
   end try
   return false
end splashIsDark

-- OXT-Beyond: on the first status, the splash moves to the middle of the
-- screen the IDE's menu bar was last on, so that with more than one screen
-- it shows where the IDE is about to open (from HyperXTalk, Emily-Elizabeth
-- Howard, #442). It opens in the middle of the main screen, as before, and
-- stays there when the menu bar has no saved place (the IDE's first start)
-- or that place is on no screen now. The preferences, which hold the place,
-- are loaded after the splash opens and before the first status
local sPlaced

setProp statusMessage pMessage
   put pMessage into field "status" of me
   if sPlaced is not true then
      put true into sPlaced
      try
         splashToMenubarScreen
      catch tError
      end try
   end if
   -- The bar is only decoration: nothing it does may stop the IDE starting
   try
      if there is a graphic "progress" of me then
         add 1 to sSplashSteps
         set the rect of graphic "progress" of me to \
               196, 242, 196 + max(3, round(199 * min(sSplashSteps, kSplashSteps) / kSplashSteps)), 245
         show graphic "progress" of me
      end if
   catch tError
   end try
end statusMessage

private command splashToMenubarScreen
   local tRect, tH, tV
   if there is not a stack "revPreferences" then
      exit splashToMenubarScreen
   end if
   put the palette_rect_revMenubar of stack "revPreferences" into tRect
   if the number of items of tRect is not 4 then
      exit splashToMenubarScreen
   end if
   repeat for each item tItem in tRect
      if tItem is not a number then
         exit splashToMenubarScreen
      end if
   end repeat
   -- (a rect saved while the menu bar was minimised is off every screen)
   put (item 1 of tRect + item 3 of tRect) div 2 into tH
   put (item 2 of tRect + item 4 of tRect) div 2 into tV
   repeat for each line tScreen in the screenRects
      if tH >= item 1 of tScreen and tH < item 3 of tScreen and \
            tV >= item 2 of tScreen and tV < item 4 of tScreen then
         set the location of me to (item 1 of tScreen + item 3 of tScreen) div 2, \
               (item 2 of tScreen + item 4 of tScreen) div 2
         exit repeat
      end if
   end repeat
end splashToMenubarScreen

-- OXT-Beyond: an ID for the splash image that is the ID of no image of
-- the IDE's icon stacks (revIcons, revGeneralIcons) and of no other
-- object of the splash: revIcons' ID, the one the image had before, or
-- the first number after it that is free. A button's icon is found by its
-- ID in every stack in memory, so an image of the splash with an icon's ID
-- takes that icon's place (the Project Browser's Refresh button, whose
-- icon is image 225203 of revIcons). Without revIcons, the image keeps
-- its own ID
private function splashImageId
   local tId
   if there is not a stack "revIcons" then
      return the short id of image "Splash" of me
   end if
   put the id of stack "revIcons" into tId
   repeat while splashIdIsTaken(tId)
      add 1 to tId
   end repeat
   return tId
end splashImageId

private function splashIdIsTaken pId
   local tStack
   repeat for each item tStack in "revIcons,revGeneralIcons"
      if there is a stack tStack then
         if there is an image id pId of stack tStack then return true
      end if
   end repeat
   if there is a control id pId of me then
      return the long id of control id pId of me is not the long id of image "Splash" of me
   end if
   return false
end splashIdIsTaken

-- The loading bar's orange fill, over the track the art draws (196,242 to
-- 395,245, draw_branding.py's SPLASH_TRACK), made when the splash first
-- opens: the stack file is not changed, and is never saved
private command splashProgressBar
   local tDefault
   try
      if there is not a graphic "progress" of me then
         put the defaultStack into tDefault
         set the defaultStack to the short name of me
         create invisible graphic "progress"
         set the defaultStack to tDefault
      end if
      set the style of graphic "progress" of me to "roundrect"
      set the roundRadius of graphic "progress" of me to 3
      set the opaque of graphic "progress" of me to true
      set the lineSize of graphic "progress" of me to 0
      set the showBorder of graphic "progress" of me to false
      set the backgroundColor of graphic "progress" of me to 255,119,0
      set the rect of graphic "progress" of me to 196,242,199,245
      hide graphic "progress" of me
   catch tError
      if tDefault is not empty then set the defaultStack to tDefault
   end try
end splashProgressBar
