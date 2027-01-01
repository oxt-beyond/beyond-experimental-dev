script "stack_App_Browser_field_id_1615"
-- Stack file: ide/Plugins/App Browser.livecode
-- Object: stack "App Browser" > card "Audioclips" (id 1580) > field "AudioClips" (id 1615)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

local lTypeText, lClearTimerID

on mouseDown pButton
  oxtSelectInListField the long id of me, pButton
  if the num of words in the text of me > 0 \
      and the platform is "MacOS" and pButton is 3 then oxtAudioclipFieldPopup
end mouseDown

on mouseUp pButton
  if the platform is not "MacOS" and pButton is 3 \
  and the num of words in the text of me > 0 then oxtAudioclipFieldPopup
end mouseUp

on mouseDoubleUp
  local tAudioclips, tAction
  global gREVStackName, gREVAudioclips
  put oxtSelAudioClips() into tAudioclips
  put oxtShortCutAction("audioclips") into tAction 
  switch tAction
  case "Property Inspector"
    repeat for each line l in tAudioclips
      send "revBuildPropertyPalette l" to stack "revTemplatePalette"
    end repeat
    break
  case "Edit Script"
    repeat for each line l in tAudioclips
      edit script of l
    end repeat
    break
  case "Play"
    --can't use long id
    repeat for each item i in the hilitedLines of fld "Audioclips"
      play audioclip (item 1 of line i of gREVAudioclips) of stack gREVStackName
    end repeat
    break
  end switch
end mouseDoubleUp

-- The names from before go on working
alias "rev*" for "oxt*"

on oxtAudioclipFieldPopup
  global gREVStackName
  if the hilitedLine of me is empty then exit oxtAudioclipFieldPopup
  if the mode of stack gREVStackName is 0
  then put "(Play" & cr & "(Stop" into line 4 to 5 of btn "Audioclip popup"
  else put "Play" & cr & "Stop" into line 4 to 5 of btn "Audioclip popup"
  popup btn "Audioclip popup" at the clickLoc
end oxtAudioclipFieldPopup

on mouseEnter
  mouseMove
end mouseEnter

on mouseMove
  if "oxtShowAudioclipTips" is not among the items of the pendingMessages
  then send "oxtShowAudioclipTips" to me in 500 milliseconds
end mouseMove

on oxtShowAudioclipTips
  local tLine, tNum
  global gREVAudioclips, gREVStackName
  lock screen
  set the tooltip of me to empty
  put oxtFieldMouseLine(the long id of me) into tLine
  if tLine is not empty then
    put item 1 of line tLine of gREVAudioclips into tNum
    if tNum is not empty then
      if there is a Audioclip tNum of stack gREVStackName 
      then set the tooltip of me to the long id of Audioclip tNum of stack gREVStackName
    end if
  end if
  unlock screen
end oxtShowAudioclipTips

on scrollbarDrag
  local tHScroll
  put the hScroll of me into tHScroll
  if the hScroll of grp "Audioclip Tabs" is not tHScroll
  then set the hScroll of grp "Audioclip Tabs" to tHScroll
end scrollbarDrag

-----------------------------------------------
Scripts for selection by the keyboard
-----------------------------------------------
 
on keyDown pKey
  if lClearTimerID is not empty then cancel lClearTimerID
  put pKey after lTypeText
  put lTypeText into fld "Audioclip Info"
  if "oxtSelectTyped" is not among the items of the pendingMessages
  then send "oxtSelectTyped" to me in 500 milliseconds
end keyDown

on oxtSelectTyped
  local tLine, tAudioclips, tNumChars
  if the short name of this cd is not "AudioClips" then exit oxtSelectTyped
  put 0 into tLine
  put the text of me into tAudioclips
  set the itemDel to tab
  repeat for each line l in tAudioclips
    add 1 to tLine
    put the num of chars in lTypeText into tNumChars
    if lTypeText is char 1 to tNumChars of item 2 of l then
      set the hilitedLine of fld "Audioclips" to tLine
      exit repeat
    end if
  end repeat
  send "oxtClearTyped" to me in 1500 milliseconds
  put the result into lClearTimerID
end oxtSelectTyped

on oxtClearTyped
  global gREVStackName, gREVAudioclips
  if the short name of this cd is not "AudioClips" then exit oxtClearTyped
  
  put empty into lTypeText
  put empty into fld "Audioclip info"  
end oxtClearTyped

-----------------------------------------------
