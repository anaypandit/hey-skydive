// Each run uses a private test directory, mock permissions and a synthetic mic.
- (int)testSetup {
    [NSApplication sharedApplication];
    _sessions=dispatch_queue_create("test",DISPATCH_QUEUE_SERIAL);
    _voice=[VoiceControl new];
    _askedMic=_askedAccessibility=YES;
    mac=[StubDevice new];mac.uniqueID=@"Built-in mic";mac.connected=YES;mac.transportType=kAudioDeviceTransportTypeBuiltIn;
    pods=[StubDevice new];pods.uniqueID=@"Headset";pods.connected=NO;
    systemMic=mac;
    auto drain=[&](){dispatch_sync(_sessions,^{});};
    auto reset=[&](){
        [self stop]; drain();
        settings=[@{@"WakeWord":@"Hey Skydive"} mutableCopy];
    };
    neural::Pattern sample(neural::width);
    for(int i=0;i<neural::width;++i)sample[i][i/3]=1;
    NSData *blob=neural::encodePattern(sample);
    __block int prompts=0,frames=0;
    __block BOOL accept=NO;
    NSTimer *responses=[NSTimer timerWithTimeInterval:.16 repeats:YES block:^(NSTimer *timer){
        if(!NSApp.modalWindow)return;
        if(self->_listener.onExample) {
            assert(accept && ++frames<=4);
            self->_listener.onExample(blob);
        } else {
            ++prompts;
            assert(prompts<=8);
            [NSApp stopModalWithCode:accept?NSAlertFirstButtonReturn:NSAlertSecondButtonReturn];
        }
    }];
    [NSRunLoop.mainRunLoop addTimer:responses forMode:NSModalPanelRunLoopMode];
    reset();
    assert(!neural::readProfile(neural::profileURL()));
    [self reviewSetupShowingPanel:YES];
    [self refresh];drain();
    assert(prompts==1 && !_listener && [prefs() boolForKey:@"VoiceSetupPending"]);
    [prefs() setBool:NO forKey:@"Paused"];
    chat=false;[self refresh];chat=true;
    micPermission=false;[self refresh];micPermission=true;
    ax=false;[self refresh];ax=true;
    voiceState=MicState::active;[self refresh];voiceState=MicState::idle;
    assert(prompts==1 && !_listener && [prefs() boolForKey:@"VoiceSetupPending"]);
    [self refresh];drain();[self refresh];drain();
    assert(prompts==2 && ![prefs() boolForKey:@"VoiceSetupPending"] && !frames);
    [self reviewSetupShowingPanel:YES];[self refresh];drain();[self refresh];
    assert(prompts==2 && !neural::readProfile(neural::profileURL()));
    puts("PASS Keep Paused, delayed permissions, active voice, one invitation and no repeated invitation after skipping");
    reset();accept=YES;
    [self reviewSetupShowingPanel:YES];
    assert(prompts==3 && [prefs() boolForKey:@"VoiceSetupPending"]);
    [self refresh];drain();[self refresh];drain();[self refresh];
    assert(prompts==5 && frames==4 && !_settingUp && !attempts);
    assert(neural::loadProfile(@"Hey Skydive").size()==3 && neural::loadProfile(@"Other").empty());
    puts("PASS automatic setup, three examples, separate fourth check and normal listening");
    reset();[self reviewSetupShowingPanel:YES];[self refresh];drain();[self refresh];
    assert(prompts==6 && ![prefs() boolForKey:@"VoiceSetupPending"]);
    accept=NO;
    [self voiceSetup:nil];drain();[self refresh];
    assert(prompts==7 && neural::loadProfile(@"Hey Skydive").size()==3);
    [responses invalidate];
    [self stop];drain();
    puts("PASS existing profile preserved across launch and manual cancellation");
    return 0;
}
