#pragma once
#import "LCUCThemeRollingClip.h"

static NSString *LCUCThemeCachePath(NSString *documents, NSString *name, BOOL create) {
    if (!documents.length || !name.length || [name hasPrefix:@"."] || [name containsString:@"/"] ||
        [name containsString:@"\\"] || [name rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location != NSNotFound ||
        [name.lowercaseString isEqualToString:@"lcucthemeslocal"] ||
        [name.lowercaseString isEqualToString:@"lcucwhalecache"]) return nil;
    NSString *path = [documents stringByAppendingPathComponent:name];
    NSFileManager *manager = NSFileManager.defaultManager;
    if (create && ![manager createDirectoryAtPath:path withIntermediateDirectories:YES attributes:nil error:NULL]) return nil;
    if (![[manager attributesOfItemAtPath:path error:NULL].fileType isEqualToString:NSFileTypeDirectory] ||
        ![manager isReadableFileAtPath:path] || ![manager isWritableFileAtPath:path]) return nil;
    return path;
}
#include <stdio.h>

// ---------- 版本化主题缓存与按需下载管理器（文档 2.5 第 1–4 条） ----------
// 目录结构（与旧 Documents/LCUCAnimCache/<project>/*.mp4|*.apng 及 3-item AnimLRU 完全隔离）：
// Documents/LCUCAnimCache/<whale|hash>/themes/<themeId>/<version>/
//   ├── theme.json
//   ├── LICENSE
//   └── assets/<safeFileName>
@interface LCUCThemeCacheStore : NSObject {
    NSMutableDictionary<NSString *, NSMutableArray<void (^)(BOOL, NSString *)> *> *_inflightCallbacks;
    NSURLSession *_session;
    dispatch_queue_t _ioQueue;
    NSString *_animCacheRootDir;
    void (^_customFetcher)(NSURL *, void (^)(NSData *, NSInteger, NSError *));
    unsigned long long _simulatedFreeDiskBytes;
}
@property (readonly, copy) NSString *animCacheRootDir; // 默认 Documents/LCUCAnimCache，单测可注入临时沙盒
@property (copy) void (^customFetcher)(NSURL *url, void (^completion)(NSData *data, NSInteger httpCode, NSError *err));
@property unsigned long long simulatedFreeDiskBytes; // 0 表示读取真实文件系统剩余空间

- (instancetype)initWithAnimCacheRootDir:(NSString *)rootDir;
- (BOOL)hasLocalTheme:(NSString *)themeId;

- (NSString *)themesRootForThemeId:(NSString *)themeId;
- (NSString *)versionDirForThemeId:(NSString *)themeId version:(NSString *)version;
- (NSString *)activeVersionForThemeId:(NSString *)themeId;
- (NSString *)previousVersionForThemeId:(NSString *)themeId;

- (LCUCThemeSnapshot *)loadInstalledSnapshotForThemeId:(NSString *)themeId error:(NSString **)outError;
- (BOOL)isAssetReady:(NSString *)fileName themeId:(NSString *)themeId version:(NSString *)version;
- (NSString *)assetPathForFile:(NSString *)fileName themeId:(NSString *)themeId version:(NSString *)version;
- (NSString *)licenseTextForThemeId:(NSString *)themeId version:(NSString *)version;
- (unsigned long long)cachedBytesForThemeId:(NSString *)themeId;

- (NSDictionary *)_readVersionIndexForThemeId:(NSString *)themeId;
- (void)_writeVersionIndex:(NSDictionary *)idx forThemeId:(NSString *)themeId;
- (unsigned long long)_availableDiskBytes;
- (BOOL)_isDiskTight;
- (void)_fetchURLString:(NSString *)urlStr completion:(void (^)(NSData *data, NSInteger code, NSError *err))completion;
@end

@interface LCUCThemeCacheStore (LCUCTransfer)
- (BOOL)importLocalFolder:(NSURL *)folder error:(NSString **)error;
- (void)bootstrapTheme:(NSString *)themeId
              progress:(void (^)(NSString *stage, NSInteger doneCount, NSInteger totalCount))progress
            completion:(void (^)(LCUCThemeSnapshot *snapshot, NSString *errorMsg))completion;
- (void)ensureAsset:(NSString *)fileName
           snapshot:(LCUCThemeSnapshot *)snapshot
         completion:(void (^)(BOOL ok, NSString *path))completion;
- (void)prefetchForSnapshot:(LCUCThemeSnapshot *)snapshot onLeft:(BOOL)onLeft;
- (void)pruneVersionsForThemeId:(NSString *)themeId protectedFiles:(NSSet<NSString *> *)protectedFiles;
- (void)evictNonCoreAssetsForSnapshot:(LCUCThemeSnapshot *)snapshot protectedFiles:(NSSet<NSString *> *)protectedFiles;
- (void)clearThemeCache:(NSString *)themeId;
@end

@implementation LCUCThemeCacheStore

- (instancetype)initWithAnimCacheRootDir:(NSString *)rootDir {
    if ((self = [super init])) {
        if (!rootDir.length) {
            NSString *docs = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
            rootDir = [docs stringByAppendingPathComponent:@"LCUCAnimCache"];
        }
        _animCacheRootDir = [rootDir copy];
        _inflightCallbacks = [NSMutableDictionary dictionary];
        _ioQueue = dispatch_queue_create("LCUC.theme.io", DISPATCH_QUEUE_SERIAL);
        NSURLSessionConfiguration *cfg = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        cfg.timeoutIntervalForRequest = 45;
        cfg.timeoutIntervalForResource = 180;
        _session = [NSURLSession sessionWithConfiguration:cfg];
    }
    return self;
}

- (NSString *)_localDirectory:(NSString *)themeId {
    if (![themeId isEqualToString:kLCUCThemeIdWhale] || !LCUCThemeIsPermitted(themeId)) return nil;
    NSString *root = [_animCacheRootDir.stringByDeletingLastPathComponent stringByAppendingPathComponent:@"LCUCThemesLocal"];
    return [root stringByAppendingPathComponent:themeId];
}

- (BOOL)hasLocalTheme:(NSString *)themeId {
    NSString *dir = [self _localDirectory:themeId];
    NSFileManager *manager = NSFileManager.defaultManager;
    return dir && [[manager attributesOfItemAtPath:dir error:NULL].fileType isEqual:NSFileTypeDirectory] &&
           [[manager attributesOfItemAtPath:dir.stringByDeletingLastPathComponent error:NULL].fileType isEqual:NSFileTypeDirectory];
}

- (NSString *)_installedDirectory:(NSString *)themeId version:(NSString *)version {
    NSString *online = [self versionDirForThemeId:themeId version:version];
    return online && [self hasLocalTheme:themeId] ? [self _localDirectory:themeId] : online;
}

- (NSString *)_projectKeyForThemeId:(NSString *)themeId {
    return [themeId isEqualToString:kLCUCThemeIdHash] ? @"hash" : @"whale";
}

- (NSString *)themesRootForThemeId:(NSString *)themeId {
    // 许可门控拦截：在访问任何磁盘路径之前阻断未授权主题
    if (!LCUCThemeIsPermitted(themeId)) return nil;
    return [[[_animCacheRootDir stringByAppendingPathComponent:[self _projectKeyForThemeId:themeId]]
             stringByAppendingPathComponent:@"themes"]
            stringByAppendingPathComponent:themeId];
}

- (NSString *)_indexFilePathForThemeId:(NSString *)themeId {
    NSString *root = [self themesRootForThemeId:themeId];
    return root ? [root stringByAppendingPathComponent:@"versions.json"] : nil;
}

- (NSDictionary *)_readVersionIndexForThemeId:(NSString *)themeId {
    NSString *p = [self _indexFilePathForThemeId:themeId];
    if (!p) return @{};
    NSData *d = [NSData dataWithContentsOfFile:p];
    if (!d.length) return @{};
    id obj = [NSJSONSerialization JSONObjectWithData:d options:0 error:nil];
    return [obj isKindOfClass:NSDictionary.class] ? obj : @{};
}

- (void)_writeVersionIndex:(NSDictionary *)idx forThemeId:(NSString *)themeId {
    NSString *root = [self themesRootForThemeId:themeId];
    if (!root) return;
    [NSFileManager.defaultManager createDirectoryAtPath:root withIntermediateDirectories:YES attributes:nil error:nil];
    LCUCExcludePathFromBackup(root);
    NSData *d = [NSJSONSerialization dataWithJSONObject:idx options:NSJSONWritingPrettyPrinted error:nil];
    NSString *p = [self _indexFilePathForThemeId:themeId];
    if (d && p) {
        [d writeToFile:p atomically:YES];
        LCUCExcludePathFromBackup(p);
    }
}

- (NSString *)activeVersionForThemeId:(NSString *)themeId {
    if (!LCUCThemeIsPermitted(themeId)) return nil;
    if ([self hasLocalTheme:themeId]) {
        NSString *path = [[self _localDirectory:themeId] stringByAppendingPathComponent:@"version"];
        return [NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:NULL];
    }
    id v = [self _readVersionIndexForThemeId:themeId][@"active"];
    return [v isKindOfClass:NSString.class] && [(NSString *)v length] ? v : nil;
}

- (NSString *)previousVersionForThemeId:(NSString *)themeId {
    if (!LCUCThemeIsPermitted(themeId)) return nil;
    id v = [self _readVersionIndexForThemeId:themeId][@"previous"];
    return [v isKindOfClass:NSString.class] && [(NSString *)v length] ? v : nil;
}

- (NSString *)versionDirForThemeId:(NSString *)themeId version:(NSString *)version {
    if (!LCUCThemeIsPermitted(themeId) || !version.length) return nil;
    if ([version hasPrefix:@"."] || [version containsString:@"/"] || [version containsString:@".."]) return nil;
    NSString *root = [self themesRootForThemeId:themeId];
    return root ? [root stringByAppendingPathComponent:version] : nil;
}

- (NSString *)assetPathForFile:(NSString *)fileName themeId:(NSString *)themeId version:(NSString *)version {
    if (!LCUCThemeIsPermitted(themeId)) return nil;
    NSString *ext = LCUCThemeExpectedExtension(themeId);
    if (!LCUCThemeIsSafeAssetFileName(fileName, ext)) return nil;
    NSString *vdir = [self _installedDirectory:themeId version:version];
    return vdir ? [[vdir stringByAppendingPathComponent:@"assets"] stringByAppendingPathComponent:fileName] : nil;
}

- (BOOL)isAssetReady:(NSString *)fileName themeId:(NSString *)themeId version:(NSString *)version {
    NSString *p = [self assetPathForFile:fileName themeId:themeId version:version];
    if (!p) return NO;
    NSDictionary *a = [NSFileManager.defaultManager attributesOfItemAtPath:p error:nil];
    return [a[NSFileType] isEqual:NSFileTypeRegular] && [a[NSFileSize] unsignedLongLongValue] >= 24;
}

- (NSString *)licenseTextForThemeId:(NSString *)themeId version:(NSString *)version {
    if (!LCUCThemeIsPermitted(themeId)) return nil;
    NSString *vdir = [self _installedDirectory:themeId version:(version ?: [self activeVersionForThemeId:themeId])];
    if (!vdir) return nil;
    return [NSString stringWithContentsOfFile:[vdir stringByAppendingPathComponent:@"LICENSE"]
                                     encoding:NSUTF8StringEncoding error:nil];
}

- (unsigned long long)cachedBytesForThemeId:(NSString *)themeId {
    NSString *root = [self hasLocalTheme:themeId] ? [self _localDirectory:themeId] : [self themesRootForThemeId:themeId];
    if (!root) return 0;
    unsigned long long total = 0;
    NSDirectoryEnumerator *en = [NSFileManager.defaultManager enumeratorAtPath:root];
    for (NSString *rel in en) {
        NSDictionary *a = [NSFileManager.defaultManager attributesOfItemAtPath:[root stringByAppendingPathComponent:rel] error:nil];
        if ([a[NSFileType] isEqualToString:NSFileTypeRegular]) total += [a[NSFileSize] unsignedLongLongValue];
    }
    return total;
}

- (unsigned long long)_availableDiskBytes {
    if (self.simulatedFreeDiskBytes > 0) return self.simulatedFreeDiskBytes;
    NSString *probe = _animCacheRootDir.stringByDeletingLastPathComponent ?: NSTemporaryDirectory();
    NSDictionary *fs = [NSFileManager.defaultManager attributesOfFileSystemForPath:probe error:nil];
    NSNumber *freeN = fs[NSFileSystemFreeSize];
    return freeN ? freeN.unsignedLongLongValue : (512ULL * 1024 * 1024);
}

- (BOOL)_isDiskTight {
    return [self _availableDiskBytes] < (120ULL * 1024 * 1024); // < 120MB 视为空间紧张，停止后台预取
}

- (LCUCThemeSnapshot *)loadInstalledSnapshotForThemeId:(NSString *)themeId error:(NSString **)outError {
    // 许可门控拦截：严禁在未获授权前读任何已有本地缓存
    if (!LCUCThemeIsPermitted(themeId)) {
        if (outError) *outError = @"主题未获授权，禁止读取缓存";
        return nil;
    }
    BOOL local = [self hasLocalTheme:themeId];
    NSArray<NSString *> *candidates = local ? @[[self activeVersionForThemeId:themeId] ?: @""] : @[
        [self activeVersionForThemeId:themeId] ?: @"",
        [self previousVersionForThemeId:themeId] ?: @""
    ];
    for (NSString *ver in candidates) {
        if (!ver.length) continue;
        NSString *vdir = [self _installedDirectory:themeId version:ver];
        NSData *json = vdir ? [NSData dataWithContentsOfFile:[vdir stringByAppendingPathComponent:@"theme.json"]] : nil;
        if (!json.length) continue;
        NSString *err = nil;
        LCUCThemeSnapshot *snap = [LCUCThemeSnapshot snapshotWithThemeId:themeId jsonData:json error:&err];
        if (![snap.version isEqualToString:ver]) continue;
        // 核验核心待机文件存在性
        NSString *idle = [snap primaryFileForState:@"idle" mini:NO];
        NSString *mIdle = [snap primaryFileForState:@"mini-idle" mini:YES];
        if ([self isAssetReady:idle themeId:themeId version:snap.version] &&
            [self isAssetReady:mIdle themeId:themeId version:snap.version]) {
            return snap;
        }
    }
    if (outError) *outError = @"本地尚无已就绪的主题缓存";
    return nil;
}

- (void)_fetchURLString:(NSString *)urlStr completion:(void (^)(NSData *data, NSInteger code, NSError *err))completion {
    NSURL *u = [NSURL URLWithString:urlStr ?: @""];
    if (!u || ![u.scheme.lowercaseString isEqualToString:@"https"]) {
        completion(nil, 0, [NSError errorWithDomain:@"LCUCTheme" code:-1
                                           userInfo:@{NSLocalizedDescriptionKey: @"仅允许经批准的 HTTPS 下载源"}]);
        return;
    }
    if (self.customFetcher) {
        self.customFetcher(u, completion);
        return;
    }
    [[_session dataTaskWithURL:u completionHandler:^(NSData *data, NSURLResponse *resp, NSError *error) {
        NSInteger code = [resp isKindOfClass:NSHTTPURLResponse.class] ? ((NSHTTPURLResponse *)resp).statusCode : 200;
        completion(data, code, error);
    }] resume];
}

@end
