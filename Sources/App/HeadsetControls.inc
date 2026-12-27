// The gesture arrives as an app-local input mute. Silence this listener
// immediately. Only an opted-in wake session may restore its own input.
- (void)restoreWakeInput:(Listener *)source {
    if (!source.playbackMuted) return;
    AVAudioApplication *audio = AVAudioApplication.sharedInstance;
    if ([audio setInputMuted:NO error:nil]) {
        source.playbackMuted = NO;
    } else {
        // Never claim to be listening after a failed restore.
        [prefs() setBool:YES forKey:@"Paused"];
        if (_diagnostics) NSLog(@"Headset wake input restore failed");
    }
}

- (void)endPlaybackControls {
    Listener *old = _playbackSource;
    if (!old) return;
    _playbackSource = nil;
    [NSNotificationCenter.defaultCenter removeObserver:_playbackObserver];
    _playbackObserver = nil;
    [self restoreWakeInput:old];
    [AVAudioApplication.sharedInstance setInputMuteStateChangeHandler:nil error:nil];
}

- (void)handleStem:(Listener *)source {
    if (!source || source != _playbackSource || source != _listener || !source.playbackMuted) return;
    BOOL allowed = !_voice.pending && !_settingUp && !_locked && !_inactive && !_asleep &&
        ![prefs() boolForKey:@"Paused"] && ![prefs() boolForKey:@"VoiceSetupRequested"] &&
        [prefs() boolForKey:@"HeadsetPlayback"] && source.device.connected && !source.error &&
        now() - source.lastBuffer < 1 && unlockedConsole() && chatOpen() &&
        headset::capture() == headset::Capture::ours;
    BOOL sent = allowed && headset::toggle();
    [self restoreWakeInput:source];
    if (_diagnostics) NSLog(@"Headset press allowed=%d sent=%d listening=%d", allowed, sent, !source.playbackMuted);
    if (!allowed || source.playbackMuted) [self refresh];
}

- (void)beginPlaybackControls {
    if (_playbackSource || !headset::command()) return;
    AVAudioApplication *audio = AVAudioApplication.sharedInstance;
    if (audio.inputMuted) return;
    __weak Listener *listener = _listener;
    __weak App *owner = self;
    // AVAudioApplication requires both the notification subscription and
    // the handler on macOS. Only the notification confirms a committed mute.
    _playbackObserver = [NSNotificationCenter.defaultCenter
        addObserverForName:AVAudioApplicationInputMuteStateChangeNotification object:nil
        queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *note) {
            if ([note.userInfo[AVAudioApplicationMuteStateKey] boolValue])
                [owner handleStem:listener];
        }];
    BOOL installed = [audio setInputMuteStateChangeHandler:^BOOL(BOOL muted) {
        Listener *source = listener;
        if (!source) return NO;
        source.playbackMuted = muted;
        return YES;
    } error:nil];
    if (installed) _playbackSource = _listener;
    else {
        [NSNotificationCenter.defaultCenter removeObserver:_playbackObserver];
        _playbackObserver = nil;
    }
    if (_diagnostics) NSLog(@"Headset playback handler installed=%d", installed);
}

- (void)togglePlayback:(id)sender {
    BOOL enable = ![prefs() boolForKey:@"HeadsetPlayback"];
    if (enable) {
        NSAlert *alert = [NSAlert new];
        alert.messageText = @"Use the AirPods stem for play and pause?";
        alert.informativeText = @"With Automatic, wake detection uses the Mac mic during playback and for one minute afterward. Voice keeps its usual mic.\n\nWhen the headset mic is in use for wake detection, a mute press toggles media and immediately resumes listening. macOS may show a banner and play a tone. Hey Skydive steps aside for calls.";
        [alert addButtonWithTitle:@"Enable Play/Pause"];
        [alert addButtonWithTitle:@"Cancel"];
        [NSApp activate];
        if ([alert runModal] != NSAlertFirstButtonReturn) return;
    }
    [prefs() setBool:enable forKey:@"HeadsetPlayback"];
    [self refresh];
}
