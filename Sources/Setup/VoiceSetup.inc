// Pending includes "Keep Paused" and older installations. Only the blue
// button requests training, which can resume after a macOS permission prompt.
- (void)clearSetupRequest {
    [prefs() removeObjectForKey:@"VoiceSetupPending"];
    [prefs() removeObjectForKey:@"VoiceSetupRequested"];
}

- (void)showSetupWelcome:(BOOL)saved {
    if (_settingUp) return;
    _showRecovery=NO;
    _guidedSetupAccess=NO;
    _settingUp=YES;
    [_panel close];
    NSAlert *setup=[NSAlert new];
    NSString *phrase=wake::phrase(prefs());
    BOOL paused=[prefs() boolForKey:@"Paused"];
    setup.messageText=saved ? @"Turn on your wake phrase?" : @"Set up Hey Skydive";
    NSString *purpose=[NSString stringWithFormat:@"Say “%@” to start Skydive voice hands-free.",phrase];
    NSString *steps=saved ? @"Your saved voice profile will stay on this Mac." :
        @"1. Allow the microphone.\n2. Allow control of Skydive.\n3. Say your phrase four times.\n\nYour Mac saves sound patterns, never recordings.";
    setup.informativeText=[NSString stringWithFormat:@"%@\n\n%@\n\nThis Mac listens for the phrase while ChatGPT is open. Anyone nearby can trigger it.",purpose,steps];
    NSButton *primary=[setup addButtonWithTitle:saved ? @"Turn On Wake Phrase" : @"Start Setup"];
    NSButtonCell *cell=[[SetupButtonCell alloc] initTextCell:primary.title];
    cell.action=primary.action;
    cell.target=primary.target;
    cell.tag=primary.tag;
    cell.bezelStyle=primary.bezelStyle;
    cell.controlSize=primary.controlSize;
    primary.cell=cell;
    primary.keyEquivalent=@"\r";
    [setup addButtonWithTitle:paused ? @"Keep Paused" : @"Cancel"].keyEquivalent=@"\e";
    [NSApp activate];
    BOOL start=[setup runModal]==NSAlertFirstButtonReturn;
    if (!saved && (start || paused)) [prefs() setBool:YES forKey:@"VoiceSetupPending"];
    if (start) {
        if (!saved) [prefs() setBool:YES forKey:@"VoiceSetupRequested"];
        [prefs() setBool:NO forKey:@"Paused"];
    }
    _settingUp=NO;
}

- (void)voiceSetup:(id)sender {
    if (_settingUp) return;
    NSString *saved=neural::readProfile(neural::profileURL())[@"phrase"];
    if (!saved.length) {
        if (![prefs() boolForKey:@"VoiceSetupRequested"]) {
            [self showSetupWelcome:NO];
        } else if ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio]==AVAuthorizationStatusDenied) {
            NSMenuItem *microphone=[NSMenuItem new];
            microphone.representedObject=@"Microphone";
            [self privacy:microphone];
        }
        [self refresh];
        if ([prefs() boolForKey:@"VoiceSetupRequested"]) [self showPanel];
        return;
    }
    _settingUp=YES;
    [_panel close];
    [NSApp activate];
    NSString *phrase=wake::phrase(prefs());
    NSAlert *intro=[NSAlert new];
    intro.messageText=@"Voice Setup";
    intro.informativeText=[NSString stringWithFormat:
        @"Say “%@” three times, then once more to test it. Pause between attempts. This Mac keeps a small sound pattern for the phrase. It never saves the recordings.\n\nCurrent profile for “%@”. A new profile replaces it only after a successful test.",phrase,saved];
    [intro addButtonWithTitle:@"Set Up Again"];
    [intro addButtonWithTitle:@"Cancel"];
    [intro addButtonWithTitle:@"Forget Voice"];
    NSModalResponse response=[intro runModal];
    if(response==NSAlertThirdButtonReturn) {
        NSError *error=nil;
        if(![NSFileManager.defaultManager removeItemAtURL:neural::profileURL() error:&error])
            [NSApp presentError:error];
    } else if(response==NSAlertFirstButtonReturn) {
        _settingUp=NO;
        _guidedSetupAccess=NO;
        [prefs() setBool:YES forKey:@"VoiceSetupRequested"];
        [self refresh];
        if ([prefs() boolForKey:@"VoiceSetupRequested"]) [self showPanel];
        return;
    }
    _settingUp=NO;
    [self stop];
    [self refresh];
}

- (void)startExamples:(NSString *)phrase firstRun:(BOOL)firstRun {
    _settingUp=YES;
    [_panel close];
    [NSApp activate];
    [self recordExamples:phrase firstRun:firstRun];
    _settingUp=NO;
    // Drop any trailing audio from setup before enabling normal wakes again.
    [self stop];
    [self refresh];
    [self showPanel];
}

- (void)recordExamples:(NSString *)phrase firstRun:(BOOL)firstRun {
    Listener *source=_listener;
    if(!source.lastBuffer || source.error || _voice.pending) {
        NSAlert *alert=[NSAlert new];
        alert.messageText=@"The microphone isn’t ready";
        alert.informativeText=@"Check the selected microphone and stop Skydive voice. Setup will retry when the microphone is ready.";
        [alert runModal];
        [prefs() setBool:YES forKey:@"VoiceSetupRequested"];
        return;
    }
    NSAlert *guide=[NSAlert new];
    guide.messageText=[NSString stringWithFormat:@"Say “%@”",phrase];
    guide.informativeText=@"Step 3 of 3  ·  Voice Setup\n\nSpeak naturally and pause for a second after each try. Skydive will stay off during setup.";
    [guide addButtonWithTitle:firstRun ? @"Skip for Now" : @"Cancel"].keyEquivalent=@"\e";
    NSView *progress=[[NSView alloc] initWithFrame:NSMakeRect(0,0,300,50)];
    NSTextField *label=[NSTextField labelWithString:@"Listening for example 1 of 3"];
    label.frame=NSMakeRect(0,25,300,22);
    label.font=[NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
    [progress addSubview:label];
    NSProgressIndicator *bar=[[NSProgressIndicator alloc] initWithFrame:NSMakeRect(0,4,300,14)];
    bar.indeterminate=NO; bar.maxValue=4; bar.doubleValue=0;
    [progress addSubview:bar];
    guide.accessoryView=progress;
    NSMutableArray<NSData *> *examples=[NSMutableArray array];
    __block int retries=0;
    __block BOOL verified=NO;
    __block NSString *failure=nil;
    __weak Listener *weakSource=source;
    // Leave time for the user to finish the Settings confirmation. Each
    // example gets a fresh interval without letting background noise extend it.
    __block double end=now()+120;
    source.onExample=^(NSData *sample) {
        if(verified || failure || weakSource!=self->_listener || !weakSource || NSApp.modalWindow!=guide.window) return;
        if(!sample.length) {
            label.stringValue=@"Try again, starting with “Hey”";
            return;
        }
        end=now()+60;
        if(examples.count<3) {
            [examples addObject:sample];
            bar.doubleValue=examples.count;
            if(examples.count<3) {
                label.stringValue=[NSString stringWithFormat:@"Listening for example %ld of 3",(long)examples.count+1];
                return;
            }
            auto p=neural::decodeProfile(examples);
            if(!neural::cutoff(p)) {
                failure=@"The examples sounded too different. Try again in a quiet spot, using a similar pace each time.";
                [NSApp stopModal]; return;
            }
            label.stringValue=@"Now say it once more to test";
            return;
        }
        auto p=neural::decodeProfile(examples);
        float limit=neural::cutoff(p,neural::sensitivity([prefs() stringForKey:@"Sensitivity"]));
        if(neural::matches(neural::decodePattern(sample),p,limit)) {
            verified=YES;
            bar.doubleValue=4;
            [NSApp stopModal];
        } else if(++retries>=3) {
            failure=@"The test phrase didn’t match consistently. Try setup again with longer pauses.";
            [NSApp stopModal];
        } else label.stringValue=@"Try the test phrase again";
    };
    NSTimer *guard=[NSTimer timerWithTimeInterval:.25 repeats:YES block:^(NSTimer *timer) {
        if (verified || failure || NSApp.modalWindow!=guide.window) return;
        if (source!=self->_listener || source.error || !source.device.connected ||
            ![phrase isEqual:wake::phrase(prefs())] || now()>end) {
            failure=@"Setup timed out or the microphone became unavailable. No changes were saved.";
            [NSApp stopModal];
        }
    }];
    [NSRunLoop.mainRunLoop addTimer:guard forMode:NSModalPanelRunLoopMode];
    _recordingExamples=YES;
    [guide runModal];
    _recordingExamples=NO;
    [guard invalidate];
    source.onExample=nil;
    [self stop];
    NSString *headsetUID=bluetoothMic(source.device) ? source.device.uniqueID : nil;
    if(verified && !neural::saveProfile(neural::profileURL(),phrase,neural::decodeProfile(examples),headsetUID))
        failure=@"Couldn’t save the profile on this Mac.";
    if (failure) {
        NSAlert *alert=[NSAlert new];
        alert.messageText=@"Setup incomplete";
        alert.informativeText=failure;
        [alert addButtonWithTitle:@"Try Again"];
        [alert addButtonWithTitle:firstRun ? @"Skip for Now" : @"Cancel"];
        if ([alert runModal]==NSAlertFirstButtonReturn) {
            [prefs() setBool:YES forKey:@"VoiceSetupRequested"];
            return;
        }
    }
    _profileJustSaved=verified && !failure;
    [self clearSetupRequest];
    [prefs() setBool:YES forKey:@"VoiceSetupReviewedV2"];
}
