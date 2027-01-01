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

/* What an external made with lcidlc has in it besides its author's code
   (lcidlc/src/Support.mm), with a pretend engine that counts: every variable,
   object and piece of memory that is given to the external must be given back,
   once, and nothing that is the engine's own. test_lcidlc_support.py compiles
   it and knows the answers.

     lcidlc_support <engine> <what> [memory]

   The engine is "older" (version 5 of the interface, before LiveCode 7: what is
   looked up in an array belongs to the array), "released" (version 7, where it
   is a copy for the caller, and "it" and the result are given without retaining
   them) or "next" (version 7 too: what is stored in it arrives in the array,
   and "it" and the result are retained).

   With "memory" all of it is done again and again, and each time memory runs
   out once, one step later: whoever needed it must say so, and nothing may be
   left over then either.

   Compiled with ANDROID and the pretend Java of lcidlc_java/jni.h it does what
   an external for Android does with Java as well. */

#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

/* ---- What goes wrong, and the memory ---- */

static std::vector<std::string> s_faults;
static int s_blocks, s_variables, s_objects;

/* How many more times there is memory (-1: always), and if it has run out */
static int s_memory_left = -1;
static bool s_memory_ran_out;

static void Fault(const char *p_what)
{
	s_faults.push_back(p_what);
}

static bool NoMemory(void)
{
	if (s_memory_left < 0 || s_memory_left-- != 0)
		return false;
	s_memory_ran_out = true;
	return true;
}

static void *Counted(void *p_block)
{
	s_blocks += p_block != NULL;
	return p_block;
}

static void *TestMalloc(size_t p_size)
{
	return NoMemory() ? NULL : Counted(malloc(p_size));
}

static void *TestCalloc(size_t p_count, size_t p_size)
{
	return NoMemory() ? NULL : Counted(calloc(p_count, p_size));
}

static char *TestStrdup(const char *p_text)
{
	return NoMemory() ? NULL : static_cast<char *>(Counted(strdup(p_text)));
}

static void TestFree(void *p_block)
{
	s_blocks -= p_block != NULL;
	free(p_block);
}

/* What another thread does as soon as it can */
static void (*s_when_unlocked)(void);

static int TestUnlock(pthread_mutex_t *p_mutex)
{
	int t_result = pthread_mutex_unlock(p_mutex);
	void (*t_then)(void) = s_when_unlocked;
	s_when_unlocked = NULL;
	if (t_then != NULL)
		t_then();
	return t_result;
}

#define malloc TestMalloc
#define calloc TestCalloc
#define strdup TestStrdup
#define free TestFree
#define pthread_mutex_unlock TestUnlock
#include "../../../lcidlc/src/Support.mm"
#undef malloc
#undef calloc
#undef strdup
#undef free
#undef pthread_mutex_unlock

/* ---- The engine's values ---- */

/* A text (in UTF-8) or an array: a list of values that have a key. Empty is both */
struct Value
{
	std::string key;
	std::string text;
	std::vector<Value> values;
	bool is_array = false;

	bool IsEmpty() const { return !is_array && text.empty(); }
};

static Value Text(const char *p_key, const char *p_text)
{
	Value t_value;
	t_value.key = p_key;
	t_value.text = p_text;
	return t_value;
}

static Value Array(const char *p_key, std::vector<Value> p_values)
{
	Value t_value;
	t_value.key = p_key;
	t_value.values = p_values;
	t_value.is_array = true;
	return t_value;
}

static std::string Shown(const Value &p_value)
{
	if (!p_value.is_array)
		return p_value.text;
	std::string t_shown;
	for (const Value &t_value : p_value.values)
		t_shown += (t_shown.empty() ? "" : ", ") + t_value.key + ": " + Shown(t_value);
	return "{" + t_shown + "}";
}

static void AppendUTF8(std::string &x_text, uint32_t p_char)
{
	if (p_char < 0x80)
		x_text += (char)p_char;
	else if (p_char < 0x800)
		x_text += (char)(0xc0 | p_char >> 6);
	else if (p_char < 0x10000)
		x_text += (char)(0xe0 | p_char >> 12);
	else
		x_text += (char)(0xf0 | p_char >> 18), x_text += (char)(0x80 | (p_char >> 12 & 0x3f));
	if (p_char >= 0x800)
		x_text += (char)(0x80 | (p_char >> 6 & 0x3f));
	if (p_char >= 0x80)
		x_text += (char)(0x80 | (p_char & 0x3f));
}

static std::string FromUTF16(const uint16_t *p_units, size_t p_count)
{
	std::string t_text;
	for (size_t i = 0; i < p_count; i++)
	{
		uint32_t t_char = p_units[i];
		if ((t_char & 0xfc00) == 0xd800 && i + 1 < p_count && (p_units[i + 1] & 0xfc00) == 0xdc00)
			t_char = 0x10000 + ((t_char & 0x3ff) << 10) + (p_units[++i] & 0x3ff);
		AppendUTF8(t_text, t_char);
	}
	return t_text;
}

static std::vector<uint16_t> ToUTF16(const std::string &p_text)
{
	std::vector<uint16_t> t_units;
	for (size_t i = 0; i < p_text.size();)
	{
		unsigned char t_first = p_text[i++];
		int t_more = t_first < 0x80 ? 0 : t_first < 0xe0 ? 1 : t_first < 0xf0 ? 2 : 3;
		uint32_t t_char = t_more == 0 ? t_first : t_first & (0x3f >> t_more);
		for (; t_more > 0 && i < p_text.size(); t_more--)
			t_char = t_char << 6 | (p_text[i++] & 0x3f);
		if (t_char > 0xffff)
		{
			t_units.push_back((uint16_t)(0xd800 | (t_char - 0x10000) >> 10));
			t_units.push_back((uint16_t)(0xdc00 | (t_char & 0x3ff)));
		}
		else
			t_units.push_back((uint16_t)t_char);
	}
	return t_units;
}

static std::string FromNative(const std::string &p_native)
{
	std::string t_text;
	for (unsigned char t_char : p_native)
		AppendUTF8(t_text, t_char);
	return t_text;
}

static std::string ToNative(const std::string &p_text)
{
	std::string t_native;
	for (uint16_t t_unit : ToUTF16(p_text))
		t_native += t_unit < 256 ? (char)t_unit : '?';
	return t_native;
}

/* ---- The engine's variables ---- */

static bool s_is_older, s_is_next;

struct __OXTVariable
{
	Value value;
	int references = 1;
	/* Nobody else may release it */
	bool is_engines = false;
	/* What it was looked up in, where that is not a copy */
	__OXTVariable *outer = NULL;
	std::string key;
	/* What a pointer into the variable points to */
	std::string native;
};

static Value *FindKey(Value &p_array, const std::string &p_key, bool p_case_sensitive)
{
	for (Value &t_value : p_array.values)
		if (p_case_sensitive ? t_value.key == p_key : strcasecmp(t_value.key.c_str(), p_key.c_str()) == 0)
			return &t_value;
	return NULL;
}

static Value &ValueOf(OXTVariableRef p_var)
{
	if (p_var->outer == NULL)
		return p_var->value;
	Value *t_value = FindKey(ValueOf(p_var->outer), p_var->key, true);
	return t_value != NULL ? *t_value : p_var->value;
}

/* (The key stays) */
static void SetValueOf(OXTVariableRef p_var, const Value &p_value)
{
	Value t_new = p_value;
	Value &t_value = ValueOf(p_var);
	t_new.key = t_value.key;
	t_value = t_new;
}

static OXTVariableRef NewVariable(const Value &p_value)
{
	OXTVariableRef t_var = new __OXTVariable;
	t_var->value = p_value;
	s_variables += 1;
	return t_var;
}

/* Nothing is ever deleted, so what is used after its end is found */
static bool IsGone(OXTVariableRef p_var)
{
	if (p_var->references > 0)
		return false;
	Fault("a variable was used after its end");
	return true;
}

static void ReleaseOnce(OXTVariableRef p_var)
{
	p_var->references -= 1;
	if (p_var->references != 0)
		return;
	s_variables -= 1;
	if (p_var->outer != NULL && s_is_next)
		ReleaseOnce(p_var->outer);
}

static OXTError EngineCreate(OXTVariableRef *r_var)
{
	if (NoMemory())
		return kOXTErrorOutOfMemory;
	*r_var = NewVariable(Value());
	return kOXTErrorNone;
}

static OXTError EngineRetain(OXTVariableRef p_var)
{
	if (p_var == NULL)
		return kOXTErrorNoVariable;
	if (!IsGone(p_var))
		p_var->references += 1;
	return kOXTErrorNone;
}

static OXTError EngineRelease(OXTVariableRef p_var)
{
	if (p_var == NULL)
	{
		Fault("no variable was released");
		return kOXTErrorNoVariable;
	}
	if (IsGone(p_var))
		return kOXTErrorNone;
	if (p_var->is_engines)
	{
		Fault("a variable of the engine's own was released");
		return kOXTErrorNotAnExternalTemporary;
	}
	ReleaseOnce(p_var);
	return kOXTErrorNone;
}

static OXTError EngineQuery(OXTVariableRef p_var, OXTExternalVariableQuery p_query, void *r_result)
{
	if (p_var == NULL)
		return kOXTErrorNoVariable;
	if (IsGone(p_var))
		return kOXTErrorFailed;
	const Value &t_value = ValueOf(p_var);
	switch (p_query)
	{
	case kOXTExternalVariableQueryIsAnArray:
		*(bool *)r_result = t_value.is_array || t_value.IsEmpty();
		return kOXTErrorNone;
	case kOXTExternalVariableQueryIsEmpty:
		*(bool *)r_result = t_value.IsEmpty();
		return kOXTErrorNone;
	case kOXTExternalVariableQueryIsTransient:
		*(bool *)r_result = true;
		return kOXTErrorNone;
	default:
		return kOXTErrorInvalidVariableQuery;
	}
}

static OXTError EngineClear(OXTVariableRef p_var)
{
	if (p_var == NULL)
	{
		Fault("no variable was cleared");
		return kOXTErrorNoVariable;
	}
	if (!IsGone(p_var))
		SetValueOf(p_var, Value());
	return kOXTErrorNone;
}

static OXTError EngineExchange(OXTVariableRef p_a, OXTVariableRef p_b)
{
	if (p_a == NULL || p_b == NULL)
		return kOXTErrorNoVariable;
	if (IsGone(p_a) || IsGone(p_b))
		return kOXTErrorFailed;
	Value t_a = ValueOf(p_a), t_b = ValueOf(p_b);
	SetValueOf(p_a, t_b);
	SetValueOf(p_b, t_a);
	return kOXTErrorNone;
}

static OXTError EngineStore(OXTVariableRef p_var, OXTValueOptions p_options, void *p_value)
{
	if (p_var == NULL)
		return kOXTErrorNoVariable;
	if (IsGone(p_var))
		return kOXTErrorFailed;
	if (NoMemory())
		return kOXTErrorOutOfMemory;

	const LCBytes *t_bytes = (const LCBytes *)p_value;
	const uint16_t *t_units;
	size_t t_count = 0;
	char t_number[64];
	Value t_new;
	int t_as = p_options & 0xff;
	if (s_is_older && t_as > kOXTOptionAsCString)
		return kOXTErrorInvalidValueType;
	switch (t_as)
	{
	case kOXTOptionAsVariable:
		if (IsGone((OXTVariableRef)p_value))
			return kOXTErrorFailed;
		t_new = ValueOf((OXTVariableRef)p_value);
		break;
	case kOXTOptionAsBoolean:
		t_new.text = *(bool *)p_value ? "true" : "false";
		break;
	case kOXTOptionAsInteger:
		snprintf(t_number, sizeof(t_number), "%d", *(int *)p_value);
		t_new.text = t_number;
		break;
	case kOXTOptionAsReal:
		snprintf(t_number, sizeof(t_number), "%g", *(double *)p_value);
		t_new.text = t_number;
		break;
	case kOXTOptionAsString:
		t_new.text = FromNative(std::string((const char *)t_bytes->buffer, t_bytes->length));
		break;
	case kOXTOptionAsCString:
		t_new.text = FromNative(*(const char **)p_value);
		break;
	case kOXTOptionAsUTF8String:
		t_new.text = std::string((const char *)t_bytes->buffer, t_bytes->length);
		break;
	case kOXTOptionAsUTF8CString:
		t_new.text = *(const char **)p_value;
		break;
	case kOXTOptionAsUTF16String:
		t_new.text = FromUTF16((const uint16_t *)t_bytes->buffer, t_bytes->length);
		break;
	case kOXTOptionAsUTF16CString:
		t_units = *(const uint16_t **)p_value;
		while (t_units[t_count] != 0)
			t_count += 1;
		t_new.text = FromUTF16(t_units, t_count);
		break;
	case kOXTOptionAsCChar:
		t_new.text = FromNative(std::string((const char *)p_value, 1));
		break;
	default:
		return kOXTErrorInvalidValueType;
	}
	SetValueOf(p_var, t_new);
	return kOXTErrorNone;
}

static OXTError EngineFetch(OXTVariableRef p_var, OXTValueOptions p_options, void *r_value)
{
	if (p_var == NULL)
		return kOXTErrorNoVariable;
	if (IsGone(p_var))
		return kOXTErrorFailed;
	if (NoMemory())
		return kOXTErrorOutOfMemory;

	const Value t_value = ValueOf(p_var);
	int t_as = p_options & 0xff;
	char *t_end;
	if (t_as == kOXTOptionAsVariable)
	{
		SetValueOf((OXTVariableRef)r_value, t_value);
		return kOXTErrorNone;
	}
	if (t_value.is_array)
		return t_as == kOXTOptionAsBoolean ? kOXTErrorNotABoolean
		     : t_as <= kOXTOptionAsReal    ? kOXTErrorNotANumber
		                                   : kOXTErrorNotAString;
	if (s_is_older && t_as > kOXTOptionAsCString)
		return kOXTErrorInvalidValueType;
	switch (t_as)
	{
	case kOXTOptionAsBoolean:
		*(bool *)r_value = t_value.text == "true";
		return t_value.text == "true" || t_value.text == "false" ? kOXTErrorNone : kOXTErrorNotABoolean;
	case kOXTOptionAsInteger:
		*(int *)r_value = (int)strtol(t_value.text.c_str(), &t_end, 10);
		return *t_end == '\0' ? kOXTErrorNone : kOXTErrorNotANumber;
	case kOXTOptionAsReal:
		*(double *)r_value = strtod(t_value.text.c_str(), &t_end);
		return *t_end == '\0' ? kOXTErrorNone : kOXTErrorNotANumber;
	case kOXTOptionAsString:
		p_var->native = ToNative(t_value.text);
		((LCBytes *)r_value)->buffer = &p_var->native[0];
		((LCBytes *)r_value)->length = (unsigned int)p_var->native.size();
		return kOXTErrorNone;
	case kOXTOptionAsCString:
		p_var->native = ToNative(t_value.text);
		*(const char **)r_value = p_var->native.c_str();
		return kOXTErrorNone;
	case kOXTOptionAsUTF8String:
		((LCBytes *)r_value)->buffer = Counted(strdup(t_value.text.c_str()));
		((LCBytes *)r_value)->length = (unsigned int)t_value.text.size();
		return kOXTErrorNone;
	case kOXTOptionAsUTF8CString:
		*(char **)r_value = (char *)Counted(strdup(t_value.text.c_str()));
		return kOXTErrorNone;
	case kOXTOptionAsUTF16String:
	case kOXTOptionAsUTF16CString:
	{
		std::vector<uint16_t> t_text = ToUTF16(t_value.text);
		uint16_t *t_units = (uint16_t *)Counted(calloc(t_text.size() + 1, sizeof(uint16_t)));
		for (size_t i = 0; i < t_text.size(); i++)
			t_units[i] = t_text[i];
		if (t_as == kOXTOptionAsUTF16CString)
			*(uint16_t **)r_value = t_units;
		else
		{
			((LCBytes *)r_value)->buffer = t_units;
			((LCBytes *)r_value)->length = (unsigned int)t_text.size();
		}
		return kOXTErrorNone;
	}
	default:
		return kOXTErrorInvalidValueType;
	}
}

static OXTError EngineCountKeys(OXTVariableRef p_var, uint32_t *r_count)
{
	if (p_var == NULL)
		return kOXTErrorNoVariable;
	if (IsGone(p_var))
		return kOXTErrorFailed;
	const Value &t_value = ValueOf(p_var);
	if (!t_value.is_array && !t_value.IsEmpty())
		return kOXTErrorNotAnArray;
	*r_count = (uint32_t)t_value.values.size();
	return kOXTErrorNone;
}

/* A key of an array as a variable: part of the array, or a copy for the caller */
static OXTVariableRef KeyAsVariable(OXTVariableRef p_array, const Value &p_value)
{
	OXTVariableRef t_var = NewVariable(p_value);
	if (s_is_older || s_is_next)
	{
		t_var->outer = p_array;
		t_var->key = p_value.key;
	}
	if (s_is_older)
	{
		t_var->is_engines = true;
		s_variables -= 1;
	}
	else if (s_is_next)
		p_array->references += 1;
	return t_var;
}

static OXTError EngineIterateKeys(OXTVariableRef p_var, OXTVariableIteratorRef *x_iterator, OXTValueOptions p_options,
                                  void *r_key, OXTVariableRef *r_value)
{
	if (p_var == NULL)
		return kOXTErrorNoVariable;
	if (IsGone(p_var))
		return kOXTErrorFailed;
	size_t t_index = (size_t)*x_iterator;
	Value &t_array = ValueOf(p_var);
	if (t_index >= t_array.values.size())
		return kOXTErrorNone;
	if (!s_is_older && NoMemory())
		return kOXTErrorOutOfMemory;
	*x_iterator = (OXTVariableIteratorRef)(t_index + 1);

	/* (The engine makes the variable first) */
	const Value t_value = t_array.values[t_index];
	OXTVariableRef t_var = *r_value = KeyAsVariable(p_var, t_value);
	switch (p_options & 0xff)
	{
	case kOXTOptionAsCString:
		t_var->native = ToNative(t_value.key);
		if (s_is_older)
			*(const char **)r_key = t_var->native.c_str();
		else if (NoMemory())
			return kOXTErrorOutOfMemory;
		else
			*(char **)r_key = (char *)Counted(strdup(t_var->native.c_str()));
		return kOXTErrorNone;
	case kOXTOptionAsUTF8CString:
		if (s_is_older)
			return kOXTErrorInvalidValueType;
		if (NoMemory())
			return kOXTErrorOutOfMemory;
		*(char **)r_key = (char *)Counted(strdup(t_value.key.c_str()));
		return kOXTErrorNone;
	default:
		return kOXTErrorInvalidValueType;
	}
}

/* The key that is asked for, in UTF-8 */
static OXTError FetchKey(OXTValueOptions p_options, void *p_key, std::string &r_key, bool &r_case_sensitive)
{
	r_case_sensitive = (p_options & (3U << 30)) == (uint32_t)kOXTOptionCaseSensitiveTrue;
	if ((p_options & 0xff) == kOXTOptionAsCString)
		r_key = FromNative(*(const char **)p_key);
	else if ((p_options & 0xff) == kOXTOptionAsUTF8CString && !s_is_older)
		r_key = *(const char **)p_key;
	else
		return kOXTErrorInvalidValueType;
	return kOXTErrorNone;
}

static OXTError EngineRemoveKey(OXTVariableRef p_var, OXTValueOptions p_options, void *p_key)
{
	if (p_var == NULL)
		return kOXTErrorNoVariable;
	if (IsGone(p_var))
		return kOXTErrorFailed;
	Value &t_array = ValueOf(p_var);
	if (!t_array.is_array)
		return kOXTErrorNotAnArray;
	std::string t_key;
	bool t_case_sensitive;
	OXTError t_error = FetchKey(p_options, p_key, t_key, t_case_sensitive);
	if (t_error != kOXTErrorNone)
		return t_error;
	Value *t_value = FindKey(t_array, t_key, t_case_sensitive);
	if (t_value != NULL)
		t_array.values.erase(t_array.values.begin() + (t_value - &t_array.values[0]));
	return kOXTErrorNone;
}

static OXTError EngineLookupKey(OXTVariableRef p_var, OXTValueOptions p_options, void *p_key, bool p_ensure,
                                OXTVariableRef *r_var)
{
	if (p_var == NULL)
		return kOXTErrorNoVariable;
	if (IsGone(p_var))
		return kOXTErrorFailed;
	Value &t_array = ValueOf(p_var);
	if (!t_array.is_array && !t_array.IsEmpty())
		return kOXTErrorNotAnArray;
	std::string t_key;
	bool t_case_sensitive;
	OXTError t_error = FetchKey(p_options, p_key, t_key, t_case_sensitive);
	if (t_error != kOXTErrorNone)
		return t_error;

	Value *t_value = FindKey(t_array, t_key, t_case_sensitive);
	if (t_value == NULL && !p_ensure)
	{
		*r_var = NULL;
		return kOXTErrorNone;
	}
	if (NoMemory())
		return kOXTErrorOutOfMemory;
	if (t_value == NULL)
	{
		t_array.is_array = true;
		t_array.values.push_back(Text(t_key.c_str(), ""));
		t_value = &t_array.values.back();
	}
	*r_var = KeyAsVariable(p_var, *t_value);
	return kOXTErrorNone;
}

/* ---- The engine's objects, messages and context ---- */

struct __OXTObject
{
	int references;
	Value value;
};

static __OXTObject s_object;
static OXTVariableRef s_it, s_result;
static std::string s_said;

static void Say(const std::string &p_what)
{
	s_said += p_what + "\n";
}

static OXTError EngineResolve(const char *p_long_id, OXTObjectRef *r_object)
{
	if (p_long_id == NULL)
		return kOXTErrorNoObjectId;
	Say("  looks for " + (s_is_older ? FromNative(p_long_id) : std::string(p_long_id)));
	s_object.references += 1;
	s_objects += 1;
	*r_object = &s_object;
	return kOXTErrorNone;
}

static OXTError EngineRetainObject(OXTObjectRef p_object)
{
	if (p_object == NULL)
		return kOXTErrorNoObject;
	p_object->references += 1;
	s_objects += 1;
	return kOXTErrorNone;
}

static OXTError EngineReleaseObject(OXTObjectRef p_object)
{
	if (p_object == NULL)
		return kOXTErrorNoObject;
	p_object->references -= 1;
	s_objects -= 1;
	return kOXTErrorNone;
}

static OXTError EngineDispatch(OXTObjectRef p_object, OXTDispatchType p_type, const char *p_message,
                               OXTVariableRef *p_argv, uint32_t p_argc, OXTDispatchStatus *r_status)
{
	if (p_object == NULL)
		return kOXTErrorNoObject;
	if (p_message == NULL)
		return kOXTErrorNoObjectMessage;
	std::string t_line = "  gets " + (s_is_older ? FromNative(p_message) : std::string(p_message));
	for (uint32_t i = 0; i < p_argc; i++)
		if (!IsGone(p_argv[i]))
			t_line += (i == 0 ? " " : ", ") + Shown(ValueOf(p_argv[i]));
	Say(t_line);
	*r_status = kOXTDispatchStatusHandled;
	return kOXTErrorNone;
}

static OXTError EngineGet(OXTObjectRef p_object, unsigned int p_options, const char *p_name, const char *p_key,
                          OXTVariableRef r_value)
{
	if (p_object == NULL)
		return kOXTErrorNoObject;
	SetValueOf(r_value, strcmp(p_name, "name") == 0 ? Text("", "a button") : p_object->value);
	return kOXTErrorNone;
}

static OXTError EngineSet(OXTObjectRef p_object, unsigned int p_options, const char *p_name, const char *p_key,
                          OXTVariableRef p_value)
{
	if (p_object == NULL)
		return kOXTErrorNoObject;
	p_object->value = ValueOf(p_value);
	return kOXTErrorNone;
}

/* What is posted is done when nothing else is */
struct Posted
{
	void (*callback)(void *, int);
	void *context;
};
static std::vector<Posted> s_posted;

static OXTError EngineRunOnMainThread(void *p_callback, void *p_context, uint32_t p_options)
{
	if (NoMemory())
		return kOXTErrorOutOfMemory;
	if ((p_options & kOXTRunOnMainThreadPost) == 0)
		((void (*)(void *))p_callback)(p_context);
	else
		s_posted.push_back(Posted{(void (*)(void *, int))p_callback, p_context});
	return kOXTErrorNone;
}

static void DoWhatIsPosted(void)
{
	for (size_t i = 0; i < s_posted.size(); i++)
		s_posted[i].callback(s_posted[i].context, 0);
	s_posted.clear();
}

static OXTError EngineContextQueryLegacy(OXTExternalContextVar p_query, void *r_result)
{
	OXTVariableRef t_var;
	switch (p_query)
	{
	case kOXTExternalContextVarIt:
	case kOXTExternalContextVarResult:
		t_var = p_query == kOXTExternalContextVarIt ? s_it : s_result;
		if (s_is_next)
			t_var->references += 1;
		*(OXTVariableRef *)r_result = t_var;
		return kOXTErrorNone;
	case kOXTExternalContextVarItemDelimiter:
		/* (The whole number before version 6, and the character since then) */
		if (s_is_older)
			*(uint32_t *)r_result = ',';
		else
			*(char *)r_result = ',';
		return kOXTErrorNone;
	default:
		return kOXTErrorInvalidContextQuery;
	}
}

static OXTError EngineContextQuery(OXTExternalContextVar p_query, OXTValueOptions p_options, void *r_result)
{
	if (p_query != kOXTExternalContextVarItemDelimiter)
		return EngineContextQueryLegacy(p_query, r_result);
	if (NoMemory())
		return kOXTErrorOutOfMemory;
	OXTError t_error = kOXTErrorNone;
	switch (p_options & 0xff)
	{
	case kOXTOptionAsCString:
	case kOXTOptionAsUTF8CString:
		*(char **)r_result = (char *)Counted(strdup(","));
		break;
	case kOXTOptionAsCChar:
		*(char *)r_result = ',';
		break;
	default:
		t_error = kOXTErrorInvalidValueType;
		break;
	}
	return t_error;
}

static OXTExternalInterface s_engine;

static void StartEngine(const char *p_which)
{
	s_is_older = strcmp(p_which, "older") == 0;
	s_is_next = strcmp(p_which, "next") == 0;
	s_engine.version = s_is_older ? 5 : 7;
	s_engine.engine_run_on_main_thread = EngineRunOnMainThread;
	s_engine.context_query_legacy = EngineContextQueryLegacy;
	s_engine.context_query = s_is_older ? NULL : EngineContextQuery;
	s_engine.variable_create = EngineCreate;
	s_engine.variable_retain = EngineRetain;
	s_engine.variable_release = EngineRelease;
	s_engine.variable_query = EngineQuery;
	s_engine.variable_clear = EngineClear;
	s_engine.variable_exchange = EngineExchange;
	s_engine.variable_store = EngineStore;
	s_engine.variable_fetch = EngineFetch;
	s_engine.variable_count_keys = EngineCountKeys;
	s_engine.variable_iterate_keys = EngineIterateKeys;
	s_engine.variable_remove_key = EngineRemoveKey;
	s_engine.variable_lookup_key = EngineLookupKey;
	s_engine.object_resolve = EngineResolve;
	s_engine.object_retain = EngineRetainObject;
	s_engine.object_release = EngineReleaseObject;
	s_engine.object_dispatch = EngineDispatch;
	s_engine.object_get = EngineGet;
	s_engine.object_set = EngineSet;
	s_interface = &s_engine;
}

/* ---- What an external does ---- */

/* A line for the answer: what was done, and what came of it or the number of the error.
   Who has no memory must say so */
static void Answer(const std::string &p_what, LCError p_error, const std::string &p_result = "done")
{
	if (s_memory_ran_out)
	{
		s_memory_ran_out = false;
		if (p_error != kLCErrorOutOfMemory)
			Fault(("no memory, and nobody said so: " + p_what).c_str());
	}
	Say(p_what + ": " + (p_error == kLCErrorNone ? p_result : "error " + std::to_string((int)p_error)));
}

static std::string Quoted(const char *p_text)
{
	return p_text == NULL ? "(nothing)" : "\"" + std::string(p_text) + "\"";
}

/* The same for what tells an error in words, for the script that has called it */
static void AnswerInWords(const std::string &p_what, bool p_success, const std::string &p_result)
{
	bool t_no_memory = !p_success && s_memory_ran_out;
	Answer(p_what, t_no_memory ? kLCErrorOutOfMemory : kLCErrorNone, p_success ? p_result : Quoted(s_error));
	error__clear();
}

/* An array as an external has it. (That there is one doesn't depend on the memory) */
static LCArrayRef NewArray(void)
{
	return (LCArrayRef)NewVariable(
	    Array("", {Array("a", {Array("b", {Text("c", "1"), Text("d", "2")}), Text("e", "")}), Text("n", "5"),
	               Text("t", "true"), Text("\xc3\xa9", "x\xc3\xa9")}));
}

static std::string Shown(LCArrayRef p_array)
{
	return Shown(ValueOf((OXTVariableRef)p_array));
}

/* Ways into it: nothing, things that are there, and things that are not */
struct Path
{
	const char *name;
	const char *keys[4];
	unsigned int length;
};
static Path s_paths[] = {
    {"all", {}, 0},
    {"a", {"a"}, 1},
    {"a b", {"a", "b"}, 2},
    {"A B", {"A", "B"}, 2},
    {"a e, which is empty", {"a", "e"}, 2},
    {"a b c, which is no array", {"a", "b", "c"}, 3},
    {"z, which is not there", {"z"}, 1},
    {"a z y, which is not there", {"a", "z", "y"}, 3},
    {"n y, in what is no array", {"n", "y"}, 2},
};

static void CountKeys(void)
{
	LCArrayRef t_array = NewArray();
	unsigned int t_count = 99;
	LCError t_error = LCArrayCountKeys(t_array, 0, &t_count);
	Answer("without a path", t_error, std::to_string(t_count));
	for (Path &t_path : s_paths)
	{
		t_count = 99;
		t_error = LCArrayCountKeysOnPath(t_array, 0, t_path.keys, t_path.length, &t_count);
		Answer(t_path.name, t_error, std::to_string(t_count));
	}
	Answer("with an option", LCArrayCountKeys(t_array, kLCValueOptionAsCString, &t_count));
	Say("then: " + Shown(t_array));
	LCArrayRelease(t_array);
}

static void ListKeysOn(const char *p_name, LCArrayRef p_array, const char **p_path, unsigned int p_length,
                       unsigned int p_room)
{
	char t_before = '-';
	char *t_keys[6];
	for (char *&t_key : t_keys)
		t_key = &t_before;
	LCError t_error = p_path == NULL ? LCArrayListKeys(p_array, 0, t_keys, p_room)
	                                 : LCArrayListKeysOnPath(p_array, 0, p_path, p_length, t_keys, p_room);
	std::string t_list;
	for (char *t_key : t_keys)
	{
		t_list += t_list.empty() ? "" : " ";
		t_list += t_key == &t_before ? "-" : t_key == NULL ? "(none)" : s_is_older ? FromNative(t_key) : t_key;
		if (t_error == kLCErrorNone && t_key != &t_before)
			TestFree(t_key);
	}
	Answer(p_name, t_error, t_list);
}

static void ListKeys(void)
{
	LCArrayRef t_array = NewArray();
	ListKeysOn("without a path", t_array, NULL, 0, 5);
	for (Path &t_path : s_paths)
		ListKeysOn(t_path.name, t_array, t_path.keys, t_path.length, 5);
	ListKeysOn("all, with room for them", t_array, NULL, 0, 4);
	ListKeysOn("all, with too little room", t_array, NULL, 0, 3);
	ListKeysOn("a b, with room for them", t_array, s_paths[2].keys, 2, 2);
	ListKeysOn("a b, with too little room", t_array, s_paths[2].keys, 2, 1);
	ListKeysOn("a z y, with no room", t_array, s_paths[7].keys, 3, 0);
	Say("then: " + Shown(t_array));
	LCArrayRelease(t_array);
}

static void RemoveKeys(void)
{
	for (Path &t_path : s_paths)
	{
		LCArrayRef t_array = NewArray();
		LCError t_error = LCArrayRemoveKeysOnPath(t_array, 0, t_path.keys, t_path.length);
		Answer(t_path.name, t_error, Shown(t_array));
		LCArrayRelease(t_array);
	}
	LCArrayRef t_array = NewArray();
	LCError t_error = LCArrayRemoveKeys(t_array, 0);
	Answer("without a path", t_error, Shown(t_array));
	LCArrayRelease(t_array);
}

static void RemoveKey(void)
{
	struct
	{
		const char *name;
		Path &path;
		const char *key;
	} t_keys[] = {{"n", s_paths[0], "n"},
	              {"N", s_paths[0], "N"},
	              {"the letter e with an accent", s_paths[0], s_is_older ? "\xe9" : "\xc3\xa9"},
	              {"d of a b", s_paths[2], "d"},
	              {"d of a", s_paths[1], "d"},
	              {"d of a z y", s_paths[7], "d"},
	              {"d of a b c", s_paths[5], "d"}};
	for (auto &t_key : t_keys)
	{
		LCArrayRef t_array = NewArray();
		LCError t_error = LCArrayRemoveKeyOnPath(t_array, 0, t_key.path.keys, t_key.path.length, t_key.key);
		Answer(t_key.name, t_error, Shown(t_array));
		LCArrayRelease(t_array);
	}
	LCArrayRef t_array = NewArray();
	LCError t_error = LCArrayRemoveKey(t_array, 0, "a");
	Answer("without a path", t_error, Shown(t_array));
	LCArrayRelease(t_array);
}

static void HasKey(void)
{
	LCArrayRef t_array = NewArray();
	for (Path &t_path : s_paths)
	{
		bool t_exists = false;
		LCError t_error = LCArrayHasKeyWithPath(t_array, 0, t_path.keys, t_path.length, &t_exists);
		Answer(t_path.name, t_error, t_exists ? "yes" : "no");
	}
	LCArrayRelease(t_array);
}

static void FetchKeys(void)
{
	LCArrayRef t_array = NewArray();
	LCError t_error;
	for (Path &t_path : s_paths)
	{
		char *t_text = NULL;
		t_error = LCArrayFetchKeyWithPath(t_array, kLCValueOptionAsCString, t_path.keys, t_path.length, &t_text);
		Answer(std::string(t_path.name) + ", as a text", t_error, Quoted(t_text));
		TestFree(t_text);

		LCArrayRef t_inner = NULL;
		t_error = LCArrayFetchKeyWithPath(t_array, kLCValueOptionAsLCArray, t_path.keys, t_path.length, &t_inner);
		Answer(std::string(t_path.name) + ", as an array", t_error, t_inner == NULL ? "(nothing)" : Shown(t_inner));
		if (t_inner != NULL)
			LCArrayRelease(t_inner);
	}

	int t_integer = 0;
	double t_real = 0;
	bool t_boolean = false;
	char t_char = '-';
	LCBytes t_bytes = {NULL, 0};
	t_error = LCArrayFetchKey(t_array, kLCValueOptionAsInteger, "n", &t_integer);
	Answer("n, as an integer", t_error, std::to_string(t_integer));
	t_error = LCArrayFetchKey(t_array, kLCValueOptionAsReal, "n", &t_real);
	Answer("n, as a real number", t_error, t_real == 5.0 ? "5.0" : "another one");
	t_error = LCArrayFetchKey(t_array, kLCValueOptionAsBoolean, "t", &t_boolean);
	Answer("t, as a boolean", t_error, t_boolean ? "true" : "false");
	t_error = LCArrayFetchKey(t_array, kLCValueOptionAsBoolean, "n", &t_boolean);
	Answer("n, as a boolean", t_error, t_boolean ? "true" : "false");
	t_error = LCArrayFetchKey(t_array, kLCValueOptionAsCChar, "n", &t_char);
	Answer("n, as a character", t_error, std::string(1, t_char));
	t_error = LCArrayFetchKey(t_array, kLCValueOptionAsCChar, "t", &t_char);
	Answer("t, as a character", t_error, std::string(1, t_char));
	t_error = LCArrayFetchKey(t_array, kLCValueOptionAsCData, "t", &t_bytes);
	Answer("t, as data", t_error, std::to_string(t_bytes.length));
	TestFree(t_bytes.buffer);
	LCArrayRelease(t_array);
}

static void StoreKey(void)
{
	Path t_paths[] = {{"n", {"n"}, 1},
	                  {"new", {"new"}, 1},
	                  {"a b d", {"a", "b", "d"}, 3},
	                  {"a b new", {"a", "b", "new"}, 3},
	                  {"a new y x", {"a", "new", "y", "x"}, 4},
	                  {"a e new, in what is empty", {"a", "e", "new"}, 3},
	                  {"n new, in what is no array", {"n", "new"}, 2},
	                  {"without a path", {}, 0}};
	for (Path &t_path : t_paths)
	{
		LCArrayRef t_array = NewArray();
		std::string t_before = Shown(t_array);
		const char *t_text = "7";
		LCError t_error = LCArrayStoreKeyWithPath(t_array, kLCValueOptionAsCString, t_path.keys, t_path.length, &t_text);
		Answer(t_path.name, t_error, Shown(t_array));
		if (t_error != kLCErrorNone && Shown(t_array) != t_before)
			Say("  but it has changed: " + Shown(t_array));
		LCArrayRelease(t_array);
	}

	LCArrayRef t_array = NewArray(), t_inner = NewArray();
	LCArrayRemoveKey(t_inner, 0, "a");
	LCError t_error = LCArrayStoreKeyWithPath(t_array, kLCValueOptionAsLCArray, t_paths[2].keys, 3, &t_inner);
	Answer("an array", t_error, Shown(t_array));
	t_error = LCArrayStoreKeyWithPath(t_array, 99, t_paths[4].keys, 4, &t_inner);
	Answer("something that is no value", t_error, Shown(t_array));
	LCArrayRelease(t_array);
	LCArrayRelease(t_inner);
}

/* The arrays that a handler of the external is given, and that it gives back */
static void Arguments(void)
{
	OXTVariableRef t_array = NewVariable(Array("", {Text("k", "v")})), t_text = NewVariable(Text("", "text")),
	               t_target = NewVariable(Value());
	for (OXTVariableRef t_argument : {t_array, t_text, t_target})
	{
		LCArrayRef t_fetched = NULL;
		bool t_success = fetch__lc_array("pArray", t_argument, t_fetched);
		AnswerInWords("in", t_success, t_success ? Shown(t_fetched) : "");
		if (t_success)
		{
			t_success = store__lc_array(t_target, t_fetched);
			AnswerInWords("out", t_success, Shown(ValueOf(t_target)));
			LCArrayRelease(t_fetched);
		}
		EngineClear(t_target);
	}
	for (OXTVariableRef t_argument : {t_array, t_text, t_target})
		ReleaseOnce(t_argument);
}

static void Messages(void)
{
	static const uint16_t t_units[] = {'w', 'i', 'd', 'e', 0xe9, 0};
	LCBytes t_bytes = {(void *)"bytes\xe9 and more", 6}, t_utf8 = {(void *)"utf8\xc3\xa9 and more", 6},
	        t_utf16 = {(void *)t_units, 5};
	LCObjectRef t_object = (LCObjectRef)&s_object;

	Answer("sent with nothing", LCObjectSend(t_object, "hello", ""));
	Answer("sent with everything", LCObjectSend(t_object, "hello", "birczuwyvt", 1, 5, 2.5, 'c', "native\xe9",
	                                            "utf8\xc3\xa9", t_units, &t_bytes, &t_utf8, &t_utf16));
	Answer("sent to nobody", LCObjectSend(NULL, "hello", "z", "text"));
	Answer("posted with nothing", LCObjectPost(t_object, "hello", ""));
	Answer("posted with a text", LCObjectPost(t_object, "hello", "zi", "text", 3));
	Answer("posted to nobody", LCObjectPost(NULL, "hello", "z", "text"));
	Say("and when nothing else is done:");
	DoWhatIsPosted();
}

static void Objects(void)
{
	LCObjectRef t_object = (LCObjectRef)&s_object;
	char *t_text = NULL;
	LCError t_error = LCObjectGet(t_object, kLCValueOptionAsCString, "name", NULL, &t_text);
	Answer("its name", t_error, Quoted(t_text));
	TestFree(t_text);
	LCArrayRef t_array = NewArray(), t_got = NULL;
	Answer("an array is set", LCObjectSet(t_object, kLCValueOptionAsLCArray, "what", NULL, &t_array));
	t_error = LCObjectGet(t_object, kLCValueOptionAsLCArray, "what", NULL, &t_got);
	Answer("and got", t_error, t_got == NULL ? "(nothing)" : Shown(t_got));
	if (t_got != NULL)
		LCArrayRelease(t_got);
	t_got = NULL;
	t_error = LCObjectGet(t_object, kLCValueOptionAsLCArray, "name", NULL, &t_got);
	Answer("its name as an array", t_error, t_got == NULL ? "(nothing)" : Shown(t_got));
	LCArrayRelease(t_array);
}

static void Context(void)
{
	/* (Twice, since the first time is not where it ended) */
	for (int i = 0; i < 2; i++)
	{
		char *t_text = NULL;
		LCError t_error = LCContextIt(kLCValueOptionAsCString, &t_text);
		Answer("it", t_error, Quoted(t_text));
		TestFree(t_text);
		t_text = NULL;
		t_error = LCContextResult(kLCValueOptionAsCString, &t_text);
		Answer("the result", t_error, Quoted(t_text));
		TestFree(t_text);
	}
	char *t_text = NULL;
	char t_char = '-';
	LCError t_error = LCContextItemDelimiter(kLCValueOptionAsCString, &t_text);
	Answer("the itemDelimiter", t_error, Quoted(t_text));
	TestFree(t_text);
	t_error = LCContextItemDelimiter(kLCValueOptionAsCChar, &t_char);
	Answer("the itemDelimiter as a character", t_error, std::string(1, t_char));
}

static LCWaitRef s_wait;

static void ReleaseWait(void)
{
	Answer("released by another thread in between", LCWaitRelease(s_wait));
}

static void Waits(void)
{
	s_wait = NULL;
	LCError t_error = LCWaitCreate(0, &s_wait);
	Answer("created", t_error);
	if (t_error != kLCErrorNone)
		return;
	Answer("retained", LCWaitRetain(s_wait));
	s_when_unlocked = ReleaseWait;
	Answer("released", LCWaitRelease(s_wait));
}

#ifdef ANDROID

/* What is called in Java, and what the engine has of it for the script */
static JNIEnv s_java, s_java_of_script;

static jstring JavaText(const char *p_text)
{
	jstring t_string = s_java.NewObject<_jstring>("java/lang/String");
	t_string->units = ToUTF16(p_text);
	return t_string;
}

static jobject JavaNumber(const char *p_class_name, double p_number)
{
	jobject t_object = s_java.NewObject<_jobject>(p_class_name);
	t_object->number = p_number;
	return t_object;
}

static jbyteArray JavaBytes(const char *p_bytes)
{
	jbyteArray t_array = s_java.NewObject<_jbyteArray>("[B");
	t_array->bytes.assign(p_bytes, p_bytes + strlen(p_bytes));
	return t_array;
}

static std::string Shown(jobject p_object)
{
	if (p_object == NULL)
		return "null";
	if (p_object->class_name != "[B")
		return "\"" + FromUTF16(p_object->units.data(), p_object->units.size()) + "\"";
	std::string t_shown;
	char t_number[4];
	for (jbyte t_byte : p_object->bytes)
	{
		snprintf(t_number, sizeof(t_number), "%02x", (unsigned char)t_byte);
		t_shown += t_number;
	}
	return "[" + t_shown + "]";
}

/* A text goes to Java and comes back, as each of the types that it can have there */
static void JavaValues(void)
{
	static struct
	{
		const char *name;
		bool (*fetch)(JNIEnv *, const char *, OXTVariableRef, jobject &);
		bool (*store)(JNIEnv *, OXTVariableRef, jobject);
	} s_types[] = {{"native text", fetch__java_cstring, store__java_cstring},
	               {"UTF-8 text", fetch__java_utf8cstring, store__java_utf8cstring},
	               {"UTF-16 text", fetch__java_utf16cstring, store__java_utf16cstring},
	               {"native data", fetch__java_cdata, store__java_cdata},
	               {"UTF-8 data", fetch__java_utf8cdata, store__java_utf8cdata},
	               {"UTF-16 data", fetch__java_utf16cdata, store__java_utf16cdata}};
	/* (Korean has letters that start with the same byte as half a pair) */
	OXTVariableRef t_target = NewVariable(Value());
	for (const char *t_text : {"", "plain", "\xc3\xa9\xc3\xbf", "\xea\xb0\x80\xed\x95\x9c\xed\x9e\xa3", "\xf0\x9f\x98\x80",
	                           "a\xe2\x82\xac\xf0\x9f\x98\x80\xed\x95\x9c\xf0\xa0\x80\x80z"})
		for (auto &t_type : s_types)
		{
			if (s_is_older && strstr(t_type.name, "UTF") != NULL)
				continue;
			OXTVariableRef t_var = NewVariable(Text("", t_text));
			jobject t_java = NULL;
			bool t_success = t_type.fetch(&s_java, "pText", t_var, t_java);
			AnswerInWords(std::string(t_type.name) + " of " + t_text, t_success, Shown(t_java));
			if (t_success)
			{
				t_success = t_type.store(&s_java, t_target, t_java);
				AnswerInWords("  back", t_success, Shown(ValueOf(t_target)));
				free__java_string(&s_java, t_java);
			}
			ReleaseOnce(t_var);
		}

	for (auto &t_type : s_types)
	{
		SetValueOf(t_target, Text("", "before"));
		bool t_success = t_type.store(&s_java, t_target, NULL);
		AnswerInWords(std::string(t_type.name) + " of null", t_success, Quoted(Shown(ValueOf(t_target)).c_str()));
	}
	OXTVariableRef t_array = (OXTVariableRef)NewArray();
	for (auto &t_type : s_types)
	{
		jobject t_java = NULL;
		if (!s_is_older || strstr(t_type.name, "UTF") == NULL)
			AnswerInWords(std::string(t_type.name) + " of an array",
			              t_type.fetch(&s_java, "pText", t_array, t_java), "but it is none");
	}
	ReleaseOnce(t_array);
	ReleaseOnce(t_target);
}

static void JavaMessages(void)
{
	jlong t_object = (jlong)&s_object;
	jobject t_buffer = s_java.NewObject<_jobject>("java/nio/ByteBuffer"),
	        t_without_array = s_java.NewObject<_jobject>("java/nio/ByteBuffer");
	jbyteArray t_bytes = JavaBytes("in a buffer");
	t_buffer->objects.push_back(t_bytes);
	_jobjectArray t_nothing, t_all, t_wrong, t_null;
	t_all.objects = {JavaNumber("java/lang/Boolean", 1), JavaNumber("java/lang/Integer", -70000),
	                 JavaNumber("java/lang/Double", 2.5), JavaText("text \xc3\xa9 \xed\x95\x9c"), JavaBytes("bytes"), t_buffer};
	t_wrong.objects = {JavaNumber("java/lang/Integer", 5), t_without_array};
	t_null.objects = {JavaNumber("java/lang/Integer", 5), NULL};
	jstring t_message = JavaText("hello"), t_korean = JavaText("\xed\x95\x9c");

	void (*t_ways[])(JNIEnv *, jlong, jobject, jobjectArray) = {java_lcapi_ObjectSend, java_lcapi_ObjectPost};
	for (auto t_way : t_ways)
	{
		Say(t_way == java_lcapi_ObjectSend ? "sent:" : "posted:");
		t_way(&s_java, t_object, t_message, &t_nothing);
		t_way(&s_java, t_object, t_message, NULL);
		t_way(&s_java, t_object, t_message, &t_all);
		t_way(&s_java, t_object, t_korean, &t_nothing);
		t_way(&s_java, t_object, NULL, &t_all);
		t_way(&s_java, t_object, t_message, &t_wrong);
		t_way(&s_java, t_object, t_message, &t_null);
		t_way(&s_java, 0, t_message, &t_all);
		DoWhatIsPosted();
	}

	jstring t_long_id = JavaText("button \"\xed\x95\x9c\"");
	jlong t_found = java_lcapi_ObjectResolve(&s_java, t_long_id);
	if (t_found != 0)
		java_lcapi_ObjectRelease(&s_java, t_found);
	if (java_lcapi_ObjectResolve(&s_java, NULL) != 0)
		Say("found nothing");

	for (jobject t_java : t_all.objects)
		s_java.DeleteLocalRef(t_java);
	for (jobject t_java : {t_wrong.objects[0], t_null.objects[0], t_without_array})
		s_java.DeleteLocalRef(t_java);
	for (jobject t_java : {(jobject)t_bytes, (jobject)t_message, (jobject)t_korean, (jobject)t_long_id})
		s_java.DeleteLocalRef(t_java);
}

/* (On the system's thread, whose Java is not the script's) */
static void JavaOnSystemThread(void)
{
	_jobject t_runnable;
	java_lcapi_RunOnSystemThread(&s_java, &t_runnable);
	s_java.ExceptionClear();
	java_lcapi_RunOnSystemThread(&s_java, NULL);
	if (s_java_of_script.calls != 0)
		Fault("Java was called on a thread that is not its own");
	Say("run " + std::to_string(s_java.runs) + " times");
	s_java.runs = s_java_of_script.calls = s_java_of_script.runs = 0;
}

#endif

static struct
{
	const char *name;
	void (*function)(void);
} s_tasks[] = {{"count", CountKeys},   {"list", ListKeys},         {"remove-keys", RemoveKeys}, {"remove-key", RemoveKey},
               {"has", HasKey},        {"fetch", FetchKeys},       {"store", StoreKey},         {"arguments", Arguments},
               {"messages", Messages}, {"objects", Objects},       {"context", Context},        {"waits", Waits},
#ifdef ANDROID
               {"java-values", JavaValues}, {"java-messages", JavaMessages}, {"java-system-thread", JavaOnSystemThread},
#endif
};

/* ---- Doing it, and what is left ---- */

static bool Do(void (*p_task)(void))
{
	s_said.clear();
	s_faults.clear();
	s_memory_ran_out = false;
	s_blocks = s_variables = s_objects = 0;
	s_it = NewVariable(Text("", "this is it"));
	s_result = NewVariable(Text("", "the result"));
	if (!s_is_next)
		s_it->is_engines = s_result->is_engines = true;
	p_task();
	s_variables -= 2;
	if (s_variables != 0)
		Fault((std::to_string(s_variables) + " variables are left").c_str());
	if (s_blocks != 0)
		Fault((std::to_string(s_blocks) + " pieces of memory are left").c_str());
	if (s_objects != 0)
		Fault((std::to_string(s_objects) + " objects are left").c_str());
#ifdef ANDROID
	if (s_java.lent != 0 || s_java.global != 0 || s_java.waiting != NULL)
		Fault((std::to_string(s_java.lent + s_java.global) + " things of Java are left").c_str());
	s_java.lent = s_java.global = 0;
	s_java.waiting = NULL;
#endif
	return s_faults.empty();
}

int main(int argc, char **argv)
{
	if (argc < 3)
		return 2;
	StartEngine(argv[1]);
#ifdef ANDROID
	s_android_env = &s_java;
	s_engine_env = &s_java_of_script;
	java__initialize(&s_java);
	s_java.global = 0;
#endif
	for (auto &t_task : s_tasks)
	{
		if (strcmp(t_task.name, argv[2]) != 0)
			continue;
		if (argc == 3)
		{
			Do(t_task.function);
			printf("%s", s_said.c_str());
			for (const std::string &t_fault : s_faults)
				printf("FAULT: %s\n", t_fault.c_str());
			return 0;
		}
		for (int i = 0;; i++)
		{
			s_memory_left = i;
			bool t_well = Do(t_task.function);
			if (!t_well)
			{
				printf("no memory at step %d\n", i);
				for (const std::string &t_fault : s_faults)
					printf("FAULT: %s\n", t_fault.c_str());
			}
			if (s_memory_left >= 0)
			{
				printf("memory ran out at %s\n", i == 0 ? "no step" : "every step");
				return 0;
			}
		}
	}
	return 2;
}
