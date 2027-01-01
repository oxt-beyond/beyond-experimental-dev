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
#include "oxtio.h"


#include "util.h"
#include "date.h"
#include "sellst.h"
#include "stack.h"
#include "vclip.h"
#include "player.h"
#include "oxterror.h"
#include "osspec.h"

#include "globals.h"
#include "currentstacks.h"
#include "exec.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

OXTVideoClip::OXTVideoClip()
{
	scale = 1.0;
	framerate = 0;
	size = 0;
}

OXTVideoClip::OXTVideoClip(const OXTVideoClip &mref) : OXTObject(mref)
{
	framerate = mref.framerate;
	scale = mref.scale;
	size = mref.size;
	if (mref.frames . Get() != NULL)
	{
		frames = new (nothrow) uint1[size];
		if (frames)
			memcpy(*frames, mref.frames . Get(), size);
		else
		{
			// (The copy has no video then)
			size = 0;
			OXTNoMemoryTellScript();
		}
	}
}

size_t OXTVideoClip::getsizeofcopy(size_t& x_largest)
{
	x_largest = OXTMax(x_largest, (size_t)size);
	return OXTObject::getsizeofcopy(x_largest) + size;
}

OXTVideoClip::~OXTVideoClip()
{
}

Chunk_term OXTVideoClip::gettype() const
{
	return CT_VIDEO_CLIP;
}

const char *OXTVideoClip::gettypestring()
{
	return OXTvideostring;
}

bool OXTVideoClip::visit_self(OXTObjectVisitor* p_visitor)
{
    return p_visitor -> OnVideoClip(this);
}

Boolean OXTVideoClip::del(bool p_check_flag)
{
    if (!isdeletable(p_check_flag))
        return False;
    
    // OXT-Beyond: a handler of the message about it may delete it, or its stack
    OXTObjectKeeper t_keeper(this);
    OXTObjectDeletion t_deletion(this);
    
    getstack()->removevclip(this);
    if (isdeleted())
        return False;
    
    // OXT-Beyond: nothing may lead to it any more (OXTAudioClip::del)
    removereferences();
    
    // OXTObject now does things on del(), so we must make sure we finish by
    // calling its implementation.
    return OXTObject::del(p_check_flag);
}

void OXTVideoClip::paste(void)
{
	OXTDefaultStackGet() -> appendvclip(this);
}

// A clip belongs to a stack, not to a card

void OXTStack::appendvclip(OXTVideoClip *vptr)
{
	vptr->appendto(vclips);
	vptr->setid(newid());
	vptr->setparent(this);
    
    // AL-2014-11-27: [[ NewIdeMEssages ]] Send newVideoclip message
    vptr->message(OXTM_new_videoclip);
}

void OXTStack::removevclip(OXTVideoClip *vptr)
{
    // AL-2014-11-27: [[ NewIdeMEssages ]] Send deleteVideoclip message
    if (OXTObjectDeletion::sends(vptr, OXTM_delete_videoclip))
        vptr->message(OXTM_delete_videoclip);
    // OXT-Beyond: (a handler of it may have deleted the clip)
    if (!vptr->isdeleted())
        vptr->remove(vclips);
}

OXTVideoClip *OXTVideoClip::clone()
{
	return new OXTVideoClip(*this);
}

bool OXTVideoClip::getfile(OXTStringRef& r_file)
{
	if (frames)
	{
        OXTAutoStringRef t_tmpfile;
        if (!OXTS_tmpnam(&t_tmpfile))
            return false;
		
		IO_handle tstream;
		if ((tstream = OXTS_open(*t_tmpfile, kOXTOpenFileModeWrite, False, False, 0)) == NULL)
			return false;
		IO_stat stat = IO_write(*frames, sizeof(int1), size, tstream);
		OXTS_close(tstream);
		if (stat != IO_NORMAL)
		{
			OXTS_unlink(*t_tmpfile);
			return false;
		}
		r_file = OXTValueRetain(*t_tmpfile);
		return true;
	}
	return false;
}

Boolean OXTVideoClip::import(OXTStringRef fname, IO_handle fstream)
{
    uindex_t t_last_slash;
    OXTAutoStringRef t_path;
    if (!OXTStringLastIndexOfChar(fname, PATH_SEPARATOR, UINDEX_MAX, kOXTCompareExact, t_last_slash))
        t_path = fname;
    else if (!OXTStringCopySubstring(fname, OXTRangeMakeMinMax(t_last_slash + 1, OXTStringGetLength(fname)), &t_path))
        return False;
    
	OXTNewAutoNameRef t_path_name;
    if (!OXTNameCreate(*t_path, &t_path_name))
        return False;
	setname(*t_path_name);
	size = (uint4)OXTS_fsize(fstream);
	frames = new (nothrow) uint1[size];
	if (!frames)
	{
		size = 0;
		return OXTErrorThrowOutOfMemory();
	}
	if (OXTS_readfixed(*frames, size, fstream) != IO_NORMAL)
		return False;
	return True;
}
