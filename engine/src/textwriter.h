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

#ifndef __OXT_TEXT_WRITER__
#define __OXT_TEXT_WRITER__

#include <stdarg.h>
#include <string.h>

// Writes a text that is put together from many pieces: a field as HTML, for one.
//
// Each piece can be one that there is no memory for. Who writes them doesn't have to look at every
// one: nothing is written after the first that failed, and Finish says that there is no text. A
// text with a piece missing is never handed out.
class OXTTextWriter
{
public:
	OXTTextWriter(void)
		: m_is_whole(OXTStringCreateMutable(0, &m_text))
	{
	}

	// Whether all that was written is there. Who has much more to write can stop when it isn't.
	bool IsWhole(void) const
	{
		return m_is_whole;
	}

	uindex_t GetLength(void) const
	{
		return m_is_whole ? OXTStringGetLength(*m_text) : 0;
	}

	void AppendChar(unichar_t p_char)
	{
		m_is_whole = m_is_whole && OXTStringAppendChar(*m_text, p_char);
	}

	void AppendNativeChars(const char_t *p_chars, uindex_t p_count)
	{
		m_is_whole = m_is_whole && OXTStringAppendNativeChars(*m_text, p_chars, p_count);
	}

	// A text that the code has in it, in ASCII
	void Append(const char *p_ascii)
	{
		AppendNativeChars(reinterpret_cast<const char_t *>(p_ascii), uindex_t(strlen(p_ascii)));
	}

	void Append(OXTStringRef p_text)
	{
		m_is_whole = m_is_whole && OXTStringAppend(*m_text, p_text);
	}

	void AppendSubstring(OXTStringRef p_text, OXTRange p_range)
	{
		m_is_whole = m_is_whole && OXTStringAppendSubstring(*m_text, p_text, p_range);
	}

	// (As OXTStringFormat)
	void AppendFormat(const char *p_format, ...)
	{
		va_list t_args;
		va_start(t_args, p_format);
		m_is_whole = m_is_whole && OXTStringAppendFormatV(*m_text, p_format, t_args);
		va_end(t_args);
	}

	// What was written, which can't be changed any more. False if a piece of it is missing. This
	// is the last thing that is done with a writer.
	bool Finish(OXTStringRef& r_text)
	{
		if (!m_is_whole || !m_text . MakeImmutable())
			return false;
		r_text = m_text . Take();
		return true;
	}

private:
	OXTTextWriter(const OXTTextWriter&);
	OXTTextWriter& operator = (const OXTTextWriter&);

	OXTAutoStringRef m_text;
	bool m_is_whole;
};

#endif
