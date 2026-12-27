#import <AVFoundation/AVFoundation.h>

@interface Listener : NSObject <AVCaptureAudioDataOutputSampleBufferDelegate>
@property (readonly) AVCaptureDevice *device;
@property (readonly) double lastBuffer;
@property (readonly) BOOL hasSignal;
@property (readonly) BOOL hasProfile;
@property (atomic,readonly) NSInteger nearCount;
@property (atomic,copy) void (^onExample)(NSData *pattern);
@property BOOL useSpeakerProcessing;
@property (atomic) BOOL playbackMuted;
@property (readonly) BOOL echoCancellationActive;
@property (readonly) NSString *error;
- (instancetype)initWithDevice:(AVCaptureDevice *)device
                          wake:(void (^)(Listener *source, double detectedAt))wake;
- (void)start;
// Invalidate immediately on the main queue before scheduling teardown.
- (void)invalidate;
- (void)stop;
@end
