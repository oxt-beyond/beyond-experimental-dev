// Branch only, a try: whether DirectWrite gives the same font face for each text layout
#include <windows.h>
#include <dwrite.h>
#pragma comment(lib, "dwrite")
#include <cmath>
#include <cstdio>
#include <set>
#include <vector>

static std::vector<IDWriteFontFace *> s_faces;

struct Renderer: public IDWriteTextRenderer
{
	STDMETHOD_(ULONG, AddRef)() { return 2; }
	STDMETHOD_(ULONG, Release)() { return 1; }
	STDMETHOD(QueryInterface)(REFIID i, void **r)
	{
		if (i == __uuidof(IUnknown) || i == __uuidof(IDWritePixelSnapping) || i == __uuidof(IDWriteTextRenderer)) { *r = this; return S_OK; }
		*r = nullptr;
		return E_NOINTERFACE;
	}
	STDMETHOD(GetCurrentTransform)(void *, DWRITE_MATRIX *m) { *m = {1, 0, 0, 1, 0, 0}; return S_OK; }
	STDMETHOD(GetPixelsPerDip)(void *, FLOAT *p) { *p = 1; return S_OK; }
	STDMETHOD(IsPixelSnappingDisabled)(void *, BOOL *d) { *d = TRUE; return S_OK; }
	STDMETHOD(DrawGlyphRun)(void *, FLOAT, FLOAT, DWRITE_MEASURING_MODE, const DWRITE_GLYPH_RUN *r, const DWRITE_GLYPH_RUN_DESCRIPTION *, IUnknown *)
	{ r->fontFace->AddRef(); s_faces.push_back(r->fontFace); return S_OK; }
	STDMETHOD(DrawInlineObject)(void *, FLOAT, FLOAT, IDWriteInlineObject *, BOOL, BOOL, IUnknown *) { return S_OK; }
	STDMETHOD(DrawStrikethrough)(void *, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH *, IUnknown *) { return S_OK; }
	STDMETHOD(DrawUnderline)(void *, FLOAT, FLOAT, const DWRITE_UNDERLINE *, IUnknown *) { return S_OK; }
};

static void draw(IDWriteFactory *p_factory, const wchar_t *p_name, int p_weight, int p_style, float p_size, const wchar_t *p_text)
{
	IDWriteTextFormat *f = nullptr;
	if (FAILED(p_factory->CreateTextFormat(p_name, nullptr, (DWRITE_FONT_WEIGHT)p_weight, (DWRITE_FONT_STYLE)p_style,
			DWRITE_FONT_STRETCH_NORMAL, p_size, L"en-us", &f)))
		{ printf("no format\n"); return; }
	IDWriteTextLayout *l = nullptr;
	Renderer r;
	if (SUCCEEDED(p_factory->CreateTextLayout(p_text, wcslen(p_text), f, INFINITY, INFINITY, &l)))
	{
		l->Draw(nullptr, &r, 0, 0);
		l->Release();
	}
	f->Release();
}

int main()
{
	IDWriteFactory *t_factory = nullptr;
	setvbuf(stdout, nullptr, _IONBF, 0);
	HRESULT t_result = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown **)&t_factory);
	printf("factory: %08lx\n", (unsigned long)t_result);
	if (FAILED(t_result))
		return 1;
	struct { const wchar_t *name; int weight, style; } t_fonts[] = {
		{L"Segoe UI", 400, 0}, {L"Segoe UI", 700, 0}, {L"Segoe UI", 400, 2}, {L"Tahoma", 400, 0}, {L"Tahoma", 400, 2},
		{L"Arial", 400, 0}, {L"Courier New", 700, 2}, {L"Bahnschrift", 400, 0}, {L"Bahnschrift", 300, 0}, {L"Bahnschrift", 700, 0},
		{L"Segoe UI Variable", 400, 0}, {L"Segoe UI Variable", 700, 0}, {L"Wingdings", 400, 0}, {L"No Such Font", 400, 0}};
	for (auto &f: t_fonts)
	{
		s_faces.clear();
		for (int i = 0; i < 50; i++)
			draw(t_factory, f.name, f.weight, f.style, 12, L"some words");
		size_t t_first = std::set<IDWriteFontFace *>(s_faces.begin(), s_faces.end()).size();
		for (int i = 0; i < 50; i++)
			draw(t_factory, f.name, f.weight, f.style, 12 + i, L"others \x05D0\x05D1 \x65E5\x672C");
		std::set<IDWriteFontFace *> t_all(s_faces.begin(), s_faces.end());
		printf("%-20ls %d %d: %zu runs, %zu face(s) for one text 50 times, %zu for 50 sizes with other letters\n",
			f.name, f.weight, f.style, s_faces.size(), t_first, t_all.size());
		// (not held any longer, they may come back at another address)
		for (auto t_face: s_faces)
			t_face->Release();
	}
	// two weights of a variable font at once
	s_faces.clear();
	for (int i = 0; i < 20; i++)
		draw(t_factory, L"Bahnschrift", 300 + 100 * (i % 5), 0, 12, L"some");
	printf("five weights of Bahnschrift in turn: %zu faces\n", std::set<IDWriteFontFace *>(s_faces.begin(), s_faces.end()).size());
	return 0;
}
