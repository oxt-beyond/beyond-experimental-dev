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
#include "oxtio.h"


#include "scriptpt.h"
#include "dispatch.h"
#include "stack.h"
#include "tooltip.h"
#include "card.h"
#include "field.h"
#include "button.h"
#include "image.h"
#include "aclip.h"
#include "vclip.h"
#include "stacklst.h"
#include "oxterror.h"
#include "hc.h"
#include "util.h"
#include "param.h"
#include "statemnt.h"
#include "funcs.h"
#include "magnify.h"
#include "sellst.h"
#include "undolst.h"
#include "styledtext.h"
#include "property.h"
#include "internal.h"
#include "globals.h"
#include "messagepath.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "engine-settings.h"
#include "startup.h"
#include "templateobjects.h"
#include "license.h"
#include "mode.h"
#include "oxtbuild.h"
#include "deploy.h"
#include "capsule.h"
#include "player.h"
#include "minizip.h"
#include "bsdiff.h"
#include "osspec.h"

#include "mode_installer.h"

////////////////////////////////////////////////////////////////////////////////
//
//  Globals specific to INSTALLER mode
//

// The OXTCapsule info structure records a block of data that has been inserted
// into the executable by the deploy command. The blocks of data are inserted
// as distinct 'sections', and thus preserve the integrity of the executable.

// Something that is not entirely obvious, but follows directly from the static
// nature of executables is that (at least on Windows) the compiler assumes it
// can fix the address of sections at the point of compilation. This means that
// we cannot use the variable addresses directly, and must seach for the
// section's address dynamically at runtime.

struct OXTCapsuleInfo
{
	uint32_t size;
	uint32_t data[3];
};

// Define the needed sections on a platform-by-platform basis.
#if defined(_WINDOWS)

#define PAYLOAD_SECTION_NAME ".payload"
#define PROJECT_SECTION_NAME ".project"

#pragma section(".payload", read, discard)
__declspec(allocate(".payload")) volatile OXTCapsuleInfo OXTpayload = {};
#pragma section(".project", read, discard)
__declspec(allocate(".project")) volatile OXTCapsuleInfo OXTcapsule = {};

#elif defined(_LINUX)

#define PAYLOAD_SECTION_NAME ".payload"
#define PROJECT_SECTION_NAME ".project"

__attribute__((section(".payload"))) volatile OXTCapsuleInfo OXTpayload = {};
__attribute__((section(".project"))) volatile OXTCapsuleInfo OXTcapsule = {};

#elif defined(_MACOSX)

#define PAYLOAD_SECTION_NAME "__PAYLOAD"
#define PROJECT_SECTION_NAME "__PROJECT"

__attribute__((section("__PROJECT,__project"),__used__)) volatile OXTCapsuleInfo OXTcapsule = {};

#endif

////////////////////////////////////////////////////////////////////////////////
//
//  Property tables specific to INSTALLER mode
//

OXTPropertyTable OXTProperty::kModePropertyTable =
{
	0,
	nil,
};

////////////////////////////////////////////////////////////////////////////////
//
//  Implementation of internal payload commands
//

static OXTMiniZipRef s_payload_minizip = nil;

#if defined(_DEBUG) && !defined(_MACOSX)
static void *s_payload_data = nil;
#endif

class OXTInternalPayloadOpen: public OXTStatement
{
public:
	OXTInternalPayloadOpen(void)
	{
		m_filename = nil;
	}

	~OXTInternalPayloadOpen(void)
	{
		delete m_filename;
	}

	Parse_stat parse(OXTScriptPoint& sp)
	{
		initpoint(sp);
		sp . parseexp(False, True, &m_filename);
		return PS_NORMAL;
	}

	void exec_ctxt(OXTExecContext& ctxt)
	{
		// Do nothing if its already open
		if (s_payload_minizip != nil)
			return;
		
		// MM-2011-03-23: Added optional paramater, allowing the payload to be specified by file path.

		const void *t_payload_data;
		t_payload_data = nil;
		uint32_t t_payload_size;

		// MM-2011-03-23: If a file is specified, fetch the payload from the file.
		if (m_filename != nullptr)
		{
            OXTAutoStringRef t_string;
            if (!ctxt.EvalExprAsStringRef(m_filename, EE_UNDEFINED, &t_string))
                return;

            OXTAutoStringRefAsCString t_filename;
            /* UNCHECKED */ t_filename.Lock(*t_string);

			OXTInstallerMapPayload(*t_filename, t_payload_data, t_payload_size);
			if (t_payload_data == nil)
			{
				ctxt . SetTheResultToCString("could not load paylod from file");
				return;
			}
		}

		// MM-2011-03-23: If no payload file specified, then extract payload as before, from installer.
		if (t_payload_data == nil)
		{
#ifdef _MACOSX		
            // Force a reference to the project section to prevent extra-clever
            // optimising linkers from discarding the section.
            (void)OXTcapsule.size;
            
            // On Mac OS X, the payload is in a separate file.
			// MM-2011-03-23: Refactored code to use method call.
			OXTAutoStringRef t_payload_file;
            uindex_t t_last_slash;
            if (!OXTStringLastIndexOfChar(OXTStartupGetEnginePath(), '/', UINDEX_MAX, kOXTCompareExact, t_last_slash))
                t_last_slash = UINDEX_MAX;
            OXTRange t_range = OXTRangeMake(0, t_last_slash);
            /* FRAGILE */ if (OXTStringFormat(&t_payload_file, "%*@/payload", &t_range, OXTStartupGetEnginePath()))
			{
                OXTAutoStringRefAsUTF8String t_utf8_payload_file;
                /* UNCHECKED */ t_utf8_payload_file . Lock(*t_payload_file);
                OXTInstallerMapPayload(*t_utf8_payload_file, t_payload_data, t_payload_size);
				if(t_payload_data == nil)
				{
					ctxt . SetTheResultToCString("could not find payload");
					return;
				}			
			}			
#else
            // Force references to the payload and project sections to prevent
            // extra-clever optimising linkers from discarding the sections.
            (void)OXTpayload.size;
            (void)OXTcapsule.size;
            
			// Search for the payload section - first see if there is a payload
			// section of suitable size; then if in debug mode, try to load a stack
			// via env var.
			OXTCapsuleInfo *t_info;
			t_info = (OXTCapsuleInfo *)OXTExecutableFindSection(PAYLOAD_SECTION_NAME);
			if (t_info != nil && t_info -> size > sizeof(OXTCapsuleInfo))
			{
				t_payload_data = t_info -> data;
				t_payload_size = t_info -> size;
			}
			else
			{
#ifdef _DEBUG
				OXTAutoStringRef t_payload_file;
				OXTAutoDataRef t_payload_dataref;
				/* UNCHECKED */ OXTStringCreateWithCString(getenv("TEST_PAYLOAD"), &t_payload_file);
				/* UNCHECKED */ OXTS_loadbinaryfile(*t_payload_file, &t_payload_dataref);
				if (OXTDataGetLength(*t_payload_dataref) == 0)
				{
					OXTScriptResultSet("could not load payload");
					return;
				}

				if (!OXTMemoryAllocate(OXTDataGetLength(*t_payload_dataref), s_payload_data))
				{
					OXTScriptResultSet("out of memory while loading payload");
					return;
				}

				OXTMemoryCopy(s_payload_data, (void*)OXTDataGetBytePtr(*t_payload_dataref), OXTDataGetLength(*t_payload_dataref));

				t_payload_data = s_payload_data;
				t_payload_size = OXTDataGetLength(*t_payload_dataref);
#else
				OXTScriptResultSet("could not find payload");
				return;
#endif
			}
#endif

		}

		// Open the payload as a minizip
		if (!OXTMiniZipOpen(t_payload_data, t_payload_size, s_payload_minizip))
		{
			ctxt . SetTheResultToCString("could not open payload");
			return;
		}

		// Empty result means success
        ctxt . SetTheResultToEmpty();

		return;
	}

private:
	OXTExpression *m_filename;
};

class OXTInternalPayloadClose: public OXTStatement
{
public:
	OXTInternalPayloadClose(void) {}
	~OXTInternalPayloadClose(void) {}

	void exec_ctxt(OXTExecContext& ctxt)
	{
		// Don't do anything if the payload isn't open
		if (s_payload_minizip == nil)
			return;

		// Close the payload
		OXTMiniZipClose(s_payload_minizip);
		s_payload_minizip = nil;

		OXTInstallerUnmapPayload();

#if defined(_DEBUG) && !defined(_MACOSX)
		OXTMemoryDeallocate(s_payload_data);
#endif

		return;
	}
};

class OXTInternalPayloadList: public OXTStatement
{
public:
	OXTInternalPayloadList(void)
	{
	}
	
	~OXTInternalPayloadList(void)
	{
	}

	Parse_stat parse(OXTScriptPoint& sp)
	{
		initpoint(sp);

		return PS_NORMAL;
	}

	void exec_ctxt(OXTExecContext& ctxt)
	{
		// Don't do anything if the payload isn't open
		if (s_payload_minizip == nil)
		{
			ctxt . SetTheResultToCString("payload not open");
			return;
		}

        OXTListRef t_list;
        /* UNCHECKED */ OXTListCreateMutable('\n', t_list);
		OXTMiniZipListItems(s_payload_minizip, list_items, t_list);
        OXTAutoStringRef t_string;
        /* UNCHECKED */ OXTListCopyAsStringAndRelease(t_list, &t_string);
        ctxt . SetItToValue(*t_string);

		return;
	}

private:
	static bool list_items(void *r_list, OXTStringRef p_item)
	{
        return OXTListAppend((OXTListRef&)r_list, p_item);
	}
};

class OXTInternalPayloadDescribe: public OXTStatement
{
public:
	OXTInternalPayloadDescribe(void)
	{
		m_item_expr = nil;
	}

	~OXTInternalPayloadDescribe(void)
	{
		delete m_item_expr;
	}

	Parse_stat parse(OXTScriptPoint& sp)
	{
		initpoint(sp);

		if (sp . parseexp(False, True, &m_item_expr) != PS_NORMAL)
		{
			sp.adderror(PE_PUT_BADEXP);
			return PS_ERROR;
		}

		return PS_NORMAL;
	}

	void exec_ctxt(OXTExecContext& ctxt)
	{
        OXTAutoStringRef t_name;

        if (!ctxt . EvalExprAsStringRef(m_item_expr, EE_PUT_BADEXP, &t_name))
        {
            return;
        }
        
		if (s_payload_minizip != nil)
		{
			OXTMiniZipItemInfo t_info;
			if (OXTMiniZipDescribeItem(s_payload_minizip, *t_name, t_info))
			{
                OXTAutoStringRef t_string;
				OXTStringFormat(&t_string, ",%u,%u,,%u,", t_info . checksum, t_info . uncompressed_size, t_info . compressed_size);
                
                ctxt.SetTheResultToEmpty();
                ctxt . SetItToValue(*t_string);
			}
			else
            {
                ctxt . SetTheResultToCString("describe failed");
            }
		}
		else
        {
            ctxt . SetTheResultToCString("payload not open");
        }

		return;
	}

private:
	OXTExpression *m_item_expr;
};

class OXTInternalPayloadExtract: public OXTStatement
{
public:
	OXTInternalPayloadExtract(void)
	{
		m_item_expr = nil;
		m_file_expr = nil;
	}

	~OXTInternalPayloadExtract(void)
	{
		delete m_item_expr;
		delete m_file_expr;
	}

	Parse_stat parse(OXTScriptPoint& sp)
	{
		initpoint(sp);

		if (sp . parseexp(False, True, &m_item_expr) != PS_NORMAL)
		{
			sp.adderror(PE_PUT_BADEXP);
			return PS_ERROR;
		}

		if (sp . skip_token(SP_FACTOR, TT_TO, PT_TO) == PS_NORMAL &&
			sp . parseexp(False, True, &m_file_expr) != PS_NORMAL)
		{
			sp.adderror(PE_PUT_BADEXP);
			return PS_ERROR;
		}

		return PS_NORMAL;
	}

	void exec_ctxt(OXTExecContext& ctxt)
	{
		OXTAutoStringRef t_item;
        if (!ctxt . EvalExprAsStringRef(m_item_expr, EE_PUT_BADEXP, &t_item))
            return;
				
		OXTAutoStringRef t_file;
        if (!ctxt . EvalOptionalExprAsStringRef(m_file_expr, kOXTEmptyString, EE_PUT_BADEXP, &t_file))
            return;
		
		if (s_payload_minizip != nil)
		{
			ExtractContext t_context;
			t_context . target = OXTMessagePathGetTarget();
			t_context . name = *t_item;
            if (!ctxt.GetIt()->evalcontainer(ctxt, t_context.var))
                return;
			t_context . stream = nil;

			if (!OXTStringIsEmpty(*t_file))
				t_context . stream = OXTS_open(*t_file, kOXTOpenFileModeWrite, False, False, 0);

			t_context.var.clear();
			if (OXTStringIsEmpty(*t_file) || t_context . stream != nil)
			{
				if (OXTMiniZipExtractItem(s_payload_minizip, t_context . name, extract_item, &t_context))
					ctxt . SetTheResultToEmpty();
				else
					ctxt . SetTheResultToCString("extract failed");
			}
			else
				ctxt . SetTheResultToCString("could not open file");
			
			if (t_context . stream != nil)
				OXTS_close(t_context . stream);
		}
		else
			ctxt . SetTheResultToCString("payload not open");
	}

private:
	struct ExtractContext
	{
		OXTObjectHandle target;
		OXTStringRef name;
		IO_handle stream;
		OXTContainer var;
	};

	static bool extract_item(void *p_context, const void *p_data, uint32_t p_data_length, uint32_t p_data_offset, uint32_t p_data_total)
	{
		ExtractContext *context;
		context = (ExtractContext *)p_context;

		if (context -> stream != nil)
		{
			if (OXTS_write(p_data, p_data_length, 1, context -> stream) != IO_NORMAL)
				return false;
		}
		else
		{
			OXTExecContext ctxt;
			OXTAutoStringRef t_data;
			/* UNCHECKED */ OXTStringCreateWithBytes((const byte_t *)p_data, p_data_length, kOXTStringEncodingNative, false, &t_data);
            context->var.set(ctxt, *t_data, kOXTVariableSetAfter);
		}
        
		if (context->target.IsValid())
		{
			OXTParameter p1, p2, p3;
			p1 . setnext(&p2);
			p2 . setnext(&p3);
			p1 . setvalueref_argument(context -> name);
			p2 . setn_argument(p_data_offset + p_data_length);
			p3 . setn_argument(p_data_total);

			context->target->message(OXTNAME("payloadProgress"), &p1);
		}

		return true;
	}

	OXTExpression *m_item_expr;
	OXTExpression *m_file_expr;
};

class OXTInternalPayloadPatch: public OXTStatement
{
public:
	OXTInternalPayloadPatch(void)
	{
		m_patch_item_expr = nil;
		m_base_item_expr = nil;
		m_output_file_expr = nil;
	}

	~OXTInternalPayloadPatch(void)
	{
		delete m_patch_item_expr;
		delete m_base_item_expr;
		delete m_output_file_expr;
	}

	Parse_stat parse(OXTScriptPoint& sp)
	{
		initpoint(sp);

		if (sp . parseexp(False, True, &m_patch_item_expr) != PS_NORMAL)
			return PS_ERROR;
		if (sp . skip_token(SP_FACTOR, TT_TO, PT_TO) != PS_NORMAL)
			return PS_ERROR;
		if (sp . parseexp(False, True, &m_base_item_expr) != PS_NORMAL)
			return PS_ERROR;
		if (sp . skip_token(SP_FACTOR, TT_PREP, PT_INTO) != PS_NORMAL)
			return PS_ERROR;
		if (sp . parseexp(False, True, &m_output_file_expr) != PS_NORMAL)
			return PS_ERROR;

		return PS_NORMAL;
	}

	void exec_ctxt(OXTExecContext& ctxt)
	{
		bool t_success;
		t_success = true;

		OXTAutoStringRef t_patch_item;
        if (t_success && ctxt . EvalExprAsStringRef(m_patch_item_expr, EE_INTERNAL_PATCH_BADITEM, &t_patch_item))
			t_success = true;
		else
			t_success = false;

		OXTAutoStringRef t_base_item;

		if (t_success && ctxt . EvalExprAsStringRef(m_base_item_expr, EE_INTERNAL_BASE_BADITEM, &t_base_item))
			t_success = true;
		else
			t_success = false;

		OXTAutoStringRef t_output_filename;
		if (t_success && ctxt . EvalExprAsStringRef(m_output_file_expr, EE_OUTPUT_BADFILENAME, &t_output_filename))
			t_success = true;
		else
			t_success = false;

		if (s_payload_minizip != nil)
		{
			void *t_patch_data;
			uint32_t t_patch_data_size;
			t_patch_data = nil;
			if (t_success)
				t_success = OXTMiniZipExtractItemToMemory(s_payload_minizip, *t_patch_item, t_patch_data, t_patch_data_size);

			void *t_base_data;
			uint32_t t_base_data_size;
			t_base_data = nil;
			if (t_success)
				t_success = OXTMiniZipExtractItemToMemory(s_payload_minizip, *t_base_item, t_base_data, t_base_data_size);

			IO_handle t_output_handle;
			t_output_handle = nil;
			if (t_success)
			{
				t_output_handle = OXTS_open(*t_output_filename, kOXTOpenFileModeWrite, False, False, 0);
				if (t_output_handle == nil)
					t_success = false;
			}

			if (t_success)
			{
				InputStream t_patch_stream, t_base_stream;
				OutputStream t_output_stream;
				t_patch_stream . data = t_patch_data;
				t_patch_stream . data_size = t_patch_data_size;
				t_patch_stream . data_ptr = 0;
				t_base_stream . data = t_base_data;
				t_base_stream . data_size = t_base_data_size;
				t_base_stream . data_ptr = 0;
				t_output_stream . handle = t_output_handle;
				t_success = OXTBsDiffApply(&t_patch_stream, &t_base_stream, &t_output_stream);
			}

			if (!t_success)
				ctxt . SetTheResultToCString("patch failed");

			if (t_output_handle != nil)
				OXTS_close(t_output_handle);

			OXTMemoryDeallocate(t_base_data);
			OXTMemoryDeallocate(t_patch_data);
		}
		else
			ctxt . SetTheResultToCString("payload not open");

		return;
	}

private:
	struct InputStream: public OXTBsDiffInputStream
	{
		void *data;
		uint32_t data_size;
		uint32_t data_ptr;

		bool Measure(uint32_t& r_size)
		{
			r_size = data_size;
			return true;
		}

		bool ReadInt32(int32_t& r_value)
		{
			if (data_size - data_ptr < 4)
				return false;

			OXTMemoryCopy(&r_value, (char *)data + data_ptr, 4);
			r_value = (int32_t)OXTSwapInt32NetworkToHost(r_value);

			data_ptr += 4;

			return true;
		}

		bool ReadBytes(void *p_buffer, uint32_t p_count)
		{
			if (data_size - data_ptr < p_count)
				return false;

			OXTMemoryCopy(p_buffer, (char *)data + data_ptr, p_count);
			data_ptr += p_count;

			return true;
		}
	};

	struct OutputStream: public OXTBsDiffOutputStream
	{
		IO_handle handle;

		bool Rewind(void)
		{
			return OXTS_seek_set(handle, 0) == IO_NORMAL;
		}

		bool WriteBytes(const void *buffer, uint32_t count)
		{
			return IO_write(buffer, 1, count, handle) == IO_NORMAL;
		}

		bool WriteInt32(int32_t value)
		{
			return IO_write_int4(value, handle) == IO_NORMAL;
		}
	};

	OXTExpression *m_patch_item_expr;
	OXTExpression *m_base_item_expr;
	OXTExpression *m_output_file_expr;
};

////////////////////////////////////////////////////////////////////////////////

typedef bool (*OXTSystemListProcessesCallback)(void *context, uint32_t id, OXTStringRef path, OXTStringRef description);
typedef bool (*OXTSystemListProcessModulesCallback)(void *context, OXTStringRef path);

bool OXTSystemListProcesses(OXTSystemListProcessesCallback p_callback, void* p_context);
bool OXTSystemListProcessModules(uint32_t p_process_id, OXTSystemListProcessModulesCallback p_callback, void *p_context);

class OXTInternalListTasksWithModule: public OXTStatement
{
public:
	OXTInternalListTasksWithModule(void)
	{
		m_module = nil;
	}

	~OXTInternalListTasksWithModule(void)
	{
		delete m_module;
	}

	Parse_stat parse(OXTScriptPoint& sp)
	{
		initpoint(sp);

		if (sp . parseexp(False, True, &m_module) != PS_NORMAL)
			return PS_ERROR;

		return PS_NORMAL;
	}
    
    
    void exec_ctxt(OXTExecContext& ctxt)
	{
        OXTAutoStringRef t_module_str;
        if (!ctxt . EvalExprAsStringRef(m_module, EE_INTERNAL_TASKS_BADMODULE, &t_module_str))
            return;
        
		State t_state;
		t_state . module = *t_module_str;
		/* UNCHECKED */ OXTListCreateMutable('\n', t_state.list);
    
		OXTSystemListProcesses(ListProcessCallback, &t_state);
        
		ctxt . SetTheResultToValue(t_state.list);
	}
    
private:
	OXTExpression *m_module;

	struct State
	{
		OXTStringRef module;
		OXTListRef list;
		bool found;
	};

	static bool ListProcessModulesCallback(void *p_state, OXTStringRef p_module)
	{
		State *state;
		state = (State *)p_state;
        state -> found = OXTStringIsEqualTo(state -> module, p_module, kOXTStringOptionCompareCaseless);
		return !state -> found;
	}

	static bool ListProcessCallback(void *p_state, uint32_t p_id, OXTStringRef p_path, OXTStringRef p_desc)
	{
		State *state;
		state = (State *)p_state;
		state -> found = false;
		OXTSystemListProcessModules(p_id, ListProcessModulesCallback, state);
		if (state -> found)
		{
            OXTListAppendFormat(state ->list, "%@,%@", p_path, p_desc);
        }

		return true;
	}
};

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemCanDeleteKey(OXTStringRef key);
bool OXTSystemCanDeleteFile(OXTStringRef file);

class OXTInternalCanDeleteKey: public OXTStatement
{
public:
	OXTInternalCanDeleteKey(void)
	{
		m_key = nil;
	}

	~OXTInternalCanDeleteKey(void)
	{
		delete m_key;
	}

	Parse_stat parse(OXTScriptPoint& sp)
	{
		initpoint(sp);

		if (sp . parseexp(False, True, &m_key) != PS_NORMAL)
			return PS_ERROR;

		return PS_NORMAL;
	}

	void exec_ctxt(OXTExecContext& ctxt)
	{
        OXTAutoStringRef t_string;
        if (!ctxt . EvalExprAsStringRef(m_key, EE_INTERNAL_DELETE_BADKEY, &t_string))
            return;
        
        OXTScriptResultSetValue(OXTSystemCanDeleteKey(*t_string) == true ? kOXTTrue : kOXTFalse);

		return;
	}

private:
	OXTExpression *m_key;
};

class OXTInternalCanDeleteFile: public OXTStatement
{
public:
	OXTInternalCanDeleteFile(void)
	{
		m_file = nil;
	}

	~OXTInternalCanDeleteFile(void)
	{
		delete m_file;
	}

	Parse_stat parse(OXTScriptPoint& sp)
	{
		initpoint(sp);

		if (sp . parseexp(False, True, &m_file) != PS_NORMAL)
			return PS_ERROR;

		return PS_NORMAL;
	}

    
    void exec_ctxt(OXTExecContext& ctxt)
	{
        OXTAutoStringRef t_string;
        if (!ctxt . EvalExprAsStringRef(m_file, EE_INTERNAL_DELETE_BADFILENAME, &t_string))
            return;

        OXTScriptResultSetValue(OXTSystemCanDeleteFile(*t_string) == true ? kOXTTrue : kOXTFalse);
        
		return;
	}

private:
	OXTExpression *m_file;
};

////////////////////////////////////////////////////////////////////////////////

// MM-2011-03-16: Added internal verb bounce.  On OS X this makes the doc icon bounce.  Not implemented on Windows or Linux.
void OXTSystemRequestUserAttention(void);
void OXTSystemCancelRequestUserAttention(void);

class OXTInternalRequestUserAttention: public OXTStatement
{
public:
	Parse_stat parse(OXTScriptPoint& sp)
	{
		return PS_NORMAL;
	}
	
	void exec_ctxt(OXTExecContext& ctxt)
	{
		OXTSystemRequestUserAttention();
		return;
	}	
};

class OXTInternalCancelRequestUserAttention: public OXTStatement
{
public:	
	Parse_stat parse(OXTScriptPoint& sp)
	{
		return PS_NORMAL;
	}
	
	void exec_ctxt(OXTExecContext& ctxt)
	{
		OXTSystemCancelRequestUserAttention();
		return;
	}	
};

// MM-2011-03-24: Added internal verb showBalloon. Takes two params, a title and a message.
// On Windows, this displays a balloon above the taskbar icon (if there is one). Not yet implemented on OS X and Linux.
void OXTSystemBalloonNotification(OXTStringRef , OXTStringRef);

class OXTInternalBalloonNotification: public OXTStatement
{
public:
	OXTInternalBalloonNotification(void)
	{
		m_title = nil;
		m_message = nil;
	}

	~OXTInternalBalloonNotification(void)
	{
		delete m_title;
		delete m_message;
	}

	Parse_stat parse(OXTScriptPoint& sp)
	{
		initpoint(sp);
		if (sp . parseexp(False, True, &m_title) != PS_NORMAL)
			return PS_ERROR;
		if (sp . parseexp(False, True, &m_message) != PS_NORMAL)
			return PS_ERROR;
		return PS_NORMAL;
	}
	
	void exec_ctxt(OXTExecContext& ctxt)
	{
        OXTAutoStringRef t_title;
        if (!ctxt . EvalOptionalExprAsNullableStringRef(m_title, EE_UNDEFINED, &t_title))
            return;
    
        OXTAutoStringRef t_message;
        if (!ctxt . EvalOptionalExprAsNullableStringRef(m_message, EE_UNDEFINED, &t_message))
            return;
		
		OXTSystemBalloonNotification(*t_title, *t_message);
		return ;
	}

private:
	OXTExpression *m_title;
	OXTExpression *m_message;
};

////////////////////////////////////////////////////////////////////////////////

// Small helper template
template<class T> inline OXTStatement *class_factory(void) { return new T; }

// The internal verb table used by the '_internal' command
OXTInternalVerbInfo OXTinternalverbs[] =
{
	{ "payload", "open", class_factory<OXTInternalPayloadOpen> },
	{ "payload", "close", class_factory<OXTInternalPayloadClose> },
	{ "payload", "list", class_factory<OXTInternalPayloadList> },
	{ "payload", "describe", class_factory<OXTInternalPayloadDescribe> },
	{ "payload", "extract", class_factory<OXTInternalPayloadExtract> },
	{ "payload", "patch", class_factory<OXTInternalPayloadPatch> },
	{ "listTasksWithModule", nil, class_factory<OXTInternalListTasksWithModule> },
	{ "canDeleteKey", nil, class_factory<OXTInternalCanDeleteKey> },
	{ "canDeleteFile", nil, class_factory<OXTInternalCanDeleteFile> },
	{ "bounce", nil, class_factory<OXTInternalRequestUserAttention> },
	{ "bounceCancel", nil, class_factory<OXTInternalCancelRequestUserAttention> },
	{ "showBalloon", nil, class_factory<OXTInternalBalloonNotification> },
	{ nil, nil, nil }
};

////////////////////////////////////////////////////////////////////////////////
//
//  Implementation of OXTDispatch::startup method for INSTALLER mode.
//

extern IO_stat readheader(IO_handle& stream, char *version);
extern void send_startup_message(bool p_do_relaunch = true);

// This structure contains the information we collect from reading in the
// project.
struct OXTStandaloneCapsuleInfo
{
	uint32_t origin;
	OXTStack *stack;
	bool done;
};

bool OXTStandaloneCapsuleCallback(void *p_self, const uint8_t *p_digest, OXTCapsuleSectionType p_type, uint32_t p_length, IO_handle p_stream)
{
	OXTStandaloneCapsuleInfo *self;
	self = static_cast<OXTStandaloneCapsuleInfo *>(p_self);

	// If we've already seen the epilogue, we are done.
	if (self -> done)
	{
		OXTScriptResultSet("unexpected data encountered");
		return false;
	}

	switch(p_type)
	{
	case kOXTCapsuleSectionTypeEpilogue:
		self -> done = true;
		break;

	case kOXTCapsuleSectionTypePrologue:
	{
		OXTCapsulePrologueSection t_prologue;
		if (IO_read(&t_prologue, sizeof(t_prologue), p_stream) != IO_NORMAL)
		{
			OXTScriptResultSet("failed to read project prologue");
			return false;
		}
	}
	break;

	case kOXTCapsuleSectionTypeMainStack:
		if (OXTdispatcher -> readstartupstack(p_stream, self -> stack) != IO_NORMAL)
		{
			OXTScriptResultSet("failed to read project stack");
			return false;
		}
            
        // MW-2012-10-25: [[ Bug ]] Make sure we set these to the main stack so that
        //   the startup script and such work.
        OXTDefaultStackSetForGood(self -> stack);
	break;
            
    case kOXTCapsuleSectionTypeScriptOnlyMainStack:
        if (OXTdispatcher -> readscriptonlystartupstack(p_stream, p_length, self -> stack) != IO_NORMAL)
        {
            OXTScriptResultSet("failed to read project stack");
            return false;
        }
        
        // MW-2012-10-25: [[ Bug ]] Make sure we set these to the main stack so that
        //   the startup script and such work.
        OXTDefaultStackSetForGood(self -> stack);
        break;

	case kOXTCapsuleSectionTypeDigest:
		uint8_t t_read_digest[16];
		if (IO_read(t_read_digest, 16, p_stream) != IO_NORMAL)
		{
			OXTScriptResultSet("failed to read project checksum");
			return false;
		}
		if (memcmp(t_read_digest, p_digest, 16) != 0)
		{
			OXTScriptResultSet("project checksum mismatch");
			return false;
		}
		break;
            
    case kOXTCapsuleSectionTypeStartupScript:
    {
        char *t_script;
        t_script = new (nothrow) char[p_length];
        if (IO_read(t_script, p_length, p_stream) != IO_NORMAL)
        {
            OXTScriptResultSet("failed to read startup script");
            return false;
        }
            
        // Execute the startup script at this point since we have loaded
        // all stacks.
        OXTAutoStringRef t_script_str;
        /* UNCHECKED */ OXTStringCreateWithCString(t_script, &t_script_str);
        self -> stack -> domess(*t_script_str);

        delete[] t_script;
        }
        break;
			
    case kOXTCapsuleSectionTypeAuxiliaryStack:
    {
        OXTStack *t_aux_stack;
        const char *t_result;
        if (OXTdispatcher -> trytoreadbinarystack(kOXTEmptyString,
                                                 kOXTEmptyString,
                                                 p_stream, nullptr,
                                                 t_aux_stack, t_result) != IO_NORMAL)
        {
            OXTScriptResultSet("failed to read auxillary stack");
            return false;
        }
        OXTdispatcher -> processstack(kOXTEmptyString, t_aux_stack);
    }
        break;
            
    case kOXTCapsuleSectionTypeScriptOnlyAuxiliaryStack:
    {
        OXTStack *t_aux_stack;
        const char *t_result;
        if (OXTdispatcher -> trytoreadscriptonlystackofsize(kOXTEmptyString,
                                                           p_stream,
                                                           p_length,
                                                           nullptr,
                                                           t_aux_stack,
                                                           t_result)
            != IO_NORMAL)
        {
            OXTScriptResultSet("failed to read auxillary stack");
            return false;
        }
        OXTdispatcher -> processstack(kOXTEmptyString, t_aux_stack);
    }
        break;
			
	case kOXTCapsuleSectionTypeLicense:
	{
		// Just read the license info and ignore it in installer mode.
		uint8_t t_class;
        OXTAutoValueRef t_addons;
        if (IO_read(&t_class, 1, p_stream) != IO_NORMAL ||
            (p_length > 1 && IO_read_valueref_new(&t_addons, p_stream) != IO_NORMAL))
		{
			OXTScriptResultSet("failed to read license");
			return false;
		}
	}
		break;
			
	default:
		OXTScriptResultSet("unrecognized section encountered");
		return false;
	}
	
	return true;
}

IO_stat OXTDispatch::startup(void)
{
    char *t_mccmd;
    /* UNCHECKED */ OXTStringConvertToCString(OXTStartupGetEnginePath(), t_mccmd);
	startdir = OXTS_getcurdir();
	enginedir = t_mccmd;
	char *eptr = strrchr(enginedir, PATH_SEPARATOR);
	if (eptr != NULL)
		*eptr = '\0';
	else
		*enginedir = '\0';
	
	// set up image cache before the first stack is opened
	OXTCachedImageRep::init();
	
	// This little snippet of code allows an easy way to attach VS to a standalone
	// instance to debug startup.
#ifdef _DEBUG
#ifdef _WINDOWS
	if (getenv("TEST_BREAK") != nil)
	{
		while(!IsDebuggerPresent())
			Sleep(50);
		Sleep(250);
		DebugBreak();
	}
#endif
#endif

	// Lookup the name of the project section - if this can't be found there's
	// something up with the exe.
	OXTCapsuleInfo *t_project_info;
	t_project_info = (OXTCapsuleInfo *)OXTExecutableFindSection(PROJECT_SECTION_NAME);
	if (t_project_info == nil || t_project_info -> size <= sizeof(OXTCapsuleInfo))
	{
#if DEBUG_INSTALLER_STARTUP
        char *openpath = t_mccmd; //point to the path of the engine
        OXTStack *t_stack;
		IO_handle t_stream;
		t_stream = OXTS_open(getenv("TEST_STACK"), IO_READ_MODE, False, False, 0);
		if (OXTdispatcher -> readstartupstack(t_stream, t_stack) != IO_NORMAL)
		{
			OXTScriptResultSet("failed to read installer stack");
			return IO_ERROR;
		}
		OXTS_close(t_stream);
		
		OXTAutoStringRef t_path;
		/* UNCHECKED */ OXTStringCreateWithCString(openpath, &t_path);
		OXTStartupSetEnginePath(*t_path);
		OXTDefaultStackSetForGood(t_stack);
		
		t_stack -> extraopen(false);
		
        OXTdispatcher->resolveparentscripts();
        
		OXTscreen->resetcursors();
		OXTImage::init();
		send_startup_message();
		if (!OXTEngineIsQuitting())
			t_stack -> open();

		return IO_NORMAL;
#else
		OXTScriptResultSet("installer corrupted");
		return IO_ERROR;
#endif
	}
	
	// The info structure that will be filled in while parsing the capsule.
	OXTStandaloneCapsuleInfo t_info;
	memset(&t_info, 0, sizeof(OXTStandaloneCapsuleInfo));

	// Create a capsule and fill with the standalone data
	OXTCapsuleRef t_capsule;
	t_capsule = nil;
	if (!OXTCapsuleOpen(OXTStandaloneCapsuleCallback, &t_info, t_capsule))
		return IO_ERROR;

	// Decide where to fill from, depending on whether the project data was
	// spilled or not.
	if (((t_project_info -> size) & (1U << 31)) == 0)
	{
		// Capsule is not spilled - just use the project section.
		if (!OXTCapsuleFillNoCopy(t_capsule, (const void *)&t_project_info -> data, t_project_info -> size - 4, true))
		{
			OXTCapsuleClose(t_capsule);
			return IO_ERROR;
		}
	}
    else
    {
        // Capsule is spilled fill from:
        //   0..2044 from project section
        //   spill file
        //   rest from project section
        OXTAutoStringRef t_spill;
        /* UNCHECKED */ OXTStringFormat(&t_spill, "%@.dat", OXTStartupGetEnginePath());
        if (!OXTCapsuleFillFromFile(t_capsule, *t_spill, 0, true))
        {
            OXTCapsuleClose(t_capsule);
            return IO_ERROR;
        }
    }

	// Process the capsule
	if (!OXTCapsuleProcess(t_capsule))
	{
		OXTCapsuleClose(t_capsule);
		return IO_ERROR;
	}

	OXTDefaultStackSetForGood(t_info . stack);
	OXTCapsuleClose(t_capsule);

	t_info . stack -> extraopen(false);
    
    OXTdispatcher->resolveparentscripts();
    
	OXTscreen->resetcursors();
	OXTTemplatesGetImage()->init();
	send_startup_message();
	if (!OXTEngineIsQuitting())
		t_info . stack -> open();

	return IO_NORMAL;
}

////////////////////////////////////////////////////////////////////////////////
//
//  Implementation of mode hooks for INSTALLER mode.
//

// In standalone mode, the standalone stack built into the engine cannot
// be saved.
IO_stat OXTModeCheckSaveStack(OXTStack *sptr, const OXTStringRef filename)
{
	if (sptr == OXTdispatcher -> getstacks())
	{
		OXTScriptResultSet("can't save into installer");
		return IO_ERROR;
	}

	return IO_NORMAL;
}

// In installer mode, we say what went wrong.
void OXTModeGetStartupErrorMessage(OXTStringRef p_reason, OXTStringRef& r_caption, OXTStringRef& r_text)
{
	r_caption = OXTValueRetain(OXTSTR("Initialization Error"));
	r_text = OXTValueRetain(p_reason);
}

OXTStatement *OXTModeNewCommand(int2 which)
{
	return NULL;
}

OXTExpression *OXTModeNewFunction(int2 which)
{
	return NULL;
}

bool OXTModeShouldQueueOpeningStacks(void)
{
	return OXTscreen == NULL;
}

Window OXTModeGetParentWindow(void)
{
	Window t_window;
	t_window = OXTDefaultStackGet() -> getwindow();
	if (t_window == NULL && OXTTopStackGet() != nil)
		t_window = OXTTopStackGet() -> getwindow();
	return t_window;
}

void OXTModeQueueEvents(void)
{
}

void OXTModeActivateIme(OXTStack *p_stack, bool p_activate)
{
	OXTscreen -> activateIME(p_activate);
}

void OXTModeConfigureIme(OXTStack *p_stack, bool p_enabled, int32_t x, int32_t y)
{
	if (!p_enabled)
		OXTscreen -> clearIME(p_stack -> getwindow());
    else
        OXTscreen -> configureIME(x, y);
}

// Pixel scaling can be enabled in the installer
bool OXTModeCanEnablePixelScaling()
{
	return true;
}

// IM-2014-08-08: [[ Bug 12372 ]] Pixel scaling is enabled for the installer
bool OXTModeGetPixelScalingEnabled(void)
{
	return true;
}

void OXTModeFinalize(void)
{
    
}

////////////////////////////////////////////////////////////////////////////////
//
//  Implementation of remote dialog methods
//

