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
   Seth Morrow (2026), Tom Perry (2026) and docmeth02 (2026); its Git
   history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"
#include "exec.h"
#include "globals.h"
#include "image.h"
#include "currentstacks.h"
#include "scriptcontexts.h"
#include "scriptresult.h"
#include "stack.h"
#include "stack-host.h"
#include "util.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

// A stack or an object that a script names, in all the stacks that are in memory. The image of a
// URL is one too: it stays here for as long as something shows it.

OXTImage *OXTDispatch::imagecache;

OXTStack *OXTDispatch::findstackname(OXTNameRef p_name)
{
	if (p_name == nil || OXTNameIsEmpty(p_name))
		return NULL;

	OXTStack *tstk = stacks;
	if (tstk != NULL)
	{
		do
		{
			OXTStack *foundstk;
			if ((foundstk = (OXTStack *)tstk->findsubstackname(p_name)) != NULL)
				return foundstk;
			tstk = (OXTStack *)tstk->next();
		}
		while (tstk != stacks);
	}

	tstk = stacks;
	if (tstk != NULL)
	{
		do
		{
			OXTStack *foundstk;
			if ((foundstk = (OXTStack *)tstk->findstackfile(p_name)) != NULL)
				return foundstk;
			tstk = (OXTStack *)tstk->next();
		}
		while (tstk != stacks);
	}

	if (!OXTStackGetHost() -> LoadStack(OXTNameGetString(p_name), tstk))
	{
		OXTAutoStringRef t_name;
		if (!OXTStringMutableCopy(OXTNameGetString(p_name), &t_name))
			return NULL;
		OXTOrTellScript(OXTStringLowercase(*t_name, kOXTLocaleBasic));
		
		// Remove all special characters from the input string
		// TODO: what about other 'special' chars added by unicode?
        //  => the unicode chars shouldn't be changed
		OXTStringRef t_replace = OXTSTR("\r\n\t *?<>/\\()[]{}|'`\"");
        uindex_t t_offset;
		for (uindex_t i = 0; i < OXTStringGetLength(*t_name); i++)
		{
			if (OXTStringFirstIndexOfChar(t_replace, OXTStringGetCharAtIndex(*t_name, i), 0, kOXTStringOptionCompareExact, t_offset))
				OXTOrTellScript(OXTStringReplace(*t_name, OXTRangeMake(i, 1), OXTSTR("_")));
		}
		
		OXTAutoStringRef t_name_mc;
		if (!OXTStringFormat(&t_name_mc, "%@.mc", *t_name))
			return NULL;
		if (!OXTStackGetHost() -> LoadStack(*t_name_mc, tstk))
		{
			OXTAutoStringRef t_name_rev;
			if (!OXTStringFormat(&t_name_rev, "%@.rev", *t_name))
				return NULL;
			if (!OXTStackGetHost() -> LoadStack(*t_name_rev, tstk))
				return NULL;
		}
	}

	return tstk;
}

OXTStack *OXTDispatch::findstackid(uint4 fid)
{
	if (fid == 0)
		return NULL;
	OXTStack *tstk = stacks;
	do
	{
		OXTStack *foundstk;
		if ((foundstk = (OXTStack *)tstk->findsubstackid(fid)) != NULL)
			return foundstk;
		tstk = (OXTStack *)tstk->next();
	}
	while (tstk != stacks);
	return NULL;
}

OXTObject *OXTDispatch::getobjname(Chunk_term type, OXTNameRef p_name)
{
	if (stacks != NULL)
	{
		OXTStack *tstk = stacks;
		do
		{
			OXTObject *optr;
			if ((optr = tstk->getsubstackobjname(type, p_name)) != NULL)
				return optr;
			tstk = (OXTStack *)tstk->next();
		}
		while (tstk != stacks);
	}

	if (type == CT_IMAGE)
	{
		OXTNewAutoNameRef t_image_name;
        uindex_t t_colon;
        t_colon = 0;
        if (OXTStringFirstIndexOfChar(OXTNameGetString(p_name), ':', 0, kOXTCompareExact, t_colon))
			t_image_name = OXTValueRetain(p_name);
		
		OXTImage *iptr = imagecache;
		if (iptr != NULL)
		{
			do
			{
check:
				if (*t_image_name != nil && iptr -> hasname(*t_image_name))
					return iptr;
				if (!iptr->getopened())
				{
					iptr->remove(imagecache);
					delete iptr;
					iptr = imagecache;
					if (iptr == NULL)
						break;
					goto check;
				}
				iptr = (OXTImage *)iptr->next();
			}
			while (iptr != imagecache);
		}

        uindex_t t_second_colon;
        if (OXTStringFirstIndexOfChar(OXTNameGetString(p_name), ':', t_colon, kOXTCompareExact, t_second_colon))
		{
            OXTExecContext default_ctxt(OXTDefaultStackGet(), nil, nil);
            OXTExecContext *ctxt = OXTScriptCaller::Get();
            if (ctxt == nil)
                ctxt = &default_ctxt;
            default_ctxt . SetTheResultToEmpty();

            OXTAutoValueRef t_output;
            OXTU_geturl(*ctxt, OXTNameGetString(p_name), &t_output);
            // SN-2014-05-09 [[ Bug 12409 ]] Fields in LC 7 fail to display binfile url imagesource
            // isempty is not what we want to use, since it returns false for a cleared result
			if (OXTScriptResultIsClear() || OXTScriptResultIsEmpty())
            {
                OXTAutoDataRef t_data;

                if (OXTValueGetTypeCode(*t_output) == kOXTValueTypeCodeData)
                {
                    t_data = (OXTDataRef)*t_output;
                }
                else
                {
                    OXTAutoStringRef t_output_str;
                    if (!ctxt -> ConvertToString(*t_output, &t_output_str))
                    {
                        OXTOrTellIfNoMemory(false);
                        return NULL;
                    }
                    
                    bool t_is_copied;
                    if (OXTStringIsNative(*t_output_str))
                    {
                        const char_t *t_bytes = OXTStringGetNativeCharPtr(*t_output_str);
                        t_is_copied = OXTDataCreateWithBytes((byte_t*)t_bytes, OXTStringGetLength(*t_output_str), &t_data);
                    }
                    else
                    {
                        const unichar_t *t_bytes = OXTStringGetCharPtr(*t_output_str);
                        t_is_copied = OXTDataCreateWithBytes((byte_t*)t_bytes, OXTStringGetLength(*t_output_str) * 2, &t_data);
                    }
                    if (!t_is_copied)
                    {
                        OXTNoMemoryTellScript();
                        return NULL;
                    }
                }
                
				iptr = new (nothrow) OXTImage;
				OXTMust(iptr != nullptr);
                iptr->appendto(imagecache);
                iptr->SetText(*ctxt, *t_data);
				iptr->setname(*t_image_name);
				return iptr;
			}
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////
