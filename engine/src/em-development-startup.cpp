/* Copyright (C) 2026 OXT-Beyond contributors.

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

// How the web IDE's engine starts (the desktops' are in mode_development_startup.cpp)

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "image.h"
#include "osspec.h"
#include "util.h"

#include "currentstacks.h"
#include "engine-settings.h"
#include "globals.h"
#include "license.h"
#include "scriptresult.h"
#include "startup.h"

////////////////////////////////////////////////////////////////////////////////

extern void send_startup_message(bool p_do_relaunch = true);

// OXT-Beyond: the web IDE's engine (engine.gyp's development-web). Before
// this runs, em-main.cpp has unpacked the page's standalone.zip at "/", and
// the zip holds the IDE's folders in /boot (tools/web-ide), the web
// engine's folder (specialFolderPath("engine")), as an installed Linux IDE
// has them beside its engine. The IDE's home stack is loaded as the home
// stack and sent startup, then opened, as the desktop's environment stack
// has the installed IDE's home stack loaded: there is no environment stack
// (no licensing, no choice of IDE) on the web.
#define kOXTEmscriptenIDEHomeStack "/boot/Toolset/home.livecodescript"

IO_stat OXTDispatch::startup(void)
{
	// set up image cache before the first stack is opened
	OXTCachedImageRep::init();

	startdir = OXTS_getcurdir();
	/* UNCHECKED */ OXTStringConvertToCString(OXTStartupGetEnginePath(), enginedir);
	char *eptr = strrchr(enginedir, PATH_SEPARATOR);
	if (eptr != NULL)
		*eptr = '\0';
	else
		*enginedir = '\0';

	// The licence the desktop's environment stack sets (licenseUnlock in
	// environment/stackbehavior.livecodescript): community, which
	// OXTStackSecurityInit has set, with no limits; of the platforms, only
	// the web can be built for in a browser
	OXTlicenseparameters . license_multiplicity = 1;
	OXTlicenseparameters . deploy_targets = kOXTLicenseDeployToHTML5;

	// The first stack loaded is the home stack
	OXTStack *sptr;
	if (loadfile(OXTSTR(kOXTEmscriptenIDEHomeStack), sptr) != IO_NORMAL)
	{
		OXTScriptResultSet("failed to read the IDE's home stack " kOXTEmscriptenIDEHomeStack);
		return IO_ERROR;
	}

	OXTscreen -> resetcursors();
	OXTImage::init();

	// As the desktop IDE does once its environment stack has run
	OXTEngineChangeAllowInterrupts(true);
	sptr -> setparent(this);
	OXTDefaultStackSetForGood(stacks);
	send_startup_message(false);
	if (!OXTEngineIsQuitting())
		sptr -> open();

	return IO_NORMAL;
}
