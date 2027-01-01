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
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "uidc.h"
#include "field.h"
#include "paragraf.h"
#include "cdata.h"
#include "oxterror.h"

#include "util.h"
#include "OXTBlock.h"
#include "line.h"
#include "scriptresult.h"
#include "text.h"
#include "osspec.h"

#include "variable.h"
#include "exec-interface.h"

////////////////////////////////////////////////////////////////////////////////

// Context structure for computing paragraph numbering: for each depth, the style of
// the numbered list that the next paragraph can go on with (if any), and the number
// of its last paragraph.
struct paragraph_numbering_t
{
	uint8_t list_styles[16];
	uint32_t list_indices[16];
};

// This method updates the numbering context for a paragraph with the given style
// and depth, returning its number or 0 if it has none.
// OXT-Beyond: the numbers are those that the field shows, which counts them its own
//   way (OXTParagraph::computelistindex). A list went on here where the field begins a
//   new one: after a bullet, and after a paragraph with no list, if one deeper or
//   without numbers came before that (inherited from LiveCode).
static uint32_t compute_paragraph_number(paragraph_numbering_t& ctxt, uint32_t p_list_style, uint32_t p_list_depth, uint32_t p_list_index)
{
	// If the paragraph doesn't have a listStyle, then it terminates any current
	// lists.
	if (p_list_style == kOXTParagraphListStyleNone)
	{
		memset(ctxt . list_styles, 0, sizeof(ctxt . list_styles));
		return 0;
	}

	// Terminate any lists whose depth is greater than the current paragraph.
	for (uint32_t i = p_list_depth + 1; i < sizeof(ctxt . list_styles); i++)
		ctxt . list_styles[i] = kOXTParagraphListStyleNone;

	// If the list is of 'skip' style, then it has no label, and the list at its depth
	// goes on after it.
	if (p_list_style == kOXTParagraphListStyleSkip)
		return 0;

	// If the list is non numbered, then it has no number (0), and ends one that is.
	if (p_list_style < kOXTParagraphListStyleNumeric)
	{
		ctxt . list_styles[p_list_depth] = kOXTParagraphListStyleNone;
		return 0;
	}

	// If the list style setting is different, we reset the numbering.
	if (ctxt . list_styles[p_list_depth] != p_list_style)
		ctxt . list_indices[p_list_depth] = 0;

	// Finally, the number of this paragraph is 1 + the previous one at this
	// depth if the index is 0, otherwise it is the index.
	ctxt . list_styles[p_list_depth] = p_list_style;
	if (p_list_index == 0)
		ctxt . list_indices[p_list_depth] += 1;
	else
		ctxt . list_indices[p_list_depth] = p_list_index;

	return ctxt . list_indices[p_list_depth];
}

// This method checks to see if two flattened character styles are the same.
static bool flattened_character_style_is_equal(OXTFieldCharacterStyle& left, OXTFieldCharacterStyle& right)
{
	if (left . text_color != right . text_color)
		return false;
	if (left . background_color != right . background_color)
		return false;
	if (left . link_text != right . link_text)
		return false;
	if (left . image_source != right . image_source)
		return false;
	if (left . metadata != right . metadata)
		return false;
	if (left . text_font != right . text_font)
		return false;
	if (left . text_style != right . text_style)
		return false;
	if (left . text_size != right . text_size)
		return false;
	if (left . text_shift != right . text_shift)
		return false;
	return true;
}

// This method is a wrapper around the main doexport function which resolves the appropriate field
// paragraphs first.
bool OXTField::doexport(OXTFieldExportFlags p_flags, uint32_t p_part_id, int32_t p_start_index, int32_t p_finish_index, OXTFieldExportCallback p_callback, void *p_context)
{
	return doexport(p_flags, resolveparagraphs(p_part_id), p_start_index, p_finish_index, p_callback, p_context);
}

// This method is the main work-horse of export. It iterates over the given paragraphs between start
// and finish, invoking the callback for each and every requested event.
bool OXTField::doexport(OXTFieldExportFlags p_flags, OXTParagraph *p_paragraphs, int32_t p_start_index, int32_t p_finish_index, OXTFieldExportCallback p_callback, void *p_context)
{
	// If the null range is requested, only export if there are attributes.
    bool t_empty_range;
    t_empty_range = p_start_index == p_finish_index;

	// Fetch the paragraphs
	OXTParagraph *t_paragraphs;
	t_paragraphs = p_paragraphs;

	// The first and last boundaries of the export.
	OXTParagraph *t_first_paragraph;
	findex_t t_first_offset, t_last_offset;
	t_first_offset = p_start_index;
	t_last_offset = p_finish_index;

	// Fetch the paragraph and offset for the first index.
	if (t_first_offset != 0)
		t_first_paragraph = indextoparagraph(t_paragraphs, t_first_offset, t_last_offset);
	else
		t_first_paragraph = t_paragraphs;
	
	// Make sure the indices are rounded to the nearest char.
	verifyindex(t_first_paragraph, t_first_offset, false);

	// If we are collecting paragraph styles and flattening then fetch the inherited
	// styles.
	OXTFieldParagraphStyle t_inherited_paragraph_style;
	if ((p_flags & kOXTFieldExportParagraphStyles) != 0 &&
		(p_flags & kOXTFieldExportFlattenStyles) != 0)
	{
		memset(&t_inherited_paragraph_style, 0, sizeof(OXTFieldParagraphStyle));
		t_inherited_paragraph_style . text_align = (getflags() & F_ALIGNMENT) >> F_ALIGNMENT_SHIFT;
		t_inherited_paragraph_style . vgrid = getflag(F_VGRID);
		t_inherited_paragraph_style . hgrid = getflag(F_HGRID);
		t_inherited_paragraph_style . dont_wrap = getflag(F_DONT_WRAP);
		t_inherited_paragraph_style . first_indent = indent;
		t_inherited_paragraph_style . tab_count = ntabs;
		t_inherited_paragraph_style . tabs = tabs;
		t_inherited_paragraph_style . tab_alignment_count = nalignments;
		t_inherited_paragraph_style . tab_alignments = alignments;
		t_inherited_paragraph_style . border_color = getcoloraspixel(DI_BORDER);
	}

	// If we are collecting character styles and flattening then fetch the inherited
	// styles.
	OXTFieldCharacterStyle t_inherited_character_style;
	if ((p_flags & kOXTFieldExportCharacterStyles) != 0 &&
		(p_flags & kOXTFieldExportFlattenStyles) != 0)
	{
		memset(&t_inherited_character_style, 0, sizeof(OXTFieldCharacterStyle));
		t_inherited_character_style . text_color = getcoloraspixel(DI_FORE);
		t_inherited_character_style . link_text = kOXTEmptyString;
		t_inherited_character_style . image_source = kOXTEmptyString;
		t_inherited_character_style . metadata = kOXTEmptyString;
		getfontattsnew(t_inherited_character_style . text_font, t_inherited_character_style . text_size, t_inherited_character_style . text_style);
	}

	// Initialize the event data.
	OXTFieldExportEventData t_data;
	t_data . m_text = nil;
	t_data . m_range = OXTRangeMake(0, 0);
	t_data . paragraph_number = 0;
	t_data . is_first_paragraph = true;
	t_data . is_last_paragraph = false;

	// Initialize the paragraph numbering data if needed - including computing the
	// number for the paragraph preceeding the first one (but only if offset == 0,
	// since we don't include paragraph styles with paragraphs starting away from
	// their beginning).
	paragraph_numbering_t t_numbering;
	if ((p_flags & kOXTFieldExportNumbering) != 0)
	{
		memset(&t_numbering, 0, sizeof(paragraph_numbering_t));

		// OXT-Beyond: the paragraph before the first one was left out, so the
		//   second line of a list on its own had the number 1.
		if (t_first_offset == 0)
			for(OXTParagraph *t_paragraph = t_paragraphs; t_paragraph != t_first_paragraph; t_paragraph = t_paragraph -> next())
				compute_paragraph_number(t_numbering, t_paragraph -> getliststyle(), t_paragraph -> getlistdepth(), t_paragraph -> getlistindex());
	}

    // Abort if this is the empty range and there are no paragraph attributes
    if (t_empty_range && !(t_first_paragraph->hasattrs()))
        return true;
    
	// Now loop through the paragraphs, starting at the one that has been
	// identified as the first.
	OXTParagraph *t_paragraph;
	t_paragraph = t_first_paragraph;
	for(;;)
	{
		t_data . is_last_paragraph = t_last_offset <= t_paragraph -> gettextlength() || t_paragraph -> next() == t_paragraphs;

		// Compute the numbering (if required).
		if ((p_flags & kOXTFieldExportNumbering) != 0 && t_first_offset == 0)
			t_data . paragraph_number = compute_paragraph_number(t_numbering, t_paragraph -> getliststyle(), t_paragraph -> getlistdepth(), t_paragraph -> getlistindex());

		// If we want to notify about paragraphs, do so.
		if ((p_flags & kOXTFieldExportParagraphs) != 0)
		{
			if ((p_flags & kOXTFieldExportParagraphStyles) != 0)
			{
				t_data . has_paragraph_style = false;

				// If we are flattening styles, then copy the inherited ones.
				if ((p_flags & kOXTFieldExportFlattenStyles) != 0)
					t_data . paragraph_style = t_inherited_paragraph_style;
				else
					memset(&t_data . paragraph_style, 0, sizeof(OXTFieldParagraphStyle));

				// MW-2013-02-21: [[ Bug 10685 ]] Originally the paragraph properties were only
				//   applied if the first offset is 0. This seems unreasonable so have adjusted.
				if ((p_flags & kOXTFieldExportParagraphStyles) != 0 && t_paragraph -> hasattrs())
				{
					t_data . has_paragraph_style = true;
					t_paragraph -> exportattrs(t_data . paragraph_style);
				}
			}
			
			// Reset the character styles to defaults so we know the inherited
			// char attrs at the begin paragraph event.
			if ((p_flags & kOXTFieldExportCharacterStyles) != 0)
			{
				t_data . has_character_style = false;
				
				if ((p_flags & kOXTFieldExportFlattenStyles) != 0)
					t_data . character_style = t_inherited_character_style;
				else
					memset(&t_data . character_style, 0, sizeof(OXTFieldCharacterStyle));
			}

			// Generate a paragraph begin event.
			if (!p_callback(p_context, kOXTFieldExportEventBeginParagraph, t_data))
				return false;
		}
		
		// Setup line processing (if possible).
		OXTLine *t_line;
		t_line = nil;
		if ((p_flags & kOXTFieldExportLines) != 0)
		{
			// Fetch the paragraph's lines.
			OXTLine *t_lines;
			t_lines = t_paragraph -> getlines();
			if (t_lines != nil)
			{
				// The line we start off with is the first one.
				t_line = t_lines;
				
				// Unless first offset is not 0, in which case we have to loop through
				// to find the line containing it.
				if (t_first_offset != 0)
					for(;;)
					{
						OXTBlock *t_first, *t_last;
						t_line -> getblocks(t_first, t_last);

						// If the last index in the block is after first offset, then this
						// must be the line.
						// OXT-Beyond: Or it is the last line. When the part begins where
						//   the paragraph's text ends ("the formattedText of char 6 to 8"
						//   of a field whose first line has 5), no line goes on behind
						//   first offset, and this went round and round.
						if (t_last -> GetOffset() + t_last -> GetLength() > t_first_offset ||
							t_line -> next() == t_lines)
							break;
							
						// MW-2013-09-02: [[ Bug 11144 ]] Make sure we advance to the next line,
						//   otherwise we just get an infinite loop.
						t_line = t_line -> next();
					}
			}
		}

		// If the paragraph has text, then we must process its blocks.
		bool t_last_block;
		if ((p_flags & kOXTFieldExportRuns) && !t_paragraph -> IsEmpty())
		{
			// Fetch the paragraph's blocks - if there are none, make sure we initialize
			// the paragraph using inittext().
			OXTBlock *t_blocks;
			t_blocks = t_paragraph -> getblocks();
			if (t_blocks == nil)
			{
				t_paragraph -> inittext();
				t_blocks = t_paragraph -> getblocks();
			}
			
			// Find the block containing the first index.
			OXTBlock *t_block;
			t_block = t_blocks;
			while(t_first_offset > t_block -> GetOffset() + t_block -> GetLength())
				t_block = t_block -> next();

			// Now loop through all the blocks, until we reach one containing
			// last offset (or the end of the list for the paragraph).
			bool t_last_block_on_line;
			t_last_block_on_line = false;
			for(;;)
			{
				// Skip any null blocks (as long as we are not on the last one).
				while(t_block -> next() != t_blocks && t_block -> GetLength() == 0)
					t_block = t_block -> next();

				// Work out how far the 'virtual' block (a sequence of blocks with the
				// same attrs - depending on export type).
				int32_t t_start, t_count;
				t_start = OXTMax(t_first_offset, t_block -> GetOffset());
				t_count = t_block -> GetOffset() + t_block -> GetLength() - t_start;
	
				// If we want run styles, then update the array.
				if (t_block -> GetLength() != 0 && (p_flags & kOXTFieldExportCharacterStyles) != 0)
				{
					t_data . has_character_style = false;

					// If this block is not the first in the paragraph, then reset the
					// attrs.
					if (t_start != 0)
					{
						// If we are flattening styles, then copy the inherited ones.
						if ((p_flags & kOXTFieldExportFlattenStyles) != 0)
							t_data . character_style = t_inherited_character_style;
						else
							memset(&t_data . character_style, 0, sizeof(OXTFieldCharacterStyle));
					}
					
					// If the block has attrs to apply, do so.
					if (t_block -> hasatts())
					{
						t_data . has_character_style = true;
						t_block -> exportattrs(t_data . character_style);
					}
				}
			
				// Notionally merge together blocks with the same attrs depending
				// on the export type.
				for(;;)
				{
					// Compute the next (non empty) block.
					OXTBlock *t_next_block;
					t_next_block = t_block -> next();
					while(t_next_block != t_blocks && t_next_block -> GetLength() == 0)
						t_next_block = t_next_block -> next();

					// Check to see if we are the last block: either the block
					// containing last_offset, or the block at the end of the list.
					if (t_last_offset <= t_block -> GetOffset() + t_block -> GetLength())
						t_last_block = true;
					else if (t_next_block == t_blocks)
						t_last_block = true;
					else
						t_last_block = false;

					// If we have a line, and this block is the last on the line, we
					// are done.
					if (t_line != nil)
					{
						OXTBlock *t_first, *t_last;
						t_line -> getblocks(t_first, t_last);

						// If this block is the last on the line, then set the flag
						// and move to the next line.
						if (t_block == t_last)
						{
							t_line = t_line -> next();
							t_last_block_on_line = true;
							break;
						}
					}
						
					// If we are the last block, there isn't a 'next block' to
					// compare with so we are done.
					if (t_last_block)
						break;

					// If the block is not of zero size, then compare its style.
					if (t_block -> GetLength() != 0)
					{
						// If we are processing with styles, then we need to compare all
						// the attrs; otherwise we just need check the unicode flag.
						if ((p_flags & kOXTFieldExportCharacterStyles) != 0)
						{
							// If the styles are being flattened, flatten the next block
							// and compare those.
							if ((p_flags & kOXTFieldExportFlattenStyles) != 0)
							{
								OXTFieldCharacterStyle t_next_block_style;
								t_next_block_style = t_inherited_character_style;
								t_next_block -> exportattrs(t_next_block_style);

								if (!flattened_character_style_is_equal(t_data . character_style, t_next_block_style))
									break;
							}
							else if (!t_block -> sameatts(t_next_block, true))
								break;
						}
						
						// The length of the run goes up to the end of the next block.
						t_count += t_next_block -> GetLength();
					}
					
					// Advance to the next (non-empty) block.
					t_block = t_next_block;
				}
			
				// Make sure we don't emit more than last offset allows.
				t_count = OXTMin(t_last_offset - t_start, t_count);
			
				// Emit the block.
				t_data . m_text = t_paragraph->GetInternalStringRef();
				t_data . m_range = OXTRangeMake(t_start, t_count);
				
				// If we are the last block on the line, trim any VTAB
				bool t_explicit_line_break;
				t_explicit_line_break = false;
				if (t_last_block_on_line && t_count > 0)
				{
					// MW-2012-03-16: [[ Bug ]] Only trim the end if we have an explicit line break.
					// TODO: TextIsExplicitLineBreak
					if (t_paragraph -> GetCodepointAtIndex(t_start + t_count - 1) == '\v')
						t_explicit_line_break = true, t_data . m_range . length -= 1;
				}
				
                OXTFieldExportEventType t_export_type;
                if (OXTStringIsNative(t_data . m_text))
                    t_export_type = kOXTFieldExportEventNativeRun;
                else
                    t_export_type = kOXTFieldExportEventUnicodeRun;
                
				if (!p_callback(p_context, t_export_type, t_data))
					return false;

				// If we just processed the last block on the line then emit a line break.
				// Note that we only emit a line break after the last block on a line if
				// it was explicit.
				if (t_last_block_on_line && (!t_last_block || t_explicit_line_break))
				{
					if (!p_callback(p_context, kOXTFieldExportEventLineBreak, t_data))
						return false;
					
					// We are no longer the last block on the line.
					t_last_block_on_line = false;
				}
				
				// If we just processed the last block, we are done.
				if (t_last_block)
					break;
				
				// Advance to the next block.
				t_block = t_block -> next();
			}
		}
		
		// Generate a paragraph end event.
		if ((p_flags & kOXTFieldExportParagraphs) != 0)
			if (!p_callback(p_context, kOXTFieldExportEventEndParagraph, t_data))
				return false;

		if (t_data . is_last_paragraph)
			break;
		
		// We are no longer the first paragraph.
		t_data . is_first_paragraph = false;

		// Update the first / last indices we want.
		t_first_offset = 0;
        t_last_offset -= t_paragraph -> gettextlengthcr();

		// Advance to the next paragraph.
		t_paragraph = t_paragraph -> next();
	}
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// This method calculates the size of the text content of the field when encoded
// as native.
static bool estimate_char_count(void *p_context, OXTFieldExportEventType p_event_type, const OXTFieldExportEventData& p_event_data)
{
	uint32_t& t_count = *(uint32_t *)p_context;
	
	// TODO: the kOXTFieldExportEvent{Unicode,Native}Run constants should be merged
	if (p_event_type == kOXTFieldExportEventUnicodeRun || p_event_type == kOXTFieldExportEventNativeRun)
		t_count += p_event_data . m_range . length;
	else if (p_event_type == kOXTFieldExportEventEndParagraph && !p_event_data . is_last_paragraph)
		t_count += 1;
		
	return true;
}

// This method extracts the text content of the field.
static bool export_text(void *p_context, OXTFieldExportEventType p_event_type, const OXTFieldExportEventData& p_event_data)
{
	OXTStringRef t_buffer = (OXTStringRef)p_context;
	
	if (p_event_type == kOXTFieldExportEventUnicodeRun || p_event_type == kOXTFieldExportEventNativeRun)
		/* UNCHECKED */ OXTStringAppendSubstring(t_buffer, p_event_data.m_text, p_event_data.m_range);
	else if (p_event_type == kOXTFieldExportEventEndParagraph && !p_event_data . is_last_paragraph)
		/* UNCHECKED */ OXTStringAppendChar(t_buffer, '\n');

	return true;
}

// This method appends a list label to the buffer.
static void append_list_label(OXTStringRef p_buffer, uint32_t p_list_depth, uint32_t p_list_style, uint32_t p_paragraph_number)
{
	static const char s_tabs[16] = "\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t";

	/* UNCHECKED */ OXTStringAppendFormat(p_buffer, "%.*s", p_list_depth, s_tabs);

	switch(p_list_style)
	{
	case kOXTParagraphListStyleDisc:
	case kOXTParagraphListStyleCircle:
	case kOXTParagraphListStyleSquare:
		{
			uint16_t t_bullet;
			t_bullet = OXTParagraph::getliststylebullet(p_list_style, true);
			/* UNCHECKED */ OXTStringAppendChar(p_buffer, t_bullet);
		}
		break;

	case kOXTParagraphListStyleNumeric:
	case kOXTParagraphListStyleUpperRoman:
	case kOXTParagraphListStyleLowerRoman:
	case kOXTParagraphListStyleUpperCase:
	case kOXTParagraphListStyleLowerCase:
	{
		char t_label_buffer[PG_MAX_INDEX_SIZE];
		const char *t_label_string;
		uint32_t t_label_length;
		OXTParagraph::formatliststyleindex(p_list_style, p_paragraph_number, t_label_buffer, t_label_string, t_label_length);
		// OXT-Beyond: the label is not at the start of the buffer when it has
		//   letters. What was there was taken, which nothing had set: mostly the
		//   label of the list before (inherited from LiveCode).
		/* UNCHECKED */ OXTStringAppendFormat(p_buffer, "%.*s", t_label_length, t_label_string);
	}
	break;

	default:
		break;
	}

	/* UNCHECKED */ OXTStringAppendChar(p_buffer, '\t');
}

// This method extracts the text content of the field including lists.
static bool export_plain_text(void *p_context, OXTFieldExportEventType p_event_type, const OXTFieldExportEventData& p_event_data)
{
	OXTStringRef t_buffer = (OXTStringRef)p_context;

	if (p_event_type == kOXTFieldExportEventBeginParagraph && p_event_data . paragraph_style . list_style != kOXTParagraphListStyleNone)
		append_list_label(t_buffer, p_event_data . paragraph_style . list_depth, p_event_data . paragraph_style . list_style, p_event_data . paragraph_number);
	else if (p_event_type == kOXTFieldExportEventUnicodeRun || p_event_type == kOXTFieldExportEventNativeRun)
		/* UNCHECKED */ OXTStringAppendSubstring(t_buffer, p_event_data.m_text, p_event_data.m_range);
	else if (p_event_type == kOXTFieldExportEventEndParagraph && !p_event_data . is_last_paragraph)
		/* UNCHECKED */ OXTStringAppendChar(t_buffer, '\n');

	return true;
}

static bool export_formatted_text(void *p_context, OXTFieldExportEventType p_event_type, const OXTFieldExportEventData& p_event_data)
{
	OXTStringRef t_buffer = (OXTStringRef)p_context;

	if (p_event_type == kOXTFieldExportEventBeginParagraph && p_event_data . paragraph_style . list_style != kOXTParagraphListStyleNone)
		append_list_label(t_buffer, p_event_data . paragraph_style . list_depth, p_event_data . paragraph_style . list_style, p_event_data . paragraph_number);
	else if (p_event_type == kOXTFieldExportEventUnicodeRun || p_event_type == kOXTFieldExportEventNativeRun)
		/* UNCHECKED */ OXTStringAppendSubstring(t_buffer, p_event_data.m_text, p_event_data.m_range);
	else if (p_event_type == kOXTFieldExportEventLineBreak)
	{
		static const char s_tabs[17] = "\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t";
		/* UNCHECKED */ OXTStringAppendChar(t_buffer, '\n');
		if (p_event_data . paragraph_style . list_style != kOXTParagraphListStyleNone)
			/* UNCHECKED */ OXTStringAppendFormat(t_buffer, "%.*s", p_event_data.paragraph_style.list_depth+1, s_tabs);
	}
	else if (p_event_type == kOXTFieldExportEventEndParagraph && !p_event_data . is_last_paragraph)
		/* UNCHECKED */ OXTStringAppendChar(t_buffer, '\n');

	return true;
}


// MW-2012-02-20: [[ FieldExport ]] This method exports the content of the
//   field as either native or unicode.

/* UNSAFE */ bool OXTField::exportastext(uint32_t p_part_id, int32_t p_start_index, int32_t p_finish_index, OXTStringRef& r_string)
{
	uint32_t t_char_count;
	t_char_count = 0;
	doexport(kOXTFieldExportParagraphs | kOXTFieldExportRuns, p_part_id, p_start_index, p_finish_index, estimate_char_count, &t_char_count);

	OXTStringRef t_buffer;
	/* UNCHECKED */ OXTStringCreateMutable(0, t_buffer);

	doexport(kOXTFieldExportParagraphs | kOXTFieldExportRuns, p_part_id, p_start_index, p_finish_index, export_text, t_buffer);
	
	/* UNCHECKED */ OXTStringCopyAndRelease(t_buffer, r_string);
	return true;
}

// MW-2012-02-20: [[ FieldExport ]] This method exports the content of the
//   field as either native or unicode including any list indices.

bool OXTField::exportasplaintext(OXTParagraph *p_paragraphs, int32_t p_start_index, int32_t p_finish_index, OXTStringRef& r_string)
{
	uint32_t t_char_count;
	t_char_count = 0;
	doexport(kOXTFieldExportParagraphs | kOXTFieldExportRuns, p_paragraphs, p_start_index, p_finish_index, estimate_char_count, &t_char_count);

	OXTStringRef t_buffer;
	/* UNCHECKED */ OXTStringCreateMutable(0, t_buffer);

	doexport(kOXTFieldExportParagraphs | kOXTFieldExportRuns | kOXTFieldExportParagraphStyles | kOXTFieldExportNumbering, p_paragraphs, p_start_index, p_finish_index, export_plain_text, t_buffer);

	/* UNCHECKED */ OXTStringCopyAndRelease(t_buffer, r_string);
	return true;
}

bool OXTField::exportasplaintext(uint32_t p_part_id, int32_t p_start_index, int32_t p_finish_index, OXTStringRef& r_string)
{
	return exportasplaintext(resolveparagraphs(p_part_id), p_start_index, p_finish_index, r_string);
}

// MW-2012-02-21: [[ FieldExport ]] This method exports the content of the
//   field as either native or unicode, including any list indices and implicit
//   line breaks.
bool OXTField::exportasformattedtext(uint32_t p_part_id, int32_t p_start_index, int32_t p_finish_index, OXTStringRef& r_string)
{
	uint32_t t_char_count;
	t_char_count = 0;
	doexport(kOXTFieldExportParagraphs | kOXTFieldExportRuns, p_part_id, p_start_index, p_finish_index, estimate_char_count, &t_char_count);

	OXTStringRef t_buffer;
	/* UNCHECKED */ OXTStringCreateMutable(0, t_buffer);

	doexport(kOXTFieldExportParagraphs | kOXTFieldExportLines | kOXTFieldExportRuns | kOXTFieldExportParagraphStyles | kOXTFieldExportNumbering, p_part_id, p_start_index, p_finish_index, export_formatted_text, t_buffer);

	/* UNCHECKED */ OXTStringCopyAndRelease(t_buffer, r_string);
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// MW-2012-03-05: [[ FieldImport ]] Creates a new paragraph at the end of the list
//   and gives it the given styling.
bool OXTField::importparagraph(OXTParagraph*& x_paragraphs, const OXTFieldParagraphStyle *p_style)
{
	OXTParagraph *t_new_paragraph;
	t_new_paragraph = new (nothrow) OXTParagraph;
    
    // SN-2014-04-25 [[ Bug 12177 ]] Importing HTML was creating parent-less paragraphs,
    // thus sometimes causing crashing when the parent was accessed - mainly when getfontattrs() was needed
    t_new_paragraph -> setparent(this);
    
    // AL-2014-05-28: [[ Bug 12515 ]] If inittext() is not called, the new paragraph
    //  can have nil blocks when it contains an image.
    t_new_paragraph -> inittext();
    
	if (p_style != nil)
		t_new_paragraph->importattrs(*p_style);

	if (x_paragraphs != nil)
		x_paragraphs -> prev() -> append(t_new_paragraph);
	else
		x_paragraphs = t_new_paragraph;
	
	return true;
}

// MW-2012-03-05: [[ FieldImport ]] Appends the given text to the end of the paragraph,
//   applying the specified style to it.
bool OXTField::importblock(OXTParagraph *p_paragraph, const OXTFieldCharacterStyle& p_style, const void *p_bytes, uint32_t p_byte_count, bool p_is_unicode)
{
	// Do nothing if there is nothing to import
	if (p_byte_count == 0)
		return true;
	
	// Give the text to the paragraph to create a new block
	OXTAutoStringRef t_text;
	/* UNCHECKED */ OXTStringCreateWithBytes((const char_t*)p_bytes, p_byte_count, p_is_unicode?kOXTStringEncodingUTF16:kOXTStringEncodingNative, false, &t_text);
	OXTBlock *t_block = p_paragraph->AppendText(*t_text);
	
	// Import the block attributes.
	t_block -> importattrs(p_style);
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTField::sethtml(uint4 parid, OXTValueRef data)
{
	if (state & CS_NO_FILE)
	{
		OXTScriptResultSet("can't set HTMLtext while images are loading");
		return ES_ERROR;
	}
	state |= CS_NO_FILE; // prevent interactions while downloading images
	// MW-2012-03-08: [[ FieldImport ]] Use the new htmlText importer.
	OXTParagraph *htmlpgptr = importhtmltext(data);
	setparagraphs(htmlpgptr, parid, false);
	state &= ~CS_NO_FILE;
	return ES_NORMAL;
}

Exec_stat OXTField::setrtf(uint4 parid, OXTStringRef data)
{
	state |= CS_NO_FILE; // prevent interactions while downloading images
	OXTParagraph *htmlpgptr = rtftoparagraphs(data);
	setparagraphs(htmlpgptr, parid);
	state &= ~CS_NO_FILE;
	return ES_NORMAL;
}

// OXT-Beyond: from HyperXTalk (Emily-Elizabeth Howard, commit 6d114085)
Exec_stat OXTField::setmarkdown(uint4 parid, OXTStringRef data)
{
	state |= CS_NO_FILE;
	OXTParagraph *t_paragraphs = importmarkdowntext(data);
	setparagraphs(t_paragraphs, parid);
	state &= ~CS_NO_FILE;
	return ES_NORMAL;
}

void OXTField::setstyledtext(uint32_t part_id, OXTArrayRef p_text)
{
	state |= CS_NO_FILE; // prevent interactions while downloading images
	OXTParagraph *stpgptr = styledtexttoparagraphs(p_text);
	if (stpgptr == nil)
		setpartialtext(part_id, kOXTEmptyString);
	else
		setparagraphs(stpgptr, part_id);
	state &= ~CS_NO_FILE;
}

Exec_stat OXTField::setpartialtext(uint4 parid, OXTStringRef p_text)
{
	state |= CS_NO_FILE; // prevent interactions while downloading images
	OXTParagraph *htmlpgptr = texttoparagraphs(p_text);
    // SN-2014-06-23: [[ Bug 12303 ]] Parameter added to preserve the 0-length styles
	setparagraphs(htmlpgptr, parid, true);
	state &= ~CS_NO_FILE;
	return ES_NORMAL;
}

OXTParagraph *OXTField::texttoparagraphs(OXTStringRef p_text)
{
    // Create a new list of paragraphs
    OXTParagraph *t_paragraphs;
	t_paragraphs = new (nothrow) OXTParagraph;
	t_paragraphs -> setparent(this);
	t_paragraphs -> inittext();

	const unichar_t* t_unicode_text;
    t_unicode_text = OXTStringGetCharPtr(p_text);

    uindex_t t_text_length;
    t_text_length = OXTStringGetLength(p_text);
	
	OXTTextBlock t_block;
	memset(&t_block, 0, sizeof(OXTTextBlock));
    t_block . string_native = false;
	t_block . foreground_color = 0xffffffff;
	t_block . background_color = 0xffffffff;
    
	while(t_text_length > 0)
	{
		uindex_t t_next;
		for(t_next = 0; t_next < t_text_length; ++t_next)
		{
            if (t_unicode_text[t_next] == '\n')
                break;
		}

		if (t_next > 0)
		{
            t_block . string_buffer = (const uint2*)t_unicode_text;
			t_block . string_length = t_next;
            
			converttoparagraphs(t_paragraphs, NULL, &t_block);
		}

		while(t_next < t_text_length)
		{
            if (t_unicode_text[t_next] != (uint2)'\n')
                break;

			converttoparagraphs(t_paragraphs, NULL, NULL);

			t_next += 1;
		}

		t_text_length -= t_next;
        t_unicode_text += t_next;
	}

	converttoparagraphs(t_paragraphs, NULL, NULL);
	delete t_paragraphs -> prev();

	return t_paragraphs;
}

// A colour of an OXTTextParagraph, or of an OXTTextBlock, has its red in the lowest byte on every
// system. A paragraph's own are pixels, which have their blue there on Windows.
static uint32_t pixel_of_text_color(uint32_t p_color)
{
	return OXTGPixelPack(kOXTGPixelFormatNative, p_color & 0xff, (p_color >> 8) & 0xff, (p_color >> 16) & 0xff, p_color >> 24);
}

bool OXTField::converttoparagraphs(void *p_context, const OXTTextParagraph *p_paragraph, const OXTTextBlock *p_block)
{
	OXTParagraph *t_paragraphs;
	t_paragraphs = (OXTParagraph *)p_context;

	OXTParagraph *t_paragraph;
	t_paragraph = t_paragraphs -> prev();

	if (p_block == NULL)
	{
		// Start a new paragraph
		t_paragraph -> defrag();

		OXTParagraph *t_new_paragraph;
		t_new_paragraph = new (nothrow) OXTParagraph;
		t_new_paragraph -> setparent(t_paragraph -> getparent());
		t_new_paragraph -> inittext();

		// MW-2012-03-14: [[ FieldImport ]] Apply the paragraph style to the new paragraph
		//   if present.
		if (p_paragraph != nil)
		{
			uint32_t t_count;
			t_count = 0;

			OXTFieldParagraphStyle t_style;
			memset(&t_style, 0, sizeof(OXTFieldParagraphStyle));
			if (p_paragraph -> text_align != kOXTTextTextAlignLeft)
				t_style . text_align = p_paragraph -> text_align, t_style . has_text_align = true, t_count += 1;
			if (p_paragraph -> border_width != 0)
				t_style . border_width = p_paragraph -> border_width, t_style . has_border_width = true, t_count += 1;
			if (p_paragraph -> padding != 0)
				t_style . padding = p_paragraph -> padding, t_style . has_padding = true, t_count += 1;
			if (p_paragraph -> first_indent != 0)
				t_style . first_indent = p_paragraph -> first_indent, t_style . has_first_indent = true, t_count += 1;
			if (p_paragraph -> left_indent != 0)
				t_style . left_indent = p_paragraph -> left_indent, t_style . has_left_indent = true, t_count += 1;
			if (p_paragraph -> right_indent != 0)
				t_style . right_indent = p_paragraph -> right_indent, t_style . has_right_indent = true, t_count += 1;
			if (p_paragraph -> space_above != 0)
				t_style . space_above = p_paragraph -> space_above, t_style . has_space_above = true, t_count += 1;
			if (p_paragraph -> space_below != 0)
				t_style . space_below = p_paragraph -> space_below, t_style . has_space_below = true, t_count += 1;
			if (p_paragraph -> background_color != 0xffffffff)
				t_style . background_color = pixel_of_text_color(p_paragraph -> background_color), t_style . has_background_color = true, t_count += 1;
			if (p_paragraph -> border_color != 0xffffffff)
				t_style . border_color = pixel_of_text_color(p_paragraph -> border_color), t_style . has_border_color = true, t_count += 1;
            if (p_paragraph -> metadata != nil && !OXTStringIsEmpty(p_paragraph -> metadata))
				t_style . metadata = p_paragraph -> metadata, t_style . has_metadata = true, t_count += 1;
            else
                t_style . metadata = kOXTEmptyString;

			// MW-2012-03-14: [[ RtfParaStyles ]] Apply the listStyle attrs, if applicable.
			if (p_paragraph -> list_style != kOXTTextListStyleNone)
			{
				t_style . list_style = p_paragraph -> list_style;
				t_style . list_depth = p_paragraph -> list_depth - 1;
				t_style . has_list_style = true;
				t_count += 1;
			}
			
			if (t_count > 0)
				t_new_paragraph -> importattrs(t_style);
		}

		t_paragraph -> append(t_new_paragraph);
	}
	else if (t_paragraph -> gettextlength() < PARAGRAPH_MAX_LEN && p_block -> string_length > 0)
	{
		// Append the block to the current paragraph
		OXTAutoStringRef t_text;
        
        if (p_block -> string_native)
            /* UNCHECKED */ OXTStringCreateWithNativeChars((const char_t*)p_block->string_buffer, p_block->string_length, &t_text);
        else
            /* UNCHECKED */ OXTStringCreateWithChars((const unichar_t*)p_block->string_buffer, p_block->string_length, &t_text);
        
		OXTBlock *t_block = t_paragraph->AppendText(*t_text);

		// MW-2008-06-12: [[ Bug 6397 ]] Pasting styled text munges the color.
		if (p_block -> foreground_color != 0xffffffff)
		{
			OXTColor t_color;
			t_color . red = ((p_block -> foreground_color & 0xff) << 8) | (p_block -> foreground_color & 0xff);
			t_color . green = (p_block -> foreground_color & 0xff00) | ((p_block -> foreground_color & 0xff00) >> 8);
			t_color . blue = ((p_block -> foreground_color & 0xff0000) >> 8) | ((p_block -> foreground_color & 0xff0000) >> 16);
			t_block -> setcolor(&t_color);
		}

		if (p_block -> background_color != 0xffffffff)
		{
			OXTColor t_color;
			t_color . red = ((p_block -> background_color & 0xff) << 8) | (p_block -> background_color & 0xff);
			t_color . green = (p_block -> background_color & 0xff00) | ((p_block -> background_color & 0xff00) >> 8);
			t_color . blue = ((p_block -> background_color & 0xff0000) >> 8) | ((p_block -> background_color & 0xff0000) >> 16);
			t_block -> setbackcolor(&t_color);
		}

        OXTExecContext ctxt(nil, nil, nil);

		if (p_block -> text_shift != 0)
			t_block -> setshift(p_block -> text_shift);

        if (p_block -> text_link != nil)
            t_block -> SetLinktext(ctxt, OXTNameGetString(p_block -> text_link));

        if (p_block -> text_metadata != nil)
            t_block -> SetMetadata(ctxt, p_block -> text_metadata);

		const char *t_font_name;
		t_font_name = p_block -> font_name == NULL ? "" : p_block -> font_name;
        
#if defined _MAC_DESKTOP
        
		// MW-2011-03-13: [[ Bug ]] Try different variants of font searching to ensure we don't
		//   get strange choices. (e.g. Helvetica -> Helvetica Light Oblique).
		char t_derived_font_name[256];
		if (*t_font_name != '\0' &&
            macmatchfontname(t_font_name, t_derived_font_name))
        {
			t_font_name = t_derived_font_name;
        }
        
#endif
        
        OXTAutoStringRef t_font_name_ref;
        OXTStringCreateWithCString(t_font_name, &t_font_name_ref);
        t_block -> SetTextFont(ctxt, *t_font_name_ref);
		
		if (p_block -> font_size != 0)
        {
            uinteger_t t_size;
            t_size = p_block -> font_size;
            t_block -> SetTextSize(ctxt, &t_size);
        }
		
		if (p_block -> font_style != 0)
        {
            OXTInterfaceTextStyle t_style;
            t_style . style = p_block -> font_style;
            t_block -> SetTextStyle(ctxt, t_style);
        }
	}

	return true;
}

extern bool RTFRead(const char *p_rtf, uint4 p_length, OXTTextConvertCallback p_writer, void *p_writer_context);


OXTParagraph *OXTField::rtftoparagraphs(OXTStringRef p_data)
{
	OXTParagraph *t_paragraphs;
	t_paragraphs = new (nothrow) OXTParagraph;
	t_paragraphs -> setparent(this);
	t_paragraphs -> inittext();

    OXTAutoMallocPointer<char> t_data;
    /* UNCHECKED */ OXTStringConvertToCString(p_data, &t_data);
	RTFRead(*t_data, OXTStringGetLength(p_data), converttoparagraphs, t_paragraphs);
	
	// MW-2012-03-13: [[ RtfParaStyles ]] Delete the first paragraph which is only
	//   needed as an initial starting point.
	// MW-2012-03-29: [[ Bug 10134 ]] But only if it isn't the only paragraph!
	if (t_paragraphs -> next() != t_paragraphs)
	{
		OXTParagraph *t_head;
		t_head = t_paragraphs -> remove(t_paragraphs);
		delete t_head;
	}

	return t_paragraphs;
}

////////////////////////////////////////////////////////////////////////////////
