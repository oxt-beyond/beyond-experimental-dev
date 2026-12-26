// Class implementing the DirectWrite renderer interface
template <class Callback>
class MCGDWRenderer : 
	public IDWriteTextRenderer
{
public:

	MCGDWRenderer(Callback p_callback) :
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
STDMETHODIMP_(ULONG) MCGDWRenderer<Callback>::AddRef()
{
	return ++m_refcount;
}

template <class Callback>
STDMETHODIMP_(ULONG) MCGDWRenderer<Callback>::Release()
{
	ULONG t_remaining = --m_refcount;
	if (t_remaining == 0)
		delete this;

	return t_remaining;
}

template <class Callback>
STDMETHODIMP MCGDWRenderer<Callback>::QueryInterface(REFIID riid, void** ppvObject)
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
STDMETHODIMP MCGDWRenderer<Callback>::GetCurrentTransform(void* context, DWRITE_MATRIX* transform)
{
	// Get the graphics context
	MCGContextRef t_context = static_cast<MCGContextRef>(context);

	// Get the transform used for drawing
	MCGAffineTransform t_transform = MCGContextGetDeviceTransform(t_context);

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
STDMETHODIMP MCGDWRenderer<Callback>::GetPixelsPerDip(void* context, FLOAT* pixelsPerDip)
{
	// Get the graphics context
	MCGContextRef t_context = static_cast<MCGContextRef>(context);

	// Get the transform being used for drawing
	MCGAffineTransform t_transform = MCGContextGetDeviceTransform(t_context);
	
	// The scale factor can be derived from the transform
	*pixelsPerDip = sqrt((t_transform.a*t_transform.a
						+ t_transform.b*t_transform.b
						+ t_transform.c*t_transform.c
						+ t_transform.d*t_transform.d) / 2);
	
	return S_OK;
}

template <class Callback>
STDMETHODIMP MCGDWRenderer<Callback>::IsPixelSnappingDisabled(void* context, BOOL* isDisabled)
{
	// DirectWrite recommends this be enabled unless there is a good reason to disable it
	*isDisabled = TRUE;
	return S_OK;
}

template <class Callback>
STDMETHODIMP MCGDWRenderer<Callback>::DrawGlyphRun(void* context, FLOAT baselineOriginX, FLOAT baselineOriginY, DWRITE_MEASURING_MODE measuringMode, const DWRITE_GLYPH_RUN* glyphRun, const DWRITE_GLYPH_RUN_DESCRIPTION* glyphRunDescription, IUnknown* clientDrawingEffect)
{
	// Forward to the callback
	m_callback(baselineOriginX, baselineOriginY, measuringMode, glyphRun, glyphRunDescription);
	return S_OK;
}

template <class Callback>
STDMETHODIMP MCGDWRenderer<Callback>::DrawInlineObject(void* context, FLOAT originX, FLOAT originY, IDWriteInlineObject* inlineObject, BOOL isSideways, BOOL isRightToLeft, IUnknown* clientDrawingEffect)
{
	// Ignored
	return S_OK;
}

template <class Callback>
STDMETHODIMP MCGDWRenderer<Callback>::DrawStrikethrough(void* context, FLOAT baselineOriginX, FLOAT baselineOriginY, const DWRITE_STRIKETHROUGH* strikethrough, IUnknown* clientDrawingEffect)
{
	// Ignored
	return S_OK;
}

template <class Callback>
STDMETHODIMP MCGDWRenderer<Callback>::DrawUnderline(void* context, FLOAT baselineOriginX, FLOAT baselineOriginY, const DWRITE_UNDERLINE* underline, IUnknown* clientDrawingRect)
{
	// Ignored
	return S_OK;
}

