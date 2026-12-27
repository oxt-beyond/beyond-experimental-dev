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

#ifndef __MC_OPERATORCHAIN__
#define __MC_OPERATORCHAIN__

#include "express.h"

// An expression of many operators, each of which works out all that is before it first:
// 1 + 2 + 3 + 4 is (1 + 2) + 3 and then + 4, so the last one waits on the stack for all
// the others. (Those with one side only do that too: not not not true.) A script that makes
// such a text out of a list ("replace return with "+" in tNumbers", then "put
// value(tNumbers)") can make more of them than there is room for, so these take them one
// after the other.
//
// The value, the errors and the order in which the parts are worked out are the same.
class MCOperatorChain: public MCExpression
{
public:
	// Put one of these around every chain in x_expression that has more operators than
	// kMostOnStack. (With no memory for it, the chain stays as it is.)
	static void Shorten(MCExpression *&x_expression);

	virtual ~MCOperatorChain(void);

	virtual void eval_ctxt(MCExecContext& ctxt, MCExecValue& r_value);
	virtual MCExpression *findnonstatic(void);

	static const uindex_t kMostOnStack = 250;

private:
	// An operator, and where its pointer to the side is that it works out first
	// (MCExpression::getfirst), which is empty here
	struct Step
	{
		MCExpression *expression;
		MCExpression **first;
	};

	MCOperatorChain(void) = default;

	bool Take(MCExpression *p_last, uindex_t p_count);

	// What the first operator works out first, and the operators in the order in which
	// they are worked out
	MCExpression *m_start = nullptr;
	MCAutoArray<Step> m_steps;
};

#endif
