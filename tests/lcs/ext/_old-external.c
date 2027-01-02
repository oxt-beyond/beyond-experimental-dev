/* Copyright (C) 2026 OXT-Beyond contributors.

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

/* An external of the older kind (made with libexternal), for old-external.livecodescript, which
 * compiles it. oldAsk(pWhat, ...) asks the engine for something, or has it do something, and
 * gives "yes: " and the text that it got, or "no". oldAskUTF8 does the same with texts in UTF-8. */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <revolution/external.h>

static bool Is(const char *p_what, const char *p_name)
{
	return strcmp(p_what, p_name) == 0;
}

/* What is asked for is p_text, p_length bytes long, which stays whose it is */
static char *Answer(int p_success, const char *p_text, size_t p_length)
{
	char *t_answer;
	if (p_success != EXTERNAL_SUCCESS)
		return strdup("no");
	t_answer = (char *)malloc(p_length + 6);
	if (t_answer == NULL)
		return NULL;
	strcpy(t_answer, "yes: ");
	if (p_length != 0)
		memcpy(t_answer + 5, p_text, p_length);
	t_answer[p_length + 5] = '\0';
	/* (a zero byte is the end of an answer) */
	for(size_t i = 0; i < p_length; i++)
		if (t_answer[i + 5] == '\0')
			t_answer[i + 5] = '0';
	return t_answer;
}

/* The same, where the text is the external's own */
static char *AnswerWith(int p_success, char *p_text)
{
	char *t_answer = Answer(p_success, p_text, p_text != NULL ? strlen(p_text) : 0);
	free(p_text);
	return t_answer;
}

/* "nothing" is a group that is not given */
static const char *Group(const char *p_text)
{
	return Is(p_text, "nothing") ? NULL : p_text;
}

static char *AskArray(const char *p_name, bool p_utf8)
{
	int t_success, t_count = 0, t_length = 0;
	ExternalString *t_values;
	char **t_keys, *t_text, *t_answer;
	if (p_utf8)
		GetArrayUTF8(p_name, &t_count, NULL, NULL, True, &t_success);
	else
		GetArray(p_name, &t_count, NULL, NULL, &t_success);
	if (t_success != EXTERNAL_SUCCESS)
		return strdup("no");
	t_values = (ExternalString *)calloc(t_count + 1, sizeof(ExternalString));
	t_keys = (char **)calloc(t_count + 1, sizeof(char *));
	if (p_utf8)
		GetArrayUTF8(p_name, &t_count, t_values, t_keys, True, &t_success);
	else
		GetArray(p_name, &t_count, t_values, t_keys, &t_success);
	if (t_success != EXTERNAL_SUCCESS)
		t_count = 0;
	for(int i = 0; i < t_count; i++)
		t_length += strlen(t_keys[i]) + t_values[i] . length + 2;
	t_text = (char *)malloc(t_length + 1);
	t_length = 0;
	for(int i = 0; i < t_count; i++)
	{
		t_length += sprintf(t_text + t_length, "%s=", t_keys[i]);
		memcpy(t_text + t_length, t_values[i] . buffer, t_values[i] . length);
		t_length += t_values[i] . length;
		t_text[t_length++] = ';';
	}
	t_answer = Answer(t_success, t_text, t_length);
	free(t_text);
	free(t_values);
	free(t_keys);
	return t_answer;
}

static char *Ask(char *p_arguments[], bool u)
{
	const char *t_what = p_arguments[0], *a = p_arguments[1], *b = p_arguments[2], *c = p_arguments[3];
	char *t_text = NULL;
	int t_success = EXTERNAL_FAILURE;

	if (Is(t_what, "getGlobal"))
		t_text = (u ? GetGlobalUTF8 : GetGlobal)(a, &t_success);
	else if (Is(t_what, "setGlobal"))
		(u ? SetGlobalUTF8 : SetGlobal)(a, b, &t_success);
	else if (Is(t_what, "getVariable"))
		t_text = (u ? GetVariableUTF8 : GetVariable)(a, &t_success);
	else if (Is(t_what, "setVariable"))
		(u ? SetVariableUTF8 : SetVariable)(a, b, &t_success);
	else if (Is(t_what, "getElement"))
	{
		ExternalString t_value = {NULL, 0};
		if (u)
			GetVariableExUTF8(a, b, &t_value, True, &t_success);
		else
			GetVariableEx(a, b, &t_value, &t_success);
		return Answer(t_success, t_value . buffer, t_value . length);
	}
	else if (Is(t_what, "setElement"))
	{
		/* (with a zero byte behind it) */
		ExternalString t_value;
		t_value . buffer = c;
		t_value . length = (int)strlen(c) + 1;
		if (u)
			SetVariableExUTF8(a, b, &t_value, False, &t_success);
		else
			SetVariableEx(a, b, &t_value, &t_success);
	}
	else if (Is(t_what, "getArray"))
		return AskArray(a, u);
	else if (Is(t_what, "setArray"))
	{
		ExternalString t_values[2];
		char *t_keys[2];
		t_values[0] . buffer = b;
		t_values[0] . length = (int)strlen(b);
		t_values[1] . buffer = c;
		t_values[1] . length = (int)strlen(c);
		t_keys[0] = (char *)b;
		t_keys[1] = (char *)c;
		if (u)
			SetArrayUTF8(a, 2, t_values, t_keys, True, &t_success);
		else
			SetArray(a, 2, t_values, t_keys, &t_success);
	}
	else if (Is(t_what, "setNumbered"))
	{
		ExternalString t_value;
		t_value . buffer = b;
		t_value . length = (int)strlen(b);
		if (u)
			SetArrayUTF8(a, 1, &t_value, NULL, True, &t_success);
		else
			SetArray(a, 1, &t_value, NULL, &t_success);
	}
	else if (Is(t_what, "value"))
		t_text = (u ? EvalExprUTF8 : EvalExpr)(a, &t_success);
	else if (Is(t_what, "message"))
		(u ? SendCardMessageUTF8 : SendCardMessage)(a, &t_success);
	else if (Is(t_what, "fieldByName"))
		t_text = (u ? GetFieldByNameUTF8 : GetFieldByName)(Group(a), b, &t_success);
	else if (Is(t_what, "fieldByNum"))
		t_text = (u ? GetFieldByNumUTF8 : GetFieldByNum)(Group(a), atoi(b), &t_success);
	else if (Is(t_what, "fieldById"))
		t_text = (u ? GetFieldByIdUTF8 : GetFieldById)(Group(a), atoi(b), &t_success);
	else if (Is(t_what, "setFieldByName"))
		(u ? SetFieldByNameUTF8 : SetFieldByName)(Group(a), b, c, &t_success);
	else if (Is(t_what, "setFieldByNum"))
		(u ? SetFieldByNumUTF8 : SetFieldByNum)(Group(a), atoi(b), c, &t_success);
	else if (Is(t_what, "setFieldById"))
		(u ? SetFieldByIdUTF8 : SetFieldById)(Group(a), atoi(b), c, &t_success);
	else if (Is(t_what, "imageByName"))
		(u ? ShowImageByNameUTF8 : ShowImageByName)(Group(a), b, &t_success);
	else if (Is(t_what, "imageByNum"))
		(u ? ShowImageByNumUTF8 : ShowImageByNum)(Group(a), atoi(b), &t_success);
	else if (Is(t_what, "imageById"))
		(u ? ShowImageByIdUTF8 : ShowImageById)(Group(a), atoi(b), &t_success);
	else if (Is(t_what, "imageByLongId"))
		ShowImageByLongId(a, &t_success);
	else if (Is(t_what, "toUTF8"))
	{
		const char *t_converted = ConvertCStringFromNativeToUTF8(a, &t_success);
		return Answer(t_success, t_converted, t_converted != NULL ? strlen(t_converted) : 0);
	}
	else if (Is(t_what, "toNative"))
	{
		const char *t_converted = ConvertCStringToNativeFromUTF8(a, &t_success);
		return Answer(t_success, t_converted, t_converted != NULL ? strlen(t_converted) : 0);
	}
	else if (Is(t_what, "file"))
		t_success = (u ? SecurityCanAccessFileUTF8 : SecurityCanAccessFile)(a) ? EXTERNAL_SUCCESS : EXTERNAL_FAILURE;
	else
		return strdup("?");
	return AnswerWith(t_success, t_text);
}

static void AskNative(char *p_arguments[], int p_count, char **r_result, Bool *r_pass, Bool *r_error)
{
	*r_result = p_count == 4 ? Ask(p_arguments, false) : strdup("?");
	*r_pass = False;
	*r_error = False;
}

static void AskUTF8(char *p_arguments[], int p_count, char **r_result, Bool *r_pass, Bool *r_error)
{
	*r_result = p_count == 4 ? Ask(p_arguments, true) : strdup("?");
	*r_pass = False;
	*r_error = False;
}

/* This one says nothing: what its result is, or whether that is an error */
static void Silent(char *p_arguments[], int p_count, char **r_result, Bool *r_pass, Bool *r_error)
{
}

EXTERNAL_BEGIN_DECLARATIONS("oldexternal")
	EXTERNAL_DECLARE_FUNCTION("oldAsk", AskNative)
	EXTERNAL_DECLARE_FUNCTION_UTF8("oldAskUTF8", AskUTF8)
	EXTERNAL_DECLARE_FUNCTION("oldSilent", Silent)
EXTERNAL_END_DECLARATIONS
