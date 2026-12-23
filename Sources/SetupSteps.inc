// Opening from Finder or completing setup must never toggle the panel closed.
- (void)showPanel {
    if (_settingUp || NSApp.modalWindow || _accessGuide.visible) return;
    if (!_panel.visible) [self handleStatusEvent:nil];
    else if (_panel.fading) [_panel fadeIn];
    else [_panel orderFront:nil];
}
- (BOOL)applicationShouldHandleReopen:(NSApplication *)app hasVisibleWindows:(BOOL)visible {
    if (NSApp.modalWindow) [NSApp.modalWindow makeKeyAndOrderFront:nil];
    else if (_accessGuide.visible) [_accessGuide orderFrontRegardless];
    else [self showPanel];
    return YES;
}
- (void)explainSettings:(NSString *)name {
    [_panel close];
    NSAlert *alert=[NSAlert new];
    alert.messageText=@"Open System Settings";
    if (@available(macOS 27.0,*)) {
        if ([name isEqual:@"Accessibility"]) name=@"System & App Protection Override";
    }
    alert.informativeText=[NSString stringWithFormat:@"In Privacy & Security, open %@ and enable Hey Skydive.",name];
    [alert runModal];
    [self showPanel];
}
- (void)openChat:(id)sender {
    NSURL *url=chatURL();
    if (!url) {
        NSAlert *alert=[NSAlert new];
        alert.messageText=@"ChatGPT for Mac wasn’t found";
        alert.informativeText=@"Open the ChatGPT desktop app to continue. If you need to install it, visit the ChatGPT download page.";
        [alert addButtonWithTitle:@"Download Page"];
        [alert addButtonWithTitle:@"Cancel"];
        [_panel close];
        if ([alert runModal]==NSAlertFirstButtonReturn)
            [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"https://chatgpt.com/download/"]];
        [self showPanel];
        return;
    }
    [NSWorkspace.sharedWorkspace openApplicationAtURL:url configuration:NSWorkspaceOpenConfiguration.configuration
        completionHandler:^(NSRunningApplication *app, NSError *error) {
            dispatch_async(dispatch_get_main_queue(), ^{
                if (error) [NSApp presentError:error];
                [self refresh];
            });
        }];
}
- (void)stepPrivacy:(id)sender {
    NSMenuItem *item=[NSMenuItem new];
    item.representedObject=[_status isEqual:@"Allow Microphone access"] ? @"Microphone" : @"Accessibility";
    [self privacy:item];
}
- (void)recoverSetup:(id)sender {
    _showRecovery=NO;
    [prefs() setBool:YES forKey:@"VoiceSetupReviewedV2"];
    if (sender==_stepAction) {
        _guidedSetupAccess=NO;
        [prefs() setBool:YES forKey:@"VoiceSetupPending"];
        [prefs() setBool:YES forKey:@"VoiceSetupRequested"];
    }
    [self refresh];
}
- (void)updateSteps {
    BOOL control=[_status isEqual:@"Allow Accessibility access"];
    BOOL mic=[_status isEqual:@"Allow Microphone access"];
    BOOL chat=[_status isEqual:@"Waiting for ChatGPT"];
    BOOL recover=_showRecovery && ![prefs() boolForKey:@"Paused"];
    if (!control && !mic) _guidingAccess=NO;
    BOOL visible=recover || control || mic || chat;
    if (visible == _nextStep.hidden) {
        _nextStep.hidden=!visible;
        NSRect frame=_panel.frame;
        CGFloat delta=NSHeight(_nextStep.frame)*(visible?1:-1);
        frame.size.height+=delta;
        frame.origin.y-=delta;
        [CATransaction begin];
        [CATransaction setDisableActions:YES];
        [_panel setFrame:frame display:NO];
        [_panel.contentView layoutSubtreeIfNeeded];
        [CATransaction commit];
        [_panel invalidateShadow];
        _panel.originInPanel=NSMakePoint(_panel.originInPanel.x,NSHeight(frame));
    }
    if (!visible) return;
    _stepSettings.hidden=!recover;
    _stepAction.frame=NSMakeRect(22,11,recover?151:312,32);
    if (recover) {
        _stepTitle.stringValue=@"No voice profile saved";
        _stepHelp.stringValue=@"Try the four voice prompts again, or keep using the built-in detector.";
        _stepAction.title=@"Set Up My Voice";
        _stepSettings.title=@"Use Built-In";
        _stepSettings.action=_stepAction.action=@selector(recoverSetup:);
    } else if (mic) {
        _stepTitle.stringValue=[prefs() boolForKey:@"VoiceSetupRequested"] ? @"1 of 3  ·  Allow microphone access" : @"Allow microphone access";
        _stepHelp.stringValue=@"Turn on Hey Skydive in Microphone. Setup continues when access is allowed.";
        _stepAction.title=@"Open Microphone";
        _stepAction.action=@selector(stepPrivacy:);
    } else if (control) {
        _stepTitle.stringValue=[prefs() boolForKey:@"VoiceSetupRequested"] ? @"2 of 3  ·  Allow access to Skydive" : @"Allow access to Skydive";
        _stepHelp.stringValue=@"Hey Skydive needs permission to click Start Voice. A guide will open beside Settings.";
        _stepAction.title=@"Open Settings";
        _stepAction.action=@selector(stepPrivacy:);
    } else {
        _stepTitle.stringValue=_profileJustSaved ? @"Voice profile saved" : @"Open ChatGPT to listen";
        _stepHelp.stringValue=@"Keep ChatGPT open. If this is your first time using Skydive, start and stop voice there once.";
        _stepAction.title=@"Open ChatGPT";
        _stepAction.action=@selector(openChat:);
    }
}
- (void)buildSteps:(NSView *)v {
    _nextStep=[[NSView alloc] initWithFrame:NSMakeRect(0,228,356,122)];
    _nextStep.hidden=YES;
    [v addSubview:_nextStep];
    _stepTitle=[NSTextField labelWithString:@""];
    _stepTitle.frame=NSMakeRect(23,94,310,19);
    _stepTitle.font=[NSFont systemFontOfSize:14 weight:NSFontWeightSemibold];
    [_nextStep addSubview:_stepTitle];
    _stepHelp=[NSTextField wrappingLabelWithString:@""];
    _stepHelp.frame=NSMakeRect(23,49,310,40);
    _stepHelp.font=[NSFont systemFontOfSize:12];
    _stepHelp.textColor=NSColor.labelColor;
    [_nextStep addSubview:_stepHelp];
    auto actionButton=^(BOOL secondary){
        NSButton *button=[NSButton buttonWithTitle:@"" target:self action:NULL];
        SetupButtonCell *cell=[[SetupButtonCell alloc] initTextCell:@""];
        cell.secondary=secondary;
        button.cell=cell;
        button.target=self;
        [_nextStep addSubview:button];
        return button;
    };
    _stepAction=actionButton(NO);
    _stepSettings=actionButton(YES);
    _stepSettings.frame=NSMakeRect(183,11,151,32);
    NSBox *line=[[NSBox alloc] initWithFrame:NSMakeRect(22,0,312,1)];
    line.boxType=NSBoxSeparator;
    [_nextStep addSubview:line];
}
