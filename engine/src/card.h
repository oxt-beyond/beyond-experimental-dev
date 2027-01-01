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

#ifndef	CARD_H
#define	CARD_H

#include "object.h"
#include "oxtcontrol.h"

#include <vector>

typedef OXTObjectProxy<OXTCard>::Handle OXTCardHandle;

class OXTCard : public OXTObject, public OXTMixinObjectHandle<OXTCard>
{
public:
    
    enum { kObjectType = CT_CARD };
    using OXTMixinObjectHandle<OXTCard>::GetHandle;
	
protected:
    
    friend class OXTHccard;
    friend class OXTHcplte;
	OXTObjptr *objptrs;
	OXTObjptr *kfocused;
	OXTObjptr *oldkfocused;
	OXTObjptr *mfocused;
	OXTButton *defbutton;
	OXTButton *odefbutton;
	Boolean mgrabbed = False;
	OXTCdata *savedata;

	// The keyboard leaves the control that has it. False when a handler of what that
	// sends has deleted that control, or the card
	bool losefocus(void);

	// Asks the controls, from p_place on, whether they take the keyboard, and gives it to
	// the first that does. False if there is nothing left to do then, as a handler of what
	// this sends has deleted the control that had it, or the card
	bool findfocus(OXTObjptr *p_place, bool p_forward, Boolean p_from_end, Boolean& r_done);

	// The button has come up: tells the control that has the pointer, or the card itself
	Boolean mup_control(uint2 which, bool p_release);

	// Takes a control's place out of the card. It is gone then, also for what had
	// the focus there
	void deleteplace(OXTObjptr *p_place);

	// How many places are gone. When it is another number than before a message,
	// each OXTObjptr may be one of them
	uint32_t m_places_deleted;

	// MW-2011-08-26: [[ TileCache ]] The layer id of the background.
	uint32_t m_bg_layer_id;
	// MW-2011-09-23: [[ TileCache ]] The layer id of the foreground (selection rect).
	uint32_t m_fg_layer_id;
	
	// MM-2012-11-05: [[ Object selection started/ended message ]]
	bool m_selecting_objects : 1;
	
	// close() is sending the messages about the focus
	bool m_is_losing_focus : 1;

	static OXTRectangle selrect;
	static int2 startx;
	static int2 starty;
	static OXTObjptr *removedcontrol;

	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;

    virtual OXTPlatformControlType getcontroltype() override;
    virtual OXTPlatformControlPart getcontrolsubpart() override;

public:
	OXTCard();
	OXTCard(const OXTCard &cref);
	// virtual functions from OXTObject
	virtual ~OXTCard();
	virtual Chunk_term gettype() const override;
	virtual const char *gettypestring() override;

	virtual const OXTObjectPropertyTable *getpropertytable(void) const override { return &kPropertyTable; }

	virtual bool visit(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor* p_visitor) override;
	virtual bool visit_self(OXTObjectVisitor *p_visitor) override;
	virtual bool visit_children(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor* p_visitor) override;

	virtual void open() override;
	virtual void close() override;
	virtual void kfocus() override;
	virtual Boolean kfocusnext(Boolean top) override;
	virtual Boolean kfocusprev(Boolean bottom) override;
	virtual void kunfocus() override;
	virtual Boolean kdown(OXTStringRef p_string, KeySym key) override;
	virtual Boolean kup(OXTStringRef p_string, KeySym key) override;
	virtual Boolean mfocus(int2 x, int2 y) override;
	virtual void mfocustake(OXTControl *target) override;
	// The pointer has hold of the groups that a control is in, and so of the control
	void holdmfocus(OXTControl *p_control);
	virtual void munfocus() override;
	virtual void mdrag(void) override;
	virtual Boolean mdown(uint2 which) override;
	virtual Boolean mup(uint2 which, bool p_release) override;
	virtual Boolean doubledown(uint2 which) override;
	virtual Boolean doubleup(uint2 which) override;
	virtual void timer(OXTNameRef mptr, OXTParameter *params) override;

	virtual Boolean del(bool p_check_flag) override;
	virtual void paste(void) override;

	virtual Exec_stat handle(Handler_type, OXTNameRef, OXTParameter *, OXTObject *pass_from) override;
	// OXT-Beyond: HyperCard's dynamic path within a stack whose
	//   hyperTalkCompatible is true (OXTStack::handle): this card, the card a
	//   handler went to, and those of its backgrounds that the message has
	//   not been through on p_static_card, the card it came up from (nil for
	//   a message sent to the stack itself)
	Exec_stat handledynamic(Handler_type, OXTNameRef, OXTParameter *, OXTCard *p_static_card);
	virtual void recompute() override;
	
    virtual void toolchanged(Tool p_new_tool) override;
	
	virtual void OnAttach() override;
	virtual void OnDetach() override;
    
	virtual void OnViewTransformChanged() override;
	
	// MW-2011-09-20: [[ Collision ]] Compute shape of card.
	virtual bool lockshape(OXTObjectShape& r_shape) override;
	virtual void unlockshape(OXTObjectShape& shape) override;

	// MW-2012-02-14: [[ FontRefs ]] Recompute the font inheritence hierarchy.
	virtual bool recomputefonts(OXTFontRef parent_font, bool force) override;

	// MW-2012-06-08: [[ Relayer ]] Move a control to before target.
	virtual void relayercontrol(OXTControl *p_source, OXTControl *p_target) override;
	virtual void relayercontrol_remove(OXTControl *control) override;
	virtual void relayercontrol_insert(OXTControl *control, OXTControl *target) override;

	virtual void geometrychanged(const OXTRectangle &p_rect) override;

    virtual void scheduledelete(bool p_is_child) override;
    
    virtual bool isdeletable(bool p_check_flag) override;
    
    void draw(OXTDC *dc, const OXTRectangle &dirty, bool p_isolated);

	OXTObject *hittest(int32_t x, int32_t y);
	
	// OXTCard functions
	IO_stat load(IO_handle stream, uint32_t version) override;
	IO_stat extendedload(OXTObjectInputStream& p_stream, uint32_t version, uint4 p_length) override;
	IO_stat save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version) override;
	IO_stat extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version) override;

	IO_stat saveobjects(IO_handle stream, uint4 p_part, uint32_t p_version) override;
	IO_stat loadobjects(IO_handle stream, uint32_t version) override;

	void kfocusset(OXTControl *target);
	// The control was about to get the keyboard, or had just got it, when a handler
	// ungrouped its group: it has it on the card itself then, unless the handler has given
	// it to another one. False when no control of the card has it
	bool followfocus(OXTControl *p_control);
	// (Virtual, so that a stack without a card can get one where nothing else of a card is needed)
	virtual OXTCard *clone(Boolean attach, Boolean controls, OXTStack *p_parent = nullptr);
	virtual size_t getsizeofcopy(size_t& x_largest) override;
	// What the card has of its own in the controls that are on it, and how many of them there are
	size_t getsizeofdata(size_t& r_places, size_t& x_largest);
	void clonedata(OXTCard *source);
	void replacedata(OXTStack *source);
	Exec_stat relayer(OXTControl *optr, uint2 newlayer);
	virtual void drawsnapshot(OXTDC *dc, const OXTRectangle& p_rect) override;
	// Put a control that is on top of the card, as its deletion was undone, back where it
	// was: in that layer, and in the group that it was in or in none
	void restorecontrol(OXTControl *p_control, uint2 p_layer, uint4 p_group);
	OXTCard *findname(Chunk_term type, OXTNameRef);
	OXTCard *findid(Chunk_term type, uint4 inid, Boolean alt);
	Boolean countme(uint4 groupid, Boolean marked);
	Boolean count(Chunk_term otype, Chunk_term ptype, OXTObject *stop,
	              uint2 &n, Boolean dohc);
	OXTControl *getnumberedchild(integer_t p_number, Chunk_term p_obj_type, Chunk_term p_parent_type);
	OXTControl *getchild(Chunk_term e, OXTStringRef p_expression, Chunk_term o, Chunk_term p);
    
    OXTControl *getchildbyordinal(Chunk_term p_ordinal, Chunk_term o, Chunk_term p);
    OXTControl *getchildbyid(uinteger_t p_id, Chunk_term o, Chunk_term p);
    OXTControl *getchildbyname(OXTNameRef p_name, Chunk_term o, Chunk_term p);
    
	Boolean getchildid(uint4 inid);
	void installaccels(OXTStack *stack);
	void removeaccels(OXTStack *stack);
	void resize(uint2 width, uint2 height);
	OXTImage *createimage();
	Boolean removecontrol(OXTControl *cptr, Boolean needredraw, Boolean cf);
	virtual void takecontrol(OXTControl *p_control) override;
	virtual bool dropcontrol(OXTControl *p_control) override;
	virtual void idchanges(uint4 p_new_id) override;
	void clearfocus(OXTObjptr *oldptr, OXTObjptr *newptr);
	void erasefocus(OXTObject *p_object);
	OXTObjptr *newcontrol(OXTControl *cptr, Boolean needredraw);
	void resetid(uint4 oldid, uint4 newid);
	Boolean checkid(uint4 controlid);
	// Takes a control off a card that is not open, without a word to it
	void removeid(uint4 controlid);
	// Before a shared group comes to this card: it may be on it still, from before it
	// was ungrouped on another card, or while it was in a group on this one
	void removeshared(OXTControl *p_control);
	Boolean find(OXTExecContext &ctxt, Find_mode mode, OXTStringRef,
	             Boolean firstcard, Boolean firstword);
	OXTObjptr *getrefs();
	// (Without looking all of its controls up)
	OXTObjptr *getfirstref(void) const { return objptrs; }
	void clean();
	// Gives what is in its groups an id, if it has none
	void ensureids();
	void clear();
	void setmark(Boolean newstate);
	Boolean getmark()
	{
		return (flags & F_MARKED) != 0;
	}
	OXTControl *getkfocused();
	OXTControl *getmfocused();

	OXTControl *getmousecontrol(void);
	
	OXTObjptr *getobjptrs(void) { return objptrs; }
	OXTObjptr *getobjptrforcontrol(OXTControl *control);

	bool selectedbutton(integer_t p_family, bool p_background, OXTStringRef& r_string);
	void grab()
	{
		mgrabbed = True;
	}
	void ungrab()
	{
		mgrabbed = False;
	}
	Boolean getgrab()
	{
		return mgrabbed;
	}
	void setdefbutton(OXTButton *btn)
	{
		defbutton = btn;
	}
	OXTButton *getodefbutton()
	{
		return odefbutton;
	}
	OXTButton *getdefbutton()
	{
		return defbutton == NULL ? odefbutton : defbutton;
	}
	void freedefbutton(OXTButton *btn);
	OXTRectangle computecrect();
	void updateselection(const std::vector<OXTControlHandle>& p_controls, const OXTRectangle &oldrect, const OXTRectangle &selrect);
	void updateselection(OXTControl *cptr, const OXTRectangle &oldrect, const OXTRectangle &selrect);

	void drawcardborder(OXTDC *dc, const OXTRectangle &dirty);
	
	// IM-2013-09-13: [[ RefactorGraphics ]] render the card background
	void drawbackground(OXTContext *p_context, const OXTRectangle &p_dirty);
    
    /* The drawselection method renders the 'selection layer' - i.e. all the
     * selection decorations for all controls on the card. */
    void drawselection(OXTContext *p_context, const OXTRectangle& p_dirty);
    
	// IM-2016-09-26: [[ Bug 17247 ]] request redraw of the area occupied by
	//      selection marquee + handles
	void dirtyselection(const OXTRectangle &p_rect);
    
	Exec_stat openbackgrounds(bool p_is_preopen, OXTCard *p_other);
	Exec_stat closebackgrounds(OXTCard *p_other);
	Exec_stat handleinbackgrounds(Handler_type p_type, OXTNameRef p_message, OXTParameter *p_params, OXTObject *p_without, OXTCard *p_other, Exec_stat p_stat);
	
	Exec_stat opencontrols(bool p_is_preopen);
	Exec_stat closecontrols(void);

	// MW-2011-08-19: [[ Layers ]] Dirty the given rect of the viewport.
	void layer_dirtyrect(const OXTRectangle& dirty_rect);
	// MW-2011-08-19: [[ Layers ]] A layer has been added to the card.
	void layer_added(OXTControl *control);
	// MW-2011-08-19: [[ Layers ]] A layer has been removed from the card.
	void layer_removed(OXTControl *control);
	// MW-2011-08-19: [[ Layers ]] The viewport displayed in the stack has changed.
	void layer_setviewport(int32_t x, int32_t y, int32_t width, int32_t height);

	// MW-2011-08-26: [[ TileCache ]] Render all layers into the stack's tilecache.
    void render(void);
    void render_control(OXTTileCacheRef p_tiler, OXTControl *p_control, const OXTRectangle& p_visible_rect, const OXTGAffineTransform& p_transform);

	// IM-2013-09-13: [[ RefactorGraphics ]] add tilecache_ prefix to render methods to make their purpose clearer
	// MW-2011-09-23: [[ TileCache ]] Render the card's bg layer.
	static bool tilecache_render_background(void *context, OXTContext *target, const OXTRectangle& dirty);
	// MW-2011-09-23: [[ TileCache ]] Render the card's fg layer.
	static bool tilecache_render_foreground(void *context, OXTContext *target, const OXTRectangle& dirty);

	// MW-2012-06-08: [[ Relayer ]] This method returns the control on the card with
	//   the given layer. If nil is returned the control doesn't exist.
	OXTObject *getobjbylayer(uint32_t layer);

    bool mfocus_control(int2 x, int2 y, bool p_check_selected);
    
	OXTCard *next()
	{
		return (OXTCard *)OXTDLlist::next();
	}
	OXTCard *prev()
	{
		return (OXTCard *)OXTDLlist::prev();
	}
	void totop(OXTCard *&list)
	{
		OXTDLlist::totop((OXTDLlist *&)list);
	}
	void insertto(OXTCard *&list)
	{
		OXTDLlist::insertto((OXTDLlist *&)list);
	}
	void appendto(OXTCard *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	void append(OXTCard *node)
	{
		OXTDLlist::append((OXTDLlist *)node);
	}
	void splitat(OXTCard *node)
	{
		OXTDLlist::splitat((OXTDLlist *)node);
	}
	OXTCard *remove(OXTCard *&list)
	{
		return (OXTCard *)OXTDLlist::remove((OXTDLlist *&)list);
	}

	////////// PROPERTY SUPPORT METHODS

	void GetPropList(OXTExecContext& ctxt, Properties which, uint32_t part_id, OXTStringRef& r_props);

	////////// PROPERTY ACCESSORS

	void GetLayer(OXTExecContext& ctxt, OXTInterfaceLayer& r_layer);
	void SetLayer(OXTExecContext& ctxt, const OXTInterfaceLayer& p_layer);
	void GetCantDelete(OXTExecContext& ctxt, bool& r_setting);
	void SetCantDelete(OXTExecContext& ctxt, bool setting);
	void GetDontSearch(OXTExecContext& ctxt, bool& r_setting);
	void SetDontSearch(OXTExecContext& ctxt, bool setting);
	void GetMarked(OXTExecContext& ctxt, bool& r_setting);
	void SetMarked(OXTExecContext& ctxt, bool setting);
	void GetShowPict(OXTExecContext& ctxt, bool& r_value);
	void SetShowPict(OXTExecContext& ctxt, bool value);
	void GetBackgroundNames(OXTExecContext& ctxt, OXTStringRef& r_names);
	void GetBackgroundIds(OXTExecContext& ctxt, OXTStringRef& r_ids);
	void GetSharedGroupNames(OXTExecContext& ctxt, OXTStringRef& r_names);
	void GetSharedGroupIds(OXTExecContext& ctxt, OXTStringRef& r_ids);
	void GetGroupNames(OXTExecContext& ctxt, OXTStringRef& r_names);
	void GetGroupIds(OXTExecContext& ctxt, OXTStringRef& r_ids);
    void GetControlNames(OXTExecContext& ctxt, uint32_t part_id, OXTStringRef& r_names);
    void GetControlIds(OXTExecContext& ctxt, uint32_t part_id, OXTStringRef& r_ids);
    void GetChildControlNames(OXTExecContext& ctxt, OXTStringRef& r_names);
    void GetChildControlIds(OXTExecContext& ctxt, OXTStringRef& r_ids);
	void GetFormattedLeft(OXTExecContext& ctxt, integer_t& r_value);
	void GetFormattedTop(OXTExecContext& ctxt, integer_t& r_value);
	void GetFormattedHeight(OXTExecContext& ctxt, integer_t& r_value);
	void GetFormattedWidth(OXTExecContext& ctxt, integer_t& r_value);
	void GetFormattedRect(OXTExecContext& ctxt, OXTRectangle& r_rect);
	void GetDefaultButton(OXTExecContext& ctxt, OXTStringRef& r_button);
    
	virtual void SetForePixel(OXTExecContext& ctxt, uinteger_t* pixel) override;
	virtual void SetBackPixel(OXTExecContext& ctxt, uinteger_t* pixel) override;
	virtual void SetHilitePixel(OXTExecContext& ctxt, uinteger_t* pixel) override;
	virtual void SetBorderPixel(OXTExecContext& ctxt, uinteger_t* pixel) override;
	virtual void SetTopPixel(OXTExecContext& ctxt, uinteger_t* pixel) override;
	virtual void SetBottomPixel(OXTExecContext& ctxt, uinteger_t* pixel) override;
	virtual void SetShadowPixel(OXTExecContext& ctxt, uinteger_t* pixel) override;
	virtual void SetFocusPixel(OXTExecContext& ctxt, uinteger_t* pixel) override;
	virtual void SetForeColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color) override;
	virtual void SetBackColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color) override;
	virtual void SetHiliteColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color) override;
	virtual void SetBorderColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color) override;
	virtual void SetTopColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color) override;
	virtual void SetBottomColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color) override;
	virtual void SetShadowColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color) override;
	virtual void SetFocusColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color) override;
	virtual void SetForePattern(OXTExecContext& ctxt, uinteger_t* pattern) override;
	virtual void SetBackPattern(OXTExecContext& ctxt, uinteger_t* pattern) override;
	virtual void SetHilitePattern(OXTExecContext& ctxt, uinteger_t* pattern) override;
	virtual void SetBorderPattern(OXTExecContext& ctxt, uinteger_t* pattern) override;
	virtual void SetTopPattern(OXTExecContext& ctxt, uinteger_t* pattern) override;
	virtual void SetBottomPattern(OXTExecContext& ctxt, uinteger_t* pattern) override;
	virtual void SetShadowPattern(OXTExecContext& ctxt, uinteger_t* pattern) override;
	virtual void SetFocusPattern(OXTExecContext& ctxt, uinteger_t* pattern) override;
    virtual void SetTextHeight(OXTExecContext& ctxt, uinteger_t* height) override;
    virtual void SetTextFont(OXTExecContext& ctxt, OXTStringRef font) override;
    virtual void SetTextSize(OXTExecContext& ctxt, uinteger_t* size) override;
    virtual void SetTextStyle(OXTExecContext& ctxt, const OXTInterfaceTextStyle& p_style) override;
    virtual void SetTheme(OXTExecContext& ctxt, intenum_t p_theme) override;
    virtual void SetShowBorder(OXTExecContext& ctxt, bool setting) override;
    virtual void SetBorderWidth(OXTExecContext& ctxt, uinteger_t width) override;
    virtual void Set3D(OXTExecContext& ctxt, bool setting) override;
};

////////////////////////////////////////////////////////////////////////////////

#endif
