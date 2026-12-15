// Optional short WAV evidence. Clients without audio blocks use the timeline.
static Dict audioExcerpt(Dict m,Dict a){
    AVURLAsset *asset=[AVURLAsset URLAssetWithURL:file(m[@"path"]) options:nil];
    AVAssetTrack *track=[asset tracksWithMediaType:AVMediaTypeAudio].firstObject;
    if(!track)return marsError(@"There is no audio track.");
    AVAssetReader *reader=[[AVAssetReader alloc]initWithAsset:asset error:nil];
    double start=MAX(0,[a[@"time"]doubleValue]),duration=bounded([a[@"seconds"]doubleValue]?:3,.1,8);
    reader.timeRange=CMTimeRangeMake(CMTimeMakeWithSeconds(start,60000),CMTimeMakeWithSeconds(duration,60000));
    Dict format=@{AVFormatIDKey:@(kAudioFormatLinearPCM),AVLinearPCMIsFloatKey:@NO,AVLinearPCMBitDepthKey:@16,AVLinearPCMIsNonInterleaved:@NO,AVLinearPCMIsBigEndianKey:@NO};
    AVAssetReaderTrackOutput *out=[[AVAssetReaderTrackOutput alloc]initWithTrack:track outputSettings:format];
    if(![reader canAddOutput:out])return marsError(@"Cannot read the selected track.");
    [reader addOutput:out];
    if(![reader startReading])return marsError(reader.error.localizedDescription);
    NSMutableData *wav=[NSMutableData dataWithLength:44];uint16_t channels=0;uint32_t rate=0;
    CMSampleBufferRef b;
    while((b=[out copyNextSampleBuffer])){
        const AudioStreamBasicDescription *desc=CMAudioFormatDescriptionGetStreamBasicDescription(CMSampleBufferGetFormatDescription(b));
        CMBlockBufferRef bb=CMSampleBufferGetDataBuffer(b);size_t len=bb?CMBlockBufferGetDataLength(bb):0;
        if(!desc||!len||wav.length+len>2500000||desc->mChannelsPerFrame>2||
           (channels&&(channels!=desc->mChannelsPerFrame||rate!=(uint32_t)desc->mSampleRate))){
            CFRelease(b);return marsError(@"Try a shorter interval from a mono or stereo track.");
        }
        channels=desc->mChannelsPerFrame;rate=desc->mSampleRate;
        NSUInteger pos=wav.length;[wav increaseLengthBy:len];
        OSStatus rc=CMBlockBufferCopyDataBytes(bb,0,len,(char*)wav.mutableBytes+pos);CFRelease(b);
        if(rc)return marsError(@"Audio extraction failed.");
    }
    if(!rate||wav.length<=44||reader.status!=AVAssetReaderStatusCompleted)return marsError(@"No audio at that timestamp.");
    // macOS arm64 uses little-endian integers.
    char *p=wav.mutableBytes;uint32_t length=(uint32_t)wav.length-8,data=(uint32_t)wav.length-44,chunk=16;
    uint16_t pcm=1,bits=16,block=channels*2;uint32_t speed=block*rate;
    memcpy(p,"RIFF",4);memcpy(p+4,&length,4);memcpy(p+8,"WAVEfmt ",8);memcpy(p+16,&chunk,4);
    memcpy(p+20,&pcm,2);memcpy(p+22,&channels,2);memcpy(p+24,&rate,4);memcpy(p+28,&speed,4);
    memcpy(p+32,&block,2);memcpy(p+34,&bits,2);memcpy(p+36,"data",4);memcpy(p+40,&data,4);
    return @{@"time":@(start),@"seconds":@(data/(double)speed),@"_wav":[wav base64EncodedStringWithOptions:0]};
}
