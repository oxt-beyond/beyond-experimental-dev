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

#ifndef __MC_EXEC_INTERFACE_TYPES__
#define __MC_EXEC_INTERFACE_TYPES__

// How a script writes the values of the properties of stacks, cards and controls.
// (What such a value is in the engine is in exec-interface.h.)

#include "exec-types.h"

////////////////////////////////////////////////////////////////////////////////

struct MCInterfaceLayer;

extern MCExecCustomTypeInfo *kMCInterfaceLayerTypeInfo;
extern MCExecCustomTypeInfo *kMCInterfaceShadowTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceTextAlignTypeInfo;
extern MCExecCustomTypeInfo *kMCInterfaceTextStyleTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceInkNamesTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceEncodingTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceListStyleTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceThemeTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceThemeControlTypeTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceScriptStatusTypeInfo;

///////////

extern MCExecEnumTypeInfo *kMCInterfacePlayDestinationTypeInfo;

///////////

extern MCExecEnumTypeInfo *kMCInterfaceStackStyleTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceCharsetTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceCompositorTypeTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceStackFullscreenModeTypeInfo;
extern MCExecCustomTypeInfo *kMCInterfaceDecorationTypeInfo;

///////////

extern MCExecCustomTypeInfo *kMCInterfaceMarginsTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceLayerModeTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceBitmapEffectSourceTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceBitmapEffectBlendModeTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceBitmapEffectFilterTypeInfo;

///////////

extern MCExecEnumTypeInfo *kMCInterfaceButtonStyleTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceButtonMenuModeTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceButtonIconGravityTypeInfo;
extern MCExecSetTypeInfo *kMCInterfaceButtonAcceleratorModifiersTypeInfo;

///////////

struct MCInterfaceFieldTabAlignments
{
    uindex_t m_count;
    intenum_t *m_alignments;
};

extern MCExecEnumTypeInfo *kMCInterfaceFieldStyleTypeInfo;
extern MCExecCustomTypeInfo *kMCInterfaceFieldRangesTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceFieldCursorMovementTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceTextDirectionTypeInfo;
extern MCExecCustomTypeInfo *kMCInterfaceFieldTabAlignmentsTypeInfo;
extern MCExecEnumTypeInfo* kMCInterfaceKeyboardTypeTypeInfo;
extern MCExecEnumTypeInfo* kMCInterfaceReturnKeyTypeTypeInfo;

///////////

extern MCExecEnumTypeInfo *kMCInterfaceGraphicFillRuleTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceGraphicEditModeTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceGraphicCapStyleTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceGraphicJoinStyleTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceGraphicStyleTypeInfo;

extern MCExecEnumTypeInfo *kMCInterfaceGradientFillKindTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceGradientFillQualityTypeInfo;

///////////

extern MCExecEnumTypeInfo *kMCInterfaceImageResizeQualityTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceImagePaintCompressionTypeInfo;

///////////

extern MCExecEnumTypeInfo *kMCInterfacePlayerStatusTypeInfo;
extern MCExecSetTypeInfo *kMCInterfaceMediaTypesTypeInfo;
extern MCExecCustomTypeInfo *kMCMultimediaTrackTypeInfo;
extern MCExecCustomTypeInfo *kMCMultimediaQTVRConstraintsTypeInfo;
extern MCExecCustomTypeInfo *kMCMultimediaQTVRNodeTypeInfo;
extern MCExecCustomTypeInfo *kMCMultimediaQTVRHotSpotTypeInfo;

///////////

extern MCExecEnumTypeInfo *kMCInterfaceScrollbarStyleTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceScrollbarOrientationTypeInfo;

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_INTERFACE_TYPES__
