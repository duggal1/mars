// Feed a saved window frame to the production stream handler without accessing the display.
#import "fixture.h"

static CMSampleBufferRef sample(CGImageRef frame){
    size_t w=CGImageGetWidth(frame),h=CGImageGetHeight(frame);
    CVPixelBufferRef pixels=NULL;
    assert(CVPixelBufferCreate(NULL,w,h,kCVPixelFormatType_32BGRA,NULL,&pixels)==kCVReturnSuccess);
    assert(CVPixelBufferLockBaseAddress(pixels,0)==kCVReturnSuccess);
    CGColorSpaceRef space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef c=CGBitmapContextCreate(CVPixelBufferGetBaseAddress(pixels),w,h,8,
        CVPixelBufferGetBytesPerRow(pixels),space,kCGBitmapByteOrder32Little|kCGImageAlphaPremultipliedFirst);
    assert(c);
    CGContextDrawImage(c,CGRectMake(0,0,w,h),frame);
    CGContextRelease(c);
    CVPixelBufferUnlockBaseAddress(pixels,0);
    CVBufferSetAttachment(pixels,kCVImageBufferCGColorSpaceKey,space,kCVAttachmentMode_ShouldPropagate);
    CGColorSpaceRelease(space);
    CMVideoFormatDescriptionRef format=NULL;
    assert(!CMVideoFormatDescriptionCreateForImageBuffer(NULL,pixels,&format));
    CMSampleTimingInfo time={CMTimeMake(1,60),kCMTimeZero,kCMTimeInvalid};
    CMSampleBufferRef result=NULL;
    assert(!CMSampleBufferCreateReadyWithImageBuffer(NULL,pixels,format,&time,&result));
    CVPixelBufferRelease(pixels);CFRelease(format);
    return result;
}

static Dict process(CMSampleBufferRef buffer){
    MarsStream *stream=[MarsStream new];
    stream.source=@"window:fixture";
    stream.oneshot=YES;stream.target=1;stream.previewCount=1;
    stream.queue=dispatch_queue_create("mars.replay",DISPATCH_QUEUE_SERIAL);
    stream.group=dispatch_group_create();stream.permits=dispatch_semaphore_create(1);
    stream.frames=[NSMutableDictionary dictionary];
    dispatch_semaphore_t completed=dispatch_semaphore_create(0);
    __block Dict item;
    stream.result=^(Dict result){
        item=arr(result[@"items"]).firstObject;
        dispatch_semaphore_signal(completed);
    };
    // This is the one-shot callback path, which has no SCStream instance.
    SCStream *source=stream.stream;
    [stream stream:source didOutputSampleBuffer:buffer ofType:SCStreamOutputTypeScreen];
    assert(!dispatch_semaphore_wait(completed,dispatch_time(DISPATCH_TIME_NOW,5*NSEC_PER_SEC)));
    assert(item[@"id"]);
    Dict preview=sheet(@[item],@"grid",0,YES);
    assert([preview[@"_images"][0] length]);
    return item;
}

int main(int argc,const char **argv){
    @autoreleasepool{
        assert(argc==4);
        startFixture(argv[1]);
        encodes=dispatch_queue_create("mars.webp",DISPATCH_QUEUE_CONCURRENT);
        globalFrames=dispatch_semaphore_create(12);
        ctx=[CIContext contextWithOptions:@{kCIContextCacheIntermediates:@NO}];
        CMSampleBufferRef inputs[2];
        for(int i=0;i<2;i++){
            CGImageRef frame=readFrame(importURL(file(@(argv[i+2]))),0,NULL,0);
            assert(frame);
            inputs[i]=sample(frame);CGImageRelease(frame);
        }
        NSMutableArray *times=[NSMutableArray array],*sizes=[NSMutableArray array];
        for(int i=0;i<16;i++)@autoreleasepool{
            double start=CACurrentMediaTime();
            Dict item=process(inputs[i%2]);
            [times addObject:@((CACurrentMediaTime()-start)*1000)];
            Dict saved=media(item[@"id"]);
            assert([saved[@"bytes"]longLongValue]>0);
            [sizes addObject:saved[@"bytes"]];
        }
        CFRelease(inputs[0]);CFRelease(inputs[1]);
        writeResults(@{@"window_processing_ms":times,@"webp_bytes":sizes});
    }
}
