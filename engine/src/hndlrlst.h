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
// OXTHandlerlist class declarations
//
#ifndef	HANDLERLIST_H
#define	HANDLERLIST_H

#include "handler.h"

// The OXTHandlerArray class wraps a list of OXTHandler* pointers and provides log(n)
// searching for a handler using binary search. This is an improvement over the previous
// method which just iterated through a linked-list.
//
class OXTHandlerArray
{
public:
	OXTHandlerArray(void);
	~OXTHandlerArray(void);

	// Destroy the list of handlers, and the other names they have.
	void clear(void);

	// Sort the list of handlers ready for finding.
	void sort(void);

	// Find the handler with the given name. OXT-Beyond: a handler that is
	// written with the name comes before one that has it as another name.
	OXTHandler *find(OXTNameRef name);

	// OXT-Beyond: gives each handler that is not private, and whose name
	// begins with p_beginning, another name, which begins with p_other
	// instead (or, if not p_begins, the one handler of that name the name
	// p_other). It must be called after sort. A name that a handler has
	// already is left to it.
	void addothernames(OXTStringRef p_other, OXTStringRef p_beginning, bool p_begins);

	// Return the list of handler pointers.
	OXTHandler **get(void)
	{
		return m_handlers;
	}

	// Return the number of handlers.
	uint32_t count(void)
	{
		return m_count;
	}

	// OXT-Beyond: the number of other names there are, and one of them
	// with its handler
	uint32_t othercount(void)
	{
		return m_other_count;
	}

	OXTNameRef getother(uint32_t p_index, OXTHandler*& r_handler)
	{
		r_handler = m_others[p_index] . handler;
		return m_others[p_index] . name;
	}

	// Add a handler to the list.
	void append(OXTHandler *p_handler);

	// Search the array for a handler with the given name linearly.
	// This is used for validity checks and does not assume the list
	// is already sorted.
	bool exists(OXTNameRef name);

private:
	uint32_t m_count;
	OXTHandler **m_handlers;

	// OXT-Beyond: the other names of the handlers (addothernames), in the
	// order of the names' keys, as the handlers are
	struct OtherName
	{
		OXTNameRef name;
		OXTHandler *handler;
	};
	uint32_t m_other_count;
	OtherName *m_others;

	static int compare_handler(const void *a, const void *b);

	// The place of the name among the other names, or where it would be
	bool findother(OXTNameRef name, uint32_t& r_index);
};

typedef bool (*OXTHandlerlistListConstantsCallback)(void *p_context, OXTHandlerConstantInfo *info);
typedef bool (*OXTHandlerlistListVariablesCallback)(void *p_context, OXTVariable *p_variable);
typedef bool (*OXTHandlerlistListHandlersCallback)(void *p_context, Handler_type p_type, OXTHandler* p_handler, bool p_include_all);
typedef bool (*OXTHandlerlistListOtherNamesCallback)(void *p_context, OXTNameRef p_other, OXTHandler* p_handler);

class OXTHandlerlist
{
	// MW-2012-08-08: [[ BeforeAfter ]] The before/after handlers are stored
	//   in separate arrays - indices 4 and 5.
	// Store the handlers in six parallel arrays. The correct array to use
	// is given by (handlertype - 1).
	OXTHandlerArray handlers[6];

	OXTObject *parent;
	OXTVariable *vars;
	OXTVariable **globals;
	OXTHandlerConstantInfo *cinfo;
	uindex_t nglobals;
	uindex_t nconstants;

	// MW-2008-10-28: [[ ParentScripts ]] We keep track of the number of script
	//   local vars so we can store the index in the OXTVarrefs for when we
	//   execute in parent script context.
	uindex_t nvars;

	// MW-2008-10-28: [[ ParentScripts ]] We keep track of the initializers for
	//   the script locals so we can initialize the vars correctly when a use
	//   is used.
	OXTValueRef *vinits;

	// MW-2008-10-28: [[ ParentScripts ]] Store the old variables in a vector
	//   rather than a list. Once a variable has been re-used when re-compiling
	//   its entry will be set to NULL. This change means we preserve the index
	//   for variable preservation in parentScripts.
	static OXTVariable **s_old_variables;
	static uint32_t s_old_variable_count;

	// MW-2008-10-28: [[ ParentScripts ]] This is used when re-parsing if
	//   preserveVariables is set. It is used to rework the list of variables
	//   on a per-use basis of a parentscript. It is a mapping of old var
	//   index to new var index. OXT-Beyond: there is one for each script, so that
	//   returnoldvariable finds which of the old ones a variable was.
	static uint32_t *s_old_variable_map;
	static bool returnoldvariable(OXTVariable *p_variable, uint32_t p_new_index);

public:
	OXTHandlerlist();
	~OXTHandlerlist();
	void reset(void);
	OXTObject *getparent();
	// MW-2011-08-23: [[ UQL ]] 'ignore_uql' ignores UQL vars when searching.
    //   This is used when going from handler to script scope for var searches.
	Parse_stat findvar(OXTNameRef name, bool ignore_uql, OXTVarref **);
	Parse_stat newvar(OXTNameRef name, OXTValueRef init, OXTVarref **, Boolean initialised);
	Parse_stat findconstant(OXTNameRef name, OXTExpression **);
	Parse_stat newconstant(OXTNameRef name, OXTValueRef value);
	bool getlocalnames(OXTListRef& r_list);
	bool getglobalnames(OXTListRef& r_list);
	void newglobal(OXTNameRef name);
	// OXT-Beyond: the counts of the script's variables, constants and
	// globals, and taking back those declared since they were got
	// (OXTNewSyntaxRetry)
	void getdeclarations(uindex_t r_counts[3]);
	void undeclare(const uindex_t p_counts[3]);
	
    Parse_stat parse(OXTObject *, OXTDataRef);
    Parse_stat parse(OXTObject *, OXTStringRef);
	
	Exec_stat findhandler(Handler_type, OXTNameRef name, OXTHandler *&);
	bool hashandler(Handler_type type, OXTNameRef name);
	void addhandler(Handler_type type, OXTHandler *handler);
	// OXT-Beyond: gives the handlers named p_name the name p_other too. With
	// a * at the end of both, those whose name begins so
	void addothernames(OXTStringRef p_other, OXTStringRef p_name);

	uindex_t getnglobals(void);
	OXTVariable *getglobal(uindex_t p_index);
    bool enumerate(OXTExecContext& ctxt, bool p_include_private, bool p_first, uindex_t& r_count, OXTStringRef*& r_handlers);
	
	bool listconstants(OXTHandlerlistListConstantsCallback p_callback, void *p_context);
	bool listhandlers(OXTHandlerlistListHandlersCallback p_callback, void *p_context, bool p_include_all);
	bool listothernames(OXTHandlerlistListOtherNamesCallback p_callback, void *p_context);
    bool listvariables(OXTHandlerlistListVariablesCallback p_callback, void *p_context);
    bool listglobals(OXTHandlerlistListVariablesCallback p_callback, void *p_context);
    
	uindex_t getnvars(void)
	{
		return nvars;
	}

	OXTVariable *getvars(void)
	{
		return vars;
	}

	OXTValueRef *getvinits(void)
	{
		return vinits;
	}

	Boolean hashandlers()
	{
		return handlers[0] . count() != 0;
	}
	Boolean hasvars()
	{
		return vars != NULL;
	}
};
#endif
