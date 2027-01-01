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

#ifndef __REVOLUTION_SCRIPT_TEXT__
#define __REVOLUTION_SCRIPT_TEXT__

#include <cstdlib>
#include <cstring>

// A message that an external sends is a line of script (SendCardMessageUTF8), and each of its
// parameters is an expression there. A text can have quotes and ends of lines in it, and a
// literal can't, so what stands for the text is made here.

// The name that a script has for what a literal can't have in it, or NULL
static inline const char *script_name_of_char(char p_char)
{
	switch (p_char)
	{
	case '"':
		return "quote";
	case '\n':
		return "return";
	case '\r':
		return "numToChar(13)";
	default:
		return NULL;
	}
}

// Parameters:
//   p_text : any text, in UTF-8. NULL is the same as an empty one
// Returns:
//   an expression that gives this text, which malloc made and the caller frees, or NULL if
//   there is no memory for it
// Semantics:
//   say "hi" becomes "say "&quote&"hi"&quote&"". A text that has many of them is given in
//   Base64, as an expression with a part for each would take the engine too long.
//
static inline char *script_expression_of_text(const char *p_text)
{
	static const size_t kMostNames = 100;
	static const size_t kLongestName = sizeof("\"&numToChar(13)&\"");
	static const char kDecode[] = "textDecode(base64Decode(\"", kDecodeEnd[] = "\"),\"UTF-8\")";
	static const char kDigits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

	if (p_text == NULL)
		p_text = "";
	size_t t_length = strlen(p_text), t_names = 0;
	for (size_t i = 0; i < t_length && t_names <= kMostNames; i++)
		t_names += script_name_of_char(p_text[i]) != NULL;

	bool t_decode = t_names > kMostNames;
	char *t_expression = (char *)malloc(t_decode
		? sizeof(kDecode) + (t_length + 2) / 3 * 4 + sizeof(kDecodeEnd)
		: t_length + t_names * kLongestName + sizeof("\"\""));
	if (t_expression == NULL)
		return NULL;

	char *t_end = t_expression;
	if (t_decode)
	{
		memcpy(t_end, kDecode, sizeof(kDecode) - 1);
		t_end += sizeof(kDecode) - 1;
		for (size_t i = 0; i < t_length; i += 3)
		{
			size_t t_left = t_length - i;
			unsigned int t_bits = (unsigned int)(unsigned char)p_text[i] << 16
				| (t_left > 1 ? (unsigned int)(unsigned char)p_text[i + 1] << 8 : 0)
				| (t_left > 2 ? (unsigned int)(unsigned char)p_text[i + 2] : 0);
			*t_end++ = kDigits[t_bits >> 18];
			*t_end++ = kDigits[t_bits >> 12 & 63];
			*t_end++ = t_left > 1 ? kDigits[t_bits >> 6 & 63] : '=';
			*t_end++ = t_left > 2 ? kDigits[t_bits & 63] : '=';
		}
		memcpy(t_end, kDecodeEnd, sizeof(kDecodeEnd));
		return t_expression;
	}

	*t_end++ = '"';
	for (size_t i = 0; i < t_length; i++)
	{
		const char *t_name = script_name_of_char(p_text[i]);
		if (t_name == NULL)
		{
			*t_end++ = p_text[i];
			continue;
		}
		*t_end++ = '"';
		*t_end++ = '&';
		size_t t_size = strlen(t_name);
		memcpy(t_end, t_name, t_size);
		t_end += t_size;
		*t_end++ = '&';
		*t_end++ = '"';
	}
	*t_end++ = '"';
	*t_end = '\0';
	return t_expression;
}

#endif
