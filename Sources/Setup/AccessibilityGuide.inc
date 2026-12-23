#import "Skydive/SkydiveApplication.h"

// The first list takes the helper. On Macs with per-app access the second
// picker instead needs the *target*, even when its parent folder is hidden.
@interface SetupIcon : NSView <NSDraggingSource>
@property(nonatomic,strong) NSImageView *icon;
@property(nonatomic,strong) NSTextField *name, *caption;
@property(nonatomic,weak) NSTextField *hint;
@property(nonatomic,copy) NSURL *fileURL;
@property(nonatomic) BOOL dragging, scoped;
- (NSDraggingItem *)appItemAt:(NSPoint)point;
- (void)finishDrop:(NSDragOperation)operation;
@end

@implementation SetupIcon
- (instancetype)initWithFrame:(NSRect)frame {
    if ((self=[super initWithFrame:frame])) {
        _icon=[[NSImageView alloc] initWithFrame:NSMakeRect(10,8,48,48)];
        _icon.imageScaling=NSImageScaleProportionallyUpOrDown;
        [self addSubview:_icon];
        _name=[NSTextField labelWithString:@""];
        _name.frame=NSMakeRect(66,33,NSWidth(frame)-76,18);
        _name.font=[NSFont systemFontOfSize:14 weight:NSFontWeightSemibold];
        [self addSubview:_name];
        _caption=[NSTextField labelWithString:@""];
        _caption.frame=NSMakeRect(66,13,NSWidth(frame)-76,17);
        _caption.font=[NSFont systemFontOfSize:12];
        _caption.textColor=NSColor.secondaryLabelColor;
        [self addSubview:_caption];
        [self setAccessibilityElement:YES];
        [self setAccessibilityRole:NSAccessibilityImageRole];
    }
    return self;
}
- (void)setFileURL:(NSURL *)url {
    _fileURL=[url copy];
    _icon.image=url ? [NSWorkspace.sharedWorkspace iconForFile:url.path] :
        [NSImage imageWithSystemSymbolName:@"app.dashed" accessibilityDescription:nil];
    _name.stringValue=_scoped ? @"Skydive.app" : @"Hey Skydive.app";
    _caption.stringValue=url ? @"Drag into the file picker" : @"Open Skydive in ChatGPT first";
    [self setAccessibilityLabel:[NSString stringWithFormat:@"%@. %@",_name.stringValue,_caption.stringValue]];
    [self.window invalidateCursorRectsForView:self];
    self.needsDisplay=YES;
}
- (void)drawRect:(NSRect)dirty {
    NSBezierPath *path=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,1,1) xRadius:13 yRadius:13];
    NSColor *color=_fileURL ? NSColor.controlAccentColor : NSColor.secondaryLabelColor;
    [[color colorWithAlphaComponent:.08] setFill];
    [path fill];
    CGFloat dash[]={5,4};
    [path setLineDash:dash count:2 phase:0];
    [[color colorWithAlphaComponent:.6] setStroke];
    [path stroke];
}
- (NSView *)hitTest:(NSPoint)point { return [super hitTest:point] ? self : nil; }
- (BOOL)acceptsFirstMouse:(NSEvent *)event { return YES; }
- (BOOL)mouseDownCanMoveWindow { return NO; }
- (void)resetCursorRects { if (_fileURL) [self addCursorRect:self.bounds cursor:NSCursor.openHandCursor]; }
- (NSDraggingItem *)appItemAt:(NSPoint)point {
    if (!_fileURL) return nil;
    NSDraggingItem *item=[[NSDraggingItem alloc] initWithPasteboardWriter:_fileURL];
    [item setDraggingFrame:NSMakeRect(point.x-24,point.y-24,48,48) contents:_icon.image];
    return item;
}
- (void)mouseDown:(NSEvent *)event {
    NSPoint p=event.locationInWindow;
    if (_dragging || !_fileURL) return;
    NSDraggingItem *file=[self appItemAt:[self convertPoint:p fromView:nil]];
    _dragging=YES;
    NSDraggingSession *session=[self beginDraggingSessionWithItems:@[file] event:event source:self];
    session.animatesToStartingPositionsOnCancelOrFail=YES;
}
- (NSDragOperation)draggingSession:(NSDraggingSession *)session sourceOperationMaskForDraggingContext:(NSDraggingContext)context {
    // The open panel navigates to the file with a generic operation. A copy
    // or move into a Finder window would duplicate or relocate the app.
    return context==NSDraggingContextOutsideApplication ? NSDragOperationGeneric : NSDragOperationNone;
}
- (void)draggingSession:(NSDraggingSession *)session endedAtPoint:(NSPoint)point operation:(NSDragOperation)operation {
    [self finishDrop:operation];
}
- (void)finishDrop:(NSDragOperation)operation {
    _dragging=NO;
    // A successful file transfer does not imply a successful permission grant.
    if (operation!=NSDragOperationGeneric)
        _hint.stringValue=@"Drop inside the file picker or use Copy Path.";
    else _hint.stringValue=_scoped ?
        @"Click Add if selected. Otherwise use Copy Path." :
        @"Click Open if selected. Otherwise use Copy Path.";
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
@property(nonatomic,strong) NSButton *pathButton;
- (instancetype)initWithScopedAccess:(BOOL)scoped;
- (void)refreshTarget;
- (void)placeBeside:(NSRect)settings;
@end

@implementation AccessGuide
- (instancetype)init {
    if (@available(macOS 27.3,*)) return [self initWithScopedAccess:YES];
    return [self initWithScopedAccess:NO];
}
- (instancetype)initWithScopedAccess:(BOOL)scoped {
    self=[super initWithContentRect:NSMakeRect(0,0,342,418)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskNonactivatingPanel
        backing:NSBackingStoreBuffered defer:NO];
    if (!self) return nil;
    self.title=@"Hey Skydive";
    self.releasedWhenClosed=NO;
    self.hidesOnDeactivate=NO;
    self.level=NSFloatingWindowLevel;
    self.movableByWindowBackground=NO;
    self.collectionBehavior=NSWindowCollectionBehaviorMoveToActiveSpace|NSWindowCollectionBehaviorFullScreenAuxiliary;
    auto label=^(NSString *text,NSRect rect,CGFloat size,NSFontWeight weight) {
        NSTextField *view=[NSTextField wrappingLabelWithString:text];
        view.frame=rect;
        view.font=[NSFont systemFontOfSize:size weight:weight];
        [self.contentView addSubview:view];
        return view;
    };
    auto step=^(NSInteger number,CGFloat y,NSString *title,NSString *detail) {
        NSImageView *mark=[[NSImageView alloc] initWithFrame:NSMakeRect(17,y-2,21,21)];
        mark.image=[[NSImage imageWithSystemSymbolName:[NSString stringWithFormat:@"%ld.circle.fill",(long)number]
            accessibilityDescription:nil] imageWithSymbolConfiguration:[NSImageSymbolConfiguration configurationWithPointSize:16 weight:NSFontWeightMedium]];
        mark.contentTintColor=NSColor.controlAccentColor;
        [self.contentView addSubview:mark];
        label(title,NSMakeRect(45,y,282,18),14,NSFontWeightSemibold);
        label(detail,NSMakeRect(45,y-51,280,48),12.5,NSFontWeightRegular);
    };
    label(@"Allow access to Skydive",NSMakeRect(18,378,306,26),19,NSFontWeightSemibold);
    step(1,347,scoped ? @"Add Hey Skydive" : @"Find Hey Skydive",
        scoped ? @"Click + below the list, pick Hey Skydive, then click Choose Apps. Already listed? Click its info button." :
        @"In Accessibility, turn on Hey Skydive if it’s listed. Otherwise click + to open the file picker.");
    step(2,267,scoped ? @"Choose Skydive only" : @"Add the app",
        scoped ? @"Click + again. Drag Skydive into the file picker, then click Add and confirm." :
        @"Drag the file below into the file picker and click Open.");
    _tile=[[SetupIcon alloc] initWithFrame:NSMakeRect(45,157,278,64)];
    _tile.scoped=scoped;
    _tile.fileURL=scoped ? skydiveAppURL() : NSBundle.mainBundle.bundleURL;
    [self.contentView addSubview:_tile];
    _tile.hint=label(@"",NSMakeRect(45,103,278,49),12,NSFontWeightRegular);
    _tile.hint.textColor=NSColor.secondaryLabelColor;
    _pathButton=[NSButton buttonWithTitle:@"Copy Path" target:self action:@selector(copyPath:)];
    _pathButton.frame=NSMakeRect(41,118,103,30);
    _pathButton.bezelStyle=NSBezelStyleRounded;
    _pathButton.toolTip=@"Copy the file location to use Go to Folder in the picker";
    [self.contentView addSubview:_pathButton];
    step(3,78,scoped ? @"Allow hands-free control" : @"Turn on Hey Skydive",
        scoped ? @"For Skydive, change Ask First to Always. Confirm again and click Done." :
        @"Confirm on your Mac. Setup continues when access is on.");
    [self resetHint];
    return self;
}
- (void)resetHint {
    _pathButton.enabled=_tile.fileURL!=nil;
    _tile.hint.frame=NSMakeRect(151,108,174,40);
    _tile.hint.stringValue=_tile.fileURL ? @"Prefer the keyboard? Copy the path." : @"Waiting for Skydive…";
}
- (void)refreshTarget {
    if (!_tile.scoped || _tile.dragging || _tile.fileURL) return;
    NSURL *url=skydiveAppURL();
    if (url) { _tile.fileURL=url; [self resetHint]; }
}
- (void)copyPath:(id)sender {
    if (!_tile.fileURL) return;
    NSPasteboard *board=NSPasteboard.generalPasteboard;
    [board clearContents];
    if ([board setString:_tile.fileURL.path forType:NSPasteboardTypeString]) {
        _tile.hint.stringValue=@"In the picker, press ⇧⌘G, then ⌘V and Return.";
    } else _tile.hint.stringValue=@"Couldn’t copy. Try dragging the file.";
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

    [self setFrameOrigin:NSMakePoint(round(MAX(NSMinX(area),MIN(x,NSMaxX(area)-NSWidth(self.frame)))),
                                    round(MAX(NSMinY(area),MIN(y,NSMaxY(area)-NSHeight(self.frame)))))];
}
- (void)cancelOperation:(id)sender { [self close]; }
@end
