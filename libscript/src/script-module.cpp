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

#include <foundation.h>
#include <foundation-auto.h>
#include <foundation-system.h>

#include <libscript/script.h>
#include <libscript/script-auto.h>

#include "script-private.h"
#include "script-bytecode.hpp"

#include <stddef.h>
#include <stdarg.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

////////////////////////////////////////////////////////////////////////////////

/* Using offsetof() on a non-POD type (e.g. structs with inheritance
 * and classes) is, strictly-speaking, undefined according to the C++
 * standard (because C++'s offsetof is only present for C
 * compatibility and is only defined for operations on C types).
 * Disable GCC's offsetof warnings for these macros */
#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
#endif

OXT_PICKLE_BEGIN_RECORD(OXTScriptDefinedType)
    OXT_PICKLE_UINDEX(index)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptForeignType)
    OXT_PICKLE_STRINGREF(binding)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptOptionalType)
    OXT_PICKLE_UINDEX(type)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptHandlerTypeParameter)
    OXT_PICKLE_INTENUM(OXTScriptHandlerTypeParameterMode, mode)
    OXT_PICKLE_UINDEX(type)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptHandlerType)
    OXT_PICKLE_ARRAY_OF_RECORD(OXTScriptHandlerTypeParameter, parameters, parameter_count)
    OXT_PICKLE_UINDEX(return_type)
    OXT_PICKLE_ARRAY_OF_NAMEREF(parameter_names, parameter_name_count)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptRecordTypeField)
    OXT_PICKLE_NAMEREF(name)
    OXT_PICKLE_UINDEX(type)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptRecordType)
    OXT_PICKLE_ARRAY_OF_RECORD(OXTScriptRecordTypeField, fields, field_count)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_VARIANT(OXTScriptType, kind)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptTypeKindDefined, OXTScriptDefinedType)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptTypeKindForeign, OXTScriptForeignType)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptTypeKindOptional, OXTScriptOptionalType)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptTypeKindHandler, OXTScriptHandlerType)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptTypeKindRecord, OXTScriptRecordType)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptTypeKindForeignHandler, OXTScriptHandlerType)
OXT_PICKLE_END_VARIANT()

//////////

OXT_PICKLE_BEGIN_RECORD(OXTScriptDependency)
    OXT_PICKLE_NAMEREF(name)
    OXT_PICKLE_UINDEX(version)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptExportedDefinition)
    OXT_PICKLE_NAMEREF(name)
    OXT_PICKLE_UINDEX(index)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptImportedDefinition)
    OXT_PICKLE_UINDEX(module)
    OXT_PICKLE_INTENUM(OXTScriptDefinitionKind, kind)
    OXT_PICKLE_NAMEREF(name)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptSyntaxMethod)
    OXT_PICKLE_UINDEX(handler)
    OXT_PICKLE_ARRAY_OF_UINDEX(arguments, argument_count)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptPosition)
    OXT_PICKLE_UINDEX(address)
    OXT_PICKLE_UINDEX(file)
    OXT_PICKLE_UINDEX(line)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptExternalDefinition)
    OXT_PICKLE_UINDEX(index)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptTypeDefinition)
    OXT_PICKLE_UINDEX(type)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptConstantDefinition)
    OXT_PICKLE_UINDEX(value)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptVariableDefinition)
    OXT_PICKLE_UINDEX(type)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptHandlerDefinition)
    OXT_PICKLE_UINDEX(type)
    OXT_PICKLE_ARRAY_OF_UINDEX(local_types, local_type_count)
    OXT_PICKLE_ARRAY_OF_NAMEREF(local_names, local_name_count)
    OXT_PICKLE_UINDEX(start_address)
    OXT_PICKLE_UINDEX(finish_address)
    OXT_PICKLE_INTSET(OXTScriptHandlerAttributes, attributes)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptForeignHandlerDefinition)
    OXT_PICKLE_UINDEX(type)
    OXT_PICKLE_STRINGREF(binding)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptPropertyDefinition)
    OXT_PICKLE_UINDEX(getter)
    OXT_PICKLE_UINDEX(setter)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptEventDefinition)
    OXT_PICKLE_UINDEX(type)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptSyntaxDefinition)
    OXT_PICKLE_UINDEX(variable_count)
    OXT_PICKLE_ARRAY_OF_RECORD(OXTScriptSyntaxMethod, methods, method_count)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(OXTScriptDefinitionGroupDefinition)
    OXT_PICKLE_ARRAY_OF_UINDEX(handlers, handler_count)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_VARIANT(OXTScriptDefinition, kind)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptDefinitionKindExternal, OXTScriptExternalDefinition)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptDefinitionKindType, OXTScriptTypeDefinition)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptDefinitionKindConstant, OXTScriptConstantDefinition)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptDefinitionKindVariable, OXTScriptVariableDefinition)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptDefinitionKindHandler, OXTScriptHandlerDefinition)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptDefinitionKindForeignHandler, OXTScriptForeignHandlerDefinition)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptDefinitionKindProperty, OXTScriptPropertyDefinition)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptDefinitionKindEvent, OXTScriptEventDefinition)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptDefinitionKindSyntax, OXTScriptSyntaxDefinition)
    OXT_PICKLE_VARIANT_CASE(kOXTScriptDefinitionKindDefinitionGroup, OXTScriptDefinitionGroupDefinition)
OXT_PICKLE_END_VARIANT()

OXT_PICKLE_BEGIN_RECORD(OXTScriptModule)
    OXT_PICKLE_INTENUM(OXTScriptModuleKind, module_kind)
    OXT_PICKLE_NAMEREF(name)
    OXT_PICKLE_ARRAY_OF_RECORD(OXTScriptDependency, dependencies, dependency_count)
    OXT_PICKLE_ARRAY_OF_VALUEREF(values, value_count)
    OXT_PICKLE_ARRAY_OF_VARIANT(OXTScriptType, types, type_count)
    OXT_PICKLE_ARRAY_OF_RECORD(OXTScriptExportedDefinition, exported_definitions, exported_definition_count)
    OXT_PICKLE_ARRAY_OF_RECORD(OXTScriptImportedDefinition, imported_definitions, imported_definition_count)
    OXT_PICKLE_ARRAY_OF_VARIANT(OXTScriptDefinition, definitions, definition_count)
    OXT_PICKLE_ARRAY_OF_BYTE(bytecode, bytecode_count)

    OXT_PICKLE_ARRAY_OF_NAMEREF(definition_names, definition_name_count)
    OXT_PICKLE_ARRAY_OF_NAMEREF(source_files, source_file_count)
    OXT_PICKLE_ARRAY_OF_RECORD(OXTScriptPosition, positions, position_count)
OXT_PICKLE_END_RECORD()

/* Re-enable invalid-offsetof warnings */
#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif

////////////////////////////////////////////////////////////////////////////////

static OXTScriptModule *s_modules = nil;
static OXTScriptModule **s_context_slot_owners = nil;
static uindex_t s_context_slot_count;

////////////////////////////////////////////////////////////////////////////////

static OXTStringRef __OXTScriptDefinitionKindToString(OXTScriptDefinitionKind p_kind)
{
    switch(p_kind)
    {
        case kOXTScriptDefinitionKindNone: return OXTSTR("unknown");
        case kOXTScriptDefinitionKindExternal: return OXTSTR("external");
        case kOXTScriptDefinitionKindType: return OXTSTR("type");
        case kOXTScriptDefinitionKindConstant: return OXTSTR("constant");
        case kOXTScriptDefinitionKindVariable: return OXTSTR("variable");
        case kOXTScriptDefinitionKindHandler: return OXTSTR("handler");
        case kOXTScriptDefinitionKindForeignHandler: return OXTSTR("handler");
        case kOXTScriptDefinitionKindProperty: return OXTSTR("property");
        case kOXTScriptDefinitionKindEvent: return OXTSTR("event");
        case kOXTScriptDefinitionKindSyntax: return OXTSTR("syntax");
        case kOXTScriptDefinitionKindDefinitionGroup: return OXTSTR("group");
        default:
            return OXTSTR("unknown");
    }
    
    return kOXTEmptyString;
}

////////////////////////////////////////////////////////////////////////////////

void OXTScriptDestroyModule(OXTScriptModuleRef self)
{
    __OXTScriptValidateObjectAndKind__(self, kOXTScriptObjectKindModule);
    
    // Call the finalizer, if any.
    if (self->finalizer != nullptr)
    {
        self->finalizer();
    }
    
    // Release the bits pickle-release doesn't touch.
    for(uindex_t i = 0; i < self -> dependency_count; i++)
        if (self -> dependencies[i] . instance != nil)
            OXTScriptReleaseInstance(self -> dependencies[i] . instance);
    for(uindex_t i = 0; i < self -> type_count; i++)
        if (self -> types[i] -> typeinfo != nil)
            OXTValueRelease(self -> types[i] -> typeinfo);
    for(uindex_t i = 0; i < self -> definition_count; i++)
        if (self -> definitions[i] -> kind == kOXTScriptDefinitionKindForeignHandler)
        {
            OXTScriptForeignHandlerDefinition *t_def;
            t_def = static_cast<OXTScriptForeignHandlerDefinition *>(self -> definitions[i]);
            switch(t_def->language)
            {
            case kOXTScriptForeignHandlerLanguageUnknown:
                break;
            case kOXTScriptForeignHandlerLanguageC:
                break;
            case kOXTScriptForeignHandlerLanguageBuiltinC:
                break;
            case kOXTScriptForeignHandlerLanguageObjC:
                OXTMemoryDelete(t_def->objc.function_cif);
                break;
            case kOXTScriptForeignHandlerLanguageJava:
                OXTValueRelease(t_def->java.class_name);
                break;
            }
        }
    
    // Remove ourselves from the context slot owners list.
    for(uindex_t i = 0; i < s_context_slot_count; i++)
        if (s_context_slot_owners[i] == self)
            s_context_slot_owners[i] = nil;
    
    // Remove ourselves from the global module list.
    if (s_modules == self)
        s_modules = self -> next_module;
    else
        for(OXTScriptModule *t_module = s_modules; t_module != nil; t_module = t_module -> next_module)
            if (t_module -> next_module == self)
            {
                t_module -> next_module = self -> next_module;
                break;
            }
    
    // Free any loaded libraries
    if (self->libraries != nullptr)
    {
        OXTValueRelease(self->libraries);
    }
    
    // Free the compiled module representation
    OXTPickleRelease(kOXTScriptModulePickleInfo, self);
}

// Whether the definition is that of a handler, of this module or of the one it is from.
static bool
__OXTScriptIsDefinitionAHandler(OXTScriptModuleRef self,
							   uindex_t p_index)
{
	if (p_index >= self->definition_count)
		return false;
	
	OXTScriptDefinitionKind t_kind = self->definitions[p_index]->kind;
	if (t_kind == kOXTScriptDefinitionKindExternal)
	{
		auto t_external = static_cast<OXTScriptExternalDefinition *>(self->definitions[p_index]);
		t_kind = self->imported_definitions[t_external->index].kind;
	}
	
	return t_kind == kOXTScriptDefinitionKindHandler ||
		t_kind == kOXTScriptDefinitionKindForeignHandler;
}

// Whether the type can be that of a handler. (Not one with a name: what the parameters
// are called is found through it.)
static bool
__OXTScriptIsTypeForAHandler(OXTScriptModuleRef self,
							uindex_t p_index)
{
	return p_index < self->type_count &&
		(self->types[p_index]->kind == kOXTScriptTypeKindHandler ||
		 self->types[p_index]->kind == kOXTScriptTypeKindForeignHandler);
}

static bool
__OXTScriptIsTypeWellFormed(OXTScriptModuleRef self,
						   OXTScriptType *p_type)
{
	switch(p_type->kind)
	{
		case kOXTScriptTypeKindDefined:
		{
			auto t_type = static_cast<OXTScriptDefinedType *>(p_type);
			if (t_type->index >= self->definition_count)
				return false;
			
			OXTScriptDefinition *t_definition = self->definitions[t_type->index];
			if (t_definition->kind == kOXTScriptDefinitionKindExternal)
			{
				auto t_external = static_cast<OXTScriptExternalDefinition *>(t_definition);
				return self->imported_definitions[t_external->index].kind == kOXTScriptDefinitionKindType;
			}
			
			return t_definition->kind == kOXTScriptDefinitionKindType;
		}
		
		case kOXTScriptTypeKindForeign:
			return true;
		
		case kOXTScriptTypeKindOptional:
			return static_cast<OXTScriptOptionalType *>(p_type)->type < self->type_count;
		
		case kOXTScriptTypeKindRecord:
		{
			auto t_type = static_cast<OXTScriptRecordType *>(p_type);
			for(uindex_t i = 0; i < t_type->field_count; i++)
			{
				if (t_type->fields[i].type >= self->type_count)
					return false;
			}
			return true;
		}
		
		case kOXTScriptTypeKindHandler:
		case kOXTScriptTypeKindForeignHandler:
		{
			auto t_type = static_cast<OXTScriptHandlerType *>(p_type);
			for(uindex_t i = 0; i < t_type->parameter_count; i++)
			{
				if (t_type->parameters[i].type >= self->type_count ||
					t_type->parameters[i].mode >= kOXTScriptHandlerTypeParameterMode__Last)
					return false;
			}
			return t_type->return_type < self->type_count &&
				(t_type->parameter_name_count == 0 ||
				 t_type->parameter_name_count == t_type->parameter_count);
		}
	}
	
	return false;
}

static bool
__OXTScriptIsDefinitionWellFormed(OXTScriptModuleRef self,
								 OXTScriptDefinition *p_definition)
{
	switch(p_definition->kind)
	{
		case kOXTScriptDefinitionKindType:
			return static_cast<OXTScriptTypeDefinition *>(p_definition)->type < self->type_count;
		
		case kOXTScriptDefinitionKindConstant:
			return static_cast<OXTScriptConstantDefinition *>(p_definition)->value < self->value_count;
		
		case kOXTScriptDefinitionKindVariable:
			return static_cast<OXTScriptVariableDefinition *>(p_definition)->type < self->type_count;
		
		case kOXTScriptDefinitionKindHandler:
		{
			auto t_handler = static_cast<OXTScriptHandlerDefinition *>(p_definition);
			for(uindex_t i = 0; i < t_handler->local_type_count; i++)
			{
				if (t_handler->local_types[i] >= self->type_count)
					return false;
			}
			return __OXTScriptIsTypeForAHandler(self, t_handler->type) &&
				t_handler->start_address <= t_handler->finish_address &&
				t_handler->finish_address <= self->bytecode_count;
		}
		
		case kOXTScriptDefinitionKindForeignHandler:
			return __OXTScriptIsTypeForAHandler(self, static_cast<OXTScriptForeignHandlerDefinition *>(p_definition)->type);
		
		case kOXTScriptDefinitionKindProperty:
		{
			auto t_property = static_cast<OXTScriptPropertyDefinition *>(p_definition);
			// (They are numbered from 1, and 0 stands for none)
			return t_property->getter <= self->definition_count &&
				t_property->setter <= self->definition_count;
		}
		
		case kOXTScriptDefinitionKindEvent:
			return static_cast<OXTScriptEventDefinition *>(p_definition)->type < self->type_count;
		
		case kOXTScriptDefinitionKindDefinitionGroup:
		{
			auto t_group = static_cast<OXTScriptDefinitionGroupDefinition *>(p_definition);
			for(uindex_t i = 0; i < t_group->handler_count; i++)
			{
				if (!__OXTScriptIsDefinitionAHandler(self, t_group->handlers[i]))
					return false;
			}
			return true;
		}
		
		default:
			// (Those from another module have been checked, and nothing looks at the
			// others when the module runs)
			return true;
	}
}

// Whether the value, with all that is in it, is one that code can have. (A file can have a
// type where a value is, and nothing knows what type that would be of.)
static bool
__OXTScriptIsValueWellFormed(OXTValueRef p_value)
{
	switch(OXTValueGetTypeCode(p_value))
	{
		case kOXTValueTypeCodeTypeInfo:
			return false;
		
		case kOXTValueTypeCodeProperList:
		{
			auto t_list = static_cast<OXTProperListRef>(p_value);
			for(uindex_t i = 0; i < OXTProperListGetLength(t_list); i++)
			{
				if (!__OXTScriptIsValueWellFormed(OXTProperListFetchElementAtIndex(t_list, i)))
					return false;
			}
			return true;
		}
		
		case kOXTValueTypeCodeArray:
		{
			uintptr_t t_iterator = 0;
			OXTNameRef t_key;
			OXTValueRef t_element;
			while(OXTArrayIterate(static_cast<OXTArrayRef>(p_value), t_iterator, t_key, t_element))
			{
				if (!__OXTScriptIsValueWellFormed(t_element))
					return false;
			}
			return true;
		}
		
		default:
			return true;
	}
}

// The parts of a module refer to each other by their numbers. As its file may be damaged,
// this is whether there is something with each of these numbers, and whether it is of a
// kind that can be there. (What the bytecode refers to is checked when that is, in
// OXTScriptValidateModule.)
static bool
__OXTScriptIsModuleWellFormed(OXTScriptModuleRef self)
{
	if (self->module_kind >= kOXTScriptModuleKind__Last)
		return false;
	
	for(uindex_t i = 0; i < self->imported_definition_count; i++)
	{
		if (self->imported_definitions[i].module >= self->dependency_count ||
			self->imported_definitions[i].kind >= kOXTScriptDefinitionKind__Last)
			return false;
	}
	
	// (Before all else that can refer to such a definition)
	for(uindex_t i = 0; i < self->definition_count; i++)
	{
		if (self->definitions[i]->kind == kOXTScriptDefinitionKindExternal &&
			static_cast<OXTScriptExternalDefinition *>(self->definitions[i])->index >= self->imported_definition_count)
			return false;
	}
	
	for(uindex_t i = 0; i < self->type_count; i++)
	{
		if (!__OXTScriptIsTypeWellFormed(self, self->types[i]))
			return false;
	}
	
	for(uindex_t i = 0; i < self->definition_count; i++)
	{
		if (!__OXTScriptIsDefinitionWellFormed(self, self->definitions[i]))
			return false;
	}
	
	for(uindex_t i = 0; i < self->value_count; i++)
	{
		if (!__OXTScriptIsValueWellFormed(self->values[i]))
			return false;
	}
	
	for(uindex_t i = 0; i < self->exported_definition_count; i++)
	{
		if (self->exported_definitions[i].index >= self->definition_count)
			return false;
	}
	
	return self->definition_name_count == 0 ||
		self->definition_name_count == self->definition_count;
}

////////////////////////////////////////////////////////////////////////////////

// Whether the handler's bytecode can be run: every operation is one with arguments that
// it can have, and the last is a return. The parameters and the variables of the handler
// are its first registers, and all that it has are counted.
bool OXTScriptValidateHandlerBytecode(OXTScriptModuleRef self,
									 OXTScriptHandlerDefinition *p_handler,
									 uindex_t p_parameter_count,
									 uindex_t& r_register_count)
{
	const byte_t *t_start = self->bytecode + p_handler->start_address;
	const byte_t *t_limit = self->bytecode + p_handler->finish_address;
	if (t_start == t_limit)
		return false;
	
	OXTScriptValidateState t_state;
	t_state.error = false;
	t_state.module = self;
	t_state.handler = p_handler;
	t_state.register_limit = p_parameter_count + p_handler->local_type_count;
	t_state.maximum_register_limit = t_state.register_limit + uindex_t(t_limit - t_start);
	
	// Where the operations begin has to be known before any of them is checked, as some
	// jump to a later one.
	OXTAutoArray<bool> t_operation_starts;
	if (!t_operation_starts.New(uindex_t(t_limit - t_start)))
		return false;
	
	const byte_t *t_bytecode = t_start;
	while(t_bytecode != t_limit)
	{
		t_operation_starts[uindex_t(t_bytecode - t_start)] = true;
		
		if (!OXTScriptBytecodeIterate(t_bytecode,
									 t_limit,
									 t_state.operation,
									 t_state.argument_count,
									 t_state.arguments) ||
			t_state.operation > kOXTScriptBytecodeOp__Last)
			return false;
	}
	
	t_state.operation_starts = t_operation_starts.Ptr();
	
	t_bytecode = t_start;
	while(t_bytecode != t_limit)
	{
		t_state.current_address = uindex_t(t_bytecode - self->bytecode);
		
		if (!OXTScriptBytecodeIterate(t_bytecode,
									 t_limit,
									 t_state.operation,
									 t_state.argument_count,
									 t_state.arguments))
			return false;
		
		OXTScriptBytecodeValidate(t_state);
		if (t_state.error)
			return false;
	}
	
	if (t_state.operation != kOXTScriptBytecodeOpReturn)
		return false;
	
	r_register_count = t_state.register_limit;
	return true;
}

bool OXTScriptValidateModule(OXTScriptModuleRef self)
{
    // (A module that could not be used before may be usable now)
    self -> slot_count = 0;
    
    for(uindex_t i = 0; i < self -> definition_count; i++)
	{
        if (self -> definitions[i] -> kind == kOXTScriptDefinitionKindVariable)
        {
            OXTScriptVariableDefinition *t_variable;
            t_variable = static_cast<OXTScriptVariableDefinition *>(self -> definitions[i]);
            t_variable -> slot_index = self -> slot_count++;
        }
        else if (self -> definitions[i] -> kind == kOXTScriptDefinitionKindHandler)
        {
			OXTScriptHandlerDefinition *t_handler;
			t_handler = static_cast<OXTScriptHandlerDefinition *>(self -> definitions[i]);
			
			OXTTypeInfoRef t_signature;
			t_signature = self -> types[t_handler -> type] -> typeinfo;
			
            // The total number of slots we need is that of the registers.
			if (!OXTScriptValidateHandlerBytecode(self,
												 t_handler,
												 OXTHandlerTypeInfoGetParameterCount(t_signature),
												 t_handler -> slot_count))
			{
				if (OXTErrorIsPending())
					return false;
				
				return OXTErrorThrowGenericWithMessage(OXTSTR("%{name} is not valid - malformed bytecode"),
													  "name", self -> name,
													  nil);
			}
        }
	}
	
    return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTScriptModuleRef OXTScriptRetainModule(OXTScriptModuleRef self)
{
    __OXTScriptValidateObjectAndKind__(self, kOXTScriptObjectKindModule);
    
    return (OXTScriptModuleRef)OXTScriptRetainObject(self);
}

void OXTScriptReleaseModule(OXTScriptModuleRef self)
{
	if (nil == self)
		return;

    __OXTScriptValidateObjectAndKind__(self, kOXTScriptObjectKindModule);
    
    OXTScriptReleaseObject(self);
}

uint32_t OXTScriptGetRetainCountOfModule(OXTScriptModuleRef self)
{
	if (nil == self)
		return 0;
	
	__OXTScriptValidateObjectAndKind__(self, kOXTScriptObjectKindModule);
	
	return OXTScriptGetRetainCountOfObject(self);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTScriptCreateModuleFromStream(OXTStreamRef stream, OXTScriptModuleRef& r_module)
{
    uint8_t t_header[4];
    if (!OXTStreamRead(stream, t_header, 4))
        return false;
    
    // If this fails, then it definitely isn't a LiveCode module.
    if (t_header[0] != 'L' ||
        t_header[1] != 'C')
        return OXTErrorThrowGeneric(OXTSTR("not a module"));
    
    // If this fails, then it is a potentially a LiveCode module, but in a format
    // we do not support.
    if (t_header[2] != ((kOXTScriptCurrentModuleVersion >> 0) & 0xFF) ||
        t_header[3] != ((kOXTScriptCurrentModuleVersion >> 8) & 0xFF))
        return OXTErrorThrowGeneric(OXTSTR("module format not supported"));
    
    // If this fails then we've run out of memory (oh well - not much to be done!).
    OXTScriptModule *t_module;
    if (!OXTScriptCreateObject(kOXTScriptObjectKindModule, t_module))
        return false;
    
    // initialize licensed state
    t_module->licensed = true;
    
    // If the unpickling fails, there's nothing we can do.
    if (!OXTPickleRead(stream, kOXTScriptModulePickleInfo, t_module))
    {
        OXTScriptDestroyObject(t_module);
        
        // If there is a pending error then its out of memory, otherwise report
        // that we haven't been able to unpickle.
        if (!OXTErrorIsPending())
            return OXTErrorThrowGeneric(OXTSTR("error reading module"));
        
        return false;
    }
    
    if (!__OXTScriptIsModuleWellFormed(t_module))
    {
        OXTScriptDestroyObject(t_module);
        return OXTErrorThrowGeneric(OXTSTR("error reading module"));
    }
    
    // If there is already a module with the same name in memory, there's nothing we can do.
    for(OXTScriptModule *t_other_module = s_modules; t_other_module != nil; t_other_module = t_other_module -> next_module)
        if (OXTNameIsEqualToCaseless(t_other_module -> name, t_module -> name))
        {
            OXTScriptDestroyObject(t_module);
            return OXTErrorThrowGeneric(OXTSTR("module already loaded"));
        }
    
    // Link our module into the global module list.
    t_module -> next_module = s_modules;
    s_modules = t_module;
    
    // Return the shiny new module.
    r_module = t_module;
    
    return true;
}

OXT_DLLEXPORT_DEF bool
OXTScriptCreateModuleFromData (OXTDataRef data,
                              OXTScriptModuleRef & r_module)
{
	OXTAutoValueRefBase<OXTStreamRef> t_stream;
	OXTAutoScriptModuleRef t_module;

	if (!OXTMemoryInputStreamCreate (OXTDataGetBytePtr (data),
	                                OXTDataGetLength (data),
	                                &t_stream))
		return false;

	if (!OXTScriptCreateModuleFromStream (*t_stream, &t_module))
		return false;

	r_module = OXTScriptRetainModule (*t_module);
	return true;
}

OXT_DLLEXPORT_DEF bool
OXTScriptCreateModulesFromStream(OXTStreamRef p_stream,
                                OXTAutoScriptModuleRefArray& x_modules)
{
    size_t t_available = 0;
    do
    {
        OXTAutoScriptModuleRef t_module;

        if (!OXTScriptCreateModuleFromStream(p_stream, &t_module))
            return false;

        if (!x_modules.Push(*t_module))
            return false;

        if (!OXTStreamGetAvailableForRead(p_stream, t_available))
            return false;
    }
    while (t_available > 0);

    return true;
}

OXT_DLLEXPORT_DEF bool
OXTScriptCreateModulesFromData(OXTDataRef p_data,
                              OXTAutoScriptModuleRefArray& x_modules)
{
    OXTAutoValueRefBase<OXTStreamRef> t_stream;

    if (!OXTMemoryInputStreamCreate(OXTDataGetBytePtr(p_data),
                                   OXTDataGetLength(p_data),
                                   &t_stream))
        return false;

    return OXTScriptCreateModulesFromStream(*t_stream, x_modules);
}

void
OXTScriptConfigureBuiltinModule(OXTScriptModuleRef p_module,
                               bool (*p_initializer)(void),
                               void (*p_finalizer)(void),
                               void **p_builtins)
{
    p_module->initializer = p_initializer;
    p_module->finalizer = p_finalizer;
    p_module->builtins = p_builtins;
}

bool OXTScriptLookupModule(OXTNameRef p_name, OXTScriptModuleRef& r_module)
{
    for(OXTScriptModule *t_module = s_modules; t_module != nil; t_module = t_module -> next_module)
        if (OXTNameIsEqualToCaseless(p_name, t_module -> name))
        {
            r_module = t_module;
            return true;
        }
    
    return false;
}

OXTNameRef OXTScriptGetNameOfModule(OXTScriptModuleRef self)
{
    return self -> name;
}

bool OXTScriptIsModuleALibrary(OXTScriptModuleRef self)
{
    return self -> module_kind == kOXTScriptModuleKindLibrary;
}

bool OXTScriptIsModuleAWidget(OXTScriptModuleRef self)
{
    return self -> module_kind == kOXTScriptModuleKindWidget;
}

// Makes the typeinfo of a type, and those of the types that it is made of first. They may
// come after it: a type can be used above the line that defines it.
static bool
__OXTScriptEnsureTypeInfo(OXTScriptModuleRef self,
                         uindex_t p_index,
                         bool *x_in_progress)
{
    if (self -> types[p_index] -> typeinfo != nil)
        return true;
    
    if (x_in_progress[p_index])
        return OXTErrorThrowGenericWithMessage(OXTSTR("%{name} not usable - a type refers to itself"),
                                              "name", self -> name,
                                              nil);
    x_in_progress[p_index] = true;
    
    // (As many types that are made of each other are in no module that was compiled)
    if (OXTScriptIsCallStackNearlyFull())
        return OXTErrorThrowOutOfMemory();
    
    auto t_ensure = [&](uindex_t p_other_index) {
        return __OXTScriptEnsureTypeInfo(self, p_other_index, x_in_progress);
    };
    
    OXTAutoTypeInfoRef t_typeinfo;
    switch(self -> types[p_index] -> kind)
    {
        case kOXTScriptTypeKindDefined:
        {
            OXTScriptDefinedType *t_type;
            t_type = static_cast<OXTScriptDefinedType *>(self -> types[p_index]);
            
            OXTScriptDefinition *t_def;
            t_def = self -> definitions[t_type -> index];
            if (t_def -> kind == kOXTScriptDefinitionKindType)
            {
                OXTNameRef t_public_name;
                t_public_name = nil;
                for(uindex_t j = 0; j < self -> exported_definition_count; j++)
                    if (self -> exported_definitions[j] . index == t_type -> index)
                    {
                        t_public_name = self -> exported_definitions[j] . name;
                        break;
                    }
                
                OXTScriptTypeDefinition *t_type_def;
                t_type_def = static_cast<OXTScriptTypeDefinition *>(t_def);
                if (!t_ensure(t_type_def -> type))
                    return false;
                
                if (t_public_name != nil)
                {
                    OXTAutoStringRef t_name_string;
                    if (!OXTStringFormat(&t_name_string, "%@.%@", self -> name, t_public_name))
                        return false; // oom
                    
                    OXTNewAutoNameRef t_name;
                    if (!OXTNameCreate(*t_name_string, &t_name))
                        return false; // oom
                    
                    // If the target type is an alias, named type or optional type then
                    // we just create an alias. Otherwise it must be a record, foreign,
                    // handler type - this means it must be named.
                    OXTTypeInfoRef t_target_type;
                    t_target_type = self -> types[t_type_def -> type] -> typeinfo;
                    if (OXTTypeInfoIsAlias(t_target_type) ||
                        OXTTypeInfoIsNamed(t_target_type) ||
                        OXTTypeInfoIsOptional(t_target_type))
                    {
                        if (!OXTAliasTypeInfoCreate(*t_name, t_target_type, &t_typeinfo))
                            return false; // oom
                    }
                    else
                    {
                        if (!OXTNamedTypeInfoCreate(*t_name, &t_typeinfo))
                            return false; // oom
                        
                        if (!OXTNamedTypeInfoBind(*t_typeinfo, t_target_type))
                            return false; // oom
                    }
                }
                else
                {
                    if (!OXTAliasTypeInfoCreate(kOXTEmptyName, self -> types[t_type_def -> type] -> typeinfo, &t_typeinfo))
                        return false; // oom
                }
            }
            else if (t_def -> kind == kOXTScriptDefinitionKindExternal)
            {
                OXTScriptExternalDefinition *t_ext_def;
                t_ext_def = static_cast<OXTScriptExternalDefinition *>(t_def);
                
                OXTScriptImportedDefinition *t_import;
                t_import = &self -> imported_definitions[t_ext_def -> index];
                
                OXTScriptModuleRef t_module;
                t_module = t_import -> resolved_module;
                t_typeinfo = t_module -> types[static_cast<OXTScriptTypeDefinition *>(t_import -> resolved_definition) -> type] -> typeinfo;
            }
            else
                return false;
        }
        break;
        case kOXTScriptTypeKindOptional:
        {
            OXTScriptOptionalType *t_type;
            t_type = static_cast<OXTScriptOptionalType *>(self -> types[p_index]);
            if (!t_ensure(t_type -> type))
                return false;
            if (!OXTOptionalTypeInfoCreate(self -> types[t_type -> type] -> typeinfo, &t_typeinfo))
                return false; // oom
        }
        break;
        case kOXTScriptTypeKindForeign:
        {
            OXTScriptForeignType *t_type;
            t_type = static_cast<OXTScriptForeignType *>(self -> types[p_index]);
            
            uindex_t t_offset = 0;
            if (!OXTStringFirstIndexOfChar(t_type->binding, ':', 0, kOXTStringOptionCompareExact, t_offset))
            {
                bool t_is_builtin = false;
                void *t_symbol = nullptr;
                integer_t t_ordinal = 0;
                if (self->builtins != nullptr &&
                    OXTTypeConvertStringToLongInteger(t_type->binding, t_ordinal))
                {
                    t_symbol = self->builtins[t_ordinal];
                    t_is_builtin = true;
                }
                else
                {
                    t_symbol = OXTSLibraryLookupSymbol(OXTScriptGetLibrary(),
                                                      t_type->binding);
                    t_is_builtin = false;
                }
                
                if (t_symbol == nullptr)
                {
                    return OXTErrorThrowGenericWithMessage(OXTSTR("%{name} not usable - unable to resolve foreign type '%{type}'"),
                                                          "name", self -> name,
                                                          "type", t_type -> binding,
                                                          nil);
                }

                /* The symbol is a function that returns a type info reference. */
                OXTTypeInfoRef t_typeinfo_bare = nil;
                if (t_is_builtin)
                {
                    void (*t_type_func_builtin)(void*rv, void**av) = (void(*)(void*, void**))t_symbol;
                    t_type_func_builtin(&t_typeinfo_bare, nullptr);
                }
                else
                {
                    OXTTypeInfoRef (*t_type_func)(void) = (OXTTypeInfoRef (*)(void)) t_symbol;
                    t_typeinfo_bare = t_type_func();
                }
                
                if (t_typeinfo_bare != nil)
                    t_typeinfo = t_typeinfo_bare;
            }
            else
            {
#if defined(__EMSCRIPTEN__) // Skip foreign type constructor check on emscripten
                t_typeinfo = kOXTNullTypeInfo;
#else
                OXTAutoStringRef t_type_func, t_args;
                if (!OXTStringDivideAtChar(t_type->binding, ':', kOXTStringOptionCompareExact, &t_type_func, &t_args))
                {
                    return false;
                }
                
                void *t_symbol =
                        OXTSLibraryLookupSymbol(OXTScriptGetLibrary(),
                                               *t_type_func);
                if (t_symbol == nullptr)
                {
                    return OXTErrorThrowGenericWithMessage(OXTSTR("%{name} not usable - unable to resolve foreign type constructor '%{type}'"),
                                                          "name", self -> name,
                                                          "type", *t_type_func,
                                                          nil);
                }
                
                bool (*t_type_constructor)(OXTStringRef p_binding, OXTTypeInfoRef& r_typeinfo) =
                        (bool(*)(OXTStringRef, OXTTypeInfoRef&))t_symbol;
                
                if (!t_type_constructor(*t_args, &t_typeinfo))
                {
                    return false;
                }
#endif
            }
        }
        break;
        case kOXTScriptTypeKindRecord:
        {
            OXTScriptRecordType *t_type;
            t_type = static_cast<OXTScriptRecordType *>(self -> types[p_index]);
            
            OXTAutoArray<OXTRecordTypeFieldInfo> t_fields;
            for(uindex_t j = 0; j < t_type -> field_count; j++)
            {
                if (!t_ensure(t_type -> fields[j] . type))
                    return false;
                
                OXTRecordTypeFieldInfo t_field;
                t_field . name = t_type -> fields[j] . name;
                t_field . type = self -> types[t_type -> fields[j] . type] -> typeinfo;
                if (!t_fields . Push(t_field))
                    return false; // oom
            }
            
            if (!OXTRecordTypeInfoCreate(t_fields . Ptr(), t_type -> field_count, &t_typeinfo))
                return false; // oom
        }
        break;
        case kOXTScriptTypeKindHandler:
        case kOXTScriptTypeKindForeignHandler:
        {
            OXTScriptHandlerType *t_type;
            t_type = static_cast<OXTScriptHandlerType *>(self -> types[p_index]);
            
            OXTAutoArray<OXTHandlerTypeFieldInfo> t_parameters;
            for(uindex_t j = 0; j < t_type -> parameter_count; j++)
            {
                if (!t_ensure(t_type -> parameters[j] . type))
                    return false;
                
                OXTHandlerTypeFieldInfo t_parameter;
                t_parameter . mode = t_type -> parameters[j] . GetFieldMode();
                t_parameter . type = self -> types[t_type -> parameters[j] . type] -> typeinfo;
                if (!t_parameters . Push(t_parameter))
                    return false;
            }
            
            if (!t_ensure(t_type -> return_type))
                return false;
            
            if (t_type -> kind == kOXTScriptTypeKindHandler)
            {
                if (!OXTHandlerTypeInfoCreate(t_parameters . Ptr(), t_type -> parameter_count, self -> types[t_type -> return_type] -> typeinfo, &t_typeinfo))
                    return false; // oom
            }
            else
            {
                if (!OXTForeignHandlerTypeInfoCreate(t_parameters . Ptr(), t_type -> parameter_count, self -> types[t_type -> return_type] -> typeinfo, &t_typeinfo))
                    return false; // oom
            }
        }
        break;
    }
    
    if (*t_typeinfo == nil)
        return OXTErrorThrowGenericWithMessage(OXTSTR("%{name} not usable - unable to resolve a foreign type"),
                                              "name", self -> name,
                                              nil);
    
    self -> types[p_index] -> typeinfo = OXTValueRetain(*t_typeinfo);
    
    return true;
}

bool OXTScriptEnsureModuleIsUsable(OXTScriptModuleRef self)
{
    // If the module has already been ensured as usable, we are done.
    if (self -> is_usable)
        return true;

	/* If the module is already marked as being checked for usability,
	 * then there must be a cyclic module dependency. */
	if (self -> is_in_usable_check)
		return OXTErrorThrowGeneric(OXTSTR("cyclic module dependency"));
    
	self -> is_in_usable_check = true;
    
    // First ensure we can resolve all its external dependencies.
    for(uindex_t i = 0; i < self -> dependency_count; i++)
    {
        OXTScriptModuleRef t_module;
        if (!OXTScriptLookupModule(self -> dependencies[i] . name, t_module))
        {
            OXTErrorThrowGenericWithMessage(OXTSTR("%{name} not usable - dependent module not found %{dependency}"),
                                           "name", self -> name,
                                           "dependency", self -> dependencies[i] . name,
                                           nil);
			goto error_cleanup;
        }
        
        // A used module must not be a widget.
        if (t_module -> module_kind == kOXTScriptModuleKindWidget)
        {
            OXTErrorThrowGenericWithMessage(OXTSTR("%{name} not usable - depends on widget module %{dependency}"),
                                           "name", self -> name,
                                           "dependency", self -> dependencies[i] . name,
                                           nil);
			goto error_cleanup;
        }
        
        // A used module must be usable - do this before resolving imports so
        // chained imports work.
        if (!OXTScriptEnsureModuleIsUsable(t_module))
			goto error_cleanup;
        
        // Check all the imported definitions from the module, and compute indicies.
        for(uindex_t t_import = 0; t_import < self -> imported_definition_count; t_import++)
        {
            OXTScriptImportedDefinition *t_import_def;
            t_import_def = &self -> imported_definitions[t_import];
            if (t_import_def -> module != i)
                continue;
            
            OXTScriptDefinition *t_def;
            if (!OXTScriptLookupDefinitionInModule(t_module, t_import_def -> name, t_def))
            {
                OXTErrorThrowGenericWithMessage(OXTSTR("%{name} not usable - %{dependency}.%{definition} not found"),
                                               "name", self -> name,
                                               "dependency", self -> dependencies[i] . name,
                                               "definition", t_import_def -> name,
                                               nil);
				goto error_cleanup;
            }
            
            OXTScriptModuleRef t_mod;
            if (t_def -> kind == kOXTScriptDefinitionKindExternal)
            {
                OXTScriptExternalDefinition *t_ext_def;
                t_ext_def = static_cast<OXTScriptExternalDefinition *>(t_def);
                t_mod = t_module -> imported_definitions[t_ext_def -> index] . resolved_module;
                t_def = t_module -> imported_definitions[t_ext_def -> index] . resolved_definition;
            }
            else
                t_mod = t_module;
            
            if (t_def -> kind != t_import_def -> kind)
            {
                if (t_import_def -> kind != kOXTScriptDefinitionKindHandler ||
                    t_def -> kind != kOXTScriptDefinitionKindForeignHandler)
                {
                    OXTErrorThrowGenericWithMessage(OXTSTR("%{name} not usable - %{dependency}.%{definition} expected to be %{expected}, but is %{actual}"),
                                                         "name", self -> name,
                                                         "dependency", self -> dependencies[i] . name,
                                                         "definition", t_import_def -> name,
                                                         "expected", __OXTScriptDefinitionKindToString(t_import_def -> kind),
                                                         "actual", __OXTScriptDefinitionKindToString(t_def -> kind),
                                                         nil);
                    goto error_cleanup;
                }
            }
            
            // Check that signatures match.
            
            t_import_def -> resolved_definition = t_def;
            t_import_def -> resolved_module = t_mod;
        }
        
        // Now create the instance we need - if this fails its due to out of memory. (There
        // is one if this module couldn't be made usable before)
        if (self -> dependencies[i] . instance == nil &&
            !OXTScriptCreateInstanceOfModule(t_module, self -> dependencies[i] . instance))
			goto error_cleanup;
    }

    // Now call the initializer, if any.
    if (self->initializer != nullptr)
    {
        if (!self->initializer())
            goto error_cleanup;
    }
    
    // Now build all the typeinfo's
    {
        OXTAutoArray<bool> t_in_progress;
        if (!t_in_progress.New(self -> type_count))
            goto error_cleanup;
        for(uindex_t i = 0; i < self -> type_count; i++)
            if (!__OXTScriptEnsureTypeInfo(self, i, t_in_progress.Ptr()))
                goto error_cleanup;
    }
    
    // First validate the module - if this fails we do nothing more.
    if (!OXTScriptValidateModule(self))
		goto error_cleanup;
    
    // Now bind all the public types.
    
    self -> is_usable = true;
	self -> is_in_usable_check = false;
    
    return true;

 error_cleanup:
	self -> is_in_usable_check = false;
	return false;
}

bool
OXTScriptLoadModuleLibrary(OXTScriptModuleRef self,
                          OXTStringRef p_library_name_string,
                          OXTSLibraryRef& r_library)
{
    /* If the string is empty, then use the library containing libscript (i.e.
     * 'builtin'). */
    if (OXTStringIsEmpty(p_library_name_string))
    {
        r_library = OXTScriptGetLibrary();
        return true;
    }
    
    /* Create a nameref for the library so we can lookup up in the module's
     * library list. */
    OXTNewAutoNameRef t_library_name;
    if (!OXTNameCreate(p_library_name_string,
                      &t_library_name))
    {
        return false;
    }
    
    /* If there is a libraries array, then check whether the library has been
     * loaded before, and if so use that library. Otherwise create the libraries
     * array. */
    if (self->libraries != nullptr)
    {
        if (OXTArrayFetchValue(self->libraries,
                              true,
                              *t_library_name,
                              (OXTValueRef&)r_library))
        {
            return true;
        }
    }
    else
    {
        if (!OXTArrayCreateMutable(self->libraries))
        {
            return false;
        }
    }
    
    /* Attempt to load the library */
    OXTSAutoLibraryRef t_library;
    if (!OXTScriptLoadLibrary(self,
                             p_library_name_string,
                             &t_library))
    {
        return false;
    }
    
    /* Store the library in the libraries array for the module. */
    if (!OXTArrayStoreValue(self->libraries,
                           true,
                           *t_library_name,
                           *t_library))
    {
        return false;
    }
    
    /* Return the library (unretained - as the module holds a reference through
     * its array). */
    r_library = *t_library;
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

static bool
__OXTScriptCopyDefinitionsOfModule(OXTScriptModuleRef self,
								  OXTScriptDefinitionKind p_kind,
								  /* copy */ OXTProperListRef& r_names)
{
	OXTAutoProperListRef t_names;
	if (!OXTProperListCreateMutable(&t_names))
	{
		return false;
	}
	
	for(uindex_t i = 0; i < self -> exported_definition_count; i++)
	{
		OXTScriptDefinition *t_definition =
			self->definitions[self->exported_definitions[i].index];
		
		if (p_kind != kOXTScriptDefinitionKindNone &&
			t_definition->kind != p_kind)
		{
			continue;
		}
		
		if (!OXTProperListPushElementOntoBack(*t_names,
											 self->exported_definitions[i].name))
		{
			return false;
		}
	}
	
	if (!t_names.MakeImmutable())
	{
		return false;
	}
	
	r_names = t_names.Take();
	
	return true;
}

// The type that a property has for its getter or setter, which is numbered from 1; or nil,
// if there is none, or it is neither a variable nor a handler of the module that can be one.
static OXTTypeInfoRef
__OXTScriptGetTypeOfPropertyAccessor(OXTScriptModuleRef self,
									uindex_t p_number,
									bool p_is_setter)
{
	if (p_number == 0)
		return nil;
	
	OXTScriptDefinition *t_definition = self->definitions[p_number - 1];
	if (t_definition->kind == kOXTScriptDefinitionKindVariable)
		return self->types[static_cast<OXTScriptVariableDefinition *>(t_definition)->type]->typeinfo;
	
	if (t_definition->kind != kOXTScriptDefinitionKindHandler)
		return nil;
	
	OXTTypeInfoRef t_signature = self->types[static_cast<OXTScriptHandlerDefinition *>(t_definition)->type]->typeinfo;
	if (!p_is_setter)
		return OXTHandlerTypeInfoGetReturnType(t_signature);
	
	return OXTHandlerTypeInfoGetParameterCount(t_signature) == 1 ?
		OXTHandlerTypeInfoGetParameterType(t_signature, 0) :
		nil;
}

bool OXTScriptQueryPropertyOfModule(OXTScriptModuleRef self, OXTNameRef p_property, /* get */ OXTTypeInfoRef& r_getter, /* get */ OXTTypeInfoRef& r_setter)
{
    OXTScriptPropertyDefinition *t_def;
    
    if (!self -> is_usable)
		return false;
    
    if (!OXTScriptLookupPropertyDefinitionInModule(self, p_property, t_def))
		return false;
    
    r_getter = __OXTScriptGetTypeOfPropertyAccessor(self, t_def -> getter, false);
    r_setter = __OXTScriptGetTypeOfPropertyAccessor(self, t_def -> setter, true);
    
    return true;
}

bool OXTScriptListHandlerNamesOfModule(OXTScriptModuleRef self, /* copy */ OXTProperListRef& r_handler_names)
{
	return __OXTScriptCopyDefinitionsOfModule(self,
											 kOXTScriptDefinitionKindHandler,
											 r_handler_names);
}

bool OXTScriptQueryHandlerSignatureOfModule(OXTScriptModuleRef self, OXTNameRef p_handler, /* get */ OXTTypeInfoRef& r_signature)
{
    OXTScriptHandlerDefinition *t_def;
    
    if (!self -> is_usable)
		return false;
    
    if (!OXTScriptLookupHandlerDefinitionInModule(self, p_handler, t_def))
		return false;
    
    r_signature = self -> types[t_def -> type] -> typeinfo;
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTScriptWriteRawModule(OXTStreamRef stream, OXTScriptModule *p_module)
{
    return OXTPickleWrite(stream, kOXTScriptModulePickleInfo, p_module);
}

void OXTScriptReleaseRawModule(OXTScriptModule *p_module)
{
    OXTPickleRelease(kOXTScriptModulePickleInfo, p_module);
}

////////////////////////////////////////////////////////////////////////////////

template <typename T, OXTScriptDefinitionKind K> static bool
__OXTScriptLookupDefinitionInModule(OXTScriptModuleRef self,
								   OXTNameRef p_name,
								   T*& r_definition)
{
    __OXTScriptValidateObjectAndKind__(self, kOXTScriptObjectKindModule);
	
    for(uindex_t i = 0; i < self->exported_definition_count; i++)
    {
        if (K != kOXTScriptDefinitionKindNone &&
			self->definitions[self->exported_definitions[i].index]->kind != K)
		{
            continue;
		}
        
        if (!OXTNameIsEqualToCaseless(p_name,
							 self->exported_definitions[i].name))
		{
            continue;
        }
		
        r_definition = static_cast<T*>(self->definitions[self->exported_definitions[i].index]);
		
        return true;
    }
    
    return false;
	
}

bool OXTScriptLookupPropertyDefinitionInModule(OXTScriptModuleRef self, OXTNameRef p_property, OXTScriptPropertyDefinition*& r_definition)
{
	return __OXTScriptLookupDefinitionInModule<OXTScriptPropertyDefinition,
											  kOXTScriptDefinitionKindProperty>(self,
																			   p_property,
																			   r_definition);
}

bool OXTScriptLookupHandlerDefinitionInModule(OXTScriptModuleRef self, OXTNameRef p_handler, OXTScriptHandlerDefinition*& r_definition)
{
	return __OXTScriptLookupDefinitionInModule<OXTScriptHandlerDefinition,
											  kOXTScriptDefinitionKindHandler>(self,
																			  p_handler,
																			  r_definition);
}

bool OXTScriptLookupDefinitionInModule(OXTScriptModuleRef self, OXTNameRef p_name, OXTScriptDefinition*& r_definition)
{
	return __OXTScriptLookupDefinitionInModule<OXTScriptDefinition,
											  kOXTScriptDefinitionKindNone>(self,
																		   p_name,
																		   r_definition);
}

////////////////////////////////////////////////////////////////////////////////

static bool __index_of_definition(OXTScriptModuleRef self, OXTScriptDefinition *p_definition, uindex_t& r_index)
{
    for(uindex_t i = 0; i < self -> definition_count; i++)
        if (self -> definitions[i] == p_definition)
        {
            r_index = i;
            return true;
        }
    return false;
}

static OXTTypeInfoRef
__OXTScriptGetTypeWithIndexInModule(OXTScriptModuleRef self,
								   uindex_t p_index)
{
	return self->types[p_index]->typeinfo;
}

OXTNameRef
OXTScriptGetNameOfDefinitionInModule(OXTScriptModuleRef self,
									OXTScriptDefinition *p_definition)
{
    uindex_t t_index;
    if (__index_of_definition(self, p_definition, t_index) &&
        self->definition_name_count > 0)
        return self->definition_names[t_index];
    return kOXTEmptyName;
}

OXTNameRef
OXTScriptGetNameOfParameterInModule(OXTScriptModuleRef self,
								   OXTScriptCommonHandlerDefinition *p_handler_def,
								   uindex_t p_index)
{
    OXTScriptHandlerType *t_type =
			static_cast<OXTScriptHandlerType *>(self->types[p_handler_def->type]);
    
    if (t_type->parameter_name_count == 0)
	{
		return kOXTEmptyName;
		
	}
	
	return t_type->parameter_names[p_index];
}

OXTTypeInfoRef
OXTScriptGetTypeOfParameterInModule(OXTScriptModuleRef self,
									   OXTScriptCommonHandlerDefinition *p_handler_def,
									   uindex_t p_index)
{
	OXTScriptHandlerType *t_handler_type =
			static_cast<OXTScriptHandlerType *>(self->types[p_handler_def->type]);
	
	if (p_index >= t_handler_type->parameter_count)
	{
		return kOXTNullTypeInfo;
	}
	
	return __OXTScriptGetTypeWithIndexInModule(self,
											  t_handler_type->parameters[p_index].type);
}

OXTTypeInfoRef
OXTScriptGetTypeOfReturnValueInModule(OXTScriptModuleRef self,
										 OXTScriptCommonHandlerDefinition *p_handler_def)
{
	OXTScriptHandlerType *t_handler_type =
			static_cast<OXTScriptHandlerType *>(self->types[p_handler_def->type]);
	
	return __OXTScriptGetTypeWithIndexInModule(self,
												t_handler_type->return_type);
}

OXTNameRef
OXTScriptGetNameOfLocalVariableInModule(OXTScriptModuleRef self,
									   OXTScriptHandlerDefinition *p_handler_def,
									   uindex_t p_index)
{
    OXTScriptHandlerType *t_type =
			static_cast<OXTScriptHandlerType *>(self -> types[p_handler_def -> type]);
    
    if (p_index < t_type->parameter_count)
        return OXTScriptGetNameOfParameterInModule(self, p_handler_def, p_index);
    
    if (p_index - t_type->parameter_count < p_handler_def->local_name_count)
        return p_handler_def->local_names[p_index - t_type->parameter_count];
    
    return kOXTEmptyName;
}

OXTTypeInfoRef
OXTScriptGetTypeOfLocalVariableInModule(OXTScriptModuleRef self,
										   OXTScriptHandlerDefinition *p_handler_def,
										   uindex_t p_index)
{
	OXTScriptHandlerType *t_type =
			static_cast<OXTScriptHandlerType *>(self->types[p_handler_def->type]);
	
	if (p_index < t_type->parameter_count)
	{
		return __OXTScriptGetTypeWithIndexInModule(self,
												  t_type->parameters[p_index].type);
	}
	
	if (p_index - t_type->parameter_count < p_handler_def->local_type_count)
	{
		return __OXTScriptGetTypeWithIndexInModule(self,
												  p_handler_def->local_types[p_index - t_type->parameter_count]);
	}
	
	return kOXTNullTypeInfo;
}

OXTTypeInfoRef
OXTScriptGetTypeOfGlobalVariableInModule(OXTScriptModuleRef self,
										OXTScriptVariableDefinition *p_variable_def)
{
	return __OXTScriptGetTypeWithIndexInModule(self,
											  p_variable_def->type);
}

////////////////////////////////////////////////////////////////////////////////

static int s_current_indent = 0;

static void __write(OXTStreamRef stream, int p_indent, bool p_newline, const char *p_format, va_list p_args)
{
    OXTAutoStringRef t_formatted_string;
    OXTMust(OXTStringFormatV(&t_formatted_string, p_format, p_args));
    OXTAutoStringRef t_string;
    OXTMust(OXTStringFormat(&t_string, "%.*s%@%s", p_indent * 2, "          ", *t_formatted_string, p_newline ? "\n" : ""));
    OXTAutoStringRefAsUTF8String t_utf8_string;
    OXTMust(t_utf8_string . Lock(*t_string));
    // (The interface is written into memory)
    OXTMust(OXTStreamWrite(stream, *t_utf8_string, t_utf8_string . Size()));
}

static void __enterln(OXTStreamRef stream, const char *format, ...)
{
    va_list t_args;
    va_start(t_args, format);
    __write(stream, s_current_indent, true, format, t_args);
    va_end(t_args);
    s_current_indent += 1;
}

static void __leaveln(OXTStreamRef stream, const char *format, ...)
{
    s_current_indent -= 1;
    va_list t_args;
    va_start(t_args, format);
    __write(stream, s_current_indent, true, format, t_args);
    va_end(t_args);
}

static void __writeln(OXTStreamRef stream, const char *format, ...)
{
    va_list t_args;
    va_start(t_args, format);
    __write(stream, s_current_indent, true, format, t_args);
    va_end(t_args);
}

static void def_to_name(OXTScriptModuleRef self, uindex_t p_index, OXTStringRef& r_string)
{
    OXTScriptDefinition *t_def;
    t_def = self -> definitions[p_index];
    
    OXTNameRef t_name;
    if (t_def -> kind == kOXTScriptDefinitionKindExternal)
    {
        OXTScriptExternalDefinition *t_ext_def;
        t_ext_def = static_cast<OXTScriptExternalDefinition *>(t_def);
        
        t_name = self -> imported_definitions[t_ext_def -> index] . name;
    }
    else
        t_name = self -> definition_names[p_index];
    
    if (!OXTNameIsEqualToCaseless(t_name, OXTNAME("undefined")))
        OXTMust(OXTStringFormat(r_string, "%@", t_name));
    else
        OXTMust(OXTStringFormat(r_string, "nothing"));
}

static void type_to_string(OXTScriptModuleRef self, uindex_t p_type, OXTStringRef& r_string)
{
    OXTScriptType *t_type;
    t_type = self -> types[p_type];
    switch(t_type -> kind)
    {
        case kOXTScriptTypeKindDefined:
            def_to_name(self, static_cast<OXTScriptDefinedType *>(t_type) -> index, r_string);
            break;
        case kOXTScriptTypeKindOptional:
        {
            OXTAutoStringRef t_target_name;
            type_to_string(self, static_cast<OXTScriptOptionalType *>(t_type) -> type, &t_target_name);
            OXTMust(OXTStringFormat(r_string, "optional %@", *t_target_name));
        }
        break;
        case kOXTScriptTypeKindForeignHandler:
        case kOXTScriptTypeKindHandler:
        {
            OXTAutoStringRef t_sig;
            OXTScriptHandlerType *t_htype;
            t_htype = static_cast<OXTScriptHandlerType *>(t_type);
            OXTMust(OXTStringCreateMutable(0, &t_sig));
            OXTMust(OXTStringAppendChar(*t_sig, '('));
            for(uindex_t i = 0; i < t_htype -> parameter_count; i++)
            {
                if (i != 0)
                    OXTMust(OXTStringAppendNativeChars(*t_sig, (const char_t *)", ", 2));
                if (t_htype -> parameters[i] . mode == kOXTScriptHandlerTypeParameterModeVariadic)
                {
                    // (It has no name and no type of its own)
                    OXTMust(OXTStringAppendNativeChars(*t_sig, (const char_t *)"...", 3));
                    continue;
                }
                static const char *s_mode_strings[] = {"in", "out", "inout"};
                OXTAutoStringRef t_ptype;
                type_to_string(self, t_htype -> parameters[i] . type, &t_ptype);
                OXTMust(OXTStringAppendFormat(*t_sig, "%s %@ as %@", s_mode_strings[t_htype -> parameters[i] . mode], t_htype -> parameter_names[i], *t_ptype));
            }
            OXTAutoStringRef t_rtype;
            type_to_string(self, t_htype -> return_type, &t_rtype);
            if (OXTStringIsEqualToCString(*t_rtype, "undefined", kOXTStringOptionCompareCaseless))
                OXTMust(OXTStringAppendFormat(*t_sig, ") returns nothing"));
            else
                OXTMust(OXTStringAppendFormat(*t_sig, ") returns %@", *t_rtype));
            OXTMust(OXTStringCopy(*t_sig, r_string));
        }
        break;
        default:
            __OXTScriptUnreachable__("inappropriate type found in definition");
            break;
    }
}

bool OXTScriptWriteInterfaceOfModule(OXTScriptModuleRef self, OXTStreamRef stream)
{
    __enterln(stream, "import module %@", self -> name);
    for(uindex_t i = 0; i < self -> dependency_count; i++)
    {
        if (OXTNameIsEqualToCaseless(self -> dependencies[i] . name, OXTNAME("__builtin__")))
            continue;
        
        __writeln(stream, "use %@", self -> dependencies[i] . name);
    }
    for(uindex_t i = 0; i < self -> exported_definition_count; i++)
    {
        OXTNameRef t_def_name;
        OXTScriptDefinition *t_def;
        t_def_name = self -> exported_definitions[i] . name;
        t_def = self -> definitions[self -> exported_definitions[i] . index];
        switch(t_def -> kind)
        {
            case kOXTScriptDefinitionKindType:
            {
                OXTScriptType *t_type;
                t_type = self -> types[static_cast<OXTScriptTypeDefinition *>(t_def) -> type];
                switch(t_type -> kind)
                {
                    case kOXTScriptTypeKindForeign:
                    {
                        __writeln(stream, "foreign type %@", t_def_name);
                    }
                    break;
                    case kOXTScriptTypeKindForeignHandler:
                    {
                        OXTAutoStringRef t_sig;
                        type_to_string(self, static_cast<OXTScriptTypeDefinition *>(t_def) -> type, &t_sig);
                        __writeln(stream, "foreign handler type %@%@", t_def_name, *t_sig);
                    }
                    break;
                    case kOXTScriptTypeKindHandler:
                    {
                        OXTAutoStringRef t_sig;
                        type_to_string(self, static_cast<OXTScriptTypeDefinition *>(t_def) -> type, &t_sig);
                        __writeln(stream, "handler type %@%@", t_def_name, *t_sig);
                    }
                    break;
                    case kOXTScriptTypeKindRecord:
                    {
                        auto t_record_type =
                            static_cast<OXTScriptRecordType *>(t_type);
                        __enterln(stream, "record type %@", t_def_name);
                        for (uindex_t t_field = 0;
                             t_field < t_record_type->field_count;
                             ++t_field)
                        {
                            OXTAutoStringRef t_ftype_name;
                            type_to_string(self, t_record_type->fields[t_field].type,
                                           &t_ftype_name);
                            __writeln(stream, "%@ as %@",
                                      t_record_type->fields[t_field].name,
                                      *t_ftype_name);
                        }
                        __leaveln(stream, "end type");
                    }
                    break;
                    default:
                    {
                        OXTAutoStringRef t_sig;
                        type_to_string(self, static_cast<OXTScriptTypeDefinition *>(t_def) -> type, &t_sig);
                        __writeln(stream, "type %@ is %@", t_def_name, *t_sig);
                    }
                    break;
                }
            }
            break;
            case kOXTScriptDefinitionKindConstant:
            {
                __writeln(stream, "constant %@", t_def_name);
            }
            break;
            case kOXTScriptDefinitionKindVariable:
            {
                OXTAutoStringRef t_type_string;
                type_to_string(self, static_cast<OXTScriptVariableDefinition *>(t_def) -> type, &t_type_string);
                __writeln(stream, "variable %@ as %@", t_def_name, *t_type_string);
            }
            break;
            case kOXTScriptDefinitionKindHandler:
            {
                OXTScriptHandlerDefinition *t_handler;
                t_handler = static_cast<OXTScriptHandlerDefinition *>(t_def);
                OXTAutoStringRef t_sig;
                type_to_string(self, t_handler -> type, &t_sig);
                if ((t_handler -> attributes & kOXTScriptHandlerAttributeUnsafe) == 0)
                    __writeln(stream, "handler %@%@", t_def_name, *t_sig);
                else
                    __writeln(stream, "unsafe handler %@%@", t_def_name, *t_sig);
            }
            break;
            case kOXTScriptDefinitionKindForeignHandler:
            {
                OXTAutoStringRef t_sig;
                type_to_string(self, static_cast<OXTScriptForeignHandlerDefinition *>(t_def) -> type, &t_sig);
                __writeln(stream, "foreign handler %@%@", t_def_name, *t_sig);
            }
            break;
            default:
                break;
        }
    }
    __leaveln(stream, "end module");
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////
