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

#include "prefix.h"

#include "globdefs.h"
#include "parsedef.h"

#include "operatorchain.h"

////////////////////////////////////////////////////////////////////////////////

// The side of an operator whose value is there already
class OXTKnownValue: public OXTExpression
{
public:
	OXTKnownValue(void)
	{
		m_value . type = kOXTExecValueTypeNone;
		m_value . valueref_value = nil;
	}

	~OXTKnownValue(void)
	{
		OXTExecTypeRelease(m_value);
	}

	// Where to put the value that comes next
	OXTExecValue& next(void)
	{
		OXTExecTypeRelease(m_value);
		return m_value;
	}

	virtual void eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
	{
		// (If it could not be worked out, the error is there too, and the operator
		// adds its own to it.)
		if (!ctxt . HasError() && !OXTExecTypeCopy(m_value, r_value))
			ctxt . Throw();
	}

private:
	OXTExecValue m_value;
};

////////////////////////////////////////////////////////////////////////////////

void OXTOperatorChain::Shorten(OXTExpression *&x_expression)
{
	// The parts that have not been looked at yet: where the pointer to each is
	OXTAutoArray<OXTExpression **> t_parts;
	if (!t_parts . Push(&x_expression))
		return;

	OXTExpression **t_part;
	while (t_parts . Pop(t_part))
	{
		uindex_t t_count = 0;
		OXTExpression *t_operator = *t_part;
		OXTExpression **t_first;
		while ((t_first = t_operator -> getfirst()) != nil && *t_first != nil)
		{
			// (A right side that has no sides itself is no part to look at.)
			OXTExpression *t_right = t_operator -> right;
			if (t_first != &t_operator -> right && t_right != nil &&
				(t_right -> left != nil || t_right -> right != nil) &&
				!t_parts . Push(&t_operator -> right))
				return;

			t_count += 1;
			t_operator = *t_first;
		}

		if (t_count > kMostOnStack)
		{
			OXTOperatorChain *t_chain = new (nothrow) OXTOperatorChain;
			if (t_chain == nil)
				return;
			if (!t_chain -> Take(*t_part, t_count))
			{
				delete t_chain;
				return;
			}
			*t_part = t_chain;
		}
	}
}

bool OXTOperatorChain::Take(OXTExpression *p_last, uindex_t p_count)
{
	if (!m_steps . New(p_count))
		return false;

	line = p_last -> line;
	pos = p_last -> pos;
	rank = p_last -> rank;

	OXTExpression *t_operator = p_last;
	for (uindex_t i = p_count; i > 0; i--)
	{
		OXTExpression **t_first = t_operator -> getfirst();
		m_steps[i - 1] . expression = t_operator;
		m_steps[i - 1] . first = t_first;

		t_operator = *t_first;
		*t_first = nil;
	}
	m_start = t_operator;

	return true;
}

OXTOperatorChain::~OXTOperatorChain(void)
{
	delete m_start;
	for (uindex_t i = 0; i < m_steps . Size(); i++)
		delete m_steps[i] . expression;
}

void OXTOperatorChain::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{
	OXTExecValue t_value;
	m_start -> eval_ctxt(ctxt, t_value);

	for (uindex_t i = 0; i < m_steps . Size(); i++)
	{
		OXTKnownValue t_first;
		if (!ctxt . HasError())
			t_first . next() = t_value;

		// (A part of the expression can be a function that works out this one again.)
		OXTExpression *t_was_first = *m_steps[i] . first;
		*m_steps[i] . first = &t_first;
		m_steps[i] . expression -> eval_ctxt(ctxt, t_value);
		*m_steps[i] . first = t_was_first;
	}

	if (!ctxt . HasError())
		r_value = t_value;
}

OXTExpression *OXTOperatorChain::findnonstatic(void)
{
	OXTExpression *t_part = m_start -> findnonstatic();
	for (uindex_t i = 0; t_part == nil && i < m_steps . Size(); i++)
		t_part = m_steps[i] . expression -> findnonstatic();
	return t_part;
}

////////////////////////////////////////////////////////////////////////////////
