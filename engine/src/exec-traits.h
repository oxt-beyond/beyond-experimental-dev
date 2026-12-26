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
   Seth Morrow (2026), Tom Perry (2026), Mark Wieder (2026),
   Emily-Elizabeth Howard (2026) and Stam Kapetanakis (2026); its Git
   history and CHANGELOG.md say what changed. */

#ifndef __MC_EXEC_TRAITS__
#define __MC_EXEC_TRAITS__

// How a value of a C++ type becomes an MCExecValue, for the templates of express.h
// and operator.h.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

template<typename T> struct MCExecValueTraits
{
};

template<> struct MCExecValueTraits<MCValueRef>
{
    typedef MCValueRef in_type;
    typedef MCValueRef& out_type;
	
	static const MCExecValueType type_enum = kMCExecValueTypeValueRef;

    inline static void set(MCExecValue& self, MCValueRef p_value)
    {
        MCExecTypeSetValueRef(self, p_value);
    }

    inline static void release(MCValueRef& self) { MCValueRelease(self); }
    inline static MCValueRef retain(MCValueRef& self) {	return MCValueRetain(self); }

    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, MCValueRef& r_value)
    {
        return ctxt . EvalExprAsValueRef(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<MCBooleanRef>
{
    typedef MCBooleanRef in_type;
    typedef MCBooleanRef& out_type;
	
	static const MCExecValueType type_enum = kMCExecValueTypeBooleanRef;

    inline static void set(MCExecValue& self, MCBooleanRef p_value)
    {
        self . type = type_enum;
        self . booleanref_value = p_value;
    }

    inline static void release(MCBooleanRef& self) { MCValueRelease(self); }
    inline static MCBooleanRef retain(MCBooleanRef self) { return MCValueRetain(self); }

    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, MCBooleanRef& r_value)
    {
        return ctxt . EvalExprAsBooleanRef(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<MCNameRef>
{
    typedef MCNameRef in_type;
    typedef MCNameRef& out_type;
	
	static const MCExecValueType type_enum = kMCExecValueTypeNameRef;

    inline static void set(MCExecValue& self, MCNameRef p_value)
    {
        self . type = type_enum;
        self . nameref_value = p_value;
    }

    inline static void release(MCNameRef& self) { MCValueRelease(self); }
    inline static MCNameRef retain(MCNameRef& self) { return MCValueRetain(self); } 

    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, MCNameRef& r_value)
    {
        return ctxt . EvalExprAsNameRef(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<MCDataRef>
{
    typedef MCDataRef in_type;
    typedef MCDataRef& out_type;
	
	static const MCExecValueType type_enum = kMCExecValueTypeDataRef;

    inline static void set(MCExecValue& self, MCDataRef p_value)
    {
        self . type = type_enum;
        self . dataref_value = p_value;
    }

    inline static void release(MCDataRef& self) { MCValueRelease(self); }
    inline static MCDataRef retain(MCDataRef& self) { return MCValueRetain(self); }

    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, MCDataRef& r_value)
    {
        return ctxt . EvalExprAsDataRef(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<MCArrayRef>
{
    typedef MCArrayRef in_type;
    typedef MCArrayRef& out_type;

	static const MCExecValueType type_enum = kMCExecValueTypeArrayRef;

    inline static void set(MCExecValue& self, MCArrayRef p_value)
    {
        self . type = type_enum;
        self . arrayref_value = p_value;
    }

    inline static void release(MCArrayRef& self) { MCValueRelease(self); }
    inline static MCArrayRef retain(MCArrayRef& self) { return MCValueRetain(self); }

    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, MCArrayRef& r_value)
    {
        return ctxt . EvalExprAsArrayRef(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<MCNumberRef>
{
    typedef MCNumberRef in_type;
    typedef MCNumberRef& out_type;

	static const MCExecValueType type_enum = kMCExecValueTypeNumberRef;

    inline static void set(MCExecValue& self, MCNumberRef p_value)
    {
        self . type = type_enum;
        self . numberref_value = p_value;
    }

    inline static void release(MCNumberRef& self) { MCValueRelease(self); }
    inline static MCNumberRef retain(MCNumberRef& self) { return MCValueRetain(self); }

    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, MCNumberRef& r_value)
    {
        return ctxt . EvalExprAsNumberRef(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<MCStringRef>
{
    typedef MCStringRef in_type;
    typedef MCStringRef& out_type;

	static const MCExecValueType type_enum = kMCExecValueTypeStringRef;

	inline static void set(MCExecValue& self, MCStringRef p_value)
    {
        self . type = type_enum;
        self . stringref_value = p_value;
    }

    inline static void release(MCStringRef& self) { MCValueRelease(self); }
    inline static MCStringRef retain(MCStringRef& self) { return MCValueRetain(self); }

    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, MCStringRef& r_value)
    {
        return ctxt . EvalExprAsStringRef(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<integer_t>
{
    typedef integer_t in_type;
    typedef integer_t& out_type;

	static const MCExecValueType type_enum = kMCExecValueTypeInt;
	
    inline static void set(MCExecValue& self, integer_t p_value)
    {
        self . type = type_enum;
        self . int_value = p_value;
    }

    inline static void release(integer_t& self){}
    inline static integer_t retain(integer_t& self) { return self; }

    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, integer_t& r_value)
    {
        return ctxt . EvalExprAsInt(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<uinteger_t>
{
    typedef uinteger_t in_type;
    typedef uinteger_t& out_type;

	static const MCExecValueType type_enum = kMCExecValueTypeUInt;
	
    inline static void set(MCExecValue& self, uinteger_t p_value)
    {
        self . type = type_enum;
        self . uint_value = p_value;
    }

    inline static void release(uinteger_t& self){}
    inline static uinteger_t retain(uinteger_t& self) { return self; }

    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, uinteger_t& r_value)
    {
        return ctxt . EvalExprAsUInt(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<bool>
{
    typedef bool in_type;
    typedef bool& out_type;

	static const MCExecValueType type_enum = kMCExecValueTypeBool;
	
    inline static void set(MCExecValue& self, bool p_value)
    {
        self . type = type_enum;
        self . bool_value = p_value;
    }

    inline static void release(bool& self){}
	inline static bool retain(bool& self) { return self; }

    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, bool& r_value)
    {
        return ctxt . EvalExprAsBool(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<double>
{
    typedef double in_type;
    typedef double& out_type;

	static const MCExecValueType type_enum = kMCExecValueTypeDouble;

	inline static void set(MCExecValue& self, double p_value)
    {
        self . type = type_enum;
        self . double_value = p_value;
    }

    inline static void release(double& self){}
    inline static double retain(double& self) { return self; }
    
    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, double& r_value)
    {
        return ctxt . EvalExprAsDouble(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<char_t>
{
    typedef char_t in_type;
    typedef char_t& out_type;

	static const MCExecValueType type_enum = kMCExecValueTypeChar;

	inline static void set(MCExecValue& self, char_t p_value)
    {
        self . type = type_enum;
        self . char_value = p_value;
    }

    inline static void release(char_t& self){}
	inline static char_t retain(char_t& self) { return self; }

    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, char_t& r_value)
    {
        return ctxt . EvalExprAsChar(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<MCPoint>
{
    typedef MCPoint in_type;
    typedef MCPoint& out_type;

	static const MCExecValueType type_enum = kMCExecValueTypePoint;

	inline static void set(MCExecValue& self, MCPoint p_value)
    {
        self . type = type_enum;
        self . point_value = p_value;
    }

    inline static void release(MCPoint& self){}
    inline static MCPoint retain(MCPoint& self) { return self; }

    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, MCPoint& r_value)
    {
        return ctxt . EvalExprAsPoint(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<MCColor>
{
    typedef MCColor in_type;
    typedef MCColor& out_type;

	static const MCExecValueType type_enum = kMCExecValueTypeColor;

	inline static void set(MCExecValue& self, MCColor p_value)
    {
        self . type = type_enum;
        self . color_value = p_value;
    }

    inline static void release(MCColor& self){}
	inline static MCColor retain(MCColor& self) { return self; }


    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, MCColor& r_value)
    {
        return ctxt . EvalExprAsColor(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<MCRectangle>
{
    typedef MCRectangle in_type;
    typedef MCRectangle& out_type;

	static const MCExecValueType type_enum = kMCExecValueTypeRectangle;

	inline static void set(MCExecValue& self, MCRectangle p_value)
    {
        self . type = type_enum;
        self . rectangle_value = p_value;
    }

    inline static void release(MCRectangle& self){}
	inline static MCRectangle retain(MCRectangle& self) { return self; }

    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, MCRectangle& r_value)
    {
        return ctxt . EvalExprAsRectangle(p_expr, p_error, r_value);
    }
};

template<> struct MCExecValueTraits<float>
{
    typedef float in_type;
    typedef float& out_type;

	static const MCExecValueType type_enum = kMCExecValueTypeFloat;

	inline static void set(MCExecValue& self, float p_value)
    {
        self . type = type_enum;
        self . float_value = p_value;
    }

    inline static void release(float& self){}
    inline static float retain(float& self) { return self; }


    inline static bool eval(MCExecContext &ctxt, MCExpression* p_expr, Exec_errors p_error, float& r_value)
    {
        double t_double;
        if (!ctxt . EvalExprAsDouble(p_expr, p_error, t_double))
            return false;
        r_value = (float)t_double;
        return true;
    }
};

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_TRAITS__
