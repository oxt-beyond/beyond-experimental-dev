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

#ifndef	STACK_H
#define	STACK_H

#ifndef __OXT_OBJECT__
#include "object.h"
#endif

#ifndef __OXT_UIDC__
#include "uidc.h"
#endif

#include "region.h"
#include "tilecache.h"

#include <memory>

#define EXTERNAL_WAIT 10.0
#define MENU_SPACE 8
#define MENU_ARROW_SIZE 16

typedef struct
{
	OXTFontStruct *font;
	char *name;
	uint2 size;
	uint2 style;
}
Fontcache;

// A line of a stack's stackFiles
struct OXTStackfile
{
	OXTAutoStringRef stackname;
	OXTAutoStringRef filename;
};

// How the links of a stack look, when it has that of its own. A colour that was given without a
// name has nil there.
struct OXTStackLinks: public Linkatts
{
	OXTStackLinks(void): Linkatts() {}
	OXTStackLinks(const Linkatts& p_links);
	OXTStackLinks(const OXTStackLinks& p_links): OXTStackLinks(static_cast<const Linkatts&>(p_links)) {}
	~OXTStackLinks(void);

	OXTStackLinks& operator = (const OXTStackLinks&) = delete;
};

// The letter that is underlined in the name of a button
struct Mnemonic
{
	KeySym key;
	OXTButton *button;
};

struct OXTStackModeData;
class OXTStackWindow;

class OXTStackIdCache;

// OXTStackSurface is an interim abstraction that should be rolled into the Window
// abstraction at some point - it represents a display rendering target.

enum OXTStackSurfaceTargetType
{
	kOXTStackSurfaceTargetNone,
	kOXTStackSurfaceTargetWindowsDC,
	kOXTStackSurfaceTargetQuickDraw,
	kOXTStackSurfaceTargetCoreGraphics,
	kOXTStackSurfaceTargetEAGLContext,
	kOXTStackSurfaceTargetPixmap,
};

struct OXTInterfaceDecoration;

////////////////////////////////////////////////////////////////////////////////

// IM-2013-09-23: [[ FullscreenMode ]] Available fullscreen modes
// IM-2013-12-16: [[ ShowAll ]] Add showAll mode to fullscreen modes
enum OXTStackFullscreenMode
{
	kOXTStackFullscreenModeNone,

	kOXTStackFullscreenResize,		// ""			stack is resized to fill screen without scaling
	kOXTStackFullscreenExactFit,		// "exactFit"	stack is stretched to fill screen
	kOXTStackFullscreenLetterbox,	// "letterbox"	whole stack is shown, scaled to take up as much screen space as possible. Both full width and height are visible
	kOXTStackFullscreenNoBorder,		// "noBorder"	scaled to cover whole screen, top+bottom or left+right of stack may be clipped
	kOXTStackFullscreenNoScale,		// "noScale"	stack is centered on screen with no scaling
	kOXTStackFullscreenShowAll,		// "showAll"	whole stack is shown, scaled to take up as much screen space as possible. Visible areas outside the stack rect will be drawn.
};

#define kOXTStackFullscreenModeDefault (kOXTStackFullscreenResize)

////////////////////////////////////////////////////////////////////////////////

enum OXTStackObjectVisibility
{
	kOXTStackObjectVisibilityDefault,
	
	kOXTStackObjectVisibilityShow,
	kOXTStackObjectVisibilityHide,
};

////////////////////////////////////////////////////////////////////////////////

// MM-2014-07-31: [[ ThreadedRendering ]] Updated the API so you can now lock multiple areas of the surface.
//  The context and raster for the locked area must now be stored locally rather than directly in the surface.
class OXTStackSurface
{
public:
	// Lock the surface for access with an OXTGContextRef
	virtual bool LockGraphics(OXTGIntegerRectangle area, OXTGContextRef& r_context, OXTGRaster &r_raster) = 0;
	// Unlock the surface.
	virtual void UnlockGraphics(OXTGIntegerRectangle area, OXTGContextRef context, OXTGRaster &raster) = 0;
	
	// Lock the pixels within the given region. The bits are returned relative
	// to the top-left of the region.
	// IM-2014-08-26: [[ Bug 13261 ]] Return the actual locked area covered by the pixels
	virtual bool LockPixels(OXTGIntegerRectangle area, OXTGRaster& r_raster, OXTGIntegerRectangle &r_locked_area) = 0;
	// Unlock the surface.
	virtual void UnlockPixels(OXTGIntegerRectangle area, OXTGRaster& raster) = 0;
	
	// Lock the surface for direct access via the underlying system resource.
	virtual bool LockTarget(OXTStackSurfaceTargetType type, void*& r_context) = 0;
	// Unlock the target.
	virtual void UnlockTarget(void) = 0;
	
	// Composite the source image onto the surface using the given blend mode & opacity
	virtual bool Composite(OXTGRectangle p_dst_rect, OXTGImageRef p_source, OXTGRectangle p_src_rect, OXTGFloat p_alpha, OXTGBlendMode p_blend) = 0;

	/* OVERHAUL - REVISIT: ideally, these methods should not be part of the public OXTStackSurface interface */
	// Prepare surface for use - do not call from within drawing code
	virtual bool Lock(void) = 0;
	// Atomically update target surface with drawn image - do not call from within drawing code
	virtual void Unlock(void) = 0;
};

typedef bool (*OXTStackUpdateCallback)(OXTStackSurface *p_surface, OXTRegionRef p_region, void *p_context);

typedef bool (*OXTStackForEachCallback)(OXTStack *p_stack, void *p_context);

enum OXTStackAttachmentEvent
{
    kOXTStackAttachmentEventDeleting,
    kOXTStackAttachmentEventRealizing,
    kOXTStackAttachmentEventUnrealizing,
    kOXTStackAttachmentEventToolChanged,
};
typedef void (*OXTStackAttachmentCallback)(void *context, OXTStack *stack, OXTStackAttachmentEvent event);
struct OXTStackAttachment
{
    OXTStackAttachment *next;
    void *context;
    OXTStackAttachmentCallback callback;
};

typedef OXTObjectProxy<OXTStack>::Handle OXTStackHandle;

class OXTStack : public OXTObject, public OXTMixinObjectHandle<OXTStack>
{
public:
    
    enum { kObjectType = CT_STACK };
    using OXTMixinObjectHandle<OXTStack>::GetHandle;

protected:
    
    friend class OXTHcstak;
    friend class OXTHccard;
    friend class OXTHcplte;
    friend class OXTStackCardsWalk;
    
	// (Every stack has one, whether the system has made a window for it or not: stack-window.h)
	std::unique_ptr<OXTStackWindow> m_window;
	OXTCursorRef cursor;
	OXTStack *substacks;
	OXTCard *cards;
	OXTCard *curcard;
	// OXT-Beyond: the card that the stack is at, while curcard is one that it
	//   only looks at (OXTStackCardsWalk); nil when it is at curcard
	OXTCard *m_own_card;
	OXTControl *controls;
	OXTGroup *editing;
	// The group that ungroup() takes apart at the moment
	OXTGroup *ungrouping = nullptr;
	OXTCard *savecard;
	OXTCard *savecards;
	OXTControl *savecontrols;
	OXTAudioClip *aclips;
	OXTVideoClip *vclips;
	uint4 backgroundid;
	Window_mode mode;
	Window_position wposition;
	Object_pos walignment;
	OXTAutoArray<Mnemonic> mnemonics;
	OXTAutoArray<OXTButton *> needs;

	// These fields are now UTF8
	OXTAutoStringRef title;
	OXTAutoStringRef titlestring;
	
	uint4 iconid;
	uint4 windowshapeid;
	uint2 minwidth;
	uint2 minheight;
	uint2 maxwidth;
	uint2 maxheight;
	uint2 decorations;
	uint2 nfuncs;
	int2 lasty;
	int2 menuy;
	uint2 menuheight;
	uint1 scrollmode;
	OXTAutoPointer<OXTStackfile[]> stackfiles;
	uindex_t nstackfiles;
	OXTAutoPointer<OXTStackLinks> linkatts;
	OXTAutoStringRef externalfiles;
	OXTAutoStringRef filename;
	OXTNewAutoNameRef _menubar;
	void (*idlefunc)();
	
	uint4 f_extended_state;

	// IM-2014-07-23: [[ Bug 12930 ]] The stack whose window is parent to this stack
	OXTStackHandle m_parent_stack;
	
	OXTAutoPointer<OXTExternalHandlerList> m_externals;

	// MW-2011-09-12: [[ MacScroll ]] The current y-scroll setting of the stack.
	int32_t m_scroll;
	
	// MW-2011-09-13: [[ Effects ]] The temporary snapshot of a rect of the
	//  window.
	OXTAutoCustomPointer<__OXTGImage, OXTGImageRelease> m_snapshot;
	
	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
    
    static OXTPropertyInfo kModeProperties[];
	static OXTObjectPropertyTable kModePropertyTable;
	
	// MW-2012-10-10: [[ IdCache ]]
	OXTStackIdCache *m_id_cache;
	
	// MW-2011-11-24: [[ UpdateScreen ]] If true, then updates to this stack should only
	//   be flushed at the next updateScreen point.
	bool m_defer_updates : 1;

	OXTRectangle old_rect ; 	// The rectangle of the stack before it was "fullscreened"
	
	static uint2 ibeam;

	//////////

	// Stack view properties
	bool m_view_fullscreen;
	OXTStackFullscreenMode m_view_fullscreenmode;

	// IM-2014-01-16: [[ StackScale ]] Store the requested stack rect here rather than reset
	// to the old_rect held by the stack
	OXTRectangle m_view_requested_stack_rect;
	OXTRectangle m_view_adjusted_stack_rect;
	OXTRectangle m_view_rect;
	// IM-2013-12-20: [[ ShowAll ]] The visible area of the stack
	OXTRectangle m_view_stack_visible_rect;

	// IM-2013-10-14: [[ FullscreenMode ]] Indicates whether the view needs to be redrawn
	bool m_view_need_redraw;
	
	// IM-2014-09-23: [[ Bug 13349 ]] Indicates whether the view window needs to be resized
	bool m_view_need_resize;

	// OXT-Beyond: Whether a script has set the stack's rect while it filled the screen
	bool m_view_rect_was_set;
	// OXT-Beyond: Whether the stack leaves full screen in the window that it has
	bool m_view_keeps_window;
	
	OXTGAffineTransform m_view_transform;

	// MW-2011-08-26: [[ TileCache ]] The stack's tilecache renderer - if any.
	OXTTileCacheRef m_view_tilecache;

	// IM-2013-10-14: [[ FullscreenMode ]] The tilecache layer ID of the view background
	uint32_t m_view_bg_layer_id;
	
	// MW-2011-08-19: [[ Redraw ]] The region of the view that needs to be
	//   drawn to the screen on the next update.
	OXTAutoCustomPointer<__OXTRegion, OXTRegionDestroy> m_view_update_region;
	
	// IM-2014-01-07: [[ StackScale ]] the drawing scale of the stack
	// IM-2014-01-16: [[ StackScale ]] Move stack scale factor to view abstraction
	OXTGFloat m_view_content_scale;

	// IM-2014-01-23: [[ HiDPI ]] The backing scale of the surface onto which this view is drawn
    
	OXTGFloat m_view_backing_scale;
    
	// MW-2014-03-12: [[ Bug 11914 ]] If this is true then the stack is an engine menu.
	bool m_is_menu : 1;
    
    // MW-2014-09-30: [[ ScriptOnlyStack ]] If true, the stack is a script-only-stack.
    bool m_is_script_only : 1;
    
    // BWM-2017-08-16: [[ Bug 17810 ]] Line endings for imported script-only-stack.
    OXTStringLineEndingStyle m_line_encoding_style : 3;
	
	bool m_is_ide_stack : 1;

	// OXT-Beyond: the stack's hyperTalkCompatible (see ishypertalkcompatible)
	bool m_hypertalk_compatible : 1;
	
	// IM-2014-05-27: [[ Bug 12321 ]] Indicate if we need to purge fonts when reopening the window
	bool m_purge_fonts;
    
    // MERG-2015-10-11: [[ DocumentFilename ]] The filename the stack represnts
    OXTAutoStringRef m_document_filename;
    
    virtual OXTPlatformControlType getcontroltype();
    virtual OXTPlatformControlPart getcontrolsubpart();

    OXTStackAttachment *m_attachments;
	
	// IM-2016-02-26: [[ Bug 16244 ]] Determines whether or not to show hidden objects.
	OXTStackObjectVisibility m_hidden_object_visibility;
    
public:
    
	Boolean menuwindow;

	OXTStack(void);
	OXTStack(const OXTStack &sref);
	// virtual functions from OXTObject
	virtual ~OXTStack();
	virtual Chunk_term gettype() const;
	virtual const char *gettypestring();

	virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }
    virtual const OXTObjectPropertyTable *getmodepropertytable(void) const { return &kModePropertyTable; }
	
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
	virtual Boolean mfocus(int2 x, int2 y);
	virtual void mfocustake(OXTControl *target);
	virtual void munfocus(void);
	virtual void mdrag(void);
	virtual Boolean mdown(uint2 which);
	virtual Boolean mup(uint2 which, bool p_release);
	virtual Boolean doubledown(uint2 which);
	virtual Boolean doubleup(uint2 which);
	virtual void timer(OXTNameRef mptr, OXTParameter *params);
	virtual void applyrect(const OXTRectangle &nrect);

    virtual void removereferences(void);
	// What close() does after its messages
	void finishclosing(void);
    Boolean dodel(void);
	virtual Boolean del(bool p_check_flag);
    virtual bool isdeletable(bool p_check_flag);
    
	virtual void paste(void);

	virtual OXTStackHandle getstack();
	virtual Exec_stat handle(Handler_type, OXTNameRef, OXTParameter *, OXTObject *pass_from);
	virtual void recompute();
	
    virtual void toolchanged(Tool p_new_tool);
	
	virtual void OnViewTransformChanged();
	
	virtual void OnAttach();
	virtual void OnDetach();
    
	// MW-2011-09-20: [[ Collision ]] Compute shape of stack.
	virtual bool lockshape(OXTObjectShape& r_shape);
	virtual void unlockshape(OXTObjectShape& shape);
	
	// IM-2015-02-23: [[ WidgetPopup ]] Return true if the contents of this stack are competely opaque.
	// By default, stacks are opaque.
	virtual bool isopaque(void) { return true; }
	
	// MW-2011-08-17: [[ Redraw ]] Render the stack into the given context 'dirty' is the
	//   hull of the clipping region.
    virtual void render(OXTContext *dc, const OXTRectangle& dirty);
	void render(OXTGContextRef p_context, const OXTRectangle &p_dirty);

	// MW-2012-02-14: [[ FontRefs ]] Recompute the font inheritence hierarchy.
	virtual bool recomputefonts(OXTFontRef parent_font, bool force);
	
	// IM-2016-02-26: [[ Bug 16244 ]] Return visibility of hidden objects - show, hide, or inherited from the showInvisibles that belongs to no stack.
	OXTStackObjectVisibility gethiddenobjectvisibility();
	void sethiddenobjectvisibility(OXTStackObjectVisibility p_visibility);

	// IM-2016-03-01: [[ Bug 16244 ]] Return true if invisible objects on this stack should be drawn.
	bool geteffectiveshowinvisibleobjects();
	
	//////////
	// view interface

	// MW-2011-09-10: [[ Redraw ]] Perform a redraw of the window's content to the given surface.
	// IM-2014-01-24: [[ HiDPI ]] Update region is given in surface coordinates.
	// (virtual: the surface of a window needs the class of the stack only)
	virtual void view_surface_redrawwindow(OXTStackSurface *surface, OXTGRegionRef region);

	// The platform's window asks for this: it is view_surface_redrawwindow, but for a
	// picture of a visual effect (OXTStackPaintedBy, stack-surface.h)
	void view_surface_paint(OXTStackSurface *surface, OXTGRegionRef region);
	
	//////////

	void view_init(void);
	void view_copy(const OXTStack &p_view);
	void view_destroy(void);

	// Get visible stack region
	OXTRectangle view_getstackviewport(void);
	// Set the visible stack region. Returns modified rect if constrained by fullscreen mode
	OXTRectangle view_setstackviewport(const OXTRectangle &p_viewport);

	// IM-2013-12-19: [[ ShowAll ]] Return the visible area of the view into which the stack will be rendered
	OXTRectangle view_getstackvisiblerect(void);

	// Return the visible stack region constrained by the fullscreen settings
	// IM-2014-02-13: [[ StackScale ]] Update to work with OXTGRectangles
	OXTGRectangle view_constrainstackviewport(const OXTGRectangle &p_viewport) const;
	
	// IM-2014-01-16: [[ StackScale ]] Ensure the view rect & transform are in sync with the configured view properties
	// (stack viewport, fullscreen mode, fullscreen, scale factor)
	void view_update_transform(bool p_ensure_onscreen = false);
	
	// IM-2014-01-16: [[ StackScale ]] Calculate the new view rect, transform, and adjusted stack rect for the given stack rect
	void view_calculate_viewports(const OXTRectangle &p_stack_rect, OXTRectangle &r_adjusted_stack_rect, OXTRectangle &r_view_rect, OXTGAffineTransform &r_transform) const;
	
	// Return the rect of the view in logical screen coords.
	OXTRectangle view_getrect(void) const;

	// Set view to fullscreen 
	void view_setfullscreen(bool p_fullscreen);
	// Return whether this view is fullscreen or not
	bool view_getfullscreen(void) const;

	// Set scaling mode when fullscreen
	void view_setfullscreenmode(OXTStackFullscreenMode p_mode);
	// Get the fullscreen scaling mode
	OXTStackFullscreenMode view_getfullscreenmode(void) const;

	// Request update of the given stack region
	void view_updatestack(OXTRegionRef p_region);
	// Redraw the given view rect
	void view_render(OXTGContextRef p_target, OXTRectangle p_rect);
	
	// Translate local stack coords to view space
	OXTPoint view_viewtostackloc(const OXTPoint &p_loc) const;

	// Return the stack -> view coordinates transform
	OXTGAffineTransform view_getviewtransform(void) const;
	
	// IM-2013-10-17: [[ FullscreenMode ]] Return the view -> root window transform
	OXTGAffineTransform view_getroottransform(void) const;
	
	//////////
	
	// IM-2013-10-03: [[ FullscreenMode ]] Move implementation of tilecache operations into stackview
	
	// MW-2011-11-23: [[ AccelRender ]] Set / get the accelerated rendering derived property.
	bool view_getacceleratedrendering(void);
	void view_setacceleratedrendering(bool value);
	
	// IM-2013-01-03: [[ FullscreenMode ]] Set / get the compositor type
	OXTTileCacheCompositorType view_getcompositortype(void);
	void view_setcompositortype(OXTTileCacheCompositorType p_type);
	// Gives the tile cache its compositor, now or when the stack comes onto the screen
	void view_setcompositor(OXTTileCacheCompositorType p_type);
	
	// IM-2013-01-03: [[ FullscreenMode ]] Set / get the compositor cache limit
	uint32_t view_getcompositorcachelimit(void);
	void view_setcompositorcachelimit(uint32_t p_limit);
	
	// IM-2013-01-03: [[ FullscreenMode ]] Set / get the compositor tile size
	uint32_t view_getcompositortilesize(void);
	void view_setcompositortilesize(uint32_t p_size);
	// IM-2013-01-03: [[ FullscreenMode ]] Check the validity of the tilesize (accepted tile sizes are powers of two between 16 & 256 pixels)
	bool view_isvalidcompositortilesize(uint32_t p_size);
	
	// MW-2011-08-26: [[ TileCache ]] Fetch the stack's tilecache.
	OXTTileCacheRef view_gettilecache(void) { return m_view_tilecache; }
	
	void view_updatetilecache(void);
	void view_deactivatetilecache(void);
	bool view_snapshottilecache(const OXTRectangle &p_stack_rect, OXTGImageRef &r_image);
	
	void view_flushtilecache(void);
	void view_activatetilecache(void);
	void view_compacttilecache(void);
	
	// IM-2014-01-24: [[ HiDPI ]] Update the tilecache viewport to match the view rect at the current backing scale
	void view_updatetilecacheviewport(void);
	
	// IM-2013-10-10: [[ FullscreenMode ]] Reconfigure view after window rect changes
	void view_configure(bool p_user);
	void view_configure_with_rect(bool p_user, const OXTRectangle& p_view_rect);
	
	// IM-2013-10-10: [[ FullscreenMode ]] Update the on-screen bounds of the view
	void view_setrect(const OXTRectangle &p_new_rect);
	// IM-2013-10-10: [[ FullscreenMode ]] Notify view of changes to its bounds
	void view_on_rect_changed(void);
	
	bool view_need_redraw(void) const { return m_view_need_redraw; }
	
	// IM-2013-10-14: [[ FullscreenMode ]] Mark the given view region as needing redrawn
	void view_dirty_rect(const OXTRectangle &p_rect);
	// IM-2013-10-14: [[ FullscreenMode ]] Request a redraw of the marked areas
	void view_updatewindow(void);
	// IM-2013-10-14: [[ FullscreenMode ]] Ensure the view content is up to date
	void view_apply_updates(void);
	
	// IM-2014-01-07: [[ StackScale ]] Get / Set the content scale of the stack
	// IM-2014-01-16: [[ StackScale ]] Move stack scale factor to view abstraction
	OXTGFloat view_get_content_scale() const;
	void view_set_content_scale(OXTGFloat p_scale);

	// IM_2014-01-24: [[ HiDPI ]] Return the view window rect in logical coords
	// OXT-Beyond: with the transform of the stack that belongs to it, which is
	// another one than the view's while a locked screen holds back a change
	OXTRectangle view_getwindowrect(OXTGAffineTransform& r_transform) const;

	// IM-2014-01-24: [[ HiDPI ]] Set the view window rect in logical coords
	void view_setgeom(const OXTRectangle &p_rect);
	
	// IM-2014-09-23: [[ Bug 13349 ]] Perform any deferred view window resizing needed
	void view_update_geometry(void);
	
	// IM-2014-01-24: [[ HiDPI ]] Return the scale factor from logical to pixel coords for the surface onto which the view is drawn
	OXTGFloat view_getbackingscale(void) const;

	// IM-2014-01-24: [[ HiDPI ]] Called to update the view's backing scale to match the target surface before drawing
	void view_setbackingscale(OXTGFloat p_scale);
	
	//////////
	
	// IM-2013-10-14: [[ FullscreenMode ]] Return the stack -> stack viewport coordinate transform (Currently only applies the stack vertical scroll)
	OXTGAffineTransform gettransform(void) const;
	// IM-2013-10-14: [[ FullscreenMode ]] Return the stack -> view coordinate transform
	OXTGAffineTransform getviewtransform(void) const;
	// IM-2013-10-14: [[ FullscreenMode ]] Return the stack -> device coordinate transform
	OXTGAffineTransform getdevicetransform(void) const;
	// IM-2013-10-17: [[ FullscreenMode ]] Return the stack -> root window transform
	OXTGAffineTransform getroottransform(void) const;
	
	// IM-2013-10-30: [[ FullscreenMode ]] Return the maximum horizontal / vertical scaling
	// factor of the stack -> device coordinate transform
	OXTGFloat getdevicescale(void) const;
	
	// IM-2013-12-20: [[ ShowAll ]] Return the visible area of the stack contents
	OXTRectangle getvisiblerect(void);
	
	//////////
	
	// IM-2013-10-08: [[ FullscreenMode ]] Ensure rect of resizable stacks is within min/max width & height
	OXTRectangle constrainstackrect(const OXTRectangle &p_rect) const;
	
    // IM-2012-05-15: [[ Effective Rect ]] get the rect of the window (including decorations)
    OXTRectangle getwindowrect() const;
	
	// IM-2013-10-08: [[ FullscreenMode ]] transform to / from stack & window coords, taking stack scroll into account
	OXTPoint stacktowindowloc(const OXTPoint &p_stackloc) const;
	OXTPoint windowtostackloc(const OXTPoint &p_windowloc) const;
	
	// IM-2013-10-09: [[ FullscreenMode ]] transform to / from stack & global coords, taking stack scroll into account
	OXTPoint stacktogloballoc(const OXTPoint &p_stackloc) const;
	OXTPoint globaltostackloc(const OXTPoint &p_globalloc) const;

	//////////
	
	// IM-2014-01-07: [[ StackScale ]] Return the card rect after scale adjustment
	OXTRectangle getcardrect() const;
	// IM-2014-01-07: [[ StackScale ]] Update the rect of the current card to fit the stack
	void updatecardsize();
    
	//////////
	
	void setgeom();
	
	//////////
	
    virtual OXTRectangle getrectangle(bool p_effective) const;
    
	void external_idle();
	void loadwindowshape();
	void setidlefunc(void (*newfunc)());
    // MW-2014-10-24: [[ Bug 13796 ]] Separate script setting from commandline from other cases.
	Boolean setscript_from_commandline(OXTStringRef newscript);
	void checkdestroy();
	IO_stat print(Print_mode mode, uint2 num, OXTCard *card,
	              const OXTRectangle *srect, const OXTRectangle *drect);
	void resize(uint2 oldw, uint2 oldh);
	void configure(Boolean user);
	void iconify();
	void uniconify();
	Window_mode getmode();
	Window_mode getrealmode()
	{
		return mode;
	}
	uint2 userlevel();
	Boolean hcaddress();
	Boolean hcstack();
	// OXT-Beyond: whether HyperCard's message rules apply to the stack's
	// objects: its hyperTalkCompatible, or its mainstack's
	bool ishypertalkcompatible(void);
	// OXT-Beyond: reads the hyperTalkCompatible the stack was saved with
	void loadhypertalkcompatible(void);
	
	virtual bool haspassword() { return false; }
	virtual bool iskeyed() { return true; }
	virtual void securescript(OXTObject *) { }
	virtual void unsecurescript(OXTObject *) { }
    // (False if there is no memory for it. Then there is nothing to stop)
    virtual bool startparsingscript(OXTObject*, OXTDataRef&);
    virtual void stopparsingscript(OXTObject*, OXTDataRef);
	
	Boolean islocked();
	Boolean isiconic();
	Boolean isediting();
	Tool gettool(OXTObject *optr) const;
	void setcursor(OXTCursorRef newcursor, Boolean force);
	OXTCursorRef getcursor();
	// (virtual: a script that ends asks for it with the class of the stack only)
	virtual void resetcursor(Boolean force);
	void clearcursor(void);
	void setibeam();
	void clearibeam();
	void extraopen(bool p_force);
	void extraclose(bool p_force);

	bool resolve_filename(OXTStringRef filename, OXTStringRef& r_resolved);
	
	// IM-2013-10-30: [[ FullscreenMode ]] Resolve the given path relative to the location of the stack file
    // - Will return a path regardless of whether or not the file exists.
    bool resolve_relative_path(OXTStringRef p_path, OXTStringRef& r_resolved);
    
    // PM-2015-01-26: [[ Bug 14435 ]] Make possible to set the filename using a relative path to the default folder
    bool resolve_relative_path_to_default_folder(OXTStringRef p_path, OXTStringRef &r_resolved);

    // MW-2008-10-28: [[ ParentScripts ]]
	// This method is used to resolve any
	// references in this stacks controls, or its substacks controls to
	// parent scripts. It is only invoked immediately after loading a stack.
	// MW-2009-01-28: [[ Inherited parentScripts ]]
	// This method returns false if there was not enough memory to complete the
	// resolution. In this case the state of the stack should be considered
	// 'undefined' and it should be deleted.
	bool resolveparentscripts(void);

	// MW-2011-08-09: [[ Groups ]] This method ensures that the 'shared' flag
	//   is set appropriately.
	void checksharedgroups(void);
	void checksharedgroups_slow(void);

	// Gives the text of fields the whole id of its card: a stack file has 31 bits of it
	void completetextids(void);

	Window getwindow();
	Window getparentwindow();
	Window getwindowalways();
	// What its title bar was last given
	OXTStringRef getwindowtitle(void) const { return *titlestring; }
	OXTStringRef getdocumentfilename(void) const { return *m_document_filename; }

	// What the system does for its window goes through this
	OXTStackWindow& getstackwindow(void) { return *m_window; }
	
	// IM-2014-07-23: [[ Bug 12930 ]] Set the stack whose window is parent to this stack
	void setparentstack(OXTStack *p_parent);
	OXTStack *getparentstack(void);

	uint2 getdecorations()
	{
		return decorations;
	}

	// OXT-Beyond: one of the IDE's own stacks (its _ideOverride is true)?
	// Never in a standalone, whose engine has no such property.
	bool isidestack(void) const
	{
		return m_is_ide_stack;
	}

	Boolean is_fullscreen (void)
	{
		return ( getextendedstate(ECS_FULLSCREEN) ) ;
	}

	Boolean takewindow(OXTStack *sptr);

	void kfocusset(OXTControl *target);
	OXTStack *clone();
	virtual size_t getsizeofcopy(size_t& x_largest);
	void compact();
	Boolean checkid(uint4 cardid, uint4 controlid);
	IO_stat saveas(const OXTStringRef, uint32_t p_version = UINT32_MAX);
	OXTStack *findname(Chunk_term type, OXTNameRef);
	void setmark();
	void clearmark();
	void setbackground(uint4 p_id);
	void clearbackground();
	void ungroup(OXTGroup *source);
	void startedit(OXTGroup *group);
	void stopedit();
	// For what changes, saves or copies the cards: when a handler of the last messages
	// begins it again, it ends once more, without messages
	void leaveedit();
	// Stops it when an object is about to go that it can't do without: the group, one
	// that it is in, its card, or the card that is shown again afterwards
	void stopeditof(OXTObject *p_object);
	void updatemenubar();
	
	// MW-2011-09-12: [[ MacScroll ]] The 'next' scroll setting (i.e. what it should be with
	//   current menubar and such).
	int32_t getnextscroll(bool p_ignore_opened);
	// MW-2011-09-12: [[ MacScroll ]] Return the current scroll setting of the stack.
	int32_t getscroll(void) const;
	// MW-2011-09-12: [[ MacScroll ]] Apply any necessary scroll setting, based on current
	//   menubar and editmenu settings.
	void applyscroll(void);
	// MW-2011-09-12: [[ MacScroll ]] Revert any necessary scroll settings that have
	//   been applied.
	void clearscroll(void);
	// MW-2011-11-30: [[ Bug 9887 ]] Refactored scroll syncing code into separate function
	//   to handle player's on the stack also.
	void syncscroll(void);
	
	void scrollintoview();
	void scrollmenu(int2 offset, Boolean draw);
	void clipmenu(OXTContext *context, OXTRectangle &crect);
	Boolean count(Chunk_term otype, Chunk_term ptype, OXTObject *, uint2 &num);
	void renumber(OXTCard *card, uint4 newnumber);
	OXTObject *getAV(Chunk_term etype, OXTStringRef, Chunk_term otype);
	OXTCard *getchild(Chunk_term etype, OXTStringRef p_expression, Chunk_term otype);
    OXTCard *getchildbyid(uinteger_t p_id);
    OXTCard *getchildbyname(OXTNameRef p_name);
    
	/* LEGACY */ OXTGroup *getbackground(Chunk_term etype, OXTStringRef, Chunk_term otype);
    
    OXTGroup *getbackgroundbyordinal(Chunk_term otype);
    OXTGroup *getbackgroundbyid(uinteger_t p_id);
    OXTGroup *getbackgroundbyname(OXTNameRef p_name);
	void addneed(OXTButton *bptr);
	void removeneed(OXTButton *bptr);
	void addmnemonic(OXTButton *button, KeySym p_key);
	void deletemnemonic(OXTButton *button);
	OXTButton *findmnemonic(KeySym p_key);
	void installaccels(OXTStack *stack);
	void removeaccels(OXTStack *stack);
	void setwindowname();
	
	// (virtual: a palette that comes back with the application needs the class of the stack only)
	virtual void openwindow(Boolean override);
	
	// (virtual: the list of the open stacks needs the class of the stack only)
	virtual void reopenwindow();
	void remakewindow();
	Exec_stat openrect(const OXTRectangle &rel, Window_mode wm, OXTStack *parentwindow,
	                   Window_position wpos,  Object_pos walign);
	// The parts of openrect
	Window_mode getmodetoopen(Window_mode p_mode);
	void bringtofront(void);
	void openas(Window_mode p_mode, OXTStack *&x_parent, Window_position p_position, Object_pos p_alignment);
	void placeforopening(const OXTRectangle& rel, OXTStack *parentptr, Window_position wpos, OXTRectangle& x_place);
	void placedrawer(const OXTRectangle& rel, OXTStack *parentptr);
	void placemenu(const OXTRectangle& rel, const OXTRectangle& p_place);
	void placepopup(const OXTRectangle& rel, Window_position wpos, OXTRectangle& r_place);
	void keepmenuonscreen(const OXTRectangle& rel, const OXTRectangle& p_place, const OXTRectangle& p_placed, const OXTRectangle& p_rect);
	void placecascadeonleft(const OXTRectangle& rel, const OXTRectangle& p_workarea);
	bool sendopenmessages(OXTCard *p_card, bool p_before);
	Exec_stat waitwhilemodal(void);

	bool getstackfiles(OXTStringRef& r_sf);
	// False when there is no memory for them: the stack keeps those that it had
	bool setstackfiles(OXTStringRef);
	void getstackfile(OXTStringRef p_name, OXTStringRef &r_name);
	void setfilename(OXTStringRef f);

	virtual IO_stat load(IO_handle stream, uint32_t version); /* Don't use this */
	virtual IO_stat load(IO_handle stream, uint32_t version, uint1 type);
	IO_stat load_stack(IO_handle stream, uint32_t version);
	IO_stat extendedload(OXTObjectInputStream& p_stream, uint32_t version, uint4 p_length);
	virtual IO_stat load_substacks(IO_handle stream, uint32_t version);
	
	virtual IO_stat save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version);
	IO_stat save_stack(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version);
	IO_stat extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version);

	OXTCard *getcardid(uint4 inid);
	OXTCard *findcardbyid(uint4 p_id);

	OXTControl *getcontrolid(Chunk_term type, uint4 inid, bool p_recurse = false);
	// The control that a card has a place for
	OXTControl *getcontrolofcard(OXTObject *p_card, uint4 p_id);
	OXTControl *getcontrolname(Chunk_term type, OXTNameRef);
	OXTObject *getAVid(Chunk_term type, uint4 inid);
    bool getAVname(Chunk_term type, OXTNameRef p_name, OXTObject*& r_object);
	Exec_stat setcard(OXTCard *card, Boolean recent, Boolean dynamic);
	OXTStack *findstackname_string(OXTStringRef name);
	OXTStack *findstackfile(OXTNameRef name);
	OXTStack *findstackname(OXTNameRef name);
	OXTStack *findsubstackname(OXTNameRef name);
	OXTStack *findstackid(uint4 fid);
	OXTStack *findsubstackid(uint4 fid);
	void translatecoords(OXTStack *dest, int2 &x, int2 &y);
	uint4 newid();
	// An id that is in use, whoever gave it: the new ones are higher
	void skipids(uint4 p_id)
	{
		if (p_id > obj_id)
			obj_id = p_id;
	}
	// The same for the ids of all that is in the stack
	void skipusedids();
	void appendaclip(OXTAudioClip *aptr);
	void removeaclip(OXTAudioClip *aptr);
	void appendvclip(OXTVideoClip *vptr);
	void removevclip(OXTVideoClip *vptr);
	void appendcontrol(OXTControl *cptr);
	void removecontrol(OXTControl *cptr);
	virtual void relayercontrol_remove(OXTControl *p_control);
	virtual void takecontrol(OXTControl *p_control);
	virtual bool dropcontrol(OXTControl *p_control);
	// The group that a control is in, if it is in one. The parent of a shared group
	// does not tell: it is the card that shows it, also when relayer has put it into
	// another group
	OXTGroup *getgroupwith(OXTControl *p_control);
	// Whether one of the cards names a group
	bool isoncards(OXTGroup *p_group);
	// Whether an object is this group, or in it at any depth
	bool isingroup(OXTObject *p_object, OXTObject *p_group);
	// Takes a shared group off all the cards, but for one that takes it off itself
	void removefromcards(OXTGroup *p_group, OXTCard *p_except = nullptr);
	// Does so with the shared groups that are in a group, also on a card that is not one
	// of the stack's any more
	void removecontentsfromcards(OXTGroup *p_group, OXTCard *p_other = nullptr);
	// The cards that a group is on know it by its id
	void resetidoncards(uint4 p_old_id, uint4 p_new_id);
	void appendcard(OXTCard *cptr);
	void removecard(OXTCard *cptr);
	OXTObject *getsubstackobjid(Chunk_term type, uint4 inid);
	OXTObject *getobjid(Chunk_term type, uint4 inid);
	OXTObject *getsubstackobjname(Chunk_term type, OXTNameRef);
	OXTObject *getobjname(Chunk_term type, OXTNameRef);
	void createmenu(OXTControl *nc, uint2 width, uint2 height);
	void menuset(uint2 button, uint2 defy);
	void menumup(uint2 which, OXTStringRef &r_string, uint2 &selline);
	void menukdown(OXTStringRef p_string, KeySym key, OXTStringRef &r_string, uint2 &selline);
	void findaccel(uint2 key, OXTStringRef &r_pick, bool &r_disabled);
	void raise();
	void enter();
	void flip(uint2 count);
	bool sort(OXTExecContext &ctxt, Sort_type dir, Sort_type form,
	               OXTExpression *by, Boolean marked);
	// False when there is no memory for them
	bool breakstring(OXTStringRef, OXTAutoStringRefArray& r_strings,
	                 Find_mode fmode);
	Boolean findone(OXTExecContext &ctxt, Find_mode mode, OXTAutoStringRefArray& strings,
	                OXTChunk *field, Boolean firstcard);
	void find(OXTExecContext &ctxt, Find_mode mode, OXTStringRef, OXTChunk *field);
	void markfind(OXTExecContext &ctxt, Find_mode mode, OXTStringRef,
	              OXTChunk *, Boolean mark);
    void mark(OXTExecContext& ctxt, OXTExpression *p_where, bool p_mark);
	// Its own, or those that all stacks have (OXTInterfaceLinkSettings)
	const Linkatts *getlinkatts();
	Boolean cantabort()
	{
		return (flags & F_CANT_ABORT) != 0;
	}
	OXTStringRef getfilename(void)
	{
		return *filename;
	}
	OXTStringRef gettitletext(void)
	{
		if (!OXTStringIsEmpty(*title))
			return *title;
		return OXTNameGetString(getname());
	}
	OXTControl *getcontrols()
	{
		return controls;
	}
	OXTAudioClip *getaudioclips(void) const { return aclips; }
	OXTVideoClip *getvideoclips(void) const { return vclips; }
	// OXT-Beyond: the card that is open when the stack is, also while the stack
	//   looks at another one (see m_own_card)
	OXTCard *getowncard(void) const { return m_own_card != nil ? m_own_card : curcard; }
	// Look at a card as if the stack was at it, without opening it
	void lookatcard(OXTCard *p_card);
	// Have the stack's own card be the current one again
	void stoplooking(void);
	OXTCard *getcurcard()
	{
		return curcard;
	}
	OXTCard *getcards()
	{
		return cards;
	}

	bool hasmenubar(void)
	{
		return !OXTNameIsEmpty(*_menubar);
	}
	OXTNameRef getmenubar(void)
	{
		return *_menubar;
	}

	// Whether a card is the one that is there only while a group is edited
	bool iscardofediting(OXTObject *p_card);
	OXTGroup *getediting(void)
	{
		return editing;
	}
	// (when the group that it edits is the templateGroup, and that is made new)
	void setediting(OXTGroup *p_group)
	{
		editing = p_group;
	}

	OXTStack *getsubstacks(void)
	{
		return substacks;
	}

	void effectrect(const OXTRectangle &drect, Boolean &abort);
	
	// IM-2014-07-09: [[ Bug 12225 ]] Find the stack by window ID
	OXTStack *findstackwindowid(uintptr_t p_win_id);
	
	// IM-2014-07-23: [[ Bug 12930 ]] Replace findchildstack method with iterating method
	bool foreachchildstack(OXTStackForEachCallback p_callback, void *p_context);
    
	bool foreachstack(OXTStackForEachCallback p_callback, void *p_context);
	
	void realize();
	bool createwindow();
	void destroywindow();
	
	// MW-2011-08-17: [[ Redraw ]] Mark the whole content area as needing redrawn.
	void dirtyall(void);
	// MW-2011-08-17: [[ Redraw ]] Mark a region of the content area as needing redrawn.
	void dirtyrect(const OXTRectangle& rect);
	// MW-2011-08-17: [[ Redraw ]] Mark the title as needing reset
	void dirtywindowname(void);

	// MW-2011-08-17: [[ Redraw ]] Cause any updates to be applied to the stack.
	void applyupdates(void);
	
	// MW-2011-09-10: [[ Redraw ]] Request an immediate update of the given region of the
	//   window. This is a platform-specific method which causes 'redrawwindow' to be
	//   invoked.
	void updatewindow(OXTRegionRef region);
	
	// MW-2012-08-06: [[ Fibers ]] Ensure the tilecache is updated to reflect the current
	//   frame.
	void updatetilecache(void);
	// MW-2013-01-08: Snapshot the contents of the tilecache (if any).
	bool snapshottilecache(OXTRectangle area, OXTGImageRef& r_image);
	// MW-2013-06-26: [[ Bug 10990 ]] Deactivate the tilecache.
    void deactivatetilecache(void);
    
	// MW-2011-09-08: [[ Redraw ]] Capture the contents of the given rect of the window
	//   into a temporary buffer. The buffer is ditched at the next update.
	void snapshotwindow(const OXTRectangle& rect);
	// MW-2011-10-01: [[ Redraw ]] Take the given pixmap as the window's own snapshot. Used
	//   to do 'go stack' with effect on mobile.
	void takewindowsnapshot(OXTStack *other);
	
	// MW-2012-10-10: [[ IdCache ]] Add and remove an object from the id cache.
	void cacheobjectbyid(OXTObject *object);
	void uncacheobjectbyid(OXTObject *object);
	OXTObject *findobjectbyid(uint32_t object);
	void freeobjectidcache(void);

	// MW-2013-11-07: [[ Bug 11393 ]] This returns true if the stack should use device-independent
	//   metrics.
	bool getuseideallayout(void);

    // MW-2014-09-30: [[ ScriptOnlyStack ]] Set the stack as a 'script stack'. The script for
    //   the stack is taken from ep.
    bool isscriptonly(void) const { return m_is_script_only; }
    // False when there is no memory for the script
    bool setasscriptonly(OXTStringRef p_script);
    
    // BWM-2017-08-16: [[ Bug 17810 ]] Get/set line endings for imported script-only-stack.
    OXTStringLineEndingStyle getlineencodingstyle(void) const
    {
        return m_line_encoding_style;
    }
    
    void setlineencodingstyle(OXTStringLineEndingStyle p_line_encoding_style)
    {
        m_line_encoding_style = p_line_encoding_style;
    }

	inline bool getextendedstate(uint4 flag) const
	{
		return (f_extended_state & flag) != 0;
	}
	
	inline void setextendedstate(bool value, uint4 flag)
	{
		if (value)
			f_extended_state |= flag;
		else
			f_extended_state &= ~flag;
	}

	bool changeextendedstate(bool setting, uint32_t mask);

	OXTExternalHandlerList *getexternalhandlers(void)
	{
		return *m_externals;
	}

	void purgefonts();
	
	bool ismetal(void)
	{
		return getflag(F_DECORATIONS) && (getdecorations() & WD_METAL) != 0;
	}
	
	OXTWindowShape *getwindowshape(void) const;

	void constrain(OXTPoint p_size, OXTPoint& r_out_size);
	
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
	OXTSysWindowHandle getrealwindow();
#endif

	bool cursoroverride ;

	void start_externals();
	void stop_externals();
    
    uint2 getminwidth() const { return minwidth; }
    uint2 getmaxwidth() const { return maxwidth; }
    uint2 getminheight() const { return minheight; }
    uint2 getmaxheight() const { return maxheight; }

	OXTStack *next()
	{
		return (OXTStack *)OXTDLlist::next();
	}
	OXTStack *prev()
	{
		return (OXTStack *)OXTDLlist::prev();
	}
	void totop(OXTStack *&list)
	{
		OXTDLlist::totop((OXTDLlist *&)list);
	}
	void insertto(OXTStack *&list)
	{
		OXTDLlist::insertto((OXTDLlist *&)list);
	}
	void appendto(OXTStack *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	void append(OXTStack *node)
	{
		OXTDLlist::append((OXTDLlist *)node);
	}
	void splitat(OXTStack *node)
	{
		OXTDLlist::splitat((OXTDLlist *)node) ;
	}
	OXTStack *remove(OXTStack *&list)
	{
		return (OXTStack *)OXTDLlist::remove((OXTDLlist *&)list);
	}
	
	OXTRectangle recttoroot(const OXTRectangle& orect);
	
	virtual void enablewindow(bool p_enable);
	bool haswindow(void) const;

    bool attach(void *ctxt, OXTStackAttachmentCallback callback);
    void detach(void *ctxt, OXTStackAttachmentCallback callback);
    void notifyattachments(OXTStackAttachmentEvent event);
    
    ////////// PROPERTY SUPPORT METHODS

	void SetDecoration(Properties which, bool setting);
	void GetGroupProps(OXTExecContext& ctxt, Properties which, OXTStringRef& r_props);
	void GetCardProps(OXTExecContext& ctxt, Properties which, OXTStringRef& r_props);
	void SetLinkAtt(OXTExecContext& ctxt, Properties which, OXTInterfaceNamedColor p_color);

	////////// PROPERTY ACCESSORS

	void GetFullscreen(OXTExecContext& ctxt, bool &r_flag);
	void SetFullscreen(OXTExecContext& ctxt, bool setting);
    void GetFullscreenMode(OXTExecContext& ctxt, intenum_t& r_mode);
    void SetFullscreenMode(OXTExecContext& ctxt, intenum_t p_mode);
    void GetScaleFactor(OXTExecContext& ctxt, double& r_scale);
    void SetScaleFactor(OXTExecContext& ctxt, double p_scale);
	virtual void SetName(OXTExecContext& ctxt, OXTStringRef p_name);
	virtual void SetId(OXTExecContext& ctxt, uinteger_t p_new_id);
	virtual void SetVisible(OXTExecContext& ctxt, uint32_t part, bool setting);
	void GetNumber(OXTExecContext& ctxt, uinteger_t& r_number);
	void GetLayer(OXTExecContext& ctxt, integer_t& r_layer);
	void GetFileName(OXTExecContext& ctxt, OXTStringRef& r_file_name);
	void SetFileName(OXTExecContext& ctxt, OXTStringRef p_file_name);
	void GetEffectiveFileName(OXTExecContext& ctxt, OXTStringRef& r_file_name);
	void GetSaveCompressed(OXTExecContext& ctxt, bool& r_setting);
	void SetSaveCompressed(OXTExecContext& ctxt, bool setting);
	void GetCantAbort(OXTExecContext& ctxt, bool& r_setting);
	void SetCantAbort(OXTExecContext& ctxt, bool setting);
	void GetCantDelete(OXTExecContext& ctxt, bool& r_setting);
	void SetCantDelete(OXTExecContext& ctxt, bool setting);
	void GetStyle(OXTExecContext& ctxt, intenum_t& r_style);
	void SetStyle(OXTExecContext& ctxt, intenum_t p_style);
	void GetCantModify(OXTExecContext& ctxt, bool& r_setting);
	void SetCantModify(OXTExecContext& ctxt, bool setting);
	void GetCantPeek(OXTExecContext& ctxt, bool& r_setting);
	void SetCantPeek(OXTExecContext& ctxt, bool setting);
	void GetDynamicPaths(OXTExecContext& ctxt, bool& r_setting);
	void SetDynamicPaths(OXTExecContext& ctxt, bool setting);
	void GetDestroyStack(OXTExecContext& ctxt, bool& r_setting);
	void SetDestroyStack(OXTExecContext& ctxt, bool setting);
	void GetDestroyWindow(OXTExecContext& ctxt, bool& r_setting);
	void SetDestroyWindow(OXTExecContext& ctxt, bool setting);
	void GetAlwaysBuffer(OXTExecContext& ctxt, bool& r_setting);
	void SetAlwaysBuffer(OXTExecContext& ctxt, bool setting);
	void GetLabel(OXTExecContext& ctxt, OXTStringRef& r_label);
	void SetLabel(OXTExecContext& ctxt, OXTStringRef p_label);
	void GetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef& r_label);
	void SetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef p_label);
	void GetCloseBox(OXTExecContext& ctxt, bool& r_setting);
	void SetCloseBox(OXTExecContext& ctxt, bool setting);
	void GetZoomBox(OXTExecContext& ctxt, bool& r_setting);
	void SetZoomBox(OXTExecContext& ctxt, bool setting);
	void GetDraggable(OXTExecContext& ctxt, bool& r_setting);
	void SetDraggable(OXTExecContext& ctxt, bool setting);
	void GetCollapseBox(OXTExecContext& ctxt, bool& r_setting);
	void SetCollapseBox(OXTExecContext& ctxt, bool setting);
	void GetLiveResizing(OXTExecContext& ctxt, bool& r_setting);
	void SetLiveResizing(OXTExecContext& ctxt, bool setting);
	void GetSystemWindow(OXTExecContext& ctxt, bool& r_setting);
	void SetSystemWindow(OXTExecContext& ctxt, bool setting);
	void GetMetal(OXTExecContext& ctxt, bool& r_setting);
	void SetMetal(OXTExecContext& ctxt, bool setting);
	void GetWindowShadow(OXTExecContext& ctxt, bool& r_setting);
	void SetWindowShadow(OXTExecContext& ctxt, bool setting);
	void GetResizable(OXTExecContext& ctxt, bool& r_setting);
	void SetResizable(OXTExecContext& ctxt, bool setting);
	void GetMinWidth(OXTExecContext& ctxt, uinteger_t& r_width);
	void SetMinWidth(OXTExecContext& ctxt, uinteger_t p_width);
	void GetMaxWidth(OXTExecContext& ctxt, uinteger_t& r_width);
	void SetMaxWidth(OXTExecContext& ctxt, uinteger_t p_width);
	void GetMinHeight(OXTExecContext& ctxt, uinteger_t& r_height);
	void SetMinHeight(OXTExecContext& ctxt, uinteger_t p_height);
	void GetMaxHeight(OXTExecContext& ctxt, uinteger_t& r_height);
	void SetMaxHeight(OXTExecContext& ctxt, uinteger_t p_height);
	void GetRecentNames(OXTExecContext& ctxt, OXTStringRef& r_names);
	void GetRecentCards(OXTExecContext& ctxt, OXTStringRef& r_cards);
	void GetIconic(OXTExecContext& ctxt, bool& r_setting);
	void SetIconic(OXTExecContext& ctxt, bool setting);
	void GetStartUpIconic(OXTExecContext& ctxt, bool& r_setting);
	void SetStartUpIconic(OXTExecContext& ctxt, bool setting);
	void GetIcon(OXTExecContext& ctxt, uinteger_t& r_id);
	void SetIcon(OXTExecContext& ctxt, uinteger_t p_id);
	void GetOwner(OXTExecContext& ctxt, OXTStringRef& r_owner);
	void GetMainStack(OXTExecContext& ctxt, OXTStringRef& r_main_stack);
	void SetMainStack(OXTExecContext& ctxt, OXTStringRef p_main_stack);
	void GetSubstacks(OXTExecContext& ctxt, OXTStringRef& r_substacks);
	void SetSubstacks(OXTExecContext& ctxt, OXTStringRef p_substacks);
	void GetBackgroundNames(OXTExecContext& ctxt, OXTStringRef& r_names);
	void GetBackgroundIds(OXTExecContext& ctxt, OXTStringRef& r_ids);
	void GetSharedGroupNames(OXTExecContext& ctxt, OXTStringRef& r_names);
	void GetSharedGroupIds(OXTExecContext& ctxt, OXTStringRef& r_ids);
    void GetCardIds(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_ids);
    void GetCardNames(OXTExecContext& ctxt, uindex_t& r_count, OXTStringRef*& r_names);
	void GetEditBackground(OXTExecContext& ctxt, bool& r_value);
	void SetEditBackground(OXTExecContext& ctxt, bool p_value);
	void GetExternals(OXTExecContext& ctxt, OXTStringRef& r_externals);
	void SetExternals(OXTExecContext& ctxt, OXTStringRef p_externals);
	void GetExternalCommands(OXTExecContext& ctxt, OXTStringRef& r_commands);
	void GetExternalFunctions(OXTExecContext& ctxt, OXTStringRef& r_functions);
	void GetExternalPackages(OXTExecContext& ctxt, OXTStringRef& r_externals);
	void GetMode(OXTExecContext& ctxt, integer_t& r_mode);
	void GetWmPlace(OXTExecContext& ctxt, bool& r_setting);
	void SetWmPlace(OXTExecContext& ctxt, bool setting);
	void GetWindowId(OXTExecContext& ctxt, uinteger_t& r_id);
	void GetPixmapId(OXTExecContext& ctxt, uinteger_t& r_id);
	void GetHcAddressing(OXTExecContext& ctxt, bool& r_setting);
	void SetHcAddressing(OXTExecContext& ctxt, bool setting);
	void GetHcStack(OXTExecContext& ctxt, bool& r_setting);
	void GetSize(OXTExecContext& ctxt, uinteger_t& r_size);
	void GetFreeSize(OXTExecContext& ctxt, uinteger_t& r_size);
	void GetLockScreen(OXTExecContext& ctxt, bool& r_locked);
	void SetLockScreen(OXTExecContext& ctxt, bool lock);
	void GetStackFiles(OXTExecContext& ctxt, OXTStringRef& r_files);
	void SetStackFiles(OXTExecContext& ctxt, OXTStringRef p_files);
	void GetMenuBar(OXTExecContext& ctxt, OXTStringRef& r_menubar);
	void SetMenuBar(OXTExecContext& ctxt, OXTStringRef p_menubar);
	void GetEditMenus(OXTExecContext& ctxt, bool& r_setting);
	void SetEditMenus(OXTExecContext& ctxt, bool setting);
	void GetVScroll(OXTExecContext& ctxt, integer_t& r_scroll);
	void GetCharset(OXTExecContext& ctxt, intenum_t& r_charset);
	void GetFormatForPrinting(OXTExecContext& ctxt, bool& r_setting);
	void SetFormatForPrinting(OXTExecContext& ctxt, bool setting);
	void GetLinkColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	void SetLinkColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color);
	void GetEffectiveLinkColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	void GetLinkHiliteColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	void SetLinkHiliteColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color);
	void GetEffectiveLinkHiliteColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	void GetLinkVisitedColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	void SetLinkVisitedColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color);
	void GetEffectiveLinkVisitedColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	void GetUnderlineLinks(OXTExecContext& ctxt, bool*& r_value);
	void SetUnderlineLinks(OXTExecContext& ctxt, bool* p_value);
	void GetEffectiveUnderlineLinks(OXTExecContext& ctxt, bool& r_value);
	void GetWindowShape(OXTExecContext& ctxt, uinteger_t& r_shape);
	void SetWindowShape(OXTExecContext& ctxt, uinteger_t p_shape);
	virtual void SetBlendLevel(OXTExecContext& ctxt, uinteger_t p_level);
	void GetScreen(OXTExecContext& ctxt, integer_t& r_screen);
	void GetCurrentCard(OXTExecContext& ctxt, OXTStringRef& r_card);
	void SetCurrentCard(OXTExecContext& ctxt, OXTStringRef p_card);
	void GetModifiedMark(OXTExecContext& ctxt, bool& r_setting);
	void SetModifiedMark(OXTExecContext& ctxt, bool setting);
	void GetAcceleratedRendering(OXTExecContext& ctxt, bool& r_value);
	void SetAcceleratedRendering(OXTExecContext& ctxt, bool p_value);
	void GetCompositorType(OXTExecContext& ctxt, intenum_t& r_type);
	void SetCompositorType(OXTExecContext& ctxt, intenum_t p_type);
	void GetDeferScreenUpdates(OXTExecContext& ctxt, bool& r_value);
	void SetDeferScreenUpdates(OXTExecContext& ctxt, bool p_value);
	void GetEffectiveDeferScreenUpdates(OXTExecContext& ctxt, bool& r_value);
    void SetDecorations(OXTExecContext& ctxt, const OXTInterfaceDecoration& p_value);
    void GetDecorations(OXTExecContext& ctxt, OXTInterfaceDecoration& r_value);
    
	void GetCompositorTileSize(OXTExecContext& ctxt, uinteger_t*& p_size);
	void SetCompositorTileSize(OXTExecContext& ctxt, uinteger_t* p_size);
	void GetCompositorCacheLimit(OXTExecContext& ctxt, uinteger_t*& p_size);
	void SetCompositorCacheLimit(OXTExecContext& ctxt, uinteger_t* p_size);

	void GetPassword(OXTExecContext& ctxt, OXTValueRef& r_value);
    void SetPassword(OXTExecContext &ctxt, OXTValueRef p_password);
    void GetKey(OXTExecContext& ctxt, OXTValueRef& r_value);
    void SetKey(OXTExecContext &ctxt, OXTValueRef p_password);
    
    // SN-2014-06-25: [[ IgnoreMouseEvents ]] Setter and getter added
    void SetIgnoreMouseEvents(OXTExecContext &ctxt, bool p_ignore);
    void GetIgnoreMouseEvents(OXTExecContext &ctxt, bool &r_ignored);

    // OXT-Beyond: the stack's hyperTalkCompatible
    void SetHyperTalkCompatible(OXTExecContext &ctxt, bool p_compatible);
    void GetHyperTalkCompatible(OXTExecContext &ctxt, bool &r_compatible);
    
    // MERG-2015-08-31: [[ ScriptOnly ]] Setter and getter added
    void GetScriptOnly(OXTExecContext &ctxt, bool &r_script_only);
    void SetScriptOnly(OXTExecContext &ctxt, bool p_script_only);
    
    // MERG-2015-10-11: [[ DocumentFilename ]] Add stack documentFilename property
    void GetDocumentFilename(OXTExecContext &ctxt, OXTStringRef& r_document_filename);
    void SetDocumentFilename(OXTExecContext &ctxt, OXTStringRef p_document_filename);
	
	// IM-2016-02-26: [[ Bug 16244 ]] Add stack showInvisibles property
	void GetShowInvisibleObjects(OXTExecContext &ctxt, bool *&r_show_invisibles);
	void SetShowInvisibleObjects(OXTExecContext &ctxt, bool *p_show_invisibles);
	void GetEffectiveShowInvisibleObjects(OXTExecContext &ctxt, bool &r_show_invisibles);
    
    void GetMinStackFileVersion(OXTExecContext &ctxt, OXTStringRef& r_stack_file_version);
    
    virtual void SetForePixel(OXTExecContext& ctxt, uinteger_t* pixel);
	virtual void SetBackPixel(OXTExecContext& ctxt, uinteger_t* pixel);
	virtual void SetHilitePixel(OXTExecContext& ctxt, uinteger_t* pixel);
	virtual void SetBorderPixel(OXTExecContext& ctxt, uinteger_t* pixel);
	virtual void SetTopPixel(OXTExecContext& ctxt, uinteger_t* pixel);
	virtual void SetBottomPixel(OXTExecContext& ctxt, uinteger_t* pixel);
	virtual void SetShadowPixel(OXTExecContext& ctxt, uinteger_t* pixel);
	virtual void SetFocusPixel(OXTExecContext& ctxt, uinteger_t* pixel);
	virtual void SetForeColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	virtual void SetBackColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	virtual void SetHiliteColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	virtual void SetBorderColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	virtual void SetTopColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	virtual void SetBottomColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	virtual void SetShadowColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	virtual void SetFocusColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	virtual void SetForePattern(OXTExecContext& ctxt, uinteger_t* pattern);
	virtual void SetBackPattern(OXTExecContext& ctxt, uinteger_t* pattern);
	virtual void SetHilitePattern(OXTExecContext& ctxt, uinteger_t* pattern);
	virtual void SetBorderPattern(OXTExecContext& ctxt, uinteger_t* pattern);
	virtual void SetTopPattern(OXTExecContext& ctxt, uinteger_t* pattern);
	virtual void SetBottomPattern(OXTExecContext& ctxt, uinteger_t* pattern);
	virtual void SetShadowPattern(OXTExecContext& ctxt, uinteger_t* pattern);
	virtual void SetFocusPattern(OXTExecContext& ctxt, uinteger_t* pattern);
    virtual void SetTextHeight(OXTExecContext& ctxt, uinteger_t* height);
    virtual void SetTextFont(OXTExecContext& ctxt, OXTStringRef font);
    virtual void SetTextSize(OXTExecContext& ctxt, uinteger_t* size);
    virtual void SetTextStyle(OXTExecContext& ctxt, const OXTInterfaceTextStyle& p_style);
    virtual void SetTheme(OXTExecContext& ctxt, intenum_t p_theme);
    
#ifdef MODE_DEVELOPMENT
    void GetReferringStack(OXTExecContext& ctxt, OXTStringRef& r_id);
    void GetUnplacedGroupIds(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_ids);
    void GetIdeOverride(OXTExecContext& ctxt, bool& r_value);
    void SetIdeOverride(OXTExecContext& ctxt, bool p_value);
#endif
    
private:
    /* Explicitly forbid use of the base class's load() method */
	using OXTObject::load;

	void loadexternals(void);
	void unloadexternals(void);

	void mode_load(void);
};
#endif
