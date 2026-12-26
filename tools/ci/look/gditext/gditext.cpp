// Prints lines of text with GDI in more than one way: gditext FONTFILE FAMILY OUT.pdf
#include <windows.h>
#include <winspool.h>
#include <cstdio>
#include <cstring>

struct Way { const char *name; bool wide_font, ext_text_out, window_again, get_extent, jump; };
static const Way k_ways[] = {
	{ "font A, TextOutW (as it was)", false, false, false, false, false },
	{ "font W, TextOutW", true, false, false, false, false },
	{ "font A, ExtTextOutW", false, true, false, false, false },
	{ "font W, ExtTextOutW", true, true, false, false, false },
	{ "font A, TextOutW, window again", false, false, true, false, false },
	{ "font W, ExtTextOutW, window again (as it is)", true, true, true, false, false },
	{ "font A, TextOutW, window gone through 16 times", false, false, true, false, true },
	{ "font A, TextOutW (as it was), once more", false, false, false, false, false },
};
static const wchar_t *k_texts[] = {
	L"\u00E9\u00E8 \u00F1 \u00FC\u00F6\u00DF \u00C5\u00F8\u00E6 e\u0301 a\u0308",
	L"one\ttwo\tthree",
	L"n\u00F1n and b\u00E6d",
	L"\u05E9\u05DC\u05D5\u05DD \u05D0\u05D1\u05D2 ",
};

int wmain(int argc, wchar_t **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	printf("fonts added: %d\n", AddFontResourceExW(argv[1], FR_PRIVATE, 0));
	HDC dc = CreateDCW(L"WINSPOOL", L"Microsoft Print to PDF", NULL, NULL);
	if (dc == NULL) { puts("no printer"); return 1; }
	DOCINFOW d = { sizeof(d) }; d.lpszDocName = L"gditext"; d.lpszOutput = argv[3];
	if (StartDocW(dc, &d) <= 0 || StartPage(dc) <= 0) { printf("no page: %lu\n", GetLastError()); return 1; }
	printf("resolution %d x %d\n", GetDeviceCaps(dc, LOGPIXELSX), GetDeviceCaps(dc, LOGPIXELSY));
	SetMapMode(dc, MM_ANISOTROPIC);
	SetTextAlign(dc, TA_LEFT | TA_BASELINE);
	SetWindowOrgEx(dc, 0, 0, NULL); SetWindowExtEx(dc, 468, 648, NULL);
	SetViewportOrgEx(dc, 600, 600, NULL); SetViewportExtEx(dc, 3900, 5400, NULL);
	SetBkMode(dc, TRANSPARENT);
	HFONT screen; { LOGFONTW f; memset(&f, 0, sizeof(f)); wcscpy_s(f.lfFaceName, argv[2]); f.lfHeight = 12; f.lfWeight = FW_NORMAL; f.lfCharSet = DEFAULT_CHARSET; screen = CreateFontIndirectW(&f); }
	int y = 20;
	for (const Way& w : k_ways)
	{
		HFONT font;
		if (w.wide_font) { LOGFONTW f; GetObjectW(screen, sizeof(f), &f); f.lfHeight = -12; font = CreateFontIndirectW(&f); }
		else { LOGFONTA f; GetObjectA(screen, sizeof(f), &f); f.lfHeight = -12; font = CreateFontIndirectA(&f); }
		for (const wchar_t *t : k_texts)
		{
			POINT o; SIZE e; GetWindowOrgEx(dc, &o); GetWindowExtEx(dc, &e);
			if (w.jump) { SetWindowOrgEx(dc, o.x * 16, o.y * 16, NULL); SetWindowExtEx(dc, e.cx * 16, e.cy * 16, NULL); }
			if (w.window_again) { SetWindowOrgEx(dc, o.x, o.y, NULL); SetWindowExtEx(dc, e.cx, e.cy, NULL); }
			HGDIOBJ before = SelectObject(dc, font);
			SIZE s = { 0, 0 }; if (w.get_extent) GetTextExtentPoint32W(dc, t, (int)wcslen(t), &s);
			if (w.ext_text_out) ExtTextOutW(dc, 5, y, 0, NULL, t, (UINT)wcslen(t), NULL); else TextOutW(dc, 5, y, t, (int)wcslen(t));
			GetTextExtentPoint32W(dc, t, (int)wcslen(t), &s);
			printf("LINE %d %s: %ld wide afterwards\n", y, w.name, s.cx);
			SelectObject(dc, before);
			y += 18;
		}
		DeleteObject(font);
	}
	EndPage(dc); printf("end %d\n", EndDoc(dc)); DeleteDC(dc);
	return 0;
}
