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

/* An external as people make them with lcidlc, for external-context.livecodescript, which
 * compiles it. It says what an external can ask about the script that has called it. */

#include "../../../lcidlc/src/Support.mm"

/* What the last question found out. (The script asks for it with xtFound(): a message that no
 * script has sent has no other way to tell) */
static char s_found[4096];

/* A value, or the number of the error */
static void Found(LCError p_error, const char *p_value)
{
	if (p_error == kLCErrorNone)
		snprintf(s_found, sizeof(s_found), "%s", p_value != NULL ? p_value : "(nothing)");
	else
		snprintf(s_found, sizeof(s_found), "error %d", (int)p_error);
}

/* The name of an object, or the number of the error */
static void FoundObject(LCError p_error, LCObjectRef p_object)
{
	char *t_name = NULL;
	if (p_error == kLCErrorNone)
		p_error = LCObjectGet(p_object, kLCValueOptionAsCString, "name", NULL, &t_name);
	Found(p_error, t_name);
	free(t_name);
	if (p_object != NULL)
		LCObjectRelease(p_object);
}

static bool Is(const char *p_what, const char *p_name)
{
	return strcmp(p_what, p_name) == 0;
}

static void Ask(const char *p_what, const char *p_text)
{
	LCObjectRef t_object = NULL;
	char *t_text = NULL;
	bool t_flag = false;
	LCError t_error;

	if (Is(p_what, "me"))
		t_error = LCContextMe(&t_object), FoundObject(t_error, t_object);
	else if (Is(p_what, "target"))
		t_error = LCContextTarget(&t_object), FoundObject(t_error, t_object);
	else if (Is(p_what, "defaultStack"))
		t_error = LCContextDefaultStack(&t_object), FoundObject(t_error, t_object);
	else if (Is(p_what, "defaultCard"))
		t_error = LCContextDefaultCard(&t_object), FoundObject(t_error, t_object);
	else if (Is(p_what, "object"))
		t_error = LCObjectResolve(p_text, &t_object), FoundObject(t_error, t_object);
	else if (Is(p_what, "caseSensitive"))
		t_error = LCContextCaseSensitive(&t_flag), Found(t_error, t_flag ? "true" : "false");
	else if (Is(p_what, "convertOctals"))
		t_error = LCContextConvertOctals(&t_flag), Found(t_error, t_flag ? "true" : "false");
	else if (Is(p_what, "wholeMatches"))
		t_error = LCContextWholeMatches(&t_flag), Found(t_error, t_flag ? "true" : "false");
	else if (Is(p_what, "itemDelimiter"))
		t_error = LCContextItemDelimiter(kLCValueOptionAsCString, &t_text), Found(t_error, t_text);
	else if (Is(p_what, "lineDelimiter"))
		t_error = LCContextLineDelimiter(kLCValueOptionAsCString, &t_text), Found(t_error, t_text);
	else if (Is(p_what, "columnDelimiter"))
		t_error = LCContextColumnDelimiter(kLCValueOptionAsCString, &t_text), Found(t_error, t_text);
	else if (Is(p_what, "rowDelimiter"))
		t_error = LCContextRowDelimiter(kLCValueOptionAsCString, &t_text), Found(t_error, t_text);
	else if (Is(p_what, "it"))
		t_error = LCContextIt(kLCValueOptionAsCString, &t_text), Found(t_error, t_text);
	else if (Is(p_what, "value"))
		t_error = LCContextEvaluate(p_text, kLCValueOptionAsCString, &t_text), Found(t_error, t_text);
	else if (Is(p_what, "do"))
		Found(LCContextExecute(p_text, 0), "done");
	else if (Is(p_what, "number"))
	{
		/* As text, in the script's own number format */
		double t_number = 2.0 / 3.0;
		MCVariableRef t_value = NULL;
		t_error = (LCError)MCVariableCreate(&t_value);
		if (t_error == kLCErrorNone)
			t_error = LCValueStore(t_value, kLCValueOptionAsReal, &t_number);
		if (t_error == kLCErrorNone)
			t_error = LCValueFetch(t_value, kLCValueOptionAsCString, &t_text);
		if (t_value != NULL)
			MCVariableRelease(t_value);
		Found(t_error, t_text);
	}
	else if (Is(p_what, "setIt"))
	{
		MCVariableRef t_it = NULL;
		t_error = (LCError)s_interface->context_query_legacy(kMCExternalContextVarIt, &t_it);
		if (t_error == kLCErrorNone && t_it != NULL)
			t_error = LCValueStore(t_it, kLCValueOptionAsCString, (void *)&p_text);
		Found(t_error, t_it != NULL ? "done" : "(nothing)");
	}
	else
		Found(kLCErrorNone, "unknown");

	free(t_text);
}

/* The two parameters of xtAsk and xtLater. The second may be missing */
static bool Fetch(MCVariableRef *argv, uint32_t argc, char *&r_what, char *&r_text)
{
	r_what = r_text = NULL;
	if (argc > 0 && LCValueFetch(argv[0], kLCValueOptionAsCString, &r_what) == kLCErrorNone &&
		(argc > 1 ? LCValueFetch(argv[1], kLCValueOptionAsCString, &r_text) == kLCErrorNone
		          : (r_text = strdup("")) != NULL))
		return true;
	free(r_what);
	return false;
}

/* xtAsk pWhat [, pText]: asks what an external can ask. The result has it too. With no pWhat
 * the external says that something is wrong, which is an error of the script */
static bool handler__xtAsk(MCVariableRef *argv, uint32_t argc, MCVariableRef result)
{
	char *t_what, *t_text;
	if (!Fetch(argv, argc, t_what, t_text))
	{
		const char *t_message = "xtAsk: what?";
		LCValueStore(result, kLCValueOptionAsCString, &t_message);
		return false;
	}
	Ask(t_what, t_text);
	free(t_what);
	free(t_text);

	const char *t_found = s_found;
	LCValueStore(result, kLCValueOptionAsCString, &t_found);
	return true;
}

/* xtLater pWhat [, pText]: asks it when the engine comes to it, and not in a handler of the
 * external: as an external does that has waited for something on a thread of its own */
struct Question
{
	char *what, *text;
};

static void AskNow(void *p_question, unsigned int p_flags)
{
	Question *t_question = (Question *)p_question;
	if ((p_flags & kLCPostOnMainThreadFlagCancelled) == 0)
		Ask(t_question->what, t_question->text);
	free(t_question->what);
	free(t_question->text);
	delete t_question;
}

static bool handler__xtLater(MCVariableRef *argv, uint32_t argc, MCVariableRef result)
{
	Question *t_question = new Question;
	if (Fetch(argv, argc, t_question->what, t_question->text))
		return LCPostOnMainThread(0, AskNow, t_question) == kLCErrorNone;
	delete t_question;
	return false;
}

/* xtSet pVariable, pValue: a parameter that is given by its name */
static bool handler__xtSet(MCVariableRef *argv, uint32_t argc, MCVariableRef result)
{
	char *t_text = NULL;
	if (argc == 2 && LCValueFetch(argv[1], kLCValueOptionAsCString, &t_text) == kLCErrorNone)
		Found(LCValueStore(argv[0], kLCValueOptionAsCString, &t_text), "done");
	free(t_text);
	return true;
}

static bool handler__xtFound(MCVariableRef *argv, uint32_t argc, MCVariableRef result)
{
	const char *t_found = s_found;
	LCValueStore(result, kLCValueOptionAsCString, &t_found);
	s_found[0] = '\0';
	return true;
}

static MCExternalHandler s_handlers[] =
{
	{ 1, "xtAsk", handler__xtAsk },
	{ 1, "xtLater", handler__xtLater },
	{ 1, "xtSet", handler__xtSet },
	{ 2, "xtFound", handler__xtFound },
	{ 0, NULL, NULL }
};

/* (What lcidlc writes at the end of each external) */
#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif

EXPORT MCExternalInfo *MCExternalDescribe(void)
{
	static MCExternalInfo s_info = { 1, 0, "externalcontext", s_handlers };
	return &s_info;
}

EXPORT bool MCExternalInitialize(MCExternalInterface *p_interface)
{
	s_interface = p_interface;
	return s_interface->version >= 3;
}
