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
#include "sysdefs.h"

#include "object.h"
#include "stack.h"
#include "cdata.h"
#include "objptr.h"
#include "field.h"
#include "object.h"
#include "button.h"
#include "card.h"
#include "exec.h"
#include "vclip.h"

#include "exec-interface.h"

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTVideoClip::kProperties[] =
{
	DEFINE_RW_OBJ_PROPERTY(P_DONT_REFRESH, Bool, OXTVideoClip, DontRefresh)
	DEFINE_RW_OBJ_PROPERTY(P_FRAME_RATE, OptionalInt16, OXTVideoClip, FrameRate)
	DEFINE_RW_OBJ_PROPERTY(P_SCALE, Double, OXTVideoClip, Scale)
	DEFINE_RO_OBJ_PROPERTY(P_SIZE, Int16, OXTVideoClip, Size)
	DEFINE_RW_OBJ_PROPERTY(P_TEXT, String, OXTVideoClip, Text)
};

OXTObjectPropertyTable OXTVideoClip::kPropertyTable =
{
	&OXTObject::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

void OXTVideoClip::GetDontRefresh(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DONT_REFRESH);	
}

void OXTVideoClip::SetDontRefresh(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_DONT_REFRESH);
}

void OXTVideoClip::GetFrameRate(OXTExecContext& ctxt, integer_t*& r_rate)
{
	if (flags & F_FRAME_RATE)
	
		*r_rate = (integer_t)framerate;
	else
		r_rate = nil;
}

void OXTVideoClip::SetFrameRate(OXTExecContext& ctxt, integer_t* p_rate)
{
	if (p_rate == nil)
		flags &= ~F_FRAME_RATE;
	else
	{
		framerate = *p_rate;
		flags |= F_FRAME_RATE;
	}
}

void OXTVideoClip::GetScale(OXTExecContext& ctxt, double& r_scale)
{
	r_scale = scale;
}

void OXTVideoClip::SetScale(OXTExecContext& ctxt, double p_scale)
{
	scale = p_scale;
	flags |= F_SCALE_FACTOR;
}

void OXTVideoClip::GetSize(OXTExecContext& ctxt, integer_t& r_size)
{
	r_size = size;
}

void OXTVideoClip::GetText(OXTExecContext& ctxt, OXTStringRef& r_text)
{
	if (OXTStringCreateWithNativeChars((const char_t *)*frames, size, r_text))
		return;

	ctxt . Throw();
}

void OXTVideoClip::SetText(OXTExecContext& ctxt, OXTStringRef p_text)
{
	OXTAutoStringRefAsNativeChars t_text;
	const char_t *t_chars;
	uindex_t t_size;
	if (!t_text.Lock(p_text, t_chars, t_size))
	{
		ctxt . Throw();
		return;
	}

	OXTAutoPointer<uint1[]> t_frames;
	t_frames = new (nothrow) uint1[t_size];
	if (!t_frames)
	{
		ctxt . Throw();
		return;
	}
	memcpy(*t_frames, t_chars, t_size);

	frames = t_frames . Release();
	size = t_size;
}
