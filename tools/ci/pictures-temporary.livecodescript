script "PicturesTemporary"
-- For a trial only: the theme's controls in snapshots of several sizes and in
-- a stack that is shown at twice its size. Environment: OXT_PICTURES, a folder

local sLog

private command makeButton pName, pStyle, pRect, pMode
   create button pName
   set the style of button pName to pStyle
   if pMode is not empty then set the menuMode of button pName to pMode
   set the rect of button pName to pRect
end makeButton

private command makeScrollbar pName, pStyle, pRect
   create scrollbar pName
   set the style of scrollbar pName to pStyle
   set the rect of scrollbar pName to pRect
   set the showValue of scrollbar pName to false
   set the thumbPosition of scrollbar pName to 30000
end makeScrollbar

private command makeAll
   create invisible stack "Pictures"
   set the defaultStack to "Pictures"
   set the rect of stack "Pictures" to 60,60,460,260
   makeButton "Check", "checkbox", "10,8,90,32"
   set the hilite of button "Check" to true
   makeButton "Off", "checkbox", "100,8,160,32"
   makeButton "Radio", "radioButton", "170,8,240,32"
   set the hilite of button "Radio" to true
   makeButton "Not", "radioButton", "250,8,310,32"
   makeButton "Gray", "checkbox", "320,8,390,32"
   set the hilite of button "Gray" to true
   disable button "Gray"
   makeButton "Option", "menu", "10,40,130,64", "option"
   set the text of button "Option" to "One" & return & "Two"
   makeButton "Combo", "menu", "140,40,260,64", "comboBox"
   set the text of button "Combo" to "One" & return & "Two"
   makeButton "Push", "standard", "270,40,350,64"
   makeScrollbar "Bar", "scrollbar", "10,72,210,88"
   makeScrollbar "Stand", "scrollbar", "372,40,388,140"
   makeScrollbar "Little", "scrollbar", "220,72,236,96"
   makeScrollbar "Flat", "scrollbar", "244,76,268,92"
   makeScrollbar "Slider", "scale", "10,96,210,120"
   makeScrollbar "Tall", "scale", "340,72,364,170"
   makeScrollbar "Progress", "progress", "220,104,330,118"
   create field "Text"
   set the rect of field "Text" to 10,128,150,192
   set the vScrollbar of field "Text" to true
   set the hScrollbar of field "Text" to true
   put "Some words" & return & "in a field" into field "Text"
   makeButton "Tabs", "menu", "160,126,330,192", "tabbed"
   set the text of button "Tabs" to "One" & return & "Two"
end makeAll

private command keep pPicture, pName
   put pPicture into URL ("binfile:" & $OXT_PICTURES & "/" & pName & ".png")
end keep

private command cardAt pTimes, pName
   local tPicture
   export snapshot from rect "0,0,400,200" of card 1 of stack "Pictures" at size round(400 * pTimes), round(200 * pTimes) to tPicture as PNG
   keep tPicture, pName
end cardAt

private command screenAt pTimes, pName
   local tPicture, tRect
   set the scaleFactor of stack "Pictures" to pTimes
   set the topLeft of stack "Pictures" to 60,60
   show stack "Pictures"
   wait 1500 milliseconds with messages
   put 60, 60, 60 + round(400 * pTimes), 60 + round(200 * pTimes) into tRect
   put pName && tRect && the lookAndFeel && the screenRect && the screenPixelScale & return after sLog
   export snapshot from rect tRect to tPicture as PNG
   keep tPicture, pName
   -- each pixel of the screen
   export snapshot from rect tRect at size round(400 * pTimes * the screenPixelScale), \
         round(200 * pTimes * the screenPixelScale) to tPicture as PNG
   keep tPicture, pName & "all"
end screenAt

on startup
   send "takeAll" to me in 1 second
end startup

on takeAll
   try
      makeAll
      wait 500 milliseconds with messages
      local tPicture
      export snapshot from card 1 of stack "Pictures" to tPicture as PNG
      keep tPicture, "card"
      cardAt 1, "card100"
      cardAt 1.2, "card120"
      cardAt 0.5, "card50"
      cardAt 1.25, "card125"
      cardAt 1.5, "card150"
      cardAt 2, "card200"
      cardAt 4, "card400"
      screenAt 1, "screen100"
      cardAt 3, "card300"
      screenAt 1.2, "screen120"
      screenAt 2, "screen200"
   catch tError
      put "ERROR" && tError & return after sLog
   end try
   put sLog & "DONE" into URL ("file:" & $OXT_PICTURES & "/log.txt")
   quit
end takeAll
