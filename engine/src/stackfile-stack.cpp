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

// A stack in a stack file: its own properties, its substacks, and its cards,
// controls and clips. After it is read, the behaviors of its objects are looked
// up, and groups that are on more than one card get the flag for that.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "dispatch.h"
#include "stack.h"
#include "aclip.h"
#include "vclip.h"
#include "card.h"
#include "objptr.h"
#include "oxtcontrol.h"
#include "image.h"
#include "cdata.h"
#include "field.h"
#include "button.h"
#include "group.h"
#include "graphic.h"
#include "player.h"
#include "eps.h"
#include "scrolbar.h"
#include "magnify.h"
#include "cpalette.h"
#include "templateobjects.h"
#include "objectstream.h"
#include "object-host.h"
#include "font.h"
#include "variable.h"
#include "globals.h"
#include "stacksecurity.h"
#include "exec.h"
#include "scriptresult.h"
#include "lockmessages.h"
#include "stackfileformat.h"
#include "stackfile-objects.h"

////////////////////////////////////////////////////////////////////////////////

#define STACK_EXTRA_ORIGININFO (1U << 0)

IO_stat OXTStack::load_substacks(IO_handle stream, uint32_t version)
{
	IO_stat stat;

	while (True)
	{
		uint1 type;
		if ((stat = IO_read_uint1(&type, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		switch (type)
		{
		case OT_STACK:
		case OT_ENCRYPT_STACK:
			{
				OXTAutoPointer<OXTStack> t_new_stack;
				if (!OXTMemoryHasRoom() || !OXTStackSecurityCreateStack(&t_new_stack))
					return checkloadstat(IO_ERROR);
				t_new_stack->setparent(this);
				if ((stat = t_new_stack->load(stream, version, type)) != IO_NORMAL)
					return checkloadstat(stat);
				OXTStack *newstk = t_new_stack . Release();
				newstk->appendto(substacks);
				
				// MW-2011-08-09: [[ Groups ]] Make sure F_GROUP_SHARED is set
				//   appropriately.
				newstk -> checksharedgroups();
			}
			break;
		default:
			OXTS_seek_cur(stream, -1);
			return IO_NORMAL;
		}
	}
	return IO_NORMAL;
}

IO_stat OXTStack::extendedload(OXTObjectInputStream& p_stream, uint32_t p_version, uint4 p_remaining)
{
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	// MW-2013-03-28: Read the legacy origininfo section - this isn't generated in
	//   6.0+ stackfiles.
	if (p_remaining > 0)
	{
		uint4 t_flags, t_length, t_header_length;
		t_stat = checkloadstat(p_stream . ReadTag(t_flags, t_length, t_header_length));

		if (t_stat == IO_NORMAL)
			t_stat = checkloadstat(p_stream . Mark());

		uint32_t t_origin_info;
		if (t_stat == IO_NORMAL && (t_flags & STACK_EXTRA_ORIGININFO))
			t_stat = checkloadstat(p_stream . ReadU32(t_origin_info));

		if (t_stat == IO_NORMAL)
			t_stat = checkloadstat(p_stream . Skip(t_length));

		if (t_stat == IO_NORMAL)
			p_remaining -= t_length + t_header_length;
	}

	if (t_stat == IO_NORMAL)
		t_stat = OXTObject::extendedload(p_stream, p_version, p_remaining);

	return t_stat;
}

IO_stat OXTStack::load(IO_handle stream, uint32_t version)
{
	OXTUnreachableReturn(IO_ERROR);
}

IO_stat OXTStack::load(IO_handle stream, uint32_t version, uint1 type)
{
	IO_stat stat;
	
	// FG-2013-09-20 [[ Bugfix 10846 ]]
	// Community edition cannot read encrypted stacks
	if (type != OT_STACK)
	{
		if (OXTScriptResultIsClear() && type == OT_ENCRYPT_STACK)
			OXTScriptResultSet("Encrypted stacks cannot be opened in Community Edition");
		return IO_ERROR;
	}
	
	uint32_t t_reserved = 0;
	
	if ((stat = OXTObject::load(stream, version)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint4(&t_reserved, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	
	stat = load_stack(stream, version);
	
	return checkloadstat(stat);
}

// A color of the stack's links, and its name. In a file the name of a color without one is empty,
// which in memory says that the color isn't set: it has none (nil) then.
static IO_stat loadlinkcolor(IO_handle stream, uint32_t version, OXTColor& r_color, OXTStringRef& r_name)
{
	IO_stat t_stat = IO_read_mccolor(r_color, stream);
	if (t_stat != IO_NORMAL)
		return t_stat;

	// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	OXTAutoStringRef t_name;
	t_stat = IO_read_stringref_new(&t_name, stream, version >= kOXTStackFileFormatVersion_7_0);
	if (t_stat == IO_NORMAL && !OXTStringIsEmpty(*t_name))
		r_name = t_name . Take();
	return t_stat;
}

IO_stat OXTStack::load_stack(IO_handle stream, uint32_t version)
{
	IO_stat stat;
	
//---- 2.7+:
//  . F_OPAQUE now valid - default true
	if (version < kOXTStackFileFormatVersion_2_7)
	{
		flags |= F_OPAQUE;
	}
//----

	if (IO_is_other_charset())
		state |= CS_TRANSLATED;
	if ((stat = IO_read_uint4(&iconid, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if (version > kOXTStackFileFormatVersion_1_0)
	{
		if (flags & F_TITLE)
		{
			OXTAutoStringRef t_title;
			
			// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
			if (version >= kOXTStackFileFormatVersion_7_0)
				stat = IO_read_stringref_new(&t_title, stream, true);
			else if (version >= kOXTStackFileFormatVersion_5_5)
			{
				// MW-2012-03-04: [[ StackFile5500 ]] If the version is 5.5 or above, then the
				//   stack title will be UTF-8 already.
				stat = IO_read_stringref_legacy_utf8(&t_title, stream);
			}
			else
			{
				// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv < 5500, then legacy string
				stat = IO_read_stringref_legacy(&t_title, stream, false);
			}
			if (stat != IO_NORMAL)
				return checkloadstat(stat);
			title . Reset(*t_title);
		}
		if (flags & F_DECORATIONS)
		{
			if ((stat = IO_read_uint2(&decorations, stream)) != IO_NORMAL)
				return checkloadstat(stat);
			if (!(decorations & WD_WDEF) && decorations & WD_SHAPE)
				if ((stat = IO_read_uint4(&windowshapeid, stream)) != IO_NORMAL)
					return checkloadstat(stat);
		}
	}
	else
		flags &= ~(F_TITLE | F_DECORATIONS);
	if (version < kOXTStackFileFormatVersion_2_3)
		flags &= ~(F_SHOW_BORDER | F_3D | F_OPAQUE | F_FORMAT_FOR_PRINTING);
	if (flags & F_RESIZABLE)
	{
		if ((stat = IO_read_uint2(&minwidth, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if ((stat = IO_read_uint2(&minheight, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if ((stat = IO_read_uint2(&maxwidth, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if ((stat = IO_read_uint2(&maxheight, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if (maxwidth == 1280 && maxheight == 1024)
			maxwidth = maxheight = MAXUINT2;
	}
	
	// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	OXTAutoStringRef t_external_files;
	if ((stat = IO_read_stringref_new(&t_external_files, stream, version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
		return checkloadstat(stat);
	externalfiles . Reset(*t_external_files);
	
	if (version > kOXTStackFileFormatVersion_1_3)
	{
		if ((stat = OXTLogicalFontTableLoad(stream, version)) != IO_NORMAL)
			return checkloadstat(stat);

		// MW-2012-02-17: [[ LogFonts ]] Now we have a fonttable, we can resolve the
		//   stack's font attrs.
		if (getflag(F_FONT))
		{
			// MW-2012-02-19: [[ SplitTextAttrs ]] Clearout the font flag now that we've
			//   used it to determine whether to resolve font attrs or not.
			flags &= ~F_FONT;
			loadfontattrs(s_last_font_index);
		}
	}
	
	// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	if (flags & F_STACK_FILES)
	{
		OXTAutoStringRef sf;
		if ((stat = IO_read_stringref_new(&sf, stream, version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
			return checkloadstat(stat);
		if (!setstackfiles(*sf))
			return checkloadstat(IO_ERROR);
	}
	
	// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	if (flags & F_MENU_BAR)
	{
		OXTNewAutoNameRef t_menubar;
		if ((stat = IO_read_nameref_new(&t_menubar, stream, version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
			return checkloadstat(stat);
		_menubar . Reset(*t_menubar);
	}
	
	if (flags & F_LINK_ATTS)
	{
		linkatts . Reset(new (nothrow) OXTStackLinks);
		
		if ((stat = loadlinkcolor(stream, version, linkatts->color, linkatts->colorname)) != IO_NORMAL ||
			(stat = loadlinkcolor(stream, version, linkatts->hilitecolor, linkatts->hilitecolorname)) != IO_NORMAL ||
			(stat = loadlinkcolor(stream, version, linkatts->visitedcolor, linkatts->visitedcolorname)) != IO_NORMAL)
			return checkloadstat(stat);

        uint1 t_underline = 0;
		if ((stat = IO_read_uint1(&t_underline, stream)) != IO_NORMAL)
			return checkloadstat(stat);
        linkatts->underline = (t_underline != 0);
	}

	if ((stat = loadpropsets(stream, version)) != IO_NORMAL)
		return checkloadstat(stat);

	mode_load();

	// OXT-Beyond: before any of the stack's scripts can compile
	loadhypertalkcompatible();

	while (True)
	{
		uint1 type;
		if ((stat = IO_read_uint1(&type, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		switch (type)
		{
		case OT_CARD:
			{
				OXTCard *newcard;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTCard, this, stream, version, newcard)) != IO_NORMAL)
					return checkloadstat(stat);
				newcard->appendto(cards);
				if (curcard == NULL)
					curcard = cards;
			}
			break;
		case OT_GROUP:
			{
				OXTGroup *newgroup;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTGroup, this, stream, version, newgroup)) != IO_NORMAL)
					return checkloadstat(stat);
				OXTControl *newcontrol = newgroup;
				newcontrol->appendto(controls);
			}
			break;
		case OT_BUTTON:
			{
				OXTButton *newbutton;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTButton, this, stream, version, newbutton)) != IO_NORMAL)
					return checkloadstat(stat);
				OXTControl *cptr = (OXTControl *)newbutton;
				cptr->appendto(controls);
			}
			break;
		case OT_FIELD:
			{
				OXTField *newfield;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTField, this, stream, version, newfield)) != IO_NORMAL)
					return checkloadstat(stat);
				OXTControl *cptr = (OXTControl *)newfield;
				cptr->appendto(controls);
			}
			break;
		case OT_IMAGE:
			{
				OXTImage *newimage;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTImage, this, stream, version, newimage)) != IO_NORMAL)
					return checkloadstat(stat);
				OXTControl *cptr = (OXTControl *)newimage;
				cptr->appendto(controls);
			}
			break;
		case OT_SCROLLBAR:
			{
				OXTScrollbar *newscrollbar;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTScrollbar, this, stream, version, newscrollbar)) != IO_NORMAL)
					return checkloadstat(stat);
				newscrollbar->appendto(controls);
			}
			break;
		case OT_GRAPHIC:
			{
				OXTGraphic *newgraphic;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTGraphic, this, stream, version, newgraphic)) != IO_NORMAL)
					return checkloadstat(stat);
				newgraphic->appendto(controls);
			}
			break;
		case OT_PLAYER:
			{
				OXTPlayer *newplayer;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTPlayer, this, stream, version, newplayer)) != IO_NORMAL)
					return checkloadstat(stat);
				OXTControl *cptr = (OXTControl *)newplayer;
				cptr->appendto(controls);
			}
			break;
		case OT_OXTEPS:
			{
				OXTEPS *neweps;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTEPS, this, stream, version, neweps)) != IO_NORMAL)
					return checkloadstat(stat);
				neweps->appendto(controls);
			}
			break;
        case OT_WIDGET:
            {
                OXTControl *newwidget;
                if ((stat = OXTStackFileLoadObject(static_cast<OXTControl *>(OXTObjectGetHost() -> CreateObject(OT_WIDGET)), this, stream, version, newwidget)) != IO_NORMAL)
                    return checkloadstat(stat);
                newwidget->appendto(controls);
            }
            break;
		case OT_MAGNIFY:
			{
				OXTMagnify *newmag;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTMagnify, this, stream, version, newmag)) != IO_NORMAL)
					return checkloadstat(stat);
				newmag->appendto(controls);
			}
			break;
		case OT_COLORS:
			{
				OXTColors *newcolors;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTColors, this, stream, version, newcolors)) != IO_NORMAL)
					return checkloadstat(stat);
				newcolors->appendto(controls);
			}
			break;
		case OT_AUDIO_CLIP:
			{
				OXTAudioClip *newaclip;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTAudioClip, this, stream, version, newaclip)) != IO_NORMAL)
					return checkloadstat(stat);
				newaclip->appendto(aclips);
			}
			break;
		case OT_VIDEO_CLIP:
			{
				OXTVideoClip *newvclip;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTVideoClip, this, stream, version, newvclip)) != IO_NORMAL)
					return checkloadstat(stat);
				newvclip->appendto(vclips);
			}
			break;
		default:
            OXTS_seek_cur(stream, -1);

            // IM-2013-09-30: [[ FullscreenMode ]] ensure old_rect is initialized for fullscreen stacks
            old_rect = rect;

            // OXT-Beyond: a stack with no card gets one from the template
            //   card, as the engine gives one where it first needs a card
            //   (getchild, open). The engine always writes a card, so only
            //   a damaged file has none, and its controls then had no card
            //   to be on: anything that went through the current card
            //   before that (the number of controls of the stack, this
            //   background, saving it) went through none, and the engine
            //   crashed (a fuzzed stack file, December 2026:
            //   tests/lcs-input-files/damaged-stacks/no-card.livecode).
            if (cards == nil)
            {
                curcard = cards = OXTTemplatesGetCard()->clone(False, False);
                cards->setparent(this);
            }

            // (The number in the file need not count the ids that the controls of a
            // background kept when it was pasted)
            skipusedids();
            completetextids();

            return IO_NORMAL;
		}
	}
}

IO_stat OXTStack::extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	uint32_t t_size, t_flags;
	t_size = 0;
	t_flags = 0;

	// The extended data area for a stack is:
	//    taginfo tag
	//    if origininfo then
	//      uint32_t origin_info

	// MW-2013-03-28: The origininfo is no longer emitted into the stackfile as it
	//   serves no purpose. (There used to be code emitting it here!)

	IO_stat t_stat;
	t_stat = p_stream . WriteTag(t_flags, t_size);
	if (t_stat == IO_NORMAL)
		t_stat = OXTObject::extendedsave(p_stream, p_part, p_version);

	return t_stat;
}

IO_stat OXTStack::save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;
	
	// MW-2012-02-17: [[ LogFonts ]] Build the logical font table for the stack and
	//   its children.
	OXTLogicalFontTableBuild(this, 0, p_version);

	leaveedit();
	
	if (*linkatts != nil)
		flags |= F_LINK_ATTS;
	else
		flags &= ~F_LINK_ATTS;
	
	if (!OXTStringIsEmpty(*title))
		flags |= F_TITLE;
	else
		flags &= ~F_TITLE;

	// MW-2013-03-28: Make sure we never save a stack with F_CANT_STANDALONE set.
	flags &= ~F_CANT_STANDALONE;
	
//---- 2.7+:
//  . F_OPAQUE now valid -  previous versions must be true
	uint4 t_old_flags;
	if (p_version < kOXTStackFileFormatVersion_2_7)
	{
		t_old_flags = flags;
		flags |= F_OPAQUE;
	}
//----
	
	// Store the current rect, fetching the old_rect if fullscreen.
	OXTRectangle t_rect_to_restore;
	t_rect_to_restore = rect;
	if (is_fullscreen())
		rect = old_rect;

	if ((stat = IO_write_uint1(OT_STACK, stream)) != IO_NORMAL)
		return stat;

	// MW-2009-06-30: We always write out an extended data block for the
	//   stack as we always want to store the full origin info.
	// MW-2011-09-12: [[ MacScroll ]] As the scroll is a transient thing,
	//   we don't want to apply it to the rect that we save, so temporarily
	//   adjust around object save. 
	rect . height += getscroll();
	stat = OXTObject::save(stream, p_part, true, p_version);
	rect = t_rect_to_restore;
	if (stat != IO_NORMAL)
		return stat;
	
	// MW-2013-11-20: [[ UnicodeFileFormat ]] These are for backwards compatibility
	//   so legacy.
	if ((stat = IO_write_cstring_legacy(NULL, stream, 2)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_cstring_legacy(NULL, stream, 2)) != IO_NORMAL)
		return stat;

//---- 2.7+:
	if (p_version < kOXTStackFileFormatVersion_2_7)
	{
		flags = t_old_flags;
	}
//
	
	stat = save_stack(stream, p_part, p_force_ext, p_version);
	
	return stat;
}

IO_stat OXTStack::save_stack(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;
	
	if ((stat = IO_write_uint4(iconid, stream)) != IO_NORMAL)
		return stat;
	if (flags & F_TITLE)
	{
		// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		if (p_version >= kOXTStackFileFormatVersion_7_0)
		{
			if ((stat = IO_write_stringref_new(*title, stream, true)) != IO_NORMAL)
				return stat;
		}
		else if (p_version >= kOXTStackFileFormatVersion_5_5)
		{
			// MW-2012-03-04: [[ StackFile5500 ]] If the stackfile version is 5.5, then
			//   write out UTF-8 directly.
			if ((stat = IO_write_stringref_legacy_utf8(*title, stream)) != IO_NORMAL)
				return stat;
		}
		else
        {
            if ((stat = IO_write_stringref_legacy(*title, stream, false)) != IO_NORMAL)
				return stat;
		}
	}
	if (flags & F_DECORATIONS)
	{
		if ((stat = IO_write_uint2(decorations, stream)) != IO_NORMAL)
			return stat;
		if (!(decorations & WD_WDEF) && decorations & WD_SHAPE)
			if ((stat = IO_write_uint4(windowshapeid, stream)) != IO_NORMAL)
				return stat;
	}
	if (flags & F_RESIZABLE)
	{
		if ((stat = IO_write_uint2(minwidth, stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_uint2(minheight, stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_uint2(maxwidth, stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_uint2(maxheight, stream)) != IO_NORMAL)
			return stat;
    }
	
	// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
    if ((stat = IO_write_stringref_new(*externalfiles, stream, p_version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
		return stat;

	// MW-2012-02-17: [[ LogFonts ]] Save the stack's logical font table.
	if ((stat = OXTLogicalFontTableSave(stream, p_version)) != IO_NORMAL)
		return stat;
	
	// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	if (flags & F_STACK_FILES)
	{
		OXTAutoStringRef t_sf;
		if (!getstackfiles(&t_sf))
			return IO_ERROR;
		if ((stat = IO_write_stringref_new(*t_sf, stream, p_version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
			return stat;
	}
	
	// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	if (flags & F_MENU_BAR)
		if ((stat = IO_write_nameref_new(*_menubar, stream, p_version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
			return stat;
	
	if (flags & F_LINK_ATTS)
	{
        // linkatts color names may be nil.
        
		// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
        if ((stat = IO_write_mccolor(linkatts->color, stream)) != IO_NORMAL
            || (stat = IO_write_stringref_new(linkatts->colorname != nil ? linkatts->colorname : kOXTEmptyString, stream, p_version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
			return stat;
		
		// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
        if ((stat = IO_write_mccolor(linkatts->hilitecolor, stream)) != IO_NORMAL
                || (stat=IO_write_stringref_new(linkatts->hilitecolorname != nil ? linkatts->hilitecolorname : kOXTEmptyString, stream, p_version >= kOXTStackFileFormatVersion_7_0))!=IO_NORMAL)
			return stat;
		
		// MW-2013-11-20: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
        if ((stat = IO_write_mccolor(linkatts->visitedcolor, stream)) != IO_NORMAL
                || (stat=IO_write_stringref_new(linkatts->visitedcolorname != nil ? linkatts->visitedcolorname : kOXTEmptyString, stream, p_version >= kOXTStackFileFormatVersion_7_0))!=IO_NORMAL)
			return stat;
		
		if ((stat = IO_write_uint1(linkatts->underline, stream)) != IO_NORMAL)
			return stat;
	}
	if ((stat = savepropsets(stream, p_version)) != IO_NORMAL)
		return stat;
	if (cards != NULL)
	{
		OXTCard *cptr = cards;
		do
		{
			if ((stat = cptr->save(stream, p_part, p_force_ext, p_version)) != IO_NORMAL)
				return stat;
			cptr = (OXTCard *)cptr->next();
		}
		while (cptr != cards);
	}
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			if ((stat = cptr->save(stream, p_part, p_force_ext, p_version)) != IO_NORMAL)
				return stat;
			cptr = (OXTControl *)cptr->next();
		}
		while (cptr != controls);
	}
	if (aclips != NULL)
	{
		OXTAudioClip *acptr = aclips;
		do
		{
			if ((stat = acptr->save(stream, p_part, p_force_ext, p_version)) != IO_NORMAL)
				return stat;
			acptr = (OXTAudioClip *)acptr->next();
		}
		while (acptr != aclips);
	}
	if (vclips != NULL)
	{
		OXTVideoClip *vptr = vclips;
		do
		{
			if ((stat = vptr->save(stream, p_part, p_force_ext, p_version)) != IO_NORMAL)
				return stat;
			vptr = (OXTVideoClip *)vptr->next();
		}
		while (vptr != vclips);
	}
	if (substacks != NULL)
	{
		OXTStack *sptr = substacks;
		do
		{
			if ((stat = sptr->save(stream, p_part, p_force_ext, p_version)) != IO_NORMAL)
				return stat;
			sptr = (OXTStack *)sptr->nptr;
		}
		while (sptr != substacks);
	}

	return IO_NORMAL;
}

// MW-2009-01-28: [[ Inherited parentScripts ]]
// This method returns false if there was not enough memory to complete the
// resolution.
bool OXTStack::resolveparentscripts(void)
{
	// MW-2010-01-08: [[ Bug 8280 ]] Make sure the stack resolves its own behavior!
	resolveparentscript();

	if (cards != NULL)
	{
		OXTCard *t_card;
		t_card = cards;
		do
		{
			if (!t_card -> resolveparentscript())
				return false;
			t_card = t_card -> next();
		}
		while(t_card != cards);
	}

	if (controls != NULL)
	{
		OXTControl *t_control;
		t_control = controls;
		do
		{
			if (!t_control -> resolveparentscript())
				return false;
			t_control = t_control -> next();
		}
		while(t_control != controls);
	}

	if (substacks != NULL)
	{
		OXTStack *t_substack;
		t_substack = substacks;
		do
		{
			if (!t_substack -> resolveparentscripts())
				return false;
			t_substack = t_substack -> next();
		}
		while(t_substack != substacks);
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////

// (Only a script can have given a card such an id)
void OXTStack::completetextids(void)
{
	struct Visitor: public OXTObjectVisitor
	{
		uint4 id;

		bool OnField(OXTField *p_field)
		{
			OXTCdata *t_text = OXTCdata::find(p_field->getcdata(), id & ~COMPACT_PARAGRAPHS);
			if (t_text != nil)
				t_text->setid(id);
			return true;
		}
	};

	OXTCard *t_card = cards;
	do
	{
		Visitor t_visitor;
		t_visitor . id = t_card->getid();
		if ((t_visitor . id & COMPACT_PARAGRAPHS) != 0 && findcardbyid(t_visitor . id & ~COMPACT_PARAGRAPHS) == nil)
			visit(VISIT_STYLE_DEPTH_FIRST, 0, &t_visitor);
		t_card = t_card->next();
	}
	while (t_card != cards);
}

////////////////////////////////////////////////////////////////////////////////

struct OXTGroupPlacementCount
{
	uint4 id;
	uint4 count;
	OXTControl *group;
};

static int32_t OXTGroupPlacementCountCompare(const void *a, const void *b)
{
	// (The ids can be further apart than an integer with a sign goes)
	uint4 t_a = ((const OXTGroupPlacementCount *)a) -> id;
	uint4 t_b = ((const OXTGroupPlacementCount *)b) -> id;
	return t_a < t_b ? -1 : t_a > t_b;
}

// MW-2011-08-09: [[ Groups ]] This method ensures that F_GROUP_SHARED is set
//   appropriately on all shared groups. This process is run on every stack
//   after load - note that it only ever *sets* F_GROUP_SHARED, it doesn't
//   ever unset it.
void OXTStack::checksharedgroups(void)
{
	// No cards means nothing to do.
	if (cards == nil || controls == nil)
		return;

	OXTAutoArray<OXTGroupPlacementCount> t_groups;
	
	// First make a list of all the non-shared groups on the stack (we don't need
	// to consider shared groups as we might be turning groups into sg's as a result
	// of this method!).
	OXTControl *t_control;
	t_control = controls;
	do
	{
		if (t_control -> gettype() == CT_GROUP && !static_cast<OXTGroup *>(t_control) -> isshared())
        {
			OXTGroupPlacementCount t_entry;
			t_entry . id = t_control -> getid();
			t_entry . count = 0;
			t_entry . group = t_control;
			if (!t_groups . Push(t_entry))
			{
				// If resizing the array failed, then we must use a quadratic
				// algorithm for checking.
				checksharedgroups_slow();
				return;
			}
        }
		t_control = t_control -> next();
	}
	while(t_control != controls);
	
	// No groups that could be shared means nothing to do.
	if (t_groups . Size() == 0)
		return;

	// Sort the list of groups by id
	qsort(t_groups . Ptr(), t_groups . Size(), sizeof(OXTGroupPlacementCount), OXTGroupPlacementCountCompare);
	
	// Next loop through all cards, and their objptrs
	OXTCard *t_card;
	t_card = cards;
	do
	{
		OXTObjptr *t_refs;
		t_refs = t_card -> getobjptrs();
		if (t_refs != nil)
		{
			OXTObjptr *t_ref;
			t_ref = t_refs;
			do
			{
				uint4 t_id;
				t_id = t_ref -> getid();
				
				OXTGroupPlacementCount t_key;
				t_key . id = t_id;
				t_key . count = 0;
				t_key . group = nil;
				
				OXTGroupPlacementCount *t_group;
				t_group = (OXTGroupPlacementCount *)bsearch(&t_key, t_groups . Ptr(), t_groups . Size(), sizeof(OXTGroupPlacementCount), OXTGroupPlacementCountCompare);
				if (t_group != nil)
					t_group -> count += 1;
				
				t_ref = t_ref -> next();
			}
			while(t_ref != t_refs);
		}
		
		t_card = t_card -> next();
	}
	while(t_card != cards);

	// Loop through all the unshared groups we listed before, applying the shared
	// flag for any that do not have a count of 1.
	for(uindex_t i = 0; i < t_groups . Size(); i++)
		if (t_groups[i] . count != 1)
			t_groups[i] . group -> setflag(True, F_GROUP_SHARED);
}

// This method performs the same task as 'checksharedgroups' except that it uses
// no extra memory to do so.
void OXTStack::checksharedgroups_slow(void)
{
	// Loop over all controls in the stack.
	OXTControl *t_control;
	t_control = controls;
	do
	{
		// Check to see if the current control is a group.
		OXTGroup *t_group;
		t_group = nil;
		if (t_control -> gettype() == CT_GROUP)
			t_group = static_cast<OXTGroup *>(t_control);

		// Advance 't_control' (so we can use continue for fall through).
		t_control = t_control -> next();

		// If this wasn't a group, continue.
		if (t_group == nil)
			continue;

		// If the group is already shared, continue.
		if (t_group -> isshared())
			continue;

		// The number of finds of the group we've had.
		int t_found;
		t_found = 0;

		// Loop through all cards.
		OXTCard *t_card;
		t_card = cards;
		do
		{
			// Look to see if the group is on the card.
			if (t_card -> getchildid(t_group -> getid()))
			{
				t_found += 1;

				// If we've found the group more than once, we need search no
				// more.
				if (t_found > 1)
					break;
			}

			// Advance to the next card
			t_card = t_card -> next();
		}
		while(t_card != cards);

		// If the group was not found, or it was found more than once it must
		// be shared.
		if (t_found != 1)
			t_group -> setflag(True, F_GROUP_SHARED);
	}
	while(t_control != controls);
}

////////////////////////////////////////////////////////////////////////////////

/* OXT-Beyond: the stack keeps its hyperTalkCompatible as a custom
 * property of that name in its unnamed set, so the file format does not
 * change and an engine without the property keeps the stack's other
 * behaviour. Read with messages locked, as no script of the stack may run
 * while it loads. */
void OXTStack::loadhypertalkcompatible(void)
{
	m_hypertalk_compatible = false;
	if (props == nil)
		return;

	OXTMessagesLocked t_locked;
	OXTExecValue t_value;
	OXTExecContext ctxt(nil, nil, nil);
	bool t_got = getcustomprop(ctxt, kOXTEmptyName, OXTNAME("hyperTalkCompatible"), nil, t_value);
	if (!t_got)
		return;

	bool t_compatible = false;
	OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value, kOXTExecValueTypeBool, &t_compatible);
	if (!ctxt . HasError())
		m_hypertalk_compatible = t_compatible;
}

////////////////////////////////////////////////////////////////////////////////

void OXTDispatch::resolveparentscripts()
{
    if (stacks != NULL)
    {
        OXTStack* t_stack = stacks;
        do
        {
            if (t_stack -> getextendedstate(ECS_USES_PARENTSCRIPTS))
                t_stack -> resolveparentscripts();
            
            t_stack = t_stack->next();
        }
        while(t_stack != stacks);
    }
}
