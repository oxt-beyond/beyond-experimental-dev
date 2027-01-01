script "editor-theme-check"
-- Run with a development engine and -ui. Uses isolated preference stubs;
-- no user preferences are loaded or written.
local sDark, sPrefs, sFailed
on startup
   create invisible stack "revPreferences"
   create invisible stack "revSETemplate"
   local tRoot
   put the filename of me into tRoot
   set the itemDelimiter to slash
   delete item -3 to -1 of tRoot
   start using stack (tRoot & "/ide/Toolset/palettes/script editor/behaviors/revseutilities.livecodescript")
   put false into sDark
   sePrefInit
   check sePrefGet("editor,backgroundcolor"), "255,255,255", "light background"
   check sePrefGet("editor,textcolor"), "0,0,0", "light text"
   check (sePrefGet("colorization,config") contains "class identifier none 0,0,0"), true, "light syntax"
   put true into sDark
   sePrefInit
   check sePrefGet("editor,backgroundcolor"), "30,30,30", "dark background"
   check sePrefGet("editor,textcolor"), "238,238,238", "dark text"
   check sePrefGet("editor,debugBackgroundcolor"), "30,30,30", "dark debugger background"
   check (sePrefGet("colorization,config") contains "class identifier none 238,238,238"), true, "dark syntax"
   put "12,34,56" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   sePrefInit
   check sePrefGet("editor,backgroundcolor"), "12,34,56", "keep custom background"
   check sePrefGet("colorization,scheme"), "default", "keep light scheme preference"
   put "oxt lite dark" into sPrefs["cScriptEditor,colorization,schemedark"]
   sePrefInit
   local tExpected
   seColorizationLoadScheme "oxt lite dark", tExpected
   check sePrefGet("colorization,config"), tExpected["colorization,config"], "honor schemedark"
   put false into sDark
   put empty into sPrefs["cScriptEditor,editor,backgroundcolor"]
   sePrefInit
   check (sePrefGet("colorization,config") contains "class identifier none 0,0,0"), true, "restore light scheme"
   put "12,34,56" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   -- Saving the mode must stay readable by older builds and plugins.
   sePrefSet "editor,backgroundcolor", "default"
   sePrefSet "editor,debugBackgroundcolor", "default"
   sePrefSave
   check sPrefs["cScriptEditor,editor,backgroundcolor"], empty, "save compatible editor default"
   check sPrefs["cScriptEditor,editor,debugBackgroundcolor"], empty, "save compatible debugger default"
   sePrefInit
   check sePrefGet("editor,backgroundcolor"), "255,255,255", "reload empty as light default"
   sePrefSet "editor,backgroundcolor", "12,34,56"
   sePrefSave
   check sPrefs["cScriptEditor,editor,backgroundcolor"], "12,34,56", "save explicit RGB unchanged"

   -- Early Beyond builds (0.2.1 to 0.2.3) saved a second, dark scheme
   -- whose default, One Dark Pro, no longer exists. A name the editor
   -- does not know loaded no colours, and the engine drew every word
   -- black: black on black in dark mode, with Vibrant ignored
   -- (openxtalk.org p=25776).
   local tVibrant, tDarkMode
   seColorizationLoadScheme "vibrant", tVibrant
   seColorizationLoadScheme "dark mode", tDarkMode
   put true into sDark
   put "vibrant" into sPrefs["cScriptEditor,colorization,scheme"]
   put "0,0,0" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   put "one dark pro" into sPrefs["cScriptEditor,colorization,schemedark"]
   sePrefInit
   check sePrefGet("colorization,config"), tVibrant["colorization,config"], "a removed dark scheme does not overrule vibrant"
   put empty into sPrefs["cScriptEditor,editor,backgroundcolor"]
   sePrefInit
   check sePrefGet("colorization,config"), tDarkMode["colorization,config"], "a removed dark scheme falls back to dark mode"
   -- A scheme name the editor does not know loads readable colours for
   -- the background it is on, and the saved name is kept.
   put "one dark pro" into sPrefs["cScriptEditor,colorization,scheme"]
   put empty into sPrefs["cScriptEditor,colorization,schemedark"]
   put "0,0,0" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   sePrefInit
   check sePrefGet("colorization,config"), tDarkMode["colorization,config"], "an unknown scheme on a dark background"
   put false into sDark
   put "255,255,255" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   sePrefInit
   check (sePrefGet("colorization,config") contains "class identifier none 0,0,0"), true, "an unknown scheme on a light background"
   check sePrefGet("colorization,scheme"), "one dark pro", "keep an unknown scheme's saved name"
   put true into sDark
   put empty into sPrefs["cScriptEditor,editor,backgroundcolor"]
   sePrefInit
   check sePrefGet("colorization,config"), tDarkMode["colorization,config"], "an unknown scheme following a dark appearance"

   -- The built-in light scheme draws words black and the built-in dark
   -- one draws them light, so either on the other's background is
   -- unreadable. The scheme follows the background that is drawn, not
   -- the appearance alone: a dark background saved in a light
   -- appearance, or a light one in a dark appearance, gave black text on
   -- grey (richmond62, macOS 15, openxtalk.org p=26077). The saved
   -- names are kept, and custom and other named schemes are untouched.
   local tDefault
   seColorizationLoadScheme "default", tDefault
   put "default" into sPrefs["cScriptEditor,colorization,scheme"]
   put empty into sPrefs["cScriptEditor,colorization,schemedark"]
   put false into sDark
   put "30,30,30" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   sePrefInit
   check sePrefGet("editor,backgroundcolor"), "30,30,30", "a saved dark background in a light appearance is kept"
   check sePrefGet("colorization,config"), tDarkMode["colorization,config"], "the light scheme on a saved dark background in a light appearance loads dark mode"
   check sePrefGet("colorization,scheme"), "default", "keep the light scheme's saved name on a dark background"
   put true into sDark
   put "12,34,56" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   sePrefInit
   check sePrefGet("colorization,config"), tDarkMode["colorization,config"], "the light scheme on a saved dark background in a dark appearance loads dark mode"
   put "255,255,255" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   put "dark mode" into sPrefs["cScriptEditor,colorization,schemedark"]
   sePrefInit
   check sePrefGet("editor,backgroundcolor"), "255,255,255", "a saved light background in a dark appearance is kept"
   check sePrefGet("colorization,config"), tDefault["colorization,config"], "dark mode on a saved light background in a dark appearance loads the light scheme"
   put empty into sPrefs["cScriptEditor,colorization,schemedark"]
   put "dark mode" into sPrefs["cScriptEditor,colorization,scheme"]
   put false into sDark
   sePrefInit
   check sePrefGet("colorization,config"), tDefault["colorization,config"], "dark mode on a saved light background in a light appearance loads the light scheme"
   check sePrefGet("colorization,scheme"), "dark mode", "keep dark mode's saved name on a light background"
   -- Each built-in scheme on its own background is unchanged.
   put "0,0,0" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   sePrefInit
   check sePrefGet("colorization,config"), tDarkMode["colorization,config"], "dark mode on a dark background"
   put "default" into sPrefs["cScriptEditor,colorization,scheme"]
   put "255,255,255" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   put true into sDark
   sePrefInit
   check sePrefGet("colorization,config"), tDefault["colorization,config"], "the light scheme on a light background in a dark appearance"
   -- Other schemes are the user's choice, on whatever background.
   put "vibrant" into sPrefs["cScriptEditor,colorization,scheme"]
   put false into sDark
   sePrefInit
   check sePrefGet("colorization,config"), tVibrant["colorization,config"], "vibrant on a light background is untouched"
   local tLiteDark
   seColorizationLoadScheme "oxt lite dark", tLiteDark
   put "oxt lite dark" into sPrefs["cScriptEditor,colorization,scheme"]
   put "255,255,255" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   sePrefInit
   check sePrefGet("colorization,config"), tLiteDark["colorization,config"], "a named dark scheme on a light background is untouched"
   -- A named background colour is not judged, as before.
   put "default" into sPrefs["cScriptEditor,colorization,scheme"]
   put "black" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   sePrefInit
   check sePrefGet("colorization,config"), tDefault["colorization,config"], "a named background keeps the chosen scheme"
   put "dark mode" into sPrefs["cScriptEditor,colorization,scheme"]
   sePrefInit
   check sePrefGet("colorization,config"), tDarkMode["colorization,config"], "a named background keeps dark mode"

   -- Selected code, the line the debugger stands on and the row chosen in
   -- a pane have one colour, by default a light grey, for dark words. On a
   -- dark background the words are light, and were lost on it: there the
   -- default is a dark colour. (On macOS it is empty, the system's own, and
   -- stays so.) The Message Box asks through oxtSEGetPreference.
   local tHilite, tHiliteDark
   if the platform is not "MacOS" then
      put "178,180,191" into tHilite
      put "52,62,86" into tHiliteDark
   end if
   put "default" into sPrefs["cScriptEditor,colorization,scheme"]
   put empty into sPrefs["cScriptEditor,editor,backgroundcolor"]
   put empty into sPrefs["cScriptEditor,editor,hilitecolor"]
   put false into sDark
   sePrefInit
   check sePrefGet("editor,hilitecolor"), tHilite, "light: the selection is light"
   oxtSEGetPreference "editor,hilitecolor"
   check the result, tHilite, "light: and in the Message Box"
   put true into sDark
   sePrefInit
   check sePrefGet("editor,hilitecolor"), tHiliteDark, "dark: the selection is dark"
   oxtSEGetPreference "editor,hilitecolor"
   check the result, tHiliteDark, "dark: and in the Message Box"
   -- What is saved is the default itself, which other builds know.
   sePrefSave
   check sPrefs["cScriptEditor,editor,hilitecolor"], tHilite, "dark: the default is saved as it was"
   sePrefInit
   check sePrefGet("editor,hilitecolor"), tHiliteDark, "dark: a saved default is dark too"
   put false into sDark
   put "30,30,30" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   sePrefInit
   check sePrefGet("editor,hilitecolor"), tHiliteDark, "a dark background of the person's own: the selection is dark"
   put "255,255,255" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   put true into sDark
   sePrefInit
   check sePrefGet("editor,hilitecolor"), tHilite, "a light background of the person's own: the selection is light"
   -- A colour the person picked is kept on every background.
   put "250,240,90" into sPrefs["cScriptEditor,editor,hilitecolor"]
   put empty into sPrefs["cScriptEditor,editor,backgroundcolor"]
   sePrefInit
   check sePrefGet("editor,hilitecolor"), "250,240,90", "dark: a selection colour of the person's own is kept"
   oxtSEGetPreference "editor,hilitecolor"
   check the result, "250,240,90", "dark: and in the Message Box too"
   put empty into sPrefs["cScriptEditor,editor,hilitecolor"]

   -- The colours that Custom starts with, and the row that is chosen in its
   -- window: on a light background those of the light scheme, and a row near
   -- the background, so that every colour can be read on it.
   check oxtSECustomSchemeStart("the window's own"), "the window's own", "dark: Custom starts with the window's colours"
   check oxtSEChosenNameColor(empty), "58,64,70", "dark: the chosen name's row is dark"
   put false into sDark
   check oxtSECustomSchemeStart("the window's own"), tDefault["colorization,config"], "light: Custom starts with the light scheme's"
   check oxtSEChosenNameColor(empty), "222,226,232", "light: the chosen name's row is light"
   check oxtSEChosenNameColor("default"), "222,226,232", "light: and for the background" && quote & "default" & quote
   put "12,34,56" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   check oxtSECustomSchemeStart("the window's own"), "the window's own", "a dark background: Custom starts with the window's colours"
   check oxtSEChosenNameColor("12,34,56"), "42,64,86", "a dark background: the row is a little lighter"
   check oxtSEChosenNameColor("250,240,10"), "220,210,0", "a light background: the row is a little darker"
   check oxtSEChosenNameColor("black"), empty, "a background by name: the system's row"

   put "default" into sPrefs["cScriptEditor,colorization,scheme"]
   put "12,34,56" into sPrefs["cScriptEditor,editor,backgroundcolor"]
   put false into sDark

   -- The colours a person picked (Custom) are in a file two folders down
   -- from the person's preferences. "create folder" makes only the last
   -- folder of a path, so on Windows and macOS there was no place for the
   -- file. The system that runs this check answers for itself, with a new
   -- folder in place of the person's.
   local tOwnFolder, tOwnScript, tOwnPrefs, tOwnFile
   start using stack (tRoot & "/ide/Toolset/libraries/revcommonlibrary.livecodescript")
   put the temporary folder & "/oxt-editor-theme-check-" & the milliseconds into tOwnFolder
   create folder tOwnFolder
   put the script of stack "revseutilities" into tOwnScript
   replace "specialFolderPath(0x001a)" with quote & tOwnFolder & quote in tOwnScript
   replace "specialFolderPath(" & quote & "Preferences" & quote & ")" with quote & tOwnFolder & quote in tOwnScript
   replace "specialFolderPath(" & quote & "Home" & quote & ")" with quote & tOwnFolder & quote in tOwnScript
   -- (locked: a new stack's preOpenStack is not for the utilities)
   lock messages
   create invisible stack "ownColours"
   set the script of stack "ownColours" to tOwnScript
   unlock messages
   put "unchanged" into tOwnPrefs["colorization,config"]
   dispatch "seColorizationLoadScheme" to stack "ownColours" with "Custom", tOwnPrefs
   check tOwnPrefs["colorization,config"], "unchanged", "no colours of the person's own yet"
   -- (on Linux the file's name begins with the last folder's)
   if the platform is "Linux" then
      put tOwnFolder & "/.runrev/xtalk/PreferencescustomScriptColours.dat" into tOwnFile
   else
      put tOwnFolder & "/xtalk/Preferences/customScriptColours.dat" into tOwnFile
   end if
   put tVibrant["colorization,config"] into URL ("file:" & tOwnFile)
   check the result, empty, "there is a place for the person's own colours"
   dispatch "seColorizationLoadScheme" to stack "ownColours" with "Custom", tOwnPrefs
   check tOwnPrefs["colorization,config"], tVibrant["colorization,config"], "the person's own colours load"
   delete stack "ownColours"

   -- Preferences > Script Editor: the stack revPreferencesSettings has what
   -- its settings are and do (ide/tests/preferences/settings tests the
   -- rest). Model the real message path: utilities are the editor's
   -- behavior, never a global library for it, and it must work without
   -- access to sePrefInit/sePrefGet. Its file of the person's own colours
   -- is in the same new folder.
   local tSettings
   stop using stack (tRoot & "/ide/Toolset/palettes/script editor/behaviors/revseutilities.livecodescript")
   create invisible stack "revNewScriptEditor"
   set the behavior of stack "revNewScriptEditor" to the long id of stack "revseutilities"
   put the script of stack (tRoot & "/ide/Toolset/palettes/preferences/revpreferencessettings.livecodescript") into tSettings
   replace "specialFolderPath(0x001a)" with quote & tOwnFolder & quote in tSettings
   replace "specialFolderPath(" & quote & "Preferences" & quote & ")" with quote & tOwnFolder & quote in tSettings
   replace "specialFolderPath(" & quote & "home" & quote & ")" with quote & tOwnFolder & quote in tSettings
   check tSettings contains "specialFolderPath", false, "the person's own folders are left alone"
   lock messages
   create invisible stack "ownSettings"
   set the script of stack "ownSettings" to tSettings
   unlock messages
   dispatch "sePrefInit" to stack "ownSettings"
   check it, "unhandled", "utilities are outside Preferences message path"
   oxtIDESetPreference "cScriptEditor,colorization,scheme", "default"
   oxtIDESetPreference "cScriptEditor,colorization,schemedark", empty
   oxtIDESetPreference "cScriptEditor,editor,backgroundcolor", empty
   oxtIDESetPreference "cScriptEditor,editor,debugBackgroundcolor", empty
   put true into sDark
   check setting("editorTheme"), "Follow System Appearance", "with no background of its own the editor follows the system"
   check setting("editorBack"), empty, "and Preferences shows no background as chosen"
   oxtIDESetPreference "cScriptEditor,editor,backgroundcolor", "12,34,56"
   check setting("editorTheme"), "default", "a background of its own follows nothing"
   check setting("editorBack"), "12,34,56", "Preferences shows an explicit RGB"
   pick "editorTheme", "Follow System Appearance"
   check sPrefs["cScriptEditor,editor,backgroundcolor"], empty, "following the system saves compatible mode"
   check sPrefs["cScriptEditor,editor,debugBackgroundcolor"], empty, "and resets debugger mode"
   -- A scheme picked from the menu is the one shown in light and dark, so
   -- picking it clears the dark scheme an early build saved (p=25776).
   oxtIDESetPreference "cScriptEditor,colorization,schemedark", "dark mode"
   pick "editorTheme", "vibrant"
   check sPrefs["cScriptEditor,colorization,scheme"], "vibrant", "the theme vibrant"
   check sPrefs["cScriptEditor,colorization,schemedark"], empty, "picking a scheme clears the old dark scheme"
   check sPrefs["cScriptEditor,editor,backgroundcolor"], "0,0,0", "vibrant's background"
   dispatch "sePrefInit" to stack "revNewScriptEditor"
   dispatch function "sePrefGet" to stack "revNewScriptEditor" with "colorization,config"
   check the result, tVibrant["colorization,config"], "the editor shows vibrant in dark mode after the pick"
   -- The colours of one's own: a background that was chosen stays, and one
   -- that follows the system gets the one it has now, as they are drawn on
   -- no other. The editor reads them from the file made then.
   oxtIDESetPreference "cScriptEditor,colorization,scheme", "default"
   oxtIDESetPreference "cScriptEditor,colorization,schemedark", "dark mode"
   oxtIDESetPreference "cScriptEditor,editor,backgroundcolor", "12,34,56"
   oxtIDESetPreference "cScriptEditor,editor,debugBackgroundcolor", empty
   delete file tOwnFile
   pick "editorTheme", "Custom"
   check sPrefs["cScriptEditor,colorization,scheme"], "Custom", "one's own colours are the scheme"
   check sPrefs["cScriptEditor,colorization,schemedark"], empty, "Custom clears the old dark scheme"
   check sPrefs["cScriptEditor,editor,backgroundcolor"], "12,34,56", "Custom preserves the background"
   check sPrefs["cScriptEditor,editor,debugBackgroundcolor"], "30,30,30", "Custom gives the other one what it had in the dark"
   check there is a file tOwnFile, true, "there is a file of one's own colours"
   put false into sDark
   delete stack "ownSettings"
   revDeleteFolder tOwnFolder
   stop using stack (tRoot & "/ide/Toolset/libraries/revcommonlibrary.livecodescript")
   if sFailed then quit 1
   write "PASS editor theme preferences" & return to stdout
   quit
end startup
function oxtIDEAppearanceIsDark
   return sDark
end oxtIDEAppearanceIsDark
function oxtIDEGetPreference pKey
   return sPrefs[pKey]
end oxtIDEGetPreference
-- A setting of Preferences as its row shows it, and a new value for it
function setting pKey
   dispatch function "psValue" to stack "ownSettings" with pKey
   return the result
end setting
command pick pKey, pValue
   dispatch function "psSet" to stack "ownSettings" with pKey, pValue
   check the result, empty, pKey && pValue
end pick
command check pActual, pExpected, pName
   if pActual is not pExpected then
      write "FAIL " & pName & ": " & pActual & return to stdout
      put true into sFailed
   end if
end check

command oxtIDESetPreference pKey, pValue
   put pValue into sPrefs[pKey]
   set the pKey of stack "revPreferences" to pValue
end oxtIDESetPreference
-- (what Preferences asks for as it describes its settings)
function oxtEnvironmentIsWeb
   return false
end oxtEnvironmentIsWeb
function oxtIDELookAccents
   return "Default"
end oxtIDELookAccents
function oxtIDEDialogTextSizes
   return "Default"
end oxtIDEDialogTextSizes
function oxtScriptEditorMain
   return the long id of stack "revNewScriptEditor"
end oxtScriptEditorMain
function oxtListScriptEditors
   return empty
end oxtListScriptEditors
