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

//
// OXTField class declarations
//
#ifndef	FIELD_H
#define	FIELD_H

#include "oxtcontrol.h"
#include "exec-interface-types.h"
#include "exec-property.h"
#include "exec-interface.h"

#include <vector>

#define SCROLL_RATE 100
#define MAX_PASTE_MESSAGES 32


// Type used to index into fields, paragraphs, blocks, etc
typedef int32_t findex_t;

// OXT-Beyond: how far the places in the text of a field go, in pixels. A paragraph can be
// higher, and a line wider, than the 16 bits go that a place on the card is kept in. What is
// farther away than this counts as this far: so a few such numbers can be added up, and the
// sum has room in 32 bits.
enum { kOXTFieldFarthestPlace = 1 << 28 };

inline int32_t OXTFieldPlaceFromReal(double p_pixels)
{
	return OXTRealToInteger<int32_t>(OXTClamp(p_pixels, -(double)kOXTFieldFarthestPlace, (double)kOXTFieldFarthestPlace));
}

////////////////////////////////////////////////////////////////////////////////

// MW-2012-02-20: [[ FieldExport ]] Structure representing a (flattened) para-
//   graph style used by the export visitor.
struct OXTFieldParagraphStyle
{
	bool has_text_align : 1;
	bool has_list_style : 1;
	bool has_first_indent : 1;
	bool has_left_indent : 1;
	bool has_right_indent : 1;
	bool has_space_above : 1;
	bool has_space_below : 1;
	bool has_tabs : 1;
	bool has_tab_alignments : 1;
	bool has_background_color : 1;
	bool has_border_width : 1;
	bool has_list_indent : 1;
	bool has_hgrid : 1;
	bool has_vgrid : 1;
	bool has_border_color : 1;
	bool has_dont_wrap : 1;
	bool has_padding : 1;
	bool has_metadata : 1;
	bool has_list_index : 1;
	
	unsigned text_align : 2;
	unsigned list_style : 4;
	unsigned list_depth : 4;
	bool vgrid : 1;
	bool hgrid : 1;
	bool dont_wrap : 1;
	// MW-2012-03-05: [[ HiddenText ]] Whether the paragraph is currently hidden.
	bool hidden : 1;
	
	uint8_t border_width;
	uint8_t padding;
	int16_t list_indent;
	int16_t first_indent;
	int16_t left_indent;
	int16_t right_indent;
	int16_t space_above;
	int16_t space_below;
	uint16_t tab_count;
	uint16_t *tabs;
	uindex_t tab_alignment_count;
	intenum_t *tab_alignments;
	uint32_t background_color;
	uint32_t border_color;
    OXTStringRef metadata;
	uint16_t list_index;
};

// MW-2012-02-20: [[ FieldExport ]] Structure representing a (flattened) char-
//   acter style used by the export visitor.
struct OXTFieldCharacterStyle
{
	bool has_text_color : 1;
	bool has_background_color : 1;
	bool has_link_text : 1;
	bool has_image_source : 1;
	bool has_metadata : 1;
	bool has_text_font : 1;
	bool has_text_style : 1;
	bool has_text_size : 1;
	bool has_text_shift : 1;
	
	uint32_t text_color;
	uint32_t background_color;
	OXTStringRef link_text;
	OXTStringRef image_source;
	OXTStringRef metadata;
	OXTNameRef text_font;
	uint2 text_style;
	uint2 text_size;
	int2 text_shift;
};

// MW-2012-02-20: [[ FieldExport ]] Flags describing what kind of export to
//   do.
typedef uint32_t OXTFieldExportFlags;
enum
{
	// If set, the callback will be invoked for paragraphs
	kOXTFieldExportParagraphs = 1 << 0,
	// If set, the callback will be invoked lines (only possible if the
	// field is open).
	kOXTFieldExportLines = 1 << 1,
	// If set, the callback will be invoked for runs
	kOXTFieldExportRuns = 1 << 2,
	// If set, the callback will be invoked with paragraph numbering information.
	kOXTFieldExportNumbering = 1 << 3,
	// If set, the callback will be invoked with the style information for
	// paragraphs.
	kOXTFieldExportParagraphStyles = 1 << 4,
	// If set, the callback will be invoked with the style information for
	// characters.
	kOXTFieldExportCharacterStyles = 1 << 5,
	// If set, the callback will be invoked with the flattened style infor-
	// mation taking into account inheritence.
	kOXTFieldExportFlattenStyles = 1 << 6,
};

enum OXTInterfaceFieldCursorMovement
{
    kOXTFieldCursorMovementDefault,
    kOXTFieldCursorMovementVisual,
    kOXTFieldCursorMovementLogical,
};

// MW-2012-02-20: [[ FieldExport ]] The event that occurred to cause the callback.
enum OXTFieldExportEventType
{
	kOXTFieldExportEventBeginParagraph,
	kOXTFieldExportEventEndParagraph,
	kOXTFieldExportEventLineBreak,
	kOXTFieldExportEventNativeRun,
	kOXTFieldExportEventUnicodeRun
};

// MW-2012-02-20: [[ FieldExport ]] The event data.
struct OXTFieldExportEventData
{
	// The current paragraph style (if requested).
	bool has_paragraph_style;
	OXTFieldParagraphStyle paragraph_style;
	// The current character style (if requested).
	bool has_character_style;
	OXTFieldCharacterStyle character_style;
	// The bytes comprising the current run (if a run event).
	OXTStringRef m_text;
	OXTRange m_range;
	// Whether this event is occuring on the first or last paragraph (or both).
	bool is_first_paragraph, is_last_paragraph;
	// The number of the paragraph (if requested).
	uint32_t paragraph_number;
};

// MW-2012-02-20: [[ FieldExport ]] Callback invoked for each paragraph and run
//   in a field. A paragraph is indicated by 'bytes' being nil; otherwise it is
//   a run. The callback should return 'false' if it wants to terminate.
typedef bool (*OXTFieldExportCallback)(void *context, OXTFieldExportEventType event_type, const OXTFieldExportEventData& event_data);

struct OXTInterfaceFieldRanges;
struct OXTInterfaceFieldRange;
// SN-2014-11-04: [[ Bug 13934 ]] Add forward declaration for the friends function of OXTField
struct OXTFieldLayoutSettings;
struct OXTParagraphCursorRect;

// Specifies how styling should be applied to replaced text.
enum OXTFieldStylingMode
{
	// The new text will have no style.
	kOXTFieldStylingNone,
	
	// The new text will take the style from the character before the start
	// of the insertion range.
	kOXTFieldStylingFromBefore,
	
	// The new text will take the style from the character after the start
	// of the insertion range.
	kOXTFieldStylingFromAfter,
};

////////////////////////////////////////////////////////////////////////////////

typedef OXTObjectProxy<OXTField>::Handle OXTFieldHandle;

class OXTField : public OXTControl, public OXTMixinObjectHandle<OXTField>
{
public:
    
    enum { kObjectType = CT_FIELD };
    using OXTMixinObjectHandle<OXTField>::GetHandle;
    
private:
    
	friend class OXTHcfield;
	OXTCdata *fdata;
	OXTCdata *scrolls;
	OXTParagraph *paragraphs;
	// The cards whose texts are open besides the one that is shown, by their ids: the one
	// that the stack is just leaving, and more than one when a handler goes on to another
	// card in the meantime
	std::vector<uint4> m_other_texts;
	// Whether it has come to the text that it shows from that of another card
	bool m_has_left_text = false;
	int4 textx;
	int4 texty;
	uint4 textheight;
	// (Ask gettextwidth(): this is as wide or wider)
	int32_t textwidth;
	int2 indent;
	// (With a fixedLineHeight, how far the text of each line goes up and down
	// from its baseline. When the deepest goes further down than a line is high,
	// the baselines are above their lines, and the first is less than nothing)
	int32_t fixeda;
	int32_t fixedd;
	uint2 fixedheight;
	findex_t foundlength;
	uint2 scrollbarwidth;
	uint2 ntabs;
	uint2 *tabs;
    uint2 nalignments;
    intenum_t *alignments;
	OXTParagraph *curparagraph;
	int4 cury;
	OXTParagraph *focusedparagraph;
	int4 focusedy;
	OXTParagraph *firstparagraph;
	int4 firsty;
	OXTParagraph *lastparagraph;
	findex_t foundoffset;
	OXTScrollbar *vscrollbar;
	OXTScrollbar *hscrollbar;
	OXTStringRef label;
    OXTTextDirection text_direction;
    OXTInterfaceFieldCursorMovement cursor_movement;
    OXTInterfaceKeyboardType keyboard_type : 4;
    OXTInterfaceReturnKeyType return_key_type : 4;

    // MM-2014-08-11: [[ Bug 13149 ]] Used to flag if a recompute is required during the next draw.
    bool m_recompute : 1;

	// OXT-Beyond: the widest paragraph is narrower than it was, or gone. Which one is the widest now
	// is looked for when the width is asked for (gettextwidth)
	bool m_widest_gone : 1;

	// OXT-Beyond: the colour of a paragraph's or a text run's own that the
	// words being drawn or read are on (getwordsback), else nil
	const OXTColor *m_words_back;

	// OXT-Beyond: how high the lines have been, above and below their
	// baseline, since the whole text was laid out, and how much higher the
	// label of a list was than its line (gettextoverhang)
	uint2 m_text_ascent;
	uint2 m_text_descent;
	uint2 m_label_overhang;
	
	static int2 clickx;
	static int2 clicky;
	static int4 goalx;

	static OXTRectangle cursorrectp;
    static OXTRectangle cursorrects;
	static Boolean cursoron;
	static OXTField *cursorfield;

	static Boolean extend;
	static Boolean extendwords;
	static Boolean extendlines;
	static Boolean contiguous;
	static int2 narrowmargin;
	static int2 widemargin;

	// The link that the mouse button went down on: the field that it is in, and
	// whether it is marked, which it is while the mouse is over it. A handler may
	// change the text before the button goes up: when the first or the last block
	// of the link is gone, both are nullptr.
	static OXTFieldHandle linkfield;
	static bool linkmarked;
	static OXTRectangle linkrect;
	static OXTBlock *linkstart;
	static OXTBlock *linkend;
	static findex_t linksi;
	static findex_t linkei;

	static findex_t composeoffset;
	static findex_t composelength;
	static Boolean composing;
	static findex_t composecursorindex;
	static findex_t composeconvertingsi;
	static findex_t composeconvertingei;

	// The fields that getactive(), getclicked() and getfound() give
	static OXTFieldHandle activefield;
	static OXTFieldHandle clickedfield;
	static OXTFieldHandle foundfield;

	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
public:
    
    // SN-2014-11-04: [[ Bug 13934 ]] Refactor the laying out the field when setting properties
    friend OXTParagraph* PrepareLayoutSettings(bool all, OXTField *p_field, uint32_t p_part_id, findex_t &si, findex_t &ei, OXTFieldLayoutSettings &r_layout_settings);
    // SN-2014-12-18: [[ Bug 14161 ]] Add a parameter to force the re-layout of a paragraph
    friend void LayoutParagraph(OXTParagraph* p_paragraph, OXTFieldLayoutSettings &x_layout_settings, bool p_force);
    friend void FinishLayout(OXTFieldLayoutSettings &x_settings);

	OXTField();
	OXTField(const OXTField &fref);

	// The field that has the selection or the insertion point (the selectedField), the one
	// that was clicked last (the clickField) and the one with the text that find found (the
	// foundField). There may be none (nil). Only fields say which one it is, and one that is
	// closed is none of them any more. In every message that is sent, a script can delete
	// it, or make it another one.
	static OXTField *getactive(void);
	static OXTField *getclicked(void);
	static OXTField *getfound(void);

	// At the start there is none
	static void initializeinuse(void);

	// There was a click that is in no field
	static void forgetclicked(void);

	// Nothing is found any more
	static void forgetfound(void);

	// To go to another card ends what was found, but find goes to the card that it is on:
	// find takes the field away for that time, and gives it back then
	static OXTFieldHandle takefound(void);
	static void givebackfound(OXTField *p_field);

	// OXT-Beyond: the colour of a paragraph's or a text run's own that the
	// words being drawn or read are on: OXTParagraph::draw and OXTBlock::draw
	// set it for the time they draw them, OXTBlock::GetEffectiveForeColor
	// for the time it reads them; nil otherwise. getlegacywords judges the
	// words on it. setwordsback returns the colour it replaces
	const OXTColor *getwordsback(void) const
	{
		return m_words_back;
	}
	const OXTColor *setwordsback(const OXTColor *p_back)
	{
		const OXTColor *t_old = m_words_back;
		m_words_back = p_back;
		return t_old;
	}
	// virtual functions from OXTObject
	virtual ~OXTField();
	virtual Chunk_term gettype() const;
	virtual const char *gettypestring();

	virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }

	virtual bool visit_self(OXTObjectVisitor *p_visitor);
	virtual bool visit_children(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor* p_visitor);

	virtual void open();
	virtual void close();
	virtual void kfocus();
	virtual void kunfocus();
	virtual Boolean kdown(OXTStringRef p_string, KeySym key);
	virtual Boolean mfocus(int2 x, int2 y);
	virtual void munfocus();
	virtual void mdrag(void);
	virtual Boolean mdown(uint2 which);
	virtual Boolean mup(uint2 which, bool p_release);
	virtual Boolean doubledown(uint2 which);
	virtual Boolean doubleup(uint2 which);
	virtual void timer(OXTNameRef mptr, OXTParameter *params);
	virtual void select();
	virtual uint2 gettransient() const;
	virtual void applyrect(const OXTRectangle &nrect);

	virtual void undo(Ustruct *us);
	virtual void recompute();

	// MW-2012-02-14: [[ FontRefs ]] Method called to recompute concrete fonts in the
	//   field.
	virtual bool recomputefonts(OXTFontRef parent_font, bool force);

	// virtual functions from OXTControl
	virtual IO_stat load(IO_handle stream, uint32_t version);
	virtual IO_stat extendedload(OXTObjectInputStream& p_stream, uint32_t version, uint4 p_length);
	virtual IO_stat save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version);
	virtual IO_stat extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version);

	virtual OXTControl *clone(Boolean attach, Object_pos p, bool invisible);
	virtual size_t getsizeofcopy(size_t& x_largest);
	virtual size_t getsizeofcarddata(uint4 p_card_id, size_t& x_largest);

	virtual void dragentered(void);
	virtual void dragleft(OXTStack *p_stack);

	virtual bool layer_computeopaque(void);
	virtual bool layer_computeunadorned(void);

	// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
	virtual void draw(OXTDC *dc, const OXTRectangle &dirty, bool p_isolated, bool p_sprite);
	
	virtual OXTCdata *getdata(uint4 cardid, Boolean clone);
	virtual void replacedata(OXTCdata *&data, uint4 newid);
	virtual void compactdata();
	virtual void resetfontindex(OXTStack *oldstack);
	virtual Exec_stat hscroll(int4 offset, Boolean doredraw);
	virtual Exec_stat vscroll(int4 offset, Boolean doredraw);
	virtual void readscrollbars();
	virtual void setsbrects();
	virtual void resetscrollbars(Boolean move);
	virtual void getwidgetthemeinfo(OXTWidgetInfo &widgetinfo);
	virtual void unlink(OXTControl *p_control);

	// What the key does, with the modifiers that are down: false when it is not for a field
	// (fieldkeys.cpp, mac-fieldkeys.cpp)
	bool getkeyfunction(KeySym key, OXTStringRef p_string, Field_translations& r_function);

	// OXTField functions in fieldf.cc
    void do_recompute(bool p_force_layout);
    
	void redrawcheck(OXTRectangle &drect);
	void resetparagraphs();

	OXTCdata *getcarddata(OXTCdata *&list, uint4 parid, Boolean create);
	void closetextof(uint4 p_card);
	void closeothertext(void);
	void resetcardid(uint4 p_from, uint4 p_to);
	OXTCdata* getcarddata(uint4 parid) {return getcarddata(fdata, parid, False);}
	
	void openparagraphs();
	void reopenedparagraphs();
	void closeparagraphs(OXTParagraph *pgptr);
	OXTParagraph *getparagraphs(void) {return paragraphs;}
	void gettabs(uint2 *&t, uint2 &n, Boolean &fixed);
    void gettabaligns(intenum_t *&t, uint16_t &n);

	bool showsvscrollbar() const;
	uint2 getfwidth() const;
	uint2 getfheight() const;
	OXTRectangle getfrect() const;
	// OXT-Beyond: the part of the field in which its text can be seen: getfrect,
	// and when no border is shown also the two pixels around it.
	OXTRectangle getshownrect() const;

	int32_t getlayoutwidth(void) const;
	int32_t getcontentx(void) const;
	int32_t getcontenty(void) const;
	int32_t gettextx(void) const;
	int32_t gettexty(void) const;
	int32_t getfirstindent(void) const {return indent;}
	int32_t getfixedheight(void) const { return fixedheight; }
    
    OXTTextDirection gettextdirection() const { return text_direction; }

	void removecursor();
	void drawcursor(OXTContext *context, const OXTRectangle &drect);
	void positioncursor(Boolean force, Boolean goal, OXTParagraphCursorRect &drect, int4 y, bool primary);
	void replacecursor(Boolean force, Boolean goal);
	void autotabcursorrects(OXTRectangle &x_primary, OXTRectangle &x_secondary);
	void dragtext();
	void computedrag();
	void drawrect(OXTDC *dc, const OXTRectangle &dirty);
	void draw3dhilite(OXTDC *dc, const OXTRectangle32 &trect);
	// (These three take a place in card coords that a key goes to, too, and that can be far
	// out of the field: where the caret is when the text was scrolled away from it)
	void setfocus(int4 x, int4 y);
	uint4 clearhilites();
	void reverse();
	enum LineExtend
	{
		kLineExtendForward,
		kLineExtendBackward,
		kLineExtendWithin,
	};
	void readylineextend(LineExtend p_how);
	void startselection(int4 x, int4 y, Boolean words);
	void extendselection(int4 x, int4 y);
	void endselection();
	// (virtual: what selects an object needs the class of the field only)
	virtual void unselect(Boolean clear, Boolean internal);
	Boolean deleteselection(Boolean force);
	void centerfound();
	void clearfound();
	void updateparagraph(Boolean flow, Boolean redrawall, Boolean dodraw = True);
	void joinparagraphs();
	// (virtual, as the ones for a composition are: an input method of the system types so)
	virtual void finsertnew(Field_translations function, OXTStringRef p_string, KeySym key);
	// OXT-Beyond: the undo record of typed text (finsertnew and freturn)
	void recordtyping(findex_t p_index, findex_t p_length);
	void fdel(Field_translations function, OXTStringRef p_string, KeySym key);
	void fhelp(Field_translations function, OXTStringRef p_string, KeySym key);
	void fundo(Field_translations function, OXTStringRef p_string, KeySym key);
	void fcut(Field_translations function, OXTStringRef p_string, KeySym key);
	void fcutline(Field_translations function, OXTStringRef p_string, KeySym key);
	void fcopy(Field_translations function, OXTStringRef p_string, KeySym key);
	void fpaste(Field_translations function, OXTStringRef p_string, KeySym key);
	void ftab(Field_translations function, OXTStringRef p_string, KeySym key);
	void ffocus(Field_translations function, OXTStringRef p_string, KeySym key);
	void freturn(Field_translations function, OXTStringRef p_string, KeySym key);
	void fcenter(Field_translations function, OXTStringRef p_string, KeySym key);
	void fmove(Field_translations function, OXTStringRef p_string, KeySym key);
	void fscroll(Field_translations function, OXTStringRef p_string, KeySym key);
	void setupmenu(OXTStringRef p_string, uint2 fheight, Boolean scrolling);
	void setupentry(OXTButton *bptr, OXTStringRef p_string);
	void typetext(OXTStringRef newtext);
	virtual void startcomposition();
	virtual void stopcomposition(Boolean del, Boolean force);
	virtual void setcompositioncursoroffset(findex_t coffset);
	virtual bool getcompositionrange(findex_t& si, findex_t& ei);
	void deletecomposition();
	Boolean getcompositionrect(OXTRectangle &r, findex_t offset);
	// Where the insertion point is, in the card's coordinates, or false if the field has none. In
	// what is being composed it is that many characters from the start, or where the input method
	// has it (-1)
	bool getcaretrect(OXTRectangle &r, findex_t offset = -1);
	void syncfonttokeyboard();
	void verifyindex(OXTParagraph *top, findex_t &si, bool p_is_end);
	
	OXTParagraph *verifyindices(OXTParagraph *top, findex_t& si, findex_t& ei);
	
	// Put text in where the caret is, for what is selected. Returns where in the field that
	// is, or -1 when the field was closed.
	// (It is a copy of the text that goes in: see hasroomforcopyof.)
	findex_t insertparagraph(OXTParagraph *newtext);
	// Whether there is memory to put a copy of these paragraphs in the field that is open. If not, the
	// script is told
	bool hasroomforcopyof(OXTParagraph *p_paragraphs);
	// Whether there is memory for a text in which each line becomes a paragraph, with the lines that it is
	// shown in if p_is_shown. (Nobody is told if not)
	bool hasroomfortext(OXTStringRef p_text, bool p_is_shown);
	// Whether the field is still open after a message, so that its text can be edited
	bool stillopen(void) const { return opened && focusedparagraph != NULL; }
	// Put the caret there with nothing selected, whether the field has the focus or not
	void setcaret(findex_t p_index);
	// Undo a change of the text
	void undotext(Ustruct *us);
	// OXTField selection functions in fields.cc
	Boolean find(OXTExecContext &ctxt, uint4 cardid,
	             Find_mode mode, OXTStringRef, Boolean first);
	Exec_stat sort(OXTExecContext &ctxt, uint4 parid, Chunk_term type,
	               Sort_type dir, Sort_type form, OXTExpression *by);
	// MW-2012-02-08: [[ Field Indices ]] The 'index' parameter, if non-nil, will contain
	//   the 1-based index of the returned paragraph (i.e. the one si resides in).
	OXTParagraph *indextoparagraph(OXTParagraph *top, findex_t &si, findex_t &ei, findex_t* index = nil);
	//void indextocharacter(int4 &findex_t);
	findex_t ytooffset(int4 y);
	int4 paragraphtoy(OXTParagraph *target);
	findex_t getpgsize(OXTParagraph *pgptr);

	// MW-2011-02-03: This method returns the 'correct' set of paragraphs for the field given
	//   the specified 'parid'.
	OXTParagraph *resolveparagraphs(uint4 parid);

	// Whether the text of this card is the one that is shown
	bool isshown(uint4 parid);

	// Both take the new paragraphs. If there is no memory to show them, they are freed, the text stays
	// as it is, and the result is false
    bool setparagraphs(OXTParagraph *newpgptr, uint4 parid, bool p_preserv_zero_length_styles = false);
    bool setparagraphs(OXTParagraph *newpgptr, uint4 parid, findex_t p_start, findex_t p_end, bool p_preserv_zero_length_styles = false);
    // SN-2014-01-17: [[ Unicodification ]] Suppressed old string version of settext and settextindex
    Exec_stat settext(uint4 parid, OXTStringRef p_text, Boolean p_formatted);
	
	// If 'preserve_first_style' is true, then the style of s will be the same as the style
	// immediately following si.
	// (Without the memory for s the text stays as it is, and the result is ES_ERROR.)
	Exec_stat settextindex(uint4 parid, findex_t si, findex_t ei, OXTStringRef s, Boolean undoing, OXTFieldStylingMode styling_mode = kOXTFieldStylingFromBefore);
	
	void getlinkdata(OXTRectangle &r, OXTBlock *&sb, OXTBlock *&eb);

	// The link that the mouse button went down on, which is in this field, gets its
	// mark or loses it
	void marklink(bool p_marked);

	// The button goes up in the field: the link is not down any more. If the mouse is
	// over it, it is clicked: it has been visited then, and r_clicked is its linkText,
	// or else the text that is at its place. False if not.
	bool clicklink(OXTStringRef& r_clicked);

	// There is no link that the button is down on
	static void forgetlink(void);

	// A block of a field goes, which may be one of the link
	static void forgetlinkblock(OXTBlock *p_block);
    
    
	Exec_stat seltext(findex_t si, findex_t ei, Boolean focus, Boolean update = False);
	uint2 hilitedline();
    void hilitedlines(OXTAutoArray<uint32_t>& r_lines);
	Exec_stat sethilitedlines(const uint32_t *p_lines, uint32_t p_line_count, Boolean forcescroll = True);
	void hiliteline(int2 x, int2 y);

	bool locchar(Boolean click, OXTStringRef& r_string);
	bool loccharchunk(Boolean click, OXTStringRef& r_string);
	bool locchunk(Boolean click, OXTStringRef& r_string);
	bool locline(Boolean click, OXTStringRef& r_string);
	bool loctext(Boolean click, OXTStringRef& r_string);
	Boolean locmark(Boolean wholeline, Boolean wholeword,
	                Boolean click, Boolean chunk, Boolean inc_cr, findex_t &si, findex_t &ei);
    Boolean locmarkpoint(OXTPoint p_location, Boolean wholeline, Boolean wholeword, Boolean chunk, Boolean inc_cr, findex_t &si, findex_t &ei);

	bool foundchunk(OXTStringRef& r_string);
	bool foundline(OXTStringRef& r_string);
	bool foundloc(OXTStringRef& r_string);
	bool foundtext(OXTStringRef& r_string);
	Boolean foundmark(Boolean wholeline, Boolean inc_cr, findex_t &si, findex_t &ei);

	bool selectedchunk(OXTStringRef& r_string);
	bool selectedline(OXTStringRef& r_string);
	bool selectedloc(OXTStringRef& r_string);
	bool selectedtext(OXTStringRef& r_string);
	Boolean selectedmark(Boolean wholeline, findex_t &si, findex_t &ei,
	                     Boolean force, bool p_char_indices = false);

	bool returnchunk(findex_t si, findex_t ei, OXTStringRef& r_string, bool p_char_indices = false);
	bool returnline(findex_t si, findex_t ei, OXTStringRef& r_string);
	bool returnloc(findex_t si, OXTStringRef& r_string);
	bool returntext(findex_t si, findex_t ei, OXTStringRef& r_string);

	void charstoparagraphs(findex_t si, findex_t ei, OXTParagraph*& sp, OXTParagraph*& ep, uint4& sl, uint4& el);
	void linestoparagraphs(findex_t si, findex_t ei, OXTParagraph*& sp, OXTParagraph*& ep);

	OXTParagraph *cloneselection();
	// (False if there is no memory for a copy, where the other gives NULL for that too)
	bool cloneselection(OXTParagraph *&r_paragraphs);
	bool pickleselection(OXTDataRef& r_string);

	void cuttext();
	// False if the system's clipboard did not take what is selected
	bool copytext();
	void cuttextindex(uint4 parid, findex_t si, findex_t ei);
	void copytextindex(uint4 parid, findex_t si, findex_t ei);
	void pastetext(OXTParagraph *newtext, Boolean dodel);
	void movetext(OXTParagraph *p_new_text, findex_t p_index);
	void deletetext(findex_t si, findex_t ei);
	OXTParagraph *clonetext(findex_t si, findex_t ei);

	Boolean isautoarm()
	{
		return (flags & F_F_AUTO_ARM) != 0;
	}

	// OXTField HTML functions in fieldh.cc
	Exec_stat sethtml(uint4 parid, OXTValueRef data);
	Exec_stat setrtf(uint4 parid, OXTStringRef data);
	// OXT-Beyond: the markdownText (from HyperXTalk, fieldmarkdown.cpp)
	Exec_stat setmarkdown(uint4 parid, OXTStringRef data);
	Exec_stat setstyledtext(uint32_t part_id, OXTArrayRef p_text);
	Exec_stat setpartialtext(uint4 parid, OXTStringRef p_text);
	Exec_stat setimportedparagraphs(OXTParagraph *p_paragraphs, uint4 parid, bool p_preserve_zero_length_styles);
	void setimportedparagraphsofchunk(OXTExecContext& ctxt, OXTParagraph *p_paragraphs, uint32_t p_part_id, int32_t p_start, int32_t p_finish);
#ifdef _MACOSX
	Exec_stat getparagraphmacunicodestyles(OXTParagraph *p_start, OXTParagraph *p_finish, OXTDataRef& r_data);
	OXTParagraph *macstyletexttoparagraphs(const OXTString &textdata, const OXTString &styledata, Boolean isunicode);
	OXTParagraph *macunicodestyletexttoparagraphs(OXTDataRef p_text, OXTDataRef p_styles);
	static bool macmatchfontname(const char *p_font_name, char p_derived_font_name[]);
#endif

    OXTParagraph *rtftoparagraphs(OXTStringRef p_data);
	bool styledtexttoparagraphs(OXTArrayRef p_array, OXTParagraph*& r_paragraphs);
	OXTParagraph *texttoparagraphs(OXTStringRef p_text);
	
    OXTParagraph *parsestyledtextappendparagraph(OXTArrayRef p_style, OXTStringRef metadata, bool p_split, OXTParagraph*& x_paragraphs);
	// These return false only if there is no memory for the text
	bool parsestyledtextappendblock(OXTParagraph *p_paragraph, OXTArrayRef p_style, OXTStringRef p_string, OXTStringRef p_metadata);
	bool parsestyledtextblockarray(OXTArrayRef p_block_value, OXTParagraph*& x_paragraphs);
	bool parsestyledtextblock(OXTArrayRef p_block_value, OXTParagraph*& x_paragraphs);
	bool parsestyledtextarray(OXTArrayRef p_styled_text, bool p_paragraph_break, OXTParagraph*& x_paragraphs);
	
	OXTCdata *&getcdata(void) {return fdata;}
	
	// MW-2012-01-27: [[ UnicodeChunks ]] Return the contents of the field in a native
	//   compatible way.
	//bool nativizetext(uint4 parid, OXTExecPoint& ep, bool p_ascii_only);
	
	// MW-2012-02-08: [[ TextChanged ]] This causes a 'textChanged' message to be sent.
	void textchanged(void);
	
	// MW-2012-02-20: [[ FieldExport ]] Iterates over paragraphs and runs in the field between the
	//   start and end indices, invoking the callback based on the provided flags.
	bool doexport(OXTFieldExportFlags flags, uint32_t p_part_id, int32_t start_index, int32_t end_index, OXTFieldExportCallback callback, void *context);
	bool doexport(OXTFieldExportFlags flags, OXTParagraph *p_paragraphs, int32_t start_index, int32_t end_index, OXTFieldExportCallback callback, void *context);
	// MW-2012-02-20: [[ FieldExport ]] Convert the content of the field to text, either as unicode
	//   or native encoding.
	bool exportastext(uint32_t p_part_id, int32_t start_index, int32_t finish_index, OXTStringRef& r_string);

	// MW-2012-02-20: [[ FieldExport ]] Convert the content of the field to text, including any list
	//   indices. The output is encoded in either unicode or native.
	bool exportasplaintext(OXTParagraph *p_paragraphs, int32_t p_start_index, int32_t p_finish_index, OXTStringRef& r_string);
	bool exportasplaintext(uint32_t p_part_id, int32_t p_start_index, int32_t p_finish_index, OXTStringRef& r_string);

	// MW-2012-02-20: [[ FieldExport ]] Convert the content of the field to text, including any list
	//   indices and line breaks.
	bool exportasformattedtext(uint32_t p_part_id, int32_t p_start_index, int32_t p_finish_index, OXTStringRef& r_string);

	// MW-2012-02-20: [[ FieldExport ]] Convert the content of the field to rtf.
	bool exportasrtftext(uint32_t p_part_id, int32_t p_start_index, int32_t p_finish_index, OXTStringRef& r_string);
	bool exportasrtftext(OXTParagraph *p_paragraphs, int32_t p_start_index, int32_t p_finish_index, OXTStringRef& r_string);

	// MW-2012-02-20: [[ FieldExport ]] Convert the content of the field to (livecode) html.
	bool exportashtmltext(uint32_t p_part_id, int32_t p_start_index, int32_t p_finish_index, bool p_effective, OXTDataRef& r_text);
	bool exportashtmltext(OXTParagraph *p_paragraphs, int32_t p_start_index, int32_t p_finish_index, bool p_effective, OXTDataRef& r_text);

	// MW-2012-02-20: [[ FieldExport ]] Convert the content of the field to styled text arrays.
	bool exportasstyledtext(uint32_t p_part_id, int32_t p_start_index, int32_t p_finish_index, bool p_formatted, bool p_effective, OXTArrayRef &r_array);
    bool exportasstyledtext(OXTParagraph* p_paragraphs, int32_t p_start_index, int32_t p_finish_index, bool p_formatted, bool p_effective, OXTArrayRef &r_array);\

	// MW-2012-03-07: [[ FieldImport ]] Conver the htmlText string to a list of paragraphs.
    // A page that has been decoded is no longer in the encoding that it names
    // (<meta charset="utf-8">).
    OXTParagraph *importhtmltext(OXTValueRef p_data, bool p_is_decoded = false);

	// OXT-Beyond: Markdown import / export (from HyperXTalk, fieldmarkdown.cpp).
	//   No property of the property tables: a field's markdownText is reached
	//   as a custom property is (OXTChunk::getsetmarkdowntext in chunk.cpp).
	OXTParagraph *importmarkdowntext(OXTStringRef p_text);
	bool exportasmarkdowntext(uint32_t p_part_id, int32_t p_start_index, int32_t p_finish_index, OXTStringRef& r_text);
	bool exportasmarkdowntext(OXTParagraph *p_paragraphs, int32_t p_start_index, int32_t p_finish_index, OXTStringRef& r_text);

	// MW-2012-03-05: [[ FieldImport ]] Add a paragraph with the given styling to the end of the supplied
	//   paragraphs list.
	bool importparagraph(OXTParagraph*& x_paragraphs, const OXTFieldParagraphStyle *style);
	// MW-2012-03-05: [[ FieldImport ]] Add a block with the given text and styling to the end of the given
	//   paragraph.
	bool importblock(OXTParagraph *p_paragraph, const OXTFieldCharacterStyle& style, const void *bytes, uint32_t byte_count, bool is_unicode);

	// MW-2012-03-14: [[ RtfParaStyles ]] Modified to take a paragraph style and block style. If block is nil
	//   then it marks a new paragraph (in which case paragraph can be nil to indicate no style).
	static bool converttoparagraphs(void *p_context, const OXTTextParagraph *p_paragraph, const OXTTextBlock *p_block);

	// MW-2012-02-11: [[ TabWidths ]] The 'which' parameter allows the parsing/formatting
	//   routine to do both stops and widths.
	static bool parsetabstops(Properties which, OXTStringRef data, uint16_t*& r_tabs, uint16_t& r_tab_count);
	static bool formattabstops(Properties which, uint16_t *tabs, uint16_t tab_count, OXTStringRef& r_result);

	// IM-2016-09-22: [[ Bug 14645 ]] Convert tab alignments array to / from string
	static bool parsetabalignments(OXTStringRef p_data, intenum_t *&r_alignments, uindex_t &r_alignment_count);
	static bool formattabalignments(const intenum_t *p_alignments, uindex_t p_alignment_count, OXTStringRef &r_result);
	
	// MW-2012-02-22: [[ FieldChars ]] Count the number of characters (not bytes) between
	//   start and end in the given field.
	findex_t countchars(uint32_t parid, findex_t si, findex_t ei);
	// MW-2012-02-22: [[ FieldChars ]] Resolve the indices of the char range [start,start + count)
	//   within the given range.
	void resolvechars(uint32_t parid, findex_t& si, findex_t& ei, findex_t start, findex_t count);
	// MW-2012-02-22: [[ FieldChars ]] Convert the field indices to char indices.
	void unresolvechars(uint32_t parid, findex_t& si, findex_t& ei);
	
	// MW-2012-09-04: [[ Bug 9759 ]] This method adjusts the pixmap offsets so that patterns
	//   scroll with the text.
	// MW-2012-11-22: [[ Bug 9759 ]] 'dy' added to allow adjustment for hilite patterns in list
	//   behavior fields.
	void adjustpixmapoffset(OXTDC *dc, uint2 index, int4 dy = 0);

	// OXT-Beyond: draw in the colour or the pattern that the field is filled with
	void setfillforeground(OXTDC *dc);

	bool imagechanged(OXTImage *p_image, bool p_deleting);
    
    OXTRectangle firstRectForCharacterRange(int32_t& si, int32_t& ei);
    
    OXTInterfaceKeyboardType getkeyboardtype() { return keyboard_type; }
    OXTInterfaceReturnKeyType getreturnkeytype() { return return_key_type; }

    ////////// BIDIRECTIONAL SUPPORT
    
    OXTTextDirection getbasetextdirection() { return text_direction; }
    bool IsCursorMovementVisual();

    ////////// PROPERTY SUPPORT METHODS

    void Relayout(bool reset, int4 xoffset, int4 yoffset);
	void Redraw(bool reset = false, int4 xoffset = 0, int4 yoffset = 0);
	// OXT-Beyond: lays the lines out again for a setting that did not do so
	// before. Scripts hear of it only when it scrolls the field.
	void Rewrap(void);
    void UpdateScrollbars(void);
    
    void DoSetInputControl(OXTExecContext& ctxt, Properties which, bool setting);
    void DoSetTabStops(OXTExecContext& ctxt, bool is_relative, uindex_t p_count, uinteger_t *p_tabs);
    
	////////// PROPERTY ACCESSORS

	void GetAutoTab(OXTExecContext& ctxt, bool& r_flag);
	void SetAutoTab(OXTExecContext& ctxt, bool flag);
	void GetDontSearch(OXTExecContext& ctxt, bool& r_flag);
	void SetDontSearch(OXTExecContext& ctxt, bool flag);
	void GetDontWrap(OXTExecContext& ctxt, bool& r_flag);
	void SetDontWrap(OXTExecContext& ctxt, bool flag);
	void GetFixedHeight(OXTExecContext& ctxt, bool& r_flag);
	void SetFixedHeight(OXTExecContext& ctxt, bool flag);
	void GetLockText(OXTExecContext& ctxt, bool& r_flag);
	void SetLockText(OXTExecContext& ctxt, bool flag);
    virtual void SetTraversalOn(OXTExecContext& ctxt, bool setting);
	void GetSharedText(OXTExecContext& ctxt, bool& r_flag);
	void SetSharedText(OXTExecContext& ctxt, bool flag);
	void GetShowLines(OXTExecContext& ctxt, bool& r_flag);
	void SetShowLines(OXTExecContext& ctxt, bool flag);
	void GetHGrid(OXTExecContext& ctxt, bool& r_flag);
	void SetHGrid(OXTExecContext& ctxt, bool flag);
	void GetVGrid(OXTExecContext& ctxt, bool& r_flag);
	void SetVGrid(OXTExecContext& ctxt, bool flag);
	void GetStyle(OXTExecContext& ctxt, intenum_t& r_style);
	void SetStyle(OXTExecContext& ctxt, intenum_t p_style);
	void GetAutoHilite(OXTExecContext& ctxt, bool& r_setting);
	void SetAutoHilite(OXTExecContext& ctxt, bool setting);
	void GetAutoArm(OXTExecContext& ctxt, bool& r_setting);
	void SetAutoArm(OXTExecContext& ctxt, bool setting);
	void GetFirstIndent(OXTExecContext& ctxt, integer_t& r_indent);
	void SetFirstIndent(OXTExecContext& ctxt, integer_t indent);
	void GetWideMargins(OXTExecContext& ctxt, bool& r_setting);
	void SetWideMargins(OXTExecContext& ctxt, bool setting);
	void GetHScroll(OXTExecContext& ctxt, integer_t& r_scroll);
	void SetHScroll(OXTExecContext& ctxt, integer_t scroll);
	void GetVScroll(OXTExecContext& ctxt, integer_t& r_scroll);
	void SetVScroll(OXTExecContext& ctxt, integer_t scroll);
	void GetHScrollbar(OXTExecContext& ctxt, bool& r_setting);
	void SetHScrollbar(OXTExecContext& ctxt, bool setting);
	void GetVScrollbar(OXTExecContext& ctxt, bool& r_setting);
	void SetVScrollbar(OXTExecContext& ctxt, bool setting);
	void GetScrollbarWidth(OXTExecContext& ctxt, uinteger_t& r_width);
	void SetScrollbarWidth(OXTExecContext& ctxt, uinteger_t p_width);
	void GetFormattedWidth(OXTExecContext& ctxt, integer_t& r_width);
	void GetFormattedHeight(OXTExecContext& ctxt, integer_t& r_height);
	void GetListBehavior(OXTExecContext& ctxt, bool& r_setting);
	void SetListBehavior(OXTExecContext& ctxt, bool setting);
	void GetMultipleHilites(OXTExecContext& ctxt, bool& r_setting);
	void SetMultipleHilites(OXTExecContext& ctxt, bool setting);
	void GetNoncontiguousHilites(OXTExecContext& ctxt, bool& r_setting);
	void SetNoncontiguousHilites(OXTExecContext& ctxt, bool setting);
	void GetText(OXTExecContext& ctxt, uint32_t part, OXTStringRef& r_text);
	void SetText(OXTExecContext& ctxt, uint32_t part, OXTStringRef p_text);
	void GetUnicodeText(OXTExecContext& ctxt, uint32_t part, OXTDataRef& r_text);
	void SetUnicodeText(OXTExecContext& ctxt, uint32_t part, OXTDataRef p_text);
	void GetHtmlText(OXTExecContext& ctxt, uint32_t part, OXTValueRef& r_text);
	void SetHtmlText(OXTExecContext& ctxt, uint32_t part, OXTValueRef p_text);
	void GetEffectiveHtmlText(OXTExecContext& ctxt, uint32_t part, OXTValueRef& r_text);
	void GetRtfText(OXTExecContext& ctxt, uint32_t part, OXTStringRef& r_text);
	void SetRtfText(OXTExecContext& ctxt, uint32_t part, OXTStringRef p_text);
	void GetMarkdownText(OXTExecContext& ctxt, uint32_t part, OXTStringRef& r_text);
	void SetMarkdownText(OXTExecContext& ctxt, uint32_t part, OXTStringRef p_text);
	void GetStyledText(OXTExecContext& ctxt, uint32_t part, OXTArrayRef& r_array);
	void SetStyledText(OXTExecContext& ctxt, uint32_t part, OXTArrayRef p_array);
	void GetEffectiveStyledText(OXTExecContext& ctxt, uint32_t part, OXTArrayRef& r_array);
	void GetFormattedStyledText(OXTExecContext& ctxt, uint32_t part, OXTArrayRef& r_array);
	void GetEffectiveFormattedStyledText(OXTExecContext& ctxt, uint32_t part, OXTArrayRef& r_array);
	void GetPlainText(OXTExecContext& ctxt, uint32_t part, OXTStringRef& r_string);
	void GetUnicodePlainText(OXTExecContext& ctxt, uint32_t part, OXTDataRef& r_string);
	void GetFormattedText(OXTExecContext& ctxt, uint32_t part, OXTStringRef& r_string);
	void SetFormattedText(OXTExecContext& ctxt, uint32_t part, OXTStringRef p_string);
	void GetUnicodeFormattedText(OXTExecContext& ctxt, uint32_t part, OXTDataRef& r_string);
	void SetUnicodeFormattedText(OXTExecContext& ctxt, uint32_t part, OXTDataRef p_string);
	void GetLabel(OXTExecContext& ctxt, OXTStringRef& r_string);
	void SetLabel(OXTExecContext& ctxt, OXTStringRef p_string);
	void GetToggleHilite(OXTExecContext& ctxt, bool& r_setting);
	void SetToggleHilite(OXTExecContext& ctxt, bool setting);
	void GetThreeDHilite(OXTExecContext& ctxt, bool& r_setting);
	void SetThreeDHilite(OXTExecContext& ctxt, bool setting);
	void GetEncoding(OXTExecContext& ctxt, uint32_t part, intenum_t& r_encoding);
    void SetCursorMovement(OXTExecContext&, intenum_t);
    void GetCursorMovement(OXTExecContext&, intenum_t&);
    void SetTextDirection(OXTExecContext&, intenum_t);
    void GetTextDirection(OXTExecContext&, intenum_t&);
    
    void SetTextAlign(OXTExecContext&, intenum_t*);
    void GetTextAlign(OXTExecContext&, intenum_t*&);
    void GetEffectiveTextAlign(OXTExecContext& ctxt, intenum_t& r_align);
    
    void GetHilitedLines(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_lines);
    void SetHilitedLines(OXTExecContext& ctxt, uindex_t p_count, uinteger_t* p_lines);
    void GetFlaggedRanges(OXTExecContext& ctxt, uint32_t p_part, OXTInterfaceFieldRanges& r_ranges);
    void SetFlaggedRanges(OXTExecContext& ctxt, uint32_t p_part, const OXTInterfaceFieldRanges& p_ranges); 
    void SetTabStops(OXTExecContext& ctxt, uindex_t p_count, uinteger_t *p_tabs);
    void GetTabStops(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_tabs);
    void SetTabWidths(OXTExecContext& ctxt, uindex_t p_count, uinteger_t *p_tabs);
    void GetTabWidths(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_tabs);
    void SetTabAlignments(OXTExecContext& ctxt, const OXTInterfaceFieldTabAlignments &t_alignments);
    void GetTabAlignments(OXTExecContext& ctxt, OXTInterfaceFieldTabAlignments &r_alignments);
    void GetPageHeights(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_heights);
    void GetPageRanges(OXTExecContext& ctxt, OXTInterfaceFieldRanges& r_ranges);
    
    void GetKeyboardType(OXTExecContext& ctxt, intenum_t& r_type);
    void SetKeyboardType(OXTExecContext& ctxt, intenum_t p_type);
    void GetReturnKeyType(OXTExecContext& ctxt, intenum_t& r_type);
    void SetReturnKeyType(OXTExecContext& ctxt, intenum_t p_type);
    
    virtual void SetShadow(OXTExecContext& ctxt, const OXTInterfaceShadow& p_shadow);
    virtual void SetShadowOffset(OXTExecContext& ctxt, integer_t p_offset);
    virtual void SetShowBorder(OXTExecContext& ctxt, bool setting);
    virtual void SetTextHeight(OXTExecContext& ctxt, uinteger_t* height);
    virtual void SetTextFont(OXTExecContext& ctxt, OXTStringRef font);
    virtual void SetTextSize(OXTExecContext& ctxt, uinteger_t* size);
    virtual void SetTextStyle(OXTExecContext& ctxt, const OXTInterfaceTextStyle& p_style);
    virtual void SetBorderWidth(OXTExecContext& ctxt, uinteger_t width);
    virtual void Set3D(OXTExecContext& ctxt, bool setting);
    virtual void SetOpaque(OXTExecContext& ctxt, bool setting);
    virtual void SetEnabled(OXTExecContext& ctxt, uint32_t part, bool setting);
	virtual void SetDisabled(OXTExecContext& ctxt, uint32_t part, bool setting);
    
	virtual void SetLeftMargin(OXTExecContext& ctxt, integer_t p_margin);
	virtual void SetRightMargin(OXTExecContext& ctxt, integer_t p_margin);
	virtual void SetTopMargin(OXTExecContext& ctxt, integer_t p_margin);
	virtual void SetBottomMargin(OXTExecContext& ctxt, integer_t p_margin);
    virtual void SetMargins(OXTExecContext& ctxt, const OXTInterfaceMargins& p_margins);
	virtual void SetWidth(OXTExecContext& ctxt, uinteger_t value);
	virtual void SetHeight(OXTExecContext& ctxt, uinteger_t value);
    virtual void SetEffectiveWidth(OXTExecContext& ctxt, uinteger_t value);
	virtual void SetEffectiveHeight(OXTExecContext& ctxt, uinteger_t value);
    virtual void SetRectangle(OXTExecContext& ctxt, OXTRectangle p_rect);
    virtual void SetEffectiveRectangle(OXTExecContext& ctxt, OXTRectangle p_rect);

    //////////
	
    void GetTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef& r_value);
    void SetTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef value);
    void GetUnicodeTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTDataRef& r_value);
    void SetUnicodeTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTDataRef r_value);
    void GetPlainTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef& r_value);
    void GetUnicodePlainTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTDataRef& r_value);
    void GetFormattedTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef& r_value);
    void GetUnicodeFormattedTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTDataRef& r_value);
    void GetRtfTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef& r_value);
    void SetRtfTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef value);
    void GetMarkdownTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef& r_value);
    void SetMarkdownTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTStringRef p_value);
    void GetHtmlTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTValueRef& r_value);
    void GetEffectiveHtmlTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTValueRef& r_value);
    void SetHtmlTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTValueRef value);
    void GetStyledTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTArrayRef& r_value);
    void GetEffectiveStyledTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTArrayRef& r_value);
    void SetStyledTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTArrayRef value);
    void GetFormattedStyledTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTArrayRef& r_value);
    void GetEffectiveFormattedStyledTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t p_start, int32_t p_finish, OXTArrayRef& r_value);
	
    void GetCharIndexOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t& r_value);
    void GetLineIndexOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t& r_value);
    void GetFormattedTopOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t& r_value);
    // OXT-Beyond: "the formattedBaseline", read through OXTChunk (no keyword)
    void GetFormattedBaselineOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t& r_value);
    void GetFormattedLeftOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t& r_value);
    void GetFormattedWidthOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t& r_value);
    void GetFormattedHeightOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t& r_value);
    void GetFormattedRectOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTRectangle32& r_value);
	
    void GetLinkTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef& r_value);
	void SetLinkTextOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef value);
    void GetMetadataOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef& r_value);
	void SetMetadataOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef value);
    void GetMetadataOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef& r_value);
	void SetMetadataOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef value);
    void GetImageSourceOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef& r_value);
	void SetImageSourceOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef value);
    void GetVisitedOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_value);
	void SetVisitedOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool p_value);
	void GetEncodingOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, intenum_t& r_encoding);
    void GetFlaggedOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool& r_value);
    void SetFlaggedOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool value);
    void GetFlaggedRangesOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTInterfaceFieldRanges& r_value);
    void SetFlaggedRangesOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, const OXTInterfaceFieldRanges& value);
	void GetListStyleOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, intenum_t& r_value);
    void SetListStyleOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, intenum_t value);
	void GetListDepthOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t*& r_value);
	void SetListDepthOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t *value);
	void GetListIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t*& r_value);
	void SetListIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t *value);
	void GetListIndexOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t*& r_value);
	void GetEffectiveListIndexOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t& r_value);
	void SetListIndexOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t *value);
	
	void GetFirstIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t*& r_value);
	void GetEffectiveFirstIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t& r_value);
    void SetFirstIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t *p_indent);
	void GetLeftIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t*& r_value);
	void GetEffectiveLeftIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t& r_value);
    void SetLeftIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t *p_indent);
	void GetRightIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t*& r_value);
	void GetEffectiveRightIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t& r_value);
    void SetRightIndentOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t *p_indent);
    void GetTextAlignOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, intenum_t*& r_value);
    void GetEffectiveTextAlignOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, intenum_t& r_value);
    void SetTextAlignOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, intenum_t* value);
	void GetSpaceAboveOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t*& r_value);
	void GetEffectiveSpaceAboveOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t& r_value);
    void SetSpaceAboveOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t *p_space);
	void GetSpaceBelowOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t*& r_value);
	void GetEffectiveSpaceBelowOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t& r_value);
    void SetSpaceBelowOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t *p_space);
    
	void GetTabStopsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uindex_t& r_count, uinteger_t*& r_values);
	void SetTabStopsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uindex_t count, uinteger_t *values);
	void GetEffectiveTabStopsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uindex_t& r_count, uinteger_t*& r_values);
	void GetTabWidthsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uindex_t& r_count, uinteger_t*& r_values);
	void SetTabWidthsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uindex_t count, uinteger_t *values);
	void GetEffectiveTabWidthsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uindex_t& r_count, uinteger_t*& r_values);
    void GetTabAlignmentsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceFieldTabAlignments& r_values);
    void SetTabAlignmentsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, const OXTInterfaceFieldTabAlignments& r_values);
    void GetEffectiveTabAlignmentsOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceFieldTabAlignments& r_values);
	
	void GetBorderWidthOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t*& r_value);
    void SetBorderWidthOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t *p_width);
	void GetEffectiveBorderWidthOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t& r_value);
	
	void GetBackColorOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color);
    void SetBackColorOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, const OXTInterfaceNamedColor& p_color);
	void GetEffectiveBackColorOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color);
	void GetBorderColorOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color);
	void SetBorderColorOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, const OXTInterfaceNamedColor& color);
	void GetEffectiveBorderColorOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color);
	
	void GetHGridOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool*& r_value);
    void SetHGridOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool *p_has_hgrid);
    void GetEffectiveHGridOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool& r_value);
	void GetVGridOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool*& r_value);
    void SetVGridOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool *p_has_vgrid);
	void GetEffectiveVGridOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool& value);
	void GetDontWrapOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool*& r_value);
    void SetDontWrapOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool *p_has_dont_wrap);
	void GetEffectiveDontWrapOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool& value);
	
	void GetPaddingOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t*& r_value);
    void SetPaddingOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t *p_padding);
	void GetEffectivePaddingOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t& r_value);

	void GetInvisibleOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool& r_value);
    void SetInvisibleOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool p_invisible);
    
    void GetVisibleOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool& r_value);
    void SetVisibleOfLineChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool p_invisible);
	
	void GetForeColorOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color);
	void SetForeColorOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, const OXTInterfaceNamedColor& color);
	void GetEffectiveForeColorOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color);
	void GetBackColorOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color);
	void SetBackColorOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, const OXTInterfaceNamedColor& color);
	void GetEffectiveBackColorOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceNamedColor& r_color);
	
	void GetTextFontOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTStringRef& r_value);
    void SetTextFontOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, OXTStringRef p_value);
    void GetEffectiveTextFontOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTStringRef& r_value);
	void GetTextStyleOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceTextStyle& r_value);
    void SetTextStyleOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, const OXTInterfaceTextStyle& p_value);
    void GetEffectiveTextStyleOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, OXTInterfaceTextStyle& r_value);
	void GetTextSizeOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t*& r_value);
    void SetTextSizeOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, uinteger_t* p_value);
    void GetEffectiveTextSizeOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, uinteger_t& r_value);
	void GetTextShiftOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t*& r_value);
    void SetTextShiftOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, integer_t* p_value);
    void GetEffectiveTextShiftOfCharChunk(OXTExecContext& ctxt, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, integer_t& r_value);
    
    void GetTextStyleElementOfCharChunk(OXTExecContext& ctxt, OXTNameRef p_index, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool*& r_value);
    void GetEffectiveTextStyleElementOfCharChunk(OXTExecContext& ctxt, OXTNameRef p_index, uint32_t p_part_id, int32_t si, int32_t ei, bool& r_mixed, bool& r_value);
    void SetTextStyleElementOfCharChunk(OXTExecContext& ctxt, OXTNameRef p_index, uint32_t p_part_id, int32_t si, int32_t ei, bool *p_value);

    // Invalidates the given rect of this field *unless* this field is the entry
    // box in a combo-box. Because the text is vertically-centred in those
    // fields, the y offsets calculated during dirty calculations are wrong and
    // the rect cannot be trusted so a full-field invalidation is needed.
    //
    // This override is non-virtual as the method is never called in a dynamic
    // context.
    void layer_redrawrect(const OXTRectangle& m_dirty_rect);

	// OXT-Beyond: draws anew what the lines from this y on (in card coords),
	// this high together, show
	void layer_redrawlines(int32_t p_top, int32_t p_height);

	// OXT-Beyond: a paragraph was laid out, with lines as high as this above
	// and below their baseline, and a label as much higher than its line
	void growtextheights(uint2 p_ascent, uint2 p_descent, uint2 p_label_overhang);

	// OXT-Beyond: how far outside of the place of a line what it shows can
	// be: the edge of a box style, a label in the larger font of its field,
	// and all that is higher than a fixed textHeight
	void gettextoverhang(int32_t& r_above, int32_t& r_below);

	// OXT-Beyond: whether the text ends above the bottom of the field
	bool textleavesroom(void) const;

	// OXT-Beyond: how wide the text is, which is as wide as its widest paragraph
	int32_t gettextwidth(void);

	// OXT-Beyond: finds out again how far down the cursor's paragraph and the first selected one are,
	// after a paragraph above them has changed its height
	void findfocusedy(void);

	// OXT-Beyond: takes the size of a paragraph out of that of the text, before the paragraph is deleted
	// or its lines are (when it has lines again, updateparagraph counts them)
	void uncountparagraph(OXTParagraph *p_paragraph);
    
protected:
    
    // FG-2014-11-11: [[ Better theming ]] Fetch the control type/state for theming purposes
    virtual OXTPlatformControlType getcontroltype();
    virtual OXTPlatformControlPart getcontrolsubpart();
    virtual OXTPlatformControlState getcontrolstate();
};

// Delete all the paragraphs of a list that is in no field, and set it to NULL
void OXTFieldFreeParagraphs(OXTParagraph *&x_paragraphs);

#endif
