#pragma once
#import "LCUCThemeRuntime+Render.h"

static NSArray<NSString *> *LCUCActivityChoices(void) {
    return @[@"low", @"medium", @"high"];
}

@interface LCUCThemeDirectoryVC : UITableViewController <UIDocumentPickerDelegate>
@property (copy) NSString *relative;
@property (copy) NSArray<NSString *> *children;
@end

@implementation LCUCThemeDirectoryVC
- (void)viewDidLoad {
    [super viewDidLoad];
    self.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc] initWithTitle:@"选择文件夹"
        style:UIBarButtonItemStylePlain target:self action:@selector(_pickFolder)];
    [self _browse:self.relative];
}

- (void)_browse:(NSString *)path {
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
    self.relative = [store directoryPath:path] ? path : @"";
    self.title = self.relative.length ? self.relative.lastPathComponent : @"Documents";
    self.children = [store subdirectories:self.relative];
    [self.tableView reloadData];
}

- (void)_choose:(NSString *)path {
    if (![LCUCSharedThemeStore() directoryPath:path]) {
        UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"目录不可用"
            message:@"请选择可读的文件夹。" preferredStyle:UIAlertControllerStyleAlert];
        [alert addAction:[UIAlertAction actionWithTitle:@"好" style:UIAlertActionStyleCancel handler:nil]];
        [self presentViewController:alert animated:YES completion:nil];
        return;
    }
    if (path.isAbsolutePath) {
        if (!LCUCSetThemeDirectoryURL([NSURL fileURLWithPath:path])) {
            UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"目录不可用"
                message:@"无法保存所选文件夹。" preferredStyle:UIAlertControllerStyleAlert];
            [alert addAction:[UIAlertAction actionWithTitle:@"好" style:UIAlertActionStyleCancel handler:nil]];
            [self presentViewController:alert animated:YES completion:nil];
            return;
        }
    } else {
        [UD() setObject:path forKey:kLCUCThemeDirectory];
        [UD() removeObjectForKey:kLCUCThemeDirectoryBookmark];
    }
    [self.navigationController popViewControllerAnimated:YES];
}

- (void)_pickFolder {
    UIDocumentPickerViewController *picker = [[UIDocumentPickerViewController alloc]
        initForOpeningContentTypes:@[UTTypeFolder] asCopy:NO];
    picker.delegate = self;
    picker.allowsMultipleSelection = NO;
    [self presentViewController:picker animated:YES completion:nil];
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    if (!urls.firstObject || !LCUCSetThemeDirectoryURL(urls.firstObject)) {
        [UD() removeObjectForKey:kLCUCThemeDirectory];
        [UD() removeObjectForKey:kLCUCThemeDirectoryBookmark];
        UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"目录不可用"
            message:@"无法读取所选文件夹，已恢复默认目录。" preferredStyle:UIAlertControllerStyleAlert];
        [alert addAction:[UIAlertAction actionWithTitle:@"好" style:UIAlertActionStyleCancel handler:nil]];
        [self presentViewController:alert animated:YES completion:nil];
        return;
    }
    [self _browse:LCUCThemeDirectory()];
}

- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)controller {
}

- (NSInteger)numberOfSectionsInTableView:(UITableView *)tableView { return 2; }
- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
    return section ? self.children.count : (self.relative.length ? 2 : 1);
}
- (NSString *)tableView:(UITableView *)tableView titleForHeaderInSection:(NSInteger)section {
    return section ? @"子目录" : (self.relative.isAbsolutePath ? self.relative : [@"Documents" stringByAppendingPathComponent:self.relative]);
}
- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)ip {
    UITableViewCell *cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
    cell.textLabel.text = ip.section ? self.children[ip.row] : (ip.row ? @"上一级" : @"使用此目录");
    if (ip.section) cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
    else cell.textLabel.textColor = self.view.tintColor;
    return cell;
}
- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)ip {
    if (ip.section) [self _browse:[self.relative stringByAppendingPathComponent:self.children[ip.row]]];
    else if (ip.row) [self _browse:self.relative.stringByDeletingLastPathComponent];
    else [self _choose:self.relative];
}
@end

@interface LCUCThemeSettingsVC : UITableViewController <UIDocumentPickerDelegate>
@end

@implementation LCUCThemeSettingsVC {
    NSString *_progressStage;
    NSArray<NSDictionary *> *_entries;
    BOOL _pickingCacheFolder;
}

- (instancetype)init {
    return [super initWithStyle:UITableViewStyleInsetGrouped];
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.title = @"贴边主题";
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(_refreshVisibleThemes)
                                              name:@"LCUCSharedSettingsChanged" object:nil];
    self.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc] initWithTitle:@"清理缓存"
                                                                              style:UIBarButtonItemStylePlain
                                                                             target:self
                                                                             action:@selector(_confirmClearCache)];
}

- (void)viewWillAppear:(BOOL)animated {
    [super viewWillAppear:animated];
    [self _scanThemes];
}

- (void)_refreshVisibleThemes {
    if (self.viewIfLoaded.window) [self _scanThemes];
}

- (void)_scanThemes {
    if (_progressStage) return;
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
    NSString *directory = LCUCThemeDirectory();
    _entries = nil;
    [self _setProgress:@"扫描中…"];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        NSArray *entries = [store scanThemeDirectory:directory];
        dispatch_async(dispatch_get_main_queue(), ^{
            if (![directory isEqual:LCUCThemeDirectory()] || store != LCUCSharedThemeStore()) {
                [self _setProgress:nil];
                return;
            }
            self->_entries = entries;
            NSString *saved = [UD() stringForKey:kLCUCThemeFolder];
            NSDictionary *entry = [LCUCThemeCacheStore preferredEntry:saved inThemes:entries];
            NSDictionary *current = store.localEntry;
            BOOL changed = current != entry && (![current[@"folder"] isEqual:entry[@"folder"]] ||
                                                ![current[@"manifest"] isEqual:entry[@"manifest"]]);
            if (changed) {
                store.localEntry = entry;
                if ([UD() integerForKey:@"LCUC.floatStyle"] == 8 && [[UD() stringForKey:kLCUCStyle8Mode] isEqual:@"theme"])
                    [NSNotificationCenter.defaultCenter postNotificationName:@"LCUCTriggerChanged" object:nil];
            }
            [self _setProgress:nil];
        });
    });
}

- (void)_selectEntry:(NSDictionary *)entry {
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
    NSString *folder = entry[@"folder"];
    [self _setProgress:@"校验中…"];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        NSDictionary *validated = [store entryForFolder:folder];
        dispatch_async(dispatch_get_main_queue(), ^{
            [self _setProgress:nil];
            if (!validated || store != LCUCSharedThemeStore() ||
                ![folder.stringByDeletingLastPathComponent isEqual:LCUCThemeDirectory()]) {
                [self _showError:@"主题不可用" message:@"请检查清单和素材。"];
                return;
            }
            store.localEntry = validated;
            [self _enableTheme:[validated[@"snapshot"] themeId]];
        });
    });
}

- (NSInteger)numberOfSectionsInTableView:(UITableView *)tableView {
    return 4;
}

- (NSString *)tableView:(UITableView *)tableView titleForHeaderInSection:(NSInteger)section {
    return @[@"模式", @"主题", @"交互", @"存储"][section];
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
    if (section == 1) return MAX(1, _entries.count) + 1;
    return 2;
}

- (void)_configureThemeCell:(UITableViewCell *)cell snapshot:(LCUCThemeSnapshot *)snapshot folder:(NSString *)folder {
    UIListContentConfiguration *content = cell.defaultContentConfiguration;
    content.text = [NSString stringWithFormat:@"%@ v%@", snapshot.displayName, snapshot.version];
    content.imageProperties.reservedLayoutSize = CGSizeMake(48, 48);
    content.imageProperties.maximumSize = CGSizeMake(48, 48);
    cell.contentConfiguration = content;
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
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
    UITableViewCellStyle style = ip.section == 1 ? UITableViewCellStyleSubtitle : UITableViewCellStyleValue1;
    UITableViewCell *cell = [[UITableViewCell alloc] initWithStyle:style reuseIdentifier:nil];
    cell.detailTextLabel.numberOfLines = 1;
    BOOL style8 = [UD() integerForKey:@"LCUC.floatStyle"] == 8;
    NSString *selected = style8 ? LCUCSelectedPermittedThemeId() : nil;
    if (ip.section == 0) {
        cell.textLabel.text = ip.row == 0 ? @"贴边主题" : @"单片循环";
        if (ip.row == 1) cell.detailTextLabel.text = [UD() stringForKey:@"LCUC.animSelectedTitle"];
        if (style8 && (ip.row == 0 ? selected != nil : [[UD() stringForKey:kLCUCStyle8Mode] isEqual:@"clip"])) {
            cell.accessoryType = UITableViewCellAccessoryCheckmark;
        }
    } else if (ip.section == 1) {
        if (ip.row == MAX(1, _entries.count)) {
            cell.textLabel.text = @"授权与署名";
            cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
            return cell;
        }
        LCUCThemeCacheStore *store = LCUCSharedThemeStore();
        if (!_entries.count) {
            cell.textLabel.text = _progressStage ?: @"未找到可用主题";
            if (!_progressStage) {
                LCUCThemeSnapshot *fallback = [store loadInstalledSnapshotForThemeId:kLCUCThemeIdWhale error:NULL];
                if (fallback) {
                    [self _configureThemeCell:cell snapshot:fallback folder:nil];
                    if ([selected isEqual:fallback.themeId]) cell.accessoryType = UITableViewCellAccessoryCheckmark;
                } else cell.detailTextLabel.text = @"点击下载鲸鱼娘";
            }
            return cell;
        }
        NSDictionary *entry = _entries[ip.row];
        LCUCThemeSnapshot *snapshot = entry[@"snapshot"];
        [self _configureThemeCell:cell snapshot:snapshot folder:entry[@"folder"]];
        if ([selected isEqual:snapshot.themeId] && [entry[@"folder"] isEqual:store.localEntry[@"folder"]])
            cell.accessoryType = UITableViewCellAccessoryCheckmark;
    } else if (ip.section == 2) {
        cell.selectionStyle = UITableViewCellSelectionStyleNone;
        if (ip.row == 0) {
            cell.textLabel.text = @"自动探头";
            UISwitch *toggle = [UISwitch new];
            toggle.on = LCUCThemePeriodicPeekOn();
            [toggle addTarget:self action:@selector(_toggleAutoPeek:) forControlEvents:UIControlEventValueChanged];
            cell.accessoryView = toggle;
        } else {
            cell.textLabel.text = @"空闲动作频率";
            UISegmentedControl *control = [[UISegmentedControl alloc] initWithItems:@[@"低", @"中", @"高"]];
            NSUInteger index = [LCUCActivityChoices() indexOfObject:[UD() stringForKey:kLCUCActivityFrequencyKey] ?: @"high"];
            control.selectedSegmentIndex = index == NSNotFound ? 2 : index;
            [control addTarget:self action:@selector(_changeFrequency:) forControlEvents:UIControlEventValueChanged];
            cell.accessoryView = control;
        }
    } else {
        cell.textLabel.text = ip.row == 0 ? @"主题目录" : @"缓存目录";
        NSString *folder = ip.row == 0 ? LCUCThemeDirectory() : LCUCSharedThemeStore().animCacheRootDir.lastPathComponent;
        cell.detailTextLabel.text = [@"Documents" stringByAppendingPathComponent:folder];
        cell.detailTextLabel.lineBreakMode = NSLineBreakByTruncatingMiddle;
        cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
    }
    return cell;
}

- (void)_changeFrequency:(UISegmentedControl *)control {
    NSInteger index = control.selectedSegmentIndex;
    if (index < 0 || index >= (NSInteger)LCUCActivityChoices().count) return;
    [UD() setObject:LCUCActivityChoices()[index] forKey:kLCUCActivityFrequencyKey];
    [self _notifyInteractionChange];
}

- (void)_toggleAutoPeek:(UISwitch *)sw {
    [UD() setBool:sw.on forKey:kLCUCThemeAutoPeek];
    [self _notifyInteractionChange];
}

- (void)_notifyInteractionChange {
    [NSNotificationCenter.defaultCenter postNotificationName:@"LCUCFloatParamsChanged"
                                                      object:nil
                                                    userInfo:@{@"redraw": @NO}];
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)ip {
    [tableView deselectRowAtIndexPath:ip animated:YES];
    if (_progressStage && ip.section != 2) return;
    if (ip.section == 0) {
        if (ip.row == 0) {
            [tableView scrollToRowAtIndexPath:[NSIndexPath indexPathForRow:0 inSection:1]
                             atScrollPosition:UITableViewScrollPositionMiddle animated:YES];
        } else {
            [UD() setObject:@"clip" forKey:kLCUCStyle8Mode];
            if ([UD() stringForKey:@"LCUC.animSelected"].length) [UD() setInteger:8 forKey:@"LCUC.floatStyle"];
            [self _refreshTheme];
        }
    } else if (ip.section == 1) {
        if (ip.row == MAX(1, _entries.count)) [self _showAttributionAlert];
        else if (_entries.count) [self _selectEntry:_entries[ip.row]];
        else [self _activateOrDownloadThemeId:kLCUCThemeIdWhale];
    } else if (ip.section == 3) {
        if (ip.row == 0) {
            LCUCThemeDirectoryVC *browser = [[LCUCThemeDirectoryVC alloc] initWithStyle:UITableViewStyleInsetGrouped];
            browser.relative = LCUCThemeDirectory();
            [self.navigationController pushViewController:browser animated:YES];
        } else {
            [self _pickCacheFolder];
        }
    }
}

- (void)_refreshTheme {
    [NSNotificationCenter.defaultCenter postNotificationName:@"LCUCTriggerChanged" object:nil];
    [self.tableView reloadData];
}

- (void)_enableTheme:(NSString *)themeId {
    if (!LCUCThemeIsPermitted(themeId)) return;
    [UD() setObject:LCUCSharedThemeStore().localEntry[@"folder"] ?: @"" forKey:kLCUCThemeFolder];
    [UD() removeObjectForKey:@"LCUC.theme.selectedFolder"];
    [UD() setObject:themeId forKey:kLCUCSelectedThemeId];
    [UD() setObject:@"theme" forKey:kLCUCStyle8Mode];
    [UD() setInteger:8 forKey:@"LCUC.floatStyle"];
    [self _refreshTheme];
}

- (void)_setProgress:(NSString *)stage {
    _progressStage = stage;
    self.navigationItem.rightBarButtonItem.enabled = stage == nil;
    [self.tableView reloadData];
}

- (void)_showError:(NSString *)title message:(NSString *)message {
    UIAlertController *alert = [UIAlertController alertControllerWithTitle:title message:message preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:@"好" style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:alert animated:YES completion:nil];
}

- (void)_activateOrDownloadThemeId:(NSString *)themeId {
    if (!LCUCThemeIsPermitted(themeId) || _progressStage) return;
    if ([LCUCSharedThemeStore() loadInstalledSnapshotForThemeId:themeId error:NULL]) {
        [self _enableTheme:themeId];
        return;
    }
    [self _setProgress:@"下载中…"];
    __weak typeof(self) weakSelf = self;
    [LCUCSharedThemeStore() bootstrapTheme:themeId progress:^(NSString *stage, NSInteger done, NSInteger total) {
        [weakSelf _setProgress:[NSString stringWithFormat:@"下载中 %ld/%ld", (long)done, (long)total]];
    } completion:^(LCUCThemeSnapshot *snapshot, NSString *message) {
        [weakSelf _setProgress:nil];
        if (snapshot && !message.length) [weakSelf _enableTheme:themeId];
        else [weakSelf _showError:@"下载失败" message:message ?: @"请检查网络后重试"];
    }];
}

- (void)_pickCacheFolder {
    _pickingCacheFolder = YES;
    UIDocumentPickerViewController *picker = [[UIDocumentPickerViewController alloc]
        initForOpeningContentTypes:@[UTTypeFolder] asCopy:NO];
    picker.delegate = self;
    picker.allowsMultipleSelection = NO;
    [self presentViewController:picker animated:YES completion:nil];
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    NSURL *url = urls.firstObject;
    BOOL ok = _pickingCacheFolder ? LCUCSetThemeCacheURL(url) : LCUCSetThemeDirectoryURL(url);
    _pickingCacheFolder = NO;
    if (!ok) {
        [self _showError:@"目录不可用" message:@"无法读取所选文件夹，已恢复默认目录。"];
        LCUCSetThemeCacheFolder(@"");
        return;
    }
    [self _refreshTheme];
}

- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)controller {
    _pickingCacheFolder = NO;
}

- (void)_showAttributionAlert {
    NSString *credits =
        @"鲸鱼娘 · Whale-chan\n\n"
        @"动画与文字整理　鹿鹿（rullerzhou-afk）\n"
        @"CC BY-NC-SA 4.0 · 署名、非商业、相同方式共享\n"
        @"https://creativecommons.org/licenses/by-nc-sa/4.0/\n\n"
        @"原始参考　ZipZipPipe、上善无形\n"
        @"https://space.bilibili.com/4168597\nhttps://space.bilibili.com/4456176\n"
        @"上游　Neko3000/deepseek-whalechan\n"
        @"来源　rullerzhou-afk/clawd-on-desk（f48a5cdf）、clawd-themes\n\n"
        @"仅适配 iOS 贴边显示，动画未修改。非官方同人作品，未经 DeepSeek 授权或背书。";
    UIViewController *page = [self _pushText:credits title:@"授权与署名"];
    if ([LCUCSharedThemeStore() licenseTextForThemeId:kLCUCThemeIdWhale version:nil].length) {
        page.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc] initWithTitle:@"许可原文"
            style:UIBarButtonItemStylePlain target:self action:@selector(_showLicense)];
    }
}

- (void)_showLicense {
    NSString *license = [LCUCSharedThemeStore() licenseTextForThemeId:kLCUCThemeIdWhale version:nil];
    if (license.length) [self _pushText:license title:@"许可原文"];
}

- (UIViewController *)_pushText:(NSString *)text title:(NSString *)title {
    UIViewController *page = [UIViewController new];
    page.title = title;
    UITextView *body = [UITextView new];
    body.editable = NO;
    body.dataDetectorTypes = UIDataDetectorTypeLink;
    body.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
    body.adjustsFontForContentSizeCategory = YES;
    body.textContainerInset = UIEdgeInsetsMake(16, 16, 32, 16);
    body.text = text;
    page.view = body;
    [self.navigationController pushViewController:page animated:YES];
    return page;
}

- (void)_confirmClearCache {
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
    BOOL local = [store hasLocalTheme:kLCUCThemeIdWhale];
    NSString *message = local ? @"仅清理下载缓存，保留本地主题。" :
        [NSString stringWithFormat:@"清理 %.1f MB，保留单片缓存。", [store cachedBytesForThemeId:kLCUCThemeIdWhale] / 1048576.0];
    UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"清理主题缓存？"
        message:message preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:@"清理" style:UIAlertActionStyleDestructive handler:^(UIAlertAction *action) {
        [store clearThemeCache:kLCUCThemeIdWhale];
        if (!local && [LCUCSelectedPermittedThemeId() isEqualToString:kLCUCThemeIdWhale]) {
            [UD() setObject:@"clip" forKey:kLCUCStyle8Mode];
            if (![UD() stringForKey:@"LCUC.animSelected"].length && [UD() integerForKey:@"LCUC.floatStyle"] == 8) {
                [UD() setInteger:9 forKey:@"LCUC.floatStyle"];
            }
            [[LCUCThemeRuntimeController shared] detachFromButton];
        }
        [self _refreshTheme];
    }]];
    [alert addAction:[UIAlertAction actionWithTitle:@"取消" style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:alert animated:YES completion:nil];
}

@end
