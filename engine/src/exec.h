/* Copyright (C) 2003-2015 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026), Tom Perry (2026), Mark Wieder (2026),
   Emily-Elizabeth Howard (2026) and Stam Kapetanakis (2026); its Git
   history and CHANGELOG.md say what changed. */

#ifndef __MC_EXEC__
#define __MC_EXEC__

// All that the functions of the script language declare. A file that needs only a
// part of it includes only that: the context and the values are at the bottom, the
// tables of properties and one header for each library are on top of them.

#include "exec-value.h"
#include "exec-types.h"
#include "exec-context.h"
#include "exec-property.h"
#include "exec-nativecontrol-property.h"
#include "exec-store-property.h"
#include "exec-keywords.h"
#include "exec-logic.h"
#include "exec-array.h"
#include "exec-math.h"
#include "exec-filters.h"
#include "exec-strings.h"
#include "exec-interface-functions.h"
#include "exec-interface-types.h"
#include "exec-dialog.h"
#include "exec-pasteboard.h"
#include "exec-engine.h"
#include "exec-files.h"
#include "exec-multimedia.h"
#include "exec-text.h"
#include "exec-network.h"
#include "exec-datetime.h"
#include "exec-scripting.h"
#include "exec-security.h"
#include "exec-graphics.h"
#include "exec-legacy.h"
#include "exec-ide.h"
#include "exec-printing.h"
#include "exec-server.h"
#include "exec-debugging.h"
#include "exec-mobile.h"
#include "exec-extension.h"
#include "exec-traits.h"

#endif
