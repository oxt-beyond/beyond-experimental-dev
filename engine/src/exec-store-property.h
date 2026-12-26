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

#ifndef __MC_EXEC_STORE_PROPERTY__
#define __MC_EXEC_STORE_PROPERTY__

// The same tables for a purchase in the store of a phone.

#include "exec-property.h"

////////////////////////////////////////////////////////////////////////////////

enum MCPurchaseState
{
	kMCPurchaseStateInitialized,
	kMCPurchaseStateSendingRequest,
	kMCPurchaseStatePaymentReceived,
	kMCPurchaseStateComplete,
	kMCPurchaseStateRestored,
	kMCPurchaseStateCancelled,
    //Amazon
    kMCPurchaseStateInvalidSKU,
    kMCPurchaseStateAlreadyEntitled,
	kMCPurchaseStateRefunded,
	kMCPurchaseStateError,
    kMCPurchaseStateUnverified,
	
	kMCPurchaseStateUnknown,
};

typedef struct _mcpurchase_t
{
    MCStringRef         prod_id;
	uint32_t			id;
	MCPurchaseState		state;
	uint32_t			ref_count;
	
	void *				platform_data;
	
	struct _mcpurchase_t *	next;
} MCPurchase;

template<typename A, void Method(MCExecContext&, MCPurchase *, A)> inline void MCPurchasePropertyThunk(MCExecContext& ctxt, MCPurchase *purchase, A arg)
{
    Method(ctxt, purchase, arg);
}

#define MCPurchasePropertyThunkImp(mth,typ) (void(*)(MCExecContext&, MCPurchase *,typ))MCPurchasePropertyThunk<typ,mth>

#define MCPurchasePropertyThunkGetInt32(mth) MCPurchasePropertyThunkImp(mth, integer_t&)
#define MCPurchasePropertyThunkGetUInt32(mth) MCPurchasePropertyThunkImp(mth, uinteger_t&)
#define MCPurchasePropertyThunkGetString(mth) MCPurchasePropertyThunkImp(mth, MCStringRef&)
#define MCPurchasePropertyThunkGetBinaryString(mth) MCPurchasePropertyThunkImp(mth, MCDataRef&)

#define MCPurchasePropertyThunkSetInt32(mth) MCPurchasePropertyThunkImp(mth, integer_t)
#define MCPurchasePropertyThunkSetUInt32(mth) MCPurchasePropertyThunkImp(mth, uinteger_t)
#define MCPurchasePropertyThunkSetString(mth) MCPurchasePropertyThunkImp(mth, MCStringRef)
#define MCPurchasePropertyThunkSetBinaryString(mth) MCPurchasePropertyThunkImp(mth, MCDataRef)

#define DEFINE_RW_STORE_PROPERTY(prop, type, module, tag) \
{ prop, false, kMCPropertyType##type, nil, (void *)MCPurchasePropertyThunkGet##type(MC##module##Get##tag), (void *)MCPurchasePropertyThunkSet##type(MC##module##Set##tag) },

#define DEFINE_RO_STORE_PROPERTY(prop, type, module, tag) \
{ prop, false, kMCPropertyType##type, nil, (void *)MCPurchasePropertyThunkGet##type(MC##module##Get##tag), nil },

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_STORE_PROPERTY__
