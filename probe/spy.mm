// Put into a program (DYLD_INSERT_LIBRARIES), it writes down what becomes of each key: who has it, and what is called for it
#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>
static FILE *out; static int depth; static bool in_key;
static void say(NSString *s) { if (out) { fprintf(out, "%*s%s\n", 3 + 2 * depth, "", [s UTF8String]); fflush(out); } }
static NSString *Who(id r) { return [r isKindOfClass: [NSText class]] ? [NSString stringWithFormat: @"%@ of %@ '%@'", [r className], [(id)[(NSText *)r delegate] className], [(NSText *)r string]] : [r isKindOfClass: [NSButton class]] ? [NSString stringWithFormat: @"%@ '%@'", [r className], [(NSButton *)r title]] : [r className]; }
static NSString *State(void)
{
	NSWindow *w = [NSApp keyWindow]; NSMutableString *s = [NSMutableString stringWithFormat: @"active %d, key window %@, first responder %@, default button '%@' (key '%@', enabled %d), mode %@; windows:", [NSApp isActive], [w className], Who([w firstResponder]), [[w defaultButtonCell] title], [[[w defaultButtonCell] keyEquivalent] stringByAddingPercentEncodingWithAllowedCharacters: [NSCharacterSet alphanumericCharacterSet]], [[w defaultButtonCell] isEnabled], [[NSRunLoop currentRunLoop] currentMode]];
	for (NSWindow *o in [NSApp windows]) if ([o isVisible]) [s appendFormat: @" %@ '%@'", [o className], [o title]];
	return s;
}
#define SWAP(C, S, N) method_exchangeImplementations(class_getInstanceMethod(C, @selector(S)), class_getInstanceMethod(C, @selector(N)))
@implementation NSApplication (Spy)
- (void)spy_sendEvent: (NSEvent *)e
{
	bool key = [e type] == NSEventTypeKeyDown || [e type] == NSEventTypeKeyUp;
	if (!key) { [self spy_sendEvent: e]; return; }
	say([NSString stringWithFormat: @"%@ %d for %@: %@", [e type] == NSEventTypeKeyDown ? @"KEY" : @"(key up)", [e keyCode], [[e window] className], State()]);
	in_key = true; depth++; [self spy_sendEvent: e]; depth--; in_key = false;
	say([@"over: " stringByAppendingString: State()]);
}
- (BOOL)spy_sendAction: (SEL)a to: (id)t from: (id)f { if (in_key) say([NSString stringWithFormat: @"action %@ to %@ from %@", NSStringFromSelector(a), Who(t), Who(f)]); depth++; BOOL r = [self spy_sendAction: a to: t from: f]; depth--; if (in_key) say([NSString stringWithFormat: @"action gives %d", r]); return r; }
@end
@implementation NSWindow (Spy)
- (BOOL)spy_performKeyEquivalent: (NSEvent *)e { if (in_key) say([NSString stringWithFormat: @"%@ performKeyEquivalent", [self className]]); depth++; BOOL r = [self spy_performKeyEquivalent: e]; depth--; if (in_key) say([NSString stringWithFormat: @"performKeyEquivalent gives %d", r]); return r; }
- (void)spy_keyDown: (NSEvent *)e { say([NSString stringWithFormat: @"%@ keyDown", [self className]]); depth++; [self spy_keyDown: e]; depth--; }
@end
@implementation NSButtonCell (Spy)
- (void)spy_performClick: (id)s { say([NSString stringWithFormat: @"cell '%@' performClick", [self title]]); depth++; [self spy_performClick: s]; depth--; }
@end
@implementation NSButton (Spy)
- (void)spy_performClick: (id)s { say([NSString stringWithFormat: @"button '%@' performClick", [self title]]); depth++; [self spy_performClick: s]; depth--; }
- (BOOL)spy_performKeyEquivalent: (NSEvent *)e { BOOL r = [self spy_performKeyEquivalent: e]; if (in_key) say([NSString stringWithFormat: @"button '%@' performKeyEquivalent gives %d (hidden %d)", [self title], r, [self isHiddenOrHasHiddenAncestor]]); return r; }
@end
@implementation NSTextField (Spy)
- (void)spy_textDidEndEditing: (NSNotification *)n { say([NSString stringWithFormat: @"%@ textDidEndEditing, by %@", [self className], [[n userInfo] objectForKey: @"NSTextMovement"]]); depth++; [self spy_textDidEndEditing: n]; depth--; }
@end
@implementation NSTextView (Spy)
- (void)spy_keyDown: (NSEvent *)e { say([NSString stringWithFormat: @"%@ keyDown", Who(self)]); depth++; [self spy_keyDown: e]; depth--; }
- (void)spy_insertNewline: (id)s { say([NSString stringWithFormat: @"%@ insertNewline", Who(self)]); depth++; [self spy_insertNewline: s]; depth--; }
@end
// (FIX=1: the view with the two buttons takes the keys of a colour panel, as the engine could have it)
@interface SpyFront: NSView
@end
@implementation SpyFront
- (BOOL)acceptsFirstResponder { return YES; }
@end
@implementation NSWindow (SpyFix)
- (void)spy_makeKeyAndOrderFront: (id)s
{
	if ([self isKindOfClass: [NSColorPanel class]]) { say([NSString stringWithFormat: @"opens, loop by itself %d, first responder %@, at first %@, content %@", [self autorecalculatesKeyViewLoop], Who([self firstResponder]), Who([self initialFirstResponder]), [[self contentView] className]]);
		object_setClass([self contentView], [SpyFront class]); [self setInitialFirstResponder: [self contentView]]; }
	[self spy_makeKeyAndOrderFront: s];
	if ([self isKindOfClass: [NSColorPanel class]]) { say([NSString stringWithFormat: @"is open, first responder %@", Who([self firstResponder])]);
		dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{ say([NSString stringWithFormat: @"a second later first responder %@", Who([self firstResponder])]); }); }
}
@end
__attribute__((constructor)) static void start(void)
{
	const char *name = getenv("SPY"); if (name == NULL) return; out = fopen(name, "a"); say([NSString stringWithFormat: @"in %@", [[NSProcessInfo processInfo] processName]]);
	@autoreleasepool {
		SWAP([NSApplication class], sendEvent:, spy_sendEvent:); SWAP([NSApplication class], sendAction:to:from:, spy_sendAction:to:from:);
		SWAP([NSWindow class], performKeyEquivalent:, spy_performKeyEquivalent:); SWAP([NSWindow class], keyDown:, spy_keyDown:);
		SWAP([NSButtonCell class], performClick:, spy_performClick:); SWAP([NSButton class], performClick:, spy_performClick:); SWAP([NSButton class], performKeyEquivalent:, spy_performKeyEquivalent:);
		SWAP([NSTextField class], textDidEndEditing:, spy_textDidEndEditing:); SWAP([NSTextView class], keyDown:, spy_keyDown:); SWAP([NSTextView class], insertNewline:, spy_insertNewline:);
		if (getenv("FIX") != NULL) SWAP([NSWindow class], makeKeyAndOrderFront:, spy_makeKeyAndOrderFront:);
	}
}
