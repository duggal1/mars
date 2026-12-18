// Results stay in input order. Each worker runs one isolated browser at a time.
static void batchWorker(Dict options,NSArray *urls,NSMutableArray *results,NSUInteger index,double deadline,dispatch_group_t group){
    if(index>=urls.count)return;
    double remaining=(deadline-CACurrentMediaTime())*1000;
    if(remaining<100){
        results[index]=marsFail(@"MARS_CAPTURE_TIMEOUT",@"Batch deadline expired.",YES,@"none");
        batchWorker(options,urls,results,index+4,deadline,group);
        return;
    }
    NSMutableDictionary *args=[options mutableCopy];
    args[@"url"]=urls[index];args[@"deadline_ms"]=@(MIN(remaining,300000));
    dispatch_group_enter(group);
    captureWeb(args,NO,^(Dict result){
        mainq(^{
            results[index]=result;
            batchWorker(options,urls,results,index+4,deadline,group);
            dispatch_group_leave(group);
        });
    });
}
static void captureBatch(Dict a,BOOL movie,Reply done){
    NSArray *urls=arr(a[@"urls"]);
    if(movie||a[@"url"]||urls.count<1||urls.count>32||[a[@"show"]boolValue]||a[@"compare_to"]||(a[@"count"]&&[a[@"count"]integerValue]!=1)){
        done(marsFail(@"MARS_INVALID_ARGUMENT",@"Use capture with 1–32 urls, one frame each, show:false and no url or compare_to.",NO,@"none"));return;
    }
    NSMutableDictionary *options=[a mutableCopy];
    [options removeObjectForKey:@"urls"];
    options[@"show"]=@NO;options[@"preview"]=@NO;
    NSMutableArray *results=[NSMutableArray array];
    NSURL *first=nil;
    for(Str address in urls){
        options[@"url"]=address;
        NSURL *url=nil;WebSize size;
        Dict invalid=checkWeb(options,NO,&url,&size);
        if(invalid){done(invalid);return;}
        if(!first)first=url;
        if(arr(a[@"cookies"]).count&&(![first.scheme isEqual:url.scheme]||![webHost(first)isEqual:webHost(url)])){
            done(marsFail(@"MARS_INVALID_ARGUMENT",@"Cookie batches require a single origin.",NO,@"none"));return;
        }
        [results addObject:@{}];
    }
    double deadline=CACurrentMediaTime()+(a[@"deadline_ms"]?[a[@"deadline_ms"]doubleValue]/1000:300);
    dispatch_group_t group=dispatch_group_create();
    for(int i=0;i<4;i++)batchWorker(options,urls,results,i,deadline,group);
    dispatch_group_notify(group,dispatch_get_main_queue(),^{
        NSMutableArray *items=[NSMutableArray array],*errors=[NSMutableArray array];
        NSUInteger index=0;
        for(Dict result in results){
            Dict item=arr(result[@"items"]).firstObject;
            NSMutableDictionary *row=[(item?:result) mutableCopy];row[@"index"]=@(index++);
            [(item?items:errors)addObject:row];
        }
        done(@{@"items":items,@"errors":errors,@"requested":@(urls.count),@"partial":@(errors.count>0),@"dropped":@(errors.count)});
    });
}
