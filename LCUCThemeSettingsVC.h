#pragma once
#import "LCUCThemeRuntime+Render.h"
#import "LCUCThemeDownloadVC.h"
#import "LCUCThemeDelete.h"

@interface LCUCThemeSettingsVC : UITableViewController <UIDocumentPickerDelegate>
@property (copy) void (^editCustomImage)(UIViewController *presenter);
@end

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
}

- (instancetype)init {
    return [super initWithStyle:UITableViewStyleInsetGrouped];
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.title = @"宠物形象";
    self.tableView.rowHeight = UITableViewAutomaticDimension;
    self.tableView.estimatedRowHeight = 72;
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(_refreshVisibleThemes)
                                              name:@"LCUCSharedSettingsChanged" object:nil];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(_refreshVisibleThemes)
                                              name:@"LCUCTriggerChanged" object:nil];
}

- (void)viewWillAppear:(BOOL)animated {
    [super viewWillAppear:animated];
    [self _scanThemes];
}

- (void)_refreshVisibleThemes {
    if (self.viewIfLoaded.window) [self _scanThemes];
}

- (NSArray<NSString *> *)_protectedDirectoriesForStore:(LCUCThemeCacheStore *)store {
    NSString *directory = [store directoryPath:LCUCThemeDirectory()];
    NSMutableArray *paths = [NSMutableArray array];
    if (directory) [paths addObject:directory];
    NSString *folder = [store directoryPath:store.localEntry[@"folder"]];
    if (folder) [paths addObject:folder];
    return paths;
}

- (void)_scanThemes {
    if (_scanning || _busyTheme || _clearing) return;
    _scanning = YES;
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
    NSString *directory = LCUCThemeDirectory();
    NSString *saved = [UD() stringForKey:kLCUCThemeFolder];
    NSString *selected = [UD() stringForKey:kLCUCSelectedThemeId];
    BOOL usingTheme = [UD() integerForKey:@"LCUC.floatStyle"] == 8 &&
        [[UD() stringForKey:kLCUCStyle8Mode] isEqual:@"theme"];
    NSArray *protected = [self _protectedDirectoriesForStore:store];
    [self.tableView reloadData];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        NSArray *local = [store scanThemeDirectory:directory];
        NSDictionary *preferred = [LCUCThemeCacheStore preferredEntry:saved inThemes:local];
        NSMutableArray *entries = [local mutableCopy];
        NSSet *valid = [NSSet setWithArray:[local valueForKey:@"folder"]];
        for (NSString *name in [store subdirectories:directory]) {
            NSString *folder = [directory stringByAppendingPathComponent:name];
            if ([valid containsObject:folder] || !LCUCThemeIsPermitted(name)) continue;
            NSString *path = [[store directoryPath:folder] stringByAppendingPathComponent:@"theme.json"];
            NSData *data = LCUCReadThemeFile(path, 1024 * 1024);
            if (!data) data = LCUCReadThemeFile([[store directoryPath:folder] stringByAppendingPathComponent:@"pet.json"], 65536);
            if (!data) continue;
            NSDictionary *manifest = [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL];
            if (![manifest isKindOfClass:NSDictionary.class]) continue;
            NSDictionary *names = manifest[@"name"];
            NSString *title = [names isKindOfClass:NSDictionary.class] ? names[@"zh"] ?: names[@"en"] : manifest[@"displayName"];
            [entries addObject:@{@"name":[title isKindOfClass:NSString.class] ? title : name, @"unsupported":@YES,
                                 @"folder":folder, @"manifest":data}];
        }
        BOOL hasWhale = NO;
        for (NSDictionary *entry in local) {
            if ([[entry[@"snapshot"] themeId] isEqual:kLCUCThemeIdWhale]) hasWhale = YES;
        }
        LCUCThemeCacheStore *downloads = LCUCNewThemeStore(store.animCacheRootDir);
        if (!hasWhale) {
            LCUCThemeApprovedSource source = {0};
            if (LCUCThemeGetApprovedSource(kLCUCThemeIdWhale, &source)) {
                NSMutableDictionary *entry = [@{@"id": source.themeId, @"name": @"鲸鱼娘", @"version": source.version} mutableCopy];
                LCUCThemeSnapshot *snapshot = [downloads loadInstalledSnapshotForThemeId:source.themeId error:NULL];
                if (snapshot) entry[@"snapshot"] = snapshot;
                [entries addObject:entry];
            }
        }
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
        unsigned long long bytes = [store downloadCacheBytesProtectingDirectories:protected];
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
            self->_cacheBytes = bytes;
            NSDictionary *previous = store.localEntry;
            BOOL changed = ![previous[@"folder"] ?: @"" isEqual:preferred[@"folder"] ?: @""] ||
                ![previous[@"manifest"] ?: NSData.data isEqual:preferred[@"manifest"] ?: NSData.data];
            if (changed) store.localEntry = preferred;
            if (changed && usingTheme) [self _notifyThemeChange];
            [self.tableView reloadData];
        });
    });
}

- (NSString *)_themeIdForEntry:(NSDictionary *)entry {
    return entry[@"id"] ?: [entry[@"snapshot"] themeId];
}

- (BOOL)_isCurrentEntry:(NSDictionary *)entry {
    if (!_currentSnapshot || [UD() integerForKey:@"LCUC.floatStyle"] != 8) return NO;
    return [[self _themeIdForEntry:entry] isEqual:LCUCSelectedPermittedThemeId()] &&
        [entry[@"folder"] ?: @"" isEqual:[UD() stringForKey:kLCUCThemeFolder] ?: @""];
}

- (NSInteger)numberOfSectionsInTableView:(UITableView *)tableView { return 3; }

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
    if (section == 0) return 1;
    if (section == 1) return 3 + _entries.count;
    return 3;
}

- (NSString *)tableView:(UITableView *)tableView titleForHeaderInSection:(NSInteger)section {
    return section == 0 ? nil : (section == 1 ? @"主题" : @"存储");
}

- (NSString *)tableView:(UITableView *)tableView titleForFooterInSection:(NSInteger)section {
    if (section == 1) return _scanning ? @"扫描中…" : @"下载完成后，点选可用的主题即可启用。";
    if (section == 2) return @"清理下载缓存，本地主题不受影响。";
    return nil;
}

- (void)_configureCell:(UITableViewCell *)cell snapshot:(LCUCThemeSnapshot *)snapshot
                folder:(NSString *)folder current:(BOOL)current {
    UIListContentConfiguration *content = UIListContentConfiguration.subtitleCellConfiguration;
    content.text = snapshot.displayName;
    content.secondaryText = current ? [NSString stringWithFormat:@"v%@ · 当前生效\n查看授权与署名", snapshot.version] :
                                      [NSString stringWithFormat:@"v%@", snapshot.version];
    content.textProperties.font = [UIFont preferredFontForTextStyle:current ? UIFontTextStyleTitle3 : UIFontTextStyleBody];
    content.textProperties.numberOfLines = 1;
    content.secondaryTextProperties.numberOfLines = current ? 2 : 1;
    CGFloat side = current ? 96 : 48;
    content.image = [UIImage systemImageNamed:@"pawprint.fill"];
    content.imageProperties.reservedLayoutSize = CGSizeMake(side, side);
    content.imageProperties.maximumSize = CGSizeMake(side, side);
    content.imageProperties.cornerRadius = 8;
    cell.contentConfiguration = content;
    LCUCThemeCacheStore *store = folder ? LCUCSharedThemeStore() : _downloads;
    __weak UITableViewCell *target = cell;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        CGImageRef frame = [store copyPreviewForSnapshot:snapshot folder:folder];
        if (!frame) return;
        UIImage *preview = [UIImage imageWithCGImage:frame];
        CGImageRelease(frame);
        dispatch_async(dispatch_get_main_queue(), ^{
            content.image = preview;
            target.contentConfiguration = content;
        });
    });
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)ip {
    UITableViewCell *cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleValue1 reuseIdentifier:nil];
    NSInteger style = [UD() objectForKey:@"LCUC.floatStyle"] ? [UD() integerForKey:@"LCUC.floatStyle"] : 9;
    if (ip.section == 0) {
        if (_currentSnapshot) {
            [self _configureCell:cell snapshot:_currentSnapshot folder:_currentFolder current:YES];
            cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
        } else {
            UIListContentConfiguration *content = UIListContentConfiguration.subtitleCellConfiguration;
            content.text = style == 5 ? @"自定义图片" : (style == 8 ? @"未选择主题" : @"哆啦A梦");
            content.secondaryText = style == 8 ? @"点下方主题即可启用" : @"当前生效";
            content.image = [UIImage systemImageNamed:style == 5 ? @"photo" : @"pawprint.fill"];
            content.imageProperties.reservedLayoutSize = CGSizeMake(96, 96);
            content.imageProperties.maximumSize = CGSizeMake(96, 96);
            content.textProperties.font = [UIFont preferredFontForTextStyle:UIFontTextStyleTitle3];
            cell.contentConfiguration = content;
            cell.selectionStyle = UITableViewCellSelectionStyleNone;
        }
    } else if (ip.section == 1) {
        if (ip.row == 0) {
            cell.textLabel.text = @"下载主题";
            cell.detailTextLabel.text = _catalogStatus ?: @"Clawd / Codex Pets";
            cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
        } else if (ip.row < 3) {
            BOOL custom = ip.row == 2;
            cell.textLabel.text = custom ? @"自定义图片" : @"哆啦A梦";
            cell.detailTextLabel.text = custom ? ([UD() stringForKey:@"LCUC.floatCustomURL"].length ? @"已设置" : @"未设置") : @"内置";
            if (style == (custom ? 5 : 9) || (!custom && (style < 5 || style == 6 || style == 7)))
                cell.accessoryType = UITableViewCellAccessoryCheckmark;
        } else {
            NSDictionary *entry = _entries[ip.row - 3];
            if (entry[@"unsupported"]) {
                cell.textLabel.text = entry[@"name"];
                cell.detailTextLabel.text = @"暂不可用";
                return cell;
            }
            if (entry[@"snapshot"]) [self _configureCell:cell snapshot:entry[@"snapshot"] folder:entry[@"folder"] current:NO];
            else {
                cell.textLabel.text = entry[@"name"];
                cell.detailTextLabel.text = [NSString stringWithFormat:@"v%@", entry[@"version"]];
                cell.imageView.image = [UIImage systemImageNamed:@"pawprint.fill"];
            }
            if ([_busyTheme isEqual:[self _themeIdForEntry:entry]]) {
                UIActivityIndicatorView *indicator = [[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleMedium];
                [indicator startAnimating];
                cell.accessoryView = indicator;
            } else if ([self _isCurrentEntry:entry]) cell.accessoryType = UITableViewCellAccessoryCheckmark;
        }
    } else {
        cell.textLabel.text = @[@"主题目录", @"缓存目录", @"清理缓存"][ip.row];
        if (ip.row < 2) {
            NSString *saved = [UD() stringForKey:ip.row == 0 ? kLCUCThemeDirectory : kLCUCThemeCacheFolder];
            BOOL isDefault = !saved.length || [saved isEqual:ip.row == 0 ? @"pets" : @"LCUCAnimCache"];
            cell.detailTextLabel.text = isDefault ? @"默认位置" : @"已选择";
            cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
        } else {
            cell.detailTextLabel.text = _clearing ? @"清理中…" : (_cacheBytes ? [NSString stringWithFormat:@"%.1f MB", _cacheBytes / 1048576.0] : @"无缓存");
            cell.textLabel.textColor = _cacheBytes ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
            if (!_cacheBytes || _clearing) cell.selectionStyle = UITableViewCellSelectionStyleNone;
        }
    }
    return cell;
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)ip {
    [tableView deselectRowAtIndexPath:ip animated:YES];
    if (_busyTheme || _clearing || _scanning) return;
    if (ip.section == 0) {
        if (_currentSnapshot) [self _showAttribution];
    } else if (ip.section == 1) {
        if (ip.row == 0) {
            if (!_catalogPage) {
                _catalogPage = [[LCUCThemeDownloadVC alloc] initWithStyle:UITableViewStyleInsetGrouped];
                __weak typeof(self) weakSelf = self;
                _catalogPage.statusChanged = ^(NSString *status, BOOL installed) {
                    __strong typeof(weakSelf) self = weakSelf;
                    if (!self) return;
                    self->_catalogStatus = status;
                    if (installed) {
                        if (self->_scanning) self->_rescanPending = YES;
                        else [self _scanThemes];
                    }
                    NSIndexPath *index = [NSIndexPath indexPathForRow:0 inSection:1];
                    [self.tableView cellForRowAtIndexPath:index].detailTextLabel.text = status;
                };
            }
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
        } else {
            NSDictionary *entry = _entries[ip.row - 3];
            if (entry[@"unsupported"]) {
                [self _showError:@"主题暂不可用" message:@"请检查主题清单和素材。"];
                return;
            }
            if (![self _isCurrentEntry:entry]) [self _selectEntry:entry];
        }
    } else if (ip.row == 2) {
        if (_cacheBytes) [self _confirmClearCache];
    } else {
        _pickingFolder = ip.row == 0 ? 1 : 2;
        UIDocumentPickerViewController *picker = [[UIDocumentPickerViewController alloc]
            initForOpeningContentTypes:@[UTTypeFolder] asCopy:NO];
        picker.delegate = self;
        picker.allowsMultipleSelection = NO;
        [self presentViewController:picker animated:YES completion:nil];
    }
}

- (UISwipeActionsConfiguration *)tableView:(UITableView *)tableView
    trailingSwipeActionsConfigurationForRowAtIndexPath:(NSIndexPath *)ip {
    if (ip.section != 1 || ip.row < 3 || ip.row - 3 >= (NSInteger)_entries.count ||
        _busyTheme || _clearing || _scanning) return nil;
    NSDictionary *entry = _entries[ip.row - 3];
    NSString *folder = entry[@"folder"];
    if (!folder.length) return nil;
    __weak typeof(self) weakSelf = self;
    UIContextualAction *remove = [UIContextualAction contextualActionWithStyle:UIContextualActionStyleDestructive
        title:@"删除" handler:^(UIContextualAction *action, UIView *view, void (^done)(BOOL)) {
            __strong typeof(weakSelf) self = weakSelf;
            if (!self) { done(NO); return; }
            UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"删除主题？"
                message:[NSString stringWithFormat:@"将删除文件夹「%@」及其全部内容，此操作无法撤销。", folder.lastPathComponent]
                preferredStyle:UIAlertControllerStyleAlert];
            [alert addAction:[UIAlertAction actionWithTitle:@"取消" style:UIAlertActionStyleCancel
                handler:^(UIAlertAction *choice) { done(NO); }]];
            [alert addAction:[UIAlertAction actionWithTitle:@"删除" style:UIAlertActionStyleDestructive
                handler:^(UIAlertAction *choice) { [self _deleteEntry:entry completion:done]; }]];
            [self presentViewController:alert animated:YES completion:nil];
        }];
    UISwipeActionsConfiguration *actions = [UISwipeActionsConfiguration configurationWithActions:@[remove]];
    actions.performsFirstActionWithFullSwipe = NO;
    return actions;
}

- (void)_deleteEntry:(NSDictionary *)entry completion:(void (^)(BOOL))done {
    if (_busyTheme || _clearing || _scanning || [_entries indexOfObjectIdenticalTo:entry] == NSNotFound) {
        done(NO);
        return;
    }
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
    NSString *directory = LCUCThemeDirectory();
    NSArray *protected = [self _protectedDirectoriesForStore:store];
    NSString *folder = entry[@"folder"];
    _busyTheme = folder;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        NSError *error = nil;
        BOOL ok = LCUCDeleteThemeFolder(store, directory, entry, protected, &error);
        dispatch_async(dispatch_get_main_queue(), ^{
            self->_busyTheme = nil;
            done(ok);
            if (ok) {
                if ([store.localEntry[@"folder"] isEqual:folder]) store.localEntry = nil;
                if (LCUCClearDeletedThemeSelection(UD(), folder)) {
                    self->_currentSnapshot = nil;
                    self->_currentFolder = nil;
                    [LCUCThemeRuntimeController.shared detachFromButton];
                    [self _notifyThemeChange];
                }
            } else {
                [self _showError:@"未能删除主题" message:error.localizedDescription ?: @"目录受保护或主题已变更，请刷新后重试。"];
            }
            [self _scanThemes];
        });
    });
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
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
            NSDictionary *validated = [store entryForFolder:folder];
            dispatch_async(dispatch_get_main_queue(), ^{
                if (!validated || store != LCUCSharedThemeStore() || ![directory isEqual:LCUCThemeDirectory()]) {
                    [self _finishSelectionWithError:@"请检查清单和素材后重试。"];
                    return;
                }
                store.localEntry = validated;
                [self _enableSnapshot:validated[@"snapshot"] folder:folder];
            });
        });
    } else {
        // Keep the current local selection intact if preparing another theme fails.
        LCUCThemeCacheStore *downloads = _downloads;
        [downloads bootstrapTheme:_busyTheme progress:nil completion:^(LCUCThemeSnapshot *snapshot, NSString *message) {
            if (!snapshot || message.length || store != LCUCSharedThemeStore() || ![directory isEqual:LCUCThemeDirectory()]) {
                [self _finishSelectionWithError:message ?: @"请稍后重试。"];
                return;
            }
            store.localEntry = nil;
            [self _enableSnapshot:snapshot folder:nil];
        }];
    }
}

- (void)_enableSnapshot:(LCUCThemeSnapshot *)snapshot folder:(NSString *)folder {
    [UD() setObject:folder ?: @"" forKey:kLCUCThemeFolder];
    [UD() removeObjectForKey:@"LCUC.theme.selectedFolder"];
    [UD() setObject:snapshot.themeId forKey:kLCUCSelectedThemeId];
    [UD() setObject:@"theme" forKey:kLCUCStyle8Mode];
    [UD() setInteger:8 forKey:@"LCUC.floatStyle"];
    _currentSnapshot = snapshot;
    _currentFolder = folder;
    _busyTheme = nil;
    [self _notifyThemeChange];
    [self _scanThemes];
}

- (void)_finishSelectionWithError:(NSString *)message {
    _busyTheme = nil;
    [self.tableView reloadData];
    [self _showError:@"主题不可用" message:message];
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    NSInteger picking = _pickingFolder;
    _pickingFolder = 0;
    if (!picking) return;
    NSURL *url = urls.firstObject;
    BOOL ok = LCUCSetThemeFolderURL(url, picking == 2);
    if (!ok) {
        [self _showError:@"目录不可用" message:@"无法读取所选文件夹，已保留当前目录。"];
        return;
    }
    [self _notifyThemeChange];
    [self _scanThemes];
}

- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)controller {
    _pickingFolder = 0;
}

- (void)_showAttribution {
    LCUCThemeSnapshot *snapshot = _currentSnapshot;
    if (!snapshot) return;
    NSMutableString *credits = [NSMutableString stringWithFormat:@"%@ · v%@\n\n作者：%@\n许可：%@", snapshot.displayName, snapshot.version,
        snapshot.author.length ? snapshot.author : @"作者未署名", snapshot.license.length ? snapshot.license : @"许可信息随主题附带"];
    NSString *license = [LCUCSharedThemeStore() licenseTextForThemeId:snapshot.themeId version:snapshot.version];
    if (license.length) [credits appendFormat:@"\n\n%@", license];
    UIViewController *page = [UIViewController new];
    page.title = @"授权与署名";
    UITextView *body = [UITextView new];
    body.editable = NO;
    body.dataDetectorTypes = UIDataDetectorTypeLink;
    body.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
    body.adjustsFontForContentSizeCategory = YES;
    body.textContainerInset = UIEdgeInsetsMake(16, 16, 32, 16);
    body.text = credits;
    page.view = body;
    [self.navigationController pushViewController:page animated:YES];
}

- (void)_confirmClearCache {
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
    UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"清理缓存？"
        message:[NSString stringWithFormat:@"将删除 %.1f MB 下载缓存，本地主题不受影响。", _cacheBytes / 1048576.0]
        preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:@"清理" style:UIAlertActionStyleDestructive handler:^(UIAlertAction *action) {
        if (store != LCUCSharedThemeStore()) { [self _scanThemes]; return; }
        self->_clearing = YES;
        NSArray *protected = [self _protectedDirectoriesForStore:store];
        [self.tableView reloadData];
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
            NSError *error = nil;
            BOOL ok = [store clearDownloadCacheProtectingDirectories:protected error:&error];
            dispatch_async(dispatch_get_main_queue(), ^{
                self->_clearing = NO;
                NSString *selected = LCUCSelectedPermittedThemeId();
                if (store == LCUCSharedThemeStore() && selected.length && [UD() integerForKey:@"LCUC.floatStyle"] == 8 &&
                    ![store hasLocalTheme:selected] && ![store loadInstalledSnapshotForThemeId:selected error:NULL]) {
                    [UD() setInteger:9 forKey:@"LCUC.floatStyle"];
                    [LCUCThemeRuntimeController.shared detachFromButton];
                }
                [self _notifyThemeChange];
                [self _scanThemes];
                if (!ok) [self _showError:@"未能清理全部缓存" message:error.localizedDescription ?: @"请稍后重试。"];
            });
        });
    }]];
    [alert addAction:[UIAlertAction actionWithTitle:@"取消" style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:alert animated:YES completion:nil];
}

- (void)_showError:(NSString *)title message:(NSString *)message {
    UIAlertController *alert = [UIAlertController alertControllerWithTitle:title message:message preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:@"好" style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:alert animated:YES completion:nil];
}
@end
