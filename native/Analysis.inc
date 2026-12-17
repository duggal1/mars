// No frame array. A scan retains two small luma planes and the strongest
// change per second. Exact frames and crop results have a short, bounded cache.
static NSMutableSet *cancelled;
static BOOL stopped(Str key){@synchronized(cancelled){return [cancelled containsObject:key];}}
static Str ocr(CGImageRef im){
    VNRecognizeTextRequest *r=[VNRecognizeTextRequest new];r.recognitionLevel=VNRequestTextRecognitionLevelFast;
    VNImageRequestHandler *handler=[[VNImageRequestHandler alloc]initWithCGImage:im options:@{}];
    if(![handler performRequests:@[r] error:nil])return @"";
    NSMutableArray *lines=[NSMutableArray array];
    for(VNRecognizedTextObservation *obs in r.results){
        VNRecognizedText *v=[obs topCandidates:1].firstObject;
        if(v.string.length)[lines addObject:v.string];if(lines.count>=12)break;
    }
    Str s=[lines componentsJoinedByString:@" "];return [s substringToIndex:MIN(s.length,480)];
}
static Dict audioPass(AVAsset *asset,Str key){
    AVAssetTrack *track=[asset tracksWithMediaType:AVMediaTypeAudio].firstObject;
    if(!track)return @{@"available":@NO};
    AVAssetReader *r=[[AVAssetReader alloc]initWithAsset:asset error:nil];
    AVAssetReaderTrackOutput *out=[[AVAssetReaderTrackOutput alloc]initWithTrack:track outputSettings:@{AVFormatIDKey:@(kAudioFormatLinearPCM),AVLinearPCMIsFloatKey:@YES,AVLinearPCMBitDepthKey:@32,AVLinearPCMIsNonInterleaved:@NO,AVLinearPCMIsBigEndianKey:@NO}];
    if(![r canAddOutput:out])return marsError(@"Cannot read audio track.");
    [r addOutput:out];if(![r startReading])return marsError(r.error.localizedDescription);
    NSMutableArray *peaks=[NSMutableArray array],*levels=[NSMutableArray array];
    double last=-1,prev=0,seconds=0,top=0,span=0;
    CMSampleBufferRef b;
    while(!stopped(key)&&(b=[out copyNextSampleBuffer])){
        @autoreleasepool{
            CMBlockBufferRef bb=CMSampleBufferGetDataBuffer(b);
            size_t n=bb?CMBlockBufferGetDataLength(bb):0;
            double t=CMTimeGetSeconds(CMSampleBufferGetPresentationTimeStamp(b)),dt=CMTimeGetSeconds(CMSampleBufferGetDuration(b));
            if(n&&n<16000000&&isfinite(t)){
                NSMutableData *data=[NSMutableData dataWithLength:n];
                if(CMBlockBufferCopyDataBytes(bb,0,n,data.mutableBytes)==0){
                    double energy=mars_rms(data.bytes,n/4);
                    if(isfinite(energy)){
                        if(energy>MAX(.028,prev*2.25)&&t-last>.1&&peaks.count<12000){
                            [peaks addObject:@{@"t":@(t),@"rms":@(energy)}];last=t;
                        }
                        prev=.7*prev+.3*energy;top=MAX(top,energy);
                        if(t>=span){[levels addObject:@(top)];top=0;span=t+.1;}
                    }
                }
                if(dt>0&&isfinite(dt))seconds+=dt;
            }
            CFRelease(b);
        }
    }
    return @{@"available":@YES,@"complete":@(r.status==AVAssetReaderStatusCompleted),@"seconds":@(seconds),@"levels":levels,@"onsets":peaks};
}
static Dict indexMedia(Dict m,Str key){
    AVURLAsset *asset=[AVURLAsset URLAssetWithURL:file(m[@"path"]) options:nil];
    AVAssetTrack *track=[asset tracksWithMediaType:AVMediaTypeVideo].firstObject;
    NSMutableArray *moments=[NSMutableArray array];
    int frames=0;double last=0;BOOL complete=NO;
    if(!track&&[m[@"kind"]isEqual:@"video"])
        return marsFail(@"MARS_UNSUPPORTED_CODEC",@"This video has no track macOS can decode. Convert it to H.264 MP4, for example ffmpeg -i in.webm -c:v libx264 -pix_fmt yuv420p -c:a aac out.mp4, and inspect that path.",NO,@"convert_media");
    if(track){
        AVAssetReader *reader=[[AVAssetReader alloc]initWithAsset:asset error:nil];
        AVAssetReaderTrackOutput *out=[[AVAssetReaderTrackOutput alloc]initWithTrack:track outputSettings:@{(id)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange)}];
        out.alwaysCopiesSampleData=NO;
        if(![reader canAddOutput:out])return marsError(@"Unsupported video format.");
        [reader addOutput:out];if(![reader startReading])return marsError(reader.error.localizedDescription);
        uint8_t prev[160*90]={0},now[160*90];
        int bucket=-1;double best=-1;
        CMSampleBufferRef b;
        while(!stopped(key)&&(b=[out copyNextSampleBuffer])){
            @autoreleasepool{
                CVPixelBufferRef pb=CMSampleBufferGetImageBuffer(b);
                double t=CMTimeGetSeconds(CMSampleBufferGetPresentationTimeStamp(b));
                if(pb&&isfinite(t)&&CVPixelBufferGetPlaneCount(pb)&&CVPixelBufferLockBaseAddress(pb,kCVPixelBufferLock_ReadOnly)==0){
                    size_t h=CVPixelBufferGetHeightOfPlane(pb,0),w=CVPixelBufferGetWidthOfPlane(pb,0),stride=CVPixelBufferGetBytesPerRowOfPlane(pb,0);
                    uint8_t *base=CVPixelBufferGetBaseAddressOfPlane(pb,0);
                    for(int y=0;y<90;y++)for(int x=0;x<160;x++)now[y*160+x]=base[(y*h/90)*stride+(x*w/160)];
                    CVPixelBufferUnlockBaseAddress(pb,kCVPixelBufferLock_ReadOnly);
                    MarsDelta d=mars_delta(now,prev,160,90);memcpy(prev,now,sizeof(prev));
                    double score=frames?d.mean+.45*d.peak:0;double prior=last;last=t;frames++;
                    if(bucket!=(int)floor(t)||score>best){
                        Dict item=@{@"t":@(t),@"score":@(score),@"previous":@(prior),@"tile_x":@(d.x),@"tile_y":@(d.y)};
                        if(bucket==(int)floor(t)&&moments.count)[moments removeLastObject];
                        [moments addObject:item];bucket=(int)floor(t);best=score;
                    }
                }
                CFRelease(b);
            }
        }
        complete=reader.status==AVAssetReaderStatusCompleted;
        if(!frames&&!stopped(key))return marsError(@"The video could not be decoded.");
    }
    if(stopped(key))return marsError(@"Analysis cancelled.");
    Dict audio=audioPass(asset,key);
    NSMutableArray *words=[NSMutableArray array];
    NSArray *strong=[moments sortedArrayUsingDescriptors:@[[NSSortDescriptor sortDescriptorWithKey:@"score" ascending:NO]]];
    for(int i=0;i<MIN(16,strong.count)&&!stopped(key);i++){@autoreleasepool{
        double time=[strong[i][@"t"]doubleValue],actual=0;
        CGImageRef im=readFrame(m,time,&actual,1600);if(im){
            Str text=ocr(im);if(text.length)[words addObject:@{@"t":@(actual),@"text":text}];CGImageRelease(im);
        }
    }}
    if(stopped(key))return marsError(@"Analysis cancelled.");
    Dict result=@{@"frames":@(frames),@"last_frame":@(last),@"video_complete":@(complete),@"events":moments,@"ocr":words,@"audio":audio,
      @"method":@"160 x 90 luma samples on decoded frames. Peak change per second. Energy onsets are candidates, not verified beats."};
    if(![json(result) writeToFile:join(cache,m[@"id"]) atomically:YES])return marsError(@"Cannot save analysis cache.");
    return @{@"asset":m[@"id"],@"frames":@(frames),@"video_complete":@(complete),@"audio_seconds":audio[@"seconds"]?:@0,@"events":@(moments.count)};
}
static NSArray *page(NSArray *values,NSUInteger offset,NSUInteger count){
    offset=MIN(values.count,offset);return [values subarrayWithRange:NSMakeRange(offset,MIN(count,values.count-offset))];
}
// Keep exact reads as the fast path. Some media has gaps or a final timestamp
// equal to the duration; return a nearby decoded frame only with its actual time.
static CGImageRef inspectionFrame(Dict m,double time,double *actual){
    CGImageRef im=readFrame(m,time,actual,0);
    if(im||![m[@"kind"]isEqual:@"video"]||!allowedFile(m[@"path"]))return im;
    AVURLAsset *asset=[AVURLAsset URLAssetWithURL:file(m[@"path"]) options:nil];
    double duration=CMTimeGetSeconds(asset.duration);
    if(!isfinite(duration)||duration<=0||time>duration+.001)return NULL;
    AVAssetImageGenerator *g=[AVAssetImageGenerator assetImageGeneratorWithAsset:asset];
    g.appliesPreferredTrackTransform=YES;
    g.requestedTimeToleranceBefore=CMTimeMakeWithSeconds(.1,60000);
    g.requestedTimeToleranceAfter=CMTimeMakeWithSeconds(.1,60000);
    CMTime out=kCMTimeInvalid;
    im=[g copyCGImageAtTime:CMTimeMakeWithSeconds(MIN(time,MAX(0,duration-1./60000)),60000) actualTime:&out error:nil];
    if(im){
        double t=CMTimeGetSeconds(out);
        if(!isfinite(t)||fabs(t-time)>.101){CGImageRelease(im);return NULL;}
        *actual=t;
    }
    return im;
}
static Dict readEvidence(Dict m,Dict a){
    Str mode=str(a[@"mode"]).length?a[@"mode"]:@"frame";
    if([mode isEqual:@"audio"])return audioExcerpt(m,a);
    if([mode isEqual:@"timeline"]||[mode isEqual:@"overview"]||[mode isEqual:@"change"]){
        Dict ix=parse([NSData dataWithContentsOfFile:join(cache,m[@"id"])]);
        if(![ix isKindOfClass:NSDictionary.class])return marsFail(@"MARS_INDEX_REQUIRED",@"Run inspect with mode index and wait for its job to finish first.",NO,@"index_media");
        NSArray *all=arr(ix[@"events"]);
        if([mode isEqual:@"change"]){
            Dict peak=[all sortedArrayUsingDescriptors:@[[NSSortDescriptor sortDescriptorWithKey:@"score" ascending:NO]]].firstObject;
            if([peak[@"score"]doubleValue]<=0)return marsError(@"No visual change detected in the index.");
            NSMutableArray *evidence=[NSMutableArray array],*times=[NSMutableArray array];
            for(Str field in @[@"previous",@"t"]){
                double actual=0;
                CGImageRef frame=readFrame(m,[peak[field]doubleValue],&actual,0);
                if(!frame)return marsError(@"Cannot extract both source frames.");
                NSData *data=jpeg(frame,1600);CGImageRelease(frame);
                if(!data)return marsError(@"Preview encode failed.");
                [evidence addObject:[data base64EncodedStringWithOptions:0]];[times addObject:@(actual)];
            }
            return @{@"times":times,@"peak":peak,@"_images":evidence};
        }
        if([mode isEqual:@"timeline"]){
            NSMutableDictionary *out=[ix mutableCopy];int start=MAX(0,[a[@"offset"]intValue]),size=bounded([a[@"limit"]intValue]?:60,1,250);
            out[@"events"]=page(all,start,size);out[@"event_count"]=@(all.count);
            NSMutableDictionary *audio=[ix[@"audio"]mutableCopy];
            for(Str name in @[@"onsets",@"levels"]){
                NSArray *v=arr(audio[name]);audio[[name stringByAppendingString:@"_count"]]=@(v.count);audio[name]=page(v,start,size);
            }
            out[@"audio"]=audio;return out;
        }
        if(!all.count)return marsError(@"No video frames available.");
        int n=MIN((int)all.count,(int)bounded([a[@"limit"]intValue]?:12,1,20));
        int cols=MIN(4,n),rows=(n+cols-1)/cols;CGContextRef c=canvas(cols*420,rows*240);
        if(!c)return marsFail(@"MARS_PREVIEW_FAILED",@"Could not allocate the overview image. Try a smaller limit.",YES,@"retry");
        NSMutableArray *times=[NSMutableArray array];
        for(int i=0;i<n;i++){@autoreleasepool{
            NSArray *bin=page(all,i*all.count/n,(i+1)*all.count/n-i*all.count/n);
            Dict peak=[bin sortedArrayUsingDescriptors:@[[NSSortDescriptor sortDescriptorWithKey:@"score" ascending:NO]]].firstObject;
            double t=[peak[@"t"]doubleValue],actual=0;
            CGImageRef im=readFrame(m,t,&actual,420);
            if(!im){[times addObject:NSNull.null];continue;}
            double w=CGImageGetWidth(im),h=CGImageGetHeight(im),s=MIN(1,MIN(416./w,236./h));
            CGContextDrawImage(c,CGRectMake(i%cols*420+(420-w*s)/2,(rows-i/cols-1)*240+(240-h*s)/2,w*s,h*s),im);
            [times addObject:@(actual)];CGImageRelease(im);
        }}
        if(![times filteredArrayUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(id item,NSDictionary *bindings){return item!=NSNull.null;}]].count){CGContextRelease(c);return marsError(@"No overview frames could be decoded.");}
        CGImageRef im=CGBitmapContextCreateImage(c);CGContextRelease(c);
        NSData *d=im?jpeg(im,1800):nil;if(im)CGImageRelease(im);
        if(!d.length)return marsFail(@"MARS_PREVIEW_FAILED",@"Could not encode the overview image.",YES,@"retry");
        return @{@"times_by_row":times,@"columns":@(cols),@"_images":@[[d base64EncodedStringWithOptions:0]]};
    }
    if(![mode isEqual:@"frame"])return marsFail(@"MARS_INVALID_ARGUMENT",@"Unknown inspect mode.",NO,@"none");
    double requested=[a[@"time"]doubleValue];
    if(!isfinite(requested)||requested<0||requested>(double)INT64_MAX/120000)
        return marsFail(@"MARS_INVALID_ARGUMENT",@"Time must be a finite, nonnegative timestamp in seconds.",NO,@"none");
    BOOL cropped=a[@"width"]||a[@"height"]||a[@"x"]||a[@"y"];
    double x=[a[@"x"]doubleValue],y=[a[@"y"]doubleValue],w=[a[@"width"]doubleValue],h=[a[@"height"]doubleValue];
    if(cropped&&(!a[@"width"]||!a[@"height"]||!isfinite(x)||!isfinite(y)||!isfinite(w)||!isfinite(h)||x<0||y<0||w<=0||h<=0||floor(x)!=x||floor(y)!=y||floor(w)!=w||floor(h)!=h))
        return marsFail(@"MARS_INVALID_ARGUMENT",@"Crop requires positive integer width and height and nonnegative integer coordinates.",NO,@"none");
    NSArray *key=nil;
    if([mode isEqual:@"frame"] && [m[@"kind"]isEqual:@"video"] && allowedFile(m[@"path"])){
        NSArray *version=fileVersion(m[@"path"]);
        if(version){
            key=@[version,a[@"time"]?:@0,a[@"x"]?:@0,a[@"y"]?:@0,
                  a[@"width"]?:NSNull.null,a[@"height"]?:NSNull.null];
            Dict cached=[evidenceCache() objectForKey:key];
            if(cached)return cached;
        }
    }
    double actual=0;CGImageRef im=inspectionFrame(m,requested,&actual);
    if(!im)return marsFail(@"MARS_FRAME_UNAVAILABLE",@"No decodable frame at this timestamp. Check the media and timestamp.",NO,@"none");
    if(cropped){
        CGRect crop=CGRectMake(x,y,w,h);
        if(CGRectIsEmpty(crop)||!CGRectContainsRect(CGRectMake(0,0,CGImageGetWidth(im),CGImageGetHeight(im)),crop)){CGImageRelease(im);return marsError(@"Crop exceeds native pixels.");}
        CGImageRef part=CGImageCreateWithImageInRect(im,crop);CGImageRelease(im);im=part;
    }
    if(!im)return marsError(@"Unable to decode region.");
    NSData *preview=jpeg(im,1800);
    if(!preview.length){CGImageRelease(im);return marsFail(@"MARS_PREVIEW_FAILED",@"Could not encode the frame preview.",YES,@"retry");}
    Dict result=@{@"time":@(actual),@"requested_time":@(requested),@"width":@(CGImageGetWidth(im)),@"height":@(CGImageGetHeight(im)),@"text":ocr(im),@"_images":@[[preview base64EncodedStringWithOptions:0]]};
    CGImageRelease(im);
    if(key && preview.length)remember(evidenceCache(),key,result,2*([result[@"_images"][0] length]+[result[@"text"] length]));
    return result;
}
static NSMutableDictionary *speechTasks;
// A URL request opens an audio mix asynchronously and can abort the process
// on silent recordings. Decode one track ourselves and send only PCM to Speech.
static AVAssetReader *speechReader(AVAsset *asset){
    AVAssetTrack *track=[asset tracksWithMediaType:AVMediaTypeAudio].firstObject;
    if(!track)return nil;
    AVAssetReader *reader=[[AVAssetReader alloc]initWithAsset:asset error:nil];
    AVAssetReaderTrackOutput *output=[[AVAssetReaderTrackOutput alloc]initWithTrack:track outputSettings:@{
        AVFormatIDKey:@(kAudioFormatLinearPCM),AVLinearPCMBitDepthKey:@16,
        AVLinearPCMIsFloatKey:@NO,AVLinearPCMIsBigEndianKey:@NO,AVLinearPCMIsNonInterleaved:@NO}];
    if(![reader canAddOutput:output])return nil;
    [reader addOutput:output];
    return [reader startReading]?reader:nil;
}
static void finishSpeech(Dict j,Dict result){
    Str key=j[@"id"];
    if(!speechTasks[key])return;
    id task=speechTasks[key];
    [speechTasks removeObjectForKey:key];
    if(result[@"error"]&&task!=NSNull.null)[task cancel];
    finish(j,result);
}
static void transcribe(Dict m,Dict j){
    Str key=j[@"id"];
    // One transcription at a time; later requests wait their turn instead of failing.
    if(speechTasks.count){later(.5,^{transcribe(m,j);});return;}
    speechTasks[key]=NSNull.null;
    dispatch_async(scans,^{@autoreleasepool{
        AVAssetReader *reader=speechReader([AVURLAsset URLAssetWithURL:file(m[@"path"]) options:nil]);
        mainq(^{
            if(!speechTasks[key])return;
            if(!reader){finishSpeech(j,marsError(@"No readable audio track. Record with system_audio enabled or select an audio file."));return;}
            [SFSpeechRecognizer requestAuthorization:^(SFSpeechRecognizerAuthorizationStatus status){mainq(^{
                if(!speechTasks[key])return;
                SFSpeechRecognizer *r=[[SFSpeechRecognizer alloc]initWithLocale:NSLocale.currentLocale];
                if(status!=SFSpeechRecognizerAuthorizationStatusAuthorized||!r.supportsOnDeviceRecognition){
                    finishSpeech(j,marsError(@"On-device speech is unavailable for this locale or permission was denied."));return;
                }
                SFSpeechAudioBufferRecognitionRequest *req=[SFSpeechAudioBufferRecognitionRequest new];
                req.requiresOnDeviceRecognition=YES;req.shouldReportPartialResults=NO;
                SFSpeechRecognitionTask *task=[r recognitionTaskWithRequest:req resultHandler:^(SFSpeechRecognitionResult *res,NSError *e){
                    if(!e&&!res.isFinal)return;
                    mainq(^{
                        NSMutableArray *spans=[NSMutableArray array];
                        for(SFTranscriptionSegment *seg in res.bestTranscription.segments)[spans addObject:@{@"t":@(seg.timestamp),@"duration":@(seg.duration),@"word":seg.substring}];
                        finishSpeech(j,e?marsError(e.localizedDescription):@{@"asset":m[@"id"],@"speech":spans});
                    });
                }];
                if(!task){finishSpeech(j,marsError(@"Speech recognition could not start."));return;}
                speechTasks[key]=task;
                dispatch_async(scans,^{
                    AVAssetReaderOutput *output=reader.outputs.firstObject;
                    CMSampleBufferRef b;
                    BOOL sent=NO;
                    while(!stopped(key)&&task.state<=SFSpeechRecognitionTaskStateRunning&&(b=[output copyNextSampleBuffer])){
                        @autoreleasepool{
                            if(CMSampleBufferGetNumSamples(b)>0){[req appendAudioSampleBuffer:b];sent=YES;}
                            CFRelease(b);
                        }
                    }
                    if(!sent||reader.status==AVAssetReaderStatusFailed){
                        mainq(^{finishSpeech(j,marsError(@"Unable to decode speech audio."));});
                    }else{
                        [req endAudio];
                        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,60*NSEC_PER_SEC),dispatch_get_main_queue(),^{
                            finishSpeech(j,marsError(@"Speech recognition timed out after decoding."));
                        });
                    }
                });
            });}];
        });
    }});
}
