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

#ifndef __OXT_SCRIPT__
#define __OXT_SCRIPT__

////////////////////////////////////////////////////////////////////////////////

#ifndef __OXT_FOUNDATION__
#include <foundation.h>
#endif

#ifndef __OXT_FOUNDATION_SYSTEM__
#include <foundation-system.h>
#endif

////////////////////////////////////////////////////////////////////////////////

struct OXTScriptPackage;
struct OXTScriptModule;
struct OXTScriptInstance;

typedef OXTScriptPackage*OXTScriptPackageRef;
typedef OXTScriptModule *OXTScriptModuleRef;
typedef OXTScriptInstance *OXTScriptInstanceRef;

////////////////////////////////////////////////////////////////////////////////

typedef bool (*OXTScriptForEachBuiltinModuleCallback)(void *p_context, OXTScriptModuleRef p_module);

typedef bool (*OXTScriptLoadLibraryCallback)(OXTScriptModuleRef module, OXTStringRef name, OXTSLibraryRef& r_library);

// Whether the stack that 'here' is on, a variable of the function that asks, is so full
// that no other handler is to be called.
typedef bool (*OXTScriptCallStackCallback)(void *here);

typedef void *(*OXTScriptWidgetEnterCallback)(OXTScriptInstanceRef instance, void *host_ptr);
typedef void (*OXTScriptWidgetLeaveCallback)(OXTScriptInstanceRef instance, void *host_ptr, void* p_cookie);

bool OXTScriptInitialize(void);
void OXTScriptFinalize(void);

bool OXTScriptForEachBuiltinModule(OXTScriptForEachBuiltinModuleCallback p_callback, void *p_context);

void OXTScriptSetLoadLibraryCallback(OXTScriptLoadLibraryCallback callback);

void OXTScriptSetCallStackCallback(OXTScriptCallStackCallback callback);

OXTSLibraryRef OXTScriptGetLibrary(void);

void OXTScriptSetWidgetBarrierCallbacks(OXTScriptWidgetEnterCallback entry_callback, OXTScriptWidgetLeaveCallback leave_callback);

////////////////////////////////////////////////////////////////////////////////

// Packages are a collection of modules which share a common set of foreign
// code and resources.
//
// When a package is loaded into memory, all its modules are loaded also making
// them available in the module namespace and accessible through the module
// functions.
//
// A package loaded from a particular file, or with a particular name can only
// be loaded once - if an attempt is made to load a package from a file and that
// package has the same name as a loaded package it is an error. If an attempt
// is made to load a package by name and such a package is already loaded it just
// returns that package.
//
// Ensuring modules are usable is done lazily - either by an attempt to create
// a module instance, or by explicitly ensuring via the appropriate API.
//
// Packages can be unloaded from memory, however they are not completely removed
// until it is possible to do so - i.e. until there are no instances of any module
// within the package in use.
//
// Packages are a zip archive with the following structure:
//   <root>/
//     manifest.xml
//     module.lcm
//     support/
//       <files for the IDE / store etc.>
//     modules/
//       <compiled submodule files>
//     symbols/
//       <compiled module debug info>
//     resources/
//       <shared resources>
//     code/
//       <compiled foriegn code>
//     source/
//       <original source code>
//     docs/
//       <docs tree>
//
// The manifest file describes the contents of the package along with any other
// metadata. Most of the information is inferable from the rest of the archive,
// however it is repeated in the manifest to make it easier for simple introspection.
//
// The module file is the top-level compiled module for the package. Its contents is
// described by the manifest file.
//
// The manifest.xml file has the following schema:
//   <package version="1.0">
//     <label>Human Readable Foo</label>
//     <author>Mr Magoo</author>
//     <description>Foo is a super amazing widget that will do everything for you.</description>
//     <license>commercial|dual|community</license>
//     <name>com.livecode.foo</name>
//     <version>X.Y.Z</version>
//     <type>widget|library</type>
//     <requires name="com.livecode.bar" version="X.Y.Z" />
//     <requires name="com.livecode.baz" version="X.Y.Z" />
//     <property name="foo" get="optional(integer)" set="optional(integer)" />
//     <property name="bar" get="string" />
//     <event name="click" parameters="in(integer),out(real)" return="optional(any)" />
//     <handler name="magic" parameters="in(integer),inout(string)" return="undefined" />
//   </package>
// Here the 'version' field in the package tag is the version of the package manifest
// XML.
//
// There is either a widget or a library node. Widgets can have properties and events,
// libraries only handlers.
//
// The support folder is for resources required by things like the IDE and Marketplace.
// For example, icons for the tools palette and such.
//
// The module files are compiled bytecode for both the principal and child modules
// within the package. These files contain no debug information, instead all debug
// infomation is present in separate files in a separate folder of the archive. This
// makes it easy to strip such information out of the packages.
//
// The resources folder is the tree of file-based resources described in the package.
// It is constructed directly from the referenced files in the structure specified
// at the time of creation.
//
// The code folder contains the collection of foreign code resources required by the
// modules within the package.
//
// The source folder contains the original source for the compiled module. This is
// removed when a commercial module is built, but is required for an open-source
// module.
//
// The docs folder contains a tree of documentation resources.

// PONDERINGS:
//   Q: packages are zip files containing resources, if they are changed or 'go away'
//      behind the back of the IDE then it could cause horrendous problems. Therefore
//      should loading from file cause some kind of lock?
//   A: No - this wouldn't really help. A standalone will have everything embedded
//      so there's no problem there. The IDE will have to copy a package to a place
//      it manages and then index it. It can then load and unload packages on demand.

// Loads a package into memory from a file - this might result in multiple modules
// being loaded if the package is an umbrella. The caller must release the package
// ref when finished with it.
bool OXTScriptLoadPackageFromFile(OXTStringRef filename, OXTScriptPackageRef& r_package);

// Loads a package into memory by name - this uses the standard search path. The
// caller must release the package ref when finished with it.
bool OXTScriptLoadPackageWithName(OXTNameRef name, OXTScriptPackageRef& r_package);

// Marks a package so it unloads from memory as soon as it can. This occurs when
// there are no more (external) references to the package object, any of its
// modules, or any instances of those modules.
bool OXTScriptUnloadPackage(OXTScriptPackageRef package);

////////////////////////////////////////////////////////////////////////////////

// Load a module from a stream.
bool OXTScriptCreateModuleFromStream(OXTStreamRef stream, OXTScriptModuleRef& r_module);

// Load a module from a blob
OXT_DLLEXPORT bool OXTScriptCreateModuleFromData(OXTDataRef data, OXTScriptModuleRef & r_module);

// Set initializer / finalizer / builtins
void OXTScriptConfigureBuiltinModule(OXTScriptModuleRef module, bool (*initializer)(void), void (*finalizer)(void), void **builtins);

// Lookup the module with the given name. Returns false if no such module exists.
bool OXTScriptLookupModule(OXTNameRef name, OXTScriptModuleRef& r_module);

// Ensure that the module is valid and has resolved all its dependencies.
bool OXTScriptEnsureModuleIsUsable(OXTScriptModuleRef module);

// Get the name of the module.
OXTNameRef OXTScriptGetNameOfModule(OXTScriptModuleRef module);

// Returns true if the module is a library.
bool OXTScriptIsModuleALibrary(OXTScriptModuleRef module);

// Returns true if the module is a widget.
bool OXTScriptIsModuleAWidget(OXTScriptModuleRef module);

// List the module's direct dependencies.
bool OXTScriptListDependencyNamesOfModule(OXTScriptModuleRef module, /* copy */ OXTProperListRef& r_module_names);

// Queries the type of the given property. If the setting type is nil, then the
// property is read-only. If the property doesn't exist, or  module is not
// usable, false is returned.
bool OXTScriptQueryPropertyOfModule(OXTScriptModuleRef module, OXTNameRef property, /* get */ OXTTypeInfoRef& r_getter, /* get */ OXTTypeInfoRef& r_setter);

// Returns a list of the handlers declared by the module.
bool OXTScriptListHandlerNamesOfModule(OXTScriptModuleRef module, /* copy */ OXTProperListRef& r_handler_names);

// Query the signature of the given handler. If the handler doesn't exist, or
// module is not usable, false is returned.
bool OXTScriptQueryHandlerSignatureOfModule(OXTScriptModuleRef module, OXTNameRef handler, /* get */ OXTTypeInfoRef& r_signature);

// Emit an interface definition for the module.
bool OXTScriptWriteInterfaceOfModule(OXTScriptModuleRef module, OXTStreamRef stream);

// Retain a module.
OXTScriptModuleRef OXTScriptRetainModule(OXTScriptModuleRef module);

// Release a module.
void OXTScriptReleaseModule(OXTScriptModuleRef module);

// Return the reference count of the given module.
uint32_t OXTScriptGetRetainCountOfModule(OXTScriptModuleRef module);

// Gets the module ptr for the most recent LCB stack frame on the current thread's stack.
OXTScriptModuleRef OXTScriptGetCurrentModule(void);

// Attempt to load the named library using any context provided by the module
bool OXTScriptLoadModuleLibrary(OXTScriptModuleRef self, OXTStringRef p_library, OXTSLibraryRef& r_library);

////////////////////////////////////////////////////////////////////////////////

// Create an instance of the given module. If the module is single-instance it
// returns that instance. Otherwise it returns a new instance. If the method
// fails, false is returned. In the case of success, the caller must release the
// instance.
bool OXTScriptCreateInstanceOfModule(OXTScriptModuleRef module, OXTScriptInstanceRef& r_instance);

// Retain a instance.
OXTScriptInstanceRef OXTScriptRetainInstance(OXTScriptInstanceRef instance);

// Release a instance.
void OXTScriptReleaseInstance(OXTScriptInstanceRef instance);

// Sets a private pointer unused by libscript, but passed to the entry/exit
// callbacks.
void OXTScriptSetInstanceHostPtr(OXTScriptInstanceRef instance, void *state_ptr);

// Get the module of an instance.
OXTScriptModuleRef OXTScriptGetModuleOfInstance(OXTScriptInstanceRef instance);

// Get a property of an instance.
bool OXTScriptGetPropertyInInstance(OXTScriptInstanceRef instance, OXTNameRef property, OXTValueRef& r_value);
// Set a property of an instance.
bool OXTScriptSetPropertyInInstance(OXTScriptInstanceRef instance, OXTNameRef property, OXTValueRef value);

// Call a handler of an instance.
bool OXTScriptCallHandlerInInstance(OXTScriptInstanceRef instance, OXTNameRef handler, OXTValueRef *arguments, uindex_t argument_count, OXTValueRef& r_value);

// Call a handler of an instance if found, it doesn't throw an error if not.
bool OXTScriptCallHandlerInInstanceIfFound(OXTScriptInstanceRef instance, OXTNameRef handler, OXTValueRef *arguments, uindex_t argument_count, OXTValueRef& r_value);

// Create a handler-ref for the given handler in the instance.
bool OXTScriptEvaluateHandlerBindingInInstance(OXTScriptInstanceRef instance, OXTNameRef handler, /* copy */ OXTHandlerRef& r_handler);

////////////////////////////////////////////////////////////////////////////////

enum OXTScriptBytecodeParameterType
{
    // Invalid index was passed to describe
    kOXTScriptBytecodeParameterTypeUnknown,
    // The parameter should be a label index
    kOXTScriptBytecodeParameterTypeLabel,
    // The parameter should be a register
    kOXTScriptBytecodeParameterTypeRegister,
    // The parameter should be a constant pool index
    kOXTScriptBytecodeParameterTypeConstant,
    // The parameter should be a fetchable definition (variable, constant, handler)
    kOXTScriptBytecodeParameterTypeDefinition,
    // The parameter should be a variable definition
    kOXTScriptBytecodeParameterTypeVariable,
    // The parameter should be a handler definition
    kOXTScriptBytecodeParameterTypeHandler,
};

bool OXTScriptCopyBytecodeNames(OXTProperListRef& r_proper_list);
bool OXTScriptLookupBytecode(const char *opname, uindex_t& r_opcode);
const char *OXTScriptDescribeBytecode(uindex_t opcode);
OXTScriptBytecodeParameterType OXTScriptDescribeBytecodeParameter(uindex_t opcode, uindex_t index);
bool OXTScriptCheckBytecodeParameterCount(uindex_t opcode, uindex_t proposed_count);

////////////////////////////////////////////////////////////////////////////////

typedef struct OXTScriptModuleBuilder *OXTScriptModuleBuilderRef;

// (The type of each enum that a module's file has is given: a damaged file can have any
// number there, and it is compared with the last one that there is)
enum OXTScriptModuleKind : unsigned int
{
    kOXTScriptModuleKindNone,
    kOXTScriptModuleKindApplication,
    kOXTScriptModuleKindLibrary,
    kOXTScriptModuleKindWidget,
    
    kOXTScriptModuleKind__Last,
};

enum OXTScriptDefinitionKind : unsigned int
{
	kOXTScriptDefinitionKindNone,
    kOXTScriptDefinitionKindExternal,
	kOXTScriptDefinitionKindType,
	kOXTScriptDefinitionKindConstant,
	kOXTScriptDefinitionKindVariable,
	kOXTScriptDefinitionKindHandler,
	kOXTScriptDefinitionKindForeignHandler,
	kOXTScriptDefinitionKindProperty,
	kOXTScriptDefinitionKindEvent,
    kOXTScriptDefinitionKindSyntax,
    kOXTScriptDefinitionKindDefinitionGroup,
    
	kOXTScriptDefinitionKind__Last,
};

enum OXTScriptHandlerTypeParameterMode : unsigned int
{
    kOXTScriptHandlerTypeParameterModeIn,
    kOXTScriptHandlerTypeParameterModeOut,
    kOXTScriptHandlerTypeParameterModeInOut,
    kOXTScriptHandlerTypeParameterModeVariadic,
    
    kOXTScriptHandlerTypeParameterMode__Last
};

enum OXTScriptHandlerAttributes : unsigned int
{
    kOXTScriptHandlerAttributeSafe = 0 << 0,
    kOXTScriptHandlerAttributeUnsafe = 1 << 0,
};
    
void OXTScriptBeginModule(OXTScriptModuleKind kind, OXTNameRef name, OXTScriptModuleBuilderRef& r_builder);
bool OXTScriptEndModule(OXTScriptModuleBuilderRef builder, OXTStreamRef stream);

void OXTScriptAddDependencyToModule(OXTScriptModuleBuilderRef builder, OXTNameRef dependency, uindex_t& r_index);

void OXTScriptAddExportToModule(OXTScriptModuleBuilderRef builder, uindex_t index);
void OXTScriptAddImportToModule(OXTScriptModuleBuilderRef builder, uindex_t module_index, OXTNameRef definition, OXTScriptDefinitionKind kind, uindex_t type, uindex_t& r_index);
void OXTScriptAddImportToModuleWithIndex(OXTScriptModuleBuilderRef builder, uindex_t module_index, OXTNameRef definition, OXTScriptDefinitionKind kind, uindex_t type, uindex_t p_index);

void OXTScriptAddValueToModule(OXTScriptModuleBuilderRef builder, OXTValueRef value, uindex_t& r_index);
void OXTScriptBeginListValueInModule(OXTScriptModuleBuilderRef builder);
void OXTScriptContinueListValueInModule(OXTScriptModuleBuilderRef builder, uindex_t index);
void OXTScriptEndListValueInModule(OXTScriptModuleBuilderRef builder, uindex_t& r_index);
void OXTScriptBeginArrayValueInModule(OXTScriptModuleBuilderRef builder);
void OXTScriptContinueArrayValueInModule(OXTScriptModuleBuilderRef builder, uindex_t key_index, uindex_t value_index);
void OXTScriptEndArrayValueInModule(OXTScriptModuleBuilderRef builder, uindex_t& r_index);

void OXTScriptAddDefinedTypeToModule(OXTScriptModuleBuilderRef builder, uindex_t index, uindex_t& r_type);
void OXTScriptAddForeignTypeToModule(OXTScriptModuleBuilderRef builder, OXTStringRef p_binding, uindex_t& r_type);
void OXTScriptAddOptionalTypeToModule(OXTScriptModuleBuilderRef builder, uindex_t type, uindex_t& r_new_type);
void OXTScriptBeginHandlerTypeInModule(OXTScriptModuleBuilderRef builder, uindex_t return_type);
void OXTScriptBeginForeignHandlerTypeInModule(OXTScriptModuleBuilderRef builder, uindex_t return_type);
void OXTScriptContinueHandlerTypeInModule(OXTScriptModuleBuilderRef builder, OXTScriptHandlerTypeParameterMode mode, OXTNameRef name, uindex_t type);
void OXTScriptEndHandlerTypeInModule(OXTScriptModuleBuilderRef builder, uindex_t& r_new_type);
void OXTScriptBeginRecordTypeInModule(OXTScriptModuleBuilderRef builder);
void OXTScriptContinueRecordTypeInModule(OXTScriptModuleBuilderRef builder, OXTNameRef name, uindex_t type);
void OXTScriptEndRecordTypeInModule(OXTScriptModuleBuilderRef builder, uindex_t& r_new_type);

void OXTScriptAddDefinitionToModule(OXTScriptModuleBuilderRef builder, OXTScriptDefinitionKind kind, uindex_t& r_index);

void OXTScriptAddTypeToModule(OXTScriptModuleBuilderRef builder, OXTNameRef name, uindex_t type, uindex_t index);
void OXTScriptAddConstantToModule(OXTScriptModuleBuilderRef builder, OXTNameRef name, uindex_t const_idx, uindex_t index);
void OXTScriptAddVariableToModule(OXTScriptModuleBuilderRef builder, OXTNameRef name, uindex_t type, uindex_t index);

void OXTScriptBeginHandlerInModule(OXTScriptModuleBuilderRef builder, OXTNameRef name, uindex_t signature, OXTScriptHandlerAttributes attributes, uindex_t index);
void OXTScriptAddParameterToHandlerInModule(OXTScriptModuleBuilderRef builder, OXTNameRef name, uindex_t type, uindex_t& r_index);
void OXTScriptAddVariableToHandlerInModule(OXTScriptModuleBuilderRef builder, OXTNameRef name, uindex_t type, uindex_t& r_index);
void OXTScriptEndHandlerInModule(OXTScriptModuleBuilderRef builder);

void OXTScriptBeginSyntaxInModule(OXTScriptModuleBuilderRef builder, OXTNameRef name, uindex_t index);
void OXTScriptBeginSyntaxMethodInModule(OXTScriptModuleBuilderRef builder, uindex_t handler);
void OXTScriptAddBuiltinArgumentToSyntaxMethodInModule(OXTScriptModuleBuilderRef builder, uindex_t index);
void OXTScriptAddConstantArgumentToSyntaxMethodInModule(OXTScriptModuleBuilderRef builder, OXTValueRef value);
void OXTScriptAddVariableArgumentToSyntaxMethodInModule(OXTScriptModuleBuilderRef builder, uindex_t index);
void OXTScriptAddIndexedVariableArgumentToSyntaxMethodInModule(OXTScriptModuleBuilderRef builder, uindex_t var_index, uindex_t element_index);
void OXTScriptEndSyntaxMethodInModule(OXTScriptModuleBuilderRef builder);
void OXTScriptEndSyntaxInModule(OXTScriptModuleBuilderRef builder);

void OXTScriptBeginDefinitionGroupInModule(OXTScriptModuleBuilderRef builder);
void OXTScriptAddHandlerToDefinitionGroupInModule(OXTScriptModuleBuilderRef builder, uindex_t index);
void OXTScriptEndDefinitionGroupInModule(OXTScriptModuleBuilderRef builder, uindex_t& r_index);

void OXTScriptAddForeignHandlerToModule(OXTScriptModuleBuilderRef builder, OXTNameRef name, uindex_t signature, OXTStringRef binding, uindex_t index);

void OXTScriptAddPropertyToModule(OXTScriptModuleBuilderRef builder, OXTNameRef name, uindex_t getter, uindex_t setter, uindex_t index);

void OXTScriptAddEventToModule(OXTScriptModuleBuilderRef builder, OXTNameRef name, uindex_t signature, uindex_t index);

void OXTScriptDeferLabelForBytecodeInModule(OXTScriptModuleBuilderRef builder, uindex_t& r_label);
void OXTScriptResolveLabelForBytecodeInModule(OXTScriptModuleBuilderRef builder, uindex_t label);

void OXTScriptEmitBytecodeInModule(OXTScriptModuleBuilderRef builder, uindex_t opcode, ...);
void OXTScriptEmitBytecodeInModuleV(OXTScriptModuleBuilderRef builder, uindex_t opcode, va_list args);
void OXTScriptEmitBytecodeInModuleA(OXTScriptModuleBuilderRef builder, uindex_t opcode, uindex_t *arguments, uindex_t argument_count);

void OXTScriptEmitPositionForBytecodeInModule(OXTScriptModuleBuilderRef builder, OXTNameRef file, uindex_t line);

/* These methods are used to build shims for builtin foreign handlers. They
   allow lc-compiles 'emit' module to get the details of a handler type. The
   types returned are the raw types of the arguments after taking into account
   mode which means we only (currently) need void, pointer, bool and the number
   types (both fixed and C). We need to enumerate them all separately, as some
   int types change depending on the architecture. */

enum OXTScriptForeignPrimitiveType
{
    kOXTScriptForeignPrimitiveTypeUnknown,
    kOXTScriptForeignPrimitiveTypeVoid,
    kOXTScriptForeignPrimitiveTypePointer,
    kOXTScriptForeignPrimitiveTypeSInt8,
    kOXTScriptForeignPrimitiveTypeUInt8,
    kOXTScriptForeignPrimitiveTypeSInt16,
    kOXTScriptForeignPrimitiveTypeUInt16,
    kOXTScriptForeignPrimitiveTypeSInt32,
    kOXTScriptForeignPrimitiveTypeUInt32,
    kOXTScriptForeignPrimitiveTypeSInt64,
    kOXTScriptForeignPrimitiveTypeUInt64,
    kOXTScriptForeignPrimitiveTypeSIntSize,
    kOXTScriptForeignPrimitiveTypeUIntSize,
    kOXTScriptForeignPrimitiveTypeSIntPtr,
    kOXTScriptForeignPrimitiveTypeUIntPtr,
    kOXTScriptForeignPrimitiveTypeFloat32,
    kOXTScriptForeignPrimitiveTypeFloat64,
    kOXTScriptForeignPrimitiveTypeCBool,
    kOXTScriptForeignPrimitiveTypeCChar,
    kOXTScriptForeignPrimitiveTypeCSChar,
    kOXTScriptForeignPrimitiveTypeCUChar,
    kOXTScriptForeignPrimitiveTypeCSShort,
    kOXTScriptForeignPrimitiveTypeCUShort,
    kOXTScriptForeignPrimitiveTypeCSInt,
    kOXTScriptForeignPrimitiveTypeCUInt,
    kOXTScriptForeignPrimitiveTypeCSLong,
    kOXTScriptForeignPrimitiveTypeCULong,
    kOXTScriptForeignPrimitiveTypeCSLongLong,
    kOXTScriptForeignPrimitiveTypeCULongLong,
    kOXTScriptForeignPrimitiveTypeCFloat,
    kOXTScriptForeignPrimitiveTypeCDouble,
    kOXTScriptForeignPrimitiveTypeSInt,
    kOXTScriptForeignPrimitiveTypeUInt,
    kOXTScriptForeignPrimitiveTypeNaturalUInt,
    kOXTScriptForeignPrimitiveTypeNaturalSInt,
    kOXTScriptForeignPrimitiveTypeNaturalFloat,
};

OXTScriptForeignPrimitiveType OXTScriptQueryForeignHandlerReturnTypeInModule(OXTScriptModuleBuilderRef build, uindex_t type_index);
uindex_t OXTScriptQueryForeignHandlerParameterCountInModule(OXTScriptModuleBuilderRef build, uindex_t type_index);
OXTScriptForeignPrimitiveType OXTScriptQueryForeignHandlerParameterTypeInModule(OXTScriptModuleBuilderRef build, uindex_t type_index, uindex_t arg_index);

////////////////////////////////////////////////////////////////////////////////

enum OXTJavaCallType {
    OXTJavaCallTypeInstance,
    OXTJavaCallTypeStatic,
    OXTJavaCallTypeNonVirtual,
    OXTJavaCallTypeConstructor,
    OXTJavaCallTypeInterfaceProxy,
    OXTJavaCallTypeGetter,
    OXTJavaCallTypeSetter,
    OXTJavaCallTypeStaticGetter,
    OXTJavaCallTypeStaticSetter,
    
    /* This value is used to indicate that the call type was not known - it is
     * only used internally in libscript. */
    OXTJavaCallTypeUnknown = -1,
};

/* OXTScriptForeignHandlerLanguage describes the type of foreign handler which
 * has been bound - based on language. */
enum OXTScriptForeignHandlerLanguage
{
    /* The handler has not yet been bound, or failed to bind */
    kOXTScriptForeignHandlerLanguageUnknown,
    
    /* The handler should be called using libffi */
    kOXTScriptForeignHandlerLanguageC,
    
    /* The handler has a lc-compile generated shim, so can be called directly */
    kOXTScriptForeignHandlerLanguageBuiltinC,
    
    /* The handler should be called using objc_msgSend */
    kOXTScriptForeignHandlerLanguageObjC,
    
    /* The handler should be called using the JNI */
    kOXTScriptForeignHandlerLanguageJava,
};

/* OXTScriptThreadAffinity describes which thread a foreign handler should be
 * executed on. This applies to Android and iOS, where a handler can either be
 * run on the default (engine) thread, or the UI (main) thread. */
enum OXTScriptThreadAffinity
{
    kOXTScriptThreadAffinityDefault,
    kOXTScriptThreadAffinityUI,
};

/* OXTScriptForeignHandlerObjcCallType describes how to call the objective-c
 * method. */
enum OXTScriptForeignHandlerObjcCallType
{
    /* Call the method using method_invoke on the instance (on the default
     * thread) */
    kOXTScriptForeignHandlerObjcCallTypeInstanceMethod,
    
    /* Call the method using method_invoke on the class instance (on the default
     * thread) */
    kOXTScriptForeignHandlerObjcCallTypeClassMethod,
};

struct OXTScriptForeignHandlerInfo
{
    OXTScriptForeignHandlerLanguage language : 8;
    OXTScriptThreadAffinity thread_affinity : 8;
    union
    {
        struct
        {
            int call_type;
            OXTStringRef library;
            OXTStringRef function;
        } c;
        struct
        {
            OXTScriptForeignHandlerObjcCallType call_type : 8;
            OXTStringRef library;
            OXTStringRef class_name;
            OXTStringRef method_name;
        } objc;
        struct
        {
            OXTJavaCallType call_type : 8;
            OXTStringRef class_name;
            OXTStringRef method_name;
            OXTStringRef arguments;
            OXTStringRef return_type;
        } java;
    };
};

typedef struct OXTScriptForeignHandlerInfo *OXTScriptForeignHandlerInfoRef;

bool OXTScriptForeignHandlerInfoParse(OXTStringRef p_binding, OXTScriptForeignHandlerInfoRef& r_info);
void OXTScriptForeignHandlerInfoRelease(OXTScriptForeignHandlerInfoRef p_info);

////////////////////////////////////////////////////////////////////////////////
// Compiled modules are serialized to disk in the following format:
//
//   byte       magic[0] = 'L'
//   byte       magic[1] = 'C'
//   byte        version[0]
//   byte       version[1]
//   <pickle of module struct>

// The module version will be incremented for every public release of the libscript
// which occurs in which the module binary format changes.
//
// We will only aim to support module formats which have been released as final and
// stable.
//
// The following constants keep track of, and should be updated to reflect the meaning
// of each module version.

#define kOXTScriptModuleVersion_8_0_0_DP_1 0
#define kOXTScriptModuleVersion_8_1_0_DP_2 1
#define kOXTScriptModuleVersion_9_0_0_DP_4 2
#define kOXTScriptCurrentModuleVersion kOXTScriptModuleVersion_9_0_0_DP_4

////////////////////////////////////////////////////////////////////////////////

#endif
