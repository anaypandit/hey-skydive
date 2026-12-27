#import "Audio/Listener.h"
#import "WakeWord/WakePhrase.h"
#import "VoiceProfile/VoiceProfile.h"
#import "Audio/SpeakerInput.h"
#include "WakeWord/WakeWordDetector.hpp"
#include <memory>
#include <vector>

@interface Listener ()
@property (readwrite) double lastBuffer;
@property (readwrite) BOOL hasSignal;
@property (readwrite) BOOL hasProfile;
@property (atomic,readwrite) NSInteger nearCount;
@property (atomic) BOOL invalidated;
@property (readwrite) BOOL echoCancellationActive;
@property (readwrite, copy) NSString *error;
@end

@implementation Listener {
    AVCaptureSession *_session;
    AVAudioEngine *_engine;
    std::unique_ptr<Detector> _detector;
    std::unique_ptr<HeyGate> _heyGate;
    std::vector<float> _samples;
    std::unique_ptr<neural::Matcher> _matcher;
    std::unique_ptr<neural::Stream> _stream;
    float _cutoff;
    bool _fullPhraseBackup;
    int _wakeCooldown;
    double _lastNear;
    void (^_wake)(Listener *, double);
}

- (instancetype)initWithDevice:(AVCaptureDevice *)device wake:(void (^)(Listener *, double))wake {
    if ((self = [super init])) {
        _device = device;
        _wake = [wake copy];
    }
    return self;
}

// The input tap receives only microphone audio after system echo cancellation.
// Keep inference off the tap thread, using one serial queue per session.
- (BOOL)startSpeakerInput {
    if (!speakerRoute(_device)) return NO;
    AVAudioEngine *engine = [AVAudioEngine new];
    AVAudioInputNode *input = engine.inputNode;
    NSError *error = nil;
    if (![input setVoiceProcessingEnabled:YES error:&error] || !input.isVoiceProcessingEnabled)
        return NO;
    input.voiceProcessingAGCEnabled = YES;
    input.voiceProcessingOtherAudioDuckingConfiguration =
        (AVAudioVoiceProcessingOtherAudioDuckingConfiguration){NO, AVAudioVoiceProcessingOtherAudioDuckingLevelMin};
    AVAudioFormat *source = [input outputFormatForBus:0];
    if (source.sampleRate < 8000 || !source.channelCount) return NO;
    AVAudioFormat *target = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:16000 channels:1];
    AVAudioConverter *converter = [[AVAudioConverter alloc] initFromFormat:source toFormat:target];
    if (!converter) return NO;
    converter.channelMap = @[@0];
    dispatch_queue_t queue = dispatch_queue_create("skydive.speaker-input", DISPATCH_QUEUE_SERIAL);
    __weak Listener *weakSelf = self;
    AVAudioNodeTapBlock tap = ^(AVAudioPCMBuffer *buffer, AVAudioTime *time) {
        Listener *listener = weakSelf;
        if (!listener || listener.invalidated || !listener.echoCancellationActive) return;
        const double stamp = NSProcessInfo.processInfo.systemUptime;
        AVAudioPCMBuffer *pcm = convertVoice(converter, buffer);
        if (!pcm) return;
        dispatch_async(queue, ^{
            if (listener.invalidated || !listener.echoCancellationActive ||
                NSProcessInfo.processInfo.systemUptime - stamp > .5) return;
            [listener process:pcm.floatChannelData[0] count:(int)pcm.frameLength at:stamp];
        });
    };
    if (@available(macOS 27, *)) {
        if (![input installTapOnBus:0 bufferSize:1024 format:nil error:&error block:tap]) return NO;
    } else {
        [input installTapOnBus:0 bufferSize:1024 format:nil block:tap];
    }
    if (self.invalidated || ![engine startAndReturnError:&error] || !speakerRoute(_device)) {
        [input removeTapOnBus:0];
        [engine stop];
        return NO;
    }
    _engine = engine;
    self.echoCancellationActive = YES;
    return YES;
}

- (void)prepareModels:(NSString *)phrase resources:(NSString *)resources profile:(const neural::Profile &)profile {
    try {
        NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
        const std::string dir=resources.fileSystemRepresentation;
        _matcher = std::make_unique<neural::Matcher>(profile);
        NSString *sensitivity = [defaults stringForKey:@"Sensitivity"];
        _cutoff = _matcher->threshold(neural::sensitivity(sensitivity));
        self.hasProfile = _cutoff>0;
        _stream = std::make_unique<neural::Stream>(dir);
        if (wake::hasHey(phrase)) _heyGate=std::make_unique<HeyGate>(dir,phrase.length>14);
        // A new microphone can sound very different from the one used for
        // enrollment. In More sensitive, also check the entire default phrase.
        // Other profile matches and stricter sensitivity settings stay personal.
        _fullPhraseBackup = self.hasProfile && [phrase isEqualToString:@"Hey Skydive"] &&
                            [sensitivity isEqual:@"More sensitive"];
        if (!self.hasProfile || _fullPhraseBackup) {
            std::string encoded,spoken=phrase.UTF8String;
            const auto word=keywordForPhrase(dir,spoken,encoded);
            auto tuning = levels[0];
            for (auto option : levels)
                if ([sensitivity isEqualToString:@(option.name)]) tuning = option;
            _detector = std::make_unique<Detector>(dir,word,tuning);
        }
    } catch (const std::exception &e) {
        self.error = @(e.what());
    }
}

// The controller serializes session setup and teardown off the UI thread.
- (void)start {
    if (self.invalidated) return;
    NSString *phrase=wake::phrase(NSUserDefaults.standardUserDefaults);
    [self prepareModels:phrase resources:NSBundle.mainBundle.resourcePath profile:neural::loadProfile(phrase,_device.uniqueID)];
    if (self.invalidated || self.error) return;
    if (self.useSpeakerProcessing && [self startSpeakerInput]) return;
    if (self.invalidated) return;
    NSError *error = nil;
    AVCaptureDeviceInput *input = [AVCaptureDeviceInput deviceInputWithDevice:_device error:&error];
    AVCaptureAudioDataOutput *output = [AVCaptureAudioDataOutput new];
    _session = [AVCaptureSession new];
    if (!input || ![_session canAddInput:input]) {
        self.error = error.localizedDescription ?: @"Microphone unavailable";
        return;
    }
    [_session addInput:input];
    if (![_session canAddOutput:output]) {
        self.error = @"Audio output unavailable";
        return;
    }
    [_session addOutput:output];
    output.audioSettings = @{
        AVFormatIDKey: @(kAudioFormatLinearPCM), AVSampleRateKey: @16000,
        AVNumberOfChannelsKey: @1, AVLinearPCMBitDepthKey: @32,
        AVLinearPCMIsFloatKey: @YES, AVLinearPCMIsBigEndianKey: @NO,
        AVLinearPCMIsNonInterleaved: @NO
    };
    [output setSampleBufferDelegate:self queue:dispatch_queue_create("skydive.audio", DISPATCH_QUEUE_SERIAL)];
    if (self.invalidated) return;
    [_session startRunning];
    if (!_session.running) self.error = @"Couldn’t start microphone";
}

- (void)invalidate { self.invalidated = YES; }

- (void)stop {
    if (_engine) {
        self.echoCancellationActive = NO;
        [_engine.inputNode removeTapOnBus:0];
        [_engine stop];
        _engine = nil;
    }
    for (AVCaptureAudioDataOutput *output in _session.outputs)
        [output setSampleBufferDelegate:nil queue:NULL];
    [_session stopRunning];
    _session = nil;
}

- (void)captureOutput:(AVCaptureOutput *)output didOutputSampleBuffer:(CMSampleBufferRef)buffer
       fromConnection:(AVCaptureConnection *)connection {
    if (self.invalidated || self.playbackMuted || self.error || !CMSampleBufferDataIsReady(buffer)) return;
    auto description = CMSampleBufferGetFormatDescription(buffer);
    if (!description) return;
    auto format = CMAudioFormatDescriptionGetStreamBasicDescription(description);
    if (!format || format->mFormatID != kAudioFormatLinearPCM || format->mSampleRate != 16000 ||
        format->mChannelsPerFrame != 1 || format->mBitsPerChannel != 32 ||
        !(format->mFormatFlags & kAudioFormatFlagIsFloat)) {
        self.error = @"Unsupported microphone format";
        return;
    }
    auto data = CMSampleBufferGetDataBuffer(buffer);
    if (!data) return;
    auto bytes = CMBlockBufferGetDataLength(data);
    if (!bytes || bytes % sizeof(float)) return;
    _samples.resize(bytes / sizeof(float));
    if (CMBlockBufferCopyDataBytes(data, 0, bytes, _samples.data()) != noErr) return;
    [self process:_samples.data() count:(int)_samples.size() at:NSProcessInfo.processInfo.systemUptime];
}

// Take strong snapshots here, outside the C++ feed callback. Capturing its
// reference variables in a queued block leaves dangling stack addresses.
- (void)deliverExample:(NSData *)features to:(void (^)(NSData *))callback {
    if (!callback) return;
    dispatch_async(dispatch_get_main_queue(), ^{
        if (!self.invalidated && self.onExample==callback) callback(features);
    });
}

- (void)process:(const float *)samples count:(int)count at:(double)timestamp {
    if (self.invalidated || self.playbackMuted || self.error || !samples || count <= 0) return;
    self.lastBuffer = timestamp;
    // Distinguish a live signal from callbacks full of zeroes. No audio is logged.
    if (!self.hasSignal && std::any_of(samples, samples + count,
        [](float v){ return v > .0001f || v < -.0001f; })) self.hasSignal = YES;
    void (^example)(NSData *) = self.onExample;
    bool hit = false;
    try {
        if (example || _cutoff>0) {
            if (_heyGate) _heyGate->feed(samples,count);
            _stream->feed(samples,count,example!=nil,[&](const neural::Pattern &pattern) {
                // Empty data asks the setup window to prompt again without storing a sample.
                NSData *features=(_heyGate && !_heyGate->take(true)) ? NSData.data : neural::encodePattern(pattern);
                [self deliverExample:features to:example];
            },[&](const neural::Pattern &window) {
                float score=_matcher->score(window, _fullPhraseBackup);
                if(score>=_cutoff-.055f && timestamp-_lastNear>1.0) {
                    self.nearCount+=1;
                    _lastNear=timestamp;
                }
                if(score<_cutoff || (_heyGate && !_heyGate->take(false,_fullPhraseBackup)))return false;
                hit = true;
                return true;
            });
        }
        if (!example && _detector) {
            // Always feed both streams so their positions cannot drift. A
            // single utterance can reach the two recognizers at different times.
            bool phraseHit = _detector->feed(samples,count);
            hit = hit || phraseHit;
            if (_fullPhraseBackup) {
                _wakeCooldown = std::max(0, _wakeCooldown-count);
                if (_wakeCooldown) hit = false;
                if (hit) _wakeCooldown = 16000; // one second of 16 kHz input
            }
        }
    } catch (const std::exception &) {
        self.error=@"Wake engine unavailable";
        return;
    }
    if (!example && hit) {
        dispatch_async(dispatch_get_main_queue(), ^{ if (!self.invalidated && !self.playbackMuted) self->_wake(self, timestamp); });
    }
}
@end
