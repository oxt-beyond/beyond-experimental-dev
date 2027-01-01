script "stack_revDocsColor_Names_Reference_button_id_2808"
-- Stack file: ide/Documentation/rev/Color Names Reference.rev
-- Object: stack "revDocsColor Names Reference" > card "Color Chart" (id 1002) > group "revLibraries" (id 2807) > button "revProfileBack" (id 2808)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

---------------------------------------- Profile managment libraries ----------------------------------------

-- The names from before go on working
alias "rev*" for "oxt*"

on oxtSetCardProfile pWhich, pWhichStack
  lock screen
  if pWhichStack is not empty then set the defaultStack to pWhichStack
  else set the defaultStack to the topStack  
  set the defaultStack to the topStack
  repeat with i = 1 to the number of controls
    put the id of control i & cr after tList
  end repeat
  delete last char of tList
  repeat for each line l in tList
    set the cREVGeneral[profile] of control id l to pWhich
  end repeat
  set the cREVGeneral[profile] of this cd to pWhich
  unlock screen
end oxtSetCardProfile

on oxtSetStackProfile pWhich, pWhichStack
  lock screen
  if pWhichStack is not empty then set the defaultStack to pWhichStack
  else set the defaultStack to the topStack  
  set the defaultStack to the topStack
  repeat with x = 1 to the number of cds
    put empty into tList
    repeat with i = 1 to the number of controls on cd x
      put the id of control i of cd x & cr after tList
    end repeat
    delete last char of tList
    repeat for each line l in tList
      set the cREVGeneral[profile] of control id l of cd x to pWhich
    end repeat
    set the cREVGeneral[profile] of cd x to pWhich
  end repeat
  set the cREVGeneral[profile] of this stack to pWhich
  unlock screen
end oxtSetStackProfile

on oxtSetStackFileProfile pWhich, pWhichSTack
  lock screen
  if pWhichStack is not empty then set the defaultStack to pWhichStack
  else set the defaultStack to the topStack
  put the mainStack of this stack into tMainStackName
  put tMainStackName & cr & the subStacks of stack tMainStackName into tStacksList
  if charToNum(last char of tStacksList) is 10 then delete last char of tStacksList
  repeat for each line l in tStacksList
    set the cREVGeneral[profile] of stack l to pWhich
    repeat with x = 1 to the number of cds in stack l
      set the cREVGeneral[profile] of cd x of stack l to pWhich
      put empty into tList
      repeat with i = 1 to the number of controls on cd x of stack l
        put the id of control i of cd x of stack l & cr after tList
      end repeat
      delete last char of tList
      repeat for each line y in tList
        -- answer "preparing to set profile" && i && the name of control i of cd x of stack l && "card " & x && cr & l & cr & pWhich
        set the cREVGeneral[profile] of control id y of cd x of stack l to pWhich
      end repeat
    end repeat
  end repeat
  unlock screen
end oxtSetStackFileProfile

on oxtNewProfile pWhichProfile, pWhichObject
  global gREVTemplateMasterName
  if pWhichObject is empty then put (the selObj) into tObjectsList
  else put pWhichObject into tObjectsList
  repeat for each line l in tObjectsList
    if pWhichProfile is among the lines of the cREVGeneral[profileList] of l or pWhichProfile is the cREVGeneral[masterName] of l or pWhichProfile is "Master" then
      --Profile already exists
      exit oxtNewProfile
    end if
  end repeat
  put pWhichProfile into tProfile
  replace space with empty in tProfile
  repeat for each line l in tObjectsList
    if the cREVGeneral[profileList] of l is empty then
      set the cREVGeneral[profileList] of l to pWhichProfile
      if the cREVGeneral[masterName] of l is empty then
        if gREVTemplateMasterName is not empty then set the cREVGeneral[masterName] of l to gREVTemplateMasterName
        else set the cREVGeneral[masterName] of l to "Master"
      end if
    else
      set the cREVGeneral[profileList] of l to the cREVGeneral[profileList] of l & cr & pWhichProfile
    end if
  end repeat
end oxtNewProfile

function oxtUpdateProfileListings
  global gREVTemplateMasterName
  put empty into tProfilesList
  repeat for each line l in (the selObj)
    put the cREVGeneral[profileList] of l & cr after tProfilesList
    switch
    case the cREVGeneral[masterName] of l is not empty
      put the cREVGeneral[masterName] of l & space & cr after tProfilesList
      break
    case gREVTemplateMasterName is not empty
      put gREVTemplateMasterName & space & cr after tProfilesList
      break
    default
      put "Master" & space & cr after tProfilesList
      break       
    end switch
  end repeat
  delete last char of tProfilesList
  sort tProfilesList
  put empty into tFinalList
  repeat for each line l in tProfilesList
    if l is not among the lines of tFinalList then put l & cr after tFinalList
  end repeat
  delete last char of tFinalList
  repeat for each line l in (the selObj)
    repeat with i = 1 to the number of lines in tFinalList
      if word 1 of line i of tFinalList is not among the lines of the cREVGeneral[profileList] of l and word 1 of line i of tFinalList is not the cREVGeneral[masterName] of l and char 1 to 3 of line i of tFinalList is not "   " then put "   " before line i of tFinalList
    end repeat
  end repeat
  sort lines of tFinalList descending
  return tFinalList
end oxtUpdateProfileListings

function oxtReturnCurrentProfile pObjects
  global gREVTemplateMasterName
  put empty into tVar
  if pObjects is empty then put (the selObj) into pObjects
  repeat for each line l in pObjects
    if tVar is empty then
      put the cREVGeneral[profile] of l into tVar
      if tVar is empty then
        put "Master" into tVar
      end if
      if tVar is "Master" then
        if the cREVGeneral[masterName] of l is not empty then
        put the cREVGeneral[masterName] of l into tVar
        else if gREVTemplateMasterName is not empty then put gREVTemplateMasterName into tVar
      end if
    else
      put the cREVGeneral[profile] of l into tProfile
      if tProfile is empty
      then put "Master" into tProfile
      if tProfile is "Master" and the cREVGeneral[masterName] of l is not empty
      then put the cREVGeneral[masterName] of l into tProfile
      if tProfile is not tVar
      then return space
    end if
  end repeat
  if tVar is empty then return "Master" else return tVar
end oxtReturnCurrentProfile

function oxtCurrentProfileTypes pObjects
  put 0 into tMasterProfiles
  put 0 into tStandardProfiles
  repeat for each line l in pObjects
    put the cREVGeneral["profile"] of l into tProfile
    if tProfile is "Master" or tProfile is empty
    then add 1 to tMasterProfiles
    else add 1 to tStandardProfiles    
  end repeat
  put the num of lines in pObjects into tNumObjects
  switch
  case tMasterProfiles is tNumObjects
    return "Master"
    break
  case tStandardProfiles is tNumObjects
    return "Standard"
    break
  default
    return "Mixed"
  end switch
end oxtCurrentProfileTypes

---------------------------------------- end of Profile management libraries ----------------------------------------
