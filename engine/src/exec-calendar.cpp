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

#include "oxterror.h"
#include "exec.h"
#include "param.h"

#include "mblcalendar.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemCreateEvent(OXTStringRef& r_result);

////////////////////////////////////////////////////////////////////////////////


void OXTCalendarExecShowEvent(OXTExecContext& ctxt, OXTStringRef p_id)
{
    OXTAutoStringRef t_result;
    if(OXTSystemShowEvent(p_id, &t_result))
    {
        ctxt.SetTheResultToValue(*t_result);
        return;
    }
    
    ctxt.SetTheResultToEmpty();
    ctxt.Throw();
}

void OXTCalendarExecCreateEvent(OXTExecContext& ctxt)
{
    OXTAutoStringRef t_result;
    
    bool t = OXTSystemCreateEvent(&t_result);

    if (t)
    {
        ctxt.SetTheResultToValue(*t_result);
        return;
    }
    
    ctxt.SetTheResultToEmpty();
    ctxt.Throw();
}

void OXTCalendarExecUpdateEvent(OXTExecContext& ctxt, OXTStringRef p_id)
{
    OXTAutoStringRef t_result;
    
    if(OXTSystemUpdateEvent(p_id, &t_result))
    {
        ctxt.SetTheResultToValue(*t_result);
        return;
    }
    
    ctxt.SetTheResultToEmpty();
    return;
}

void OXTCalendarGetEventData(OXTExecContext& ctxt, OXTStringRef p_id, OXTArrayRef& r_data)
{
    OXTSystemGetEventData(ctxt, p_id, r_data);
    if (r_data == nil)
        ctxt.SetTheResultToEmpty();
    else
        ctxt.SetTheResultToValue(r_data);
}

void OXTCalendarExecRemoveEvent(OXTExecContext& ctxt, OXTStringRef p_id, bool p_reocurring)
{
    OXTAutoStringRef t_event_id_deleted;
    
    if(OXTSystemRemoveEvent (p_id, p_reocurring, &t_event_id_deleted))
    {
        ctxt.SetTheResultToValue(*t_event_id_deleted);
        return;
    }
    
    ctxt.SetTheResultToEmpty();
    ctxt.Throw();
}

void OXTCalendarExecAddEvent(OXTExecContext& ctxt, OXTArrayRef p_data)
{
    OXTAutoStringRef t_result;
    OXTCalendar t_new_event_data;
    bool t_success;
    
    t_success = OXTArrayDataToCalendar(p_data, t_new_event_data);
    
    if (t_success)
    {
        if (OXTSystemAddEvent(t_new_event_data, &t_result))
        {
            ctxt.SetTheResultToValue(*t_result);
            return;
        }
    }
    
    ctxt.SetTheResultToEmpty();
    ctxt.Throw();
}

void OXTCalendarGetCalendars(OXTExecContext& ctxt)
{
    OXTAutoStringRef t_result;
    
    if (OXTSystemGetCalendarsEvent(&t_result))
    {
        ctxt.SetTheResultToValue(*t_result);
        return;
    }
    
    ctxt.SetTheResultToEmpty();
    ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////


