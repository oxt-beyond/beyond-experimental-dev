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

/* Shapes text as the web and Android engines do
   (libgraphics/src/harfbuzztext.cpp, MCHarfbuzzShape) and prints every
   glyph it gets: its number, its cluster, its advance and its offset. The
   font file is the argument; each line of the input is a size, 0 or 1
   (right to left), and the text's characters in hexadecimal with commas
   between them. One line is printed for each.

   Built with the HarfBuzz and FreeType of thirdparty/ and with
   libgraphics/src/harfbuzz-compat.h, the file the engine shapes through;
   with HARFBUZZ_AS_0_9_28 defined, built instead as the engine called
   HarfBuzz 0.9.28, for the answers the test holds the first to. */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_SIZES_H

#include <hb.h>
#include <hb-icu.h>
#ifdef HARFBUZZ_AS_0_9_28
#include <hb-ft.h>
#else
#include "harfbuzz-compat.h"
#endif

#include <unicode/uscript.h>
#include <unicode/uchar.h>

#define HB_SCALE_FACTOR 64
#define MAX_LINE 65536
#define MAX_TEXT 16384

static char s_line[MAX_LINE];
static uint16_t s_text[MAX_TEXT];

int main(int argc, char **argv)
{
	FT_Library library;
	FT_Face face;
	FT_Size size;
	hb_font_t *font;

	if (argc < 2 || FT_Init_FreeType(&library) != 0)
		return 2;
	if (FT_New_Face(library, argv[1], 0, &face) != 0)
	{
		printf("not opened\n");
		return 0;
	}
	if (FT_New_Size(face, &size) != 0)
		return 2;

	/* MCHarfbuzzGetFaceForSkiaTypeface */
#ifdef HARFBUZZ_AS_0_9_28
	font = hb_ft_font_create(face, NULL);
#else
	font = MCHarfbuzzCompatFontCreate(face);
#endif

	while (fgets(s_line, sizeof s_line, stdin) != NULL)
	{
		int points, rtl, consumed;
		unsigned int length = 0, i, count;
		char *p;
		hb_buffer_t *buffer;
		hb_glyph_info_t *infos;
		hb_glyph_position_t *positions;
		double scale = 1.0;
		UScriptCode script = USCRIPT_COMMON;
		UErrorCode error = U_ZERO_ERROR;

		if (sscanf(s_line, "%d %d %n", &points, &rtl, &consumed) != 2)
			continue;
		for (p = strtok(s_line + consumed, ",\r\n"); p != NULL && length + 2 <= MAX_TEXT; p = strtok(NULL, ",\r\n"))
		{
			unsigned long c = strtoul(p, NULL, 16);
			if (c >= 0x10000)
			{
				c -= 0x10000;
				s_text[length++] = (uint16_t)(0xD800 + (c >> 10));
				s_text[length++] = (uint16_t)(0xDC00 + (c & 0x3FF));
			}
			else
				s_text[length++] = (uint16_t)c;
		}

		/* MCHarfbuzzLockFont */
#ifdef HARFBUZZ_AS_0_9_28
		if (FT_Activate_Size(size) != 0 || FT_Set_Char_Size(face, points * HB_SCALE_FACTOR, 0, 0, 0) != 0)
#else
		if (FT_Activate_Size(size) != 0 || !MCHarfbuzzCompatSetSize(face, points, &scale))
#endif
		{
			printf("no size\n");
			continue;
		}
		hb_font_set_scale(font, HB_SCALE_FACTOR, HB_SCALE_FACTOR);
		hb_font_set_ppem(font, size->metrics.x_ppem, size->metrics.y_ppem);

		/* MCHarfbuzzShape, with HBScriptFromText (MCUnicodeIsWhitespace
		   is ICU's u_isUWhiteSpace) */
		buffer = hb_buffer_create();
		hb_buffer_set_unicode_funcs(buffer, hb_icu_get_unicode_funcs());
		hb_buffer_set_direction(buffer, rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
		for (i = 0; i < length && u_isUWhiteSpace(s_text[i]); i++)
			;
		if (i < length)
			script = uscript_getScript((UChar32)s_text[i], &error);
		hb_buffer_set_script(buffer, hb_icu_script_to_script(script));
#ifdef HARFBUZZ_AS_0_9_28
		hb_buffer_add_utf16(buffer, s_text, length, 0, length);
#else
		MCHarfbuzzCompatBufferAddUTF16(buffer, face, s_text, length);
#endif
		hb_shape(font, buffer, NULL, 0);

		count = hb_buffer_get_length(buffer);
		infos = hb_buffer_get_glyph_infos(buffer, NULL);
		positions = hb_buffer_get_glyph_positions(buffer, NULL);
		for (i = 0; i < count; i++)
			printf("%u@%u+%d,%d/%d,%d ", (unsigned int)infos[i].codepoint, (unsigned int)infos[i].cluster,
				(int)lround(positions[i].x_advance * scale), (int)lround(positions[i].y_advance * scale),
				(int)lround(positions[i].x_offset * scale), (int)lround(positions[i].y_offset * scale));
		printf("\n");
		hb_buffer_destroy(buffer);
	}

	hb_font_destroy(font);
	return 0;
}
