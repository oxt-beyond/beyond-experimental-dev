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

#ifndef __MBLANDROIDJAVA_H__
#define __MBLANDROIDJAVA_H__


#include <jni.h>


typedef enum
{
    kOXTJavaTypeUnknown,
    kOXTJavaTypeVoid,
    
    // basic types
    kOXTJavaTypeBoolean,
    kOXTJavaTypeByte,
    kOXTJavaTypeChar,
    kOXTJavaTypeShort,
    kOXTJavaTypeInt,
    kOXTJavaTypeLong,
    kOXTJavaTypeFloat,
    kOXTJavaTypeDouble,
    
    kOXTJavaTypeObject,
    
    // specialized return types
    kOXTJavaTypeCString,
    kOXTJavaTypeUtf8CString,
    kOXTJavaTypeOXTString,
    kOXTJavaTypeOXTStringUnicode,
	kOXTJavaTypeOXTStringRef,
    kOXTJavaTypeByteArray,
    kOXTJavaTypeList,
    kOXTJavaTypeMap, // MM-2012-02-22: Added ability to create Java maps
    
    // special retuyrn types used by OXTValueRef
    kOXTJavaTypeObjectArray,
    kOXTJavaTypeBooleanRef,
    kOXTJavaTypeNumberRef,
    kOXTJavaTypeOXTValueRef,
} OXTJavaType;

typedef struct
{
    char *signature;
    
    OXTJavaType return_type;
    
    jvalue *params;
    bool *delete_param;
    uint32_t param_count;
    
} OXTJavaMethodParams;

JNIEnv *OXTJavaGetThreadEnv();
JNIEnv *OXTJavaAttachCurrentThread();
void OXTJavaDetachCurrentThread();

bool OXTJavaStringFromNative(JNIEnv *env, const OXTString *p_string, jstring &r_java_string);
bool OXTJavaStringFromUnicode(JNIEnv *env, const OXTString *p_string, jstring &r_java_string);
bool OXTJavaStringToUnicode(JNIEnv *env, jstring p_java_string, unichar_t *&r_unicode, uint32_t &r_length);
bool OXTJavaStringToNative(JNIEnv *env, jstring p_java_string, char *&r_native);
bool OXTJavaStringToUTF8(JNIEnv *env, jstring p_java_string, char *&r_utf_8);
bool OXTJavaStringToStringRef(JNIEnv *env, jstring p_java_string, OXTStringRef& r_stringref);
bool OXTJavaStringFromStringRef(JNIEnv *env, OXTStringRef p_string, jstring &r_java_string);
bool OXTJavaByteArrayFromDataRef(JNIEnv *env, OXTDataRef p_data, jbyteArray &r_byte_array);
bool OXTJavaByteArrayToDataRef(JNIEnv *env, jbyteArray p_byte_array, OXTDataRef& r_data);

// PM-2015-02-18: [[ Bug 14489 ]] Create/Delete global refs for statics
bool OXTJavaInitialize(JNIEnv *env);
void OXTJavaFinalize(JNIEnv *env);

bool OXTJavaInitList(JNIEnv *env, jobject&);
bool OXTJavaFreeList(JNIEnv *env, jobject);
bool OXTJavaListAppendObject(JNIEnv *env, jobject, jobject);
bool OXTJavaListAppendStringRef(JNIEnv *env, jobject p_list, OXTStringRef p_string);

bool OXTJavaInitMap(JNIEnv *env, jobject &r_map);
bool OXTJavaFreeMap(JNIEnv *env, jobject p_map);
bool OXTJavaMapPutObjectToObject(JNIEnv *env, jobject p_map, jobject p_key, jobject p_value);
bool OXTJavaMapPutStringToObject(JNIEnv *env, jobject p_map, OXTStringRef p_key, jobject p_value);
bool OXTJavaMapFromArrayRef(JNIEnv *p_env, OXTArrayRef p_array, jobject &r_object);
bool OXTJavaMapToArrayRef(JNIEnv *p_env, jobject p_map, OXTArrayRef &r_array);

typedef bool (*OXTJavaMapCallback)(JNIEnv *env, OXTNameRef p_key, jobject p_value, void *p_context);
bool OXTJavaIterateMap(JNIEnv *env, jobject p_map, OXTJavaMapCallback p_callback, void *p_context);

bool OXTJavaConvertParameters(JNIEnv *env, const char *p_signature, va_list p_args, OXTJavaMethodParams *&r_params, bool p_global_refs = false);
void OXTJavaMethodParamsFree(JNIEnv *env, OXTJavaMethodParams *p_params, bool p_global_refs);

void OXTJavaColorToComponents(uint32_t p_color, uint16_t &r_red, uint16_t &r_green, uint16_t &r_blue, uint16_t &r_alpha);

bool OXTJavaBooleanFromBooleanRef(JNIEnv *p_env, OXTBooleanRef p_value, jobject& r_object);
bool OXTJavaBooleanToBooleanRef(JNIEnv *p_env, jobject p_object, OXTBooleanRef& r_value);
bool OXTJavaNumberFromNumberRef(JNIEnv *p_env, OXTNumberRef p_value, jobject& r_object);
bool OXTJavaNumberToNumberRef(JNIEnv *p_env, jobject p_object, OXTNumberRef& r_value);
bool OXTJavaArrayFromArrayRef(JNIEnv *p_env, OXTArrayRef p_value, jobjectArray& r_object);
bool OXTJavaArrayToArrayRef(JNIEnv *p_env, jobjectArray p_object, OXTArrayRef& r_value);
bool OXTJavaObjectFromValueRef(JNIEnv *p_env, OXTValueRef p_value, jobject& r_object);
bool OXTJavaObjectToValueRef(JNIEnv *p_env, jobject p_object, OXTValueRef &r_value);

// Between the characters of the engine's own text (Latin 1) and Unicode. How many there are, or fit
// (without a buffer: how many there would be)
uint32_t NativeToUnicode(const char *p_string, uint32_t p_string_length, unichar_t *p_buffer, uint32_t p_buffer_length);
uint32_t UnicodeToNative(const unichar_t *p_string, uint32_t p_string_length, char *p_buffer, uint32_t p_buffer_length);

#endif //__MBLANDROIDJAVA_H__
