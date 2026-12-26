script "CoreStringsNormalizeText"
/*
Copyright (C) 2026 OXT-Beyond contributors.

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

private function _Codepoints pText
   local tPoint, tPoints
   repeat for each codepoint tPoint in pText
      put codepointToNum(tPoint) & space after tPoints
   end repeat
   return word 1 to -1 of tPoints
end _Codepoints

private function _Text pCodepoints
   local tPoint, tText
   repeat for each word tPoint in pCodepoints
      put numToCodepoint(tPoint) after tText
   end repeat
   return tText
end _Text

-- What each form gives for a text, as numbers of codepoints: a line for each
-- text, with what it is, the text, and its NFC, NFD, NFKC and NFKD.
-- NFKD gives what NFC does, and NFKC leaves a text alone that has only the
-- platform's own characters. Neither is what Unicode says, but they have been so
-- since LiveCode 7, and a script that keeps what it gets may count on them.
private function _Forms
   return "letter with an accent,233,233,101 769,233,233" & return & \
         "letter and an accent,101 769,233,101 769,233,233" & return & \
         "letter with an accent and a Greek one,233 960,233 960,101 769 960,233 960,233 960" & return & \
         "two accents in the wrong order,97 769 803,7841 769,97 803 769,7841 769,7841 769" & return & \
         "a half,189,189,189,189,189" & return & \
         "a half and a Greek letter,189 960,189 960,189 960,49 8260 50 960,189 960" & return & \
         "no-break space and a Greek letter,160 960,160 960,160 960,32 960,160 960" & return & \
         "fi as one character,64257,64257,64257,102 105,64257" & return & \
         "Kelvin sign,8490,75,75,75,75" & return & \
         "Korean,54620,54620,4370 4449 4523,54620,54620" & return & \
         "emoji,128512,128512,128512,128512,128512"
end _Forms

on TestNormalForms
   local tLine, tForm, tNumber
   set the lineDelimiter to return
   repeat for each line tLine in _Forms()
      put 2 into tNumber
      repeat for each item tForm in "NFC,NFD,NFKC,NFKD"
         add 1 to tNumber
         TestAssertIs tForm && "of" && item 1 of tLine, _Codepoints(normalizeText(_Text(item 2 of tLine), tForm)), item tNumber of tLine
      end repeat
   end repeat
end TestNormalForms

on TestNormalFormOfNothing
   local tForm
   repeat for each item tForm in "NFC,NFD,NFKC,NFKD"
      TestAssertIs tForm && "of empty", normalizeText(empty, tForm), empty
   end repeat
end TestNormalFormOfNothing
