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

#include "image.h"
#include "globals.h"
#include "inputstate.h"
#include "dispatch.h"
#include "stack.h"

#include "w32dc.h"
#include "w32dnd.h"
#include "w32-clipboard.h"

#include "graphics_util.h"

///////////////////////////////////////////////////////////////////////////////

static inline OXTPoint OXTPointFromWin32POINT(const POINT &p_point)
{
	return OXTPointMake(p_point.x, p_point.y);
}

static inline OXTPoint OXTPointFromWin32POINT(const POINTL &p_point)
{
	return OXTPointMake(p_point.x, p_point.y);
}

///////////////////////////////////////////////////////////////////////////////
//
//  Actions and Effects
//

// OXT-Beyond: the effect was compared with the engine's own numbers. COPY is 1
// there and MOVE is 2, here it is the other way round, so that "the dragAction" was
// "move" in dragEnd when the other program had copied, and "copy" when it had moved.
OXTDragAction OXTWin32DragActionFromEffect(DWORD p_effect)
{
	if ((p_effect & DROPEFFECT_COPY) != 0)
		return DRAG_ACTION_COPY;
	if ((p_effect & DROPEFFECT_MOVE) != 0)
		return DRAG_ACTION_MOVE;
	if ((p_effect & DROPEFFECT_LINK) != 0)
		return DRAG_ACTION_LINK;
	return DRAG_ACTION_NONE;
}

DWORD OXTWin32DragEffectFromAction(OXTDragAction p_action, DWORD p_allowed_effects)
{
	switch (p_action)
	{
	case DRAG_ACTION_NONE:
		return DROPEFFECT_NONE;
	case DRAG_ACTION_MOVE:
		return (p_allowed_effects & DROPEFFECT_MOVE) != 0 ? DROPEFFECT_MOVE : DROPEFFECT_COPY;
	case DRAG_ACTION_LINK:
		return (p_allowed_effects & DROPEFFECT_LINK) != 0 ? DROPEFFECT_LINK : DROPEFFECT_COPY;
	default:
		return DROPEFFECT_COPY;
	}
}

///////////////////////////////////////////////////////////////////////////////
//
//  Drag-Drop Implementation
//

DropSource::DropSource(void)
{
	m_references = 0;
}

HRESULT DropSource::QueryInterface(REFIID p_iid, void** r_interface)
{
	if (IsEqualIID(p_iid, IID_IUnknown) || IsEqualIID(p_iid, IID_IDropSource))
	{
		*r_interface = this;
		AddRef();
		return S_OK;
	}
	
	*r_interface = NULL;
	return E_NOINTERFACE;
}

ULONG DropSource::AddRef(void)
{
	return ++m_references;
}

ULONG DropSource::Release(void)
{
	if (--m_references == 0)
	{
		delete this;
		return 0;
	}

	return m_references;
}

HRESULT DropSource::QueryContinueDrag(BOOL p_escape_pressed, DWORD p_key_state)
{
	if (p_escape_pressed)
		return DRAGDROP_S_CANCEL;

	if ((p_key_state & MK_LBUTTON) == 0)
		return DRAGDROP_S_DROP;

	return S_OK;
}

HRESULT DropSource::GiveFeedback(DWORD p_effect)
{
	return DRAGDROP_S_USEDEFAULTCURSORS;
}

// SN-2014-07-11: [[ Bug 12769 ]] Update the signature - the non-implemented UIDC dodragdrop was called otherwise
OXTDragAction OXTScreenDC::dodragdrop(Window w, OXTDragActionSet p_allowed_actions, OXTImage *p_image, const OXTPoint* p_image_offset)
{
	bool t_success;
	t_success = true;

	DropSource *t_drop_source;
	t_drop_source = NULL;
	if (t_success)
	{
		t_drop_source = new (nothrow) DropSource;
		if (t_drop_source != NULL)
			t_drop_source -> AddRef();
		else
			t_success = false;
	}
	
	// Get the IDataObject from the dragboard. Because we need one for the
	// COM drag-and-drop API, we call the method that forces one to be
	// created if it does not yet exist.
	//
	// It is held here until the drag is over: when it is over a window of ours,
	// the script there may change what is on the dragboard.
	IDataObject* t_transfer_data = NULL;
	{
		OXTAutoRefcounted<OXTWin32RawClipboardItem> t_item =
			static_cast<OXTWin32RawClipboardItem*>(OXTClipboard::GetSystemDragboard()->GetRawClipboard()->GetItemAtIndex(0));
		if (t_item != NULL)
			t_transfer_data = t_item->GetDataObject();
		if (t_transfer_data != NULL)
			t_transfer_data->AddRef();
		else
			t_success = false;
	}

	IDragSourceHelper *t_source_helper;
	t_source_helper = NULL;
	if (t_success && p_image != NULL)
	{
		p_image -> openimage();

		if (CoCreateInstance(CLSID_DragDropHelper, NULL, CLSCTX_INPROC_SERVER, __uuidof(IDragSourceHelper), (void **)&t_source_helper) == S_OK)
		{
			OXTAutoDataRef t_dib;
			p_image -> converttodragimage(&t_dib);
			if (*t_dib != nil)
			{
				const void *t_data;
				t_data = (const void *)OXTDataGetBytePtr(*t_dib);
				
				HDC t_dc;
				t_dc = GetDC(static_cast<OXTScreenDC *>(OXTscreen) -> getinvisiblewindow());

				HBITMAP t_drag_bitmap;
				t_drag_bitmap = CreateDIBitmap(t_dc, (BITMAPINFOHEADER *)t_data, CBM_INIT, ((char *)t_data) + ((BITMAPINFOHEADER *)t_data) -> biSize, (BITMAPINFO *)t_data, DIB_RGB_COLORS);

				ReleaseDC(static_cast<OXTScreenDC *>(OXTscreen) -> getinvisiblewindow(), t_dc);

				if (t_drag_bitmap != NULL)
				{
					SHDRAGIMAGE t_drag_image;
					t_drag_image . sizeDragImage . cx = ((BITMAPINFOHEADER *)t_data) -> biWidth;
					t_drag_image . sizeDragImage . cy = -((BITMAPINFOHEADER *)t_data) -> biHeight; 
					t_drag_image . ptOffset . x = p_image_offset -> x;
					t_drag_image . ptOffset . y = p_image_offset -> y;
					t_drag_image . hbmpDragImage = t_drag_bitmap;
					t_drag_image . crColorKey = 0x010101;

					// The bitmap is the helper's then, unless this fails.
					if (FAILED(t_source_helper -> InitializeFromBitmap(&t_drag_image, t_transfer_data)))
						DeleteObject(t_drag_bitmap);
				}
			}
		}

		p_image -> closeimage();
	}

	OXTDragAction t_action;
	t_action = DRAG_ACTION_NONE;
	if (t_success)
	{
		DWORD t_allowed_effects;
		t_allowed_effects = 0;
		if ((p_allowed_actions & DRAG_ACTION_COPY) != 0)
			t_allowed_effects |= DROPEFFECT_COPY;
		if ((p_allowed_actions & DRAG_ACTION_MOVE) != 0)
			t_allowed_effects |= DROPEFFECT_MOVE;
		if ((p_allowed_actions & DRAG_ACTION_LINK) != 0)
			t_allowed_effects |= DROPEFFECT_LINK;

		DWORD t_effect = DROPEFFECT_NONE;
		if (DoDragDrop(t_transfer_data, t_drop_source, t_allowed_effects, &t_effect) == DRAGDROP_S_DROP)
			t_action = OXTWin32DragActionFromEffect(t_effect);
	}

	if (t_source_helper != NULL)
		t_source_helper -> Release();

	if (t_transfer_data != NULL)
		t_transfer_data -> Release();

	if (t_drop_source != NULL)
		t_drop_source -> Release();

	return t_action;
}

///////////////////////////////////////////////////////////////////////////////

bool CDropTarget::m_helper_created = false;
uint4 CDropTarget::m_helper_references = 0;
IDropTargetHelper *CDropTarget::m_helper = NULL;

/*initialize drop target*/
CDropTarget::CDropTarget()
{
	m_refs = 1;
	dropstack = NULL;

	m_helper_references += 1;
}

void CDropTarget::setstack(OXTStack *whichstack)
{
	dropstack = whichstack;
}

CDropTarget::~CDropTarget()
{
	m_helper_references -= 1;
	if (m_helper != NULL && m_helper_references == 0)
	{
		m_helper -> Release();
		m_helper = NULL;
		m_helper_created = false;
	}
}

/*query interface*/
STDMETHODIMP
CDropTarget::QueryInterface(REFIID iid, void FAR* FAR* ppv)
{
	if (iid == IID_IUnknown || iid == IID_IDropTarget)
	{
		*ppv = this;
		AddRef();
		return NOERROR;
	}
	*ppv = NULL;
	return ResultFromScode(E_NOINTERFACE);
}

STDMETHODIMP_(ULONG) CDropTarget::AddRef(void)
{
	return ++m_refs;
}

STDMETHODIMP_(ULONG) CDropTarget::Release(void)
{
	if (--m_refs == 0)
	{
		delete this;
		return 0;
	}
	return m_refs;
}

// The window of the stack. There is none when the stack has been closed, which one
// of its own handlers may do while something is dragged across it.
Window CDropTarget::getwindow(void) const
{
	return dropstack != NULL ? dropstack -> getw() : NULL;
}

static uint4 keystate_to_modifierstate(DWORD p_key_state)
{
	uint4 t_modifier_state;
	t_modifier_state = 0;

	if ((p_key_state & MK_CONTROL) != 0)
		t_modifier_state |= MS_CONTROL;
	if ((p_key_state & MK_SHIFT) != 0)
		t_modifier_state |= MS_SHIFT;
	if ((p_key_state & MK_ALT) != 0)
		t_modifier_state |= MS_MOD1;

	return t_modifier_state;
}

STDMETHODIMP CDropTarget::DragEnter(LPDATAOBJECT pDataObj, DWORD grfKeyState,
                                    POINTL pt, LPDWORD pdwEffect)
{
	if (getwindow() == NULL)
	{
		*pdwEffect = DROPEFFECT_NONE;
		return S_OK;
	}

	if (!m_helper_created && m_helper == NULL)
	{
		if (CoCreateInstance(CLSID_DragDropHelper, NULL, CLSCTX_INPROC_SERVER, IID_IDropTargetHelper, (void **)&m_helper) != S_OK)
			m_helper = NULL;

		m_helper_created = true;
	}

	if (m_helper != NULL)
		m_helper -> DragEnter((HWND)getwindow() -> handle . window, pDataObj, (POINT *)&pt, *pdwEffect);

	// Place the data object onto the dragboard
	OXTWin32RawClipboardCommon* t_raw_clipboard = static_cast<OXTWin32RawClipboardCommon*>(OXTClipboard::GetSystemDragboard()->GetRawClipboard());
	t_raw_clipboard->SetToIDataObject(pDataObj);

	uint4 t_old_modifierstate;
	t_old_modifierstate = OXTInputGetModifiers();

	OXTInputSetModifiers(keystate_to_modifierstate(grfKeyState));

	OXTdispatcher -> wmdragenter(getwindow());
	*pdwEffect = DROPEFFECT_NONE;

	OXTInputSetModifiers(t_old_modifierstate);

	return S_OK;
}

STDMETHODIMP CDropTarget::DragOver(DWORD grfKeyState, POINTL pt,
                                   LPDWORD pdwEffect)
{
	if (m_helper != NULL)
		m_helper -> DragOver((POINT *)&pt, *pdwEffect);

	OXTDragAction t_action;
	t_action = dragmove(grfKeyState, pt);

	*pdwEffect = OXTWin32DragEffectFromAction(t_action, *pdwEffect);

	return S_OK;
}

STDMETHODIMP CDropTarget::DragLeave()
{
	if (m_helper != NULL)
		m_helper -> DragLeave();

	dragleave();

	return S_OK;
}

STDMETHODIMP CDropTarget::Drop(LPDATAOBJECT pDataObj, DWORD grfKeyState,
                               POINTL pt, LPDWORD pdwEffect)
{
	if (m_helper != NULL)
		m_helper -> Drop(pDataObj, (POINT *)&pt, *pdwEffect);

	// (What the stack answers to this last move makes no difference to the drop)
	dragmove(grfKeyState, pt);

	// A stack that is closed by now takes nothing
	if (getwindow() == NULL)
	{
		dragleave();
		*pdwEffect = DROPEFFECT_NONE;
		return S_OK;
	}

	uint4 t_old_modifierstate;
	t_old_modifierstate = OXTInputGetModifiers();

	OXTInputSetModifiers(keystate_to_modifierstate(grfKeyState));

	OXTDragAction t_action;
	t_action = OXTdispatcher -> wmdragdrop(getwindow());

	OXTInputSetModifiers(t_old_modifierstate);

	*pdwEffect = OXTWin32DragEffectFromAction(t_action, *pdwEffect);

	return S_OK;
}

// What is dragged is here now
OXTDragAction CDropTarget::dragmove(DWORD p_key_state, POINTL p_point)
{
	if (getwindow() == NULL)
		return DRAG_ACTION_NONE;

	ScreenToClient((HWND)getwindow() -> handle . window, (POINT *)&p_point);

	uint4 t_old_modifierstate;
	t_old_modifierstate = OXTInputGetModifiers();

	OXTInputSetModifiers(keystate_to_modifierstate(p_key_state));

	// IM-2014-05-06: [[ Bug 12319 ]] Convert screen to logical coords
	OXTPoint t_mouseloc;
	t_mouseloc = OXTscreen->screentologicalpoint(OXTPointFromWin32POINT(p_point));

	OXTDragAction t_action;
	t_action = OXTdispatcher -> wmdragmove(getwindow(), t_mouseloc . x, t_mouseloc . y);

	OXTInputSetModifiers(t_old_modifierstate);

	return t_action;
}

// It is here no longer
void CDropTarget::dragleave(void)
{
	OXTdispatcher -> wmdragleave(getwindow());

	// Remove the data object from the dragboard
	OXTWin32RawClipboardCommon* t_raw_clipboard = static_cast<OXTWin32RawClipboardCommon*>(OXTClipboard::GetSystemDragboard()->GetRawClipboard());
	t_raw_clipboard->SetToIDataObject(NULL);
}
