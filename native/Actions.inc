static NSMutableDictionary *localTimers;
static void fireLocal(Str key,Str label,Str kind){
    [localTimers removeObjectForKey:key];
    [[NSSound soundNamed:@"Glass"]play];front();
    emitUI(@{@"notice":[NSString stringWithFormat:@"%@: %@",[kind isEqual:@"alarm"]?@"Alarm":@"Timer done",label]});
}
static void scheduleAction(Dict a,Reply done){
    Str action=str(a[@"action"]),key=str(a[@"id"]),kind=str(a[@"kind"]),label=str(a[@"label"]);
    if(!label.length)label=kind.capitalizedString;
    UNUserNotificationCenter *center=UNUserNotificationCenter.currentNotificationCenter;
    if(!localTimers)localTimers=[NSMutableDictionary dictionary];
    if([action isEqual:@"list"]){
        [center getPendingNotificationRequestsWithCompletionHandler:^(NSArray<UNNotificationRequest *> *list){
            NSMutableArray *rows=[NSMutableArray array];
            for(Str k in localTimers.allKeys){NSMutableDictionary *m=[localTimers[k][@"info"]mutableCopy];m[@"id"]=k;[rows addObject:m];}
            for(UNNotificationRequest *r in list){
                NSMutableDictionary *m=[r.content.userInfo mutableCopy];
                if(m[@"due"]){m[@"id"]=r.identifier;m[@"label"]=r.content.title;[rows addObject:m];}
            }
            done(@{@"items":[rows sortedArrayUsingDescriptors:@[[NSSortDescriptor sortDescriptorWithKey:@"due" ascending:YES]]]});
        }];return;
    }
    if([action isEqual:@"cancel"]){
        if(!key.length){done(marsError(@"Specify the timer or alarm ID."));return;}
        NSTimer *t=localTimers[key][@"timer"];[t invalidate];[localTimers removeObjectForKey:key];
        [center removePendingNotificationRequestsWithIdentifiers:@[key]];
        [center removeDeliveredNotificationsWithIdentifiers:@[key]];
        done(@{@"cancelled":key});return;
    }
    BOOL snooze=[action isEqual:@"snooze"];
    double secs=[a[@"seconds"]doubleValue];
    NSDate *date=snooze||[kind isEqual:@"timer"]?[NSDate dateWithTimeIntervalSinceNow:secs]:[[NSISO8601DateFormatter new]dateFromString:str(a[@"at"])];
    if(!date||date.timeIntervalSinceNow<.05){done(marsError(@"Choose a future time or positive duration."));return;}
    if([kind isEqual:@"reminder"]){
        [events requestFullAccessToRemindersWithCompletion:^(BOOL granted,NSError *e){mainq(^{
            if(!granted){done(marsError(@"Allow Reminders access in System Settings."));return;}
            EKReminder *r=[EKReminder reminderWithEventStore:events];
            r.title=label;r.calendar=events.defaultCalendarForNewReminders;
            if(!r.calendar){done(marsError(@"Set a default list in Reminders."));return;}
            r.dueDateComponents=[NSCalendar.currentCalendar components:NSCalendarUnitYear|NSCalendarUnitMonth|NSCalendarUnitDay|NSCalendarUnitHour|NSCalendarUnitMinute|NSCalendarUnitSecond fromDate:date];
            [r addAlarm:[EKAlarm alarmWithAbsoluteDate:date]];NSError *failure=nil;
            BOOL saved=[events saveReminder:r commit:YES error:&failure];
            done(saved?@{@"backend":@"Apple Reminders",@"id":r.calendarItemIdentifier,@"due":@(date.timeIntervalSince1970)}:marsError(failure.localizedDescription));
        });}];return;
    }
    [center requestAuthorizationWithOptions:UNAuthorizationOptionAlert|UNAuthorizationOptionSound completionHandler:^(BOOL granted,NSError *e){
        if(!granted){
            // macOS notifications are off for Mars. The timer still works: Mars itself rings and raises its window.
            mainq(^{
                Str id2=snooze&&key.length?key:uuid();
                NSTimer *t=[NSTimer scheduledTimerWithTimeInterval:MAX(.1,date.timeIntervalSinceNow) repeats:NO block:^(NSTimer *x){fireLocal(id2,label,kind);}];
                localTimers[id2]=@{@"timer":t,@"info":@{@"due":@(date.timeIntervalSince1970),@"kind":kind,@"label":label}};
                done(@{@"backend":@"Mars in-app timer",@"id":id2,@"due":@(date.timeIntervalSince1970),@"note":@"Notifications are off for Mars. It will play a sound and raise its window. Enable Mars in System Settings, Notifications, for banners."});
            });
            return;
        }
        Str identifier=snooze&&key.length?key:uuid();
        UNMutableNotificationContent *content=[UNMutableNotificationContent new];content.title=label;
        content.body=[kind isEqual:@"alarm"]?@"Alarm":@"Time is up";content.sound=UNNotificationSound.defaultSound;
        content.userInfo=@{@"due":@(date.timeIntervalSince1970),@"kind":kind};
        UNTimeIntervalNotificationTrigger *trigger=[UNTimeIntervalNotificationTrigger triggerWithTimeInterval:MAX(.1,date.timeIntervalSinceNow) repeats:NO];
        [center addNotificationRequest:[UNNotificationRequest requestWithIdentifier:identifier content:content trigger:trigger] withCompletionHandler:^(NSError *failure){
            done(failure?marsError(failure.localizedDescription):@{@"backend":@"Mars notification",@"id":identifier,@"due":@(date.timeIntervalSince1970)});
        }];
    }];
}
// Main queue only. While a seek is in flight, keep just the latest scrub target.
static NSUInteger seekGeneration;
static BOOL seeking,seekScheduled;
static CMTime desiredTime;
static void resetSeeks(void){
    seekGeneration++;
    seeking=NO;seekScheduled=NO;
    [player.currentItem cancelPendingSeeks];
}
static void seekLatest(CMTime target){
    if(!player.currentItem)return;
    desiredTime=target;
    if(seeking)return;
    seeking=YES;
    NSUInteger generation=seekGeneration;
    [player seekToTime:target toleranceBefore:kCMTimeZero toleranceAfter:kCMTimeZero
        completionHandler:^(BOOL finished){
            mainq(^{
                if(generation!=seekGeneration)return;
                seeking=NO;
                if(CMTimeCompare(target,desiredTime)!=0)seekLatest(desiredTime);
            });
        }];
}

static void scrub(CMTime target){
    if(!player.currentItem)return;
    desiredTime=target;
    if(seeking || seekScheduled)return;
    seekScheduled=YES;
    NSUInteger generation=seekGeneration;
    mainq(^{
        if(generation!=seekGeneration)return;
        seekScheduled=NO;
        seekLatest(desiredTime);
    });
}

static void present(Dict item,BOOL play,double t){
    static NSArray *selectedVersion;
    BOOL image=[item[@"kind"]isEqual:@"image"];
    NSArray *version=image?nil:fileVersion(item[@"path"]);
    BOOL same=[selected isEqual:item[@"id"]];
    BOOL reuse=same && [version isEqual:selectedVersion] && player.currentItem &&
        player.currentItem.status==AVPlayerItemStatusReadyToPlay;
    [player pause];
    resetSeeks();
    if(!same)layer.hidden=YES;
    selected=item[@"id"];selectedVersion=version;looped=NO;
    if(!image){
        if(!reuse){
            AVPlayerItem *pi=[AVPlayerItem playerItemWithURL:file(item[@"path"])];
            [player replaceCurrentItemWithPlayerItem:pi];
        }
        if(reuse || t>0)seekLatest(CMTimeMakeWithSeconds(MAX(0,t),60000));
        if(play)[player playImmediatelyAtRate:1];
    }else [player replaceCurrentItemWithPlayerItem:nil];
    front();emitUI(@{@"present":item});
}
static void playback(Dict a,Reply done){
    Str action=a[@"action"];
    if([action isEqual:@"rate"]){
        float rate=bounded([a[@"rate"]floatValue],.25,2.);
        [player playImmediatelyAtRate:rate];done(@{@"rate":@(rate)});return;
    }
    if([action isEqual:@"pause"]){[player pause];done(@{});return;}
    if([action isEqual:@"volume"]){player.volume=bounded([a[@"volume"]floatValue],0,1);done(@{});return;}
    if([action isEqual:@"loop"]){looped=[a[@"loop"]boolValue];done(@{});return;}
    if([action isEqual:@"seek"]){scrub(CMTimeMakeWithSeconds(MAX(0,[a[@"time"]doubleValue]),60000));done(@{});return;}
    if([action isEqual:@"step"]){[player pause];resetSeeks();[player.currentItem stepByCount:[a[@"delta"]intValue]];done(@{});return;}
    if(!a[@"id"]&&!a[@"path"]&&selected){
        if(!seeking && !seekScheduled && CMTimeCompare(player.currentTime,player.currentItem.duration)>=0)seekLatest(kCMTimeZero);
        [player play];done(@{});return;
    }
    dispatch_async(work,^{
        Dict item=a[@"path"]?importURL(file(str(a[@"path"]))):media(a[@"id"]);
        mainq(^{
            if(!item||item[@"error"]){done(item?:unavailable(a[@"id"]));return;}
            present(item,![action isEqual:@"show"],[a[@"time"]doubleValue]);
            done(item);emitUI(@{@"refresh":@YES});
        });
    });
}
static void route(Str op,Dict a,Reply done){
    if([op isEqual:@"library"]){
        if([a[@"action"]isEqual:@"sources"]){sourceList(done);return;}
        if([a[@"action"]isEqual:@"reveal"]){
            Dict item=media(a[@"id"]);if(a[@"id"]&&!item){done(unavailable(a[@"id"]));return;}
            [NSWorkspace.sharedWorkspace activateFileViewerSelectingURLs:@[file(item?item[@"path"]:root)]];done(@{});return;
        }
        dispatch_async(work,^{done(@{@"items":queryMedia(a),@"folder":root});});return;
    }
    if([op isEqual:@"rename"]){
        dispatch_async(work,^{
            Dict r=renameMedia(arr(a[@"ids"]),arr(a[@"names"]));
            if(r[@"items"])emitUI(@{@"renamed":r[@"items"],@"refresh":@YES});
            done(r);
        });return;
    }
    if([op isEqual:@"capture"]||[op isEqual:@"record"]){capture(a,[op isEqual:@"record"],done);return;}
    if([op isEqual:@"present"]){playback(a,done);return;}
    if([op isEqual:@"schedule"]){scheduleAction(a,done);return;}
    if([op isEqual:@"job"]){
        Str k=str(a[@"id"]);Dict j=jobs[k];
        if([a[@"action"]isEqual:@"list"]){done(@{@"items":jobs.allValues});return;}
        if(!j){done(marsError(@"Job not found in this session."));return;}
        if([a[@"action"]isEqual:@"stop"]||[a[@"action"]isEqual:@"cancel"]){
            for(id<MarsRecorder> s in recorders[k])[s stop];
            @synchronized(cancelled){[cancelled addObject:k];}
            if(speechTasks[k])finishSpeech(j,marsError(@"Speech recognition cancelled."));
        }
        done(j);return;
    }
    if([op isEqual:@"inspect"]){
        if(str(a[@"id"]).length&&str(a[@"path"]).length){done(marsFail(@"MARS_INVALID_ARGUMENT",@"Pass id or path, not both.",NO,@"none"));return;}
        // A local path is imported headlessly: no window, no focus change. The reply carries
        // the new library ID as asset so later calls can pass id instead.
        if(str(a[@"path"]).length&&!a[@"id"]){
            Str p=str(a[@"path"]);
            dispatch_async(work,^{
                Dict m=importURL(file(p));
                mainq(^{
                    if(!m||m[@"error"]){done(m?:marsError(@"Cannot import that file."));return;}
                    emitUI(@{@"refresh":@YES});
                    NSMutableDictionary *b=[a mutableCopy];[b removeObjectForKey:@"path"];b[@"id"]=m[@"id"];
                    route(op,b,^(Dict r){
                        if(r[@"error"]||r[@"asset"]){done(r);return;}
                        NSMutableDictionary *o=[r mutableCopy];o[@"asset"]=m[@"id"];o[@"name"]=m[@"name"];done(o);
                    });
                });
            });return;
        }
        Dict m=media(a[@"id"]);if(!m){done(unavailable(a[@"id"]));return;}
        if([a[@"mode"]isEqual:@"index"]||[a[@"mode"]isEqual:@"speech"]){
            Dict j=startJob(a[@"mode"]);done(j);
            if([a[@"mode"]isEqual:@"speech"])transcribe(m,j);
            else dispatch_async(scans,^{@autoreleasepool{finish(j,indexMedia(m,j[@"id"]));}});
        }else dispatch_async(work,^{@autoreleasepool{
            Dict result=readEvidence(m,a);
            // Renaming moves the file but preserves the library ID. Resolve that ID again
            // only on failure, so successful inspections keep their existing fast path.
            if(result[@"error"]){
                Dict current=media(m[@"id"]);
                if(current&&![current[@"path"]isEqual:m[@"path"]])result=readEvidence(current,a);
            }
            done(result);
        }});
        return;
    }
    if([op isEqual:@"compose"]){
        dispatch_async(work,^{@autoreleasepool{
            NSMutableArray *items=[NSMutableArray array];
            for(Str k in arr(a[@"ids"])){Dict m=media(k);if(!m){done(unavailable(k));return;}[items addObject:m];}
            Str mode=str(a[@"mode"]).length?a[@"mode"]:@"grid";
            if(![@[@"grid",@"split",@"diff",@"overlay"]containsObject:mode]){done(marsError(@"Unknown layout."));return;}
            Dict result=sheet(items,mode,[mode isEqual:@"split"]?2:[a[@"columns"]intValue],NO);
            mainq(^{if(!result[@"error"]&&show(a))present(result,NO,0);emitUI(@{@"refresh":@YES});done(result);});
        }});return;
    }
    done(marsError(@"Unknown Mars operation. Run mars tools."));
}
