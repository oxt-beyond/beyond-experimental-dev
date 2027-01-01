script "CoreGraphicsEPSFiles"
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

-- EPS files. One may begin with a header of DOS, which says where in the file its PostScript
-- is and how long that is, have a preview, or say its size at its end. An EPS object is not
-- drawn any more, but it is read, kept and copied

local sFile

on TestTeardown
   if there is a stack "EPSFiles" then
      delete stack "EPSFiles"
   end if
   if sFile is not empty and there is a file sFile then
      delete file sFile
   end if
   put empty into sFile
end TestTeardown

private function AnEPS
   return "%!PS-Adobe-3.0 EPSF-3.0" & lf & "%%BoundingBox: 0 0 100 50" & lf & "%%EndComments" & lf & "%%Page: 1 1" & lf & \
         "newpath 0 0 moveto 100 50 lineto stroke" & lf & "%%EOF" & lf
end AnEPS

-- "imported" and how many EPS objects there are then, or "refused"
private function Outcome pData
   if there is a stack "EPSFiles" then
      delete stack "EPSFiles"
   end if
   create invisible stack "EPSFiles"
   set the defaultStack to "EPSFiles"
   if sFile is empty then
      put the tempName & ".eps" into sFile
   end if
   put pData into url ("binfile:" & sFile)
   try
      import eps from file sFile
   catch tError
      return "refused" && the number of controls
   end try
   clone control 1
   return "imported" && the number of controls
end Outcome

private function WithHeader pOffset, pLength, pData
   return binaryEncode("H8iiiiiiia*", "c5d0d3c6", pOffset, pLength, 0, 0, 0, 0, 0, pData)
end WithHeader

on TestEPSIsImported
   TestSkipIfNot "write"
   TestAssertIs "an EPS", Outcome(AnEPS()), "imported 2"
   TestAssertIs "with a header of DOS", Outcome(WithHeader(32, the number of bytes of AnEPS(), AnEPS())), "imported 2"
   TestAssertIs "with a preview", Outcome(line 1 to 3 of AnEPS() & lf & "%%BeginPreview: 8 1 1 1" & lf & "% 00" & lf & "%%EndPreview" & lf & \
         line 4 to -1 of AnEPS()), "imported 2"
   TestAssertIs "whose size is at its end", Outcome(line 1 of AnEPS() & lf & "%%BoundingBox: (atend)" & lf & \
         "%%EndComments" & lf & "%%Trailer" & lf & "%%BoundingBox: 0 0 100 50" & lf & "%%EOF"), "imported 2"
   TestAssertIs "an empty one", Outcome(empty), "imported 2"
end TestEPSIsImported
