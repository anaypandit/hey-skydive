#pragma once
#import <AVFoundation/AVFoundation.h>
#import <CoreAudio/CoreAudio.h>
#include <vector>

static inline BOOL bluetoothMic(AVCaptureDevice *device) {
    return device.transportType == kAudioDeviceTransportTypeBluetooth ||
           device.transportType == kAudioDeviceTransportTypeBluetoothLE;
}

namespace mic {
template<typename T>
static inline bool read(AudioObjectID object, AudioObjectPropertySelector property, T &value) {
    AudioObjectPropertyAddress key = {property, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
    UInt32 size = sizeof(value);
    return AudioObjectGetPropertyData(object, &key, 0, nullptr, &size, &value) == noErr && size == sizeof(value);
}

// Use the hardware transport, independent of the device's display name.
// Aggregate, virtual, display and remote playback routes aren't microphones.
static inline bool hardwareTransport(UInt32 transport) {
    switch (transport) {
        case kAudioDeviceTransportTypeBuiltIn:
        case kAudioDeviceTransportTypeUSB:
        case kAudioDeviceTransportTypeBluetooth:
        case kAudioDeviceTransportTypeBluetoothLE:
        case kAudioDeviceTransportTypeContinuityCaptureWired:
        case kAudioDeviceTransportTypeContinuityCaptureWireless:
        case kAudioDeviceTransportTypeThunderbolt:
        case kAudioDeviceTransportTypeFireWire:
        case kAudioDeviceTransportTypePCI:
        case kAudioDeviceTransportTypeAVB:
            return true;
        default:
            return false;
    }
}

static inline bool microphoneTerminal(UInt32 type) {
    // Some hardware reports raw USB Audio terminal codes, even on a built-in
    // mic. Continuity and some USB mics leave the terminal unspecified.
    return type == kAudioStreamTerminalTypeMicrophone ||
           type == kAudioStreamTerminalTypeHeadsetMicrophone ||
           type == kAudioStreamTerminalTypeReceiverMicrophone ||
           type == kAudioStreamTerminalTypeUnknown ||
           (type >= 0x0201 && type <= 0x0206) || (type >= 0x0401 && type <= 0x0405);
}

static inline bool hasMicrophoneStream(AudioDeviceID device) {
    UInt32 kind, transport, alive, hidden;
    if (!read(device, kAudioObjectPropertyClass, kind) || kind == kAudioAggregateDeviceClassID ||
        !read(device, kAudioDevicePropertyTransportType, transport) || !hardwareTransport(transport) ||
        !read(device, kAudioDevicePropertyDeviceIsAlive, alive) || !alive ||
        !read(device, kAudioDevicePropertyIsHidden, hidden) || hidden) return false;

    AudioObjectPropertyAddress key = {kAudioDevicePropertyStreams, kAudioObjectPropertyScopeInput,
                                      kAudioObjectPropertyElementMain};
    UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize(device, &key, 0, nullptr, &size) != noErr ||
        !size || size % sizeof(AudioStreamID)) return false;
    std::vector<AudioStreamID> streams(size / sizeof(AudioStreamID));
    if (AudioObjectGetPropertyData(device, &key, 0, nullptr, &size, streams.data()) != noErr) return false;
    for (size_t i = 0; i < size / sizeof(AudioStreamID); ++i) {
        AudioStreamBasicDescription format;
        UInt32 terminal;
        if (read(streams[i], kAudioStreamPropertyVirtualFormat, format) && format.mChannelsPerFrame &&
            read(streams[i], kAudioStreamPropertyTerminalType, terminal) && microphoneTerminal(terminal))
            return true;
    }
    return false;
}
} // namespace mic

// Discovery can include stale outputs during route changes. Only offer an
// input once Core Audio can verify it. The next refresh retries failed lookups.
static inline BOOL hasAudioInput(AVCaptureDevice *device) {
    if (!device.connected || ![device hasMediaType:AVMediaTypeAudio] || !device.uniqueID.length) return NO;
    CFStringRef uid = (__bridge CFStringRef)device.uniqueID;
    AudioObjectPropertyAddress key = {kAudioHardwarePropertyTranslateUIDToDevice,
        kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
    AudioDeviceID deviceID = kAudioObjectUnknown;
    UInt32 size = sizeof(deviceID);
    return AudioObjectGetPropertyData(kAudioObjectSystemObject, &key, sizeof(uid), &uid,
                                     &size, &deviceID) == noErr && deviceID != kAudioObjectUnknown &&
           mic::hasMicrophoneStream(deviceID);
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
    // Only select from the verified inputs, even when the system default is
    // an aggregate. Avoid opening a Bluetooth mic even briefly during setup.
    AVCaptureDevice *fallback = nil, *headset = nil;
    for (AVCaptureDevice *device in inputs) {
        if (!device.connected) continue;
        bool builtIn = device.transportType == kAudioDeviceTransportTypeBuiltIn;
        if (closed && builtIn) continue;
        if (choice) {
            if ([choice isEqualToString:device.uniqueID]) return device;
            continue;
        }
        if (systemInput.connected &&
            [device.uniqueID isEqualToString:systemInput.uniqueID]) {
            if (!bluetoothMic(device)) return device;
            headset = device;
        }
        if (builtIn && !fallback) fallback = device;
    }
    return fallback ?: headset;
}

static inline NSString *microphoneHint(AVCaptureDevice *device) {
    if (!device) return @"Follow the default microphone. Prefer the Mac mic over Bluetooth for clearer playback.";
    if (bluetoothMic(device)) return @"For stem play/pause, right-click the menu bar icon and enable AirPods Play/Pause.";
    return nil;
}
