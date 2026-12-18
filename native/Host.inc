#import <CommonCrypto/CommonDigest.h>
// Keep all window, player and approval state on the main thread.
// Verify the Unix peer is another invocation of this exact local executable.
int mars_peer(int fd){
    uid_t uid=0; gid_t gid=0;pid_t pid=0;socklen_t size=sizeof(pid);
    if(getpeereid(fd,&uid,&gid)||uid!=getuid())return 0;
    if(getsockopt(fd,SOL_LOCAL,LOCAL_PEERPID,&pid,&size)||pid<=0)return 0;
    char path[PROC_PIDPATHINFO_MAXSIZE]={0},own[PROC_PIDPATHINFO_MAXSIZE]={0};
    if(proc_pidpath(pid,path,sizeof(path))<=0||proc_pidpath(getpid(),own,sizeof(own))<=0)return 0;
    struct stat a,b;
    // Same installed executable. The path match keeps sessions started before an upgrade working after it.
    if(!strcmp(path,own))return pid;
    return !stat(path,&a)&&!stat(own,&b)&&a.st_dev==b.st_dev&&a.st_ino==b.st_ino?pid:0;
}
// An update replaced this app on disk. Quit for the new one, but never cut off a recording.
void mars_retire(void){mainq(^{if(!recorders.count)[NSApp terminate:nil];});}
static NSMutableDictionary *grants;
static NSMutableArray *recentKeys;
static dispatch_semaphore_t gate(void){
    static dispatch_once_t once;
    dispatch_once(&once,^{ready=dispatch_semaphore_create(0);});return ready;
}
// Results that added a file remind the agent to name it.
static BOOL newMedia(Str op,Dict args,Dict r){
    if(r[@"error"])return NO;
    if([op isEqual:@"job"])return [r[@"kind"]isEqual:@"record"]&&[r[@"state"]isEqual:@"ready"];
    return [op isEqual:@"capture"]||[op isEqual:@"compose"]||([op isEqual:@"present"]&&args[@"path"]);
}
static void external(Dict request,Reply done){
    Str op=str(request[@"op"]),client=str(request[@"client"]);
    Dict args=request[@"args"];
    if(![args isKindOfClass:NSDictionary.class]||![@[@"codex",@"claude",@"mcp",@"terminal"]containsObject:client]||
       ![@[@"capture",@"record",@"library",@"inspect",@"job",@"present",@"schedule",@"compose",@"rename",@"policy"] containsObject:op]){
        done(marsError(@"Invalid Mars request."));return;
    }
    for(Str k in args){
        id v=args[k];
        if(![v isKindOfClass:NSString.class]&&![v isKindOfClass:NSNumber.class]&&![v isKindOfClass:NSArray.class]){
            done(marsError(@"Unexpected argument format."));return;
        }
        if([v isKindOfClass:NSArray.class]){
            if(!([k isEqual:@"sources"]||[k isEqual:@"ids"]||[k isEqual:@"names"]||[k isEqual:@"cookies"]||[k isEqual:@"urls"])||[(NSArray *)v count]>1000){done(marsError(@"Unexpected list."));return;}
            for(id item in v)if(![item isKindOfClass:NSString.class]){done(marsError(@"Lists must contain strings."));return;}
        }
    }
    Dict denied=authorize(client,str(request[@"token"]),op,args,[op isEqual:@"policy"]);
    if(denied){done(denied);return;}
    if([op isEqual:@"policy"]){policyOp(args,NO,done);return;}
    if(!args[@"show"]&&[@[@"capture",@"record",@"compose"]containsObject:op]){NSMutableDictionary *m=[args mutableCopy];m[@"show"]=@NO;args=m;}
    if([op isEqual:@"record"]){NSMutableDictionary *m=[args mutableCopy];m[@"agent"]=@YES;args=m;}
    Str key=str(args[@"request_id"]).length?[client stringByAppendingString:str(args[@"request_id"])]:uuid();
    // Keep request deduplication without retaining session cookies in the cache.
    id identity=request;
    if(args[@"cookies"]){
        NSData *body=[NSJSONSerialization dataWithJSONObject:request options:NSJSONWritingSortedKeys error:nil];
        if(!body){done(marsError(@"Invalid request."));return;}
        unsigned char hash[CC_SHA256_DIGEST_LENGTH];
        CC_SHA256(body.bytes,(CC_LONG)body.length,hash);
        identity=[NSData dataWithBytes:hash length:sizeof(hash)];
    }
    void (^execute)(void)=^{
        Dict r=requests[key];
        if(r){
            if(![r[@"body"]isEqual:identity]){done(marsError(@"Request ID reused with different parameters."));return;}
            done(r[@"result"]?:marsError(@"Request still running."));return;
        }
        requests[key]=@{@"body":identity};
        double start=CACurrentMediaTime();
        route(op,args,^(Dict result0){
            Dict result=classify(result0,op,args);
            NSMutableDictionary *timed=[result mutableCopy];
            if(newMedia(op,args,result))timed[@"next"]=@"Call rename now with a short, clear name for each new file.";
            timed[@"service_ms"]=@((CACurrentMediaTime()-start)*1000);
            mainq(^{
                if(recentKeys.count>=12){[requests removeObjectForKey:recentKeys.firstObject];[recentKeys removeObjectAtIndex:0];}
                requests[key]=@{@"body":identity,@"result":timed};[recentKeys addObject:key];done(timed);
            });
        });
    };
    execute();
}
char *mars_call(const char *input){
    @autoreleasepool{
        if(dispatch_semaphore_wait(gate(),dispatch_time(DISPATCH_TIME_NOW,30*NSEC_PER_SEC)))return strdup("{\"ok\":false,\"code\":\"MARS_APP_STARTUP_TIMEOUT\",\"error\":\"Mars is still launching\",\"retryable\":true}");
        dispatch_semaphore_signal(gate());
        Dict msg=parse([NSData dataWithBytes:input length:strlen(input)]);
        if(![msg isKindOfClass:NSDictionary.class])return strdup("{\"error\":\"Malformed JSON\"}");
        dispatch_semaphore_t wait=dispatch_semaphore_create(0);__block NSData *data=nil;
        mainq(^{external(msg,^(Dict r){data=json(r);dispatch_semaphore_signal(wait);});});
        if(dispatch_semaphore_wait(wait,dispatch_time(DISPATCH_TIME_NOW,590LL*NSEC_PER_SEC)))return strdup("{\"error\":\"Timed out. Check Mars jobs.\"}");
        if(!data)return strdup("{\"error\":\"Serialization failed\"}");
        return strndup(data.bytes,data.length);
    }
}
static void installClients(Dict a,Reply done){
    dispatch_async(work,^{
        NSTask *t=[NSTask new];t.executableURL=NSBundle.mainBundle.executableURL;
        Str verb=[a[@"remove"]boolValue]?@"remove":a[@"clients"]?@"setup":@"status";
        NSMutableArray *args=[NSMutableArray arrayWithObject:verb];
        for(Str name in arr(a[@"clients"]))if([@[@"codex",@"claude"]containsObject:name])[args addObject:name];
        t.arguments=args;NSPipe *p=[NSPipe pipe];t.standardOutput=p;t.standardError=NSFileHandle.fileHandleWithNullDevice;
        NSError *e=nil;if(![t launchAndReturnError:&e]){done(marsError(e.localizedDescription));return;}
        Dict result=parse([p.fileHandleForReading readDataToEndOfFile]);[t waitUntilExit];
        mainq(^{
            if(a[@"capabilities"]&&![a[@"remove"]boolValue])for(Str name in arr(a[@"clients"]))if([result[name]isEqual:@"Installed"])policyOp(@{@"action":@"grant",@"clients":@[name],@"capabilities":a[@"capabilities"],@"permanent":a[@"permanent"]?:@YES},YES,^(Dict d){});
            if([a[@"remove"]boolValue])for(Str name in arr(a[@"clients"]))policyOp(@{@"action":@"forget",@"client":name},YES,^(Dict d){});
            done(result?:marsError(@"Could not run the installer. Run mars status in Terminal."));
        });
    });
}
@interface MediaView:NSView @end
@implementation MediaView
-(NSView *)hitTest:(NSPoint)p{return nil;}
@end
@interface MarsWindow:NSWindow @end
@implementation MarsWindow
-(BOOL)canBecomeKeyWindow{return YES;}
-(BOOL)canBecomeMainWindow{return YES;}
@end
@interface Host:NSObject<NSApplicationDelegate,WKScriptMessageHandler,WKNavigationDelegate,WKURLSchemeHandler,UNUserNotificationCenterDelegate,NSDraggingSource>
@property(nonatomic,strong)NSHashTable *tasks;
@property(nonatomic,strong)id observer;
@end
@implementation Host
-(NSDragOperation)draggingSession:(NSDraggingSession *)s sourceOperationMaskForDraggingContext:(NSDraggingContext)c{return NSDragOperationCopy;}
-(void)webView:(WKWebView *)v startURLSchemeTask:(id<WKURLSchemeTask>)task{
    NSURL *url=task.request.URL;[self.tasks addObject:task];
    dispatch_async(work,^{@autoreleasepool{
        Dict m=media(url.lastPathComponent);NSData *d=nil;Str mime=@"image/jpeg";
        if(m&&[url.host isEqual:@"original"]&&[m[@"kind"]isEqual:@"image"]){
            d=[NSData dataWithContentsOfFile:m[@"path"] options:NSDataReadingMappedIfSafe error:nil];
            mime=[UTType typeWithFilenameExtension:[m[@"path"]pathExtension]].preferredMIMEType?:@"application/octet-stream";
        }else if(m){
            Str cached=join(cache,[m[@"id"]stringByAppendingString:@".jpg"]);d=[NSData dataWithContentsOfFile:cached];
            if(!d){CGImageRef im=readFrame(m,0,NULL,512);if(im){d=jpeg(im,512);CGImageRelease(im);[d writeToFile:cached atomically:YES];}}
        }
        mainq(^{
            if(![self.tasks containsObject:task])return;
            [self.tasks removeObject:task];
            if(!d){[task didFailWithError:[NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorFileDoesNotExist userInfo:nil]];return;}
            [task didReceiveResponse:[[NSURLResponse alloc]initWithURL:url MIMEType:mime expectedContentLength:d.length textEncodingName:nil]];
            [task didReceiveData:d];[task didFinish];
        });
    }});
}
-(void)webView:(WKWebView *)view stopURLSchemeTask:(id<WKURLSchemeTask>)task{[self.tasks removeObject:task];}
-(void)webView:(WKWebView *)wv decidePolicyForNavigationAction:(WKNavigationAction *)action decisionHandler:(void (^)(WKNavigationActionPolicy))decisionHandler{
    NSURL *u=action.request.URL;
    decisionHandler(u.isFileURL&&[u.path isEqual:join(NSBundle.mainBundle.resourcePath,@"ui/index.html")]?WKNavigationActionPolicyAllow:WKNavigationActionPolicyCancel);
}
-(void)webViewWebContentProcessDidTerminate:(WKWebView *)view{loaded=NO;[view reload];}
-(void)userContentController:(WKUserContentController *)c didReceiveScriptMessage:(WKScriptMessage *)m{
    if(!m.frameInfo.mainFrame||![m.body isKindOfClass:NSDictionary.class])return;
    Dict body=m.body;Str op=body[@"op"];Dict a=body[@"args"]?:@{};
    Reply done=^(Dict result){if(body[@"seq"])emitUI(@{@"seq":body[@"seq"],@"data":result});};
    if([op isEqual:@"ready"]){loaded=YES;for(Dict msg in pending)emitUI(msg);[pending removeAllObjects];return;}
    if([op isEqual:@"policy"]){policyOp(a,YES,done);return;}
    if([op isEqual:@"revoke"]){policyOp(@{@"action":@"revokeAll"},YES,done);return;}
    if([op isEqual:@"text"]){[NSPasteboard.generalPasteboard clearContents];[NSPasteboard.generalPasteboard setString:str(a[@"text"]) forType:NSPasteboardTypeString];done(@{});return;}
    if([op isEqual:@"connect"]){installClients(a,done);return;}
    if([op isEqual:@"window"]){
        Str cmd=a[@"cmd"];
        if([cmd isEqual:@"close"])[win orderOut:nil];
        if([cmd isEqual:@"min"])[win miniaturize:nil];
        if([cmd isEqual:@"max"])[win toggleFullScreen:nil];
        if([cmd isEqual:@"quit"])[NSApp terminate:nil];
        if([cmd isEqual:@"move"]&&NSApp.currentEvent.type==NSEventTypeLeftMouseDown)[win performWindowDragWithEvent:NSApp.currentEvent];
        return;
    }
    if([op isEqual:@"videoRect"]){
        [CATransaction begin];[CATransaction setDisableActions:YES];
        surface.frame=NSMakeRect([a[@"x"]doubleValue],web.bounds.size.height-[a[@"y"]doubleValue]-[a[@"h"]doubleValue],[a[@"w"]doubleValue],[a[@"h"]doubleValue]);
        layer.frame=surface.bounds;layer.hidden=![a[@"w"]doubleValue];
        double radius=[a[@"radius"]doubleValue];surface.layer.cornerRadius=radius;surface.layer.masksToBounds=radius>0;
        NSArray *pill=arr(a[@"island"]);island.hidden=pill.count!=4||layer.hidden;
        if(!island.hidden){
            double w=[pill[2]doubleValue],h=[pill[3]doubleValue];
            island.frame=CGRectMake([pill[0]doubleValue],surface.bounds.size.height-[pill[1]doubleValue]-h,w,h);island.cornerRadius=MIN(w,h)/2;
        }
        [CATransaction commit];return;
    }
    if([op isEqual:@"compare"]){
        NSArray *ids=arr(a[@"ids"]);
        if(ids.count!=2 || [ids.firstObject isEqual:ids.lastObject]){
            done(marsError(@"Select two different images."));return;
        }
        dispatch_async(work,^{
            compareImages(media(ids[0]),media(ids[1]),NO,done);
        });
        return;
    }
    // Only this window can delete. Agents go through route(), which has no such operation.
    if([op isEqual:@"delete"]){
        NSArray *ids=arr(a[@"ids"]);
        dispatch_async(work,^{
            Dict result=deleteMedia(ids);
            mainq(^{
                if(selected&&[result[@"deleted"]containsObject:selected]){
                    [player pause];resetSeeks();[player replaceCurrentItemWithPlayerItem:nil];selected=nil;layer.hidden=YES;
                }
                emitUI(@{@"deleted":result[@"deleted"],@"refresh":@YES});done(result);
            });
        });
        return;
    }
    if([op isEqual:@"copy"]||[op isEqual:@"drag"]){
        Dict item=media(a[@"id"]);if(!item){done(marsError(@"Cannot find this file."));return;}
        NSURL *url=file(item[@"path"]);
        if([op isEqual:@"copy"]){[NSPasteboard.generalPasteboard clearContents];[NSPasteboard.generalPasteboard writeObjects:@[url]];}
        else if(NSApp.currentEvent){
            NSDraggingItem *drag=[[NSDraggingItem alloc]initWithPasteboardWriter:url];
            NSPoint p=[web convertPoint:win.mouseLocationOutsideOfEventStream fromView:nil];
            [drag setDraggingFrame:NSMakeRect(p.x-22,p.y-16,44,32) contents:[NSWorkspace.sharedWorkspace iconForFile:url.path]];
            [web beginDraggingSessionWithItems:@[drag] event:NSApp.currentEvent source:self];
        }
        done(@{});return;
    }
    if([op isEqual:@"import"]){
        NSOpenPanel *panel=[NSOpenPanel openPanel];panel.allowsMultipleSelection=YES;
        panel.allowedContentTypes=@[UTTypeImage,UTTypeMovie,UTTypeAudio];
        [panel beginSheetModalForWindow:win completionHandler:^(NSModalResponse response){
            NSArray *urls=response==NSModalResponseOK?panel.URLs:@[];
            dispatch_async(work,^{
                NSMutableArray *items=[NSMutableArray array];for(NSURL *u in urls){Dict m=importURL(u);if(m[@"error"]){done(m);return;}[items addObject:m];}
                mainq(^{done(@{@"items":items});if(items.count==1)present(items.firstObject,YES,0);emitUI(@{@"refresh":@YES});});
            });
        }];return;
    }
    route(op,a,done);
}
-(void)application:(NSApplication *)app openURLs:(NSArray<NSURL *> *)urls{
    for(NSURL *url in urls)if(url.isFileURL)playback(@{@"path":url.path},^(Dict m){if(m[@"error"])emitUI(m);});
}
-(void)applicationWillTerminate:(NSNotification *)n{closeBrowser();}
-(BOOL)applicationShouldHandleReopen:(NSApplication *)app hasVisibleWindows:(BOOL)visible{front();return YES;}
-(void)userNotificationCenter:(UNUserNotificationCenter *)center willPresentNotification:(UNNotification *)n withCompletionHandler:(void (^)(UNNotificationPresentationOptions))cb{
    cb(UNNotificationPresentationOptionBanner|UNNotificationPresentationOptionSound);
}
-(void)applicationDidFinishLaunching:(NSNotification *)notification{
    self.tasks=[NSHashTable hashTableWithOptions:NSPointerFunctionsStrongMemory];
    win=[[MarsWindow alloc]initWithContentRect:NSMakeRect(0,0,1180,760) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskFullSizeContentView|NSWindowStyleMaskResizable|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    win.title=@"Mars";win.titleVisibility=NSWindowTitleHidden;win.titlebarAppearsTransparent=YES;win.releasedWhenClosed=NO;win.minSize=NSMakeSize(390,480);
    for(NSNumber *k in @[@(NSWindowCloseButton),@(NSWindowMiniaturizeButton),@(NSWindowZoomButton)])[win standardWindowButton:k.integerValue].hidden=YES;
    [win center];[win setFrameAutosaveName:@"Mars"];
    [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskLeftMouseDown handler:^NSEvent *(NSEvent *event){
        if(event.window==win && event.locationInWindow.y>web.bounds.size.height-52 && event.locationInWindow.x>390 && event.locationInWindow.x<web.bounds.size.width-290 && permissions.count==0){[win performWindowDragWithEvent:event];return nil;}return event;
    }];
    win.backgroundColor=[NSColor colorWithWhite:.02 alpha:1];
    WKWebViewConfiguration *cfg=[WKWebViewConfiguration new];[cfg.userContentController addScriptMessageHandler:self name:@"mars"];
    [cfg setURLSchemeHandler:self forURLScheme:@"mars-file"];
    NSView *holder=win.contentView;web=[[WKWebView alloc]initWithFrame:holder.bounds configuration:cfg];
    web.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;web.navigationDelegate=self;
    [holder addSubview:web];
    [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent *(NSEvent *event){
        if(event.window==win && (event.modifierFlags&NSEventModifierFlagCommand)){
            Dict shortcuts=@{@"c":@"copy:",@"v":@"paste:",@"x":@"cut:",@"a":@"selectAll:",@"z":@"undo:"};
            Str sel=shortcuts[event.charactersIgnoringModifiers.lowercaseString?:@""];
            if([sel isEqual:@"selectAll:"])emitUI(@{@"selectAll":@YES});
            if(sel&&[NSApp sendAction:NSSelectorFromString(sel) to:nil from:web])return nil;
        }
        return event;
    }];surface=[[MediaView alloc]initWithFrame:NSZeroRect];surface.wantsLayer=YES;[holder addSubview:surface];
    player=[AVPlayer new];layer=[AVPlayerLayer playerLayerWithPlayer:player];[surface.layer addSublayer:layer];
    island=[CALayer layer];island.backgroundColor=NSColor.blackColor.CGColor;island.hidden=YES;[surface.layer addSublayer:island];
    [NSNotificationCenter.defaultCenter addObserverForName:AVPlayerItemDidPlayToEndTimeNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *n){
        if(looped && !seeking && !seekScheduled && n.object==player.currentItem){seekLatest(kCMTimeZero);[player play];}
    }];
    __block Dict lastClock=nil;
    self.observer=[NSTimer scheduledTimerWithTimeInterval:.15 repeats:YES block:^(NSTimer *timer){
        if(!player.currentItem||!win.visible||!loaded){lastClock=nil;return;}
        double duration=CMTimeGetSeconds(player.currentItem.duration),pos=CMTimeGetSeconds(player.currentTime);
        CGSize picture=player.currentItem.presentationSize;
        Dict clock=@{@"width":@(picture.width),@"height":@(picture.height),@"id":selected?:@"",@"playing":@(player.rate!=0),@"duration":@(isfinite(duration)?duration:0),@"time":@(isfinite(pos)?pos:0),@"error":player.currentItem.error.localizedDescription?:@""};
        if(![lastClock isEqual:clock]){
            lastClock=clock;
            emitUI(@{@"playback":clock});
        }
    }];
    UNUserNotificationCenter.currentNotificationCenter.delegate=self;
    if(!headless){front();ensureScreenListing();}
    dispatch_semaphore_signal(gate());
    [UNUserNotificationCenter.currentNotificationCenter requestAuthorizationWithOptions:UNAuthorizationOptionAlert|UNAuthorizationOptionSound completionHandler:^(BOOL g,NSError *e){}];
}
@end
int mars_main(void){
    @autoreleasepool{
        [NSApplication sharedApplication];[NSApp setActivationPolicy:headless?NSApplicationActivationPolicyAccessory:NSApplicationActivationPolicyRegular];
        work=dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0);
        encodes=dispatch_queue_create("mars.webp",DISPATCH_QUEUE_CONCURRENT);
        scans=dispatch_queue_create("mars.analysis",DISPATCH_QUEUE_SERIAL);
        globalFrames=dispatch_semaphore_create(MAX(12,2*(long)NSProcessInfo.processInfo.activeProcessorCount));ctx=[CIContext contextWithOptions:@{kCIContextCacheIntermediates:@NO}];
        events=[EKEventStore new];cancelled=[NSMutableSet set];
        jobs=[NSMutableDictionary dictionary];requests=[NSMutableDictionary dictionary];permissions=[NSMutableDictionary dictionary];grants=[NSMutableDictionary dictionary];recorders=[NSMutableDictionary dictionary];speechTasks=[NSMutableDictionary dictionary];pending=[NSMutableArray array];recentKeys=[NSMutableArray array];
        libraryInit();tidyNames();sweepProfiles();sessionPolicies=[NSMutableDictionary dictionary];ensureTerminalPolicy();
        Host *host=[Host new];NSApp.delegate=host;[NSApp run];[host description];return 0;
    }
}

static void startUI(void){
    uiStarted=YES;
    Str ui=join(NSBundle.mainBundle.resourcePath,@"ui");
    [web loadFileURL:file(join(ui,@"index.html")) allowingReadAccessToURL:file(ui)];
}
