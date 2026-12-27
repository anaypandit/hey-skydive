#pragma once
#import "Audio/MicrophoneSelection.h"
#include <dlfcn.h>
#include <unistd.h>

#include "Audio/PlaybackWindow.hpp"

namespace headset {
static inline bool processes(std::vector<AudioObjectID> &objects) {
    AudioObjectPropertyAddress key = {kAudioHardwarePropertyProcessObjectList,
        kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
    UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &key, 0, nullptr, &size) ||
        !size || size % sizeof(AudioObjectID)) return false;
    objects.resize(size / sizeof(AudioObjectID));
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &key, 0, nullptr, &size, objects.data()))
        return false;
    objects.resize(size / sizeof(AudioObjectID));
    return true;
}

// Read routing metadata only. No taps, player names, audio or media titles.
static inline bool playingToHeadphones() {
    AudioDeviceID output = kAudioObjectUnknown;
    UInt32 transport = 0;
    if (!mic::read(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice, output) ||
        !mic::read(output, kAudioDevicePropertyTransportType, transport) ||
        (transport != kAudioDeviceTransportTypeBluetooth && transport != kAudioDeviceTransportTypeBluetoothLE))
        return false;
    std::vector<AudioObjectID> objects;
    if (!processes(objects)) return false;
    for (auto object : objects) {
        UInt32 running = 0;
        if (!mic::read(object, kAudioProcessPropertyIsRunningOutput, running) || !running) continue;
        AudioObjectPropertyAddress devices = {kAudioProcessPropertyDevices,
            kAudioObjectPropertyScopeOutput, kAudioObjectPropertyElementMain};
        UInt32 bytes = 0;
        if (AudioObjectGetPropertyDataSize(object, &devices, 0, nullptr, &bytes) ||
            !bytes || bytes % sizeof(AudioDeviceID)) continue;
        std::vector<AudioDeviceID> routes(bytes / sizeof(AudioDeviceID));
        if (AudioObjectGetPropertyData(object, &devices, 0, nullptr, &bytes, routes.data())) continue;
        for (size_t j = 0; j < bytes / sizeof(AudioDeviceID); ++j)
            if (routes[j] == output) return true;
    }
    return false;
}

// A background wake listener should yield to a call, even when the call
// uses another input. Only inspect running flags and process IDs.
enum class Capture { unknown, idle, ours, shared };

static inline Capture capture() {
    std::vector<AudioObjectID> objects;
    if (!processes(objects)) return Capture::unknown;
    Capture result = Capture::idle;
    for (auto object : objects) {
        UInt32 active = 0;
        if (!mic::read(object, kAudioProcessPropertyIsRunningInput, active)) return Capture::unknown;
        if (!active) continue;
        pid_t pid = 0;
        if (!mic::read(object, kAudioProcessPropertyPID, pid)) return Capture::unknown;
        if (pid != getpid()) return Capture::shared;
        result = Capture::ours;
    }
    return result;
}

// Optional private macOS transport for the current Now Playing session.
// Don't read media metadata, launch a player, send keys or request more access.
using SendCommand = Boolean (*)(int, CFDictionaryRef);
static inline SendCommand command() {
    static SendCommand send = []() -> SendCommand {
        void *library = dlopen("/System/Library/PrivateFrameworks/MediaRemote.framework/MediaRemote",
                               RTLD_LAZY | RTLD_LOCAL);
        return library ? reinterpret_cast<SendCommand>(dlsym(library, "MRMediaRemoteSendCommand")) : nullptr;
    }();
    return send;
}

static inline bool toggle() {
    constexpr int togglePlayPause = 2;
    return command() && command()(togglePlayPause, nullptr);
}
} // namespace headset
