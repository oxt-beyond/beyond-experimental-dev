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

#ifndef __DATETIME__
#define __DATETIME__

#include "dateformat.h"

// The names and forms of English, which dates and times have unless the useSystemDate is true
const MCDateTimeLocale *MCDateTimeGetEnglishLocale(void);

extern bool MCDateTimeInitialize();
extern bool MCDateTimeFinalize();

extern void MCD_date(MCExecContext& ctxt, Properties p_format, MCStringRef& r_date);
extern void MCD_time(MCExecContext& ctxt, Properties p_format, MCStringRef& r_time);
extern bool MCD_monthnames(MCExecContext& ctxt, Properties p_format, MCListRef& r_list);
extern bool MCD_weekdaynames(MCExecContext& ctxt, Properties p_format, MCListRef& r_list);
extern void MCD_dateformat(MCExecContext& ctxt, Properties p_format, MCStringRef& r_dateformat);

extern bool MCD_convert(MCExecContext& ctxt, MCValueRef p_input,
						Convert_form p_primary_from, Convert_form p_secondary_from,
						Convert_form p_primary_to, Convert_form p_secondary_to,
						MCStringRef& r_converted);

extern bool MCD_convert_to_datetime(MCExecContext& ctxt, MCValueRef p_input, Convert_form p_primary_from, Convert_form p_secondary_from, MCDateTime &r_datetime);
extern bool MCD_convert_from_datetime(MCExecContext& ctxt, MCDateTime p_datetime, Convert_form p_primary_from, Convert_form p_secondary_from, MCValueRef &r_output);

// OXT-Beyond: the engine's seconds p_seconds (from 1970, universal time)
//   as HyperCard's, from 1904 in local time, for "the seconds" in a stack
//   whose hyperTalkCompatible is true (date.cpp)
extern bool MCD_hypertalk_seconds(double p_seconds, double& r_seconds);

#endif
