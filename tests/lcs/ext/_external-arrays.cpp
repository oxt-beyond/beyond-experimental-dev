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

/* An external as people make them with lcidlc, for external-arrays.livecodescript, which
 * compiles it. It does what an external can do with the array of a script: changes it, keeps
 * it, gives it to others, and makes one. */

#include "../../../lcidlc/src/Support.mm"

/* What xaKeep has kept, and what xaLook has looked up */
static OXTVariableRef s_kept = NULL;

static void Keep(OXTVariableRef p_variable)
{
	if (s_kept != NULL)
		s_interface->variable_release(s_kept);
	s_kept = p_variable;
}

/* The parameters as text. What is missing, or is an array, is empty */
struct Texts
{
	char *at[6];

	Texts(OXTVariableRef *argv, uint32_t argc)
	{
		for (uint32_t i = 0; i < 6; i++)
		{
			at[i] = NULL;
			if (i >= argc || LCValueFetch(argv[i], kLCValueOptionAsUTF8CString, &at[i]) != kLCErrorNone)
				at[i] = strdup("");
		}
	}

	~Texts(void)
	{
		for (uint32_t i = 0; i < 6; i++)
			free(at[i]);
	}
};

/* What a key of an array has, or NULL. With true the key is made */
static OXTVariableRef Look(OXTVariableRef p_array, char *p_key, bool p_ensure)
{
	OXTVariableRef t_element = NULL;
	s_interface->variable_lookup_key(p_array, kOXTOptionAsUTF8CString, &p_key, p_ensure, &t_element);
	return t_element;
}

static void Store(OXTVariableRef p_variable, OXTVariableRef p_value)
{
	s_interface->variable_store(p_variable, kOXTOptionAsVariable, p_value);
}

/* The result is the number of an error, if there is one */
static bool Answer(OXTVariableRef result, int p_error)
{
	if (p_error != 0)
		s_interface->variable_store(result, kOXTOptionAsInteger, &p_error);
	return true;
}

#define HANDLER(name) static bool handler__##name(OXTVariableRef *argv, uint32_t argc, OXTVariableRef result)

/* xaPut pArray, pKey, pValue: a key gets a value */
HANDLER(xaPut)
{
	Texts t_texts(argv, argc);
	OXTVariableRef t_element = Look(argv[0], t_texts.at[1], true);
	Store(t_element, argv[2]);
	s_interface->variable_release(t_element);
	return true;
}

/* xaTake(pArray, pKey): takes the key out, and returns what it had */
HANDLER(xaTake)
{
	Texts t_texts(argv, argc);
	OXTVariableRef t_element = Look(argv[0], t_texts.at[1], false);
	s_interface->variable_remove_key(argv[0], kOXTOptionAsUTF8CString, &t_texts.at[1]);
	if (t_element != NULL)
	{
		Store(result, t_element);
		s_interface->variable_release(t_element);
	}
	return true;
}

/* xaWithout(pArray, pKey): the array without the key, made in a variable of the external's own */
HANDLER(xaWithout)
{
	Texts t_texts(argv, argc);
	OXTVariableRef t_own = NULL;
	s_interface->variable_create(&t_own);
	Store(t_own, argv[0]);
	s_interface->variable_remove_key(t_own, kOXTOptionAsUTF8CString, &t_texts.at[1]);
	Store(result, t_own);
	s_interface->variable_release(t_own);
	return true;
}

/* xaKeep pValue and xaLook pArray, pKey keep the value, or what the key has. xaKept() is that */
HANDLER(xaKeep)
{
	OXTVariableRef t_own = NULL;
	s_interface->variable_create(&t_own);
	Store(t_own, argv[0]);
	Keep(t_own);
	return true;
}

HANDLER(xaLook)
{
	Texts t_texts(argv, argc);
	Keep(Look(argv[0], t_texts.at[1], false));
	return true;
}

HANDLER(xaKept)
{
	Store(result, s_kept);
	return true;
}

/* xaSame(pValue) is the value */
HANDLER(xaSame)
{
	Store(result, argv[0]);
	return true;
}

/* xaExchange pFirst, pSecond: each has what the other had */
HANDLER(xaExchange)
{
	return Answer(result, s_interface->variable_exchange(argv[0], argv[1]));
}

/* xaSetProperty pObject, pProperty, pValue, and xaSend pObject, pMessage, pValue, pKey, which
 * sends the external's own variable with the value, and the key, and returns what it has after */
HANDLER(xaSetProperty)
{
	Texts t_texts(argv, argc);
	LCObjectRef t_object = NULL;
	LCError t_error = LCObjectResolve(t_texts.at[0], &t_object);
	if (t_error == kLCErrorNone)
	{
		t_error = (LCError)s_interface->object_set((OXTObjectRef)t_object, 0, t_texts.at[1], NULL, argv[2]);
		LCObjectRelease(t_object);
	}
	return Answer(result, t_error);
}

HANDLER(xaSend)
{
	Texts t_texts(argv, argc);
	LCObjectRef t_object = NULL;
	LCError t_error = LCObjectResolve(t_texts.at[0], &t_object);
	if (t_error != kLCErrorNone)
		return Answer(result, t_error);
	OXTVariableRef t_arguments[] = { NULL, argv[3], argv[3] };
	s_interface->variable_create(&t_arguments[0]);
	Store(t_arguments[0], argv[2]);
	/* (A key that is made and taken out again: the array is one that is changed where it is) */
	char t_key[] = "xaSend", *t_key_ptr = t_key;
	s_interface->variable_release(Look(t_arguments[0], t_key, true));
	s_interface->variable_remove_key(t_arguments[0], kOXTOptionAsUTF8CString, &t_key_ptr);
	OXTDispatchStatus t_status;
	s_interface->object_dispatch((OXTObjectRef)t_object, kOXTDispatchTypeCommand, t_texts.at[1], t_arguments, 3, &t_status);
	Store(result, t_arguments[0]);
	s_interface->variable_release(t_arguments[0]);
	LCObjectRelease(t_object);
	return true;
}

/* xaNumbers(pCount): an array of that many numbers. Older externals, which knew nothing of it,
 * don't release an element, so every other one here isn't */
HANDLER(xaNumbers)
{
	int t_count = 0;
	LCValueFetch(argv[0], kLCValueOptionAsInteger, &t_count);
	for (int i = 1; i <= t_count; i++)
	{
		char t_key[16];
		snprintf(t_key, sizeof(t_key), "%d", i);
		OXTVariableRef t_element = Look(result, t_key, true);
		s_interface->variable_store(t_element, kOXTOptionAsInteger, &i);
		if (i % 2 == 0)
			s_interface->variable_release(t_element);
	}
	return true;
}

/* xaContext pKey, pValue: the script's "it" becomes an array with this key, and so does its result */
HANDLER(xaContext)
{
	Texts t_texts(argv, argc);
	OXTExternalContextVar t_ours[] = { kOXTExternalContextVarIt, kOXTExternalContextVarResult };
	for (int i = 0; i < 2; i++)
	{
		OXTVariableRef t_variable = NULL;
		if (s_interface->context_query_legacy(t_ours[i], &t_variable) != kOXTErrorNone)
			return false;
		s_interface->variable_clear(t_variable);
		OXTVariableRef t_element = Look(t_variable, t_texts.at[0], true);
		Store(t_element, argv[1]);
		s_interface->variable_release(t_element);
		/* (What the handler returns takes the place of the result) */
		if (i == 1)
			Store(result, t_variable);
		s_interface->variable_release(t_variable);
	}
	return true;
}

/* xaStoreKey pArray, pPath, pKey, pText, and xaRemoveKey pArray, pPath, pKey, as lcidlc does
 * them. The path is keys with a comma between two */
struct Path
{
	const char *at[8];
	unsigned int count;

	Path(char *p_keys) : count(0)
	{
		for (char *t_key = strtok(p_keys, ","); t_key != NULL && count < 8; t_key = strtok(NULL, ","))
			at[count++] = t_key;
	}
};

HANDLER(xaStoreKey)
{
	Texts t_texts(argv, argc);
	Path t_path(t_texts.at[1]);
	return Answer(result, LCArrayStoreKeyOnPath((LCArrayRef)argv[0], kLCValueOptionAsUTF8CString, t_path.at, t_path.count, t_texts.at[2], &t_texts.at[3]));
}

HANDLER(xaRemoveKey)
{
	Texts t_texts(argv, argc);
	Path t_path(t_texts.at[1]);
	return Answer(result, LCArrayRemoveKeyOnPath((LCArrayRef)argv[0], 0, t_path.at, t_path.count, t_texts.at[2]));
}

#define COMMAND(name) { 1, #name, handler__##name }
#define FUNCTION(name) { 2, #name, handler__##name }

static OXTExternalHandler s_handlers[] =
{
	COMMAND(xaPut), FUNCTION(xaTake), FUNCTION(xaWithout),
	COMMAND(xaKeep), COMMAND(xaLook), FUNCTION(xaKept), FUNCTION(xaSame), COMMAND(xaExchange),
	COMMAND(xaSetProperty), FUNCTION(xaSend), FUNCTION(xaNumbers), COMMAND(xaContext),
	COMMAND(xaStoreKey), COMMAND(xaRemoveKey),
	{ 0, NULL, NULL }
};

#define EXPORTED extern "C" __attribute__((visibility("default")))

EXPORTED OXTExternalInfo *MCExternalDescribe(void)
{
	static OXTExternalInfo s_info = { 1, 0, "externalarrays", s_handlers };
	return &s_info;
}

EXPORTED bool MCExternalInitialize(OXTExternalInterface *p_interface)
{
	s_interface = p_interface;
	return true;
}
