#pragma once
#import <Foundation/Foundation.h>
#include <stdlib.h>

@interface NSUserDefaults (LCUCStorageAccess)
+ (NSUserDefaults *)lcUserDefaults;
+ (NSUserDefaults *)lcSharedDefaults;
+ (NSString *)lcAppGroupPath;
+ (bool)isLiveProcess;
@end

static inline NSString *LCUCHostHome(void) {
    const char *value = getenv("LC_HOME_PATH");
    NSString *home = value ? [NSString stringWithUTF8String:value] : nil;
    return home.isAbsolutePath ? home : nil;
}

static inline NSString *LCUCDocuments(void) {
    NSString *home = LCUCHostHome();
    if (home) return [home stringByAppendingPathComponent:@"Documents"];
    return NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
}

// 插件文件统一收纳：Documents/LCUpdateChecker/{config,logs,pets,cache,themes,downloads,custom}
// 旧版散在 Documents 一级（LCUC.log/LCUCShared.plist/pets/LCUCAnimCache/…），文件 App 里乱显示；
// 0.7.16 起全部归到这一个文件夹，旧文件启动时自动迁移合并（见 LCUCMigratePluginFiles）。
static inline NSString *LCUCPluginRoot(NSString *docs) {
    return docs.length ? [docs stringByAppendingPathComponent:@"LCUpdateChecker"] : nil;
}
static inline NSString *LCUCDefaultPetsRelative(void) { return @"LCUpdateChecker/pets"; }
static inline NSString *LCUCAnimCacheRoot(NSString *docs) {
    NSString *r = LCUCPluginRoot(docs);
    return r ? [r stringByAppendingPathComponent:@"cache"] : nil;
}
static inline NSString *LCUCCustomAvatarPath(NSString *docs) {
    NSString *r = LCUCPluginRoot(docs);
    return r ? [r stringByAppendingPathComponent:@"custom/LCUCFloatAvatar.img"] : nil;
}
static inline BOOL LCUCIsDefaultPetsDir(NSString *dir) {
    return [dir isEqual:@"pets"] || [dir isEqual:LCUCDefaultPetsRelative()];
}

static inline NSUserDefaults *LCUCHostDefaults(void) {
    if ([NSUserDefaults respondsToSelector:@selector(isLiveProcess)] && NSUserDefaults.isLiveProcess) return nil;
    NSUserDefaults *host = [NSUserDefaults respondsToSelector:@selector(lcUserDefaults)] ? NSUserDefaults.lcUserDefaults : nil;
    if (host) return host;
    NSString *home = LCUCHostHome();
    if (home && ![home.stringByStandardizingPath isEqual:NSHomeDirectory().stringByStandardizingPath]) return nil;
    return NSUserDefaults.standardUserDefaults;
}

static inline void LCUCMigrateLegacyPreferences(NSUserDefaults *legacy, NSUserDefaults *shared) {
    NSString *marker = @"LCUC.legacyMigration.v2";
    if (!legacy || !shared || legacy == shared || [shared boolForKey:marker]) return;
    NSDictionary *values = legacy.dictionaryRepresentation;
    for (NSString *key in values) {
        if (![key hasPrefix:@"LCUC."] || [key isEqual:@"LCUC.starting"] ||
            [key isEqual:@"LCUC.bannerClass"] || [key isEqual:@"LCUC.lastDiag"] ||
            ([key.lowercaseString containsString:@"token"] &&
             ![key isEqual:@"LCUC.tokenSet"] && ![key isEqual:@"LCUC.tokenInfo"])) continue; // token 本体在钥匙串，标记/额度信息可迁移
        if (![shared objectForKey:key]) [shared setObject:values[key] forKey:key];
    }
    [shared setBool:YES forKey:marker];
}

static inline NSUserDefaults *UD(void) {
    static NSUserDefaults *shared;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSUserDefaults *legacy = NSUserDefaults.standardUserDefaults;
        if ([NSUserDefaults respondsToSelector:@selector(lcSharedDefaults)]) shared = NSUserDefaults.lcSharedDefaults;
        if (!shared) shared = LCUCHostDefaults();
        if (!shared) shared = NSUserDefaults.standardUserDefaults; // guest 兜底，绝不返回 nil 让设置全读默认值
        LCUCMigrateLegacyPreferences(legacy, shared);
    });
    return shared;
}

// 跨进程共享文件：guest(LiveProcess) 里 lcSharedDefaults 可能为空、UD() 读不到本体设置，
// guest 读不到本体设置就是这个原因。关键宠物设置/认领心跳走共享 plist 文件，
// AppGroup 与 LC Documents 双写双读（取较新一份），本体与 guest 都能到达。
// LC 本体 Documents 推导：guest 的 home 在本体 Documents/Applications/<App>/… 之下，
// guest 自己的 Documents 不是本体 Documents。旧版共享文件写 guest 自己目录，
// 本体写的开关 guest 永远读不到（开关无效真因之一）。从祖先链找回本体 Documents。
static inline NSString *LCUCHostDocuments(void) {
    NSMutableArray *candidates = [NSMutableArray array];
    NSString *envHome = LCUCHostHome(); if (envHome) [candidates addObject:envHome];
    [candidates addObject:NSHomeDirectory()];
    NSString *docs = LCUCDocuments(); if (docs) [candidates addObject:docs];
    for (NSString *path in candidates) {
        NSArray *parts = path.pathComponents;
        for (NSUInteger i = 0; i + 1 < parts.count; i++) {
            if ([parts[i] isEqual:@"Documents"] && [parts[i + 1] isEqual:@"Applications"]) {
                return [NSString pathWithComponents:[parts subarrayWithRange:NSMakeRange(0, i + 1)]];
            }
        }
    }
    return docs;
}
// 写入只写新位置（LCUpdateChecker/config/）；读取新旧都读，旧文件迁移完即删，
// guest 先于本体启动时也能读到旧设置。
static inline NSArray<NSString *> *LCUCSharedPlistWritePaths(void) {
    NSMutableArray *paths = [NSMutableArray array];
    NSString *hostDocs = LCUCHostDocuments();
    if (hostDocs.length) [paths addObject:[LCUCPluginRoot(hostDocs)
        stringByAppendingPathComponent:@"config/LCUCShared.plist"]];
    NSString *group = [NSUserDefaults respondsToSelector:@selector(lcAppGroupPath)] ? NSUserDefaults.lcAppGroupPath : nil;
    if (group.length) {
        NSString *p = [group stringByAppendingPathComponent:@"LCUCShared.plist"];
        if (![paths containsObject:p]) [paths addObject:p];
    }
    NSString *docs = LCUCDocuments();
    if (docs.length) {
        NSString *p = [LCUCPluginRoot(docs) stringByAppendingPathComponent:@"config/LCUCShared.plist"];
        if (![paths containsObject:p]) [paths addObject:p];
    }
    return paths;
}
static inline NSArray<NSString *> *LCUCSharedPlistPaths(void) {
    NSMutableArray *paths = [LCUCSharedPlistWritePaths() mutableCopy];
    for (NSString *docs in @[LCUCHostDocuments() ?: @"", LCUCDocuments() ?: @""]) {
        if (!docs.length) continue;
        NSString *p = [docs stringByAppendingPathComponent:@"LCUCShared.plist"];
        if (![paths containsObject:p]) [paths addObject:p];
    }
    return paths;
}
// 按 key 时间戳合并多份共享文件：guest 每秒写认领心跳会整表回写，
// 若它读到的是改开关前的旧表，整表覆盖会把开关改回关。逐 key 取最新时间戳，
// 旧表回写不再能盖掉新开关（开关反复无效真因之二）。
static NSDictionary *gLCUCSharedCache;
static NSString *gLCUCSharedCacheKey;
static NSTimeInterval gLCUCSharedCacheAt;
static inline NSDictionary *LCUCSharedDict(void) {
  @synchronized (NSUserDefaults.class) {
    // TTL 0.4s：滚动刷 cell 时每行 stat 5 路径=掉帧；认领新鲜度 2.5s，0.4s 延迟无碍
    if (gLCUCSharedCache && NSDate.date.timeIntervalSince1970 - gLCUCSharedCacheAt < 0.4)
        return gLCUCSharedCache;
    // 缓存：FloatStyle/FloatSize 等每次调用都读 3 份 plist，启动期主线程读盘拖首帧/看门狗。
    // 以各文件 mtime+size 为键，未变直接返回缓存；guest 写心跳后 mtime 变自动失效。
    NSMutableString *cacheKey = [NSMutableString string];
    for (NSString *p in LCUCSharedPlistPaths()) {
        NSDictionary *a = [NSFileManager.defaultManager attributesOfItemAtPath:p error:NULL];
        [cacheKey appendFormat:@"%@|%@|%@;", p, a[NSFileModificationDate], a[NSFileSize]];
    }
    if (gLCUCSharedCache && [cacheKey isEqual:gLCUCSharedCacheKey]) return gLCUCSharedCache;
    NSMutableDictionary *best = [NSMutableDictionary dictionary];
    NSMutableDictionary *bestTs = [NSMutableDictionary dictionary];
    for (NSString *p in LCUCSharedPlistPaths()) {
        NSDictionary *d = [NSDictionary dictionaryWithContentsOfFile:p];
        if (![d isKindOfClass:NSDictionary.class]) continue;
        NSDate *m = [NSFileManager.defaultManager attributesOfItemAtPath:p error:NULL][NSFileModificationDate];
        double fileTs = m ? m.timeIntervalSince1970 : 0;
        NSDictionary *ts = [d[@"__ts"] isKindOfClass:NSDictionary.class] ? d[@"__ts"] : @{};
        for (NSString *k in d) {
            if ([k isEqual:@"__ts"]) continue;
            double t = [ts[k] isKindOfClass:NSNumber.class] ? [ts[k] doubleValue] : fileTs;
            if (!bestTs[k] || t >= [bestTs[k] doubleValue]) { best[k] = d[k]; bestTs[k] = @(t); }
        }
    }
    if (bestTs.count) best[@"__ts"] = bestTs;
    gLCUCSharedCache = [best copy];
    gLCUCSharedCacheKey = [cacheKey copy];
    gLCUCSharedCacheAt = NSDate.date.timeIntervalSince1970;
    return gLCUCSharedCache;
  }
}
static inline id LCUCSharedValue(NSString *key) { return LCUCSharedDict()[key]; }
static inline void LCUCSharedSetValues(NSDictionary *values) {
    if (!values.count) return;
    NSMutableDictionary *d = [LCUCSharedDict() mutableCopy];
    NSMutableDictionary *ts = [d[@"__ts"] isKindOfClass:NSDictionary.class]
        ? [d[@"__ts"] mutableCopy] : [NSMutableDictionary dictionary];
    double now = NSDate.date.timeIntervalSince1970;
    for (NSString *k in values) {
        id v = values[k];
        if (v == NSNull.null) { [d removeObjectForKey:k]; }
        else d[k] = v;
        ts[k] = @(now);
    }
    d[@"__ts"] = ts;
    for (NSString *p in LCUCSharedPlistWritePaths()) {
        [NSFileManager.defaultManager createDirectoryAtPath:p.stringByDeletingLastPathComponent
            withIntermediateDirectories:YES attributes:nil error:NULL];
        [d writeToFile:p atomically:YES];
    }
    @synchronized (NSUserDefaults.class) { gLCUCSharedCache = [d copy]; gLCUCSharedCacheKey = nil;
        gLCUCSharedCacheAt = NSDate.date.timeIntervalSince1970; }
}

// 旧散落文件迁移合并进 LCUpdateChecker/ 分类目录：同卷 rename，目录递归合并、
// 同名文件留较新一份，源删干净才算完；失败下次启动重试，绝不丢已下载/已选形象。
static BOOL LCUCMergeMove(NSString *src, NSString *dst) {
    NSFileManager *fm = NSFileManager.defaultManager;
    BOOL srcDir = NO, dstDir = NO;
    if (![fm fileExistsAtPath:src isDirectory:&srcDir]) return YES;
    if (![fm fileExistsAtPath:dst isDirectory:&dstDir]) {
        [fm createDirectoryAtPath:dst.stringByDeletingLastPathComponent
            withIntermediateDirectories:YES attributes:nil error:NULL];
        return [fm moveItemAtPath:src toPath:dst error:NULL];
    }
    if (srcDir && dstDir) {
        BOOL ok = YES;
        for (NSString *child in [fm contentsOfDirectoryAtPath:src error:NULL] ?: @[])
            ok = LCUCMergeMove([src stringByAppendingPathComponent:child],
                               [dst stringByAppendingPathComponent:child]) && ok;
        if (ok) [fm removeItemAtPath:src error:NULL];
        return ok && ![fm fileExistsAtPath:src];
    }
    if (srcDir != dstDir) return NO; // 类型冲突不乱删，留待人工/下次
    NSDate *sm = [fm attributesOfItemAtPath:src error:NULL][NSFileModificationDate];
    NSDate *dm = [fm attributesOfItemAtPath:dst error:NULL][NSFileModificationDate];
    if (sm && dm && [sm compare:dm] == NSOrderedDescending) {
        NSString *tmp = [dst stringByAppendingString:@".lcuc-tmp"];
        [fm removeItemAtPath:tmp error:NULL];
        if ([fm moveItemAtPath:src toPath:tmp error:NULL] &&
            [fm removeItemAtPath:dst error:NULL] &&
            [fm moveItemAtPath:tmp toPath:dst error:NULL]) return YES;
        return NO;
    }
    return [fm removeItemAtPath:src error:NULL]; // 目标不旧于源，源是重复件
}
static NSString *LCUCRewriteLegacyPath(NSString *v) {
    if (![v isKindOfClass:NSString.class] || !v.length) return v;
    NSString *out = v;
    NSDictionary *map = @{@"/Documents/pets/": @"/Documents/LCUpdateChecker/pets/",
        @"/Documents/LCUCAnimCache/": @"/Documents/LCUpdateChecker/cache/",
        @"/Documents/LCUCThemesLocal/": @"/Documents/LCUpdateChecker/themes/",
        @"/Documents/LCUCDownloads/": @"/Documents/LCUpdateChecker/downloads/",
        @"/Documents/LCUCFloatAvatar.img": @"/Documents/LCUpdateChecker/custom/LCUCFloatAvatar.img"};
    for (NSString *k in map) out = [out stringByReplacingOccurrencesOfString:k withString:map[k]];
    if ([out hasPrefix:@"pets/"]) out = [@"LCUpdateChecker/" stringByAppendingString:out];
    return out;
}
static void LCUCMigratePluginFiles(void) {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
      @try {
        // guest 不迁本体文件（沙盒/并发风险），只靠共享文件新旧双读；本体启动时迁。
        if ([NSUserDefaults respondsToSelector:@selector(isLiveProcess)] && NSUserDefaults.isLiveProcess) return;
        if ([NSHomeDirectory() containsString:@"/Documents/Applications/"]) return;
        NSString *docs = LCUCHostDocuments();
        if (!docs.length) return;
        NSString *root = LCUCPluginRoot(docs);
        // 先把共享表（含旧文件）读全写到新位置，写成后才删旧 LCUCShared.plist
        NSDictionary *shared = LCUCSharedDict();
        if (shared.count) {
            NSMutableDictionary *vals = [shared mutableCopy];
            [vals removeObjectForKey:@"__ts"];
            if (vals.count) LCUCSharedSetValues(vals);
        }
        NSArray *pairs = @[@[@"pets", @"pets"], @[@"LCUCAnimCache", @"cache"],
            @[@"LCUCThemesLocal", @"themes"], @[@"LCUCDownloads", @"downloads"],
            @[@"LCUC.log", @"logs/LCUC.log"],
            @[@"LCUCFloatAvatar.img", @"custom/LCUCFloatAvatar.img"]];
        for (NSArray *pair in pairs)
            LCUCMergeMove([docs stringByAppendingPathComponent:pair[0]],
                          [root stringByAppendingPathComponent:pair[1]]);
        NSString *newShared = [root stringByAppendingPathComponent:@"config/LCUCShared.plist"];
        NSString *oldShared = [docs stringByAppendingPathComponent:@"LCUCShared.plist"];
        if ([NSFileManager.defaultManager fileExistsAtPath:newShared])
            [NSFileManager.defaultManager removeItemAtPath:oldShared error:NULL];
        // 存的路径引用改指新位置（已选动画/主题/指定目录/自定义图），UD 与共享表同步
        NSMutableDictionary *changed = [NSMutableDictionary dictionary];
        for (NSString *key in @[@"LCUC.animSelected", @"LCUC.theme.manualFolder",
                                @"LCUC.theme.selectedFolder", @"LCUC.floatCustomURL"]) {
            NSString *v = [UD() stringForKey:key];
            NSString *nv = LCUCRewriteLegacyPath(v);
            if (v.length && ![nv isEqual:v]) { [UD() setObject:nv forKey:key]; changed[key] = nv; }
        }
        for (NSString *key in @[@"LCUC.theme.directory", @"LCUC.theme.cacheFolder"]) {
            NSString *v = [UD() stringForKey:key];
            if (!v.length) continue;
            NSString *std = v.stringByStandardizingPath;
            BOOL legacyDefault = [std isEqual:@"pets"] ||
                [std hasSuffix:@"/Documents/pets"] || [std hasSuffix:@"/Documents/LCUCAnimCache"];
            if (legacyDefault) { // 旧默认目录=没指定，删键走新默认，不在设置里冒充指定文件夹
                [UD() removeObjectForKey:key]; changed[key] = NSNull.null;
            } else {
                NSString *nv = LCUCRewriteLegacyPath(v);
                if (![nv isEqual:v]) { [UD() setObject:nv forKey:key]; changed[key] = nv; }
            }
        }
        if (changed.count) LCUCSharedSetValues(changed);
        [UD() synchronize];
      } @catch (NSException *e) {}
    });
}

static inline id LCUCHostSources(void) {
    NSUserDefaults *host = LCUCHostDefaults();
    NSString *key = @"LCUC.hostSources";
    if (!host) return [UD() objectForKey:key];
    id sources = [host objectForKey:@"LCAltStoreSourceURLs"] ?: @[];
    if (![sources isEqual:[UD() objectForKey:key]]) [UD() setObject:sources forKey:key];
    return sources;
}
