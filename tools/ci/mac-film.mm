/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

// Makes the films that mac_player_check.py plays: FILE SECONDS PART..., where each PART is "sound"
// or "pictures", and becomes the next track. The pictures are 320 by 240, ten a second: red in the
// first second, green in the second one, blue in the third and then red again. The sound is one
// tone, on both sides.

#import <AVFoundation/AVFoundation.h>

#include <math.h>
#include <string.h>

static const int kWidth = 320, kHeight = 240, kPictures = 10, kRate = 44100;

// Gives a track its tenth of a second with that number
typedef bool (^Adder)(int p_number);

static bool fail(const char *p_what, NSError *p_error)
{
	fprintf(stderr, "%s: %s\n", p_what, [[p_error description] UTF8String] ?: "no reason given");
	return false;
}

static bool add_picture(AVAssetWriterInputPixelBufferAdaptor *p_to, int p_number)
{
	CVPixelBufferRef t_picture = NULL;
	if (CVPixelBufferCreate(NULL, kWidth, kHeight, kCVPixelFormatType_32BGRA, NULL, &t_picture) != kCVReturnSuccess)
		return false;
	CVPixelBufferLockBaseAddress(t_picture, 0);
	uint8_t *t_row = (uint8_t *)CVPixelBufferGetBaseAddress(t_picture);
	const uint8_t t_pixels[3][4] = {{0, 0, 255, 255}, {0, 255, 0, 255}, {255, 0, 0, 255}};
	for (int y = 0; y < kHeight; y++, t_row += CVPixelBufferGetBytesPerRow(t_picture))
		for (int x = 0; x < kWidth; x++)
			memcpy(t_row + 4 * x, t_pixels[p_number / kPictures % 3], 4);
	CVPixelBufferUnlockBaseAddress(t_picture, 0);
	bool t_added = [p_to appendPixelBuffer: t_picture withPresentationTime: CMTimeMake(p_number, kPictures)];
	CVPixelBufferRelease(t_picture);
	return t_added;
}

static bool add_sound(AVAssetWriterInput *p_to, CMAudioFormatDescriptionRef p_form, int p_first, int p_count)
{
	const size_t t_size = (size_t)p_count * 4;
	CMBlockBufferRef t_bytes = NULL;
	CMSampleBufferRef t_sound = NULL;
	if (CMBlockBufferCreateWithMemoryBlock(NULL, NULL, t_size, NULL, NULL, 0, t_size, kCMBlockBufferAssureMemoryNowFlag, &t_bytes) != 0)
		return false;
	int16_t *t_samples = (int16_t *)malloc(t_size);
	for (int i = 0; i < p_count; i++)
		t_samples[2 * i] = t_samples[2 * i + 1] = (int16_t)(3000 * sin((p_first + i) * 2 * M_PI * 440 / kRate));
	bool t_added = CMBlockBufferReplaceDataBytes(t_samples, t_bytes, 0, t_size) == 0 &&
		CMAudioSampleBufferCreateReadyWithPacketDescriptions(NULL, t_bytes, p_form, p_count, CMTimeMake(p_first, kRate), NULL, &t_sound) == 0 &&
		[p_to appendSampleBuffer: t_sound];
	free(t_samples);
	if (t_sound != NULL)
		CFRelease(t_sound);
	CFRelease(t_bytes);
	return t_added;
}

// Gives p_part all of its tenths of a second, each when the film wants it
static void add_all(AVAssetWriterInput *p_part, int p_count, dispatch_group_t p_parts, Adder p_add)
{
	__block int t_next = 0;
	dispatch_group_enter(p_parts);
	[p_part requestMediaDataWhenReadyOnQueue: dispatch_queue_create("part", DISPATCH_QUEUE_SERIAL) usingBlock: ^{
		while ([p_part isReadyForMoreMediaData])
			if (t_next == p_count || !p_add(t_next++))
			{
				[p_part markAsFinished];
				dispatch_group_leave(p_parts);
				return;
			}
	}];
}

// One more track for the film
static Adder add_pictures(AVAssetWriter *p_film)
{
	// (each picture is a JPEG of its own, which every Mac can write without a graphics card)
	AVAssetWriterInput *t_part = [AVAssetWriterInput assetWriterInputWithMediaType: AVMediaTypeVideo
		outputSettings: @{AVVideoCodecKey: AVVideoCodecTypeJPEG, AVVideoWidthKey: @(kWidth), AVVideoHeightKey: @(kHeight)}];
	AVAssetWriterInputPixelBufferAdaptor *t_to = [AVAssetWriterInputPixelBufferAdaptor
		assetWriterInputPixelBufferAdaptorWithAssetWriterInput: t_part
		sourcePixelBufferAttributes: @{(id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA)}];
	[p_film addInput: t_part];
	return ^(int i) { return add_picture(t_to, i); };
}

static Adder add_sounds(AVAssetWriter *p_film)
{
	AudioStreamBasicDescription t_about = {};
	t_about.mSampleRate = kRate;
	t_about.mFormatID = kAudioFormatLinearPCM;
	t_about.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
	t_about.mBytesPerPacket = t_about.mBytesPerFrame = 4;
	t_about.mFramesPerPacket = 1;
	t_about.mChannelsPerFrame = 2;
	t_about.mBitsPerChannel = 16;
	CMAudioFormatDescriptionRef t_form = NULL;
	if (CMAudioFormatDescriptionCreate(NULL, &t_about, 0, NULL, 0, NULL, NULL, &t_form) != 0)
		return nil;
	AVAssetWriterInput *t_part = [AVAssetWriterInput assetWriterInputWithMediaType: AVMediaTypeAudio outputSettings: nil sourceFormatHint: t_form];
	[p_film addInput: t_part];
	return ^(int i) { return add_sound(t_part, t_form, i * (kRate / kPictures), kRate / kPictures); };
}

static bool make_film(NSString *p_file, int p_seconds, NSArray<NSString *> *p_parts)
{
	NSError *t_error = nil;
	AVAssetWriter *t_film = [AVAssetWriter assetWriterWithURL: [NSURL fileURLWithPath: p_file] fileType: AVFileTypeQuickTimeMovie error: &t_error];
	if (t_film == nil)
		return fail("a film", t_error);
	NSMutableArray<Adder> *t_adders = [NSMutableArray array];
	for (NSString *t_part in p_parts)
	{
		Adder t_add = [t_part isEqualToString: @"sound"] ? add_sounds(t_film) : add_pictures(t_film);
		if (t_add == nil)
			return fail("one of its parts", nil);
		[t_adders addObject: t_add];
	}
	if (![t_film startWriting])
		return fail("to begin", [t_film error]);
	[t_film startSessionAtSourceTime: kCMTimeZero];
	// (the parts wait for each other, so that each has to come on its own)
	dispatch_group_t t_parts = dispatch_group_create();
	const dispatch_time_t t_late = dispatch_time(DISPATCH_TIME_NOW, 60 * (int64_t)NSEC_PER_SEC);
	for (NSUInteger i = 0; i < [t_adders count]; i++)
		add_all([[t_film inputs] objectAtIndex: i], p_seconds * kPictures, t_parts, [t_adders objectAtIndex: i]);
	if (dispatch_group_wait(t_parts, t_late) != 0)
		return fail("a part of it", [t_film error]);
	[t_film endSessionAtSourceTime: CMTimeMake(p_seconds, 1)];
	dispatch_group_enter(t_parts);
	[t_film finishWritingWithCompletionHandler: ^{ dispatch_group_leave(t_parts); }];
	if (dispatch_group_wait(t_parts, t_late) != 0)
		return fail("its end", [t_film error]);
	return [t_film status] == AVAssetWriterStatusCompleted || fail("the end", [t_film error]);
}

int main(int argc, char **argv)
{
	@autoreleasepool
	{
		NSMutableArray<NSString *> *t_parts = [NSMutableArray array];
		for (int i = 3; i < argc; i++)
			if (strcmp(argv[i], "sound") == 0 || strcmp(argv[i], "pictures") == 0)
				[t_parts addObject: [NSString stringWithUTF8String: argv[i]]];
		if ([t_parts count] == 0 || [t_parts count] != (NSUInteger)(argc - 3))
		{
			fprintf(stderr, "use: %s FILE SECONDS sound|pictures...\n", argv[0]);
			return 2;
		}
		return make_film([NSString stringWithUTF8String: argv[1]], atoi(argv[2]), t_parts) ? 0 : 1;
	}
}
