#pragma once
#import <AVFoundation/AVFoundation.h>
#import <CoreAudio/CoreAudio.h>

// Apple's coupled input/output voice processor uses the system route. Never
// open it if doing so would replace the user's selected microphone.
static inline BOOL speakerRoute(AVCaptureDevice *device) {
    if (device.transportType != kAudioDeviceTransportTypeBuiltIn ||
        ![[AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeAudio].uniqueID
          isEqualToString:device.uniqueID]) return NO;
    AudioObjectPropertyAddress key = {kAudioHardwarePropertyDefaultOutputDevice,
        kAudioObjectPropertyScopeGlobal,kAudioObjectPropertyElementMain};
    AudioDeviceID output = kAudioObjectUnknown;
    UInt32 size = sizeof(output);
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject,&key,0,NULL,&size,&output)
        || output == kAudioObjectUnknown) return NO;
    key.mSelector = kAudioDevicePropertyTransportType;
    UInt32 transport = 0;
    size = sizeof(transport);
    return !AudioObjectGetPropertyData(output,&key,0,NULL,&size,&transport)
        && transport == kAudioDeviceTransportTypeBuiltIn;
}

// Preserve the converter's resampling state across taps. Only the converted
// mono samples are handed to the wake queue.
static inline AVAudioPCMBuffer *convertVoice(AVAudioConverter *converter, AVAudioPCMBuffer *buffer) {
    if (!buffer.frameLength || ![converter.inputFormat isEqual:buffer.format]) return nil;
    AVAudioFrameCount capacity = (AVAudioFrameCount)ceil(
        buffer.frameLength * converter.outputFormat.sampleRate/buffer.format.sampleRate) + 128;
    AVAudioPCMBuffer *out = [[AVAudioPCMBuffer alloc] initWithPCMFormat:converter.outputFormat
                                                         frameCapacity:capacity];
    if (!out) return nil;
    __block BOOL supplied = NO;
    AVAudioConverterOutputStatus status = [converter convertToBuffer:out error:nil
        withInputFromBlock:^AVAudioBuffer *(AVAudioPacketCount requested, AVAudioConverterInputStatus *state) {
            if (supplied) {
                *state = AVAudioConverterInputStatus_NoDataNow;
                return nil;
            }
            supplied = YES;
            *state = AVAudioConverterInputStatus_HaveData;
            return buffer;
        }];
    return status != AVAudioConverterOutputStatus_Error && out.frameLength ? out : nil;
}
