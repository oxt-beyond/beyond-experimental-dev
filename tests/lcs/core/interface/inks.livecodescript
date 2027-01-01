script "CoreInterfaceInks"

/*
What the inks make of two colours, one on the other. Of the ones with a name that begins with blend
each has its formula (those of Porter and Duff, and of SVG). The others are of old systems. They are
still taken, and two of them draw as the new ones; the rest draw as if there was no ink.
*/

constant kBelow = "48,80,200"
constant kAbove = "90,160,144"

on TestSetup
   create invisible stack "Inks"
   set the rect of stack "Inks" to 0,0,100,100
   set the backgroundColor of stack "Inks" to kBelow
   set the defaultStack to "Inks"
   create graphic "one"
   set the style of graphic "one" to "rectangle"
   set the rect of graphic "one" to 20,20,60,60
   set the filled of graphic "one" to true
   set the lineSize of graphic "one" to 0
   set the backgroundColor of graphic "one" to kAbove
end TestSetup

on TestTeardown
   delete stack "Inks"
end TestTeardown

private function ColorWithInk pInk
   local tData
   set the defaultStack to "Inks"
   set the ink of graphic "one" to pInk
   import snapshot from rect 30,30,31,31 of this card
   put the imageData of the last image into tData
   delete the last image
   return byteToNum(byte 2 of tData) & comma & byteToNum(byte 3 of tData) & comma & byteToNum(byte 4 of tData)
end ColorWithInk

on TestInksThatKeepOneOfTheColors
   local tInk
   repeat for each item tInk in "blendSrc,blendSrcOver,blendSrcIn,blendSrcAtop"
      TestAssertIs tInk, ColorWithInk(tInk), kAbove
   end repeat
   repeat for each item tInk in "blendDstOver,blendDstIn,blendDstAtop"
      TestAssertIs tInk, ColorWithInk(tInk), kBelow
   end repeat
   -- both cover the place whole, so nothing is left where one takes the other away
   repeat for each item tInk in "blendClear,blendSrcOut,blendDstOut,blendXor"
      TestAssertIs tInk, ColorWithInk(tInk), "0,0,0"
   end repeat
end TestInksThatKeepOneOfTheColors

on TestInksThatMixTheColors
   local tLine
   set the lineDelimiter to slash
   set the itemDelimiter to space
   repeat for each line tLine in "blendPlus 138,240,255/blendMultiply 17,50,113/blendScreen 121,190,231/" & \
         "blendOverlay 34,100,207/blendDarken 48,80,144/blendLighten 90,160,200/blendDodge 74,215,255/" & \
         "blendBurn 0,0,158/blendHardLight 34,125,207/blendSoftLight 37,96,203/blendDifference 42,80,56/" & \
         "blendExclusion 104,140,118"
      TestAssertIs item 1 of tLine, ColorWithInk(item 1 of tLine), item 2 of tLine
   end repeat
end TestInksThatMixTheColors

on TestInksOfOldSystems
   local tInk
   TestAssertIs "clear", ColorWithInk("clear"), "0,0,0"
   TestAssertIs "srcXor", ColorWithInk("srcXor"), "0,0,0"
   repeat for each item tInk in "srcAnd,srcAndReverse,srcCopy,notSrcAnd,noop,srcOr,notSrcAndReverse,notSrcXor,reverse,srcOrReverse,notSrcCopy,notSrcOr," & \
         "notSrcOrReverse,set,srcBic,notSrcBic,blend,addpin,addOver,subPin,transparent,addMax,subOver,adMin"
      TestAssertIs tInk, ColorWithInk(tInk), kAbove
      TestAssertIs tInk && "is kept", the ink of graphic "one", tInk
   end repeat
end TestInksOfOldSystems
