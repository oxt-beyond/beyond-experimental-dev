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
   Seth Morrow (2026), Tom Perry (2026), Mark Wieder (2026),
   Emily-Elizabeth Howard (2026) and Stam Kapetanakis (2026); its Git
   history and CHANGELOG.md say what changed. */

#ifndef __MC_EXEC_ENGINE__
#define __MC_EXEC_ENGINE__

// Messages, stacks in use, do, wait, and what the engine says of itself.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

struct MCEngineNumberFormat;

extern MCExecCustomTypeInfo *kMCEngineNumberFormatTypeInfo;
extern MCExecSetTypeInfo *kMCEngineSecurityCategoriesTypeInfo;

void MCEngineEvalVersion(MCExecContext& ctxt, MCNameRef& r_name);
void MCEngineEvalBuildNumber(MCExecContext& ctxt, integer_t& r_build_number);
void MCEngineEvalPlatform(MCExecContext& ctxt, MCNameRef& r_name);
void MCEngineEvalEnvironment(MCExecContext& ctxt, MCNameRef& r_name);
void MCEngineEvalMachine(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalProcessor(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalSystemVersion(MCExecContext& ctxt, MCStringRef& r_string);

void MCEngineEvalCommandNames(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalConstantNames(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalFunctionNames(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalPropertyNames(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalGlobalNames(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalLocalNames(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalVariableNames(MCExecContext& ctxt, MCStringRef& r_string);

void MCEngineEvalParam(MCExecContext& ctxt, integer_t p_index, MCValueRef& r_value);
void MCEngineEvalParamCount(MCExecContext& ctxt, integer_t& r_count);
void MCEngineEvalParams(MCExecContext& ctxt, MCStringRef& r_string);

void MCEngineEvalResult(MCExecContext& ctxt, MCValueRef& r_value);

void MCEngineEvalBackScripts(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalFrontScripts(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalPendingMessages(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalInterrupt(MCExecContext& ctxt, bool& r_bool);

void MCEngineEvalMe(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalTarget(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalTargetContents(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalOwner(MCExecContext& ctxt, MCObjectPtr p_object, MCStringRef& r_string);

void MCEngineEvalScriptLimits(MCExecContext& ctxt, MCStringRef& r_string);
void MCEngineEvalSysError(MCExecContext& ctxt, uinteger_t& r_error);

void MCEngineEvalValue(MCExecContext& ctxt, MCStringRef p_script, MCValueRef& r_value);
void MCEngineEvalValueWithObject(MCExecContext& ctxt, MCStringRef p_script, MCObjectPtr p_object, MCValueRef& r_value);

bool MCEngineEvalValueAsObject(MCValueRef p_value, bool p_strict, MCObjectPtr& r_object, bool& r_parse_error);
void MCEngineEvalValueAsObject(MCExecContext& ctxt, MCValueRef p_value, MCObjectPtr& r_object);
void MCEngineEvalOwnerAsObject(MCExecContext& ctxt, MCObjectPtr p_object, MCObjectPtr& r_owner);
void MCEngineEvalTemplateAsObject(MCExecContext& ctxt, uinteger_t p_template_type, MCObjectPtr& r_object);
void MCEngineEvalMeAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCEngineEvalMenuObjectAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCEngineEvalTargetAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCEngineEvalErrorObjectAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);

void MCEngineExecGet(MCExecContext& ctxt, /* take */ MCExecValue& value);
void MCEngineExecPutIntoVariable(MCExecContext& ctxt, MCValueRef value, int where, MCVariableChunkPtr t_target);
void MCEngineExecPutIntoVariable(MCExecContext& ctxt, MCExecValue value, int where, MCVariableChunkPtr t_target);
void MCEngineExecPutOutput(MCExecContext& ctxt, MCStringRef value);
void MCEngineExecPutOutputUnicode(MCExecContext& ctxt, MCDataRef value);

void MCEngineExecDo(MCExecContext& ctxt, MCStringRef p_script, int p_line, int p_pos);
void MCEngineExecDoInCaller(MCExecContext& ctxt, MCStringRef p_script, int p_line, int p_pos);
void MCEngineExecInsertScriptOfObjectInto(MCExecContext& ctxt, MCObject *p_script, bool p_in_front);
void MCEngineExecQuit(MCExecContext& ctxt, integer_t p_retcode);

void MCEngineExecCancelMessage(MCExecContext& ctxt, integer_t p_id);

void MCEngineExecDeleteVariable(MCExecContext& ctxt, MCVarref *p_target);
void MCEngineExecDeleteVariableChunks(MCExecContext& ctxt, MCVariableChunkPtr *chunk, uindex_t chunk_count);

void MCEngineExecRemoveAllScriptsFrom(MCExecContext& ctxt, bool p_in_front);
void MCEngineExecRemoveScriptOfObjectFrom(MCExecContext& ctxt, MCObject *p_script, bool p_in_front);

void MCEngineExecWaitFor(MCExecContext& ctxt, double p_delay, int p_units, bool p_messages);
void MCEngineExecWaitUntil(MCExecContext& ctxt, MCExpression *p_condition, bool p_messages);
void MCEngineExecWaitWhile(MCExecContext& ctxt, MCExpression *p_condition, bool p_messages);

void MCEngineExecStartUsingStack(MCExecContext& ctxt, MCStack *p_stack);
void MCEngineExecStartUsingStackByName(MCExecContext& ctxt, MCStringRef p_name);

void MCEngineExecStopUsingStack(MCExecContext& ctxt, MCStack *p_stack);
void MCEngineExecStopUsingStackByName(MCExecContext& ctxt, MCStringRef p_name);

void MCEngineExecDispatch(MCExecContext& ctxt, int handler_type, MCNameRef message, MCObjectPtr *target, MCParameter *params);
void MCEngineExecSend(MCExecContext& ctxt, MCStringRef script, MCObjectPtr *target);
void MCEngineExecSendScript(MCExecContext& ctxt, MCStringRef script, MCObjectPtr *target);
void MCEngineExecSendInTime(MCExecContext& ctxt, MCStringRef script, MCObjectPtr target, double p_delay, int p_units);
void MCEngineExecCall(MCExecContext& ctxt, MCStringRef script, MCObjectPtr *target);

void MCEngineExecLockErrors(MCExecContext& ctxt);
void MCEngineExecLockMessages(MCExecContext& ctxt);

void MCEngineExecUnlockErrors(MCExecContext& ctxt);
void MCEngineExecUnlockMessages(MCExecContext& ctxt);

void MCEngineExecSet(MCExecContext& ctxt, MCProperty *target, MCValueRef value);
void MCEngineExecReturn(MCExecContext& ctxt, MCValueRef value);
void MCEngineExecReturnValue(MCExecContext& ctxt, MCValueRef value);
void MCEngineExecReturnError(MCExecContext& ctxt, MCValueRef value);

void MCEngineExecLoadExtension(MCExecContext& ctxt, MCStringRef filename, MCStringRef resource_path);
void MCEngineExecUnloadExtension(MCExecContext& ctxt, MCStringRef filename);

void MCEngineLoadExtensionFromData(MCExecContext& ctxt, MCDataRef p_extension_data, MCStringRef p_resource_path);

void MCEngineSetCaseSensitive(MCExecContext& ctxt, bool p_value);
void MCEngineGetCaseSensitive(MCExecContext& ctxt, bool& r_value);
void MCEngineSetFormSensitive(MCExecContext& ctxt, bool p_value);
void MCEngineGetFormSensitive(MCExecContext& ctxt, bool& r_value);
void MCEngineSetCenturyCutOff(MCExecContext& ctxt, integer_t p_value);
void MCEngineGetCenturyCutOff(MCExecContext& ctxt, integer_t& r_value);
void MCEngineSetConvertOctals(MCExecContext& ctxt, bool p_value);
void MCEngineGetConvertOctals(MCExecContext& ctxt, bool& r_value);
void MCEngineGetLegacyCharBreaks(MCExecContext& ctxt, bool& r_value);
void MCEngineSetLegacyCharBreaks(MCExecContext& ctxt, bool p_value);
void MCEngineSetItemDelimiter(MCExecContext& ctxt, MCStringRef p_value);
void MCEngineGetItemDelimiter(MCExecContext& ctxt, MCStringRef& r_value);
void MCEngineSetLineDelimiter(MCExecContext& ctxt, MCStringRef p_value);
void MCEngineGetLineDelimiter(MCExecContext& ctxt, MCStringRef& r_value);
void MCEngineSetColumnDelimiter(MCExecContext& ctxt, MCStringRef p_value);
void MCEngineGetColumnDelimiter(MCExecContext& ctxt, MCStringRef& r_value);
void MCEngineSetRowDelimiter(MCExecContext& ctxt, MCStringRef p_value);
void MCEngineGetRowDelimiter(MCExecContext& ctxt, MCStringRef& r_value);
void MCEngineSetWholeMatches(MCExecContext& ctxt, bool p_value);
void MCEngineGetWholeMatches(MCExecContext& ctxt, bool& r_value);
void MCEngineSetSequencesAsLists(MCExecContext& ctxt, bool p_value);
void MCEngineGetSequencesAsLists(MCExecContext& ctxt, bool& r_value);
void MCEngineSetUseSystemDate(MCExecContext& ctxt, bool p_value);
void MCEngineGetUseSystemDate(MCExecContext& ctxt, bool& r_value);
void MCEngineSetUseUnicode(MCExecContext& ctxt, bool p_value);
void MCEngineGetUseUnicode(MCExecContext& ctxt, bool& r_value);
void MCEngineSetNumberFormat(MCExecContext& ctxt, const MCEngineNumberFormat& format);
void MCEngineGetNumberFormat(MCExecContext& ctxt, MCEngineNumberFormat& r_format);

void MCEngineInitializeSettings(void);

void MCEngineGetScriptExecutionErrors(MCExecContext& ctxt, MCStringRef &r_value);
void MCEngineGetScriptParsingErrors(MCExecContext& ctxt, MCStringRef &r_value);
void MCEngineGetAllowInterrupts(MCExecContext& ctxt, bool& r_value);
void MCEngineSetAllowInterrupts(MCExecContext& ctxt, bool p_value);
void MCEngineGetExplicitVariables(MCExecContext& ctxt, bool& r_value);
void MCEngineSetExplicitVariables(MCExecContext& ctxt, bool p_value);
void MCEngineGetPreserveVariables(MCExecContext& ctxt, bool& r_value);
void MCEngineSetPreserveVariables(MCExecContext& ctxt, bool p_value);

void MCEngineGetStackLimit(MCExecContext& ctxt, uinteger_t& r_limit);
void MCEngineGetEffectiveStackLimit(MCExecContext& ctxt, uinteger_t& r_limit);
void MCEngineSetStackLimit(MCExecContext& ctxt, uinteger_t limit);

void MCEngineGetSecureMode(MCExecContext& ctxt, bool& r_value);
void MCEngineSetSecureMode(MCExecContext& ctxt, bool p_value);
void MCEngineGetSecurityCategories(MCExecContext& ctxt, intset_t& r_value);
void MCEngineGetSecurityPermissions(MCExecContext& ctxt, intset_t& r_value);
void MCEngineSetSecurityPermissions(MCExecContext& ctxt, intset_t p_value);

void MCEngineGetRecursionLimit(MCExecContext& ctxt, uinteger_t& r_value);
void MCEngineSetRecursionLimit(MCExecContext& ctxt, uinteger_t p_value);

void MCEngineGetAddress(MCExecContext& ctxt, MCStringRef &r_value);
void MCEngineGetStacksInUse(MCExecContext& ctxt, MCStringRef &r_value);

void MCEngineMarkVariable(MCExecContext& ctxt, MCVarref *p_variable, bool p_data, MCMarkedText& r_mark);

void MCEngineEvalRandomUuid(MCExecContext& ctxt, MCStringRef& r_uuid);
void MCEngineEvalMD5Uuid(MCExecContext& ctxt, MCStringRef p_namespace_id, MCStringRef p_name, MCStringRef& r_uuid);
void MCEngineEvalSHA1Uuid(MCExecContext& ctxt, MCStringRef p_namespace_id, MCStringRef p_name, MCStringRef& r_uuid);

void MCEngineGetEditionType(MCExecContext& ctxt, MCStringRef& r_edition);

void MCEngineGetLoadedExtensions(MCExecContext& ctxt, MCProperListRef& r_extensions);

void MCEngineEvalIsStrictlyNothing(MCExecContext& ctxt, MCValueRef value, bool& r_result);
void MCEngineEvalIsNotStrictlyNothing(MCExecContext& ctxt, MCValueRef value, bool& r_result);
void MCEngineEvalIsStrictlyABoolean(MCExecContext& ctxt, MCValueRef value, bool& r_result);
void MCEngineEvalIsNotStrictlyABoolean(MCExecContext& ctxt, MCValueRef value, bool& r_result);
void MCEngineEvalIsStrictlyAnInteger(MCExecContext& ctxt, MCValueRef value, bool& r_result);
void MCEngineEvalIsNotStrictlyAnInteger(MCExecContext& ctxt, MCValueRef value, bool& r_result);
void MCEngineEvalIsStrictlyAReal(MCExecContext& ctxt, MCValueRef value, bool& r_result);
void MCEngineEvalIsNotStrictlyAReal(MCExecContext& ctxt, MCValueRef value, bool& r_result);
void MCEngineEvalIsStrictlyAString(MCExecContext& ctxt, MCValueRef value, bool& r_result);
void MCEngineEvalIsNotStrictlyAString(MCExecContext& ctxt, MCValueRef value, bool& r_result);
void MCEngineEvalIsStrictlyABinaryString(MCExecContext& ctxt, MCValueRef value, bool& r_result);
void MCEngineEvalIsNotStrictlyABinaryString(MCExecContext& ctxt, MCValueRef value, bool& r_result);
void MCEngineEvalIsStrictlyAnArray(MCExecContext& ctxt, MCValueRef value, bool& r_result);
void MCEngineEvalIsNotStrictlyAnArray(MCExecContext& ctxt, MCValueRef value, bool& r_result);

bool MCEngineOpenCommandLine(int argc, MCStringRef argv[]);
void MCEngineCloseCommandLine(void);
void MCEngineEvalCommandName(MCExecContext& ctxt, MCStringRef& r_result);
void MCEngineEvalCommandArguments(MCExecContext& ctxt, MCArrayRef& r_result);
void MCEngineEvalCommandArgumentAtIndex(MCExecContext& ctxt, uinteger_t t_index, MCStringRef& r_result);
void MCEngineGetRevLibraryMappingByKey(MCExecContext& ctxt, MCNameRef p_library, MCStringRef& r_mapping);
void MCEngineSetRevLibraryMappingByKey(MCExecContext& ctxt, MCNameRef p_library, MCStringRef p_mapping);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_ENGINE__
