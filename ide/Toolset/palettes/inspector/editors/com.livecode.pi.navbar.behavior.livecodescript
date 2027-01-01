script "com.livecode.pi.navbar.behavior"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

-- OXT-Beyond: the editor is a navigation bar in its edit mode, which draws
-- a white sheet with black labels in either appearance, and each item's
-- icon in the widget's foreground colour. The editor's widget had none of
-- its own, so the icon took the Inspector's text colour: black in the
-- light appearance and light in the dark one, where the icon could not be
-- seen on the sheet on a Mac, and hardly on Linux (bwmilby, issue 568).
-- The editor gives its widget the labels' black as its own colour. The
-- highlighted icon beside it is drawn in the highlight colour, as before,
-- but on macOS: there that is the colour behind selected text, pale blue in
-- the light appearance and dark blue in the dark one, and the icon could
-- hardly be seen on the sheet. It is the widget's own blue there, and a
-- lighter one on the dark sheet.
-- (In the dark appearance the widget now draws a dark sheet with light
-- labels, and its icons there in the labels' light colour whatever this
-- one: sheetPaint in extensions/widgets/navbar/navbar.lcb. On Linux, where
-- the systemAppearance is always light, the editor asks for that sheet.)
constant kSheetInk = "0,0,0"
constant kHighlight = "10,95,244"
constant kHighlightDark = "90,160,255"

on editorInitialize
   set the editMode of widget 1 of me to true
   set the foregroundColor of widget 1 of me to kSheetInk
   set the editModeDark of widget 1 of me to (the platform is "Linux" and navbarAppearance() is "dark")
   set the hiliteColor of widget 1 of me to navbarHighlight()
   set the editorMinWidth of me to 300
end editorInitialize

-- "light" or "dark": the systemAppearance, and on Linux what the IDE's
-- library says of the desktop's theme
private function navbarAppearance
   local tDark
   if the platform is not "Linux" then return the systemAppearance
   put false into tDark
   try
      put oxtIDEAppearanceIsDark() into tDark
   catch tError
      -- (the editor without the IDE, as in the engine's tests)
   end try
   if tDark then return "dark"
   return "light"
end navbarAppearance

-- The widget's highlight colour: empty, the system's, but on macOS, and on
-- the dark sheet of Linux, where a theme's is a blue for light words.
-- (pAppearance and pPlatform answer for that appearance and system; empty
-- is this desktop's.)
-- OXT-Beyond Experimental: with a colour chosen for the IDE it is that.
function navbarHighlight pAppearance, pPlatform
   local tChosen
   if pPlatform is empty then put the platform into pPlatform
   if pAppearance is empty then put navbarAppearance() into pAppearance
   try
      if oxtIDELookAccent() is not "Default" then
         put oxtIDELookColor("accentInk", pAppearance is "dark") into tChosen
      end if
   catch tChosen
      -- (the editor without the IDE)
      put empty into tChosen
   end try
   if tChosen is a color then return tChosen
   if pPlatform is "Linux" and pAppearance is "dark" then return kHighlightDark
   if pPlatform is not "MacOS" then return empty
   if pAppearance is "dark" then return kHighlightDark
   return kHighlight
end navbarHighlight

on editorUpdate
   lock screen
   local tValue, tEffective, tEnabled
   put the editorValue of me into tValue
   put the editorEnabled of me into tEnabled
   put the editorEffective of me into tEffective
   lock messages
   set the itemArray of widget 1 of me to tValue
   set the height of me to the desiredHeight of widget 1 of me
   set the height of widget 1 of me to the height of me
   unlock messages
   dispatch "inspectorLayout"
   unlock screen
end editorUpdate

on editorResize
   lock screen
   lock messages
   set the width of widget 1 of me to the width of me
   set the left of widget 1 of me to the left of me
   set the top of widget 1 of me to the top of me
   set the height of widget 1 of me to the height of me
   unlock messages
   set the editorHeight of me to the desiredHeight of widget 1 of me
   unlock screen
end editorResize

on valueChanged
   set the editorValue of me to the itemArray of widget 1 of me
   updateProperty
end valueChanged

on textEdited pValue, pNumber
   local tNames
   put the itemLabels of widget 1 of me into tNames
   put pValue into item pNumber of tNames
   set the itemLabels of widget 1 of me to tNames
   valueChanged
end textEdited

on dataChanged
   valueChanged
end dataChanged

on editField pRect, pNumber
   put oxtIDERelativeRectToAbsolute(pRect, the long id of widget 1 of me) into pRect
   # Work around some text alignment issues
   put item 1 of pRect - 7 into item 1 of pRect
   put item 2 of pRect + 3 into item 2 of pRect
   put item 2 of pRect + 21 into item 4 of pRect
   
   oxtIDECreateTransientTextField pRect, "textEdited", pNumber, item pNumber of the itemLabels of widget 1 of me
end editField

on dismissTransient
  oxtIDETransientTextChanged
end dismissTransient

