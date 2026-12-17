// One SQLite handle in serialized mode. Media is published before inserting its row.
static void libraryInit(void){
    root=join(NSHomeDirectory(),@"Movies/Mars");
    support=join(NSHomeDirectory(),@"Library/Application Support/Mars");
    cache=join(NSHomeDirectory(),@"Library/Caches/io.mars.media");
    for(Str p in @[root,support,cache])mkdirs(p);
    int rc=sqlite3_open_v2(join(support,@"Library.sqlite").fileSystemRepresentation,&db,SQLITE_OPEN_CREATE|SQLITE_OPEN_READWRITE|SQLITE_OPEN_FULLMUTEX,NULL);
    if(rc==SQLITE_OK){
        sqlite3_busy_timeout(db,2000);
        sqlite3_exec(db,"PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL; CREATE TABLE IF NOT EXISTS media(id TEXT PRIMARY KEY, name TEXT, path TEXT, kind TEXT, created REAL, bytes INTEGER); CREATE INDEX IF NOT EXISTS recent ON media(created DESC);",NULL,NULL,NULL);
    }
}
// Files keep plain names. A taken name gets a number, as in Finder. Paths handed out but not yet
// written are reserved, so parallel frames never pick the same one.
static NSMutableSet *reservedPaths(void){
    static NSMutableSet *s;static dispatch_once_t once;dispatch_once(&once,^{s=[NSMutableSet set];});return s;
}
static Str freePath(Str dir,Str name){
    while([name hasPrefix:@"."])name=[name substringFromIndex:1];
    if(!name.length)name=@"Untitled";
    Str base=name.stringByDeletingPathExtension,ext=name.pathExtension;
    @synchronized(reservedPaths()){
        for(int n=1;;n++){
            Str next=n==1?name:[NSString stringWithFormat:ext.length?@"%@ %d.%@":@"%@ %d",base,n,ext];
            Str path=join(dir,next);
            if([reservedPaths() containsObject:path.lowercaseString]||[fm() attributesOfItemAtPath:path error:nil])continue;
            [reservedPaths() addObject:path.lowercaseString];return path;
        }
    }
}
static void releasePath(Str path){@synchronized(reservedPaths()){[reservedPaths() removeObject:path.lowercaseString];}}
static Str clockName(void){
    NSDateFormatter *fmt=[NSDateFormatter new];fmt.locale=[NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
    fmt.dateFormat=@"HH.mm.ss";return [fmt stringFromDate:NSDate.date];
}
static Str outputPath(Str name){
    NSDateFormatter *fmt=[NSDateFormatter new];fmt.dateFormat=@"yyyy-MM-dd";
    Str dir=join(root,[fmt stringFromDate:NSDate.date]);mkdirs(dir);
    return freePath(dir,name.lastPathComponent);
}
static BOOL allowedFile(Str p){
    Str real=p.stringByResolvingSymlinksInPath;
    return [real hasPrefix:[root.stringByResolvingSymlinksInPath stringByAppendingString:@"/"]]&&
      [[[fm() attributesOfItemAtPath:real error:nil]fileType]isEqual:NSFileTypeRegular];
}
static Dict storeFile(Str path,Str kind){
    releasePath(path);
    Str name=path.lastPathComponent;
    if(!allowedFile(path))return marsError(@"Output is missing. Check the Movies folder and disk space.");
    Str key=uuid();double time=NSDate.date.timeIntervalSince1970;
    unsigned long long bytes=[[fm() attributesOfItemAtPath:path error:nil]fileSize];
    sqlite3_stmt *s=NULL;
    if(sqlite3_prepare_v2(db,"INSERT INTO media VALUES(?,?,?,?,?,?)",-1,&s,NULL)!=SQLITE_OK)return marsError(@"Cannot access the Mars index.");
    int i=1;for(Str v in @[key,name,path,kind])sqlite3_bind_text(s,i++,v.UTF8String,-1,SQLITE_TRANSIENT);
    sqlite3_bind_double(s,5,time);sqlite3_bind_int64(s,6,bytes);
    int rc=sqlite3_step(s);sqlite3_finalize(s);
    if(rc!=SQLITE_DONE)return marsError(@"File saved, but indexing failed. Check Movies/Mars.");
    return @{@"id":key,@"name":name,@"path":path,@"kind":kind,@"created":@(time),@"bytes":@(bytes)};
}
static NSArray *queryMedia(Dict a){
    NSMutableArray *items=[NSMutableArray array];
    sqlite3_stmt *s=NULL;
    if(sqlite3_prepare_v2(db,"SELECT * FROM media WHERE (?1='' OR id=?1) AND instr(lower(name),lower(?2))>0 AND (?3='' OR kind=?3) ORDER BY created DESC LIMIT ?4 OFFSET ?5",-1,&s,NULL)!=SQLITE_OK)return @[];
    sqlite3_bind_text(s,1,str(a[@"id"]).UTF8String,-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(s,2,str(a[@"query"]).UTF8String,-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(s,3,str(a[@"kind"]).UTF8String,-1,SQLITE_TRANSIENT);
    // A listing skips rows whose file was deleted from Movies/Mars, so callers never pick a dead ID.
    // Lookups by id still return the row, so deletion can drop it.
    BOOL byID=str(a[@"id"]).length>0;
    int limit=bounded([a[@"limit"] intValue]?:120,1,1000),offset=MAX(0,[a[@"offset"] intValue]),skipped=0;
    sqlite3_bind_int(s,4,byID?limit:-1);
    sqlite3_bind_int(s,5,byID?offset:0);
    while(items.count<limit&&sqlite3_step(s)==SQLITE_ROW){
        NSMutableDictionary *r=[NSMutableDictionary dictionary];int k=0;
        for(Str col in @[@"id",@"name",@"path",@"kind"]){const char *v=(const char *)sqlite3_column_text(s,k++);r[col]=@(v?:"");}
        if(!byID&&![fm() fileExistsAtPath:r[@"path"]])continue;
        if(!byID&&skipped<offset){skipped++;continue;}
        r[@"created"]=@(sqlite3_column_double(s,4));r[@"bytes"]=@(sqlite3_column_int64(s,5));[items addObject:r];
    }
    sqlite3_finalize(s);return items;
}
static Dict media(id key){
    if(!str(key).length)return nil;
    Dict m=queryMedia(@{@"id":key,@"limit":@1}).firstObject;
    return m&&allowedFile(m[@"path"])?m:nil;
}
static Dict marsFail(Str code,Str msg,BOOL retry,Str action);
// Why an ID did not resolve: never imported, or its file was deleted from Movies/Mars.
static Dict unavailable(id key){
    Dict row=str(key).length?queryMedia(@{@"id":key,@"limit":@1}).firstObject:nil;
    if(row)return marsFail(@"MARS_MEDIA_MISSING",[NSString stringWithFormat:@"The file for %@ was deleted from Movies/Mars. Pass path with the original file to import it again, or call library list for current IDs.",row[@"name"]],NO,@"reimport_media");
    return marsFail(@"MARS_MEDIA_NOT_FOUND",str(key).length?@"No library item has that ID. Call library list, or pass path with an absolute local file to import it.":@"Pass id from library list, or path with an absolute local media file.",NO,@"none");
}
static Dict mediaAtPath(Str p){
    Str real=p.stringByResolvingSymlinksInPath;if(!allowedFile(real))return nil;
    sqlite3_stmt *s=NULL;Str key=nil;
    if(sqlite3_prepare_v2(db,"SELECT id FROM media WHERE path IN (?1,?2) ORDER BY created DESC LIMIT 1",-1,&s,NULL)!=SQLITE_OK)return nil;
    sqlite3_bind_text(s,1,p.UTF8String,-1,SQLITE_TRANSIENT);sqlite3_bind_text(s,2,real.UTF8String,-1,SQLITE_TRANSIENT);
    if(sqlite3_step(s)==SQLITE_ROW){const char *v=(const char *)sqlite3_column_text(s,0);if(v)key=@(v);}
    sqlite3_finalize(s);return key?media(key):nil;
}
// Files go to the Trash, never straight off the disk. A row whose file is already gone is just dropped.
static Str trashMedia(Dict m,NSURL **where){
    Str path=m[@"path"];NSError *e=nil;
    if([fm() attributesOfItemAtPath:path error:nil]){
        if(!allowedFile(path))return @"This file is outside Movies/Mars.";
        if(![fm() trashItemAtURL:file(path) resultingItemURL:where error:&e])return e.localizedDescription?:@"Could not move the file to the Trash.";
    }
    sqlite3_stmt *s=NULL;
    if(sqlite3_prepare_v2(db,"DELETE FROM media WHERE id=?",-1,&s,NULL)!=SQLITE_OK)return @"Cannot access the Mars index.";
    sqlite3_bind_text(s,1,[m[@"id"]UTF8String],-1,SQLITE_TRANSIENT);
    int rc=sqlite3_step(s);sqlite3_finalize(s);
    if(rc!=SQLITE_DONE)return @"Could not update the Mars index.";
    if(cache)for(Str name in @[m[@"id"],[m[@"id"]stringByAppendingString:@".jpg"]])[fm() removeItemAtPath:join(cache,name) error:nil];
    return nil;
}
static Dict deleteMedia(NSArray *ids){
    NSMutableArray *deleted=[NSMutableArray array];Str problem=nil;int failed=0;
    for(id key in ids){@autoreleasepool{
        if(!str(key).length)continue;
        Dict m=queryMedia(@{@"id":key,@"limit":@1}).firstObject;
        Str issue=m?trashMedia(m,NULL):nil;
        if(issue){failed++;problem=issue;}else [deleted addObject:key];
    }}
    return @{@"deleted":deleted,@"failed":@(failed),@"problem":problem?:@""};
}
// Move a file and its row together. Returns nil when both moved.
static Str moveMedia(Str key,Str from,Str to){
    NSError *e=nil;
    // A change of capitals is the same file on a Mac disk, so it needs a plain rename.
    if([from.lowercaseString isEqual:to.lowercaseString]){
        if(rename(from.fileSystemRepresentation,to.fileSystemRepresentation))return @"Could not rename the file.";
    }else if(![fm() moveItemAtPath:from toPath:to error:&e])return e.localizedDescription?:@"Could not rename the file.";
    sqlite3_stmt *s=NULL;int rc=SQLITE_ERROR;
    if(sqlite3_prepare_v2(db,"UPDATE media SET name=?,path=? WHERE id=?",-1,&s,NULL)==SQLITE_OK){
        int i=1;for(Str v in @[to.lastPathComponent,to,key])sqlite3_bind_text(s,i++,v.UTF8String,-1,SQLITE_TRANSIENT);
        rc=sqlite3_step(s);
    }
    sqlite3_finalize(s);
    if(rc==SQLITE_DONE)return nil;
    rename(to.fileSystemRepresentation,from.fileSystemRepresentation);
    return @"Could not update the Mars index.";
}
// The file keeps its own extension. Slashes, colons and control characters never reach the disk.
static Str cleanName(Str name,Str ext){
    if([@[@"mp4",@"mov",@"webp",@"png",@"jpg",@"jpeg",@"wav",@"mp3",@"m4a"]containsObject:name.pathExtension.lowercaseString]||
       [name.pathExtension.lowercaseString isEqual:ext.lowercaseString])name=name.stringByDeletingPathExtension;
    name=[[name componentsSeparatedByCharactersInSet:[NSCharacterSet characterSetWithCharactersInString:@"/:\\"]]componentsJoinedByString:@"-"];
    NSMutableCharacterSet *gap=[NSCharacterSet.whitespaceAndNewlineCharacterSet mutableCopy];
    [gap formUnionWithCharacterSet:NSCharacterSet.controlCharacterSet];
    NSMutableArray *words=[NSMutableArray array];
    for(Str w in [name componentsSeparatedByCharactersInSet:gap])if(w.length)[words addObject:w];
    name=[words componentsJoinedByString:@" "];
    if(name.length>80)name=[name substringToIndex:[name rangeOfComposedCharacterSequenceAtIndex:80].location];
    name=[name stringByTrimmingCharactersInSet:[NSCharacterSet characterSetWithCharactersInString:@" ."]];
    return !name.length?nil:ext.length?[name stringByAppendingPathExtension:ext]:name;
}
// One name per ID, or one name for all of them, which is then numbered.
static Dict renameMedia(NSArray *ids,NSArray *names){
    if(!ids.count||!(names.count==ids.count||names.count==1))return marsError(@"Pass ids with one name each, or a single name for all of them.");
    NSMutableArray *items=[NSMutableArray array],*errors=[NSMutableArray array];
    @synchronized(reservedPaths()){
        for(NSUInteger i=0;i<ids.count;i++){@autoreleasepool{
            Dict m=media(ids[i]);
            Str from=m[@"path"],name=m?cleanName(str(names[names.count==1?0:i]),from.pathExtension):nil;
            Str problem=!m?@"File missing.":!name?@"The name is empty.":nil;
            if(!problem&&![from.lastPathComponent isEqual:name]){
                BOOL same=[from.lastPathComponent.lowercaseString isEqual:name.lowercaseString];
                Str dir=from.stringByDeletingLastPathComponent,to=same?join(dir,name):freePath(dir,name);
                problem=moveMedia(m[@"id"],from,to);if(!same)releasePath(to);
            }
            if(problem)[errors addObject:@{@"id":ids[i],@"error":problem}];
            else [items addObject:media(ids[i])?:m];
        }}
    }
    if(!items.count)return marsError(errors.firstObject[@"error"]);
    return @{@"items":items,@"errors":errors};
}
// Mars 0.2.1 and older saved "5c094c37-1-Clip.mp4". Give those files their real names once.
// Only a file whose prefix and name both match its own row is touched.
static void tidyNames(void){
    sqlite3_stmt *s=NULL;NSMutableArray *old=[NSMutableArray array];
    if(sqlite3_prepare_v2(db,"SELECT id,name,path FROM media ORDER BY created",-1,&s,NULL)!=SQLITE_OK)return;
    while(sqlite3_step(s)==SQLITE_ROW){
        const char *key=(const char *)sqlite3_column_text(s,0),*name=(const char *)sqlite3_column_text(s,1),*path=(const char *)sqlite3_column_text(s,2);
        if(!key||!name||!path)continue;
        Str leaf=@(path).lastPathComponent;
        if([leaf rangeOfString:@"^[0-9a-f]{8}-[0-9a-f]-" options:NSRegularExpressionSearch].length!=11)continue;
        if([[leaf substringFromIndex:11]isEqual:@(name)])[old addObject:@[@(key),@(path),@(name)]];
    }
    sqlite3_finalize(s);
    for(NSArray *row in old){
        Str from=row[1];if(!allowedFile(from))continue;
        Str to=freePath(from.stringByDeletingLastPathComponent,row[2]);
        moveMedia(row[0],from,to);
        releasePath(to);
    }
}
static Dict importURL(NSURL *u){
    if(!u.isFileURL||![[[fm() attributesOfItemAtPath:u.path error:nil]fileType]isEqual:NSFileTypeRegular])return marsError(@"Choose a local media file.");
    UTType *t=[UTType typeWithFilenameExtension:u.pathExtension];
    Str kind=[t conformsToType:UTTypeImage]?@"image":[t conformsToType:UTTypeMovie]?@"video":[t conformsToType:UTTypeAudio]?@"audio":nil;
    if(!kind)return marsError(@"Unsupported media type. Choose a local image, movie or audio file.");
    // A file already in the library is used in place, never copied again.
    Dict existing=mediaAtPath(u.path);if(existing)return existing;
    // WebM, MKV, VP9 and AV1 report as movies but macOS cannot decode them. Refuse before copying,
    // so analysis never silently returns zero frames.
    if(![kind isEqual:@"image"]){
        AVURLAsset *asset=[AVURLAsset URLAssetWithURL:u options:nil];
        if(!asset.readable||![asset tracksWithMediaType:[kind isEqual:@"video"]?AVMediaTypeVideo:AVMediaTypeAudio].count)
            return marsFail(@"MARS_UNSUPPORTED_CODEC",[NSString stringWithFormat:@"macOS cannot decode %@. Mars reads H.264, HEVC and ProRes video in MP4 or MOV, and AAC, MP3, WAV or ALAC audio. Convert it first, for example ffmpeg -i in.%@ -c:v libx264 -pix_fmt yuv420p -c:a aac out.mp4, or download with yt-dlp -S vcodec:h264,ext:mp4:m4a.",u.lastPathComponent,u.pathExtension],NO,@"convert_media");
    }
    NSDictionary *at=[fm() attributesOfItemAtPath:u.path error:nil];
    Str source=[NSString stringWithFormat:@"%@|%@|%f",u.path,at[NSFileSize],[at[NSFileModificationDate]timeIntervalSince1970]];
    static NSMutableDictionary *imported;
    @synchronized(fm()){
        imported=imported?:[NSMutableDictionary dictionary];
        Dict again=imported[source]?media(imported[source]):nil;if(again)return again;
    }
    Str dest=outputPath(u.lastPathComponent);
    NSError *e=nil;
    if(![fm() copyItemAtURL:u toURL:file(dest) error:&e]){releasePath(dest);return marsError(e.localizedDescription);}
    Dict stored=storeFile(dest,kind);
    if(stored[@"id"])@synchronized(fm()){imported[source]=stored[@"id"];}
    return stored;
}
#include "FrameCache.inc"
static CGImageRef readStill(Str p,int maxSide,size_t maxPixels){
    CGImageSourceRef src=CGImageSourceCreateWithURL((__bridge CFURLRef)file(p),NULL);
    if(!src)return NULL;
    NSDictionary *meta=CFBridgingRelease(CGImageSourceCopyPropertiesAtIndex(src,0,NULL));
    int w=[meta[(__bridge NSString *)kCGImagePropertyPixelWidth]intValue],h=[meta[(__bridge NSString *)kCGImagePropertyPixelHeight]intValue];
    if(maxPixels && (w<=0 || h<=0 || (uint64_t)w*h>maxPixels)){
        CFRelease(src);return NULL;
    }
    int side=MAX(w,h); if(maxSide)side=MIN(side,maxSide);
    Dict opts=@{(__bridge NSString *)kCGImageSourceCreateThumbnailFromImageAlways:@YES,(__bridge NSString *)kCGImageSourceCreateThumbnailWithTransform:@YES,(__bridge NSString *)kCGImageSourceThumbnailMaxPixelSize:@(MAX(side,1))};
    CGImageRef im=CGImageSourceCreateThumbnailAtIndex(src,0,(__bridge CFDictionaryRef)opts);
    CFRelease(src);return im;
}
static CGImageRef readFrame(Dict m,double time,double *actual,int maxSide){
    Str p=m[@"path"];if(!p||!allowedFile(p))return NULL;
    if([m[@"kind"]isEqual:@"video"]){
        CMTime requested=CMTimeMakeWithSeconds(MAX(0,time),60000);
        NSArray *key=actual&&!maxSide?[fileVersion(p) arrayByAddingObject:@(requested.value)]:nil;
        NSArray *hit=key?[frameCache() objectForKey:key]:nil;
        if(hit){
            *actual=[hit[1] doubleValue];
            return CGImageRetain((__bridge CGImageRef)hit[0]);
        }
        AVAssetImageGenerator *g=[AVAssetImageGenerator assetImageGeneratorWithAsset:[AVURLAsset URLAssetWithURL:file(p) options:nil]];
        g.appliesPreferredTrackTransform=YES;
        if(maxSide)g.maximumSize=CGSizeMake(maxSide,maxSide);
        if(actual){g.requestedTimeToleranceBefore=kCMTimeZero;g.requestedTimeToleranceAfter=kCMTimeZero;}
        CMTime out=kCMTimeInvalid;
        CGImageRef img=[g copyCGImageAtTime:requested actualTime:&out error:nil];
        if(actual)*actual=CMTIME_IS_NUMERIC(out)?CMTimeGetSeconds(out):0;
        if(key && img && CMTIME_IS_NUMERIC(out)){
            size_t bytes=CGImageGetBytesPerRow(img)*CGImageGetHeight(img);
            remember(frameCache(),key,@[(__bridge id)img,@(*actual)],bytes);
        }
        return img;
    }
    return readStill(p,maxSide,0);
}
static CGContextRef canvas(size_t w,size_t h){
    if(!w||!h||w>16383||h>16383||w*h>85000000)return NULL;
    CGColorSpaceRef cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef c=CGBitmapContextCreate(NULL,w,h,8,w*4,cs,kCGBitmapByteOrder32Little|kCGImageAlphaPremultipliedFirst);
    CGColorSpaceRelease(cs);return c;
}
static NSData *jpeg(CGImageRef im,int limit){
    if(!im)return nil;
    CGFloat w=CGImageGetWidth(im),h=CGImageGetHeight(im),s=MIN(1.,limit/MAX(w,h));
    int x=MAX(1,round(w*s)),y=MAX(1,round(h*s));
    CGContextRef c=canvas(x,y);if(!c)return nil;
    CGContextSetInterpolationQuality(c,kCGInterpolationHigh);CGContextDrawImage(c,CGRectMake(0,0,x,y),im);
    CGImageRef small=CGBitmapContextCreateImage(c);CGContextRelease(c);
    if(!small)return nil;
    NSMutableData *data=[NSMutableData data];
    CGImageDestinationRef dst=CGImageDestinationCreateWithData((__bridge CFMutableDataRef)data,CFSTR("public.jpeg"),1,NULL);
    if(!dst){CGImageRelease(small);return nil;}
    CGImageDestinationAddImage(dst,small,(__bridge CFDictionaryRef)@{(__bridge NSString *)kCGImageDestinationLossyCompressionQuality:@.92});
    BOOL ok=CGImageDestinationFinalize(dst);CFRelease(dst);CGImageRelease(small);
    return ok?data:nil;
}
// Lossless, bit-exact WebP at the fastest preset. Measured on a 2880x1800 frame: preset 0 is about 50x faster than the library default for about 22% more bytes.
static Dict saveWebP(WebPPicture *pic,Str name){
    WebPConfig cfg;WebPMemoryWriter wr;int w=pic->width,h=pic->height;
    if(!WebPConfigInit(&cfg)||!WebPConfigLosslessPreset(&cfg,0)){WebPPictureFree(pic);return marsError(@"WebP encoder unavailable.");}
    cfg.lossless=1;cfg.exact=1;cfg.thread_level=0;
    if(!WebPValidateConfig(&cfg)){WebPPictureFree(pic);return marsError(@"WebP encoder unavailable.");}
    WebPMemoryWriterInit(&wr);pic->writer=WebPMemoryWrite;pic->custom_ptr=&wr;
    int ok=WebPEncode(&cfg,pic);WebPPictureFree(pic);
    if(!ok){WebPMemoryWriterClear(&wr);return marsError(@"WebP encoding failed. Check dimensions.");}
    Str path=outputPath(name);
    NSData *d=[NSData dataWithBytesNoCopy:wr.mem length:wr.size freeWhenDone:NO];
    BOOL wrote=[d writeToFile:path atomically:YES];WebPMemoryWriterClear(&wr);
    if(!wrote){releasePath(path);return marsError(@"Could not save WebP. Check free space.");}
    NSMutableDictionary *r=[storeFile(path,@"image")mutableCopy];r[@"width"]=@(w);r[@"height"]=@(h);return r;
}
static Dict saveCanvas(CGContextRef c,Str name){
    if(!c)return marsError(@"Image is too large. Use fewer images or a smaller crop.");
    int w=(int)CGBitmapContextGetWidth(c),h=(int)CGBitmapContextGetHeight(c);
    unsigned char *pixels=CGBitmapContextGetData(c);
    // Core Graphics uses premultiplied alpha. WebP receives straight BGRA.
    mars_straight(pixels,(size_t)w*h);
    WebPPicture pic;WebPPictureInit(&pic);pic.use_argb=1;pic.width=w;pic.height=h;
    // canvas() owns contiguous BGRA. On Apple silicon this is WebP's native ARGB layout.
    pic.argb=(uint32_t *)pixels;pic.argb_stride=w;
    Dict result=saveWebP(&pic,name);
    CGContextRelease(c);
    return result;
}
static Dict saveImage(CGImageRef im,Str name){
    if(!im)return marsError(@"Frame unavailable.");
    int w=(int)CGImageGetWidth(im),h=(int)CGImageGetHeight(im);CGContextRef c=canvas(w,h);
    if(c)CGContextDrawImage(c,CGRectMake(0,0,w,h),im);
    return saveCanvas(c,name);
}
static id imageThumbnail(CGImageRef src){
    if(!src)return nil;
    CGFloat width=CGImageGetWidth(src),height=CGImageGetHeight(src);
    CGFloat scale=MIN(1.,560./MAX(width,height));
    size_t w=MAX(1,lround(width*scale)),h=MAX(1,lround(height*scale));
    CGContextRef dst=canvas(w,h);
    if(!dst)return nil;
    CGContextDrawImage(dst,CGRectMake(0,0,w,h),src);
    CGImageRef result=CGBitmapContextCreateImage(dst);
    CGContextRelease(dst);
    return CFBridgingRelease(result);
}
static id pictureThumbnail(const WebPPicture *pic,BOOL window){
    CGColorSpaceRef cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    size_t stride=pic->argb_stride*sizeof(uint32_t);
    CGDataProviderRef provider=CGDataProviderCreateWithData(NULL,pic->argb,stride*pic->height,NULL);
    CGImageRef src=provider?CGImageCreate(pic->width,pic->height,8,32,stride,cs,
        kCGBitmapByteOrder32Little|(window?kCGImageAlphaPremultipliedFirst:kCGImageAlphaNoneSkipFirst),provider,NULL,true,kCGRenderingIntentDefault):NULL;
    CGColorSpaceRelease(cs);
    if(provider)CGDataProviderRelease(provider);
    id result=imageThumbnail(src);
    if(src)CGImageRelease(src);
    return result;
}
static Dict sheet(NSArray *items,Str mode,int columns,BOOL preview){
    int count=(int)items.count;
    BOOL pair=[mode isEqual:@"overlay"]||[mode isEqual:@"diff"];
    if(!count||count>1000||(pair&&count!=2))return marsError(@"Choose two images for overlay or difference, or a nonempty grid.");
    int cols=pair?1:MIN(count,MAX(1,columns?:round(sqrt(count*1.5)))),rows=pair?1:(count+cols-1)/cols;
    int w=0,h=0,cap=preview?MIN(560,1800/MAX(cols,rows)):0;
    NSMutableArray *decoded=[NSMutableArray array];
    size_t remaining=64*1024*1024;
    for(Dict item in items){@autoreleasepool{
        id cached=preview?item[@"thumbnail"]:nil;
        CGImageRef im=cached?CGImageRetain((__bridge CGImageRef)cached):readFrame(item,0,NULL,cap);
        if(!im)return marsError(@"An input image could not be opened.");
        size_t bytes=CGImageGetBytesPerRow(im)*CGImageGetHeight(im);
        if(preview || (pair && bytes && bytes<=remaining)){
            [decoded addObject:(__bridge id)im];
            if(!preview)remaining-=bytes;
        }else [decoded addObject:NSNull.null];
        w=MAX(w,(int)CGImageGetWidth(im));h=MAX(h,(int)CGImageGetHeight(im));CGImageRelease(im);
    }}
    // Large grids shrink every tile to fit WebP (16383 px a side) and the memory cap, instead of failing.
    double s=MIN(1.,MIN(16383./MAX(1,w*cols),16383./MAX(1,h*rows)));
    s=MIN(s,sqrt(85000000./MAX(1.,(double)w*cols*h*rows)));
    int sw=MAX(1,(int)floor(w*s)),sh=MAX(1,(int)floor(h*s));
    CGContextRef c=canvas((size_t)sw*cols,(size_t)sh*rows);if(!c)return marsError(@"Grid exceeds WebP or memory limits. Split into smaller groups.");
    int i=0;
    for(Dict item in items){@autoreleasepool{
        CGImageRef im=decoded[i]!=NSNull.null?CGImageRetain((__bridge CGImageRef)decoded[i]):readFrame(item,0,NULL,cap);
        if(!im){CGContextRelease(c);return marsError(@"Source changed during export.");}
        if(i&&pair){
            if([mode isEqual:@"diff"])CGContextSetBlendMode(c,kCGBlendModeDifference);
            else CGContextSetAlpha(c,.5);
        }
        CGContextSetInterpolationQuality(c,kCGInterpolationHigh);
        double iw=CGImageGetWidth(im)*s,ih=CGImageGetHeight(im)*s;
        CGContextDrawImage(c,CGRectMake(pair?0:(i%cols)*sw,sh*rows-(pair?0:(i/cols)*sh)-ih,iw,ih),im);
        CGImageRelease(im);i++;
    }}
    if(preview){
        CGImageRef image=CGBitmapContextCreateImage(c);CGContextRelease(c);
        NSData *data=jpeg(image,1800);CGImageRelease(image);
        return @{@"_images":data?@[[data base64EncodedStringWithOptions:0]]:@[]};
    }
    return saveCanvas(c,[mode.capitalizedString stringByAppendingString:@".webp"]);
}
