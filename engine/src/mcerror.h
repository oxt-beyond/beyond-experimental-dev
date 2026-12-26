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
// MCError class declarations
//
#ifndef	ERROR_H
#define	ERROR_H

#include "mcsemaphore.h"
#include "objecthandle.h"

class MCScriptPoint;

class MCErrorKeyCapture;
class MCError
{
	friend class MCErrorKeyCapture;
	MCAutoStringRef buffer;
	uint2 errorline;
	uint2 errorpos;
	// OXT-Beyond: the object that has the script which errorline is in, once it
	// is known
	MCObjectHandle errorowner;
	uint2 depth;
	Boolean thrown;
public:
	MCError()
	{
		/* UNCHECKED */ MCStringCreateMutable(0, &buffer);
		errorline = errorpos = 0;
		depth = 0;
		thrown = False;
	}
	void add(uint2 id, MCScriptPoint &);
	void add(uint2 id, uint2 line, uint2 pos);
	void add(uint2 id, uint2 line, uint2 pos, uint32_t);
	// void add(uint2 id, uint2 line, uint2 pos, const MCString &);
	void add(uint2 id, uint2 line, uint2 pos, const char *);
	void add(uint2 id, uint2 line, uint2 pos, MCValueRef);
	void append(MCError& string);
	// OXT-Beyond: makes this error the same as p_other, its location and
	// whether it was thrown included (MCNewSyntaxRetry)
	void copyfrom(MCError& p_other);
	void copystringref(MCStringRef s, Boolean t);
	bool copyasstringref(MCStringRef &r_string);
	bool isthrown(void) const {return thrown;}
	void clear();
	Boolean isempty()
	{
		return MCStringIsEmpty(*buffer);
	}
	// OXT-Beyond: whether this error is as clear() leaves it, its location
	// and whether it was thrown included (MCNewSyntaxRetry)
	bool isclear()
	{
		return MCStringIsEmpty(*buffer) && errorline == 0 && errorpos == 0 &&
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
	void adderrorowner(const MCObjectHandle &p_owner);
	// nil if that is not known, or if it is no more
	MCObject *geterrorowner(void)
	{
		return errorowner.IsValid() ? errorowner.Get() : nil;
	}

	// OXT-Beyond: adds p_other's lines after this one's, and takes its
	// location when this one has none yet (MCErrorKeyCapture)
	void appendchain(MCError& p_other);

private:
	void doadd(uint2 id, uint2 line, uint2 pos, MCStringRef token);
};

////////////////////////////////////////////////////////////////////////////////

// The engine has two of these lists (docs/development/script-pipeline.md): why the
// script that runs has failed
extern MCError *MCeerror;
// and why a script does not compile
extern MCError *MCperror;

// The object whose script has the error of MCeerror, as far as the way of the message
// tells: the first one that was left because of it. errorDialog is sent to it
extern MCObjectHandle MCerrorptr;

// While this is locked nothing is added to the lists: something is only tried, and all
// that matters is whether it fails
extern MCSemaphore MCerrorlock;

// Both lists are there, and empty, from one of these to the other
bool MCErrorsInitialize(void);
void MCErrorsFinalize(void);

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond, QC 24321 (neville, openxtalk.org p=27608): the keys of a
// "sort ... by" are evaluated with errors locked, as they always were, so
// a failing key never changes whether the sort ends in an error, whether a
// dialog appears or where the debugger stops. But when the sort DID end in
// an error, that error used to be empty. While one of these is live, the
// lines a key's evaluation adds at the sort's own lock level are kept
// aside instead of dropped; Finish adds the FIRST failing key's lines to
// MCeerror, only when the sort ends in an error. Errors locked deeper
// inside a key (a "there is a", a nested lock) are dropped as before, and
// a sort inside a key's function has its own capture.
class MCExecContext;
class MCErrorKeyCapture
{
public:
	MCErrorKeyCapture();
	~MCErrorKeyCapture();
	// Before each key, with the sort's MCerrorlock not yet taken
	void Begin(void);
	// After each key: whether it evaluated
	void End(bool p_success);
	// After the last key, before the sort's statement reports its error
	void Finish(MCExecContext& ctxt);

	// MCError::add: whether a line added under MCerrorlock is kept
	static bool Capture(MCError *p_error, uint2 id, uint2 line, uint2 pos, MCStringRef p_token);
	// MCError::adderrorowner: the same for the owner of a key's function
	static bool CaptureOwner(MCError *p_error, const MCObjectHandle &p_owner);
	// MCKeywordsExecTry: Mark, as a try starts, copies what a capture at
	// the current lock level holds (nil when there is none, so a try
	// outside a sort's key allocates nothing); Caught, when
	// that try catches, puts it back, so only what the try itself caught
	// is dropped and a failure still pending around it is kept
	static MCError *Mark(void);
	static void Caught(MCError *p_mark);

private:
	MCError m_current;
	MCError m_first;
	bool m_have_first;
	bool m_live;
	int m_level;
	MCErrorKeyCapture *m_previous;
	static MCErrorKeyCapture *s_current;
};
#endif

