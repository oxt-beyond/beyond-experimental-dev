script "TestMacDesktop"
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

-- (the windows in the binary format ask by the names from before)
alias "rev*" for "oxt*"

-- OXT-Beyond: a Mac for the tests of the IDE's windows. While this script is
-- in the back, the library's commands that give a window what the system
-- does not draw there do so as on macOS, whatever system the test runs on
-- (see _darkdesktop.livecodescript, which stands in for a dark one).

command oxtIDEPlainGroupFrames pWindow
   dispatch "oxtIDEPlainGroupFrames" to stack "revIDELibrary" with pWindow, "MacOS"
end oxtIDEPlainGroupFrames

command oxtIDEPlainFieldFrames pWindow
   dispatch "oxtIDEPlainFieldFrames" to stack "revIDELibrary" with pWindow, "MacOS"
end oxtIDEPlainFieldFrames
