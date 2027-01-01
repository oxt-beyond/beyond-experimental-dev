script "CoreInterfacePicturesWithProfiles"

/*
Pictures that say what their colours are: with a profile inside, or with the colours and the gamma
of the screen that they were made on. The ones here come from a screen whose red and green are
exchanged, so a red picture is green on any other. (The engine has the library LittleCMS turn
the colours, where that is installed, and it needs a screen)
*/

-- where red, green, blue and white are in the picture of all colours (x and y), and what they are in
-- the one where profiles are at home (X, Y and Z, by the white of paper)
constant kPlaces = "0.64,0.33 0.30,0.60 0.15,0.06 0.3127,0.3290"
constant kColors = "0.4361,0.2225,0.0139 0.3851,0.7169,0.0971 0.1431,0.0606,0.7141 0.9642,1,0.8249"

on TestSetup
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   if shell("ldconfig -p | grep liblcms2") is empty then
      throw "SKIP test needs LittleCMS"
   end if
   create invisible stack "Profiles"
   set the defaultStack to "Profiles"
   create image "one"
   set the rect of image "one" to 0,0,8,8
end TestSetup

on TestTeardown
   if there is a stack "Profiles" then
      delete stack "Profiles"
   end if
end TestTeardown

-- a picture of 8 by 8 dots in this colour
private function PictureOf pColor, pFormat
   local tDot, tData, tPicture
   set the defaultStack to "Profiles"
   put numToByte(0) & numToByte(item 1 of pColor) & numToByte(item 2 of pColor) & numToByte(item 3 of pColor) into tDot
   repeat 64 times
      put tDot after tData
   end repeat
   set the text of image "one" to empty
   set the rect of image "one" to 0,0,8,8
   set the imageData of image "one" to tData
   if pFormat is "JPEG" then
      set the JPEGQuality to 100
      export image "one" to tPicture as JPEG
   else
      export image "one" to tPicture as PNG
   end if
   return tPicture
end PictureOf

-- what one looks like on this screen
private function ColorOf pPicture
   local tData
   set the defaultStack to "Profiles"
   set the text of image "one" to pPicture
   put the imageData of image "one" into tData
   return byteToNum(byte 142 of tData) & comma & byteToNum(byte 143 of tData) & comma & byteToNum(byte 144 of tData)
end ColorOf

private command TestLooks pWhat, pPicture, pColor
   local tColor, tNear, i
   put ColorOf(pPicture) into tColor
   put true into tNear
   repeat with i = 1 to 3
      if abs(item i of tColor - item i of pColor) > 3 then
         put false into tNear
      end if
   end repeat
   TestAssert pWhat && "is" && pColor && "and not" && tColor, tNear
end TestLooks

-- a PNG picture with something more that it says about itself
private function PngWith pPicture, pName, pData
   local tCrc, i
   put 4294967295 into tCrc
   repeat for each byte i in pName & pData
      put tCrc bitXor byteToNum(i) into tCrc
      repeat 8 times
         if tCrc mod 2 is 1 then
            put (tCrc div 2) bitXor 3988292384 into tCrc
         else
            put tCrc div 2 into tCrc
         end if
      end repeat
   end repeat
   put binaryEncode("M", the number of bytes of pData) & pName & pData & \
         binaryEncode("M", tCrc bitXor 4294967295) after byte 33 of pPicture
   return pPicture
end PngWith

private function Zeros pCount
   local tData
   repeat pCount times
      put numToByte(0) after tData
   end repeat
   return tData
end Zeros

-- a number with 16 bits after its point
private function Fixed pNumber
   return binaryEncode("M", round(pNumber * 65536))
end Fixed

-- a profile of the kind that says where the colours of a screen are
private function ProfileOf pKind, pRed, pGreen
   local tTags, tTable, tData, tName, tColors, tCurve, i
   put "curv" & binaryEncode("MMmm", 0, 1, 563, 0) into tCurve
   put word pRed of kColors && word pGreen of kColors && word 3 to 4 of kColors into tColors
   if pKind is "GRAY" then
      put "kTRC wtpt" into tTags
   else
      put "rXYZ gXYZ bXYZ wtpt rTRC gTRC bTRC" into tTags
   end if
   repeat with i = 1 to the number of words of tTags
      put word i of tTags into tName
      put tName & binaryEncode("MM", 132 + 12 * the number of words of tTags + the number of bytes of tData, \
            the number of bytes of Tagged(tName, tColors, tCurve)) after tTable
      put Tagged(tName, tColors, tCurve) after tData
   end repeat
   put binaryEncode("M", the number of words of tTags) before tTable
   return binaryEncode("M", 128 + the number of bytes of tTable + the number of bytes of tData) & \
         binaryEncode("MM", 0, 34603008) & "mntr" & pKind & "XYZ " & Zeros(12) & "acsp" & \
         Zeros(28) & Fixed(0.9642) & Fixed(1) & Fixed(0.8249) & Zeros(48) & tTable & tData
end ProfileOf

private function Tagged pName, pColors, pCurve
   local tColor
   if char 2 to 4 of pName is "TRC" then
      return pCurve
   end if
   put word offset(char 1 of pName, "rgbw") of pColors into tColor
   return "XYZ " & binaryEncode("M", 0) & Fixed(item 1 of tColor) & Fixed(item 2 of tColor) & Fixed(item 3 of tColor)
end Tagged

on TestPngWithProfile
   local tRed, tBlue
   put PictureOf("255,0,0", "PNG") into tRed
   put PictureOf("0,0,255", "PNG") into tBlue
   TestLooks "a red picture", tRed, "255,0,0"
   TestLooks "with the profile of a common screen it", PngWith(tRed, "iCCP", "Common" & Zeros(2) & Zipped(ProfileOf("RGB ", 1, 2))), "255,0,0"
   TestLooks "with that of the other screen it", PngWith(tRed, "iCCP", "Other" & Zeros(2) & Zipped(ProfileOf("RGB ", 2, 1))), "0,255,0"
   TestLooks "a blue one with that", PngWith(tBlue, "iCCP", "Other" & Zeros(2) & Zipped(ProfileOf("RGB ", 2, 1))), "0,0,255"
   TestLooks "a profile that is for grays only", PngWith(tRed, "iCCP", "Gray" & Zeros(2) & Zipped(ProfileOf("GRAY", 1, 2))), "255,0,0"
   TestLooks "one that is none", PngWith(tRed, "iCCP", "None" & Zeros(2) & Zipped("no profile")), "255,0,0"
end TestPngWithProfile

-- (what compress makes is in a wrapper of another kind: this one is for the same)
private function Zipped pData
   local tPacked, tLow, tHigh, i
   put compress(pData) into tPacked
   put 1 into tLow
   put 0 into tHigh
   repeat for each byte i in pData
      put (tLow + byteToNum(i)) mod 65521 into tLow
      put (tHigh + tLow) mod 65521 into tHigh
   end repeat
   return numToByte(120) & numToByte(156) & byte 11 to -9 of tPacked & binaryEncode("M", tHigh * 65536 + tLow)
end Zipped

on TestPngWithColorsOfAScreen
   local tRed, tGamma
   put PictureOf("255,0,0", "PNG") into tRed
   put PngWith(tRed, "gAMA", binaryEncode("M", 45455)) into tGamma
   TestLooks "a red picture with a gamma", tGamma, "255,0,0"
   TestLooks "for a common screen", PngWith(tGamma, "cHRM", Places(4, 1, 2, 3)), "255,0,0"
   TestLooks "for the other one", PngWith(tGamma, "cHRM", Places(4, 2, 1, 3)), "0,255,0"
   TestLooks "that says it is for a common one", PngWith(tRed, "sRGB", numToByte(0)), "255,0,0"
end TestPngWithColorsOfAScreen

private function Places
   local tData, i, tPlace
   repeat with i = 1 to 4
      put word param(i) of kPlaces into tPlace
      put binaryEncode("MM", round(item 1 of tPlace * 100000), round(item 2 of tPlace * 100000)) after tData
   end repeat
   return tData
end Places

on TestJpegWithProfile
   local tRed
   put PictureOf("255,0,0", "JPEG") into tRed
   TestLooks "a red picture", tRed, "254,0,0"
   TestLooks "with the profile of a common screen", JpegWith(tRed, ProfileOf("RGB ", 1, 2)), "254,0,0"
   TestLooks "with that of the other screen", JpegWith(tRed, ProfileOf("RGB ", 2, 1)), "0,254,0"
end TestJpegWithProfile

private function JpegWith pPicture, pProfile
   put "ICC_PROFILE" & Zeros(1) & numToByte(1) & numToByte(1) before pProfile
   put numToByte(255) & numToByte(226) & binaryEncode("m", 2 + the number of bytes of pProfile) & pProfile after byte 2 of pPicture
   return pPicture
end JpegWith
