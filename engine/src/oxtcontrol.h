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
// Base class for all control objects
//
#ifndef	CONTROL_H
#define	CONTROL_H
#define __CONTROL_H

#include "object.h"

// This enum describes the 'hint' that is applied to the object via
// the 'layerMode' property. The engine uses this to derive the actual
// type of layer that will be used.
enum OXTLayerModeHint
{
	// The object's layer should be considered to be rarely changing
	// and composited with the background wherever possible.
	kOXTLayerModeHintStatic,
	// The object's layer should be considered to be rapidly changing
	// and cached independently.
	kOXTLayerModeHintDynamic,
	// The object's layer should be considered to be scrolling, its
	// content cached independently and clipped to the bounds.
	kOXTLayerModeHintScrolling,
	// The object's layer should be considered a union of its
	// children's layers, rather than a layer in its own right.
	kOXTLayerModeHintContainer
};

struct OXTInterfaceMargins;
union OXTBitmapEffect;

typedef OXTObjectProxy<OXTControl>::Handle OXTControlHandle;

class OXTControl : public OXTObject, public OXTMixinObjectHandle<OXTControl>
{
public:
    
    using OXTMixinObjectHandle<OXTControl>::GetHandle;
    
protected:
	int2 mx;
	int2 my;
	int2 leftmargin;
	int2 rightmargin;
	int2 topmargin;
	int2 bottommargin;
	
	OXTBitmapEffectsRef m_bitmap_effects;

	// MW-2011-08-24: [[ Layers ]] The layer id of the control.
	uint32_t m_layer_id;
    OXTRectangle m_layer_clip_rect;
	
	// MW-2011-09-21: [[ Layers ]] Whether something about the control has
	//   changed requiring a recompute the layer attributes.
	bool m_layer_attr_changed : 1;
	// MW-2011-09-21: [[ Layers ]] The layerMode as specified by the user
	OXTLayerModeHint m_layer_mode_hint : 3;
	// MW-2011-09-21: [[ Layers ]] The effective layerMode as used in the
	//   last frame.
	OXTLayerModeHint m_layer_mode : 3;
	// MW-2011-09-21: [[ Layers ]] Whether the layer is top-level or not.
	//   A layer is considered top-level if it's parent is a group, or all
	//   it's ancestors (up to card) are of 'container' type.
	bool m_layer_is_toplevel : 1;
	// MW-2011-09-21: [[ Layers ]] Whether the layer should be considered
	//   completely opaque.
	bool m_layer_is_opaque : 1;
	// MW-2011-09-21: [[ Layers ]] Whether the layer's content is simple
	//   enough that it can be passed directly (images, buttons with icons).
	bool m_layer_is_direct : 1;
	// MW-2011-09-21: [[ Layers ]] Whether the layer's object is unadorned
	//   (i.e. has no scrollbars, borders, effects etc.).
	bool m_layer_is_unadorned : 1;
	// MW-2011-09-21: [[ Layers ]] Whether the layer is a sprite or scenery
	//   layer.
	bool m_layer_is_sprite : 1;
    
    bool m_layer_has_clip_rect : 1;

#ifdef _MAC_DESKTOP
	// Whether a tick is on its way
	bool m_tick_posted = false;
	// The ticks of default buttons and progress bars: the first, when the control is drawn, and
	// what its timer does at each of them. "again" is whether the control still ticks
	void posttick(OXTNameRef p_message, uint4 p_delay);
	void tick(OXTNameRef p_message, uint4 p_delay, bool p_again);
#endif

	static int2 defaultmargin;
	static int2 xoffset;
	static int2 yoffset;
	static OXTControlHandle focused;
	static double aspect;

	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
public:
	OXTControl();
	OXTControl(const OXTControl &cref);
	~OXTControl();

	// virtual functions from OXTObject
	virtual void open();
	virtual void close();
	virtual void kfocus();
	virtual void kunfocus();
	virtual Boolean kdown(OXTStringRef p_string, KeySym key);
	virtual Boolean mfocus(int2 x, int2 y);
	virtual void munfocus();
	virtual Boolean doubledown(uint2 which);
	virtual Boolean doubleup(uint2 which);
	virtual void timer(OXTNameRef mptr, OXTParameter *params);
	virtual uint2 gettransient() const;

	virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }

	virtual void select();
	virtual void deselect();
	virtual Boolean del(bool p_check_flag);
	virtual void paste(void);

	virtual void undo(Ustruct *us);
	// Where it is on its card: its layer, and the id of the group that it is in, or 0
	void getplace(uint2& r_layer, uint4& r_group);

	// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
	virtual void draw(OXTDC *dc, const OXTRectangle &dirty, bool p_isolated, bool p_sprite) = 0;
	virtual void drawsnapshot(OXTDC *dc, const OXTRectangle& p_rect);

	virtual bool setlayer(OXTCard *p_card, uint2 p_layer);

	virtual Boolean kfocusset(OXTControl *target);
	virtual OXTControl *clone(Boolean attach, Object_pos p, bool invisible);
	// What a copy of a card takes for a control on it that the copy shares: the text of its own that
	// it has of it, and so on (getsizeofcopy)
	virtual size_t getsizeofcarddata(uint4 p_card_id, size_t& x_largest);
	virtual OXTControl *findnum(Chunk_term type, uint2 &num);
	virtual OXTControl *findname(Chunk_term type, OXTNameRef);
	virtual OXTControl *findid(Chunk_term type, uint4 inid, Boolean alt);
	virtual Boolean count(Chunk_term otype, OXTObject *stop, uint2 &num);
	virtual Boolean maskrect(const OXTRectangle &srect);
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
	virtual void fliph();
	virtual void flipv();
	virtual void getwidgetthemeinfo(OXTWidgetInfo &widgetinfo);
	virtual void unlink(OXTControl *p_control);
	
	virtual OXTObject *hittest(int32_t x, int32_t y);

	// OXT-Beyond: What some kinds of controls have to do or to say besides, and the others have
	//   not. What all of them do asks for it (control.cpp, controldrag.cpp).

	// Something is dragged onto it, and no handler of dragEnter has said what happens with that.
	// Then it is over it no longer (p_stack is the stack that the pointer is on now)
	virtual void dragentered(void) {}
	virtual void dragleft(OXTStack *p_stack) {}

	// The smallest size that a drag of a handle leaves it when the drag ends. False if any will do
	virtual bool getminresize(OXTRectangle& r_min) { return false; }

	// Takes the size that it is to be drawn with now. False if it has that already
	virtual bool updaterect(void) { return false; }

	// Gives what is in it an id, where that has none
	virtual void ensureids(void) {}
	// The highest id of what is in it
	virtual uint4 highestid() { return 0; }

	// Whether a handler has taken it apart. What was in it is on the card now
	virtual bool isungrouped(void) { return false; }

	// It is about to be deleted: nobody edits it any more
	virtual void endediting(void) {}
	// It is deleted: it, and what is in it, is on no card any more but the one that it closes with
	virtual void leavecards(void) {}
	// Deletes it as del() does, but so that undo() can bring all of it back
	virtual Boolean delforundo(bool p_check_flag) { return del(p_check_flag); }

	IO_stat save_extended(IO_handle p_stream, const OXTString& p_data, uint4 p_part);

	// OXTControl functions
	void attach(Object_pos p, bool invisible);

	void redraw(OXTDC *dc, const OXTRectangle &dirty);

	// IM-2016-09-26: [[ Bug 17247 ]] Return rect of selection handles for the given object rect
	static void sizerects(const OXTRectangle &p_object_rect, OXTRectangle rects[8]);
	
    /* The drawselection method should render any selection / edit related
     * decorations the control currently has. */
	virtual void drawselection(OXTDC *dc, const OXTRectangle& p_dirty);

	// OXT-Beyond: The card draws again what drawselection draws, where it is now. To be called
	// before and after a change of where that is, and when it goes away or comes.
	virtual void dirtyhandles(void);
    
	void drawarrow(OXTDC *dc, int2 x, int2 y, uint2 size,
	               Arrow_direction dir, Boolean border, Boolean hilite);
	void continuesize(int2 x, int2 y);
	uint2 sizehandles(int2 px, int2 py);
	void start(Boolean canclone);
	void end(bool p_send_mouse_up, bool p_release);
	virtual void letgo(bool p_send_mouse_up, bool p_release);
	void create(int2 x, int2 y);
	Boolean moveable();
	void newmessage();
	void enter();
	void leave();
	void hblt(OXTRectangle &drect, int4 offset);
	void vblt(OXTRectangle &drect, int4 offset);
	Boolean sbfocus(int2 x, int2 y, OXTScrollbar *hsb, OXTScrollbar *vsb);
	Boolean sbdown(uint2 which, OXTScrollbar *hsb, OXTScrollbar *vsb);
	Boolean sbup(uint2 which, OXTScrollbar *hsb, OXTScrollbar *vsb);
	Boolean sbdoubledown(uint2 which, OXTScrollbar *hsb, OXTScrollbar *vsb);
	Boolean sbdoubleup(uint2 which, OXTScrollbar *hsb, OXTScrollbar *vsb);
	void discardscrollbar(OXTScrollbar *&x_scrollbar);
	Exec_stat setsbprop(Properties which, bool p_enable, int4 tx, int4 ty,
	                    uint2 &sbw, OXTScrollbar *&hsb, OXTScrollbar *&vsb,
	                    Boolean &dirty);

	void drawfocus(OXTDC* p_dc, const OXTRectangle& p_dirty);

	void grab();
	void ungrab(uint2 which);

	// MW-2009-06-11: [[ Bitmap Effects ]] This call computes the pixel bounds of the
	//   control, rather than just its active bounds. (Some effects extend outside of
	//   a control's boundary).
	virtual OXTRectangle geteffectiverect(void) const;

	// MW-2009-08-24: Accessor for bitmap effects to allow saving in OXTObject.
	OXTBitmapEffectsRef getbitmapeffects(void) { return m_bitmap_effects; }
	void setbitmapeffects(OXTBitmapEffectsRef p_effects) { m_bitmap_effects = p_effects; }

	// This method computes the area of effect of a stack for the current bitmap
	// effects applied to this control (and its parents) when using the given rect.
	OXTRectangle computeeffectsrect(const OXTRectangle& area) const;

	// MW-2011-08-18: [[ Layers ]] Mark the whole object's layer as needing redrawn.
	void layer_redrawall(void);
	// MW-2011-08-18: [[ Layers ]] Mark a portion of the object's layer as needing redrawn.
	void layer_redrawrect(const OXTRectangle& rect);
	// MW-2011-08-18: [[ Layers ]] Take note of any changes to 'transient' and mark the whole object's layer as needing redrawn.
	void layer_transientchangedandredrawall(int32_t old_transient);
	// MW-2011-08-18: [[ Layers ]] Set the rect of the control, invalidating as necessary.
	void layer_setrect(const OXTRectangle& new_rect, bool redrawall);
	// MW-2011-08-18: [[ Layers ]] Take note of the fact that the rect has changed and invalidate the layer.
	void layer_rectchanged(const OXTRectangle& old_rect, bool redrawall);
	// MW-2011-08-18: [[ Layers [[ Take note of the fact that the effective rect has changed and invalidate the layer.
	void layer_effectiverectchangedandredrawall(const OXTRectangle& old_effective_rect);
	// MW-2011-08-18: [[ Layers ]] Take note of any changes in effects, only invalidating as necessary.
	void layer_effectschanged(const OXTRectangle& old_effective_rect);
	// MW-2011-09-30: [[ Layers ]] The content origin has changed by the given amount.
	void layer_contentoriginchanged(int32_t dx, int32_t dy);
	// MW-2011-08-18: [[ Layers ]] Take note of a change in visibility.
	void layer_visibilitychanged(const OXTRectangle& old_effective_rect);
	// MW-2011-09-26: [[ Layers ]] Mark the layer as having scrolled.
	void layer_scrolled(void);
	
	// MW-2011-10-04: [[ Layers ]] Used internally to apply an update. If 'update_card' is
	//   true then the dirty rect of the stack will be updated too.
	void layer_dirtyeffectiverect(const OXTRectangle& effective_rect, bool update_card);
	// MW-2011-08-24: [[ Layers ]] Used internally to apply a size change. If 'update_card' is
	//   true then the dirty rect of the stack will be updated too.
	void layer_changeeffectiverect(const OXTRectangle& old_effective_rect, bool force_update, bool update_card);
	// MW-2011-09-07: [[ Layers ]] Used internally to apply an update to a scrolling layer. If
	//   'update_card' is true then the dirty rect of the stack will be updated too.
	void layer_dirtycontentrect(const OXTRectangle& content_rect, bool update_card);
	// OXT-Beyond: Used internally to apply an update of the whole layer.
	void layer_dirtyall(bool update_card);
	// OXT-Beyond: Used internally to throw away what is cached of the layer (for a container:
	//   of the layers in it).
	void layer_forget(void);
	// OXT-Beyond: Used internally to find out whether what is cached of the control is kept
	//   while it is hidden, and shown again with it: that of a sprite is.
	bool layer_iskept(void);

	// MW-2011-08-24: [[ TileCache ]] Returns the current layer id.
	uint32_t layer_getid(void) { return m_layer_id; }
	// MW-2011-08-24: [[ TileCache ]] Set thes layer id.
	void layer_setid(uint32_t p_id) { m_layer_id = p_id; }

	// MW-2011-09-22: [[ Layers ]] Returns the layer mode hint.
	OXTLayerModeHint layer_getmodehint(void) { return m_layer_mode_hint; }
	// MW-2011-11-24: [[ LayerMode Save ]] Sets the layer mode hint (used by object unpickling).
	void layer_setmodehint(OXTLayerModeHint p_mode) { m_layer_mode_hint = p_mode; m_layer_attr_changed = true; }
	// MW-2011-09-21: [[ Layers ]] Calculates the effective layer mode.
	OXTLayerModeHint layer_geteffectivemode(void) { return layer_computeattrs(false); }
	// MW-2011-09-07: [[ Layers ]] Returns the content rect of the layer (if scrolling).
	OXTRectangle layer_getcontentrect(void);
	// OXT-Beyond: Returns the rect whose top-left what is rendered of a sprite is relative to,
	//   wherever it is on the card.
	OXTRectangle layer_getoriginrect(void);

	// MW-2011-09-21: [[ Layers ]] Returns whether the layer is a sprite or not.
	bool layer_issprite(void) { return m_layer_is_sprite; }
	// MW-2011-09-21: [[ Layers ]] Returns whether the layer is scrolling or not.
    bool layer_isscrolling(void) { return m_layer_mode == kOXTLayerModeHintScrolling; }
    // MW-2011-09-21: [[ Layers ]] Returns whether the layer is a container or not.
    bool layer_iscontainer(void) { return m_layer_mode == kOXTLayerModeHintContainer; }
	// MW-2011-09-21: [[ Layers ]] Returns whether the layer is opaque or not.
	bool layer_isopaque(void) { return m_layer_is_opaque; }

    bool layer_has_clip_rect(void) { return m_layer_has_clip_rect; }
    
    // Note: The returned value only has meaning if layer_has_clip_rect() returns
    // true.
    OXTRectangle layer_get_clip_rect(void) { return m_layer_clip_rect; }
    
	// MW-2011-09-21: [[ Layers ]] Make sure the layerMode attr's are accurate.
	OXTLayerModeHint layer_computeattrs(bool commit);
	// OXT-Beyond: What layer_computeattrs asks a control of each kind about how it is drawn as it
	//   is set now. Is there nothing of what is behind it to be seen, wherever it is? And is
	//   there only its background with its content on it (the text of a field, the icon of a
	//   button, the controls in a group), and no border, name, shadow or scrollbar?
	virtual bool layer_computeopaque(void) { return false; }
	virtual bool layer_computeunadorned(void) { return false; }
	// MW-2011-09-21: [[ Layers ]] Reset the attributes to defaults. (OXT-Beyond: also those of
	//   the controls in a group.)
	virtual void layer_resetattrs(void);
	// OXT-Beyond: Take note of a change of something the layerMode attr's depend on.
	void layer_attrschanged(void) { m_layer_attr_changed = true; }

	static OXTControl *getfocused()
	{
        if (focused.IsValid())
        {
            return focused;
        }
        return nullptr;
	}

	uint32_t getstyle()
	{
		return getstyleint(flags);
	}

	int16_t getleftmargin() const
	{
		return leftmargin;
	}

	int16_t getrightmargin() const
	{
		return rightmargin;
	}

	OXTControl *next()
	{
		return (OXTControl *)OXTDLlist::next();
	}

	OXTControl *prev()
	{
		return (OXTControl *)OXTDLlist::prev();
	}

	void totop(OXTControl *&list)
	{
		OXTDLlist::totop((OXTDLlist *&)list);
	}

	void insertto(OXTControl *&list)
	{
		OXTDLlist::insertto((OXTDLlist *&)list);
	}

	void appendto(OXTControl *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}

	void append(OXTControl *node)
	{
		OXTDLlist::append((OXTDLlist *)node);
	}

	void splitat(OXTControl *node)
	{
		OXTDLlist::splitat((OXTDLlist *)node);
	}

	OXTControl *remove(OXTControl *&list)
	{
		return (OXTControl *)OXTDLlist::remove((OXTDLlist *&)list);
	}

	////////// PROPERTY SUPPORT METHODS

	void Redraw(void);
	void SetToolTip(OXTExecContext& ctxt, OXTStringRef p_tooltip, bool is_unicode);

	void DoSetHScroll(OXTExecContext& ctxt, int4 tx, integer_t scroll);
	void DoSetVScroll(OXTExecContext& ctxt, int4 ty, integer_t scroll);
	void DoSetHScrollbar(OXTExecContext& ctxt, OXTScrollbar*& hsb, uint2& sbw);
	void DoSetVScrollbar(OXTExecContext& ctxt, OXTScrollbar*& vsb, uint2& sbw);
	void DoSetScrollbarWidth(OXTExecContext& ctxt, uint2& sbw, uinteger_t p_width);

    void EffectRedraw(OXTRectangle p_old_rect);
    
	////////// PROPERTY ACCESSORS

	void GetLeftMargin(OXTExecContext& ctxt, integer_t& r_margin);
	virtual void SetLeftMargin(OXTExecContext& ctxt, integer_t p_margin);
	void GetRightMargin(OXTExecContext& ctxt, integer_t& r_margin);
	virtual void SetRightMargin(OXTExecContext& ctxt, integer_t p_margin);
	void GetTopMargin(OXTExecContext& ctxt, integer_t& r_margin);
	virtual void SetTopMargin(OXTExecContext& ctxt, integer_t p_margin);
	void GetBottomMargin(OXTExecContext& ctxt, integer_t& r_margin);
	virtual void SetBottomMargin(OXTExecContext& ctxt, integer_t p_margin);
	void GetToolTip(OXTExecContext& ctxt, OXTStringRef& r_tooltip);
	void SetToolTip(OXTExecContext& ctxt, OXTStringRef p_tooltip);
	void GetUnicodeToolTip(OXTExecContext& ctxt, OXTDataRef& r_tooltip);
	void SetUnicodeToolTip(OXTExecContext& ctxt, OXTDataRef p_tooltip);
    void GetLayerClipRect(OXTExecContext& ctxt, OXTRectangle*& r_layer_clip_rect);
    void SetLayerClipRect(OXTExecContext& ctxt, OXTRectangle* p_layer_clip_rect);
	void GetLayerMode(OXTExecContext& ctxt, intenum_t& r_mode);
    void SetLayerMode(OXTExecContext& ctxt, intenum_t p_mode);
	void GetEffectiveLayerMode(OXTExecContext& ctxt, intenum_t& r_mode);
    virtual void SetMargins(OXTExecContext& ctxt, const OXTInterfaceMargins& p_margins);
    void GetMargins(OXTExecContext& ctxt, OXTInterfaceMargins& r_margins);
    
    virtual void SetInk(OXTExecContext& ctxt, intenum_t ink);
    virtual void SetShowBorder(OXTExecContext& ctxt, bool setting);
	virtual void SetShowFocusBorder(OXTExecContext& ctxt, bool setting);
    virtual void SetOpaque(OXTExecContext& ctxt, bool setting);
	virtual void SetShadow(OXTExecContext& ctxt, const OXTInterfaceShadow& p_shadow);

    void GetDropShadowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue& r_value);
    void SetDropShadowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue p_value);
    void GetInnerShadowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue& r_value);
    void SetInnerShadowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue p_value);
    void GetInnerGlowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue& r_value);
    void SetInnerGlowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue p_value);
    void GetOuterGlowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue& r_value);
    void SetOuterGlowProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue p_value);
    void GetColorOverlayProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue& r_value);
    void SetColorOverlayProperty(OXTExecContext& ctxt, OXTNameRef index, OXTExecValue p_value);

};


// OXTControl has lots of derived classes so this (fragile!) specialisation is
// needed to account for them. It depends on the correctness of the CT_x_CONTROL
// enum values (i.e everything within that range must derive from OXTControl).
template <>
inline OXTControl* OXTObjectCast<OXTControl>(OXTObject* p_object)
{
    Chunk_term t_type = p_object->gettype();
    OXTAssert(t_type >= CT_FIRST_CONTROL && t_type <= CT_LAST_CONTROL);
    return static_cast<OXTControl*> (p_object);
}

// A control that stays in memory until the function of it that is called is done, as in
// OXTKeptControl(t_control) -> mup(which, false). A handler of what the function sends may
// delete the control; the function then goes on with one that isdeleted().
class OXTKeptControl
{
public:
	explicit OXTKeptControl(OXTControl *p_control)
		: m_keeper(p_control), m_control(p_control)
	{
	}

	OXTControl *operator -> (void) const
	{
		return m_control;
	}

private:
	OXTKeptControl(const OXTKeptControl&);
	OXTKeptControl& operator=(const OXTKeptControl&);

	OXTObjectKeeper m_keeper;
	OXTControl *m_control;
};


#endif
