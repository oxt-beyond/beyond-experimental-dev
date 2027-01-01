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

#include "gtest/gtest.h"

#include "prefix.h"

// (the engine of a server draws no windows)
#if defined(_LINUX_DESKTOP) && !defined(MODE_SERVER)

#include "foundation-system.h"

#include "lnxdc.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <sys/resource.h>
#include <unistd.h>

////////////////////////////////////////////////////////////////////////////////

// How a picture of the engine gets into a window (OXTLinuxDrawPicture, lnxdcs.cpp), with no X
// server: the window is a picture of cairo here

extern "C" int initialise_weak_link_cairo(void);
extern "C" int initialise_weak_link_gdk(void);
extern "C" int initialise_weak_link_gdk_pixbuf(void);
extern "C" int initialise_weak_link_gobject(void);

namespace
{

struct Unref
{
	void operator () (GdkPixbuf *p_picture) const
	{
		g_object_unref(p_picture);
	}
};

typedef std::unique_ptr<GdkPixbuf, Unref> Picture;

// The pixel of a picture: red, green and blue, and how opaque
struct Pixel
{
	uint32_t red, green, blue, alpha;
};

// Each pixel of a few million is another one, and opaque
Pixel PixelOfPlace(int p_x, int p_y)
{
	return {uint32_t(p_x & 255), uint32_t(p_y & 255), uint32_t((p_x >> 8 & 15) | (p_y >> 8 & 15) << 4), 255};
}

uint32_t CairoPixelOfPlace(int p_x, int p_y)
{
	const Pixel t_pixel = PixelOfPlace(p_x, p_y);
	return 255u << 24 | t_pixel . red << 16 | t_pixel . green << 8 | t_pixel . blue;
}

Picture MakePicture(int p_width, int p_height, Pixel (*p_pixel)(int p_x, int p_y))
{
	Picture t_picture(gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, p_width, p_height));
	if (t_picture == nullptr)
		return t_picture;

	for (int y = 0; y < p_height; y++)
	{
		guchar *t_row = gdk_pixbuf_get_pixels(t_picture . get()) + size_t(y) * gdk_pixbuf_get_rowstride(t_picture . get());
		for (int x = 0; x < p_width; x++)
		{
			const Pixel t_pixel = p_pixel(x, y);
			t_row[x * 4] = guchar(t_pixel . red);
			t_row[x * 4 + 1] = guchar(t_pixel . green);
			t_row[x * 4 + 2] = guchar(t_pixel . blue);
			t_row[x * 4 + 3] = guchar(t_pixel . alpha);
		}
	}
	return t_picture;
}

// The colour that the window has before. It is none of a picture's
const uint32_t kBefore = 0xFFFF00FF;

// The pixels of a window after p_draw has drawn into it
class Canvas
{
public:
	Canvas(int p_width, int p_height)
		: m_width(p_width), m_height(p_height), m_surface(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, p_width, p_height)),
		  m_context(cairo_create(m_surface))
	{
		cairo_set_operator(m_context, CAIRO_OPERATOR_SOURCE);
		cairo_set_source_rgba(m_context, 1.0, 0.0, 1.0, 1.0);
		cairo_rectangle(m_context, 0, 0, p_width, p_height);
		cairo_fill(m_context);
	}

	~Canvas()
	{
		cairo_destroy(m_context);
		cairo_surface_destroy(m_surface);
	}

	Canvas(const Canvas&) = delete;
	Canvas& operator=(const Canvas&) = delete;

	cairo_t *GetContext(void) const
	{
		return m_context;
	}

	uint32_t GetPixel(int p_x, int p_y) const
	{
		cairo_surface_flush(m_surface);
		uint32_t t_pixel;
		memcpy(&t_pixel, cairo_image_surface_get_data(m_surface) + size_t(p_y) * cairo_image_surface_get_stride(m_surface) + size_t(p_x) * 4,
			   sizeof(t_pixel));
		return t_pixel;
	}

	// The first place that has another pixel than p_pixel says, or nothing
	std::string FindDifference(const std::function<uint32_t (int p_x, int p_y)>& p_pixel) const
	{
		for (int y = 0; y < m_height; y++)
			for (int x = 0; x < m_width; x++)
				if (GetPixel(x, y) != p_pixel(x, y))
					return std::to_string(x) + "," + std::to_string(y) + " has " + std::to_string(GetPixel(x, y)) + " and not " +
						std::to_string(p_pixel(x, y));
		return "";
	}

private:
	int m_width, m_height;
	cairo_surface_t *m_surface;
	cairo_t *m_context;
};

class LinuxPictures : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
		ASSERT_TRUE(OXTSInitialize());
		ASSERT_TRUE(initialise_weak_link_cairo() != 0 && initialise_weak_link_gobject() != 0 && initialise_weak_link_gdk_pixbuf() != 0 &&
					initialise_weak_link_gdk() != 0);
	}

	void TearDown() override
	{
		OXTSFinalize();
		OXTFinalize();
	}
};

} // namespace

TEST_F(LinuxPictures, each_pixel_is_as_gdk_makes_it)
{
	// (every part with everything between clear and opaque)
	Picture t_picture = MakePicture(256, 256, [](int p_x, int p_y)
	{
		return Pixel{uint32_t(p_x), uint32_t(255 - p_x), uint32_t(p_x * 7 & 255), uint32_t(p_y)};
	});
	ASSERT_NE(nullptr, t_picture);

	Canvas t_gdk(256, 256);
	gdk_cairo_set_source_pixbuf(t_gdk . GetContext(), t_picture . get(), 0, 0);
	cairo_paint(t_gdk . GetContext());
	ASSERT_EQ(0xFF00FF00u, t_gdk . GetPixel(0, 255));

	Canvas t_window(256, 256);
	EXPECT_TRUE(OXTLinuxDrawPicture(t_window . GetContext(), t_picture . get(), 0, 0));
	EXPECT_EQ("", t_window . FindDifference([&](int p_x, int p_y) { return t_gdk . GetPixel(p_x, p_y); }));
}

TEST_F(LinuxPictures, in_pieces_it_is_the_same)
{
	Picture t_picture = MakePicture(70, 50, PixelOfPlace);
	ASSERT_NE(nullptr, t_picture);

	// (One row at once is the least. The last number is the one without which all would fit)
	for (size_t t_most_pixels : {1, 70, 139, 140, 70 * 7, 70 * 25, 70 * 49, 70 * 50 - 1, 70 * 50, 1000000})
	{
		Canvas t_window(100, 80);
		EXPECT_TRUE(OXTLinuxDrawPicture(t_window . GetContext(), t_picture . get(), 11, 13, t_most_pixels));
		EXPECT_EQ("", t_window . FindDifference([](int p_x, int p_y)
		{
			return p_x >= 11 && p_x < 81 && p_y >= 13 && p_y < 63 ? CairoPixelOfPlace(p_x - 11, p_y - 13) : kBefore;
		})) << t_most_pixels;
	}
}

TEST_F(LinuxPictures, only_what_is_to_be_drawn_anew_is)
{
	Picture t_picture = MakePicture(70, 50, PixelOfPlace);
	ASSERT_NE(nullptr, t_picture);

	for (size_t t_most_pixels : {70 * 7, 70 * 50})
	{
		Canvas t_window(70, 50);
		cairo_rectangle(t_window . GetContext(), 5, 6, 10, 20);
		cairo_rectangle(t_window . GetContext(), 30, 33, 10, 4);
		cairo_clip(t_window . GetContext());
		EXPECT_TRUE(OXTLinuxDrawPicture(t_window . GetContext(), t_picture . get(), 0, 0, t_most_pixels));
		EXPECT_EQ("", t_window . FindDifference([](int p_x, int p_y)
		{
			return (p_x >= 5 && p_x < 15 && p_y >= 6 && p_y < 26) || (p_x >= 30 && p_x < 40 && p_y >= 33 && p_y < 37) ?
				CairoPixelOfPlace(p_x, p_y) : kBefore;
		})) << t_most_pixels;
	}
}

#if !defined(__SANITIZE_ADDRESS__)

// In a process that gets 8 more megabytes, a picture of 36 is drawn all the same. (GLib ended the
// program.) Returns 0 if it went like that
static int draw_with_little_memory(void)
{
	Picture t_picture = MakePicture(3000, 3000, PixelOfPlace);
	if (t_picture == nullptr)
		return 1;
	Canvas t_window(3000, 3000);

	unsigned long t_pages = 0;
	FILE *t_file = fopen("/proc/self/statm", "r");
	if (t_file == nullptr || fscanf(t_file, "%lu", &t_pages) != 1)
		return 2;
	fclose(t_file);

	struct rlimit t_limit;
	if (getrlimit(RLIMIT_AS, &t_limit) != 0)
		return 3;
	const rlim_t t_old_limit = t_limit . rlim_cur;
	t_limit . rlim_cur = rlim_t(t_pages) * sysconf(_SC_PAGESIZE) + 8 * 1024 * 1024;
	if (setrlimit(RLIMIT_AS, &t_limit) != 0)
		return 3;
	const bool t_is_drawn = OXTLinuxDrawPicture(t_window . GetContext(), t_picture . get(), 0, 0);
	t_limit . rlim_cur = t_old_limit;
	if (setrlimit(RLIMIT_AS, &t_limit) != 0)
		return 3;

	if (!t_is_drawn)
		return 4;
	return t_window . FindDifference(CairoPixelOfPlace) . empty() ? 0 : 5;
}

TEST_F(LinuxPictures, with_little_memory_it_is_drawn_in_smaller_pieces)
{
	EXPECT_EXIT(_exit(draw_with_little_memory()), ::testing::ExitedWithCode(0), "");
}

#endif

#endif
