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

#ifndef __OXT_OBJECT_SCRIPT__
#define __OXT_OBJECT_SCRIPT__

#include "globdefs.h"
#include "parsedef.h"

class OXTHandler;
class OXTHandlerlist;
class OXTObject;
class OXTParentScriptUse;

// The script of an object: its text, the handlers that the text is compiled into when
// somebody first asks for them, and the behavior that goes with it.
//
// Every object has one, from its beginning to its end. OXTObject is what the rest of the
// engine asks (object.h), and the classes of objects do not know how it is done.

////////////////////////////////////////////////////////////////////////////////

class OXTObjectScript
{
public:
	explicit OXTObjectScript(OXTObject *p_object);
	~OXTObjectScript(void);

	// What a copy of an object starts with: the text and the behavior of this other one. It
	// compiles the text for itself, and it is no object's behavior yet
	void CopyFrom(const OXTObjectScript& p_script);

	////////// The text

	// It is never nil. After SetText the handlers are still those of the text before it
	// (Recompile)
	OXTStringRef GetText(void) const { return m_text; }
	void SetText(OXTStringRef p_text);

	// No text, and no handlers
	void Clear(void);

	////////// The handlers

	// nil if the text was not compiled yet, if there is a mistake in it, or if there is none
	OXTHandlerlist *GetHandlers(void) const { return m_handlers; }

	// For those who put handlers in by themselves: an empty list if there is none
	OXTHandlerlist *EnsureHandlers(void);

	// Compiles the text if that was not done yet. False if there is a mistake in it, which
	// p_tell has told once: the object gets scriptParsingError, and if nobody takes that, the
	// mistake is written to the terminal. False too if there was no memory for it this time
	bool Compile(bool p_tell);

	// The text is another one: compiles it into the handlers that are there, so that script
	// locals can go on (the preserveVariables). If this gives false, OXTperror says why, or is
	// empty: then there was no memory for it this time
	bool Recompile(void);

	// Whether it was compiled, and could not be
	bool HasMistake(void) const { return m_has_mistake; }

	// The handler of the object itself. nil if there is none
	OXTHandler *Find(Handler_type p_type, OXTNameRef p_name);

	// Whether a message by this name has to be sent to it at all
	bool Hears(OXTNameRef p_message);

	// The same for some that the engine would send all the time (HH_IDLE, say). Nothing is
	// compiled to answer this: it is false until the text is compiled for another reason
	bool IsKnownToHear(uint1 p_message) const { return (m_heard & p_message) != 0; }
	void SetIsKnownToHear(uint1 p_message) { m_heard |= p_message; }

	void DeleteHandlers(void);

	// The object has closed, and compiles its script again when that is asked for. But a
	// handler that runs stays, and so do script locals
	void DeleteHandlersAfterClose(void);

	// The object is being deleted, and nothing of it runs: those that LeaveHandlers has left
	// go too
	void DeleteAllHandlers(void);

	////////// While a handler runs

	// Handlers that run are not deleted, and their object is not either
	void Lock(void) { m_running += 1; }
	void Unlock(void)
	{
		m_running -= 1;
		if (m_running == 0 && s_left_handlers != nullptr)
			DeleteLeftHandlers();
	}
	uint4 GetRunning(void) const { return m_running; }

	// A script of a HyperCard stack can set the script of an object while that runs: the
	// handlers that run go on where they are, and the new text gets new ones. False if that
	// cannot be: the objects that have this one for their behavior keep their script locals by
	// its handlers, and script locals that are to go on (the preserveVariables) can only do
	// that in the same list. HyperCard had neither
	bool LeaveHandlers(void);

	////////// The behavior

	// What the object uses of it. nil if it has none
	OXTParentScriptUse *GetBehavior(void) const { return m_behavior; }
	void SetBehavior(OXTParentScriptUse *p_behavior);

	// The object that is the behavior. nil if there is none, or if it is not there now
	OXTObject *GetBehaviorObject(void) const;

	// Whether this object is on the list of those that others name for their behavior
	// (OXTParentScript)
	bool IsBehavior(void) const { return m_is_behavior; }
	void SetIsBehavior(bool p_is_behavior) { m_is_behavior = p_is_behavior; }

private:
	OXTObjectScript(const OXTObjectScript&) = delete;
	OXTObjectScript& operator = (const OXTObjectScript&) = delete;

	bool IsNothingToCompile(void) const;
	bool Parse(void);
	void FindWhatItHears(void);
	void TellMistake(void);
	void DeleteLeftHandlers(void);

	OXTObject *m_object;
	OXTStringRef m_text;
	OXTHandlerlist *m_handlers;
	OXTParentScriptUse *m_behavior;

	// How many handlers of it run, each time that one is called counting for itself
	uint4 m_running;

	uint1 m_heard;
	bool m_has_mistake;
	bool m_is_behavior;

	// Of all objects: what LeaveHandlers has left
	struct LeftHandlers;
	static LeftHandlers *s_left_handlers;
};

#endif
