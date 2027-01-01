/* Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#ifndef RECORDED_DRAWING_H
#define RECORDED_DRAWING_H

// (After gtest.h and prefix.h, as every file of the engine's)

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "context.h"
#include "font.h"
#include "graphics_util.h"
#include "util.h"

#include <functional>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

// What no object of today asks for, and a context can have all the same
class RecordedDrawingUnused : public OXTContext
{
public:
	void clearorigin(void) {}
	void draweps(real8, real8, int2, real8, real8, int2, int2, const char *, const char *, uint4, const char *, uint4, const char *, uint2, uint2, OXTFontStruct *, const OXTRectangle&) {}
};

// What an object draws, as text: a line for each thing, with all that decides how it looks. So a
// test can tell what is drawn where there is no screen, and say it in words.
class RecordedDrawing : public RecordedDrawingUnused
{
public:
	// What was drawn. A line begins with what it is, and ends with its colour
	std::vector<std::string> lines;

	// The names of the colours that a test knows. Another is written in hex
	std::vector<std::pair<std::string, OXTColor>> colours;

	// Writes down everything that the context is told, and not only what is drawn: for
	// comparing two engines, where nothing at all may be different
	bool every_call = false;

	// Where a text is. (A font is not the same everywhere, and so a test may say it in another
	// way than in points.)
	std::function<std::string(const std::string& p_text, double p_x, double p_y, OXTFontRef p_font)> place;

	RecordedDrawing(const OXTRectangle& p_clip, OXTContextType p_type = CONTEXT_TYPE_SCREEN)
		: m_clip(p_clip), m_type(p_type)
	{
	}

	void say(const std::string& p_line) { lines . push_back(p_line); }

	std::string colour(const OXTColor& p_colour) const
	{
		for(const auto& t_known : colours)
			if (t_known . second . red == p_colour . red && t_known . second . green == p_colour . green && t_known . second . blue == p_colour . blue)
				return t_known . first;
		char t_text[16];
		snprintf(t_text, sizeof(t_text), "#%04x%04x%04x", p_colour . red, p_colour . green, p_colour . blue);
		return t_text;
	}

	static std::string number(double p_number)
	{
		char t_text[32];
		snprintf(t_text, sizeof(t_text), "%.6g", p_number);
		return t_text;
	}

	static std::string numbers(std::initializer_list<double> p_numbers)
	{
		std::string t_text;
		for(double t_number : p_numbers)
			t_text += (t_text . empty() ? "" : ",") + number(t_number);
		return t_text;
	}

	// As the rect of an object is in a script: left, top, right and bottom
	static std::string rect(const OXTRectangle& p_rect)
	{
		return numbers({(double)p_rect . x, (double)p_rect . y, (double)p_rect . x + p_rect . width, (double)p_rect . y + p_rect . height});
	}

	static std::string string(OXTStringRef p_string)
	{
		OXTAutoStringRefAsUTF8String t_text;
		if (!t_text . Lock(p_string))
			return "?";
		return "\"" + std::string(*t_text, t_text . Size()) + "\"";
	}

	////////////////////////////////////////////////////////////////////////////////

	void begin(bool p_group) override
	{
		call(p_group ? "begin a group" : "begin");
		begin_layer(mixed() . empty() ? "" : "layer" + mixed());
	}

	bool begin_with_effects(OXTBitmapEffectsRef, const OXTRectangle& p_shape) override
	{
		begin_layer("layer with effects around " + rect(p_shape) + mixed());
		return true;
	}

	void end(void) override
	{
		if (m_outer . empty())
			return say("an end without a beginning");
		m_now = m_outer . back() . first;
		if (m_outer . back() . second)
			say("end of the layer");
		m_outer . pop_back();
		call("end");
	}

	OXTContextType gettype(void) const override { return m_type; }

	bool changeopaque(bool p_value) override
	{
		bool t_was = m_opaque;
		m_opaque = p_value;
		call(p_value ? "opaque" : "not opaque");
		return t_was;
	}

	void setprintmode(void) override { call("print mode"); }

	void save(void) override
	{
		m_clips . push_back(m_clip);
		call("save");
	}

	void restore(void) override
	{
		if (m_clips . empty())
			return say("a restore without a save");
		m_clip = m_clips . back();
		m_clips . pop_back();
		call("restore");
	}

	void cliprect(const OXTRectangle& p_rect) override
	{
		m_clip = OXTU_intersect_rect(m_clip, p_rect);
		call("clip to " + rect(p_rect));
	}

	void setclip(const OXTRectangle& p_rect) override
	{
		m_clip = p_rect;
		call("clip " + rect(p_rect));
	}

	OXTRectangle getclip(void) const override { return m_clip; }
	void clearclip(void) override { call("no clip"); }
	void setorigin(int2 p_x, int2 p_y) override { say("origin " + numbers({(double)p_x, (double)p_y})); }
	void setquality(uint1 p_quality) override { m_now . quality = p_quality; call("quality " + number(p_quality)); }
	void setfunction(uint1 p_function) override { m_now . function = p_function; call("ink " + number(p_function)); }
	uint1 getfunction(void) override { return m_now . function; }
	void setopacity(uint1 p_opacity) override { m_now . opacity = p_opacity; call("opacity " + number(p_opacity)); }
	uint1 getopacity(void) override { return m_now . opacity; }
	void setforeground(const OXTColor& p_colour) override { m_now . foreground = p_colour; call("colour " + colour(p_colour)); }
	void setbackground(const OXTColor& p_colour) override { m_now . background = p_colour; call("background " + colour(p_colour)); }

	void setdashes(uint2 p_offset, const uint1 *p_dashes, uint2 p_count) override
	{
		m_now . dashes = number(p_offset);
		for(uint2 i = 0; i < p_count; i++)
			m_now . dashes += "," + number(p_dashes[i]);
		call("dashes " + m_now . dashes);
	}

	void setfillstyle(uint2 p_style, OXTPatternRef p_pattern, int2 p_x, int2 p_y) override
	{
		m_now . fill = p_style;
		m_now . pattern = p_pattern;
		m_now . fill_x = p_x;
		m_now . fill_y = p_y;
		call("fill " + fill());
	}

	void getfillstyle(uint2& r_style, OXTPatternRef& r_pattern, int2& r_x, int2& r_y) override
	{
		r_style = m_now . fill;
		r_pattern = m_now . pattern;
		r_x = m_now . fill_x;
		r_y = m_now . fill_y;
	}

	void setlineatts(uint2 p_size, uint2 p_style, uint2 p_cap, uint2 p_join) override
	{
		m_now . line_size = p_size;
		m_now . line_style = p_style;
		m_now . line_cap = p_cap;
		m_now . line_join = p_join;
		call("line " + numbers({(double)p_size, (double)p_style, (double)p_cap, (double)p_join}));
	}

	void getlineatts(uint2& r_size, uint2& r_style, uint2& r_cap, uint2& r_join) override
	{
		r_size = m_now . line_size;
		r_style = m_now . line_style;
		r_cap = m_now . line_cap;
		r_join = m_now . line_join;
	}

	void setmiterlimit(real8 p_limit) override { m_now . miter_limit = p_limit; call("miter limit " + number(p_limit)); }
	void getmiterlimit(real8& r_limit) override { r_limit = m_now . miter_limit; }
	void setgradient(OXTGradientFill *p_gradient) override { say(p_gradient != nil ? "a gradient" : "no gradient"); }

	void drawline(int2 p_x1, int2 p_y1, int2 p_x2, int2 p_y2) override
	{
		say("line " + point(p_x1, p_y1) + " " + point(p_x2, p_y2) + stroked());
	}

	void drawlines(OXTPoint *p_points, uint2 p_count, bool p_closed) override
	{
		say((p_closed ? "closed lines" : "lines") + points(p_points, p_count) + stroked());
	}

	void drawsegments(OXTLineSegment *p_segments, uint2 p_count) override
	{
		std::string t_text = "segments";
		for(uint2 i = 0; i < p_count; i++)
			t_text += " " + point(p_segments[i] . x1, p_segments[i] . y1) + "-" + point(p_segments[i] . x2, p_segments[i] . y2);
		say(t_text + stroked());
	}

	void drawtext(coord_t p_x, int2 p_y, OXTStringRef p_string, OXTFontRef p_font, Boolean p_image, OXTDrawTextBreaking p_breaking, OXTDrawTextDirection p_direction) override
	{
		text(p_x, p_y, string(p_string), p_font, p_image, p_breaking, p_direction);
	}

	void drawtext_substring(coord_t p_x, int2 p_y, OXTStringRef p_string, OXTRange p_range, OXTFontRef p_font, Boolean p_image, OXTDrawTextBreaking p_breaking, OXTDrawTextDirection p_direction) override
	{
		OXTAutoStringRef t_part;
		if (!OXTStringCopySubstring(p_string, p_range, &t_part))
			return say("no text");
		text(p_x, p_y, string(*t_part), p_font, p_image, p_breaking, p_direction);
	}

	void drawrect(const OXTRectangle& p_rect, bool p_inside) override { say("rect " + rect(p_rect) + inside(p_inside) + stroked()); }
	void fillrect(const OXTRectangle& p_rect, bool p_inside) override { say("fill " + rect(p_rect) + inside(p_inside) + filled()); }

	void fillrects(OXTRectangle *p_rects, uint2 p_count) override
	{
		std::string t_text = "fill";
		for(uint2 i = 0; i < p_count; i++)
			t_text += " " + rect(p_rects[i]);
		say(t_text + filled());
	}

	void fillpolygon(OXTPoint *p_points, uint2 p_count) override { say("fill polygon" + points(p_points, p_count) + filled()); }
	void drawroundrect(const OXTRectangle& p_rect, uint2 p_radius, bool p_inside) override { say("round rect " + rect(p_rect) + ", " + number(p_radius) + " round" + inside(p_inside) + stroked()); }
	void fillroundrect(const OXTRectangle& p_rect, uint2 p_radius, bool p_inside) override { say("fill round rect " + rect(p_rect) + ", " + number(p_radius) + " round" + inside(p_inside) + filled()); }
	void drawarc(const OXTRectangle& p_rect, uint2 p_start, uint2 p_angle, bool p_inside) override { say("arc " + rect(p_rect) + angles(p_start, p_angle) + inside(p_inside) + stroked()); }
	void drawsegment(const OXTRectangle& p_rect, uint2 p_start, uint2 p_angle, bool p_inside) override { say("segment " + rect(p_rect) + angles(p_start, p_angle) + inside(p_inside) + stroked()); }
	void fillarc(const OXTRectangle& p_rect, uint2 p_start, uint2 p_angle, bool p_inside) override { say("fill arc " + rect(p_rect) + angles(p_start, p_angle) + inside(p_inside) + filled()); }
	void drawpath(OXTPath *) override { say("path" + stroked()); }
	void fillpath(OXTPath *, bool) override { say("fill path" + filled()); }

	void drawimage(const OXTImageDescriptor& p_image, int2 p_from_x, int2 p_from_y, uint2 p_width, uint2 p_height, int2 p_x, int2 p_y) override
	{
		std::string t_text = "picture " + rect(OXTRectangleMake(p_x, p_y, p_width, p_height));
		if (p_from_x != 0 || p_from_y != 0)
			t_text += " from " + point(p_from_x, p_from_y);
		if (p_image . has_transform)
			t_text += " by " + numbers({p_image . transform . a, p_image . transform . b, p_image . transform . c, p_image . transform . d, p_image . transform . tx, p_image . transform . ty});
		say(t_text + mixed());
	}

	void drawlink(OXTStringRef p_link, const OXTRectangle& p_region) override { say("link " + string(p_link) + " " + rect(p_region)); }
	void applywindowshape(OXTWindowShape *, uint4, uint4) override { say("window shape"); }
	void drawtheme(OXTThemeDrawType p_type, OXTThemeDrawInfo *) override { say("theme " + number(p_type)); }

	bool lockgcontext(OXTGContextRef&) override { return false; }
	void unlockgcontext(OXTGContextRef) override {}
	OXTGAffineTransform getdevicetransform(void) override { return OXTGAffineTransformMakeIdentity(); }

	uint2 getdepth(void) const override { return 32; }
	const OXTColor& getblack(void) const override { return m_black; }
	const OXTColor& getwhite(void) const override { return m_white; }
	const OXTColor& getgray(void) const override { return m_gray; }
	const OXTColor& getbg(void) const override { return m_gray; }

	// Whether all that was begun and saved has ended
	bool complete(void) const { return m_outer . empty() && m_clips . empty(); }

private:
	struct Attributes
	{
		OXTColor foreground = {0, 0, 0};
		OXTColor background = {0xffff, 0xffff, 0xffff};
		uint1 quality = QUALITY_DEFAULT;
		uint1 function = GXcopy;
		uint1 opacity = 255;
		uint2 fill = FillSolid;
		OXTPatternRef pattern = nil;
		int2 fill_x = 0, fill_y = 0;
		uint2 line_size = 0, line_style = LineSolid, line_cap = CapButt, line_join = JoinBevel;
		real8 miter_limit = 10;
		std::string dashes;
	};

	// What is drawn until the end is put together first, and then mixed with what is behind it
	void begin_layer(const std::string& p_line)
	{
		m_outer . push_back({m_now, !p_line . empty()});
		if (!p_line . empty())
			say(p_line);
		m_now . function = GXcopy;
		m_now . opacity = 255;
	}

	void call(const std::string& p_line)
	{
		if (every_call)
			say("(" + p_line + ")");
	}

	static std::string point(double p_x, double p_y) { return numbers({p_x, p_y}); }

	static std::string points(const OXTPoint *p_points, uint2 p_count)
	{
		std::string t_text;
		for(uint2 i = 0; i < p_count; i++)
			t_text += " " + point(p_points[i] . x, p_points[i] . y);
		return t_text;
	}

	static std::string inside(bool p_inside) { return p_inside ? " inside" : ""; }

	static std::string angles(uint2 p_start, uint2 p_angle)
	{
		return p_start == 0 && p_angle == 360 ? "" : " from " + number(p_start) + " by " + number(p_angle);
	}

	std::string fill(void) const
	{
		const char *t_kind = m_now . fill == FillSolid ? "solid" : m_now . fill == FillTiled ? "pattern" : m_now . fill == FillStippled ? "dots" : m_now . fill == FillOpaqueStippled ? "opaque dots" : "?";
		return std::string(t_kind) + (m_now . fill == FillSolid && m_now . fill_x == 0 && m_now . fill_y == 0 ? "" : " at " + point(m_now . fill_x, m_now . fill_y)) +
			(m_now . fill == FillOpaqueStippled ? " on " + colour(m_now . background) : "");
	}

	// How it mixes with what is behind it
	std::string mixed(void) const
	{
		return (m_now . function == GXcopy ? "" : ", ink " + number(m_now . function)) + (m_now . opacity == 255 ? "" : ", opacity " + number(m_now . opacity));
	}

	std::string filled(void) const
	{
		return ": " + colour(m_now . foreground) + (m_now . fill == FillSolid ? "" : " " + fill()) + mixed();
	}

	std::string stroked(void) const
	{
		return filled() + (m_now . line_size == 0 ? "" : ", " + number(m_now . line_size) + " wide") +
			(m_now . line_style == LineSolid ? "" : ", dashes " + m_now . dashes) +
			(m_now . line_cap == CapButt && m_now . line_join == JoinBevel ? "" : ", ends " + point(m_now . line_cap, m_now . line_join));
	}

	void text(double p_x, double p_y, const std::string& p_text, OXTFontRef p_font, Boolean p_image, OXTDrawTextBreaking p_breaking, OXTDrawTextDirection p_direction)
	{
		say("text " + p_text + " " + (place ? place(p_text, p_x, p_y, p_font) : point(p_x, p_y)) +
			(p_image ? " on a ground" : "") + (p_breaking == kOXTDrawTextBreak ? " with breaks" : "") + (p_direction == kOXTDrawTextDirectionRTL ? " to the left" : "") +
			" in " + rect(m_clip) + filled());
	}

	Attributes m_now;
	// (and whether a line said that it began)
	std::vector<std::pair<Attributes, bool>> m_outer;
	OXTRectangle m_clip;
	std::vector<OXTRectangle> m_clips;
	OXTContextType m_type;
	bool m_opaque = false;
	OXTColor m_black = {0, 0, 0};
	OXTColor m_white = {0xffff, 0xffff, 0xffff};
	OXTColor m_gray = {0x8080, 0x8080, 0x8080};
};

#endif
