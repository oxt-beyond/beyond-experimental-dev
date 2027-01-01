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

#ifndef	BLOCK_H
#define	BLOCK_H

#include "dllst.h"
#include "field.h"

class OXTParagraph;
class OXTField;
class OXTLine;
class OXTSegment;
struct OXTFieldCharacterStyle;

typedef struct Blockatts
{
	OXTColor *color;
	OXTColor *backcolor;
	// MW-2012-05-04: [[ Values ]] linkText, imageSource and metaData are all
	//   better represented as uniqued strings, rather than names.
	OXTStringRef linktext;
	OXTStringRef imagesource;
	OXTStringRef metadata;
	OXTImage *image;
	// MW-2012-01-06: [[ Block Changes ]] These are the x, y location of the
	//   image source (previously unioned with colornames).
	int2 x, y;
	// MW-2012-02-14: [[ FontRefs ]] The block's textFont attr is now stored as
	//   a name.
	OXTNameRef fontname;
	uint2 fontsize;
	uint2 fontstyle;
	int2 shift;

	// MW-2006-04-21: [[ Purify ]] Ensure this is initialised to empty
	Blockatts(void)
	{
		memset(this, 0, sizeof(Blockatts));
	}
}
Blockatts;

class OXTBlock : public OXTDLlist
{

protected:
	OXTParagraph *parent;
	uint4 flags;
	Blockatts *atts;
	findex_t m_index, m_size;
	coord_t width;
    coord_t origin;
	uint2 opened;
    coord_t tabpos;         // Pixel offset to use when calculating tabstops
    uint2 visual_index;     // Visual ordering index from left to right
    uint8_t direction_level;

    // Store pointer to containing segment for convenience
    OXTSegment *segment;
	
    // MW-2012-02-14: [[ FontRefs ]] The concrete font to use for the block.
	//   (only valid when the block is open).
	OXTFontRef m_font;
public:
	OXTBlock();
	OXTBlock(const OXTBlock &bref);
	~OXTBlock();

	bool visit(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor* p_visitor);

	// OXTBlock functions
	void copy(OXTBlock *bptr);
	
	// IM-2016-07-06: [[ Bug 17690 ]] Test if block sizes or offsets require 32bit
	//   values to store (stack file format v8.1).
	uint32_t getminimumstackfileversion(void);
	
	// MW-2012-03-04: [[ StackFile5500 ]] If 'is_ext' is true then this block has
	//   an extension style attribute section.
	IO_stat load(IO_handle stream, uint32_t version, bool is_ext);
	// OXT-Beyond: The range is the part of the paragraph's text that the record
	//   is for.
	IO_stat save(IO_handle stream, uint4 p_part, uint32_t p_version, findex_t p_index, findex_t p_length);

	// MW-2012-02-14: [[ FontRefs ]] To open a block, we need the parent's fontref.
	void open(OXTFontRef parent_font);
	// (Its paragraph opens it again at once when it is laid out anew)
	void close(bool p_opened_again = false);

	// MW-2012-02-14: [[ FontRefs ]] Compute a concrete font for the block using the given
	//   parent font.
	void mapfont(OXTFontRef p_parent_font);
	// MW-2012-02-14: [[ FontRefs ]] Free the block's concrete font.
	void unmapfont(void);
	// MW-2012-02-14: [[ FontRefs ]] Recompute the concrete font for the block using the
	//   given parent font. Returns 'true' if something changed.
	bool recomputefonts(OXTFontRef p_parent_font);

	// MW-2012-02-06: The 'persistent_only' param determines whether things like
	//   'flagged' are excluded from the sameness check (used by styledText).
	Boolean sameatts(OXTBlock *bptr, bool p_persistent_only);

	bool fit(coord_t x, coord_t width, findex_t& r_break_index, bool& r_break_fits);

	// OXT-Beyond: where a word that is too wide for a line can go on in the
	// next one (OXTSegment::FindBreakInWord): behind the last zero width space or
	// Ethiopic wordspace up to which the block's text is no wider than width.
	// Nothing behind end is looked at. One that ends the block counts only if
	// at_end. False if there is none
	bool fitinword(coord_t width, findex_t end, bool at_end, findex_t& r_break_index);

	// OXT-Beyond: goes along the word that the block begins with, up to the first
	// of those marks that is far from fitting in width (OXTSegment::FindBreakAtMark).
	// Any that fits on the way is put in x_break_index, and x_found is set
	enum WordEnd
	{
		// The word goes on in the next block
		kWordGoesOn,
		// It ended in this one, or the block is an image or begins with a space
		kWordEnded,
		// It goes on behind a mark that is far from fitting
		kWordTooWide
	};
	WordEnd followword(coord_t width, findex_t& x_break_index, bool& x_found);

	// OXT-Beyond: whether the block's text up to one of those marks, which ends at
	// index, fits in width
	enum MarkFit
	{
		kMarkFits,
		// It is too wide, but what ends further on may fit: an Arabic letter in front
		// of a mark is narrower once the next one joins it
		kMarkTooWide,
		// It is so much too wide that nothing behind it fits
		kMarkFarTooWide
	};
	MarkFit fitmark(coord_t width, findex_t index);
	void split(findex_t p_index);
    // SN-2014-08-13: [[ Bug 13016 ]] Added a parameter for the left of the cell
	void drawstring(OXTDC *dc, coord_t x, coord_t lx, coord_t cx, int2 y, findex_t start, findex_t length, Boolean image, uint32_t style);
	
	// MW-2012-02-27: [[ Bug 2939 ]] The 'flags' parameter indicates whether the left and/or
	//   right edge of any box or 3d-box should be rendered.
    // SN-2014-08-13: [[ Bug 13016 ]] Added a parameter for the left of the cell
	void draw(OXTDC *dc, coord_t x, coord_t p_left_cell, coord_t cx, int2 y, findex_t si, findex_t ei, OXTStringRef p_text, uint2 pstyle, uint32_t flags, bool p_links);

	// MW-2012-02-17: [[ SplitTextAttrs ]] Returns the effective font attrs of the block.
	//   If 'base_attrs' is non-nil, it uses that to derive the attrs.
	void getfontattrs(OXTObjectFontAttrs *base_attrs, OXTNameRef& fname, uint2& fsize, uint2& fstyle);

	// MW-2012-02-17: [[ SplitTextAttrs ]] Fetches the textFont property of the block, or returns
	//   false if none is set.
	bool gettextfont(OXTNameRef& r_textfont) const;
	// MW-2012-02-17: [[ SplitTextAttrs ]] Fetches the textSize property of the block, or returns
	//   false if none is set.
	bool gettextsize(uint2& r_textsize) const;
	// MW-2012-02-17: [[ SplitTextAttrs ]] Fetches the textStyle property of the block, or returns
	//   false if none is set.
	bool gettextstyle(uint2& r_textstyle) const;

	// MW-2012-02-17: [[ SplitTextAttrs ]] Returns true if the block has any font attrs set, or
	//   false otherwise.
	bool hasfontattrs(void) const;

	// MW-2012-02-21: [[ FieldExport ]] Update the fields in the field style export struct to
	//   reflect changes made by this block.
	void exportattrs(OXTFieldCharacterStyle& x_syle);
	// MW-2012-03-04: [[ FieldImport ]] Set the attributes of the block to those described by
	//  the style.
	void importattrs(const OXTFieldCharacterStyle& x_style);
	
	// MW-2012-03-04: [[ StackFile5500 ]] Measure the size of the serialized attributes.
	// False, and the script is told, if there is no memory to find it out.
	bool measureattrs(uint32_t p_version, uint32_t& r_size);

	Boolean getshift(int2 &out);
	void setshift(int2 in);
	Boolean getcolor(const OXTColor *&color);
	Boolean getbackcolor(const OXTColor *&color);
	void setcolor(const OXTColor *color);
	void setbackcolor(const OXTColor *color);
	OXTParagraph *getparent()
	{
		return parent;
	}
	void setparent(OXTParagraph *pgptr)
	{
		parent = pgptr;
	}

	coord_t getsubwidth(OXTDC *dc, coord_t x, findex_t i, findex_t l);
	// Whether the letters before and after this index are drawn joined, as in Arabic
	bool isjoinedat(findex_t p_index);
	// The width of the text from an index on up to another, between two such letters
	coord_t getjoinedwidth(findex_t p_from, findex_t p_to);
	coord_t getwidth(OXTDC *dc, coord_t x);
	// The width of the text, as it was laid out
	coord_t gettextwidth();
	void reset();
    coord_t GetAscent() const;
    coord_t GetDescent() const;
    coord_t GetLeading() const;
	void freeatts();
	void freerefs();
	void openimage();
	void closeimage(bool p_opened_again = false);

	// MW-2012-05-04: [[ Values ]] linkText / imageSource / metaData are now uniqued
	//   strings.
	OXTStringRef getlinktext();
	OXTStringRef getimagesource();
	OXTStringRef getmetadata(void);

	void sethilite(Boolean on);
	
	// MW-2012-01-26: [[ FlaggedField ]] Returns whether the given block has the
	//   'flagged' status set.
	bool getflagged(void) const
	{
		return (flags & F_FLAGGED) != 0;
	}
	
	Boolean gethilite() const
	{
		return (flags & F_HILITED) != 0;
	}
	Boolean getvisited() const
	{
		return (flags & F_VISITED) != 0;
	}
	void setvisited()
	{
		flags |= F_VISITED;
	}
	void clearvisited()
	{
		flags &= ~F_VISITED;
	}

	Boolean islink() const
	{
		// MW-2012-02-17: [[ SplitTextAttrs ]] We are a link if we have a font
		//   style and the FA_LINK attr is set.
		return flags & F_HAS_FSTYLE
		       && atts != NULL && (atts->fontstyle & FA_LINK) != 0;
	}

	bool hasatts() const
	{
		// MW-2012-02-17: [[ SplitTextAttrs ]] We have atts if one of the flags is
		//   set.
		return (flags & F_HAS_ATTS) != 0;
	}
    
    void cleanatts()
	{
        // MW-2012-02-17: [[ SplitTextAttrs ]] If we no longer have any atts, delete the struct.
        if ((flags & F_HAS_ATTS) == 0)
        {
            delete atts;
            atts = nil;
        }
	}

	bool getflag(unsigned int f) const
	{
		return (flags & f) != 0;
	}

	OXTBlock *next()
	{
		return (OXTBlock *)OXTDLlist::next();
	}
	OXTBlock *prev()
	{
		return (OXTBlock *)OXTDLlist::prev();
	}
	void totop(OXTBlock *&list)
	{
		OXTDLlist::totop((OXTDLlist *&)list);
	}
	void insertto(OXTBlock *&list)
	{
		OXTDLlist::insertto((OXTDLlist *&)list);
	}
	void appendto(OXTBlock *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	void append(OXTBlock *node)
	{
		OXTDLlist::append((OXTDLlist *)node);
	}
	void splitat(OXTBlock *node)
	{
		OXTDLlist::splitat((OXTDLlist *)node) ;
	}
	OXTBlock *remove(OXTBlock *&list)
	{
		return (OXTBlock *)OXTDLlist::remove((OXTDLlist *&)list);
	}

	bool imagechanged(OXTImage *p_image, bool p_deleting);
    
    ////////// BIDIRECTIONAL SUPPORT
    
    coord_t getorigin() const
    {
        return origin;
    }
    
    void setorigin(coord_t o)
    {
        origin = o;
    }
    
    uint2 GetVisualIndex() const
    {
        return visual_index;
    }
    
    void SetVisualIndex(uint2 i)
    {
        visual_index = i;
    }
    
    uint2 GetDirectionLevel() const
    {
        return direction_level;
    }
    
    void SetDirectionLevel(uint8_t l)
    {
        direction_level = l;
    }
    
    bool is_rtl() const
    {
        // If odd, text is right-to-left, otherwise left-to-right
        return GetDirectionLevel() & 1;
    }
    
    coord_t getwidth(OXTDC *dc = NULL)
    {
        if (is_rtl())
            return getwidth(dc, origin - width);
        else
            return getwidth(dc, origin);
    }
    
    void settabpos(coord_t offset)
    {
        tabpos = offset;
    }
    
    // Returns the block with text that is seen to the right or to the left of this one in its segment (or nil
    // if none)
    OXTBlock *GetBlockBeside(bool p_to_right);

    // Whether this index, which is in the block or at its end, is seen at the start of the next segment: that is
    // where the end of a cell and of a line are
    bool IsSeenInNextSegment(findex_t p_index) const;
	
    void SetSegment(OXTSegment *p_segment)
    {
        segment = p_segment;
    }
    
    OXTSegment *GetSegment(void)
    {
        return segment;
    }
    
	////////////////////
	
	// Returns only the "index" component of the range
	findex_t GetOffset();
	
	// Returns only the "length" component of the range
	findex_t GetLength();

	// Returns the index at the end of its text, which is before the tab that ends a cell, or at its start
	findex_t GetEdge(bool p_end) const
	{
		if (!p_end)
			return m_index;
		return HasTrailingTab() ? m_index + m_size - 1 : m_index + m_size;
	}
	
	// Returns the range of text covered by the block
	void GetRange(findex_t &r_index, findex_t &r_length);
	
	// Sets the indices correctly using the parent paragraph's stringref
	void SetRange(findex_t t_index, findex_t t_length);
	
	// Moves the index by the specified number of character positions
	void MoveRange(findex_t t_index_offset, findex_t t_length_offset); 
	
	// Translates from a pixel position to a cursor index
	findex_t GetCursorIndex(coord_t x, Boolean chunk, Boolean last, bool moving_forward);
	
	// Returns the x coordinate of the cursor
	coord_t GetCursorX(findex_t fi);
	
	// Moves the index forwards by one codepoint, possibly changing block
	OXTBlock *AdvanceIndex(findex_t &x_index);
	
	// Moves the index backwards by one codepoint, possibly changing block
	OXTBlock *RetreatIndex(findex_t &x_index);
	
	// Returns the codepoint at the given index into the block
	codepoint_t GetCodepointAtIndex(findex_t p_index) const;
	
	// Finds the first linebreak character in the block
	bool GetFirstLineBreak(findex_t p_limit, findex_t &r_index);
	
	// Returns true if the block's text was stored in Unicode format (required
	// when reading the existing (non-Unicode) stack file format)
	bool IsSavedAsUnicode() const
	{
		return flags & F_HAS_UNICODE;
	}
    
    // Returns true if the block has a trailing tab character.
    bool HasTrailingTab(void) const
    {
        return m_size != 0 && GetCodepointAtIndex(m_size - 1) == '\t';
    }
    
    //////////

    void GetLinkText(OXTExecContext& ctxt, OXTStringRef& r_linktext);
    void SetLinktext(OXTExecContext& ctxt, OXTStringRef p_linktext);
    void GetMetadata(OXTExecContext& ctxt, OXTStringRef& r_metadata);
    void SetMetadata(OXTExecContext& ctxt, OXTStringRef p_metadata);
    void GetImageSource(OXTExecContext& ctxt, OXTStringRef &r_image_source);
    void SetImageSource(OXTExecContext& ctxt, OXTStringRef p_image_source);
    void GetVisited(OXTExecContext& ctxt, bool& r_value);
	// PM-2015-07-06: [[ Bug 15577 ]] "visited" property should be RW
	void SetVisited(OXTExecContext& ctxt, bool p_value);
    void GetFlagged(OXTExecContext& ctxt, bool &r_value);
    void SetFlagged(OXTExecContext& ctxt, bool p_value);

    void GetTextFont(OXTExecContext& ctxt, OXTStringRef &r_fontname);
    void SetTextFont(OXTExecContext& ctxt, OXTStringRef p_fontname);
    void GetTextStyle(OXTExecContext& ctxt, OXTInterfaceTextStyle &r_style);
    void SetTextStyle(OXTExecContext& ctxt, const OXTInterfaceTextStyle& p_style);
    void GetTextSize(OXTExecContext& ctxt, uinteger_t*& r_size);
    void SetTextSize(OXTExecContext& ctxt, uinteger_t* p_size);
    void GetTextShift(OXTExecContext& ctxt, integer_t*& r_shift);
    void GetEffectiveTextShift(OXTExecContext& ctxt, integer_t& r_shift);
    void SetTextShift(OXTExecContext& ctxt, integer_t* p_shift);

    void GetForeColor(OXTExecContext& ctxt, OXTInterfaceNamedColor &r_color);
    void GetEffectiveForeColor(OXTExecContext& ctxt, OXTInterfaceNamedColor &r_color);
    void SetForeColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor &p_color);
    void GetBackColor(OXTExecContext& ctxt, OXTInterfaceNamedColor &r_color);
    void SetBackColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor &p_color);

    void GetTextStyleElement(OXTExecContext& ctxt, OXTNameRef p_index, bool*& r_value);
    void SetTextStyleElement(OXTExecContext& ctxt, OXTNameRef p_index, bool p_value);

    //////////

    // FG-2014-11-11: [[ Better theming ]]
    // Sets up the colours on the DC for the given type of drawing
    void setcolorfornormaltext(OXTDC*, const OXTColor*);
    void setcolorforhilite(OXTDC*);
    void setcolorforselectedtext(OXTDC*, const OXTColor*);
    bool getwordsonselection(OXTDC *dc, const OXTColor *p_words, OXTColor &r_words);
};
#endif
