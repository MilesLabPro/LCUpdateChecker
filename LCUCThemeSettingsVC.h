#pragma once
#import "LCUCThemeRuntime+Render.h"

// ---------- 样式 8 完整主题管理与署名设置页（门控隐藏未授权 Hash） ----------
@interface LCUCThemeSettingsVC : UITableViewController
@end

@implementation LCUCThemeSettingsVC {
    BOOL _downloading;
    NSString *_progressStage;
    float _progressFraction;
}

- (instancetype)init {
    return [super initWithStyle:UITableViewStyleInsetGrouped];
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.title = @"完整贴边主题 (miniMode)";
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
            @"title": @"鲸鱼娘 (Whale-chan)",
            @"version": @"1.0.2",
            @"subtitle": @"WebP · 11 贴边状态 · CC BY-NC-SA 4.0（非商业）"
        }];
    }
    if (LCUCThemeIsPermitted(kLCUCThemeIdHash)) {
        [arr addObject:@{
            @"id": kLCUCThemeIdHash,
            @"title": @"哈希仙人 (Hash Sage)",
            @"version": @"1.0.0",
            @"subtitle": @"APNG · 9 贴边状态 · 已获书面授权"
        }];
    }
    return arr;
}

- (NSInteger)numberOfSectionsInTableView:(UITableView *)tableView {
    return 3; // 0: 模式切换（完整主题 vs 在线单片）, 1: 可用完整主题, 2: 贴边交互与授权署名
}

- (NSString *)tableView:(UITableView *)tableView titleForHeaderInSection:(NSInteger)section {
    if (section == 0) return @"样式 8 运行模式";
    if (section == 1) return @"可用完整主题（按需下载缓存，不随插件打包）";
    return @"交互与授权署名";
}

- (NSString *)tableView:(UITableView *)tableView titleForFooterInSection:(NSInteger)section {
    if (section == 0) {
        return @"切回「在线单片循环」时自动恢复你原先选中的单个动画，不迁移、不清空原有单片配置与 3 片段缓存。";
    }
    if (section == 1) {
        return _downloading ? (_progressStage ?: @"正在下载核心包…")
                            : @"首次启用仅下载清单、署名与 4 个核心贴边片段，其余工作/反馈/睡眠动作按当前侧后台按需缓存。";
    }
    return @"鲸鱼娘主题新动画与整理文字由鹿鹿（rullerzhou-afk）按 CC BY-NC-SA 4.0 授权（仅限非商业使用），"
           @"角色原作与上游参考归原作者所有（署名 ZipZipPipe、上善无形，上游 Neko3000/deepseek-whalechan）。";
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
    if (section == 0) return 2;
    if (section == 1) return (NSInteger)[self _availablePermittedThemes].count;
    return 2;
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)ip {
    UITableViewCell *c = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleSubtitle reuseIdentifier:nil];
    c.backgroundColor = UIColor.secondarySystemGroupedBackgroundColor;
    NSUserDefaults *ud = NSUserDefaults.standardUserDefaults;
    BOOL isThemeMode = ([[ud stringForKey:kLCUCStyle8Mode] isEqualToString:@"theme"] &&
                        [ud integerForKey:@"LCUC.floatStyle"] == 8);

    if (ip.section == 0) {
        if (ip.row == 0) {
            c.textLabel.text = @"使用完整贴边主题（miniMode 状态机）";
            c.detailTextLabel.text = @"支持按住探头、松开收回、短点展开、检测状态与结果反馈";
            c.accessoryType = isThemeMode ? UITableViewCellAccessoryCheckmark : UITableViewCellAccessoryNone;
        } else {
            NSString *clipTitle = [ud stringForKey:@"LCUC.animSelectedTitle"];
            c.textLabel.text = @"使用在线单片循环（保留原行为）";
            c.detailTextLabel.text = clipTitle.length ? [NSString stringWithFormat:@"已选单片：%@", clipTitle]
                                                      : @"在「鲸鱼动画 / 哈希仙人动画」中任选单个片段循环";
            c.accessoryType = (!isThemeMode && [ud integerForKey:@"LCUC.floatStyle"] == 8)
                              ? UITableViewCellAccessoryCheckmark : UITableViewCellAccessoryNone;
        }
    } else if (ip.section == 1) {
        NSDictionary *item = [self _availablePermittedThemes][ip.row];
        NSString *tid = item[@"id"];
        LCUCThemeSnapshot *snap = [LCUCSharedThemeStore() loadInstalledSnapshotForThemeId:tid error:nil];
        unsigned long long bytes = [LCUCSharedThemeStore() cachedBytesForThemeId:tid];
        c.textLabel.text = [NSString stringWithFormat:@"%@ v%@", item[@"title"], item[@"version"]];
        c.detailTextLabel.text = snap
            ? [NSString stringWithFormat:@"%@ · 已缓存 %.1f MB", item[@"subtitle"], bytes / 1048576.0]
            : [NSString stringWithFormat:@"%@ · 点按下载启用", item[@"subtitle"]];
        c.detailTextLabel.numberOfLines = 2;
        BOOL active = (isThemeMode && [[ud stringForKey:kLCUCSelectedThemeId] isEqualToString:tid] && snap != nil);
        if (_downloading) {
            UIActivityIndicatorView *sp = [[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleMedium];
            [sp startAnimating];
            c.accessoryView = sp;
        } else {
            c.accessoryType = active ? UITableViewCellAccessoryCheckmark : UITableViewCellAccessoryDisclosureIndicator;
        }
    } else {
        if (ip.row == 0) {
            c.textLabel.text = @"空闲每 5 秒自动探头";
            c.detailTextLabel.text = @"默认关闭（推荐按住探头、松开收回）；开启后仅空闲清醒贴边时触发";
            c.selectionStyle = UITableViewCellSelectionStyleNone;
            UISwitch *sw = [UISwitch new];
            sw.on = LCUCThemePeriodicPeekOn();
            [sw addTarget:self action:@selector(_toggleAutoPeek:) forControlEvents:UIControlEventValueChanged];
            c.accessoryView = sw;
        } else {
            c.textLabel.text = @"查看完整署名与 CC BY-NC-SA 4.0 许可说明";
            c.detailTextLabel.text = @"鹿鹿 (rullerzhou-afk) · ZipZipPipe · 上善无形 · Neko3000/deepseek-whalechan";
            c.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
        }
    }
    return c;
}

- (void)_toggleAutoPeek:(UISwitch *)sw {
    [NSUserDefaults.standardUserDefaults setBool:sw.on forKey:kLCUCThemeAutoPeek];
    [NSUserDefaults.standardUserDefaults synchronize];
    [NSNotificationCenter.defaultCenter postNotificationName:@"LCUCFloatParamsChanged"
                                                      object:nil
                                                    userInfo:@{@"redraw": @NO}];
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)ip {
    [tableView deselectRowAtIndexPath:ip animated:YES];
    NSUserDefaults *ud = NSUserDefaults.standardUserDefaults;
    if (ip.section == 0) {
        if (ip.row == 0) {
            NSArray *themes = [self _availablePermittedThemes];
            if (!themes.count) return;
            NSString *tid = [ud stringForKey:kLCUCSelectedThemeId];
            if (!LCUCThemeIsPermitted(tid)) tid = themes.firstObject[@"id"];
            [self _activateOrDownloadThemeId:tid];
        } else {
            // 关闭完整主题，恢复原单片配置（文档 3.1 步骤 6）
            [ud setObject:@"clip" forKey:kLCUCStyle8Mode];
            if ([ud stringForKey:@"LCUC.animSelected"].length) {
                [ud setInteger:8 forKey:@"LCUC.floatStyle"];
            }
            [ud synchronize];
            [NSNotificationCenter.defaultCenter postNotificationName:@"LCUCTriggerChanged" object:nil];
            [self.tableView reloadData];
        }
    } else if (ip.section == 1) {
        if (_downloading) return;
        NSDictionary *item = [self _availablePermittedThemes][ip.row];
        [self _activateOrDownloadThemeId:item[@"id"]];
    } else if (ip.section == 2 && ip.row == 1) {
        [self _showAttributionAlert];
    }
}

- (void)_activateOrDownloadThemeId:(NSString *)tid {
    if (!LCUCThemeIsPermitted(tid) || _downloading) return;
    LCUCThemeSnapshot *snap = [LCUCSharedThemeStore() loadInstalledSnapshotForThemeId:tid error:nil];
    if (snap) {
        NSUserDefaults *ud = NSUserDefaults.standardUserDefaults;
        [ud setObject:tid forKey:kLCUCSelectedThemeId];
        [ud setObject:@"theme" forKey:kLCUCStyle8Mode];
        [ud setInteger:8 forKey:@"LCUC.floatStyle"];
        [ud synchronize];
        [NSNotificationCenter.defaultCenter postNotificationName:@"LCUCTriggerChanged" object:nil];
        [self.tableView reloadData];
        return;
    }

    _downloading = YES;
    _progressStage = @"正在连接批准的 HTTPS 下载源…";
    [self.tableView reloadData];
    __weak typeof(self) weakSelf = self;
    [LCUCSharedThemeStore() bootstrapTheme:tid progress:^(NSString *stage, NSInteger doneCount, NSInteger totalCount) {
        __strong typeof(weakSelf) self = weakSelf;
        if (!self) return;
        self->_progressStage = [NSString stringWithFormat:@"%@ (%ld/%ld)", stage, (long)doneCount, (long)totalCount];
        [self.tableView reloadData];
    } completion:^(LCUCThemeSnapshot *installedSnap, NSString *errorMsg) {
        __strong typeof(weakSelf) self = weakSelf;
        if (!self) return;
        self->_downloading = NO;
        self->_progressStage = nil;
        if (installedSnap && !errorMsg.length) {
            NSUserDefaults *ud = NSUserDefaults.standardUserDefaults;
            [ud setObject:tid forKey:kLCUCSelectedThemeId];
            [ud setObject:@"theme" forKey:kLCUCStyle8Mode];
            [ud setInteger:8 forKey:@"LCUC.floatStyle"];
            [ud synchronize];
            [NSNotificationCenter.defaultCenter postNotificationName:@"LCUCTriggerChanged" object:nil];
            [self.tableView reloadData];
            UIAlertController *ac = [UIAlertController alertControllerWithTitle:@"完整贴边主题已启用"
                                                                        message:@"贴边后可长按探头、松开收回、短点展开；其余非核心动作将在后台按当前侧自动缓存。"
                                                                 preferredStyle:UIAlertControllerStyleAlert];
            [ac addAction:[UIAlertAction actionWithTitle:@"好" style:UIAlertActionStyleDefault handler:nil]];
            [self presentViewController:ac animated:YES completion:nil];
        } else {
            [self.tableView reloadData];
            UIAlertController *ac = [UIAlertController alertControllerWithTitle:@"主题准备未完成"
                                                                        message:errorMsg ?: @"请检查网络后重试（原有形象保持不变）"
                                                                 preferredStyle:UIAlertControllerStyleAlert];
            [ac addAction:[UIAlertAction actionWithTitle:@"好" style:UIAlertActionStyleCancel handler:nil]];
            [self presentViewController:ac animated:YES completion:nil];
        }
    }];
}

- (void)_showAttributionAlert {
    NSString *cachedLic = [LCUCSharedThemeStore() licenseTextForThemeId:kLCUCThemeIdWhale version:nil];
    NSString *fallbackCredits =
        @"鲸鱼娘（Whale-chan）1.0.2 · 授权与署名\n\n"
        @"• 动画、特效与整理文字：鹿鹿（rullerzhou-afk），在有权授权范围内采用 CC BY-NC-SA 4.0（知识共享 署名-非商业性使用-相同方式共享 4.0 国际）：https://creativecommons.org/licenses/by-nc-sa/4.0/deed.zh-hans\n"
        @"• 原始参考素材署名：ZipZipPipe（https://space.bilibili.com/4168597）、上善无形（https://space.bilibili.com/4456176）\n"
        @"• 上游角色项目：https://github.com/Neko3000/deepseek-whalechan\n"
        @"• 主题来源：rullerzhou-afk/clawd-on-desk (commit f48a5cdf) & rullerzhou-afk/clawd-themes\n"
        @"• 适配说明：LCUpdateChecker 仅在非商业场景下按原样下载缓存透明 WebP 并在 iOS 窗口贴边渲染，未重编码修改原动画文件。\n"
        @"• 非官方同人声明：与 DeepSeek 无关联，未获其授权或背书。";
    UIViewController *vc = [UIViewController new];
    vc.title = @"授权与署名";
    vc.view.backgroundColor = UIColor.systemBackgroundColor;
    UITextView *tv = [[UITextView alloc] initWithFrame:vc.view.bounds];
    tv.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    tv.editable = NO;
    tv.font = [UIFont systemFontOfSize:13];
    tv.textColor = UIColor.labelColor;
    tv.textContainerInset = UIEdgeInsetsMake(16, 16, 32, 16);
    tv.text = cachedLic.length ? [NSString stringWithFormat:@"%@\n\n---\n%@", fallbackCredits, cachedLic] : fallbackCredits;
    [vc.view addSubview:tv];
    [self.navigationController pushViewController:vc animated:YES];
}

- (void)_confirmClearCache {
    unsigned long long sz = [LCUCSharedThemeStore() cachedBytesForThemeId:kLCUCThemeIdWhale];
    UIAlertController *ac = [UIAlertController alertControllerWithTitle:@"清理完整主题缓存"
                                                                message:[NSString stringWithFormat:@"当前完整主题缓存 %.1f MB（不会删除旧在线单片的 3 片段缓存）。清理后自动恢复原单片或默认形象。", sz / 1048576.0]
                                                         preferredStyle:UIAlertControllerStyleAlert];
    [ac addAction:[UIAlertAction actionWithTitle:@"清理" style:UIAlertActionStyleDestructive handler:^(UIAlertAction *a) {
        [LCUCSharedThemeStore() clearThemeCache:kLCUCThemeIdWhale];
        NSUserDefaults *ud = NSUserDefaults.standardUserDefaults;
        [ud setObject:@"clip" forKey:kLCUCStyle8Mode];
        if (![ud stringForKey:@"LCUC.animSelected"].length && [ud integerForKey:@"LCUC.floatStyle"] == 8) {
            [ud setInteger:9 forKey:@"LCUC.floatStyle"];
        }
        [ud synchronize];
        [[LCUCThemeRuntimeController shared] detachFromButton];
        [NSNotificationCenter.defaultCenter postNotificationName:@"LCUCTriggerChanged" object:nil];
        [self.tableView reloadData];
    }]];
    [ac addAction:[UIAlertAction actionWithTitle:@"取消" style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:ac animated:YES completion:nil];
}

@end
