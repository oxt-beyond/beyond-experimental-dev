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

#ifndef __OXT_IQUANTIZATION_H__
#define __OXT_IQUANTIZATION_H__


template <class T>
class OXTPriorityQueue
{
	typedef int32_t (*OXTPQComparator)(T p_a, T p_b);

	class OXTPQNode
	{
	public:
		OXTPQNode(T p_item, OXTPQNode *p_next)
		{
			item = p_item;
			next = p_next;
		}

		T item;
		OXTPQNode *next;
	};
public:
	OXTPriorityQueue(OXTPQComparator p_compare)
	{
		item_count = 0;
		head = NULL;
		compare = p_compare;
	}

	T pop_first()
	{
		T t_item;
		if (head)
		{
			OXTPQNode *t_head = head;
			t_item = head->item;
			head = head->next;
			delete t_head;
		}
		else
			t_item = NULL;
		item_count--;
		return t_item;
	}

	void insert_sorted(T p_item)
	{
		OXTPQNode *t_current, *t_prev;
		t_current = head;
		t_prev = NULL;
		while (t_current && compare(t_current->item, p_item) > 0)
		{
			t_prev = t_current;
			t_current = t_current->next;
		}

		if (t_prev == NULL)
			head = new (nothrow) OXTPQNode(p_item, t_current);
		else
			t_prev->next = new (nothrow) OXTPQNode(p_item, t_current);

		item_count++;
	}

	uint32_t count()
	{
		return item_count;
	}

private:
	uint32_t item_count;
	OXTPQNode *head;
	OXTPQComparator compare;
};

extern bool OXTImageParseColourList(OXTStringRef p_input, uint32_t &r_ncolours, OXTColor *&r_colours);

// A color, and how many points of a picture have it
typedef struct
{
	union
	{
		uint8_t channel[4];
		uint32_t pixel;
	};
	uint32_t count;
} OXTWeightedPixel;

// The p_colour_count colors that stand for all of p_pixels, which are more than that
extern bool OXTImageMedianCutQuantization(OXTWeightedPixel *p_pixels, uint32_t p_pixel_count, uint32_t p_colour_count, OXTWeightedPixel *&r_colourmap);

extern bool OXTImageGenerateOptimalPaletteWithWeightedPixels(OXTImageBitmap *p_bitmap, uint32_t p_palette_size, OXTColor *&r_colours);
extern bool OXTImageGenerateWebsafePalette(uint32_t &r_palette_size, OXTColor *&r_colours);

// The colors of a picture that has 256 and says no others, from 0: those that a screen of 256
// had. Black for a number that is too large
void OXTImageGetStandardPaletteColor(uint4 n, OXTColor& r_color);

#endif
