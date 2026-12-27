script "ThemeCheck"
/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- The part of tools/ci/theme_check.py that runs in the engine: cards with every
-- kind of control in every state that a script can put it in, and pictures of
-- them as they are on the screen, as a snapshot of the card has them, and as they
-- are printed. clipboard-exchange-check.livecodescript does the steps of the
-- check, and uses this as a library. It uses nothing that came after LiveCode
-- 9.6.3, so that a released engine can make the same.
--
-- What it writes is what tools/ci/drawing_diff.py reads: log.txt, metrics.txt
-- and a PNG or a PDF file for each case.

constant kWidth = 600
constant kHeight = 440
constant kColumn = 116

local sFolder, sPrefix, sPictures, sPrinted
-- Where the pointer goes on the card that is shown ("name x,y area what" lines), what
-- the keyboard goes to ("name, control, area"), and the scrollbars and tabs that are
-- asked what is where
local sSpots, sFocus, sAsked
-- The clicks on these that have come, and what each did
local sClicks, sHeard

-- "pLibrary" is what macOS prints a PDF with, which is not beside the engine there
on themeCheckStart pFolder, pLibrary
   put pFolder into sFolder
   if pLibrary is not empty then set the revLibraryMapping["revpdfprinter"] to pLibrary
   put 0 into sPictures
   put 0 into sPrinted
   put empty into sPrefix
   close stack "Exchange"
   create stack "Controls"
   set the rect of stack "Controls" to 60,60,60 + kWidth,60 + kHeight
   set the title of stack "Controls" to "Controls"
   go stack "Controls"
   set the defaultStack to "Controls"
   set the tooltipDelay to 1
   -- (what is pressed does it once, however long that takes, and no two clicks are one)
   set the repeatDelay to 60000
   set the doubleClickInterval to 0
   -- (the place where words go in is there in every picture, or in none)
   set the blinkRate to 65535
   themeCheckLog "INFO platform=" & the platform & " version=" & the version & " screen=" & the pixelScale
end themeCheckStart

on themeCheckLog pText
   put pText & return after URL ("binfile:" & sFolder & "/log.txt")
end themeCheckLog

on themeCheckEnd
   themeCheckLog "DONE" && sPictures && sPrinted
end themeCheckEnd

-- The look that follows, and what its cases' names begin with
on themeCheckLook pLook, pPrefix
   set the lookAndFeel to pLook
   put pPrefix & "-" into sPrefix
end themeCheckLook

on measure pCase, pName, pValue
   replace return with "|" in pValue
   put "M" && sPrefix & pCase && pName && pValue & return after URL ("binfile:" & sFolder & "/metrics.txt")
end measure

-- A control with these properties, as "name:value;name:value"
on make pType, pName, pLeft, pTop, pWidth, pHeight, pSettings
   local tControl, tSetting, tValue
   do "create" && pType && quote & pName & quote
   put it into tControl
   set the itemDelimiter to ";"
   repeat for each item tSetting in pSettings
      if tSetting is empty then next repeat
      set the itemDelimiter to ":"
      put item 2 to -1 of tSetting into tValue
      replace "|" with return in tValue
      do "set the" && item 1 of tSetting && "of tControl to tValue"
      set the itemDelimiter to ";"
   end repeat
   set the itemDelimiter to comma
   set the rect of tControl to pLeft,pTop,pLeft + pWidth,pTop + pHeight
end make

-- The pointer goes there: a place in a control, as parts of a hundred of its width
-- and height. "menu" is for one that opens something, whose picture is of all there is
on spot pName, pControl, pAcross, pDown, pMenu
   local tRect
   do "put the rect of" && pControl && "into tRect"
   put pName && item 1 of tRect + round((item 3 of tRect - item 1 of tRect) * pAcross / 100) & comma & \
         item 2 of tRect + round((item 4 of tRect - item 2 of tRect) * pDown / 100) && \
         around(tRect) && pMenu & return after sSpots
end spot

on keyboard pName, pControl
   local tRect
   do "put the rect of" && pControl && "into tRect"
   put pName & tab & pControl & tab & around(tRect) & return after sFocus
end keyboard

-- What is drawn of a control can be outside its rect
function around pRect
   return item 1 of pRect - 6 & comma & item 2 of pRect - 6 & comma & item 3 of pRect + 6 & comma & item 4 of pRect + 6
end around

on asks pName, pControl, pWay
   put pName & tab & pControl & tab & pWay & return after sAsked
end asks

function themeCheckCases
   return "buttons,sizes,menus,tabs,across,along,fixed,scales,progress,fields,groups,more"
end themeCheckCases

on themeCheckCard pCase
   lock screen
   select empty
   focus on nothing
   repeat while the number of controls of this card > 0
      delete control 1 of this card
   end repeat
   put empty into sSpots
   put empty into sFocus
   put empty into sAsked
   set the proportionalThumbs to pCase is not "fixed"
   -- (not "dispatch", which has this library for the defaultStack)
   do "card" & pCase
   unlock screen
   wait 100 milliseconds with messages
end themeCheckCard

-- How large its controls would like to be
on themeCheckMeasure pCase
   local tNumber, tLabel, tSize
   repeat with tNumber = 1 to the number of controls of this card
      put the short name of control tNumber of this card into tLabel
      replace space with "_" in tLabel
      put the rect of control tNumber of this card into tSize
      -- (the others have no such size)
      if word 1 of the name of control tNumber of this card is among the items of "button,field,group" then
         put space & the formattedWidth of control tNumber of this card & comma & \
               the formattedHeight of control tNumber of this card after tSize
      end if
      measure pCase, tLabel, tSize
   end repeat
end themeCheckMeasure

-- The first one that can have the keyboard gets it. (With 0.2.10 on Windows it gets it by
-- itself, once a picture of the screen has been taken: that took the keyboard from the
-- window for a moment)
on themeCheckFocusOnFirst
   local tNumber
   repeat with tNumber = 1 to the number of controls of this card
      if the traversalOn of control tNumber of this card and not the disabled of control tNumber of this card then
         themeCheckFocusOn the long id of control tNumber of this card
         exit themeCheckFocusOnFirst
      end if
   end repeat
end themeCheckFocusOnFirst

function themeCheckSpots
   return sSpots
end themeCheckSpots

function themeCheckFocus
   return sFocus
end themeCheckFocus

-- Every style of a button, and what a script can say of it
on cardButtons
   local tStyle, tTop, tColumn, tSettings
   put 10 into tTop
   repeat for each item tStyle in "standard,rectangle,roundRect,shadow,opaque,transparent,checkbox,radioButton"
      put 0 into tColumn
      repeat for each item tSettings in ",hilite:true,disabled:true,hilite:true;disabled:true,default:true"
         make "button", tStyle && tColumn, 8 + tColumn * kColumn, tTop, kColumn - 10, 28, \
               "style:" & tStyle & ";label:" & char 1 to 9 of tStyle & ";" & tSettings
         add 1 to tColumn
      end repeat
      spot tStyle, "button" && quote & tStyle && 0 & quote, 20, 50
      keyboard tStyle, "button" && quote & tStyle && 0 & quote
      add 36 to tTop
   end repeat
   spot "hilited", "button " & quote & "checkbox 1" & quote, 10, 50
   spot "chosen", "button " & quote & "radioButton 1" & quote, 10, 50
   spot "off", "button " & quote & "standard 2" & quote, 50, 50
   spot "default", "button " & quote & "standard 4" & quote, 50, 50
   make "button", "bold", 8, tTop, 106, 28, "label:bold;textStyle:bold"
   make "button", "coloured", 8 + kColumn, tTop, 106, 28, "label:coloured;backgroundColor:200,220,255;foregroundColor:180,0,0"
   make "button", "no border", 8 + 2 * kColumn, tTop, 106, 28, "label:no border;showBorder:false"
   make "button", "three d", 8 + 3 * kColumn, tTop, 106, 28, "label:flat;threeD:false"
   make "button", "arrows", 8 + 4 * kColumn, tTop, 106, 28, "label:focus;focusBorder:false"
   add 36 to tTop
   make "button", "box coloured", 8, tTop, 106, 28, "style:checkbox;label:coloured;hilite:true;backgroundColor:200,220,255;foregroundColor:180,0,0"
   make "button", "right", 8 + kColumn, tTop, 106, 28, "style:checkbox;label:right;textAlign:right"
   make "button", "middle", 8 + 2 * kColumn, tTop, 106, 28, "style:radioButton;label:center;textAlign:center"
   make "button", "armed", 8 + 3 * kColumn, tTop, 106, 28, "label:armed;armed:true"
   make "button", "two lines", 8 + 4 * kColumn, tTop, 106, 40, "label:two|lines"
end cardButtons

-- The same, larger and smaller
on cardSizes
   local tStyle, tLeft, tTop, tHeight, tWidth
   put 6 into tLeft
   repeat for each item tStyle in "standard,rectangle,shadow,checkbox,radioButton"
      put 6 into tTop
      repeat for each item tHeight in "10,14,18,21,25,33,48,70"
         make "button", tStyle && tHeight, tLeft, tTop, 70, tHeight, "style:" & tStyle & ";label:Ag"
         make "button", tStyle && tHeight && "narrow", tLeft + 74, tTop, 14 + tHeight / 4, tHeight, "style:" & tStyle & ";label:;hilite:true"
         add tHeight + 8 to tTop
      end repeat
      add 118 to tLeft
   end repeat
   put 6 into tTop
   repeat for each item tWidth in "8,12,16,20"
      make "button", "tiny" && tWidth, 6 + tTop, 330, tWidth, tWidth, "label:"
      make "button", "tiny box" && tWidth, 6 + tTop, 360, tWidth, tWidth, "style:checkbox;label:;hilite:true"
      make "button", "tiny choice" && tWidth, 6 + tTop, 390, tWidth, tWidth, "style:radioButton;label:;hilite:true"
      add tWidth + 10 to tTop
   end repeat
end cardSizes

-- Buttons that open a menu
on cardMenus
   local tMode, tTop, tColumn, tSettings, tText
   put "One|Two|Three|-|!cFour|(Five|More|" & tab & "Six|" & tab & "Seven|Eight/8" into tText
   put 8 into tTop
   repeat for each item tMode in "option,comboBox,popup,pulldown,cascade"
      put 0 into tColumn
      repeat for each item tSettings in "height:22,disabled:true,height:18,height:32,hilite:true"
         make "button", tMode && tColumn, 8 + tColumn * kColumn, tTop, kColumn - 10, 24, \
               "style:menu;menuMode:" & tMode & ";text:" & tText & ";label:Two;" & tSettings
         if tSettings begins with "height" then
            set the height of button (tMode && tColumn) to char 8 to -1 of tSettings
            set the top of button (tMode && tColumn) to tTop
         end if
         add 1 to tColumn
      end repeat
      keyboard tMode, "button" && quote & tMode && 0 & quote
      add 38 to tTop
   end repeat
   -- (what the item under the pointer looks like, and the ones around it)
   spot "option", "button " & quote & "option 0" & quote, 50, 50, "menu"
   spot "combo-text", "button " & quote & "comboBox 0" & quote, 30, 50
   spot "combo-arrow", "button " & quote & "comboBox 0" & quote, 93, 50, "menu"
   spot "popup", "button " & quote & "popup 0" & quote, 50, 50, "menu"
   spot "pulldown", "button " & quote & "pulldown 0" & quote, 50, 50, "menu"
   spot "option-off", "button " & quote & "option 1" & quote, 50, 50
   spot "combo-off", "button " & quote & "comboBox 1" & quote, 93, 50
   make "button", "option coloured", 8, tTop, 106, 24, \
         "style:menu;menuMode:option;text:One|Two;label:Two;backgroundColor:200,220,255;foregroundColor:180,0,0"
   make "button", "option empty", 8 + kColumn, tTop, 106, 24, "style:menu;menuMode:option;text:;label:"
   make "button", "option narrow", 8 + 2 * kColumn, tTop, 24, 24, "style:menu;menuMode:option;text:One|Two;label:Two"
   make "button", "combo narrow", 42 + 2 * kColumn, tTop, 30, 24, "style:menu;menuMode:comboBox;text:One|Two;label:Two"
   make "button", "combo coloured", 8 + 3 * kColumn, tTop, 106, 24, \
         "style:menu;menuMode:comboBox;text:One|Two;label:Two;backgroundColor:200,220,255;foregroundColor:180,0,0"
   make "button", "combo tall", 8 + 4 * kColumn, tTop, 106, 40, "style:menu;menuMode:comboBox;text:One|Two;label:Two"
end cardMenus

on cardTabs
   local tNumber, tTabs
   repeat with tNumber = 1 to 3
      make "button", "tabs" && tNumber, 8 + (tNumber - 1) * 196, 8, 188, 90, \
            "style:menu;menuMode:tabbed;text:One|Two|Three;menuHistory:" & tNumber
   end repeat
   make "button", "tabs one", 8, 108, 188, 90, "style:menu;menuMode:tabbed;text:Only"
   make "button", "tabs off", 204, 108, 188, 90, "style:menu;menuMode:tabbed;text:One|Two|Three;menuHistory:2;disabled:true"
   make "button", "tabs some off", 400, 108, 188, 90, "style:menu;menuMode:tabbed;text:One|(Two|Three;menuHistory:1"
   repeat with tNumber = 1 to 12
      put "|Tab" && tNumber after tTabs
   end repeat
   make "button", "tabs many", 8, 208, 188, 90, "style:menu;menuMode:tabbed;text:" & char 2 to -1 of tTabs & ";menuHistory:3"
   make "button", "tabs none", 204, 208, 188, 90, "style:menu;menuMode:tabbed;text:"
   make "button", "tabs large", 400, 208, 188, 90, "style:menu;menuMode:tabbed;text:One|Two;menuHistory:2;textSize:22"
   make "button", "tabs low", 8, 308, 188, 22, "style:menu;menuMode:tabbed;text:One|Two;menuHistory:1"
   make "button", "tabs coloured", 204, 308, 188, 90, \
         "style:menu;menuMode:tabbed;text:One|Two;menuHistory:1;backgroundColor:200,220,255;foregroundColor:180,0,0"
   make "button", "tabs transparent", 400, 308, 188, 90, "style:menu;menuMode:tabbed;text:One|Two;menuHistory:1;opaque:false"
   spot "chosen", "button " & quote & "tabs 1" & quote, 10, 12
   spot "other", "button " & quote & "tabs 1" & quote, 32, 12
   spot "pane", "button " & quote & "tabs 1" & quote, 50, 70
   spot "last", "button " & quote & "tabs 3" & quote, 10, 12
   spot "off", "button " & quote & "tabs some off" & quote, 32, 12
   keyboard "tabs", "button " & quote & "tabs 1" & quote
   asks "tabs", "button " & quote & "tabs 1" & quote, "tab"
   asks "tabs-many", "button " & quote & "tabs many" & quote, "tab"
   asks "tabs-large", "button " & quote & "tabs large" & quote, "tab"
end cardTabs

-- Scrollbars that lie, and what each of their parts does
on cardAcross
   bars "across", "scrollbar"
end cardAcross

-- And that stand
on cardAlong
   bars "along", "scrollbar"
end cardAlong

on bars pWay, pStyle
   local tNumber, tSettings, tHeight, tPart
   put 0 into tNumber
   repeat for each item tSettings in "thumbPos:0,thumbPos:30000,thumbPos:65535,thumbPos:30000;thumbSize:200,thumbPos:20000;thumbSize:40000,thumbPos:0;thumbSize:65535,thumbPos:30000;disabled:true,startValue:100;endValue:0;thumbSize:20;thumbPos:80,startValue:50;endValue:100;thumbSize:10;thumbPos:75"
      bar pWay, "bar" && tNumber, tNumber, 200, 16, "style:" & pStyle & ";" & tSettings
      add 1 to tNumber
   end repeat
   repeat for each item tHeight in "8,12,20,28"
      bar pWay, "thick" && tHeight, tNumber, 200, tHeight, "style:" & pStyle & ";thumbPos:30000"
      add 1 to tNumber
   end repeat
   -- (the short ones are two arrows)
   put 0 into tNumber
   repeat for each item tHeight in "16,20,26,33,40,49,56"
      bar pWay, "short" && tHeight, tNumber, -tHeight, 16, "style:" & pStyle & ";thumbPos:30000"
      add 1 to tNumber
   end repeat
   bar pWay, "short off", tNumber, -26, 16, "style:" & pStyle & ";thumbPos:30000;disabled:true"
   repeat for each item tPart in "4,24,50,76,96"
      if pWay is "across" then
         spot "at-" & tPart, "scrollbar " & quote & "bar 1" & quote, tPart, 50
      else
         spot "at-" & tPart, "scrollbar " & quote & "bar 1" & quote, 50, tPart
      end if
   end repeat
   if pWay is "across" then
      spot "less", "scrollbar " & quote & "short 26" & quote, 25, 50
      spot "more", "scrollbar " & quote & "short 26" & quote, 75, 50
   else
      spot "less", "scrollbar " & quote & "short 26" & quote, 50, 25
      spot "more", "scrollbar " & quote & "short 26" & quote, 50, 75
   end if
   keyboard "bar", "scrollbar " & quote & "bar 1" & quote
   repeat for each item tPart in "bar 0,bar 1,bar 2,bar 4,bar 5,bar 7,bar 8,thick 28,short 26,short 33"
      asks replaceText(tPart, space, "-"), "scrollbar" && quote & tPart & quote, pWay
   end repeat
end bars

-- One of them, so long and so thick. (One that is short is in the second column.)
on bar pWay, pName, pNumber, pLong, pThick, pSettings
   local tAt, tFrom
   put 8 + pNumber * 32 into tAt
   put 8 into tFrom
   if pLong < 0 then
      put 240 into tFrom
      put -pLong into pLong
   end if
   if pWay is "across" then
      make "scrollbar", pName, tFrom, tAt, pLong, pThick, pSettings
   else
      make "scrollbar", pName, tAt, tFrom, pThick, pLong, pSettings
   end if
end bar

-- Scrollbars whose thumbs are all of the same size (the proportionalThumbs is false)
on cardFixed
   local tNumber, tSettings, tWay, tPart
   put 0 into tNumber
   repeat for each item tSettings in "thumbPos:0,thumbPos:30000,thumbPos:65535,thumbSize:40000;thumbPos:20000,startValue:100;endValue:0;thumbSize:20;thumbPos:80,thumbPos:30000;disabled:true"
      bar "across", "across" && tNumber, tNumber, 200, 16, "style:scrollbar;" & tSettings
      bar "along", "along" && tNumber, tNumber + 7, 200, 16, "style:scrollbar;" & tSettings
      add 1 to tNumber
   end repeat
   repeat for each item tPart in "24,50,76"
      spot "across-" & tPart, "scrollbar " & quote & "across 1" & quote, tPart, 50
      spot "along-" & tPart, "scrollbar " & quote & "along 1" & quote, 50, tPart
   end repeat
   repeat for each item tWay in "across,along"
      repeat for each item tPart in "0,1,2,4"
         asks tWay & "-" & tPart, "scrollbar" && quote & tWay && tPart & quote, tWay
      end repeat
   end repeat
end cardFixed

on cardScales
   local tNumber, tSettings, tPart
   put 0 into tNumber
   repeat for each item tSettings in "thumbPos:0,thumbPos:30000,thumbPos:65535,thumbPos:30000;disabled:true,startValue:100;endValue:0;thumbPos:80,startValue:50;endValue:100;thumbPos:75,showValue:true;endValue:10;thumbPos:4"
      bar "across", "across" && tNumber, tNumber, 200, 24, "style:scale;" & tSettings
      bar "along", "along" && tNumber, tNumber + 7, 200, 24, "style:scale;" & tSettings
      add 1 to tNumber
   end repeat
   make "scrollbar", "across thin", 8, 240, 200, 10, "style:scale;thumbPos:30000"
   make "scrollbar", "across thick", 8, 262, 200, 44, "style:scale;thumbPos:30000"
   make "scrollbar", "across thinner", 8, 310, 200, 5, "style:scale;thumbPos:30000"
   make "scrollbar", "across short", 8, 320, 30, 20, "style:scale;thumbPos:30000"
   make "scrollbar", "along thin", 240, 230, 10, 200, "style:scale;thumbPos:30000"
   make "scrollbar", "along thick", 262, 230, 44, 200, "style:scale;thumbPos:30000"
   make "scrollbar", "along thinner", 314, 230, 5, 200, "style:scale;thumbPos:30000"
   repeat for each item tPart in "20,50,80"
      spot "across-" & tPart, "scrollbar " & quote & "across 1" & quote, tPart, 50
      spot "along-" & tPart, "scrollbar " & quote & "along 1" & quote, 50, tPart
   end repeat
   keyboard "across", "scrollbar " & quote & "across 1" & quote
   keyboard "along", "scrollbar " & quote & "along 1" & quote
   asks "across", "scrollbar " & quote & "across 1" & quote, "across"
   asks "along", "scrollbar " & quote & "along 1" & quote, "along"
end cardScales

on cardProgress
   local tNumber, tSettings
   put 0 into tNumber
   repeat for each item tSettings in "thumbPos:0,thumbPos:1000,thumbPos:30000,thumbPos:65535,thumbPos:30000;disabled:true,startValue:0;endValue:3;thumbPos:1,startValue:-50;endValue:50;thumbPos:25"
      bar "across", "across" && tNumber, tNumber, 200, 16, "style:progress;" & tSettings
      bar "along", "along" && tNumber, tNumber + 7, 200, 16, "style:progress;" & tSettings
      add 1 to tNumber
   end repeat
   make "scrollbar", "across thin", 8, 240, 200, 6, "style:progress;thumbPos:30000"
   make "scrollbar", "across thick", 8, 256, 200, 40, "style:progress;thumbPos:30000"
   make "scrollbar", "along thin", 240, 230, 6, 200, "style:progress;thumbPos:30000"
   make "scrollbar", "along thick", 262, 230, 40, 200, "style:progress;thumbPos:30000"
end cardProgress

on cardFields
   local tNumber, tSettings, tLines
   repeat with tNumber = 1 to 12
      put "|Line" && tNumber after tLines
   end repeat
   delete char 1 of tLines
   put 0 into tNumber
   repeat for each item tSettings in ",disabled:true,threeD:false,borderWidth:1,borderWidth:5,opaque:false,showBorder:false,lockText:true;traversalOn:false,backgroundColor:200;220;255,showFocusBorder:false,shadow:true,threeD:false;borderWidth:0"
      -- (a colour has commas)
      if tSettings begins with "backgroundColor" then
         put "backgroundColor:#C8DCFF" into tSettings
      end if
      make "field", "text" && tNumber, 8 + (tNumber mod 5) * kColumn, 8 + (tNumber div 5) * 44, 106, 34, tSettings & ";text:Some words"
      add 1 to tNumber
   end repeat
   make "field", "list", 8, 150, 106, 100, "listBehavior:true;lockText:true;vScrollbar:true;text:" & tLines & ";hilitedLine:2"
   make "field", "list off", 8 + kColumn, 150, 106, 100, "listBehavior:true;lockText:true;vScrollbar:true;disabled:true;text:" & tLines
   make "field", "both", 8 + 2 * kColumn, 150, 106, 100, "dontWrap:true;hScrollbar:true;vScrollbar:true;text:" & tLines & " and more words than there is place for"
   make "field", "long", 8 + 3 * kColumn, 150, 106, 100, "vScrollbar:true;text:one line"
   make "field", "wide bar", 8 + 4 * kColumn, 150, 106, 100, "vScrollbar:true;scrollbarWidth:26;text:" & tLines
   make "field", "low", 8, 262, 106, 12, "text:low"
   make "field", "narrow", 8 + kColumn, 262, 12, 60, "text:n"
   make "field", "table", 8 + 2 * kColumn, 262, 222, 80, "hGrid:true;vGrid:true;tabStops:60;text:" & tLines
   spot "text", "field " & quote & "text 0" & quote, 50, 50
   spot "list", "field " & quote & "list" & quote, 40, 50
   spot "bar", "field " & quote & "list" & quote, 92, 50
   spot "bar-end", "field " & quote & "list" & quote, 92, 94
   spot "bar-across", "field " & quote & "both" & quote, 40, 94
   keyboard "text", "field " & quote & "text 0" & quote
   keyboard "no-frame", "field " & quote & "text 2" & quote
   keyboard "list", "field " & quote & "list" & quote
end cardFields

on cardGroups
   make "group", "plain", 8, 8, 180, 90, "showBorder:true;label:Plain;showName:true"
   make "group", "flat", 200, 8, 180, 90, "showBorder:true;threeD:false;label:Flat;showName:true"
   make "group", "no name", 392, 8, 180, 90, "showBorder:true"
   make "group", "off", 8, 110, 180, 90, "showBorder:true;label:Off;showName:true;disabled:true"
   make "group", "filled", 200, 110, 180, 90, "showBorder:true;label:Filled;showName:true;opaque:true"
   make "group", "wide", 392, 110, 180, 90, "showBorder:true;borderWidth:6"
   make "group", "bars", 8, 212, 180, 90, "showBorder:true;hScrollbar:true;vScrollbar:true"
   make "group", "coloured", 200, 212, 180, 90, "showBorder:true;opaque:true;label:Coloured;showName:true;backgroundColor:#C8DCFF"
   make "button", "box", 220, 240, 100, 26, "style:checkbox;label:box;hilite:true"
   make "button", "inner", 410, 230, 100, 26, "label:inner"
   group button "inner"
   set the name of the last group to "within"
   set the showBorder of group "within" to true
   set the margins of group "within" to 12
   group group "within"
   set the name of the last group to "outer"
   set the showBorder of group "outer" to true
   set the label of group "outer" to "Outer"
   set the showName of group "outer" to true
   set the margins of group "outer" to 20
   spot "bar", "group " & quote & "bars" & quote, 95, 50
end cardGroups

-- Things that are not controls of a theme, but that it says the colours of
on cardMore
   make "graphic", "framed", 8, 8, 100, 40, "style:rectangle;traversalOn:true;showBorder:true;opaque:true"
   make "graphic", "round", 120, 8, 100, 40, "style:roundRect;showBorder:true"
   make "image", "picture", 232, 8, 60, 40, "showBorder:true"
   make "image", "picture flat", 304, 8, 60, 40, "showBorder:true;threeD:false;borderWidth:3"
   make "field", "tip", 8, 60, 100, 26, "text:tip;tooltip:This is a tooltip"
   make "button", "label", 120, 60, 100, 26, "label:label;tooltip:One line|and another"
   make "player", "player", 8, 100, 200, 60, "showController:true;showBorder:true"
   keyboard "framed", "graphic " & quote & "framed" & quote
   spot "tip", "field " & quote & "tip" & quote, 50, 50, "tip"
   spot "label", "button " & quote & "label" & quote, 50, 50, "tip"
end cardMore

-- What scripts read of the colours and the fonts that the system gives
on themeCheckColours
   local tKind, tProperty, tControl, tValue, tAll
   themeCheckCard "Buttons"
   make "field", "field", 8, 380, 100, 26, empty
   make "scrollbar", "scrollbar", 120, 380, 100, 16, empty
   make "group", "group", 240, 380, 100, 26, empty
   make "graphic", "graphic", 360, 380, 100, 26, empty
   repeat for each line tKind in "button " & quote & "standard 0" & quote & return & "button " & quote & "checkbox 0" & quote & return & \
         "field " & quote & "field" & quote & return & "scrollbar " & quote & "scrollbar" & quote & return & \
         "group " & quote & "group" & quote & return & "graphic " & quote & "graphic" & quote & return & "this card" & return & "this stack"
      do "put the long id of" && tKind && "into tControl"
      put empty into tAll
      repeat for each item tProperty in "backgroundColor,foregroundColor,hiliteColor,topColor,bottomColor,borderColor,shadowColor,focusColor,textFont,textSize,textStyle"
         do "put the effective" && tProperty && "of tControl into tValue"
         put tProperty & "=" & tValue & "; " after tAll
      end repeat
      replace space with "_" in tKind
      replace quote with empty in tKind
      measure "colours", tKind, tAll
   end repeat
   measure "colours", "hiliteColor", the hiliteColor
   measure "colours", "accentColor", the accentColor
end themeCheckColours

-- What a click does all the way along those that a card asks about: they note that it
-- has come and what it did, and are as before again. What they are called, which way
-- they lie, and where
function themeCheckListen
   local tLine, tControl, tScript, tClick, tMessage, tBefore, tFound
   put 0 into sClicks
   put empty into sHeard
   put "on mouseDown" & return & "themeCheckHear empty" & return & "end mouseDown" & return into tClick
   set the script of this card to tClick
   set the itemDelimiter to tab
   repeat for each line tLine in sAsked
      do "put the long id of" && item 2 of tLine && "into tControl"
      put tClick into tScript
      if item 3 of tLine is "tab" then
         put the menuHistory of tControl into tBefore
         put "on menuPick pNew" & return & "themeCheckHear pNew" & return & \
               "set the menuHistory of me to" && tBefore & return & "end menuPick" after tScript
      else
         put the thumbPos of tControl into tBefore
         repeat for each word tMessage in "LineInc LineDec PageInc PageDec Drag Beginning End"
            put "on scrollbar" & tMessage && "pValue" & return & \
                  "themeCheckHear" && quote & tMessage & quote && "&& pValue" & return & \
                  "lock messages" & return & "set the thumbPos of me to" && tBefore & return & "unlock messages" & return & \
                  "end scrollbar" & tMessage & return after tScript
         end repeat
      end if
      set the script of tControl to tScript
      put item 1 of tLine & tab & item 3 of tLine & tab & the rect of tControl & return after tFound
   end repeat
   return tFound
end themeCheckListen

on themeCheckHear pWhat
   if pWhat is empty then add 1 to sClicks
   put the clickLoc & tab & pWhat & return after sHeard
end themeCheckHear

-- The clicks and what they did, once so many have come. Or once no more come, if one
-- of them is lost
function themeCheckHeard pClicks
   local tHeard, tEnd
   repeat until sClicks >= pClicks
      if sHeard is not tHeard or tEnd is empty then
         put sHeard into tHeard
         put the milliseconds + 5000 into tEnd
      else if the milliseconds > tEnd then
         exit repeat
      end if
      wait 5 milliseconds with messages
   end repeat
   -- (what the last one does comes after it)
   wait 5 milliseconds with messages
   put sHeard into tHeard
   put 0 into sClicks
   put empty into sHeard
   return tHeard
end themeCheckHeard

on themeCheckNote pCase, pName, pValue
   measure pCase, pName, pValue
end themeCheckNote

-- A picture of the screen where the card has this area, or of all of the window
on themeCheckPicture pName, pArea
   local tLeft, tTop, tRect
   put the left of stack "Controls" into tLeft
   put the top of stack "Controls" into tTop
   if pArea is empty then put "0,0," & kWidth & comma & kHeight into pArea
   put item 1 of pArea + tLeft & comma & item 2 of pArea + tTop & comma & item 3 of pArea + tLeft & comma & item 4 of pArea + tTop into tRect
   wait 40 milliseconds with messages
   export snapshot from rect tRect to file (sFolder & "/" & sPrefix & pName & ".png") as PNG
   themeCheckMade pName, the result
end themeCheckPicture

on themeCheckMade pName, pResult
   if pResult is not empty then
      themeCheckLog "ERROR the picture" && sPrefix & pName & ":" && pResult
   else
      add 1 to sPictures
   end if
end themeCheckMade

-- And one of the card, which is drawn anew for it
on themeCheckSnapshot pName
   get empty
   export snapshot from rect (0,0,kWidth,kHeight) of this card to file (sFolder & "/" & sPrefix & pName & "-card.png") as PNG
   themeCheckMade pName & "-card", the result
end themeCheckSnapshot

-- And as it is printed
on themeCheckPrint pName
   local tFile
   put sFolder & "/" & sPrefix & pName & ".pdf" into tFile
   open printing to pdf tFile
   if the result is not empty then
      themeCheckLog "ERROR no PDF of" && sPrefix & pName & ":" && the result
      exit themeCheckPrint
   end if
   print this card
   close printing
   if there is a file tFile then add 1 to sPrinted
end themeCheckPrint

on themeCheckFocusOn pControl
   if pControl is empty then
      focus on nothing
   else
      do "focus on" && pControl
   end if
   wait 20 milliseconds with messages
end themeCheckFocusOn
