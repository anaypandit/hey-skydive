// A temporary modal flow keeps enrollment separate from normal voice commands.
// The existing listener still follows permission, lock and device changes.
- (void)voiceSetup:(id)sender {
    if (_settingUp) return;
    _settingUp = YES;
    BOOL firstRun=[prefs() boolForKey:@"VoiceSetupPending"];
    if (firstRun && (!_listener.lastBuffer || _listener.error || now()-_listener.lastBuffer>=1 ||
                     !_listener.device.connected || _voice.pending || [prefs() boolForKey:@"Paused"])) {
        [_panel close];
        NSAlert *waiting=[NSAlert new];
        waiting.messageText=@"Voice Setup";
        waiting.informativeText=@"Open ChatGPT, stop Skydive voice and enable listening. Voice Setup will open automatically once your microphone is ready.";
        [waiting runModal];
        _settingUp=NO;
        return;
    }
    // Consume the invitation before starting a modal loop. A deliberate skip
    // or cancellation must never prompt again on a timer or at login.
    [prefs() removeObjectForKey:@"VoiceSetupPending"];
    [_panel close];
    [NSApp activate];
    NSString *phrase=wake::phrase(prefs());
    NSString *saved=neural::readProfile(neural::profileURL())[@"phrase"];
    NSAlert *intro=[NSAlert new];
    intro.messageText=@"Voice Setup";
    NSString *explanation=[NSString stringWithFormat:
        @"Say “%@” three times, then once more to test it. Pause between attempts. This Mac keeps a small sound pattern for the phrase. It never saves the recordings.",phrase];
    if (saved.length) explanation=[explanation stringByAppendingFormat:
        @"\n\nCurrent profile for “%@”. A new profile replaces it only after a successful test.",saved];
    if (firstRun && !saved.length) {
        explanation=[NSString stringWithFormat:@"Teach this Mac how you say “%@” using %@.\n\nSay it three times, then once more to check. Only the pronunciation patterns are saved on this Mac. You can return to Voice Setup with the blue mic beside the power icon.",phrase,_listener.device.localizedName ?: @"your microphone"];
    }
    intro.informativeText=explanation;
    [intro addButtonWithTitle:saved.length?@"Set Up Again":@"Start Setup"];
    [intro addButtonWithTitle:firstRun && !saved.length ? @"Skip for Now" : @"Cancel"];
    if (saved.length) [intro addButtonWithTitle:@"Forget Voice"];
    NSModalResponse response=[intro runModal];
    if(response==NSAlertThirdButtonReturn) {
        NSError *error=nil;
        if(![NSFileManager.defaultManager removeItemAtURL:neural::profileURL() error:&error])
            [NSApp presentError:error];
    } else if(response==NSAlertFirstButtonReturn) {
        [self recordExamples:phrase];
    }
    _settingUp=NO;
    // Drop any trailing audio from setup before enabling normal wakes again.
    [self stop];
    [self refresh];
}

- (void)recordExamples:(NSString *)phrase {
    Listener *source=_listener;
    if(!source.lastBuffer || source.error || _voice.pending || [prefs() boolForKey:@"Paused"]) {
        NSAlert *alert=[NSAlert new];
        alert.messageText=@"The microphone isn’t ready";
        alert.informativeText=@"Open ChatGPT, stop Skydive voice, and turn on Listen for wake word. Start setup when the menu shows Listening.";
        [alert runModal];
        return;
    }
    NSAlert *guide=[NSAlert new];
    guide.messageText=[NSString stringWithFormat:@"Say “%@”",phrase];
    guide.informativeText=@"Speak naturally. Pause for a second after each try. Skydive will stay off during setup.";
    [guide addButtonWithTitle:@"Cancel"];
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
    source.onExample=^(NSData *sample) {
        if(weakSource!=self->_listener || !weakSource || NSApp.modalWindow!=guide.window) return;
        if(!sample.length) {
            label.stringValue=@"Try again, starting with “Hey”";
            return;
        }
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
    double end=now()+45;
    NSTimer *guard=[NSTimer timerWithTimeInterval:.25 repeats:YES block:^(NSTimer *timer) {
        if (NSApp.modalWindow!=guide.window) return;
        if (source!=self->_listener || source.error || !source.device.connected ||
            ![phrase isEqual:wake::phrase(prefs())] || now()>end) {
            failure=@"Setup timed out or the microphone became unavailable. No changes were saved.";
            [NSApp stopModal];
        }
    }];
    [NSRunLoop.mainRunLoop addTimer:guard forMode:NSModalPanelRunLoopMode];
    [guide runModal];
    [guard invalidate];
    source.onExample=nil;
    if(!verified && !failure) return;
    if(verified && !neural::saveProfile(neural::profileURL(),phrase,neural::decodeProfile(examples)))
        failure=@"Couldn’t save the profile on this Mac.";
    NSAlert *done=[NSAlert new];
    done.messageText=failure?@"Setup incomplete":@"Your wake phrase is ready";
    done.informativeText=failure ?: [NSString stringWithFormat:@"“%@” matched your test. You can retrain or forget this profile from Voice Setup.",phrase];
    [done runModal];
}
