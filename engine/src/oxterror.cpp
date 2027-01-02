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

#include "oxterror.h"

#include "exec-context.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

OXTError *OXTeerror;
OXTError *OXTperror;
static OXTObjectHandle s_object;
int OXTErrorsLocked::s_count;

OXTObject *OXTErrorsGetObject(void)
{
	return s_object.IsValid() ? s_object.Get() : nil;
}

void OXTErrorsSetObject(const OXTObjectHandle &p_object)
{
	s_object = p_object;
}

bool OXTErrorsInitialize(void)
{
	OXTErrorsFinalize();
	OXTeerror = new (nothrow) OXTError;
	OXTperror = new (nothrow) OXTError;
	s_object = nil;
	OXTErrorsLocked::SetCount(0);
	return OXTeerror != nil && OXTperror != nil;
}

void OXTErrorsFinalize(void)
{
	delete OXTeerror;
	OXTeerror = nil;
	delete OXTperror;
	OXTperror = nil;
}

////////////////////////////////////////////////////////////////////////////////

static bool s_dialogs_are_locked;
static OXTObjectHandle s_dialogs_receiver;

bool OXTErrorDialogsAreLocked(void)
{
	return s_dialogs_are_locked;
}

void OXTErrorDialogsSetLocked(bool p_locked)
{
	s_dialogs_are_locked = p_locked;
}

OXTObject *OXTErrorDialogsGetReceiver(void)
{
	return s_dialogs_receiver.IsValid() ? s_dialogs_receiver.Get() : nil;
}

void OXTErrorDialogsSetReceiver(const OXTObjectHandle &p_object)
{
	s_dialogs_receiver = p_object;
}

////////////////////////////////////////////////////////////////////////////////

void OXTError::add(uint2 id, uint2 line, uint2 pos)
{
	add(id, line, pos, kOXTEmptyString);
}

void OXTError::add(uint2 id, uint2 line, uint2 pos, const char *msg)
{
    OXTAutoStringRef t_string;
    OXTMust(OXTStringCreateWithCString(msg, &t_string));
	add(id, line, pos, *t_string);
}

void OXTError::add(uint2 id, uint2 line, uint2 pos, uint32_t v)
{
	char t_buffer[U4L];
	snprintf(t_buffer, sizeof(t_buffer), "%u", v);
	add(id, line, pos, t_buffer);
}

void OXTError::add(uint2 id, uint2 line, uint2 pos, OXTValueRef n)
{
    if (thrown)
		return;
    
	// The first line of an error says what went wrong, and the lines after it what
	// the engine was about. When memory is short, the first step that fails often has
	// no line of its own (OXTExecContext::Throw).
	bool t_is_no_memory = this == OXTeerror && isempty() && id != EE_NO_MEMORY && OXTNoMemoryIsWhy();

    OXTAutoStringRef t_string;
    OXTStringRef t_token = kOXTEmptyString;
    if (n != nil && OXTValueConvertToStringForSave(n, &t_string))
        t_token = *t_string;
    
    if (OXTErrorsLocked::Any())
    {
        // QC 24321: a sort's key keeps what it would have said
        OXTErrorKeyCapture::Capture(this, id, line, pos, t_token);
		return;
    }
    
	if (t_is_no_memory)
		doadd(EE_NO_MEMORY, line, pos, kOXTEmptyString);
	doadd(id, line, pos, t_token);
}

void OXTError::doadd(uint2 id, uint2 line, uint2 pos, OXTStringRef p_token)
{
	if (line != 0 && errorline == 0)
	{
		errorline = line;
		errorpos = pos;
	}
	if (depth > 1024)
		return;

    OXTAutoStringRef newerror;
    
	if (OXTStringIsEmpty(p_token))
		OXTMust(OXTStringFormat(&newerror, "%d,%d,%d", id, line, pos));
	else
	{
        uindex_t t_newline;
        if (!OXTStringFirstIndexOfChar(p_token, '\n', 0, kOXTCompareExact, t_newline))
            t_newline = OXTStringGetLength(p_token);

        // (Without memory for what a long one says, the number has to do)
        OXTRange t_line = OXTRangeMake(0, t_newline);
		if (!OXTStringFormat(&newerror, "%d,%d,%d,%*@", id, line, pos, &t_line, p_token))
			OXTMust(OXTStringFormat(&newerror, "%d,%d,%d", id, line, pos));
	}
    if (!OXTStringIsEmpty(*buffer))
        (void)OXTStringAppendChar(*buffer, '\n');
    
	// (What there is no memory to add is left out. The first lines say what went wrong.)
	(void)OXTStringAppend(*buffer, *newerror);
	depth += 1;
}

void OXTError::append(OXTError& p_other)
{
	(void)OXTStringAppendFormat(*buffer,
                               OXTStringIsEmpty(*buffer) ? "%@" : "\n%@",
                               *p_other.buffer);
}

void OXTError::appendchain(OXTError& p_other)
{
	if (OXTStringIsEmpty(*p_other.buffer))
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

// Say what p_text says. Without memory for that, it is that there was none
void OXTError::setbuffer(OXTStringRef p_text)
{
    buffer.Reset();
    if (OXTStringMutableCopy(p_text, &buffer))
        return;

    OXTMust(OXTStringCreateMutable(0, &buffer) &&
            OXTStringAppendFormat(*buffer, "%d,0,0", nomemory()));
}

int OXTError::nomemory(void) const
{
	return this == OXTperror ? int(PE_OUTOFMEMORY) : int(EE_NO_MEMORY);
}

void OXTError::copyfrom(OXTError& p_other)
{
    setbuffer(*p_other.buffer);
	errorline = p_other.errorline;
	errorpos = p_other.errorpos;
	errorowner = p_other.errorowner;
	depth = p_other.depth;
	thrown = p_other.thrown;
}

void OXTError::copystringref(OXTStringRef s, Boolean t)
{
    setbuffer(s);
	thrown = t;
}

bool OXTError::copyasstringref(OXTStringRef &r_string)
{
	// (Without memory for what it says, it is that there was none)
	return OXTStringCopy(*buffer, r_string) ||
		OXTStringFormat(r_string, "%d,0,0", nomemory());
}

void OXTError::clear()
{
	seterrorloc(0, 0);
	depth = 0;
    buffer.Reset();
    OXTMust(OXTStringCreateMutable(0, &buffer));
	thrown = False;
	if (this == OXTeerror)
		s_object = nil;
}

void OXTError::geterrorloc(uint2 &line, uint2 &pos)
{
	line = errorline;
	pos = errorpos;
}

bool OXTError::saysnomemory(void) const
{
	char t_line[I4L + 1];
	snprintf(t_line, sizeof(t_line), "%d,", nomemory());
	return !thrown && OXTStringBeginsWithCString(*buffer, (const char_t *)t_line, kOXTStringOptionCompareExact);
}

void OXTError::adderrorowner(const OXTObjectHandle &p_owner)
{
	// (What is locked is not written down, as in add, but a throw always is)
	if (OXTErrorsLocked::Any() && !thrown)
		OXTErrorKeyCapture::CaptureOwner(this, p_owner);
	else if (!errorowner.IsBound())
		errorowner = p_owner;
}

////////////////////////////////////////////////////////////////////////////////
//
// QC 24321: see oxterror.h

OXTErrorKeyCapture *OXTErrorKeyCapture::s_current = nil;

OXTErrorKeyCapture::OXTErrorKeyCapture()
	: m_have_first(false), m_live(true)
{
	m_level = OXTErrorsLocked::Count() + 1;
	m_previous = s_current;
	s_current = this;
}

OXTErrorKeyCapture::~OXTErrorKeyCapture()
{
	if (m_live)
		s_current = m_previous;
}

void OXTErrorKeyCapture::Begin(void)
{
	m_current . clear();
}

void OXTErrorKeyCapture::End(bool p_success)
{
	// (A sort goes on without a key whose function fails, but not for want of memory. It sees
	// that with OXTNoMemoryIsWhy.)
	if (!p_success && (OXTNoMemoryIsWhy() || m_current . saysnomemory()))
		OXTNoMemoryTellScript();

	if (!p_success && !m_have_first && !m_current . isempty())
	{
		m_first . copyfrom(m_current);
		m_have_first = true;
	}
	m_current . clear();
}

void OXTErrorKeyCapture::Finish(OXTExecContext& ctxt)
{
	if (m_live)
	{
		s_current = m_previous;
		m_live = false;
	}
	if (m_have_first && ctxt . HasError() && !OXTErrorsLocked::Any() && !OXTeerror -> isthrown())
		OXTeerror -> appendchain(m_first);
}

bool OXTErrorKeyCapture::Capture(OXTError *p_error, uint2 id, uint2 line, uint2 pos, OXTStringRef p_token)
{
	if (s_current == nil || p_error != OXTeerror ||
		OXTErrorsLocked::Count() != s_current -> m_level)
		return false;
	s_current -> m_current . doadd(id, line, pos, p_token);
	return true;
}

bool OXTErrorKeyCapture::CaptureOwner(OXTError *p_error, const OXTObjectHandle &p_owner)
{
	if (s_current == nil || p_error != OXTeerror ||
		OXTErrorsLocked::Count() != s_current -> m_level)
		return false;
	if (!s_current -> m_current . errorowner . IsBound())
		s_current -> m_current . errorowner = p_owner;
	return true;
}

OXTError *OXTErrorKeyCapture::Mark(void)
{
	if (s_current == nil || OXTErrorsLocked::Count() != s_current -> m_level)
		return nil;
	OXTError *t_mark;
	t_mark = new (nothrow) OXTError;
	if (t_mark != nil)
		t_mark -> copyfrom(s_current -> m_current);
	return t_mark;
}

void OXTErrorKeyCapture::Caught(OXTError *p_mark)
{
	if (p_mark != nil && s_current != nil && OXTErrorsLocked::Count() == s_current -> m_level)
		s_current -> m_current . copyfrom(*p_mark);
}
