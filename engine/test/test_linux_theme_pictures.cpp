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

// (the engine of a server draws no controls)
#if defined(_LINUX_DESKTOP) && !defined(MODE_SERVER)

#include "lnx-theme-pictures.h"

#include <string>

////////////////////////////////////////////////////////////////////////////////

// The pictures that are kept of what a theme draws (lnx-theme-pictures.h). A picture is a
// name here

namespace
{

// The names of the pictures that were taken away, in their order
std::string s_gone;

struct TakeAway
{
	void operator()(std::string *p_picture) const
	{
		s_gone += *p_picture;
		delete p_picture;
	}
};

typedef MCThemePictures<std::string, TakeAway> Pictures;

MCThemePictureKey Key(int32_t p_width = 100, int32_t p_height = 20)
{
	MCThemePictureKey t_key;
	memset(&t_key, 0, sizeof(t_key));
	t_key . type = MOZ_GTK_TABPANELS;
	t_key . width = p_width;
	t_key . height = p_height;
	return t_key;
}

void Keep(Pictures& x_pictures, const MCThemePictureKey& p_key, const char *p_name)
{
	Pictures::PictureRef t_picture(new std::string(p_name));
	x_pictures . Keep(p_key, t_picture);
}

std::string Find(Pictures& x_pictures, const MCThemePictureKey& p_key)
{
	std::string *t_picture;
	t_picture = x_pictures . Find(p_key);
	return t_picture != nil ? *t_picture : "none";
}

} // anonymous namespace

////////////////////////////////////////////////////////////////////////////////

TEST(theme_pictures, the_same_again)
{
	Pictures t_pictures;
	EXPECT_EQ("none", Find(t_pictures, Key()));
	Keep(t_pictures, Key(), "a");
	EXPECT_EQ("a", Find(t_pictures, Key()));
	EXPECT_EQ("a", Find(t_pictures, Key()));
}

TEST(theme_pictures, another_one)
// Whatever is not the same makes another picture. The last two are where the gap in the
// border of a pane is, below the chosen tab: it stayed where it was when another was chosen
{
	Pictures t_pictures;
	Keep(t_pictures, Key(), "a");

	MCThemePictureKey t_keys[12];
	for (auto& t_key : t_keys)
		t_key = Key();
	t_keys[0] . type = MOZ_GTK_BUTTON;
	t_keys[1] . flags = 1;
	t_keys[2] . width = 101;
	t_keys[3] . height = 21;
	t_keys[4] . state . active = 1;
	t_keys[5] . state . focused = 1;
	t_keys[6] . state . inHover = 1;
	t_keys[7] . state . disabled = 1;
	t_keys[8] . state . isDefault = 1;
	t_keys[9] . state . canDefault = 1;
	t_keys[10] . state . curpos = 1;
	t_keys[11] . state . maxpos = 1;
	for (const auto& t_key : t_keys)
		EXPECT_EQ("none", Find(t_pictures, t_key)) << &t_key - t_keys;
	EXPECT_EQ("a", Find(t_pictures, Key()));
}

TEST(theme_pictures, the_oldest_goes)
{
	s_gone = "";
	{
		// (four of these are as many as are kept)
		Pictures t_pictures;
		Keep(t_pictures, Key(2000, 1000), "a");
		Keep(t_pictures, Key(2001, 999), "b");
		Keep(t_pictures, Key(1000, 2000), "c");
		Keep(t_pictures, Key(999, 2001), "d");
		EXPECT_EQ("", s_gone);

		// One that was looked for is not the oldest any more
		EXPECT_EQ("a", Find(t_pictures, Key(2000, 1000)));
		Keep(t_pictures, Key(500, 100), "e");
		EXPECT_EQ("b", s_gone);
		EXPECT_EQ("none", Find(t_pictures, Key(2001, 999)));
		EXPECT_EQ("a", Find(t_pictures, Key(2000, 1000)));

		// A large one needs the place of more than one
		Keep(t_pictures, Key(2000, 2000), "f");
		EXPECT_EQ("bcd", s_gone);
	}
	// (from the newest on, or the other way round)
	EXPECT_EQ(6u, s_gone . length());
}

TEST(theme_pictures, too_large_to_keep)
{
	s_gone = "";
	Pictures t_pictures;
	Keep(t_pictures, Key(), "a");

	Pictures::PictureRef t_picture(new std::string("b"));
	t_pictures . Keep(Key(2001, 2000), t_picture);
	EXPECT_TRUE(t_picture != nil);
	EXPECT_EQ("none", Find(t_pictures, Key(2001, 2000)));
	EXPECT_EQ("a", Find(t_pictures, Key()));

	// (its number of pixels is more than 32 bits can hold)
	t_pictures . Keep(Key(65535, 65535), t_picture);
	EXPECT_TRUE(t_picture != nil);
	EXPECT_EQ("", s_gone);
}

////////////////////////////////////////////////////////////////////////////////

#endif
