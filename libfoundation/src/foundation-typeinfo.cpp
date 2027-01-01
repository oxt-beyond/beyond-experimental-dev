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

#include <ffi.h>

#include "foundation-private.h"
#include "foundation-hash.h"

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTAnyTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTNullTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTBooleanTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTNumberTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTStringTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTNameTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTDataTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTArrayTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTSetTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTListTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTProperListTypeInfo;

OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTAnyTypeInfo() { return kOXTAnyTypeInfo; }
OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTNullTypeInfo() { return kOXTNullTypeInfo; }
OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTBooleanTypeInfo() { return kOXTBooleanTypeInfo; }
OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTNumberTypeInfo() { return kOXTNumberTypeInfo; }
OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTStringTypeInfo() { return kOXTStringTypeInfo; }
OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTNameTypeInfo() { return kOXTNameTypeInfo; }
OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTDataTypeInfo() { return kOXTDataTypeInfo; }
OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTArrayTypeInfo() { return kOXTArrayTypeInfo; }
OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTSetTypeInfo() { return kOXTSetTypeInfo; }
OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTListTypeInfo() { return kOXTListTypeInfo; }
OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTProperListTypeInfo() { return kOXTProperListTypeInfo; }

////////////////////////////////////////////////////////////////////////////////


static intenum_t __OXTTypeInfoGetExtendedTypeCode(OXTTypeInfoRef self)
{
    return (self -> flags & 0xff);
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTTypeInfoIsAlias(OXTTypeInfoRef self)
{
	__OXTAssertIsTypeInfo(self);
    return __OXTTypeInfoGetExtendedTypeCode(self) == kOXTTypeInfoTypeIsAlias;
}

OXT_DLLEXPORT_DEF
bool OXTTypeInfoIsNamed(OXTTypeInfoRef self)
{
	__OXTAssertIsTypeInfo(self);
    return __OXTTypeInfoGetExtendedTypeCode(self) == kOXTTypeInfoTypeIsNamed;
}

OXT_DLLEXPORT_DEF
bool OXTTypeInfoIsOptional(OXTTypeInfoRef self)
{
	__OXTAssertIsTypeInfo(self);
    return __OXTTypeInfoGetExtendedTypeCode(self) == kOXTTypeInfoTypeIsOptional;
}

OXT_DLLEXPORT_DEF
bool OXTTypeInfoIsHandler(OXTTypeInfoRef self)
{
	__OXTAssertIsTypeInfo(self);
    return __OXTTypeInfoGetExtendedTypeCode(self) == kOXTValueTypeCodeHandler;
}

OXT_DLLEXPORT_DEF
bool OXTTypeInfoIsRecord(OXTTypeInfoRef self)
{
	__OXTAssertIsTypeInfo(self);
    return __OXTTypeInfoGetExtendedTypeCode(self) == kOXTValueTypeCodeRecord;
}

OXT_DLLEXPORT_DEF
bool OXTTypeInfoIsError(OXTTypeInfoRef self)
{
	__OXTAssertIsTypeInfo(self);
    return __OXTTypeInfoGetExtendedTypeCode(self) == kOXTValueTypeCodeError;
}

OXT_DLLEXPORT_DEF
bool OXTTypeInfoIsForeign(OXTTypeInfoRef self)
{
	__OXTAssertIsTypeInfo(self);
    return __OXTTypeInfoGetExtendedTypeCode(self) == kOXTTypeInfoTypeIsForeign;
}

OXT_DLLEXPORT_DEF
bool OXTTypeInfoIsCustom(OXTTypeInfoRef self)
{
	__OXTAssertIsTypeInfo(self);
    return __OXTTypeInfoGetExtendedTypeCode(self) == kOXTValueTypeCodeCustom;
}

OXT_DLLEXPORT_DEF
OXTValueRef OXTTypeInfoGetDefault(OXTTypeInfoRef self)
{
    __OXTAssertIsTypeInfo(self);
    switch(__OXTTypeInfoGetExtendedTypeCode(self))
    {
        case kOXTValueTypeCodeNull:
            return kOXTNull;
        case kOXTValueTypeCodeBoolean:
            return kOXTFalse;
        case kOXTValueTypeCodeNumber:
            return kOXTZero;
        case kOXTValueTypeCodeName:
            return kOXTEmptyName;
        case kOXTValueTypeCodeString:
            return kOXTEmptyString;
        case kOXTValueTypeCodeData:
            return kOXTEmptyData;
        case kOXTValueTypeCodeArray:
            return kOXTEmptyArray;
        case kOXTValueTypeCodeList:
            return kOXTEmptyList;
        case kOXTValueTypeCodeSet:
            return kOXTEmptySet;
        case kOXTValueTypeCodeProperList:
            return kOXTEmptyProperList;
        case kOXTValueTypeCodeCustom:
            return nil;
        case kOXTValueTypeCodeRecord:
            return nil;
        case kOXTValueTypeCodeHandler:
            return nil;
        case kOXTValueTypeCodeTypeInfo:
            return nil;
        case kOXTValueTypeCodeError:
            return nil;
        case kOXTValueTypeCodeForeignValue:
            return nil;
        
        case kOXTTypeInfoTypeIsOptional:
            return kOXTNull;
            
        case kOXTTypeInfoTypeIsAlias:
            return OXTTypeInfoGetDefault(self -> alias . typeinfo);
            
        case kOXTTypeInfoTypeIsNamed:
            return OXTTypeInfoGetDefault(self -> named . typeinfo);
            
        default:
            return nil;
    }
}

OXT_DLLEXPORT_DEF
bool OXTTypeInfoResolve(OXTTypeInfoRef self, OXTResolvedTypeInfo& r_resolution)
{
	__OXTAssertIsTypeInfo(self);

    intenum_t t_ext_typecode;
    t_ext_typecode = __OXTTypeInfoGetExtendedTypeCode(self);

    if (t_ext_typecode == kOXTTypeInfoTypeIsAlias)
        return OXTTypeInfoResolve(self -> alias . typeinfo, r_resolution);

    if (t_ext_typecode == kOXTTypeInfoTypeIsNamed)
    {
        // Attempt to resolve the binding, this will throw an error if it fails.
        OXTTypeInfoRef t_next_type = nullptr;
        if (!OXTNamedTypeInfoResolve(self, t_next_type))
            return false;
        
        // We've successfully resolved the type, so return this one as the resolution.
        r_resolution . named_type = self;
        r_resolution . type = t_next_type;
        r_resolution . is_optional = false;
        
        return true;
    }

    if (t_ext_typecode == kOXTTypeInfoTypeIsOptional)
    {
        if (!OXTTypeInfoResolve(self -> optional . basetype, r_resolution))
            return false;
        
        r_resolution . is_optional = true;
        
        return true;
    }
    
    // Resolving any other form of type, returns the (un-named) naked typeinfo.
    r_resolution . is_optional = false;
    r_resolution . named_type = nil;
    r_resolution . type = self;
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTTypeInfoConforms(OXTTypeInfoRef source, OXTTypeInfoRef target)
{
    // We require that source is concrete for all but handler types (as handlers
    // have unnamed typeinfos which we need to compare with potentially named
    // handler type typeinfos).
    OXTAssert(OXTTypeInfoIsNamed(source) || OXTTypeInfoIsHandler(source) || OXTTypeInfoIsOptional(source));
	
	// If the two types are the same, they conform.
	if (source == target)
	{
		return true;
	}
	
    // Resolve the source type.
    OXTResolvedTypeInfo t_resolved_source;
    if (!OXTTypeInfoResolve(source, t_resolved_source))
    {
        OXTAssert(false);
        return false;
    }
    
    // We require that target is resolvable.
    OXTResolvedTypeInfo t_resolved_target;
    if (!OXTTypeInfoResolve(target, t_resolved_target))
    {
        OXTAssert(false);
        return false;
    }
    
    return OXTResolvedTypeInfoConforms(t_resolved_source, t_resolved_target);
}

OXT_DLLEXPORT_DEF
bool OXTResolvedTypeInfoConforms(const OXTResolvedTypeInfo& source, const OXTResolvedTypeInfo& target)
{
    // If source and target are the same, we are done - as they are named types.
    if (source . named_type != nil &&
        source . named_type == target . named_type)
        return true;
    
    // If source is undefined, then target must be optional.
    if (source . named_type == kOXTNullTypeInfo)
        return target . is_optional;
    
    // If the target is any, then all is well.
    if (target . named_type == kOXTAnyTypeInfo)
        return true;
    
    // If source is of foreign type then target must be the source's bridge type
    // the source type, or one of the source's supertypes.
    if (OXTTypeInfoIsForeign(source . type))
    {
        // If both sides are foreign, do they have a bridge type in common?
        if (OXTTypeInfoIsForeign(target.type))
        {
            if (source.type->foreign.descriptor.bridgetype != kOXTNullTypeInfo &&
                source.type->foreign.descriptor.bridgetype == target.type->foreign.descriptor.bridgetype)
                return true;
        }
        
        // Check to see if the target is the source's bridge type.
        if (source . type -> foreign . descriptor . bridgetype != kOXTNullTypeInfo &&
            target . named_type == source . type -> foreign . descriptor . bridgetype)
            return true;
        
        // Now check to see if the target is one of the source's supertypes.
        for(OXTTypeInfoRef t_supertype = source . type; t_supertype != kOXTNullTypeInfo; t_supertype = __OXTTypeInfoResolve(t_supertype) -> foreign . descriptor . basetype)
            if (target . named_type == t_supertype)
                return true;
        
        return false;
    }
    
    // If the target is of foreign type, then the source must be the target's
    // bridge type.
    if (OXTTypeInfoIsForeign(target . type))
    {
        if (target . type -> foreign . descriptor . bridgetype != kOXTNullTypeInfo &&
            target . type -> foreign . descriptor . bridgetype == source . named_type)
            return true;
        
        return false;
    }
    
    // If the source is of record type, then the target must be the same type.
    if (OXTTypeInfoIsRecord(source . type))
    {
        return false;
    }
    
    // If the source is of custom type, then the target must be the same type or
    // one of the source's super types.
    if (OXTTypeInfoIsCustom(source . type))
    {
        // Now check to see if the target is one of the source's supertypes.
        for(OXTTypeInfoRef t_supertype = source . type; t_supertype != kOXTNullTypeInfo; t_supertype = __OXTTypeInfoResolve(t_supertype) -> custom . base)
            if (target . named_type == t_supertype)
                return true;
        
        return false;
    }
    
    // If the source is a handler type then we must check conformance with the
    // dst handler type.
    if (OXTTypeInfoIsHandler(source . type))
    {
        // If the other type is not a handler, then we are done.
        if (!OXTTypeInfoIsHandler(target . type))
            return false;
        
        // The number of parameters must conform.
        if (OXTHandlerTypeInfoGetParameterCount(source . type) != OXTHandlerTypeInfoGetParameterCount(target . type))
            return false;
        
        // The source return type must conform to the target (i.e. the return value
        // of the concrete handler, must be assignable to the return value of the
        // abstract handler).
        if (!OXTTypeInfoConforms(OXTHandlerTypeInfoGetReturnType(source . type), OXTHandlerTypeInfoGetReturnType(target . type)))
            return false;
    
        // The modes of each parameter must match, and conformance must correspond to the
        // mode.
        for(uindex_t i = 0; i < OXTHandlerTypeInfoGetParameterCount(source . type); i++)
        {
            if (OXTHandlerTypeInfoGetParameterMode(source . type, i) != OXTHandlerTypeInfoGetParameterMode(target . type, i))
                return false;
            
            // Out parameters - source must conform to target.
            if (OXTHandlerTypeInfoGetParameterMode(source . type, i) != kOXTHandlerTypeFieldModeOut)
            {
                if (!OXTTypeInfoConforms(OXTHandlerTypeInfoGetParameterType(source . type, i), OXTHandlerTypeInfoGetParameterType(target . type, i)))
                    return false;
            }
            
            // In parameters - target must conform to source.
            if (OXTHandlerTypeInfoGetParameterMode(source . type, i) != kOXTHandlerTypeFieldModeIn)
            {
                if (!OXTTypeInfoConforms(OXTHandlerTypeInfoGetParameterType(target . type, i), OXTHandlerTypeInfoGetParameterType(source . type, i)))
                    return false;
            }
        }
        
        return true;
    }
    
    return false;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTBuiltinTypeInfoCreate(OXTValueTypeCode p_code, OXTTypeInfoRef& r_typeinfo)
{
    __OXTTypeInfo *self;
    if (!__OXTValueCreate(kOXTValueTypeCodeTypeInfo, self))
        return false;
    
    self -> flags |= p_code & 0xff;
    
    if (OXTValueInterAndRelease(self, r_typeinfo))
        return true;
    
    OXTValueRelease(self);
    
    return false;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTAliasTypeInfoCreate(OXTNameRef p_name, OXTTypeInfoRef p_target, OXTTypeInfoRef& r_typeinfo)
{
	__OXTAssertIsName(p_name);
	__OXTAssertIsTypeInfo(p_target);

    __OXTTypeInfo *self;
    if (!__OXTValueCreate(kOXTValueTypeCodeTypeInfo, self))
        return false;
    
    self -> flags |= kOXTTypeInfoTypeIsAlias & 0xff;
    self -> alias . name = OXTValueRetain(p_name);
    self -> alias . typeinfo = OXTValueRetain(p_target);
    
    if (OXTValueInterAndRelease(self, r_typeinfo))
        return true;
    
    OXTValueRelease(self);
    
    return false;
}

OXT_DLLEXPORT_DEF
OXTNameRef OXTAliasTypeInfoGetName(OXTTypeInfoRef self)
{
	OXTAssert(OXTTypeInfoIsAlias(self));
    return self -> alias . name;
}

OXT_DLLEXPORT_DEF
OXTTypeInfoRef OXTAliasTypeInfoGetTarget(OXTTypeInfoRef self)
{
	OXTAssert(OXTTypeInfoIsAlias(self));
    return self -> alias . typeinfo;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTNamedTypeInfoCreate(OXTNameRef p_name, OXTTypeInfoRef& r_typeinfo)
{
	__OXTAssertIsName(p_name);

    __OXTTypeInfo *self;
    if (!__OXTValueCreate(kOXTValueTypeCodeTypeInfo, self))
        return false;
    
    self -> flags |= kOXTTypeInfoTypeIsNamed & 0xff;
    self -> named . name = OXTValueRetain(p_name);
    
    // Note that we don't do anything with the 'typeinfo' field of the named typeinfo.
    // This is because it does not form part of the uniqueness of the typeinfo, thus
    // when we inter we get an existing named typeinfo with the same name.
    
    if (OXTValueInterAndRelease(self, r_typeinfo))
        return true;
    
    OXTValueRelease(self);
    
    return false;
}

OXT_DLLEXPORT_DEF
OXTNameRef OXTNamedTypeInfoGetName(OXTTypeInfoRef self)
{
	OXTAssert(OXTTypeInfoIsNamed(self));
    return self -> named . name;
}

OXT_DLLEXPORT_DEF
bool OXTNamedTypeInfoIsBound(OXTTypeInfoRef self)
{
	OXTAssert(OXTTypeInfoIsNamed(self));
    return self -> named . typeinfo != nil;
}

OXT_DLLEXPORT_DEF
OXTTypeInfoRef OXTNamedTypeInfoGetBoundTypeInfo(OXTTypeInfoRef self)
{
	OXTAssert(OXTTypeInfoIsNamed(self));
    return self -> named . typeinfo;
}

OXT_DLLEXPORT_DEF
bool OXTNamedTypeInfoBind(OXTTypeInfoRef self, OXTTypeInfoRef p_target)
{
	OXTAssert(OXTTypeInfoIsNamed(self));
	__OXTAssertIsTypeInfo(p_target);
    if (self -> named . typeinfo != nil)
        return OXTErrorThrowGenericWithMessage(OXTSTR("Can't bind typeinfo %{name}: already bound to %{self}"),
                                              "name", p_target->named.name,
                                              "self", self->named.name,
                                              nullptr);
    
    self -> named . typeinfo = OXTValueRetain(p_target);
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTNamedTypeInfoUnbind(OXTTypeInfoRef self)
{
	OXTAssert(OXTTypeInfoIsNamed(self));

    if (self -> named . typeinfo == nil)
        return OXTErrorThrowGeneric(OXTSTR("Can't unbind typeinfo: not bound"));
    
    OXTValueRelease(self -> named . typeinfo);
    self -> named . typeinfo = nil;
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTNamedTypeInfoResolve(OXTTypeInfoRef self, OXTTypeInfoRef& r_bound_type)
{
	OXTAssert(OXTTypeInfoIsNamed(self));

    if (self -> named . typeinfo == nil)
        return OXTErrorThrowGeneric(OXTSTR("Can't resolve typeinfo: not bound"));
    
    r_bound_type = self -> named . typeinfo;
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTOptionalTypeInfoCreate(OXTTypeInfoRef p_base, OXTTypeInfoRef& r_new_type)
{
	__OXTAssertIsTypeInfo(p_base);

    if (__OXTTypeInfoGetExtendedTypeCode(p_base) == kOXTTypeInfoTypeIsOptional)
    {
        r_new_type = OXTValueRetain(p_base);
        return true;
    }
    
    __OXTTypeInfo *self;
    if (!__OXTValueCreate(kOXTValueTypeCodeTypeInfo, self))
        return false;
    
    self -> flags |= kOXTTypeInfoTypeIsOptional;
    self -> optional . basetype = OXTValueRetain(p_base);
    
    if (OXTValueInterAndRelease(self, r_new_type))
        return true;
    
    OXTValueRelease(self);
    
    return false;
}

OXT_DLLEXPORT_DEF
OXTTypeInfoRef OXTOptionalTypeInfoGetBaseTypeInfo(OXTTypeInfoRef p_base)
{
	OXTAssert(OXTTypeInfoIsOptional(p_base));

    return p_base -> optional . basetype;
}

////////////////////////////////////////////////////////////////////////////////

static ffi_type *__map_primitive_type(OXTForeignPrimitiveType p_type)
{
    switch(p_type)
    {
        case kOXTForeignPrimitiveTypeVoid:
            return &ffi_type_void;
        case kOXTForeignPrimitiveTypeBool:
        case kOXTForeignPrimitiveTypeUInt8:
            return &ffi_type_uint8;
        case kOXTForeignPrimitiveTypeSInt8:
            return &ffi_type_sint8;
        case kOXTForeignPrimitiveTypeUInt16:
            return &ffi_type_uint16;
        case kOXTForeignPrimitiveTypeSInt16:
            return &ffi_type_sint16;
        case kOXTForeignPrimitiveTypeUInt32:
            return &ffi_type_uint32;
        case kOXTForeignPrimitiveTypeSInt32:
            return &ffi_type_sint32;
        case kOXTForeignPrimitiveTypeUInt64:
            return &ffi_type_uint64;
        case kOXTForeignPrimitiveTypeSInt64:
            return &ffi_type_sint64;
        case kOXTForeignPrimitiveTypeFloat32:
            return &ffi_type_float;
        case kOXTForeignPrimitiveTypeFloat64:
            return &ffi_type_double;
        case kOXTForeignPrimitiveTypePointer:
            return &ffi_type_pointer;
    }
    
    OXTUnreachable();
    
    return nil;
}

static bool __OXTForeignTypeInfoComputeLayoutType(OXTTypeInfoRef self)
{
    // If the typeinfo has a layout size of size 1, then it is just a value.
    if (self -> foreign . descriptor . layout_size == 1)
        self -> foreign . ffi_layout_type = __map_primitive_type(self -> foreign . descriptor . layout[0]);
    else
    {
        ffi_type *t_type;
        if (!OXTMemoryNew(t_type))
            return false;
        if (!OXTMemoryNewArray(self -> foreign . descriptor . layout_size + 1, t_type -> elements))
        {
            OXTMemoryDelete(t_type);
            return false;
        }
        
        t_type -> alignment = 0;
        t_type -> type = FFI_TYPE_STRUCT;
        for(uindex_t i = 0; i < self -> foreign . descriptor . layout_size; i++)
            t_type -> elements[i] = __map_primitive_type(self -> foreign . descriptor . layout[i]);
        t_type -> elements[self -> foreign . descriptor . layout_size] = NULL;
        
        self -> foreign . ffi_layout_type = t_type;
    }
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTForeignTypeInfoCreate(const OXTForeignTypeDescriptor *p_descriptor, OXTTypeInfoRef& r_typeinfo)
{
	OXTAssert(nil != p_descriptor);

    __OXTTypeInfo *self;
    if (!__OXTValueCreate(kOXTValueTypeCodeTypeInfo, self))
        return false;
    
    if (!OXTMemoryNewArray(p_descriptor -> layout_size, self -> foreign . descriptor . layout, self -> foreign . descriptor . layout_size))
	{
		OXTValueRelease (self);
        return false;
	}
    
    self -> flags |= kOXTTypeInfoTypeIsForeign;
    
    self -> foreign . descriptor . size = p_descriptor -> size;
    self -> foreign . descriptor . basetype = OXTValueRetain(p_descriptor -> basetype);
    self -> foreign . descriptor . bridgetype = OXTValueRetain(p_descriptor -> bridgetype);
    OXTMemoryCopy(self -> foreign . descriptor . layout, p_descriptor -> layout, p_descriptor -> layout_size * sizeof(self -> foreign . descriptor . layout[0]));
    self -> foreign . descriptor . initialize = p_descriptor -> initialize;
    self -> foreign . descriptor . finalize = p_descriptor -> finalize;
    self -> foreign . descriptor . defined = p_descriptor -> defined;
    self -> foreign . descriptor . move = p_descriptor -> move;
    self -> foreign . descriptor . copy = p_descriptor -> copy;
    self -> foreign . descriptor . equal = p_descriptor -> equal;
    self -> foreign . descriptor . hash = p_descriptor -> hash;
    self -> foreign . descriptor . doimport = p_descriptor -> doimport;
    self -> foreign . descriptor . doexport = p_descriptor -> doexport;
    self -> foreign . descriptor . describe = p_descriptor -> describe;
    self -> foreign . descriptor . promotedtype = OXTValueRetain(p_descriptor->promotedtype);
    self -> foreign . descriptor . promote = p_descriptor -> promote;
    
    if (!__OXTForeignTypeInfoComputeLayoutType(self))
    {
        OXTValueRelease(self);
        return false;
    }
    
    if (OXTValueInterAndRelease(self, r_typeinfo))
        return true;
    
    OXTValueRelease(self);
    
    return false;
}

OXT_DLLEXPORT_DEF
const OXTForeignTypeDescriptor *OXTForeignTypeInfoGetDescriptor(OXTTypeInfoRef unresolved_self)
{
	OXTTypeInfoRef self;
	self = __OXTTypeInfoResolve(unresolved_self);

	OXTAssert(OXTTypeInfoIsForeign(self));

    return &self -> foreign . descriptor;
}

OXT_DLLEXPORT_DEF
void *OXTForeignTypeInfoGetLayoutType(OXTTypeInfoRef unresolved_self)
{
	OXTTypeInfoRef self;
	self = __OXTTypeInfoResolve(unresolved_self);

	OXTAssert(OXTTypeInfoIsForeign(self));

    return self -> foreign . ffi_layout_type;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTRecordTypeInfoCreate(const OXTRecordTypeFieldInfo *p_fields, index_t p_field_count, OXTTypeInfoRef& r_typeinfo)
	
{
	OXTAssert(nil != p_fields || p_field_count == 0);

	/* If the p_field_count < 0 then the p_fields are expected to be
	 * terminated by a custodian with name = nil. */
	if (p_field_count < 0)
		for (p_field_count = 0; p_fields[p_field_count].name != nil; ++p_field_count);

    __OXTTypeInfo *self;
    if (!__OXTValueCreate(kOXTValueTypeCodeTypeInfo, self))
        return false;
    
    if (!OXTMemoryNewArray(p_field_count, self -> record . fields))
    {
        OXTMemoryDelete(self);
        return false;
    }
    
    self -> flags |= kOXTValueTypeCodeRecord;

	for (index_t i = 0; i < p_field_count; ++i)
	{
		__OXTAssertIsName(p_fields[i].name);
		__OXTAssertIsTypeInfo(p_fields[i].type);
		/* Verify that the field names are all caselessly distinct.
		 * N.b. O(N^2) algorithm is inefficient, but will only be run
		 * in debug builds and will only happen once per type. */
		for (index_t j = 0; j < i; ++j)
		{
			OXTAssert(!OXTNameIsEqualToCaseless(p_fields[i] . name, p_fields[j] . name));
		}
        self -> record . fields[i] . name = OXTValueRetain(p_fields[i] . name);
        self -> record . fields[i] . type = OXTValueRetain(p_fields[i] . type);
    }
    self -> record . field_count = p_field_count;
    
    if (OXTValueInterAndRelease(self, r_typeinfo))
        return true;
    
    OXTValueRelease(self);
    
    return false;
}

OXT_DLLEXPORT_DEF
uindex_t OXTRecordTypeInfoGetFieldCount(OXTTypeInfoRef unresolved_self)
{
    OXTTypeInfoRef self;
    self = __OXTTypeInfoResolve(unresolved_self);
    
    OXTAssert(OXTTypeInfoIsRecord (self));
    return __OXTRecordTypeInfoGetFieldCount(self);
}

uindex_t
__OXTRecordTypeInfoGetFieldCount(OXTTypeInfoRef self)
{
    return self->record.field_count;
}

OXT_DLLEXPORT_DEF
OXTNameRef OXTRecordTypeInfoGetFieldName(OXTTypeInfoRef unresolved_self, uindex_t p_index)
{
    OXTTypeInfoRef self;
    self = __OXTTypeInfoResolve(unresolved_self);
    
    OXTAssert((self -> flags & kOXTTypeInfoTypeCodeMask) == kOXTValueTypeCodeRecord);

	OXTAssert(p_index < self->record.field_count);
	return self -> record . fields[p_index] . name;
}

OXT_DLLEXPORT_DEF
OXTTypeInfoRef OXTRecordTypeInfoGetFieldType(OXTTypeInfoRef unresolved_self, uindex_t p_index)
{
    OXTTypeInfoRef self;
    self = __OXTTypeInfoResolve(unresolved_self);
    
    OXTAssert((self -> flags & kOXTTypeInfoTypeCodeMask) == kOXTValueTypeCodeRecord);

	OXTAssert(p_index < self->record.field_count);
	return self -> record . fields[p_index] . type;
}

////////////////////////////////////////////////////////////////////////////////

static bool OXTCommonHandlerTypeInfoCreate(bool p_is_foreign, const OXTHandlerTypeFieldInfo *p_fields, index_t p_field_count, OXTTypeInfoRef p_return_type, OXTTypeInfoRef& r_typeinfo)
{
	__OXTAssertIsTypeInfo(p_return_type);
	OXTAssert(nil != p_fields || 0 == p_field_count);

    __OXTTypeInfo *self;
    if (!__OXTValueCreate(kOXTValueTypeCodeTypeInfo, self))
        return false;
    
	/* If the p_field_count < 0 then the p_fields are expected to be
	 * terminated by a custodian with name = nil. */
	if (p_field_count < 0)
		for (p_field_count = 0; p_fields[p_field_count].type != nil; ++p_field_count);

    if (!OXTMemoryNewArray(p_field_count, self -> handler . fields))
    {
        OXTMemoryDelete(self);
        return false;
    }
    
    self -> flags |= kOXTValueTypeCodeHandler;

    if (p_is_foreign)
        self -> flags |= kOXTTypeInfoFlagHandlerIsForeign;

    for (index_t i = 0; i < p_field_count; ++i)
    {
	    __OXTAssertIsTypeInfo(p_fields[i].type);
        
        if (p_fields[i].mode == kOXTHandlerTypeFieldModeVariadic)
        {
            if (i == 0 || p_field_count != i + 1)
            {
                OXTValueRelease(self);
                return OXTErrorThrowGeneric(OXTSTR("Variadic parameter cannot be first, and must be last"));
            }
            
            p_field_count = i;
            self->flags |= kOXTTypeInfoFlagHandlerIsVariadic;
            break;
        }
        
        self -> handler . fields[i] . type = OXTValueRetain(p_fields[i] . type);
        self -> handler . fields[i] . mode = p_fields[i] . mode;
    }
    self -> handler . field_count = p_field_count;
    
    self -> handler . return_type = OXTValueRetain(p_return_type);
    
    self -> handler . layout_args= nil;
    self -> handler . layouts = nil;
    
    if (OXTValueInterAndRelease(self, r_typeinfo))
        return true;
    
    OXTValueRelease(self);
    
    return false;
}

OXT_DLLEXPORT_DEF
bool OXTHandlerTypeInfoCreate(const OXTHandlerTypeFieldInfo *p_fields, index_t p_field_count, OXTTypeInfoRef p_return_type, OXTTypeInfoRef& r_typeinfo)
{
    return OXTCommonHandlerTypeInfoCreate(false, p_fields, p_field_count, p_return_type, r_typeinfo);
}

OXT_DLLEXPORT_DEF
bool OXTForeignHandlerTypeInfoCreate(const OXTHandlerTypeFieldInfo *p_fields, index_t p_field_count, OXTTypeInfoRef p_return_type, OXTTypeInfoRef& r_typeinfo)
{
    return OXTCommonHandlerTypeInfoCreate(true, p_fields, p_field_count, p_return_type, r_typeinfo);
}

OXT_DLLEXPORT_DEF
bool OXTHandlerTypeInfoIsForeign(OXTTypeInfoRef unresolved_self)
{
    OXTTypeInfoRef self;
    self = __OXTTypeInfoResolve(unresolved_self);

    OXTAssert(OXTTypeInfoIsHandler(self));

    return (self -> flags & kOXTTypeInfoFlagHandlerIsForeign) != 0;
}

OXT_DLLEXPORT_DEF
bool OXTHandlerTypeInfoIsVariadic(OXTTypeInfoRef unresolved_self)
{
    OXTTypeInfoRef self;
    self = __OXTTypeInfoResolve(unresolved_self);

    OXTAssert(OXTTypeInfoIsHandler(self));

    return (self -> flags & kOXTTypeInfoFlagHandlerIsVariadic) != 0;
}

OXT_DLLEXPORT_DEF
OXTTypeInfoRef OXTHandlerTypeInfoGetReturnType(OXTTypeInfoRef unresolved_self)
{
    OXTTypeInfoRef self;
    self = __OXTTypeInfoResolve(unresolved_self);
    
    OXTAssert((self -> flags & kOXTTypeInfoTypeCodeMask) == kOXTValueTypeCodeHandler);
    
    return self -> handler . return_type;
}

OXT_DLLEXPORT_DEF
uindex_t OXTHandlerTypeInfoGetParameterCount(OXTTypeInfoRef unresolved_self)
{
    OXTTypeInfoRef self;
    self = __OXTTypeInfoResolve(unresolved_self);

    OXTAssert((self -> flags & kOXTTypeInfoTypeCodeMask) == kOXTValueTypeCodeHandler);
    
    return self -> handler . field_count;
}

OXT_DLLEXPORT_DEF
OXTHandlerTypeFieldMode OXTHandlerTypeInfoGetParameterMode(OXTTypeInfoRef unresolved_self, uindex_t p_index)
{
    OXTTypeInfoRef self;
    self = __OXTTypeInfoResolve(unresolved_self);

    OXTAssert((self -> flags & kOXTTypeInfoTypeCodeMask) == kOXTValueTypeCodeHandler);
    OXTAssert(self -> handler . field_count > p_index);
    
    return self -> handler . fields[p_index] . mode;
}

OXT_DLLEXPORT_DEF
OXTTypeInfoRef OXTHandlerTypeInfoGetParameterType(OXTTypeInfoRef unresolved_self, uindex_t p_index)
{
    OXTTypeInfoRef self;
    self = __OXTTypeInfoResolve(unresolved_self);

    OXTAssert((self -> flags & kOXTTypeInfoTypeCodeMask) == kOXTValueTypeCodeHandler);
    OXTAssert(self -> handler . field_count > p_index);
    
    return self -> handler . fields[p_index] . type;
}

bool OXTHandlerTypeInfoGetLayoutType(OXTTypeInfoRef unresolved_self, int p_abi, void*& r_cif)
{
    OXTTypeInfoRef self;
    self = __OXTTypeInfoResolve(unresolved_self);
    
    OXTAssert((self -> flags & kOXTTypeInfoTypeCodeMask) == kOXTValueTypeCodeHandler);
    
    // If a layout for the given ABI already exists, then return it.
    for(OXTHandlerTypeLayout *t_layout = self -> handler . layouts; t_layout != nil; t_layout = t_layout -> next)
        if (t_layout -> abi == p_abi)
        {
            r_cif = &t_layout -> cif;
            return true;
        }
    
    // If we haven't computed the layout args yet, do so.
    if (self -> handler . layout_args == nil)
    {
        OXTTypeInfoRef t_return_type;
        t_return_type = self -> handler . return_type;
        
        OXTResolvedTypeInfo t_resolved_return_type;
        if (!OXTTypeInfoResolve(t_return_type, t_resolved_return_type))
            return OXTErrorThrowUnboundType(t_return_type);
        
        ffi_type *t_ffi_return_type;
        if (t_resolved_return_type.named_type != kOXTNullTypeInfo)
        {
            if (OXTTypeInfoIsForeign(t_resolved_return_type . type))
                t_ffi_return_type = (ffi_type *)OXTForeignTypeInfoGetLayoutType(t_resolved_return_type . type);
            else
                t_ffi_return_type = &ffi_type_pointer;
        }
        else
            t_ffi_return_type = &ffi_type_void;

        uindex_t t_arity;
        t_arity = self -> handler . field_count;
        
        // We need arity + 1 ffi_type slots, as we use the first slot to store
        // the return type (if any).
        OXTAutoPointer<ffi_type*[]> t_ffi_arg_types =
            new (std::nothrow) ffi_type*[t_arity + 1];
        if (!t_ffi_arg_types)
            return false;
        
        t_ffi_arg_types[0] = t_ffi_return_type;
        
        for(uindex_t i = 0; i < t_arity; i++)
        {
            OXTTypeInfoRef t_type;
            OXTHandlerTypeFieldMode t_mode;
            t_type = self -> handler . fields[i] . type;
            t_mode = self -> handler . fields[i] . mode;
            
            OXTResolvedTypeInfo t_resolved_type;
            if (!OXTTypeInfoResolve(t_type, t_resolved_type))
                return OXTErrorThrowUnboundType(t_type);
            
            if (t_mode == kOXTHandlerTypeFieldModeIn)
            {
                if (OXTTypeInfoIsForeign(t_resolved_type . type))
                    t_ffi_arg_types[i + 1] = (ffi_type *)OXTForeignTypeInfoGetLayoutType(t_resolved_type . type);
                else
                    t_ffi_arg_types[i + 1] = &ffi_type_pointer;
            }
            else
                t_ffi_arg_types[i + 1] = &ffi_type_pointer;
        }
        
        self -> handler . layout_args = t_ffi_arg_types.Release();
    }
    
    // Now we must create a new layout object.
    OXTHandlerTypeLayout *t_layout;
    if (!OXTMemoryAllocate(sizeof(OXTHandlerTypeLayout) + sizeof(ffi_cif), t_layout))
        return false;

	t_layout -> abi = p_abi;
    
    if (ffi_prep_cif((ffi_cif *)&t_layout -> cif, (ffi_abi)p_abi, self -> handler . field_count, self -> handler . layout_args[0], self -> handler . layout_args + 1) != FFI_OK)
    {
        OXTMemoryDeallocate(t_layout);
        return OXTErrorThrowGeneric(OXTSTR("unexpected libffi failure"));
    }
    
    t_layout -> next = self -> handler . layouts;
    self -> handler . layouts = t_layout;
    
    r_cif = &t_layout -> cif;
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTErrorTypeInfoCreate(OXTNameRef p_domain, OXTStringRef p_message, OXTTypeInfoRef& r_typeinfo)
{
	__OXTAssertIsName(p_domain);
	__OXTAssertIsString(p_message);

    __OXTTypeInfo *self;
    if (!__OXTValueCreate(kOXTValueTypeCodeTypeInfo, self))
        return false;
    
    self -> flags |= kOXTValueTypeCodeError;
    
    self -> error . domain = OXTValueRetain(p_domain);
    self -> error . message = OXTValueRetain(p_message);
    
    if (OXTValueInterAndRelease(self, r_typeinfo))
        return true;
    
    OXTValueRelease(self);
    
    return false;
}

OXT_DLLEXPORT_DEF
OXTNameRef OXTErrorTypeInfoGetDomain(OXTTypeInfoRef unresolved_self)
{
    OXTTypeInfoRef self;
    self = __OXTTypeInfoResolve(unresolved_self);
    
	OXTAssert(OXTTypeInfoIsError(self));
    return self -> error . domain;
}

OXT_DLLEXPORT_DEF
OXTStringRef OXTErrorTypeInfoGetMessage(OXTTypeInfoRef unresolved_self)
{
    OXTTypeInfoRef self;
    self = __OXTTypeInfoResolve(unresolved_self);
    
    OXTAssert(OXTTypeInfoIsError(self));
    return self -> error . message;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTNamedErrorTypeInfoCreate(OXTNameRef p_name, OXTNameRef p_domain, OXTStringRef p_message, OXTTypeInfoRef &r_typeinfo)
{
	OXTAutoTypeInfoRef t_type, t_named_type;
	
	if (!OXTErrorTypeInfoCreate(p_domain, p_message, &t_type))
		return false;
	
	if (!OXTNamedTypeInfoCreate(p_name, &t_named_type))
		return false;
	
	if (!OXTNamedTypeInfoBind(*t_named_type, *t_type))
		return false;
	
	r_typeinfo = OXTValueRetain(*t_named_type);
	
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTNamedCustomTypeInfoCreate(OXTNameRef p_name, OXTTypeInfoRef base, const OXTValueCustomCallbacks *callbacks, OXTTypeInfoRef& r_typeinfo)
{
	OXTAutoTypeInfoRef t_type, t_named_type;
	
	if (!OXTCustomTypeInfoCreate(base, callbacks, &t_type))
		return false;
	
	if (!OXTNamedTypeInfoCreate(p_name, &t_named_type))
		return false;
	
	if (!OXTNamedTypeInfoBind(*t_named_type, *t_type))
		return false;
	
	r_typeinfo = OXTValueRetain(*t_named_type);
	
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTNamedForeignTypeInfoCreate(OXTNameRef p_name, const OXTForeignTypeDescriptor *p_descriptor, OXTTypeInfoRef& r_typeinfo)
{
	OXTAutoTypeInfoRef t_type, t_named_type;
	
	if (!OXTForeignTypeInfoCreate(p_descriptor, &t_type))
		return false;
	
	if (!OXTNamedTypeInfoCreate(p_name, &t_named_type))
		return false;
	
	if (!OXTNamedTypeInfoBind(*t_named_type, *t_type))
		return false;
	
	r_typeinfo = OXTValueRetain(*t_named_type);
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTCustomTypeInfoCreate(OXTTypeInfoRef p_base, const OXTValueCustomCallbacks *p_callbacks, OXTTypeInfoRef& r_typeinfo)
{
	__OXTAssertIsTypeInfo(p_base);
	OXTAssert(nil != p_callbacks);

    __OXTTypeInfo *self;
    if (!__OXTValueCreate(kOXTValueTypeCodeTypeInfo, self))
        return false;
    
    self -> flags |= kOXTValueTypeCodeCustom;
    self -> custom . callbacks = *p_callbacks;
    self -> custom . base = OXTValueRetain(p_base);
    
    if (OXTValueInterAndRelease(self, r_typeinfo))
        return true;
    
    OXTValueRelease(self);
    
    return false;
}

OXTTypeInfoRef OXTCustomTypeInfoGetBaseType(OXTTypeInfoRef unresolved_self)
{
    OXTTypeInfoRef self;
    self = __OXTTypeInfoResolve(unresolved_self);

    OXTAssert(OXTTypeInfoIsCustom(self));
    return self -> custom . base;
}

OXT_DLLEXPORT_DEF
const OXTValueCustomCallbacks *OXTCustomTypeInfoGetCallbacks(OXTTypeInfoRef unresolved_self)
{
    OXTTypeInfoRef self;
    self = __OXTTypeInfoResolve(unresolved_self);

    OXTAssert(OXTTypeInfoIsCustom(self));
    return &self -> custom . callbacks;
}

////////////////////////////////////////////////////////////////////////////////

OXTTypeInfoRef __OXTTypeInfoResolve(__OXTTypeInfo *self)
{
	__OXTAssertIsTypeInfo(self);

    if (__OXTTypeInfoGetExtendedTypeCode(self) != kOXTTypeInfoTypeIsNamed)
        return self;
    
	OXTAssert (self -> named . typeinfo != nil);
    return self -> named . typeinfo;
}

void __OXTTypeInfoDestroy(__OXTTypeInfo *self)
{
    intenum_t t_ext_typecode;
    t_ext_typecode = __OXTTypeInfoGetExtendedTypeCode(self);
    
    if (t_ext_typecode == kOXTTypeInfoTypeIsAlias)
    {
        OXTValueRelease(self -> alias . name);
        OXTValueRelease(self -> alias . typeinfo);
    }
    else if (t_ext_typecode == kOXTTypeInfoTypeIsNamed)
    {
        OXTValueRelease(self -> named . name);
        OXTValueRelease(self -> named . typeinfo);
    }
    else if (t_ext_typecode == kOXTTypeInfoTypeIsOptional)
    {
        OXTValueRelease(self -> optional . basetype);
    }
    else if (t_ext_typecode == kOXTTypeInfoTypeIsForeign)
    {
        OXTValueRelease(self -> foreign . descriptor . basetype);
        OXTValueRelease(self -> foreign . descriptor . bridgetype);
        // (The layout type of one value is libffi's own)
        if (self -> foreign . descriptor . layout_size != 1 && self -> foreign . ffi_layout_type != nil)
        {
            ffi_type *t_type = static_cast<ffi_type *>(self -> foreign . ffi_layout_type);
            OXTMemoryDeleteArray(t_type -> elements);
            OXTMemoryDelete(t_type);
        }
        OXTMemoryDeleteArray(self -> foreign . descriptor . layout);
        OXTValueRelease(self->foreign.descriptor.promotedtype);
    }
    else if (t_ext_typecode == kOXTValueTypeCodeRecord)
    {
        for(uindex_t i = 0; i < self -> record . field_count; i++)
        {
            OXTValueRelease(self -> record . fields[i] . name);
            OXTValueRelease(self -> record . fields[i] . type);
        }
        OXTMemoryDeleteArray(self -> record . fields);
    }
    else if (t_ext_typecode == kOXTValueTypeCodeHandler)
    {
        for(uindex_t i = 0; i < self -> handler . field_count; i++)
        {
            OXTValueRelease(self -> handler . fields[i] . type);
        }
        OXTValueRelease(self -> handler . return_type);
        OXTMemoryDeleteArray(self -> handler . fields);
        delete[] self -> handler . layout_args;
        while(self -> handler . layouts != nil)
        {
            OXTHandlerTypeLayout *t_layout;
            t_layout = self -> handler . layouts;
            self -> handler . layouts = self -> handler . layouts -> next;
            OXTMemoryDeallocate(t_layout);
        }
    }
    else if (t_ext_typecode == kOXTValueTypeCodeError)
    {
        OXTValueRelease(self -> error . domain);
        OXTValueRelease(self -> error . message);
	}
    else if (t_ext_typecode == kOXTValueTypeCodeCustom)
    {
		OXTValueRelease(self -> custom . base);
    }
}

hash_t __OXTTypeInfoHash(__OXTTypeInfo *self)
{
    hash_t t_hash;
    t_hash = 0;
    
    intenum_t t_code;
    t_code = __OXTTypeInfoGetExtendedTypeCode(self);
    
    t_hash = OXTHashObjectStream(t_hash, t_code);
    if (t_code == kOXTTypeInfoTypeIsAlias)
    {
        // If the alias name is empty, then we treat it as a unique unnamed type.
        if (self -> alias . name == kOXTEmptyName)
            t_hash = OXTHashPointer(self);
        else
        {
            // Aliases are only equal if both name and type are the same. This is because
            // they are informative (for debugging purposes) rather than having any
            // semantic value.
            t_hash = OXTHashObjectStream(t_hash,
                                        self -> alias . name,
                                        self -> alias . typeinfo);
        }
    }
    else if (t_code == kOXTTypeInfoTypeIsNamed)
    {
        // Named types are only hashed on the name as a named type can only be bound
        // to a single type at any one time (for obvious reasons!).
        t_hash = OXTHashObjectStream(t_hash, self -> alias . name);
    }
    else if (t_code == kOXTTypeInfoTypeIsOptional)
    {
        t_hash = OXTHashObjectStream(t_hash, self -> optional . basetype);
    }
    else if (t_code == kOXTTypeInfoTypeIsForeign)
    {
        // All foreign typeinfos are unique regardless of callbacks passed. So just hash the pointer.
        t_hash = OXTHashPointer(self);
    }
    else if (t_code == kOXTValueTypeCodeRecord)
    {
        t_hash = OXTHashObjectStream(t_hash, self -> record . field_count);
        t_hash = OXTHashSpanStream(t_hash,
                                  OXTMakeSpan(self -> record . fields,
                                             self -> record . field_count));
    }
    else if (t_code == kOXTValueTypeCodeHandler)
    {
        t_hash = OXTHashObjectStream(t_hash,
                                    self -> handler . field_count,
                                    self -> handler . return_type);
        t_hash = OXTHashSpanStream(t_hash,
                                  OXTMakeSpan(self -> handler . fields,
                                             self -> handler . field_count));
    }
    else if (t_code == kOXTValueTypeCodeError)
    {
        t_hash = OXTHashObjectStream(t_hash,
                                    self -> error . domain,
                                    self -> error . message);
    }
    else if (t_code == kOXTValueTypeCodeCustom)
    {
        // All custom typeinfos are unique regardless of callbacks passed. So just hash the pointer.
        t_hash = OXTHashPointer(self);
    }

    return t_hash;
}

bool __OXTTypeInfoIsEqualTo(__OXTTypeInfo *self, __OXTTypeInfo *other_self)
{
    if (__OXTTypeInfoGetExtendedTypeCode(self) != __OXTTypeInfoGetExtendedTypeCode(other_self))
        return false;
    
    intenum_t t_code;
    t_code = __OXTTypeInfoGetExtendedTypeCode(self);
    
    if (t_code == kOXTTypeInfoTypeIsAlias)
        return OXTNameIsEqualToCaseless(self -> alias . name, other_self -> alias . name) &&
                self -> alias . typeinfo == other_self -> alias . typeinfo;
    
    if (t_code == kOXTTypeInfoTypeIsNamed)
    {
        if (self -> named . name == kOXTEmptyName || other_self -> named . name == kOXTEmptyName)
            return false;
        return OXTNameIsEqualToCaseless(self -> named . name, other_self -> named . name);
    }
    
    if (t_code == kOXTTypeInfoTypeIsOptional)
        return self -> optional . basetype == other_self -> optional . basetype;
    
    if (t_code == kOXTTypeInfoTypeIsForeign)
        return self == other_self;
    
    if (t_code == kOXTValueTypeCodeRecord)
    {
		return self == other_self;
    }
    else if (t_code == kOXTValueTypeCodeHandler)
    {
        if ((self -> flags & kOXTTypeInfoFlagHandlerIsForeign) != (other_self -> flags & kOXTTypeInfoFlagHandlerIsForeign))
            return false;
        if (self -> handler . field_count != other_self -> handler . field_count)
            return false;
        if (self -> handler . return_type != other_self -> handler . return_type)
            return false;
        
        for(uindex_t i = 0; i < self -> handler . field_count; i++)
            if (self -> handler . fields[i] . type != other_self -> handler . fields[i] . type ||
                self -> handler . fields[i] . mode != other_self -> handler . fields[i] . mode)
                return false;
    }
    else if (t_code == kOXTValueTypeCodeError)
    {
        if (self -> error . domain != other_self -> error . domain)
            return false;
        if (self -> error . message != other_self -> error . message)
            return false;
    }
    else if (t_code == kOXTValueTypeCodeCustom)
    {
        if (self != other_self)
            return false;
    }
    
    return true;
}

bool __OXTTypeInfoCopyDescription(__OXTTypeInfo *self, OXTStringRef& r_description)
{
	OXTAutoStringRef tOptionalPart;
	if (OXTTypeInfoIsOptional (self))
		tOptionalPart = OXTSTR("optional ");
	else
		tOptionalPart = kOXTEmptyString;

	OXTAutoStringRef tNamePart;
	if (OXTTypeInfoIsNamed (self))
	{
		tNamePart = OXTNameGetString (OXTNamedTypeInfoGetName (self));
	}
	else
	{
		if (!OXTStringFormat (&tNamePart, "unnamed[%p]", self))
			return false;
	}

	return OXTStringFormat (r_description, "<type: %@%@>",
	                       *tOptionalPart, *tNamePart);
}

static bool __create_named_builtin(OXTNameRef p_name, OXTValueTypeCode p_code, OXTTypeInfoRef& r_typeinfo)
{
    OXTAutoTypeInfoRef t_raw_typeinfo;
    if (!OXTBuiltinTypeInfoCreate(p_code, &t_raw_typeinfo))
        return false;
    
    OXTAutoTypeInfoRef t_typeinfo;
    if (!OXTNamedTypeInfoCreate(p_name, &t_typeinfo))
        return false;
    
    if (!OXTNamedTypeInfoBind(*t_typeinfo, *t_raw_typeinfo))
        return false;
    
    r_typeinfo = OXTValueRetain(*t_typeinfo);
    
    return true;
}

bool __OXTTypeInfoInitialize(void)
{
    return
        __create_named_builtin(OXTNAME("livecode.lang.undefined"), kOXTValueTypeCodeNull, kOXTNullTypeInfo) &&
        __create_named_builtin(OXTNAME("livecode.lang.boolean"), kOXTValueTypeCodeBoolean, kOXTBooleanTypeInfo) &&
        __create_named_builtin(OXTNAME("livecode.lang.number"), kOXTValueTypeCodeNumber, kOXTNumberTypeInfo) &&
        __create_named_builtin(OXTNAME("livecode.lang.string"), kOXTValueTypeCodeString, kOXTStringTypeInfo) &&
        __create_named_builtin(OXTNAME("livecode.lang.name"), kOXTValueTypeCodeName, kOXTNameTypeInfo) &&
        __create_named_builtin(OXTNAME("livecode.lang.data"), kOXTValueTypeCodeData, kOXTDataTypeInfo) &&
        __create_named_builtin(OXTNAME("livecode.lang.array"), kOXTValueTypeCodeArray, kOXTArrayTypeInfo) &&
        __create_named_builtin(OXTNAME("livecode.lang.stringlist"), kOXTValueTypeCodeList, kOXTListTypeInfo) &&
        __create_named_builtin(OXTNAME("livecode.lang.set"), kOXTValueTypeCodeSet, kOXTSetTypeInfo) &&
        __create_named_builtin(OXTNAME("livecode.lang.list"), kOXTValueTypeCodeProperList, kOXTProperListTypeInfo) &&
        __create_named_builtin(OXTNAME("livecode.lang.any"), kOXTTypeInfoTypeIsAny, kOXTAnyTypeInfo);
}

void __OXTTypeInfoFinalize(void)
{
    OXTValueRelease(kOXTNullTypeInfo);
    OXTValueRelease(kOXTBooleanTypeInfo);
    OXTValueRelease(kOXTNumberTypeInfo);
    OXTValueRelease(kOXTStringTypeInfo);
    OXTValueRelease(kOXTNameTypeInfo);
    OXTValueRelease(kOXTDataTypeInfo);
    OXTValueRelease(kOXTArrayTypeInfo);
    OXTValueRelease(kOXTListTypeInfo);
    OXTValueRelease(kOXTSetTypeInfo);
    OXTValueRelease(kOXTProperListTypeInfo);
    OXTValueRelease(kOXTAnyTypeInfo);
}

////////////////////////////////////////////////////////////////////////////////
