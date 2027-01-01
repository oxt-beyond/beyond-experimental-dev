// An alias whose file is gone is looked up: without a place for the error, and with one that is released
#import <Cocoa/Cocoa.h>
int main(int argc, char **argv)
{
	bool take = atoi(argv[1]) != 0;
	@autoreleasepool {
		char folder[] = "/private/tmp/alias.XXXXXX"; mkdtemp(folder); NSString *f = @(folder), *file = [f stringByAppendingPathComponent: @"gone.txt"], *alias = [f stringByAppendingPathComponent: @"alias"];
		[@"x" writeToFile: file atomically: NO encoding: NSUTF8StringEncoding error: nil];
		NSData *d = [[NSURL fileURLWithPath: file] bookmarkDataWithOptions: NSURLBookmarkCreationSuitableForBookmarkFile includingResourceValuesForKeys: nil relativeToURL: nil error: nil];
		[NSURL writeBookmarkData: d toURL: [NSURL fileURLWithPath: alias] options: 0 error: nil]; unlink([file UTF8String]);
		for (int i = 0; i < 100; i++) @autoreleasepool {
			CFURLRef u = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)[alias UTF8String], [alias lengthOfBytesUsingEncoding: NSUTF8StringEncoding], false);
			CFErrorRef e1 = NULL, e2 = NULL; CFDataRef b = CFURLCreateBookmarkDataFromFile(NULL, u, take ? &e1 : NULL);
			Boolean stale; CFURLRef r = b == NULL ? NULL : CFURLCreateByResolvingBookmarkData(NULL, b, kCFBookmarkResolutionWithoutUIMask, NULL, NULL, &stale, take ? &e2 : NULL);
			if (i == 0) fprintf(stderr, "data %d, file %d, errors %d %d\n", b != NULL, r != NULL, e1 != NULL, e2 != NULL);
			if (e1) CFRelease(e1); if (e2) CFRelease(e2); if (r) CFRelease(r); if (b) CFRelease(b); CFRelease(u);
		}
	}
	return 0;
}
