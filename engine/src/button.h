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
   Seth Morrow (2026) and Mark Wieder (2026); its Git history and
   CHANGELOG.md say what changed. */

#ifndef	BUTTON_H
#define	BUTTON_H

#include "oxtcontrol.h"
#include "stack.h"
#include "oxttristate.h"

#define AQUA_FUDGE 8



#define needfocus() (OXTThemeGetLook() == LF_MOTIF && state & CS_KFOCUSED \
		     && (flags & F_SHOW_BORDER || !(flags & F_AUTO_ARM)) \
		     && !(extraflags & EF_NO_FOCUS_BORDER) \
                     && (getstyleint(flags) != F_MENU \
			 || menumode != WM_TOP_LEVEL))


#define standardbtn() ((IsMacEmulatedLF() || OXTThemeGetCurrent()!=NULL) && flags & F_3D \
		  && !(flags & F_AUTO_ARM) && flags & F_SHOW_BORDER \
		  && ((IsMacEmulatedLF() && getstyleint(flags) == F_STANDARD) || \
			  (OXTThemeGetCurrent() && OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_PUSHBUTTON) && \
			   getstyleint(flags) == F_STANDARD) || \
			  (OXTThemeGetCurrent() && OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_BEVELBUTTON) && \
			   getstyleint(flags) == F_RECTANGLE)) \
		   && !(flags & F_SHADOW) && flags & F_OPAQUE)

#define MENU_FLAGS (F_RECTANGLE | F_VISIBLE | F_SHOW_NAME \
		    | F_ALIGN_LEFT | F_3D | F_TRAVERSAL_ON \
		    | F_ARM_BORDER | F_OPAQUE | F_SHOW_HILITE)

#define MENU_ITEM_FLAGS (F_RECTANGLE | F_VISIBLE | F_SHOW_NAME \
			 | F_ALIGN_LEFT | F_3D | F_TRAVERSAL_ON \
			 | F_AUTO_ARM | F_ARM_BORDER | F_OPAQUE \
			 | F_SHARED_HILITE | F_SHOW_HILITE)

#define DIVIDER_FLAGS (F_RECTANGLE | F_VISIBLE | F_3D \
		       | F_SHOW_BORDER | F_DISABLED)


#define CHECK_SIZE 13
#define MOTIF_DEFAULT_WIDTH 4
#define WIN95_DEFAULT_WIDTH 1
#define MAX_CASCADE 5

// How often a default button ticks on a Mac, in milliseconds (OXTControl::tick)
#define THROB_RATE 80

#define MAX_SUBMENU_DEPTH 31
typedef struct
{
	OXTButton *parent;
	OXTButton *buttons;
	uint2 f;
	uint2 maxwidth;
	uint2 maxaccelwidth;
	// OXT-Beyond: whether an item of this (sub)menu has a mark (!c, !n,
	// !r, !u: OXTMenuItem::has_mark)
	bool marked;
}
sublist;

enum Current_icon {
    CI_ARMED,
    CI_DISABLED,
    CI_HILITED,
    CI_DEFAULT,
    CI_VISITED,
		CI_FILE_NICONS,
		CI_HOVER = CI_FILE_NICONS,
    CI_NICONS
};

typedef struct
{
	OXTImage *curicon;
	uint4 iconids[CI_NICONS];
}
iconlist;

struct OXTInterfaceButtonIcon;

#define MENUCONTROL_NONE 0
#define MENUCONTROL_ITEM 1
#define MENUCONTROL_SEPARATOR 2

// What the parts of OXTButton::draw and of OXTButton::drawtabs share (buttondraw.cpp)
struct OXTButtonDrawing;
struct OXTButtonLines;
struct OXTButtonTabs;

class OXTButtonMenuHandler
{
public:
	virtual bool OnMenuPick(OXTButton *p_button, OXTValueRef p_pick, OXTValueRef p_old_pick) = 0;
};

class ButtonMenuCallback;

typedef OXTObjectProxy<OXTButton>::Handle OXTButtonHandle;

class OXTButton : public OXTControl, public OXTMixinObjectHandle<OXTButton>
{
public:
    
    enum { kObjectType = CT_BUTTON };
    using OXTMixinObjectHandle<OXTButton>::GetHandle;
    
private:
    
	friend class OXTHcbutton;
	friend class OXTHcplte;
	OXTCdata *bdata;
	iconlist *icons;
	OXTAutoStringRef label;
	OXTNewAutoNameRef menuname;
	OXTAutoStringRef menustring;
	OXTField *entry;
	OXTStackHandle menu;
	OXTAutoStringRef acceltext;
	OXTAutoArrayRef tabs;
	OXTPlatformMenuRef m_system_menu;

	// The lines of the button's text, in tabs: one for each tab, or each line of its menu. Without
	// memory for them there are none, the script is told, and it returns false.
	bool splittabs(void);
	// The one with that number, which the array keeps, or nil if there is none. The first is 1
	OXTStringRef gettab(uindex_t p_number) const;

	uint2 menuhistory;
	uint2 menulines;
	uint2 accelkey;
	uint2 labelwidth;
	uint2 family;
	uint1 mymenudepth;
	uint1 menubutton;
	uint1 menumode;
	uint1 accelmods;
	uint1 mnemonic;
	uint1 menucontrol;
	uint1 menuobjectkeepers;
	// SN-2015-01-06: [[ Bug 14306 ]] The type of an enum is implementation-defined,
	// and forcing the size to 4 boils down to a 4-bit int, not a 4-byte int on Windows.
	// A 5-bit signed int is enough though to handle the 12 values of the OXTGravity enum.
	OXTGravity m_icon_gravity : 5;
	bool menuhasitemtags : 1;

	Boolean ishovering;
	static uint2 focusedtab;
	static uint2 mnemonicoffset;
	static OXTRectangle optionrect;
	static const Keynames button_keys[];
	static uint4 clicktime;
	static uint32_t scriptclick;
	static uint2 menubuttonheight;
	static Boolean starthilite;
	static uint2 starttab;
	static OXTImage *macrb;
	static OXTImage *macrbtrack;
	static OXTImage *macrbhilite;
	static OXTImage *macrbhilitetrack;

	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
    
	OXTButtonMenuHandler *m_menu_handler;
	
	class MenuObjectKeeper;
	
public:
    
	OXTButton();
	OXTButton(const OXTButton &bref);
	// virtual functions from OXTDLlist
	void removelink(OXTObject *optr);
	bool imagechanged(OXTImage *p_image, bool p_deleting);

	// virtual functions from OXTObject
	virtual ~OXTButton();
	virtual Chunk_term gettype() const;
	virtual const char *gettypestring();

	virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }

	virtual bool visit_self(OXTObjectVisitor *p_visitor);

	virtual void open();
	virtual void close();
	virtual void kfocus();
	virtual Boolean kfocusnext(Boolean top);
	virtual Boolean kfocusprev(Boolean bottom);
	virtual void kunfocus();
	virtual Boolean kdown(OXTStringRef p_string, KeySym key);
	virtual Boolean kup(OXTStringRef p_string, KeySym key);
	virtual Boolean mfocus(int2 x, int2 y);
	virtual void munfocus();
	virtual Boolean mdown(uint2 which);
	virtual Boolean mup(uint2 which, bool p_release);
	virtual Boolean doubledown(uint2 which);
	virtual Boolean doubleup(uint2 which);
#ifdef _MAC_DESKTOP
	virtual void timer(OXTNameRef mptr, OXTParameter *params);
#endif

	virtual uint2 gettransient() const;
	virtual void applyrect(const OXTRectangle &nrect);

	virtual void closemenu(Boolean kfocus, Boolean disarm);
	
	// MW-2011-09-20: [[ Collision ]] Compute shape of button - will use mask of icon if possible.
	virtual bool lockshape(OXTObjectShape& r_shape);
	virtual void unlockshape(OXTObjectShape& shape);

	// virtual functions from OXTControl
	virtual IO_stat save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version);
	virtual IO_stat extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version);
	virtual IO_stat load(IO_handle stream, uint32_t version);
	virtual IO_stat extendedload(OXTObjectInputStream& p_stream, uint32_t version, uint4 p_length);
	virtual bool savesasunicode(uint32_t p_version);

	virtual OXTControl *clone(Boolean attach, Object_pos p, bool invisible);
	virtual size_t getsizeofcopy(size_t& x_largest);
	virtual OXTControl *findnum(Chunk_term type, uint2 &num);
    virtual OXTControl *findname(Chunk_term type, OXTNameRef p_name);
	virtual Boolean count(Chunk_term type, OXTObject *stop, uint2 &num);
	virtual Boolean maskrect(const OXTRectangle &srect);
	virtual void installaccels(OXTStack *stack);
	virtual void removeaccels(OXTStack *stack);
	virtual OXTCdata *getdata(uint4 cardid, Boolean clone);
	virtual bool layer_computeunadorned(void);
	virtual void replacedata(OXTCdata *&data, uint4 newid);
	virtual void compactdata();
	virtual void resetfontindex(OXTStack *oldstack);
	virtual void getwidgetthemeinfo(OXTWidgetInfo &widgetinfo);
	
	// OXTButton functions
	// (virtual: the keys of the menus and a new menu bar need the class of the button only)
	virtual void activate(Boolean notify, KeySym p_key);
	void clearmnemonic();
	void setupmnemonic();
	OXTCdata *getbptr(uint4 cardid);
	uint2 getfamily();
	OXTTristate gethilite(uint4 parid);
	void setdefault(Boolean def);
	Boolean sethilite(uint4 parid, OXTTristate hilite);
	void resethilite(uint4 parid, OXTTristate hilite);

	// MW-2011-09-30: [[ Redraw ]] This function conditionally does a redraw all
	//   if flags means it might need to be.
	void mayberedrawall(void);

	bool gethovering(void)
	{
		return ishovering == True;
	}

	// OXT-Beyond: the colour of its own that a menu bar or a pop-up menu is
	// hilited in, and the words on it, where the theme draws the menus
	// (buttondraw.cpp)
	bool getmenuhilite(OXTColor &r_hilite, OXTColor &r_ink);

	int32_t getmenucontrol(void)
	{
		return menucontrol;
	}
	// MENUCONTROL_ITEM or MENUCONTROL_SEPARATOR, in a menu that the engine draws
	void setmenucontrol(uint1 p_control)
	{
		menucontrol = p_control;
	}

	OXTField *getentry()
	{
		return entry;
	}
	
	OXTStringRef getlabeltext();

	OXTStringRef getmenustring()
	{
		return *menustring;
	}
	uint1 getmenumode()
	{
		return menumode;
	}
	void setmenumode(uint1 newmode)
	{
		menumode = newmode;
	}
	bool getmenuhastags()
	{
		return menuhasitemtags;
	}
	void setmenuhasitemtags(bool p_hastags)
	{
		menuhasitemtags = p_hastags;
	}
    OXTStack *getmenu();
	virtual bool hasmenu(OXTStack *p_stack);
    
    uint2 getaccelkey()
	{
		return accelkey;
	}
	uint1 getaccelmods()
	{
		return accelmods;
	}
	void getentrytext();
	void createentry();
	void deleteentry();
	void makemenu(sublist *bstack, int2 &stackdepth, uint2 menuflags, uint2 parentmenuflags, OXTFontRef fontref);
	
	// MW-2011-02-08: [[ Bug 9384 ]] If 'just for accel' is true, then findmenu won't create
	//   a Mac menu as its assumed its not needed.
	virtual Boolean findmenu(bool p_just_for_accel = false);
	
	void setmenuhandler(OXTButtonMenuHandler *p_handler);
	Exec_stat handlemenupick(OXTValueRef p_pick, OXTValueRef p_old_pick);
	
	void openmenu(Boolean grab);
	void freemenu(Boolean force);
	OXTRange getmenurange();
    // 2019-11-08 MDW [[ bugfix_195 ]] add second argument to report original and new selections
	void docascade(OXTStringRef t_pick, OXTStringRef t_orig);
	void setupmenu();
	
	bool menuisopen();

	// Whether the menu that the button opened is there still. A handler of what is sent meanwhile
	// may close it (with the card or the stack of the button) or delete the button.
	bool showsmenu(void) const;
	
	bool selectedchunk(OXTStringRef& r_string);
	bool selectedline(OXTStringRef& r_string);
	bool selectedtext(OXTStringRef& r_string);
	bool resetlabel();
	void reseticon();
	void radio();
	void setmenuhistory(int2 newline);
	void setmenuhistoryprop(int2 newline);
	uint2 getmousetab(int2 &curx);
	void allocicons();
	bool tabselectonmouseup();
	static bool isquickclick(void);
	// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
	virtual void draw(OXTDC *dc, const OXTRectangle &dirty, bool p_isolated, bool p_sprite);
	// The parts of draw
	void drawbutton(OXTDC *dc, OXTButtonDrawing& d);
	bool drawthemedmenu(OXTDC *dc, OXTButtonDrawing& d);
	void drawbackground(OXTDC *dc, const OXTButtonDrawing& d);
	void drawdefault(OXTDC *dc, const OXTRectangle& p_rect);
	void drawstyle(OXTDC *dc, OXTButtonDrawing& d);
	void draw3dborder(OXTDC *dc, OXTButtonDrawing& d);
	bool setlabelcolor(OXTDC *dc, const OXTButtonDrawing& d);
	bool drawiconwithgravity(OXTDC *dc);
	bool drawname(OXTDC *dc, OXTButtonDrawing& d, OXTStringRef p_label);
	void placename(const OXTButtonDrawing& d, OXTButtonLines& n);
	void placeicon(OXTButtonDrawing& d, OXTButtonLines& n);
	void placeline(const OXTButtonDrawing& d, OXTButtonLines& n, bool p_is_first);
#if defined(_MACOSX)
	bool haswhitelabel(const OXTButtonDrawing& d);
#endif
	void drawnamefocus(OXTDC *dc, OXTRectangle trect);
	void drawlabel(OXTDC *dc, int2 sx, int sy, uint2 t, const OXTRectangle &srect, OXTStringRef p_label, uint2 fstyle, uindex_t p_mnemonic);
	void drawcheck(OXTDC *dc, OXTRectangle &srect, Boolean white);
	void drawradio(OXTDC *dc, OXTRectangle &srect, Boolean white);
	void drawoption(OXTDC *dc, OXTRectangle &srect, OXTRectangle& r_content_rect);
	void drawpulldown(OXTDC *dc, OXTRectangle &srect);
	void drawcascade(OXTDC *dc, OXTRectangle &srect);
	void drawcombo(OXTDC *dc, OXTRectangle &srect);
	void drawtabs(OXTDC *dc, OXTRectangle &srect);
	// The parts of drawtabs
	void measuretabs(const OXTRectangle& srect, OXTButtonTabs& t);
	void drawthemedtab(OXTDC *dc, const OXTRectangle& srect, OXTButtonTabs& t, uint2 i, bool disabled);
	void drawmactab(OXTDC *dc, const OXTRectangle& srect, OXTButtonTabs& t, uint2 i);
	void drawplaintab(OXTDC *dc, const OXTRectangle& srect, OXTButtonTabs& t, uint2 i);
	void drawtabtext(OXTDC *dc, const OXTButtonTabs& t, OXTStringRef t_tab, OXTRange t_range, bool disabled);
	void drawmactabpane(OXTDC *dc, const OXTRectangle& srect, OXTButtonTabs& t);
	void drawplaintabpane(OXTDC *dc, OXTRectangle& srect, const OXTButtonTabs& t);
	// OXT-Beyond: the web theme's face for a push button or a tab panel
	// that would take its colour from the card (buttondraw.cpp)
	bool getwebthemeface(OXTContextType p_type, OXTColor &r_face);
	// OXT-Beyond: the face a Mac draws under the words of a push button, a
	// menu button or a tab (buttondraw.cpp)
	bool getmacface(OXTContextType p_type, OXTColor &r_face, bool &r_from_owner);
	// OXT-Beyond: the theme's words for a menu item hilited on its hilite
	// when the ones it would take cannot be read there (buttondraw.cpp)
	bool getmenuitemarmedink(OXTDC *dc, OXTColor &r_ink);
	// OXT-Beyond: with the colour of its own that a menu is hilited in
	// (getmenuhilite): behind it, and its words
	bool fillmenuhilite(OXTDC *dc, const OXTRectangle &p_rect);
	void setmenuhiliteink(OXTDC *dc);
	void drawstandardbutton(OXTDC *dc, OXTRectangle &srect);
	void drawmacdefault(OXTDC *dc, const OXTRectangle &srect);
	void drawmacborder(OXTDC *dc, OXTRectangle &srect);
	void drawmacpopup(OXTDC *dc, OXTRectangle &srect);

#ifdef _MAC_DESKTOP
	Bool macfindmenu(bool p_just_for_accel);
	void macopenmenu(void);
	void macfreemenu(void);
#endif

	OXTCdata *&getcdata(void) {return bdata;}

	OXTButton *next()
	{
		return (OXTButton *)OXTDLlist::next();
	}
	OXTButton *prev()
	{
		return (OXTButton *)OXTDLlist::prev();
	}
	void totop(OXTButton *&list)
	{
		OXTDLlist::totop((OXTDLlist *&)list);
	}
	void insertto(OXTButton *&list)
	{
		OXTDLlist::insertto((OXTDLlist *&)list);
	}
	void appendto(OXTButton *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	void append(OXTButton *node)
	{
		OXTDLlist::append((OXTDLlist *)node);
	}
	void splitat(OXTButton *node)
	{
		OXTDLlist::splitat((OXTDLlist *)node) ;
	}
	OXTButton *remove(OXTButton *&list)
	{
		return (OXTButton *)OXTDLlist::remove((OXTDLlist *&)list);
	}

	////////// PROPERTY SUPPORT METHODS

	void GetIcon(OXTExecContext& ctxt, Properties which, uinteger_t& r_icon);
	void SetIcon(OXTExecContext& ctxt, Properties which, uinteger_t p_icon);
    void DoGetIcon(OXTExecContext& ctxt, Current_icon which, OXTInterfaceButtonIcon& r_icon);
    void DoSetIcon(OXTExecContext& ctxt, Current_icon which, const OXTInterfaceButtonIcon& p_icon);
    void SetChunkProp(OXTExecContext& ctxt, uint32_t p_part, int32_t p_start, int32_t p_finish, Properties which, bool setting);
    
	void UpdateIconAndMenus(void);

	////////// PROPERTY ACCESSORS

	virtual void SetName(OXTExecContext& ctxt, OXTStringRef p_name);
	void GetStyle(OXTExecContext& ctxt, intenum_t& r_style);
	void SetStyle(OXTExecContext& ctxt, intenum_t p_style);
	void GetAutoArm(OXTExecContext& ctxt, bool& r_setting);
	void SetAutoArm(OXTExecContext& ctxt, bool setting);
	void GetAutoHilite(OXTExecContext& ctxt, bool& r_setting);
	void SetAutoHilite(OXTExecContext& ctxt, bool setting);
	void GetArmBorder(OXTExecContext& ctxt, bool& r_setting);
	void SetArmBorder(OXTExecContext& ctxt, bool setting);
	void GetArmFill(OXTExecContext& ctxt, bool& r_setting);
	void SetArmFill(OXTExecContext& ctxt, bool setting);
	void GetHiliteBorder(OXTExecContext& ctxt, bool& r_setting);
	void SetHiliteBorder(OXTExecContext& ctxt, bool setting);
	void GetHiliteFill(OXTExecContext& ctxt, bool& r_setting);
	void SetHiliteFill(OXTExecContext& ctxt, bool setting);
	void GetShowHilite(OXTExecContext& ctxt, bool& r_setting);
	void SetShowHilite(OXTExecContext& ctxt, bool setting);
	void GetArm(OXTExecContext& ctxt, bool& r_setting);
	void SetArm(OXTExecContext& ctxt, bool setting);
	void GetSharedHilite(OXTExecContext& ctxt, bool& r_setting);
	void SetSharedHilite(OXTExecContext& ctxt, bool setting);
	void GetShowIcon(OXTExecContext& ctxt, bool& r_setting);
	void SetShowIcon(OXTExecContext& ctxt, bool setting);
	void GetShowName(OXTExecContext& ctxt, bool& r_setting);
	void SetShowName(OXTExecContext& ctxt, bool setting);
	void GetLabel(OXTExecContext& ctxt, OXTStringRef& r_label);
	void SetLabel(OXTExecContext& ctxt, OXTStringRef p_label);
	void GetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef& r_label);
	void SetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef p_label);
	void GetEffectiveLabel(OXTExecContext& ctxt, OXTStringRef& r_label);
	void GetEffectiveUnicodeLabel(OXTExecContext& ctxt, OXTDataRef& r_label);
	void GetLabelWidth(OXTExecContext& ctxt, uinteger_t& r_width);
	void SetLabelWidth(OXTExecContext& ctxt, uinteger_t p_width);
	void GetFamily(OXTExecContext& ctxt, uinteger_t& r_family);
	void SetFamily(OXTExecContext& ctxt, uinteger_t p_family);
	void GetVisited(OXTExecContext& ctxt, bool& r_setting);
	void SetVisited(OXTExecContext& ctxt, bool setting);
	void GetMenuHistory(OXTExecContext& ctxt, uinteger_t& r_history);
	void SetMenuHistory(OXTExecContext& ctxt, uinteger_t p_history);
	void GetMenuLines(OXTExecContext& ctxt, uinteger_t*& r_lines);
	void SetMenuLines(OXTExecContext& ctxt, uinteger_t* p_lines);
	void GetMenuButton(OXTExecContext& ctxt, uinteger_t& r_button);
	void SetMenuButton(OXTExecContext& ctxt, uinteger_t p_button);
	void GetMenuMode(OXTExecContext& ctxt, intenum_t& r_mode);
	void SetMenuMode(OXTExecContext& ctxt, intenum_t p_mode);
	void GetMenuName(OXTExecContext& ctxt, OXTNameRef& r_name);
	void SetMenuName(OXTExecContext& ctxt, OXTNameRef p_name);
	virtual void SetShowBorder(OXTExecContext& ctxt, bool setting);
	void GetAcceleratorText(OXTExecContext& ctxt, OXTStringRef& r_text);
	void SetAcceleratorText(OXTExecContext& ctxt, OXTStringRef p_text);
	void GetUnicodeAcceleratorText(OXTExecContext& ctxt, OXTDataRef& r_text);
	void GetAcceleratorKey(OXTExecContext& ctxt, OXTStringRef& r_text);
	void SetAcceleratorKey(OXTExecContext& ctxt, OXTStringRef p_text);
	void GetAcceleratorModifiers(OXTExecContext& ctxt, intset_t& r_mods);
	void SetAcceleratorModifiers(OXTExecContext& ctxt, intset_t p_mods);
	void GetMnemonic(OXTExecContext& ctxt, uinteger_t& r_mnemonic);
	void SetMnemonic(OXTExecContext& ctxt, uinteger_t p_mnemonic);
	void GetFormattedWidth(OXTExecContext& ctxt, integer_t& r_width);
	void GetFormattedHeight(OXTExecContext& ctxt, integer_t& r_height);
	void GetDefault(OXTExecContext& ctxt, bool& r_setting);
	void SetDefault(OXTExecContext& ctxt, bool setting);
	virtual void SetTextFont(OXTExecContext& ctxt, OXTStringRef p_font);
	virtual void SetTextHeight(OXTExecContext& ctxt, uinteger_t* p_height);
	virtual void SetTextSize(OXTExecContext& ctxt, uinteger_t* p_size);
	virtual void SetTextStyle(OXTExecContext& ctxt, const OXTInterfaceTextStyle& p_style);
	virtual void SetEnabled(OXTExecContext& ctxt, uint32_t part, bool setting);
	virtual void SetDisabled(OXTExecContext& ctxt, uint32_t part, bool setting);
	void GetText(OXTExecContext& ctxt, OXTStringRef& r_text);
	void SetText(OXTExecContext& ctxt, OXTStringRef p_text);
	void GetUnicodeText(OXTExecContext& ctxt, OXTDataRef& r_text);
	void SetUnicodeText(OXTExecContext& ctxt, OXTDataRef p_text);
	virtual void SetCantSelect(OXTExecContext& ctxt, bool setting);
    void SetArmedIcon(OXTExecContext& ctxt, const OXTInterfaceButtonIcon& p_icon);
    void GetArmedIcon(OXTExecContext& ctxt, OXTInterfaceButtonIcon& r_icon);
    void SetDisabledIcon(OXTExecContext& ctxt, const OXTInterfaceButtonIcon& p_icon);
    void GetDisabledIcon(OXTExecContext& ctxt, OXTInterfaceButtonIcon& r_icon);
    void SetIcon(OXTExecContext& ctxt, const OXTInterfaceButtonIcon& p_icon);
    void GetIcon(OXTExecContext& ctxt, OXTInterfaceButtonIcon& r_icon);
    // SN-2014-06-25 [[ IconGravity ]]
    void GetIconGravity(OXTExecContext &ctxt, intenum_t &r_gravity);
    void SetIconGravity(OXTExecContext &ctxt, intenum_t p_gravity);
    void SetHiliteIcon(OXTExecContext& ctxt, const OXTInterfaceButtonIcon& p_icon);
    void GetHiliteIcon(OXTExecContext& ctxt, OXTInterfaceButtonIcon& r_icon);
    void SetVisitedIcon(OXTExecContext& ctxt, const OXTInterfaceButtonIcon& p_icon);
    void GetVisitedIcon(OXTExecContext& ctxt, OXTInterfaceButtonIcon& r_icon);
    void SetHoverIcon(OXTExecContext& ctxt, const OXTInterfaceButtonIcon& p_icon);
    void GetHoverIcon(OXTExecContext& ctxt, OXTInterfaceButtonIcon& r_icon);
    virtual void SetMargins(OXTExecContext& ctxt, const OXTInterfaceMargins& p_margins);
    void GetHilite(OXTExecContext& ctxt, uint32_t p_part, OXTInterfaceTriState& r_hilite);
    void SetHilite(OXTExecContext& ctxt, uint32_t p_part, const OXTInterfaceTriState& p_hilite);
    
    void SetDisabledOfCharChunk(OXTExecContext& ctxt, uint32_t p_part, int32_t p_start, int32_t p_finish, bool setting);
    void SetEnabledOfCharChunk(OXTExecContext& ctxt, uint32_t p_part, int32_t p_start, int32_t p_finish, bool setting);
    void SetHiliteOfCharChunk(OXTExecContext& ctxt, uint32_t p_part, int32_t p_start, int32_t p_finish, bool setting);
    
private:
	int4 formattedtabwidth(void);

	friend class ButtonMenuCallback;
    
protected:
    
    // FG-2014-11-11: [[ Better theming ]] Fetch the control type/state for theming purposes
    virtual OXTPlatformControlType getcontroltype();
    virtual OXTPlatformControlPart getcontrolsubpart();
    virtual OXTPlatformControlState getcontrolstate();
    
    // Returns the size that check-marks should be drawn at
    int16_t GetCheckSize() const;
};
#endif
