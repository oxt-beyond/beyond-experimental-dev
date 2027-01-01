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

#include "uidc.h"
#include "field.h"
#include "paragraf.h"
#include "cdata.h"
#include "oxterror.h"

#include "exec.h"
#include "util.h"
#include "OXTBlock.h"

#include "globals.h"
#include "exec-interface.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

// Context for styled text export.
struct export_styled_text_t
{
	// Whether a request was made for effective styles.
	bool effective = false;
	// The index of the last processed paragraph.
	uint32_t paragraph_index = 0;
	// The index of the last processed run.
	uint32_t run_index = 0;
	// The array of paragraphs.
	OXTAutoArrayRef paragraphs_array;
	// The current paragraph being built.
	OXTAutoArrayRef paragraph_array;
	// The array of runs in the paragraph currently being processed.
	OXTAutoArrayRef runs_array;
	// The last run in the current paragraph (or nil if there hasn't been any).
	OXTAutoArrayRef last_run;
};

// What a style has goes into the array of styles with one of these. Each returns false only if
// there is no memory.
static bool store_style(OXTArrayRef p_styles, OXTNameRef p_name, OXTValueRef p_value)
{
	return OXTArrayStoreValue(p_styles, true, p_name, p_value);
}

static bool store_style_number(OXTArrayRef p_styles, OXTNameRef p_name, integer_t p_number)
{
	OXTAutoNumberRef t_number;
	return OXTNumberCreateWithInteger(p_number, &t_number) &&
			store_style(p_styles, p_name, *t_number);
}

static bool store_style_boolean(OXTArrayRef p_styles, OXTNameRef p_name, bool p_value)
{
	return store_style(p_styles, p_name, p_value ? kOXTTrue : kOXTFalse);
}

static bool store_style_color(OXTArrayRef p_styles, OXTNameRef p_name, uint32_t p_pixel)
{
	OXTColor t_color;
	OXTColorSetPixel(t_color, p_pixel);
	OXTAutoStringRef t_string;
	return OXTU_format_color(t_color, &t_string) &&
			store_style(p_styles, p_name, *t_string);
}

// Copy the styles from the struct into the array.
static bool export_styled_text_paragraph_style(OXTArrayRef p_style_array, const OXTFieldParagraphStyle& p_style, bool p_effective)
{
	if (p_style . has_text_align || p_effective)
	{
		OXTAutoValueRef t_value;
		OXTF_unparsetextatts(P_TEXT_ALIGN, p_style . text_align << F_ALIGNMENT_SHIFT, nil, 0, 0, 0, &t_value);
		if (!store_style(p_style_array, OXTNAME("textAlign"), *t_value))
			return false;
	}
	if (p_style . has_list_style)
	{
		// MW-2012-02-22: [[ Bug ]] The listDepth property is stored internally as depth - 1, so adjust.
		if (!store_style(p_style_array, OXTNAME("listStyle"), OXTSTR(OXTliststylestrings[p_style . list_style])) ||
			!store_style_number(p_style_array, OXTNAME("listDepth"), p_style . list_depth + 1))
			return false;
		if (p_style . has_list_indent &&
			!store_style_number(p_style_array, OXTNAME("listIndent"), p_style . list_indent))
			return false;
	}
	if (!p_style . has_list_indent && (p_style . has_first_indent || p_effective) &&
		!store_style_number(p_style_array, OXTNAME("firstIndent"), p_style . first_indent))
		return false;
	if ((p_style . has_left_indent || p_effective) &&
		!store_style_number(p_style_array, OXTNAME("leftIndent"), p_style . left_indent))
		return false;
	if (p_style . has_list_index &&
		!store_style_number(p_style_array, OXTNAME("listIndex"), p_style . list_index))
		return false;
	if ((p_style . has_right_indent || p_effective) &&
		!store_style_number(p_style_array, OXTNAME("rightIndent"), p_style . right_indent))
		return false;
	if ((p_style . has_space_above || p_effective) &&
		!store_style_number(p_style_array, OXTNAME("spaceAbove"), p_style . space_above))
		return false;
	if ((p_style . has_space_below || p_effective) &&
		!store_style_number(p_style_array, OXTNAME("spaceBelow"), p_style . space_below))
		return false;
	if (p_style . has_tabs || p_effective)
	{
		OXTAutoStringRef t_string;
		if (!OXTField::formattabstops(P_TAB_STOPS, p_style . tabs, p_style . tab_count, &t_string) ||
			!store_style(p_style_array, OXTNAME("tabStops"), *t_string))
			return false;
	}
	if (p_style . has_tab_alignments || p_effective)
	{
		OXTAutoStringRef t_string;
		if (!OXTField::formattabalignments(p_style . tab_alignments, p_style . tab_alignment_count, &t_string) ||
			!store_style(p_style_array, OXTNAME("tabAlign"), *t_string))
			return false;
	}
	if (p_style . has_background_color &&
		!store_style_color(p_style_array, OXTNAME("backgroundColor"), p_style . background_color))
		return false;
	if ((p_style . has_border_width || p_effective) &&
		!store_style_number(p_style_array, OXTNAME("borderWidth"), p_style . border_width))
		return false;
	if ((p_style . has_hgrid || p_effective) &&
		!store_style_boolean(p_style_array, OXTNAME("hGrid"), p_style . hgrid == True))
		return false;
	if ((p_style . has_vgrid || p_effective) &&
		!store_style_boolean(p_style_array, OXTNAME("vGrid"), p_style . vgrid == True))
		return false;
	if ((p_style . has_border_color || p_effective) &&
		!store_style_color(p_style_array, OXTNAME("borderColor"), p_style . border_color))
		return false;
	if ((p_style . has_dont_wrap || p_effective) &&
		!store_style_boolean(p_style_array, OXTNAME("dontWrap"), p_style . dont_wrap == True))
		return false;
	if ((p_style . has_padding || p_effective) &&
		!store_style_number(p_style_array, OXTNAME("padding"), p_style . padding))
		return false;
	return !(p_style . hidden || p_effective) ||
			store_style_boolean(p_style_array, OXTNAME("hidden"), p_style . hidden == True);
}

// Copy the styles from the struct into the array.
static bool export_styled_text_character_style(OXTArrayRef p_style_array, const OXTFieldCharacterStyle& p_style, bool p_effective)
{
	if ((p_style . has_text_color || p_effective) &&
		!store_style_color(p_style_array, OXTNAME("textColor"), p_style . text_color))
		return false;
	if (p_style . has_background_color &&
		!store_style_color(p_style_array, OXTNAME("backgroundColor"), p_style . background_color))
		return false;
	if (p_style . has_link_text &&
		!store_style(p_style_array, OXTNAME("linkText"), p_style . link_text))
		return false;
	if (p_style . has_image_source &&
		!store_style(p_style_array, OXTNAME("imageSource"), p_style . image_source))
		return false;
	if ((p_style . has_text_font || p_effective) &&
		!store_style(p_style_array, OXTNAME("textFont"), p_style . text_font))
		return false;
	if (p_style . has_text_style || p_effective)
	{
		OXTAutoValueRef t_value;
		OXTF_unparsetextatts(P_TEXT_STYLE, 0, nil, 0, 0, p_style . text_style, &t_value);
		if (!store_style(p_style_array, OXTNAME("textStyle"), *t_value))
			return false;
	}
	if ((p_style . has_text_size || p_effective) &&
		!store_style_number(p_style_array, OXTNAME("textSize"), p_style . text_size))
		return false;
	return !p_style . has_text_shift ||
			store_style_number(p_style_array, OXTNAME("textShift"), p_style . text_shift);
}

// The run that is under way, if there is one, is complete: it goes into the paragraph's.
static bool export_styled_text_end_run(export_styled_text_t& ctxt)
{
	if (!ctxt . last_run . IsSet())
		return true;

	if (!OXTArrayStoreValueAtIndex(*ctxt . runs_array, ctxt . run_index, *ctxt . last_run))
		return false;
	ctxt . last_run . Reset();
	return true;
}

// The callback for exporting as styled text. It returns false, which ends the export, only if
// there is no memory.
static bool export_styled_text(void *p_context, OXTFieldExportEventType p_event_type, const OXTFieldExportEventData& p_event_data)
{
	export_styled_text_t& ctxt = *(export_styled_text_t *)p_context;

	if (p_event_type == kOXTFieldExportEventBeginParagraph)
	{
		// Update the paragraph index.
		ctxt . paragraph_index += 1;
		
		// Lookup (and create) the next paragraph array entry in the top-level
		// array.
		if (!OXTArrayCreateMutable(&ctxt . paragraph_array))
			return false;

		// If the paragraph has styling, then apply it.
		if (p_event_data . has_paragraph_style || ctxt . effective)
		{
			OXTAutoArrayRef t_paragraph_style_array;
			if (!OXTArrayCreateMutable(&t_paragraph_style_array) ||
				!export_styled_text_paragraph_style(*t_paragraph_style_array, p_event_data . paragraph_style, ctxt . effective) ||
				!OXTArrayStoreValue(*ctxt . paragraph_array, true, OXTNAME("style"), *t_paragraph_style_array))
				return false;
		}

		// MW-2012-11-13: [[ ParaMetadata ]] If the paragraph has metadata, then apply it.
		if (p_event_data . has_paragraph_style && p_event_data . paragraph_style . has_metadata &&
			!OXTArrayStoreValue(*ctxt . paragraph_array, true, OXTNAME("metadata"), p_event_data . paragraph_style . metadata))
			return false;
		
		// Now create the 'runs' entry in the paragraph array.
		ctxt . run_index = 0;
		return OXTArrayCreateMutable(&ctxt . runs_array);
	}

	if (p_event_type == kOXTFieldExportEventEndParagraph)
	{
		if (!export_styled_text_end_run(ctxt) ||
			!OXTArrayStoreValue(*ctxt . paragraph_array, true, OXTNAME("runs"), *ctxt . runs_array))
			return false;
		ctxt . runs_array . Reset();

		if (!OXTArrayStoreValueAtIndex(*ctxt . paragraphs_array, ctxt . paragraph_index, *ctxt . paragraph_array))
			return false;
		ctxt . paragraph_array . Reset();
		return true;
	}

	if (p_event_type == kOXTFieldExportEventNativeRun || p_event_type == kOXTFieldExportEventUnicodeRun)
	{
		if (!export_styled_text_end_run(ctxt))
			return false;

		// Update the run index.
		ctxt . run_index += 1;

		// Create the block's 'run' entry in the paragraph's runs array, and set the
		// 'text' entry in it.
		OXTAutoStringRef t_string;
		if (!OXTArrayCreateMutable(&ctxt . last_run) ||
			!OXTStringCopySubstring(p_event_data . m_text, p_event_data . m_range, &t_string) ||
			!OXTArrayStoreValue(*ctxt . last_run, true, OXTNAME("text"), *t_string))
			return false;

		// Set the block's 'metadata' entry in the block's run array.
		if (p_event_data . character_style . has_metadata &&
			!OXTArrayStoreValue(*ctxt . last_run, true, OXTNAME("metadata"), p_event_data . character_style . metadata))
			return false;

		// Now if the block has any attributes then build the array.
		if (p_event_data . has_character_style || ctxt . effective)
		{
			OXTAutoArrayRef t_run_style_array;
			if (!OXTArrayCreateMutable(&t_run_style_array) ||
				!export_styled_text_character_style(*t_run_style_array, p_event_data . character_style, ctxt . effective) ||
				!OXTArrayStoreValue(*ctxt . last_run, true, OXTNAME("style"), *t_run_style_array))
				return false;
		}
		return true;
	}

	if (p_event_type == kOXTFieldExportEventLineBreak)
	{
		OXTValueRef t_text = kOXTEmptyString;
		if (!ctxt . last_run . IsSet())
		{
			// Update the run index.
			ctxt . run_index += 1;
			
			// Create a run entry.
			if (!OXTArrayCreateMutable(&ctxt . last_run))
				return false;
		}
		else if (!OXTArrayFetchValue(*ctxt . last_run, true, OXTNAME("text"), t_text))
			t_text = kOXTEmptyString;

		// Now append the line break char.
		OXTAutoStringRef t_new_text;
		return OXTStringFormat(&t_new_text, "%@\x0b", t_text) &&
				OXTArrayStoreValue(*ctxt . last_run, true, OXTNAME("text"), *t_new_text);
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////

// This method builds a 'styledText' array. The top-level of the array is a
// sequence of paragraph arrays.
//
// Each paragraph array has two keys (style, runs). Where 'style' is an array
// of style properties and 'runs' is a sequence of block arrays. If the para-
// graph has no non-default styles set, then the style key is not present. If the
// paragraph has no blocks (i.e. is empty) then the runs key is empty.
//
// Each block array has two keys (style, text). Where 'style' is an array
// of style properties and 'text' is the sequence of chars making up that
// block. If the block has no non-default styles then the style key is not
// present.
//
bool OXTField::exportasstyledtext(uint32_t p_part_id, int32_t p_start_index, int32_t p_finish_index, bool p_formatted, bool p_effective, OXTArrayRef &r_array)
{
    return exportasstyledtext(resolveparagraphs(p_part_id), p_start_index, p_finish_index, p_formatted, p_effective, r_array);
}

bool OXTField::exportasstyledtext(OXTParagraph* p_paragraphs, int32_t p_start_index, int32_t p_finish_index, bool p_formatted, bool p_effective, OXTArrayRef &r_array)
{
	export_styled_text_t t_context;
	t_context . effective = p_effective;

	// Compute the flags we need - in particular flattening styles if effective
	// is true.
	uint32_t t_flags;
	t_flags = kOXTFieldExportRuns | kOXTFieldExportParagraphs | kOXTFieldExportCharacterStyles | kOXTFieldExportParagraphStyles;
	if (p_effective)
		t_flags |= kOXTFieldExportFlattenStyles;
	if (p_formatted)
		t_flags |= kOXTFieldExportLines;

	if (!OXTArrayCreateMutable(&t_context . paragraphs_array) ||
		!doexport(t_flags, p_paragraphs, p_start_index, p_finish_index, export_styled_text, &t_context) ||
		!t_context . paragraphs_array . MakeImmutable())
		return false;

	r_array = t_context . paragraphs_array . Take();
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// This method converts a general styledText array to paragraphs objects. The
// 'parsing' of the array is quite permissive, implementing the following
// algorithm:
//	parseStyledTextArray pStyledText
//		repeat for each element tEntry of pStyledText
//			if tEntry is a sequence then
//				parseStyledTextArray tEntry
//			else if tEntry has key "runs" then
//				begin paragraph with style tEntry["style"]
//				repeat for each element tRun in tEntry["runs"
//					append tRun["text"] with style tRun["style"]
//				end paragraph
//			else if tEntry is an array then
//				append tEntry["text"] with style tEntry["style"]
//
// There are no paragraphs, nil, for an array that has none. The result is false
// only if there is no memory for them.
//
// A value in the array that is no text (one that only an extension has a use for,
// say) is as good as none.
bool OXTField::styledtexttoparagraphs(OXTArrayRef p_array, OXTParagraph*& r_paragraphs)
{	
	r_paragraphs = nil;
	if (!OXTArrayIsSequence(p_array) ||
		parsestyledtextarray(p_array, true, r_paragraphs))
		return true;

	OXTFieldFreeParagraphs(r_paragraphs);
	return false;
}

OXTParagraph *OXTField::parsestyledtextappendparagraph(OXTArrayRef p_style, OXTStringRef p_metadata, bool p_split, OXTParagraph*& x_paragraphs)
{
	OXTParagraph *t_new_paragraph;
	t_new_paragraph = new (nothrow) OXTParagraph;
	t_new_paragraph -> setparent(this);
	t_new_paragraph -> inittext();
	
	if (p_style != nil || p_metadata != nil)
	{
		if (p_style != nil)
			t_new_paragraph -> fetchattrs(p_style);
		if (p_metadata != nil)
			t_new_paragraph -> setmetadata(p_metadata);
	}
	else if (p_split)
	{
		t_new_paragraph -> copyattrs(*(x_paragraphs -> prev()));

		// Splitting paragraphs shouldn't copy the list index.
		t_new_paragraph -> setlistindex(0);
	}
	
	if (x_paragraphs != nil)
		x_paragraphs -> prev() -> append(t_new_paragraph);
	else
		x_paragraphs = t_new_paragraph;
	
	return t_new_paragraph;
}

static bool convert_array_value_to_number_if_non_empty(OXTExecContext& ctxt, OXTArrayRef p_array, OXTNameRef p_key, OXTNumberRef &r_value)
{
	OXTValueRef t_value;
	if (!OXTArrayFetchValue(p_array, false, p_key, t_value))
		return false;
	if (OXTValueIsEmpty(t_value))
		return false;
	if (!ctxt . ConvertToNumber(t_value, r_value))
		return false;
	return true;
} 

static bool copy_element_as_string_if_non_empty(OXTExecContext& ctxt, OXTArrayRef p_array, OXTNameRef p_key, OXTStringRef& r_value)
{
	OXTValueRef t_value;
	return OXTArrayFetchValue(p_array, false, p_key, t_value) &&
			!OXTValueIsEmpty(t_value) &&
			ctxt . ConvertToString(t_value, r_value);
}

static bool copy_element_as_color_if_non_empty(OXTExecContext& ctxt, OXTArrayRef array, OXTNameRef key, OXTColor& r_value)
{
	OXTValueRef t_value;
	if (!OXTArrayFetchValue(array, false, key, t_value))
		return false;
	if (OXTValueIsEmpty(t_value))
		return false;
	OXTAutoStringRef t_string;
	if (!ctxt . ConvertToString(t_value, &t_string))
		return false;
	return OXTscreen -> parsecolor(*t_string, r_value, nil);
}

bool OXTField::parsestyledtextappendblock(OXTParagraph *p_paragraph, OXTArrayRef p_style, OXTStringRef p_string, OXTStringRef p_metadata)
{
	// Do nothing if there is no text to add
	if (OXTStringIsEmpty(p_string))
        return true;

	if (!OXTMemoryHasRoom())
		return false;

    OXTExecContext ctxt(nil, nil, nil);

	// Create a block for the text we wish to append
	OXTBlock *t_block = p_paragraph->AppendText(p_string);
	if (t_block == nil)
		return false;
		
	// Now set the block styles.
	
	// Set metadata
	if (p_metadata != nil)
        t_block -> SetMetadata(ctxt, p_metadata);

	if (p_style == nil)
		return true;

	OXTValueRef t_valueref;
    t_valueref = nil;

	// Set foreground
	{
		OXTColor t_color;
		if (copy_element_as_color_if_non_empty(ctxt, p_style, OXTNAME("textColor"), t_color))
			t_block -> setcolor(&t_color);
	}
	
	// Set background
	{
		OXTColor t_color;
		if (copy_element_as_color_if_non_empty(ctxt, p_style, OXTNAME("backgroundColor"), t_color))
			t_block -> setbackcolor(&t_color);
	}
	// Set textshift
	{
		OXTAutoNumberRef t_number;
		if (convert_array_value_to_number_if_non_empty(ctxt, p_style, OXTNAME("textShift"), &t_number))
            t_block -> setshift(OXTNumberFetchAsInteger(*t_number));
	}

	// If there is a textFont key, strip any ,unicode tag first.
	OXTAutoStringRef t_font;
	if (copy_element_as_string_if_non_empty(ctxt, p_style, OXTNAME("textFont"), &t_font))
	{
		uindex_t t_comma;
		if (!OXTStringFirstIndexOfChar(*t_font, ',', 0, kOXTCompareExact, t_comma))
			t_comma = OXTStringGetLength(*t_font);

		OXTAutoStringRef t_name;
		if (OXTOrTellScript(OXTStringCopySubstring(*t_font, OXTRangeMake(0, t_comma), &t_name)))
			t_block -> SetTextFont(ctxt, *t_name);
	}
	
	// Set textsize
	{
		OXTAutoNumberRef t_number;
        uinteger_t t_size;
		if (convert_array_value_to_number_if_non_empty(ctxt, p_style, OXTNAME("textSize"), &t_number))
        {
            t_size = OXTNumberFetchAsUnsignedInteger(*t_number);
            t_block -> SetTextSize(ctxt, &t_size);
        }
	}
	
	// Set textstyle
	OXTAutoStringRef t_style_names;
	if (copy_element_as_string_if_non_empty(ctxt, p_style, OXTNAME("textStyle"), &t_style_names))
	{
		uint4 flags;
		OXTAutoStringRef fname;
		uint2 height;
		uint2 size;
        uint2 style;

		OXTF_parsetextatts(P_TEXT_STYLE, *t_style_names, flags, &fname, height, size, style);

        OXTInterfaceTextStyle t_style;
        t_style . style = style;
        t_block -> SetTextStyle(ctxt, t_style);
	}

	// Set linktext
	if (OXTArrayFetchValue(p_style, false, OXTNAME("linkText"), t_valueref))
	{	
        OXTAutoStringRef t_string;
        if (ctxt . ConvertToString(t_valueref, &t_string))
            t_block -> SetLinktext(ctxt, *t_string);
	}

	// Set imagesource
	if (OXTArrayFetchValue(p_style, false, OXTNAME("imageSource"), t_valueref))
	{
        OXTAutoStringRef t_string;
        if (ctxt . ConvertToString(t_valueref, &t_string))
            t_block -> SetImageSource(ctxt, *t_string);
	}

	return true;
}

// OXT-Beyond: A sequence can have sequences in it, and those have more. The
//   ones that are open are in a list: they can be more in each other than the
//   stack has room for.
struct OXTStyledTextSequence
{
	OXTArrayRef array;
	uindex_t next_index;
	bool paragraph_break;
};

bool OXTField::parsestyledtextblockarray(OXTArrayRef p_block_value, OXTParagraph*& x_paragraphs)
{
	// If the value is a sequence, go through its elements, and theirs.
	if (!OXTArrayIsSequence(p_block_value))
		return parsestyledtextblock(p_block_value, x_paragraphs);

	OXTAutoArray<OXTStyledTextSequence> t_open;
	if (!t_open . Push({p_block_value, 1, false}))
		return false;

	while(t_open . Size() > 0)
	{
		OXTStyledTextSequence& t_sequence = t_open[t_open . Size() - 1];
		if (t_sequence . next_index > OXTArrayGetCount(t_sequence . array))
		{
			// (The list keeps its room, which Shrink gives back each time.)
			OXTStyledTextSequence t_done;
			t_open . Pop(t_done);
			continue;
		}

		// (What is no array has no text.)
		OXTValueRef t_block_entry;
		if (!OXTArrayFetchValueAtIndex(t_sequence . array, t_sequence . next_index++, t_block_entry) ||
			!OXTValueIsArray(t_block_entry))
			continue;

		if (!OXTArrayIsSequence((OXTArrayRef)t_block_entry))
		{
			if (!parsestyledtextblock((OXTArrayRef)t_block_entry, x_paragraphs))
				return false;
		}
		else if (!t_open . Push({(OXTArrayRef)t_block_entry, 1, false}))
			return false;
	}

	return true;
}

bool OXTField::parsestyledtextblock(OXTArrayRef p_block_value, OXTParagraph*& x_paragraphs)
{
    OXTExecContext ctxt(nil, nil, nil);
	
	OXTValueRef t_valueref;
    t_valueref = nil;

	// Get the style (if any)
	OXTAutoArrayRef t_style_entry;
    if (OXTArrayFetchValue(p_block_value, false, OXTNAME("style"), t_valueref) && !OXTValueIsEmpty(t_valueref))
		(void)ctxt . ConvertToArray(t_valueref, &t_style_entry);

	// Get the metadata (if any)
	OXTAutoStringRef t_metadata;
    if (OXTArrayFetchValue(p_block_value, false, OXTNAME("metadata"), t_valueref) && !OXTValueIsEmpty(t_valueref))
		OXTOrTellIfNoMemory(ctxt . ConvertToString(t_valueref, &t_metadata));

	// If there are no paragraphs yet, create one.
	OXTParagraph *t_paragraph;
	t_paragraph = x_paragraphs -> prev();
	
	// Now loop through each newline delimited chunk in the text.
	uint32_t t_text_length;
    uindex_t t_start_index;

	if (!OXTArrayFetchValue(p_block_value, false, OXTNAME("text"), t_valueref) || OXTValueIsEmpty(t_valueref))
		(void)OXTArrayFetchValue(p_block_value, false, OXTNAME("unicodeText"), t_valueref);
    
	// OXT-Beyond: a block with neither of the two has no text. There is no value
	//   here then, and the engine ended. (With metadata, or a style that is no
	//   array, it has that for its text, as it always had.)
	if (t_valueref == nil || OXTValueIsEmpty(t_valueref) || OXTValueGetTypeCode(t_valueref) == kOXTValueTypeCodeArray)
		return true;
	
	OXTAutoStringRef t_temp;
	if (!ctxt . ConvertToString(t_valueref, &t_temp))
		return true;
    
    t_start_index = 0;
	t_text_length = OXTStringGetLength(*t_temp);
	while(t_start_index < t_text_length)
	{
		// (Each line is a paragraph)
		if (!OXTMemoryHasRoom())
			return false;

		bool t_add_paragraph;
		uindex_t t_text_initial_start_index;
		uindex_t t_text_end_index;
		t_text_initial_start_index = t_start_index;
        
		if (OXTStringFirstIndexOfChar(*t_temp, '\n', t_start_index, kOXTStringOptionCompareExact, t_text_end_index))
		{
			t_start_index = t_text_end_index + 1;
			t_add_paragraph = true;
		}
		else
		{
			t_start_index += t_text_length;
			t_text_end_index = t_start_index;
			t_add_paragraph = false;
		}

		// We now add the range initial...final as a block.
        OXTAutoStringRef t_substring;
        if (!OXTStringCopySubstring(*t_temp, OXTRangeMakeMinMax(t_text_initial_start_index, t_text_end_index), &t_substring) ||
			!parsestyledtextappendblock(t_paragraph, *t_style_entry, *t_substring, *t_metadata))
			return false;

		// And, if we need a new paragraph, add it.
		if (t_add_paragraph)
			t_paragraph = parsestyledtextappendparagraph(nil, nil, true, x_paragraphs);
	}

	return true;
}

bool OXTField::parsestyledtextarray(OXTArrayRef p_styled_text, bool p_paragraph_break, OXTParagraph*& x_paragraphs)
{	
	OXTAutoArray<OXTStyledTextSequence> t_open;
	if (!t_open . Push({p_styled_text, 1, p_paragraph_break}))
		return false;

	while(t_open . Size() > 0)
	{
		OXTStyledTextSequence& t_sequence = t_open[t_open . Size() - 1];
		if (t_sequence . next_index > OXTArrayGetCount(t_sequence . array))
		{
			// (The list keeps its room, which Shrink gives back each time.)
			OXTStyledTextSequence t_done;
			t_open . Pop(t_done);
			continue;
		}

		if (!OXTMemoryHasRoom())
			return false;

		// Lookup the index - this shouldn't ever fail as its a sequence
		// but just continue gracefully if it does.
		OXTValueRef t_entry;
		if (!OXTArrayFetchValueAtIndex(t_sequence . array, t_sequence . next_index++, t_entry))
			continue;
		
		// If the entry isn't an array, just continue.
		if (!OXTValueIsArray(t_entry))
			continue;
			
		// If the array is a sequence, its elements come before the next one.
		if (OXTArrayIsSequence((OXTArrayRef)t_entry))
		{
			if (!t_open . Push({(OXTArrayRef)t_entry, 1, t_sequence . paragraph_break}))
				return false;
			continue;
		}
		
		// Fetch the style array.
		OXTValueRef t_style_entry;
		if (!OXTArrayFetchValue((OXTArrayRef)t_entry, false, OXTN_style, t_style_entry))
			t_style_entry = nil;

		// MW-2012-11-13: [[ ParaMetadata ]] Fetch the metadata (if any)
        OXTAutoStringRef t_metadata;
		OXTValueRef t_metadata_val;
		if (OXTArrayFetchValue((OXTArrayRef)t_entry, false, OXTN_metadata, t_metadata_val))
        {
            OXTExecContext ctxt(nil, nil, nil);
            OXTOrTellIfNoMemory(ctxt . ConvertToString(t_metadata_val, &t_metadata));
		}

		// If the array looks like a paragraph array, then treat it as such.
		OXTValueRef t_runs_entry;
		if (!OXTArrayFetchValue((OXTArrayRef)t_entry, false, OXTN_runs, t_runs_entry))
			t_runs_entry = nil;

		if (t_runs_entry != nil)
		{
			// To continue, the value must either be a sequence-style array or
			// empty.
			OXTArrayRef t_runs_array;
			if (OXTValueIsArray(t_runs_entry))
			{
				t_runs_array = (OXTArrayRef)t_runs_entry;	
				if (!OXTArrayIsEmpty(t_runs_array) && !OXTArrayIsSequence(t_runs_array))
					continue;
			}
			else if (!OXTValueIsEmpty(t_runs_entry))
				continue;
			else
				t_runs_array = nil;
			
			// Begin paragraph with style
			if (t_style_entry != nil && OXTValueIsArray(t_style_entry))
				parsestyledtextappendparagraph((OXTArrayRef)t_style_entry, *t_metadata, false, x_paragraphs);
			else
				parsestyledtextappendparagraph(nil, *t_metadata, false, x_paragraphs);
					
			// Finally, we are a sequence so loop through all the elements.
			if (t_runs_array != nil)
				for(uint32_t j = 1; j <= OXTArrayGetCount(t_runs_array); j++)
				{
					OXTValueRef t_block_entry;
					if (!OXTArrayFetchValueAtIndex(t_runs_array, j, t_block_entry))
						continue;
					
					if (!OXTValueIsArray(t_block_entry))
						continue;

					if (!parsestyledtextblockarray((OXTArrayRef)t_block_entry, x_paragraphs))
						return false;
				}
			
			// End paragraph
			t_sequence . paragraph_break = true;
			
			continue;
		}
		
		// If we need a new paragraph, add one.
		if (t_sequence . paragraph_break)
		{
			t_sequence . paragraph_break = false;
			parsestyledtextappendparagraph(nil, nil, false, x_paragraphs);
		}
			
		// Finally, attempt to parse a block array.
		if (!parsestyledtextblockarray((OXTArrayRef)t_entry, x_paragraphs))
			return false;
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////
