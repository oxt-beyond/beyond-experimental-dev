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

//
// Operator class declarations
//
#ifndef	OPERATORS_H
#define	OPERATORS_H

#include "exec-logic.h"
#include "exec-math.h"
#include "exec-strings.h"
#include "exec-traits.h"
#include "executionerrors.h"

#include "express.h"

// (osspec.h) for the comparisons below
extern bool MCS_isnan(double p_value);

// OXT-Beyond: whether arithmetic and comparisons of local variables,
// parameters and numbers are compiled, the first time each runs, into a
// short program that a run takes in place of the expression's tree while
// every value it meets is a number (the compiled tier, below). Off unless the
// environment variable OXT_COMPILE is set, and not to 0, when the engine
// starts, and never on without the fast paths (variable.h, MCfastpaths).
extern bool MCcompiledexpressions;

// Turn the compiled tier on or off, as the engine starts
void MCCompiledExpressionsInitialize(void);

class MCChunk;
class MCHandler;

//////////

// OXT-Beyond: THE COMPILED TIER (MCcompiledexpressions, above, which the
//   environment variable OXT_COMPILE turns on). An arithmetic operator
//   (+, -, *, /, div, mod, wrap), a comparison (=, <>, <, >, <=, >=), or an
//   "and", "or" or "not", whose operands are more of them, a handler's
//   local variables and parameters, literals and parentheses, is compiled
//   the first time it runs into a short program, and its runs take the
//   program in place of its tree from then on.
//
//   A run reads each variable and literal, and goes on only while it holds
//   a number that the tree would read as that same number (what
//   MCExecTypeFetchKnownNumber knows: a number, or text whose number is
//   known) or, where the tree wants true or false, true or false itself.
//   It works each operator out with the function the tree calls for it:
//   the MCMathEval function's own arithmetic and check
//   (MCMathComputeFunctionFor) and the comparison's EvalNumbersMethod.
//   Anything else gives the run up: a value that is not such a number, a
//   result the tree would turn into an error or HyperCard's answer, a
//   comparison the tree would not make as numbers (a NAN, or one value on
//   both sides). Reading a variable or a literal changes nothing, and a run
//   changes nothing before it gives up, so the tree then works the
//   expression out as it always has, with every error message it gives.
//   Nothing runs a script while a program runs: there is no call in one.

// What an instruction does (MCCompiledExpression::run, operator.cpp)
enum MCCompiledOperation : uint8_t
{
    // A local variable's number (handler, index)
    kMCCompiledLocal,
    // A parameter's number (handler, index)
    kMCCompiledParameter,
    // A local variable's true or false (handler, index)
    kMCCompiledLocalTruth,
    // A parameter's true or false (handler, index)
    kMCCompiledParameterTruth,
    // A literal's number, the number it is (literal, number)
    kMCCompiledLiteralNumber,
    // A literal's number, its text's known number (literal, text)
    kMCCompiledLiteralText,
    // A number: the 0 a missing left-hand side is (number)
    kMCCompiledNumber,
    // True or false (number, 1 or 0)
    kMCCompiledTruth,
    // The two numbers before it, worked out by compute
    kMCCompiledCompute,
    // The two numbers before it, compared by compare
    kMCCompiledCompare,
    // The opposite of the truth before it
    kMCCompiledNot,
    // "and": if the truth before it is false, that is the answer, and the
    // run goes on at index; if not, the right-hand side's is
    kMCCompiledAnd,
    // "or": the same, for true
    kMCCompiledOr,
};

struct MCCompiledInstruction
{
    MCCompiledOperation operation;
    // A variable's index in its handler, or where a branch goes
    uindex_t index;
    union
    {
        MCHandler *handler;
        MCValueRef literal;
        MCMathComputeFunction compute;
        bool (*compare)(real64_t, real64_t);
    };
    union
    {
        real64_t number;
        MCStringRef text;
    };
};

// An operator's program (operator.cpp)
struct MCCompiledExpression;

// What MCExpression::compile adds an operator's instructions to, in the
// order a run takes them, each operand's before its operator's
class MCExpressionCompiler
{
public:
    enum
    {
        // A longer expression is left to its tree
        kMaxInstructions = 48,
        // How many values a run can hold at once
        kMaxDepth = 16,
    };
    
    MCExpressionCompiler(void);
    
    // A local variable, or a parameter, of p_handler: its number, or its
    // true or false if p_truth is true
    bool variable(MCHandler *p_handler, uindex_t p_index, bool p_parameter, bool p_truth);
    // A literal's number, or its true or false if p_truth is true
    bool literal(MCValueRef p_value, bool p_truth);
    // A number known now
    bool number(real64_t p_number);
    // The two numbers before it, as p_eval (an MCMathEval function) makes
    // one of them
    bool compute(void (*p_eval)(MCExecContext&, real64_t, real64_t, real64_t&));
    // The two numbers before it, compared by p_compare
    bool compare(bool (*p_compare)(real64_t, real64_t));
    // The opposite of the truth before it
    bool negate(void);
    // "and" (p_or false) or "or" (p_or true), after its left-hand side's
    // instructions; then its right-hand side's, then land(r_branch)
    bool branch(bool p_or, uindex_t& r_branch);
    void land(uindex_t p_branch);
    
    // The program, or nil if there is none
    MCCompiledExpression *finish(bool p_truth);
    
private:
    // Add an instruction that needs p_needs values before it and leaves
    // p_change more (or fewer) than that
    bool add(MCCompiledOperation p_operation, uindex_t p_needs, int p_change, MCCompiledInstruction*& r_instruction);
    
    MCCompiledInstruction m_code[kMaxInstructions];
    uindex_t m_count;
    uindex_t m_depth;
};

// Give in r_value what p_root's program works out, as a number or as true
// or false (p_truth), and return true; or return false, leaving r_value as
// it was, for p_root's tree to work it out. x_program is p_root's own, nil
// until its first run, which compiles it.
bool MCCompiledExpressionEval(MCExecContext& ctxt, MCExpression *p_root, bool p_truth, MCCompiledExpression*& x_program, MCExecValue& r_value);
// Free an operator's program, as the operator goes
void MCCompiledExpressionRelease(MCCompiledExpression *p_program);

// The program of an operator the tier does not compile, or no longer runs
extern MCCompiledExpression MCcompiledexpressionnever;

// Whether the tier is on and may run an operator whose program is
// p_program: asked before MCCompiledExpressionEval, so that an operator it
// does not compile costs no call
inline bool MCCompiledExpressionMayRun(const MCCompiledExpression *p_program)
{
    return MCcompiledexpressions && p_program != &MCcompiledexpressionnever;
}

//////////

// OXT-Beyond: an operator reads nothing but its operands, so a constant's
// value may use it if they are what such a value is made of
// (MCExpression::findnonstatic). "there is" (MCThere) asks about objects
// and files, so it is not one of these; "is a color" and "is a date" read
// the color table and the date settings of the computer (MCIs)
class MCUnaryOperator: public MCExpression
{
public:
	virtual MCExpression *findnonstatic(void) { return findnonstaticoperands(); }
};

class MCBinaryOperator: public MCExpression
{
public:
	virtual MCExpression *findnonstatic(void) { return findnonstaticoperands(); }
};

class MCMultiBinaryOperator: public MCExpression
{
public:
	virtual bool canbeunary(void) const {return false;}
	virtual MCExpression *findnonstatic(void) { return findnonstaticoperands(); }
	
	// OXT-Beyond: the compiled tier (above)
	virtual ~MCMultiBinaryOperator(void)
	{
		MCCompiledExpressionRelease(m_compiled);
	}
	
protected:
	// OXT-Beyond: the operator's program in the compiled tier (above)
	MCCompiledExpression *m_compiled = nullptr;
};

//////////

template <typename ParamType,
          void (*EvalMethod)(MCExecContext&, typename MCExecValueTraits<ParamType>::in_type, typename MCExecValueTraits<ParamType>::out_type),
          Exec_errors EvalError,
          Factor_rank Rank>
class MCUnaryOperatorCtxt: public MCUnaryOperator
{
public:
    MCUnaryOperatorCtxt()
    {
        rank = Rank;
    }

    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value)
    {
        ParamType t_right;
        ParamType t_result;

        if (!MCExecValueTraits<ParamType>::eval(ctxt, right, EvalError, t_right))
            return;

        EvalMethod(ctxt, t_right, t_result);

        MCExecValueTraits<ParamType>::release(t_right);

        if (!ctxt . HasError())
            MCExecValueTraits<ParamType>::set(r_value, t_result);
    }
};

template<typename ParamType,
         typename ReturnType,
         void (*EvalMethod)(MCExecContext&, typename MCExecValueTraits<ParamType>::in_type, typename MCExecValueTraits<ParamType>::in_type, typename MCExecValueTraits<ReturnType>::out_type),
         Exec_errors EvalLeftError,
         Exec_errors EvalRightError,
         Factor_rank Rank>
class MCBinaryOperatorCtxt: public MCBinaryOperator
{
public:
    MCBinaryOperatorCtxt()
    {
        rank = Rank;
    }

    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value)
    {
        ParamType t_right;
        ParamType t_left;
        ReturnType t_result;

        if (!MCExecValueTraits<ParamType>::eval(ctxt, left, EvalLeftError, t_left))
                return;

        if (!MCExecValueTraits<ParamType>::eval(ctxt, right, EvalRightError, t_right))
        {
            MCExecValueTraits<ParamType>::release(t_left);
            return;
        }

        EvalMethod(ctxt, t_left, t_right, t_result);

        MCExecValueTraits<ParamType>::release(t_left);
        MCExecValueTraits<ParamType>::release(t_right);

        if (!ctxt . HasError())
            MCExecValueTraits<ReturnType>::set(r_value, t_result);
    }
};

// A comparison of two values. This is MCBinaryOperatorCtxt<MCValueRef, bool>
// with one addition: if both sides turn out to be numbers already (or text
// whose numeric value is known), they are compared as such straight away by
// EvalNumbersMethod, rather than each being turned into a value first only
// for EvalMethod to turn it back into a number.
template<void (*EvalMethod)(MCExecContext&, MCValueRef, MCValueRef, bool&),
         bool (*EvalNumbersMethod)(real64_t, real64_t),
         Exec_errors EvalLeftError,
         Exec_errors EvalRightError,
         Factor_rank Rank>
class MCComparisonOperatorCtxt: public MCBinaryOperator
{
public:
    MCComparisonOperatorCtxt()
    {
        rank = Rank;
    }

    // OXT-Beyond: the compiled tier (above)
    virtual ~MCComparisonOperatorCtxt(void)
    {
        MCCompiledExpressionRelease(m_compiled);
    }

    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value)
    {
        // OXT-Beyond: the compiled tier (above)
        if (MCCompiledExpressionMayRun(m_compiled) &&
            MCCompiledExpressionEval(ctxt, this, true, m_compiled, r_value))
            return;
        
        MCExecValue t_left;
        left -> eval_ctxt(ctxt, t_left);
        if (ctxt . HasError())
        {
            ctxt . LegacyThrow(EvalLeftError);
            return;
        }

        // A value which is not a number is made into a valueref now, as it
        // always has been before the right-hand side is evaluated; a number
        // is left as it is until it is known whether it needs to be.
        real64_t t_left_number;
        bool t_left_is_number;
        t_left_is_number = MCExecTypeFetchKnownNumber(t_left, t_left_number);
        if (!t_left_is_number &&
            !converttovalueref(ctxt, t_left, EvalLeftError))
            return;

        MCExecValue t_right;
        right -> eval_ctxt(ctxt, t_right);
        if (ctxt . HasError())
        {
            MCExecTypeRelease(t_left);
            ctxt . LegacyThrow(EvalRightError);
            return;
        }

        // Two references to one and the same value are left to EvalMethod,
        // which treats that case specially. So is a NAN on either side:
        // OXT-Beyond compares a NAN as text in a stack whose
        // hyperTalkCompatible is true (MCLogicIsEqualTo), and EvalMethod
        // is where that is decided.
        real64_t t_right_number;
        if (t_left_is_number &&
            MCExecTypeFetchKnownNumber(t_right, t_right_number) &&
            !(MCExecTypeIsValueRef(t_left . type) &&
              MCExecTypeIsValueRef(t_right . type) &&
              t_left . valueref_value == t_right . valueref_value) &&
            !MCS_isnan(t_left_number) && !MCS_isnan(t_right_number))
        {
            bool t_result;
            t_result = EvalNumbersMethod(t_left_number, t_right_number);

            MCExecTypeRelease(t_left);
            MCExecTypeRelease(t_right);

            MCExecValueTraits<bool>::set(r_value, t_result);
            return;
        }

        if (!converttovalueref(ctxt, t_left, EvalLeftError))
        {
            MCExecTypeRelease(t_right);
            return;
        }

        if (!converttovalueref(ctxt, t_right, EvalRightError))
        {
            MCValueRelease(t_left . valueref_value);
            return;
        }

        bool t_result;
        EvalMethod(ctxt, t_left . valueref_value, t_right . valueref_value, t_result);

        MCValueRelease(t_left . valueref_value);
        MCValueRelease(t_right . valueref_value);

        if (!ctxt . HasError())
            MCExecValueTraits<bool>::set(r_value, t_result);
    }

    // OXT-Beyond: the compiled tier (above). True or false: both sides'
    // numbers, compared as the numbers are above, by EvalNumbersMethod.
    virtual bool compile(MCExpressionCompiler& p_compiler, bool p_truth)
    {
        return p_truth && left != nil && right != nil &&
                left -> compile(p_compiler, false) &&
                right -> compile(p_compiler, false) &&
                p_compiler . compare(EvalNumbersMethod);
    }

private:
    // OXT-Beyond: the operator's program in the compiled tier (above)
    MCCompiledExpression *m_compiled = nullptr;
    
    // Turn x_value into a valueref if it is not one already, as evaluating
    // the operand as an MCValueRef does. On failure the value has been
    // released and p_error thrown.
    static bool converttovalueref(MCExecContext& ctxt, MCExecValue& x_value, Exec_errors p_error)
    {
        if (MCExecTypeIsValueRef(x_value . type))
            return true;

        MCValueRef t_valueref;
        MCExecTypeConvertAndReleaseAlways(ctxt, x_value . type, &x_value, kMCExecValueTypeValueRef, &t_valueref);
        if (ctxt . HasError())
        {
            ctxt . LegacyThrow(p_error);
            return false;
        }

        // The value is recorded as a plain valueref whatever it holds, so
        // that it is recognised as already converted.
        x_value . type = kMCExecValueTypeValueRef;
        x_value . valueref_value = t_valueref;
        return true;
    }
};

template<void (*Eval)(MCExecContext&, real64_t, real64_t, real64_t&),
         void (*EvalArrayByNumber)(MCExecContext&, MCArrayRef, real64_t, MCArrayRef&),
         void (*EvalArrayByArray)(MCExecContext&, MCArrayRef, MCArrayRef, MCArrayRef&),
         Exec_errors EvalLeftError,
         Exec_errors EvalRightError,
         Exec_errors MismatchError,
         bool CanBeUnary,
         Factor_rank Rank>
class MCMultiBinaryOperatorCtxt: public MCMultiBinaryOperator
{
public:
    MCMultiBinaryOperatorCtxt()
    {
        rank = Rank;
    }

    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value)
    {
        // OXT-Beyond: the compiled tier (above)
        if (MCCompiledExpressionMayRun(m_compiled) &&
            MCCompiledExpressionEval(ctxt, this, false, m_compiled, r_value))
            return;
        
        MCExecValue t_left, t_right;
        t_left . type = kMCExecValueTypeNone;
        t_right . type = kMCExecValueTypeNone;

        left -> eval_ctxt(ctxt, t_left);
        if (ctxt . HasError()
                || ! ctxt . ConvertToNumberOrArray(t_left))
        {
            ctxt . LegacyThrow(EvalLeftError);
            return;
        }

        right -> eval_ctxt(ctxt, t_right);
        if (ctxt . HasError()
                || !ctxt . ConvertToNumberOrArray(t_right))
        {
            ctxt . LegacyThrow(EvalRightError);
            if (t_left . type == kMCExecValueTypeArrayRef)
                MCValueRelease(t_left . arrayref_value);
            return;
        }

        r_value . valueref_value = nil;
        if (t_left . type == kMCExecValueTypeArrayRef)
        {
            if (t_right . type == kMCExecValueTypeArrayRef)
                EvalArrayByArray(ctxt, t_left . arrayref_value, t_right . arrayref_value, r_value . arrayref_value);
            else
                EvalArrayByNumber(ctxt, t_left . arrayref_value, t_right . double_value, r_value . arrayref_value);
        }
        else
        {
            if (t_right . type == kMCExecValueTypeArrayRef)
                ctxt . LegacyThrow(MismatchError);
            else
                Eval(ctxt, t_left . double_value, t_right . double_value, r_value . double_value);
        }
        
        if (!ctxt . HasError())
        {
            r_value . type = t_left . type;
        }

        if (t_left . type == kMCExecValueTypeArrayRef)
            MCValueRelease(t_left . arrayref_value);
        if (t_right . type == kMCExecValueTypeArrayRef)
            MCValueRelease(t_right . arrayref_value);
    }

    virtual bool canbeunary() const { return CanBeUnary; }

    // OXT-Beyond: the compiled tier (above). A number: both sides'
    // numbers, made one by Eval's arithmetic.
    virtual bool compile(MCExpressionCompiler& p_compiler, bool p_truth)
    {
        return !p_truth && left != nil && right != nil &&
                left -> compile(p_compiler, false) &&
                right -> compile(p_compiler, false) &&
                p_compiler . compute(Eval);
    }
};

template<void (*Eval)(MCExecContext&, real64_t, real64_t, real64_t&),
         void (*EvalArrayByNumber)(MCExecContext&, MCArrayRef, real64_t, MCArrayRef&),
         void (*EvalArrayByArray)(MCExecContext&, MCArrayRef, MCArrayRef, MCArrayRef&),
         Exec_errors EvalLeftError,
         Exec_errors EvalRightError,
         bool CanBeUnary,
         Factor_rank Rank>
class MCMultiBinaryCommutativeOperatorCtxt: public MCMultiBinaryOperator
{
public:
    MCMultiBinaryCommutativeOperatorCtxt()
    {
        rank = Rank;
    }

    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value)
    {
        // OXT-Beyond: the compiled tier (above)
        if (MCCompiledExpressionMayRun(m_compiled) &&
            MCCompiledExpressionEval(ctxt, this, false, m_compiled, r_value))
            return;
        
        MCExecValue t_left, t_right;
		t_left . type = kMCExecValueTypeNone;
		t_right . type = kMCExecValueTypeNone;

		// If the operator is unary, make sure that the LHS is initialised
        if (rank == FR_UNARY)
            MCExecValueTraits<double>::set(t_left, 0.0);

        // PM-2015-01-15: [[ Bug 14384 ]] Prevent a crash when putting +1 into variable
        if ((left != nil && (left -> eval_ctxt(ctxt, t_left), ctxt . HasError()))
                || !ctxt . ConvertToNumberOrArray(t_left))
        {
            ctxt . LegacyThrow(EvalLeftError);
            return;
        }

        if ((right != nil && (right -> eval_ctxt(ctxt, t_right), ctxt . HasError()))
                || !ctxt . ConvertToNumberOrArray(t_right))
        {
            ctxt . LegacyThrow(EvalRightError);
            if (t_left . type == kMCExecValueTypeArrayRef)
                MCValueRelease(t_left . valueref_value);
            return;
        }

        r_value . valueref_value = nil;
        if (t_left . type == kMCExecValueTypeArrayRef)
        {
            if (t_right . type == kMCExecValueTypeArrayRef)
                EvalArrayByArray(ctxt, t_left . arrayref_value, t_right . arrayref_value, r_value . arrayref_value);
            else
                EvalArrayByNumber(ctxt, t_left . arrayref_value, t_right . double_value, r_value . arrayref_value);
        }
        else
        {
            if (t_right . type == kMCExecValueTypeArrayRef)
                EvalArrayByNumber(ctxt, t_right . arrayref_value, t_left . double_value, r_value . arrayref_value);
            else
                Eval(ctxt, t_left . double_value, t_right . double_value, r_value . double_value);
        }
        
        if (!ctxt . HasError())
        {
            if (t_left . type == kMCExecValueTypeDouble && t_right . type == kMCExecValueTypeDouble)
                r_value . type = kMCExecValueTypeDouble;
            else
                r_value . type = kMCExecValueTypeArrayRef;
        }

        if (t_left . type == kMCExecValueTypeArrayRef)
            MCValueRelease(t_left . valueref_value);
        if (t_right . type == kMCExecValueTypeArrayRef)
            MCValueRelease(t_right . valueref_value);
        
    }

    virtual bool canbeunary() const { return CanBeUnary; }

    // OXT-Beyond: the compiled tier (above). A number: both sides'
    // numbers, made one by Eval's arithmetic, a missing side being 0 as it
    // is above (a unary "+").
    virtual bool compile(MCExpressionCompiler& p_compiler, bool p_truth)
    {
        return !p_truth &&
                (left != nil ? left -> compile(p_compiler, false) : p_compiler . number(0.0)) &&
                (right != nil ? right -> compile(p_compiler, false) : p_compiler . number(0.0)) &&
                p_compiler . compute(Eval);
    }
};



//////////

class MCAnd : public MCExpression
{
public:
    MCAnd()
    {
        rank = FR_AND;
    }
    // OXT-Beyond: the compiled tier (above)
    virtual ~MCAnd(void)
    {
        MCCompiledExpressionRelease(m_compiled);
    }
    virtual void eval_ctxt(MCExecContext &, MCExecValue &r_value);
	virtual MCExpression *findnonstatic(void) { return findnonstaticoperands(); }
    virtual bool compile(MCExpressionCompiler& p_compiler, bool p_truth);

private:
    MCCompiledExpression *m_compiled = nullptr;
};

class MCAndBits : public MCBinaryOperatorCtxt<uinteger_t, uinteger_t, MCMathEvalBitwiseAnd, EE_ANDBITS_BADLEFT, EE_ANDBITS_BADRIGHT, FR_AND_BITS>
{};

class MCConcat : public MCExpression
{
public:
	MCConcat()
	{
		rank = FR_CONCAT;
    }
    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value);
	virtual MCExpression *findnonstatic(void) { return findnonstaticoperands(); }
};

class MCConcatSpace : public MCBinaryOperatorCtxt<MCStringRef, MCStringRef, MCStringsEvalConcatenateWithSpace, EE_CONCATSPACE_BADLEFT, EE_CONCATSPACE_BADRIGHT, FR_CONCAT>
{};

class MCContains : public MCBinaryOperatorCtxt<MCStringRef, bool, MCStringsEvalContains, EE_CONTAINS_BADLEFT, EE_CONTAINS_BADRIGHT, FR_COMPARISON>
{};

class MCDiv : public MCMultiBinaryOperatorCtxt<
        MCMathEvalDiv,
        MCMathEvalDivArrayByNumber,
        MCMathEvalDivArrayByArray,
        EE_DIV_BADLEFT,
        EE_DIV_BADRIGHT,
        EE_DIV_MISMATCH,
        false,
        FR_MULDIV>
{};

class MCEqual : public MCComparisonOperatorCtxt<MCLogicEvalIsEqualTo, MCLogicIsNumberEqualTo, EE_FACTOR_BADLEFT, EE_FACTOR_BADRIGHT, FR_EQUAL>
{};

class MCGreaterThan : public MCComparisonOperatorCtxt<MCLogicEvalIsGreaterThan, MCLogicIsNumberGreaterThan, EE_FACTOR_BADLEFT, EE_FACTOR_BADRIGHT, FR_COMPARISON>
{};

class MCGreaterThanEqual : public MCComparisonOperatorCtxt<MCLogicEvalIsGreaterThanOrEqualTo, MCLogicIsNumberGreaterThanOrEqualTo, EE_FACTOR_BADLEFT, EE_FACTOR_BADRIGHT, FR_COMPARISON>
{};

class MCGrouping : public MCExpression
{
public:
	MCGrouping()
	{
		rank = FR_GROUPING;
    }
    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value);
	virtual MCExpression *findnonstatic(void) { return findnonstaticoperands(); }
    // OXT-Beyond: the compiled tier (above)
    virtual bool compile(MCExpressionCompiler& p_compiler, bool p_truth);
};

class MCIs : public MCExpression
{
	Is_type form;
	Is_validation valid;
	Chunk_term delimiter;
public:
	MCIs()
	{
		rank = FR_EQUAL;
		form = IT_NORMAL;
		valid = IV_UNDEFINED;
		delimiter = CT_UNDEFINED;
	}
    Parse_stat parse(MCScriptPoint &, Boolean the);
    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value);
	virtual MCExpression *findnonstatic(void)
	{
		if (valid == IV_COLOR || valid == IV_DATE)
			return this;
		// "is among the keys of the clipboardData" and its kin (drag, raw
		// and full, and each with "not") keep the board in the form, not
		// among the operands, and read it when they are evaluated
		if (form >= IT_AMONG_THE_DRAG_DATA && form <= IT_NOT_AMONG_THE_FULL_DRAGBOARD_DATA)
			return this;
		return findnonstaticoperands();
	}
};

class MCItem : public MCBinaryOperatorCtxt<MCStringRef, MCStringRef, MCStringsEvalConcatenateWithComma, EE_CONCAT_BADLEFT, EE_CONCAT_BADRIGHT, FR_CONCAT>
{};

class MCLessThan : public MCComparisonOperatorCtxt<MCLogicEvalIsLessThan, MCLogicIsNumberLessThan, EE_FACTOR_BADLEFT, EE_FACTOR_BADRIGHT, FR_COMPARISON>
{};

class MCLessThanEqual : public MCComparisonOperatorCtxt<MCLogicEvalIsLessThanOrEqualTo, MCLogicIsNumberLessThanOrEqualTo, EE_FACTOR_BADLEFT, EE_FACTOR_BADRIGHT, FR_COMPARISON>
{};

class MCMinus : public MCMultiBinaryOperator
{
public:
    MCMinus()
    {
        rank = FR_ADDSUB;
    }

    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value);

    virtual bool canbeunary(void) const {return true;}

    // OXT-Beyond: the compiled tier (above)
    virtual bool compile(MCExpressionCompiler& p_compiler, bool p_truth);
};

class MCMod : public MCMultiBinaryOperatorCtxt<
        MCMathEvalMod,
        MCMathEvalModArrayByNumber,
        MCMathEvalModArrayByArray,
        EE_MOD_BADLEFT,
        EE_MOD_BADRIGHT,
        EE_MOD_MISMATCH,
        false,
        FR_MULDIV>
{};

class MCWrap : public MCMultiBinaryOperatorCtxt<
        MCMathEvalWrap,
        MCMathEvalWrapArrayByNumber,
        MCMathEvalWrapArrayByArray,
        EE_WRAP_BADLEFT,
        EE_WRAP_BADRIGHT,
        EE_WRAP_MISMATCH,
        false,
        FR_MULDIV>
{};

class MCNot : public MCUnaryOperator
{
public:
    MCNot()
    {
        rank = FR_UNARY;
    }
    // OXT-Beyond: the compiled tier (above)
    virtual ~MCNot(void)
    {
        MCCompiledExpressionRelease(m_compiled);
    }

    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value);
    virtual bool compile(MCExpressionCompiler& p_compiler, bool p_truth);

private:
    MCCompiledExpression *m_compiled = nullptr;
};

class MCNotBits : public MCUnaryOperatorCtxt<uinteger_t, MCMathEvalBitwiseNot, EE_NOTBITS_BADRIGHT, FR_UNARY>
{};

class MCNotEqual : public MCComparisonOperatorCtxt<MCLogicEvalIsNotEqualTo, MCLogicIsNumberNotEqualTo, EE_FACTOR_BADLEFT, EE_FACTOR_BADRIGHT, FR_EQUAL>
{};

class MCOr : public MCExpression
{
public:
	MCOr()
	{
		rank = FR_OR;
    }
    // OXT-Beyond: the compiled tier (above)
    virtual ~MCOr(void)
    {
        MCCompiledExpressionRelease(m_compiled);
    }
    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value);
	virtual MCExpression *findnonstatic(void) { return findnonstaticoperands(); }
    virtual bool compile(MCExpressionCompiler& p_compiler, bool p_truth);

private:
    MCCompiledExpression *m_compiled = nullptr;
};

class MCOrBits : public MCBinaryOperatorCtxt<uinteger_t, uinteger_t, MCMathEvalBitwiseOr, EE_ORBITS_BADLEFT, EE_ORBITS_BADRIGHT, FR_OR_BITS>
{};

class MCOver : public MCMultiBinaryOperatorCtxt<
        MCMathEvalOver,
        MCMathEvalOverArrayByNumber,
        MCMathEvalOverArrayByArray,
        EE_OVER_BADLEFT,
        EE_OVER_BADRIGHT,
        EE_OVER_MISMATCH,
        false,
        FR_MULDIV>
{};

class MCPlus : public MCMultiBinaryCommutativeOperatorCtxt<
        MCMathEvalAdd,
        MCMathEvalAddNumberToArray,
        MCMathEvalAddArrayToArray,
        EE_PLUS_BADLEFT,
        EE_PLUS_BADRIGHT,
        true,
        FR_ADDSUB>
{};

class MCPow : public MCBinaryOperatorCtxt<double, double, MCMathEvalPower, EE_POW_BADLEFT, EE_POW_BADRIGHT, FR_POW>
{
public:
    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value);
};

class MCThere : public MCExpression
{
	Is_type form;
	MCChunk *object;
	There_mode mode;
public:
	MCThere()
	{
		rank = FR_UNARY;
		form = IT_NORMAL;
		object = NULL;
	}
	virtual ~MCThere();
	virtual Parse_stat parse(MCScriptPoint &, Boolean the);
	// OXT-Beyond: (what is on the right of an object is only there for the parser)
	virtual MCExpression **getfirst(void)
	{
		return object == NULL ? &right : NULL;
	}
    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value);
};

class MCTimes : public MCMultiBinaryCommutativeOperatorCtxt<
        MCMathEvalMultiply,
        MCMathEvalMultiplyArrayByNumber,
        MCMathEvalMultiplyArrayByArray,
        EE_TIMES_BADLEFT,
        EE_TIMES_BADRIGHT,
        false,
        FR_MULDIV>
{
};

class MCXorBits : public MCBinaryOperatorCtxt<uinteger_t, uinteger_t, MCMathEvalBitwiseXor, EE_XORBITS_BADLEFT, EE_XORBITS_BADRIGHT, FR_XOR_BITS>
{};

class MCBeginsEndsWith : public MCBinaryOperator
{
public:
    MCBeginsEndsWith(void)
    {
        rank = FR_COMPARISON;
    }
    virtual Parse_stat parse(MCScriptPoint&, Boolean the);
};

class MCBeginsWith : public MCBeginsEndsWith
{
public:
    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value);
};

class MCEndsWith : public MCBeginsEndsWith
{
public:
    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value);
};

// OXT-Beyond: HyperXTalk's "<string> matches wildcard [pattern] <pattern>"
// and "<string> matches regex [pattern] <pattern>": true when a wildcard
// pattern matches the whole string, as the filter command reads one (and
// as caseSensitive says), or when a regular expression matches it, as
// matchText reads one (anywhere in it, unless ^ and $ say otherwise). It
// binds as "contains" and "begins with" do. "matches" is no keyword:
// MCScriptPoint::parseexp makes this only where it follows an operand and
// "wildcard" or "regex" follows it (MCMatches::isahead), and only where
// what holds it did not compile without it (MCNewSyntax)
class MCMatches : public MCBinaryOperator
{
public:
    MCMatches(void)
    {
        rank = FR_COMPARISON;
        m_mode = MA_UNDEFINED;
    }
    virtual Parse_stat parse(MCScriptPoint&, Boolean the);
    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value);

    // Whether the token sp has just read is "matches", and "wildcard" or
    // "regex" comes next
    static bool isahead(MCScriptPoint &sp);

private:
    Match_mode m_mode;
};

// OXT-Beyond: LiveCode 11's conversions, "<value> as a <kind>": a value of
// that kind, or an error where the value cannot be one. "as a sequence"
// and "as a dictionary" give an array marked so (MCArrayKindMark), "as an
// array" one with no mark, and "as a name", "as a string", "as a binary
// string", "as a number", "as an integer" and "as a boolean" a value of
// that type, which "is strictly" then names. It takes the value just
// before it, as a function's parameters do: "1 + 2 as a string" is "1 + (2
// as a string)". "as" is no keyword: MCScriptPoint::parseexp makes this
// only where it follows an operand and "a" or "an" and a kind follow it
// (MCAsType::isahead), and only where what holds it did not compile
// without it (MCNewSyntax)
class MCAsType : public MCBinaryOperator
{
public:
    enum Kind
    {
        kKindArray,
        kKindSequence,
        kKindDictionary,
        kKindName,
        kKindString,
        kKindBinaryString,
        kKindNumber,
        kKindInteger,
        kKindBoolean,
    };

    MCAsType(void)
    {
        rank = FR_VALUE;
        m_kind = kKindArray;
    }
    virtual Parse_stat parse(MCScriptPoint&, Boolean the);
    virtual void eval_ctxt(MCExecContext &ctxt, MCExecValue &r_value);

    // Whether the token sp has just read is "as", and "a" or "an" and a
    // kind come next
    static bool isahead(MCScriptPoint &sp);

private:
    Kind m_kind;
};

#endif
