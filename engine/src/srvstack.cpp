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
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"


#include "dispatch.h"
#include "stack.h"
#include "stack-window.h"
#include "card.h"
#include "group.h"
#include "image.h"
#include "field.h"
#include "stacklst.h"
#include "cardlst.h"
#include "sellst.h"
#include "handler.h"
#include "oxterror.h"
#include "param.h"
#include "util.h"
#include "player.h"
#include "visual.h"

#include "globals.h"
#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

void OXTResPlatformInitPixelScaling(void)
{
}

// IM-2014-01-31: [[ HiDPI ]] Pixel scaling not supported on server
bool OXTResPlatformSupportsPixelScaling(void)
{
	return false;
}

// IM-2014-01-31: [[ HiDPI ]] Pixel scaling not supported on server
bool OXTResPlatformCanChangePixelScaling(void)
{
	return false;
}

// IM-2014-01-31: [[ HiDPI ]] Pixel scaling not supported on server
bool OXTResPlatformCanSetPixelScale(void)
{
	return false;
}

// IM-2014-01-31: [[ HiDPI ]] Pixel scaling not supported on server
OXTGFloat OXTResPlatformGetDefaultPixelScale(void)
{
	return 1.0;
}

// IM-2014-03-14: [[ HiDPI ]] Pixel scaling not supported on server
OXTGFloat OXTResPlatformGetUIDeviceScale(void)
{
	return 1.0;
}

// IM-2014-01-31: [[ HiDPI ]] Pixel scaling not supported on server
void OXTResPlatformHandleScaleChange(void)
{
}

////////////////////////////////////////////////////////////////////////////////

OXTStackWindow *OXTStackWindow::Create(OXTStack& p_stack)
{
	return new (nothrow) OXTStackWindow(p_stack);
}

void OXTStack::setgeom(void)
{
	state &= ~CS_NEED_RESIZE;
}

void OXTStack::effectrect(const OXTRectangle& p_rect, Boolean& r_abort)
{
	// There are no visual effects in server mode
	OXTEffectsForget();
}

////////////////////////////////////////////////////////////////////////////////
