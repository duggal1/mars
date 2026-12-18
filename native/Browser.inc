// Web pages are captured in a private headless Chrome. Nothing here touches the screen, the user's
// browser or their profile, so it needs no Screen Recording permission.
// The browser is controlled over an inherited pipe pair. It never opens a debugging port.
static Dict marsFail(Str code,Str msg,BOOL retry,Str action);

static const double PageLoadLimit=30,PageSettle=1,ScrollSpeed=500;
static const size_t MaxMessage=192<<20;

typedef struct {int width,height,scale;} WebSize;
typedef void (^ChromeReply)(Dict result,Str error);

static Str chromePath(void){
    Str binary=@"Contents/MacOS/Google Chrome";
    NSMutableArray *apps=[@[@"/Applications/Google Chrome.app",
        join(NSHomeDirectory(),@"Applications/Google Chrome.app")]mutableCopy];
    NSURL *found=[NSWorkspace.sharedWorkspace URLForApplicationWithBundleIdentifier:@"com.google.Chrome"];
    if(found)[apps addObject:found.path];
    for(Str app in apps)if([fm() isExecutableFileAtPath:join(app,binary)])return join(app,binary);
    return nil;
}

// Returns a normalized URL, or nil for anything except a plain web address.
static NSURL *webURL(Str text){
    if(!text.length||text.length>8192)return nil;
    NSURLComponents *parts=[NSURLComponents componentsWithString:text];
    if(![@[@"http",@"https"]containsObject:parts.scheme.lowercaseString?:@""])return nil;
    if(!parts.host.length||parts.user||parts.password)return nil;
    return parts.URL;
}
static Str webHost(NSURL *url){
    return url.port?[NSString stringWithFormat:@"%@:%@",url.host,url.port]:url.host;
}
// File names carry the host only. Paths and query strings can contain secrets.
static Str webName(NSURL *url,Str extension){
    Str host=url.host.length>80?[url.host substringToIndex:80]:url.host;
    host=[[host componentsSeparatedByCharactersInSet:[NSCharacterSet characterSetWithCharactersInString:@"/:"]]componentsJoinedByString:@"-"];
    return [host stringByAppendingPathExtension:extension];
}

static BOOL numberIn(Dict a,Str key,int fallback,int low,int high,int *out){
    *out=a[key]?[a[key]intValue]:fallback;
    return *out>=low&&*out<=high;
}
// Validates before any process starts. Returns an error, or nil with url and size filled in.
static Dict checkWeb(Dict a,BOOL movie,NSURL **url,WebSize *size){
    *url=webURL(str(a[@"url"]));
    if(!*url)return marsFail(@"MARS_URL_NOT_ALLOWED",@"Use a full http or https address without a user name or password.",NO,@"none");
    if(a[@"source"]||a[@"sources"])return marsFail(@"MARS_INVALID_ARGUMENT",@"Pass either url or a screen source, not both.",NO,@"none");
    if([a[@"system_audio"]boolValue])return marsFail(@"MARS_INVALID_ARGUMENT",@"Web recordings have no audio. Remove system_audio.",NO,@"none");
    if((a[@"cookies"]&&![a[@"cookies"]isKindOfClass:NSArray.class])||arr(a[@"cookies"]).count>64)
        return marsFail(@"MARS_INVALID_ARGUMENT",@"Use up to 64 cookies.",NO,@"none");
    for(id entry in arr(a[@"cookies"])){
        Str pair=str(entry);
        if(pair.length>4096||![pair containsString:@"="]||[pair hasPrefix:@"="]||[pair containsString:@";"]||
           [pair rangeOfCharacterFromSet:NSCharacterSet.whitespaceAndNewlineCharacterSet].location!=NSNotFound||
           [pair rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location!=NSNotFound)
            return marsFail(@"MARS_INVALID_ARGUMENT",@"Each cookie must be a name=value string without attributes.",NO,@"none");
    }
    if((a[@"wait_for"]&&!str(a[@"wait_for"]).length)||(a[@"wait_timeout_ms"]&&(!a[@"wait_for"]||[a[@"wait_timeout_ms"]integerValue]<1||[a[@"wait_timeout_ms"]integerValue]>120000)))
        return marsFail(@"MARS_INVALID_ARGUMENT",@"Supply a CSS wait_for selector and optional wait_timeout_ms from 1 to 120000.",NO,@"none");
    if(movie&&a[@"full_page"])return marsFail(@"MARS_INVALID_ARGUMENT",@"full_page requires capture.",NO,@"none");
    double count=a[@"count"]?[a[@"count"]doubleValue]:1;
    if(!isfinite(count)||floor(count)!=count||count<1||count>1000||(movie&&count!=1))
        return marsFail(@"MARS_INVALID_ARGUMENT",movie?@"Web recording does not accept a screenshot count.":@"Use count 1 to 1000 for web screenshots.",NO,@"none");
    if(!movie&&a[@"deadline_ms"]){
        double deadline=[a[@"deadline_ms"]doubleValue];
        if(!isfinite(deadline)||deadline<100||deadline>300000)
            return marsFail(@"MARS_INVALID_ARGUMENT",@"Use deadline_ms 100 to 300000.",NO,@"none");
    }
    if(!movie&&[a[@"scroll"]boolValue])return marsFail(@"MARS_INVALID_ARGUMENT",@"scroll is only available for record.",NO,@"none");
    if(!numberIn(a,@"width",1440,320,3840,&size->width)||!numberIn(a,@"height",900,240,2160,&size->height)||!numberIn(a,@"scale",2,1,2,&size->scale))
        return marsFail(@"MARS_INVALID_ARGUMENT",@"Use width 320 to 3840, height 240 to 2160 and scale 1 or 2.",NO,@"none");
    if(movie&&size->scale==1){size->width&=~1;size->height&=~1;} // H.264 needs even dimensions
    return nil;
}

#pragma mark Process

static void closeOnExec(int fd){fcntl(fd,F_SETFD,FD_CLOEXEC);}
// Chrome reads commands from descriptor 3 and writes replies to descriptor 4.
static pid_t spawnChrome(Str binary,NSArray *flags,int *commands,int *replies){
    int down[2]={-1,-1},up[2]={-1,-1};pid_t pid=-1;
    if(!pipe(down)&&!pipe(up)){
        int childIn=fcntl(down[0],F_DUPFD_CLOEXEC,10),childOut=fcntl(up[1],F_DUPFD_CLOEXEC,10);
        posix_spawn_file_actions_t files;posix_spawnattr_t attributes;
        posix_spawn_file_actions_init(&files);posix_spawnattr_init(&attributes);
        for(int fd=0;fd<3;fd++)posix_spawn_file_actions_addopen(&files,fd,"/dev/null",O_RDWR,0);
        posix_spawn_file_actions_adddup2(&files,childIn,3);
        posix_spawn_file_actions_adddup2(&files,childOut,4);
        // A private process group lets cleanup reach every helper. No other Mars descriptor is inherited.
        posix_spawnattr_setflags(&attributes,POSIX_SPAWN_SETPGROUP|POSIX_SPAWN_CLOEXEC_DEFAULT);
        posix_spawnattr_setpgroup(&attributes,0);
        char **argv=calloc(flags.count+2,sizeof(*argv));
        argv[0]=(char *)binary.fileSystemRepresentation;
        for(NSUInteger i=0;i<flags.count;i++)argv[i+1]=(char *)[flags[i]UTF8String];
        if(childIn<0||childOut<0||posix_spawn(&pid,argv[0],&files,&attributes,argv,*_NSGetEnviron()))pid=-1;
        free(argv);posix_spawn_file_actions_destroy(&files);posix_spawnattr_destroy(&attributes);
        if(childIn>=0)close(childIn);
        if(childOut>=0)close(childOut);
    }
    if(down[0]>=0)close(down[0]);
    if(up[1]>=0)close(up[1]);
    if(pid<0){if(down[1]>=0)close(down[1]);if(up[0]>=0)close(up[0]);return -1;}
    *commands=down[1];*replies=up[0];
    for(int i=0;i<2;i++){
        int fd=i?*replies:*commands;
        closeOnExec(fd);fcntl(fd,F_SETFL,O_NONBLOCK);
    }
    fcntl(*commands,F_SETNOSIGPIPE,1); // a dead browser must not signal Mars
    return pid;
}
// Chrome keeps its singleton socket in the system temporary folder and leaves the folder behind.
static Str singletonFolder(Str profile){
    Str target=[fm() destinationOfSymbolicLinkAtPath:join(profile,@"SingletonSocket") error:nil];
    Str folder=target.stringByDeletingLastPathComponent;
    return [folder.lastPathComponent hasPrefix:@"com.google.Chrome."]?folder:nil;
}
static void removeProfile(Str profile,Str singleton){
    if(singleton)[fm() removeItemAtPath:singleton error:nil];
    // Helpers can write for a moment after the main process exits.
    for(int i=0;i<20&&[fm() fileExistsAtPath:profile];i++){
        if([fm() removeItemAtPath:profile error:nil])return;
        usleep(50000);
    }
}
// A crash or force quit skips normal cleanup. Chrome exits with its pipe; its profile stays until here.
static void sweepProfiles(void){
    for(Str name in [fm() contentsOfDirectoryAtPath:cache error:nil])if([name hasPrefix:@"web-"]){
        Str profile=join(cache,name);removeProfile(profile,singletonFolder(profile));
    }
}

#pragma mark Protocol

// One hidden browser and its message pipe. Every method and callback runs on queue.
@interface MarsChrome:NSObject
@property(nonatomic,strong) dispatch_queue_t queue;
@property(nonatomic,strong) dispatch_source_t reader;
@property(nonatomic,strong) NSMutableData *inbox;
@property(nonatomic,strong) NSMutableDictionary<NSNumber *,ChromeReply> *waiting;
@property(nonatomic,copy) void (^event)(Str method,Dict params);
@property(nonatomic,copy) void (^lost)(void);
@property(nonatomic,copy) NSString *profile,*session,*singleton;
@property(nonatomic) size_t scanned;
@property(nonatomic) int commands,serial;
@property(nonatomic) pid_t pid;
@property(nonatomic) BOOL closed;
@end
@implementation MarsChrome
-(BOOL)launch:(Str)binary size:(WebSize)size{
    NSDictionary *private=@{NSFilePosixPermissions:@0700};
    if(![fm() createDirectoryAtPath:self.profile withIntermediateDirectories:YES attributes:private error:nil])return NO;
    NSArray *flags=@[@"--headless=new",@"--remote-debugging-pipe",
        [@"--user-data-dir=" stringByAppendingString:self.profile],
        [NSString stringWithFormat:@"--force-device-scale-factor=%d",size.scale],
        [NSString stringWithFormat:@"--window-size=%d,%d",size.width,size.height],
        @"--no-first-run",@"--no-default-browser-check",@"--disable-extensions",@"--disable-background-networking",
        @"--mute-audio",@"--use-mock-keychain",@"about:blank"];
    int commands=-1,replies=-1;
    self.pid=spawnChrome(binary,flags,&commands,&replies);
    if(self.pid<0)return NO;
    self.commands=commands;self.inbox=[NSMutableData data];self.waiting=[NSMutableDictionary dictionary];
    self.reader=dispatch_source_create(DISPATCH_SOURCE_TYPE_READ,replies,0,self.queue);
    __weak MarsChrome *weak=self;
    dispatch_source_set_event_handler(self.reader,^{[weak drain:replies];});
    dispatch_source_set_cancel_handler(self.reader,^{close(replies);});
    dispatch_resume(self.reader);
    return YES;
}
-(void)drain:(int)fd{
    static const size_t chunk=1<<20;
    while(!self.closed){
        size_t used=self.inbox.length;
        [self.inbox increaseLengthBy:chunk];
        ssize_t n=read(fd,(char *)self.inbox.mutableBytes+used,chunk);
        int problem=errno;
        self.inbox.length=used+MAX(n,0);
        if(n>0){[self dispatchMessages];if(self.inbox.length>MaxMessage)[self disconnect];continue;}
        if(n<0&&problem==EINTR)continue;
        if(n==0||problem!=EAGAIN)[self disconnect];
        return;
    }
}
-(void)dispatchMessages{
    size_t start=0;
    while(!self.closed){
        const char *bytes=self.inbox.bytes;size_t length=self.inbox.length,from=MAX(start,self.scanned);
        const char *end=from<length?memchr(bytes+from,0,length-from):NULL;
        if(!end){self.scanned=length;break;}
        @autoreleasepool{
            size_t next=end-bytes+1;
            Dict message=parse([NSData dataWithBytesNoCopy:(void *)(bytes+start) length:next-1-start freeWhenDone:NO]);
            start=self.scanned=next;
            if([message isKindOfClass:NSDictionary.class])[self receive:message];
        }
    }
    if(start){
        [self.inbox replaceBytesInRange:NSMakeRange(0,MIN(start,self.inbox.length)) withBytes:NULL length:0];
        self.scanned-=MIN(start,self.scanned);
    }
}
-(void)receive:(Dict)message{
    NSNumber *key=message[@"id"];
    if(!key){
        Dict params=message[@"params"];
        if(self.event)self.event(str(message[@"method"]),[params isKindOfClass:NSDictionary.class]?params:@{});
        return;
    }
    ChromeReply reply=self.waiting[key];[self.waiting removeObjectForKey:key];
    Dict result=message[@"result"],error=message[@"error"];
    if(reply)reply([result isKindOfClass:NSDictionary.class]?result:@{},error?str(error[@"message"]):nil);
}
-(void)disconnect{
    if(self.closed)return;
    void (^lost)(void)=self.lost;self.lost=nil;
    if(lost)lost();
}
-(void)send:(Str)method params:(Dict)params session:(BOOL)scoped reply:(ChromeReply)reply{
    if(self.closed)return;
    NSNumber *key=@(++self.serial);
    NSMutableDictionary *message=[@{@"id":key,@"method":method,@"params":params?:@{}}mutableCopy];
    if(scoped&&self.session)message[@"sessionId"]=self.session;
    if(reply)self.waiting[key]=reply;
    NSMutableData *data=[json(message)mutableCopy];
    [data appendBytes:"" length:1];
    const char *bytes=data.bytes;size_t left=data.length;
    while(left){
        ssize_t n=write(self.commands,bytes,left);
        if(n>0){bytes+=n;left-=n;continue;}
        if(n<0&&errno==EINTR)continue;
        struct pollfd ready={self.commands,POLLOUT,0};
        if(n<0&&errno==EAGAIN&&poll(&ready,1,2000)>0)continue;
        [self disconnect];return;
    }
}
-(void)page:(Str)method params:(Dict)params reply:(ChromeReply)reply{[self send:method params:params session:YES reply:reply];}
// Blocks for up to two seconds, then ends the whole process group.
-(void)shutdown{
    if(self.closed||self.pid<=0)return;
    self.singleton=singletonFolder(self.profile);
    self.lost=nil;self.event=nil;
    [self send:@"Browser.close" params:nil session:NO reply:nil];
    self.closed=YES;[self.waiting removeAllObjects];
    close(self.commands);dispatch_source_cancel(self.reader);
    BOOL exited=NO;
    for(int i=0;i<200&&!exited;i++){
        pid_t done=waitpid(self.pid,NULL,WNOHANG);
        exited=done==self.pid||(done<0&&errno==ECHILD);
        if(!exited)usleep(10000);
    }
    kill(-self.pid,SIGKILL);
    if(!exited)waitpid(self.pid,NULL,0);
    removeProfile(self.profile,self.singleton);
}
@end

#pragma mark Page jobs

// Loads one page, then saves either a screenshot or a recording. State belongs to queue.
@interface MarsPage:NSObject<MarsRecorder>
@property(nonatomic,strong) dispatch_queue_t queue,decoder;
@property(nonatomic,strong) dispatch_group_t decoding;
@property(nonatomic,strong) MarsChrome *chrome;
@property(nonatomic,strong) NSURL *url;
@property(nonatomic,strong) AVAssetWriter *writer;
@property(nonatomic,strong) AVAssetWriterInput *video;
@property(nonatomic,strong) AVAssetWriterInputPixelBufferAdaptor *adaptor;
// Decoders share this one reference. The adaptor drops its own pool as soon as the writer ends.
@property(nonatomic,strong) id pool;
@property(nonatomic,strong) NSMutableDictionary *decoded;
@property(nonatomic,strong) dispatch_source_t wheel;
@property(nonatomic,copy) Reply result;
@property(nonatomic,copy) NSString *path;
@property(nonatomic) WebSize size;
@property(nonatomic) BOOL movie,scroll,loading,late,recording,finished;
@property(nonatomic) int shotSeq,loadChecks,fps,phase,accepted,appended,written,dropped,shotCount,shotRetries;
@property(nonatomic) double seconds,epoch,lastTime,startedAt,shotDeadline;
@property(nonatomic,strong) NSMutableArray<Dict> *shots;
@property(nonatomic,copy) NSString *scheme,*target;
@property(nonatomic) double interval,waitSeconds;
@property(nonatomic,copy) NSString *readySelector;
@property(nonatomic,copy) NSArray *cookies;
@property(nonatomic) BOOL fullPage;
@end
@implementation MarsPage
-(int)pixelWidth{return self.size.width*self.size.scale;}
-(int)pixelHeight{return self.size.height*self.size.scale;}

-(void)begin:(Str)binary profile:(Str)profile{
    self.queue=dispatch_queue_create("mars.web",dispatch_queue_attr_make_with_qos_class(NULL,QOS_CLASS_USER_INITIATED,0));
    self.decoder=dispatch_queue_create("mars.web.decode",dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_CONCURRENT,QOS_CLASS_USER_INITIATED,0));
    self.decoding=dispatch_group_create();self.decoded=[NSMutableDictionary dictionary];
    dispatch_async(self.queue,^{
        if(self.finished)return; // stopped before it started
        if(!self.movie){
            self.shots=[NSMutableArray array];
            double left=self.shotDeadline-CACurrentMediaTime();
            if(left<=0){[self fail:@"MARS_CAPTURE_TIMEOUT" message:@"Web screenshot deadline expired." retry:YES];return;}
            __weak MarsPage *weak=self;
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(left*NSEC_PER_SEC)),self.queue,^{
                MarsPage *page=weak;
                if(page&&!page.finished)[page fail:@"MARS_CAPTURE_TIMEOUT" message:@"Web screenshot deadline expired." retry:YES];
            });
        }
        MarsChrome *chrome=[MarsChrome new];
        chrome.queue=self.queue;chrome.profile=profile;self.chrome=chrome;
        __weak MarsPage *weak=self;
        chrome.event=^(Str method,Dict params){[weak event:method params:params];};
        chrome.lost=^{[weak fail:@"MARS_BROWSER_UNAVAILABLE" message:@"The hidden browser closed unexpectedly. Try again." retry:YES];};
        if(![chrome launch:binary size:self.size]){
            [self fail:@"MARS_BROWSER_UNAVAILABLE" message:@"Google Chrome could not start in the background." retry:YES];return;
        }
        [self limit:45 code:@"MARS_BROWSER_UNAVAILABLE" message:@"Google Chrome did not respond in the background."];
        [self open];
    });
}
// Each phase has one deadline. Moving to the next phase cancels the previous one.
-(void)limit:(double)delay then:(dispatch_block_t)expired{
    int phase=++self.phase;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(delay*NSEC_PER_SEC)),self.queue,^{
        if(phase==self.phase&&!self.finished)expired();
    });
}
-(void)limit:(double)delay code:(Str)code message:(Str)message{
    [self limit:delay then:^{[self fail:code message:message retry:YES];}];
}
// Runs page commands in order. Any failure ends the job.
-(void)run:(NSArray<NSArray *> *)steps then:(dispatch_block_t)next{
    if(self.finished)return;
    if(!steps.count){next();return;}
    NSArray *step=steps.firstObject;
    [self.chrome page:step[0] params:step[1] reply:^(Dict result,Str error){
        if(error){[self fail:@"MARS_BROWSER_UNAVAILABLE" message:[NSString stringWithFormat:@"Chrome refused %@. Update Google Chrome.",step[0]] retry:NO];return;}
        [self run:[steps subarrayWithRange:NSMakeRange(1,steps.count-1)] then:next];
    }];
}

#pragma mark Loading

-(void)open{
    MarsChrome *chrome=self.chrome;
    [chrome send:@"Browser.setDownloadBehavior" params:@{@"behavior":@"deny"} session:NO reply:nil];
    [chrome send:@"Target.createTarget" params:@{@"url":@"about:blank"} session:NO reply:^(Dict target,Str error){
        if(error){[self fail:@"MARS_BROWSER_UNAVAILABLE" message:@"Chrome could not open a hidden page." retry:YES];return;}
        [chrome send:@"Target.attachToTarget" params:@{@"targetId":str(target[@"targetId"]),@"flatten":@YES} session:NO reply:^(Dict attached,Str problem){
            if(problem){[self fail:@"MARS_BROWSER_UNAVAILABLE" message:@"Chrome could not attach to the hidden page." retry:YES];return;}
            chrome.session=str(attached[@"sessionId"]);
            // Scale factor 0 keeps the launch flag's value. Overriding it here would return frames at 1x.
            NSMutableArray *setup=[@[@[@"Page.enable",@{}],@[@"Inspector.enable",@{}],
                @[@"Emulation.setDeviceMetricsOverride",@{@"width":@(self.size.width),@"height":@(self.size.height),@"deviceScaleFactor":@0,@"mobile":@NO}]]mutableCopy];
            if(self.scheme.length)[setup addObject:@[@"Emulation.setEmulatedMedia",@{@"features":@[@{@"name":@"prefers-color-scheme",@"value":self.scheme}]}]];
            if(self.cookies.count){
                NSMutableArray *cookies=[NSMutableArray array];
                for(Str pair in self.cookies){
                    NSUInteger split=[pair rangeOfString:@"="].location;
                    [cookies addObject:@{@"url":self.url.absoluteString,@"path":@"/",@"name":[pair substringToIndex:split],@"value":[pair substringFromIndex:split+1]}];
                }
                [setup addObject:@[@"Network.setCookies",@{@"cookies":cookies}]];
                self.cookies=nil;
            }
            [self run:setup then:^{[self navigate];}];
        }];
    }];
}
-(void)navigate{
    self.loading=YES;
    [self limit:PageLoadLimit then:^{[self loadExpired];}];
    [self.chrome page:@"Page.navigate" params:@{@"url":self.url.absoluteString} reply:^(Dict result,Str error){
        Str problem=error?:str(result[@"errorText"]);
        if(problem.length)[self fail:@"MARS_PAGE_LOAD_FAILED" message:[@"The page did not load: " stringByAppendingString:problem] retry:YES];
    }];
}
// Slow trackers can hold back the load event after the page itself is ready.
// Under heavy load (many hidden browsers at once) a page gets several more chances before it fails.
-(void)loadExpired{
    int tries=++self.loadChecks;
    [self limit:10 then:^{if(tries<4)[self loadExpired];else [self fail:@"MARS_PAGE_LOAD_FAILED" message:@"The page did not load in time." retry:YES];}];
    Dict check=@{@"expression":@"location.href!=='about:blank'&&document.readyState!=='loading'&&!!document.body&&document.body.childElementCount>0",@"returnByValue":@YES};
    [self.chrome page:@"Runtime.evaluate" params:check reply:^(Dict result,Str error){
        if(!self.loading)return;
        Dict value=result[@"result"];
        if(error||![value[@"value"]isEqual:@YES]){
            if(tries<4){[self limit:5 then:^{[self loadExpired];}];return;}
            [self fail:@"MARS_PAGE_LOAD_FAILED" message:@"The page did not load in time." retry:YES];return;
        }
        self.late=YES;[self loaded];
    }];
}
-(void)loaded{
    if(!self.loading)return;
    self.loading=NO;
    if(!self.readySelector.length){[self positionPage];return;}
    [self limit:self.waitSeconds code:@"MARS_CAPTURE_TIMEOUT" message:@"wait_for did not become visible in time."];
    [self checkReady];
}
-(void)checkReady{
    if(self.finished)return;
    Str selector=[[NSString alloc]initWithData:json(@[self.readySelector]) encoding:NSUTF8StringEncoding];
    Str js=[NSString stringWithFormat:@"(()=>{try{const e=document.querySelector(...%@);return !!(e&&e.getBoundingClientRect().width&&e.getBoundingClientRect().height&&getComputedStyle(e).visibility==='visible'&&document.fonts.status==='loaded')}catch{return 'invalid'}})()",selector];
    [self.chrome page:@"Runtime.evaluate" params:@{@"expression":js,@"returnByValue":@YES} reply:^(Dict result,Str error){
        if(self.finished)return;
        id value=result[@"result"][@"value"];
        if([value isEqual:@"invalid"]){[self fail:@"MARS_INVALID_ARGUMENT" message:@"Invalid wait_for selector." retry:NO];return;}
        if([value isEqual:@YES]){[self positionPage];return;}
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,100*NSEC_PER_MSEC),self.queue,^{[self checkReady];});
    }];
}
-(void)positionPage{
    dispatch_block_t go=^{[self limit:PageSettle then:^{if(self.movie)[self startRecording];else [self takeScreenshot];}];};
    if(!self.target.length){go();return;}
    // Bring a section into view first. A selector that matches nothing leaves the page at the top.
    Str js=[NSString stringWithFormat:@"(()=>{try{const e=document.querySelector(%@);if(e){e.scrollIntoView({block:'start',behavior:'instant'});return true}}catch(_){}return false})()",
        [[NSString alloc]initWithData:json(@[self.target]) encoding:NSUTF8StringEncoding]];
    js=[js stringByReplacingOccurrencesOfString:@"querySelector([" withString:@"querySelector(...["];
    [self limit:10 then:go];
    [self.chrome page:@"Runtime.evaluate" params:@{@"expression":js,@"returnByValue":@YES} reply:^(Dict result,Str error){
        if(!self.finished)go();
    }];
}
-(void)event:(Str)method params:(Dict)params{
    if(self.finished)return;
    if([method isEqual:@"Page.screencastFrame"])[self frame:params];
    else if([method isEqual:@"Page.loadEventFired"])[self loaded];
    else if([method isEqual:@"Page.javascriptDialogOpening"])[self.chrome page:@"Page.handleJavaScriptDialog" params:@{@"accept":@NO} reply:nil];
    else if([method isEqual:@"Inspector.targetCrashed"])[self fail:@"MARS_PAGE_LOAD_FAILED" message:@"The page crashed in the hidden browser." retry:YES];
}

#pragma mark Screenshot

-(void)takeScreenshot{
    if(self.finished)return;
    if(CACurrentMediaTime()>=self.shotDeadline){
        [self fail:@"MARS_CAPTURE_TIMEOUT" message:@"Web screenshot deadline expired." retry:YES];return;
    }
    // A busy machine can stall one screenshot. Ask again before giving up.
    [self limit:30 then:^{
        if(self.shotRetries++<2)[self takeScreenshot];
        else [self fail:@"MARS_CAPTURE_TIMEOUT" message:@"The page did not return a screenshot in time." retry:YES];
    }];
    int request=++self.shotSeq;
    if(!self.fullPage){[self snapshot:request width:self.size.width height:self.size.height];return;}
    [self.chrome page:@"Page.getLayoutMetrics" params:@{} reply:^(Dict result,Str error){
        if(self.finished||request!=self.shotSeq)return;
        Dict content=result[@"cssContentSize"];
        double w=ceil([content[@"width"]doubleValue]),h=ceil([content[@"height"]doubleValue]);
        if(error||w<1||h<1||MAX(w,h)*self.size.scale>16383||w*h*self.size.scale*self.size.scale>64000000){
            [self fail:@"MARS_PAGE_SIZE" message:@"Cannot encode full page. Use scale 1, a narrower viewport or separate sections." retry:NO];return;
        }
        [self snapshot:request width:(int)w height:(int)h];
    }];
}
-(void)snapshot:(int)request width:(int)width height:(int)height{
    NSMutableDictionary *params=[@{@"format":@"png"}mutableCopy];
    if(self.fullPage){
        params[@"captureBeyondViewport"]=@YES;
        params[@"clip"]=@{@"x":@0,@"y":@0,@"width":@(width),@"height":@(height),@"scale":@1};
    }
    [self.chrome page:@"Page.captureScreenshot" params:params reply:^(Dict result,Str error){
        if(self.finished||request!=self.shotSeq)return; // a retry superseded this request
        @autoreleasepool{
            NSData *png=error?nil:[[NSData alloc]initWithBase64EncodedString:str(result[@"data"]) options:0];
            CGImageRef image=[self decode:png];
            if(!image||CGImageGetWidth(image)!=(size_t)width*self.size.scale||CGImageGetHeight(image)!=(size_t)height*self.size.scale){
                if(image)CGImageRelease(image);
                // Retry the individual frame, never the already-saved frames.
                if(self.shotRetries++<2){
                    [self limit:.15 then:^{[self takeScreenshot];}];return;
                }
                [self fail:@"MARS_CAPTURE_FAILED" message:@"Chrome returned no usable screenshot at the requested size." retry:YES];return;
            }
            id thumbnail=self.shotCount==1?imageThumbnail(image):nil;
            NSMutableDictionary *item=[saveImage(image,webName(self.url,@"webp"))mutableCopy];
            CGImageRelease(image);
            if(!item||item[@"error"]){[self complete:item?:marsError(@"Screenshot could not be saved.")];return;}
            if(thumbnail)item[@"thumbnail"]=thumbnail;
            item[@"source"]=[@"web:" stringByAppendingString:webHost(self.url)];
            if(self.late)item[@"load"]=@"timed_out";
            [self.shots addObject:item];self.shotRetries=0;
            if(self.shots.count>=(NSUInteger)self.shotCount){[self complete:@{}];return;}
            // A new CDP request samples the live page; identical static frames still get unique files.
            [self limit:MAX(1./60,self.interval) then:^{[self takeScreenshot];}];
        }
    }];
}
-(CGImageRef)decode:(NSData *)data{
    CGImageSourceRef source=data.length?CGImageSourceCreateWithData((__bridge CFDataRef)data,NULL):NULL;
    if(!source)return NULL;
    CGImageRef image=CGImageSourceCreateImageAtIndex(source,0,NULL);
    CFRelease(source);
    return image;
}

#pragma mark Recording

-(void)startRecording{
    NSError *e=nil;
    self.path=join(root,[NSString stringWithFormat:@".%@.partial.mp4",uuid()]);
    self.writer=[[AVAssetWriter alloc]initWithURL:file(self.path) fileType:AVFileTypeMPEG4 error:&e];
    NSMutableDictionary *settings=[movieSettings(self.pixelWidth,self.pixelHeight,self.fps)mutableCopy];
    settings[AVVideoColorPropertiesKey]=@{AVVideoColorPrimariesKey:AVVideoColorPrimaries_ITU_R_709_2,
        AVVideoTransferFunctionKey:AVVideoTransferFunction_ITU_R_709_2,AVVideoYCbCrMatrixKey:AVVideoYCbCrMatrix_ITU_R_709_2};
    if(!self.writer||![self.writer canApplyOutputSettings:settings forMediaType:AVMediaTypeVideo]){
        [self fail:@"MARS_INVALID_ARGUMENT" message:e.localizedDescription?:@"This size cannot be encoded. Use a smaller page or scale 1." retry:NO];return;
    }
    self.video=[AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:settings];
    self.video.expectsMediaDataInRealTime=YES;
    self.adaptor=[AVAssetWriterInputPixelBufferAdaptor assetWriterInputPixelBufferAdaptorWithAssetWriterInput:self.video
        sourcePixelBufferAttributes:@{(id)kCVPixelBufferPixelFormatTypeKey:@(kCVPixelFormatType_32BGRA),
            (id)kCVPixelBufferWidthKey:@(self.pixelWidth),(id)kCVPixelBufferHeightKey:@(self.pixelHeight),(id)kCVPixelBufferIOSurfacePropertiesKey:@{}}];
    if([self.writer canAddInput:self.video])[self.writer addInput:self.video];
    if(![self.writer startWriting]){[self fail:@"MARS_ENCODER_UNAVAILABLE" message:self.writer.error.localizedDescription?:@"The video encoder did not start." retry:YES];return;}
    [self.writer startSessionAtSourceTime:kCMTimeZero];
    self.pool=(__bridge id)self.adaptor.pixelBufferPool;
    if(!self.pool){[self fail:@"MARS_ENCODER_UNAVAILABLE" message:@"The video encoder did not start." retry:YES];return;}
    [self limit:10 code:@"MARS_CAPTURE_TIMEOUT" message:@"The page did not draw a frame in time."];
    [self run:@[@[@"Page.startScreencast",@{@"format":@"jpeg",@"quality":@90,@"everyNthFrame":@1,
        @"maxWidth":@(self.pixelWidth),@"maxHeight":@(self.pixelHeight)}]] then:^{}];
}
-(void)frame:(Dict)params{
    [self.chrome page:@"Page.screencastFrameAck" params:@{@"sessionId":params[@"sessionId"]?:@0} reply:nil];
    Dict metadata=params[@"metadata"];
    double stamp=[metadata isKindOfClass:NSDictionary.class]?[metadata[@"timestamp"]doubleValue]:0;
    if(!self.writer||stamp<=0)return;
    if(!self.recording){
        self.recording=YES;self.epoch=stamp;self.lastTime=-1;self.startedAt=CACurrentMediaTime();
        // Frames arrive shortly after they are drawn. The grace period lets the last ones in.
        [self limit:self.seconds+.1 then:^{[self finishRecording:self.seconds];}];
        if(self.scroll)[self scrollPage];
    }
    double time=stamp-self.epoch;
    if(time<=self.lastTime||time>=self.seconds)return;
    if(self.accepted&&time-self.lastTime<1./self.fps-.004)return; // above the requested rate
    if(self.accepted-self.appended>=8){self.dropped++;return;}
    self.lastTime=time;
    NSNumber *index=@(self.accepted++);Str data=str(params[@"data"]);
    // JPEG decoding is the slow part, so frames decode in parallel and are appended in order.
    dispatch_group_async(self.decoding,self.decoder,^{@autoreleasepool{
        id buffer=[self render:[[NSData alloc]initWithBase64EncodedString:data options:0]];
        dispatch_group_async(self.decoding,self.queue,^{
            self.decoded[index]=@[@(time),buffer?:NSNull.null];
            [self appendReady];
        });
    }});
}
-(id)render:(NSData *)data{
    CGImageRef image=[self decode:data];
    if(!image)return nil;
    CVPixelBufferRef buffer=NULL;
    // Never rescale. A frame of another size means the viewport was not honored.
    if(CGImageGetWidth(image)==self.pixelWidth&&CGImageGetHeight(image)==self.pixelHeight)
        CVPixelBufferPoolCreatePixelBuffer(NULL,(__bridge CVPixelBufferPoolRef)self.pool,&buffer);
    if(buffer){
        CVPixelBufferLockBaseAddress(buffer,0);
        CGColorSpaceRef space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGContextRef c=CGBitmapContextCreate(CVPixelBufferGetBaseAddress(buffer),self.pixelWidth,self.pixelHeight,8,
            CVPixelBufferGetBytesPerRow(buffer),space,kCGBitmapByteOrder32Little|kCGImageAlphaNoneSkipFirst);
        if(c){CGContextDrawImage(c,CGRectMake(0,0,self.pixelWidth,self.pixelHeight),image);CGContextRelease(c);}
        CGColorSpaceRelease(space);
        CVPixelBufferUnlockBaseAddress(buffer,0);
        // Chrome draws in sRGB. Untagged frames would come out slightly too bright.
        CVBufferSetAttachment(buffer,kCVImageBufferColorPrimariesKey,kCVImageBufferColorPrimaries_ITU_R_709_2,kCVAttachmentMode_ShouldPropagate);
        CVBufferSetAttachment(buffer,kCVImageBufferTransferFunctionKey,kCVImageBufferTransferFunction_sRGB,kCVAttachmentMode_ShouldPropagate);
    }
    CGImageRelease(image);
    return CFBridgingRelease(buffer);
}
-(void)appendReady{
    NSArray *next;
    while((next=self.decoded[@(self.appended)])){
        [self.decoded removeObjectForKey:@(self.appended++)];
        if(self.finished)continue;
        CVPixelBufferRef buffer=next[1]==NSNull.null?NULL:(__bridge CVPixelBufferRef)next[1];
        CMTime time=CMTimeMakeWithSeconds([next[0]doubleValue],60000);
        if(!buffer||!self.video.readyForMoreMediaData){self.dropped++;continue;}
        if(![self.adaptor appendPixelBuffer:buffer withPresentationTime:time]){
            [self fail:@"MARS_ENCODER_UNAVAILABLE" message:self.writer.error.localizedDescription?:@"The video encoder refused a frame." retry:YES];return;
        }
        self.written++;
    }
}
// Input goes to the hidden page through Chrome. The user's pointer and keyboard are never involved.
-(void)scrollPage{
    Dict gesture=@{@"x":@(self.size.width/2),@"y":@(self.size.height/2),@"yDistance":@(-ScrollSpeed*self.seconds),@"speed":@(ScrollSpeed),@"preventFling":@YES};
    [self.chrome page:@"Input.synthesizeScrollGesture" params:gesture reply:^(Dict result,Str error){
        if(!error||!self.recording||self.finished)return;
        self.wheel=dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER,0,0,self.queue);
        dispatch_source_set_timer(self.wheel,DISPATCH_TIME_NOW,NSEC_PER_SEC/60,NSEC_PER_MSEC);
        __weak MarsPage *weak=self;
        dispatch_source_set_event_handler(self.wheel,^{
            MarsPage *page=weak;
            [page.chrome page:@"Input.dispatchMouseEvent" params:@{@"type":@"mouseWheel",@"x":@(page.size.width/2),@"y":@(page.size.height/2),@"deltaX":@0,@"deltaY":@(ScrollSpeed/60)} reply:nil];
        });
        dispatch_resume(self.wheel);
    }];
}
-(void)finishRecording:(double)length{
    if(!self.recording||self.finished)return;
    self.recording=NO;self.phase++;
    if(self.wheel){dispatch_source_cancel(self.wheel);self.wheel=nil;}
    AVAssetWriter *writer=self.writer;self.writer=nil; // no more frames are accepted
    [self.chrome page:@"Page.stopScreencast" params:nil reply:nil];
    dispatch_group_notify(self.decoding,self.queue,^{
        if(self.finished)return;
        if(!self.written){[self fail:@"MARS_CAPTURE_FAILED" message:@"Chrome returned no frames at the requested size." retry:YES];return;}
        [writer endSessionAtSourceTime:CMTimeMakeWithSeconds(length,60000)];
        [self.video markAsFinished];
        [writer finishWritingWithCompletionHandler:^{dispatch_async(self.queue,^{
            if(self.finished)return;
            if(writer.status!=AVAssetWriterStatusCompleted){
                [self fail:@"MARS_ENCODER_UNAVAILABLE" message:writer.error.localizedDescription?:@"The recording could not be saved." retry:YES];return;
            }
            [self complete:publishMovie(self.path,webName(self.url,@"mp4"),@{@"frames":@(self.written),@"dropped":@(self.dropped),
                @"width":@(self.pixelWidth),@"height":@(self.pixelHeight),@"start_pts":@0})];
        });}];
    });
}

#pragma mark Ending

// An early stop keeps what was recorded. Before the first frame there is nothing to keep.
-(void)stop{
    dispatch_async(self.queue,^{
        if(self.finished)return;
        if(self.recording)[self finishRecording:bounded(CACurrentMediaTime()-self.startedAt,.05,self.seconds)];
        // Stopped while the page is still loading: keep a one second clip once it is ready rather than failing.
        else if(!self.written)self.seconds=MIN(self.seconds,1);
    });
}
-(void)fail:(Str)code message:(Str)message retry:(BOOL)retry{
    [self complete:marsFail(code,message,retry,[code isEqual:@"MARS_BROWSER_UNAVAILABLE"]&&!retry?@"update_google_chrome":@"none")];
}
-(void)complete:(Dict)outcome{
    if(self.finished)return;
    self.finished=YES;self.phase++;
    if(self.wheel){dispatch_source_cancel(self.wheel);self.wheel=nil;}
    if(self.writer.status==AVAssetWriterStatusWriting)[self.writer cancelWriting];
    if(outcome[@"error"]&&self.path)[fm() removeItemAtPath:self.path error:nil];
    [self.chrome shutdown];
    NSMutableDictionary *item=[outcome mutableCopy];
    if(!item[@"error"]){
        item[@"source"]=[@"web:" stringByAppendingString:webHost(self.url)];
        if(self.late)item[@"load"]=@"timed_out";
    }
    if(!self.movie&&self.shots.count){
        NSMutableDictionary *batch=[@{@"items":[self.shots copy],@"requested":@(self.shotCount),@"partial":@(self.shots.count<(NSUInteger)self.shotCount),@"dropped":@(self.shotCount-self.shots.count),@"errors":item[@"error"]?@[item]:@[]}mutableCopy];
        item=batch;
    }
    Reply result=self.result;self.result=nil;
    if(result)result(item);
}
@end

// Mars is quitting. Wait for the hidden browser so it leaves nothing behind.
// Each web capture runs in its own hidden browser, so calls never wait on or reject each other.
static NSMutableSet<MarsPage *> *activePages;
static void closeBrowser(void){
    for(MarsPage *page in [activePages copy])
        if(page.queue)dispatch_sync(page.queue,^{[page fail:@"MARS_CANCELLED" message:@"Mars quit." retry:YES];});
}

static void captureWeb(Dict a,BOOL movie,Reply done){
    NSURL *url=nil;WebSize size;
    Dict invalid=checkWeb(a,movie,&url,&size);
    if(invalid){done(invalid);return;}
    Str binary=chromePath();
    if(!binary){done(marsFail(@"MARS_BROWSER_UNAVAILABLE",@"Install Google Chrome to capture web pages in the background.",NO,@"install_google_chrome"));return;}
    if(!activePages)activePages=[NSMutableSet set];
    Dict job=startJob(movie?@"record":@"capture");Str key=job[@"id"];
    MarsPage *page=[MarsPage new];[activePages addObject:page];recorders[key]=@[page];
    page.cookies=arr(a[@"cookies"]);page.fullPage=[a[@"full_page"]boolValue];
    page.readySelector=str(a[@"wait_for"]);page.waitSeconds=a[@"wait_timeout_ms"]?[a[@"wait_timeout_ms"]doubleValue]/1000.:30;
    page.url=url;page.size=size;
    Str scheme=str(a[@"color_scheme"]).lowercaseString;page.scheme=[@[@"light",@"dark"]containsObject:scheme]?scheme:nil;
    page.target=str(a[@"scroll_to"]);page.interval=bounded([a[@"interval_ms"]doubleValue]/1000.,0,60);page.movie=movie;page.scroll=[a[@"scroll"]boolValue];
    page.seconds=bounded([a[@"seconds"]doubleValue]?:4,.1,3600);
    page.fps=bounded([a[@"fps"]intValue]?:60,1,60);
    page.shotCount=movie?1:(a[@"count"]?[a[@"count"]intValue]:1);
    page.shotDeadline=CACurrentMediaTime()+(a[@"deadline_ms"]?[a[@"deadline_ms"]doubleValue]/1000.:MIN(300.,MAX(180.,page.shotCount*(2+page.interval))));
    page.result=^(Dict item){mainq(^{
        [activePages removeObject:page];[recorders removeObjectForKey:key];
        if(item[@"error"]){finish(job,item);if(!movie)done(item);return;}
        NSArray *captured=movie?@[item]:arr(item[@"items"]);
        NSMutableArray *saved=[NSMutableArray arrayWithCapacity:captured.count];
        for(Dict frame in captured){NSMutableDictionary *row=[frame mutableCopy];[row removeObjectForKey:@"thumbnail"];[saved addObject:row];}
        if(!saved.count){Dict failure=marsError(@"No screenshots were saved.");finish(job,failure);if(!movie)done(failure);return;}
        NSMutableDictionary *out=[@{@"items":saved,@"requested":item[@"requested"]?:@1,@"partial":item[@"partial"]?:@NO,@"errors":item[@"errors"]?:@[],@"dropped":item[@"dropped"]?:@0}mutableCopy];
        finish(job,[out copy]);
        if(show(a))present(saved.firstObject,movie,0);
        if(movie)return;
        dispatch_async(work,^{
            if(![a[@"preview"]isEqual:@NO]){
                // Bound preview work for very large bursts; every original remains available by ID.
                NSUInteger count=MIN(captured.count,64);
                Dict preview=sheet([captured subarrayWithRange:NSMakeRange(0,count)],@"grid",0,YES);
                if(arr(preview[@"_images"]).count&&[arr(preview[@"_images"]).firstObject length]){
                    out[@"_images"]=preview[@"_images"];
                    if(count<captured.count)out[@"preview_count"]=@(count);
                }else out[@"preview_error"]=preview[@"error"]?:@"Preview encoding failed. Saved screenshots are available by ID.";
            }
            done(out);
        });
    });};
    if(movie)done(job);
    [page begin:binary profile:join(cache,[@"web-" stringByAppendingString:key])];
}
