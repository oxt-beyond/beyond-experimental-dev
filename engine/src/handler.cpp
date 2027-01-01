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
   Seth Morrow (2026), Mark Wieder (2026), Emily-Elizabeth Howard (2026) and
   Stam Kapetanakis (2026); its Git history and CHANGELOG.md say what
   changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "scriptpt.h"

#include "scriptdebugger.h"
#include "hndlrlst.h"
#include "handler.h"
#include "param.h"
#include "statemnt.h"
#include "literal.h"
#include "oxterror.h"
#include "oxtstring.h"
#include "newobj.h"
#include "nomemory.h"
#include "scriptobject.h"
#include "util.h"
#include "scriptcontexts.h"
#include "scriptflow.h"
#include "actions.h"
#include "keywords.h"


////////////////////////////////////////////////////////////////////////////////

Boolean OXTHandler::gotpass;

////////////////////////////////////////////////////////////////////////////////

OXTHandler::OXTHandler(uint1 htype, bool p_is_private)
    : hlist(),
      npassedparams(),
      firstline(),
      lastline()
{
	statements = NULL;
	vars = NULL;
	params = NULL;
	pinfo = NULL;
	vinfo = NULL;
	cinfo = NULL;
	nglobals = nparams = nvnames = npnames = nconstants = executing = 0;
	globals = NULL;
	nglobals = 0;
	prop = False;
	array = False;
	type = htype;
	fileindex = 0;
	is_private = p_is_private ? True : False;
	name = nil;

	// MW-2013-11-08: [[ RefactorIt ]] The it varref is created on parsing.
	m_it = nil;
}

OXTHandler::~OXTHandler()
{
	OXTStatement *stmp;
	while (statements != NULL)
	{
		stmp = statements;
		statements = statements->getnext();
		delete stmp;
	}

	for(uint32_t i = 0; i < nvnames; i++)
	{
		OXTValueRelease(vinfo[i] . name);
		OXTValueRelease(vinfo[i] . init);
	}
	delete[] vinfo; /* Allocated with new[] */

	for(uint32_t i = 0; i < npnames; i++)
		OXTValueRelease(pinfo[i] . name);
	delete[] pinfo; /* Allocated with new[] */

	delete[] globals; /* Allocated with new[] */

	for(uint32_t i = 0; i < nconstants; i++)
	{
		OXTValueRelease(cinfo[i] . name);
		OXTValueRelease(cinfo[i] . value);
	}
	delete[] cinfo; /* Allocated with new[] */
	
	// MW-2013-11-08: [[ RefactorIt ]] Delete the it varref.
	delete m_it;

	OXTValueRelease(name);
}

Parse_stat OXTHandler::newparam(OXTScriptPoint& sp)
{
	OXTStringRef t_token;
	t_token = sp . gettoken_stringref();

	OXTAutoStringRef t_token_name;
	bool t_is_reference;
	if (OXTStringGetNativeCharAtIndex(t_token, 0) != '@')
	{
		t_is_reference = false;
		t_token_name = t_token;
	}
	else
	{
		t_is_reference = true;
		if (!OXTOrTellScript(OXTStringCopySubstring(t_token, OXTRangeMakeMinMax(1, OXTStringGetLength(t_token)), &t_token_name)))
			return PS_ERROR;
	}

	OXTNewAutoNameRef t_name;
	if (!OXTOrTellScript(OXTNameCreate(*t_token_name, &t_name)))
		return PS_ERROR;

	// OK-2010-01-11: [[Bug 7744]] - Check existing parsed parameters for duplicates.
	for (uindex_t i = 0; i < npnames; i++)
	{
		if (OXTNameIsEqualToCaseless(pinfo[i] . name, *t_name))
		{
			sp.adderror(PE_HANDLER_DUPPARAM);
			return PS_ERROR;
		}
	}
		
	if (!OXTOrTellScript(OXTU_tryrealloc((char **)&pinfo, npnames, npnames + 1, sizeof(OXTHandlerParamInfo))))
		return PS_ERROR;
	pinfo[npnames] . is_reference = t_is_reference;
	pinfo[npnames] . name = t_name . Take();
	npnames++;

	return PS_NORMAL;
}

Parse_stat OXTHandler::parse(OXTScriptPoint &sp, Boolean isprop)
{
	Parse_stat stat;
	Symbol_type t_type;
	
	firstline = sp.getline();
	hlist = sp.gethlist();
	prop = isprop;

	if (sp.next(t_type) != PS_NORMAL)
	{
		sp.adderror(PE_HANDLER_NONAME);
		return PS_ERROR;
	}

    name = OXTValueRetain(sp . gettoken_nameref());
	
	const LT *te;
	// MW-2010-01-08: [[Bug 7792]] Check whether the handler name is a reserved function identifier
    // special case log command is a permitted handler name
    // OXT-Beyond: and doMenu in a stack whose hyperTalkCompatible is true,
    //   where doMenu is sent as a message before it runs (OXTLegacyExecDoMenu)
	if (t_type != ST_ID ||
			(sp.lookup(SP_COMMAND, te) != PS_NO_MATCH && te -> which != S_LOG &&
			 !(te -> which == S_DOMENU && OXTScriptObjectIsHyperTalkCompatible(sp.getobj()))) ||
			(sp.lookup(SP_FACTOR, te) != PS_NO_MATCH &&
			te -> type == TT_FUNCTION))
	{
		sp.adderror(PE_HANDLER_BADNAME);
		return PS_ERROR;
	}
	if (prop)
	{
		if (sp.next(t_type) == PS_NORMAL)
		{
			if (t_type == ST_LB)
			{
				if (sp.next(t_type) != PS_NORMAL || t_type != ST_ID)
				{
					sp.adderror(PE_HANDLER_BADPARAM);
					return PS_ERROR;
				}

				if (newparam(sp) != PS_NORMAL)
					return PS_ERROR;

				if (sp.next(t_type) != PS_NORMAL || t_type != ST_RB)
				{
					sp.adderror(PE_HANDLER_BADPARAM);
					return PS_ERROR;
				}
				array = True;
			}
			else
				sp.backup();
		}
	}
    
    bool t_needs_it;
    t_needs_it = true;
    
	while (sp.next(t_type) == PS_NORMAL)
	{
		if (t_type == ST_SEP)
			continue;
		const LT *t_te;
		
        OXTExpression *newfact = NULL;
		if (t_type != ST_ID
		        || sp.lookup(SP_FACTOR, t_te) != PS_NO_MATCH
		        || sp.lookupconstant(&newfact) == PS_NORMAL)
		{
			delete newfact;
			sp.adderror(PE_HANDLER_BADPARAM);
			return PS_ERROR;
		}

		if (newparam(sp) != PS_NORMAL)
            return PS_ERROR;
        
        // AL-2014-11-04: [[ Bug 13902 ]] Check if the param we just created was called 'it'.
        if (OXTNameIsEqualToCaseless(pinfo[npnames - 1] . name, OXTN_it))
        {
            t_needs_it = false;
            // OXT-Beyond: then this is what get and the like put their value
            //   into. (It was made anew at each call that gave a value for the
            //   parameter, and never deleted. A call that gave none ended the
            //   engine at the first get)
            m_it = new (nothrow) OXTVarref(this, npnames - 1, True);
        }
    }
		
    // AL-2014-11-04: [[ Bug 13902 ]] Only define it as a var if it wasn't one of the parameter names.
    if (t_needs_it)
        OXTMust(newvar(OXTN_it, kOXTEmptyName, &m_it));
    
	if (sp.skip_eol() != PS_NORMAL)
	{
		sp.adderror(PE_HANDLER_BADPARAMEOL);
		return PS_ERROR;
	}
	sp.sethandler(this);
	OXTStatement *curstatement = NULL;
	OXTStatement *newstatement = NULL;
	while (True)
	{
		if ((stat = sp.next(t_type)) != PS_NORMAL)
		{
			if (stat == PS_EOL)
			{
				if (sp.skip_eol() != PS_NORMAL)
				{
					sp.adderror(PE_HANDLER_BADLINE);
					return PS_ERROR;
				}
				else
					continue;
			}
			else
			{
				sp.adderror(PE_HANDLER_NOCOMMAND);
				return PS_ERROR;
			}
		}
		if (t_type == ST_DATA)
			newstatement = OXTN_new_statement(S_ECHO);
		else if (sp.lookup(SP_COMMAND, te) != PS_NORMAL)
		{
			if (t_type != ST_ID)
			{
				sp.adderror(PE_HANDLER_NOCOMMAND);
				return PS_ERROR;
			}
			newstatement = new (nothrow) OXTComref(sp.gettoken_nameref());
		}
		else
		{
			switch (te->type)
			{
			case TT_STATEMENT:
				newstatement = OXTN_new_statement(te->which);
				break;
			case TT_END:
				if (sp.next(t_type) != PS_NORMAL)
				{
					sp.adderror(PE_HANDLER_NOEND);
					return PS_ERROR;
				}
				if (!OXTNameIsEqualToCaseless(name, sp.gettoken_nameref()))
				{
					sp.adderror(PE_HANDLER_BADEND);
					return PS_ERROR;
				}
				lastline = sp.getline();
				sp.skip_eol();
				return PS_NORMAL;
			default:
				sp.adderror(PE_HANDLER_NOTCOMMAND);
				return PS_ERROR;
			}
		}
		if (newstatement->parse(sp) != PS_NORMAL)
		{
			sp.adderror(PE_HANDLER_BADCOMMAND);
			delete newstatement;
			return PS_ERROR;
		}
		if (curstatement == NULL)
			statements = curstatement = newstatement;
		else
		{
			curstatement->setnext(newstatement);
			curstatement = newstatement;
		}
	}
	return PS_NORMAL;
}

Exec_stat OXTHandler::exec(OXTExecContext& ctxt, OXTParameter *plist)
{
	uindex_t i;
	OXTParameter *tptr = plist;
	if (prop && !array && plist != NULL)
		plist = plist->getnext();
	for (npassedparams = 0 ; tptr != NULL ; npassedparams++)
		tptr = tptr->getnext();
	uindex_t newnparams = OXTU_max(npassedparams, npnames);
    
    // AL-2014-08-20: [[ ArrayElementRefParams ]] All handler params are now containers
	OXTContainer **newparams;
	if (newnparams == 0)
		newparams = NULL;
	else
		newparams = static_cast<OXTContainer **>(OXTFrameAllocate(newnparams * sizeof(OXTContainer *)));
    
	Boolean err = False;
	for (i = 0 ; i < newnparams ; i++)
	{
		if (plist != NULL)
		{
			if (i < npnames && pinfo[i].is_reference)
			{
				if ((newparams[i] = plist->eval_argument_container()) == NULL)
				{
					err = True;
					break;
				}
			}
			else
			{
                OXTExecValue t_value;
				if (!plist->eval_argument_ctxt(ctxt, t_value))
				{
					err = True;
					break;
				}
                
                OXTVariable *t_new_var;
                OXTMust(OXTVariable::createwithname(i < npnames ? pinfo[i] . name : kOXTEmptyName, t_new_var));
                newparams[i] = new(nothrow) OXTContainer(t_new_var);
                OXTMust(newparams[i] != nullptr);
                
				newparams[i]->give_value(ctxt, t_value);
			}
            
			plist = plist->getnext();
		}
		else
		{
			if (i < npnames && pinfo[i].is_reference)
			{
				err = True;
				break;
			}
            OXTVariable *t_new_var;
            OXTMust(OXTVariable::createwithname(i < npnames ? pinfo[i] . name : kOXTEmptyName, t_new_var));
            newparams[i] = new(nothrow) OXTContainer(t_new_var);
            OXTMust(newparams[i] != nullptr);
		}
	}
	if (err)
	{
		while (i--)
        {
            // AL-2014-09-16: [[ Bug 13454 ]] Delete created variables before deleting containers to prevent memory leak
            if (i >= npnames || !pinfo[i].is_reference)
            {
				delete newparams[i] -> getvar();
                delete newparams[i];
            }
        }
		OXTFrameDeallocate(newparams, newnparams * sizeof(OXTContainer *));
		OXTeerror->add(EE_HANDLER_BADPARAM, firstline - 1, 1, name);
		return ES_ERROR;
	}
    
	OXTContainer **oldparams = params;
	OXTVariable **oldvars = vars;
	uindex_t oldnparams = nparams;
	uindex_t oldnvnames = nvnames;
	uindex_t oldnconstants = nconstants;
	params = newparams;
	nparams = newnparams;
	if (nvnames == 0)
		vars = NULL;
	else
	{
		vars = static_cast<OXTVariable **>(OXTFrameAllocate(nvnames * sizeof(OXTVariable *)));
		i = nvnames;
		while (i--)
		{
			// OXT-Beyond: the variable is made with its first value in one
			//   step (OXTVariable::createwithinit), which does what was done
			//   here, below, less the release of the empty value a variable
			//   is made with
			if (OXTfastpaths)
			{
				OXTMust(OXTVariable::createwithinit(vinfo[i] . name, vinfo[i] . init, vars[i]));
				continue;
			}
			
			OXTMust(OXTVariable::createwithname(vinfo[i] . name, vars[i]));
            
			// A UQL is indicated by 'init' being nil.
			if (vinfo[i] . init != nil)
				vars[i] -> setvalueref(vinfo[i] . init);
			else
			{
				// At the moment UQL detection relies on the fact that the 'name'
				// and 'value' of a variable share the same base ptr as well as 'is_uql'
				// being set.
				vars[i] -> setvalueref(vinfo[i] . name);
				vars[i] -> setuql();
			}
		}
	}
    
	executing++;
	// (What nothing of a script was running for)
	if (OXTMemoryHasFailed() && OXTScriptContexts::GetCount() == 0)
		OXTNoMemoryForget();
	ctxt . SetTheResultToEmpty();
	Exec_stat stat = ES_NORMAL;
	OXTStatement *tspr = statements;
    
	if (OXTScriptDebugger::IsFollowing() && tspr != NULL)
	{
		OXTB_trace(ctxt, firstline, 0);
        
		// OK-2008-09-05: [[Bug 7115]] - Debugger doesn't stop if traceAbort is set following a breakpoint on the first line of a handler.
		if (OXTExitToTop::IsAsked())
			tspr = NULL;
	}
	while (tspr != NULL)
	{
		if (OXTScriptDebugger::IsFollowing())
		{
			OXTB_trace(ctxt, tspr->getline(), tspr->getpos());
			if (OXTExitToTop::IsAsked())
				break;
		}
		ctxt.SetLineAndPos(tspr->getline(), tspr->getpos());
        
        tspr->exec_ctxt(ctxt);
		stat = OXTNoMemoryAfterStatement(ctxt, ctxt . GetExecStat());
        
        OXTActionsRunAfterStatement();
        
        // (An exit repeat or a next repeat outside of any repeat is an error too)
        if (stat == ES_ERROR || stat == ES_EXIT_REPEAT || stat == ES_NEXT_REPEAT)
            stat = OXTB_retrystatement(ctxt, tspr, EE_HANDLER_BADSTATEMENT);
        
		switch(stat)
		{
            case ES_NORMAL:
                if (OXTExitToTop::IsAsked())
                    tspr = NULL;
                else
                    tspr = tspr->getnext();
                break;
            case ES_EXIT_REPEAT:
            case ES_NEXT_REPEAT:
            case ES_ERROR:
                OXTeerror->add(EE_HANDLER_BADSTATEMENT, tspr->getline(), tspr->getpos(), name);
                if (OXTExitToTop::IsAsked())
                    stat = ES_NORMAL;
                else
                    stat = ES_ERROR;
                tspr = NULL;
                break;
            case ES_RETURN_HANDLER:
                tspr = NULL;
                break;
            case ES_EXIT_HANDLER:
            case ES_EXIT_SWITCH:
                tspr = NULL;
                stat = ES_NORMAL;
                break;
            default:
                tspr = NULL;
                break;
		}
	}
    
	// MW-2007-07-03: [[ Bug 4570 ]] - Exiting a handler except via return should
	//   clear the result.
	// MW-2007-09-17: [[ Bug 4570 ]] - REVERTING due to backwards-compatibility
	//   problems.
	if (stat == ES_RETURN_HANDLER)
		stat = ES_NORMAL;
    
	if (!OXTExitToTop::IsAsked() && OXTScriptDebugger::IsFollowing())
		OXTB_trace(ctxt, lastline, 0);
    
	executing--;
	if (params != NULL)
	{
		i = newnparams;
        // AL-2014-08-20: [[ ArrayElementRefParams ]] A container is always created for each parameter,
        //  so delete them all when the handler has finished executing
		while (i--)
        {
            // AL-2014-09-16: [[ Bug 13454 ]] Delete created variables before deleting containers to prevent memory leak
            if (i >= npnames || !pinfo[i].is_reference)
            {
				delete params[i] -> getvar();
                delete params[i];
            }
        }
		OXTFrameDeallocate(params, newnparams * sizeof(OXTContainer *));
	}
	if (vars != NULL)
	{
		// The array may have grown while the handler ran (see newvar).
		uindex_t t_var_count = nvnames;
		while (nvnames--)
		{
			if (nvnames >= oldnvnames)
			{
				OXTValueRelease(vinfo[nvnames] . name);
				OXTValueRelease(vinfo[nvnames] . init);
			}
			delete vars[nvnames];
		}
		OXTFrameDeallocate(vars, t_var_count * sizeof(OXTVariable *));
	}
	params = oldparams;
	nparams = oldnparams;
	vars = oldvars;
	nvnames = oldnvnames;
	nconstants = oldnconstants;
	if (stat == ES_PASS)
		gotpass = True;  // so OXTObject::timer can distinguish pass from not handled
	return stat;
}


OXTContainer *OXTHandler::getcontainer(uindex_t index, Boolean isparam)
{
    return isparam ? params[index] : nil;
}

integer_t OXTHandler::getnparams(void)
{
	return npassedparams;
}

// MW-2007-07-03: [[ Bug 3174 ]] - Non-declared parameters accessed via 'param' should
//   be considered to be both empty and 0 as they are akin to undeclared variables.
OXTValueRef OXTHandler::getparam(uindex_t p_index)
{
    if (p_index == 0)
        return name;
    else if (p_index > nparams)
        return kOXTEmptyString;
    else
        return params[p_index - 1]->get_valueref();
}

// MW-2013-11-08: [[ RefactorIt ]] Changed to return the 'm_it' varref we always have now.
OXTVarref *OXTHandler::getit(void)
{
	return m_it;
}

Parse_stat OXTHandler::findvar(OXTNameRef p_name, OXTVarref **dptr)
{
	uindex_t i;
	for (i = 0 ; i < nvnames ; i++)
		if (OXTNameIsEqualToCaseless(p_name, vinfo[i] . name))
		{
			*dptr = new (nothrow) OXTVarref(this, i, False);
			return PS_NORMAL;
		}

	for (i = 0 ; i < npnames ; i++)
		if (OXTNameIsEqualToCaseless(p_name, pinfo[i] . name))
	{
			*dptr = new (nothrow) OXTVarref(this, i, True);
			return PS_NORMAL;
		}

	for (i = 0 ; i < nglobals ; i++)
	{
		if (globals[i]->hasname(p_name))
		{
			*dptr = globals[i] -> newvarref();
			return PS_NORMAL;
		}
	}

	if (OXTStringGetNativeCharAtIndex(OXTNameGetString(p_name), 0) == '$')
	{
		OXTVariable *t_global;
		OXTMust(OXTVariable::ensureglobal(p_name, t_global));
		*dptr = t_global -> newvarref();
		return PS_NORMAL;
	}

	// MW-2011-08-23: [[ UQL ]] Now search in the handler list but ignore any
    //   UQL vars that are there.
	return hlist->findvar(p_name, true, dptr);
}

Parse_stat OXTHandler::newvar(OXTNameRef p_name, OXTValueRef p_init, OXTVarref **r_ref)
{
	// (A script can have more of them than there is memory for a list of)
	OXTVariable *t_new_var = NULL;
	OXTVariable **t_new_vars = NULL;
	OXTVarref *t_new_ref = new (nothrow) OXTVarref(this, nvnames, False);
	// OXT-Beyond: there is room for as many as the next power of two is, so that the others
	//   are not copied for each new one
	if (t_new_ref == NULL ||
			((nvnames & (nvnames - 1)) == 0 &&
			 !OXTU_tryrealloc((char **)&vinfo, nvnames, OXTU_max(nvnames * 2, 1u), sizeof(OXTHandlerVarInfo))) ||
			// The array of the frame that is running comes from the frame
			// allocator (see exec), so grow it the same way.
			(executing &&
			 (!OXTVariable::createwithname(p_name, t_new_var) ||
			  (t_new_vars = static_cast<OXTVariable **>(OXTFrameAllocate((nvnames + 1) * sizeof(OXTVariable *)))) == NULL)))
	{
		delete t_new_ref;
		delete t_new_var;
		OXTNoMemoryTellScript();
		return PS_ERROR;
	}

    vinfo[nvnames] . name = OXTValueRetain(p_name);
	if (p_init != nil)
		vinfo[nvnames] . init = OXTValueRetain(p_init);
	else
		vinfo[nvnames] . init = nil;

	if (executing)
	{
		if (vars != NULL)
		{
			memcpy(t_new_vars, vars, nvnames * sizeof(OXTVariable *));
			OXTFrameDeallocate(vars, nvnames * sizeof(OXTVariable *));
		}
		vars = t_new_vars;
		vars[nvnames] = t_new_var;

		if (p_init != nil)
			vars[nvnames] -> setvalueref(p_init);
		else
		{
			vars[nvnames] -> setvalueref(p_name);
			vars[nvnames] -> setuql();
		}
	}

	nvnames++;
	*r_ref = t_new_ref;

	return PS_NORMAL;
}

Parse_stat OXTHandler::findconstant(OXTNameRef p_name, OXTExpression **dptr)
{
	uindex_t i;
	for (i = 0 ; i < nconstants ; i++)
		if (OXTNameIsEqualToCaseless(p_name, cinfo[i].name))
		{
			*dptr = new (nothrow) OXTLiteral(cinfo[i].value);
			return PS_NORMAL;
		}
	return hlist->findconstant(p_name, dptr);
}

Parse_stat OXTHandler::newconstant(OXTNameRef p_name, OXTValueRef p_value)
{
	if (!OXTOrTellScript(OXTU_tryrealloc((char **)&cinfo, nconstants, nconstants + 1, sizeof(OXTHandlerConstantInfo))))
		return PS_ERROR;
    cinfo[nconstants].name = OXTValueRetain(p_name);
	cinfo[nconstants++].value = OXTValueRetain(p_value);
	return PS_NORMAL;
}

bool OXTHandler::getconstantnames_as_properlist(OXTProperListRef& r_list)
{
    OXTAutoProperListRef t_list;
    if (!OXTProperListCreateMutable(&t_list))
        return false;
    
    for (uinteger_t i = 0; i < nconstants; i++)
        if (!OXTProperListPushElementOntoBack(*t_list, cinfo[i].name))
            return false;
    
    if (!t_list.MakeImmutable())
    {
        return false;
    }
    
    r_list = t_list.Take();
    
    return true;
}


void OXTHandler::newglobal(OXTNameRef p_name)
{
	uindex_t i;
	for (i = 0 ; i < nglobals ; i++)
		if (globals[i]->hasname(p_name))
			return;

	OXTVariable *gptr;
	OXTMust(OXTVariable::ensureglobal(p_name, gptr));

	if (!OXTOrTellScript(OXTU_tryrealloc((char **)&globals, nglobals, nglobals + 1, sizeof(OXTVariable *))))
		return;
	globals[nglobals++] = gptr;
}

void OXTHandler::getdeclarations(uindex_t r_counts[3])
{
	r_counts[0] = nvnames;
	r_counts[1] = nconstants;
	r_counts[2] = nglobals;
}

void OXTHandler::undeclare(const uindex_t p_counts[3])
{
	while (nvnames > p_counts[0])
	{
		nvnames--;
		OXTValueRelease(vinfo[nvnames] . name);
		OXTValueRelease(vinfo[nvnames] . init);

		// While the handler runs, newvar makes each its variable too
		if (executing)
			delete vars[nvnames];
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

bool OXTHandler::getparamnames(OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable(',', &t_list))
		return false;

	for (uinteger_t i = 0; i < npnames; i++)
		if (!OXTListAppend(*t_list, pinfo[i].name))
			return false;

	return OXTListCopy(*t_list, r_list);
}

bool OXTHandler::getparamnames_as_properlist(OXTProperListRef& r_list)
{
	OXTAutoProperListRef t_list;
	if (!OXTProperListCreateMutable(&t_list))
		return false;
	
	for (uinteger_t i = 0; i < npnames; i++)
		if (!OXTProperListPushElementOntoBack(*t_list, pinfo[i].name))
			return false;
	
	if (!t_list.MakeImmutable())
	{
		return false;
	}
	
	r_list = t_list.Take();
	
	return true;
}

bool OXTHandler::getvariablenames(OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable(',', &t_list))
		return false;

	for (uinteger_t i = 0; i < nvnames; i++)
		if (!OXTListAppend(*t_list, vinfo[i].name))
			return false;

	return OXTListCopy(*t_list, r_list);
}

bool OXTHandler::getvariablenames_as_properlist(OXTProperListRef& r_list)
{
    OXTAutoProperListRef t_list;
    if (!OXTProperListCreateMutable(&t_list))
        return false;
    
    for (uinteger_t i = 0; i < nvnames; i++)
        if (!OXTProperListPushElementOntoBack(*t_list, vinfo[i].name))
            return false;
    
    if (!t_list.MakeImmutable())
    {
        return false;
    }
    
    r_list = t_list.Take();
    
    return true;
}

bool OXTHandler::getglobalnames(OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable(',', &t_list))
		return false;

	// OK-2008-06-25: <Bug where the variableNames property would return duplicate global names>
	for (uindex_t i = 0 ; i < nglobals ; i++)
		if (!OXTListAppend(*t_list, globals[i]->getname()))
			return false;

	for (uindex_t i = 0; i < hlist -> getnglobals(); i++)
	{
		OXTNameRef t_global_name = hlist->getglobal(i)->getname();
		bool t_already_appended;
		t_already_appended = false;
		for (uindex_t j = 0; (!t_already_appended) && j < nglobals; j++)
			t_already_appended = globals[j] -> hasname(t_global_name);

		if (!t_already_appended)
			if (!OXTListAppend(*t_list, t_global_name))
				return false;
	}

	return OXTListCopy(*t_list, r_list);
}

bool OXTHandler::getglobalnames_as_properlist(OXTProperListRef& r_list)
{
    OXTAutoProperListRef t_list;
    if (!OXTProperListCreateMutable(&t_list))
        return false;
    
    for (uinteger_t i = 0; i < nglobals; i++)
        if (!OXTProperListPushElementOntoBack(*t_list, globals[i]->getname()))
            return false;
    
    if (!t_list.MakeImmutable())
    {
        return false;
    }
    
    r_list = t_list.Take();
    
    return true;
}


bool OXTHandler::getvarnames(bool p_all, OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	OXTAutoListRef t_param_list, t_variable_list, t_script_variable_list;
	if (!(getparamnames(&t_param_list) &&
		OXTListAppend(*t_list, *t_param_list)))
		return false;

	if (!(getvariablenames(&t_variable_list) &&
		OXTListAppend(*t_list, *t_variable_list)))
		return false;

	if (!(hlist->getlocalnames(&t_script_variable_list) &&
		OXTListAppend(*t_list, *t_script_variable_list)))
		return false;

	if (p_all)
	{
		OXTAutoListRef t_global_list;
		if (!(getglobalnames(&t_global_list) &&
			OXTListAppend(*t_list, *t_global_list)))
			return false;
	}

	return OXTListCopy(*t_list, r_list);
}

////////////////////////////////////////////////////////////////////////////////
