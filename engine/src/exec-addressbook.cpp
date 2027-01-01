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

#include "handler.h"
#include "exec-mobile.h"

#include "mblsyntax.h"
#include "mblcontact.h"

////////////////////////////////////////////////////////////////////////////////

void OXTAddressBookExecPickContact(OXTExecContext& ctxt)
{
    int32_t r_result = 0;
    OXTSystemPickContact(r_result);
    if (r_result > 0)
        ctxt.SetTheResultToNumber(r_result);
    else
        ctxt.SetTheResultToEmpty();
}

void OXTAddressBookExecShowContact(OXTExecContext& ctxt, int32_t p_contact_id)
{
    int32_t r_result = 0;
    OXTSystemShowContact(p_contact_id, r_result);
    if (r_result > 0)
        ctxt.SetTheResultToNumber(r_result);
    else
        ctxt.SetTheResultToEmpty();
}

void OXTAddressBookExecCreateContact(OXTExecContext& ctxt)
{
    int32_t r_result = 0;
    OXTSystemCreateContact(r_result);
    if (r_result > 0)
        ctxt.SetTheResultToNumber(r_result);
    else
        ctxt.SetTheResultToEmpty();
}

void OXTAddressBookExecUpdateContact(OXTExecContext& ctxt, OXTArrayRef p_contact, OXTStringRef p_title, OXTStringRef p_message, OXTStringRef p_alternate_name)
{
    int32_t r_result = 0;
    (void)OXTSystemUpdateContact(p_contact, p_title, p_message, p_alternate_name, r_result);
    if (r_result > 0)
        ctxt.SetTheResultToNumber(r_result);
    else
        ctxt.SetTheResultToEmpty();
}

void OXTAddressBookGetContactData(OXTExecContext& ctxt, int32_t p_contact_id, OXTArrayRef& r_contact_data)
{
      OXTSystemGetContactData(p_contact_id, r_contact_data);
}

void OXTAddressBookExecRemoveContact(OXTExecContext& ctxt, int32_t p_contact_id)
{
    if (OXTSystemRemoveContact(p_contact_id))
		ctxt.SetTheResultToNumber(p_contact_id);
	else
        ctxt.SetTheResultToEmpty();
}

void OXTAddressBookExecAddContact(OXTExecContext &ctxt, OXTArrayRef p_contact)
{
	int32_t t_result = 0;
	(void)OXTSystemAddContact(p_contact, t_result);
	if (t_result > 0)
		ctxt.SetTheResultToNumber(t_result);
	else
		ctxt.SetTheResultToEmpty();
}

void OXTAddressBookExecFindContact(OXTExecContext& ctxt, OXTStringRef p_contact_name)
{
	OXTAutoStringRef t_result;
    OXTSystemFindContact(p_contact_name, &t_result);
    if (*t_result != nil)
        ctxt.SetTheResultToValue(*t_result);
    else
        ctxt.SetTheResultToEmpty();
}

////////////////////////////////////////////////////////////////////////////////
