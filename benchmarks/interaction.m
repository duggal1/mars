#import "fixture.h"

static void pumpUntil(BOOL (^readyNow)(void)){
    double end=CACurrentMediaTime()+6;
    while(!readyNow()){
        assert(CACurrentMediaTime()<end);
        [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.001]];
    }
}

static Dict interaction(Dict item){
    NSMutableArray *seeks=[NSMutableArray array],*inspect=[NSMutableArray array];
    present(item,NO,0);
    AVPlayerItemVideoOutput *output=[[AVPlayerItemVideoOutput alloc]initWithPixelBufferAttributes:nil];
    [player.currentItem addOutput:output];
    pumpUntil(^BOOL{return player.currentItem.status==AVPlayerItemStatusReadyToPlay;});
    for(int i=0;i<5;i++){
        double start=CACurrentMediaTime();
        double end=i%2?1:2.5;
        for(int j=0;j<30;j++){
            double target=end-(29-j)*.02;
            playback(@{@"action":@"seek",@"time":@(target)},^(Dict result){assert(!result[@"error"]);});
        }
        pumpUntil(^BOOL{
            CMTime now=player.currentItem.currentTime;
            if(fabs(CMTimeGetSeconds(now)-end)>.002 || ![output hasNewPixelBufferForItemTime:now])return NO;
            CMTime displayed=kCMTimeInvalid;
            CVPixelBufferRef image=[output copyPixelBufferForItemTime:now itemTimeForDisplay:&displayed];
            if(!image)return NO;
            CVPixelBufferRelease(image);
            return fabs(CMTimeGetSeconds(displayed)-end)<.05;
        });
        [seeks addObject:@((CACurrentMediaTime()-start)*1000)];
    }
    Dict args=@{@"mode":@"frame",@"time":@2.5,@"id":item[@"id"],@"width":@480,@"height":@270};
    Str reference=nil;
    for(int i=0;i<9;i++)@autoreleasepool{
        dispatch_semaphore_t complete=dispatch_semaphore_create(0);
        __block NSData *payload=nil;
        double start=CACurrentMediaTime();
        route(@"inspect",args,^(Dict result){
            payload=json(result);
            dispatch_semaphore_signal(complete);
        });
        assert(!dispatch_semaphore_wait(complete,dispatch_time(DISPATCH_TIME_NOW,6*NSEC_PER_SEC)));
        [inspect addObject:@((CACurrentMediaTime()-start)*1000)];
        Dict frame=parse(payload);
        Str image=arr(frame[@"_images"]).firstObject;
        assert(image.length && [frame[@"width"]intValue]==480 && fabs([frame[@"time"]doubleValue]-2.5)<.1);
        if(reference)assert([reference isEqual:image]);
        reference=image;
    }
    return @{@"seek_burst_ms":seeks,@"inspect_crop_ms":inspect};
}

int main(int argc,const char **argv){
    @autoreleasepool{
        assert(argc==4);
        startFixture(argv[1]);
        work=dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0);
        uiStarted=YES;
        player=[AVPlayer new];player.muted=YES;
        layer=[AVPlayerLayer playerLayerWithPlayer:player];
        Dict one=interaction(importURL(file(@(argv[2]))));
        Dict two=interaction(importURL(file(@(argv[3]))));
        writeResults(@{@"videos":@[one,two]});
    }
}
