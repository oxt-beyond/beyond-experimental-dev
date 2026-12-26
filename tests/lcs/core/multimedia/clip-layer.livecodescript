script "CoreMultimedia_ClipLayer"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
An audio or video clip belongs to a stack and is on no card, so it has no
layer. Setting one (or the partNumber, which is the same property) ended
the engine, in LiveCode 9.6.3 too. It is an error now, as for a control
that cannot get the layer.
*/

private function ImportedClip pKind
   local tFile
   put the temporary folder & "/oxt-clip-layer-test.wav" into tFile
   -- (a sound of one sample; a video clip takes any file)
   put binaryEncode("a4Ia4a4IssIIssa4Is", "RIFF", 38, "WAVE", "fmt ", \
         16, 1, 1, 8000, 16000, 2, 16, "data", 2, 0) into url ("binfile:" & tFile)
   do "import" && pKind && "from file tFile"
   delete file tFile
   do "put the long id of last" && pKind && "into tFile"
   return tFile
end ImportedClip

on _SetToOne pProperty
   do "set the" && pProperty && "to 1"
end _SetToOne

on TestSetLayerOfAClip
   local tKind, tClip, tProperty, tControl
   create stack "Clips"
   set the defaultStack to "Clips"
   create button "Control"
   put the long id of button "Control" into tControl
   repeat for each item tKind in "audioClip,videoClip"
      put ImportedClip(tKind) into tClip
      -- (what it gives is how many controls the card has)
      TestAssertIs tKind & ": its layer can be asked", the layer of tClip, 1
      repeat for each item tProperty in "layer,partNumber"
         TestAssertThrow tKind & ": set the" && tProperty, "_SetToOne", the long id of me, \
               "EE_OBJECT_BADRELAYER", tProperty && "of" && tClip
      end repeat
      TestAssertIs tKind & ": its layer afterwards", the layer of tClip, 1
      TestAssert tKind & ": is still there", there is a tClip
   end repeat
   TestAssertIs "the control is where it was", the layer of tControl, 1
   delete stack "Clips"
end TestSetLayerOfAClip
