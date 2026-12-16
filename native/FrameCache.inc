// Only exact, full-resolution reads share a frame. Never substitute a nearby timestamp.
static NSArray *fileVersion(Str path){
    struct stat s;
    if(!path || stat(path.fileSystemRepresentation,&s)!=0 || !S_ISREG(s.st_mode))return nil;
    return @[path,@(s.st_dev),@(s.st_ino),@(s.st_size),
             @(s.st_mtimespec.tv_sec),@(s.st_mtimespec.tv_nsec),
             @(s.st_ctimespec.tv_sec),@(s.st_ctimespec.tv_nsec)];
}

static NSCache *frameCache(void){
    static NSCache *frames;
    static dispatch_once_t once;
    dispatch_once(&once,^{
        frames=[NSCache new];
        frames.countLimit=1;
        frames.totalCostLimit=48*1024*1024;
    });
    return frames;
}

static NSCache *evidenceCache(void){
    static NSCache *entries;
    static dispatch_once_t once;
    dispatch_once(&once,^{
        entries=[NSCache new];
        entries.countLimit=8;
        entries.totalCostLimit=4*1024*1024;
    });
    return entries;
}

// Retain only short-lived results. NSCache can evict them earlier under memory pressure.
static void remember(NSCache *entries,NSArray *key,id value,size_t bytes){
    if(!bytes || bytes>entries.totalCostLimit)return;
    [entries setObject:value forKey:key cost:bytes];
    __weak id weakValue=value;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,10*NSEC_PER_SEC),dispatch_get_main_queue(),^{
        id old=weakValue;
        if(old && [entries objectForKey:key]==old)[entries removeObjectForKey:key];
    });
}
