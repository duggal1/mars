// Drives the production capture path with a real hidden Chrome, a temporary library and a local page.
#import "../benchmarks/fixture.h"
#import <pwd.h>

#define CHECK(ok,...) do{if(!(ok)){fprintf(stderr,"tests/web.m:%d failed: %s\n  %s\n",__LINE__,#ok,[[NSString stringWithFormat:__VA_ARGS__]UTF8String]);exit(1);}}while(0)
static Str site;
static BOOL disturbed;

static void spin(double t){[NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:t]];}
// Fails if the hidden browser ever becomes frontmost or puts a window on screen.
static void watchScreen(void){
    pid_t group=activePages.anyObject.chrome.pid;
    if(group<=0)return;
    pid_t front=NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier;
    if(front==getpid()||getpgid(front)==group)disturbed=YES;
    NSArray *windows=CFBridgingRelease(CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly,kCGNullWindowID));
    for(Dict w in windows){
        pid_t owner=[w[(__bridge id)kCGWindowOwnerPID]intValue];
        if(owner==getpid()||getpgid(owner)==group)disturbed=YES;
    }
}
static Dict until(Dict (^ready)(void),double limit){
    double end=CACurrentMediaTime()+limit;
    while(CACurrentMediaTime()<end){
        @autoreleasepool{spin(.05);watchScreen();Dict r=ready();if(r)return r;}
    }
    return nil;
}
static Dict call(Str op,Dict args){
    __block Dict result=nil;NSMutableDictionary *a=[args mutableCopy];a[@"show"]=@NO;
    route(op,a,^(Dict r){result=r;});
    Dict out=until(^Dict{return result;},60);CHECK(out,@"%@ never answered",op);return out;
}
static Dict finished(Dict job,double limit){
    CHECK(job[@"id"],@"%@",job);
    Dict out=until(^Dict{Dict j=jobs[job[@"id"]];return [j[@"state"]isEqual:@"running"]?nil:j;},limit);
    CHECK(out,@"job did not finish");return out;
}
static Str local(Str name){return [site stringByAppendingString:name];}
static void clean(pid_t group){
    CHECK(!activePages.count&&!recorders.count,@"state was not released");
    CHECK(group<=0||(kill(-group,0)&&errno==ESRCH),@"browser processes are still running");
    for(Str name in [fm() contentsOfDirectoryAtPath:cache error:nil])CHECK(![name hasPrefix:@"web-"],@"profile left behind: %@",name);
    for(Str name in [fm() contentsOfDirectoryAtPath:root error:nil])CHECK(![name hasSuffix:@".partial.mp4"],@"partial file left behind");
}
static void sameColor(CGImageRef image,size_t x,size_t y,uint32_t rgb,int tolerance){
    CGContextRef c=renderedImage(image);CHECK(c,@"no image");
    uint32_t got=((uint32_t *)CGBitmapContextGetData(c))[y*CGImageGetWidth(image)+x]&0xffffff;CGContextRelease(c);
    for(int shift=0;shift<24;shift+=8)
        CHECK(abs((int)(got>>shift&255)-(int)(rgb>>shift&255))<=tolerance,@"pixel %06x, expected %06x",got,rgb);
}

static void validation(void){
    for(Str bad in @[@"",@"example.com",@"file:///etc/passwd",@"chrome://settings",@"javascript:alert(1)",@"data:text/html,x",@"https://user:pass@example.com",@"https://",@"ftp://example.com"])
        CHECK([call(@"record",@{@"url":bad})[@"code"]isEqual:@"MARS_URL_NOT_ALLOWED"],@"%@ was accepted",bad);
    Str ok=local(@"static.html");
    for(Dict bad in @[@{@"source":@"display:1"},@{@"sources":@[@"display:1"]},@{@"system_audio":@YES},@{@"count":@2},@{@"width":@10},@{@"height":@9000},@{@"scale":@3}]){
        NSMutableDictionary *a=[bad mutableCopy];a[@"url"]=ok;
        CHECK([call(@"record",a)[@"code"]isEqual:@"MARS_INVALID_ARGUMENT"],@"accepted %@",bad);
    }
    CHECK([call(@"capture",@{@"url":ok,@"scroll":@YES})[@"code"]isEqual:@"MARS_INVALID_ARGUMENT"],@"capture accepted scroll");
    for(NSNumber *count in @[@0,@(-1),@1001])CHECK([call(@"capture",@{@"url":ok,@"count":count})[@"code"]isEqual:@"MARS_INVALID_ARGUMENT"],@"accepted invalid count %@",count);
    CHECK([webName(webURL(@"https://example.com/a/b?token=secret"),@"mp4")isEqual:@"example.com.mp4"],@"name leaked the path");
    clean(0);
}
// The same entry point that Claude Code and Codex reach, with a credential in a temporary home folder.
static Dict agent(Str op,Dict args){
    __block Dict result=nil;
    external(@{@"op":op,@"client":@"claude",@"token":secretFor(@"claude",YES),@"args":args},^(Dict r){result=r;});
    Dict out=until(^Dict{return result;},60);CHECK(out,@"%@ never answered",op);return out;
}
static void grantChecks(void){
    CHECK(![NSHomeDirectory()isEqual:@(getpwuid(getuid())->pw_dir)],@"refusing to use the real home folder");
    Dict args=@{@"url":local(@"static.html"),@"width":@640,@"height":@480,@"scale":@1};
    storePolicy(@"claude",@[@"screen_capture",@"screen_recording"],NO);
    for(Str op in @[@"capture",@"record"])CHECK([agent(op,args)[@"code"]isEqual:@"MARS_SCOPE_NOT_AUTHORIZED"],@"%@ ran without web_capture",op);
    Dict batch=@{@"urls":@[local(@"static.html"),local(@"private")],@"cookies":@[@"session=test=="],@"wait_for":@"#ready",@"wait_timeout_ms":@3500,@"full_page":@YES,@"width":@640};
    CHECK([agent(@"capture",batch)[@"code"]isEqual:@"MARS_SCOPE_NOT_AUTHORIZED"],@"batch bypassed web grant");
    storePolicy(@"claude",@[@"web_capture"],NO);
    Dict mixed=@{@"urls":@[local(@"private"),@"https://example.com"],@"cookies":@[@"session=test=="]};
    CHECK([agent(@"capture",mixed)[@"code"]isEqual:@"MARS_INVALID_ARGUMENT"],@"accepted cross-origin cookie batch");
    Dict result=agent(@"capture",batch);
    Dict ok=arr(result[@"items"]).firstObject,bad=arr(result[@"errors"]).firstObject;
    CHECK([ok[@"index"]isEqual:@1]&&[ok[@"height"]isEqual:@5400]&&[bad[@"index"]isEqual:@0]&&[bad[@"code"]isEqual:@"MARS_CAPTURE_TIMEOUT"],@"batch: %@",result);
    CHECK(![result.description containsString:@"test=="],@"cookie leaked");
    clean(0);
    CHECK([agent(@"capture",@{})[@"code"]isEqual:@"MARS_SCOPE_NOT_AUTHORIZED"],@"web_capture allowed the screen");
    Dict shot=agent(@"capture",args);
    CHECK([arr(shot[@"items"]).firstObject[@"width"]intValue]==640,@"%@",shot);
    CHECK(!uiStarted,@"an agent call opened the Mars window");
    clean(0);
}
static void screenshots(void){
    Dict shot=call(@"capture",@{@"url":local(@"static.html")});Dict item=arr(shot[@"items"]).firstObject;
    CHECK([item[@"width"]intValue]==2880&&[item[@"height"]intValue]==1800,@"%@",shot);
    CHECK([arr(shot[@"_images"])count]==1&&!item[@"thumbnail"],@"preview missing");
    CHECK([item[@"source"]hasPrefix:@"web:127.0.0.1:"],@"%@",item);
    CGImageRef image=readFrame(item,0,NULL,0);sameColor(image,1500,1500,0x2060c0,1);CGImageRelease(image);
    Dict burst=agent(@"capture",@{@"url":local(@"static.html"),@"height":@1000,@"scale":@2,@"count":@2,@"show":@NO,@"deadline_ms":@30000});
    NSArray *frames=arr(burst[@"items"]);
    CHECK(frames.count==2&&[burst[@"requested"]intValue]==2&&[burst[@"partial"]isEqual:@NO]&&[burst[@"dropped"]intValue]==0,@"burst: %@",burst);
    CHECK(![frames[0][@"id"]isEqual:frames[1][@"id"]]&&![frames[0][@"path"]isEqual:frames[1][@"path"]],@"duplicate files");
    for(Dict f in frames){
        CHECK([f[@"width"]intValue]==2880&&[f[@"height"]intValue]==2000&&media(f[@"id"]),@"invalid frame %@",f);
    }
    CHECK(arr(burst[@"_images"]).count==1,@"burst preview missing");
    clean(0);
    Dict shortDeadline=call(@"capture",@{@"url":local(@"static.html"),@"deadline_ms":@100});
    CHECK([shortDeadline[@"code"]isEqual:@"MARS_CAPTURE_TIMEOUT"],@"deadline not enforced: %@",shortDeadline);
    clean(0);
    Dict same=call(@"capture",@{@"url":local(@"static.html"),@"compare_to":item[@"id"]});
    CHECK([same[@"diff"][@"changed"]isEqual:@NO],@"%@",same[@"diff"]);
    Dict phone=arr(call(@"capture",@{@"url":local(@"dialog.html"),@"width":@390,@"height":@844})[@"items"]).firstObject;
    CHECK([phone[@"width"]intValue]==780&&[phone[@"height"]intValue]==1688,@"%@",phone);
    Dict failure=call(@"capture",@{@"url":@"http://mars-does-not-exist.invalid/"});
    CHECK([failure[@"code"]isEqual:@"MARS_PAGE_LOAD_FAILED"],@"%@",failure);
    clean(0);
}
static Dict recording(Str name,double seconds,BOOL scroll,double minimum){
    Dict job=call(@"record",@{@"url":local(name),@"seconds":@(seconds),@"scroll":@(scroll)});
    // A second web job runs alongside the first instead of being rejected.
    Dict second=call(@"record",@{@"url":local(name),@"seconds":@.5});
    CHECK(second[@"id"]&&!second[@"error"],@"%@",second);
    Dict parallel=finished(second,45);CHECK(arr(parallel[@"items"]).count==1,@"%@",parallel);
    until(^Dict{return activePages.anyObject.chrome.pid>0?@{}:nil;},10);pid_t group=activePages.anyObject.chrome.pid;
    Dict out=finished(job,seconds+45),item=arr(out[@"items"]).firstObject;CHECK(item,@"%@",out);
    double length=[item[@"seconds"]doubleValue],fps=[item[@"frames"]intValue]/length;
    printf("%s: %d x %d, %.2f s, %.1f fps, %d dropped, %.1f MB\n",name.UTF8String,[item[@"width"]intValue],[item[@"height"]intValue],length,fps,[item[@"dropped"]intValue],[item[@"bytes"]doubleValue]/1e6);
    CHECK([item[@"playable"]boolValue]&&[item[@"has_audio"]isEqual:@NO],@"%@",item);
    CHECK([item[@"width"]intValue]==2880&&[item[@"height"]intValue]==1800,@"%@",item);
    CHECK(fabs(length-seconds)<.1,@"length %.3f",length);
    CHECK(fps>=minimum,@"%.1f fps, needed %.1f",fps,minimum);
    clean(group);return item;
}
static void recordings(double seconds,double minimum){
    Dict moving=recording(@"moving.html",seconds,YES,minimum);
    double actual=0;CGImageRef a=readFrame(moving,.5,&actual,0),b=readFrame(moving,seconds-.5,&actual,0);
    Dict change=difference(a,b,@"first",NO);CHECK([change[@"diff"][@"pixels"]intValue]>10000,@"the page did not move");
    CGImageRelease(a);CGImageRelease(b);
    Dict still=recording(@"static.html",3,NO,0);
    CGImageRef image=readFrame(still,2.5,&actual,0);sameColor(image,1500,1500,0x2060c0,6);CGImageRelease(image);
}
static void stopping(void){
    Dict job=call(@"record",@{@"url":local(@"moving.html"),@"seconds":@60});
    CHECK(until(^Dict{return activePages.anyObject.written>30?@{}:nil;},40),@"no frames");
    pid_t group=activePages.anyObject.chrome.pid;stopAllRecordings();
    Dict item=arr(finished(job,20)[@"items"]).firstObject;
    CHECK([item[@"playable"]boolValue]&&[item[@"seconds"]doubleValue]>.2&&[item[@"seconds"]doubleValue]<30,@"%@",item);
    clean(group);
    job=call(@"record",@{@"url":local(@"moving.html")});call(@"job",@{@"id":job[@"id"],@"action":@"stop"});
    // Stopped before the page was ready: a short clip is still saved.
    Dict early=arr(finished(job,40)[@"items"]).firstObject;
    CHECK([early[@"playable"]boolValue]&&[early[@"seconds"]doubleValue]<=1.5,@"%@",jobs[job[@"id"]]);clean(0);
    job=call(@"record",@{@"url":local(@"moving.html"),@"seconds":@60});
    CHECK(until(^Dict{return activePages.anyObject.written>5?@{}:nil;},40),@"no frames");
    group=activePages.anyObject.chrome.pid;kill(-group,SIGKILL);
    CHECK([finished(job,20)[@"code"]isEqual:@"MARS_BROWSER_UNAVAILABLE"],@"%@",jobs[job[@"id"]]);clean(group);
}

// web <folder> <site> check <seconds> <minimum fps> | crash | sweep
int main(int argc,const char **argv){
    @autoreleasepool{
        assert(argc>=4);
        setvbuf(stdout,NULL,_IOLBF,0); // keep progress visible if a later check crashes
        [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
        startFixture(argv[1]);cache=join(root,@"cache");mkdirs(cache);site=@(argv[2]);
        work=dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0);
        ctx=[CIContext contextWithOptions:nil];pending=[NSMutableArray array];
        jobs=[NSMutableDictionary dictionary];recorders=[NSMutableDictionary dictionary];cancelled=[NSMutableSet set];
        requests=[NSMutableDictionary dictionary];recentKeys=[NSMutableArray array];sessionPolicies=[NSMutableDictionary dictionary];
        if(!chromePath()){puts("Google Chrome is not installed. Web capture tests skipped.");return 0;}
        if(!strcmp(argv[3],"crash")){
            call(@"record",@{@"url":local(@"moving.html"),@"seconds":@60});
            CHECK(until(^Dict{return activePages.anyObject.written>5?@{}:nil;},40),@"no frames");
            printf("%d\n",activePages.anyObject.chrome.pid);fflush(stdout);kill(getpid(),SIGKILL);
        }
        if(!strcmp(argv[3],"sweep")){
            CHECK([fm() contentsOfDirectoryAtPath:cache error:nil].count,@"the crash left no profile to sweep");
            mkdirs(join(cache,@"keep"));sweepProfiles();
            CHECK([[fm() contentsOfDirectoryAtPath:cache error:nil]isEqual:@[@"keep"]],@"sweep removed the wrong folders");
            return 0;
        }
        assert(argc==6);
        validation();grantChecks();screenshots();recordings(atof(argv[4]),atof(argv[5]));stopping();
        CHECK(!disturbed,@"the hidden browser reached the screen");
        puts("Hidden screenshots, recordings, limits, stopping and cleanup passed.");
        sqlite3_close(db);
    }
}
