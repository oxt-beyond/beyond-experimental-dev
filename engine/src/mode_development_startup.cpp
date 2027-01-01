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

// How the IDE's engine starts on Linux, macOS and Windows (the web's is in em-development-startup.cpp)

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "dispatch.h"
#include "stack.h"
#include "image.h"
#include "exec.h"
#include "uidc.h"
#include "osspec.h"
#include "util.h"

#include "currentstacks.h"
#include "engine-settings.h"
#include "globals.h"
#include "license.h"
#include "scriptresult.h"
#include "startup.h"

////////////////////////////////////////////////////////////////////////////////

extern void X_main_loop(void);
extern void send_relaunch(void);
extern void send_startup_message(bool p_do_relaunch = true);

extern bool OXTFiltersDecompress(OXTDataRef p_source, OXTDataRef& r_result);

extern uint4 OXTstartupstack_length;
extern uint1 OXTstartupstack[];

IO_stat OXTDispatch::startup(void)
{
	IO_stat stat;
	// OXT-Beyond: none until a file gives one (see the check before
	// setparent below)
	OXTStack *sptr;
	sptr = nullptr;

	// set up image cache before the first stack is opened
	OXTCachedImageRep::init();
    OXTAutoStringRef t_startdir;
    OXTS_getcurdir(&t_startdir);
	
    char *t_startdir_cstring, *t_mccmd;
    /* UNCHECKED */ OXTStringConvertToCString(*t_startdir, t_startdir_cstring);
    /* UNCHECKED */ OXTStringConvertToCString(OXTStartupGetEnginePath(), t_mccmd);
    startdir = t_startdir_cstring;
    enginedir = t_mccmd;


	char *eptr;
	eptr = strrchr(enginedir, PATH_SEPARATOR);
	if (eptr != NULL)
		*eptr = '\0';
	else
		*enginedir = '\0';
    
    if (!OXTStartupHasUI() && OXTStartupCountStacks() > 0 && OXTlicenseparameters . license_class == kOXTLicenseClassCommunity)
    {
        if (OXTdispatcher -> loadfile(OXTStartupGetStack(0), sptr) != IO_NORMAL)
        {
            OXTScriptResultSetValue(OXTSTR("failed to read stackfile"));
            return IO_ERROR;
        }
        
        OXTStartupRemoveStack();
    }
    else if (!OXTStartupHasUI())
    {
        OXTScriptResultSetValue(OXTSTR("cannot run in command line mode"));
        return IO_ERROR;
    }
    else
    {
        OXTAutoDataRef t_decompressed;
        {
            OXTAutoDataRef t_compressed;
            /* UNCHECKED */ OXTDataCreateWithBytes((const char_t*)OXTstartupstack,
                                                  OXTstartupstack_length,
                                                  &t_compressed);
            /* UNCHECKED */ OXTFiltersDecompress(*t_compressed, &t_decompressed);
        }
        
        IO_handle stream = OXTS_fakeopen(OXTDataGetBytePtr(*t_decompressed),
                                        OXTDataGetLength(*t_decompressed));
        if ((stat = OXTdispatcher -> readfile(NULL, NULL, stream, sptr)) != IO_NORMAL)
        {
            if (OXTStartupCountStacks() == 0 ||
                OXTdispatcher -> loadfile(OXTStartupGetStack(0), sptr) != IO_NORMAL)
            {
                OXTScriptResultSet("failed to read stackfile");
                return IO_ERROR;
            }
            
            OXTStartupRemoveStack();
        }

        OXTS_close(stream);

        /* FRAGILE */ memset((void *)OXTDataGetBytePtr(*t_decompressed), 0,
                             OXTDataGetLength(*t_decompressed));

        // Temporary fix to make sure environment stack doesn't get lost behind everything.
        OXTscreen -> bringprogramtofront();

        OXTLicenseSetEnvironmentActive(true);
        sptr -> setfilename(OXTStartupGetEnginePath());
        OXTDefaultStackSetForGood(stacks);

        {
            OXTDefaultStackGet() -> setextendedstate(true, ECS_DURING_STARTUP);
            OXTDefaultStackGet() -> message(OXTM_start_up, nil, False, True);
            OXTDefaultStackGet() -> setextendedstate(false, ECS_DURING_STARTUP);
        }
        
        if (!OXTEngineIsQuitting())
        {
            OXTExecContext ctxt(nil, nil, nil);
            OXTValueRef t_valueref;
            t_valueref = nil;
            OXTValueRef t_valueref2;
            t_valueref2 = nil;
            OXTScriptResultCopy(t_valueref);
            
            if (OXTValueIsEmpty(t_valueref))
            {
                sptr -> open();
                OXTImage::init();
                
                X_main_loop();
                OXTScriptResultCopy(t_valueref2);
                if (OXTValueIsEmpty(t_valueref2))
                {
                    OXTValueRelease(t_valueref);
                    OXTValueRelease(t_valueref2);
                    return IO_NORMAL;
                }
                else
                    OXTValueAssign(t_valueref, t_valueref2);
                    
            }

            // TODO: Script Wiping
            // if (sptr -> getscript() != NULL)
            //	memset(sptr -> getscript(), 0, strlen(sptr -> getscript()));

            destroystack(sptr, True);
            OXTTopStackSet(nil);
            OXTEngineCancelQuit();
            OXTLicenseSetEnvironmentActive(false);
            
            send_relaunch();
            OXTNewAutoNameRef t_name;
            if(!ctxt . ConvertToName(t_valueref, &t_name))
            {
                ctxt . Throw();
                return IO_ERROR;
            }

            sptr = findstackname(*t_name);
            if (t_valueref != nil)
                OXTValueRelease(t_valueref);
            if (t_valueref2 != nil)
                OXTValueRelease(t_valueref2);

            if (sptr == NULL && (stat = loadfile(OXTNameGetString(*t_name), sptr)) != IO_NORMAL)
                return stat;
        }
    }
    
	if (!OXTEngineIsQuitting())
	{
		// OXT-Beyond: a file that is neither a stack nor a script-only stack,
		// such as a script without its script "name" first line, leaves no
		// stack to start: with no stack open yet, loadfile takes it for a lone
		// script (MetaCard's way), puts it in a stack of its own and gives
		// back none. The engine crashed on that below (signal 11 with -ui);
		// it now ends with this error, as it does for a file it cannot read.
		if (sptr == nullptr)
		{
			OXTScriptResultSetValue(OXTSTR("file is not a stack (a script-only stack's first line is script \"name\")"));
			return IO_ERROR;
		}

		// OK-2007-11-13 : Bug 5525, after opening the IDE engine, the allowInterrupts should always default to false,
		// regardless of what the environment stack may have set it to.
		OXTEngineChangeAllowInterrupts(true);
		sptr -> setparent(this);
		OXTDefaultStackSetForGood(stacks);
		send_startup_message(false);
		if (!OXTEngineIsQuitting())
			sptr -> open();
	}

	return IO_NORMAL;
}
