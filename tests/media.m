// No screen, library grants or user files needed.
#import "../native/Mars.m"

static CGImageRef fixture(size_t width,BOOL changed){
    CGContextRef c=canvas(width,4);
    assert(c);
    uint32_t *pixels=CGBitmapContextGetData(c);
    for(size_t i=0;i<width*4;i++)pixels[i]=0xff101010;
    if(changed)pixels[width+2]=0xffe01010;
    CGImageRef result=CGBitmapContextCreateImage(c);
    CGContextRelease(c);
    return result;
}

int main(int argc,const char **argv){
    @autoreleasepool{
        assert(argc==2);
        root=@(argv[1]);
        AVMutableComposition *silent=[AVMutableComposition composition];
        [silent addMutableTrackWithMediaType:AVMediaTypeVideo preferredTrackID:kCMPersistentTrackID_Invalid];
        for(int i=0;i<100;i++)assert(!speechReader(silent));
        NSURL *wav=file([root stringByAppendingPathComponent:@"speech.wav"]);
        @autoreleasepool{
            AVAudioFormat *format=[[AVAudioFormat alloc]initStandardFormatWithSampleRate:48000 channels:2];
            NSMutableDictionary *settings=[format.settings mutableCopy];
            settings[AVLinearPCMIsNonInterleaved]=@NO;
            AVAudioFile *audio=[[AVAudioFile alloc]initForWriting:wav settings:settings error:nil];
            AVAudioPCMBuffer *buffer=[[AVAudioPCMBuffer alloc]initWithPCMFormat:format frameCapacity:4800];
            buffer.frameLength=4800;
            for(int channel=0;channel<2;channel++)memset(buffer.floatChannelData[channel],0,4800*sizeof(float));
            assert([audio writeFromBuffer:buffer error:nil]);
        }
        AVAssetReader *reader=speechReader([AVURLAsset URLAssetWithURL:wav options:nil]);
        CMSampleBufferRef sample=[reader.outputs.firstObject copyNextSampleBuffer];
        assert(sample&&CMSampleBufferGetNumSamples(sample)>0);
        CFRelease(sample);
        [reader cancelReading];
        CGImageRef a=fixture(5,NO),b=fixture(5,YES),wide=fixture(6,NO);
        Dict same=difference(a,a,@"prev",YES);
        assert([same[@"diff"][@"changed"]isEqual:@NO] && !same[@"_images"]);
        Dict changed=difference(a,b,@"prev",YES);
        Dict rect=@{@"x":@2,@"y":@1,@"width":@1,@"height":@1};
        assert([changed[@"diff"][@"bounds"]isEqual:rect]);
        assert([changed[@"diff"][@"pixels"]intValue]==1);
        assert([changed[@"_images"][0] length]>0);
        assert(!difference(a,b,@"prev",NO)[@"_images"]);
        Dict resized=difference(a,wide,@"prev",YES);
        assert([resized[@"diff"][@"resized"]boolValue]);
        assert([resized[@"diff"][@"pixels"]intValue]==24);
        assert(difference(NULL,b,@"prev",YES)[@"error"]);
        assert([requiredCaps(@"capture",@{})count]==1);
        NSArray *caps=requiredCaps(@"capture",@{@"compare_to":@"prev"});
        assert([caps containsObject:@"media_library"] && [caps containsObject:@"image_compose"]);
        for(Str op in @[@"capture",@"record"])assert([requiredCaps(op,@{@"url":@"https://example.com"})isEqual:@[@"web_capture"]]);
        assert([requiredCaps(@"record",@{})isEqual:@[@"screen_recording"]]);
        __block BOOL rejected=NO;
        capture(@{@"compare_to":@"prev",@"count":@2},NO,^(Dict r){rejected=r[@"error"]!=nil;});
        assert(rejected);

        assert(!sqlite3_open(":memory:",&db));
        assert(!sqlite3_exec(db,"CREATE TABLE media(id TEXT PRIMARY KEY, name TEXT, path TEXT, kind TEXT, created REAL, bytes INTEGER)",NULL,NULL,NULL));
        Dict first=saveImage(a,@"before.webp"),second=saveImage(b,@"after.webp");
        assert(media(first[@"id"]) && media(second[@"id"]));
        dispatch_semaphore_t finished=dispatch_semaphore_create(0);
        compareImages(first,second,NO,^(Dict out){
            assert([out[@"diff"][@"bounds"]isEqual:rect]);
            assert([out[@"items"][0][@"id"]isEqual:first[@"id"]]);
            assert([out[@"items"][1][@"id"]isEqual:second[@"id"]]);
            assert([out[@"items"][0][@"width"]intValue]==5);
            assert([out[@"items"][1][@"height"]intValue]==4);
            assert(!out[@"_images"]);
            dispatch_semaphore_signal(finished);
        });
        assert(!dispatch_semaphore_wait(finished,dispatch_time(DISPATCH_TIME_NOW,5*NSEC_PER_SEC)));
        // Delete: a real file goes to the Trash, a missing file only loses its row, and nothing outside the library is touched.
        Dict junk=saveImage(a,@"junk.webp"),lost=saveImage(a,@"lost.webp");
        NSURL *where=nil;
        assert(!trashMedia(junk,&where) && where && ![fm() fileExistsAtPath:junk[@"path"]]);
        assert([fm() removeItemAtURL:where error:nil]);
        assert([fm() removeItemAtPath:lost[@"path"] error:nil]);
        Str outside=join(NSTemporaryDirectory(),[uuid() stringByAppendingString:@".webp"]);
        assert([@"keep" writeToFile:outside atomically:YES encoding:NSUTF8StringEncoding error:nil]);
        Str insert=[NSString stringWithFormat:@"INSERT INTO media VALUES('outside','outside.webp','%@','image',1,4)",outside];
        assert(!sqlite3_exec(db,insert.UTF8String,NULL,NULL,NULL));
        Dict gone=deleteMedia(@[lost[@"id"],@"outside",@7]);
        assert([gone[@"deleted"]isEqual:@[lost[@"id"]]] && [gone[@"failed"]isEqual:@1]);
        assert([fm() removeItemAtPath:outside error:nil]);
        // A listing hides the row whose file is gone; a lookup by ID still finds it and says why.
        assert(queryMedia(@{}).count==2 && queryMedia(@{@"id":@"outside"}).count==1 && media(first[@"id"]) && media(second[@"id"]));
        assert([queryMedia(@{@"limit":@1,@"offset":@1}).firstObject[@"id"]isEqual:first[@"id"]]);
        assert([unavailable(@"outside")[@"code"]isEqual:@"MARS_MEDIA_MISSING"]);
        assert([unavailable(@"never")[@"code"]isEqual:@"MARS_MEDIA_NOT_FOUND"] && [unavailable(nil)[@"code"]isEqual:@"MARS_MEDIA_NOT_FOUND"]);
        // Names stay plain, take a number when used, and old coded names are cleaned up.
        assert([first[@"name"]isEqual:@"before.webp"] && [[first[@"path"]lastPathComponent]isEqual:@"before.webp"]);
        Dict twin=saveImage(a,@"before.webp");
        assert([twin[@"name"]isEqual:@"before 2.webp"] && media(twin[@"id"]));
        Str one=outputPath(@"Same.mp4"),next=outputPath(@"same.mp4");
        assert([one.lastPathComponent isEqual:@"Same.mp4"] && [next.lastPathComponent isEqual:@"same 2.mp4"]);
        assert([outputPath(@".hidden.mp4").lastPathComponent isEqual:@"hidden.mp4"]);
        Str day=[first[@"path"]stringByDeletingLastPathComponent];
        for(NSArray *r in @[@[@"old1",@"5c094c37-1-Clip.mp4",@"Clip.mp4"],@[@"old2",@"8e43a39c-3-Clip.mp4",@"Clip.mp4"],@[@"mine",@"5c094c37-1-kept.mp4",@"5c094c37-1-kept.mp4"]]){
            Str p=join(day,r[1]);assert([r[0] writeToFile:p atomically:YES encoding:NSUTF8StringEncoding error:nil]);
            Str row=[NSString stringWithFormat:@"INSERT INTO media VALUES('%@','%@','%@','video',%d,4)",r[0],r[2],p,[r[0]isEqual:@"old2"]?2:1];
            assert(!sqlite3_exec(db,row.UTF8String,NULL,NULL,NULL));
        }
        tidyNames();tidyNames();
        for(NSArray *r in @[@[@"old1",@"Clip.mp4"],@[@"old2",@"Clip 2.mp4"],@[@"mine",@"5c094c37-1-kept.mp4"]]){
            Dict m=media(r[0]);
            assert([m[@"name"]isEqual:r[1]] && [[m[@"path"]lastPathComponent]isEqual:r[1]]);
            assert([[NSString stringWithContentsOfFile:m[@"path"] encoding:NSUTF8StringEncoding error:nil]isEqual:r[0]]);
        }
        // Rename: many at once, one name for a burst, hostile names, case changes and partial failure.
        Dict named=renameMedia(@[@"old1",@"old2"],@[@"Raycast  launch\nteaser.mp4",@"../../etc/pass:wd"]);
        assert([named[@"items"][0][@"name"]isEqual:@"Raycast launch teaser.mp4"]);
        assert([named[@"items"][1][@"name"]isEqual:@"-..-etc-pass-wd.mp4"]);
        assert([[named[@"items"][1][@"path"]stringByDeletingLastPathComponent]isEqual:day]);
        assert([renameMedia(@[@"old1"],@[@"raycast Launch teaser"])[@"items"][0][@"name"]isEqual:@"raycast Launch teaser.mp4"]);
        assert([renameMedia(@[@"old1"],@[@"raycast Launch teaser"])[@"items"][0][@"name"]isEqual:@"raycast Launch teaser.mp4"]);
        named=renameMedia(@[@"old1",@"old2",@"none"],@[@"Version 1.2"]);
        assert([named[@"items"][0][@"name"]isEqual:@"Version 1.2.mp4"] && [named[@"items"][1][@"name"]isEqual:@"Version 1.2 2.mp4"]);
        assert(arr(named[@"errors"]).count==1 && [named[@"errors"][0][@"id"]isEqual:@"none"]);
        assert(renameMedia(@[@"old1"],@[@" . "])[@"error"] && renameMedia(@[@"old1",@"old2",@"mine"],@[@"a",@"b"])[@"error"]);
        assert([[NSString stringWithContentsOfFile:media(@"old1")[@"path"] encoding:NSUTF8StringEncoding error:nil]isEqual:@"old1"]);
        assert([requiredCaps(@"rename",@{})isEqual:@[@"media_library"]]);
        NSMutableArray *ten=[NSMutableArray array],*titles=[NSMutableArray array];
        for(int i=0;i<10;i++){[ten addObject:saveImage(a,@"burst.webp")[@"id"]];[titles addObject:[NSString stringWithFormat:@"Scene %d",i]];}
        double began=CACurrentMediaTime();
        assert(arr(renameMedia(ten,titles)[@"items"]).count==10);
        printf("Renamed 10 files in %.2f ms.\n",(CACurrentMediaTime()-began)*1000);
        NSArray *version=fileVersion(first[@"path"]);
        remember(evidenceCache(),version,changed,512);
        assert([evidenceCache() objectForKey:version]);
        NSData *other=[NSData dataWithContentsOfFile:second[@"path"]];
        assert([other writeToFile:first[@"path"] atomically:YES]);
        assert(![evidenceCache() objectForKey:fileVersion(first[@"path"])]);
        // Import: undecodable movies are refused before copying, library files are used in place,
        // and the same outside file imports once.
        Str webm=join(NSTemporaryDirectory(),[uuid() stringByAppendingString:@".webm"]);
        assert([@"not a decodable movie" writeToFile:webm atomically:YES encoding:NSUTF8StringEncoding error:nil]);
        NSUInteger before=queryMedia(@{@"limit":@1000}).count;
        assert([importURL(file(webm))[@"code"]isEqual:@"MARS_UNSUPPORTED_CODEC"] && queryMedia(@{@"limit":@1000}).count==before);
        assert([importURL(file(second[@"path"]))[@"id"]isEqual:second[@"id"]] && queryMedia(@{@"limit":@1000}).count==before);
        Str still=join(NSTemporaryDirectory(),[uuid() stringByAppendingString:@".webp"]);
        assert([fm() copyItemAtPath:second[@"path"] toPath:still error:nil]);
        Dict once=importURL(file(still)),twice=importURL(file(still));
        assert(once[@"id"] && [once[@"id"]isEqual:twice[@"id"]] && queryMedia(@{@"limit":@1000}).count==before+1);
        assert([requiredCaps(@"inspect",@{@"path":still})containsObject:@"files"]);
        for(Str p in @[webm,still])[fm() removeItemAtPath:p error:nil];
        CGImageRelease(a);CGImageRelease(b);CGImageRelease(wide);
        sqlite3_close(db);
        puts("Media comparisons, permissions, WebP round trip, cache invalidation, missing files and headless import passed.");
    }
}
