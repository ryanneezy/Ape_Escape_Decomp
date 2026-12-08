/* audio_out_apple.c: AudioUnit-based audio output (T32).
 *
 * Uses the default output AudioUnit (kAudioUnitSubType_DefaultOutput on
 * macOS, kAudioUnitSubType_RemoteIO on iOS). Pulls PCM from spu_read_output
 * in a render callback on the real-time audio thread.
 *
 * Target latency: ~20 ms (1024 frames at 44100 Hz). */

#include "audio_out.h"
#include "spu.h"
#include "xa_stream.h"
#include "native/port_settings.h"
#include <AudioToolbox/AudioToolbox.h>
#include <stdatomic.h>
#include <string.h>

#if TARGET_OS_IPHONE
#import <AVFoundation/AVFoundation.h>
#endif

static AudioComponentInstance s_audioUnit = NULL;
static atomic_int s_muted = 0;
static atomic_int s_fast_forward = 0;

/* Temporary buffer for XA mixing. */
#define MAX_AUDIO_FRAMES 4096
static int16_t s_xa_mix_buf[MAX_AUDIO_FRAMES * 2];

static int16_t mix_clamp(int32_t a, int32_t b) {
    int32_t sum = a + b;
    if (sum < -32768) return -32768;
    if (sum >  32767) return  32767;
    return (int16_t)sum;
}

static OSStatus render_callback(
    void                        *inRefCon,
    AudioUnitRenderActionFlags  *ioActionFlags,
    const AudioTimeStamp        *inTimeStamp,
    UInt32                       inBusNumber,
    UInt32                       inNumberFrames,
    AudioBufferList             *ioData)
{
    (void)inRefCon; (void)ioActionFlags; (void)inTimeStamp; (void)inBusNumber;

    int16_t *out = (int16_t *)ioData->mBuffers[0].mData;
    uint32_t frames = inNumberFrames;
    if (frames > MAX_AUDIO_FRAMES) frames = MAX_AUDIO_FRAMES;

    if (atomic_load_explicit(&s_muted, memory_order_relaxed)) {
        memset(out, 0, frames * 2 * sizeof(int16_t));
        return noErr;
    }

    int ff = atomic_load_explicit(&s_fast_forward, memory_order_relaxed);
    if (ff && ae_audio_ff_mode() == AE_AUDIO_FF_MUTE) {
        memset(out, 0, frames * 2 * sizeof(int16_t));
        spu_drain_output(frames);
        xa_stream_drain(frames);
        return noErr;
    }

    /* Read SPU output. */
    uint32_t got = spu_read_output(out, frames);
    if (got < frames) {
        memset(out + got * 2, 0, (frames - got) * 2 * sizeof(int16_t));
    }

    /* Mix in XA audio. */
    uint32_t xa_got = xa_stream_read(s_xa_mix_buf, frames);
    for (uint32_t i = 0; i < xa_got * 2; i++) {
        out[i] = mix_clamp(out[i], s_xa_mix_buf[i]);
    }

    return noErr;
}

#if TARGET_OS_IPHONE
static void audio_session_setup(void) {
    AVAudioSession *session = [AVAudioSession sharedInstance];
    NSError *err = nil;
    [session setCategory:AVAudioSessionCategoryPlayback
             withOptions:AVAudioSessionCategoryOptionMixWithOthers
                   error:&err];
    if (err) NSLog(@"ApeEscape: audio session category error: %@", err);
    [session setActive:YES error:&err];
    if (err) NSLog(@"ApeEscape: audio session activate error: %@", err);
}

static void audio_session_teardown(void) {
    NSError *err = nil;
    [[AVAudioSession sharedInstance] setActive:NO
                                   withOptions:AVAudioSessionSetActiveOptionNotifyOthersOnDeactivation
                                         error:&err];
    (void)err;
}
#endif

int audio_out_start(void) {
    if (s_audioUnit) return 0;

#if TARGET_OS_IPHONE
    audio_session_setup();
#endif

    AudioComponentDescription desc = {
        .componentType         = kAudioUnitType_Output,
#if TARGET_OS_IPHONE
        .componentSubType      = kAudioUnitSubType_RemoteIO,
#else
        .componentSubType      = kAudioUnitSubType_DefaultOutput,
#endif
        .componentManufacturer = kAudioUnitManufacturer_Apple,
    };

    AudioComponent comp = AudioComponentFindNext(NULL, &desc);
    if (!comp) return -1;

    OSStatus err = AudioComponentInstanceNew(comp, &s_audioUnit);
    if (err != noErr) return -1;

    AudioStreamBasicDescription fmt = {
        .mSampleRate       = 44100.0,
        .mFormatID         = kAudioFormatLinearPCM,
        .mFormatFlags      = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked,
        .mBytesPerPacket   = 4,  /* 2 channels * 2 bytes */
        .mFramesPerPacket  = 1,
        .mBytesPerFrame    = 4,
        .mChannelsPerFrame = 2,
        .mBitsPerChannel   = 16,
    };

    err = AudioUnitSetProperty(s_audioUnit,
        kAudioUnitProperty_StreamFormat,
        kAudioUnitScope_Input, 0,
        &fmt, sizeof(fmt));
    if (err != noErr) goto fail;

    AURenderCallbackStruct cb = {
        .inputProc = render_callback,
        .inputProcRefCon = NULL,
    };
    err = AudioUnitSetProperty(s_audioUnit,
        kAudioUnitProperty_SetRenderCallback,
        kAudioUnitScope_Input, 0,
        &cb, sizeof(cb));
    if (err != noErr) goto fail;

    err = AudioUnitInitialize(s_audioUnit);
    if (err != noErr) goto fail;

    err = AudioOutputUnitStart(s_audioUnit);
    if (err != noErr) goto fail;

    return 0;

fail:
    AudioComponentInstanceDispose(s_audioUnit);
    s_audioUnit = NULL;
    return -1;
}

void audio_out_stop(void) {
    if (!s_audioUnit) return;
    AudioOutputUnitStop(s_audioUnit);
    AudioUnitUninitialize(s_audioUnit);
    AudioComponentInstanceDispose(s_audioUnit);
    s_audioUnit = NULL;

#if TARGET_OS_IPHONE
    audio_session_teardown();
#endif
}

void audio_out_set_mute(int mute) {
    atomic_store_explicit(&s_muted, mute, memory_order_relaxed);
}

void audio_out_set_fast_forward(int active) {
    atomic_store_explicit(&s_fast_forward, active, memory_order_relaxed);
}

int audio_out_is_running(void) {
    return s_audioUnit != NULL;
}
