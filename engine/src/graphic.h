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
// OXTGraphic class declarations
//
#ifndef	GRAPHIC_H
#define	GRAPHIC_H
#define __GRAPHIC_H

#ifndef __CONTROL_H
#include "oxtcontrol.h"
#endif

#include "gradient.h"
#include "edittool.h"

// We have:
//   rectangle - width, height
//   regular - nsides, angle, width, height
//   oval - startangle, arcangle, width, height
//   rounded rectangle - roundradius

enum
{
	kOXTFillRuleNone,
	kOXTFillRuleNonZero,
	kOXTFillRuleEvenOdd
};

typedef OXTObjectProxy<OXTGraphic>::Handle OXTGraphicHandle;

class OXTGraphic : public OXTControl, public OXTMixinObjectHandle<OXTGraphic>
{
public:
    
    enum { kObjectType = CT_GRAPHIC };
    using OXTMixinObjectHandle<OXTGraphic>::GetHandle;
    
private:
    
	uint2 linesize;
	uint2 angle;
	uint2 startangle;
	uint2 arcangle;
	uint2 roundradius;
	uint2 arrowsize;
	uint2 nsides;
	uint2 ndashes;
	uint2 npoints;
	uint2 nrealpoints;
	uint2 nmarkerpoints;
	uint2 markerlsize;
	uint1 *dashes;
	OXTPoint *points;
	OXTPoint *realpoints;
	OXTPoint *markerpoints;
	OXTPoint *oldpoints;
	OXTRectangle oldrect;
	OXTRectangle minrect;
	OXTStringRef label;

	OXTGradientFill *m_fill_gradient;
	OXTGradientFill *m_stroke_gradient;
	OXTEditTool *m_edit_tool;
	real4 m_stroke_miter_limit;

	// OXT-Beyond: true from the first point of a polygon that is drawn by hand
	// to its last: until then the mouse is held for the polygon's window
	bool m_holds_pointer;

	void releasepointer();
	bool setnumpoints(uint2 p_count);
	void deleteoldpoints();
	void deletegradient(OXTEditMode p_mode);

	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
public:
	OXTGraphic();
	OXTGraphic(const OXTGraphic &sref);
	virtual ~OXTGraphic();

	void initialise(void);
	void finalise(void);

	// virtual functions from OXTObject
	virtual Chunk_term gettype() const;
	virtual const char *gettypestring();

	virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }
    
    virtual bool visit_self(OXTObjectVisitor *p_visitor);
    
	virtual Boolean mfocus(int2 x, int2 y);
	virtual Boolean mdown(uint2 which);
	virtual Boolean mup(uint2 which, bool p_release);
	virtual Boolean doubledown(uint2 which);
	virtual Boolean doubleup(uint2 which);
	virtual void letgo(bool p_send_mouse_up, bool p_release);
	virtual void close();
	virtual void applyrect(const OXTRectangle &nrect);

	// MW-2011-11-23: [[ Array Chunk Props ]] Add 'effective' param to arrayprop access.
	// virtual functions from OXTControl
	IO_stat load(IO_handle stream, uint32_t version);
	IO_stat extendedload(OXTObjectInputStream& p_stream, uint32_t version, uint4 p_length);
	IO_stat save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version);
	IO_stat extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version);
	virtual bool savesasunicode(uint32_t p_version);

	virtual OXTControl *clone(Boolean attach, Object_pos p, bool invisible);
	virtual size_t getsizeofcopy(size_t& x_largest);

	// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
	virtual void draw(OXTDC *dc, const OXTRectangle &dirty, bool p_isolated, bool p_sprite);
    
    /* The drawselection method of the graphic renders any editMode decorations
     * which have been requested. */
    virtual void drawselection(OXTDC *dc, const OXTRectangle& dirty);
	virtual void dirtyhandles(void);

	virtual Boolean maskrect(const OXTRectangle &srect);
	virtual void fliph();
	virtual void flipv();
	// OXTGraphic functions
	uint2 get_arrow_size();
	void draw_arrow(OXTDC *dc, OXTPoint &p1, OXTPoint &p2);
	void draw_lines(OXTDC *dc, OXTPoint *pts, uint2 npts);
	void fill_polygons(OXTDC *dc, OXTPoint *pts, uint2 npts);
	void compute_extents(OXTPoint *pts, uint2 npts, int2 &minx, int2 &miny,
	                     int2 &maxx, int2 &maxy);
	OXTRectangle expand_minrect(const OXTRectangle &trect);
	OXTRectangle reduce_minrect(const OXTRectangle &trect);
	void compute_minrect();
	void delpoints();
	bool closepolygon(OXTPoint *&pts, uint2 &npts);
	OXTStringRef getlabeltext();
	void drawlabel(OXTDC *dc, int2 sx, int sy, uint2 twidth, const OXTRectangle &srect, const OXTStringRef& s, uint2 fstyle);

	// OXT-Beyond: the gradient that an editMode edits, or NULL when the graphic
	// has none
	OXTGradientFill *geteditedgradient(OXTEditMode p_mode);
	OXTPoint *getpoints();
	uint2 getnumpoints();
	void setpoint(uint4 i, int2 x, int2 y, bool redraw = true);
	OXTRectangle getminrect();
	// OXT-Beyond: the smallest size a drag of a handle leaves the graphic
	// when the drag ends (OXTControl::end): false when it needs none (no
	// line)
	virtual bool getminresize(OXTRectangle &r_min);
	// OXT-Beyond: whether a part of the graphic's rect is all on its fill
	// (r_filled), or on nothing that it draws; false when it is neither
	// (object.cpp, OXTObjectGetUnderlay)
	bool getfillon(const OXTRectangle &p_part, bool &r_filled);
	void setgradientrect(OXTGradientFill *p_gradient, const OXTRectangle &nrect);

	uint2 getjoinstyle();
	void setjoinstyle(uint2 p_style);
	uint2 getcapstyle();
	void setcapstyle(uint2 p_style);
	uint2 getfillrule();
	void setfillrule(uint2 p_rule);
    
    ///////////////
    
	bool get_points_for_rect(OXTPoint* &r_points, uindex_t &r_point_count);
	bool get_points_for_roundrect(OXTPoint* &r_points, uindex_t &r_point_count);
	bool get_points_for_regular_polygon(OXTPoint *&r_points, uindex_t &r_point_count);
	bool get_points_for_oval(OXTPoint* &r_points, uindex_t &r_point_count);
	
	////////// PROPERTY SUPPORT METHODS

	void Redraw(OXTRectangle drect);
	void Redraw(void);

	void DoGetLabel(OXTExecContext& ctxt, bool to_unicode, bool effective, OXTStringRef r_string);
	void DoSetLabel(OXTExecContext& ctxt, bool to_unicode, OXTStringRef p_label);
    
    void DoGetGradientFill(OXTExecContext& ctxt, OXTGradientFill*& p_fill, OXTNameRef p_prop, OXTExecValue& r_value);
    void DoSetGradientFill(OXTExecContext& ctxt, OXTGradientFill*& p_fill, Draw_index p_di, OXTNameRef p_prop, OXTExecValue p_value);
    
    void DoCopyPoints(OXTExecContext& ctxt, uindex_t p_count, OXTPoint* p_points, uindex_t& r_count, OXTPoint*& r_points);
    
    void SetPointsCommon(OXTExecContext& ctxt, uindex_t p_count, OXTPoint* p_points, bool p_is_relative);

	////////// PROPERTY ACCESSORS

	void GetAntiAliased(OXTExecContext& ctxt, bool& r_setting);
	void SetAntiAliased(OXTExecContext& ctxt, bool setting);
	void GetFillRule(OXTExecContext& ctxt, intenum_t& r_rule);
	void SetFillRule(OXTExecContext& ctxt, intenum_t rule);
	void GetEditMode(OXTExecContext& ctxt, intenum_t& r_mode);
	void SetEditMode(OXTExecContext& ctxt, intenum_t mode);
	void GetCapStyle(OXTExecContext& ctxt, intenum_t& r_style);
	void SetCapStyle(OXTExecContext& ctxt, intenum_t style);
	void GetJoinStyle(OXTExecContext& ctxt, intenum_t& r_style);
	void SetJoinStyle(OXTExecContext& ctxt, intenum_t style);
	void GetMiterLimit(OXTExecContext& ctxt, double& r_limit);
	void SetMiterLimit(OXTExecContext& ctxt, double limit);
	void GetLineSize(OXTExecContext& ctxt, integer_t& r_size);
	void SetLineSize(OXTExecContext& ctxt, integer_t size);
	void GetPolySides(OXTExecContext& ctxt, integer_t& r_sides);
	void SetPolySides(OXTExecContext& ctxt, integer_t p_sides);
	void GetAngle(OXTExecContext& ctxt, integer_t& r_angle);
	void SetAngle(OXTExecContext& ctxt, integer_t p_angle);
	void GetStartAngle(OXTExecContext& ctxt, integer_t& r_angle);
	void SetStartAngle(OXTExecContext& ctxt, integer_t p_angle);
	void GetArcAngle(OXTExecContext& ctxt, integer_t& r_angle);
	void SetArcAngle(OXTExecContext& ctxt, integer_t p_angle);
	void GetRoundRadius(OXTExecContext& ctxt, integer_t& r_radius);
	void SetRoundRadius(OXTExecContext& ctxt, integer_t radius);
	void GetArrowSize(OXTExecContext& ctxt, integer_t& r_size);
	void SetArrowSize(OXTExecContext& ctxt, integer_t size);
	void GetStartArrow(OXTExecContext& ctxt, bool& r_setting);
	void SetStartArrow(OXTExecContext& ctxt, bool setting);
	void GetEndArrow(OXTExecContext& ctxt, bool& r_setting);
	void SetEndArrow(OXTExecContext& ctxt, bool setting);
	void GetMarkerLineSize(OXTExecContext& ctxt, integer_t& r_size);
	void SetMarkerLineSize(OXTExecContext& ctxt, integer_t size);
	void GetMarkerDrawn(OXTExecContext& ctxt, bool& r_setting);
	void SetMarkerDrawn(OXTExecContext& ctxt, bool setting);
	void GetMarkerOpaque(OXTExecContext& ctxt, bool& r_setting);
	void SetMarkerOpaque(OXTExecContext& ctxt, bool setting);
	void GetRoundEnds(OXTExecContext& ctxt, bool& r_setting);
	void SetRoundEnds(OXTExecContext& ctxt, bool setting);
	void GetDontResize(OXTExecContext& ctxt, bool& r_setting);
	void SetDontResize(OXTExecContext& ctxt, bool setting);
	void GetStyle(OXTExecContext& ctxt, intenum_t& r_style);
	void SetStyle(OXTExecContext& ctxt, intenum_t p_style);
	void GetShowName(OXTExecContext& ctxt, bool& r_setting);
	void SetShowName(OXTExecContext& ctxt, bool setting);
	void GetLabel(OXTExecContext& ctxt, OXTStringRef& r_label);
	void SetLabel(OXTExecContext& ctxt, OXTStringRef p_label);
	void GetEffectiveLabel(OXTExecContext& ctxt, OXTStringRef& r_label);
	void GetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef& r_label);
	void SetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef p_label);
	void GetEffectiveUnicodeLabel(OXTExecContext& ctxt, OXTDataRef& r_label);
	void GetFilled(OXTExecContext& ctxt, bool& r_setting);
	void SetFilled(OXTExecContext& ctxt, bool setting);
    
    void GetGradientFillProperty(OXTExecContext& ctxt, OXTNameRef p_prop, OXTExecValue& r_value);
    void SetGradientFillProperty(OXTExecContext& ctxt, OXTNameRef p_prop, OXTExecValue p_value);
    void GetGradientStrokeProperty(OXTExecContext& ctxt, OXTNameRef p_prop, OXTExecValue& r_value);
    void SetGradientStrokeProperty(OXTExecContext& ctxt, OXTNameRef p_prop, OXTExecValue p_value);
    
    void GetMarkerPoints(OXTExecContext& ctxt, uindex_t& r_count, OXTPoint*& r_points);
    void SetMarkerPoints(OXTExecContext& ctxt, uindex_t p_count, OXTPoint* p_points);
    void GetDashes(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_points);
    void SetDashes(OXTExecContext& ctxt, uindex_t p_count, uinteger_t* p_points);
    void GetPoints(OXTExecContext& ctxt, uindex_t& r_count, OXTPoint*& r_points);
    void SetPoints(OXTExecContext& ctxt, uindex_t p_count, OXTPoint* p_points);
    void GetRelativePoints(OXTExecContext& ctxt, uindex_t& r_count, OXTPoint*& r_points);
    void SetRelativePoints(OXTExecContext& ctxt, uindex_t p_count, OXTPoint* p_points);
    // SN-2014-06-24: [[ rect_points ]] allow effective [relative] points as read-only
    void GetEffectivePoints(OXTExecContext& ctxt, uindex_t &p_count, OXTPoint*& r_points);
    void GetEffectiveRelativePoints(OXTExecContext& ctxt, uindex_t& r_count, OXTPoint*& r_points);
    
    virtual void SetForeColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
	virtual void SetBackColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color);
    virtual void SetForePattern(OXTExecContext& ctxt, uinteger_t* pattern);
    virtual void SetBackPattern(OXTExecContext& ctxt, uinteger_t* pattern);
};
#endif
