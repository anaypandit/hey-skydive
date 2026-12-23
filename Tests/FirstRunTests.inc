// Each run uses a private test directory, mock permissions and a synthetic mic.
- (int)testSetup {
    [NSApplication sharedApplication];
    _sessions=dispatch_queue_create("test",DISPATCH_QUEUE_SERIAL);
    _voice=[VoiceControl new];
    _askedMic=YES;
    _icon=[NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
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
    __block int prompts=0,frames=0,guides=0;
    __block BOOL accept=NO, skip=NO, retryPrefix=YES;
    NSTimer *responses=[NSTimer timerWithTimeInterval:.16 repeats:YES block:^(NSTimer *timer){
        if(!NSApp.modalWindow)return;
        auto button=[](NSString *title) -> NSButton * {
            NSMutableArray<NSView *> *views=[NSMutableArray arrayWithObject:NSApp.modalWindow.contentView];
            for(NSUInteger i=0;i<views.count;++i) {
                NSView *view=views[i];
                if([view isKindOfClass:NSButton.class] && [((NSButton *)view).title isEqual:title])
                    return (NSButton *)view;
                [views addObjectsFromArray:view.subviews];
            }
            return nil;
        };
        if(self->_listener.onExample) {
            assert(self->_settingUp && self->_recordingExamples && ax && micPermission);
            assert(![prefs() boolForKey:@"VoiceSetupRequested"]);
            if (button(@"Cancel")) {
                assert([prefs() boolForKey:@"Paused"]);
                [button(@"Cancel") performClick:nil];
                return;
            }
            assert([prefs() boolForKey:@"VoiceSetupPending"]);
            [self refresh];
            [self trigger:self->_listener detectedAt:now()];
            assert(!attempts);
            if(skip) {
                ++guides;
                NSButton *skipButton=button(@"Skip for Now");
                assert(skipButton);
                [skipButton performClick:nil];
                return;
            }
            if(retryPrefix) {
                ++guides;
                retryPrefix=NO;
                self->_listener.onExample(NSData.data);
                return;
            }
            assert(accept && ++frames<=4);
            void (^deliver)(NSData *)=self->_listener.onExample;
            dispatch_async(dispatch_get_main_queue(), ^{deliver(blob);});
        } else {
            ++prompts;
            assert(prompts<=10);
            NSButton *primary=button(@"Start Setup") ?: button(@"Turn On Wake Phrase");
            if(primary) {
                assert([primary.cell isKindOfClass:SetupButtonCell.class] && NSApp.modalWindow.defaultButtonCell==primary.cell);
                NSButton *choice=accept ? primary : button(@"Keep Paused");
                assert(choice);
                [choice performClick:nil];
            } else [NSApp stopModalWithCode:accept?NSAlertFirstButtonReturn:NSAlertSecondButtonReturn];
        }
    }];
    [NSRunLoop.mainRunLoop addTimer:responses forMode:NSModalPanelRunLoopMode];
    reset();
    assert(!neural::readProfile(neural::profileURL()));
    [self reviewSetupShowingPanel:YES];
    [self refresh];drain();
    assert(prompts==1 && !_listener && [prefs() boolForKey:@"VoiceSetupPending"]);
    assert(![prefs() boolForKey:@"VoiceSetupRequested"] && [prefs() boolForKey:@"Paused"]);
    [self reviewSetupShowingPanel:YES];[self refresh];
    assert(prompts==1 && !_listener);
    accept=YES;skip=YES;micPermission=false;
    [self pause:nil];
    assert(prompts==2 && !_listener && [prefs() boolForKey:@"VoiceSetupRequested"]);
    [self reviewSetupShowingPanel:YES];[self refresh];
    assert(prompts==2 && !_listener);
    micPermission=true;
    voiceState=MicState::active;[self refresh];voiceState=MicState::idle;
    assert(prompts==2 && !_listener && [prefs() boolForKey:@"VoiceSetupPending"]);
    [self refresh];drain();[self refresh];drain();
    assert(prompts==2 && guides==1 && ![prefs() boolForKey:@"VoiceSetupPending"] && !frames);
    [self reviewSetupShowingPanel:YES];[self refresh];drain();[self refresh];
    assert(prompts==2 && guides==1 && _listener && !neural::readProfile(neural::profileURL()));
    assert(_panel.visible && ![self needsSetupRecovery]);
    puts("PASS Keep Paused, delayed permissions, active voice and skipping without repeat prompts");
    reset();
    [prefs() setBool:YES forKey:@"ReviewedSetup"];
    assert([self needsSetupRecovery]);
    _showRecovery=[self needsSetupRecovery];
    [self refresh];drain();[self showPanel];
    assert(_stepAction.action==@selector(recoverSetup:) && !_nextStep.hidden);
    [_stepSettings performClick:nil];
    assert(![self needsSetupRecovery] && !_showRecovery && ![prefs() boolForKey:@"VoiceSetupRequested"]);
    [prefs() removeObjectForKey:@"VoiceSetupReviewedV2"];
    _showRecovery=[self needsSetupRecovery];
    micPermission=false;[self refresh];
    [_stepAction performClick:nil];drain();
    assert([prefs() boolForKey:@"VoiceSetupRequested"] && [prefs() boolForKey:@"VoiceSetupPending"]);
    assert([_stepAction.title isEqual:@"Open Microphone"]);
    [prefs() removeObjectForKey:@"VoiceSetupRequested"];
    micPermission=true;
    puts("PASS recovery after 1.5.6 interruption, optional built-in mode and retry");
    accept=NO;
    [self reviewSetupShowingPanel:YES];[self refresh];drain();
    assert(prompts==3 && !_listener && [prefs() boolForKey:@"Paused"] && guides==1);
    puts("PASS upgrade from an old unfinished invitation requires an explicit choice");
    accept=YES;
    reset();skip=NO;chat=false;ax=false;micPermission=false;
    [self reviewSetupShowingPanel:YES];
    [self refresh];drain();
    assert(prompts==4 && !_listener && [prefs() boolForKey:@"VoiceSetupRequested"]);
    [self showPanel];
    assert(_panel.visible && !_nextStep.hidden && [_stepAction.title isEqual:@"Open Microphone"]);
    assert(_stepAction.action==@selector(stepPrivacy:));
    assert(!accessPrompts && !openedPane && !frames);
    micPermission=true;desktop=false;[self refresh];desktop=true;
    assert(!accessPrompts && !_listener);
    int beforeAccess=starts;
    for (int i=0;i<5;++i) [self refresh];
    drain();
    assert(!frames && !_listener && starts==beforeAccess && !attempts);
    assert(accessPrompts==1 && [openedPane isEqual:@"Accessibility"]);
    assert(!_panel.visible && _accessGuide.visible && !_accessGuide.hidesOnDeactivate);
    assert([_accessGuide.title containsString:@"2 of 3"]);
    puts("PASS microphone first, then automatic access guide with no capture before both grants");
    SetupIcon *tile=_accessGuide.tile;
    assert(NSWidth(tile.frame)>220 && NSHeight(tile.frame)>100);
    for (NSView *child in tile.subviews)
        assert([tile hitTest:NSMakePoint(NSMidX(child.frame)+NSMinX(tile.frame),NSMidY(child.frame)+NSMinY(tile.frame))]==tile);
    NSDraggingItem *item=[tile appItemAt:NSMakePoint(50,50)];
    NSPasteboardItem *file=(NSPasteboardItem *)item.item;
    assert([[file stringForType:NSPasteboardTypeFileURL] isEqual:NSBundle.mainBundle.bundleURL.absoluteString]);
    assert([[file stringForType:NSPasteboardTypeURL] isEqual:NSBundle.mainBundle.bundleURL.absoluteString]);
    [tile finishDrop:NSDragOperationNone];
    assert([tile.hint.stringValue containsString:@"Click +"]);
    [_accessGuide close];
    [self showPanel];
    assert(_stepSettings.hidden && [_stepAction.title isEqual:@"Open Settings"]);
    assert(_stepAction.action==@selector(stepPrivacy:));
    assert(NSHeight(_panel.frame)>310);
    NSRect header=[_pauseSwitch convertRect:_pauseSwitch.bounds toView:_panel.contentView];
    NSRect help=[_nextStep convertRect:_nextStep.bounds toView:_panel.contentView];
    assert(NSMinY(header)>NSMaxY(help));
    openedPane=nil;[_stepAction performClick:nil];
    assert(accessPrompts==1 && [openedPane isEqual:@"Accessibility"] && _accessGuide.visible);
    ax=true;voiceState=MicState::unknown;[self refresh];voiceState=MicState::idle;
    assert(!_listener && !frames && !_accessGuide.visible);
    [self refresh];drain();[self refresh];drain();[self refresh];
    assert(prompts==4 && guides==2 && frames==4 && !_settingUp && !attempts && !_listener);
    assert(neural::loadProfile(@"Hey Skydive").size()==3 && neural::loadProfile(@"Other").empty());
    assert(_profileJustSaved && ![self needsSetupRecovery]);
    assert(_panel.visible && !_panel.fading && !_nextStep.hidden && _stepAction.action==@selector(openChat:));
    CGFloat top=NSMaxY(_panel.frame);
    [self applicationShouldHandleReopen:NSApp hasVisibleWindows:YES];
    assert(_panel.visible && !_panel.fading);
    chat=true;[self refresh];drain();[self refresh];assert(_listener);
    puts("PASS native drag data, rejected drop fallback and repeat Settings without a second prompt");
    assert(_nextStep.hidden && _panel.visible && NSHeight(_panel.frame)==310 && NSMaxY(_panel.frame)==top);
    assert([_summary.caption.stringValue isEqual:@"Listening"]);
    [_panel close];
    [self applicationShouldHandleReopen:NSApp hasVisibleWindows:NO];
    assert(_panel.visible && !_panel.fading);
    puts("PASS automatic panel, microphone, ChatGPT, scoped access, compact listening and reopen");
    puts("PASS access before training, automatic speaking prompts and four samples with ChatGPT closed");
    reset();[self reviewSetupShowingPanel:YES];[self refresh];drain();[self refresh];
    assert(prompts==5 && ![prefs() boolForKey:@"VoiceSetupPending"]);
    accept=NO;
    [self voiceSetup:nil];drain();[self refresh];
    assert(prompts==6 && neural::loadProfile(@"Hey Skydive").size()==3);
    [self toggleHey:[NSMenuItem new]];drain();
    assert(neural::loadProfile(wake::phrase(prefs())).empty());
    [self toggleHey:[NSMenuItem new]];drain();
    assert(neural::loadProfile(wake::phrase(prefs())).size()==3);
    accept=YES;
    [self pause:nil];drain();
    chat=false;ax=false;
    [self voiceSetup:nil];drain();[self refresh];drain();
    assert(_accessGuide.visible && !_listener);
    ax=true;[self refresh];drain();[self refresh];drain();
    assert([prefs() boolForKey:@"Paused"] && !_listener && _panel.visible);
    assert(neural::loadProfile(@"Hey Skydive").size()==3);
    puts("PASS cancelling retraining keeps the old profile and restores pause");
    [responses invalidate];
    [self stop];drain();
    puts("PASS existing profile preserved across launch and manual cancellation");
    return 0;
}
