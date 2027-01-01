// Which fonts of the tests macOS takes, and what it says of those that it does not take
#include <CoreText/CoreText.h>
#include <Foundation/Foundation.h>
#include <stdio.h>
#include <math.h>
#include <stdint.h>
volatile double s_number = -5.0;
int main(int argc, char **argv)
{
	@autoreleasepool
	{
		printf("a negative number as an unsigned integer: %u, by way of a signed one %u, of 64 bits %u\n", (uint32_t)s_number, (uint32_t)(int32_t)s_number, (uint32_t)(int64_t)s_number);
		for (int i = 1; i < argc; i++)
		{
			NSURL *t_url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[i]]];
			CFErrorRef t_error = NULL;
			bool t_registered = CTFontManagerRegisterFontsForURL((__bridge CFURLRef)t_url, kCTFontManagerScopeProcess, &t_error);
			CFArrayRef t_descriptors = CTFontManagerCreateFontDescriptorsFromURL((__bridge CFURLRef)t_url);
			CGDataProviderRef t_data = CGDataProviderCreateWithURL((__bridge CFURLRef)t_url);
			CGFontRef t_font = CGFontCreateWithDataProvider(t_data);
			NSString *t_name = t_font ? (NSString *)CFBridgingRelease(CGFontCopyPostScriptName(t_font)) : nil;
			printf("%s: registered %d, descriptors %ld, CGFont %s (%s) %s\n", t_url.lastPathComponent.UTF8String, t_registered,
				t_descriptors ? (long)CFArrayGetCount(t_descriptors) : -1, t_font ? "yes" : "no", t_name.UTF8String ?: "-",
				t_error ? [[(__bridge NSError *)t_error description] UTF8String] : "");
			if (t_registered && t_descriptors && CFArrayGetCount(t_descriptors) > 0)
			{
				NSDictionary *t_all = CFBridgingRelease(CTFontDescriptorCopyAttributes((CTFontDescriptorRef)CFArrayGetValueAtIndex(t_descriptors, 0)));
				NSString *t_family = t_all[(id)kCTFontFamilyNameAttribute];
				if (t_family == nil) t_family = CFBridgingRelease(CTFontDescriptorCopyAttribute((CTFontDescriptorRef)CFArrayGetValueAtIndex(t_descriptors, 0), kCTFontFamilyNameAttribute));
				NSArray *t_families = CFBridgingRelease(CTFontManagerCopyAvailableFontFamilyNames());
				printf("    family %s, among the families: %d\n", t_family.UTF8String ?: "-", [t_families containsObject:t_family ?: @""]);
				CTFontRef t_ct = CTFontCreateWithName((__bridge CFStringRef)t_family, 20, NULL);
				UniChar t_char = 'a'; CGGlyph t_glyph = 0; CTFontGetGlyphsForCharacters(t_ct, &t_char, &t_glyph, 1);
				printf("    by its family: %s, glyph %d, %g wide\n", ((NSString *)CFBridgingRelease(CTFontCopyPostScriptName(t_ct))).UTF8String, t_glyph, CTFontGetAdvancesForGlyphs(t_ct, kCTFontOrientationHorizontal, &t_glyph, NULL, 1));
			}
		}
	}
	return 0;
}
