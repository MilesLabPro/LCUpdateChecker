#import "LCUCThemeResource.h"

static int passed, failed;
#define CHECK(condition) do { if (condition) passed++; else { failed++; fprintf(stderr, "Library line %d failed: %s\n", __LINE__, #condition); } } while (0)

static void WriteTheme(NSString *root, NSString *name, BOOL valid) {
    NSString *folder = [root stringByAppendingPathComponent:name];
    NSString *assets = [folder stringByAppendingPathComponent:@"assets"];
    CHECK([NSFileManager.defaultManager createDirectoryAtPath:assets withIntermediateDirectories:YES attributes:nil error:NULL]);
    NSDictionary *manifest = @{@"schemaVersion":@1, @"author":@"Fixture", @"version":@"1.0",
        @"viewBox":@{@"x":@0, @"y":@0, @"width":@32, @"height":@32},
        @"states":@{@"idle":@[@"idle.svg"], @"working":@[@"working.svg"]},
        @"miniMode":@{@"states":@{@"mini-idle":@[@"mini.svg"]}}};
    NSData *json = [NSJSONSerialization dataWithJSONObject:manifest options:0 error:NULL];
    CHECK([json writeToFile:[folder stringByAppendingPathComponent:@"theme.json"] atomically:YES]);
    if (!valid) return;
    NSString *svg = @"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 32 32'><rect width='16' height='16'/></svg>";
    for (NSString *file in @[@"idle.svg", @"mini.svg", @"working.svg"])
        CHECK([svg writeToFile:[assets stringByAppendingPathComponent:file] atomically:YES encoding:NSUTF8StringEncoding error:NULL]);
}

static void CheckPlayback(LCUCThemeCacheStore *store, NSDictionary *entry) {
    CHECK(LCUCDownloadedPetKind(entry) == LCUCPetClawd);
    CHECK([store selectLocalFolder:entry[@"folder"]]);
    LCUCThemeSnapshot *snapshot = [store loadInstalledSnapshotForThemeId:[entry[@"snapshot"] themeId] error:NULL];
    CHECK(snapshot && snapshot.miniSupported);
    if (!snapshot) return;
    CGImageRef preview = [store copyPreviewForSnapshot:snapshot folder:entry[@"folder"]];
    CHECK(preview != NULL);
    if (preview) CGImageRelease(preview);
    LCUCThemeStateMachine *machine = [[LCUCThemeStateMachine alloc] initWithSnapshot:snapshot nowMs:0];
    machine.assetReadyLookup = ^BOOL(NSString *file) {
        return [store isAssetReady:file themeId:snapshot.themeId version:snapshot.version];
    };
    for (NSString *state in @[@"idle", @"working", @"mini-idle"]) @autoreleasepool {
        LCUCThemeDisplayDecision *decision;
        if ([state isEqual:@"working"]) decision = [machine setChecking:YES nowMs:1];
        else if ([state isEqual:@"mini-idle"]) {
            [machine setChecking:NO nowMs:2];
            decision = [machine dockOnEnterAtMs:3];
        } else decision = [machine currentDecisionAtMs:0];
        CHECK([decision.logicalState isEqual:state] && !decision.usedFallbackAsset);
        NSArray *files = (decision.miniMode ? snapshot.miniStates : snapshot.states)[state];
        CHECK([files containsObject:decision.originalFile]);
        NSString *path = [store assetPathForFile:decision.actualFile themeId:snapshot.themeId version:snapshot.version];
        LCUCThemeRollingClip *clip = LCUCOpenThemeClip(path, decision.actualFile, 96);
        CGImageRef frame = [clip copyFrameCGImageAtIndex:0];
        CHECK(frame != NULL);
        if (frame) CGImageRelease(frame);
    }
}

static void CheckLibrary(LCUCThemeCacheStore *store) {
    NSString *docs = store.documentsDirectory;
    NSString *modern = [docs stringByAppendingPathComponent:LCUCDefaultPetsRelative()];
    NSString *legacy = [docs stringByAppendingPathComponent:@"pets"];
    NSString *custom = [docs stringByAppendingPathComponent:@"external"];
    WriteTheme(modern, @"whale-chan", YES);
    WriteTheme(legacy, @"hash-sage", YES);
    WriteTheme(legacy, @"whale-chan", YES);
    WriteTheme(custom, @"whale-chan", NO);
    WriteTheme(custom, @"doraemon", YES);
    WriteTheme(modern, @"incomplete", NO);
    NSArray *items = [store downloadedThemesInDirectory:LCUCDefaultPetsRelative()];
    CHECK(items.count == 3);
    CHECK(![LCUCThemeCacheStore preferredEntry:[LCUCDefaultPetsRelative() stringByAppendingPathComponent:@"incomplete"] inThemes:items]);
    items = [store downloadedThemesInDirectory:custom];
    CHECK(items.count == 4);
    for (NSDictionary *entry in items) {
        if (entry[@"unsupported"]) continue;
        NSString *themeId = [entry[@"snapshot"] themeId];
        NSDictionary *ready = [store prepareLocalEntry:entry inDirectory:custom];
        CHECK(ready != nil);
        if ([themeId isEqual:@"whale-chan"]) {
            CHECK([ready[@"folder"] isEqual:[LCUCDefaultPetsRelative() stringByAppendingPathComponent:themeId]]);
            CHECK(![store entryForFolder:[custom stringByAppendingPathComponent:themeId]]);
        } else CHECK([ready[@"folder"] isEqual:[custom stringByAppendingPathComponent:themeId]]);
        CheckPlayback(store, ready);
    }
    CHECK([store entryForFolder:@"pets/hash-sage"]);
    CHECK([store downloadedThemesInDirectory:custom].count == 4);
    CHECK(!LCUCThemeFolderInRoots(@"/outside/whale-chan", custom));
    CHECK(!LCUCThemeFolderInRoots(@"pets/../cat", custom));
    CHECK(LCUCDownloadedPetKind(@{@"codex":@YES}) == LCUCPetCodex);
    CHECK((LCUCDownloadedPetKind(@{@"codex":@YES, @"wrapper":@YES}) == LCUCPetCodex));
    CHECK((LCUCDownloadedPetKind(@{@"anim":@YES, @"project":@0}) == LCUCPetWhaleAnimation));
    CHECK((LCUCDownloadedPetKind(@{@"anim":@YES, @"project":@1}) == LCUCPetHashAnimation));
    CHECK(LCUCDownloadedPetKind(@{@"snapshot":@{}}) == LCUCPetClawd);
    CHECK(LCUCDownloadedPetKind(@{@"custom":@YES}) == LCUCPetCustom);
    CHECK((![LCUCThemeEntryKey(@{@"id":@"cat"}) isEqual:LCUCThemeEntryKey(@{@"id":@"cat", @"codex":@YES})]));
}

static void CheckCatalog(LCUCThemeCacheStore *store, NSString *fixtures) {
    NSData *data = [NSData dataWithContentsOfFile:[fixtures stringByAppendingPathComponent:@"catalog.json"]];
    NSArray *catalog = LCUCParseThemeCatalog(data);
    CHECK(catalog.count > 0);
    NSString *root = [store.documentsDirectory stringByAppendingPathComponent:LCUCDefaultPetsRelative()];
    CHECK([NSFileManager.defaultManager createDirectoryAtPath:root withIntermediateDirectories:YES attributes:nil error:NULL]);
    for (NSDictionary *item in catalog) @autoreleasepool {
        NSString *zip = [fixtures stringByAppendingPathComponent:[item[@"id"] stringByAppendingString:@".zip"]];
        NSError *error = nil;
        BOOL ok = LCUCInstallThemeArchive([NSURL fileURLWithPath:zip], root, item, nil, &error);
        CHECK(ok);
        NSLog(@"%@ %@", item[@"id"], error ?: @"installed");
    }
    NSArray *entries = [store downloadedThemesInDirectory:LCUCDefaultPetsRelative()];
    CHECK(entries.count == catalog.count);
    for (NSDictionary *entry in entries) CheckPlayback(store, entry);
}

int main(int argc, char **argv) {
    @autoreleasepool {
        NSString *docs = [NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
        LCUCThemeCacheStore *store = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:[docs stringByAppendingPathComponent:@"cache"]];
        if (argc == 2) CheckCatalog(store, @(argv[1]));
        else CheckLibrary(store);
        CHECK([NSFileManager.defaultManager removeItemAtPath:docs error:NULL]);
        fprintf(stderr, "ThemeLibrary unit tests finished: %d passed, %d failed\n", passed, failed);
        return failed != 0;
    }
}
