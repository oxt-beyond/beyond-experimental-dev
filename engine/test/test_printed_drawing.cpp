/* Copyright (C) 2026 OXT-Beyond contributors.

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

#include "gtest/gtest.h"

#include "prefix.h"

#include "engine_with_objects.h"
#include "printed_card.h"

#include "bitmapeffect.h"
#include "exec-printing.h"
#include "font.h"
#include "gradient.h"
#include "graphicscontext.h"
#include "imagelist.h"
#include "path.h"
#include "printer.h"

#include "customprinter.h"
#include "graphics_util.h"

#include <algorithm>
#include <functional>
#include <initializer_list>
#include <string>
#include <vector>

// (The engine of a server prints nothing)
#if !defined(MODE_SERVER)

////////////////////////////////////////////////////////////////////////////////

// What a card becomes on paper (metacontext.h, customprinter.cpp). Its objects draw as they do
// on the screen, and what they draw is written down. When the card is done, each thing goes to
// the printer, and what the printer can't do goes there as a picture, four pixels to the point,
// in which the screen's code draws it with all that is behind it.
//
// The printer here writes down what it is told. It can do as much as a test lets it.

using namespace printed_card;

namespace
{

typedef std::vector<std::string> Lines;

std::string number(double p_number)
{
	char t_text[32];
	snprintf(t_text, sizeof(t_text), "%.6g", p_number);
	return strcmp(t_text, "-0") == 0 ? "0" : t_text;
}

std::string numbers(std::initializer_list<double> p_numbers)
{
	std::string t_text;
	for(double t_number : p_numbers)
		t_text += (t_text . empty() ? "" : ",") + number(t_number);
	return t_text;
}

std::string colour(double p_red, double p_green, double p_blue)
{
	char t_text[16];
	snprintf(t_text, sizeof(t_text), "#%02x%02x%02x", (int)(p_red * 255 + 0.5), (int)(p_green * 255 + 0.5), (int)(p_blue * 255 + 0.5));
	return t_text;
}

////////////////////////////////////////////////////////////////////////////////

class Paper: public OXTCustomPrintingDevice
{
public:
	// What it can do beside paths in one colour, and pictures that hide what is behind them
	bool gradients = false;
	bool patterns = false;
	bool holes = false;
	bool clear_pictures = false;
	bool jpegs = false;
	bool groups = false;

	// What it fails at: the first word of a line
	std::string fails_at;

	// What it was told, and the pictures that it was given
	Lines lines;
	std::vector<CardPicture> pictures;

	// (It is the test's, and not made with new)
	void Destroy(void) override { lines . push_back("gone"); }

	bool CanRenderPaint(const OXTCustomPrinterPaint& p_paint) override
	{
		switch(p_paint . type)
		{
		case kOXTCustomPrinterPaintSolid: return true;
		case kOXTCustomPrinterPaintPattern: return patterns;
		case kOXTCustomPrinterPaintGradient: return gradients && (p_paint . gradient . type == kOXTCustomPrinterGradientLinear || p_paint . gradient . type == kOXTCustomPrinterGradientRadial);
		default: return false;
		}
	}

	bool CanRenderImage(const OXTCustomPrinterImage& p_image) override
	{
		switch(p_image . type)
		{
		case kOXTCustomPrinterImageRawXRGB: return true;
		case kOXTCustomPrinterImageRawMRGB: return holes;
		case kOXTCustomPrinterImageRawARGB: return clear_pictures;
		case kOXTCustomPrinterImageJPEG: return jpegs;
		default: return false;
		}
	}

	bool CanRenderGroup(const OXTCustomPrinterGroup& p_group) override
	{
		return groups || (p_group . opacity == 1 && p_group . blend_mode == kOXTCustomPrinterBlendSrcOver);
	}

	const char *GetError(void) override { return m_failed ? "out of paper" : nullptr; }

	bool BeginDocument(const OXTCustomPrinterDocument& p_document) override
	{
		std::string t_line = std::string("document ") + (p_document . title != nullptr ? p_document . title : "(no title)");
		if (p_document . filename != nullptr)
			t_line += std::string(" to ") + p_document . filename;
		Lines t_options;
		for(uint32_t i = 0; i < p_document . option_count; i++)
			t_options . push_back(std::string(" ") + p_document . option_keys[i] + "=" + p_document . option_values[i]);
		std::sort(t_options . begin(), t_options . end());
		for(const std::string& t_option : t_options)
			t_line += t_option;
		return Say(t_line);
	}

	void AbortDocument(void) override { Say("cancelled"); }
	bool EndDocument(void) override { return Say("finished"); }

	bool BeginPage(const OXTCustomPrinterPage& p_page) override
	{
		return Say("page " + numbers({p_page . width, p_page . height}) + (p_page . scale != 1 ? " scale " + number(p_page . scale) : ""));
	}

	bool EndPage(void) override { return Say("shown"); }

	bool BeginGroup(const OXTCustomPrinterGroup& p_group) override
	{
		return Say("group ink " + std::to_string(p_group . blend_mode) + " at " + number(p_group . opacity) + Within(p_group . region));
	}

	bool EndGroup(void) override { return Say("grouped"); }

	bool FillPath(const OXTCustomPrinterPath& p_path, OXTCustomPrinterFillRule p_rule, const OXTCustomPrinterPaint& p_paint, const OXTCustomPrinterTransform& p_transform, const OXTCustomPrinterRectangle& p_clip) override
	{
		return Say(std::string("fill") + (p_rule == kOXTCustomPrinterFillEvenOdd ? " evenodd" : "") + Path(p_path) + "; " + Paint(p_paint) + Transform(p_transform) + Within(p_clip));
	}

	bool StrokePath(const OXTCustomPrinterPath& p_path, const OXTCustomPrinterStroke& p_stroke, const OXTCustomPrinterPaint& p_paint, const OXTCustomPrinterTransform& p_transform, const OXTCustomPrinterRectangle& p_clip) override
	{
		std::string t_line = "stroke" + Path(p_path) + "; " + Paint(p_paint) + "; " + number(p_stroke . thickness);
		t_line += p_stroke . cap_style == kOXTCustomPrinterCapButt ? " butt" : p_stroke . cap_style == kOXTCustomPrinterCapRound ? " round" : " square";
		t_line += p_stroke . join_style == kOXTCustomPrinterJoinBevel ? " bevel" : p_stroke . join_style == kOXTCustomPrinterJoinRound ? " round" : " miter " + number(p_stroke . miter_limit);
		for(uint32_t i = 0; i < p_stroke . dash_count; i++)
			t_line += (i == 0 ? " dashes " : ",") + number(p_stroke . dashes[i]);
		if (p_stroke . dash_count != 0)
			t_line += " from " + number(p_stroke . dash_offset);
		return Say(t_line + Transform(p_transform) + Within(p_clip));
	}

	bool DrawImage(const OXTCustomPrinterImage& p_image, const OXTCustomPrinterTransform& p_transform, const OXTCustomPrinterRectangle& p_clip) override
	{
		std::string t_line = "picture " + numbers({(double)p_image . width, (double)p_image . height});
		if (p_image . type == kOXTCustomPrinterImageJPEG)
			t_line += " jpeg " + std::string((const char *)p_image . data, p_image . data_size);
		else
		{
			t_line += p_image . type == kOXTCustomPrinterImageRawXRGB ? "" : p_image . type == kOXTCustomPrinterImageRawMRGB ? " with holes" : " clear";
			pictures . push_back(picture(p_image . width, p_image . height, p_image . data));
		}
		return Say(t_line + Transform(p_transform) + Within(p_clip));
	}

	bool DrawText(const OXTCustomPrinterGlyph *, uint32_t, const char *p_bytes, uint32_t p_byte_count, const uint32_t *, const OXTCustomPrinterFont& p_font, const OXTCustomPrinterPaint& p_paint, const OXTCustomPrinterTransform& p_transform, const OXTCustomPrinterRectangle& p_clip) override
	{
		return Say("text " + std::string(p_bytes, p_byte_count) + "; " + Paint(p_paint) + "; " + number(p_font . size) + Transform(p_transform) + Within(p_clip));
	}

	bool MakeAnchor(const OXTCustomPrinterPoint& p_position, const char *p_name) override
	{
		return Say(std::string("anchor ") + p_name + " at " + numbers({p_position . x, p_position . y}));
	}

	bool MakeLink(const OXTCustomPrinterRectangle& p_area, const char *p_link, OXTCustomPrinterLinkType p_type) override
	{
		return Say(std::string("link ") + p_link + " of type " + std::to_string(p_type) + Within(p_area));
	}

	bool MakeBookmark(const OXTCustomPrinterPoint& p_position, const char *p_title, uint32_t p_depth, bool p_closed) override
	{
		return Say(std::string("bookmark ") + p_title + " at " + numbers({p_position . x, p_position . y}) + " depth " + std::to_string(p_depth) + (p_closed ? " closed" : ""));
	}

private:
	bool Say(const std::string& p_line)
	{
		lines . push_back(p_line);
		if (p_line . substr(0, p_line . find(' ')) == fails_at)
			m_failed = true;
		return !m_failed;
	}

	static std::string Path(const OXTCustomPrinterPath& p_path)
	{
		std::string t_text;
		const OXTCustomPrinterPoint *t_point = p_path . coords;
		for(const OXTCustomPrinterPathCommand *t_command = p_path . commands; *t_command != kOXTCustomPrinterPathEnd; t_command++)
		{
			int t_count = 1;
			switch(*t_command)
			{
			case kOXTCustomPrinterPathClose: t_text += " close"; t_count = 0; break;
			case kOXTCustomPrinterPathMoveTo: t_text += " from"; break;
			case kOXTCustomPrinterPathLineTo: t_text += " to"; break;
			case kOXTCustomPrinterPathCubicTo: t_text += " curve"; t_count = 3; break;
			case kOXTCustomPrinterPathQuadraticTo: t_text += " bend"; t_count = 2; break;
			default: return t_text + " (no such command)";
			}
			for(; t_count > 0; t_count--, t_point++)
				t_text += " " + numbers({t_point -> x, t_point -> y});
		}
		return t_text;
	}

	static std::string Paint(const OXTCustomPrinterPaint& p_paint)
	{
		switch(p_paint . type)
		{
		case kOXTCustomPrinterPaintSolid:
			return colour(p_paint . solid . red, p_paint . solid . green, p_paint . solid . blue);
		case kOXTCustomPrinterPaintPattern:
			return "pattern " + numbers({(double)p_paint . pattern . image . width, (double)p_paint . pattern . image . height}) + Transform(p_paint . pattern . transform);
		case kOXTCustomPrinterPaintGradient:
		{
			std::string t_text = p_paint . gradient . type == kOXTCustomPrinterGradientLinear ? "linear" : "radial";
			for(uint32_t i = 0; i < p_paint . gradient . stop_count; i++)
			{
				const OXTCustomPrinterGradientStop& t_stop = p_paint . gradient . stops[i];
				t_text += " " + number(t_stop . offset) + ":" + colour(t_stop . color . red, t_stop . color . green, t_stop . color . blue) + (t_stop . alpha != 1 ? "/" + number(t_stop . alpha) : "");
			}
			if (p_paint . gradient . mirror)
				t_text += " mirrored";
			if (p_paint . gradient . wrap)
				t_text += " wrapped";
			if (p_paint . gradient . repeat != 1)
				t_text += " " + std::to_string(p_paint . gradient . repeat) + " times";
			return t_text + Transform(p_paint . gradient . transform);
		}
		default:
			return "(no paint)";
		}
	}

	static std::string Transform(const OXTCustomPrinterTransform& t)
	{
		std::string t_text;
		if (t . scale_x != 1 || t . scale_y != 1 || t . skew_x != 0 || t . skew_y != 0)
			t_text += " by " + numbers({t . scale_x, t . skew_x, t . skew_y, t . scale_y});
		if (t . translate_x != 0 || t . translate_y != 0)
			t_text += " at " + numbers({t . translate_x, t . translate_y});
		return t_text;
	}

	// (all of the card goes without saying)
	static std::string Within(const OXTCustomPrinterRectangle& p_rect)
	{
		if (p_rect . left == 0 && p_rect . top == 0 && p_rect . right == 40 && p_rect . bottom == 30)
			return "";
		return " in " + numbers({p_rect . left, p_rect . top, p_rect . right, p_rect . bottom});
	}

	bool m_failed = false;
};

////////////////////////////////////////////////////////////////////////////////

class printed_drawing: public EngineWithObjects
{
protected:
	void SetUp() override
	{
		EngineWithObjects::SetUp();
		m_printer = new OXTCustomPrinter(OXTSTR("paper"), &paper);
		m_printer -> Initialize();
	}

	void TearDown() override
	{
		delete m_printer;
		OXTPrintingFinalize();
		EngineWithObjects::TearDown();
	}

	// (The document is at its first line, and the page at its second)
	OXTPrinterDevice *begin(void)
	{
		OXTPrinterDevice *t_device = nullptr;
		EXPECT_EQ(m_printer -> DoBeginPrint(OXTSTR("test"), t_device), PRINTER_RESULT_SUCCESS);
		return t_device;
	}

	// Prints a card of 40 by 30, or another part of it, at the top left of the page
	OXTPrinterResult print(OXTPrinterDevice *p_device, const Drawing& p_draw, OXTPrinterRectangle p_from = {0, 0, 40, 30}, OXTPrinterRectangle p_into = {0, 0, 40, 30})
	{
		OXTContext *t_context = nullptr;
		OXTPrinterResult t_result = p_device -> Begin(p_from, p_into, t_context);
		if (t_result != PRINTER_RESULT_SUCCESS)
			return t_result;
		p_draw(*t_context);
		return p_device -> End(t_context);
	}

	// What the paper is told of a card
	Lines printed(const Drawing& p_draw, OXTPrinterRectangle p_from = {0, 0, 40, 30}, OXTPrinterRectangle p_into = {0, 0, 40, 30})
	{
		paper . lines . clear();
		paper . pictures . clear();
		OXTPrinterDevice *t_device = begin();
		EXPECT_EQ(print(t_device, p_draw, p_from, p_into), PRINTER_RESULT_SUCCESS);
		EXPECT_EQ(m_printer -> DoEndPrint(t_device), PRINTER_RESULT_SUCCESS);

		Lines t_lines(paper . lines);
		EXPECT_GE(t_lines . size(), 4u);
		if (t_lines . size() < 4)
			return t_lines;
		EXPECT_EQ(Lines(t_lines . begin(), t_lines . begin() + 2), Lines({"document test", "page 612,792"}));
		EXPECT_EQ(Lines(t_lines . end() - 2, t_lines . end()), Lines({"shown", "finished"}));
		return Lines(t_lines . begin() + 2, t_lines . end() - 2);
	}

	// The picture that all of the card is on paper, which is the last one that the printer gets
	CardPicture mixed(const Drawing& p_draw)
	{
		Lines t_lines = printed(p_draw);
		EXPECT_EQ(t_lines . empty() ? "" : t_lines . back(), "picture 160,120 clear by 0.25,0,0,0.25");
		return paper . pictures . empty() ? CardPicture() : paper . pictures . back();
	}

	Paper paper;
	OXTCustomPrinter *m_printer = nullptr;
};

} // namespace

////////////////////////////////////////////////////////////////////////////////

TEST_F(printed_drawing, lines_go_from_pixel_to_pixel)
{
	EXPECT_EQ(printed([](OXTContext& p_card)
	{
		p_card . setforeground(k_red);
		p_card . drawline(2, 3, 20, 13);
		p_card . setlineatts(5, LineSolid, CapRound, JoinRound);
		p_card . drawline(2, 3, 20, 3);
		OXTLineSegment t_segments[] = {{1, 2, 3, 4}, {5, 6, 7, 8}};
		p_card . setlineatts(2, LineSolid, CapProjecting, JoinMiter);
		p_card . drawsegments(t_segments, 2);
		p_card . setlineatts(2, LineSolid, CapButt, JoinBevel);
		OXTPoint t_points[] = {{1, 1}, {30, 1}, {30, 20}};
		p_card . drawlines(t_points, 3, false);
		p_card . drawlines(t_points, 3, true);
	}), Lines({
		// (a line of no width is as thin as a pixel of the card)
		"stroke from 2.5,3.5 to 20.5,13.5; #ff0000; 1 butt miter 10",
		"stroke from 2.5,3.5 to 20.5,3.5; #ff0000; 5 round round",
		"stroke from 1.5,2.5 to 3.5,4.5; #ff0000; 2 square miter 10",
		"stroke from 5.5,6.5 to 7.5,8.5; #ff0000; 2 square miter 10",
		"stroke from 1.5,1.5 to 30.5,1.5 to 30.5,20.5; #ff0000; 2 butt bevel",
		"stroke from 1.5,1.5 to 30.5,1.5 to 30.5,20.5 close; #ff0000; 2 butt bevel",
	}));
}

TEST_F(printed_drawing, dashes)
{
	const uint8_t k_dashes[] = {4, 2, 1};
	EXPECT_EQ(printed([&k_dashes](OXTContext& p_card)
	{
		p_card . setdashes(3, k_dashes, 3);
		p_card . setlineatts(2, LineOnOffDash, CapButt, JoinMiter);
		p_card . setmiterlimit(4);
		p_card . drawline(0, 0, 20, 0);
	}), Lines({"stroke from 0.5,0.5 to 20.5,0.5; #000000; 2 butt miter 4 dashes 4,2,1 from 3"}));
}

// Each of the things that can be set for a line stays as it is when another one changes
TEST_F(printed_drawing, lines_stay_as_they_were_set)
{
	const uint8_t k_dashes[] = {4, 2};
	EXPECT_EQ(printed([&k_dashes](OXTContext& p_card)
	{
		p_card . setlineatts(8, LineSolid, CapRound, JoinMiter);
		p_card . drawline(0, 0, 20, 0);
		p_card . setmiterlimit(3);
		p_card . drawline(0, 5, 20, 5);
		p_card . setdashes(0, k_dashes, 2);
		p_card . drawline(0, 10, 20, 10);
		p_card . setlineatts(8, LineOnOffDash, CapRound, JoinMiter);
		p_card . drawline(0, 15, 20, 15);
	}), Lines({
		"stroke from 0.5,0.5 to 20.5,0.5; #000000; 8 round miter 10",
		"stroke from 0.5,5.5 to 20.5,5.5; #000000; 8 round miter 3",
		// (these are there for lines that have dashes)
		"stroke from 0.5,10.5 to 20.5,10.5; #000000; 8 round miter 3",
		"stroke from 0.5,15.5 to 20.5,15.5; #000000; 8 round miter 3 dashes 4,2 from 0",
	}));
}

// A line that has an arrow at an end says so with its line ends (graphic.cpp), which only the
// drawing of long ago asked for
TEST_F(printed_drawing, line_ends_beside_an_arrow)
{
	EXPECT_EQ(printed([](OXTContext& p_card)
	{
		p_card . setlineatts(4, LineSolid, CapRound | NoEndCap, JoinRound);
		p_card . drawline(2, 2, 20, 2);
		p_card . setlineatts(4, LineSolid, CapButt | NoStartCap | NoEndCap, JoinRound);
		p_card . drawline(2, 9, 20, 9);
	}), Lines({
		"stroke from 2.5,2.5 to 20.5,2.5; #000000; 4 round round",
		"stroke from 2.5,9.5 to 20.5,9.5; #000000; 4 butt round",
	}));
}

TEST_F(printed_drawing, rectangles)
{
	EXPECT_EQ(printed([](OXTContext& p_card)
	{
		p_card . setforeground(k_blue);
		p_card . fillrect(OXTRectangleMake(2, 3, 10, 8), false);
		p_card . drawrect(OXTRectangleMake(2, 3, 10, 8), false);
		OXTRectangle t_rects[] = {OXTRectangleMake(0, 0, 1, 1), OXTRectangleMake(5, 5, 2, 3)};
		p_card . fillrects(t_rects, 2);
		// (inside of a border)
		p_card . setlineatts(4, LineSolid, CapButt, JoinMiter);
		p_card . fillrect(OXTRectangleMake(2, 3, 20, 18), true);
		p_card . drawrect(OXTRectangleMake(2, 3, 20, 18), true);
		// (as thin as a line)
		p_card . setlineatts(0, LineSolid, CapButt, JoinMiter);
		p_card . drawrect(OXTRectangleMake(2, 3, 20, 1), false);
		p_card . drawrect(OXTRectangleMake(2, 3, 1, 20), false);
		// (nothing at all)
		p_card . drawrect(OXTRectangleMake(2, 3, 0, 20), false);
	}), Lines({
		"fill from 2,3 to 12,3 to 12,11 to 2,11 close; #0000ff",
		"stroke from 2.5,3.5 to 11.5,3.5 to 11.5,10.5 to 2.5,10.5 close; #0000ff; 1 butt miter 10",
		"fill from 0,0 to 1,0 to 1,1 to 0,1 close; #0000ff",
		"fill from 5,5 to 7,5 to 7,8 to 5,8 close; #0000ff",
		"fill from 4,5 to 20,5 to 20,19 to 4,19 close; #0000ff",
		// (its line is 4 wide, and reaches the edges of the 20 by 18)
		"stroke from 4,5 to 20,5 to 20,19 to 4,19 close; #0000ff; 4 butt miter 10",
		"stroke from 2.5,3.5 to 21.5,3.5; #0000ff; 1 butt miter 10",
		"stroke from 2.5,3.5 to 2.5,22.5; #0000ff; 1 butt miter 10",
		"stroke; #0000ff; 1 butt miter 10",
	}));
}

TEST_F(printed_drawing, polygons)
{
	EXPECT_EQ(printed([](OXTContext& p_card)
	{
		p_card . setforeground(k_green);
		OXTPoint t_points[] = {{10, 2}, {30, 25}, {4, 20}};
		p_card . fillpolygon(t_points, 3);
		p_card . setlineatts(0, LineSolid, CapButt, JoinMiter);
		p_card . drawlines(t_points, 3, true);
	}), Lines({
		"fill from 10.5,2.5 to 30.5,25.5 to 4.5,20.5 close; #008000",
		"stroke from 10.5,2.5 to 30.5,25.5 to 4.5,20.5 close; #008000; 1 butt miter 10",
	}));
}

TEST_F(printed_drawing, round_shapes)
{
	EXPECT_EQ(printed([](OXTContext& p_card)
	{
		p_card . fillroundrect(OXTRectangleMake(0, 0, 20, 20), 20, false);
		p_card . drawroundrect(OXTRectangleMake(0, 0, 21, 21), 10, false);
		// (the corners of this one are 7.5)
		p_card . drawroundrect(OXTRectangleMake(0, 0, 31, 31), 15, false);
		p_card . fillarc(OXTRectangleMake(0, 0, 20, 10), 0, 360, false);
		p_card . fillarc(OXTRectangleMake(0, 0, 20, 10), 90, 90, false);
		p_card . drawarc(OXTRectangleMake(0, 0, 21, 11), 0, 360, false);
		p_card . drawarc(OXTRectangleMake(0, 0, 21, 11), 90, 90, false);
		p_card . drawsegment(OXTRectangleMake(0, 0, 21, 11), 90, 90, false);
		// (inside of a border)
		p_card . setlineatts(4, LineSolid, CapButt, JoinBevel);
		p_card . fillroundrect(OXTRectangleMake(0, 0, 24, 24), 20, true);
		p_card . drawroundrect(OXTRectangleMake(0, 0, 25, 25), 20, true);
		p_card . fillarc(OXTRectangleMake(0, 0, 24, 14), 90, 90, true);
		p_card . drawarc(OXTRectangleMake(0, 0, 25, 15), 90, 90, true);
		p_card . drawsegment(OXTRectangleMake(0, 0, 25, 15), 90, 90, true);
	}), Lines({
		"fill from 10,0 curve 15.5,0 20,4.5 20,10 to 20,10 curve 20,15.5 15.5,20 10,20 to 10,20 curve 4.5,20 0,15.5 0,10 to 0,10 curve 0,4.5 4.5,0 10,0 close; #000000",
		"stroke from 15.5,0.5 curve 18,0.5 20.5,3 20.5,5.5 to 20.5,15.5 curve 20.5,18 18,20.5 15.5,20.5 to 5.5,20.5 curve 3,20.5 0.5,18 0.5,15.5 to 0.5,5.5 curve 0.5,3 3,0.5 5.5,0.5 close; #000000; 1 butt miter 10",
		"stroke from 23,0.5 curve 27,0.5 30.5,4 30.5,8 to 30.5,23 curve 30.5,27 27,30.5 23,30.5 to 8,30.5 curve 4,30.5 0.5,27 0.5,23 to 0.5,8 curve 0.5,4 4,0.5 8,0.5 close; #000000; 1 butt miter 10",
		"fill from 20,5 curve 20,2.5 15.5,0 10,0 curve 4.5,0 0,2 0,4.5 curve 0,7 4,10 9.5,10 curve 15,10 20,7.5 20,5 to 10,5 close; #000000",
		"fill from 10,0 curve 4.5,0 0,2 0,4.5 to 10,5 close; #000000",
		"stroke from 20.5,5.5 curve 20.5,3 16,0.5 10.5,0.5 curve 5,0 0.5,2.5 0.5,5 curve 0,7.5 4.5,10.5 10,10.5 curve 15.5,10.5 20.5,8 20.5,5.5 close; #000000; 1 butt miter 10",
		"stroke from 10.5,0.5 curve 5,0 0.5,2.5 0.5,5; #000000; 1 butt miter 10",
		"stroke from 10.5,0.5 curve 5,0 0.5,2.5 0.5,5 to 10.5,5.5 close; #000000; 1 butt miter 10",
		"fill from 12,2 curve 17.5,2 22,6.5 22,12 to 22,12 curve 22,17.5 17.5,22 12,22 to 12,22 curve 6.5,22 2,17.5 2,12 to 2,12 curve 2,6.5 6.5,2 12,2 close; #000000",
		"stroke from 13,2 curve 18.5,2 23,6.5 23,12 to 23,13 curve 23,18.5 18.5,23 13,23 to 12,23 curve 6.5,23 2,18.5 2,13 to 2,12 curve 2,6.5 6.5,2 12,2 close; #000000; 4 butt bevel",
		"fill from 12,2 curve 6.5,1.5 2,4 2,6.5 to 12,7 close; #000000",
		"stroke from 12.5,2 curve 7,1.5 2,4 2,7; #000000; 4 butt bevel",
		"stroke from 12.5,2 curve 7,1.5 2,4 2,7 to 12.5,7.5 close; #000000; 4 butt bevel",
	}));
}

// There is nothing inside of a border that is thicker than the shape (its width went below
// nothing, and came out as 65,530 or so). The border of a rectangle is a line then, where the
// screen has it, and there is nothing to be seen of an oval, as on the screen
TEST_F(printed_drawing, shapes_thinner_than_their_border)
{
	EXPECT_EQ(printed([](OXTContext& p_card)
	{
		p_card . setlineatts(8, LineSolid, CapButt, JoinMiter);
		p_card . fillrect(OXTRectangleMake(2, 3, 5, 20), true);
		p_card . drawrect(OXTRectangleMake(2, 3, 20, 5), true);
		p_card . drawrect(OXTRectangleMake(2, 3, 8, 20), true);
		p_card . drawrect(OXTRectangleMake(2, 3, 7, 8), true);
		p_card . fillroundrect(OXTRectangleMake(2, 3, 5, 20), 4, true);
		p_card . drawroundrect(OXTRectangleMake(2, 3, 20, 5), 4, true);
		p_card . fillarc(OXTRectangleMake(2, 3, 5, 20), 0, 360, true);
		p_card . drawarc(OXTRectangleMake(2, 3, 20, 5), 90, 90, true);
		p_card . drawarc(OXTRectangleMake(2, 3, 20, 8), 0, 360, true);
		p_card . setlineatts(5, LineSolid, CapButt, JoinMiter);
		p_card . fillrect(OXTRectangleMake(2, 3, 20, 5), true);
		p_card . drawrect(OXTRectangleMake(2, 3, 20, 5), true);
		p_card . drawrect(OXTRectangleMake(2, 3, 3, 20), true);
		p_card . drawarc(OXTRectangleMake(2, 3, 20, 5), 0, 360, true);
	}), Lines({
		"fill; #000000",
		"stroke from 6,7 to 18,7; #000000; 8 butt miter 10",
		"stroke from 6,7 to 6,19; #000000; 8 butt miter 10",
		"stroke; #000000; 8 butt miter 10",
		"fill; #000000",
		"stroke from 6,7 to 18,7; #000000; 8 butt miter 10",
		"fill; #000000",
		"stroke; #000000; 8 butt miter 10",
		"stroke; #000000; 8 butt miter 10",
		"fill; #000000",
		"stroke from 4.5,5.5 to 19.5,5.5; #000000; 5 butt miter 10",
		"stroke from 4.5,5.5 to 4.5,20.5; #000000; 5 butt miter 10",
		"stroke; #000000; 5 butt miter 10",
	}));
}

TEST_F(printed_drawing, paths)
{
	EXPECT_EQ(printed([](OXTContext& p_card)
	{
		p_card . setforeground(k_red);
		// A star, whose middle belongs to it or not as its fill rule says
		OXTPoint t_points[] = {{20, 2}, {28, 28}, {4, 12}, {36, 12}, {12, 28}};
		OXTPath *t_star = OXTPath::create_polypolygon(t_points, 5, true);
		p_card . fillpath(t_star, true);
		p_card . fillpath(t_star, false);
		p_card . setlineatts(3, LineSolid, CapButt, JoinRound);
		p_card . drawpath(t_star);
		t_star -> release();
	}), Lines({
		"fill evenodd from 20.5,2.5 to 28.5,28.5 to 4.5,12.5 to 36.5,12.5 to 12.5,28.5 close; #ff0000",
		"fill from 20.5,2.5 to 28.5,28.5 to 4.5,12.5 to 36.5,12.5 to 12.5,28.5 close; #ff0000",
		"stroke from 20.5,2.5 to 28.5,28.5 to 4.5,12.5 to 36.5,12.5 to 12.5,28.5 close; #ff0000; 3 butt round",
	}));
}

TEST_F(printed_drawing, a_card_goes_to_its_place_on_the_page)
{
	Drawing t_draw = [](OXTContext& p_card)
	{
		p_card . drawline(10, 5, 20, 5);
		p_card . setclip(OXTRectangleMake(12, 0, 4, 100));
		p_card . drawline(10, 6, 20, 6);
		p_card . cliprect(OXTRectangleMake(0, 0, 14, 10));
		EXPECT_EQ(p_card . getclip() . width, 2);
		p_card . drawline(10, 7, 20, 7);
		p_card . clearclip();
		p_card . save();
		p_card . cliprect(OXTRectangleMake(0, 0, 14, 10));
		p_card . drawline(10, 8, 20, 8);
		p_card . restore();
		p_card . drawline(10, 9, 20, 9);
	};
	// The part from 10,5 to 30,25, twice as large, at 100,200
	EXPECT_EQ(printed(t_draw, {10, 5, 30, 25}, {100, 200, 140, 240}), Lines({
		"stroke from 10.5,5.5 to 20.5,5.5; #000000; 1 butt miter 10 by 2,0,0,2 at 80,190 in 100,200,140,240",
		"stroke from 10.5,6.5 to 20.5,6.5; #000000; 1 butt miter 10 by 2,0,0,2 at 80,190 in 104,190,112,390",
		"stroke from 10.5,7.5 to 20.5,7.5; #000000; 1 butt miter 10 by 2,0,0,2 at 80,190 in 104,190,108,210",
		"stroke from 10.5,8.5 to 20.5,8.5; #000000; 1 butt miter 10 by 2,0,0,2 at 80,190 in 100,200,108,210",
		"stroke from 10.5,9.5 to 20.5,9.5; #000000; 1 butt miter 10 by 2,0,0,2 at 80,190 in 100,200,140,240",
	}));
	// (what lies beside the page is left out)
	EXPECT_EQ(printed([](OXTContext& p_card)
	{
		p_card . drawline(10, 5, 20, 5);
	}, {0, 0, 40, 30}, {600, 780, 640, 810}), Lines({
		"stroke from 10.5,5.5 to 20.5,5.5; #000000; 1 butt miter 10 at 600,780 in 600,780,612,792",
	}));
}

TEST_F(printed_drawing, groups)
{
	paper . groups = true;
	EXPECT_EQ(printed([](OXTContext& p_card)
	{
		// An object that hides what is behind it, and one that is all of one thing, need no group
		p_card . setopacity(255);
		p_card . setfunction(GXcopy);
		p_card . begin(false);
		p_card . drawline(0, 0, 10, 0);
		p_card . begin(true);
		p_card . drawline(0, 1, 10, 1);
		p_card . end();
		p_card . end();
		// One that is seen through, in a part of the card
		p_card . save();
		p_card . setclip(OXTRectangleMake(5, 6, 20, 10));
		p_card . setopacity(51);
		p_card . begin(false);
		p_card . setopacity(255);
		p_card . drawline(0, 2, 10, 2);
		p_card . end();
		p_card . restore();
		// One with an ink, and one in it
		p_card . setfunction(GXblendMultiply);
		p_card . begin(true);
		p_card . setfunction(GXblendSrcOver);
		p_card . drawline(0, 3, 10, 3);
		p_card . setopacity(102);
		p_card . begin(true);
		p_card . setopacity(255);
		p_card . drawline(0, 4, 10, 4);
		p_card . end();
		p_card . drawline(0, 5, 10, 5);
		p_card . end();
	}), Lines({
		"stroke from 0.5,0.5 to 10.5,0.5; #000000; 1 butt miter 10",
		"stroke from 0.5,1.5 to 10.5,1.5; #000000; 1 butt miter 10",
		"group ink 2 at 0.2 in 5,6,25,16",
		"stroke from 0.5,2.5 to 10.5,2.5; #000000; 1 butt miter 10 in 5,6,25,16",
		"grouped",
		"group ink 12 at 1",
		"stroke from 0.5,3.5 to 10.5,3.5; #000000; 1 butt miter 10",
		"group ink 2 at 0.4",
		"stroke from 0.5,4.5 to 10.5,4.5; #000000; 1 butt miter 10",
		"grouped",
		"stroke from 0.5,5.5 to 10.5,5.5; #000000; 1 butt miter 10",
		"grouped",
	}));
}

TEST_F(printed_drawing, gradients)
{
	paper . gradients = true;
	Gradient t_linear(kOXTGradientKindLinear);
	Gradient t_radial(kOXTGradientKindRadial, 51);
	t_radial . fill . mirror = true;
	t_radial . fill . wrap = true;
	t_radial . fill . repeat = 3;
	Gradient t_diamond(kOXTGradientKindDiamond);
	EXPECT_EQ(printed([&](OXTContext& p_card)
	{
		p_card . setforeground(k_green);
		p_card . setgradient(&t_linear . fill);
		p_card . fillrect(OXTRectangleMake(5, 6, 20, 20), false);
		p_card . setgradient(&t_radial . fill);
		p_card . drawrect(OXTRectangleMake(5, 6, 20, 20), false);
		p_card . setgradient(nullptr);
		p_card . setforeground(k_green);
		p_card . fillrect(OXTRectangleMake(5, 6, 1, 1), false);
		// (of a kind that this printer hasn't)
		p_card . setclip(OXTRectangleMake(5, 6, 20, 20));
		p_card . setgradient(&t_diamond . fill);
		p_card . fillrect(OXTRectangleMake(5, 6, 20, 20), false);
		p_card . setgradient(nullptr);
	}), Lines({
		"fill from 5,6 to 25,6 to 25,26 to 5,26 close; linear 0:#ff0000 1:#0000ff by 20,0,0,20 at 5,6",
		"stroke from 5.5,6.5 to 24.5,6.5 to 24.5,25.5 to 5.5,25.5 close; radial 0:#ff0000 1:#0000ff/0.2 mirrored wrapped 3 times by 20,0,0,20 at 5,6; 1 butt miter 10",
		"fill from 5,6 to 6,6 to 6,7 to 5,7 close; #008000",
		"picture 80,80 with holes by 0.25,0,0,0.25 at 5,6 in 5,6,25,26",
	}));
}

TEST_F(printed_drawing, patterns)
{
	OXTGImageRef t_tile = image_of(8, 6);
	OXTGRaster t_raster;
	ASSERT_TRUE(OXTGImageGetRaster(t_tile, t_raster));
	OXTPatternRef t_pattern = nil;
	ASSERT_TRUE(OXTPatternCreate(t_raster, 1, kOXTGImageFilterNone, t_pattern));
	Drawing t_draw = [&](OXTContext& p_card)
	{
		p_card . setclip(OXTRectangleMake(4, 5, 20, 10));
		p_card . setforeground(k_red);
		p_card . setfillstyle(FillTiled, t_pattern, 3, 2);
		uint2 t_style;
		OXTPatternRef t_set;
		int2 t_x, t_y;
		p_card . getfillstyle(t_style, t_set, t_x, t_y);
		EXPECT_EQ(t_style, FillTiled);
		EXPECT_EQ(t_set, t_pattern);
		EXPECT_EQ(numbers({(double)t_x, (double)t_y}), "3,2");
		p_card . fillrect(OXTRectangleMake(4, 5, 20, 10), false);
		p_card . setforeground(k_blue);
		p_card . setfillstyle(FillSolid, nil, 0, 0);
		p_card . fillrect(OXTRectangleMake(4, 5, 1, 1), false);
	};
	EXPECT_EQ(printed(t_draw), Lines({
		"picture 80,40 with holes by 0.25,0,0,0.25 at 4,5 in 4,5,24,15",
		"fill from 4,5 to 5,5 to 5,6 to 4,6 close; #0000ff in 4,5,24,15",
	}));
	paper . patterns = true;
	EXPECT_EQ(printed(t_draw), Lines({
		"fill from 4,5 to 24,5 to 24,15 to 4,15 close; pattern 8,6 at 3,2 in 4,5,24,15",
		"fill from 4,5 to 5,5 to 5,6 to 4,6 close; #0000ff in 4,5,24,15",
	}));
	ASSERT_EQ(paper . pictures . size(), 0u);
	OXTPatternRelease(t_pattern);
	OXTGImageRelease(t_tile);
}

// An object that has a pattern for its background can have a colour for what comes after that
TEST_F(printed_drawing, a_colour_after_a_pattern)
{
	paper . patterns = true;
	OXTGImageRef t_tile = image_of(8, 6);
	OXTGRaster t_raster;
	ASSERT_TRUE(OXTGImageGetRaster(t_tile, t_raster));
	OXTPatternRef t_pattern = nil;
	ASSERT_TRUE(OXTPatternCreate(t_raster, 1, kOXTGImageFilterNone, t_pattern));
	EXPECT_EQ(printed([&](OXTContext& p_card)
	{
		p_card . setforeground(k_red);
		p_card . setfillstyle(FillTiled, t_pattern, 3, 2);
		p_card . fillrect(OXTRectangleMake(4, 5, 20, 10), false);
		p_card . setfillstyle(FillSolid, nil, 0, 0);
		p_card . fillrect(OXTRectangleMake(4, 5, 1, 1), false);
		p_card . setfillstyle(FillTiled, t_pattern, 3, 2);
		p_card . fillrect(OXTRectangleMake(4, 5, 20, 10), false);
		p_card . setforeground(k_red);
		p_card . fillrect(OXTRectangleMake(4, 5, 1, 1), false);
	}), Lines({
		"fill from 4,5 to 24,5 to 24,15 to 4,15 close; pattern 8,6 at 3,2",
		"fill from 4,5 to 5,5 to 5,6 to 4,6 close; #ff0000",
		"fill from 4,5 to 24,5 to 24,15 to 4,15 close; pattern 8,6 at 3,2",
		"fill from 4,5 to 5,5 to 5,6 to 4,6 close; #ff0000",
	}));
	OXTPatternRelease(t_pattern);
	OXTGImageRelease(t_tile);
}

// Where the printer can't do a thing, the picture that it gets instead is what the screen shows
TEST_F(printed_drawing, a_picture_of_what_the_screen_shows)
{
	paper . clear_pictures = true;
	CardDrawings t_card;
	for(auto& t_drawing : t_card . drawings)
		EXPECT_EQ(difference(mixed(seen_through(t_drawing . draw)), shown(seen_through(t_drawing . draw))), "") << t_drawing . name;
}

// What the printer has drawn itself is in the picture of a thing above it too
TEST_F(printed_drawing, a_picture_has_what_lies_under_it)
{
	paper . clear_pictures = true;
	Gradient t_gradient(kOXTGradientKindDiamond, 100);
	Drawing t_draw = [&](OXTContext& p_card)
	{
		draw_object(p_card, 255, GXcopy, [](OXTContext& c)
		{
			c . setlineatts(4, LineSolid, CapButt, JoinMiter);
			c . setmiterlimit(10);
			c . setforeground(k_green);
			c . fillrect(OXTRectangleMake(1, 1, 18, 28), true);
			c . fillroundrect(OXTRectangleMake(20, 1, 18, 13), 8, true);
			c . fillarc(OXTRectangleMake(20, 15, 18, 13), 0, 360, true);
			c . setforeground(k_red);
			c . drawrect(OXTRectangleMake(1, 1, 18, 28), true);
			c . drawroundrect(OXTRectangleMake(20, 1, 18, 13), 8, true);
			c . drawarc(OXTRectangleMake(20, 15, 18, 13), 0, 360, true);
		});
		draw_object(p_card, 255, GXcopy, [&](OXTContext& c)
		{
			c . setgradient(&t_gradient . fill);
			c . setquality(QUALITY_SMOOTH);
			c . fillrect(OXTRectangleMake(5, 5, 30, 20), false);
			c . setgradient(nullptr);
		});
	};
	EXPECT_EQ(difference(mixed(t_draw), shown(t_draw)), "");
	EXPECT_EQ(paper . pictures . size(), 1u);
}

// Something that the printer can't do is in an object that is seen through, which the printer can
TEST_F(printed_drawing, a_picture_in_a_group)
{
	paper . groups = true;
	paper . holes = true;
	paper . clear_pictures = true;
	Gradient t_gradient(kOXTGradientKindDiamond);
	Drawing t_diamond = [&](OXTContext& c)
	{
		c . setgradient(&t_gradient . fill);
		c . setquality(QUALITY_SMOOTH);
		c . fillrect(OXTRectangleMake(5, 5, 20, 20), false);
		c . setgradient(nullptr);
	};
	EXPECT_EQ(printed([&](OXTContext& p_card)
	{
		draw_object(p_card, 255, GXcopy, [](OXTContext& c) { c . setforeground(k_red); c . fillrect(OXTRectangleMake(0, 0, 40, 30), false); });
		draw_object(p_card, 51, GXcopy, [&](OXTContext& c)
		{
			c . setforeground(k_blue);
			c . fillrect(OXTRectangleMake(0, 0, 10, 10), false);
			t_diamond(c);
		});
	}), Lines({
		"fill from 0,0 to 40,0 to 40,30 to 0,30 close; #ff0000",
		"group ink 2 at 0.2",
		"fill from 0,0 to 10,0 to 10,10 to 0,10 close; #0000ff",
		"picture 160,120 with holes by 0.25,0,0,0.25",
		"grouped",
	}));
	ASSERT_EQ(paper . pictures . size(), 1u);
	// (its opacity is that of the group, which the printer sees to)
	EXPECT_EQ(difference(paper . pictures[0], shown(t_diamond)), "");
}

// What is mixed with the colours under it is not apart from them in a group that is seen
// through: all of the group is one picture then
TEST_F(printed_drawing, an_ink_and_an_effect_in_a_group)
{
	paper . groups = true;
	paper . holes = true;
	paper . clear_pictures = true;

	OXTBitmapEffects t_glow;
	memset(&t_glow, 0, sizeof(t_glow));
	t_glow . mask = kOXTBitmapEffectTypeOuterGlowBit;
	OXTGlowEffect& t_outer_glow = t_glow . effects[kOXTBitmapEffectTypeOuterGlow] . glow;
	t_outer_glow . color = 0xFFFFFF00;
	t_outer_glow . size = 5;
	t_outer_glow . spread = 80;

	Drawing t_square = [](OXTContext& c) { c . setforeground(k_red); c . fillrect(OXTRectangleMake(10, 10, 12, 10), false); };
	auto t_seen_through = [](const Drawing& p_above) -> Drawing
	{
		return [p_above](OXTContext& p_card)
		{
			draw_object(p_card, 255, GXcopy, [](OXTContext& c) { c . setforeground(k_green); c . fillrect(OXTRectangleMake(0, 0, 40, 30), false); });
			draw_object(p_card, 100, GXcopy, [&](OXTContext& c)
			{
				c . setforeground(k_blue);
				c . fillrect(OXTRectangleMake(0, 0, 20, 20), false);
				p_above(c);
			});
		};
	};

	// (no printer has this ink)
	Drawing t_with_ink = t_seen_through([&](OXTContext& c) { draw_object(c, 255, GXaddOver, t_square); });
	EXPECT_EQ(printed(t_with_ink), Lines({
		"fill from 0,0 to 40,0 to 40,30 to 0,30 close; #008000",
		"picture 160,120 with holes by 0.25,0,0,0.25",
	}));
	ASSERT_EQ(paper . pictures . size(), 1u);
	EXPECT_EQ(difference(paper . pictures[0], shown(t_with_ink)), "");

	for (auto t_mode : {kOXTBitmapEffectBlendModeNormal, kOXTBitmapEffectBlendModeMultiply})
	{
		t_outer_glow . blend_mode = t_mode;
		Drawing t_with_glow = [&](OXTContext& c)
		{
			if (c . begin_with_effects(&t_glow, OXTRectangleMake(10, 10, 12, 10)))
			{
				t_square(c);
				c . end();
			}
		};
		Lines t_lines = printed(t_seen_through(t_with_glow));
		ASSERT_EQ(paper . pictures . size(), 1u);
		if (t_mode == kOXTBitmapEffectBlendModeNormal)
		{
			// it is as it would be on nothing, and the printer lays it over the rest of the group
			EXPECT_EQ(t_lines . size(), 5u);
			EXPECT_EQ(t_lines[1], "group ink 2 at 0.392157");
			EXPECT_EQ(t_lines . back(), "grouped");
		}
		else
		{
			EXPECT_EQ(t_lines . size(), 2u);
			EXPECT_EQ(difference(paper . pictures[0], shown(t_seen_through(t_with_glow))), "");
		}
	}
}

// A link is a place on the page, whether the printer draws the text there or gets a picture
TEST_F(printed_drawing, links_in_a_picture)
{
	paper . clear_pictures = true;
	EXPECT_EQ(printed([](OXTContext& p_card)
	{
		draw_object(p_card, 200, GXcopy, [](OXTContext& c)
		{
			c . drawlink(OXTSTR("first"), OXTRectangleMake(3, 4, 20, 8));
			draw_object(c, 200, GXcopy, [](OXTContext& d) { d . drawlink(OXTSTR("second"), OXTRectangleMake(3, 14, 20, 8)); });
			c . fillrect(OXTRectangleMake(0, 0, 40, 30), false);
		});
	}), Lines({
		"picture 160,120 clear by 0.25,0,0,0.25",
		"link first of type 0 in 3,4,23,12",
		"link second of type 0 in 3,14,23,22",
	}));
}

// A line of one point is a dot with corners, as large as the line is wide (MM-2013-11-21:
// [[ Bug 11395 ]])
TEST_F(printed_drawing, a_dot)
{
	OXTPoint t_point = {10, 12};
	EXPECT_EQ(printed([&t_point](OXTContext& p_card)
	{
		p_card . setforeground(k_red);
		p_card . drawlines(&t_point, 1, false);
		p_card . setlineatts(5, LineSolid, CapRound, JoinRound);
		p_card . drawlines(&t_point, 1, true);
		p_card . setlineatts(4, LineSolid, CapRound, JoinRound);
		p_card . drawlines(&t_point, 1, false);
	}), Lines({
		"fill from 10,12 to 11,12 to 11,13 to 10,13 close; #ff0000",
		"fill from 8,10 to 13,10 to 13,15 to 8,15 close; #ff0000",
		"fill from 8.5,10.5 to 12.5,10.5 to 12.5,14.5 to 8.5,14.5 close; #ff0000",
	}));

	// (the screen makes it a quarter of a pixel larger)
	paper . clear_pictures = true;
	Drawing t_dot = [&t_point](OXTContext& c) { c . setlineatts(5, LineSolid, CapRound, JoinRound); c . drawlines(&t_point, 1, false); };
	Drawing t_square = [](OXTContext& c) { c . fillrect(OXTRectangleMake(8, 10, 5, 5), false); };
	EXPECT_EQ(difference(mixed(seen_through(t_dot)), shown(seen_through(t_square))), "");
}

TEST_F(printed_drawing, pictures)
{
	OXTGImageRef t_opaque = image_of(12, 9);
	OXTGImageRef t_with_holes = image_of(12, 9, [](uint32_t x, uint32_t y) { return (x + y) % 3 == 0 ? 0 : 255; });
	OXTGImageRef t_clear = image_of(12, 9, [](uint32_t x, uint32_t y) { return (uint8_t)(x * y); });
	char t_data[] = "(its file)";
	OXTImageDescriptor t_jpeg = descriptor_of(t_opaque);
	t_jpeg . data_type = kOXTImageDataJPEG;
	t_jpeg . data_bits = t_data;
	t_jpeg . data_size = 10;
	OXTImageDescriptor t_turned = descriptor_of(t_opaque);
	t_turned . has_transform = true;
	t_turned . transform = OXTGAffineTransformMake(0, 2, -2, 0, 10, 0);

	Drawing t_draw = [&](OXTContext& p_card)
	{
		p_card . drawimage(descriptor_of(t_opaque), 0, 0, 12, 9, 3, 4);
		// (a part of it, that is cut off by the card too)
		p_card . drawimage(descriptor_of(t_opaque), 2, 1, 8, 7, 35, 4);
		p_card . drawimage(t_turned, 0, 0, 20, 20, 5, 6);
		p_card . drawimage(descriptor_of(t_with_holes), 0, 0, 12, 9, 3, 4);
		p_card . drawimage(descriptor_of(t_clear), 0, 0, 12, 9, 3, 4);
		p_card . drawimage(t_jpeg, 0, 0, 12, 9, 3, 4);
	};
	paper . holes = true;
	paper . clear_pictures = true;
	EXPECT_EQ(printed(t_draw), Lines({
		"picture 12,9 at 3,4 in 3,4,15,13",
		"picture 12,9 at 33,3 in 35,4,40,11",
		"picture 12,9 by 0,-2,2,0 at 15,6 in 5,6,25,26",
		"picture 12,9 with holes at 3,4 in 3,4,15,13",
		"picture 12,9 clear at 3,4 in 3,4,15,13",
		"picture 12,9 at 3,4 in 3,4,15,13",
	}));
	ASSERT_EQ(paper . pictures . size(), 6u);
	EXPECT_EQ(paper . pictures[4] . Cover(5, 6), 30);

	paper . jpegs = true;
	paper . holes = false;
	paper . clear_pictures = false;
	EXPECT_EQ(printed(t_draw), Lines({
		"picture 12,9 at 3,4 in 3,4,15,13",
		"picture 12,9 at 33,3 in 35,4,40,11",
		"picture 12,9 by 0,-2,2,0 at 15,6 in 5,6,25,26",
		"picture 48,36 with holes by 0.25,0,0,0.25 at 3,4 in 3,4,15,13",
		"picture 48,36 with holes by 0.25,0,0,0.25 at 3,4 in 3,4,15,13",
		"picture 12,9 jpeg (its file) at 3,4 in 3,4,15,13",
	}));
	OXTGImageRelease(t_opaque);
	OXTGImageRelease(t_with_holes);
	OXTGImageRelease(t_clear);
}

// What a widget draws comes as a picture with four dots for each of its own, as other pictures
// have on paper
TEST_F(printed_drawing, what_draws_on_a_picture_itself)
{
	paper . clear_pictures = true;
	EXPECT_EQ(printed([](OXTContext& p_card)
	{
		p_card . setclip(OXTRectangleMake(5, 6, 10, 8));
		OXTGContextRef t_context = nil;
		ASSERT_TRUE(p_card . lockgcontext(t_context));
		OXTGContextSetFillRGBAColor(t_context, 1, 0, 0, 0.5);
		OXTGContextAddRectangle(t_context, OXTGRectangleMake(6, 7, 100, 100));
		OXTGContextFill(t_context);
		p_card . unlockgcontext(t_context);
		EXPECT_EQ(p_card . getclip() . width, 10);
	}), Lines({"picture 40,32 clear by 0.25,0,0,0.25 at 5,6 in 5,6,15,14"}));
	ASSERT_EQ(paper . pictures . size(), 1u);
	EXPECT_EQ(paper . pictures[0] . Cover(3, 3), 0);
	EXPECT_EQ(paper . pictures[0] . Cover(4, 4), 127);
	EXPECT_EQ(paper . pictures[0] . Cover(39, 31), 127);
}

// Pictures for screens with more pixels ("name@2x.png") are as large as the plain ones, and one
// with a centre grows in its centre only
TEST_F(printed_drawing, pictures_with_a_density_or_a_centre)
{
	OXTGImageRef t_image = image_of(12, 9);
	OXTImageDescriptor t_dense = descriptor_of(t_image);
	t_dense . x_scale = 2;
	t_dense . y_scale = 3;
	OXTImageDescriptor t_turned = t_dense;
	t_turned . has_transform = true;
	t_turned . transform = OXTGAffineTransformMake(0, 2, -2, 0, 10, 0);
	OXTImageDescriptor t_centred = descriptor_of(t_image);
	t_centred . has_transform = true;
	t_centred . transform = OXTGAffineTransformMake(2, 0, 0, 2, 0, 0);
	t_centred . has_center = true;
	t_centred . center = OXTGRectangleMake(4, 3, 4, 3);
	EXPECT_EQ(printed([&](OXTContext& p_card)
	{
		p_card . drawimage(t_dense, 0, 0, 6, 3, 3, 4);
		p_card . drawimage(t_turned, 0, 0, 20, 20, 3, 4);
		p_card . drawimage(t_centred, 0, 0, 24, 18, 3, 4);
	}), Lines({
		"picture 12,9 by 0.5,0,0,0.333333 at 3,4 in 3,4,9,7",
		"picture 12,9 by 0,-0.666667,1,0 at 13,4 in 3,4,23,24",
		"picture 96,72 with holes by 0.25,0,0,0.25 at 3,4 in 3,4,27,22",
	}));
	OXTGImageRelease(t_image);
}

// (where there is nothing to draw on, the widget is passed over)
TEST_F(printed_drawing, a_widget_beside_the_page)
{
	EXPECT_EQ(printed([](OXTContext& p_card)
	{
		p_card . save();
		p_card . cliprect(OXTRectangleMake(5, 6, 0, 0));
		OXTGContextRef t_context = nil;
		if (p_card . lockgcontext(t_context))
			p_card . unlockgcontext(t_context);
		p_card . restore();
		p_card . fillrect(OXTRectangleMake(1, 2, 3, 4), false);
	}), Lines({"fill from 1,2 to 4,2 to 4,6 to 1,6 close; #000000"}));
}

TEST_F(printed_drawing, links_of_a_field)
{
	EXPECT_EQ(printed([](OXTContext& p_card)
	{
		p_card . drawlink(OXTSTR("https://example.org/"), OXTRectangleMake(3, 4, 20, 8));
		OXTAutoStringRef t_name;
		const unichar_t k_name[] = {0x5E9, 0x5DC};
		ASSERT_TRUE(OXTStringCreateWithChars(k_name, 2, &t_name));
		p_card . drawlink(*t_name, OXTRectangleMake(30, 4, 20, 8));
	}), Lines({
		"link https://example.org/ of type 0 in 3,4,23,12",
		"link \xD7\xA9\xD7\x9C of type 0 in 30,4,50,12",
	}));
}

////////////////////////////////////////////////////////////////////////////////

// Text, which the printer gets letter by letter, with the characters that they are for

#if defined(_LINUX_DESKTOP)

extern "C" int initialise_weak_link_glib();
extern "C" int initialise_weak_link_gobject();

class printed_text: public printed_drawing
{
protected:
	void SetUp() override
	{
		printed_drawing::SetUp();
		ASSERT_TRUE(OXTSInitialize());
		X_initialize_names();
		// (Pango is loaded with the list of fonts)
		ASSERT_TRUE(initialise_weak_link_glib() != 0 && initialise_weak_link_gobject() != 0);
		OXTGraphicsInitialize();
		ASSERT_TRUE(OXTFontInitialize());
		ASSERT_TRUE(OXTFontCreate(OXTNAME("DejaVu Sans"), kOXTFontStyleBold, 9, m_font));
	}

	void TearDown() override
	{
		OXTFontRelease(m_font);
		OXTFontFinalize();
		OXTGraphicsFinalize();
		OXTU_finalize_names();
		printed_drawing::TearDown();
	}

	OXTStringRef string(std::initializer_list<unichar_t> p_characters)
	{
		OXTStringRef t_string = nil;
		EXPECT_TRUE(OXTStringCreateWithChars(p_characters . begin(), p_characters . size(), t_string));
		return t_string;
	}

	OXTFontRef m_font = nil;
};

TEST_F(printed_text, text)
{
	OXTAutoStringRef t_hebrew;
	t_hebrew . Give(string({0x5E9, 0x5DC, 0x5D5, 0x5DD, ' ', '1', '2'}));
	EXPECT_EQ(printed([&](OXTContext& p_card)
	{
		p_card . setforeground(k_red);
		p_card . drawtext(3, 14, OXTSTR("Office"), m_font, false, kOXTDrawTextNoBreak);
		p_card . setforeground(k_blue);
		p_card . drawtext_substring(3.5, 24, OXTSTR("Office"), OXTRangeMake(1, 3), m_font, false, kOXTDrawTextBreak);
		p_card . drawtext(3, 28, *t_hebrew, m_font, false, kOXTDrawTextNoBreak, kOXTDrawTextDirectionRTL);
		// (nothing at all)
		p_card . drawtext(3, 14, kOXTEmptyString, m_font, false);
	}), Lines({
		"text Office; #ff0000; 9 at 3,14",
		"text ffi; #0000ff; 9 at 3.5,24",
		"text 12; #0000ff; 9 at 3,28",
		"text \xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D ; #0000ff; 9 at 3,28",
	}));
}

TEST_F(printed_text, a_picture_of_what_the_screen_shows)
{
	paper . clear_pictures = true;
	OXTAutoStringRef t_hebrew;
	t_hebrew . Give(string({0x5E9, 0x5DC, 0x5D5, 0x5DD, ' ', '1', '2'}));
	struct
	{
		const char *name;
		Drawing draw;
	}
	k_drawings[] =
	{
		{"a word", [&](OXTContext& c) { c . setforeground(k_red); c . drawtext(3, 14, OXTSTR("Office"), m_font, false, kOXTDrawTextNoBreak); }},
		{"a word that begins between two points", [&](OXTContext& c) { c . drawtext(3.5, 14, OXTSTR("Office"), m_font, false, kOXTDrawTextNoBreak); }},
		{"a word that is written from right to left", [&](OXTContext& c) { c . drawtext(3, 14, *t_hebrew, m_font, false, kOXTDrawTextNoBreak, kOXTDrawTextDirectionRTL); }},
		{"a word on a colour of its own", [&](OXTContext& c) { c . setforeground(k_red); c . setbackground(k_green); c . drawtext(3, 14, OXTSTR("Office"), m_font, true, kOXTDrawTextNoBreak); }},
	};
	for(auto& t_drawing : k_drawings)
	{
		CardPicture t_shown = shown(seen_through(t_drawing . draw));
		int t_drawn = 0;
		for(uint32_t t_pixel : t_shown . pixels)
			t_drawn += t_pixel != 0;
		EXPECT_GT(t_drawn, 1000) << t_drawing . name;
		EXPECT_EQ(difference(mixed(seen_through(t_drawing . draw)), t_shown), "") << t_drawing . name;
	}
}

#endif

////////////////////////////////////////////////////////////////////////////////

// Nothing of a card, a line of it, and a card made as small as nothing: there is no scale
// for them
TEST_F(printed_drawing, nothing_of_a_card)
{
	Drawing t_draw = [](OXTContext& p_card) { p_card . fillrect(OXTRectangleMake(0, 0, 40, 30), false); p_card . drawline(1, 2, 30, 20); };
	for(OXTPrinterRectangle t_rect : {OXTPrinterRectangle{10, 10, 10, 10}, {10, 10, 30, 10}, {10, 10, 10, 30}})
	{
		EXPECT_EQ(printed(t_draw, t_rect, t_rect), Lines());
		EXPECT_EQ(printed(t_draw, t_rect), Lines());
		EXPECT_EQ(printed(t_draw, {0, 0, 40, 30}, t_rect), Lines());
	}
}

// (Only a damaged stack has such dashes. cairo takes none of them)
TEST_F(printed_drawing, dashes_without_a_length)
{
	EXPECT_EQ(printed([](OXTContext& p_card)
	{
		uint1 t_dashes[2] = {0, 0};
		p_card . setlineatts(2, LineOnOffDash, CapRound, JoinMiter);
		p_card . setdashes(0, t_dashes, 2);
		p_card . drawline(1, 2, 3, 4);
	}), Lines({"stroke from 1.5,2.5 to 3.5,4.5; #000000; 2 round miter 10"}));
}

// The pages of a job: one is begun by the first thing that is on it

TEST_F(printed_drawing, pages)
{
	Drawing t_line = [](OXTContext& p_card) { p_card . drawline(1, 2, 3, 4); };
	OXTPrinterDevice *t_device = begin();
	EXPECT_EQ(paper . lines, Lines({"document test"}));
	// Two cards on the first page, none on the second, and only a place on the third
	EXPECT_EQ(print(t_device, t_line), PRINTER_RESULT_SUCCESS);
	EXPECT_EQ(print(t_device, [](OXTContext&) {}), PRINTER_RESULT_SUCCESS);
	EXPECT_EQ(print(t_device, t_line), PRINTER_RESULT_SUCCESS);
	EXPECT_EQ(t_device -> Show(), PRINTER_RESULT_SUCCESS);
	EXPECT_EQ(t_device -> Show(), PRINTER_RESULT_SUCCESS);
	EXPECT_EQ(t_device -> Anchor("here", 5.5, 6), PRINTER_RESULT_SUCCESS);
	EXPECT_EQ(t_device -> Link("there", {1, 2, 3, 4}, kOXTPrinterLinkAnchor), PRINTER_RESULT_SUCCESS);
	EXPECT_EQ(t_device -> Bookmark("Chapter 1", 7, 8.5, 2, true), PRINTER_RESULT_SUCCESS);
	EXPECT_EQ(m_printer -> DoEndPrint(t_device), PRINTER_RESULT_SUCCESS);
	EXPECT_EQ(paper . lines, Lines({
		"document test",
		"page 612,792",
		"stroke from 1.5,2.5 to 3.5,4.5; #000000; 1 butt miter 10",
		"stroke from 1.5,2.5 to 3.5,4.5; #000000; 1 butt miter 10",
		"shown",
		"page 612,792",
		"shown",
		"page 612,792",
		"anchor here at 5.5,6",
		"link there of type 1 in 1,2,3,4",
		"bookmark Chapter 1 at 7,8.5 depth 2 closed",
		"shown",
		"finished",
	}));

	// Nothing at all
	paper . lines . clear();
	t_device = begin();
	EXPECT_EQ(m_printer -> DoEndPrint(t_device), PRINTER_RESULT_SUCCESS);
	EXPECT_EQ(paper . lines, Lines({"document test", "finished"}));

	// A link and a bookmark can be the first of a page too
	for(int i = 0; i < 2; i++)
	{
		paper . lines . clear();
		t_device = begin();
		if (i == 0)
			EXPECT_EQ(t_device -> Link("there", {1, 2, 3, 4}, kOXTPrinterLinkURI), PRINTER_RESULT_SUCCESS);
		else
			EXPECT_EQ(t_device -> Bookmark("Chapter 1", 7, 8.5, 0, false), PRINTER_RESULT_SUCCESS);
		EXPECT_EQ(m_printer -> DoEndPrint(t_device), PRINTER_RESULT_SUCCESS);
		EXPECT_EQ(paper . lines, Lines({
			"document test",
			"page 612,792",
			i == 0 ? "link there of type 2 in 1,2,3,4" : "bookmark Chapter 1 at 7,8.5 depth 0",
			"shown",
			"finished",
		}));
	}
}

TEST_F(printed_drawing, a_page_is_as_the_printer_is_set)
{
	OXTPrinter *t_printer = OXTPrintingGetPrinter();
	t_printer -> SetPageSize(300, 200);
	t_printer -> SetPageScale(2);
	OXTPrinterDevice *t_device = begin();
	EXPECT_EQ(t_device -> Show(), PRINTER_RESULT_SUCCESS);
	t_printer -> SetPageOrientation(PRINTER_ORIENTATION_LANDSCAPE);
	EXPECT_EQ(t_device -> Show(), PRINTER_RESULT_SUCCESS);
	t_printer -> SetPageOrientation(PRINTER_ORIENTATION_REVERSE_LANDSCAPE);
	// (the page is 100 by 150 of the units that a card is placed in)
	EXPECT_EQ(print(t_device, [](OXTContext& p_card) { p_card . drawline(1, 2, 3, 4); }, {0, 0, 400, 300}, {0, 0, 400, 300}), PRINTER_RESULT_SUCCESS);
	EXPECT_EQ(m_printer -> DoEndPrint(t_device), PRINTER_RESULT_SUCCESS);
	EXPECT_EQ(paper . lines, Lines({
		"document test",
		"page 300,200 scale 2",
		"shown",
		"page 200,300 scale 2",
		"shown",
		"page 200,300 scale 2",
		"stroke from 1.5,2.5 to 3.5,4.5; #000000; 1 butt miter 10 in 0,0,100,150",
		"shown",
		"finished",
	}));
}

// An object whose pattern is missing is drawn in dots of its two colours, which is for the
// screen's code to do
TEST_F(printed_drawing, a_pattern_that_is_missing)
{
	Drawing t_draw = [](OXTContext& p_card)
	{
		p_card . setforeground(k_red);
		p_card . setfillstyle(FillStippled, nil, 0, 0);
		p_card . fillrect(OXTRectangleMake(0, 0, 40, 30), false);
	};
	EXPECT_EQ(printed(t_draw), Lines({"picture 160,120 with holes by 0.25,0,0,0.25"}));
	ASSERT_EQ(paper . pictures . size(), 1u);
	EXPECT_EQ(difference(paper . pictures[0], shown(t_draw)), "");
}

// Each object is drawn between a save() and a restore(), and what is filled with after them is
// what was before. An object whose pattern is missing has its dots in the colour of what it is
// on, and not in that of the object before it.
TEST_F(printed_drawing, what_is_filled_with_comes_back)
{
	auto t_square = [](OXTContext& p_card, int2 p_x) { p_card . fillrect(OXTRectangleMake(p_x, 0, 5, 5), false); };
	Drawing t_solid = [&](OXTContext& p_card)
	{
		p_card . save();
		p_card . setforeground(k_red);
		t_square(p_card, 0);
		p_card . restore();
		t_square(p_card, 10);
		p_card . setforeground(k_blue);
		p_card . save();
		p_card . setfillstyle(FillStippled, nil, 0, 0);
		p_card . setforeground(k_red);
		p_card . restore();
		t_square(p_card, 20);
		p_card . save();
		p_card . restore();
		t_square(p_card, 30);
	};
	EXPECT_EQ(printed(t_solid), Lines({
		"fill from 0,0 to 5,0 to 5,5 to 0,5 close; #ff0000",
		"fill from 10,0 to 15,0 to 15,5 to 10,5 close; #000000",
		"fill from 20,0 to 25,0 to 25,5 to 20,5 close; #0000ff",
		"fill from 30,0 to 35,0 to 35,5 to 30,5 close; #0000ff",
	}));

	Drawing t_dots = [&](OXTContext& p_card)
	{
		p_card . setforeground(k_blue);
		p_card . save();
		p_card . setforeground(k_red);
		p_card . restore();
		p_card . save();
		p_card . setfillstyle(FillStippled, nil, 0, 0);
		p_card . fillrect(OXTRectangleMake(0, 0, 40, 30), false);
		p_card . restore();
	};
	printed(t_dots);
	ASSERT_EQ(paper . pictures . size(), 1u);
	EXPECT_EQ(difference(paper . pictures[0], shown(t_dots)), "");
}

TEST_F(printed_drawing, a_job_has_a_file_and_options)
{
	OXTAutoArrayRef t_options;
	ASSERT_TRUE(OXTArrayCreateMutable(&t_options));
	OXTAutoStringRef t_title;
	const unichar_t k_title[] = {'A', 0x3B1};
	ASSERT_TRUE(OXTStringCreateWithChars(k_title, 2, &t_title));
	ASSERT_TRUE(OXTArrayStoreValue(*t_options, false, OXTNAME("title"), *t_title));
	ASSERT_TRUE(OXTArrayStoreValue(*t_options, false, OXTNAME("author"), OXTNAME("Nobody")));
	m_printer -> SetDeviceOptions(*t_options);
	m_printer -> SetDeviceOutput(PRINTER_OUTPUT_FILE, OXTSTR("/tmp/test.pdf"));
	EXPECT_EQ(m_printer -> DoEndPrint(begin()), PRINTER_RESULT_SUCCESS);
	EXPECT_EQ(paper . lines, Lines({"document test to /tmp/test.pdf author=Nobody title=A\xCE\xB1", "finished"}));

	// A value that is no text
	paper . lines . clear();
	ASSERT_TRUE(OXTArrayStoreValue(*t_options, false, OXTNAME("title"), kOXTTrue));
	m_printer -> SetDeviceOptions(*t_options);
	OXTPrinterDevice *t_device = nullptr;
	EXPECT_EQ(m_printer -> DoBeginPrint(OXTSTR("test"), t_device), PRINTER_RESULT_ERROR);
	EXPECT_EQ(t_device, nullptr);
	EXPECT_EQ(paper . lines, Lines());

	m_printer -> SetDeviceOptions(nil);
	EXPECT_EQ(m_printer -> DoEndPrint(begin()), PRINTER_RESULT_SUCCESS);
	EXPECT_EQ(paper . lines, Lines({"document test to /tmp/test.pdf", "finished"}));
}

// Once a job is cancelled, nothing more of it goes to the printer
TEST_F(printed_drawing, a_job_that_is_cancelled)
{
	Drawing t_line = [](OXTContext& p_card) { p_card . drawline(1, 2, 3, 4); };
	OXTPrinterDevice *t_device = begin();
	OXTContext *t_context = nullptr;
	ASSERT_EQ(t_device -> Begin({0, 0, 40, 30}, {0, 0, 40, 30}, t_context), PRINTER_RESULT_SUCCESS);
	t_line(*t_context);
	EXPECT_EQ(t_device -> Cancel(), PRINTER_RESULT_CANCEL);
	Lines t_lines(paper . lines);
	EXPECT_EQ(t_lines, Lines({"document test", "page 612,792", "cancelled"}));
	EXPECT_EQ(t_device -> End(t_context), PRINTER_RESULT_CANCEL);
	EXPECT_EQ(t_device -> Cancel(), PRINTER_RESULT_CANCEL);
	EXPECT_EQ(print(t_device, t_line), PRINTER_RESULT_CANCEL);
	EXPECT_EQ(t_device -> Show(), PRINTER_RESULT_CANCEL);
	EXPECT_EQ(t_device -> Anchor("here", 5.5, 6), PRINTER_RESULT_CANCEL);
	EXPECT_EQ(t_device -> Link("there", {1, 2, 3, 4}, kOXTPrinterLinkAnchor), PRINTER_RESULT_CANCEL);
	EXPECT_EQ(t_device -> Bookmark("Chapter 1", 7, 8.5, 2, true), PRINTER_RESULT_CANCEL);
	EXPECT_EQ(m_printer -> DoEndPrint(t_device), PRINTER_RESULT_CANCEL);
	EXPECT_EQ(paper . lines, t_lines);
}

// Whatever the printer fails at is the last thing that it is told, and the job says so
TEST_F(printed_drawing, a_printer_that_fails)
{
	paper . groups = true;
	paper . clear_pictures = true;
	OXTGImageRef t_image = image_of(4, 3);
	Drawing t_draw = [&t_image](OXTContext& p_card)
	{
		p_card . fillrect(OXTRectangleMake(1, 2, 3, 4), false);
		p_card . setopacity(51);
		p_card . begin(true);
		p_card . setopacity(255);
		p_card . drawimage(descriptor_of(t_image), 0, 0, 4, 3, 0, 0);
		p_card . end();
		p_card . drawlink(OXTSTR("there"), OXTRectangleMake(1, 2, 3, 4));
		p_card . drawline(1, 2, 3, 4);
	};
	const char *k_calls[] = {"document", "page", "fill", "group", "picture", "grouped", "link", "stroke", "anchor", "bookmark", "shown", "finished"};
	const char *k_line_of[] = {"document test", "page 612,792"};
	for(const char *t_call : k_calls)
	{
		SCOPED_TRACE(t_call);
		Paper t_paper;
		t_paper . groups = true;
		t_paper . clear_pictures = true;
		t_paper . fails_at = t_call;
		OXTCustomPrinter t_printer(OXTSTR("paper"), &t_paper);
		t_printer . Initialize();
		OXTPrinterDevice *t_device = nullptr;
		OXTPrinterResult t_result = t_printer . DoBeginPrint(OXTSTR("test"), t_device);
		if (t_call == k_calls[0])
		{
			EXPECT_EQ(t_result, PRINTER_RESULT_ERROR);
			EXPECT_EQ(t_device, nullptr);
			EXPECT_EQ(t_paper . lines, Lines({k_line_of[0]}));
			continue;
		}
		ASSERT_EQ(t_result, PRINTER_RESULT_SUCCESS);
		EXPECT_EQ(t_device -> Error(), nullptr);

		// (each step after the one that fails says so too)
		bool t_failed = false;
		auto t_step = [&](std::initializer_list<const char *> p_calls, OXTPrinterResult p_result)
		{
			for(const char *t_one : p_calls)
				t_failed = t_failed || strcmp(t_one, t_call) == 0;
			EXPECT_EQ(p_result, t_failed ? PRINTER_RESULT_ERROR : PRINTER_RESULT_SUCCESS);
		};
		t_step({"page", "fill", "group", "picture", "grouped", "link", "stroke"}, print(t_device, t_draw));
		t_step({"anchor"}, t_device -> Anchor("here", 5.5, 6));
		t_step({}, t_device -> Link("there", {1, 2, 3, 4}, kOXTPrinterLinkAnchor));
		t_step({"bookmark"}, t_device -> Bookmark("Chapter 1", 7, 8.5, 2, true));
		t_step({"shown"}, t_device -> Show());
		if (t_failed)
		{
			EXPECT_STREQ(t_device -> Error(), "out of paper");
			EXPECT_EQ(t_device -> Cancel(), PRINTER_RESULT_ERROR);
		}
		t_step({"finished"}, t_printer . DoEndPrint(t_device));
		EXPECT_EQ(t_paper . lines . back() . substr(0, strlen(t_call)), t_call);
	}
	OXTGImageRelease(t_image);
}

#endif  // !MODE_SERVER
