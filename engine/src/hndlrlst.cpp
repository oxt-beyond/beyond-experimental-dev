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
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "scriptpt.h"

#include "hndlrlst.h"
#include "nomemory.h"
#include "handler.h"
#include "keywords.h"
#include "literal.h"
#include "oxterror.h"
#include "scriptcontexts.h"
#include "scriptobject.h"
#include "util.h"
#include "variable.h"
#include "oxtstring.h"

#include "engine-settings.h"

////////////////////////////////////////////////////////////////////////////////

OXTVariable **OXTHandlerlist::s_old_variables = NULL;
uint32_t OXTHandlerlist::s_old_variable_count = 0;
uint32_t *OXTHandlerlist::s_old_variable_map;

////////////////////////////////////////////////////////////////////////////////

OXTHandlerArray::OXTHandlerArray(void)
{
	m_count = 0;
	m_handlers = NULL;
	m_other_count = 0;
	m_others = NULL;
}

OXTHandlerArray::~OXTHandlerArray(void)
{
	clear();
}

// Destroy the list of handlers.
// First iterate through the list delete'ing each pointer.
// Then delete the array.
void OXTHandlerArray::clear(void)
{
	for(uint32_t i = 0; i < m_count; ++i)
		delete m_handlers[i];
	free(m_handlers);

	m_handlers = NULL;
	m_count = 0;

	for(uint32_t i = 0; i < m_other_count; ++i)
		OXTValueRelease(m_others[i] . name);
	free(m_others);

	m_others = NULL;
	m_other_count = 0;
}

void OXTHandlerArray::append(OXTHandler *p_handler)
{
	// (A script that lacks a handler does not run: OXTObjectScript::Parse)
	if (!OXTOrTellScript(OXTMemoryReallocate(m_handlers, sizeof(OXTHandler *) * (m_count + 1), m_handlers)))
	{
		delete p_handler;
		return;
	}
	m_handlers[m_count] = p_handler;
	m_count += 1;
}

void OXTHandlerArray::sort(void)
{
	// (There is no list yet when there are no handlers)
	if (m_count > 1)
		qsort(m_handlers, m_count, sizeof(OXTHandler *), compare_handler);
}

OXTHandler *OXTHandlerArray::find(OXTNameRef p_name)
{
	uint32_t t_low, t_high;
	t_low = 0;
	t_high = m_count;
	while(t_low < t_high)
	{
		uint32_t t_mid;
		t_mid = t_low + (t_high - t_low) / 2;

		compare_t d;
		d = OXTCompare(OXTNameGetCaselessSearchKey(p_name), OXTNameGetCaselessSearchKey(m_handlers[t_mid] -> getname()));

		if (d < 0)
			t_high = t_mid;
		else if (d > 0)
			t_low = t_mid + 1;
		else
			return m_handlers[t_mid];
	}

	uint32_t t_other;
	if (m_other_count != 0 && findother(p_name, t_other))
		return m_others[t_other] . handler;

	return NULL;
}

bool OXTHandlerArray::findother(OXTNameRef p_name, uint32_t& r_index)
{
	uint32_t t_low, t_high;
	t_low = 0;
	t_high = m_other_count;
	while(t_low < t_high)
	{
		uint32_t t_mid;
		t_mid = t_low + (t_high - t_low) / 2;

		compare_t d;
		d = OXTCompare(OXTNameGetCaselessSearchKey(p_name), OXTNameGetCaselessSearchKey(m_others[t_mid] . name));

		if (d < 0)
			t_high = t_mid;
		else if (d > 0)
			t_low = t_mid + 1;
		else
		{
			r_index = t_mid;
			return true;
		}
	}
	r_index = t_low;
	return false;
}

void OXTHandlerArray::addothernames(OXTStringRef p_other, OXTStringRef p_beginning, bool p_begins)
{
	for(uint32_t i = 0; i < m_count; ++i)
	{
		if (m_handlers[i] -> isprivate())
			continue;

		OXTStringRef t_name;
		t_name = OXTNameGetString(m_handlers[i] -> getname());

		OXTNewAutoNameRef t_other;
		if (p_begins)
		{
			if (!OXTStringBeginsWith(t_name, p_beginning, kOXTStringOptionCompareCaseless))
				continue;

			OXTAutoStringRef t_rest, t_whole;
			if (!OXTStringCopySubstring(t_name, OXTRangeMake(OXTStringGetLength(p_beginning), UINDEX_MAX), &t_rest) ||
					!OXTStringFormat(&t_whole, "%@%@", p_other, *t_rest) ||
					!OXTNameCreate(*t_whole, &t_other))
				return;
		}
		else if (!OXTStringIsEqualTo(t_name, p_beginning, kOXTStringOptionCompareCaseless) ||
				!OXTNameCreate(p_other, &t_other))
			continue;

		uint32_t t_index;
		if (find(*t_other) != NULL || findother(*t_other, t_index))
			continue;

		OtherName *t_others;
		t_others = (OtherName *)realloc(m_others, sizeof(OtherName) * (m_other_count + 1));
		if (t_others == NULL)
			return;
		m_others = t_others;
		memmove(m_others + t_index + 1, m_others + t_index, sizeof(OtherName) * (m_other_count - t_index));
		m_others[t_index] . name = t_other . Take();
		m_others[t_index] . handler = m_handlers[i];
		m_other_count += 1;
	}
}

// This method searches the handler array to determine if a handler already
// exists. We use a linear search here since we can't guarantee the list is
// sorted (it is called during parsing).
bool OXTHandlerArray::exists(OXTNameRef p_name)
{
	for(uint4 i = 0; i < m_count; ++i)
		if (m_handlers[i] -> hasname(p_name))
			return true;

	return false;
}

int OXTHandlerArray::compare_handler(const void *a, const void *b)
{
	OXTHandler *ha, *hb;
	ha = *(OXTHandler **)a;
	hb = *(OXTHandler **)b;

	return OXTCompare(OXTNameGetCaselessSearchKey(ha -> getname()), OXTNameGetCaselessSearchKey(hb -> getname()));
}

////

OXTHandlerlist::OXTHandlerlist()
{
	parent = NULL;
	vars = NULL;
	vinits = NULL;
	globals = NULL;
	cinfo = NULL;
	nglobals = 0;
	nconstants = 0;
	nvars = 0;
}

OXTHandlerlist::~OXTHandlerlist()
{
	reset();
}

void OXTHandlerlist::reset(void)
{
	// MW-2012-09-05: [[ Bug ]] Make sure we reset the lists of before and after
	//   as well as the others.
	for(uint32_t i = 0; i < 6; ++i)
		handlers[i] . clear();

	OXTVariable *vtmp;
	while (vars != NULL)
	{
		vtmp = vars;
		vars = vars->getnext();
		delete vtmp;
	}

	for(uint32_t i = 0; i < nvars; i++)
		OXTValueRelease(vinits[i]);
	delete[] vinits; /* Allocated with new[] */
	vinits = NULL;
	nvars = 0;

	delete[] globals; /* Allocated with new[] */
	globals = NULL;
	nglobals = 0;

	for(uint32_t i = 0; i < nconstants; i++)
	{
		OXTValueRelease(cinfo[i] . name);
		OXTValueRelease(cinfo[i] . value);
	}
	delete[] cinfo; /* Allocated with new[] */
	cinfo = NULL;
	nconstants = 0;
}

OXTObject *OXTHandlerlist::getparent()
{
	return parent;
}

// MW-2011-08-23: [[ UQL ]] If 'ignore_url' is true, then any vars that have the
//   UQL attribute will be ignore for the search.
Parse_stat OXTHandlerlist::findvar(OXTNameRef p_name, bool p_ignore_uql, OXTVarref **dptr)
{
	OXTVariable *tmp;

	uint32_t t_vindex;
	for (tmp = vars, t_vindex = 0 ; tmp != NULL ; tmp = tmp->getnext(), t_vindex += 1)
		if ((!tmp -> isuql() || !p_ignore_uql) && tmp->hasname(p_name))
		{
			*dptr = new (nothrow) OXTVarref(tmp, t_vindex);
			return PS_NORMAL;
		}

	uindex_t i;
	for (i = 0 ; i < nglobals ; i++)
	{
		if (globals[i]->hasname(p_name))
		{
			*dptr = globals[i] -> newvarref();
			return PS_NORMAL;
		}
	}

	if (OXTNameIsEqualToCaseless(p_name, OXTN_msg))
	{
		*dptr = new (nothrow) OXTVarref(OXTGlobalVariablesGetMessageBox());
		return PS_NORMAL;
	}

	if (OXTNameIsEqualToCaseless(p_name, OXTN_each))
	{
		*dptr = new (nothrow) OXTVarref(OXTGlobalVariablesGetEach());
		return PS_NORMAL;
	}

	// In server mode, we need to resolve $ vars in the context of the global
	// scope. (This doesn't happen in non-server mode as there is never any
	// 'code' in 'global' scope).
	if (OXTStringGetNativeCharAtIndex(OXTNameGetString(p_name), 0) == '$')
	{
		for (tmp = OXTGlobalVariablesGetNewest() ; tmp != NULL ; tmp = tmp->getnext())
			if (tmp->hasname(p_name))
			{
				*dptr = tmp -> newvarref();
				return PS_NORMAL;
			}
		OXTVariable *t_global;
		OXTMust(OXTVariable::ensureglobal(p_name, t_global));
		*dptr = t_global -> newvarref();
		return PS_NORMAL;
	}

	OXTExecContext *ctxtptr = OXTScriptContexts::GetDebugged();
	if (ctxtptr != nil)
	{
		if (ctxtptr->GetHandlerList() != this)
		{
			// (A page of the server's has no handler)
			if (ctxtptr->GetHandler() == nil || ctxtptr->GetHandler()->findvar(p_name, dptr) != PS_NORMAL)
				return ctxtptr->GetHandlerList()->findvar(p_name, false, dptr);
			else
				return PS_NORMAL;
		}
	}

	return PS_NO_MATCH;
}

Parse_stat OXTHandlerlist::newvar(OXTNameRef p_name, OXTValueRef p_init, OXTVarref **newptr, Boolean initialised)
{
	// (A script can have more of them than there is memory for a list of)
	if (!OXTOrTellScript(OXTU_tryrealloc((char **)&vinits, nvars, nvars + 1, sizeof(OXTValueRef))))
		return PS_ERROR;

	OXTVariable *t_new_variable;

	if (!initialised && s_old_variables != NULL)
	{
		uint32_t t_index;
		for(t_index = 0, t_new_variable = NULL; t_index < s_old_variable_count; t_index += 1)
			if (s_old_variables[t_index] != NULL && s_old_variables[t_index] -> hasname(p_name))
			{
				t_new_variable = s_old_variables[t_index];
				break;
			}

		if (t_new_variable != NULL)
		{
			t_new_variable -> setnext(NULL);
			s_old_variables[t_index] = NULL;

			// MW-2008-10-28: [[ ParentScripts ]] Fill in the variable map.
			s_old_variable_map[t_index] = nvars;
		}
	}
	else
		t_new_variable = NULL;

	if (t_new_variable == NULL)
		OXTMust(OXTVariable::createwithname(p_name, t_new_variable));

	OXTVariable *lastvar = vars;
	if (vars == NULL)
		vars = lastvar = t_new_variable;
	else
	{
		while (lastvar->getnext() != NULL)
			lastvar = lastvar->getnext();
		lastvar->setnext(t_new_variable);
		lastvar = lastvar->getnext();
	}

	if (initialised)
	{
		if (p_init != nil)
			lastvar->setvalueref(p_init);
		else
		{
			// MW-2011-08-22: [[ Bug ]] We are initializing a UQL in server script
			//   scope - so set it as a UQL.
			lastvar->setvalueref(p_name);
			lastvar->setuql();
		}
	}

	// MW-2008-10-28: [[ ParentScripts ]] Make a varref for a script local variable.
	*newptr = new (nothrow) OXTVarref(lastvar, nvars);

	// MW-2008-10-28: [[ ParentScripts ]] Extend the vinits array
	// MW-2011-08-22: [[ Bug ]] Don't clone the init when we are creating a UQL in
	//   global script scope (never used as parentscript so irrelevant).
	if (p_init != nil)
		vinits[nvars] = OXTValueRetain(p_init);
	else
		vinits[nvars] = p_init;

	// MW-2008-10-28: [[ ParentScripts ]] Increment the number of vars
	nvars += 1;

	return PS_NORMAL;
}

Parse_stat OXTHandlerlist::findconstant(OXTNameRef p_name, OXTExpression **dptr)
{
	uindex_t i;
	for (i = 0 ; i < nconstants ; i++)
		if (OXTNameIsEqualToCaseless(p_name, cinfo[i].name))
		{
			*dptr = new (nothrow) OXTLiteral(cinfo[i].value);
			return PS_NORMAL;
		}
	return PS_NO_MATCH;
}

Parse_stat OXTHandlerlist::newconstant(OXTNameRef p_name, OXTValueRef p_value)
{
	if (!OXTOrTellScript(OXTU_tryrealloc((char **)&cinfo, nconstants, nconstants + 1, sizeof(OXTHandlerConstantInfo))))
		return PS_ERROR;
    cinfo[nconstants].name = OXTValueRetain(p_name);
	cinfo[nconstants++].value = OXTValueRetain(p_value);
	return PS_NORMAL;
}

bool OXTHandlerlist::getlocalnames(OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable(',', &t_list))
		return false;
	for (OXTVariable *t_var = vars; t_var != nil; t_var = t_var->getnext())
		if (!OXTListAppend(*t_list, t_var->getname()))
			return false;

	return OXTListCopy(*t_list, r_list);
}

bool OXTHandlerlist::getglobalnames(OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable(',', &t_list))
		return false;
	for (uinteger_t i = 0 ; i < nglobals ; i++)
		if (!OXTListAppend(*t_list, globals[i]->getname()))
			return false;

	return OXTListCopy(*t_list, r_list);
}

// OK-2008-06-25: <Bug where the variableNames property would return duplicate global names>
uindex_t OXTHandlerlist::getnglobals(void)
{
	return nglobals;
}

OXTVariable *OXTHandlerlist::getglobal(uindex_t p_index)
{
	return globals[p_index];
}



void OXTHandlerlist::newglobal(OXTNameRef p_name)
{
	// Check to see if the global is already listed
	for(unsigned int i = 0; i < nglobals; ++i)
		if (globals[i] -> hasname(p_name))
			return;
	
	// Ensure a global exists with the given name
	OXTVariable *gptr;
	OXTMust(OXTVariable::ensureglobal(p_name, gptr));
	
	// Add the global to the list
	if (!OXTOrTellScript(OXTU_tryrealloc((char **)&globals, nglobals, nglobals + 1, sizeof(OXTVariable *))))
		return;
	globals[nglobals++] = gptr;
}

void OXTHandlerlist::getdeclarations(uindex_t r_counts[3])
{
	r_counts[0] = nvars;
	r_counts[1] = nconstants;
	r_counts[2] = nglobals;
}

// If newvar took this variable from the old ones, which keep their values, it is one of
// them again: the declaration that is read once more will take it once more
bool OXTHandlerlist::returnoldvariable(OXTVariable *p_variable, uint32_t p_new_index)
{
	if (s_old_variables == NULL)
		return false;

	for(uint32_t i = 0; i < s_old_variable_count; ++i)
		if (s_old_variable_map[i] == p_new_index)
		{
			p_variable -> setnext(nil);
			s_old_variables[i] = p_variable;
			s_old_variable_map[i] = 0xffffffff;
			return true;
		}

	return false;
}

void OXTHandlerlist::undeclare(const uindex_t p_counts[3])
{
	if (nvars > p_counts[0])
	{
		// The variables are a list, in the order newvar appends them
		OXTVariable *t_last = nil;
		OXTVariable *t_var = vars;
		for(uindex_t i = 0; i < p_counts[0]; i++)
		{
			t_last = t_var;
			t_var = t_var -> getnext();
		}
		if (t_last != nil)
			t_last -> setnext(nil);
		else
			vars = nil;
		for(uint32_t i = p_counts[0]; t_var != nil; i++)
		{
			OXTVariable *t_next = t_var -> getnext();
			if (!returnoldvariable(t_var, i))
				delete t_var;
			t_var = t_next;
		}

		while (nvars > p_counts[0])
		{
			nvars--;
			OXTValueRelease(vinits[nvars]);
		}
	}

	while (nconstants > p_counts[1])
	{
		nconstants--;
		OXTValueRelease(cinfo[nconstants] . name);
		OXTValueRelease(cinfo[nconstants] . value);
	}

	// (Only the references: the globals themselves are nobody's, variable.h)
	if (nglobals > p_counts[2])
		nglobals = p_counts[2];
}

// OXT-Beyond: a "local" or "constant" declaration at the script's top
// level, read as a handler is (OXTNewSyntaxRetry): one that compiles
// without the syntax new in OXT-Beyond compiles as it did, and only one
// that does not is read again with it, so that "local sHelp = """" may
// open multi-line text there too. One that compiles neither way is read
// as before once more, to fail as it did
template<class T>
static Parse_stat OXTHandlerlistParseDeclaration(OXTScriptPoint &sp)
{
	OXTNewSyntaxRetry t_retry(sp);
	T *t_declaration = new (nothrow) T;
	Parse_stat t_parsed = t_declaration -> parse(sp);
	if (t_retry . Failed(t_parsed) && t_retry . Again())
	{
		delete t_declaration;
		t_declaration = new (nothrow) T;
		t_parsed = t_declaration -> parse(sp);
		if (t_retry . Failed(t_parsed))
		{
			delete t_declaration;
			t_retry . Undo();
			t_declaration = new (nothrow) T;
			t_parsed = t_declaration -> parse(sp);
			t_retry . Finish(t_parsed);
		}
	}
	delete t_declaration;
	return t_parsed;
}

Parse_stat OXTHandlerlist::parse(OXTObject *objptr, OXTDataRef script_utf8)
{
	Parse_stat status = PS_NORMAL;

	// OXT-Beyond: the lines that give the handlers other names, two
	// strings each (OXTScriptPoint::readalias)
	OXTAutoStringRefArray t_aliases;

	// MW-2008-01-30: [[ Bug 5781 ]] Make sure we clear the parse error stack before
	//   parsing. Otherwise we get bogus errors...
	if (!OXTperror -> isempty())
		OXTperror -> clear();

	OXTScriptPoint sp(objptr, this, script_utf8);

	// MW-2008-11-02: Its possible for the objptr to be NULL if this is inert execution
	//   (for example 'getdefaultprinter()' on Linux) so don't indirect in this case.
	// OXT-Beyond: the script of the object alone is a parentscript. A statement that is
	//   sent to the object is compiled for it too, and so is an expression of which the
	//   value is asked there. (The objects that have it as their behavior lost all that
	//   they had in its variables then)
	bool t_is_parent_script;
	t_is_parent_script = OXTScriptObjectIsBehavior(objptr, this);

	// MW-2009-11-24: [[ Bug 8448 ]] Make sure we don't do any variable preservation stuff
	//   if there are no variables to preserve.
	if (OXTEngineScriptSettings() . preserve_variables && nvars != 0)
	{
		// MW-2008-11-02: [[ ParentScripts ]] Rejig the old variables list to be a vector
		//   so we can preserve the ordering for later mapping.
		s_old_variables = new (nothrow) OXTVariable *[nvars];
		OXTMust(s_old_variables != nullptr);
		s_old_variable_count = nvars;
		for(uint32_t i = 0; vars != NULL; vars = vars -> getnext(), i++)
			s_old_variables[i] = vars;
		
		// MW-2008-10-28: [[ ParentScripts ]] Allocate an array for the var remapping.
		//   (OXT-Beyond: also if this object is no parentscript, for undeclare)
		s_old_variable_map = new (nothrow) uint32_t[nvars];
		OXTMust(s_old_variable_map != nullptr);

		// We initialize the map to all 0xffffffff's - this indicates that the existing
		// value should not be brought forward.
		memset(s_old_variable_map, 255, sizeof(uint32_t) * nvars);
	}
	else
		s_old_variables = NULL;

	reset();

	Bool finished = False;
	parent = objptr;
	while (status != PS_ERROR && !finished)
	{
		Symbol_type type;
		const LT *te;

		switch (sp.next(type))
		{
		case PS_NORMAL:
			if (sp.lookup(SP_HANDLER, te) != PS_NORMAL)
			{
				OXTAutoStringRef t_other, t_name;
				if (type == ST_ID && sp . readalias(&t_other, &t_name) &&
						!(t_aliases . Push(*t_other) && t_aliases . Push(*t_name)))
				{
					status = PS_ERROR;
					break;
				}
				sp.skip_eol();
			}
			else
			{
				OXTHandler *newhandler;
				switch (te->type)
				{
				case TT_HANDLER:
				{
					bool t_is_private;
					t_is_private = false;
					if (te -> which == HT_PRIVATE)
					{
						sp.next(type);

						// OXT-Beyond: only a handler can be private. "private
						// constant kFoo", "private local sFoo" and "private
						// private foo" were compiled as a handler up to an
						// "end kFoo", and that was then put into a list of
						// handlers that there isn't: the engine ended
						if (sp.lookup(SP_HANDLER, te) != PS_NORMAL ||
								te -> type != TT_HANDLER || te -> which == HT_PRIVATE ||
								te -> which == HT_GETPROP || te -> which == HT_SETPROP ||
								te -> which == HT_BEFORE || te -> which == HT_AFTER)
						{
							sp.adderror(PE_HANDLERLIST_BADHANDLER);
							status = PS_ERROR;
							break;
						}

						t_is_private = true;
					}
					newhandler = new (nothrow) OXTHandler((uint1)te->which, t_is_private);

					// OXT-Beyond: a handler that compiles without the syntax
					// from HyperXTalk compiles as it did; only one that does
					// not is read again with it, and one that does not
					// compile either way is read as before once more, to
					// fail as it did (OXTNewSyntaxRetry)
					OXTNewSyntaxRetry t_retry(sp);
					Parse_stat t_parsed;
					t_parsed = newhandler->parse(sp, te->which == HT_GETPROP || te->which == HT_SETPROP);
					if (t_retry . Failed(t_parsed) && t_retry . Again())
					{
						delete newhandler;
						newhandler = new (nothrow) OXTHandler((uint1)te->which, t_is_private);
						t_parsed = newhandler->parse(sp, te->which == HT_GETPROP || te->which == HT_SETPROP);
						if (t_retry . Failed(t_parsed))
						{
							sp.sethandler(NULL);
							delete newhandler;
							t_retry . Undo();
							newhandler = new (nothrow) OXTHandler((uint1)te->which, t_is_private);
							t_parsed = newhandler->parse(sp, te->which == HT_GETPROP || te->which == HT_SETPROP);
							t_retry . Finish(t_parsed);
						}
					}

					if (t_parsed != PS_NORMAL)
					{
						sp.sethandler(NULL);
						delete newhandler;
						sp.adderror(PE_HANDLERLIST_BADHANDLER);
						status = PS_ERROR;
						break;
					}

					sp.sethandler(NULL);

					// MW-2008-07-21: [[ Bug 6779 ]] If a handler of the given type already exists
					//   with the same name then don't include it in the list. At some point we
					//   probably want this to cause a warning.
					if (!handlers[te -> which - 1] . exists(newhandler -> getname()))
						handlers[te -> which - 1] . append(newhandler);
					else
						delete newhandler;
				}
				break;
				case TT_VARIABLE:
					sp.sethandler(NULL);
					switch (te->which)
					{
					case S_GLOBAL:
						{
							OXTGlobal *gptr = new (nothrow) OXTGlobal;
							if (gptr->parse(sp) != PS_NORMAL)
							{
								sp.adderror(PE_HANDLER_BADVAR);
								status = PS_ERROR;
							}
							delete gptr;
							break;
						}
					case S_LOCAL:
						{
							if (OXTHandlerlistParseDeclaration<OXTLocalVariable>(sp) != PS_NORMAL)
							{
								sp.adderror(PE_HANDLER_BADVAR);
								status = PS_ERROR;
							}
							break;
						}
					case S_CONSTANT:
						{
							if (OXTHandlerlistParseDeclaration<OXTLocalConstant>(sp) != PS_NORMAL)
							{
								sp.adderror(PE_HANDLER_BADVAR);
								status = PS_ERROR;
							}
							break;
						}
					default:
						break;
					}
					break;
				default:
					break;
				}
			}
			break;
		case PS_EOF:
			finished = True;
			break;
		case PS_EOL:
			if (sp.skip_eol() != PS_NORMAL)
			{
				sp.adderror(PE_HANDLERLIST_BADEOL);
				status = PS_ERROR;
			}
			break;
		default:
			sp.adderror(PE_HANDLERLIST_BADCHAR);
			status = PS_ERROR;
			break;
		}
	}

	if (s_old_variables != NULL)
	{
		for(uint32_t i = 0; i < s_old_variable_count; ++i)
			if (s_old_variables[i] != NULL)
				delete s_old_variables[i];
	}

	delete[] s_old_variables;
	s_old_variables = NULL;

	if (status != PS_ERROR)
	{
		// MW-2012-10-17: [[ Bug 10475 ]] Make sure we sort all the handler arrays!
		for(uint32_t i = 0; i < 6; i++)
			handlers[i] . sort();

		for(uindex_t i = 0; i + 1 < t_aliases . Count(); i += 2)
			addothernames(t_aliases[i], t_aliases[i + 1]);
	}

	if (t_is_parent_script)
	{
		if (s_old_variable_map != NULL && status != PS_ERROR)
			OXTScriptObjectKeepBehaviorVariables(objptr, s_old_variable_map, vars, vinits, nvars);
		else
			OXTScriptObjectClearBehaviorVariables(objptr);
	}

	delete[] s_old_variable_map;
	s_old_variable_map = NULL;

	return status;
}

Parse_stat OXTHandlerlist::parse(OXTObject *objptr, OXTStringRef p_script)
{
    OXTAutoDataRef t_utf16_script;
    unichar_t *t_unicode_string;
    uint32_t t_length;
    if (!OXTStringConvertToUnicode(p_script, t_unicode_string, t_length))
    {
        OXTperror -> add(PE_OUTOFMEMORY, 0, 0);
        return PS_ERROR;
    }
    if (!OXTDataCreateWithBytesAndRelease((byte_t *)t_unicode_string, (t_length + 1) * 2, &t_utf16_script))
    {
        OXTMemoryDeleteArray(t_unicode_string);
        OXTperror -> add(PE_OUTOFMEMORY, 0, 0);
        return PS_ERROR;
    }
    return parse(objptr, *t_utf16_script);
}

Exec_stat OXTHandlerlist::findhandler(Handler_type type, OXTNameRef name, OXTHandler *&handret)
{
	assert(type > 0 && type <= 6);

	handret = handlers[type - 1] . find(name);
	if (handret != NULL)
		return ES_NORMAL;

	return ES_NOT_FOUND;
}

void OXTHandlerlist::addothernames(OXTStringRef p_other, OXTStringRef p_name)
{
	bool t_begins;
	t_begins = OXTStringEndsWithCString(p_name, (const char_t *)"*", kOXTStringOptionCompareExact);

	OXTAutoStringRef t_other, t_name;
	if (!OXTStringCopySubstring(p_other, OXTRangeMake(0, OXTStringGetLength(p_other) - (t_begins ? 1 : 0)), &t_other) ||
			!OXTStringCopySubstring(p_name, OXTRangeMake(0, OXTStringGetLength(p_name) - (t_begins ? 1 : 0)), &t_name))
		return;

	for(uint32_t i = 0; i < 6; i++)
		handlers[i] . addothernames(*t_other, *t_name, t_begins);
}

bool OXTHandlerlist::hashandler(Handler_type type, OXTNameRef name)
{
	return handlers[type - 1] . exists(name);
}

void OXTHandlerlist::addhandler(Handler_type type, OXTHandler *handler)
{
	handlers[type - 1] . append(handler);
	handlers[type - 1] . sort();
}

static const char *s_handler_types[] =
{
    "M",
    "F",
    "G",
    "S",
	// MW-2012-09-07: [[ BeforeAfter ]] Make sure before/after appear in the handlerlist.
    "B",
    "A",
};

static bool enumerate_handlers(OXTExecContext& ctxt, bool p_include_private, const char *p_type, OXTHandlerArray& p_handlers, uindex_t& r_count, OXTStringRef*& r_handlers, bool p_first = false, OXTObject *p_object = nil)
{
    OXTAutoArray<OXTStringRef> t_handlers;
    OXTAutoStringRef t_long_id;
	for(uint32_t j = 0; j < p_handlers . count(); ++j)
	{
		OXTHandler *t_handler;
		t_handler = p_handlers . get()[j];
        
        if (t_handler->isprivate() && !p_include_private)
        {
            continue;
        }
        
		OXTStringRef t_string;
        const char *t_format;
        
        // OK-2008-07-23 : Add the object long id to the first handler from each object. This will
		// allow the script editor to look up handlers faster.
		if (p_first && p_object != nil)
        {
            t_format = "%s%s %@ %d %d %@";
            OXTScriptObjectGetLongId(ctxt, p_object, &t_long_id);
        }
        else
            t_format = "%s%s %@ %d %d";
        
        OXTMust(OXTStringFormat(t_string,
                               t_format,
                               t_handler->isprivate() ? "P" : "",
                               p_type,
                               t_handler->getname(),
                               t_handler->getstartline(),
                               t_handler->getendline(),
                               *t_long_id));
		
		OXTOrTellScript(t_handlers . Push(t_string));
		p_first = false;
	}
	
    t_handlers . Take(r_handlers, r_count);
	return p_first;
}

bool OXTHandlerlist::enumerate(OXTExecContext& ctxt, bool p_include_private, bool p_first, uindex_t& r_count, OXTStringRef*& r_handlers)
{
	// OK-2008-07-23 : Added parent object reference for script editor.
	OXTObject *t_object;
	t_object = getparent();
    
    OXTAutoArray<OXTStringRef> t_handlers;
    
    for (uindex_t i = 0; i < 6; i++)
    {
        OXTStringRef *t_handler_array;
        t_handler_array = nil;
        uindex_t t_count;
        
        p_first = enumerate_handlers(ctxt, p_include_private, s_handler_types[i], handlers[i], t_count, t_handler_array, p_first, t_object);
        for (uindex_t j = 0; j < t_count; j++)
            OXTOrTellScript(t_handlers . Push(t_handler_array[j]));
        
        OXTMemoryDeleteArray(t_handler_array);
    }
    
    t_handlers . Take(r_handlers, r_count);
	return p_first;
}

bool OXTHandlerlist::listconstants(OXTHandlerlistListConstantsCallback p_callback, void *p_context)
{
	for(uindex_t i = 0; i < nconstants; i++)
	{
		if (!p_callback(p_context,
						&cinfo[i]))
		{
			return false;
		}
	}
	
	return true;
}

bool OXTHandlerlist::listvariables(OXTHandlerlistListVariablesCallback p_callback, void *p_context)
{
    
    for (OXTVariable *t_var = vars; t_var != nil; t_var = t_var->getnext())
    {
        if (!p_callback(p_context,
                        t_var))
        {
            return false;
        }
    }
    
    return true;
}

bool OXTHandlerlist::listglobals(OXTHandlerlistListVariablesCallback p_callback, void *p_context)
{
    
    for (uinteger_t i = 0 ; i < nglobals ; i++)
    {
        if (!p_callback(p_context,
                        globals[i]))
        {
            return false;
        }
    }
    
    return true;
}


bool OXTHandlerlist::listhandlers(OXTHandlerlistListHandlersCallback p_callback, void *p_context, bool p_include_all)
{
	for(int t_htype = HT_MIN; t_htype < HT_MAX; t_htype++)
	{
        int t_htype_index = static_cast<int>(t_htype - HT_MIN);
        
		for(uindex_t i = 0; i < handlers[t_htype_index].count(); i++)
		{
			if (!p_callback(p_context,
							static_cast<Handler_type>(t_htype),
							handlers[t_htype_index].get()[i],
                            p_include_all))
			{
				return false;
			}
		}
	}
	
	return true;
}

bool OXTHandlerlist::listothernames(OXTHandlerlistListOtherNamesCallback p_callback, void *p_context)
{
	for(uint32_t i = 0; i < 6; i++)
		for(uint32_t j = 0; j < handlers[i] . othercount(); j++)
		{
			OXTHandler *t_handler;
			OXTNameRef t_other;
			t_other = handlers[i] . getother(j, t_handler);
			if (!p_callback(p_context, t_other, t_handler))
				return false;
		}

	return true;
}

////////////////////////////////////////////////////////////////////////////////
