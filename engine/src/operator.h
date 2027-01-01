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
extern bool OXTS_isnan(double p_value);

// OXT-Beyond: whether arithmetic and comparisons of local variables,
// parameters and numbers are compiled, the first time each runs, into a
// short program that a run takes in place of the expression's tree while
// every value it meets is a number (the compiled tier, below). Off unless the
// environment variable OXT_COMPILE is set, and not to 0, when the engine
// starts, and never on without the fast paths (variable.h, OXTfastpaths).
extern bool OXTcompiledexpressions;

// Turn the compiled tier on or off, as the engine starts
void OXTCompiledExpressionsInitialize(void);

class OXTChunk;
class OXTHandler;

//////////

// OXT-Beyond: THE COMPILED TIER (OXTcompiledexpressions, above, which the
//   environment variable OXT_COMPILE turns on). An arithmetic operator
//   (+, -, *, /, div, mod, wrap), a comparison (=, <>, <, >, <=, >=), or an
//   "and", "or" or "not", whose operands are more of them, a handler's
//   local variables and parameters, literals and parentheses, is compiled
//   the first time it runs into a short program, and its runs take the
//   program in place of its tree from then on.
//
//   A run reads each variable and literal, and goes on only while it holds
//   a number that the tree would read as that same number (what
//   OXTExecTypeFetchKnownNumber knows: a number, or text whose number is
//   known) or, where the tree wants true or false, true or false itself.
//   It works each operator out with the function the tree calls for it:
//   the OXTMathEval function's own arithmetic and check
//   (OXTMathComputeFunctionFor) and the comparison's EvalNumbersMethod.
//   Anything else gives the run up: a value that is not such a number, a
//   result the tree would turn into an error or HyperCard's answer, a
//   comparison the tree would not make as numbers (a NAN, or one value on
//   both sides). Reading a variable or a literal changes nothing, and a run
//   changes nothing before it gives up, so the tree then works the
//   expression out as it always has, with every error message it gives.
//   Nothing runs a script while a program runs: there is no call in one.

// What an instruction does (OXTCompiledExpression::run, operator.cpp)
enum OXTCompiledOperation : uint8_t
{
    // A local variable's number (handler, index)
    kOXTCompiledLocal,
    // A parameter's number (handler, index)
    kOXTCompiledParameter,
    // A local variable's true or false (handler, index)
    kOXTCompiledLocalTruth,
    // A parameter's true or false (handler, index)
    kOXTCompiledParameterTruth,
    // A literal's number, the number it is (literal, number)
    kOXTCompiledLiteralNumber,
    // A literal's number, its text's known number (literal, text)
    kOXTCompiledLiteralText,
    // A number: the 0 a missing left-hand side is (number)
    kOXTCompiledNumber,
    // True or false (number, 1 or 0)
    kOXTCompiledTruth,
    // The two numbers before it, worked out by compute
    kOXTCompiledCompute,
    // The two numbers before it, compared by compare
    kOXTCompiledCompare,
    // The opposite of the truth before it
    kOXTCompiledNot,
    // "and": if the truth before it is false, that is the answer, and the
    // run goes on at index; if not, the right-hand side's is
    kOXTCompiledAnd,
    // "or": the same, for true
    kOXTCompiledOr,
};

struct OXTCompiledInstruction
{
    OXTCompiledOperation operation;
    // A variable's index in its handler, or where a branch goes
    uindex_t index;
    union
    {
        OXTHandler *handler;
        OXTValueRef literal;
        OXTMathComputeFunction compute;
        bool (*compare)(real64_t, real64_t);
    };
    union
    {
        real64_t number;
        OXTStringRef text;
    };
};

// An operator's program (operator.cpp)
struct OXTCompiledExpression;

// What OXTExpression::compile adds an operator's instructions to, in the
// order a run takes them, each operand's before its operator's
class OXTExpressionCompiler
{
public:
    enum
    {
        // A longer expression is left to its tree
        kMaxInstructions = 48,
        // How many values a run can hold at once
        kMaxDepth = 16,
    };
    
    OXTExpressionCompiler(void);
    
    // A local variable, or a parameter, of p_handler: its number, or its
    // true or false if p_truth is true
    bool variable(OXTHandler *p_handler, uindex_t p_index, bool p_parameter, bool p_truth);
    // A literal's number, or its true or false if p_truth is true
    bool literal(OXTValueRef p_value, bool p_truth);
    // A number known now
    bool number(real64_t p_number);
    // The two numbers before it, as p_eval (an OXTMathEval function) makes
    // one of them
    bool compute(void (*p_eval)(OXTExecContext&, real64_t, real64_t, real64_t&));
    // The two numbers before it, compared by p_compare
    bool compare(bool (*p_compare)(real64_t, real64_t));
    // The opposite of the truth before it
    bool negate(void);
    // "and" (p_or false) or "or" (p_or true), after its left-hand side's
    // instructions; then its right-hand side's, then land(r_branch)
    bool branch(bool p_or, uindex_t& r_branch);
    void land(uindex_t p_branch);
    
    // The program, or nil if there is none
    OXTCompiledExpression *finish(bool p_truth);
    
private:
    // Add an instruction that needs p_needs values before it and leaves
    // p_change more (or fewer) than that
    bool add(OXTCompiledOperation p_operation, uindex_t p_needs, int p_change, OXTCompiledInstruction*& r_instruction);
    
    OXTCompiledInstruction m_code[kMaxInstructions];
    uindex_t m_count;
    uindex_t m_depth;
};

// Give in r_value what p_root's program works out, as a number or as true
// or false (p_truth), and return true; or return false, leaving r_value as
// it was, for p_root's tree to work it out. x_program is p_root's own, nil
// until its first run, which compiles it.
bool OXTCompiledExpressionEval(OXTExecContext& ctxt, OXTExpression *p_root, bool p_truth, OXTCompiledExpression*& x_program, OXTExecValue& r_value);
// Free an operator's program, as the operator goes
void OXTCompiledExpressionRelease(OXTCompiledExpression *p_program);

// The program of an operator the tier does not compile, or no longer runs
extern OXTCompiledExpression OXTcompiledexpressionnever;

// Whether the tier is on and may run an operator whose program is
// p_program: asked before OXTCompiledExpressionEval, so that an operator it
// does not compile costs no call
inline bool OXTCompiledExpressionMayRun(const OXTCompiledExpression *p_program)
{
    return OXTcompiledexpressions && p_program != &OXTcompiledexpressionnever;
}

//////////

// OXT-Beyond: an operator reads nothing but its operands, so a constant's
// value may use it if they are what such a value is made of
// (OXTExpression::findnonstatic). "there is" (OXTThere) asks about objects
// and files, so it is not one of these; "is a color" and "is a date" read
// the color table and the date settings of the computer (OXTIs)
class OXTUnaryOperator: public OXTExpression
{
public:
	virtual OXTExpression *findnonstatic(void) { return findnonstaticoperands(); }
};

class OXTBinaryOperator: public OXTExpression
{
public:
	virtual OXTExpression *findnonstatic(void) { return findnonstaticoperands(); }
};

class OXTMultiBinaryOperator: public OXTExpression
{
public:
	virtual bool canbeunary(void) const {return false;}
	virtual OXTExpression *findnonstatic(void) { return findnonstaticoperands(); }
	
	// OXT-Beyond: the compiled tier (above)
	virtual ~OXTMultiBinaryOperator(void)
	{
		OXTCompiledExpressionRelease(m_compiled);
	}
	
protected:
	// OXT-Beyond: the operator's program in the compiled tier (above)
	OXTCompiledExpression *m_compiled = nullptr;
};

//////////

template <typename ParamType,
          void (*EvalMethod)(OXTExecContext&, typename OXTExecValueTraits<ParamType>::in_type, typename OXTExecValueTraits<ParamType>::out_type),
          Exec_errors EvalError,
          Factor_rank Rank>
class OXTUnaryOperatorCtxt: public OXTUnaryOperator
{
public:
    OXTUnaryOperatorCtxt()
    {
        rank = Rank;
    }

    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
    {
        ParamType t_right;
        ParamType t_result;

        if (!OXTExecValueTraits<ParamType>::eval(ctxt, right, EvalError, t_right))
            return;

        EvalMethod(ctxt, t_right, t_result);

        OXTExecValueTraits<ParamType>::release(t_right);

        if (!ctxt . HasError())
            OXTExecValueTraits<ParamType>::set(r_value, t_result);
    }
};

template<typename ParamType,
         typename ReturnType,
         void (*EvalMethod)(OXTExecContext&, typename OXTExecValueTraits<ParamType>::in_type, typename OXTExecValueTraits<ParamType>::in_type, typename OXTExecValueTraits<ReturnType>::out_type),
         Exec_errors EvalLeftError,
         Exec_errors EvalRightError,
         Factor_rank Rank>
class OXTBinaryOperatorCtxt: public OXTBinaryOperator
{
public:
    OXTBinaryOperatorCtxt()
    {
        rank = Rank;
    }

    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
    {
        ParamType t_right;
        ParamType t_left;
        ReturnType t_result;

        if (!OXTExecValueTraits<ParamType>::eval(ctxt, left, EvalLeftError, t_left))
                return;

        if (!OXTExecValueTraits<ParamType>::eval(ctxt, right, EvalRightError, t_right))
        {
            OXTExecValueTraits<ParamType>::release(t_left);
            return;
        }

        EvalMethod(ctxt, t_left, t_right, t_result);

        OXTExecValueTraits<ParamType>::release(t_left);
        OXTExecValueTraits<ParamType>::release(t_right);

        if (!ctxt . HasError())
            OXTExecValueTraits<ReturnType>::set(r_value, t_result);
    }
};

// A comparison of two values. This is OXTBinaryOperatorCtxt<OXTValueRef, bool>
// with one addition: if both sides turn out to be numbers already (or text
// whose numeric value is known), they are compared as such straight away by
// EvalNumbersMethod, rather than each being turned into a value first only
// for EvalMethod to turn it back into a number.
template<void (*EvalMethod)(OXTExecContext&, OXTValueRef, OXTValueRef, bool&),
         bool (*EvalNumbersMethod)(real64_t, real64_t),
         Exec_errors EvalLeftError,
         Exec_errors EvalRightError,
         Factor_rank Rank>
class OXTComparisonOperatorCtxt: public OXTBinaryOperator
{
public:
    OXTComparisonOperatorCtxt()
    {
        rank = Rank;
    }

    // OXT-Beyond: the compiled tier (above)
    virtual ~OXTComparisonOperatorCtxt(void)
    {
        OXTCompiledExpressionRelease(m_compiled);
    }

    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
    {
        // OXT-Beyond: the compiled tier (above)
        if (OXTCompiledExpressionMayRun(m_compiled) &&
            OXTCompiledExpressionEval(ctxt, this, true, m_compiled, r_value))
            return;
        
        OXTExecValue t_left;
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
        t_left_is_number = OXTExecTypeFetchKnownNumber(t_left, t_left_number);
        if (!t_left_is_number &&
            !converttovalueref(ctxt, t_left, EvalLeftError))
            return;

        OXTExecValue t_right;
        right -> eval_ctxt(ctxt, t_right);
        if (ctxt . HasError())
        {
            OXTExecTypeRelease(t_left);
            ctxt . LegacyThrow(EvalRightError);
            return;
        }

        // Two references to one and the same value are left to EvalMethod,
        // which treats that case specially. So is a NAN on either side:
        // OXT-Beyond compares a NAN as text in a stack whose
        // hyperTalkCompatible is true (OXTLogicIsEqualTo), and EvalMethod
        // is where that is decided.
        real64_t t_right_number;
        if (t_left_is_number &&
            OXTExecTypeFetchKnownNumber(t_right, t_right_number) &&
            !(OXTExecTypeIsValueRef(t_left . type) &&
              OXTExecTypeIsValueRef(t_right . type) &&
              t_left . valueref_value == t_right . valueref_value) &&
            !OXTS_isnan(t_left_number) && !OXTS_isnan(t_right_number))
        {
            bool t_result;
            t_result = EvalNumbersMethod(t_left_number, t_right_number);

            OXTExecTypeRelease(t_left);
            OXTExecTypeRelease(t_right);

            OXTExecValueTraits<bool>::set(r_value, t_result);
            return;
        }

        if (!converttovalueref(ctxt, t_left, EvalLeftError))
        {
            OXTExecTypeRelease(t_right);
            return;
        }

        if (!converttovalueref(ctxt, t_right, EvalRightError))
        {
            OXTValueRelease(t_left . valueref_value);
            return;
        }

        bool t_result;
        EvalMethod(ctxt, t_left . valueref_value, t_right . valueref_value, t_result);

        OXTValueRelease(t_left . valueref_value);
        OXTValueRelease(t_right . valueref_value);

        if (!ctxt . HasError())
            OXTExecValueTraits<bool>::set(r_value, t_result);
    }

    // OXT-Beyond: the compiled tier (above). True or false: both sides'
    // numbers, compared as the numbers are above, by EvalNumbersMethod.
    virtual bool compile(OXTExpressionCompiler& p_compiler, bool p_truth)
    {
        return p_truth && left != nil && right != nil &&
                left -> compile(p_compiler, false) &&
                right -> compile(p_compiler, false) &&
                p_compiler . compare(EvalNumbersMethod);
    }

private:
    // OXT-Beyond: the operator's program in the compiled tier (above)
    OXTCompiledExpression *m_compiled = nullptr;
    
    // Turn x_value into a valueref if it is not one already, as evaluating
    // the operand as an OXTValueRef does. On failure the value has been
    // released and p_error thrown.
    static bool converttovalueref(OXTExecContext& ctxt, OXTExecValue& x_value, Exec_errors p_error)
    {
        if (OXTExecTypeIsValueRef(x_value . type))
            return true;

        OXTValueRef t_valueref;
        OXTExecTypeConvertAndReleaseAlways(ctxt, x_value . type, &x_value, kOXTExecValueTypeValueRef, &t_valueref);
        if (ctxt . HasError())
        {
            ctxt . LegacyThrow(p_error);
            return false;
        }

        // The value is recorded as a plain valueref whatever it holds, so
        // that it is recognised as already converted.
        x_value . type = kOXTExecValueTypeValueRef;
        x_value . valueref_value = t_valueref;
        return true;
    }
};

template<void (*Eval)(OXTExecContext&, real64_t, real64_t, real64_t&),
         void (*EvalArrayByNumber)(OXTExecContext&, OXTArrayRef, real64_t, OXTArrayRef&),
         void (*EvalArrayByArray)(OXTExecContext&, OXTArrayRef, OXTArrayRef, OXTArrayRef&),
         Exec_errors EvalLeftError,
         Exec_errors EvalRightError,
         Exec_errors MismatchError,
         bool CanBeUnary,
         Factor_rank Rank>
class OXTMultiBinaryOperatorCtxt: public OXTMultiBinaryOperator
{
public:
    OXTMultiBinaryOperatorCtxt()
    {
        rank = Rank;
    }

    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
    {
        // OXT-Beyond: the compiled tier (above)
        if (OXTCompiledExpressionMayRun(m_compiled) &&
            OXTCompiledExpressionEval(ctxt, this, false, m_compiled, r_value))
            return;
        
        OXTExecValue t_left, t_right;
        t_left . type = kOXTExecValueTypeNone;
        t_right . type = kOXTExecValueTypeNone;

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
            if (t_left . type == kOXTExecValueTypeArrayRef)
                OXTValueRelease(t_left . arrayref_value);
            return;
        }

        r_value . valueref_value = nil;
        if (t_left . type == kOXTExecValueTypeArrayRef)
        {
            if (t_right . type == kOXTExecValueTypeArrayRef)
                EvalArrayByArray(ctxt, t_left . arrayref_value, t_right . arrayref_value, r_value . arrayref_value);
            else
                EvalArrayByNumber(ctxt, t_left . arrayref_value, t_right . double_value, r_value . arrayref_value);
        }
        else
        {
            if (t_right . type == kOXTExecValueTypeArrayRef)
                ctxt . LegacyThrow(MismatchError);
            else
                Eval(ctxt, t_left . double_value, t_right . double_value, r_value . double_value);
        }
        
        if (!ctxt . HasError())
        {
            r_value . type = t_left . type;
        }

        if (t_left . type == kOXTExecValueTypeArrayRef)
            OXTValueRelease(t_left . arrayref_value);
        if (t_right . type == kOXTExecValueTypeArrayRef)
            OXTValueRelease(t_right . arrayref_value);
    }

    virtual bool canbeunary() const { return CanBeUnary; }

    // OXT-Beyond: the compiled tier (above). A number: both sides'
    // numbers, made one by Eval's arithmetic.
    virtual bool compile(OXTExpressionCompiler& p_compiler, bool p_truth)
    {
        return !p_truth && left != nil && right != nil &&
                left -> compile(p_compiler, false) &&
                right -> compile(p_compiler, false) &&
                p_compiler . compute(Eval);
    }
};

template<void (*Eval)(OXTExecContext&, real64_t, real64_t, real64_t&),
         void (*EvalArrayByNumber)(OXTExecContext&, OXTArrayRef, real64_t, OXTArrayRef&),
         void (*EvalArrayByArray)(OXTExecContext&, OXTArrayRef, OXTArrayRef, OXTArrayRef&),
         Exec_errors EvalLeftError,
         Exec_errors EvalRightError,
         bool CanBeUnary,
         Factor_rank Rank>
class OXTMultiBinaryCommutativeOperatorCtxt: public OXTMultiBinaryOperator
{
public:
    OXTMultiBinaryCommutativeOperatorCtxt()
    {
        rank = Rank;
    }

    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
    {
        // OXT-Beyond: the compiled tier (above)
        if (OXTCompiledExpressionMayRun(m_compiled) &&
            OXTCompiledExpressionEval(ctxt, this, false, m_compiled, r_value))
            return;
        
        OXTExecValue t_left, t_right;
		t_left . type = kOXTExecValueTypeNone;
		t_right . type = kOXTExecValueTypeNone;

		// If the operator is unary, make sure that the LHS is initialised
        if (rank == FR_UNARY)
            OXTExecValueTraits<double>::set(t_left, 0.0);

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
            if (t_left . type == kOXTExecValueTypeArrayRef)
                OXTValueRelease(t_left . valueref_value);
            return;
        }

        r_value . valueref_value = nil;
        if (t_left . type == kOXTExecValueTypeArrayRef)
        {
            if (t_right . type == kOXTExecValueTypeArrayRef)
                EvalArrayByArray(ctxt, t_left . arrayref_value, t_right . arrayref_value, r_value . arrayref_value);
            else
                EvalArrayByNumber(ctxt, t_left . arrayref_value, t_right . double_value, r_value . arrayref_value);
        }
        else
        {
            if (t_right . type == kOXTExecValueTypeArrayRef)
                EvalArrayByNumber(ctxt, t_right . arrayref_value, t_left . double_value, r_value . arrayref_value);
            else
                Eval(ctxt, t_left . double_value, t_right . double_value, r_value . double_value);
        }
        
        if (!ctxt . HasError())
        {
            if (t_left . type == kOXTExecValueTypeDouble && t_right . type == kOXTExecValueTypeDouble)
                r_value . type = kOXTExecValueTypeDouble;
            else
                r_value . type = kOXTExecValueTypeArrayRef;
        }

        if (t_left . type == kOXTExecValueTypeArrayRef)
            OXTValueRelease(t_left . valueref_value);
        if (t_right . type == kOXTExecValueTypeArrayRef)
            OXTValueRelease(t_right . valueref_value);
        
    }

    virtual bool canbeunary() const { return CanBeUnary; }

    // OXT-Beyond: the compiled tier (above). A number: both sides'
    // numbers, made one by Eval's arithmetic, a missing side being 0 as it
    // is above (a unary "+").
    virtual bool compile(OXTExpressionCompiler& p_compiler, bool p_truth)
    {
        return !p_truth &&
                (left != nil ? left -> compile(p_compiler, false) : p_compiler . number(0.0)) &&
                (right != nil ? right -> compile(p_compiler, false) : p_compiler . number(0.0)) &&
                p_compiler . compute(Eval);
    }
};



//////////

class OXTAnd : public OXTExpression
{
public:
    OXTAnd()
    {
        rank = FR_AND;
    }
    // OXT-Beyond: the compiled tier (above)
    virtual ~OXTAnd(void)
    {
        OXTCompiledExpressionRelease(m_compiled);
    }
    virtual void eval_ctxt(OXTExecContext &, OXTExecValue &r_value);
	virtual OXTExpression *findnonstatic(void) { return findnonstaticoperands(); }
    virtual bool compile(OXTExpressionCompiler& p_compiler, bool p_truth);

private:
    OXTCompiledExpression *m_compiled = nullptr;
};

class OXTAndBits : public OXTBinaryOperatorCtxt<uinteger_t, uinteger_t, OXTMathEvalBitwiseAnd, EE_ANDBITS_BADLEFT, EE_ANDBITS_BADRIGHT, FR_AND_BITS>
{};

class OXTConcat : public OXTExpression
{
public:
	OXTConcat()
	{
		rank = FR_CONCAT;
    }
    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);
	virtual OXTExpression *findnonstatic(void) { return findnonstaticoperands(); }
};

class OXTConcatSpace : public OXTBinaryOperatorCtxt<OXTStringRef, OXTStringRef, OXTStringsEvalConcatenateWithSpace, EE_CONCATSPACE_BADLEFT, EE_CONCATSPACE_BADRIGHT, FR_CONCAT>
{};

class OXTContains : public OXTBinaryOperatorCtxt<OXTStringRef, bool, OXTStringsEvalContains, EE_CONTAINS_BADLEFT, EE_CONTAINS_BADRIGHT, FR_COMPARISON>
{};

class OXTDiv : public OXTMultiBinaryOperatorCtxt<
        OXTMathEvalDiv,
        OXTMathEvalDivArrayByNumber,
        OXTMathEvalDivArrayByArray,
        EE_DIV_BADLEFT,
        EE_DIV_BADRIGHT,
        EE_DIV_MISMATCH,
        false,
        FR_MULDIV>
{};

class OXTEqual : public OXTComparisonOperatorCtxt<OXTLogicEvalIsEqualTo, OXTLogicIsNumberEqualTo, EE_FACTOR_BADLEFT, EE_FACTOR_BADRIGHT, FR_EQUAL>
{};

class OXTGreaterThan : public OXTComparisonOperatorCtxt<OXTLogicEvalIsGreaterThan, OXTLogicIsNumberGreaterThan, EE_FACTOR_BADLEFT, EE_FACTOR_BADRIGHT, FR_COMPARISON>
{};

class OXTGreaterThanEqual : public OXTComparisonOperatorCtxt<OXTLogicEvalIsGreaterThanOrEqualTo, OXTLogicIsNumberGreaterThanOrEqualTo, EE_FACTOR_BADLEFT, EE_FACTOR_BADRIGHT, FR_COMPARISON>
{};

class OXTGrouping : public OXTExpression
{
public:
	OXTGrouping()
	{
		rank = FR_GROUPING;
    }
    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);
	virtual OXTExpression *findnonstatic(void) { return findnonstaticoperands(); }
    // OXT-Beyond: the compiled tier (above)
    virtual bool compile(OXTExpressionCompiler& p_compiler, bool p_truth);
};

class OXTIs : public OXTExpression
{
	Is_type form;
	Is_validation valid;
	Chunk_term delimiter;
public:
	OXTIs()
	{
		rank = FR_EQUAL;
		form = IT_NORMAL;
		valid = IV_UNDEFINED;
		delimiter = CT_UNDEFINED;
	}
    Parse_stat parse(OXTScriptPoint &, Boolean the);
    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);
	virtual OXTExpression *findnonstatic(void)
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

class OXTItem : public OXTBinaryOperatorCtxt<OXTStringRef, OXTStringRef, OXTStringsEvalConcatenateWithComma, EE_CONCAT_BADLEFT, EE_CONCAT_BADRIGHT, FR_CONCAT>
{};

class OXTLessThan : public OXTComparisonOperatorCtxt<OXTLogicEvalIsLessThan, OXTLogicIsNumberLessThan, EE_FACTOR_BADLEFT, EE_FACTOR_BADRIGHT, FR_COMPARISON>
{};

class OXTLessThanEqual : public OXTComparisonOperatorCtxt<OXTLogicEvalIsLessThanOrEqualTo, OXTLogicIsNumberLessThanOrEqualTo, EE_FACTOR_BADLEFT, EE_FACTOR_BADRIGHT, FR_COMPARISON>
{};

class OXTMinus : public OXTMultiBinaryOperator
{
public:
    OXTMinus()
    {
        rank = FR_ADDSUB;
    }

    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);

    virtual bool canbeunary(void) const {return true;}

    // OXT-Beyond: the compiled tier (above)
    virtual bool compile(OXTExpressionCompiler& p_compiler, bool p_truth);
};

class OXTMod : public OXTMultiBinaryOperatorCtxt<
        OXTMathEvalMod,
        OXTMathEvalModArrayByNumber,
        OXTMathEvalModArrayByArray,
        EE_MOD_BADLEFT,
        EE_MOD_BADRIGHT,
        EE_MOD_MISMATCH,
        false,
        FR_MULDIV>
{};

class OXTWrap : public OXTMultiBinaryOperatorCtxt<
        OXTMathEvalWrap,
        OXTMathEvalWrapArrayByNumber,
        OXTMathEvalWrapArrayByArray,
        EE_WRAP_BADLEFT,
        EE_WRAP_BADRIGHT,
        EE_WRAP_MISMATCH,
        false,
        FR_MULDIV>
{};

class OXTNot : public OXTUnaryOperator
{
public:
    OXTNot()
    {
        rank = FR_UNARY;
    }
    // OXT-Beyond: the compiled tier (above)
    virtual ~OXTNot(void)
    {
        OXTCompiledExpressionRelease(m_compiled);
    }

    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);
    virtual bool compile(OXTExpressionCompiler& p_compiler, bool p_truth);

private:
    OXTCompiledExpression *m_compiled = nullptr;
};

class OXTNotBits : public OXTUnaryOperatorCtxt<uinteger_t, OXTMathEvalBitwiseNot, EE_NOTBITS_BADRIGHT, FR_UNARY>
{};

class OXTNotEqual : public OXTComparisonOperatorCtxt<OXTLogicEvalIsNotEqualTo, OXTLogicIsNumberNotEqualTo, EE_FACTOR_BADLEFT, EE_FACTOR_BADRIGHT, FR_EQUAL>
{};

class OXTOr : public OXTExpression
{
public:
	OXTOr()
	{
		rank = FR_OR;
    }
    // OXT-Beyond: the compiled tier (above)
    virtual ~OXTOr(void)
    {
        OXTCompiledExpressionRelease(m_compiled);
    }
    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);
	virtual OXTExpression *findnonstatic(void) { return findnonstaticoperands(); }
    virtual bool compile(OXTExpressionCompiler& p_compiler, bool p_truth);

private:
    OXTCompiledExpression *m_compiled = nullptr;
};

class OXTOrBits : public OXTBinaryOperatorCtxt<uinteger_t, uinteger_t, OXTMathEvalBitwiseOr, EE_ORBITS_BADLEFT, EE_ORBITS_BADRIGHT, FR_OR_BITS>
{};

class OXTOver : public OXTMultiBinaryOperatorCtxt<
        OXTMathEvalOver,
        OXTMathEvalOverArrayByNumber,
        OXTMathEvalOverArrayByArray,
        EE_OVER_BADLEFT,
        EE_OVER_BADRIGHT,
        EE_OVER_MISMATCH,
        false,
        FR_MULDIV>
{};

class OXTPlus : public OXTMultiBinaryCommutativeOperatorCtxt<
        OXTMathEvalAdd,
        OXTMathEvalAddNumberToArray,
        OXTMathEvalAddArrayToArray,
        EE_PLUS_BADLEFT,
        EE_PLUS_BADRIGHT,
        true,
        FR_ADDSUB>
{};

class OXTPow : public OXTBinaryOperatorCtxt<double, double, OXTMathEvalPower, EE_POW_BADLEFT, EE_POW_BADRIGHT, FR_POW>
{};

class OXTTimes : public OXTMultiBinaryCommutativeOperatorCtxt<
        OXTMathEvalMultiply,
        OXTMathEvalMultiplyArrayByNumber,
        OXTMathEvalMultiplyArrayByArray,
        EE_TIMES_BADLEFT,
        EE_TIMES_BADRIGHT,
        false,
        FR_MULDIV>
{
};

class OXTXorBits : public OXTBinaryOperatorCtxt<uinteger_t, uinteger_t, OXTMathEvalBitwiseXor, EE_XORBITS_BADLEFT, EE_XORBITS_BADRIGHT, FR_XOR_BITS>
{};

class OXTBeginsEndsWith : public OXTBinaryOperator
{
public:
    OXTBeginsEndsWith(void)
    {
        rank = FR_COMPARISON;
    }
    virtual Parse_stat parse(OXTScriptPoint&, Boolean the);
};

class OXTBeginsWith : public OXTBeginsEndsWith
{
public:
    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);
};

class OXTEndsWith : public OXTBeginsEndsWith
{
public:
    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);
};

// OXT-Beyond: HyperXTalk's "<string> matches wildcard [pattern] <pattern>"
// and "<string> matches regex [pattern] <pattern>": true when a wildcard
// pattern matches the whole string, as the filter command reads one (and
// as caseSensitive says), or when a regular expression matches it, as
// matchText reads one (anywhere in it, unless ^ and $ say otherwise). It
// binds as "contains" and "begins with" do. "matches" is no keyword:
// OXTScriptPoint::parseexp makes this only where it follows an operand and
// "wildcard" or "regex" follows it (OXTMatches::isahead), and only where
// what holds it did not compile without it (OXTNewSyntax)
class OXTMatches : public OXTBinaryOperator
{
public:
    OXTMatches(void)
    {
        rank = FR_COMPARISON;
        m_mode = MA_UNDEFINED;
    }
    virtual Parse_stat parse(OXTScriptPoint&, Boolean the);
    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);

    // Whether the token sp has just read is "matches", and "wildcard" or
    // "regex" comes next
    static bool isahead(OXTScriptPoint &sp);

private:
    Match_mode m_mode;
};

// OXT-Beyond: LiveCode 11's conversions, "<value> as a <kind>": a value of
// that kind, or an error where the value cannot be one. "as a sequence"
// and "as a dictionary" give an array marked so (OXTArrayKindMark), "as an
// array" one with no mark, and "as a name", "as a string", "as a binary
// string", "as a number", "as an integer" and "as a boolean" a value of
// that type, which "is strictly" then names. It takes the value just
// before it, as a function's parameters do: "1 + 2 as a string" is "1 + (2
// as a string)". "as" is no keyword: OXTScriptPoint::parseexp makes this
// only where it follows an operand and "a" or "an" and a kind follow it
// (OXTAsType::isahead), and only where what holds it did not compile
// without it (OXTNewSyntax)
class OXTAsType : public OXTBinaryOperator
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

    OXTAsType(void)
    {
        rank = FR_VALUE;
        m_kind = kKindArray;
    }
    virtual Parse_stat parse(OXTScriptPoint&, Boolean the);
    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);

    // Whether the token sp has just read is "as", and "a" or "an" and a
    // kind come next
    static bool isahead(OXTScriptPoint &sp);

private:
    Kind m_kind;
};

#endif
