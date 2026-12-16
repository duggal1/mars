// Compare in the same premultiplied sRGB space as the saved canvas. Rows start at the top.
static CGContextRef renderedImage(CGImageRef image){
    size_t w=CGImageGetWidth(image),h=CGImageGetHeight(image);
    CGContextRef c=canvas(w,h);
    if(c)CGContextDrawImage(c,CGRectMake(0,0,w,h),image);
    return c;
}

static Dict difference(CGImageRef before,CGImageRef after,Str previous,BOOL preview){
    if(!before || !after)return marsError(@"Could not decode both images. Compare images up to 40 MP each.");
    size_t w=CGImageGetWidth(after),h=CGImageGetHeight(after);
    BOOL resized=w!=CGImageGetWidth(before)||h!=CGImageGetHeight(before);
    MarsBounds delta={0,0,w,h,w*h};
    if(!resized){
        CGContextRef a=renderedImage(before),b=renderedImage(after);
        if(a && b)delta=mars_bounds(CGBitmapContextGetData(a),CGBitmapContextGetData(b),w,h);
        if(a)CGContextRelease(a);
        if(b)CGContextRelease(b);
        if(!a || !b)return marsError(@"Not enough memory for comparison.");
    }
    NSMutableDictionary *diff=[@{@"previous":previous,@"changed":@(delta.pixels>0),
        @"resized":@(resized),@"pixels":@(delta.pixels)} mutableCopy];
    NSMutableDictionary *out=[@{@"diff":diff} mutableCopy];
    if(!delta.pixels)return out;
    diff[@"bounds"]=@{@"x":@(delta.x),@"y":@(delta.y),@"width":@(delta.w),@"height":@(delta.h)};
    if(preview){
        CGImageRef crop=CGImageCreateWithImageInRect(after,CGRectMake(delta.x,delta.y,delta.w,delta.h));
        NSData *data=jpeg(crop,1800);
        if(crop)CGImageRelease(crop);
        if(!data)return marsError(@"Unable to encode the changed region.");
        out[@"_images"]=@[[data base64EncodedStringWithOptions:0]];
    }
    return out;
}

static void compareCapture(Dict previous,Dict result,BOOL preview,Reply done){
    if(result[@"error"]){done(result);return;}
    // Limit peak memory even when several callers share a single capture.
    static dispatch_queue_t comparisons;
    static dispatch_once_t once;
    dispatch_once(&once,^{comparisons=dispatch_queue_create("mars.comparisons",DISPATCH_QUEUE_SERIAL);});
    dispatch_async(comparisons,^{@autoreleasepool{
        Dict current=arr(result[@"items"]).firstObject;
        Str oldPath=previous[@"path"],newPath=current[@"path"];
        CGImageRef before=allowedFile(oldPath)?readStill(oldPath,0,40000000):NULL;
        CGImageRef after=before && allowedFile(newPath)?readStill(newPath,0,40000000):NULL;
        Dict change=difference(before,after,previous[@"id"],preview);
        if(before)CGImageRelease(before);
        if(after)CGImageRelease(after);
        NSMutableDictionary *out=[result mutableCopy];
        [out addEntriesFromDictionary:change];
        done(out);
    }});
}
