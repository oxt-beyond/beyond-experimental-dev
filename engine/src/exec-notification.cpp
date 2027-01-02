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

#include "mblnotification.h"
#include "mblsyntax.h"

////////////////////////////////////////////////////////////////////////////////

void OXTNotificationExecCreateLocalNotification(OXTExecContext& ctxt, OXTStringRef p_alert_body, OXTStringRef p_alert_action, OXTStringRef p_user_info, OXTDateTime p_date, bool p_play_sound, int32_t p_badge_value)
{
    bool t_success;
    int32_t t_id = -1;
    t_success = OXTSystemCreateLocalNotification (p_alert_body, p_alert_action, p_user_info, p_date, p_play_sound, p_badge_value, t_id);
    
    if (t_success)
        ctxt.SetTheResultToNumber(t_id);
    else
        ctxt.SetTheResultToEmpty();
}

void OXTNotificationGetRegisteredNotifications(OXTExecContext& ctxt)
{
    OXTAutoStringRef t_registered_alerts;
    bool t_success;
    t_success = OXTSystemGetRegisteredNotifications (&t_registered_alerts);
    
    if (t_success)
        ctxt.SetTheResultToValue(*t_registered_alerts);
    else
        ctxt.SetTheResultToEmpty();
}

void OXTNotificationGetDetails(OXTExecContext& ctxt, int32_t p_id, OXTArrayRef& r_details)
{
    
    OXTNotification t_notification;
    if (OXTSystemGetNotificationDetails(p_id, t_notification))
    {
        OXTAutoArrayRef t_details;
        OXTMust(OXTArrayCreateMutable(&t_details));
        
        OXTMust(OXTArrayStoreValue(*t_details, false, OXTNAME("body"), t_notification.body) &&
                OXTArrayStoreValue(*t_details, false, OXTNAME("title"), t_notification.action) &&
                OXTArrayStoreValue(*t_details, false, OXTNAME("payload"), t_notification.user_info));
        
        OXTAutoNumberRef t_notification_time;
        OXTMust(OXTNumberCreateWithUnsignedInteger(t_notification.time, &t_notification_time) &&
                OXTArrayStoreValue(*t_details, false, OXTNAME("time"), *t_notification_time));
        
        OXTAutoNumberRef t_notification_badge_value;
        OXTMust(OXTNumberCreateWithUnsignedInteger(t_notification.badge_value, &t_notification_badge_value) &&
                OXTArrayStoreValue(*t_details, false, OXTNAME("badge value"), *t_notification_badge_value) &&
                OXTArrayStoreValue(*t_details, false, OXTNAME("play sound"), t_notification.play_sound ? kOXTTrue : kOXTFalse) &&
                OXTArrayCopy(*t_details, r_details));
        
        return;
    }

    ctxt.Throw();
}

void OXTNotificationExecCancelLocalNotification(OXTExecContext& ctxt, int32_t p_id)
{
    (void)OXTSystemCancelLocalNotification (p_id);
    ctxt.SetTheResultToEmpty();
}

void OXTNotificationExecCancelAllLocalNotifications(OXTExecContext& ctxt)
{
    (void)OXTSystemCancelAllLocalNotifications ();
    ctxt.SetTheResultToEmpty();
}

void OXTNotificationGetNotificationBadgeValue(OXTExecContext& ctxt)
{
    uint32_t r_badge_value = 0;
    bool t_success;
    t_success = OXTSystemGetNotificationBadgeValue (r_badge_value);
    if (t_success)
        ctxt.SetTheResultToNumber(r_badge_value);
    else
        ctxt.SetTheResultToEmpty();
}

void OXTNotificationSetNotificationBadgeValue(OXTExecContext& ctxt, uint32_t p_badge_value)
{
    (void)OXTSystemSetNotificationBadgeValue (p_badge_value);
    ctxt.SetTheResultToEmpty();
}
