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

// Makes the films that mac_player_check.py plays: FILE SECONDS [sound] [pictures]. A film is 320
// by 240, with ten pictures a second. They are red in its first second, green in the second one,
// blue in the third and then red again. The sound is one tone, on both sides.

#import <AVFoundation/AVFoundation.h>

#include <math.h>
#include <string.h>

static const int kWidth = 320, kHeight = 240, kPictures = 10, kRate = 44100;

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

static bool make_film(NSString *p_file, int p_seconds, bool p_has_sound, bool p_has_pictures)
{
	NSError *t_error = nil;
	AVAssetWriter *t_film = [AVAssetWriter assetWriterWithURL: [NSURL fileURLWithPath: p_file] fileType: AVFileTypeQuickTimeMovie error: &t_error];
	if (t_film == nil)
		return fail("a film", t_error);
	AVAssetWriterInput *t_pictures = nil, *t_sound = nil;
	AVAssetWriterInputPixelBufferAdaptor *t_adaptor = nil;
	CMAudioFormatDescriptionRef t_form = NULL;
	if (p_has_pictures)
	{
		// (each picture is a JPEG of its own, which every Mac can write without a graphics card)
		t_pictures = [AVAssetWriterInput assetWriterInputWithMediaType: AVMediaTypeVideo
			outputSettings: @{AVVideoCodecKey: AVVideoCodecTypeJPEG, AVVideoWidthKey: @(kWidth), AVVideoHeightKey: @(kHeight)}];
		t_adaptor = [AVAssetWriterInputPixelBufferAdaptor assetWriterInputPixelBufferAdaptorWithAssetWriterInput: t_pictures
			sourcePixelBufferAttributes: @{(id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA)}];
		[t_film addInput: t_pictures];
	}
	if (p_has_sound)
	{
		AudioStreamBasicDescription t_about = {};
		t_about.mSampleRate = kRate;
		t_about.mFormatID = kAudioFormatLinearPCM;
		t_about.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
		t_about.mBytesPerPacket = t_about.mBytesPerFrame = 4;
		t_about.mFramesPerPacket = 1;
		t_about.mChannelsPerFrame = 2;
		t_about.mBitsPerChannel = 16;
		if (CMAudioFormatDescriptionCreate(NULL, &t_about, 0, NULL, 0, NULL, NULL, &t_form) != 0)
			return fail("its sound", nil);
		t_sound = [AVAssetWriterInput assetWriterInputWithMediaType: AVMediaTypeAudio outputSettings: nil sourceFormatHint: t_form];
		[t_film addInput: t_sound];
	}
	if (![t_film startWriting])
		return fail("to begin", [t_film error]);
	[t_film startSessionAtSourceTime: kCMTimeZero];
	// (a tenth of a second of each at a time, as the one waits for the other)
	bool t_added = true;
	for (int i = 0; t_added && i < p_seconds * kPictures; i++)
	{
		for (AVAssetWriterInput *t_input in [t_film inputs])
			while (![t_input isReadyForMoreMediaData] && [t_film status] == AVAssetWriterStatusWriting)
				[NSThread sleepForTimeInterval: 0.005];
		if (t_adaptor != nil)
			t_added = add_picture(t_adaptor, i);
		if (t_added && t_sound != nil)
			t_added = add_sound(t_sound, t_form, i * (kRate / kPictures), kRate / kPictures);
	}
	if (!t_added)
		return fail("a part of it", [t_film error]);
	for (AVAssetWriterInput *t_input in [t_film inputs])
		[t_input markAsFinished];
	[t_film endSessionAtSourceTime: CMTimeMake(p_seconds, 1)];
	dispatch_semaphore_t t_over = dispatch_semaphore_create(0);
	[t_film finishWritingWithCompletionHandler: ^{ dispatch_semaphore_signal(t_over); }];
	dispatch_semaphore_wait(t_over, DISPATCH_TIME_FOREVER);
	return [t_film status] == AVAssetWriterStatusCompleted || fail("the end", [t_film error]);
}

int main(int argc, char **argv)
{
	@autoreleasepool
	{
		bool t_has_sound = false, t_has_pictures = false;
		for (int i = 3; i < argc; i++)
		{
			t_has_sound = t_has_sound || strcmp(argv[i], "sound") == 0;
			t_has_pictures = t_has_pictures || strcmp(argv[i], "pictures") == 0;
		}
		if (argc < 4 || !(t_has_sound || t_has_pictures))
		{
			fprintf(stderr, "use: %s FILE SECONDS [sound] [pictures]\n", argv[0]);
			return 2;
		}
		return make_film([NSString stringWithUTF8String: argv[1]], atoi(argv[2]), t_has_sound, t_has_pictures) ? 0 : 1;
	}
}
