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

//
// OXTError class declarations
//
#ifndef	ERROR_H
#define	ERROR_H

#include "objecthandle.h"

class OXTScriptPoint;

class OXTErrorKeyCapture;
class OXTError
{
	friend class OXTErrorKeyCapture;
	OXTAutoStringRef buffer;
	uint2 errorline;
	uint2 errorpos;
	// OXT-Beyond: the object that has the script which errorline is in, once it
	// is known
	OXTObjectHandle errorowner;
	uint2 depth;
	Boolean thrown;
public:
	OXTError()
	{
		OXTMust(OXTStringCreateMutable(0, &buffer));
		errorline = errorpos = 0;
		depth = 0;
		thrown = False;
	}
	void add(uint2 id, OXTScriptPoint &);
	void add(uint2 id, uint2 line, uint2 pos);
	void add(uint2 id, uint2 line, uint2 pos, uint32_t);
	// void add(uint2 id, uint2 line, uint2 pos, const OXTString &);
	void add(uint2 id, uint2 line, uint2 pos, const char *);
	void add(uint2 id, uint2 line, uint2 pos, OXTValueRef);
	void append(OXTError& string);
	// OXT-Beyond: makes this error the same as p_other, its location and
	// whether it was thrown included (OXTNewSyntaxRetry)
	void copyfrom(OXTError& p_other);
	void copystringref(OXTStringRef s, Boolean t);
	bool copyasstringref(OXTStringRef &r_string);
	bool isthrown(void) const {return thrown;}
	void clear();
	Boolean isempty()
	{
		return OXTStringIsEmpty(*buffer);
	}
	// Whether its first line is that there was no memory
	bool saysnomemory(void) const;
	// OXT-Beyond: whether this error is as clear() leaves it, its location
	// and whether it was thrown included (OXTNewSyntaxRetry)
	bool isclear()
	{
		return OXTStringIsEmpty(*buffer) && errorline == 0 && errorpos == 0 &&
			depth == 0 && !thrown;
	}
	void geterrorloc(uint2 &line, uint2 &pos);
	void seterrorloc(uint2 line, uint2 pos)
	{
		errorline = line;
		errorpos = pos;
		errorowner = nil;
	}
	// OXT-Beyond: a handler in the script of p_owner has ended with this error.
	// The first that does is the one where it went wrong
	void adderrorowner(const OXTObjectHandle &p_owner);
	// nil if that is not known, or if it is no more
	OXTObject *geterrorowner(void)
	{
		return errorowner.IsValid() ? errorowner.Get() : nil;
	}

	// OXT-Beyond: adds p_other's lines after this one's, and takes its
	// location when this one has none yet (OXTErrorKeyCapture)
	void appendchain(OXTError& p_other);

private:
	void doadd(uint2 id, uint2 line, uint2 pos, OXTStringRef token);
	void setbuffer(OXTStringRef p_text);
	int nomemory(void) const;
};

////////////////////////////////////////////////////////////////////////////////

// The engine has two of these lists (docs/development/script-pipeline.md): why the
// script that runs has failed
extern OXTError *OXTeerror;
// and why a script does not compile
extern OXTError *OXTperror;

// The object whose script has the error of OXTeerror, as far as the way of the message
// tells: the first one that was left because of it. errorDialog is sent to it
// (nil if that is not known, or if it is no more)
OXTObject *OXTErrorsGetObject(void);
void OXTErrorsSetObject(const OXTObjectHandle &p_object);

// While there is one of these nothing is added to the lists: something is only tried, and
// all that matters is whether it fails.
class OXTErrorsLocked
{
public:
	OXTErrorsLocked(void)
	{
		s_count++;
	}

	~OXTErrorsLocked(void)
	{
		s_count--;
	}

	static bool Any(void)
	{
		return s_count > 0;
	}

	// How many there are, one inside the other
	static int Count(void)
	{
		return s_count;
	}

	// While a script waits, others run that know nothing of its locks (OXTU_saveprops)
	static void SetCount(int p_count)
	{
		s_count = p_count;
	}

	// From now on until no script runs any more (OXTU_resetprops): the debugger has shown
	// the error, and the handlers that it ends have no more to say
	static void StayLocked(void)
	{
		s_count++;
	}

private:
	OXTErrorsLocked(const OXTErrorsLocked&);
	OXTErrorsLocked& operator=(const OXTErrorsLocked&);

	static int s_count;
};

// Both lists are there, and empty, from one of these to the other
bool OXTErrorsInitialize(void);
void OXTErrorsFinalize(void);

////////////////////////////////////////////////////////////////////////////////

// "lock error dialogs" and the lockErrorDialogs of a script. While they are locked the
// debugger does not stop at an error. It ends when no script runs any more
// (OXTU_resetprops).
bool OXTErrorDialogsAreLocked(void);
void OXTErrorDialogsSetLocked(bool p_locked);

// The object whose script has locked them, or has set the lockErrorDialogs: it gets
// errorDialog in place of the one with the error. nil if there is none, or no more
OXTObject *OXTErrorDialogsGetReceiver(void);
void OXTErrorDialogsSetReceiver(const OXTObjectHandle &p_object);

// While there is one of these, they are locked. Then it is as it was before
class OXTErrorDialogsLocked
{
public:
	OXTErrorDialogsLocked(void)
		: m_before(OXTErrorDialogsAreLocked())
	{
		OXTErrorDialogsSetLocked(true);
	}

	~OXTErrorDialogsLocked(void)
	{
		OXTErrorDialogsSetLocked(m_before);
	}

private:
	OXTErrorDialogsLocked(const OXTErrorDialogsLocked&);
	OXTErrorDialogsLocked& operator=(const OXTErrorDialogsLocked&);

	bool m_before;
};

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond, QC 24321 (neville, openxtalk.org p=27608): the keys of a
// "sort ... by" are evaluated with errors locked, as they always were, so
// a failing key never changes whether the sort ends in an error, whether a
// dialog appears or where the debugger stops. But when the sort DID end in
// an error, that error used to be empty. While one of these is live, the
// lines a key's evaluation adds at the sort's own lock level are kept
// aside instead of dropped; Finish adds the FIRST failing key's lines to
// OXTeerror, only when the sort ends in an error. Errors locked deeper
// inside a key (a "there is a", a nested lock) are dropped as before, and
// a sort inside a key's function has its own capture.
class OXTExecContext;
class OXTErrorKeyCapture
{
public:
	OXTErrorKeyCapture();
	~OXTErrorKeyCapture();
	// Before each key, with the sort's OXTErrorsLocked not yet taken
	void Begin(void);
	// After each key: whether it evaluated
	void End(bool p_success);
	// After the last key, before the sort's statement reports its error
	void Finish(OXTExecContext& ctxt);

	// OXTError::add: whether a line added while errors are locked is kept
	static bool Capture(OXTError *p_error, uint2 id, uint2 line, uint2 pos, OXTStringRef p_token);
	// OXTError::adderrorowner: the same for the owner of a key's function
	static bool CaptureOwner(OXTError *p_error, const OXTObjectHandle &p_owner);
	// OXTKeywordsExecTry: Mark, as a try starts, copies what a capture at
	// the current lock level holds (nil when there is none, so a try
	// outside a sort's key allocates nothing); Caught, when
	// that try catches, puts it back, so only what the try itself caught
	// is dropped and a failure still pending around it is kept
	static OXTError *Mark(void);
	static void Caught(OXTError *p_mark);

private:
	OXTError m_current;
	OXTError m_first;
	bool m_have_first;
	bool m_live;
	int m_level;
	OXTErrorKeyCapture *m_previous;
	static OXTErrorKeyCapture *s_current;
};
#endif

