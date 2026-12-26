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

#ifndef __LNX_THEME_PICTURES_H__
#define __LNX_THEME_PICTURES_H__

#include "lnxgtkthemedrawing.h"

#include <list>
#include <memory>
#include <utility>

////////////////////////////////////////////////////////////////////////////////

// What the theme draws is kept as a picture, for when the same is drawn again

// What a picture is of. Where all of this is the same, so is what the theme draws
struct MCThemePictureKey
{
	GtkThemeWidgetType type;
	GtkWidgetState state;
	int32_t flags;
	int32_t width;
	int32_t height;

	int64_t GetPixels(void) const
	{
		return int64_t(width) * height;
	}
};

inline bool operator == (const MCThemePictureKey& p_left, const MCThemePictureKey& p_right)
{
	return p_left . type == p_right . type &&
		p_left . flags == p_right . flags &&
		p_left . width == p_right . width &&
		p_left . height == p_right . height &&
		p_left . state . active == p_right . state . active &&
		p_left . state . focused == p_right . state . focused &&
		p_left . state . inHover == p_right . state . inHover &&
		p_left . state . disabled == p_right . state . disabled &&
		p_left . state . isDefault == p_right . state . isDefault &&
		p_left . state . canDefault == p_right . state . canDefault &&
		p_left . state . curpos == p_right . state . curpos &&
		p_left . state . maxpos == p_right . state . maxpos;
}

////////////////////////////////////////////////////////////////////////////////

// As many pictures as have so many pixels in all, the newest first. Release is what takes a
// picture away
template<typename Picture, typename Release> class MCThemePictures
{
public:
	typedef std::unique_ptr<Picture, Release> PictureRef;

	// (These are 32 megabytes)
	static const int64_t kMaxPixels = 8000000;
	// One that is larger would leave little place for others
	static const int64_t kMaxPixelsOfOne = 4000000;

	// The picture of this, if there is one. It is the newest then
	Picture *Find(const MCThemePictureKey& p_key)
	{
		for (auto t_entry = m_entries . begin(); t_entry != m_entries . end(); ++t_entry)
			if (t_entry -> first == p_key)
			{
				m_entries . splice(m_entries . begin(), m_entries, t_entry);
				return t_entry -> second . get();
			}
		return nil;
	}

	// Takes the picture, unless it is too large. The oldest go where they are too many
	void Keep(const MCThemePictureKey& p_key, PictureRef& x_picture)
	{
		if (p_key . GetPixels() > kMaxPixelsOfOne)
			return;

		m_entries . emplace_front(p_key, std::move(x_picture));
		m_pixels += p_key . GetPixels();
		while (m_pixels > kMaxPixels)
		{
			m_pixels -= m_entries . back() . first . GetPixels();
			m_entries . pop_back();
		}
	}

private:
	std::list<std::pair<MCThemePictureKey, PictureRef>> m_entries;
	int64_t m_pixels = 0;
};

////////////////////////////////////////////////////////////////////////////////

#endif
