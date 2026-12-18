#pragma once
#import "LCUCThemeRuntime+Render.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

static NSUserDefaults *UD(void);
static NSArray<NSString *> *LCUCActivityChoices(void) {
    return @[@"low", @"medium", @"high"];
}

@interface LCUCThemeSettingsVC : UITableViewController <UIDocumentPickerDelegate>
@end

@implementation LCUCThemeSettingsVC {
    NSString *_progressStage;
}

- (instancetype)init {
    return [super initWithStyle:UITableViewStyleInsetGrouped];
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.title = @"贴边主题";
    self.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc] initWithTitle:@"清理缓存"
                                                                              style:UIBarButtonItemStylePlain
                                                                             target:self
                                                                             action:@selector(_confirmClearCache)];
}

// 仅列出通过许可门控的主题（默认仅 whale-chan；hash-sage 未获书面授权前不出现在设置入口）
- (NSArray<NSDictionary *> *)_availablePermittedThemes {
    NSMutableArray *arr = [NSMutableArray array];
    if (LCUCThemeIsPermitted(kLCUCThemeIdWhale)) {
        [arr addObject:@{
            @"id": kLCUCThemeIdWhale,
            @"title": @"鲸鱼娘",
            @"version": @"1.0.2"
        }];
    }
    if (LCUCThemeIsPermitted(kLCUCThemeIdHash)) {
        [arr addObject:@{
            @"id": kLCUCThemeIdHash,
            @"title": @"哈希仙人",
            @"version": @"1.0.0"
        }];
    }
    return arr;
}

- (NSInteger)numberOfSectionsInTableView:(UITableView *)tableView {
    return 4;
}

- (NSString *)tableView:(UITableView *)tableView titleForHeaderInSection:(NSInteger)section {
    return @[@"模式", @"主题", @"交互", @"存储"][section];
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
    if (section == 1) return [self _availablePermittedThemes].count + 1;
    return 2;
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
        if (style8 && (ip.row == 0 ? selected != nil : selected == nil)) {
            cell.accessoryType = UITableViewCellAccessoryCheckmark;
        }
    } else if (ip.section == 1) {
        NSArray *themes = [self _availablePermittedThemes];
        if (ip.row == themes.count) {
            cell.textLabel.text = @"授权与署名";
            cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
            return cell;
        }
        NSDictionary *item = themes[ip.row];
        NSString *themeId = item[@"id"];
        LCUCThemeCacheStore *store = LCUCSharedThemeStore();
        LCUCThemeSnapshot *snapshot = _progressStage ? nil : [store loadInstalledSnapshotForThemeId:themeId error:NULL];
        cell.textLabel.text = [NSString stringWithFormat:@"%@ v%@", item[@"title"], snapshot.version ?: item[@"version"]];
        if (_progressStage) {
            cell.detailTextLabel.text = _progressStage;
            UIActivityIndicatorView *spinner = [[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleMedium];
            [spinner startAnimating];
            cell.accessoryView = spinner;
        } else if (!snapshot) {
            cell.detailTextLabel.text = @"点击下载";
        } else {
            cell.detailTextLabel.text = [store hasLocalTheme:themeId] ? @"本地已导入" :
                [NSString stringWithFormat:@"已缓存 %.1f MB", [store cachedBytesForThemeId:themeId] / 1048576.0];
            if ([selected isEqualToString:themeId]) cell.accessoryType = UITableViewCellAccessoryCheckmark;
        }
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
        cell.textLabel.text = ip.row == 0 ? @"本地目录" : @"缓存目录";
        cell.detailTextLabel.text = ip.row == 0 ? @"选择文件夹" :
            [@"Documents" stringByAppendingPathComponent:LCUCSharedThemeStore().animCacheRootDir.lastPathComponent];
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
            NSString *themeId = [UD() stringForKey:kLCUCSelectedThemeId];
            if (!LCUCThemeIsPermitted(themeId)) themeId = [self _availablePermittedThemes].firstObject[@"id"];
            [self _activateOrDownloadThemeId:themeId];
        } else {
            [UD() setObject:@"clip" forKey:kLCUCStyle8Mode];
            if ([UD() stringForKey:@"LCUC.animSelected"].length) [UD() setInteger:8 forKey:@"LCUC.floatStyle"];
            [self _refreshTheme];
        }
    } else if (ip.section == 1) {
        NSArray *themes = [self _availablePermittedThemes];
        if (ip.row == themes.count) [self _showAttributionAlert];
        else [self _activateOrDownloadThemeId:themes[ip.row][@"id"]];
    } else if (ip.section == 3) {
        if (ip.row == 0) {
            UIDocumentPickerViewController *picker = [[UIDocumentPickerViewController alloc]
                initForOpeningContentTypes:@[UTTypeFolder] asCopy:NO];
            picker.delegate = self;
            [self presentViewController:picker animated:YES completion:nil];
        } else {
            [self _chooseCacheFolder];
        }
    }
}

- (void)_refreshTheme {
    [NSNotificationCenter.defaultCenter postNotificationName:@"LCUCTriggerChanged" object:nil];
    [self.tableView reloadData];
}

- (void)_enableTheme:(NSString *)themeId {
    if (!LCUCThemeIsPermitted(themeId)) return;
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

- (void)documentPicker:(UIDocumentPickerViewController *)controller didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    NSURL *folder = urls.firstObject;
    if (!folder || _progressStage || !LCUCThemeIsPermitted(kLCUCThemeIdWhale)) return;
    [self _setProgress:@"导入中…"];
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        __block NSString *message = nil;
        __block BOOL imported = NO;
        NSError *readError = nil;
        BOOL scoped = [folder startAccessingSecurityScopedResource];
        @try {
            NSFileCoordinator *coordinator = [[NSFileCoordinator alloc] initWithFilePresenter:nil];
            [coordinator coordinateReadingItemAtURL:folder options:0 error:&readError byAccessor:^(NSURL *url) {
                imported = [store importLocalFolder:url error:&message];
            }];
        } @finally {
            if (scoped) [folder stopAccessingSecurityScopedResource];
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            if (imported && [store hasLocalTheme:kLCUCThemeIdWhale]) {
                [self _setProgress:nil];
                [self _enableTheme:kLCUCThemeIdWhale];
            } else {
                [self _setProgress:nil];
                [self _showError:@"导入失败" message:message ?: readError.localizedDescription ?: @"请选择鲸鱼娘主题目录"];
            }
        });
    });
}

- (void)_chooseCacheFolder {
    UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"缓存目录"
        message:@"输入 Documents 下的文件夹名，留空恢复默认。" preferredStyle:UIAlertControllerStyleAlert];
    [alert addTextFieldWithConfigurationHandler:^(UITextField *field) {
        field.text = LCUCSharedThemeStore().animCacheRootDir.lastPathComponent;
        field.clearButtonMode = UITextFieldViewModeAlways;
        field.autocorrectionType = UITextAutocorrectionTypeNo;
        field.autocapitalizationType = UITextAutocapitalizationTypeNone;
    }];
    [alert addAction:[UIAlertAction actionWithTitle:@"取消" style:UIAlertActionStyleCancel handler:nil]];
    __weak UIAlertController *prompt = alert;
    [alert addAction:[UIAlertAction actionWithTitle:@"保存" style:UIAlertActionStyleDefault handler:^(UIAlertAction *action) {
        NSString *name = [prompt.textFields.firstObject.text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet] ?: @"";
        BOOL saved = LCUCSetThemeCacheFolder(name);
        [self _refreshTheme];
        if (!saved) [self _showError:@"缓存目录不可用" message:@"请使用有效的文件夹名"];
    }]];
    [self presentViewController:alert animated:YES completion:nil];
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
