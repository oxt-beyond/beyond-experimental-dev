script "_environment"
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

-- Says what it was given in the environment, for TestInherited and
-- TestNamesThatAreNone in environment.livecodescript
on startup
   local tNames
   put the globals into tNames
   write textEncode($OXT_TEST_INHERITED, "UTF-8") & return & \
         "[" & $OXT_TEST_INHERITED_EMPTY & "]," && \
         ("$OXT_TEST_INHERITED_EMPTY" is among the items of tNames) & return & \
         $OXT_TEST_INHERITED_EQUALS & return & \
         "[" & $OXT_TEST_INHERITED_NOT & "]," && \
         ("$OXT_TEST_INHERITED_NOT" is among the items of tNames) & return & \
         ("$OXT_TEST_NAME" is among the items of tNames) & comma & ("$OXT-TEST-NAME" is among the items of tNames) & comma & \
         ("$1OXT" is among the items of tNames) & return to stdout
   quit 0
end startup
