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
   Seth Morrow (2026), Emily-Elizabeth Howard (2026) and
   Stam Kapetanakis (2026); its Git history and CHANGELOG.md say what
   changed. */

//
// Base class for all display objects
//
#ifndef	OBJECT_H
#define	OBJECT_H

#include "dllst.h"
#include "imagebitmap.h"
#include "objdefs.h"
#include "parsedef.h"
#include "platform.h"
#include "context.h"

#include "native-layer.h"
#include "objecthandle.h"
#include "objectscript.h"

#include <utility>

enum {
    MAC_SHADOW,
    MAC_THUMB_TOP,
    MAC_THUMB_BACK,
    MAC_THUMB_BOTTOM,
    MAC_THUMB_GRIP,
    MAC_THUMB_HILITE,
    MAC_DISABLED,
    MAC_NCOLORS
};

typedef bool (*OXTObjectListFontsCallback)(void *p_context, unsigned int p_index);
typedef bool (*OXTObjectResetFontsCallback)(void *p_context, unsigned int p_index, unsigned int p_new_index);

// IM-2015-02-12: [[ ScriptObjectProps ]] Add object visitor flags
// Descend recursively to the children of an object
#define kOXTObjectVisitorRecursive (1 << 0)

// Visit the children of an object before itself
#define kOXTObjectVisitorDepthFirst (1 << 1)

// Only visit children who are direct descendants of an object.
#define kOXTObjectVisitorHeirarchical (1 << 2)

typedef uint32_t OXTObjectVisitorOptions;

inline bool OXTObjectVisitorIsDepthFirst(OXTObjectVisitorOptions p_options)
{
	return (p_options & kOXTObjectVisitorDepthFirst) != 0;
}

inline bool OXTObjectVisitorIsDepthLast(OXTObjectVisitorOptions p_options)
{
	return !OXTObjectVisitorIsDepthFirst(p_options);
}

inline bool OXTObjectVisitorIsRecursive(OXTObjectVisitorOptions p_options)
{
	return (p_options & kOXTObjectVisitorRecursive) != 0;
}

inline bool OXTObjectVisitorIsHeirarchical(OXTObjectVisitorOptions p_options)
{
	return (p_options & kOXTObjectVisitorHeirarchical) != 0;
}

/* LEGACY - Set flags for visit styles to perform previously defined behaviour */
enum OXTVisitStyle
{
	VISIT_STYLE_DEPTH_FIRST = (kOXTObjectVisitorRecursive | kOXTObjectVisitorDepthFirst),
	VISIT_STYLE_DEPTH_LAST = (kOXTObjectVisitorRecursive)
};

enum OXTObjectIntersectType
{
	kOXTObjectIntersectBounds,
	kOXTObjectIntersectPixels,
	kOXTObjectIntersectPixelsWithEffects,
};

enum OXTObjectShapeType
{
	kOXTObjectShapeEmpty,
	kOXTObjectShapeRectangle,
	kOXTObjectShapeMask,
	kOXTObjectShapeComplex
};

enum OXTPropertyChangedMessageType 
{
	kOXTPropertyChangedMessageTypeNone = 0,
	kOXTPropertyChangedMessageTypePropertyChanged = 1 << 0,
	kOXTPropertyChangedMessageTypeResizeControlStarted = 1 << 1,
	kOXTPropertyChangedMessageTypeResizeControlEnded = 1 << 2,
	kOXTPropertyChangedMessageTypeGradientEditStarted = 1 << 3,
	kOXTPropertyChangedMessageTypeGradientEditEnded = 1 << 4
};

enum OXTInterfaceTheme
{
    kOXTInterfaceThemeEmpty = 0,         // Inherit the theme
    kOXTInterfaceThemeNative = 1,        // Native appearance
    kOXTInterfaceThemeLegacy = 2         // Backwards-compatibility theming
};

enum OXTInterfaceScriptStatus
{
    kOXTInterfaceScriptStatusCompiled,
    kOXTInterfaceScriptStatusUncompiled,
    kOXTInterfaceScriptStatusWarning,
    kOXTInterfaceScriptStatusError,
};


struct OXTObjectShape
{
	// The type of shape.
	OXTObjectShapeType type;
	// The bounds of the shape - this clips the content.
	OXTRectangle bounds;
	struct
	{
		// The rectangle of the shape's content (clipped to bounds).
		OXTRectangle rectangle;
		
		// The mask of the shape's content (clipped to bounds).
		struct
		{
			OXTPoint origin;
			OXTImageBitmap *bits;			
			// MM-2012-10-03: [[ ResIndependence ]] The scale of the mask. Used when computing intersect of images with a scale factor.
			OXTGFloat scale;
		} mask;
	};
};

struct OXTObjectRef
{
	OXTObject *object;
	uint4 part;
};

struct OXTObjectVisitor
{
	virtual ~OXTObjectVisitor(void);
	
	virtual bool OnObject(OXTObject *p_object);
	virtual bool OnControl(OXTControl *p_control);

	virtual bool OnStack(OXTStack *p_stack);
	virtual bool OnAudioClip(OXTAudioClip *p_audio_clip);
	virtual bool OnVideoClip(OXTVideoClip *p_video_clip);
	virtual bool OnCard(OXTCard *p_card);
	virtual bool OnGroup(OXTGroup *p_group);
	virtual bool OnField(OXTField *p_field);
	virtual bool OnButton(OXTButton *p_button);
	virtual bool OnImage(OXTImage *p_image);
	virtual bool OnScrollbar(OXTScrollbar *p_scrollbar);
	virtual bool OnPlayer(OXTPlayer *p_player);
    virtual bool OnGraphic(OXTGraphic *p_graphic);
    virtual bool OnEps(OXTEPS *p_eps);
	virtual bool OnParagraph(OXTParagraph *p_paragraph);
	virtual bool OnBlock(OXTBlock *p_block);
	virtual bool OnStyledText(OXTStyledText *p_styled_text);
    virtual bool OnWidget(OXTWidget *p_widget);
};

#define OBJECT_EXTRA_ARRAYPROPS		(1U << 0)
#define OBJECT_EXTRA_PARENTSCRIPT	(1U << 1)
#define OBJECT_EXTRA_BITMAPEFFECTS  (1U << 2)
#define OBJECT_EXTRA_LAYERMODE		(1U << 3)
// MW-2012-02-19: [[ SplitTextAttrs ]] If this flag is set, then there is a font-flags
//   byte in the extended data section.
#define OBJECT_EXTRA_FONTFLAGS		(1U << 4)
#define OBJECT_EXTRA_THEME_INFO     (1U << 5)       // "theme" and/or "themeClass" properties are present


// Mixin class for adding MC<...>Handle support to classes
template <class T>
class OXTMixinObjectHandle
{
public:

    // Returns a handle of the appropriate type
    typename OXTObjectProxy<T>::Handle GetHandle() const
    {
        return typename OXTObjectProxy<T>::Handle(GetProxy());
    }

    // Returns what the handles to the object share, for a handle to take
    OXTObjectProxy<T>* GetProxy() const
    {
        // Note: m_weak_proxy is in OXTObject therefore always refers to OXTObject
        // and casting is required when returning a non-nil handle.
        //
        // The casting here looks evil but is actually well-defined and safe.
        OXTObjectProxyBase* t_weak_proxy = static_cast<const T*>(this)->OXTObject::m_weak_proxy;
        OXTAssert(t_weak_proxy != nil);
        return static_cast<OXTObjectProxy<T>*>(t_weak_proxy);
    }
};

// MW-2012-02-17: [[ LogFonts ]] The font attrs struct for the object.
struct OXTObjectFontAttrs
{
	OXTNameRef name;
	uint2 style;
	uint2 size;
};

struct OXTPropertyInfo;
struct OXTObjectPropertyIndex;
struct OXTObjectPropertyTable
{
	OXTObjectPropertyTable *parent;
	uindex_t size;
	OXTPropertyInfo *table;
	// OXT-Beyond: where each property's entries are in the table, made by
	// OXTObjectLookupProperty the first time it is asked of the table. Every
	// table gives nil here: macOS builds refuse a table that leaves it out
	// (-Werror=missing-field-initializers).
	OXTObjectPropertyIndex *index;
};

struct OXTInterfaceNamedColor;
struct OXTInterfaceLayer;
struct OXTInterfaceShadow;
struct OXTInterfaceTextStyle;
struct OXTInterfaceTriState;
struct OXTExecValue;

struct OXTDeletedObjectPool;
class OXTAttachedMenu;
void OXTDeletedObjectsSetup(void);
void OXTDeletedObjectsDrainAll(void);
void OXTDeletedObjectsTeardown(void);
void OXTDeletedObjectsFreezePool(void);
void OXTDeletedObjectsThawPool(void);
void OXTDeletedObjectsEnterWait(bool p_dispatching);
void OXTDeletedObjectsLeaveWait(bool p_dispatching);
void OXTDeletedObjectsOnObjectCreated(OXTObject *object);
void OXTDeletedObjectsOnObjectDeleted(OXTObject *object);
void OXTDeletedObjectsOnObjectDestroyed(OXTObject *object);
void OXTDeletedObjectsOnObjectSuspendDeletion(OXTObject *object, void*& r_cookie);
// (With free_now, an object that was deleted meanwhile is freed after the statement
// that runs now, as it would be if its deletion had not been suspended. It stays in memory
// until the wait that all this is in ends, else: what has called goes on with it, often.
// In a handler that runs for long that can be never)
void OXTDeletedObjectsOnObjectResumeDeletion(OXTObject *object, void *cookie, bool free_now = false);
void OXTDeletedObjectsOnObjectNoLongerInUse(void);

void OXTDeletedObjectsDoDrain(void);

// OXT-Beyond: the WCAG's contrast of two colours, 1 to 21 (object.cpp)
double OXTObjectColorContrast(const OXTColor &p_a, const OXTColor &p_b);

struct OXTPatternInfo
{
	uint32_t id;
	OXTPatternRef pattern;
};

class OXTObject : 
  public OXTDLlist, 
  public OXTMixinObjectHandle<OXTObject>
{
protected:
	uint4 obj_id;
	OXTObjectHandle parent;
	OXTNewAutoNameRef _name;
	uint4 flags;
	OXTRectangle rect;
	OXTColor *colors;
	OXTStringRef *colornames;
	OXTPatternInfo *patterns;
	OXTObjectPropertySet *props;
	uint4 state;
	uint2 fontheight;
	uint2 dflags;
	uint2 ncolors;
	uint2 npatterns;
	uint2 altid;
	uint1 borderwidth;
	int1 shadowoffset;
	uint1 ink;
	uint1 extraflags;

	// Note: Although this is called blendlevel, it is actually '100 - the blendlevel'
	//   i.e. we store as 0 for trans, 100 for opaque.
	uint1 blendlevel;
	
	// MW-2012-02-16: [[ LogFonts ]] The logical font flags - whether the object's
	//   labels are unicode and what font attrs should be considered as set.
	uint1 m_font_flags;

	// MM-2012-09-05: [[ Property Listener ]]
	bool m_listening : 1;
	uint8_t m_properties_changed : 6;
	
	// MW-2012-10-10: [[ IdCache ]]
	bool m_in_id_cache : 1;
	
	// If this is true, then the object is currently suspended from deletion.
	bool m_deletion_is_suspended : 1;
	
	// OXT-Beyond: the menuUsesHiliteColor of a button or a group
	// (OXTButton::getmenuhilite)
	bool m_menu_uses_hilite_color : 1;
	
    // Whether to use legacy theming (or native-like theming)
    OXTInterfaceTheme m_theme;
    
    // Override the type of the control for theming purposes
    OXTPlatformControlType m_theme_type;
	
	OXTStringRef tooltip;
	
	OXTObjectScript m_script;

	// Pointer to the object's weak reference (if any).
	// [[ C++11 ]] The various compilers we support disagree about what this friend declaration should look like
#if defined(__clang__) || defined(_MSC_VER)
	template <class T> friend class OXTMixinObjectHandle;
#else
	template <class T> friend OXTObjectProxy<T>* OXTMixinObjectHandle<T>::GetProxy() const;
#endif
	mutable OXTObjectProxyBase* m_weak_proxy;

	// MW-2011-07-21: For now, make this a uint4 as imageSrc references can make
	//   it exceed 255 and wrap causing much much badness for the likes of rTree.
	uint32_t opened;

	// MW-2012-02-14: [[ FontRefs ]] The object's concrete font.
	OXTFontRef m_font;

	// MW-2012-02-16: [[ LogFonts ]] The object's logical font attrs.
	OXTObjectFontAttrs *m_font_attrs;
    
    OXTDeletedObjectPool *m_pool;

	static uint1 dashlist[2];
	static uint1 dotlist[2];
	static int1 dashoffset;
	static OXTRectangle selrect;
	static int2 startx;
	static int2 starty;
	static uint1 menudepth;

	// The menu that an object has while CS_MENU_ATTACHED is set in its state (attachedmenu.h)
	static OXTAttachedMenu *s_attached_menu;
	friend class OXTAttachedMenuStack;

	static OXTColor maccolors[MAC_NCOLORS];

	// MW-2012-02-17: [[ LogFonts ]] We store the last loaded font index for
	//   the object being serialized. This is because the fonttable comes
	//   after the stack's object struct.
	static uint2 s_last_font_index;

	// MW-2008-10-28: [[ ParentScripts ]] This boolean flag is set to true if
	//   at some point since it was last unset an object has been loaded that
	//   requires parentScript resolution.
	static bool s_loaded_parent_script_reference;

	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
	static OXTObjectPropertyTable kModePropertyTable;

	// The native layer associated with this object
	OXTNativeLayer* m_native_layer;
	
public:
    
	OXTObject();
	OXTObject(const OXTObject &oref);
	virtual ~OXTObject();
    
	virtual Chunk_term gettype() const;
	virtual const char *gettypestring();

	virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }
    virtual const OXTObjectPropertyTable *getmodepropertytable(void) const { return &kModePropertyTable; }
	
	virtual bool visit(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor *p_visitor);
    virtual bool visit_self(OXTObjectVisitor *p_visitor) = 0;
	virtual bool visit_children(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor *p_visitor);

	virtual IO_stat save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version);
	virtual IO_stat extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version);

	virtual IO_stat load(IO_handle stream, uint32_t version);
	virtual IO_stat extendedload(OXTObjectInputStream& p_stream, uint32_t version, uint4 p_length);

	// What an object brings along of others when it is written on its own (pickle): a card
	// has the groups and controls that are on it
	virtual IO_stat saveobjects(IO_handle stream, uint4 p_part, uint32_t p_version) { return IO_NORMAL; }
	virtual IO_stat loadobjects(IO_handle stream, uint32_t version) { return IO_NORMAL; }
	// OXT-Beyond: The flags of colors and patterns go that a damaged stack does
	//   not have, when the object's colors and patterns have been read
	void dropmissingcolors(void);
	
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
	virtual void munfocus();
	virtual void mdrag(void);
	virtual Boolean mdown(uint2 which);
	virtual Boolean mup(uint2 which, bool p_release);
	virtual Boolean doubledown(uint2 which);
	virtual Boolean doubleup(uint2 which);
	
	virtual void timer(OXTNameRef mptr, OXTParameter *params);
	virtual uint2 gettransient() const;
	virtual void applyrect(const OXTRectangle &nrect);
	void setrect(const OXTRectangle &p_rect);

	// MW-2011-11-23: [[ Array Chunk Props ]] Add 'effective' param to arrayprop access.
	virtual void select();
	virtual void deselect();
	// Takes the object off what it is on, after its delete message. True if it
	// did: then it is the caller's, for scheduledelete() or for an undo. False if
	// the object can't be deleted, or if a handler of the message has deleted it
	// already (isdeleted()).
	virtual Boolean del(bool p_check_flag);
	// How much memory a copy takes, with all that is in the object: no less than it does. The largest
	// block of it goes into x_largest, if that is less
	virtual size_t getsizeofcopy(size_t& x_largest);
	// Whether that is there. A copy is made in one go, and what makes it has no way to stop halfway.
	// So whoever makes one of an object that can be large looks at this first
	bool hasroomforcopy(void);
	virtual void paste(void);
	virtual void undo(Ustruct *us);
	virtual void freeundo(Ustruct *us);

    virtual void removereferences(void);
    
	// [[ C++11 ]] MSVC doesn't support typename here while other compilers require it
#ifdef _MSC_VER
	virtual OXTObjectProxy<OXTStack>::Handle getstack();
#else
	virtual typename OXTObjectProxy<OXTStack>::Handle getstack();
#endif

	// MW-2011-02-27: [[ Bug 9412 ]] If pass_from is non-nil it means the message is passing from that
    //   object and should continue to be passed if not handled. If it is nil, then the message should
    //   not be passed on.
	virtual Exec_stat handle(Handler_type, OXTNameRef, OXTParameter *, OXTObject *pass_from);
	virtual void closemenu(Boolean kfocus, Boolean disarm);
	virtual void recompute();
	
    // FG-2014-10-10: [[ Native Widgets ]] Informs the object that the selected tool has changed
    virtual void toolchanged(Tool p_new_tool);
    
    // FG-2014-10-14: [[ Native Widgets ]] Informs the object that its layer has changed
    virtual void layerchanged();
    
    // AL-2015-09-23: [[ Native Widgets ]] Informs the object that its visibility has changed
    virtual void visibilitychanged(bool p_visible);
	
	// IM-2015-12-11: [[ Native Widgets ]] Informs the object that its rect has changed
	virtual void geometrychanged(const OXTRectangle &p_rect);

	// IM-2016-01-19: [[ NativeWidgets ]] Informs the object that its visible area has changed.
	virtual void viewportgeometrychanged(const OXTRectangle &p_rect);
	
	// IM-2016-09-20: [[ Bug 16965 ]] Inform the object that the stack view transform has changed.
	virtual void OnViewTransformChanged();
	
	// IM-2015-12-16: [[ NativeWidgets ]] Informs the object that it has been opened.
	virtual void OnOpen();
	// IM-2015-12-16: [[ NativeWidgets ]] Informs the object that it will be closed.
	virtual void OnClose();
	
	// IM-2016-08-16: [[ Bug 18153 ]] Inform the object that the stack has been attached to the window
	virtual void OnAttach();
	
	// IM-2016-08-16: [[ Bug 18153 ]] Inform the object that the stack will be removed from the window
	virtual void OnDetach();
    
	// MW-2011-09-20: [[ Collision ]] Compute the shape of the object's mask.
	virtual bool lockshape(OXTObjectShape& r_shape);
	virtual void unlockshape(OXTObjectShape& shape);

	// MW-2012-02-14: [[ FontRefs ]] Remap any fonts this object uses as font related property has changed.
    // Set force to true to recompute even if it looks like nothing needs updated
	virtual bool recomputefonts(OXTFontRef parent_font, bool force = false);

	// MW-2012-02-14: [[ FontRefs ]] Returns the current concrete fontref of the object.
	OXTFontRef getfontref(void) const { return m_font; }

    
    // (ES_NOT_FOUND: a handler deleted the object and passed the message)
    Exec_stat sendgetprop(OXTExecContext& ctxt, OXTNameRef p_set_name, OXTNameRef p_prop_name, OXTValueRef& r_value);
    Exec_stat sendsetprop(OXTExecContext& ctxt, OXTNameRef set_name, OXTNameRef prop_name, OXTValueRef p_value);
    
    virtual bool getprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, OXTNameRef p_index, Boolean p_effective, OXTExecValue& r_value);
	virtual bool setprop(OXTExecContext& ctxt, uint32_t p_part_id, Properties p_which, OXTNameRef p_index, Boolean p_effective, OXTExecValue p_value);
	virtual bool getcustomprop(OXTExecContext& ctxt, OXTNameRef set_name, OXTNameRef prop_name, OXTProperListRef p_path, OXTExecValue& r_value);
	virtual bool setcustomprop(OXTExecContext& ctxt, OXTNameRef set_name, OXTNameRef prop_name, OXTProperListRef p_path, OXTExecValue p_value);
    
	// MW-2012-05-28: [[ Value Prop Accessors ]] These methods allow access to object props
	//   via direct types. Appropriate type coercion will be performed, with errors thrown as
	//   necessary.
	//   The methods return no value since they will 'Throw()' if an error occurs - check
	//   ctxt.HasError() on return to ensure things are okay.
	//   Note that these functions will clobber the ctxt's EP.
	void getboolprop(OXTExecContext& ctxt, uint32_t parid, Properties which, Boolean effective, bool& r_value);
	void getintprop(OXTExecContext& ctxt, uint32_t parid, Properties which, Boolean effective, integer_t& r_value);
	void getuintprop(OXTExecContext& ctxt, uint32_t parid, Properties which, Boolean effective, uinteger_t& r_value);
	void getstringprop(OXTExecContext& ctxt, uint32_t parid, Properties which, Boolean effective, OXTStringRef& r_value);
	void getvariantprop(OXTExecContext& ctxt, uint32_t parid, Properties which, Boolean effective, OXTValueRef& r_value);
    void getdataprop(OXTExecContext& ctxt, uint32_t parid, Properties which, Boolean effective, OXTDataRef& r_value);
	//
	void setboolprop(OXTExecContext& ctxt, uint32_t parid, Properties which, Boolean effective, bool r_value);
	void setdoubleprop(OXTExecContext& ctxt, uint32_t parid, Properties which, Boolean effective, double r_value);
	void setnumberprop(OXTExecContext& ctxt, uint32_t parid, Properties which, Boolean effective, OXTNumberRef r_value);
	void setstringprop(OXTExecContext& ctxt, uint32_t parid, Properties which, Boolean effective, OXTStringRef r_value);
	void setarrayprop(OXTExecContext& ctxt, uint32_t parid, Properties which, Boolean effective, OXTArrayRef r_value);
    void setvariantprop(OXTExecContext& ctxt, uint32_t parid, Properties which, Boolean effective, OXTValueRef r_value);
    void setdataprop(OXTExecContext& ctxt, uint32_t parid, Properties which, Boolean effective, OXTDataRef r_value);
    void setpointprop(OXTExecContext& ctxt, uint32_t parid, Properties which, Boolean effective, const OXTPoint& p_point);

	const OXTRectangle &getrect() const;
    virtual OXTRectangle getrectangle(bool p_effective) const;

	// MW-2012-06-08: [[ Relayer ]] Move a control within this container (if card or group) so that
	//   'source' is before 'target'.
	virtual void relayercontrol(OXTControl *source, OXTControl *target);
	virtual void relayercontrol_remove(OXTControl *control);
	virtual void relayercontrol_insert(OXTControl *control, OXTControl *target);

	// Put the object at another place among the controls of the card (the layer). False if it can't
	// go there, as nothing but a control can.
	virtual bool setlayer(OXTCard *p_card, uint2 p_layer);

	// What the parent of a control does when the control comes to it (OXTControl::attach) and when
	// it is deleted (OXTControl::del): a card, a group, or a stack, which has what is on no card.
	// dropcontrol is false if a handler of what this sends has deleted the control already
	virtual void takecontrol(OXTControl *p_control);
	virtual bool dropcontrol(OXTControl *p_control);

	// The object is about to get another id: what others keep for it by the number it has so far is
	// kept by the new one (the texts that the fields of a stack have for a card).
	virtual void idchanges(uint4 p_new_id);

	// Draw a card or a control into a picture of its own (snapshot()).
	virtual void drawsnapshot(OXTDC *dc, const OXTRectangle& p_rect);

	bool GetNativeView(void *&r_view);
	bool SetNativeView(void *p_view);
	
	// Gets the current native layer (if any) associated with this object
	OXTNativeLayer* getNativeLayer() const;
	
	// IM-2016-04-26: [[ WindowsPlayer ]] Retrieve the rect of the native view attached to the object.
	virtual OXTRectangle GetNativeViewRect(const OXTRectangle &p_object_rect);
	
	OXTNameRef getdefaultpropsetname(void);

    
	uint4 getid() const
	{
		return obj_id;
	}
	uint4 getaltid() const
	{
		return altid;
	}
	void setid(uint4 inid)
	{
		obj_id = inid;
	}

	// Returns true if the object has not been named.
	bool isunnamed(void) const
	{
		return OXTNameIsEmpty(getname());
	}

	// Returns the name of the object.
	OXTNameRef getname(void) const
	{
		return *_name;
	}

	// Tests to see if the object has the given name, interpreting unnamed as
	// the empty string.
	bool hasname(OXTNameRef p_other_name);

	// Set the object's name, interpreting the empty string as unnamed.
	void setname(OXTNameRef new_name);
	void setname_cstring(const char *p_new_name);

	uint32_t getopened() const
	{
		return opened;
	}
	bool getflag(uint4 flag) const
	{
		return (flags & flag) != 0;
	}
	bool getextraflag(uint4 flag) const
	{
		return (extraflags & flag) != 0;
	}
	uint4 getflags(void) const
	{
		return flags;
	}
	OXTStringRef _getscript(void)
	{
		return m_script . GetText();
	}
	OXTHandlerlist *gethandlers(void)
	{
		return m_script . GetHandlers();
	}

	uint32_t getopacity(void) { return blendlevel * 255 / 100; }
	uint1 getblendlevel(void) const { return blendlevel; }
	uint32_t getink(void) { return ink; }

	bool changeflag(bool setting, uint32_t mask);
	bool changestate(bool setting, uint32_t mask);

	void setflag(uint4 on, uint4 flag);
	void setextraflag(uint4 on, uint4 flag);

	bool getstate(uint4 flag) const
	{
		return (state & flag) != 0;
	}
	void setstate(Boolean on, uint4 newstate);

	Boolean isdisabled() const
	{
		return (flags & F_DISABLED) != 0;
	}

	Exec_stat setsprop(Properties which, OXTStringRef p_string);

	void help();

	Boolean getselected() const
	{
		return (state & CS_SELECTED) != 0;
	}

	bool isselectable(bool p_only_object = false) const;
	uint1 getborderwidth(void) {return borderwidth;}

	OXTObject *getparent() const
	{
        if (parent)
            return parent;
        else
            return NULL;
	}
	
	uint4 getscriptdepth() const
	{
		return m_script . GetRunning();
	}
	
	void lockforexecution(void)
	{
		m_script . Lock();
	}
	
	void unlockforexecution(void)
	{
		m_script . Unlock();
		
		// (A clip that has deleted the stack that it is in)
		if (isdeleted() && getscriptdepth() == 0)
			OXTDeletedObjectsOnObjectNoLongerInUse();
	}
	
	void setparent(OXTObject *newparent)
	{
		parent = newparent;
	}
	OXTCard *getcard(uint4 cid = 0);
	Window getw();

	// IMAGE OVERHAUL
	uint16_t getdashes(uint8_t *&r_dashlist, int8_t &r_dashoffset)
	{
		r_dashlist = dashlist;
		r_dashoffset = dashoffset;
		return 2;
	}
	// MW-2009-01-29: [[ Inherited parentScripts ]]
	// Returns the current parentScript attached to this stack. If there
	// is no parentScript, it returns NULL - note that this is an OXTParentScript,
	// not an OXTParentScriptUse.
	OXTParentScript *getparentscript(void) const;
    
    // Set the parentScript of the object at load time of it (used by the script
    // only stack loader).
    bool setparentscript_onload(uint32_t p_id, OXTNameRef p_stack);

	// MW-2009-01-28: [[ Inherited parentScripts ]]
	// This method returns false if there was not enough memory to complete the
	// resolution.
	virtual bool resolveparentscript(void);
	
	// MW-2009-02-02: [[ Improved image search ]]
	// This method searches for the image with the given id, taking into account
	// the containment and behavior hierarchy of this object.
	OXTImage *resolveimageid(uint4 image_id);
	OXTImage *resolveimagename(OXTStringRef name);
	
	// IM-2015-12-07: [[ ObjectVisibility ]]
	// Returns the visibility of the object. If effective is true then only returns true if the parent (and its parent, etc.) is also visible.
	bool isvisible(bool p_effective = true);
	
	// IM-2016-02-26: [[ Bug 16244 ]]
	// Returns whether to show this object when its 'visible' property is false
	bool showinvisible();
	
	Boolean resizeparent();
	// (OXT-Beyond: with past_patterns, as if neither the object nor its owners
	// had a pattern)
	Boolean getforecolor(uint2 di, Boolean reversed, Boolean hilite, OXTColor &c,
	                     OXTPatternRef &r_pattern, int2 &x, int2 &y, OXTContextType dc_type,
                         OXTObject *o, bool selected = false, bool past_patterns = false);
	// OXT-Beyond: the background and words of the list an option menu or a
	// combo box shows, where the usual colours could not be read (object.cpp)
	bool getmenulistcolors(OXTContextType dc_type, OXTColor &r_back, OXTColor &r_fore);
	// OXT-Beyond: the words of a field or button with no colour from its
	// own up to its stack, drawn black on a light background in the dark
	// appearance, as LiveCode Community drew them (object.cpp)
	void getlegacywords(uint2 p_di, OXTContextType p_type, OXTColor &x_words);
	bool getwordsbackcolor(OXTContextType p_type, OXTColor &r_back, bool *r_from_owner = nil, bool p_others = false);
	bool getbehindcolor(OXTContextType p_type, OXTColor &r_back, bool *r_from_owner = nil, bool p_others = false);
	// OXT-Beyond: black or white for words that could not be read in a
	// window that takes a colour from the stack that owns its own, on a Mac
	// (object.cpp)
	bool getreadablewords(uint2 p_di, OXTContextType p_type, const OXTColor *p_theme_words, OXTColor &r_words);
	OXTObject *getcolorsource(uint2 p_di, bool &r_from_owner);
	// OXT-Beyond: the parts of getforecolor (object.cpp)
	void getinsidecolor(OXTContextType p_type, bool p_selected, OXTColor &r_color);
	bool hasdarkcolor(Properties p_which);
	bool getthemecolor(Properties p_which, uint2 p_di, Boolean p_reversed, OXTContextType p_type, bool p_selected, OXTColor &r_color);
	Boolean getenginecolor(uint2 p_di, Boolean p_reversed, OXTContextType p_type, OXTColor &r_color, OXTPatternRef &r_pattern, int2 &x, int2 &y);
	void setforeground(OXTDC *dc, uint2 di, Boolean rev, Boolean hilite = False, bool selected = false);
	Boolean setcolor(uint2 index, const OXTString &eptr);
	Boolean setcolors(const OXTString &data);
	Boolean getcindex(uint2 di, uint2 &i);
	uint2 createcindex(uint2 di);
	void destroycindex(uint2 di, uint2 i);
	Boolean getpindex(uint2 di, uint2 &i);
	uint2 createpindex(uint2 di);
	void destroypindex(uint2 di, uint2 i);
	OXTColor *getcolors(void) {return colors;}
	void allowmessages(Boolean allow);

	// MW-2012-02-21: [[ FieldExport ]] This method returns the effective pixel
	//   value for the given color index.
	uint32_t getcoloraspixel(uint2 di);
	
	// MW-2012-02-17: [[ LogFonts ]] Method to set the font-attrs - used to
	//   set the dispatcher attrs and by the HC import code.
	void setfontattrs(OXTStringRef textfont, uint2 textsize, uint2 textstyle);

	// MW-2012-02-17: [[ LogFonts ]] Fetch the (effective) font attrs for the
	//   object.
	uint32_t getfontattsnew(OXTNameRef& fname, uint2& fsize, uint2& fstyle);
	//void getfontattsnew(OXTStringRef& fname, uint2& fsize, uint2& fstyle);

	// MW-2012-02-16: [[ LogFonts ]] Return the (effective) textHeight setting.
	uint2 gettextheight(void);
	// MW-2012-02-16: [[ LogFonts ]] Return the (effective) textSize setting.
	uint2 gettextsize(void);
	// MW-2012-02-16: [[ LogFonts ]] Return the (effective) textStyle setting.
	uint2 gettextstyle(void);

	// MW-2012-02-16: [[ LogFonts ]] Return whether the object's text is unicode.
	bool hasunicode(void) const { return (m_font_flags & FF_HAS_UNICODE) != 0; }

	// True if the script of this object has the handler (HH_CLOSE_CONTROL, say),
	// or that of its behavior or of one of the behavior's
	bool hashandler(uint32_t p_flag);
	// The same for its own script alone, as far as that has been compiled
	bool hasownhandler(uint32_t p_flag) const
	{
		return m_script . IsKnownToHear(p_flag);
	}
	// Sends p_message if it has. ES_NORMAL if not
	Exec_stat conditionalmessage(uint32_t p_flag, OXTNameRef p_message);
	
	// MW-2009-08-26: Refactored method for dispatch - used by externals API.
	// OXT-Beyond: p_change_default false leaves the default stack as it is,
	//   as a command's message does (HyperCard's doMenu, OXTLegacyExecDoMenu)
	Exec_stat dispatch(Handler_type type, OXTNameRef name, OXTParameter *params, bool p_change_default = true);

	Exec_stat message(OXTNameRef name, OXTParameter *p = NULL, Boolean changedefault = True, Boolean send = False, Boolean p_force = False);
	Exec_stat message_with_valueref_args(OXTNameRef name, OXTValueRef v1);
	Exec_stat message_with_valueref_args(OXTNameRef name, OXTValueRef v1, OXTValueRef v2);
    Exec_stat message_with_valueref_args(OXTNameRef name, OXTValueRef v1, OXTValueRef v2, OXTValueRef v3);
    Exec_stat message_with_valueref_args(OXTNameRef name, OXTValueRef v1, OXTValueRef v2, OXTValueRef v3, OXTValueRef v4);
	Exec_stat message_with_args(OXTNameRef name, int4 v1);
	Exec_stat message_with_args(OXTNameRef name, int4 v1, int4 v2);
	Exec_stat message_with_args(OXTNameRef name, int4 v1, int4 v2, int4 v3);
	Exec_stat message_with_args(OXTNameRef name, int4 v1, int4 v2, int4 v3, int4 v4);
	
	// OXTUncaughtErrorSendDialog
	void senderror();
	void sendmessage(Handler_type htype, OXTNameRef mess, Boolean handled);
	
	// New method for returning the various 'names' of an object. This should really
	// return an 'OXTValueRef' at some point, but as it stands that causes issues.
	bool names(Properties which, OXTValueRef& r_name);
    bool getnameproperty(Properties which, uint32_t p_part_id, OXTValueRef& r_name_val);
    
	// Compiles the script of this object if that was not done yet. False if there is
	// a mistake in it, which report tells (OXTObjectScript::Compile)
	bool parsescript(bool report)
	{
		return m_script . Compile(report);
	}
	void drawshadow(OXTDC *dc, const OXTRectangle &drect, int2 soffset);
	void draw3d(OXTDC *dc, const OXTRectangle &drect,
	            Etch style, uint2 bwidth);
	void draw3d(OXTDC *dc, const OXTRectangle32 &drect,
	            Etch style, uint2 bwidth);
	void drawborder(OXTDC *dc, const OXTRectangle &drect, uint2 bwidth);
	void positionrel(const OXTRectangle &dptr, Object_pos xpos, Object_pos ypos);
    void drawmarquee(OXTContext *p_context, const OXTRectangle &p_rect);
    
    // SN-2014-04-16 [[ Bug 12078 ]] Buttons and tooltip label are not drawn in the text direction
    void drawdirectionaltext(OXTDC *dc, int2 sx, int2 sy, OXTStringRef p_string, OXTFontRef font);

	// If r_parse_errors is given and the script doesn't parse, it receives
	// the parse errors, which are otherwise suppressed.
	Exec_stat domess(OXTStringRef sptr, OXTParameter *args = nil, bool p_ignore_errors = true, OXTStringRef *r_parse_errors = nil);
    
	void eval(OXTExecContext& ctxt, OXTStringRef p_script, OXTValueRef& r_value);
	// MERG 2013-9-13: [[ EditScriptChunk ]] Added at expression that's passed through as a second parameter to editScript
    void editscript(OXTStringRef p_at = nil);

	// Whether the stack is the menu of this object, open or not
	virtual bool hasmenu(OXTStack *p_stack);
	void alloccolors();

    bool handlesmessage(OXTNameRef p_message);
	bool hashandler(Handler_type p_type, OXTNameRef name)
	{
		return findhandler(p_type, name) != nullptr;
	}
	OXTHandler *findhandler(Handler_type p_type, OXTNameRef name)
	{
		return m_script . Find(p_type, name);
	}

	Exec_stat exechandler(OXTHandler *p_handler, OXTParameter *p_params);

	// MW-2008-10-28: [[ ParentScripts ]] This method executes the given handler
	//   in 'parent' execution context.
	// MW-2009-01-28: [[ Inherited parentScripts ]] The context parameter indicates
	//   which parentScript we are currently executing inside.
	Exec_stat execparenthandler(OXTHandler *p_handler, OXTParameter *p_params, OXTParentScriptUse *p_parentscript, OXTObject *p_parentscript_object);

	// MW-2009-01-29: [[ Bug ]] Cards and stack parentScripts don't work.
	// This method attempts to handle the given message in this object, invoking
	// parentScripts as appropriate.
	Exec_stat handleself(Handler_type type, OXTNameRef message, OXTParameter* parameters);

	// MW-2012-08-08: [[ BeforeAfter ]] Execute a handler in a parentscript of the given
	//   type.
	Exec_stat handleparent(Handler_type type, OXTNameRef message, OXTParameter* parameters);

	// IM-2013-07-24: [[ ResIndependence ]] Add scale factor to allow taking high-res snapshots
	// When there is no bitmap because it could not be made (too big, or out
	// of memory) rather than because the area is empty, r_failed is true.
	OXTImageBitmap *snapshot(const OXTRectangle *rect, const OXTPoint *size, OXTGFloat p_scale_factor, bool with_effects, bool *r_failed = nullptr);

	// MW-2011-09-20: [[ Collision ]] Check to see if the two objects touch (exactly).
	bool intersects(OXTObject *other, uint32_t threshold);
	
	// MW-2012-02-19: [[ SplitTextAttrs ]] Returns true if the object needs to save a
	//   font record. (Called by the font table visitor - so public).
	bool needtosavefontrecord(uint32_t p_version);

	// OXT-Beyond: Returns true if the font of the object is a unicode one in a
	//   stack file of the given version. In the formats before 7.0 that is what
	//   says that its texts are UTF-16, so objects with such texts look at them.
	//   The table of fonts is made before the objects are written, so both ask
	//   here: a flag that an object sets when it is written is too late.
	virtual bool savesasunicode(uint32_t p_version) { return hasunicode(); }

	// AL-2014-02-14: [[ UnicodeFileFormat ]] If 'include_legacy' is set then 2.7, 5.5 and 7.0 versions
	//   of the objects will be included.
	static OXTPickleContext *startpickling(bool include_legacy);
	static void continuepickling(OXTPickleContext *p_context, OXTObject *p_object, uint4 p_part);
	static void pickle(OXTObject *p_object, uint4 p_part, OXTDataRef& r_string);
	static void stoppickling(OXTPickleContext *p_context, OXTDataRef& r_string);
	static OXTObject *unpickle(OXTDataRef p_data, OXTStack *p_stack);
	
	// in DLList overrides
	OXTObject *next()
	{
		return (OXTObject *)OXTDLlist::next();
	}
	OXTObject *prev()
	{
		return (OXTObject *)OXTDLlist::prev();
	}
	void totop(OXTObject *&list)
	{
		OXTDLlist::totop((OXTDLlist *&)list);
	}
	void insertto(OXTObject *&list)
	{
		OXTDLlist::insertto((OXTDLlist *&)list);
	}
	void appendto(OXTObject *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	void append(OXTObject *node)
	{
		OXTDLlist::append((OXTDLlist *)node);
	}
	void splitat(OXTObject *node)
	{
		OXTDLlist::splitat((OXTDLlist *)node) ;
	}
	OXTObject *remove(OXTObject *&list)
	{
		return (OXTObject *)OXTDLlist::remove((OXTDLlist *&)list);
	}

	// MM-2012-09-05: [[ Property Listener ]]
	void listen(void)
	{
		m_listening = true;
	}
	
	void unlisten(void)
	{
		m_listening = false;
		m_properties_changed = kOXTPropertyChangedMessageTypeNone;
	}
	
	void signallisteners(Properties which);
	
	void signallistenerswithmessage(uint8_t p_message);

	// Whether any object that is listened to has changed since this was last asked
	static bool takeanypropertieschanged(void);
    
	uint8_t propertieschanged(void)
	{
		if (m_properties_changed != kOXTPropertyChangedMessageTypeNone)
		{
			uint8_t t_properties_changed;
			t_properties_changed = m_properties_changed;
			m_properties_changed = kOXTPropertyChangedMessageTypeNone;
			return t_properties_changed;
		}
		return kOXTPropertyChangedMessageTypeNone;
	}	

	virtual void scheduledelete(bool p_is_child = false);

    virtual bool isdeletable(bool p_check_flag);
    
    // MW-2012-10-10: [[ IdCache ]]
	void setinidcache(bool p_value)
	{
		m_in_id_cache = p_value;
	}
	
	bool getinidcache(void)
	{
		return m_in_id_cache;
    }

	// IM-2013-02-11 image change notification (used by button icons, field images, etc.)
	// returns true if the referenced image is still in use by this object
	virtual bool imagechanged(OXTImage *p_image, bool p_deleting)
	{
        return false;
    }
    
    void setisparentscript(bool p_value)
    {
        m_script . SetIsBehavior(p_value);
    }
    
    bool getisparentscript(void)
    {
        return m_script . IsBehavior();
    }
    
    OXTRectangle measuretext(OXTStringRef p_text, bool p_is_unicode);
    
    // Copy the font which should be used for this object. This will map/unmap
    // as appropriate.
    void copyfont(OXTFontRef& r_font);
    
	// IM-2016-07-06: [[ Bug 17690 ]] Return the minimum stack file version that can fully
	//   encode this object and its properties.
	virtual uint32_t getminimumstackfileversion(void);
	
	// IM-2016-07-06: [[ Bug 17690 ]] Returns the minimum stack file version of this object
	//   and any child objects.
	uint32_t geteffectiveminimumstackfileversion(void);
	
    // Currently non-functional: always returns false
    bool is_rtl() const { return false; }
    
    // AL-2015-06-30: [[ Bug 15556 ]] Refactored function to sync mouse focus
	void sync_mfocus(bool p_visiblility_changed, bool p_resize_parent);
    
    // This accessor is used by the widget event manager to trigger tooltip
    // display for widgets.
    OXTStringRef gettooltip(void) {return tooltip;}
    
    // Returns true if this object is an ancestor *control* of p_object
    //  in the parent chain.
    bool isancestorof(OXTObject *p_object);
    
    // Reinstate the weak proxy object (used after an object is deleted, but is
    // in the undo queue).
    void ensure_weak_proxy(void) { if (m_weak_proxy == nullptr) m_weak_proxy = new OXTObjectProxyBase(this); }
    
    ////////// PROPERTY SUPPORT METHODS

	void Redraw(void);

	bool GetPixel(OXTExecContext& ctxt, Properties which, bool effective, uinteger_t& r_pixel);
	void SetPixel(OXTExecContext& ctxt, Properties which, uinteger_t pixel);

	bool GetColor(OXTExecContext& ctxt, Properties which, bool effective, OXTInterfaceNamedColor& r_color, bool recursive = false);
	void SetColor(OXTExecContext& ctxt, int index, const OXTInterfaceNamedColor& p_color);
	bool GetColors(OXTExecContext& ctxt, bool effective, OXTStringRef& r_colors);

	bool GetPattern(OXTExecContext& ctxt, Properties which, bool effective, uint4*& r_pattern);
	void SetPattern(OXTExecContext& ctxt, uint2 p_new_pixmap, uint4* p_new_id);
	bool GetPatterns(OXTExecContext& ctxt, bool effective, OXTStringRef& r_patterns);

	void SetRectProp(OXTExecContext& ctxt, bool effective, OXTRectangle p_rect);
	void GetRectPoint(OXTExecContext& ctxt, bool effective, Properties which, OXTPoint &r_point);
	void SetRectPoint(OXTExecContext& ctxt, bool effective, Properties which, OXTPoint point);
	void GetRectValue(OXTExecContext& ctxt, bool effective, Properties which, integer_t& r_value);
	void SetRectValue(OXTExecContext& ctxt, bool effective, Properties which, integer_t value);

	bool TextPropertyMapFont();
	void TextPropertyUnmapFont(bool p_unmap);
	
    void GetCardIds(OXTExecContext& ctxt, OXTCard *p_cards, bool p_all, uint32_t p_id, uindex_t& r_count, uinteger_t*& r_ids);
    void GetCardNames(OXTExecContext& ctxt, OXTCard *p_cards, bool p_all, uint32_t p_id, uindex_t& r_count, OXTStringRef*& r_names);
    
    void DoGetProperties(OXTExecContext& ctxt, uint32_t part, bool p_effective, OXTArrayRef& r_props);
    
	////////// PROPERTY ACCESSORS
	
	void GetId(OXTExecContext& ctxt, uint32_t& r_id);
	virtual void SetId(OXTExecContext& ctxt, uint32_t id);
	void GetAbbrevId(OXTExecContext& ctxt, OXTStringRef& r_abbrev_id);
	void GetLongName(OXTExecContext& ctxt, uint32_t p_part_id, OXTStringRef& r_long_name);
	void GetLongId(OXTExecContext& ctxt, uint32_t p_part_id, OXTStringRef& r_long_id);
	void GetName(OXTExecContext& ctxt, OXTStringRef& r_name);
	virtual void SetName(OXTExecContext& ctxt, OXTStringRef name);
	void GetAbbrevName(OXTExecContext& ctxt, OXTStringRef& r_abbrev_name);
	void GetShortName(OXTExecContext& ctxt, OXTStringRef& r_short_name);
	
	void GetAltId(OXTExecContext& ctxt, uinteger_t& r_alt_id);
	void SetAltId(OXTExecContext& ctxt, uinteger_t alt_id);

	void GetLayer(OXTExecContext& ctxt, uint32_t part, OXTInterfaceLayer& r_layer);
	void SetLayer(OXTExecContext& ctxt, uint32_t part, const OXTInterfaceLayer& p_layer);

	void GetScript(OXTExecContext& ctxt, OXTStringRef& r_script);
	void SetScript(OXTExecContext& ctxt, OXTStringRef new_script);
	void GetParentScript(OXTExecContext& ctxt, OXTStringRef& r_p_script);
	void SetParentScript(OXTExecContext& ctxt, OXTStringRef new_parent_script);
	void GetNumber(OXTExecContext& ctxt, uint32_t part, uinteger_t& r_number);
	void GetEffectiveForePixel(OXTExecContext& ctxt, uinteger_t& r_pixel);
	void GetForePixel(OXTExecContext& ctxt, uinteger_t*& r_pixel);
	virtual void SetForePixel(OXTExecContext& ctxt, uinteger_t* pixel);
	void GetEffectiveBackPixel(OXTExecContext& ctxt, uinteger_t& r_pixel);
	void GetBackPixel(OXTExecContext& ctxt, uinteger_t*& r_pixel);
	virtual void SetBackPixel(OXTExecContext& ctxt, uinteger_t* pixel);
	void GetEffectiveHilitePixel(OXTExecContext& ctxt, uinteger_t& r_pixel);
	void GetHilitePixel(OXTExecContext& ctxt, uinteger_t*& r_pixel);
	virtual void SetHilitePixel(OXTExecContext& ctxt, uinteger_t* pixel);
	void GetEffectiveBorderPixel(OXTExecContext& ctxt, uinteger_t& r_pixel);
	void GetBorderPixel(OXTExecContext& ctxt, uinteger_t*& r_pixel);
	virtual void SetBorderPixel(OXTExecContext& ctxt, uinteger_t* pixel);
	void GetEffectiveTopPixel(OXTExecContext& ctxt, uinteger_t& r_pixel);
	void GetTopPixel(OXTExecContext& ctxt, uinteger_t*& r_pixel);
	virtual void SetTopPixel(OXTExecContext& ctxt, uinteger_t* pixel);
	void GetEffectiveBottomPixel(OXTExecContext& ctxt, uinteger_t& r_pixel);
	void GetBottomPixel(OXTExecContext& ctxt, uinteger_t*& r_pixel);
	virtual void SetBottomPixel(OXTExecContext& ctxt, uinteger_t* pixel);
	void GetEffectiveShadowPixel(OXTExecContext& ctxt, uinteger_t& r_pixel);
	void GetShadowPixel(OXTExecContext& ctxt, uinteger_t*& r_pixel);
	virtual void SetShadowPixel(OXTExecContext& ctxt, uinteger_t* pixel);
	void GetEffectiveFocusPixel(OXTExecContext& ctxt, uinteger_t& r_pixel);
	void GetFocusPixel(OXTExecContext& ctxt, uinteger_t*& r_pixel);
	virtual void SetFocusPixel(OXTExecContext& ctxt, uinteger_t* pixel);

	void GetPenBackColor(OXTExecContext& ctxt, OXTValueRef& r_value);
	void SetPenBackColor(OXTExecContext& ctxt, OXTValueRef r_value);
	void GetPenPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	void SetPenPattern(OXTExecContext& ctxt, uinteger_t* pattern);

	void GetForeColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	virtual void SetForeColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	void GetEffectiveForeColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	void GetBackColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	virtual void SetBackColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	void GetEffectiveBackColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	void GetHiliteColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	virtual void SetHiliteColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	void GetEffectiveHiliteColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	void GetBorderColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	virtual void SetBorderColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	void GetEffectiveBorderColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	void GetTopColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	virtual void SetTopColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	void GetEffectiveTopColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	void GetBottomColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	virtual void SetBottomColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	void GetEffectiveBottomColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	void GetShadowColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	virtual void SetShadowColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	void GetEffectiveShadowColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	void GetFocusColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	virtual void SetFocusColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	void GetEffectiveFocusColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);

	void GetColors(OXTExecContext& ctxt, OXTStringRef& r_colors);
	void SetColors(OXTExecContext& ctxt, OXTStringRef colors);
	void GetEffectiveColors(OXTExecContext& ctxt, OXTStringRef& r_colors);

	void GetForePattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	virtual void SetForePattern(OXTExecContext& ctxt, uinteger_t* pattern);
	void GetEffectiveForePattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	void GetBackPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	virtual void SetBackPattern(OXTExecContext& ctxt, uinteger_t* pattern);
	void GetEffectiveBackPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	void GetHilitePattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	virtual void SetHilitePattern(OXTExecContext& ctxt, uinteger_t* pattern);
	void GetEffectiveHilitePattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	void GetBorderPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	virtual void SetBorderPattern(OXTExecContext& ctxt, uinteger_t* pattern);
	void GetEffectiveBorderPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	void GetTopPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	virtual void SetTopPattern(OXTExecContext& ctxt, uinteger_t* pattern);
	void GetEffectiveTopPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	void GetBottomPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	virtual void SetBottomPattern(OXTExecContext& ctxt, uinteger_t* pattern);
	void GetEffectiveBottomPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	void GetShadowPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	virtual void SetShadowPattern(OXTExecContext& ctxt, uinteger_t* pattern);
	void GetEffectiveShadowPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	void GetFocusPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
	virtual void SetFocusPattern(OXTExecContext& ctxt, uinteger_t* pattern);
	void GetEffectiveFocusPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);

	void GetPatterns(OXTExecContext& ctxt, OXTStringRef& r_patterns);
	void SetPatterns(OXTExecContext& ctxt, OXTStringRef patterns);
	void GetEffectivePatterns(OXTExecContext& ctxt, OXTStringRef& r_patterns);

	void GetLockLocation(OXTExecContext& ctxt, bool& r_setting);
	virtual void SetLockLocation(OXTExecContext& ctxt, bool setting);

	void GetTextHeight(OXTExecContext& ctxt, uinteger_t*& r_height);
	virtual void SetTextHeight(OXTExecContext& ctxt, uinteger_t* height);
	void GetEffectiveTextHeight(OXTExecContext& ctxt, uinteger_t& r_height);
	void GetTextAlign(OXTExecContext& ctxt, intenum_t*& r_align);
	void SetTextAlign(OXTExecContext& ctxt, intenum_t* align);
	void GetEffectiveTextAlign(OXTExecContext& ctxt, intenum_t& r_align);
	void GetTextFont(OXTExecContext& ctxt, OXTStringRef& r_font);
	virtual void SetTextFont(OXTExecContext& ctxt, OXTStringRef font);
	void GetEffectiveTextFont(OXTExecContext& ctxt, OXTStringRef& r_font);
	void GetTextSize(OXTExecContext& ctxt, uinteger_t*& r_size);
	virtual void SetTextSize(OXTExecContext& ctxt, uinteger_t* size);
	void GetEffectiveTextSize(OXTExecContext& ctxt, uinteger_t& r_size);
	void GetTextStyle(OXTExecContext& ctxt, OXTInterfaceTextStyle& r_style);
	virtual void SetTextStyle(OXTExecContext& ctxt, const OXTInterfaceTextStyle& p_style);
	void GetEffectiveTextStyle(OXTExecContext& ctxt, OXTInterfaceTextStyle& r_style);

	void GetShowBorder(OXTExecContext& ctxt, bool& r_setting);
	virtual void SetShowBorder(OXTExecContext& ctxt, bool setting);
	void GetShowFocusBorder(OXTExecContext& ctxt, bool& r_setting);
	virtual void SetShowFocusBorder(OXTExecContext& ctxt, bool setting);

	void GetBorderWidth(OXTExecContext& ctxt, uinteger_t& r_width);
	virtual void SetBorderWidth(OXTExecContext& ctxt, uinteger_t width);
	void GetOpaque(OXTExecContext& ctxt, bool& r_setting);
	virtual void SetOpaque(OXTExecContext& ctxt, bool setting);
	void GetShadow(OXTExecContext& ctxt, OXTInterfaceShadow& r_shadow);
	virtual void SetShadow(OXTExecContext& ctxt, const OXTInterfaceShadow& p_shadow);
	void GetShadowOffset(OXTExecContext& ctxt, integer_t& r_offset);
	// (OXT-Beyond: virtual, as SetShadow is, for fields)
	virtual void SetShadowOffset(OXTExecContext& ctxt, integer_t offset);
	void Get3D(OXTExecContext& ctxt, bool& r_setting);
	virtual void Set3D(OXTExecContext& ctxt, bool setting);

	void GetVisible(OXTExecContext& ctxt, uint32_t part, bool& r_setting);
	virtual void SetVisible(OXTExecContext& ctxt, uint32_t part, bool setting);
    void GetEffectiveVisible(OXTExecContext& ctxt, uint32_t part, bool& r_setting);
	void GetInvisible(OXTExecContext& ctxt, uint32_t part, bool& r_setting);
	virtual void SetInvisible(OXTExecContext& ctxt, uint32_t part, bool setting);
    void GetEffectiveInvisible(OXTExecContext& ctxt, uint32_t part, bool& r_setting);
	void GetEnabled(OXTExecContext& ctxt, uint32_t part, bool& r_setting);
	virtual void SetEnabled(OXTExecContext& ctxt, uint32_t part, bool setting);
	void GetDisabled(OXTExecContext& ctxt, uint32_t part, bool& r_setting);
	virtual void SetDisabled(OXTExecContext& ctxt, uint32_t part, bool setting);
	void GetSelected(OXTExecContext& ctxt, bool& r_setting);
	void SetSelected(OXTExecContext& ctxt, bool setting);
	void GetTraversalOn(OXTExecContext& ctxt, bool& r_setting);
	void SetTraversalOn(OXTExecContext& ctxt, bool setting);

	void GetOwner(OXTExecContext& ctxt, OXTStringRef& r_owner);
	void GetShortOwner(OXTExecContext& ctxt, OXTStringRef& r_owner);
	void GetAbbrevOwner(OXTExecContext& ctxt, OXTStringRef& r_owner);
	void GetLongOwner(OXTExecContext& ctxt, uint32_t p_part_id, OXTStringRef& r_owner);

	void GetProperties(OXTExecContext& ctxt, uint32_t part, OXTArrayRef& r_props);
	void SetProperties(OXTExecContext& ctxt, uint32_t part, OXTArrayRef props);
    void GetEffectiveProperties(OXTExecContext& ctxt, uint32_t part, OXTArrayRef& r_props);
	void GetCustomPropertySet(OXTExecContext& ctxt, OXTStringRef& r_propset);
	void SetCustomPropertySet(OXTExecContext& ctxt, OXTStringRef propset);
	void GetCustomPropertySets(OXTExecContext& ctxt, uindex_t& r_count, OXTStringRef*& r_propsets);
	void SetCustomPropertySets(OXTExecContext& ctxt, uindex_t p_count, OXTStringRef* propsets);
    
	void GetInk(OXTExecContext& ctxt, intenum_t& r_ink);
	virtual void SetInk(OXTExecContext& ctxt, intenum_t ink);
	void GetCantSelect(OXTExecContext& ctxt, bool& r_setting);
	virtual void SetCantSelect(OXTExecContext& ctxt, bool setting);
	void GetEffectiveCantSelect(OXTExecContext& ctxt, bool& r_setting);
	void GetBlendLevel(OXTExecContext& ctxt, uinteger_t& r_level);
	virtual void SetBlendLevel(OXTExecContext& ctxt, uinteger_t level);

	void GetLocation(OXTExecContext& ctxt, OXTPoint& r_location);
	void SetLocation(OXTExecContext& ctxt, OXTPoint location);
	void GetEffectiveLocation(OXTExecContext& ctxt, OXTPoint& r_location);
	void SetEffectiveLocation(OXTExecContext& ctxt, OXTPoint location);

	void GetLeft(OXTExecContext& ctxt, integer_t& r_value);
	void SetLeft(OXTExecContext& ctxt, integer_t value);
	void GetEffectiveLeft(OXTExecContext& ctxt, integer_t& r_value);
	void SetEffectiveLeft(OXTExecContext& ctxt, integer_t value);
	void GetRight(OXTExecContext& ctxt, integer_t& r_value);
	void SetRight(OXTExecContext& ctxt, integer_t value);
	void GetEffectiveRight(OXTExecContext& ctxt, integer_t& r_value);
	void SetEffectiveRight(OXTExecContext& ctxt, integer_t value);
	void GetTop(OXTExecContext& ctxt, integer_t& r_value);
	void SetTop(OXTExecContext& ctxt, integer_t value);
	void GetEffectiveTop(OXTExecContext& ctxt, integer_t& r_value);
	void SetEffectiveTop(OXTExecContext& ctxt, integer_t value);
	void GetBottom(OXTExecContext& ctxt, integer_t& r_value);
	void SetBottom(OXTExecContext& ctxt, integer_t value);
	void GetEffectiveBottom(OXTExecContext& ctxt, integer_t& r_value);
	void SetEffectiveBottom(OXTExecContext& ctxt, integer_t value);

	void GetTopLeft(OXTExecContext& ctxt, OXTPoint& r_value);
	void SetTopLeft(OXTExecContext& ctxt, OXTPoint value);
	void GetEffectiveTopLeft(OXTExecContext& ctxt, OXTPoint& r_value);
	void SetEffectiveTopLeft(OXTExecContext& ctxt, OXTPoint value);
	void GetTopRight(OXTExecContext& ctxt, OXTPoint& r_value);
	void SetTopRight(OXTExecContext& ctxt, OXTPoint value);
	void GetEffectiveTopRight(OXTExecContext& ctxt, OXTPoint& r_value);
	void SetEffectiveTopRight(OXTExecContext& ctxt, OXTPoint value);
	void GetBottomLeft(OXTExecContext& ctxt, OXTPoint& r_value);
	void SetBottomLeft(OXTExecContext& ctxt, OXTPoint value);
	void GetEffectiveBottomLeft(OXTExecContext& ctxt, OXTPoint& r_value);
	void SetEffectiveBottomLeft(OXTExecContext& ctxt, OXTPoint value);
	void GetBottomRight(OXTExecContext& ctxt, OXTPoint& r_value);
	void SetBottomRight(OXTExecContext& ctxt, OXTPoint value);
	void GetEffectiveBottomRight(OXTExecContext& ctxt, OXTPoint& r_value);
	void SetEffectiveBottomRight(OXTExecContext& ctxt, OXTPoint value);

	void GetWidth(OXTExecContext& ctxt, uinteger_t& r_value);
	virtual void SetWidth(OXTExecContext& ctxt, uinteger_t value);
	void GetEffectiveWidth(OXTExecContext& ctxt, uinteger_t& r_value);
	virtual void SetEffectiveWidth(OXTExecContext& ctxt, uinteger_t value);
	void GetHeight(OXTExecContext& ctxt, uinteger_t& r_value);
	virtual void SetHeight(OXTExecContext& ctxt, uinteger_t value);
	void GetEffectiveHeight(OXTExecContext& ctxt, uinteger_t& r_value);
	virtual void SetEffectiveHeight(OXTExecContext& ctxt, uinteger_t value);

	void GetRectangle(OXTExecContext& ctxt, OXTRectangle& r_rect);
	virtual void SetRectangle(OXTExecContext& ctxt, OXTRectangle p_rect);
	void GetEffectiveRectangle(OXTExecContext& ctxt, OXTRectangle& r_rect);
	virtual void SetEffectiveRectangle(OXTExecContext& ctxt, OXTRectangle p_rect);

	void GetEncoding(OXTExecContext& ctxt, intenum_t& r_encoding);

    // OXT-Beyond: whether the current custom property set holds a property
    // of this name (objectpropsets.cpp)
    bool hascustomprop(OXTNameRef p_name);

    void GetCustomKeys(OXTExecContext& ctxt, OXTStringRef& r_string);
    void SetCustomKeys(OXTExecContext& ctxt, OXTStringRef p_string);
    void GetCustomProperties(OXTExecContext& ctxt, OXTValueRef &r_array);
    void SetCustomProperties(OXTExecContext& ctxt, OXTValueRef p_array);
    
    // OXT-Beyond: in the tables of the button and the group only
    void GetMenuUsesHiliteColor(OXTExecContext& ctxt, bool& r_value);
    void SetMenuUsesHiliteColor(OXTExecContext& ctxt, bool p_value);
    bool menuuseshilitecolor(void) const { return m_menu_uses_hilite_color; }
    
    void GetTheme(OXTExecContext& ctxt, intenum_t& r_theme);
    virtual void SetTheme(OXTExecContext& ctxt, intenum_t  p_theme);
    void GetEffectiveTheme(OXTExecContext& ctxt, intenum_t& r_theme);
    
    void GetThemeControlType(OXTExecContext& ctxt, intenum_t& r_type);
    void SetThemeControlType(OXTExecContext& ctxt, intenum_t  p_type);
    void GetEffectiveThemeControlType(OXTExecContext& ctxt, intenum_t& r_type);
    
    void GetScriptStatus(OXTExecContext& ctxt, intenum_t& r_status);
    
	////////// ARRAY PROPS
    
    void GetTextStyleElement(OXTExecContext& ctxt, OXTNameRef p_index, bool& r_element);
    void SetTextStyleElement(OXTExecContext& ctxt, OXTNameRef p_index, bool p_element);
    void GetCustomKeysElement(OXTExecContext& ctxt, OXTNameRef p_index, OXTStringRef& r_string);
    void GetCustomPropertiesElement(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef& r_array);
    void SetCustomKeysElement(OXTExecContext& ctxt, OXTNameRef p_index, OXTStringRef p_string);
    void SetCustomPropertiesElement(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef p_array);
    
    ////////// REFLECTIVE PROPS
    
    void GetRevAvailableHandlers(OXTExecContext& ctxt, uindex_t& r_count, OXTStringRef*& r_handlers);
    void GetEffectiveRevAvailableHandlers(OXTExecContext& ctxt, uindex_t& r_count, OXTStringRef*& r_handlers);
    void GetRevAvailableVariables(OXTExecContext& ctxt, OXTNameRef p_key, OXTStringRef& r_variables);
    void GetRevAvailableVariablesNonArray(OXTExecContext& ctxt, OXTStringRef& r_variables);
    void GetRevScriptDescription(OXTExecContext& ctxt, OXTValueRef& r_status);
    void GetEffectiveRevScriptDescription(OXTExecContext& ctxt, OXTValueRef& r_handlers);
    void GetRevBehaviorUses(OXTExecContext& ctxt, OXTArrayRef& r_objects);
    
//////////
			
    OXTRectangle measuretext(const OXTString& p_text, bool p_is_unicode);
    
    // Object pool instance variable manipulation
    OXTDeletedObjectPool *getdeletedobjectpool(void) const { return m_pool; }
    void setdeletedobjectpool(OXTDeletedObjectPool *pool) { m_pool = pool; }
	// True once a script has deleted the object. It stays in memory for a while
	// (OXTDeletedObjectsDrainPool), but it is nowhere any more, no message comes
	// to it, and there can be no handle to it.
	bool isdeleted(void) const { return m_weak_proxy == nullptr; }

	bool getdeletionissuspended(void) const { return m_deletion_is_suspended; }
	void setdeletionissuspended(bool value) { m_deletion_is_suspended = value; }

    // Because C++11 support is not universal amongst our supported platforms,
    // auto-conversion between MC???Handle types is not possible so there needs
    // to be an easy mechanism to get an object handle as a specific type.
    template <class T>
    typename OXTObjectProxy<T>::Handle GetHandleAs()
    {
        // Checked cast to the requested type
        T* t_object = OXTObjectCast<T> (this);
        return t_object->OXTMixinObjectHandle<T>::GetHandle();
    }

protected:
    IO_stat defaultextendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version);
	IO_stat defaultextendedload(OXTObjectInputStream& p_stream, uint32_t version, uint4 p_remaining);
	
	// MW-2013-12-05: [[ UnicodeFileFormat ]] These are the new propset pickle routines. If
	//   sfv < 7000 then the legacy ones are used; otherwise new ones are.
	IO_stat loadpropsets(IO_handle stream, uint32_t version);
	IO_stat savepropsets(IO_handle stream, uint32_t p_version);
	
	// MW-2012-02-16: [[ LogFonts ]] Load the font attrs with the given index.
	//   This method is protected as OXTStack needs to call it to resolve its
	//   font attrs after the font table loads.
	void loadfontattrs(uint2 index);
	
	void setscript(OXTStringRef p_script)
	{
		m_script . SetText(p_script);
	}
	void setscript_cstring(const char *script)
	{
		OXTAutoStringRef t_script;
		OXTMust(OXTStringCreateWithCString(script, &t_script));
		setscript(*t_script);
	}

    // FG-2014-11-11: [[ Better theming ]] Fetch the control type/state for theming purposes
    virtual OXTPlatformControlType getcontroltype();
    virtual OXTPlatformControlPart getcontrolsubpart();
    virtual OXTPlatformControlState getcontrolstate();
    bool getthemeselectorsforprop(Properties, OXTPlatformControlType&, OXTPlatformControlPart&, OXTPlatformControlState&, OXTPlatformThemeProperty&, OXTPlatformThemePropertyType&);
    
    // Returns the effective theme for this object
    OXTInterfaceTheme gettheme() const;
    
private:
	bool clonepropsets(OXTObjectPropertySet*& r_new_props) const;
	static void deletepropsets(OXTObjectPropertySet*& x_props);

	// Find the propset with the given name.
	bool findpropset(OXTNameRef name, bool p_empty_is_default, OXTObjectPropertySet*& r_set);
	// Find the propset with the given name, creating it if necessary.
	/* CAN FAIL */ bool ensurepropset(OXTNameRef name, bool p_empty_is_default, OXTObjectPropertySet*& r_set);
	
	// MW-2013-12-05: [[ UnicodeFileFormat ]] These are all the legacy propset pickle routines.
	//   If sfv >= 7000, then they are written out more directly.
	bool hasarraypropsets_legacy(void);
	bool measurearraypropsets_legacy(uint32_t& r_size);
	IO_stat loadpropsets_legacy(IO_handle stream);
	IO_stat savepropsets_legacy(IO_handle stream);
	IO_stat loadunnamedpropset_legacy(IO_handle stream);
	IO_stat saveunnamedpropset_legacy(IO_handle stream);
	IO_stat loadarraypropsets_legacy(OXTObjectInputStream& stream);
	IO_stat savearraypropsets_legacy(OXTObjectOutputStream& stream);

	// MW-2012-02-16: [[ LogFonts ]] Copy the font attrs from the other object.
	void copyfontattrs(const OXTObject& other);
	// MW-2012-02-16: [[ LogFonts ]] Clear the object's font attrs.
	void clearfontattrs(void);
	// MW-2012-02-17: [[ LogFonts ]] Fetch the index for the object's logical font.
	uint2 savefontattrs(uint32_t p_version);
	// MW-2012-02-16: [[ LogFonts ]] Set the font attrs to the given values.
	void setfontattrs(uint32_t which, OXTNameRef textfont, uint2 textsize, uint2 textstyle);

	// MW-2012-02-19: [[ SplitTextAttrs ]] Returns true if the object has any one of
	//   textFont/textSize/textStyle set.
	bool hasfontattrs(void) const;
	// MW-2012-02-19: [[ SplitTextAttrs ]] Returns true if the object needs to save
	//   the font-flags.
	bool needtosavefontflags(uint32_t p_version);
    // Returns false if hasfontattrs() or a theme or theming type is set
    bool inheritfont() const;

	// MW-2013-03-06: [[ Bug 10695 ]] New method used by resolveimage* - if name is nil, then id search.
	OXTImage *resolveimage(OXTStringRef name, uint4 image_id);

	// MW-2012-02-14: [[ FontRefs ]] Called by open/close to map/unmap the concrete font.
	// MW-2013-08-23: [[ MeasureText ]] Made private as external uses of them can be
	//   done via measuretext() in a safe way.
	bool mapfont(bool recursive = false);
	void unmapfont(void);

	friend class OXTObjectProxyBase;
	friend class OXTEncryptedStack;
};

class OXTObjectList : public OXTDLlist
{
protected:
	OXTObject *object;
	Boolean removed;
public:
	OXTObjectList(OXTObject *optr)
	{
		object = optr;
		removed = False;
	}
	OXTObject *getobject()
	{
		return object;
	}
	Boolean getremoved()
	{
		return removed;
	}
	void setremoved(Boolean r)
	{
		removed = r;
	}
	OXTObjectList *next()
	{
		return (OXTObjectList *)OXTDLlist::next();
	}
	OXTObjectList *prev()
	{
		return (OXTObjectList *)OXTDLlist::prev();
	}
	void insertto(OXTObjectList *&list)
	{
		OXTDLlist::insertto((OXTDLlist *&)list);
	}
	void appendto(OXTObjectList *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	OXTObjectList *remove(OXTObjectList *&list)
	{
		return (OXTObjectList *)OXTDLlist::remove((OXTDLlist *&)list);
	}
};


// Utility function for safe(-ish) casting from an OXTObject to a derived class
// without using RTTI.
template <typename T>
inline T* OXTObjectCast(OXTObject* p_object)
{
    if (p_object == nil)
        return nil;
    
    // Check that the object's type matches the (static) type of the desired
    // type. This will break horribly if the desired type has derived types...
    OXTAssert(p_object->gettype() == Chunk_term(T::kObjectType));
    return static_cast<T*> (p_object);
}

// Casting to an OXTObject* is always safe
template <>
inline OXTObject* OXTObjectCast<OXTObject>(OXTObject* p_object)
{
    return p_object;
}

/* Helper class for locking an object for execution during a block.
 * Always allocate this on the stack, e.g.:
 *
 *    {
 *        OXTObjectExecutionLock obj_lock {obj};
 *        // ... do stuff
 *    }
 *
 * OXT-Beyond: the object stays in memory for that long, also when it is
 * deleted meanwhile (OXTDeletedObjectIsInUse). A clip can be, with its stack,
 * by a handler of its own. No handle leads to it then, so this holds none: the
 * lock would never go.
 */
class OXTObjectExecutionLock
{
    OXTObject *m_object;
public:
    explicit OXTObjectExecutionLock(OXTObject* p_object) : m_object(p_object)
    {
        m_object->lockforexecution();
    }
    ~OXTObjectExecutionLock()
    {
        m_object->unlockforexecution();
    }
    OXTObjectExecutionLock(const OXTObjectExecutionLock&) = delete;
    OXTObjectExecutionLock& operator=(const OXTObjectExecutionLock&) = delete;
};

/* Object handle class that incorporates a part ID, allowing objects
 * to be disambiguated with respect to which card they are on.
 * Basically the same as an OXTObjectPtr except for weakly referencing
 * its target object. */
class OXTObjectPartHandle: public OXTObjectHandle
{
    /* TODO[C++11] uint32_t m_part_id = 0; */
    uint32_t m_part_id;
public:
    /* TODO[2017-04-27] These constructors should be constexpr */
    /* TODO[C++11] constexpr OXTObjectPartHandle() = default; */
    OXTObjectPartHandle() : OXTObjectHandle(), m_part_id(0) {}
    OXTObjectPartHandle(decltype(nullptr))
      : OXTObjectHandle(nullptr), m_part_id(0) {}

    /* TODO[C++11] OXTObjectPartHandle(const OXTObjectPartHandle&) = default; */
    OXTObjectPartHandle(const OXTObjectPartHandle& other)
      : OXTObjectHandle(other), m_part_id(other.m_part_id) {}
    /* TODO[C++11] OXTObjectPartHandle(OXTObjectPartHandle&& other) = deafult; */
    OXTObjectPartHandle(OXTObjectPartHandle&& other)
      : OXTObjectHandle(nullptr), m_part_id(0)
    {
        using std::swap;
        swap(*this, other);
    }

    OXTObjectPartHandle(OXTObject* p_object, uint32_t p_part_id = 0)
      : OXTObjectHandle(p_object), m_part_id(p_part_id) {}
    OXTObjectPartHandle(const OXTObjectPtr& p_ptr)
      : OXTObjectHandle(p_ptr.object), m_part_id(p_ptr.part_id) {}

    /* TODO[C++11] OXTObjectPartHandle& operator=(const OXTObjectPartHandle&) = default; */
    OXTObjectPartHandle& operator=(const OXTObjectPartHandle& other)
    {
        OXTObjectHandle::operator=(other);
        m_part_id = other.m_part_id;
        return *this;
    }
    /* TODO[C++11] OXTObjectPartHandle& operator=(OXTObjectPartHandle&&) = default; */
    OXTObjectPartHandle& operator=(OXTObjectPartHandle&& other)
    {
        OXTObjectHandle::operator=(std::move(other));
        m_part_id = other.m_part_id;
        return *this;
    }

    OXTObjectPartHandle& operator=(decltype(nullptr))
    {
        OXTObjectHandle::operator=(nullptr);
        m_part_id = 0;
        return *this;
    }
    OXTObjectPartHandle& operator=(const OXTObjectPtr& p_ptr)
    {
        OXTObjectHandle::operator=(p_ptr.object);
        m_part_id = p_ptr.part_id;
        return *this;
    }

    uint32_t getPart() const { return m_part_id; }
    OXTObjectPtr getObjectPtr() const
    {
        if (IsValid())
            return OXTObjectPtr(Get(), getPart());
        else
            return OXTObjectPtr(nullptr, 0);
    }

    friend void swap(OXTObjectPartHandle& x_left, OXTObjectPartHandle& x_right)
    {
        using std::swap;
        swap(x_left.m_part_id, x_right.m_part_id);
        swap(static_cast<OXTObjectHandle&>(x_left),
             static_cast<OXTObjectHandle&>(x_right));
    }
};

////////////////////////////////////////////////////////////////////////////////

// While there is one, its object stays in memory although a script may delete it
// (then isdeleted()), and so do the others that it is given to keep. For what
// goes on with an object after it has sent a message to another one: a message
// itself keeps its own object.
//
// An object that something keeps already is not kept twice, and the others are
// noted outside the stack of the engine: a handler that sends a message to
// itself takes no more of the recursionLimit for this than a pointer each time.
class OXTObjectKeeper
{
public:
	// What becomes of an object that is deleted while it is kept
	enum Deleted
	{
		// It stays in memory until the wait that all this is in ends, so that what has called
		// can go on with it
		kStays,

		// It is freed after the statement, as any other, and what its script has opened (a
		// socket) is closed. For the last that needs it, as the command that deletes it is. (In
		// a handler that runs for long the wait may never end, and there can be thousands)
		kIsFreed,
	};

	explicit OXTObjectKeeper(OXTObject *p_object, Deleted p_deleted = kStays)
		: m_kept(nullptr)
	{
		keep(p_object, p_deleted);
	}

	~OXTObjectKeeper(void);

	// One more object, until this keeper goes. (nullptr is none)
	void keep(OXTObject *p_object, Deleted p_deleted = kStays);

private:
	OXTObjectKeeper(const OXTObjectKeeper&);
	OXTObjectKeeper& operator=(const OXTObjectKeeper&);

	struct Kept
	{
		OXTObject *object;
		void *cookie;
		Deleted deleted;
		Kept *next;
	};

	Kept *m_kept;
};

// While there is one, its object is being deleted. A handler of a message about
// that can have the same object deleted once more: that deletion then goes on where
// the first one is, and does not send again what the first has sent. (It did, to
// the same handler, which deleted the object once more, and so on: up to the
// recursionLimit, and in the web engine, which reaches the browser's limit before
// that, up to its end.)
class OXTObjectDeletion
{
public:
	explicit OXTObjectDeletion(OXTObject *p_object);
	~OXTObjectDeletion(void);

	// Sends the object a message, unless a deletion that this one is in has.
	void message(OXTNameRef p_message);

	// Whether it is this deletion that takes the object from where it is. (A control
	// that is selected, or has the focus, gets one more message while it is taken away.
	// When its handler deletes the control, too, that comes too late.)
	bool takes(void);

	// The same question for what goes to others, like the messages to the groups
	// of a card. Always true for an object that is not being deleted.
	static bool sends(OXTObject *p_object, OXTNameRef p_message);

private:
	OXTObjectDeletion(const OXTObjectDeletion&);
	OXTObjectDeletion& operator=(const OXTObjectDeletion&);

	bool hassent(OXTNameRef p_message) const;

	enum { kMaxMessages = 4 };

	OXTObject *m_object;
	OXTNameRef m_sent[kMaxMessages];
	uindex_t m_count;
	bool m_takes;
	OXTObjectDeletion *m_outer;
	static OXTObjectDeletion *s_innermost;
};

// The same for what an object is on: its groups, its card and its stack. A
// message keeps these as well, as it was one of them that sent it, often, and
// that goes on after it.
class OXTOwnersKeeper : public OXTObjectKeeper
{
public:
	explicit OXTOwnersKeeper(OXTObject *p_object);
};

#endif
