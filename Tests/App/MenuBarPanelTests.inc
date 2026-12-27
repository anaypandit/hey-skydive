// Included only in the App implementation of the standalone panel tests.
- (int)checkPanel {
    [prefs() registerDefaults:@{@"WakeWord":@"Skydive",@"RequireHey":@YES,@"Sensitivity":@"Balanced"}];
    _voice=[VoiceControl new];
    _status=@"Listening for wake word";
    _icon = [NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
    _icon.button.target=self;
    _icon.button.action=@selector(togglePanel:);
    [_icon.button sendActionOn:NSEventMaskLeftMouseDown | NSEventMaskRightMouseUp];
    auto pump=[](double delay) { [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:delay]]; };
    pump(.12);
    auto press=[&](){
        NSRect r=[self statusButtonFrame];
        // Exercise both paths, including the menu bar host's duplicate event.
        if (_panel.visible) [self outsidePressAt:NSMakePoint(NSMidX(r),NSMidY(r))];
        [_icon.button sendAction:_icon.button.action to:_icon.button.target];
    };
    press();
    NSCAssert(_panel.contentView.layer.sublayerTransform.m11<.1 || _panel.reduceMotion,@"icon size");
    pump(.40);
    NSCAssert(CATransform3DIsIdentity(_panel.contentView.layer.sublayerTransform),@"full size");
    NSScreen *display=_icon.button.window.screen ?: NSScreen.mainScreen;
    CGFloat bottom=NSMaxY(display.visibleFrame)<NSMaxY(display.frame) ? NSMaxY(display.visibleFrame) : NSMinY([self statusButtonFrame]);
    CGFloat gap=bottom-NSMaxY([_panel convertRectToScreen:[_panel.surface convertRect:_panel.surface.bounds toView:nil]]);
    printf("Expanded glass to menu bar gap: %.2f points\n",gap);
    NSCAssert(fabs(gap)<.01,@"flush with menu bar");
    NSCAssert(_panel.visible && _panel.alphaValue>.99 && !_panel.fading,@"first click");
    NSCAssert([_panel.surface isKindOfClass:NSGlassEffectView.class],@"glass");
    NSCAssert(((NSGlassEffectView *)_panel.surface).cornerRadius==30,@"corners");
    NSButton *power=nil,*setup=nil;
    NSMutableArray<NSView *> *views=[NSMutableArray arrayWithObject:_panel.surface];
    for (NSUInteger i=0;i<views.count;i++) {
        NSView *view=views[i];
        [views addObjectsFromArray:view.subviews];
        if (![view isKindOfClass:NSButton.class]) continue;
        NSButton *button=(NSButton *)view;
        NSCAssert(![button.title hasPrefix:@"Test "],@"no test control");
        if (button.action==@selector(quit:)) power=button;
        if (button.action==@selector(voiceSetup:)) setup=button;
    }
    NSCAssert(power && power.target==self && power.image && power.imagePosition==NSImageOnly,@"power quits");
    NSCAssert([power.accessibilityLabel isEqual:@"Quit Hey Skydive"] && [power.toolTip isEqual:@"Quit Hey Skydive"],@"accessible power");
    NSRect quitFrame=[power convertRect:power.bounds toView:_panel.surface];
    NSRect listening=[_pauseSwitch convertRect:_pauseSwitch.bounds toView:_panel.surface];
    NSCAssert(NSWidth(quitFrame)>=28 && NSMinX(quitFrame)>=NSMaxX(listening)+10 && NSMidY(quitFrame)>215,@"separate quit hit area");
    NSCAssert(fabs(NSMidY(quitFrame)-NSMidY(listening))<1,@"aligned header");
    NSPoint center=[power convertPoint:NSMakePoint(NSMidX(power.bounds),NSMidY(power.bounds)) toView:_panel.contentView];
    NSView *hit=[_panel.contentView hitTest:center];
    NSCAssert(hit==power || [hit isDescendantOf:power],@"power receives clicks");
    NSCAssert(setup && setup.target==self && setup.image && setup.imagePosition==NSImageOnly,@"mic icon for setup");
    NSCAssert([setup.accessibilityLabel isEqual:@"Voice Setup"] && [setup.toolTip isEqual:@"Voice Setup"],@"discoverable Voice Setup");
    NSRect mic=[setup convertRect:setup.bounds toView:_panel.surface];
    NSCAssert(NSWidth(mic)>=28 && NSMinX(mic)>=NSMaxX(listening)+8,@"switch clearance");
    NSLog(@"Header switch %@ mic %@ power %@",NSStringFromRect(listening),NSStringFromRect(mic),NSStringFromRect(quitFrame));
    NSCAssert(NSMinX(quitFrame)-NSMaxX(mic)>=7.5 && fabs(NSMidY(mic)-NSMidY(quitFrame))<.5,@"separate, aligned icons");
    NSPoint micCenter=[setup convertPoint:NSMakePoint(NSMidX(setup.bounds),NSMidY(setup.bounds)) toView:_panel.contentView];
    NSView *micHit=[_panel.contentView hitTest:micCenter];
    NSCAssert(micHit==setup || [micHit isDescendantOf:setup],@"mic receives clicks");
    NSMenu *menu=[NSMenu new];
    [self menuNeedsUpdate:menu];
    NSCAssert(![menu itemWithTitle:@"Test Start Voice"] && ![menu itemWithTitle:@"Test Voice"],@"no test entry");
    NSCAssert([menu itemWithTitle:@"Quit Hey Skydive"].action==@selector(quit:),@"standard right-click quit");
    NSCAssert(_heySwitch && _heySwitch.action==@selector(toggleHey:),@"prefix switch");
    NSMenuItem *require=[menu itemWithTitle:@"Require “Hey”"];
    NSCAssert(require && require.action==@selector(toggleHey:) && require.state==_heySwitch.state,@"same prefix setting in right-click menu");
    NSPopUpButton *picker=nil;
    for (NSView *view in views)
        if ([view isKindOfClass:NSPopUpButton.class] && view.tag==2) picker=(NSPopUpButton *)view;
    NSMenu *inputs=[menu itemWithTitle:@"Microphone"].submenu;
    NSCAssert([picker.itemArray.firstObject.title isEqual:@"Automatic"] &&
              [inputs.itemArray.firstObject.title isEqual:@"Automatic"],@"automatic in both menus");
    NSSet *verified=[NSSet setWithArray:[availableMicrophones() valueForKey:@"uniqueID"]];
    for (NSMenu *list in @[picker.menu,inputs]) {
        NSMutableSet *offered=[NSMutableSet set];
        for (NSMenuItem *option in list.itemArray) {
            if (!option.enabled || option.separatorItem || [option.title isEqual:@"Automatic"]) continue;
            NSCAssert(option.representedObject && ![offered containsObject:option.representedObject],@"unique input");
            [offered addObject:option.representedObject];
        }
        NSCAssert([offered isEqual:verified],@"only verified microphones");
    }
    printf("PASS panel and right-click menu match all %lu verified microphones\n",(unsigned long)verified.count);
    NSMenu *choices=[menu itemWithTitle:@"Wake Word"].submenu;
    for(NSString *name in wake::presets()) NSCAssert([choices itemWithTitle:name],@"base preset");
    for(NSMenuItem *item in choices.itemArray) NSCAssert(!wake::hasHey(item.title),@"no prefixed duplicate");
    NSCAssert([_spokenPreview.toolTip isEqual:wake::phrase(prefs())],@"preview matches listener");
    NSRect hey=[_heySwitch convertRect:_heySwitch.bounds toView:_panel.surface];
    NSCAssert(NSMinY(hey)>140 && NSMaxY(hey)<188 && NSMaxX(_spokenPreview.frame)<NSMinX(hey),@"prefix row fits");
    BOOL divider=NO;
    for (NSView *part in views)
        if ([part isKindOfClass:NSBox.class] && NSEqualRects(part.frame,NSMakeRect(22,145,312,1))) divider=YES;
    NSCAssert(divider,@"separator between Require Hey and Sensitivity");
    NSPoint switchPoint=[_heySwitch convertPoint:NSMakePoint(NSMidX(_heySwitch.bounds),NSMidY(_heySwitch.bounds)) toView:_panel.contentView];
    NSView *switchHit=[_panel.contentView hitTest:switchPoint];
    NSCAssert(switchHit==_heySwitch || [switchHit isDescendantOf:_heySwitch],@"switch receives clicks");
    puts("PASS prefix switch, preview, wake menu, power icon, accessible name and Voice Setup");
    NSRect login=[_loginSwitch convertRect:_loginSwitch.bounds toView:_panel.surface];
    CGFloat separation=NSMinY(login);
    printf("Bottom padding %.1f points\n",separation);
    NSCAssert(separation>=16 && separation<=22,@"compact footer clearance");
    press(); pump(.28);
    NSCAssert(!_panel.visible && !_outsideClick,@"second click");
    puts("PASS first click, 30pt glass, second click, cleanup");
    for (NSAppearanceName appearance in @[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]) {
        _summary.appearance=[NSAppearance appearanceNamed:appearance];
        for (NSString *state in @[@"Listening",@"Paused",@"Waiting for ChatGPT",@"Skydive is listening • Wake word paused",@"Allow Accessibility access",@"Allow Microphone access",@"Checking Skydive microphone…",@"Checking Skydive voice…",@"Starting microphone…",@"Choose an available microphone",@"Open lid or choose an external mic",@"Wake engine unavailable",@"Microphone unavailable",@"No audio • Retrying…",@"Waiting for unlock",@"Unsupported microphone format"]) {
            [_summary showStatus:state listening:[state isEqual:@"Listening"]];
            NSCAssert([_summary.caption.textColor isEqual:NSColor.labelColor],@"neutral label");
            NSCAssert(NSMaxX(_summary.frame)+5<=NSMinX(_pauseSwitch.frame),@"%@ status %@ or toggle %@ overlaps",state,NSStringFromRect(_summary.frame),NSStringFromRect(_pauseSwitch.frame));
            NSCAssert(_summary.caption.intrinsicContentSize.width+5<=_summary.caption.frame.size.width,@"%@ fits (%@, %@)",state, NSStringFromSize(_summary.caption.intrinsicContentSize), NSStringFromRect(_summary.caption.frame));
        }
    }
    puts("PASS light and dark status labels, badge fit and switch clearance");
    press();pump(.09);
    auto size=[&]{ return _panel.contentView.layer.sublayerTransform.m11; };
    printf("Opening at 90ms: scale %.3f, alpha %.3f, origin %.1f %.1f, flipped %d\n",size(),_panel.alphaValue,_panel.originInPanel.x,_panel.originInPanel.y,_panel.contentView.layer.geometryFlipped);
    NSCAssert(_panel.reduceMotion || (size()>.045 && size()<1),@"grows");
    NSCAssert(_panel.originInPanel.y<=NSHeight(_panel.frame),@"origin stays within host");
    NSCAssert(NSHeight(_panel.surface.frame)==310 && NSWidth(_panel.surface.frame)==356,@"glass layout preserved");
    CALayer *clip=_panel.surface.superview.layer;
    NSCAssert(clip.masksToBounds && clip.cornerRadius==30 && clip.superlayer==_panel.contentView.layer,@"rounded clipping follows the glass animation");
    NSCAssert(NSEqualRects(clip.bounds,_panel.surface.frame),@"no overdraw at top and bottom");
    press();pump(.25); NSCAssert(!_panel.visible,@"close while appearing");
    press();pump(.40);press();pump(.08);
    CGFloat alpha=_panel.alphaValue, closingScale=size();
    NSCAssert(_panel.reduceMotion || closingScale<.99,@"shrinks");
    press();
    NSCAssert(fabs(size()-closingScale)<.001,@"no scale jump");
    NSCAssert(fabs(alpha-_panel.alphaValue)<.01,@"continuity");
    pump(.4);
    NSCAssert(_panel.visible && !_panel.ignoresMouseEvents && _panel.alphaValue>.99,@"reopen");
    puts("PASS immediate reversal of separate button actions");
    NSRect r=[self statusButtonFrame];
    [self outsidePressAt:NSMakePoint(NSMaxX(r)+10,NSMidY(r))];pump(.3);
    NSCAssert(!_panel.visible,@"adjacent icon");
    press();pump(.38);[self outsidePressAt:NSMakePoint(200,200)];pump(.3);
    NSCAssert(!_panel.visible,@"desktop");
    press();pump(.38);[_panel cancelOperation:nil];pump(.3);
    NSCAssert(!_panel.visible,@"escape");
    puts("PASS neighboring icon, outside press, escape");
    // Use native mouse events so click counts are covered, unlike sendAction: alone.
    NSInteger eventNumber=1000;
    auto click=[&](NSInteger count) {
        NSEvent *event=[NSEvent mouseEventWithType:NSEventTypeLeftMouseDown
          location:NSMakePoint(8,8) modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
          windowNumber:_icon.button.window.windowNumber context:nil eventNumber:++eventNumber
          clickCount:count pressure:1];
        [self handleStatusEvent:event];
        return event;
    };
    click(1); pump(.09); click(2); pump(.42);
    if (!_panel.visible || _panel.fading || _panel.transition || _panel.expansion<.999) {
        puts("FAIL double-click from closed reversed the opening animation");
        return 1;
    }
    click(1); pump(.07); click(2); pump(.35);
    NSCAssert(!_panel.visible && !_outsideClick,@"double-click from open closes once");
    puts("PASS double-click from closed and from open");
    NSEvent *first=click(1);
    [self handleStatusEvent:first]; pump(.04); click(2); click(3); pump(.42);
    NSCAssert(_panel.visible && !_panel.fading && _panel.expansion>.999,@"duplicate and triple");
    click(1); pump(MIN(.34,NSEvent.doubleClickInterval*.8)); click(2); pump(.36);
    NSCAssert(!_panel.visible && !_outsideClick,@"late second press after close");
    puts("PASS duplicate, triple and late second press");
    click(1);pump(.06);click(1);pump(.33);
    NSCAssert(!_panel.visible && !_outsideClick,@"distinct single clicks");
    click(1); pump(.06); [self outsidePressAt:NSMakePoint(200,200)]; click(2);pump(.35);
    NSCAssert(!_panel.visible && !_outsideClick,@"outside press while opening");
    puts("PASS independent single clicks and outside click mid-gesture");
    return 0;
}
