// Exercise the production audio-to-main-queue path without opening a mic or
// loading a user's saved profile. The emitting stack must be gone at delivery.
#import "Audio/Listener.mm"
#include <cassert>

int main(int argc,char **argv) {
    @autoreleasepool {
        assert(argc==3);
        auto wav=SherpaOnnxReadWave(argv[2]);
        assert(wav && wav->sample_rate==16000 && wav->num_samples>0);
        std::vector<float> frames(32000,0);
        frames.insert(frames.end(),wav->samples,wav->samples+wav->num_samples);
        frames.resize(((frames.size()+16000+1279)/1280)*1280);
        SherpaOnnxFreeWave(wav);
        Listener *source=[[Listener alloc] initWithDevice:nil wake:^(Listener*,double){assert(false);}];
        [source prepareModels:@"Hey Skydive" resources:@(argv[1]) profile:neural::Profile{}];
        assert(!source.error);
        NSMutableArray *examples=[NSMutableArray array];
        source.onExample=^(NSData *sample) {
            assert(NSThread.isMainThread && sample.length);
            [examples addObject:sample];
        };
        auto queue=dispatch_queue_create("test.capture",DISPATCH_QUEUE_SERIAL);
        auto enqueue=[&](Listener *source,int count){
            auto done=dispatch_semaphore_create(0);
            dispatch_async(queue,^{
                @autoreleasepool {
                    for (int i=0;i<count;++i)
                        for (size_t offset=0;offset<frames.size();offset+=320)
                            [source process:frames.data()+offset count:320 at:10.+offset/16000.];
                    dispatch_semaphore_signal(done);
                }
            });
            assert(!dispatch_semaphore_wait(done,dispatch_time(DISPATCH_TIME_NOW,30*NSEC_PER_SEC)));
            assert(!source.error);
        };
        auto drain=[](){
            __block BOOL finished=NO;
            dispatch_async(dispatch_get_main_queue(),^{finished=YES;});
            NSDate *end=[NSDate dateWithTimeIntervalSinceNow:2];
            while (!finished && end.timeIntervalSinceNow>0)
                [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.01]];
            assert(finished);
        };
        enqueue(source,4);assert(!examples.count);drain();assert(examples.count==4);
        auto profile=neural::decodeProfile([examples subarrayWithRange:NSMakeRange(0,3)]);
        assert(neural::matches(neural::decodePattern(examples[3]),profile,neural::cutoff(profile)));
        enqueue(source,1);source.onExample=^(NSData *){assert(false);};drain();
        enqueue(source,1);[source invalidate];drain();assert(examples.count==4);
        __block int wakes=0;
        Listener *trained=[[Listener alloc] initWithDevice:nil wake:^(Listener*,double){
            assert(NSThread.isMainThread);
            ++wakes;
        }];
        [trained prepareModels:@"Hey Skydive" resources:@(argv[1]) profile:profile];
        assert(trained.hasProfile && !trained.error);
        enqueue(trained,1);drain();assert(wakes==1);
        puts("PASS enrolled listener recognizes the next phrase exactly once");
        puts("PASS four real listener callbacks, verification and stale delivery after cancellation or teardown");
    }
}
