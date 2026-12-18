// Persistent native authorization. Grant once, it lasts until you revoke it.
// The UI only edits policy. An authorized call never waits for the UI, a dialog or a timer.
static NSString *const PolicyKey=@"Mars.PersistentAuthorizations.v2";
static NSString *const SecretService=@"io.mars.media.client";
static NSMutableDictionary *secretCache,*sessionPolicies;
static NSArray *allCaps(void){
    return @[@"screen_capture",@"screen_recording",@"web_capture",@"system_audio",@"media_playback",@"media_library",
             @"image_compose",@"media_analysis",@"timers",@"reminders",@"files"];
}
static Dict marsFail(Str code,Str msg,BOOL retry,Str action){
    return @{@"ok":@NO,@"code":code,@"error":msg,@"retryable":@(retry),@"action":action?:@"none"};
}
// Per-client secret in a private 0600 file under Application Support. No Keychain, so nothing ever prompts.
static Str secretPath(Str client){
    Str dir=join(join(join(NSHomeDirectory(),@"Library/Application Support"),@"Mars"),@"Credentials");
    mkdirs(dir);return join(dir,client);
}
static Str secretFor(Str client,BOOL create){
    @synchronized(SecretService){
        if(!secretCache)secretCache=[NSMutableDictionary dictionary];
        if(secretCache[client])return secretCache[client];
        Str path=secretPath(client);
        Str s=[[NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:nil]stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
        if(s.length>=32){secretCache[client]=s;return s;}
        if(!create)return nil;
        unsigned char raw[32];arc4random_buf(raw,sizeof raw);
        NSMutableString *hex=[NSMutableString string];for(int i=0;i<32;i++)[hex appendFormat:@"%02x",raw[i]];
        int fd=open(path.fileSystemRepresentation,O_WRONLY|O_CREAT|O_TRUNC,0600);
        if(fd<0)return nil;
        BOOL ok=write(fd,hex.UTF8String,hex.length)==(ssize_t)hex.length;close(fd);
        if(!ok)return nil;
        secretCache[client]=hex;return hex;
    }
}
static void forgetSecret(Str client){
    @synchronized(SecretService){[secretCache removeObjectForKey:client];unlink(secretPath(client).fileSystemRepresentation);}
}
char *mars_enroll(const char *name){
    @autoreleasepool{
        Str client=name?@(name):@"";
        if(![@[@"codex",@"claude",@"terminal"]containsObject:client])return NULL;
        Str s=secretFor(client,YES);return s?strdup(s.UTF8String):NULL;
    }
}
static BOOL sameSecret(Str a,Str b){
    if(a.length!=b.length)return NO;
    unsigned char d=0;const char *x=a.UTF8String,*y=b.UTF8String;
    for(size_t i=0;i<a.length;i++)d|=x[i]^y[i];
    return d==0;
}
static NSDictionary *loadPolicies(void){
    id s=[NSUserDefaults.standardUserDefaults dictionaryForKey:PolicyKey];
    return [s isKindOfClass:NSDictionary.class]?s:@{};
}
static void savePolicies(NSDictionary *p){[NSUserDefaults.standardUserDefaults setObject:p forKey:PolicyKey];}
static NSDictionary *policyFor(Str client){
    NSDictionary *p=loadPolicies()[client];
    return [p isKindOfClass:NSDictionary.class]?p:sessionPolicies[client];
}
static void storePolicy(Str client,NSArray *caps,BOOL permanent){
    NSDictionary *old=policyFor(client);
    NSDictionary *p=@{@"capabilities":caps?:@[],@"scopes":@[@"*"],@"version":@2,@"revoked":@NO,@"permanent":@(permanent),
        @"createdAt":old[@"createdAt"]?:@(NSDate.date.timeIntervalSince1970),@"lastUsed":old[@"lastUsed"]?:@0};
    if(permanent){NSMutableDictionary *all=[loadPolicies()mutableCopy];all[client]=p;savePolicies(all);[sessionPolicies removeObjectForKey:client];}
    else sessionPolicies[client]=p;
}
static void mutatePolicy(Str client,NSDictionary *patch){
    NSMutableDictionary *p=[policyFor(client)mutableCopy];if(!p)return;
    [p addEntriesFromDictionary:patch];
    if([p[@"permanent"]boolValue]){NSMutableDictionary *all=[loadPolicies()mutableCopy];all[client]=p;savePolicies(all);}
    else sessionPolicies[client]=p;
}
static void removePolicy(Str client){
    NSMutableDictionary *all=[loadPolicies()mutableCopy];[all removeObjectForKey:client];savePolicies(all);[sessionPolicies removeObjectForKey:client];
}
static NSArray *requiredCaps(Str op,Dict a){
    NSMutableArray *c=[NSMutableArray array];
    if([op isEqual:@"capture"]){
        [c addObject:(a[@"url"]||a[@"urls"])?@"web_capture":@"screen_capture"];
        if(a[@"compare_to"])[c addObjectsFromArray:@[@"media_library",@"image_compose"]];
    }
    else if([op isEqual:@"record"]){[c addObject:a[@"url"]?@"web_capture":@"screen_recording"];if([a[@"system_audio"]boolValue])[c addObject:@"system_audio"];}
    else if([op isEqual:@"present"])[c addObject:@"media_playback"];
    else if([op isEqual:@"library"])[c addObject:[a[@"action"]isEqual:@"sources"]?@"screen_capture":@"media_library"];
    else if([op isEqual:@"rename"])[c addObject:@"media_library"];
    else if([op isEqual:@"inspect"])[c addObject:@"media_analysis"];
    else if([op isEqual:@"compose"])[c addObject:@"image_compose"];
    else if([op isEqual:@"schedule"])[c addObject:[a[@"kind"]isEqual:@"reminder"]?@"reminders":@"timers"];
    if(a[@"path"])[c addObject:@"files"];
    return c;
}
// Returns nil when the call may run, otherwise a structured error.
static Dict authorize(Str client,Str token,Str op,Dict args,BOOL identityOnly){
    Str secret=secretFor(client,NO);
    if(!secret.length)return marsFail(@"MARS_CLIENT_NOT_ENROLLED",@"This client is not enrolled. Run mars setup, then authorize it in Mars, Agents.",NO,@"open_mars_agents");
    if(!token.length||!sameSecret(token,secret))return marsFail(@"MARS_CLIENT_IDENTITY_CHANGED",@"This process was not started by the agent's own Mars connection, so it has no valid credential. Reconnect mars in the agent, for example with /mcp in Claude Code. Do not start mars mcp by hand. From a shell, use the mars command instead. If reconnecting fails, run mars setup.",NO,@"reconnect_mars");
    if(identityOnly)return nil;
    NSDictionary *p=policyFor(client);
    if(!p)return marsFail(@"MARS_ACCESS_DENIED",@"This client is enrolled but not authorized. Open Mars, Agents, and choose Authorize and Connect.",NO,@"open_mars_agents");
    if([p[@"revoked"]boolValue])return marsFail(@"MARS_ACCESS_REVOKED",@"Access for this client was revoked in Mars. Authorize it again in Agents.",NO,@"open_mars_agents");
    NSArray *have=p[@"capabilities"];
    for(Str need in requiredCaps(op,args))if(![have containsObject:need])
        return marsFail(@"MARS_SCOPE_NOT_AUTHORIZED",[NSString stringWithFormat:@"Capability %@ is not authorized for this client.",need],NO,@"open_mars_agents");
    double now=NSDate.date.timeIntervalSince1970;
    if(now-[p[@"lastUsed"]doubleValue]>60)mutatePolicy(client,@{@"lastUsed":@(now)});
    return nil;
}
static Dict classify(Dict r,Str op,Dict a){
    Str e=str(r[@"error"]);if(!e.length||r[@"code"])return r;
    Str l=e.lowercaseString,code=@"MARS_SOURCE_UNAVAILABLE",action=@"none";BOOL retry=NO;
    if([l containsString:@"tcc"]||[l containsString:@"declined"]||[l containsString:@"not authorized"]||[l containsString:@"permission"]){
        if([op isEqual:@"schedule"]){code=@"MARS_REMINDERS_PERMISSION_REQUIRED";action=@"open_reminders_settings";}
        else if([a[@"system_audio"]boolValue]){code=@"MARS_AUDIO_PERMISSION_REQUIRED";action=@"open_screen_recording_settings";}
        else{code=@"MARS_SCREEN_PERMISSION_REQUIRED";action=@"open_screen_recording_settings";}
    }else if([l containsString:@"timed out"]){code=@"MARS_CAPTURE_TIMEOUT";retry=YES;}
    else if([l containsString:@"no new"]){code=@"MARS_NO_NEW_FRAMES";}
    else if([l containsString:@"too many"]||[l containsString:@"overload"]){code=@"MARS_ENCODER_OVERLOADED";retry=YES;}
    NSMutableDictionary *m=[r mutableCopy];m[@"ok"]=@NO;m[@"code"]=code;m[@"retryable"]=@(retry);m[@"action"]=action;return m;
}
static Dict policyView(void){
    NSMutableDictionary *clients=[NSMutableDictionary dictionary];
    for(Str c in @[@"codex",@"claude",@"terminal"]){
        NSDictionary *p=policyFor(c);
        clients[c]=@{@"enrolled":@(secretFor(c,NO)!=nil),@"authorized":@(p&&![p[@"revoked"]boolValue]),@"revoked":@([p[@"revoked"]boolValue]),
            @"capabilities":p[@"capabilities"]?:@[],@"permanent":@([p[@"permanent"]boolValue]),@"createdAt":p[@"createdAt"]?:@0,@"lastUsed":p[@"lastUsed"]?:@0};
    }
    return @{@"clients":clients,@"capabilities":allCaps(),@"macos":@{@"screen":@(CGPreflightScreenCaptureAccess())}};
}
static void stopAllRecordings(void){for(NSArray *active in recorders.allValues)for(id<MarsRecorder> s in active)[s stop];}
// ui=YES only for messages from Mars' own window. Granting is never reachable from the socket.
static void policyOp(Dict a,BOOL ui,Reply done){
    Str action=str(a[@"action"]),client=str(a[@"client"]);
    if(![action isEqual:@"list"]&&!ui&&![@[@"revoke",@"revokeAll"]containsObject:action]){done(marsFail(@"MARS_ACCESS_DENIED",@"Only the Mars window can grant access.",NO,@"open_mars_agents"));return;}
    if([action isEqual:@"grant"]||[action isEqual:@"set"]){
        NSMutableArray *caps=[NSMutableArray array];for(Str c in arr(a[@"capabilities"]))if([allCaps()containsObject:c])[caps addObject:c];
        for(Str c in ([action isEqual:@"grant"]?arr(a[@"clients"]):@[client]))
            if([@[@"codex",@"claude",@"terminal"]containsObject:c]){secretFor(c,YES);storePolicy(c,caps,a[@"permanent"]?[a[@"permanent"]boolValue]:YES);}
    }else if([action isEqual:@"revoke"]&&client.length){mutatePolicy(client,@{@"revoked":@YES});}
    else if([action isEqual:@"revokeAll"]){for(Str c in @[@"codex",@"claude",@"terminal"])mutatePolicy(c,@{@"revoked":@YES});stopAllRecordings();}
    else if([action isEqual:@"forget"]){removePolicy(client);forgetSecret(client);}
    else if([action isEqual:@"screenSettings"]&&ui){
        CGRequestScreenCaptureAccess(); // registers Mars in the macOS list; without this call it never appears there
        [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture"]];
    }else if([action isEqual:@"requestScreen"]&&ui){CGRequestScreenCaptureAccess();}
    done(policyView());
}
static void ensureScreenListing(void){
    if(!CGPreflightScreenCaptureAccess())CGRequestScreenCaptureAccess();
}
static void ensureTerminalPolicy(void){
    sessionPolicies=sessionPolicies?:[NSMutableDictionary dictionary];
    if(!policyFor(@"terminal")){secretFor(@"terminal",YES);storePolicy(@"terminal",allCaps(),YES);}
}
