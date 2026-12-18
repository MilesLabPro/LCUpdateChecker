#pragma once
#import "LCUCThemeCacheStore.h"

static NSData *LCUCReadThemeFile(NSString *path, NSUInteger limit) {
    NSDictionary *attrs = [NSFileManager.defaultManager attributesOfItemAtPath:path error:NULL];
    if (![attrs[NSFileType] isEqual:NSFileTypeRegular] || [attrs[NSFileSize] unsignedLongLongValue] > limit) return nil;
    return [NSData dataWithContentsOfFile:path];
}

@implementation LCUCThemeCacheStore (LCUCTransfer)

- (NSString *)_stageLocalTheme:(LCUCThemeSnapshot *)snapshot from:(NSString *)source
                      manifest:(NSData *)manifest into:(NSString *)stage {
    NSFileManager *manager = NSFileManager.defaultManager;
    NSString *assets = [source stringByAppendingPathComponent:@"assets"];
    NSString *target = [stage stringByAppendingPathComponent:@"assets"];
    if (![[manager attributesOfItemAtPath:assets error:NULL][NSFileType] isEqual:NSFileTypeDirectory])
        return @"无效的 assets 目录";
    if (![manager createDirectoryAtPath:target withIntermediateDirectories:NO attributes:nil error:NULL] ||
        ![manifest writeToFile:[stage stringByAppendingPathComponent:@"theme.json"] atomically:NO] ||
        ![snapshot.version writeToFile:[stage stringByAppendingPathComponent:@"version"]
                             atomically:NO encoding:NSUTF8StringEncoding error:NULL]) return @"无法写入主题清单";
    NSString *licensePath = [source stringByAppendingPathComponent:@"LICENSE"];
    if ([manager attributesOfItemAtPath:licensePath error:NULL]) {
        NSData *license = LCUCReadThemeFile(licensePath, 1024 * 1024);
        if (!license.length || ![license writeToFile:[stage stringByAppendingPathComponent:@"LICENSE"] atomically:NO])
            return @"无法导入 LICENSE";
    }
    NSMutableSet *required = [NSMutableSet setWithArray:snapshot.coreBootstrapFiles];
    for (NSString *name in [manager contentsOfDirectoryAtPath:assets error:NULL]) {
        if (!LCUCThemeIsSafeAssetFileName(name, snapshot.expectedExtension)) continue;
        @autoreleasepool {
            NSData *data = LCUCReadThemeFile([assets stringByAppendingPathComponent:name], 48 * 1024 * 1024);
            if (!LCUCThemeValidateAssetData(data, snapshot.expectedExtension, NULL) ||
                ![data writeToFile:[target stringByAppendingPathComponent:name] atomically:NO])
                return [NSString stringWithFormat:@"素材无效或无法写入：%@", name];
            [required removeObject:name];
        }
    }
    return required.count ? [NSString stringWithFormat:@"缺少核心素材：%@", required.anyObject] : nil;
}

- (BOOL)importLocalFolder:(NSURL *)folder error:(NSString **)error {
    NSFileManager *manager = NSFileManager.defaultManager;
    if (!folder.isFileURL || ![[manager attributesOfItemAtPath:folder.path error:NULL][NSFileType] isEqual:NSFileTypeDirectory]) {
        if (error) *error = @"请选择主题文件夹";
        return NO;
    }
    NSData *manifest = LCUCReadThemeFile([folder.path stringByAppendingPathComponent:@"theme.json"], 1024 * 1024);
    id json = manifest ? [NSJSONSerialization JSONObjectWithData:manifest options:0 error:NULL] : nil;
    if (![json isKindOfClass:NSDictionary.class]) {
        if (error) *error = @"无法读取 theme.json";
        return NO;
    }
    id name = json[@"name"];
    if ([name isKindOfClass:NSDictionary.class]) name = name[@"en"] ?: name[@"zh"];
    id identifier = json[@"id"] ?: json[@"themeId"] ?: name ?: folder.lastPathComponent;
    if ([identifier isEqual:@"鲸鱼娘"]) identifier = kLCUCThemeIdWhale;
    NSString *themeId = [identifier isKindOfClass:NSString.class] ? [identifier lowercaseString] : nil;
    NSString *destination = [self _localDirectory:themeId];
    if (!destination || [folder.lastPathComponent.lowercaseString isEqual:kLCUCThemeIdHash] ||
        ![json[@"license"] isEqual:@"CC BY-NC-SA 4.0"]) {
        if (error) *error = @"仅支持已获许可的鲸鱼娘主题";
        return NO;
    }
    LCUCThemeSnapshot *snapshot = [LCUCThemeSnapshot snapshotWithThemeId:themeId jsonData:manifest error:error];
    if (!snapshot) return NO;
    if (![self versionDirForThemeId:themeId version:snapshot.version]) {
        if (error) *error = @"主题版本无效";
        return NO;
    }
    NSString *parent = destination.stringByDeletingLastPathComponent;
    NSString *stage = [parent stringByAppendingPathComponent:[@".import-" stringByAppendingString:NSUUID.UUID.UUIDString]];
    if (![manager createDirectoryAtPath:parent withIntermediateDirectories:YES attributes:nil error:NULL] ||
        ![[manager attributesOfItemAtPath:parent error:NULL][NSFileType] isEqual:NSFileTypeDirectory] ||
        ![manager createDirectoryAtPath:stage withIntermediateDirectories:NO attributes:nil error:NULL]) {
        if (error) *error = @"无法创建本地主题目录";
        return NO;
    }
    NSString *failure = [self _stageLocalTheme:snapshot from:folder.path manifest:manifest into:stage];
    if (!failure) {
        unsigned int flags = [manager fileExistsAtPath:destination] ? RENAME_SWAP : RENAME_EXCL;
        if (renamex_np(stage.fileSystemRepresentation, destination.fileSystemRepresentation, flags) != 0)
            failure = @"无法替换本地主题";
    }
    [manager removeItemAtPath:stage error:NULL];
    if (error) *error = failure;
    return !failure;
}

- (void)_downloadCoreFiles:(NSArray<NSString *> *)coreFiles
                     index:(NSInteger)idx
                totalSteps:(NSInteger)totalSteps
                    source:(LCUCThemeApprovedSource)src
                  snapshot:(LCUCThemeSnapshot *)snap
                 installed:(LCUCThemeSnapshot *)installed
                  stageDir:(NSString *)stageDir
               stageAssets:(NSString *)stageAssets
              manifestData:(NSData *)mData
               licenseData:(NSData *)licData
                  progress:(void (^)(NSString *, NSInteger, NSInteger))progress
                completion:(void (^)(LCUCThemeSnapshot *, NSString *))completion {
    if (idx >= (NSInteger)coreFiles.count) {
        NSString *tid = [snap.themeId copy];
        NSString *sDir = [stageDir copy];
        NSString *sAssets = [stageAssets copy];
        dispatch_async(_ioQueue, ^{
            NSString *finalDir = [self versionDirForThemeId:tid version:snap.version];
            if (!finalDir.length || !sDir.length) {
                if (completion) dispatch_async(dispatch_get_main_queue(), ^{ completion(installed, @"路径生成失败"); });
                return;
            }
            [NSFileManager.defaultManager createDirectoryAtPath:finalDir.stringByDeletingLastPathComponent
                                    withIntermediateDirectories:YES attributes:nil error:nil];
            NSString *finalAssets = [finalDir stringByAppendingPathComponent:@"assets"];
            if ([NSFileManager.defaultManager fileExistsAtPath:finalDir]) {
                [NSFileManager.defaultManager createDirectoryAtPath:finalAssets withIntermediateDirectories:YES attributes:nil error:nil];
                for (NSString *fn in [NSFileManager.defaultManager contentsOfDirectoryAtPath:sAssets error:nil] ?: @[]) {
                    NSString *sp = [sAssets stringByAppendingPathComponent:fn];
                    NSString *dp = [finalAssets stringByAppendingPathComponent:fn];
                    [NSFileManager.defaultManager removeItemAtPath:dp error:nil];
                    [NSFileManager.defaultManager moveItemAtPath:sp toPath:dp error:nil];
                    LCUCExcludePathFromBackup(dp);
                }
                [mData writeToFile:[finalDir stringByAppendingPathComponent:@"theme.json"] atomically:YES];
                [licData writeToFile:[finalDir stringByAppendingPathComponent:@"LICENSE"] atomically:YES];
                [NSFileManager.defaultManager removeItemAtPath:sDir error:nil];
            } else {
                [NSFileManager.defaultManager moveItemAtPath:sDir toPath:finalDir error:nil];
            }
            LCUCExcludePathFromBackup(finalDir);
            NSString *oldActive = [self activeVersionForThemeId:tid];
            NSMutableDictionary *vIdx = [[self _readVersionIndexForThemeId:tid] mutableCopy];
            if (oldActive.length && ![oldActive isEqualToString:snap.version]) {
                vIdx[@"previous"] = oldActive;
            }
            vIdx[@"active"] = snap.version;
            [self _writeVersionIndex:vIdx forThemeId:tid];
            [self pruneVersionsForThemeId:tid protectedFiles:nil];
            if (completion) dispatch_async(dispatch_get_main_queue(), ^{ completion(snap, nil); });
        });
        return;
    }
    NSString *fn = coreFiles[idx];
    if (progress) dispatch_async(dispatch_get_main_queue(), ^{
        progress([NSString stringWithFormat:@"正在准备核心动作 %@…", fn], idx + 2, totalSteps);
    });
    NSString *existing = [self assetPathForFile:fn themeId:snap.themeId version:snap.version];
    NSData *existData = existing ? [NSData dataWithContentsOfFile:existing] : nil;
    if (existData && LCUCThemeValidateAssetData(existData, snap.expectedExtension, NULL)) {
        [existData writeToFile:[stageAssets stringByAppendingPathComponent:fn] atomically:YES];
        [self _downloadCoreFiles:coreFiles index:idx + 1 totalSteps:totalSteps source:src snapshot:snap
                       installed:installed stageDir:stageDir stageAssets:stageAssets
                    manifestData:mData licenseData:licData progress:progress completion:completion];
        return;
    }
    NSString *assetURL = [src.assetsBaseURL stringByAppendingString:fn];
    [self _fetchURLString:assetURL completion:^(NSData *aData, NSInteger aCode, NSError *aErr) {
        if (aErr || aCode >= 400 || !LCUCThemeValidateAssetData(aData, snap.expectedExtension, NULL)) {
            [NSFileManager.defaultManager removeItemAtPath:stageDir error:nil];
            if (completion) dispatch_async(dispatch_get_main_queue(), ^{
                completion(installed, [NSString stringWithFormat:@"核心素材 %@ 下载或解码校验失败", fn]);
            });
            return;
        }
        BOOL wrote = [aData writeToFile:[stageAssets stringByAppendingPathComponent:fn] atomically:YES];
        if (!wrote) {
            [NSFileManager.defaultManager removeItemAtPath:stageDir error:nil];
            if (completion) dispatch_async(dispatch_get_main_queue(), ^{
                completion(installed, @"写入主题缓存失败（空间不足）");
            });
            return;
        }
        [self _downloadCoreFiles:coreFiles index:idx + 1 totalSteps:totalSteps source:src snapshot:snap
                       installed:installed stageDir:stageDir stageAssets:stageAssets
                    manifestData:mData licenseData:licData progress:progress completion:completion];
    }];
}

- (void)bootstrapTheme:(NSString *)themeId
              progress:(void (^)(NSString *stage, NSInteger doneCount, NSInteger totalCount))progress
            completion:(void (^)(LCUCThemeSnapshot *snapshot, NSString *errorMsg))completion {
    // 门控第一道关：未授权前禁止任何网络请求和磁盘读取
    if (!LCUCThemeIsPermitted(themeId)) {
        if (completion) dispatch_async(dispatch_get_main_queue(), ^{
            completion(nil, @"该主题未获跨项目书面授权，已拦截");
        });
        return;
    }
    if ([self hasLocalTheme:themeId]) {
        NSString *failure = nil;
        LCUCThemeSnapshot *local = [self loadInstalledSnapshotForThemeId:themeId error:&failure];
        if (completion) dispatch_async(dispatch_get_main_queue(), ^{ completion(local, failure); });
        return;
    }
    LCUCThemeApprovedSource src = {0};
    if (!LCUCThemeGetApprovedSource(themeId, &src)) {
        if (completion) dispatch_async(dispatch_get_main_queue(), ^{
            completion(nil, @"该主题暂无经批准的下载源");
        });
        return;
    }

    // 若目标版本已完整安装则直接复用（零网络）
    LCUCThemeSnapshot *installed = [self loadInstalledSnapshotForThemeId:themeId error:nil];
    if (installed && [installed.version isEqualToString:src.version]) {
        BOOL allCoreReady = YES;
        for (NSString *cf in [installed coreBootstrapFiles]) {
            if (![self isAssetReady:cf themeId:themeId version:installed.version]) { allCoreReady = NO; break; }
        }
        if (allCoreReady) {
            if (completion) dispatch_async(dispatch_get_main_queue(), ^{ completion(installed, nil); });
            return;
        }
    }

    if ([self _availableDiskBytes] < 30ULL * 1024 * 1024) {
        if (completion) dispatch_async(dispatch_get_main_queue(), ^{
            completion(installed, @"设备可用存储空间不足（< 30 MB），已停止下载");
        });
        return;
    }

    if (progress) dispatch_async(dispatch_get_main_queue(), ^{ progress(@"正在校验主题清单…", 0, 6); });
    [self _fetchURLString:src.manifestURL completion:^(NSData *mData, NSInteger mCode, NSError *mErr) {
        if (mErr || mCode >= 400 || !mData.length) {
            if (completion) dispatch_async(dispatch_get_main_queue(), ^{
                completion(installed, mErr.localizedDescription ?: [NSString stringWithFormat:@"拉取清单失败 (HTTP %ld)", (long)mCode]);
            });
            return;
        }
        if (src.manifestSHA256.length && ![[LCUCSHA256Hex(mData) lowercaseString] isEqualToString:src.manifestSHA256.lowercaseString]) {
            if (completion) dispatch_async(dispatch_get_main_queue(), ^{
                completion(installed, @"主题清单 SHA-256 摘要不匹配，已拒绝切换");
            });
            return;
        }
        NSString *parseErr = nil;
        LCUCThemeSnapshot *snap = [LCUCThemeSnapshot snapshotWithThemeId:themeId jsonData:mData error:&parseErr];
        if (!snap || ![snap.version isEqualToString:src.version]) {
            if (completion) dispatch_async(dispatch_get_main_queue(), ^{
                completion(installed, parseErr ?: @"主题清单版本与批准锁定版本不一致");
            });
            return;
        }

        if (progress) dispatch_async(dispatch_get_main_queue(), ^{ progress(@"正在下载授权与署名文件…", 1, 6); });
        [self _fetchURLString:src.licenseURL completion:^(NSData *licData, NSInteger licCode, NSError *licErr) {
            if (licErr || licCode >= 400 || !licData.length) {
                if (completion) dispatch_async(dispatch_get_main_queue(), ^{
                    completion(installed, @"拉取主题 LICENSE 署名失败");
                });
                return;
            }
            if (src.licenseSHA256.length && ![[LCUCSHA256Hex(licData) lowercaseString] isEqualToString:src.licenseSHA256.lowercaseString]) {
                if (completion) dispatch_async(dispatch_get_main_queue(), ^{
                    completion(installed, @"主题 LICENSE 摘要校验失败");
                });
                return;
            }

            // 在 staging 临时目录准备完整首批包，全部校验通过后才原子切换，失败绝不污染现有活动版本
            NSString *themesRoot = [self themesRootForThemeId:themeId];
            NSString *stageDir = [themesRoot stringByAppendingPathComponent:
                                  [NSString stringWithFormat:@".staging-%@-%@", snap.version, NSUUID.UUID.UUIDString]];
            NSString *stageAssets = [stageDir stringByAppendingPathComponent:@"assets"];
            [NSFileManager.defaultManager createDirectoryAtPath:stageAssets withIntermediateDirectories:YES attributes:nil error:nil];
            [mData writeToFile:[stageDir stringByAppendingPathComponent:@"theme.json"] atomically:YES];
            [licData writeToFile:[stageDir stringByAppendingPathComponent:@"LICENSE"] atomically:YES];

            NSArray<NSString *> *coreFiles = [snap coreBootstrapFiles];
            NSInteger totalSteps = (NSInteger)coreFiles.count + 2;
            [self _downloadCoreFiles:coreFiles index:0 totalSteps:totalSteps source:src snapshot:snap
                           installed:installed stageDir:stageDir stageAssets:stageAssets
                        manifestData:mData licenseData:licData progress:progress completion:completion];
        }];
    }];
}

- (void)ensureAsset:(NSString *)fileName
           snapshot:(LCUCThemeSnapshot *)snapshot
         completion:(void (^)(BOOL ok, NSString *path))completion {
    if (!snapshot || !LCUCThemeIsPermitted(snapshot.themeId) ||
        !LCUCThemeIsSafeAssetFileName(fileName, snapshot.expectedExtension)) {
        if (completion) dispatch_async(dispatch_get_main_queue(), ^{ completion(NO, nil); });
        return;
    }
    NSString *dst = [self assetPathForFile:fileName themeId:snapshot.themeId version:snapshot.version];
    if ([self isAssetReady:fileName themeId:snapshot.themeId version:snapshot.version]) {
        if (completion) dispatch_async(dispatch_get_main_queue(), ^{ completion(YES, dst); });
        return;
    }
    LCUCThemeApprovedSource src = {0};
    if (!dst || [self hasLocalTheme:snapshot.themeId] || !LCUCThemeGetApprovedSource(snapshot.themeId, &src)) {
        if (completion) dispatch_async(dispatch_get_main_queue(), ^{ completion(NO, nil); });
        return;
    }

    // 按 themeId + version + fileName 合并并发请求（文档 2.5 第 3 条）
    NSString *key = [NSString stringWithFormat:@"%@/%@/%@", snapshot.themeId, snapshot.version, fileName];
    @synchronized (_inflightCallbacks) {
        NSMutableArray *waiters = _inflightCallbacks[key];
        if (waiters) {
            if (completion) [waiters addObject:[completion copy]];
            return;
        }
        waiters = [NSMutableArray array];
        if (completion) [waiters addObject:[completion copy]];
        _inflightCallbacks[key] = waiters;
    }

    NSString *urlStr = [src.assetsBaseURL stringByAppendingString:fileName];
    [self _fetchURLString:urlStr completion:^(NSData *data, NSInteger code, NSError *err) {
        BOOL ok = NO;
        if (!err && code >= 200 && code < 300 && LCUCThemeValidateAssetData(data, snapshot.expectedExtension, NULL)) {
            NSString *dir = dst.stringByDeletingLastPathComponent;
            [NSFileManager.defaultManager createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
            NSString *tmp = [dst stringByAppendingFormat:@".tmp.%@", NSUUID.UUID.UUIDString];
            if ([data writeToFile:tmp atomically:YES]) {
                [NSFileManager.defaultManager removeItemAtPath:dst error:nil];
                ok = [NSFileManager.defaultManager moveItemAtPath:tmp toPath:dst error:nil];
                [NSFileManager.defaultManager removeItemAtPath:tmp error:nil];
                if (ok) LCUCExcludePathFromBackup(dst);
            }
        }
        NSArray<void (^)(BOOL, NSString *)> *cbs = nil;
        @synchronized (self->_inflightCallbacks) {
            cbs = [self->_inflightCallbacks[key] copy];
            [self->_inflightCallbacks removeObjectForKey:key];
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            for (void (^cb)(BOOL, NSString *) in cbs) cb(ok, ok ? dst : nil);
        });
    }];
}

- (void)_prefetchFiles:(NSArray<NSString *> *)list index:(NSUInteger)idx snapshot:(LCUCThemeSnapshot *)snapshot {
    if (idx >= list.count || [self _isDiskTight]) return;
    NSString *fn = list[idx];
    if ([self isAssetReady:fn themeId:snapshot.themeId version:snapshot.version]) {
        [self _prefetchFiles:list index:idx + 1 snapshot:snapshot];
        return;
    }
    __weak typeof(self) weakSelf = self;
    [self ensureAsset:fn snapshot:snapshot completion:^(BOOL ok, NSString *path) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 80 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
            [weakSelf _prefetchFiles:list index:idx + 1 snapshot:snapshot];
        });
    }];
}

- (void)prefetchForSnapshot:(LCUCThemeSnapshot *)snapshot onLeft:(BOOL)onLeft {
    if (!snapshot || !LCUCThemeIsPermitted(snapshot.themeId)) return;
    if ([self hasLocalTheme:snapshot.themeId] || [self _isDiskTight]) return;
    [self _prefetchFiles:[snapshot prefetchFilesForLeftSide:onLeft] index:0 snapshot:snapshot];
}

- (void)pruneVersionsForThemeId:(NSString *)themeId protectedFiles:(NSSet<NSString *> *)protectedFiles {
    if (!LCUCThemeIsPermitted(themeId) || [self hasLocalTheme:themeId]) return;
    NSString *root = [self themesRootForThemeId:themeId];
    if (!root) return;
    NSString *act = [self activeVersionForThemeId:themeId];
    NSString *prev = [self previousVersionForThemeId:themeId];
    for (NSString *entry in [NSFileManager.defaultManager contentsOfDirectoryAtPath:root error:nil] ?: @[]) {
        if ([entry isEqualToString:@"versions.json"]) continue;
        if ([entry hasPrefix:@".staging-"]) continue;
        if ((act && [entry isEqualToString:act]) || (prev && [entry isEqualToString:prev])) continue;
        [NSFileManager.defaultManager removeItemAtPath:[root stringByAppendingPathComponent:entry] error:nil];
    }
}

- (void)evictNonCoreAssetsForSnapshot:(LCUCThemeSnapshot *)snapshot protectedFiles:(NSSet<NSString *> *)protectedFiles {
    if (!snapshot || !LCUCThemeIsPermitted(snapshot.themeId) || [self hasLocalTheme:snapshot.themeId]) return;
    // 先清上个旧版本
    NSString *prev = [self previousVersionForThemeId:snapshot.themeId];
    if (prev.length && ![prev isEqualToString:snapshot.version]) {
        NSString *pdir = [self versionDirForThemeId:snapshot.themeId version:prev];
        if (pdir) [NSFileManager.defaultManager removeItemAtPath:pdir error:nil];
        NSMutableDictionary *idx = [[self _readVersionIndexForThemeId:snapshot.themeId] mutableCopy];
        [idx removeObjectForKey:@"previous"];
        [self _writeVersionIndex:idx forThemeId:snapshot.themeId];
    }
    // 再清当前版本可再下载的非核心资源，严禁删除核心文件与当前播放/切换中的文件
    NSMutableSet *keep = [NSMutableSet setWithArray:[snapshot coreBootstrapFiles]];
    if (protectedFiles.count) [keep unionSet:protectedFiles];
    NSString *assetsDir = [[self versionDirForThemeId:snapshot.themeId version:snapshot.version]
                           stringByAppendingPathComponent:@"assets"];
    for (NSString *fn in [NSFileManager.defaultManager contentsOfDirectoryAtPath:assetsDir error:nil] ?: @[]) {
        if ([keep containsObject:fn]) continue;
        [NSFileManager.defaultManager removeItemAtPath:[assetsDir stringByAppendingPathComponent:fn] error:nil];
    }
}

- (void)clearThemeCache:(NSString *)themeId {
    if (!LCUCThemeIsWhitelisted(themeId)) return;
    NSString *root = [[[_animCacheRootDir stringByAppendingPathComponent:[self _projectKeyForThemeId:themeId]]
                       stringByAppendingPathComponent:@"themes"]
                      stringByAppendingPathComponent:themeId];
    if (root) [NSFileManager.defaultManager removeItemAtPath:root error:nil];
}

@end
