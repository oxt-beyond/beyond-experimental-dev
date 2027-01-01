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
   Tom Perry (2026); its Git history and CHANGELOG.md say what changed. */

//
// OXTParagraphs within a field
//
#ifndef	PARAGRAPH_H
#define	PARAGRAPH_H

#include "dllst.h"
#include "field.h"

#ifndef __OXT_FONT__
#include "font.h"
#endif
#include "nomemory.h"

#define MIXED_NONE   0x00
#define MIXED_NAMES  (1L << 0)
#define MIXED_SIZES  (1L << 1)
#define MIXED_STYLES (1L << 2)
#define MIXED_COLORS (1L << 3)
#define MIXED_SHIFT  (1L << 4)
#define MIXED_ALIGN  (1L << 5)
#define MIXED_LIST	 (1L << 6)
#define MIXED_SPEC_STYLE (1L << 7)

#define PG_MAX_INDEX_SIZE 32

#define PG_PAD 32
#define PG_MASK 0xFFE0

#define PA_HAS_TEXT_ALIGN (1 << 0)
#define PA_HAS_LIST_STYLE (1 << 1)
#define PA_HAS_FIRST_INDENT (1 << 2)
#define PA_HAS_LEFT_INDENT (1 << 3)
#define PA_HAS_RIGHT_INDENT (1 << 4)
#define PA_HAS_SPACE_ABOVE (1 << 5)
#define PA_HAS_SPACE_BELOW (1 << 6)
#define PA_HAS_TABS (1 << 7)
#define PA_HAS_BACKGROUND_COLOR (1 << 8)
#define PA_HAS_BORDER_WIDTH (1 << 9)
#define PA_HAS_LIST_INDENT (1 << 10)
#define PA_HAS_HGRID (1 << 11)
#define PA_HAS_VGRID (1 << 12)
#define PA_HAS_BORDER_COLOR (1 << 13)
#define PA_HAS_DONT_WRAP (1 << 14)
#define PA_HAS_PADDING (1 << 15)
// MW-2012-03-05: [[ HiddenText ]] This flag is set if the hidden flag is
//   true. This doesn't strictly need a flag, but it makes it easier to see
//   if there are any attrs set if it does.
#define PA_HAS_HIDDEN (1 << 16)
// MW-2012-11-13: [[ ParaMetadata ]] This flag is set if the paragraph has
//   metadata set.
#define PA_HAS_METADATA (1 << 17)
// MW-2012-11-13: [[ ParaListIndex ]] This flag is set if the paragraph has
//   a list index attribute set.
#define PA_HAS_LIST_INDEX (1 << 18)
// FG-2014-05-06: [[ TabAlignments ]] This flag is set if the paragraph has
//   tab alignments set.
#define PA_HAS_TAB_ALIGNMENTS (1 << 19)

enum
{
	kOXTParagraphTextAlignLeft,
	kOXTParagraphTextAlignCenter,
	kOXTParagraphTextAlignRight,
	kOXTParagraphTextAlignJustify
};

enum
{
	kOXTParagraphListStyleNone,
	kOXTParagraphListStyleDisc,
	kOXTParagraphListStyleCircle,
	kOXTParagraphListStyleSquare,
	kOXTParagraphListStyleNumeric,
	kOXTParagraphListStyleLowerCase,
	kOXTParagraphListStyleUpperCase,
	kOXTParagraphListStyleLowerRoman,
	kOXTParagraphListStyleUpperRoman,
	kOXTParagraphListStyleSkip,
};

// MW-2012-01-25: [[ ParaStyles ]] A collection of paragraph attributes.
struct OXTParagraphAttrs
{
	unsigned flags : 20;
	unsigned text_align : 2;
	unsigned list_style : 4;
	unsigned list_depth : 4;
	bool vgrid : 1;
	bool hgrid : 1;
	bool dont_wrap : 1;
	// MW-2012-03-05: [[ HiddenText ]] True if the paragraph isn't currently
	//   being displayed.
	bool hidden : 1;
	uint8_t border_width;
	uint8_t padding;
	int16_t first_indent;
	int16_t left_indent;
	int16_t right_indent;
	int16_t space_above;
	int16_t space_below;
	uint16_t tab_count;
	uint16_t *tabs;
	uint16_t list_index;
	uint32_t background_color;
	uint32_t border_color;
    OXTStringRef metadata;
    
    uint16_t alignments_count;
    intenum_t *alignments;

	OXTParagraphAttrs(void)
	{
		memset(this, 0, sizeof(OXTParagraphAttrs));
	}
};

class OXTSegment;

/* OXTParagraphCursorType describes the type of cursor (caret) which can be
 * requested when using 'getcursorrect'. */
enum OXTParagraphCursorType
{
    /* The full cursor rect, ignoring RTL split cursors. */
    kOXTParagraphCursorTypeFull,
    
    /* The primary part of an RTL cursor. */
    kOXTParagraphCursorTypePrimary,
    
    /* The secondary part of an RTL cursor. */
    kOXTParagraphCursorTypeSecondary,
};

/* The place and the size of a cursor in its paragraph. This is an OXTRectangle
 * with 32 bits for each number: a paragraph can be higher than 32767 pixels, a
 * line of it can be wider, and the height is less than nothing in between when
 * the lines are one pixel high. */
struct OXTParagraphCursorRect
{
	int32_t x, y;
	int32_t width, height;
};

// Don't change this until everything dealing with fields, paragraphs, etc
// is capable of dealing with 32-bit offsets or things will break!
#define PARAGRAPH_MAX_LEN	INT32_MAX

class OXTParagraph : public OXTDLlist
{
	OXTField *parent;
	OXTAutoStringRef m_text;
	OXTBlock *blocks;
    OXTSegment *segments;
	OXTLine *lines;
	findex_t focusedindex;
	findex_t startindex, endindex, originalindex;
    bool moving_left, moving_forward;        // Need to know direction for BiDi support
	uint2 opened;
	uint1 state;
	// MP-2013-09-02: [[ FasterField ]] If true, it means the paragraph needs layout.
	bool needs_layout : 1;
	// OXT-Beyond: whether the paragraph had more than one segment when its
	//   lines and segments were last deleted (see deletelines). A legacy save
	//   gives its blocks F_HAS_TAB from that while it is not laid out, as it
	//   did from the freed segments before.
	bool had_several_segments : 1;

	// OXT-Beyond: whether the text that was wrapped has a mark at which a line can
	//   end in a word that is too wide for it (see OXTSegment::FindBreakInWord)
	bool has_marks_in_words : 1;
	// OXT-Beyond: whether one of the lines has a word that is wider than the
	//   width the text wraps at (see computelineinneroffset)
	bool has_word_too_wide : 1;
	// OXT-Beyond: whether the insertion point is where it has to be already (see keepfocus)
	bool keeps_focus : 1;
	// MW-2012-01-25: [[ ParaStyles ]] This paragraphs collection of attrs.
	OXTParagraphAttrs *attrs;
    OXTTextDirection base_direction;

    static uint2 cursorwidth;
    
    // Dirty hack until we have a proper styled text object...
    friend class OXTSegment;
    friend class OXTLine;

public:
	OXTParagraph();
	// Where there is no memory for the text, the copy has none: see Copy
	OXTParagraph(const OXTParagraph &pref); 
	// A copy of a paragraph, or nil if there is no memory for its text
	static OXTParagraph *Copy(const OXTParagraph& p_paragraph);
	~OXTParagraph();

	//////////
	
	// This returns the codepoint at the given *unichar* index (not a codepoint
	// index). All increments and decrements should use the utility functions
	// below to ensure surrogate pairs are handled properly.
	codepoint_t GetCodepointAtIndex(findex_t p_index)
	{
		OXTAssert(p_index >= 0);
		// This assumes that the input string is valid UTF-16 and all surrogate
		// pairs are matched correctly.
		unichar_t t_lead, t_tail;
		t_lead = OXTStringGetCharAtIndex(*m_text, p_index);
		if (OXTStringIsValidSurrogatePair(*m_text, p_index))
		{
            t_tail = OXTStringGetCharAtIndex(*m_text, p_index + 1);
			return OXTStringSurrogatesToCodepoint(t_lead, t_tail);
		}
		return t_lead;
	}
	
	// Increments the index pointer to the next character, accounting for
	// surrogate pairs when it does so.
	findex_t IncrementIndex(findex_t p_in)
	{
		if (p_in < 0)
			return 0;
		unichar_t t_char = OXTStringGetCharAtIndex(*m_text, p_in);
        // SN-2015-09-08: [[ Bug 15895 ]] A field can end with half of a
        //  surrogate pair - in which case the index only increments by 1.
		if (0xD800 <= t_char && t_char < 0xDC00)
            return (findex_t)OXTU_min((uindex_t)(p_in + 2), OXTStringGetLength(*m_text));
		return p_in + 1;
	}
	
	// Decrements the index pointer to the previous character, accounting for
	// surrogate pairs when it does so.
	findex_t DecrementIndex(findex_t p_in)
	{
		if (p_in <= 0)
            return 0;
        unichar_t t_char = OXTStringGetCharAtIndex(*m_text, p_in - 1);
		if (0xDC00 <= t_char && t_char < 0xE000)
			return p_in - 2;
		return p_in - 1;
	}
    
    // Scans from the given index to the next word break
    findex_t NextWord(findex_t);
    
    // Scans from the given index to the previous word break
    findex_t PrevWord(findex_t);
    
    // Scans from the given index to the next character break
    findex_t NextChar(findex_t);
    
    // Scans from the given index to the previous charcter break
    findex_t PrevChar(findex_t);
	
	// Returns true if the given character is a word break (e.g. space)
	static bool TextIsWordBreak(codepoint_t);
	
	// Returns true if the given character is a line break (e.g. '\n')
	static bool TextIsLineBreak(codepoint_t);
	
	// Returns true if the given character is a sentence break
	static bool TextIsSentenceBreak(codepoint_t);
	
	// Returns true if the given character is a paragraph break
	static bool TextIsParagraphBreak(codepoint_t);
	
	// Returns true if the given character is punctuation
	static bool TextIsPunctuation(codepoint_t);
	
	// Scans the given string for the next paragraph break character and
	// returns the index of the character following the break
	static bool TextFindNextParagraph(OXTStringRef p_string, findex_t p_after, findex_t &r_next_para);
	
	// Creates a new block at the end of this paragraph
	// (nil if there is no memory for the text)
	OXTBlock* AppendText(OXTStringRef p_text);
	
	// Returns true if the paragraph is empty
	bool IsEmpty()
	{
		return gettextlength() == 0;
	}
	
	// OXT-Beyond: see has_marks_in_words
	bool HasMarksInWords() const
	{
		return has_marks_in_words;
	}

	// Returns the mutable stringref that is used internally by hte paragraph.
	// Note that this string ref is volatile across any calls that modify the
	// paragraph in any way and should not be retained.
	OXTStringRef GetInternalStringRef() const
	{
		return *m_text;
	}
	
	////////// BIDIRECTIONAL SUPPORT
    
    OXTTextDirection getbasetextdirection() const
    {
        if (base_direction == kOXTTextDirectionAuto)
            return parent->getbasetextdirection();
        return base_direction;
    }
    
    void SetBlockDirectionLevel(findex_t si, findex_t ei, uint8_t level);
    
    void resolvetextdirections();
    
    //////////
	
	bool visit(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor* p_visitor);

	// (Virtual, so that the file that asks all objects of a stack does not need those of the fields)
	virtual uint32_t getminimumstackfileversion(void);
	
	// MW-2012-03-04: [[ StackFile5500 ]] If 'is_ext' is true then this paragraph
	//   has an attribute extension.
	IO_stat load(IO_handle stream, uint32_t version, bool is_ext);
	IO_stat save(IO_handle stream, uint4 p_part, uint32_t p_version);
	
	// MW-2012-02-14: [[ FontRefs ]] Now takes the parent fontref so it can compute
	//   block's fontrefs.
	void open(OXTFontRef parent_font);
	void close();
	
	OXTField *getparent()
	{
		return parent;
	}
	
	void setparent(OXTField *newparent);

	// MW-2012-02-14: [[ FontRefs ]] Invoked to recompute the block's fontrefs based
	//   on a new parent fontref.
	bool recomputefonts(OXTFontRef parent_font);

	// Copies the current contents of the paragraph
	bool copytextasstringref(OXTStringRef& r_string);

	// Iterate backwards starting at p_index and return the first index in the
	// paragraph before which a word-break can occur.
	findex_t findwordbreakbefore(OXTBlock *p_block, findex_t p_index);

	// Iterate forwards starting at p_index and return the first index in the
	// paragraph after which a word-break can occur.
	findex_t findwordbreakafter(OXTBlock *p_block, findex_t p_index);

	// Remove all empty blocks in the paragraph starting at
	// the specified block (inclusive).
	Boolean clearzeros(OXTBlock *start_from = nil);
	
	// Return the list of blocks:
	//   - called by OXTField::getparagraphmacstyles
	OXTBlock *getblocks()
	{
		return blocks;
	}

	// Return the list of lines in the paragraph, if any.
	OXTLine *getlines(void) const
	{
		return lines;
	}

	// OXT-Beyond: where there is no memory for the lines of all the text of a field, some
	//   of its paragraphs have none. This one gets its lines here if it is one of them: for what
	//   looks for a place in them.
	void ensurelines(void)
	{
		if (lines == NULL)
			layout(false);
	}

	// Leaves it without lines, until it is asked for them or the field is laid out again
	void leavewithoutlines(void)
	{
		deletelines();
	}
    
    // Return the list of segments in the paragraph, if any.
	OXTSegment *getsegments(void) const
	{
		return segments;
	}

	// OXT-Beyond: whether the paragraph had more than one segment when it
	//   was last laid out (kept by deletelines once its segments are gone).
	bool hadseveralsegments(void) const
	{
		return had_several_segments;
	}

	// Make sure style-runs that are next to each other don't have
	// the same attributes.
	// This is called in a number of places after style mutation has
	// been applied.
	void defrag();

	// Return the block containing the given index - if forinsert is
	// true, then it splits the block at that point.
	// Called by:
	//   OXTField::finsert - to check the charset of the target block
	//   OXTField::verifyindex - to check the integrity of an index
	//   OXTField::getlinkdata - to check if the given block is a link
	OXTBlock *indextoblock(findex_t tindex, Boolean forinsert, bool for_navigation = false);

	// Join this paragraph with the next paragraph or split the current
	// paragraph at the focused index.
	// Called by:
	//   OXTField::joinparagraphs
	//   OXTField::settextindex
	//   OXTField::gettextatts (to fetch partial parts of a paragraph)
	//   OXTField::settextatts (to insert partial parts of a paragraph)
	//   OXTField::insertparagraph
	// MW-2014-05-28: [[ Bug 12303 ]] If 'preserve' is true, then the paragraph styles
    //   of 'this' paragraph are never changed (used when setting 'text' of a chunk).
	void join(bool p_preserve_styles_if_zero_length = false);
	// (False if there is no memory for it: the text stays in this paragraph, and the next
	// one is empty. Without the memory for a join the paragraphs stay two. The script is told.)
    bool split();
    bool split(findex_t p_position);

	// Delete the text from si to ei in the paragraph.
	// The 'styling_mode' determines what block is left at si.
	// If it is 'frombefore' then no block is left so any text inserted at si will
	// take styles from the preceeding block.
	// If it is 'fromafter' then a zero length block with the same style as the first
	// char in the deleted string is left so any text inserted at si will take
	// styles from the first char in the deleted string.
	// If it is 'none' then a zero length block with no styles is left so any text
	// inserted at si will have no style.
	void deletestring(findex_t si, findex_t ei, OXTFieldStylingMode p_preserve_first_style = kOXTFieldStylingFromBefore);

	// Delete the current selection in the paragraph.
	// Called by:
	//   OXTField::deleteselection
	void deleteselection();

	// Return a copy of the current selected portion of the paragraph as a new
	// paragraph, or nil if there is no memory for it.
	// Called by
	//   OXTField::cloneselection
	OXTParagraph *copyselection();

	// Insert the given string into the paragraph at the focusedindex.
    // Called by any client that does text insertion.
	void finsertnobreak(OXTStringRef p_string, OXTRange p_range);
    Boolean finsertnew(OXTStringRef p_string);

	// Delete the specified chunk at the focusedindex and return the deleted
	// string in undopgptr.
	int2 fdelete(Field_translations type, OXTParagraph *&undopgptr);

	// Move the focused index to the place specified by type.
	// Called by:
	//   OXTField::fmove
	uint1 fmovefocus(Field_translations type, bool force_logical = false);

	// OXT-Beyond: while this is set, the place that a key went to stays when setfocus is given its point. It was
	// looked for again there, and another one was found where Hebrew or Arabic stands beside other text, before
	// a tab behind text of another style and before a line break: the key led nowhere then (inherited from
	// LiveCode). Only a char without a width is gone over together with the one before it.
	// Called by:
	//   OXTField::fmove
	void keepfocus(bool p_keep)
	{
		keeps_focus = p_keep;
	}

    void EnterAsSeen(bool p_to_right, bool p_from_above);
    bool GoesToEndOfSelection(bool p_to_right, bool p_ends_here);

    uint1 fmovefocus_visual(Field_translations type);
    bool MoveAsSeen(bool p_to_right, bool p_by_words, bool p_is_there, OXTBlock *p_block, findex_t p_index);
    findex_t EndOfNextWord(findex_t p_in);
    findex_t StartOfPrevWord(findex_t p_in);
    bool IsInWord(findex_t p_index);
    bool IsSentenceEnd(findex_t p_index);
    bool IsSeenAt(findex_t p_index, findex_t p_other, uint2 fixedheight);
    bool IsSeenInOrder() const;
    bool IsReadToRight() const;
    OXTBlock *GetBlockBeside(OXTBlock *p_block, bool p_to_right) const;
    bool MoveOver(bool p_to_right, bool p_by_words, OXTBlock*& x_block, findex_t& x_index);

	// Initialize the text buffer
	// Called by:
	//   OXTField::getparagraphmacstyles
	//   OXTField::getparagraphshasunicode
	void inittext();

	// Reset the dirtywidths of each line in the paragraph.
	// Called by:
	//   OXTField::updateparagraph
	void clean();

	// If there is no text buffer then initialize it and return the length of the
	// paragraph in bytes.
    // SN-2014-04-04 [[ CombiningChars ]] We want to be able to get the numbers of actual characters of a paragraph
    // not the numbers of codeunits.
	findex_t gettextlength(bool p_char_indices = false)
	{
		if (blocks == NULL)
			inittext();
			
        if (p_char_indices)
        {
            OXTRange t_cu_range = {0,OXTStringGetLength(*m_text)};
            OXTRange t_char_range;
            if (!OXTStringUnmapIndices(*m_text, kOXTCharChunkTypeGrapheme, t_cu_range, t_char_range))
            {
                OXTNoMemoryTellScript();
                return t_cu_range . length;
            }
            return t_char_range . length;
        }
        else
            return OXTStringGetLength(*m_text);
	}

	// Same as gettextsize, except adjust by one for the CR character.
	findex_t gettextlengthcr(bool p_char_indices = false)
	{
		return gettextlength(p_char_indices) + 1;
	}

	// 'gettext()' returns a direct pointer to the backstore
	// Called by:
	//   OXTField::getparagraphtext
	//   OXTField::getparagraphtextrtf
	//   OXTField::sort
	//   OXTField::find
	//   OXTField::gettext
	//   OXTField::selectedtext
	//   OXTIdeScriptColorize::exec
	//const char *gettext_raw();

	// Return the text as HTML formatted string.
	// Called by:
	//   OXTField::gethtmltext
	// Clear everything in the current paragraph and set the text to the
	// given string.
	// Called by:
	//   OXTField::settext
	//   OXTHctext::settext
	// (False if there is no memory for it: the paragraph is as it was.)
	bool settext(OXTStringRef p_string);

	// Calculate the maximum of the width, ascender and descender of all
	// lines that make up the paragraph.
	// Called by:
	//   OXTField::recompute
	void getmaxline(int32_t &width, uint2 &aheight, uint2 &dheight);

	// OXT-Beyond: as high as its label is too, if it has one, and how much higher
	// that is than the line it stands in
	void includelabel(uint2& x_ascent, uint2& x_descent, uint2& r_label_overhang);

	// Calculate the height of the paragraph, using the given fixedheight
	// if non-zero.
	// Called in a great many places!!
	// (A long text with no return in it is higher than 16 bits can say.)
	int32_t getheight(uint2 fixedheight) const;

	// Calculate the width of the paragraph (which is the maximum of all
	// line widths).
	// Called by:
	//   OXTField::updateparagraph
	//   OXTField::fdel
	int32_t getwidth() const;

	// Returns true if any part of the line is selected.
	// Called by:
	//   OXTField::kfocus
	//   OXTField::kunfocus
	//   OXTField::mfocus
	//   OXTField::positioncursor
	//   OXTField::startselection
	//   OXTField::endselection
	//   OXTField::unselect
	//   OXTField::deleteselection
	//   OXTField::fmove
	//   OXTField::selectedmark
	//   OXTField::cloneselection
	//   OXTField::copytext
	Boolean isselection();

	// Return the current selected range in the paragraph
	// Called by:
	//   OXTField::typetext
	//   OXTField::selectedmark
	//   OXTField::cloneselection
	void getselectionindex(findex_t &si, findex_t &ei);

	// Set the selected range of the paragraph
	// Called by:
	//   OXTField::undo (front == back == False)
	//   OXTField::unselect (removes selection)
	//   OXTField::freturn (removes selection)
	//   OXTField::settextindex (removes selection, sets to a single index)
	//   OXTField::gettextatts (used to mark for split/join)
	//   OXTField::settextatts (used to mark for split/join)
	//   OXTField::seltext (removes selection, selects range/front/back)
	void setselectionindex(findex_t si, findex_t ei, Boolean front, Boolean back);

	// Reverses the 'originalindex' position in the paragraph
	// Called by:
	//   OXTField::reverse
	void reverseselection();

	// OXT-Beyond: the selection does not go on above the paragraph (p_front) or
	// below it (p_back); what is selected of it stays.
	// Called by:
	//   OXTField::setfocus
	void clearselectionflags(bool p_front, bool p_back)
	{
		if (p_front)
			state &= ~PS_FRONT;
		if (p_back)
			state &= ~PS_BACK;
	}

	// OXT-Beyond: moves only the position of the cursor in the paragraph; what
	// is selected of it stays.
	// Called by:
	//   OXTField::readylineextend
	void setfocusedindex(findex_t p_index)
	{
		focusedindex = p_index;
	}

	// Computes the height of the field (using fixedheight if non-zero) up
	// to and including the line containing tindex.
	// Called by:
	//   OXTField::getlinkdata
	//   OXTField::gettextatts
	int32_t getyextent(findex_t tindex, uint2 fixedheight);

	// Set the hilite flag of the paragraph (overrides selected range)
	// Called by:
	//   OXTField::kfocus (list mode)
	//   OXTField::setfocus (list mode)
	//   OXTField::clearhilites
	//   OXTField::seltext (list mode)
	//   OXTField::sethilitedlines (list mode)
	//   OXTField::hiliteline (list mode)
	void sethilite(Boolean newhilite);

	// Returns true if the paragraph is 'list' hilited.
	// Called by:
	//   OXTField::setfocus (list mode)
	//   OXTField::clearhilites
	//   OXTField::hilitedline(s)
	//   OXTField::hiliteline
	//   OXTField::selectedtext (list mode)
	//   OXTField::selectedmark
	//   OXTField::cloneselection
	Boolean gethilite();

	// MW-2012-02-08: [[ FlaggedRanges ]] Get the ranges of indices which have the
	//   flagged status set to true - these are then adjusted by delta.
	// MW-2012-02-24: [[ FieldChars ]] Pass in the part_id so the paragraph can map
	//   field indices to char indices.
    // MW-2013-07-31: [[ Bug 10957 ]] Pass in the start of the paragraph as a byte
	//   offset so that the correct char offset can be calculated.
    void getflaggedranges(uint32_t p_part_id, findex_t si, findex_t ei, int32_t p_delta, OXTInterfaceFieldRanges& r_ranges);
    
	// Return true if the paragraph completely fits in theight. Otherwise, return
	// false and set lastline to the line that would be clipped.
	// Called by:
	//   OXTField::getprop
	Boolean pageheight(uint2 fixedheight, uint2 &theight, OXTLine *&lastline);

    // JS-2013-05-15: [[ PageRanges ]] pagerange as variant of pageheight
	// Return true if the paragraph completely fits in theight. Otherwise, return
	// false and set lastline to the line that would be clipped.
	// Called by:
	//   OXTField::getprop
    // MW-2014-04-11: [[ Bug 12182 ]] Make sure we use uint4 for field indicies.
    Boolean pagerange(uint2 fixedheight, uint2 &theight, uint4 &tend, OXTLine *&lastline);

	// OXT-Beyond: what is left of the paragraph from a line on, or all of it with the space
	// above it when the line is nil: how high that is, and how many characters it has.
	void pagerest(uint2 fixedheight, OXTLine *firstline, uint4 &r_height, uint4 &r_length);

	// Returns true if any of the paragraph attributes are non-default.
	bool hasattrs(void);
    
    // Clear attrs if they are not needed
	void cleanattrs(void);
    
	// Copies all the attributes from the given paragraph.
	void copyattrs(const OXTParagraph& other);
	// Fetches the paragraph attributes from the src array.
    void fetchattrs(OXTArrayRef src);
	// Clears the paragraph attributes.
	void clearattrs(void);
	// Unserializes the paragraph attributes from stream.
	IO_stat loadattrs(IO_handle stream, uint32_t version);
	// Serializes the paragraph attributes into stream.
	IO_stat saveattrs(IO_handle stream, uint32_t p_version);
	// MW-2012-02-21: [[ FieldExport ]] Fills in the appropriate members of the
	//   field export struct.
	void exportattrs(OXTFieldParagraphStyle& x_style);
	// MW-2012-03-04: [[ FieldImport ]] Set the attributes of the paragraph to those described
	//  by the style.
	void importattrs(const OXTFieldParagraphStyle& x_style);
	// MW-2012-03-03: [[ StackFile5500 ]] Computes the size of the attrs when serialized.
	// False, and the script is told, if there is no memory to find it out.
	bool measureattrs(uint32_t p_version, uint32_t& r_size);
    // SN-2015-05-01: [[ Bug 15175 ]] Make easier to find out whether we need an extra flag
    bool hasextraflag(void);

	// MW-2012-03-05: [[ HiddenText ]] Get whether the paragraph is hidden or not.
	bool gethidden(void) const;

	// OXT-Beyond: the paragraph's own backgroundColor, when it has one (its
	//   words are on it: OXTBlock::GetEffectiveForeColor)
	bool getownbackcolor(OXTColor &r_color) const;

	// Get the (effective) listStyle.
	uint32_t getliststyle(void) const;
	// Set the liststyle property directly.
    void setliststyle(uint32_t new_list_style);

	// Returns true if the paragraph has listIndex set.
	bool haslistindex(void) const;
	// Gets the index of the pargraph, if set.
	uint32_t getlistindex(void) const;
	// Sets the index of the paragraph.
	void setlistindex(uint32_t new_list_index);

	// Get the (effective) listDepth
	uint32_t getlistdepth(void) const;
	// Get the (effective) textAlign.
	uint32_t gettextalign(void) const;
	// Get the (effective) spaceBefore.
	int32_t getspaceabove(void) const;
	// Get the (effective) spaceAfter.
	int32_t getspacebelow(void) const;
	// Get the (effective) borderWidth.
	int32_t getborderwidth(void) const;
	// Get the (effective) padding.
	int32_t getpadding(void) const;
	// Get the (effective) horizontal padding (adjusted for vgrid/hgrid mode)
	int32_t gethpadding(void) const;
	// Get the (effective) vertical padding (adjusted for vgrid/hgrid mode)
	int32_t getvpadding(void) const;
	// Get the (effective) firstIndent
	int32_t getfirstindent(void) const;
	// Get the (effective) leftIndent
	int32_t getleftindent(void) const;
	// Get the (effective) rightIndent
	int32_t getrightindent(void) const;

	// Get the (effective) listIndent
	int32_t getlistindent(void) const;
	// Get the (effective) width of any list label.
	int32_t getlistlabelwidth(void) const;

	// Whether the paragraph has tabs of its own.
	bool hastabs(void) const;
	// Fetch the (effective) tabs for the paragraph: at least one.
	void gettabs(uint16_t*& r_tabs, uint16_t& r_tab_count, Boolean& r_fixed) const;
    void gettabaligns(intenum_t*& r_tabaligns, uint16_t& r_tab_count) const;
	// Get the (effective) hGrid.
	bool gethgrid(void) const;
	// Get the (effective) vGrid.
	bool getvgrid(void) const;
	// Get the (effective) dontWrap.
	bool getdontwrap(void) const;
	// Get the (effective) table width (or zero if table mode is not on).
	int32_t gettablewidth(void) const;

	// Returns the metadata for the current paragraph.
    OXTStringRef getmetadata(void) const;
	// Set the metadata property for the current paragraph.
    void setmetadata(OXTStringRef metadata);

	// Returns true if the top border will be elided due to hGrid
	bool elidetopborder(void) const;
	// Returns true if the bottom border will be elided due to hGrid
	bool elidebottomborder(void) const;

	// Computes the width of the top border.
	int32_t computetopborder(void) const;
	// Computes the width of the bottom border.
	int32_t computebottomborder(void) const;

	// Computes the maximum length of a normal and first line for the current paragraph.
	void computelayoutwidths(int32_t& r_normal, int32_t& r_first) const;
	// Computes the left margin (distance to left of text).
	int32_t computeleftmargin(void) const;
	// Computes the right margin (distance to right of text).
	int32_t computerightmargin(void) const;
	// Computes the top margin (distance to top of text).
	int32_t computetopmargin(void) const;
	// Computes the bottom margin (distance to bottom of text).
	int32_t computebottommargin(void) const;
	// Computes the paragraph x offset and width.
	void computeparaoffsetandwidth(int32_t& r_offset, int32_t& r_width) const;
	// Computes the x offset and width of the paragraph box.
	void computeboxoffsetandwidth(int32_t& r_offset, int32_t& r_width) const;
	// Computes the offset of the given line from the left margin of the field.
	int32_t computelineoffset(OXTLine *line) const;
	// Computes the offset of the given line's text (taking into account lists) when fit into the given width.
	int32_t computelineinneroffset(int32_t p_layout_width, OXTLine *p_line) const;
	// Computes the inner (inside border) and outer (outside border) rects for the paragraph.
	void computerects(int32_t x, int32_t y, int32_t layout_width, int32_t pg_width, int32_t pg_height, OXTRectangle32& r_outer, OXTRectangle32& r_inner) const;
	// Adjust paragraph rects to take into account fixed width table setting
	void adjustrectsfortable(OXTRectangle32& x_inner_rect, OXTRectangle32& x_outer_rect);

	// Force the paragraph to re-flow itself depending on its setting of dontWrap.
    // AL-2014-09-22: [[ Bug 11817 ]] If p_check_redraw is true, returns true if the number of lines changes under this new layout
	bool layout(bool p_force, bool p_check_redraw = false);
    uindex_t countlines();
	
	// Draw the paragraph
	void draw(OXTDC *dc, int32_t x, int32_t y,
	          int32_t fixeda, int32_t fixedd,
			  findex_t fstart, findex_t fend,
	          findex_t compstart, findex_t compend, findex_t compconvstart, findex_t compconvend,
			  int32_t textwidth, int32_t pgheight, int32_t sx, int32_t swidth,
	          uint2 pstyle);

	// Set the focus in the paragraph subject to various options...
	// Called by:
	//   OXTField::setfocus
	int2 setfocus(int4 x, int4 y, uint2 fixedheight,
	              Boolean extend, Boolean extendwords, Boolean extendlines,
	              int2 direction, Boolean first, Boolean last, Boolean deselect);

	// Return how much of the paragraph, from its top, has to be drawn anew
	// Called by:
	//   OXTField::updateparagraph
	int32_t getdirtyheight(uint2 fixedheight);

	// Compute the location of the cursor in the paragraph if the focused index were fi
	// Called by:
	//   OXTField::replacecursor
	//   OXTField::dragtext
	//   OXTField::unselect
	//   OXTField::fcenter
	//   OXTField::fmove
	//   OXTField::getcompositionrect
	OXTParagraphCursorRect getcursorrect(findex_t fi, uint2 fixedheight, bool include_space, OXTParagraphCursorType type = kOXTParagraphCursorTypeFull);

	// Compute the (x, y) location of the given index in the paragraph
	// Called by:
	//   OXTField::centerfound
	//   OXTField::getlinkdata
	//   OXTField::gettextatts
	//   OXTField::returnloc
	//   OXTField::insertparagraph
	void indextoloc(findex_t tindex, uint2 fixedheight, coord_t &x, coord_t &y);
	// OXT-Beyond: the y, from the top of the paragraph, of the baseline of the
	//   line holding tindex: where draw() puts that line's text
	coord_t indextobaseline(findex_t tindex, uint2 fixedheight, int32_t fixedascent);

	// Compute the left and right hand side of the range of indices (si..ei)
	// Called by:
	//   OXTField::getlinkdata
	//   OXTField::gettextatts
	void getxextents(findex_t &si, findex_t &ei, coord_t &minx, coord_t &maxx);

	// Compute the indices of a click at (x, y).
	// If x is outside the bounds of the line containing y then:
	//   if <chunk> then return si = ei = 0
	//   else return whole line
	// If not wholeword then return single char at index
	// If char at loc is part of a link then return link bounds
	// Return start and end of word at loc (needs more refinement)
	// Called by:
	//   OXTField::locmark
	void getclickindex(int4 x, int4 y, uint2 fixedheight, findex_t &si, findex_t &ei, Boolean ww, Boolean chunk);

	// Return the attributes set on the given range. Returns true if there
	// are any set, otherwise false. In the case of some of the attrs not
	// being homogeneous, mixed is set to a bit mask indicating which ones
	// have several values.
	// Called by:
	//   OXTField::finsert (for charset purposes)
	//   OXTField::gettextatts
	// Set the attributes on the given range.
	// Called by:
	//   OXTField::finsert (for charset change purposes)
	//   OXTField::texttoparagraphs
	//   OXTField::htmltoparagraphs
	//   OXTField::settextatts
	//   OXTHcfield::buildf
	void restricttoline(findex_t& si, findex_t& ei);
	int32_t heightoflinewithindex(findex_t si, uint2 fixedheight);
	
	uint2 getopened()
	{
		return opened;
	}
	OXTParagraph *next()
	{
		return (OXTParagraph *)OXTDLlist::next();
	}
	OXTParagraph *prev()
	{
		return (OXTParagraph *)OXTDLlist::prev();
	}
	const OXTParagraph *next() const
	{
		return (const OXTParagraph *)OXTDLlist::next();
	}
	const OXTParagraph *prev() const
	{
		return (OXTParagraph *)OXTDLlist::prev();
	}
	void totop(OXTParagraph *&list)
	{
		OXTDLlist::totop((OXTDLlist *&)list);
	}
	void insertto(OXTParagraph *&list)
	{
		OXTDLlist::insertto((OXTDLlist *&)list);
	}
	void appendto(OXTParagraph *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	void append(OXTParagraph *node)
	{
		OXTDLlist::append((OXTDLlist *)node);
	}
	void splitat(OXTParagraph *node)
	{
		OXTDLlist::splitat((OXTDLlist *)node) ;
	}
	OXTParagraph *remove(OXTParagraph *&list)
	{
		return (OXTParagraph *)OXTDLlist::remove((OXTDLlist *&)list);
	}

	// (Or nil if there is no memory for it)
	OXTParagraph *copystring(findex_t si, findex_t ei);

	// TODO: this should probably return a StringRef or a codepoint...
	static uint32_t getliststylebullet(uint32_t p_list_style, bool as_unicode);
	
	static void formatliststyleindex(uint32_t p_list_style, uint32_t p_index, char r_index_buffer[PG_MAX_INDEX_SIZE], const char*& r_string, uint32_t& r_length);

	bool imagechanged(OXTImage *p_image, bool p_deleting);

    OXTBlock* extendup(OXTBlock *bptr, findex_t &si);
    OXTBlock* extenddown(OXTBlock *bptr, findex_t &ei);

    // Set the flag Lines not synched
    void setDirty() { state |= PS_LINES_NOT_SYNCHED; }

    void layoutchanged() { needs_layout = true; }
    bool getneedslayout() { return needs_layout; }
    
    //////////

    void GetEncoding(OXTExecContext &ctxt, intenum_t& r_encoding);

    void GetTextAlign(OXTExecContext& ctxt, intenum_t*& r_value);
    void GetEffectiveTextAlign(OXTExecContext& ctxt, intenum_t& r_value);
    void SetTextAlign(OXTExecContext& ctxt, intenum_t *p_value);

    void GetListStyle(OXTExecContext& ctxt, intenum_t &r_style);
    void SetListStyle(OXTExecContext& ctxt, intenum_t p_style);

    void GetListDepth(OXTExecContext& ctxt, uinteger_t*& r_depth);
    void SetListDepth(OXTExecContext &ctxt, uinteger_t *p_depth);

    void GetListIndent(OXTExecContext& ctxt, integer_t *&r_indent);
    void SetListIndent(OXTExecContext& ctxt, integer_t *p_indent);

    void GetListIndex(OXTExecContext& ctxt, uinteger_t*& r_list_index);
    void GetEffectiveListIndex(OXTExecContext& ctxt, uinteger_t& r_list_index);
    void SetListIndex(OXTExecContext& ctxt, uinteger_t *p_list_index);

    void GetFirstIndent(OXTExecContext& ctxt, integer_t*& r_indent);
    void GetEffectiveFirstIndent(OXTExecContext& ctxt, integer_t& r_indent);
    void SetFirstIndent(OXTExecContext& ctxt, integer_t *p_indent);

    void GetLeftIndent(OXTExecContext& ctxt, integer_t*& r_indent);
    void GetEffectiveLeftIndent(OXTExecContext& ctxt, integer_t& r_indent);
    void SetLeftIndent(OXTExecContext& ctxt, integer_t *p_indent);

    void GetRightIndent(OXTExecContext& ctxt, integer_t*& r_indent);
    void GetEffectiveRightIndent(OXTExecContext& ctxt, integer_t& r_indent);
    void SetRightIndent(OXTExecContext& ctxt, integer_t *p_indent);

    void GetSpaceAbove(OXTExecContext& ctxt, uinteger_t *&r_space);
    void GetEffectiveSpaceAbove(OXTExecContext& ctxt, uinteger_t& r_space);
    void SetSpaceAbove(OXTExecContext& ctxt, uinteger_t *p_space);

    void GetSpaceBelow(OXTExecContext& ctxt, uinteger_t*& r_space);
    void GetEffectiveSpaceBelow(OXTExecContext& ctxt, uinteger_t& r_space);
    void SetSpaceBelow(OXTExecContext& ctxt, uinteger_t *p_space);

    void DoSetTabStops(OXTExecContext &ctxt, bool p_is_relative, const vector_t<uinteger_t> &p_tabs);
    void DoGetTabStops(OXTExecContext &ctxt, bool p_is_relative, vector_t<uinteger_t> &r_tabs);

    void GetTabWidths(OXTExecContext& ctxt, vector_t<uinteger_t> &r_tabs);
    void GetEffectiveTabWidths(OXTExecContext& ctxt, vector_t<uinteger_t> &r_tabs);
    void SetTabWidths(OXTExecContext& ctxt, const vector_t<uinteger_t> &p_tabs);

    void GetTabStops(OXTExecContext& ctxt, vector_t<uinteger_t> &r_tabs);
    void GetEffectiveTabStops(OXTExecContext& ctxt, vector_t<uinteger_t> &r_tabs);
    void SetTabStops(OXTExecContext& ctxt, const vector_t<uinteger_t>& p_tabs);

    void GetTabAlignments(OXTExecContext& ctxt, OXTInterfaceFieldTabAlignments &r_alignments);
    void GetEffectiveTabAlignments(OXTExecContext& ctxt, OXTInterfaceFieldTabAlignments &r_alignments);
    void SetTabAlignments(OXTExecContext& ctxt, const OXTInterfaceFieldTabAlignments &p_alignments);
    
    void GetBackColor(OXTExecContext& ctxt, OXTInterfaceNamedColor &r_color);
    void GetEffectiveBackColor(OXTExecContext& ctxt, OXTInterfaceNamedColor &r_color);
    void SetBackColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor &p_color);

    void GetBorderColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
    void GetEffectiveBorderColor(OXTExecContext& ctxt, OXTInterfaceNamedColor &r_color);
    void SetBorderColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor &p_color);

    void GetBorderWidth(OXTExecContext& ctxt, uinteger_t*& r_width);
    void GetEffectiveBorderWidth(OXTExecContext& ctxt, uinteger_t& r_width);
    void SetBorderWidth(OXTExecContext& ctxt, uinteger_t *p_width);

    void GetPadding(OXTExecContext& ctxt, uinteger_t*& r_padding);
    void GetEffectivePadding(OXTExecContext& ctxt, uinteger_t& r_padding);
    void SetPadding(OXTExecContext& ctxt, uinteger_t *p_padding);

    void GetHGrid(OXTExecContext& ctxt, bool*& r_has_hgrid);
    void GetEffectiveHGrid(OXTExecContext& ctxt, bool& r_has_hgrid);
    void SetHGrid(OXTExecContext& ctxt, bool *p_has_hgrid);

    void GetVGrid(OXTExecContext& ctxt, bool*& r_has_vgrid);
    void GetEffectiveVGrid(OXTExecContext& ctxt, bool& r_has_vgrid);
    void SetVGrid(OXTExecContext& ctxt, bool *p_has_vrid);

    void GetDontWrap(OXTExecContext& ctxt, bool*& r_dont_wrap);
    void GetEffectiveDontWrap(OXTExecContext& ctxt, bool& r_dont_wrap);
    void SetDontWrap(OXTExecContext& ctxt, bool *p_dont_wrap);

    void GetEffectiveInvisible(OXTExecContext& ctxt, bool &r_invisible);
    void SetInvisible(OXTExecContext& ctxt, bool p_invisible);

    void GetMetadata(OXTExecContext& ctxt, OXTStringRef &r_metadata);
    void SetMetadata(OXTExecContext& ctxt, OXTStringRef p_metadata);


    //////////////////////////////////////////////////
    // IDE-related functions

    void SetForeColorOfCharChunk(OXTExecContext &ctxt, findex_t si, findex_t ei, const OXTInterfaceNamedColor &p_color);
    void SetTextStyleOfCharChunk(OXTExecContext &ctxt, findex_t si, findex_t ei, const OXTInterfaceTextStyle &p_text);
    void SetForeColorAndTextStyleOfCharChunk(OXTExecContext &ctxt, findex_t si, findex_t ei, const OXTInterfaceNamedColor &p_color, const OXTInterfaceTextStyle &p_style);
    void SetTextFontOfCharChunk(OXTExecContext &ctxt, findex_t si, findex_t ei, OXTStringRef p_fontname);
    void SetTextSizeOfCharChunk(OXTExecContext &ctxt, findex_t si, findex_t ei, uinteger_t *p_size);

private:
	// Flow the paragraph using the given parent font. This is called
	// in many places after the text/styles have changed to reflow
	// the paragraph wrapped to the field width.
	void flow(void);

	// Flow the paragraph for a single line using the given parent font.
	void noflow(void);

	// Delete the lines and segments computed for flow:
	//   - only called by OXTParagraph
	void deletelines();

	// Remove all the style-run blocks:
	//   - only called by OXTParagraph
	void deleteblocks();

	// Only called internally
	void fillselect(OXTDC *dc, OXTLine *lptr, int32_t x, int32_t y, int32_t height, int32_t sx, int32_t swidth);
	void drawcomposition(OXTDC *dc, OXTLine *lptr, int32_t x, int32_t y, int32_t height, findex_t compstart, findex_t compend, findex_t compconvstart, findex_t compconvend);
	void drawfound(OXTDC *dc, OXTLine *lptr, int32_t x, int32_t y, int32_t height, findex_t fstart, findex_t fend);

	OXTLine *indextoline(findex_t tindex);

	coord_t getx(findex_t tindex, OXTLine *lptr);

	// Mark all the lines in the given range as dirty
	void marklines(findex_t si, findex_t ei);

	// Compute the x-offsets for liststyle settings
	void getliststyleoffsets(int32_t& r_label_offset, int32_t& r_content_offset);

	void computelistindex(OXTParagraph *sentinal, uint32_t& r_index);
	void computeliststyleindex(OXTParagraph *startpara, char r_buffer[PG_MAX_INDEX_SIZE], const char*& r_string, uint32_t& r_length);
};

////////////////////////////////////////////////////////////////////////////////

// The styles that the layout asks for at every step stand here, and not with the others in
// paragrafattr.cpp, so that the compiler can put them where they are asked for. Each time
// a text changes, the heights and margins of all paragraphs of its field are added up
// (OXTField::do_recompute).

// A space above or below a paragraph, of which 16 bits are kept. Scripts can set up to 65535
// pixels. And a text with styles, such as html, can have a few pixels less than none, with
// which a paragraph overlaps the one beside it: what is far below nothing is a large space.
inline int32_t OXTParagraphGetSpace(int16_t p_space)
{
	return p_space < -1000 ? p_space + 65536 : p_space;
}

inline uint32_t OXTParagraph::getliststyle(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_LIST_STYLE) != 0)
		return attrs -> list_style;
	return kOXTParagraphListStyleNone;
}

inline uint32_t OXTParagraph::getlistdepth(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_LIST_STYLE) != 0)
		return attrs -> list_depth;
	return 0;
}

inline bool OXTParagraph::getvgrid(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_LIST_STYLE) != 0)
		return false;
	if (attrs != nil && (attrs -> flags & PA_HAS_VGRID) != 0)
		return attrs -> vgrid;
	return (parent -> getflags() & F_VGRID) != 0;
}

inline bool OXTParagraph::gethgrid(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_HGRID) != 0)
		return attrs -> hgrid;
	return (parent -> getflags() & F_HGRID) != 0;
}

inline bool OXTParagraph::getdontwrap(void) const
{
	if (getvgrid())
		return true;

	if (attrs != nil && (attrs -> flags & PA_HAS_DONT_WRAP) != 0)
		return attrs -> dont_wrap;

	return (parent -> getflags() & F_DONT_WRAP) != 0;
}

// MW-2012-03-05: [[ HiddenText ]] Compute whether the paragraph is hidden or not.
//   If there are no attributes, its not hidden; otherwise take the value in the
//   attrs struct.
inline bool OXTParagraph::gethidden(void) const
{
	if (attrs == nil)
		return false;
	return attrs -> hidden;
}

inline int32_t OXTParagraph::getspaceabove(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_SPACE_ABOVE) != 0)
		return OXTParagraphGetSpace(attrs -> space_above);
	return 0;
}

inline int32_t OXTParagraph::getspacebelow(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_SPACE_BELOW) != 0)
		return OXTParagraphGetSpace(attrs -> space_below);
	return 0;
}

inline int32_t OXTParagraph::getborderwidth(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_BORDER_WIDTH) != 0)
		return attrs -> border_width;
	return 0;
}

inline int32_t OXTParagraph::getpadding(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_PADDING) != 0)
		return attrs -> padding;
	return 0;
}

// MW-2012-03-19: [[ Bug 10069 ]] The horizontal padding is a function of the leftMargin
//   of the field if the padding and vgrid props are not set on the paragraph but vgrid
//   is set on the field.
inline int32_t OXTParagraph::gethpadding(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_PADDING) != 0)
		return attrs -> padding;
	if ((attrs == nil || (attrs -> flags & PA_HAS_VGRID) == 0) && parent -> getflag(F_VGRID))
		return OXTU_max(0, parent -> getleftmargin() - 3);
	return 0;
}

// MW-2012-03-19: [[ Bug 10069 ]] The vertical padding always defaults to zero.
inline int32_t OXTParagraph::getvpadding(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_PADDING) != 0)
		return attrs -> padding;
	return 0;
}

inline int32_t OXTParagraph::getfirstindent(void) const
{
	if (getvgrid())
		return 0;
	if (attrs != nil && (attrs -> flags & PA_HAS_FIRST_INDENT) != 0)
		return attrs -> first_indent;
	return parent -> getfirstindent();
}

inline int32_t OXTParagraph::getleftindent(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_LEFT_INDENT) != 0)
		return attrs -> left_indent;
	return 0;
}

inline int32_t OXTParagraph::getrightindent(void) const
{
	if (attrs != nil && (attrs -> flags & PA_HAS_RIGHT_INDENT) != 0)
		return attrs -> right_indent;
	return 0;
}

#endif
