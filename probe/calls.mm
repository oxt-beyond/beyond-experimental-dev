// The Mac's older calls for speech, certificates, text and aliases, asked beside those of today
#import <Cocoa/Cocoa.h>
#include <Carbon/Carbon.h>
#include <Security/Security.h>
#include <CoreServices/CoreServices.h>
#include <dispatch/dispatch.h>
#include <math.h>
#include <pwd.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <algorithm>
#include <atomic>
#include <functional>
#include <string>
#include <vector>

#define private public
namespace olds {
#include "osxspeech-old.cpp"
}
#undef __OSXSPEECH__
#undef __REVSPEECH__
namespace news {
#include "../revspeech/src/osxspeech.cpp"
}
#undef private
namespace oldt {
#include "osxsupport-old.cpp"
}
#include <revolution/support.h>

static void Run(double s) { [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: s]]; }

static void Fixed_(void)
{
	// every number there is, the whole way round
	std::atomic<long> *t_to = new std::atomic<long>(0), *t_from = new std::atomic<long>(0);
	dispatch_apply(64, dispatch_get_global_queue(0, 0), ^(size_t i) {
		long a = 0, b = 0;
		for(long long x = INT32_MIN + (long long)i * (1LL << 26), e = x + (1LL << 26); x < e; x++)
		{
			if (Long2Fix((int)x) != news::fixed_from_int((int)x)) { if (a++ == 0) printf("  Long2Fix(%lld) %d, now %d\n", x, Long2Fix((int)x), news::fixed_from_int((int)x)); }
			if (Fix2Long((Fixed)x) != news::int_from_fixed((Fixed)x)) { if (b++ == 0) printf("  Fix2Long(%lld) %d, now %d\n", x, (int)Fix2Long((Fixed)x), news::int_from_fixed((Fixed)x)); }
		}
		*t_to += a; *t_from += b;
	});
	printf("  of 4294967296 numbers, Long2Fix differs for %ld, Fix2Long for %ld\n", t_to->load(), t_from->load());
}

static int s_same, s_other;
static void Same(const std::string& p_what, const std::string& p_old, const std::string& p_new)
{
	if (p_old == p_new) { s_same++; return; }
	if (s_other++ < 60) printf("  OTHER %s: %s, now %s\n", p_what.c_str(), p_old.c_str(), p_new.c_str());
}
template<class N> static std::string Volume(N& n) { int v = -777; bool b = n.GetVolume(v); return std::to_string(b) + " " + std::to_string(v); }

static void Speech(void)
{
	short t_count = 0; CountVoices(&t_count); printf("  %d voices\n", t_count);
	std::vector<std::string> t_voices;
	{
		olds::OSXSpeechNarrator o;
		struct C { static bool Add(void *c, olds::NarratorGender, const char *v) { ((std::vector<std::string> *)c)->push_back(v); return true; } };
		o.ListVoices(olds::kNarratorGenderAll, C::Add, &t_voices);
	}
	t_voices.insert(t_voices.begin(), "empty"); t_voices.push_back("No such voice");
	if (t_voices.size() > 9) t_voices.erase(t_voices.begin() + 5, t_voices.end() - 3);
	for(auto& v : t_voices)
	{
		olds::OSXSpeechNarrator o; news::OSXSpeechNarrator n;
		o.SetVoice(v.c_str()); n.SetVoice(v.c_str());
		Same(v + ", volume at first", Volume(o), Volume(n));
		for(int p : { 0, 1, 2, 3, 5, 7, 10, 20, 25, 33, 49, 50, 51, 66, 75, 90, 98, 99, 100, -1, -50, 101, 150, 200, 1000, 32767, 32768, 40000 })
		{
			bool a = o.SetVolume(p), b = n.SetVolume(p);
			Same(v + ", set volume " + std::to_string(p), std::to_string(a) + ": " + Volume(o), std::to_string(b) + ": " + Volume(n));
			// each one's volume, asked by the other
			Fixed f = -1, g = -1; OSErr x = GetSpeechInfo(o.spchannel, soVolume, &f), y = GetSpeechInfo(n.spchannel, soVolume, &g);
			char k[2][80]; snprintf(k[0], 80, "%d %d", x, f); snprintf(k[1], 80, "%d %d", y, g); Same(v + ", the channel's own, " + std::to_string(p), k[0], k[1]);
		}
		for(int p : { 0, 1, 30, 50, 90, 127, 180, 200, 300, 500, 1000, 32767, 32768, 100000, -5 })
		{
			o.SetSpeed(p); n.SetSpeed(p); o.SetPitch(p); n.SetPitch(p);
			int a = -7, b = -7, c = -7, d = -7; o.GetSpeed(a); n.GetSpeed(b); o.GetPitch(c); n.GetPitch(d);
			Same(v + ", speed " + std::to_string(p), std::to_string(a), std::to_string(b)); Same(v + ", pitch " + std::to_string(p), std::to_string(c), std::to_string(d));
			Fixed f = -1, g = -1; GetSpeechRate(o.spchannel, &f); GetSpeechRate(n.spchannel, &g); Same(v + ", the channel's speed, " + std::to_string(p), std::to_string(f), std::to_string(g));
			f = g = -1; GetSpeechPitch(o.spchannel, &f); GetSpeechPitch(n.spchannel, &g); Same(v + ", the channel's pitch, " + std::to_string(p), std::to_string(f), std::to_string(g));
		}
		DisposeSpeechChannel(o.spchannel); DisposeSpeechChannel(n.spchannel);
	}
}

static void Certificates(void)
{
	CFArrayRef t_all = NULL; printf("  anchors: %d, %ld\n", (int)SecTrustCopyAnchorCertificates(&t_all), t_all ? CFArrayGetCount(t_all) : -1);
	for(CFIndex i = 0; t_all != NULL && i < CFArrayGetCount(t_all); i++)
	{
		SecCertificateRef c = (SecCertificateRef)CFArrayGetValueAtIndex(t_all, i);
		CSSM_DATA t_old = { 0, NULL }; OSStatus e = SecCertificateGetData(c, &t_old); CFDataRef t_new = SecCertificateCopyData(c);
		Same("certificate " + std::to_string(i), e == noErr ? std::string((char *)t_old.Data, t_old.Length) : "error", t_new ? std::string((char *)CFDataGetBytePtr(t_new), CFDataGetLength(t_new)) : "error");
	}
}

static std::string Hex(const std::string& s) { std::string r; char b[4]; for(unsigned char c : s) { snprintf(b, 4, "%02x ", c); r += b; } return r; }
static std::string Convert(UnicodeToTextInfo i, const std::vector<UniChar>& s, OptionBits o, int *r_status = NULL, ByteCount *r_used = NULL)
{
	char t_out[64]; ByteCount t_used = 0, t_length = 0;
	OSStatus e = ConvertFromUnicodeToText(i, s.size() * 2, s.data(), o, 0, NULL, 0, NULL, sizeof(t_out), &t_used, &t_length, t_out);
	if (r_status) *r_status = e; if (r_used) *r_used = t_used;
	return Hex(std::string(t_out, t_length));
}
static void Text(void)
{
	TextEncoding t_roman = 0x7777; OSStatus e = UpgradeScriptInfoToTextEncoding(smRoman, kTextLanguageDontCare, kTextRegionDontCare, NULL, &t_roman);
	printf("  smRoman is %d, encoding 0x%x; kTextEncodingMacRoman is 0x%x\n", (int)e, t_roman, kTextEncodingMacRoman);
	UnicodeToTextInfo t_old = NULL, t_new = NULL; printf("  converters %d %d\n", (int)CreateUnicodeToTextInfoByEncoding(t_roman, &t_old), (int)CreateUnicodeToTextInfoByEncoding(kTextEncodingMacRoman, &t_new));
	OptionBits t_flags = kUnicodeLooseMappingsMask | kUnicodeStringUnterminatedBit | kUnicodeUseFallbacksBit; printf("  flags 0x%x\n", (int)t_flags);
	int t_one = 0, t_none = 0, t_more = 0;
	for(int c = 0; c < 65536; c++)
	{
		int x, y; ByteCount u; std::string a = Convert(t_old, { (UniChar)c }, t_flags, &x), b = Convert(t_new, { (UniChar)c }, t_flags, &y, &u);
		Same("character " + std::to_string(c), a + std::to_string(x), b + std::to_string(y));
		(b.empty() ? t_none : b.size() == 3 ? t_one : t_more)++;
		if (b.size() > 3 && t_more < 30) printf("  U+%04x becomes %s\n", c, b.c_str());
		if (b.empty() && y == noErr) printf("  U+%04x becomes nothing (%d, used %d)\n", c, y, (int)u);
	}
	printf("  one character becomes none: %d, one: %d, more: %d\n", t_none, t_one, t_more);
	std::vector<std::vector<UniChar>> t_some = { { 'e', 0x301, 'x' }, { 'x', 'e', 0x301 }, { 0x301, 'e' }, { 'a', 0x2603, 'b', 'c' }, { 'a', 0xd83d, 0xde00, 'b' }, { 0x644, 0x627 }, { 'f', 0xfb01 }, { 0xfeff, 'a' }, { 'a', 0, 'b' }, { 0x3b1, 0x301 }, { 'q', 0x301, 'z' }, { 'n', 0x303, 0x303 }, { 0x1100, 0x1161 }, { 'o', 0x308, 'o', 0x308 } };
	for(auto& s : t_some) { int x; ByteCount u; std::string b = Convert(t_new, s, t_flags, &x, &u); printf("  "); for(UniChar c : s) printf("U+%04x ", c); printf("becomes %s(%d, used %d of %d)\n", b.c_str(), x, (int)u, (int)s.size() * 2); }
	// the releases' function and the one of now, for text that MacRoman has (another length behind it, so that it doesn't read past the end)
	srand(7); static const UniChar k_others[] = { 0xe9, 0xdf, 0x2026, 0x20ac, 0xa5, 0x2022, 10, 13, 9, 0xf8 };
	for(int n = 0; n < 4000; n++)
	{
		std::vector<UniChar> s; for(int i = n % 50; i > 0; i--) s.push_back(rand() % 3 ? 32 + rand() % 95 : k_others[rand() % 10]);
		size_t t_length = s.size(); s.resize(t_length * 3 + 8, 'Z');
		char *a = oldt::string_from_utf16(s.data(), t_length), *b = string_from_utf16(s.data(), t_length);
		Same("text " + std::to_string(n), Hex(std::string(a, t_length)), Hex(std::string(b, t_length))); free(a); free(b);
	}
	for(auto& q : t_some) { std::vector<UniChar> s = q; size_t n = s.size(); s.resize(n * 3 + 8, 'Z'); char *a = oldt::string_from_utf16(s.data(), n); int l = -1; char *b = string_from_utf16(s.data(), n, &l); printf("  "); for(UniChar c : q) printf("U+%04x ", c); printf(": was %s, is %s, %d\n", Hex(std::string(a, n)).c_str(), Hex(std::string(b, n)).c_str(), l); free(a); free(b); }
	// (and a long one with what MacRoman has not)
	std::vector<UniChar> s; for(int i = 0; i < 100000; i++) s.push_back(i % 97 == 5 ? 0x4e16 : i % 89 == 3 ? 0x301 : 'a' + i % 26);
	int l = -1; char *b = string_from_utf16(s.data(), (int)s.size(), &l); size_t q = std::count(b, b + l, '?'); printf("  100000 characters become %d, %ld of them '?'\n", l, (long)q); free(b);
}

static NSString *s_log;
static std::vector<int> Order(void)
{
	std::vector<int> r; NSArray *l = (NSArray *)CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID);
	for(NSDictionary *w in l) if ([[w objectForKey: @"kCGWindowLayer"] intValue] == 0) { NSString *o = [w objectForKey: @"kCGWindowOwnerName"]; if ([o isEqual: @"TextEdit"]) r.push_back(-1); else if ([[w objectForKey: @"kCGWindowOwnerPID"] intValue] == getpid()) r.push_back([[w objectForKey: @"kCGWindowNumber"] intValue]); }
	return r;
}
static void Windows(void)
{
	NSWindow *w[4]; for(int i = 0; i < 4; i++) { w[i] = [[NSWindow alloc] initWithContentRect: NSMakeRect(100 + i * 60, 100 + i * 60, 300, 200) styleMask: NSWindowStyleMaskTitled | NSWindowStyleMaskMiniaturizable backing: NSBackingStoreBuffered defer: NO]; [w[i] setReleasedWhenClosed: NO]; [w[i] makeKeyAndOrderFront: nil]; }
	Run(1); system("echo x > /tmp/w/text.txt; open -a TextEdit /tmp/w/text.txt"); Run(3);
	for(int r = 0; r < 2; r++) for(int k = 0; k < 2; k++) for(int h = 0; h < 2; h++)
	{
		if (k) [w[1] miniaturize: nil]; else [w[1] deminiaturize: nil];
		Run(1); [w[2] makeKeyAndOrderFront: nil]; [w[0] orderFront: nil]; Run(0.5);
		system("osascript -e 'tell application \"TextEdit\" to activate'"); Run(1.5);
		auto show = [&](std::vector<int> o) { std::string s; for(int n : o) { if (n == -1) s += "TextEdit "; else for(int i = 0; i < 4; i++) if ([w[i] windowNumber] == n) s += std::to_string(i) + " "; } return s; };
		std::string t_before = show(Order());
		if (h == 0) { ProcessSerialNumber n = { 0, kCurrentProcess }; SetFrontProcess(&n); } else [NSApp activateIgnoringOtherApps: YES];
		Run(1.5); printf("  %s: before %s, after %s (active %d, key %d, one in the Dock %d)\n", h ? "activateIgnoringOtherApps" : "SetFrontProcess          ", t_before.c_str(), show(Order()).c_str(), [NSApp isActive], [[NSApp keyWindow] windowNumber] > 0 ? (int)([NSApp keyWindow] == w[2] ? 2 : [NSApp keyWindow] == w[0] ? 0 : 9) : -1, [w[1] isMiniaturized]);
	}
	system("killall TextEdit");
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		setvbuf(stdout, NULL, _IONBF, 0); [NSApplication sharedApplication]; const char *s = argc > 1 ? argv[1] : "";
		if (!strcmp(s, "windows")) { [NSApp setActivationPolicy: NSApplicationActivationPolicyRegular]; [NSApp finishLaunching]; Run(0.3); }
		struct { const char *name; void (*does)(void); } t_all[] = { { "fixed", Fixed_ }, { "speech", Speech }, { "certificates", Certificates }, { "text", Text }, { "windows", Windows } };
		for(auto& x : t_all) if (!strcmp(s, x.name)) { x.does(); printf("%s: %d the same, %d other\n", s, s_same, s_other); }
	}
	return 0;
}
