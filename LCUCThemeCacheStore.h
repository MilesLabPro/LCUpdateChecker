#pragma once
#import "LCUCThemeRollingClip.h"
#import "LCUCCodexPet.h"
#import "LCUCSharedStorage.h"

typedef NS_ENUM(NSInteger, LCUCPetKind) {
    LCUCPetCodex, LCUCPetWhaleAnimation, LCUCPetHashAnimation, LCUCPetClawd, LCUCPetMuseAnimation, LCUCPetCustom
};

static LCUCPetKind LCUCDownloadedPetKind(NSDictionary *entry) {
    if ([entry[@"custom"] boolValue]) return LCUCPetCustom;
    if ([entry[@"anim"] boolValue]) {
        NSInteger project = [entry[@"project"] integerValue];
        return project == 2 ? LCUCPetMuseAnimation
             : (project == 1 ? LCUCPetHashAnimation : LCUCPetWhaleAnimation);
    }
    return [entry[@"codex"] boolValue] ? LCUCPetCodex : LCUCPetClawd;
}

static NSString *LCUCThemeEntryKey(NSDictionary *entry) {
    NSString *themeId = [entry[@"snapshot"] themeId] ?: entry[@"id"];
    if (!themeId.length) return nil;
    return [([entry[@"codex"] boolValue] ? @"codex:" : @"clawd:") stringByAppendingString:themeId];
}

static BOOL LCUCThemeFolderInRoots(NSString *folder, NSString *directory) {
    NSString *parent = folder.stringByDeletingLastPathComponent;
    return LCUCThemeIsPermitted(folder.lastPathComponent.lowercaseString) &&
        ([parent isEqual:directory] || LCUCIsDefaultPetsDir(parent));
}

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

static BOOL LCUCThemeIsDirectory(NSString *path) {
    return path.length && [[NSFileManager.defaultManager attributesOfItemAtPath:path error:NULL].fileType isEqual:NSFileTypeDirectory];
}

static NSData *LCUCReadThemeFile(NSString *path, NSUInteger limit) {
    NSDictionary *attrs = [NSFileManager.defaultManager attributesOfItemAtPath:path error:NULL];
    if (![attrs.fileType isEqual:NSFileTypeRegular] || attrs.fileSize > limit) return nil;
    return [NSData dataWithContentsOfFile:path];
}

// ---------- 版本化主题缓存与按需下载管理器（文档 2.5 第 1–4 条） ----------
// 目录结构（与旧 Documents/LCUCAnimCache/<project>/*.mp4|*.apng 及 3-item AnimLRU 完全隔离）：
// Documents/LCUCAnimCache/<themeId>/themes/<themeId>/<version>/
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
@property (atomic, copy) NSDictionary *localEntry;
@property (nonatomic, copy) NSString *documentsDirectory;
@property (copy) void (^customFetcher)(NSURL *url, void (^completion)(NSData *data, NSInteger httpCode, NSError *err));
@property unsigned long long simulatedFreeDiskBytes; // 0 表示读取真实文件系统剩余空间

- (instancetype)initWithAnimCacheRootDir:(NSString *)rootDir;
- (BOOL)hasLocalTheme:(NSString *)themeId;
- (NSString *)directoryPath:(NSString *)relative;
- (NSArray<NSString *> *)subdirectories:(NSString *)relative;
- (NSDictionary *)entryForFolder:(NSString *)folder;
- (CGImageRef)copyPreviewForSnapshot:(LCUCThemeSnapshot *)snapshot folder:(NSString *)folder CF_RETURNS_RETAINED;
- (NSArray<NSDictionary *> *)scanThemeDirectory:(NSString *)relative;
- (NSArray<NSDictionary *> *)downloadedThemesInDirectory:(NSString *)directory;
- (NSDictionary *)prepareLocalEntry:(NSDictionary *)entry inDirectory:(NSString *)directory;
- (BOOL)selectLocalFolder:(NSString *)relative;
+ (NSDictionary *)preferredEntry:(NSString *)savedFolder inThemes:(NSArray<NSDictionary *> *)entries;

- (NSString *)themesRootForThemeId:(NSString *)themeId;
- (NSString *)versionDirForThemeId:(NSString *)themeId version:(NSString *)version;
- (NSString *)activeVersionForThemeId:(NSString *)themeId;
- (NSString *)previousVersionForThemeId:(NSString *)themeId;

- (LCUCThemeSnapshot *)loadInstalledSnapshotForThemeId:(NSString *)themeId error:(NSString **)outError;
- (BOOL)isAssetReady:(NSString *)fileName themeId:(NSString *)themeId version:(NSString *)version;
- (NSString *)assetPathForFile:(NSString *)fileName themeId:(NSString *)themeId version:(NSString *)version;
- (NSString *)licenseTextForThemeId:(NSString *)themeId version:(NSString *)version;
- (unsigned long long)cachedBytesForThemeId:(NSString *)themeId;
- (unsigned long long)downloadCacheBytesProtectingDirectories:(NSArray<NSString *> *)protectedDirectories;
- (BOOL)clearDownloadCacheProtectingDirectories:(NSArray<NSString *> *)protectedDirectories error:(NSError **)error;

- (NSDictionary *)_readVersionIndexForThemeId:(NSString *)themeId;
- (void)_writeVersionIndex:(NSDictionary *)idx forThemeId:(NSString *)themeId;
- (unsigned long long)_availableDiskBytes;
- (BOOL)_isDiskTight;
- (void)_fetchURLString:(NSString *)urlStr completion:(void (^)(NSData *data, NSInteger code, NSError *err))completion;
@end

@interface LCUCThemeCacheStore (LCUCTransfer)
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
        NSString *defaultDocs = nil;
        if (!rootDir.length) {
            defaultDocs = LCUCDocuments();
            rootDir = LCUCAnimCacheRoot(defaultDocs);
        }
        _animCacheRootDir = [rootDir copy];
        // 默认根在 Documents/LCUpdateChecker/cache，相对目录（LCUpdateChecker/pets）仍以 Documents 为基准
        _documentsDirectory = defaultDocs ?: rootDir.stringByDeletingLastPathComponent;
        _inflightCallbacks = [NSMutableDictionary dictionary];
        _ioQueue = dispatch_queue_create("LCUC.theme.io", DISPATCH_QUEUE_SERIAL);
        NSURLSessionConfiguration *cfg = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        cfg.timeoutIntervalForRequest = 45;
        cfg.timeoutIntervalForResource = 180;
        _session = [NSURLSession sessionWithConfiguration:cfg];
    }
    return self;
}

- (NSString *)directoryPath:(NSString *)relative {
    if (!relative || [relative containsString:@"\\"]) return nil;
    if (relative.isAbsolutePath) {
        return LCUCThemeIsDirectory(relative) && [NSFileManager.defaultManager isReadableFileAtPath:relative] ? relative : nil;
    }
    NSString *path = self.documentsDirectory;
    for (NSString *component in relative.pathComponents) {
        if ([component hasPrefix:@"."] || [component isEqual:@"/"]) return nil;
        path = [path stringByAppendingPathComponent:component];
        if (!LCUCThemeIsDirectory(path)) return nil;
    }
    return path;
}

- (NSArray<NSString *> *)subdirectories:(NSString *)relative {
    NSString *path = [self directoryPath:relative];
    if (!path) return @[];
    NSMutableArray *names = [NSMutableArray array];
    for (NSString *name in [NSFileManager.defaultManager contentsOfDirectoryAtPath:path error:NULL]) {
        if (![name hasPrefix:@"."] && LCUCThemeIsDirectory([path stringByAppendingPathComponent:name]))
            [names addObject:name];
    }
    return [names sortedArrayUsingSelector:@selector(compare:)];
}

- (NSDictionary *)entryForFolder:(NSString *)folder {
    NSString *name = folder.lastPathComponent;
    if (!name.length) return nil;
    NSString *path = [self directoryPath:folder];
    if (!path) return nil;
    NSData *petData = LCUCReadThemeFile([path stringByAppendingPathComponent:@"pet.json"], 65536);
    if (petData) {
        NSDictionary *pet = LCUCParseCodexManifest(petData, name);
        if (!pet) return nil;
        // 轻校验：只查文件存在与大小，扫描时不整图解码（设置页慢主因）；启用/播放时再解码
        NSString *sheetPath = [path stringByAppendingPathComponent:@"spritesheet.webp"];
        NSDictionary *sheetAttrs = [NSFileManager.defaultManager
            attributesOfItemAtPath:sheetPath error:NULL];
        if (![sheetAttrs.fileType isEqual:NSFileTypeRegular] || sheetAttrs.fileSize < 24 ||
            sheetAttrs.fileSize > 16 * 1024 * 1024) return nil;
        // 截断副本不遮好副本：RIFF 头声明长度必须与实际文件大小吻合（只读 16 字节）
        NSFileHandle *sheetFH = [NSFileHandle fileHandleForReadingAtPath:sheetPath];
        NSData *sheetHead = [sheetFH readDataOfLength:16]; [sheetFH closeFile];
        const uint8_t *sb = sheetHead.bytes;
        if (sheetHead.length < 16 || memcmp(sb, "RIFF", 4) || memcmp(sb + 8, "WEBP", 4)) return nil;
        uint32_t riffSize = sb[4] | (sb[5] << 8) | (sb[6] << 16) | ((uint32_t)sb[7] << 24);
        if ((uint64_t)riffSize + 8 > sheetAttrs.fileSize) return nil;
        LCUCThemeSnapshot *snapshot = LCUCCodexSnapshot(pet);
        if (!snapshot) return nil;
        return @{@"folder":folder,@"snapshot":snapshot,@"manifest":petData,@"codex":@YES};
    }
    NSData *manifest = LCUCReadThemeFile([path stringByAppendingPathComponent:@"theme.json"], 1024 * 1024);
    if (!manifest.length) return nil;
    NSString *assets = [path stringByAppendingPathComponent:@"assets"];
    if (!LCUCThemeIsDirectory(assets)) return nil;
    NSDictionary *root = [NSJSONSerialization JSONObjectWithData:manifest options:0 error:NULL];
    if (![root isKindOfClass:NSDictionary.class]) return nil;
    NSDictionary *source = [root[@"source"] isKindOfClass:NSDictionary.class] ? root[@"source"] : nil;
    NSDictionary *states = [root[@"states"] isKindOfClass:NSDictionary.class] ? root[@"states"] : nil;
    BOOL wrapper = [source[@"type"] isEqual:@"codex-pet"] ||
        ([name hasPrefix:@"codex-pet-"] && [states[@"idle"] isEqual:@[@"codex-pet-idle-loop.svg"]]);
    NSData *snapshotData = manifest;
    if (wrapper) {
        double version = 1;
        if (source[@"spriteVersionNumber"] && (!LCUCThemeParseFiniteNumber(source[@"spriteVersionNumber"], &version) ||
            (version != 1 && version != 2))) return nil;
        NSData *data = LCUCReadThemeFile([assets stringByAppendingPathComponent:@"spritesheet.webp"], 16 * 1024 * 1024);
        CGImageRef sheet = LCUCCopyCodexSheet(data, version);
        if (!sheet) return nil;
        CGImageRelease(sheet);
        NSMutableDictionary *adapted = [root mutableCopy];
        if (!adapted[@"author"]) adapted[@"author"] = @"Codex Pets";
        snapshotData = [NSJSONSerialization dataWithJSONObject:adapted options:0 error:NULL];
    }
    LCUCThemeSnapshot *snapshot = [LCUCThemeSnapshot localSnapshotWithData:snapshotData folderName:name];
    if (!snapshot || ![self versionDirForThemeId:snapshot.themeId version:snapshot.version]) return nil;
    if (wrapper) {
        if (![[snapshot primaryFileForState:@"idle" mini:NO] isEqual:@"codex-pet-idle-loop.svg"]) return nil;
        for (NSString *file in snapshot.allReferencedFiles) if (LCUCCodexRow(file) < 0) return nil;
        return @{@"folder":folder, @"snapshot":snapshot, @"manifest":manifest, @"codex":@YES, @"wrapper":@YES};
    }
    for (NSString *file in snapshot.coreBootstrapFiles) {
        NSString *assetPath = [assets stringByAppendingPathComponent:file];
        if ([LCUCThemeExpectedExtension(file) isEqual:@"svg"]) {
            NSData *data = LCUCReadThemeFile(assetPath, 2 * 1024 * 1024);
            if (!LCUCThemeValidateAssetData(data, @"svg", NULL)) return nil;
            continue;
        }
        NSDictionary *attrs = [NSFileManager.defaultManager attributesOfItemAtPath:assetPath error:NULL];
        if (![attrs.fileType isEqual:NSFileTypeRegular] || attrs.fileSize < 24) return nil;
    }
    return @{@"folder":folder, @"snapshot":snapshot, @"manifest":manifest};
}

- (NSArray<NSDictionary *> *)scanThemeDirectory:(NSString *)relative {
    NSMutableArray *entries = [NSMutableArray array];
    for (NSString *name in [self subdirectories:relative]) {
        @autoreleasepool {
            NSDictionary *entry = [self entryForFolder:[relative stringByAppendingPathComponent:name]];
            if (entry) [entries addObject:entry];
        }
    }
    return entries;
}

- (NSArray<NSDictionary *> *)downloadedThemesInDirectory:(NSString *)directory {
    NSMutableArray *entries = [NSMutableArray array];
    NSMutableDictionary *unavailable = [NSMutableDictionary dictionary];
    NSMutableSet *seen = [NSMutableSet set];
    NSOrderedSet *roots = [NSOrderedSet orderedSetWithArray:@[directory, LCUCDefaultPetsRelative(), @"pets"]];
    for (NSString *root in roots) {
        for (NSString *name in [self subdirectories:root]) @autoreleasepool {
            if (!LCUCThemeIsPermitted(name.lowercaseString)) continue;
            NSString *folder = [root stringByAppendingPathComponent:name];
            NSDictionary *entry = [self entryForFolder:folder];
            if (entry) {
                NSString *key = LCUCThemeEntryKey(entry);
                if (![seen containsObject:key]) {
                    [entries addObject:entry];
                    [seen addObject:key];
                }
                continue;
            }
            NSString *path = [self directoryPath:folder];
            NSData *pet = LCUCReadThemeFile([path stringByAppendingPathComponent:@"pet.json"], 65536);
            NSData *data = pet ?: LCUCReadThemeFile([path stringByAppendingPathComponent:@"theme.json"], 1024 * 1024);
            if (!data.length) continue;
            id json = [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL];
            NSDictionary *manifest = [json isKindOfClass:NSDictionary.class] ? json : nil;
            NSDictionary *source = [manifest[@"source"] isKindOfClass:NSDictionary.class] ? manifest[@"source"] : nil;
            BOOL codex = pet || [source[@"type"] isEqual:@"codex-pet"];
            id title = manifest[@"name"] ?: manifest[@"displayName"];
            if ([title isKindOfClass:NSDictionary.class]) title = title[@"zh"] ?: title[@"en"];
            NSDictionary *invalid = @{@"id":name.lowercaseString, @"folder":folder, @"manifest":data,
                @"name":[title isKindOfClass:NSString.class] ? title : name, @"unsupported":@YES, @"codex":@(codex)};
            NSString *key = LCUCThemeEntryKey(invalid);
            if (!unavailable[key]) unavailable[key] = invalid;
        }
    }
    for (NSString *key in [unavailable.allKeys sortedArrayUsingSelector:@selector(compare:)])
        if (![seen containsObject:key]) [entries addObject:unavailable[key]];
    return entries;
}

- (NSDictionary *)prepareLocalEntry:(NSDictionary *)entry inDirectory:(NSString *)directory {
    NSString *folder = entry[@"folder"];
    if (!LCUCThemeFolderInRoots(folder, directory)) return nil;
    NSDictionary *source = [self entryForFolder:folder];
    if (![LCUCThemeEntryKey(source) isEqual:LCUCThemeEntryKey(entry)]) return nil;
    if ([folder.stringByDeletingLastPathComponent isEqual:directory]) return source;
    NSString *destination = [directory stringByAppendingPathComponent:folder.lastPathComponent];
    NSDictionary *existing = [self entryForFolder:destination];
    if ([LCUCThemeEntryKey(existing) isEqual:LCUCThemeEntryKey(source)]) return existing;
    NSFileManager *manager = NSFileManager.defaultManager;
    NSString *root = [self directoryPath:directory];
    if (!root && LCUCIsDefaultPetsDir(directory)) {
        [manager createDirectoryAtPath:[self.documentsDirectory stringByAppendingPathComponent:directory]
            withIntermediateDirectories:YES attributes:nil error:NULL];
        root = [self directoryPath:directory];
    }
    if (!root) return nil;
    NSString *target = [root stringByAppendingPathComponent:folder.lastPathComponent];
    if ([manager attributesOfItemAtPath:target error:NULL]) return source;
    NSString *path = [self directoryPath:folder];
    if (!path || ![manager copyItemAtPath:path toPath:target error:NULL]) return nil;
    NSDictionary *copy = [self entryForFolder:destination];
    if ([LCUCThemeEntryKey(copy) isEqual:LCUCThemeEntryKey(source)]) return copy;
    [manager removeItemAtPath:target error:NULL];
    return nil;
}

+ (NSDictionary *)preferredEntry:(NSString *)savedFolder inThemes:(NSArray<NSDictionary *> *)entries {
    if (!savedFolder.length) return nil;
    for (NSDictionary *entry in entries) {
        if (!entry[@"unsupported"] && [entry[@"folder"] isEqual:savedFolder]) return entry;
    }
    return nil;
}

- (CGImageRef)copyPreviewForSnapshot:(LCUCThemeSnapshot *)snapshot folder:(NSString *)folder {
    if (!LCUCThemeIsPermitted(snapshot.themeId)) return NULL;
    NSString *directory = folder ? [self directoryPath:folder] :
        [self _installedDirectory:snapshot.themeId version:snapshot.version];
    if (!directory.length) return NULL; // 文件夹已删/移动时 directoryPath 返回 nil，nil path 传 fileExists 会崩
    NSString *assets = [directory stringByAppendingPathComponent:@"assets"];
    BOOL wrapper = [[snapshot primaryFileForState:@"idle" mini:NO] isEqual:@"codex-pet-idle-loop.svg"];
    if (wrapper || [NSFileManager.defaultManager fileExistsAtPath:[directory stringByAppendingPathComponent:@"pet.json"]]) {
        if (wrapper && !LCUCThemeIsDirectory(assets)) return NULL;
        NSString *sheet = [(wrapper ? assets : directory) stringByAppendingPathComponent:@"spritesheet.webp"];
        if (![[NSFileManager.defaultManager attributesOfItemAtPath:sheet error:NULL].fileType isEqual:NSFileTypeRegular]) return NULL;
        LCUCThemeRollingClip *clip = LCUCOpenThemeClip(sheet, LCUCCodexRowFile(0), 144);
        return [clip copyFrameCGImageAtIndex:0];
    }
    if (!LCUCThemeIsDirectory(assets)) return NULL;
    for (NSString *state in @[@"mini-idle", @"idle"]) {
        NSString *file = [snapshot primaryFileForState:state mini:[state isEqual:@"mini-idle"]];
        if (!file.length || !LCUCThemeIsSafeAssetFileName(file, nil)) continue;
        NSData *data = LCUCReadThemeFile([assets stringByAppendingPathComponent:file], 48 * 1024 * 1024);
        CGImageRef image = LCUCThemeCopyFirstFrame(data, LCUCThemeExpectedExtension(file), 144, NULL);
        if (image) return image;
    }
    return NULL;
}

- (BOOL)selectLocalFolder:(NSString *)relative {
    NSDictionary *entry = relative ? [self entryForFolder:relative] : nil;
    if (relative && !entry) return NO;
    self.localEntry = entry;
    return YES;
}

- (NSString *)_localDirectory:(NSString *)themeId {
    if (!LCUCThemeIsPermitted(themeId)) return nil;
    LCUCThemeSnapshot *snapshot = self.localEntry[@"snapshot"];
    if (snapshot) {
        if (![snapshot.themeId isEqualToString:themeId]) return nil;
        NSString *folder = self.localEntry[@"folder"];
        return folder ? [self directoryPath:folder] : nil;
    }
    NSString *root = [LCUCPluginRoot(self.documentsDirectory) stringByAppendingPathComponent:@"themes"];
    if (!LCUCThemeIsDirectory(root)) { // 未迁移完时旧位置兜底，不丢整主题
        NSString *legacy = [self.documentsDirectory stringByAppendingPathComponent:@"LCUCThemesLocal"];
        if (LCUCThemeIsDirectory(legacy)) root = legacy;
    }
    return [root stringByAppendingPathComponent:themeId];
}

- (BOOL)hasLocalTheme:(NSString *)themeId {
    NSString *dir = [self _localDirectory:themeId];
    return LCUCThemeIsDirectory(dir) && LCUCThemeIsDirectory(dir.stringByDeletingLastPathComponent);
}

- (NSString *)_installedDirectory:(NSString *)themeId version:(NSString *)version {
    NSString *online = [self versionDirForThemeId:themeId version:version];
    LCUCThemeSnapshot *direct = self.localEntry[@"snapshot"];
    if (direct) {
        if (![direct.themeId isEqualToString:themeId] || ![direct.version isEqual:version]) return nil;
        return [self _localDirectory:themeId];
    }
    return online && [self hasLocalTheme:themeId] ? [self _localDirectory:themeId] : online;
}

- (NSString *)_projectKeyForThemeId:(NSString *)themeId {
    return LCUCThemeIsPermitted(themeId) ? themeId.lowercaseString : nil;
}

- (NSString *)themesRootForThemeId:(NSString *)themeId {
    if (!LCUCThemeIsPermitted(themeId)) return nil;
    NSString *newRoot = [[[_animCacheRootDir stringByAppendingPathComponent:[self _projectKeyForThemeId:themeId]]
                          stringByAppendingPathComponent:@"themes"]
                         stringByAppendingPathComponent:themeId];
    if (LCUCThemeIsDirectory(newRoot)) return newRoot;
    NSString *legacyKey = [themeId isEqualToString:kLCUCThemeIdHash] ? @"hash" :
                          ([themeId isEqualToString:kLCUCThemeIdWhale] ? @"whale" : nil);
    if (legacyKey.length) {
        NSString *legacy = [[[_animCacheRootDir stringByAppendingPathComponent:legacyKey]
                             stringByAppendingPathComponent:@"themes"]
                            stringByAppendingPathComponent:themeId];
        if (LCUCThemeIsDirectory(legacy)) {
            NSString *parent = newRoot.stringByDeletingLastPathComponent;
            [NSFileManager.defaultManager createDirectoryAtPath:parent withIntermediateDirectories:YES attributes:nil error:NULL];
            // versions.json 在主题根内（<themeId>/versions.json，与 _indexFilePath 一致），
            // 整目录 move 一并带走；旧版读写父目录的 versions.json，路径错位留 stray 文件
            if ([NSFileManager.defaultManager moveItemAtPath:legacy toPath:newRoot error:NULL])
                return newRoot;
            return legacy;
        }
    }
    return newRoot;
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
    LCUCThemeSnapshot *direct = self.localEntry[@"snapshot"];
    if ([direct.themeId isEqual:themeId]) return [self hasLocalTheme:themeId] ? direct.version : nil;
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
    if (!LCUCThemeIsSafeAssetFileName(fileName, nil)) return nil;
    NSString *vdir = [self _installedDirectory:themeId version:version];
    if ([self.localEntry[@"codex"] boolValue] && LCUCCodexRow(fileName) >= 0) {
        if ([self.localEntry[@"wrapper"] boolValue]) {
            vdir = [vdir stringByAppendingPathComponent:@"assets"];
            if (!LCUCThemeIsDirectory(vdir)) return nil;
        }
        NSString *sheet = [vdir stringByAppendingPathComponent:@"spritesheet.webp"];
        return [[NSFileManager.defaultManager attributesOfItemAtPath:sheet error:NULL].fileType isEqual:NSFileTypeRegular] ? sheet : nil;
    }
    NSString *assets = [vdir stringByAppendingPathComponent:@"assets"];
    NSString *path = [assets stringByAppendingPathComponent:fileName];
    if (self.localEntry && (!LCUCThemeIsDirectory(assets) ||
        ![[NSFileManager.defaultManager attributesOfItemAtPath:path error:NULL].fileType isEqual:NSFileTypeRegular])) return nil;
    return path;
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
    if (self.localEntry) {
        NSData *data = LCUCReadThemeFile([vdir stringByAppendingPathComponent:@"LICENSE"], 1024 * 1024);
        return data ? [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] : nil;
    }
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

// A user-selected cache folder may also contain their own files or local themes.
// Inventory only our managed layout, and use the identical inventory for size and removal.
- (NSArray<NSString *> *)_downloadCacheFilesProtectingDirectories:(NSArray<NSString *> *)directories error:(NSError **)outError {
    NSFileManager *manager = NSFileManager.defaultManager;
    NSString *root = _animCacheRootDir.stringByStandardizingPath;
    NSError *rootError = nil;
    NSDictionary *rootAttributes = [manager attributesOfItemAtPath:root error:&rootError];
    if (!rootAttributes) {
        if ([rootError.domain isEqual:NSCocoaErrorDomain] &&
            (rootError.code == NSFileNoSuchFileError || rootError.code == NSFileReadNoSuchFileError)) return @[];
        if (outError) *outError = rootError;
        return nil;
    }
    if (![rootAttributes.fileType isEqual:NSFileTypeDirectory]) {
        if (outError) *outError = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFileReadUnknownError
            userInfo:@{NSFilePathErrorKey: root}];
        return nil;
    }
    root = root.stringByResolvingSymlinksInPath;
    BOOL (^hasLocalThemeMarkers)(NSString *) = ^BOOL(NSString *path) {
        // A broken or incomplete local theme is still user data, never disposable cache.
        return [manager attributesOfItemAtPath:[path stringByAppendingPathComponent:@"theme.json"] error:NULL] != nil ||
            [manager attributesOfItemAtPath:[path stringByAppendingPathComponent:@"pet.json"] error:NULL] != nil ||
            [manager attributesOfItemAtPath:[path stringByAppendingPathComponent:@"assets"] error:NULL] != nil;
    };
    if (hasLocalThemeMarkers(root)) return @[];
    NSMutableArray<NSString *> *protected = [NSMutableArray array];
    NSMutableArray<NSString *> *sources = [directories mutableCopy] ?: [NSMutableArray array];
    NSString *local = [self directoryPath:self.localEntry[@"folder"]];
    if (local) [protected addObject:local.stringByResolvingSymlinksInPath];
    [sources addObject:[LCUCPluginRoot(self.documentsDirectory) stringByAppendingPathComponent:@"themes"]];
    [sources addObject:[self.documentsDirectory stringByAppendingPathComponent:@"LCUCThemesLocal"]];
    for (NSString *source in sources) {
        NSString *path = source.stringByResolvingSymlinksInPath;
        if (!path.length) continue;
        if (![path isEqual:root] && ![root hasPrefix:[path stringByAppendingString:@"/"]]) {
            [protected addObject:path];
            continue;
        }
        // Source and cache roots overlap: preserve source themes, not the whole cache.
        NSMutableArray *candidates = [NSMutableArray arrayWithObject:path];
        for (NSString *child in [manager contentsOfDirectoryAtPath:path error:NULL])
            [candidates addObject:[path stringByAppendingPathComponent:child]];
        for (NSString *candidate in candidates) {
            if (hasLocalThemeMarkers(candidate)) [protected addObject:candidate];
        }
    }
    BOOL (^isProtected)(NSString *) = ^BOOL(NSString *path) {
        path = path.stringByResolvingSymlinksInPath;
        for (NSString *source in protected)
            if ([path isEqual:source] || [path hasPrefix:[source stringByAppendingString:@"/"]]) return YES;
        return NO;
    };
    NSMutableArray<NSString *> *files = [NSMutableArray array];
    NSArray *projects = [manager contentsOfDirectoryAtPath:root error:outError];
    if (!projects) return nil;
    for (NSString *project in projects) {
        NSString *directory = [root stringByAppendingPathComponent:project];
        if ((!LCUCThemeIsPermitted(project) && ![@[@"whale", @"hash", @"mutu"] containsObject:project]) ||
            !LCUCThemeIsDirectory(directory) ||
            hasLocalThemeMarkers(directory) || isProtected(directory)) continue;
        NSString *themes = [directory stringByAppendingPathComponent:@"themes"];
        if (LCUCThemeIsDirectory(themes) && !isProtected(themes)) {
            __block NSError *enumerationError = nil;
            NSDirectoryEnumerator *enumerator = [manager enumeratorAtURL:[NSURL fileURLWithPath:themes]
                includingPropertiesForKeys:nil options:0 errorHandler:^BOOL(NSURL *url, NSError *error) {
                    enumerationError = error;
                    return NO;
                }];
            for (NSURL *url in enumerator) {
                NSString *path = url.path;
                NSDictionary *attributes = [manager attributesOfItemAtPath:path error:&enumerationError];
                if (!attributes) break;
                if (isProtected(path)) { [enumerator skipDescendants]; continue; }
                if ([attributes.fileType isEqual:NSFileTypeRegular]) {
                    NSArray<NSString *> *parts = [[path.stringByResolvingSymlinksInPath
                        substringFromIndex:themes.length + 1] pathComponents];
                    if (!LCUCThemeIsPermitted(parts.firstObject)) continue;
                    BOOL metadata = (parts.count == 2 && [parts.lastObject isEqual:@"versions.json"]) ||
                        (parts.count == 3 && [@[@"theme.json", @"LICENSE"] containsObject:parts.lastObject]);
                    BOOL asset = parts.count == 4 && [parts[2] isEqual:@"assets"] &&
                        LCUCThemeIsSafeAssetFileName(parts.lastObject, nil);
                    if (metadata || asset) [files addObject:path];
                }
                else if (![attributes.fileType isEqual:NSFileTypeDirectory]) [enumerator skipDescendants];
            }
            if (enumerationError) { if (outError) *outError = enumerationError; return nil; }
        }
        if (![@[@"whale", @"hash", @"mutu"] containsObject:project]) continue;
        NSArray *clips = [manager contentsOfDirectoryAtPath:directory error:outError];
        if (!clips) return nil;
        for (NSString *name in clips) {
            if (![@[@"mp4", @"apng", @"webp"] containsObject:name.pathExtension.lowercaseString]) continue;
            NSString *path = [directory stringByAppendingPathComponent:name];
            if (!isProtected(path) && [[manager attributesOfItemAtPath:path error:NULL].fileType isEqual:NSFileTypeRegular])
                [files addObject:path];
        }
    }
    return files;
}

- (unsigned long long)downloadCacheBytesProtectingDirectories:(NSArray<NSString *> *)protectedDirectories {
    unsigned long long total = 0;
    for (NSString *path in [self _downloadCacheFilesProtectingDirectories:protectedDirectories error:NULL])
        total += [NSFileManager.defaultManager attributesOfItemAtPath:path error:NULL].fileSize;
    return total;
}

- (BOOL)clearDownloadCacheProtectingDirectories:(NSArray<NSString *> *)protectedDirectories error:(NSError **)error {
    if (error) *error = nil;
    NSArray<NSString *> *files = [self _downloadCacheFilesProtectingDirectories:protectedDirectories error:error];
    if (!files) return NO;
    for (NSString *path in files) {
        // Never recurse here: replacing a file with a directory must not broaden deletion.
        NSDictionary *attributes = [NSFileManager.defaultManager attributesOfItemAtPath:path error:error];
        if (!attributes) return NO;
        if (![attributes.fileType isEqual:NSFileTypeRegular]) continue;
        if (![NSFileManager.defaultManager removeItemAtPath:path error:error]) return NO;
    }
    return YES;
}

- (BOOL)_isDiskTight {
    return [self _availableDiskBytes] < (120ULL * 1024 * 1024); // < 120MB 视为空间紧张，停止后台预取
}

- (LCUCThemeSnapshot *)loadInstalledSnapshotForThemeId:(NSString *)themeId error:(NSString **)outError {
    if (!LCUCThemeIsPermitted(themeId)) {
        if (outError) *outError = LCUC_L(@"暂不支持该主题");
        return nil;
    }
    LCUCThemeSnapshot *direct = self.localEntry[@"snapshot"];
    if ([direct.themeId isEqual:themeId]) return [self hasLocalTheme:themeId] ? direct : nil;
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
            (!snap.miniSupported || [self isAssetReady:mIdle themeId:themeId version:snap.version])) {
            return snap;
        }
    }
    if (outError) *outError = LCUC_L(@"本地尚无已就绪的主题缓存");
    return nil;
}

- (void)_fetchURLString:(NSString *)urlStr completion:(void (^)(NSData *data, NSInteger code, NSError *err))completion {
    NSURL *u = [NSURL URLWithString:urlStr ?: @""];
    if (!u || ![u.scheme.lowercaseString isEqualToString:@"https"]) {
        completion(nil, 0, [NSError errorWithDomain:@"LCUCTheme" code:-1
                                           userInfo:@{NSLocalizedDescriptionKey: LCUC_L(@"仅允许经批准的 HTTPS 下载源")}]);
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
