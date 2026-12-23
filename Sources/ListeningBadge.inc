// Draw only the small indicator and its backing. The label uses macOS text
// colors so it stays readable on glass in both light and dark appearances.
@interface ListeningBadge : NSView
@property(nonatomic, strong) NSTextField *caption;
@property(nonatomic, strong) NSColor *indicator;
- (void)showStatus:(NSString *)status listening:(BOOL)listening;
@end

@implementation ListeningBadge
- (instancetype)initWithFrame:(NSRect)frame {
    if ((self=[super initWithFrame:frame])) {
        _caption=[NSTextField labelWithString:@""];
        _caption.font=[NSFont systemFontOfSize:11.5 weight:NSFontWeightMedium];
        _caption.textColor=NSColor.labelColor;
        _caption.lineBreakMode=NSLineBreakByTruncatingTail;
        _caption.usesSingleLineMode=YES;
        [self addSubview:_caption];
    }
    return self;
}
- (void)showStatus:(NSString *)status listening:(BOOL)listening {
    NSString *text=listening ? @"Listening" : (status ?: @"Starting…");
    BOOL voice=[text hasPrefix:@"Skydive is listening"];
    BOOL needsAccess=[text hasPrefix:@"Allow "];
    // Keep the full message in the tooltip and VoiceOver label.
    static NSDictionary<NSString *,NSString *> *compact=@{
        @"Stop Skydive voice":@"Stop voice first",
        @"Starting microphone…":@"Starting mic…",
        @"Microphone unavailable":@"Mic unavailable",
        @"Couldn’t start microphone":@"Mic failed",
        @"Wake engine unavailable":@"Detector error",
        @"Allow Accessibility access":@"Accessibility",
        @"Allow Microphone access":@"Allow mic",
        @"Checking Skydive voice…":@"Checking voice…",
        @"Checking Skydive microphone…":@"Checking mic…",
        @"Open lid or choose an external mic":@"Open lid",
        @"Choose an available microphone":@"Choose a mic",
        @"Waiting for ChatGPT":@"Open ChatGPT",
        @"Waiting for unlock":@"Locked",
        @"No audio • Retrying…":@"Retrying mic…",
        @"Unsupported microphone format":@"Mic format error",
        @"Audio output unavailable":@"Audio error"
    };
    text=voice ? @"Voice active" : (compact[text] ?: text);
    if (![self.toolTip isEqualToString:status]) self.toolTip=status;
    if ([_caption.stringValue isEqualToString:text] && _indicator) return;
    _indicator=listening ? [NSColor colorWithSRGBRed:.16 green:.60 blue:.47 alpha:1] :
        voice ? NSColor.systemBlueColor : needsAccess ? NSColor.systemOrangeColor : NSColor.systemGrayColor;
    _caption.stringValue=text;
    [_caption setAccessibilityLabel:listening ? @"Listening for wake word" : (status ?: text)];
    NSSize natural=_caption.intrinsicContentSize;
    CGFloat width=MIN(121,ceil(natural.width)+29);
    [self setFrameSize:NSMakeSize(width,21)];
    _caption.frame=NSMakeRect(19,round((21-natural.height)/2),width-21,natural.height);
    [self setNeedsDisplay:YES];
}
- (void)drawRect:(NSRect)dirty {
    BOOL dark=[[self.effectiveAppearance bestMatchFromAppearancesWithNames:
        @[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]] isEqual:NSAppearanceNameDarkAqua];
    [[_indicator colorWithAlphaComponent:dark ? .20 : .105] setFill];
    [[NSBezierPath bezierPathWithRoundedRect:self.bounds xRadius:10.5 yRadius:10.5] fill];
    [_indicator setFill];
    [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(8,7,7,7)] fill];
}
@end
