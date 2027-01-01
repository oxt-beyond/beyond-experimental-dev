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

#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"


#include "globals.h"
#include "currentstacks.h"
#include "stack.h"
#include "card.h"
#include "eventqueue.h"
#include "exec.h"

#include "param.h"

#include "mblstore.h"
#include "mblnames.h"
#include "nomemory.h"

static struct {const char *name; Properties property;} s_purchase_properties[] =
{
	{"productId", P_PRODUCT_IDENTIFIER},
	
	{"quantity", P_PURCHASE_QUANTITY},
	
	{"developerPayload", P_DEVELOPER_PAYLOAD},
	
	{"title", P_LOCALIZED_TITLE},
	{"description", P_LOCALIZED_DESCRIPTION},
	{"price", P_LOCALIZED_PRICE},
	
	{"purchaseDate", P_PURCHASE_DATE},
	
	{"transactionIdentifier", P_TRANSACTION_IDENTIFIER},
	{"receipt", P_RECEIPT},
	{"originalTransactionIdentifier", P_ORIGINAL_TRANSACTION_IDENTIFIER},
	{"originalPurchaseDate", P_ORIGINAL_PURCHASE_DATE},
	{"originalReceipt", P_ORIGINAL_RECEIPT},

	{"signedData", P_SIGNED_DATA},
	{"signature", P_SIGNATURE},
    {"orderId", P_TRANSACTION_IDENTIFIER}, // alias for transactionIdentifier
    {"purchaseTime", P_PURCHASE_DATE}, // alias for purchaseDate
	
	{nil, P_UNDEFINED},
};

static struct {const char *name; OXTPurchaseState state;} s_purchase_states[] = 
{
	{"initialized", kOXTPurchaseStateInitialized},
	{"sendingRequest", kOXTPurchaseStateSendingRequest},
	{"paymentReceived", kOXTPurchaseStatePaymentReceived},
	{"complete", kOXTPurchaseStateComplete},
	{"restored", kOXTPurchaseStateRestored},
	{"cancelled", kOXTPurchaseStateCancelled},
    {"alreadyEntitled", kOXTPurchaseStateAlreadyEntitled},
    {"invalidSKU", kOXTPurchaseStateInvalidSKU},
    {"refunded", kOXTPurchaseStateRefunded},
	{"error", kOXTPurchaseStateError},
    {"unverified", kOXTPurchaseStateUnverified},
};

// we maintain here a list of known pending purchases, and a list of completed purchases
static OXTPurchase *s_purchases = nil;
static OXTListRef s_completed_purchases = nil;
static uint32_t s_last_purchase_id = 1;
static uint32_t s_id = 0;

////////////////////////////////////////////////////////////////////////////////

// SN-2015-02-24: [[ Merg 6.7.4-rc-1 ]] Add a function to clean the completed
//  purchase list
void OXTPurchaseClearPurchaseList()
{
    OXTValueRelease(s_completed_purchases);
    s_completed_purchases = nil;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTPurchaseFindById(uint32_t p_id, OXTPurchase *&r_purchase)
{
	for (OXTPurchase *t_purchase = OXTStoreGetPurchases(); t_purchase != NULL; t_purchase = t_purchase->next)
	{
		if (t_purchase->id == p_id)
		{
			r_purchase = t_purchase;
			return true;
		}
	}
	return false;
}

bool OXTPurchaseFindByProdId(OXTStringRef p_prod_id, OXTPurchase *&r_purchase)
{
    // First look up the purchase by purchase ID (unique). This prevents a crash when restoring auto-renewing subscriptions (iOS), where the same product ID appears multiple times.
    OXTPurchase *t_purchase;
    bool t_found_by_id = OXTPurchaseFindById(s_id, t_purchase);
    if (t_found_by_id && OXTStringIsEqualTo(t_purchase -> prod_id, p_prod_id, kOXTStringOptionCompareCaseless))
    {
        r_purchase = t_purchase;
        return true;
    }
    
	for (OXTPurchase *t_purchase = OXTStoreGetPurchases(); t_purchase != NULL; t_purchase = t_purchase->next)
	{
        if (OXTStringIsEqualTo(t_purchase->prod_id, p_prod_id, kOXTStringOptionCompareCaseless))
		{
            r_purchase = t_purchase;
			return true;
		}
	}
	return false;
}

bool OXTPurchaseLookupProperty(OXTStringRef p_property, Properties &r_property)
{
	for (uint32_t i = 0; s_purchase_properties[i].name != nil; i++)
	{
		if (OXTStringIsEqualToCString(p_property, s_purchase_properties[i].name, kOXTCompareCaseless))
		{
			r_property = s_purchase_properties[i].property;
			return true;
		}
	}
	return false;
}

bool OXTPurchaseStateToString(OXTPurchaseState p_state, const char *&r_string)
{
	for (uint32_t i = 0; s_purchase_states[i].name != nil; i++)
	{
		if (p_state == s_purchase_states[i].state)
		{
			r_string = s_purchase_states[i].name;
			return true;
		}
	}
	return false;
}

bool OXTPurchaseList(OXTStringRef& r_string)
{
    if (s_completed_purchases != NULL)
        return OXTListCopyAsString(s_completed_purchases, r_string);
    else
    {
        r_string = OXTValueRetain(kOXTEmptyString);
        return true;
    }
}

bool OXTPurchaseInit(OXTPurchase *p_purchase, OXTStringRef p_product_id, void *p_context);
bool OXTPurchaseCreate(OXTStringRef p_product_id, void *p_context, OXTPurchase *&r_purchase)
{
	bool t_success = true;
	
	OXTPurchase *t_purchase = nil;
	
	t_success = OXTMemoryNew(t_purchase);
	
	if (t_success)
	{
        // PM-2015-01-07: [[ Bug 14343 ]] Nil-check to prevent crash
        t_purchase->prod_id = (p_product_id != nil ? OXTValueRetain(p_product_id) : OXTValueRetain(kOXTEmptyString));
        OXTLog("OXTPurchaseCreate :purchase->prod_id is : %@", t_purchase->prod_id);
		t_purchase->id = s_last_purchase_id++;
		t_purchase->ref_count = 1;
        OXTLog("OXTPurchaseCreate : reference count : %d", t_purchase->ref_count);
		t_purchase->state = kOXTPurchaseStateInitialized;
		
		t_success = OXTPurchaseInit(t_purchase, p_product_id, p_context);
	}
	
	if (t_success)
	{
		t_purchase->next = s_purchases;
		s_purchases = t_purchase;
		
		r_purchase = t_purchase;
	}
	else
    {
        OXTPurchaseDelete(t_purchase);
    }
	
	return t_success;
}

void OXTPurchaseFinalize(OXTPurchase *);
void OXTPurchaseDelete(OXTPurchase *p_purchase)
{
	OXTLog("OXTPurchaseDelete(%p)...", p_purchase);
	if (p_purchase == NULL)
		return;
	
	if (s_purchases == p_purchase)
		s_purchases = p_purchase -> next;
	else
	{
		for (OXTPurchase *t_purchase = s_purchases; t_purchase != NULL; t_purchase = t_purchase -> next)
		{
			if (t_purchase -> next == p_purchase)
			{
				t_purchase -> next = p_purchase -> next;
				break;
			}
		}
	}
	
	//OXTLog("finalizing...", nil);
	OXTPurchaseFinalize(p_purchase);
    OXTValueRelease(p_purchase -> prod_id);
	//OXTLog("freeing memory...", nil);
	OXTMemoryDelete(p_purchase);
	//OXTLog("...done", nil);
}

void OXTPurchaseRetain(OXTPurchase *p_purchase)
{
	if (p_purchase != NULL)
		p_purchase -> ref_count ++;
    OXTLog("OXTPurchaseRetain : reference count: %d", p_purchase->ref_count);
}

void OXTPurchaseRelease(OXTPurchase *p_purchase)
{
	OXTLog("OXTPurchaseRelease(%p)...", p_purchase);
	if (p_purchase != NULL)
	{
        if (p_purchase -> ref_count > 1)
            p_purchase -> ref_count -= 1;
        else
            OXTPurchaseDelete(p_purchase);
	}
}

OXTPurchase *OXTStoreGetPurchases()
{
	return s_purchases;
}

////////////////////////////////////////////////////////////////////////////////

class OXTPurchaseUpdateEvent : public OXTCustomEvent
{
public:
	OXTPurchaseUpdateEvent(OXTPurchase *p_purchase);
	
	void Destroy();
	void Dispatch();
	
	static bool EventPendingForPurchase(OXTPurchase *p_purchase);
private:
	OXTPurchase *m_purchase;
	OXTPurchaseUpdateEvent *m_next;

	static OXTPurchaseUpdateEvent *s_pending_events;
};

OXTPurchaseUpdateEvent *OXTPurchaseUpdateEvent::s_pending_events = NULL;

OXTPurchaseUpdateEvent::OXTPurchaseUpdateEvent(OXTPurchase *p_purchase)
{
	m_purchase = p_purchase;
	OXTLog("retaining purchase (%p) until event dispatch", p_purchase);
	OXTPurchaseRetain(m_purchase);
	
	m_next = s_pending_events;
	s_pending_events = this;
}

void OXTPurchaseUpdateEvent::Destroy()
{
	OXTLog("releasing purchase (%p) after event deletion", m_purchase);
	OXTPurchaseRelease(m_purchase);
	delete this;
}

/*
     PM : CONSIDER - backward compatibility. purchaseStateUpdate callback was returned with purchaseId and purchaseState.
     Now is returned with purchaseId, productId and purchaseState     
*/
void OXTPurchaseUpdateEvent::Dispatch()
{
	bool t_success = true;
	
	OXTLog("removing purchase (%p) event from pending list", m_purchase);
	if (s_pending_events == this)
		s_pending_events = m_next;
	else
	{
		for (OXTPurchaseUpdateEvent* t_event = s_pending_events; t_event != NULL; t_event = t_event->m_next)
		{
			if (t_event->m_next == this)
			{
				t_event->m_next = m_next;
				break;
			}
		}
	}

	OXTLog("dispatching purchase (%p) event", m_purchase);

	OXTAutoStringRef t_id, t_state, t_prod_id;
	const char *t_state_str = NULL;
	
	t_success = OXTPurchaseStateToString(m_purchase->state, t_state_str);
    
    if (t_success)
        t_success = OXTStringCreateWithCString(t_state_str, &t_state);
	
	if (t_success)
        t_success = OXTStringFormat(&t_id, "%d", m_purchase->id);
    
    // PM-2015-01-07: [[ Bug 14343 ]] m_purchase->prod_id is an OXTStringRef
    if (t_success)
        t_success = OXTStringFormat(&t_prod_id, "%@", m_purchase->prod_id);
    
    s_id = m_purchase->id;
    
	if (t_success)
		OXTDefaultStackGet()->getcurcard()->message_with_valueref_args(OXTM_purchase_updated, *t_id, *t_prod_id, *t_state);
}

bool OXTPurchaseUpdateEvent::EventPendingForPurchase(OXTPurchase *p_purchase)
{
	for (OXTPurchaseUpdateEvent *i = s_pending_events; i != NULL; i = i->m_next)
		if (i->m_purchase == p_purchase)
			return true;

	return false;
}

////////////////////////////////////////////////////////////////////////////////

void OXTPurchaseNotifyUpdate(OXTPurchase *p_purchase)
{
    //OXTLog("OXTPurchaseNotifyUpdate(%p)", p_purchase);
	if (OXTPurchaseUpdateEvent::EventPendingForPurchase(p_purchase))
		return;
	
    //OXTLog("posting new update event", p_purchase);
	OXTCustomEvent *t_event;
	t_event = new (nothrow) OXTPurchaseUpdateEvent(p_purchase);
	OXTEventQueuePostCustom(t_event);
}

void OXTPurchaseCompleteListUpdate(OXTPurchase *p_purchase)
{
    if (s_completed_purchases == NULL)
        OXTMust(OXTListCreateMutable('\n', s_completed_purchases));

    OXTOrTellScript(OXTListAppend(s_completed_purchases, p_purchase -> prod_id));
}

