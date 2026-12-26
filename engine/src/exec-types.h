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

#ifndef __MC_EXEC_TYPES__
#define __MC_EXEC_TYPES__

// The words that stand for a value in a script: one of several (an enum), any of
// several (a set), or what a property writes in a way of its own (a custom type).

#include "exec-value.h"

class MCExecContext;

////////////////////////////////////////////////////////////////////////////////

enum MCExecType
{
	/* A */ kMCExecTypeAny,
	/* B */ kMCExecTypeBoolean,
	/* N */ kMCExecTypeNumber,
	/* S */ kMCExecTypeString,
	/* M */ kMCExecTypeName,
	/* R */ kMCExecTypeArray,
	
	/* b */ kMCExecTypeBool,
	/* i */ kMCExecTypeInt,
	/* j */ kMCExecTypeInt64,
	/* u */ kMCExecTypeUInt,
	/* v */ kMCExecTypeUInt64,
	/* f */ kMCExecTypeFloat,
	/* d */ kMCExecTypeDouble,
	/* c */ kMCExecTypeNativeChar,
	
	/* X */ kMCExecTypeLegacyColor,
	/* Y */ kMCExecTypeLegacyPoint,
	/* Z */ kMCExecTypeLegacyRectangle,
	
	/* E */ kMCExecTypeEnum,
	/* T */ kMCExecTypeSet,
	/* C */ kMCExecTypeCustom,
};

struct MCExecSetTypeElementInfo
{
	const char *tag;
	uindex_t bit;
};

struct MCExecSetTypeInfo
{
	const char *name;
	uindex_t count;
	MCExecSetTypeElementInfo *elements;
};

struct MCExecEnumTypeElementInfo
{
	const char *tag;
	intenum_t value;
	bool read_only;
};

struct MCExecEnumTypeInfo
{
	const char *name;
	uindex_t count;
	MCExecEnumTypeElementInfo *elements;
};

void MCExecParseSet(MCExecContext& ctxt, MCExecSetTypeInfo *p_info, MCExecValue& x_value, intset_t& r_value);
void MCExecParseEnum(MCExecContext& ctxt, MCExecEnumTypeInfo *p_info, MCExecValue p_value, intenum_t& r_value);
void MCExecFormatSet(MCExecContext& ctxt, MCExecSetTypeInfo *p_info, intset_t t_value, MCExecValue& r_value);
void MCExecFormatEnum(MCExecContext& ctxt, MCExecEnumTypeInfo *p_info, intenum_t p_value, MCExecValue& r_value);

typedef void (*MCExecCustomTypeParseProc)(MCExecContext& ctxt, MCStringRef input, void *r_output);
typedef void (*MCExecCustomTypeFormatProc)(MCExecContext& ctxt, const void *input, MCStringRef& r_output);
typedef void (*MCExecCustomTypeFreeProc)(MCExecContext& ctxt, void *input);

struct MCExecCustomTypeInfo
{
	const char *name;
	uindex_t size;
	void *parse;
	void *format;
	void *free;
};

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_TYPES__
