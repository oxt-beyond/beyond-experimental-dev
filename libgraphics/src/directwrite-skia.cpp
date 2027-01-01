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

#include "graphics.h"
#include "graphics-internal.h"

#include <algorithm>
#include <atomic>
#include <map>
#include <string>
#include <vector>
#include <cwctype>

#include <dwrite.h>

#include <SkFont.h>
#include <SkGraphics.h>
#include <SkTypeface.h>
#include <SkTypeface_win.h>
#include <SkTypeface_win_dw.h>

#pragma comment(lib, "DWrite")

////////////////////////////////////////////////////////////////////////////////

// Class implementing the DirectWrite renderer interface
template <class Callback>
class OXTGDWRenderer : 
	public IDWriteTextRenderer
{
public:

	OXTGDWRenderer(Callback p_callback) :
		m_callback(p_callback)
	{
	}

	// IUnknown
	STDMETHOD_(ULONG, AddRef)();
	STDMETHOD_(ULONG, Release)();
	STDMETHOD(QueryInterface)(REFIID, void**);

	// IDWritePixelSnapping
	STDMETHOD(GetCurrentTransform)(void*, DWRITE_MATRIX*);
	STDMETHOD(GetPixelsPerDip)(void*, FLOAT*);
	STDMETHOD(IsPixelSnappingDisabled)(void*, BOOL*);

	// IDWriteTextRenderer
	STDMETHOD(DrawGlyphRun)(void*, FLOAT, FLOAT, DWRITE_MEASURING_MODE, const DWRITE_GLYPH_RUN*, const DWRITE_GLYPH_RUN_DESCRIPTION*, IUnknown*);
	STDMETHOD(DrawInlineObject)(void*, FLOAT, FLOAT, IDWriteInlineObject*, BOOL, BOOL, IUnknown*);
	STDMETHOD(DrawStrikethrough)(void*, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH*, IUnknown*);
	STDMETHOD(DrawUnderline)(void*, FLOAT, FLOAT, const DWRITE_UNDERLINE*, IUnknown*);

private:

	std::atomic<ULONG> m_refcount = 1;
	Callback m_callback;
};

////////////////////////////////////////////////////////////////////////////////

template <class Callback>
STDMETHODIMP_(ULONG) OXTGDWRenderer<Callback>::AddRef()
{
	return ++m_refcount;
}

template <class Callback>
STDMETHODIMP_(ULONG) OXTGDWRenderer<Callback>::Release()
{
	ULONG t_remaining = --m_refcount;
	if (t_remaining == 0)
		delete this;

	return t_remaining;
}

template <class Callback>
STDMETHODIMP OXTGDWRenderer<Callback>::QueryInterface(REFIID riid, void** ppvObject)
{
	if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWritePixelSnapping) || riid == __uuidof(IDWriteTextRenderer))
	{
		*ppvObject = this;
		return S_OK;
	}

	// Not a recognised interface
	return E_NOINTERFACE;
}

template <class Callback>
STDMETHODIMP OXTGDWRenderer<Callback>::GetCurrentTransform(void* context, DWRITE_MATRIX* transform)
{
	// Get the graphics context
	OXTGContextRef t_context = static_cast<OXTGContextRef>(context);

	// Get the transform used for drawing
	OXTGAffineTransform t_transform = OXTGContextGetDeviceTransform(t_context);

	// Translate to the DirectWrite matrix format
	transform->m11 = t_transform.a;
	transform->m12 = t_transform.b;
	transform->m21 = t_transform.c;
	transform->m22 = t_transform.d;
	transform->dx  = t_transform.tx;
	transform->dy  = t_transform.ty;

	return S_OK;
}

template <class Callback>
STDMETHODIMP OXTGDWRenderer<Callback>::GetPixelsPerDip(void* context, FLOAT* pixelsPerDip)
{
	// Get the graphics context
	OXTGContextRef t_context = static_cast<OXTGContextRef>(context);

	// Get the transform being used for drawing
	OXTGAffineTransform t_transform = OXTGContextGetDeviceTransform(t_context);
	
	// The scale factor can be derived from the transform
	*pixelsPerDip = sqrt((t_transform.a*t_transform.a
						+ t_transform.b*t_transform.b
						+ t_transform.c*t_transform.c
						+ t_transform.d*t_transform.d) / 2);
	
	return S_OK;
}

template <class Callback>
STDMETHODIMP OXTGDWRenderer<Callback>::IsPixelSnappingDisabled(void* context, BOOL* isDisabled)
{
	// DirectWrite recommends this be enabled unless there is a good reason to disable it
	*isDisabled = TRUE;
	return S_OK;
}

template <class Callback>
STDMETHODIMP OXTGDWRenderer<Callback>::DrawGlyphRun(void* context, FLOAT baselineOriginX, FLOAT baselineOriginY, DWRITE_MEASURING_MODE measuringMode, const DWRITE_GLYPH_RUN* glyphRun, const DWRITE_GLYPH_RUN_DESCRIPTION* glyphRunDescription, IUnknown* clientDrawingEffect)
{
	// Forward to the callback
	m_callback(baselineOriginX, baselineOriginY, measuringMode, glyphRun, glyphRunDescription);
	return S_OK;
}

template <class Callback>
STDMETHODIMP OXTGDWRenderer<Callback>::DrawInlineObject(void* context, FLOAT originX, FLOAT originY, IDWriteInlineObject* inlineObject, BOOL isSideways, BOOL isRightToLeft, IUnknown* clientDrawingEffect)
{
	// Ignored
	return S_OK;
}

template <class Callback>
STDMETHODIMP OXTGDWRenderer<Callback>::DrawStrikethrough(void* context, FLOAT baselineOriginX, FLOAT baselineOriginY, const DWRITE_STRIKETHROUGH* strikethrough, IUnknown* clientDrawingEffect)
{
	// Ignored
	return S_OK;
}

template <class Callback>
STDMETHODIMP OXTGDWRenderer<Callback>::DrawUnderline(void* context, FLOAT baselineOriginX, FLOAT baselineOriginY, const DWRITE_UNDERLINE* underline, IUnknown* clientDrawingRect)
{
	// Ignored
	return S_OK;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the key that names a custom font collection to DirectWrite.
// The factory keeps every collection it has made under its key and gives
// the same one back when CreateCustomFontCollection is passed that key
// again, without asking the loader. The key was the address of the list of
// font files alone, and each font file loaded or unloaded makes a new list
// and frees the old one, so a new list could be made at the address of one
// freed before: DirectWrite then gave back that list's collection, without
// the font files loaded since or with those unloaded since. Which addresses
// came back varied from run to run, and so did what the IDE's code font
// was drawn with once its sixteen font files were loaded: Source Code Pro,
// a bolder face of it (a collection from before the regular face was
// loaded), or another font altogether (one from before any of its faces
// were). The serial makes every key new.
struct OXTGDWFontCollectionKey
{
	uint64_t serial;
	OXTProperListRef files;
};

class OXTGDWFontCollectionLoader :
	public IDWriteFontCollectionLoader
{
public:
	// IUnknown
	STDMETHOD_(ULONG, AddRef)();
	STDMETHOD_(ULONG, Release)();
	STDMETHOD(QueryInterface)(REFIID, void**);

	// IDWriteFontCollectionLoader
	STDMETHOD(CreateEnumeratorFromKey)(IDWriteFactory* factory, void const* collectionKey, UINT32 collectionKeySize, IDWriteFontFileEnumerator** fontFileEnumerator);

private:
	std::atomic<ULONG> m_refcount = 1;
};

class OXTGDWFontFileEnumerator :
	public IDWriteFontFileEnumerator
{
public:
	OXTGDWFontFileEnumerator(IDWriteFactory *factory, OXTProperListRef files);
	~OXTGDWFontFileEnumerator();

	// IUnknown
	STDMETHOD_(ULONG, AddRef)();
	STDMETHOD_(ULONG, Release)();
	STDMETHOD(QueryInterface)(REFIID, void**);

	// IDWriteFontFileEnumerator
	STDMETHOD(MoveNext)(BOOL* hasCurrentFile);
	STDMETHOD(GetCurrentFontFile)(IDWriteFontFile** fontFile);

private:
	OXTProperListRef m_files;
	uindex_t m_file_index;

	IDWriteFontFile *m_current_file;
	IDWriteFactory *m_factory;
	std::atomic<ULONG> m_refcount = 1;
};

////////////////////////////////////////////////////////////////////////////////

// IUnknown
STDMETHODIMP_(ULONG) OXTGDWFontCollectionLoader::AddRef()
{
	return ++m_refcount;
}

STDMETHODIMP_(ULONG) OXTGDWFontCollectionLoader::Release()
{
	ULONG t_remaining = --m_refcount;
	if (t_remaining == 0)
		delete this;

	return t_remaining;
}

STDMETHODIMP OXTGDWFontCollectionLoader::QueryInterface(REFIID riid, void **ppvObject)
{
	if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWriteFontCollectionLoader))
	{
		*ppvObject = this;
		return S_OK;
	}

	return E_NOINTERFACE;
}

// IDWriteFontCollectionLoader
STDMETHODIMP OXTGDWFontCollectionLoader::CreateEnumeratorFromKey(IDWriteFactory* factory, void const* collectionKey, UINT32 collectionKeySize, IDWriteFontFileEnumerator** fontFileEnumerator)
{
	if (collectionKey == nil || collectionKeySize != sizeof(OXTGDWFontCollectionKey))
		return E_INVALIDARG;

	OXTProperListRef t_font_files = static_cast<OXTGDWFontCollectionKey const*>(collectionKey)->files;
	OXTAssert(OXTValueGetTypeCode(t_font_files) == kOXTValueTypeCodeProperList);

	OXTGDWFontFileEnumerator *t_enum = new(std::nothrow) OXTGDWFontFileEnumerator(factory, t_font_files);
	if (t_enum == nil)
		return E_OUTOFMEMORY;

	*fontFileEnumerator = t_enum;
	return S_OK;
}

////////////////////////////////////////////////////////////////////////////////

OXTGDWFontFileEnumerator::OXTGDWFontFileEnumerator(IDWriteFactory *p_factory, OXTProperListRef p_files)
{
	m_current_file = nil;

	m_factory = p_factory;
	p_factory->AddRef();

	m_files = OXTValueRetain(p_files);
	m_file_index = 0;
}

OXTGDWFontFileEnumerator::~OXTGDWFontFileEnumerator()
{
	m_factory->Release();
	OXTValueRelease(m_files);

	if (m_current_file != nil)
		m_current_file->Release();
}

// IUnknown
STDMETHODIMP_(ULONG) OXTGDWFontFileEnumerator::AddRef()
{
	return ++m_refcount;
}

STDMETHODIMP_(ULONG) OXTGDWFontFileEnumerator::Release()
{
	ULONG t_remaining = --m_refcount;
	if (t_remaining == 0)
		delete this;

	return t_remaining;
}

STDMETHODIMP OXTGDWFontFileEnumerator::QueryInterface(REFIID riid, void **ppvObject)
{
	if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWriteFontFileEnumerator))
	{
		*ppvObject = this;
		return S_OK;
	}

	return E_NOINTERFACE;
}

// IDWriteFontFileEnumerator
STDMETHODIMP OXTGDWFontFileEnumerator::MoveNext(BOOL *r_has_current_file)
{
	if (m_file_index >= OXTProperListGetLength(m_files))
	{
		*r_has_current_file = FALSE;
		return S_OK;
	}

	OXTStringRef t_fname;
	t_fname = static_cast<OXTStringRef>(OXTProperListFetchElementAtIndex(m_files, m_file_index));

	OXTAssert(OXTValueGetTypeCode(t_fname) == kOXTValueTypeCodeString);

	OXTAutoStringRefAsUTF16String t_utf16_fname;
	if (!t_utf16_fname.Lock(t_fname))
		return E_OUTOFMEMORY;

	IDWriteFontFile *t_font_file = nil;

	HRESULT t_result;
	t_result = m_factory->CreateFontFileReference(t_utf16_fname.Ptr(), NULL, &t_font_file);

	if (!SUCCEEDED(t_result))
		return t_result;

	m_file_index++;

	if (m_current_file != nil)
		m_current_file->Release();

	m_current_file = t_font_file;
	*r_has_current_file = TRUE;

	return t_result;
}

STDMETHODIMP OXTGDWFontFileEnumerator::GetCurrentFontFile(IDWriteFontFile **r_current_file)
{
	if (m_current_file == nil)
		return E_FAIL;

	*r_current_file = m_current_file;
	m_current_file->AddRef();

	return S_OK;
}

////////////////////////////////////////////////////////////////////////////////

// Factory object for creating DirectWrite objects
static IDWriteFactory* s_DWFactory = nil;

// Custom loader for non-system fonts
static IDWriteFontCollectionLoader* s_DWFontCollectionLoader = nil;
// Custom font collection
static IDWriteFontCollection* s_DWFontCollection = nil;
// Set of custom fonts used by loader
static OXTProperListRef s_FontFiles = nil;

// GDI interoperation object
static IDWriteGdiInterop* s_GdiInterop = nil;

// DirectWrite text analyser object
static IDWriteTextAnalyzer* s_DWTextAnalyzer = nil;

void OXTGPlatformInitialize(void)
{
	bool t_success = true;

	// Create the DirectWrite factory object
	if (t_success)
		t_success = SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&s_DWFactory)));

	// Create the GDI interoperation object
	if (t_success)
		t_success = SUCCEEDED(s_DWFactory->GetGdiInterop(&s_GdiInterop));

	// Create the DirectWrite text analyser
	if (t_success)
		t_success = SUCCEEDED(s_DWFactory->CreateTextAnalyzer(&s_DWTextAnalyzer));

	if (t_success)
		t_success = nil != (s_DWFontCollectionLoader = new(std::nothrow) OXTGDWFontCollectionLoader());

	if (t_success)
		t_success = SUCCEEDED(s_DWFactory->RegisterFontCollectionLoader(s_DWFontCollectionLoader));

	if (t_success)
		s_FontFiles = OXTValueRetain(kOXTEmptyProperList);
}

static void OXTGDWTypefacesForget(void);

void OXTGPlatformFinalize(void)
{
	// The faces that are kept for text to come are of the factory and of the collections
	OXTGDWTypefacesForget();

	// Release the custom font list
	if (s_FontFiles)
		OXTValueRelease(s_FontFiles);
	s_FontFiles = nil;

	// Release the custom font collection
	if (s_DWFontCollection)
		s_DWFontCollection->Release();
	s_DWFontCollection = nil;

	// Release the custom font loader
	if (s_DWFontCollectionLoader)
	{
		s_DWFactory->UnregisterFontCollectionLoader(s_DWFontCollectionLoader);
		s_DWFontCollectionLoader->Release();
		s_DWFontCollectionLoader = nil;
	}

	// Release the text analyser
	if (s_DWTextAnalyzer)
		s_DWTextAnalyzer->Release();
	s_DWTextAnalyzer = nil;
	
	// Release the GDI interop object
	if (s_GdiInterop)
		s_GdiInterop->Release();
	s_GdiInterop = nil;

	// Release the DirectWrite factory object
	if (s_DWFactory)
		s_DWFactory->Release();
	s_DWFactory = nil;
}

////////////////////////////////////////////////////////////////////////////////

static void OXTGDWFacesForget(void);

bool OXTGDWSetFontFiles(OXTProperListRef p_files)
{
	// A key never used before (OXTGDWFontCollectionKey): cleared first, so
	// that the bytes DirectWrite compares hold no padding left from before
	static uint64_t s_collection_serial = 0;
	OXTGDWFontCollectionKey t_key;
	OXTMemoryClear(&t_key, sizeof(t_key));
	t_key.serial = ++s_collection_serial;
	t_key.files = p_files;

	IDWriteFontCollection *t_new_collection = nil;
	if (!SUCCEEDED(s_DWFactory->CreateCustomFontCollection(s_DWFontCollectionLoader, &t_key, sizeof(t_key), &t_new_collection)))
		return false;

	OXTValueAssign(s_FontFiles, p_files);

	if (s_DWFontCollection)
		s_DWFontCollection->Release();

	s_DWFontCollection = t_new_collection;

	// The faces by name (below) are of the collections before, and so are the typefaces.
	// What is kept of a font file holds the file, which whoever takes it out of use may
	// want to write anew or delete
	OXTGDWFacesForget();
	OXTGDWTypefacesForget();

	return true;
}

bool OXTGFontAddPlatformFileResource(OXTStringRef p_file)
{
	uindex_t t_offset;
	if (OXTProperListFirstIndexOfElement(s_FontFiles, p_file, 0, t_offset))
		/* Font file already in collection */
		return true;

	OXTAutoProperListRef t_files;
	if (!OXTProperListMutableCopy(s_FontFiles, &t_files))
		return false;

	if (!OXTProperListPushElementOntoBack(*t_files, p_file))
		return false;

	return OXTGDWSetFontFiles(*t_files);
}

bool OXTGFontRemovePlatformFileResource(OXTStringRef p_file)
{
	uindex_t t_offset;
	if (!OXTProperListFirstIndexOfElement(s_FontFiles, p_file, 0, t_offset))
		/* Font file not in collection */
		return true;

	OXTAutoProperListRef t_files;
	if (!OXTProperListMutableCopy(s_FontFiles, &t_files))
		return false;

	if (!OXTProperListRemoveElement(*t_files, t_offset))
		return false;

	return OXTGDWSetFontFiles(*t_files);
}

////////////////////////////////////////////////////////////////////////////////

static bool OXTGDWGetDefaultLocalizedString(IDWriteLocalizedStrings *p_strings, OXTStringRef &r_string)
{
	UINT32 t_index = 0;
	BOOL t_found = FALSE;
	if (!SUCCEEDED(p_strings->FindLocaleName(L"en-us", &t_index, &t_found)))
		return false;

	// Fallback to first name in list
	if (!t_found)
		t_index = 0;

	UINT32 t_name_length;
	if (!SUCCEEDED(p_strings->GetStringLength(t_index, &t_name_length)))
		return false;

	OXTAutoArray<WCHAR> t_buffer;
	if (!t_buffer.New(t_name_length + 1))
		return false;
	if (!SUCCEEDED(p_strings->GetString(t_index, t_buffer.Ptr(), t_name_length + 1)))
		return false;

	return OXTStringCreateWithWString(t_buffer.Ptr(), r_string);
}

static bool OXTGDWAddCollectionFontsToList(IDWriteFontCollection *p_collection, OXTProperListRef p_list)
{
	if (p_collection == nil)
		return true;

	bool t_success = true;

	UINT32 t_count;
	t_count = p_collection->GetFontFamilyCount();

	for (uint32_t i = 0; t_success && i < t_count; i++)
	{
		IDWriteFontFamily *t_family = nil;
		t_success = SUCCEEDED(p_collection->GetFontFamily(i, &t_family));

		IDWriteLocalizedStrings *t_names = nil;
		if (t_success)
			t_success = SUCCEEDED(t_family->GetFamilyNames(&t_names));

		OXTAutoStringRef t_name;
		if (t_success)
			t_success = OXTGDWGetDefaultLocalizedString(t_names, &t_name);

		if (t_success)
			t_success = OXTProperListPushElementOntoBack(p_list, *t_name);

		if (t_names != nil)
			t_names->Release();
		if (t_family != nil)
			t_family->Release();
	}

	return t_success;
}

bool OXTGFontGetPlatformFontList(OXTProperListRef &r_fonts)
{
	bool t_success = true;

	OXTAutoProperListRef t_fonts;
	t_success = OXTProperListCreateMutable(&t_fonts);

	IDWriteFontCollection *t_system_collection = nil;
	if (t_success)
		t_success = SUCCEEDED(s_DWFactory->GetSystemFontCollection(&t_system_collection));
	if (t_success)
		t_success = OXTGDWAddCollectionFontsToList(t_system_collection, *t_fonts);

	if (t_success && s_DWFontCollection != nil)
		t_success = OXTGDWAddCollectionFontsToList(s_DWFontCollection, *t_fonts);

	if (t_success)
		r_fonts = t_fonts.Take();

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: font faces by name (neville, openxtalk.org p=27108; LiveCode
//   bugs 21804 and 10650). DirectWrite groups a family's faces by weight,
//   width and slant, so its families are "Arial" and "Segoe UI", where GDI
//   (and a Mac) also know "Arial Black" and "Segoe UI Light". A textFont of
//   such a name found no DirectWrite family, and CreateTextFormat drew it in
//   the default font, while the engine measured lines with GDI's metrics of
//   the face. A name that is no DirectWrite family is now looked up as a
//   face: by its full name ("Segoe UI Light Italic"), by its family and face
//   names ("Bahnschrift SemiLight SemiCondensed"), or as a GDI family name
//   ("Arial Black"), choosing the face closest to the weight and slant asked
//   for. A name that is a DirectWrite family is drawn as before.

enum OXTGDWFaceNameKind
{
	kOXTGDWFaceNameFull,       // the face's full name, or its family and face names
	kOXTGDWFaceNameGdiFamily,  // the GDI (Win32) family name of the face
};

struct OXTGDWFaceEntry
{
	std::wstring key;         // the name, in lower case
	std::wstring name;        // the name, as the font gives it
	OXTGDWFaceNameKind kind;
	std::wstring family;      // the DirectWrite family
	std::wstring gdi_family;  // the GDI family, empty if the font gives none
	DWRITE_FONT_WEIGHT weight;
	DWRITE_FONT_STRETCH stretch;
	DWRITE_FONT_STYLE style;
	bool custom;              // in the collection of loaded font files
};

struct OXTGDWResolvedFace
{
	bool found;
	std::wstring family;
	DWRITE_FONT_WEIGHT weight;
	DWRITE_FONT_STRETCH stretch;
	DWRITE_FONT_STYLE style;
	bool custom;
};

// DWRITE_INFORMATIONAL_STRING_FULL_NAME, which an older SDK's dwrite.h
// can leave out; a Windows that does not know it says the string does not
// exist, and the face is found by its family and face names instead
static const DWRITE_INFORMATIONAL_STRING_ID kOXTGDWInformationalStringFullName = (DWRITE_INFORMATIONAL_STRING_ID)16;

static std::vector<OXTGDWFaceEntry> *s_DWFaces = nil;
static std::map<std::wstring, OXTGDWResolvedFace> *s_DWResolvedFaces = nil;

// The width of the face each HFONT the engine made for a face name was made
// for, where it is not normal (OXTGFontSetPlatformFaceStretch). A LOGFONT has
// no width: a condensed face whose GDI family is its DirectWrite family
// ("Bahnschrift Condensed" where a font names its GDI family "Bahnschrift")
// reaches OXTGDWTextFormatFromHFONT as the family, and drew at normal width.
static std::map<HFONT, DWRITE_FONT_STRETCH> *s_DWFaceStretches = nil;

void OXTGFontSetPlatformFaceStretch(void *p_hfont, int32_t p_stretch)
{
	if (p_hfont == nil)
		return;
	HFONT t_hfont = static_cast<HFONT>(p_hfont);
	if (p_stretch == DWRITE_FONT_STRETCH_NORMAL || p_stretch < DWRITE_FONT_STRETCH_ULTRA_CONDENSED || p_stretch > DWRITE_FONT_STRETCH_ULTRA_EXPANDED)
	{
		if (s_DWFaceStretches != nil)
			s_DWFaceStretches->erase(t_hfont);
		return;
	}
	if (s_DWFaceStretches == nil)
		s_DWFaceStretches = new std::map<HFONT, DWRITE_FONT_STRETCH>;
	(*s_DWFaceStretches)[t_hfont] = static_cast<DWRITE_FONT_STRETCH>(p_stretch);
}

int32_t OXTGFontGetPlatformFaceStretch(void *p_hfont)
{
	if (p_hfont == nil || s_DWFaceStretches == nil)
		return DWRITE_FONT_STRETCH_NORMAL;
	auto t_stretch = s_DWFaceStretches->find(static_cast<HFONT>(p_hfont));
	if (t_stretch == s_DWFaceStretches->end())
		return DWRITE_FONT_STRETCH_NORMAL;
	return t_stretch->second;
}

static void OXTGDWFacesForget(void)
{
	delete s_DWFaces;
	s_DWFaces = nil;
	delete s_DWResolvedFaces;
	s_DWResolvedFaces = nil;
}

static std::wstring OXTGDWLowerCase(const std::wstring &p_string)
{
	std::wstring t_lower(p_string);
	for (size_t i = 0; i < t_lower.size(); i++)
		t_lower[i] = (wchar_t)towlower(t_lower[i]);
	return t_lower;
}

static bool OXTGDWLocalizedString(IDWriteLocalizedStrings *p_strings, std::wstring &r_string)
{
	if (p_strings == nil || p_strings->GetCount() == 0)
		return false;

	UINT32 t_index = 0;
	BOOL t_found = FALSE;
	if (!SUCCEEDED(p_strings->FindLocaleName(L"en-us", &t_index, &t_found)) || !t_found)
		t_index = 0;

	UINT32 t_length = 0;
	if (!SUCCEEDED(p_strings->GetStringLength(t_index, &t_length)))
		return false;

	std::vector<WCHAR> t_buffer(t_length + 1);
	if (!SUCCEEDED(p_strings->GetString(t_index, t_buffer.data(), t_length + 1)))
		return false;

	r_string.assign(t_buffer.data(), t_length);
	return !r_string.empty();
}

static bool OXTGDWInformationalString(IDWriteFont *p_font, DWRITE_INFORMATIONAL_STRING_ID p_id, std::wstring &r_string)
{
	IDWriteLocalizedStrings *t_strings = nil;
	BOOL t_exists = FALSE;
	if (!SUCCEEDED(p_font->GetInformationalStrings(p_id, &t_strings, &t_exists)) || !t_exists)
	{
		if (t_strings != nil)
			t_strings->Release();
		return false;
	}
	bool t_success = OXTGDWLocalizedString(t_strings, r_string);
	t_strings->Release();
	return t_success;
}

static void OXTGDWAddFacesOfCollection(IDWriteFontCollection *p_collection, bool p_custom, std::vector<OXTGDWFaceEntry> &x_faces)
{
	if (p_collection == nil)
		return;

	UINT32 t_family_count = p_collection->GetFontFamilyCount();
	for (UINT32 i = 0; i < t_family_count; i++)
	{
		IDWriteFontFamily *t_family = nil;
		if (!SUCCEEDED(p_collection->GetFontFamily(i, &t_family)))
			continue;

		std::wstring t_family_name;
		IDWriteLocalizedStrings *t_family_names = nil;
		if (SUCCEEDED(t_family->GetFamilyNames(&t_family_names)))
		{
			OXTGDWLocalizedString(t_family_names, t_family_name);
			t_family_names->Release();
		}

		UINT32 t_font_count = t_family->GetFontCount();
		for (UINT32 j = 0; !t_family_name.empty() && j < t_font_count; j++)
		{
			IDWriteFont *t_font = nil;
			if (!SUCCEEDED(t_family->GetFont(j, &t_font)))
				continue;

			// A face DirectWrite makes bolder or slants itself is no face
			// of the font's own
			if (t_font->GetSimulations() == DWRITE_FONT_SIMULATIONS_NONE)
			{
				OXTGDWFaceEntry t_entry;
				t_entry.family = t_family_name;
				t_entry.weight = t_font->GetWeight();
				t_entry.stretch = t_font->GetStretch();
				t_entry.style = t_font->GetStyle();
				t_entry.custom = p_custom;
				OXTGDWInformationalString(t_font, DWRITE_INFORMATIONAL_STRING_WIN32_FAMILY_NAMES, t_entry.gdi_family);

				std::wstring t_face_name;
				IDWriteLocalizedStrings *t_face_names = nil;
				if (SUCCEEDED(t_font->GetFaceNames(&t_face_names)))
				{
					OXTGDWLocalizedString(t_face_names, t_face_name);
					t_face_names->Release();
				}

				std::wstring t_full_name;
				if (OXTGDWInformationalString(t_font, kOXTGDWInformationalStringFullName, t_full_name))
				{
					t_entry.kind = kOXTGDWFaceNameFull;
					t_entry.name = t_full_name;
					t_entry.key = OXTGDWLowerCase(t_full_name);
					x_faces.push_back(t_entry);
				}

				if (!t_face_name.empty())
				{
					t_entry.kind = kOXTGDWFaceNameFull;
					t_entry.name = t_family_name + L" " + t_face_name;
					t_entry.key = OXTGDWLowerCase(t_entry.name);
					x_faces.push_back(t_entry);
				}

				if (!t_entry.gdi_family.empty())
				{
					t_entry.kind = kOXTGDWFaceNameGdiFamily;
					t_entry.name = t_entry.gdi_family;
					t_entry.key = OXTGDWLowerCase(t_entry.gdi_family);
					x_faces.push_back(t_entry);
				}
			}

			t_font->Release();
		}

		t_family->Release();
	}
}

static std::vector<OXTGDWFaceEntry> &OXTGDWFaces(void)
{
	if (s_DWFaces == nil)
	{
		s_DWFaces = new std::vector<OXTGDWFaceEntry>;

		// The loaded font files' faces first, as their families are found
		// first (OXTGDWTextFormatFromHFONT)
		OXTGDWAddFacesOfCollection(s_DWFontCollection, true, *s_DWFaces);

		IDWriteFontCollection *t_system = nil;
		if (s_DWFactory != nil && SUCCEEDED(s_DWFactory->GetSystemFontCollection(&t_system)))
		{
			OXTGDWAddFacesOfCollection(t_system, false, *s_DWFaces);
			t_system->Release();
		}
	}
	return *s_DWFaces;
}

static bool OXTGDWCollectionHasFamily(IDWriteFontCollection *p_collection, const WCHAR *p_name)
{
	if (p_collection == nil)
		return false;
	UINT32 t_index = 0;
	BOOL t_found = FALSE;
	return SUCCEEDED(p_collection->FindFamilyName(p_name, &t_index, &t_found)) && t_found;
}

static bool OXTGDWIsFamily(const WCHAR *p_name)
{
	if (OXTGDWCollectionHasFamily(s_DWFontCollection, p_name))
		return true;

	IDWriteFontCollection *t_system = nil;
	if (s_DWFactory == nil || !SUCCEEDED(s_DWFactory->GetSystemFontCollection(&t_system)))
		return false;
	bool t_found = OXTGDWCollectionHasFamily(t_system, p_name);
	t_system->Release();
	return t_found;
}

// The weight and slant asked for: the engine's plain weight is 500, which
// is the regular face's (OXTGDWTextFormatFromHFONT)
static int OXTGDWWeightDistance(DWRITE_FONT_WEIGHT p_weight, int p_wanted)
{
	if (p_wanted == DWRITE_FONT_WEIGHT_MEDIUM || p_wanted == 0)
		p_wanted = DWRITE_FONT_WEIGHT_NORMAL;
	int t_distance = (int)p_weight - p_wanted;
	return t_distance < 0 ? -t_distance : t_distance;
}

// The face a name that is no DirectWrite family names, for the weight and
// slant asked for; found is false for a family and for a name no face has.
// The answers are kept until the loaded font files change.
static OXTGDWResolvedFace OXTGDWResolveFace(const WCHAR *p_name, int p_weight, bool p_italic)
{
	OXTGDWResolvedFace t_none;
	t_none.found = false;
	t_none.weight = DWRITE_FONT_WEIGHT_NORMAL;
	t_none.stretch = DWRITE_FONT_STRETCH_NORMAL;
	t_none.style = DWRITE_FONT_STYLE_NORMAL;
	t_none.custom = false;

	if (p_name == nil || *p_name == 0 || s_DWFactory == nil)
		return t_none;

	std::wstring t_key = OXTGDWLowerCase(p_name);
	wchar_t t_request[32];
	swprintf(t_request, 32, L"\x1f%d\x1f%d", p_weight, p_italic ? 1 : 0);
	std::wstring t_cache_key = t_key + t_request;

	if (s_DWResolvedFaces == nil)
		s_DWResolvedFaces = new std::map<std::wstring, OXTGDWResolvedFace>;
	auto t_cached = s_DWResolvedFaces->find(t_cache_key);
	if (t_cached != s_DWResolvedFaces->end())
		return t_cached->second;

	OXTGDWResolvedFace t_result = t_none;
	if (!OXTGDWIsFamily(p_name))
	{
		std::vector<OXTGDWFaceEntry> &t_faces = OXTGDWFaces();
		const OXTGDWFaceEntry *t_best = nil;

		// A face by its own name
		for (size_t i = 0; t_best == nil && i < t_faces.size(); i++)
			if (t_faces[i].kind == kOXTGDWFaceNameFull && t_faces[i].key == t_key)
				t_best = &t_faces[i];

		if (t_best != nil)
		{
			t_result.found = true;
			t_result.family = t_best->family;
			t_result.weight = t_best->weight;
			t_result.stretch = t_best->stretch;
			t_result.style = t_best->style;
			t_result.custom = t_best->custom;
			// A bold or italic textStyle is added to a face that is not
			// already as bold or as slanted
			if (p_weight >= DWRITE_FONT_WEIGHT_SEMI_BOLD && t_result.weight < DWRITE_FONT_WEIGHT_SEMI_BOLD)
				t_result.weight = DWRITE_FONT_WEIGHT_BOLD;
			if (p_italic && t_result.style == DWRITE_FONT_STYLE_NORMAL)
				t_result.style = DWRITE_FONT_STYLE_ITALIC;
		}
		else
		{
			// A GDI family: its face closest to the slant, then the weight
			int t_best_score = 0;
			for (size_t i = 0; i < t_faces.size(); i++)
			{
				if (t_faces[i].kind != kOXTGDWFaceNameGdiFamily || t_faces[i].key != t_key)
					continue;
				bool t_italic = t_faces[i].style != DWRITE_FONT_STYLE_NORMAL;
				int t_score = (t_italic == p_italic ? 0 : 10000) + OXTGDWWeightDistance(t_faces[i].weight, p_weight);
				if (t_best == nil || t_score < t_best_score)
				{
					t_best = &t_faces[i];
					t_best_score = t_score;
				}
			}
			if (t_best != nil)
			{
				t_result.found = true;
				t_result.family = t_best->family;
				t_result.weight = t_best->weight;
				t_result.stretch = t_best->stretch;
				t_result.style = t_best->style;
				t_result.custom = t_best->custom;
				if (p_italic && t_result.style == DWRITE_FONT_STYLE_NORMAL)
					t_result.style = DWRITE_FONT_STYLE_ITALIC;
			}
		}
	}

	(*s_DWResolvedFaces)[t_cache_key] = t_result;
	return t_result;
}

bool OXTGFontResolvePlatformFaceName(OXTStringRef p_name, int32_t p_weight, bool p_italic, OXTStringRef &r_gdi_family, int32_t &r_weight, bool &r_italic, int32_t &r_stretch)
{
	OXTAutoStringRefAsWString t_name;
	if (!t_name.Lock(p_name))
		return false;

	if (s_DWFactory == nil || OXTGDWIsFamily(*t_name))
		return false;

	OXTGDWResolvedFace t_face = OXTGDWResolveFace(*t_name, p_weight, p_italic);
	if (!t_face.found)
		return false;

	// The GDI family of the face found, for GDI's metrics of it
	std::wstring t_key = OXTGDWLowerCase(*t_name);
	std::vector<OXTGDWFaceEntry> &t_faces = OXTGDWFaces();
	for (size_t i = 0; i < t_faces.size(); i++)
	{
		const OXTGDWFaceEntry &t_entry = t_faces[i];
		if (t_entry.key != t_key || t_entry.gdi_family.empty())
			continue;
		if (!OXTStringCreateWithWString(t_entry.gdi_family.c_str(), r_gdi_family))
			return false;
		r_weight = t_face.weight;
		r_italic = t_face.style != DWRITE_FONT_STYLE_NORMAL;
		r_stretch = t_face.stretch;
		return true;
	}
	return false;
}

bool OXTGFontGetPlatformFaceList(OXTProperListRef &r_names)
{
	OXTAutoProperListRef t_names;
	if (!OXTProperListCreateMutable(&t_names))
		return false;

	if (s_DWFactory != nil)
	{
		std::vector<OXTGDWFaceEntry> &t_faces = OXTGDWFaces();
		for (size_t i = 0; i < t_faces.size(); i++)
		{
			OXTAutoStringRef t_family, t_name;
			if (!OXTStringCreateWithWString(t_faces[i].family.c_str(), &t_family) ||
				!OXTProperListPushElementOntoBack(*t_names, *t_family) ||
				!OXTStringCreateWithWString(t_faces[i].name.c_str(), &t_name) ||
				!OXTProperListPushElementOntoBack(*t_names, *t_name))
				return false;
		}
	}

	r_names = t_names.Take();
	return true;
}

bool OXTGFontGetPlatformFaceStyles(OXTStringRef p_name, OXTProperListRef &r_styles)
{
	OXTAutoProperListRef t_styles;
	if (!OXTProperListCreateMutable(&t_styles))
		return false;

	OXTAutoStringRefAsWString t_name;
	if (!t_name.Lock(p_name))
		return false;

	if (s_DWFactory != nil)
	{
		// The family the name is, or the family of the face it names
		std::wstring t_family = *t_name;
		if (!OXTGDWIsFamily(*t_name))
		{
			OXTGDWResolvedFace t_face = OXTGDWResolveFace(*t_name, DWRITE_FONT_WEIGHT_MEDIUM, false);
			t_family = t_face.found ? t_face.family : std::wstring();
		}

		IDWriteFontCollection *t_system = nil;
		s_DWFactory->GetSystemFontCollection(&t_system);
		IDWriteFontCollection *t_collections[2] = { s_DWFontCollection, t_system };
		bool t_done = false;
		for (int c = 0; !t_done && !t_family.empty() && c < 2; c++)
		{
			IDWriteFontCollection *t_collection = t_collections[c];
			UINT32 t_index = 0;
			BOOL t_found = FALSE;
			if (t_collection == nil ||
				!SUCCEEDED(t_collection->FindFamilyName(t_family.c_str(), &t_index, &t_found)) || !t_found)
				continue;

			IDWriteFontFamily *t_dw_family = nil;
			if (!SUCCEEDED(t_collection->GetFontFamily(t_index, &t_dw_family)))
				continue;
			t_done = true;

			std::vector<std::wstring> t_seen;
			UINT32 t_count = t_dw_family->GetFontCount();
			for (UINT32 j = 0; j < t_count; j++)
			{
				IDWriteFont *t_font = nil;
				if (!SUCCEEDED(t_dw_family->GetFont(j, &t_font)))
					continue;
				std::wstring t_face_name;
				IDWriteLocalizedStrings *t_face_names = nil;
				if (t_font->GetSimulations() == DWRITE_FONT_SIMULATIONS_NONE &&
					SUCCEEDED(t_font->GetFaceNames(&t_face_names)))
				{
					OXTGDWLocalizedString(t_face_names, t_face_name);
					t_face_names->Release();
				}
				t_font->Release();

				bool t_new = !t_face_name.empty();
				for (size_t k = 0; t_new && k < t_seen.size(); k++)
					t_new = t_seen[k] != t_face_name;
				if (!t_new)
					continue;
				t_seen.push_back(t_face_name);

				OXTAutoStringRef t_style;
				if (!OXTStringCreateWithWString(t_face_name.c_str(), &t_style) ||
					!OXTProperListPushElementOntoBack(*t_styles, *t_style))
				{
					t_dw_family->Release();
					if (t_system != nil)
						t_system->Release();
					return false;
				}
			}
			t_dw_family->Release();
		}
		if (t_system != nil)
			t_system->Release();
	}

	r_styles = t_styles.Take();
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// Creates a DirectWrite text format object from an HFONT
static IDWriteTextFormat* OXTGDWTextFormatFromHFONT(HFONT p_hfont, OXTGFloat p_size)
{
	// Get the LOGFONT information for the given HFONT
	// Note that we don't trust the height from this as it is the cell height, not "normal" height
	LOGFONTW t_logfont;
	GetObjectW(p_hfont, sizeof(LOGFONTW), &t_logfont);

	// Extract the important parameters
	// Note: same weight values in GDI and DirectWrite
	DWRITE_FONT_WEIGHT t_font_weight = static_cast<DWRITE_FONT_WEIGHT>(t_logfont.lfWeight);

	// OXT-Beyond: the engine's plain weight is "medium" (OXTFW_MEDIUM, the
	// weight of FA_DEFAULT_STYLE), and engine/src/w32flst.cpp's weighttable
	// puts it in the LOGFONT as FW_MEDIUM, 500, not FW_NORMAL, 400. GDI
	// never minded: a GDI family has a regular and a bold face at most, and
	// both 400 and 500 choose the regular one, which is the face whose
	// metrics the engine reads (w32flst.cpp's GetTextMetricsW).
	// DirectWrite groups every weight of a family, so where a family has a
	// face of weight 500 it drew plain text in that face: Source Code Pro
	// Medium in the Script Editor once the IDE had loaded all fourteen of
	// its files, a heavier face than the regular one macOS and Linux draw
	// (lnxflst.cpp asks Pango for its normal weight for anything up to
	// OXTFW_MEDIUM). Plain text asks DirectWrite for the regular weight.
	// No textStyle asks for 500 by any other name ("medium" is plain), and
	// every other weight is asked for as before, so the Light, Semibold
	// and Black faces stay where "light", "demibold" and "ultrabold" find
	// them.
	if (t_font_weight == DWRITE_FONT_WEIGHT_MEDIUM)
		t_font_weight = DWRITE_FONT_WEIGHT_NORMAL;

	DWRITE_FONT_STRETCH t_font_stretch = DWRITE_FONT_STRETCH_NORMAL;
	// OXT-Beyond: the width of the face the HFONT was made for, which its
	// LOGFONT cannot say (OXTGFontSetPlatformFaceStretch)
	if (s_DWFaceStretches != nil)
	{
		auto t_stretch = s_DWFaceStretches->find(p_hfont);
		if (t_stretch != s_DWFaceStretches->end())
			t_font_stretch = t_stretch->second;
	}
	FLOAT t_font_size = p_size;
	DWRITE_FONT_STYLE t_font_style = DWRITE_FONT_STYLE_NORMAL;
	if (t_logfont.lfItalic)
		t_font_style = DWRITE_FONT_STYLE_ITALIC;
	else if (t_logfont.lfOrientation > 0)
		t_font_style = DWRITE_FONT_STYLE_OBLIQUE;

	// Create the text format object
	IDWriteTextFormat* t_format = nil;
	// First try custom font collection, then fall back to system collection
	if (s_DWFontCollection != nil)
	{
		UINT32 t_index = 0;
		BOOL t_found = FALSE;

		s_DWFontCollection->FindFamilyName(t_logfont.lfFaceName, &t_index, &t_found);
		if (t_found && SUCCEEDED(s_DWFactory->CreateTextFormat(t_logfont.lfFaceName, s_DWFontCollection, t_font_weight, t_font_style, t_font_stretch, t_font_size, L"en-us", &t_format)))
			return t_format;
	}

	// OXT-Beyond: a name that is no family, a face's (OXTGDWResolveFace)
	if (!OXTGDWCollectionHasFamily(s_DWFontCollection, t_logfont.lfFaceName))
	{
		OXTGDWResolvedFace t_face = OXTGDWResolveFace(t_logfont.lfFaceName, t_logfont.lfWeight, t_logfont.lfItalic != 0);
		if (t_face.found &&
			SUCCEEDED(s_DWFactory->CreateTextFormat(t_face.family.c_str(), t_face.custom ? s_DWFontCollection : nil, t_face.weight, t_face.style, t_face.stretch, t_font_size, L"en-us", &t_format)))
			return t_format;
	}

	if (!SUCCEEDED(s_DWFactory->CreateTextFormat(t_logfont.lfFaceName, nil, t_font_weight, t_font_style, t_font_stretch, t_font_size, L"en-us", &t_format)))
		return nil;

	return t_format;
}

// OXT-Beyond: the typefaces of the font faces that text was drawn with last, the newest
// first. Each run of text had a new one. But what Skia has made of a letter it keeps for its
// typeface, so that no text found a letter of the one before: each was made anew each time,
// and what was kept of 2,048 runs, about 7 MB, was kept for nothing.
static std::vector<sk_sp<DWriteFontTypeface>> *s_DWTypefaces = nil;
static const size_t kOXTGDWTypefacesKept = 64;

static void OXTGDWTypefacesForget(void)
{
	if (s_DWTypefaces == nil)
		return;

	delete s_DWTypefaces;
	s_DWTypefaces = nil;
	SkGraphics::PurgeFontCache();
}

// The typeface of a font face, or nothing when none can be made of it. (DirectWrite gives
// the same object each time for a face that is in use, and one that is kept here is)
static sk_sp<DWriteFontTypeface> OXTGDWTypefaceOfFontFace(IDWriteFontFace *p_face)
{
	if (s_DWTypefaces == nil)
		s_DWTypefaces = new std::vector<sk_sp<DWriteFontTypeface>>;

	std::vector<sk_sp<DWriteFontTypeface>> &t_kept = *s_DWTypefaces;
	for (size_t i = 0; i < t_kept.size(); i++)
	{
		if (t_kept[i]->fDWriteFontFace.get() != p_face)
			continue;
		std::rotate(t_kept.begin(), t_kept.begin() + i, t_kept.begin() + i + 1);
		return t_kept.front();
	}

	// Map from font face to font (requires the font collection containing the font)
	// Search the custom collection for the font
	IDWriteFont* t_font = nil;
	if (s_DWFontCollection != nil)
		s_DWFontCollection->GetFontFromFontFace(p_face, &t_font);

	if (t_font == nil)
	{
		// Fallback to checking system font collection
		IDWriteFontCollection *t_sys_collection = nil;
		s_DWFactory->GetSystemFontCollection(&t_sys_collection);
		if (t_sys_collection != nil)
		{
			t_sys_collection->GetFontFromFontFace(p_face, &t_font);
			t_sys_collection->Release();
		}
	}

	// Get the family from the font
	IDWriteFontFamily* t_family = nil;
	if (t_font != nil)
		t_font->GetFontFamily(&t_family);

	// Create a Skia typeface from the DirectWrite font face
	sk_sp<DWriteFontTypeface> t_typeface;
	if (t_family != nil)
		t_typeface.reset(DWriteFontTypeface::Create(s_DWFactory, p_face, t_font, t_family));

	// Clean up the DirectWrite resources
	if (t_family != nil)
		t_family->Release();
	if (t_font != nil)
		t_font->Release();

	if (t_typeface != nullptr)
	{
		if (t_kept.size() == kOXTGDWTypefacesKept)
			t_kept.pop_back();
		t_kept.insert(t_kept.begin(), t_typeface);
	}
	return t_typeface;
}

// Creates an SkPaint from a DirectWrite font face
static inline bool OXTGSkPaintFromDWFontFace(IDWriteFontFace* p_face, FLOAT p_emsize, const OXTGAffineTransform& p_transform, SkPaint& x_paint)
{
	sk_sp<DWriteFontTypeface> t_typeface = OXTGDWTypefaceOfFontFace(p_face);
	if (t_typeface == nullptr)
		return false;

	// Configure the paint for text rendering.
	// Both LCD font smoothing and embedded bitmap rendering are enable
	x_paint.setTypeface(t_typeface);
	x_paint.setLCDRenderText(true);
	x_paint.setEmbeddedBitmapText(true);

	// Set the size, converting device independent pixels (DIPs) to points
	x_paint.setTextSize(p_emsize);

	// Set the transform we're using
	SkMatrix t_matrix;
	OXTGAffineTransformToSkMatrix(p_transform, t_matrix);
	x_paint.setTextMatrix(&t_matrix);
	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTGFloat __OXTGContextMeasurePlatformText(OXTGContextRef self, const unichar_t *p_text, uindex_t p_length, const OXTGFont &p_font, const OXTGAffineTransform &p_transform)
{
	// Calculated width
	FLOAT t_width = 0.0f;
	
	// Create a text format object describing the font
	IDWriteTextFormat* t_format = OXTGDWTextFormatFromHFONT(static_cast<HFONT>(p_font.fid), p_font.size);
    if (t_format != nullptr)
    {
	    // Create a text layout for the string and this font
	    IDWriteTextLayout* t_layout = nil;
	    if (SUCCEEDED(s_DWFactory->CreateTextLayout(p_text, p_length / sizeof(unichar_t), t_format, INFINITY, INFINITY, &t_layout)))
	    {
		    // Get the text metrics for the layout
		    DWRITE_TEXT_METRICS t_metrics;
		    if (SUCCEEDED(t_layout->GetMetrics(&t_metrics)))
		    {
			    t_width = t_metrics.widthIncludingTrailingWhitespace;
		    }

            t_layout->Release();
	    }

	    t_format->Release();
    }

	return t_width;
}

bool OXTGContextMeasurePlatformTextImageBounds(OXTGContextRef self, const unichar_t *p_text, uindex_t p_length, const OXTGFont &p_font, const OXTGAffineTransform &p_transform, OXTGRectangle &r_bounds)
{
	// Create a text format object describing the font
	IDWriteTextFormat* t_format = OXTGDWTextFormatFromHFONT(static_cast<HFONT>(p_font.fid), p_font.size);
	if (t_format == nil)
		return false;

	// Create a text layout for the string and this font
	bool t_success = false;
	IDWriteTextLayout* t_layout = nil;
	if (SUCCEEDED(s_DWFactory->CreateTextLayout(p_text, p_length / sizeof(unichar_t), t_format, INFINITY, INFINITY, &t_layout)))
	{
		// Get the text metrics for the layout
		DWRITE_LINE_METRICS t_line_metrics;
		UINT32 t_line_metrics_count = 1;

		DWRITE_TEXT_METRICS t_metrics;
		if (SUCCEEDED(t_layout->GetMetrics(&t_metrics)) && SUCCEEDED(t_layout->GetLineMetrics(&t_line_metrics, 1, &t_line_metrics_count)))
		{
			r_bounds = OXTGRectangleMake(t_metrics.left, -t_line_metrics.baseline, t_metrics.width, t_metrics.height);
			t_success = true;
		}
	}

	// Release the created objects and return
	if (t_layout != NULL)
		t_layout->Release();
	if (t_format != NULL)
		t_format->Release();

	return t_success;
}

void OXTGContextDrawPlatformText(OXTGContextRef self, const unichar_t *p_text, uindex_t p_length, OXTGPoint p_location, const OXTGFont &p_font, bool p_rtl)
{
	if (!OXTGContextIsValid(self))
		return;

	// (What is painted with nothing isn't seen)
	if (self -> state -> fill_paint == nullptr)
		return;

	// The transform that drawing will be using
	OXTGAffineTransform t_transform = OXTGContextGetDeviceTransform(self);

	// Create a text format object describing the font
	IDWriteTextFormat* t_format = OXTGDWTextFormatFromHFONT(static_cast<HFONT>(p_font.fid), p_font.size);
	if (t_format == nil)
		return;

	// Create a text layout for the string and this font
	bool t_success = false;
	IDWriteTextLayout* t_layout = nil;
	if (SUCCEEDED(s_DWFactory->CreateTextLayout(p_text, p_length / sizeof(unichar_t), t_format, INFINITY, INFINITY, &t_layout)))
	{
		OXTGFloat t_advance = 0.0f;

		// If the text is RTL, the advance starts from the end and decreases
		if (p_rtl)
		{
			DWRITE_TEXT_METRICS t_metrics;
			t_layout->GetMetrics(&t_metrics);
			t_advance = t_metrics.width;

			// OXT-Beyond: DirectWrite has to know that too. It decides which
			// way a number, a space or a bracket in the text goes, and where.
			t_layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
			t_layout->SetMaxWidth(t_metrics.width);
			t_layout->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT);
		}

		// OXT-Beyond: whether a part of the text goes the other way. Where none
		// does, each run is drawn where the last one has ended, as always. (That
		// leaves out the room that DirectWrite gives a tab.)
		bool t_both_ways = false;
		UINT32 t_cluster_count = 0;
		OXTAutoArray<DWRITE_CLUSTER_METRICS> t_clusters;
		t_layout->GetClusterMetrics(nullptr, 0, &t_cluster_count);
		if (t_clusters.New(t_cluster_count) && SUCCEEDED(t_layout->GetClusterMetrics(t_clusters.Ptr(), t_cluster_count, &t_cluster_count)))
			for (UINT32 i = 0; i < t_cluster_count && !t_both_ways; i++)
				t_both_ways = (t_clusters[i].isRightToLeft != 0) != p_rtl;

        // Setup the paint
        SkPaint t_paint;
        if (OXTGContextSetupFill(self, t_paint))
        {
            // Drawing callback
            auto t_callback = [=, &t_advance, &t_paint](FLOAT p_x, FLOAT p_y, DWRITE_MEASURING_MODE p_mode, const DWRITE_GLYPH_RUN* p_run, const DWRITE_GLYPH_RUN_DESCRIPTION* p_description)
            {
                // Apply the font face to the Skia paint object. (Without a typeface the
                // letters are left out, and have their room)
                bool t_has_typeface = OXTGSkPaintFromDWFontFace(p_run->fontFace, p_run->fontEmSize, t_transform, t_paint);

                // disable LCD rendering when backing layer may be transparent
                if (!OXTGContextIsLayerOpaque(self))
                    t_paint.setLCDRenderText(false);

                // Force anti-aliasing on so that we get nicely-rendered text
                t_paint.setAntiAlias(true);

                // Text will be specified by glyph index, not codepoint/codeunit
                t_paint.setTextEncoding(SkPaint::kGlyphID_TextEncoding);

                // OXT-Beyond: each run goes in a direction of its own, which can
                // be the other one: a number in a text from right to left does,
                // or a Hebrew word in an English text. All runs went in the
                // text's direction, and such a one was drawn back to front.
                bool t_run_rtl = (p_run->bidiLevel & 1) != 0;
                OXTGFloat t_run_direction = t_run_rtl ? -1.0f : 1.0f;

                // It starts at p_x, the end from which it goes.
                if (t_both_ways)
                    t_advance = p_x;

                // OXT-Beyond: a glyph that goes to the left has its right end where
                // the run has come to, by its width in the font. A mark can have
                // one, though it takes no room in the text.
                OXTAutoArray<DWRITE_GLYPH_METRICS> t_widths;
                DWRITE_FONT_METRICS t_font_metrics;
                if (t_run_rtl)
                {
                    p_run->fontFace->GetMetrics(&t_font_metrics);
                    if (t_widths.New(p_run->glyphCount) &&
                        FAILED(p_run->fontFace->GetDesignGlyphMetrics(p_run->glyphIndices, p_run->glyphCount, t_widths.Ptr(), p_run->isSideways)))
                        t_widths.Delete();
                }

                // Loop over the glyphs in the run
                for (UINT32 i = 0; i < p_run->glyphCount; i++)
                {
                    OXTGFloat t_beyond_advance = 0.0f;
                    if (t_run_rtl)
                    {
                        // Advance the position for the next glyph
                        t_advance += t_run_direction * p_run->glyphAdvances[i];

                        if (i < t_widths.Size())
                            t_beyond_advance = t_widths[i].advanceWidth * p_run->fontEmSize / t_font_metrics.designUnitsPerEm - p_run->glyphAdvances[i];
                        if (fabsf(t_beyond_advance) <= 0.01f)
                            t_beyond_advance = 0.0f;
                    }
                    
                    // Position for this glyph
                    OXTGFloat t_x = p_location.x + t_advance - t_beyond_advance;
                    OXTGFloat t_y = p_location.y;
                    if (p_run->glyphOffsets)
                    {
                        // OXT-Beyond: upwards, which is to a smaller y. A mark
                        // above or below its letter was moved the other way.
                        t_x += t_run_direction * p_run->glyphOffsets[i].advanceOffset;
                        t_y -= p_run->glyphOffsets[i].ascenderOffset;
                    }

                    if (!t_run_rtl)
                    {
                        // Advance the position for the next glyph
                        t_advance += t_run_direction * p_run->glyphAdvances[i];
                    }

                    // Render this glyph to the canvas
                    // Relies on DirectWrite and Skia both using 16-bit integers for glyph indices
                    if (t_has_typeface)
                        self->layer->canvas->drawText(&p_run->glyphIndices[i], sizeof(SkGlyphID), t_x, t_y, t_paint);
                }
            };
            
            // Create an object to receive the "Draw" callbacks
            auto* t_renderer = new OXTGDWRenderer<decltype(t_callback)>(t_callback);

            // Perform the drawing
            t_layout->Draw(self, t_renderer, 0.0f, 0.0f);

            // Free the renderer object
            t_renderer->Release();
        }
	}

	// Free the DirectWrite objects
	if (t_layout != nil)
		t_layout->Release();
	if (t_format != nil)
		t_format->Release();
}
