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

#ifndef __OXT_SCRIPT_PRIVATE__
#define __OXT_SCRIPT_PRIVATE__

#include <stdlib.h>
#include "libscript/script.h"

// Win32 doesn't have the "__func__" macro
#ifdef _WIN32
#define __func__ __FUNCTION__
#endif

////////////////////////////////////////////////////////////////////////////////

extern OXTTypeInfoRef kOXTScriptVariableUsedBeforeAssignedErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptInvalidReturnValueErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptInvalidVariableValueErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptInvalidArgumentValueErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptNotABooleanValueErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptNotAStringValueErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptWrongNumberOfArgumentsErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptForeignHandlerBindingErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptMultiInvokeBindingErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptNoMatchingHandlerErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptCannotSetReadOnlyPropertyErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptPropertyUsedBeforeAssignedErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptInvalidPropertyValueErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptNotAHandlerValueErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptPropertyNotFoundErrorTypeInfo;
extern OXTTypeInfoRef kOXTScriptHandlerNotFoundErrorTypeInfo;

////////////////////////////////////////////////////////////////////////////////

OXTSLibraryRef OXTScriptGetLibrary(void);
bool OXTScriptLoadLibrary(OXTScriptModuleRef module, OXTStringRef name, OXTSLibraryRef& r_path);

// Whether there is so little left of the stack of the C functions that no handler is to
// be called from one of them. (False where whoever uses this library doesn't say)
bool OXTScriptIsCallStackNearlyFull(void);

////////////////////////////////////////////////////////////////////////////////

enum OXTScriptObjectKind
{
    kOXTScriptObjectKindNone,
    kOXTScriptObjectKindPackage,
    kOXTScriptObjectKindModule,
    kOXTScriptObjectKindInstance,
};

struct OXTScriptObject
{
#ifndef NDEBUG
    uint32_t __object_marker__;
#endif
    uint32_t references;
    OXTScriptObjectKind kind;
};

bool OXTScriptCreateObject(OXTScriptObjectKind kind, size_t size, OXTScriptObject*& r_object);
void OXTScriptDestroyObject(OXTScriptObject *object);

template <typename ScriptObjectType>
bool OXTScriptCreateObject(OXTScriptObjectKind kind, ScriptObjectType*& r_object)
{
    OXTScriptObject* t_new = nullptr;
    if (!OXTScriptCreateObject(kind, sizeof(ScriptObjectType), t_new))
        return false;
    r_object = reinterpret_cast<ScriptObjectType*>(t_new);
    return true;
}

OXTScriptObject *OXTScriptRetainObject(OXTScriptObject *object);
void OXTScriptReleaseObject(OXTScriptObject *object);
uint32_t OXTScriptGetRetainCountOfObject(OXTScriptObject *object);

void OXTScriptReleaseObjectArray(OXTScriptObject **elements, uindex_t count);

template<typename T> inline void OXTScriptReleaseArray(T **elements, uindex_t count)
{
    OXTScriptReleaseObjectArray((OXTScriptObject **)elements, count);
}

#ifndef NDEBUG

#define __OXTSCRIPTOBJECT_MARKER__ 0xFEDEFECE

extern void __OXTScriptValidateObjectFailed__(OXTScriptObject *object, const char *function, const char *file, int line);
extern void __OXTScriptValidateObjectAndKindFailed__(OXTScriptObject *object, OXTScriptObjectKind kind, const char *function, const char *file, int line);
extern void __OXTScriptAssertFailed__(const char *label, const char *expr, const char *function, const char *file, int line);

#define __OXTScriptValidateObject__(obj) (((obj) == nil || (obj) -> __object_marker__ != __OXTSCRIPTOBJECT_MARKER__) ? __OXTScriptValidateObjectFailed__((obj), __func__, __FILE__, __LINE__) : (void)0)
#define __OXTScriptValidateObjectAndKind__(obj, m_kind) (((obj) == nil || (obj) -> __object_marker__ != __OXTSCRIPTOBJECT_MARKER__) || (obj) -> kind != (m_kind) ? __OXTScriptValidateObjectAndKindFailed__((obj), m_kind, __func__, __FILE__, __LINE__) : (void)0)
#define __OXTScriptAssert__(expr, label) ((!(expr)) ? __OXTScriptAssertFailed__(label, #expr, __func__, __FILE__, __LINE__) : (void)0)
#define __OXTScriptUnreachable__(label) (__OXTScriptAssert__(false, (label)))

#else

#define __OXTScriptValidateObject__(obj) do { } while (false)
#define __OXTScriptValidateObjectAndKind__(obj, kind) do { } while (false)
#define __OXTScriptAssert__(expr, label) OXTAssert(expr)
#define __OXTScriptUnreachable__(label) OXTAssert(false)

#endif

////////////////////////////////////////////////////////////////////////////////

struct OXTScriptPackage: public OXTScriptObject
{
    // The filename of the package - this file has to remain around whilst the package
    // is loaded otherwise bad things happen (the user of the library has to guarantee this).
    OXTStringRef filename;

    // The name of the package.
    OXTNameRef name;
    
    // The list of modules that make up this package.
    OXTScriptModuleRef *modules;
    uindex_t module_count;
};

void OXTScriptDestroyPackage(OXTScriptPackageRef package);

////////////////////////////////////////////////////////////////////////////////

enum OXTScriptTypeKind
{
    kOXTScriptTypeKindDefined,
    kOXTScriptTypeKindForeign,
    kOXTScriptTypeKindOptional,
    kOXTScriptTypeKindHandler,
    kOXTScriptTypeKindRecord,
    kOXTScriptTypeKindForeignHandler,
};

struct OXTScriptType
{
    OXTScriptTypeKind kind;
    
    // (computed)
    OXTTypeInfoRef typeinfo;
};

struct OXTScriptDefinedType: public OXTScriptType
{
    uindex_t index;
};

struct OXTScriptForeignType: public OXTScriptType
{
    OXTStringRef binding;
};

struct OXTScriptOptionalType: public OXTScriptType
{
    uindex_t type;
};

struct OXTScriptHandlerTypeParameter
{
    OXTScriptHandlerTypeParameterMode mode;
    uindex_t type;

	/* Translate the mode of this parameter from a
	 * OXTScriptHandlerTypeParameterMode to an
	 * OXTHandlerTypeFieldMode. */
	inline OXTHandlerTypeFieldMode GetFieldMode() const
	{
		switch (mode)
		{
		case kOXTScriptHandlerTypeParameterModeIn:
			return kOXTHandlerTypeFieldModeIn;
		case kOXTScriptHandlerTypeParameterModeOut:
			return kOXTHandlerTypeFieldModeOut;
		case kOXTScriptHandlerTypeParameterModeInOut:
			return kOXTHandlerTypeFieldModeInOut;
		case kOXTScriptHandlerTypeParameterModeVariadic:
			return kOXTHandlerTypeFieldModeVariadic;
		default:
			OXTUnreachableReturn(kOXTHandlerTypeFieldModeIn);
		}
	}
};

struct OXTScriptHandlerType: public OXTScriptType
{
    OXTScriptHandlerTypeParameter *parameters;
    uindex_t parameter_count;
    uindex_t return_type;
    
    // This information can be stripped.
    OXTNameRef *parameter_names;
    uindex_t parameter_name_count;
};

struct OXTScriptRecordTypeField
{
    OXTNameRef name;
    uindex_t type;
};

struct OXTScriptRecordType: public OXTScriptType
{
    OXTScriptRecordTypeField *fields;
    uindex_t field_count;
};

////////////////////////////////////////////////////////////////////////////////

struct OXTScriptDefinition;

struct OXTScriptExportedDefinition
{
    OXTNameRef name;
    uindex_t index;
};

struct OXTScriptDependency
{
    OXTNameRef name;
    uindex_t version;
    
    // The resolved instance - not pickled
    OXTScriptInstanceRef instance;
};

struct OXTScriptSyntaxMethod
{
    uindex_t handler;
    uindex_t *arguments;
    uindex_t argument_count;
};

struct OXTScriptImportedDefinition
{
    uindex_t module;
    OXTScriptDefinitionKind kind;
    OXTNameRef name;
    
    // The module the definition resides in.
    OXTScriptModuleRef resolved_module;
    // The resolved definition - not pickled
    OXTScriptDefinition *resolved_definition;
};

struct OXTScriptPosition
{
    uindex_t address;
    uindex_t file;
    uindex_t line;
};

struct OXTScriptDefinition
{
    OXTScriptDefinitionKind kind;
};

struct OXTScriptExternalDefinition: public OXTScriptDefinition
{
    uindex_t index;
};

struct OXTScriptTypeDefinition: public OXTScriptDefinition
{
    uindex_t type;
};

struct OXTScriptConstantDefinition: public OXTScriptDefinition
{
	uindex_t value;
};

struct OXTScriptVariableDefinition: public OXTScriptDefinition
{
	uindex_t type;
    
    // (computed) The index of the variable in an instance's slot table - not pickled
	uindex_t slot_index;
};

struct OXTScriptCommonHandlerDefinition: public OXTScriptDefinition
{
    uindex_t type;
};

struct OXTScriptHandlerDefinition: public OXTScriptCommonHandlerDefinition
{
    uindex_t *local_types;
    uindex_t local_type_count;
    
    OXTNameRef *local_names;
    uindex_t local_name_count;
    
	uindex_t start_address;
	uindex_t finish_address;
    
    OXTScriptHandlerAttributes attributes;
    
    // The number of slots required in a frame in order to execute this handler - computed.
    uindex_t slot_count;
};

struct OXTScriptDefinitionGroupDefinition: public OXTScriptDefinition
{
    uindex_t *handlers;
    uindex_t handler_count;
};

struct OXTScriptSyntaxDefinition: public OXTScriptDefinition
{
    // The number of inputs.
    uindex_t variable_count;
    
    // The list of methods.
    OXTScriptSyntaxMethod *methods;
    uindex_t method_count;
};

struct OXTScriptForeignHandlerDefinition: public OXTScriptCommonHandlerDefinition
{
    OXTStringRef binding;
    
    // Bound function information - not pickled.
    OXTScriptForeignHandlerLanguage language : 8;
    OXTScriptThreadAffinity thread_affinity : 8;
    union
    {
        struct
        {
            void *function;
            void *function_cif;
        } c;
        struct
        {
            void *function;
        } builtin_c;
        struct
        {
            OXTScriptForeignHandlerObjcCallType call_type : 8;
            void *objc_class;
            void *objc_selector;
            void *function_cif;
        } objc;
        struct
        {
            OXTNameRef class_name;
            void *method_id;
            int call_type : 8;
        } java;
    };
};

struct OXTScriptPropertyDefinition: public OXTScriptDefinition
{
	uindex_t getter;
	uindex_t setter;
};

struct OXTScriptEventDefinition: public OXTScriptDefinition
{
	uindex_t type;
};

OXTScriptVariableDefinition *OXTScriptDefinitionAsVariable(OXTScriptDefinition *definition);
OXTScriptHandlerDefinition *OXTScriptDefinitionAsHandler(OXTScriptDefinition *definition);
OXTScriptForeignHandlerDefinition *OXTScriptDefinitionAsForeignHandler(OXTScriptDefinition *definition);

////////////////////////////////////////////////////////////////////////////////

struct OXTScriptModule: public OXTScriptObject
{
    // The owning package - not pickled
    OXTScriptPackageRef package;
    
    // The type of module.
    OXTScriptModuleKind module_kind;
    
    // The name of the module (value_pool)
    OXTNameRef name;
    
    // The list of dependencies (value_pool)
    OXTScriptDependency *dependencies;
    uindex_t dependency_count;
    
    // The value pool for the module - this holds references to all the constants
    // used in the module structure.
    OXTValueRef *values;
    uindex_t value_count;
    
    // The type pool for the module - this abstracts typeinfo so that
    // they can refer to definitions.
    OXTScriptType **types;
    uindex_t type_count;
    
    // The exported definitions. This is a list of all public definitions mapping name to
    // index.
    OXTScriptExportedDefinition *exported_definitions;
    uindex_t exported_definition_count;
    
    // The imported definitions. This is a list of all public definitions imported from
    // another module.
    OXTScriptImportedDefinition *imported_definitions;
    uindex_t imported_definition_count;
    
    // The definition list. This is a table of all definitions in the module that
    // are referenced whether through export, or internally.
    OXTScriptDefinition **definitions;
    uindex_t definition_count;
    
    // The bytecode used by the module.
    uint8_t *bytecode;
    uindex_t bytecode_count;
    
    // The following information may not be present if debugging info has been
    // stripped.
    OXTNameRef *definition_names;
    uindex_t definition_name_count;
    OXTNameRef *source_files;
    uindex_t source_file_count;
    OXTScriptPosition *positions;
    uindex_t position_count;
    
    // After a module has been validated and had its dependencies resolved, this
    // var is true - not pickled
    bool is_usable : 1;
    // During the check for usability, this var is true - not pickled
    bool is_in_usable_check : 1;
    // The module is licensed for use - not pickled
    bool licensed : 1;

    // (computed) The number of slots needed by an instance - not pickled
    uindex_t slot_count;
    
    // If this is a non-widget module, then it only has one instance - not pickled
    OXTScriptInstanceRef shared_instance;
    
    // This is the module-chain link. We keep a linked list of all modules in memory
    // with unique names -- not pickled.
    OXTScriptModule *next_module;
    
    // These are the native code initializer/finalizer (if any) -- not pickled
    bool (*initializer)(void);
    void (*finalizer)(void);
    
    // This is the ordinal mapping array (if any) -- not pickled
    void **builtins;
    
    // This is a map from library name used in the module to OXTSLibraryRef
    // all foreign handler definitions which have the same library string share
    // a single OXTSLibraryRef -- not pickled
    OXTArrayRef libraries;
};

bool OXTScriptWriteRawModule(OXTStreamRef stream, OXTScriptModule *module);
void OXTScriptReleaseRawModule(OXTScriptModule *module);

// Whether the bytecode of a handler of the module can be run, and how many registers it
// takes. (An error is only pending if it couldn't be found out)
bool OXTScriptValidateHandlerBytecode(OXTScriptModuleRef module, OXTScriptHandlerDefinition *handler, uindex_t parameter_count, uindex_t& r_register_count);

void OXTScriptDestroyModule(OXTScriptModuleRef module);

bool OXTScriptLookupPropertyDefinitionInModule(OXTScriptModuleRef module, OXTNameRef property, OXTScriptPropertyDefinition*& r_definition);
bool OXTScriptLookupHandlerDefinitionInModule(OXTScriptModuleRef module, OXTNameRef handler, OXTScriptHandlerDefinition*& r_definition);
bool OXTScriptLookupDefinitionInModule(OXTScriptModuleRef self, OXTNameRef p_name, OXTScriptDefinition*& r_definition);

OXTNameRef OXTScriptGetNameOfDefinitionInModule(OXTScriptModuleRef module, OXTScriptDefinition *definition);
OXTNameRef OXTScriptGetNameOfLocalVariableInModule(OXTScriptModuleRef module, OXTScriptHandlerDefinition *definition, uindex_t index);
OXTNameRef OXTScriptGetNameOfParameterInModule(OXTScriptModuleRef module, OXTScriptCommonHandlerDefinition *definition, uindex_t index);

OXTTypeInfoRef OXTScriptGetTypeOfLocalVariableInModule(OXTScriptModuleRef module, OXTScriptHandlerDefinition *definition, uindex_t index);
OXTTypeInfoRef OXTScriptGetTypeOfGlobalVariableInModule(OXTScriptModuleRef module, OXTScriptVariableDefinition *definition);
OXTTypeInfoRef OXTScriptGetTypeOfParameterInModule(OXTScriptModuleRef module, OXTScriptCommonHandlerDefinition *definition, uindex_t index);
OXTTypeInfoRef OXTScriptGetTypeOfReturnValueInModule(OXTScriptModuleRef module, OXTScriptCommonHandlerDefinition *definition);

OXTNameRef OXTScriptGetNameOfPropertyTypeInModule(OXTScriptModuleRef module, OXTScriptPropertyDefinition *definition);
OXTNameRef OXTScriptGetNameOfLocalVariableTypeInModule(OXTScriptModuleRef module, OXTScriptHandlerDefinition *definition, uindex_t index);
OXTNameRef OXTScriptGetNameOfReturnValueTypeInModule(OXTScriptModuleRef module, OXTScriptCommonHandlerDefinition *definition);
OXTNameRef OXTScriptGetNameOfParameterTypeInModule(OXTScriptModuleRef module, OXTScriptCommonHandlerDefinition *definition, uindex_t index);
OXTNameRef OXTScriptGetNameOfGlobalVariableTypeInModule(OXTScriptModuleRef module, OXTScriptVariableDefinition *definition);

////////////////////////////////////////////////////////////////////////////////

struct OXTScriptHandlerValue
{
    OXTScriptCommonHandlerDefinition *definition;
    OXTHandlerRef value;
};

struct OXTScriptInstance: public OXTScriptObject
{
    // The module defining the instance.
    OXTScriptModuleRef module;
    
    // The module's array of slots (module -> slot_count in length).
    OXTValueRef *slots;
    
    // The instance's handler refs. This is a mapping from handler def to
    // OXTHandlerRef. The OXTHandlerRefs are freed when the instance is freed.
    OXTScriptHandlerValue *handlers;
    uindex_t handler_count;
    
    // The private host ptr, ignored by libscript but can be used by the host.
    void *host_ptr;
};

OXTScriptModuleRef OXTScriptSetCurrentModule(OXTScriptModuleRef module);

void
OXTScriptDestroyInstance(OXTScriptInstanceRef instance);

bool
OXTScriptCallHandlerInInstanceInternal(OXTScriptInstanceRef instance,
									  OXTScriptHandlerDefinition *handler,
									  OXTValueRef *arguments,
									  uindex_t argument_count,
									  OXTValueRef& r_result);

bool
OXTScriptEvaluateHandlerInInstanceInternal(OXTScriptInstanceRef instance,
										  OXTScriptCommonHandlerDefinition *handler,
										  OXTHandlerRef& r_handler);

bool
OXTScriptTryToBindForeignHandlerInInstanceInternal(OXTScriptInstanceRef instance,
												  OXTScriptForeignHandlerDefinition *handler,
												  bool& r_bound);

bool
OXTScriptBindForeignHandlerInInstanceInternal(OXTScriptInstanceRef instance,
											 OXTScriptForeignHandlerDefinition *handler);

bool
OXTScriptHandlerIsInternal(OXTHandlerRef handler);

void
OXTScriptInternalHandlerQuery(OXTHandlerRef handler,
							 OXTScriptInstanceRef& r_instance,
							 OXTScriptCommonHandlerDefinition*& r_definition);

////////////////////////////////////////////////////////////////////////////////

// The most arguments that a foreign function is called with
enum { kOXTScriptForeignMaxArguments = 32 };

#if defined(_MACOSX)
// The methods of Objective-C (script-foreign-objc.cpp). A method that is not there is an error,
// or, where r_bound is given, makes that false
bool
OXTScriptResolveForeignFunctionBindingForObjC(OXTScriptInstanceRef instance,
                                             OXTScriptForeignHandlerDefinition *handler,
                                             OXTScriptForeignHandlerInfoRef info,
                                             bool *r_bound);

bool
OXTScriptCallObjC(OXTScriptForeignHandlerDefinition *handler,
                 void **argument_values,
                 uindex_t argument_count,
                 void *result_ptr);
#endif

////////////////////////////////////////////////////////////////////////////////

bool
OXTScriptThrowPropertyNotFoundError(OXTScriptInstanceRef instance,
								   OXTNameRef property);

bool
OXTScriptThrowCannotSetReadOnlyPropertyError(OXTScriptInstanceRef instance,
                                   OXTNameRef property);

bool
OXTScriptThrowHandlerNotFoundError(OXTScriptInstanceRef instance,
								  OXTNameRef handler);
bool
OXTScriptThrowPropertyUsedBeforeAssignedError(OXTScriptInstanceRef instance,
											 OXTScriptPropertyDefinition *property_def);
bool
OXTScriptThrowInvalidValueForPropertyError(OXTScriptInstanceRef instance,
										  OXTScriptPropertyDefinition *property_def,
                                          OXTTypeInfoRef property_type,
										  OXTValueRef provided_value);

bool
OXTScriptThrowWrongNumberOfArgumentsError(OXTScriptInstanceRef instance,
										 OXTScriptCommonHandlerDefinition *handler_def,
										 uindex_t provided_argument_count);

bool
OXTScriptThrowInvalidValueForArgumentError(OXTScriptInstanceRef instance,
										  OXTScriptCommonHandlerDefinition *handler_def,
										  uindex_t argument_index,
										  OXTValueRef provided_value);

bool
OXTScriptThrowInvalidValueForReturnValueError(OXTScriptInstanceRef instance,
											 OXTScriptCommonHandlerDefinition *handler_def,
											 OXTValueRef provided_value);

// The handler value is of an instance that has been destroyed.
bool
OXTScriptThrowHandlerIsGoneError(void);

// Handlers have called each other too often: there is no more of the stack of the C
// functions, or their frames take too much memory.
bool
OXTScriptThrowTooDeepError(void);

// Whether such an error is pending.
bool
OXTScriptIsTooDeepErrorPending(void);

bool
OXTScriptThrowNotAHandlerValueError(OXTValueRef actual_value);

bool
OXTScriptThrowNotAStringValueError(OXTValueRef actual_value);

bool
OXTScriptThrowNotABooleanOrBoolValueError(OXTValueRef actual_value);

bool
OXTScriptThrowGlobalVariableUsedBeforeAssignedError(OXTScriptInstanceRef instance,
												   OXTScriptVariableDefinition *variable_def);

bool
OXTScriptThrowInvalidValueForGlobalVariableError(OXTScriptInstanceRef instance,
												OXTScriptVariableDefinition *variable_def,
												OXTValueRef provided_value);

bool
OXTScriptThrowLocalVariableUsedBeforeAssignedError(OXTScriptInstanceRef instance,
												  OXTScriptHandlerDefinition *handler,
												  uindex_t index);

bool
OXTScriptThrowInvalidValueForLocalVariableError(OXTScriptInstanceRef instance,
											   OXTScriptHandlerDefinition *handler,
											   uindex_t index,
											   OXTValueRef provided_value);

bool
OXTScriptThrowUnableToResolveMultiInvokeError(OXTScriptInstanceRef instance,
											 OXTScriptDefinitionGroupDefinition *group,
											 OXTProperListRef argument_values);

bool
OXTScriptThrowUnableToResolveForeignHandlerError(OXTScriptInstanceRef instance,
												OXTScriptForeignHandlerDefinition *handler);

bool
OXTScriptThrowUnknownForeignLanguageError(void);

bool
OXTScriptThrowUnknownForeignCallingConventionError(void);

bool
OXTScriptThrowMissingFunctionInForeignBindingError(void);

bool
OXTScriptThrowUnableToLoadForiegnLibraryError(OXTStringRef library);

bool
OXTScriptThrowForeignExceptionError(OXTStringRef p_reason);

bool
OXTScriptThrowObjCBindingNotSupported(void);

bool
OXTScriptThrowJavaBindingNotSupported(void);

bool
OXTScriptThrowUnknownThreadAffinityError(void);

bool
OXTScriptCreateErrorExpectedError(OXTErrorRef& r_error);

////////////////////////////////////////////////////////////////////////////////

// The bytecode represents a simple register machine. It is designed to be very
// high-level and (easily) verifiably safe.
//
// It has a stack of activation frames, with each frame contaning an array of
// variables (parameters and locals) and an array of registers.
//
// Each variable and register can hold a single (boxed) value.
//
// Variables are strongly typed, registers can hold any value.
//
// Variables are accessed via fetch-local and store-local. Fetch-local requires
// that non-optionally typed variables are defined; store-local requires that
// the value being stored conforms type-wise with the variable.
//
// Global variables are accessed in an identical fashion, except they use
// fetch-global and store-global.
//
// Each instruction is represented by a single byte, with arguments being encoded
// sequentially as multi-byte (signed) integers.
//
// The top nibble of each op indicates how many subsequent parameters there are.
// If the top nibble is 15 then, an extension byte follows. If the extension byte is
// present then the instruction requires 15 + extension byte arguments up to a
// maximum of 256.

enum
{
    kOXTScriptBytecodeOpCodeMask = 0x0f,
    kOXTScriptBytecodeOpCodeShift = 0,
    kOXTScriptBytecodeOpCodeMax = kOXTScriptBytecodeOpCodeMask >> kOXTScriptBytecodeOpCodeShift,
    
    kOXTScriptBytecodeOpArityMask = 0xf0,
    kOXTScriptBytecodeOpArityShift = 4,
    kOXTScriptBytecodeOpArityMax = kOXTScriptBytecodeOpArityMask >> kOXTScriptBytecodeOpArityShift,
};

enum OXTScriptBytecodeOp
{
	kOXTScriptBytecodeOp__First,
	
	// Unconditional jump:
	//  X: jump <Y-X>
	// Location is encoded as relative position to jump instruction.
    //
	kOXTScriptBytecodeOpJump = kOXTScriptBytecodeOp__First,
	
	// Conditional jumps:
	//  X: jump* <register>, <Y - X>
	// Location is encoded as relative position to jump instruction.
	// Register is used for test.
    //
    // It is a runtime error if <register> does not contain a boolean.
	//
    kOXTScriptBytecodeOpJumpIfFalse,
	kOXTScriptBytecodeOpJumpIfTrue,
	
	// Constant register assignment:
	//   assign-constant <dst>, <index>
	// Dst is a register and index is a constant pool index. The value in dst is
    // freed, and the constant value at the specified index is assigned to it.
    //
	kOXTScriptBytecodeOpAssignConstant,
    
	// Register assignment:
	//   assign <dst>, <src>
	// Dst and Src are registers. The value in dst is freed, and src copied
	// into it.
    //
	kOXTScriptBytecodeOpAssign,
    
	// Return control to caller with value:
	//   return [<reg>]
    // Return from a call. If <reg> is not specified, then the return value is taken
    // to be undefined.
    //
    // It is an error if <reg> does not contain a value conforming to the return
    // type of the executing handler.
    //
	kOXTScriptBytecodeOpReturn,
    
	// Direct handler invocation:
	//   invoke <index>, [<result>], <arg_1>, ..., <arg_n>
	// Handler with index <index> is invoked with the given registers as arguments.
    // If the
    //
    // It is a runtime error if the number of arguments is different from the
    // signature of <index>.
    // It is a runtime error if for a non-out parameter, the contents of <arg_i>
    // does not conform to the type of the parameter required by the signature.
    // It is a runtime error if, on-exit, any out parameters which have a non-optional
    // type are undefined.
    //
	kOXTScriptBytecodeOpInvoke,
	
	// Indirect handler invocation:
	//   invoke *<handler>, <result>, <arg_1>, ..., <arg_n>
	// The handler reference in register <handler> is invoked with the given registers
	// as arguments.
    //
    // Conformance rules are the same as for normal invoke, except the signature of
    // the handler is potentially dynamic.
    //
	kOXTScriptBytecodeOpInvokeIndirect,
    
	// Fetch:
	//   fetch <dst>, <index>, [<level>]
	// Evaluates definition index <index> in level <level> and assigns the result to
    // register <dst>. If <level> is not present then it is taken to be 0.
    //
    // The <level> indicates where the definition should be looked up with 0 being
    // the enclosing scope, 1 the next scope and so on.
    //
	kOXTScriptBytecodeOpFetch,
    
	// Store:
	//   store <src>, <index>, [<level>]
	// Stores the value currently held in <src> into definition index <index> at level
    // <level>. If <level> is not present then it is taken to be 0.
    //
    // The <level> indicates where the definition should be looked up with 0 being
    // the enclosing scope, 1 the next scope and so on.
    //
	kOXTScriptBytecodeOpStore,
    
    // List creation assignment.
    //   assign-list <dst>, <arg_1>, ..., <arg_n>
    // Dst is a register. The remaining arguments are registers and are used to
    // build a list. (This will be replaced by an invoke when variadic bindings are
    // implemented).
    //
    kOXTScriptBytecodeOpAssignList,

	// Array creation assignment.
	//   assign-array <dst>, <key_1>, <value_1>, ..., <key_n>, <value_n>
	// Dst is a register.  The remaining arguments are registers and
	// are used, pair-wise, to build an array. (This will be replaced by an invoke
    // when variadic bindings are implemented).
    //
	kOXTScriptBytecodeOpAssignArray,
    
    // Slot resetting
    //   reset <reg_1>, ..., <reg_n>
    // Initializes the given slots to default values, if the type of the slot
    // has a default, otherwise makes the slot unassigned.
    kOXTScriptBytecodeOpReset,
	
	kOXTScriptBytecodeOp__Last = kOXTScriptBytecodeOpReset
};

inline void
OXTScriptBytecodeDecodeOp(const byte_t*& x_bytecode_ptr,
						 OXTScriptBytecodeOp& r_op,
						 uindex_t& r_arity)
{
	byte_t t_op_byte;
	t_op_byte = *x_bytecode_ptr++;
	
	// The lower nibble is the bytecode operation.
	OXTScriptBytecodeOp t_op;
	t_op = (OXTScriptBytecodeOp)((t_op_byte & kOXTScriptBytecodeOpCodeMask) >> kOXTScriptBytecodeOpCodeShift);
	
	// The upper nibble is the arity.
	uindex_t t_arity;
	t_arity = (t_op_byte & kOXTScriptBytecodeOpArityMask) >> kOXTScriptBytecodeOpArityShift;
	
	// If the arity is 15, then overflow to a subsequent byte.
	if (t_arity == kOXTScriptBytecodeOpArityMax)
		t_arity += *x_bytecode_ptr++;
	
	r_op = t_op;
	r_arity = t_arity;
}

// TODO: Make this better for negative numbers.
inline uindex_t
OXTScriptBytecodeDecodeArgument(const byte_t*& x_bytecode_ptr)
{
	uindex_t t_value;
	t_value = 0;
	int t_shift;
	t_shift = 0;
	for(;;)
	{
		byte_t t_next;
		t_next = *x_bytecode_ptr++;
		t_value |= (uindex_t)(t_next & 0x7f) << t_shift;
		if ((t_next & 0x80) == 0)
			break;
		t_shift += 7;
	}
	return t_value;
}

// The most arguments that an operation can have, and bytes that each of them takes.
static const uindex_t kOXTScriptBytecodeMaxArguments = 256;
static const int kOXTScriptBytecodeMaxArgumentSize = 5;

// Fetch the next operation from code that may be of any kind: false if it isn't one.
inline bool
OXTScriptBytecodeIterate(const byte_t*& x_bytecode,
						const byte_t *p_bytecode_limit,
						OXTScriptBytecodeOp& r_op,
						uindex_t& r_arity,
						uindex_t *r_arguments)
{
	// (This is for code that has not been checked yet, so nothing is read that is
	// past its end)
	size_t t_left = size_t(p_bytecode_limit - x_bytecode);
	if (t_left < 1 ||
		(t_left < 2 &&
		 (*x_bytecode & kOXTScriptBytecodeOpArityMask) == kOXTScriptBytecodeOpArityMask))
		return false;
	
	OXTScriptBytecodeDecodeOp(x_bytecode, r_op, r_arity);
	if (r_arity > kOXTScriptBytecodeMaxArguments)
		return false;
	
	for(uindex_t i = 0; i < r_arity; i++)
	{
		// The last byte of an argument is the first without the high bit.
		const byte_t *t_last = x_bytecode;
		while(t_last < p_bytecode_limit &&
			  (*t_last & 0x80) != 0)
			t_last++;
		if (t_last == p_bytecode_limit ||
			t_last - x_bytecode >= kOXTScriptBytecodeMaxArgumentSize)
			return false;
		
		r_arguments[i] = OXTScriptBytecodeDecodeArgument(x_bytecode);
	}
	
	return true;
}

inline void
OXTScriptBytecodeDecode(const byte_t*& x_bytecode_ptr,
					   OXTScriptBytecodeOp& r_operation,
					   uindex_t* r_arguments,
					   uindex_t& r_argument_count)
{
	OXTScriptBytecodeDecodeOp(x_bytecode_ptr,
							 r_operation,
							 r_argument_count);
	for(uindex_t i = 0; i < r_argument_count; i++)
	{
		r_arguments[i] = OXTScriptBytecodeDecodeArgument(x_bytecode_ptr);
	}
}

inline index_t
OXTScriptBytecodeDecodeSignedArgument(uindex_t p_original_value)
{
	index_t t_value;
	if ((p_original_value & 1) == 0)
		t_value = (signed)(p_original_value >> 1);
	else
		t_value = -(signed)(p_original_value >> 1);
	return t_value;
}

////////////////////////////////////////////////////////////////////////////////

#endif
