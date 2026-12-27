static bool desktop=true,chat=true,closed=false,ax=true,micPermission=true;
static double clockTime=100;
static MicState voiceState=MicState::idle;
static int starts=0, stops=0, attempts=0;
static NSMutableDictionary *settings;
static NSUserDefaults *prefs() { return (id)settings; }
static double now(){return clockTime;}
static bool unlockedConsole(){return desktop;}
static bool chatOpen(){return chat;}
static bool lidClosed(){return closed;}
static NSString *openedPane;
static BOOL openPrivacyPane(NSString *name) { openedPane=name; return YES; }
static int accessPrompts=0;
static BOOL skydiveAccess(BOOL prompt=NO) {
    if (prompt) ++accessPrompts;
    return ax;
}
@interface StubDevice : NSObject
@property NSString *uniqueID;
@property (getter=isConnected) BOOL connected;
@property int32_t transportType;
@end
@implementation StubDevice
- (NSString *)localizedName {return _uniqueID;}
@end
static StubDevice *mac,*pods,*systemMic;
static NSArray<AVCaptureDevice *> *microphones(){return (id)(pods.connected?@[mac,pods]:@[mac]);}
@implementation NSMutableDictionary (TestPrefs)
- (BOOL)boolForKey:(NSString *)key{return [self[key] boolValue];}
- (void)setBool:(BOOL)val forKey:(NSString *)key{self[key]=@(val);}
- (NSString *)stringForKey:(NSString *)key{return self[key];}
@end
@interface Listener ()
@property (readwrite) double lastBuffer;
@property (readwrite) NSString *error;
@end
@implementation Listener
- (BOOL)echoCancellationActive { return self.useSpeakerProcessing; }
- (instancetype)initWithDevice:(AVCaptureDevice *)d wake:(void (^)(Listener*, double))wake {
    self=[super init]; _device=d; return self;
}
- (void)start {++starts; self.lastBuffer=now();}
- (void)stop {++stops;}
- (void)invalidate {}
@end
@implementation VoiceControl
- (void)cancel { _pending=NO; }
- (MicState)readState{return voiceState;}
- (void)beginWhile:(BOOL (^)(void))valid completion:(void (^)(void))completion {
   assert(valid()); ++attempts; _pending=YES;
}
@end

// Never register a system handler or control a real player's playback in tests.
@interface FakeAudioApplication : NSObject
@property BOOL inputMuted;
@property BOOL failRestore;
@property (copy) BOOL (^handler)(BOOL);
@end
@implementation FakeAudioApplication
+ (instancetype)sharedInstance {
    static FakeAudioApplication *audio = [FakeAudioApplication new];
    return audio;
}
- (BOOL)setInputMuteStateChangeHandler:(BOOL (^)(BOOL))handler error:(NSError **)error {
    self.handler = handler;
    return YES;
}
- (BOOL)setInputMuted:(BOOL)muted error:(NSError **)error {
    if (!muted && self.failRestore) return NO;
    self.inputMuted = muted;
    if (self.handler && !self.handler(muted)) return NO;
    [NSNotificationCenter.defaultCenter postNotificationName:AVAudioApplicationInputMuteStateChangeNotification
        object:self userInfo:@{AVAudioApplicationMuteStateKey:@(muted)}];
    return YES;
}
@end
#define AVAudioApplication FakeAudioApplication
#include "Audio/PlaybackWindow.hpp"
namespace headset {
static bool playing = false;
static bool playingToHeadphones() { return playing; }
enum class Capture { unknown, idle, ours, shared };
static Capture inputs = Capture::ours;
static int presses = 0;
static bool available = true;
static Capture capture() { return inputs; }
static bool command() { return available; }
static bool toggle() { ++presses; return true; }
}
