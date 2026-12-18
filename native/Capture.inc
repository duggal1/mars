static void sources(void(^result)(SCShareableContent *,NSError *)){
    [SCShareableContent getShareableContentExcludingDesktopWindows:YES onScreenWindowsOnly:YES completionHandler:^(SCShareableContent *c,NSError *e){mainq(^{result(c,e);});}];
}
static Str sourceID(id s){
    if([s isKindOfClass:SCDisplay.class])return [NSString stringWithFormat:@"display:%u",[(SCDisplay *)s displayID]];
    return [NSString stringWithFormat:@"window:%u",[(SCWindow *)s windowID]];
}
static void sourceList(Reply done){
    sources(^(SCShareableContent *content,NSError *e){
        if(e){done(marsError(e.localizedDescription));return;}
        NSMutableArray *list=[NSMutableArray array];
        for(SCDisplay *d in content.displays)[list addObject:@{@"id":sourceID(d),@"name":[NSString stringWithFormat:@"Display %u",d.displayID],@"main":@(d.displayID==CGMainDisplayID())}];
        for(SCWindow *w in content.windows)if(w.owningApplication.processID!=getpid()&&w.windowLayer==0&&w.frame.size.width>10&&w.frame.size.height>10){
            [list addObject:@{@"id":sourceID(w),@"name":[NSString stringWithFormat:@"%@  %@",w.owningApplication.applicationName?:@"Window",w.title?:@""]}];
        }
        done(@{@"sources":list});
    });
}
static Dict movieSettings(int width,int height,int fps){
    return @{AVVideoCodecKey:AVVideoCodecTypeH264,AVVideoWidthKey:@(width),AVVideoHeightKey:@(height),
      AVVideoCompressionPropertiesKey:@{AVVideoAverageBitRateKey:@((int)bounded(width*(double)height*fps*.115,2000000,100000000)),AVVideoExpectedSourceFrameRateKey:@(fps)}};
}
// Move a finished recording into the library and describe the file that was actually written.
static Dict publishMovie(Str partial,Str name,Dict facts){
    Str dest=outputPath(name);NSError *e=nil;
    if(![fm() moveItemAtPath:partial toPath:dest error:&e])return marsError(e.localizedDescription);
    NSMutableDictionary *m=[storeFile(dest,@"video")mutableCopy];
    if(m[@"error"])return m;
    [m addEntriesFromDictionary:facts];
    AVURLAsset *asset=[AVURLAsset URLAssetWithURL:file(dest) options:nil];
    double length=CMTimeGetSeconds(asset.duration);
    m[@"seconds"]=@(isfinite(length)?length:0);
    m[@"has_audio"]=@([asset tracksWithMediaType:AVMediaTypeAudio].count>0);
    m[@"playable"]=@(asset.playable);
    return m;
}
@interface MarsStream:NSObject<SCStreamOutput,SCStreamDelegate,MarsRecorder>
@property(nonatomic,strong) SCStream *stream;
@property(nonatomic,strong) AVAssetWriter *writer;
@property(nonatomic,strong) AVAssetWriterInput *video,*audio;
@property(nonatomic,strong) dispatch_queue_t queue;
@property(nonatomic,strong) dispatch_group_t group;
@property(nonatomic,strong) dispatch_semaphore_t permits;
@property(nonatomic,strong) NSMutableDictionary *frames;
@property(nonatomic,copy) Reply result;
@property(nonatomic,copy) NSString *source,*path,*stamp;
@property(nonatomic) NSInteger previewCount;
@property(nonatomic) int width,height,target,count,dropped;
@property(nonatomic) BOOL movie,stopped,started,manual,oneshot;
@property(nonatomic) CMTime first,last,lastAudio;
@property(nonatomic) double seconds;
@end
@implementation MarsStream
-(void)end:(Str)error{
    if(self.stopped)return;
    self.stopped=YES;
    [self.stream stopCaptureWithCompletionHandler:^(NSError *e){}];
    if(!self.movie){
        dispatch_group_notify(self.group,self.queue,^{
            NSMutableArray *items=[NSMutableArray array];Str problem=error;
            for(int i=0;i<self.count;i++){
                Dict r=self.frames[@(i)];
                if(r[@"error"])problem=r[@"error"];
                else if(r)[items addObject:r];
            }
            NSMutableDictionary *answer=[@{@"source":self.source,@"items":items,@"requested":@(self.target),@"dropped":@(self.dropped),@"partial":@(items.count!=self.target)}mutableCopy];
            if(problem||!items.count)answer[@"error"]=problem?:@"No complete frame arrived before the deadline.";
            self.result(answer);self.result=nil;self.stream=nil;
        });return;
    }
    if(error||!self.count||self.writer.status!=AVAssetWriterStatusWriting){
        if(self.writer.status==AVAssetWriterStatusWriting)[self.writer cancelWriting];
        [fm() removeItemAtPath:self.path error:nil];
        self.result(marsError(error?:self.writer.error.localizedDescription?:@"No video frames received."));
        self.result=nil;self.stream=nil;return;
    }
    CMTime end=CMTimeAdd(self.first,CMTimeMakeWithSeconds(self.manual?MAX(.01,CMTimeGetSeconds(CMTimeSubtract(self.last,self.first))+.016):self.seconds,60000));
    [self.writer endSessionAtSourceTime:end];[self.video markAsFinished];[self.audio markAsFinished];
    [self.writer finishWritingWithCompletionHandler:^{
        if(self.writer.status!=AVAssetWriterStatusCompleted){
            [fm() removeItemAtPath:self.path error:nil];
            self.result(marsError(self.writer.error.localizedDescription));
            self.result=nil;self.stream=nil;return;
        }
        self.result(publishMovie(self.path,[NSString stringWithFormat:@"Recording %@.mp4",self.stamp],@{@"source":self.source,@"start_pts":@(CMTimeGetSeconds(self.first)),
            @"frames":@(self.count),@"dropped":@(self.dropped),@"width":@(self.width),@"height":@(self.height)}));
        self.result=nil;self.stream=nil;
    }];
}
-(void)stop{dispatch_async(self.queue,^{self.manual=YES;[self end:nil];});}
-(void)stream:(SCStream *)stream didStopWithError:(NSError *)error{
    dispatch_async(self.queue,^{[self end:error.localizedDescription];});
}
-(void)stream:(SCStream *)stream didOutputSampleBuffer:(CMSampleBufferRef)b ofType:(SCStreamOutputType)type{
    if(self.stopped||!CMSampleBufferIsValid(b))return;
    CMTime pts=CMSampleBufferGetPresentationTimeStamp(b);
    if(!CMTIME_IS_NUMERIC(pts)){if(self.oneshot)pts=CMClockGetTime(CMClockGetHostTimeClock());else return;}
    if(type==SCStreamOutputTypeAudio){
        if(!self.count||!self.audio.readyForMoreMediaData||CMTimeCompare(pts,self.first)<0)return;
        if(CMTIME_IS_VALID(self.lastAudio)&&CMTimeCompare(pts,self.lastAudio)<=0)return;
        if(![self.audio appendSampleBuffer:b]){[self end:self.writer.error.localizedDescription?:@"Encoder refused audio."];return;}
        self.lastAudio=pts;
        return;
    }
    CVPixelBufferRef pb=CMSampleBufferGetImageBuffer(b);if(!pb)return;
    NSArray *att=(__bridge NSArray *)CMSampleBufferGetSampleAttachmentsArray(b,false);
    NSNumber *status=[att.firstObject objectForKey:SCStreamFrameInfoStatus];
    if(!self.oneshot&&(!status||status.integerValue!=SCFrameStatusComplete))return;
    if(self.count&&CMTimeCompare(pts,self.last)<=0)return;
    if(!self.started){
        self.started=YES;self.first=pts;
        if(self.movie){
            if(![self.writer startWriting]){[self end:self.writer.error.localizedDescription?:@"Encoder failed to start."];return;}
            [self.writer startSessionAtSourceTime:pts];
            __weak MarsStream *session=self;
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(self.seconds*NSEC_PER_SEC)),self.queue,^{[session end:nil];});
        }
    }
    if(self.movie){
        if(CMTimeGetSeconds(CMTimeSubtract(pts,self.first))>=self.seconds){[self end:nil];return;}
        if(!self.video.readyForMoreMediaData){self.dropped++;return;}
        if(![self.video appendSampleBuffer:b]){[self end:self.writer.error.localizedDescription?:@"Encoder refused a frame."];return;}
        self.last=pts;self.count++;return;
    }
    if(dispatch_semaphore_wait(self.permits,DISPATCH_TIME_NOW)){self.dropped++;return;}
    if(dispatch_semaphore_wait(globalFrames,DISPATCH_TIME_NOW)){dispatch_semaphore_signal(self.permits);self.dropped++;return;}
    // Copy once before returning the ScreenCaptureKit surface. WebP owns the copy.
    BOOL window=[self.source hasPrefix:@"window:"];
    CGImageRef im=NULL;WebPPicture *pic=NULL;
    if(CVPixelBufferGetPixelFormatType(pb)==kCVPixelFormatType_32BGRA &&
       CVPixelBufferLockBaseAddress(pb,kCVPixelBufferLock_ReadOnly)==kCVReturnSuccess){
        pic=calloc(1,sizeof(*pic));
        if(pic && WebPPictureInit(pic)){
            pic->use_argb=1;
            pic->width=(int)CVPixelBufferGetWidth(pb);
            pic->height=(int)CVPixelBufferGetHeight(pb);
            if(!WebPPictureImportBGRA(pic,CVPixelBufferGetBaseAddress(pb),(int)CVPixelBufferGetBytesPerRow(pb))){
                WebPPictureFree(pic);free(pic);pic=NULL;
            }
        }else{free(pic);pic=NULL;}
        CVPixelBufferUnlockBaseAddress(pb,kCVPixelBufferLock_ReadOnly);
    }
    if(!pic){
        CIImage *ci=[CIImage imageWithCVPixelBuffer:pb];
        im=[ctx createCGImage:ci fromRect:ci.extent];
    }
    if(!pic&&!im){dispatch_semaphore_signal(globalFrames);dispatch_semaphore_signal(self.permits);return;}
    int idx=self.count;self.last=pts;self.count++;
    dispatch_group_async(self.group,encodes,^{@autoreleasepool{
        Str frameName=self.target==1?[NSString stringWithFormat:@"Screenshot %@.webp",self.stamp]:
            [NSString stringWithFormat:@"Screenshot %@ %03d.webp",self.stamp,idx+1];
        id thumbnail=idx<self.previewCount?(pic?pictureThumbnail(pic,window):imageThumbnail(im)):nil;
        if(window && pic){
            for(int row=0;row<pic->height;row++)
                mars_straight((uint8_t *)(pic->argb+row*pic->argb_stride),pic->width);
        }
        NSMutableDictionary *item=[(pic?saveWebP(pic,frameName):saveImage(im,frameName))mutableCopy];
        if(thumbnail)item[@"thumbnail"]=thumbnail;
        if(pic)free(pic);if(im)CGImageRelease(im);item[@"source"]=self.source;item[@"timestamp"]=@(CMTimeGetSeconds(pts));
        @synchronized(self.frames){self.frames[@(idx)]=item;}
        dispatch_semaphore_signal(self.permits);dispatch_semaphore_signal(globalFrames);
        if(idx==0)emitUI(@{@"refresh":@YES});
    }});
    if(self.count==self.target)[self end:nil];
}
-(void)begin:(SCContentFilter *)f args:(Dict)a{
    self.stamp=clockName();
    self.queue=dispatch_queue_create("mars.capture",DISPATCH_QUEUE_SERIAL);
    self.permits=dispatch_semaphore_create(MAX(6,(long)NSProcessInfo.processInfo.activeProcessorCount));self.group=dispatch_group_create();self.frames=[NSMutableDictionary dictionary];
    self.target=bounded([a[@"count"]intValue]?:1,1,1000);
    self.seconds=bounded([a[@"seconds"]doubleValue]?:4,.1,3600);
    int fps=bounded([a[@"fps"]intValue]?:60,1,120);
    self.width=round(f.contentRect.size.width*f.pointPixelScale);self.height=round(f.contentRect.size.height*f.pointPixelScale);
    if(self.width<2||self.height<2||(int64_t)self.width*self.height>85000000){self.result(marsError(@"Invalid source size."));return;}
    SCStreamConfiguration *cfg=[SCStreamConfiguration new];cfg.width=self.width;cfg.height=self.height;
    cfg.minimumFrameInterval=CMTimeMake(1,fps);cfg.queueDepth=6;cfg.showsCursor=self.movie;
    // Let the compositor convert window pixels to the same sRGB space as canvas().
    if(!self.movie && [self.source hasPrefix:@"window:"])cfg.colorSpaceName=kCGColorSpaceSRGB;
    cfg.pixelFormat=kCVPixelFormatType_32BGRA;cfg.capturesAudio=self.movie&&[a[@"system_audio"]boolValue];cfg.excludesCurrentProcessAudio=YES;
    cfg.sampleRate=48000;cfg.channelCount=2;
    NSError *e=nil;
    if(self.movie){
        self.path=join(root,[NSString stringWithFormat:@".%@.partial.mp4",uuid()]);
        self.writer=[[AVAssetWriter alloc]initWithURL:file(self.path) fileType:AVFileTypeMPEG4 error:&e];
        if(!self.writer){self.result(marsError(e.localizedDescription));return;}
        Dict settings=movieSettings(self.width,self.height,fps);
        if(![self.writer canApplyOutputSettings:settings forMediaType:AVMediaTypeVideo]){self.result(marsError(@"This native size cannot be encoded. Select a different source."));return;}
        self.video=[AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:settings];self.video.expectsMediaDataInRealTime=YES;
        if(![self.writer canAddInput:self.video]){self.result(marsError(@"Video input unavailable."));return;}[self.writer addInput:self.video];
        if(cfg.capturesAudio){
            Dict snd=@{AVFormatIDKey:@(kAudioFormatMPEG4AAC),AVSampleRateKey:@48000,AVNumberOfChannelsKey:@2,AVEncoderBitRateKey:@192000};
            self.audio=[AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeAudio outputSettings:snd];self.audio.expectsMediaDataInRealTime=YES;
            if(![self.writer canAddInput:self.audio]){self.result(marsError(@"Audio input unavailable."));return;}[self.writer addInput:self.audio];
        }
    }
    if(!self.movie&&self.target==1){
        // One screenshot needs no stream: ask macOS for a single frame. Faster, lighter and it works on a static screen.
        self.oneshot=YES;
        __block void(^attempt)(int)=nil;
        attempt=^(int n){
            [SCScreenshotManager captureSampleBufferWithFilter:f configuration:cfg completionHandler:^(CMSampleBufferRef sb,NSError *err){
                if(!sb&&n<3){dispatch_after(dispatch_time(DISPATCH_TIME_NOW,120*NSEC_PER_MSEC*(n+1)),self.queue,^{attempt(n+1);});return;} // transient macOS refusal under load
                if(sb)CFRetain(sb);
                dispatch_async(self.queue,^{
                    if(sb){[self stream:(SCStream *)self.stream didOutputSampleBuffer:sb ofType:SCStreamOutputTypeScreen];CFRelease(sb);}
                    [self end:sb?nil:(err.localizedDescription?:@"macOS returned no screenshot.")];
                    attempt=nil;
                });
            }];
        };
        attempt(0);
        return;
    }
    self.stream=[[SCStream alloc]initWithFilter:f configuration:cfg delegate:self];
    if(![self.stream addStreamOutput:self type:SCStreamOutputTypeScreen sampleHandlerQueue:self.queue error:&e]||
       (cfg.capturesAudio&&![self.stream addStreamOutput:self type:SCStreamOutputTypeAudio sampleHandlerQueue:self.queue error:&e])){
        self.result(marsError(e.localizedDescription));return;
    }
    [self.stream startCaptureWithCompletionHandler:^(NSError *se){if(se)dispatch_async(self.queue,^{[self end:se.localizedDescription];});}];
    double timeout=self.movie?8:bounded([a[@"deadline_ms"]doubleValue]?:MAX(2000,self.target*120),100,300000)/1000.;
    __weak MarsStream *weak=self;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(timeout*NSEC_PER_SEC)),self.queue,^{
        MarsStream *session=weak;if(!session.movie||!session.started)[session end:nil];
    });
}
@end
#include "Browser.inc"
#include "WebBatch.inc"

static BOOL isBrowser(SCWindow *w){
    return [@[@"com.google.chrome",@"com.google.chrome.canary",@"org.chromium.chromium",@"com.apple.safari",@"company.thebrowser.browser",
        @"com.microsoft.edgemac",@"com.brave.browser",@"org.mozilla.firefox"]containsObject:w.owningApplication.bundleIdentifier.lowercaseString?:@""];
}
static void captureCore(Dict a,BOOL movie,Reply done){
    NSArray *asked=arr(a[@"sources"]);
    if(!asked.count)asked=@[str(a[@"source"]).length?a[@"source"]:[NSString stringWithFormat:@"display:%u",CGMainDisplayID()]];
    NSArray *keys=[NSOrderedSet orderedSetWithArray:asked].array;
    if([a[@"count"]integerValue]>1000||keys.count>100||keys.count*MAX(1,[a[@"count"]intValue])>1000){done(marsError(@"Limit is 100 sources or 1,000 frames per job."));return;}
    sources(^(SCShareableContent *c,NSError *e){
        if(e||!c){done(marsError(e.localizedDescription));return;}
        NSMutableDictionary *filters=[NSMutableDictionary dictionary];
        for(SCDisplay *d in c.displays){
            NSArray *excluded=[c.windows filteredArrayUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(SCWindow *w,NSDictionary *b){return w.owningApplication.processID==getpid();}]];
            filters[sourceID(d)]=[[SCContentFilter alloc]initWithDisplay:d excludingWindows:excluded];
        }
        for(SCWindow *w in c.windows)if(w.owningApplication.processID!=getpid()&&[keys containsObject:sourceID(w)])filters[sourceID(w)]=[[SCContentFilter alloc]initWithDesktopIndependentWindow:w];
        // Agents should record a page by URL. The user's own browser needs an explicit request.
        if(movie&&[a[@"agent"]isEqual:@YES]&&![a[@"visible"]boolValue])for(SCWindow *w in c.windows)if([keys containsObject:sourceID(w)]&&isBrowser(w)){
            done(marsFail(@"MARS_USE_HEADLESS",@"This is the user's browser. Call record with url to use a hidden browser. Pass visible:true only if the user asked to record this window.",NO,@"record_with_url"));return;
        }
        for(Str k in keys)if(!filters[k]){done(marsError(@"Source unavailable. Refresh sources and select it again."));return;}
        int64_t estimate=0;
        for(Str key in keys){
            SCContentFilter *f=filters[key];
            double pixels=f.contentRect.size.width*f.contentRect.size.height*f.pointPixelScale*f.pointPixelScale;
            estimate+=(int64_t)(pixels*(movie?28.:([a[@"count"]intValue]<=1?6.:16.)));
        }
        if(estimate+reservation>(int64_t)(NSProcessInfo.processInfo.physicalMemory/4)){
            done(marsError(@"The requested capture surfaces exceed the memory budget. Reduce the number of sources."));return;
        }
        reservation+=estimate;
        Dict j=startJob(movie?@"record":@"capture");Str jid=j[@"id"];
        NSMutableArray *active=[NSMutableArray array];recorders[jid]=active;
        NSMutableDictionary *bySource=[NSMutableDictionary dictionary];
        NSInteger remaining=movie||[a[@"preview"]isEqual:@NO]?0:6;
        if(movie)done(j);
        for(Str k in keys){
            MarsStream *s=[MarsStream new];[active addObject:s];s.source=k;s.movie=movie;
            s.previewCount=MIN(remaining,MAX(1,[a[@"count"]intValue]));
            remaining-=s.previewCount;
            s.result=^(Dict output){mainq(^{
                bySource[k]=output;
                if(bySource.count!=keys.count)return;
                [recorders removeObjectForKey:jid];reservation-=estimate;
                NSMutableArray *items=[NSMutableArray array],*errors=[NSMutableArray array];
                int dropped=0;
                for(Str source in keys){
                    Dict one=bySource[source];dropped+=[one[@"dropped"]intValue];
                    if(one[@"error"])[errors addObject:one[@"error"]];
                    if(movie){if(one[@"id"])[items addObject:one];}else [items addObjectsFromArray:arr(one[@"items"])];
                }
                NSMutableArray *previewItems=[NSMutableArray array];
                for(NSMutableDictionary *frame in items){
                    if(previewItems.count<6)[previewItems addObject:[frame copy]];
                    if(frame[@"thumbnail"])[frame removeObjectForKey:@"thumbnail"];
                }
                int desired=(int)keys.count*(movie?1:MAX(1,[a[@"count"]intValue]));
                NSMutableDictionary *out=[@{@"items":items,@"requested":@(desired),@"partial":@(items.count!=desired),@"errors":errors,@"dropped":@(dropped)}mutableCopy];
                if(!items.count)out[@"error"]=errors.firstObject?:@"No usable frames.";
                finish(j,[out copy]);
                if(items.count&&show(a)){
                    if(items.count==1)present(items.firstObject,movie,0);
                    else{front();emitUI(@{@"gallery":items});}
                }
                if(!movie)dispatch_async(work,^{
                    if(items.count&&![a[@"preview"]isEqual:@NO])[out addEntriesFromDictionary:sheet(previewItems,@"grid",0,YES)];
                    done(out);
                });
            });};
            [s begin:filters[k] args:a];
        }
    });
}

// Concurrent single screenshots of the same source share captures: at most one in flight plus one queued per source set.
// Every caller still gets a frame taken after its request arrived. Replies say shared:true when a frame served several callers.
static NSMutableSet *shotBusy;static NSMutableDictionary *shotNext;
static void runShared(Str key,Dict a,NSArray *waiters){
    [shotBusy addObject:key];
    captureCore(a,NO,^(Dict out){
        mainq(^{
            for(Reply w in waiters){
                NSMutableDictionary *m=[out mutableCopy];m[@"shared"]=@(waiters.count>1);m[@"shared_with"]=@(waiters.count);w(m);
            }
            [shotBusy removeObject:key];
            NSArray *next=shotNext[key];
            if(next.count){[shotNext removeObjectForKey:key];runShared(key,a,next);}
        });
    });
}
static void captureRaw(Dict a,BOOL movie,Reply done){
    if(a[@"urls"]){captureBatch(a,movie,done);return;}
    if(!a[@"url"]&&(a[@"cookies"]||a[@"wait_for"]||a[@"wait_timeout_ms"]||a[@"full_page"])){done(marsError(@"Web options require url or urls."));return;}
    if(a[@"url"]){captureWeb(a,movie,done);return;}
    if(movie||[a[@"count"]intValue]>1){captureCore(a,movie,done);return;}
    if(!shotBusy){shotBusy=[NSMutableSet set];shotNext=[NSMutableDictionary dictionary];}
    Str key=[NSString stringWithFormat:@"%d|%d|%@|%@",show(a),[a[@"preview"]isEqual:@NO],str(a[@"source"]),[arr(a[@"sources"])componentsJoinedByString:@","]];
    if([shotBusy containsObject:key]){
        NSMutableArray *q=shotNext[key]?:[NSMutableArray array];[q addObject:[done copy]];shotNext[key]=q;return;
    }
    runShared(key,a,@[[done copy]]);
}

#include "Difference.inc"
static void capture(Dict a,BOOL movie,Reply done){
    if(!a[@"compare_to"]){captureRaw(a,movie,done);return;}
    if(movie || (a[@"count"] && [a[@"count"]doubleValue]!=1) || arr(a[@"sources"]).count>1){
        done(marsError(@"compare_to requires a single screenshot of one source."));return;
    }
    dispatch_async(work,^{
        Dict previous=media(str(a[@"compare_to"]));
        if(![previous[@"kind"]isEqual:@"image"]){
            done(marsError(@"compare_to requires an existing Mars image ID."));return;
        }
        NSMutableDictionary *raw=[a mutableCopy];
        raw[@"preview"]=@NO;raw[@"show"]=@NO;
        // Diff is per caller. Only the current screenshot can be shared.
        mainq(^{
            captureRaw(raw,NO,^(Dict result){
                if(result[@"error"]){done(result);return;}
                Dict current=arr(result[@"items"]).firstObject;
                compareImages(previous,current,![a[@"preview"]isEqual:@NO],^(Dict review){
                    NSMutableDictionary *out=[result mutableCopy];
                    for(Str key in @[@"diff",@"_images",@"error"])if(review[key])out[key]=review[key];
                    if(show(a) && review[@"diff"]){
                        mainq(^{
                            [player pause];layer.hidden=YES;front();
                            emitUI(@{@"comparison":@{@"ids":review[@"ids"],@"items":review[@"items"],@"diff":review[@"diff"]}});
                        });
                    }
                    done(out);
                });
            });
        });
    });
}
