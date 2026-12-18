#pragma once
#import "LCUCThemeRuntime.h"

@interface LCUCThemeDownloadVC : UITableViewController <NSURLSessionDownloadDelegate>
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
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.title = @"下载主题";
    self.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemRefresh
        target:self action:@selector(_refreshCatalog)];
    _previews = [NSMutableDictionary dictionary];
    [self _loadCatalog];
}

- (void)_updateStatus:(NSString *)status installed:(BOOL)installed {
    _status = status;
    if (self.statusChanged) self.statusChanged(status, installed);
    [self.tableView reloadData];
}

- (void)_loadCatalog {
    if (_catalog || _task) return;
    _failure = nil;
    __weak typeof(self) weakSelf = self;
    _catalog = [NSURLSession.sharedSession dataTaskWithURL:[NSURL URLWithString:kLCUCThemeCatalogURL]
        completionHandler:^(NSData *data, NSURLResponse *response, NSError *error) {
        NSArray *themes = [(NSHTTPURLResponse *)response statusCode] == 200 ? LCUCParseThemeCatalog(data) : nil;
        dispatch_async(dispatch_get_main_queue(), ^{
            __strong typeof(weakSelf) self = weakSelf;
            if (!self) return;
            self->_catalog = nil;
            self->_themes = themes;
            if (!themes.count) self->_failure = error.localizedDescription ?: @"无法读取官方主题目录，请稍后重试。";
            [self _updateStatus:themes.count ? [NSString stringWithFormat:@"官方目录 · %lu 个主题", (unsigned long)themes.count] : @"目录不可用" installed:NO];
        });
    }];
    [self _updateStatus:@"正在获取目录…" installed:NO];
    [_catalog resume];
}

- (void)_refreshCatalog {
    if (_task || _catalog) return;
    [_previews removeAllObjects];
    _themes = nil;
    [self _loadCatalog];
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
    return MAX(1, _themes.count);
}

- (NSString *)tableView:(UITableView *)tableView titleForHeaderInSection:(NSInteger)section {
    return _status;
}

- (NSString *)tableView:(UITableView *)tableView titleForFooterInSection:(NSInteger)section {
    return _failure ?: @"点选主题下载到当前主题目录。下载后返回「宠物形象」启用。仅支持带贴边模式的 PNG、APNG 或 WebP 主题。";
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)index {
    UITableViewCell *cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleSubtitle reuseIdentifier:nil];
    if (!_themes.count) {
        cell.textLabel.text = _catalog ? @"正在连接…" : @"重试";
        return cell;
    }
    NSDictionary *entry = _themes[index.row];
    NSString *size = [NSByteCountFormatter stringFromByteCount:[entry[@"bytes"] longLongValue] countStyle:NSByteCountFormatterCountStyleFile];
    UIListContentConfiguration *content = UIListContentConfiguration.subtitleCellConfiguration;
    content.text = [NSString stringWithFormat:@"%@  v%@", entry[@"name"], entry[@"version"]];
    content.secondaryText = [NSString stringWithFormat:@"%@ · %@", size, entry[@"license"]];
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
    if (!_previews[entry[@"id"]] && [entry[@"preview"] length]) {
        __weak UITableViewCell *target = cell;
        __weak typeof(self) weakSelf = self;
        _previews[entry[@"id"]] = content.image;
        [[NSURLSession.sharedSession dataTaskWithURL:[NSURL URLWithString:entry[@"preview"]]
            completionHandler:^(NSData *data, NSURLResponse *response, NSError *error) {
            if (!data.length || data.length > 2 * 1024 * 1024) return;
            CGImageRef frame = LCUCThemeCopyFirstFrame(data, @"webp", 144, NULL);
            if (!frame) return;
            UIImage *preview = [UIImage imageWithCGImage:frame];
            CGImageRelease(frame);
            dispatch_async(dispatch_get_main_queue(), ^{
                __strong typeof(weakSelf) self = weakSelf;
                if (!self) return;
                self->_previews[entry[@"id"]] = preview;
                content.image = preview;
                target.contentConfiguration = content;
            });
        }] resume];
    }
    return cell;
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)index {
    [tableView deselectRowAtIndexPath:index animated:YES];
    if (!_themes.count) { [self _loadCatalog]; return; }
    if (_task) return;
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
    int64_t bytes = [_selected[@"bytes"] longLongValue];
    if (total > bytes || expected > bytes) {
        [task cancel];
        [self _finish:@"文件大小与目录不符，请刷新目录后重试。" installed:NO];
        return;
    }
    NSInteger percent = total * 100 / bytes;
    if (percent == _percent) return;
    _percent = percent;
    _status = [NSString stringWithFormat:@"%@ · %ld%%", _selected[@"name"], (long)percent];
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
