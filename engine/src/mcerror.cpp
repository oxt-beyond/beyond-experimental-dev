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
   Seth Morrow (2026), Mark Wieder (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "parsedef.h"
#include "filedefs.h"

#include "scriptpt.h"

#include "mcerror.h"

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

MCError *MCeerror;
MCError *MCperror;
MCObjectHandle MCerrorptr;
MCSemaphore MCerrorlock("error");

bool MCErrorsInitialize(void)
{
	MCErrorsFinalize();
	MCeerror = new (nothrow) MCError;
	MCperror = new (nothrow) MCError;
	MCerrorptr = nil;
	MCerrorlock.Reset();
	return MCeerror != nil && MCperror != nil;
}

void MCErrorsFinalize(void)
{
	delete MCeerror;
	MCeerror = nil;
	delete MCperror;
	MCperror = nil;
}

////////////////////////////////////////////////////////////////////////////////

void MCError::add(uint2 id, MCScriptPoint &sp)
{
	add(id, sp.getline(), sp.getpos(), sp.gettoken_stringref());
}

void MCError::add(uint2 id, uint2 line, uint2 pos)
{
	add(id, line, pos, kMCEmptyString);
}

void MCError::add(uint2 id, uint2 line, uint2 pos, const char *msg)
{
    MCAutoStringRef t_string;
    MCStringCreateWithCString(msg, &t_string);
	add(id, line, pos, *t_string);
}

void MCError::add(uint2 id, uint2 line, uint2 pos, uint32_t v)
{
	char t_buffer[U4L];
	sprintf(t_buffer, "%u", v);
	add(id, line, pos, t_buffer);
}

void MCError::add(uint2 id, uint2 line, uint2 pos, MCValueRef n)
{
    if (thrown)
		return;
    
    MCAutoStringRef t_string;
    if (n != nil)
		MCValueConvertToStringForSave(n, &t_string);
    MCStringRef t_token;
    t_token = n != nil ? *t_string : kMCEmptyString;
    
    if (MCerrorlock)
    {
        // QC 24321: a sort's key keeps what it would have said
        MCErrorKeyCapture::Capture(this, id, line, pos, t_token);
		return;
    }
    
	doadd(id, line, pos, t_token);
}

void MCError::doadd(uint2 id, uint2 line, uint2 pos, MCStringRef p_token)
{
	if (line != 0 && errorline == 0)
	{
		errorline = line;
		errorpos = pos;
	}
	if (depth > 1024)
		return;

    MCAutoStringRef newerror;
    
	if (MCStringIsEmpty(p_token))
		/* UNCHECKED */ MCStringFormat(&newerror, "%d,%d,%d", id, line, pos);
	else
	{
        MCStringRef t_line = nil;
        uindex_t t_newline;
        if (MCStringFirstIndexOfChar(p_token, '\n', 0, kMCCompareExact, t_newline))
            /* UNCHECKED */ MCStringCopySubstring(p_token, MCRangeMake(0, t_newline), t_line);

		/* UNCHECKED */ MCStringFormat(&newerror, "%d,%d,%d,%@", id, line, pos, t_line != nil ? t_line : p_token);
        
        MCValueRelease(t_line);
	}
    if (!MCStringIsEmpty(*buffer))
        /* UNCHECKED */ MCStringAppendChar(*buffer, '\n');
    
	/* UNCHECKED */ MCStringAppend(*buffer, *newerror);
	depth += 1;
}

void MCError::append(MCError& p_other)
{
	/* UNCHECKED */ MCStringAppendFormat(*buffer,
                                         MCStringIsEmpty(*buffer) ? "%@" : "\n%@",
                                         *p_other.buffer);
}

void MCError::appendchain(MCError& p_other)
{
	if (MCStringIsEmpty(*p_other.buffer))
		return;
	append(p_other);
	if (errorline == 0)
	{
		errorline = p_other.errorline;
		errorpos = p_other.errorpos;
		errorowner = p_other.errorowner;
	}
	depth += p_other.depth;
}

void MCError::copyfrom(MCError& p_other)
{
    buffer.Reset();
    /* UNCHECKED */ MCStringMutableCopy(*p_other.buffer, &buffer);
	errorline = p_other.errorline;
	errorpos = p_other.errorpos;
	errorowner = p_other.errorowner;
	depth = p_other.depth;
	thrown = p_other.thrown;
}

void MCError::copystringref(MCStringRef s, Boolean t)
{
    buffer.Reset();
    /* UNCHECKED */ MCStringMutableCopy(s, &buffer);
	thrown = t;
}

bool MCError::copyasstringref(MCStringRef &r_string)
{
	return MCStringCopy(*buffer, r_string);
}

void MCError::clear()
{
	seterrorloc(0, 0);
	depth = 0;
    buffer.Reset();
    /* UNCHECKED */ MCStringCreateMutable(0, &buffer);
	thrown = False;
	if (this == MCeerror)
		MCerrorptr = nil;
}

void MCError::geterrorloc(uint2 &line, uint2 &pos)
{
	line = errorline;
	pos = errorpos;
}

void MCError::adderrorowner(const MCObjectHandle &p_owner)
{
	// (What is locked is not written down, as in add, but a throw always is)
	if (MCerrorlock && !thrown)
		MCErrorKeyCapture::CaptureOwner(this, p_owner);
	else if (!errorowner.IsBound())
		errorowner = p_owner;
}

////////////////////////////////////////////////////////////////////////////////
//
// QC 24321: see mcerror.h

MCErrorKeyCapture *MCErrorKeyCapture::s_current = nil;

MCErrorKeyCapture::MCErrorKeyCapture()
	: m_have_first(false), m_live(true)
{
	m_level = int(MCerrorlock) + 1;
	m_previous = s_current;
	s_current = this;
}

MCErrorKeyCapture::~MCErrorKeyCapture()
{
	if (m_live)
		s_current = m_previous;
}

void MCErrorKeyCapture::Begin(void)
{
	m_current . clear();
}

void MCErrorKeyCapture::End(bool p_success)
{
	if (!p_success && !m_have_first && !m_current . isempty())
	{
		m_first . copyfrom(m_current);
		m_have_first = true;
	}
	m_current . clear();
}

void MCErrorKeyCapture::Finish(MCExecContext& ctxt)
{
	if (m_live)
	{
		s_current = m_previous;
		m_live = false;
	}
	if (m_have_first && ctxt . HasError() && !MCerrorlock && !MCeerror -> isthrown())
		MCeerror -> appendchain(m_first);
}

bool MCErrorKeyCapture::Capture(MCError *p_error, uint2 id, uint2 line, uint2 pos, MCStringRef p_token)
{
	if (s_current == nil || p_error != MCeerror ||
		int(MCerrorlock) != s_current -> m_level)
		return false;
	s_current -> m_current . doadd(id, line, pos, p_token);
	return true;
}

bool MCErrorKeyCapture::CaptureOwner(MCError *p_error, const MCObjectHandle &p_owner)
{
	if (s_current == nil || p_error != MCeerror ||
		int(MCerrorlock) != s_current -> m_level)
		return false;
	if (!s_current -> m_current . errorowner . IsBound())
		s_current -> m_current . errorowner = p_owner;
	return true;
}

MCError *MCErrorKeyCapture::Mark(void)
{
	if (s_current == nil || int(MCerrorlock) != s_current -> m_level)
		return nil;
	MCError *t_mark;
	t_mark = new (nothrow) MCError;
	if (t_mark != nil)
		t_mark -> copyfrom(s_current -> m_current);
	return t_mark;
}

void MCErrorKeyCapture::Caught(MCError *p_mark)
{
	if (p_mark != nil && s_current != nil && int(MCerrorlock) == s_current -> m_level)
		s_current -> m_current . copyfrom(*p_mark);
}
