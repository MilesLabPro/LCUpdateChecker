#pragma once
#import "LCUCThemeRuntime.h"

@interface LCUCThemeDownloadVC : UITableViewController <NSURLSessionDownloadDelegate, UISearchBarDelegate>
@property (nonatomic, copy) void (^statusChanged)(NSString *, BOOL);
@property (atomic) BOOL cancelled;
@end

@implementation LCUCThemeDownloadVC {
    NSArray<NSDictionary *> *_themes;
    NSURLSessionDataTask *_catalog;
    NSURLSessionDownloadTask *_task;
    NSDictionary *_selected;
    NSString *_destination;
    NSString *_status;
    NSString *_failure;
    NSInteger _percent;
    BOOL _installing;
    NSMutableDictionary<NSString *, UIImage *> *_previews;
    NSMutableSet<NSString *> *_previewFetches; // 已发起的预览下载（只存成功图，避免占位符当缓存卡死）
    UISegmentedControl *_sources;
    UISearchBar *_search;
    NSUInteger _catalogGeneration;
    NSInteger _page;
    NSInteger _totalPages;
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.title = @"下载主题";
    self.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemRefresh
        target:self action:@selector(_refreshCatalog)];
    _previews = [NSMutableDictionary dictionary];
    _previewFetches = [NSMutableSet set];
    _sources = [[UISegmentedControl alloc] initWithItems:@[@"Clawd 官方", @"Codex Pets"]];
    _sources.selectedSegmentIndex = 0;
    [_sources addTarget:self action:@selector(_sourceChanged) forControlEvents:UIControlEventValueChanged];
    _search = [UISearchBar new];
    _search.placeholder = @"搜索 Codex Pets";
    _search.delegate = self;
    UIView *header = [[UIView alloc] initWithFrame:CGRectMake(0, 0, self.tableView.bounds.size.width, 48)];
    _sources.translatesAutoresizingMaskIntoConstraints = NO;
    _search.translatesAutoresizingMaskIntoConstraints = NO;
    [header addSubview:_sources];
    [header addSubview:_search];
    [NSLayoutConstraint activateConstraints:@[
        [_sources.leadingAnchor constraintEqualToAnchor:header.safeAreaLayoutGuide.leadingAnchor constant:16],
        [_sources.trailingAnchor constraintEqualToAnchor:header.safeAreaLayoutGuide.trailingAnchor constant:-16],
        [_sources.topAnchor constraintEqualToAnchor:header.topAnchor constant:8],
        [_sources.heightAnchor constraintEqualToConstant:32],
        [_search.leadingAnchor constraintEqualToAnchor:header.safeAreaLayoutGuide.leadingAnchor],
        [_search.trailingAnchor constraintEqualToAnchor:header.safeAreaLayoutGuide.trailingAnchor],
        [_search.topAnchor constraintEqualToAnchor:_sources.bottomAnchor constant:4],
        [_search.heightAnchor constraintEqualToConstant:56]
    ]];
    self.tableView.tableHeaderView = header;
    [self _layoutHeaderForSource];
    [self _loadCatalog];
}

- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    [self _layoutHeaderForSource];
}

- (void)_layoutHeaderForSource {
    UIView *header = self.tableView.tableHeaderView;
    if (!header) return;
    BOOL codex = _sources.selectedSegmentIndex == 1;
    _search.hidden = !codex;
    CGSize size = CGSizeMake(self.tableView.bounds.size.width, codex ? 100 : 48);
    if (!CGSizeEqualToSize(header.bounds.size, size)) {
        header.frame = (CGRect){header.frame.origin, size};
        self.tableView.tableHeaderView = header; // 重新赋值以刷新 header 高度
    }
}

- (void)_updateStatus:(NSString *)status installed:(BOOL)installed {
    _status = status;
    if (self.statusChanged) self.statusChanged(status, installed);
    [self.tableView reloadData];
}

- (void)_loadCatalog {
    if (_catalog || _task) return;
    _failure = nil;
    BOOL codex = _sources.selectedSegmentIndex == 1;
    NSInteger page = _page + 1;
    NSUInteger generation = ++_catalogGeneration;
    NSURL *url = [NSURL URLWithString:kLCUCThemeCatalogURL];
    if (codex) {
        NSURLComponents *parts = [NSURLComponents componentsWithString:[kLCUCCodexPetsURL stringByAppendingString:@"/api/pets"]];
        parts.queryItems = @[[NSURLQueryItem queryItemWithName:@"page" value:[@(page) stringValue]],
            [NSURLQueryItem queryItemWithName:@"pageSize" value:@"20"], [NSURLQueryItem queryItemWithName:@"sort" value:@"new"],
            [NSURLQueryItem queryItemWithName:@"q" value:_search.text ?: @""]];
        url = parts.URL;
    }
    __weak typeof(self) weakSelf = self;
    _catalog = [NSURLSession.sharedSession dataTaskWithURL:url
        completionHandler:^(NSData *data, NSURLResponse *response, NSError *error) {
        BOOL ok = [(NSHTTPURLResponse *)response statusCode] == 200;
        NSDictionary *parsed = ok && codex ? LCUCParseCodexPage(data) : nil;
        NSArray *themes = codex ? parsed[@"entries"] : (ok ? LCUCParseThemeCatalog(data) : nil);
        if (codex && [parsed[@"page"] integerValue] != page) themes = nil;
        dispatch_async(dispatch_get_main_queue(), ^{
            __strong typeof(weakSelf) self = weakSelf;
            if (!self || generation != self->_catalogGeneration) return;
            self->_catalog = nil;
            if (themes) {
                NSMutableArray *merged = [self->_themes mutableCopy] ?: [NSMutableArray array];
                for (NSDictionary *entry in themes) if (![[merged valueForKey:@"id"] containsObject:entry[@"id"]]) [merged addObject:entry];
                self->_themes = merged;
                self->_page = page;
                self->_totalPages = codex ? [parsed[@"totalPages"] integerValue] : 1;
            } else self->_failure = error.localizedDescription ?: @"无法读取目录，请稍后重试。";
            [self _updateStatus:themes ? [NSString stringWithFormat:@"%@ · %lu 个", codex ? @"Codex Pets" : @"Clawd 官方", (unsigned long)self->_themes.count] : @"目录不可用" installed:NO];
        });
    }];
    [self _updateStatus:@"正在获取目录…" installed:NO];
    [_catalog resume];
}

- (void)_sourceChanged {
    if (_task) return;
    [_catalog cancel];
    _catalog = nil;
    _catalogGeneration++;
    [self _layoutHeaderForSource];
    [_search resignFirstResponder];
    [self.tableView setContentOffset:CGPointMake(0, -self.tableView.adjustedContentInset.top) animated:NO];
    [self _refreshCatalog];
}

- (void)searchBarSearchButtonClicked:(UISearchBar *)searchBar {
    [searchBar resignFirstResponder];
    if (_task) return;
    [_catalog cancel];
    _catalog = nil;
    _catalogGeneration++;
    [self _refreshCatalog];
}

- (void)_refreshCatalog {
    if (_task || _catalog) return;
    [_previews removeAllObjects];
    [_previewFetches removeAllObjects];
    _themes = nil;
    _page = _totalPages = 0;
    [self _loadCatalog];
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
    return MAX(1, _themes.count) + (_page < _totalPages ? 1 : 0);
}

- (NSString *)tableView:(UITableView *)tableView titleForHeaderInSection:(NSInteger)section {
    return _status;
}

- (NSString *)tableView:(UITableView *)tableView titleForFooterInSection:(NSInteger)section {
    return _failure ?: (_sources.selectedSegmentIndex == 1 ? @"codex-pets.net · 默认新上架。搜索后按键盘「搜索」，点末行加载更多。作品条款请查看作者页面。" : @"Clawd 官方目录 · 下载后返回「宠物形象」启用。");
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)index {
    UITableViewCell *cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleSubtitle reuseIdentifier:nil];
    if (!_themes.count) {
        cell.textLabel.text = _catalog ? @"正在连接…" : (_failure ? @"重试" : @"未找到宠物，点此刷新");
        return cell;
    }
    if (index.row == _themes.count) { cell.textLabel.text = _catalog ? @"加载中…" : @"加载更多"; return cell; }
    NSDictionary *entry = _themes[index.row];
    NSString *size = [NSByteCountFormatter stringFromByteCount:[entry[@"bytes"] longLongValue] countStyle:NSByteCountFormatterCountStyleFile];
    UIListContentConfiguration *content = UIListContentConfiguration.subtitleCellConfiguration;
    content.text = [entry[@"codex"] boolValue] ? entry[@"name"] : [NSString stringWithFormat:@"%@  v%@", entry[@"name"], entry[@"version"]];
    content.secondaryText = [entry[@"codex"] boolValue] ? entry[@"license"] : [NSString stringWithFormat:@"%@ · %@", size, entry[@"license"]];
    content.secondaryTextProperties.numberOfLines = 0;
    content.imageProperties.reservedLayoutSize = CGSizeMake(48, 48);
    content.imageProperties.maximumSize = CGSizeMake(48, 48);
    content.image = _previews[entry[@"id"]] ?: [UIImage systemImageNamed:@"pawprint.fill"];
    cell.contentConfiguration = content;
    if (_selected == entry) {
        UIProgressView *progress = [[UIProgressView alloc] initWithProgressViewStyle:UIProgressViewStyleDefault];
        progress.frame = CGRectMake(0, 0, 68, 2);
        progress.progress = _percent / 100.0;
        cell.accessoryView = progress;
    }
    NSString *pid = entry[@"id"];
    if (!_previews[pid] && [entry[@"preview"] length] && ![_previewFetches containsObject:pid]) {
        [_previewFetches addObject:pid];
        __weak typeof(self) weakSelf = self;
        NSString *previewURLString = entry[@"preview"];
        [[NSURLSession.sharedSession dataTaskWithURL:[NSURL URLWithString:previewURLString]
            completionHandler:^(NSData *data, NSURLResponse *response, NSError *error) {
            UIImage *preview = nil;
            if (data.length && data.length <= 2 * 1024 * 1024) {
                CGImageRef frame = LCUCThemeCopyFirstFrame(data, @"webp", 144, NULL);
                if (frame) { preview = [UIImage imageWithCGImage:frame]; CGImageRelease(frame); }
            }
            dispatch_async(dispatch_get_main_queue(), ^{
                __strong typeof(weakSelf) self = weakSelf;
                if (!self) return;
                [self->_previewFetches removeObject:pid];
                if (!preview) return;
                self->_previews[pid] = preview;
                // 只刷新还显示这行的 cell（同一条目可能出现在多处/已滚出屏）
                for (NSIndexPath *ip in [self.tableView indexPathsForVisibleRows]) {
                    if (ip.row < (NSInteger)self->_themes.count) {
                        NSDictionary *visible = self->_themes[ip.row];
                        if ([visible[@"id"] isEqual:pid]) [self.tableView reloadRowsAtIndexPaths:@[ip] withRowAnimation:UITableViewRowAnimationNone];
                    }
                }
            });
        }] resume];
    }
    return cell;
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)index {
    [tableView deselectRowAtIndexPath:index animated:YES];
    if (!_themes.count) { [self _loadCatalog]; return; }
    if (_task) return;
    if (index.row == _themes.count) { [self _loadCatalog]; return; }
    [_search resignFirstResponder];
    NSDictionary *entry = _themes[index.row];
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
    NSString *folder = LCUCThemeDirectory();
    NSFileManager *manager = NSFileManager.defaultManager;
    if ([folder isEqual:@"pets"] && ![store directoryPath:folder]) {
        [manager createDirectoryAtPath:[store.documentsDirectory stringByAppendingPathComponent:folder]
           withIntermediateDirectories:YES attributes:nil error:NULL];
    }
    _destination = [store directoryPath:folder];
    if (!_destination || ![manager isWritableFileAtPath:_destination]) {
        [self _finish:@"请在「存储」中选择可写的主题目录。" installed:NO];
        return;
    }
    if ([manager fileExistsAtPath:[_destination stringByAppendingPathComponent:entry[@"id"]]]) {
        [self _finish:@"主题目录中已有同名文件夹。请先移走原文件夹，再重新下载。" installed:NO];
        return;
    }
    self.cancelled = NO;
    _sources.enabled = NO;
    _search.userInteractionEnabled = NO;
    _selected = entry;
    _percent = 0;
    _failure = nil;
    NSURLSessionConfiguration *config = NSURLSessionConfiguration.ephemeralSessionConfiguration;
    config.timeoutIntervalForRequest = 45;
    config.timeoutIntervalForResource = 1800;
    NSURLSession *session = [NSURLSession sessionWithConfiguration:config delegate:self delegateQueue:NSOperationQueue.mainQueue];
    _task = [session downloadTaskWithURL:[NSURL URLWithString:entry[@"url"]]];
    self.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc] initWithTitle:@"取消下载"
        style:UIBarButtonItemStylePlain target:self action:@selector(_cancel)];
    [self _updateStatus:@"下载中 0%" installed:NO];
    [_task resume];
    [session finishTasksAndInvalidate];
}

- (void)_cancel {
    self.cancelled = YES;
    self.navigationItem.rightBarButtonItem.enabled = NO;
    [_task cancel];
}

- (void)_finish:(NSString *)failure installed:(BOOL)installed {
    self.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemRefresh
        target:self action:@selector(_refreshCatalog)];
    _failure = failure;
    _task = nil;
    _selected = nil;
    _installing = NO;
    _sources.enabled = YES;
    _search.userInteractionEnabled = YES;
    [self _updateStatus:installed ? @"下载完成" : (failure ? @"下载失败" : @"已取消") installed:installed];
    if (failure && self.viewIfLoaded.window && !self.presentedViewController) {
        UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"下载失败" message:failure preferredStyle:UIAlertControllerStyleAlert];
        [alert addAction:[UIAlertAction actionWithTitle:@"好" style:UIAlertActionStyleDefault handler:nil]];
        [self presentViewController:alert animated:YES completion:nil];
    }
}

- (void)URLSession:(NSURLSession *)session downloadTask:(NSURLSessionDownloadTask *)task
    didWriteData:(int64_t)delta totalBytesWritten:(int64_t)total totalBytesExpectedToWrite:(int64_t)expected {
    if (task != _task || self.cancelled) return;
    BOOL codex = [_selected[@"codex"] boolValue];
    int64_t limit = codex ? 20 * 1024 * 1024 : [_selected[@"bytes"] longLongValue];
    int64_t bytes = codex ? expected : limit;
    if (total > limit || expected > limit) {
        [task cancel];
        [self _finish:@"文件大小与目录不符，请刷新目录后重试。" installed:NO];
        return;
    }
    NSInteger percent = bytes > 0 ? total * 100 / bytes : 0;
    if (bytes > 0 && percent == _percent) return;
    _percent = percent;
    _status = bytes > 0 ? [NSString stringWithFormat:@"%@ · %ld%%", _selected[@"name"], (long)percent] :
        [NSString stringWithFormat:@"已下载 %.1f MB", total / 1048576.0];
    if (self.statusChanged) self.statusChanged(_status, NO);
    [self.tableView headerViewForSection:0].textLabel.text = _status;
    NSIndexPath *index = [NSIndexPath indexPathForRow:[_themes indexOfObjectIdenticalTo:_selected] inSection:0];
    UIProgressView *progress = (UIProgressView *)[self.tableView cellForRowAtIndexPath:index].accessoryView;
    progress.progress = percent / 100.0;
}

- (void)URLSession:(NSURLSession *)session downloadTask:(NSURLSessionDownloadTask *)task didFinishDownloadingToURL:(NSURL *)location {
    if (task != _task) return;
    if (self.cancelled) { [self _finish:nil installed:NO]; return; }
    NSInteger code = [(NSHTTPURLResponse *)task.response statusCode];
    if (code != 200) {
        [self _finish:[NSString stringWithFormat:@"下载服务器返回 HTTP %ld。", (long)code] installed:NO];
        return;
    }
    NSURL *zip = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString]];
    NSError *moveError = nil;
    if (![NSFileManager.defaultManager moveItemAtURL:location toURL:zip error:&moveError]) {
        [self _finish:moveError.localizedDescription installed:NO];
        return;
    }
    _installing = YES;
    [self _updateStatus:@"校验并解压中…" installed:NO];
    NSString *directory = _destination;
    NSDictionary *entry = _selected;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        NSError *error = nil;
        BOOL ok = LCUCInstallThemeArchive(zip, directory, entry, ^BOOL{ return self.cancelled; }, &error);
        [NSFileManager.defaultManager removeItemAtURL:zip error:NULL];
        dispatch_async(dispatch_get_main_queue(), ^{
            [self _finish:ok || self.cancelled ? nil : (error.localizedDescription ?: @"主题解压失败。") installed:ok];
        });
    });
}

- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task didCompleteWithError:(NSError *)error {
    if (task != _task || _installing) return;
    [self _finish:self.cancelled ? nil : (error.localizedDescription ?: @"下载中断，请重试。") installed:NO];
}
@end
