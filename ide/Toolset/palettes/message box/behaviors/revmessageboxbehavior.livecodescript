script "revMessageBoxBehavior" with behavior "revPaletteBehavior"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026), Tom Perry (2024-2026), Emily-Elizabeth Howard (2026)
-- and docmeth02 (2026); its Git history and CHANGELOG.md say what changed.

##GH created 12/11/2014
##GH last updated 31/12/2014
global IDEBootTimeInSeconds
local tHideAsBooting
local tTempLeft
local tTempTop

local lSelectedCard, lCardHistoryPref
constant kHistoryMax = 200
constant kHalfMessageFieldHeight = 12.5
constant kExternalErrorCode = 0

local sLastMsg

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

on setAsBehavior pTarget
   set the behavior of pTarget to the long id of this me
   setBehaviors
end setAsBehavior

on setBehaviors
   dispatch "setAsBehavior" to oxtIDEFrameBehavior() with the long id of this me
end setBehaviors

on delayMBblendLevel
   set the blendlevel of stack "message box" to 99 -- a trick to make it invisible (without using visible or hide)
end delayMBblendLevel

on preopenstack
   -- additional checks to see if IDE is still booting when the message box is called (tperry 21-4-24)
   put false into tHideAsBooting
   if the cREVLaunching of stack "Home" is true then
      set the blendlevel of stack "message box" to 99
      put true into tHideAsBooting
   end if
   if the cREVLaunching of stack "Home" is false then
      set the blendlevel of stack "message box" to 0
      put false into tHideAsBooting
   end if
   pass preopenstack
end preopenstack

on openStack 
   --
   lock screen
   lock messages
   --set the zoomBox of this stack to false
   unlock messages
   clearFrameData
   
   ##GH : the labels will need localising
   #Navigation
   --frame item: Name                     Location   Type            Label                       Icon      Icon     Callback Message  Callback Target   Parameter
   addFrameItem "single line",             "header",  "navigation",   "Single Line",             "minus",  "minus",  "showCard",            the long id of me,  "Single Line"
   addFrameItem "multiple lines",        "header",  "navigation",   "Multiple Lines",        "reorder",   "reorder",   "showCard",           the long id of me,  "Multiple Lines"
   addFrameItem "global properties",   "header",  "navigation",   "Global Properties",   "file powerpoint alt",   "file powerpoint alt",  "showCard",            the long id of me,  "Global Properties"
   addFrameItem "global variables",     "header",  "navigation",   "Global Variables",     "file excel alt",   "file excel alt",  "showCard",            the long id of me,  "Global Variables"
   addFrameItem "pending messages", "header",  "navigation",  "Pending Messages", "envelope alt",   "envelope alt",  "showCard",            the long id of me,  "Pending Messages"
   addFrameItem "front scripts",           "header",  "navigation",  "Front Scripts",          "file",   "file",  "showCard",            the long id of me,  "Front Scripts"
   addFrameItem "back scripts",           "header",  "navigation",  "Back Scripts",           "paste",    "paste",  "showCard",            the long id of me,  "Back Scripts"
   addFrameItem "stacks in use",          "header",  "navigation",  "Stacks in Use",         "files alt",    "files alt",  "showCard",            the long id of me,  "Stacks in Use"
   
   #Actions - footers
   --frame item: Name                        Location   Type          Label                                  Icon         Icon     Callback Message      Callback Target
   addFrameItem "outputSource",          "footer",     "action",      "Show last output source",    "bullseye",     "bullseye",    "showOutputSource",the long id of me
   addFrameItem "lockDefaultStack",     "footer",     "action",      "Lock the defaultStack",         "unlock alt",     "unlock alt",    "lockDefaultStack",    the long id of me
   addFrameItem "unlockDefaultStack", "footer",     "action",      "Unlock the defaultStack",     "lock",     "lock",    "unlockDefaultStack",the long id of me
   addFrameItem "removeSelected",       "footer",     "action",     "Remove selected variable",    "trash",    "trash",     "removeSelected",     the long id of me
   addFrameItem "removeAll",               "footer",     "action",      "Remove all",                         "trash",     "trash",    "removeAll",              the long id of me
   addFrameItem "newGlobalVariable",  "footer",     "action",      "New global variable",            "file alt",    "file alt",    "addGlobalVariable",  the long id of me
   addFrameItem "update",                    "footer",     "action",      "Update pending messages", "refresh",    "refresh",    "updateMessages",     the long id of me
   addFrameItem "cancelAll",                 "footer",     "action",      "Cancel all messages",           "remove",    "remove",    "cancelAllMessages",  the long id of me
   addFrameItem "addStack",                 "footer",     "action",      "Add library stack",                "plus",    "plus",    "addLibraryStack",      the long id of me
   
   --GH : hiding footers as every footer is not necessary on all cards; footers are shown on releveant cards
   hideFrameItem "lockDefaultStack"
   hideFrameItem "unlockDefaultStack" 
   hideFrameItem "outputSource"
   hideFrameItem "removeSelected"
   hideFrameItem "removeAll"
   hideFrameItem "newGlobalVariable"
   hideFrameItem "update"
   hideFrameItem "cancelAll"
   hideFrameItem "addStack"
   
   #Preferences
   --frame item: Name                                            Location  Type              Label                                           Value Type  Value                                         Callback Message      Callback Target
   addFrameItem "ideMessageBox_autoupdate",           "header",  "preference",  "Auto Update Pending Messages",  "boolean",     "true,false",                                  "preferenceChanged",  the long id of me
   addFrameItem "ideMessageBox_intelligenceobject", "header",  "preference",  "Select Intelligence Object",            "enum",         "selectedObject,mouseControl",   "preferenceChanged",  the long id of me
   
   hiliteFrameItem "single line"
   showCard "Single Line"
   
   --if there is a stack currently being debugged then the debug mode is true, if no stack is currently being debugged then the debug mode is false
   oxtIDESetActiveStack
   
   local tIntelligence
   put oxtIDEGetPreference("ideMessageBox_intelligenceobject") into tIntelligence
   if tIntelligence is empty then
      put "selectedObject" into tIntelligence
   end if
   oxtIDESetPreference "ideMessageBox_intelligenceobject", "selectedObject"
   oxtIDEUpdateIntelligenceObject
   
   oxtIDESubscribe "idePreferenceChanged:cShowRevolutionStacks"
   oxtIDESubscribe "idePreferenceChanged:revPaletteFrameSize"
   oxtIDESubscribe "idePreferenceChanged:cScriptEditor,editor,backgroundcolor"
   oxtIDESubscribe "idePreferenceChanged:cScriptEditor,editor,hilitecolor"
   oxtIDESubscribe "idePreferenceChanged:cScriptEditor,editor,font"
   oxtIDESubscribe "idePreferenceChanged:cScriptEditor,editor,fontSize"
   
   oxtIDESubscribe "ideActiveStacksChanged"
   -- OXT-Beyond: the lists' rows follow a switch between light and dark
   oxtIDESubscribe "ideSystemAppearanceChanged"
   -- OXT-Beyond Experimental: and another colour chosen for the IDE
   oxtIDESubscribe "ideLookColorChanged"
   
   if oxtIDEGetPreference("revPaletteFrameSize") is empty then oxtIDESetPreference "revPaletteFrameSize", "small"
   
   local tMinHeight
   put 4*kHalfMessageFieldHeight + the headerHeight of me + the footerHeight of me into tMinHeight
   
   -- OXT-Beyond: the frames of Global Properties' and Global Variables'
   -- fields, on macOS
   oxtIDEPlainFieldFrames the long id of me
   
   lock messages
   set the minHeight of me to tMinHeight
   
   
   moveMsgBoxStack
   
   __UpdateMessageColors
   __UpdateMessageHilite
   __UpdateMessageFont
   if the cREVLaunching of stack "Home" is false then set the blendlevel of stack "message box" to 0 -- a trick to make it invisible (without using visible or hide)
   
   unlock messages
   unlock screen
   pass openstack
end openStack

on ideMsgChanged pTarget, pHandler, pLine, pMsg
   lock messages
   lock screen
   
   if the mode of me is 0 then
      go stack (the short name of me)
   end if
   
   local tField
   if the short name of this card of me is "Multiple Lines" then
      put the long id of field "results" of card "Multiple Lines" of me into tField
   else
      put the long id of field "results" of card "Single Line" of me into tField
   end if
   
   set the text of tField to pMsg
   
   -- PM-2015-06-26: [[ Bug 15478 ]] Make msg box to auto scroll
   local tLines, tHeight
   put the number of lines of the text of tField into tLines
   put the effective textHeight of tField into tHeight
   set the vScroll of tField to tLines * tHeight 
   
   put pTarget into sLastMsg["target"]
   put pHandler into sLastMsg["handler"]
   put pLine into sLastMsg["line"]
   
   unlock screen
   unlock messages
end ideMsgChanged


--PM-2016-04-29: [[ Bug 17534 ]] Make sure the correct handler is called
on moveMsgBoxStack
   --set the position of the stack as a custom property so when it is reopened/different card is selected it remains in the same location
   set the cREVLeft of me to the left of me
   set the cREVTop of me to the top of me
end moveMsgBoxStack

on closeStack
   moveMsgBoxStack
end closeStack

command setUpDataView
   --setting up a data view for cards "Pending Messages","Front Scripts", "Back Scripts" and "Pending Messages"
   
   lock screen
   local theStylesA
   
   set the behavior of group "objectList" of me to oxtIDEDataViewBehavior()
   send "ResetView" to group "objectList" of me
   
   put the long id of group "pendingMessagesRow" of card "templates" of me into theStylesA["pendingMessages"]
   put the long id of group "frontScriptsRow" of card "templates" of me into theStylesA["frontScripts"]
   put the long id of group "frontScriptsRow" of card "templates" of me into theStylesA["backScripts"]
   put the long id of group "stacksRow" of card "templates" of me into theStylesA["stacksInUse"]
   
   set the viewProp["row style templates"] of group "objectList" of me to theStylesA
   
   set the viewProp["hilite color"] of group "objectList" of me to oxtIDEColor("dataView_hiliteColor")
   set the viewProp["background color"] of group "objectList" of me to oxtIDEListGround(the long id of me)
   -- OXT-Beyond: dark rows in the dark appearance, under the rows' text
   -- (text_1 and text_3), which is white there
   set the viewProp["row color"] of group "objectList" of me to oxtIDEColor("dataView_themedRowColor")
   set the viewProp["alternate row color"] of group "objectList" of me to oxtIDEColor("dataView_themedRowAlternateColor")
   
   set the viewProp["fixed row height"] of group "objectList" of me to "true"
   set the viewProp["row height"] of group "objectList" of me to 24
   set the viewProp["cache"] of group "objectList" of me to "none"
   unlock screen
end setUpDataView

-- OXT-Beyond: the desktop switched between light and dark. The lists
-- (Front Scripts, Back Scripts, Pending Messages and Stacks in Use) take
-- their rows' colours and their text's when a card opens (its
-- preOpenCard), so the one shown is set up and drawn again as it is
-- there; before, it kept the other appearance's colours until another
-- card was shown. The others are done when they open, as before. (This
-- arrives in 0 milliseconds, with another stack perhaps the defaultStack,
-- and the cards' scripts name some of their fields plainly, so the
-- Message Box is the defaultStack meanwhile.)
on ideSystemAppearanceChanged
   local tOldDefault
   __RecolorizeMessages
   __UpdateMessageHilite
   switch lSelectedCard
      case "Front Scripts"
      case "Back Scripts"
      case "Pending Messages"
      case "Stacks in Use"
         if the short name of this card of me is not lSelectedCard then break
         put the defaultStack into tOldDefault
         set the defaultStack to the short name of me
         lock screen
         setUpDataView
         send "getDataArray" to card lSelectedCard of me
         send "renderView" to group "objectList" of card lSelectedCard of me
         unlock screen
         if there is a stack tOldDefault then set the defaultStack to tOldDefault
         break
   end switch
end ideSystemAppearanceChanged

-- OXT-Beyond Experimental: another colour was chosen for the IDE
on ideLookColorChanged
   ideSystemAppearanceChanged
end ideLookColorChanged

-- OXT-Beyond: the script typed in the Message Box (the Single Line
-- message and the Multiple Lines script) keeps the colours it was given
-- when it was typed, and those come from the Script Editor's scheme for
-- the appearance of that moment (oxtSEColorizeField: the light one in the
-- light appearance, "dark mode" in the dark one). After a switch from
-- light to dark its words stayed olive, purple, navy and black on the now
-- dark field, and after a switch back they stayed light on white (seth,
-- the web IDE, 2026-11-08). Both are coloured again here, with the scheme
-- for the new appearance; oxtSEColorizeField also gives the engine that
-- scheme, which the Multiple Lines script's own colouring
-- (scriptColorize) then uses. The autocomplete hint stays grey, as it is
-- drawn. Nothing changes while the appearance stays as it is.
command __RecolorizeMessages
   local tField
   if there is a field "message" of card "Single Line" of me then
      put the long id of field "message" of card "Single Line" of me into tField
      if the text of tField is not empty then
         dispatch "oxtSEColorizeField" to stack "revSEUtilities" with tField
      end if
   end if
   if there is a field "script" of card "Multiple Lines" of me then
      put the long id of field "script" of card "Multiple Lines" of me into tField
      if the text of tField is not empty then
         dispatch "oxtSEColorizeField" to stack "revSEUtilities" with tField
      end if
   end if
end __RecolorizeMessages

command showCard pCard
   lock screen
   put pCard into lSelectedCard
   go to card lSelectedCard
   ##GH : will need localising
   --set the title of this stack to oxtIDELocalisedString("Message Box" && "(" & lSelectedCard & ")")
   set the title of me to "Message Box" && "(" & lSelectedCard & ")"
   
   --get message history for Single Line and Multiple Lines
    if pCard is among the items of "Single Line,Multiple Lines" then 
      replace space with "" in pCard
      put "IDE" & pCard & "MessageHistory" into lCardHistoryPref
   end if
   unlock screen
end showCard

command lockDefaultStack
   --locks the default stack to the stack selected in the "Open STacks" button
   lock screen
   local tActiveStack
   put oxtIDEGetPreference("IDEActiveStack") into tActiveStack
   oxtIDESetPreference "IDELockedToStack",true
   oxtIDESetPreference "IDELinkedToStack",tActiveStack
   hideFrameItem "lockDefaultStack"
   showFrameItem "unlockDefaultStack"
   oxtIDESetActiveStack
   unlock screen
end lockDefaultStack

command unlockDefaultStack
   --default stack is not locked
   lock screen
   oxtIDESetPreference "IDELockedToStack",false
   oxtIDESetPreference "IDELinkedToStack",empty
   hideFrameItem "unlockDefaultStack"
   showFrameItem "lockDefaultStack"
   oxtIDESetActiveStack
   positionOpenStacksButton
   unlock screen
end unlockDefaultStack

command showOutputSource
   --opens the script at the line that has put something into the message box
   global gRevDevelopment
   if not exists(sLastMsg["target"]) or \
         oxtIDEObjectIsOnIDEStack(sLastMsg["target"]) and not gRevDevelopment then
      exit showOutputSource
   end if
   
   edit script of sLastMsg["target"] at sLastMsg["line"]
end showOutputSource

on removeSelected
   if lSelectedCard is not "Global Variables" then exit removeSelected
   
   local tSelectedVar, tDoString
   put line (the hilitedLine of field "type" of card "Global Variables" of me) of field "type" of card "Global Variables" of me into tSelectedVar
   ##will need localising
   answer warning "Are you sure you want to delete the global variable" && tSelectedVar & "?" with "Yes" or "No"
   if it is "Yes" then
      lock screen
      put "global" && tSelectedVar & cr & "delete global" && quote & tSelectedVar & quote into tDoString
      do tDoString
      oxtIDEUpdateGlobalVariables
      disableFrameItem "removeSelected"
      unlock screen
   end if
end removeSelected
   
command removeAll
   lock screen
   switch lSelectedCard
      case "Front Scripts"
         --remove all front scripts from the front
         local tFrontScripts, tFrontScript
         put the cREVFrontScripts of me into tFrontScripts
         if oxtIDERequireWarning(tFrontScripts) is true then
            ##GH : will need localising
            --answer warning oxtIDELocalisedString("Are you sure you want to remove all front scripts? & cr & cr & "Some of the front scripts belong to the IDE and removing them could cause the IDE to become unstable") with \
               --oxtIDELocalisedString("Yes") or oxtIDELocalisedString("No")
            --if it is "No" then exit removeAll
            answer warning "Are you sure you wish to remove all front scripts?" & cr & cr & \
                  "Some of the front scripts belong to the IDE and removing them could cause the IDE to become unstable." with "Yes" or "No"
            if it is "No" then exit removeAll
         end if
         repeat for each line tFrontScript in tFrontScripts
            remove script of tFrontScript from front
         end repeat
         oxtIDEUpdateFrontScripts
         break
         
      case "Back Scripts"
         --remove all back scripts from the back
         local tBackScripts, tBackScript
         put the cREVBackScripts of me into tBackScripts
         if oxtIDERequireWarning(tBackScripts) is true then
            ##will need localising
            --answer warning oxtIDELocalisedString("Are you sure you wish to remove all back scripts?" & cr & cr & "Some of the back scripts belong to the IDE and removing them could cause the IDE to become unstable.") with \
               --oxtIDELocalisedString("Yes") or oxtIDELocalisedString("No")
            --if it is "No" then exit removeAll
            answer warning "Are you sure you wish to remove all back scripts?" & cr & cr & \
                  "Some of the back scripts belong to the IDE and removing them could cause the IDE to become unstable." with "Yes" or "No"
            if it is "No" then exit removeAll
         end if
         repeat for each line tBackScript in tBackScripts
            remove script of tBackScript from back
         end repeat
         oxtIDEUpdateBackScripts
         break
         
      case "Stacks in Use"
         --stop using all stacks in use
         local tStacksInUse, tStack
         put the stacksInUse into tStacksInUse
         repeat for each line tStack in tStacksInUse
            stop using stack tStack
         end repeat
         oxtIDEUpdateStacksInUse
         break
   end switch
   unlock screen
end removeAll

on oxtIDEFocusOnMessageBox pChar
   if lSelectedCard is among the items of "Single Line,Multiple Lines" then
      if there is a field "message" of card lSelectedCard then
         focus on field "message" of card lSelectedCard
      else
         focus on field "script" of card lSelectedCard
      end if
      put pChar into the selectedChunk
   end if
end oxtIDEFocusOnMessageBox

command scriptAction pID, pName
   switch the short name of the target
      case "scriptLines"
         edit the script of pID
         break
      case "behaviorScriptLines"
         edit the script of the behavior of pID
         break
      case "remove selected"
         switch lSelectedCard
            case "Front Scripts"
               if oxtIDERequireWarning(pID) is true then
                  ##GH : will need localising
                  --answer warning revIDELocalisedConstructedString("Are you sure you want to remove the selected front script [lineOfField]?" & return & "The selected script belongs to the IDE and removing it could make the IDE unstable.",pName) with oxtIDELocalisedString("Yes") and oxtIDELocalisedString("No")
                  answer warning "Are you sure you want to remove the selected front script" && pName & "?" & cr & cr & \
                        "The selected back script belongs to the IDE and removing it could cause the IDE to become unstable." with "Yes" or "No"
                  if it is "No" then break
               end if
               remove script of pID from front
               oxtIDEUpdateFrontScripts
               break
            case "Back Scripts"
               if oxtIDERequireWarning(pID) is true then
                  ##GH : will need localising
                  --answer warning revIDELocalisedConstructedString("Are you sure you want to remove the selected backscript [lineOfField]?" & return & "The selected script belongs to the IDE and removing it could make the IDE unstable.",pName) with oxtIDELocalisedString("Yes") and oxtIDELocalisedString("No")
                  answer warning "Are you sure you want to remove the selected back script" && pName & "?" & cr & cr & \
                        "The selected back script belongs to the IDE and removing it could cause the IDE to become unstable." with "Yes" or "No"
                  if it is "No" then break
               end if
               remove script of pID from back
               oxtIDEUpdateBackScripts
               break
         end switch
      default
         break
   end switch
end scriptAction

-- OXT-Beyond: the words pText at the start of a row, in its field pField
-- between pLeft and pRight. Where there is no room for all of them they end
-- in an ellipsis, and all of them are the field's tooltip. A long name ran
-- into the number of lines beside it, on a Mac most of all, where the
-- letters are wider.
command fitRowText pField, pText, pLeft, pRight
   local tRoom, tFits, tTooMany, tCount
   
   put max(0, pRight - pLeft) into tRoom
   set the text of pField to pText
   set the tooltip of pField to empty
   if the formattedWidth of pField > tRoom then
      put 0 into tFits
      put the number of chars of pText into tTooMany
      repeat while tTooMany - tFits > 1
         put (tFits + tTooMany) div 2 into tCount
         set the text of pField to char 1 to tCount of pText & numToCodepoint(8230)
         if the formattedWidth of pField > tRoom then
            put tCount into tTooMany
         else
            put tCount into tFits
         end if
      end repeat
      set the text of pField to char 1 to tFits of pText & numToCodepoint(8230)
      set the tooltip of pField to pText
   end if
   set the width of pField to min(tRoom, the formattedWidth of pField)
   set the left of pField to pLeft
end fitRowText

command addGlobalVariable
   local tNewVariable
   if lSelectedCard is not "Global Variables" then exit addGlobalVariable
   
   ##GH : will need localising
   --ask oxtIDELocalisedString("Enter the name of the new variable:")
   ask "Enter the name of the new variable:"
   put it into tNewVariable
   if the result is "cancel" then exit addGlobalVariable
   
   --the new variable must not be empty or contain more than one word
   if tNewVariable is empty then exit addGlobalVariable
   if the number of words in tNewVariable > 1 then 
      beep
      ##GH : will need localising
      --answer oxtIDELocalisedString("The name of the variable must be a single word only")
      answer "The name of the variable must be a single word only"
      addGlobalVariable "Global Variables"
   end if
   
   oxtIDEAddGlobal tNewVariable,"Global Variables"
end addGlobalVariable

command oxtIDEAddGlobal pNewGlobal, pCard
   local tDoString
   if pCard is not "Global Variables" then exit oxtIDEAddGlobal
   
   put "global" && pNewGlobal & return & "put empty into" && pNewGlobal into tDoString
   do tDoString
   lock messages
   set the hilitedLine of field "type" to lineOffset(pNewGlobal, field "type")
   unlock messages
   oxtIDEUpdateGlobalVariables
end oxtIDEAddGlobal

command updateMessages
   lock screen
   oxtIDEPendingMessagesRefresh
   unlock screen
end updateMessages

command cancelAllMessages
   local tPendingMessages, tMessage
   if lSelectedCard is not "Pending Messages" then exit cancelAllMessages
   
   put the cREVPendingMessages of me into tPendingMessages
   repeat for each line tMessage in tPendingMessages
      cancel item 1 of tMessage
   end repeat
   
   lock screen
   oxtIDEPendingMessagesRefresh
   disableFrameItem "cancelAll"
   unlock screen
end cancelAllMessages

command addLibraryStack
   local tNewLibStack
   modal stack "revAddLibraryStack"
   
   if the cREVResult of stack "revAddLibraryStack" is not "OK" then exit addLibraryStack
   put the cREVStack of stack "revAddLibraryStack" into tNewLibStack
   if tNewLibStack is among the lines of stacksInUse then
      beep
      ##GH : will need localising
      --answer error revIDELocalisedConsructedString("Stack [stack] has already been placed into the message path",tNewLibStack)
      answer error "Stack" && tNewLibStack && "has already been placed into the message path."
      exit addLibraryStack
   end if
   
   lock screen
   lock messages
   start using stack tNewLibStack
   go card "Stacks in Use"
   oxtIDEUpdateStacksInUse
   unlock messages
   unlock screen
end addLibraryStack

on preferenceChanged pPreference, pValue
   lock screen
   switch pPreference
      case "ideMessageBox_autoupdate"
         local tOldValue
         put oxtIDEGetPreference(pPreference) into tOldValue
         oxtIDESetPreference pPreference, not(tOldValue)
         oxtIDEPendingMessagesRefresh
         break
      case "ideMessageBox_intelligenceobject"
         oxtIDESetPreference pPreference, pValue
         oxtIDEUpdateIntelligenceObject
         break
   end switch
   unlock screen
end preferenceChanged 

on idePreferenceChanged pPreference, pValue
   lock screen
   switch pPreference
      case "cShowRevolutionStacks"
         switch lSelectedCard
            case "Global Variables"
               oxtIDEUpdateGlobalVariables
               break
            case "Pending Messages"
               oxtIDEPendingMessagesRefresh
               break
            case "Front Scripts"
               oxtIDEUpdateFrontScripts
               break
            case "Back Scripts"
               oxtIDEUpdateBackScripts
               break
         end switch
         break
      case "revPaletteFrameSize"
         send "resizeStack" to card lSelectedCard of me
         positionOpenStacksButton
         break
      case "cScriptEditor,editor,backgroundcolor"
         __UpdateMessageColors
         __UpdateMessageHilite
         break
      case "cScriptEditor,editor,hilitecolor"
         __UpdateMessageHilite
         break
      case "cScriptEditor,editor,font"
      case "cScriptEditor,editor,fontSize"
         __UpdateMessageFont
         break
      default
         break
   end switch
   unlock screen
end idePreferenceChanged

private command __UpdateMessageFont
   local tFont, tSize
   put oxtIDEGetPreference("cScriptEditor,editor,font") into tFont
   put oxtIDEGetPreference("cScriptEditor,editor,fontSize") into tSize
   
   set the textFont of field "script" of card "Multiple Lines" of me to tFont
   set the textFont of field "message" of card "Single Line" of me to tFont
   set the textFont of field "auto complete" of card "Single Line" of me to tFont
   set the textSize of field "script" of card "Multiple Lines" of me to tSize
   set the textSize of field "message" of card "Single Line" of me to tSize
   set the textSize of field "auto complete" of card "Single Line" of me to tSize
   
   dispatch "layoutCard" to card "Single Line" of me
end __UpdateMessageFont

private command __UpdateMessageColors
   local tColor
   put oxtIDEGetPreference("cScriptEditor,editor,backgroundcolor") into tColor
   set the backgroundColor of field "auto complete" of card "Single Line" of me to tColor
   set the backgroundColor of field "script" of card "Multiple Lines" of me to tColor
end __UpdateMessageColors

-- OXT-Beyond: the selection in the script typed in the Message Box (the
-- Single Line message and the Multiple Lines script) is drawn in the
-- Script Editor's highlight colour, its "editor,hilitecolor" preference
-- as the Script Editor reads it (oxtSEGetPreference: the one saved, or
-- its default, empty on macOS and 178,180,191 elsewhere, which on a dark
-- background is a dark grey-blue). Empty is the engine's own highlight,
-- which follows the appearance. So it is asked for again when the
-- appearance or the background changes. Before, both
-- fields kept a hiliteColor saved in the stack, much too light under the
-- dark scheme's light words in the dark appearance (bwmilby, the forum,
-- 2026-11-09). With no Script Editor library loaded the colour is empty.
private command __UpdateMessageHilite
   local tColor
   if there is a stack "revSEUtilities" then
      dispatch "oxtSEGetPreference" to stack "revSEUtilities" with "editor,hilitecolor"
      if it is "handled" then
         put the result into tColor
      end if
   end if
   if there is a field "message" of card "Single Line" of me then
      set the hiliteColor of field "message" of card "Single Line" of me to tColor
   end if
   if there is a field "script" of card "Multiple Lines" of me then
      set the hiliteColor of field "script" of card "Multiple Lines" of me to tColor
   end if
end __UpdateMessageHilite

command positionOpenStacksButton
   lock screen
   
   local tSize, tTextSize, tMargin, tLeft, tWidth, tBottom, tHeight, tXLoc, tYLoc, tPadding, tIcon
   
   put oxtIDEGetPreference("revPaletteFrameSize") into tSize
   switch tSize
      case "large"
         put 12 into tTextSize
         put 18 into tPadding
         put 172081 into tIcon
         break
      case "medium"
         put 11 into tTextSize
         put 16 into tPadding
         put 172080 into tIcon
         break
      case "small"
         put 10 into tTextSize
         put 14 into tPadding
         put 172079 into tIcon
         break
   end switch
   
   lock messages
   if there is a group "Stacks" of this card of me then
      set the showBorder of button "Open Stacks" of group "Stacks" of me to true
      set the opaque of button "Open Stacks" of group "Stacks" of me to false
      set the textsize of button "Open Stacks" of group "Stacks" of me to tTextSize
      set the icon of button "Open Stacks" of group "Stacks" of me to tIcon
      -- OXT-Beyond: in the dark appearance a light one
      oxtIDEIconsForAppearance the long id of button "Open Stacks" of group "Stacks" of me
      set the height of button "Open Stacks" to barHeight(tSize)
      if there is an image id tIcon of group "Stacks" of me then
         __LevelStackName the long id of button "Open Stacks" of group "Stacks" of me, the long id of image id tIcon of group "Stacks" of me
      end if
      set the width of button "Open Stacks" of group "Stacks" of me to (the formattedWidth of button "Open Stacks" of group "Stacks" of me) + tPadding
      put the formattedWidth of button "Open Stacks" of group "Stacks" of me into tWidth
      set the left of button "Open Stacks" to barRight(tSize) + 5
      set the bottom of button "Open Stacks" to barHeight(tSize)
      set the height of graphic "pipe" to barHeight(tSize)
      set the left of graphic "pipe" to barRight(tSize) + 5
      set the bottom of graphic "pipe" to barHeight(tSize)
   end if 
   
   try
      set the layer of group "background" of card 1 of me to bottom
   end try
   unlock messages
   
   unlock screen
end positionOpenStacksButton

-- OXT-Beyond: on a Mac the engine draws the words of a button 2 points above
-- its middle, where those of a push button have to be. In this strip the name
-- of the stack stood that much too high beside its picture, pPicture. There
-- the picture hangs from the top margin, at the height it has elsewhere, and
-- the margins put the middle that the words go by 2 points lower. (A border
-- of 1 and a margin of 3 leave both where they are from left to right.)
private command __LevelStackName pButton, pPicture
   local tTop
   if the platform is not "MacOS" then exit __LevelStackName
   put (the height of pButton - the height of pPicture) div 2 - 1 into tTop
   set the borderWidth of pButton to 1
   set the iconGravity of pButton to "topLeft"
   set the margins of pButton to 3, tTop, 4, tTop - 4
end __LevelStackName

function oxtIDEAutoComplete pSearchTerm
   local tMessageHistory, tNumChars, tLine, tMatchesList
   put oxtIDEGetPreference("IDESingleLineMessageHistory") into tMessageHistory
   put number of chars of pSearchTerm into tNumChars
   put empty into tMatchesList
   if tMessageHistory is not empty then
      repeat for each line tLine in tMessageHistory
         if char 1 to tNumChars of tLine is pSearchTerm then put tLine & return after tMatchesList
      end repeat
   end if
   return tMatchesList
end oxtIDEAutoComplete

command oxtIDEAcceptAutoComplete
   if lSelectedCard is not "Single Line" then exit oxtIDEAcceptAutoComplete
   if field "auto complete" is empty then exit oxtIDEAcceptAutoComplete
   
   lock screen
   lock messages
   put field "auto complete" into field "message" of card "Single Line" of me
   put empty into field "auto complete" of card "Single Line" of me
   select after field "message" of card "Single Line" of me
   dispatch "oxtSEColorizeField" to stack "revSEUtilities" with the long id of field "message" of card "Single Line" of me
   unlock messages
   unlock screen
end oxtIDEAcceptAutoComplete

command oxtIDEConsoleHistoryAdd pScript
   local tMessageHistory, tLine, tCount, tInHistory
   if pScript is empty then exit oxtIDEConsoleHistoryAdd
   
   put oxtIDEGetPreference(lCardHistoryPref) into tMessageHistory
   
   --check if pScript is already in the message history and remove it if it is
   put 0 into tCount
   repeat for each line tLine in tMessageHistory
      add 1 to tCount
      if tLine is pScript then 
         put true into tInHistory
         exit repeat
      end if
   end repeat
   if tInHistory is true then delete line tCount of tMessageHistory
   
   --add pScript to the top of the message history
   put pScript & return before tMessageHistory
   if the number of lines in tMessageHistory > kHistoryMax then delete line (kHistoryMax+1) to -1 of tMessageHistory
   oxtIDESetPreference lCardHistoryPref,tMessageHistory
end oxtIDEConsoleHistoryAdd

command ideMessageBoxExecuteScript pScript
   lock messages
   if exists(card lSelectedCard of me) then 
      put empty into field "results" of card lSelectedCard of me
   end if
   unlock messages
   
   if lSelectedCard is "Single Line" then put empty into field "auto complete" of card lSelectedCard of me
   if pScript is empty then exit ideMessageBoxExecuteScript
   
   local tDefaultStack
   put oxtIDEGetPreference("IDEActiveStack") into tDefaultStack
   
   local tIntelligencePref, tIntelligenceObject
   put the cREVIntelligenceObject of me into tIntelligencePref
   
   try
      do "put the long id of the" && tIntelligencePref && "into tIntelligenceObject"
   catch tError
      if there is a stack tDefaultStack then
         put the long id of stack tDefaultStack into tIntelligenceObject
      end if
   end try
   
   local tValidScript
   ideExecuteScript pScript, tIntelligenceObject, ideIsDebugging(), tValidScript
   if the result is not empty then
      put ideMessageBoxFormatErrorForDisplay(the result, "compile error") into field "results" of card lSelectedCard of me
   else if it is not empty then
      put ideMessageBoxFormatErrorForDisplay(it, "execution error") into field "results" of card lSelectedCard of me
   end if
   
   return tValidScript
end ideMessageBoxExecuteScript 
   
function ideMessageBoxFormatErrorForDisplay pErrorTrace, pErrorType
   --if there is an error, then this will be formatted and then displayed in the results field
   ##GH : will need localising
   local tError, tErrorDisplay, tLineNum
   put line 1 of pErrorTrace into tError
   if item 1 of tError is a number and item 1 of tError >= 0 then
      if pErrorType is "compile error" then
         put "Script compile error:" & cr & "Error description:" && oxtIDELookupError("compilation", pErrorTrace) into tErrorDisplay
      else
         put "Message execution error:" & cr & "Error description:" && oxtIDELookupError("execution", pErrorTrace)  & cr & \
               "Hint:" && item 4 to -1 of line 1 of tError into tErrorDisplay
      end if
   else
      put tError into tErrorDisplay
   end if 
   return tErrorDisplay
end ideMessageBoxFormatErrorForDisplay

private command __UpdateIntelligenceDisplay
   -- OXT-Beyond: a Message Box that is closed shows none of this, and does it
   -- when it opens (openStack). It took 20 milliseconds and more each time a
   -- stack came to the front, an object was selected or one got another name
   if the mode of me is 0 then
      exit __UpdateIntelligenceDisplay
   end if
   lock screen
   local tIntelligence
   put oxtIDEGetPreference("ideMessageBox_intelligenceobject") into tIntelligence
   lock messages
   try
      do "get the long id of the" && tIntelligence
   catch tError
   end try
   global gRevDevelopment
   if it is empty or it begins with "stack" or \
         (not gRevDevelopment and oxtIDEObjectIsOnIDEStack(it)) then
      local tCard
      put the short name of this card of me into tCard
      if tCard is "Single Line" or tCard is "Multiple Lines" then
         oxtIDESetActiveStack
      end if
   else
      local tControl
      put the name of it into tControl
      set the label of button "Open Stacks" of group "Stacks" of card "Single Line" of me to tIntelligence & ": " & tControl
      enable button "Open Stacks" of group "Stacks" of card "Single Line" of me
   end if
   positionOpenStacksButton
   unlock messages
   unlock screen
end __UpdateIntelligenceDisplay

on ideSelectedObjectChanged
   __UpdateIntelligenceDisplay
end ideSelectedObjectChanged

on ideMouseMove
   __UpdateIntelligenceDisplay
end ideMouseMove

command oxtIDEUpdateIntelligenceObject
   local tIntelligence
   put oxtIDEGetPreference("ideMessageBox_intelligenceobject") into tIntelligence
   
   if tIntelligence is "selectedObject" then 
      oxtIDESubscribe "ideSelectedObjectChanged"
      oxtIDEUnsubscribe "ideMouseMove"
   else if tIntelligence is "mouseControl" then
      oxtIDESubscribe "ideMouseMove"
      oxtIDEUnsubscribe "ideSelectedObjectChanged"
   end if
   
   set the cREVIntelligenceObject of me to tIntelligence
   __UpdateIntelligenceDisplay
end oxtIDEUpdateIntelligenceObject

on ideActiveStacksChanged
   __UpdateIntelligenceDisplay
end ideActiveStacksChanged

command oxtIDESetActiveStack
   local tMode, tTraceStack, tLock, tLink, tTopStack
   
   lock screen
   put oxtIDEGetPreference("IDEDebugMode") into tMode
   if tMode is true and the traceStack is not empty then
      put the short name of the traceStack into tTraceStack
      oxtIDESetPreference "IDEActiveStack",tTraceStack
      disableFrameItem "lockDefaultStack"
      disableFrameItem "unlockDefaultStack"
      lock messages
      set the label of button "Open Stacks" of group "Stacks" of me to tTraceStack
      disable button "Open Stacks" of group "Stacks" of me 
      unlock messages
   else
      put oxtIDEGetPreference("IDELockedToStack") into tLock
      put oxtIDEGetPreference("IDELinkedToStack") into tLink
      enableFrameItem "lockDefaultStack"
      enableFrameItem "unlockDefaultStack"
      
      if tLock is true and there is a stack tLink then 
         oxtIDESetPreference "IDEActiveStack",tLink
         lock messages
         set the label of button "Open Stacks" of group "Stacks" of me to tLink
         enable button "Open Stacks" of group "Stacks" of me
         unlock messages
      else
         put the short name of the topStack into tTopStack
         oxtIDESetPreference "IDEActiveStack",tTopStack
         preferenceChanged "ideMessageBox_lockdefaultstack", true
         lock messages
         set the label of button "Open Stacks" of group "Stacks" of me to tTopStack
         unlock messages
         enable button "Open Stacks" of group "Stacks" of me
      end if
   end if
   unlock screen
end oxtIDESetActiveStack 

command oxtUpdateActiveStack pOldName, pNewName
   if oxtIDEGetPreference("IDELockedToStack") is false then
      send "oxtSetActiveStacks" to stack "revfrontscriptlibrary"
      exit oxtUpdateActiveStack
   end if
   
   if oxtIDEGetPreference("IDELinkedToStack") is pOldName then
      lock screen
      local tDefaultStack
      lock messages
      put the defaultStack into tDefaultStack
      set the defaultStack to "message"
      unlock messages
      oxtIDESetPreference "IDELinkedToStack",pNewName
      oxtIDESetPreference "IDEActiveStack",pNewName
      lock messages
      set the label of button "Open Stacks" of group "Stacks" to pNewName
      set the defaultStack to tDefaultStack
      unlock messages
      unlock screen
   end if
end oxtUpdateActiveStack

command oxtIDEUpdateGlobalVariables
   local tVariableNames, tShow, tFilteredVariables
   
   put oxtIDEGlobalVariables() into tVariableNames
   replace comma with return in tVariableNames
   sort tVariableNames
   put oxtIDEGetPreference("cShowRevolutionStacks") into tShow
   
   if tShow is false then
      repeat for each line tLine in tVariableNames
         if char 1 to 4 of tLine is "gREV" then next repeat
         else put tLine & return after tFilteredVariables
      end repeat
      delete last char of tFilteredVariables
   else put tVariableNames into tFilteredVariables
   
   lock screen
   put tFilteredVariables into field "type" of card "Global Variables" of me
   put empty into field "contents" of card "Global Variables" of me
   set the cREVFullText of field "type" of card "Global Variables" of me to tFilteredVariables
   unlock screen
end oxtIDEUpdateGlobalVariables

command oxtIDEPendingMessagesRefresh
   lock screen
   send "getDataArray" to card "Pending Messages" of me
   send "renderView" to group "objectList" of card "Pending Messages" of me
   send "oxtAutoRefresh" to card "Pending Messages" of me
   unlock screen
end oxtIDEPendingMessagesRefresh

command oxtIDEUpdateFrontScripts
   lock screen
   send "getDataArray" to card "Front Scripts" of me
   send "renderView" to group "objectList" of card "Front Scripts" of me
   unlock screen
end oxtIDEUpdateFrontScripts

command oxtIDEUpdateBackScripts
   lock screen
   send "getDataArray" to card "Back Scripts" of me
   send "renderView" to group "objectList" of card "Back Scripts" of me
   unlock screen
end oxtIDEUpdateBackScripts

command oxtIDEUpdateStacksInUse
   lock screen
   send "getDataArray" to card "Stacks In Use" of me
   send "renderView" to group "objectList" of card "Stacks In Use" of me
   unlock screen
end oxtIDEUpdateStacksInUse

function oxtIDERequireWarning pObjects
   --returns true if the object is part of the IDE and false otherwise
   local tObject
   repeat for each line tObject in pObjects
      if char 1 to 3 of the short name of tObject is "rev" then
         return true
      end if
   end repeat
   return false
end oxtIDERequireWarning

on rawKeyDown pKey
   if word 1 of the target is not "field" then pass rawKeyDown
   if pKey is 65308 then scrollUp 
   else if pKey is 65309 then scrollDown
   else if pKey is 65310 then scrollLeft
   else if pKey is 65311 then scrollRight
   else 
      pass rawKeyDown
   end if
end rawKeyDown

on suspendstack
   -- this is to fix a bug reported by overclockedmind 24-4-24 (tperry)
   send "mbSwitchedAway" to stack "revMenubar" in 10 ticks
   pass suspendstack
end suspendstack
