/* Copyright (C) 2003-2017 LiveCode Ltd.
 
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

#include "foundation-private.h"
#include "foundation-java-private.h"

static OXTJavaType OXTJavaMapTypeCodeSubstring(OXTStringRef p_type_code, OXTRange p_range)
{
    for (uindex_t i = 0; i < sizeof(type_map) / sizeof(type_map[0]); i++)
    {
        if (OXTStringSubstringIsEqualToCString(p_type_code,
                                              OXTRangeMake(p_range.offset, 1),
                                              type_map[i] . name,
                                              kOXTStringOptionCompareExact))
        {
            return type_map[i] . type;
        }
    }
    
    return kOXTJavaTypeUnknown;
}

OXTJavaType OXTJavaMapTypeCode(OXTStringRef p_type_code)
{
    return OXTJavaMapTypeCodeSubstring(p_type_code,
                                      OXTRangeMake(0, OXTStringGetLength(p_type_code)));
}

static bool __GetExpectedTypeCode(OXTTypeInfoRef p_type, OXTJavaType& r_code)
{
    if (p_type == kOXTSInt8TypeInfo)
        r_code = kOXTJavaTypeByte;
    else if (p_type == kOXTSInt16TypeInfo)
        r_code = kOXTJavaTypeShort;
    else if (p_type == kOXTSInt32TypeInfo)
        r_code = kOXTJavaTypeInt;
    else if (p_type == kOXTSInt64TypeInfo)
        r_code = kOXTJavaTypeLong;
    else if (p_type == kOXTBoolTypeInfo)
        r_code = kOXTJavaTypeBoolean;
    else if (p_type == kOXTFloatTypeInfo)
        r_code = kOXTJavaTypeFloat;
    else if (p_type == kOXTDoubleTypeInfo)
        r_code = kOXTJavaTypeDouble;
    else if (p_type == kOXTNullTypeInfo)
        r_code = kOXTJavaTypeVoid;
    else if (p_type == OXTJavaGetObjectTypeInfo())
        r_code = kOXTJavaTypeObject;
    else
    {
        OXTResolvedTypeInfo t_src, t_target;
        if (!OXTTypeInfoResolve(p_type, t_src))
            return false;
        
        if (!OXTTypeInfoResolve(OXTJavaGetObjectTypeInfo(), t_target))
            return false;
        
        if (!OXTResolvedTypeInfoConforms(t_src, t_target))
            return false;
        
        r_code = kOXTJavaTypeObject;
    }
    
    return true;
}

static bool __OXTTypeInfoConformsToJavaType(OXTTypeInfoRef p_type, OXTJavaType p_code)
{
    OXTJavaType t_code;
    if (!__GetExpectedTypeCode(p_type, t_code))
        return false;
    
    // At the moment we don't have a separate type for arrays.
    if (p_code == kOXTJavaTypeArray &&
        t_code == kOXTJavaTypeObject)
        return true;
    
    return t_code == p_code;
}

static bool __NextArgument(OXTStringRef p_arguments, OXTRange& x_range)
{
    if (x_range . offset + x_range . length >= OXTStringGetLength(p_arguments))
        return false;
    
    x_range . offset = x_range . offset + x_range . length;
    
    OXTRange t_new_range;
    t_new_range . offset = x_range . offset;
    t_new_range . length = 1;
    
    uindex_t t_length = 1;
    
    OXTJavaType t_next_type;
    while ((t_next_type = OXTJavaMapTypeCodeSubstring(p_arguments, t_new_range)) == kOXTJavaTypeArray)
    {
        t_new_range . offset++;
        t_length++;
    }
    
    if (t_next_type == kOXTJavaTypeUnknown)
        return false;
    
    if (t_next_type == kOXTJavaTypeObject)
    {
        if (!OXTStringFirstIndexOfChar(p_arguments, ';', x_range . offset, kOXTStringOptionCompareExact, t_length))
            return false;
        
        // Consume the ;
        t_length++;
        
        // Correct the length for the starting point
        t_length -= x_range.offset;
    }
    
    x_range . length = t_length;
    return true;
}

static bool __OXTJavaCallNeedsClassInstance(OXTJavaCallType p_type)
{
    switch (p_type)
    {
        case OXTJavaCallTypeStatic:
        case OXTJavaCallTypeConstructor:
        case OXTJavaCallTypeInterfaceProxy:
        case OXTJavaCallTypeStaticGetter:
        case OXTJavaCallTypeStaticSetter:
            return false;
        case OXTJavaCallTypeInstance:
        case OXTJavaCallTypeNonVirtual:
        case OXTJavaCallTypeGetter:
        case OXTJavaCallTypeSetter:
            return true;
    }
    
    OXTUnreachableReturn(false);
}

static bool __RemoveSurroundingParentheses(OXTStringRef p_in, OXTStringRef& r_out)
{
    return OXTStringCopySubstring(p_in,
                                 OXTRangeMakeMinMax(1, OXTStringGetLength(p_in) - 1),
                                 r_out);
}

bool OXTJavaPrivateCheckSignature(OXTTypeInfoRef p_signature, OXTStringRef p_args, OXTStringRef p_return, int p_call_type)
{
    if (OXTHandlerTypeInfoIsVariadic(p_signature))
        return false;

    OXTJavaCallType t_call_type = static_cast<OXTJavaCallType>(p_call_type);
    if (t_call_type == OXTJavaCallTypeInterfaceProxy)
        return true;
    
    uindex_t t_param_count = OXTHandlerTypeInfoGetParameterCount(p_signature);
    
    uindex_t t_first_param = 0;
    if (__OXTJavaCallNeedsClassInstance(t_call_type))
    {
        t_first_param = 1;
    }
    
    // Remove brackets from arg string
    OXTAutoStringRef t_args;
    if (!__RemoveSurroundingParentheses(p_args, &t_args))
        return false;
    
    OXTRange t_range = OXTRangeMake(0, 0);
    
    // Check the types of the arguments.
    for(uindex_t i = t_first_param; i < t_param_count; i++)
    {
        OXTTypeInfoRef t_type;
        t_type = OXTHandlerTypeInfoGetParameterType(p_signature, i);
        if (!__NextArgument(*t_args, t_range))
            return false;
        OXTJavaType t_jtype;
        t_jtype = OXTJavaMapTypeCodeSubstring(*t_args, t_range);
        
        if (!__OXTTypeInfoConformsToJavaType(t_type, t_jtype))
            return false;
    }
    
    OXTTypeInfoRef t_return_type = OXTHandlerTypeInfoGetReturnType(p_signature);
    switch (p_call_type)
    {
        case OXTJavaCallTypeConstructor:
        case OXTJavaCallTypeInterfaceProxy:
            return __OXTTypeInfoConformsToJavaType(t_return_type, kOXTJavaTypeObject);
        case OXTJavaCallTypeSetter:
        case OXTJavaCallTypeStaticSetter:
            return __OXTTypeInfoConformsToJavaType(t_return_type, kOXTJavaTypeVoid);
        default:
        {
            auto t_return_code = OXTJavaMapTypeCode(p_return);
            return __OXTTypeInfoConformsToJavaType(t_return_type, t_return_code);
        }
    }
}

OXTTypeInfoRef kOXTJavaNativeMethodIdErrorTypeInfo;
OXTTypeInfoRef kOXTJavaNativeMethodCallErrorTypeInfo;
OXTTypeInfoRef kOXTJavaBindingStringSignatureErrorTypeInfo;
OXTTypeInfoRef kOXTJavaCouldNotInitialiseJREErrorTypeInfo;
OXTTypeInfoRef kOXTJavaJRENotSupportedErrorTypeInfo;
OXTTypeInfoRef kOXTJavaInterfaceCallbackSignatureErrorTypeInfo;

bool OXTJavaPrivateErrorsInitialize()
{
    if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.java.NativeMethodIdError"), OXTNAME("java"), OXTSTR("JNI exception thrown when getting native method id"), kOXTJavaNativeMethodIdErrorTypeInfo))
        return false;
    
    if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.java.NativeMethodCallError"), OXTNAME("java"), OXTSTR("JNI exception thrown when calling native method"), kOXTJavaNativeMethodCallErrorTypeInfo))
        return false;
    
    if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.java.BindingStringSignatureError"), OXTNAME("java"), OXTSTR("Java binding string does not match foreign handler signature or signature not supported"), kOXTJavaBindingStringSignatureErrorTypeInfo))
        return false;
    
    if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.java.CouldNotInitialiseJREError"), OXTNAME("java"), OXTSTR("Could not initialise Java Runtime Environment"), kOXTJavaCouldNotInitialiseJREErrorTypeInfo))
        return false;
    
    if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.java.JRENotSupported"), OXTNAME("java"), OXTSTR("Java Runtime Environment no supported with current configuration"), kOXTJavaJRENotSupportedErrorTypeInfo))
        return false;
    
    if (!OXTNamedErrorTypeInfoCreate(OXTNAME("livecode.java.InterfaceCallbackSignatureError"), OXTNAME("java"), OXTSTR("Handler for interface callback does not match callback signature"), kOXTJavaInterfaceCallbackSignatureErrorTypeInfo))
        return false;

    return true;
}

void OXTJavaPrivateErrorsFinalize()
{
    OXTValueRelease(kOXTJavaNativeMethodIdErrorTypeInfo);
    OXTValueRelease(kOXTJavaNativeMethodCallErrorTypeInfo);
    OXTValueRelease(kOXTJavaBindingStringSignatureErrorTypeInfo);
    OXTValueRelease(kOXTJavaCouldNotInitialiseJREErrorTypeInfo);
    OXTValueRelease(kOXTJavaJRENotSupportedErrorTypeInfo);
    OXTValueRelease(kOXTJavaInterfaceCallbackSignatureErrorTypeInfo);
}

bool OXTJavaPrivateErrorThrow(OXTTypeInfoRef p_error_type)
{
    OXTAutoErrorRef t_error;
    if (!OXTErrorCreate(p_error_type, nil, &t_error))
        return false;
    
    return OXTErrorThrow(*t_error);
}

#ifdef TARGET_SUPPORTS_JAVA
#include "foundation-java-machine.h"

static JNIEnv *s_env;

/* The OXTJavaAutoLocalRef class should be used to hold a local-ref which is
 * transient. */
template<typename T>
class OXTJavaAutoLocalRef
{
public:
    OXTJavaAutoLocalRef(T p_object)
        : m_object(p_object)
    {
    }
    
    ~OXTJavaAutoLocalRef(void)
    {
        s_env->DeleteLocalRef(m_object);
    }
    
    operator T (void) const
    {
        return m_object;
    }
    
private:
    T m_object;
};

bool initialise_jvm()
{
    return OXTJavaMachineStart(s_env);
}

void finalise_jvm()
{
    OXTJavaMachineStop();
}

void OXTJavaDoAttachCurrentThread()
{
    OXTJavaMachineAttachThread(s_env);
}

static bool __OXTJavaStringFromJString(jstring p_string, OXTStringRef& r_string)
{
    OXTJavaDoAttachCurrentThread();
    
    const jchar *t_chars = s_env->GetStringChars(p_string, 0);
    
    auto t_unichars = reinterpret_cast<const unichar_t *>(t_chars);
    uindex_t t_count = s_env->GetStringLength(p_string);

    bool t_success = OXTStringCreateWithChars(t_unichars, t_count,
                                             r_string);
    
    s_env->ReleaseStringChars(p_string, t_chars);
    return t_success;
}

static bool __OXTJavaStringToJString(OXTStringRef p_string, jstring& r_string)
{
    OXTJavaDoAttachCurrentThread();
    
    auto t_chars =
        reinterpret_cast<const jchar *>(OXTStringGetCharPtr(p_string));
    
    jstring t_result = s_env->NewString(t_chars,
                                        OXTStringGetLength(p_string));
    
    if (t_result != nullptr)
    {
        r_string = t_result;
        return true;
    }
    
    return false;
}

static bool __OXTJavaDataFromJByteArray(jbyteArray p_byte_array, OXTDataRef& r_data)
{
    OXTJavaDoAttachCurrentThread();
    
    jbyte *t_jbytes = nullptr;
    if (p_byte_array != nullptr)
        t_jbytes = s_env -> GetByteArrayElements(p_byte_array, nullptr);
    
    if (t_jbytes == nullptr)
        return false;

    jsize t_length = s_env -> GetArrayLength(p_byte_array);
    
    OXTAssert(t_length >= 0);
    
    if (size_t(t_length) > size_t(UINDEX_MAX))
        return false;
    
    auto t_bytes = reinterpret_cast<const byte_t *>(t_jbytes);
    bool t_success = OXTDataCreateWithBytes(t_bytes, t_length, r_data);
    s_env -> ReleaseByteArrayElements(p_byte_array, t_jbytes, 0);

    return t_success;
}

static bool __OXTJavaDataToJByteArray(OXTDataRef p_data, jbyteArray& r_byte_array)
{
    OXTJavaDoAttachCurrentThread();
    
    if (p_data == nullptr || OXTDataIsEmpty(p_data))
    {
        r_byte_array = nullptr;
        return true;
    }
    
    uindex_t t_length = OXTDataGetLength(p_data);
    jbyteArray t_bytes = s_env -> NewByteArray(t_length);
    
    if (t_bytes == nullptr)
        return false;
    
    auto t_data = reinterpret_cast<const jbyte*>(OXTDataGetBytePtr(p_data));
    s_env->SetByteArrayRegion(t_bytes, 0, t_length, t_data);
    
    r_byte_array = t_bytes;
    return true;
}

static bool __OXTJavaProperListFromJObjectArray(jobjectArray p_obj_array, OXTProperListRef& r_list)
{
    OXTJavaDoAttachCurrentThread();
    
    if (p_obj_array == nullptr)
    {
        r_list = OXTValueRetain(kOXTEmptyProperList);
        return true;
    }
    
    OXTAutoProperListRef t_list;
    if (!OXTProperListCreateMutable(&t_list))
        return false;
    
    uint32_t t_size = s_env -> GetArrayLength(p_obj_array);
    
    for (uint32_t i = 0; i < t_size; i++)
    {
        OXTAutoValueRef t_value;
        
        /* Make sure the fetched jobject (local-ref) is deleted on each iteration */
        OXTJavaAutoLocalRef<jobject> t_object =
            s_env -> GetObjectArrayElement(p_obj_array, i);
        
        if (t_object != nullptr)
        {
            OXTAutoJavaObjectRef t_obj;
            if (!OXTJavaObjectCreate(t_object, &t_obj))
                return false;

            if (!OXTProperListPushElementOntoBack(*t_list, *t_obj))
                return false;
        }
        else
        {
            if (!OXTProperListPushElementOntoBack(*t_list, kOXTNull))
                return false;
        }
    }
    
    return OXTProperListCopy(*t_list, r_list);
}

void* OXTJavaPrivateGlobalRef(void *p_object)
{
    OXTJavaDoAttachCurrentThread();
    jobject t_obj = static_cast<jobject>(p_object);
    return static_cast<void *>(s_env->NewGlobalRef(t_obj));
}

bool OXTJavaObjectCreateNullable(jobject p_object, OXTJavaObjectRef &r_object)
{
    if (p_object == nullptr)
    {
        r_object = nullptr;
        return true;
    }
    return OXTJavaObjectCreate(p_object, r_object);
}

static jstring OXTJavaGetJObjectClassName(jobject p_obj)
{
	OXTJavaDoAttachCurrentThread();
	
	/* Make sure the fetched class local-refs are deleted on exit */
    OXTJavaAutoLocalRef<jclass> t_class =
        s_env->GetObjectClass(p_obj);
    OXTJavaAutoLocalRef<jclass> javaClassClass =
        s_env->FindClass("java/lang/Class");

    jmethodID javaClassNameMethod = s_env->GetMethodID(javaClassClass, "getName", "()Ljava/lang/String;");
    
    return (jstring)s_env->CallObjectMethod(t_class, javaClassNameMethod);;
}

static bool __JavaJNIInstanceMethodResult(jobject p_instance, jmethodID p_method_id, jvalue *p_params, OXTJavaType p_return_type, void *r_result)
{
    OXTJavaDoAttachCurrentThread();
    
    switch (p_return_type)
    {
        case kOXTJavaTypeBoolean:
        {
            jboolean t_result =
                s_env -> CallBooleanMethodA(p_instance, p_method_id, p_params);
            *(static_cast<jboolean *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeByte:
        {
            jbyte t_result =
                s_env -> CallByteMethodA(p_instance, p_method_id, p_params);
            *(static_cast<jbyte *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeChar:
        {
            jchar t_result =
                s_env -> CallCharMethodA(p_instance, p_method_id, p_params);
            *(static_cast<jchar *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeShort:
        {
            jshort t_result =
                s_env -> CallShortMethodA(p_instance, p_method_id, p_params);
            *(static_cast<jshort *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeInt:
        {
            jint t_result =
                s_env -> CallIntMethodA(p_instance, p_method_id, p_params);
            *(static_cast<jint *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeLong:
        {
            jlong t_result =
                s_env -> CallLongMethodA(p_instance, p_method_id, p_params);
            *(static_cast<jlong *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeFloat:
        {
            jfloat t_result =
                s_env -> CallFloatMethodA(p_instance, p_method_id, p_params);
            *(static_cast<jfloat *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeDouble:
        {
            jdouble t_result =
                s_env -> CallDoubleMethodA(p_instance, p_method_id, p_params);
            *(static_cast<jdouble *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeObject:
        case kOXTJavaTypeArray:
        {
            /* Make sure the returned jobject (local-ref) is deleted on exit */
            OXTJavaAutoLocalRef<jobject> t_result =
                s_env -> CallObjectMethodA(p_instance, p_method_id, p_params);
            
            OXTJavaObjectRef t_result_value;
            if (!OXTJavaObjectCreateNullable(t_result, t_result_value))
                return false;
            *(static_cast<OXTJavaObjectRef *>(r_result)) = t_result_value;
            return true;
        }
        case kOXTJavaTypeVoid:
            s_env -> CallVoidMethodA(p_instance, p_method_id, p_params);
            return true;
            
        // Should be unreachable
        case kOXTJavaTypeUnknown:
            break;
    }
    
    OXTUnreachableReturn(false);
}

static bool __JavaJNIStaticMethodResult(jclass p_class, jmethodID p_method_id, jvalue *p_params, OXTJavaType p_return_type, void *r_result)
{
    OXTJavaDoAttachCurrentThread();
    
    switch (p_return_type) {
        case kOXTJavaTypeBoolean:
        {
            jboolean t_result =
                s_env -> CallStaticBooleanMethodA(p_class, p_method_id, p_params);
            *(static_cast<jboolean *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeByte:
        {
            jbyte t_result =
                s_env -> CallStaticByteMethodA(p_class, p_method_id, p_params);
            *(static_cast<jbyte *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeChar:
        {
            jchar t_result =
                s_env -> CallStaticCharMethodA(p_class, p_method_id, p_params);
            *(static_cast<jchar *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeShort:
        {
            jshort t_result =
                s_env -> CallStaticShortMethodA(p_class, p_method_id, p_params);
            *(static_cast<jshort *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeInt:
        {
            jint t_result =
                s_env -> CallStaticIntMethodA(p_class, p_method_id, p_params);
            *(static_cast<jint *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeLong:
        {
            jlong t_result =
                s_env -> CallStaticLongMethodA(p_class, p_method_id, p_params);
            *(static_cast<jlong *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeFloat:
        {
            jfloat t_result =
                s_env -> CallStaticFloatMethodA(p_class, p_method_id, p_params);
            *(static_cast<jfloat *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeDouble:
        {
            jdouble t_result =
                s_env -> CallStaticDoubleMethodA(p_class, p_method_id, p_params);
            *(static_cast<jdouble *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeObject:
        case kOXTJavaTypeArray:
        {
            /* Make sure the returned jobject (local-ref) is deleted on exit */
            OXTJavaAutoLocalRef<jobject> t_result =
                s_env -> CallStaticObjectMethodA(p_class, p_method_id, p_params);
            
            OXTJavaObjectRef t_result_value;
            if (!OXTJavaObjectCreateNullable(t_result, t_result_value))
                return false;
            *(static_cast<OXTJavaObjectRef *>(r_result)) = t_result_value;
            return true;
        }
        case kOXTJavaTypeVoid:
            s_env -> CallStaticVoidMethodA(p_class, p_method_id, p_params);
            return true;
            
        // Should be unreachable
        case kOXTJavaTypeUnknown:
            break;
    }
    
    OXTUnreachableReturn(false);
}

static bool __JavaJNINonVirtualMethodResult(jobject p_instance, jclass p_class, jmethodID p_method_id, jvalue *p_params, OXTJavaType p_return_type, void *r_result)
{
    OXTJavaDoAttachCurrentThread();
    
    switch (p_return_type) {
        case kOXTJavaTypeBoolean:
        {
            jboolean t_result =
                s_env -> CallNonvirtualBooleanMethodA(p_instance, p_class, p_method_id, p_params);
            *(static_cast<jboolean *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeByte:
        {
            jbyte t_result =
                s_env -> CallNonvirtualByteMethodA(p_instance, p_class, p_method_id, p_params);
            *(static_cast<jbyte *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeChar:
        {
            jchar t_result =
                s_env -> CallNonvirtualCharMethodA(p_instance, p_class, p_method_id, p_params);
            *(static_cast<jchar *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeShort:
        {
            jshort t_result =
                s_env -> CallNonvirtualShortMethodA(p_instance, p_class, p_method_id, p_params);
            *(static_cast<jshort *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeInt:
        {
            jint t_result =
                s_env -> CallNonvirtualIntMethodA(p_instance, p_class, p_method_id, p_params);
            *(static_cast<jint *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeLong:
        {
            jlong t_result =
                s_env -> CallNonvirtualLongMethodA(p_instance, p_class, p_method_id, p_params);
            *(static_cast<jlong *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeFloat:
        {
            jfloat t_result =
                s_env -> CallNonvirtualFloatMethodA(p_instance, p_class, p_method_id, p_params);
            *(static_cast<jfloat *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeDouble:
        {
            jdouble t_result =
                s_env -> CallNonvirtualDoubleMethodA(p_instance, p_class, p_method_id, p_params);
            *(static_cast<jdouble *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeObject:
        case kOXTJavaTypeArray:
        {
            /* Make sure the returned jobject (local-ref) is deleted on exit */
            OXTJavaAutoLocalRef<jobject> t_result =
                s_env -> CallNonvirtualObjectMethodA(p_instance, p_class, p_method_id, p_params);
            
            OXTJavaObjectRef t_result_value;
            if (!OXTJavaObjectCreateNullable(t_result, t_result_value))
                return false;
            *(static_cast<OXTJavaObjectRef *>(r_result)) = t_result_value;
            return true;
        }
        case kOXTJavaTypeVoid:
            s_env -> CallNonvirtualVoidMethodA(p_instance, p_class, p_method_id, p_params);
            return true;
            
        // Should be unreachable
        case kOXTJavaTypeUnknown:
            break;
    }
    
    OXTUnreachableReturn(false);
}

static bool __JavaJNIGetFieldResult(jobject p_instance, jfieldID p_field_id, OXTJavaType p_return_type, void *r_result)
{
    OXTJavaDoAttachCurrentThread();
    
    switch (p_return_type)
    {
        case kOXTJavaTypeBoolean:
        {
            jboolean t_result =
                s_env -> GetBooleanField(p_instance, p_field_id);
            *(static_cast<jboolean *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeByte:
        {
            jbyte t_result =
                s_env -> GetByteField(p_instance, p_field_id);
            *(static_cast<jbyte *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeChar:
        {
            jchar t_result =
                s_env -> GetCharField(p_instance, p_field_id);
            *(static_cast<jchar *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeShort:
        {
            jshort t_result =
                s_env -> GetShortField(p_instance, p_field_id);
            *(static_cast<jshort *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeInt:
        {
            jint t_result =
                s_env -> GetIntField(p_instance, p_field_id);
            *(static_cast<jint *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeLong:
        {
            jlong t_result =
                s_env -> GetLongField(p_instance, p_field_id);
            *(static_cast<jlong *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeFloat:
        {
            jfloat t_result =
                s_env -> GetFloatField(p_instance, p_field_id);
            *(static_cast<jfloat *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeDouble:
        {
            jdouble t_result =
                s_env -> GetDoubleField(p_instance, p_field_id);
            *(static_cast<jdouble *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeObject:
        case kOXTJavaTypeArray:
        {
            /* Make sure the returned jobject (local-ref) is deleted on exit */
            OXTJavaAutoLocalRef<jobject> t_result =
                s_env -> GetObjectField(p_instance, p_field_id);
            
            OXTJavaObjectRef t_result_value;
            if (!OXTJavaObjectCreateNullable(t_result, t_result_value))
                return false;
            *(static_cast<OXTJavaObjectRef *>(r_result)) = t_result_value;
            return true;
        }
        case kOXTJavaTypeVoid:
        case kOXTJavaTypeUnknown:
            break;
    }
    
    OXTUnreachableReturn(false);
}

static bool __JavaJNIGetStaticFieldResult(jclass p_class, jfieldID p_field_id, OXTJavaType p_field_type, void *r_result)
{
    OXTJavaDoAttachCurrentThread();
    
    switch (p_field_type)
    {
        case kOXTJavaTypeBoolean:
        {
            jboolean t_result =
                s_env -> GetStaticBooleanField(p_class, p_field_id);
            *(static_cast<jboolean *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeByte:
        {
            jbyte t_result =
                s_env -> GetStaticByteField(p_class, p_field_id);
            *(static_cast<jbyte *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeChar:
        {
            jchar t_result =
                s_env -> GetStaticCharField(p_class, p_field_id);
            *(static_cast<jchar *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeShort:
        {
            jshort t_result =
                s_env -> GetStaticShortField(p_class, p_field_id);
            *(static_cast<jshort *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeInt:
        {
            jint t_result =
                s_env -> GetStaticIntField(p_class, p_field_id);
            *(static_cast<jint *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeLong:
        {
            jlong t_result =
                s_env -> GetStaticLongField(p_class, p_field_id);
            *(static_cast<jlong *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeFloat:
        {
            jfloat t_result =
                   s_env -> GetStaticFloatField(p_class, p_field_id);
            *(static_cast<jfloat *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeDouble:
        {
            jdouble t_result =
                s_env -> GetStaticDoubleField(p_class, p_field_id);
            *(static_cast<jdouble *>(r_result)) = t_result;
            return true;
        }
        case kOXTJavaTypeObject:
        case kOXTJavaTypeArray:
        {
            /* Make sure the returned jobject (local-ref) is deleted on exit */
            OXTJavaAutoLocalRef<jobject> t_result =
                s_env -> GetStaticObjectField(p_class, p_field_id);
            
            OXTJavaObjectRef t_result_value;
            if (!OXTJavaObjectCreateNullable(t_result, t_result_value))
                return false;
            *(static_cast<OXTJavaObjectRef *>(r_result)) = t_result_value;
            return true;
        }
        case kOXTJavaTypeVoid:
        case kOXTJavaTypeUnknown:
            break;
    }
    
    OXTUnreachableReturn(false);
}

static void __JavaJNISetFieldResult(jobject p_instance, jfieldID p_field_id, const void *p_param, OXTJavaType p_field_type)
{
    OXTJavaDoAttachCurrentThread();
    
    switch (p_field_type)
    {
        case kOXTJavaTypeBoolean:
        {
            s_env -> SetBooleanField(p_instance,
                                     p_field_id,
                                     *(static_cast<const jboolean *>(p_param)));
            return;
        }
        case kOXTJavaTypeByte:
        {
            s_env -> SetByteField(p_instance,
                                  p_field_id,
                                  *(static_cast<const jbyte *>(p_param)));
            return;
        }
        case kOXTJavaTypeChar:
        {
            s_env -> SetCharField(p_instance,
                                  p_field_id,
                                  *(static_cast<const jchar *>(p_param)));
            return;
        }
        case kOXTJavaTypeShort:
        {
            s_env -> SetShortField(p_instance,
                                   p_field_id,
                                   *(static_cast<const jshort *>(p_param)));
            return;
        }
        case kOXTJavaTypeInt:
        {
            s_env -> SetIntField(p_instance,
                                 p_field_id,
                                 *(static_cast<const jint *>(p_param)));
            return;
        }
        case kOXTJavaTypeLong:
        {
            s_env -> SetLongField(p_instance,
                                  p_field_id,
                                  *(static_cast<const jlong *>(p_param)));
            return;
        }
        case kOXTJavaTypeFloat:
        {
            s_env -> SetFloatField(p_instance,
                                   p_field_id,
                                   *(static_cast<const jfloat *>(p_param)));
            return;
        }
        case kOXTJavaTypeDouble:
        {
            s_env -> SetDoubleField(p_instance,
                                    p_field_id,
                                    *(static_cast<const jdouble *>(p_param)));
            return;
        }
        case kOXTJavaTypeObject:
        case kOXTJavaTypeArray:
        {
            jobject t_obj = nullptr;
            if (p_param != nullptr)
            {
                OXTJavaObjectRef t_param =
                *(static_cast<const OXTJavaObjectRef *>(p_param));
                
                t_obj = static_cast<jobject>(OXTJavaObjectGetObject(t_param));
            }
            s_env -> SetObjectField(p_instance,
                                    p_field_id,
                                    t_obj);
        }
        case kOXTJavaTypeVoid:
        case kOXTJavaTypeUnknown:
            break;
    }
    
    OXTUnreachable();
}

static void __JavaJNISetStaticFieldResult(jclass p_class, jfieldID p_field_id, const void *p_param, OXTJavaType p_field_type)
{
    OXTJavaDoAttachCurrentThread();
    
    switch (p_field_type)
    {
        case kOXTJavaTypeBoolean:
        {
            s_env -> SetStaticBooleanField(p_class,
                                     p_field_id,
                                     *(static_cast<const jboolean *>(p_param)));
            return;
        }
        case kOXTJavaTypeByte:
        {
            s_env -> SetStaticByteField(p_class,
                                  p_field_id,
                                  *(static_cast<const jbyte *>(p_param)));
            return;
        }
        case kOXTJavaTypeChar:
        {
            s_env -> SetStaticCharField(p_class,
                                  p_field_id,
                                  *(static_cast<const jchar *>(p_param)));
            return;
        }
        case kOXTJavaTypeShort:
        {
            s_env -> SetStaticShortField(p_class,
                                   p_field_id,
                                   *(static_cast<const jshort *>(p_param)));
            return;
        }
        case kOXTJavaTypeInt:
        {
            s_env -> SetStaticIntField(p_class,
                                 p_field_id,
                                 *(static_cast<const jint *>(p_param)));
            return;
        }
        case kOXTJavaTypeLong:
        {
            s_env -> SetStaticLongField(p_class,
                                  p_field_id,
                                  *(static_cast<const jlong *>(p_param)));
            return;
        }
        case kOXTJavaTypeFloat:
        {
            s_env -> SetStaticFloatField(p_class,
                                   p_field_id,
                                   *(static_cast<const jfloat *>(p_param)));
            return;
        }
        case kOXTJavaTypeDouble:
        {
            s_env -> SetStaticDoubleField(p_class,
                                    p_field_id,
                                    *(static_cast<const jdouble *>(p_param)));
            return;
        }
        case kOXTJavaTypeObject:
        case kOXTJavaTypeArray:
        {
            jobject t_obj = nullptr;
            if (p_param != nullptr)
            {
                OXTJavaObjectRef t_param =
                    *(static_cast<const OXTJavaObjectRef *>(p_param));
            
                t_obj = static_cast<jobject>(OXTJavaObjectGetObject(t_param));
            }
            s_env -> SetStaticObjectField(p_class,
                                          p_field_id,
                                          t_obj);
            return;
        }
        case kOXTJavaTypeVoid:
        case kOXTJavaTypeUnknown:
            break;
    }
    
    OXTUnreachable();
}

static bool __JavaJNIConstructorResult(jclass p_class, jmethodID p_method_id, jvalue *p_params, void *r_result)
{
    OXTJavaDoAttachCurrentThread();
    
    /* Make sure the returned jobject (local-ref) is deleted on exit */
    OXTJavaAutoLocalRef<jobject> t_result =
        s_env -> NewObjectA(p_class, p_method_id, p_params);
    
    OXTJavaObjectRef t_result_value;
    if (!OXTJavaObjectCreate(t_result, t_result_value))
        return false;
    *(static_cast<OXTJavaObjectRef *>(r_result)) = t_result_value;

    return true;
}

static bool __JavaJNIGetParams(void **args, OXTTypeInfoRef p_signature, jvalue *&r_params)
{
    uindex_t t_param_count = OXTHandlerTypeInfoGetParameterCount(p_signature);
    
    /* There's no need for any local-ref deletion here as the refs held in the
     * jvalues will be global-refs. */
    OXTAutoArray<jvalue> t_args;
    if (!t_args . New(t_param_count))
        return false;
    
    for (uindex_t i = 0; i < t_param_count; i++)
    {
        OXTTypeInfoRef t_type = OXTHandlerTypeInfoGetParameterType(p_signature, i);
        
        OXTJavaType t_expected;
        if (!__GetExpectedTypeCode(t_type, t_expected))
            return false;
        
        switch (t_expected)
        {
            case kOXTJavaTypeArray:
            case kOXTJavaTypeObject:
            {
                OXTJavaObjectRef t_obj = *(static_cast<OXTJavaObjectRef *>(args[i]));
                if (t_obj == nullptr)
                {
                    t_args[i] . l = nullptr;
                }
                else
                {
                    t_args[i] . l =
                        static_cast<jobject>(OXTJavaObjectGetObject(t_obj));
                }
                break;
            }
            case kOXTJavaTypeBoolean:
                t_args[i].z = *(static_cast<jboolean *>(args[i]));
                break;
            case kOXTJavaTypeByte:
                t_args[i].b = *(static_cast<jbyte *>(args[i]));
                break;
            case kOXTJavaTypeChar:
                t_args[i].c = *(static_cast<jchar *>(args[i]));
                break;
            case kOXTJavaTypeShort:
                t_args[i].s = *(static_cast<jshort *>(args[i]));
                break;
            case kOXTJavaTypeInt:
                t_args[i].i = *(static_cast<jint *>(args[i]));
                break;
            case kOXTJavaTypeLong:
                t_args[i].j = *(static_cast<jlong *>(args[i]));
                break;
            case kOXTJavaTypeFloat:
                t_args[i].f = *(static_cast<jfloat *>(args[i]));
                break;
            case kOXTJavaTypeDouble:
                t_args[i].d = *(static_cast<jdouble *>(args[i]));
                break;
            case kOXTJavaTypeVoid:
            case kOXTJavaTypeUnknown:
                OXTUnreachableReturn(false);
        }
    }
    
    t_args . Take(r_params, t_param_count);
    return true;
}

static bool OXTJavaClassNameToPathString(OXTNameRef p_class_name, OXTStringRef& r_string)
{
    OXTAutoStringRef t_escaped;
    if (!OXTStringMutableCopy(OXTNameGetString(p_class_name), &t_escaped))
        return false;
    
    if (!OXTStringFindAndReplaceChar(*t_escaped, '.', '/', kOXTStringOptionCompareExact))
        return false;
    
    return OXTStringCopy(*t_escaped, r_string);
}

static jclass OXTJavaPrivateFindClass(OXTNameRef p_class_name)
{
    // (The engine's own classes and those that an app brings, where the
    // system's class loader does not know them)
    jclass t_own_class;
    if (!OXTJavaMachineFindOwnClass(s_env, p_class_name, t_own_class))
        return nullptr;
    if (t_own_class != nullptr)
        return t_own_class;
    
    OXTAutoStringRef t_class_path;
    if (!OXTJavaClassNameToPathString(p_class_name, &t_class_path))
        return nullptr;
    
    OXTAutoStringRefAsCString t_class_cstring;
    if (!t_class_cstring.Lock(*t_class_path))
        return nullptr;
    
    return s_env->FindClass(*t_class_cstring);
}

static bool __OXTJavaIsHandlerSuitableForListener(OXTNameRef p_class_name, OXTValueRef p_handlers)
{
    /* This handler only manipulates java objects locally, so all jobject
     * (local-refs) are held in auto class instances. */
    
    OXTJavaAutoLocalRef<jclass> t_class_class = s_env->FindClass("java/lang/Class");
    jmethodID t_get_methods = s_env->GetMethodID(t_class_class, "getMethods",
                                                 "()[Ljava/lang/reflect/Method;");
    
    OXTJavaAutoLocalRef<jclass> t_class = OXTJavaPrivateFindClass(p_class_name);
    
    OXTJavaAutoLocalRef<jobjectArray> t_methods =
        static_cast<jobjectArray>(s_env->CallObjectMethod(t_class,
                                                          t_get_methods));

    OXTJavaAutoLocalRef<jclass> t_method_class =
        s_env->FindClass("java/lang/reflect/Method");
    
    jmethodID t_get_parameters = s_env->GetMethodID(t_method_class,
                                                    "getParameterTypes",
                                                    "()[Ljava/lang/Class;");
    
    jmethodID t_get_return =  s_env->GetMethodID(t_method_class,
                                                 "getReturnType",
                                                 "()Ljava/lang/Class;");
    
    OXTJavaAutoLocalRef<jclass> t_void_class = s_env->FindClass("java/lang/Void");
    jfieldID t_void_type_field = s_env->GetStaticFieldID(t_void_class,
                                               "TYPE",
                                               "Ljava/lang/Class;");
    OXTJavaAutoLocalRef<jobject> t_void_type =
        s_env-> GetStaticObjectField(t_void_class, t_void_type_field);
    
    
    // Lambda to check if a handler is suitable for the given method
    auto t_check_handler = [&](OXTHandlerRef p_handler, jobject p_method)
    {
        OXTTypeInfoRef t_type_info = OXTValueGetTypeInfo(p_handler);

        // Ensure all callback handler parameters are of JavaObject type
        uindex_t t_param_count = OXTHandlerTypeInfoGetParameterCount(t_type_info);
        
        for (uindex_t i = 0; i < t_param_count; ++i)
        {
            if (!__OXTTypeInfoConformsToJavaType(OXTHandlerTypeInfoGetParameterType(t_type_info, i),
                                                kOXTJavaTypeObject))
            {
                return OXTErrorCreateAndThrowWithMessage(kOXTJavaInterfaceCallbackSignatureErrorTypeInfo,
                                                        OXTSTR("Callback handler %{handler} parameters must conform to JObject type"),
                                                        "handler", p_handler,
                                                        nullptr);
            }
        }
        
        // Ensure the correct number of parameters
        OXTJavaAutoLocalRef<jobjectArray> t_params =
            static_cast<jobjectArray>(s_env->CallObjectMethod(p_method,
                                                              t_get_parameters));
        uindex_t t_expected_param_count =
            static_cast<uindex_t>(s_env->GetArrayLength(t_params));
        if (t_param_count != t_expected_param_count)
        {
            OXTAutoNumberRef t_exp;
            if (!OXTNumberCreateWithUnsignedInteger(t_expected_param_count,
                                                   &t_exp))
                return false;
            
            return OXTErrorCreateAndThrowWithMessage(kOXTJavaInterfaceCallbackSignatureErrorTypeInfo,
                                                    OXTSTR("Wrong number of parameters for callback handler %{handler}: expected %{number}"),
                                                    "handler", p_handler,
                                                    "number", *t_exp,
                                                    nullptr);
        }

        OXTJavaAutoLocalRef<jobject> t_return_class =
            s_env->CallObjectMethod(p_method, t_get_return);
        OXTTypeInfoRef t_return_type = OXTHandlerTypeInfoGetReturnType(t_type_info);
        
        // Check the return types match
        if (s_env->IsSameObject(t_return_class, t_void_type))
        {
            if (t_return_type == kOXTNullTypeInfo)
                return true;
        }
        else
        {
            if (__OXTTypeInfoConformsToJavaType(t_return_type,
                                               kOXTJavaTypeObject))
                return true;
        }
        
        return OXTErrorCreateAndThrowWithMessage(kOXTJavaInterfaceCallbackSignatureErrorTypeInfo,
                                                OXTSTR("Mismatched return parameter for callback handler %{handler}"),
                                                "handler", p_handler,
                                                nullptr);
    };

    uindex_t t_num_methods = s_env->GetArrayLength(t_methods);
    if (t_num_methods == 0)
    {
        return OXTErrorCreateAndThrowWithMessage(kOXTJavaInterfaceCallbackSignatureErrorTypeInfo,
                                                OXTSTR("Target interface has no callback methods"),
                                                nullptr);
    }
    
    if (OXTValueGetTypeCode(p_handlers) == kOXTValueTypeCodeArray)
    {
        // Collect all the method names of this interface
        jmethodID t_get_method_name = s_env->GetMethodID(t_method_class,
                                                         "getName",
                                                         "()Ljava/lang/String;");
        OXTAutoStringRefArray t_names;
        for (uindex_t i = 0; i < t_num_methods; i++)
        {
            jobject t_object = s_env->GetObjectArrayElement(t_methods, i);
            jstring t_name =
                static_cast<jstring>(s_env->CallObjectMethod(t_object,
                                                             t_get_method_name));
            OXTAutoStringRef t_name_stringref;
            if (!__OXTJavaStringFromJString(t_name, &t_name_stringref))
                return false;
            
            if (!t_names.Push(*t_name_stringref))
                return false;
        }
        
        // Array of handlers for interface proxy
        uintptr_t t_iterator = 0;
        OXTNameRef t_key;
        OXTValueRef t_value;
        while (OXTArrayIterate(static_cast<OXTArrayRef>(p_handlers),
                             t_iterator, t_key, t_value))
        {
            OXTStringRef t_match = nullptr;
            uindex_t j = 0;
            for (; j < t_names.Size(); j++)
            {
                if (OXTStringIsEqualTo(OXTNameGetString(t_key),
                                      t_names[j],
                                      kOXTStringOptionCompareCaseless))
                {
                    t_match = t_names[j];
                    break;
                }
            }
            if (t_match == nullptr)
            {
                // No method with matching name found
                return OXTErrorCreateAndThrowWithMessage(kOXTJavaInterfaceCallbackSignatureErrorTypeInfo,
                                                        OXTSTR("No callback method with name %{name}"),
                                                        "name", t_key,
                                                        nullptr);
            }
            
            // If we get here, we have a matching name, so check the handler
            if (!t_check_handler(static_cast<OXTHandlerRef>(t_value),
                                 s_env->GetObjectArrayElement(t_methods, j)))
                return false;
        }
        
        // If we get here, then all handlers were assigned to valid callbacks
        // in the interface
        return true;
        
    }
    else if (OXTValueGetTypeCode(p_handlers) == kOXTValueTypeCodeHandler)
    {
        // Only one handler provided - ensure there is only one callback
        if (t_num_methods != 1)
        {
            return OXTErrorCreateAndThrowWithMessage(kOXTJavaInterfaceCallbackSignatureErrorTypeInfo,
                                                    OXTSTR("Ambiguous callback assignment - target interface has multiple callback methods"),
                                                    nullptr);
        }
        
        return t_check_handler(static_cast<OXTHandlerRef>(p_handlers),
                               s_env->GetObjectArrayElement(t_methods, 0));
    }

    // Value was not of correct type
    return false;
}

bool OXTJavaCreateInterfaceProxy(OXTNameRef p_class_name, OXTTypeInfoRef p_signature, void *p_method_id, void *r_result, void **p_args, uindex_t p_arg_count)
{
    if (OXTHandlerTypeInfoGetParameterCount(p_signature) != 1)
        return false;
    
    OXTValueRef t_handlers = *(static_cast<OXTValueRef *>(p_args[0]));
    
    if (!__OXTJavaIsHandlerSuitableForListener(p_class_name, t_handlers))
    {
        return false;
    }
    
    /* Make sure the LCB internal class local-ref is deleted on exit */
    OXTJavaAutoLocalRef<jclass> t_inv_handler_class =
        OXTJavaPrivateFindClass(OXTNAME("com.runrev.android.LCBInvocationHandler"));

    jmethodID t_method = static_cast<jmethodID>(p_method_id);
    
    /* Make sure the interface class local-ref is deleted on exit */
    OXTJavaAutoLocalRef<jclass> t_interface =
        OXTJavaPrivateFindClass(p_class_name);
    
    jlong t_handler = reinterpret_cast<jlong>(OXTValueRetain(t_handlers));
    
    /* Make sure the proxy object local-ref is deleted on exit */
    OXTJavaAutoLocalRef<jobject> t_proxy =
        s_env->CallStaticObjectMethod(t_inv_handler_class,
                                      t_method,
                                      static_cast<jclass>(t_interface),
                                      t_handler);
    
    
    OXTJavaObjectRef t_result_value;
    bool t_success = OXTJavaObjectCreateNullable(t_proxy, t_result_value);
    if (t_success)
    {
        *(static_cast<OXTJavaObjectRef *>(r_result)) = t_result_value;
    }
    
    return t_success;
}

bool OXTJavaPrivateCallJNIMethodOnEnv(void *p_env, OXTNameRef p_class_name, void *p_method_id, int p_call_type, OXTTypeInfoRef p_signature, void *r_return, void **p_args, uindex_t p_arg_count)
{
    JNIEnv *t_old_env;
    t_old_env = s_env;
    s_env = (JNIEnv *)p_env;
    bool t_success = OXTJavaPrivateCallJNIMethod(p_class_name, p_method_id, p_call_type, p_signature, r_return, p_args, p_arg_count);
    s_env = t_old_env;
    return t_success;
}

bool OXTJavaPrivateCallJNIMethod(OXTNameRef p_class_name, void *p_method_id, int p_call_type, OXTTypeInfoRef p_signature, void *r_return, void **p_args, uindex_t p_arg_count)
{
    if (p_method_id == nullptr)
        return false;
    
    uindex_t t_param_count = OXTHandlerTypeInfoGetParameterCount(p_signature);
    
    OXTJavaType t_return_type;
    if (!__GetExpectedTypeCode(OXTHandlerTypeInfoGetReturnType(p_signature), t_return_type))
        return false;
    
    /* Any refs in the jvalue array here are global-refs (as they come from
     * OXTJavaObject values) so they don't need to be managed. */
    jvalue *t_params = nullptr;
    if (p_call_type != OXTJavaCallTypeInterfaceProxy &&
        !__JavaJNIGetParams(p_args, p_signature, t_params))
        return false;
    
    switch (p_call_type)
    {
        case OXTJavaCallTypeInterfaceProxy:
            OXTAssert(t_return_type == kOXTJavaTypeObject);
            if (!OXTJavaCreateInterfaceProxy(p_class_name, p_signature,
                                            p_method_id, r_return,
                                            p_args, p_arg_count))
                return false;
            break;
            
        // JavaJNI...Result functions only return false due to memory
        // allocation failures. If they succeed, fall through the switch
        // statement and check the JNIEnv for exceptions.
        case OXTJavaCallTypeConstructor:
        {
            OXTAssert(t_return_type == kOXTJavaTypeObject);
            /* Make sure the target class local-ref is deleted on exit */
            OXTJavaAutoLocalRef<jclass> t_target_class =
                OXTJavaPrivateFindClass(p_class_name);
            if (!__JavaJNIConstructorResult(t_target_class,
                                            static_cast<jmethodID>(p_method_id),
                                            &t_params[0],
                                            r_return))
                return false;
            
            break;
        }
        case OXTJavaCallTypeInstance:
        {
            // Java object on which to call instance method should always be first argument.
            OXTAssert(t_param_count > 0);
            jobject t_instance = t_params[0].l;
            if (t_param_count > 1)
            {
                if (!__JavaJNIInstanceMethodResult(t_instance,
                                                   static_cast<jmethodID>(p_method_id),
                                                   &t_params[1],
                                                   t_return_type,
                                                   r_return))
                    return false;
            }
            else
            {
                if (!__JavaJNIInstanceMethodResult(t_instance,
                                                   static_cast<jmethodID>(p_method_id),
                                                   nullptr,
                                                   t_return_type,
                                                   r_return))
                    return false;
            }
            break;
        }
        case OXTJavaCallTypeStatic:
        {
            /* Make sure the target class local-ref is deleted on exit */
            OXTJavaAutoLocalRef<jclass> t_target_class =
                OXTJavaPrivateFindClass(p_class_name);
            if (! __JavaJNIStaticMethodResult(t_target_class,
                                              static_cast<jmethodID>(p_method_id),
                                              t_params, t_return_type,
                                              r_return))
                return false;
            
            break;
        }
        case OXTJavaCallTypeNonVirtual:
        {
            OXTAssert(t_param_count > 0);
            jobject t_instance = t_params[0].l;
            /* Make sure the target class local-ref is deleted on exit */
            OXTJavaAutoLocalRef<jclass> t_target_class =
                OXTJavaPrivateFindClass(p_class_name);
            if (t_param_count > 1)
            {
                if (!__JavaJNINonVirtualMethodResult(t_instance,
                                                    t_target_class,
                                                    static_cast<jmethodID>(p_method_id),
                                                    &t_params[1],
                                                    t_return_type,
                                                    r_return))
                    return false;
            }
            else
            {
                if (!__JavaJNINonVirtualMethodResult(t_instance,
                                                     t_target_class,
                                                     static_cast<jmethodID>(p_method_id),
                                                     nullptr,
                                                     t_return_type,
                                                     r_return))
                    return false;
            }
            break;
        }
        case OXTJavaCallTypeGetter:
        case OXTJavaCallTypeSetter:
        {
            OXTAssert(t_param_count > 0);
            jobject t_instance = t_params[0].l;
            
            if (p_call_type == OXTJavaCallTypeGetter)
            {
                if (!__JavaJNIGetFieldResult(t_instance,
                                             static_cast<jfieldID>(p_method_id),
                                             t_return_type,
                                             r_return))
                    return false;

                break;
            }
            
            OXTJavaType t_field_type;
            if (!__GetExpectedTypeCode(OXTHandlerTypeInfoGetParameterType(p_signature, 1),
                                       t_field_type))
                return false;
            
            __JavaJNISetFieldResult(t_instance,
                                    static_cast<jfieldID>(p_method_id),
                                    &t_params[1],
                                    t_field_type);
            break;
        }
        case OXTJavaCallTypeStaticGetter:
        case OXTJavaCallTypeStaticSetter:
        {
            /* Make sure the target class local-ref is deleted on exit */
            OXTJavaAutoLocalRef<jclass> t_target_class =
                OXTJavaPrivateFindClass(p_class_name);
            if (p_call_type == OXTJavaCallTypeStaticGetter)
            {
                if (!__JavaJNIGetStaticFieldResult(t_target_class,
                                                   static_cast<jfieldID>(p_method_id),
                                                   t_return_type,
                                                   r_return))
                    return false;
                
                break;
            }
            
            OXTJavaType t_field_type;
            if (!__GetExpectedTypeCode(OXTHandlerTypeInfoGetParameterType(p_signature, 1),
                                       t_field_type))
                return false;
            
            __JavaJNISetStaticFieldResult(t_target_class,
                                          static_cast<jfieldID>(p_method_id),
                                          &t_params[0],
                                          t_field_type);
            break;
        }
        default:
            OXTUnreachableReturn(false);
    }

	/* In the event the method called resulted in engine callbacks that may have
	 * altered s_env we need to ensure we are making calls on the correct
	 * environment */
	OXTJavaDoAttachCurrentThread();
    
    // If we got here there were no memory errors. Check the JNI Env for
    // exceptions
    if (s_env -> ExceptionCheck() == JNI_TRUE)
    {
#ifdef _DEBUG
        s_env -> ExceptionDescribe();
#endif
        
        // Failure to clear the exception causes a crash when the JNI is
        // next used.
        s_env -> ExceptionClear();
        return OXTJavaPrivateErrorThrow(kOXTJavaNativeMethodCallErrorTypeInfo);
    }
    
    return true;
}

bool OXTJavaPrivateObjectDescribe(OXTValueRef p_value, OXTStringRef &r_desc)
{
    OXTJavaObjectRef t_obj = static_cast<OXTJavaObjectRef>(p_value);
    
    OXTAutoStringRef t_class_name;
    if (!OXTJavaPrivateGetJObjectClassName(t_obj, &t_class_name))
        return false;
    
    void *t_object = OXTJavaObjectGetObject(t_obj);
    
    return OXTStringFormat(r_desc, "<java: %@ - address: %p>", *t_class_name, t_object);
}

bool OXTJavaPrivateConvertStringRefToJString(OXTStringRef p_string, OXTJavaObjectRef &r_object)
{
    jstring t_string;
    if (!__OXTJavaStringToJString(p_string, t_string))
        return false;
    
    /* Make sure the created (localref) jobject is deleted on return */
    OXTJavaAutoLocalRef<jstring> t_held_string = t_string;
    
    return OXTJavaObjectCreate(t_held_string, r_object);
}

bool OXTJavaPrivateConvertJStringToStringRef(OXTJavaObjectRef p_object, OXTStringRef &r_string)
{
    auto t_string = static_cast<jstring>(OXTJavaObjectGetObject(p_object));
    return __OXTJavaStringFromJString(t_string, r_string);
}

bool OXTJavaPrivateConvertDataRefToJByteArray(OXTDataRef p_data, OXTJavaObjectRef &r_object)
{
    jbyteArray t_array;
    if (!__OXTJavaDataToJByteArray(p_data, t_array))
        return false;
    
    /* Make sure the created (localref) jobject is deleted on return */
    OXTJavaAutoLocalRef<jbyteArray> t_held_array = t_array;
    
    return OXTJavaObjectCreate(t_held_array, r_object);
}

bool OXTJavaPrivateConvertJByteArrayToDataRef(OXTJavaObjectRef p_object, OXTDataRef &r_data)
{
    auto t_data = static_cast<jbyteArray>(OXTJavaObjectGetObject(p_object));
    return __OXTJavaDataFromJByteArray(t_data, r_data);
}

bool OXTJavaPrivateGetJObjectClassName(OXTJavaObjectRef p_object, OXTStringRef &r_name)
{
    jobject t_object = static_cast<jobject>(OXTJavaObjectGetObject(p_object));
    
    /* Make sure the created (localref) jobject is deleted on return */
    OXTJavaAutoLocalRef<jstring> t_class_name =
        OXTJavaGetJObjectClassName(t_object);
    
    return __OXTJavaStringFromJString(t_class_name, r_name);
}

void* OXTJavaPrivateGetMethodId(OXTNameRef p_class_name, OXTStringRef p_method_name, OXTStringRef p_arguments, OXTStringRef p_return, int p_call_type)
{
    OXTAutoStringRefAsCString t_method_cstring, t_return_cstring;
    if (!t_method_cstring . Lock(p_method_name) || !t_return_cstring . Lock(p_return))
        return nullptr;
    
    OXTJavaDoAttachCurrentThread();
    
    /* Make sure the created (localref) jobject is deleted on return */
    OXTJavaAutoLocalRef<jclass> t_java_class =
        OXTJavaPrivateFindClass(p_class_name);
    
    void *t_id = nullptr;
    if (t_java_class != nullptr)
    {
        switch (p_call_type)
        {
            case OXTJavaCallTypeInstance:
            case OXTJavaCallTypeNonVirtual:
            case OXTJavaCallTypeStatic:
            {
                OXTAutoStringRef t_sig;
                if (!OXTStringCreateWithStrings(&t_sig, p_arguments, p_return))
                    return nullptr;
                
                OXTAutoStringRefAsCString t_signature_cstring;
                if (!t_signature_cstring . Lock(*t_sig))
                    return nullptr;
                
                if (p_call_type == OXTJavaCallTypeStatic)
                {
                    t_id = s_env->GetStaticMethodID(t_java_class, *t_method_cstring, *t_signature_cstring);
                    break;
                }
                
                t_id = s_env->GetMethodID(t_java_class, *t_method_cstring, *t_signature_cstring);
                break;
            }
            case OXTJavaCallTypeConstructor:
            {
                // Constructors are called with a void return type, and using
                // the method name <init>
                OXTAutoStringRef t_sig;
                if (!OXTStringFormat(&t_sig, "%@%s", p_arguments, "V"))
                    return nullptr;
            
                OXTAutoStringRefAsCString t_signature_cstring;
                if (!t_signature_cstring . Lock(*t_sig))
                    return nullptr;
    
                t_id = s_env->GetMethodID(t_java_class, "<init>", *t_signature_cstring);
                break;
            }
            case OXTJavaCallTypeInterfaceProxy:
            {
                /* Make sure the created (localref) jobject is deleted on return */
                OXTJavaAutoLocalRef<jclass> t_inv_handler_class =
                    OXTJavaPrivateFindClass(OXTNAME("com.runrev.android.LCBInvocationHandler"));
                
                t_id = s_env->GetStaticMethodID(t_inv_handler_class,
                                                "getProxy",
                                                "(Ljava/lang/Class;J)Ljava/lang/Object;");
                break;
            }
            case OXTJavaCallTypeGetter:
                t_id = s_env -> GetFieldID(t_java_class, *t_method_cstring, *t_return_cstring);
                break;
            case OXTJavaCallTypeStaticGetter:
                t_id = s_env -> GetStaticFieldID(t_java_class, *t_method_cstring, *t_return_cstring);
                break;
                
            case OXTJavaCallTypeStaticSetter:
            case OXTJavaCallTypeSetter:
            {
                // Remove brackets from arg string to find field type
                OXTAutoStringRef t_args;
                if (!__RemoveSurroundingParentheses(p_arguments, &t_args))
                    return nullptr;
                
                OXTAutoStringRefAsCString t_signature_cstring;
                if (!t_signature_cstring . Lock(*t_args))
                    return nullptr;
                
                if (p_call_type == OXTJavaCallTypeSetter)
                {
                    t_id = s_env -> GetFieldID(t_java_class, *t_method_cstring, *t_signature_cstring);
                    break;
                }
                t_id = s_env -> GetStaticFieldID(t_java_class, *t_method_cstring, *t_signature_cstring);
                break;
            }
        }
    }
 
    // If we got here there were no memory errors. Check the JNI Env for
    // exceptions
    if (s_env -> ExceptionCheck() == JNI_TRUE)
    {
#ifdef _DEBUG
        s_env -> ExceptionDescribe();
#endif
        
        // Failure to clear the exception causes a crash when the JNI is
        // next used.
        s_env -> ExceptionClear();
        OXTJavaPrivateErrorThrow(kOXTJavaNativeMethodCallErrorTypeInfo);
        return nullptr;
    }
    return t_id;
}

void OXTJavaPrivateDestroyObject(OXTJavaObjectRef p_object)
{
    OXTJavaDoAttachCurrentThread();
    
    jobject t_obj = static_cast<jobject>(OXTJavaObjectGetObject(p_object));
    
    s_env -> DeleteGlobalRef(t_obj);
}

jobject OXTJavaPrivateDoNativeListenerCallback(jlong p_handler, jstring p_method_name, jobjectArray p_args)
{
    OXTJavaDoAttachCurrentThread();
    
    OXTAutoStringRef t_method_name;
    if (!__OXTJavaStringFromJString(p_method_name, &t_method_name))
        return nullptr;
 
    OXTValueRef t_handler = nullptr;
    OXTValueRef t_handlers = reinterpret_cast<OXTValueRef>(p_handler);
    if (OXTValueGetTypeCode(t_handlers) == kOXTValueTypeCodeArray)
    {
        // Array of handlers for interface proxy
        OXTNewAutoNameRef t_key;
        if (!OXTNameCreate(*t_method_name, &t_key) ||
            !OXTArrayFetchValue(static_cast<OXTArrayRef>(t_handlers),
                              false, *t_key, t_handler) ||
            OXTValueGetTypeCode(t_handler) != kOXTValueTypeCodeHandler)
        {
            t_handler = nullptr;
        }
    }
    else
    {
        OXTAssert(OXTValueGetTypeCode(t_handlers) == kOXTValueTypeCodeHandler);
        // Single handler for listener interface
        t_handler = t_handlers;
    }
    
    if (t_handler == nullptr)
    {
        OXTErrorThrowGenericWithMessage(OXTSTR("callback handler not found for listener method %{method}"),
                                       "method", *t_method_name, nullptr);
        return nullptr;
    }

    // We have an LCB handler, so just invoke with the args.
    OXTAutoValueRef t_result;
    OXTAutoProperListRef t_list;
    if (!__OXTJavaProperListFromJObjectArray(p_args, &t_list))
        return nullptr;
    
    OXTProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(*t_list, t_mutable_list))
        return nullptr;
	
	/* The handler is run on the script thread and could call code which executes
	 * OXTJavaDoAttachCurrentThread() so we must ensure s_env is reset correctly for the
	 * current thread */
	JNIEnv *t_old_env;
	t_old_env = s_env;
	OXTErrorRef t_error =
        OXTHandlerTryToExternalInvokeWithList(static_cast<OXTHandlerRef>(t_handler),
                                             t_mutable_list, &t_result);
	s_env = t_old_env;
	
    jobject t_return = nullptr;
    if (*t_result != nil)
    {
        if (OXTValueGetTypeCode(*t_result) != kOXTValueTypeCodeNull)
        {
            OXTTypeInfoRef t_return_type = OXTValueGetTypeInfo(*t_result);
            OXTAssert(__OXTTypeInfoConformsToJavaType(t_return_type,
                                                    kOXTJavaTypeObject));
            t_return = static_cast<jobject>
                (OXTJavaObjectGetObject(static_cast<OXTJavaObjectRef>
                                       (*t_result)));
        }
    }
    OXTValueRelease(t_mutable_list);
    
    if (t_error != nil)
        OXTErrorThrow(t_error);
    
    /* The return value will be a global ref which might well get deleted when
     * the t_result value is released, so create a new local-ref here - which is
     * what is expected as this method is called to return a jobject to a native
     * method call into C. */
    return s_env->NewLocalRef(t_return);
}
#else

OXTStringRef OXTJavaPrivateInitialiseFailure()
{
    return nullptr;
}

bool initialise_jvm()
{

    return true;
}

void finalise_jvm()
{
}

bool OXTJavaPrivateCallJNIMethod(OXTNameRef p_class_name, void *p_method_id, int p_call_type, OXTTypeInfoRef p_signature, void *r_return, void **p_args, uindex_t p_arg_count)
{
    return false;
}

bool OXTJavaPrivateObjectDescribe(OXTValueRef p_value, OXTStringRef &r_desc)
{
    return OXTStringFormat (r_desc, "<java: %s>", "not supported");
}

bool OXTJavaPrivateConvertStringRefToJString(OXTStringRef p_string, OXTJavaObjectRef &r_object)
{
    return false;
}

bool OXTJavaPrivateConvertJStringToStringRef(OXTJavaObjectRef p_object, OXTStringRef &r_string)
{
    return false;
}

bool OXTJavaPrivateConvertDataRefToJByteArray(OXTDataRef p_string, OXTJavaObjectRef &r_object)
{
    return false;
}

bool OXTJavaPrivateConvertJByteArrayToDataRef(OXTJavaObjectRef p_object, OXTDataRef &r_string)
{
    return false;
}

void* OXTJavaPrivateGetMethodId(OXTNameRef p_class_name, OXTStringRef p_method_name, OXTStringRef p_arguments, OXTStringRef p_return, int p_call_type)
{
    return nullptr;
}

void OXTJavaPrivateDestroyObject(OXTJavaObjectRef p_object)
{
    // no op
}

bool OXTJavaPrivateGetJObjectClassName(OXTJavaObjectRef p_object, OXTStringRef &r_name)
{
    return false;
}

void* OXTJavaPrivateGlobalRef(void *p_object)
{
    return p_object;
}
#endif
