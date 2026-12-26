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

#ifndef __MC_EXEC_INTERFACE_FUNCTIONS__
#define __MC_EXEC_INTERFACE_FUNCTIONS__

// Stacks, cards and controls, the selection, menus, the screen and the mouse. (The
// values of their properties are in exec-interface.h and exec-interface-types.h.)

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

struct MCInterfaceBackdrop;
struct MCInterfaceNamedColor;
struct MCInterfaceImagePaletteSettings;
struct MCInterfaceVisualEffect;
struct MCInterfaceVisualEffectArgument;
struct MCInterfaceStackFileVersion;

extern MCExecCustomTypeInfo *kMCInterfaceNamedColorTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfacePaintCompressionTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceLookAndFeelTypeInfo;
extern MCExecCustomTypeInfo *kMCInterfaceBackdropTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceProcessTypeTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceSelectionModeTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceWindowPositionTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceWindowAlignmentTypeInfo;
extern MCExecCustomTypeInfo *kMCInterfacePaletteSettingsTypeInfo;
extern MCExecCustomTypeInfo *kMCInterfaceVisualEffectTypeInfo;
extern MCExecCustomTypeInfo *kMCInterfaceVisualEffectArgumentTypeInfo;
extern MCExecCustomTypeInfo *kMCInterfaceButtonIconTypeInfo;
extern MCExecCustomTypeInfo *kMCInterfaceTriStateTypeInfo;
extern MCExecCustomTypeInfo *kMCInterfaceStackFileVersionTypeInfo;
extern MCExecEnumTypeInfo *kMCInterfaceSystemAppearanceTypeInfo;

// The settings of interface-settings.h, as an engine that has not begun has them
void MCInterfaceInitializeSettings(void);
void MCInterfaceInitialize(MCExecContext& ctxt);
void MCInterfaceFinalize(MCExecContext& ctxt);

// What "reset paint" makes of the paint tools' settings, which is not all as they
// begin. It leaves the angles, the roundRadius and the dashes as they are
void MCInterfaceResetPaintToolSettings(void);

void MCInterfaceImagePaletteSettingsFree(MCExecContext& ctxt, MCInterfaceImagePaletteSettings& p_settings);
void MCInterfaceVisualEffectFree(MCExecContext& ctxt, MCInterfaceVisualEffect& p_effect);
void MCInterfaceVisualEffectArgumentFree(MCExecContext& ctxt, MCInterfaceVisualEffectArgument& p_arg);

bool MCInterfaceTryToResolveObject(MCExecContext& ctxt, MCStringRef long_id, MCObjectPtr& r_object);

void MCInterfaceMakeCustomImagePaletteSettings(MCExecContext& ctxt, MCColor *colors, uindex_t color_count, MCInterfaceImagePaletteSettings& r_settings);
void MCInterfaceMakeOptimalImagePaletteSettings(MCExecContext& ctxt, integer_t *count, MCInterfaceImagePaletteSettings& r_settings);
void MCInterfaceMakeWebSafeImagePaletteSettings(MCExecContext& ctxt, MCInterfaceImagePaletteSettings& r_settings);

void MCInterfaceMakeVisualEffect(MCExecContext& ctxt, MCStringRef name, MCStringRef sound, MCInterfaceVisualEffectArgument *effect_args, uindex_t count, Visual_effects type, Visual_effects direction, Visual_effects speed, Visual_effects image, MCInterfaceVisualEffect& r_effect);
void MCInterfaceMakeVisualEffectArgument(MCExecContext& ctxt, MCStringRef p_value, MCStringRef p_key, bool p_has_id, MCInterfaceVisualEffectArgument& r_arg);

void MCInterfaceEvalScreenColors(MCExecContext& ctxt, real64_t& r_colors);
void MCInterfaceEvalScreenDepth(MCExecContext& ctxt, integer_t& r_depth);
void MCInterfaceEvalScreenName(MCExecContext& ctxt, MCNameRef& r_name);
void MCInterfaceEvalScreenRect(MCExecContext& ctxt, bool p_working, bool p_plural, bool p_effective, MCStringRef& r_string);

void MCInterfaceEvalScreenLoc(MCExecContext& ctxt, MCStringRef& r_string);

void MCInterfaceEvalClickH(MCExecContext& ctxt, integer_t& r_value);
void MCInterfaceEvalClickV(MCExecContext& ctxt, integer_t& r_value);
void MCInterfaceEvalClickLoc(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalClickChar(MCExecContext& ctxt, MCStringRef& r_result);
void MCInterfaceEvalClickText(MCExecContext& ctxt, MCStringRef& r_result);
void MCInterfaceEvalClickCharChunk(MCExecContext& ctxt, MCStringRef& r_result);
void MCInterfaceEvalClickChunk(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalClickLine(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalClickField(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalClickStack(MCExecContext& ctxt, MCStringRef& r_string);

void MCInterfaceEvalMouse(MCExecContext& ctxt, integer_t p_which, MCNameRef& r_result);
void MCInterfaceEvalMouseClick(MCExecContext& ctxt, bool& r_bool);
void MCInterfaceEvalMouseColor(MCExecContext& ctxt, MCColor& r_color);

void MCInterfaceEvalMouseH(MCExecContext& ctxt, integer_t& r_value);
void MCInterfaceEvalMouseV(MCExecContext& ctxt, integer_t& r_value);
void MCInterfaceEvalMouseLoc(MCExecContext& ctxt, MCStringRef& r_loc);
void MCInterfaceEvalMouseChar(MCExecContext& ctxt, MCStringRef& r_result);
void MCInterfaceEvalMouseText(MCExecContext& ctxt, MCStringRef& r_result);
void MCInterfaceEvalMouseCharChunk(MCExecContext& ctxt, MCStringRef& r_result);
void MCInterfaceEvalMouseChunk(MCExecContext& ctxt, MCStringRef& r_result);
void MCInterfaceEvalMouseLine(MCExecContext& ctxt, MCStringRef& r_result);
void MCInterfaceEvalMouseControl(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalMouseStack(MCExecContext& ctxt, MCStringRef& r_string);

void MCInterfaceEvalFoundText(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalFoundField(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalFoundChunk(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalFoundLine(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalFoundLoc(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalFoundField(MCExecContext& ctxt, MCStringRef& r_string);

void MCInterfaceEvalSelectedText(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalSelectedTextOf(MCExecContext& ctxt, MCObjectPtr p_target, MCStringRef& r_string);
void MCInterfaceEvalSelectedChunk(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalSelectedChunkOf(MCExecContext& ctxt, MCObjectPtr p_target, MCStringRef& r_string);
void MCInterfaceEvalSelectedLine(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalSelectedLineOf(MCExecContext& ctxt, MCObjectPtr p_target, MCStringRef& r_string);
void MCInterfaceEvalSelectedLoc(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalSelectedLocOf(MCExecContext& ctxt, MCObjectPtr p_target, MCStringRef& r_string);

void MCInterfaceEvalSelectedField(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalSelectedImage(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalSelectedObject(MCExecContext& ctxt, MCStringRef& r_string);

void MCInterfaceEvalCapsLockKey(MCExecContext& ctxt, MCNameRef& r_result);
void MCInterfaceEvalCommandKey(MCExecContext& ctxt, MCNameRef& r_result);
void MCInterfaceEvalControlKey(MCExecContext& ctxt, MCNameRef& r_result);
void MCInterfaceEvalOptionKey(MCExecContext& ctxt, MCNameRef& r_result);
void MCInterfaceEvalShiftKey(MCExecContext& ctxt, MCNameRef& r_result);
void MCInterfaceEvalEventCapsLockKey(MCExecContext& ctxt, MCNameRef& r_result);
void MCInterfaceEvalEventCommandKey(MCExecContext& ctxt, MCNameRef& r_result);
void MCInterfaceEvalEventControlKey(MCExecContext& ctxt, MCNameRef& r_result);
void MCInterfaceEvalEventOptionKey(MCExecContext& ctxt, MCNameRef& r_result);
void MCInterfaceEvalEventShiftKey(MCExecContext& ctxt, MCNameRef& r_result);
void MCInterfaceEvalKeysDown(MCExecContext& ctxt, MCStringRef& r_string);

void MCInterfaceEvalMainStacks(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalOpenStacks(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalStacks(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalTopStack(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalTopStackOf(MCExecContext& ctxt, integer_t p_stack_number, MCStringRef& r_string);

void MCInterfaceEvalFocusedObject(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalColorNames(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalFlushEvents(MCExecContext& ctxt, MCNameRef p_name, MCStringRef& r_string);
void MCInterfaceEvalGlobalLoc(MCExecContext& ctxt, MCPoint point, MCPoint& r_global_point);
void MCInterfaceEvalLocalLoc(MCExecContext& ctxt, MCPoint point, MCPoint& r_local_point);
void MCInterfaceEvalMovingControls(MCExecContext& ctxt, MCStringRef& r_string);
void MCInterfaceEvalWaitDepth(MCExecContext& ctxt, integer_t& r_depth);

void MCInterfaceEvalIntersect(MCExecContext& ctxt, MCObjectPtr p_object_a, MCObjectPtr p_object_b, bool& r_intersect);
void MCInterfaceEvalIntersectWithThreshold(MCExecContext& ctxt, MCObjectPtr p_object_a, MCObjectPtr p_object_b, MCStringRef p_threshold, bool& r_intersect);
void MCInterfaceEvalWithin(MCExecContext& ctxt, MCObjectPtr p_object, MCPoint p_point, bool& r_within);

void MCInterfaceEvalThereIsAnObject(MCExecContext& ctxt, MCChunk *p_object, bool& r_exists);
void MCInterfaceEvalThereIsNotAnObject(MCExecContext& ctxt, MCChunk *p_object, bool& r_not_exists);

void MCInterfaceEvalControlAtLoc(MCExecContext& ctxt, MCPoint p_location, MCStringRef& r_control);
void MCInterfaceEvalControlAtScreenLoc(MCExecContext& ctxt, MCPoint p_location, MCStringRef& r_control);

void MCInterfaceExecBeep(MCExecContext& ctxt, integer_t p_count);
void MCInterfaceExecClickCmd(MCExecContext& ctxt, uint2 p_button, MCPoint p_location, uint2 p_modifiers);

void MCInterfaceExecCloseStack(MCExecContext& ctxt, MCStack *p_target);
void MCInterfaceExecCloseDefaultStack(MCExecContext& ctxt);

void MCInterfaceExecDrag(MCExecContext& ctxt, uint2 p_which, MCPoint p_start, MCPoint p_end, uint2 p_modifiers);

void MCInterfaceExecFocusOnNothing(MCExecContext &ctxt);
void MCInterfaceExecFocusOn(MCExecContext &ctxt, MCObject *p_object);

void MCInterfaceExecGrab(MCExecContext &ctxt, MCControl *control);

void MCInterfaceExecGroupControls(MCExecContext& ctxt, MCObjectPtr *p_controls, uindex_t p_control_count);
void MCInterfaceExecGroupSelection(MCExecContext& ctxt);

void MCInterfaceExecPopToLast(MCExecContext& ctxt);
void MCInterfaceExecPop(MCExecContext& ctxt, MCStringRef& r_element);
void MCInterfaceExecPushRecentCard(MCExecContext& ctxt);
void MCInterfaceExecPushCurrentCard(MCExecContext& ctxt);
void MCInterfaceExecPushCard(MCExecContext& ctxt, MCCard *p_target);

void MCInterfaceExecPlaceGroupOnCard(MCExecContext& ctxt, MCObject *p_group, MCCard *p_target);
void MCInterfaceExecRemoveGroupFromCard(MCExecContext& ctxt, MCObjectPtr p_group, MCCard *p_target);
void MCInterfaceExecResetCursors(MCExecContext& ctxt);
void MCInterfaceExecResetTemplate(MCExecContext& ctxt, Reset_type type);

void MCInterfaceExecRevert(MCExecContext& ctxt);
void MCInterfaceExecRevertStack(MCExecContext& ctxt, MCObject *p_stack);

void MCInterfaceExecSelectEmpty(MCExecContext& ctxt);
void MCInterfaceExecSelectAllTextOfField(MCExecContext& ctxt, MCObjectPtr target);
void MCInterfaceExecSelectAllTextOfButton(MCExecContext& ctxt, MCObjectPtr target);
void MCInterfaceExecSelectTextOfField(MCExecContext& ctxt, Preposition_type preposition, MCObjectChunkPtr target);
void MCInterfaceExecSelectTextOfButton(MCExecContext& ctxt, Preposition_type preposition, MCObjectChunkPtr target);
void MCInterfaceExecSelectObjects(MCExecContext& ctxt, MCObjectPtr *p_controls, uindex_t p_control_count);

void MCInterfaceExecStartEditingGroup(MCExecContext& ctxt, MCGroup *p_target);

void MCInterfaceExecStopEditingDefaultStack(MCExecContext& ctxt);
void MCInterfaceExecStopEditingGroup(MCExecContext& ctxt, MCGroup *p_target);
void MCInterfaceExecStopMovingObject(MCExecContext& ctxt, MCObject *p_target);

void MCInterfaceExecType(MCExecContext& ctxt, MCStringRef p_typing, uint2 p_modifiers);

void MCInterfaceExecUndo(MCExecContext& ctxt);

void MCInterfaceExecUngroupObject(MCExecContext& ctxt, MCObject *p_group);
void MCInterfaceExecUngroupSelection(MCExecContext& ctxt);

void MCInterfaceExecCopyObjectsToContainer(MCExecContext& ctxt, MCObjectPtr *p_targets, uindex_t p_target_count, MCObjectPtr p_destination);
void MCInterfaceExecCutObjectsToContainer(MCExecContext& ctxt, MCObjectPtr *p_targets, uindex_t p_target_count, MCObjectPtr p_destination);

void MCInterfaceExecDelete(MCExecContext& ctxt);
void MCInterfaceExecDeleteObjects(MCExecContext& ctxt, MCObjectPtr *objects, uindex_t object_count);
void MCInterfaceExecDeleteObjectChunks(MCExecContext& ctxt, MCObjectChunkPtr *chunks, uindex_t chunk_count);

void MCInterfaceExecDisableChunkOfButton(MCExecContext& ctxt, MCObjectChunkPtr p_targets);
void MCInterfaceExecEnableChunkOfButton(MCExecContext& ctxt, MCObjectChunkPtr p_targets);
void MCInterfaceExecUnhiliteChunkOfButton(MCExecContext& ctxt, MCObjectChunkPtr p_targets);
void MCInterfaceExecHiliteChunkOfButton(MCExecContext& ctxt, MCObjectChunkPtr p_targets);

void MCInterfaceExecDisableObject(MCExecContext& ctxt, MCObjectPtr p_targets);
void MCInterfaceExecEnableObject(MCExecContext& ctxt, MCObjectPtr p_targets);
void MCInterfaceExecUnhiliteObject(MCExecContext& ctxt, MCObjectPtr p_targets);
void MCInterfaceExecHiliteObject(MCExecContext& ctxt, MCObjectPtr p_targets);

void MCInterfaceExecSaveStack(MCExecContext& ctxt, MCStack *p_target);
void MCInterfaceExecSaveStackWithVersion(MCExecContext & ctxt, MCStack *p_target, MCStringRef p_version);
void MCInterfaceExecSaveStackWithNewestVersion(MCExecContext & ctxt, MCStack *p_target);
void MCInterfaceExecSaveStackAs(MCExecContext& ctxt, MCStack *p_target, MCStringRef p_new_filename);
void MCInterfaceExecSaveStackAsWithVersion(MCExecContext& ctxt, MCStack *p_target, MCStringRef p_new_filename, MCStringRef p_version);
void MCInterfaceExecSaveStackAsWithNewestVersion(MCExecContext& ctxt, MCStack *p_target, MCStringRef p_new_filename);

void MCInterfaceExecMoveObjectBetween(MCExecContext& ctxt, MCObject *p_target, MCPoint p_from, MCPoint p_to, double p_duration, int p_units, bool p_wait, bool p_dispatch);
void MCInterfaceExecMoveObjectAlong(MCExecContext& ctxt, MCObject *p_target, MCPoint *p_motion, uindex_t p_motion_count, bool p_is_relative, double p_duration, int p_units, bool p_wait, bool p_dispatch);

void MCInterfaceExecHideGroups(MCExecContext& ctxt);
void MCInterfaceExecHideObject(MCExecContext& ctxt, MCObjectPtr p_target);
void MCInterfaceExecHideObjectWithEffect(MCExecContext& ctxt, MCObjectPtr p_target, MCVisualEffect *p_effect);
void MCInterfaceExecHideMenuBar(MCExecContext& ctxt);
void MCInterfaceExecHideTaskBar(MCExecContext& ctxt);

void MCInterfaceExecShowGroups(MCExecContext& ctxt);
void MCInterfaceExecShowAllCards(MCExecContext& ctxt);
void MCInterfaceExecShowMarkedCards(MCExecContext& ctxt);
void MCInterfaceExecShowCards(MCExecContext& ctxt, uint2 p_count);
void MCInterfaceExecShowObject(MCExecContext& ctxt, MCObjectPtr p_target, MCPoint *p_at);
void MCInterfaceExecShowObjectWithEffect(MCExecContext& ctxt, MCObjectPtr p_target, MCPoint *p_at, MCVisualEffect *p_effect);
void MCInterfaceExecShowMenuBar(MCExecContext& ctxt);
void MCInterfaceExecShowTaskBar(MCExecContext& ctxt);

void MCInterfaceExecPopupWidget(MCExecContext &ctxt, MCNameRef p_kind, MCPoint *p_at, MCArrayRef p_properties);
void MCInterfaceExecPopupButton(MCExecContext& ctxt, MCButton *p_target, MCPoint *p_at);
void MCInterfaceExecDrawerStack(MCExecContext& ctxt, MCStack *p_target, MCNameRef parent, bool p_parent_is_thisstack, int p_at, int p_aligned);
void MCInterfaceExecDrawerStackByName(MCExecContext& ctxt, MCNameRef p_target, MCNameRef parent, bool p_parent_is_thisstack, int p_at, int p_aligned);
void MCInterfaceExecDrawerStackLegacy(MCExecContext& ctxt, MCStack *p_target, MCNameRef parent, bool p_parent_is_thisstack, intenum_t p_at, intenum_t p_aligned);
void MCInterfaceExecDrawerStackByNameLegacy(MCExecContext& ctxt, MCNameRef p_target, MCNameRef parent, bool p_parent_is_thisstack, intenum_t p_at, intenum_t p_aligned);
void MCInterfaceExecSheetStack(MCExecContext& ctxt, MCStack *p_target, MCNameRef parent, bool p_parent_is_thisstack);
void MCInterfaceExecSheetStackByName(MCExecContext& ctxt, MCNameRef p_target, MCNameRef parent, bool p_parent_is_thisstack);
void MCInterfaceExecOpenStack(MCExecContext& ctxt, MCStack *p_target, int p_mode);
void MCInterfaceExecOpenStackByName(MCExecContext& ctxt, MCNameRef p_target, int p_mode);
void MCInterfaceExecPopupStack(MCExecContext& ctxt, MCStack *p_target, MCPoint *p_at, int p_mode);
void MCInterfaceExecPopupStackByName(MCExecContext& ctxt, MCNameRef p_target, MCPoint *p_at, int p_mode);

void MCInterfaceExecCreateStack(MCExecContext& ctxt, MCStack *p_owner, MCStringRef p_new_name, bool p_force_invisible);
void MCInterfaceExecCreateScriptOnlyStack(MCExecContext& ctxt, MCStringRef p_new_name);
void MCInterfaceExecCreateStackWithGroup(MCExecContext& ctxt, MCGroup *p_group_to_copy, MCStringRef p_new_name, bool p_force_invisible);
void MCInterfaceExecCreateCard(MCExecContext& ctxt, MCStringRef p_new_name, MCStack *p_parent, bool p_force_invisible);
void MCInterfaceExecCreateControl(MCExecContext& ctxt, MCStringRef p_new_name, int p_type, MCObject *p_container, bool p_force_invisible);
void MCInterfaceExecCreateWidget(MCExecContext& ctxt, MCStringRef p_new_name, MCNameRef p_kind, MCObject *p_container, bool p_force_invisible);

void MCInterfaceExecClone(MCExecContext& ctxt, MCObject *p_target, MCStringRef p_new_name, bool p_force_invisible);

void MCInterfaceExecFind(MCExecContext& ctxt, int p_mode, MCStringRef p_needle, MCChunk *p_target);

void MCInterfaceExecPutIntoObject(MCExecContext& ctxt, MCStringRef value, int where, MCObjectChunkPtr target);
void MCInterfaceExecPutIntoObject(MCExecContext& ctxt, MCExecValue value, int where, MCObjectChunkPtr target);
void MCInterfaceExecPutIntoField(MCExecContext& ctxt, MCStringRef value, int where, MCObjectChunkPtr target);
void MCInterfaceExecPutUnicodeIntoField(MCExecContext& ctxt, MCDataRef p_data, int p_where, MCObjectChunkPtr p_chunk);

void MCInterfaceExecLockCursor(MCExecContext& ctxt);
void MCInterfaceExecLockMenus(MCExecContext& ctxt);
void MCInterfaceExecLockMoves(MCExecContext& ctxt);
void MCInterfaceExecLockRecent(MCExecContext& ctxt);
void MCInterfaceExecLockScreen(MCExecContext& ctxt);
void MCInterfaceExecLockScreenForEffect(MCExecContext& ctxt, MCRectangle *region);

void MCInterfaceExecUnlockCursor(MCExecContext& ctxt);
void MCInterfaceExecUnlockMenus(MCExecContext& ctxt);
void MCInterfaceExecUnlockMoves(MCExecContext& ctxt);
void MCInterfaceExecUnlockRecent(MCExecContext& ctxt);
void MCInterfaceExecUnlockScreen(MCExecContext& ctxt);
void MCInterfaceExecUnlockScreenWithEffect(MCExecContext& ctxt, MCVisualEffect *region);

void MCInterfaceExecImportSnapshotOfScreen(MCExecContext& ctxt, MCRectangle *p_region, MCPoint *p_at_size);
void MCInterfaceExecImportSnapshotOfStack(MCExecContext& ctxt, MCStringRef p_stack, MCStringRef p_display, MCRectangle *p_region, MCPoint *p_at_size);
void MCInterfaceExecImportSnapshotOfObject(MCExecContext& ctxt, MCObject *p_target, MCRectangle *p_region, bool p_with_effects, MCPoint *p_at_size);
void MCInterfaceExecImportAudioClip(MCExecContext& ctxt, MCStringRef p_filename);
void MCInterfaceExecImportVideoClip(MCExecContext& ctxt, MCStringRef p_filename);
void MCInterfaceExecImportImage(MCExecContext& ctxt, MCStringRef p_filename, MCStringRef p_mask_filename, MCObject *p_container);
void MCInterfaceExecImportObjectFromArray(MCExecContext& ctxt, MCArrayRef p_array, MCObject *p_container);

void MCInterfaceExecExportSnapshotOfScreen(MCExecContext& ctxt, MCRectangle *p_region, MCPoint *p_size, int format, MCInterfaceImagePaletteSettings *p_palette, MCImageMetadata* p_metadata, MCDataRef &r_data);
void MCInterfaceExecExportSnapshotOfScreenToFile(MCExecContext& ctxt, MCRectangle *p_region, MCPoint *p_size, int format, MCInterfaceImagePaletteSettings *p_palette, MCImageMetadata* p_metadata, MCStringRef p_filename, MCStringRef p_mask_filename);
void MCInterfaceExecExportSnapshotOfStack(MCExecContext& ctxt, MCStringRef p_stack, MCStringRef p_display, MCRectangle *p_region, MCPoint *p_size, int format, MCInterfaceImagePaletteSettings *p_palette, MCImageMetadata* p_metadata, MCDataRef &r_data);
void MCInterfaceExecExportSnapshotOfStackToFile(MCExecContext& ctxt, MCStringRef p_stack, MCStringRef p_display, MCRectangle *p_region, MCPoint *p_size, int format, MCInterfaceImagePaletteSettings *p_palette, MCImageMetadata* p_metadata, MCStringRef p_filename, MCStringRef p_mask_filename);
void MCInterfaceExecExportSnapshotOfObject(MCExecContext& ctxt, MCObject *p_target, MCRectangle *p_region, bool p_with_effects, MCPoint *p_at_size, int format, MCInterfaceImagePaletteSettings *p_palette, MCImageMetadata* p_metadata, MCDataRef &r_data);
void MCInterfaceExecExportSnapshotOfObjectToFile(MCExecContext& ctxt, MCObject *p_target, MCRectangle *p_region, bool p_with_effects, MCPoint *p_at_size, int format, MCInterfaceImagePaletteSettings *p_palette, MCImageMetadata* p_metadata, MCStringRef p_filename, MCStringRef p_mask_filename);
void MCInterfaceExecExportImage(MCExecContext& ctxt, MCImage *p_target, int p_format, MCInterfaceImagePaletteSettings *p_palette, MCImageMetadata* p_metadata, MCDataRef &r_data);
void MCInterfaceExecExportImageToFile(MCExecContext& ctxt, MCImage *p_target, int p_format, MCInterfaceImagePaletteSettings *p_palette, MCImageMetadata* p_metadata, MCStringRef p_filename, MCStringRef p_mask_filename);
void MCInterfaceExecExportObjectToArray(MCExecContext& ctxt, MCObject *p_container, MCArrayRef& r_array);

void MCInterfaceExecSortCardsOfStack(MCExecContext &ctxt, MCStack *p_target, bool p_ascending, int p_format, MCExpression *p_by, bool p_only_marked);
void MCInterfaceExecSortField(MCExecContext &ctxt, MCObjectPtr p_target, int p_chunk_type, bool p_ascending, int p_format, MCExpression *p_by);
void MCInterfaceExecSortContainer(MCExecContext &ctxt, MCStringRef& x_target, int p_chunk_type, bool p_ascending, int p_format, MCExpression *p_by);
void MCInterfaceExecReplaceInField(MCExecContext& ctxt, MCStringRef p_pattern, MCStringRef p_replacement, MCObjectChunkPtr& p_container, bool p_preserve_styles);

void MCInterfaceExecChooseTool(MCExecContext& ctxt, MCStringRef p_input, int p_tool);

enum MCInterfaceExecGoVisibility
{
	kMCInterfaceExecGoVisibilityImplicit,
	kMCInterfaceExecGoVisibilityExplicitVisible,
	kMCInterfaceExecGoVisibilityExplicitInvisible
};
void MCInterfaceExecGoCardAsMode(MCExecContext& ctxt, MCCard *p_card, int p_mode, MCInterfaceExecGoVisibility p_visibility_type, bool p_this_stack);
void MCInterfaceExecGoCardInWindow(MCExecContext& ctxt, MCCard *p_card, MCStringRef p_window, MCInterfaceExecGoVisibility p_visibility_type, bool p_this_stack);
void MCInterfaceExecGoRecentCard(MCExecContext& ctxt);
void MCInterfaceExecGoCardRelative(MCExecContext& ctxt, bool p_forward, real8 p_amount);
void MCInterfaceExecGoCardEnd(MCExecContext& ctxt, bool p_is_start);
void MCInterfaceExecGoHome(MCExecContext& ctxt, MCCard *p_card);

void MCInterfaceExecVisualEffect(MCExecContext& ctxt, MCInterfaceVisualEffect p_effect);

void MCInterfaceGetDialogData(MCExecContext& ctxt, MCValueRef& r_value);
void MCInterfaceSetDialogData(MCExecContext& ctxt, MCValueRef p_value);

void MCInterfaceGetLookAndFeel(MCExecContext& ctxt, intenum_t& r_value);
void MCInterfaceSetLookAndFeel(MCExecContext& ctxt, intenum_t p_value);
void MCInterfaceGetScreenMouseLoc(MCExecContext& ctxt, MCPoint& r_value);
void MCInterfaceSetScreenMouseLoc(MCExecContext& ctxt, MCPoint p_value);

void MCInterfaceGetBackdrop(MCExecContext& ctxt, MCInterfaceBackdrop& r_backdrop);
void MCInterfaceSetBackdrop(MCExecContext& ctxt, const MCInterfaceBackdrop& p_backdrop);
void MCInterfaceGetBufferImages(MCExecContext& ctxt, bool &r_value);
void MCInterfaceSetBufferImages(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetSystemFileSelector(MCExecContext& ctxt, bool &r_value);
void MCInterfaceSetSystemFileSelector(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetSystemColorSelector(MCExecContext& ctxt, bool &r_value);
void MCInterfaceSetSystemColorSelector(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetSystemPrintSelector(MCExecContext& ctxt, bool &r_value);
void MCInterfaceSetSystemPrintSelector(MCExecContext& ctxt, bool p_value);

void MCInterfaceGetPaintCompression(MCExecContext& ctxt, intenum_t& r_value);
void MCInterfaceSetPaintCompression(MCExecContext& ctxt, intenum_t value);

void MCInterfaceGetBrushBackColor(MCExecContext& ctxt, MCValueRef& r_color);
void MCInterfaceSetBrushBackColor(MCExecContext& ctxt, MCValueRef color);
void MCInterfaceGetPenBackColor(MCExecContext& ctxt, MCValueRef& r_color);
void MCInterfaceSetPenBackColor(MCExecContext& ctxt, MCValueRef color);
void MCInterfaceGetBrushColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color);
void MCInterfaceSetBrushColor(MCExecContext& ctxt, const MCInterfaceNamedColor& color);
void MCInterfaceGetPenColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color);
void MCInterfaceSetPenColor(MCExecContext& ctxt, const MCInterfaceNamedColor& color);
void MCInterfaceGetBrushPattern(MCExecContext& ctxt, uinteger_t*& r_pattern);
void MCInterfaceSetBrushPattern(MCExecContext& ctxt, uinteger_t* pattern);
void MCInterfaceGetPenPattern(MCExecContext& ctxt, uinteger_t*& r_pattern);
void MCInterfaceSetPenPattern(MCExecContext& ctxt, uinteger_t* pattern);
void MCInterfaceGetFilled(MCExecContext& ctxt, bool& r_filled);
void MCInterfaceSetFilled(MCExecContext& ctxt, bool filled);
void MCInterfaceGetPolySides(MCExecContext& ctxt, uinteger_t& r_sides);
void MCInterfaceSetPolySides(MCExecContext& ctxt, uinteger_t sides);
void MCInterfaceGetLineSize(MCExecContext& ctxt, uinteger_t& r_size);
void MCInterfaceSetLineSize(MCExecContext& ctxt, uinteger_t size);
void MCInterfaceGetRoundRadius(MCExecContext& ctxt, uinteger_t& r_radius);
void MCInterfaceSetRoundRadius(MCExecContext& ctxt, uinteger_t radius);
void MCInterfaceGetStartAngle(MCExecContext& ctxt, uinteger_t& r_radius);
void MCInterfaceSetStartAngle(MCExecContext& ctxt, uinteger_t radius);
void MCInterfaceGetArcAngle(MCExecContext& ctxt, uinteger_t& r_radius);
void MCInterfaceSetArcAngle(MCExecContext& ctxt, uinteger_t radius);
void MCInterfaceGetRoundEnds(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetRoundEnds(MCExecContext& ctxt, bool value);
void MCInterfaceGetDashes(MCExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_points);
void MCInterfaceSetDashes(MCExecContext& ctxt, uindex_t p_count, uinteger_t* p_points);

void MCInterfaceGetRecentCards(MCExecContext& ctxt, MCStringRef& r_cards);
void MCInterfaceGetRecentNames(MCExecContext& ctxt, MCStringRef& r_names);

void MCInterfaceGetEditBackground(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetEditBackground(MCExecContext& ctxt, bool value);

void MCInterfaceGetLockScreen(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetLockScreen(MCExecContext& ctxt, bool value);

void MCInterfaceGetAccentColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color);
void MCInterfaceSetAccentColor(MCExecContext& ctxt, const MCInterfaceNamedColor& color);
void MCInterfaceGetHiliteColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color);
void MCInterfaceSetHiliteColor(MCExecContext& ctxt, const MCInterfaceNamedColor& color);
void MCInterfaceGetLinkColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color);
void MCInterfaceSetLinkColor(MCExecContext& ctxt, const MCInterfaceNamedColor& color);
void MCInterfaceGetLinkHiliteColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color);
void MCInterfaceSetLinkHiliteColor(MCExecContext& ctxt, const MCInterfaceNamedColor& color);
void MCInterfaceGetLinkVisitedColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color);
void MCInterfaceSetLinkVisitedColor(MCExecContext& ctxt, const MCInterfaceNamedColor& color);
void MCInterfaceGetUnderlineLinks(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetUnderlineLinks(MCExecContext& ctxt, bool value);

void MCInterfaceGetSelectGroupedControls(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetSelectGroupedControls(MCExecContext& ctxt, bool value);

void MCInterfaceGetIcon(MCExecContext& ctxt, uinteger_t& r_icon);
void MCInterfaceSetIcon(MCExecContext& ctxt, uinteger_t icon);

void MCInterfaceGetAllowInlineInput(MCExecContext& ctxt, bool &r_value);
void MCInterfaceSetAllowInlineInput(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetDragDelta(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetDragDelta(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetStackFileType(MCExecContext& ctxt, MCStringRef& r_value);
void MCInterfaceSetStackFileType(MCExecContext& ctxt, MCStringRef p_value);
void MCInterfaceGetStackFileVersion(MCExecContext& ctxt, MCInterfaceStackFileVersion& r_value);
void MCInterfaceSetStackFileVersion(MCExecContext& ctxt, const MCInterfaceStackFileVersion& p_value);

void MCInterfaceGetIconMenu(MCExecContext& ctxt, MCStringRef& r_menu);
void MCInterfaceSetIconMenu(MCExecContext& ctxt, MCStringRef menu);
void MCInterfaceGetStatusIcon(MCExecContext& ctxt, uinteger_t& r_icon);
void MCInterfaceSetStatusIcon(MCExecContext& ctxt, uinteger_t icon);
void MCInterfaceGetStatusIconToolTip(MCExecContext& ctxt, MCStringRef& r_tooltip);
void MCInterfaceSetStatusIconToolTip(MCExecContext& ctxt, MCStringRef tooltip);
void MCInterfaceGetStatusIconMenu(MCExecContext& ctxt, MCStringRef& r_icon_menu);
void MCInterfaceSetStatusIconMenu(MCExecContext& ctxt, MCStringRef icon_menu);

void MCInterfaceGetProcessType(MCExecContext& ctxt, intenum_t& r_value);
void MCInterfaceSetProcessType(MCExecContext& ctxt, intenum_t value);
void MCInterfaceGetShowInvisibles(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetShowInvisibles(MCExecContext& ctxt, bool p_value);

// SN-2015-07-29: [[ Bug 15649 ]] The cursor can be empty - it is optional
void MCInterfaceGetCursor(MCExecContext& ctxt, uinteger_t *&r_value);
void MCInterfaceSetCursor(MCExecContext& ctxt, uinteger_t* p_value);
void MCInterfaceGetDefaultCursor(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetDefaultCursor(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetDefaultStack(MCExecContext& ctxt, MCStringRef& r_value);
void MCInterfaceSetDefaultStack(MCExecContext& ctxt, MCStringRef p_value);
void MCInterfaceGetDefaultMenubar(MCExecContext& ctxt, MCNameRef& r_value);
void MCInterfaceSetDefaultMenubar(MCExecContext& ctxt, MCNameRef p_value);
void MCInterfaceGetDragSpeed(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetDragSpeed(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetMoveSpeed(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetMoveSpeed(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetLockCursor(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetLockCursor(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetLockErrors(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetLockErrors(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetLockMenus(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetLockMenus(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetLockMessages(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetLockMessages(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetLockMoves(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetLockMoves(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetLockRecent(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetLockRecent(MCExecContext& ctxt, bool p_value);

void MCInterfaceGetIdleRate(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetIdleRate(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetIdleTicks(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetIdleTicks(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetBlinkRate(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetBlinkRate(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetRepeatRate(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetRepeatRate(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetRepeatDelay(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetRepeatDelay(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetTypeRate(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetTypeRate(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetSyncRate(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetSyncRate(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetEffectRate(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetEffectRate(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetDoubleDelta(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetDoubleDelta(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetDoubleTime(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetDoubleTime(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetTooltipDelay(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetTooltipDelay(MCExecContext& ctxt, uinteger_t p_value);

void MCInterfaceGetNavigationArrows(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetNavigationArrows(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetExtendKey(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetExtendKey(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetPointerFocus(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetPointerFocus(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetEmacsKeyBindings(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetEmacsKeyBindings(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetRaiseMenus(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetRaiseMenus(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetModifierRawKeys(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetModifierRawKeys(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetActivatePalettes(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetActivatePalettes(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetHidePalettes(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetHidePalettes(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetRaisePalettes(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetRaisePalettes(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetRaiseWindows(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetRaiseWindows(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetHideBackdrop(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetHideBackdrop(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetDontUseNavigationServices(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetDontUseNavigationServices(MCExecContext& ctxt, bool p_value);

void MCInterfaceGetProportionalThumbs(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetProportionalThumbs(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetSharedMemory(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetSharedMemory(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetScreenGamma(MCExecContext& ctxt, double& r_value);
void MCInterfaceSetScreenGamma(MCExecContext& ctxt, double p_value);
void MCInterfaceGetSelectionMode(MCExecContext& ctxt, intenum_t& r_value);
void MCInterfaceSetSelectionMode(MCExecContext& ctxt, intenum_t p_value);
void MCInterfaceGetSystemAppearance(MCExecContext& ctxt, intenum_t& r_value);
void MCInterfaceGetUseSystemWindowColor(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetUseSystemWindowColor(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetUseDesktopAppearance(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetUseDesktopAppearance(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetSelectionHandleColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color);
void MCInterfaceSetSelectionHandleColor(MCExecContext& ctxt, const MCInterfaceNamedColor& p_color);
void MCInterfaceGetWindowBoundingRect(MCExecContext& ctxt, MCRectangle& r_value);
void MCInterfaceSetWindowBoundingRect(MCExecContext& ctxt, MCRectangle p_value);
void MCInterfaceGetJpegQuality(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetJpegQuality(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetRelayerGroupedControls(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetRelayerGroupedControls(MCExecContext& ctxt, bool p_value);

void MCInterfaceGetBrush(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetBrush(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetEraser(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetEraser(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetSpray(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetSpray(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetCentered(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetCentered(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetGrid(MCExecContext& ctxt, bool& r_value);
void MCInterfaceSetGrid(MCExecContext& ctxt, bool p_value);
void MCInterfaceGetGridSize(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetGridSize(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetSlices(MCExecContext& ctxt, uinteger_t& r_value);
void MCInterfaceSetSlices(MCExecContext& ctxt, uinteger_t p_value);
void MCInterfaceGetBeepLoudness(MCExecContext& ctxt, integer_t& r_value);
void MCInterfaceSetBeepLoudness(MCExecContext& ctxt, integer_t p_value);
void MCInterfaceGetBeepPitch(MCExecContext& ctxt, integer_t& r_value);
void MCInterfaceSetBeepPitch(MCExecContext& ctxt, integer_t p_value);
void MCInterfaceGetBeepDuration(MCExecContext& ctxt, integer_t& r_value);
void MCInterfaceSetBeepDuration(MCExecContext& ctxt, integer_t p_value);
void MCInterfaceGetBeepSound(MCExecContext& ctxt, MCStringRef& r_value);
void MCInterfaceSetBeepSound(MCExecContext& ctxt, MCStringRef p_value);
void MCInterfaceGetTool(MCExecContext& ctxt, MCStringRef& r_value);
void MCInterfaceSetTool(MCExecContext& ctxt, MCStringRef p_value);

void MCInterfaceGetScreenRect(MCExecContext& ctxt, bool p_working, bool p_effective, MCRectangle& r_value);
void MCInterfaceGetScreenRects(MCExecContext& ctxt, bool p_working, bool p_effective, MCStringRef& r_value);

void MCInterfaceEvalHelpStackAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCInterfaceEvalHomeStackAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCInterfaceEvalSelectedObjectAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCInterfaceEvalTopStackAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCInterfaceEvalClickStackAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);

MCStack *MCInterfaceTryToEvalStackFromString(MCStringRef p_data);
bool MCInterfaceStringCouldBeStack(MCStringRef p_string);

void MCInterfaceEvalMouseStackAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCInterfaceEvalClickFieldAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCInterfaceEvalSelectedFieldAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCInterfaceEvalSelectedImageAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCInterfaceEvalFoundFieldAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCInterfaceEvalMouseControlAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCInterfaceEvalFocusedObjectAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCInterfaceEvalBinaryStackAsObject(MCExecContext& ctxt, MCStringRef p_data, MCObjectPtr& r_object);
void MCInterfaceEvalDefaultStackAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCInterfaceEvalStackOfStackByName(MCExecContext& ctxt, MCObjectPtr p_parent, MCNameRef p_name, MCObjectPtr& r_stack);
void MCInterfaceEvalStackOfStackById(MCExecContext& ctxt, MCObjectPtr p_parent, uinteger_t p_id, MCObjectPtr& r_stack);
void MCInterfaceEvalStackByValue(MCExecContext& ctxt, MCValueRef p_value, MCObjectPtr& r_stack);
void MCInterfaceEvalSubstackOfStackByName(MCExecContext& ctxt, MCObjectPtr p_parent, MCNameRef p_name, MCObjectPtr& r_stack);
void MCInterfaceEvalSubstackOfStackById(MCExecContext& ctxt, MCObjectPtr p_parent, uinteger_t p_id, MCObjectPtr& r_stack);
void MCInterfaceEvalAudioClipOfStackByOrdinal(MCExecContext& ctxt, MCObjectPtr p_stack, uinteger_t p_ordinal_type, MCObjectPtr& r_clip);
void MCInterfaceEvalAudioClipOfStackById(MCExecContext& ctxt, MCObjectPtr p_stack, uinteger_t p_id, MCObjectPtr& r_clip);
void MCInterfaceEvalAudioClipOfStackByName(MCExecContext& ctxt, MCObjectPtr p_stack, MCNameRef p_name, MCObjectPtr& r_clip);
void MCInterfaceEvalVideoClipOfStackByOrdinal(MCExecContext& ctxt, MCObjectPtr p_stack, uinteger_t p_ordinal_type, MCObjectPtr& r_clip);
void MCInterfaceEvalVideoClipOfStackById(MCExecContext& ctxt, MCObjectPtr p_stack, uinteger_t p_id, MCObjectPtr& r_clip);
void MCInterfaceEvalVideoClipOfStackByName(MCExecContext& ctxt, MCObjectPtr p_stack, MCNameRef p_name, MCObjectPtr& r_clip);
void MCInterfaceEvalBackgroundOfStackByOrdinal(MCExecContext& ctxt, MCObjectPtr p_stack, Chunk_term p_ordinal_type, MCObjectPtr& r_bg);
void MCInterfaceEvalBackgroundOfStackById(MCExecContext& ctxt, MCObjectPtr p_stack, uinteger_t p_id, MCObjectPtr& r_bg);
void MCInterfaceEvalBackgroundOfStackByName(MCExecContext& ctxt, MCObjectPtr p_stack, MCNameRef p_name, MCObjectPtr& r_bg);
void MCInterfaceEvalStackWithBackgroundByOrdinal(MCExecContext& ctxt, MCObjectPtr p_stack, Chunk_term p_ordinal_type, MCObjectPtr& r_stack);
void MCInterfaceEvalStackWithBackgroundById(MCExecContext& ctxt, MCObjectPtr p_stack, uinteger_t p_id, MCObjectPtr& r_stack);
void MCInterfaceEvalStackWithBackgroundByName(MCExecContext& ctxt, MCObjectPtr p_stack, MCNameRef p_name, MCObjectPtr& r_stack);
void MCInterfaceEvalCardOfStackByOrdinal(MCExecContext& ctxt, MCObjectPtr p_stack, bool p_marked, Chunk_term p_ordinal_type, MCObjectPtr& r_card);
void MCInterfaceEvalThisCardOfStack(MCExecContext& ctxt, MCObjectPtr p_stack, MCObjectPtr& r_card);
void MCInterfaceEvalCardOfStackById(MCExecContext& ctxt, MCObjectPtr p_stack, bool p_marked, uinteger_t p_id, MCObjectPtr& r_card);
void MCInterfaceEvalCardOfStackByName(MCExecContext& ctxt, MCObjectPtr p_stack, bool p_marked, MCNameRef p_name, MCObjectPtr& r_card);
void MCInterfaceEvalCardOfBackgroundByOrdinal(MCExecContext& ctxt, MCObjectPtr p_background, bool p_marked, Chunk_term p_ordinal_type, MCObjectPtr& r_card);
void MCInterfaceEvalCardOfBackgroundById(MCExecContext& ctxt, MCObjectPtr p_background, bool p_marked, uinteger_t p_id, MCObjectPtr& r_card);
void MCInterfaceEvalCardOfBackgroundByName(MCExecContext& ctxt, MCObjectPtr p_background, bool p_marked, MCNameRef p_name, MCObjectPtr& r_card);
void MCInterfaceEvalGroupOfCardByOrdinal(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_parent_type, Chunk_term p_ordinal_type, MCObjectPtr& r_group);
void MCInterfaceEvalGroupOfCardById(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_parent_type, uinteger_t p_id, MCObjectPtr& r_group);
void MCInterfaceEvalGroupOfCardByName(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_parent_type, MCNameRef p_name, MCObjectPtr& r_group);
void MCInterfaceEvalGroupOfCardOrStackById(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_parent_type, uinteger_t p_id, MCObjectPtr& r_group);
void MCInterfaceEvalGroupOfGroupByOrdinal(MCExecContext& ctxt, MCObjectPtr p_group, Chunk_term p_ordinal_type, MCObjectPtr& r_group);
void MCInterfaceEvalGroupOfGroupById(MCExecContext& ctxt, MCObjectPtr p_group, uinteger_t p_id, MCObjectPtr& r_group);
void MCInterfaceEvalGroupOfGroupByName(MCExecContext& ctxt, MCObjectPtr p_group, MCNameRef p_name, MCObjectPtr& r_group);
void MCInterfaceEvalMenubarAsObject(MCExecContext& ctxt, MCObjectPtr& r_menubar);
void MCInterfaceEvalObjectOfGroupByOrdinal(MCExecContext& ctxt, MCObjectPtr p_group, Chunk_term p_object_type, Chunk_term p_ordinal_type, MCObjectPtr& r_object);
void MCInterfaceEvalObjectOfGroupById(MCExecContext& ctxt, MCObjectPtr p_group, Chunk_term p_object_type, uinteger_t p_id, MCObjectPtr& r_object);
void MCInterfaceEvalObjectOfGroupByName(MCExecContext& ctxt, MCObjectPtr p_group, Chunk_term p_object_type, MCNameRef p_name, MCObjectPtr& r_object);
void MCInterfaceEvalObjectOfCardByOrdinal(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_object_type, Chunk_term p_parent_type, Chunk_term p_ordinal_type, MCObjectPtr& r_object);
void MCInterfaceEvalObjectOfCardById(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_object_type, Chunk_term p_parent_type, uinteger_t p_id, MCObjectPtr& r_object);
void MCInterfaceEvalObjectOfCardOrStackById(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_object_type, Chunk_term p_parent_type, uinteger_t p_id, MCObjectPtr& r_object);
void MCInterfaceEvalObjectOfCardByName(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_object_type, Chunk_term p_parent_type, MCNameRef p_name, MCObjectPtr& r_object);

void MCInterfaceEvalStackOfObject(MCExecContext& ctxt, MCObjectPtr p_object, MCObjectPtr& r_object);
void MCInterfaceEvalStackWithOptionalBackground(MCExecContext& ctxt, MCObjectPtr p_object, MCObjectPtr& r_object);

void MCInterfaceMarkObject(MCExecContext& ctxt, MCObjectPtr p_object, Boolean wholechunk, MCMarkedText& r_mark);
void MCInterfaceMarkContainer(MCExecContext& ctxt, MCObjectPtr p_container, Boolean wholechunk, MCMarkedText& r_mark);
void MCInterfaceMarkFunction(MCExecContext& ctxt, MCObjectPtr p_object, Functions p_function, bool p_whole_chunk, MCMarkedText& r_mark);
void MCInterfaceMarkCharsOfField(MCExecContext& ctxt, MCObjectPtr t_field, MCCRef *character, MCMarkedText &x_mark);

void MCInterfaceEvalTextOfContainer(MCExecContext& ctxt, MCObjectPtr p_container, MCStringRef &r_text);

void MCInterfaceExecMarkCard(MCExecContext& ctxt, MCObjectPtr t_object);
void MCInterfaceExecUnmarkCard(MCExecContext& ctxt, MCObjectPtr t_object);
void MCInterfaceExecMarkCardsConditional(MCExecContext& ctxt, MCExpression *p_where);
void MCInterfaceExecMarkAllCards(MCExecContext& ctxt);
void MCInterfaceExecUnmarkCardsConditional(MCExecContext& ctxt, MCExpression *p_where);
void MCInterfaceExecUnmarkAllCards(MCExecContext& ctxt);
void MCInterfaceExecMarkFind(MCExecContext& ctxt, Find_mode p_mode, MCStringRef p_needle, MCChunk *p_field);
void MCInterfaceExecUnmarkFind(MCExecContext& ctxt, Find_mode p_mode, MCStringRef p_needle, MCChunk *p_field);

void MCInterfaceExecRelayer(MCExecContext& ctxt, int p_relation, MCObjectPtr p_source, uinteger_t p_layer);
void MCInterfaceExecRelayerRelativeToControl(MCExecContext& ctxt, int p_relation, MCObjectPtr p_source, MCObjectPtr p_target);
void MCInterfaceExecRelayerRelativeToOwner(MCExecContext& ctxt, int p_relation, MCObjectPtr p_source);

void MCInterfaceExecResolveImageById(MCExecContext& ctxt, MCObject *p_object, uinteger_t p_id);
void MCInterfaceExecResolveImageByName(MCExecContext& ctxt, MCObject *p_object, MCStringRef p_name);

void MCInterfaceGetPixelScale(MCExecContext& ctxt, double &r_scale);
void MCInterfaceSetPixelScale(MCExecContext& ctxt, double p_scale);
void MCInterfaceGetSystemPixelScale(MCExecContext& ctxt, double &r_scale);
void MCInterfaceSetUsePixelScaling(MCExecContext& ctxt, bool p_setting);
void MCInterfaceGetUsePixelScaling(MCExecContext& ctxt, bool &r_setting);
void MCInterfaceGetScreenPixelScale(MCExecContext& ctxt, double& r_scale);
void MCInterfaceGetScreenPixelScales(MCExecContext& ctxt, uindex_t& r_count, double*& r_scale);

void MCInterfaceExecGoBackInWidget(MCExecContext& ctxt, MCWidget *p_widget);
void MCInterfaceExecGoForwardInWidget(MCExecContext& ctxt, MCWidget *p_widget);
void MCInterfaceExecLaunchUrlInWidget(MCExecContext& ctxt, MCStringRef p_url, MCWidget *p_widget);
void MCInterfaceExecDoInWidget(MCExecContext& ctxt, MCStringRef p_script, MCWidget *p_widget);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_INTERFACE_FUNCTIONS__
