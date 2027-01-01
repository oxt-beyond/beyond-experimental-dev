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

//
// OXTLines of text within a paragraph
//
#ifndef	LINE_H
#define	LINE_H

#include <math.h>

#include "dllst.h"
#include "field.h"

class OXTParagraph;
class OXTBlock;
class OXTSegment;

class OXTLine : public OXTDLlist
{
	OXTParagraph *parent;
	OXTBlock *firstblock;
	OXTBlock *lastblock;
    OXTSegment *firstsegment;
    OXTSegment *lastsegment;
	coord_t width;
	coord_t dirtywidth;
    coord_t m_ascent;
    coord_t m_descent;
    coord_t m_leading;

    // Offset at which to start drawing segments (for whole-line alignment)
    int32_t m_offset;

    // OXT-Beyond: whether the line has a word that is wider than the line may be
    bool m_word_too_wide;

    // OXT-Beyond: whether its text is not what it was when the line was laid out
    bool m_has_new_text;
    
    // Dirty hack
    friend class OXTSegment;

public:
	OXTLine(OXTParagraph *paragraph);
	~OXTLine();
    // SN-2015-01-21: [[ Bug 14229 ]] Update the dirtywidth with the width of lptr.
    void takewidth(OXTLine *lptr);
    // OXT-Beyond: The line that takes the place of this one is to be drawn, also when it is as wide
    void setnewtext(void) { m_has_new_text = true; }
	void takebreaks(OXTLine *lptr);
	OXTBlock *fitblocks(OXTBlock *p_first, OXTBlock *p_sentinal, uint2 maxwidth);
	void appendall(OXTBlock *bptr, bool p_flow);
    void appendsegments(OXTSegment *first, OXTSegment *last);
	void draw(OXTDC *dc, int32_t x, int32_t y, findex_t si, findex_t ei, OXTStringRef p_text, uint2 pstyle, bool p_links);
	void setscents(OXTBlock *bptr);
	int32_t getdirtywidth();
	void makedirty();
	void clean();
	void getindex(uint2 &i, uint2 &l);

	// (The size of each line is asked for when any text of the field changes: these are
	// here for the compiler to put them where they are asked for.)
	int32_t getwidth()
	{
		// AL-2014-10-21: [[ Bug 13403 ]] Returned line width as integer needs to be rounded up
		return OXTFieldPlaceFromReal(ceil(width));
	}
    coord_t GetAscent() const {return m_ascent;}
    coord_t GetDescent() const {return m_descent;}
    coord_t GetLeading() const {return m_leading;}
    coord_t GetHeight() const {return GetAscent() + GetDescent() + GetLeading();}
    // OXT-Beyond: how much lower the next line of the paragraph is, in whole pixels: the fixed
    // height of the field's lines, if it has one (it is 0 else)
    int32_t GetHeightInParagraph(uint2 p_fixed_height) const
    {
        return p_fixed_height != 0 ? p_fixed_height : OXTFieldPlaceFromReal(ceilf(GetHeight()));
    }

	void clearzeros(OXTBlock*& p_list);
	// MW-2012-02-10: [[ FixedTable ]] Set the width of the line explicitly.
	void setwidth(int32_t new_width);
	
	void getblocks(OXTBlock*& r_first, OXTBlock*& r_last)
	{
		r_first = firstblock;
		r_last = lastblock;
	}
	
    OXTParagraph *getparent() const
    {
        return parent;
    }
    
    //////////
	
	void GetRange(findex_t &r_index, findex_t &r_length);
	findex_t GetOffset();
	findex_t GetLength();
	findex_t GetCursorIndex(coord_t x, Boolean chunk, bool forward);
	coord_t GetCursorXPrimary(findex_t i, bool forward);
    coord_t GetCursorXSecondary(findex_t i, bool forward);
    coord_t GetCursorXHelper(findex_t i, bool moving_forward);
    // The x of the left and the right side of a part of the line that has text from
    // right to left, whatever order its letters stand in. Returns false, and sets
    // neither, if the line has no such text: there the part begins and ends at the
    // cursor's place before its first and after its last letter.
    bool GetExtents(findex_t si, findex_t ei, coord_t& r_left, coord_t& r_right, bool& r_right_to_left);
    bool GetRightToLeftExtents(findex_t si, findex_t ei, coord_t& r_left, coord_t& r_right);
	
    ////////// Layout
    
    // Fits as many blocks/segments into this line as possible using the given
    // width and returns a line containing the parts that would not fit (or NULL
    // if everything could be added).
    OXTLine *Fit(int32_t linewidth);
    
    // Sets the correct drawing properties, etc for non-flowed lines
    void NoFlowLayout();
    
    // Utility methods for calculating tab positions and alignments
    int32_t CalculateTabPosition(uindex_t p_which_tab, int32_t p_from_position);
    intenum_t CalculateTabAlignment(uindex_t p_which_tab);
    
    bool HasWordTooWide() const
    {
        return m_word_too_wide;
    }

    int32_t GetLineOffset() const
    {
        return m_offset;
    }
    
    OXTSegment *GetFirstSegment() const
    {
        return firstsegment;
    }
    
    OXTSegment *GetLastSegment() const
    {
        return lastsegment;
    }
    
	//////////
	
	OXTLine *next()
	{
		return (OXTLine *)OXTDLlist::next();
	}
	OXTLine *prev()
	{
		return (OXTLine *)OXTDLlist::prev();
	}
	void totop(OXTLine *&list)
	{
		OXTDLlist::totop((OXTDLlist *&)list);
	}
	void insertto(OXTLine *&list)
	{
		OXTDLlist::insertto((OXTDLlist *&)list);
	}
	void appendto(OXTLine *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	void append(OXTLine *node)
	{
		OXTDLlist::append((OXTDLlist *)node);
	}
	void splitat(OXTLine *node)
	{
		OXTDLlist::splitat((OXTDLlist *)node) ;
	}
	OXTLine *remove(OXTLine *&list)
	{
		return (OXTLine *)OXTDLlist::remove((OXTDLlist *&)list);
	}
    
private:
    
    ////////// BIDIRECTIONAL SUPPORT
    
    void ResolveDisplayOrder();
    
    ////////// TAB ALIGNMENT SUPPORT
    
    void SegmentLine();
    OXTLine *DoLayout(bool p_flow, int32_t p_line_width);
};

#endif
