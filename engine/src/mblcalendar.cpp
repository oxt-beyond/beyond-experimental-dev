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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "globals.h"
#include "stack.h"
#include "image.h"
#include "param.h"
#include "exec.h"

#include "mblsyntax.h"

#include "mblcalendar.h"

////////////////////////////////////////////////////////////////////////////////

// The value of a key as a text, as a whole number (0 if it is no number), or as a date. False
// if it isn't there, or is no text or date
static bool fetch_text(OXTExecContext& ctxt, OXTArrayRef p_array, OXTNameRef p_key, OXTAutoStringRef& r_text)
{
    OXTValueRef t_value;
    r_text . Reset();
    return OXTArrayFetchValue(p_array, false, p_key, t_value) &&
        ctxt . ConvertToString(t_value, &r_text);
}

static bool fetch_integer(OXTExecContext& ctxt, OXTArrayRef p_array, OXTNameRef p_key, int& r_number)
{
    OXTValueRef t_value;
    OXTAutoNumberRef t_number;
    if (!OXTArrayFetchValue(p_array, false, p_key, t_value))
        return false;
    r_number = ctxt . ConvertToNumber(t_value, &t_number) ? OXTNumberFetchAsInteger(*t_number) : 0;
    return true;
}

static bool fetch_date(OXTExecContext& ctxt, OXTArrayRef p_array, OXTNameRef p_key, OXTDateTime& r_date)
{
    OXTValueRef t_value;
    return OXTArrayFetchValue(p_array, false, p_key, t_value) &&
        OXTD_convert_to_datetime(ctxt, t_value, CF_SECONDS, CF_SECONDS, r_date);
}

bool OXTArrayDataToCalendar (OXTArrayRef p_array, OXTCalendar& r_calendar)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_allday;
    if (!fetch_text(ctxt, p_array, OXTNAME("allday"), t_allday))
        return false;
    r_calendar.mcallday = OXTStringIsEqualTo(*t_allday, kOXTTrueString, kOXTCompareCaseless);
    
    return fetch_text(ctxt, p_array, OXTNAME("note"), r_calendar.mcnote) &&
        fetch_text(ctxt, p_array, OXTNAME("title"), r_calendar.mctitle) &&
        fetch_text(ctxt, p_array, OXTNAME("location"), r_calendar.mclocation) &&
        fetch_text(ctxt, p_array, OXTNAME("calendar"), r_calendar.mccalendar) &&
        fetch_text(ctxt, p_array, OXTNAME("frequency"), r_calendar.mcfrequency) &&
        fetch_integer(ctxt, p_array, OXTNAME("frequencycount"), r_calendar.mcfrequencycount) &&
        fetch_integer(ctxt, p_array, OXTNAME("frequencyinterval"), r_calendar.mcfrequencyinterval) &&
        fetch_integer(ctxt, p_array, OXTNAME("alert1"), r_calendar.mcalert1) &&
        fetch_integer(ctxt, p_array, OXTNAME("alert2"), r_calendar.mcalert2) &&
        fetch_date(ctxt, p_array, OXTNAME("startdate"), r_calendar.mcstartdate) &&
        fetch_date(ctxt, p_array, OXTNAME("enddate"), r_calendar.mcenddate);
}

// An empty text gets no key, nor does a date that has no seconds
static bool store_text(OXTArrayRef p_array, OXTNameRef p_key, const OXTAutoStringRef& p_text)
{
    return OXTStringIsEmpty(*p_text) || OXTArrayStoreValue(p_array, false, p_key, *p_text);
}

static bool store_integer(OXTArrayRef p_array, OXTNameRef p_key, int p_number)
{
    OXTAutoNumberRef t_number;
    return OXTNumberCreateWithInteger(p_number, &t_number) &&
        OXTArrayStoreValue(p_array, false, p_key, *t_number);
}

static bool store_date(OXTExecContext& ctxt, OXTArrayRef p_array, OXTNameRef p_key, const OXTDateTime& p_date)
{
    OXTAutoValueRef t_time;
    if (!OXTD_convert_from_datetime(ctxt, p_date, CF_SECONDS, CF_SECONDS, &t_time))
        return true;
    OXTAutoNumberRef t_seconds;
    return ctxt.ConvertToNumber(*t_time, &t_seconds) &&
        OXTArrayStoreValue(p_array, false, p_key, *t_seconds);
}

bool OXTCalendarToArrayData (OXTExecContext &ctxt, const OXTCalendar& p_calendar, OXTArrayRef &r_result)
{
    OXTAutoArrayRef t_array;
    if (!OXTArrayCreateMutable(&t_array) ||
        !OXTArrayStoreValue(*t_array, false, OXTNAME("allday"), p_calendar.mcallday ? kOXTTrueString : kOXTFalseString) ||
        !store_text(*t_array, OXTNAME("note"), p_calendar.mcnote) ||
        !store_text(*t_array, OXTNAME("title"), p_calendar.mctitle) ||
        !store_text(*t_array, OXTNAME("location"), p_calendar.mclocation) ||
        !store_text(*t_array, OXTNAME("calendar"), p_calendar.mccalendar))
        return false;
    
    if (!OXTStringIsEmpty(*p_calendar.mcfrequency) &&
        (!store_text(*t_array, OXTNAME("frequency"), p_calendar.mcfrequency) ||
         !store_integer(*t_array, OXTNAME("frequencycount"), p_calendar.mcfrequencycount) ||
         !store_integer(*t_array, OXTNAME("frequencyinterval"), p_calendar.mcfrequencyinterval)))
        return false;
    
    if ((p_calendar.mcalert1 >= 0 && !store_integer(*t_array, OXTNAME("alert1"), p_calendar.mcalert1)) ||
        (p_calendar.mcalert2 >= 0 && !store_integer(*t_array, OXTNAME("alert2"), p_calendar.mcalert2)) ||
        !store_date(ctxt, *t_array, OXTNAME("startdate"), p_calendar.mcstartdate) ||
        !store_date(ctxt, *t_array, OXTNAME("enddate"), p_calendar.mcenddate))
        return false;
    
    r_result = t_array . Take();
    return true;
}

////////////////////////////////////////////////////////////////////////////////
