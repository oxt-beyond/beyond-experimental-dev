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

// What every object has in a stack file: its name, script, colors and patterns,
// its font, its behavior and its custom properties; and which format it needs at
// least.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "stack.h"
#include "paragraf.h"
#include "OXTBlock.h"
#include "font.h"
#include "objectstream.h"
#include "objectpropsets.h"
#include "parentscript.h"
#include "bitmapeffect.h"
#include "globals.h"
#include "context.h"
#include "stacksecurity.h"
#include "object-host.h"
#include "stackfileformat.h"
#include "exec.h"

////////////////////////////////////////////////////////////////////////////////

OXTPoint OXTGroupSaveOffset::s_offset = {0, 0};

OXTGroupSaveOffset::OXTGroupSaveOffset(void)
	: m_before(s_offset)
{
	s_offset . x = 0;
	s_offset . y = 0;
}

OXTGroupSaveOffset::OXTGroupSaveOffset(int2 p_scroll_x, int2 p_scroll_y)
	: m_before(s_offset)
{
	s_offset . x += p_scroll_x;
	s_offset . y += p_scroll_y;
}

OXTGroupSaveOffset::~OXTGroupSaveOffset(void)
{
	s_offset = m_before;
}

////////////////////////////////////////////////////////////////////////////////

uint2 OXTObject::s_last_font_index = 0;

bool OXTObject::s_loaded_parent_script_reference = false;

IO_stat OXTObject::load(IO_handle stream, uint32_t version)
{
	IO_stat stat;
	uint2 i;

	if ((stat = IO_read_uint4(&obj_id, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	OXTNewAutoNameRef t_name;
	if ((stat = IO_read_nameref_new(&t_name, stream, version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
		return checkloadstat(stat);
	setname(*t_name);

	if ((stat = IO_read_uint4(&flags, stream)) != IO_NORMAL)
		return checkloadstat(stat);

	// MW-2012-02-19: [[ SplitTextAttrs ]] If we have a font flag, then it means
	//   we must start off the font flags with all attrs set - this might be
	//   overridden in extended data though.
	if (getflag(F_FONT))
		m_font_flags |= FF_HAS_ALL_FATTR;

	// MW-2012-02-17: [[ IntrinsicUnicode ]] If we have a font, then the unicode-tag
	//  flag comes from there. Otherwise we take the parent's object (if any).
	// MW-2012-02-19: [[ SplitTextAttrs ]] If there is a font flag, then we must
	//   read in the font record. We record the font index at the moment and
	//   process everything at the end.
	bool t_has_font_index;
	uint2 t_font_index;
	t_has_font_index = false;
	if (flags & F_FONT)
	{
		if (version > kOXTStackFileFormatVersion_1_3)
		{
			if ((stat = IO_read_uint2(&t_font_index, stream)) != IO_NORMAL)
				return checkloadstat(stat);
			if ((stat = IO_read_uint2(&fontheight, stream)) != IO_NORMAL)
				return checkloadstat(stat);

			// MW-2012-02-19: [[ SplitTextAttrs ]] We have a font index for processing
			//   later on.
			t_has_font_index = true;
		}
		else
		{
			// OXT-Beyond: (IO_read_cstring_legacy's string is from malloc. It was
			//   freed with delete, and not at all when what follows could not be read)
			OXTAutoCustomPointer<char, OXTMemoryDeallocate> fontname;
			uint2 fontsize, fontstyle;
			// MW-2013-11-19: [[ UnicodeFileFormat ]] This codepath is only hit on sfv <= 1300,
			//   so will never be unicode.
			if ((stat = IO_read_cstring_legacy(&fontname, stream, 2)) != IO_NORMAL)
				return checkloadstat(stat);
			if ((stat = IO_read_uint2(&fontheight, stream)) != IO_NORMAL)
				return checkloadstat(stat);
			if ((stat = IO_read_uint2(&fontsize, stream)) != IO_NORMAL)
				return checkloadstat(stat);
			if ((stat = IO_read_uint2(&fontstyle, stream)) != IO_NORMAL)
				return checkloadstat(stat);
            OXTAutoStringRef t_fontname;
            if (!OXTStringCreateWithCString(*fontname, &t_fontname))
                return checkloadstat(IO_ERROR);
			setfontattrs(*t_fontname, fontsize, fontstyle);
		}
	}
	else if (parent && (parent -> m_font_flags & FF_HAS_UNICODE_TAG) != 0)
		m_font_flags |= FF_HAS_UNICODE_TAG;
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	if (flags & F_SCRIPT)
	{
		OXTAutoStringRef t_script;
		if ((stat = IO_read_stringref_new(&t_script, stream, version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
			return checkloadstat(stat);
        
        // SN-2014-11-07: [[ Bug 13957 ]] It's possible to get a NULL script but having the
        //  F_SCRIPT flag. Unset the flag in case it's needed
        if (*t_script == nil)
            flags &= ~F_SCRIPT;
        else
            setscript(*t_script);
		getstack() -> securescript(this);
	}

	if ((stat = IO_read_uint2(&dflags, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint2(&ncolors, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if (ncolors > 0)
	{
		colors = new (nothrow) OXTColor[ncolors];
		colornames = new (nothrow) OXTStringRef[ncolors];
		if (colors == nil || colornames == nil)
		{
			delete[] colors;
			colors = nil;
			delete[] colornames;
			colornames = nil;
			ncolors = 0;
			OXTErrorThrowOutOfMemory();
			return checkloadstat(IO_ERROR);
		}
		for (i = 0 ; i < ncolors ; i++)
		{
			if ((stat = IO_read_mccolor(colors[i], stream)) != IO_NORMAL)
				break;
			// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
			if ((stat = IO_read_stringref_new(colornames[i], stream, version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
				break;
			if (OXTStringIsEmpty(colornames[i]))
			{
				OXTValueRelease(colornames[i]);
				colornames[i] = nil;
			}
		}
		if (stat != IO_NORMAL)
		{
			while (i < ncolors)
				colornames[i++] = nil;
			return checkloadstat(stat);
		}
	}
	if ((stat = IO_read_uint2(&npatterns, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	uint2 addflags = npatterns & 0xFFF0;
	npatterns &= 0x0F;
	if (npatterns > 0)
	{
		OXTMust(OXTMemoryNewArray(npatterns, patterns));
		for (i = 0 ; i < npatterns ; i++)
			if ((stat = IO_read_uint4(&patterns[i].id, stream)) != IO_NORMAL)
				return checkloadstat(stat);
	}
	dropmissingcolors();
	if ((stat = IO_read_int2(&rect.x, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_int2(&rect.y, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint2(&rect.width, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	if ((stat = IO_read_uint2(&rect.height, stream)) != IO_NORMAL)
		return checkloadstat(stat);
	// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv < 7000, then we have just the unnamed
	//   propset here.
	if (version < kOXTStackFileFormatVersion_7_0 && addflags & AF_CUSTOM_PROPS)
		if ((stat = loadunnamedpropset_legacy(stream)) != IO_NORMAL)
			return checkloadstat(stat);
	if (addflags & AF_BORDER_WIDTH)
		if ((stat = IO_read_uint1(&borderwidth, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	if (addflags & AF_SHADOW_OFFSET)
		if ((stat = IO_read_int1(&shadowoffset, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	if (addflags & AF_TOOL_TIP)
	{
		// MW-2012-03-09: [[ StackFile5500 ]] If the version is 5.5 and above, then
		//   the tooltip will be encoded in UTF-8 so we must convert if file format
		//   is older.
		// MW-2012-03-13: [[ UnicodeToolTip ]] If the file format is older than 5.5
		//   then convert native to utf-8.
		if (version < kOXTStackFileFormatVersion_5_5)
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] This code path is only hit if sfv < 5500
			//   so leave as legacy.
			// Read the tooltip, as encoded in its native format
			if ((stat = IO_read_stringref_legacy(tooltip, stream, false)) != IO_NORMAL)
				return checkloadstat(stat);
		}
		else if (version < kOXTStackFileFormatVersion_7_0)
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] Special-case 5.5 format, read in as UTF-8
			//   formatted.
			// The tooltip should be written out encoded in UTF-8 (not UTF-16)
			if ((stat = IO_read_stringref_legacy_utf8(tooltip, stream)) != IO_NORMAL)
				return checkloadstat(stat);
		}
		else
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] sfv >= 7000 so unicode.
			if ((stat = IO_read_stringref_new(tooltip, stream, true)) != IO_NORMAL)
				return checkloadstat(stat);
		}
	}
	if (addflags & AF_ALT_ID)
		if ((stat = IO_read_uint2(&altid, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	if (addflags & AF_INK)
		if ((stat = IO_read_uint1(&ink, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	if (addflags & AF_CANT_SELECT)
		extraflags |= EF_CANT_SELECT;
	if (addflags & AF_NO_FOCUS_BORDER)
		extraflags |= EF_NO_FOCUS_BORDER;
	if (addflags & AF_EXTENDED)
	{
		uint4 t_length;
		stat = IO_read_uint4(&t_length, stream);
		if (stat == IO_NORMAL)
		{
			// The jiggery pokery with length here is to do with oddities surround OXTX
			// encryption. We decode with an extra byte at the end, but it won't have
			// been encoded.
			// The upshot is that the inputstream is told about the full length, but
			// we pass t_length - 1 to extendedload (after adjusting for script). We
			// then verify we've read a nice NUL byte at the end.
			OXTAutoPointer<OXTObjectInputStream> t_stream;
            // SN-2014-03-27 [[ Bug 11993 ]] 7.0 file format doesn't put the nil byte needed for decryption
            // We need to provide the information to the ObjectInputStream
			OXTMust(OXTStackSecurityCreateObjectInputStream(stream, t_length, version >= kOXTStackFileFormatVersion_7_0, &t_stream));
			if (version < kOXTStackFileFormatVersion_7_0)
			{
				t_length -= 1;
				
				OXTAutoStringRef t_script_string;
				stat = checkloadstat(t_stream -> ReadTranslatedStringRef(&t_script_string));
				if (stat == IO_NORMAL)
				{
					// Adjust the remaining length based on the length of the string read
					if (OXTStringIsEmpty(*t_script_string))
						t_length -= 1;
					else
						t_length -= OXTStringGetLength(*t_script_string) + 1;

					setscript(*t_script_string);
					
					if (!OXTStringIsEmpty(*t_script_string))
						getstack() -> securescript(this);
				}
			}

			if (stat == IO_NORMAL && t_length > 0)
				stat = extendedload(**t_stream, version, t_length);

			// Read the implicit nul byte
			if (version < kOXTStackFileFormatVersion_7_0 && stat == IO_NORMAL)
			{
				uint1 t_byte;
				stat = checkloadstat(t_stream -> ReadU8(t_byte));
				if (stat == IO_NORMAL && t_byte != 0)
					stat = checkloadstat(IO_ERROR);
			}

			// Make sure we flush the rest of the (unknown) stream
			if (stat == IO_NORMAL)
				stat = checkloadstat(t_stream -> Flush());
		}
		
		if (stat != IO_NORMAL)
			return checkloadstat(stat);
	}
	else if (addflags & AF_LONG_SCRIPT)
	{
		OXTAutoStringRef t_script_string;
		// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		if ((stat = IO_read_stringref_new(&t_script_string, stream, version >= kOXTStackFileFormatVersion_7_0, 4)) != IO_NORMAL)
			return checkloadstat(stat);
		
		setscript(*t_script_string);
		
		getstack() -> securescript(this);
	}

	if (addflags & AF_BLEND_LEVEL)
		if ((stat = IO_read_uint1(&blendlevel, stream)) != IO_NORMAL)
			return checkloadstat(stat);

	// MW-2013-03-28: The restrictions byte is no longer relevant due to new
	//   licensing.
	if (version >= kOXTStackFileFormatVersion_2_7)
	{
		uint1 t_restrictions;
		if ((stat = IO_read_uint1(&t_restrictions, stream)) != IO_NORMAL)
			return checkloadstat(stat);
	}

	// MW-2012-02-19: [[ SplitTextAttrs ]] Now that we've read the extended props
	//   it is safe to process the font index.
	if (t_has_font_index)
	{
		// MW-2012-02-17: [[ LogFonts ]] If the object is not a stack then
		//   we can load the font attrs now (since we have a font-table).
		//   Otherwise we store the index, and the stack save method will
		//   resolve after the font table is loaded. (Note we leave F_FONT set
		//   in the stack case, so it knows to resolve later!).
		if (gettype() != CT_STACK)
		{
			flags &= ~F_FONT;
			loadfontattrs(t_font_index);
		}
		else
			s_last_font_index = t_font_index;
	}
	else
	{
		flags &= ~F_FONT;

		// OXT-Beyond: A damaged file can have the byte that says which of the
		//   font's settings are the object's own, and no font. It has none of
		//   its own then. The engine ended when it looked for one.
		if (m_font_attrs == nil)
			m_font_flags &= ~FF_HAS_ALL_FATTR;
	}

	return IO_NORMAL;
}

IO_stat OXTObject::save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version)
{
	IO_stat stat;
	uint2 i;
	bool t_extended;
	t_extended = p_version >= kOXTStackFileFormatVersion_2_7 && p_force_ext;

	// Check whether there are any custom properties with array values and if so, force extension
	if (p_version < kOXTStackFileFormatVersion_7_0 && hasarraypropsets_legacy())
		t_extended = true;

	// MW-2008-10-28: [[ ParentScripts ]] Make sure we mark this as extended if there
	//   is a non-NULL parentScript
	if (getparentscript() != NULL)
		t_extended = true;

	// MW-2009-08-24: [[ Bitmap Effects ]] If we are a control and we have bitmap effects
	//   then we are extended.
	// MW-2011-11-24: [[ LayerMode Save ]] If we are a control and have non-static layermode
	//   then we are extended.
	if (gettype() >= CT_GROUP)
		if (static_cast<OXTControl *>(this) -> getbitmapeffects() != NULL ||
			static_cast<OXTControl *>(this) -> layer_getmodehint() != kOXTLayerModeHintStatic)
			t_extended = true;

	// MW-2012-02-19: [[ SplitTextAttrs ]] If we need font flags, we need to be extended.
	if (needtosavefontflags(p_version))
		t_extended = true;

	// MW-2012-02-19: [[ SplitTextAttrs ]] Work out whether we need a font record.
	bool t_need_font;
	t_need_font = needtosavefontrecord(p_version);

	uint4 t_written_id;
	if (p_part != 0)
		t_written_id = 0;
	else
		t_written_id = obj_id;

	// If p_part != 0 it means we are saving a card or one specific control on a card.
	// In this case, we write the object id as 0, since it will be re-assigned when
	// reconstructed.
	//
	if ((stat = IO_write_uint4(t_written_id, stream)) != IO_NORMAL)
		return stat;
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	if ((stat = IO_write_nameref_new(getname(), stream, p_version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
		return stat;

	if (!OXTStringIsEmpty(_getscript()))
		flags |= F_SCRIPT;
	
	uint32_t t_old_flags;
	t_old_flags = flags;

	// MW-2012-02-19: [[ SplitTextAttrs ]] If we need a font record, then set the flag.
	if (t_need_font)
		flags |= F_FONT;

	uint2 addflags = npatterns;
	if (t_extended)
		addflags |= AF_EXTENDED;
	
	// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv < 7000 then we need to encode for
	//   long scripts, and put extended data after it.
	if (p_version < kOXTStackFileFormatVersion_7_0)
	{
		if ((flags & F_SCRIPT && OXTStringGetLength(_getscript()) >= MAXUINT2) || t_extended)
		{
			addflags |= AF_LONG_SCRIPT;
			flags &= ~F_SCRIPT;
		}
	}
	
	stat = IO_write_uint4(flags, stream);
	
	if (p_version < kOXTStackFileFormatVersion_7_0)
	{
		if (addflags & AF_LONG_SCRIPT && !OXTStringIsEmpty(_getscript()))
			flags |= F_SCRIPT;
	}
	
	flags = t_old_flags;

	if (stat != IO_NORMAL)
		return stat;

	// MW-2012-02-19: [[ SplitTextAttrs ]] Serialize a font record if we need to.
	if (t_need_font)
	{
		// MW-2012-02-17: [[ LogFonts ]] Delegate to 'savefontattrs()' to compute which
		//   fontindex the object should use.
		if ((stat = IO_write_uint2(savefontattrs(p_version), stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_uint2(fontheight, stream)) != IO_NORMAL)
			return stat;
	}
	
	// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
	if (flags & F_SCRIPT && !(addflags & AF_LONG_SCRIPT))
	{
        getstack() -> unsecurescript(this);
        stat = IO_write_stringref_new(_getscript(), stream, p_version >= kOXTStackFileFormatVersion_7_0);
		getstack() -> securescript(this);
		if (stat != IO_NORMAL)
			return stat;
	}
	
	if ((stat = IO_write_uint2(dflags, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(ncolors, stream)) != IO_NORMAL)
		return stat;
	for (i = 0 ; i < ncolors ; i++)
	{
		if ((stat = IO_write_mccolor(colors[i], stream)) != IO_NORMAL)
			return stat;
		// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		if ((stat = IO_write_stringref_new(colornames[i] != nil ? colornames[i] : kOXTEmptyString, stream, p_version >= kOXTStackFileFormatVersion_7_0)) != IO_NORMAL)
			return stat;
	}
	if (props != NULL)
		addflags |= AF_CUSTOM_PROPS;
	if (borderwidth != DEFAULT_BORDER)
		addflags |= AF_BORDER_WIDTH;
	if (shadowoffset != DEFAULT_SHADOW)
		addflags |= AF_SHADOW_OFFSET;
	if (!OXTStringIsEmpty(tooltip))
		addflags |= AF_TOOL_TIP;
	if (altid != 0)
		addflags |= AF_ALT_ID;
	if (ink != GXcopy)
		addflags |= AF_INK;

//---- New in 2.7
	if (p_version >= kOXTStackFileFormatVersion_2_7)
	{
		if (blendlevel != 100)
			addflags |= AF_BLEND_LEVEL;
	}
//----

	if (extraflags & EF_CANT_SELECT)
		addflags |= AF_CANT_SELECT;
	if (extraflags & EF_LINK_COLORS)
		addflags |= AF_LINK_COLORS;
	if (extraflags & EF_NO_FOCUS_BORDER)
		addflags |= AF_NO_FOCUS_BORDER;

	if ((stat = IO_write_uint2(addflags, stream)) != IO_NORMAL)
		return stat;
	for (i = 0 ; i < npatterns ; i++)
		if ((stat = IO_write_uint4(patterns[i].id, stream)) != IO_NORMAL)
			return stat;
	// MW-2012-02-22; [[ NoScrollSave ]] Adjust the rect by the current group offset.
	if ((stat = IO_write_int2(rect.x + OXTGroupSaveOffset::Get() . x, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_int2(rect.y + OXTGroupSaveOffset::Get() . y, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(rect.width, stream)) != IO_NORMAL)
		return stat;
	if ((stat = IO_write_uint2(rect.height, stream)) != IO_NORMAL)
		return stat;
	if (p_version < kOXTStackFileFormatVersion_7_0 && addflags & AF_CUSTOM_PROPS)
		if ((stat = saveunnamedpropset_legacy(stream)) != IO_NORMAL)
			return stat;
	if (addflags & AF_BORDER_WIDTH)
		if ((stat = IO_write_uint1(borderwidth, stream)) != IO_NORMAL)
			return stat;
	if (addflags & AF_SHADOW_OFFSET)
		if ((stat = IO_write_int1(shadowoffset, stream)) != IO_NORMAL)
			return stat;
	if (addflags & AF_TOOL_TIP)
	{
		// MW-2012-03-09: [[ StackFile5500 ]] If the version is 5.5 and above, then
		//   the tooltip will be encoded in UTF-8 so we must convert for earlier
		//   versions.
		// MW-2012-03-13: [[ UnicodeToolTip ]] If the file format is older than 5.5
		//   then convert utf-8 to native before saving.
		if (p_version < kOXTStackFileFormatVersion_5_5)
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] sfv < 5500, so native output.
            // Tooltip is encoded in the native format
            if ((stat = IO_write_stringref_legacy(tooltip, stream, false)) != IO_NORMAL)
				return stat;
		}
		else if (p_version < kOXTStackFileFormatVersion_7_0)
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] Special-case 5.5 format - uses UTF-8.
			// Tooltip is encoded as UTF-8
			if ((stat = IO_write_stringref_legacy_utf8(tooltip, stream)) != IO_NORMAL)
				return stat;
		}
		else
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] sfv >= 7000, so use unicode.
			if ((stat = IO_write_stringref_new(tooltip, stream, true)) != IO_NORMAL)
				return stat;
		}
	}
	if (addflags & AF_ALT_ID)
		if ((stat = IO_write_uint2(altid, stream)) != IO_NORMAL)
			return stat;

//---- New in 2.7
	uint1 t_converted_ink;
	if (p_version >= kOXTStackFileFormatVersion_2_7)
		t_converted_ink = ink;
	else
		t_converted_ink = ink >= 0x19 ? GXcopy : ink;
//----

	if (addflags & AF_INK)
		if ((stat = IO_write_uint1(t_converted_ink, stream)) != IO_NORMAL)
			return stat;

	// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv < 7000 then here we write
	//   longscript or script+extended. Otherwise we just write out the extended area.
	if (p_version < kOXTStackFileFormatVersion_7_0)
	{
		if (t_extended)
		{
			uint4 t_length_offset;

			t_length_offset = OXTS_tell(stream);

			stat = IO_write_uint4(t_length_offset, stream);

			if (stat == IO_NORMAL)
			{
				OXTAutoPointer<OXTObjectOutputStream> t_stream;
				OXTMust(OXTStackSecurityCreateObjectOutputStream(stream, &t_stream));
				getstack() -> unsecurescript(this);
				stat = t_stream -> WriteStringRefNew(_getscript(), false);
				getstack() -> securescript(this);
				if (stat == IO_NORMAL)
					stat = extendedsave(**t_stream, p_part, p_version);
				if (stat == IO_NORMAL)
					stat = t_stream -> Flush(true);
			}
			if (stat == IO_NORMAL)
				stat = IO_write_uint1(0, stream);
			if (stat == IO_NORMAL)
			{
				uint4 t_cur_offset;
				
				t_cur_offset = OXTS_tell(stream);

				uint4 t_length;
				t_length = OXTSwapInt32HostToNetwork(t_cur_offset - t_length_offset - 4);

				stat = OXTS_writeat(&t_length, sizeof(uint4), t_length_offset, stream);
			}
			if (stat != IO_NORMAL)
				return stat;
		}
		else if (addflags & AF_LONG_SCRIPT)
		{
			// MW-2013-11-19: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
			getstack() -> unsecurescript(this);
			stat = IO_write_stringref_new(_getscript(), stream, p_version >= kOXTStackFileFormatVersion_7_0, 4);
			getstack() -> securescript(this);
			if (stat != IO_NORMAL)
				return stat;
		}
	}
	else
    {
		if (t_extended)
		{
			uint4 t_length_offset;
			t_length_offset = OXTS_tell(stream);
			stat = IO_write_uint4(t_length_offset, stream);
			if (stat == IO_NORMAL)
			{
				OXTAutoPointer<OXTObjectOutputStream> t_stream;
				OXTMust(OXTStackSecurityCreateObjectOutputStream(stream, &t_stream));
				if (stat == IO_NORMAL)
					stat = extendedsave(**t_stream, p_part, p_version);
				if (stat == IO_NORMAL)
					stat = t_stream -> Flush(true);
			}
			if (stat == IO_NORMAL)
			{
				uint4 t_cur_offset;
				
				t_cur_offset = OXTS_tell(stream);
				
				uint4 t_length;
				t_length = OXTSwapInt32HostToNetwork(t_cur_offset - t_length_offset - 4);
				
				stat = OXTS_writeat(&t_length, sizeof(uint4), t_length_offset, stream);
			}
			if (stat != IO_NORMAL)
				return stat;
        }
	}

//---- New in 2.7
	if (p_version >= kOXTStackFileFormatVersion_2_7)
	{
		if (addflags & AF_BLEND_LEVEL)
			if ((stat = IO_write_uint1(blendlevel, stream)) != IO_NORMAL)
				return stat;

		// Write out the restrictions byte as if it were (old-style) Enterprise.
		// This ensures the stackfile can still be opened in older versions.
		uint1 t_restrictions;
		t_restrictions = 6;
		t_restrictions |= (~(uint4)t_restrictions) << 4;

		// Mix the restrictions byte into the form expected by older engines (otherwise
		// they will fail to load).
		uint4 x;
		x = t_restrictions | (t_restrictions << 8);
		x |= x << 16;
		x ^= (t_written_id | ((65535 - t_written_id) << 16)) ^ flags;
		t_restrictions = ((x >> 24) & 0x88) | (x & 0x60) | ((x & 0x1100) >> 8) | ((x & 0x060000) >> 16);
	
		if ((stat = IO_write_uint1(t_restrictions, stream)) != IO_NORMAL)
			return stat;
	}
//----

	return IO_NORMAL;
}

IO_stat OXTObject::defaultextendedload(OXTObjectInputStream& p_stream, uint32_t p_version, uint4 p_remaining)
{
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	if (p_remaining > 0)
	{
		uint4 t_flags, t_length, t_header_size;
		t_stat = checkloadstat(p_stream . ReadTag(t_flags, t_length, t_header_size));
		if (t_stat == IO_NORMAL)
			t_stat = checkloadstat(p_stream . Mark());
		if (t_stat == IO_NORMAL)
			t_stat = checkloadstat(p_stream . Skip(t_length));
		if (t_stat == IO_NORMAL)
			p_remaining -= t_length + t_header_size;
	}

	if (t_stat == IO_NORMAL)
		t_stat = OXTObject::extendedload(p_stream, p_version, p_remaining);

	return t_stat;
}

IO_stat OXTObject::defaultextendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	IO_stat t_stat;
	t_stat = checkloadstat(p_stream . WriteTag(0, 0));
	if (t_stat == IO_NORMAL)
		t_stat = OXTObject::extendedsave(p_stream, p_part, p_version);

	return t_stat;
}

IO_stat OXTObject::extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version)
{
	// First calculate the size of the array custom property data
	uint32_t t_prop_size;
	t_prop_size = 0;
	
	if (p_version < kOXTStackFileFormatVersion_7_0 &&
		!measurearraypropsets_legacy(t_prop_size))
		return IO_ERROR;

	// Calculate the tag to write out
	uint32_t t_flags;
	t_flags = 0;

	uint32_t t_size;
	t_size = 0;

	if (t_prop_size != 0)
	{
		t_flags |= OBJECT_EXTRA_ARRAYPROPS;

		// We append an additional '0' to the end of the list of props for termination.
		t_size += t_prop_size + 4;
	}

	if (getparentscript() != NULL)
	{
		t_flags |= OBJECT_EXTRA_PARENTSCRIPT;
		
		// Parent scripts are written out as:
		//   uint8 count
		//   uint8 index
		//   if (index & (1 << 7))
		//     uint32 id
		//     cstring stack
		//     cstring mainstack
        
        // in 5.5 format, the length of the string + 1 (for nul char) is written out,
        // whereas in 7.0 we write out the 32-bit length and then the string.
        
        // AL-2014-07-31: [[ Bug 13043 ]] It is possible for utf8 string length to be different
        // here from the char count of the string.
        // SN-2014-10-27: [[ Bug 13554 ]] String length calculation refactored
        t_size += 1 + 1 + 4
                + p_stream . MeasureStringRefNew(OXTNameGetString(getparentscript() -> GetObjectStack()), p_version >= kOXTStackFileFormatVersion_7_0)
                + p_stream . MeasureStringRefNew(kOXTEmptyString, p_version >= kOXTStackFileFormatVersion_7_0);
	}

	// MW-2009-09-24: Slight oversight on my part means that there is no record
	//   in place for 'control' only fields. There have never been any of these
	//   before until the addition of bitmap effects. Therefore we write them out
	//   in the object record.
	OXTBitmapEffects *t_bitmap_effects;
	t_bitmap_effects = gettype() >= CT_GROUP ? static_cast<OXTControl *>(this) -> getbitmapeffects() : NULL;
	if (t_bitmap_effects != NULL)
	{
		t_flags |= OBJECT_EXTRA_BITMAPEFFECTS;
		t_size += OXTBitmapEffectsWeigh(t_bitmap_effects);
	}

	// MW-2011-11-24: [[ LayerMode Save ]] If we are a control, and have a layerMode that
	//   is not static, we need an extra byte.
	if (gettype() >= CT_GROUP && static_cast<OXTControl *>(this) -> layer_getmodehint() != kOXTLayerModeHintStatic)
	{
		t_flags |= OBJECT_EXTRA_LAYERMODE;
		t_size += 1;
	}

	// MW-2012-02-19: [[ SplitTextAttrs ]] If we need to save the font flags, then make
	//   sure we include it in the tag flags.
	if (needtosavefontflags(p_version))
	{
		t_flags |= OBJECT_EXTRA_FONTFLAGS;
		t_size += 1;
	}
    
    // Do we need to saving theming information?
    OXTAutoStringRef t_theme_string;
    OXTAutoStringRef t_theme_type_string;
    if (m_theme != kOXTInterfaceThemeEmpty || m_theme_type != kOXTPlatformControlTypeGeneric)
    {
        t_flags |= OBJECT_EXTRA_THEME_INFO;
        
        // Calculate the size of the serialised data
        OXTExecContext ctxt;
        OXTExecValue t_value;
        
        OXTExecFormatEnum(ctxt, kOXTInterfaceThemeTypeInfo, m_theme, t_value);
        if (t_value.type != kOXTExecValueTypeStringRef)
            return IO_ERROR;
        t_size += p_stream.MeasureStringRefNew(t_value.stringref_value, p_version >= kOXTStackFileFormatVersion_7_0);
        t_theme_string.Give(t_value.stringref_value);
        
        OXTExecFormatEnum(ctxt, kOXTInterfaceThemeControlTypeTypeInfo, m_theme_type, t_value);
        if (t_value.type != kOXTExecValueTypeStringRef)
            return IO_ERROR;
        t_size += p_stream.MeasureStringRefNew(t_value.stringref_value, p_version >= kOXTStackFileFormatVersion_7_0);
        t_theme_type_string.Give(t_value.stringref_value);
    }

	// If the tag is of zero length, write nothing.
	if (t_size == 0)
		return IO_NORMAL;

	// Otherwise write out stuff
	IO_stat t_stat;
	t_stat = p_stream . WriteTag(t_flags, t_size);
	
	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_ARRAYPROPS) != 0)
		t_stat = savearraypropsets_legacy(p_stream);
	
	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_PARENTSCRIPT) != 0)
	{
		t_stat = p_stream . WriteU8(1);
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . WriteU8(128 + 0);
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . WriteU32(getparentscript() -> GetObjectId());
		// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . WriteNameRefNew(getparentscript() -> GetObjectStack(), p_version >= kOXTStackFileFormatVersion_7_0);
		// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . WriteStringRefNew(kOXTEmptyString, p_version >= kOXTStackFileFormatVersion_7_0); // was mainstack reference
	}

	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_BITMAPEFFECTS) != 0)
		t_stat = OXTBitmapEffectsPickle(t_bitmap_effects, p_stream);

	// MW-2011-11-24: [[ LayerMode Save ]] If we are a control, with non-static layerMode then
	//   write out the mode as a byte.
	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_LAYERMODE) != 0)
		t_stat = p_stream . WriteU8(static_cast<OXTControl *>(this) -> layer_getmodehint());

	// MW-2012-02-19: [[ SplitTextAttrs ]] If we have partial font settings, or are unicode with
	//   no font settings we need to write out font flags.
	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_FONTFLAGS) != 0)
	{
		// Write out the three persistent font flags.
		t_stat = p_stream . WriteU8(m_font_flags & (FF_HAS_ALL_FATTR));
	}
    
    if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_THEME_INFO))
    {
        // Write out the theme name and theming type
        t_stat = p_stream.WriteStringRefNew(*t_theme_string, p_version >= kOXTStackFileFormatVersion_7_0);
        if (t_stat == IO_NORMAL)
            t_stat = p_stream.WriteStringRefNew(*t_theme_type_string, p_version >= kOXTStackFileFormatVersion_7_0);
    }

	return t_stat;
}

IO_stat OXTObject::extendedload(OXTObjectInputStream& p_stream, uint32_t version, uint4 p_length)
{
	if (p_length == 0)
		return IO_NORMAL;

	IO_stat t_stat;

	uint32_t t_flags, t_length, t_header_length;
	t_stat = p_stream . ReadTag(t_flags, t_length, t_header_length);

	if (t_stat == IO_NORMAL)
		t_stat = p_stream . Mark();

	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_ARRAYPROPS) != 0)
		t_stat = loadarraypropsets_legacy(p_stream);

	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_PARENTSCRIPT) != 0)
	{
		uint8_t t_count;
		t_stat = p_stream . ReadU8(t_count);

		uint8_t t_index;
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . ReadU8(t_index);

		uint32_t t_id;
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . ReadU32(t_id);
		
		// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		OXTNewAutoNameRef t_stack;
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . ReadNameRefNew(&t_stack, version >= kOXTStackFileFormatVersion_7_0);
		
		// MW-2013-12-05: [[ UnicodeFileFormat ]] If sfv >= 7000, use unicode.
		// This is no longer used, but might remain in older stackfiles.
		OXTAutoStringRef t_mainstack;
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . ReadStringRefNew(&t_mainstack, version >= kOXTStackFileFormatVersion_7_0);

		if (t_stat == IO_NORMAL)
		{
            if (!setparentscript_onload(t_id, *t_stack))
            {
                t_stat = IO_ERROR;
            }
        }
	}
	
	// OXT-Beyond: Only a control has bitmap effects and a layerMode, and the
	//   engine writes them only for one (extendedsave). A damaged stack file
	//   can give them to a stack or a card, which this then wrote into as if
	//   it were a control: into a stack's list of substacks, which it then
	//   deleted through. Read them, as before, and keep them only for a
	//   control.
	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_BITMAPEFFECTS) != 0)
	{
		OXTBitmapEffectsRef t_effects;
		t_effects = NULL;
		t_stat = OXTBitmapEffectsUnpickle(t_effects, p_stream);
		if (t_stat == IO_NORMAL && gettype() >= CT_GROUP)
			static_cast<OXTControl *>(this) -> setbitmapeffects(t_effects);
		else
			OXTBitmapEffectsClear(t_effects);
	}
	
	// MW-2011-11-24: [[ LayerMode Save ]] If a layerMode byte is present then read it
	//   in.
	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_LAYERMODE) != 0)
	{
		uint8_t t_mode_hint;
		t_stat = p_stream . ReadU8(t_mode_hint);
		if (t_stat == IO_NORMAL && gettype() >= CT_GROUP)
			static_cast<OXTControl *>(this) -> layer_setmodehint((OXTLayerModeHint)t_mode_hint);
	}

	// MW-2012-02-19: [[ SplitTextAttrs ]] If a font-flag byte is present then
	//   load and apply to m_font_flags. Notice that we clear the existing flags
	//   as they may have been set as a result of detection of a F_FONT flag, but
	//   the presence of this record supercedes that.
	if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_FONTFLAGS) != 0)
	{
		uint8_t t_font_flags;
		t_stat = p_stream . ReadU8(t_font_flags);
		if (t_stat == IO_NORMAL)
			m_font_flags = (t_font_flags & ~FF_HAS_ALL_FATTR) | (t_font_flags & FF_HAS_ALL_FATTR);
	}

    if (t_stat == IO_NORMAL && (t_flags & OBJECT_EXTRA_THEME_INFO) != 0)
    {
        OXTAutoStringRef t_theme_string;
        OXTAutoStringRef t_theme_type_string;
        t_stat = p_stream.ReadStringRefNew(&t_theme_string, version >= kOXTStackFileFormatVersion_7_0);
        if (t_stat == IO_NORMAL)
            t_stat = p_stream.ReadStringRefNew(&t_theme_type_string, version >= kOXTStackFileFormatVersion_7_0);
        
        if (t_stat == IO_NORMAL)
        {
            // Parse the theme name and theme type
            OXTExecContext ctxt;
            OXTExecValue t_value;
            intenum_t t_result;
            t_value.type = kOXTExecValueTypeStringRef;
            
            t_value.stringref_value = OXTValueRetain(*t_theme_string);
            OXTExecParseEnum(ctxt, kOXTInterfaceThemeTypeInfo, t_value, t_result);
            if (ctxt.HasError())
            {
                t_result = kOXTInterfaceThemeEmpty;
                ctxt.IgnoreLastError();
            }
            m_theme = OXTInterfaceTheme(t_result);
            
            t_value.stringref_value = OXTValueRetain(*t_theme_type_string);
            OXTExecParseEnum(ctxt, kOXTInterfaceThemeControlTypeTypeInfo, t_value, t_result);
            if (ctxt.HasError())
            {
                t_result = kOXTPlatformControlTypeGeneric;
                ctxt.IgnoreLastError();
            }
            m_theme_type = OXTPlatformControlType(t_result);
        }
    }
    
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . Skip(t_length);

	return t_stat;
}

bool OXTObject::setparentscript_onload(uint32_t p_id, OXTNameRef p_stack)
{
    m_script . SetBehavior(OXTParentScript::Acquire(this, p_id, p_stack));
    if (m_script . GetBehavior() == NULL)
    {
        return false;
    }
    
    s_loaded_parent_script_reference = true;
    
    return true;
}

// MW-2008-10-28: [[ ParentScripts ]] This method attempts to resolve the
//   parentscript reference for this object (if any).
// MW-2013-05-30: [[ InheritedPscripts ]] This method returns false if there
//   was not enough memory to complete the resolution.
bool OXTObject::resolveparentscript(void)
{
	// If there is no parent script, just return.
	if (m_script . GetBehavior() == NULL)
		return true;

	// Get the underlying parent script object.
	OXTParentScript *t_script;
	t_script = m_script . GetBehavior() -> GetParent();

	// If the parent script is blocked, just return
	if (t_script -> IsBlocked())
		return true;

	// We have a parent script, so use OXTdispatcher to try and find the
	// stack.
	OXTStack *t_stack;
	t_stack = OXTObjectGetHost() -> FindStack(getstack(), t_script -> GetObjectStack());

	// Next search for the control we need.
	OXTObject *t_object;
	t_object = NULL;
	if (t_stack != NULL)
    {
        if (t_script -> GetObjectId() != 0)
            t_object = t_stack -> getcontrolid(CT_BUTTON, t_script -> GetObjectId(), true);
        else
            t_object = t_stack;
    }

	// If we found a control, resolve the parent script. Otherwise block it.
	if (t_object != NULL &&
        t_object != this)
	{
		// OXT-Beyond: (It is none if it has this one for its behavior itself)
		if (!t_script -> Resolve(t_object))
		{
			t_script -> Block();
			return true;
		}

		// MW-2015-05-30: [[ InheritedPscripts ]] Next we must ensure the
		//   existence of the inheritence hierarchy, so resolve the parentScript's
		//   parentScript.
		if (!t_object -> resolveparentscript())
			return false;

		// MW-2015-05-30: [[ InheritedPscripts ]] And then make sure it creates its
		//   super-use chain.
		if (!m_script . GetBehavior() -> Inherit())
			return false;
	}
	else
		t_script -> Block();

	return true;
}

// MW-2012-02-17: [[ LogFonts ]] Set the object's font attrs to the ones specified
//   by the given index.
void OXTObject::loadfontattrs(uint2 p_index)
{
	// Lookup the font attrs details in the logical font table.
	OXTNameRef t_textfont;
	uint2 t_textsize, t_textstyle;
	bool t_unicode;
	OXTLogicalFontTableLookup(p_index, t_textfont, t_textstyle, t_textsize, t_unicode);

	// If the font had a unicode tag, then mark the object as having one.
	if (t_unicode)
		m_font_flags |= FF_HAS_UNICODE_TAG;

	// If any of the attrs are not in the font flags, we clear them (size / style == 0
	// font = nil).
	if ((m_font_flags & FF_HAS_TEXTFONT) == 0)
		t_textfont = nil;
	if ((m_font_flags & FF_HAS_TEXTSTYLE) == 0)
		t_textstyle = 0;
	if ((m_font_flags & FF_HAS_TEXTSIZE) == 0)
		t_textsize = 0;

	// Configure the attrs.
	setfontattrs(FF_HAS_ALL_FATTR, t_textfont, t_textsize, t_textstyle);
}

// MW-2012-02-17: [[ LogFonts ]] Compute the index to be saved into the stackfile
//   based on the object's font attrs.
uint2 OXTObject::savefontattrs(uint32_t p_version)
{
	// Fetch the object's font attrs. This ensures appropriate inherited values are
	// used when an object has unicode and so a font needs to be synthesized.
	OXTNameRef t_textfont;
	uint2 t_textsize, t_textstyle;
	getfontattsnew(t_textfont, t_textsize, t_textstyle);

	// Now lookup the index for the given font attrs in the logical font table.
	return OXTLogicalFontTableMap(t_textfont, t_textstyle, t_textsize, savesasunicode(p_version));
}

// MW-2012-02-19: [[ SplitTextAttrs ]] This method returns true if the fontflags
//   extended record is needed. We only need this if we are going to generate a
//   font record to serialize, and the object has partial (or no) font attrs set.
bool OXTObject::needtosavefontflags(uint32_t p_version)
{
	return needtosavefontrecord(p_version) && (m_font_flags & FF_HAS_ALL_FATTR) != FF_HAS_ALL_FATTR;
}

// MW-2012-02-19: [[ SplitTextAttrs ]] This method returns true if a font record
//   is needed when saving. This occurs if any of the font attr are set, the
//   object is marked as unicode or the object has a fontheight.
// MW-2012-03-13: [[ Bug 10083 ]] Also need to save record if parent unicodeness
//   is different from ours.
bool OXTObject::needtosavefontrecord(uint32_t p_version)
{
	bool t_unicode;
	t_unicode = savesasunicode(p_version);
	return hasfontattrs() || t_unicode || fontheight != 0 || (parent && parent -> savesasunicode(p_version) != t_unicode);
}

struct OXTRequiredStackFileVersionVisitor : public OXTObjectVisitor
{
	uint32_t required_version;
	
	bool OnStack(OXTStack *p_stack)
	{
		OXTStack *t_substacks = p_stack->getsubstacks();
		
		if (t_substacks != nil)
		{
			/* Check minimum version required for substacks */
			OXTStack *t_stack = t_substacks;
			do
			{
				if (!t_stack->visit(kOXTObjectVisitorRecursive, 0, this))
					return false;
				t_stack = t_stack->next();
			}
			while (t_stack != t_substacks);
		}

		return OnObject(p_stack);
	}
	
	bool OnObject(OXTObject *p_object)
	{
		required_version = OXTMax(required_version, p_object->getminimumstackfileversion());
		
		// keep looking if current required version is less than the maximum
		return required_version < kOXTStackFileFormatCurrentVersion;
	}
	
	// make sure blocks and paragraphs are checked
	bool OnParagraph(OXTParagraph *p_paragraph)
	{
		required_version = OXTMax(required_version, p_paragraph->getminimumstackfileversion());
		
		// keep looking if current required version is less than the maximum
		return required_version < kOXTStackFileFormatCurrentVersion;
	}
	
	bool OnBlock(OXTBlock *p_block)
	{
		required_version = OXTMax(required_version, p_block->getminimumstackfileversion());
		
		// keep looking if current required version is less than the maximum
		return required_version < kOXTStackFileFormatCurrentVersion;
	}
};

uint32_t OXTObject::geteffectiveminimumstackfileversion(void)
{
	OXTRequiredStackFileVersionVisitor t_visitor;
	t_visitor.required_version = kOXTStackFileFormatMinimumExportVersion;
	visit(kOXTObjectVisitorRecursive, 0, &t_visitor);
	return t_visitor.required_version;
}

uint32_t OXTObject::getminimumstackfileversion(void)
{
	// Default minimum stack file version
	return kOXTStackFileFormatMinimumExportVersion;
}

// OXT-Beyond: The blocks that are written are not always the ones that are
//   here. While the field is shown each of its lines is broken between two
//   blocks, and save() first joins the ones that look the same. So a line of
//   32,775 characters was in blocks that the two bytes of the 7.0 format can
//   say, was saved in that format as one block that they can't, and was cut to
//   its first 7 characters. The blocks are looked at here as save() joins them.
uint32_t OXTParagraph::getminimumstackfileversion(void)
{
	if (blocks == nil)
		return kOXTStackFileFormatMinimumExportVersion;

	OXTBlock *t_block;
	t_block = blocks;
	do
	{
		findex_t t_size;
		t_size = t_block -> GetLength();

		OXTBlock *t_next;
		t_next = t_block -> next();
		while (t_next != blocks && t_block -> sameatts(t_next, false))
		{
			t_size += t_next -> GetLength();
			t_next = t_next -> next();
		}

		// The text is always unicode when saved as version 7.0 or later, and
		// where a block starts is asked of each of them (see below).
		if (uint32_t(t_size) * sizeof(unichar_t) > UINT16_MAX)
			return kOXTStackFileFormatVersion_8_1;

		t_block = t_next;
	}
	while (t_block != blocks);

	return kOXTStackFileFormatMinimumExportVersion;
}

// IM-2016-07-06: [[ Bug 17690 ]] Test if block sizes or offsets require 32bit
//   values to store (stack file format v8.1).
uint32_t OXTBlock::getminimumstackfileversion(void)
{
	// paragraph text is always unicode when saving as version 7.0 or greater.
	//    since we can't know which version will be used at this point, the
	//    best we can do is assume unicode text.
	uint32_t t_index_size;
	t_index_size = sizeof(unichar_t);
	
	if (m_index * t_index_size > UINT16_MAX || m_size * t_index_size > UINT16_MAX)
		return kOXTStackFileFormatVersion_8_1;
	else
		return kOXTStackFileFormatMinimumExportVersion;
}

////////////////////////////////////////////////////////////////////////////////

IO_stat OXTObjectPropertySet::loadprops_new(IO_handle p_stream)
{
    OXTAutoArrayRef t_new_props;

    if (IO_read_valueref_new((OXTValueRef&)t_new_props, p_stream) != IO_NORMAL)
		return IO_ERROR;
    // OXT-Beyond: The engine writes a set as an array (saveprops_new). In a
    //   damaged stack file it can be any value, which was then copied as if
    //   it were an array (a crash in __OXTArrayCreateIndirect).
    if (OXTValueGetTypeCode(*t_new_props) != kOXTValueTypeCodeArray)
        return IO_ERROR;
    if (!t_new_props.MakeMutable())
        return IO_ERROR;
    m_props.Give(t_new_props.Take());

	return IO_NORMAL;
}

IO_stat OXTObjectPropertySet::saveprops_new(IO_handle p_stream) const
{
	return IO_write_valueref_new(fetch_nocopy(), p_stream);
}

//////////

bool OXTObjectPropertySet::measure_legacy(bool p_nested_only, uint32_t& r_size) const
{
	return OXTArrayMeasureForStreamLegacy(fetch_nocopy(), p_nested_only, r_size);
}

bool OXTObjectPropertySet::isnested_legacy(void) const
{
	return OXTArrayIsNestedLegacy(fetch_nocopy());
}

IO_stat OXTObjectPropertySet::loadprops_legacy(IO_handle p_stream)
{
    OXTAutoArrayRef t_props = fetch_ensure();
    if (!t_props.IsSet())
        return IO_ERROR;

    IO_stat t_status = OXTArrayLoadFromHandleLegacy(*t_props, p_stream);
    return t_status;
}

IO_stat OXTObjectPropertySet::loadarrayprops_legacy(OXTObjectInputStream& p_stream)
{
    OXTAutoArrayRef t_props = fetch_ensure();
    if (!t_props.IsSet())
        return IO_ERROR;

    IO_stat t_status = OXTArrayLoadFromStreamLegacy(*t_props, p_stream);
    return t_status;
}

IO_stat OXTObjectPropertySet::saveprops_legacy(IO_handle p_stream) const
{
	return OXTArraySaveToHandleLegacy(fetch_nocopy(), p_stream);
}

IO_stat OXTObjectPropertySet::savearrayprops_legacy(OXTObjectOutputStream& p_stream) const
{
	return OXTArraySaveToStreamLegacy(fetch_nocopy(), true, p_stream);
}

IO_stat OXTObject::savepropsets(IO_handle stream, uint32_t p_version)
{
	if (p_version < kOXTStackFileFormatVersion_7_0)
		return savepropsets_legacy(stream);
	
	// MW-2013-12-05: [[ UnicodeFileFormat ]] Emit all the propsets in
	//   OT_CUSTOM - name - array
	// format.
	IO_stat stat;
	OXTObjectPropertySet *p = props;
	while (p != NULL)
	{
		if ((stat = IO_write_uint1(OT_CUSTOM, stream)) != IO_NORMAL)
			return stat;
		if ((stat = IO_write_nameref_new(p->getname(), stream, true)) != IO_NORMAL)
			return stat;
		if ((stat = p->saveprops_new(stream)) != IO_NORMAL)
			return stat;
		p = p->getnext();
	}
	return IO_NORMAL;
}

IO_stat OXTObject::loadpropsets(IO_handle stream, uint32_t version)
{
	if (version < kOXTStackFileFormatVersion_7_0)
		return loadpropsets_legacy(stream);
	
	// MW-2013-12-05: [[ UnicodeFileFormat ]] Read all the propsets in
	//   OT_CUSTOM - name - array
	// format.
	OXTObjectPropertySet *p = props;
	IO_stat stat;
	while (True)
	{
		uint1 type;
		if ((stat = IO_read_uint1(&type, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if (type == OT_CUSTOM)
		{
			OXTNewAutoNameRef pname;
			if ((stat = IO_read_nameref_new(&pname, stream, true)) != IO_NORMAL)
				return checkloadstat(stat);
			
			OXTObjectPropertySet *v = nullptr;
			if (!OXTMemoryHasRoom() || !OXTObjectPropertySet::createwithname(*pname, v))
				return checkloadstat(IO_ERROR);
			if (p != nil)
			{
				p->setnext(v);
				p = p->getnext();
			}
			else
				props = p = v;

			if ((stat = p->loadprops_new(stream)) != IO_NORMAL)
				return checkloadstat(stat);
		}
		else
		{
			OXTS_seek_cur(stream, -1);
			break;
		}
	}
	return IO_NORMAL;
}

bool OXTObject::hasarraypropsets_legacy(void)
{
	OXTObjectPropertySet *t_prop;
	t_prop = props;
	while(t_prop != NULL)
	{
		if (t_prop -> isnested_legacy())
			return true;
		t_prop = t_prop -> getnext();
	}
	return false;
}

bool OXTObject::measurearraypropsets_legacy(uint32_t& r_size)
{
	uint32_t t_prop_size;
	t_prop_size = 0;

	OXTObjectPropertySet *t_prop;
	t_prop = props;
	while(t_prop != NULL)
	{
		// Although we only want nested arrays, measure returns 0 in size for these
		// if we pass true for p_nested_array.
		uint32_t t_size;
		if (!t_prop -> measure_legacy(true, t_size))
			return false;
		if (t_size != 0)
			t_prop_size += t_size + 4;

		t_prop = t_prop -> getnext();
	}

	r_size = t_prop_size;
	return true;
}

IO_stat OXTObject::loadunnamedpropset_legacy(IO_handle stream)
{
	IO_stat stat;
	// OXT-Beyond: when there was no memory for the set, this went on with a
	//   nil one.
	if (props == NULL &&
		!OXTObjectPropertySet::createwithname(kOXTEmptyName, props))
		return IO_ERROR;
	if ((stat = props->loadprops_legacy(stream)) != IO_NORMAL)
		return stat;
	return stat;
}

IO_stat OXTObject::loadpropsets_legacy(IO_handle stream)
{
	OXTObjectPropertySet *p = props;
	IO_stat stat;

	while (True)
	{
		uint1 type;
		if ((stat = IO_read_uint1(&type, stream)) != IO_NORMAL)
			return checkloadstat(stat);
		if (type == OT_CUSTOM)
		{
			OXTNewAutoNameRef pname;
			if ((stat = IO_read_nameref_new(&pname, stream, false)) != IO_NORMAL)
				return checkloadstat(stat);

			// OXT-Beyond: The engine writes named sets only after the no-name
			//   set, which is always first, so p is never nil here in a stack
			//   file it wrote. In a damaged one it can be: make that no-name
			//   set first, as loadunnamedpropset_legacy does, rather than go
			//   on through nil.
			if (p == nil)
			{
				if (!OXTObjectPropertySet::createwithname(kOXTEmptyName, props))
					return checkloadstat(IO_ERROR);
				p = props;
			}

			// If there is already a next pset, then it means its had array values loaded.
			// Thus we just advance and update the name.
			if (p -> getnext() != NULL)
			{
				p = p -> getnext();
				p -> changename_nocopy(pname . Take());
			}
			else
			{
				// OXT-Beyond: when there was no memory for the set, this went
				//   on with a nil one.
				OXTObjectPropertySet *v = nullptr;
				if (!OXTMemoryHasRoom() || !OXTObjectPropertySet::createwithname(*pname, v))
					return checkloadstat(IO_ERROR);
				p->setnext(v);
				p = p->getnext();
			}

			if ((stat = p->loadprops_legacy(stream)) != IO_NORMAL)
				return checkloadstat(stat);
		}
		else
		{
			OXTS_seek_cur(stream, -1);
			break;
		}
	}
	return IO_NORMAL;
}

IO_stat OXTObject::loadarraypropsets_legacy(OXTObjectInputStream& p_stream)
{
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	// Note that props is always non-empty if we get here since we will have already loaded the
	// root custom properties.
	// OXT-Beyond: ... in a stack file the engine wrote. In a damaged one the
	//   object may not have said it has custom properties, and props is nil
	//   (an assertion, which release builds leave out, was all that stood
	//   in the way): make the no-name set that the legacy format always has
	//   first, as loadunnamedpropset_legacy does.
	if (props == nil && !OXTObjectPropertySet::createwithname(kOXTEmptyName, props))
		return checkloadstat(IO_ERROR);

	OXTObjectPropertySet *t_prop;
	t_prop = props;

	uint32_t t_index;
	t_index = 1;
	while(t_stat == IO_NORMAL)
	{
		// First compute the index of the first prop we want to load into.
		// 
		// OXT-Beyond: 0 if the read fails, so the loop ends with its error (a
		//   failed read left it unset).
		uint32_t t_new_index = 0;
		t_stat = p_stream . ReadU32(t_new_index);
		if (t_new_index == 0)
			break;

		// OXT-Beyond: Each set up to t_new_index is made here, empty, for a
		//   named set later in the object to name, and each of those takes
		//   at least a byte of the file. So an index further on than the
		//   file has bytes left is damage: refuse it, rather than make empty
		//   sets (up to four billion) until memory runs out.
		if (t_stat == IO_NORMAL && t_new_index > t_index &&
			t_new_index - t_index > p_stream . GetFileRemaining())
			t_stat = IO_ERROR;

		if (t_stat == IO_NORMAL)
		{
			// Iterate forward in the props list creating them as we go.
			while(t_index < t_new_index)
			{
				if (t_prop -> getnext() != NULL)
				{
					t_prop = t_prop -> getnext();
					continue;
				}

				// OXT-Beyond: when there was no memory for the set, this went
				//   on with a nil one.
				OXTObjectPropertySet *t_new_prop = nullptr;
				if (!OXTObjectPropertySet::createwithname(kOXTEmptyName, t_new_prop))
				{
					t_stat = IO_ERROR;
					break;
				}
				t_prop -> setnext(t_new_prop);

				t_prop = t_new_prop;
				t_index += 1;
			}

			// We now have our prop to load into - so we do so :o)
			if (t_stat == IO_NORMAL)
				t_stat = t_prop -> loadarrayprops_legacy(p_stream);
		}
	}

	return checkloadstat(t_stat);
}

IO_stat OXTObject::saveunnamedpropset_legacy(IO_handle stream)
{
	OXTObjectPropertySet *p = props;
	while (p != NULL && !p->hasname(kOXTEmptyName))
		p = p->getnext();

	// OXT-Beyond: The object of a damaged file can have named sets and not the
	//   one with no name, which is always written: an empty one is then, as
	//   the loader makes one. This went past the last set, and the engine ended.
	OXTAutoPointer<OXTObjectPropertySet> t_none;
	if (p == NULL)
	{
		if (!OXTObjectPropertySet::createwithname(kOXTEmptyName, &t_none))
			return IO_ERROR;
		p = *t_none;
	}
	return p->saveprops_legacy(stream);
}

IO_stat OXTObject::savepropsets_legacy(IO_handle stream)
{
	IO_stat stat;
	OXTObjectPropertySet *p = props;
	while (p != NULL)
	{
		if (!p -> hasname(kOXTEmptyName))
		{
			if ((stat = IO_write_uint1(OT_CUSTOM, stream)) != IO_NORMAL)
				return stat;
			if ((stat = IO_write_nameref_new(p->getname(), stream, false)) != IO_NORMAL)
				return stat;
			if ((stat = p->saveprops_legacy(stream)) != IO_NORMAL)
				return stat;
		}
		p = p->getnext();
	}
	return IO_NORMAL;
}

IO_stat OXTObject::savearraypropsets_legacy(OXTObjectOutputStream& p_stream)
{
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	// Start the prop index at one - this is because the first custom property set
	// is the no-name one and it is always created.
	OXTObjectPropertySet *t_prop;
	uint32_t t_prop_index;
	t_prop_index = 1;

	// Store the no-name custom property first
	for(t_prop = props; t_prop != NULL; t_prop = t_prop -> getnext())
		if (t_prop -> hasname(kOXTEmptyName))
		{
			if (t_prop -> isnested_legacy())
			{
				t_stat = p_stream . WriteU32(t_prop_index);
				if (t_stat == IO_NORMAL)
					t_stat = t_prop -> savearrayprops_legacy(p_stream);
			}
			break;
		}
	
	// Now, iterate through the rest, ignoring the no-name custom prop.
	t_prop = props;
	while(t_prop != NULL && t_stat == IO_NORMAL)
	{
		if (!t_prop -> hasname(kOXTEmptyName) != 0)
		{
			t_prop_index += 1;
			if (t_prop -> isnested_legacy())
			{
				t_stat = p_stream . WriteU32(t_prop_index);
				if (t_stat == IO_NORMAL)
					t_stat = t_prop -> savearrayprops_legacy(p_stream);
			}
		}
		
		t_prop = t_prop -> getnext();
	}

	if (t_stat == IO_NORMAL)
		t_stat = p_stream . WriteU32(0);

	return t_stat;
}
