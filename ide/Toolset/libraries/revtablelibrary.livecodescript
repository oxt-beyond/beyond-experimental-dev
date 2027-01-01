script "revtablelibrary"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

-- The names the handlers of this library had before go on working
alias "rev*" for "oxt*"

on extensionInitialize
	if the target is not me then
		pass "extensionInitialize"
	end if	
   insert the script of me into front
end extensionInitialize

on extensionFinalize
	if the target is not me then
		pass "extensionFinalize"
	end if	
   remove the script of me from front
end extensionFinalize

-- Table library

/*
 * Version history :
 * -----------------
 * 
 * Date      Who  Version  Comments
 * --------  ---  -------  ------------------------------------------------------------------
 * 20040203  js   2.2a1    improved table field interaction with databases
 * 20040715  js   2.3b1    fixed bug #67 ; fixed bug #1487
 * 
 */


local lObject, lxmovevalue

--on preOpenCard
  repeat with i = 1 to the number of fields
    put the long id of field i into pObject
    if (the cREVTable["cellformat"] of pObject is true) and (the cREVGeneral["table"] of pObject is true) then
      oxtGetTableSettings pObject
      oxtDisplayFormattedData pObject
    end if
  end repeat
  pass preOpenCard
end preOpenCard

on focusOut
  if lObject is empty or there is not a lObject then 
    oxtDeleteCellFields
    pass focusOut
  end if
  oxtDeleteUnwantedFields
  pass focusOut    
end focusOut

on focusIn
  if lObject is empty or there is not a lObject then 
    oxtDeleteCellFields
    pass focusIn
  end if
  oxtDeleteUnwantedFields
  pass focusIn    
end focusIn

--js::20040715::start
--    fixed bug #1487
--js::20040715::new_code
on openField
  --  try -- fix for 4555, don't access this function in standalone
  --    set the cCurrentObject of the target to oxtPaletteObjects()
  --  end try
  if word 1 of the target is "field" and the cREVGeneral["table"] of the target is "true" \
      and the cREVTable["celledit"] of the target is "true" and the lockText of the target is false
  then
    set the lockText of the target to true
    send "revDoFocusIn" to the target in 5 milliseconds
  else pass openField
end openField

on oxtDoFocusIn
  focus on the target
end oxtDoFocusIn
--js::20040715::end

on exitField
   local tTarget
   put the long id of the target into tTarget
   
   # OK-2009-01-29 : If we're cell editing then obtain a reference to the original table field before deleting the cell
   local tOwner
   if there is a tTarget and the cREVTable["acell"] of tTarget then
      put the cREVTable["owner"] of tTarget into tOwner
   end if
   
   if lObject is empty or there is not a lObject then 
      oxtDeleteCellFields
      pass exitField
   end if
   oxtDeleteUnwantedFields
   
   # OK-2009-01-29 : If tOwner is not empty then it is assumed that were we editing a cell and have now finished.
   # Closefield should be sent directly to the table to simulate the standard field behavior. It should be fine to pass
   # the message after this, as the target would not have been the table field anyway, so it shouldnt get it twice.
   if tOwner is not empty and there is a tOwner and not within(tOwner, the mouseLoc) then
      try
         send "exitField" to tOwner
      end try
   end if
   
   pass exitField    
end exitField

on scrollBarDrag pValue
  if (lObject is empty) or (there is not a lObject) or (the long id of the target is lObject) or (the cREVTable["acell"] of the long id of the target is true) then 
    if (the long id of the target is lObject) then
      oxtDeleteCellFields
    end if
    pass scrollBarDrag
  end if
  if (word 1 of the tool is "browse") and \ --(within(lObject, the clickLoc)) and \
      (the cREVTable["celledit"] of lObject is true) and \
      (within(lObject, the clickLoc))
  then
    lock screen
    oxtWriteCellField lObject
    oxtDeleteCellFields
    --oxtSetScrollInfo lObject
    unlock screen
  end if
  pass scrollBarDrag
end scrollBarDrag

on returnInField
  if (word 1 of the tool is "browse") and \ --(within(lObject, the clickLoc)) and \
      (the cREVTable["acell"] of the long id of the target is true)
  then
    oxtMoveCellDown
  end if
  pass returnInField
end returnInField

on tabKey
  if (word 1 of the tool is "browse") and \ --(within(lObject, the clickLoc)) and \
      (the cREVTable["acell"] of the long id of the target is true)
  then
    if shiftKey() is down then
      oxtMoveCellLeft
    else
      oxtMoveCellRight
    end if
  else
    pass tabKey
  end if
end tabKey

on oxtDeleteUnwantedFields
  if (word 1 of the tool is not "pointer") and \
      (the cREVTable["celledit"] of lObject is true) and \ --(within(lObject, the clickLoc)) and \
      not (within(lObject, the clickLoc))
  then
    lock screen
    oxtWriteCellField lObject
    oxtDeleteCellFields
    unlock screen
  else
    lock screen
    oxtDeleteCellFields
    unlock screen
  end if
end oxtDeleteUnwantedFields

on oxtDeleteCellFields
   local tObject
   if the cREVTable["acell"] of this card is not true then exit oxtDeleteCellFields  -- performance
   set the lockMessages to true  -- performance
   
   local tDefault
   put the defaultStack into tDefault
   
   local tDeleteList
   put empty into tDeleteList
   if lObject is not empty then
      set the defaultStack to oxtTargetStack(lObject)
   end if
   repeat with i = 1 to the number of fields
      put the long id of field i into tObject
      if there is not a tObject then next repeat
      if the cREVTable["acell"] of tObject is true then
         put tObject & cr after tDeleteList
      end if
   end repeat
   delete last char of tDeleteList
   repeat for each line i in tDeleteList
      delete i
   end repeat
   set the cREVTable["acell"] of this card to false
   set the defaultStack to tDefault
   set the lockMessages to false
end oxtDeleteCellFields


on oxtMoveCellRight
  local tDirection, txcell, tycell
  if the cREVTable["maxColumnCount"] of lObject is a number \
      and the cREVTable["currentxcell"] of lObject \
      >= the cREVTable["maxColumnCount"] of lObject then
    lock screen
    repeat the cREVTable["currentxcell"] of lObject - 1
      oxtMoveCellLeft
    end repeat
    oxtMoveCellDown
    unlock screen
    exit oxtMoveCellRight
  end if
  lock screen
  oxtWriteCellField lObject
  oxtDeleteCellFields
  oxtMoveNextColumn lObject
  oxtCalculateCellRect lObject
  oxtResizeTemplates lObject
  oxtCreateCellField lObject
  if exists(lObject) then
    put "right" into tDirection
    put the cREVTable["currentxcell"] of lObject into txcell
    put the cREVTable["currentycell"] of lObject into tycell 
    send "revMoveCellDirection lObject,txcell,tycell,tDirection" to lObject
  end if
  unlock screen
end oxtMoveCellRight

on oxtMoveCellDown
  local tDirection, txcell, tycell
  lock screen
  oxtWriteCellField lObject
  oxtDeleteCellFields
  oxtMoveNextRow lObject
  oxtCalculateCellRect lObject
  oxtResizeTemplates lObject
  oxtCreateCellField lObject
  if exists(lObject) then
    put "down" into tDirection
    put the cREVTable["currentxcell"] of lObject into txcell
    put the cREVTable["currentycell"] of lObject into tycell 
    send "revMoveCellDirection lObject,txcell,tycell,tDirection" to lObject
  end if
  unlock screen
end oxtMoveCellDown

on oxtMoveCellUp
  local tDirection, txcell, tycell
  lock screen
  oxtWriteCellField lObject
  oxtDeleteCellFields
  oxtMovePrevRow lObject
  oxtCalculateCellRect lObject
  oxtResizeTemplates lObject
  oxtCreateCellField lObject
  if exists(lObject) then
    put "up" into tDirection
    put the cREVTable["currentxcell"] of lObject into txcell
    put the cREVTable["currentycell"] of lObject into tycell 
    send "revMoveCellDirection lObject,txcell,tycell,tDirection" to lObject
  end if
  unlock screen
end oxtMoveCellUp

on oxtMoveCellLeft
  local tDirection, txcell, tycell
  lock screen
  oxtWriteCellField lObject
  oxtDeleteCellFields
  oxtMovePrevColumn lObject
  oxtCalculateCellRect lObject
  oxtResizeTemplates lObject
  oxtCreateCellField lObject
  if exists(lObject) then
    put "left" into tDirection
    put the cREVTable["currentxcell"] of lObject into txcell
    put the cREVTable["currentycell"] of lObject into tycell 
    send "revMoveCellDirection lObject,txcell,tycell,tDirection" to lObject
  end if
  unlock screen
end oxtMoveCellLeft

on arrowKey pWhich
  if (word 1 of the tool is "browse") and \ --(within(lObject, the clickLoc)) and \
      (the cREVTable["acell"] of the long id of the target is true)
  then
    switch pWhich
    case "right"
      oxtMoveCellRight
      break
    case "left"
      oxtMoveCellLeft
      break
    case "up"
      oxtMoveCellUp
      break
    case "down"
      oxtMoveCellDown
      break
    end switch
  else
    pass arrowKey
  end if
end arrowKey


--mf::20050706::start
--    fixed bug #1487
on closeField
   local tTarget
   put the long id of the target into tTarget
   
   # OK-2009-01-29 : If we're cell editing then obtain a reference to the original table field before deleting the cell
   local tOwner
   if there is a tTarget and the cREVTable["acell"] of tTarget then
      put the cREVTable["owner"] of tTarget into tOwner
   end if
   
   if (word 1 of the tool is "browse") and (the cREVTable["acell"] of tTarget) then
      lock screen
      oxtWriteCellField lObject
      oxtDeleteCellFields
      unlock screen
   end if
   if there is a tTarget then
      if the cREVGeneral["table"] of tTarget then
         oxtUpdateTable tTarget
      end if
   end if
   
   # OK-2009-01-29 : If tOwner is not empty then it is assumed that were we editing a cell and have now finished.
   # Closefield should be sent directly to the table to simulate the standard field behavior. It should be fine to pass
   # the message after this, as the target would not have been the table field anyway, so it shouldnt get it twice.
   if tOwner is not empty and there is a tOwner and not within(tOwner, the mouseLoc) then
      try
         send "closeField" to tOwner
      end try
   end if
   
   pass closeField
end closeField

on oxtUpdateTable pTable
  local tHtml, tHtml2, tText
  put the htmlText of pTable into tHtml
  put tHtml into tHtml2
  // SN-2015-06-24: [[ ImprovedTableNav ]] Paragraphs tags can have properties
  //  so we need to use a regex
  get replaceText(tHtml2, paragraphTagRegex(), empty)
  replace "</p>" with empty in tHtml2
  put the text of pTable into tText
  if tText is tHtml2 then set the cREVTable["currentview"] of pTable to tText
  else set the cREVTable["currentview"] of pTable to tHtml
end oxtUpdateTable
--mf::20050706::end

--js::20040715::start
--    fixed bug #67
--js::20040203::start
--    improved table field interaction with databases
--js::20040715::old_code
--on oxtWriteCellField pObject
--  --oxtSetScrollInfo pObject
--  put the cREVTable["currentxcell"] of pObject into txcell
--  put the cREVTable["currentycell"] of pObject into tycell 
--  put the cREVTable["currentview"] of pObject into tNewField
--  put oxtGetCellName(pObject) into tFieldName 
--  
--  if there is not a field tFieldName then exit oxtWriteCellField
--  set the itemDelimiter to tab
--  put the text of field tFieldName into tNewText
--  put item txcell of line tycell of tNewField into tcurrentcell
--  
--  if not (tNewText = tcurrentcell) then
--    put 0 into tMaxColumns
--    put the number of lines of the cREVTable["currentview"] of pObject into tMaxRows
--    repeat with i = 1 to tMaxRows
--      if the number of items in line i of the cREVTable["currentview"] of pObject > tMaxColumns
--      then
--        put the number of items in line i of the cREVTable["currentview"] of pObject into tMaxColumns
--      end if
--    end repeat
--    if txcell > tMaxColumns then
--      put txcell into tMaxColumns
--    end if
--    if tycell > tMaxRows then
--      if the last char of tNewField is not cr then
--        put cr after tNewfield  
--      end if
--      repeat with i = 1 to (tycell - tMaxRows)
--        repeat with j = 1 to (tMaxColumns)
--          put tab after tNewfield
--        end repeat   
--        put cr after tNewfield  
--      end repeat
--      if the last char of tNewField is cr then
--        delete last char of tNewField
--      end if
--    else
--      put the number of items in line tycell of tNewField into tnumbercol
--      --answer "tnumcol" && tnumbercol
--      --answer "tmaxcol" && tMaxColumns
--      put line tycell of tNewField into tNewline
--      if the last char of tNewline is cr then
--        delete last char of tNewline
--      end if
--      repeat with i = (tnumbercol + 1) to tMaxColumns
--        put tab after tNewline
--      end repeat
--      put tNewline into line tycell of tNewField
--    end if   
--     
--    put tNewText into item txcell of line tycell tNewField
--    set the cREVTable["currentview"] of pObject to tNewField 
--    put empty into tColumnValues
--    repeat with i = 1 to tMaxColumns
--      put item i of line tycell of tNewField & cr after tColumnValues
--    end repeat
--    delete last char of tColumnValues
--    send "oxtUpdateDatabase pObject,txcell,tNewText,tColumnValues" to pObject
--  end if
--  oxtUpdateScrollInfo pObject
--  oxtDisplayFormattedData pObject
--  if exists(pObject) then
--    send "oxtUpdateCellValue pObject,txcell,tycell,tcurrentcell,tNewText" to pObject
--  end if
--end oxtWriteCellField
--js::20040203::new_code
--on oxtWriteCellField pObject
--  --oxtSetScrollInfo pObject
--  put the cREVTable["currentxcell"] of pObject into txcell
--  put the cREVTable["currentycell"] of pObject into tycell 
--  put the cREVTable["currentview"] of pObject into tNewField
--  put oxtGetCellName(pObject) into tFieldName 
--  
--  if there is not a field tFieldName then exit oxtWriteCellField
--  set the itemDelimiter to tab
--  put the text of field tFieldName into tNewText
--  put item txcell of line tycell of tNewField into tcurrentcell
--  
--  if not (tNewText = tcurrentcell) then
--    put 0 into tMaxColumns
--    put the number of lines of the cREVTable["currentview"] of pObject into tMaxRows
--    repeat with i = 1 to tMaxRows
--      if the number of items in line i of the cREVTable["currentview"] of pObject > tMaxColumns
--      then
--        put the number of items in line i of the cREVTable["currentview"] of pObject into tMaxColumns
--      end if
--    end repeat
--    if txcell > tMaxColumns then
--      put txcell into tMaxColumns
--    end if
--    if tycell > tMaxRows then
--      if the last char of tNewField is not cr then
--        put cr after tNewfield  
--      end if
--      repeat with i = 1 to (tycell - tMaxRows)
--        repeat with j = 1 to (tMaxColumns)
--          put tab after tNewfield
--        end repeat   
--        put cr after tNewfield  
--      end repeat
--      if the last char of tNewField is cr then
--        delete last char of tNewField
--      end if
--    else
--      put the number of items in line tycell of tNewField into tnumbercol
--      --answer "tnumcol" && tnumbercol
--      --answer "tmaxcol" && tMaxColumns
--      put line tycell of tNewField into tNewline
--      if the last char of tNewline is cr then
--        delete last char of tNewline
--      end if
--      repeat with i = (tnumbercol + 1) to tMaxColumns
--        put tab after tNewline
--      end repeat
--      put tNewline into line tycell of tNewField
--    end if   
--     
--    put tNewText into item txcell of line tycell tNewField
--    set the cREVTable["currentview"] of pObject to tNewField 
--    put empty into tColumnValues
--    repeat with i = 1 to tMaxColumns
--      put item i of line tycell of tNewField & cr after tColumnValues
--    end repeat
--    delete last char of tColumnValues
--    send "oxtUpdateDatabase pObject,txcell,tycell,tNewText" to pObject
--  end if
--  oxtUpdateScrollInfo pObject
--  oxtDisplayFormattedData pObject
--  if exists(pObject) then
--    send "oxtUpdateCellValue pObject,txcell,tycell,tcurrentcell,tNewText" to pObject
--  end if
--end oxtWriteCellField
--js::20040203::new_code
on oxtWriteCellField pObject
  local txcell, tycell, tCurrentView, tFieldName, tFieldRef, tNewText, tNewHtmlText, tCurrentHtmlText
  --oxtSetScrollInfo pObject
  put the cREVTable["currentxcell"] of pObject into txcell
  put the cREVTable["currentycell"] of pObject into tycell 
  put the cREVTable["currentview"] of pObject into tCurrentView
  put oxtGetCellName(pObject) into tFieldName 
  
  if there is not a field tFieldName then exit oxtWriteCellField
  put the long ID of field tFieldName into tFieldRef
  put the text of field tFieldName into tNewText
  put the htmltext of field tFieldName into tNewHtmlText
  -- now that we have what we need, abuse the temp field a bit *chuckle*
  lock screen
  lock messages
  -- if the currentview is not yet in htmlText, make sure to convert it
  if isHTML(tCurrentView)
  then set the htmltext of field tFieldName to tCurrentView
  else set the text of field tFieldName to tCurrentView
  set the itemDelimiter to tab
  -- OXT-Beyond: a cell that is not in the text yet (a row below the last
  -- one, a column past the end of a shorter row) is made first, with the
  -- returns and tabs up to it. "set the htmlText of item x of line y" of
  -- a cell that is not there does not make it: what was typed went into
  -- another cell (the start of the next row, or the end of the table) or
  -- nowhere, in LiveCode Community too (LiveCode bug 20494). A cell that
  -- is there is not touched by this.
  if the number of lines of field tFieldName < tycell \
        or the number of items of line tycell of field tFieldName < txcell then
    put empty into item txcell of line tycell of field tFieldName
  end if
  put the htmltext of item txcell of line tycell of field tFieldName into tCurrentHtmlText
  if tCurrentHtmltext contains "#9;" then
    put "<p></p>" into tCurrentHtmlText
  end if
  ## NOTE :: DO NOT REMOVE THE LOCK MESSAGES OR YOU'LL GET AN ERROR AFTER SETTING THE HTMLTEXT !!!
  if not (tNewHtmlText = tCurrentHtmlText) then
    set the htmltext of item txcell of line tycell of tFieldRef to tNewHtmlText
    set the cREVTable["currentview"] of pObject to the htmlText of tFieldRef
    try -- this has to be try because there may not be a database library in a standalone
      send "revUpdateDatabase pObject,txcell,tycell,tNewText" to pObject
    catch tError
    end try
  end if
  -- and unlock things again
  unlock messages
  unlock screen
  -- move on with the other updates
  oxtUpdateScrollInfo pObject
  oxtDisplayFormattedData pObject
  if exists(pObject) then
    send "revUpdateCellValue pObject,txcell,tycell,tcurrentcell,tNewText" to pObject
  end if
end oxtWriteCellField
--js::20040203::end
--js::20040715::end

--js::20040715::start
--    fixed bug #67
--js::20040715::old_code
--on oxtDisplayFormattedData pObject
--  put the cREVTable["currentview"] of pObject into tField
--  set the cREVTable["formattedview"] of pObject to tField
--  if the cREVTable["cellformat"] of pObject is true then
--    oxtDoFormatting pObject
--  end if
--  set the text of pObject to the cREVTable["formattedview"] of pObject
--end oxtDisplayFormattedData
--js::20040715::new_code
on oxtDisplayFormattedData pObject
  local tField, tFormattedView
  put the cREVTable["currentview"] of pObject into tField
  set the cREVTable["formattedview"] of pObject to tField
  if the cREVTable["cellformat"] of pObject is true then
    oxtDoFormatting pObject
  end if
  put the cREVTable["formattedview"] of pObject into tFormattedView
  if isHTML(tFormattedView)
  then set the htmltext of pObject to tFormattedView
  else set the text of pObject to tFormattedView
end oxtDisplayFormattedData
--js::20040715::end

function oxtPercentageDisplay pPrefixList, pNumber, pGroup
  local tDecimalPlaces, tFormat, tFormattedNumber
  put pPrefixList into tDecimalPlaces
  if pGroup >= (the number of items in tDecimalPlaces) then
    put item (the number of items in tDecimalPlaces) of tDecimalPlaces into tDecimal
  else
    put item pGroup of tDecimalPlaces into tDecimal
  end if
  put "%0." into tFormat
  put tDecimal after tFormat
  put "f" after tFormat
  put (pNumber * 100) into pNumber
  put format(tFormat,pNumber) into tFormattedNumber
  put "%" after tFormattedNumber
  return tFormattedNumber
end oxtPercentageDisplay

function oxtGenericDisplay pPrefixList, pNumber, pGroup
  local tGenericSymbol, tFormattedNumber
  set the itemDelimiter to comma
  --  put the cREVTable["genericsymbol"] of pObject into tGenericSymbol
  put pPrefixList into tGenericSymbol
  if pGroup >= (the number of items in tGenericSymbol) then
    put item (the number of items in tGenericSymbol) of tGenericSymbol into tGeneric
  else
    put item pGroup of tGenericSymbol into tGeneric
  end if
  put tGeneric into tFormattedNumber
  put pNumber after tFormattedNumber
  return tFormattedNumber
end oxtGenericDisplay

function oxtPrefixDisplay pPrefixList, pNumber, pGroup
  local tGenericSymbol, tFormattedNumber
  set the itemDelimiter to comma
  --  put the cREVTable["genericsymbol"] of pObject into tGenericSymbol
  put pPrefixList into tGenericSymbol
  if pGroup >= (the number of items in tGenericSymbol) then
    put item (the number of items in tGenericSymbol) of tGenericSymbol into tGeneric
  else
    put item pGroup of tGenericSymbol into tGeneric
  end if
  put tGeneric into tFormattedNumber
  put pNumber after tFormattedNumber
  return tFormattedNumber
end oxtPrefixDisplay

function oxtSuffixDisplay pPrefixList, pNumber, pGroup
  local tGenericSymbol, tFormattedNumber
  set the itemDelimiter to comma
  --  put the cREVTable["genericsymbol"] of pObject into tGenericSymbol
  put pPrefixList into tGenericSymbol
  if pGroup >= (the number of items in tGenericSymbol) then
    put item (the number of items in tGenericSymbol) of tGenericSymbol into tGeneric
  else
    put item pGroup of tGenericSymbol into tGeneric
  end if
  put pNumber into tFormattedNumber
  put tGeneric after tFormattedNumber
  return tFormattedNumber
end oxtSuffixDisplay

function oxtDecimalDisplay pPrefixList, pNumber, pGroup
  local tDecimalPlaces, tFormat, tFormattedNumber
  set the itemDelimiter to comma
  --  put the cREVTable["decimalplaces"] of pObject into tDecimalPlaces
  put pPrefixList into tDecimalPlaces
  if pGroup >= (the number of items in tDecimalPlaces) then
    put item (the number of items in tDecimalPlaces) of tDecimalPlaces into tDecimal
  else
    put item pGroup of tDecimalPlaces into tDecimal
  end if
  put "%0." into tFormat
  put tDecimal after tFormat
  put "f" after tFormat
  put format(tFormat,pNumber) into tFormattedNumber
  return tFormattedNumber
end oxtDecimalDisplay

function oxtScientificDisplay pPrefixList, pNumber, pGroup
  local tScientificPlaces, tFormat, tFormattedNumber
  set the itemDelimiter to comma
  --  put the cREVTable["scientificplaces"] of pObject into tScientificPlaces
  put pPrefixList into tScientificPlaces
  if pGroup >= (the number of items in tScientificPlaces) then
    put item (the number of items in tScientificPlaces) of tScientificPlaces into tScientific
  else
    put item pGroup of tScientificPlaces into tScientific
  end if
  put "%0." into tFormat
  put tScientific after tFormat
  put "e" after tFormat
  put format(tFormat,pNumber) into tFormattedNumber
  return tFormattedNumber
end oxtScientificDisplay
  
function oxtDateDisplay pPrefixList, pNumber, pGroup
  local tDateType, tFormattedNumber
  set the itemDelimiter to comma
  --  put the cREVTable["datetypes"] of pObject into tDateType
  put pPrefixList into tDateType
  if pGroup >= (the number of items in tDateType) then
    put item (the number of items in tDateType) of tDateType into tDate 
  else
    put item pGroup of tDateType into tDate
  end if
  switch tDate
  case "long"
    convert pNumber to long date
    break
  case "system"
    convert pNumber to system date
    break
  case "internet"
    convert pNumber to internet date
    break
  case "short"
    convert pNumber to short date
    break
  default
    convert pNumber to system date
  end switch
  
  put pNumber into tFormattedNumber
  return tFormattedNumber
end oxtDateDisplay
    
on oxtDoFormatting pObject
  local tFormatList, tCellList, tTypeList, tType, tPrefixList
  put the cREVTable["formatlist"] of pObject into tFormatList
  if tFormatList is not empty then
    set the itemDelimiter to tab
    repeat with i = 1 to the number of lines in tFormatList
      if line i of tFormatList is not empty then
        put item 1 of line i of tFormatList into tCellList
        put item 2 of line i of tFormatList into tTypeList
        set the itemDelimiter to ":"
        put item 1 of tTypeList into tType
        put item 2 of tTypeList into tPrefixList
        switch tType
        case "Date"
          oxtDateFormat pObject,tCellList,tPrefixList
          break
        case "Prefix"
          oxtPrefixFormat pObject,tCellList,tPrefixList
          break
        case "Suffix"
          oxtSuffixFormat pObject,tCellList,tPrefixList
          break
          --        case "Generic"
          --          oxtGenericFormat pObject,tCellList,tPrefixList
          --          break
        case "Scientific"
          oxtScientificFormat pObject,tCellList,tPrefixList
          break
        case "Percentage"
          oxtPercentageFormat pObject,tCellList,tPrefixList
          break
        case "Decimal"
          oxtDecimalFormat pObject,tCellList,tPrefixList
          break
        end switch
      end if
      set the itemDelimiter to tab
    end repeat
  end if
  --  oxtPercentageFormat pObject
  --  oxtGenericFormat pObject
  --  oxtDecimalFormat pObject
  --  oxtScientificFormat pObject
  --  oxtDateFormat pObject
end oxtDoFormatting

on oxtDecimalFormat pObject,pCellList,pPrefixList
  local tRawList, tList, tCell, txcell, tycell, tgroup, tValue, tFormattedValue
  --  if the cREVTable["decimalformat"] of pObject is not empty then 
  --    put the cREVTable["decimalformat"] of pObject into tRawList
  if pCellList is not empty then
    put pCellList into tRawList
    put oxtUnParseCellList(tRawList) into tList
    set the itemDelimiter to space
    repeat with i = 1 to the number of items in tList
      put item i of tList into tCell
      set the itemDelimiter to comma
      put item 1 of tCell into txcell
      put item 2 of tCell into tycell
      put item 3 of tCell into tgroup
      put oxtReadCellValue(pObject,txcell,tycell) into tValue
      if (tValue is not empty) and (tValue is a number) then
        put oxtDecimalDisplay(pPrefixList,tValue,tgroup) into tFormattedValue
        oxtWriteCellValue pObject,txcell,tycell,tFormattedValue
      end if
      set the itemDelimiter to space
    end repeat
  end if
end oxtDecimalFormat

on oxtScientificFormat pObject,pCellList,pPrefixList
  local tRawList, tList, tCell, txcell, tycell, tgroup, tValue, tFormattedValue
  --  if the cREVTable["scientificformat"] of pObject is not empty then 
  --    put the cREVTable["scientificformat"] of pObject into tRawList
  if pCellList is not empty then
    put pCellList into tRawList
    put oxtUnParseCellList(tRawList) into tList
    set the itemDelimiter to space
    repeat with i = 1 to the number of items in tList
      put item i of tList into tCell
      set the itemDelimiter to comma
      put item 1 of tCell into txcell
      put item 2 of tCell into tycell
      put item 3 of tCell into tgroup
      put oxtReadCellValue(pObject,txcell,tycell) into tValue
      if (tValue is not empty) and (tValue is a number) then
        put oxtScientificDisplay(pPrefixList,tValue,tgroup) into tFormattedValue
        oxtWriteCellValue pObject,txcell,tycell,tFormattedValue
      end if
      set the itemDelimiter to space
    end repeat
  end if
end oxtScientificFormat

on oxtDateFormat pObject,pCellList,pPrefixList
  local tRawList, tList, tCell, txcell, tycell, tgroup, tValue, tFormattedValue
  --  if the cREVTable["dateformat"] of pObject is not empty then 
  --    put the cREVTable["dateformat"] of pObject into tRawList
  if pCellList is not empty then
    put pCellList into tRawList
    put oxtUnParseCellList(tRawList) into tList
    set the itemDelimiter to space
    repeat with i = 1 to the number of items in tList
      put item i of tList into tCell
      set the itemDelimiter to comma
      put item 1 of tCell into txcell
      put item 2 of tCell into tycell
      put item 3 of tCell into tgroup
      put oxtReadCellValue(pObject,txcell,tycell) into tValue
      if (tValue is not empty) and (tValue is a date) then
        put oxtDateDisplay(pPrefixList,tValue,tgroup) into tFormattedValue
        oxtWriteCellValue pObject,txcell,tycell,tFormattedValue
      end if
      set the itemDelimiter to space
    end repeat
  end if
end oxtDateFormat
    
on oxtPercentageFormat pObject,pCellList,pPrefixList
  local tRawList, tList, tCell, txcell, tycell, tgroup, tValue, tFormattedValue
  --  if the cREVTable["percentageformat"] of pObject is not empty then 
  --    put the cREVTable["percentageformat"] of pObject into tRawList
  if pCellList is not empty then
    put pCellList into tRawList
    put oxtUnParseCellList(tRawList) into tList
    set the itemDelimiter to space
    repeat with i = 1 to the number of items in tList
      put item i of tList into tCell
      set the itemDelimiter to comma
      put item 1 of tCell into txcell
      put item 2 of tCell into tycell
      put item 3 of tCell into tgroup
      put oxtReadCellValue(pObject,txcell,tycell) into tValue
      if (tValue is not empty) and (tValue is a number) then
        put oxtPercentageDisplay(pPrefixList,tValue,tgroup) into tFormattedValue
        oxtWriteCellValue pObject,txcell,tycell,tFormattedValue
      end if
      set the itemDelimiter to space
    end repeat
  end if
end oxtPercentageFormat

on oxtGenericFormat pObject,pCellList,pPrefixList
  local tRawList, tList, tCell, txcell, tycell, tgroup, tValue, tFormattedValue
  --  if the cREVTable["genericformat"] of pObject is not empty then 
  --    put the cREVTable["genericformat"] of pObject into tRawList
  if pCellList is not empty then
    put pCellList into tRawList
    put oxtUnParseCellList(tRawList) into tList
    set the itemDelimiter to space
    repeat with i = 1 to the number of items in tList
      put item i of tList into tCell
      set the itemDelimiter to comma
      put item 1 of tCell into txcell
      put item 2 of tCell into tycell
      put item 3 of tCell into tgroup
      put oxtReadCellValue(pObject,txcell,tycell) into tValue
      if tValue is not empty then
        put oxtGenericDisplay(pPrefixList,tValue,tgroup) into tFormattedValue
        oxtWriteCellValue pObject,txcell,tycell,tFormattedValue
      end if
      set the itemDelimiter to space
    end repeat
  end if
end oxtGenericFormat

on oxtPrefixFormat pObject,pCellList,pPrefixList
  local tRawList, tList, tCell, txcell, tycell, tgroup, tValue, tFormattedValue
  --  if the cREVTable["genericformat"] of pObject is not empty then 
  --    put the cREVTable["genericformat"] of pObject into tRawList
  if pCellList is not empty then
    put pCellList into tRawList
    put oxtUnParseCellList(tRawList) into tList
    set the itemDelimiter to space
    repeat with i = 1 to the number of items in tList
      put item i of tList into tCell
      set the itemDelimiter to comma
      put item 1 of tCell into txcell
      put item 2 of tCell into tycell
      put item 3 of tCell into tgroup
      put oxtReadCellValue(pObject,txcell,tycell) into tValue
      if tValue is not empty then
        put oxtPrefixDisplay(pPrefixList,tValue,tgroup) into tFormattedValue
        oxtWriteCellValue pObject,txcell,tycell,tFormattedValue
      end if
      set the itemDelimiter to space
    end repeat
  end if
end oxtPrefixFormat

on oxtSuffixFormat pObject,pCellList,pPrefixList
  local tRawList, tList, tCell, txcell, tycell, tgroup, tValue, tFormattedValue
  --  if the cREVTable["genericformat"] of pObject is not empty then 
  --    put the cREVTable["genericformat"] of pObject into tRawList
  if pCellList is not empty then
    put pCellList into tRawList
    put oxtUnParseCellList(tRawList) into tList
    set the itemDelimiter to space
    repeat with i = 1 to the number of items in tList
      put item i of tList into tCell
      set the itemDelimiter to comma
      put item 1 of tCell into txcell
      put item 2 of tCell into tycell
      put item 3 of tCell into tgroup
      put oxtReadCellValue(pObject,txcell,tycell) into tValue
      if tValue is not empty then
        put oxtSuffixDisplay(pPrefixList,tValue,tgroup) into tFormattedValue
        oxtWriteCellValue pObject,txcell,tycell,tFormattedValue
      end if
      set the itemDelimiter to space
    end repeat
  end if
end oxtSuffixFormat

function oxtUnParseCellList pRawList
  local tCellList, tRawCell, topleftcell, bottomrightcell, columnstart, columnfinish, rowstart, rowfinish
  set the itemDelimiter to space
  put empty into tCellList
  repeat with i = 1 to the number of items in pRawList
    put item i of pRawList into tRawCell
    set the itemDelimiter to ":"
    if the number of items in tRawCell = 1 then
      put tRawCell & "," & i & " " after tCellList
    else
      put item 1 of tRawCell into topleftcell
      put item 2 of tRawCell into bottomrightcell
      set the itemDelimiter to comma
      put item 1 of topleftcell into columnstart
      put item 1 of bottomrightcell into columnfinish
      put item 2 of topleftcell into rowstart
      put item 2 of bottomrightcell into rowfinish
      repeat with j = columnstart to columnfinish
        repeat with k = rowstart to rowfinish
          put j & "," & k & "," & i & " " after tCellList
        end repeat
      end repeat
    end if
    set the itemDelimiter to space
  end repeat
  if the last char of tCellList is space then
    delete the last char of tCellList  
  end if
  return tCellList
end oxtUnParseCellList

function oxtParseCellList pObject, pColumnList
  local maxrows, tParseList, tParseColumn, leftcolumn, rightcolumn
  set the itemDelimiter to comma
  put the cREVTable["viewablerows"] of pObject into maxrows
  put empty into tParseList
  repeat with i = 1 to the number of items in pColumnList
    put item i of pColumnList into tParseColumn
    set the itemDelimiter to ":"
    if the number of items in tParseColumn = 1 then
      put tParseColumn & "," & "1" & ":" & tParseColumn & "," & maxrows & " " after tParseList
    else
      put item 1 of tParseColumn into leftcolumn
      put item 2 of tParseColumn into rightcolumn
      put leftcolumn & "," & "1" & ":" & rightcolumn & "," & maxrows & " " after tParseList
    end if
    set the itemDelimiter to comma
  end repeat
  if the last char of tParseList is space then
    delete last char of tParseList  
  end if
  return tParseList
end oxtParseCellList

on mouseUp
  if (word 1 of the tool is "browse") and \
      (the cREVTable["celledit"] of the long id of the target is true) and \
      (the cREVGeneral["table"] of the long id of the target is true) and \
      (within(the long id of the target, the clickLoc))
  then
    lock screen
    oxtDeleteCellFields
    put the long id of the target into lObject
    oxtGetTableSettings lObject
    oxtCalculateCellLoc lObject
    oxtCalculateCellRect lObject
    oxtResizeTemplates lObject
    oxtCreateCellField lObject
    unlock screen
  end if
  pass mouseUp
end mouseUp

--js::20040715::start
--    fixed bug #67
--js::20040715::old_code
--on oxtGetTableSettings pObject
--  set the cREVTable["currentxmouseloc"] of pObject to item 1 of the clickloc
--  set the cREVTable["currentymouseloc"] of pObject to item 2 of the clickloc
--  set the cREVTable["leftfieldloc"] of pObject to item 1 of the rect of pObject
--  set the cREVTable["topfieldloc"] of pObject to item 2 of the rect of pObject 
--  set the cREVTable["rightfieldloc"] of pObject to item 3 of the rect of pObject
--  set the cREVTable["bottomfieldloc"] of pObject to item 4 of the rect of pObject 
--  set the cREVTable["currenthscroll"] of pObject to the hscroll of pObject
--  set the cREVTable["currentvscroll"] of pObject to the vscroll of pObject
--  if the number of items in the tabStops of pObject is empty then
--    set the tabStops of pObject to 75
--  end if
--  set the cREVTable["numbertabstops"] of pObject to the number of items in the tabStops of pObject
--  set the cREVTable["scrollbarwidth"] of pObject to the scrollBarWidth of pObject
--  if the cREVTable["currentview"] of pObject is empty then
--    set the cREVTable["currentview"] of pObject to the text of pObject
--  end if
--  oxtCalculateCellSpacing pObject
--  oxtCalculateViewableArea pObject
--end oxtGetTableSettings
--js::20040715::new_code
on oxtGetTableSettings pObject
   set the cREVTable["currentxmouseloc"] of pObject to item 1 of the clickloc
   set the cREVTable["currentymouseloc"] of pObject to item 2 of the clickloc
   set the cREVTable["leftfieldloc"] of pObject to item 1 of the rect of pObject
   set the cREVTable["topfieldloc"] of pObject to item 2 of the rect of pObject 
   set the cREVTable["rightfieldloc"] of pObject to item 3 of the rect of pObject 
   set the cREVTable["bottomfieldloc"] of pObject to item 4 of the rect of pObject 
   set the cREVTable["currenthscroll"] of pObject to the hscroll of pObject
   set the cREVTable["currentvscroll"] of pObject to the vscroll of pObject
      
   -- fix 3231
   if the number of items in the tabStops of pObject is empty or the number of items in the tabStops of pObject is 0 then
      set the tabStops of pObject to 75
   end if
   
   set the cREVTable["numbertabstops"] of pObject to the number of items in the tabStops of pObject
   set the cREVTable["scrollbarwidth"] of pObject to the scrollBarWidth of pObject
   
   -- MD5 digest check after "or" added KM Oct 02 to fix 4079 - data updated by user
   if the cREVTable["currentview"] of pObject is empty or md5Digest(the cREVTable["currentview"] of pObject) is not md5Digest(the htmlText of pObject) then
      set the cREVTable["currentview"] of pObject to the htmltext of pObject
   end if
   
   oxtCalculateCellSpacing pObject
   
   oxtCalculateViewableArea pObject   
end oxtGetTableSettings
--js::20040715::end

on oxtMoveNextRow pObject
  local tycell
  put the cREVTable["currentycell"] of pObject into tycell  
  if tycell >= 1 then
    set the cREVTable["currentycell"] of pObject to (tycell + 1)
  end if
end oxtMoveNextRow

on oxtMovePrevRow pObject
  local tycell
  put the cREVTable["currentycell"] of pObject into tycell  
  if tycell > 1 then
    set the cREVTable["currentycell"] of pObject to (tycell - 1)
  end if
end oxtMovePrevRow

on oxtMoveNextColumn pObject
  local txcell
  put the cREVTable["currentxcell"] of pObject into txcell
  if txcell >= 1 then
    set the cREVTable["currentxcell"] of pObject to (txcell + 1)
  end if
end oxtMoveNextColumn

on oxtMovePrevColumn pObject
  local txcell
  put the cREVTable["currentxcell"] of pObject into txcell
   if txcell > 1 then
    set the cREVTable["currentxcell"] of pObject to (txcell - 1)
  end if
end oxtMovePrevColumn

on oxtCalculateCellSpacing pObject
  local tnumbertabs, tyspacing
  put the cREVTable["numbertabstops"] of pObject into tnumbertabs
   if tnumbertabs = 1 then
    put (item tnumbertabs of the tabStops of pObject) into txspacing
  else
    put (item tnumbertabs of the tabStops of pObject) - (item (tnumbertabs - 1) of the tabStops of pObject) into txspacing
  end if
  put the effective textheight of pObject into tyspacing
  set the cREVTable["cellxspacing"] of pObject to txspacing
  set the cREVTable["cellyspacing"] of pObject to tyspacing
end oxtCalculateCellSpacing

--js::20040715::start
--    fixed bug #67
--js::20040715::old_code
--on oxtCreateNextColumn pObject, pNumberofColumns
--  put the cREVTable["currentxcell"] of pObject into txcell
--  put the cREVTable["currentycell"] of pObject into tycell 
--  put the cREVTable["currentview"] of pObject into tNewField
--  put line tycell of tNewField into tNewline
--  if the last char of tNewline is cr then
--    delete the last char of tNewline
--  end if
--  put tab after tNewline
--  repeat with i = 1 to pNumberofColumns
--    put tab after tNewLine
--  end repeat
--  put tNewline into line tycell of tNewField
--  set the cREVTable["currentview"] of pObject to tNewField 
--  oxtDisplayFormattedData pObject
--end oxtCreateNextColumn
--js::20040715::new_code

-- new code implemented 25th august 2004
on oxtCreateNextColumn pObject, pNumberofColumns
  local txcell, tycell, tCurrentView, tFieldRef
  put the cREVTable["currentxcell"] of pObject into txcell
  put the cREVTable["currentycell"] of pObject into tycell
  put the cREVTable["currentview"] of pObject into tCurrentView
  set the itemDelimiter to tab
  -- just a rerun of the dirty trick
  lock screen
  lock messages
  create field
  put it into tFieldRef
  if isHTML(tCurrentView)
  then set the htmlText of the last field to tCurrentView
  else set the text of the last field to tCurrentView
  /* put empty into item (txcell + pNumberOfColumns) of line tycell of the last field */
  
  # OK-2008-01-25 : Unneeded iterator removed and loop optimized
  --   repeat with i = 1 to pNumberofColumns
  --     put tab after line tycell of the last field
  --   end repeat
  
  local tIndent
  repeat pNumberOfColumns times
    put tab after tIndent
  end repeat
  put tIndent after line tycell of the last field
  
  put the htmlText of tFieldRef into tCurrentView
  delete the last field
  unlock messages
  unlock screen
  set the cREVTable["currentview"] of pObject to tCurrentView
  oxtDisplayFormattedData pObject
end oxtCreateNextColumn

--js::20040715::end

--js::20040715::start
--    fixed bug #67
--js::20040715::old_code
--on oxtCheckNextColumn pObject
--  put the cREVTable["currentxcell"] of pObject into txcell
--  put the cREVTable["currentycell"] of pObject into tycell 
--  set the itemDelimiter to tab
--  put the number of items in line tycell of the cREVTable["currentview"] of pObject into tColumns 
--  set the itemDelimiter to comma
--  put the cREVTable["currentview"] of pObject into tNewField
--  if txcell >= tColumns then
--    if the last char of tNewline is cr then
--      delete the last char of tNewline
--    end if
--    put line tycell of tNewField into tNewline
--    put tab & tab after tNewline
--    put tNewline into line tycell of tNewField
--  end if
--  set the cREVTable["currentview"] of pObject to tNewField 
--  oxtDisplayFormattedData pObject
--end oxtCheckNextColumn
--js::20040715::new_code
on oxtCheckNextColumn pObject
  local txcell, tycell, tCurrentView, tColumns
  put the cREVTable["currentxcell"] of pObject into txcell
  put the cREVTable["currentycell"] of pObject into tycell 
  put the cREVTable["currentview"] of pObject into tCurrentView 
  set the itemDelimiter to tab
  -- just a rerun of the dirty trick
  lock screen
  lock messages
  create field
  if isHTML(tCurrentView)
  then set the htmlText of the last field to tCurrentView
  else set the text of the last field to tCurrentView
  put the number of items in line tycell of the last field into tColumns 
  if txcell >= tColumns then put empty into item tColumns + 2 of line tycell of the last field
  put the htmltext of the last field into tCurrentView
  delete the last field
  unlock messages
  unlock screen
  set the cREVTable["currentview"] of pObject to tCurrentView
  oxtDisplayFormattedData pObject
end oxtCheckNextColumn
--js::20040715::end

--js::20040715::start
--    fixed bug #67
--js::20040715::old_code
--on oxtCheckNextRow pObject
--  put the cREVTable["currentxcell"] of pObject into txcell
--  put the cREVTable["currentycell"] of pObject into tycell 
--  put the number of lines of the cREVTable["currentview"] of pObject into tMaxRows 
--  put the cREVTable["currentview"] of pObject into tNewField
--  set the itemDelimiter to tab
--  put 0 into tMaxColumns
--  repeat with i = 1 to tMaxRows
--    if the number of items in line i of the cREVTable["currentview"] of pObject > tMaxColumns
--    then
--      put the number of items in line i of the cREVTable["currentview"] of pObject into tMaxColumns
--    end if
--  end repeat
--  if txcell > tMaxColumns then
--    put txcell into tMaxColumns
--  end if
--  if tycell >= tMaxRows then
--    if the last char of tNewField is not cr then
--      put cr after tNewfield
--    end if
--    repeat with i = 1 to 2  
--      repeat with j = 1 to (tMaxColumns)
--        put tab after tNewfield
--      end repeat
--      put cr after tNewField
--    end repeat
--    if the last char of tNewField is cr then
--      delete last char of tNewField   
--    end if
--  end if
--  set the cREVTable["currentview"] of pObject to tNewField 
--  oxtDisplayFormattedData pObject
--end oxtCheckNextRow
--js::20040715::new_code
on oxtCheckNextRow pObject
  local txcell, tycell, tCurrentView, tFieldRef, tMaxRows, tMaxColumns
  put the cREVTable["currentxcell"] of pObject into txcell
  put the cREVTable["currentycell"] of pObject into tycell 
  put the cREVTable["currentview"] of pObject into tCurrentView 
  set the itemDelimiter to tab
  -- just a rerun of the dirty trick
  lock screen
  lock messages
  create field
  put it into tFieldRef
  if isHTML(tCurrentView)
  then set the htmlText of the last field to tCurrentView
  else set the text of the last field to tCurrentView
  put the number of lines of tCurrentView into tMaxRows
  put 1 into tMaxColumns
  
  # OK-2007-01-25 : Optmization of loop
  --  repeat with i = 1 to tMaxRows
  --    if the number of items in line i of the last field > tMaxColumns then
  --      put the number of items in line i of the last field into tMaxColumns
  --    end if
  --  end repeat
  put calculateMaxColumns(the long id of the last field, tMaxRows, tab) into tMaxColumns
  
  if txcell > tMaxColumns then
    put txcell into tMaxColumns
  end if
  ##js::20040830::start
  ##js::20040830::old_code
  --if tycell >= tMaxRows then
  --put empty into item (tMaxColumns + 1) of line (tycell + 1) of tFieldRef
  --put empty into item (tMaxColumns + 1) of line (tycell + 2) of tFieldRef
  --end if
  --put word 1 to -1 of tFieldRef into tFieldRef -- seems to get blank returns (KM)
  --put the htmltext of tFieldRef into tCurrentView
  ##js::20040830::new_code
  if tycell >= tMaxRows - 1 then
    put empty into item (tMaxColumns + 1) of line (tycell + 1) of the last field
    put empty into item (tMaxColumns + 1) of line (tycell + 2) of the last field
  end if
  put the htmltext of the last field into tCurrentView
  ##js::20040830::end
  delete the last field
  unlock messages
  unlock screen
  set the cREVTable["currentview"] of pObject to tCurrentView
  oxtDisplayFormattedData pObject
end oxtCheckNextRow
--js::20040715::end

# OK-2008-01-25 : Refactored and optimized duplicated code
# Parameters
#    pField : reference to a field object
#    pMaxRows : the maximum number of lines to count down to
# Description
#   Returns the largest number of items on a line of pField up to pMaxRows
private function calculateMaxColumns pField, pMaxRows, pDelimiter
  local tRowNumber
  put 0 into tRowNumber
  
  set the itemDelimiter to pDelimiter
  
  local tMaxColumns
  repeat for each line tLine in the text of pField
    local tItemCount
    put the number of items of tLine into tItemCount
    if tItemCount > tMaxColumns then
      put tItemCount into tMaxColumns
    end if
    add 1 to tRowNumber
    if tRowNumber > pMaxRows then
      exit repeat
    end if
  end repeat
  
  return tMaxColumns
end calculateMaxColumns



on oxtCalculateCellLoc pObject
  local txmouseloc, tymouseloc, txfieldloc, tyfieldloc, thscroll, tvscroll, txspacing, tyspacing, tnumbertabs, tcolumnpixel, trowpixel, txpixel, typixel, txcount, tycount
  oxtUpdateScrollInfo pObject
  put the cREVTable["currentxmouseloc"] of pObject into txmouseloc
  put the cREVTable["currentymouseloc"] of pObject into tymouseloc
  put the cREVTable["leftfieldloc"] of pObject into txfieldloc
  put the cREVTable["topfieldloc"] of pObject into tyfieldloc 
  put the cREVTable["currenthscroll"] of pObject into thscroll
  put the cREVTable["currentvscroll"] of pObject into tvscroll
  put the cREVTable["cellxspacing"] of pObject into txspacing
  put the cREVTable["cellyspacing"] of pObject into tyspacing
  put the cREVTable["numbertabstops"] of pObject into tnumbertabs
  
  // SN-2015-06-23: [[ Bug 15522 ]] Apply fix proposed by Bernd Niggemann
  put txmouseloc + thscroll - txfieldloc - the leftMargin of pObject - the borderWidth  of pObject + 2  into tcolumnpixel   -- BN subracted leftMargin and borderWidth
  put tymouseloc + tvscroll - tyfieldloc - the topMargin of pObject - the borderWidth of pObject + 2 into trowpixel   -- BN subtracted topMargin and borderWidth
  
  put 0 into txpixel
  put 0 into typixel
  put 0 into txcount
  put 0 into tycount
  
  repeat until txpixel > tcolumnpixel
    put txcount + 1 into txcount
    if txcount <= tnumbertabs then
      put item txcount of the tabStops of pObject into txpixel 
      --put txpixel + txfieldloc into trightrect
      --      if txcount = 1 then
      --        put txfieldloc into tleftrect
      --      else
      --        put txfieldloc + (item (txcount - 1) of the tabStops of pObject) into tleftrect
      --      end if
    else
      put txpixel + txspacing into txpixel
      --put txpixel + txfieldloc into trightrect
      --put txpixel + txfieldloc - txspacing into tleftrect
    end if
  end repeat
  
  
  put word 2 of the clickLine into tycount
  if tycount is empty then
    -- recursive search for line number
    repeat until typixel > trowpixel
      put tycount + 1 into tycount
      put typixel + tyspacing into typixel
      --put typixel + tyfieldloc into tbottomrect
      --put typixel + tyfieldloc - tyspacing into ttoprect
    end repeat
  end if
   
  if the cREVTable["maxColumnCount"] of pObject is a number then
    put min(the cREVTable["maxColumnCount"] of pObject,txcount) into txcount
  end if
   
  set the cREVTable["currentxcell"] of pObject to txcount
  set the cREVTable["currentycell"] of pObject to tycount  
end oxtCalculateCellLoc

--js::20040715::start
--    fixed bug #67
--js::20040715::old_code
--on oxtCalculateViewableArea pObject
--  oxtUpdateScrollInfo pObject
--  put the cREVTable["rightfieldloc"] of pObject into txmouseloc
--  put the cREVTable["bottomfieldloc"] of pObject into tymouseloc
--  put the cREVTable["leftfieldloc"] of pObject into txfieldloc
--  put the cREVTable["topfieldloc"] of pObject into tyfieldloc 
--  put the cREVTable["currenthscroll"] of pObject into thscroll
--  put the cREVTable["currentvscroll"] of pObject into tvscroll
--  put the cREVTable["cellxspacing"] of pObject into txspacing
--  put the cREVTable["cellyspacing"] of pObject into tyspacing
--  put the cREVTable["numbertabstops"] of pObject into tnumbertabs
--  put the number of lines of the cREVTable["currentview"] of pObject into tMaxRows
--  put txmouseloc + thscroll - txfieldloc into tcolumnpixel
--  put tymouseloc + tvscroll - tyfieldloc into trowpixel
--  put 0 into txpixel
--  put 0 into typixel
--  put 0 into txcount
--  put 0 into tycount
--  
--  repeat until txpixel > tcolumnpixel
--    put txcount + 1 into txcount
--    if txcount <= tnumbertabs then
--      put item txcount of the tabStops of pObject into txpixel 
--      --put txpixel + txfieldloc into trightrect
--      --      if txcount = 1 then
--      --        put txfieldloc into tleftrect
--      --      else
--      --        put txfieldloc + (item (txcount - 1) of the tabStops of pObject) into tleftrect
--      --      end if
--    else
--      put txpixel + txspacing into txpixel
--      --put txpixel + txfieldloc into trightrect
--      --put txpixel + txfieldloc - txspacing into tleftrect
--    end if
--  end repeat
--  
--  repeat until typixel > trowpixel
--    put tycount + 1 into tycount
--    put typixel + tyspacing into typixel
--    --put typixel + tyfieldloc into tbottomrect
--    --put typixel + tyfieldloc - tyspacing into ttoprect
--  end repeat
--   
--  put 0 into tMaxColumns
--  repeat with i = 1 to tMaxRows
--    if the number of items in line i of the cREVTable["currentview"] of pObject > tMaxColumns
--    then
--      put the number of items in line i of the cREVTable["currentview"] of pObject into tMaxColumns
--    end if
--  end repeat
--  if (tMaxRows is not empty) and (tMaxRows > tycount) then
--    put tMaxRows into tycount
--  end if
--  if (tMaxColumns is not empty) and (tMaxColumns > txcount) then
--    put tMaxColumns into txcount
--  end if
--  
--  set the cREVTable["viewablecolumns"] of pObject to txcount
--  set the cREVTable["viewablerows"] of pObject to tycount  
--end oxtCalculateViewableArea
--js::20040715::new_code
on oxtCalculateViewableArea pObject
   local txmouseloc, tymouseloc, txfieldloc, tyfieldloc, thscroll, tvscroll, txspacing, tyspacing, tnumbertabs, tcurrentview, tMaxRows, tcolumnpixel, trowpixel, txpixel, typixel, txcount, tycount, tMaxColumns
   oxtUpdateScrollInfo pObject
   put the cREVTable["rightfieldloc"] of pObject into txmouseloc
   put the cREVTable["bottomfieldloc"] of pObject into tymouseloc
   put the cREVTable["leftfieldloc"] of pObject into txfieldloc
   put the cREVTable["topfieldloc"] of pObject into tyfieldloc 
   put the cREVTable["currenthscroll"] of pObject into thscroll
   put the cREVTable["currentvscroll"] of pObject into tvscroll
   put the cREVTable["cellxspacing"] of pObject into txspacing
   put the cREVTable["cellyspacing"] of pObject into tyspacing
   put the cREVTable["numbertabstops"] of pObject into tnumbertabs
   put the cREVTable["currentview"] of pObject into tcurrentview
   put the number of lines of tcurrentview into tMaxRows
   put txmouseloc + thscroll - txfieldloc into tcolumnpixel
   put tymouseloc + tvscroll - tyfieldloc into trowpixel
   put 0 into txpixel
   put 0 into typixel
   put 0 into txcount
   put 0 into tycount
   
   ## Bug 11189
   ## When last 2 values of tab stops were the same this was causing an infinte loop
   if txspacing < 1 then put 1 into txspacing
   repeat until txpixel > tcolumnpixel
      put txcount + 1 into txcount
      if txcount <= tnumbertabs then 
         if item  txcount of the tabStops of pObject > txpixel then
            put item txcount of the tabStops of pObject into txpixel 
         else
            put txpixel + txspacing into txpixel
         end if 
      else
         put txpixel + txspacing into txpixel
      end if
   end repeat

   repeat until typixel > trowpixel
      put tycount + 1 into tycount
      put typixel + tyspacing into typixel
   end repeat

   -- and the dirty trick rears its head again
   lock screen
   lock messages
   create field
   if isHTML(tcurrentview)
   then set the htmltext of the last field to tcurrentview
   else set the text of the last field to tcurrentview
   put 0 into tMaxColumns
   # OK-2008-01-25 : Optimization of loop
   --  repeat with i = 1 to tMaxRows
   --    if the number of items in line i of the last field > tMaxColumns
   --    then put the number of items in line i of the last field into tMaxColumns
   --  end repeat
   put calculateMaxColumns(the long id of the last field, tMaxRows, tab) into tMaxColumns

   delete the last field
   unlock messages
   unlock screen
   -- proceed as if nothing happened
   if (tMaxRows is not empty) and (tMaxRows > tycount) then
      put tMaxRows into tycount
   end if
   if (tMaxColumns is not empty) and (tMaxColumns > txcount) then
      put tMaxColumns into txcount
   end if

   set the cREVTable["viewablecolumns"] of pObject to txcount
   set the cREVTable["viewablerows"] of pObject to tycount  

end oxtCalculateViewableArea
--js::20040715::end

// SN-2015-06-24: [[ ImprovedTable ]] Take in consideration spaceBelow,
//  spaceAbove and padding in case a scrolling is required
private function lineHeight pObject, pLineNumber, pLineSpacing
   local tLineHeight
   put pLineSpacing + 2 * the padding of line pLineNumber of pObject \
         + the spaceAbove of line pLineNumber of pObject into tLineHeight
   
   if pLineNumber > 1 then
      add the spaceBelow of line pLineNumber - 1 of pObject to tLineHeight
   end if
   
   return tLineHeight
end lineHeight

// SN-2015-06-23: [[ ImproveTableNav ]] Paragraph tags can have
//  properties such as spaceabove - that is the regex matching them
private function paragraphTagRegex
   return "<p( [a-zA-Z0-9]+=" & quote & "[a-zA-Z0-9]+" & quote & ")*>"
end paragraphTagRegex

//  If the text is not seen as HTML text when it is, then the text of the
//  table field will be set to its HTMLtext (see bug 15545) 
private function isHTML pText
   local tA, tResult
   put paragraphTagRegex() into tA   
   put matchText(ptext, tA) and char -4 to -1 of pText is "</p>" into tResult
   return tresult
end isHTML

on oxtCalculateCellRect pObject
  local txfieldloc, tyfieldloc, trightfieldloc, tscrollbarwidth, thscroll, tvscroll, txspacing, tyspacing, txcell, tycell, tnumbertabs, tcellvalue, txpixel, typixel, ttoprect, tBottomrect, tTestHScroll, tCreateColumn, txmoveorg
  oxtUpdateScrollInfo pObject
  put the cREVTable["leftfieldloc"] of pObject into txfieldloc
  put the cREVTable["topfieldloc"] of pObject into tyfieldloc 
  put the cREVTable["rightfieldloc"] of pObject into trightfieldloc
  put the cREVTable["scrollbarwidth"] of pObject into tscrollbarwidth
  put the cREVTable["currenthscroll"] of pObject into thscroll
  put the cREVTable["currentvscroll"] of pObject into tvscroll
  put the cREVTable["cellxspacing"] of pObject into txspacing
  put the cREVTable["cellyspacing"] of pObject into tyspacing
  put the cREVTable["currentxcell"] of pObject into txcell
  put the cREVTable["currentycell"] of pObject into tycell
  put the cREVTable["numbertabstops"] of pObject into tnumbertabs  
  --  put oxtReadCellValue(pObject,txcell,tycell) into tcellvalue
  put oxtReadCellValue(pObject,txcell,tycell,"html") into tcellvalue
  set the cREVTable["currentcellvalue"] of pObject to tcellvalue
  set the itemDelimiter to comma
  
 -- SN-2015-06-23: [[ ImprovedTableNav ]] the margins can be a list of 4 items, if not all equal
  local t_left_fudge, t_top_fudge, t_right_fudge, t_bottom_fudge
  put the leftMargin of pObject + the borderWidth of pObject into t_left_fudge
  put the topMargin of pObject + the borderWidth of pObject into t_top_fudge
  put the rightMargin of pObject + the borderWidth of pObject into t_right_fudge
  put the bottomMargin pObject + the borderWidth of pObject into t_bottom_fudge
  
  put 0 into txpixel
  put 0 into typixel
  repeat with i = 1 to txcell
     if i <= tnumbertabs then
        // We want to take into account the left fudge
      put item i of the tabStops of pObject + txfieldloc + t_left_fudge into txpixel 
      put txpixel into trightrect
      if i = 1 then
        put t_left_fudge + txfieldloc into tleftrect
      else
        put t_left_fudge + txfieldloc + (item (i - 1) of the tabStops of pObject) into tleftrect
      end if
    else
      put txpixel + txspacing into txpixel
      // SN-17-08-2015: [[ Bug 15522 ]] Fix by Bernd Niggemann (see bug report 15522)
      put txpixel into trightrect
      put trightrect - txspacing into tleftrect
    end if
  end repeat
  
  // SN-2015-06-24: [[ ImprovedTableNav ]] Refactored line height calculation
  put t_top_fudge + tyfieldloc into ttoprect
  put ttoprect into tBottomrect
  repeat with i = 1 to tycell     
     put tBottomRect into tTopRect
     add lineHeight(pObject, i, tyspacing) to tBottomRect
  end repeat
  
  put tleftrect - thscroll into tleftrect
  put trightrect - thscroll into trightrect
  put ttoprect - tvscroll into ttoprect
  put tbottomrect - tvscroll into tbottomrect
  
  // SN-2015-06-24: [[ ImprovedTableNav ]] Use the bottom fudge
  if tbottomrect > (the cREVTable["bottomfieldloc"] of pObject - the cREVTable["scrollbarwidth"] of pObject - t_bottom_fudge) then
    oxtCheckNextRow pObject
    // SN-2015-06-24: [[ ImprovedTableNav ]] Refactored line height calculation
     put lineHeight(pObject, tycell, tyspacing) into tymove
    put tvscroll + tymove into tnewvscroll
    set the cREVTable["currentvscroll"] of pObject to tnewvscroll
    oxtUpdateScrollInfo pObject
    put ttoprect - tymove into ttoprect
    put tbottomrect - tymove into tbottomrect
 end if
 // SN-2015-06-24: [[ ImprovedTableNav ]] Use the top fudge
  if ttoprect < the cREVTable["topfieldloc"] of pObject + t_top_fudge then
    // SN-2015-06-24: [[ ImprovedTableNav ]] Refactored line height calculation
    put lineHeight(pObject, tycell, tyspacing) into tymove
    put tvscroll - tymove into tnewvscroll
    if tnewvscroll < 0 then
      set the cREVTable["currentvscroll"] of pObject to 0
      put ttoprect + tymove + tnewvscroll into ttoprect
      put tbottomrect + tymove + tnewvscroll into tbottomrect
    else
      set the cREVTable["currentvscroll"] of pObject to tnewvscroll
      put ttoprect + tymove into ttoprect
      put tbottomrect + tymove into tbottomrect
    end if
    oxtUpdateScrollInfo pObject
  end if
  if trightrect > (the cREVTable["rightfieldloc"] of pObject - the cREVTable["scrollbarwidth"] of pObject - t_right_fudge) then
    oxtCheckNextColumn pObject
    if txcell <= tnumbertabs then
      if txcell = 1 then
        put (item txcell of the tabStops of pObject) into txmove
      else
        put (item txcell of the tabStops of pObject) - (item (txcell - 1) of the tabStops of pObject) into txmove
      end if
    else
      put (txspacing * 1) into txmove
    end if
    -- includes the case of cell fields being larger than text field width
    // SN-2015-06-24: [[ ImprovedTableNav ]] Adjust the cell size with the fudges
    put thscroll + (tleftrect - txfieldloc - t_left_fudge) into tnewhscroll
    put txfieldloc + t_left_fudge into tleftrect
    put tleftrect + txmove into trightrect
    if trightrect > trightfieldloc then
      put trightfieldloc - tscrollbarwidth into trightrect
    end if
    set the cREVTable["currenthscroll"] of pObject to tnewhscroll
    oxtUpdateScrollInfo pObject
    -- creates extra columns if necessary for the scrollbar
    put the hscroll of pObject into tTestHScroll
    put 1 into tCreateColumn
    repeat until tTestHScroll = tnewhscroll
      oxtCreateNextColumn pObject, tCreateColumn
      oxtUpdateScrollInfo pObject
      put the hscroll of pObject into tTestHScroll
    end repeat
 end if
 // SN-2015-06-24: [[ ImproveTableNav ]] Use left fudge
  if tleftrect < the cREVTable["leftfieldloc"] of pObject + t_left_fudge then
    if txcell <= tnumbertabs then
      if txcell = 1 then
        put (item txcell of the tabStops of pObject) into txmove
      else
        put (item txcell of the tabStops of pObject) - (item (txcell - 1) of the tabStops of pObject) into txmove
      end if
    else
      put (txspacing * 1) into txmove
    end if
    -- includes the case of cell fields being larger than text field width
    // SN-2015-06-24: [[ ImprovedTableNav ]] Adjust the cell size with the fudges
    put txmove into txmoveorg
    put txmove - (trightrect - txfieldloc - t_left_fudge) into txmove
    put thscroll - txmove into tnewhscroll
    put txfieldloc + t_left_fudge into tleftrect
    put tleftrect + txmoveorg into trightrect
    if trightrect > trightfieldloc then
      put trightfieldloc - tscrollbarwidth into trightrect
    end if
    set the cREVTable["currenthscroll"] of pObject to tnewhscroll
    oxtUpdateScrollInfo pObject
  end if
  
  // SN-2015-06-23: [[ ImprovedTableNav ]] Aesthetical fudge, to have
  //  the edition cell covering exactly the selected cell
  subtract 3 from tleftrect
  subtract 3 from trightrect
  subtract 6 from ttoprect
  subtract 5 from tbottomrect
  
  set the cREVTable["leftcellloc"] of pObject to tleftrect
  set the cREVTable["topcellloc"] of pObject to ttoprect
  set the cREVTable["rightcellloc"] of pObject to trightrect
  set the cREVTable["bottomcellloc"] of pObject to tbottomrect
  // SN-2015-06-24: [[ ImprovedTableNav ]] Add padding and spaceAbove property
  //  to the selected cell field, for more consistency
  set the cRevTable["paddingcell"] of pObject to the padding of line tycell of pObject
  set the cRevTable["spaceabovecell"] of pObject to the spaceAbove of line tycell of pObject
  //  There is no way to give the edition cell the influence of a previous line spaceBelow,
  //  so we mimic that by setting its topMargin
  local tEditionCellTopMargin
  if tycell > 1 then
     put the spaceBelow of line tycell -1 of pObject into tEditionCellTopMargin
  end if
  if tEditionCellTopMargin is empty then
     put 0 into tEditionCellTopMargin
     end if
  set the cRevTable["topmargincell"] of pObject to tEditionCellTopMargin
end oxtCalculateCellRect

function oxtGetCellRect pObject
  local tResult
  put the cREVTable["leftcellloc"] of pObject into tResult
  put "," after tResult
  put the cREVTable["topcellloc"] of pObject after tResult 
  put "," after tResult
  put the cREVTable["rightcellloc"] of pObject after tResult
  put "," after tResult
  put the cREVTable["bottomcellloc"] of pObject after tResult 
  return tResult
end oxtGetCellRect

function oxtGetCellName pObject
  local tResult
  put "revCell-" into tResult
  put the cREVTable["currentxcell"] of pObject after tResult
  put "," after tResult
  put the cREVTable["currentycell"] of pObject after tResult 
  return tResult
end oxtGetCellName

--js::20040715::start
--    fixed bug #67
--js::20040715::old_code
--function oxtReadCellValue pObject, pColumn, pRow
--  set the itemDelimiter to tab
--  put the cREVTable["currentview"] of pObject into tField
--  put item pColumn of line pRow of tField into tValue
--  return tValue
--end oxtReadCellValue
--js::20040715::new_code
function oxtReadCellValue pObject, pColumn, pRow, pFormat
  local tCurrentView, tFieldRef
  set the itemDelimiter to tab
  put the cREVTable["currentview"] of pObject into tCurrentView
  -- you guessed it, dirty trick upcoming
  lock screen
  lock messages
  create field
  put it into tFieldRef
  if isHTML(tcurrentview)
  then set the htmltext of the last field to tcurrentview
  else set the text of the last field to tcurrentview
  if pFormat is "html" then
    put the htmltext of item pColumn of line pRow of tFieldRef into tValue
    if tValue contains "#9;" then
      put "<p></p>" into tValue
    end if
  else put item pColumn of line pRow of the text of tFieldRef into tValue--mf:20050708 bug #2225
  delete the last field
  --NOTE::end
  unlock messages
  unlock screen
  return tValue
end oxtReadCellValue
--js::20040715::end

--js::20040715::start
--    fixed bug #67
--js::20040715::old_code
--on oxtWriteCellValue pObject, pColumn, pRow, pValue
--  set the itemDelimiter to tab
--  put the cREVTable["formattedview"] of pObject into tNewField
--  put pValue into item pColumn of line pRow tNewField
--  set the cREVTable["formattedview"] of pobject to tNewField
--end oxtWriteCellValue
--js::20040715::new_code
on oxtWriteCellValue pObject, pColumn, pRow, pValue
  local tCurrentView, tFieldRef
  set the itemDelimiter to tab
  put the cREVTable["currentview"] of pObject into tCurrentView
  -- you guessed it, dirty trick upcoming
  lock screen
  lock messages
  create field
  put it into tFieldRef
  if isHTML(tCurrentView)
  then set the htmltext of the last field to tcurrentview
  else set the text of the last field to tcurrentview
  if isHTML(pValue)
  then set the htmltext of item pColumn of line pRow of tFieldRef to pValue
  else put pValue into item pColumn of line pRow of the last field--mf::20050708 bug #2225
  put the htmltext of the last field into tcurrentview
  delete the last field
  unlock messages
  unlock screen
  set the cREVTable["currentview"] of pObject to tCurrentView
  set the htmlText of pObject to tCurrentView--mf::20050708 bug #2225
end oxtWriteCellValue
--js::20040715::end

--js::20040715::start
--    fixed bug #67
--js::20040715::old_code
--on oxtResizeTemplates pObject
--  put oxtGetCellName(pObject) into lFieldName
--  put oxtGetCellRect(pObject) into tRect
--  put ((item 1 of tRect) + (item 3 of tRect)) / 2 into tavlength
--  put ((item 2 of tRect) + (item 4 of tRect)) / 2 into tavheight
--  put (item 3 of tRect) - (item 1 of tRect) into tLength
--  put (item 4 of tRect) - (item 2 of tRect) into tHeight
--  set the location of the templatefield to (tavlength,tavheight)
--  set the height of the templatefield to tHeight
--  set the width of the templatefield to tLength
--  set the threeD of the templatefield to true
--  set the borderWidth of the templatefield to 1
--  set the text of the templatefield to the cREVTable["currentcellvalue"] of pObject
--  set the name of the templatefield to lFieldName
--  set the focus of the templatefield to true
--  set the cREVTable["acell"] of the templatefield to true
--  --  set the location of the templategraphic to (tavlength,tavheight)
--  --  set the height of the templategraphic to tHeight
--  --  set the width of the templategraphic to tLength
--  --  set the threeD of the templategraphic to false
--  --  set the opaque of the templategraphic to false
--end oxtResizeTemplates
--js::20040715::new_code
on oxtResizeTemplates pObject
  local lFieldName, tRect, tLength, tHeight
  put oxtGetCellName(pObject) into lFieldName
  put oxtGetCellRect(pObject) into tRect
  put (item 3 of tRect) - (item 1 of tRect) into tLength
  put (item 4 of tRect) - (item 2 of tRect) into tHeight
  // SN-2015-06-24: [[ ImprovedTableNav ]] Remove use of magic numbers
  set the height of the templatefield to tHeight
  set the width of the templatefield to tLength
  set the top of the templatefield to item 2 of tRect
  set the left of the templatefield to item 1 of tRect
  set the threeD of the templatefield to true
  set the borderWidth of the templatefield to 1
  set the htmltext of the templatefield to the cREVTable["currentcellvalue"] of pObject
  set the name of the templatefield to lFieldName
  
  # OK-2009-01-29 : Set metadata on the cell fields so that we know which object they are attached to.
  # These means that when we get a closeField / exitField message targeted to the cell, we can delete it,
  # and then redirect the message to the actual table field.
  set the cREVTable["owner"] of the templateField to pObject
  
  set the focus of the templatefield to true
  
  set the cREVTable["acell"] of the templatefield to true
  set the cREVTable["acell"] of this card to true -- needed to avoid cycling through controls unnecessarily
end oxtResizeTemplates
--js::20040715::end

on oxtCreateCellField pObject
  local tDelay, tFieldName
  put the cREVTable["celldelay"] of pObject into tDelay
  if not oxtIsColumnLocked(pObject) then
    put oxtGetCellName(pObject) into tFieldName
    oxtCellDelay tDelay
    lock messages
    create field
    --create graphic tName
    select text of field tFieldName
    set the dontWrap of field tFieldName to true
    unlock messages
    reset templatefield
    --reset templategraphic
  end if
end oxtCreateCellField

function oxtIsColumnLocked pObject
  local tColumn, tLockList, tLock
  put the cREVTable["currentxcell"] of pObject into tColumn
  if the cREVTable["columnlock"] of pObject is not empty then
    put the cREVTable["columnlock"] of pObject into tLockList
    put oxtParseRangeList(tLockList) into tLock
    if tColumn is among the items of tLock then
      return true
    else 
      return false
    end if
  else 
    return false
  end if
end oxtIsColumnLocked

function oxtParseRangeList pRawList
  local tRangeList, tRawLineList, tRawRange, tstart, tfinish
  set the itemDelimiter to comma
  put empty into tRangeList
  put pRawList into tRawLineList
  repeat with j = 1 to the number of items in tRawLineList
    put item j of tRawLineList into tRawRange
    set the itemDelimiter to "-"
    if the number of items in tRawRange = 1 then
      put tRawRange & "," after tRangeList
    else
      put item 1 of tRawRange into tstart
      put item 2 of tRawRange into tfinish
      repeat with k = tstart to tfinish
        put k & "," after tRangeList
      end repeat
    end if
    set the itemDelimiter to comma
  end repeat
  if the last char of tRangeList is comma then
    delete the last char of tRangeList
  end if
  
  return tRangeList
end oxtParseRangeList

on oxtUpdateScrollInfo pObject
  lock messages
  set the hscroll of pObject to the cREVTable["currenthscroll"] of pObject
  set the vscroll of pObject to the cREVTable["currentvscroll"] of pObject
  unlock messages
end oxtUpdateScrollInfo

on oxtSetScrollInfo pObject
  lock messages
  set the cREVTable["currenthscroll"] of pObject to the hscroll of pObject
  set the cREVTable["currentvscroll"] of pObject to the vscroll of pObject
  unlock messages
end oxtSetScrollInfo

on oxtCellDelay pTime
  if (pTime is not empty) and (pTime is a number) then
    wait for pTime milliseconds
  end if
end oxtCellDelay

on oxtEmptyTable pObject
  local tObject
  put the long id of pObject into tObject
  if (word 1 of tObject is "field") and (the cREVGeneral["table"] of tObject is true) and (exists(tObject)) then
    set the text of tObject to empty
    set the cREVTable["currentview"] of tObject to empty
    set the cREVtable["returnedview"] of tObject to empty
  end if
end oxtEmptyTable
