// test_theme_resource.m — 资源层与逐帧解码器离线单测（覆盖文档 2.5 & 3.1 步骤 3 验收条件）
#import "LCUCThemeResource.h"
#include <stdio.h>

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

static void TestLocalImport(NSString *sandbox, NSData *webp) {
    NSFileManager *manager = NSFileManager.defaultManager;
    CHECK(!LCUCThemeCachePath(sandbox, @"MyCache", NO), "Missing persisted folder signals fallback");
    NSString *custom = LCUCThemeCachePath(sandbox, @"MyCache", YES);
    CHECK([custom isEqual:[sandbox stringByAppendingPathComponent:@"MyCache"]], "Custom cache inside Documents");
    CHECK([LCUCThemeCachePath(sandbox, @"MyCache", NO) isEqual:custom], "Reuse custom cache");
    for (NSString *invalid in @[@"../Cache", @"a/b", @"LCUCThemesLocal", @".", @"LCUCWhaleCache"])
        CHECK(!LCUCThemeCachePath(sandbox, invalid, YES), "Reject unsafe or reserved path");
    [manager createSymbolicLinkAtPath:[sandbox stringByAppendingPathComponent:@"Alias"] withDestinationPath:custom error:NULL];
    CHECK(!LCUCThemeCachePath(sandbox, @"Alias", NO), "Symlink cache root signals fallback");
    NSString *source = [sandbox stringByAppendingPathComponent:@"Selected"];
    NSURL *folder = [NSURL fileURLWithPath:source isDirectory:YES];
    NSString *assets = [source stringByAppendingPathComponent:@"assets"];
    NSString *manifest = [source stringByAppendingPathComponent:@"theme.json"];
    NSString *idle = [assets stringByAppendingPathComponent:@"idle.webp"];
    [manager createDirectoryAtPath:assets withIntermediateDirectories:YES attributes:nil error:NULL];
    for (NSString *file in @[@"idle.webp", @"mini.webp", @"poke.webp"])
        [webp writeToFile:[assets stringByAppendingPathComponent:file] atomically:YES];
    [@"local license" writeToFile:[source stringByAppendingPathComponent:@"LICENSE"]
                      atomically:YES encoding:NSUTF8StringEncoding error:NULL];
    NSMutableDictionary *json = [@{
        @"schemaVersion": @1, @"name": @{@"en": @"Whale-chan"}, @"version": @"2.0",
        @"author": @"rullerzhou", @"license": @"CC BY-NC-SA 4.0",
        @"viewBox": @{@"x": @0, @"y": @0, @"width": @100, @"height": @100},
        @"states": @{@"idle": @[@"idle.webp"]},
        @"miniMode": @{@"supported": @YES, @"offsetRatio": @0.45,
                       @"states": @{@"mini-idle": @[@"mini.webp"]}}
    } mutableCopy];
    void (^save)(void) = ^{
        [[NSJSONSerialization dataWithJSONObject:json options:0 error:NULL] writeToFile:manifest atomically:YES];
    };
    NSString *theme = kLCUCThemeIdWhale;
    LCUCThemeCacheStore *store = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:
                                 [sandbox stringByAppendingPathComponent:@"Cache"]];
    NSString *failure = nil;
    json[@"id"] = kLCUCThemeIdHash;
    save();
    CHECK(![store importLocalFolder:folder error:&failure] && ![store hasLocalTheme:kLCUCThemeIdHash],
          "Explicit Hash ID blocked despite Whale name");
    [json removeObjectForKey:@"id"];
    save();
    CHECK([store importLocalFolder:folder error:&failure], "Import local Whale: %s", failure.UTF8String);
    json[@"version"] = @"2.1";
    save();
    CHECK([store importLocalFolder:folder error:&failure], "Atomic replacement: %s", failure.UTF8String);
    [@"invalid" writeToFile:idle atomically:YES encoding:NSUTF8StringEncoding error:NULL];
    json[@"version"] = @"2.2";
    save();
    CHECK(![store importLocalFolder:folder error:&failure] && failure.length, "Reject corrupt replacement");
    [manager removeItemAtPath:idle error:NULL];
    [manager createSymbolicLinkAtPath:idle withDestinationPath:[assets stringByAppendingPathComponent:@"mini.webp"] error:NULL];
    CHECK(![store importLocalFolder:folder error:&failure], "Reject linked asset");
    [manager removeItemAtPath:source error:NULL];
    store = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:[sandbox stringByAppendingPathComponent:@"OtherCache"]];
    [store _writeVersionIndex:@{@"active": @"1.0.2"} forThemeId:theme];
    NSString *online = [[store versionDirForThemeId:theme version:@"1.0.2"] stringByAppendingPathComponent:@"assets"];
    [manager createDirectoryAtPath:online withIntermediateDirectories:YES attributes:nil error:NULL];
    [webp writeToFile:[online stringByAppendingPathComponent:@"absent.webp"] atomically:YES];
    CHECK(![store isAssetReady:@"absent.webp" themeId:theme version:@"1.0.2"], "Never mix online assets into local theme");
    __block int calls = 0;
    store.customFetcher = ^(NSURL *url, void (^finish)(NSData *, NSInteger, NSError *)) {
        calls++;
        finish(nil, 404, nil);
    };
    CHECK([store hasLocalTheme:theme] && [[store activeVersionForThemeId:theme] isEqual:@"2.1"],
          "Last valid import survives cache change and source removal");
    CHECK([[store licenseTextForThemeId:theme version:nil] isEqual:@"local license"], "Offline license");
    __block LCUCThemeSnapshot *snapshot = nil;
    [store bootstrapTheme:theme progress:nil completion:^(LCUCThemeSnapshot *result, NSString *message) {
        snapshot = result;
    }];
    PumpMainLoopMs(30);
    CHECK([snapshot.version isEqual:@"2.1"], "Local bootstrap takes precedence");
    [store prefetchForSnapshot:snapshot onLeft:YES];
    [store evictNonCoreAssetsForSnapshot:snapshot protectedFiles:nil];
    [store clearThemeCache:theme];
    __block BOOL missing = NO, found = NO;
    [store ensureAsset:@"absent.webp" snapshot:snapshot completion:^(BOOL ok, NSString *path) { missing = !ok && !path; }];
    [store ensureAsset:@"poke.webp" snapshot:snapshot completion:^(BOOL ok, NSString *path) {
        found = ok && [path hasSuffix:@"/LCUCThemesLocal/whale-chan/assets/poke.webp"];
    }];
    PumpMainLoopMs(30);
    CHECK(found && missing && !calls, "Local optional assets survive eviction, misses never download");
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

        LCUCThemeCacheStore *store = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:sandbox];

        // 1. 未授权 Hash 门控拦截：即使磁盘预置了 hash/themes/hash-sage/1.0.0/theme.json，也不得读取、不得发网路请求
        NSString *preseededHash = [[[sandbox stringByAppendingPathComponent:@"hash/themes/hash-sage/1.0.0"]
                                    stringByStandardizingPath] copy];
        [NSFileManager.defaultManager createDirectoryAtPath:[preseededHash stringByAppendingPathComponent:@"assets"]
                                withIntermediateDirectories:YES attributes:nil error:nil];
        [@"{\"schemaVersion\":1}" writeToFile:[preseededHash stringByAppendingPathComponent:@"theme.json"]
                                   atomically:YES encoding:NSUTF8StringEncoding error:nil];
        __block int networkCalls = 0;
        store.customFetcher = ^(NSURL *url, void (^completion)(NSData *, NSInteger, NSError *)) {
            networkCalls++;
            completion(nil, 403, nil);
        };
        CHECK([store loadInstalledSnapshotForThemeId:kLCUCThemeIdHash error:nil] == nil,
              "Gate must block reading pre-existing Hash cache");
        __block BOOL bootDone = NO; __block LCUCThemeSnapshot *bootSnap = nil;
        [store bootstrapTheme:kLCUCThemeIdHash progress:nil completion:^(LCUCThemeSnapshot *s, NSString *e) {
            bootSnap = s; bootDone = YES;
        }];
        PumpMainLoopMs(30);
        CHECK(bootDone && bootSnap == nil && networkCalls == 0,
              "Gate must block Hash bootstrap BEFORE any network call (calls=%d)", networkCalls);

        // 2. 构造符合批准摘要的测试版或者直接用真实批准 theme.json 结构的离线测试
        // 这里检验损坏包、断网回退、连续轮换 > 3 个主题动作无反复下载、且旧 3 个单片不受影响
        NSData *minWebP = MakeSyntheticMinimalWebP();
        TestLocalImport([sandbox stringByAppendingPathComponent:@"Documents"], minWebP);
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
        NSString *whaleManifestPath = @"/Users/dompling/Library/Application Support/clawd-on-desk/themes/whale-chan/theme.json";
        NSString *whaleLicPath = @"/Users/dompling/Library/Application Support/clawd-on-desk/themes/whale-chan/LICENSE";
        NSData *realWhaleManifest = [NSData dataWithContentsOfFile:whaleManifestPath];
        NSData *realWhaleLic = [NSData dataWithContentsOfFile:whaleLicPath];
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
