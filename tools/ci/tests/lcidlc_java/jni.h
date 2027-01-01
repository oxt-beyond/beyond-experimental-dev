/* Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/* A pretend Java for lcidlc_support.cpp: as much of Java's interface for native
   code as lcidlc/src/Support.mm uses. It is as strict as Android is with an app
   that is being tested: a null where there must be an object, a call while an
   exception waits, and text that is not Java's own UTF-8 are faults. What is
   lent out must come back. */

#ifndef LCIDLC_PRETEND_JNI_H
#define LCIDLC_PRETEND_JNI_H

#include <stdint.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#define JNIEXPORT
#define JNICALL
#define JNI_TRUE 1
#define JNI_FALSE 0
#define JNI_ABORT 2
#define JNI_VERSION_1_2 0x00010002

typedef uint8_t jboolean;
typedef int8_t jbyte;
typedef uint16_t jchar;
typedef int32_t jint;
typedef int64_t jlong;
typedef double jdouble;
typedef jint jsize;

class _jobject
{
public:
	std::string class_name;
	std::vector<jchar> units;
	std::vector<jbyte> bytes;
	std::vector<_jobject *> objects;
	double number = 0;
};
class _jclass : public _jobject {};
class _jstring : public _jobject {};
class _jthrowable : public _jobject {};
class _jbyteArray : public _jobject {};
class _jobjectArray : public _jobject {};
typedef _jobject *jobject;
typedef _jclass *jclass;
typedef _jstring *jstring;
typedef _jthrowable *jthrowable;
typedef _jbyteArray *jbyteArray;
typedef _jobjectArray *jobjectArray;
typedef struct _jmethodID { std::string name; } *jmethodID;

struct JNIEnv
{
	/* How much is lent out */
	int lent = 0, global = 0;
	/* How often something was made to last, and run */
	int calls = 0, runs = 0;
	_jthrowable *waiting = NULL;
	_jthrowable exception;
	std::map<std::string, _jclass> classes;
	std::map<std::string, _jmethodID> methods;

	void Throw() { waiting = &exception; }
	bool IsWell(bool p_has_all)
	{
		if (waiting != NULL)
			Fault("Java was called while an exception waits");
		else if (!p_has_all)
			Fault("Java got a null where there must be an object");
		return waiting == NULL && p_has_all;
	}
	bool HasMemory()
	{
		if (!NoMemory())
			return true;
		Throw();
		return false;
	}
	template <class T> T *NewObject(const char *p_class_name)
	{
		T *t_object = new T;
		t_object->class_name = p_class_name;
		lent += 1;
		return t_object;
	}

	jthrowable ExceptionOccurred() { return waiting; }
	void ExceptionClear() { waiting = NULL; }

	jclass FindClass(const char *p_name)
	{
		classes[p_name].class_name = p_name;
		return &classes[p_name];
	}
	jclass GetObjectClass(jobject p_object)
	{
		return FindClass(IsWell(p_object != NULL) ? p_object->class_name.c_str() : "java/lang/Object");
	}
	jboolean IsInstanceOf(jobject p_object, jclass p_class)
	{
		return IsWell(p_object != NULL && p_class != NULL) && p_object->class_name == p_class->class_name;
	}
	jmethodID GetMethodID(jclass, const char *p_name, const char *)
	{
		methods[p_name].name = p_name;
		return &methods[p_name];
	}

	jobject NewGlobalRef(jobject p_object)
	{
		calls += 1;
		if (!IsWell(true) || (p_object != NULL && !HasMemory()))
			return NULL;
		global += p_object != NULL;
		return p_object;
	}
	void DeleteGlobalRef(jobject p_object) { global -= p_object != NULL; }
	void DeleteLocalRef(jobject p_object)
	{
		lent -= p_object != NULL;
		delete p_object;
	}

	/* Texts */
	jstring NewString(const jchar *p_units, jsize p_count)
	{
		if (!IsWell(p_units != NULL) || !HasMemory())
			return NULL;
		jstring t_string = NewObject<_jstring>("java/lang/String");
		t_string->units.assign(p_units, p_units + p_count);
		return t_string;
	}
	jstring NewStringUTF(const char *p_chars)
	{
		if (!IsWell(p_chars != NULL) || !HasMemory())
			return NULL;
		jstring t_string = NewObject<_jstring>("java/lang/String");
		for (const unsigned char *t_at = (const unsigned char *)p_chars; *t_at != 0;)
		{
			int t_more = *t_at < 0x80 ? 0 : *t_at >= 0xc0 && *t_at < 0xe0 ? 1 : *t_at >= 0xe0 && *t_at < 0xf0 ? 2 : -1;
			unsigned int t_unit = t_more == 0 ? *t_at : *t_at & (t_more == 1 ? 0x1f : 0x0f);
			t_at += 1;
			for (int i = 0; i < t_more && t_more > 0; i++, t_at++)
			{
				if ((*t_at & 0xc0) != 0x80)
				{
					t_more = -1;
					break;
				}
				t_unit = t_unit << 6 | (*t_at & 0x3f);
			}
			if (t_more < 0)
			{
				Fault("a text for Java is not its UTF-8");
				break;
			}
			t_string->units.push_back((jchar)t_unit);
		}
		return t_string;
	}
	jsize GetStringLength(jstring p_string) { return IsWell(p_string != NULL) ? (jsize)p_string->units.size() : 0; }
	/* (As long as the text, and nothing behind it) */
	const jchar *GetStringChars(jstring p_string, jboolean *)
	{
		if (!IsWell(p_string != NULL) || !HasMemory())
			return NULL;
		lent += 1;
		jchar *t_units = new jchar[p_string->units.size()];
		for (size_t i = 0; i < p_string->units.size(); i++)
			t_units[i] = p_string->units[i];
		return t_units;
	}
	void ReleaseStringChars(jstring, const jchar *p_units)
	{
		lent -= 1;
		delete[] p_units;
	}
	std::string InItsUTF8(jstring p_string)
	{
		std::string t_chars;
		for (unsigned int t_unit : p_string->units)
			if (t_unit != 0 && t_unit < 0x80)
				t_chars += (char)t_unit;
			else if (t_unit < 0x800)
				t_chars += (char)(0xc0 | t_unit >> 6), t_chars += (char)(0x80 | (t_unit & 0x3f));
			else
				t_chars += (char)(0xe0 | t_unit >> 12), t_chars += (char)(0x80 | (t_unit >> 6 & 0x3f)),
				    t_chars += (char)(0x80 | (t_unit & 0x3f));
		return t_chars;
	}
	jsize GetStringUTFLength(jstring p_string)
	{
		return IsWell(p_string != NULL) ? (jsize)InItsUTF8(p_string).size() : 0;
	}
	const char *GetStringUTFChars(jstring p_string, jboolean *)
	{
		if (!IsWell(p_string != NULL) || !HasMemory())
			return NULL;
		lent += 1;
		std::string t_chars = InItsUTF8(p_string);
		return strcpy(new char[t_chars.size() + 1], t_chars.c_str());
	}
	void ReleaseStringUTFChars(jstring, const char *p_chars)
	{
		lent -= 1;
		delete[] p_chars;
	}

	/* Bytes and objects */
	jbyteArray NewByteArray(jsize p_count)
	{
		if (!IsWell(true) || !HasMemory())
			return NULL;
		jbyteArray t_array = NewObject<_jbyteArray>("[B");
		t_array->bytes.resize(p_count);
		return t_array;
	}
	void SetByteArrayRegion(jbyteArray p_array, jsize p_start, jsize p_count, const jbyte *p_bytes)
	{
		if (IsWell(p_array != NULL))
			for (jsize i = 0; i < p_count; i++)
				p_array->bytes[p_start + i] = p_bytes[i];
	}
	jbyte *GetByteArrayElements(jbyteArray p_array, jboolean *)
	{
		if (!IsWell(p_array != NULL) || !HasMemory())
			return NULL;
		lent += 1;
		jbyte *t_bytes = new jbyte[p_array->bytes.size()];
		for (size_t i = 0; i < p_array->bytes.size(); i++)
			t_bytes[i] = p_array->bytes[i];
		return t_bytes;
	}
	void ReleaseByteArrayElements(jbyteArray, jbyte *p_bytes, jint)
	{
		lent -= 1;
		delete[] p_bytes;
	}
	template <class T> jsize GetArrayLength(T *p_array)
	{
		return IsWell(p_array != NULL) ? (jsize)(p_array->bytes.size() + p_array->objects.size()) : 0;
	}
	jobject GetObjectArrayElement(jobjectArray p_array, jsize p_index)
	{
		return IsWell(p_array != NULL) ? p_array->objects[p_index] : NULL;
	}

	/* Java's own numbers, and a buffer, which may have no array */
	jboolean CallBooleanMethod(jobject p_object, jmethodID) { return IsWell(p_object != NULL) && p_object->number != 0; }
	jint CallIntMethod(jobject p_object, jmethodID) { return IsWell(p_object != NULL) ? (jint)p_object->number : 0; }
	jdouble CallDoubleMethod(jobject p_object, jmethodID) { return IsWell(p_object != NULL) ? p_object->number : 0; }
	jobject CallObjectMethod(jobject p_object, jmethodID)
	{
		if (!IsWell(p_object != NULL))
			return NULL;
		if (!p_object->objects.empty())
			return p_object->objects[0];
		Throw();
		return NULL;
	}
	void CallVoidMethod(jobject p_object, jmethodID) { runs += IsWell(p_object != NULL); }
};

struct JavaVM
{
	jint AttachCurrentThread(JNIEnv **, void *) { return 0; }
	jint DetachCurrentThread() { return 0; }
};

#endif
