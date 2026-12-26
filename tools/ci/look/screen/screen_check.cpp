// Draws texts with the engine's code for the screen, as it was (before.inc) and as it is (after.inc), and
// compares them with what DirectWrite itself draws. Nothing is shown: all of it goes into bitmaps in memory.
#include <windows.h>
#include <dwrite.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
typedef float MCGFloat;
typedef wchar_t unichar_t;
typedef unsigned int uindex_t;
typedef unsigned short SkGlyphID;
#ifndef nil
#define nil nullptr
#endif
template<typename T> struct MCAutoArray
{
	std::vector<T> v;
	bool New(unsigned n) { v.resize(n); return true; }
	void Delete() { v.clear(); }
	T *Ptr() { return v.data(); }
	unsigned Size() const { return (unsigned)v.size(); }
	T& operator[](size_t i) { return v[i]; }
};
struct MCGPoint { MCGFloat x, y; };
struct MCGAffineTransform { MCGFloat a, b, c, d, tx, ty; };
struct MCGFont { void *fid; MCGFloat size; };
struct SkPaint
{
	enum { kGlyphID_TextEncoding };
	IDWriteFontFace *face; float size;
	void setLCDRenderText(bool) {} void setAntiAlias(bool) {} void setTextEncoding(int) {}
};
struct Glyph { SkGlyphID index; float x, y; bool operator==(const Glyph& o) const { return index == o.index && x == o.x && y == o.y; } };
static IDWriteFactory *s_DWFactory;
static IDWriteRenderingParams *s_params;
struct Target
{
	IDWriteBitmapRenderTarget *target; int width, height; std::vector<unsigned char> pixels;
	Target(int w, int h) : width(w), height(h)
	{
		IDWriteGdiInterop *t_interop; s_DWFactory->GetGdiInterop(&t_interop);
		HDC t_screen = GetDC(NULL); t_interop->CreateBitmapRenderTarget(t_screen, w, h, &target); ReleaseDC(NULL, t_screen);
		t_interop->Release(); target->SetPixelsPerDip(1.0f);
		RECT r = { 0, 0, w, h }; FillRect(target->GetMemoryDC(), &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
	}
	~Target() { target->Release(); }
	void read()
	{
		HBITMAP b = (HBITMAP)GetCurrentObject(target->GetMemoryDC(), OBJ_BITMAP); DIBSECTION d; GetObject(b, sizeof(d), &d);
		int bpp = d.dsBm.bmBitsPixel / 8; pixels.resize(width * height);
		for (int y = 0; y < height; y++) for (int x = 0; x < width; x++)
			pixels[y * width + x] = ((unsigned char *)d.dsBm.bmBits)[(d.dsBmih.biHeight > 0 ? d.dsBm.bmHeight - 1 - y : y) * d.dsBm.bmWidthBytes + x * bpp + 1];
	}
};
struct Canvas
{
	Target *target; std::vector<Glyph> glyphs;
	void drawText(const void *p_glyph, size_t, float x, float y, const SkPaint& paint)
	{
		Glyph g = { *(const SkGlyphID *)p_glyph, x, y }; glyphs.push_back(g);
		FLOAT t_advance = 0; DWRITE_GLYPH_OFFSET t_offset = { 0, 0 };
		DWRITE_GLYPH_RUN t_run = { paint.face, paint.size, 1, (const UINT16 *)p_glyph, &t_advance, &t_offset, FALSE, 0 };
		target->target->DrawGlyphRun(x, y, DWRITE_MEASURING_MODE_NATURAL, &t_run, s_params, RGB(0, 0, 0), NULL);
	}
};
struct Layer { Canvas *canvas; };
struct Context { Layer *layer; };
typedef Context *MCGContextRef;
static bool MCGContextIsValid(MCGContextRef) { return true; }
static MCGAffineTransform MCGContextGetDeviceTransform(MCGContextRef) { MCGAffineTransform t = { 1, 0, 0, 1, 0, 0 }; return t; }
static bool MCGContextSetupFill(MCGContextRef, SkPaint&) { return true; }
static bool MCGContextIsLayerOpaque(MCGContextRef) { return true; }
static void MCGSkPaintFromDWFontFace(IDWriteFontFace *p_face, FLOAT p_size, const MCGAffineTransform&, SkPaint& x_paint) { x_paint.face = p_face; x_paint.size = p_size; }
static IDWriteTextFormat *MCGDWTextFormatFromHFONT(HFONT p_font, MCGFloat p_size)
{
	LOGFONTW f; GetObjectW(p_font, sizeof(f), &f); IDWriteTextFormat *t = nullptr;
	s_DWFactory->CreateTextFormat(f.lfFaceName, NULL, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, p_size, L"en-us", &t);
	return t;
}
#include "renderer.inc"
namespace before {
#include "before.inc"
}
namespace after {
#include "after.inc"
}
struct Text { const char *name, *characters; };
static const Text k_texts[] = {
#include "texts.inc"
};
static size_t k_first_told = 0;
static std::wstring characters(const char *p)
{
	std::wstring s;
	while (*p) { char *e; unsigned long c = strtoul(p, &e, 16); if (c > 0xffff) { s += (wchar_t)(0xD800 + ((c - 0x10000) >> 10)); s += (wchar_t)(0xDC00 + ((c - 0x10000) & 0x3ff)); } else s += (wchar_t)c; p = e; while (*p == ' ') p++; }
	return s;
}
static int difference(const Target& a, const Target& b)
{
	int n = 0; for (size_t i = 0; i < a.pixels.size(); i++) if (abs(a.pixels[i] - b.pixels[i]) > 48) n++; return n;
}
static void save(const std::string& p_path, const Target& t)
{
	FILE *f = fopen(p_path.c_str(), "wb"); if (!f) return; fprintf(f, "P5\n%d %d\n255\n", t.width, t.height); fwrite(&t.pixels[0], 1, t.pixels.size(), f); fclose(f);
}
static void clusters(IDWriteTextLayout *p_layout)
{
	UINT32 n = 0; p_layout->GetClusterMetrics(NULL, 0, &n); std::vector<DWRITE_CLUSTER_METRICS> m(n + 1);
	HRESULT r = p_layout->GetClusterMetrics(&m[0], n, &n);
	printf("      clusters (%08lx):", (unsigned long)r);
	for (UINT32 i = 0; i < n; i++) printf(" %u:%.2f%s%s%s", m[i].length, m[i].width, m[i].isRightToLeft ? "R" : "L", m[i].isWhitespace ? "w" : "", m[i].isNewline ? "n" : "");
	puts("");
}
static void glyphs(const char *p_what, const Canvas& c)
{
	printf("      %s:", p_what);
	for (const Glyph& g : c.glyphs) printf(" %u@%.2f,%.2f", g.index, g.x, g.y);
	puts("");
}
int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	std::string t_out = argc > 1 ? argv[1] : "";
	if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown **)&s_DWFactory))) { puts("no DirectWrite"); return 2; }
	s_DWFactory->CreateCustomRenderingParams(1.8f, 0.5f, 0.0f, DWRITE_PIXEL_GEOMETRY_FLAT, DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, &s_params);
	const wchar_t *k_fonts[] = { L"Segoe UI", L"Arial", L"Times New Roman", L"Tahoma", L"Microsoft Sans Serif", L"Courier New", L"Verdana", L"DejaVu Sans", L"DejaVu Sans Mono" };
	for (k_first_told = 0; strcmp(k_texts[k_first_told].name, "a word of Hebrew in English"); ) k_first_told++;
	int n = 0, good[2] = { 0, 0 }, moved = 0, moved_good = 0, number = 0;
	IDWriteFontCollection *t_fonts; s_DWFactory->GetSystemFontCollection(&t_fonts, FALSE);
	for (const wchar_t *t_name : k_fonts)
	{
		UINT32 t_index; BOOL t_there = FALSE; t_fonts->FindFamilyName(t_name, &t_index, &t_there);
		if (!t_there) { printf("no font %ls\n", t_name); continue; }
		HFONT t_hfont = CreateFontW(-16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, t_name);
		for (size_t k = 0; k < sizeof(k_texts) / sizeof(k_texts[0]) * 2; k++)
		{
			const Text& t_text = k_texts[k / 2]; bool t_rtl = k % 2 != 0; std::wstring s = characters(t_text.characters);
			MCGFont t_font = { t_hfont, 48.0f }; const int H = 150; const float X = 60, Y = 90;
			IDWriteTextFormat *t_format = MCGDWTextFormatFromHFONT(t_hfont, t_font.size); IDWriteTextLayout *t_layout;
			s_DWFactory->CreateTextLayout(s.c_str(), (UINT32)s.size(), t_format, 100000, 1000, &t_layout);
			DWRITE_TEXT_METRICS m; t_layout->GetMetrics(&m);
			int W = (int)m.widthIncludingTrailingWhitespace + 120;
			if (t_rtl) { t_layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP); t_layout->SetMaxWidth(m.width); t_layout->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT); }
			Target t_truth(W, H); Canvas c[2]; Target t0(W, H), t1(W, H); Target *t[2] = { &t0, &t1 };
			int t_runs = 0;
			bool t_told = t_name == k_fonts[0] || !wcscmp(t_name, L"Arial") || !wcscmp(t_name, L"Verdana");
			t_told = t_told && k / 2 >= k_first_told;
			if (t_told) { printf("    %ls, %s, %s: width %.2f\n", t_name, t_text.name, t_rtl ? "rtl" : "ltr", m.width); clusters(t_layout); }
			auto t_callback = [&](FLOAT x, FLOAT y, DWRITE_MEASURING_MODE, const DWRITE_GLYPH_RUN *run, const DWRITE_GLYPH_RUN_DESCRIPTION *d) { t_runs++; if (t_told) printf("      run at %.2f, level %u, %u glyphs from %u, text %u+%u\n", x, run->bidiLevel, run->glyphCount, run->glyphIndices[0], d->textPosition, d->stringLength); t_truth.target->DrawGlyphRun(X + x, Y, DWRITE_MEASURING_MODE_NATURAL, run, s_params, RGB(0, 0, 0), NULL); };
			auto *t_renderer = new MCGDWRenderer<decltype(t_callback)>(t_callback);
			Layer l = { &c[0] }; Context x = { &l }; t_layout->Draw(&x, t_renderer, 0, 0); t_renderer->Release(); t_layout->Release(); t_format->Release();
			for (int v = 0; v < 2; v++)
			{
				c[v].target = t[v]; Layer l1 = { &c[v] }; Context x1 = { &l1 }; MCGPoint p = { X, Y };
				if (v == 0) before::MCGContextDrawPlatformText(&x1, s.c_str(), (uindex_t)s.size() * 2, p, t_font, t_rtl);
				else after::MCGContextDrawPlatformText(&x1, s.c_str(), (uindex_t)s.size() * 2, p, t_font, t_rtl);
				t[v]->read();
			}
			t_truth.read();
			if (t_told) { glyphs("before", c[0]); glyphs("after", c[1]); }
			int d[2] = { difference(t_truth, t0), difference(t_truth, t1) }; bool same = c[0].glyphs == c[1].glyphs;
			n++; good[0] += d[0] == 0; good[1] += d[1] == 0; if (!same) { moved++; moved_good += d[0] == 0; }
			printf("%3d %-22ls %-44s %s runs %d: before %5d after %5d pixels off, positions %s\n", number, t_name, t_text.name, t_rtl ? "rtl" : "ltr", t_runs, d[0], d[1], same ? "the same" : "MOVED");
			if (!t_out.empty() && (d[0] || d[1])) { char b[32]; sprintf(b, "/%03d-", number); save(t_out + b + "windows.pgm", t_truth); save(t_out + b + "before.pgm", t0); save(t_out + b + "after.pgm", t1); }
			number++;
		}
		DeleteObject(t_hfont);
	}
	printf("%d texts: as DirectWrite draws them %d before and %d after; %d have moved, %d of those were right before\n", n, good[0], good[1], moved, moved_good);
	return 0;
}
