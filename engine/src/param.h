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

//
// OXTParameter class declarations
//
#ifndef	PARAMETER_H
#define	PARAMETER_H

#include "express.h"
#include "variable.h"

#include <utility>

class OXTParameter
{
public:
	OXTParameter(void)
	{
		exp = nil;
		next = nil;
        container = nil;
		value . type = kOXTExecValueTypeNone;
        value . valueref_value = nil;
	}

	~OXTParameter(void)
	{
		delete exp;
		OXTExecTypeRelease(value);
	}

	void setnext(OXTParameter *n)
	{
		next = n;
	}

	OXTParameter *getnext(void)
	{
		return next;
	}

	// OXT-Beyond: the expression of the parameter as written (nil if it has
	// none), for OXTExpression::findnonstatic
	OXTExpression *getexpression(void)
	{
		return exp;
	}

	void setvalueref_argument(OXTValueRef name);
	void give_exec_argument(OXTExecValue name);
	void setn_argument(real8 n);
	void clear_argument(void);
	
	// MW-2014-01-22: [[ CompatV1 ]] Used by the V1 interface to get the arg value.
	OXTValueRef getvalueref_argument(void);

	// Evaluate the value *stored* in the parameter - i.e. Used by
    // the callee in a function/command invocation.
    OXTContainer *eval_argument_container(void);
    
    bool eval_argument(OXTExecContext& ctxt, OXTValueRef &r_value);
    bool eval_argument_ctxt(OXTExecContext& ctxt, OXTExecValue &r_value);

	// Set the value of the parameter to be used by the callee.
    void set_argument(OXTExecContext &ctxt, OXTValueRef p_value);
    void set_argument_container(OXTContainer* container);

	// OXT-Beyond: exchanges the argument that is stored here with another
	// one, so that it can be put aside and put back
	void swap_argument(OXTContainer*& x_container, OXTExecValue& x_value)
	{
		std::swap(container, x_container);
		std::swap(value, x_value);
	}

	// Evaluate the value of the given parameter in the context of
	// <ep>.
    bool eval(OXTExecContext& ctxt, OXTValueRef &r_value);
    bool eval_ctxt(OXTExecContext& ctxt, OXTExecValue &r_value);
    bool evalcontainer(OXTExecContext& ctxt, OXTContainer& r_container);
	Parse_stat parse(OXTScriptPoint &);
    
    /* Count the number of containers which is needed to evaluate the parameter
     * list. This is the number of expressions which have a root var-ref. */
    unsigned count_containers(void);

private:
	// Parameter as syntax (i.e. location of the expression
	// being passed to a function/command).
	uint2 line, pos;
	OXTExpression *exp;
	
	// Linkage for the parameter list.
	OXTParameter *next;

	// Parameter as value (i.e. value of the argument when
	// passed to a function/command).
    // Note: The container member is not owned by the parameter instance.
    OXTContainer *container;
	OXTExecValue value;
};

// Gives a list of parameters back, from this one to its last. It is what their owner calls:
//     OXTAutoCustomPointer<OXTParameter, OXTEngineFreeScriptParameters> t_params;
void OXTEngineFreeScriptParameters(OXTParameter *p_params);

#endif
