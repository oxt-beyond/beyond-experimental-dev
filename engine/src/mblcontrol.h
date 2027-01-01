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

#ifndef __OXT_MOBILE_CONTROL__
#define __OXT_MOBILE_CONTROL__
                                                          
////////////////////////////////////////////////////////////////////////////////

enum OXTNativeControlType
{
	kOXTNativeControlTypeUnknown,
	kOXTNativeControlTypeBrowser,
	kOXTNativeControlTypeScroller,
	kOXTNativeControlTypePlayer,
	kOXTNativeControlTypeInput,
	kOXTNativeControlTypeMultiLineInput,
    kOXTNativeControlType_Last,
};

enum OXTNativeControlProperty
{
	kOXTNativeControlPropertyUnknown,
	
	// Built-in properties
	kOXTNativeControlPropertyId,
	kOXTNativeControlPropertyName,
	
	// Common UIView properties
	kOXTNativeControlPropertyRectangle,
	kOXTNativeControlPropertyVisible,
	kOXTNativeControlPropertyOpaque,
	kOXTNativeControlPropertyAlpha,
	kOXTNativeControlPropertyBackgroundColor,
    kOXTNativeControlPropertyIgnoreVoiceOverSensitivity,
    
	
	// Browser / Text view properties
	kOXTNativeControlPropertyDataDetectorTypes,
	kOXTNativeControlPropertyAutoFit,
	
	// Browser-specific properties
	kOXTNativeControlPropertyUrl,
	kOXTNativeControlPropertyCanRetreat,
	kOXTNativeControlPropertyCanAdvance,
	kOXTNativeControlPropertyDelayRequests,
	kOXTNativeControlPropertyAllowsInlineMediaPlayback,
	kOXTNativeControlPropertyMediaPlaybackRequiresUserAction,
	
	// Scroller-specific properties
	kOXTNativeControlPropertyContentRectangle,
	kOXTNativeControlPropertyCanBounce,
	kOXTNativeControlPropertyVScroll,
	kOXTNativeControlPropertyHScroll,
	kOXTNativeControlPropertyCanScrollToTop,
	kOXTNativeControlPropertyCanCancelTouches,
	kOXTNativeControlPropertyDelayTouches,
	kOXTNativeControlPropertyDecelerationRate,
	kOXTNativeControlPropertyIndicatorStyle,
	kOXTNativeControlPropertyIndicatorInsets,
	kOXTNativeControlPropertyPagingEnabled,
	kOXTNativeControlPropertyScrollingEnabled,
	kOXTNativeControlPropertyShowHorizontalIndicator,
	kOXTNativeControlPropertyShowVerticalIndicator,
	kOXTNativeControlPropertyLockDirection,
	kOXTNativeControlPropertyTracking,
	kOXTNativeControlPropertyDragging,
	kOXTNativeControlPropertyDecelerating,
	
	// Player-specific properties
	kOXTNativeControlPropertyContent,
	kOXTNativeControlPropertyNaturalSize,
	kOXTNativeControlPropertyFullscreen,
	kOXTNativeControlPropertyPreserveAspect,
	kOXTNativeControlPropertyShowController,
	kOXTNativeControlPropertyUseApplicationAudioSession,
	kOXTNativeControlPropertyDuration,
	kOXTNativeControlPropertyPlayableDuration,
	kOXTNativeControlPropertyLoadState,
	kOXTNativeControlPropertyReadyForDisplay,
	kOXTNativeControlPropertyPlaybackState,
	kOXTNativeControlPropertyStartTime,
	kOXTNativeControlPropertyEndTime,
	kOXTNativeControlPropertyCurrentTime,
	kOXTNativeControlPropertyShouldAutoplay,
	kOXTNativeControlPropertyLooping,
	kOXTNativeControlPropertyAllowsAirPlay,
	kOXTNativeControlPropertyPlayRate,
	kOXTNativeControlPropertyIsPreparedToPlay,
	
	// Control-specific properties
	kOXTNativeControlPropertyEnabled,
	
	// Input-specific properties
	kOXTNativeControlPropertyText,
	kOXTNativeControlPropertyUnicodeText,
	kOXTNativeControlPropertyTextColor,
	kOXTNativeControlPropertyTextAlign,
	kOXTNativeControlPropertyFontName,
	kOXTNativeControlPropertyFontSize,
	kOXTNativeControlPropertyEditing,
	
	// TextField-specific properties
	kOXTNativeControlPropertyMinimumFontSize,
    kOXTNativeControlPropertyMaximumTextLength,
	kOXTNativeControlPropertyAutoClear,
	kOXTNativeControlPropertyClearButtonMode,
	kOXTNativeControlPropertyBorderStyle,
	kOXTNativeControlPropertyVerticalTextAlign,
	
	// TextView-specific properties
	kOXTNativeControlPropertyEditable,
	kOXTNativeControlPropertySelectedRange,
	
	// TextInputTraits properties
	kOXTNativeControlPropertyAutoCapitalizationType,
	kOXTNativeControlPropertyAutoCorrectionType,
	kOXTNativeControlPropertyManageReturnKey,
	kOXTNativeControlPropertyKeyboardStyle,
	kOXTNativeControlPropertyKeyboardType,
	kOXTNativeControlPropertyReturnKeyType,
	kOXTNativeControlPropertyContentType,
    
    // Android specific properties
    kOXTNativeControlPropertyMultiLine,
    
    kOXTNativeControlProperty_Last,
};

 
enum OXTNativeControlAction
{
	kOXTNativeControlActionUnknown,
	
	// Common actions
	kOXTNativeControlActionStop,
	
	// Browser-specific actions
	kOXTNativeControlActionAdvance,
	kOXTNativeControlActionRetreat,
	kOXTNativeControlActionReload,
	kOXTNativeControlActionExecute,
	kOXTNativeControlActionLoad,
	
	// Scroller-specific actions
	kOXTNativeControlActionFlashScrollIndicators,
	
	// Player-specific actions
	kOXTNativeControlActionPlay,
	kOXTNativeControlActionPause,
	kOXTNativeControlActionPrepareToPlay,
	kOXTNativeControlActionBeginSeekingBackward,
	kOXTNativeControlActionBeginSeekingForward,
	kOXTNativeControlActionEndSeeking,
	kOXTNativeControlActionSnapshot,
	kOXTNativeControlActionSnapshotExactly,
	
	// Input-specific actions
	kOXTNativeControlActionFocus,
	
	// TextView-specific actions
	kOXTNativeControlActionScrollRangeToVisible,
    
    kOXTNativeControlAction_Last,
};

class OXTNativeControl;
typedef bool (*OXTNativeControlListCallback)(void *context, OXTNativeControl *control);

struct OXTNativeControlEnumEntry
{
	const char *key;
	int32_t value;
};

struct OXTNativeControlColor
{
    uint16_t r;
    uint16_t g;
    uint16_t b;
    uint16_t a;
};

void OXTNativeControlColorParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTNativeControlColor& r_output);
void OXTNativeControlColorFormat(OXTExecContext& ctxt, const OXTNativeControlColor& p_input, OXTStringRef& r_output);
void OXTNativeControlColorFree(OXTExecContext& ctxt, OXTNativeControlColor& p_input);

enum OXTNativeControlDecelerationRateType
{
    kOXTNativeControlDecelerationRateNormal,
    kOXTNativeControlDecelerationRateFast,
    kOXTNativeControlDecelerationRateCustom
};

struct OXTNativeControlDecelerationRate
{
    OXTNativeControlDecelerationRateType type;
    double rate;
};


void OXTNativeControlDecelerationRateParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTNativeControlDecelerationRate& r_output);
void OXTNativeControlDecelerationRateFormat(OXTExecContext& ctxt, const OXTNativeControlDecelerationRate& p_input, OXTStringRef& r_output);
void OXTNativeControlDecelerationRateFree(OXTExecContext& ctxt, OXTNativeControlDecelerationRate& p_input);

struct OXTNativeControlIndicatorInsets
{
    bool has_insets;
    int16_t top;
    int16_t left;
    int16_t right;
    int16_t bottom;
};

void OXTNativeControlIndicatorInsetsParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTNativeControlIndicatorInsets& r_output);
void OXTNativeControlIndicatorInsetsFormat(OXTExecContext& ctxt, const OXTNativeControlIndicatorInsets& p_input, OXTStringRef& r_output);
void OXTNativeControlIndicatorInsetsFree(OXTExecContext& ctxt, OXTNativeControlIndicatorInsets& p_input);

struct OXTNativeControlRange
{
    uint32_t start;
    uint32_t length;
};

void OXTNativeControlRangeParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTNativeControlRange& r_output);
void OXTNativeControlRangeFormat(OXTExecContext& ctxt, const OXTNativeControlRange& p_input, OXTStringRef& r_output);
void OXTNativeControlRangeFree(OXTExecContext& ctxt, OXTNativeControlRange& p_input);

enum OXTNativeControlIndicatorStyle
{
    kOXTNativeControlIndicatorStyleEmpty = 0,
    kOXTNativeControlIndicatorStyleDefault,
    kOXTNativeControlIndicatorStyleWhite,
    kOXTNativeControlIndicatorStyleBlack
};

enum OXTNativeControlLoadState
{
    kOXTNativeControlLoadStateNoneBit,
    kOXTNativeControlLoadStatePlayableBit,
    kOXTNativeControlLoadStatePlaythroughOKBit,
    kOXTNativeControlLoadStateStalledBit,
	
    kOXTNativeControlLoadStateNone = 1 << kOXTNativeControlLoadStateNoneBit,
    kOXTNativeControlLoadStatePlayable = 1 << kOXTNativeControlLoadStatePlayableBit,
    kOXTNativeControlLoadStatePlaythroughOK = 1 << kOXTNativeControlLoadStatePlaythroughOKBit,
    kOXTNativeControlLoadStateStalled = 1 << kOXTNativeControlLoadStateStalledBit
};

enum OXTNativeControlPlaybackState
{
    kOXTNativeControlPlaybackStateNone,
    kOXTNativeControlPlaybackStateStopped,
    kOXTNativeControlPlaybackStatePlaying,
    kOXTNativeControlPlaybackStatePaused,
    kOXTNativeControlPlaybackStateInterrupted,
    kOXTNativeControlPlaybackStateSeekingForward,
    kOXTNativeControlPlaybackStateSeekingBackward
};

enum OXTNativeControlInputCapitalizationType
{
    kOXTNativeControlInputCapitalizeNone,
    kOXTNativeControlInputCapitalizeCharacters,
    kOXTNativeControlInputCapitalizeWords,
    kOXTNativeControlInputCapitalizeSentences
};

enum OXTNativeControlInputAutocorrectionType
{
    kOXTNativeControlInputAutocorrectionDefault,
    kOXTNativeControlInputAutocorrectionNo,
    kOXTNativeControlInputAutocorrectionYes
};

enum OXTNativeControlInputKeyboardType
{
    kOXTNativeControlInputKeyboardTypeDefault,
    kOXTNativeControlInputKeyboardTypeAlphabet,
    kOXTNativeControlInputKeyboardTypeNumeric,
    kOXTNativeControlInputKeyboardTypeURL,
    kOXTNativeControlInputKeyboardTypeNumber,
    kOXTNativeControlInputKeyboardTypePhone,
    kOXTNativeControlInputKeyboardTypeContact,
    kOXTNativeControlInputKeyboardTypeEmail,
    kOXTNativeControlInputKeyboardTypeDecimal,
};

enum OXTNativeControlInputKeyboardStyle
{
    kOXTNativeControlInputKeyboardStyleDefault,
    kOXTNativeControlInputKeyboardStyleAlert
};

enum OXTNativeControlInputReturnKeyType
{
    kOXTNativeControlInputReturnKeyTypeDefault,
    kOXTNativeControlInputReturnKeyTypeGo,
    kOXTNativeControlInputReturnKeyTypeGoogle,
    kOXTNativeControlInputReturnKeyTypeJoin,
    kOXTNativeControlInputReturnKeyTypeNext,
    kOXTNativeControlInputReturnKeyTypeRoute,
    kOXTNativeControlInputReturnKeyTypeSearch,
    kOXTNativeControlInputReturnKeyTypeSend,
    kOXTNativeControlInputReturnKeyTypeYahoo,
    kOXTNativeControlInputReturnKeyTypeDone,
    kOXTNativeControlInputReturnKeyTypeEmergencyCall
};

enum OXTNativeControlInputContentType
{
    kOXTNativeControlInputContentTypePlain,
    kOXTNativeControlInputContentTypePassword
};

enum OXTNativeControlInputDataDetectorType
{
    kOXTNativeControlInputDataDetectorTypeNoneBit = 0,
    kOXTNativeControlInputDataDetectorTypeWebUrlBit,
    kOXTNativeControlInputDataDetectorTypeEmailAddressBit,
    kOXTNativeControlInputDataDetectorTypePhoneNumberBit,
    kOXTNativeControlInputDataDetectorTypeMapAddressBit,
    kOXTNativeControlInputDataDetectorTypeCalendarEventBit,
    kOXTNativeControlInputDataDetectorTypeAllBit,
	
	kOXTNativeControlInputDataDetectorTypeNone = 1 << kOXTNativeControlInputDataDetectorTypeNoneBit,
    kOXTNativeControlInputDataDetectorTypeWebUrl = 1 << kOXTNativeControlInputDataDetectorTypeWebUrlBit,
    kOXTNativeControlInputDataDetectorTypeEmailAddress = 1 << kOXTNativeControlInputDataDetectorTypeEmailAddressBit,
    kOXTNativeControlInputDataDetectorTypePhoneNumber = 1 << kOXTNativeControlInputDataDetectorTypePhoneNumberBit,
    kOXTNativeControlInputDataDetectorTypeMapAddress = 1 << kOXTNativeControlInputDataDetectorTypeMapAddressBit,
    kOXTNativeControlInputDataDetectorTypeCalendarEvent = 1 << kOXTNativeControlInputDataDetectorTypeCalendarEventBit,
    kOXTNativeControlInputDataDetectorTypeAll = 1 << kOXTNativeControlInputDataDetectorTypeAllBit
};

enum OXTNativeControlInputTextAlign
{
    kOXTNativeControlInputTextAlignCenter,
    kOXTNativeControlInputTextAlignLeft,
    kOXTNativeControlInputTextAlignRight,
};

enum OXTNativeControlClearButtonMode
{
    kOXTNativeControlClearButtonModeNever,
    kOXTNativeControlClearButtonModeWhileEditing,
    kOXTNativeControlClearButtonModeUnlessEditing,
    kOXTNativeControlClearButtonModeAlways,
};

enum OXTNativeControlBorderStyle
{
    kOXTNativeControlBorderStyleNone,
    kOXTNativeControlBorderStyleLine,
    kOXTNativeControlBorderStyleBezel,
    kOXTNativeControlBorderStyleRoundedRect
};

enum OXTNativeControlInputVerticalAlign
{
    kOXTNativeControlInputVerticalAlignCenter,
    kOXTNativeControlInputVerticalAlignTop,
    kOXTNativeControlInputVerticalAlignBottom,
};

enum OXTNativeControlActionSignature
{
    kOXTNativeControlActionSignature_Void,
    kOXTNativeControlActionSignature_String,
    kOXTNativeControlActionSignature_OptInteger,
    kOXTNativeControlActionSignature_String_String,
    kOXTNativeControlActionSignature_Integer_Integer,
    kOXTNativeControlActionSignature_Integer_OptInteger_OptInteger,
};

struct OXTNativeControlActionInfo
{
	bool waitable;
    OXTNativeControlAction action;
    OXTNativeControlActionSignature signature;
    void *exec_method;
};

struct OXTNativeControlActionTable
{
	OXTNativeControlActionTable *parent;
	uindex_t size;
	OXTNativeControlActionInfo *table;
};

enum OXTNativeControlIdentifierType
{
    kOXTNativeControlIdentifierName,
    kOXTNativeControlIdentifierId,
};

struct OXTNativeControlIdentifier
{
    OXTNativeControlIdentifierType type;
    union
    {
        OXTStringRef name;
        uint32_t id;
    };
};

void OXTNativeControlIdentifierParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTNativeControlIdentifier& r_output);
void OXTNativeControlIdentifierFormat(OXTExecContext& ctxt, const OXTNativeControlIdentifier& p_input, OXTStringRef& r_output);
void OXTNativeControlIdentifierFree(OXTExecContext& ctxt, OXTNativeControlIdentifier& p_input);

class OXTNativeControl
{
protected:
	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
    
    static OXTNativeControlActionInfo kActions[];
	static OXTNativeControlActionTable kActionTable;

public:
	// Increment/decrement reference count. This count is used to control the
	// lifetime of the OXTNativeControl instance. This prevents an instance
	// being deleted while it is being referenced on the stack.
	void Retain(void);
	void Release(void);
	
	// Make sure the instance has a view and is active.
	virtual bool Create(void) = 0;
	// Delete the view associated with the control. This is usually called
	// in response to a 'delete control' call.
	virtual void Delete(void) = 0;
	
	// Get the type of the native control
	virtual OXTNativeControlType GetType(void) = 0;
	
	// Get the native control id of the instance.
	uint32_t GetId(void);
	
	// Get the native control's name (if any)
	void GetName(OXTStringRef &r_name);
	
	// Set the native control's name
	bool SetName(OXTStringRef name);
	
	// Get the owning object of the instance
	OXTObject *GetOwner(void);
	
	// Set the owning object of the instance
	void SetOwner(OXTObject *owner);
    virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }
    virtual const OXTNativeControlActionTable *getactiontable(void) const { return &kActionTable; }
    
    void GetId(OXTExecContext& ctxt, uinteger_t& r_id);
    void GetName(OXTExecContext& ctxt, OXTStringRef& r_name);
    void SetName(OXTExecContext& ctxt, OXTStringRef p_name);
    
    
	// The current target of any message that has been dispatched
	static OXTNativeControl *ChangeTarget(OXTNativeControl *target);
	static OXTNativeControl *CurrentTarget(void);
	
	// Tokenization methods
	static bool LookupProperty(OXTStringRef p_property, Properties& r_property);
	static bool LookupAction(OXTStringRef p_action, OXTNativeControlAction& r_action);
	static bool LookupType(OXTStringRef p_type, OXTNativeControlType& r_type);
	
	// Look for an instance either by name or id
	static bool FindByNameOrId(OXTStringRef p_name_or_id, OXTNativeControl*& r_control);
	// Look for an instance with a given id
	static bool FindById(uint32_t p_id, OXTNativeControl*& r_control);
	
	// Iterate through all controls
	static bool List(OXTNativeControlListCallback callback, void *context);
    
	// Create an instance with the given type
	static bool CreateWithType(OXTNativeControlType p_type, OXTNativeControl*& r_control);


	// Various helper functions
    // MM-2012-02-22: Clean up all controls
    static void Finalize(void);

protected:
	// Constructor is not available to the outside.
	OXTNativeControl(void);
	// Destructor is not available to the outside.
	virtual ~OXTNativeControl(void);
    
    // MM-2012-06-12: [[ Bug 10203]] Flag controls as deleted so that they are removed from control lists (but still being retained elsewhere)
    bool m_deleted;

private:
	// The chain of controls
	OXTNativeControl *m_next;
	// The reference count for the instance
	uint32_t m_references;
	// The id of the instance
	uint32_t m_id;
	// The name of the instance
	OXTStringRef m_name;
	// The instance's owning object (handle)
	OXTObjectHandle m_object;
};

void OXTNativeControlInitialize(void);
void OXTNativeControlFinalize(void);

// MM-2013-11-26: [[ Bug 11485 ]] Added functions for converting between user and device space.
OXTGAffineTransform OXTNativeControlUserToDeviceTransform();
OXTGAffineTransform OXTNativeControlUserFromDeviceTransform();
OXTGRectangle OXTNativeControlUserRectToDeviceRect(const OXTGRectangle &p_user_rect);
OXTGRectangle OXTNativeControlUserRectFromDeviceRect(const OXTGRectangle &p_device_rect);
OXTGPoint OXTNativeControlUserPointToDevicePoint(const OXTGPoint &p_user_point);
OXTGPoint OXTNativeControlUserPointFromDevicePoint(const OXTGPoint &p_device_point);
int32_t OXTNativeControlUserXLocToDeviceXLoc(int32_t p_user_x_loc);
int32_t OXTNativeControlUserXLocFromDeviceXLoc(int32_t p_device_x_loc);
int32_t OXTNativeControlUserYLocToDeviceYLoc(int32_t p_user_y_loc);
int32_t OXTNativeControlUserYLocFromDeviceYLoc(int32_t p_device_y_loc);

#endif // __OXT_MOBILE_CONTROL__
