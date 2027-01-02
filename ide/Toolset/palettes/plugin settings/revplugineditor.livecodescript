script "revPlugInEditor"
-- OXT-Beyond: Plugin Settings, in the look of Home and Learn.
--
-- A plugin is a stack in the Plugins folder of the IDE or of the user: a tool
-- that Development > Plugins lists. Here is when the IDE opens it, and how,
-- and which of the IDE's messages it gets. The window is revSettingsKit's:
-- the plugins at the left with a search, and at the right a page for the one
-- in front.
--
-- What is set is kept in the plugin's own stack, as it always was: in the
-- custom property set cREVLoadInfo, with "load" ("chosen", "startup" or
-- "shutdown"), "mode" ("palette", "modeless", "modal" or "invisible"),
-- "inMenu", and true for each message it gets. Where the stack's file cannot
-- have it, the user's preferences do (oxtIDESavePluginSettings).
--
-- This is a new window for the one LiveCode had (revplugineditor.rev). It
-- keeps the stack's name and everything that one set. Three messages that it
-- offered are not here, as nothing in the IDE sends them any more:
-- revMouseMove, revSelectionChanged, and revResizeStack, which is what
-- arrives for the one that is called oxtChangeWindowSize.

-- The size the window opens at the first time, and its smallest
constant kWidth = 860
constant kHeight = 640
constant kMinWidth = 720
constant kMinHeight = 440
-- How long after a change it is kept, so that several are kept at once
constant kSoon = 400

-- The plugins, by number: ["name"], ["path"], ["own"] (true when it is one of
-- the user's), ["info"] (its cREVLoadInfo, once ["read"] is true) and
-- ["scriptOnly"]; and the number of each path, which it keeps while the IDE
-- runs
local sPlugins, sNumbers
-- The names the sidebar has now, to know whether they are others, the
-- plugins that nothing can be read of now (plHidden), and the files that
-- the folders had
local sListed, sHidden, sFiles
-- The plugins that were changed and are not kept yet, and true while they are
-- being kept, when the message that they were is not news
local sChanged, sKeeping

################################################################################
#
# Opening and closing
#

on preOpenStack
   local tWas
   oxtIDEUseKit the long id of me, "revSettingsKit"
   set the label of me to "Plugin Settings"
   -- (with the stacks that were put into the folders, or taken out)
   plReadFolders
   put sListed & sHidden into tWas
   plTake oxtIDEGetPreference("cPluginSettingsSection")
   -- (a window that was closed still has the sidebar of then)
   if sListed & sHidden is not tWas and there is a graphic "sk_side" of me then
      tkRebuild true
   end if
   tkOpen oxtIDEGetPaletteRectPreference(the short name of me), kWidth, kHeight, kMinWidth, max(kMinHeight, skLeastHeight())
   skRefresh
end preOpenStack

on openStack
   tkOpened
   lkEnter "side"
   oxtIDESubscribe "idePluginsChanged"
   select after text of field "sk_search" of me
end openStack

on closeStack
   oxtIDEUnsubscribe "idePluginsChanged"
   plKeep
   oxtIDESetPreference "cPluginSettingsSection", plPath(skSection())
   plKeepRect
   tkClosed
end closeStack

on resizeStack
   plKeepRect
   pass resizeStack
end resizeStack

on moveStack
   plKeepRect
   pass moveStack
end moveStack

on resumeStack
   -- (a file may have come into the folders meanwhile, or gone from them, or
   -- a stack with a plugin's name)
   if the mode of me is not 0 then
      if oxtIDEGetAllPlugins() is not sFiles then
         plReadFolders
         plTakeAgain
      else if plAllHidden() is not sHidden then
         plTakeAgain
      end if
   end if
   pass resumeStack
end resumeStack

private command plKeepRect
   if the mode of me is not 0 then
      oxtIDESetPaletteRectPreference the short name of me
   end if
end plKeepRect

-- Another window, or a plugin itself, has changed what there is
on idePluginsChanged
   if sKeeping is not true then
      plTakeAgain
   end if
end idePluginsChanged

-- Has the IDE look again which plugins there are
private command plReadFolders
   put true into sKeeping
   oxtIDEUpdatePlugins
   put false into sKeeping
   put oxtIDEGetAllPlugins() into sFiles
end plReadFolders

private command plTakeAgain
   local tNumber, tWas
   if the mode of me is 0 then
      exit plTakeAgain
   end if
   repeat for each key tNumber in sPlugins
      if ("p" & tNumber) is not among the lines of sChanged then
         put false into sPlugins[tNumber]["read"]
      end if
   end repeat
   put sListed & sHidden into tWas
   plTake
   if sListed & sHidden is tWas then
      skRefresh
   else
      tkRebuild
   end if
end plTakeAgain

################################################################################
#
# What the window has
#

-- The messages that the IDE sends to plugins: the name each is asked for by,
-- what arrives, and when
private function plMessages
   return "revSelectedObjectChanged|revSelectedObjectChanged|Something else is selected" & return & \
         "revNewTool|revNewTool|Another tool is chosen" & return & \
         "revNameChanged|revNameChanged pNewName, pOldName|An object gets another name" & return & \
         "revIDChanged|revIDChanged pOldID, pNewID|An object gets another ID" & return & \
         "revMoveControl|revMoveControl|A control is moved" & return & \
         "revResizeControl|revResizeControl|A control gets another size" & return & \
         "revEditScript|revEditScript pObject|A script is opened in the Script Editor" & return & \
         "revPreOpenStack|revPreOpenStack|A stack opens" & return & \
         "revPreOpenCard|revPreOpenCard|A card opens" & return & \
         "revResumeStack|revResumeStack|Another window comes to the front" & return & \
         "revChangeWindowSize|revResizeStack|A window gets another size" & return & \
         "revSaveStackRequest|revSaveStackRequest|A stack is going to be saved" & return & \
         "revCloseStack|revCloseStack|A stack is closed" & return & \
         "revShutdown|revShutdown|The IDE quits"
end plMessages

-- Gives the kit the plugins there are, each as a section. The one whose file
-- is pFront comes to the front; without it the one that is there stays.
private command plTake pFront
   local tAll, tNames, tName, tPath, tNumber, tKey, tSk, tLine, tCount, tPlace, tFront, tUser, tOwn
   put oxtIDEPlugins() into tAll
   put the keys of tAll into tNames
   sort lines of tNames
   put "Plugin Settings" into tSk["title"]
   put "Stacks that help you work" into tSk["text"]
   put "puzzle" into tSk["icon"]
   put "Search plugins" into tSk["hint"]
   put true into tSk["many"]
   put "button" into tSk["row"]["add"]["kind"]
   put "Add a Plugin" & numToCodepoint(8230) into tSk["row"]["add"]["button"]
   put "plus" into tSk["row"]["add"]["icon"]
   put "Copies a stack's file into the folder of your plugins" into tSk["row"]["add"]["help"]
   put "add" into tSk["foot"]
   if not oxtEnvironmentIsWeb() then
      put "button" into tSk["row"]["folder"]["kind"]
      put "Open the Folder" into tSk["row"]["folder"]["button"]
      put "folder-open" into tSk["row"]["folder"]["icon"]
      put "Shows the folder of your plugins" into tSk["row"]["folder"]["help"]
      put "folder" & return & "add" into tSk["foot"]
   end if
   put oxtEnvironmentUserPluginsPath() & slash into tUser
   put empty into sListed
   put plAllHidden() into sHidden
   repeat for each line tName in tNames
      put tAll[tName]["path"] into tPath
      if sNumbers[tPath] is empty then
         put the number of elements of sNumbers + 1 into sNumbers[tPath]
      end if
      put sNumbers[tPath] into tNumber
      put "p" & tNumber into tKey
      put tPath begins with tUser into tOwn
      put tName into sPlugins[tNumber]["name"]
      put tPath into sPlugins[tNumber]["path"]
      put tOwn into sPlugins[tNumber]["own"]
      put tKey & tab & tName & return after sListed
      put tKey & return after tSk["sections"]
      if tPath is pFront then
         put tKey into tFront
      end if
      if tOwn then
         put "In the folder of your plugins" into tPlace
      else
         put "Comes with the IDE" into tPlace
      end if
      if tName is among the lines of sHidden then
         put "A stack with the same name is open. Close it and remove it from memory first." into tPlace
      end if
      put tName into tSk["section"][tKey]["label"]
      put "puzzle" into tSk["section"][tKey]["icon"]
      put tPlace into tSk["section"][tKey]["text"]
      put tKey & "_opening" & return & tKey & "_messages" & return & tKey & "_file" into tSk["section"][tKey]["cards"]
      -- when it opens, and how
      put "Opening" into tSk["card"][tKey & "_opening"]["title"]
      put tKey & "_when" & return & tKey & "_as" & return & tKey & "_menu" & return & tKey & "_now" into tSk["card"][tKey & "_opening"]["rows"]
      put "menu" into tSk["row"][tKey & "_when"]["kind"]
      put "Opens" into tSk["row"][tKey & "_when"]["label"]
      put "chosen|When you choose it" & return & "startup|When the IDE starts" & return & "shutdown|When the IDE quits" into tSk["row"][tKey & "_when"]["items"]
      put tKey & "_known" into tSk["row"][tKey & "_when"]["needs"]
      put "menu" into tSk["row"][tKey & "_as"]["kind"]
      put "Opens as" into tSk["row"][tKey & "_as"]["label"]
      put "A palette stays above other windows. A dialog has to be closed before anything else can be done." into tSk["row"][tKey & "_as"]["help"]
      put "palette|A palette" & return & "modeless|A window" & return & "modal|A dialog" & return & "invisible|Not visible" into tSk["row"][tKey & "_as"]["items"]
      put tKey & "_known" into tSk["row"][tKey & "_as"]["needs"]
      put "switch" into tSk["row"][tKey & "_menu"]["kind"]
      put "In the menu too" into tSk["row"][tKey & "_menu"]["label"]
      put "Development > Plugins. What opens when you choose it is always there." into tSk["row"][tKey & "_menu"]["help"]
      put tKey & "_itself" into tSk["row"][tKey & "_menu"]["needs"]
      put "button" into tSk["row"][tKey & "_now"]["kind"]
      put "Open it now" into tSk["row"][tKey & "_now"]["label"]
      put "Open" into tSk["row"][tKey & "_now"]["button"]
      put "play" into tSk["row"][tKey & "_now"]["icon"]
      -- what it is told
      put "Messages it gets" into tSk["card"][tKey & "_messages"]["title"]
      put "While the plugin is open, the IDE sends these to its card, when something happens in any window." into tSk["card"][tKey & "_messages"]["text"]
      put 0 into tCount
      repeat for each line tLine in plMessages()
         add 1 to tCount
         set the itemDelimiter to "|"
         put tKey & "_m" & tCount & return after tSk["card"][tKey & "_messages"]["rows"]
         put "switch" into tSk["row"][tKey & "_m" & tCount]["kind"]
         put item 3 of tLine into tSk["row"][tKey & "_m" & tCount]["label"]
         put item 2 of tLine into tSk["row"][tKey & "_m" & tCount]["help"]
         put item 1 of tLine into tSk["row"][tKey & "_m" & tCount]["also"]
         put tKey & "_known" into tSk["row"][tKey & "_m" & tCount]["needs"]
         set the itemDelimiter to comma
      end repeat
      delete the last char of tSk["card"][tKey & "_messages"]["rows"]
      -- where it is
      put "Its file" into tSk["card"][tKey & "_file"]["title"]
      put tKey & "_path" & return & tKey & "_kept" into tSk["card"][tKey & "_file"]["rows"]
      put "words" into tSk["row"][tKey & "_path"]["kind"]
      put "Where it is" into tSk["row"][tKey & "_path"]["label"]
      put "words" into tSk["row"][tKey & "_kept"]["kind"]
      put "Where these settings are kept" into tSk["row"][tKey & "_kept"]["label"]
      if not oxtEnvironmentIsWeb() then
         put return & tKey & "_show" after tSk["card"][tKey & "_file"]["rows"]
         put "button" into tSk["row"][tKey & "_show"]["kind"]
         put "To look at it, or to take it away" into tSk["row"][tKey & "_show"]["label"]
         put "Show in Folder" into tSk["row"][tKey & "_show"]["button"]
         put "folder-open" into tSk["row"][tKey & "_show"]["icon"]
      end if
   end repeat
   if sListed is empty then
      -- (there is a page then, which says so)
      put "none" into tSk["sections"]
      put "No plugins" into tSk["section"]["none"]["label"]
      put "puzzle" into tSk["section"]["none"]["icon"]
      put "A plugin is a stack that helps you work: add one, or put it into the folder." into tSk["section"]["none"]["text"]
      put "none" into tFront
   else
      delete the last char of tSk["sections"]
   end if
   -- (none of this has a value to put back: what a plugin has to begin with
   -- is what its author gave it)
   repeat for each key tKey in tSk["row"]
      put true into tSk["row"][tKey]["free"]
   end repeat
   skTake tSk, tFront
end plTake

-- The number of the plugin that a section or a row is of
private function plNumber pKey
   set the itemDelimiter to "_"
   return char 2 to -1 of item 1 of pKey
end plNumber

private function plPart pKey
   set the itemDelimiter to "_"
   return item 2 of pKey
end plPart

private function plPath pKey
   return sPlugins[plNumber(pKey)]["path"]
end plPath

-- Whether nothing can be read of a plugin, or kept in it: another stack with
-- its name is in memory, and the engine gives that one for the plugin's file
private function plHidden pName, pPath
   return pName is among the lines of the mainStacks and not oxtIDEIsStackOfFile(pName, pPath)
end plHidden

private function plAllHidden
   local tAll, tName, tHidden
   put oxtIDEPlugins() into tAll
   repeat for each key tName in tAll
      if plHidden(tName, tAll[tName]["path"]) then
         put tName & return after tHidden
      end if
   end repeat
   sort lines of tHidden
   return tHidden
end plAllHidden

-- What a plugin's stack says of when and how it opens, and the messages it
-- gets. It is read once: a stack that is not in memory comes from its file,
-- and is taken out again.
private function plInfo pNumber
   local tPath, tLocked, tWas
   if sPlugins[pNumber]["read"] is true then
      return sPlugins[pNumber]["info"]
   end if
   put sPlugins[pNumber]["path"] into tPath
   put empty into sPlugins[pNumber]["info"]
   put true into sPlugins[pNumber]["read"]
   put the lockMessages into tLocked
   lock messages
   put the mainStacks into tWas
   if there is a stack tPath and oxtIDEIsStackOfFile(tPath, tPath) then
      oxtIDEApplyPluginSettings tPath
      put the customProperties["cREVLoadInfo"] of stack tPath into sPlugins[pNumber]["info"]
      put the scriptOnly of stack tPath into sPlugins[pNumber]["scriptOnly"]
      plForget tPath, tWas
   end if
   set the lockMessages to tLocked
   return sPlugins[pNumber]["info"]
end plInfo

-- Takes a plugin's stack out of memory when it was not there before. (With
-- messages locked: nothing of the plugin runs.)
private command plForget pPath, pThere
   if the short name of stack pPath is not among the lines of pThere then
      set the cantDelete of stack pPath to false
      delete stack pPath
   end if
end plForget

################################################################################
#
# What the kit asks
#

function skGet pKey
   local tNumber, tPart, tInfo
   put plNumber(pKey) into tNumber
   put plPart(pKey) into tPart
   if sPlugins[tNumber] is not an array then
      return empty
   end if
   put plInfo(tNumber) into tInfo
   switch tPart
      case "when"
         if tInfo["load"] is "startup" or tInfo["load"] is "shutdown" then
            return tInfo["load"]
         end if
         return "chosen"
      case "known"
         return not plHidden(sPlugins[tNumber]["name"], sPlugins[tNumber]["path"])
      case "itself"
         -- (it opens by itself: whether it is in the menu too can be chosen)
         return tInfo["load"] is "startup" or tInfo["load"] is "shutdown"
      case "as"
         if tInfo["mode"] is among the items of "modeless,modal,invisible" then
            return tInfo["mode"]
         end if
         return "palette"
      case "menu"
         return not (tInfo["load"] is "startup" or tInfo["load"] is "shutdown") or tInfo["inMenu"] is true
      case "path"
         return sPlugins[tNumber]["path"]
      case "kept"
         if plHidden(sPlugins[tNumber]["name"], sPlugins[tNumber]["path"]) then
            return "This cannot be read now"
         end if
         if sPlugins[tNumber]["scriptOnly"] is true then
            return "In your preferences, as its file is a script and nothing else"
         end if
         if oxtIDEPluginSettingsSaved(sPlugins[tNumber]["path"]) is not empty then
            return "In your preferences, as its file cannot be changed"
         end if
         return "In the plugin itself"
      default
         if char 1 of tPart is "m" then
            return tInfo[plMessage(tPart)] is true
         end if
   end switch
   return empty
end skGet

-- The name of the message that the row "m3" is for
private function plMessage pPart
   set the itemDelimiter to "|"
   return item 1 of line (char 2 to -1 of pPart) of plMessages()
end plMessage

function skDefault pKey
   return empty
end skDefault

function skSet pKey, pValue
   local tNumber, tPart, tInfo
   put plNumber(pKey) into tNumber
   put plPart(pKey) into tPart
   if sPlugins[tNumber] is not an array then
      return empty
   end if
   put plInfo(tNumber) into tInfo
   switch tPart
      case "when"
         if pValue is not "chosen" and not skGet("p" & tNumber & "_itself") then
            -- (it was in the menu until now, and stays there)
            put true into tInfo["inMenu"]
         end if
         put pValue into tInfo["load"]
         break
      case "as"
         put pValue into tInfo["mode"]
         break
      case "menu"
         put pValue is true into tInfo["inMenu"]
         break
      default
         put pValue is true into tInfo[plMessage(tPart)]
   end switch
   put tInfo into sPlugins[tNumber]["info"]
   plSoon tNumber
   return empty
end skSet

command skDo pKey
   local tNumber, tWrong
   plKeep
   switch pKey
      case "add"
         plAdd
         exit skDo
      case "folder"
         plOpenFolder
         exit skDo
   end switch
   put plNumber(pKey) into tNumber
   switch plPart(pKey)
      case "now"
         oxtIDEOpenPlugin sPlugins[tNumber]["name"]
         break
      case "show"
         if there is a file (sPlugins[tNumber]["path"]) then
            show (sPlugins[tNumber]["path"]) in finder
            if the result is not empty then
               put "The system did not show it:" && the result into tWrong
            end if
         else
            put "The file is not there any more." into tWrong
         end if
         skSay pKey, tWrong
         break
   end switch
end skDo

################################################################################
#
# Keeping what was changed
#

-- Notes that a plugin was changed, which is kept in a moment: its file is
-- written once for several changes
private command plSoon pNumber
   local tLine
   if ("p" & pNumber) is not among the lines of sChanged then
      put "p" & pNumber & return after sChanged
   end if
   repeat for each line tLine in the pendingMessages
      if item 3 of tLine is "plKeepNow" then
         exit plSoon
      end if
   end repeat
   send "plKeepNow" to me in kSoon milliseconds
end plSoon

on plKeepNow
   local tAll
   plKeep
   if the mode of me is 0 then
      exit plKeepNow
   end if
   put oxtIDEPlugins() into tAll
   if the number of elements of tAll is not the number of lines of sListed then
      plTakeAgain
   else
      skRefresh
   end if
end plKeepNow

private command plKeep
   local tError
   if sChanged is empty then
      exit plKeep
   end if
   put true into sKeeping
   try
      plKeepThem
   catch tError
   end try
   put false into sKeeping
   if tError is not empty then
      throw tError
   end if
end plKeep

private command plKeepThem
   local tLine, tNumber, tPath, tLocked, tAll, tThere
   put sChanged into tAll
   put empty into sChanged
   put the lockMessages into tLocked
   put the mainStacks into tThere
   repeat for each line tLine in tAll
      put char 2 to -1 of tLine into tNumber
      put sPlugins[tNumber]["path"] into tPath
      lock messages
      if there is a stack tPath and oxtIDEIsStackOfFile(tPath, tPath) then
         set the customProperties["cREVLoadInfo"] of stack tPath to sPlugins[tNumber]["info"]
         set the lockMessages to tLocked
         oxtIDESavePluginSettings tPath
         lock messages
         plForget tPath, tThere
      end if
      set the lockMessages to tLocked
   end repeat
   -- the menu has it at once, and so have the plugins that are open
   oxtIDEUpdatePlugins
   send "oxtCloseUpdate" to stack "revFrontScriptLibrary"
end plKeepThem

################################################################################
#
# Another plugin
#

private command plAdd
   answer file "Which stack is the plugin?" with type "Stacks|oxtstack,livecode,rev,livecodescript|RSTK" or type "All files||"
   if it is not empty then
      plAddFile it
   end if
end plAdd

command plAddFile pFile
   local tName, tTo, tSpec, tWrong
   set the itemDelimiter to slash
   put the last item of pFile into tName
   put oxtEnvironmentUserPluginsPath() & slash & tName into tTo
   if tTo is not pFile and there is a file tTo then
      put "There is a plugin with this name already" into tSpec["heading"]
      put tName into tSpec["text"]
      put "Cancel" & return & "Replace It" into tSpec["buttons"]
      put "Cancel" into tSpec["cancel"]
      put "circle-help" into tSpec["icon"]
      if tkAsk(tSpec) is not "Replace It" then
         exit plAddFile
      end if
   end if
   oxtIDEAddPlugin pFile
   put the result into tWrong
   if tWrong is not empty then
      plTell "This did not become a plugin", tWrong
      exit plAddFile
   end if
   put oxtIDEGetAllPlugins() into sFiles
   plTakeAgain
   if sNumbers[tTo] is not empty then
      skGo "p" & sNumbers[tTo]
   end if
end plAddFile

private command plOpenFolder
   local tFolder
   put oxtEnvironmentUserPluginsPath() into tFolder
   if there is no folder tFolder then
      create folder tFolder
   end if
   launch document tFolder
   if the result is not empty then
      plTell "The system did not open the folder", tFolder
   end if
end plOpenFolder

-- Says that something did not work
private command plTell pWhat, pWhy
   local tSpec
   put pWhat into tSpec["heading"]
   put pWhy into tSpec["text"]
   put "OK" into tSpec["buttons"]
   put "OK" into tSpec["cancel"]
   put "triangle-alert" into tSpec["icon"]
   get tkAsk(tSpec)
end plTell
