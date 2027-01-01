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

// Cards and groups in a stack file: their own properties, and which controls are
// on them.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "card.h"
#include "objptr.h"
#include "group.h"
#include "button.h"
#include "graphic.h"
#include "scrolbar.h"
#include "player.h"
#include "image.h"
#include "field.h"
#include "eps.h"
#include "magnify.h"
#include "cpalette.h"
#include "object-host.h"
#include "objectstream.h"
#include "globals.h"
#include "stackfileformat.h"
#include "stackfile-objects.h"

////////////////////////////////////////////////////////////////////////////////

IO_stat OXTCard::extendedload(OXTObjectInputStream& p_stream, uint32_t p_version, uint4 p_length)
{
	return defaultextendedload(p_stream, p_version, p_length);
}

IO_stat OXTCard::extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	return defaultextendedsave(p_stream, p_part, p_version);
}

IO_stat OXTCard::load(IO_handle stream, uint32_t version)
{
	IO_stat stat;

	if ((stat = OXTObject::load(stream, version)) != IO_NORMAL)
		return checkloadstat(stat);

//---- 2.7+:
//  . F_OPAQUE is now valid - default true
//  . ink is now valid - default GXcopy
	if (version < kOXTStackFileFormatVersion_2_7)
	{
		flags |= F_OPAQUE;
		ink = GXcopy;
	}
//---- 2.7+

	rect.y = 0; // in case saved on mac with editMenus false
	if ((stat = loadpropsets(stream, version)) != IO_NORMAL)
		return checkloadstat(stat);
	while (True)
	{
		uint1 type;
		if ((stat = IO_read_uint1(&type, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if (type == OT_PTR)
		{
			// (The file says how many there are)
			if (!OXTMemoryHasRoom())
				return checkloadstat(IO_ERROR);
			OXTAutoPointer<OXTObjptr> t_new_ptr = new (nothrow) OXTObjptr;
			if ((stat = t_new_ptr->load(stream)) != IO_NORMAL)
				return checkloadstat(stat);
			OXTObjptr *newptr = t_new_ptr . Release();
			newptr->setparent(this);
			newptr->appendto(objptrs);
		}
		else
		{
			OXTS_seek_cur(stream, -1);
			break;
		}
	}
	return IO_NORMAL;
}

IO_stat OXTCard::loadobjects(IO_handle stream, uint32_t version)
{
	IO_stat stat = IO_NORMAL;
	
	if (objptrs != NULL)
	{
		OXTObjptr *t_objptr;
		t_objptr = objptrs;
		do
		{
			uint1 t_object_type;
			if ((stat = IO_read_uint1(&t_object_type, stream)) != IO_NORMAL)
				return checkloadstat(stat);
			if (!OXTMemoryHasRoom())
				return checkloadstat(IO_ERROR);

			OXTAutoPointer<OXTControl> t_control;
			switch(t_object_type)
			{
			case OT_GROUP:
				t_control = new (nothrow) OXTGroup;
			break;
			case OT_BUTTON:
				t_control = new (nothrow) OXTButton;
			break;
			case OT_FIELD:
				t_control = new (nothrow) OXTField;
			break;
			case OT_IMAGE:
				t_control = new (nothrow) OXTImage;
			break;
			case OT_SCROLLBAR:
				t_control = new (nothrow) OXTScrollbar;
			break;
			case OT_GRAPHIC:
				t_control = new (nothrow) OXTGraphic;
			break;
			case OT_PLAYER:
				t_control = new (nothrow) OXTPlayer;
			break;
			case OT_OXTEPS:
				t_control = new (nothrow) OXTEPS;
			break;
            case OT_WIDGET:
                t_control = static_cast<OXTControl *>(OXTObjectGetHost()->CreateObject(OT_WIDGET));
                break;
			case OT_MAGNIFY:
				t_control = new (nothrow) OXTMagnify;
			break;
			case OT_COLORS:
				t_control = new (nothrow) OXTColors;
			break;
			default:
				return checkloadstat(IO_ERROR);
			break;
			}

			if ((stat = t_control -> load(stream, version)) != IO_NORMAL)
				return checkloadstat(stat);

			t_objptr -> setref(t_control . Release());

			t_objptr = t_objptr -> next();
		}
		while(t_objptr != objptrs);
	}

	return checkloadstat(stat);
}

IO_stat OXTCard::save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;

	if ((stat = IO_write_uint1(OT_CARD, stream)) != IO_NORMAL)
		return stat;

	uint4 t_old_flags;
//---- 2.7+: 
//  . F_OPAQUE valid - must be true in older versions
//  . ink valid - must be GXcopy in older versions
// OXT-Beyond: the ink is in the file as it is, as it always was. What became
//   GXcopy was the ink of the card itself, after it had been saved.
	if (p_version < kOXTStackFileFormatVersion_2_7)
	{
		t_old_flags = flags;
		flags |= F_OPAQUE;
	}
//---- 2.7+

	if ((stat = OXTObject::save(stream, p_part, p_force_ext, p_version)) != IO_NORMAL)
		return stat;

//---- 2.7+
	if (p_version < kOXTStackFileFormatVersion_2_7)
		flags = t_old_flags;
//---- 2.7+

	if ((stat = savepropsets(stream, p_version)) != IO_NORMAL)
		return stat;
	if (objptrs != NULL)
	{
		OXTObjptr *tptr = objptrs;
		do
		{
			// (A card has a place for a group that was ungrouped on another card. What is
			// on a card that is copied comes after it, so that goes without this place)
			if (p_part == 0 || tptr->getref() != NULL)
				if ((stat = tptr->save(stream, p_part)) != IO_NORMAL)
					return stat;
			tptr = tptr->next();
		}
		while (tptr != objptrs);
	}
	return IO_NORMAL;
}

IO_stat OXTCard::saveobjects(IO_handle p_stream, uint4 p_part, uint32_t p_version)
{
	IO_stat t_stat;

	if (objptrs != NULL)
	{
		OXTObjptr *t_objptr;
		t_objptr = objptrs;
		do
		{
			OXTControl *t_control;
			t_control = t_objptr -> getref();
			if (t_control != NULL &&
			    (t_stat = t_control -> save(p_stream, p_part, false, p_version)) != IO_NORMAL)
				return t_stat;
			t_objptr = t_objptr -> next();
		}
		while(t_objptr != objptrs);
	}

	return IO_NORMAL;
}

////////////////////////////////////////////////////////////////////////////////

IO_stat OXTObjptr::load(IO_handle stream)
{
	return checkloadstat(IO_read_uint4(&m_id, stream));
}

IO_stat OXTObjptr::save(IO_handle stream, uint4 p_part)
{
	IO_stat stat;
	if ((stat = IO_write_uint1(OT_PTR, stream)) != IO_NORMAL)
		return stat;
	return IO_write_uint4(m_id, stream);
}

////////////////////////////////////////////////////////////////////////////////

#define GROUP_EXTRA_CLIPSTORECT (1 << 0UL)

IO_stat OXTGroup::extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	uint32_t t_size, t_flags;
	t_size = 0;
	t_flags = 0;
    
    // MW-2014-06-20: [[ ClipsToRect ]] ClipsToRect doesn't require any storage
    //   as if the flag is present its true, otherwise false.
    if (m_clips_to_rect)
        t_flags |= GROUP_EXTRA_CLIPSTORECT;
    
	IO_stat t_stat;
	t_stat = p_stream . WriteTag(t_flags, t_size);
	if (t_stat == IO_NORMAL)
		t_stat = OXTObject::extendedsave(p_stream, p_part, p_version);
    
	return t_stat;
}

IO_stat OXTGroup::extendedload(OXTObjectInputStream& p_stream, uint32_t p_version, uint4 p_remaining)
{
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	if (p_remaining > 0)
	{
		uint4 t_flags, t_length, t_header_length;
		t_stat = checkloadstat(p_stream . ReadTag(t_flags, t_length, t_header_length));
        
		if (t_stat == IO_NORMAL)
			t_stat = checkloadstat(p_stream . Mark());
        
        // MW-2014-06-20: [[ ClipsToRect ]] ClipsToRect doesn't require any storage
        //   as if the flag is present its true, otherwise false.
		if (t_stat == IO_NORMAL && (t_flags & GROUP_EXTRA_CLIPSTORECT))
            m_clips_to_rect = true;
        
		if (t_stat == IO_NORMAL)
			t_stat = checkloadstat(p_stream . Skip(t_length));
        
		if (t_stat == IO_NORMAL)
			p_remaining -= t_length + t_header_length;
	}
    
	if (t_stat == IO_NORMAL)
		t_stat = OXTObject::extendedload(p_stream, p_version, p_remaining);
    
	return t_stat;
}

// OXT-Beyond: Before 7.0 the label of a group is a native one or UTF-16.
//   Nothing marked a group that needs UTF-16, so the letters of its label that
//   are not native became '?'.
bool OXTGroup::savesasunicode(uint32_t p_version)
{
	if (hasunicode() || p_version >= kOXTStackFileFormatVersion_7_0)
		return hasunicode();

	return IO_needs_unicode_legacy(&label, 1);
}

IO_stat OXTGroup::save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;
	
	if ((stat = IO_write_uint1(OT_GROUP, stream)) != IO_NORMAL)
		return stat;
    
    // MW-2014-06-20: [[ ClipsToRect ]] If clipsToRect is set, then force extensions so the
    //   flag can be written.
    bool t_has_extensions;
    t_has_extensions = false;
    if (m_clips_to_rect)
        t_has_extensions = true;

    if ((stat = OXTObject::save(stream, p_part, t_has_extensions || p_force_ext, p_version)) != IO_NORMAL)
		return stat;
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode; otherwise use
	//   legacy unicode output.
    if (flags & F_LABEL)
	{
		if (p_version < kOXTStackFileFormatVersion_7_0)
		{
			if ((stat = IO_write_stringref_legacy(label, stream, savesasunicode(p_version))) != IO_NORMAL)
				return stat;
		}
		else
		{
			if ((stat = IO_write_stringref_new(label, stream, true)) != IO_NORMAL)
				return stat;
		}
	}

	if (flags & F_MARGINS)
	{
		if ((stat = IO_write_int2(leftmargin, stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_int2(rightmargin, stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_int2(topmargin, stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_int2(bottommargin, stream)) != IO_NORMAL)
			return stat;
	}
	
	// MW-2012-02-22: [[ NoScrollSave ]] Apply the delta required by this group.
	OXTGroupSaveOffset t_offset(scrollx, scrolly);
	if (flags & F_BOUNDING_RECT)
	{
		// MW-2012-02-22: [[ NoScrollSave ]] Adjust the minrect by the group offset.
		if ((stat = IO_write_int2(minrect.x + OXTGroupSaveOffset::Get() . x, stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_int2(minrect.y + OXTGroupSaveOffset::Get() . y, stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_uint2(minrect.width, stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_uint2(minrect.height, stream)) != IO_NORMAL)
			return stat;
	}
	if ((stat = savepropsets(stream, p_version)) != IO_NORMAL)
		return stat;
	if (vscrollbar != NULL)
	{
		if ((stat = vscrollbar->save(stream, p_part, p_force_ext, p_version)) != IO_NORMAL)
			return stat;
	}
	if (hscrollbar != NULL)
	{
		if ((stat = hscrollbar->save(stream, p_part, p_force_ext, p_version)) != IO_NORMAL)
			return stat;
	}
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			if ((stat = cptr->save(stream, p_part, p_force_ext, p_version)) != IO_NORMAL)
				return stat;
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
	if ((stat = IO_write_uint1(OT_GROUPEND, stream)) != IO_NORMAL)
		return stat;
	return IO_NORMAL;
}

// OXT-Beyond: In a damaged file a scroll bar can be missing that the flags say
//   the group has. Opening the group went to it, and the engine ended.
void OXTGroup::leaveoutmissingscrollbars(void)
{
	if (vscrollbar == NULL)
		flags &= ~F_VSCROLLBAR;
	if (hscrollbar == NULL)
		flags &= ~F_HSCROLLBAR;
}

IO_stat OXTGroup::load(IO_handle stream, uint32_t version)
{
	IO_stat stat;
	if ((stat = OXTObject::load(stream, version)) != IO_NORMAL)
		return checkloadstat(stat);

	// MW-2011-08-10: [[ Groups ]] Make sure the group has F_GROUP_SHARED set
	//   if it is a background.
	if (isbackground())
		setflag(True, F_GROUP_SHARED);
	
	// MW-2012-02-17: [[ IntrinsicUnicode ]] If the unicode tag is set, then we are unicode.
	if ((m_font_flags & FF_HAS_UNICODE_TAG) != 0)
		m_font_flags |= FF_HAS_UNICODE;
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode; otherwise use
	//   legacy unicode output.
	if (flags & F_LABEL)
	{
		if (version < kOXTStackFileFormatVersion_7_0)
		{
			if ((stat = IO_read_stringref_legacy(label, stream, hasunicode())) != IO_NORMAL)
				return checkloadstat(stat);
		}
		else
		{
			if ((stat = IO_read_stringref_new(label, stream, true)) != IO_NORMAL)
				return checkloadstat(stat);
		}
	}
	
	if (flags & F_MARGINS)
	{
		if ((stat = IO_read_int2(&leftmargin, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if ((stat = IO_read_int2(&rightmargin, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if ((stat = IO_read_int2(&topmargin, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if ((stat = IO_read_int2(&bottommargin, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if (leftmargin == defaultmargin
		        && leftmargin == rightmargin
		        && leftmargin == topmargin
		        && leftmargin == bottommargin)
			flags &= ~F_MARGINS;
	}
	if (flags & F_BOUNDING_RECT)
	{
		if ((stat = IO_read_int2(&minrect.x, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if ((stat = IO_read_int2(&minrect.y, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if ((stat = IO_read_uint2(&minrect.width, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if ((stat = IO_read_uint2(&minrect.height, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	}
	if ((stat = loadpropsets(stream, version)) != IO_NORMAL)
		return checkloadstat(stat);
	while (True)
	{
		uint1 type;
		if ((stat = IO_read_uint1(&type, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		switch (type)
		{
		case OT_GROUP:
			{
				OXTGroup *newgroup;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTGroup, this, stream, version, newgroup)) != IO_NORMAL)
					return checkloadstat(stat);
				OXTControl *newcontrol = newgroup;
				
				// MW-2011-08-09: [[ Groups ]] Nested groups are not allowed to be shared.
				newcontrol -> setflag(False, F_GROUP_SHARED);
				// MW-2011-08-09: [[ Groups ]] Nested groups are not allowed to be backgrounds.
				newcontrol -> setflag(True, F_GROUP_ONLY);
				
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
				newfield->appendto(controls);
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
				if (flags & F_VSCROLLBAR && vscrollbar == NULL)
				{
					vscrollbar = newscrollbar;
					vscrollbar->allowmessages(False);
					scrollbarwidth = vscrollbar->getrect().width;
					vscrollbar->setflag(flags & F_DISABLED, F_DISABLED);
				}
				else if (flags & F_HSCROLLBAR && hscrollbar == NULL)
				{
					hscrollbar = newscrollbar;
					hscrollbar->allowmessages(False);
					// OXT-Beyond: as OXTField::load does. A group with no vertical
					//   scroll bar had the default width, 20, until its card was
					//   opened, and gave the bar that when a script set its rect.
					if (!(flags & F_VSCROLLBAR))
						scrollbarwidth = hscrollbar->getrect().height;
					hscrollbar->setflag(flags & F_DISABLED, F_DISABLED);
				}
				else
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
            OXTControl *neweps;
            if ((stat = OXTStackFileLoadObject(static_cast<OXTControl *>(OXTObjectGetHost()->CreateObject(OT_WIDGET)), this, stream, version, neweps)) != IO_NORMAL)
                return checkloadstat(stat);
            neweps->appendto(controls);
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
		case OT_PLAYER:
			{
				OXTPlayer *newplayer;
				if ((stat = OXTStackFileLoadObject(new (nothrow) OXTPlayer, this, stream, version, newplayer)) != IO_NORMAL)
					return checkloadstat(stat);
				newplayer->appendto(controls);
			}
			break;
		case OT_GROUPEND:
			leaveoutmissingscrollbars();
			if (version == kOXTStackFileFormatVersion_1_0)
			{
				computecrect();
				if (rect.x == minrect.x && rect.y == minrect.y
				        && rect.width == minrect.width && rect.height == minrect.height)
					flags &= ~(F_SHOW_BORDER | F_OPAQUE);
			}
			return IO_NORMAL;
		default:
			OXTS_seek_cur(stream, -1);
			leaveoutmissingscrollbars();
			return IO_NORMAL;
		}
	}
	return IO_NORMAL;
}

// MW-2009-01-28: [[ Inherited parentScripts ]]
// This method will return 'false' if there is not enough memory to complete
// the resolution.
bool OXTGroup::resolveparentscript(void)
{
	// Resolve the parentScript of the group itself
	if (!OXTObject::resolveparentscript())
		return false;

	// Now resolve the parentScript of all its children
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

	return true;
}
