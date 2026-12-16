#import "../native/Mars.m"

// Keep the user's library untouched. Use the production schema and SQLite settings.
static void startFixture(const char *path){
    root=@(path);
    assert(!sqlite3_open(join(root,@"bench.sqlite").fileSystemRepresentation,&db));
    assert(!sqlite3_exec(db,"PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL; "
        "CREATE TABLE media(id TEXT PRIMARY KEY, name TEXT, path TEXT, kind TEXT, created REAL, bytes INTEGER); "
        "CREATE INDEX recent ON media(created DESC);",NULL,NULL,NULL));
}

static void writeResults(Dict stats){
    puts([[[NSString alloc]initWithData:json(stats) encoding:NSUTF8StringEncoding]UTF8String]);
    assert(!sqlite3_close(db));
}
