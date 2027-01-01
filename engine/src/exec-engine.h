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

#ifndef __OXT_EXEC_ENGINE__
#define __OXT_EXEC_ENGINE__

// Messages, stacks in use, do, wait, and what the engine says of itself.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

struct OXTEngineNumberFormat;

extern OXTExecCustomTypeInfo *kOXTEngineNumberFormatTypeInfo;
extern OXTExecSetTypeInfo *kOXTEngineSecurityCategoriesTypeInfo;

void OXTEngineEvalVersion(OXTExecContext& ctxt, OXTNameRef& r_name);
void OXTEngineEvalBuildNumber(OXTExecContext& ctxt, integer_t& r_build_number);
void OXTEngineEvalPlatform(OXTExecContext& ctxt, OXTNameRef& r_name);
void OXTEngineEvalEnvironment(OXTExecContext& ctxt, OXTNameRef& r_name);
void OXTEngineEvalMachine(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalProcessor(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalSystemVersion(OXTExecContext& ctxt, OXTStringRef& r_string);

void OXTEngineEvalCommandNames(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalConstantNames(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalFunctionNames(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalPropertyNames(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalGlobalNames(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalLocalNames(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalVariableNames(OXTExecContext& ctxt, OXTStringRef& r_string);

void OXTEngineEvalParam(OXTExecContext& ctxt, integer_t p_index, OXTValueRef& r_value);
void OXTEngineEvalParamCount(OXTExecContext& ctxt, integer_t& r_count);
void OXTEngineEvalParams(OXTExecContext& ctxt, OXTStringRef& r_string);

void OXTEngineEvalResult(OXTExecContext& ctxt, OXTValueRef& r_value);

void OXTEngineEvalBackScripts(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalFrontScripts(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalPendingMessages(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalInterrupt(OXTExecContext& ctxt, bool& r_bool);

void OXTEngineEvalMe(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalTarget(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalTargetContents(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalOwner(OXTExecContext& ctxt, OXTObjectPtr p_object, OXTStringRef& r_string);

void OXTEngineEvalScriptLimits(OXTExecContext& ctxt, OXTStringRef& r_string);
void OXTEngineEvalSysError(OXTExecContext& ctxt, uinteger_t& r_error);

void OXTEngineEvalValue(OXTExecContext& ctxt, OXTStringRef p_script, OXTValueRef& r_value);
void OXTEngineEvalValueWithObject(OXTExecContext& ctxt, OXTStringRef p_script, OXTObjectPtr p_object, OXTValueRef& r_value);

void OXTEngineEvalOwnerAsObject(OXTExecContext& ctxt, OXTObjectPtr p_object, OXTObjectPtr& r_owner);
void OXTEngineEvalTemplateAsObject(OXTExecContext& ctxt, uinteger_t p_template_type, OXTObjectPtr& r_object);
void OXTEngineEvalMenuObjectAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object);
void OXTEngineEvalTargetAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object);
void OXTEngineEvalErrorObjectAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object);

void OXTEngineExecPutIntoVariable(OXTExecContext& ctxt, OXTValueRef value, int where, OXTVariableChunkPtr t_target);
void OXTEngineExecPutIntoVariable(OXTExecContext& ctxt, OXTExecValue value, int where, OXTVariableChunkPtr t_target);
void OXTEngineExecPutOutput(OXTExecContext& ctxt, OXTStringRef value);
void OXTEngineExecPutOutputUnicode(OXTExecContext& ctxt, OXTDataRef value);

void OXTEngineExecDo(OXTExecContext& ctxt, OXTStringRef p_script, int p_line, int p_pos);
void OXTEngineExecDoInCaller(OXTExecContext& ctxt, OXTStringRef p_script, int p_line, int p_pos);
void OXTEngineExecInsertScriptOfObjectInto(OXTExecContext& ctxt, OXTObject *p_script, bool p_in_front);
void OXTEngineExecQuit(OXTExecContext& ctxt, integer_t p_retcode);

void OXTEngineExecCancelMessage(OXTExecContext& ctxt, integer_t p_id);

void OXTEngineExecDeleteVariable(OXTExecContext& ctxt, OXTVarref *p_target);
void OXTEngineExecDeleteVariableChunks(OXTExecContext& ctxt, OXTVariableChunkPtr *chunk, uindex_t chunk_count);

void OXTEngineExecRemoveAllScriptsFrom(OXTExecContext& ctxt, bool p_in_front);
void OXTEngineExecRemoveScriptOfObjectFrom(OXTExecContext& ctxt, OXTObject *p_script, bool p_in_front);

void OXTEngineExecWaitFor(OXTExecContext& ctxt, double p_delay, int p_units, bool p_messages);
void OXTEngineExecWaitUntil(OXTExecContext& ctxt, OXTExpression *p_condition, bool p_messages);
void OXTEngineExecWaitWhile(OXTExecContext& ctxt, OXTExpression *p_condition, bool p_messages);

void OXTEngineExecStartUsingStack(OXTExecContext& ctxt, OXTStack *p_stack);
void OXTEngineExecStartUsingStackByName(OXTExecContext& ctxt, OXTStringRef p_name);

void OXTEngineExecStopUsingStack(OXTExecContext& ctxt, OXTStack *p_stack);
void OXTEngineExecStopUsingStackByName(OXTExecContext& ctxt, OXTStringRef p_name);

void OXTEngineExecDispatch(OXTExecContext& ctxt, int handler_type, OXTNameRef message, OXTObjectPtr *target, OXTParameter *params);
void OXTEngineExecSend(OXTExecContext& ctxt, OXTStringRef script, OXTObjectPtr *target);
void OXTEngineExecSendScript(OXTExecContext& ctxt, OXTStringRef script, OXTObjectPtr *target);
void OXTEngineExecSendInTime(OXTExecContext& ctxt, OXTStringRef script, OXTObjectPtr target, double p_delay, int p_units);
void OXTEngineExecCall(OXTExecContext& ctxt, OXTStringRef script, OXTObjectPtr *target);

void OXTEngineExecLockErrors(OXTExecContext& ctxt);
void OXTEngineExecLockMessages(OXTExecContext& ctxt);

void OXTEngineExecUnlockErrors(OXTExecContext& ctxt);
void OXTEngineExecUnlockMessages(OXTExecContext& ctxt);

void OXTEngineExecSet(OXTExecContext& ctxt, OXTProperty *target, OXTValueRef value);

void OXTEngineExecLoadExtension(OXTExecContext& ctxt, OXTStringRef filename, OXTStringRef resource_path);
void OXTEngineExecUnloadExtension(OXTExecContext& ctxt, OXTStringRef filename);

void OXTEngineLoadExtensionFromData(OXTExecContext& ctxt, OXTDataRef p_extension_data, OXTStringRef p_resource_path);

void OXTEngineSetCaseSensitive(OXTExecContext& ctxt, bool p_value);
void OXTEngineGetCaseSensitive(OXTExecContext& ctxt, bool& r_value);
void OXTEngineSetFormSensitive(OXTExecContext& ctxt, bool p_value);
void OXTEngineGetFormSensitive(OXTExecContext& ctxt, bool& r_value);
void OXTEngineSetCenturyCutOff(OXTExecContext& ctxt, integer_t p_value);
void OXTEngineGetCenturyCutOff(OXTExecContext& ctxt, integer_t& r_value);
void OXTEngineSetConvertOctals(OXTExecContext& ctxt, bool p_value);
void OXTEngineGetConvertOctals(OXTExecContext& ctxt, bool& r_value);
void OXTEngineGetLegacyCharBreaks(OXTExecContext& ctxt, bool& r_value);
void OXTEngineSetLegacyCharBreaks(OXTExecContext& ctxt, bool p_value);
void OXTEngineSetItemDelimiter(OXTExecContext& ctxt, OXTStringRef p_value);
void OXTEngineGetItemDelimiter(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTEngineSetLineDelimiter(OXTExecContext& ctxt, OXTStringRef p_value);
void OXTEngineGetLineDelimiter(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTEngineSetColumnDelimiter(OXTExecContext& ctxt, OXTStringRef p_value);
void OXTEngineGetColumnDelimiter(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTEngineSetRowDelimiter(OXTExecContext& ctxt, OXTStringRef p_value);
void OXTEngineGetRowDelimiter(OXTExecContext& ctxt, OXTStringRef& r_value);
void OXTEngineSetWholeMatches(OXTExecContext& ctxt, bool p_value);
void OXTEngineGetWholeMatches(OXTExecContext& ctxt, bool& r_value);
void OXTEngineSetSequencesAsLists(OXTExecContext& ctxt, bool p_value);
void OXTEngineGetSequencesAsLists(OXTExecContext& ctxt, bool& r_value);
void OXTEngineSetUseSystemDate(OXTExecContext& ctxt, bool p_value);
void OXTEngineGetUseSystemDate(OXTExecContext& ctxt, bool& r_value);
void OXTEngineSetUseUnicode(OXTExecContext& ctxt, bool p_value);
void OXTEngineGetUseUnicode(OXTExecContext& ctxt, bool& r_value);
void OXTEngineSetNumberFormat(OXTExecContext& ctxt, const OXTEngineNumberFormat& format);
void OXTEngineGetNumberFormat(OXTExecContext& ctxt, OXTEngineNumberFormat& r_format);

void OXTEngineGetScriptExecutionErrors(OXTExecContext& ctxt, OXTStringRef &r_value);
void OXTEngineGetScriptParsingErrors(OXTExecContext& ctxt, OXTStringRef &r_value);
void OXTEngineGetAllowInterrupts(OXTExecContext& ctxt, bool& r_value);
void OXTEngineSetAllowInterrupts(OXTExecContext& ctxt, bool p_value);
void OXTEngineGetExplicitVariables(OXTExecContext& ctxt, bool& r_value);
void OXTEngineSetExplicitVariables(OXTExecContext& ctxt, bool p_value);
void OXTEngineGetPreserveVariables(OXTExecContext& ctxt, bool& r_value);
void OXTEngineSetPreserveVariables(OXTExecContext& ctxt, bool p_value);

void OXTEngineGetStackLimit(OXTExecContext& ctxt, uinteger_t& r_limit);
void OXTEngineGetEffectiveStackLimit(OXTExecContext& ctxt, uinteger_t& r_limit);
void OXTEngineSetStackLimit(OXTExecContext& ctxt, uinteger_t limit);

void OXTEngineGetSecureMode(OXTExecContext& ctxt, bool& r_value);
void OXTEngineSetSecureMode(OXTExecContext& ctxt, bool p_value);
void OXTEngineGetSecurityCategories(OXTExecContext& ctxt, intset_t& r_value);
void OXTEngineGetSecurityPermissions(OXTExecContext& ctxt, intset_t& r_value);
void OXTEngineSetSecurityPermissions(OXTExecContext& ctxt, intset_t p_value);

void OXTEngineGetRecursionLimit(OXTExecContext& ctxt, uinteger_t& r_value);
void OXTEngineSetRecursionLimit(OXTExecContext& ctxt, uinteger_t p_value);

void OXTEngineGetAddress(OXTExecContext& ctxt, OXTStringRef &r_value);
void OXTEngineGetStacksInUse(OXTExecContext& ctxt, OXTStringRef &r_value);

void OXTEngineMarkVariable(OXTExecContext& ctxt, OXTExpression *p_variable, bool p_data, OXTMarkedText& r_mark);

void OXTEngineEvalRandomUuid(OXTExecContext& ctxt, OXTStringRef& r_uuid);
void OXTEngineEvalMD5Uuid(OXTExecContext& ctxt, OXTStringRef p_namespace_id, OXTStringRef p_name, OXTStringRef& r_uuid);
void OXTEngineEvalSHA1Uuid(OXTExecContext& ctxt, OXTStringRef p_namespace_id, OXTStringRef p_name, OXTStringRef& r_uuid);

void OXTEngineGetEditionType(OXTExecContext& ctxt, OXTStringRef& r_edition);

void OXTEngineGetLoadedExtensions(OXTExecContext& ctxt, OXTProperListRef& r_extensions);

bool OXTEngineOpenCommandLine(int argc, OXTStringRef argv[]);
void OXTEngineCloseCommandLine(void);
void OXTEngineEvalCommandName(OXTExecContext& ctxt, OXTStringRef& r_result);
void OXTEngineEvalCommandArguments(OXTExecContext& ctxt, OXTArrayRef& r_result);
void OXTEngineEvalCommandArgumentAtIndex(OXTExecContext& ctxt, uinteger_t t_index, OXTStringRef& r_result);
void OXTEngineGetRevLibraryMappingByKey(OXTExecContext& ctxt, OXTNameRef p_library, OXTStringRef& r_mapping);
void OXTEngineSetRevLibraryMappingByKey(OXTExecContext& ctxt, OXTNameRef p_library, OXTStringRef p_mapping);

////////////////////////////////////////////////////////////////////////////////

#endif // __OXT_EXEC_ENGINE__
