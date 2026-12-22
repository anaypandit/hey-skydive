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
        wake::migrate(prefs());
    };
    for (NSString *old in @[@"Hey Skydive",@"Skydive",@"Computer",@"Hey Sky",@"Jarvis",@"Hey Nova",@"Blue Moon"]) {
        settings=[@{@"WakeWord":old,@"CustomWake":@"Hey Nova"} mutableCopy];
        wake::migrate(prefs());
        wake::migrate(prefs());
        assert([wake::phrase(prefs()) isEqual:old] && [settings[@"CustomWake"] isEqual:@"Nova"]);
        assert(!wake::hasHey(settings[@"WakeWord"]));
    }
    settings=[NSMutableDictionary dictionary];
    wake::migrate(prefs());
    assert([wake::phrase(prefs()) isEqual:@"Hey Skydive"]);
    [self refresh];drain();
    Listener *previous=_listener;
    _heySwitch=[NSSwitch new];
    _heySwitch.state=NSControlStateValueOff;
    [self toggleHey:_heySwitch];drain();
    assert(previous!=_listener && [wake::phrase(prefs()) isEqual:@"Skydive"]);
    [self trigger:previous detectedAt:now()];assert(!attempts);
    const std::string dir=".build/Hey Skydive.app/Contents/Resources";
    wake::saveCustom(prefs(),@"  HEY    Hey   Nova ",dir);
    assert([wake::phrase(prefs()) isEqual:@"Nova"] && [settings[@"CustomWake"] isEqual:@"Nova"]);
    [self toggleHey:[NSMenuItem new]];drain();
    assert([wake::phrase(prefs()) isEqual:@"Hey Nova"]);
    wake::saveCustom(prefs(),@"Blue  Moon",dir);
    assert([wake::phrase(prefs()) isEqual:@"Hey Blue Moon"]);
    for (NSString *bad in @[@"",@"hey",@"Hello!",@"  a b ",@"Hey 123"]) {
        bool invalid=false;
        try { wake::saveCustom(prefs(),bad,dir); } catch (const std::exception &) {invalid=true;}
        assert(invalid && [wake::phrase(prefs()) isEqual:@"Hey Blue Moon"]);
    }
    wake::saveCustom(prefs(),@"HEY skydive",dir);
    assert([wake::phrase(prefs()) isEqual:@"Hey Skydive"] && [settings[@"CustomWake"] isEqual:@"Blue Moon"]);
    wake::removeCustom(prefs());
    assert([wake::phrase(prefs()) isEqual:@"Hey Skydive"]);
    wake::saveCustom(prefs(),@"Nova",dir);wake::removeCustom(prefs());
    assert([wake::phrase(prefs()) isEqual:@"Hey Computer"] && !settings[@"CustomWake"]);
    puts("PASS migration, prefix switch, stale detection, custom editing, presets and removal");
    neural::Pattern sample(neural::width);
    for(int i=0;i<neural::width;++i)sample[i][i/3]=1;
    NSData *blob=neural::encodePattern(sample);
    __block int prompts=0,frames=0;
    __block BOOL accept=NO, retryPrefix=YES;
    NSTimer *responses=[NSTimer timerWithTimeInterval:.16 repeats:YES block:^(NSTimer *timer){
        if(!NSApp.modalWindow)return;
        if(self->_listener.onExample) {
            if(retryPrefix) {
                retryPrefix=NO;
                self->_listener.onExample(NSData.data);
                return;
            }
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
    [self toggleHey:[NSMenuItem new]];drain();
    assert(neural::loadProfile(wake::phrase(prefs())).empty());
    [self toggleHey:[NSMenuItem new]];drain();
    assert(neural::loadProfile(wake::phrase(prefs())).size()==3);
    [responses invalidate];
    [self stop];drain();
    puts("PASS existing profile preserved across launch and manual cancellation");
    return 0;
}
