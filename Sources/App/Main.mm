#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#import <ServiceManagement/ServiceManagement.h>
#import <IOKit/IOKitLib.h>
#import <CoreAudio/CoreAudio.h>
#import "Audio/Listener.h"
#import "Audio/MicrophoneSelection.h"
#import "Audio/HeadsetPlayback.h"
#import "WakeWord/WakePhrase.h"
#import "Audio/SpeakerInput.h"
#import "VoiceProfile/VoiceProfile.h"
#import "Skydive/VoiceControl.h"
#import "Skydive/SkydiveAccess.h"
#include <algorithm>
#include "WakeWord/WakeWordDetector.hpp"
#include "Skydive/ActivationGuard.hpp"
#import "Skydive/SkydiveState.h"

static NSUserDefaults *prefs() { return NSUserDefaults.standardUserDefaults; }
static double now() { return NSProcessInfo.processInfo.systemUptime; }

static bool unlockedConsole() {
    NSDictionary *session = CFBridgingRelease(CGSessionCopyCurrentDictionary());
    return [session[(__bridge NSString *)kCGSessionOnConsoleKey] boolValue] &&
           ![session[@"CGSSessionScreenIsLocked"] boolValue];
}

static bool chatOpen() {
    for (NSString *identifier in @[@"com.openai.codex", @"com.openai.chat"]) {
        for (NSRunningApplication *app in [NSRunningApplication runningApplicationsWithBundleIdentifier:identifier]) {
            if (!app.terminated && app.finishedLaunching &&
                [app.bundleURL.lastPathComponent isEqualToString:@"ChatGPT.app"]) return true;
        }
    }
    return false;
}

static bool lidClosed() {
    io_service_t root = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("IOPMrootDomain"));
    if (!root) return false;
    NSNumber *closed = CFBridgingRelease(IORegistryEntryCreateCFProperty(root,
        CFSTR("AppleClamshellState"), kCFAllocatorDefault, 0));
    IOObjectRelease(root);
    return closed.boolValue;
}

static AVCaptureDevice *selectedMic(bool closed) {
    NSString *choice = [prefs() stringForKey:@"Input"];
    AVCaptureDevice *device = choice ? nil : [AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeAudio];
    return wakeMicrophone(availableMicrophones(), device, choice, closed);
}

static NSURL *chatURL() {
    NSWorkspace *workspace=NSWorkspace.sharedWorkspace;
    for (NSString *identifier in @[@"com.openai.codex",@"com.openai.chat"]) {
        for (NSURL *url in [workspace URLsForApplicationsWithBundleIdentifier:identifier]) {
            if ([url.lastPathComponent isEqual:@"ChatGPT.app"] &&
                [[NSBundle bundleWithURL:url].bundleIdentifier isEqual:identifier]) return url;
        }
    }
    return nil;
}

static BOOL openPrivacyPane(NSString *name) {
    NSString *url=[@"x-apple.systempreferences:com.apple.preference.security?Privacy_" stringByAppendingString:name];
    return [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:url]];
}

#include "Setup/AccessibilityGuide.inc"
#include "App/ListeningBadge.inc"

@interface WakePanel : NSPanel
@property(nonatomic) BOOL fading;
@property(nonatomic,strong) CADisplayLink *transition;
@property(nonatomic) CGFloat expansion, fromExpansion, toExpansion;
@property(nonatomic) NSPoint originInPanel;
@property(nonatomic) BOOL reduceMotion;
@property(nonatomic,weak) NSView *surface;
@property(nonatomic) CFTimeInterval began, duration;
- (void)fadeIn;
- (void)fadeOut;
@end
@implementation WakePanel
// Keep the controls at their final layout. Transform the glass and its contents
// together in the window's unflipped coordinate space, relative to the status item.
- (void)applyExpansion:(CGFloat)value {
    self.expansion=value;
    CGFloat size=self.reduceMotion ? 1 : 0.045 + .955*value;
    NSPoint anchor=self.originInPanel;
    CATransform3D transform=CATransform3DMakeScale(size,size,1);
    // The wrapper layer's sublayer transform is relative to its anchor point.
    CALayer *host=self.contentView.layer;
    CGPoint pivot=CGPointMake(host.bounds.size.width*host.anchorPoint.x,
                              host.bounds.size.height*host.anchorPoint.y);
    if (host.geometryFlipped) anchor.y=host.bounds.size.height-anchor.y;
    transform.m41=(anchor.x-pivot.x)*(1-size);
    transform.m42=(anchor.y-pivot.y)*(1-size);
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    host.sublayerTransform=transform;
    [CATransaction commit];
    self.alphaValue=self.reduceMotion ? value : 1-pow(1-value,3);
}
- (void)step:(CADisplayLink *)link {
    if (link!=self.transition) return;
    double t=std::clamp((CACurrentMediaTime()-self.began)/self.duration,0.,1.);
    double progress=self.fading ? t*t*(2-t) : 1-pow(1-t,3);
    [self applyExpansion:self.fromExpansion+(self.toExpansion-self.fromExpansion)*progress];
    if (t>=1) {
        [link invalidate];
        self.transition=nil;
        if (self.fading) [self close];
        else [self invalidateShadow];
    }
}
- (void)transitionTo:(CGFloat)target {
    [self.transition invalidate];
    self.transition=nil;
    self.fromExpansion=self.expansion;
    self.toExpansion=target;
    self.fading=(target==0);
    self.ignoresMouseEvents=self.fading;
    self.reduceMotion=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
    self.duration=(self.fading ? .225 : .31)*sqrt(fabs(target-self.fromExpansion));
    if (self.reduceMotion) self.duration*=.35;
    if (self.duration<.008) {
        [self applyExpansion:target];
        if (self.fading) [self close];
        return;
    }
    NSScreen *screen=self.screen ?: NSScreen.mainScreen;
    self.transition=[screen displayLinkWithTarget:self selector:@selector(step:)];
    self.began=CACurrentMediaTime();
    [self.transition addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}
- (void)fadeIn {
    if (!self.visible) {
        self.reduceMotion=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
        [self applyExpansion:0];
    }
    [self makeKeyAndOrderFront:nil];
    [self.contentView layoutSubtreeIfNeeded];
    [self displayIfNeeded];
    [self transitionTo:1];
}
- (void)fadeOut {
    if (!self.fading && self.visible) [self transitionTo:0];
}
- (void)close {
    [self.transition invalidate];
    self.transition=nil;
    [super close];
}
- (BOOL)canBecomeKeyWindow { return YES; }
- (void)mouseDown:(NSEvent *)event {
    if (!NSPointInRect(event.locationInWindow,self.surface.frame)) [self fadeOut];
    else [super mouseDown:event];
}
- (void)cancelOperation:(id)sender { [self fadeOut]; }
@end

// Keep the primary action blue even when the user has a different macOS accent.
@interface SetupButtonCell : NSButtonCell
@property(nonatomic) BOOL secondary;
@end

@implementation SetupButtonCell
- (void)drawWithFrame:(NSRect)frame inView:(NSView *)view {
    CGFloat radius=NSHeight(frame)*.5;
    NSColor *fill=self.secondary ? [NSColor.labelColor colorWithAlphaComponent:self.highlighted ? .18 : .09] :
        (self.highlighted ? [NSColor colorWithSRGBRed:.0 green:.28 blue:.69 alpha:1] :
                         [NSColor colorWithSRGBRed:.02 green:.39 blue:.87 alpha:1]);
    [fill setFill];
    [[NSBezierPath bezierPathWithRoundedRect:frame xRadius:radius yRadius:radius] fill];
    NSDictionary *style=@{NSForegroundColorAttributeName:self.secondary ? NSColor.labelColor : NSColor.whiteColor,
        NSFontAttributeName:[NSFont systemFontOfSize:13 weight:NSFontWeightSemibold]};
    NSSize size=[self.title sizeWithAttributes:style];
    [self.title drawAtPoint:NSMakePoint(NSMidX(frame)-size.width/2, NSMidY(frame)-size.height/2) withAttributes:style];
}
@end

@interface App : NSObject <NSApplicationDelegate, NSMenuDelegate, NSWindowDelegate>
@end

@implementation App {
    NSStatusItem *_icon;
    WakePanel *_panel;
    id _outsideClick;
    NSTimeInterval _lastIconPress;
    NSInteger _lastIconEvent;
    ListeningBadge *_summary;
    NSSwitch *_pauseSwitch, *_loginSwitch, *_heySwitch;
    NSTextField *_spokenPreview;
    Listener *_listener;
    Listener *_playbackSource;
    id _playbackObserver;
    headset::PlaybackWindow _playbackWindow;
    dispatch_queue_t _sessions;
    NSString *_status;
    VoiceControl *_voice;
    BOOL _diagnostics, _testOnce, _settingUp, _recordingExamples, _listenOnly;
    NSUInteger _detections, _requests, _confirmations;
    double _testDeadline;
    double _lastTrigger, _started;
    BOOL _bypassSpeakerProcessing;
    NSTimer *_voicePoll;
    BOOL _locked, _asleep, _inactive, _askedMic, _showRecovery, _guidingAccess, _profileJustSaved;
    NSView *_nextStep;
    NSTextField *_stepTitle, *_stepHelp;
    NSButton *_stepAction, *_stepSettings;
    AccessGuide *_accessGuide;
    BOOL _requestedControl, _guidedSetupAccess;
}

- (void)applicationDidFinishLaunching:(NSNotification *)note {
    wake::migrate(prefs());
    [prefs() registerDefaults:@{@"WakeWord": @"Skydive", @"Sensitivity": @(levels[1].name)}];
    _voice = [VoiceControl new];
    NSArray *args = NSProcessInfo.processInfo.arguments;
    _diagnostics = [args containsObject:@"--diagnostics"];
    _listenOnly = _diagnostics && [args containsObject:@"--listen-only"];
    for (NSString *key in @[@"DetectedCount",@"RequestCount",@"ConfirmedCount",@"NearCount",@"Retried",@"ListenOnly"]) {
        if (_diagnostics) [prefs() setInteger:0 forKey:key];
        else [prefs() removeObjectForKey:key];
    }
    if (_listenOnly) {
        [prefs() setBool:YES forKey:@"ListenOnly"];
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 240*NSEC_PER_SEC),dispatch_get_main_queue(),^{
            self->_listenOnly=NO;
            [prefs() setBool:NO forKey:@"ListenOnly"];
        });
    }
    [prefs() removeObjectForKey:@"PanelCheck"];
    if (_diagnostics) [prefs() setInteger:SMAppService.mainAppService.status forKey:@"LoginCheck"];
    else [prefs() removeObjectForKey:@"LoginCheck"];
    if ([args containsObject:@"--show-panel"]) dispatch_after(dispatch_time(DISPATCH_TIME_NOW,NSEC_PER_SEC),dispatch_get_main_queue(),^{[self showPanel];});
    _testOnce = [args containsObject:@"--test-voice"];
    _testDeadline = now() + 8;
    [prefs() removeObjectForKey:@"Status"];
    [prefs() removeObjectForKey:@"VoiceCheck"];
    [prefs() removeObjectForKey:@"VoiceResult"];
    [prefs() removeObjectForKey:@"AudioSignal"];
    [prefs() removeObjectForKey:@"EchoCancellation"];
    [prefs() removeObjectForKey:@"Personalized"];
    _sessions = dispatch_queue_create("skydive.sessions", DISPATCH_QUEUE_SERIAL);
    _icon = [NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
    _icon.button.target=self;
    _icon.button.action=@selector(togglePanel:);
    [_icon.button sendActionOn:NSEventMaskLeftMouseDown | NSEventMaskRightMouseUp];
    NSNotificationCenter *workspace = NSWorkspace.sharedWorkspace.notificationCenter;
    for (NSString *event in @[NSWorkspaceWillSleepNotification, NSWorkspaceDidWakeNotification,
            NSWorkspaceSessionDidResignActiveNotification, NSWorkspaceSessionDidBecomeActiveNotification,
            NSWorkspaceDidLaunchApplicationNotification, NSWorkspaceDidTerminateApplicationNotification]) {
        [workspace addObserver:self selector:@selector(change:) name:event object:nil];
    }
    for (NSString *event in @[@"com.apple.screenIsLocked", @"com.apple.screenIsUnlocked"]) {
        [NSDistributedNotificationCenter.defaultCenter addObserver:self selector:@selector(change:)
            name:event object:nil suspensionBehavior:NSNotificationSuspensionBehaviorDeliverImmediately];
    }
    // A paused user's temporary retraining session must not resume after quit.
    if ([prefs() boolForKey:@"Paused"]) [prefs() removeObjectForKey:@"VoiceSetupRequested"];
    _showRecovery=[self needsSetupRecovery];
    [self reviewSetupShowingPanel:[args containsObject:@"--show-panel"]];
    [self refresh];
    if (_showRecovery || [_status isEqual:@"Allow Accessibility access"] || [_status isEqual:@"Waiting for ChatGPT"] ||
        ([_status isEqual:@"Allow Microphone access"] && !_askedMic)) [self showPanel];
    NSTimer *timer = [NSTimer timerWithTimeInterval:1 repeats:YES block:^(NSTimer *){ [self refresh]; }];
    timer.tolerance = .1;
    [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
}

- (BOOL)needsSetupRecovery {
    // 1.5.6 cleared both setup flags before recording the first sample.
    // A crash and an intentional skip look alike. Offer a choice once.
    return [prefs() boolForKey:@"ReviewedSetup"] && ![prefs() boolForKey:@"Paused"] &&
        ![prefs() boolForKey:@"VoiceSetupPending"] && ![prefs() boolForKey:@"VoiceSetupRequested"] &&
        ![prefs() boolForKey:@"VoiceSetupReviewedV2"] && !neural::readProfile(neural::profileURL());
}

- (void)reviewSetupShowingPanel:(BOOL)showPanel {
    BOOL first = ![prefs() boolForKey:@"ReviewedSetup"] && ![prefs() boolForKey:@"ConfiguredLogin"];
    // Older builds marked the invitation pending before asking to train.
    BOOL deferred = [prefs() boolForKey:@"VoiceSetupPending"] && ![prefs() boolForKey:@"Paused"];
    if (!first && !deferred) return;
    BOOL saved = neural::readProfile(neural::profileURL()) != nil;
    if (saved) [self clearSetupRequest];
    if (!first && (saved || [prefs() boolForKey:@"VoiceSetupRequested"])) return;
    [prefs() setBool:YES forKey:@"Paused"];
    [self showSetupWelcome:saved];
    [prefs() setBool:YES forKey:@"ReviewedSetup"];
    if (!showPanel)
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,NSEC_PER_SEC),dispatch_get_main_queue(),^{
            if ([prefs() boolForKey:@"VoiceSetupRequested"] && !self->_accessGuide.visible &&
                ![self->_status isEqual:@"Starting microphone…"] && ![self->_status isEqual:@"Allow Microphone access"])
                [self showPanel];
        });
}

- (void)change:(NSNotification *)note {
    NSString *n = note.name;
    if ([n isEqualToString:@"com.apple.screenIsLocked"]) _locked = YES;
    if ([n isEqualToString:@"com.apple.screenIsUnlocked"]) _locked = NO;
    if ([n isEqualToString:NSWorkspaceWillSleepNotification]) _asleep = YES;
    if ([n isEqualToString:NSWorkspaceDidWakeNotification]) _asleep = NO;
    if ([n isEqualToString:NSWorkspaceSessionDidResignActiveNotification]) _inactive = YES;
    if ([n isEqualToString:NSWorkspaceSessionDidBecomeActiveNotification]) _inactive = NO;
    [self refresh];
}

#include "App/HeadsetControls.inc"

- (void)stop {
    [self endPlaybackControls];
    [_voice cancel];
    Listener *old = _listener;
    [old invalidate];
    _listener = nil;
    if (old) dispatch_async(_sessions, ^{ [old stop]; });
}

- (void)show:(NSString *)text listening:(BOOL)live {
    if ([_status isEqualToString:text]) { if (_panel.visible) [self updatePanel]; return; }
    _status = text;
    if (_panel.visible) [self updatePanel];
    if (_diagnostics) [prefs() setObject:live ? @"Wake listener active" : text forKey:@"Status"];
    _icon.button.toolTip = [@"Hey Skydive • " stringByAppendingString:text];
    NSImage *image = [NSBundle.mainBundle imageForResource:live ? @"Active" : @"Idle"];
    [image setTemplate:YES];
    image.accessibilityDescription = _icon.button.toolTip;
    _icon.button.image = image;
}

- (void)idle:(NSString *)message {
    [self stop];
    [self show:message listening:NO];
}

- (void)refresh {
    [_voicePoll invalidate];
    _voicePoll = nil;
    if (_settingUp && !_recordingExamples && !_listener) return;
    // Retraining an existing profile may borrow the mic while paused.
    // Keep that preference intact after completion or cancellation.
    BOOL training = _recordingExamples || [prefs() boolForKey:@"VoiceSetupRequested"];
    if (!training && [prefs() boolForKey:@"Paused"]) return [self idle:@"Paused"];
    if (_locked || _asleep || _inactive || !unlockedConsole()) return [self idle:@"Waiting for unlock"];
    // Both permissions precede capture. Only deliberate setup can train
    // while ChatGPT is closed. A blocked step never starts the listener.
    AVAuthorizationStatus mic = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
    if (mic != AVAuthorizationStatusAuthorized) {
        [self idle:@"Allow Microphone access"];
        if (mic == AVAuthorizationStatusNotDetermined && !_askedMic) {
            _askedMic = YES;
            [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL granted){
                dispatch_async(dispatch_get_main_queue(), ^{
                    [self refresh];
                    if (!granted && ([prefs() boolForKey:@"VoiceSetupRequested"] || ![prefs() boolForKey:@"Paused"])) [self showPanel];
                });
            }];
        }
        return;
    }
    BOOL trusted=skydiveAccess();
    if (!trusted && _accessGuide.visible) [_accessGuide refreshTarget];
    if (trusted && _accessGuide) {
        if (_accessGuide.tile.dragging) return;
        BOOL wasOpen=_accessGuide.visible;
        _accessGuide.delegate=nil;
        [_accessGuide orderOut:nil];
        [_accessGuide close];
        _accessGuide=nil;
        if (wasOpen && !training) [self showPanel];
    }
    if (!training && !chatOpen()) return [self idle:@"Waiting for ChatGPT"];
    if (!trusted) {
        BOOL justOpened=[_status isEqual:@"Waiting for ChatGPT"];
        [self idle:@"Allow Accessibility access"];
        if (training && !_settingUp && !_guidedSetupAccess && !NSApp.modalWindow) {
            // Opening Settings can send a workspace notification synchronously.
            // Mark the step first to avoid opening it again on every poll.
            _guidedSetupAccess=YES;
            [self stepPrivacy:nil];
        } else if (justOpened) [self showPanel];
        return;
    }
    _guidedSetupAccess=NO;
    if (_voice.pending) {
        [self endPlaybackControls];
        return [self show:@"Checking Skydive voice…" listening:NO];
    }
    MicState state = [_voice readState];
    if (_diagnostics && ![_voice.diagnostic isEqualToString:[prefs() stringForKey:@"VoiceCheck"]])
        [prefs() setObject:_voice.diagnostic forKey:@"VoiceCheck"];
    switch (state) {
        case MicState::active: {
            // Re-arm promptly after Stop Voice. Keep the slower timer while
            // idle, locked, paused or waiting for permissions.
            __weak App *app = self;
            _voicePoll = [NSTimer scheduledTimerWithTimeInterval:.3 repeats:NO block:^(NSTimer *timer) {
                [app refresh];
            }];
            return [self idle:training ? @"Stop Skydive voice" : @"Skydive is listening • Wake word paused"];
        }
        case MicState::unknown: return [self idle:@"Checking Skydive microphone…"];
        case MicState::idle: break;
    }
    bool closed = lidClosed();
    AVCaptureDevice *device = selectedMic(closed);
    if (!device) return [self idle:closed ? @"Open lid or choose an external mic" : @"Choose an available microphone"];
    BOOL playback = !training && !_settingUp && bluetoothMic(device) && [prefs() boolForKey:@"HeadsetPlayback"];
    auto capture = playback ? headset::capture() : headset::Capture::unknown;
    if (capture == headset::Capture::shared) return [self idle:@"Mic in use"];
    // With Automatic, let the headphones handle media presses natively.
    // A named input, closed lid or setup session never borrows another mic.
    if (playback && !closed && ![prefs() stringForKey:@"Input"]) {
        if (_playbackWindow.update(now(), headset::playingToHeadphones())) {
            for (AVCaptureDevice *mic in availableMicrophones()) {
                if (mic.connected && mic.transportType == kAudioDeviceTransportTypeBuiltIn) {
                    device = mic;
                    playback = NO;
                    break;
                }
            }
        }
    } else {
        _playbackWindow = {};
    }
    if (!playback || capture == headset::Capture::unknown) [self endPlaybackControls];
    BOOL speakers = speakerRoute(device);
    if (!speakers) _bypassSpeakerProcessing = NO;
    BOOL processing = speakers && !_bypassSpeakerProcessing;
    if (_listener && (!_listener.device.connected || ![_listener.device.uniqueID isEqualToString:device.uniqueID]
        || _listener.useSpeakerProcessing != processing)) [self stop];
    if (_listener && now() - MAX(_started, _listener.lastBuffer) > 3) {
        // A stalled processing unit must not strand the listener in a retry loop.
        if (_listener.echoCancellationActive) _bypassSpeakerProcessing = YES;
        return [self idle:_listener.error ?: @"No audio • Retrying…"];
    }
    if (!_listener) {
        __weak App *weakSelf = self;
        _started = now();
        Listener *listener = [[Listener alloc] initWithDevice:device wake:^(Listener *source, double timestamp){
            [weakSelf trigger:source detectedAt:timestamp];
        }];
        listener.useSpeakerProcessing = processing;
        _listener = listener;
        if (playback && capture != headset::Capture::unknown) [self beginPlaybackControls];
        dispatch_async(_sessions, ^{ [listener start]; });
    }
    if (_listener.error) return [self show:_listener.error listening:NO];
    if (_listener.lastBuffer == 0) return [self show:@"Starting microphone…" listening:NO];
    if (_diagnostics && (![prefs() objectForKey:@"AudioSignal"] ||
        [prefs() boolForKey:@"AudioSignal"] != _listener.hasSignal))
        [prefs() setBool:_listener.hasSignal forKey:@"AudioSignal"];
    if (_diagnostics && (![prefs() objectForKey:@"EchoCancellation"] ||
        [prefs() boolForKey:@"EchoCancellation"] != _listener.echoCancellationActive))
        [prefs() setBool:_listener.echoCancellationActive forKey:@"EchoCancellation"];
    if (_diagnostics && (![prefs() objectForKey:@"Personalized"] ||
        [prefs() boolForKey:@"Personalized"] != _listener.hasProfile))
        [prefs() setBool:_listener.hasProfile forKey:@"Personalized"];
    if (_listenOnly && _listener.nearCount!=[prefs() integerForKey:@"NearCount"])
        [prefs() setInteger:_listener.nearCount forKey:@"NearCount"];
    if (training) {
        if (!_settingUp && !NSApp.modalWindow && ![NSRunLoop.currentRunLoop.currentMode isEqual:NSEventTrackingRunLoopMode] &&
            now()-_listener.lastBuffer<1 && _listener.device.connected) {
            // Keep the invitation pending until the user finishes or skips.
            [prefs() removeObjectForKey:@"VoiceSetupRequested"];
            [self startExamples:wake::phrase(prefs()) firstRun:!neural::readProfile(neural::profileURL())];
            return;
        }
        return [self show:@"Voice Setup" listening:NO];
    }
    if (playback && capture == headset::Capture::ours && !_listener.playbackMuted) [self beginPlaybackControls];
    if (_testOnce) {
        _testOnce = NO;
        if (now() < _testDeadline) [self test:nil];
    }
    if (_listenOnly) return [self show:@"Testing wake phrase • Voice off" listening:YES];
    [self show:[NSString stringWithFormat:@"“%@” • %@", wake::phrase(prefs()), device.localizedName]
        listening:YES];
}

- (void)trigger:(Listener *)source detectedAt:(double)timestamp {
    if (_settingUp || [prefs() boolForKey:@"VoiceSetupPending"] || [prefs() boolForKey:@"VoiceSetupRequested"] ||
        !source || source.playbackMuted || source != _listener || _asleep || _locked || _inactive || [prefs() boolForKey:@"Paused"]) return;
    if (source.echoCancellationActive && !speakerRoute(source.device)) return;
    if (_voice.pending || (_lastTrigger && now() - _lastTrigger < (_listenOnly?1.0:2.0))) return;
    if (_diagnostics) [prefs() setInteger:++_detections forKey:@"DetectedCount"];
    if (_listenOnly) { _lastTrigger=now(); return; }
    const Activation activation{timestamp};
    if (!activation.eligible(now(), source.lastBuffer, source == _listener,
                             !unlockedConsole(), !source.error && source.device.connected,
                             skydiveAccess(), chatOpen(), [_voice readState])) return;
    _lastTrigger = now();
    __weak App *weakSelf = self;
    if (_diagnostics) [prefs() setInteger:++_requests forKey:@"RequestCount"];
    [self endPlaybackControls];
    [_voice beginWhile:^BOOL{
        App *app = weakSelf;
        return app && source == app->_listener && !app->_locked && !app->_asleep &&
               !app->_inactive && ![prefs() boolForKey:@"Paused"] && unlockedConsole() &&
               !source.error && source.device.connected && now()-source.lastBuffer < 1 &&
               [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio] == AVAuthorizationStatusAuthorized &&
               skydiveAccess() && chatOpen();
    } completion:^{
        App *app = weakSelf;
        if (!app) return;
        if (app->_diagnostics) {
            [prefs() setObject:app->_voice.result forKey:@"VoiceResult"];
            [prefs() setBool:app->_voice.retried forKey:@"Retried"];
            if ([app->_voice.result isEqual:@"Voice is on"])
                [prefs() setInteger:++app->_confirmations forKey:@"ConfirmedCount"];
        }
        [app refresh];
    }];
}

#include "App/MenuBarPanel.inc"
#include "Setup/VoiceSetup.inc"
- (void)selectOption:(NSMenuItem *)item {
    if ([[prefs() stringForKey:item.representedObject] isEqualToString:item.title]) return;
    [prefs() setObject:item.title forKey:item.representedObject];
    [self stop];
    [self refresh];
}

- (void)addOption:(NSString *)name key:(NSString *)key to:(NSMenu *)menu {
    NSMenuItem *item = [self item:name inMenu:menu action:@selector(selectOption:)];
    item.representedObject = key;
    if ([[prefs() stringForKey:key] isEqualToString:name]) item.state = NSControlStateValueOn;
}

- (NSMenuItem *)item:(NSString *)title inMenu:(NSMenu *)menu action:(SEL)action {
    NSMenuItem *item = [menu addItemWithTitle:title action:action keyEquivalent:@""];
    item.target = action ? self : nil;
    return item;
}

- (void)menuNeedsUpdate:(NSMenu *)menu {
    [menu removeAllItems];
    [self item:@"Hey Skydive" inMenu:menu action:NULL];
    [self item:_status ?: @"Starting…" inMenu:menu action:NULL];
    if (_voice.result) [self item:[@"Last wake • " stringByAppendingString:_voice.result] inMenu:menu action:NULL];
    [menu addItem:NSMenuItem.separatorItem];
    if ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio] != AVAuthorizationStatusAuthorized)
        [self item:@"Allow Microphone…" inMenu:menu action:@selector(privacy:)].representedObject = @"Microphone";
    if (!skydiveAccess())
        [self item:@"Allow Accessibility…" inMenu:menu action:@selector(privacy:)].representedObject = @"Accessibility";
    [self item:[prefs() boolForKey:@"Paused"] ? @"Resume Listening" : @"Pause Listening"
         inMenu:menu action:@selector(pause:)];
    NSMenu *phrases = [NSMenu new];
    [self item:@"Voice Setup…" inMenu:menu action:@selector(voiceSetup:)];
    [self item:@"Wake Word" inMenu:menu action:NULL].submenu = phrases;
    [self item:@"Require “Hey”" inMenu:menu action:@selector(toggleHey:)].state =
        [prefs() boolForKey:@"RequireHey"] ? NSControlStateValueOn : NSControlStateValueOff;
    for (NSString *word in wake::presets()) [self addOption:word key:@"WakeWord" to:phrases];
    NSString *custom=[prefs() stringForKey:@"CustomWake"];
    if (custom.length) [self addOption:custom key:@"WakeWord" to:phrases];
    [phrases addItem:NSMenuItem.separatorItem];
    [self item:custom.length ? @"Edit Custom Wake Word…" : @"Add Custom Wake Word…" inMenu:phrases action:@selector(editWake:)];
    NSMenu *sensitivity = [NSMenu new];
    [self item:@"Sensitivity" inMenu:menu action:NULL].submenu = sensitivity;
    for (auto level : levels) [self addOption:@(level.name) key:@"Sensitivity" to:sensitivity];
    NSMenu *inputs = [NSMenu new];
    [self item:@"Microphone" inMenu:menu action:NULL].submenu = inputs;
    NSString *choice = [prefs() stringForKey:@"Input"];
    NSMenuItem *automatic = [self item:@"Automatic" inMenu:inputs action:@selector(selectInput:)];
    automatic.state = choice ? NSControlStateValueOff : NSControlStateValueOn;
    automatic.toolTip = microphoneHint(nil);
    [inputs addItem:NSMenuItem.separatorItem];
    for (AVCaptureDevice *device in availableMicrophones()) {
        NSMenuItem *option = [self item:device.localizedName inMenu:inputs action:@selector(selectInput:)];
        option.representedObject = device.uniqueID;
        option.toolTip = microphoneHint(device);
        if ([choice isEqualToString:device.uniqueID]) option.state = NSControlStateValueOn;
    }
    NSMenuItem *playback = [self item:@"AirPods Play/Pause" inMenu:menu action:@selector(togglePlayback:)];
    playback.state = [prefs() boolForKey:@"HeadsetPlayback"] ? NSControlStateValueOn : NSControlStateValueOff;
    playback.toolTip = @"With Automatic, use the Mac mic for wake detection during playback. Voice keeps its usual mic.";
    [menu addItem:NSMenuItem.separatorItem];
    SMAppServiceStatus login = SMAppService.mainAppService.status;
    NSMenuItem *toggle = [self item:login == SMAppServiceStatusRequiresApproval ? @"Approve Open at Login…" : @"Open at Login"
        inMenu:menu action:@selector(login:)];
    toggle.state = login == SMAppServiceStatusEnabled ? NSControlStateValueOn : NSControlStateValueOff;
    [self item:@"Quit Hey Skydive" inMenu:menu action:@selector(quit:)].keyEquivalent = @"q";
}

- (void)privacy:(NSMenuItem *)item {
    NSString *pane=item.representedObject;
    BOOL control=[pane isEqual:@"Accessibility"];
    if (control) {
        if (skydiveAccess()) { [self refresh]; [self showPanel]; return; }
        [_panel close];
        // Request once so the helper can appear in Recently Requested.
        // macOS may suppress the prompt, so always open the pane as well.
        if (!_requestedControl) {
            _requestedControl=YES;
            skydiveAccess(YES);
        }
    } else {
        _guidingAccess=YES;
        [self showPanel];
    }
    if (!openPrivacyPane(pane)) {
        _guidingAccess=NO;
        [self explainSettings:pane];
        return;
    }
    if (control) {
        if (!_accessGuide.visible) _accessGuide=[AccessGuide new];
        _accessGuide.delegate=self;
        _accessGuide.title=[prefs() boolForKey:@"VoiceSetupRequested"] ? @"Hey Skydive  ·  Step 2 of 3" : @"Hey Skydive";
        [_accessGuide placeBeside:settingsFrame()];
        [_accessGuide orderFrontRegardless];
        // Wait for a cold launch of System Settings before aligning the guide.
        __weak AccessGuide *guide=_accessGuide;
        NSRect initial=guide.frame;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,750*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
            if (guide.visible && !guide.tile.dragging && NSEqualRects(initial,guide.frame))
                [guide placeBeside:settingsFrame()];
        });
    }
}

- (void)pause:(id)sender {
    [prefs() setBool:![prefs() boolForKey:@"Paused"] forKey:@"Paused"];
    if ([prefs() boolForKey:@"Paused"]) {
        [prefs() removeObjectForKey:@"VoiceSetupRequested"];
        _guidedSetupAccess=NO;
        [_accessGuide close];
    } else [self reviewSetupShowingPanel:YES];
    [self refresh];
}

- (void)selectInput:(NSMenuItem *)sender {
    if (sender.representedObject) [prefs() setObject:sender.representedObject forKey:@"Input"];
    else [prefs() removeObjectForKey:@"Input"];
    [self refresh];
}

- (void)test:(id)sender {
    Listener *source = _listener;
    double timestamp = now();
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 300 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
        [self trigger:source detectedAt:timestamp];
    });
}

- (void)login:(id)sender {
    SMAppService *service = SMAppService.mainAppService;
    NSError *error = nil;
    if (service.status == SMAppServiceStatusRequiresApproval) {
        [SMAppService openSystemSettingsLoginItems];
        return;
    }
    if (service.status == SMAppServiceStatusEnabled) [service unregisterAndReturnError:&error];
    else [service registerAndReturnError:&error];
    if (error) [NSApp presentError:error];
}

- (void)quit:(id)sender { [NSApp terminate:nil]; }
- (void)applicationWillTerminate:(NSNotification *)note {
    [self stop];
    for (NSString *key in @[@"Status", @"VoiceCheck", @"VoiceResult", @"AudioSignal", @"EchoCancellation", @"Personalized", @"DetectedCount", @"RequestCount", @"ConfirmedCount", @"NearCount", @"Retried", @"ListenOnly"]) [prefs() removeObjectForKey:key];
}
@end

int main() {
    @autoreleasepool {
        NSApplication *app = NSApplication.sharedApplication;
        NS_VALID_UNTIL_END_OF_SCOPE App *delegate = [App new];
        app.delegate = delegate;
        [app run];
    }
}
