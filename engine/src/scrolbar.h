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
// OXTScrollbar class declarations
//
#ifndef	SCROLLBAR_H
#define	SCROLLBAR_H

#include "oxtcontrol.h"

#define MIN_THUMB_SIZE 8

//the height required for a WIN95 full Scale thumb
#define WIN_SCALE_THUMB_HEIGHT 21
#define WIN_SCALE_HEIGHT 26 //include the tics on the bottom of thumb
#define WIN_SCALE_THUMB_WIDTH 11 //full scale with
/*WIN95 Scale's thumb width is varies depend on the height of the rec.  If the button's
 rect height is 25 or larger, the thub width is 11.  the actual thumb width will be 
 computed in compute_thumb() */
#define MOTIF_SCALE_THUMB_SIZE 30 //fixed thumb width for Motif's Scale
#define MAC_SCALE_THUMB_SIZE 15 //fixed thumb width for Mac's Scale

typedef OXTObjectProxy<OXTScrollbar>::Handle OXTScrollbarHandle;

class OXTScrollbar : public OXTControl, public OXTMixinObjectHandle<OXTScrollbar>
{
public:
    
    enum { kObjectType = CT_SCROLLBAR };
    using OXTMixinObjectHandle<OXTScrollbar>::GetHandle;
    
private:
    
	real8 thumbpos;
	real8 thumbsize;
	real8 lineinc;
	real8 pageinc;
	uint2 barsize;
	uint2 nffw;
	uint2 nftrailing;
	uint2 nfforce;
	OXTStringRef startstring;
	OXTStringRef endstring;
	real8 startvalue;
	real8 endvalue;
	uint1 hover_part;

	// MW-2012-09-20: [[ Bug 10395 ]] If this flag is set then the scrollbar is
	//   embedded within another control and thus must be redrawn differently in
	//   compositing mode.
	bool m_embedded : 1;
	
	OXTControl *linked_control;

	static real8 markpos;
	// What the press of the mouse does that it has (getpressmode), SM_CLEARED when none does
	uint2 mode;
    
#ifdef _MAC_DESKTOP
	// How often a progress bar ticks, in milliseconds (OXTControl::tick)
	enum { kProgressTickRate = 1000 / 30 };
#endif

	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
public:
	OXTScrollbar();
	OXTScrollbar(const OXTScrollbar &sref);

	// virtual functions from OXTObject
	virtual ~OXTScrollbar();
	virtual Chunk_term gettype() const;
	virtual const char *gettypestring();
	virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }
    
    virtual bool visit_self(OXTObjectVisitor *p_visitor);
    
	virtual void open();
	virtual Boolean kdown(OXTStringRef p_string, KeySym key);
	virtual Boolean mfocus(int2 x, int2 y);
	virtual void munfocus();
	virtual Boolean mdown(uint2 which);
	virtual Boolean mup(uint2 which, bool p_release);
	virtual Boolean doubledown(uint2 which);
	virtual Boolean doubleup(uint2 which);
	virtual void applyrect(const OXTRectangle &nrect);
	virtual void timer(OXTNameRef mptr, OXTParameter *params);

	// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
	virtual void draw(OXTDC *dc, const OXTRectangle &dirty, bool p_isolated, bool p_sprite);
	
	// virtual functions from OXTControl
	IO_stat load(IO_handle stream, uint32_t version);
	IO_stat extendedload(OXTObjectInputStream& p_stream, uint32_t version, uint4 p_length);
	IO_stat save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version);
	IO_stat extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version);

	virtual OXTControl *clone(Boolean attach, Object_pos p, bool invisible);
	virtual void getwidgetthemeinfo(OXTWidgetInfo &widgetinfo);
	// OXTScrollbar functions
	void DrawMacProgressBar(OXTDC *dc, OXTRectangle &rect, int2 endpos);
	void DrawWinProgressBar(OXTDC *dc, const OXTRectangle &rect, const OXTRectangle &p_done);
	void DrawMacScale(OXTDC *dc, OXTRectangle &trect, OXTRectangle &thumb);
	void DrawWinScale(OXTDC *dc, OXTRectangle &trect, OXTRectangle &thumb);
	void DrawWinVerticalScale(OXTDC *dc, OXTRectangle &trect, OXTRectangle &thumb);
	void drawvalue(OXTDC *dc, OXTRectangle &thumb);
	void drawticks(OXTDC *dc, OXTRectangle &thumb);
	void drawverticalticks(OXTDC *dc, OXTRectangle &thumb);
	uint2 countmarkparts(uint2 p_length) const;
	void updateorientation(void);
	void compute_barsize();
	OXTRectangle compute_bar();
	OXTRectangle compute_thumb(real8 pos);
	void update(real8 newpos, OXTNameRef mess);
	uint2 getpressmode(int2 p_x, int2 p_y);
	real8 getstep(real8 p_increment) const;
	real8 getpresspage(void) const;
	uint2 barthickness(const OXTRectangle& p_bar) const;
	bool isgone(void) const;
	bool ispressed(void) const;
	void getthumb(real8 &pos);
	void setthumb(real8 pos, real8 size, real8 linc, real8 ev);
	void movethumb(real8 pos);
	void setborderwidth(uint1 nw);
	void reset();
	void redrawarrow(uint2 oldmode);
	void drawmacthumb(OXTDC *dc, OXTRectangle &thumb);
	uint2 getwidgetthemetype();

	bool issbdisabled(void) const;

	// OXT-Beyond: true for a vertical scale that is drawn in the Windows
	// look as a horizontal one is, on its side (only in the web engine)
	bool iswinverticalscale(void) const;

	void link(OXTControl *p_control);

	void setembedded(void);
	void redrawall(void);

	////////// PROPERTY SUPPORT METHODS

	void Redraw(bool dirty = true);

	////////// PROPERTY ACCESSORS

	void GetStyle(OXTExecContext& ctxt, intenum_t& r_style);
	void SetStyle(OXTExecContext& ctxt, intenum_t p_style);
	void GetThumbSize(OXTExecContext& ctxt, double& r_size);
	void SetThumbSize(OXTExecContext& ctxt, double p_size);
	void GetThumbPos(OXTExecContext& ctxt, double& r_pos);
	void SetThumbPos(OXTExecContext& ctxt, double p_pos);
	void GetLineInc(OXTExecContext& ctxt, double& r_inc);
	void SetLineInc(OXTExecContext& ctxt, double p_inc);
	void GetPageInc(OXTExecContext& ctxt, double& r_inc);
	void SetPageInc(OXTExecContext& ctxt, double p_inc);
	void GetOrientation(OXTExecContext& ctxt, intenum_t& r_style);
	void GetNumberFormat(OXTExecContext& ctxt, OXTStringRef& r_format);
	void SetNumberFormat(OXTExecContext& ctxt, OXTStringRef p_format);
	void GetStartValue(OXTExecContext& ctxt, OXTStringRef& r_value);
	void SetStartValue(OXTExecContext& ctxt, OXTStringRef p_value);
	void GetEndValue(OXTExecContext& ctxt, OXTStringRef& r_value);
	void SetEndValue(OXTExecContext& ctxt, OXTStringRef p_value);
	void GetShowValue(OXTExecContext& ctxt, bool& r_setting);
	void SetShowValue(OXTExecContext& ctxt, bool setting);
    
protected:
    
    virtual OXTPlatformControlType getcontroltype();
};
#endif
