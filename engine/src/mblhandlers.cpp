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

#include "sysdefs.h"
#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "globals.h"
#include "messagepath.h"
#include "scriptresult.h"
#include "stack.h"
#include "image.h"
#include "param.h"

#include "exec.h"

#include "util.h"

#include "mblsyntax.h"
#include "mblsensor.h"
#include "mblcontrol.h"
#include "mblstore.h"

#include "foundation-chunk.h"


////////////////////////////////////////////////////////////////////////////////

bool OXTParseParameters(OXTParameter*& p_parameters, const char *p_format, ...);

static const char *s_orientation_names[] =
{
	"unknown", "portrait", "portrait upside down", "landscape right", "landscape left", "face up", "face down", nil
};

////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTHandleCanComposeTextMessage(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    bool t_result;
    OXTTextMessagingGetCanComposeTextMessage(ctxt, t_result);
    
    if (t_result)
        ctxt . SetTheResultToValue(kOXTTrue);
    else
        ctxt . SetTheResultToValue(kOXTFalse);
    
    if (!ctxt . HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleComposeTextMessage(void *p_context, OXTParameter *p_parameters)
{
    OXTAutoStringRef t_recipients, t_body;
    
    bool t_success;
    OXTExecContext ctxt(nil, nil, nil);
    
	t_success = OXTParseParameters(p_parameters, "x", &(&t_recipients));
    if (t_success == false)
    {
         ctxt . SetTheResultToValue(kOXTFalse);
        return ES_NORMAL;
    }
    t_success = OXTParseParameters(p_parameters, "x", &(&t_body));
  
    
    if (t_success)
        OXTTextMessagingExecComposeTextMessage(ctxt, *t_recipients, *t_body);
    
	return ES_NORMAL;
}


///////////////////////////////////////////////////////////////////////////


Exec_stat OXTHandleLockIdleTimer(void* p_context, OXTParameter* p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTIdleTimerExecLockIdleTimer(ctxt);
    
    return ES_NORMAL;
}


Exec_stat OXTHandleUnlockIdleTimer(void* p_context, OXTParameter* p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTIdleTimerExecUnlockIdleTimer(ctxt);
    
    return ES_NORMAL;    
}

Exec_stat OXTHandleIdleTimerLocked(void* p_context, OXTParameter* p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    bool t_result;
    
    OXTIdleTimerGetIdleTimerLocked(ctxt, t_result);
    
    if (t_result)
        ctxt.SetTheResultToValue(kOXTTrue);    
    else
        ctxt.SetTheResultToValue(kOXTFalse);
    
    if (ctxt.HasError())
        return ES_ERROR;        
    else
        return ES_NORMAL;
}


///////////////////////////////////////////////////////////////////////////


Exec_stat OXTHandleCanMakePurchase(void* p_context, OXTParameter* p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    bool t_result;
    
    OXTStoreGetCanMakePurchase(ctxt, t_result);
    
    if (t_result)
        ctxt.SetTheResultToValue(kOXTTrue);
    else
        ctxt.SetTheResultToValue(kOXTFalse);
    
    if (ctxt.HasError())
        return ES_ERROR;
    else
        return ES_NORMAL;    
}

Exec_stat OXTHandleEnablePurchaseUpdates(void* p_context, OXTParameter* p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTStoreExecEnablePurchaseUpdates(ctxt);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleDisablePurchaseUpdates(void* p_context, OXTParameter* p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTStoreExecDisablePurchaseUpdates(ctxt);
    
    if(!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}
    
Exec_stat OXTHandleRestorePurchases(void* p_context, OXTParameter* p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTStoreExecRestorePurchases(ctxt);
    
    if(!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}


Exec_stat OXTHandlePurchaseList(void* p_context, OXTParameter* p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_list;
    
    OXTStoreGetPurchaseList(ctxt, &t_list);
    
    if(!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(*t_list);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}

Exec_stat OXTHandlePurchaseCreate(void* p_context, OXTParameter* p_parameters)
{
    bool t_success = true;
    OXTAutoStringRef t_product_id;
    uint32_t t_id;
    
    OXTExecContext ctxt(nil, nil, nil);
    
    if (t_success)
        t_success = OXTParseParameters(p_parameters, "x", &(&t_product_id));
    
    if (t_success)
        OXTStoreExecCreatePurchase(ctxt, *t_product_id, t_id);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToNumber(t_id);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}


Exec_stat OXTHandlePurchaseState(void* p_context, OXTParameter* p_parameters)
{
	bool t_success = true;
	
	uint32_t t_id;
    OXTAutoStringRef t_state;
    
    OXTExecContext ctxt(nil, nil, nil);
	
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "u", &t_id);
    
	if (t_success)
		OXTStoreGetPurchaseState(ctxt, t_id, &t_state);
	
	if (!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(*t_state);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}


Exec_stat OXTHandlePurchaseError(void* p_context, OXTParameter* p_parameters)
{
	bool t_success = true;
	
    OXTStringRef t_error;
	uint32_t t_id;
    
    OXTExecContext ctxt(nil, nil, nil);
	
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "u", &t_id);
	
	if (t_success)
        OXTStoreGetPurchaseError(ctxt, t_id, t_error);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(t_error);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}

Exec_stat OXTHandlePurchaseGet(void *context, OXTParameter *p_parameters)
{
	bool t_success = true;
	
	uint32_t t_id;
	OXTAutoStringRef t_prop_name;
    OXTAutoValueRef t_value;
	
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "ux", &t_id, &(&t_prop_name));
	
    OXTExecContext ctxt(nil, nil, nil);
	
	if (t_success)
        OXTStoreExecGet(ctxt, t_id, *t_prop_name, &t_value);
	
	if (!ctxt . HasError())
    {
        ctxt . SetTheResultToValue(*t_value);
        return ES_NORMAL;
    }
    
    ctxt . SetTheResultToEmpty();
	return ES_ERROR;
}


Exec_stat OXTHandlePurchaseSet(void *context, OXTParameter *p_parameters)
{
	bool t_success = true;
	
	uint32_t t_id;
	OXTAutoStringRef t_prop_name;
    uint32_t t_quantity;
    OXTAutoNumberRef t_quantity_ref;
	
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "uxu", &t_id, &(&t_prop_name), &t_quantity);
		
	OXTExecContext ctxt(nil, nil, nil);
    
	if (t_success)
        t_success = OXTNumberCreateWithInteger(t_quantity, &t_quantity_ref);

    if (t_success)
        OXTStoreExecSet(ctxt, t_id, &t_prop_name, *t_quantity_ref);
	
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandlePurchaseSendRequest(void *context, OXTParameter *p_parameters)
{
	bool t_success = true;
	
	uint32_t t_id;
	
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "u", &t_id);
    
    OXTExecContext ctxt(nil, nil, nil);
    
    if (t_success)
        OXTStoreExecSendPurchaseRequest(ctxt, t_id);
    
	if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleMakePurchase(void *context, OXTParameter *p_parameters)
{
    bool t_success = true;
    
    OXTAutoStringRef t_prod_id;
    OXTAutoStringRef t_quantity;
    OXTAutoStringRef t_payload;
    uint32_t t_id;
    
    if (t_success)
        t_success = OXTParseParameters(p_parameters, "xxx", &(&t_prod_id), &(&t_quantity), &(&t_payload));
    
    OXTExecContext ctxt(nil, nil, nil);
    
    if (t_success)
        OXTStoreExecCreatePurchase(ctxt, *t_prod_id, t_id);
   
    if (t_success)
        OXTStoreExecMakePurchase(ctxt, *t_prod_id, *t_quantity, *t_payload);
    
    if (!ctxt. HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleConfirmPurchase(void *context, OXTParameter *p_parameters)
{
    bool t_success = true;
    
    OXTAutoStringRef t_prod_id;
    
    if (t_success)
        t_success = OXTParseParameters(p_parameters, "x", &(&t_prod_id));
    
    OXTExecContext ctxt(nil, nil, nil);
    
    if (t_success)
        OXTStoreExecConfirmPurchase(ctxt, *t_prod_id);
    
    if (!ctxt . HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleProductSetType(void *context, OXTParameter *p_parameter)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_product_id, t_product_type;
    bool t_success;
    
    t_success = OXTParseParameters(p_parameter, "xx", &(&t_product_id), &(&t_product_type));
    
    if (t_success)
        OXTStoreExecProductSetType(ctxt, *t_product_id, *t_product_type);
    
    if (!ctxt . HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}


Exec_stat OXTHandlePurchaseConfirmDelivery(void *context, OXTParameter *p_parameters)
{
	bool t_success = true;
	
	uint32_t t_id;
	
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "u", &t_id);
	
    OXTExecContext ctxt(nil, nil, nil);
    
	if (t_success)
        OXTStoreExecConfirmPurchaseDelivery(ctxt, t_id);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}


Exec_stat OXTHandleRequestProductDetails(void *context, OXTParameter *p_parameters)
{
    OXTAutoStringRef t_product;
    bool t_success = true;    
    if (t_success)
        t_success = OXTParseParameters(p_parameters, "x", &(&t_product));
        
    OXTExecContext ctxt(nil, nil, nil);
    
    if (t_success)
        OXTStoreExecRequestProductDetails(ctxt, *t_product);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleConsumePurchase(void *context, OXTParameter *p_parameters)
{
    OXTAutoStringRef t_product;
    bool t_success = true;
    if (t_success)
        t_success = OXTParseParameters(p_parameters, "x", &(&t_product));
    
    OXTExecContext ctxt(nil, nil, nil);
    
    if (t_success)
        OXTStoreExecConsumePurchase(ctxt, *t_product);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleGetPurchases(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_purchases;
    OXTStoreGetPurchaseList(ctxt, &t_purchases);
    
    if (!ctxt . HasError())
    {
        ctxt . SetTheResultToValue(*t_purchases);
        return ES_NORMAL;
    }
    
    ctxt . SetTheResultToEmpty();
    return ES_ERROR;
}

Exec_stat OXTHandlePurchaseVerify(void *context, OXTParameter *p_parameters)
{
    bool t_success = true;
    bool t_verified = true;
    
    uint32_t t_id;
    
    if (t_success)
        t_success = OXTParseParameters(p_parameters, "ub", &t_id, &t_verified);
    
    OXTExecContext ctxt(nil, nil, nil);
    
    if (t_success)
        OXTStoreExecPurchaseVerify(ctxt, t_id, t_verified);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleGetPurchaseProperty(void *context, OXTParameter *p_parameters)
{
    bool t_success = true;
    OXTAutoStringRef t_product_id, t_prop_name, t_prop_value;
    OXTExecContext ctxt(nil,nil,nil);
    
    if (t_success)
        t_success = OXTParseParameters(p_parameters, "xx", &(&t_product_id), &(&t_prop_name));
    
    if (t_success)
        OXTStoreGetPurchaseProperty(ctxt, *t_product_id, *t_prop_name, &t_prop_value);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(*t_prop_value);
        return ES_NORMAL;
    }
    
    return ES_ERROR;
}

////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTHandleDeviceOrientation(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);

	intenum_t t_orientation;
	OXTOrientationGetDeviceOrientation(ctxt, t_orientation);

	ctxt . SetTheResultToStaticCString(s_orientation_names[(int)t_orientation]);

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleOrientation(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);

	intenum_t t_orientation;
	OXTOrientationGetOrientation(ctxt, t_orientation);

	ctxt . SetTheResultToStaticCString(s_orientation_names[(int)t_orientation]);

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleAllowedOrientations(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);

	intset_t t_orientations;
	OXTOrientationGetAllowedOrientations(ctxt, t_orientations);

	bool t_success;
	t_success = true;
	
	OXTAutoListRef t_orientation_list;

	if (t_success)
		t_success = OXTListCreateMutable(',', &t_orientation_list);

	for (uint32_t j = 0; s_orientation_names[j] != nil; j++)
	{
		if ((t_orientations & (1 << j)) != 0)
		{		
			OXTAutoStringRef t_orientation;
			if (t_success)
				t_success = OXTStringFormat(&t_orientation, "%s", s_orientation_names[j]);

			if (t_success)
				t_success = OXTListAppend(*t_orientation_list, *t_orientation);
		}
	}

	OXTAutoStringRef t_result;
	if (t_success)
		t_success = OXTListCopyAsString(*t_orientation_list, &t_result);

	if (t_success)
	{
		ctxt . SetTheResultToValue(*t_result);
		return ES_NORMAL;
	}

	return ES_ERROR;
}

Exec_stat OXTHandleSetFullScreenRectForOrientations(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_orientations;
    
    bool t_success = p_parameters != nil;
    
    if (t_success)
    {
        OXTAutoValueRef t_value;
        if (p_parameters -> eval_argument(ctxt, &t_value))
        {
            ctxt . ConvertToString(*t_value, &t_orientations);
        }
        t_success = t_orientations.IsSet();
        p_parameters = p_parameters -> getnext();
    }
    
    OXTRectangle *t_rect_ptr = nullptr;
    OXTRectangle t_rect;
    
    if (t_success && p_parameters != nil)
    {
        OXTAutoValueRef t_value;
        if (p_parameters -> eval_argument(ctxt, &t_value))
        {
            bool t_have_rect = false;
            ctxt.TryToConvertToLegacyRectangle(*t_value, t_have_rect, t_rect);
            if (t_have_rect)
            {
                t_rect_ptr = &t_rect;
            }
        }
    }
    
    OXTAutoArrayRef t_orientations_array;
    if (t_success)
    {
        t_success = OXTStringSplit(*t_orientations, OXTSTR(","), nil, kOXTCompareExact, &t_orientations_array);
    }
    
    uint32_t t_orientations_count;
    if (t_success)
    {
        t_orientations_count = OXTArrayGetCount(*t_orientations_array);
    }
    
    intset_t t_orientations_set = 0;
    if (t_success)
    {
        for(uint32_t i = 0; i < t_orientations_count; i++)
        {
            // Note: 't_orientations_array' is an array of strings
            OXTValueRef t_orien_value = nil;
            if (OXTArrayFetchValueAtIndex(*t_orientations_array, i + 1, t_orien_value))
            {
                OXTStringRef t_orientation = (OXTStringRef)(t_orien_value);
                if (OXTStringIsEqualToCString(t_orientation, "portrait", kOXTCompareCaseless))
                    t_orientations_set |= ORIENTATION_PORTRAIT;
                else if (OXTStringIsEqualToCString(t_orientation, "portrait upside down", kOXTCompareCaseless))
                    t_orientations_set |= ORIENTATION_PORTRAIT_UPSIDE_DOWN;
                else if (OXTStringIsEqualToCString(t_orientation, "landscape right", kOXTCompareCaseless))
                    t_orientations_set |= ORIENTATION_LANDSCAPE_RIGHT;
                else if (OXTStringIsEqualToCString(t_orientation, "landscape left", kOXTCompareCaseless))
                    t_orientations_set |= ORIENTATION_LANDSCAPE_LEFT;
                else if (OXTStringIsEqualToCString(t_orientation, "face up", kOXTCompareCaseless))
                    t_orientations_set |= ORIENTATION_FACE_UP;
                else if (OXTStringIsEqualToCString(t_orientation, "face down", kOXTCompareCaseless))
                    t_orientations_set |= ORIENTATION_FACE_DOWN;
            }
        }
    }
    
    if (t_success)
    {
        OXTOrientationSetRectForOrientations(ctxt, t_orientations_set, t_rect_ptr);
    }
    
    if (t_success && !ctxt . HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleSetAllowedOrientations(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);

	OXTAutoStringRef t_orientations;
	
	if (p_parameters != nil)
	{
        OXTAutoValueRef t_value;
		p_parameters -> eval_argument(ctxt, &t_value);
        ctxt . ConvertToString(*t_value, &t_orientations);
	}

    bool t_success = true;
    OXTAutoArrayRef t_orientations_array;
    if (t_success)
        t_success = OXTStringSplit(*t_orientations, OXTSTR(","), nil, kOXTCompareExact, &t_orientations_array);
    
    uint32_t t_orientations_count = OXTArrayGetCount(*t_orientations_array);
    intset_t t_orientations_set;
	t_orientations_set = 0;
	if (t_success)
    {
		for(uint32_t i = 0; i < t_orientations_count; i++)
        {
            // Note: 't_orientations_array' is an array of strings
			OXTValueRef t_orien_value = nil;
            /* UNCHECKED */ OXTArrayFetchValueAtIndex(*t_orientations_array, i + 1, t_orien_value);
			OXTStringRef t_orientation = (OXTStringRef)(t_orien_value);
            if (OXTStringIsEqualToCString(t_orientation, "portrait", kOXTCompareCaseless))
                t_orientations_set |= ORIENTATION_PORTRAIT;
            else if (OXTStringIsEqualToCString(t_orientation, "portrait upside down", kOXTCompareCaseless))
                t_orientations_set |= ORIENTATION_PORTRAIT_UPSIDE_DOWN;
            else if (OXTStringIsEqualToCString(t_orientation, "landscape right", kOXTCompareCaseless))
                t_orientations_set |= ORIENTATION_LANDSCAPE_RIGHT;
            else if (OXTStringIsEqualToCString(t_orientation, "landscape left", kOXTCompareCaseless))
                t_orientations_set |= ORIENTATION_LANDSCAPE_LEFT;
            else if (OXTStringIsEqualToCString(t_orientation, "face up", kOXTCompareCaseless))
                t_orientations_set |= ORIENTATION_FACE_UP;
            else if (OXTStringIsEqualToCString(t_orientation, "face down", kOXTCompareCaseless))
                t_orientations_set |= ORIENTATION_FACE_DOWN;
            
        }
	}

	OXTOrientationSetAllowedOrientations(ctxt, t_orientations_set);

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleOrientationLocked(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);

	bool t_locked;
	OXTOrientationGetOrientationLocked(ctxt, t_locked);

    if (t_locked)
        ctxt . SetTheResultToValue(kOXTTrue);
    else
        ctxt . SetTheResultToValue(kOXTFalse);
    
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleLockOrientation(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);

	OXTOrientationExecLockOrientation(ctxt);

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleUnlockOrientation(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);

	OXTOrientationExecUnlockOrientation(ctxt);

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTHandleRevMail(void *context, OXTParameter *p_parameters)
{
	OXTAutoStringRef t_address, t_cc_address, t_subject, t_message_body;

	OXTExecContext ctxt(nil, nil, nil);
	
	if (p_parameters != nil)
	{
        OXTAutoValueRef t_value;
		p_parameters -> eval_argument(ctxt, &t_value);
        ctxt . ConvertToString(*t_value, &t_address);
		p_parameters = p_parameters -> getnext();
	}
	
	if (p_parameters != nil)
	{
        OXTAutoValueRef t_value;
		p_parameters -> eval_argument(ctxt, &t_value);
        ctxt . ConvertToString(*t_value, &t_cc_address);
        p_parameters = p_parameters -> getnext();
	}
	
	if (p_parameters != nil)
	{
        OXTAutoValueRef t_value;
		p_parameters -> eval_argument(ctxt, &t_value);
        ctxt . ConvertToString(*t_value, &t_subject);
		p_parameters = p_parameters -> getnext();
	}
	
	if (p_parameters != nil)
	{
        OXTAutoValueRef t_value;
		p_parameters -> eval_argument(ctxt, &t_value);
        ctxt . ConvertToString(*t_value, &t_message_body);
		p_parameters = p_parameters -> getnext();
	}

	OXTMailExecSendEmail(ctxt, *t_address, *t_cc_address, *t_subject, *t_message_body);
	
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleComposePlainMail(void *context, OXTParameter *p_parameters)
{
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_to, t_cc, t_bcc, t_subject, t_body;
	OXTAutoArrayRef t_attachments;

	if (t_success)
		t_success = OXTParseParameters(p_parameters, "|xxxxxa", &(&t_subject), &(&t_to), &(&t_cc), &(&t_bcc), &(&t_body), &(&t_attachments));

	OXTExecContext ctxt(nil, nil, nil);

	if (t_success)
		OXTMailExecComposeMail(ctxt, *t_to, *t_cc, *t_bcc, *t_subject, *t_body, *t_attachments);

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleComposeUnicodeMail(void *context, OXTParameter *p_parameters)
{
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_to, t_cc, t_bcc, t_subject, t_body;
	OXTAutoArrayRef t_attachments;

	if (t_success)
		t_success = OXTParseParameters(p_parameters, "|xxxxxa", &(&t_subject), &(&t_to), &(&t_cc), &(&t_bcc), &(&t_body), &(&t_attachments));

	OXTExecContext ctxt(nil, nil, nil);

	if (t_success)
		OXTMailExecComposeUnicodeMail(ctxt, *t_to, *t_cc, *t_bcc, *t_subject, *t_body, *t_attachments);

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleComposeHtmlMail(void *context, OXTParameter *p_parameters)
{
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_to, t_cc, t_bcc, t_subject, t_body;
	OXTAutoArrayRef t_attachments;

	if (t_success)
		t_success = OXTParseParameters(p_parameters, "|xxxxxa", &(&t_subject), &(&t_to), &(&t_cc), &(&t_bcc), &(&t_body), &(&t_attachments));

	OXTExecContext ctxt(nil, nil, nil);

	if (t_success)
        OXTMailExecComposeHtmlMail(ctxt, *t_to, *t_cc, *t_bcc, *t_subject, *t_body, *t_attachments);

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleCanSendMail(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);

	bool t_can_send;

	OXTMailGetCanSendMail(ctxt, t_can_send);
    
    if (t_can_send)
        ctxt . SetTheResultToValue(kOXTTrue);
    else
        ctxt . SetTheResultToValue(kOXTFalse);
    
    return ES_NORMAL;
}

////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTHandleStartTrackingSensor(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTSensorType t_sensor = kOXTSensorTypeUnknown;
    bool t_loosely = false;
    
    if (p_parameters)
    {
        OXTAutoValueRef t_value;
        OXTAutoStringRef t_string;
        p_parameters->eval_argument(ctxt, &t_value);
        /* UNCHECKED */ ctxt . ConvertToString(*t_value, &t_string);
        t_sensor = OXTSensorTypeFromString(*t_string);
        p_parameters = p_parameters->getnext();
    }
    
    if (p_parameters)
    {
        OXTAutoValueRef t_value;
        OXTAutoBooleanRef t_bool;
        p_parameters->eval_argument(ctxt, &t_value);
        // PM-2015-03-11: [[ Bug 14855 ]] Evaluate correctly the second param
        if (ctxt . ConvertToBoolean(*t_value, &t_bool))
            t_loosely = OXTValueIsEqualTo(*t_bool, kOXTTrue);
        // if conversion fails, keep the same behaviour as in LC 6.7
        else
            t_loosely = false;
    }
    
	ctxt . SetTheResultToEmpty();
    
    if (t_sensor != kOXTSensorTypeUnknown)
    {
        OXTSensorExecStartTrackingSensor(ctxt, (intenum_t)t_sensor, t_loosely);
    }
    
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleStopTrackingSensor(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTSensorType t_sensor = kOXTSensorTypeUnknown;
    
    if (p_parameters)
    {
        OXTAutoValueRef t_value;
        OXTAutoStringRef t_string;
        p_parameters->eval_argument(ctxt, &t_value);
        /* UNCHECKED */ ctxt . ConvertToString(*t_value, &t_string);
        t_sensor = OXTSensorTypeFromString(*t_string);
        p_parameters = p_parameters->getnext();
    }

	ctxt . SetTheResultToEmpty();

    if (t_sensor != kOXTSensorTypeUnknown)
    {
        OXTSensorExecStopTrackingSensor(ctxt, (intenum_t)t_sensor);
    }
    
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

// MM-2012-02-11: Added support old style sensor syntax (iPhoneEnableAcceleromter etc)
Exec_stat OXTHandleAccelerometerEnablement(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	if ((bool)p_context)
        OXTSensorExecStartTrackingSensor(ctxt, kOXTSensorTypeAcceleration, false);
    else
        OXTSensorExecStopTrackingSensor(ctxt, (intenum_t)kOXTSensorTypeAcceleration);
    
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleLocationTrackingState(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	if ((bool)p_context)
        OXTSensorExecStartTrackingSensor(ctxt, kOXTSensorTypeLocation, false);
    else
        OXTSensorExecStopTrackingSensor(ctxt, (intenum_t)kOXTSensorTypeLocation);
    
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleHeadingTrackingState(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	if ((bool)p_context)
        OXTSensorExecStartTrackingSensor(ctxt, kOXTSensorTypeHeading, true);
    else
        OXTSensorExecStopTrackingSensor(ctxt, (intenum_t)kOXTSensorTypeHeading);
    
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleSensorReading(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTSensorType t_sensor = kOXTSensorTypeUnknown;
    bool t_detailed = false;
    
    if (p_parameters)
    {
        OXTAutoValueRef t_value;
        OXTAutoStringRef t_string;
        p_parameters->eval_argument(ctxt, &t_value);
        /* UNCHECKED */ ctxt . ConvertToString(*t_value, &t_string);
        t_sensor = OXTSensorTypeFromString(*t_string);
        p_parameters = p_parameters->getnext();
    }
    
    if (p_parameters)
    {
        OXTAutoValueRef t_value;
        OXTAutoBooleanRef t_bool;
        p_parameters->eval_argument(ctxt, &t_value);
        // PM-2015-03-11: [[ Bug 14855 ]] Evaluate correctly the second param
        if(ctxt . ConvertToBoolean(*t_value, &t_bool))
            t_detailed = OXTValueIsEqualTo(*t_bool, kOXTTrue);
        // if conversion fails, keep the same behaviour as in LC 6.7
        else
            t_detailed = false;
    }
    
    ctxt . SetTheResultToEmpty();
    
    OXTAutoArrayRef t_detailed_reading;
    OXTAutoStringRef t_reading;

    switch (t_sensor)
    {
        case kOXTSensorTypeLocation:
        {
            if (t_detailed)
                OXTSensorGetDetailedLocationOfDevice(ctxt, &t_detailed_reading);
            else
                OXTSensorGetLocationOfDevice(ctxt, &t_reading);
            break;
        }
        case kOXTSensorTypeHeading:
        {
            if (t_detailed)
                OXTSensorGetDetailedHeadingOfDevice(ctxt,& t_detailed_reading);
            else
                OXTSensorGetHeadingOfDevice(ctxt, &t_reading);
            break;
        }
        case kOXTSensorTypeAcceleration:
        {
            if (t_detailed)
                OXTSensorGetDetailedAccelerationOfDevice(ctxt, &t_detailed_reading);
            else
                OXTSensorGetAccelerationOfDevice(ctxt, &t_reading);
            break;
        }
        case kOXTSensorTypeRotationRate:
        {
            if (t_detailed)
                OXTSensorGetDetailedRotationRateOfDevice(ctxt, &t_detailed_reading);
            else
                OXTSensorGetRotationRateOfDevice(ctxt, &t_reading);
            break;
        }
        default:
            break;
    }
    
    if (t_detailed)
    {
        if (*t_detailed_reading != nil)
            ctxt . SetTheResultToValue(*t_detailed_reading);
    }
    else
    {
        if (*t_reading != nil)
            ctxt . SetTheResultToValue(*t_reading);
    }

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

// MM-2012-02-11: Added support old style sensor syntax (iPhoneGetCurrentLocation etc)
Exec_stat OXTHandleCurrentLocation(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
    OXTAutoArrayRef t_detailed_reading;
    OXTSensorGetDetailedLocationOfDevice(ctxt, &t_detailed_reading);
    
    if (*t_detailed_reading != nil)    
        ctxt . SetTheResultToValue(*t_detailed_reading);

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleCurrentHeading(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
    OXTAutoArrayRef t_detailed_reading;
    OXTSensorGetDetailedHeadingOfDevice(ctxt, &t_detailed_reading);
    if (*t_detailed_reading != nil)
        ctxt . SetTheResultToValue(*t_detailed_reading);
    
	if (!ctxt . HasError())
        return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleSetHeadingCalibrationTimeout(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
    int t_timeout;
    t_timeout = 0;
    if (p_parameters)
    {
        OXTAutoValueRef t_value;
        OXTAutoNumberRef t_number;
        p_parameters->eval_argument(ctxt, &t_value);
        /* UNCHECKED */ ctxt . ConvertToNumber(*t_value, &t_number);
        t_timeout = OXTNumberFetchAsInteger(*t_number);
    }
    else
    {
        // We need a parameter
        ctxt . Throw();
    }
    
    if (!ctxt . HasError())
        OXTSensorSetLocationCalibrationTimeout(ctxt, t_timeout);
    
    
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleHeadingCalibrationTimeout(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
    int t_timeout;
    OXTSensorGetLocationCalibrationTimeout(ctxt, t_timeout);
    OXTScriptResultSetNumber(t_timeout);

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleSensorAvailable(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();

    OXTSensorType t_sensor;
    t_sensor = kOXTSensorTypeUnknown;    
    if (p_parameters)
    {
        OXTAutoValueRef t_value;
        OXTAutoStringRef t_string;
        p_parameters->eval_argument(ctxt, &t_value);
        /* UNCHECKED */ ctxt . ConvertToString(*t_value, &t_string);
        t_sensor = OXTSensorTypeFromString(*t_string);
        p_parameters = p_parameters->getnext();
    }    
    
    bool t_available;
    t_available = false;
    OXTSensorGetSensorAvailable(ctxt, t_sensor, t_available);
    
    if (t_available)
        ctxt . SetTheResultToValue(kOXTTrue);
    else
        ctxt . SetTheResultToValue(kOXTFalse);
    
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleAllowBackgroundLocationUpdates(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    ctxt . SetTheResultToEmpty();
    
    bool t_allow_background_location_updates = false;
    
    if (p_parameters)
    {
        OXTAutoValueRef t_value;
        OXTAutoBooleanRef t_bool;
        p_parameters->eval_argument(ctxt, &t_value);
        if(ctxt . ConvertToBoolean(*t_value, &t_bool))
            t_allow_background_location_updates = OXTValueIsEqualTo(*t_bool, kOXTTrue);
    }
    
    OXTSensorAllowBackgroundLocationUpdates(ctxt, t_allow_background_location_updates);
    
    if (!ctxt . HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleCanTrackLocation(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
        
    bool t_available;
    t_available = false;
    OXTSensorGetSensorAvailable(ctxt, kOXTSensorTypeLocation, t_available);
    
    if (t_available)
        ctxt . SetTheResultToValue(kOXTTrue);
    else
        ctxt . SetTheResultToValue(kOXTFalse);
    
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleCanTrackHeading(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
    bool t_available;
    t_available = false;
    OXTSensorGetSensorAvailable(ctxt, kOXTSensorTypeHeading, t_available);
    
    if (t_available)
        ctxt . SetTheResultToValue(kOXTTrue);
    else
        ctxt . SetTheResultToValue(kOXTFalse);
    
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleSetLocationHistoryLimit(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    if (p_parameters == nil)
        return ES_NORMAL;
    
    OXTAutoValueRef t_value;
    p_parameters->eval_argument(ctxt, &t_value);
        
    uinteger_t t_limit = 0;
    /* UNCHECKED */ ctxt . ConvertToUnsignedInteger(*t_value, t_limit);
    
    OXTSensorSetLocationSampleLimit(t_limit);
    return ES_NORMAL;
}

Exec_stat OXTHandleGetLocationHistoryLimit(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    ctxt.SetTheResultToNumber(OXTSensorGetLocationSampleLimit());
    return ES_NORMAL;
}

Exec_stat OXTHandleGetLocationHistory(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    OXTAutoArrayRef t_array;
    OXTSensorGetLocationHistoryOfDevice(ctxt, &t_array);
    ctxt.SetTheResultToValue(*t_array);
    return ES_NORMAL;
}

////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTHandlePickContact(void *context, OXTParameter *p_parameters) // ABPeoplePickerNavigationController
{
    OXTExecContext ctxt(nil, nil, nil);

    OXTAddressBookExecPickContact(ctxt);
    
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleShowContact(void *context, OXTParameter *p_parameters) // ABPersonViewController
{
    int32_t t_contact_id = 0;
    OXTExecContext ctxt(nil, nil, nil);

    if (p_parameters)
    {
        OXTAutoValueRef t_value;
        OXTAutoNumberRef t_number;
        p_parameters->eval_argument(ctxt, &t_value);
        /* UNCHECKED */ ctxt . ConvertToNumber(*t_value, &t_number);
        t_contact_id = OXTNumberFetchAsInteger(*t_number);
    }

    OXTAddressBookExecShowContact(ctxt, t_contact_id);

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleCreateContact(void *context, OXTParameter *p_parameters) // ABNewPersonViewController
{
    OXTExecContext ctxt(nil, nil, nil);

    OXTAddressBookExecCreateContact(ctxt);

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleUpdateContact(void *context, OXTParameter *p_parameters) // ABUnknownPersonViewController
{
    OXTExecContext ctxt(nil, nil, nil);

	OXTAutoArrayRef t_contact;
	OXTAutoStringRef t_title;
	OXTAutoStringRef t_message;
	OXTAutoStringRef t_alternate_name;

    // PM-2015-05-21: [[ Bug 14792 ]] Make sure params are parsed properly
	if (OXTParseParameters(p_parameters, "a|xxx", &(&t_contact), &(&t_title), &(&t_message), &(&t_alternate_name)))
	    OXTAddressBookExecUpdateContact(ctxt, *t_contact, *t_title, *t_message, *t_alternate_name);
    
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleGetContactData(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);

    int32_t t_contact_id = 0;
    if (p_parameters)
    {
        OXTAutoValueRef t_value;
        OXTAutoNumberRef t_number;
        p_parameters->eval_argument(ctxt, &t_value);
        /* UNCHECKED */ ctxt . ConvertToNumber(*t_value, &t_number);
        t_contact_id = OXTNumberFetchAsInteger(*t_number);
    }
    
	OXTAutoArrayRef t_contact_data;
	OXTAddressBookGetContactData(ctxt, t_contact_id, &t_contact_data);

	if (*t_contact_data != nil)
		ctxt . SetTheResultToValue(*t_contact_data);
	else
		ctxt . SetTheResultToEmpty();

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleRemoveContact(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);

    int32_t t_contact_id = 0;
    if (p_parameters)
    {
        OXTAutoValueRef t_value;
        OXTAutoNumberRef t_number;
        p_parameters->eval_argument(ctxt, &t_value);
        /* UNCHECKED */ ctxt . ConvertToNumber(*t_value, &t_number);
        t_contact_id = OXTNumberFetchAsInteger(*t_number);
    }
    
	OXTAddressBookExecRemoveContact(ctxt, t_contact_id);

	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleAddContact(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    // Handle parameters. We are doing that in a dedicated call
	OXTAutoArrayRef t_contact;
	
	/* UNCHECKED */ OXTParseParameters(p_parameters, "a", &(&t_contact));

    // Call the Exec implementation
    OXTAddressBookExecAddContact(ctxt, *t_contact);
    
    // Set return value
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}

Exec_stat OXTHandleFindContact(void *context, OXTParameter *p_parameters)
{
    OXTAutoStringRef t_contact_name;
    OXTExecContext ctxt(nil, nil, nil);
    // Handle parameters.
    if (p_parameters)
    {
        OXTAutoValueRef t_value;
        p_parameters->eval_argument(ctxt, &t_value);
        /* UNCHECKED */ ctxt . ConvertToString(*t_value, &t_contact_name);
    }
    ctxt.SetTheResultToEmpty();
    // Call the Exec implementation
    OXTAddressBookExecFindContact(ctxt, *t_contact_name);
    // Set return value
	if (!ctxt . HasError())
		return ES_NORMAL;

	return ES_ERROR;
}


//////////////////////////////////////////////////////////////////////////////


Exec_stat OXTHandleAdRegister(void *context, OXTParameter *p_parameters)
{
	bool t_success;
	t_success = true;
    
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	OXTAutoStringRef t_key;
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_key));
	
	if (t_success)
		OXTAdExecRegisterWithInneractive(ctxt, *t_key);
    
	if (!ctxt . HasError())
		return ES_NORMAL;
    
    return ES_ERROR;
}


Exec_stat OXTHandleAdCreate(void *context, OXTParameter *p_parameters)
{
	bool t_success;
	t_success = true;
    
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	OXTAutoStringRef t_ad;
    OXTAutoStringRef t_type;
    
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "xx", &(&t_ad), &(&t_type));
    
    OXTAdTopLeft t_topleft = {0,0};
    OXTAutoStringRef t_topleft_string;
    
    if (t_success)
    {
        if (OXTParseParameters(p_parameters, "x", &(&t_topleft_string)))
            /* UNCHECKED */ sscanf(OXTStringGetCString(*t_topleft_string), "%u,%u", &t_topleft.x, &t_topleft.y);
    }
    
    OXTAutoArrayRef t_metadata;
    
    if (t_success)
        t_success = OXTParseParameters(p_parameters, "a", &(&t_metadata));
    
	if (t_success)
		OXTAdExecCreateAd(ctxt, *t_ad, *t_type, t_topleft, *t_metadata);
    
    
    if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleAdDelete(void *context, OXTParameter *p_parameters)
{
	bool t_success;
	t_success = true;
    
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	OXTAutoStringRef t_ad;

	if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_ad));
	
	if (t_success)
		OXTAdExecDeleteAd(ctxt, *t_ad);
        
    if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleAdGetVisible(void *context, OXTParameter *p_parameters)
{
	bool t_success;
	t_success = true;
    
    OXTExecContext ctxt(nil, nil, nil);
    
	OXTAutoStringRef t_ad;
    
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_ad));
	
    bool t_visible;
    t_visible = false;
    
	if (t_success)
		OXTAdGetVisibleOfAd(ctxt, *t_ad, t_visible);
    
    
    if (!ctxt . HasError())
    {
        if (t_visible)
            ctxt.SetTheResultToValue(kOXTTrueString);
        else
            ctxt.SetTheResultToValue(kOXTFalseString);
        
		return ES_NORMAL;
    }

	ctxt . SetTheResultToEmpty();
	return ES_ERROR;
}

Exec_stat OXTHandleAdSetVisible(void *context, OXTParameter *p_parameters)
{
	bool t_success;
	t_success = true;
    
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	OXTAutoStringRef t_ad;
    
    bool t_visible;
    t_visible = false;
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "xb", &(&t_ad), &t_visible);
	
	if (t_success)
		OXTAdSetVisibleOfAd(ctxt, *t_ad, t_visible);
    
    if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleAdGetTopLeft(void *context, OXTParameter *p_parameters)
{
	bool t_success;
	t_success = true;
    
    OXTExecContext ctxt(nil, nil, nil);
    
	OXTAutoStringRef t_ad;
    
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_ad));
	
    OXTAdTopLeft t_topleft = {0,0};
    
	if (t_success)
		OXTAdGetTopLeftOfAd(ctxt, *t_ad, t_topleft);
    
    if (!ctxt . HasError())
    {
        OXTAutoStringRef t_topleft_string;
        if(OXTStringFormat(&t_topleft_string, "%u,%u", t_topleft.x, t_topleft.y))
        {
            ctxt.SetTheResultToValue(*t_topleft_string);
            return ES_NORMAL;
        }
    }
    
    ctxt.SetTheResultToEmpty();
	return ES_ERROR;
}

Exec_stat OXTHandleAdSetTopLeft(void *context, OXTParameter *p_parameters)
{
	bool t_success;
	t_success = true;
    
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	OXTAutoStringRef t_ad;
    OXTAutoStringRef t_topleft_string;
    OXTAdTopLeft t_topleft = {0,0};
	
    if (t_success)
		t_success = OXTParseParameters(p_parameters, "xx", &(&t_ad), &(&t_topleft_string));
    
    if (t_success)
        t_success = sscanf(OXTStringGetCString(*t_topleft_string), "%u,%u", &t_topleft.x, &t_topleft.y) == 2;
    
	if (t_success)
		OXTAdSetTopLeftOfAd(ctxt, *t_ad, t_topleft);
    
    if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleAds(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();

    OXTAutoStringRef t_ads;
    OXTAdGetAds(ctxt, &t_ads);

    if (!ctxt . HasError())
    {
        ctxt . SetTheResultToValue(*t_ads);
		return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
	return ES_ERROR;
}

//////////////////////////////////////////////////////////////////////////////////////


Exec_stat OXTHandleShowEvent(void *context, OXTParameter *p_parameters)
{
    OXTAutoStringRef t_id;
    bool t_success;
    t_success = true;
    
    // Handle parameters.
    
    if (t_success)
    {
        t_success = OXTParseParameters(p_parameters, "x", &(&t_id));
    }
    
    OXTExecContext ctxt(nil, nil, nil);
    
    // Call the Exec implementation
    if (t_success)
        OXTCalendarExecShowEvent(ctxt, *t_id);
    
    // Set return value
    if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleUpdateEvent(void *context, OXTParameter *p_parameters)
{
    OXTAutoStringRef t_id;
    bool t_success;
    t_success = true;

    // Handle parameters.    
    if (t_success)
    {
        t_success = OXTParseParameters(p_parameters, "x", &(&t_id));
    }
    
    OXTExecContext ctxt(nil, nil, nil);
    
    // Call the Exec implementation
    if (t_success)
        OXTCalendarExecUpdateEvent(ctxt, *t_id);
    
    // Set return value
    if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleCreateEvent(void *context, OXTParameter *p_parameters)
{
    OXTAutoStringRef t_id;
    
    OXTExecContext ctxt(nil, nil, nil);

    // Call the Exec implementation
    OXTCalendarExecCreateEvent(ctxt);
    // Set return value
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleGetEventData(void *context, OXTParameter *p_parameters)
{
    OXTAutoStringRef t_id;
    bool t_success;
    t_success = true;
    
    // Handle parameters.
    if (t_success)
        t_success = OXTParseParameters(p_parameters, "x", &(&t_id));
    
    OXTExecContext ctxt(nil, nil, nil);
    
    // Call the Exec implementation
    OXTAutoArrayRef t_data;
    if (t_success)
    {
        OXTCalendarGetEventData(ctxt, *t_id, &t_data);
    }    
    
    if (!ctxt . HasError())
    {
        ctxt.SetTheResultToValue(*t_data);
		return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
	return ES_ERROR;
}

Exec_stat OXTHandleRemoveEvent(void *context, OXTParameter *p_parameters)
{
    OXTAutoStringRef t_id;
    bool t_reocurring = false;
    bool t_success = true;
    // Handle parameters.
    t_success = OXTParseParameters(p_parameters, "x", &(&t_id));
    
    if (t_success)
    {
        t_success = OXTParseParameters(p_parameters, "b", &t_reocurring);
    }
    
    OXTExecContext ctxt(nil, nil, nil);
    ctxt.SetTheResultToEmpty();
    // Call the Exec implementation
//    OXTCalendarExecRemoveEvent(ctxt, t_reocurring, &t_id);
    // Set return value
    if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleAddEvent(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    bool t_success;
    
    // Handle parameters. We are doing that in a dedicated call
    OXTAutoArrayRef t_array;
    
    t_success = OXTParseParameters(p_parameters, "a", &(&t_array));
    
    if (t_success)
        OXTCalendarExecAddEvent(ctxt, *t_array);
    
    // Set return value
    if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleGetCalendarsEvent(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    ctxt.SetTheResultToEmpty();
    
    // Call the Exec implementation
    OXTCalendarGetCalendars(ctxt);
    
    // Set return value
    if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleFindEvent(void *context, OXTParameter *p_parameters)
{
    OXTDateTime t_start_date;
    OXTDateTime t_end_date;
    bool t_success = true;

    OXTExecContext ctxt(nil, nil, nil);
    // Handle parameters.
    if (p_parameters)
    {
        OXTAutoValueRef t_value;

        if (p_parameters->eval_argument(ctxt, &t_value)
                && !OXTValueIsEmpty(*t_value))
        {
			t_success = OXTD_convert_to_datetime(ctxt, *t_value, CF_UNDEFINED, CF_UNDEFINED, t_start_date);
        }
        p_parameters = p_parameters->getnext();
    }
    if (t_success && p_parameters != nil)
    {
        OXTAutoValueRef t_value;

        if (p_parameters->eval_argument(ctxt, &t_value)
                && !OXTValueIsEmpty(*t_value))
        {
			t_success = OXTD_convert_to_datetime(ctxt, *t_value, CF_UNDEFINED, CF_UNDEFINED, t_end_date);
        }
    }

    ctxt.SetTheResultToEmpty();
    // Call the Exec implementation
//    OXTCalendarExecFindEvent(ctxt, t_start_date, t_end_date);
    // Set return value
    if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

////////////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTHandleCreateLocalNotification (void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    bool t_success = true;
    OXTAutoStringRef t_notification_body;
    OXTAutoStringRef t_notification_action;
    OXTAutoStringRef t_notification_user_info;
    OXTDateTime t_date;
    bool t_play_sound_vibrate = true;
    int32_t t_badge_value = 0;
    
    ctxt.SetTheResultToEmpty();
    
    if (t_success && p_parameters != nil)
		t_success = OXTParseParameters (p_parameters, "xxx", &(&t_notification_body), &(&t_notification_action), &(&t_notification_user_info));
	if (t_success && p_parameters != nil)
    {
        OXTAutoValueRef t_value;
        if (p_parameters->eval_argument(ctxt, &t_value)
                && !OXTValueIsEmpty(*t_value))
        {
            t_success = OXTD_convert_to_datetime(ctxt, *t_value, CF_UNDEFINED, CF_UNDEFINED, t_date);
        }
        p_parameters = p_parameters->getnext();
    }
    if (t_success && p_parameters != nil)
		t_success = OXTParseParameters(p_parameters, "b", &t_play_sound_vibrate);
    if (t_success && p_parameters != nil)
		t_success = OXTParseParameters(p_parameters, "u", &t_badge_value);
    
	OXTNotificationExecCreateLocalNotification (ctxt, *t_notification_body, *t_notification_action, *t_notification_user_info, t_date, t_play_sound_vibrate, t_badge_value);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleGetRegisteredNotifications(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    ctxt.SetTheResultToEmpty();
    
    OXTNotificationGetRegisteredNotifications(ctxt);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleGetNotificationDetails(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    bool t_success = true;
    
    int32_t t_id = -1;
    OXTAutoArrayRef t_details;
    
    if (t_success)
        t_success = OXTParseParameters(p_parameters, "i", &t_id);
    
    if (t_success)
    {
        OXTNotificationGetDetails(ctxt, t_id, &t_details);
        if (!ctxt.HasError() && *t_details != nil)
        {
			ctxt . SetTheResultToValue(*t_details);
            return ES_NORMAL;
        }
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}

Exec_stat OXTHandleCancelLocalNotification(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    int32_t t_cancel_this;
    bool t_success;
    
    ctxt.SetTheResultToEmpty();
    if (p_parameters != nil)
    {
		t_success = OXTParseParameters (p_parameters, "i", &t_cancel_this);
    
        if (t_success)
            OXTNotificationExecCancelLocalNotification (ctxt, t_cancel_this);
    }
    else
        t_success = false;
    
    
    if (t_success && ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleCancelAllLocalNotifications (void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    ctxt.SetTheResultToEmpty();
    
    OXTNotificationExecCancelAllLocalNotifications(ctxt);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleGetNotificationBadgeValue (void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    ctxt.SetTheResultToEmpty();
    OXTNotificationGetNotificationBadgeValue (ctxt);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleSetNotificationBadgeValue (void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    uint32_t t_badge_value;
    bool t_success = true;
    
    ctxt.SetTheResultToEmpty();
    
    if (t_success && p_parameters != nil)
		t_success = OXTParseParameters (p_parameters, "i", &t_badge_value);
    
    if (t_success)
        OXTNotificationSetNotificationBadgeValue (ctxt, t_badge_value);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}


////////////////

static OXTBusyIndicatorType OXTBusyIndicatorTypeFromString(OXTStringRef p_string)
{
    if (OXTStringIsEqualToCString(p_string, "in line", kOXTCompareCaseless))
        return kOXTBusyIndicatorInLine;
    else if (OXTStringIsEqualToCString(p_string, "square", kOXTCompareCaseless))
        return kOXTBusyIndicatorSquare;
    else if (OXTStringIsEqualToCString(p_string, "keyboard", kOXTCompareCaseless))
        return kOXTBusyIndicatorKeyboard;
    
    return kOXTBusyIndicatorSquare;
}

// MM-2013-02-04: [[ Bug 10642 ]] Added new optional opacity parameter to busy indicator.
Exec_stat OXTHandleStartBusyIndicator(void *p_context, OXTParameter *p_parameters)
{
    
    bool t_success = true;
    OXTAutoStringRef t_indicator_string;
    OXTAutoStringRef t_label;    

    if (t_success && p_parameters)
        t_success = OXTParseParameters(p_parameters, "x", &(&t_indicator_string));
                                      
    if (t_success && p_parameters)
        t_success = OXTParseParameters(p_parameters, "x", &(&t_label));
    
    // PM-2014-11-21: [[ Bug 14068 ]] Nil check to prevent a crash
    if (t_success && p_parameters)
        t_success = OXTBusyIndicatorTypeFromString(*t_indicator_string);
    
    int32_t t_opacity = -1;
    if (t_success && p_parameters)
    {
        t_success = OXTParseParameters(p_parameters, "i", &t_opacity);
        if (t_opacity < 0 || t_opacity > 100)
            t_opacity = -1;
    }
    
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
    OXTBusyIndicatorExecStartBusyIndicator(ctxt, kOXTBusyIndicatorSquare, *t_label, t_opacity);
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;    
}

Exec_stat OXTHandleStopBusyIndicator(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	OXTBusyIndicatorExecStopBusyIndicator(ctxt);
    
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

///////////////

static OXTActivityIndicatorType OXTActivityIndicatorTypeFromString(OXTStringRef p_string)
{
    if (OXTStringIsEqualToCString(p_string, "white", kOXTCompareCaseless))
        return kOXTActivityIndicatorWhite;
    else if (OXTStringIsEqualToCString(p_string, "large white", kOXTCompareCaseless))
        return kOXTActivityIndicatorWhiteLarge;
    else if (OXTStringIsEqualToCString(p_string, "gray", kOXTCompareCaseless))
        return kOXTActivityIndicatorGray;
    
    return kOXTActivityIndicatorWhite;
}

Exec_stat OXTHandleStartActivityIndicator(void *p_context, OXTParameter *p_parameters)
{
    OXTAutoStringRef t_style_string;
    OXTActivityIndicatorType t_style;
    t_style = kOXTActivityIndicatorWhite;
    
    bool t_success = true;
    
    t_success = OXTParseParameters(p_parameters, "x", &(&t_style_string));
    
    if (t_success)
    {
        if (OXTStringIsEqualToCString(*t_style_string, "whitelarge", kOXTCompareCaseless))
            t_style = OXTActivityIndicatorTypeFromString(OXTSTR("large white"));
        else
            t_style = OXTActivityIndicatorTypeFromString(*t_style_string);
    }
    
    integer_t* t_location_x_ptr = nil;
    integer_t* t_location_y_ptr = nil;
    integer_t t_location_x;
    integer_t t_location_y;
    
    if (OXTParseParameters(p_parameters, "i", &t_location_x))
    {
        t_location_x_ptr = &t_location_x;
    }

    if (OXTParseParameters(p_parameters, "i", &t_location_y))
    {
        t_location_y_ptr = &t_location_y;
    }
        
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
    if (t_success)
        OXTBusyIndicatorExecStartActivityIndicator(ctxt, t_style, t_location_x_ptr, t_location_y_ptr);
    
	if (t_success && !ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleStopActivityIndicator(void *p_context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
	ctxt . SetTheResultToEmpty();
    
    OXTBusyIndicatorExecStopActivityIndicator(ctxt);
    
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

////////////////


static OXTSoundAudioCategory OXTSoundAudioCategoryFromString(OXTStringRef p_string)
{
    if (OXTStringIsEqualToCString(p_string, "ambient", kOXTCompareCaseless))
        return kOXTSoundAudioCategoryAmbient;
    else if (OXTStringIsEqualToCString(p_string, "solo ambient", kOXTCompareCaseless))
        return kOXTSoundAudioCategorySoloAmbient;
    else if (OXTStringIsEqualToCString(p_string, "playback", kOXTCompareCaseless))
        return kOXTSoundAudioCategoryPlayback;
    else if (OXTStringIsEqualToCString(p_string, "record", kOXTCompareCaseless))
        return kOXTSoundAudioCategoryRecord;
    else if (OXTStringIsEqualToCString(p_string, "play and record", kOXTCompareCaseless))
        return kOXTSoundAudioCategoryPlayAndRecord;
    else if (OXTStringIsEqualToCString(p_string, "audio processing", kOXTCompareCaseless))
        return kOXTSoundAudioCategoryAudioProcessing;
    
    return kOXTSoundAudioCategoryUnknown;
}

static bool OXTSoundChannelStatusTypeToString(OXTSoundChannelStatus p_status, OXTStringRef& r_string)
{
    switch(p_status)
    {
        case kOXTSoundChannelStatusPaused:
            return OXTStringCreateWithCString("paused", r_string);
        case kOXTSoundChannelStatusStopped:
            return OXTStringCreateWithCString("stopped", r_string);
        case kOXTSoundChannelStatusPlaying:
            return OXTStringCreateWithCString("playing", r_string);
        default:
            return false;
    }
}

static OXTSoundChannelPlayType OXTSoundChannelPlayTypeFromString(OXTStringRef p_string)
{
    if (OXTStringIsEqualToCString(p_string, "next", kOXTCompareCaseless))
        return kOXTSoundChannelPlayNext;
    else if (OXTStringIsEqualToCString(p_string, "looping", kOXTCompareCaseless))
        return kOXTSoundChannelPlayLooping;
    else
        return kOXTSoundChannelPlayNow;
}

Exec_stat OXTHandlePlaySoundOnChannel(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_sound;
    OXTAutoStringRef t_channel;
    OXTAutoStringRef t_type;
	
    if (t_success)
		t_success = OXTParseParameters(p_parameters, "xxx", &(&t_sound), &(&t_channel), &(&t_type));
	
    OXTSoundChannelPlayType t_play_type;
	if (t_success)
        t_play_type = OXTSoundChannelPlayTypeFromString(*t_type);
    
    if(t_success)
		OXTSoundExecPlaySoundOnChannel(ctxt, *t_channel, *t_sound, (integer_t)t_play_type);
    
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandlePausePlayingOnChannel(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_channel;
	
    if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_channel));
	
	if (t_success)
		OXTSoundExecPausePlayingOnChannel(ctxt, *t_channel);
	
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleResumePlayingOnChannel(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	bool t_success;
	t_success = true;
    
	OXTAutoStringRef t_channel;
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_channel));
	
	if (t_success)
		OXTSoundExecResumePlayingOnChannel(ctxt, *t_channel);
    
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleStopPlayingOnChannel(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_channel;
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_channel));
	
	if (t_success)
		OXTSoundExecStopPlayingOnChannel(ctxt, *t_channel);
	
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleDeleteSoundChannel(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_channel;
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_channel));
	
	if (t_success)
		OXTSoundExecDeleteSoundChannel(ctxt, *t_channel);
	
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleSetSoundChannelVolume(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	bool t_success;
	t_success = true;
	
	int32_t t_volume;
	OXTAutoStringRef t_channel;

    if (t_success)
		t_success = OXTParseParameters(p_parameters, "xu", &(&t_channel), &t_volume);
	
	if (t_success)
		OXTSoundSetVolumeOfChannel(ctxt, *t_channel, t_volume);
	    
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleSoundChannelVolume(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_channel;
	
    if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_channel));
	
	int32_t t_volume;
	if (t_success)
        OXTSoundGetVolumeOfChannel(ctxt, *t_channel, t_volume);
		
	if (!ctxt . HasError())
    {
        ctxt.SetTheResultToNumber(t_volume);
		return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
	return ES_ERROR;
}

Exec_stat OXTHandleSoundChannelStatus(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_channel;
	
    if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_channel));
	
	intenum_t t_status;
	if (t_success)
		OXTSoundGetStatusOfChannel(ctxt, *t_channel, t_status);
	
	if (t_success && t_status >= 0 && !ctxt.HasError())
	{
        OXTAutoStringRef t_status_string;
        if (OXTSoundChannelStatusTypeToString((OXTSoundChannelStatus)t_status, &t_status_string))
        {
            ctxt.SetTheResultToValue(*t_status_string);
            return ES_NORMAL;
        }
    }
    
    ctxt.SetTheResultToEmpty();
	return ES_ERROR;
}

Exec_stat OXTHandleSoundOnChannel(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_channel;
	
    if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_channel));
	
    OXTAutoStringRef t_sound;
	if (t_success)
		OXTSoundGetSoundOfChannel(ctxt, *t_channel, &t_sound);
	
    
    if (t_success &&
        !ctxt . HasError() &&
        *t_sound != nil)
    {
        ctxt . SetTheResultToValue(*t_sound);
        return ES_NORMAL;
    }
    
	return ES_ERROR;
}

Exec_stat OXTHandleNextSoundOnChannel(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_channel;
    
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_channel));
	
    OXTAutoStringRef t_sound;
	if (t_success)
		OXTSoundGetNextSoundOfChannel(ctxt, *t_channel, &t_sound);
	
    
    if (t_success &&
        !ctxt . HasError() &&
        *t_sound != nil)
    {
        ctxt . SetTheResultToValue(*t_sound);
		return ES_NORMAL;
    }
    
    return ES_ERROR;
}

Exec_stat OXTHandleSoundChannels(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
    bool t_success;
	t_success = true;
    
    OXTAutoStringRef t_channels;
	if (t_success)
		OXTSoundGetSoundChannels(ctxt, &t_channels);
    
    if (!ctxt . HasError())
    {
        ctxt . SetTheResultToValue(*t_channels);
		return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
	return ES_ERROR;
}

// MM-2012-09-07: Added support for setting the category of the current audio session (how mute button is handled etc.
Exec_stat OXTHandleSetAudioCategory(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
	ctxt . SetTheResultToEmpty();
    
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_category_string;
	
    if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_category_string));
    
    OXTSoundAudioCategory t_category;
    t_category = kOXTSoundAudioCategoryUnknown;
    if (t_success)
    {
        t_category = OXTSoundAudioCategoryFromString(*t_category_string);
    }
    
    if (t_success)
        OXTSoundSetAudioCategory(ctxt, t_category);
        
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

/////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTHandleGetDeviceToken (void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_token;
    
    OXTMiscGetDeviceToken(ctxt, &t_token);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(*t_token);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}

Exec_stat OXTHandleGetLaunchUrl (void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_url;
    
    OXTMiscGetLaunchUrl (ctxt, &t_url);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(*t_url);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}

Exec_stat OXTHandleGetLaunchData(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);
	
	OXTAutoArrayRef t_data;
	
	OXTMiscGetLaunchData(ctxt, &t_data);
	
	if (!ctxt.HasError())
	{
		ctxt.SetTheResultToValue(*t_data);
		return ES_NORMAL;
	}
	
	ctxt.SetTheResultToEmpty();
	return ES_ERROR;
}

Exec_stat OXTHandleBeep(void *p_context, OXTParameter *p_parameters)
{
    int32_t t_number_of_times;
    int32_t* t_number_of_times_ptr = nil;
    
    OXTExecContext ctxt(nil, nil, nil);
    
    if (!OXTParseParameters(p_parameters, "i", &t_number_of_times))
        t_number_of_times_ptr = &t_number_of_times;
    
    OXTMiscExecBeep(ctxt, t_number_of_times_ptr);
    
    if (!ctxt.HasError())
        return ES_NORMAL;

    return ES_ERROR;
}

Exec_stat OXTHandleVibrate(void *p_context, OXTParameter *p_parameters)
{
    int32_t t_number_of_times;
    int32_t* t_number_of_times_ptr = nil;
    
    OXTExecContext ctxt(nil, nil, nil);
    
    if (OXTParseParameters(p_parameters, "i", &t_number_of_times))
        t_number_of_times_ptr = &t_number_of_times;
    
    OXTMiscExecVibrate(ctxt, t_number_of_times_ptr);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleDeviceModel(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_device_model;
    OXTMiscGetDeviceModel(ctxt, &t_device_model);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(*t_device_model);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}

Exec_stat OXTHandleDeviceResolution(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_resolution;
    OXTMiscGetDeviceResolution(ctxt, &t_resolution);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(*t_resolution);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}

Exec_stat OXTHandleUseDeviceResolution(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    bool t_use_device_res;
    bool t_use_control_device_res;
    bool t_success;
    
    t_success = OXTParseParameters(p_parameters, "bb", &t_use_device_res, &t_use_control_device_res);
    
    if (t_success)
        OXTMiscSetUseDeviceResolution(ctxt, t_use_device_res, t_use_control_device_res);
    
    if (t_success && !ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleDeviceScale(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    real64_t t_resolution;
    
    OXTMiscGetDeviceScale(ctxt, t_resolution);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToNumber(t_resolution);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}

Exec_stat OXTHandlePixelDensity(void* context, OXTParameter* p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    real64_t t_density;
    
    OXTMiscGetPixelDensity(ctxt, t_density);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToNumber(t_density);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}

// SN-2014-10-15: [[ Merge-6.7.0-rc-3 ]]
static Exec_stat OXTHandleLocationAuthorizationStatus(void *context, OXTParameter *p_parameters)
{
    OXTAutoStringRef t_status;
    OXTExecContext ctxt(nil, nil,nil);

    OXTSensorGetLocationAuthorizationStatus(ctxt, &t_status);

    if (!ctxt . HasError())
    {
        ctxt . SetTheResultToValue(*t_status);
        return ES_NORMAL;
    }

    ctxt . SetTheResultToEmpty();
    return ES_ERROR;
}

static Exec_stat OXTHandleTrackingAuthorizationStatus(void *context, OXTParameter *p_parameters)
{
    OXTAutoStringRef t_status;
    OXTExecContext ctxt(nil, nil,nil);
    
    OXTMiscGetTrackingAuthorizationStatus(ctxt, &t_status);
    
    if (!ctxt . HasError())
    {
        ctxt . SetTheResultToValue(*t_status);
        return ES_NORMAL;
    }
    
    ctxt . SetTheResultToEmpty();
    return ES_ERROR;
}


static OXTMiscStatusBarStyle OXTMiscStatusBarStyleFromString(OXTStringRef p_string)
{
    if (OXTStringIsEqualToCString(p_string, "translucent", kOXTCompareCaseless))
        return kOXTMiscStatusBarStyleTranslucent;
    else if (OXTStringIsEqualToCString(p_string, "opaque", kOXTCompareCaseless))
        return kOXTMiscStatusBarStyleOpaque;
    else
        return kOXTMiscStatusBarStyleDefault;
}

Exec_stat OXTHandleSetStatusBarStyle(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);
	
    OXTAutoStringRef t_status_bar_style_string;
    OXTMiscStatusBarStyle t_status_bar_style;
    bool t_success;
    
    t_success = OXTParseParameters(p_parameters, "x", &(&t_status_bar_style_string));
    
    if (t_success)
    {
        t_status_bar_style = OXTMiscStatusBarStyleFromString(*t_status_bar_style_string);
        OXTMiscSetStatusBarStyle(ctxt, t_status_bar_style);
    }
	
	if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleShowStatusBar(void* context, OXTParameter* p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    bool t_success = true;
        
    if(t_success)
        OXTMiscExecShowStatusBar(ctxt);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleHideStatusBar(void* context, OXTParameter* p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    bool t_success = true;
    
    if(t_success)
        OXTMiscExecHideStatusBar(ctxt);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

static OXTInterfaceKeyboardType OXTInterfaceKeyboardTypeFromString(OXTStringRef p_string)
{
    if (OXTStringIsEqualToCString(p_string, "alphabet", kOXTCompareCaseless))
        return kOXTInterfaceKeyboardTypeAlphabet;
    else if (OXTStringIsEqualToCString(p_string, "numeric", kOXTCompareCaseless))
        return kOXTInterfaceKeyboardTypeNumeric;
    else if (OXTStringIsEqualToCString(p_string, "decimal", kOXTCompareCaseless))
        return kOXTInterfaceKeyboardTypeDecimal;
    else if (OXTStringIsEqualToCString(p_string, "number", kOXTCompareCaseless))
        return kOXTInterfaceKeyboardTypeNumber;
    else if (OXTStringIsEqualToCString(p_string, "phone", kOXTCompareCaseless))
        return kOXTInterfaceKeyboardTypePhone;
    else if (OXTStringIsEqualToCString(p_string, "email", kOXTCompareCaseless))
        return kOXTInterfaceKeyboardTypeEmail;
    else if (OXTStringIsEqualToCString(p_string, "url", kOXTCompareCaseless))
        return kOXTInterfaceKeyboardTypeUrl;
    else if (OXTStringIsEqualToCString(p_string, "contact", kOXTCompareCaseless))
        return kOXTInterfaceKeyboardTypeContact;
    else // default
        return kOXTInterfaceKeyboardTypeDefault;
}

Exec_stat OXTHandleSetKeyboardType (void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_keyboard_type_string;
    
    // Without a type there is nothing to set (there was no string to read then)
    if (OXTParseParameters(p_parameters, "x", &(&t_keyboard_type_string)))
        OXTMiscSetKeyboardType(ctxt, OXTInterfaceKeyboardTypeFromString(*t_keyboard_type_string));
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    return ES_ERROR;
}

static OXTInterfaceReturnKeyType OXTInterfaceReturnKeyTypeTypeFromString(OXTStringRef p_string)
{
    if (OXTStringIsEqualToCString(p_string, "go", kOXTCompareCaseless))
        return kOXTInterfaceReturnKeyTypeGo;
    else if (OXTStringIsEqualToCString(p_string, "google", kOXTCompareCaseless))
        return kOXTInterfaceReturnKeyTypeGoogle;
    else if (OXTStringIsEqualToCString(p_string, "join", kOXTCompareCaseless))
        return kOXTInterfaceReturnKeyTypeJoin;
    else if (OXTStringIsEqualToCString(p_string, "next", kOXTCompareCaseless))
        return kOXTInterfaceReturnKeyTypeNext;
    else if (OXTStringIsEqualToCString(p_string, "route", kOXTCompareCaseless))
        return kOXTInterfaceReturnKeyTypeRoute;
    else if (OXTStringIsEqualToCString(p_string, "search", kOXTCompareCaseless))
        return kOXTInterfaceReturnKeyTypeSearch;
    else if (OXTStringIsEqualToCString(p_string, "send", kOXTCompareCaseless))
        return kOXTInterfaceReturnKeyTypeSend;
    else if (OXTStringIsEqualToCString(p_string, "yahoo", kOXTCompareCaseless))
        return kOXTInterfaceReturnKeyTypeYahoo;
    else if (OXTStringIsEqualToCString(p_string, "done", kOXTCompareCaseless))
        return kOXTInterfaceReturnKeyTypeDone;
    else if (OXTStringIsEqualToCString(p_string, "emergency call", kOXTCompareCaseless))
        return kOXTInterfaceReturnKeyTypeEmergencyCall;
    else // default
        return kOXTInterfaceReturnKeyTypeDefault;
}

Exec_stat OXTHandleSetKeyboardReturnKey (void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_keyboard_return_key_string;
    OXTInterfaceReturnKeyType t_keyboard_return_key;
    bool t_success;
    
    t_success = OXTParseParameters(p_parameters, "x", &(&t_keyboard_return_key_string));
    
    if (t_success)
    {
        t_keyboard_return_key = OXTInterfaceReturnKeyTypeTypeFromString(*t_keyboard_return_key_string);
        OXTMiscSetKeyboardReturnKey(ctxt, t_keyboard_return_key);
    }
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

static const char *s_keyboard_display_names[] =
{
    "over", "pan", nil
};


Exec_stat OXTHandleSetKeyboardDisplay(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    ctxt.SetTheResultToEmpty();
    
    OXTAutoStringRef t_mode_string;
    if (!OXTParseParameters(p_parameters, "x", &(&t_mode_string)))
    {
        return ES_ERROR;
    }
    
    intenum_t t_mode = 0;
    for (uint32_t i = 0; s_keyboard_display_names[i] != nil; i++)
    {
        if (OXTStringIsEqualToCString(*t_mode_string, s_keyboard_display_names[i], kOXTCompareCaseless))
        {
            t_mode = i;
            break;
        }
    }
    
    OXTMiscExecSetKeyboardDisplay(ctxt, t_mode);
    
    if (!ctxt.HasError())
    {
        return ES_NORMAL;
    }
    
    return ES_ERROR;
}

Exec_stat OXTHandleGetKeyboardDisplay(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    ctxt.SetTheResultToEmpty();
    
    intenum_t t_mode;
    OXTMiscExecGetKeyboardDisplay(ctxt, t_mode);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToStaticCString(s_keyboard_display_names[t_mode]);
        return ES_NORMAL;
    }
    
    return ES_ERROR;
}

Exec_stat OXTHandlePreferredLanguages(void *context, OXTParameter* p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    OXTAutoStringRef t_preferred_languages;
    
    OXTMiscGetPreferredLanguages(ctxt, &t_preferred_languages);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(*t_preferred_languages);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
	return ES_ERROR;
}

Exec_stat OXTHandleCurrentLocale(void *context, OXTParameter* p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_current_locale;
    
    OXTMiscGetCurrentLocale(ctxt, &t_current_locale);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(*t_current_locale);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}

Exec_stat OXTHandleClearTouches(void* context, OXTParameter* p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTMiscExecClearTouches(ctxt);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleSystemIdentifier(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_identifier;
    
    OXTMiscGetSystemIdentifier(ctxt, &t_identifier);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(*t_identifier);
        return ES_NORMAL;
    }

    ctxt.SetTheResultToEmpty();
	return ES_ERROR;
}

Exec_stat OXTHandleApplicationIdentifier(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_identifier;
    
    OXTMiscGetApplicationIdentifier(ctxt, &t_identifier);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(*t_identifier);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
	return ES_ERROR;
}

Exec_stat OXTHandleSetReachabilityTarget(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_hostname;
	
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_hostname));
	
	if (t_success)
		OXTMiscSetReachabilityTarget(ctxt, *t_hostname);
	
	return !ctxt.HasError() ? ES_NORMAL : ES_ERROR;
}

Exec_stat OXTHandleReachabilityTarget(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_hostname;
    
    OXTMiscGetReachabilityTarget(ctxt, &t_hostname);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(*t_hostname);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}

Exec_stat OXTHandleExportImageToAlbum(void *context, OXTParameter *p_parameters)
{
    OXTAutoStringRef r_save_result;
    OXTAutoStringRef t_file_name;
    
	OXTAutoStringRef t_data_or_id;
    bool t_success = true;
	OXTLog("OXTHandleExportImageToAlbum() called", nil);
    
    OXTExecContext ctxt(nil, nil, nil);
    
    t_success = OXTParseParameters(p_parameters, "x", &(&t_data_or_id));    
    
    OXTLog("%@", *t_data_or_id);
    
    if (t_success)
    {
        if (!OXTParseParameters(p_parameters, "x", &(&t_file_name)))
            t_file_name = kOXTEmptyString;
    
        OXTMiscExecExportImageToAlbum(ctxt, *t_data_or_id, *t_file_name);
    }
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleSetRedrawInterval(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
	bool t_success;
	t_success = true;
	
	int32_t t_interval;
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "i", &t_interval);
	
	if (t_success)
        OXTMiscSetRedrawInterval(ctxt, t_interval);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleSetAnimateAutorotation(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
	bool t_success;
	t_success = true;

	bool t_enabled;
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "b", &t_enabled);
    
    if (t_success)
        OXTMiscSetAnimateAutorotation(ctxt, t_enabled);
    
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}


Exec_stat OXTHandleFileSetDoNotBackup(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);
	
    OXTAutoStringRef t_path;
    
    bool t_success = true;
	bool t_no_backup;
	t_no_backup = true;
    
	if (t_success)
        t_success = OXTParseParameters(p_parameters, "xb", &(&t_path), &t_no_backup);
    
    if (t_success)
        OXTMiscSetDoNotBackupFile(ctxt, *t_path, t_no_backup);
    
    if (!ctxt . HasError())
        return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleFileGetDoNotBackup(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);
    
	OXTAutoStringRef t_path;
    bool t_no_backup;
    bool t_success = true;
    
    if (t_success)
        t_success = OXTParseParameters(p_parameters, "x", &(&t_path));
    
    if (t_success)
        OXTMiscGetDoNotBackupFile(ctxt, *t_path, t_no_backup);
    
	if (!ctxt . HasError())
    {
        if (t_no_backup)
            ctxt.SetTheResultToValue(kOXTTrueString);
        else
            ctxt.SetTheResultToValue(kOXTFalseString);
        
		return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
	return ES_ERROR;
}

Exec_stat OXTHandleFileSetDataProtection(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_filename;
    OXTAutoStringRef t_protection_string;
    
    if (OXTParseParameters(p_parameters, "xx", &(&t_filename), &(&t_protection_string)))
	{
        OXTMiscSetFileDataProtection(ctxt, *t_filename, *t_protection_string);
	}
    
	if (!ctxt . HasError())
		return ES_NORMAL;
	
	return ES_ERROR;
}

Exec_stat OXTHandleFileGetDataProtection(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_path;
    OXTAutoStringRef t_protection_string;
    
    if (OXTParseParameters(p_parameters, "x", &(&t_path)))
        OXTMiscGetFileDataProtection(ctxt, *t_path, &t_protection_string);
    
	if (!ctxt . HasError())
    {
        ctxt.SetTheResultToValue(*t_protection_string);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
	return ES_ERROR;
}

Exec_stat OXTHandleLibUrlDownloadToFile(void *context, OXTParameter *p_parameters)
{
	OXTAutoStringRef t_url, t_filename;
	
	OXTExecContext ctxt(nil, nil, nil);
	
    bool t_success;
    
    t_success = OXTParseParameters(p_parameters, "xx", &(&t_url), &(&t_filename));
    
    if (t_success)
        OXTMiscExecLibUrlDownloadToFile(ctxt, *t_url, *t_filename);
	
    if (!ctxt.HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleBuildInfo(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_value, t_key;
    bool t_success;
    
    t_success = OXTParseParameters(p_parameters, "x", &(&t_key));
    
    if(t_success)
        OXTMiscGetBuildInfo(ctxt, *t_key, &t_value);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(*t_value);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}

/////////////////// Android 6.0 runtime permissions /////////////////////////
Exec_stat OXTHandleRequestPermission(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_permission;
    bool t_success, t_granted;
    
    t_success = OXTParseParameters(p_parameters, "x", &(&t_permission));
    
    bool t_permission_exists;
    OXTMiscExecPermissionExists(ctxt, *t_permission, t_permission_exists);
    
    if (!t_permission_exists)
    {
        ctxt.LegacyThrow(EE_BAD_PERMISSION_NAME);
        t_success = false;
    }
    
    if (t_success)
        OXTMiscExecRequestPermission(ctxt, *t_permission, t_granted);
    
    Exec_stat t_stat;
    if (!ctxt . HasError())
        t_stat = ES_NORMAL;
    else
        t_stat = ES_ERROR;
    
    ctxt.SetTheResultToEmpty();
    return t_stat;
}

Exec_stat OXTHandlePermissionExists(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_permission;
    bool t_success, t_exists;
    
    t_success = OXTParseParameters(p_parameters, "x", &(&t_permission));
    
    if (t_success)
        OXTMiscExecPermissionExists(ctxt, *t_permission, t_exists);
    
    if (!ctxt . HasError())
    {
        if (t_exists)
            ctxt.SetTheResultToValue(kOXTTrueString);
        else
            ctxt.SetTheResultToValue(kOXTFalseString);
        
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}

Exec_stat OXTHandleHasPermission(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_permission;
    bool t_success, t_permission_granted;
    
    t_success = OXTParseParameters(p_parameters, "x", &(&t_permission));
    
    bool t_permission_exists;
    OXTMiscExecPermissionExists(ctxt, *t_permission, t_permission_exists);
    
    if (!t_permission_exists)
    {
        ctxt.LegacyThrow(EE_BAD_PERMISSION_NAME);
        t_success = false;
    }
    
    if (t_success)
        OXTMiscExecHasPermission(ctxt, *t_permission, t_permission_granted);
    
    if (!ctxt . HasError())
    {
        if (t_permission_granted)
            ctxt.SetTheResultToValue(kOXTTrueString);
        else
            ctxt.SetTheResultToValue(kOXTFalseString);
        
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
    return ES_ERROR;
}

//////////////////////////////////////////////////////////////////////////////////////

static OXTMediaType OXTMediaTypeFromString(OXTStringRef p_string)
{
    OXTMediaType t_media_type = kOXTUnknownMediaType;
    
    uindex_t t_pos;
    t_pos = 0;
    while (true)
    {
        while (OXTStringGetNativeCharAtIndex(p_string, t_pos) == ' ' || OXTStringGetNativeCharAtIndex(p_string, t_pos) == ',')
            t_pos += 1;
        if (OXTStringGetLength(p_string) == t_pos)
            break;
    	// HC-2012-02-01: [[ Bug 9983 ]] - This fix is related as the implementation in the new syntax does not produce a result
        
        if (OXTStringSubstringIsEqualTo(p_string, OXTRangeMake(t_pos, 7), OXTSTR("podcasts"), kOXTCompareCaseless))
            t_media_type = t_media_type | kOXTMediaTypePodcasts;
        else if (OXTStringSubstringIsEqualTo(p_string, OXTRangeMake(t_pos, 4), OXTSTR("songs"), kOXTCompareCaseless))
            t_media_type = t_media_type | kOXTMediaTypeSongs;
        else if (OXTStringSubstringIsEqualTo(p_string, OXTRangeMake(t_pos, 9), OXTSTR("audiobooks"), kOXTCompareCaseless))
            t_media_type = t_media_type | kOXTMediaTypeAudiobooks;
        else if (OXTStringSubstringIsEqualTo(p_string, OXTRangeMake(t_pos, 5), OXTSTR("movies"), kOXTCompareCaseless))
            t_media_type = t_media_type | kOXTMediaTypeMovies;
        else if (OXTStringSubstringIsEqualTo(p_string, OXTRangeMake(t_pos, 10), OXTSTR("musicvideos"), kOXTCompareCaseless))
            t_media_type = t_media_type | kOXTMediaTypeMusicVideos;
        else if (OXTStringSubstringIsEqualTo(p_string, OXTRangeMake(t_pos, 2), OXTSTR("tv"), kOXTCompareCaseless))
            t_media_type = t_media_type | kOXTMediaTypeTv;
        else if (OXTStringSubstringIsEqualTo(p_string, OXTRangeMake(t_pos, 12), OXTSTR("videopodcasts"), kOXTCompareCaseless))
            t_media_type = t_media_type | kOXTMediaTypeVideoPodcasts;
        else if (OXTStringSubstringIsEqualTo(p_string, OXTRangeMake(t_pos, 12), OXTSTR("anyAudio"), kOXTCompareCaseless))
            t_media_type = t_media_type | kOXTMediaTypeAnyAudio;
        else if (OXTStringSubstringIsEqualTo(p_string, OXTRangeMake(t_pos, 12), OXTSTR("anyVideo"), kOXTCompareCaseless))
            t_media_type = t_media_type | kOXTMediaTypeAnyVideo;
        while (OXTStringGetNativeCharAtIndex(p_string, t_pos) != ' ' && OXTStringGetNativeCharAtIndex(p_string, t_pos) != ',' && OXTStringGetNativeCharAtIndex(p_string, t_pos) != '\0')
            t_pos += 1;
        
    }
    return t_media_type;
}

//iphonePickMedia [multiple] [, music, podCast, audioBook, anyAudio, movie, tv, videoPodcast, musicVideo, videoITunesU, anyVideo]
Exec_stat OXTHandleIPhonePickMedia(void *context, OXTParameter *p_parameters)
{
	bool t_success, t_allow_multipe_items;
	char *t_option_list;
	OXTMediaType t_media_types;
	
	t_success = true;
	t_allow_multipe_items = false;
	t_media_types = 0;
	
	t_option_list = nil;
	
    OXTExecContext ctxt(nil, nil, nil);
    
	// Get the options list.
	t_success = OXTParseParameters(p_parameters, "s", &t_option_list);
	while (t_success)
	{
		if (OXTCStringEqualCaseless(t_option_list, "true"))
			t_allow_multipe_items = true;
		else if (OXTCStringEqualCaseless(t_option_list, "music"))
			t_media_types |= kOXTMediaTypeSongs;
		else if (OXTCStringEqualCaseless(t_option_list, "podcast"))
			t_media_types += kOXTMediaTypePodcasts;
		else if (OXTCStringEqualCaseless(t_option_list, "audiobook"))
			t_media_types += kOXTMediaTypeAudiobooks;
#ifdef __IPHONE_5_0
		if (OXTOSVersionGetCurrent() >= OXTOSVersionMake(5,0,0))
		{
			if (OXTCStringEqualCaseless(t_option_list, "movie"))
				t_media_types += kOXTMediaTypeMovies;
			else if (OXTCStringEqualCaseless(t_option_list, "tv"))
				t_media_types += kOXTMediaTypeTv;
			else if (OXTCStringEqualCaseless(t_option_list, "videoPodcast"))
				t_media_types += kOXTMediaTypeVideoPodcasts;
			else if (OXTCStringEqualCaseless(t_option_list, "musicVideo"))
				t_media_types += kOXTMediaTypeMusicVideos;
			else if (OXTCStringEqualCaseless(t_option_list, "videoITunesU"))
				t_media_types += kOXTMediaTypeMovies;
		}
#endif
		t_success = OXTParseParameters(p_parameters, "s", &t_option_list);
	}
	if (t_media_types == 0)
	{
		t_media_types = OXTMediaTypeFromString(OXTSTR("podcast, songs, audiobook"));;
#ifdef __IPHONE_5_0
		if (OXTOSVersionGetCurrent() >= OXTOSVersionMake(5,0,0))
			t_media_types += OXTMediaTypeFromString(OXTSTR("movies, tv, videoPodcasts, musicVideos, videoITunesU"));;
#endif
	}
    
	// Call OXTIPhonePickMedia to process the media pick selection.
    OXTPickExecPickMedia(ctxt, (intset_t)t_media_types, t_allow_multipe_items);
	
	return ES_NORMAL;
}

Exec_stat OXTHandlePickMedia(void *context, OXTParameter *p_parameters)
{
	bool t_success;
    t_success = true;
    char *t_option_list;
    OXTMediaType t_media_type;
    t_media_type = kOXTUnknownMediaType;
    
	t_success = OXTParseParameters(p_parameters, "s", &t_option_list);
	while (t_success)
	{
		if ((OXTCStringEqualCaseless(t_option_list, "music")) ||
		    (OXTCStringEqualCaseless(t_option_list, "podCast")) ||
		    (OXTCStringEqualCaseless(t_option_list, "audioBook")) ||
            (OXTCStringEqualCaseless(t_option_list, "anyAudio")))
        {
            t_media_type += kOXTMediaTypeAnyAudio;
        }
		if ((OXTCStringEqualCaseless(t_option_list, "movie")) ||
			(OXTCStringEqualCaseless(t_option_list, "tv")) ||
            (OXTCStringEqualCaseless(t_option_list, "videoPodcast")) ||
            (OXTCStringEqualCaseless(t_option_list, "musicVideo")) ||
            (OXTCStringEqualCaseless(t_option_list, "videoITunesU")) ||
            (OXTCStringEqualCaseless(t_option_list, "anyVideo")))
        {
            t_media_type += kOXTMediaTypeAnyVideo;
		}
		t_success = OXTParseParameters(p_parameters, "s", &t_option_list);
	}
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTPickExecPickMedia(ctxt, (intset_t)t_media_type, false);
    
	return ES_NORMAL;
}

Exec_stat OXTHandlePick(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
	bool t_use_cancel, t_use_done, t_use_picker, t_use_checkmark, t_use_hilite, t_success, t_has_buttons;
	t_success = true;
	t_use_checkmark = false;
	t_use_hilite = true;
	t_use_done = false;
	t_use_cancel = false;
	t_use_picker = false;
    t_has_buttons = false;
	
    
    OXTAutoArray<OXTStringRef> t_option_lists;
    OXTAutoArray<uindex_t> t_indices;
    
    OXTStringRef t_string_param;
   	uint32_t t_initial_index;
    // get the mandatory options list and the initial index
    // HC-30-2011-30 [[ Bug 10036 ]] iPad pick list only returns 0.
	t_success = OXTParseParameters(p_parameters, "x", &t_string_param);
    if (t_success)
    {
        t_success = OXTParseParameters(p_parameters, "u", &t_initial_index);
        if (!t_success)
        {
            // Degrade gracefully, even if the second mandatory parameter is not supplied.
            t_initial_index = 0;
            t_success = true;
        }
        t_option_lists . Push(t_string_param);
        t_indices . Push(t_initial_index);
    }
    
    // get further options lists if they exist
    while (t_success && p_parameters != nil)
    {
    	t_success = OXTParseParameters(p_parameters, "x", &t_string_param);
        if (t_success)
        {
            if (OXTStringIsEqualToCString(t_string_param, "checkmark", kOXTCompareCaseless) ||
                OXTStringIsEqualToCString(t_string_param, "cancel", kOXTCompareCaseless) ||
                OXTStringIsEqualToCString(t_string_param, "done", kOXTCompareCaseless) ||
                OXTStringIsEqualToCString(t_string_param, "cancelDone", kOXTCompareCaseless) ||
                OXTStringIsEqualToCString(t_string_param, "picker", kOXTCompareCaseless))
            {
                t_has_buttons = true;
                break;
            }
            else
            {
                t_success = OXTParseParameters(p_parameters, "u", &t_initial_index);
                if (!t_success)
                {
                    // Degrade gracefully, even if the second mandatory parameter is not supplied.
                    t_initial_index = 0;
                    t_success = true;
                }
                t_option_lists . Push(t_string_param);
                t_indices . Push(t_initial_index);
            }
        }
    }
	
    // PM-2015-09-01: [[ Bug 15816 ]] Process any additional parameters correctly
    while (t_success && t_has_buttons && t_string_param != nil)
    {
        if (OXTStringIsEqualToCString(t_string_param, "checkmark", kOXTCompareCaseless))
            t_use_checkmark = true;
        else if (OXTStringIsEqualToCString(t_string_param, "cancel", kOXTCompareCaseless))
			t_use_cancel = true;
        else if (OXTStringIsEqualToCString(t_string_param, "done", kOXTCompareCaseless))
			t_use_done = true;
        else if (OXTStringIsEqualToCString(t_string_param, "canceldone", kOXTCompareCaseless))
		{
			t_use_cancel = true;
			t_use_done = true;
		}
        else if (OXTStringIsEqualToCString(t_string_param, "picker", kOXTCompareCaseless))
            t_use_picker = true;
        
        OXTValueRelease(t_string_param);
		t_string_param = nil;
		
		if (p_parameters != nil)
			t_success = OXTParseParameters(p_parameters, "x", &t_string_param);
		
    }
    
    ctxt.SetTheResultToEmpty();
    
    // PM-2016-02-19: [[ Bug 16945 ]] Make sure the use of checkmark is taken into account
	t_use_hilite = !t_use_checkmark;

	// call the Exec method to process the pick wheel
    // The function sets the result itself.
	if (t_success && !OXTMessagePathGetTarget())
	{
		ctxt.LegacyThrow(EE_NOTARGET);
		t_success = false;
	}
	if (t_success)
		OXTPickExecPickOptionByIndex(ctxt, kOXTChunkTypeLine, t_option_lists . Ptr(), t_option_lists . Size(), t_indices . Ptr(), t_indices . Size(), t_use_hilite, t_use_picker, t_use_cancel, t_use_done, OXTMessagePathGetTarget() -> getrect());
    
    // Free memory
    for (uindex_t i = 0; i < t_option_lists . Size(); i++)
        OXTValueRelease(t_option_lists[i]);
    
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

// MM-2012-11-02: Temporarily refactored mobilePickDate to use the old syntax (rather than three separate pick date, pick time, pick date and time).
Exec_stat OXTHandlePickDate(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
	bool t_success;
	t_success = true;
	
    char *t_type;
    t_type = nil;
    
    if (t_success && p_parameters != nil)
  		t_success = OXTParseParameters(p_parameters, "s", &t_type);
    
    OXTAutoStringRef t_current, t_start, t_end;
    
	if (t_success && p_parameters != nil)
    {
        OXTAutoValueRef t_value;
        p_parameters->eval_argument(ctxt, &t_value);
        t_success = ctxt . ConvertToString(*t_value, &t_current);
        p_parameters = p_parameters->getnext();
    }
	
	if (t_success && p_parameters != nil)
    {
        OXTAutoValueRef t_value;
        p_parameters->eval_argument(ctxt, &t_value);
        t_success = ctxt . ConvertToString(*t_value, &t_start);
        p_parameters = p_parameters->getnext();
    }
	
	if (t_success && p_parameters != nil)
    {
        OXTAutoValueRef t_value;
        p_parameters->eval_argument(ctxt, &t_value);
        t_success = ctxt . ConvertToString(*t_value, &t_end);
        p_parameters = p_parameters->getnext();
    }
	
    int32_t t_step;
    int32_t *t_step_ptr = nil;
    if (t_success && p_parameters != nil)
        if (OXTParseParameters(p_parameters, "i", &t_step))
            t_step_ptr = &t_step;
    
    OXTPickButtonType t_button_type = kOXTPickButtonNone;
    if (t_success && p_parameters != nil)
    {
        char *t_button;
        t_button = nil;
		t_success = OXTParseParameters(p_parameters, "s", &t_button);
        if (t_success)
        {
            if (OXTCStringEqualCaseless("cancel", t_button))
                t_button_type = kOXTPickButtonCancel;
            else if (OXTCStringEqualCaseless("done", t_button))
                t_button_type = kOXTPickButtonDone;
            else if (OXTCStringEqualCaseless("canceldone", t_button))
                t_button_type = kOXTPickButtonCancelAndDone;
        }
        OXTCStringFree(t_button);
    }
    if (t_success && !OXTMessagePathGetTarget())
    {
        ctxt.LegacyThrow(EE_NOTARGET);
        t_success = false;
    }
    if (t_success)
    {
        // MM-2012-03-15: [[ Bug ]] Make sure we handle no type being passed.
        if (t_type == nil)
            OXTPickExecPickDate(ctxt, *t_current, *t_start, *t_end, (intenum_t)t_button_type, OXTMessagePathGetTarget() -> getrect());
        else if (OXTCStringEqualCaseless("time", t_type))
            OXTPickExecPickTime(ctxt, *t_current, *t_start, *t_end, t_step_ptr, (intenum_t)t_button_type, OXTMessagePathGetTarget() -> getrect());
        else if (OXTCStringEqualCaseless("datetime", t_type))
            OXTPickExecPickDateAndTime(ctxt, *t_current, *t_start, *t_end, t_step_ptr, (intenum_t)t_button_type, OXTMessagePathGetTarget() -> getrect());
        else
            OXTPickExecPickDate(ctxt, *t_current, *t_start, *t_end, (intenum_t)t_button_type, OXTMessagePathGetTarget() -> getrect());
    }
    
    OXTCStringFree(t_type);
    
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandlePickTime(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
	bool t_success, t_use_done, t_use_cancel;
	t_success = true;
	t_use_done = false;
	t_use_cancel = false;
	
    OXTAutoStringRef t_current, t_start, t_end;
    
	if (t_success && p_parameters != nil)
    {
        OXTAutoValueRef t_value;
        p_parameters->eval_argument(ctxt, &t_value);
        t_success = ctxt . ConvertToString(*t_value, &t_current);
        p_parameters = p_parameters->getnext();
    }
	
	if (t_success && p_parameters != nil)
    {
        OXTAutoValueRef t_value;
        p_parameters->eval_argument(ctxt, &t_value);
        t_success = ctxt . ConvertToString(*t_value, &t_start);
        p_parameters = p_parameters->getnext();
    }
	
	if (t_success && p_parameters != nil)
    {
        OXTAutoValueRef t_value;
        p_parameters->eval_argument(ctxt, &t_value);
        t_success = ctxt . ConvertToString(*t_value, &t_end);
        p_parameters = p_parameters->getnext();
    }
	
    int32_t t_step;
    int32_t *t_step_ptr = nil;
    if (t_success && p_parameters != nil)
        if (OXTParseParameters(p_parameters, "i", &t_step))
            t_step_ptr = &t_step;
    
	if (t_success && p_parameters != nil)
		t_success = OXTParseParameters(p_parameters, "b", &t_use_cancel);
	
	if (t_success && p_parameters != nil)
		t_success = OXTParseParameters(p_parameters, "b", &t_use_done);
    
    OXTPickButtonType t_button_type = kOXTPickButtonNone;
    if (t_success)
    {
        if (t_use_cancel)
        {
            if (t_use_done)
                t_button_type = kOXTPickButtonCancelAndDone;
            else
                t_button_type = kOXTPickButtonCancel;
        }
        else if (t_use_done)
            t_button_type = kOXTPickButtonDone;           
    }

    ctxt.SetTheResultToEmpty();

    if (!OXTMessagePathGetTarget())
    {
        ctxt.LegacyThrow(EE_NOTARGET);
        t_success = false;
    }

	if (t_success)
		OXTPickExecPickTime(ctxt, *t_current, *t_start, *t_end, t_step_ptr, (intenum_t)t_button_type, OXTMessagePathGetTarget() -> getrect());
    
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}


Exec_stat OXTHandlePickDateAndTime(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
	bool t_success, t_use_done, t_use_cancel;
	t_success = true;
	t_use_done = false;
	t_use_cancel = false;
	
    OXTAutoStringRef t_current, t_start, t_end;
    
	if (t_success && p_parameters != nil)
    {
        OXTAutoValueRef t_value;
        p_parameters->eval_argument(ctxt, &t_value);
        t_success = ctxt . ConvertToString(*t_value, &t_current);
        p_parameters = p_parameters->getnext();
    }
	
	if (t_success && p_parameters != nil)
    {
        OXTAutoValueRef t_value;
        p_parameters->eval_argument(ctxt, &t_value);
        t_success = ctxt . ConvertToString(*t_value, &t_start);
        p_parameters = p_parameters->getnext();
    }
	
	if (t_success && p_parameters != nil)
    {
        OXTAutoValueRef t_value;
        p_parameters->eval_argument(ctxt, &t_value);
        t_success = ctxt . ConvertToString(*t_value, &t_end);
        p_parameters = p_parameters->getnext();
    }
	
    int32_t t_step;
    int32_t *t_step_ptr = nil;
    if (t_success && p_parameters != nil)
        if (OXTParseParameters(p_parameters, "i", &t_step))
            t_step_ptr = &t_step;
    
	if (t_success && p_parameters != nil)
		t_success = OXTParseParameters(p_parameters, "b", &t_use_cancel);
	
	if (t_success && p_parameters != nil)
		t_success = OXTParseParameters(p_parameters, "b", &t_use_done);
    
    OXTPickButtonType t_button_type = kOXTPickButtonNone;
    if (t_success)
    {
        if (t_use_cancel)
        {
            if (t_use_done)
                t_button_type = kOXTPickButtonCancelAndDone;
            else
                t_button_type = kOXTPickButtonCancel;
        }
        else if (t_use_done)
            t_button_type = kOXTPickButtonDone;
    }
    
    ctxt.SetTheResultToEmpty();

    if (!OXTMessagePathGetTarget())
    {
        ctxt.LegacyThrow(EE_NOTARGET);
        t_success = false;
    }
	if (t_success)
		OXTPickExecPickDateAndTime(ctxt, *t_current, *t_start, *t_end, t_step_ptr, (intenum_t)t_button_type, OXTMessagePathGetTarget() -> getrect());
    
	if (!ctxt . HasError())
		return ES_NORMAL;
    
	return ES_ERROR;
}

Exec_stat OXTHandleSpecificCameraFeatures(void *p_context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);
	
	OXTCameraSourceType t_source;
    OXTAutoValueRef t_value;
    OXTAutoStringRef t_string;
	p_parameters -> eval_argument(ctxt, &t_value);
    /* UNCHECKED */ ctxt . ConvertToString(*t_value, &t_string);
    if (OXTStringIsEqualToCString(*t_string, "front", kOXTCompareCaseless))
		t_source = kOXTCameraSourceTypeFront;
	else if (OXTStringIsEqualToCString(*t_string, "rear", kOXTCompareCaseless))
		t_source = kOXTCameraSourceTypeRear;
	else
		return ES_NORMAL;
	
    intset_t t_result;
    
    OXTPickGetSpecificCameraFeatures(ctxt, (intenum_t)t_source, t_result);
	
	OXTCameraFeaturesType t_features_set;
    t_features_set = (OXTCameraFeaturesType)t_result;
    OXTAutoListRef t_list;
    /* UNCHECKED */ OXTListCreateMutable(',', &t_list);
    
	if ((t_features_set & kOXTCameraFeaturePhoto) != 0)
        /* UNCHECKED */ OXTListAppendCString(*t_list, "photo");
	if ((t_features_set & kOXTCameraFeatureVideo) != 0)
        /* UNCHECKED */ OXTListAppendCString(*t_list, "video");
	if ((t_features_set & kOXTCameraFeatureFlash) != 0)
        /* UNCHECKED */ OXTListAppendCString(*t_list, "flash");
	
    OXTAutoStringRef t_features;
    /* UNCHECKED */ OXTListCopyAsString(*t_list, &t_features);
    ctxt . SetTheResultToValue(*t_features);
    
	return ES_NORMAL;
}

Exec_stat OXTHandleCameraFeatures(void *context, OXTParameter *p_parameters)
{
    if (p_parameters != nil)
		return OXTHandleSpecificCameraFeatures(context, p_parameters);
    
    OXTExecContext ctxt(nil, nil, nil);
    
    intset_t t_features;
    
    OXTPickGetCameraFeatures(ctxt, t_features);
    
    OXTCamerasFeaturesType t_features_set;
    t_features_set = (OXTCamerasFeaturesType)t_features;
    
    OXTAutoListRef t_list;
    /* UNCHECKED */ OXTListCreateMutable(',', &t_list);
    
	if ((t_features_set & kOXTCamerasFeatureFrontPhoto) != 0)
        /* UNCHECKED */ OXTListAppendCString(*t_list, "front photo");
	if ((t_features_set & kOXTCamerasFeatureFrontVideo) != 0)
        /* UNCHECKED */ OXTListAppendCString(*t_list, "front video");
	if ((t_features_set & kOXTCamerasFeatureFrontFlash) != 0)
        /* UNCHECKED */ OXTListAppendCString(*t_list, "front flash");
   	if ((t_features_set & kOXTCamerasFeatureRearPhoto) != 0)
        /* UNCHECKED */ OXTListAppendCString(*t_list, "rear photo");
	if ((t_features_set & kOXTCamerasFeatureRearVideo) != 0)
        /* UNCHECKED */ OXTListAppendCString(*t_list, "rear video");
	if ((t_features_set & kOXTCamerasFeatureRearFlash) != 0)
        /* UNCHECKED */ OXTListAppendCString(*t_list, "rear flash");
    
    OXTAutoStringRef t_features_string;

    if (!OXTListCopyAsString(*t_list, &t_features_string))
        return ES_ERROR;

    ctxt . SetTheResultToValue(*t_features_string);

    return ES_NORMAL;
}

Exec_stat OXTHandlePickPhoto(void *p_context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);
	
	OXTParameter *t_source_param, *t_width_param, *t_height_param;
	t_source_param = p_parameters;
	t_width_param = t_source_param != nil ? t_source_param -> getnext() : nil;
	t_height_param = t_width_param != nil ? t_width_param -> getnext() : nil;
	
	int32_t t_width, t_height;
	t_width = t_height = 0;
	if (t_width_param != nil)
	{
		// MW-2013-07-01: [[ Bug 10989 ]] Make sure we force conversion to a number.
        OXTAutoValueRef t_value;
        if (t_width_param -> eval_argument(ctxt, &t_value))
            /* UNCHECKED */ ctxt . ConvertToInteger(*t_value, t_width);
	}
	if (t_height_param != nil)
	{
		// MW-2013-07-01: [[ Bug 10989 ]] Make sure we force conversion to a number.
        OXTAutoValueRef t_value;
        if (t_height_param -> eval_argument(ctxt, &t_value))
            /* UNCHECKED */ ctxt . ConvertToInteger(*t_value, t_height);
	}
    
    OXTLog("%d, %d", t_width, t_height);
    
	OXTAutoStringRef t_source;
	if (p_parameters != nil)
	{
        OXTAutoValueRef t_value;
		p_parameters -> eval_argument(ctxt, &t_value);
        /* UNCHECKED */ ctxt . ConvertToString(*t_value, &t_source);
	}
    
    if (!t_source.IsSet())
    {
        return ES_ERROR;
    }
	
	OXTPhotoSourceType t_photo_source;
	
	if (OXTStringIsEqualToCString(*t_source, "library", kOXTCompareCaseless))
		t_photo_source = kOXTPhotoSourceTypeLibrary;
	else if (OXTStringIsEqualToCString(*t_source, "album", kOXTCompareCaseless))
		t_photo_source = kOXTPhotoSourceTypeAlbum;
	else if (OXTStringIsEqualToCString(*t_source, "camera", kOXTCompareCaseless))
        t_photo_source = kOXTPhotoSourceTypeCamera;
    else if (OXTStringIsEqualToCString(*t_source, "rear camera", kOXTCompareCaseless))
		t_photo_source = kOXTPhotoSourceTypeRearCamera;
	else if (OXTStringIsEqualToCString(*t_source, "front camera", kOXTCompareCaseless))
		t_photo_source = kOXTPhotoSourceTypeFrontCamera;
	else
	{
		OXTScriptResultSet("unknown source");
		return ES_NORMAL;
	}
	
	/////
	
	ctxt . SetTheResultToEmpty();
	
	if (t_width != 0 && t_height != 0)
		OXTPickExecPickPhotoAndResize(ctxt, t_photo_source, t_width, t_height);
	else
		OXTPickExecPickPhoto(ctxt, t_photo_source);
    
	if (!ctxt . HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

//////////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTHandleControlCreate(void *context, OXTParameter *p_parameters)
{
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_type_name;
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_type_name));
	
	OXTAutoStringRef t_control_name;
	if (t_success && p_parameters != nil)
		t_success = OXTParseParameters(p_parameters, "x", &(&t_control_name));

    OXTExecContext ctxt(nil, nil, nil);
    
    OXTNativeControlExecCreateControl(ctxt, *t_type_name, *t_control_name);
    
	if (!ctxt . HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleControlDelete(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
	OXTAutoStringRef t_control_name;
	if (OXTParseParameters(p_parameters, "x", &(&t_control_name)))
        OXTNativeControlExecDeleteControl(ctxt, *t_control_name);

	return ES_NORMAL;
}

Exec_stat OXTHandleControlSet(void *context, OXTParameter *p_parameters)
{
    
    OXTAutoStringRef t_control_name;
    OXTAutoStringRef t_property;
    
    OXTExecContext ctxt(nil, nil, nil);
    
    bool t_success;
	t_success = true;
    
    if (t_success)
		t_success = OXTParseParameters(p_parameters, "xx", &(&t_control_name), &(&t_property));

    OXTAutoValueRef t_value;
    if (t_success && p_parameters != nil)
        t_success = p_parameters -> eval_argument(ctxt, &t_value);
    
    if (t_success)
        OXTNativeControlExecSet(ctxt, *t_control_name, *t_property, *t_value);
    
    return ES_NORMAL;
}

Exec_stat OXTHandleControlGet(void *context, OXTParameter *p_parameters)
{
    
    OXTAutoStringRef t_control_name;
    OXTAutoStringRef t_property;
        
    OXTExecContext ctxt(nil, nil, nil);
    
    bool t_success;
	t_success = true;
    
    if (t_success)
		t_success = OXTParseParameters(p_parameters, "xx", &(&t_control_name), &(&t_property));
    
    OXTAutoValueRef t_value;
    if (t_success)
        OXTNativeControlExecGet(ctxt, *t_control_name, *t_property, &t_value);
    
    if (*t_value != nil)
        ctxt . SetTheResultToValue(*t_value);
    else
        ctxt . SetTheResultToEmpty();
    
    return ES_NORMAL;
}

Exec_stat OXTHandleControlDo(void *context, OXTParameter *p_parameters)
{
    
    OXTAutoStringRef t_control_name;
    OXTAutoStringRef t_property;
    
    OXTExecContext ctxt(nil, nil, nil);
    
    bool t_success;
	t_success = true;
    
    if (t_success)
		t_success = OXTParseParameters(p_parameters, "xx", &(&t_control_name), &(&t_property));
	
    OXTAutoArray<OXTValueRef> t_params;
    
    OXTValueRef t_value;
    while (t_success && p_parameters != nil)
    {
        p_parameters -> eval_argument(ctxt, t_value);
        t_success = t_params . Push(t_value);
        p_parameters = p_parameters -> getnext();
    }

	if (t_success)
		OXTNativeControlExecDo(ctxt, *t_control_name, *t_property, t_params . Ptr(), t_params . Size());

    
    // SN-2014-11-20: [[ Bug 14062 ]] Cleanup the memory
    for (uint32_t i = 0; i < t_params . Size(); ++i)
        OXTValueRelease(t_params[i]);
	
	return ES_NORMAL;
}

Exec_stat OXTHandleControlTarget(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    OXTNativeControlIdentifier t_identifier;
    OXTNativeControlGetTarget(ctxt, t_identifier);
    OXTAutoStringRef t_string;
    OXTNativeControlIdentifierFormat(ctxt, t_identifier, &t_string);
    OXTNativeControlIdentifierFree(ctxt, t_identifier);
    if (*t_string != nil)
        ctxt . SetTheResultToValue(*t_string);
    
    return ES_NORMAL;
}

bool list_native_controls(void *context, OXTNativeControl* p_control)
{
	OXTListRef t_list;
	t_list = (OXTListRef )context;
    OXTAutoStringRef t_name;
	p_control -> GetName(&t_name);
	if (!OXTStringIsEmpty(*t_name))
		OXTListAppend(t_list, *t_name);
	else
		OXTListAppendFormat(t_list, "%u", p_control -> GetId());
	
	return true;
}

Exec_stat OXTHandleControlList(void *context, OXTParameter *p_parameters)
{
    OXTAutoListRef t_list;
    OXTListCreateMutable('\n', &t_list);
	OXTNativeControl::List(list_native_controls, *t_list);
    
	OXTExecContext ctxt(nil, nil, nil);
	OXTAutoStringRef t_value;
	/* UNCHECKED */ OXTListCopyAsString(*t_list, &t_value);
    ctxt . SetTheResultToValue(*t_value);
    
	return ES_NORMAL;
}

// MW-2013-10-02: [[ MobileSSLVerify ]] Handle libUrlSetSSLVerification
Exec_stat OXTHandleLibUrlSetSSLVerification(void *context, OXTParameter *p_parameters)
{
	bool t_success;
	t_success = true;
	
	bool t_enabled;
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "b", &t_enabled);
    
    OXTExecContext ctxt(nil, nil, nil);
    
    if (t_success)
        OXTMiscExecLibUrlSetSSLVerification(ctxt, t_enabled);
    
    if (t_success && !ctxt . HasError())
        return ES_NORMAL;
	
	return ES_ERROR;
}

// MM-2013-05-21: [[ Bug 10895 ]] Added iphoneIdentifierForVendor as an initial replacement for iphoneSystemIdentifier.
//  identifierForVendor was only added to UIDevice in iOS 6.1 so make sure we weakly link.
Exec_stat OXTHandleIdentifierForVendor(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoStringRef t_id;
    OXTMiscGetIdentifierForVendor(ctxt, &t_id);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToValue(*t_id);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
	return ES_ERROR;
}

Exec_stat OXTHandleEnableRemoteControl(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTMiscExecEnableRemoteControl(ctxt);

    if (!ctxt . HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleDisableRemoteControl(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    OXTMiscExecDisableRemoteControl(ctxt);

    if (!ctxt . HasError())
        return ES_NORMAL;
    
    return ES_ERROR;
}

Exec_stat OXTHandleRemoteControlEnabled(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    bool t_enabled;
    OXTMiscGetRemoteControlEnabled(ctxt, t_enabled);
    
    if (!ctxt.HasError())
    {
        ctxt.SetTheResultToBool(t_enabled);
        return ES_NORMAL;
    }
    
    ctxt.SetTheResultToEmpty();
	return ES_ERROR;
}

Exec_stat OXTHandleSetRemoteControlDisplay(void *context, OXTParameter *p_parameters)
{
    OXTExecContext ctxt(nil, nil, nil);
    
    bool t_success;
	t_success = true;
    
    OXTAutoArrayRef t_props;
	if (t_success)
		t_success = OXTParseParameters(p_parameters, "a", &(&t_props));
    
    if (t_success)
        OXTMiscSetRemoteControlDisplayProperties(ctxt, *t_props);
    
    if (t_success)
        return ES_NORMAL;
    else
        return ES_ERROR;
}

Exec_stat OXTHandleIsNFCAvailable(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);
	ctxt.SetTheResultToEmpty();
	
	OXTNFCGetIsNFCAvailable(ctxt);
	
	if (!ctxt.HasError())
		return ES_NORMAL;
	
	return ES_ERROR;
}

Exec_stat OXTHandleIsNFCEnabled(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);
	ctxt.SetTheResultToEmpty();
	
	OXTNFCGetIsNFCEnabled(ctxt);
	
	if (!ctxt.HasError())
		return ES_NORMAL;
	
	return ES_ERROR;
}

Exec_stat OXTHandleEnableNFCDispatch(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);
	ctxt.SetTheResultToEmpty();
	
	OXTNFCExecEnableNFCDispatch(ctxt);
	
	if (!ctxt.HasError())
		return ES_NORMAL;
	
	return ES_ERROR;
}

Exec_stat OXTHandleDisableNFCDispatch(void *context, OXTParameter *p_parameters)
{
	OXTExecContext ctxt(nil, nil, nil);
	ctxt.SetTheResultToEmpty();
	
	OXTNFCExecDisableNFCDispatch(ctxt);
	
	if (!ctxt.HasError())
		return ES_NORMAL;
	
	return ES_ERROR;
}

////////////////////////////////////////////////////////////////////////////////


typedef Exec_stat (*OXTPlatformMessageHandler)(void *context, OXTParameter *parameters);

// MW-2012-08-06: [[ Fibers ]] If 'waitable' is true it means the handler must
//   be run on the script fiber. Otherwise it is run on the system fiber (making
//   implementation easier).
struct OXTPlatformMessageSpec
{
	bool waitable;
	const char *message;
	OXTPlatformMessageHandler handler;
	void *context;
};

static const OXTPlatformMessageSpec s_platform_messages[] =
{
    // MM-2012-02-22: Added support for ad management
    {false, "mobileAdRegister", OXTHandleAdRegister, nil},
    {false, "mobileAdCreate", OXTHandleAdCreate, nil},
    {false, "mobileAdDelete", OXTHandleAdDelete, nil},
    {false, "mobileAdGetVisible", OXTHandleAdGetVisible, nil},
    {false, "mobileAdSetVisible", OXTHandleAdSetVisible, nil},
    {false, "mobileAdGetTopLeft", OXTHandleAdGetTopLeft, nil},
    {false, "mobileAdSetTopLeft", OXTHandleAdSetTopLeft, nil},
    {false, "mobileAds", OXTHandleAds, nil},
    {false, "iphoneAdRegister", OXTHandleAdRegister, nil},
    {false, "iphoneAdCreate", OXTHandleAdCreate, nil},
    {false, "iphoneAdDelete", OXTHandleAdDelete, nil},
    {false, "iphoneAdGetVisible", OXTHandleAdGetVisible, nil},
    {false, "iphoneAdSetVisible", OXTHandleAdSetVisible, nil},
    {false, "iphoneAdGetTopLeft", OXTHandleAdGetTopLeft, nil},
    {false, "iphoneAdSetTopLeft", OXTHandleAdSetTopLeft, nil},
    {false, "iphoneAds", OXTHandleAds, nil},
	
	{true, "libUrlDownloadToFile", OXTHandleLibUrlDownloadToFile, nil},
    
    // MW-2013-10-02: [[ MobileSSLVerify ]] Added support for libUrlSetSSLVerification.
    {true, "libUrlSetSSLVerification", OXTHandleLibUrlSetSSLVerification, nil},

    // PM-2014-10-07: [[ Bug 13590 ]] StartTrackingSensor and StopTrackingSensor must run on the script thread
    {true, "mobileStartTrackingSensor", OXTHandleStartTrackingSensor, nil},
    {true, "mobileStopTrackingSensor", OXTHandleStopTrackingSensor, nil},
    {false, "mobileSensorReading", OXTHandleSensorReading, nil},
    {false, "mobileSensorAvailable", OXTHandleSensorAvailable, nil},
    
    // MM-2012-02-11: Added support old style senseor syntax (iPhoneEnableAcceleromter etc)
	/* DEPRECATED */ {false, "iphoneCanTrackLocation", OXTHandleCanTrackLocation, nil},
    {false, "iphoneAllowBackgroundLocationUpdates", OXTHandleAllowBackgroundLocationUpdates, nil},

    // PM-2014-10-07: [[ Bug 13590 ]] StartTrackingLocation and StopTrackingLocation must run on the script thread
    /* DEPRECATED */ {true, "iphoneStartTrackingLocation", OXTHandleLocationTrackingState, (void *)true},
    /* DEPRECATED */ {true, "iphoneStopTrackingLocation", OXTHandleLocationTrackingState, (void *)false},

	/* DEPRECATED */ {false, "iphoneCurrentLocation", OXTHandleCurrentLocation, nil},
    /* DEPRECATED */ {false, "mobileCanTrackLocation", OXTHandleCanTrackLocation, nil},

    // PM-2014-10-07: [[ Bug 13590 ]] StartTrackingLocation and StopTrackingLocation must run on the script thread
    /* DEPRECATED */ {true, "mobileStartTrackingLocation", OXTHandleLocationTrackingState, (void *)true},
    /* DEPRECATED */ {true, "mobileStopTrackingLocation", OXTHandleLocationTrackingState, (void *)false},

	/* DEPRECATED */ {false, "mobileCurrentLocation", OXTHandleCurrentLocation, nil},
	
	/* DEPRECATED */ {false, "iphoneCanTrackHeading", OXTHandleCanTrackHeading, nil},
	/* DEPRECATED */ {false, "iphoneStartTrackingHeading", OXTHandleHeadingTrackingState, (void *)true},
	/* DEPRECATED */ {false, "iphoneStopTrackingHeading", OXTHandleHeadingTrackingState, (void *)false},
	/* DEPRECATED */ {false, "iphoneCurrentHeading", OXTHandleCurrentHeading, nil},
	{false, "iphoneSetHeadingCalibrationTimeout", OXTHandleSetHeadingCalibrationTimeout, nil},
	{false, "iphoneHeadingCalibrationTimeout", OXTHandleHeadingCalibrationTimeout, nil},
    /* DEPRECATED */ {false, "mobileCanTrackHeading", OXTHandleCanTrackHeading, nil},
    /* DEPRECATED */ {false, "mobileStartTrackingHeading", OXTHandleHeadingTrackingState, (void *)true},
	/* DEPRECATED */ {false, "mobileStopTrackingHeading", OXTHandleHeadingTrackingState, (void *)false},
	/* DEPRECATED */ {false, "mobileCurrentHeading", OXTHandleCurrentHeading, nil},
    
    /* DEPRECATED */ {false, "iphoneEnableAccelerometer", OXTHandleAccelerometerEnablement, (void *)true},
	/* DEPRECATED */ {false, "iphoneDisableAccelerometer", OXTHandleAccelerometerEnablement, (void *)false},
	/* DEPRECATED */ {false, "mobileEnableAccelerometer", OXTHandleAccelerometerEnablement, (void *)true},
	/* DEPRECATED */ {false, "mobileDisableAccelerometer", OXTHandleAccelerometerEnablement, (void *)false},
    
    {false, "mobileSetLocationHistoryLimit", OXTHandleSetLocationHistoryLimit, nil},
    {false, "mobileGetLocationHistoryLimit", OXTHandleGetLocationHistoryLimit, nil},
    {false, "mobileGetLocationHistory", OXTHandleGetLocationHistory, nil},
    
    {false, "mobileBusyIndicatorStart", OXTHandleStartBusyIndicator, nil},
    {false, "mobileBusyIndicatorStop", OXTHandleStopBusyIndicator, nil},
    {false, "iphoneBusyIndicatorStart", OXTHandleStartBusyIndicator, nil},
    {false, "iphoneBusyIndicatorStop", OXTHandleStopBusyIndicator, nil},
    
    {false, "mobileBeep", OXTHandleBeep, nil},
    {true, "mobileVibrate", OXTHandleVibrate, nil},
    {false, "iphoneBeep", OXTHandleBeep, nil},
    {true, "iphoneVibrate", OXTHandleVibrate, nil},
	
    {true, "iphoneComposeTextMessage", OXTHandleComposeTextMessage, nil},
    {false, "iphoneCanComposeTextMessage", OXTHandleCanComposeTextMessage, nil},
    {true, "mobileComposeTextMessage", OXTHandleComposeTextMessage, nil},
    {false, "mobileCanComposeTextMessage", OXTHandleCanComposeTextMessage, nil},
    
    {false, "iphoneCameraFeatures", OXTHandleCameraFeatures, nil},
    {false, "mobileCameraFeatures", OXTHandleCameraFeatures, nil},
	{true, "iphonePickPhoto", OXTHandlePickPhoto, nil},
	{true, "mobilePickPhoto", OXTHandlePickPhoto, nil},
    
	{true, "iphonePickDate", OXTHandlePickDate, nil},
    {true, "mobilePickDate", OXTHandlePickDate, nil},
    {true, "mobilePickTime", OXTHandlePickTime, nil},
    {true, "mobilePickDateAndTime", OXTHandlePickDateAndTime, nil},
    
	{true, "iphonePick", OXTHandlePick, nil},
    {true, "mobilePick", OXTHandlePick, nil},
    
    {true, "mobilePickMedia", OXTHandlePickMedia, nil},
    {true, "iphonePickMedia", OXTHandleIPhonePickMedia, nil},
    
	{true, "revMail", OXTHandleRevMail, nil},
	{false, "iphoneCanSendMail", OXTHandleCanSendMail, nil},
	{true, "iphoneComposeMail", OXTHandleComposePlainMail, nil},
	{true, "iphoneComposeUnicodeMail", OXTHandleComposeUnicodeMail, nil},
	{true, "iphoneComposeHtmlMail", OXTHandleComposeHtmlMail, nil},
    {false, "mobileCanSendMail", OXTHandleCanSendMail, nil},
	{true, "mobileComposeMail", OXTHandleComposePlainMail, nil},
	{true, "mobileComposeUnicodeMail", OXTHandleComposeUnicodeMail, nil},
	{true, "mobileComposeHtmlMail", OXTHandleComposeHtmlMail, nil},
    
	{false, "iphoneDeviceOrientation", OXTHandleDeviceOrientation, nil},
	{false, "iphoneOrientation", OXTHandleOrientation, nil},
	{false, "iphoneAllowedOrientations", OXTHandleAllowedOrientations, nil},
	{false, "iphoneSetAllowedOrientations", OXTHandleSetAllowedOrientations, nil},
	{false, "iphoneOrientationLocked", OXTHandleOrientationLocked, nil},
	{false, "iphoneLockOrientation", OXTHandleLockOrientation, nil},
	{false, "iphoneUnlockOrientation", OXTHandleUnlockOrientation, nil},
	{false, "mobileDeviceOrientation", OXTHandleDeviceOrientation, nil},
	{false, "mobileOrientation", OXTHandleOrientation, nil},
	{false, "mobileAllowedOrientations", OXTHandleAllowedOrientations, nil},
	{false, "mobileSetAllowedOrientations", OXTHandleSetAllowedOrientations, nil},
    {false, "mobileSetFullScreenRectForOrientations", OXTHandleSetFullScreenRectForOrientations, nil},
    {false, "mobileLockOrientation", OXTHandleLockOrientation, nil},
	{false, "mobileUnlockOrientation", OXTHandleUnlockOrientation, nil},
	{false, "mobileOrientationLocked", OXTHandleOrientationLocked, nil},
    
    {false, "mobileGetDeviceToken", OXTHandleGetDeviceToken, nil},
    {false, "mobileGetLaunchUrl", OXTHandleGetLaunchUrl, nil},
    {false, "iphoneGetDeviceToken", OXTHandleGetDeviceToken, nil},
    {false, "iphoneGetLaunchUrl", OXTHandleGetLaunchUrl, nil},
	
	{false, "mobileGetLaunchData", OXTHandleGetLaunchData, nil},
	
	{false, "iphoneSetStatusBarStyle", OXTHandleSetStatusBarStyle, nil},
	{false, "iphoneShowStatusBar", OXTHandleShowStatusBar, nil},
	{false, "iphoneHideStatusBar", OXTHandleHideStatusBar, nil},
    {false, "mobileSetStatusBarStyle", OXTHandleSetStatusBarStyle, nil},
	{false, "mobileShowStatusBar", OXTHandleShowStatusBar, nil},
	{false, "mobileHideStatusBar", OXTHandleHideStatusBar, nil},
    
	{false, "iphoneSetKeyboardType", OXTHandleSetKeyboardType, nil},
	{false, "iphoneSetKeyboardReturnKey", OXTHandleSetKeyboardReturnKey, nil},
	{false, "mobileSetKeyboardType", OXTHandleSetKeyboardType, nil},
    {false, "mobileSetKeyboardReturnKey", OXTHandleSetKeyboardReturnKey, nil}, // Added from androidmisc.cpp
	
    {false, "iphoneDeviceModel", OXTHandleDeviceModel, nil},
	{false, "iphoneDeviceResolution", OXTHandleDeviceResolution, nil},
	{false, "iphoneUseDeviceResolution", OXTHandleUseDeviceResolution, nil},
	{false, "iphoneDeviceScale", OXTHandleDeviceScale, nil},
    {false, "mobileDeviceResolution", OXTHandleDeviceResolution, nil},
    {false, "mobileUseDeviceResolution", OXTHandleUseDeviceResolution, nil},
    {false, "mobileDeviceScale", OXTHandleDeviceScale, nil},
    {false, "mobilePixelDensity", OXTHandlePixelDensity, nil},
    
    {false, "iphoneTrackingAuthorizationStatus", OXTHandleTrackingAuthorizationStatus, nil},

    // SN-2014-10-15: [[ Merge-6.7.0-rc-3 ]]
    {false, "iphoneLocationAuthorizationStatus", OXTHandleLocationAuthorizationStatus, nil},
    {false, "mobileLocationAuthorizationStatus", OXTHandleLocationAuthorizationStatus, nil},
    
	{false, "mobileBuildInfo", OXTHandleBuildInfo, nil},
    {false, "androidRequestPermission", OXTHandleRequestPermission, nil},
    {false, "androidPermissionExists", OXTHandlePermissionExists, nil},
    {false, "androidHasPermission", OXTHandleHasPermission, nil},
	
	{false, "mobileCanMakePurchase", OXTHandleCanMakePurchase, nil},
	{false, "mobileEnablePurchaseUpdates", OXTHandleEnablePurchaseUpdates, nil},
	{false, "mobileDisablePurchaseUpdates", OXTHandleDisablePurchaseUpdates, nil},
	{false, "mobileRestorePurchases", OXTHandleRestorePurchases, nil},
	{false, "mobilePurchases", OXTHandlePurchaseList, nil},
	{false, "mobilePurchaseCreate", OXTHandlePurchaseCreate, nil},
	{false, "mobilePurchaseState", OXTHandlePurchaseState, nil},
	{false, "mobilePurchaseError", OXTHandlePurchaseError, nil},
	{false, "mobilePurchaseGet", OXTHandlePurchaseGet, nil},
	{false, "mobilePurchaseSet", OXTHandlePurchaseSet, nil},
	{false, "mobilePurchaseSendRequest", OXTHandlePurchaseSendRequest, nil},
	{false, "mobilePurchaseConfirmDelivery", OXTHandlePurchaseConfirmDelivery, nil},
    {false, "mobilePurchaseVerify", OXTHandlePurchaseVerify, nil},
    {false, "iphoneRequestProductDetails", OXTHandleRequestProductDetails, nil},
    
    {false, "mobileStoreCanMakePurchase", OXTHandleCanMakePurchase, nil},
    {false, "mobileStoreEnablePurchaseUpdates", OXTHandleEnablePurchaseUpdates, nil},
    {false, "mobileStoreDisablePurchaseUpdates", OXTHandleDisablePurchaseUpdates, nil},
    {false, "mobileStoreRestorePurchases", OXTHandleRestorePurchases, nil},
    {false, "mobileStoreMakePurchase", OXTHandleMakePurchase, nil},
    {false, "mobileStoreConfirmPurchase", OXTHandleConfirmPurchase, nil},
    {false, "mobileStoreProductProperty", OXTHandleGetPurchaseProperty, nil},
    {false, "mobileStoreSetProductType", OXTHandleProductSetType, nil},
    {false, "mobileStoreRequestProductDetails", OXTHandleRequestProductDetails, nil},
    {false, "mobileStoreConsumePurchase", OXTHandleConsumePurchase, nil},
    {false, "mobileStorePurchasedProducts", OXTHandleGetPurchases, nil},
    {false, "mobileStorePurchaseError", OXTHandlePurchaseError, nil},	
    {false, "mobileStoreVerifyPurchase", OXTHandlePurchaseVerify, nil},
	
	{false, "iphoneControlCreate", OXTHandleControlCreate, nil},
	{false, "iphoneControlDelete", OXTHandleControlDelete, nil},
	{false, "iphoneControlSet", OXTHandleControlSet, nil},
	{false, "iphoneControlGet", OXTHandleControlGet, nil},
	{true, "iphoneControlDo", OXTHandleControlDo, nil},
	{false, "iphoneControlTarget", OXTHandleControlTarget, nil},
	{false, "iphoneControls", OXTHandleControlList, nil},
	{false, "mobileControlCreate", OXTHandleControlCreate, nil},
	{false, "mobileControlDelete", OXTHandleControlDelete, nil},
	{false, "mobileControlSet", OXTHandleControlSet, nil},
	{false, "mobileControlGet", OXTHandleControlGet, nil},
	{true, "mobileControlDo", OXTHandleControlDo, nil},
	{false, "mobileControlTarget", OXTHandleControlTarget, nil},
	{false, "mobileControls", OXTHandleControlList, nil},
	
	{false, "iphonePreferredLanguages", OXTHandlePreferredLanguages, nil},
	{false, "mobilePreferredLanguages", OXTHandlePreferredLanguages, nil},
	{false, "iphoneCurrentLocale", OXTHandleCurrentLocale, nil},
	{false, "mobileCurrentLocale", OXTHandleCurrentLocale, nil},
	
	{false, "iphoneApplicationIdentifier", OXTHandleApplicationIdentifier, nil},
	{false, "iphoneSystemIdentifier", OXTHandleSystemIdentifier, nil},

    // MM-2013-05-21: [[ Bug 10895 ]] Added iphoneIdentifierForVendor as an initial replacement for iphoneSystemIdentifier.
    {false, "mobileIdentifierForVendor", OXTHandleIdentifierForVendor, nil},
    {false, "iphoneIdentifierForVendor", OXTHandleIdentifierForVendor, nil},
    
	{false, "iphoneSetReachabilityTarget", OXTHandleSetReachabilityTarget, nil},
	{false, "iphoneReachabilityTarget", OXTHandleReachabilityTarget, nil},
    
    // MM-2012-09-02: Add support for mobile* multi channel sound syntax
    {false, "mobilePlaySoundOnChannel", OXTHandlePlaySoundOnChannel, nil},
	{false, "mobilePausePlayingOnChannel", OXTHandlePausePlayingOnChannel, nil},
	{false, "mobileResumePlayingOnChannel", OXTHandleResumePlayingOnChannel, nil},
	{false, "mobileStopPlayingOnChannel", OXTHandleStopPlayingOnChannel, nil},
	{false, "mobileDeleteSoundChannel", OXTHandleDeleteSoundChannel, nil},
	{false, "mobileSetSoundChannelVolume", OXTHandleSetSoundChannelVolume, nil},
	{false, "mobileSoundChannelVolume", OXTHandleSoundChannelVolume, nil},
	{false, "mobileSoundChannelStatus", OXTHandleSoundChannelStatus, nil},
	{false, "mobileSoundOnChannel", OXTHandleSoundOnChannel, nil},
	{false, "mobileNextSoundOnChannel", OXTHandleNextSoundOnChannel, nil},
	{false, "mobileSoundChannels", OXTHandleSoundChannels, nil},
	{false, "iphonePlaySoundOnChannel", OXTHandlePlaySoundOnChannel, nil},
	{false, "iphonePausePlayingOnChannel", OXTHandlePausePlayingOnChannel, nil},
	{false, "iphoneResumePlayingOnChannel", OXTHandleResumePlayingOnChannel, nil},
	{false, "iphoneStopPlayingOnChannel", OXTHandleStopPlayingOnChannel, nil},
	{false, "iphoneDeleteSoundChannel", OXTHandleDeleteSoundChannel, nil},
	{false, "iphoneSetSoundChannelVolume", OXTHandleSetSoundChannelVolume, nil},
	{false, "iphoneSoundChannelVolume", OXTHandleSoundChannelVolume, nil},
	{false, "iphoneSoundChannelStatus", OXTHandleSoundChannelStatus, nil},
	{false, "iphoneSoundOnChannel", OXTHandleSoundOnChannel, nil},
	{false, "iphoneNextSoundOnChannel", OXTHandleNextSoundOnChannel, nil},
	{false, "iphoneSoundChannels", OXTHandleSoundChannels, nil},
    // MM-2012-09-07: Added support for setting the category of the current audio session (how mute button is handled etc.
    {false, "iphoneSetAudioCategory", OXTHandleSetAudioCategory, nil},
    {false, "mobileSetAudioCategory", OXTHandleSetAudioCategory, nil},
    
    {false, "iphoneSetDoNotBackupFile", OXTHandleFileSetDoNotBackup, nil},
    {false, "iphoneDoNotBackupFile", OXTHandleFileGetDoNotBackup, nil},
    {false, "iphoneSetFileDataProtection", OXTHandleFileSetDataProtection, nil},
    {false, "iphoneFileDataProtection", OXTHandleFileGetDataProtection, nil},
	
	{false, "iphoneLockIdleTimer", OXTHandleLockIdleTimer, nil},
	{false, "mobileLockIdleTimer", OXTHandleLockIdleTimer, nil},
	{false, "iphoneUnlockIdleTimer", OXTHandleUnlockIdleTimer, nil},
	{false, "mobileUnlockIdleTimer", OXTHandleUnlockIdleTimer, nil},
	{false, "iphoneIdleTimerLocked", OXTHandleIdleTimerLocked, nil},
	{false, "mobileIdleTimerLocked", OXTHandleIdleTimerLocked, nil},
    
    {false, "mobileCreateLocalNotification", OXTHandleCreateLocalNotification, nil},
    {false, "mobileGetRegisteredNotifications", OXTHandleGetRegisteredNotifications, nil},
    {false, "mobileGetNotificationDetails", OXTHandleGetNotificationDetails, nil},
    {false, "mobileCancelLocalNotification", OXTHandleCancelLocalNotification, nil},
    {false, "mobileCancelAllLocalNotifications", OXTHandleCancelAllLocalNotifications, nil},
    {false, "iphoneCreateLocalNotification", OXTHandleCreateLocalNotification, nil},
    {false, "iphoneGetRegisteredNotifications", OXTHandleGetRegisteredNotifications, nil},
    {false, "iphoneCancelLocalNotification", OXTHandleCancelLocalNotification, nil},
    {false, "iphoneCancelAllLocalNotifications", OXTHandleCancelAllLocalNotifications, nil},
    
    {false, "iphoneGetNotificationBadgeValue", OXTHandleGetNotificationBadgeValue, nil},
    {false, "iphoneSetNotificationBadgeValue", OXTHandleSetNotificationBadgeValue, nil},
    
	{false, "iphoneActivityIndicatorStart", OXTHandleStartActivityIndicator, nil},
	{false, "iphoneActivityIndicatorStop", OXTHandleStopActivityIndicator, nil},
	
	{true, "iphoneExportImageToAlbum", OXTHandleExportImageToAlbum, nil},
	{true, "mobileExportImageToAlbum", OXTHandleExportImageToAlbum, nil},	
    
	{false, "iphoneSetRedrawInterval", OXTHandleSetRedrawInterval, nil},
	
    // MW-2012-02-15: [[ Bug 9985 ]] Control whether the autorotation animation happens
    //   or not.
	{false, "iphoneSetAnimateAutorotation", OXTHandleSetAnimateAutorotation, nil}, 
    
    {true, "mobilePickContact", OXTHandlePickContact, nil},       // ABPeoplePickerNavigationController
    {true, "mobileShowContact", OXTHandleShowContact, nil},       // ABPersonViewController
    {true, "mobileGetContactData", OXTHandleGetContactData, nil}, // ABNewPersonViewController
    {true, "mobileUpdateContact", OXTHandleUpdateContact, nil},   // ABUnknownPersonViewController
    {true, "mobileCreateContact", OXTHandleCreateContact, nil},

    // PM-2014-10-08: [[ Bug 13621 ]] Add/Find/Remove contact must run on the script thread
    {true, "mobileAddContact", OXTHandleAddContact, nil},
    {true, "mobileFindContact", OXTHandleFindContact, nil},
    {true, "mobileRemoveContact", OXTHandleRemoveContact, nil},
    
    {true, "mobileShowEvent", OXTHandleShowEvent, nil},                     // ???                      // UI
    {false, "mobileGetEventData", OXTHandleGetEventData, nil},               // get calendar data for
    {true, "mobileCreateEvent", OXTHandleCreateEvent, nil},                 // create event in calendar // UI
    {true, "mobileUpdateEvent", OXTHandleUpdateEvent, nil},                 // edit calendar event      // UI
    {false, "mobileAddEvent", OXTHandleAddEvent, nil},                       // create calendar entry
    {false, "mobileGetCalendarsEvent", OXTHandleGetCalendarsEvent, nil}, // create reoccurring calendar entry
    {false, "mobileFindEvent", OXTHandleFindEvent, nil},                     // get calendar entry
    {false, "mobileRemoveEvent", OXTHandleRemoveEvent, nil},
	
	{false, "iphoneClearTouches", OXTHandleClearTouches, nil},
	{false, "mobileClearTouches", OXTHandleClearTouches, nil},
    
    // MW-2013-05-30: [[ RemoteControl ]] Support for iOS 'remote controls' and metadata display.
    {false, "iphoneEnableRemoteControl", OXTHandleEnableRemoteControl, nil},
    {false, "iphoneDisableRemoteControl", OXTHandleDisableRemoteControl, nil},
    {false, "iphoneRemoteControlEnabled", OXTHandleRemoteControlEnabled, nil},
    {false, "iphoneSetRemoteControlDisplay", OXTHandleSetRemoteControlDisplay, nil},
	
	{false, "mobileIsNFCAvailable", OXTHandleIsNFCAvailable, nil},
	{false, "mobileIsNFCEnabled", OXTHandleIsNFCEnabled, nil},
	{false, "mobileEnableNFCDispatch", OXTHandleEnableNFCDispatch, nil},
	{false, "mobileDisableNFCDispatch", OXTHandleDisableNFCDispatch, nil},
    
    {false, "mobileSetKeyboardDisplay", OXTHandleSetKeyboardDisplay, nil},
    {false, "mobileGetKeyboardDisplay", OXTHandleGetKeyboardDisplay, nil},
    
	{false, nil, nil, nil}    
};

bool OXTIsPlatformMessage(OXTNameRef handler_name)
{
    bool found = false;
    
    for(uint32_t i = 0; s_platform_messages[i] . message != nil; i++)
    {
		if (OXTStringIsEqualToCString(OXTNameGetString(handler_name), s_platform_messages[i].message, kOXTCompareCaseless))
			found = true;
    }
    
    return found;
}

bool OXTDoHandlePlatformMessage(bool p_waitable, OXTPlatformMessageHandler p_handler, void *p_context, OXTParameter *p_parameters, Exec_stat& r_result)
{
    r_result = p_handler(p_context, p_parameters);
    return true;
}

bool OXTHandlePlatformMessage(OXTNameRef p_message, OXTParameter *p_parameters, Exec_stat& r_result)
{
	for(uint32_t i = 0; s_platform_messages[i] . message != nil; i++)
		if (OXTStringIsEqualToCString(OXTNameGetString(p_message), s_platform_messages[i] . message, kOXTCompareCaseless))
		{
            return OXTDoHandlePlatformMessage(s_platform_messages[i] . waitable, s_platform_messages[i] . handler, s_platform_messages[i] . context, p_parameters, r_result);
		}
	
    r_result = ES_NOT_HANDLED;
	return false;
}
