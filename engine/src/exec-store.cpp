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

#include "mblstore.h"

////////////////////////////////////////////////////////////////////////////////

static OXTExecEnumTypeElementInfo _kOXTStorePurchasePropertyElementInfo[] =
{
    { "product identifier", P_PRODUCT_IDENTIFIER, false},
    { "quantity", P_PURCHASE_QUANTITY, false},
    { "developer payload", P_DEVELOPER_PAYLOAD, false},
    { "localized title", P_LOCALIZED_TITLE, false},
    { "localized description", P_LOCALIZED_DESCRIPTION, false},
    { "localized price", P_LOCALIZED_PRICE, false},
    { "purchase date", P_PURCHASE_DATE, false},
    { "transaction identifier", P_TRANSACTION_IDENTIFIER, false},
    { "receipt", P_RECEIPT, false},
    { "original transaction identifier", P_ORIGINAL_TRANSACTION_IDENTIFIER, false},
    { "original purchase date", P_ORIGINAL_PURCHASE_DATE, false},
    { "original receipt", P_ORIGINAL_RECEIPT, false},
    { "signed data", P_SIGNED_DATA, false},
    { "signature", P_SIGNATURE, false},
    { "unknown", P_UNDEFINED, false}
};

static OXTExecEnumTypeInfo _kOXTStorePurchasePropertyTypeInfo =
{
    "Store.PurchaseProperty",
    sizeof(_kOXTStorePurchasePropertyElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTStorePurchasePropertyElementInfo
};

OXTExecEnumTypeInfo* kOXTStorePurchasePropertyTypeInfo = &_kOXTStorePurchasePropertyTypeInfo;

////////////////////////////////////////////////////////////////////////////////


void OXTStoreGetCanMakePurchase(OXTExecContext& ctxt, bool& r_result)
{
    r_result = OXTStoreCanMakePurchase();
}

void OXTStoreExecEnablePurchaseUpdates(OXTExecContext& ctxt)
{
    if (!OXTStoreEnablePurchaseUpdates())
        ctxt.Throw();
}

void OXTStoreExecDisablePurchaseUpdates(OXTExecContext& ctxt)
{
    if (!OXTStoreDisablePurchaseUpdates())
        ctxt.Throw();
}

void OXTStoreExecRestorePurchases(OXTExecContext& ctxt)
{
    if (!OXTStoreRestorePurchases())
        ctxt.Throw();
}


void OXTStoreGetPurchaseList(OXTExecContext& ctxt, OXTStringRef& r_list)
{
    if (!OXTPurchaseList(r_list))
        ctxt.Throw();
}

void OXTStoreExecCreatePurchase(OXTExecContext& ctxt, OXTStringRef p_product_id, uint32_t& r_id)
{
    OXTPurchase *t_purchase = nil;
    bool t_success = true;
    
    t_success = OXTPurchaseCreate(p_product_id, nil, t_purchase);
    
    if (t_success)
        r_id = t_purchase->id;
    else
        ctxt.Throw();
}

void OXTStoreGetPurchaseState(OXTExecContext& ctxt, int p_id, OXTStringRef& r_state)
{
    const char* t_state = nil;
	OXTPurchase *t_purchase = nil;
    bool t_success = true;
    
	t_success = OXTPurchaseFindById(p_id, t_purchase);
    
	if (t_success)
		t_success = OXTPurchaseStateToString(t_purchase->state, t_state);
	
	if (t_success)
        t_success = OXTStringCreateWithCString(t_state, r_state);
    
    if (t_success)
        return;
    
    ctxt.Throw();
}

void OXTStoreGetPurchaseError(OXTExecContext& ctxt, int p_id, OXTStringRef& r_error)
{
    bool t_success = true;
	OXTAutoStringRef t_error;
	OXTPurchase *t_purchase = nil;
    
    t_success = OXTPurchaseFindById(p_id, t_purchase);
	
    // PM-2015-01-19: [[ Bug 14401 ]] Fixed mismerge issue that caused mobileStorePurchaseError to return empty 
    if (t_success)
        t_success = (t_purchase != nil && t_purchase->state == kOXTPurchaseStateError);
    
	if (t_success)
		t_success = OXTPurchaseGetError(t_purchase, &t_error);
	
	if (t_success)
        if (OXTStringCopy(*t_error, r_error))
            return;
    
    ctxt.Throw();
}

OXTPropertyInfo *lookup_purchase_property(const OXTPurchasePropertyTable *p_table, Properties p_which)
{
	for(uindex_t i = 0; i < p_table -> size; i++)
		if (p_table -> table[i] . property == p_which)
			return &p_table -> table[i];
	
	return nil;
}


void OXTStoreExecGet(OXTExecContext& ctxt, integer_t p_id, OXTStringRef p_prop_name, OXTValueRef& r_value)
{
    OXTPurchase *t_purchase = nil;
	Properties t_property;
    
    OXTPropertyInfo *t_info;
    t_info = nil;
    
    if (OXTPurchaseFindById(p_id, t_purchase) && OXTPurchaseLookupProperty(p_prop_name, t_property))
        t_info = lookup_purchase_property(getpropertytable(), t_property);
    
	if (t_info != nil)
	{

		OXTExecValue t_value;
        OXTExecFetchProperty(ctxt, t_info, t_purchase, t_value);
		OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value, kOXTExecValueTypeValueRef, &r_value);
        return;
    }
    
    ctxt .Throw();
}

void OXTStoreExecSet(OXTExecContext& ctxt, integer_t p_id, OXTStringRef p_prop_name, OXTValueRef p_value)
{
    OXTPurchase *t_purchase = nil;
	Properties t_property;
    
    OXTPropertyInfo *t_info;
    t_info = nil;
    
    if (OXTPurchaseFindById(p_id, t_purchase) && OXTPurchaseLookupProperty(p_prop_name, t_property))
        t_info = lookup_purchase_property(getpropertytable(), t_property);
	
	if (t_info != nil)
	{
		OXTExecValue t_value;
		OXTExecValueTraits<OXTValueRef>::set(t_value, OXTValueRetain(p_value));
        OXTExecStoreProperty(ctxt, t_info, t_purchase, t_value);
        return;
	}
    
    ctxt . Throw();
}

void OXTStoreExecSendPurchaseRequest(OXTExecContext& ctxt, uint32_t p_id)
{
	OXTPurchase *t_purchase = nil;
    bool t_success = true;
    
    t_success = OXTPurchaseFindById(p_id, t_purchase);
	
	if (t_success)
		t_success = OXTPurchaseSendRequest(t_purchase);
    
    if (t_success)
        return;
    else
        ctxt.Throw();
}

void OXTStoreExecMakePurchase(OXTExecContext& ctxt, OXTStringRef p_product_id, OXTStringRef p_quantity, OXTStringRef p_payload)
{
    bool t_success;
	t_success = true;
    
    if (t_success)
		t_success = OXTStoreMakePurchase(p_product_id, p_quantity, p_payload);
    
    if (!t_success)
        ctxt . Throw();
}

void OXTStoreExecConfirmPurchase(OXTExecContext& ctxt, OXTStringRef p_product_id)
{
    bool t_success;
	OXTPurchase *t_purchase;
    
    t_success = OXTPurchaseFindByProdId(p_product_id, t_purchase);
    
    if (t_success)
        t_success = OXTPurchaseConfirmDelivery(t_purchase);
    
    if (!t_success)
        ctxt . Throw();
}

void OXTStoreExecProductSetType(OXTExecContext &ctxt, OXTStringRef p_product_id, OXTStringRef p_product_type)
{
    if (!OXTStoreProductSetType(p_product_id, p_product_type))
        ctxt . Throw();
}


void OXTStoreExecConfirmPurchaseDelivery(OXTExecContext& ctxt, uint32_t p_id)
{
	OXTPurchase *t_purchase = nil;
    bool t_success = true;
    
    t_success = OXTPurchaseFindById(p_id, t_purchase);
    
    if (t_success)
        t_success = (t_purchase->state == kOXTPurchaseStatePaymentReceived || t_purchase->state == kOXTPurchaseStateRefunded || t_purchase->state == kOXTPurchaseStateRestored);
	
	if (t_success)
		t_success = OXTPurchaseConfirmDelivery(t_purchase);
    
    if (t_success)
        return;
    else
        ctxt.Throw();
}

void OXTStoreExecRequestProductDetails(OXTExecContext& ctxt, OXTStringRef p_product_id)
{
    if (OXTStoreRequestProductDetails(p_product_id))
        return;
    
    ctxt.Throw();
}

void OXTStoreExecPurchaseVerify(OXTExecContext& ctxt, uint32_t p_id, bool p_verified)
{
    OXTPurchase *t_purchase = nil;
    bool t_success = true;    
    
    t_success = OXTPurchaseFindById(p_id, t_purchase);
    
    if (t_success)
        OXTPurchaseVerify(t_purchase, p_verified);

    if (t_success)
        return;
    
    ctxt.Throw();
}

void OXTStoreExecConsumePurchase(OXTExecContext &ctxt, OXTStringRef p_product_id)
{
    if (OXTStoreConsumePurchase(p_product_id))
        return;
    
    ctxt.Throw();
}

