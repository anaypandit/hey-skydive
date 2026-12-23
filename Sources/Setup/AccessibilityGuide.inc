// A real file drag from a separate window. The whole tile is a single hit
// target, including the icon, label and arrow, even when Settings is active.
@interface SetupIcon : NSView <NSDraggingSource>
@property(nonatomic,strong) NSImageView *icon, *arrow;
@property(nonatomic,weak) NSTextField *hint;
@property(nonatomic) BOOL dragging, pointsLeft;
- (NSDraggingItem *)appItemAt:(NSPoint)point;
@end

@implementation SetupIcon
- (instancetype)initWithFrame:(NSRect)frame {
    if ((self=[super initWithFrame:frame])) {
        _icon=[[NSImageView alloc] initWithFrame:NSMakeRect((NSWidth(frame)-72)/2,27,72,72)];
        _icon.image=NSApp.applicationIconImage;
        _icon.imageScaling=NSImageScaleProportionallyUpOrDown;
        [self addSubview:_icon];
        NSTextField *name=[NSTextField labelWithString:@"Hey Skydive"];
        name.frame=NSMakeRect(0,9,NSWidth(frame),18);
        name.font=[NSFont systemFontOfSize:13 weight:NSFontWeightSemibold];
        name.alignment=NSTextAlignmentCenter;
        [self addSubview:name];
        _arrow=[NSImageView new];
        _arrow.contentTintColor=NSColor.systemBlueColor;
        [self addSubview:_arrow];
        self.pointsLeft=YES;
        [self setAccessibilityElement:YES];
        [self setAccessibilityRole:NSAccessibilityImageRole];
        [self setAccessibilityLabel:@"Drag Hey Skydive to Settings, or use the Add button in Settings."];
    }
    return self;
}
- (void)setPointsLeft:(BOOL)left {
    _pointsLeft=left;
    _arrow.frame=NSMakeRect(left?18:NSWidth(self.bounds)-52,46,34,28);
    _arrow.image=[[NSImage imageWithSystemSymbolName:left?@"arrow.left":@"arrow.right" accessibilityDescription:nil]
        imageWithSymbolConfiguration:[NSImageSymbolConfiguration configurationWithPointSize:21 weight:NSFontWeightSemibold]];
}
- (void)drawRect:(NSRect)dirty {
    NSBezierPath *path=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,1,1) xRadius:17 yRadius:17];
    [[NSColor.systemBlueColor colorWithAlphaComponent:.09] setFill];
    [path fill];
    CGFloat dash[]={5,4};
    [path setLineDash:dash count:2 phase:0];
    [[NSColor.systemBlueColor colorWithAlphaComponent:.65] setStroke];
    [path stroke];
}
- (NSView *)hitTest:(NSPoint)point { return [super hitTest:point] ? self : nil; }
- (BOOL)acceptsFirstMouse:(NSEvent *)event { return YES; }
- (BOOL)mouseDownCanMoveWindow { return NO; }
- (void)resetCursorRects { [self addCursorRect:self.bounds cursor:NSCursor.openHandCursor]; }
- (NSDraggingItem *)appItemAt:(NSPoint)point {
    NSURL *url=NSBundle.mainBundle.bundleURL;
    NSPasteboardItem *file=[NSPasteboardItem new];
    [file setString:url.absoluteString forType:NSPasteboardTypeFileURL];
    [file setString:url.absoluteString forType:NSPasteboardTypeURL];
    NSDraggingItem *item=[[NSDraggingItem alloc] initWithPasteboardWriter:file];
    [item setDraggingFrame:NSMakeRect(point.x-32,point.y-32,64,64) contents:_icon.image];
    return item;
}
- (void)mouseDown:(NSEvent *)event {
    if (_dragging) return;
    _dragging=YES;
    NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
    NSDraggingSession *session=[self beginDraggingSessionWithItems:@[[self appItemAt:point]] event:event source:self];
    session.animatesToStartingPositionsOnCancelOrFail=YES;
}
- (NSDragOperation)draggingSession:(NSDraggingSession *)session sourceOperationMaskForDraggingContext:(NSDraggingContext)context {
    return context==NSDraggingContextOutsideApplication ?
        NSDragOperationCopy | NSDragOperationLink | NSDragOperationGeneric : NSDragOperationNone;
}
- (void)draggingSession:(NSDraggingSession *)session endedAtPoint:(NSPoint)point operation:(NSDragOperation)operation {
    [self finishDrop:operation];
}
- (void)finishDrop:(NSDragOperation)operation {
    _dragging=NO;
    if (operation==NSDragOperationNone)
        _hint.stringValue=@"Click + in Settings and select Hey Skydive. If missing, use Choose App… to add it from Applications.";
    else _hint.stringValue=@"Turn on Hey Skydive in Settings. If asked which app it can control, choose Skydive only.";
}
@end

// Use just the Settings window bounds. No screen capture or control of Settings.
static NSRect settingsFrame() {
    NSRunningApplication *app=[NSRunningApplication runningApplicationsWithBundleIdentifier:@"com.apple.systempreferences"].firstObject;
    if (!app) return NSZeroRect;
    NSArray *windows=CFBridgingRelease(CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly|kCGWindowListExcludeDesktopElements,kCGNullWindowID));
    for (NSDictionary *window in windows) {
        if ([window[(__bridge NSString *)kCGWindowOwnerPID] intValue]!=app.processIdentifier ||
            [window[(__bridge NSString *)kCGWindowLayer] intValue]!=0) continue;
        CGRect r;
        if (CGRectMakeWithDictionaryRepresentation((__bridge CFDictionaryRef)window[(__bridge NSString *)kCGWindowBounds],&r) &&
            NSWidth(r)>500 && NSHeight(r)>300) {
            r.origin.y=NSMaxY(NSScreen.screens.firstObject.frame)-NSMaxY(r);
            return r;
        }
    }
    return NSZeroRect;
}

@interface AccessGuide : NSPanel
@property(nonatomic,strong) SetupIcon *tile;
- (void)placeBeside:(NSRect)settings;
@end
@implementation AccessGuide
- (instancetype)init {
    self=[super initWithContentRect:NSMakeRect(0,0,268,286)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskNonactivatingPanel
        backing:NSBackingStoreBuffered defer:NO];
    if (!self) return nil;
    self.title=@"Hey Skydive";
    self.releasedWhenClosed=NO;
    self.hidesOnDeactivate=NO;
    self.level=NSFloatingWindowLevel;
    self.movableByWindowBackground=NO;
    self.collectionBehavior=NSWindowCollectionBehaviorMoveToActiveSpace|NSWindowCollectionBehaviorFullScreenAuxiliary;
    auto label=^(NSString *text,CGFloat y,CGFloat height,CGFloat size,NSFontWeight weight) {
        NSTextField *view=[NSTextField wrappingLabelWithString:text];
        view.frame=NSMakeRect(16,y,236,height);
        view.alignment=NSTextAlignmentCenter;
        view.font=[NSFont systemFontOfSize:size weight:weight];
        [self.contentView addSubview:view];
        return view;
    };
    label(@"Allow access",248,24,18,NSFontWeightSemibold);
    label(@"Drag the app into the list in Settings, then turn it on.",204,40,13,NSFontWeightRegular);
    _tile=[[SetupIcon alloc] initWithFrame:NSMakeRect(18,93,232,106)];
    [self.contentView addSubview:_tile];
    NSString *hint=@"Or click + in Settings and add Hey Skydive from Applications.";
    if (@available(macOS 27.3,*))
        hint=@"Or click + and pick Hey Skydive under Recently Requested. If asked, choose only Skydive.";
    _tile.hint=label(hint,9,72,12,NSFontWeightRegular);
    return self;
}
- (void)placeBeside:(NSRect)settings {
    NSScreen *screen=NSScreen.mainScreen;
    for (NSScreen *candidate in NSScreen.screens)
        if (!NSIsEmptyRect(settings) && NSPointInRect(NSMakePoint(NSMidX(settings),NSMidY(settings)),candidate.frame)) { screen=candidate; break; }
    NSRect area=NSInsetRect(screen.visibleFrame,8,8);
    BOOL right=NSIsEmptyRect(settings) || NSMaxX(area)-NSMaxX(settings)>=NSMinX(settings)-NSMinX(area);
    CGFloat x=right ? NSMaxX(settings)+12 : NSMinX(settings)-NSWidth(self.frame)-12;
    CGFloat y=NSMidY(settings)-NSHeight(self.frame)/2;
    if (NSIsEmptyRect(settings)) { x=NSMaxX(area)-NSWidth(self.frame); y=NSMidY(area)-NSHeight(self.frame)/2; }
    _tile.pointsLeft=right;
    [self setFrameOrigin:NSMakePoint(round(MAX(NSMinX(area),MIN(x,NSMaxX(area)-NSWidth(self.frame)))),
                                    round(MAX(NSMinY(area),MIN(y,NSMaxY(area)-NSHeight(self.frame)))))];
}
- (void)cancelOperation:(id)sender { [self close]; }
@end
