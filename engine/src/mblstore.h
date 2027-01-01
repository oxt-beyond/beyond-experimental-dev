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

#ifndef MBLSTORE_H
#define MBLSTORE_H

#include "exec-store-property.h"

enum OXTPurchaseProperty
{
	kOXTPurchasePropertyProductIdentifier,

	// purchase request properties
	// iOS
	kOXTPurchasePropertyQuantity,
	// Android
	kOXTPurchasePropertyDeveloperPayload,

	// product properties from app store
	// iOS
	kOXTPurchasePropertyLocalizedTitle,
	kOXTPurchasePropertyLocalizedDescription,
	kOXTPurchasePropertyLocalizedPrice,

	// response properties
	kOXTPurchasePropertyPurchaseDate,
	// iOS
	kOXTPurchasePropertyTransactionIdentifier,
	kOXTPurchasePropertyReceipt,
	kOXTPurchasePropertyOriginalTransactionIdentifier,
	kOXTPurchasePropertyOriginalPurchaseDate,
	kOXTPurchasePropertyOriginalReceipt,
	// Android
	kOXTPurchasePropertySignedData,
	kOXTPurchasePropertySignature,
    
	kOXTPurchasePropertyUnknown,
};

typedef bool (*OXTPurchaseListCallback)(void *context, OXTPurchase *purchase);

struct OXTPurchasePropertyTable
{
	uindex_t size;
	OXTPropertyInfo *table;
};

const OXTPurchasePropertyTable *getpropertytable(void);

///////////////////////////////////////////////////////////////////////////////////////////////

//// No longer needed
//Exec_stat OXTPurchaseSet(OXTPurchase *p_purchase, OXTPurchaseProperty p_property, uint32_t p_quantity);
//Exec_stat OXTPurchaseGet(OXTPurchase *p_purchase, OXTPurchaseProperty p_property, OXTExecPoint &ep);

void OXTStoreExecGet(OXTExecContext& ctxt, int p_id, OXTStringRef p_prop_name, OXTValueRef& r_value);
void OXTStoreExecSet(OXTExecContext& ctxt, integer_t p_id, OXTStringRef p_prop_name, OXTValueRef r_value);

///////////////////////////////////////////////////////////////////////////////////////////////

//// No longer needed
//Exec_stat OXTPurchaseGetProductIdentifier(OXTPurchase *p_purchase, OXTExecPoint &ep);
//
//// purchase request properties
//// iOS
//Exec_stat OXTPurchaseGetQuantity(OXTPurchase *p_purchase, OXTExecPoint &ep);
//// Android
//Exec_stat OXTPurchaseGetDeveloperPayload(OXTPurchase *p_purchase, OXTExecPoint &ep);
//
//// product properties from app store
//// iOS
//Exec_stat OXTPurchaseGetLocalizedTitle(OXTPurchase *p_purchase, OXTExecPoint &ep);
//Exec_stat OXTPurchaseGetLocalizedDescription(OXTPurchase *p_purchase, OXTExecPoint &ep);
//Exec_stat OXTPurchaseGetLocalizedPrice(OXTPurchase *p_purchase, OXTExecPoint &ep);
//
//// response properties
//Exec_stat OXTPurchaseGetPurchaseDate(OXTPurchase *p_purchase, OXTExecPoint &ep);
//// iOS
//Exec_stat OXTPurchaseGetTransactionIdentifier(OXTPurchase *p_purchase, OXTExecPoint &ep);
//Exec_stat OXTPurchaseGetReceipt(OXTPurchase *p_purchase, OXTExecPoint &ep);
//Exec_stat OXTPurchaseGetOriginalTransactionIdentifier(OXTPurchase *p_purchase, OXTExecPoint &ep);
//Exec_stat OXTPurchaseGetOriginalPurchaseDate(OXTPurchase *p_purchase, OXTExecPoint &ep);
//Exec_stat OXTPurchaseGetOriginalReceipt(OXTPurchase *p_purchase, OXTExecPoint &ep);
//// Android
//Exec_stat OXTPurchaseGetSignedData(OXTPurchase *p_purchase, OXTExecPoint &ep);
//Exec_stat OXTPurchaseGetSignature(OXTPurchase *p_purchase, OXTExecPoint &ep);
//
//Exec_stat OXTPurchaseGetUnknown(OXTPurchase *p_purchase, OXTExecPoint &ep);

///////////////////////////////////////////////////////////////////////////////////////////////

//// No longer needed
//Exec_stat OXTPurchaseSetProductIdentifier(OXTPurchase *p_purchase, uint32_t p_quantity);
//
//// purchase request properties
//// iOS
//Exec_stat OXTPurchaseSetQuantity(OXTPurchase *p_purchase, uint32_t p_quantity);
//// Android
//Exec_stat OXTPurchaseSetDeveloperPayload(OXTPurchase *p_purchase, uint32_t p_quantity);
//
//// product properties from app store
//// iOS
//Exec_stat OXTPurchaseSetLocalizedTitle(OXTPurchase *p_purchase, uint32_t p_quantity);
//Exec_stat OXTPurchaseSetLocalizedDescription(OXTPurchase *p_purchase, uint32_t p_quantity);
//Exec_stat OXTPurchaseSetLocalizedPrice(OXTPurchase *p_purchase, uint32_t p_quantity);
//
//// response properties
//Exec_stat OXTPurchaseSetPurchaseDate(OXTPurchase *p_purchase, uint32_t p_quantity);
//// iOS
//Exec_stat OXTPurchaseSetTransactionIdentifier(OXTPurchase *p_purchase, uint32_t p_quantity);
//Exec_stat OXTPurchaseSetReceipt(OXTPurchase *p_purchase, uint32_t p_quantity);
//Exec_stat OXTPurchaseSetOriginalTransactionIdentifier(OXTPurchase *p_purchase, uint32_t p_quantity);
//Exec_stat OXTPurchaseSetOriginalPurchaseDate(OXTPurchase *p_purchase, uint32_t p_quantity);
//Exec_stat OXTPurchaseSetOriginalReceipt(OXTPurchase *p_purchase, uint32_t p_quantity);
//// Android
//Exec_stat OXTPurchaseSetSignedData(OXTPurchase *p_purchase, uint32_t p_quantity);
//Exec_stat OXTPurchaseSetSignature(OXTPurchase *p_purchase, uint32_t p_quantity);
//
//Exec_stat OXTPurchaseSetUnknown(OXTPurchase *p_purchase, uint32_t p_quantity);

///////////////////////////////////////////////////////////////////////////////////////////////

bool OXTPurchaseLookupProperty(OXTStringRef p_property, Properties &r_property);

bool OXTPurchaseList(OXTStringRef& r_string);
bool OXTPurchaseFindByProdId(OXTStringRef p_prod_id, OXTPurchase *&r_purchase);
bool OXTPurchaseFindById(uint32_t p_id, OXTPurchase *&r_purchase);

bool OXTPurchaseCreate(OXTStringRef p_product_id, void *p_context, OXTPurchase *&r_purchase);
void OXTPurchaseDelete(OXTPurchase *p_purchase);

void OXTPurchaseRetain(OXTPurchase *p_purchase);
void OXTPurchaseRelease(OXTPurchase *p_purchase);
void OXTPurchaseCompleteListUpdate(OXTPurchase *p_purchase);

bool OXTPurchaseSendRequest(OXTPurchase *p_purchase);
bool OXTPurchaseConfirmDelivery(OXTPurchase *p_purchase);

void OXTPurchaseVerify(OXTPurchase *p_purchase, bool p_verified);

bool OXTStoreCanMakePurchase();

bool OXTStoreEnablePurchaseUpdates();
bool OXTStoreDisablePurchaseUpdates();

bool OXTStoreRestorePurchases();
bool OXTStoreMakePurchase(OXTStringRef p_product_id, OXTStringRef p_quantity, OXTStringRef p_payload);

bool OXTStoreProductSetType(OXTStringRef p_product_id, OXTStringRef p_type);

bool OXTStoreConsumePurchase(OXTStringRef p_product_id);

OXTPurchase *OXTStoreGetPurchases();

bool OXTPurchaseStateToString(OXTPurchaseState p_state, const char*& r_string);
bool OXTPurchaseGetError(OXTPurchase *p_purchase, OXTStringRef &r_error);

bool OXTStoreRequestProductDetails(OXTStringRef p_product_id);

void OXTPurchaseNotifyUpdate(OXTPurchase *p_purchase);

#endif //MBLSTORE_H
