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
#include "parsedef.h"
#include "objdefs.h"
#include "oxtio.h"

#include "stack.h"
#include "OXTBlock.h"
#include "segment.h"
#include "line.h"
#include "field.h"
#include "paragraf.h"

#include "util.h"
#include "oxterror.h"
#include "text.h"

#include "globals.h"
#include "inputstate.h"

#include "oxttheme.h"

#include "context.h"
#include "exec-interface.h"
#include "nomemory.h"


const char *CHARSET_HTML[] =
    {
        "en",
        "en",
        "ja",
        "zh-TW",
        "ko",
        "ar",
        "he",
        "ru",
        "tr",
        "bg",
        "uk",
        "po",
        "el",
        "zh-CN",
        "th",
		"vn",
		"li",
        "en-UC",
        "en-UC"
    };

uint2 OXTParagraph::cursorwidth = 1;

OXTParagraph::OXTParagraph()
{
	parent = NULL;
	OXTMust(OXTStringCreateMutable(0, &m_text));
	blocks = NULL;
    segments = NULL;
	lines = NULL;
	focusedindex = 0;
	opened = 0;
	startindex = endindex = originalindex = PARAGRAPH_MAX_LEN;
	state = 0;
    moving_left = false;
    moving_forward = true;
	
	// MP-2013-09-02: [[ FasterField ]] Paragraphs start off needing layout.
	needs_layout = true;
	had_several_segments = false;
	has_marks_in_words = false;
	has_word_too_wide = false;
	keeps_focus = false;

	// MW-2012-01-25: [[ ParaStyles ]] All attributes are unset to begin with.
	attrs = nil;
    base_direction = kOXTTextDirectionAuto;
}

OXTParagraph::OXTParagraph(const OXTParagraph &pref) : OXTDLlist(pref)
{
	parent = pref.parent;
	
	// (A paragraph whose text there is no memory for is one without text, and so
	// without blocks: see Copy)
	bool t_has_text = OXTStringMutableCopy(*pref.m_text, &m_text);
	if (!t_has_text)
	{
		OXTNoMemoryTellScript();
		OXTMust(OXTStringCreateMutable(0, &m_text));
	}
	
	blocks = NULL;
	if (pref.blocks != NULL && !t_has_text)
	{
		blocks = new (nothrow) OXTBlock;
		blocks->setparent(this);
	}
	else if (pref.blocks != NULL)
	{
		OXTBlock *bptr = pref.blocks;
		do
		{
			OXTBlock *tbptr = new (nothrow) OXTBlock(*bptr);
			tbptr->appendto(blocks);
			tbptr->setparent(this);
			bptr = bptr->next();

			// (If there is no memory for more of them, this one has the rest of the text)
			if (bptr != pref.blocks && !OXTOrTellScript(OXTMemoryHasRoom()))
			{
				tbptr->SetRange(tbptr->GetOffset(), (findex_t)OXTStringGetLength(*m_text) - tbptr->GetOffset());
				break;
			}
		}
		while (bptr != pref.blocks);
	}

	// MW-2012-01-25: [[ ParaStyles ]] Make sure our attrs are nil, then copy
	//   the attrs from the other paragraph.
	attrs = nil;
	copyattrs(pref);

    segments = NULL;
	lines = NULL;
	focusedindex = 0;
	startindex = endindex = originalindex = PARAGRAPH_MAX_LEN;
	opened = 0;
	state = 0;
    moving_left = false;
    moving_forward = true;
	
	// MP-2013-09-02: [[ FasterField ]] Paragraphs start off needing layout.
	needs_layout = true;
	had_several_segments = false;
	has_marks_in_words = false;
	has_word_too_wide = false;
	keeps_focus = false;
    base_direction = pref.base_direction;
}

OXTParagraph *OXTParagraph::Copy(const OXTParagraph& p_paragraph)
{
	uint32_t t_left_out = OXTNoMemoryGetCount();
	OXTParagraph *t_copy = new (nothrow) OXTParagraph(p_paragraph);
	if (OXTNoMemoryGetCount() == t_left_out)
		return t_copy;
	
	delete t_copy;
	return nil;
}

OXTParagraph::~OXTParagraph()
{
	while (opened)
		close();
	
	deleteblocks();

	// MW-2006-04-13: Memory leak caused by 'lines' not being freed. This happens if the field is open
	//   but the paragraph is not. Which occurs when a paragraph is duplicated to the clipboard and then
	//   asked to render itself as RTF.
	deletelines();

	clearattrs();
}

OXTBlock* OXTParagraph::AppendText(OXTStringRef p_string)
{
    // Ensure the block list has been set up
    if (blocks == nil)
        inittext();
    
	// The text comes first: what it is in is made once it is there.
	findex_t t_cur_len = gettextlength();
	if (!OXTStringAppend(*m_text, p_string))
		return nil;

	// Is the last block empty or does a new one need to be created?
	OXTBlock *t_block = blocks->prev();
	if (t_block->GetLength() > 0)
	{
		// Block already contains data, create a new one
		OXTBlock *t_newblock = new (nothrow) OXTBlock;
		t_newblock->setparent(this);
		t_block->append(t_newblock);
		t_block = t_newblock;
	}
	
	// Does the requested text fit or is truncation required?
	uindex_t t_new_length = OXTStringGetLength(p_string);
	if (t_cur_len + t_new_length >= PARAGRAPH_MAX_LEN - 1)
		t_new_length = PARAGRAPH_MAX_LEN - t_cur_len - 1;
	
	// Set the indices for the block containing this text
	t_block->SetRange(t_cur_len, t_new_length);
	return t_block;
}

findex_t OXTParagraph::NextChar(findex_t p_in)
{
    uindex_t t_index;
    t_index = OXTStringGraphemeBreakIteratorAdvance(*m_text, p_in);
    return (t_index == kOXTLocaleBreakIteratorDone) ? OXTStringGetLength(*m_text) : t_index;
}

findex_t OXTParagraph::PrevChar(findex_t p_in)
{
    uindex_t t_index;
    t_index = OXTStringGraphemeBreakIteratorRetreat(*m_text, p_in);
    return (t_index == kOXTLocaleBreakIteratorDone) ? 0 : t_index;
}

findex_t OXTParagraph::NextWord(findex_t p_in)
{
    OXTBreakIteratorRef t_iter;
    if (!OXTLocaleBreakIteratorCreate(kOXTLocaleBasic, kOXTBreakIteratorTypeWord, t_iter))
        return OXTStringGetLength(*m_text);
    uindex_t t_index = kOXTLocaleBreakIteratorDone;
    if (OXTLocaleBreakIteratorSetText(t_iter, *m_text))
        t_index = OXTLocaleBreakIteratorAfter(t_iter, p_in);
    OXTLocaleBreakIteratorRelease(t_iter);
    return (t_index == kOXTLocaleBreakIteratorDone) ? OXTStringGetLength(*m_text) : t_index;
}

findex_t OXTParagraph::PrevWord(findex_t p_in)
{
    OXTBreakIteratorRef t_iter;
    if (!OXTLocaleBreakIteratorCreate(kOXTLocaleBasic, kOXTBreakIteratorTypeWord, t_iter))
        return 0;
    uindex_t t_index = kOXTLocaleBreakIteratorDone;
    if (OXTLocaleBreakIteratorSetText(t_iter, *m_text))
        t_index = OXTLocaleBreakIteratorBefore(t_iter, p_in);
    OXTLocaleBreakIteratorRelease(t_iter);
    return (t_index == kOXTLocaleBreakIteratorDone) ? 0 : t_index;
}

bool OXTParagraph::TextIsWordBreak(codepoint_t p_codepoint)
{
	return OXTUnicodeGetBinaryProperty(p_codepoint, kOXTUnicodePropertyWhiteSpace);
}

bool OXTParagraph::TextIsLineBreak(codepoint_t p_codepoint)
{
	return p_codepoint == '\v' || p_codepoint == 0x2028;    // Line Separator (LSEP)
}

bool OXTParagraph::TextIsSentenceBreak(codepoint_t p_codepoint)
{
	// OXT-Beyond: this property has more values than yes and no, and asked for as such it is always no. So
	//   the keys that go to the ends of a sentence went to those of the paragraph (inherited from LiveCode).
	int32_t t_break = OXTUnicodeGetIntegerProperty(p_codepoint, kOXTUnicodePropertySentenceBreak);
	return t_break == kOXTUnicodeSentenceBreakFullStop || t_break == kOXTUnicodeSentenceBreakTerminal;
}

// Whether a sentence ends with the char at this index: a full stop in a number or a name (3.14, example.com) ends none
bool OXTParagraph::IsSentenceEnd(findex_t p_index)
{
	if (!TextIsSentenceBreak(GetCodepointAtIndex(p_index)))
		return false;

	findex_t t_next = IncrementIndex(p_index);
	if (t_next >= gettextlength())
		return true;
	codepoint_t t_char = GetCodepointAtIndex(t_next);
	return !OXTUnicodeIsAlphabetic(t_char) && !OXTUnicodeIsDigit(t_char);
}

bool OXTParagraph::TextIsParagraphBreak(codepoint_t p_codepoint)
{
	return p_codepoint == '\n' || p_codepoint == 0x2029;    // Paragraps Separator (PSEP)
}

bool OXTParagraph::TextIsPunctuation(codepoint_t p_codepoint)
{
	return OXTUnicodeIsPunctuation(p_codepoint);
}

bool OXTParagraph::TextFindNextParagraph(OXTStringRef p_string, findex_t p_after, findex_t &r_next)
{
	uindex_t t_length = OXTStringGetLength(p_string);
	while ((uindex_t)p_after < t_length)
	{
		codepoint_t t_char =
			OXTStringGetCodepointAtIndex(p_string, p_after);
		
		if (TextIsParagraphBreak(t_char))
			break;
		
		p_after += OXTUnicodeCodepointGetCodeunitLength(t_char);
	}
	
	if ((uindex_t)p_after == t_length)
		return false;
	
	r_next = p_after + 1;
	return true;
}

void OXTParagraph::SetBlockDirectionLevel(findex_t si, findex_t ei, uint8_t level)
{
    findex_t t_block_index, t_block_length;
    OXTBlock *bptr = indextoblock(si, False);
    do
    {
        bptr->GetRange(t_block_index, t_block_length);
        if (t_block_index < si)
        {
            // Starts part of the way through this block
            OXTBlock *tbptr = new (nothrow) OXTBlock(*bptr);
            bptr->append(tbptr);
            bptr->SetRange(t_block_index, si - t_block_index);
            tbptr->SetRange(si, t_block_length - (si - t_block_index));
            bptr = bptr->next();
        }
        else
        {
            // (Its image is only closed to take its size again. What is done to the
            // picture goes on)
            bptr->close(getopened() != 0);
        }
        
        if (t_block_index + t_block_length > ei)
        {
            // Ends part of the way through this block
            OXTBlock *tbptr = new (nothrow) OXTBlock(*bptr);
            if (getopened())
                tbptr->open(getparent()->getfontref());
            bptr->append(tbptr);
            bptr->SetRange(t_block_index, ei - t_block_index);
            tbptr->SetRange(ei, t_block_length - ei + t_block_index);
        }
        
        if (getopened())
            bptr->open(getparent()->getfontref());
        bptr->SetDirectionLevel(level);
        bptr = bptr->next();
    }
	// PM-2016-01-19: [[ Bug 16741]] If bptr == bptr->next() then LC never exits this endless loop and hangs
	//
	// OXT-Beyond: The same with more than one block, which went round for ever
	//   when they do not reach ei.
    while (t_block_index + t_block_length < gettextlength()
           && t_block_index + t_block_length < ei && bptr != blocks);
}

void OXTParagraph::resolvetextdirections()
{ 
    // Use the field text direction, if specified
    uint8_t t_base_level;
    if (parent->gettextdirection() == kOXTTextDirectionLTR)
        t_base_level = 0;
    else if (parent->gettextdirection() == kOXTTextDirectionRTL)
        t_base_level = 1;
    else // == kOXTTextDirectionAuto
        t_base_level = OXTBidiFirstStrongIsolate(*m_text, 0);
    
    OXTAutoArray<uint8_t> t_levels;
   
    // SN-2014-04-03 [[ Bug 12078 ]] Text direction resolving relocated in foundation-bidi.h
    // (Without the memory for it, what runs the other way stays as it was)
    if (!OXTBidiResolveTextDirection(*m_text, t_base_level, t_levels . PtrRef(), t_levels . SizeRef()))
    {
        OXTNoMemoryTellScript();
        return;
    }
    
    // Using the calculated levels, do the appropriate block creation
    uindex_t i = 0;
    uindex_t t_length = t_levels . Size();
    
    while (i < t_length && OXTOrTellScript(OXTMemoryHasRoom()))
    {
        // Scan forward for the next change in direction level
        uint8_t t_cur_level;
        uindex_t t_run_length;
        t_cur_level = t_levels[i];
        t_run_length = 1;
        while (i + t_run_length < t_length && t_levels[i + t_run_length] == t_cur_level)
            t_run_length++;
        
        // Set the direction level attribute for this run
        SetBlockDirectionLevel(i, i + t_run_length, t_cur_level);
        
        // Next block
        i += t_run_length;
    }
}

bool OXTParagraph::visit(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor* p_visitor)
{
	bool t_continue;
	t_continue = true;

	if (OXTObjectVisitorIsDepthLast(p_options))
		t_continue = p_visitor -> OnParagraph(this);
	
	if (t_continue && blocks != NULL)
	{
		OXTBlock *bptr = blocks;
		do
		{
			t_continue = bptr -> visit(p_options, p_part, p_visitor);
			bptr = bptr->next();
		}
		while(t_continue && bptr != blocks);
	}

	if (t_continue && OXTObjectVisitorIsDepthFirst(p_options))
		t_continue = p_visitor -> OnParagraph(this);

	return t_continue;
}

// MW-2012-02-14: [[ FontRefs ]] Now takes the parent fontref so that the block fontrefs
//   can be computed.
void OXTParagraph::open(OXTFontRef p_parent_font)
{
	if (opened++ == 0)
	{
		state = 0;
		if (blocks != NULL)
		{
			OXTBlock *bptr = blocks;
			do
			{
				bptr->open(p_parent_font);
				bptr = bptr->next();
			}
			while (bptr != blocks);
		}
		else
			inittext();
	}
}

void OXTParagraph::close()
{
	if (opened != 0 && --opened == 0)
	{
		defrag();
		deletelines();
		startindex = endindex = originalindex = PARAGRAPH_MAX_LEN;
		if (blocks != NULL)
		{
			OXTBlock *bptr = blocks;
			do
			{
				bptr->close();
				bptr = bptr->next();
			}
			while (bptr != blocks);
		}
	}
}

void OXTParagraph::setparent(OXTField *newparent)
{
	parent = newparent;
}

// MW-2012-02-14: [[ FontRefs ]] Recalculate the block's fontrefs using the new parent fontref.
bool OXTParagraph::recomputefonts(OXTFontRef p_parent_font)
{
	if (blocks == nil)
		return false;

	bool t_changed;
	t_changed = false;
	
	OXTBlock *t_block;
	t_block = blocks;
	do
	{
		if (t_block -> recomputefonts(p_parent_font))
			t_changed = true;
		t_block = t_block -> next();
	}
	while(t_block != blocks);
	
	// MP-2013-09-02: [[ FasterField ]] If any of the blocks have changed, layout is required.
	if (t_changed)
		needs_layout = true;
	
	return t_changed;
}

//clear blocks with zero length

// **** mutate blocks
Boolean OXTParagraph::clearzeros(OXTBlock *p_start_from)
{
	if (p_start_from == nil)
		p_start_from = blocks;

	Boolean reflow = False;
	if (blocks != NULL && blocks->next() != blocks)
	{
		OXTBlock *bptr = p_start_from;
		do
		{
			findex_t i, l;
			bptr->GetRange(i, l);
			if (l == 0)
			{
				OXTBlock *tbptr = bptr;
				bptr = bptr->next();
				tbptr->remove(blocks);
				delete tbptr;
				reflow = True;
			}
			else
				bptr = bptr->next();
		}
		while (bptr != blocks);
	}

	if (reflow)
	{
		state |= PS_LINES_NOT_SYNCHED;

		// OXT-Beyond: the lines have the blocks that are gone, so they must be laid
		//   out again (that was left out here, see OXTField::fdel)
		needs_layout = true;
	}

	return reflow;
}

// **** mutate blocks
void OXTParagraph::deleteblocks()
{
	while (blocks != NULL)
	{
		OXTBlock *bptr = blocks->remove(blocks);
		delete bptr;
	}

	state |= PS_LINES_NOT_SYNCHED;
	
	// MP-2013-09-02: [[ FasterField ]] Deleting the blocks means layout is needed.
	needs_layout = true;
}

//clear blocks with the same attributes
// **** mutate blocks
void OXTParagraph::defrag()
{
	bool t_blocks_changed;
	t_blocks_changed = false;

	if (blocks != NULL)
	{
		OXTBlock *bptr = blocks;
		Boolean frag;
		do
		{
			if (bptr->next() != blocks
			        && bptr->sameatts(bptr->next(), false))
			{
				OXTBlock *tbptr = bptr->next()->remove(blocks);
				findex_t i1, l1, i2, l2;
				bptr->GetRange(i1, l1);
				tbptr->GetRange(i2, l2);
				bptr->SetRange(i1, l1 + l2);
				delete tbptr;
				frag = True;
			
				t_blocks_changed = true;
			}
			else
			{
				bptr = bptr->next();
				frag = False;
			}
		}
		while (frag || bptr != blocks);
	}

	if (t_blocks_changed)
	{
		state |= PS_LINES_NOT_SYNCHED;
		
		// MP-2013-09-02: [[ FasterField ]] If we've changed the blocks, the lines need recomputed.
		needs_layout = true;
	}
}

// MW-2008-03-27: [[ Bug 5093 ]] Rewritten to more correctly insert blocks around
//   imagesource characters.
OXTBlock *OXTParagraph::indextoblock(findex_t tindex, Boolean forinsert, bool for_navigation)
{
	if (blocks == NULL)
		inittext();
	
	if (forinsert)
	{
		OXTBlock *t_block;
		t_block = blocks;
		findex_t i, l;
		do
		{
			OXTBlock *t_next_block;
			t_next_block = t_block -> next() != blocks ? t_block -> next() : NULL;
			
			bool t_next_block_is_null;
			t_next_block_is_null = t_next_block != NULL && t_next_block -> GetLength() == 0;
			
			t_block -> GetRange(i, l);
			// If we are at the end of a block, and the next block is empty then
			// we want to insert into that block.
			if (tindex >= i && (tindex < i + l || (tindex == i + l && !t_next_block_is_null)))
			{
				// If this block hasn't got an image source, then its the
				// one we want.
				if (t_block -> getimagesource() == NULL)
					return t_block;

				if (tindex == i)
				{
					// If we are inserting at the beginning of the image source block
					// then we may need to insert a new block before it if we are the
					// first
					if (t_block == blocks)
					{
                        OXTExecContext ctxt(nil, nil, nil);
						OXTBlock *t_new_block;
						t_new_block = new (nothrow) OXTBlock(*t_block);
                        t_new_block -> SetImageSource(ctxt, kOXTEmptyString);

						// MW-2012-02-14: [[ FontRefs ]] If the block is open, pass in the parent's
						//   fontref so it can compute its.
						// MW-2012-03-13: [[ Bug 10082 ]] Make sure we are open before opening the
						//   block.
						if (opened)
							t_new_block -> open(parent -> getfontref());

						t_new_block -> SetRange(i, 0);
						t_new_block -> insertto(blocks);
						return t_new_block;
					}

					// This should never happen as the previous block would have been
					// processed and returned.
					assert(false);
					return t_block -> prev();
				}
				else
				{
					// If we are inserting at the end of the image source block,
					// then we may need to insert a new block if there are no more.
					if (t_block -> next() == blocks)
					{
                        OXTExecContext ctxt(nil, nil, nil);
						OXTBlock *t_new_block;
						t_new_block = new (nothrow) OXTBlock(*t_block);
                        t_new_block -> SetImageSource(ctxt, kOXTEmptyString);

						// MW-2012-02-14: [[ FontRefs ]] If the block is open, pass in the parent's
						//   fontref so it can compute its.
						// MW-2012-03-13: [[ Bug 10082 ]] Make sure we are open before opening the
						//   block.
						if (opened)
							t_new_block -> open(parent -> getfontref());

						t_new_block -> SetRange(i + l, 0);
						t_block -> append(t_new_block);
						return t_new_block;
					}

					// Otherwise just insert into the next block
					return t_block -> next();
				}
			}
			t_block = t_block -> next();
		}
		while(t_block != blocks);

		// In theory we shouldn't be able to get here since the entire range of
		// characters should be covered by blocks. Return the last block just in
		// case though.
		assert(false);
		return blocks -> prev();
	}

	if (tindex == PARAGRAPH_MAX_LEN)
		tindex = 0;

	OXTBlock *bptr = blocks;
	findex_t i, l;
	do
	{
		bptr->GetRange(i, l);
		if (tindex >= i && tindex <= i + l)
		{
			if (tindex == i + l && (!for_navigation || !moving_forward) && bptr->next() != blocks)
				bptr = bptr->next();
			return bptr;
		}
		bptr = bptr->next();
	}
	while (bptr != blocks);
	return blocks->prev();
}

// MW-2014-05-28: [[ Bug 12303 ]] Special-case added for when setting 'text' of field chunks. If
//   'preserve_if_zero' is true, then 'this' paragraph's styles are preserved even if it has no
//   text. This is used in the case of 'set the text of <chunk>' to ensure that paragraph properties
//   of the first paragraph the text is set in do not get clobbered.
void OXTParagraph::join(bool p_preserve_zero_length_styles_if_zero)
{
	if (blocks == NULL)
		inittext();

	OXTParagraph *pgptr = next();
	
	// MW-2012-01-07: If the current paragraph is empty and has no attrs, then copy
	//   the next paragraphs attrs.
	// MW-2012-08-31: [[ Bug 10344 ]] If the textsize is 0 then always take the next
	//   paragraphs attrs.
	if (!p_preserve_zero_length_styles_if_zero && gettextlength() == 0)
	// MW-2014-05-28: [[ Bug 12303 ]] If the textsize is 0 and we don't want to preserve the style
    //   changes, then copy the next paragraph's.
		copyattrs(*pgptr);

	// MW-2006-04-13: If the total new text size is greater than 65536 - 34 we just delete the next paragraph
	uint4 t_new_size;
	t_new_size = gettextlengthcr() + pgptr -> gettextlength();;
	if (t_new_size > PARAGRAPH_MAX_LEN - PG_PAD - 1)
	{
		delete pgptr;
		return;
	}

	// (Without the memory for it the next paragraph stays one of its own)
	findex_t t_length = OXTStringGetLength(*m_text);
	if (!OXTStringAppend(*m_text, *pgptr->m_text))
	{
		OXTNoMemoryTellScript();
		return;
	}
	focusedindex = t_length;

	OXTBlock *bptr = blocks->prev();
	bptr->append(pgptr->blocks);
	bptr = pgptr->blocks;
	do
	{
		bptr->MoveRange(focusedindex, 0);
		bptr->setparent(this);
		bptr = bptr->next();
	}
	while (bptr != blocks);
	
	pgptr->blocks = NULL;
	delete pgptr;
	clearzeros();
	deletelines();
	
	// MP-2013-09-02: [[ FasterField ]] Joining two paragraphs requires layout.
	needs_layout = true;
}

bool OXTParagraph::split() //split paragraphs on return
{
    return split(focusedindex);
}

bool OXTParagraph::split(findex_t p_position)
{
	findex_t skip = 0;
	
    // Reinstate original check for the presence of '\n' after the split.
    // We believe this check was there as previously when importing text
    // into a field, it would be set in a paragraph and then the paragraph
    // would be iteratively split - which entailed removing the \n's.
    // The 'm_text' field of a paragraph should never contain '\n' now so
    // whilst we leave this check in (to be on the safe side) it should never
    // trigger - hence the assert.
    if ((uindex_t)p_position < OXTStringGetLength(*m_text) && GetCodepointAtIndex(p_position) == '\n')
    {
        OXTAssert(false);
        skip = IncrementIndex(p_position) - p_position;
    }
    
	OXTParagraph *pgptr = new (nothrow) OXTParagraph;
	pgptr->parent = parent;

	// MW-2012-01-25: [[ ParaStyles ]] Copy the attributes from the first para.
	pgptr -> copyattrs(*this);
	// MW-2012-11-20: [[ ParaListIndex]] When splitting a paragraph we don't copy the
	//   list index.
	pgptr -> setlistindex(0);

	if (!OXTStringIsEmpty(*m_text))
	{
		// The shorter part is copied, and the longer one keeps the block that the text is in. (It was
		// the second part always. When many lines were put before a long text, it was copied for each
		// of them, and each kept a block with room for all of it.)
		OXTRange t_first = OXTRangeMake(0, p_position);
		OXTRange t_second = OXTRangeMakeMinMax(p_position, OXTStringGetLength(*m_text));
		bool t_is_first_shorter = t_first . length < t_second . length;
		pgptr->m_text.Reset();
		if (OXTStringMutableCopySubstring(*m_text, t_is_first_shorter ? t_first : t_second, &pgptr->m_text) &&
			OXTStringSubstring(*m_text, t_is_first_shorter ? t_second : t_first))
		{
			if (t_is_first_shorter)
			{
				OXTStringRef t_text = m_text.Take();
				m_text.Give(pgptr->m_text.Take());
				pgptr->m_text.Give(t_text);
			}
		}
		else
		{
			// Without the memory for it the text stays here, and the next paragraph
			// has none
			OXTNoMemoryTellScript();
			pgptr->m_text.Reset();
			OXTMust(OXTStringCreateMutable(0, &pgptr->m_text));
			pgptr->inittext();
			if (opened)
				pgptr->open(parent -> getfontref());
			append(pgptr);
			return false;
		}
	}

	// Trim the block containing the split so that it ends at the split point
    OXTBlock *bptr = indextoblock(p_position, False);
	findex_t i, l;
	bptr->GetRange(i, l);
	
	// Create a new block to cover the range from the split point to the end
	// of the original block.
	// OXT-Beyond: copied before the block is trimmed, as every other split
	//   of a block copies it first. Trimmed to nothing (a split at its start,
	//   a return put before its first char), a block with an image frees all
	//   its attributes (Bug 13082), and the copy made after that took none
	//   of them: the char that moved to the new paragraph lost its
	//   imageSource, and its font, colours, link and metadata with it
	//   (openxtalk.org p=25422). The block that stays behind is
	//   trimmed and freed as before.
	OXTBlock *tbptr = new (nothrow) OXTBlock(*bptr);
    bptr->MoveRange(0, p_position - (i + l));
	bptr->append(tbptr);
	blocks->splitat(tbptr);
	pgptr->blocks = tbptr;
	tbptr->setparent(pgptr);
    tbptr->SetRange(0, (i + l) - p_position - skip);
	tbptr = tbptr->next();
	
	// Adjust the blocks after the split as they now belong to the new
	// paragraph (and therefore have different indices, too).
	while (tbptr != pgptr->blocks)
	{
		tbptr->setparent(pgptr);
        tbptr->MoveRange(-(p_position + skip), 0);
		tbptr->setparent(pgptr);
		tbptr = tbptr->next();
	}

    // Set the focusedindex at the right position
    if ((uindex_t)focusedindex >= OXTStringGetLength(*m_text))
    {
        pgptr -> focusedindex = focusedindex - OXTStringGetLength(*m_text);
        focusedindex = 0;
    }
	
	// MW-2012-02-14: [[ FontRefs ]] If the block is open, pass in the parent's
	//   fontref so it can compute its.
	if (opened)
	{
		pgptr->open(parent -> getfontref());
		
		// OXT-Beyond: the blocks that moved were open already, so this opened
		//   them once more, and one that is open twice takes no new font: set
		//   for a text that began before such a block, the font, size and style
		//   changed only up to it, and stayed as they were from there on, in
		//   LiveCode too. Nor did such a block let go of its image when the
		//   card closed.
		for (tbptr = pgptr->blocks->next(); tbptr != pgptr->blocks; tbptr = tbptr->next())
			tbptr->close();
	}
	append(pgptr);
	deletelines();
	
	// MP-2013-09-02: [[ FasterField ]] Splitting a paragraph requires layout.
	needs_layout = true;
	return true;
}

void OXTParagraph::deletestring(findex_t si, findex_t ei, OXTFieldStylingMode p_styling_mode)
{
	OXTBlock *sbptr = indextoblock(si, False);
	OXTBlock *ebptr = indextoblock(ei, False);
	
	// Don't try to remove text beyond the end of the paragraph
	if (ei > gettextlength())
		return;
	
	// Excise the deleted range from the paragraph text, and then from its blocks.
	// (A text that is somebody else's too is copied for that: without the memory for it
	// nothing is deleted.)
	if (!OXTStringRemove(*m_text, OXTRangeMakeMinMax(si, ei)))
	{
		OXTNoMemoryTellScript();
		return;
	}
	
	findex_t length = ei - si;
	if (focusedindex >= ei)
		focusedindex -= length;
	else
		if (focusedindex > si)
			focusedindex = si;
	startindex = endindex = originalindex = focusedindex;
	
	// If the styling mode is 'from after' then we must ensure that at si
	// the style is the same as the first char in the deleted string. To
	// acheive this we insert a zero length block with the same style as
	// the char after si. If si is within a block (not at the start) then
	// we don't need to do anything.
	if (p_styling_mode == kOXTFieldStylingFromAfter)
	{
		if (si == sbptr -> GetOffset())
		{
			sbptr -> split(si);
			if (ebptr == sbptr)
				ebptr = sbptr -> next();
			sbptr = sbptr -> next();
		}
	}
	
	// If the styling mode is 'none' then we must ensure that at si
	// there is a block with no style. This involves splitting sbptr at
	// si (if it is not at the start) and then inserting a plain OXTBlock.
	if (p_styling_mode == kOXTFieldStylingNone)
	{
		if (si != sbptr -> GetOffset())
		{
			sbptr -> split(si);
			if (ebptr == sbptr)
				ebptr = sbptr -> next();
			sbptr = sbptr -> next();
		}
		OXTBlock *t_empty_block;
		t_empty_block = new (nothrow) OXTBlock;
		t_empty_block -> setparent(this);
		t_empty_block -> SetRange(si, 0);
		if (sbptr == blocks)
			t_empty_block -> insertto(blocks);
		else
			sbptr -> prev() -> append(t_empty_block);
		if (opened)
			t_empty_block -> open(getparent() -> getfontref());
	}
	
	// We want to make sure we clear all zero blocks *apart* from one
	// inserted to enforce the styling mode - the place we want to
	// remove them from is always sbptr at this point.
	OXTBlock *t_clear_zeros_from;
	t_clear_zeros_from = sbptr;
	
	if (sbptr == ebptr)
	{
		// If the start block and the end block are the same block, the range
		// adjustment is nearly trivial.
		sbptr->MoveRange(0, -length);
		sbptr = sbptr->next();
	}
	else
	{
		// A range of blocks is affected
		findex_t i, l;
		sbptr->GetRange(i, l);
		findex_t ld = 0;
		
		if (i != si)
		{
			// If the range to be removed does not start on a block boundary,
			// the first affected block needs to be shortened.
			ld = l - (si - i);
			sbptr->MoveRange(0, -ld);
			sbptr = sbptr->next();
		}
		else
			t_clear_zeros_from = ebptr;
		
		sbptr->GetRange(i, l);
		while (sbptr != ebptr)
		{
			// These blocks are entirely convered by the range to be removed
			// and can be dropped with no adjustment required.
			ld += l;
			if (sbptr == blocks)
			{
				// Removing the first block of this paragraph so the head block
				// pointer needs to be adjusted.
				OXTBlock *tsbptr = blocks->remove(blocks);
				delete tsbptr;
				sbptr = blocks;
			}
			else
			{
				// Not the first block in the block list
				OXTBlock *tsbptr = sbptr->remove(sbptr);
				delete tsbptr;
			}
			sbptr->GetRange(i, l);
		}
		
		// We are now at the last affected block.
		sbptr->MoveRange(-ld, ld - length);
		sbptr = sbptr->next();
	}
	
	// All blocks after the deleted text also require updates
	while (sbptr != blocks)
	{
		sbptr->MoveRange(-length, 0);
		sbptr = sbptr->next();
	}
	
	// Eliminate any zero length blocks *after* one we might have ensured
	// is present for styling purposes.
	clearzeros(t_clear_zeros_from);
	
	state |= PS_LINES_NOT_SYNCHED;
	
	// MP-2013-09-02: [[ FasterField ]] Deleting a string requires layout.
	needs_layout = true;
}

OXTParagraph *OXTParagraph::copystring(findex_t si, findex_t ei)
{
	// The string is copied by duplicating this paragraph and then removing all
	// text outside of the range [si, ei). This preserves all attributes, etc
	OXTParagraph *pgptr = Copy(*this);
	if (pgptr == nil)
		return nil;
	
	bool t_is_copied = true;
	if ((uindex_t)ei != OXTStringGetLength(*m_text))
	{
		// Discard any text after the desired end index,
		pgptr->focusedindex = ei;
		t_is_copied = pgptr->split();
		OXTParagraph *tptr = pgptr->next()->remove(pgptr);
		delete tptr;
	}
	
	if (t_is_copied && si != 0)
	{
		// Discard any text before the desired start index
		pgptr->focusedindex = si;
		t_is_copied = pgptr->split();
		pgptr = pgptr->next();
		OXTParagraph *tptr = pgptr->prev()->remove(pgptr);
		delete tptr;
	}
	
	if (!t_is_copied)
	{
		delete pgptr;
		return nil;
	}
	return pgptr;
}

//delete selectedtext in paragraph
void OXTParagraph::deleteselection()
{
	if (startindex != endindex)
	{
		focusedindex = startindex;
		deletestring(startindex, endindex);
	}
	startindex = endindex = originalindex = PARAGRAPH_MAX_LEN;
	state &= ~PS_HILITED;
}

//copy selectedtext
OXTParagraph *OXTParagraph::copyselection()
{
	OXTParagraph *t_paragraph;
	t_paragraph = copystring(startindex, endindex);
	// MW-2012-01-25: [[ ParaStyles ]] If the beginning of the para was not
	//   copied, then clear the attrs.
	// MW-2012-02-21: [[ Bug 10685 ]] Changing previous design decision, since paragraph
	//   attributes are elided in an appropriate way on paste, it doesn't make sense to
	//   strip them on copy.
	//if (startindex != 0)
	//	t_paragraph -> clearattrs();
	return t_paragraph;
}

// MW-2012-02-13: [[ Unicode Block ]] This variant of finsert assumes that the incoming
//   text contains no line-breaks.
void OXTParagraph::finsertnobreak(OXTStringRef p_string, OXTRange t_range)
{
	// If the byte length exceeds the space we have, truncate it.
	uindex_t t_new_length, t_cur_length;
	t_new_length = t_range.length;
	t_cur_length = OXTStringGetLength(*m_text);
	if (t_new_length >= PARAGRAPH_MAX_LEN - t_cur_length - 1)
	{
		t_new_length = PARAGRAPH_MAX_LEN - t_cur_length - 1;
	}

	if (t_new_length > 0)
	{
		// Get the block we want to insert into.
		OXTBlock *t_block;
		t_block = indextoblock(focusedindex, True);
		
		// Insert the new text into the appropriate spot of the paragraph text
		// TODO: truncation if the paragraph would be too long
		if (!OXTStringInsertSubstring(*m_text, focusedindex, p_string, t_range))
		{
			OXTNoMemoryTellScript();
			return;
		}

		// The block containing the insert and subsequent blocks need to have
		// their indices updated to account for the new text.
		t_block -> MoveRange(0, t_new_length);
		t_block = t_block -> next();
		while(t_block != blocks)
		{
			t_block -> MoveRange(t_new_length, 0);
			t_block = t_block -> next();
		}

		// Move the focusedindex to the end of the insert.
        focusedindex += t_new_length;
    }
    
    // New text so a re-layout is necessary
    needs_layout = true;
}

// MW-2012-02-13: [[ Block Unicode ]] New implementation of finsert which understands unicodeness.
Boolean OXTParagraph::finsertnew(OXTStringRef p_string)
{
	Boolean t_need_recompute;
	t_need_recompute = False;

	OXTParagraph *t_paragraph;
	t_paragraph = this;

	// Loop through the string, inserting each line into a separate paragraph.
	uindex_t t_length;
	t_length = OXTStringGetLength(p_string);
	findex_t t_index = 0;
	// (Whoever has much to insert has asked for the memory before, and this is never why it ends)
	while((uindex_t)t_index < t_length && OXTOrTellScript(OXTMemoryHasRoom()))
	{
		findex_t t_nextpara;
		if (TextFindNextParagraph(p_string, t_index, t_nextpara))
		{
            // We found a line-break, so insert it into the current paragraph and then split at
			// the end.
			OXTRange t_range = OXTRangeMakeMinMax(t_index, t_nextpara - 1);
            t_paragraph -> finsertnobreak(p_string, t_range);
			t_paragraph -> split();
			t_paragraph = t_paragraph -> next();

			// Advance beyond the paragraph break codepoint
			t_index = t_nextpara;
			
			t_need_recompute = True;
		}
		else
		{
			// We didn't find a line-break, so insert the string into the current paragraph and
			// we must be done.
			t_paragraph -> finsertnobreak(p_string, OXTRangeMakeMinMax(t_index, t_length));
			t_index = t_length;
		}
	}

	// MW-2012-02-27: [[ Bug 10028 ]] When editing text that falls before a tab-stop, no
	//   redraw will occur as the length of the line won't change in most circumstances.
	// OXT-Beyond: only while the lines still match the blocks. Once text has
	//   been deleted (deletestring, as "replace ... in field" does before it
	//   inserts) they may hold blocks it freed, and asking them their ranges
	//   read freed memory. They are laid out again from the blocks before they
	//   are drawn (flow and noflow make them anew), so they need no marking.
	if (lines != nil && (state & PS_LINES_NOT_SYNCHED) == 0)
	{
		// Make sure we mark the lines of the initial paragraph so they redraw on reflow.
		// OXT-Beyond: (their width was set to 0 for that, and nobody knew any more
		//   whether this had been the widest paragraph)
		OXTLine *t_line;
		t_line = lines;
		do
		{
			// If the range of the line touches [focusedindex, focusedindex+length)
			// then force it to be redrawn
			findex_t i, l;
			t_line -> GetRange(i, l);
			if ((uindex_t)i < focusedindex + t_length && i + l >= focusedindex)
				t_line -> setnewtext();
			
			t_line = t_line -> next();
		}
		while(t_line != lines);
	}
	
	// Make sure the last paragraph we created has its focusedindex set to the
	// end.
	t_paragraph -> startindex = t_paragraph -> endindex = t_paragraph -> originalindex = t_paragraph -> focusedindex;

	// If we added new paragraphs then we must recompute, in this case reset the
	// selection of the first paragraph to unset.
	if (t_need_recompute)
	{
		startindex = endindex = originalindex = PARAGRAPH_MAX_LEN;
		focusedindex = 0;
	}

	// OXT-Beyond: whether the lines have blocks that a deletion before this freed is
	//   still so. That was forgotten here, and setselectionindex then asked those
	//   blocks for their ranges.
	state &= PS_HILITED | PS_LINES_NOT_SYNCHED;

	return t_need_recompute;
}

int2 OXTParagraph::fdelete(Field_translations type, OXTParagraph *&undopgptr)
{
	findex_t si = focusedindex;
	findex_t ei = focusedindex;
	OXTBlock *bptr = indextoblock(focusedindex, False);
	findex_t bindex, blength;
	bptr->GetRange(bindex, blength);
	switch (type)
	{
    case FT_DELBSUBCHAR:
    {
		if (focusedindex == 0)
			return -1;
            
        // Because we are deleting a subchar, we need to decompose the current char
        findex_t t_charstart, t_charend;
        t_charstart = PrevChar(focusedindex);
        t_charend = focusedindex;
        
        // Get the bit of text we need to decompose and do so
        OXTAutoStringRef t_composed, t_decomposed;
        OXTRange t_range;
        t_range = OXTRangeMakeMinMax(t_charstart, t_charend);
        OXTMust(OXTStringCopySubstring(*m_text, t_range, &t_composed));
        OXTMust(OXTStringNormalizedCopyNFD(*t_composed, &t_decomposed));
        
        // Replace the character with its decomposed form. This requires adjusting
        // all the blocks to alter their indices.
        if (!OXTStringReplace(*m_text, t_range, *t_decomposed))
        {
            // (As if it were done, with nothing to undo)
            OXTNoMemoryTellScript();
            undopgptr = nil;
            return 0;
        }
        
        findex_t t_delta = OXTStringGetLength(*t_decomposed) - OXTStringGetLength(*t_composed);
        OXTBlock *t_bptr = indextoblock(t_charstart, False);
        t_bptr->MoveRange(0, t_delta);
        while ((t_bptr = t_bptr->next()) != blocks)
        {
            t_bptr->MoveRange(t_delta, 0);
        }
        
        focusedindex += t_delta;
        startindex += t_delta;
        endindex += t_delta;
        originalindex += t_delta;
        ei += t_delta;
        
        // After all that has been done, we want to delete a single codepoint
		si = DecrementIndex(focusedindex);
		break;
    }
    case FT_DELBCHAR:
        if (focusedindex == 0)
            return -1;
        si = PrevChar(focusedindex);
        break;
	case FT_DELBWORD:
		if (focusedindex == 0)
			return -1;
		si = StartOfPrevWord(focusedindex);
		break;
	case FT_DELFCHAR:
		if (focusedindex == gettextlength())
			return 1;
		ei = NextChar(focusedindex);
		break;
	case FT_DELFWORD:
		if (focusedindex == gettextlength())
			return 1;
		ei = EndOfNextWord(focusedindex);
		break;
	case FT_DELBOL:
		{
			// MW-2012-09-19: [[ Bug 9500 ]] Cmd-Backspace on Mac should delete to
			//   the beginning of line.
			
			// Get the line containing the focusedindex.
			OXTLine *t_line;
			t_line = indextoline(focusedindex);
			
			// Get the line's start index and length.
			findex_t i, l;
			t_line -> GetRange(i, l);
			
			// Set the first char to delete to the line's start index.
			si = i;
		}
		break;
	case FT_DELEOP:
		ei = gettextlength();
		break;
	default:
		break;
	}
	undopgptr = copystring(si,ei);
	deletestring(si, ei);
	focusedindex = si;
	if ((state & PS_LINES_NOT_SYNCHED) == 0)
	{
		OXTLine *lptr = indextoline(focusedindex);
		lptr->makedirty();
	}
	return 0;
}

// Whether the char at this index belongs to a word, with letters or digits in it
bool OXTParagraph::IsInWord(findex_t p_index)
{
    if (p_index >= gettextlength())
        return false;

    findex_t t_end = NextWord(p_index);
    for (findex_t i = PrevWord(NextChar(p_index)); i < t_end; i = IncrementIndex(i))
    {
        codepoint_t t_char = GetCodepointAtIndex(i);
        if (OXTUnicodeIsAlphabetic(t_char) || OXTUnicodeIsDigit(t_char))
            return true;
    }
    return false;
}

// OXT-Beyond: the word that the index is in, or at, is the next one and the previous one as well. From before its
// last letter the keys went to the end of the word after it, and deleted that too, and from behind its first letter
// to the end of the word before it. So a word of one letter was none to them (inherited from LiveCode).
findex_t OXTParagraph::EndOfNextWord(findex_t p_in)
{
    if (IsInWord(p_in))
        return NextWord(p_in);

    findex_t t_length = gettextlength();
    findex_t t_index = NextChar(p_in);

    // TODO: is this necessary with the ICU break iterator?
    while (t_index < t_length && TextIsWordBreak(GetCodepointAtIndex(t_index)))
        t_index = NextChar(t_index);

    return NextWord(t_index);
}

findex_t OXTParagraph::StartOfPrevWord(findex_t p_in)
{
    findex_t t_index = PrevChar(p_in);

    // TODO: is this necessary with the ICU break iterator?
    while (t_index != 0 && TextIsWordBreak(GetCodepointAtIndex(t_index)))
        t_index = PrevChar(t_index);

    return PrevWord(IsInWord(t_index) ? NextChar(t_index) : t_index);
}

// Whether the text is seen from left to right in its own order, all of it
bool OXTParagraph::IsSeenInOrder() const
{
    for (OXTBlock *bptr = blocks; bptr != NULL; bptr = bptr->next() != blocks ? bptr->next() : NULL)
        if (bptr->is_rtl())
            return false;
    return getbasetextdirection() != kOXTTextDirectionRTL;
}

// Whether the text goes on to the right: with its next cell, or where there are none with the next words
bool OXTParagraph::IsReadToRight() const
{
    // (A field that leaves the direction to the text puts the cells from left to right)
    OXTTextDirection t_direction = getbasetextdirection();
    uindex_t t_tab;
    if (t_direction == kOXTTextDirectionAuto && !OXTStringFirstIndexOfChar(*m_text, '\t', 0, kOXTStringOptionCompareExact, t_tab))
        return OXTBidiFirstStrongIsolate(*m_text, 0) == 0;
    return t_direction != kOXTTextDirectionRTL;
}

// The block that is seen to the right or to the left of this one. It is in the cell or the line beside that of
// this one when this one is seen at the edge of its own, and nil at the edge of the paragraph.
OXTBlock *OXTParagraph::GetBlockBeside(OXTBlock *p_block, bool p_to_right) const
{
    OXTBlock *t_beside = p_block->GetBlockBeside(p_to_right);
    if (t_beside != nil)
        return t_beside;

    bool t_onwards = p_to_right == IsReadToRight();
    OXTSegment *t_segment = p_block->GetSegment();
    if (t_segment == (t_onwards ? segments->prev() : segments))
        return nil;
    return (t_onwards ? t_segment->next() : t_segment->prev())->GetBlockAtEdge(!p_to_right);
}

// Takes the index over the next char or word in the direction of the block that it is in. That can go on in the
// block beside it (a letter and its accent can have two styles), but not where the text goes the other way from
// there: what comes next in the text is seen elsewhere then. x_block becomes the block that the index is in.
// Returns whether there was a char or a word.
bool OXTParagraph::MoveOver(bool p_to_right, bool p_by_words, OXTBlock*& x_block, findex_t& x_index)
{
    bool t_forward = p_to_right != x_block->is_rtl();
    findex_t t_to;
    if (p_by_words)
        t_to = t_forward ? EndOfNextWord(x_index) : StartOfPrevWord(x_index);
    else
        t_to = t_forward ? NextChar(x_index) : PrevChar(x_index);
    while (t_forward ? t_to > x_block->GetEdge(true) : t_to < x_block->GetEdge(false))
    {
        OXTBlock *t_beside = GetBlockBeside(x_block, p_to_right);
        if (t_beside == nil || t_beside->is_rtl() != x_block->is_rtl()
            || t_beside->GetEdge(!t_forward) != x_block->GetEdge(t_forward))
        {
            t_to = x_block->GetEdge(t_forward);
            break;
        }
        x_block = t_beside;
    }

    bool t_was_one = !p_by_words;
    for (findex_t i = OXTMin(x_index, t_to); !t_was_one && i < OXTMax(x_index, t_to); i = IncrementIndex(i))
        t_was_one = !TextIsWordBreak(GetCodepointAtIndex(i));
    x_index = t_to;
    return t_was_one;
}

// Puts the insertion point to this index of the block, or takes it on from there over a char or a word to the
// right or to the left, as the text is seen: each block is gone through in its own direction, and at its edge it
// goes on in the block beside it. Returns whether it came to another place. (That can have the same index: the
// edge of a word of Hebrew is one place at the end of the text before it, and one at its own start)
bool OXTParagraph::MoveAsSeen(bool p_to_right, bool p_by_words, bool p_is_there, OXTBlock *p_block, findex_t p_index)
{
    uindex_t t_places = 0;
    bool t_same_place = false;
    for (;;)
    {
        if (!t_same_place && !p_block->IsSeenInNextSegment(p_index))
        {
            t_places++;
            focusedindex = p_index;
            moving_forward = p_index == p_block->GetEdge(true);
            if (p_is_there)
                break;
            t_same_place = true;
        }

        bool t_forward = p_to_right != p_block->is_rtl();
        if (p_index == p_block->GetEdge(t_forward))
        {
            OXTBlock *t_beside = GetBlockBeside(p_block, p_to_right);
            if (t_beside == nil)
                break;
            // (Two blocks beside each other have one place there, whatever the index is at each. From one cell or
            // line to the next is a move by itself, as it is over the tab between them)
            if (t_beside->GetSegment() != p_block->GetSegment())
            {
                t_same_place = false;
                p_is_there = p_is_there || !p_by_words;
            }
            p_block = t_beside;
            p_index = t_beside->GetEdge(p_to_right == t_beside->is_rtl());
        }
        else
        {
            findex_t t_from = p_index;
            bool t_was_one = MoveOver(p_to_right, p_by_words, p_block, p_index);
            // (A line break between letters of Hebrew is seen in the midst of its line or at the start of it. It has no
            // width, so it is nothing to go over)
            findex_t t_first = OXTMin(t_from, p_index);
            if (OXTMax(t_from, p_index) - t_first > 1 || GetCodepointAtIndex(t_first) != '\v')
            {
                p_is_there = p_is_there || t_was_one;
                t_same_place = false;
            }
        }
    }
    return t_places > 1;
}

// OXT-Beyond: the last block of a cell was never found beside another one, so there was no way out of Hebrew or
// Arabic into the text behind it, and the edge of a line or a cell led back into it (inherited from LiveCode).
uint1 OXTParagraph::fmovefocus_visual(Field_translations type)
{
    bool t_to_right = type == FT_RIGHTCHAR || type == FT_RIGHTWORD;
    bool t_by_words = type == FT_LEFTWORD || type == FT_RIGHTWORD;
    if ((!t_to_right && !t_by_words && type != FT_LEFTCHAR) || IsSeenInOrder())
        return fmovefocus(type, true);

    if (lines == NULL)
        noflow();

    moving_left = !t_to_right;

    // (The block that the insertion point is seen in: one that is empty has no place, but that of a line break at the
    // start of the next line has one there: see OXTSegment::Fit)
    OXTBlock *t_block = indextoblock(focusedindex, false, true);
    if (t_block->IsSeenInNextSegment(focusedindex))
        t_block = t_block->GetSegment()->next()->GetFirstBlock();
    if (!moving_forward || t_block != t_block->GetSegment()->GetFirstBlock())
        while (t_block->GetLength() == 0 && t_block != t_block->GetSegment()->GetLastBlock())
            t_block = t_block->next();

    if (MoveAsSeen(t_to_right, t_by_words, false, t_block, focusedindex))
        return FT_UNDEFINED;
    return t_to_right == IsReadToRight() ? FT_FORWARDCHAR : FT_BACKCHAR;
}

// When a key to the right or to the left comes here from the paragraph above or below, and goes on in the same
// direction as the text, it comes to the edge that it meets first.
void OXTParagraph::EnterAsSeen(bool p_to_right, bool p_from_above)
{
    if (IsSeenInOrder() || (p_to_right == IsReadToRight()) != p_from_above)
        return;

    if (lines == NULL)
        noflow();

    OXTBlock *t_block = (p_from_above ? segments : segments->prev())->GetBlockAtEdge(!p_to_right);
    MoveAsSeen(p_to_right, false, true, t_block, t_block->GetEdge(p_to_right == t_block->is_rtl()));
}

// Whether a key to the right or to the left goes from a selection, which starts here, to the end of it in the text
// and not to its start: it goes to the one that is seen on its side. Where the text turns, an end is seen at two
// places. It comes to the one at the edge of what is selected.
bool OXTParagraph::GoesToEndOfSelection(bool p_to_right, bool p_ends_here)
{
    // (From one line to another, what counts is the way that they are read)
    bool t_to_end = p_to_right == IsReadToRight();
    if (!p_ends_here || IsSeenInOrder())
        return t_to_end;

    if (lines == NULL)
        noflow();

    findex_t t_start, t_end;
    getselectionindex(t_start, t_end);
    OXTLine *t_line = indextoline(t_start);
    coord_t t_left, t_right;
    bool t_right_to_left;
    if (indextoline(t_end) != t_line || !t_line->GetExtents(t_start, t_end, t_left, t_right, t_right_to_left))
        return t_to_end;

    // (Two places that are less than this apart are one)
    const coord_t kNear = 0.5f;
    bool t_found = false, t_found_end = t_to_end;
    coord_t t_farthest = 0;
    for (int i = 0; i < 4; i++)
    {
        bool t_is_end = (i < 2) == t_to_end;
        bool t_forward = (i % 2 == 0) == t_is_end;
        coord_t t_x = t_line->GetCursorXPrimary(t_is_end ? t_end : t_start, t_forward);
        if (t_x < t_left - kNear || t_x > t_right + kNear)
            continue;
        if (t_found && (p_to_right ? t_x < t_farthest + kNear : t_x > t_farthest - kNear))
            continue;
        t_found = true;
        t_farthest = t_x;
        t_found_end = t_is_end;
        moving_forward = t_forward;
    }
    return t_found_end;
}

uint1 OXTParagraph::fmovefocus(Field_translations type, bool p_force_logical)
{
    // Get the cursor movement style of the parent field
    bool t_visual_movement;
    t_visual_movement = parent->IsCursorMovementVisual();
    if (!p_force_logical && t_visual_movement)
       return fmovefocus_visual(type);

    // Using logical ordering so translate the type
    OXTBlock *bptr = indextoblock(focusedindex, false, true);
    switch (type)
    {
        case FT_LEFTCHAR:
            moving_left = !bptr -> is_rtl();
            type = FT_BACKCHAR;
            break;
            
        case FT_LEFTWORD:
            moving_left = !bptr -> is_rtl();
            type = FT_BACKWORD;
            break;
            
        case FT_RIGHTCHAR:
            moving_left = bptr -> is_rtl();;
            type = FT_FORWARDCHAR;
            break;
            
        case FT_RIGHTWORD:
            moving_left = bptr -> is_rtl();
            type = FT_FORWARDWORD;
            break;

		default:
			/* Field translations that don't require RTL fix-ups */
			break;
    }

    findex_t oldfocused = focusedindex;
    uindex_t t_length = gettextlength();
	switch (type)
	{
	case FT_BACKCHAR:
        moving_forward = false;
		if (focusedindex == 0)
			return FT_BACKCHAR;
		focusedindex = PrevChar(focusedindex);
		break;
	case FT_BACKWORD:
		// MW-2012-11-14: [[ Bug 10504 ]] Corrected loop to ensure the right chars
		//   are accessed when dealing with Unicode blocks.
        moving_forward = false;
		if (focusedindex == 0)
			return FT_BACKCHAR;
        focusedindex = StartOfPrevWord(focusedindex);
		break;
	case FT_FORWARDCHAR:
        moving_forward = true;
        if ((uindex_t)focusedindex == t_length)
			return FT_FORWARDCHAR;
		focusedindex = NextChar(focusedindex);
		break;
	case FT_FORWARDWORD:
        moving_forward = true;
        if ((uindex_t)focusedindex == t_length)
			return FT_FORWARDCHAR;
        focusedindex = EndOfNextWord(focusedindex);
		break;
	case FT_BOS:
        if (focusedindex)
            focusedindex = DecrementIndex(focusedindex);

        // Skip all the word delimiters that might be before a sentence delimiter
        while (focusedindex && TextIsWordBreak(GetCodepointAtIndex(focusedindex)))
            focusedindex = DecrementIndex(focusedindex);

        // Skip all the sequence of sentence delimiters
        while (focusedindex && IsSentenceEnd(focusedindex))
            focusedindex = DecrementIndex(focusedindex);

        for(;;)
        {
            if (focusedindex == 0)
                break;

            findex_t t_previous_focusedindex;
            t_previous_focusedindex = focusedindex;
            focusedindex = DecrementIndex(focusedindex);
            if (IsSentenceEnd(focusedindex))
            {
                focusedindex = t_previous_focusedindex;
                break;
            }
        }

        // Skip all the word delimiters in the beginning of the sentence
        while ((uindex_t)focusedindex < t_length && TextIsWordBreak(GetCodepointAtIndex(focusedindex)))
            focusedindex = IncrementIndex(focusedindex);

		if (focusedindex == oldfocused)
			return FT_BOS;
		break;
	case FT_EOS:
        // (At the end of a sentence already, it goes to that of the next)
        while ((uindex_t)focusedindex < t_length && IsSentenceEnd(focusedindex))
            focusedindex = IncrementIndex(focusedindex);

        while ((uindex_t)focusedindex < t_length && !IsSentenceEnd(focusedindex))
            focusedindex = IncrementIndex(focusedindex);

		if (focusedindex == oldfocused)
			return FT_EOS;
		break;
	case FT_BOP:
		focusedindex = 0;
		break;
	case FT_LEFTPARA:
		if (focusedindex == 0)
			return FT_LEFTPARA;
		focusedindex = 0;
		break;
	case FT_EOP:
        focusedindex = t_length;
		break;
	case FT_RIGHTPARA:
        if ((uindex_t)focusedindex == t_length)
			return FT_RIGHTPARA;
        focusedindex = t_length;
		break;
	default:
		break;
	}
	return FT_UNDEFINED;
}

// Whether two indexes are seen at one point, as those before and behind a char that has no width
bool OXTParagraph::IsSeenAt(findex_t p_index, findex_t p_other, uint2 fixedheight)
{
	OXTParagraphCursorRect t_rect = getcursorrect(p_index, fixedheight, false);
	OXTParagraphCursorRect t_other = getcursorrect(p_other, fixedheight, false);
	return t_rect.x == t_other.x && t_rect.y == t_other.y;
}

int2 OXTParagraph::setfocus(int4 x, int4 y, uint2 fixedheight,
                           Boolean extend, Boolean extendwords,
                           Boolean extendlines, int2 direction, Boolean first,
                           Boolean last, Boolean deselect)
{
	OXTBlock *bptr;
	findex_t bindex, blength;
	if (y < 0)
	{
		if (extend)
		{
			if (state & PS_FRONT)
			{
				if (first)
					return 0;
				state &= ~PS_HILITED;
				marklines(startindex, endindex);
				startindex = endindex = originalindex = PARAGRAPH_MAX_LEN;
			}
			else
			{
				if (originalindex == PARAGRAPH_MAX_LEN)
				{
					state |= PS_BACK;
					originalindex = gettextlength();
				}
				else
					if (originalindex != gettextlength())
					{
						state &= ~PS_BACK;
						if (extendlines)
							originalindex = gettextlength();
						else if (extendwords && focusedindex >= originalindex)
						{
							// This case is invoked when navigate to a previous paragraph upwards,
							// thus selecting everything before the original index in this paragraph.
							// This loop rounds up the original index to the next word boundary
							bptr = indextoblock(originalindex, False);
							if (originalindex < gettextlength() && !TextIsWordBreak(GetCodepointAtIndex(originalindex)))
								originalindex = findwordbreakafter(bptr, originalindex);
						}
					}
				state |= PS_FRONT;
				focusedindex = startindex = 0;
				endindex = originalindex;
				marklines(startindex, endindex);
			}
		}
		else
		{
			if (deselect)
			{
				state &= ~PS_HILITED;
				if (startindex != endindex)
					marklines(startindex, endindex);
				startindex = endindex = originalindex = PARAGRAPH_MAX_LEN;
			}
			if (first)
			{
				focusedindex = 0;
				return 0;
			}
		}
		return -1;
	}
	else
	{
		int4 height = getheight(fixedheight);
		if (y >= height)
		{
			if (extend)
			{
				if (state & PS_BACK)
				{
					if (last)
						return 0;
					state &= ~PS_HILITED;
					marklines(startindex, endindex);
					startindex = endindex = originalindex = PARAGRAPH_MAX_LEN;
				}
				else
				{
					if (originalindex == PARAGRAPH_MAX_LEN)
					{
						state |= PS_FRONT;
						originalindex = 0;
					}
					else
						if (originalindex != 0)
						{
							state &= ~PS_FRONT;
							if (extendlines)
								originalindex = 0;
							else if (extendwords && focusedindex < originalindex)
							{
								// This clause is invoked when we navigate to the next paragraph, having
								// already selected words before the original. It rounds originalindex down
								// to the beginning of a word.
								bptr = indextoblock(originalindex, False);
								originalindex = findwordbreakbefore(bptr, originalindex);
							}
						}
					state |= PS_BACK;
					focusedindex = endindex = gettextlength();
					startindex = originalindex;
					marklines(startindex, endindex);
				}
			}
			else
			{
				if (deselect)
				{
					state &= ~PS_HILITED;
					if (startindex != endindex)
						marklines(startindex, endindex);
					if (last)
						originalindex = startindex = endindex = focusedindex = gettextlength();
					else
						startindex = endindex = originalindex = PARAGRAPH_MAX_LEN;
				}
				if (last)
					return 0;
			}
			return 1;
		}
	}

	// MW-2012-01-08: [[ ParaStyles ]] Adjust the start of processing to
	//   after any spacing.
	int4 ty;
	ty = computetopmargin();

	ensurelines();
	OXTLine *lptr = lines;
	int32_t theight;
	theight = lptr->GetHeightInParagraph(fixedheight);
	
	// MW-2012-02-27: [[ Bug ]] We count the pixel 'ty + theight' to be part of
	//   the next line, so loop until >= rather than >.
	while (y >= ty + theight && lptr->next() != lines)
	{
		ty += theight;
		lptr = lptr->next();
		theight = lptr->GetHeightInParagraph(fixedheight);
	};

	// MW-2012-01-08: [[ ParaStyles ]] Adjust the x start taking into account
	//   indents, list indents and alignment. (Field to Paragraph so -ve)
    // SN-2014-08-14: [[ Bug 13106 ]] Having a Vgrid discards the line offsets
    if (!getvgrid())
        x -= computelineoffset(lptr);

	findex_t t_index;
	t_index = lptr->GetCursorIndex(OXTU_max(x, 0), False, moving_forward);
	// (A char without a width is gone over at once, but the key never goes back to where it came from)
	if (!keeps_focus || ((t_index > focusedindex) == moving_forward && IsSeenInOrder() && IsSeenAt(t_index, focusedindex, fixedheight)))
		focusedindex = t_index;
	if (extend)
	{
		if (originalindex == PARAGRAPH_MAX_LEN)
		{
			// OXT-Beyond: when whole lines are being selected (extendlines), this
			//   one is selected whole at once. It used to be so only from the
			//   next move of the mouse in it, so a drag that ended with the
			//   move into it copied part of the line.
			if (direction < 0)
			{
				state |= PS_BACK;
				if (extendlines)
					focusedindex = 0;
				startindex = focusedindex;
				originalindex = endindex = gettextlength();
			}
			else
				if (direction > 0)
				{
					state |= PS_FRONT;
					originalindex = startindex = 0;
					endindex = extendlines ? gettextlength() : focusedindex;
					if (extendlines)
						focusedindex = 0;
				}
		}
		else
		{
			marklines(startindex, endindex);
			if (focusedindex < originalindex)
			{
				bptr = indextoblock(focusedindex, False);
				bptr->GetRange(bindex, blength);
				if (extendwords)
				{
					// This clause is invoked when we are moving backwards across
					// words in the same paragraph before the originalindex point.
					// It rounds originalindex up to the end of the word it is in.
					// It then rounds focusedindex down to the beginning of the
					// previous word.
                    // The first time we are moving backwards, originalindex is
                    // at the beginning of the word and endindex at the end.
                    // We simply move originalindex to endindex
                    if (originalindex < endindex)
                        originalindex = endindex;

					bptr = indextoblock(focusedindex, False);
					focusedindex = findwordbreakbefore(bptr, focusedindex);
				}
				if (direction > 0 || first)
					state &= ~PS_FRONT;
				if (extendlines)
				{
					startindex = focusedindex = 0;
					endindex = originalindex = gettextlength();
				}
				else
				{
					startindex = focusedindex;
					if (originalindex > endindex || !(OXTInputGetModifiers() & MS_SHIFT))
						endindex = originalindex;
				}
				if (endindex != gettextlength() || direction < 0)
					state &= ~PS_BACK;
			}
			else
			{
				if (extendwords)
				{
					// This clause is invoked when we are moving forwards across
					// words in the same paragraph after the originalindex point.
					// It rounds focusedindex up to the end of the word it is in.
					// It then rounds originalindex down to the beginning of the
					// word it is in.
					bptr = indextoblock(focusedindex, False);
					if (focusedindex < gettextlength() && !TextIsWordBreak(GetCodepointAtIndex(focusedindex)))
						focusedindex = findwordbreakafter(bptr, focusedindex);

					bptr = indextoblock(originalindex, False);
					if (originalindex != startindex)
                        originalindex = findwordbreakbefore(bptr, originalindex);
				}
				if (direction < 0 || last)
					state &= ~PS_BACK;
				if (extendlines)
				{
					startindex = focusedindex = 0;
					endindex = gettextlength();
				}
				else
				{
					if (originalindex < startindex || !(OXTInputGetModifiers() & MS_SHIFT))
					{
						startindex = originalindex;
						if (extendwords && state & PS_BACK)
							originalindex = endindex;
					}
					endindex = focusedindex;
				}
				if (startindex > endindex)
					startindex = endindex;
				if (startindex != 0 || direction > 0)
					state &= ~PS_FRONT;
			}
		}
		marklines(startindex, endindex);
	}
	else
	{
		if (startindex != endindex)
			marklines(startindex, endindex);
		originalindex = startindex = endindex = focusedindex;
		if (extendlines)
		{
			originalindex = startindex = 0;
			endindex = gettextlength();
		}
		else
			if (extendwords)
			{
				// Find the block containing startindex - decrementing the index if either:
				//   - the index is past the end of the last block
				//   - the index is a space and non-zero
				bptr = indextoblock(startindex, False);
				if (startindex && (startindex >= gettextlength() || TextIsWordBreak(GetCodepointAtIndex(startindex))))
					bptr = bptr -> RetreatIndex(startindex);

				// Move startindex back to an index that can be broken before.
				startindex = findwordbreakbefore(bptr, startindex);

				// We don't break before spaces, so increment again if we end up pointing at one
				bptr = indextoblock(startindex, False);
				if (startindex < gettextlength() && TextIsWordBreak(GetCodepointAtIndex(startindex)))
					bptr -> AdvanceIndex(startindex);

				originalindex = startindex;

				// Find the block containing focusedindex and then advance it to an index that
				// can be broken after.
				bptr = indextoblock(focusedindex, False);
				focusedindex = findwordbreakafter(bptr, focusedindex);

				endindex = focusedindex;

				// MW-2008-08-26: [[ Bug 7023 ]] Make sure we never get an incorrect range.
				if (startindex > endindex)
					startindex = endindex;
					
				// If we've got a non-NULL selection then mark it.
				if (startindex != endindex)
					marklines(startindex, endindex);
			}
	}
	return 0;
}

void OXTParagraph::inittext()
{
	deletelines();
	deleteblocks();
	blocks = new (nothrow) OXTBlock;
	blocks->setparent(this);
	blocks->SetRange(0, gettextlength());
	state |= PS_LINES_NOT_SYNCHED;
	// MW-2012-02-14: [[ FontRefs ]] If the block is open, pass in the parent's
	//   fontref so it can compute its.
	if (opened)
		blocks->open(parent -> getfontref());
}

bool OXTParagraph::copytextasstringref(OXTStringRef& r_string)
{
	return OXTStringCopy(*m_text, r_string);
}

bool OXTParagraph::settext(OXTStringRef p_string)
{
	OXTAutoStringRef t_text;
	if (!OXTStringMutableCopy(p_string, &t_text))
		return false;
	
	deletelines();
	deleteblocks();
	
	m_text.Give(t_text.Take());
	
	blocks = new (nothrow) OXTBlock;
	blocks->setparent(this);
	blocks->SetRange(0, OXTStringGetLength(*m_text));
	return true;
}

Boolean OXTParagraph::isselection()
{
	return startindex != endindex || state & (PS_FRONT | PS_BACK);
}

void OXTParagraph::getselectionindex(findex_t &si, findex_t &ei)
{
	if (state & PS_FRONT && state & PS_BACK)
	{
		si = 0;
		ei = gettextlength();
	}
	else
		if (isselection())
		{
			si = startindex;
			ei = endindex;
		}
		else
			si = ei = focusedindex;
}

void OXTParagraph::setselectionindex(findex_t si, findex_t ei, Boolean front, Boolean back)
{
	marklines(startindex, endindex);
	originalindex = startindex = si;
	endindex = ei;
	if (endindex < PARAGRAPH_MAX_LEN)
		focusedindex = endindex;
	if (front)
		state |= PS_FRONT;
	else
		state &= ~PS_FRONT;
	if (back)
		state |= PS_BACK;
	else
		state &= ~PS_BACK;
	marklines(startindex, endindex);
}

void OXTParagraph::reverseselection()
{
	if (originalindex == startindex)
		originalindex = endindex;
	else
		originalindex = startindex;
}

// MW-2013-05-21: [[ Bug 10794 ]] Changed signature to return the block the search
//   ends up in.
OXTBlock *OXTParagraph::extendup(OXTBlock *bptr, findex_t &si)
{
	Boolean isgroup = True;
	
	// MW-2008-09-04: [[ Bug 7085 ]] Extending clicked links upwards should terminate
	//   when we get to a block with different linkText.
	OXTStringRef t_link_text;
	t_link_text = bptr -> getlinktext();
	
	while (bptr != blocks && isgroup)
	{
		if (bptr == NULL)
			bptr = blocks->prev();
		else
			bptr = bptr->prev();
		// MW-2012-02-17: [[ SplitTextAttrs ]] Use the 'islink()' predicate rather than
		//   checking directly.
		isgroup = bptr -> islink() && bptr -> getlinktext() == t_link_text;
	}
	if (!isgroup)
		bptr = bptr->next();
	findex_t l;
	bptr->GetRange(si, l);
	return bptr;
}

// MW-2013-05-21: [[ Bug 10794 ]] Changed signature to return the block the search
//   ends up in.
OXTBlock *OXTParagraph::extenddown(OXTBlock *bptr, findex_t &ei)
{
	Boolean isgroup = True;
	
	// MW-2008-09-04: [[ Bug 7085 ]] Extending clicked links downwards should terminate
	//   when we get to a block with different linkText.
	OXTStringRef t_link_text;
	t_link_text = bptr -> getlinktext();
	
	while (bptr == NULL || (bptr->next() != blocks && isgroup))
	{
		if (bptr == NULL)
			bptr = blocks;
		else
			bptr = bptr->next();
		// MW-2012-02-17: [[ SplitTextAttrs ]] Use the 'islink()' predicate rather than
		//   checking directly.
		isgroup = bptr -> islink() && bptr -> getlinktext() == t_link_text;
	}
	if (!isgroup)
		bptr = bptr->prev();
	findex_t l;
	bptr->GetRange(ei, l);
	ei += l;
	return bptr;
}

findex_t OXTParagraph::findwordbreakbefore(OXTBlock *p_block, findex_t p_index)
{    
	// Create the word break iterator
    OXTBreakIteratorRef t_breaker;
    OXTLocaleBreakIteratorCreate(kOXTLocaleBasic, kOXTBreakIteratorTypeWord, t_breaker);
    OXTLocaleBreakIteratorSetText(t_breaker, *m_text);
    
    // Find the preceding word break
    findex_t t_break;
    t_break = OXTLocaleBreakIteratorBefore(t_breaker, p_index);
    OXTLocaleBreakIteratorRelease(t_breaker);
    
    return ((uindex_t)t_break == kOXTLocaleBreakIteratorDone) ? 0 : t_break;
}

findex_t OXTParagraph::findwordbreakafter(OXTBlock *p_block, findex_t p_index)
{
	// Create the word break iterator
    OXTBreakIteratorRef t_breaker;
    OXTLocaleBreakIteratorCreate(kOXTLocaleBasic, kOXTBreakIteratorTypeWord, t_breaker);
    OXTLocaleBreakIteratorSetText(t_breaker, *m_text);
    
    // Find the succeeding word break
    findex_t t_break;
    t_break = OXTLocaleBreakIteratorAfter(t_breaker, p_index);
    OXTLocaleBreakIteratorRelease(t_breaker);
    
    return ((uindex_t)t_break == kOXTLocaleBreakIteratorDone) ? OXTStringGetLength(*m_text) : t_break;
}

void OXTParagraph::sethilite(Boolean newstate)
{
	uint4 oldstate = state;
	if (newstate)
		state |= PS_HILITED;
	else
		state &= ~PS_HILITED;
	startindex = endindex = PARAGRAPH_MAX_LEN;
	if (state != oldstate && lines != NULL)
		lines->makedirty();
}

Boolean OXTParagraph::gethilite()
{
	return (state & PS_HILITED) != 0;
}

// This method accumulates the ranges of the paragraph that have 'flagged' set
// to true. The output is placed in ep as a return-delimited list, with indices
// This method accumulates the ranges of the paragraph that have 'flagged' set
// to true. The output is placed in the uinteger_t array, with indices
// adjusted by the 'delta'.
void OXTParagraph::getflaggedranges(uint32_t p_part_id, findex_t si, findex_t ei, int32_t p_delta, OXTInterfaceFieldRanges& r_ranges)
{
	// If the paragraph is empty, there is nothing to do.
	if (gettextlength() == 0)
    {
        r_ranges . ranges = nil;
        r_ranges . count = 0;
        return;
    }

	if (ei > gettextlength())
		ei = gettextlength();
    
	// Get the block and make appropriate adjustments to ensure we are looking
	// at the right one.
	OXTBlock *bptr = indextoblock(si, False);
	findex_t i, l;
	bptr->GetRange(i, l);
	if (si == ei && si == i && l != 0 && bptr != blocks)
	{
		bptr = bptr -> prev();
		bptr -> GetRange(i, l);
	}
    
    OXTAutoArray<OXTInterfaceFieldRange> t_ranges;
    
	// Now loop through all the blocks until we reach the end.
	int32_t t_flagged_start, t_flagged_end;
	t_flagged_start = -1;
	t_flagged_end = -1;
	for(;;)
	{
        OXTInterfaceFieldRange t_range;
		// Ignore any blocks of zero width;
		if (bptr -> GetLength() != 0)
		{
			// If this block is flagged, update the start/end.
			if (bptr -> getflagged())
			{
				// If we don't have a start, take the start of this block.
				if (t_flagged_start == -1)
					t_flagged_start = OXTMax(si, i);
                
				// Always extend to the end.
				t_flagged_end = OXTMin(ei, i + l);
			}
            
			// If we have a flagged range and we are reaching the end or have a block
			// which is not flagged then append the range.
			if (t_flagged_start != -1 && (!bptr -> getflagged() || i + l >= ei))
			{				
				// MW-2012-02-24: [[ FieldChars ]] Map the field indices back to char indices.
				findex_t t_start, t_end;
				t_start = p_delta + t_flagged_start;
				t_end = p_delta + t_flagged_end;
				parent -> unresolvechars(p_part_id, t_start, t_end);
                t_range . start = t_start + 1;
                t_range . end = t_end;
                OXTOrTellScript(t_ranges . Push(t_range));
                
				t_flagged_start = t_flagged_end = -1;
			}
            
			// If we have reached the end, break.
			if (i + l >= ei)
				break;
		}
		
		// Advance to the end of the block.
		bptr = bptr -> next();
		bptr -> GetRange(i, l);
	}
    t_ranges . Take(r_ranges . ranges, r_ranges . count);
}

bool OXTParagraph::imagechanged(OXTImage *p_image, bool p_deleting)
{
	bool t_used = false;
	OXTBlock *t_block = blocks;

	do
	{
		t_used = t_block->imagechanged(p_image, p_deleting) || t_used;
		t_block = t_block->next();
	}
	while (t_block != blocks);

	return t_used;
}
