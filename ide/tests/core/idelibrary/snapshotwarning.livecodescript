script "TestSnapshotWarning"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- What File > Import As Control > Snapshot tells the user, by what the engine says about
-- the picture. (Any other result is not about it: "import snapshot" leaves it as it was)
on TestSnapshotWarning
   TestAssert "a whole picture needs no word", revIDESnapshotWarning(empty) is empty
   TestAssert "nor does the result of something else", revIDESnapshotWarning("Cancel") is empty
   TestAssert "the user has not allowed it", \
         revIDESnapshotWarning("screen not allowed") contains "is not allowed to see the whole screen"
   TestAssert "where to allow it on macOS", \
         (revIDESnapshotWarning("screen not allowed") contains "System Settings") is (the platform is "MacOS")
   TestAssert "the desktop has none", \
         revIDESnapshotWarning("screen not available") contains "does not give OXT-Beyond a picture of the whole screen"
end TestSnapshotWarning
