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

#include "paragraf.h"
#include "OXTBlock.h"
#include "line.h"

#include "uidc.h"
#include "context.h"

#include "segment.h"


OXTSegment::OXTSegment(OXTLine *p_parent)
    : m_FirstVisualBlock(),
      m_LastVisualBlock(),
      m_HAlign(),
      m_VAlign()
{
    m_Parent = p_parent;
    m_FirstBlock = m_LastBlock = NULL;
    
    m_LeftEdge = m_RightEdge = m_TopEdge = m_BottomEdge = 0;
    m_ContentWidth = 0;
    // SN-2014-08-14: [[ Bug 13106 ]] m_Padding initialisation according to the VGrid property of the field
    if (p_parent -> getparent() -> getvgrid())
        m_Padding = p_parent -> getparent() -> gethpadding();
    else
        m_Padding = 0.0;
}


OXTSegment::OXTSegment(const OXTSegment *sg)
    : m_FirstVisualBlock(),
      m_LastVisualBlock()
{
    m_Parent = sg->m_Parent;
    m_FirstBlock = m_LastBlock = NULL;
    
    m_LeftEdge = m_RightEdge = m_TopEdge = m_BottomEdge = 0;
    m_ContentWidth = 0;
    
    m_HAlign = sg->m_HAlign;
    m_VAlign = sg->m_VAlign;
    // SN-2014-08-14: [[ Bug 13106 ]] m_Padding member added to Segment
    m_Padding = sg->m_Padding;
}


OXTSegment::~OXTSegment()
{
    
}

void OXTSegment::AddBlockRange(OXTBlock *first, OXTBlock *last)
{
    m_FirstBlock = first;
    m_LastBlock = last;
    
    OXTBlock *bptr = m_FirstBlock;
    do
    {
        bptr -> SetSegment(this);
        bptr = bptr->next();
    }
    while (bptr->prev() != m_LastBlock);
}

coord_t OXTSegment::GetContentLength()
{
    if (m_ContentWidth != 0)
        return m_ContentWidth;
    
    OXTBlock *bptr = m_FirstBlock;
    do
    {
        m_ContentWidth += bptr->getwidth();
        bptr = bptr->next();
    }
    while (bptr->prev() != m_LastBlock);
    
    return m_ContentWidth;
}

// OXT-Beyond: a line ends at a space, or beside an ideograph. A word that is
// wider than the line went on out of sight. Scripts that are written without
// spaces mark where a line can end: with a zero width space (U+200B), or, as
// Ethiopic does, with a mark between its words (U+1361). Such a word goes on in
// the next line at the last of those that fits. A word that fits, or has none,
// is laid out as it always was.
// (Only the word is looked through. What is left of the paragraph stands in the
// same block, and to look through that for each line takes four times as long
// for a text that is twice as long.)
bool OXTSegment::FindBreakInWord(coord_t p_max_width, OXTBlock*& x_block, findex_t& x_index) const
{
    bool t_found;
    t_found = false;

    coord_t t_width;
    t_width = 0;

    OXTBlock *t_word_block;
    t_word_block = x_block;
    findex_t t_word_end;
    t_word_end = x_index;

    // Where a block has no end of a word, fit gives the place behind the spaces
    // that the block begins with. The word goes on behind it
    findex_t t_spaces_end;
    t_spaces_end = t_word_block->GetOffset();
    while(t_spaces_end < t_word_end && OXTParagraph::TextIsWordBreak(m_Parent->getparent()->GetCodepointAtIndex(t_spaces_end)))
        t_spaces_end++;
    bool t_word_goes_on;
    t_word_goes_on = t_spaces_end == t_word_end;

    OXTBlock *t_block;
    t_block = m_FirstBlock;
    while(t_width <= p_max_width)
    {
        bool t_word_ends_here;
        t_word_ends_here = !t_word_goes_on && t_block == t_word_block;

        findex_t t_end;
        t_end = t_word_ends_here ? t_word_end : t_block->GetOffset() + t_block->GetLength();

        findex_t t_index;
        if (t_block->fitinword(p_max_width - t_width, t_end, t_block != m_LastBlock, t_index))
        {
            x_block = t_block;
            x_index = t_index;
            t_found = true;
        }

        if (t_word_ends_here || t_block == m_LastBlock)
            break;

        t_width += t_block->getwidth(NULL, t_width);
        t_block = t_block->next();
    }

    return t_found;
}

// A text that is written without spaces is one word, as long as its paragraph.
// Fit measures a word as a whole, and would do so again for each line with all
// that is left. But a word is too wide as soon as one of its marks is by far, and
// the line ends at the last mark that fits: what comes behind makes no difference.
bool OXTSegment::FindBreakAtMark(coord_t p_max_width, OXTBlock*& r_block, findex_t& r_index) const
{
    OXTBlock *t_break_block;
    t_break_block = NULL;
    findex_t t_break_index;
    t_break_index = 0;

    coord_t t_width;
    t_width = 0;

    OXTBlock *t_block;
    t_block = m_FirstBlock;
    for(;;)
    {
        t_block->reset();

        bool t_found;
        t_found = false;
        OXTBlock::WordEnd t_end;
        t_end = t_block->followword(p_max_width - t_width, t_break_index, t_found);
        if (t_found)
            t_break_block = t_block;

        if (t_end == OXTBlock::kWordTooWide && t_break_block != NULL)
        {
            r_block = t_break_block;
            r_index = t_break_index;
            return true;
        }

        if (t_end != OXTBlock::kWordGoesOn || t_block == m_LastBlock)
            return false;

        t_width += t_block->getwidth(NULL, t_width);
        t_block = t_block->next();
    }
}

OXTLine *OXTSegment::Fit(coord_t p_max_width)
{
    OXTBlock *t_block;
    t_block = m_FirstBlock;
    
    coord_t t_frontier_width;
    t_frontier_width = 0;
    
    OXTBlock *t_break_block;
    t_break_block = NULL;
    
    findex_t t_break_index;
    t_break_index = 0;

    // Whether the segment begins with a word that is wider than the line
    bool t_word_too_wide;
    t_word_too_wide = false;

    // Whether it may have a mark at which such a word can go on in the next line.
    // (Behind a tab, the whole word goes to the next line first: see below)
    bool t_may_have_marks;
    t_may_have_marks = this == m_Parent->GetFirstSegment()
                        && m_Parent->getparent()->HasMarksInWords();

    bool t_broken_at_mark;
    t_broken_at_mark = t_may_have_marks
                        && FindBreakAtMark(p_max_width, t_break_block, t_break_index);
    
    if (!t_broken_at_mark)
    do
    {
        t_block->reset();
        
        // MW-2008-07-08: [[ Bug 6475 ]] Breaking works incorrectly on lines with tabs and multiple blocks.
		//   This is due to the tab computations within the block being incorrect as t_frontier_width was
		//   not being passed (width == 0 was being passed instead).
		findex_t t_new_break_index;
		bool t_break_fits, t_block_fits;
		t_block_fits = t_block -> fit(t_frontier_width, p_max_width < t_frontier_width ? 0 : p_max_width - t_frontier_width, t_new_break_index, t_break_fits);
        
        // (what has no width, such as a zero width space in a block of its own,
        // fits behind any word, even behind one that is too wide. Before the
        // first block there is none, also when a tab ends outside of the line)
        if (t_break_block == NULL && t_frontier_width > p_max_width
            && (t_block != m_FirstBlock || this == m_Parent->GetFirstSegment()))
            t_word_too_wide = true;

        bool t_continue;
		if (t_block_fits)
		{
			if (t_new_break_index > t_block -> GetOffset() || (t_block -> GetLength() == 0 && t_break_fits))
			{
				// The whole block fits, so record the break position
				t_break_block = t_block;
				t_break_index = t_new_break_index;
			}
			else
			{
				// There is no break, so we need to look ahead to find a block
				// with a break
			}
            
			t_continue = true;
		}
		else
		{
			if (t_new_break_index > t_block -> GetOffset())
			{
				// We have a break position but the whole block doesn't fit
				
				if (t_break_fits)
				{
					// The break fits, but the block doesn't so finish
					t_break_block = t_block;
					t_break_index = t_new_break_index;
					t_continue = false;
				}
				else if (t_break_block != NULL)
				{
					// The break doesn't fit and we've seen a break before
					t_continue = false;
				}
				else
				{
					// The break doesn't fit and we've not seen a break before
					t_break_block = t_block;
					t_break_index = t_new_break_index;
					t_continue = false;
					t_word_too_wide = true;
				}
			}
			else
			{
				// We have no break position and the block doesn't fit
				
				if (t_break_block != NULL)
				{
					// The block doesn't fit and we've seen a break before
					t_continue = false;
				}
				else
				{
					// We have no previous break and the block doesn't fit
					// continue until we get to a break or the last block
					t_continue = true;
				}
			}
		}
        
		if (!t_continue)
			break;
        
		t_frontier_width += t_block -> getwidth(NULL, t_frontier_width);
		
		t_block = t_block -> next();
    }
    while (t_block->prev() != m_LastBlock);
    
    if (t_break_block == NULL)
	{
		t_break_block = t_block -> prev();
		t_break_index = t_break_block -> GetOffset() + t_break_block -> GetLength();
		t_word_too_wide = t_frontier_width > p_max_width;
	}

	if (t_word_too_wide && this == m_Parent->GetFirstSegment()
		&& !(t_may_have_marks && FindBreakInWord(p_max_width, t_break_block, t_break_index)))
		m_Parent->m_word_too_wide = true;

    // If this is not the first segment of the line and there is no room for its
    // first word, all of it goes to the next line (assuming the segment was
    // created using a tab).
    // OXT-Beyond: this was so only when no place to break was found in it, as in
    // a text of one block. In one of more blocks, one was found behind the first
    // word of the second block, and all up to there ran out of the field. (An
    // image behind a tab stays where it is, as before, if it begins in the field.)
    bool t_no_room_behind_tab;
    t_no_room_behind_tab = (t_word_too_wide || t_frontier_width > p_max_width)
        && this != m_Parent->GetFirstSegment()
        && prev()->GetLastBlock()->GetCodepointAtIndex(prev()->GetLastBlock()->GetLength() - 1) == '\t';
    bool t_need_break_line;
    t_need_break_line = t_no_room_behind_tab && t_word_too_wide
        && (t_frontier_width > p_max_width || !t_break_block->IsImage());

    // MW-2014-01-06: [[ Bug 11628 ]] We have a break block and index, so now extend the
	//   break index through any space chars.
	while(!t_need_break_line)
	{
		// Consume all spaces after the break index.
        // AL-2014-03-21: [[ Bug 11958 ]] Break index is paragraph index, not block index.
		while(t_break_index < (t_break_block -> GetOffset() + t_break_block -> GetLength()) &&
			  OXTParagraph::TextIsWordBreak(m_Parent->getparent() -> GetCodepointAtIndex(t_break_index)))
			t_break_index++;
		
		if (t_break_index < (t_break_block -> GetOffset() + t_break_block -> GetLength()))
			break;
        
        // Get the next non empty block.
        OXTBlock *t_next_block;
        t_next_block = t_break_block -> next();
        while(t_next_block -> GetLength() == 0 && t_next_block->prev() != m_LastBlock)
            t_next_block = t_next_block -> next();
        
		// If we are at the end of the list of blocks there is nothing more to do.
		if (t_next_block->prev() == m_LastBlock)
			break;
		
		// If the first char of the next block is not a space, then there is nothing more
		// to do.
        // AL-2014-03-21: [[ Bug 11958 ]] Break index is paragraph index, not block index.
		if (!OXTParagraph::TextIsWordBreak(m_Parent->getparent() -> GetCodepointAtIndex(t_break_index)))
			break;
		
		// The next block starts with a space, so advance the break block.
		t_break_block = t_next_block;
		t_break_index = t_break_block -> GetOffset();
	}
    
    // MW-2012-02-21: [[ LineBreak ]] Check to see if there is a vtab char before the
	//   break index.
	bool t_is_explicit_line_break;
	t_is_explicit_line_break = false;
	t_block = m_FirstBlock;
	do
	{
		findex_t t_line_break_index;
		if (t_block -> GetFirstLineBreak(t_line_break_index))
		{
			// If the explicit line break is the same as the break, then make sure we
			// mark it as explicit so that line breaks at ends of lines work.
			if (t_line_break_index <= t_break_index)
			{
				t_is_explicit_line_break = true;
				t_break_index = t_line_break_index;
				t_break_block = t_block;
			}
			break;
		}
		t_block = t_block -> next();
	}
	while(t_block != t_break_block -> next());
    
    // If the break index is before the end of the block *or* if we are explicit and it
	// is at the end of the block, split the block. [ The latter rule means there is an
	// empty block to have as a line ].
    bool t_need_break_segment = !t_need_break_line && (t_break_block != m_LastBlock || t_break_index != m_LastBlock->GetOffset() + m_LastBlock->GetLength());
    bool t_need_break_block = !t_need_break_line && (t_break_index < t_break_block -> GetOffset() + t_break_block -> GetLength() ||
    (t_is_explicit_line_break && t_break_index == t_break_block -> GetOffset() + t_break_block -> GetLength()));
    
	if (t_need_break_block)
    {
		t_break_block -> split(t_break_index);
        
        // Temporarily update the last block pointer, if required
        if (t_break_block == m_LastBlock)
            m_LastBlock = m_LastBlock->next();
    }
    
    // (The pieces of a text together can be a little wider than each by itself)
    if (!t_need_break_segment && !t_need_break_block
        && t_no_room_behind_tab && t_frontier_width > p_max_width)
    {
        t_need_break_line = true;
    }
    
    // Was breaking required?
    // FG-2014-10-21: [[ Bugfix 13727 ]] Breaking a block implies breaking a segment
    OXTLine *t_newline = NULL;
    if (t_need_break_line || t_need_break_segment || t_need_break_block)
    {
        // A block was broken and therefore the segment possibly needs to be split
        OXTSegment *t_split_segment;
        if (t_need_break_line)
        {
            t_split_segment = this;
            t_break_block = m_FirstBlock->prev();
        }
        else if (t_break_block != m_LastBlock)
        {
            // Split this segment
            t_split_segment = new (nothrow) OXTSegment(this);
            append(t_split_segment);
            t_split_segment->AddBlockRange(t_break_block->next(), m_LastBlock);
            
            // Temporarily update the last segment pointer, if required
            if (m_Parent->lastsegment == this)
                m_Parent->lastsegment = t_split_segment;
        }
        else
        {
            // The break was at the end of a segment
            t_split_segment = next();
        }
        
        OXTLine* t_parent_line;
        OXTSegment* t_prev_segment;
        t_parent_line = m_Parent;
        t_prev_segment = t_split_segment->prev();
        
        // Update the last block pointer if we're not taking all of the segment
        if (t_split_segment != this)
            m_LastBlock = t_break_block;
        
        // Create a new line containing the segments and blocks that don't fit
        t_newline = new (nothrow) OXTLine(*m_Parent);
        t_newline->appendsegments(t_split_segment, t_parent_line->lastsegment);
        
        // Update the parent line's block and segment pointers
        t_parent_line->lastblock = t_break_block;
        t_parent_line->lastsegment = t_prev_segment;
    }
    
    // Return the new line, if it exists
    return t_newline;
}

void OXTSegment::ResolveDisplayOrder()
{
    // Count the number of blocks in the line
    uindex_t t_block_count;
    t_block_count = 1;
    OXTBlock *bptr;
    bptr = m_FirstBlock;
    while (bptr != m_LastBlock)
    {
        t_block_count++;
        bptr = bptr->next();
    }
    
    // Create an array to store the blocks in visual order
    OXTAutoArray<OXTBlock *> t_visual_order;
    OXTMust(t_visual_order.New(t_block_count));
    
    // Initialise the visual order to be the logical order. Also take this
    // opportunity to find the highest and lowest direction level in the line.
    uint8_t t_max_level, t_min_level;
    t_max_level = 0;
    t_min_level = 255;
    bptr = m_FirstBlock;
    for (uindex_t i = 0; i < t_block_count; i++)
    {
        uint8_t t_level;
        t_level = bptr->GetDirectionLevel();
        if (t_level > t_max_level)
            t_max_level = t_level;
        
        if (t_level < t_min_level)
            t_min_level = t_level;
        
        t_visual_order[i] = bptr;
        bptr = bptr->next();
    }
    
    // Unicode Bidi Algorithm rule L2:
    //  "From the highest level found in the text to the lowest odd level on each line,
    //   including intermediate levels not actually present in the text, reverse any
    //   contiguous sequence of characters that are at that level or higher."
    //
    // We don't actually reverse the text here, just the ordering of the blocks.
    // To avoid creating a new stringref, a simple flag is used to indicate reversal.
    
    // Adjust the min level to be the minimum odd level
    t_min_level += (t_min_level & 1) ? 0 : 1;
    
    for (uindex_t i = t_max_level; i >= t_min_level; i--)
    {
        // Scan the block list for a block at this level or higher
        uindex_t j = 0;
        while (j < t_block_count)
        {
            // Not at the desired level; move to the next block
            if (t_visual_order[j]->GetDirectionLevel() < i)
            {
                j++;
                continue;
            }
            
            // Scan for the last contigious block at or above this level
            uindex_t t_length;
            t_length = 0;
            while (j + t_length < t_block_count && t_visual_order[j + t_length]->GetDirectionLevel() >= i)
                t_length++;
            
            // Reverse the affected section of the visual order array
            uindex_t t_even, t_pivot, t_stride;
            t_even = 1 - (t_length & 1);
            t_stride = t_length >> 1;
            t_pivot = j + t_stride;
            while (t_stride > 0)
            {
                uindex_t t_low, t_high;
                t_low = t_pivot - t_stride;
                t_high = t_pivot + t_stride - t_even;
                
                // TODO: toggle the "reversed" flag on the block or is the encoding enough?
                
                OXTBlock *temp = t_visual_order[t_low];
                t_visual_order[t_low] = t_visual_order[t_high];
                t_visual_order[t_high] = temp;
                
                t_stride--;
            }
            
            // This run of blocks has been reversed
            j += t_length;
        }
    }
    
    // The blocks are now in visual order. Calculate their positions (and also
    // the width of this line). A second pass will be needed to resolve the
    // offsets to be used when calculating tabstops.
    coord_t t_width = 0;
    for (uindex_t i = 0; i < t_block_count; i++)
    {
        bptr = t_visual_order[i];
        m_Parent->setscents(bptr);
        bptr -> setorigin(t_width);
        bptr -> SetVisualIndex(i);
        t_width += bptr -> getwidth(NULL);
    }
    
    m_FirstVisualBlock = t_visual_order[0];
    m_LastVisualBlock = t_visual_order[t_block_count - 1];
}

OXTBlock* OXTSegment::GetBlockAtEdge(bool p_right) const
{
    OXTBlock *t_block = p_right ? m_LastVisualBlock : m_FirstVisualBlock;
    if (t_block->GetEdge(false) == t_block->GetEdge(true))
        t_block = t_block->GetBlockBeside(!p_right);
    return t_block != nil ? t_block : m_FirstBlock;
}
