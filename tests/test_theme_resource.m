// test_theme_resource.m — 资源层与逐帧解码器离线单测（覆盖文档 2.5 & 3.1 步骤 3 验收条件）
#import "LCUCThemeResource.h"
#import "LCUCSVGAnimation.h"
#include <stdio.h>
#include <stdlib.h>

static int gPass = 0, gFail = 0;
#define CHECK(cond, msg, ...) do { \
    if (cond) { gPass++; } \
    else { gFail++; fprintf(stderr, "[FAIL] %s:%d: " msg "\n", __FILE__, __LINE__, ##__VA_ARGS__); } \
} while(0)

// 生成自制的多帧动态 PNG / WebP（使用 ImageIO / CoreGraphics，不引用任何真实版权素材）
static NSData *MakeSyntheticPNG(int r, int g, int b, int a) {
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(NULL, 32, 32, 8, 0, cs, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(cs);
    CGContextSetRGBFillColor(ctx, r / 255.0, g / 255.0, b / 255.0, a / 255.0);
    CGContextFillRect(ctx, CGRectMake(4, 4, 24, 24));
    CGImageRef cg = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    NSMutableData *out = [NSMutableData data];
    CGImageDestinationRef dst = CGImageDestinationCreateWithData((__bridge CFMutableDataRef)out, CFSTR("public.png"), 1, NULL);
    CGImageDestinationAddImage(dst, cg, NULL);
    CGImageDestinationFinalize(dst);
    CFRelease(dst);
    CGImageRelease(cg);
    return out;
}

// 生成带真实 RIFF....WEBP 头与最小 VP8L 无损 1x1 透明块的合成 WebP（供离线校验测试）
static NSData *MakeSyntheticMinimalWebP(void) {
    // 标准最小 1x1 RGBA WebP (VP8L)
    static const uint8_t kMinWebP[] = {
        'R','I','F','F', 0x1a,0x00,0x00,0x00, 'W','E','B','P',
        'V','P','8','L', 0x0d,0x00,0x00,0x00,
        0x2f, 0x00, 0x00, 0x00, 0x10, 0x07, 0x10, 0x11, 0x11, 0x88, 0x88, 0xfe, 0x07, 0x00
    };
    return [NSData dataWithBytes:kMinWebP length:sizeof(kMinWebP)];
}

// 生成自制 12 帧变长延时 APNG（测试逐帧延时保留、透明清除无残影、滚动窗口驻留上限）
static NSData *MakeSyntheticMultiFrameAPNG(NSArray<NSNumber *> *delaysSec) {
    NSMutableData *out = [NSMutableData data];
    CGImageDestinationRef dst = CGImageDestinationCreateWithData((__bridge CFMutableDataRef)out,
                                                                 CFSTR("public.png"),
                                                                 delaysSec.count, NULL);
    NSDictionary *fileProps = @{(id)kCGImagePropertyPNGDictionary: @{@"LoopCount": @0}};
    CGImageDestinationSetProperties(dst, (__bridge CFDictionaryRef)fileProps);
    for (NSUInteger i = 0; i < delaysSec.count; i++) {
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGContextRef ctx = CGBitmapContextCreate(NULL, 64, 64, 8, 0, cs, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
        CGColorSpaceRelease(cs);
        CGContextClearRect(ctx, CGRectMake(0, 0, 64, 64));
        // 每帧只在不同象限画小方块，若帧合成清除错误则会留下上一帧残影
        CGFloat x = (i % 4) * 16.0;
        CGFloat y = ((i / 4) % 4) * 16.0;
        CGContextSetRGBFillColor(ctx, 0.2, 0.6, 1.0, 1.0);
        CGContextFillRect(ctx, CGRectMake(x + 2, y + 2, 12, 12));
        CGImageRef cg = CGBitmapContextCreateImage(ctx);
        CGContextRelease(ctx);
        NSDictionary *fProps = @{(id)kCGImagePropertyPNGDictionary: @{
            @"UnclampedDelayTime": delaysSec[i],
            @"DelayTime": delaysSec[i]
        }};
        CGImageDestinationAddImage(dst, cg, (__bridge CFDictionaryRef)fProps);
        CGImageRelease(cg);
    }
    CGImageDestinationFinalize(dst);
    CFRelease(dst);
    return out;
}

static void PumpMainLoopMs(int ms) {
    NSDate *until = [NSDate dateWithTimeIntervalSinceNow:ms / 1000.0];
    while ([until timeIntervalSinceNow] > 0) {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.005, true);
    }
}

static void TestLegacyPreferences(void) {
    NSString *prefix = [@"LCUCThemeTest." stringByAppendingString:NSUUID.UUID.UUIDString];
    NSString *hostName = [prefix stringByAppendingString:@".host"];
    NSString *sharedName = [prefix stringByAppendingString:@".shared"];
    NSUserDefaults *host = [[NSUserDefaults alloc] initWithSuiteName:hostName];
    NSUserDefaults *shared = [[NSUserDefaults alloc] initWithSuiteName:sharedName];
    @try {
        NSArray *excluded = @[@"LCUC.starting", @"LCUC.bannerClass", @"LCUC.lastDiag", @"LCUCother", @"unrelated"];
        for (NSString *key in excluded) [host setObject:@"private" forKey:key];
        [host setObject:@"pets/A" forKey:@"LCUC.folder"];
        [host setBool:YES forKey:@"LCUC.enabled"];
        [shared setBool:YES forKey:@"LCUC.hostMigration.v1"];
        [shared setBool:NO forKey:@"LCUC.enabled"];
        LCUCMigrateLegacyPreferences(host, shared);
        NSDictionary *values = [shared persistentDomainForName:sharedName];
        CHECK([values[@"LCUC.folder"] isEqual:@"pets/A"], "Migrate legacy preference into shared suite");
        CHECK([values[@"LCUC.enabled"] isEqual:@NO], "Preserve explicit false in shared suite");
        CHECK([values[@"LCUC.legacyMigration.v2"] isEqual:@YES], "Use the new legacy migration marker");
        for (NSString *key in excluded)
            CHECK(!values[key], "Skip nonportable key %s", key.UTF8String);

        [shared removeObjectForKey:@"LCUC.folder"];
        [host setObject:@"late" forKey:@"LCUC.newKey"];
        NSUserDefaults *reopened = [[NSUserDefaults alloc] initWithSuiteName:sharedName];
        LCUCMigrateLegacyPreferences(host, reopened);
        CHECK(![reopened objectForKey:@"LCUC.folder"], "Never resurrect a removed shared preference");
        CHECK(![reopened objectForKey:@"LCUC.newKey"], "Do not merge later legacy changes");
    } @finally {
        [host removePersistentDomainForName:hostName];
        [shared removePersistentDomainForName:sharedName];
    }
}

static void TestHostDocuments(NSString *documents, NSArray *expected) {
    const char *original = getenv("LC_HOME_PATH");
    NSString *saved = original ? [NSString stringWithUTF8String:original] : nil;
    NSString *home = documents.stringByDeletingLastPathComponent;
    @try {
        CHECK(setenv("LC_HOME_PATH", home.fileSystemRepresentation, 1) == 0, "Set mock host home");
        CHECK([LCUCDocuments() isEqual:documents], "Resolve host Documents");
        LCUCThemeCacheStore *store = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:nil];
        CHECK([store.animCacheRootDir isEqual:[documents stringByAppendingPathComponent:@"LCUpdateChecker/cache"]],
              "Use host animation cache by default");
        // 默认宠物目录已收纳到 LCUpdateChecker/pets：把夹具迁过去再扫
        NSString *newPets = [documents stringByAppendingPathComponent:LCUCDefaultPetsRelative()];
        [NSFileManager.defaultManager createDirectoryAtPath:newPets.stringByDeletingLastPathComponent
            withIntermediateDirectories:YES attributes:nil error:NULL];
        [NSFileManager.defaultManager copyItemAtPath:[documents stringByAppendingPathComponent:@"pets"]
            toPath:newPets error:NULL];
        NSMutableArray *newExpected = [NSMutableArray array];
        for (NSString *f in expected) [newExpected addObject:[@"LCUpdateChecker/" stringByAppendingString:f]];
        CHECK([[[store scanThemeDirectory:LCUCDefaultPetsRelative()] valueForKey:@"folder"] isEqual:newExpected],
              "Default store scans host pets");
        CHECK(setenv("LC_HOME_PATH", documents.fileSystemRepresentation, 1) == 0, "Change mock host home");
        CHECK([LCUCDocuments() isEqual:[documents stringByAppendingPathComponent:@"Documents"]],
              "Recompute Documents when host home changes");
    } @finally {
        int result = saved ? setenv("LC_HOME_PATH", saved.UTF8String, 1) : unsetenv("LC_HOME_PATH");
        CHECK(result == 0, "Restore original host home");
    }
}

static void TestThemeDirectory(NSString *sandbox, NSData *webp) {
    NSFileManager *manager = NSFileManager.defaultManager;
    CHECK(!LCUCThemeCachePath(sandbox, @"MyCache", NO), "Missing persisted folder signals fallback");
    NSString *custom = LCUCThemeCachePath(sandbox, @"MyCache", YES);
    CHECK([custom isEqual:[sandbox stringByAppendingPathComponent:@"MyCache"]], "Custom cache inside Documents");
    CHECK([LCUCThemeCachePath(sandbox, @"MyCache", NO) isEqual:custom], "Reuse custom cache");
    for (NSString *invalid in @[@"../Cache", @"a/b", @"LCUCThemesLocal", @".", @"LCUCWhaleCache"])
        CHECK(!LCUCThemeCachePath(sandbox, invalid, YES), "Reject unsafe or reserved path");
    [manager createSymbolicLinkAtPath:[sandbox stringByAppendingPathComponent:@"Alias"] withDestinationPath:custom error:NULL];
    CHECK(!LCUCThemeCachePath(sandbox, @"Alias", NO), "Symlink cache root signals fallback");
    NSString *theme = @"a";
    NSString *zTheme = @"z";
    __block int calls = 0;
    LCUCThemeCacheStore *(^openStore)(NSString *) = ^(NSString *root) {
        LCUCThemeCacheStore *store = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:root];
        store.customFetcher = ^(NSURL *url, void (^finish)(NSData *, NSInteger, NSError *)) {
            calls++;
            finish(nil, 404, nil);
        };
        return store;
    };
    LCUCThemeCacheStore *store = openStore(custom);
    CHECK(![store scanThemeDirectory:@"pets"].count, "Missing pets has no themes");
    CHECK(![LCUCThemeCacheStore preferredEntry:nil inThemes:@[]], "No selection for empty list");

    NSString *(^makeTheme)(NSString *, NSDictionary *) = ^(NSString *relative, NSDictionary *overrides) {
        NSString *source = [sandbox stringByAppendingPathComponent:relative];
        NSString *assets = [source stringByAppendingPathComponent:@"assets"];
        NSString *extension = [overrides[@"assetExtension"] isKindOfClass:NSString.class] ? overrides[@"assetExtension"] : @"webp";
        NSString *miniExtension = [overrides[@"miniExtension"] isKindOfClass:NSString.class] ? overrides[@"miniExtension"] : extension;
        NSMutableDictionary *manifestOverrides = [overrides mutableCopy];
        [manifestOverrides removeObjectForKey:@"assetExtension"];
        [manifestOverrides removeObjectForKey:@"miniExtension"];
        NSString *idleFile = [@"idle." stringByAppendingString:extension];
        NSString *miniFile = [@"mini." stringByAppendingString:miniExtension];
        NSString *pokeFile = [@"poke." stringByAppendingString:extension];
        NSData *assetData = [extension isEqualToString:@"apng"] ? MakeSyntheticMultiFrameAPNG(@[@0.1, @0.1]) :
                            ([extension isEqualToString:@"png"] ? MakeSyntheticPNG(255, 0, 0, 255) : webp);
        NSData *miniData = [miniExtension isEqualToString:@"apng"] ? MakeSyntheticMultiFrameAPNG(@[@0.1, @0.1]) :
                           ([miniExtension isEqualToString:@"png"] ? MakeSyntheticPNG(0, 255, 0, 255) : webp);
        CHECK([manager createDirectoryAtPath:assets withIntermediateDirectories:YES attributes:nil error:NULL],
              "Create theme fixture");
        for (NSString *file in @[idleFile, pokeFile])
            CHECK([assetData writeToFile:[assets stringByAppendingPathComponent:file] atomically:YES], "Write fixture asset");
        CHECK([miniData writeToFile:[assets stringByAppendingPathComponent:miniFile] atomically:YES], "Write mini fixture asset");
        CHECK([@"local license" writeToFile:[source stringByAppendingPathComponent:@"LICENSE"]
                                  atomically:YES encoding:NSUTF8StringEncoding error:NULL], "Write license");
        NSMutableDictionary *json = [@{
            @"schemaVersion": @1, @"id": relative.lastPathComponent.lowercaseString,
            @"name": @{@"en": @"鲸鱼", @"zh": @"鲸鱼娘"}, @"version": @"2.0",
            @"author": @"rullerzhou", @"license": @"CC BY-NC-SA 4.0",
            @"viewBox": @{@"x": @0, @"y": @0, @"width": @100, @"height": @100},
            @"states": @{@"idle": @[idleFile]},
            @"miniMode": @{@"supported": @YES, @"offsetRatio": @0.45,
                           @"states": @{@"mini-idle": @[miniFile]}}
        } mutableCopy];
        [json addEntriesFromDictionary:manifestOverrides];
        NSData *data = [NSJSONSerialization dataWithJSONObject:json options:0 error:NULL];
        CHECK([data writeToFile:[source stringByAppendingPathComponent:@"theme.json"] atomically:YES], "Write manifest");
        return source;
    };
    NSString *source = makeTheme(@"pets/Z", @{@"version": @"2.1"});
    NSString *first = makeTheme(@"pets/A", @{});
    makeTheme(@"pets/collection/sub/A", @{@"version": @"3.0"});
    makeTheme(@"pets/hash-sage", @{@"assetExtension": @"apng", @"name": @"Hash Sage", @"license": @"All Rights Reserved"});
    makeTheme(@"pets/NamedHash", @{@"name": @{@"en": @"A name", @"zh": @"另一个名字"}});
    makeTheme(@"pets/Panda_42", @{@"assetExtension": @"png", @"miniExtension": @"webp",
                                    @"name": @"Panda Theme"});
    makeTheme(@"pets/Disguised", @{@"id": kLCUCThemeIdHash, @"license": NSNull.null});
    makeTheme(@"pets/Unknown", @{});
    makeTheme(@"pets/Restricted", @{@"id": kLCUCThemeIdWhale, @"license": @"All Rights Reserved"});
    makeTheme(@"pets/Invalid", @{@"viewBox": @{}});
    NSString *broken = makeTheme(@"pets/Broken", @{});
    CHECK([@"{" writeToFile:[broken stringByAppendingPathComponent:@"theme.json"] atomically:YES
                    encoding:NSUTF8StringEncoding error:NULL], "Break manifest");
    NSString *corrupt = makeTheme(@"pets/Corrupt", @{});
    CHECK([@"invalid" writeToFile:[corrupt stringByAppendingPathComponent:@"assets/idle.webp"] atomically:YES
                          encoding:NSUTF8StringEncoding error:NULL], "Break required asset");
    NSString *linked = makeTheme(@"pets/Linked", @{});
    NSString *idle = [linked stringByAppendingPathComponent:@"assets/idle.webp"];
    CHECK([manager removeItemAtPath:idle error:NULL] &&
          [manager createSymbolicLinkAtPath:idle withDestinationPath:[first stringByAppendingPathComponent:@"assets/idle.webp"]
                                      error:NULL], "Create linked core asset");
    CHECK([manager createSymbolicLinkAtPath:[sandbox stringByAppendingPathComponent:@"pets/Shortcut"]
                        withDestinationPath:first error:NULL], "Create linked theme folder");
    CHECK([manager createSymbolicLinkAtPath:[sandbox stringByAppendingPathComponent:@"Shortcut"]
                        withDestinationPath:first.stringByDeletingLastPathComponent error:NULL], "Create linked root");
    for (NSString *root in @[@"Shortcut", @"pets/../pets"])
        CHECK(![store scanThemeDirectory:root].count, "Reject unsafe root %s", root.UTF8String);
    CHECK([store scanThemeDirectory:first.stringByDeletingLastPathComponent].count > 0,
          "Allow an absolute readable theme root selected by the system picker");
    for (NSString *relative in @[@"pets/Disguised", @"pets/Restricted", @"pets/Invalid",
                                 @"pets/Broken", @"pets/Corrupt", @"pets/Linked", @"pets/Shortcut",
                                 @"Shortcut/A", @"pets/../pets/A"])
        CHECK(![store selectLocalFolder:relative], "Reject direct selection of %s", relative.UTF8String);

    NSArray<NSDictionary *> *entries = [store scanThemeDirectory:@"pets"];
    LCUCThemeCacheStore *external = openStore([sandbox stringByAppendingPathComponent:@"external/cache"]);
    external.documentsDirectory = custom.stringByDeletingLastPathComponent;
    CHECK(entries.count && [[[external scanThemeDirectory:@"pets"] valueForKey:@"folder"] isEqual:[entries valueForKey:@"folder"]],
          "External cache does not relocate the default local theme directory");
    NSArray *expected = @[@"pets/A", @"pets/NamedHash", @"pets/Panda_42", @"pets/Unknown",
                          @"pets/Z", @"pets/hash-sage"];
    CHECK([store selectLocalFolder:nil], "Reset selection before scanning");
    TestHostDocuments(sandbox, expected);
    CHECK([[entries valueForKey:@"folder"] isEqual:expected], "List every valid direct child with a theme manifest");
    CHECK(![LCUCThemeCacheStore preferredEntry:nil inThemes:entries] && !store.localEntry,
          "Scanning never selects a theme");
    NSString *legacyHashRoot = [[custom stringByAppendingPathComponent:@"hash/themes"] stringByAppendingPathComponent:kLCUCThemeIdHash];
    [manager createDirectoryAtPath:legacyHashRoot withIntermediateDirectories:YES attributes:nil error:NULL];
    NSString *legacyMarker = [legacyHashRoot stringByAppendingPathComponent:@"legacy-cache-marker"];
    [@"preserve" writeToFile:legacyMarker atomically:YES encoding:NSUTF8StringEncoding error:NULL];
    NSString *newHashRoot = [[custom stringByAppendingPathComponent:kLCUCThemeIdHash] stringByAppendingPathComponent:
                            [@"themes/" stringByAppendingString:kLCUCThemeIdHash]];
    CHECK([[store themesRootForThemeId:kLCUCThemeIdHash] isEqual:newHashRoot] &&
          [[NSString stringWithContentsOfFile:[newHashRoot stringByAppendingPathComponent:@"legacy-cache-marker"]
                                       encoding:NSUTF8StringEncoding error:NULL] isEqual:@"preserve"],
          "Migrate legacy Hash cache into the direct themeId path without losing data");
    NSDictionary *hashEntry = [LCUCThemeCacheStore preferredEntry:@"pets/hash-sage" inThemes:entries];
    LCUCThemeSnapshot *hashSnapshot = hashEntry[@"snapshot"];
    CHECK([store selectLocalFolder:hashEntry[@"folder"]] && hashEntry && [hashSnapshot.themeId isEqual:kLCUCThemeIdHash] &&
          [hashSnapshot.displayName isEqual:@"Hash Sage"] &&
          [hashSnapshot.license isEqual:@"All Rights Reserved"] &&
          [store selectLocalFolder:hashEntry[@"folder"]] && [store hasLocalTheme:kLCUCThemeIdHash] &&
          [[store activeVersionForThemeId:kLCUCThemeIdHash] isEqual:@"2.0"],
          "Hash with All Rights Reserved is listed and can be activated locally");
    NSDictionary *newEntry = [LCUCThemeCacheStore preferredEntry:@"pets/Panda_42" inThemes:entries];
    LCUCThemeSnapshot *newSnapshot = newEntry[@"snapshot"];
    CGImageRef newPreview = [store copyPreviewForSnapshot:newSnapshot folder:newEntry[@"folder"]];
    CHECK([newSnapshot.themeId isEqual:@"panda_42"] && [newSnapshot.expectedExtension isEqual:@"png"] && newPreview,
          "Arbitrary mixed-case directory is discovered and PNG preview decodes");
    CHECK([[store themesRootForThemeId:newSnapshot.themeId] isEqual:
          [[custom stringByAppendingPathComponent:@"panda_42/themes"] stringByAppendingPathComponent:@"panda_42"]],
          "Arbitrary theme cache uses the direct themeId project key");
    if (newPreview) CGImageRelease(newPreview);
    NSString *newIdle = [[newEntry[@"folder"] stringByAppendingString:@"/assets/idle.png"] copy];
    NSString *newIdlePath = [store directoryPath:newEntry[@"folder"]];
    newIdlePath = [newIdlePath stringByAppendingPathComponent:@"assets/idle.png"];
    CHECK([manager removeItemAtPath:newIdlePath error:NULL], "Hide PNG idle to exercise mixed-format mini preview");
    newPreview = [store copyPreviewForSnapshot:newSnapshot folder:newEntry[@"folder"]];
    CHECK(newPreview != NULL, "Preview infers the mini asset WebP extension independently");
    if (newPreview) CGImageRelease(newPreview);
    CHECK([MakeSyntheticPNG(255, 0, 0, 255) writeToFile:newIdlePath atomically:YES], "Restore PNG idle fixture");
    CHECK([store selectLocalFolder:newEntry[@"folder"]] && [store hasLocalTheme:@"panda_42"],
          "Arbitrary safe local theme can be enabled");
    __block LCUCThemeSnapshot *newBootstrapped = nil;
    [store bootstrapTheme:@"panda_42" progress:nil completion:^(LCUCThemeSnapshot *result, NSString *message) {
        newBootstrapped = result;
    }];
    PumpMainLoopMs(30);
    CHECK([newBootstrapped.themeId isEqual:@"panda_42"] && !calls,
          "Arbitrary local theme activates without an approved download source");
    CHECK([store selectLocalFolder:nil], "Deselect arbitrary local theme");
    CHECK([store selectLocalFolder:hashEntry[@"folder"]], "Select Hash folder before local activation checks");
    CHECK(![store hasLocalTheme:kLCUCThemeIdWhale] &&
          ![store assetPathForFile:@"idle.webp" themeId:kLCUCThemeIdWhale version:@"2.0"],
          "Selected Hash folder is not mistaken for a Whale local theme");
    CGImageRef hashPreview = [store copyPreviewForSnapshot:hashSnapshot folder:hashEntry[@"folder"]];
    CHECK(hashPreview != NULL, "Hash APNG preview decodes locally");
    if (hashPreview) CGImageRelease(hashPreview);
    __block LCUCThemeSnapshot *hashBootstrapped = nil;
    [store bootstrapTheme:kLCUCThemeIdHash progress:nil completion:^(LCUCThemeSnapshot *result, NSString *message) {
        hashBootstrapped = result;
    }];
    PumpMainLoopMs(30);
    CHECK([hashBootstrapped.themeId isEqual:kLCUCThemeIdHash] &&
          [hashBootstrapped.version isEqual:hashSnapshot.version] && !calls,
          "Hash local activation never needs a download source");
    CHECK([store selectLocalFolder:nil] && ![store hasLocalTheme:kLCUCThemeIdHash],
          "Deselect local Hash theme");
    NSDictionary *initial = entries.firstObject;
    LCUCThemeSnapshot *listed = initial[@"snapshot"];
    CGImageRef preview = [store copyPreviewForSnapshot:listed folder:initial[@"folder"]];
    CHECK(preview && !store.localEntry && !calls, "Local preview never selects a theme or fetches assets");
    if (preview) CGImageRelease(preview);
    NSString *mini = [first stringByAppendingPathComponent:@"assets/mini.webp"];
    CHECK([@"broken" writeToFile:mini atomically:YES encoding:NSUTF8StringEncoding error:NULL], "Invalidate mini preview");
    preview = [store copyPreviewForSnapshot:listed folder:initial[@"folder"]];
    CHECK(preview != NULL, "Unreadable mini-idle falls back to idle");
    if (preview) CGImageRelease(preview);
    CHECK([webp writeToFile:mini atomically:YES], "Restore mini fixture");
    CHECK(![store copyPreviewForSnapshot:listed folder:@"../outside"], "Reject previews outside Documents");
    CHECK([initial[@"folder"] isEqual:@"pets/A"] && [listed.themeId isEqual:theme] &&
          [listed.displayName isEqual:@"鲸鱼娘"] && [listed.version isEqual:@"2.0"] &&
          [listed.license isEqual:@"CC BY-NC-SA 4.0"], "First entry includes parsed snapshot metadata");
    CHECK([store selectLocalFolder:initial[@"folder"]] && [[store activeVersionForThemeId:theme] isEqual:@"2.0"],
          "Explicit selection activates the chosen theme");
    NSDictionary *zEntry = [LCUCThemeCacheStore preferredEntry:@"pets/Z" inThemes:entries];
    preview = [store copyPreviewForSnapshot:listed folder:zEntry[@"folder"]];
    CHECK(preview && [store.localEntry[@"folder"] isEqual:initial[@"folder"]] && !calls, "Preview preserves active folder");
    if (preview) CGImageRelease(preview);
    NSArray *nested = [store scanThemeDirectory:@"pets/collection/sub"];
    CHECK(nested.count == 1 && [nested.firstObject[@"folder"] isEqual:@"pets/collection/sub/A"] &&
          [store selectLocalFolder:nested.firstObject[@"folder"]] && [[store activeVersionForThemeId:theme] isEqual:@"3.0"],
          "Custom nested directory resolves relative to Documents");
    NSString *saved = zEntry[@"folder"];
    CHECK([store selectLocalFolder:saved] && [[store activeVersionForThemeId:zTheme] isEqual:@"2.1"],
          "Switch between independently identified theme folders");
    store = openStore([sandbox stringByAppendingPathComponent:@"OtherCache"]);
    entries = [store scanThemeDirectory:@"pets"];
    NSDictionary *restored = [LCUCThemeCacheStore preferredEntry:saved inThemes:entries];
    CHECK([restored[@"folder"] isEqual:@"pets/Z"] && [store selectLocalFolder:restored[@"folder"]] &&
          [store hasLocalTheme:zTheme] && [[store activeVersionForThemeId:zTheme] isEqual:@"2.1"],
          "Restore saved relative folder after restart and cache change");
    CHECK(![manager fileExistsAtPath:[sandbox stringByAppendingPathComponent:@"LCUCThemesLocal/whale-chan"]],
          "No copy into legacy imports");
    CHECK([[store licenseTextForThemeId:zTheme version:nil] isEqual:@"local license"], "Offline license");
    [store _writeVersionIndex:@{@"active": @"1.0.2"} forThemeId:zTheme];
    NSString *online = [[store versionDirForThemeId:zTheme version:@"1.0.2"] stringByAppendingPathComponent:@"assets"];
    [manager createDirectoryAtPath:online withIntermediateDirectories:YES attributes:nil error:NULL];
    CHECK([webp writeToFile:[online stringByAppendingPathComponent:@"absent.webp"] atomically:YES], "Seed online cache");
    CHECK(![store isAssetReady:@"absent.webp" themeId:zTheme version:@"1.0.2"], "Never mix online assets into local theme");
    __block LCUCThemeSnapshot *snapshot = nil;
    [store bootstrapTheme:zTheme progress:nil completion:^(LCUCThemeSnapshot *result, NSString *message) {
        snapshot = result;
    }];
    PumpMainLoopMs(30);
    CHECK([snapshot.version isEqual:@"2.1"], "Local bootstrap takes precedence");
    [store prefetchForSnapshot:snapshot onLeft:YES];
    [store evictNonCoreAssetsForSnapshot:snapshot protectedFiles:nil];
    [store clearThemeCache:zTheme];
    CHECK(![manager fileExistsAtPath:online] && [[[store scanThemeDirectory:@"pets"] valueForKey:@"folder"] isEqual:expected],
          "Clear downloads without removing source themes");
    __block BOOL missing = NO, found = NO;
    [store ensureAsset:@"absent.webp" snapshot:snapshot completion:^(BOOL ok, NSString *path) { missing = !ok && !path; }];
    [store ensureAsset:@"poke.webp" snapshot:snapshot completion:^(BOOL ok, NSString *path) {
        found = ok && [path isEqual:[source stringByAppendingPathComponent:@"assets/poke.webp"]] &&
                [[NSData dataWithContentsOfFile:path] isEqual:webp];
    }];
    PumpMainLoopMs(30);
    CHECK(found && missing && !calls, "Read original asset directly, never fetch missing files");
    CHECK([store selectLocalFolder:nil] && ![store hasLocalTheme:zTheme], "Deselect local folder");
    CHECK([manager removeItemAtPath:source error:NULL], "Remove saved folder");
    NSDictionary *fallback = [LCUCThemeCacheStore preferredEntry:saved inThemes:[store scanThemeDirectory:@"pets"]];
    CHECK(!fallback && !store.localEntry && !calls, "Missing selection never activates a different folder");
}

static void TestDownloadCacheCleanup(NSString *sandbox) {
    NSFileManager *manager = NSFileManager.defaultManager;
    NSString *root = [sandbox stringByAppendingPathComponent:@"cache"];
    void (^seed)(NSString *, NSString *) = ^(NSString *relative, NSString *contents) {
        NSString *path = [root stringByAppendingPathComponent:relative];
        [manager createDirectoryAtPath:path.stringByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:NULL];
        CHECK([contents writeToFile:path atomically:YES encoding:NSUTF8StringEncoding error:NULL], "Seed cleanup fixture %s", relative.UTF8String);
    };
    seed(@"whale-chan/themes/whale-chan/1/assets/idle.webp", @"12345");
    seed(@"second-theme/themes/second-theme/2/theme.json", @"1234567");
    seed(@"whale/idle.mp4", @"123");
    seed(@"hash/idle.apng", @"1234");
    seed(@"hash/preview.webp", @"12");
    seed(@"whale/notes.txt", @"keep unknown legacy neighbor");
    seed(@"personal.txt", @"keep unknown root file");
    seed(@"whale-chan/themes/notes.txt", @"keep unknown managed neighbor");
    seed(@"whale-chan/themes/whale-chan/1/assets/notes.txt", @"keep unknown asset neighbor");
    seed(@"unknown/assets/idle.webp", @"keep outside managed layout");
    seed(@"pets/local/theme.json", @"{}");
    seed(@"pets/local/assets/idle.webp", @"keep local source");
    seed(@"my-local/theme.json", @"{}");
    seed(@"my-local/assets/idle.webp", @"keep overlapping theme");
    seed(@"my-local/themes/notes.txt", @"keep inside local theme");
    seed(@"broken-local/theme.json", @"invalid json");
    seed(@"broken-local/themes/broken-local/1/assets/idle.webp", @"keep unselected broken local theme");
    seed(@"incomplete-local/assets/idle.webp", @"keep theme without manifest");
    seed(@"incomplete-local/themes/incomplete-local/1/assets/idle.webp", @"keep incomplete local theme");
    seed(@"second-theme/themes/selected-local/theme.json", @"{}");
    seed(@"second-theme/themes/selected-local/assets/idle.webp", @"keep selected source");
    NSString *outside = [sandbox stringByAppendingPathComponent:@"outside"];
    [manager createDirectoryAtPath:outside withIntermediateDirectories:YES attributes:nil error:NULL];
    NSString *outsideFile = [outside stringByAppendingPathComponent:@"precious.webp"];
    [@"keep symlink target" writeToFile:outsideFile atomically:YES encoding:NSUTF8StringEncoding error:NULL];
    CHECK([manager createSymbolicLinkAtPath:[root stringByAppendingPathComponent:@"whale-chan/themes/link"] withDestinationPath:outside error:NULL],
          "Seed symlink inside managed tree");
    CHECK([manager createSymbolicLinkAtPath:[root stringByAppendingPathComponent:@"hash/linked.webp"] withDestinationPath:outsideFile error:NULL],
          "Seed symlink legacy clip");
    CHECK([manager createSymbolicLinkAtPath:[root stringByAppendingPathComponent:@"linked-project"] withDestinationPath:outside error:NULL],
          "Seed symlink project");
    LCUCThemeCacheStore *store = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:root];
    store.localEntry = @{@"folder": [root stringByAppendingPathComponent:@"second-theme/themes/selected-local"]};
    NSArray *protected = @[root, [root stringByAppendingPathComponent:@"pets"]];
    CHECK([store downloadCacheBytesProtectingDirectories:protected] == 21,
          "Count all managed downloads, excluding local sources, unknown files and symlinks (got %llu, local=%s)",
          [store downloadCacheBytesProtectingDirectories:protected], [[store directoryPath:store.localEntry[@"folder"]] UTF8String]);
    NSError *error = nil;
    CHECK([store clearDownloadCacheProtectingDirectories:protected error:&error] && !error, "Clear managed downloads successfully");
    CHECK([store downloadCacheBytesProtectingDirectories:protected] == 0, "Count and clear use identical inventory");
    for (NSString *relative in @[@"whale-chan/themes/whale-chan/1/assets/idle.webp", @"second-theme/themes/second-theme/2/theme.json",
                                @"whale/idle.mp4", @"hash/idle.apng", @"hash/preview.webp"])
        CHECK(![manager fileExistsAtPath:[root stringByAppendingPathComponent:relative]], "Managed download removed %s", relative.UTF8String);
    for (NSString *relative in @[@"whale/notes.txt", @"personal.txt", @"unknown/assets/idle.webp", @"pets/local/theme.json",
                                @"whale-chan/themes/notes.txt", @"whale-chan/themes/whale-chan/1/assets/notes.txt",
                                @"broken-local/themes/broken-local/1/assets/idle.webp",
                                @"incomplete-local/themes/incomplete-local/1/assets/idle.webp",
                                @"my-local/assets/idle.webp", @"my-local/themes/notes.txt", @"second-theme/themes/selected-local/assets/idle.webp"])
        CHECK([manager fileExistsAtPath:[root stringByAppendingPathComponent:relative]], "Preserve local or unrelated file %s", relative.UTF8String);
    CHECK([manager fileExistsAtPath:outsideFile], "Cache cleanup never follows symlinks");
    LCUCThemeCacheStore *localRoot = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:[root stringByAppendingPathComponent:@"broken-local"]];
    CHECK([localRoot downloadCacheBytesProtectingDirectories:nil] == 0 &&
          [localRoot clearDownloadCacheProtectingDirectories:nil error:&error] && !error &&
          [manager fileExistsAtPath:[root stringByAppendingPathComponent:@"broken-local/themes/broken-local/1/assets/idle.webp"]],
          "Cache root that is itself an invalid local theme stays intact");
    CHECK([store clearDownloadCacheProtectingDirectories:protected error:&error] && !error, "Empty cleanup is idempotent");
    NSString *fileRoot = [sandbox stringByAppendingPathComponent:@"not-a-directory"];
    [@"ordinary file" writeToFile:fileRoot atomically:YES encoding:NSUTF8StringEncoding error:NULL];
    LCUCThemeCacheStore *invalid = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:fileRoot];
    CHECK(![invalid clearDownloadCacheProtectingDirectories:nil error:&error] && error, "Invalid cache root reports failure without deletion");
    CHECK([manager fileExistsAtPath:fileRoot], "Invalid root survives cleanup failure");
    LCUCThemeCacheStore *missing = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:[sandbox stringByAppendingPathComponent:@"absent"]];
    CHECK([missing downloadCacheBytesProtectingDirectories:nil] == 0 &&
          [missing clearDownloadCacheProtectingDirectories:nil error:&error] && !error, "Missing cache is a successful no-op");
}

static NSData *MakeThemeZip(NSString *assetPath, NSData *asset, uint16_t method, uint32_t declaredSize) {
    NSMutableData *zip = [NSMutableData data], *central = [NSMutableData data];
    NSArray *names = @[@"pet/theme.json", assetPath, @"pet/assets/link"];
    NSArray *contents = @[(@"{\"schemaVersion\":1,\"version\":\"1\",\"id\":\"pet\",\"author\":\"test\","
                          "\"viewBox\":{\"x\":0,\"y\":0,\"width\":960,\"height\":960},"
                          "\"states\":{\"idle\":[\"idle.webp\"]}}"), asset, @"../../outside"];
    for (NSUInteger index = 0; index < names.count; index++) {
        NSData *name = [names[index] dataUsingEncoding:NSUTF8StringEncoding];
        NSData *raw = index == 1 ? asset : [contents[index] dataUsingEncoding:NSUTF8StringEncoding];
        uint16_t compression = index == 1 ? method : 0;
        NSData *payload = raw;
        if (compression == 8) {
            uint8_t buffer[128];
            size_t length = compression_encode_buffer(buffer, sizeof(buffer), raw.bytes, raw.length, NULL, COMPRESSION_ZLIB);
            payload = [NSData dataWithBytes:buffer length:length];
        }
        uint32_t size = index == 1 ? declaredSize : (uint32_t)raw.length;
        uint32_t offset = (uint32_t)zip.length;
        uint16_t local[15] = {0x4b50, 0x0403, 20, 0, compression, 0, 0, 0, 0, (uint16_t)payload.length,
                              0, (uint16_t)size, (uint16_t)(size >> 16), (uint16_t)name.length, 0};
        [zip appendBytes:local length:sizeof(local)];
        [zip appendData:name];
        [zip appendData:payload];
        uint16_t record[23] = {0x4b50, 0x0201, 0x314};
        memcpy(record + 3, local + 2, 26);
        record[20] = index == 2 ? S_IFLNK : S_IFREG;
        record[21] = offset;
        [central appendBytes:record length:sizeof(record)];
        [central appendData:name];
    }
    uint16_t end[11] = {0x4b50, 0x0605, 0, 0, 3, 3, (uint16_t)central.length, 0, (uint16_t)zip.length, 0, 0};
    [zip appendData:central];
    [zip appendBytes:end length:sizeof(end)];
    return zip;
}

static void TestArchiveInstall(NSString *sandbox) {
    CHECK(LCUCThemeDownloadLimit(@{@"codex":@YES}) == 20 * 1024 * 1024, "Codex keeps its independent cap");
    CHECK(LCUCThemeDownloadLimit(@{@"bytes":@1}) == 1, "Minimum positive Clawd size");
    CHECK((LCUCThemeDownloadLimit(@{@"codex":@NO, @"bytes":@188754321}) == 188754321),
          "Clawd uses exact catalog bytes beyond the Codex cap");
    CHECK(LCUCThemeDownloadLimit(@{@"bytes":@(256 * 1024 * 1024)}) == 256 * 1024 * 1024,
          "Clawd maximum is inclusive");
    CHECK(!LCUCThemeDownloadLimit(@{}), "Clawd requires catalog bytes");
    for (id invalid in @[@0, @(-1), @YES, @"10", NSNull.null, @1.5, @(NAN), @(INFINITY), @(256 * 1024 * 1024 + 1)])
        CHECK(!LCUCThemeDownloadLimit(@{@"bytes":invalid}), "Reject invalid catalog bytes");
    NSFileManager *manager = NSFileManager.defaultManager;
    NSURL *archive = [NSURL fileURLWithPath:[sandbox stringByAppendingPathComponent:@"download.zip"]];
    NSString *root = [sandbox stringByAppendingPathComponent:@"installed"];
    [manager createDirectoryAtPath:root withIntermediateDirectories:YES attributes:nil error:NULL];
    NSString *target = [root stringByAppendingPathComponent:@"pet"];
    NSString *name = @"pet/assets/idle.webp";
    NSData *webp = MakeSyntheticMinimalWebP();
    uint32_t size = (uint32_t)webp.length;
    NSData *valid = MakeThemeZip(name, webp, 8, size);
    NSMutableDictionary *entry = [@{@"id":@"pet", @"version":@"1"} mutableCopy];
    BOOL (^install)(NSData *, BOOL (^)(void)) = ^BOOL(NSData *data, BOOL (^cancel)(void)) {
        [data writeToURL:archive atomically:YES];
        entry[@"bytes"] = @(data.length);
        entry[@"sha256"] = LCUCSHA256Hex(data);
        NSError *error = nil;
        BOOL success = LCUCInstallThemeArchive(archive, root, entry, cancel, &error);
        CHECK(success || error, "Installation failures include a message");
        return success;
    };
    for (NSString *unsafe in @[@"pet/../../outside", @"pet/../outside", @"pet/assets/../idle.webp",
                                @"/tmp/outside", @"other/assets/idle.svg", @"pet/assets/..\\outside"]) {
        CHECK(!install(MakeThemeZip(unsafe, webp, 0, size), nil), "Reject invalid archive path %s", unsafe.UTF8String);
    }
    CHECK(![manager fileExistsAtPath:[root stringByAppendingPathComponent:@"outside"]], "No traversal side effects");
    CHECK(!install(MakeThemeZip(name, webp, 99, size), nil), "Reject unsupported compression");
    CHECK(!install(MakeThemeZip(name, webp, 8, size - 1), nil), "Reject output larger than the declared length");
    CHECK(!install(MakeThemeZip(name, webp, 0, 49 * 1024 * 1024), nil), "Reject oversized member");
    CHECK(!install([valid subdataWithRange:NSMakeRange(0, valid.length - 4)], nil), "Reject truncated archive");
    CHECK(!install(MakeThemeZip(@"pet/README", webp, 0, size), nil), "Reject missing assets");
    CHECK(!install(MakeThemeZip(@"pet/assets/other.webp", webp, 0, size), nil), "Reject missing idle file");
    NSMutableData *broken = [webp mutableCopy];
    [broken resetBytesInRange:NSMakeRange(12, size - 12)];
    CHECK(!install(MakeThemeZip(name, broken, 0, size), nil), "Reject undecodable WebP despite valid ZIP digest and RIFF header");
    entry[@"version"] = @"2";
    CHECK(!install(valid, nil), "Check theme version");
    entry[@"version"] = @"1";
    for (NSNumber *mismatch in @[@(valid.length - 1), @(valid.length + 1), @(valid.length + 0.5)]) {
        entry[@"bytes"] = mismatch;
        CHECK(!LCUCInstallThemeArchive(archive, root, entry, nil, NULL), "Require exact integer ZIP size even with matching SHA");
    }
    entry[@"bytes"] = @(valid.length);
    entry[@"sha256"] = @"wrong";
    CHECK(!LCUCInstallThemeArchive(archive, root, entry, nil, NULL), "Reject SHA mismatch");
    __block NSUInteger checks = 0;
    CHECK(!install(valid, ^BOOL{ return ++checks >= 3; }), "Cancel partway through extraction");
    checks = 0;
    CHECK(!install(valid, ^BOOL{ return ++checks >= 6; }), "Cancel after core validation before moving staged theme");
    CHECK(![manager contentsOfDirectoryAtPath:root error:NULL].count, "No partial theme or staging folders");
    CHECK(install(valid, nil), "Install stored manifest and deflated asset");
    NSString *asset = [root stringByAppendingPathComponent:name];
    CHECK([[NSData dataWithContentsOfFile:asset] isEqual:webp],
          "Extract exact asset contents");
    CHECK(![manager attributesOfItemAtPath:[target stringByAppendingPathComponent:@"assets/link"] error:NULL],
          "Skip symbolic links");
    [@"user file" writeToFile:asset atomically:YES encoding:NSUTF8StringEncoding error:NULL];
    CHECK(!install(valid, nil) &&
          [[NSString stringWithContentsOfFile:asset encoding:NSUTF8StringEncoding error:NULL] isEqual:@"user file"],
          "Existing theme is never overwritten");
}

static NSData *MakeCodexZip(NSDictionary<NSString *, NSData *> *files, BOOL deflate, NSSet *links) {
    NSMutableData *zip = [NSMutableData data], *central = [NSMutableData data];
    for (NSString *filename in [files.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
        NSData *name = [filename dataUsingEncoding:NSUTF8StringEncoding], *raw = files[filename];
        uint32_t crc = UINT32_MAX;
        for (NSUInteger index=0; index<raw.length; index++) {
            crc ^= ((const uint8_t *)raw.bytes)[index];
            for (NSUInteger bit=0; bit<8; bit++) crc = (crc>>1) ^ ((crc&1) ? 0xedb88320U : 0);
        }
        crc ^= UINT32_MAX;
        NSData *payload = raw;
        if (deflate) {
            NSMutableData *buffer = [NSMutableData dataWithLength:raw.length * 2 + 1024];
            size_t size = compression_encode_buffer(buffer.mutableBytes, buffer.length, raw.bytes, raw.length, NULL, COMPRESSION_ZLIB);
            buffer.length = size;
            payload = buffer;
        }
        uint32_t offset = (uint32_t)zip.length, size = (uint32_t)raw.length;
        uint16_t header[15] = {0x4b50,0x0403,20,0,deflate?8:0,0,0,(uint16_t)crc,(uint16_t)(crc>>16),
            (uint16_t)payload.length,(uint16_t)(payload.length>>16),(uint16_t)size,(uint16_t)(size>>16),(uint16_t)name.length,0};
        [zip appendBytes:header length:sizeof(header)]; [zip appendData:name]; [zip appendData:payload];
        uint16_t record[23] = {0x4b50,0x0201,0x314};
        memcpy(record+3,header+2,26);
        record[20] = [links containsObject:filename] ? S_IFLNK : S_IFREG;
        record[21] = (uint16_t)offset; record[22] = (uint16_t)(offset>>16);
        [central appendBytes:record length:sizeof(record)]; [central appendData:name];
    }
    uint16_t end[11] = {0x4b50,0x0605,0,0,(uint16_t)files.count,(uint16_t)files.count,
        (uint16_t)central.length,(uint16_t)(central.length>>16),(uint16_t)zip.length,(uint16_t)(zip.length>>16),0};
    [zip appendData:central]; [zip appendBytes:end length:sizeof(end)];
    return zip;
}

static void TestSVGTiming(void) {
    LCUCSVGAnimation *animation = [[LCUCSVGAnimation alloc] initWithCSS:@"@keyframes fade {from {opacity:0} to {opacity:1}}"];
    id track = [animation trackForStyle:@{@"animation":@"fade 2s linear infinite", @"animation-delay":@"var(--delay, 0s)", @"--delay":@"500ms"}];
    CHECK(track && animation.duration == 2.5 && ![animation attributesForTrack:track time:0.25][@"opacity"] &&
          [[animation attributesForTrack:track time:1.5][@"opacity"] doubleValue] == 0.5, "Resolve custom delay and include it in cycle length");
    [animation trackForStyle:@{@"animation":@"fade 1s var(--delay, 2s) infinite"}];
    CHECK(animation.duration == 3, "Fallback delay extends the longest track");
    [animation trackForStyle:@{@"animation":@"fade 4s -2s infinite"}];
    CHECK(animation.duration == 4, "Negative delay does not truncate a cycle");
    CHECK([LCUCSVGStaticTransform(@"scale(2)", @"10px 20px") isEqual:@"matrix(2 0 0 2 -10 -20)"],
          "Static CSS uses the animation transform origin");
}

static void TestCodexResources(NSString *sandbox) {
    NSFileManager *manager = NSFileManager.defaultManager;
    NSString *root = [sandbox stringByAppendingPathComponent:@"codex-pets"];
    CHECK([manager createDirectoryAtPath:root withIntermediateDirectories:YES attributes:nil error:NULL], "Create Codex fixture directory");
    LCUCThemeCacheStore *store = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:[sandbox stringByAppendingPathComponent:@"codex-cache"]];
    NSData *(^json)(id) = ^NSData *(id value) { return [NSJSONSerialization dataWithJSONObject:value options:0 error:NULL]; };
    for (NSUInteger version=1; version<=2; version++) @autoreleasepool {
        NSData *sheet = [NSData dataWithContentsOfFile:[NSString stringWithFormat:@"tests/fixtures/codex-pets/v%lu.webp",(unsigned long)version]];
        CGImageRef atlas = LCUCCopyCodexSheet(sheet, version);
        CHECK(atlas && CGImageGetWidth(atlas)==1536 && CGImageGetHeight(atlas)==208*(version==1?9:11), "Validate v%lu atlas",(unsigned long)version);
        CHECK(!LCUCCopyCodexSheet(sheet, version==1?2:1), "Reject mismatched atlas dimensions");
        NSString *themeId = [NSString stringWithFormat:@"codex-pet-%lu",(unsigned long)version];
        NSDictionary *manifest = @{@"id":themeId,@"displayName":@"Synthetic Pet",@"spritesheetPath":@"spritesheet.webp",@"spriteVersionNumber":@(version)};
        NSData *manifestData = json(manifest);
        NSDictionary *files = @{@"pet.json":manifestData,@"spritesheet.webp":sheet};
        NSURL *zip = [NSURL fileURLWithPath:[sandbox stringByAppendingPathComponent:@"codex.zip"]];
        CHECK([MakeCodexZip(files,version==2,nil) writeToURL:zip atomically:YES], "Write Codex ZIP");
        NSDictionary *download = @{@"id":themeId,@"codex":@YES};
        NSError *error = nil;
        CHECK(LCUCInstallThemeArchive(zip,root,download,nil,&error) && !error, "Install native Codex v%lu package",(unsigned long)version);
        NSString *folder = [root stringByAppendingPathComponent:themeId];
        NSDictionary *entry = [store entryForFolder:folder];
        CHECK(entry && [entry[@"codex"] boolValue], "Scan native pet without generated theme.json");
        CHECK([store selectLocalFolder:folder], "Select pet directory");
        LCUCThemeSnapshot *snapshot = entry[@"snapshot"];
        CHECK([[store loadInstalledSnapshotForThemeId:themeId error:NULL].displayName isEqual:@"Synthetic Pet"], "Selected pet snapshot loads");
        CGImageRef preview = [store copyPreviewForSnapshot:snapshot folder:folder];
        CHECK(preview && CGImageGetWidth(preview)==192 && CGImageGetHeight(preview)==208, "Preview contains one cell");
        if (preview) CGImageRelease(preview);
        for (NSUInteger row=0; row<9; row++) {
            NSString *file = LCUCCodexRowFile(row);
            NSString *path = [store assetPathForFile:file themeId:themeId version:snapshot.version];
            CHECK([path.lastPathComponent isEqual:@"spritesheet.webp"] && [store isAssetReady:file themeId:themeId version:snapshot.version], "Virtual action resolves to local sprite sheet");
            LCUCThemeRollingClip *clip = LCUCOpenThemeClip(path,file,192);
            CHECK(clip && clip.frameCount==LCUCCodexDelays(row).count && clip.frameCount<=8, "Row uses adapter frame counts");
            CGImageRef frame = [clip copyFrameCGImageAtIndex:clip.frameCount-1];
            uint8_t pixel[4] = {0};
            CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
            CGContextRef context = CGBitmapContextCreate(pixel,1,1,8,4,space,(CGBitmapInfo)kCGImageAlphaPremultipliedLast);
            CGColorSpaceRelease(space);
            if (frame) CGContextDrawImage(context,CGRectMake(0,0,1,1),frame);
            CGContextRelease(context);
            CHECK(frame && CGImageGetWidth(frame)==192 && abs((int)pixel[0]-(20+(int)row*20))<=1 &&
                  abs((int)pixel[1]-(20+((int)clip.frameCount-1)*25))<=1, "Crop selects correct row and column without flipping");
            if (frame) CGImageRelease(frame);
            BOOL ended = NO;
            CHECK([clip frameIndexForElapsedMs:clip.totalDurationMs loop:NO didFinishOneShot:&ended]==clip.frameCount-1 && ended, "One-shot holds last frame");
            CHECK([clip frameIndexForElapsedMs:clip.totalDurationMs loop:YES didFinishOneShot:&ended]==0 && !ended, "Loop wraps to first frame");
            [clip purgeNonCurrentFramesExceptIndex:0];
            CHECK([clip residentFrameCount]<=1 && ![clip copyFrameCGImageAtIndex:99], "No full animation frame cache");
        }
        if (atlas) CGImageRelease(atlas);
        CHECK(!LCUCInstallThemeArchive(zip,root,download,nil,&error), "Existing local pet folder is protected");
        CHECK([manager fileExistsAtPath:[folder stringByAppendingPathComponent:@"pet.json"]], "Existing pet survives duplicate installation");
        CHECK([store clearDownloadCacheProtectingDirectories:@[root] error:&error] &&
              [manager fileExistsAtPath:[folder stringByAppendingPathComponent:@"spritesheet.webp"]], "Clearing downloads preserves local Codex pet");
        CHECK([manager removeItemAtPath:folder error:NULL], "Remove synthetic pet after test");
        NSMutableDictionary *unsafe = [files mutableCopy];
        for (NSString *name in @[@"../escape",@"/escape",@"extra.txt",@"pet.json/evil",@"folder/spritesheet.webp"]) {
            unsafe[name]=[@"invalid" dataUsingEncoding:NSUTF8StringEncoding];
            [MakeCodexZip(unsafe,NO,nil) writeToURL:zip atomically:YES];
            CHECK(!LCUCInstallThemeArchive(zip,root,download,nil,&error) && ![manager fileExistsAtPath:folder], "Reject extra or unsafe entry and clean staging");
            [unsafe removeObjectForKey:name];
        }
        [MakeCodexZip(@{@"pet.json":manifestData},NO,nil) writeToURL:zip atomically:YES];
        CHECK(!LCUCInstallThemeArchive(zip,root,download,nil,&error), "Reject missing sheet");
        [MakeCodexZip(files,NO,nil) writeToURL:zip atomically:YES];
        CHECK(!LCUCInstallThemeArchive(zip,root,download,^BOOL{return YES;},&error), "Cancel Codex install before writing");
        __block NSUInteger ticks=0;
        CHECK(!LCUCInstallThemeArchive(zip,root,download,^BOOL{return ++ticks>=3;},&error) && ![manager fileExistsAtPath:folder], "Cancel mid extraction cleans staged files");
        NSMutableData *corrupt=[MakeCodexZip(files,NO,nil) mutableCopy];
        ((uint8_t *)corrupt.mutableBytes)[30+8] ^= 1;
        [corrupt writeToURL:zip atomically:YES];
        CHECK(!LCUCInstallThemeArchive(zip,root,download,nil,&error), "CRC rejects corrupted payload without catalog SHA");
        [MakeCodexZip(files,NO,[NSSet setWithObject:@"spritesheet.webp"]) writeToURL:zip atomically:YES];
        CHECK(!LCUCInstallThemeArchive(zip,root,download,nil,&error), "Symlink sprite is never followed or installed");

        NSString *assets = [folder stringByAppendingPathComponent:@"assets"];
        NSString *sheetPath = [assets stringByAppendingPathComponent:@"spritesheet.webp"];
        NSString *themePath = [folder stringByAppendingPathComponent:@"theme.json"];
        NSString *idle = @"codex-pet-idle-loop.svg";
        NSDictionary *states = @{@"idle":@[idle], @"thinking":@[@"codex-pet-review-loop.svg"],
            @"sleeping":@[@"codex-pet-idle-static.svg"], @"working":@[@"codex-pet-running-loop.svg"]};
        NSMutableDictionary *wrapper = [@{@"schemaVersion":@1, @"version":@"1.0.0", @"name":@"Wrapped Pet",
            @"source":@{@"type":@"codex-pet", @"spriteVersionNumber":@(version), @"spritesheetPath":@"spritesheet.webp"},
            @"viewBox":@{@"x":@0, @"y":@0, @"width":@192, @"height":@208}, @"states":states,
            @"reactions":@{@"double":@{@"files":@[@"codex-pet-waving-once.svg"], @"duration":@700}},
            @"miniMode":@{@"supported":@NO}} mutableCopy];
        NSData *svg = [@"<svg><image href='spritesheet.webp'/></svg>" dataUsingEncoding:NSUTF8StringEncoding];
        CHECK([manager createDirectoryAtPath:assets withIntermediateDirectories:YES attributes:nil error:NULL] &&
              [svg writeToFile:[assets stringByAppendingPathComponent:idle] atomically:YES] &&
              [json(wrapper) writeToFile:themePath atomically:YES], "Create Clawd wrapper without pet.json");
        CHECK(![store entryForFolder:folder], "Reject wrapper without its atlas");
        CHECK([sheet writeToFile:sheetPath atomically:YES] && [store selectLocalFolder:nil], "Install wrapper atlas");
        entry = [store entryForFolder:folder];
        snapshot = entry[@"snapshot"];
        CHECK([entry[@"codex"] boolValue] && !snapshot.miniSupported && [snapshot.displayName isEqual:@"Wrapped Pet"] &&
              [snapshot.version isEqual:@"1.0.0"], "Preserve wrapper metadata and disabled mini mode");
        preview = [store copyPreviewForSnapshot:snapshot folder:folder];
        CHECK(preview && CGImageGetWidth(preview)==192 && CGImageGetHeight(preview)==208 && !store.localEntry,
              "Wrapped pet preview shows one native cell without selection");
        if (preview) CGImageRelease(preview);
        CHECK([store selectLocalFolder:folder], "Select Clawd wrapper");
        CHECK(LCUCCodexRow([snapshot primaryFileForState:@"thinking" mini:NO])==8 &&
              LCUCCodexRow([snapshot.reactionFiles[@"double"] firstObject])==3, "Map wrapper states and reactions");
        for (NSString *file in [snapshot.allReferencedFiles arrayByAddingObjectsFromArray:@[LCUCCodexRowFile(1), LCUCCodexRowFile(2)]]) {
            NSString *path = [store assetPathForFile:file themeId:themeId version:snapshot.version];
            LCUCThemeRollingClip *clip = LCUCOpenThemeClip(path, file, 144);
            NSUInteger count = [file isEqual:@"codex-pet-idle-static.svg"] ? 1 : LCUCCodexDelays(LCUCCodexRow(file)).count;
            CHECK([path isEqual:sheetPath] && [clip isKindOfClass:LCUCCodexClip.class] && clip.frameCount==count,
                  "Wrapper and drag files use native atlas frames");
        }
        wrapper[@"source"] = @{@"type":@"codex-pet", @"spriteVersionNumber":@(version==1?2:1)};
        CHECK([json(wrapper) writeToFile:themePath atomically:YES] && ![store entryForFolder:folder], "Reject wrong wrapper atlas version");
        [wrapper removeObjectForKey:@"source"];
        [wrapper removeObjectForKey:@"miniMode"];
        if (version==1) CHECK([json(wrapper) writeToFile:themePath atomically:YES] &&
            [store selectLocalFolder:folder] && [store.localEntry[@"snapshot"] miniSupported], "Legacy wrapper defaults to mini support");
        CHECK([store selectLocalFolder:nil] && [manager removeItemAtPath:folder error:NULL], "Remove synthetic wrapper");
    }
    CHECK([store scanThemeDirectory:root].count==0 && [manager contentsOfDirectoryAtPath:root error:NULL].count==0, "Failed installs leave no visible or staging directories");
}

int main(void) {
    @autoreleasepool {
        NSString *sandbox = [NSTemporaryDirectory() stringByAppendingPathComponent:
                             [@"LCUCThemeTest-" stringByAppendingString:NSUUID.UUID.UUIDString]];
        [NSFileManager.defaultManager createDirectoryAtPath:sandbox withIntermediateDirectories:YES attributes:nil error:nil];

        // 0. 模拟旧 AnimLRU 3 个单片文件在 Documents/LCUCAnimCache/whale/*.mp4
        NSString *legacyWhaleDir = [sandbox stringByAppendingPathComponent:@"whale"];
        [NSFileManager.defaultManager createDirectoryAtPath:legacyWhaleDir withIntermediateDirectories:YES attributes:nil error:nil];
        NSArray *legacyClips = @[@"idle.mp4", @"working.mp4", @"done.mp4"];
        for (NSString *lf in legacyClips) {
            [@"legacy-mp4-data" writeToFile:[legacyWhaleDir stringByAppendingPathComponent:lf]
                                 atomically:YES encoding:NSUTF8StringEncoding error:nil];
        }

        // 1. 构造本地主题并验证在线单片缓存兼容性
        // 这里检验损坏包、断网回退、连续轮换 > 3 个主题动作无反复下载、且旧 3 个单片不受影响
        NSData *minWebP = MakeSyntheticMinimalWebP();
        CHECK(LCUCThemeIsPermitted(@"new-local-theme_2"),
              "Permit arbitrary safe local theme IDs");
        CHECK(!LCUCThemeIsPermitted(@"../unsafe") && !LCUCThemeIsPermitted(@"Theme.Name") &&
              !LCUCThemeIsPermitted(@"鲸鱼娘"),
              "Reject unsafe or non-ASCII theme IDs");
        TestLegacyPreferences();
        TestThemeDirectory([sandbox stringByAppendingPathComponent:@"Documents"], minWebP);
        TestDownloadCacheCleanup([sandbox stringByAppendingPathComponent:@"Cleanup"]);
        TestArchiveInstall(sandbox);
        TestSVGTiming();
        TestCodexResources(sandbox);
        CHECK(LCUCThemeValidateAssetData(minWebP, @"webp", NULL), "Minimal synthetic WebP decodes cleanly");
        CHECK(!LCUCThemeValidateAssetData([@"<html>404 SPA</html>" dataUsingEncoding:NSUTF8StringEncoding], @"webp", NULL),
              "Reject HTML fallback page disguised as webp");
        CHECK(!LCUCThemeValidateAssetData(MakeSyntheticPNG(255, 0, 0, 255), @"webp", NULL),
              "Reject PNG disguised with .webp extension");

        // 3. 逐帧时间轴与透明清除残影验证 + 滚动预解码内存上限验证
        NSArray<NSNumber *> *varDelays = @[@0.04, @0.08, @0.12, @0.05, @0.20, @0.04, @0.06, @0.10, @0.04, @0.15, @0.04, @0.08];
        // 总时长 = 1.00 秒 = 1000 ms
        NSData *apngData = MakeSyntheticMultiFrameAPNG(varDelays);
        NSString *apngPath = [sandbox stringByAppendingPathComponent:@"synthetic_var.apng"];
        [apngData writeToFile:apngPath atomically:YES];

        LCUCThemeRollingClip *clip = [LCUCThemeRollingClip clipWithFilePath:apngPath maxPixelSize:128];
        CHECK(clip != nil && clip.frameCount == 12, "RollingClip loaded 12 APNG frames");
        CHECK(fabs(clip.totalDurationMs - 1000.0) < 15.0, "Total single-round duration matches sum of variable delays (%.1fms)", clip.totalDurationMs);

        // 验证非均匀帧时间轴：t=30ms -> frame 0; t=60ms -> frame 1 (40..120); t=150ms -> frame 2 (120..240); t=350ms -> frame 4 (290..490)
        BOOL fin = NO;
        CHECK([clip frameIndexForElapsedMs:30.0 loop:NO didFinishOneShot:&fin] == 0 && !fin, "Elapsed 30ms -> frame 0");
        CHECK([clip frameIndexForElapsedMs:60.0 loop:NO didFinishOneShot:&fin] == 1 && !fin, "Elapsed 60ms -> frame 1");
        CHECK([clip frameIndexForElapsedMs:150.0 loop:NO didFinishOneShot:&fin] == 2 && !fin, "Elapsed 150ms -> frame 2");
        CHECK([clip frameIndexForElapsedMs:350.0 loop:NO didFinishOneShot:&fin] == 4 && !fin, "Elapsed 350ms -> frame 4");
        CHECK([clip frameIndexForElapsedMs:1050.0 loop:NO didFinishOneShot:&fin] == 11 && fin, "One-shot finishes at >=1000ms");

        // 验证帧 1 的象限 0（第 0 帧绘制处 x=2..14, y=2..14）已透明无残影
        CGImageRef f1 = [clip copyFrameCGImageAtIndex:1];
        CHECK(f1 != NULL, "Decoded frame 1");
        if (f1) {
            size_t w = CGImageGetWidth(f1), h = CGImageGetHeight(f1);
            uint8_t *px = calloc(w * h, 4);
            CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
            CGContextRef c = CGBitmapContextCreate(px, w, h, 8, w * 4, cs, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
            CGColorSpaceRelease(cs);
            CGContextDrawImage(c, CGRectMake(0, 0, w, h), f1);
            CGContextRelease(c);
            // CoreGraphics bitmap buffer 行 0 对应绘制顶边 (CG y = 64 - 8 = 56)，行 56 对应底边 (CG y = 8)
            size_t rowBottom = h - 1 - (size_t)(h * 8 / 64);
            size_t p0x = (size_t)(w * 8 / 64);
            uint8_t prevAlpha = px[(rowBottom * w + p0x) * 4 + 3];
            size_t p1x = (size_t)(w * 24 / 64);
            uint8_t curAlpha = px[(rowBottom * w + p1x) * 4 + 3];
            CHECK(prevAlpha == 0 && curAlpha > 200, "No transparent ghosting across APNG frames (prevA=%d, curA=%d)", prevAlpha, curAlpha);
            free(px);
            CGImageRelease(f1);
        }

        // 验证滚动预解码窗口限制：12 帧片段推进整轮，常驻帧数始终 <= window(3)+2 = 5，绝不把 12 帧全驻留
        for (NSUInteger f = 0; f < 12; f++) {
            [clip prefetchWindowFromIndex:f windowSize:3];
            PumpMainLoopMs(15);
            CHECK([clip residentFrameCount] <= 5, "Rolling window caps resident frames (got %lu)", (unsigned long)[clip residentFrameCount]);
        }
        // 内存警告淘汰非当前帧
        [clip purgeNonCurrentFramesExceptIndex:4];
        CHECK([clip residentFrameCount] <= 1, "Memory warning purges all non-current frames");

        // 4. 验证连续轮换 7 个主题动作文件：不会像旧 AnimLRU 那样互相驱逐，无重复下载，且旧 3 个 mp4 完好无损
        LCUCThemeCacheStore *store = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:sandbox];
        NSString *whaleManifestPath = @"tests/fixtures/whale-chan/theme.json";
        NSString *whaleLicPath = @"tests/fixtures/whale-chan/LICENSE";
        NSData *realWhaleManifest = [NSData dataWithContentsOfFile:whaleManifestPath];
        NSData *realWhaleLic = [NSData dataWithContentsOfFile:whaleLicPath];
        CHECK(realWhaleManifest.length && realWhaleLic.length, "Pinned offline bootstrap fixtures are present");
        if (realWhaleManifest.length && realWhaleLic.length) {
            NSMutableDictionary<NSString *, NSNumber *> *dlCounts = [NSMutableDictionary dictionary];
            __block BOOL simulateOffline = NO;
            __block BOOL simulateCorrupt = NO;
            store.customFetcher = ^(NSURL *url, void (^completion)(NSData *, NSInteger, NSError *)) {
                if (simulateOffline) {
                    completion(nil, 0, [NSError errorWithDomain:NSURLErrorDomain code:-1009 userInfo:@{NSLocalizedDescriptionKey: @"offline"}]);
                    return;
                }
                NSString *last = url.lastPathComponent;
                dlCounts[last] = @([dlCounts[last] intValue] + 1);
                if ([last isEqualToString:@"theme.json"]) {
                    completion(simulateCorrupt ? [@"bad" dataUsingEncoding:NSUTF8StringEncoding] : realWhaleManifest, 200, nil);
                } else if ([last isEqualToString:@"LICENSE"]) {
                    completion(realWhaleLic, 200, nil);
                } else {
                    completion(simulateCorrupt ? [@"corrupt" dataUsingEncoding:NSUTF8StringEncoding] : minWebP, 200, nil);
                }
            };

            // 首批安装
            __block LCUCThemeSnapshot *installedSnap = nil;
            [store bootstrapTheme:kLCUCThemeIdWhale progress:nil completion:^(LCUCThemeSnapshot *s, NSString *e) {
                installedSnap = s;
            }];
            PumpMainLoopMs(120);
            CHECK(installedSnap != nil && [installedSnap.version isEqualToString:@"1.0.2"], "Whale 1.0.2 bootstrapped atomically");
            [store prefetchForSnapshot:installedSnap onLeft:NO];
            PumpMainLoopMs(30);
            CHECK(dlCounts.count == installedSnap.coreBootstrapFiles.count + 2, "No optional action prefetched");

            // 连续按需加载并轮换 7 个动作（超过旧 LRU=3 上限）
            NSArray *sevenActions = @[
                @"whale-chan-mini-idle.webp", @"whale-chan-mini-peek.webp", @"whale-chan-mini-peek-hold.webp",
                @"whale-chan-mini-working.webp", @"whale-chan-mini-alert.webp", @"whale-chan-mini-happy.webp",
                @"whale-chan-mini-sleep-idle.webp"
            ];
            for (int cycle = 0; cycle < 3; cycle++) {
                for (NSString *fn in sevenActions) {
                    __block BOOL ok = NO;
                    [store ensureAsset:fn snapshot:installedSnap completion:^(BOOL r, NSString *p) { ok = r; }];
                    PumpMainLoopMs(20);
                    CHECK(ok, "Action %s ready in cycle %d", fn.UTF8String, cycle);
                }
            }
            for (NSString *fn in sevenActions) {
                CHECK([dlCounts[fn] intValue] == 1, "Action %s downloaded exactly once across 3 rotations (got %d)",
                      fn.UTF8String, [dlCounts[fn] intValue]);
            }

            // 断网 / 损坏包 / 空间不足回退：已安装的活动版本不受破坏
            simulateOffline = YES;
            __block BOOL offlineFailHandled = NO;
            [store ensureAsset:@"whale-chan-rain.webp" snapshot:installedSnap completion:^(BOOL r, NSString *p) {
                offlineFailHandled = !r;
            }];
            PumpMainLoopMs(20);
            CHECK(offlineFailHandled, "Offline missing optional asset fails gracefully");
            CHECK([store loadInstalledSnapshotForThemeId:kLCUCThemeIdWhale error:nil] != nil,
                  "Installed theme remains intact when offline");

            simulateOffline = NO; simulateCorrupt = YES;
            __block BOOL corruptRejected = NO;
            [store ensureAsset:@"whale-chan-rain.webp" snapshot:installedSnap completion:^(BOOL r, NSString *p) {
                corruptRejected = !r;
            }];
            PumpMainLoopMs(20);
            CHECK(corruptRejected && ![store isAssetReady:@"whale-chan-rain.webp" themeId:kLCUCThemeIdWhale version:@"1.0.2"],
                  "Corrupt asset rejected before touching cache");

            // 空间紧张回收：只删非核心可再下载文件，核心 4 文件 + 当前播放文件保留
            [store evictNonCoreAssetsForSnapshot:installedSnap
                                  protectedFiles:[NSSet setWithObject:@"whale-chan-mini-happy.webp"]];
            for (NSString *cf in [installedSnap coreBootstrapFiles]) {
                CHECK([store isAssetReady:cf themeId:kLCUCThemeIdWhale version:@"1.0.2"],
                      "Core asset %s protected during low-disk eviction", cf.UTF8String);
            }
            CHECK([store isAssetReady:@"whale-chan-mini-happy.webp" themeId:kLCUCThemeIdWhale version:@"1.0.2"],
                  "Currently playing asset protected during eviction");
            CHECK(![store isAssetReady:@"whale-chan-mini-working.webp" themeId:kLCUCThemeIdWhale version:@"1.0.2"],
                  "Non-core asset evicted cleanly");
        }

        // 5. 核对旧 3 个单片文件完全不受主题下载/回收/清理影响
        [store clearThemeCache:kLCUCThemeIdWhale];
        for (NSString *lf in legacyClips) {
            CHECK([NSFileManager.defaultManager fileExistsAtPath:[legacyWhaleDir stringByAppendingPathComponent:lf]],
                  "Legacy 3-clip LRU file %s untouched", lf.UTF8String);
        }

        [NSFileManager.defaultManager removeItemAtPath:sandbox error:nil];
        printf("ThemeResource unit tests finished: %d passed, %d failed\n", gPass, gFail);
        return gFail == 0 ? 0 : 1;
    }
}
