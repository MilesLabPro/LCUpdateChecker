#pragma once
#import "LCUCThemeRuntime+Render.h"
#import "LCUCThemeDownloadVC.h"
#import "LCUCThemeDelete.h"
#import "LCUCAnimGalleryVC.h"
#import "LCUCDesign.h"

@interface LCUCThemeSettingsVC : UITableViewController <UIDocumentPickerDelegate>
@property (copy) void (^editCustomImage)(UIViewController *presenter);
@end

// 扫描结果进程内缓存：进设置页先秒显上次结果，后台过期才刷新（旧版每次全量扫描+拦点击=慢不丝滑）
static NSArray<NSDictionary *> *gLCUCCachedThemeEntries;
static unsigned long long gLCUCCachedThemeBytes;
static NSDate *gLCUCCachedThemeScanAt;
static NSMutableDictionary<NSString *, UIImage *> *gLCUCPreviewCache;
static NSMutableSet<NSString *> *gLCUCPreviewLoading;

@implementation LCUCThemeSettingsVC {
    NSArray<NSDictionary *> *_entries;
    LCUCThemeCacheStore *_downloads;
    LCUCThemeDownloadVC *_catalogPage;
    NSString *_catalogStatus;
    BOOL _rescanPending;
    LCUCThemeSnapshot *_currentSnapshot;
    NSString *_currentFolder;
    NSString *_busyTheme;
    BOOL _scanning;
    BOOL _clearing;
    NSInteger _pickingFolder; // 0: none, 1: themes, 2: cache
    unsigned long long _cacheBytes;
    NSMutableDictionary<NSString *, UIImage *> *_previewCache;
    NSDate *_lastScanAt;
    NSMutableSet<NSNumber *> *_expandedKinds; // 已下载分类展开状态，默认全部收拢
    NSArray<NSNumber *> *_cachedKinds;
    NSArray<NSDictionary *> *_cachedRows;
    NSMutableDictionary<NSNumber *, UIView *> *_headerCache;
    BOOL _pendingReload;
}

- (instancetype)init {
    return [super initWithStyle:UITableViewStyleInsetGrouped];
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.title = LCUC_L(@"宠物形象");
    LCUCStyleTable(self.tableView);
    self.tableView.estimatedRowHeight = LCUCRowHeightPet;
    self.tableView.estimatedSectionHeaderHeight = 58;
    self.tableView.estimatedSectionFooterHeight = 2;
    [self.tableView registerClass:UITableViewCell.class forCellReuseIdentifier:@"pet"];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(_refreshVisibleThemes)
                                              name:@"LCUCSharedSettingsChanged" object:nil];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(_refreshVisibleThemes)
                                              name:@"LCUCTriggerChanged" object:nil];
    if (!gLCUCPreviewCache) gLCUCPreviewCache = [NSMutableDictionary dictionary];
    if (!gLCUCPreviewLoading) gLCUCPreviewLoading = [NSMutableSet set];
    _previewCache = gLCUCPreviewCache;
    _expandedKinds = [NSMutableSet set];
    if (gLCUCCachedThemeEntries) { _entries = gLCUCCachedThemeEntries; _cacheBytes = gLCUCCachedThemeBytes; _lastScanAt = gLCUCCachedThemeScanAt; }
}

- (void)viewWillAppear:(BOOL)animated {
    [super viewWillAppear:animated];
    // 秒开：有缓存先显示，30 秒内不重扫；过期后台刷新不拦点击
    // 每次进页后台重扫：刚下载完（哈希/自定义）回来必须立刻显示，旧版 30 秒缓存挡住新下载
    [self.tableView reloadData];
    [self _scanThemes];
}

- (void)_refreshVisibleThemes {
    if (self.viewIfLoaded.window) [self _scanThemes];
}
// 滚动中整表 reload 会杀惯性=掉帧：延到停滚再刷
- (void)_reloadTableSoon {
    if (self.tableView.isDragging || self.tableView.isDecelerating) { _pendingReload = YES; return; }
    [self.tableView reloadData];
}
- (void)_flushPendingReload {
    if (!_pendingReload) return;
    _pendingReload = NO;
    [self.tableView reloadData];
}
- (void)scrollViewDidEndDragging:(UIScrollView *)sv willDecelerate:(BOOL)decel {
    if (!decel) [self _flushPendingReload];
}
- (void)scrollViewDidEndDecelerating:(UIScrollView *)sv { [self _flushPendingReload]; }

- (NSArray<NSString *> *)_protectedDirectoriesForStore:(LCUCThemeCacheStore *)store {
    NSString *directory = [store directoryPath:LCUCThemeDirectory()];
    NSMutableArray *paths = [NSMutableArray array];
    if (directory) [paths addObject:directory];
    for (NSString *relative in @[LCUCDefaultPetsRelative(), @"pets"]) {
        NSString *root = [store directoryPath:relative];
        if (root && ![paths containsObject:root]) [paths addObject:root];
    }
    NSString *folder = [store directoryPath:store.localEntry[@"folder"]];
    if (folder) [paths addObject:folder];
    return paths;
}

// 清理已下载的完整清单：Codex 主题（指定文件夹+默认 pets）、鲸鱼/哈希/Muse 动画
//（指定+默认 LCUCAnimCache+主题缓存根）、整主题缓存、自定义图片。
// 只认插件管理落点，指定文件夹里用户自己的文件绝不碰。旧版只清主题缓存并保护
// 本地主题，Codex/动画/自定义清完还在列表里，且大小口径只算缓存、为 0 时行禁用点不出确认。
- (NSArray<NSString *> *)_downloadedPathsForCleanup:(LCUCThemeCacheStore *)store
                                            entries:(NSArray<NSDictionary *> *)entries {
    NSFileManager *fm = NSFileManager.defaultManager;
    NSMutableSet<NSString *> *paths = [NSMutableSet set];
    NSString *docs = LCUCDocuments();
    NSString *selected = LCUCDownloadFolderPath();
    NSMutableArray<NSString *> *themeRoots = [NSMutableArray array];
    if (selected.length) [themeRoots addObject:selected];
    NSString *dirPath = [store directoryPath:LCUCThemeDirectory()];
    if (dirPath.length && ![themeRoots containsObject:dirPath]) [themeRoots addObject:dirPath];
    if (docs.length) {
        for (NSString *rel in @[LCUCDefaultPetsRelative(), @"pets"]) {
            NSString *pets = [docs stringByAppendingPathComponent:rel];
            if (![themeRoots containsObject:pets]) [themeRoots addObject:pets];
        }
    }
    for (NSString *root in themeRoots) {
        // 指定下载文件夹是用户目录：其中主题只按已扫描条目删（下方 entries），
        // 不扫目录认 pet.json 就整删——用户自己的同名文件夹绝不碰。
        if (selected.length && [root isEqual:selected]) continue;
        NSError *enumErr = nil;
        NSArray *children = [fm contentsOfDirectoryAtPath:root error:&enumErr];
        if (!children) continue; // 枚举失败不当空目录
        for (NSString *child in children) {
            NSString *path = [root stringByAppendingPathComponent:child];
            BOOL isDir = NO;
            if (![fm fileExistsAtPath:path isDirectory:&isDir] || !isDir) continue;
            if ([fm fileExistsAtPath:[path stringByAppendingPathComponent:@"pet.json"]] ||
                [fm fileExistsAtPath:[path stringByAppendingPathComponent:@"theme.json"]] ||
                [fm fileExistsAtPath:[path stringByAppendingPathComponent:@"spritesheet.webp"]])
                [paths addObject:path.stringByStandardizingPath];
        }
    }
    NSMutableArray<NSString *> *animRoots = [NSMutableArray array];
    if (selected.length) [animRoots addObject:selected];
    if (docs.length) { [animRoots addObject:LCUCAnimCacheRoot(docs)];
        [animRoots addObject:[docs stringByAppendingPathComponent:@"LCUCAnimCache"]]; }
    if (store.animCacheRootDir.length && ![animRoots containsObject:store.animCacheRootDir])
        [animRoots addObject:store.animCacheRootDir];
    for (NSString *root in animRoots) {
        if (selected.length && [root isEqual:selected]) continue; // 用户目录只删已扫描条目
        for (NSString *sub in @[@"whale", @"hash", @"mutu", @"whale-chan", @"hash-sage"]) {
            NSString *path = [root stringByAppendingPathComponent:sub];
            BOOL isDir = NO;
            if ([fm fileExistsAtPath:path isDirectory:&isDir] && isDir)
                [paths addObject:path.stringByStandardizingPath];
        }
        // 整主题缓存：<根>/<themeId>/themes（whale-chan/hash-sage 已整目录在上）
        NSError *enumErr = nil;
        NSArray *rootChildren = [fm contentsOfDirectoryAtPath:root error:&enumErr];
        if (!rootChildren) continue;
        for (NSString *child in rootChildren) {
            NSString *themes = [[root stringByAppendingPathComponent:child]
                stringByAppendingPathComponent:@"themes"];
            BOOL isDir = NO;
            if ([fm fileExistsAtPath:themes isDirectory:&isDir] && isDir)
                [paths addObject:themes.stringByStandardizingPath];
            NSString *file = [root stringByAppendingPathComponent:child];
            if ([child hasPrefix:@"hash-sage-"] || [child hasPrefix:@"whale-chan-"] || [child hasPrefix:@"mutu-"]) {
                BOOL fDir = NO;
                if ([fm fileExistsAtPath:file isDirectory:&fDir] && !fDir)
                    [paths addObject:file.stringByStandardizingPath];
            }
        }
    }
    // 已下载列表里的每一条都必须在清单内（扫描认了的，清理不许漏）
    for (NSDictionary *e in entries) {
        if (e[@"path"]) [paths addObject:[e[@"path"] stringByStandardizingPath]];
        if (e[@"folder"]) {
            NSString *p = [store directoryPath:e[@"folder"]];
            if (p.length) [paths addObject:p.stringByStandardizingPath];
            if (docs.length && e[@"folder"]) {
                for (NSString *rel in @[LCUCDefaultPetsRelative(), @"pets"]) {
                    NSString *alt = [[docs stringByAppendingPathComponent:rel]
                        stringByAppendingPathComponent:[e[@"folder"] lastPathComponent]];
                    // 默认目录同名副本只在带主题标记时才算插件管理文件
                    if ([fm fileExistsAtPath:[alt stringByAppendingPathComponent:@"pet.json"]] ||
                        [fm fileExistsAtPath:[alt stringByAppendingPathComponent:@"theme.json"]])
                        [paths addObject:alt.stringByStandardizingPath];
                }
            }
        }
    }
    if (docs.length) {
        for (NSString *custom in @[LCUCCustomAvatarPath(docs) ?: @"",
                                   [docs stringByAppendingPathComponent:@"LCUCFloatAvatar.img"]])
            if (custom.length && [fm fileExistsAtPath:custom]) [paths addObject:custom.stringByStandardizingPath];
    }
    // 去掉被父目录覆盖的子路径，防重复计大小/重复删
    NSArray<NSString *> *sorted = [[paths allObjects] sortedArrayUsingSelector:@selector(compare:)];
    NSMutableArray<NSString *> *out = [NSMutableArray array];
    for (NSString *p in sorted) {
        BOOL covered = NO;
        for (NSString *kept in out)
            if ([p hasPrefix:[kept stringByAppendingString:@"/"]]) { covered = YES; break; }
        if (!covered) [out addObject:p];
    }
    return out;
}
- (unsigned long long)_bytesOfPaths:(NSArray<NSString *> *)paths {
    NSFileManager *fm = NSFileManager.defaultManager;
    unsigned long long total = 0;
    for (NSString *path in paths) {
        NSDictionary *attrs = [fm attributesOfItemAtPath:path error:NULL];
        if ([attrs.fileType isEqual:NSFileTypeRegular]) { total += attrs.fileSize; continue; }
        NSDirectoryEnumerator *en = [fm enumeratorAtPath:path];
        for (NSString *rel in en) {
            NSDictionary *a = [fm attributesOfItemAtPath:[path stringByAppendingPathComponent:rel] error:NULL];
            if ([a.fileType isEqual:NSFileTypeRegular]) total += a.fileSize;
        }
    }
    return total;
}

- (void)_scanThemes {
    if (_scanning) { _rescanPending = YES; return; } // 扫描中进页也要补扫，旧版直接返回看旧列表
    if (_busyTheme || _clearing) return;
    _scanning = YES;
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
    NSString *directory = LCUCThemeDirectory();
    NSString *saved = [UD() stringForKey:kLCUCThemeFolder];
    NSString *selected = [UD() stringForKey:kLCUCSelectedThemeId];
    BOOL usingTheme = [UD() integerForKey:@"LCUC.floatStyle"] == 8 &&
        [[UD() stringForKey:kLCUCStyle8Mode] isEqual:@"theme"];
    NSArray *protected = [self _protectedDirectoriesForStore:store];
    // 不清空现有列表：扫描全程旧行可点（下载/单选/哆啦A梦/存储），完成再换新结果
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        NSArray *local = [store downloadedThemesInDirectory:directory];
        NSDictionary *preferred = [LCUCThemeCacheStore preferredEntry:saved inThemes:local];
        NSMutableArray *entries = [local mutableCopy];
        AnimInvalidateDownloadedCache(); // 强制重扫磁盘，不吃 3 秒旧缓存漏掉刚下载的
        [entries addObjectsFromArray:AnimDownloadedItems()];
        // 自定义图片下载也算已下载：缓存文件在就列入「自定义」分类，下载完自动出现
        NSString *customPath = LCUCCustomAvatarPath(LCUCDocuments());
        NSDictionary *customAttrs = customPath ? [NSFileManager.defaultManager
            attributesOfItemAtPath:customPath error:NULL] : nil;
        if ([customAttrs[NSFileSize] unsignedLongLongValue] > 0)
            [entries addObject:@{@"custom":@YES, @"name":LCUC_L(@"自定义图片"),
                                 @"path":customPath, @"source":LCUC_L(@"自定义")}];
        LCUCThemeCacheStore *downloads = LCUCNewThemeStore(store.animCacheRootDir);
        LCUCThemeSnapshot *current = nil;
        NSString *currentFolder = nil;
        if (usingTheme) {
            if (preferred && [[preferred[@"snapshot"] themeId] isEqual:selected]) {
                current = preferred[@"snapshot"];
                currentFolder = preferred[@"folder"];
            } else if (!saved.length && ![UD() stringForKey:@"LCUC.theme.selectedFolder"].length) {
                current = [downloads loadInstalledSnapshotForThemeId:selected error:NULL];
            }
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            self->_scanning = NO;
            if (self->_rescanPending) {
                self->_rescanPending = NO;
                [self _scanThemes];
                return;
            }
            if (store != LCUCSharedThemeStore() || ![directory isEqual:LCUCThemeDirectory()] ||
                ![(saved ?: @"") isEqual:([UD() stringForKey:kLCUCThemeFolder] ?: @"")] ||
                ![(selected ?: @"") isEqual:([UD() stringForKey:kLCUCSelectedThemeId] ?: @"")] ||
                usingTheme != ([UD() integerForKey:@"LCUC.floatStyle"] == 8 && [[UD() stringForKey:kLCUCStyle8Mode] isEqual:@"theme"])) {
                [self _scanThemes];
                return;
            }
            self->_entries = entries;
            self->_downloads = downloads;
            self->_currentSnapshot = current;
            self->_currentFolder = currentFolder;
            self->_lastScanAt = NSDate.date;
            gLCUCCachedThemeEntries = entries;
            gLCUCCachedThemeScanAt = self->_lastScanAt;
            // 缓存大小遍历最慢（180MB 主题几百文件）：列表先出，大小后台算完再刷存储行
            dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
                // 大小与清理同一口径：全部已下载，不只主题缓存
                unsigned long long bytes = [self _bytesOfPaths:
                    [self _downloadedPathsForCleanup:store entries:entries]];
                dispatch_async(dispatch_get_main_queue(), ^{
                    self->_cacheBytes = bytes;
                    gLCUCCachedThemeBytes = bytes;
                    if (self.viewIfLoaded.window) [self _reloadTableSoon];
                });
            });
            NSDictionary *previous = store.localEntry;
            // 扫描没找到已选主题（目录暂时不可达/异根）不清空当前主题，
            // 旧版 localEntry=nil 让正在用的宠物当场回退默认
            BOOL changed = preferred &&
                (![previous[@"folder"] ?: @"" isEqual:preferred[@"folder"] ?: @""] ||
                 ![previous[@"manifest"] ?: NSData.data isEqual:preferred[@"manifest"] ?: NSData.data]);
            if (changed) store.localEntry = preferred;
            if (changed && usingTheme) [self _notifyThemeChange];
            [self _reloadTableSoon];
        });
    });
}

- (NSString *)_themeIdForEntry:(NSDictionary *)entry {
    return entry[@"id"] ?: [entry[@"snapshot"] themeId];
}

- (BOOL)_isCurrentEntry:(NSDictionary *)entry {
    // 对勾只认已存选择，不依赖扫描快照（扫描未完成/异根复制后 folder 路径不同都会时有时无）
    if ([UD() integerForKey:@"LCUC.floatStyle"] != 8) return NO;
    if (![[UD() stringForKey:kLCUCStyle8Mode] isEqual:@"theme"]) return NO;
    if (![[self _themeIdForEntry:entry] isEqual:[UD() stringForKey:kLCUCSelectedThemeId]]) return NO; // 直读已存 id，不走书签解析链（每 cell 解析=掉帧）
    NSString *saved = [UD() stringForKey:kLCUCThemeFolder] ?: @"";
    NSString *folder = entry[@"folder"] ?: @"";
    return [folder isEqual:saved];
}

// 已下载：一张卡片（像「宠物」「存储」），卡内分类行展开/收拢，展开的条目就在同一卡里
- (NSArray<NSDictionary *> *)_entriesOfKind:(LCUCPetKind)kind {
    NSMutableArray *out = [NSMutableArray array];
    for (NSDictionary *entry in _entries)
        if (LCUCDownloadedPetKind(entry) == kind) [out addObject:entry];
    return out;
}
- (NSArray<NSNumber *> *)_sectionKinds { // 0 当前 1 宠物 2 已下载(单卡) 3 存储
    // 滚动时 height/cell 每行都问 kind，旧版每问全量扫 entries=快速滑动掉帧；缓存到 entries 变化
    static NSArray *_kindsEntries; // 仅主线程
    if (_cachedKinds && _kindsEntries == _entries) return _cachedKinds;
    _kindsEntries = _entries; _cachedRows = nil;
    NSMutableArray *kinds = [NSMutableArray arrayWithObjects:@0, @1, nil];
    if (_entries.count) [kinds addObject:@2];
    [kinds addObject:@3];
    return _cachedKinds = [kinds copy];
}
- (NSInteger)_kindForSection:(NSInteger)section {
    NSArray *kinds = [self _sectionKinds];
    return section < (NSInteger)kinds.count ? [kinds[section] integerValue] : 3;
}
// 已下载卡行模型：{cat:分类} 分类行 / {cat:分类, entry:条目} 条目行
- (NSArray<NSDictionary *> *)_downloadedRows {
    if (_cachedRows) return _cachedRows;
    NSMutableArray *rows = [NSMutableArray array];
    for (NSNumber *category in @[@(LCUCPetCodex), @(LCUCPetClawd), @(LCUCPetWhaleAnimation), @(LCUCPetHashAnimation), @(LCUCPetMuseAnimation), @(LCUCPetCustom)]) {
        LCUCPetKind k = category.integerValue;
        NSArray *list = [self _entriesOfKind:k];
        if (!list.count) continue;
        [rows addObject:@{@"cat":@(k)}];
        if ([_expandedKinds containsObject:@(k)])
            for (NSDictionary *e in list) [rows addObject:@{@"cat":@(k), @"entry":e}];
    }
    return _cachedRows = [rows copy];
}
- (NSDictionary *)_entryForIndexPath:(NSIndexPath *)ip {
    if ([self _kindForSection:ip.section] != 2) return nil;
    NSArray *rows = [self _downloadedRows];
    return ip.row < (NSInteger)rows.count ? rows[ip.row][@"entry"] : nil;
}

- (NSInteger)numberOfSectionsInTableView:(UITableView *)tableView {
    return [self _sectionKinds].count;
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
    NSInteger kind = [self _kindForSection:section];
    if (kind == 0) return 1;
    if (kind == 1) return 3;
    if (kind == 3) return 3; // 指定下载文件夹 / 恢复默认 / 清理缓存
    return [self _downloadedRows].count; // 分类行常驻卡内，展开才多出条目行
}

- (void)_updateCategoryCell:(UITableViewCell *)cell count:(NSUInteger)count expanded:(BOOL)expanded {
    UIListContentConfiguration *content = (UIListContentConfiguration *)cell.contentConfiguration;
    content.secondaryText = [NSString stringWithFormat:LCUC_L(@"已下载 %lu 个 · %@"),
        (unsigned long)count, expanded ? LCUC_L(@"点按收拢") : LCUC_L(@"点按展开")];
    cell.contentConfiguration = content;

    static UIImage *chevDown, *chevRight;
    if (!chevDown) {
        UIImageSymbolConfiguration *cfg = [UIImageSymbolConfiguration configurationWithPointSize:12 weight:UIImageSymbolWeightMedium];
        chevDown = [[UIImage systemImageNamed:@"chevron.down" withConfiguration:cfg]
            imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate];
        chevRight = [[UIImage systemImageNamed:@"chevron.right" withConfiguration:cfg]
            imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate];
    }
    UIImage *image = expanded ? chevDown : chevRight;
    if ([cell.accessoryView isKindOfClass:UIImageView.class]) {
        ((UIImageView *)cell.accessoryView).image = image;
    } else {
        UIImageView *chevron = [[UIImageView alloc] initWithImage:image];
        chevron.tintColor = UIColor.tertiaryLabelColor;
        chevron.contentMode = UIViewContentModeCenter;
        cell.accessoryView = chevron;
    }
}

- (void)_toggleCategory:(NSInteger)kind {
    // 只插入/删除条目行，分类标题行原地不动、内容往下丝滑展开；
    // 旧版 reloadSections 整段交叉淡化，标题闪动。
    NSUInteger section = [[self _sectionKinds] indexOfObject:@2];
    if (section == NSNotFound) { [self.tableView reloadData]; return; }
    NSArray *rows = [self _downloadedRows];
    NSInteger catRow = NSNotFound;
    for (NSInteger i = 0; i < (NSInteger)rows.count; i++)
        if (!rows[i][@"entry"] && [rows[i][@"cat"] integerValue] == kind) { catRow = i; break; }
    if (catRow == NSNotFound) { [self.tableView reloadData]; return; }
    NSIndexPath *headerPath = [NSIndexPath indexPathForRow:catRow inSection:section];
    UITableViewCell *header = [self.tableView cellForRowAtIndexPath:headerPath];
    BOOL expanding = ![_expandedKinds containsObject:@(kind)];
    NSUInteger count = [self _entriesOfKind:kind].count;
    NSMutableArray *paths = [NSMutableArray array];
    for (NSUInteger i = 0; i < count; i++)
        [paths addObject:[NSIndexPath indexPathForRow:catRow + 1 + i inSection:section]];
    if (expanding) [_expandedKinds addObject:@(kind)];
    else [_expandedKinds removeObject:@(kind)];
    _cachedRows = nil;
    if (header) {
        [UIView performWithoutAnimation:^{
            [self _updateCategoryCell:header count:count expanded:expanding];
        }];
    }
    [self.tableView performBatchUpdates:^{
        if (expanding) [self.tableView insertRowsAtIndexPaths:paths
                                              withRowAnimation:UITableViewRowAnimationTop];
        else [self.tableView deleteRowsAtIndexPaths:paths
                                    withRowAnimation:UITableViewRowAnimationTop];
    } completion:nil];
}
- (UIView *)tableView:(UITableView *)tableView viewForHeaderInSection:(NSInteger)section {
    NSInteger kind = [self _kindForSection:section];
    NSArray *titles = @[LCUC_L(@"当前宠物"), LCUC_L(@"宠物"), LCUC_L(@"已下载"), LCUC_L(@"存储")];
    NSArray *descs = @[LCUC_L(@"桌面上正在显示的形象。"), LCUC_L(@"下载新形象，或用内置/自定义。"),
                       LCUC_L(@"点分类展开，点选启用，左滑或长按删除。"),
                       LCUC_L(@"下载存到这里设置的文件夹。")];
    if (!_headerCache) _headerCache = [NSMutableDictionary dictionary];
    kind = MAX(0, MIN(3, kind));
    UIView *h = _headerCache[@(kind)];
    if (!h) { h = LCUCSectionHeader(titles[kind], descs[kind], section == 0); _headerCache[@(kind)] = h; }
    return h;
}
- (CGFloat)tableView:(UITableView *)tableView heightForHeaderInSection:(NSInteger)section {
    return LCUCSectionHeaderHeight(section == 0);
}
- (CGFloat)tableView:(UITableView *)tableView heightForFooterInSection:(NSInteger)section { return 2; }
- (UIView *)tableView:(UITableView *)tableView viewForFooterInSection:(NSInteger)section {
    return [UIView new];
}
- (CGFloat)tableView:(UITableView *)tableView heightForRowAtIndexPath:(NSIndexPath *)ip {
    return [self _kindForSection:ip.section] == 0 ? LCUCRowHeightPetCurrent : LCUCRowHeightPet;
}

- (void)_configureCell:(UITableViewCell *)cell snapshot:(LCUCThemeSnapshot *)snapshot
                folder:(NSString *)folder codex:(BOOL)codex current:(BOOL)current {
    UIListContentConfiguration *content = UIListContentConfiguration.subtitleCellConfiguration;
    content.text = snapshot.displayName;
    NSString *source = codex ? @"Codex Pets" : LCUC_L(@"Clawd 主题");
    content.secondaryText = [NSString stringWithFormat:current ? LCUC_L(@"%@ · 使用中 · v%@") : LCUC_L(@"%@ · 已下载 · v%@"),
                             source, snapshot.version];
    content.textProperties.font = LCUCFontPetTitle();
    content.textProperties.color = LCUCColorRowTitle();
    content.secondaryTextProperties.font = LCUCFontPetDetail();
    content.secondaryTextProperties.color = LCUCColorRowDetail();
    content.textProperties.numberOfLines = 1;
    content.secondaryTextProperties.numberOfLines = 1;
    LCUCApplyPetRowLayout(content, current);
    CGFloat side = current ? LCUCPreviewSidePetCurrent : LCUCPreviewSidePet;
    NSString *previewKey = [NSString stringWithFormat:@"%@|%@|%@", folder ?: @"", snapshot.themeId, snapshot.version];
    UIImage *cachedPreview = _previewCache[previewKey];
    content.image = cachedPreview ?: [UIImage systemImageNamed:@"pawprint.fill" withConfiguration:[UIImageSymbolConfiguration configurationWithPointSize:(current?26:20) weight:UIImageSymbolWeightLight]];
    content.imageProperties.reservedLayoutSize = CGSizeMake(side, side);
    content.imageProperties.maximumSize = CGSizeMake(side, side);
    content.imageProperties.cornerRadius = 8;
    cell.contentConfiguration = content;
    if (cachedPreview || [gLCUCPreviewLoading containsObject:previewKey]) return;
    [gLCUCPreviewLoading addObject:previewKey];
    LCUCThemeCacheStore *store = folder ? LCUCSharedThemeStore() : _downloads;
    objc_setAssociatedObject(cell, @"lcucPreviewKey", previewKey, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    __weak UITableViewCell *target = cell;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        CGImageRef frame = [store copyPreviewForSnapshot:snapshot folder:folder];
        if (!frame) { dispatch_async(dispatch_get_main_queue(), ^{
            [gLCUCPreviewLoading removeObject:previewKey]; }); return; }
        UIImage *preview = [UIImage imageWithCGImage:frame];
        CGImageRelease(frame);
        dispatch_async(dispatch_get_main_queue(), ^{
            [gLCUCPreviewLoading removeObject:previewKey];
            if (self->_previewCache.count > 120) { NSArray *ks=[self->_previewCache.allKeys subarrayWithRange:NSMakeRange(0,60)]; [self->_previewCache removeObjectsForKeys:ks]; }
            self->_previewCache[previewKey] = preview;
            // 同 key 的所有可见 cell 一起更新（当前行+已下载行+分类封面），不只首个
            for (UITableViewCell *vis in self.tableView.visibleCells) {
                if (![objc_getAssociatedObject(vis, @"lcucPreviewKey") isEqual:previewKey]) continue;
                UIListContentConfiguration *c2 = (UIListContentConfiguration *)vis.contentConfiguration;
                if ([c2 isKindOfClass:UIListContentConfiguration.class]) {
                    c2.image = preview;
                    vis.contentConfiguration = c2;
                }
            }
        });
    });
}

// 全页统一行排版：48 预览 + 15 标题 + 12 副标题，下载/已下载/内置/存储一致
- (void)_row:(UITableViewCell *)cell title:(NSString *)title secondary:(NSString *)secondary
       image:(UIImage *)image symbol:(NSString *)symbol {
    UIListContentConfiguration *content = UIListContentConfiguration.subtitleCellConfiguration;
    content.text = title;
    content.secondaryText = secondary;
    content.textProperties.font = LCUCFontPetTitle();
    content.textProperties.color = LCUCColorRowTitle();
    content.secondaryTextProperties.font = LCUCFontPetDetail();
    content.secondaryTextProperties.color = LCUCColorRowDetail();
    content.textProperties.numberOfLines = 1;
    content.secondaryTextProperties.numberOfLines = 1;
    LCUCApplyPetRowLayout(content, NO);
    // LC 原生审美：小圆图标——28pt 浅蓝圆底 + 15pt 细符号居中，细字配小圆
    if (image) {
        content.image = image;
        content.imageProperties.reservedLayoutSize = CGSizeMake(LCUCPreviewSidePet, LCUCPreviewSidePet);
        content.imageProperties.maximumSize = CGSizeMake(LCUCPreviewSidePet, LCUCPreviewSidePet);
    } else {
        static NSMutableDictionary *iconCache;
        if (!iconCache) iconCache = [NSMutableDictionary dictionary];
        NSString *name = symbol ?: @"pawprint.fill";
        UIImage *icon = iconCache[name];
        if (!icon) {
            UIImage *sym = [UIImage systemImageNamed:name
                withConfiguration:[UIImageSymbolConfiguration configurationWithPointSize:15 weight:UIImageSymbolWeightRegular]];
            sym = [sym imageWithTintColor:[UIColor.systemBlueColor colorWithAlphaComponent:0.9]
                            renderingMode:UIImageRenderingModeAlwaysOriginal];
            UIGraphicsImageRenderer *r = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(28,28)];
            icon = [r imageWithActions:^(UIGraphicsImageRendererContext *ctx){
                [[UIColor.systemBlueColor colorWithAlphaComponent:0.12] setFill];
                [[UIBezierPath bezierPathWithOvalInRect:CGRectMake(0,0,28,28)] fill];
                CGSize sz = sym.size;
                [sym drawInRect:CGRectMake((28-sz.width)/2,(28-sz.height)/2,sz.width,sz.height)];
            }];
            if (icon) iconCache[name] = icon;
        }
        content.image = icon;
        content.imageProperties.reservedLayoutSize = CGSizeMake(LCUCPreviewSidePet, LCUCPreviewSidePet);
        content.imageProperties.maximumSize = CGSizeMake(28, 28);
    }
    content.imageProperties.cornerRadius = 8;
    cell.contentConfiguration = content;
}
- (void)_loadPreviewForCell:(UITableViewCell *)cell key:(NSString *)key
                    loader:(UIImage * (^)(void))loader {
    objc_setAssociatedObject(cell, @"lcucPreviewKey", key, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if (_previewCache[key] || [gLCUCPreviewLoading containsObject:key]) return;
    [gLCUCPreviewLoading addObject:key];
    __weak UITableViewCell *target = cell;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        UIImage *img = loader();
        dispatch_async(dispatch_get_main_queue(), ^{
            [gLCUCPreviewLoading removeObject:key];
            if (!img) return;
            if (self->_previewCache.count > 120) { NSArray *ks=[self->_previewCache.allKeys subarrayWithRange:NSMakeRange(0,60)]; [self->_previewCache removeObjectsForKeys:ks]; }
            self->_previewCache[key] = img;
            for (UITableViewCell *vis in self.tableView.visibleCells) {
                if (![objc_getAssociatedObject(vis, @"lcucPreviewKey") isEqual:key]) continue;
                UIListContentConfiguration *content = (UIListContentConfiguration *)vis.contentConfiguration;
                if ([content isKindOfClass:UIListContentConfiguration.class]) {
                    content.image = img;
                    vis.contentConfiguration = content;
                }
            }
        });
    });
}
- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)ip {
    UITableViewCell *cell = [tableView dequeueReusableCellWithIdentifier:@"pet" forIndexPath:ip];
    cell.backgroundColor = LCUCCardBackground(); // 卡片色与系统设置一致，不吃 sheet 抬升色
    cell.accessoryType = UITableViewCellAccessoryNone;
    cell.accessoryView = nil; // 分类行箭头残留会盖掉对勾（时有时无真因），每行先清干净
    objc_setAssociatedObject(cell, @"lcucPreviewKey", nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC); // 复用先清预览键防串图
    cell.indentationLevel = 0; cell.indentationWidth = 16;
    cell.selectionStyle = UITableViewCellSelectionStyleDefault;
    NSInteger style = [UD() objectForKey:@"LCUC.floatStyle"] ? [UD() integerForKey:@"LCUC.floatStyle"] : 9;
    NSInteger kind = [self _kindForSection:ip.section];
    if (kind == 0) {
        if (_currentSnapshot) {
            [self _configureCell:cell snapshot:_currentSnapshot folder:_currentFolder codex:[LCUCSharedThemeStore().localEntry[@"codex"] boolValue] current:YES];
            cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
        } else if (style == 6) {
            // 单选动画当前生效：显示已下载动画首帧，不再只有爪印
            NSString *sel = [UD() stringForKey:@"LCUC.animSelected"];
            NSArray *parts = [sel componentsSeparatedByString:@":"];
            NSInteger proj = parts.count == 2 ? AnimProjectFromKey(parts[0]) : 0;
            NSString *aid = parts.count == 2 ? parts[1] : @"";
            NSString *path = nil;
            for (NSDictionary *it in _entries) // 只读已扫描缓存，cell 渲染不扫盘
                if (it[@"anim"] && [it[@"project"] integerValue] == proj && [it[@"id"] isEqual:aid]) path = it[@"path"];
            NSString *key = [@"anim|" stringByAppendingString:sel];
            NSString *knownTitle = AnimKnownTitle(proj, aid);
            [self _row:cell title:![knownTitle isEqual:aid] ? knownTitle
                    : (AnimSelectedTitle().length ? LCUC_L(AnimSelectedTitle()) : knownTitle)
             secondary:[NSString stringWithFormat:LCUC_L(@"%@ · 使用中"), AnimProjectSourceName(proj)]
                 image:_previewCache[key] symbol:@"pawprint.fill"];
            // 当前行预览放大到 72，与主题当前行一致
            UIListContentConfiguration *content = (UIListContentConfiguration *)cell.contentConfiguration;
            content.imageProperties.reservedLayoutSize = CGSizeMake(LCUCPreviewSidePetCurrent, LCUCPreviewSidePetCurrent);
            content.imageProperties.maximumSize = CGSizeMake(LCUCPreviewSidePetCurrent, LCUCPreviewSidePetCurrent);
            content.textProperties.font = LCUCFontPetTitle();
    content.textProperties.color = LCUCColorRowTitle();
            cell.contentConfiguration = content;
            if (path) [self _loadPreviewForCell:cell key:key loader:^{ return AnimPreviewImage(path); }];
            cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator; // 单选动画也可点进授权页
        } else {
            NSString *title = style == 5 ? LCUC_L(@"自定义图片") : (style == 8 ? LCUC_L(@"未选择主题") : LCUC_L(@"哆啦A梦"));
            UIImage *img = style == 9 || style < 5 || style == 7 ? DoraemonFrames().firstObject : nil;
            if (style == 5) img = FloatCustomImage();
            [self _row:cell title:title
             secondary:style == 8 ? LCUC_L(@"点下方已下载宠物启用") : (style == 5 ? LCUC_L(@"自定义 · 使用中") : LCUC_L(@"内置 · 使用中"))
                 image:img symbol:style == 5 ? @"photo" : @"pawprint.fill"];
            UIListContentConfiguration *content = (UIListContentConfiguration *)cell.contentConfiguration;
            content.imageProperties.reservedLayoutSize = CGSizeMake(LCUCPreviewSidePetCurrent, LCUCPreviewSidePetCurrent);
            content.imageProperties.maximumSize = CGSizeMake(LCUCPreviewSidePetCurrent, LCUCPreviewSidePetCurrent);
            content.textProperties.font = LCUCFontPetTitle();
    content.textProperties.color = LCUCColorRowTitle();
            cell.contentConfiguration = content;
            cell.selectionStyle = UITableViewCellSelectionStyleNone;
        }
    } else if (kind == 1) {
        if (ip.row == 0) {
            [self _row:cell title:LCUC_L(@"下载主题") secondary:LCUC_L(@"Codex Pets / 鲸鱼娘 / 哈希仙人 / Clawd 官方 / Muse")
                 image:nil symbol:@"arrow.down.circle"];
            cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
        } else if (ip.row < 3) {
            BOOL custom = ip.row == 2;
            [self _row:cell title:custom ? LCUC_L(@"自定义图片") : LCUC_L(@"哆啦A梦")
             secondary:custom ? ([UD() stringForKey:@"LCUC.floatCustomURL"].length ? LCUC_L(@"已设置") : LCUC_L(@"未设置")) : LCUC_L(@"内置")
                 image:custom ? FloatCustomImage() : DoraemonFrames().firstObject
                symbol:custom ? @"photo" : @"pawprint.fill"];
            if (style == (custom ? 5 : 9) || (!custom && (style < 5 || style == 7)))
                cell.accessoryType = UITableViewCellAccessoryCheckmark;
            else cell.accessoryType = custom ? UITableViewCellAccessoryDisclosureIndicator : UITableViewCellAccessoryNone;
        }
    } else if (kind == 2) {
        NSArray *rows = [self _downloadedRows];
        NSDictionary *row = ip.row < (NSInteger)rows.count ? rows[ip.row] : nil;
        if (!row[@"entry"]) { // 分类行：图标+名称+个数+展开箭头，和宠物/存储卡内行同款
            NSInteger cat = MAX(0, MIN(LCUCPetCustom, [row[@"cat"] integerValue]));
            NSArray *names = @[@"Codex Pets", LCUC_L(@"鲸鱼娘"), LCUC_L(@"哈希仙人"), LCUC_L(@"Clawd 主题"), LCUC_L(@"Muse动画"), LCUC_L(@"自定义")];
            NSArray *symbols = @[@"pawprint.fill", @"fish.fill", @"wand.and.stars", @"square.stack.3d.up.fill", @"sparkles", @"photo"];
            BOOL expanded = [_expandedKinds containsObject:@(cat)];
            // 分类封面=该分组第一张已下载的预览，不用丑系统图标
            NSArray *entries = [self _entriesOfKind:cat];
            NSDictionary *first = entries.firstObject;
            UIImage *cover = nil; NSString *coverKey = nil; NSString *coverPath = nil;
            if (first[@"anim"]) {
                coverKey = [NSString stringWithFormat:@"anim|%@:%@",
                    AnimProjectKey([first[@"project"] integerValue]), first[@"id"]];
                coverPath = first[@"path"]; cover = _previewCache[coverKey];
            } else if (first[@"custom"]) {
                cover = FloatCustomImage();
            } else if (first[@"snapshot"]) {
                coverKey = [NSString stringWithFormat:@"%@|%@|%@",
                    first[@"folder"] ?: @"", [self _themeIdForEntry:first], ((LCUCThemeSnapshot *)first[@"snapshot"]).version ?: @""];
                cover = _previewCache[coverKey];
            }
            // 注明「xxx / 分组」：展开后一眼分清这是分组标题、下面是内容条目
            [self _row:cell title:[NSString stringWithFormat:LCUC_L(@"%@ / 分组"), names[cat]]
             secondary:nil image:cover symbol:symbols[cat]];
            [self _updateCategoryCell:cell count:entries.count expanded:expanded];
            if (!cover && coverPath)
                [self _loadPreviewForCell:cell key:coverKey loader:^{ return AnimPreviewImage(coverPath); }];
            else if (!cover && first[@"snapshot"] && coverKey && ![_previewCache objectForKey:coverKey]) {
                // Codex 封面走主题预览加载，加载完刷新本行
                LCUCThemeSnapshot *snap = first[@"snapshot"];
                NSString *folder = first[@"folder"];
                objc_setAssociatedObject(cell, @"lcucPreviewKey", coverKey, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
                if (![gLCUCPreviewLoading containsObject:coverKey]) {
                    [gLCUCPreviewLoading addObject:coverKey];
                    __weak typeof(self) weakSelf = self;
                    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
                        CGImageRef frame = [LCUCSharedThemeStore() copyPreviewForSnapshot:snap folder:folder];
                        UIImage *img = frame ? [UIImage imageWithCGImage:frame] : nil;
                        if (frame) CGImageRelease(frame);
                        dispatch_async(dispatch_get_main_queue(), ^{
                            [gLCUCPreviewLoading removeObject:coverKey];
                            if (!img) return;
                            __strong typeof(weakSelf) strongSelf = weakSelf;
                            if (!strongSelf) return;
                            strongSelf->_previewCache[coverKey] = img;
                            for (UITableViewCell *vis in strongSelf.tableView.visibleCells) {
                                if (![objc_getAssociatedObject(vis, @"lcucPreviewKey") isEqual:coverKey]) continue;
                                UIListContentConfiguration *c2 = (UIListContentConfiguration *)vis.contentConfiguration;
                                if ([c2 isKindOfClass:UIListContentConfiguration.class]) {
                                    c2.image = img; vis.contentConfiguration = c2;
                                }
                            }
                        });
                    });
                }
            }
        } else {
            cell.indentationLevel = 1; // 内容条目缩进，与「xxx / 分组」标题行分开
            NSDictionary *entry = row[@"entry"];
            if (entry[@"anim"]) {
                NSInteger proj = [entry[@"project"] integerValue];
                NSString *sel = [UD() stringForKey:@"LCUC.animSelected"];
                BOOL mine = style == 6 && [sel isEqual:[NSString stringWithFormat:@"%@:%@",
                    AnimProjectKey(proj), entry[@"id"]]];
                NSString *key = [NSString stringWithFormat:@"anim|%@:%@", AnimProjectKey(proj), entry[@"id"]];
                NSString *path = entry[@"path"];
                [self _row:cell title:entry[@"name"]
                 secondary:[NSString stringWithFormat:LCUC_L(@"%@ · 已下载"), entry[@"source"]]
                     image:_previewCache[key] symbol:@"pawprint.fill"];
                [self _loadPreviewForCell:cell key:key loader:^{ return AnimPreviewImage(path); }];
                if (mine) cell.accessoryType = UITableViewCellAccessoryCheckmark;
            } else if (entry[@"unsupported"]) {
                [self _row:cell title:entry[@"name"] secondary:LCUC_L(@"已下载 · 暂不可用，点选删除")
                     image:nil symbol:@"exclamationmark.triangle"];
                cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
            } else if (entry[@"snapshot"]) {
                [self _configureCell:cell snapshot:entry[@"snapshot"] folder:entry[@"folder"] codex:[entry[@"codex"] boolValue] current:NO];
                if ([_busyTheme isEqual:[self _themeIdForEntry:entry]]) {
                    UIActivityIndicatorView *indicator = [[UIActivityIndicatorView alloc]
                        initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleMedium];
                    [indicator startAnimating];
                    cell.accessoryView = indicator;
                } else if ([self _isCurrentEntry:entry]) cell.accessoryType = UITableViewCellAccessoryCheckmark;
            } else if (entry[@"custom"]) {
                [self _row:cell title:entry[@"name"] secondary:LCUC_L(@"自定义 · 已下载")
                     image:FloatCustomImage() symbol:@"photo"];
                if (style == 5) cell.accessoryType = UITableViewCellAccessoryCheckmark;
            } else {
                [self _row:cell title:entry[@"name"]
                 secondary:[NSString stringWithFormat:LCUC_L(@"已下载 · v%@"), entry[@"version"]]
                     image:nil symbol:@"pawprint.fill"];
            }
        }
    } else {
        NSArray *titles = @[LCUC_L(@"指定下载文件夹"), LCUC_L(@"恢复默认存储"), LCUC_L(@"清理已下载")];
        NSArray *symbols = @[@"folder", @"arrow.uturn.backward", @"trash"];
        NSString *secondary = nil;
        if (ip.row == 0) {
            NSString *folder = LCUCDownloadFolderPath();
            secondary = folder.length ? folder : LCUC_L(@"默认位置"); // 小字显示完整路径，不只文件夹名
            cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
        } else if (ip.row == 1) {
            BOOL custom = [UD() stringForKey:kLCUCThemeDirectory].length || [UD() stringForKey:kLCUCThemeCacheFolder].length;
            secondary = custom ? LCUC_L(@"改回默认位置") : LCUC_L(@"已是默认");
            if (!custom) cell.selectionStyle = UITableViewCellSelectionStyleNone;
        } else {
            secondary = _clearing ? LCUC_L(@"清理中…") : ((_cacheBytes || _entries.count) ?
                [NSString stringWithFormat:@"%.1f MB", _cacheBytes / 1048576.0] : LCUC_L(@"无"));
            if ((!_cacheBytes && !_entries.count) || _clearing)
                cell.selectionStyle = UITableViewCellSelectionStyleNone;
        }
        NSInteger srow = MAX(0, MIN(2, ip.row));
        [self _row:cell title:titles[srow] secondary:secondary image:nil symbol:symbols[srow]];
        if (ip.row == 0) { // 长路径中间省略，头尾都看得见
            UIListContentConfiguration *content = (UIListContentConfiguration *)cell.contentConfiguration;
            content.secondaryTextProperties.lineBreakMode = NSLineBreakByTruncatingMiddle;
            cell.contentConfiguration = content;
        }
        if (ip.row == 2 && (_cacheBytes || _entries.count)) {
            UIListContentConfiguration *content = (UIListContentConfiguration *)cell.contentConfiguration;
            content.textProperties.color = UIColor.systemRedColor;
            cell.contentConfiguration = content;
        }
    }
    return cell;
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)ip {
    [self _flushPendingReload]; // 点击先落 pending reload，行模型与数据源一致防越界崩
    [tableView deselectRowAtIndexPath:ip animated:YES];
    if (_clearing) return; // 扫描中绝不拦点击（旧版慢一拍主因）；仅启用主题时防重复
    NSInteger kind = [self _kindForSection:ip.section];
    if (kind == 0) {
        if (_currentSnapshot) [self _showAttribution];
        else if ([UD() integerForKey:@"LCUC.floatStyle"] == 6) [self _showAnimAttribution];
    } else if (kind == 1) {
        if (ip.row == 0) {
            if (!_catalogPage) {
                _catalogPage = [LCUCThemeDownloadVC new];
                __weak typeof(self) weakSelf = self;
                _catalogPage.statusChanged = ^(NSString *status, BOOL installed) {
                    __strong typeof(weakSelf) self = weakSelf;
                    if (!self) return;
                    self->_catalogStatus = status;
                    if (installed) {
                        if (self->_scanning) self->_rescanPending = YES;
                        else [self _scanThemes];
                    }
                    [self.tableView reloadData];
                };
            }
            _catalogPage.navigationItem.largeTitleDisplayMode=UINavigationItemLargeTitleDisplayModeNever;
            [self.navigationController pushViewController:_catalogPage animated:YES];
        } else if (ip.row < 3) {
            if (ip.row == 2) {
                if (self.editCustomImage) self.editCustomImage(self);
                return;
            }
            [UD() setInteger:9 forKey:@"LCUC.floatStyle"];
            _currentSnapshot = nil;
            _currentFolder = nil;
            [self _notifyThemeChange];
            [tableView reloadData];
        }
    } else if (kind == 2) {
        NSArray *rows = [self _downloadedRows];
        NSDictionary *row = ip.row < (NSInteger)rows.count ? rows[ip.row] : nil;
        if (!row[@"entry"]) { [self _toggleCategory:[row[@"cat"] integerValue]]; return; }
        {
            NSDictionary *entry = row[@"entry"];
            if (entry[@"custom"]) {
                [UD() setInteger:5 forKey:@"LCUC.floatStyle"];
                [UD() synchronize];
                _currentSnapshot = nil; _currentFolder = nil;
                [self _notifyThemeChange];
                [tableView reloadData];
                return;
            }
            if (entry[@"anim"]) {
                // 已下载动画点选直接启用（与主题行一致）；文件在默认目录时先复制到当前目录
                NSInteger proj = [entry[@"project"] integerValue];
                NSString *dst = AnimFilePath(proj, entry[@"id"]);
                if (dst && ![dst isEqual:entry[@"path"]] &&
                    ![NSFileManager.defaultManager fileExistsAtPath:dst]) {
                    NSError *copyErr = nil;
                    BOOL copied = [NSFileManager.defaultManager copyItemAtPath:entry[@"path"] toPath:dst error:&copyErr];
                    unsigned long long srcSize = [[NSFileManager.defaultManager attributesOfItemAtPath:entry[@"path"] error:NULL][NSFileSize] unsignedLongLongValue];
                    unsigned long long dstSize = [[NSFileManager.defaultManager attributesOfItemAtPath:dst error:NULL][NSFileSize] unsignedLongLongValue];
                    if (!copied || dstSize != srcSize) {
                        if (copied) [NSFileManager.defaultManager removeItemAtPath:dst error:NULL];
                        [self _showError:LCUC_L(@"启用失败") message:LCUC_L(@"复制到当前下载文件夹失败，请检查文件夹可写后重试。")];
                        return;
                    }
                }
                if (!dst || ![NSFileManager.defaultManager fileExistsAtPath:dst]) {
                    [self _showError:LCUC_L(@"启用失败") message:LCUC_L(@"已下载文件不存在，请重新下载。")];
                    return;
                }
                AnimTouch(proj, entry[@"id"]);
                [UD() setObject:[NSString stringWithFormat:@"%@:%@", AnimProjectKey(proj), entry[@"id"]]
                         forKey:@"LCUC.animSelected"];
                [UD() setObject:entry[@"name"] forKey:@"LCUC.animSelectedTitle"];
                [UD() setInteger:6 forKey:@"LCUC.floatStyle"];
                [UD() synchronize];
                _currentSnapshot = nil; _currentFolder = nil;
                [self _notifyThemeChange];
                [tableView reloadData];
                return;
            }
            if (_busyTheme) return;
            if (entry[@"unsupported"]) {
                [self _confirmDeleteEntry:entry completion:nil];
                return;
            }
            if (![self _isCurrentEntry:entry]) [self _selectEntry:entry];
        }
    } else if (ip.row == 0) {
        [self _pickDownloadFolder];
    } else if (ip.row == 1) {
        [self _confirmRestoreDefaultStorage];
    } else {
        if (_cacheBytes || _entries.count) [self _confirmClearCache];
    }
}

// 左滑 / 长按删除已下载（分类组内行）
- (void)_deleteThemeFolder:(NSDictionary *)entry completion:(void (^)(BOOL))done {
    NSString *folder = entry[@"folder"];
    NSString *directory = folder.stringByDeletingLastPathComponent;
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
    if (!LCUCThemeFolderInRoots(folder, LCUCThemeDirectory())) {
        if (done) done(NO);
        [self _scanThemes];
        return;
    }
    NSArray *protected = [self _protectedDirectoriesForStore:store];
    _clearing = YES;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        NSError *error = nil;
        BOOL ok = LCUCDeleteThemeFolder(store, directory, entry, protected, &error);
        dispatch_async(dispatch_get_main_queue(), ^{
            self->_clearing = NO;
            if (done) done(ok);
            if (ok) {
                if ([store.localEntry[@"folder"] isEqual:folder]) store.localEntry = nil;
                if (LCUCClearDeletedThemeSelection(UD(), folder)) {
                    self->_currentSnapshot = nil;
                    self->_currentFolder = nil;
                    [LCUCThemeRuntimeController.shared detachFromButton];
                    [self _notifyThemeChange];
                }
                [UD() synchronize];
                gLCUCCachedThemeEntries = nil;
                gLCUCCachedThemeScanAt = nil;
                [self->_previewCache removeAllObjects];
            } else {
                [self _showError:LCUC_L(@"未能删除主题") message:error.localizedDescription ?: LCUC_L(@"目录受保护或主题已变更，请刷新后重试。")];
            }
            [self _scanThemes];
        });
    });
}

- (void)_deleteMediaEntry:(NSDictionary *)entry {
    BOOL wasCurrentAnim = NO;
    NSMutableArray *paths = [NSMutableArray array];
    if (entry[@"custom"]) {
        if (entry[@"path"]) [paths addObject:entry[@"path"]];
        if ([UD() integerForKey:@"LCUC.floatStyle"] == 5) {
            [UD() setInteger:9 forKey:@"LCUC.floatStyle"];
            [UD() removeObjectForKey:@"LCUC.floatCustomURL"]; // 删当前清选择键
        }
    } else if (entry[@"anim"]) {
        NSInteger proj = [entry[@"project"] integerValue];
        NSString *sel = [UD() stringForKey:@"LCUC.animSelected"];
        wasCurrentAnim = [UD() integerForKey:@"LCUC.floatStyle"] == 6 &&
            [sel isEqual:[NSString stringWithFormat:@"%@:%@", AnimProjectKey(proj), entry[@"id"]]];
        if (entry[@"path"]) [paths addObject:entry[@"path"]];
        NSString *alt = AnimFilePath(proj, entry[@"id"]);
        if (alt && ![paths containsObject:alt]) [paths addObject:alt];
        NSMutableArray *lru = [AnimLRU(proj) mutableCopy];
        [lru removeObject:entry[@"id"]];
        [UD() setObject:lru forKey:[@"LCUC.animLRU." stringByAppendingString:AnimProjectKey(proj)]];
    }
    // 先本地移除立即刷新，再后台删文件
    NSMutableArray *kept = [_entries mutableCopy];
    [kept removeObject:entry];
    _entries = kept;
    gLCUCCachedThemeEntries = kept;
    if (wasCurrentAnim) {
        [UD() removeObjectForKey:@"LCUC.animSelected"];
        [UD() removeObjectForKey:@"LCUC.animSelectedTitle"];
        [UD() setInteger:9 forKey:@"LCUC.floatStyle"];
    }
    [UD() synchronize];
    AnimInvalidateFrames();
    [self _notifyThemeChange];
    [self.tableView reloadData];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        for (NSString *path in paths)
            [NSFileManager.defaultManager removeItemAtPath:path error:NULL];
        dispatch_async(dispatch_get_main_queue(), ^{ [self _scanThemes]; });
    });
}
- (UISwipeActionsConfiguration *)tableView:(UITableView *)tableView
    trailingSwipeActionsConfigurationForRowAtIndexPath:(NSIndexPath *)ip {
    NSDictionary *entry = [self _entryForIndexPath:ip];
    if (!entry) return nil;
    UIContextualAction *del = [UIContextualAction contextualActionWithStyle:UIContextualActionStyleDestructive
        title:LCUC_L(@"删除") handler:^(UIContextualAction *a, UIView *v, void (^done)(BOOL)) {
            [self _confirmDeleteEntry:entry completion:done];
        }];
    UISwipeActionsConfiguration *cfg = [UISwipeActionsConfiguration configurationWithActions:@[del]];
    cfg.performsFirstActionWithFullSwipe = NO;
    return cfg;
}
- (UIContextMenuConfiguration *)tableView:(UITableView *)tableView
    contextMenuConfigurationForRowAtIndexPath:(NSIndexPath *)ip point:(CGPoint)point {
    NSDictionary *entry = [self _entryForIndexPath:ip];
    if (!entry) return nil;
    return [UIContextMenuConfiguration configurationWithIdentifier:nil previewProvider:nil
        actionProvider:^UIMenu *(NSArray<UIMenuElement *> *suggested) {
            UIAction *del = [UIAction actionWithTitle:LCUC_L(@"删除已下载")
                image:[UIImage systemImageNamed:@"trash"] identifier:nil
                handler:^(__kindof UIAction *a) { [self _confirmDeleteEntry:entry completion:nil]; }];
            del.attributes = UIMenuElementAttributesDestructive;
            return [UIMenu menuWithTitle:entry[@"name"] ?: @"" children:@[del]];
        }];
}

- (void)_confirmDeleteEntry:(NSDictionary *)entry completion:(void (^)(BOOL))done {
    if (!entry || _clearing || _busyTheme) { if (done) done(NO); return; }
    NSString *folder = entry[@"folder"];
    NSString *message = folder.length ?
        [NSString stringWithFormat:LCUC_L(@"将删除文件夹「%@」及其全部内容，此操作无法撤销。"), folder.lastPathComponent] :
        entry[@"name"];
    UIAlertController *alert = [UIAlertController alertControllerWithTitle:LCUC_L(@"删除已下载")
        message:message preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:LCUC_L(@"取消") style:UIAlertActionStyleCancel
        handler:^(UIAlertAction *action) { if (done) done(NO); }]];
    [alert addAction:[UIAlertAction actionWithTitle:LCUC_L(@"删除") style:UIAlertActionStyleDestructive
        handler:^(UIAlertAction *action) {
            if (self->_clearing || self->_busyTheme || (!folder.length && ![self->_entries containsObject:entry])) {
                if (done) done(NO);
                return;
            }
            if (folder.length) [self _deleteThemeFolder:entry completion:done];
            else {
                if (done) done(YES);
                [self _deleteMediaEntry:entry];
            }
        }]];
    [self presentViewController:alert animated:YES completion:nil];
}

- (void)_pickDownloadFolder {
    _pickingFolder = 3;
    UIDocumentPickerViewController *picker = [[UIDocumentPickerViewController alloc]
        initForOpeningContentTypes:@[UTTypeFolder] asCopy:NO];
    picker.delegate = self;
    picker.allowsMultipleSelection = NO;
    [self presentViewController:picker animated:YES completion:nil];
}

- (void)_migrateDownloadsFrom:(NSString *)oldAnimRoot themeDir:(NSString *)oldThemeDir to:(NSString *)newFolder {
    // 已下载的单选动画与主题复制到新指定文件夹（不覆盖已有），之后从该文件夹使用
    if (!newFolder.length) return;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        NSFileManager *manager = NSFileManager.defaultManager;
        for (NSString *project in @[@"whale", @"hash", @"mutu"]) {
            NSString *src = [oldAnimRoot stringByAppendingPathComponent:project];
            NSString *dst = [newFolder stringByAppendingPathComponent:project];
            if (!src.length || [src isEqual:dst]) continue;
            [manager createDirectoryAtPath:dst withIntermediateDirectories:YES attributes:nil error:NULL];
            // 逐文件合并：目标已有空目录也迁，不覆盖已有文件
            for (NSString *file in [manager contentsOfDirectoryAtPath:src error:NULL]) {
                NSString *target = [dst stringByAppendingPathComponent:file];
                if (![manager fileExistsAtPath:target])
                    [manager copyItemAtPath:[src stringByAppendingPathComponent:file]
                                     toPath:target error:NULL];
            }
        }
        for (NSString *child in [manager contentsOfDirectoryAtPath:oldThemeDir error:NULL]) {
            NSString *src = [oldThemeDir stringByAppendingPathComponent:child];
            NSString *dst = [newFolder stringByAppendingPathComponent:child];
            BOOL isTheme = [manager fileExistsAtPath:[src stringByAppendingPathComponent:@"pet.json"]] ||
                           [manager fileExistsAtPath:[src stringByAppendingPathComponent:@"theme.json"]];
            if (isTheme && ![src isEqual:dst] && ![manager fileExistsAtPath:dst])
                [manager copyItemAtPath:src toPath:dst error:NULL];
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            AnimInvalidateFrames();
            [self _notifyThemeChange]; // 迁移完成后再通知刷新，宠物不空白
            [self _scanThemes];
        });
    });
}

- (void)_confirmRestoreDefaultStorage {
    BOOL custom = [UD() stringForKey:kLCUCThemeDirectory].length || [UD() stringForKey:kLCUCThemeCacheFolder].length;
    if (!custom) return;
    UIAlertController *alert = [UIAlertController alertControllerWithTitle:LCUC_L(@"恢复默认存储？")
        message:LCUC_L(@"已下载的动画与主题会先复制回默认位置再恢复，当前形象不受影响。指定文件夹里的原文件不会删除。")
        preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:LCUC_L(@"恢复默认") style:UIAlertActionStyleDefault
        handler:^(UIAlertAction *action) {
            NSString *custom = LCUCDownloadFolderPath();
            if (custom.length) {
                NSString *docs = LCUCDocuments();
                [self _migrateDownloadsFrom:custom themeDir:@"" to:LCUCAnimCacheRoot(docs)];
                [self _migrateDownloadsFrom:@"" themeDir:custom to:
                    [docs stringByAppendingPathComponent:LCUCDefaultPetsRelative()]];
            }
            [UD() removeObjectForKey:kLCUCThemeDirectory];
            [UD() removeObjectForKey:kLCUCThemeDirectoryBookmark];
            [UD() removeObjectForKey:kLCUCThemeCacheFolder];
            [UD() removeObjectForKey:kLCUCThemeCacheBookmark];
            [UD() synchronize];
            [self _notifyThemeChange];
            [self _scanThemes];
        }]];
    [alert addAction:[UIAlertAction actionWithTitle:LCUC_L(@"取消") style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:alert animated:YES completion:nil];
}

- (void)_notifyThemeChange {
    [NSNotificationCenter.defaultCenter postNotificationName:@"LCUCTriggerChanged" object:nil];
}

- (void)_selectEntry:(NSDictionary *)entry {
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
    NSString *directory = LCUCThemeDirectory();
    NSString *folder = entry[@"folder"];
    _busyTheme = [self _themeIdForEntry:entry];
    [self.tableView reloadData];
    if (folder) {
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
            NSDictionary *validated = [store prepareLocalEntry:entry inDirectory:directory];
            dispatch_async(dispatch_get_main_queue(), ^{
                if (!validated || store != LCUCSharedThemeStore() || ![directory isEqual:LCUCThemeDirectory()]) {
                    [self _finishSelectionWithError:LCUC_L(@"请检查清单和素材后重试。")];
                    return;
                }
                store.localEntry = validated;
                [self _enableSnapshot:validated[@"snapshot"] folder:validated[@"folder"]];
            });
        });
    } else {
        // Keep the current local selection intact if preparing another theme fails.
        LCUCThemeCacheStore *downloads = _downloads;
        [downloads bootstrapTheme:_busyTheme progress:nil completion:^(LCUCThemeSnapshot *snapshot, NSString *message) {
            if (!snapshot || message.length || store != LCUCSharedThemeStore() || ![directory isEqual:LCUCThemeDirectory()]) {
                [self _finishSelectionWithError:message ?: LCUC_L(@"请稍后重试。")];
                return;
            }
            store.localEntry = nil;
            [self _enableSnapshot:snapshot folder:nil];
        }];
    }
}

- (void)_enableSnapshot:(LCUCThemeSnapshot *)snapshot folder:(NSString *)folder {
    LCUCSaveThemeSelection(UD(), snapshot, folder);
    _currentSnapshot = snapshot;
    _currentFolder = folder;
    _busyTheme = nil;
    [self.tableView reloadData]; // 对勾立即出现，不等扫描完成
    [self _notifyThemeChange];
    [self _scanThemes];
}

- (void)_finishSelectionWithError:(NSString *)message {
    _busyTheme = nil;
    [self.tableView reloadData];
    [self _showError:LCUC_L(@"主题不可用") message:message];
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    NSInteger picking = _pickingFolder;
    _pickingFolder = 0;
    if (!picking) return;
    NSURL *url = urls.firstObject;
    NSString *oldAnimRoot = LCUCDownloadFolderPath() ?: LCUCAnimCacheRoot(LCUCDocuments());
    NSString *oldThemeDir = [LCUCSharedThemeStore() directoryPath:LCUCThemeDirectory()];
    BOOL ok = (picking == 3) ? LCUCSetDownloadFolderURL(url) : LCUCSetThemeFolderURL(url, picking == 2);
    if (!ok) {
        [self _showError:LCUC_L(@"文件夹不可用") message:LCUC_L(@"所选文件夹不可写，已保留当前存储位置。")];
        return;
    }
    [self _notifyThemeChange];
    [self _scanThemes];
    [self _migrateDownloadsFrom:oldAnimRoot themeDir:oldThemeDir to:LCUCDownloadFolderPath()];
}

- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)controller {
    _pickingFolder = 0;
}

// 五分组详细授权（中英双语，防侵权）：当前宠物授权页统一追加
- (NSString *)_attributionDetailForSource:(NSString *)source {
    if ([source isEqual:@"codex"]) return LCUC_L(@"\n\n【Codex Pets 授权】\n宠物来自 codex-pets.net 社区，版权归各宠物作者所有，本插件与作者不对素材主张任何权利。仅供个人非商业使用；转载、改编或再分发须经原作者许可并署名作者与来源 https://codex-pets.net 。素材按需下载、本地缓存播放，未打包进插件。与 OpenAI 无关联且未获其背书。如认为侵权，请通过插件仓库 Issues 联系，将及时下架。");
    if ([source isEqual:@"clawd"]) return LCUC_L(@"\n\n【Clawd 官方主题授权】\n主题来自 Clawd 官方主题目录（clawd-themes），版权归各主题作者所有，许可见上方主题附带 LICENSE。本插件仅按需下载、本地缓存播放，未打包素材，不对主题主张任何权利。非商业转载或改编须署名原作者、注明修改，并按主题许可相同方式共享；商业使用须另行取得权利人书面授权。如认为侵权，请通过插件仓库 Issues 联系，将及时下架。");
    if ([source isEqual:@"whale"]) return LCUC_L(@"\n\n【鲸鱼娘动画授权】\n素材来自 whale.clawdondesk.com，作者 ZipZipPipe、上善无形、鹿鹿，按 CC BY-NC-SA 4.0 许可：仅限非商业使用，转载或改编须署名作者、注明修改，并以相同许可发布改编内容。角色与素材权利归原作者所有，本插件按需下载、本地缓存播放，未打包素材，与 DeepSeek 无关联且未获其背书。如认为侵权，请通过插件仓库 Issues 联系，将及时下架。");
    if ([source isEqual:@"hash"]) return LCUC_L(@"\n\n【哈希仙人授权】\n动画来自 hash-sage-art.pages.dev/progress，作者鹿鹿，版权归作者所有。仅供个人非商业使用；转载、改编或再分发须经作者许可并署名鹿鹿与来源。本插件按需下载、本地缓存播放，未打包素材，不对动画主张任何权利。如认为侵权，请通过插件仓库 Issues 联系，将及时下架。");
    return LCUC_L(@"\n\n【Muse 授权】\n动画作者 MuTu（githubdulong），由 MuTu 利用 Muse app 制作，素材来自 github.com/githubdulong/mutu-pet-themes，按 CC BY-NC-SA 4.0 许可：仅限非商业使用，转载或改编须署名 MuTu、注明修改，并以相同许可发布改编内容。本插件按需下载、本地缓存播放，未打包素材。如认为侵权，请通过插件仓库 Issues 联系，将及时下架。");
}

- (void)_showAnimAttribution {
    NSString *sel = [UD() stringForKey:@"LCUC.animSelected"];
    NSArray *parts = [sel componentsSeparatedByString:@":"];
    NSInteger proj = parts.count == 2 ? AnimProjectFromKey(parts[0]) : 0;
    NSString *aid = parts.count == 2 ? parts[1] : @"";
    NSString *title = AnimKnownTitle(proj, aid);
    if ([title isEqual:aid] && AnimSelectedTitle().length) title = AnimSelectedTitle();
    NSString *credits;
    if (proj == 2) {
        credits = [NSString stringWithFormat:LCUC_L(@"%@\n\n作者：MuTu（githubdulong）\n制作：MuTu 利用 Muse app 制作\n许可：CC BY-NC-SA 4.0\n\nMuse 动画由 MuTu 利用 Muse app 制作，素材来自 https://github.com/githubdulong/mutu-pet-themes 。本插件按需下载并本地缓存播放，未打包素材。非商业转载或改编时请署名 MuTu，注明修改，并以相同许可发布改编内容。\nhttps://creativecommons.org/licenses/by-nc-sa/4.0/deed.zh-hans"), LCUC_L(title)];
    } else if (proj == 1) {
        credits = [NSString stringWithFormat:LCUC_L(@"%@\n\n作者：鹿鹿（rullerzhou-afk）\n许可：CC BY-NC-SA 4.0\n\n哈希仙人动画来自 https://hash-sage-art.pages.dev/progress ，作者鹿鹿。本插件按需下载并本地缓存播放，未打包素材。非商业转载或改编时请署名鹿鹿，注明修改，并以相同许可发布改编内容。\nhttps://creativecommons.org/licenses/by-nc-sa/4.0/deed.zh-hans"), LCUC_L(title)];
    } else {
        credits = [NSString stringWithFormat:LCUC_L(@"%@\n\n作者：ZipZipPipe、上善无形、鹿鹿\n许可：CC BY-NC-SA 4.0\n\n鲸鱼娘动画素材来自 https://whale.clawdondesk.com ，作者 ZipZipPipe、上善无形、鹿鹿，按 CC BY-NC-SA 4.0 许可（仅限非商业使用，相同方式共享）。本插件按需下载并本地缓存播放，未打包素材，与 DeepSeek 无关联且未获其背书。\nhttps://creativecommons.org/licenses/by-nc-sa/4.0/deed.zh-hans"), LCUC_L(title)];
    }
    credits = [credits stringByAppendingString:[self _attributionDetailForSource:proj == 2 ? @"muse" : (proj == 1 ? @"hash" : @"whale")]];
    UIViewController *page = [UIViewController new];
    page.title = LCUC_L(@"授权与署名");
    UITextView *body = [UITextView new];
    body.editable = NO;
    body.dataDetectorTypes = UIDataDetectorTypeLink;
    body.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
    body.adjustsFontForContentSizeCategory = YES;
    body.textContainerInset = UIEdgeInsetsMake(16, 16, 32, 16);
    body.text = credits;
    page.view = body;
    page.navigationItem.largeTitleDisplayMode=UINavigationItemLargeTitleDisplayModeNever;
    [self.navigationController pushViewController:page animated:YES];
}

- (void)_showAttribution {
    LCUCThemeSnapshot *snapshot = _currentSnapshot;
    if (!snapshot) return;
    NSMutableString *credits = [NSMutableString stringWithFormat:LCUC_L(@"%@ · v%@\n\n作者：%@\n许可：%@"), snapshot.displayName, snapshot.version,
        snapshot.author.length ? snapshot.author : LCUC_L(@"作者未署名"), snapshot.license.length ? snapshot.license : LCUC_L(@"许可信息随主题附带")];
    NSString *license = [LCUCSharedThemeStore() licenseTextForThemeId:snapshot.themeId version:snapshot.version];
    if (license.length) [credits appendFormat:@"\n\n%@", license];
    [credits appendString:[self _attributionDetailForSource:[LCUCSharedThemeStore().localEntry[@"codex"] boolValue] ? @"codex" : @"clawd"]];
    UIViewController *page = [UIViewController new];
    page.title = LCUC_L(@"授权与署名");
    UITextView *body = [UITextView new];
    body.editable = NO;
    body.dataDetectorTypes = UIDataDetectorTypeLink;
    body.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
    body.adjustsFontForContentSizeCategory = YES;
    body.textContainerInset = UIEdgeInsetsMake(16, 16, 32, 16);
    body.text = credits;
    page.view = body;
    page.navigationItem.largeTitleDisplayMode=UINavigationItemLargeTitleDisplayModeNever;
    [self.navigationController pushViewController:page animated:YES];
}

- (void)_confirmClearCache {
    if (_clearing) return;
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
    NSArray<NSDictionary *> *entries = _entries ?: @[];
    NSUInteger codex = [self _entriesOfKind:LCUCPetCodex].count;
    NSUInteger whale = [self _entriesOfKind:LCUCPetWhaleAnimation].count;
    NSUInteger hash = [self _entriesOfKind:LCUCPetHashAnimation].count;
    NSUInteger muse = [self _entriesOfKind:LCUCPetMuseAnimation].count;
    NSUInteger clawd = [self _entriesOfKind:LCUCPetClawd].count;
    NSUInteger custom = [self _entriesOfKind:LCUCPetCustom].count;
    // 二次确认：写清删什么、当前形象回哆啦A梦、指定文件夹本身和用户文件保留
    UIAlertController *alert = [UIAlertController alertControllerWithTitle:LCUC_L(@"清理全部已下载？")
        message:[NSString stringWithFormat:
            LCUC_L(@"将删除 Codex Pets %lu 个、Clawd 主题 %lu 个、鲸鱼娘 %lu 个、哈希仙人 %lu 个、Muse %lu 个、自定义 %lu 个及主题缓存，共约 %.1f MB。\n当前形象将恢复为哆啦A梦，清理后需重新下载。\n指定下载文件夹本身和里面的其他文件不会删除。"),
            (unsigned long)codex, (unsigned long)clawd, (unsigned long)whale, (unsigned long)hash, (unsigned long)muse,
            (unsigned long)custom, _cacheBytes / 1048576.0]
        preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:LCUC_L(@"全部清理") style:UIAlertActionStyleDestructive
        handler:^(UIAlertAction *action) {
        self->_clearing = YES;
        [self.tableView reloadData];
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
            NSFileManager *fm = NSFileManager.defaultManager;
            NSArray<NSString *> *paths = [self _downloadedPathsForCleanup:store entries:entries];
            NSMutableArray<NSString *> *failed = [NSMutableArray array];
            for (NSString *path in paths) {
                NSError *err = nil;
                if ([fm fileExistsAtPath:path] && ![fm removeItemAtPath:path error:&err])
                    [failed addObject:path.lastPathComponent];
            }
            // 空的插件目录一并收掉（指定文件夹本身不删）
            NSString *docs = LCUCDocuments();
            for (NSString *name in @[@"LCUCAnimCache", @"pets", LCUCDefaultPetsRelative(), @"LCUpdateChecker/cache"]) {
                NSString *dir = docs ? [docs stringByAppendingPathComponent:name] : nil;
                NSError *enumErr = nil;
                NSArray *children = dir ? [fm contentsOfDirectoryAtPath:dir error:&enumErr] : nil;
                if (children && !children.count) // 枚举失败绝不当空目录递归删
                    [fm removeItemAtPath:dir error:NULL];
            }
            // 删后复查：清单里还有残留就不许报清理干净
            NSArray<NSString *> *remain = [self _downloadedPathsForCleanup:store entries:@[]];
            dispatch_async(dispatch_get_main_queue(), ^{
                self->_clearing = NO;
                if (failed.count || remain.count) {
                    // 没清干净不假报、不清选择记录：重扫显示真实残留
                    [self _scanThemes];
                    [self.tableView reloadData];
                    [self _showError:LCUC_L(@"未能清理全部") message:[NSString stringWithFormat:
                        LCUC_L(@"还有 %lu 处没删掉（%@），请稍后重试。"),
                        (unsigned long)MAX(failed.count, remain.count),
                        failed.firstObject ?: remain.firstObject.lastPathComponent ?: @""]];
                    return;
                }
                // 记录清干净：选中/登记/标题/自定义地址全清，形象回哆啦A梦
                for (NSString *key in @[@"LCUC.animSelected", @"LCUC.animSelectedTitle",
                                        @"LCUC.animLRU.whale", @"LCUC.animLRU.hash", @"LCUC.animLRU.mutu",
                                        @"LCUC.animTitles", @"LCUC.animPosters",
                                        @"LCUC.floatCustomURL", kLCUCSelectedThemeId,
                                        kLCUCThemeFolder, @"LCUC.theme.selectedFolder",
                                        kLCUCStyle8Mode])
                    [UD() removeObjectForKey:key];
                [UD() setInteger:9 forKey:@"LCUC.floatStyle"];
                [UD() synchronize];
                store.localEntry = nil;
                [LCUCThemeRuntimeController.shared detachFromButton];
                AnimInvalidateFrames();
                [self->_previewCache removeAllObjects];
                [gLCUCPreviewLoading removeAllObjects];
                [self->_expandedKinds removeAllObjects];
                self->_entries = @[];
                self->_currentSnapshot = nil;
                self->_currentFolder = nil;
                self->_cacheBytes = 0;
                gLCUCCachedThemeEntries = @[];
                gLCUCCachedThemeBytes = 0;
                [self _notifyThemeChange];
                [self.tableView reloadData];
                [self _scanThemes];
                [self _showError:LCUC_L(@"已清理干净") message:LCUC_L(@"已下载内容已全部删除，当前形象已恢复为哆啦A梦。")];
            });
        });
    }]];
    [alert addAction:[UIAlertAction actionWithTitle:LCUC_L(@"取消") style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:alert animated:YES completion:nil];
}

- (void)_showError:(NSString *)title message:(NSString *)message {
    UIAlertController *alert = [UIAlertController alertControllerWithTitle:title message:message preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:LCUC_L(@"好") style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:alert animated:YES completion:nil];
}
@end
