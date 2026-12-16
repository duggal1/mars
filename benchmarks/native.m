// Compile the production translation unit so these tests exercise the same static functions.
#import "../native/Mars.m"

static NSArray *trials(int n, void (^run)(int)){
    NSMutableArray *times=[NSMutableArray array];
    for(int i=0;i<n;i++)@autoreleasepool{
        double start=CACurrentMediaTime();
        run(i);
        [times addObject:@((CACurrentMediaTime()-start)*1000)];
    }
    return times;
}

static void pump(void){
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.001]];
}

static Dict measure(Dict m){
    AVAssetTrack *track=[[AVURLAsset URLAssetWithURL:file(m[@"path"]) options:nil] tracksWithMediaType:AVMediaTypeVideo].firstObject;
    assert(track);
    NSMutableArray *starts=[NSMutableArray array];
    AVPlayerItemVideoOutput *output=nil;
    for(int i=0;i<7;i++){
        double begin=CACurrentMediaTime();
        present(m,YES,0);
        if(!output || ![player.currentItem.outputs containsObject:output]){
            output=[[AVPlayerItemVideoOutput alloc]initWithPixelBufferAttributes:nil];
            [player.currentItem addOutput:output];
        }
        double end=begin+5;
        BOOL decoded=NO;
        while(true){
            pump();
            double pos=CMTimeGetSeconds(player.currentTime);
            if(pos>=0 && pos<.15 && [output hasNewPixelBufferForItemTime:player.currentTime]){
                CVPixelBufferRef px=[output copyPixelBufferForItemTime:player.currentTime itemTimeForDisplay:NULL];
                if(px){decoded=YES;CVPixelBufferRelease(px);}
            }
            if(decoded && player.timeControlStatus==AVPlayerTimeControlStatusPlaying && pos>=.016 && pos<.15)break;
            assert(CACurrentMediaTime()<end);
        }
        [starts addObject:@((CACurrentMediaTime()-begin)*1000)];
        while(CMTimeGetSeconds(player.currentTime)<.20){pump();assert(CACurrentMediaTime()<end);}
        [player pause];
    }
    [player play];
    double start=CACurrentMediaTime(), initial=CMTimeGetSeconds(player.currentTime);
    double last=initial, tick=start, longest=0;
    int samples=0;
    while(CACurrentMediaTime()-start<3){
        pump();
        double pos=CMTimeGetSeconds(player.currentTime);
        if([output hasNewPixelBufferForItemTime:player.currentTime]){
            CVPixelBufferRef px=[output copyPixelBufferForItemTime:player.currentTime itemTimeForDisplay:NULL];
            if(px){samples++;CVPixelBufferRelease(px);}
        }
        if(pos>last){
            longest=MAX(longest,CACurrentMediaTime()-tick);
            tick=CACurrentMediaTime();last=pos;
        }
    }
    [player pause];
    assert(last-initial>2.5);
    NSArray *frames=trials(15,^(int i){
        double actual=0;
        CGImageRef image=readFrame(m,3.25,&actual,0);
        assert(image && fabs(actual-3.25)<.1);
        CGImageRelease(image);
    });
    NSArray *(^crops)(BOOL)=^NSArray *(BOOL same){
        return trials(9,^(int i){
            double t=same?2.5:1+i*.25;
            Dict r=readEvidence(m,@{@"mode":@"frame",@"time":@(t),@"x":@(i*10),@"y":@0,@"width":@480,@"height":@270});
            assert([r[@"width"]intValue]==480 && fabs([r[@"time"]doubleValue]-t)<.1 && [r[@"_images"][0] length]);
        });
    };
    NSArray *repeated=crops(YES), *distinct=crops(NO);
    return @{@"width":@(track.naturalSize.width),@"height":@(track.naturalSize.height),@"fps":@(track.nominalFrameRate),
        @"play_start_ms":starts,@"decoded_samples":@(samples),@"clock_progress_s":@(last-initial),@"max_clock_gap_ms":@(longest*1000),
        @"same_frame_ms":frames,@"different_crops_ms":repeated,@"different_times_ms":distinct};
}

int main(int argc,const char **argv){
    @autoreleasepool{
        assert(argc==6);
        root=@(argv[1]);
        assert(sqlite3_open(join(root,@"bench.sqlite").fileSystemRepresentation,&db)==SQLITE_OK);
        assert(sqlite3_exec(db,"PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL; CREATE TABLE media(id TEXT PRIMARY KEY, name TEXT, path TEXT, kind TEXT, created REAL, bytes INTEGER); CREATE INDEX recent ON media(created DESC);",NULL,NULL,NULL)==SQLITE_OK);
        uiStarted=YES;
        player=[AVPlayer new];player.muted=YES;
        layer=[AVPlayerLayer playerLayerWithPlayer:player];
        Dict a=importURL(file(@(argv[2]))), b=importURL(file(@(argv[3])));
        NSArray *diffs=trials(7,^(int i){
            Dict r=sheet(@[a,b],@"diff",0,NO);
            assert(media(r[@"id"]));
        });
        Dict one=measure(importURL(file(@(argv[4]))));
        Dict two=measure(importURL(file(@(argv[5]))));
        puts([[[NSString alloc]initWithData:json(@{@"diff_ms":diffs,@"videos":@[one,two]}) encoding:NSUTF8StringEncoding]UTF8String]);
        sqlite3_close(db);
    }
}
