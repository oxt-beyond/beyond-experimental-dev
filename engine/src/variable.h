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
   Seth Morrow (2026) and Stam Kapetanakis (2026); its Git history and
   CHANGELOG.md say what changed. */

#ifndef	__OXT_VARIABLE__
#define	__OXT_VARIABLE__

#ifndef __OXT_EXPRESSION__
#include "express.h"

#include <new>
#endif

#include "scriptdebugger.h"

// OXT-Beyond: whether the compile step gives common statements their fast
// paths, which reach the result today's code gives by a shorter road, and
// only while the guards they check as they run hold (cmdsm.cpp,
// exec-keywords.cpp, keywords.cpp, variable.cpp). True unless the
// environment variable OXT_FAST_PATHS is 0 when the engine starts, so that
// any script can be run both ways and the results compared.
extern bool OXTfastpaths;

// Turn the fast paths on or off, as the engine starts
void OXTFastPathsInitialize(void);

#define kOXTEncodedValueTypeUndefined 1
#define kOXTEncodedValueTypeEmpty 2
#define kOXTEncodedValueTypeString 3
#define kOXTEncodedValueTypeNumber 4
#define kOXTEncodedValueTypeLegacyArray 5
#define kOXTEncodedValueTypeArray 6

////////////////////////////////////////////////////////////////////////////////
//
// Frame storage
//
// Running a handler creates a variable and a container for each parameter, a
// variable for each local and a couple of small pointer arrays, and frees
// them all again when the handler returns. These blocks are small, come in a
// handful of sizes and are short-lived, so they are recycled through
// per-thread free lists instead of going to the system allocator every time.
//
// OXTFrameAllocate returns uninitialised storage of at least p_size bytes, or
// nil if memory has run out. OXTFrameDeallocate must be given the size that
// was asked for. A block may be freed on a different thread from the one that
// allocated it.

void *OXTFrameAllocate(size_t p_size);
void OXTFrameDeallocate(void *p_block, size_t p_size);

// Called on the engine's thread as it starts: with a tool that watches the
// memory (OXTMemoryIsWatched) no block is kept.
void OXTFrameInitialize(void);

////////////////////////////////////////////////////////////////////////////////

typedef enum
{
    kOXTVariableSetInto,
    kOXTVariableSetAfter,
    kOXTVariableSetBefore
} OXTVariableSettingStyle;

class OXTVariable
{
protected:
	OXTNewAutoNameRef name;
	OXTExecValue value;
	OXTVariable *next = nullptr;

	bool is_msg = false;
	bool is_env = false;
	bool is_global = false;

	// MW-2011-08-28: [[ SERVER ]] Some variables must only be computed when they
	//   are first requested - in particular $_POST and $_POST_RAW. To support this
	//   a variable can be marked as 'deferred' which causes a special varref to
	//   be constructed when a reference to the variable is parsed. This bit is
	//   unset as soon as the value has been computed once. If this bit is set then
	//   it means the variable is actually an instance of OXTDeferredVariable.
	bool is_deferred = false;

	// If set, this means that the variable has been parsed as an 'unquoted-
	// literal'. Such variables get cleared when referenced as an l-value.
	bool is_uql = false;

	// The correct way to create variables is with the static 'create' methods
	// which can catch a failure.
    OXTVariable() = default;
    
    // Returns true if the existing value of the variable is can become or remain
    // data when the operation is complete, without loss of information.
    bool can_become_data(OXTExecContext& ctxt, OXTSpan<OXTNameRef> p_path);

    // OXT-Beyond: the body of synchronize (below), for a variable that may
    // have something to bring up to date.
    void dosynchronize(OXTExecContext& ctxt, bool p_notify);
    
    // Modify the content of the variable - append or prepend (nested key).
    bool modify(OXTExecContext& ctxt, OXTValueRef p_value, OXTSpan<OXTNameRef> p_path, OXTVariableSettingStyle p_setting);
    // Modify the variable by appending/prepending the value given (nested key).
    bool modify_ctxt(OXTExecContext& ctxt, OXTExecValue p_value, OXTSpan<OXTNameRef> p_path, OXTVariableSettingStyle p_setting);
    
    bool modify(OXTExecContext& ctxt, OXTValueRef p_value, OXTVariableSettingStyle p_setting);
    bool modify_ctxt(OXTExecContext& ctxt, OXTExecValue p_value, OXTVariableSettingStyle p_setting);
    
    bool modify_string(OXTExecContext& ctxt, OXTStringRef p_value, OXTSpan<OXTNameRef> p_path, OXTVariableSettingStyle p_setting);
    // Modify the content of the variable - append or prepend (nested key). Target must already be data.
    bool modify_data(OXTExecContext& ctxt, OXTDataRef p_data, OXTSpan<OXTNameRef> p_path, OXTVariableSettingStyle p_setting);
public:
	
	// Destructor
	~OXTVariable(void);

    // Variables come and go with every handler call, so their storage is
    // taken from the frame allocator. (A deferred variable deleted through
    // an OXTVariable pointer hands back a block that is larger than the size
    // passed here, which the allocator copes with.)
    //
    // Windows debug builds define 'new' as a macro which adds the file and
    // line to every use of it (see sysdefs.h). It is set aside while the
    // allocation functions are declared, and the form it produces is
    // declared along with the ordinary one.
#ifdef _DEBUG_MEMORY
#pragma push_macro("new")
#undef new
    static void *operator new(size_t p_size, const std::nothrow_t&, const char *, int) noexcept
    {
        return OXTFrameAllocate(p_size);
    }
    static void operator delete(void *p_block, const std::nothrow_t&, const char *, int) noexcept
    {
        OXTFrameDeallocate(p_block, sizeof(OXTVariable));
    }
#endif
    static void *operator new(size_t p_size, const std::nothrow_t&) noexcept
    {
        return OXTFrameAllocate(p_size);
    }
    static void operator delete(void *p_block, size_t p_size) noexcept
    {
        OXTFrameDeallocate(p_block, p_size);
    }
    static void operator delete(void *p_block, const std::nothrow_t&) noexcept
    {
        OXTFrameDeallocate(p_block, sizeof(OXTVariable));
    }
#ifdef _DEBUG_MEMORY
#pragma pop_macro("new")
#endif

	/////////
    
    // SN-2014-04-11 [[ FasterVariables ]] Now able to handle prepending a string to a variable.
    // A style of setting allows us to set the variable or to modify it by appending/prepending
    // '::append' has been renamed '::modify' to take in consideration this new ability

	// Set the content of the variable (nested key) to the given value.
	bool setvalueref(OXTSpan<OXTNameRef> path, bool case_sensitive, OXTValueRef value);
	// Return the content of the variable (nested key). This does not copy the value.
	OXTValueRef getvalueref(OXTSpan<OXTNameRef> path, bool case_sensitive);
	// Make an immutable copy of the content of the variable (nested key).
	bool copyasvalueref(OXTSpan<OXTNameRef> path, bool case_sensitive, OXTValueRef& r_value);

    // Evaluate the contents of the variable (nested key) into the ep.
	// Evalue the contents of the variable (nested key) into r_value.
    bool eval(OXTExecContext& ctxt, OXTSpan<OXTNameRef> p_path, OXTValueRef &r_value);
    // Copy the contents of the valueref into the variable (nested key).
    bool set(OXTExecContext& ctxt, OXTValueRef p_value, OXTSpan<OXTNameRef> p_path, OXTVariableSettingStyle p_setting = kOXTVariableSetInto);
    // Remove the content (nested key) of the variable.
    bool remove(OXTExecContext& ctxt, OXTSpan<OXTNameRef> p_path);
    
    // Evaluate the contents of the variable (nested key) into the ep.
	// Evalue the contents of the variable (nested key) into r_value.
    bool eval_ctxt(OXTExecContext& ctxt, OXTSpan<OXTNameRef> p_path, OXTExecValue &r_value);
    // Give the exec value to the variable (nested key).
    bool give_value(OXTExecContext& ctxt, OXTExecValue p_value, OXTSpan<OXTNameRef> p_path, OXTVariableSettingStyle p_setting = kOXTVariableSetInto);
	
    bool setvalueref(OXTValueRef value);
	OXTValueRef getvalueref(void);
	bool copyasvalueref(OXTValueRef& r_value);
	// Return the content of the variable as an exec value. This does not copy the value.
	OXTExecValue getexecvalue(void);

    bool eval(OXTExecContext& ctxt, OXTValueRef& r_value);
    bool set(OXTExecContext& ctxt, OXTValueRef p_value, OXTVariableSettingStyle p_setting = kOXTVariableSetInto);
    
    // SN-2014-04-11 [[ FasterVariable ]]
    // Replace the content of the internal string according to the range given to avoid unnecessary copy
	bool replace(OXTExecContext& ctxt, OXTValueRef p_replacement, OXTRange p_range);
    bool replace(OXTExecContext& ctxt, OXTValueRef p_replacement, OXTRange p_range, OXTSpan<OXTNameRef> p_path);
    
    bool replace_string(OXTExecContext& ctxt, OXTStringRef p_replacement, OXTRange p_range, OXTSpan<OXTNameRef> p_path);
    bool replace_data(OXTExecContext& ctxt, OXTDataRef p_replacement, OXTRange p_range, OXTSpan<OXTNameRef> p_path);
    
    bool deleterange(OXTExecContext& ctxt, OXTRange p_range, OXTSpan<OXTNameRef> p_path);
    
    bool eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value);
    bool give_value(OXTExecContext& ctxt, OXTExecValue p_value, OXTVariableSettingStyle p_setting = kOXTVariableSetInto);
    
    bool remove(OXTExecContext& ctxt);
    
	// Converts the value to a (mutable) string.
    bool converttomutablestring(OXTExecContext& ctxt);
    bool converttomutabledata(OXTExecContext& ctxt);

    // Converts the value to a (mutable) array.
	bool converttomutablearray(void);

	/////////

	// Return whether the variable has been assigned a value. i.e. whether the
	// value is 'UNDEFINED'.
	Boolean isclear(void) const;
	
	// Returns True if the variable currently holds an array.
	Boolean isarray(void) const;

	// Returns True if the variable is currently empty. A variable is considered
	// empty if it has never been assigned a value, or is the empty string.
	Boolean isempty(void) const;

	// Returns true if the variable is (currently) a UQL.
	bool isuql(void) const;

	//

	// Set the current value to undefined. If 'dodel' is True then any buffer
	// should be freed also.
	// N.B. p_delete_buffer is currently used as a hint that the variable may
	//      go from being undefined to a copied string at some point in the
	//      near future.
	//
	void clear(Boolean p_delete_buffer = False);

	// OXT-Beyond: exchange the variable's value with x_value (one that holds
	// nothing leaves the variable clear). The caller then owns the value it
	// gets. Neither is copied, and the variable is the same one all along to
	// whatever points to it, as an external does to the result
	// (OXTExternalContextQuery): so a value can be set aside and put back
	// (redraw.cpp, OXTRedrawKeepResult).
	void exchangevalue(OXTExecValue& x_value);

	// Clear the variable's value but only if it is an unquoted literal (i.e. its
	// name is the same pointer as its string value).
	void clearuql(void);
	void doclearuql(void);

	//

	// Set the value of the variable to the string 's' - this does *not* copy
	// the value, so ownership remains with the caller.
	// If the string is empty, then the variable is set to the UNDEFINED state.
	//
	// NB: This should only be used for *constant* strings.
	//
	Exec_stat sets(const OXTString &s);

	// Copy the given string into the variable
	void copysvalue(const OXTString &s);

	// Set the value of the variable to the given real number.
	void setnvalue(real8 n);

	// Copy the given string into the variable by taking ownership of the buffer.
	// This is used in places where a potentially large string has been manipulated
	// transiently.
	void grab(char *p_buffer, uint4 p_length);

	// Apply any changes to the value to the 'special' part of the var.
	// i.e. if it is an environment variable or the msg variable
    // (ep is just used for local context vars)
    //
    // OXT-Beyond: the test that nearly every variable fails (neither an
    // environment variable nor the message box, and no variable watched) is
    // made here, where it costs a few instructions, rather than in the body,
    // whose frame cost about thirty on every write to every variable. The
    // body makes the same test and does the same work as before.
    void synchronize(OXTExecContext& ctxt, bool p_notify = false)
    {
        if (is_env || is_msg || (p_notify && OXTScriptDebugger::IsWatching()))
            dosynchronize(ctxt, p_notify);
    }

	void setnext(OXTVariable *n)
	{
		next = n;
	}

	OXTVariable *getnext()
	{
		return next;
	}

	//////////

	OXTNameRef getname(void)
	{
		return *name;
	}

	bool hasname(OXTNameRef other_name)
	{
		return OXTNameIsEqualToCaseless(*name, other_name);
	}

	//////////

	// Mark the variable as being the message box
	void setmsg(void) { is_msg = true; }

	// Mark the variable as being a unquoted literal
	void setuql(void) { is_uql = true; }

	// Returns true if the variable is deferred
	bool isdeferred(void) { return is_deferred; }
	
	// Returns true if the var doesn't need synching.
	bool isplain(void) { return !is_msg && !is_env; }

	// OXT-Beyond: for the compile step's fast paths (variable.h,
	// OXTfastpaths). If the variable holds a number, held as a double as
	// the engine holds every number it computes, set r_value to it and
	// return true; otherwise return false and leave r_value alone. It reads
	// what eval_ctxt would copy out of the variable in that case.
	bool fetchdouble(double& r_value) const
	{
		if (value . type != kOXTExecValueTypeDouble)
			return false;
		r_value = value . double_value;
		return true;
	}

	// OXT-Beyond: for the compiled tier (operator.h, OXTcompiledexpressions).
	// What the variable holds, as eval_ctxt copies it: getexecvalue's
	// value, defined here so that it costs no call, to be read where it is
	// and not kept.
	const OXTExecValue& peekexecvalue(void) const
	{
		return value;
	}

	// OXT-Beyond: for the same fast paths. Give a variable that holds a
	// number (fetchdouble returned true, and nothing has run since)
	// another number: what give_value does with one, without releasing the
	// old value, which a number does not need, and synchronized as
	// give_value synchronizes, so that a watcher hears of it the same way.
	void replacedouble(OXTExecContext& ctxt, double p_value)
	{
		OXTAssert(value . type == kOXTExecValueTypeDouble);
		value . double_value = p_value;
		synchronize(ctxt, true);
	}

	// Returns a new OXTVarref of the appropriate type for this var
	OXTVarref *newvarref(void);

	//////////

	// Look for a global variable with the given name. If no such variable
	// exists, nil is returned.
	static OXTVariable *lookupglobal(OXTNameRef name);
	static OXTVariable *lookupglobal_cstring(const char *name);

	// Ensure that a global variable with the given name exists. If the variable
	// does not exist it is created.
	/* CAN FAIL */ static bool ensureglobal(OXTNameRef name, OXTVariable*& r_var);

	/* CAN FAIL */ static bool createwithname(OXTNameRef name, OXTVariable*& r_var);
	// OXT-Beyond: a handler's local as OXTHandler::exec makes it: named, and
	//   holding p_init, or when p_init is nil its own name as an unquoted
	//   literal (createwithname, then setvalueref and setuql), in one step
	/* CAN FAIL */ static bool createwithinit(OXTNameRef name, OXTValueRef p_init, OXTVariable*& r_var);

    ///////////
    // Does what OXTVariableValue equivalent was doing
    bool encode(void *&r_buffer, uindex_t& r_size);
    bool decode(void *p_buffer, uindex_t p_size);
};

///////////////////////////////////////////////////////////////////////////////

class OXTContainer
{
public:
    enum
    {
        /* A short path length of 6 has been chosen as it means an OXTContainer
         * occupies 64 bytes on 64-bit and 48 bytes on 32-bit. */
        kShortPathLength = 6,
        
        /* The extension size to use for a long path, should be a power-of-two. */
        kLongPathSegmentLength = 8,
    };
    
    OXTContainer() = default;
    
    OXTContainer(OXTVariable *var) : m_path_length(0), m_variable(var) {}

    ~OXTContainer(void);

    // A container is created for each parameter of every handler call, so
    // single containers are taken from the frame allocator. (As for
    // OXTVariable, the 'new' macro of Windows debug builds is set aside.)
#ifdef _DEBUG_MEMORY
#pragma push_macro("new")
#undef new
    static void *operator new(size_t p_size, const std::nothrow_t&, const char *, int) noexcept
    {
        return OXTFrameAllocate(p_size);
    }
    static void operator delete(void *p_block, const std::nothrow_t&, const char *, int) noexcept
    {
        OXTFrameDeallocate(p_block, sizeof(OXTContainer));
    }
#endif
    static void *operator new(size_t p_size, const std::nothrow_t&) noexcept
    {
        return OXTFrameAllocate(p_size);
    }
    static void operator delete(void *p_block, size_t p_size) noexcept
    {
        OXTFrameDeallocate(p_block, p_size);
    }
    static void operator delete(void *p_block, const std::nothrow_t&) noexcept
    {
        OXTFrameDeallocate(p_block, sizeof(OXTContainer));
    }
#ifdef _DEBUG_MEMORY
#pragma pop_macro("new")
#endif

    // Create and destroy an array of p_count containers with storage from
    // the frame allocator, as needed to hold the containers which the
    // arguments of a handler call evaluate to. createarray returns nil if
    // the storage could not be allocated; destroyarray must be passed the
    // same count.
    static OXTContainer *createarray(uindex_t p_count);
    static void destroyarray(OXTContainer *p_containers, uindex_t p_count);

	//

    bool remove(OXTExecContext& ctxt);
    
    bool eval(OXTExecContext& ctxt, OXTValueRef& r_value);
    bool eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value);
    
    bool set(OXTExecContext& ctxt, OXTValueRef p_value, OXTVariableSettingStyle p_setting = kOXTVariableSetInto);
    bool give_value(OXTExecContext& ctxt, OXTExecValue p_value, OXTVariableSettingStyle p_setting = kOXTVariableSetInto);
    
	bool replace(OXTExecContext& ctxt, OXTValueRef p_replacement, OXTRange p_range);
	bool deleterange(OXTExecContext& ctxt, OXTRange p_range);

	bool clear(void);

	bool set_valueref(OXTValueRef value);
    OXTValueRef get_valueref(void);

    OXTSpan<OXTNameRef> getpath();

    // OXT-Beyond: for the compiled tier (operator.h, OXTcompiledexpressions).
    // Whether the container is its variable as a whole, getpath() empty.
    bool iswhole(void) const
    {
        return m_path_length == 0;
    }

    OXTVariable *getvar()
    {
        return m_variable;
    }
    
private:
    /* If m_path_length <= 6 then m_short_path contains the path, otherwise
     * m_long_path (a dynamically allocated vector) will contain it. */
    uindex_t m_path_length = 0;
    union
    {
        OXTNameRef m_short_path[kShortPathLength];
        struct
        {
            uindex_t m_long_path_capacity;
            OXTNameRef *m_long_path;
        };
    };
	OXTVariable *m_variable = nullptr;
    
    friend class OXTVarref;
    friend class OXTContainerBuilder;
};

///////////////////////////////////////////////////////////////////////////////

class OXTVarref : public OXTExpression
{
protected:
	OXTVariable *ref = nullptr;
	OXTHandler *handler = nullptr;
	union
	{
		OXTExpression *exp = nullptr;
		OXTExpression **exps;
	};
	uindex_t index = 0;
	uint8_t dimensions = 0;
	bool isparam = false;

	// MW-2008-10-28: [[ ParentScripts ]] This boolean flag is True if this
	//   varref refers to a script local.
	bool isscriptlocal = false;
	
	// MW-2012-03-15: [[ Bug ]] This boolean flag is true if this varref is
	//   a plain var and doesn't require synching.
	bool isplain = false;

public:
    OXTVarref(OXTVariable *var)
        : ref(var),
          isplain(ref->isplain())
    {}

	// MW-2008-10-28: [[ ParentScripts ]] A new constructor to handle the case
	//   of a script local.
    OXTVarref(OXTVariable *var, uindex_t i)
        : ref(var),
          index(i),
          isscriptlocal(true),
          isplain(true)
    {}

    OXTVarref(OXTHandler *hptr, uindex_t i, Boolean param)
        : handler(hptr),
          index(i),
          isparam(param),
          isplain(true)
    {}

    virtual ~OXTVarref();
    
    void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);
    virtual bool evalcontainer(OXTExecContext &ctxt, OXTContainer& r_container);

	virtual OXTVarref *getrootvarref(void);

	Boolean getisscriptlocal() { return isscriptlocal; };

    bool set(OXTExecContext& ctxt, OXTValueRef p_value, OXTVariableSettingStyle p_setting = kOXTVariableSetInto);
    bool give_value(OXTExecContext& ctxt, OXTExecValue p_value, OXTVariableSettingStyle p_setting = kOXTVariableSetInto);
    bool replace(OXTExecContext& ctxt, OXTValueRef p_replacement, OXTRange p_range);
    bool deleterange(OXTExecContext& ctxt, OXTRange p_range);
	Parse_stat parsearray(OXTScriptPoint &);
	Exec_stat sets(const OXTString &s);
	void clear();
	void clearuql();
    bool dofree(OXTExecContext& ctxt);
    
	bool getisplain(void) const { return isplain; }

	// OXT-Beyond: whether this varref names the whole of a local variable of
	// its handler: not a parameter, a script local, a global or an element
	// of an array (only the handler's own constructor above sets handler,
	// and parsearray sets dimensions). Such a varref always means the
	// variable handler -> getvar(index, False) returns, the one of the
	// handler's current call, which the compile step's fast paths read and
	// write directly (variable.h, OXTfastpaths).
	bool islocal(void) const
	{
		return handler != nullptr && !isparam && dimensions == 0;
	}
	// OXT-Beyond: whether it names an element, by keys that are worked out each time
	bool haskeys(void) const { return dimensions != 0; }

	// OXT-Beyond: for a container that evalcontainer has made and that is used again later:
	// the keys are the ones it has, and the variable is the one that the varref means now
	void refetch(OXTExecContext& ctxt, OXTContainer& x_container);

	OXTHandler *gethandler(void) const { return handler; }
	uindex_t getindex(void) const { return index; }
	
	// OXT-Beyond: the compiled tier (operator.cpp)
	virtual bool compile(OXTExpressionCompiler& p_compiler, bool p_truth);
	
private:
    OXTVariable *fetchvar(OXTExecContext& ctxt);
    OXTContainer *fetchcontainer(OXTExecContext& ctxt);
    
    // If this varref stands for the whole of an ordinary variable - it has no
    // array keys, is not a parameter and is not a deferred variable which has
    // still to be computed - return that variable, so that it can be read or
    // written without building a container. Otherwise return nil.
    OXTVariable *fetchwholevar(OXTExecContext& ctxt);
    
    bool resolve(OXTExecContext& ctxt, OXTContainer& r_container);

    OXTSpan<OXTNameRef> getpath(OXTExecContext& ctxt);
};

///////////////////////////////////////////////////////////////////////////////

// This callback is invoked by a deferred variable when its value is needed.
typedef bool (*OXTDeferredVariableComputeCallback)(void *context, OXTVariable *variable);

class OXTDeferredVariable: public OXTVariable
{
protected:
	OXTDeferredVariableComputeCallback m_callback;
	void *m_context;

public:
	static bool createwithname(OXTNameRef p_name, OXTDeferredVariableComputeCallback callback, void *context, OXTVariable*& r_var);

    bool compute(void);
};

// A 'deferred' varref works identically to a normal varref except that it
// ensures that the value of the target variable has been computed before
// evaluation.
class OXTDeferredVarref: public OXTVarref
{
public:
	OXTDeferredVarref(OXTVariable *var)
		: OXTVarref(var)
	{
	}

	// Override all methods that require the value of the variable. These
	// just ensure 'compute' is called on the OXTDeferredVar before the
	// super-class methods with the same name are invoked.
    virtual void eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value);
    virtual bool evalcontainer(OXTExecContext& ctxt, OXTContainer& r_container);

    // OXT-Beyond: never compiled (operator.cpp), as reading the variable
    // can compute it
    virtual bool compile(OXTExpressionCompiler& p_compiler, bool p_truth)
    {
        return false;
    }
};

////////////////////////////////////////////////////////////////////////////////

// The global variables of scripts (variable.cpp). There is one from when a script first
// names it (OXTVariable::ensureglobal) until the engine ends, so a pointer to it stays good.
//
// All of it is on the thread that scripts run on.

// (an engine can start in a process that had one before)
void OXTGlobalVariablesInitialize(void);
void OXTGlobalVariablesFinalize(void);

// Makes "msg" and "each", which every script has without a declaration
bool OXTGlobalVariablesOpen(void);

// The one that came last, or nil. Its getnext() is the one that came before it
OXTVariable *OXTGlobalVariablesGetNewest(void);

// Takes in one that the engine has made itself, such as the $_GET of a server's script
void OXTGlobalVariablesAdd(OXTVariable *p_variable);

// Deletes those that came after p_variable, which nothing may use then: for a script that
// is read once more (OXTNewSyntaxRetry)
void OXTGlobalVariablesDeleteNewerThan(OXTVariable *p_variable);

// "msg", the text of the message box
OXTVariable *OXTGlobalVariablesGetMessageBox(void);
// "each", which has the item that the expression of a sort or a filter is worked out for
OXTVariable *OXTGlobalVariablesGetEach(void);

////////////////////////////////////////////////////////////////////////////////

#endif
