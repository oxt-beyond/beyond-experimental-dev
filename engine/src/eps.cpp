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
#include "oxterror.h"
#include "sellst.h"
#include "stack.h"
#include "card.h"
#include "image.h"
#include "eps.h"

#include "globals.h"
#include "context.h"
#include "nomemory.h"


real8 OXTEPS::xf;
real8 OXTEPS::yf;

OXTEPS::OXTEPS()
{
	flags |= F_RETAIN_POSTSCRIPT;
	size = 0;
	postscript = OXTU_empty();
	prolog = OXTU_empty();
	tx = 0;
	ty = 0;
	ex = 612;
	ey = 792;
	angle = 0;
	xscale = yscale = 0.5;
	xf = (OXTscreen->getwidthmm() * 72.0) / (OXTscreen->getwidth() * 25.4);
	yf = (OXTscreen->getheightmm() * 72.0)  / (OXTscreen->getheight() * 25.4);
	rect.width = OXTRealToInteger<uint2>(ex * xscale / xf);
	rect.height = OXTRealToInteger<uint2>(ey * yscale / yf);
	if (flags & F_SHOW_BORDER)
	{
		rect.width += borderwidth << 1;
		rect.height += borderwidth << 1;
	}
	image = NULL;
	pagecount = 0;
	curpage = 1;
	pageIndex = NULL;
}

OXTEPS::OXTEPS(const OXTEPS &sref) : OXTControl(sref)
{
	// OXT-Beyond: (all of it, and the zero behind it: a copy ended at the
	//   first zero in it, though size still said how long the whole one is)
	size = sref.size;
	postscript = new (nothrow) char[size + 1];
	if (postscript != NULL)
		memcpy(postscript, sref.postscript, size + 1);
	else
	{
		// (The copy shows nothing then)
		size = 0;
		postscript = OXTU_empty();
		OXTNoMemoryTellScript();
	}
	prolog = strclone(sref.prolog);
	xscale = sref.xscale;
	yscale = sref.yscale;
	angle = sref.angle;
	tx = sref.tx;
	ty = sref.ty;
	ex = sref.ex;
	ey = sref.ey;
	curpage = sref.curpage;
	pagecount = sref.pagecount;
	if (pagecount != 0)
	{
		pageIndex = new (nothrow) uint4[pagecount];
		uint2 i = pagecount;
		while (i--)
			pageIndex[i] = sref.pageIndex[i];
	}
	else
		pageIndex = NULL;
	if (sref.image == NULL)
		image = NULL;
	else
	{
		image = new (nothrow) OXTImage(*sref.image);
		image->setparent(this);
	}
}

OXTEPS::~OXTEPS()
{
	delete[] postscript; /* Allocated with new[] */
	delete[] prolog; /* Allocated with new [] */
	delete[] pageIndex; /* Allocated with new[] (and OXTU_realloc) */
	delete image;
}

Chunk_term OXTEPS::gettype() const
{
	return CT_EPS;
}

const char *OXTEPS::gettypestring()
{
	return OXTepsstring;
}

bool OXTEPS::visit_self(OXTObjectVisitor* p_visitor)
{
    return p_visitor -> OnEps(this);
}

Boolean OXTEPS::mdown(uint2 which)
{
	if (state & CS_MFOCUSED)
		return False;
	state |= CS_MFOCUSED;
	switch (which)
	{
	case Button1:
		switch (getstack()->gettool(this))
		{
		case T_BROWSE:
			message_with_valueref_args(OXTM_mouse_down, OXTSTR("1"));
			break;
		case T_POINTER:
			start(True);
			break;
		case T_HELP:
			break;
		default:
			return False;
		}
		break;
	case Button2:
	case Button3:
		message_with_args(OXTM_mouse_down, which);
		break;
	}
	return True;
}

Boolean OXTEPS::mup(uint2 which, bool p_release)
{
	if (!(state & CS_MFOCUSED))
		return False;
	state &= ~CS_MFOCUSED;
	switch (which)
	{
	case Button1:
		switch (getstack()->gettool(this))
		{
		case T_BROWSE:
			if (!p_release && OXTU_point_in_rect(rect, mx, my))
                message_with_valueref_args(OXTM_mouse_up, OXTSTR("1"));
            else
                message_with_valueref_args(OXTM_mouse_release, OXTSTR("1"));
			break;
		case T_POINTER:
			end(true, p_release);
			break;
		case T_HELP:
			help();
			break;
		default:
			return False;
		}
		break;
	case Button2:
	case Button3:
		if (!p_release && OXTU_point_in_rect(rect, mx, my))
			message_with_args(OXTM_mouse_up, which);
        else
            message_with_args(OXTM_mouse_release, which);
		break;
	}
	return True;
}

void OXTEPS::applyrect(const OXTRectangle &nrect)
{
	if (rect.width != nrect.width || rect.height != nrect.height)
	{
		rect = nrect;
		resetscale();
	}
	else
		rect = nrect;
}

OXTControl *OXTEPS::clone(Boolean attach, Object_pos p, bool invisible)
{
	OXTEPS *neweps = new (nothrow) OXTEPS(*this);
	if (attach)
		neweps->attach(p, invisible);
	return neweps;
}

size_t OXTEPS::getsizeofcopy(size_t& x_largest)
{
	size_t t_size = OXTControl::getsizeofcopy(x_largest);
	if (image != NULL)
		t_size += image->getsizeofcopy(x_largest);
	x_largest = OXTMax(x_largest, (size_t)size + 1);
	return t_size + size + (prolog != NULL ? strlen(prolog) : 0) + pagecount * sizeof(uint4);
}

// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
void OXTEPS::draw(OXTDC *dc, const OXTRectangle &dirty, bool p_isolated, bool p_sprite)
{
	OXTRectangle trect = rect;
	if (flags & F_SHOW_BORDER)
		trect = OXTU_reduce_rect(trect, borderwidth);

	if (flags & F_OPAQUE)
	{
		setforeground(dc, DI_BACK, False);
		dc->fillrect(trect);
	}
	if (state & (CS_SIZE | CS_MOVE))
	{
		dc->setlineatts(0, LineDoubleDash, CapButt, JoinBevel);
		dc->setforeground(dc->getblack());
		dc->setbackground(dc->getwhite());
		dc->setfillstyle(FillSolid, nil, 0, 0);
		dc->setdashes(0, dashlist, 2);
		OXTLineSegment segs[2];
		segs[0].x1 = segs[1].x1 = trect.x;
		segs[0].x2 = segs[1].x2 = trect.x + trect.width;
		segs[0].y1 = segs[1].y2 = trect.y;
		segs[0].y2 = segs[1].y1 = trect.y + trect.height;
		dc->drawsegments(segs, 2);
		dc->setlineatts(0, LineSolid, CapButt, JoinBevel);
		dc->setbackground(OXTscreen->zero_pixel);
	}

	if (flags & F_SHOW_BORDER)
		trect = OXTU_reduce_rect(trect, -borderwidth);
	if (flags & F_SHOW_BORDER)
    {
		if (flags & F_3D)
			draw3d(dc, trect, ETCH_SUNKEN, borderwidth);
		else
			drawborder(dc, trect, borderwidth);
    }
	if (getstate(CS_KFOCUSED))
		drawfocus(dc, dirty);
}

// OXT-Beyond: postscript has size bytes and a zero behind them, here and after
//   this. What the file says of itself is held to that. False when it can't be.
bool OXTEPS::setextents()
{
	tx = 0;
	ty = 0;
	ex = 612;
	ey = 792;

	uint4 offset;
	uint1 *bptr = (uint1 *)postscript;
	if (*bptr == 0xC5)
	{
		// The header of DOS says where the PostScript is, and how long
		uint4 t_header[3];
		if (size < sizeof(t_header))
			return false;
		memcpy(t_header, postscript, sizeof(t_header));
		uint4 t_offset = OXTSwapIntLittleToHost(t_header[1]);
		uint4 t_length = OXTSwapIntLittleToHost(t_header[2]);
		if (t_offset > size || t_length > size - t_offset)
			return false;
		memmove(postscript, &postscript[t_offset], t_length);
		size = t_length;
		postscript[size] = '\0';
	}
	if (OXTU_offset("\n%%BeginPreview:", postscript, offset))
	{
		uint4 eoffset;
		if (OXTU_offset("\n%%EndPreview", &postscript[offset], eoffset))
		{
			eoffset += offset + 13;
			memmove(&postscript[offset], &postscript[eoffset], size - eoffset + 1);
			size -= eoffset - offset;
		}
	}
	bool t_has_box;
	t_has_box = OXTU_offset("\n%%BoundingBox:", postscript, offset) == True;
	if (t_has_box && postscript[offset + 15] != '\0' && strnequal(&postscript[offset + 16], "(atend)", 7))
	{
		uint4 newoffset;
		t_has_box = OXTU_offset("\n%%BoundingBox:", &postscript[offset + 23], newoffset) == True;
		offset += newoffset + 23;
	}
	if (t_has_box)
	{
		real8 llx, lly, urx, ury;
		const char *sptr = &postscript[offset + 14];
		
		// MW-2005-04-26: Remove 'const' to get it compiling using GCC 4.0 on MacOS X
		char *newptr;
		llx = strtod(sptr, &newptr);
		if (newptr != sptr)
		{
			sptr = newptr;
			lly = strtod(sptr, &newptr);
			if (newptr != sptr)
			{
				sptr = newptr;
				urx = strtod(sptr, &newptr);
				if (newptr != sptr)
				{
					sptr = newptr;
					ury = strtod(sptr, &newptr);
					if (newptr != sptr)
					{
						tx = OXTRealToInteger<int2>(llx);
						ty = OXTRealToInteger<int2>(lly);
						ex = OXTRealToInteger<uint2>(urx - llx);
						ey = OXTRealToInteger<uint2>(ury - lly);
					}
				}
			}
		}
	}
	offset = 0;
	uint4 newoffset = 0;
	pagecount = 0;
	while (OXTU_offset("\n%%Page:", &postscript[offset], newoffset))
	{
		OXTU_realloc((char **)&pageIndex, pagecount, pagecount + 1, sizeof(uint4));
		offset += newoffset + 1;
		pageIndex[pagecount] = offset;
		pagecount++;
	}
	return true;
}

void OXTEPS::resetscale()
{
	OXTRectangle trect = rect;
	if (flags & F_SHOW_BORDER)
		trect = OXTU_reduce_rect(trect, borderwidth);
	if (flags & F_SCALE_INDEPENDENTLY)
	{
		xscale = trect.width * xf / ex;
		yscale = trect.height * yf / ey;
	}
	else
	{
		if (trect.width * ey < trect.height * ex)
			xscale = trect.width * xf / ex;
		else
			xscale = trect.height * xf / ey;
		yscale = xscale;
	}
}

Boolean OXTEPS::import(OXTStringRef fname, IO_handle stream)
{
	int64_t t_file_size = OXTS_fsize(stream);
	if (t_file_size < 0 || t_file_size >= MAXUINT4)
		return False;
	size = (uint4)t_file_size;
	delete[] postscript;
	postscript = new (nothrow) char[size + 1];
	if (postscript == nullptr)
	{
		size = 0;
		OXTNoMemoryTellScript();
		return False;
	}
	if (IO_read(postscript, size, stream) != IO_NORMAL)
		return False;
	postscript[size] = '\0';
	uindex_t t_sep;
    OXTStringRef t_fname;
    if (OXTStringLastIndexOfChar(fname, PATH_SEPARATOR, UINDEX_MAX, kOXTCompareExact, t_sep))
        OXTMust(OXTStringCopySubstring(fname, OXTRangeMakeMinMax(t_sep + 1, OXTStringGetLength(fname)), t_fname));
    else
        t_fname = OXTValueRetain(fname);
    
    OXTNewAutoNameRef t_name;
    if (!OXTNameCreateAndRelease(t_fname, &t_name))
        return False;
    setname(*t_name);
	if (!setextents())
		return False;
	rect.width = OXTRealToInteger<uint2>(ex * xscale / xf);
	rect.height = OXTRealToInteger<uint2>(ey * yscale / yf);
	if (flags & F_SHOW_BORDER)
	{
		rect.width += borderwidth << 1;
		rect.height += borderwidth << 1;
	}
	return True;
}
