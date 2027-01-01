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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"


#include "exec.h"
#include "scriptcontexts.h"
#include "param.h"
#include "field.h"
#include "card.h"
#include "stack.h"
#include "image.h"
#include "handler.h"
#include "license.h"
#include "util.h"
#include "oxterror.h"
#include "osspec.h"
#include "globals.h"
#include "currentstacks.h"
#include "callstack.h"
#include "interface-settings.h"
#include "securemode.h"

#include "scriptpt.h"
#include "chunk.h"

#include "dispatch.h"

#include "graphics_util.h"

#include "external.h"

////////////////////////////////////////////////////////////////////////////////

#define XCOMMAND "C"
#define XFUNCTION "F"
#define XNONE ""
#define xresSucc 0
#define xresFail 1
#define xresNotImp 2
#define xresAbort 3

// IM-2014-03-06: [[ revBrowserCEF ]] Add revision number to v0 external interface
// SN-2014-07-08: [[ UnicodeExternalsV0 ]] Bump revision number after unicode update
// AL-2015-02-06: [[ SB Inclusions ]] Increment revision number of v0 external interface
// SN-2015-03-12: [[ Bug 14413 ]] Increment revision number, for the addition of
//  UTF-8 <-> native string functions.
// MW-2017-02-14: [[ SysLibrary ]] Increment revision number to V5 for
//  copy_native_path_of_module
#define EXTERNAL_INTERFACE_VERSION 5

typedef struct _Xternal
{
	char *name;
	char *type;
	Atom atom;
	void (*call)(char *args[], int nargs, char **retval, Bool *pass, Bool *err);
	void (*abort)();
} Xternal;

struct OXTstring
{
	const char *sptr;
    int length;
};

struct OXTarray
{
	unsigned int nelements;
	OXTstring *strings;
	char **keys;
};

////////////////////////////////////////////////////////////////////////////////
// New struct allowing to allocate memory when it's needed, and which ensures
// the memory is then free'd properly.

struct OXTExternalAllocPool
{
    unsigned int size;
    char **strings;

    OXTExternalAllocPool()
    {
        size = 0;
        strings = nil;
    }
};

void OXTExternalDeallocatePool(OXTExternalAllocPool *p_pool)
{
    for (unsigned int i = 0; i < p_pool -> size; ++i)
        OXTMemoryDeleteArray(p_pool -> strings[i]);

    OXTMemoryDeleteArray(p_pool -> strings);

    delete p_pool;
    p_pool = nil;
}

bool OXTExternalAddAllocatedString(OXTExternalAllocPool *p_pool, char* p_string)
{
    if (!OXTMemoryResizeArray(p_pool -> size + 1, p_pool -> strings, p_pool -> size))
        return false;

    p_pool -> strings[p_pool -> size - 1] = p_string;
    return true;
}

////////////////////////////////////////////////////////////////////////////////

typedef char *(*XCB)(const char *arg1, const char *arg2, const char *arg3, int *retval);
typedef int (*SECURITYHANDLER)(const char *);
typedef void (*DELETER)(void *data);
typedef void (*GETXTABLE)(XCB *, DELETER, const char **, Xternal **, DELETER *);
typedef void (*CONFIGURESECURITY)(SECURITYHANDLER *handlers);
typedef void (*SHUTDOWNXTABLE)(void);

// IM-2014-03-06: [[ revBrowserCEF ]] define setVersion function signature
typedef void (*SETEXTERNALINTERFACEVERSION)(unsigned int version);

extern XCB OXTcbs[];
extern SECURITYHANDLER OXTsecuritycbs[];

static OXTExternalAllocPool* OXTexternalallocpool = nil;

////////////////////////////////////////////////////////////////////////////////

class OXTExternalV0: public OXTExternal
{
public:
	OXTExternalV0(void);
	virtual ~OXTExternalV0(void);

	virtual const char *GetName(void) const;
	virtual Handler_type GetHandlerType(uint32_t index) const;
	virtual bool ListHandlers(OXTExternalListHandlersCallback callback, void *state);
	virtual Exec_stat Handle(OXTObject *p_context, Handler_type p_type, uint32_t p_index, OXTParameter *p_parameters);

private:
	virtual bool Prepare(void);
	virtual bool Initialize(void);
	virtual void Finalize(void);

	const char *m_name;
	_Xternal *m_table;
	void (*m_free)(void *);
    void (*m_shutdown)(void);
};


////////////////////////////////////////////////////////////////////////////////

OXTExternalV0::OXTExternalV0(void)
    : m_name(nullptr)
{
	m_table = nil;
	m_free = nil;
	m_shutdown = nil;
}

OXTExternalV0::~OXTExternalV0(void)
{
}

static void deleter(void *d)
{
	free(d);
}

bool OXTExternalV0::Prepare(void)
{
	// IM-2014-03-06: [[ revBrowserCEF ]] call the setExternalInterfaceVersion() function if present
	SETEXTERNALINTERFACEVERSION t_set_version;
	t_set_version = (SETEXTERNALINTERFACEVERSION)OXTU_library_lookup(*m_module,
                                                                    OXTSTR("setExternalInterfaceVersion"));
	if (t_set_version != nil)
		t_set_version(EXTERNAL_INTERFACE_VERSION);
	
	// Get the info from the main external entry point (we know this symbol exists
	// as it is used to determine if its a V0 external!).

	GETXTABLE t_getter;
	t_getter = (GETXTABLE)OXTU_library_lookup(*m_module,
                                             OXTSTR("getXtable"));
    t_getter(OXTcbs, deleter, &m_name, &m_table, &m_free);
	
	CONFIGURESECURITY t_conf_security;
	t_conf_security = (CONFIGURESECURITY)OXTU_library_lookup(*m_module,
                                                            OXTSTR("configureSecurity"));
	if (t_conf_security != nil)
		t_conf_security(OXTsecuritycbs);

	SHUTDOWNXTABLE t_shutdown;
	t_shutdown = (SHUTDOWNXTABLE)OXTU_library_lookup(*m_module,
                                                    OXTSTR("shutdownXtable"));
	if (t_shutdown != nil)
		m_shutdown = t_shutdown;

	return true;
}

bool OXTExternalV0::Initialize(void)
{
	return true;
}

void OXTExternalV0::Finalize(void)
{
	if (m_shutdown != nil)
		m_shutdown();
}

const char *OXTExternalV0::GetName(void) const
{
	return m_name;
}

Handler_type OXTExternalV0::GetHandlerType(uint32_t p_index) const
	{
	if (m_table[p_index] . type[0] == XCOMMAND[0])
		return HT_MESSAGE;
	return HT_FUNCTION;
}

bool OXTExternalV0::ListHandlers(OXTExternalListHandlersCallback p_callback, void *p_state)
{
	for(uint32_t i = 0; m_table[i] . name[0] != '\0'; i++)
    {
        // MW-2014-08-05: [[ OldExternalsV2 ]] If there is a UTF8 variant of the handler with
        //   the same name, then we don't include the non-UTF8 variant.
        bool t_has_utf8_variant;
        t_has_utf8_variant = false;
        
        if (isupper(m_table[i] . type[0]))
            for(uint32_t j = 0; m_table[j] . name[0] != '\0'; j++)
            {
                if (i == j)
                    continue;
                
                if (islower(m_table[j] . type[0]) &&
                    strcmp(m_table[j] . name, m_table[i] . name) == 0)
                {
                    t_has_utf8_variant = true;
                    break;
                }
            }
    
        if (t_has_utf8_variant)
            continue;
        
		if (!p_callback(p_state, toupper(m_table[i] . type[0]) == XCOMMAND[0] ? HT_MESSAGE : HT_FUNCTION, m_table[i] . name, i))
			return false;
    }
    
	return true;
}

Exec_stat OXTExternalV0::Handle(OXTObject *p_context, Handler_type p_type, uint32_t p_index, OXTParameter *p_parameters)
{
	char t_type;
	if (p_type == HT_FUNCTION)
		t_type = XFUNCTION[0];
	else
		t_type = XCOMMAND[0];
    
    // MW-2014-08-05: [[ OldExternalsV2 ]] Compare the upper of the handler tags.
	_Xternal *t_handler;
	t_handler = &m_table[p_index];
	if (toupper(t_handler -> type[0]) != t_type)
		return ES_NOT_HANDLED;
    
    // If we want UTF8, then the type is lowercase.
    bool t_wants_utf8;
    t_wants_utf8 = islower(t_handler -> type[0]);

    // Count the number of arguments passed
    uindex_t nargs = 0;
    for (OXTParameter *t_iter = p_parameters; t_iter != NULL; t_iter = t_iter->getnext())
    {
        ++nargs;
    }

    OXTAutoCustomPointerArray<char*, OXTMemoryDeleteArray> args;
    if (!args.New(nargs))
        return ES_ERROR;

    char *retval;
    Bool Xpass, Xerr;
    OXTExecContext ctxt(p_context, nil, nil);
    uindex_t t_parameter_idx = 0;

    while (p_parameters != NULL)
    {
        // MW-2013-06-20: [[ Bug 10961 ]] Make sure we evaluate the parameter as an
        //   argument. This takes the value from the variable (by-ref), or built-in
        //   value (by-value).
        OXTAutoValueRef t_value;
        OXTAutoStringRef t_string;
        
        if (!p_parameters->eval_argument(ctxt, &t_value))
            return ES_ERROR;
		
		if (!ctxt . ConvertToString(*t_value, &t_string))
			return ES_ERROR;
        
		// If we want UTF8 use a different conversion method.
        if (t_wants_utf8)
            OXTStringConvertToUTF8String(*t_string, args[t_parameter_idx]);
        else
            // AL-2014-09-30: [[ Bug 13530 ]] Nativize string before conversion for legacy behavior
            OXTStringNormalizeAndConvertToCString(*t_string, args[t_parameter_idx]);

        ++t_parameter_idx;
        p_parameters = p_parameters -> getnext();
    }
    
    // Handling of memory allocation for C-strings
    OXTExternalAllocPool *t_old_pool = OXTexternalallocpool;
    OXTexternalallocpool = new (nothrow) OXTExternalAllocPool;
    
    (t_handler -> call)(args.Ptr(), args.Size(), &retval, &Xpass, &Xerr);
    
    OXTExternalDeallocatePool(OXTexternalallocpool);
    OXTexternalallocpool = t_old_pool;
    
    // MW-2011-03-02: [[ Bug ]] Memory leak as we aren't freeing any error string that
    //   is returned.
    if (Xerr)
    {
        OXTeerror -> add(EE_EXTERNAL_EXCEPTION, 0, 0, retval == NULL ? "" : retval);
        m_free(retval);
    }
    else if (retval == NULL)
        ctxt . SetTheResultToEmpty();
    else
    {
        // If we want UTF8 use a different conversion method.
        if (t_wants_utf8)
        {
            OXTAutoStringRef t_res_string;
            OXTStringCreateWithBytes((byte_t *)retval, OXTCStringLength(retval), kOXTStringEncodingUTF8, false, &t_res_string);
            ctxt . SetTheResultToValue(*t_res_string);
        }
        else
            ctxt . SetTheResultToCString(retval);
        m_free(retval);
    }
    
    if (Xerr)
        return ES_ERROR;
	else if (Xpass)
        return ES_PASS;
    
    return ES_NORMAL;
}

////////////////////////////////////////////////////////////////////////////////

OXTExternal *OXTExternalCreateV0(void)
{
	return new OXTExternalV0;
}

////////////////////////////////////////////////////////////////////////////////

/* Convert a libfoundation string to a buffer + length.
 *
 * Allocate a new buffer and fill it with the result of encoding
 * p_string.  The new buffer pointer is returned in r_buffer and its
 * length is returned in r_length.
 *
 * If p_is_text is true, the contents of p_string is encoded with
 * UTF-8.  Otherwise, p_string is normalised and converted to the
 * platform native encoding.
*/
static bool convert_from_string (OXTStringRef p_string,
                                 bool p_is_text,
                                 char*& r_buffer,
                                 uindex_t& r_length)
{
    if (p_is_text)
    {
        if (!OXTStringConvertToUTF8(p_string, r_buffer, r_length))
            return false;
    }
    else
    {
        char_t* t_buf = nullptr;
        uindex_t t_len = 0;
        if (!OXTStringNormalizeAndConvertToNative(p_string, t_buf, t_len))
            return false;
        r_buffer = reinterpret_cast<char*>(t_buf);
        r_length = t_len;
    }
    return true;
}

////////////////////////////////////////////////////////////////////////////////

static int trans_stat(Exec_stat stat)
{
	switch(stat)
	{
	case ES_NORMAL:
		return xresSucc;
	case ES_ERROR:
		return xresFail;
	default:
		break;
	}
	return xresNotImp;
}

static OXTAutoPointer<OXTNameRef[]>
__join_paths(OXTSpan<OXTNameRef> p_base,
             OXTSpan<OXTNameRef> p_extra)
{
    OXTAutoPointer<OXTNameRef[]> t_result =
    new (nothrow) OXTNameRef[p_base.size() + p_extra.size()];
    if (t_result)
    {
        int t_count = 0;
        for (OXTNameRef t_name : p_base)
            t_result[t_count++] = t_name;
        for (OXTNameRef t_name : p_extra)
            t_result[t_count++] = t_name;
    }
    
    return t_result;
}

static Exec_stat getvarptr(OXTExecContext& ctxt, const OXTString &vname, OXTContainer& r_container)
{
	OXTNewAutoNameRef t_name;
    if (!OXTNameCreateWithNativeChars((const char_t *)vname.getstring(), vname.getlength(), &t_name))
    {
        return ES_ERROR;
    }
	
	OXTAutoPointer<OXTVarref> newvar;
    if (ctxt.FindVar(*t_name, &(&newvar)) != PS_NORMAL)
    {
		return ES_ERROR;
    }
    
    if (!newvar->evalcontainer(ctxt,
                               r_container))
    {
        return ES_ERROR;
    }

	return ES_NORMAL;
}

static Exec_stat getvarptr_utf8(OXTExecContext& ctxt, const OXTString &vname, OXTContainer& r_container)
{
	OXTNewAutoNameRef t_name;
    OXTAutoStringRef t_arg1_string;
    
	if (!OXTStringCreateWithBytes((byte_t*)vname.getstring(), vname.getlength(), kOXTStringEncodingUTF8, false, &t_arg1_string)
            || !OXTNameCreate(*t_arg1_string, &t_name))
        return ES_ERROR;
    
    OXTAutoPointer<OXTVarref> newvar;
    if (ctxt.FindVar(*t_name, &(&newvar)) != PS_NORMAL)
    {
        return ES_ERROR;
    }
    
    if (!newvar->evalcontainer(ctxt,
                               r_container))
    {
        return ES_ERROR;
    }
    
	return ES_NORMAL;
}

static bool var_setonpath(OXTExecContext& ctxt, OXTContainer& p_var, OXTSpan<OXTNameRef> p_path, OXTValueRef p_value)
{
    OXTAutoPointer<OXTNameRef[]> t_full_path = __join_paths(p_var.getpath(), p_path);
    
    if (!t_full_path)
        return false;
    
    return p_var.getvar()->set(ctxt,
                               p_value,
                               {*t_full_path, p_path.size() + p_var.getpath().size()});
}

static bool var_evalonpath(OXTExecContext& ctxt, OXTContainer& p_var, OXTSpan<OXTNameRef> p_path, OXTValueRef& r_value)
{
    OXTAutoPointer<OXTNameRef[]> t_full_path = __join_paths(p_var.getpath(), p_path);
    
    if (!t_full_path)
        return false;
    
    return p_var.getvar()->eval(ctxt,
                                {*t_full_path, p_path.size() + p_var.getpath().size()},
                                r_value);
}

static OXTControl *getobj(Chunk_term otype, Chunk_term etype,
                         const char *str, const char *group)
{
	Chunk_term ctype = CT_UNDEFINED;
	if (strequal(group, OXTtruestring))
		ctype = CT_CARD;
	else
		if (strequal(group, OXTfalsestring))
			ctype = CT_BACKGROUND;
	OXTStack *s = OXTDefaultStackGet();
	OXTAutoStringRef t_string;
	/* UNCHECKED */ OXTStringCreateWithCString(str, &t_string);
	return s->getcurcard()->getchild(etype, *t_string, otype, ctype);
}

// SN-2014-07-08: [[ UnicodeExternalsV0 ]] Added functions taking UTF8 strings as parameters rather than C-strings
static OXTControl *getobj_utf8(Chunk_term otype, Chunk_term etype,
                              const char *str, const char *group)
{
	Chunk_term ctype = CT_UNDEFINED;
	if (strequal(group, OXTtruestring))
		ctype = CT_CARD;
	else
		if (strequal(group, OXTfalsestring))
			ctype = CT_BACKGROUND;
	OXTStack *s = OXTDefaultStackGet();
	OXTAutoStringRef t_string;
	/* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)str, OXTCStringLength(str), kOXTStringEncodingUTF8, false, &t_string);
	return s->getcurcard()->getchild(etype, *t_string, otype, ctype);
}

static char *getfield(OXTField *fptr, int *retval)
{
	if (fptr == NULL)
	{
		*retval = xresFail;
		return NULL;
	}
	*retval = xresSucc;
	// MW-2012-02-21: [[ FieldExport ]] Use the new text export method.
	OXTAutoStringRef t_string;;
	fptr->exportastext(0, 0, INT32_MAX, &t_string);
    char *t_result;
    /* UNCHECKED */ OXTStringNormalizeAndConvertToCString(*t_string, t_result);
	return t_result;
}

// SN-2014-07-08: [[ UnicodeExternalsV0 ]] Added functions returning UTF8 strings rather than C-strings
static char *getfield_utf8(OXTField *fptr, int *retval)
{
	if (fptr == NULL)
	{
		*retval = xresFail;
		return NULL;
	}
	*retval = xresSucc;
	// MW-2012-02-21: [[ FieldExport ]] Use the new text export method.
	OXTAutoStringRef t_string;;
	fptr->exportastext(0, 0, INT32_MAX, &t_string);
    char *t_result;
    /* UNCHECKED */ OXTStringConvertToUTF8String(*t_string, t_result);
	return t_result;
}

static char *set_idle_func(const char *arg1, const char *arg2,
                           const char *arg3, int *retval)
{
	OXTDefaultStackGet()->setidlefunc((void (*)())arg1);
	return NULL;
}

static char *set_idle_rate(const char *arg1, const char *arg2,
                           const char *arg3, int *retval)
{
	OXTInterfaceChangeIdleRate((int)(intptr_t)arg1);
	return NULL;
}

static char *card_message(const char *arg1, const char *arg2,
                          const char *arg3, int *retval)
{
	OXTStack *s = OXTDefaultStackGet();
	OXTNoRecursionLimit t_no_limit;
    OXTAutoStringRef t_arg1;
    /* UNCHECKED */ OXTStringCreateWithCString(arg1, &t_arg1);
	*retval = trans_stat(s->getcurcard()->domess(*t_arg1));
	return NULL;
}

static char *mc_message(const char *arg1, const char *arg2,
                        const char *arg3, int *retval)
{
	return card_message(arg1, arg2, arg3, retval);
}

static char *eval_expr(const char *arg1, const char *arg2,
                       const char *arg3, int *retval)
{
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == NULL)
	{
		*retval = xresFail;
		return NULL;
	}
	
	OXTAutoStringRef t_string;
	OXTAutoValueRef t_result;
	/* UNCHECKED */ OXTStringCreateWithCString(arg1, &t_string);
    t_caller->eval(*t_caller, *t_string, &t_result);
	
	if (t_caller->HasError())
	{
		*retval = xresFail;
		return NULL;
    }

    OXTAutoStringRef t_result_string;
    /* UNCHECKED */ t_caller->ConvertToString(*t_result, &t_result_string);
    char *t_return = nullptr;
    /* UNCHECKED */ OXTStringConvertToCString(*t_result_string, t_return);
	*retval = xresSucc;
    return t_return;
}

static char *get_global(const char *arg1, const char *arg2,
                        const char *arg3, int *retval)
{
	OXTVariable *tmp;
	tmp = OXTVariable::lookupglobal_cstring(arg1);
	if (tmp != nil)
	{
        *retval = xresSucc;
        OXTExecContext ctxt(nil, nil, nil);
        OXTAutoValueRef t_value;
		tmp->eval(ctxt, &t_value);
        OXTAutoStringRef t_string;
        /* UNCHECKED */ ctxt . ConvertToString(*t_value, &t_string);
        char *t_result;
        /* UNCHECKED */ OXTStringNormalizeAndConvertToCString(*t_string, t_result);
		return t_result;
	}
	*retval = xresFail;
	return NULL;
}

static char *set_global(const char *arg1, const char *arg2,
                        const char *arg3, int *retval)
{
	OXTNewAutoNameRef t_arg1;
	/* UNCHECKED */ OXTNameCreateWithNativeChars((const char_t*)arg1, OXTCStringLength(arg1), &t_arg1);
	OXTVariable *tmp;
	if (!OXTVariable::ensureglobal(*t_arg1, tmp))
	{
		*retval = xresFail;
		return NULL;
    }

    OXTExecContext ctxt(nil, nil, nil);
	*retval = xresSucc;
    OXTAutoStringRef t_string;
    /* UNCHECKED */ OXTStringCreateWithCString(arg2, &t_string);
	tmp->set(ctxt, *t_string);
	return NULL;
}

static char *get_field_by_name(const char *arg1, const char *arg2,
                               const char *arg3, int *retval)
{
	OXTField *fptr = (OXTField *)getobj(CT_FIELD, CT_EXPRESSION, arg1, arg2);
	return getfield(fptr, retval);
}

static char *get_field_by_num(const char *arg1, const char *arg2,
                              const char *arg3, int *retval)
{
	OXTField *fptr = (OXTField *)getobj(CT_FIELD, CT_EXPRESSION, arg1, arg2);
	return getfield(fptr, retval);
}

static char *get_field_by_id(const char *arg1, const char *arg2,
                             const char *arg3, int *retval)
{
	OXTField *fptr = (OXTField *)getobj(CT_FIELD, CT_ID, arg1, arg2);
	return getfield(fptr, retval);
}

static char *set_field_by_name(const char *arg1, const char *arg2,
                               const char *arg3, int *retval)
{
	OXTField *fptr = (OXTField *)getobj(CT_FIELD, CT_EXPRESSION, arg1, arg2);
	if (fptr == NULL)
		*retval = xresFail;
	else
	{
        OXTAutoStringRef t_string;
        OXTStringCreateWithBytes((byte_t*)arg3, OXTCStringLength(arg3), kOXTStringEncodingUTF8, false, &t_string);
        fptr->settext(fptr->getcard()->getid(), *t_string, False);
		*retval = xresSucc;
	}
	return NULL;
}

static char *set_field_by_num(const char *arg1, const char *arg2,
                              const char *arg3, int *retval)
{
	OXTField *fptr = (OXTField *)getobj(CT_FIELD, CT_EXPRESSION, arg1, arg2);
	if (fptr == NULL)
		*retval = xresFail;
	else
	{
        OXTAutoStringRef t_string;
        OXTStringCreateWithBytes((byte_t*)arg3, OXTCStringLength(arg3), kOXTStringEncodingUTF8, false, &t_string);
        fptr->settext(fptr->getcard()->getid(), *t_string, False);
		*retval = xresSucc;
	}
	return NULL;
}

static char *set_field_by_id(const char *arg1, const char *arg2,
                             const char *arg3, int *retval)
{
	OXTField *fptr = (OXTField *)getobj(CT_FIELD, CT_ID, arg1, arg2);
	if (fptr == NULL)
		*retval = xresFail;
	else
	{
        OXTAutoStringRef t_string;
        OXTStringCreateWithBytes((byte_t*)arg3, OXTCStringLength(arg3), kOXTStringEncodingUTF8, false, &t_string);
        fptr->settext(fptr->getcard()->getid(), *t_string, False);
		*retval = xresSucc;
	}
	return NULL;
}

static char *show_image_by_name(const char *arg1, const char *arg2,
                                const char *arg3, int *retval)
{
	OXTImage *iptr = (OXTImage *)getobj(CT_IMAGE, CT_EXPRESSION, arg1, arg2);
	if (iptr == NULL)
		*retval = xresFail;
	else
	{
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		iptr->layer_redrawall();
		*retval = xresSucc;
	}
	return NULL;
}

static char *show_image_by_num(const char *arg1, const char *arg2,
                               const char *arg3, int *retval)
{
	OXTImage *iptr = (OXTImage *)getobj(CT_IMAGE, CT_EXPRESSION, arg1, arg2);
	if (iptr == NULL)
		*retval = xresFail;
	else
	{
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		iptr->layer_redrawall();
		*retval = xresSucc;
	}
	return NULL;
}

static char *show_image_by_id(const char *arg1, const char *arg2,
                              const char *arg3, int *retval)
{
	OXTImage *iptr;
	iptr = NULL;
	if (isdigit(arg1[0]))
		iptr = (OXTImage *)getobj(CT_IMAGE, CT_ID, arg1, arg2);
	else
	{
        OXTAutoStringRef arg1_str;
        /* UNCHECKED */ OXTStringCreateWithCString(arg1, &arg1_str);
		OXTScriptPoint sp(*arg1_str);
		OXTChunk *t_chunk;
		t_chunk = new (nothrow) OXTChunk(False);
		
		Symbol_type t_next_type;
		OXTErrorsLocked t_locked;
		if (t_chunk -> parse(sp, False) == PS_NORMAL && sp.next(t_next_type) == PS_EOF)
        {
            OXTExecContext ctxt(nil, nil, nil);
			OXTObject *t_object;
			uint32_t t_part_id;
			if (t_chunk -> getobj(ctxt, t_object, t_part_id, False)  &&
				t_object -> gettype() == CT_IMAGE)
				iptr = static_cast<OXTImage *>(t_object);
		}
	}	
	
	if (iptr == NULL)
		*retval = xresFail;
	else
	{
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		iptr->layer_redrawall();
		*retval = xresSucc;
	}
	return NULL;
}

static char *get_variable(const char *arg1, const char *arg2,
                          const char *arg3, int *retval)
{
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == NULL)
	{
		*retval = xresFail;
		return NULL;
	}
    
    OXTContainer var;
	*retval = trans_stat(getvarptr(*t_caller, arg1, var));
	if (*retval != xresSucc)
		return NULL;
    
    OXTAutoValueRef t_value;
	var.eval(*t_caller, &t_value);
    
    OXTAutoStringRef t_string;
    /* UNCHECKED */ t_caller -> ConvertToString(*t_value, &t_string);
    
    char *t_result;
    /* UNCHECKED */ OXTStringNormalizeAndConvertToCString(*t_string, t_result);
	
    return t_result;
}

static char *set_variable(const char *arg1, const char *arg2,
                          const char *arg3, int *retval)
{
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == NULL)
	{
		*retval = xresFail;
		return NULL;
    }
    
    OXTContainer var;
    *retval = trans_stat(getvarptr(*t_caller, arg1, var));
    if (*retval != xresSucc)
        return NULL;
    
    OXTAutoStringRef t_string;
    /* UNCHECKED */ OXTStringCreateWithCString(arg2, &t_string);
	var.set(*t_caller, *t_string);
    
	return NULL;
}

static char *get_variable_ex(const char *arg1, const char *arg2,
                             const char *arg3, int *retval)
{
	OXTString *value = (OXTString *)arg3;
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == NULL)
	{
		*retval = xresFail;
		return NULL;
    }
    
    OXTContainer var;
    *retval = trans_stat(getvarptr(*t_caller, arg1, var));
    if (*retval != xresSucc)
		return NULL;
    
    OXTAutoValueRef t_value;
	if (arg2 != NULL && strlen(arg2) != 0)
	{
		OXTNameRef t_key;
		/* UNCHECKED */ OXTNameCreateWithNativeChars((const char_t*)arg2, OXTCStringLength(arg2), t_key);
		var_evalonpath(*t_caller, var, {&t_key, 1}, &t_value);
		OXTValueRelease(t_key);
	}
	else
		var.eval(*t_caller, &t_value);
    
    
    OXTAutoStringRef t_string;
    /* UNCHECKED */ t_caller -> ConvertToString(*t_value, &t_string);

    // OXT-Beyond: (with its own length, as get_variable_ex_utf8 does it. That
    // of the text is more where an accent that stood alone in it has become a
    // part of its letter here, and bytes from behind this copy were taken)
    char *t_result = nullptr;
    uindex_t t_char_count = 0;
    /* UNCHECKED */ convert_from_string(*t_string, false, t_result, t_char_count);
    
    /* Add the generated cstring to the pool that must be released when the
     * external call finishes as the caller isn't responsible for freeing it. */
    OXTExternalAddAllocatedString(OXTexternalallocpool, t_result);
    
    // SN-2014-04-07 [[ Bug 12118 ]] revExecuteSQL writes incomplete data into SQLite BLOB columns
    // arg3 is not a char* but rather a OXTString; whence setting the length should not be forgotten,
    // in case '\0' are present in the value fetched.
	value -> set(t_result, t_char_count);
	return NULL;
}

static char *set_variable_ex(const char *arg1, const char *arg2,
                             const char *arg3, int *retval)
{
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == NULL)
	{
		*retval = xresFail;
		return NULL;
    }
    
    OXTContainer var;
    *retval = trans_stat(getvarptr(*t_caller, arg1, var));
    if (*retval != xresSucc)
		return NULL;
    
    OXTAutoStringRef t_string;
    /* UNCHECKED */ OXTStringCreateWithOldString(*(OXTString*)arg3, &t_string);
	if (arg2 != NULL && strlen(arg2) > 0)
	{
		OXTNameRef t_key;
		/* UNCHECKED */ OXTNameCreateWithNativeChars((const char_t*)arg2, OXTCStringLength(arg2), t_key);
		var_setonpath(*t_caller, var, {&t_key, 1}, *t_string);
		OXTValueRelease(t_key);
	}
	else
		var.set(*t_caller, *t_string);

	return NULL;
}

struct get_array_element_t
{
	uindex_t index;
	uindex_t limit;
	char **keys;
    OXTstring *strings;
    bool is_text;
};

static bool get_array_element(void *p_context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value)
{
	get_array_element_t *ctxt;
	ctxt = (get_array_element_t *)p_context;

	char* t_key;
	OXTStringNormalizeAndConvertToCString(OXTNameGetString(p_key), t_key);

	ctxt -> keys[ctxt -> index] = t_key;
	OXTExternalAddAllocatedString(OXTexternalallocpool, t_key);

	if (ctxt -> strings != nil)
	{
        // The value needs to be converted as a C-string
        uindex_t t_length;
        char_t *t_chars;
        OXTAutoStringRef t_string;

        if (!OXTScriptCaller::Get() -> ConvertToString(p_value, &t_string))
            t_string = kOXTEmptyString;

        /* UNCHECKED */ OXTStringNormalizeAndConvertToNative(*t_string, t_chars, t_length);

        ctxt -> strings[ctxt -> index] . length = (int)t_length;
        ctxt -> strings[ctxt -> index] . sptr = (const char*)t_chars;

        OXTExternalAddAllocatedString(OXTexternalallocpool, (char*)t_chars);
	}
	ctxt -> index++;

	if (ctxt -> index < ctxt -> limit)
		return true;

	return false;
}

static char *get_array(const char *arg1, const char *arg2,
                       const char *arg3, int *retval)
{
	OXTarray *value = (OXTarray *)arg3;
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == NULL)
	{
		*retval = xresFail;
		return NULL;
    }
    
    OXTContainer var;
    *retval = trans_stat(getvarptr(*t_caller, arg1, var));
    if (*retval != xresSucc)
        return NULL;

    OXTAutoValueRef t_value;
    if (!var.eval(*t_caller,
                  &t_value))
    {
        *retval = xresFail;
        return NULL;
    }
    
	if (!OXTValueIsArray(*t_value))
    {
        value->nelements = 0;
		return NULL;
    }

    OXTArrayRef t_array = (OXTArrayRef)*t_value;
	if (value->nelements == 0)
	{
		value->nelements = OXTArrayGetCount(t_array);
		return NULL;
	}

	value->nelements = OXTU_min(value->nelements, OXTArrayGetCount(t_array));

	get_array_element_t t_ctxt;
	t_ctxt . index = 0;
	t_ctxt . limit = value -> nelements;
	t_ctxt . keys = value -> keys;
    t_ctxt . strings = value -> strings;
	OXTArrayApply(t_array, get_array_element, &t_ctxt);

	return NULL;
}

static char *set_array(const char *arg1, const char *arg2,
                       const char *arg3, int *retval)
{
	OXTarray *value = (OXTarray *)arg3;
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == NULL)
	{
		*retval = xresFail;
		return NULL;
    }
    
    OXTContainer var;
    *retval = trans_stat(getvarptr(*t_caller, arg1, var));
    if (*retval != xresSucc)
		return NULL;
	
    var.remove(*t_caller);//clear variable
	char tbuf[U4L];
	for (unsigned int i = 0; i <value->nelements; i++)
	{
		OXTString *s = (OXTString *)&value->strings[i];
        OXTAutoStringRef t_string;
        /* UNCHECKED */ OXTStringCreateWithOldString(*s, &t_string);
        OXTNameRef t_key;
		if (value->keys == NULL ||  value->keys[i] == NULL)
		{
			snprintf(tbuf, sizeof(tbuf), "%u", i + 1);
			/* UNCHECKED */ OXTNameCreateWithNativeChars((const char_t*)tbuf, OXTCStringLength(tbuf), t_key);
		}
		else
			/* UNCHECKED */ OXTNameCreateWithNativeChars((const char_t*)value -> keys[i], OXTCStringLength(value -> keys[i]), t_key);
		var_setonpath(*t_caller, var, {&t_key, 1}, *t_string);
	}
	return NULL;
}

// IM-2014-03-06: [[ revBrowserCEF ]] Extend the externals interface to allow externals to hook into the wait loop

// Add callback function (arg1) to the wait loop
static char *add_runloop_action(const char *arg1, const char *arg2,
								const char *arg3, int *retval)
{
	OXTRunloopActionCallback t_callback;
	t_callback = (OXTRunloopActionCallback)arg1;

	void *t_context;
	t_context = (void*)arg2;

	OXTRunloopActionRef *r_action;
	r_action = (OXTRunloopActionRef*)arg3;

	if (!OXTscreen->AddRunloopAction(t_callback, t_context, *r_action))
	{
		*retval = xresFail;
		return NULL;
	}

	*retval = xresSucc;

	return NULL;
}

// Remove callback function from the wait loop
static char *remove_runloop_action(const char *arg1, const char *arg2,
								const char *arg3, int *retval)
{
	OXTRunloopActionRef t_action;
	t_action = (OXTRunloopActionRef)arg1;
	
	OXTscreen->RemoveRunloopAction(t_action);

	*retval = xresSucc;
	return NULL;
}

// Run the waitloop
static char *runloop_wait(const char *arg1, const char *arg2,
						  const char *arg3, int *retval)
{
	OXTscreen->wait(60.0, True, True);
	*retval = xresSucc;
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////
// SN-2014-07-08: [[ UnicodeExternalsV0 ]] Add functions allowing UTF8-encoded parameter

static char *card_message_utf8(const char *arg1, const char *arg2,
                          const char *arg3, int *retval)
{
	OXTStack *s = OXTDefaultStackGet();
	OXTNoRecursionLimit t_no_limit;
    OXTAutoStringRef t_arg1;
    /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)arg1, OXTCStringLength(arg1), kOXTStringEncodingUTF8, false, &t_arg1);
	*retval = trans_stat(s->getcurcard()->domess(*t_arg1));
	return NULL;
}

static char *eval_expr_utf8(const char *arg1, const char *arg2,
                       const char *arg3, int *retval)
{
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == NULL)
	{
		*retval = xresFail;
		return NULL;
	}
	
	OXTAutoStringRef t_string;
	OXTAutoValueRef t_result;
	/* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)arg1, OXTCStringLength(arg1), kOXTStringEncodingUTF8, false, &t_string);
    t_caller->eval(*t_caller, *t_string, &t_result);
	
	if (t_caller->HasError())
	{
		*retval = xresFail;
		return NULL;
	}
	
	OXTAutoStringRef t_return;
    char *t_chars;
	/* UNCHECKED */ t_caller->ConvertToString(*t_result, &t_return);
    /* UNCHECKED */ OXTStringConvertToUTF8String(*t_return, t_chars);
	*retval = xresSucc;
	return t_chars;
}

static char *get_global_utf8(const char *arg1, const char *arg2,
                        const char *arg3, int *retval)
{
	OXTVariable *tmp;
    OXTAutoStringRef t_arg1_string;
    OXTNewAutoNameRef t_arg1_name;
    /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)arg1, OXTCStringLength(arg1), kOXTStringEncodingUTF8, false, &t_arg1_string);
    /* UNCHECKED */ OXTNameCreate(*t_arg1_string, &t_arg1_name);
    
	tmp = OXTVariable::lookupglobal(*t_arg1_name);
	if (tmp != nil)
	{
        *retval = xresSucc;
        OXTExecContext ctxt(nil, nil, nil);
        OXTAutoValueRef t_value;
		tmp->eval(ctxt, &t_value);
        OXTAutoStringRef t_string;
        /* UNCHECKED */ ctxt . ConvertToString(*t_value, &t_string);
        char *t_result;
        /* UNCHECKED */ OXTStringConvertToUTF8String(*t_string, t_result);
		return t_result;
	}
	*retval = xresFail;
	return NULL;
}

static char *set_global_utf8(const char *arg1, const char *arg2,
                        const char *arg3, int *retval)
{
	OXTNewAutoNameRef t_arg1_name;
    OXTAutoStringRef t_arg1_string;
    /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)arg1, OXTCStringLength(arg1), kOXTStringEncodingUTF8, false, &t_arg1_string);
    /* UNCHECKED */ OXTNameCreate(*t_arg1_string, &t_arg1_name);
	OXTVariable *tmp;
	if (!OXTVariable::ensureglobal(*t_arg1_name, tmp))
	{
		*retval = xresFail;
		return NULL;
    }
    
    OXTExecContext ctxt(nil, nil, nil);
	*retval = xresSucc;
    OXTAutoStringRef t_string;
    /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)arg2, OXTCStringLength(arg2), kOXTStringEncodingUTF8, false, &t_string);
	tmp->set(ctxt, *t_string);
	return NULL;
}

static char *get_field_by_name_utf8(const char *arg1, const char *arg2,
                               const char *arg3, int *retval)
{
	OXTField *fptr = (OXTField *)getobj_utf8(CT_FIELD, CT_EXPRESSION, arg1, arg2);
	return getfield_utf8(fptr, retval);
}

static char *get_field_by_num_utf8(const char *arg1, const char *arg2,
                              const char *arg3, int *retval)
{
	OXTField *fptr = (OXTField *)getobj_utf8(CT_FIELD, CT_EXPRESSION, arg1, arg2);
	return getfield_utf8(fptr, retval);
}

static char *get_field_by_id_utf8(const char *arg1, const char *arg2,
                             const char *arg3, int *retval)
{
	OXTField *fptr = (OXTField *)getobj_utf8(CT_FIELD, CT_ID, arg1, arg2);
	return getfield_utf8(fptr, retval);
}

static char *set_field_by_name_utf8(const char *arg1, const char *arg2,
                               const char *arg3, int *retval)
{
	OXTField *fptr = (OXTField *)getobj_utf8(CT_FIELD, CT_EXPRESSION, arg1, arg2);
	if (fptr == NULL)
		*retval = xresFail;
	else
	{
        OXTAutoStringRef t_string;
        /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)arg3, OXTCStringLength(arg3), kOXTStringEncodingUTF8, false, &t_string);
        fptr->settext(fptr->getcard()->getid(), *t_string, False);
		*retval = xresSucc;
	}
	return NULL;
}

static char *set_field_by_num_utf8(const char *arg1, const char *arg2,
                              const char *arg3, int *retval)
{
	OXTField *fptr = (OXTField *)getobj_utf8(CT_FIELD, CT_EXPRESSION, arg1, arg2);
	if (fptr == NULL)
		*retval = xresFail;
	else
	{
        OXTAutoStringRef t_string;
        /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)arg3, OXTCStringLength(arg3), kOXTStringEncodingUTF8, false, &t_string);
        fptr->settext(fptr->getcard()->getid(), *t_string, False);
		*retval = xresSucc;
	}
	return NULL;
}

static char *set_field_by_id_utf8(const char *arg1, const char *arg2,
                             const char *arg3, int *retval)
{
	OXTField *fptr = (OXTField *)getobj_utf8(CT_FIELD, CT_ID, arg1, arg2);
	if (fptr == NULL)
		*retval = xresFail;
	else
	{
        OXTAutoStringRef t_string;
        /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)arg3, OXTCStringLength(arg3), kOXTStringEncodingUTF8, false, &t_string);
        fptr->settext(fptr->getcard()->getid(), *t_string, False);
		*retval = xresSucc;
	}
	return NULL;
}

static char *show_image_by_name_utf8(const char *arg1, const char *arg2,
                                const char *arg3, int *retval)
{
	OXTImage *iptr = (OXTImage *)getobj_utf8(CT_IMAGE, CT_EXPRESSION, arg1, arg2);
	if (iptr == NULL)
		*retval = xresFail;
	else
	{
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		iptr->layer_redrawall();
		*retval = xresSucc;
	}
	return NULL;
}

static char *show_image_by_num_utf8(const char *arg1, const char *arg2,
                               const char *arg3, int *retval)
{
	OXTImage *iptr = (OXTImage *)getobj_utf8(CT_IMAGE, CT_EXPRESSION, arg1, arg2);
	if (iptr == NULL)
		*retval = xresFail;
	else
	{
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		iptr->layer_redrawall();
		*retval = xresSucc;
	}
	return NULL;
}

static char *show_image_by_id_utf8(const char *arg1, const char *arg2,
                              const char *arg3, int *retval)
{
	OXTImage *iptr;
	iptr = NULL;
	if (isdigit(arg1[0]))
		iptr = (OXTImage *)getobj_utf8(CT_IMAGE, CT_ID, arg1, arg2);
	else
	{
        OXTAutoStringRef arg1_str;
        /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)arg1, OXTCStringLength(arg1), kOXTStringEncodingUTF8, false, &arg1_str);
		OXTScriptPoint sp(*arg1_str);
		OXTChunk *t_chunk;
		t_chunk = new (nothrow) OXTChunk(False);
		
		Symbol_type t_next_type;
		OXTErrorsLocked t_locked;
		if (t_chunk -> parse(sp, False) == PS_NORMAL && sp.next(t_next_type) == PS_EOF)
        {
            OXTExecContext ctxt(nil, nil, nil);
			OXTObject *t_object;
			uint32_t t_part_id;
			if (t_chunk -> getobj(ctxt, t_object, t_part_id, False)  &&
				t_object -> gettype() == CT_IMAGE)
				iptr = static_cast<OXTImage *>(t_object);
		}
	}
	
	if (iptr == NULL)
		*retval = xresFail;
	else
	{
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		iptr->layer_redrawall();
		*retval = xresSucc;
	}
	return NULL;
}

static char *get_variable_utf8(const char *arg1, const char *arg2,
                          const char *arg3, int *retval)
{
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == NULL)
	{
		*retval = xresFail;
		return NULL;
    }
    OXTContainer var;
    *retval = trans_stat(getvarptr_utf8(*t_caller, arg1, var));
    if (*retval != xresSucc)
        return NULL;
    OXTAutoValueRef t_value;
	var.eval(*t_caller, &t_value);
    OXTAutoStringRef t_string;
    /* UNCHECKED */ t_caller -> ConvertToString(*t_value, &t_string);
    char *t_result;
    /* UNCHECKED */ OXTStringConvertToUTF8String(*t_string, t_result);
	return t_result;
}

static char *set_variable_utf8(const char *arg1, const char *arg2,
                          const char *arg3, int *retval)
{
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == NULL)
	{
		*retval = xresFail;
		return NULL;
    }
    OXTContainer var;
    *retval = trans_stat(getvarptr_utf8(*t_caller, arg1, var));
    if (*retval != xresSucc)
        return NULL;
    OXTAutoStringRef t_string;
    /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)arg2, OXTCStringLength(arg2), kOXTStringEncodingUTF8, false, &t_string);
	var.set(*t_caller, *t_string);
	return NULL;
}

//////////

static char *get_variable_ex_utf8(const char *arg1, const char *arg2,
                                  const char *arg3, int *retval, Bool p_is_text)
{
	OXTString *value = (OXTString *)arg3;
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == NULL)
	{
		*retval = xresFail;
		return NULL;
    }
    
    OXTContainer var;
    *retval = trans_stat(getvarptr_utf8(*t_caller, arg1, var));
    if (*retval != xresSucc)
        return NULL;
    
    OXTAutoValueRef t_value;
    
	if (arg2 != NULL && strlen(arg2) != 0)
	{
		OXTNameRef t_key;
        OXTAutoStringRef t_key_as_string;
        /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)arg2, OXTCStringLength(arg2), kOXTStringEncodingUTF8, false, &t_key_as_string);
		/* UNCHECKED */ OXTNameCreate(*t_key_as_string, t_key);
		var_evalonpath(*t_caller, var, {&t_key, 1}, &t_value);
		OXTValueRelease(t_key);
	}
	else
		var.eval(*t_caller, &t_value);
    
    
    OXTAutoStringRef t_string;
    /* UNCHECKED */ t_caller -> ConvertToString(*t_value, &t_string);

    char *t_result = nullptr;
    uindex_t t_char_count = 0;
    /* UNCHECKED */ convert_from_string(*t_string, p_is_text, t_result, t_char_count);
    
    /* Add the generated cstring/data to the pool that must be released when the
     * external call finishes as the caller isn't responsible for freeing it. */
    OXTExternalAddAllocatedString(OXTexternalallocpool, t_result);
    
    // SN-2014-04-07 [[ Bug 12118 ]] revExecuteSQL writes incomplete data into SQLite BLOB columns
    // arg3 is not a char* but rather a OXTString; whence setting the length should not be forgotten,
    // in case '\0' are present in the value fetched.
	value -> set(t_result, t_char_count);
	return NULL;
}

static char *get_variable_ex_utf8_text(const char *arg1, const char *arg2,
                                  const char *arg3, int *retval)
{
    return get_variable_ex_utf8(arg1, arg2, arg3, retval, true);
}

static char *get_variable_ex_utf8_binary(const char *arg1, const char *arg2,
                                  const char *arg3, int *retval)
{
    return get_variable_ex_utf8(arg1, arg2, arg3, retval, false);
}

//////////

static char *set_variable_ex_utf8(const char *arg1, const char *arg2,
                             const char *arg3, int *retval, Bool p_is_text)
{
    OXTString *t_value = (OXTString*)arg3;
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == NULL)
	{
		*retval = xresFail;
		return NULL;
    }
    
    OXTContainer var;
    *retval = trans_stat(getvarptr_utf8(*t_caller, arg1, var));
    if (*retval != xresSucc)
        return NULL;
    
    OXTAutoStringRef t_string;
    if (p_is_text)
        /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)t_value->getstring(), t_value->getlength(), kOXTStringEncodingUTF8, false, &t_string);
    else
        /* UNCHECKED */ OXTStringCreateWithOldString(*t_value, &t_string);
    
	if (arg2 != NULL && strlen(arg2) > 0)
	{
		OXTNameRef t_key;
        OXTAutoStringRef t_key_as_string;
        /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)arg2, OXTCStringLength(arg2), kOXTStringEncodingUTF8, false, &t_key_as_string);
		/* UNCHECKED */ OXTNameCreate(*t_key_as_string, t_key);
		var_setonpath(*t_caller, var, {&t_key, 1}, *t_string);
		OXTValueRelease(t_key);
	}
	else
		var.set(*t_caller, *t_string);
    
	return NULL;
}

static char *set_variable_ex_utf8_text(const char *arg1, const char *arg2,
                                  const char *arg3, int *retval)
{
    return set_variable_ex_utf8(arg1, arg2, arg3, retval, true);
}

static char *set_variable_ex_utf8_binary(const char *arg1, const char *arg2,
                                  const char *arg3, int *retval)
{
    return set_variable_ex_utf8(arg1, arg2, arg3, retval, false);
}

//////////

static bool get_array_element_utf8(void *p_context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value)
{
	get_array_element_t *ctxt;
	ctxt = (get_array_element_t *)p_context;
    
	char* t_key;
	OXTStringConvertToUTF8String(OXTNameGetString(p_key), t_key);
    
	ctxt -> keys[ctxt -> index] = t_key;
	OXTExternalAddAllocatedString(OXTexternalallocpool, t_key);
    
	if (ctxt -> strings != nil)
	{
        // The value needs to be converted as a UTF8/C-string
        uindex_t t_length = 0;
        char *t_chars = nullptr;
        OXTAutoStringRef t_string;
        
        if (!OXTScriptCaller::Get() -> ConvertToString(p_value, &t_string))
            t_string = kOXTEmptyString;
        
        /* UNCHECKED */ convert_from_string(*t_string, ctxt->is_text, t_chars, t_length);
        
        ctxt -> strings[ctxt -> index] . length = (int)t_length;
        ctxt -> strings[ctxt -> index] . sptr = (const char*)t_chars;
        
        OXTExternalAddAllocatedString(OXTexternalallocpool, (char*)t_chars);
	}
	ctxt -> index++;
    
	if (ctxt -> index < ctxt -> limit)
		return true;
    
	return false;
}

static char *get_array_utf8(const char *arg1, const char *arg2,
                       const char *arg3, int *retval, bool p_is_text)
{
	OXTarray *value = (OXTarray *)arg3;
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == NULL)
	{
		*retval = xresFail;
		return NULL;
    }
    
    OXTContainer var;
    *retval = trans_stat(getvarptr_utf8(*t_caller, arg1, var));
    if (*retval != xresSucc)
        return NULL;
    
    OXTAutoValueRef t_value;
    if (!var.eval(*t_caller,
                  &t_value))
    {
        *retval = xresFail;
        return NULL;
    }
    
    if (!OXTValueIsArray(*t_value))
    {
        value->nelements = 0;
        return NULL;
    }
    
    OXTArrayRef t_array = (OXTArrayRef)*t_value;
    if (value->nelements == 0)
    {
        value->nelements = OXTArrayGetCount(t_array);
        return NULL;
    }

    
	value->nelements = OXTU_min(value->nelements, OXTArrayGetCount(t_array));
    
	get_array_element_t t_ctxt;
	t_ctxt . index = 0;
	t_ctxt . limit = value -> nelements;
	t_ctxt . keys = value -> keys;
    t_ctxt . strings = value -> strings;
    t_ctxt . is_text = p_is_text;
	OXTArrayApply(t_array, get_array_element_utf8, &t_ctxt);
    
	return NULL;
}

static char *get_array_utf8_text(const char *arg1, const char *arg2,
                                   const char *arg3, int *retval)
{
    return get_array_utf8(arg1, arg2, arg3, retval, true);
}

static char *get_array_utf8_binary(const char *arg1, const char *arg2,
                                   const char *arg3, int *retval)
{
    return get_array_utf8(arg1, arg2, arg3, retval, false);
}

//////////

static char *set_array_utf8(const char *arg1, const char *arg2,
                       const char *arg3, int *retval, bool p_is_text)
{
	OXTarray *value = (OXTarray *)arg3;
	OXTExecContext *t_caller = OXTScriptCaller::Get();
	if (t_caller == NULL)
	{
		*retval = xresFail;
		return NULL;
    }
    
    OXTContainer var;
    *retval = trans_stat(getvarptr(*t_caller, arg1, var));
    if (*retval != xresSucc)
        return NULL;
    
	var.remove(*t_caller);//clear variable
	char tbuf[U4L];
	for (unsigned int i = 0; i <value->nelements; i++)
	{
		OXTString *s = (OXTString *)&value->strings[i];
        OXTAutoStringRef t_string;
        if (p_is_text)
            /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)s->getstring(), s->getlength(), kOXTStringEncodingUTF8, false, &t_string);
        else
            /* UNCHECKED */ OXTStringCreateWithOldString(*s, &t_string);
        
        OXTNameRef t_key;
		if (value->keys == NULL ||  value->keys[i] == NULL)
		{
			snprintf(tbuf, sizeof(tbuf), "%u", i + 1);
			/* UNCHECKED */ OXTNameCreateWithNativeChars((const char_t*)tbuf, OXTCStringLength(tbuf), t_key);
		}
		else
        {
            OXTAutoStringRef t_key_as_string;
            OXTStringCreateWithBytes((byte_t*)value -> keys[i], OXTCStringLength(value -> keys[i]), kOXTStringEncodingUTF8, false, &t_key_as_string);
            /* UNCHECKED */ OXTNameCreate(*t_key_as_string, t_key);
        }
		var_setonpath(*t_caller, var, {&t_key, 1}, *t_string);
        
        OXTValueRelease(t_key);
	}
	return NULL;
}

static char *set_array_utf8_text(const char *arg1, const char *arg2,
                            const char *arg3, int *retval)
{
    return set_array_utf8(arg1, arg2, arg3, retval, true);
}

static char *set_array_utf8_binary(const char *arg1, const char *arg2,
                                 const char *arg3, int *retval)
{
    return set_array_utf8(arg1, arg2, arg3, retval, false);
}


////////////////////////////////////////////////////////////////////////////////
// IM-2014-07-09: [[ Bug 12225 ]] Add external functions to convert stack coordinates based on current transform

// convert stack to logical window coords
static char *stack_to_window_rect(const char *arg1, const char *arg2,
									   const char *arg3, int *retval)
{
    uintptr_t t_win_id;
    t_win_id = (uintptr_t)arg1;

	OXTStack *t_stack;
	t_stack = OXTdispatcher->findstackwindowid(t_win_id);

	if (t_stack == nil)
	{
		*retval = xresFail;
		return nil;
	}

	OXTRectangle32 *t_rect;
	t_rect = (OXTRectangle32*)arg2;

	*t_rect = OXTRectangle32GetTransformedBounds(*t_rect, t_stack->getviewtransform());

	// IM-2014-07-09: [[ Bug 12602 ]] Convert window -> screen coords
	*t_rect = OXTRectangle32FromOXTRectangle(OXTscreen->logicaltoscreenrect(OXTRectangle32ToOXTRectangle(*t_rect)));

	*retval = xresSucc;
	return nil;
}

// convert logical window to stack coords
static char *window_to_stack_rect(const char *arg1, const char *arg2,
									   const char *arg3, int *retval)
{
	uintptr_t t_win_id;
	t_win_id = (uintptr_t)arg1;

	OXTStack *t_stack;
	t_stack = OXTdispatcher->findstackwindowid(t_win_id);

	if (t_stack == nil)
	{
		*retval = xresFail;
		return nil;
	}

	OXTRectangle32 *t_rect;
	t_rect = (OXTRectangle32*)arg2;

	// IM-2014-07-09: [[ Bug 12602 ]] Convert screen -> window coords
	*t_rect = OXTRectangle32FromOXTRectangle(OXTscreen->screentologicalrect(OXTRectangle32ToOXTRectangle(*t_rect)));

	*t_rect = OXTRectangle32GetTransformedBounds(*t_rect, OXTGAffineTransformInvert(t_stack->getviewtransform()));

	*retval = xresSucc;
	return nil;
}

//////////////////////////////////////////////////////////////////////////////////////////
// Interface V3
//

// AL-2015-02-10: [[ SB Inclusions ]] Add module loading callbacks to ExternalV0 interface
static char *load_module(const char *arg1, const char *arg2,
                         const char *arg3, int *retval)
{
    void* *t_result;
    t_result = (void* *)arg2;

    *t_result = OXTSupportLibraryLoad(arg1);
    
    if (*t_result == nullptr)
        *retval = xresFail;
    else
        *retval = xresSucc;
    
    return nullptr;
}

static char *unload_module(const char *arg1, const char *arg2,
                          const char *arg3, int *retval)
{
    OXTSupportLibraryUnload((void *)arg1);
    *retval = xresSucc;
    return nil;
}

static char *resolve_symbol_in_module(const char *arg1, const char *arg2,
                                      const char *arg3, int *retval)
{
    void** t_resolved;
    t_resolved = (void **)arg3;
    
    *t_resolved = OXTSupportLibraryLookupSymbol((OXTSLibraryRef)arg1, arg2);

    if (*t_resolved == nullptr)
        *retval = xresFail;
    else
        *retval = xresSucc;
    
    return nullptr;
}

// Added in V5
static char *copy_native_path_of_module(const char *arg1, const char *arg2,
                                        const char *arg3, int *retval)
{
    char *t_result =
            OXTSupportLibraryCopyNativePath((OXTSLibraryRef)arg1);

    if (t_result == nullptr)
        *retval = xresFail;
    else
        *retval = xresSucc;

    return t_result;
}

////////////////////////////////////////////////////////////////////////
// Interface V4
//

static char *get_display_handle(const char *arg1, const char *arg2, const char *arg3, int *retval)
{
    void *t_display;
    t_display = nil;

    if (!OXTscreen->platform_get_display_handle(t_display))
    {
        *retval = xresFail;
        return nil;
    }
    
    void **t_return;
    t_return = (void**)arg3;
    
    *t_return = t_display;
    *retval = xresSucc;
    
    return nil;
}
////////////////////////////////////////////////////////////////////////////////
//  V4: UTF-8 <-> Native string conversion
// arg1 contains the string to convert, for both of the functions.
static char *convert_from_native_to_utf8(const char *arg1, const char *arg2,
                           const char *arg3, int *retval)
{
    OXTAutoStringRef t_input;
    char* t_utf8_string;
    if (arg1 == NULL
            || !OXTStringCreateWithNativeChars((char_t*)arg1, OXTCStringLength(arg1), &t_input)
            || !OXTStringConvertToUTF8String(*t_input, t_utf8_string))
    {
        *retval = xresFail;
        return nil;
    }
    
    *retval = xresSucc;
    // Return a string owned by the engine, to avoid the release issue
    OXTExternalAddAllocatedString(OXTexternalallocpool, t_utf8_string);
    return t_utf8_string;
}

static char *convert_to_native_from_utf8(const char *arg1, const char *arg2,
                                         const char *arg3, int *retval)
{
    OXTAutoStringRef t_input;
    char *t_native_string;
    
    if (arg1 == NULL
            || !OXTStringCreateWithBytes((byte_t*)arg1, OXTCStringLength(arg1), kOXTStringEncodingUTF8, false, &t_input)
            || !OXTStringConvertToCString(*t_input, t_native_string))
    {
        *retval = xresFail;
        return nil;
    }
    
    *retval = xresSucc;
	// Return a string owned by the engine, to avoid the release issue
	OXTExternalAddAllocatedString(OXTexternalallocpool, t_native_string);
    return t_native_string;
}

////////////////////////////////////////////////////////////////////////////////

// IM-2014-03-06: [[ revBrowserCEF ]] Add externals extension to the callback list
// SN-2014-07-08: [[ UnicodeExternalsV0 ]] Add externals extension to handle UTF8-encoded parameters
// AL-2015-02-06: [[ SB Inclusions ]] Add new callbacks for resource loading.
XCB OXTcbs[] =
{
	// Externals interface V0 functions
	set_idle_func,
	NULL,
	set_idle_rate,
	card_message,
	mc_message,
	eval_expr,
	get_global,
	set_global,
	get_field_by_name,
	get_field_by_num,
	get_field_by_id,
	set_field_by_name,
	set_field_by_num,
	set_field_by_id,
	show_image_by_name,
	show_image_by_num,
	show_image_by_id,
	get_variable,
	set_variable,
	get_variable_ex,
	set_variable_ex,
	get_array,
	set_array,

	// Externals interface V1 functions
	add_runloop_action,
	remove_runloop_action,
	runloop_wait,
    
	stack_to_window_rect,
	window_to_stack_rect,
    
    // Externals interface unicode functions
    // SN-2014-07-22: [[ Bug 12874 ]] revBrowser (both original and CEF) crashes LiveCode 7.0 DP7
    //  added *_by_id_* in the OXTcbs...
	card_message_utf8,
	eval_expr_utf8,
	get_global_utf8,
	set_global_utf8,
	get_field_by_name_utf8,
	get_field_by_num_utf8,
    get_field_by_id_utf8,
	set_field_by_name_utf8,
	set_field_by_num_utf8,
    set_field_by_id_utf8,
	show_image_by_name_utf8,
	show_image_by_num_utf8,
    show_image_by_id_utf8,
	get_variable_utf8,
	set_variable_utf8,
	get_variable_ex_utf8_text,
	get_variable_ex_utf8_binary,
	set_variable_ex_utf8_text,
	set_variable_ex_utf8_binary,
	get_array_utf8_text,
	get_array_utf8_binary,
	set_array_utf8_text,
	set_array_utf8_binary,

    // AL-2015-02-10: [[ SB Inclusions ]] Externals interface V3 functions
    /* V3 */ load_module,
    /* V3 */ unload_module,
    /* V3 */ resolve_symbol_in_module,
	
    // SN-2015-02-25: [[ Merge 7.0.4-rc-1 ]] get_display_handle is part of
    //  the interface V4, as load_module and others are the V3.
    /* V4 */ get_display_handle,
    
    /* V4 */ convert_from_native_to_utf8,
    /* V4 */ convert_to_native_from_utf8,
    
    /* V5 */ copy_native_path_of_module,

	NULL
};

////////////////////////////////////////////////////////////////////////////////

static int can_access_file(const char *p_file)
{
	return OXTSecureModeCanAccessDisk();
}

static int can_access_host(const char *p_host)
{
	return OXTSecureModeCanAccessNetwork();
}

static int can_access_library(const char *p_host)
{
	return true;
}

// SN-2014-07-08: [[ UnicodeExternalsV0 ]] Added can_access* functions with UTF8-encoded parameters
static int can_access_file_utf8(const char *p_file)
{
	return OXTSecureModeCanAccessDisk();
}

static int can_access_host_utf8(const char *p_host)
{
	return OXTSecureModeCanAccessNetwork();
}

static int can_access_library_utf8(const char *p_host)
{
	return true;
}

SECURITYHANDLER OXTsecuritycbs[] =
{
	can_access_file,
    can_access_host,
	can_access_library,
    
    // SN-2014-07-08: [[ UnicodeExternalsV0 ]] Added new unicode functions in the table
	can_access_file_utf8,
    can_access_host_utf8,
	can_access_library_utf8
};
