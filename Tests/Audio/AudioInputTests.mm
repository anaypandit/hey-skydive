#import "Audio/SpeakerInput.h"
#import "Audio/MicrophoneSelection.h"
#include <cassert>
#include <cmath>
#include <cstdio>

int main() {
    @autoreleasepool {
        for (UInt32 transport : {kAudioDeviceTransportTypeBuiltIn, kAudioDeviceTransportTypeUSB,
                kAudioDeviceTransportTypeBluetooth, kAudioDeviceTransportTypeBluetoothLE,
                kAudioDeviceTransportTypeContinuityCaptureWired, kAudioDeviceTransportTypeContinuityCaptureWireless})
            assert(mic::hardwareTransport(transport));
        for (UInt32 transport : {kAudioDeviceTransportTypeUnknown, kAudioDeviceTransportTypeAggregate,
                kAudioDeviceTransportTypeVirtual, kAudioDeviceTransportTypeHDMI,
                kAudioDeviceTransportTypeDisplayPort, kAudioDeviceTransportTypeAirPlay})
            assert(!mic::hardwareTransport(transport));
        assert(mic::microphoneTerminal(0x0201) && mic::microphoneTerminal(0x0402));
        assert(mic::microphoneTerminal(kAudioStreamTerminalTypeMicrophone));
        assert(mic::microphoneTerminal(kAudioStreamTerminalTypeUnknown)); // Continuity
        for (UInt32 type : {kAudioStreamTerminalTypeLine, kAudioStreamTerminalTypeDigitalAudioInterface,
                kAudioStreamTerminalTypeSpeaker, kAudioStreamTerminalTypeHeadphones,
                kAudioStreamTerminalTypeHDMI, kAudioStreamTerminalTypeDisplayPort})
            assert(!mic::microphoneTerminal(type));
        assert(!mic::hasMicrophoneStream(kAudioObjectUnknown));
        puts("PASS microphone transports, input terminals and unavailable hardware");
        for (int rate : {16000, 24000, 44100, 48000}) for (int channels : {1,2}) {
            auto source = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:rate channels:channels];
            auto target = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:16000 channels:1];
            auto converter = [[AVAudioConverter alloc] initFromFormat:source toFormat:target];
            converter.channelMap = @[@0];
            int frames = 0;
            double sum = 0;
            for (int i=0; i<100; i++) {
                auto b = [[AVAudioPCMBuffer alloc] initWithPCMFormat:source frameCapacity:rate/100];
                b.frameLength = rate/100;
                for (int j=0;j<b.frameLength;j++) {
                    b.floatChannelData[0][j] = .2*sin(2*M_PI*500*(j+i*b.frameLength)/rate);
                    if (channels > 1) b.floatChannelData[1][j] = -b.floatChannelData[0][j];
                }
                auto pcm = convertVoice(converter,b);
                frames += pcm.frameLength;
                for (int j=0; j<pcm.frameLength; j++) {
                    double v = pcm.floatChannelData[0][j];
                    sum += v*v;
                }
            }
            printf("%d Hz, %d channels -> %d samples, RMS %.4f\n",rate,channels,frames,sqrt(sum/frames));
            assert(frames>15800 && frames<=16000);
            assert(fabs(sqrt(sum/frames) - .1414)<.005);
        }
    }
}
