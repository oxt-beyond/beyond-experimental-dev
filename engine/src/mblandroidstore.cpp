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

#include "oxterror.h"

#include "globals.h"
#include "currentstacks.h"
#include "stack.h"
#include "card.h"
#include "eventqueue.h"
#include "util.h"

#include "mblandroidutil.h"
#include "mblandroidjava.h"
#include "mblstore.h"
#include "mblnames.h"

#include "param.h"
#include "exec-mobile.h"
#include <jni.h>

typedef enum
{
    RESULT_OK,
    RESULT_USER_CANCELED,
    RESULT_SERVICE_UNAVAILABLE,
    RESULT_BILLING_UNAVAILABLE,
    RESULT_ITEM_UNAVAILABLE,
    RESULT_DEVELOPER_ERROR,
    RESULT_ERROR,
} OXTAndroidResponseCode;

typedef enum
{
    PURCHASED, //SUCCESSFUL for Amazon
    CANCELED,  //FAILED for Amazon
    INVALID_SKU,
    ALREADY_ENTITLED,
    REFUNDED,
    RESTORED,
} OXTAndroidPurchaseState;

typedef struct
{
    OXTStringRef product_id;
    OXTStringRef developer_payload;
    
    OXTStringRef signed_data;
    OXTStringRef signature;
    
    OXTStringRef notification_id;
    OXTStringRef order_id;
    int64_t purchase_time;
    int32_t purchase_state;
    
    OXTStringRef error;
} OXTAndroidPurchase;

////////////////////////////////////////////////////////////////////////

void OXTPurchaseGetProductIdentifier(OXTExecContext& ctxt,OXTPurchase *p_purchase, OXTStringRef& r_identifier);
void OXTPurchaseGetDeveloperPayload(OXTExecContext& ctxt,OXTPurchase *p_purchase, OXTStringRef& r_payload);
void OXTPurchaseGetPurchaseDate(OXTExecContext& ctxt,OXTPurchase *p_purchase, integer_t& r_date);
void OXTPurchaseGetTransactionIdentifier(OXTExecContext& ctxt,OXTPurchase *p_purchase, OXTStringRef& r_identifier);
void OXTPurchaseGetSignedData(OXTExecContext& ctxt,OXTPurchase *p_purchase, OXTStringRef& r_data);
void OXTPurchaseGetSignature(OXTExecContext& ctxt,OXTPurchase *p_purchase, OXTStringRef& r_signature);

////////////////////////////////////////////////////////////////////////

static OXTPropertyInfo kProperties[] =
{
    DEFINE_RO_STORE_PROPERTY(P_DEVELOPER_PAYLOAD, String, Purchase, DeveloperPayload)
    DEFINE_RO_STORE_PROPERTY(P_PRODUCT_IDENTIFIER, String, Purchase, ProductIdentifier)
    DEFINE_RO_STORE_PROPERTY(P_TRANSACTION_IDENTIFIER, String, Purchase, TransactionIdentifier)
    DEFINE_RO_STORE_PROPERTY(P_PURCHASE_DATE, Int32, Purchase, PurchaseDate)
    DEFINE_RO_STORE_PROPERTY(P_SIGNED_DATA, String, Purchase, SignedData)
    DEFINE_RO_STORE_PROPERTY(P_SIGNATURE, String, Purchase, Signature)
};

static OXTPurchasePropertyTable kPropertyTable =
{
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
};

const OXTPurchasePropertyTable *getpropertytable()
{
    return &kPropertyTable;
}

bool OXTStoreCanMakePurchase()
{
    bool t_result = false;
    
    OXTAndroidEngineRemoteCall("storeCanMakePurchase", "b", &t_result);
    
    // PM-2015-01-05: [[ Bug 14285 ]] Removed code. The bool variable that indicates if in-app billing is supported has already been initialised in initBilling() method, so no need to block-wait
    return t_result;
}

bool OXTStoreEnablePurchaseUpdates()
{
    bool t_enable = true;
    
    OXTAndroidEngineRemoteCall("storeSetUpdates", "vb", NULL, t_enable);
    
    return true;
}

bool OXTStoreDisablePurchaseUpdates()
{
    bool t_enable = false;
    
    OXTAndroidEngineRemoteCall("storeSetUpdates", "vb", NULL, t_enable);
    
    return true;
}

bool OXTStoreRestorePurchases()
{
    bool t_result = false;
    
    OXTAndroidEngineRemoteCall("storeRestorePurchases", "b", &t_result);
    
    return t_result;
}

bool OXTStoreMakePurchase(OXTStringRef p_product_id, OXTStringRef p_quantity, OXTStringRef p_payload)
{    
    bool t_success = false;
    
    OXTAndroidEngineRemoteCall("storeMakePurchase", "bxxx", &t_success, p_product_id, p_quantity, p_payload);
    
    return t_success;
}

bool OXTStoreConsumePurchase(OXTStringRef p_product_id)
{
    bool t_result;
    
    OXTAndroidEngineRemoteCall("storeConsumePurchase", "bx", &t_result, p_product_id);
                              
    return t_result;
}

bool OXTStoreProductSetType(OXTStringRef p_product_id, OXTStringRef p_product_type)
{
    bool t_result;
    
    OXTAndroidEngineRemoteCall("storeProductSetType", "bxx", &t_result, p_product_id, p_product_type);
    
    return t_result;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTPurchaseFindByProductId(OXTStringRef p_product_id, OXTPurchase *&r_purchase) 
{
    for (OXTPurchase *t_purchase = OXTStoreGetPurchases(); t_purchase != nil; t_purchase = t_purchase->next)
    {
        OXTAndroidPurchase *t_android_data = (OXTAndroidPurchase*)t_purchase->platform_data;
        if (OXTStringIsEqualTo(p_product_id, t_android_data->product_id, kOXTCompareExact))
        {
            r_purchase = t_purchase;
            return true;
        }
    }
    
    return false;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTPurchaseInit(OXTPurchase *p_purchase, OXTStringRef p_product_id, void *p_context)
{
    bool t_success = true;
    
    if (p_context != nil)
        p_purchase->platform_data = p_context;
    else
    {
        OXTAndroidPurchase *t_android_data = nil;
        
        t_success = OXTStringGetLength(p_product_id) != 0;
        
        if (t_success)
            t_success = OXTMemoryNew(t_android_data);
        if (t_success)
			t_android_data->product_id = OXTValueRetain(p_product_id);
        if (t_success)
            p_purchase->platform_data = t_android_data;
        else
            OXTMemoryDelete(t_android_data);
    }
    
    return t_success;
}

void OXTPurchaseFinalize(OXTPurchase *p_purchase)
{
    if (p_purchase == nil)
        return;
    
    OXTAndroidPurchase *t_android_data = (OXTAndroidPurchase*)p_purchase->platform_data;
    
    if (t_android_data == nil)
        return;
    
    OXTValueRelease(t_android_data->product_id);
    OXTValueRelease(t_android_data->developer_payload);
    OXTValueRelease(t_android_data->signed_data);
    OXTValueRelease(t_android_data->signature);
    OXTValueRelease(t_android_data->notification_id);
    OXTValueRelease(t_android_data->order_id);
    OXTValueRelease(t_android_data->error);
    
    OXTMemoryDelete(t_android_data);
}

///////////////////////////////////////////////////////////////////////////////////////////////

void OXTPurchaseGetProductIdentifier(OXTExecContext& ctxt,OXTPurchase *p_purchase, OXTStringRef& r_identifier)
{
    OXTAndroidPurchase *t_android_data = (OXTAndroidPurchase*)p_purchase->platform_data;
    
    if (t_android_data->product_id != nil)
    {
        r_identifier = OXTValueRetain(t_android_data->product_id);
        return;
    }
    
    ctxt.Throw();
}

void OXTPurchaseGetDeveloperPayload(OXTExecContext& ctxt,OXTPurchase *p_purchase, OXTStringRef& r_payload)
{
    OXTAndroidPurchase *t_android_data = (OXTAndroidPurchase*)p_purchase->platform_data;
    
    if (t_android_data->developer_payload != nil)
    {
        r_payload = OXTValueRetain(t_android_data->developer_payload);
        return;
    }
    
    ctxt.Throw();
}

void OXTPurchaseGetPurchaseDate(OXTExecContext& ctxt,OXTPurchase *p_purchase, integer_t& r_date)
{
    OXTAndroidPurchase *t_android_data = (OXTAndroidPurchase*)p_purchase->platform_data;
    
    if (t_android_data->purchase_time != 0)
    {
        r_date = (integer_t)(t_android_data->purchase_time);
        return;
    }
    
    ctxt.Throw();
}

void OXTPurchaseGetTransactionIdentifier(OXTExecContext& ctxt,OXTPurchase *p_purchase, OXTStringRef& r_identifier)
{
    OXTAndroidPurchase *t_android_data = (OXTAndroidPurchase*)p_purchase->platform_data;
    
    if (t_android_data->order_id != nil)
    {
        r_identifier = OXTValueRetain(t_android_data->order_id);
        return;
    }
    
    ctxt.Throw();
}

void OXTPurchaseGetSignedData(OXTExecContext& ctxt,OXTPurchase *p_purchase, OXTStringRef& r_data)
{
    OXTAndroidPurchase *t_android_data = (OXTAndroidPurchase*)p_purchase->platform_data;
    
    if (t_android_data->signed_data != nil)
    {
        r_data = OXTValueRetain(t_android_data->signed_data);
        return;
    }
    
    ctxt.Throw();
}

void OXTPurchaseGetSignature(OXTExecContext& ctxt,OXTPurchase *p_purchase, OXTStringRef& r_signature)
{
    OXTAndroidPurchase *t_android_data = (OXTAndroidPurchase*)p_purchase->platform_data;
    
    if (t_android_data->signature != nil)
    {
        r_signature = OXTValueRetain(t_android_data->signature);
        return;
    }
    
    ctxt.Throw();
}

///////////////////////////////////////////////////////////////////////////////////////////////

bool OXTPurchaseGetError(OXTPurchase *p_purchase, OXTStringRef& r_error)
{
    if (p_purchase == nil || p_purchase->state != kOXTPurchaseStateError)
        return false;
    
    OXTAndroidPurchase *t_android_data = (OXTAndroidPurchase*)p_purchase->platform_data;
    
    if (t_android_data == nil)
        return false;
    
    r_error = OXTValueRetain(t_android_data->error);

	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTPurchaseSendRequest(OXTPurchase *p_purchase)
{
    if (p_purchase->state != kOXTPurchaseStateInitialized)
        return false;
    
    OXTAndroidPurchase *t_android_data = (OXTAndroidPurchase*)p_purchase->platform_data;
    
    bool t_success = false;
    
    OXTAndroidEngineRemoteCall("purchaseSendRequest", "bixx", &t_success, p_purchase->id, t_android_data->product_id, t_android_data->developer_payload);
    
    return t_success;
}

static bool purchase_confirm(OXTPurchase *p_purchase)
{
    OXTAndroidPurchase *t_android_data = (OXTAndroidPurchase*)p_purchase->platform_data;
    
    bool t_result = false;
    
    OXTLog("confirming notification: purchaseId=%d, notificationId=%@", p_purchase->id, t_android_data->notification_id);
    OXTAndroidEngineRemoteCall("purchaseConfirmDelivery", "bix", &t_result, p_purchase->id, t_android_data->notification_id);
    
    if (t_result)
    {
        // PM-2015-03-04: [[ Bug 14779 ]] Send a purchaseStateUpdate msg with state=complete
        p_purchase->state = kOXTPurchaseStateComplete;
        OXTPurchaseCompleteListUpdate(p_purchase);
        OXTPurchaseNotifyUpdate(p_purchase);
        OXTPurchaseRelease(p_purchase);
    }
    
    return t_result;
}

bool OXTPurchaseConfirmDelivery(OXTPurchase *p_purchase)
{
    OXTLog("OXTPurchaseConfirmDelivery(%p)", p_purchase);
    
    return purchase_confirm(p_purchase);
}

////////////////////////////////////////////////////////////////////////////////

void OXTPurchaseVerify(OXTPurchase *p_purchase, bool p_verified)
{
    OXTAndroidPurchase *t_android_data = (OXTAndroidPurchase*)p_purchase->platform_data;
    if (p_purchase->state == kOXTPurchaseStateUnverified)
    {
        if (p_verified)
        {
            switch (t_android_data->purchase_state) {
                case PURCHASED:
                    p_purchase->state = kOXTPurchaseStatePaymentReceived;
                    break;
                    
                case CANCELED:
                {
                    //OXTLog("verified canceled purchase", nil);
                    p_purchase->state = kOXTPurchaseStateCancelled;
                    purchase_confirm(p_purchase);
                    break;
                }
                
                case ALREADY_ENTITLED:
                {
                    OXTLog("found ALREADY_ENTITLED purchase", nil);
                    p_purchase->state = kOXTPurchaseStateAlreadyEntitled;
                    break;
                }
                case INVALID_SKU:
                    p_purchase->state = kOXTPurchaseStateInvalidSKU;
                    break;
                    
                case REFUNDED:
                    //OXTLog("verified refunded purchase", nil);
                    p_purchase->state = kOXTPurchaseStateRefunded;
                    break;
                    
                case RESTORED:
                    p_purchase->state = kOXTPurchaseStateRestored;
                    break;
                    
                default:
                    break;
            }
            OXTPurchaseNotifyUpdate(p_purchase);
        }
        else
        {
            p_purchase->state = kOXTPurchaseStateError;

            t_android_data->error = OXTValueRetain(OXTSTR("unable to verify message from billing service"));                                                 
			OXTPurchaseNotifyUpdate(p_purchase);

            OXTPurchaseRelease(p_purchase);
        }
    }
}

////////////////////////////////////////////////////////////////////////////////

void update_purchase_state(OXTPurchase *p_purchase, int32_t p_state, bool p_verified)
{
    OXTLog("State is %d", p_state);
    if (!p_verified)
        p_purchase->state = kOXTPurchaseStateUnverified;
    else if (p_state == PURCHASED)
        p_purchase->state = kOXTPurchaseStatePaymentReceived;
    else if (p_state == ALREADY_ENTITLED)
        p_purchase->state = kOXTPurchaseStateAlreadyEntitled;
    else if (p_state == INVALID_SKU)
        p_purchase->state = kOXTPurchaseStateInvalidSKU;
    else if (p_state == REFUNDED)
        p_purchase->state = kOXTPurchaseStateRefunded;
    else if (p_state == RESTORED)
        p_purchase->state = kOXTPurchaseStateRestored;
    else
        p_purchase->state = kOXTPurchaseStateCancelled;
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doRestoreTransactionsResponse(JNIEnv *env, jobject object, jint responseCode) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doRestoreTransactionsResponse(JNIEnv *env, jobject object, jint responseCode)
{
    // TODO - handle errors
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doPurchaseStateChanged(JNIEnv *env, jobject object,
                                                                                        jboolean verified, jint purchaseState,
                                                                                        jstring notificationId,
                                                                                        jstring productId, jstring orderid,
                                                                                        jlong purchaseTime, jstring developerPayload,
                                                                                        jstring signedData, jstring signature) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doPurchaseStateChanged(JNIEnv *env, jobject object,
                                                                             jboolean verified, jint purchaseState,
                                                                             jstring notificationId,
                                                                             jstring productId, jstring orderId,
                                                                             jlong purchaseTime, jstring developerPayload,
                                                                             jstring signedData, jstring signature)
{
    bool t_success;
    OXTPurchase *t_purchase;
    
    OXTAutoStringRef t_notification_id;
    OXTAutoStringRef t_product_id;
    OXTAutoStringRef t_order_id;
    OXTAutoStringRef t_developer_payload;
    OXTAutoStringRef t_signed_data;
    OXTAutoStringRef t_signature;
    
    t_success = OXTJavaStringToStringRef(env, notificationId, &t_notification_id) && \
    OXTJavaStringToStringRef(env, productId, &t_product_id) && \
    OXTJavaStringToStringRef(env, orderId, &t_order_id) && \
    OXTJavaStringToStringRef(env, developerPayload, &t_developer_payload) && \
    OXTJavaStringToStringRef(env, signedData, &t_signed_data) && \
    OXTJavaStringToStringRef(env, signature, &t_signature);
    
    OXTLog("doPurchaseStateChanged(verified=%s, purchaseState=%d, productId=%@, ...)", verified?"TRUE":"FALSE", purchaseState, *t_product_id);
    
    if (t_success)
    {
        if (!OXTPurchaseFindByProductId(*t_product_id, t_purchase))
        {
            OXTLog("unrecognized purchase for %@", *t_product_id);
            bool t_success = true;
            OXTAndroidPurchase *t_android_data = nil;
            
            t_success = OXTMemoryNew(t_android_data);
            
            if (t_success)
                t_success = OXTPurchaseCreate(nil, t_android_data, t_purchase);
            
            if (!t_success)
                OXTMemoryDelete(t_android_data);
        }

        if (t_purchase != NULL)
        {
            OXTLog("found purchase for %@", *t_product_id);
            
            // THIS WAS ADDED
            t_purchase->prod_id = OXTValueRetain(*t_product_id);
            
            OXTAndroidPurchase *t_android_data = (OXTAndroidPurchase*)t_purchase->platform_data;
            
			t_android_data->product_id = OXTValueRetain(*t_product_id);
			t_android_data->notification_id = OXTValueRetain(*t_notification_id);
			t_android_data->order_id = OXTValueRetain(*t_order_id);
			t_android_data->developer_payload = OXTValueRetain(*t_developer_payload);
			t_android_data->signed_data = OXTValueRetain(*t_signed_data);
			t_android_data->signature = OXTValueRetain(*t_signature);
            
            t_android_data->purchase_time = purchaseTime;
            t_android_data->purchase_state = purchaseState;
            
            update_purchase_state(t_purchase, purchaseState, verified);
            OXTLog("ProductID is %@", t_purchase->prod_id);
            OXTPurchaseNotifyUpdate(t_purchase);
            
            // now, if the purchase is cancelled, confirm the notification
            if (t_purchase->state == kOXTPurchaseStateCancelled)
            {
                OXTLog("purchase canceled, confirming notification", nil);
                purchase_confirm(t_purchase);
            }
        }
    }
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doConfirmNotificationResponse(JNIEnv *env, jobject object,
                                                                                               jint purchaseId, jint responseCode) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doConfirmNotificationResponse(JNIEnv *env, jobject object,
                                                                                    jint purchaseId, jint responseCode)
{
    OXTLog("doConfirmNotificationResponse(purchaseId=%d, responseCode=%d", purchaseId, responseCode);
    OXTPurchase *t_purchase = NULL;
    
    if (OXTPurchaseFindById(purchaseId, t_purchase))
    {
        if (responseCode == RESULT_OK)
        {
            switch (t_purchase->state)
            {
                case kOXTPurchaseStatePaymentReceived:
                case kOXTPurchaseStateRefunded:
                case kOXTPurchaseStateRestored:
                    t_purchase->state = kOXTPurchaseStateComplete;
                    OXTPurchaseNotifyUpdate(t_purchase);
                    break;
                case kOXTPurchaseStateCancelled:
                    break;
                default:
                    break;
            }
            OXTPurchaseRelease(t_purchase);
        }
        else
        {
            // TODO - handle errors
        }
    }
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doRequestPurchaseResponse(JNIEnv *env, jobject object,
                                                                                           jint purchaseId, jint responseCode) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doRequestPurchaseResponse(JNIEnv *env, jobject object,
                                                                                jint purchaseId, jint responseCode)
{
    OXTLog("doRequestPurchaseResponse(purchaseId=%d, responseCode=%d", purchaseId, responseCode);
    
    OXTPurchase *t_purchase = NULL;
    
    if (OXTPurchaseFindById(purchaseId, t_purchase))
    {
        OXTAndroidPurchase *t_android_data = (OXTAndroidPurchase*)t_purchase->platform_data;
        if (responseCode == RESULT_OK)
        {
            // seems to be sent after purchase updates.
        }
        else if (responseCode == RESULT_USER_CANCELED)
        {
            t_purchase->state = kOXTPurchaseStateCancelled;
            OXTPurchaseNotifyUpdate(t_purchase);
            OXTPurchaseRelease(t_purchase);
        }
        else if (responseCode == RESULT_ITEM_UNAVAILABLE)
        {
            t_purchase->state = kOXTPurchaseStateError;
            t_android_data->error = OXTSTR("requested item unavailable");
            OXTPurchaseNotifyUpdate(t_purchase);
            OXTPurchaseRelease(t_purchase);            
        }
        else if (responseCode == RESULT_DEVELOPER_ERROR)
        {
            t_purchase->state = kOXTPurchaseStateError;
			t_android_data->error = OXTSTR("developer error");
            OXTPurchaseNotifyUpdate(t_purchase);
            OXTPurchaseRelease(t_purchase);            
        }
        else if (responseCode == RESULT_ERROR)
        {
            t_purchase->state = kOXTPurchaseStateError;
			t_android_data->error = OXTSTR("sending purchase request failed");
            OXTPurchaseNotifyUpdate(t_purchase);
            OXTPurchaseRelease(t_purchase);
        }
    }
}

bool OXTStorePostProductRequestResponse(OXTStringRef p_product_id);
bool OXTStorePostProductRequestError(OXTStringRef p_product, OXTStringRef p_error);


extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doProductDetailsResponse(JNIEnv *env, jobject object, jstring productId) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doProductDetailsResponse(JNIEnv *env, jobject object, jstring productId)
{
    bool t_success = true;

    OXTAutoStringRef t_product_id;
    
    t_success = OXTJavaStringToStringRef(env, productId, &t_product_id);
    if (t_success)
        t_success = OXTStorePostProductRequestResponse(*t_product_id);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doProductDetailsError(JNIEnv *env, jobject object, jstring productId, jstring error) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doProductDetailsError(JNIEnv *env, jobject object, jstring productId, jstring error)
{
    bool t_success = true;
    
    OXTAutoStringRef t_product_id;
    OXTAutoStringRef t_error;
    
    t_success = OXTJavaStringToStringRef(env, productId, &t_product_id) && OXTJavaStringToStringRef(env, error, &t_error);
    if (t_success)
        t_success = OXTStorePostProductRequestError(*t_product_id, *t_error);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTStoreRequestProductDetails(OXTStringRef p_product_id)
{
    // PM-2015-01-07: [[ Bug 14343 ]] Implement "mobileStoreRequestProductDetails" for LC 7.0.x
    bool t_result;
    
    OXTAndroidEngineRemoteCall("storeRequestProductDetails", "bx", &t_result, p_product_id);
    
    return t_result;
}

void OXTStoreSetPurchaseProperty(OXTExecContext& ctxt, OXTStringRef p_product_id, OXTStringRef p_property_name, OXTStringRef p_property_value)
{
    bool t_success;
    
    OXTAndroidEngineRemoteCall("storeSetPurchaseProperty", "bxxx", &t_success, p_product_id, p_property_name, p_property_value);
    
    if(!t_success)
        ctxt.Throw();
    
}

void OXTStoreGetPurchaseProperty(OXTExecContext& ctxt, OXTStringRef p_product_id, OXTStringRef p_property_name, OXTStringRef& r_property_value)
{
    OXTAutoStringRef t_result;
    
    OXTAndroidEngineRemoteCall("storeGetPurchaseProperty", "xxx", &(&t_result), p_product_id, p_property_name);
    
    if(!OXTStringCopy(*t_result, r_property_value))
        ctxt.Throw();
}

///////////////////////////////////////////////////////////////

class OXTStoreProductRequestResponseEvent : public OXTCustomEvent
{
public:
    OXTStoreProductRequestResponseEvent(OXTStringRef p_product_id);
    
    void Dispatch();
    void Destroy();
    
private:
    OXTAutoStringRef m_product_id;
};

OXTStoreProductRequestResponseEvent::OXTStoreProductRequestResponseEvent(OXTStringRef p_product_id)
    : m_product_id(p_product_id)
{
}

void OXTStoreProductRequestResponseEvent::Destroy()
{
    delete this;
}


void OXTStoreProductRequestResponseEvent::Dispatch()
{
    // PM-2015-01-07: We fetch these values from the store listing
    OXTExecContext ctxt(nil,nil,nil);
    OXTAutoStringRef t_product_id;
    OXTAutoStringRef t_description;
    OXTAutoStringRef t_title;
    OXTAutoStringRef t_itemType;
    OXTAutoStringRef t_price;
    OXTAutoStringRef t_itemImageUrl;
    OXTAutoStringRef t_itemDownloadUrl;
    OXTAutoStringRef t_subscriptionDurationUnit;
    OXTAutoStringRef t_subscriptionDurationMultiplier;
    
    OXTStoreGetPurchaseProperty(ctxt, *m_product_id, OXTSTR("productId"), &t_product_id);
    OXTStoreGetPurchaseProperty(ctxt, *m_product_id, OXTSTR("description"), &t_description);
    OXTStoreGetPurchaseProperty(ctxt, *m_product_id, OXTSTR("title"), &t_title);
    OXTStoreGetPurchaseProperty(ctxt, *m_product_id, OXTSTR("itemType"), &t_itemType);
    OXTStoreGetPurchaseProperty(ctxt, *m_product_id, OXTSTR("price"), &t_price);
    OXTStoreGetPurchaseProperty(ctxt, *m_product_id, OXTSTR("itemImageUrl"), &t_itemImageUrl);
    OXTStoreGetPurchaseProperty(ctxt, *m_product_id, OXTSTR("itemDownloadUrl"), &t_itemDownloadUrl);
    OXTStoreGetPurchaseProperty(ctxt, *m_product_id, OXTSTR("subscriptionDurationUnit"), &t_subscriptionDurationUnit);
    OXTStoreGetPurchaseProperty(ctxt, *m_product_id, OXTSTR("subscriptionDurationMultiplier"), &t_subscriptionDurationMultiplier);
    
    
    OXTAutoArrayRef t_array;
    OXTArrayCreateMutable(&t_array);
    
    OXTArrayStoreValue(*t_array, false, OXTNAME("productId"), *t_product_id);
    OXTArrayStoreValue(*t_array, false, OXTNAME("description"), *t_description);
    OXTArrayStoreValue(*t_array, false, OXTNAME("title"), *t_title);
    OXTArrayStoreValue(*t_array, false, OXTNAME("itemType"), *t_itemType);
    OXTArrayStoreValue(*t_array, false, OXTNAME("price"), *t_price);
    OXTArrayStoreValue(*t_array, false, OXTNAME("itemImageUrl"), *t_itemImageUrl);
    OXTArrayStoreValue(*t_array, false, OXTNAME("itemDownloadUrl"), *t_itemDownloadUrl);
    OXTArrayStoreValue(*t_array, false, OXTNAME("subscriptionDurationUnit"), *t_subscriptionDurationUnit);
    OXTArrayStoreValue(*t_array, false, OXTNAME("subscriptionDurationMultiplier"), *t_subscriptionDurationMultiplier);
    
    OXTParameter p1, p2;
    p1.setvalueref_argument(*m_product_id);
    p1.setnext(&p2);
    p2.setvalueref_argument(*t_array);
    
    OXTDefaultStackGet()->getcurcard()->message(OXTM_product_details_received, &p1);
}

bool OXTStorePostProductRequestResponse(OXTStringRef p_product_id)
{
    bool t_success;
    OXTCustomEvent *t_event = nil;
    t_event = new (nothrow) OXTStoreProductRequestResponseEvent(p_product_id);
    t_success = t_event != nil;
    
    if (t_success)
        OXTEventQueuePostCustom(t_event);
    
    return t_success;
}

////////

class OXTStoreProductRequestErrorEvent : public OXTCustomEvent
{
public:
    OXTStoreProductRequestErrorEvent(OXTStringRef p_product, OXTStringRef p_error);
    
    void Destroy();
    void Dispatch();
    
private:
    OXTAutoStringRef m_product;
    OXTAutoStringRef m_error;
};

OXTStoreProductRequestErrorEvent::OXTStoreProductRequestErrorEvent(OXTStringRef p_product_id, OXTStringRef p_error)
    : m_product(p_product_id), m_error(p_error)
{
}

void OXTStoreProductRequestErrorEvent::Destroy()
{
    delete this;
}

void OXTStoreProductRequestErrorEvent::Dispatch()
{
    OXTDefaultStackGet()->getcurcard()->message_with_valueref_args(OXTM_product_request_error, *m_product, *m_error);
}

bool OXTStorePostProductRequestError(OXTStringRef p_product, OXTStringRef p_error)
{
    bool t_success;
    OXTCustomEvent *t_event = nil;
    t_event = new (nothrow) OXTStoreProductRequestErrorEvent(p_product, p_error);
    t_success = t_event != nil;
    
    if (t_success)
        OXTEventQueuePostCustom(t_event);
    
    return t_success;
}

