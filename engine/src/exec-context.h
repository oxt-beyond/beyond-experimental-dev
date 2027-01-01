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

#ifndef __OXT_EXEC_CONTEXT__
#define __OXT_EXEC_CONTEXT__

// What each run of a handler has for itself: which object and handler run, the
// delimiters and formats that the script has set, and how the last statement
// ended. Every function of the script language gets one.

#include "objecthandle.h"
#include "parsedef.h"
#include "exec-types.h"
#include "exec-value.h"
#include "callstack.h"

#include <vector>

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: marks a function that is done before or after a handler runs
// that a script calls. The compiler may not make it part of the function that
// calls it, so its variables are not on the stack while the handler runs. A
// handler that calls itself has the engine's functions on the stack once for
// each call, and the recursionLimit is measured in bytes of it: the less they
// take, the deeper handlers can call each other
// (recursion-depth.livecodescript).
#define OXT_NOT_DURING_CALLS ATTRIBUTE_NOINLINE

// OXT-Beyond: and the other way round, before a statement: what it calls is on
// the stack while a handler runs, so it is to be a part of the function that
// the statement is in, as one function takes less than two. Visual C++ makes up
// its mind about that anew in each version and for each C++ standard, and C++17
// left the condition of an if out. The other compilers do as they did.
#ifdef _MSC_VER
#  define OXT_PART_OF_CALLS [[msvc::forceinline_calls]]
#else
#  define OXT_PART_OF_CALLS
#endif

////////////////////////////////////////////////////////////////////////////////

class OXTExecContext
{
public:
    OXTExecContext()
    {
        memset(static_cast<void *>(this), 0, sizeof(OXTExecContext));
        m_itemdel = OXTValueRetain(kOXTCommaString);
        m_columndel = OXTValueRetain(kOXTTabString);
        m_rowdel = OXTValueRetain(kOXTLineEndString);
        m_linedel = OXTValueRetain(kOXTLineEndString);
        m_nffw = 8;
        m_nftrailing = 6;
        m_cutoff = 35;
        m_stat = ES_NORMAL;
        m_string_options = kOXTStringOptionCompareCaseless;
    }

	
    OXTExecContext(const OXTExecContext& p_ctxt)
        : m_stat(ES_NORMAL)
	{
        *this = p_ctxt; // (the delimiters are counted below)
        OXTValueRetain(p_ctxt . m_itemdel);
        OXTValueRetain(p_ctxt . m_linedel);
        OXTValueRetain(p_ctxt . m_rowdel);
        OXTValueRetain(p_ctxt . m_columndel);
	}

    OXTExecContext(OXTObject *object, OXTHandlerlist *hlist, OXTHandler *handler)
    {
        memset(static_cast<void *>(this), 0, sizeof(OXTExecContext));
        m_object . object = object;
        m_object . part_id = 0;
        m_hlist = hlist;
        m_curhandler = handler;
        m_itemdel = OXTValueRetain(kOXTCommaString);
        m_columndel = OXTValueRetain(kOXTTabString);
        m_rowdel = OXTValueRetain(kOXTLineEndString);
        m_linedel = OXTValueRetain(kOXTLineEndString);
        m_nffw = 8;
        m_nftrailing = 6;
        m_cutoff = 35;
        m_stat = ES_NORMAL;
        m_string_options = kOXTStringOptionCompareCaseless;
    }

    ~OXTExecContext()
    {
        OXTValueRelease(m_itemdel);
        OXTValueRelease(m_linedel);
        OXTValueRelease(m_rowdel);
        OXTValueRelease(m_columndel);
    }
    
	//////////

	
	Exec_stat GetExecStat(void)
	{
		return static_cast<Exec_stat>(m_stat);
	}

    void SetExecStat(Exec_stat p_stat)
    {
        m_stat = static_cast<uint8_t>(p_stat);
    }
    
	///////////

	bool HasError(void)
	{
        return (m_stat == ES_ERROR || m_stat == ES_NOT_FOUND || m_stat == ES_NOT_HANDLED);
	}

	void Throw(void)
	{
		m_stat = ES_ERROR;
	}
	
	void IgnoreLastError()
	{
		m_stat = ES_NORMAL;
	}

    void SetIsReturnHandler()
    {
        m_stat = ES_RETURN_HANDLER;
    }

	Exec_stat Catch(uint2 line, uint2 pos);

	void LegacyThrow(Exec_errors error, OXTValueRef hint = nil);
	void LegacyThrow(Exec_errors error, uint32_t hint);
	void UserThrow(OXTStringRef string);

	// OXT-Beyond: whether an object that a command has found is still there now
	// that the command has its other values, too. Any of these can come from a
	// function, which can delete the object ("move button 1 to nextPlace()").
	// There is nothing to do the command to then, and p_error is thrown, as if
	// the object had not been found. (A handle to no object at all is that of a
	// command that does without one.)
	bool EnsureObjectIsThere(const OXTObjectHandle& p_object, Exec_errors p_error)
	{
		if (!p_object . IsBound() || p_object . IsValid())
			return true;
		
		LegacyThrow(p_error);
		return false;
	}
	bool EnsureObjectsAreThere(const std::vector<OXTObjectHandle>& p_objects, Exec_errors p_error);

	void Unimplemented(void)
	{
		abort();
	}
    
	//////////

	bool GetCaseSensitive(void) const
	{
        return (m_string_options & kOXTStringOptionFoldBit) == 0;
	}
    
    bool GetFormSensitive(void) const
    {
        return (m_string_options & kOXTStringOptionNormalizeBit) == 0;
    }
    
    OXTStringOptions GetStringComparisonType() const
    {
        return m_string_options;
    }

	bool GetConvertOctals(void) const
	{
        return m_convertoctals == True;
	}

	bool GetWholeMatches(void) const
	{
        return m_wholematches == True;
	}

	bool GetUseUnicode(void) const
	{
        return m_useunicode == True;
	}

	bool GetUseSystemDate(void) const
	{
        return m_usesystemdate == True;
	}

    // OXT-Beyond: the handler-local sequencesAsLists: whether an array
    // marked as a sequence ("as a sequence", a List from LCB) goes into
    // LCB as a List, at any depth (OXTExtensionTryToConvertFromScriptType)
    bool GetSequencesAsLists(void) const
    {
        return m_sequencesaslists;
    }

	OXTStringRef GetLineDelimiter(void) const
	{
        return m_linedel;
	}

	OXTStringRef GetItemDelimiter(void) const
	{
        return m_itemdel;
	}

	OXTStringRef GetColumnDelimiter(void) const
	{
        return m_columndel;
	}

	OXTStringRef GetRowDelimiter(void) const
	{
        return m_rowdel;
	}

	uint2 GetCutOff(void) const
	{
        return m_cutoff;
	}

	uinteger_t GetNumberFormatWidth() const
	{
        return m_nffw;
	}
	
	uinteger_t GetNumberFormatTrailing() const
	{
        return m_nftrailing;
	}
	
	uinteger_t GetNumberFormatForce() const
	{
        return m_nfforce;
	}
	
	//////////

	void SetNumberFormat(uint2 p_fw, uint2 p_trailing, uint2 p_force)
    {
        m_nffw = p_fw;
        m_nftrailing = p_trailing;
        m_nfforce = p_force;
    }

	void SetCaseSensitive(bool p_value)
	{
        if (p_value)
            m_string_options &= ~(unsigned)kOXTStringOptionFoldBit;
        else
            m_string_options |= kOXTStringOptionFoldBit;
	}
    
    void SetFormSensitive(bool p_value)
    {
        if (p_value)
            m_string_options &= ~(unsigned)kOXTStringOptionNormalizeBit;
        else
            m_string_options |= kOXTStringOptionNormalizeBit;
    }

	void SetConvertOctals(bool p_value)
	{
        m_convertoctals = p_value;
	}
	
	void SetWholeMatches(bool p_value)
	{
        m_wholematches = p_value;
	}
	
	void SetUseUnicode(bool p_value)
	{
        m_useunicode = p_value;
	}

	void SetUseSystemDate(bool p_value)
	{
        m_usesystemdate = p_value;
	}

    void SetSequencesAsLists(bool p_value)
    {
        m_sequencesaslists = p_value;
    }

	void SetCutOff(uint2 p_value)
	{
        m_cutoff = p_value;
	}

	void SetLineDelimiter(OXTStringRef p_value)
	{
        OXTValueAssign(m_linedel, p_value);
	}

	void SetItemDelimiter(OXTStringRef p_value)
	{
        OXTValueAssign(m_itemdel, p_value);
	}

	void SetColumnDelimiter(OXTStringRef p_value)
	{
        OXTValueAssign(m_columndel, p_value);
	}

	void SetRowDelimiter(OXTStringRef p_value)
	{
        OXTValueAssign(m_rowdel, p_value);
    }

    //////////
	
	// Convert the given valueref to a string. If the type is not convertable
	// to a string, the empty string is returned.
	// This method should be used in cases where a string is required and
	// we want to silently convert non-stringables to empty.
	bool ForceToString(OXTValueRef value, OXTStringRef& r_string);

	// These attempt to convert the value as specified, returning 'true' if successeful.
	// These will raise an appropriate error if the conversion fails and
	// strict mode is on. If strict mode is off (the default) then default
	// values will be returned for things that can't be converted.
	//   (boolean - false, string - empty, number/integer/real - 0, array -
	//    empty array).
	bool ConvertToBoolean(OXTValueRef value, OXTBooleanRef& r_boolean);
	bool ConvertToString(OXTValueRef value, OXTStringRef& r_string);
    bool ConvertToData(OXTValueRef p_value, OXTDataRef& r_data);
    bool ConvertToName(OXTValueRef p_value, OXTNameRef& r_data);
	bool ConvertToNumber(OXTValueRef value, OXTNumberRef& r_number);
    // SN-2014-12-03: [[ Bug 14147 ]] Some conversions to an array might not accept a string
	bool ConvertToArray(OXTValueRef value, OXTArrayRef& r_array, bool p_strict = false);
    
    bool ConvertToBool(OXTValueRef value, bool& r_bool);
	bool ConvertToInteger(OXTValueRef value, integer_t& r_integer);
	bool ConvertToUnsignedInteger(OXTValueRef value, uinteger_t& r_integer);
	bool ConvertToReal(OXTValueRef value, real64_t& r_real);
	bool ConvertToChar(OXTValueRef value, char_t& r_real);
	bool ConvertToLegacyPoint(OXTValueRef value, OXTPoint& r_point);
	bool ConvertToLegacyRectangle(OXTValueRef value, OXTRectangle& r_rectangle);
	bool ConvertToLegacyColor(OXTValueRef value, OXTColor& r_color);
    
    bool ConvertToMutableString(OXTValueRef p_value, OXTStringRef &r_string);
    bool ConvertToNumberOrArray(OXTExecValue &x_value);
    
	// These attempt to convert the given value as specified. If conversion
	// was successful then 'r_converted' is set to true, else 'false'. If
	// an error occurs (such as out-of-memory), false is returned.
	bool TryToConvertToBoolean(OXTValueRef value, bool& r_converted, OXTBooleanRef& r_boolean);
	bool TryToConvertToString(OXTValueRef value, bool& r_converted, OXTStringRef& r_string);
	bool TryToConvertToNumber(OXTValueRef value, bool& r_converted, OXTNumberRef& r_number);
	bool TryToConvertToInteger(OXTValueRef value, bool& r_converted, integer_t& r_integer);
	bool TryToConvertToUnsignedInteger(OXTValueRef value, bool& r_converted, uinteger_t& r_integer);
	bool TryToConvertToReal(OXTValueRef value, bool& r_converted, real64_t& r_real);
	bool TryToConvertToArray(OXTValueRef value, bool& r_converted, OXTArrayRef& r_array);
	bool TryToConvertToLegacyPoint(OXTValueRef value, bool& r_converted, OXTPoint& r_point);
	bool TryToConvertToLegacyRectangle(OXTValueRef value, bool& r_converted, OXTRectangle& r_rectangle);
	bool TryToConvertToLegacyColor(OXTValueRef value, bool& r_converted, OXTColor& r_color);

	//////////
	
	bool CopyElementAsBoolean(OXTArrayRef, OXTNameRef key, bool case_sensitive, OXTBooleanRef &r_boolean);
	bool CopyElementAsString(OXTArrayRef, OXTNameRef key, bool case_sensitive, OXTStringRef &r_string);
	bool CopyElementAsInteger(OXTArrayRef, OXTNameRef key, bool case_sensitive, integer_t &r_integer);
	bool CopyElementAsUnsignedInteger(OXTArrayRef, OXTNameRef key, bool case_sensitive, uinteger_t &r_integer);
	
	bool CopyElementAsStringArray(OXTArrayRef, OXTNameRef key, bool case_sensitive, OXTArrayRef &r_string_array);
	bool CopyElementAsFilepath(OXTArrayRef, OXTNameRef key, bool case_sensitive, OXTStringRef &r_path);
	bool CopyElementAsFilepathArray(OXTArrayRef, OXTNameRef key, bool case_sensitive, OXTArrayRef &r_path_array);
	
	bool CopyElementAsEnum(OXTArrayRef, OXTNameRef key, bool case_sensitive, OXTExecEnumTypeInfo *enum_type_info, intenum_t &r_intenum);

	//////////
	
	bool CopyOptElementAsBoolean(OXTArrayRef, OXTNameRef key, bool case_sensitive, OXTBooleanRef &r_boolean);
	bool CopyOptElementAsString(OXTArrayRef, OXTNameRef key, bool case_sensitive, OXTStringRef &r_string);
	bool CopyOptElementAsFilepath(OXTArrayRef, OXTNameRef key, bool case_sensitive, OXTStringRef &r_path);
	bool CopyOptElementAsFilepathArray(OXTArrayRef, OXTNameRef key, bool case_sensitive, OXTArrayRef &r_path_array);
	bool CopyOptElementAsArray(OXTArrayRef p_array, OXTNameRef p_key, bool p_case_sensitive, OXTArrayRef &r_array);
	
	//////////
	
	bool FormatBool(bool p_bool, OXTStringRef& r_output);
	bool FormatReal(real64_t p_real, OXTStringRef& r_output);
	bool FormatUnsignedInteger(uinteger_t p_integer, OXTStringRef& r_output);
	bool FormatInteger(integer_t p_integer, OXTStringRef& r_output);
	bool FormatLegacyPoint(OXTPoint value, OXTStringRef& r_value);
	bool FormatLegacyRectangle(OXTRectangle value, OXTStringRef& r_value);
	bool FormatLegacyColor(OXTColor value, OXTStringRef& r_value);

	
	//////////

	// This method evaluates the given expression returning the result in 'result'.
	// If an error is raised during the course of evaluation, 'false' is returned.
	// Note: This method throws any errors that occur.
	bool EvaluateExpression(OXTExpression *expr, Exec_errors p_error, OXTExecValue& r_result);
    
    // These methods try to evaluate / set, as many times as the debug context dictates,
    // only throwing an error if they ultimately fail.
    bool TryToEvaluateExpression(OXTExpression *p_expr, uint2 line, uint2 pos, Exec_errors p_error, OXTValueRef& r_result);
    bool TryToEvaluateExpressionAsDouble(OXTExpression *p_expr, uint2 line, uint2 pos, Exec_errors p_error, double& r_result);
    bool TryToEvaluateParameter(OXTParameter *p_param, uint2 line, uint2 pos, Exec_errors p_error, OXTExecValue& r_result);
    bool TryToEvaluateExpressionAsNonStrictBool(OXTExpression * p_expr, uint2 line, uint2 pos, Exec_errors p_error, bool& r_result);
    bool TryToSetVariable(OXTVarref *p_var, uint2 line, uint2 pos, Exec_errors p_error, OXTExecValue p_value);
    
	//////////
	
	// Note: This method throws any errors that occur.
	bool EnsurePrintingIsAllowed(void);
	bool EnsureDiskAccessIsAllowed(void);
	bool EnsureProcessIsAllowed(void);
	bool EnsureNetworkAccessIsAllowed(void);
	bool EnsurePrivacyIsAllowed(void);

	//////////
	
    OXTVarref *GetIt() const;
	void SetItToEmpty(void);
	void SetItToValue(OXTValueRef p_value);
    
    // Assign the given ExecValue to it, the 'it' variable takes ownership.
	void GiveValueToIt(/* take */ OXTExecValue& p_value);
	
	//////////    

    // MW-2011-06-22: [[ SERVER ]] Provides augmented functionality for finding
    //   variables if there is no handler (i.e. global server scope).
    Parse_stat FindVar(OXTNameRef p_name, OXTVarref** r_var);

    //////////

    OXTHandler *GetHandler(void) const
    {
        return m_curhandler;
    }
	
	void SetHandler(OXTHandler *p_handler)
	{
        m_curhandler = p_handler;
	}
	
    OXTHandlerlist *GetHandlerList() const
	{
        return m_hlist;
	}
	
	void SetHandlerList(OXTHandlerlist *p_list)
	{
        m_hlist = p_list;
	}
    
    OXTObject *GetObject(void) const
	{
        return m_object . object;
	}

	// OXT-Beyond: whether the object whose script runs is in a stack whose
	//   hyperTalkCompatible is true
	bool IsHyperTalkCompatible(void) const;

    OXTObjectPtr GetObjectPtr(void) const
    {
        return m_object;
    }
    
    void SetObject(OXTObject *p_object)
    {
        m_object . object = p_object;
        m_object . part_id = 0;
    }
    
	void SetObjectPtr(OXTObjectPtr p_object)
	{
        m_object = p_object;
    }

    uint2 GetLine() const
    {
        return m_line;
    }

    void SetLine(uint2 p_line)
    {
        m_line = p_line;
    }
    
    uint2 GetPos() const
    {
        return m_pos;
    }
    
    void SetPos(uint2 p_pos)
    {
        m_pos = p_pos;
    }
    
    void SetLineAndPos(uint2 p_line, uint2 p_pos)
    {
        m_line = p_line;
        m_pos = p_pos;
    }
    
	void SetParentScript(OXTParentScriptUse *p_parentscript, OXTObject *p_parentscript_object)
	{
        m_parentscript = p_parentscript;
        m_parentscript_object = p_parentscript_object;
	}

    OXTParentScriptUse *GetParentScript(void) const
	{
        return m_parentscript;
	}

    // OXT-Beyond: the object whose script runs, in parentScript context. (The use may
    //   have lost it since the handler began: its stack has another name now)
    OXTObject *GetParentScriptObject(void) const
	{
        return m_parentscript_object;
	}
    
    // OXT-Beyond: the object whose handler has called what runs now. For a command
    //   of the engine that is the one whose script has it, and for a handler the
    //   one that has called it. If the engine has called the handler, it is the
    //   handler's own. (It was GetObjectHandle, and the engine ended in the last case)
    OXTObjectHandle GetHandleOfCaller(void) const;
	void SetTheResultToEmpty(void);
	void SetTheResultToValue(OXTValueRef p_value);
	void SetTheResultToStaticCString(const char *p_cstring);
    void SetTheResultToNumber(real64_t p_value);
    void SetTheResultToCString(const char *p_string);
    void SetTheResultToBool(bool p_bool);
    
    void SetTheReturnValue(OXTValueRef p_value);
    void SetTheReturnError(OXTValueRef p_value);

    // SN-2015-06-03: [[ Bug 11277 ]] Refactor OXTExecPoint update
    void deletestatements(OXTStatement* p_statements);
    // OXT-Beyond: p_text is true for text that is worked out only if it
    //   compiles, and is left as text otherwise (a merge template's [[...]]
    //   and <?...?>, a parameter of send given as text): a "[" or "{" there
    //   begins no literal array, so that such text is left as it was
    void eval_ctxt(OXTExecContext &ctxt, OXTStringRef p_expression, OXTExecValue &r_value, bool p_text = false);
    void eval(OXTExecContext &ctxt, OXTStringRef p_expression, OXTValueRef &r_value, bool p_text = false);
    void doscript(OXTExecContext &ctxt, OXTStringRef p_script, uinteger_t p_line, uinteger_t p_pos, bool p_text = false);
    
	//////////
	
	bool EvalExprAsValueRef(OXTExpression *expr, Exec_errors error, OXTValueRef& r_value);
	bool EvalOptionalExprAsValueRef(OXTExpression *expr, OXTValueRef default_value, Exec_errors error, OXTValueRef& r_value);
	
    bool EvalExprAsBooleanRef(OXTExpression *expr, Exec_errors error, OXTBooleanRef& r_value);
    
    bool EvalExprAsStringRef(OXTExpression *expr, Exec_errors error, OXTStringRef& r_value);
    bool EvalOptionalExprAsStringRef(OXTExpression *expr, OXTStringRef default_value, Exec_errors error, OXTStringRef& r_value);
    bool EvalOptionalExprAsNullableStringRef(OXTExpression *p_expr, Exec_errors p_error, OXTStringRef& r_value);
    bool EvalExprAsMutableStringRef(OXTExpression *p_expr, Exec_errors p_error, OXTStringRef& r_mutable_string);
    
    bool EvalExprAsNameRef(OXTExpression *expr, Exec_errors error, OXTNameRef& r_value);
	bool EvalOptionalExprAsNameRef(OXTExpression *expr, OXTNameRef default_value, Exec_errors error, OXTNameRef& r_value);
    bool EvalOptionalExprAsNullableNameRef(OXTExpression *p_expr, Exec_errors p_error, OXTNameRef& r_value);
    
    bool EvalExprAsDataRef(OXTExpression *expr, Exec_errors error, OXTDataRef& r_value);
    
    bool EvalExprAsArrayRef(OXTExpression *expr, Exec_errors error, OXTArrayRef& r_value);
	bool EvalOptionalExprAsArrayRef(OXTExpression *expr, OXTArrayRef default_value, Exec_errors error, OXTArrayRef& r_value);
    bool EvalOptionalExprAsNullableArrayRef(OXTExpression *p_expr, Exec_errors p_error, OXTArrayRef& r_value);
    
    bool EvalExprAsNumberRef(OXTExpression *expr, Exec_errors error, OXTNumberRef& r_value);
    
	bool EvalExprAsUInt(OXTExpression *expr, Exec_errors error, uinteger_t& r_uint);
	bool EvalOptionalExprAsUInt(OXTExpression *expr, uinteger_t default_value, Exec_errors error, uinteger_t& r_uint);
    
    bool EvalExprAsInt(OXTExpression *expr, Exec_errors error, integer_t& r_int);
	bool EvalOptionalExprAsInt(OXTExpression *expr, integer_t default_value, Exec_errors error, integer_t& r_int);
    
    bool EvalExprAsBool(OXTExpression *expr, Exec_errors error, bool& r_bool);
	
    bool EvalExprAsNonStrictBool(OXTExpression *expr, Exec_errors error, bool& r_bool);
    
    bool EvalExprAsDouble(OXTExpression *expr, Exec_errors error, double& r_double);
	bool EvalOptionalExprAsDouble(OXTExpression *expr, double default_value, Exec_errors error, double& r_double);
    
    bool EvalExprAsChar(OXTExpression *expr, Exec_errors error, char_t& r_char);
    
    bool EvalExprAsPoint(OXTExpression *expr, Exec_errors error, OXTPoint& r_point);
    bool EvalOptionalExprAsPoint(OXTExpression *expr, OXTPoint *default_value, Exec_errors error, OXTPoint *&r_point);
    
    bool EvalExprAsColor(OXTExpression *expr, Exec_errors error, OXTColor& r_color);
	
	bool EvalExprAsRectangle(OXTExpression *expr, Exec_errors error, OXTRectangle& r_rectangle);
    bool EvalOptionalExprAsRectangle(OXTExpression *expr, OXTRectangle *default_value, Exec_errors error, OXTRectangle *&r_rectangle);
    
	void TryToEvalExprAsArrayRef(OXTExpression *p_expr, Exec_errors p_error, OXTArrayRef& r_value);
    void TryToEvalOptionalExprAsColor(OXTExpression *p_expr, OXTColor *p_default, Exec_errors p_error, OXTColor *&r_value);
    
    bool EvalExprAsStrictUInt(OXTExpression *p_expr, Exec_errors p_error, uinteger_t& r_value);
    
    bool EvalExprAsStrictInt(OXTExpression *p_expr, Exec_errors p_error, integer_t& r_value);
    
private:
	// Only for the constructor that copies one, which counts the delimiters itself
	OXTExecContext& operator=(const OXTExecContext&) = default;

	// The small ones are kept small, and stand together: the engine's stack has a context
	// for each handler that runs (OXT_NOT_DURING_CALLS, above).

	// (an Exec_stat)
	uint8_t m_stat;

    bool m_convertoctals : 1;
    bool m_wholematches : 1;
    bool m_usesystemdate : 1;
    bool m_useunicode : 1;
    // OXT-Beyond: false, as every handler starts (the constructors clear
    // the context)
    bool m_sequencesaslists : 1;

    OXTObjectPtr m_object;

    // MW-2009-01-30: [[ Inherited parentScripts ]]
    // We store a reference to the parentScript use which is the current context
    // so we can retrieve the correct script locals. If this is NULL, then we
    // are not in parentScript context.
    OXTParentScriptUse *m_parentscript;
    OXTObject *m_parentscript_object;

    OXTHandlerlist *m_hlist;
    OXTHandler *m_curhandler;
    
    OXTStringRef m_itemdel;
    OXTStringRef m_columndel;
    OXTStringRef m_linedel;
    OXTStringRef m_rowdel;
    
    uint2 m_nffw;
    uint2 m_nftrailing;
    uint2 m_nfforce;
    uint2 m_cutoff;
    uint2 m_line;
    uint2 m_pos;
    
    OXTStringOptions m_string_options;
};

// OXT-Beyond: Whether there is no room on the stack to go on to one more thing in a thing (an
//   array in an array, an expression in parentheses in another). Then the error is thrown too.
bool OXTExecIsTooDeep(OXTExecContext& ctxt, void *p_here);
OXT_CALL_STACK_MARKED bool OXTExecIsTooDeep(OXTExecContext& ctxt)
{
	OXTCallStackMark t_here;
	return OXTExecIsTooDeep(ctxt, &t_here);
}

// The same for a value that is worked out for another one: an operand, a parameter, an index.
// That can take more of the stack than it took to read it, and it is so frequent that it has to
// cost next to nothing. So p_here is what the caller has on the stack anyway, and nothing is
// asked in a page, where it costs more: what needs it there has OXTExecIsTooDeepInAPage.
inline bool OXTExecIsTooDeepForAValue(OXTExecContext& ctxt, void *p_here)
{
#if defined(__EMSCRIPTEN__)
	return false;
#else
	return OXTCallStackIsNearlyFull(p_here) && OXTExecIsTooDeep(ctxt, p_here);
#endif
}

// An element in an index, or a call in a parameter, in a page
#if defined(__EMSCRIPTEN__)
OXT_CALL_STACK_MARKED bool OXTExecIsTooDeepInAPage(OXTExecContext& ctxt)
{
	OXTCallStackMark t_here;
	return OXTExecIsTooDeep(ctxt, &t_here);
}
#else
inline bool OXTExecIsTooDeepInAPage(OXTExecContext& ctxt)
{
	return false;
}
#endif

////////////////////////////////////////////////////////////////////////////////

#endif // __OXT_EXEC_CONTEXT__
