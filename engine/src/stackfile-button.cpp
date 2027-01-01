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

// Buttons in a stack file. The other controls are in stackfile-controls.cpp, stackfile-field.cpp,
// stackfile-media.cpp, stackfile-scrollbar.cpp and stackfile-widget.cpp.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "util.h"
#include "cdata.h"
#include "oxtcontrol.h"
#include "button.h"
#include "objectstream.h"
#include "globals.h"
#include "stackfileformat.h"

////////////////////////////////////////////////////////////////////////////////

#define BUTTON_EXTRA_ICONGRAVITY (1 << 0)

IO_stat OXTButton::extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	// Extended data area for a button consists of:
	//   uint4 hover_icon;
	//   tag extension_block (null for now)
	//   OXTObject::extensions

	IO_stat t_stat;
	t_stat = p_stream . WriteU32(icons == NULL ? 0 : icons -> iconids[CI_HOVER]);
    
    uint4 t_flags;
    t_flags = 0;
    
    uint4 t_length;
    t_length = 0;
    
    // MW-2014-06-20: [[ IconGravity ]] If we have a gravity then we need a gravity block.
    //   Note: we save as a uint32_t even though it only needs 4-bits; this will allow
    //         us to use the same field to save similar properties for label and such, the
    //         defaults being 0 meaning 'legacy behavior'.
    if (m_icon_gravity != kOXTGravityNone)
    {
        t_flags |= BUTTON_EXTRA_ICONGRAVITY;
        t_length += sizeof(uint32_t);
    }
    
    if (t_stat == IO_NORMAL)
        t_stat = p_stream . WriteTag(t_flags, t_length);
    
    if (t_stat == IO_NORMAL && (t_flags & BUTTON_EXTRA_ICONGRAVITY))
        t_stat = p_stream . WriteU32(m_icon_gravity);
    
	if (t_stat == IO_NORMAL)
		t_stat = OXTObject::extendedsave(p_stream, p_part, p_version);

	return t_stat;
}

IO_stat OXTButton::extendedload(OXTObjectInputStream& p_stream, uint32_t p_version, uint4 p_remaining)
{
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	if (p_remaining >= 4)
	{
		uint4 t_hover_icon_id;
		t_stat = checkloadstat(p_stream . ReadU32(t_hover_icon_id));
		if (t_stat == IO_NORMAL)
		{
			icons = new (nothrow) iconlist;
			memset(icons, 0, sizeof(iconlist));
			icons -> iconids[CI_HOVER] = t_hover_icon_id;
		}

        if (t_stat == IO_NORMAL)
            p_remaining -= 4;
	}

    if (p_remaining > 0)
    {
		uint4 t_flags, t_length, t_header_length;
		t_stat = checkloadstat(p_stream . ReadTag(t_flags, t_length, t_header_length));
        
		if (t_stat == IO_NORMAL)
			t_stat = checkloadstat(p_stream . Mark());
        
        // MW-2014-06-20: [[ IconGravity ]] Read in the iconGravity property.
        if (t_stat == IO_NORMAL && (t_flags & BUTTON_EXTRA_ICONGRAVITY) != 0)
        {
            uint32_t t_value;
            t_stat = checkloadstat(p_stream . ReadU32(t_value));
            if (t_stat == IO_NORMAL)
                m_icon_gravity = (OXTGravity)t_value;
        }
        
        if (t_stat == IO_NORMAL)
            t_stat = checkloadstat(p_stream . Skip(t_length));
        
        if (t_stat == IO_NORMAL)
            p_remaining -= t_length + t_header_length;
    }
    
	if (t_stat == IO_NORMAL)
		t_stat = OXTObject::extendedload(p_stream, p_version, p_remaining);

	return t_stat;
}

// OXT-Beyond: Before 7.0 the label, the text and the accelerator's text of a
//   button are native ones or UTF-16, all three together. Nothing marked a
//   button that needs UTF-16, so its letters that are not native became '?'.
bool OXTButton::savesasunicode(uint32_t p_version)
{
	if (hasunicode() || p_version >= kOXTStackFileFormatVersion_7_0)
		return hasunicode();

	// What is typed into a combo box becomes its label when it is saved.
	if (entry != NULL)
		getentrytext();

	const OXTStringRef t_texts[] = { *label, *menustring, *acceltext };
	return IO_needs_unicode_legacy(t_texts, sizeof(t_texts) / sizeof(t_texts[0]));
}

IO_stat OXTButton::save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;
	
	if ((stat = IO_write_uint1(OT_BUTTON, stream)) != IO_NORMAL)
		return stat;
	if (entry != NULL)
		getentrytext();
	bool t_unicode;
	t_unicode = savesasunicode(p_version);
	if (leftmargin != defaultmargin
	        || leftmargin != rightmargin
	        || leftmargin != topmargin
	        || leftmargin != bottommargin)
		flags &= ~F_NO_MARGINS;
	if (icons == NULL)
		flags &= ~F_HAS_ICONS;
	else
		flags |= F_HAS_ICONS;

	bool t_has_extension;
	t_has_extension = icons != NULL && icons -> iconids[CI_HOVER] != 0;
    
    // MW-2014-06-20: [[ IconGravity ]] Force an extension if non-legacy gravity.
    if (m_icon_gravity != kOXTGravityNone)
        t_has_extension = true;
    
	if ((stat = OXTObject::save(stream, p_part, t_has_extension || p_force_ext,
	                           p_version)) != IO_NORMAL)
		return stat;

	if (flags & F_HAS_ICONS)
	{
		uint2 i;
		for (i = CI_ARMED ; i < CI_FILE_NICONS ; i++)
			if ((stat = IO_write_uint4(icons->iconids[i], stream)) != IO_NORMAL)
				return stat;
	}
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode; otherwise use
	//   legacy unicode output.
    // SN-2014-08-05: [[ Bug 13100 ]] An empty label is not an issue,
    //  we need to rely on the F_LABEL flag
    if (flags & F_LABEL)
	{
		if (p_version < kOXTStackFileFormatVersion_7_0)
		{
			if ((stat = IO_write_stringref_legacy(*label, stream, t_unicode)) != IO_NORMAL)
				return stat;
		}
		else
		{
			if ((stat = IO_write_stringref_new(*label, stream, true)) != IO_NORMAL)
				return stat;
		}
    }
	if (flags & F_LABEL_WIDTH)
		if ((stat = IO_write_uint2(labelwidth, stream)) != IO_NORMAL)
			return stat;
	if (!(flags & F_NO_MARGINS))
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
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	if ((stat = IO_write_nameref_new(*menuname, stream, p_version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
		return stat;
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode; otherwise use
	//   legacy unicode output.
    if (flags & F_MENU_STRING)
	{
		if (p_version < kOXTStackFileFormatVersion_7_0)
		{
			if ((stat = IO_write_stringref_legacy(*menustring, stream, t_unicode)) != IO_NORMAL)
				return stat;
		}
		else
		{
			if ((stat = IO_write_stringref_new(*menustring, stream, true)) != IO_NORMAL)
				return stat;
		}
    }
	menubutton |= family << 4;
	if ((stat = IO_write_uint1(menubutton, stream)) != IO_NORMAL)
		return stat;
	menubutton &= 0x0F;
	
	// WM_SHEET was added after the fileformat menumode enum was fixed
	// since it wasn't added to the end, we must adjust.
	if ((stat = IO_write_uint1(menumode > WM_MODAL ? menumode - 1 : menumode, stream)) != IO_NORMAL)
		return stat;
	if ((menumode == WM_OPTION || menumode == WM_TOP_LEVEL) && (!OXTNameIsEmpty(*menuname) || flags & F_MENU_STRING))
		if ((stat = IO_write_uint2(menuhistory, stream)) != IO_NORMAL)
			return stat;
	if (flags & F_MENU_LINES)
		if ((stat = IO_write_uint2(menulines, stream)) != IO_NORMAL)
            return stat;
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode; otherwise use
	//   legacy unicode output.
	if (p_version < kOXTStackFileFormatVersion_7_0)
	{
		if ((stat = IO_write_stringref_legacy(*acceltext, stream, t_unicode)) != IO_NORMAL)
			return stat;
	}
	else
	{
		if ((stat = IO_write_stringref_new(*acceltext, stream, true)) != IO_NORMAL)
			return stat;
	}

	if ((stat = IO_write_uint2(accelkey, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint1(accelmods, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint1(mnemonic, stream)) != IO_NORMAL)
		return stat;

	if ((stat = savepropsets(stream, p_version)) != IO_NORMAL)
		return stat;

	OXTCdata *tptr = bdata;
	if (tptr != NULL && (p_part == 0 || !getflag(F_SHARED_HILITE)))
	{
		do
		{
			if ((stat = tptr->save(stream, OT_BDATA, p_part, nil, p_version)) != IO_NORMAL)
				return stat;
			tptr = (OXTCdata *)tptr->next();
		}
		while (tptr != bdata);
	}
	return IO_NORMAL;
}

IO_stat OXTButton::load(IO_handle stream, uint32_t version)
{
	IO_stat stat;

	if ((stat = OXTControl::load(stream, version)) != IO_NORMAL)
		return checkloadstat(stat);

	// MW-2012-02-17: [[ IntrinsicUnicode ]] If the unicode tag is set, then we are unicode.
	if ((m_font_flags & FF_HAS_UNICODE_TAG) != 0)
		m_font_flags |= FF_HAS_UNICODE;

	if (version <= kOXTStackFileFormatVersion_2_3)
	{
		uint4 iconid;
		uint4 hiliteiconid = 0;
		if ((stat = IO_read_uint4(&iconid, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if (flags & F_HAS_ICONS)
			if ((stat = IO_read_uint4(&hiliteiconid, stream)) != IO_NORMAL)
				return checkloadstat(stat);
		if (iconid != 0 || hiliteiconid != 0)
		{
			flags |= F_HAS_ICONS;
			icons = new (nothrow) iconlist;
			memset(icons, 0, sizeof(iconlist));
			icons->iconids[CI_DEFAULT] = iconid;
			icons->iconids[CI_HILITED] = hiliteiconid;
		}
		else
			flags &= ~F_HAS_ICONS;
	}
	else
		if (flags & F_HAS_ICONS)
		{
			// MW-2008-08-05: If the icon list hasn't been initialized, do so.
			//   It will have been initialized if the object has an extended data
			//   area.
			if (icons == NULL)
			{
				icons = new (nothrow) iconlist;
				memset(icons, 0, sizeof(iconlist));
			}

			icons->curicon = NULL;
			uint2 i;
			for (i = CI_ARMED ; i < CI_FILE_NICONS ; i++)
				if ((stat = IO_read_uint4(&icons->iconids[i], stream)) != IO_NORMAL)
					return checkloadstat(stat);
		}
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode; otherwise use
	//   legacy unicode output.
	if (flags & F_LABEL)
	{
		if (version < kOXTStackFileFormatVersion_7_0)
		{
			OXTAutoStringRef t_label;
			if ((stat = IO_read_stringref_legacy(&t_label, stream, hasunicode())) != IO_NORMAL)
				return checkloadstat(stat);
			label . Reset(*t_label);
		}
		else
		{
			OXTAutoStringRef t_label;
			if ((stat = IO_read_stringref_new(&t_label, stream, true)) != IO_NORMAL)
				return checkloadstat(stat);
			label . Reset(*t_label);
		}
	}

	if (flags & F_LABEL_WIDTH)
		if ((stat = IO_read_uint2(&labelwidth, stream)) != IO_NORMAL)
			return checkloadstat(stat);

	if (!(flags & F_NO_MARGINS))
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
			flags |= F_NO_MARGINS;
	}
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	OXTNewAutoNameRef t_menuname;
	if ((stat = IO_read_nameref_new(&t_menuname, stream, version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
		return checkloadstat(stat);
	menuname . Reset(*t_menuname);
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode; otherwise use
	//   legacy unicode output.
	if (flags &  F_MENU_STRING)
	{
		if (version < kOXTStackFileFormatVersion_7_0)
		{
			OXTAutoStringRef t_menustring;
			if ((stat = IO_read_stringref_legacy(&t_menustring, stream, hasunicode())) != IO_NORMAL)
				return checkloadstat(stat);
			menustring . Reset(*t_menustring);
		}
		else
		{
			OXTAutoStringRef t_menustring;
			if ((stat = IO_read_stringref_new(&t_menustring, stream, true)) != IO_NORMAL)
				return checkloadstat(stat);
			menustring . Reset(*t_menustring);
		}
	}

	if ((stat = IO_read_uint1(&menubutton, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	family = menubutton >> 4;
	menubutton &= 0x0F;

	if ((stat = IO_read_uint1(&menumode, stream)) != IO_NORMAL)
		return checkloadstat(stat);

	if (menumode > WM_MODAL)
		menumode++;
	if ((menumode == WM_OPTION || menumode == WM_TOP_LEVEL)
	        && (!OXTNameIsEmpty(*menuname) || flags & F_MENU_STRING))
		if ((stat = IO_read_uint2(&menuhistory, stream)) != IO_NORMAL)
			return checkloadstat(stat);

	if (flags & F_MENU_LINES)
		if ((stat = IO_read_uint2(&menulines, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode; otherwise use
	//   legacy unicode output.
	if (version < kOXTStackFileFormatVersion_7_0)
	{
		OXTAutoStringRef t_acceltext;
		if ((stat = IO_read_stringref_legacy(&t_acceltext, stream, hasunicode())) != IO_NORMAL)
			return checkloadstat(stat);
		acceltext . Reset(*t_acceltext);
	}
	else
	{
		OXTAutoStringRef t_acceltext;
		if ((stat = IO_read_stringref_new(&t_acceltext, stream, true)) != IO_NORMAL)
			return checkloadstat(stat);
		acceltext . Reset(*t_acceltext);
	}

	if ((stat = IO_read_uint2(&accelkey, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if (accelkey < 256)
#ifdef __MACROMAN__
		accelkey = OXTisotranslations[accelkey];
#else
		accelkey = OXTmactranslations[accelkey];
#endif

	if ((stat = IO_read_uint1(&accelmods, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint1(&mnemonic, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if (version <= kOXTStackFileFormatVersion_2_0)
	{
		if (flags & F_DEFAULT)
			rect = OXTU_reduce_rect(rect, MOTIF_DEFAULT_WIDTH);
		else
			if (flags & F_TRAVERSAL_ON && !(flags & F_AUTO_ARM))
				rect = OXTU_reduce_rect(rect, OXTfocuswidth);
		if (!OXTNameIsEmpty(*menuname))
		{
			if (menumode != WM_CASCADE)
				flags &= ~F_AUTO_ARM;
			flags = (flags & ~F_STYLE) | F_MENU | F_OPAQUE;
		}
		if (flags & F_AUTO_ARM)
			flags |= F_OPAQUE | F_TRAVERSAL_ON;
	}

	if ((stat = loadpropsets(stream, version)) != IO_NORMAL)
		return checkloadstat(stat);

	while (True)
	{
		uint1 type;
		if ((stat = IO_read_uint1(&type, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if (type == OT_BDATA)
		{
			// (There can be one for each card)
			if (!OXTMemoryHasRoom())
				return checkloadstat(IO_ERROR);
			OXTAutoPointer<OXTCdata> newbdata = new (nothrow) OXTCdata;
			if ((stat = newbdata->load(stream, this, version)) != IO_NORMAL)
				return checkloadstat(stat);
			newbdata.Release()->appendto(bdata);
		}
		else
		{
			OXTS_seek_cur(stream, -1);
			break;
		}
	}
	return IO_NORMAL;
}
