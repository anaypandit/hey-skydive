#pragma once
#import <AVFoundation/AVFoundation.h>
#import <CoreAudio/CoreAudio.h>

static inline BOOL bluetoothMic(AVCaptureDevice *device) {
    return device.transportType == kAudioDeviceTransportTypeBluetooth ||
           device.transportType == kAudioDeviceTransportTypeBluetoothLE;
}

// A Mac's built-in speakers and microphone can both appear in discovery after
// route changes. Check the input side before offering or selecting a device.
static inline BOOL hasAudioInput(AVCaptureDevice *device) {
    if (!device.connected || ![device hasMediaType:AVMediaTypeAudio]) return NO;
    CFStringRef uid = (__bridge CFStringRef)device.uniqueID;
    AudioObjectPropertyAddress key = {kAudioHardwarePropertyTranslateUIDToDevice,
        kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
    AudioDeviceID deviceID = kAudioObjectUnknown;
    UInt32 size = sizeof(deviceID);
    if (!uid || AudioObjectGetPropertyData(kAudioObjectSystemObject, &key, sizeof(uid), &uid,
                                          &size, &deviceID) || deviceID == kAudioObjectUnknown)
        return YES; // Some AVFoundation inputs have no corresponding HAL device.
    key.mSelector = kAudioDevicePropertyStreams;
    key.mScope = kAudioObjectPropertyScopeInput;
    if (AudioObjectGetPropertyDataSize(deviceID, &key, 0, nullptr, &size) != noErr)
        return YES; // Fall back to AVFoundation when stream information is unavailable.
    return size >= sizeof(AudioStreamID);
}

static inline NSArray<AVCaptureDevice *> *availableMicrophones() {
    NSArray *devices = [AVCaptureDeviceDiscoverySession discoverySessionWithDeviceTypes:@[AVCaptureDeviceTypeMicrophone]
        mediaType:AVMediaTypeAudio position:AVCaptureDevicePositionUnspecified].devices;
    NSMutableArray *inputs = [NSMutableArray array];
    for (AVCaptureDevice *device in devices)
        if (hasAudioInput(device)) [inputs addObject:device];
    return inputs;
}

static inline AVCaptureDevice *wakeMicrophone(NSArray<AVCaptureDevice *> *inputs,
                                            AVCaptureDevice *systemInput, NSString *choice, bool closed) {
    // Opening a Bluetooth mic can turn the AirPods play/pause gesture into
    // press-to-mute. Only open it when the user explicitly selected that mic.
    if (!choice && systemInput.connected && !bluetoothMic(systemInput) &&
        !(closed && systemInput.transportType == kAudioDeviceTransportTypeBuiltIn))
        return systemInput;

    for (AVCaptureDevice *device in inputs) {
        if (!device.connected) continue;
        BOOL builtIn = device.transportType == kAudioDeviceTransportTypeBuiltIn;
        if (closed && builtIn) continue;
        if (choice ? [choice isEqualToString:device.uniqueID] : builtIn) return device;
    }
    // Wait for an available mic. Never switch a pinned input or claim a headset
    // just because the lid closed.
    return nil;
}

static inline NSString *microphoneHint(AVCaptureDevice *device) {
    if (!device) return @"Automatic uses the Mac’s microphone when a Bluetooth headset is the default input.";
    if (bluetoothMic(device)) return @"Using this mic can turn play/pause into mic mute. Choose Automatic to keep playback controls.";
    return nil;
}
