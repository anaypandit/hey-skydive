#include "Setup/SetupSteps.inc"
- (void)editWake:(id)sender {
    [_panel close];
    dispatch_async(dispatch_get_main_queue(), ^{
        [NSApp activate];
        NSString *old=[prefs() stringForKey:@"CustomWake"];
        NSAlert *alert=[NSAlert new];
        alert.messageText=@"Custom wake word";
        alert.informativeText=@"Enter a word or short phrase using 3–48 English letters and spaces. Leave out “Hey” and use the Require “Hey” switch to add it.";
        NSTextField *field=[[NSTextField alloc] initWithFrame:NSMakeRect(0,0,286,26)];
        field.placeholderString=@"For example, Nova";
        field.stringValue=old ?: @"";
        field.usesSingleLineMode=YES;
        [field setAccessibilityLabel:@"Custom wake word"];
        alert.accessoryView=field;
        [alert addButtonWithTitle:@"Save and Use"];
        [alert addButtonWithTitle:@"Cancel"];
        if (old.length) [alert addButtonWithTitle:@"Remove"];
        alert.window.initialFirstResponder=field;
        while (true) {
            NSModalResponse response=[alert runModal];
            if (response==NSAlertThirdButtonReturn) {
                wake::removeCustom(prefs());
            } else if (response==NSAlertFirstButtonReturn) {
                try {
                    wake::saveCustom(prefs(),field.stringValue,NSBundle.mainBundle.resourcePath.fileSystemRepresentation);
                } catch(const std::exception &e) {
                    alert.informativeText=@(e.what()); continue;
                }
            } else return;
            [self stop];
            [self refresh];
            return;
        }
    });
}
- (void)toggleHey:(id)sender {
    BOOL enabled=sender && sender==_heySwitch ? _heySwitch.state==NSControlStateValueOn : ![prefs() boolForKey:@"RequireHey"];
    [prefs() setBool:enabled forKey:@"RequireHey"];
    [self stop];
    [self refresh];
    [self updatePanel];
}
- (void)updatePanel {
    if (!_panel) return;
    [self updateSteps];
    BOOL paused=[prefs() boolForKey:@"Paused"];
    BOOL active=_listener.lastBuffer && !_listener.error && !_voice.pending && !paused &&
                ![prefs() boolForKey:@"VoiceSetupPending"] && ![prefs() boolForKey:@"VoiceSetupRequested"] && !_settingUp;
    [_summary showStatus:_status listening:active];
    _heySwitch.state=[prefs() boolForKey:@"RequireHey"] ? NSControlStateValueOn : NSControlStateValueOff;
    NSString *phrase=wake::phrase(prefs());
    _spokenPreview.stringValue=[NSString stringWithFormat:@"“%@”",phrase];
    _spokenPreview.toolTip=phrase;
    _heySwitch.toolTip=[NSString stringWithFormat:@"Say “%@” to start voice",phrase];
    _pauseSwitch.state=paused ? NSControlStateValueOff : NSControlStateValueOn;
    SMAppServiceStatus login=SMAppService.mainAppService.status;
    _loginSwitch.state=login==SMAppServiceStatusEnabled ? NSControlStateValueOn : NSControlStateValueOff;
    _loginSwitch.toolTip=login==SMAppServiceStatusRequiresApproval ? @"Approve in System Settings" : @"Start Hey Skydive when you sign in";
}
- (void)panelChoice:(NSPopUpButton *)sender {
    if (sender.selectedItem.tag==101) { [self editWake:sender]; return; }
    if (sender.tag==2) {
        sender.toolTip=sender.selectedItem.toolTip;
        [self selectInput:sender.selectedItem];
    } else [self selectOption:sender.selectedItem];
    [self updatePanel];
}
- (void)panelLogin:(id)sender { [self login:sender]; [self updatePanel]; }
- (void)windowWillClose:(NSNotification *)note {
    if (note.object==_accessGuide && _guidedSetupAccess && !skydiveAccess()) {
        // A dismissed guide can be reopened without restarting setup.
        dispatch_async(dispatch_get_main_queue(), ^{
            if ([prefs() boolForKey:@"VoiceSetupRequested"] && !skydiveAccess()) [self showPanel];
        });
    }
    if (note.object!=_panel) return;
    _guidingAccess=NO;
    _profileJustSaved=NO;
    if (_outsideClick) { [NSEvent removeMonitor:_outsideClick]; _outsideClick=nil; }
    if (_diagnostics) {
        NSMutableDictionary *report=[[prefs() dictionaryForKey:@"PanelCheck"] mutableCopy];
        if (report) { report[@"visible"]=@NO; [prefs() setObject:report forKey:@"PanelCheck"]; }
    }
}
- (NSRect)statusButtonFrame {
    NSStatusBarButton *button=_icon.button;
    NSRect rect=[button.window convertRectToScreen:[button convertRect:button.bounds toView:nil]];
    NSScreen *screen=button.window.screen;
    if (screen) rect.size.height=MAX(rect.size.height,NSMaxY(screen.frame)-NSMinY(rect));
    return rect;
}
- (void)outsidePressAt:(NSPoint)point {
    // macOS can also report presses on our status item through the menu bar host.
    // Let the button action handle that press exactly once.
    if (NSPointInRect(point,[self statusButtonFrame])) return;
    if (NSPointInRect(point,_panel.frame)) return;
    if (_guidingAccess && [NSWorkspace.sharedWorkspace.frontmostApplication.bundleIdentifier isEqual:@"com.apple.systempreferences"]) return;
    [_panel fadeOut];
}
- (void)togglePanel:(id)sender {
    [self handleStatusEvent:sender ? NSApp.currentEvent : nil];
}
- (void)handleStatusEvent:(NSEvent *)event {
    if (_settingUp) return;
    if (event && event.type==NSEventTypeLeftMouseDown) {
        // Act immediately on the first press. Further events in the same
        // macOS multi-click sequence must not reverse or restart the panel.
        NSTimeInterval elapsed=event.timestamp-_lastIconPress;
        if (_lastIconPress>0 && elapsed==0 && event.eventNumber==_lastIconEvent) return;
        BOOL repeated=_lastIconPress>0 && event.clickCount>1 &&
                      elapsed>=0 && elapsed<=NSEvent.doubleClickInterval;
        _lastIconPress=event.timestamp;
        _lastIconEvent=event.eventNumber;
        if (repeated) return;
    }
    if (event && event.type==NSEventTypeRightMouseUp) {
        if (_panel.visible) [_panel close];
        NSMenu *menu=[NSMenu new];
        [self menuNeedsUpdate:menu];
        [menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(0,0) inView:_icon.button];
        return;
    }
    if (_panel.visible) {
        if (_panel.fading) [_panel fadeIn];
        else [_panel fadeOut];
        return;
    }
    NSRect anchor=[self statusButtonFrame];
    NSScreen *screen=_icon.button.window.screen ?: NSScreen.mainScreen;
    NSRect area=screen.visibleFrame;
    NSRect bounds=NSMakeRect(0,0,356,310);
    CGFloat barBottom=NSMaxY(area)<NSMaxY(screen.frame) ? NSMaxY(area) : NSMinY(anchor);
    NSRect frame=NSOffsetRect(bounds,round(NSMidX(anchor)-NSMidX(bounds)),barBottom-NSHeight(bounds));
    frame.origin.x=MAX(NSMinX(area)+4,MIN(frame.origin.x,NSMaxX(area)-360));
    frame.origin.y=MAX(NSMinY(area),frame.origin.y);
    _panel=[[WakePanel alloc] initWithContentRect:frame
        styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel
        backing:NSBackingStoreBuffered defer:NO];
    _panel.delegate=self;
    _panel.releasedWhenClosed=NO;
    _panel.opaque=NO;
    _panel.backgroundColor=NSColor.clearColor;
    _panel.hasShadow=YES;
    _panel.hidesOnDeactivate=NO;
    _panel.level=NSPopUpMenuWindowLevel;
    _panel.animationBehavior=NSWindowAnimationBehaviorNone;
    _panel.collectionBehavior=NSWindowCollectionBehaviorTransient|NSWindowCollectionBehaviorMoveToActiveSpace|NSWindowCollectionBehaviorFullScreenAuxiliary;
    NSView *host=[[NSView alloc] initWithFrame:bounds];
    host.wantsLayer=YES;
    _panel.contentView=host;
    NSRect actual=_panel.frame;
    _panel.originInPanel=NSMakePoint(NSMidX(anchor)-NSMinX(actual),NSHeight(actual));
    // Keep the glass rim and backdrop inside a single round outline, even
    // while the layer tree is being scaled or resized for a permission row.
    NSView *clip=[[NSView alloc] initWithFrame:bounds];
    clip.wantsLayer=YES;
    clip.layer.cornerRadius=30;
    clip.layer.cornerCurve=kCACornerCurveCircular;
    clip.layer.masksToBounds=YES;
    clip.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    [host addSubview:clip];
    NSView *v=[[NSView alloc] initWithFrame:bounds];
    v.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    if (@available(macOS 26.0,*)) {
        NSGlassEffectView *glass=[[NSGlassEffectView alloc] initWithFrame:bounds];
        glass.style=NSGlassEffectViewStyleRegular;
        glass.cornerRadius=30;
        glass.contentView=v;
        glass.wantsLayer=YES; [clip addSubview:glass]; _panel.surface=glass;
    } else {
        NSVisualEffectView *base=[[NSVisualEffectView alloc] initWithFrame:bounds];
        base.material=NSVisualEffectMaterialPopover;
        base.blendingMode=NSVisualEffectBlendingModeBehindWindow;
        base.state=NSVisualEffectStateActive;
        base.wantsLayer=YES;
        base.layer.cornerRadius=30;
        base.layer.cornerCurve=kCACornerCurveContinuous;
        base.layer.masksToBounds=YES;
        [base addSubview:v];
        [clip addSubview:base]; _panel.surface=base;
    }
    _panel.surface.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    auto capsule=^(NSButton *button, NSRect frame) {
        if (@available(macOS 26.0,*)) {
            NSGlassEffectView *pill=[[NSGlassEffectView alloc] initWithFrame:frame];
            pill.cornerRadius=NSHeight(frame)/2;
            if (@available(macOS 27.0,*)) pill.effectIsInteractive=YES;
            NSView *inside=[[NSView alloc] initWithFrame:NSMakeRect(0,0,NSWidth(frame),NSHeight(frame))];
            button.bordered=NO;
            button.frame=NSInsetRect(inside.bounds,[button isKindOfClass:NSPopUpButton.class] ? 8 : 0,0);
            button.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
            [inside addSubview:button];
            pill.contentView=inside;
            [v addSubview:pill];
        } else {
            button.frame=frame;
            [v addSubview:button];
        }
    };
    auto label=^(NSString *s,CGFloat x,CGFloat y,CGFloat width,CGFloat size,BOOL bold){
        NSTextField *l=[NSTextField labelWithString:s];
        l.font=[NSFont systemFontOfSize:size weight:bold ? NSFontWeightSemibold : NSFontWeightRegular];
        l.frame=NSMakeRect(x,y,width,21); l.lineBreakMode=NSLineBreakByTruncatingTail;
        [v addSubview:l]; return l;
    };
    auto rule=^(CGFloat y){
        NSBox *line=[[NSBox alloc] initWithFrame:NSMakeRect(22,y,312,1)];
        line.boxType=NSBoxSeparator; [v addSubview:line];
    };
    auto toggle=^(NSString *title,CGFloat y,SEL action){
        if (title.length) label(title,23,y,110,14,NO);
        NSSwitch *sw=[NSSwitch new]; [sw sizeToFit];
        [sw setFrameOrigin:NSMakePoint(332-sw.frame.size.width,y+1)];
        sw.target=self; sw.action=action; [sw setAccessibilityLabel:title]; [v addSubview:sw]; return sw;
    };
    NSImageView *logo=[[NSImageView alloc] initWithFrame:NSMakeRect(15,241,54,54)];
    logo.image=[NSBundle.mainBundle imageForResource:@"Hey"];logo.imageScaling=NSImageScaleProportionallyUpOrDown;
    [v addSubview:logo];
    label(@"Hey Skydive",73,269,121,17,YES);
    _summary=[[ListeningBadge alloc] initWithFrame:NSMakeRect(73,243,0,21)];
    [v addSubview:_summary];
    _pauseSwitch=toggle(@"",257,@selector(pause:));
    [_pauseSwitch setFrameOrigin:NSMakePoint(254-NSWidth(_pauseSwitch.frame),round(268-NSHeight(_pauseSwitch.frame)/2))];
    [_pauseSwitch setAccessibilityLabel:@"Listen for wake word"];
    _pauseSwitch.toolTip=@"Listen for wake word";
    auto headerButton=^(NSString *symbol,NSString *name,NSColor *tint,CGFloat x,SEL action) {
        NSImage *image=[[NSImage imageWithSystemSymbolName:symbol accessibilityDescription:name]
            imageWithSymbolConfiguration:[NSImageSymbolConfiguration configurationWithPointSize:14 weight:NSFontWeightMedium]];
        NSButton *button=[NSButton buttonWithImage:image target:self action:action];
        button.imagePosition=NSImageOnly;
        button.contentTintColor=tint;
        button.toolTip=name;
        [button setAccessibilityLabel:name];
        capsule(button,NSMakeRect(x,253,30,30));
    };
    headerButton(@"mic.fill",@"Voice Setup",NSColor.systemBlueColor,266,@selector(voiceSetup:));
    headerButton(@"power",@"Quit Hey Skydive",NSColor.labelColor,304,@selector(quit:));
    rule(227);
    // Keep the header pinned while the setup section expands below it.
    for (NSView *part in v.subviews) part.autoresizingMask=NSViewMinYMargin;
    [self buildSteps:v];
    _heySwitch=toggle(@"Require “Hey”",153,@selector(toggleHey:));
    _spokenPreview=label(@"",136,153,130,12,NO);
    _spokenPreview.textColor=NSColor.secondaryLabelColor;
    _spokenPreview.alignment=NSTextAlignmentRight;
    _spokenPreview.lineBreakMode=NSLineBreakByTruncatingMiddle;
    rule(145);
    NSArray *names=@[@"Wake word",@"Sensitivity",@"Microphone"];
    NSMutableArray *values=[NSMutableArray array];
    for (NSInteger i=0;i<3;i++) {
        CGFloat y=i==0 ? 194 : 154-i*42;
        label(names[i],23,y,105,14,NO);
        NSPopUpButton *p=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(134,y-5,201,32) pullsDown:NO];

        p.tag=i; p.target=self; p.action=@selector(panelChoice:); [p setAccessibilityLabel:names[i]];
        NSString *key=i==0 ? @"WakeWord" : i==1 ? @"Sensitivity" : @"Input";
        NSString *choice=[prefs() stringForKey:key];
        auto add=^(NSString *title,NSString *value){
            NSMenuItem *item=[[NSMenuItem alloc] initWithTitle:title action:NULL keyEquivalent:@""];
            item.representedObject=i==2 ? value : key;
            [p.menu addItem:item];
            if ([choice isEqualToString:value]) [p selectItem:item];
        };
        if (i==0) {
            for(NSString *word in wake::presets()) add(word,word);
            NSString *custom=[prefs() stringForKey:@"CustomWake"];
            if (custom.length) add(custom,custom);
            [p.menu addItem:NSMenuItem.separatorItem];
            add(custom.length ? @"Edit Custom Wake Word…" : @"Add Custom Wake Word…",nil);
            p.lastItem.tag=101;
        }
        if (i==1) { for(auto t:levels) add(@(t.name),@(t.name)); }
        if (i==2) {
            add(@"Automatic",nil);
            p.lastItem.toolTip=microphoneHint(nil);
            for (AVCaptureDevice *d in availableMicrophones()) {
                add(d.localizedName,d.uniqueID);
                p.lastItem.toolTip=microphoneHint(d);
            }
            if (choice && ![choice isEqualToString:p.selectedItem.representedObject]) {
                add(@"Unavailable microphone",choice);
                p.selectedItem.enabled=NO;
            }
            p.toolTip=p.selectedItem.toolTip;
        }
        capsule(p,NSMakeRect(136,y-6,196,32));
        if (_diagnostics) [values addObject:p.titleOfSelectedItem ?: @"missing"];
    }
    rule(50);
    _loginSwitch=toggle(@"Open at login",18,@selector(panelLogin:));
    [self updatePanel];
    [_panel fadeIn];
    // Monitor only mouse presses delivered to other apps while the panel is visible.
    // Local controls and their menus stay interactive. The other app gets the same click.
    __weak App *owner=self;
    _outsideClick=[NSEvent addGlobalMonitorForEventsMatchingMask:
        NSEventMaskLeftMouseDown|NSEventMaskRightMouseDown|NSEventMaskOtherMouseDown
        handler:^(NSEvent *event){
            // Use the original press position even if the pointer has moved
            // while the panel was being drawn.
            NSPoint point=event.locationInWindow;
            if (event.window) point=[event.window convertPointToScreen:point];
            [owner outsidePressAt:point];
        }];
    if (_diagnostics) {
        [prefs() setObject:@{@"visible":@(_panel.visible), @"choices":values, @"requireHey":@(_heySwitch.state), @"login":@(_loginSwitch.state), @"enabled":@(_pauseSwitch.state)} forKey:@"PanelCheck"];
    }
}
