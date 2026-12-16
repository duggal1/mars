#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreImage/CoreImage.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <Speech/Speech.h>
#import <Vision/Vision.h>
#import <UserNotifications/UserNotifications.h>
#import <EventKit/EventKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <QuartzCore/QuartzCore.h>
#import <ImageIO/ImageIO.h>
#import <webp/encode.h>
#import <sqlite3.h>
#import <sys/stat.h>
#import <fcntl.h>
#import <unistd.h>
#import <string.h>
#import <AudioToolbox/AudioToolbox.h>
#import <sys/un.h>
#import <sys/socket.h>
#import <libproc.h>
#import <crt_externs.h>
#import <poll.h>
#import <spawn.h>
#import "signals.h"

typedef NSDictionary *Dict;
typedef NSString *Str;
typedef void (^Reply)(Dict);
static NSWindow *win;
static WKWebView *web;
static AVPlayer *player;
static AVPlayerLayer *layer;
static CALayer *island;
static NSView *surface;
static BOOL looped,loaded;
static Str selected,root,cache,support;
static NSMutableArray *pending;
static NSMutableDictionary *jobs,*requests,*permissions,*recorders;
static dispatch_queue_t work,encodes,scans;
static dispatch_semaphore_t globalFrames;
static int64_t reservation;
static sqlite3 *db;
static CIContext *ctx;
static EKEventStore *events;
static dispatch_semaphore_t ready;
static NSString *uuid(void){return NSUUID.UUID.UUIDString.lowercaseString;}
static Dict marsError(Str s){return @{@"error":s?:@"Operation failed. Check permissions and retry."};}
static Str str(id v){return [v isKindOfClass:NSString.class]?v:@"";}
static NSArray *arr(id v){return [v isKindOfClass:NSArray.class]?v:@[];}
static void mainq(dispatch_block_t f){dispatch_async(dispatch_get_main_queue(),f);}
static void later(double t,dispatch_block_t f){dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(t*NSEC_PER_SEC)),dispatch_get_main_queue(),f);}
static double bounded(double x,double lo,double hi){return isfinite(x)?MIN(MAX(x,lo),hi):lo;}
static NSData *json(id d){return [NSJSONSerialization dataWithJSONObject:d options:0 error:nil];}
static id parse(NSData *d){return d?[NSJSONSerialization JSONObjectWithData:d options:0 error:nil]:nil;}
static Str join(Str base,Str part){return [base stringByAppendingPathComponent:part];}
static NSURL *file(Str path){return [NSURL fileURLWithPath:path];}
static NSFileManager *fm(void){return NSFileManager.defaultManager;}
static void mkdirs(Str path){[fm() createDirectoryAtPath:path withIntermediateDirectories:YES attributes:@{NSFilePosixPermissions:@0700} error:nil];}
static void emitUI(Dict msg){
    if(!NSThread.isMainThread){mainq(^{emitUI(msg);});return;}
    if(!loaded){if(pending.count<256)[pending addObject:msg];return;}
    [web callAsyncJavaScript:@"window.receive(message)" arguments:@{@"message":msg} inFrame:nil inContentWorld:WKContentWorld.pageWorld completionHandler:nil];
}
static BOOL headless,uiStarted;
static void startUI(void);
void mars_headless(int on){headless=on;}
// Agents run Mars headless: no window, no Dock icon, no web UI. The first thing that must be shown to the user brings it up.
static void front(void){
    if(headless){headless=NO;[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];}
    if(!uiStarted)startUI();
    [win makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];
}
static BOOL show(Dict a){return !a[@"show"]||[a[@"show"] boolValue];}
static void route(Str op,Dict a,Reply done);
static void present(Dict item,BOOL play,double t);
static Dict startJob(Str kind){
    Str key=uuid();
    Dict j=@{@"id":key,@"kind":kind,@"state":@"running",@"start":@(NSDate.date.timeIntervalSince1970)};
    if(jobs.count>200){
        for(Str k in jobs.allKeys)if(![jobs[k][@"state"] isEqual:@"running"]){[jobs removeObjectForKey:k];break;}
    }
    jobs[key]=j;emitUI(@{@"job":j});return j;
}
static void finish(Dict j,Dict out){
    mainq(^{
        NSMutableDictionary *next=[j mutableCopy];
        [next addEntriesFromDictionary:out];next[@"state"]=out[@"error"]?@"failed":@"ready";
        jobs[j[@"id"]]=next;
        NSMutableDictionary *notify=[next mutableCopy];[notify removeObjectForKey:@"timeline"];
        emitUI(@{@"job":notify});emitUI(@{@"refresh":@YES});
    });
}
// Anything that can be stopped through its job.
@protocol MarsRecorder <NSObject>
-(void)stop;
@end
#include "Library.inc"
#include "Capture.inc"
#include "Excerpt.inc"
#include "Analysis.inc"
#include "Actions.inc"
#include "Policy.inc"
#include "Host.inc"
