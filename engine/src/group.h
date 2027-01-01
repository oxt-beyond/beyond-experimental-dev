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
// OXTGroup class declarations
//
#ifndef	GROUP_H
#define	GROUP_H

#include "oxtcontrol.h"

class OXTScrollbar;

typedef OXTObjectProxy<OXTGroup>::Handle OXTGroupHandle;

class OXTGroup : public OXTControl, public OXTMixinObjectHandle<OXTGroup>
{
public:
    
    enum { kObjectType = CT_GROUP };
    using OXTMixinObjectHandle<OXTGroup>::GetHandle;

private:
    
	friend class OXTHcbkgd;
	friend class OXTHcstak;
	OXTControl *controls;
	OXTControl *kfocused;
	OXTControl *oldkfocused;
	OXTControl *newkfocused;
	OXTControlHandle mfocused;
	OXTScrollbar *vscrollbar;
	OXTScrollbar *hscrollbar;
	int4 scrollx;
	int4 scrolly;
	uint2 scrollbarwidth;
	OXTStringRef label;
	OXTRectangle minrect;
	uint2 number;
	Boolean mgrabbed;
	
	// MERG-2013-06-02: [[ GrpLckUpdates ]] True if updates to bounding rect and
	//   parents locked.
    bool m_updates_locked : 1;

    // MW-2014-06-20: [[ ClipsToRect ]] If true, group acts like lockLocation set, but can be resized.
    bool m_clips_to_rect : 1;
    
	// Whether a control is still in the group (after a message)
	bool holds(const OXTControlHandle& p_control) const;

	// The keyboard leaves the control of the group that has it. False when a handler
	// of what that sends has given it to another one of the group
	bool losefocus(void);

	// Gives it to a control of the group that takes it, or notes which one is to have it
	// when the group gets the keyboard. False when a handler has deleted the control
	Boolean givefocus(const OXTControlHandle& p_control, bool p_forward);

	// Moves the keyboard to the first control that takes it, from p_start on to the end
	// of the group (or to its beginning). A handler of what this sends may delete any
	// of them, or the group. False when it is for what comes after the group to take it
	Boolean movefocus(OXTControl *p_start, bool p_forward, Boolean p_from_end);

	static uint2 labeloffset;
	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
public:
	OXTGroup();
	OXTGroup(const OXTGroup &gref, bool p_copy_ids);
	// virtual functions from OXTObject
	virtual ~OXTGroup();
	virtual Chunk_term gettype() const;
	virtual const char *gettypestring();

	virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }

	virtual bool visit_self(OXTObjectVisitor *p_visitor);
	virtual bool visit_children(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor* p_visitor);

	virtual void open();
	virtual void close();
	virtual void kfocus();
	virtual Boolean kfocusnext(Boolean top);
	virtual Boolean kfocusprev(Boolean bottom);
	virtual void kunfocus();
	virtual Boolean kdown(OXTStringRef p_string, KeySym key);
	virtual Boolean kup(OXTStringRef p_string, KeySym key);
	virtual void mdrag(void);
	virtual Boolean mfocus(int2 x, int2 y);
	virtual void munfocus();
	virtual Boolean mdown(uint2 which);
	virtual Boolean mup(uint2 which, bool p_release);
	virtual Boolean doubledown(uint2 which);
	virtual Boolean doubleup(uint2 which);
	virtual uint2 gettransient(void) const;
	virtual void applyrect(const OXTRectangle &nrect);

    virtual void removereferences(void);
	virtual Boolean del(bool p_check_flag);
	virtual void recompute();

	// MW-2012-02-14: [[ Fonts ]] Recompute the font inheritence hierarchy.
	virtual bool recomputefonts(OXTFontRef parent_font, bool force);

	// virtual functions from OXTControl
	IO_stat load(IO_handle stream, uint32_t version);
	void leaveoutmissingscrollbars(void);
	IO_stat extendedload(OXTObjectInputStream& p_stream, uint32_t version, uint4 p_length);
	IO_stat save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version);
	IO_stat extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version);
	virtual bool savesasunicode(uint32_t p_version);

	virtual Boolean kfocusset(OXTControl *target);
	virtual OXTControl *clone(Boolean attach, Object_pos p, bool invisible);
	virtual size_t getsizeofcopy(size_t& x_largest);
	virtual size_t getsizeofcarddata(uint4 p_card_id, size_t& x_largest);

	// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
	virtual void draw(OXTDC *dc, const OXTRectangle &dirty, bool p_isolated, bool p_sprite);

	virtual OXTControl *findnum(Chunk_term type, uint2 &num);
	virtual OXTControl *findname(Chunk_term type, OXTNameRef);
	virtual OXTControl *findid(Chunk_term type, uint4 inid, Boolean alt);
	virtual Boolean count(Chunk_term otype, OXTObject *stop, uint2 &num);
	virtual Boolean maskrect(const OXTRectangle &srect);
	virtual void endediting(void);
	virtual void leavecards(void);
	virtual void installaccels(OXTStack *stack);
	virtual void removeaccels(OXTStack *stack);
	virtual OXTCdata *getdata(uint4 cardid, Boolean clone);
	virtual void replacedata(OXTCdata *&data, uint4 newid);
	virtual void compactdata();
	virtual void resetfontindex(OXTStack *oldstack);
	virtual Exec_stat hscroll(int4 offset, Boolean doredraw);
	virtual Exec_stat vscroll(int4 offset, Boolean doredraw);
	virtual void readscrollbars();
	virtual void setsbrects();
	virtual void resetscrollbars(Boolean move);
	
	virtual OXTObject *hittest(int32_t x, int32_t y);

	virtual void relayercontrol(OXTControl *source, OXTControl *target);
	virtual void relayercontrol_remove(OXTControl *control);
	virtual void relayercontrol_insert(OXTControl *control, OXTControl *target);

	virtual void toolchanged(Tool p_new_tool);
	
	virtual void OnAttach();
	virtual void OnDetach();

	virtual void OnViewTransformChanged();
	
	virtual void geometrychanged(const OXTRectangle &p_rect);

	virtual void viewportgeometrychanged(const OXTRectangle &p_rect);

	virtual OXTRectangle getviewportgeometry();
	
	bool getNativeContainerLayer(OXTNativeLayer *&r_layer);
	
    virtual void scheduledelete(bool p_is_child);
    
    virtual bool isdeletable(bool p_check_flag);
    
    /* The drawselection method of the group recurses to draw all child control
     * selection decorations. */
    virtual void drawselection(OXTDC *dc, const OXTRectangle& p_dirty);
	virtual void dirtyhandles(void);
    
	virtual void layer_resetattrs(void);
	virtual bool layer_computeopaque(void);
	virtual bool layer_computeunadorned(void);
    
	OXTControl *findchildwithid(Chunk_term type, uint4 p_id);

	// OXTGroup functions
	OXTControl *doclone(Boolean attach, Object_pos p, bool p_copy_ids, bool invisible);

	// attach() for a group that was just made: the card that is open is told of it, too.
	// (A handler of these messages may delete it, what it was made from, or the card)
	void attachnew(Object_pos p, bool invisible);
	void drawthemegroup(OXTDC *dc, const OXTRectangle &dirty, Boolean drawframe);
	void drawbord(OXTDC *dc, const OXTRectangle &dirty);
	OXTControl *getchild(Chunk_term etype, OXTStringRef p_expression,Chunk_term otype, Chunk_term ptype);
    OXTControl *getchildbyordinal(Chunk_term p_ordinal, Chunk_term o);
    OXTControl *getchildbyid(uinteger_t p_id, Chunk_term o);
    OXTControl *getchildbyname(OXTNameRef p_name, Chunk_term o);
    
	void makegroup(OXTControl *newcontrols, OXTObject *newparent);
	// (Finds the layer of the group on its card first)
	OXTControl *getcontrols();
	// OXT-Beyond: Keeps the layer that the group has on its card, for 'makegroup'
	void savenumber(void);
	// (Does not)
	OXTControl *getfirstcontrol(void) const { return controls; }
	// (Neither does this: it only takes the control off the list, and the group forgets that it
	// had the keyboard or the mouse)
	OXTControl *takefirstcontrol(void);
	// OXT-Beyond: the groups that were ungrouped are kept, for a card that was not open
	// then can still name one, and the next group to be made is one of them.
	// (X_clear_globals and X_close call these two)
	static void initializeungrouped(void);
	static void deleteungrouped(void);
	// The group to put controls into next (makegroup): one of those, or else a new one
	// like the templateGroup
	static OXTGroup *takeungroupedornew(void);
	// Makes it one of them. (Its stack has it no more)
	void keepasungrouped(void);
	virtual bool isungrouped(void);
	// Takes it from there; false if it is not one of those
	bool takefromungrouped(void);
	// Makes it one of the stack's again, for it gets something to hold on another
	// card that it was on
	void rejoinstack(void);
	void setcontrols(OXTControl *newcontrols);
	void appendcontrol(OXTControl *cptr);
	void removecontrol(OXTControl *cptr, Boolean cf);
	virtual void takecontrol(OXTControl *p_control);
	virtual bool dropcontrol(OXTControl *p_control);
	OXTControl *getkfocused();
	// The control that has the keyboard in a group, or is to get it with the group. Any
	// other control is the one itself
	static OXTControl *getfocustarget(OXTControl *p_control);
	OXTControl *getmfocused();
	void clearfocus(OXTControl *cptr);
	void radio(uint4 parid, OXTControl *focused);
	OXTButton *gethilitedbutton(uint4 parid);
	OXTRectangle getgrect();
	void computecrect();
	bool computeminrect(Boolean scrolling);
	void boundcontrols();
	
	// MW-2009-01-28: [[ Inherited parentScripts ]]
	// This method returns false if there was not enough memory to complete the
	// resolution.
	bool resolveparentscript(void);

	// MW-2011-08-08: [[ Groups ]] Returns 'true' if the group is a background.
	bool isbackground(void) const { return getflag(F_GROUP_ONLY) == False; }
	// MW-2011-08-09: [[ Groups ]] Returns 'true' if the group is on/can be on multiple cards.
	bool isshared(void) const { return getflag(F_GROUP_SHARED); }
	// OXT-Beyond: Returns 'true' if p_scrollbar is one of the group's own
	//   scrollbars (its hScrollbar or vScrollbar), not a control in it.
	bool ownsscrollbar(const OXTScrollbar *p_scrollbar) const { return p_scrollbar != nil && (p_scrollbar == vscrollbar || p_scrollbar == hscrollbar); }

	// MW-2011-08-09: Ensure that all children of the group have non-zero id.
	virtual void ensureids(void);
	virtual uint4 highestid();
	
	// MW-2011-09-07: Return the group's minrect (contained control bounds).
	const OXTRectangle& getminrect(void) { return minrect; }

	// MW-2012-03-01: [[ Bug 10045 ]] Clear the mfocus setting of the group without
	//   dispatching any messages.
	void clearmfocus(void);
	// The pointer has hold of a control in the group, and so of the group
	void holdmfocus(OXTControl *p_control);
	// The same as clearmfocus(), for the groups in this one that have the pointer too
	void dropmfocus(void);
	
	// MERG-2013-06-02: [[ GrpLckUpdates ]] Returns the update locking state of the
	//   group.
    bool islocked(void) { return m_updates_locked; }

    bool mfocus_control(int2 x, int2 y, bool p_check_selected);
    
	OXTGroup *next()
	{
		return (OXTGroup *)OXTDLlist::next();
	}
	OXTGroup *prev()
	{
		return (OXTGroup *)OXTDLlist::prev();
	}
	void totop(OXTGroup *&list)
	{
		OXTDLlist::totop((OXTDLlist *&)list);
	}
	void insertto(OXTGroup *&list)
	{
		OXTDLlist::insertto((OXTDLlist *&)list);
	}
	void appendto(OXTGroup *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	void append(OXTGroup *node)
	{
		OXTDLlist::append((OXTDLlist *)node);
	}
	void splitat(OXTGroup *node)
	{
		OXTDLlist::splitat((OXTDLlist *)node) ;
	}
	OXTGroup *remove(OXTGroup *&list)
	{
		return (OXTGroup *)OXTDLlist::remove
			       ((OXTDLlist *&)list);
	}
	
	////////// PROPERTY SUPPORT METHODS

	void SetChildDisabled(OXTExecContext& ctxt, uint32_t part, bool setting);
    void GetCardProps(OXTExecContext& ctxt, Properties which, uindex_t& r_count, OXTStringRef*& r_list);
    void GetPropList(OXTExecContext& ctxt, Properties which, uint32_t part_id, OXTStringRef& r_props);
    
    void UpdateBorder(void);
    void UpdateMargins(void);

	////////// PROPERTY ACCESSORS

	void GetCantDelete(OXTExecContext& ctxt, bool& r_setting);
	void SetCantDelete(OXTExecContext& ctxt, bool setting);
	void GetDontSearch(OXTExecContext& ctxt, bool& r_setting);
	void SetDontSearch(OXTExecContext& ctxt, bool setting);
	void GetShowPict(OXTExecContext& ctxt, bool& r_setting);
	void SetShowPict(OXTExecContext& ctxt, bool setting);
	void GetRadioBehavior(OXTExecContext& ctxt, uint32_t part, bool& r_setting);
	void SetRadioBehavior(OXTExecContext& ctxt, uint32_t part, bool setting);
	void GetTabGroupBehavior(OXTExecContext& ctxt, bool& r_setting);
	void SetTabGroupBehavior(OXTExecContext& ctxt, bool setting);
	void GetHilitedButton(OXTExecContext& ctxt, uint32_t part, integer_t& r_button);
	void SetHilitedButton(OXTExecContext& ctxt, uint32_t part, integer_t p_button);
	void GetHilitedButtonId(OXTExecContext& ctxt, uint32_t part, integer_t& r_id);
	void SetHilitedButtonId(OXTExecContext& ctxt, uint32_t part, integer_t p_id);
	void GetHilitedButtonName(OXTExecContext& ctxt, uint32_t part, OXTStringRef& r_name);
	void SetHilitedButtonName(OXTExecContext& ctxt, uint32_t part, OXTStringRef p_name);
	void GetShowName(OXTExecContext& ctxt, bool& r_setting);
	void SetShowName(OXTExecContext& ctxt, bool setting);
	void GetLabel(OXTExecContext& ctxt, OXTStringRef& r_label);
	void SetLabel(OXTExecContext& ctxt, OXTStringRef p_label);
	void GetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef& r_label);
	void SetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef p_label);
	void GetHScroll(OXTExecContext& ctxt, integer_t& r_scroll);
	void SetHScroll(OXTExecContext& ctxt, integer_t p_scroll);
	void GetVScroll(OXTExecContext& ctxt, integer_t& r_scroll);
	void SetVScroll(OXTExecContext& ctxt, integer_t p_scroll);
	void GetUnboundedHScroll(OXTExecContext& ctxt, bool& r_setting);
	void SetUnboundedHScroll(OXTExecContext& ctxt, bool setting);
	void GetUnboundedVScroll(OXTExecContext& ctxt, bool& r_setting);
	void SetUnboundedVScroll(OXTExecContext& ctxt, bool setting);
	void GetHScrollbar(OXTExecContext& ctxt, bool& r_setting);
	void SetHScrollbar(OXTExecContext& ctxt, bool setting);
	void GetVScrollbar(OXTExecContext& ctxt, bool& r_setting);
	void SetVScrollbar(OXTExecContext& ctxt, bool setting);
	void GetScrollbarWidth(OXTExecContext& ctxt, integer_t& r_width);
	void SetScrollbarWidth(OXTExecContext& ctxt, integer_t p_width);
	void GetFormattedLeft(OXTExecContext& ctxt, integer_t& r_left);
	void GetFormattedHeight(OXTExecContext& ctxt, integer_t& r_height);
	void GetFormattedTop(OXTExecContext& ctxt, integer_t& r_top);
	void GetFormattedWidth(OXTExecContext& ctxt, integer_t& r_width);
	void GetFormattedRect(OXTExecContext& ctxt, OXTRectangle& r_rect);
	void GetBackgroundBehavior(OXTExecContext& ctxt, bool& r_setting);
	void SetBackgroundBehavior(OXTExecContext& ctxt, bool setting);
	void GetSharedBehavior(OXTExecContext& ctxt, bool& r_setting);
	void SetSharedBehavior(OXTExecContext& ctxt, bool setting);
	void GetBoundingRect(OXTExecContext& ctxt, OXTRectangle*& r_rect);
	void SetBoundingRect(OXTExecContext& ctxt, OXTRectangle* p_rect);
	void GetBackSize(OXTExecContext& ctxt, OXTPoint& r_size);
	void SetBackSize(OXTExecContext& ctxt, OXTPoint p_size);
	void GetSelectGroupedControls(OXTExecContext& ctxt, bool& r_setting);
	void SetSelectGroupedControls(OXTExecContext& ctxt, bool setting);
    void GetCardNames(OXTExecContext& ctxt, uindex_t& r_count, OXTStringRef*& r_list);
    void GetCardIds(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_list);
    void GetControlNames(OXTExecContext& ctxt, uint32_t part_id, OXTStringRef& r_names);
    void GetControlIds(OXTExecContext& ctxt, uint32_t part_id, OXTStringRef& r_ids);
    void GetChildControlNames(OXTExecContext& ctxt, OXTStringRef& r_names);
    void GetChildControlIds(OXTExecContext& ctxt, OXTStringRef& r_ids);
    void GetLockUpdates(OXTExecContext& ctxt, bool& r_locked);
    void SetLockUpdates(OXTExecContext& ctxt, bool p_locked);
    void SetClipsToRect(OXTExecContext& ctxt, bool p_clips_to_rect);
    void GetClipsToRect(OXTExecContext& ctxt, bool &r_clips_to_rect);

	virtual void SetVisible(OXTExecContext& ctxt, uinteger_t part, bool setting);
	virtual void SetOpaque(OXTExecContext& ctxt, bool setting);
	
	virtual void SetEnabled(OXTExecContext& ctxt, uint32_t part, bool setting);
	virtual void SetDisabled(OXTExecContext& ctxt, uint32_t part, bool setting);
    virtual void SetShowBorder(OXTExecContext& ctxt, bool setting);
    virtual void SetTextHeight(OXTExecContext& ctxt, uinteger_t* height);
    virtual void SetTextSize(OXTExecContext& ctxt, uinteger_t* size);
    virtual void SetBorderWidth(OXTExecContext& ctxt, uinteger_t width);
    
    virtual void SetLeftMargin(OXTExecContext& ctxt, integer_t p_margin);
	virtual void SetRightMargin(OXTExecContext& ctxt, integer_t p_margin);
	virtual void SetTopMargin(OXTExecContext& ctxt, integer_t p_margin);
	virtual void SetBottomMargin(OXTExecContext& ctxt, integer_t p_margin);
    virtual void SetMargins(OXTExecContext& ctxt, const OXTInterfaceMargins& p_margins);

private:
	static OXTGroup *s_ungrouped;
};

// OXT-Beyond: how far the groups are scrolled that what is being saved is in. Their scroll
// is not saved: the rects and the points of what they have are written as they are without
// it. There is one of these while a group writes what it has, which adds its own scroll,
// and one without a scroll while a stack or a copied object is written
class OXTGroupSaveOffset
{
public:
	OXTGroupSaveOffset(void);
	OXTGroupSaveOffset(int2 p_scroll_x, int2 p_scroll_y);
	~OXTGroupSaveOffset(void);
	OXTGroupSaveOffset(const OXTGroupSaveOffset&) = delete;
	OXTGroupSaveOffset& operator = (const OXTGroupSaveOffset&) = delete;

	static const OXTPoint& Get(void) { return s_offset; }

private:
	OXTPoint m_before;
	static OXTPoint s_offset;
};
#endif
