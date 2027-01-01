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
#include <foundation-objc.h>

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTObjcObjectTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTObjcObjectTypeInfo() { return kOXTObjcObjectTypeInfo; }

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTObjcIdTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTObjcIdTypeInfo() { return kOXTObjcIdTypeInfo; }

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTObjcRetainedIdTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTObjcRetainedIdTypeInfo() { return kOXTObjcRetainedIdTypeInfo; }

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTObjcAutoreleasedIdTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef OXTObjcAutoreleasedIdTypeInfo() { return kOXTObjcAutoreleasedIdTypeInfo; }

struct __OXTObjcObjectImpl
{
    id object;
};

static __OXTObjcObjectImpl *__OXTObjcObjectGet(OXTValueRef p_obj)
{
    return static_cast<__OXTObjcObjectImpl *>(OXTValueGetExtraBytesPtr(p_obj));
}

static void __OXTObjcObjectDestroy(OXTValueRef p_value)
{
    __OXTObjcObjectImpl *t_impl = __OXTObjcObjectGet(p_value);
    [t_impl->object release];
}

static bool __OXTObjcObjectCopy(OXTValueRef p_value, bool p_release, OXTValueRef &r_copy)
{
    if (p_release)
        r_copy = p_value;
    else
        r_copy = OXTValueRetain(p_value);
    
    return true;
}

static bool __OXTObjcObjectEqual(OXTValueRef p_left, OXTValueRef p_right)
{
    if (p_left == p_right)
        return true;
    
    __OXTObjcObjectImpl *t_left_impl = __OXTObjcObjectGet(p_left);
    __OXTObjcObjectImpl *t_right_impl = __OXTObjcObjectGet(p_right);
    
    return t_left_impl->object == t_right_impl->object;
}

static hash_t __OXTObjcObjectHash(OXTValueRef p_value)
{
    __OXTObjcObjectImpl *t_impl = __OXTObjcObjectGet(p_value);
    return OXTHashPointer(t_impl->object);
}

bool __OXTObjcObjectDescribe(OXTValueRef p_value, OXTStringRef &r_desc)
{
    __OXTObjcObjectImpl *t_impl = __OXTObjcObjectGet(p_value);
    return OXTStringFormat(r_desc, "<objc object %p>", t_impl->object);
}

static OXTValueCustomCallbacks kOXTObjcObjectCustomValueCallbacks =
{
    false,
    __OXTObjcObjectDestroy,
    __OXTObjcObjectCopy,
    __OXTObjcObjectEqual,
    __OXTObjcObjectHash,
    __OXTObjcObjectDescribe,
    
    nullptr,
    nullptr,
};

////////////////////////////////////////////////////////////////////////////////

/* The Id foreign value is a unmanaged wrapper around 'id' - basically like
 * Pointer but with a bridge to ObjcObject which explicitly retains its value. */

static bool
objc_id_initialize(void *contents)
{
    *(void **)contents = nullptr;
    return true;
}

static bool
objc_id_defined(void *contents)
{
    return *(void **)contents != nullptr;
}

static void
objc_id_finalize(void *contents)
{
}

static bool
objc_id_move(const OXTForeignTypeDescriptor* desc, void *from, void *to)
{
    *static_cast<void **>(to) = *static_cast<void **>(from);
    return true;
}

static bool
objc_id_copy(const OXTForeignTypeDescriptor* desc, void *from, void *to)
{
    *static_cast<void **>(to) = *static_cast<void **>(from);
    return true;
}

static bool
objc_id_equal(const OXTForeignTypeDescriptor* desc, void *from, void *to, bool& r_equal)
{
    r_equal = *static_cast<void **>(from) == *static_cast<void **>(to);
    return true;
}

static bool
objc_id_hash(const OXTForeignTypeDescriptor* desc, void *value, hash_t& r_hash)
{
    r_hash = OXTHashPointer(*static_cast<void **>(value));
    return true;
}

static bool
objc_id_describe(const OXTForeignTypeDescriptor* desc, void *value, OXTStringRef& r_string)
{
    return OXTStringFormat(r_string, "<objc id %p>", *static_cast<void **>(value));
}

static bool
objc_retained_id_describe(const OXTForeignTypeDescriptor* desc, void *value, OXTStringRef& r_string)
{
    return OXTStringFormat(r_string, "<objc retained id %p>", *static_cast<void **>(value));
}

static bool
objc_autoreleased_id_describe(const OXTForeignTypeDescriptor* desc, void *value, OXTStringRef& r_string)
{
    return OXTStringFormat(r_string, "<objc autoreleased id %p>", *static_cast<void **>(value));
}

static bool
objc_id_import(const OXTForeignTypeDescriptor* desc, void *contents, bool p_release, OXTValueRef& r_value)
{
    OXTAssert(!p_release);
    return OXTObjcObjectCreateWithId(*(void **)contents, (OXTObjcObjectRef&)r_value);
}

static bool
objc_id_export(const OXTForeignTypeDescriptor* desc, OXTValueRef p_value, bool p_release, void *contents)
{
    OXTAssert(!p_release);
    *(void **)contents = OXTObjcObjectGetId((OXTObjcObjectRef)p_value);
    return true;
}

static bool
objc_retained_id_import(const OXTForeignTypeDescriptor* desc, void *contents, bool p_release, OXTValueRef& r_value)
{
    OXTAssert(!p_release);
    return OXTObjcObjectCreateWithRetainedId(*(void **)contents, (OXTObjcObjectRef&)r_value);
}

static bool
objc_retained_id_export(const OXTForeignTypeDescriptor* desc, OXTValueRef p_value, bool p_release, void *contents)
{
    OXTAssert(!p_release);
    *(void **)contents = OXTObjcObjectGetRetainedId((OXTObjcObjectRef)p_value);
    return true;
}

static bool
objc_autoreleased_id_import(const OXTForeignTypeDescriptor* desc, void *contents, bool p_release, OXTValueRef& r_value)
{
    OXTAssert(!p_release);
    return OXTObjcObjectCreateWithAutoreleasedId(*(void **)contents, (OXTObjcObjectRef&)r_value);
}

static bool
objc_autoreleased_id_export(const OXTForeignTypeDescriptor* desc, OXTValueRef p_value, bool p_release, void *contents)
{
    OXTAssert(!p_release);
    *(void **)contents = OXTObjcObjectGetAutoreleasedId((OXTObjcObjectRef)p_value);
    return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF bool OXTObjcObjectCreateWithId(void *p_object, OXTObjcObjectRef &r_object)
{
    OXTObjcObjectRef t_obj;
    if (!OXTValueCreateCustom(kOXTObjcObjectTypeInfo,
                             sizeof(__OXTObjcObjectImpl),
                             t_obj))
    {
        return false;
    }
    
    __OXTObjcObjectImpl *t_impl = __OXTObjcObjectGet(t_obj);
    t_impl->object = [(id)p_object retain];
    
    r_object = t_obj;

    return true;
}

OXT_DLLEXPORT_DEF bool OXTObjcObjectCreateWithRetainedId(void *p_object, OXTObjcObjectRef &r_object)
{
    OXTObjcObjectRef t_obj;
    if (!OXTValueCreateCustom(kOXTObjcObjectTypeInfo,
                             sizeof(__OXTObjcObjectImpl),
                             t_obj))
    {
        return false;
    }
    
    __OXTObjcObjectImpl *t_impl = __OXTObjcObjectGet(t_obj);
    t_impl->object = (id)p_object;

    r_object = t_obj;
    
    return true;
}

OXT_DLLEXPORT_DEF bool OXTObjcObjectCreateWithAutoreleasedId(void *p_object, OXTObjcObjectRef &r_object)
{
    return OXTObjcObjectCreateWithId(p_object, r_object);
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF void *OXTObjcObjectGetId(const OXTObjcObjectRef p_obj)
{
    __OXTObjcObjectImpl *t_impl = __OXTObjcObjectGet(p_obj);
    return t_impl->object;
}

OXT_DLLEXPORT_DEF void *OXTObjcObjectGetRetainedId(const OXTObjcObjectRef p_obj)
{
    __OXTObjcObjectImpl *t_impl = __OXTObjcObjectGet(p_obj);
    return [(id)t_impl->object retain];
}

OXT_DLLEXPORT_DEF void *OXTObjcObjectGetAutoreleasedId(const OXTObjcObjectRef p_obj)
{
    __OXTObjcObjectImpl *t_impl = __OXTObjcObjectGet(p_obj);
    return [[(id)t_impl->object retain] autorelease];
}

////////////////////////////////////////////////////////////////////////////////

@interface OXTObjcObjectActionProxy: NSObject
{
    OXTHandlerRef m_handler;
    OXTValueRef m_context;
}
- (id)initWithHandlerRef:(OXTHandlerRef)aHandler context:(OXTValueRef)aContext;
- (void)dealloc;

- (void)action:(id)sender;
@end

@implementation OXTObjcObjectActionProxy
- (id)initWithHandlerRef:(OXTHandlerRef)aHandler context:(OXTValueRef)aContext
{
    self = [super init];
    if (self == nil)
        return nil;
    
    m_handler = OXTValueRetain(aHandler);
    m_context = aContext != nullptr ? OXTValueRetain(aContext) : nullptr;
    
    return self;
}

- (void)dealloc
{
    OXTValueRelease(m_handler);
    if (m_context != nullptr)
    {
        OXTValueRelease(m_context);
    }
    [super dealloc];
}

- (void)action:(id)sender
{
    OXTAutoValueRef t_sender_arg;
    if (!OXTObjcObjectCreateWithId(sender, (OXTObjcObjectRef&)&t_sender_arg))
    {
        return;
    }
    
    OXTValueRef t_args[2];
    t_args[0] = *t_sender_arg;
    if (m_context != nullptr)
    {
        t_args[1] = m_context;
    }
    
    OXTAutoValueRef t_result;
    if (!OXTHandlerExternalInvoke(m_handler, t_args, m_context != nullptr ? 2 : 1, &t_result))
    {
        return;
    }
}
@end

extern "C"
OXT_DLLEXPORT_DEF OXTObjcObjectRef OXTObjcObjectCreateActionProxy(OXTHandlerRef p_handler, OXTValueRef p_context)
{
    OXTTypeInfoRef t_signature =
            OXTValueGetTypeInfo(p_handler);

    uindex_t t_param_count =
            OXTHandlerTypeInfoGetParameterCount(t_signature);
    
    if (p_context == nullptr)
    {
        p_context = kOXTNull;
    }
    
    if ((t_param_count == 1 && p_context != kOXTNull) ||
        t_param_count > 2)
    {
        OXTErrorThrowGeneric(OXTSTR("invalid signature for action proxy handler"));
        return nullptr;
    }
    
    if (t_param_count == 1)
    {
        p_context = nullptr;
    }

    if (OXTHandlerTypeInfoGetParameterType(t_signature, 0) != kOXTObjcObjectTypeInfo)
    {
        OXTErrorThrowGeneric(OXTSTR("first parameter for action proxy handler must be ObjcObject"));
        return nullptr;
    }

    OXTObjcObjectActionProxy *t_proxy =
            [[OXTObjcObjectActionProxy alloc] initWithHandlerRef:p_handler context:p_context];
    
    OXTObjcObjectRef t_proxy_object = nullptr;
    if (!OXTObjcObjectCreateWithRetainedId(t_proxy, t_proxy_object))
    {
        [t_proxy release];
        return nullptr;
    }
    
    return t_proxy_object;
}

extern "C"
OXT_DLLEXPORT_DEF uintptr_t OXTObjcObjectGetActionProxySelector(void)
{
    return (uintptr_t)sel_registerName("action:");
}

////////////////////////////////////////////////////////////////////////////////

#if defined(__MAC__)
#include <AppKit/AppKit.h>
#else
#import <Foundation/NSInvocation.h>
#import <Foundation/NSMethodSignature.h>
#endif
#include <objc/runtime.h>

@interface OXTObjcDelegate: NSObject
{
    OXTArrayRef m_handlers;
    OXTValueRef m_context;
}

- (id)initWithHandlerMapping:(OXTArrayRef)aHandlerMapping withContext:(OXTValueRef)aContext;
- (void)dealloc;

- (BOOL)respondsToSelector:(SEL)aSelector;

@end

@interface OXTObjcFormalDelegate: OXTObjcDelegate
{
    Protocol *m_protocol;
}

- (id)initForProtocol:(Protocol *)aProtocol withHandlerMapping:(OXTArrayRef)aHandlerMapping withContext:(OXTValueRef)aContext;
- (void)dealloc;

@end

@interface OXTObjcInformalDelegate: OXTObjcDelegate
{
    OXTArrayRef m_protocol;
}

- (id)initForProtocol:(OXTArrayRef)aProtocol withHandlerMapping:(OXTArrayRef)aHandlerMapping withContext:(OXTValueRef)aContext;
- (void)dealloc;

@end

static bool _get_type_from_code(char p_char, OXTTypeInfoRef& r_type)
{
#define CASE(ctype, lctype) \
if (p_char == @encode(ctype)[0]) \
{ \
r_type = kOXT##lctype##TypeInfo; \
return true; \
} \
else
    CASE(char, CSChar);
    CASE(unsigned char, CUChar);
    CASE(short, CSShort);
    CASE(unsigned short, CUShort);
    CASE(int, CSInt);
    CASE(unsigned int, CUInt);
    CASE(long, CSLong);
    CASE(unsigned long, CULong);
    CASE(long long, CSLongLong);
    CASE(unsigned long long, CULongLong);
    CASE(float, Float);
    CASE(double, Double);
    CASE(bool, CBool);
    CASE(char *, Pointer);
#undef CASE
    if (p_char == '@' ||
        p_char == '#')
    {
        r_type = kOXTObjcObjectTypeInfo;
        return true;
    }
    else if (p_char == ':')
    {
        r_type = kOXTStringTypeInfo;
        return true;
    }
    else if (p_char == 'v')
    {
        r_type = kOXTNullTypeInfo;
        return true;
    }
    else
    {
        OXTLog("unknown type encoding %c", p_char);
        return false;
    }
}

static bool __OXTObjcMapTypeCode(const char *p_typecode, uindex_t& r_length, OXTTypeInfoRef& r_type)
{
    OXTTypeInfoRef t_type;
    if (!_get_type_from_code(*p_typecode, t_type))
        return false;
    
    // Skip the size information
    uindex_t t_length = 1;
    while (t_length < strlen(p_typecode) && isdigit(*(p_typecode + t_length)))
        t_length++;
    r_type = t_type;
    r_length = t_length;
    return true;
}

static bool _convert_type(char p_type, void *p_buffer, OXTValueRef& r_value)
{
#define CASE(ctype, lctype) \
if (p_type == @encode(ctype)[0]) \
{ \
    return OXTForeignValueCreate(kOXT##lctype##TypeInfo, p_buffer, (OXTForeignValueRef&)r_value); \
} \
else
    CASE(char, CSChar);
    CASE(unsigned char, CUChar);
    CASE(short, CSShort);
    CASE(unsigned short, CUShort);
    CASE(int, CSInt);
    CASE(unsigned int, CUInt);
    CASE(long, CSLong);
    CASE(unsigned long, CULong);
    CASE(long long, CSLongLong);
    CASE(unsigned long long, CULongLong);
    CASE(float, Float);
    CASE(double, Double);
    CASE(bool, CBool);
    CASE(char *, Pointer);
#undef CASE
    if (p_type == '@' ||
        p_type == '#')
    {
        if (!OXTObjcObjectCreateWithId(*(void **)p_buffer, (OXTObjcObjectRef&)r_value))
        {
            return false;
        }
    }
    else if (p_type == ':')
    {
        if (!OXTStringCreateWithCString(sel_getName(*(SEL *)p_buffer), (OXTStringRef&)r_value))
        {
            return false;
        }
    }
    else if (p_type == 'v')
    {
        r_value = OXTValueRetain(kOXTNull);
    }
    else
    {
        OXTLog("unknown type encoding %c", p_type);
        return false;
    }
    return true;
}

static bool _get_method_description(Protocol *p_protocol, SEL p_selector, BOOL p_instance, objc_method_description& r_desc)
{
    objc_method_description t_desc =
    protocol_getMethodDescription(p_protocol, p_selector, NO, p_instance);
    if (t_desc.types == nullptr)
        t_desc = protocol_getMethodDescription(p_protocol, p_selector, YES, p_instance);
    
    if (t_desc.types == nullptr)
        return false;
    
    r_desc = t_desc;
    return true;
}

static const char *_get_code_from_type(OXTTypeInfoRef p_typeinfo)
{
#define CASE(ctype, lctype) \
if (p_typeinfo == kOXT##lctype##TypeInfo) \
{ \
    return @encode(ctype); \
} \
else
    CASE(char, CSChar);
    CASE(unsigned char, CUChar);
    CASE(short, CSShort);
    CASE(unsigned short, CUShort);
    CASE(int, CSInt);
    CASE(unsigned int, CUInt);
    CASE(long, CSLong);
    CASE(unsigned long, CULong);
    CASE(long long, CSLongLong);
    CASE(unsigned long long, CULongLong);
    CASE(float, Float);
    CASE(double, Double);
    CASE(bool, CBool);
#undef CASE
    if (p_typeinfo == kOXTObjcIdTypeInfo ||
        p_typeinfo == kOXTObjcRetainedIdTypeInfo ||
        p_typeinfo == kOXTObjcAutoreleasedIdTypeInfo)
    {
        return @encode(id);
    }
    else if (p_typeinfo == kOXTPointerTypeInfo)
    {
        return "^?";
    }
    else
    {
        OXTLog("unknown encoding for type %@", p_typeinfo);
        return nullptr;
    }
}

static bool _get_code_string(const char *p_code, size_t p_size, OXTStringRef& r_code)
{
    return OXTStringFormat(r_code, "%s%d", p_code, p_size);
}

static bool _get_code_string_from_type(OXTTypeInfoRef p_typeinfo, OXTStringRef& r_code)
{
    if (p_typeinfo == kOXTNullTypeInfo)
    {
        r_code = OXTSTR("v");
        return true;
    }
    
    OXTResolvedTypeInfo t_resolved;
    if (!OXTTypeInfoResolve(p_typeinfo, t_resolved))
        return false;
    
    if (!OXTTypeInfoIsForeign(t_resolved.type))
        return false;
    
    const OXTForeignTypeDescriptor *t_descriptor =
        OXTForeignTypeInfoGetDescriptor(t_resolved.type);
    
    const char *t_code = _get_code_from_type(p_typeinfo);
    if (t_code == nullptr)
        return false;
    
    return _get_code_string(t_code, t_descriptor->size, r_code);
}

static bool _append_code_string(OXTStringRef x_target, const char *p_code, size_t p_size)
{
    return OXTStringAppendFormat(x_target,"%s%d", p_code, p_size);
}

static bool _get_informal_protocol_method_types(OXTStringRef p_selector, OXTArrayRef p_protocol, OXTStringRef& r_types)
{
    OXTNewAutoNameRef t_key;
    if (!OXTNameCreate(p_selector, &t_key))
        return false;
    
    OXTValueRef t_handler;
    if (!OXTArrayFetchValue(p_protocol, false, *t_key, t_handler))
        return false;
    
    OXTTypeInfoRef t_typeinfo = OXTValueGetTypeInfo(t_handler);
    if (!OXTHandlerTypeInfoIsForeign(t_typeinfo))
        return false;
    
    OXTAutoStringRef t_types;
    if (!OXTStringCreateMutable(0, &t_types))
        return false;
    
    OXTTypeInfoRef t_param_typeinfo = OXTHandlerTypeInfoGetReturnType(t_typeinfo);
    
    OXTAutoStringRef t_return_type;
    if (!_get_code_string_from_type(t_param_typeinfo, &t_return_type))
        return false;
    
    if (!OXTStringAppend(*t_types, *t_return_type))
        return false;
    
    if (!_append_code_string(*t_types, @encode(id), sizeof(id)))
        return false;
    
    if (!_append_code_string(*t_types, @encode(SEL), sizeof(SEL)))
        return false;
    
    // IMPORTANT: We only allow instance methods in the mapping, so the first
    // parameter of the foreign handler typeinfo should be the target instance.
    // So we must skip this parameter when figuring out the obj-c method signature,
    // i.e. start at index 1
    for (uindex_t i = 1; i< OXTHandlerTypeInfoGetParameterCount(t_typeinfo); ++i)
    {
        OXTAutoStringRef t_param_type;
        if (!_get_code_string_from_type(OXTHandlerTypeInfoGetParameterType(t_typeinfo, i),
                                        &t_param_type))
            return false;
        
        if (!OXTStringAppend(*t_types, *t_param_type))
            return false;
    }
    
    return OXTStringCopy(*t_types, r_types);
}

static OXTHandlerRef _fetch_handler_for_selector(SEL p_selector, OXTArrayRef p_mapping)
{
    OXTAutoStringRef t_selector;
    if (!OXTStringCreateWithCString(sel_getName(p_selector), &t_selector))
        return nullptr;
    
    OXTNewAutoNameRef t_key;
    if (!OXTNameCreate(*t_selector, &t_key))
        return nullptr;
    
    OXTValueRef t_handler;
    if (!OXTArrayFetchValue(p_mapping, false, *t_key, t_handler))
        return nullptr;
    
    return static_cast<OXTHandlerRef>(t_handler);
}

@implementation OXTObjcFormalDelegate
- (id)initForProtocol:(Protocol *)aProtocol withHandlerMapping:(OXTArrayRef)aHandlerMapping withContext:(OXTValueRef)aContext
{
    self = [super initWithHandlerMapping:aHandlerMapping withContext:aContext];
    if (self == nil)
        return nil;
    
    m_protocol = aProtocol;
    
    return self;
}

- (void)dealloc
{
    [super dealloc];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    // Return the method signature of the protocol method we have an LCB
    // implementation for. This causes forwardInvocation to be called.
    objc_method_description t_desc;
    if (!_get_method_description(m_protocol, aSelector, YES, t_desc) &&
        !_get_method_description(m_protocol, aSelector, NO, t_desc))
        return nullptr;
    
    return [NSMethodSignature signatureWithObjCTypes:t_desc.types];
}

@end

@implementation OXTObjcInformalDelegate

- (id)initForProtocol:(OXTArrayRef)aProtocol withHandlerMapping:(OXTArrayRef)aHandlerMapping withContext:(OXTValueRef)aContext
{
    self = [super initWithHandlerMapping:aHandlerMapping withContext:aContext];
    if (self == nil)
        return nil;
    
    m_protocol = OXTValueRetain(aProtocol);
    
    return self;
}

- (void)dealloc
{
    OXTValueRelease(m_protocol);
    [super dealloc];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    // Construct the type signature
    OXTAutoStringRef t_selector;
    if (!OXTStringCreateWithCString(sel_getName(aSelector), &t_selector))
        return nullptr;
    
    OXTAutoStringRef t_types;
    if (!_get_informal_protocol_method_types(*t_selector, m_protocol, &t_types))
        return nullptr;
    
    OXTAutoStringRefAsCString t_types_cstring;
    if (!t_types_cstring.Lock(*t_types))
        return nullptr;
    
    return [NSMethodSignature signatureWithObjCTypes:*t_types_cstring];
}

@end

@implementation OXTObjcDelegate

- (id)initWithHandlerMapping:(OXTArrayRef)aHandlerMapping withContext:(OXTValueRef)aContext
{
    self = [super init];
    if (self == nil)
        return nil;
    
    m_handlers = OXTValueRetain(aHandlerMapping);
    m_context = aContext != nullptr ? OXTValueRetain(aContext) : aContext;
    
    return self;
}

- (void)dealloc
{
    OXTValueRelease(m_handlers);
    OXTValueRelease(m_context);
    [super dealloc];
}

-(OXTHandlerRef)handlerFromSelector:(SEL)aSelector
{
    return _fetch_handler_for_selector(aSelector, m_handlers);
}

-(BOOL)respondsToSelector:(SEL)aSelector
{
    // Check the handler mapping to see if this delegate wants to handle
    // the incoming selector
    if ([self handlerFromSelector:aSelector] != nullptr)
        return YES;
    
    return [super respondsToSelector:aSelector];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    // Never forward the message to an instance of the base class
    return nil;
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    NSMethodSignature *t_signature = [anInvocation methodSignature];
    
    OXTHandlerRef t_handler = [self handlerFromSelector:[anInvocation selector]];
    if (t_handler == nullptr)
        return;
    
    OXTAutoProperListRef t_msg_arguments;
    if (!OXTProperListCreateMutable(&t_msg_arguments))
    {
        return;
    }
    
    // Add the context as the first param if it was specified
    if (m_context != nullptr &&
        !OXTProperListPushElementOntoBack(*t_msg_arguments, m_context))
    {
        return;
    }
    
    // Box the incoming params and put into a proper list. The first two args
    // are the handling obj-c id and selector, so start at index 2.
    for(NSUInteger t_arg_index = 2; t_arg_index < [t_signature numberOfArguments]; t_arg_index++)
    {
        const char *t_arg_type = [t_signature getArgumentTypeAtIndex:t_arg_index];
        
        NSUInteger t_arg_size, t_arg_align;
        NSGetSizeAndAlignment(t_arg_type, &t_arg_size, &t_arg_align);
        
        OXTAutoArray<char> t_raw_value;
        if (!t_raw_value.New(uindex_t(t_arg_size)))
        {
            return;
        }
        [anInvocation getArgument:t_raw_value.Ptr() atIndex:t_arg_index];
        
        char t_typecode = t_arg_type[0];
        // Special-case signed char / bool conversion to handle BOOL type
        // which is signed char on mac and bool on ios
        if (OXTHandlerTypeInfoGetParameterType(OXTValueGetTypeInfo(t_handler), t_arg_index - 2)
            == kOXTCBoolTypeInfo && t_arg_type[0] == 'c')
        {
            t_typecode = 'B';
        }
        
        OXTAutoValueRef t_arg_value;
        if (!_convert_type(t_typecode, t_raw_value.Ptr(), &t_arg_value))
        {
            return;
        }
        
        if (!OXTProperListPushElementOntoBack(*t_msg_arguments, *t_arg_value))
        {
            return;
        }
    }
    
    OXTProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(*t_msg_arguments, t_mutable_list))
        return;
    
    OXTAutoValueRef t_result;
    OXTErrorRef t_error =
        OXTHandlerTryToExternalInvokeWithList(t_handler, t_mutable_list, &t_result);
    
    OXTValueRelease(t_mutable_list);
    
    if (t_error != nil)
    {
        OXTErrorThrow(t_error);
        return;
    }
    
    // We have already checked type conformance at bind time
    // Firstly, if the return value is already a foreign value, just set the
    // invocation return value to its contents ptr
    if (OXTValueGetTypeCode(*t_result) == kOXTValueTypeCodeForeignValue)
    {
        [anInvocation setReturnValue:OXTForeignValueGetContentsPtr(*t_result)];
        return;
    }
    
    // Otherwise fetch the required foreign typeinfo, and export the value ref
    // to a foreign value ptr
    const char *t_return_type = [t_signature methodReturnType];
    OXTTypeInfoRef t_typeinfo;
    if (!_get_type_from_code(t_return_type[0], t_typeinfo))
    {
        OXTLog("can't convert return type to %s", t_return_type[0]);
        return;
    }
    
    // If void return, we are done
    if (t_typeinfo == kOXTNullTypeInfo)
        return;
    
    OXTResolvedTypeInfo t_resolved_type;
    if (!OXTTypeInfoResolve(t_typeinfo, t_resolved_type))
        return;
    
    if (!OXTTypeInfoIsForeign(t_resolved_type.type))
    {
        OXTLog("can't return non-foreign type");
        return;
    }
    
    const OXTForeignTypeDescriptor *t_descriptor =
        OXTForeignTypeInfoGetDescriptor(t_typeinfo);
    
    OXTAutoBlock<void> t_contents;
    if (!t_contents.Allocate(t_descriptor->size))
        return;
    
    if (!t_descriptor->doexport(t_descriptor, *t_result, false, *t_contents))
        return;
    
    [anInvocation setReturnValue:*t_contents];
}
@end

static bool __OXTTypeInfoConformsToObjcTypeCode(OXTTypeInfoRef p_typeinfo, const char*& x_desc)
{
    OXTTypeInfoRef t_expected;
    uindex_t t_length;
    if (!__OXTObjcMapTypeCode(x_desc, t_length, t_expected))
        return false;
    
    bool t_conforms = false;
    // Special-case signed char / bool conformance to handle BOOL type
    // which is signed char on mac and bool on ios
    if (t_expected == kOXTCSCharTypeInfo && p_typeinfo == kOXTCBoolTypeInfo)
    {
        t_conforms = true;
    }
    else
    {
        OXTResolvedTypeInfo t_src, t_target;
        if (!OXTTypeInfoResolve(t_expected, t_src))
            return false;
        
        if (!OXTTypeInfoResolve(p_typeinfo, t_target))
            return false;
        
        t_conforms = OXTResolvedTypeInfoConforms(t_src, t_target);
    }
    
    if (!t_conforms)
        return false;
    
    x_desc += t_length;
    return true;
}

static bool __HandlerConformsToMethodSignature(OXTHandlerRef p_handler, const char* p_typecodes, bool p_is_instance, OXTValueRef p_context)
{
    /* TODO: Check how things work with protocol class methods */
    
    OXTTypeInfoRef t_handler_typeinfo = OXTValueGetTypeInfo(p_handler);
    
    // Check return type, the first code in the signature
    bool t_handler_conforms = true;
    
    OXTTypeInfoRef t_return_type = OXTHandlerTypeInfoGetReturnType(t_handler_typeinfo);
    if (t_handler_conforms)
    {
        t_handler_conforms =
        __OXTTypeInfoConformsToObjcTypeCode(t_return_type, p_typecodes);
    }
    
    // The next two types are always id (self) and SEL (the selector)
    if (t_handler_conforms)
    {
        t_handler_conforms =
        __OXTTypeInfoConformsToObjcTypeCode(kOXTObjcObjectTypeInfo, p_typecodes);
    }
    if (t_handler_conforms)
    {
        t_handler_conforms =
        __OXTTypeInfoConformsToObjcTypeCode(kOXTStringTypeInfo, p_typecodes);
    }
    
    // Now check all the parameter types.
    uindex_t t_param_count = OXTHandlerTypeInfoGetParameterCount(t_handler_typeinfo);
    
    // Skip the first param if we have a context
    for (uindex_t i = p_context != nullptr ? 1 : 0;
         t_handler_conforms && i < t_param_count;
         ++i)
    {
        OXTTypeInfoRef t_param_typeinfo =
        OXTHandlerTypeInfoGetParameterType(t_handler_typeinfo, i);
        
        if (t_handler_conforms)
        {
            t_handler_conforms =
            __OXTTypeInfoConformsToObjcTypeCode(t_param_typeinfo, p_typecodes);
        }
    }
    
    // Ensure all the parameters required by the typecode are present
    if (t_handler_conforms)
        t_handler_conforms = strlen(p_typecodes) == 0;
    
    if (!t_handler_conforms)
    {
        return OXTErrorCreateAndThrowWithMessage(kOXTObjcDelegateCallbackSignatureErrorTypeInfo,
                                                OXTSTR("Callback handler %{handler} parameters must conform to protocol method types"),
                                                "handler", p_handler,
                                                nullptr);
    }
    
    return true;
}

static bool __HandlerConformsToInformalProtocolMethod(OXTHandlerRef p_handler, OXTNameRef p_selector, OXTValueRef p_context, OXTArrayRef p_protocol)
{
    OXTAutoStringRef t_types;
    if (!_get_informal_protocol_method_types(OXTNameGetString(p_selector), p_protocol, &t_types))
    {
        return OXTErrorCreateAndThrowWithMessage(kOXTObjcDelegateMappingErrorTypeInfo,
                                                OXTSTR("Invalid protocol definition for selector %{sel}"),
                                                "sel", p_selector,
                                                nullptr);
    }
    
    OXTAutoStringRefAsCString t_typecodes;
    if (!t_typecodes.Lock(*t_types))
        return false;
    
    return __HandlerConformsToMethodSignature(p_handler, *t_typecodes, false, p_context);
}

static bool __HandlerConformsToProtocolMethod(OXTHandlerRef p_handler, OXTStringRef t_method, OXTValueRef p_context, Protocol *p_protocol)
{
    OXTAutoStringRefAsCFString t_selector_cfstring;
    if (!t_selector_cfstring.Lock(t_method))
        return false;
    
    SEL t_proxy_selector = NSSelectorFromString((NSString *)*t_selector_cfstring);
    
    bool t_is_instance = false;
    objc_method_description t_desc;
    if (!_get_method_description(p_protocol, t_proxy_selector, YES, t_desc))
        t_is_instance = true;
    
    if (t_is_instance && !_get_method_description(p_protocol, t_proxy_selector, NO, t_desc))
    {
        return OXTErrorCreateAndThrowWithMessage(kOXTObjcDelegateMappingErrorTypeInfo,
                                                OXTSTR("Protocol method %{method} not found"),
                                                "method", t_method,
                                                nullptr);
    }
    
    return __HandlerConformsToMethodSignature(p_handler, t_desc.types, t_is_instance, p_context);
}

static bool __AllRequiredProtocolMethodsImplemented(OXTArrayRef p_handler_mapping, BOOL p_instance, Protocol *p_protocol)
{
    uindex_t t_out_count = 0;
    objc_method_description *t_required_methods =
    protocol_copyMethodDescriptionList(p_protocol, YES, p_instance, &t_out_count);
    for (uindex_t i = 0; i < t_out_count; ++i)
    {
        if (_fetch_handler_for_selector(t_required_methods->name,
                                        p_handler_mapping) == nullptr)
        {
            OXTAutoStringRef t_selector;
            if (!OXTStringCreateWithCString(sel_getName(t_required_methods->name), &t_selector))
                return false;
            
            return OXTErrorCreateAndThrowWithMessage(kOXTObjcDelegateMappingErrorTypeInfo,
                                                    OXTSTR("No mapping found for required protocol method %{method}"),
                                                    "method", *t_selector,
                                                    nullptr);
        }
        t_required_methods++;
    }
    return true;
}

extern "C" OXT_DLLEXPORT_DEF
bool OXTObjcCreateDelegateWithContext(OXTStringRef p_protocol_name, OXTArrayRef p_handler_mapping, OXTValueRef p_context, OXTObjcObjectRef& r_object)
{
    OXTAutoStringRefAsCString t_protocol_cstring;
    if (!t_protocol_cstring.Lock(p_protocol_name))
        return false;
    
    // Get protocol object
    Protocol *t_protocol = objc_getProtocol(*t_protocol_cstring);
    if (t_protocol == nullptr)
    {
        return OXTErrorCreateAndThrowWithMessage(kOXTObjcDelegateCallbackSignatureErrorTypeInfo,
                                                OXTSTR("Protocol %{protocol} not found"),
                                                "protocol", p_protocol_name,
                                                nullptr);
    }
    
    OXTNameRef t_key;
    OXTValueRef t_value;
    uintptr_t t_iterator = 0;
    while (OXTArrayIterate(p_handler_mapping, t_iterator, t_key, t_value))
    {
        if (!__HandlerConformsToProtocolMethod(static_cast<OXTHandlerRef>(t_value),
                                               OXTNameGetString(t_key),
                                               p_context,
                                               t_protocol))
            return false;
    }
    
    // Check all the required protocol methods have callbacks implemented
    if (!__AllRequiredProtocolMethodsImplemented(p_handler_mapping, YES, t_protocol))
        return false;
    if (!__AllRequiredProtocolMethodsImplemented(p_handler_mapping, NO, t_protocol))
        return false;
    
    OXTObjcFormalDelegate *t_proxy =
    [[OXTObjcFormalDelegate alloc] initForProtocol: t_protocol withHandlerMapping:p_handler_mapping withContext:p_context];
    
    OXTObjcObjectRef t_proxy_object = nullptr;
    if (!OXTObjcObjectCreateWithRetainedId(t_proxy, t_proxy_object))
    {
        [t_proxy release];
        return false;
    }
    
    r_object = t_proxy_object;
    return true;
}

extern "C" OXT_DLLEXPORT_DEF
bool OXTObjcCreateDelegate(OXTStringRef p_protocol_name, OXTArrayRef p_handler_mapping, OXTObjcObjectRef& r_object)
{
    return OXTObjcCreateDelegateWithContext(p_protocol_name,
                                           p_handler_mapping,
                                           nullptr,
                                           r_object);
}

extern "C" OXT_DLLEXPORT_DEF
bool OXTObjcCreateInformalDelegateWithContext(OXTProperListRef p_foreign_handlers, OXTArrayRef p_handler_mapping, OXTValueRef p_context, OXTObjcObjectRef& r_object)
{
    OXTAutoArrayRef t_selector_mapping;
    if (!OXTArrayCreateMutable(&t_selector_mapping))
        return false;
    
    for (uindex_t i = 0; i < OXTProperListGetLength(p_foreign_handlers); ++i)
    {
        OXTValueRef t_element =
            OXTProperListFetchElementAtIndex(p_foreign_handlers, i);
        
        if (OXTValueGetTypeCode(t_element) != kOXTValueTypeCodeHandler)
            return false;
        
        OXTHandlerRef t_handler = static_cast<OXTHandlerRef>(t_element);
        
        const OXTHandlerCallbacks *t_callbacks = OXTHandlerGetCallbacks(t_handler);
        if (t_callbacks->query == nullptr)
            return false;
        
        SEL t_selector = nullptr;
        if (!t_callbacks->query(OXTHandlerGetContext(t_handler),
                                kOXTHandlerQueryTypeObjcSelector,
                                &t_selector))
            return false;
        
        if (t_selector == nullptr)
            return false;
        
        NSString *t_sel_string = NSStringFromSelector(t_selector);
        OXTAutoStringRef t_sel_stringref;
        if (!OXTStringCreateWithCFStringRef((CFStringRef)t_sel_string, &t_sel_stringref))
            return false;
        
        OXTNewAutoNameRef t_key;
        if (!OXTNameCreate(*t_sel_stringref, &t_key))
            return false;
        
        if (!OXTArrayStoreValue(*t_selector_mapping, false, *t_key, t_element))
            return false;
    }

    OXTAutoArrayRef t_selector_mapping_final;
    if (!OXTArrayCopy(*t_selector_mapping, &t_selector_mapping_final))
        return false;
    
    OXTNameRef t_key;
    OXTValueRef t_value;
    uintptr_t t_iterator = 0;
    while (OXTArrayIterate(p_handler_mapping, t_iterator, t_key, t_value))
    {
        if (!__HandlerConformsToInformalProtocolMethod(static_cast<OXTHandlerRef>(t_value),
                                                       t_key,
                                                       p_context,
                                                       *t_selector_mapping_final))
            return false;
    }
    
    OXTObjcInformalDelegate *t_proxy =
    [[OXTObjcInformalDelegate alloc]
        initForProtocol: *t_selector_mapping_final
        withHandlerMapping:p_handler_mapping
        withContext:p_context];
    
    OXTObjcObjectRef t_proxy_object = nullptr;
    if (!OXTObjcObjectCreateWithRetainedId(t_proxy, t_proxy_object))
    {
        [t_proxy release];
        return false;
    }
    
    r_object = t_proxy_object;
    return true;
}

extern "C" OXT_DLLEXPORT_DEF
bool OXTObjcCreateInformalDelegate(OXTProperListRef p_foreign_handlers, OXTArrayRef p_handler_mapping, OXTObjcObjectRef& r_object)
{
    return OXTObjcCreateInformalDelegateWithContext(p_foreign_handlers,
                                                   p_handler_mapping,
                                                   nullptr,
                                                   r_object);
}

////////////////////////////////////////////////////////////////////////////////

OXTTypeInfoRef kOXTObjcDelegateCallbackSignatureErrorTypeInfo;
OXTTypeInfoRef kOXTObjcDelegateMappingErrorTypeInfo;

bool OXTObjcErrorsInitialize()
{
    if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.objc.DelegateCallbackSignatureError"), OXTNAME("objc"), OXTSTR("Could not create delegate"), kOXTObjcDelegateCallbackSignatureErrorTypeInfo))
        return false;
    
    if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.objc.DelegateMappingError"), OXTNAME("objc"), OXTSTR("Could not create delegate"), kOXTObjcDelegateMappingErrorTypeInfo))
        return false;
    
    return true;
}

void OXTObjcErrorsFinalize()
{
    OXTValueRelease(kOXTObjcDelegateCallbackSignatureErrorTypeInfo);
}


bool __OXTObjcInitialize(void)
{
    if (!OXTNamedCustomTypeInfoCreate(OXTNAME("com.livecode.objc.ObjcObject"),
                                     kOXTNullTypeInfo,
                                     &kOXTObjcObjectCustomValueCallbacks,
                                     kOXTObjcObjectTypeInfo))
    {
        return false;
    }
    
    OXTForeignPrimitiveType p = kOXTForeignPrimitiveTypePointer;
    
    OXTForeignTypeDescriptor d =
    {
        sizeof(id),
        kOXTNullTypeInfo,
        kOXTObjcObjectTypeInfo,
        &p,
        1,
        objc_id_initialize, /* initialize */
        objc_id_finalize, /* finalize */
        objc_id_defined, /* defined */
        objc_id_move,
        objc_id_copy,
        objc_id_equal,
        objc_id_hash,
        objc_id_import,
        objc_id_export,
        objc_id_describe,
        
        kOXTNullTypeInfo,
        nullptr, /* promote */
    };
    if (!OXTNamedForeignTypeInfoCreate(OXTNAME("com.livecode.objc.Id"),
                                      &d,
                                      kOXTObjcIdTypeInfo))
    {
        return false;
    }
    
    d.doimport = objc_retained_id_import;
    d.doexport = objc_retained_id_export;
    d.describe = objc_retained_id_describe;
    if (!OXTNamedForeignTypeInfoCreate(OXTNAME("com.livecode.objc.RetainedId"),
                                      &d,
                                      kOXTObjcRetainedIdTypeInfo))
    {
        return false;
    }
    
    d.doimport = objc_autoreleased_id_import;
    d.doexport = objc_autoreleased_id_export;
    d.describe = objc_autoreleased_id_describe;
    if (!OXTNamedForeignTypeInfoCreate(OXTNAME("com.livecode.objc.AutoreleasedId"),
                                      &d,
                                      kOXTObjcAutoreleasedIdTypeInfo))
    {
        return false;
    }
    
    if (!OXTObjcErrorsInitialize())
        return false;
    
    return true;
}

void __OXTObjcFinalize(void)
{
    OXTValueRelease(kOXTObjcIdTypeInfo);
    OXTValueRelease(kOXTObjcRetainedIdTypeInfo);
    OXTValueRelease(kOXTObjcAutoreleasedIdTypeInfo);
    OXTValueRelease(kOXTObjcObjectTypeInfo);
    
    OXTObjcErrorsFinalize();
}

extern "C" bool com_livecode_objc_Initialize(void)
{
    return true;
}

extern "C" void com_livecode_objc_Finalize(void)
{
}

////////////////////////////////////////////////////////////////////////////////

// (Nil if there is no memory for it, and the error says so)
NSString *OXTStringConvertToAutoreleasedNSString(OXTStringRef p_string_ref)
{
	CFStringRef t_string = nil;
	(void)OXTStringConvertToCFStringRef(p_string_ref, t_string);
	return [((NSString *)t_string) autorelease];
}

////////////////////////////////////////////////////////////////////////////////

void OXTCFAutorelease(const void *p_object)
{
    // CFAutorelease isn't exposed until MacOSX 10.9
    id t_object = (id)p_object;
    [t_object autorelease];
}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

