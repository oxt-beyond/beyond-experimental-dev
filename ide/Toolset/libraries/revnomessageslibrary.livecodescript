script "revnomessageslibrary"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026) and Tom Perry (2023-2026); its Git history and
-- CHANGELOG.md say what changed.

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

on extensionInitialize
   // SN-2015-05-13: [[ Bug 15365 ]] Make sure that we don't catch
   //  extensionInitialize message if we are not the target
   if the target is not me then
      pass "extensionInitialize"
   end if
  insert the script of stack "revNoMessagesLibrary" into front
end extensionInitialize

on extensionFinalize
  remove the script of stack "revNoMessagesLibrary" from front
end extensionFinalize

--Bug 5765:  Added try/catches to handle errors.
# OK-2008-03-13 : Bug 6009 and 6007, Added pass to metacard to mouseDown and all key messages. Added explicit
# target check to mouseDown and menuPick to ensure menu shortcuts work correctly.

global gRevDevelopment

on mouseEnter
  if oxtOKTarget() then pass mouseEnter
  try
    if "mouseEnter" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "mouseEnter" to stack "revFrontScriptLibrary"
    if "mouseEnter" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "mouseEnter" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end mouseEnter

on mouseLeave
  if oxtOKTarget() then pass mouseLeave
  try
    if "mouseLeave" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "mouseLeave" to stack "revFrontScriptLibrary"
    if "mouseLeave" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "mouseLeave" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end mouseLeave

on mouseDown pButtonNumber
  # OK-2008-03-13 : Bug 6009, Mousedown is sent by the engine directly to menus if their associated keyboard shortcut is pressed.
  # In this situation, oxtOKTarget must be explictly passed the target of the message as it won't always be correct.
  local tTarget
  put the long id of the target into tTarget
  if oxtOKTarget(tTarget) then pass mouseDown
  try
    # OK-2008-03-27 : the mouseDown handler in revFrontscript needs to know the target of the message
    oxtIDEHandleMouseDown pButtonNumber, tTarget
    #if "mouseDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "mouseDown" to stack "revFrontScriptLibrary"
    if "mouseDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "mouseDown" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  
  # OK-2008-03-06 : Bug 6007 and 6009, Exit here to allow engine to handle the mouseDown as normal
  pass mouseDown to metacard
end mouseDown

on mouseUp pButtonNo
  if oxtOKTarget() then pass mouseUp
  try
    # OK-2008-03-27 : Bug where right-click context menus would not work with messages suppressed. Fixed by
    # providing a way of explicitly passing the target to revFrontScript.
    local tTarget
    put the long id of the target into tTarget
    oxtIDEHandleMouseUp pButtonNo, tTarget
    #if "mouseUp" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "mouseUp pButtonNo" to stack "revFrontScriptLibrary"
    if "mouseUp" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "mouseUp pButtonNo" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end mouseUp

on mouseWithin
  if oxtOKTarget() then pass mouseWithin
  try
    if "mouseWithin" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "mouseWithin" to stack "revFrontScriptLibrary"
    if "mouseWithin" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "mouseWithin" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end mouseWithin

on mouseStillDown pButtonNo
  if oxtOKTarget() then pass mouseStillDown
  try
    if "mouseStillDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "mouseStillDown pButtonNo" to stack "revFrontScriptLibrary"
    if "mouseStillDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "mouseStillDown pButtonNo" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end mouseStillDown

on mouseMove x,y
  if oxtOKTarget() then pass mouseMove
  try
    if "mouseMove" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "mouseMove x,y" to stack "revFrontScriptLibrary"
    if "mouseMove" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "mouseMove x,y" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end mouseMove

on mouseRelease pButtonNo
  if oxtOKTarget() then pass mouseRelease
  try
    if "mouseRelease" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "mouseRelease pButtonNo" to stack "revFrontScriptLibrary"
    if "mouseRelease" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "mouseRelease pButtonNo" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end mouseRelease

on mouseDoubleDown pButtonNo
  if oxtOKTarget() then pass mouseDoubleDown
  try
    if "mouseDoubleDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "mouseDoubleDown pButtonNo" to stack "revFrontScriptLibrary"
    if "mouseDoubleDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "mouseDoubleDown pButtonNo" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end mouseDoubleDown

on mouseDoubleUp pButtonNo
  if oxtOKTarget() then pass mouseDoubleUp
  try
    local tTarget
    put the long id of the target into tTarget
    if "mouseDoubleUp" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "mouseDoubleUp pButtonNo, tTarget" to stack "revFrontScriptLibrary"
    if "mouseDoubleUp" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "mouseDoubleUp pButtonNo, tTarget" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end mouseDoubleUp

on openField
  if oxtOKTarget() then pass openField
  try
    if "openField" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "openField" to stack "revFrontScriptLibrary"
    if "openField" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "openField" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end openField

on closeField
  if oxtOKTarget() then pass closeField
  try
    if "closeField" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "closeField" to stack "revFrontScriptLibrary"
    if "closeField" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "closeField" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end closeField

on exitField
  if oxtOKTarget() then pass exitField
  try
    if "exitField" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "exitField" to stack "revFrontScriptLibrary"
    if "exitField" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "exitField" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end exitField

on keyDown pKey
  if oxtOKTarget() then pass keyDown
  try
    if "keyDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "keyDown pKey" to stack "revFrontScriptLibrary"
    if "keyDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "keyDown pKey" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  pass keyDown to metaCard
end keyDown

on keyUp pKey
  if oxtOKTarget() then pass keyUp
  try
    if "keyUp" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "keyUp pKey" to stack "revFrontScriptLibrary"
    if "keyUp" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "keyUp pKey" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end keyUp

on rawKeyDown pKeyNo
  if oxtOKTarget() then pass rawKeyDown
  try
    if "rawKeyDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "rawKeyDown pKeyNo" to stack "revFrontScriptLibrary"
    if "rawKeyDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "rawKeyDown pKeyNo" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  pass rawKeyDown to metaCard
end rawKeyDown

on rawKeyUp pKeyNo
  if oxtOKTarget() then pass rawKeyUp
  try
    if "rawKeyUp" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "rawKeyUp pKeyNo" to stack "revFrontScriptLibrary"
    if "rawKeyUp" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "rawKeyUp pKeyNo" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end rawKeyUp

on commandKeyDown pWhich
  if oxtOKTarget() then pass commandKeyDown
  try
    if "commandKeyDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revShortCutsLibrary" then send "commandKeyDown pWhich" to stack "revShortCutsLibrary"
    if "commandKeyDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "commandKeyDown pWhich" to stack "revFrontScriptLibrary"
    if "commandKeyDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "commandKeyDown pWhich" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  
  pass commandKeyDown to metacard
end commandKeyDown

on arrowKey pKey
   if oxtOKTarget() then pass arrowKey
   try
      if "arrowKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revShortCutsLibrary" then send "arrowKey pKey, the long id of the target" to stack "revShortCutsLibrary"
      if "arrowKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "arrowKey pKey" to stack "revFrontScriptLibrary"
      if "arrowKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "arrowKey pKey" to stack "revBackScriptLibrary"
   catch tError
      if gREVDevelopment then
         writeError (tError)
      end if
   end try
   pass arrowKey to metaCard
end arrowKey

on functionKey pKey
  if oxtOKTarget() then pass functionKey
  try
    if "functionKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "functionKey pKey" to stack "revFrontScriptLibrary"
    if "functionKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "functionKey pKey" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
   pass functionKey to metaCard
end functionKey

on pasteKey
  if oxtOKTarget() then pass pasteKey
  try
    if "pasteKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "pasteKey" to stack "revFrontScriptLibrary"
    if "pasteKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "pasteKey" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
   pass pasteKey to metaCard
end pasteKey

on cutKey
  if oxtOKTarget() then pass cutKey
  try
    if "cutKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "cutKey" to stack "revFrontScriptLibrary"
    if "cutKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "cutKey" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  pass cutKey to metaCard
end cutKey

on copyKey
  if oxtOKTarget() then pass copyKey
  try
    if "copyKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "copyKey" to stack "revFrontScriptLibrary"
    if "copyKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "copyKey" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
   pass copyKey to metaCard
end copyKey

on backSpaceKey
  if oxtOKTarget() then pass backSpaceKey
  try
    if "backSpaceKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "backSpaceKey" to stack "revFrontScriptLibrary"
    if "backSpaceKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "backSpaceKey" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  pass backspaceKey to metaCard
end backSpaceKey

on deleteKey
  if oxtOKTarget() then pass deleteKey
  try
    if "deleteKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "deleteKey" to stack "revFrontScriptLibrary"
    if "deleteKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "deleteKey" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  pass deleteKey to metaCard
end deleteKey

on returnInField
  if oxtOKTarget() then pass returnInField
  try
    if "returnInField" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "returnInField" to stack "revFrontScriptLibrary"
    if "returnInField" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "returnInField" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  
  pass returnInField to metacard
end returnInField

on enterInField
  if oxtOKTarget() then pass enterInField
  try
    if "enterInField" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "enterInField" to stack "revFrontScriptLibrary"
    if "enterInField" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "enterInField" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  
  pass enterInField to metacard
end enterInField

on returnKey
  if oxtOKTarget() then pass returnKey
  try
    if "returnKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "returnKey" to stack "revFrontScriptLibrary"
    if "returnKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "returnKey" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  
  pass returnKey to metacard
end returnKey

on enterKey
  if oxtOKTarget() then pass enterKey
  try
    if "enterKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "enterKey" to stack "revFrontScriptLibrary"
    if "enterKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "enterKey" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  
  pass enterKey to metacard
end enterKey

on idle
  if oxtOKTarget() then pass idle
  try
    if "idle" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "idle" to stack "revFrontScriptLibrary"
    if "idle" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "idle" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end idle

on controlKeyDown pKey
  if oxtOKTarget() then pass controlKeyDown
  try
    if "controlKeyDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "controlKeyDown pKey" to stack "revFrontScriptLibrary"
    if "controlKeyDown" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "controlKeyDown pKey" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  
  pass controlKeyDown to metacard
end controlKeyDown

on focusIn
  if oxtOKTarget() then pass focusIn
  try
    if "focusIn" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "focusIn" to stack "revFrontScriptLibrary"
    if "focusIn" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "focusIn" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end focusIn

on focusOut
  if oxtOKTarget() then pass focusOut
  try
    if "focusOut" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "focusOut" to stack "revFrontScriptLibrary"
    if "focusOut" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "focusOut" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end focusOut

on scrollBarDrag pPosition
  if oxtOKTarget() then pass scrollBarDrag
  try
    if "scrollBarDrag" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "scrollBarDrag pPosition" to stack "revFrontScriptLibrary"
    if "scrollBarDrag" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "scrollBarDrag pPosition" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end scrollBarDrag

on preOpenCard
  if oxtOKTarget() then pass preOpenCard
  try
    if "preOpenCard" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "preOpenCard" to stack "revFrontScriptLibrary"
    if "preOpenCard" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "preOpenCard" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end preOpenCard

on openCard
  if oxtOKTarget() then pass openCard
  try
    if "openCard" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "openCard" to stack "revFrontScriptLibrary"
    if "openCard" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "openCard" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end openCard

on preOpenStack
  if oxtOKTarget() then pass preOpenStack
  try
    # OK-2008-03-27 : Bug 6229. Application browser was failing to update with messages locked because it was using "the target" to determine which
    # stack had been opened. Changed so that the target can be forwarded to revFrontScript.
    #if "preOpenStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send preOpenStack to stack "revFrontScriptLibrary"
    oxtIDEHandleNewStack the long id of the target
    if "preOpenStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "preOpenStack" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end preOpenStack

on openStack
  if oxtOKTarget() then pass openStack
  try
    if "openStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "openStack" to stack "revFrontScriptLibrary"
    if "openStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "openStack" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end openStack

on startUp
  if oxtOKTarget() then pass startUp
  try
    if "startUp" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "startUp" to stack "revFrontScriptLibrary"
    if "startUp" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "startUp" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end startUp

on closeStack
  if oxtOKTarget() then pass closeStack
  try
    if "closeStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "closeStack" to stack "revFrontScriptLibrary"
    if "closeStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "closeStack" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      --write tError & return to stderr
      writeError (tError)
    end if
  end try
end closeStack

# TH-2008-06-18 bug 6217, placed here from revfronscript.
# MW-2008-09-05: [[ Bug 6217 ]] Removed the close stack at the end of the handler
#   since this is done by the call to oxtIDEHandleCloseStackRequest
on closeStackRequest
  if oxtOKTarget() then
    pass closeStackRequest
  end if
   
  local tTarget
  put the long id of the target into tTarget
  try
    oxtIDEHandleCloseStackRequest tTarget
    --if "closeStackRequest" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send closeStackRequest to stack "revFrontScriptLibrary"
    --if "closeStackRequest" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send closeStackRequest to stack "revBackScriptLibrary"
  catch tError
    if gRevDevelopment then
      writeError (tError)
    end if
 end try
end closeStackRequest

on quitMC
   local tMacOSvers
   -- #bug on exit with older macOS?
   if the platform contains "mac" then
      put the systemversion into tMacOSvers
      -- OXT-Beyond: the version compared part by part. OpenXTalk Lite
      -- (by 1.15) took the dots out and compared the digits with 1080, so
      -- "10.15" (1015), "11.0" (110), "14.0", "15.1" and "26.1" all counted
      -- as older than 10.8, and the IDE would have been killed on quitting
      set the itemDelimiter to "."
      if item 1 of tMacOSvers is an integer and \
            (item 1 of tMacOSvers < 10 or (item 1 of tMacOSvers is 10 and item 2 of tMacOSvers < 8)) then
         -- force quit (tperry)
         -- OXT-Beyond: kill this process by its id; matching the name
         -- "OpenXTalk Lite" would also kill other OpenXTalk Lite copies
         set the hideconsolewindows to true
         put shell("kill -9" && the processID)
      end if
   end if
   
   if oxtOKTarget() then pass quitMC
   
   try
      if "quitMC" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "quitMC" to stack "revFrontScriptLibrary"
      if "quitMC" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "quitMC" to stack "revBackScriptLibrary"
   catch tError
      if gREVDevelopment then
         writeError (tError)
      end if
   end try
end quitMC

on playStopped
  if oxtOKTarget() then pass playStopped
  try
    if "playStopped" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "playStopped" to stack "revFrontScriptLibrary"
    if "playStopped" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "playStopped" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end playStopped

on moveStopped
  if oxtOKTarget() then pass moveStopped
  try
    if "moveStopped" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "moveStopped" to stack "revFrontScriptLibrary"
    if "moveStopped" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "moveStopped" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end moveStopped

on nameChanged pOldName, pNewName
   if oxtOKTarget() then pass nameChanged
   local tTarget
   try
      put the long id of the target into tTarget
      if "nameChanged" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "nameChanged pOldName, pNewName, tTarget" to stack "revFrontScriptLibrary"
      if "nameChanged" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "nameChanged pOldName, pNewName, tTarget" to stack "revBackScriptLibrary"
   catch tError
      if gREVDevelopment then
         writeError (tError)
      end if
   end try
end nameChanged

on idChanged pOldID, pNewID
  if oxtOKTarget() then pass idChanged
  try
    if "idChanged" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "idChanged pOldID, pNewID" to stack "revFrontScriptLibrary"
    if "idChanged" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "idChanged pOldID, pNewID" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end idChanged

on saveRequest
  if oxtOKTarget() then pass saveRequest
  try
    if "saveRequest" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "saveRequest" to stack "revFrontScriptLibrary"
    if "saveRequest" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "saveRequest" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  pass saveRequest
end saveRequest

on moveControl
  if oxtOKTarget() then pass moveControl
  try
    if "moveControl" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "moveControl" to stack "revFrontScriptLibrary"
    if "moveControl" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "moveControl" to stack "revBackScriptLibrary"
    if "moveControl" is among the lines of the cREVGeneral["handlerlist"] of stack "revGeometryLibrary" then send "moveControl" to stack "revGeometryLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end moveControl

on resizeControl
  if oxtOKTarget() then pass resizeControl
  try
    if "resizeControl" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "resizeControl" to stack "revFrontScriptLibrary"
    if "resizeControl" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "resizeControl" to stack "revBackScriptLibrary"
    if "resizeControl" is among the lines of the cREVGeneral["handlerlist"] of stack "revGeometryLibrary" then send "resizeControl" to stack "revGeometryLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end resizeControl

on menuPick pWhich, pLast
  # OK-2008-03-13 : Bug 6009, Menupick is sent by the engine directly to menus if their associated keyboard shortcut is pressed.
  # In this situation, oxtOKTarget must be explictly passed the target of the message as it could be wrong.
  local tTarget
  put the long id of the target into tTarget
  if oxtOKTarget(tTarget) then pass menuPick
  try
    if "menuPick" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "menuPick pWhich, pLast" to stack "revFrontScriptLibrary"
    if "menuPick" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "menuPick pWhich, pLast" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end menuPick

on selectionChanged
  if oxtOKTarget() then pass selectionChanged
  try
    if "selectionChanged" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "selectionChanged" to stack "revFrontScriptLibrary"
    if "selectionChanged" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "selectionChanged" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end selectionChanged

on selectedObjectChanged
  if oxtOKTarget() then pass selectedObjectChanged
  try
    if "selectedObjectChanged" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "selectedObjectChanged" to stack "revFrontScriptLibrary"
    if "selectedObjectChanged" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "selectedObjectChanged" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end selectedObjectChanged

on resizeStack pNewWidth, pNewHeight, pOldWidth, pOldHeight
  if oxtOKTarget() then pass resizeStack
  try
    if "resizeStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "resizeStack pNewWidth, pNewHeight, pOldWidth, pOldHeight" to stack "revFrontScriptLibrary"
    if "resizeStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "resizeStack pNewWidth, pNewHeight, pOldWidth, pOldHeight" to stack "revBackScriptLibrary"
    if "resizeStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revGeometryLibrary" then send "resizeStack pNewWidth, pNewHeight, pOldWidth, pOldHeight" to stack "revGeometryLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end resizeStack

on moveStack x,y
  if oxtOKTarget() then pass moveStack
  try
    if "moveStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "moveStack x,y" to stack "revFrontScriptLibrary"
    if "moveStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "moveStack x,y" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end moveStack

on closeCard
  if oxtOKTarget() then pass closeCard
  try
    if "closeCard" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "closeCard" to stack "revFrontScriptLibrary"
    if "closeCard" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "closeCard" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end closeCard

on resumeStack
  if oxtOKTarget() then pass resumeStack
  try
    if "resumeStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "resumeStack" to stack "revFrontScriptLibrary"
    if "resumeStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "resumeStack" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end resumeStack

on suspendStack
  if oxtOKTarget() then pass suspendStack
  try
    if "suspendStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "revIDESuspendStackFront" to stack "revFrontScriptLibrary"
    if "suspendStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "suspendStack" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end suspendStack

on iconifyStack
  if oxtOKTarget() then pass iconifyStack
  try
    if "iconifyStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "iconifyStack" to stack "revFrontScriptLibrary"
    if "iconifyStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "iconifyStack" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end iconifyStack

on appleEvent pClass, pID, pSender
  if oxtOKTarget() then pass appleEvent
  try
    if "appleEvent" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "appleEvent pClass, pID, pSender" to stack "revFrontScriptLibrary"
    if "appleEvent" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "appleEvent pClass, pID, pSender" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end appleEvent

on closeBackground pID
  if oxtOKTarget() then pass closeBackground
  try
    if "closeBackground" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "closeBackground pID" to stack "revFrontScriptLibrary"
    if "closeBackground" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "closeBackground pID" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end closeBackground

on currentTimeChanged pTime
  if oxtOKTarget() then pass currentTimeChanged
  try
    if "currentTimeChanged" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "currentTimeChanged pTime" to stack "revFrontScriptLibrary"
    if "currentTimeChanged" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "currentTimeChanged pTime" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end currentTimeChanged

on deletebackground
  if oxtOKTarget() then pass deletebackground
  try
    if "deletebackground" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "deletebackground" to stack "revFrontScriptLibrary"
    if "deletebackground" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "deletebackground" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end deletebackground

on deleteButton
  if oxtOKTarget() then pass deleteButton
  try
    if "deleteButton" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "deleteButton" to stack "revFrontScriptLibrary"
    if "deleteButton" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "deleteButton" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end deleteButton

on deletecard
  if oxtOKTarget() then pass deletecard
  try
    if "deletecard" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "deletecard" to stack "revFrontScriptLibrary"
    if "deletecard" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "deletecard" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end deletecard

on deleteEPS
  if oxtOKTarget() then pass deleteEPS
  try
    if "deleteEPS" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "deleteEPS" to stack "revFrontScriptLibrary"
    if "deleteEPS" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "deleteEPS" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end deleteEPS

on deleteField
  if oxtOKTarget() then pass deleteField
  try
    if "deleteField" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "deleteField" to stack "revFrontScriptLibrary"
    if "deleteField" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "deleteField" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end deleteField

on deleteGraphic
  if oxtOKTarget() then pass deleteGraphic
  try
    if "deleteGraphic" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "deleteGraphic" to stack "revFrontScriptLibrary"
    if "deleteGraphic" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "deleteGraphic" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end deleteGraphic

on deleteImage
  if oxtOKTarget() then pass deleteImage
  try
    if "deleteImage" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "deleteImage" to stack "revFrontScriptLibrary"
    if "deleteImage" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "deleteImage" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end deleteImage

on deletePlayer
  if oxtOKTarget() then pass deletePlayer
  try
    if "deletePlayer" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "deletePlayer" to stack "revFrontScriptLibrary"
    if "deletePlayer" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "deletePlayer" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end deletePlayer

on dragMove
  if oxtOKTarget() then pass dragMove
  try
    if "dragMove" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "dragMove" to stack "revFrontScriptLibrary"
    if "dragMove" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "dragMove" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end dragMove

on dragEnter
  if oxtOKTarget() then pass dragEnter
  try
    if "dragEnter" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "dragEnter" to stack "revFrontScriptLibrary"
    if "dragEnter" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "dragEnter" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end dragEnter

on errorDialog pError
  if oxtOKTarget() then pass errorDialog
  try
    if "errorDialog" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "errorDialog pError" to stack "revFrontScriptLibrary"
    if "errorDialog" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "errorDialog pError" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end errorDialog

on escapeKey
  if oxtOKTarget() then pass escapeKey
  try
    if "escapeKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "escapeKey" to stack "revFrontScriptLibrary"
    if "escapeKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "escapeKey" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end escapeKey

on help
  if oxtOKTarget() then pass help
  try
    if "help" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "help" to stack "revFrontScriptLibrary"
    if "help" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "help" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end help

on libraryStack
  if oxtOKTarget() then pass libraryStack
  try
    if "libraryStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "libraryStack" to stack "revFrontScriptLibrary"
    if "libraryStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "libraryStack" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end libraryStack

on newBackground
  if oxtOKTarget() then pass newBackground
  try
    if "newBackground" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "newBackground" to stack "revFrontScriptLibrary"
    if "newBackground" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "newBackground" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end newBackground

on NewButton
  if oxtOKTarget() then pass NewButton
  try
    if "NewButton" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "NewButton" to stack "revFrontScriptLibrary"
    if "NewButton" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "NewButton" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end NewButton

on newPlayer
  if oxtOKTarget() then pass newPlayer
  try
    if "newPlayer" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "newPlayer" to stack "revFrontScriptLibrary"
    if "newPlayer" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "newPlayer" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end newPlayer

on newCard
  if oxtOKTarget() then pass newCard
  try
    if "newCard" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "newCard" to stack "revFrontScriptLibrary"
    if "newCard" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "newCard" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end newCard

on newEPS
  if oxtOKTarget() then pass newEPS
  try
    if "newEPS" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "newEPS" to stack "revFrontScriptLibrary"
    if "newEPS" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "newEPS" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end newEPS

on newField
  if oxtOKTarget() then pass newField
  try
    if "newField" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "newField" to stack "revFrontScriptLibrary"
    if "newField" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "newField" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end newField

on newGraphic
  if oxtOKTarget() then pass newGraphic
  try
    if "newGraphic" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "newGraphic" to stack "revFrontScriptLibrary"
    if "newGraphic" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "newGraphic" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end newGraphic

on newGroup
  if oxtOKTarget() then pass newGroup
  try
    if "newGroup" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "newGroup" to stack "revFrontScriptLibrary"
    if "newGroup" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "newGroup" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end newGroup

on newImage
  if oxtOKTarget() then pass newImage
  try
    if "newImage" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "newImage" to stack "revFrontScriptLibrary"
    if "newImage" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "newImage" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end newImage

on newScrollbar
  if oxtOKTarget() then pass newScrollbar
  try
    if "newScrollbar" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "newScrollbar" to stack "revFrontScriptLibrary"
    if "newScrollbar" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "newScrollbar" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end newScrollbar

on newStack
  if oxtOKTarget() then pass newStack
  try
    if "newStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "newStack" to stack "revFrontScriptLibrary"
    if "newStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "newStack" to stack "revBackScriptLibrary"
  catch tError
    if gRevDevelopment then
      writeError (tError)
    end if
  end try
end newStack

on newTool pTool
  if oxtOKTarget() then pass newTool
  try
    if "newTool" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "newTool pTool" to stack "revFrontScriptLibrary"
    if "newTool" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "newTool pTool" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end newTool

on openBackground pID
  if oxtOKTarget() then pass openBackground
  try
    if "openBackground" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "openBackground pID" to stack "revFrontScriptLibrary"
    if "openBackground" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "openBackground pID" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end openBackground

on preOpenbackground pID
  if oxtOKTarget() then pass preOpenbackground
  try
    if "preOpenbackground" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "preOpenbackground pID" to stack "revFrontScriptLibrary"
    if "preOpenbackground" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "preOpenbackground pID" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end preOpenbackground

on reloadStack pStack, pFile
  if oxtOKTarget() then pass reloadStack
  try
    if "reloadStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "reloadStack pStack, pFile" to stack "revFrontScriptLibrary"
    if "reloadStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "reloadStack pStack, pFile" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end reloadStack

on scriptParsingError pError
  if oxtOKTarget() then pass scriptParsingError
  try
    if "scriptParsingError" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "scriptParsingError pError" to stack "revFrontScriptLibrary"
    if "scriptParsingError" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "scriptParsingError pError" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end scriptParsingError

on scrollbarBeginning pStart
  if oxtOKTarget() then pass scrollbarBeginning
  try
    if "scrollbarBeginning" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "scrollbarBeginning pStart" to stack "revFrontScriptLibrary"
    if "scrollbarBeginning" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "scrollbarBeginning pStart" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end scrollbarBeginning

on scrollbarEnd pEnd
  if oxtOKTarget() then pass scrollbarEnd
  try
    if "scrollbarEnd" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "scrollbarEnd pEnd" to stack "revFrontScriptLibrary"
    if "scrollbarEnd" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "scrollbarEnd pEnd" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end scrollbarEnd

on scrollbarLineDec pPosition
  if oxtOKTarget() then pass scrollbarLineDec
  try
    if "scrollbarLineDec" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "scrollbarLineDec pPosition" to stack "revFrontScriptLibrary"
    if "scrollbarLineDec" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "scrollbarLineDec pPosition" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end scrollbarLineDec

on scrollbarLineInc pPosition
  if oxtOKTarget() then pass scrollbarLineInc
  try
    if "scrollbarLineInc" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "scrollbarLineInc pPosition" to stack "revFrontScriptLibrary"
    if "scrollbarLineInc" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "scrollbarLineInc pPosition" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end scrollbarLineInc

on scrollbarPageInc pPosition
  if oxtOKTarget() then pass scrollbarPageInc
  try
    if "scrollbarPageInc" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "scrollbarPageInc pPosition" to stack "revFrontScriptLibrary"
    if "scrollbarPageInc" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "scrollbarPageInc pPosition" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end scrollbarPageInc

on signal pSignalNo
  if oxtOKTarget() then pass signal
  try
    if "signal" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "signal pSignalNo" to stack "revFrontScriptLibrary"
    if "signal" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "signal pSignalNo" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end signal

on socketError pID, pError
  if oxtOKTarget() then pass socketError
  try
    if "socketError" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "socketError pID, pError" to stack "revFrontScriptLibrary"
    if "socketError" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "socketError pID, pError" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end socketError

on socketTimeout pID
  if oxtOKTarget() then pass socketTimeout
  try
    if "socketTimeout" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "socketTimeout pID" to stack "revFrontScriptLibrary"
    if "socketTimeout" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "socketTimeout pID" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end socketTimeout

on tabKey
  if oxtOKTarget() then pass tabKey
  try
    if "tabKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "tabKey" to stack "revFrontScriptLibrary"
    if "tabKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "tabKey" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  
  pass tabKey to metacard
end tabKey

on undoKey
  if oxtOKTarget() then pass undoKey
  try
    if "undoKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "undoKey" to stack "revFrontScriptLibrary"
    if "undoKey" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "undoKey" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
  
  pass undoKey to metacard
end undoKey

on uniconifyStack
  if oxtOKTarget() then pass uniconifyStack
  try
    if "uniconifyStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revFrontScriptLibrary" then send "uniconifyStack" to stack "revFrontScriptLibrary"
    if "uniconifyStack" is among the lines of the cREVGeneral["handlerlist"] of stack "revBackScriptLibrary" then send "uniconifyStack" to stack "revBackScriptLibrary"
  catch tError
    if gREVDevelopment then
      writeError (tError)
    end if
  end try
end uniconifyStack

# OK-2008-03-13 : Bug 6009. The target will not be correct in the case of keyboard shortcuts. Function therefore
# extended to allow a target to be explicity passed.
function oxtOKTarget pWhich
   local tTarget
   if pWhich is not empty then 
      put pWhich into tTarget
   else 
      put the long id of the target into tTarget
   end if
   
   return oxtIDEObjectIsOnIDEStack(tTarget)
end oxtOKTarget

command writeError tError
  write tError & return to stderr
end writeError





