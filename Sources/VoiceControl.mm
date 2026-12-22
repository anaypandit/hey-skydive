#import "VoiceControl.h"
#import <ApplicationServices/ApplicationServices.h>

static NSString *const bundleID = @"com.openai.sky.dive";
static double uptime() { return NSProcessInfo.processInfo.systemUptime; }

static NSRunningApplication *skydive() {
    for (NSRunningApplication *app in [NSRunningApplication runningApplicationsWithBundleIdentifier:bundleID])
        if (!app.terminated && app.finishedLaunching) return app;
    return nil;
}

static id attribute(id element, CFStringRef name) {
    if (!element) return nil;
    CFTypeRef value = nullptr;
    AXUIElementCopyAttributeValue((__bridge AXUIElementRef)element, name, &value);
    return CFBridgingRelease(value);
}

static NSArray *children(id element) {
    id list = attribute(element, kAXChildrenAttribute);
    return [list isKindOfClass:NSArray.class] ? list : @[];
}

static VoiceAction classify(id element) {
    for (NSString *key in @[@"AXTitle", @"AXDescription", @"AXHelp"]) {
        id label = attribute(element, (__bridge CFStringRef)key);
        if (![label isKindOfClass:NSString.class]) continue;
        VoiceAction action = voiceAction(label);
        if (action != VoiceAction::unavailable) return action;
    }
    return VoiceAction::unavailable;
}

// No screen capture or text field access. Inspect only the Session menu
// and, if needed, named buttons inside Skydive's own window hierarchy.
@interface VoiceTarget : NSObject
@property(nonatomic, strong) id element;
@property(nonatomic) VoiceAction action;
@property(nonatomic) BOOL enabled;
@property(nonatomic) BOOL menu;
@property(nonatomic) BOOL visible;
@property(nonatomic) pid_t pid;
@end
@implementation VoiceTarget
@end

static void consider(VoiceTarget *target, id element, BOOL menu) {
    VoiceAction action = classify(element);
    if (action == VoiceAction::unavailable) return;
    BOOL enabled = [attribute(element,kAXEnabledAttribute) boolValue];
    if (target.enabled && (!enabled || target.action == VoiceAction::stop)) return;
    if (target.enabled && action==VoiceAction::start && menu) return;
    target.element = element;
    target.action = action;
    target.enabled = enabled;
    target.menu = menu;
}

static VoiceTarget *findTarget(NSRunningApplication *app, bool inspect=false, bool preferMenu=false) {
    VoiceTarget *target = [VoiceTarget new];
    if (!app || !AXIsProcessTrusted()) return target;
    target.pid = app.processIdentifier;
    id root = CFBridgingRelease(AXUIElementCreateApplication(target.pid));
    AXUIElementSetMessagingTimeout((__bridge AXUIElementRef)root, .18);
    double until = uptime() + .35;
    for (id heading in children(attribute(root,kAXMenuBarAttribute))) {
        if (uptime() > until) break;
        if (![attribute(heading,kAXTitleAttribute) isEqual:@"Session"]) continue;
        for (id menu in children(heading))
            for (id item in children(menu)) consider(target,item,YES);
        break;
    }
    // The native Session menu is available even when the panel has no
    // accessible window. Use its explicit command before examining buttons.
    if (target.enabled && (!inspect || target.action==VoiceAction::stop)) {
        target.visible = !app.hidden;
        return target;
    }
    VoiceTarget *buttons = [VoiceTarget new];
    buttons.pid=target.pid;
    NSArray *windows = attribute(root,kAXWindowsAttribute);
    NSMutableArray *pending = [NSMutableArray new];
    for (id window in windows) {
        if ([attribute(window,kAXMinimizedAttribute) boolValue]) continue;

        [pending addObject:window];
    }
    for (NSUInteger i=0; i<pending.count && i<100 && uptime()<until; ++i) {
        id item = pending[i];
        NSString *role = attribute(item,kAXRoleAttribute);
        if ([role isEqual:@"AXButton"] || [role isEqual:@"AXCheckBox"]) {
            consider(buttons,item,NO);
        } else if ([role isEqual:@"AXWindow"] || [role isEqual:@"AXGroup"] ||
                   [role isEqual:@"AXToolbar"] || [role isEqual:@"AXSplitGroup"] ||
                   [role isEqual:@"AXScrollArea"] || [role isEqual:@"AXSheet"]) {
            [pending addObjectsFromArray:children(item)];
        }
        if (buttons.enabled && buttons.action == VoiceAction::stop) break;
    }
    // An empty backdrop is a window too. Require a usable control or a
    // foreground app with a Session menu before using its start command.
    target.visible = !app.hidden && (buttons.enabled || app.active);
    if (buttons.enabled && (buttons.action==VoiceAction::stop || !preferMenu || !target.enabled)) {
        buttons.visible=target.visible;
        return buttons;
    }
    return target;
}

static NSString *describe(VoiceTarget *target) {
    NSString *action = target.action == VoiceAction::start ? @"start" :
                       target.action == VoiceAction::stop ? @"stop" : @"unknown";
    return [NSString stringWithFormat:@"%@ %@ %@ %@",target.visible?@"visible":@"hidden",
            target.menu?@"menu":@"control",action,target.enabled?@"enabled":@"disabled"];
}

@implementation VoiceControl {
    WakeRequest _request;
    double _deadline, _settleUntil, _pressedAt;
    pid_t _commandOwner;
    NSUInteger _generation;
    BOOL (^_valid)(void);
    void (^_completion)(void);
}

- (MicState)readState {
    NSRunningApplication *app = skydive();
    VoiceTarget *target = findTarget(app);
    _diagnostic = app ? describe(target) : @"Skydive unavailable";
    return effectiveMic(skydiveMic(), target.enabled ? target.action : VoiceAction::unavailable);
}

- (void)cancel {
    _generation++;
    _pending = NO;
    _valid = nil;
    _completion = nil;
}

- (void)finish:(NSString *)message {
    _result = message;
    void (^completion)(void) = _completion;
    [self cancel];
    if (completion) completion();
}

- (void)beginWhile:(BOOL (^)(void))valid completion:(void (^)(void))completion {
    if (_pending) return;
    _generation++;
    _pending = YES;
    _request = {};
    _result = nil;
    _valid = [valid copy];
    _completion = [completion copy];
    _deadline = uptime()+(skydive()?9:15);
    _pressedAt=0;
    _commandOwner=0;
    _retried=NO;
    _settleUntil = 0;
    [self advance];
}

- (void)advance {
    if (!_pending || !_valid()) return [self cancel];
    MicState mic = skydiveMic();
    if (mic == MicState::active) return [self finish:@"Voice is on"];
    NSRunningApplication *app = skydive();
    VoiceTarget *target = nil;
    if (uptime() >= _settleUntil)
        target = findTarget(app,true,_request.submitted);
    if (target) _diagnostic=describe(target);
    if (!_pending || !_valid()) return [self cancel];
    mic=skydiveMic();
    // Some Skydive builds use a non-activating panel. Once the reopen
    // event settles, their enabled Session menu can be the only AX surface.
    BOOL menuReady=_request.revealed && target.menu && uptime()>_settleUntil+.8 && !app.hidden;
    BOOL explicitStart=target.enabled && target.menu && (target.visible || menuReady) && !app.hidden &&
        target.action==VoiceAction::start && [attribute(target.element,kAXTitleAttribute) isEqual:@"Start Voice"];
    BOOL retry=_request.shouldRetry(mic,explicitStart,_commandOwner && _commandOwner==target.pid,
                                     uptime()-_pressedAt) && uptime()+1 < _deadline;
    // Leave the request submitted until a fresh, enabled Start Voice command
    // has passed the final ownership, permission and idle checks.
    WakeStep step = _request.next(mic, target.enabled ? target.action : VoiceAction::unavailable,
                                  (!target.visible && !menuReady) || app.hidden, uptime() >= _deadline);
    if (retry && step==WakeStep::wait) step=WakeStep::start;
    switch (step) {
        case WakeStep::success: return [self finish:@"Voice is on"];
        case WakeStep::failed:
            if (_request.submitted) return [self finish:@"Voice activation unconfirmed"];
            return [self finish:@"No available Start Voice control"];
        case WakeStep::reveal: {
            NSURL *url = app.bundleURL ?: [NSWorkspace.sharedWorkspace URLForApplicationWithBundleIdentifier:bundleID];
            if (!url || ![[NSBundle bundleWithURL:url].bundleIdentifier isEqual:bundleID])
                return [self finish:@"Open Skydive in ChatGPT once"];
            _request.revealed = true;
            _settleUntil = uptime()+.45;
            [app unhide];
            NSWorkspaceOpenConfiguration *config = NSWorkspaceOpenConfiguration.configuration;
            config.activates = YES;
            config.createsNewApplicationInstance = NO;
            [NSWorkspace.sharedWorkspace openApplicationAtURL:url configuration:config completionHandler:nil];
            break;
        }
        case WakeStep::start: {
            // A stale AX reference must never turn into a blind toggle.
            pid_t owner = 0;
            AXUIElementRef item = (__bridge AXUIElementRef)target.element;
            if (!item || AXUIElementGetPid(item,&owner) != kAXErrorSuccess ||
                owner != target.pid || skydive().processIdentifier != owner ||
                classify(target.element) != VoiceAction::start ||
                ![attribute(target.element,kAXEnabledAttribute) boolValue] ||
                !_valid() || uptime() >= _deadline || skydiveMic() != MicState::idle) break;
            if (retry) {
                if (!target.menu || ![attribute(target.element,kAXTitleAttribute) isEqual:@"Start Voice"]) break;
                _retried=YES;
                _request.recovered=true;
            }
            _request.submitted = true;
            _pressedAt=uptime();
            _commandOwner=owner;
            if (!retry) _deadline=MAX(_deadline,_pressedAt+7);
            AXError error = AXUIElementPerformAction(item,kAXPressAction);
            if (error == kAXErrorCannotComplete) _commandOwner=0; // Never repeat an ambiguous AX timeout.
            if (error != kAXErrorSuccess && error != kAXErrorCannotComplete)
                return [self finish:@"Skydive declined Start Voice"];
            break;
        }
        case WakeStep::wait: break;
    }
    NSUInteger generation = _generation;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 140*NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
        if (generation == self->_generation) [self advance];
    });
}
@end
