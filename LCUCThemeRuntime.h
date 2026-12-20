#pragma once
// LCUCThemeUI.h — iOS 悬浮按钮主题控制器（唯一拥有位置与动画）+ 样式 8 完整主题设置页与署名页
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import "LCUCThemeResource.h"

static NSString *const kLCUCStyle8Mode      = @"LCUC.style8Mode";
static NSString *const kLCUCSelectedThemeId = @"LCUC.selectedThemeId"; // @"whale-chan" | @"hash-sage"
static NSString *const kLCUCThemeAutoPeek   = @"LCUC.themeAutoPeek";   // 旧周期探头开关（迁移用）
static NSString *const kFloatPeekInterval   = @"LCUC.floatPeekInterval"; // 探头间隔秒：0=不探头，1~30=每 N 秒探头

static inline double LCUCNowMs(void) {
    return CACurrentMediaTime() * 1000.0;
}

static NSString *const kLCUCThemeCacheFolder = @"LCUC.theme.cacheFolder";
static NSString *const kLCUCThemeDirectory = @"LCUC.theme.directory";
static NSString *const kLCUCThemeFolder = @"LCUC.theme.manualFolder";
static NSString *const kLCUCThemeDirectoryBookmark = @"LCUC.theme.directory.bookmark";
static NSString *const kLCUCThemeCacheBookmark = @"LCUC.theme.cacheFolder.bookmark";
static NSString *const kLCUCActivityFrequencyKey = @"LCUC.theme.activityFrequency";
static LCUCThemeCacheStore *LCUCThemeStore;
static void LCUCNotifyThemeCacheFallback(void);

static BOOL LCUCPathIsDirectoryAndUsable(NSString *path, BOOL writable) {
    NSDictionary *attrs = [NSFileManager.defaultManager attributesOfItemAtPath:path error:NULL];
    if (![attrs.fileType isEqual:NSFileTypeDirectory] || ![NSFileManager.defaultManager isReadableFileAtPath:path]) return NO;
    return !writable || [NSFileManager.defaultManager isWritableFileAtPath:path];
}

static BOOL LCUCPathIsInsideDocuments(NSString *path) {
    NSString *docs = LCUCDocuments().stringByStandardizingPath;
    NSString *candidate = path.stringByStandardizingPath;
    return [candidate isEqual:docs] || [candidate hasPrefix:[docs stringByAppendingString:@"/"]];
}

// 已 startAccessing 的书签 URL 按 key 登记：同路径不重复 start，换路径先 stop 旧的。
// 旧版每次解析都 start 永不 stop，作用域计数只增不减、换文件夹后旧目录权限泄漏。
static NSMutableDictionary<NSString *, NSURL *> *LCUCScopedURLs(void) {
    static NSMutableDictionary *urls; static dispatch_once_t once;
    dispatch_once(&once, ^{ urls = [NSMutableDictionary dictionary]; });
    return urls;
}
static NSString *LCUCResolveScopedPath(NSString *path, NSString *bookmarkKey, BOOL writable) {
    if (!path.length) return nil;
    if (!path.isAbsolutePath) return path;
    id bookmarkValue = LCUCSharedOrUDValue(bookmarkKey); // guest 无本体书签，走共享表
    NSData *bookmark = [bookmarkValue isKindOfClass:NSData.class] ? bookmarkValue : nil;
    if (bookmark.length) {
        BOOL stale = NO;
        NSURL *url = [NSURL URLByResolvingBookmarkData:bookmark options:0
                                          relativeToURL:nil bookmarkDataIsStale:&stale error:NULL];
        if (url) {
            NSURL *held = LCUCScopedURLs()[bookmarkKey];
            BOOL alreadyHeld = held && [held.path isEqual:url.path];
            BOOL started = alreadyHeld || [url startAccessingSecurityScopedResource];
            if (started && LCUCPathIsDirectoryAndUsable(url.path, writable)) {
                if (!alreadyHeld) {
                    if (held) [held stopAccessingSecurityScopedResource];
                    LCUCScopedURLs()[bookmarkKey] = url;
                }
                if (stale) {
                    NSData *fresh = [url bookmarkDataWithOptions:0
                                  includingResourceValuesForKeys:nil relativeToURL:nil error:NULL];
                    if (fresh) [UD() setObject:fresh forKey:bookmarkKey];
                }
                return url.path;
            }
            if (started && !alreadyHeld) [url stopAccessingSecurityScopedResource];
        }
    }
    return LCUCPathIsDirectoryAndUsable(path, writable) ? path : nil;
}

static NSString *LCUCThemeDirectory(void) {
    NSString *saved = LCUCSharedOrUDString(kLCUCThemeDirectory);
    if (!saved.length) return LCUCDefaultPetsRelative();
    NSString *resolved = LCUCResolveScopedPath(saved, kLCUCThemeDirectoryBookmark, NO);
    if (resolved.length) return resolved;
    // 暂时不可达（外置盘未挂/权限抖动）只回退默认，绝不永久清指定文件夹设置
    return LCUCDefaultPetsRelative();
}

static LCUCThemeCacheStore *LCUCNewThemeStore(NSString *path) {
    LCUCThemeCacheStore *store = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:path];
    store.documentsDirectory = LCUCDocuments();
    return store;
}

static LCUCThemeCacheStore *LCUCOpenThemeStore(NSString *path) {
    LCUCThemeCacheStore *store = LCUCNewThemeStore(path);
    NSString *saved = LCUCSharedOrUDString(kLCUCThemeFolder);
    if (saved.length && LCUCThemeFolderInRoots(saved, LCUCThemeDirectory()))
        [store selectLocalFolder:saved];
    return store;
}

static BOOL LCUCSetThemeFolderURL(NSURL *url, BOOL cache) {
    if (!url.isFileURL || !url.path.length) return NO;
    BOOL scoped = [url startAccessingSecurityScopedResource];
    @try {
        NSString *path = url.path.stringByStandardizingPath;
        // 指定文件夹必须可写：下载动画/主题都落到这里再使用，只读目录等于没作用
        if (!LCUCPathIsDirectoryAndUsable(path, YES)) return NO;
        // 统一存绝对路径+书签。旧版 Documents 内子文件夹存相对路径，缓存校验拒绝带斜杠的
        // 相对路径，指定子文件夹静默失败——这正是「指定了没作用」的原因之一。
        NSString *value = path;
        NSData *bookmark = [url bookmarkDataWithOptions:0 includingResourceValuesForKeys:nil relativeToURL:nil error:NULL];
        if (!bookmark.length && !LCUCPathIsInsideDocuments(path)) return NO;
        NSString *key = cache ? kLCUCThemeCacheFolder : kLCUCThemeDirectory;
        NSString *bookmarkKey = cache ? kLCUCThemeCacheBookmark : kLCUCThemeDirectoryBookmark;
        if (bookmark) [UD() setObject:bookmark forKey:bookmarkKey];
        else [UD() removeObjectForKey:bookmarkKey];
        [UD() setObject:value forKey:key];
        return YES;
    } @finally {
        if (scoped) [url stopAccessingSecurityScopedResource];
    }
}
// 指定下载文件夹（统一）：单选动画、Codex 主题、主题缓存全部下载到该文件夹并从该文件夹使用。
static BOOL LCUCSetDownloadFolderURL(NSURL *url) {
    // 两键同写：旧版分两次写，第二次失败会留 cache/dir 不一致的半套设置
    if (!url.isFileURL || !url.path.length) return NO;
    BOOL scoped = [url startAccessingSecurityScopedResource];
    @try {
        NSString *path = url.path.stringByStandardizingPath;
        if (!LCUCPathIsDirectoryAndUsable(path, YES)) return NO;
        NSData *bookmark = [url bookmarkDataWithOptions:0 includingResourceValuesForKeys:nil relativeToURL:nil error:NULL];
        if (!bookmark.length && !LCUCPathIsInsideDocuments(path)) return NO;
        for (NSString *key in @[kLCUCThemeCacheFolder, kLCUCThemeDirectory])
            [UD() setObject:path forKey:key];
        for (NSString *key in @[kLCUCThemeCacheBookmark, kLCUCThemeDirectoryBookmark]) {
            if (bookmark) [UD() setObject:bookmark forKey:key];
            else [UD() removeObjectForKey:key];
        }
        [UD() synchronize];
        return YES;
    } @finally {
        if (scoped) [url stopAccessingSecurityScopedResource];
    }
}
static NSString *LCUCDownloadFolderPath(void) {
    NSString *cache = LCUCSharedOrUDString(kLCUCThemeCacheFolder);
    if (cache.length && cache.isAbsolutePath) {
        NSString *resolved = LCUCResolveScopedPath(cache, kLCUCThemeCacheBookmark, YES);
        if (resolved.length) return resolved;
    }
    NSString *dir = LCUCSharedOrUDString(kLCUCThemeDirectory);
    if (dir.length && dir.isAbsolutePath) {
        NSString *resolved = LCUCResolveScopedPath(dir, kLCUCThemeDirectoryBookmark, YES);
        if (resolved.length) return resolved;
    }
    return nil;
}
static LCUCThemeCacheStore *LCUCSharedThemeStore(void) {
    @synchronized (LCUCThemeCacheStore.class) {
        NSString *name = LCUCSharedOrUDString(kLCUCThemeCacheFolder);
        if (name.length) {
            NSString *docs = LCUCDocuments();
            NSString *path = name.isAbsolutePath ? LCUCResolveScopedPath(name, kLCUCThemeCacheBookmark, YES) :
                             LCUCThemeCachePath(docs, name, NO);
            if (path) {
                if (![LCUCThemeStore.animCacheRootDir isEqualToString:path])
                    LCUCThemeStore = LCUCOpenThemeStore(path);
                return LCUCThemeStore;
            }
            // 暂时不可达只回退默认 store，保留指定文件夹设置待其恢复；
            // 已在默认 store 时不重复弹 fallback 提示
            BOOL alreadyDefault = LCUCThemeStore &&
                [LCUCThemeStore.animCacheRootDir isEqual:LCUCAnimCacheRoot(LCUCDocuments())];
            if (!alreadyDefault) {
                LCUCThemeStore = LCUCOpenThemeStore(nil);
                dispatch_async(dispatch_get_main_queue(), ^{ LCUCNotifyThemeCacheFallback(); });
            }
            return LCUCThemeStore;
        }
        if (!LCUCThemeStore || ![LCUCThemeStore.animCacheRootDir isEqual:LCUCAnimCacheRoot(LCUCDocuments())])
            LCUCThemeStore = LCUCOpenThemeStore(nil);
        return LCUCThemeStore;
    }
}

static void LCUCSaveThemeSelection(NSUserDefaults *defaults, LCUCThemeSnapshot *snapshot, NSString *folder) {
    [defaults setObject:folder ?: @"" forKey:kLCUCThemeFolder];
    [defaults removeObjectForKey:@"LCUC.theme.selectedFolder"];
    [defaults setObject:snapshot.themeId forKey:kLCUCSelectedThemeId];
    [defaults setObject:@"theme" forKey:kLCUCStyle8Mode];
    [defaults setInteger:8 forKey:@"LCUC.floatStyle"];
}

static inline NSString *LCUCSelectedPermittedThemeId(void) {
    // 共享表优先：guest 只读 UD 时 mode/tid 恒空，贴边主题永远加载不到
    NSString *mode = LCUCSharedOrUDString(kLCUCStyle8Mode);
    if (![mode isEqualToString:@"theme"]) return nil;
    NSString *tid = LCUCSharedOrUDString(kLCUCSelectedThemeId);
    if (!tid.length || !LCUCThemeIsPermitted(tid)) return nil;
    NSString *folder = LCUCSharedOrUDString(kLCUCThemeFolder);
    if (!folder && LCUCSharedOrUDString(@"LCUC.theme.selectedFolder").length) return nil;
    if (folder.length && (!LCUCThemeFolderInRoots(folder, LCUCThemeDirectory()) ||
                          ![folder isEqual:LCUCSharedThemeStore().localEntry[@"folder"]])) return nil;
    return tid;
}

static inline NSTimeInterval FloatPeekInterval(void) {
    id v = LCUCSharedValue(kFloatPeekInterval) ?: [UD() objectForKey:kFloatPeekInterval];
    if ([v isKindOfClass:NSNumber.class]) {
        double d = [v doubleValue];
        return d < 0.5 ? 0 : MIN(30, d); // 最左=不探头，避免看视频时跳出来
    }
    // 默认每 5 秒探头；旧版明确关过探头则保持不探头
    id legacy = LCUCSharedValue(kLCUCThemeAutoPeek) ?: [UD() objectForKey:kLCUCThemeAutoPeek];
    return ([legacy isKindOfClass:NSNumber.class] && ![legacy boolValue]) ? 0 : 5; // 默认每 5 秒探头
}
static inline BOOL LCUCThemePeriodicPeekOn(void) { return FloatPeekInterval() > 0; }

// ---------- 完整主题悬浮按钮运行时控制器 ----------
@interface LCUCThemeRuntimeController : NSObject {
    __weak UIButton *_button;
    __weak UIImageView *_imageView;
    UILabel *_errorBadge;
    NSTimer *_deadlineTimer;
    CADisplayLink *_frameLink;

    LCUCThemeRollingClip *_currentClip;
    NSString *_currentClipFile;
    double _currentClipStartMs;
    NSUInteger _currentFrameIdx;
    BOOL _currentClipIsOneShot;
    NSMutableDictionary<NSString *, NSNumber *> *_knownClipDurationsMs;
    CGPoint _dragStartCenter;
    BOOL _hasAnyUpdateDot;
    BOOL _urgentRedGlow;
    LCUCThemeSnapshot *_activeSnapshot;
    LCUCThemeCacheStore *_activeStore;
    LCUCThemeStateMachine *_stateMachine;
    LCUCThemeDisplayDecision *_lastDecision;
    BOOL _isControllingButton;
    BOOL _suspendedForSettings;
    CGRect _activeHitRectInButton;
}
@property (readonly) LCUCThemeSnapshot *activeSnapshot;
@property (readonly) LCUCThemeStateMachine *stateMachine;
@property (readonly) LCUCThemeDisplayDecision *lastDecision;
@property (readonly) BOOL isControllingButton;
@property (readonly) CGRect activeHitRectInButton;

+ (instancetype)shared;

// 判断当前是否应当由完整主题控制器唯一接管悬浮按钮
- (BOOL)shouldOwnFloatButtonForStyle:(NSInteger)floatStyle;

// 绑定/解绑按钮与图像视图
- (void)attachToButton:(UIButton *)btn imageView:(UIImageView *)imageView onLeft:(BOOL)onLeft isChecking:(BOOL)checking;
- (void)detachFromButton;

// 事件入口
- (void)syncParametersWithFloatSize:(CGFloat)sz
                          dockAlpha:(CGFloat)alpha
                       dockDelaySec:(NSTimeInterval)dockDelay
                             redraw:(BOOL)redraw;
- (void)handleWindowGeometryChanged;
- (void)noteCheckingState:(BOOL)checking;
- (void)noteCheckBatchCompleted:(NSUInteger)batchId
                  hasNewUpdates:(BOOL)hasNewUpdates
                       hadError:(BOOL)hadError
                  stillChecking:(BOOL)stillChecking
                hasAnyUpdateDot:(BOOL)hasAnyUpdate
               hasUrgentRedGlow:(BOOL)urgentRed;
- (void)updatePersistentBadgeHasAnyUpdate:(BOOL)hasAnyUpdate urgentRed:(BOOL)urgentRed;

- (UIWindow *)_hostWindow;
- (CGFloat)_clampCenterY:(CGFloat)y forCanvasHeight:(CGFloat)h;
- (void)_syncMachineWindowMetrics;
- (void)_refreshBadgesAndGlow;
@end

@interface LCUCThemeRuntimeController (LCUCRenderAndGesture)
- (void)_applyDecision:(LCUCThemeDisplayDecision *)dec;
- (void)handleTapReaction:(NSString *)name openSettings:(dispatch_block_t)openSettings;
- (void)handleHoldPressBegan;
- (void)handleHoldPressEnded;
- (void)handlePan:(UIPanGestureRecognizer *)gr inWindow:(UIWindow *)w clampYBlock:(CGFloat (^)(CGFloat y, CGFloat h))clampY;
- (void)handleDidEnterBackground;
- (void)suspendForSettings;
- (void)resumeAfterSettings;
- (void)handleDidBecomeActiveWithChecking:(BOOL)checking;
@end

@implementation LCUCThemeRuntimeController

+ (instancetype)shared {
    static LCUCThemeRuntimeController *inst;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ inst = [self new]; });
    return inst;
}

- (instancetype)init {
    if ((self = [super init])) {
        _knownClipDurationsMs = [NSMutableDictionary dictionary];
        [NSNotificationCenter.defaultCenter addObserver:self
                                               selector:@selector(_onMemoryWarning)
                                                   name:UIApplicationDidReceiveMemoryWarningNotification
                                                 object:nil];
    }
    return self;
}

- (void)_onMemoryWarning {
    if (_currentClip) {
        [_currentClip purgeNonCurrentFramesExceptIndex:_currentFrameIdx];
    }
    // 磁盘若同时紧张，清理非核心可再下载资产
    if (_activeSnapshot) {
        NSSet *prot = _currentClipFile.length ? [NSSet setWithObject:_currentClipFile] : nil;
        [LCUCSharedThemeStore() evictNonCoreAssetsForSnapshot:_activeSnapshot protectedFiles:prot];
    }
}

- (BOOL)_ensureSnapshotLoaded {
    NSString *tid = LCUCSelectedPermittedThemeId();
    if (!tid.length) {
        _activeSnapshot = nil;
        _stateMachine = nil;
        return NO;
    }
    LCUCThemeCacheStore *store = LCUCSharedThemeStore();
    NSString *activeVer = [store activeVersionForThemeId:tid];
    if (_activeStore == store && (!store.localEntry || store.localEntry[@"snapshot"] == _activeSnapshot) &&
        [_activeSnapshot.themeId isEqualToString:tid] &&
        [_activeSnapshot.version isEqualToString:activeVer]) {
        return YES;
    }
    LCUCThemeSnapshot *snap = [store loadInstalledSnapshotForThemeId:tid error:NULL];
    if (!snap) {
        _activeSnapshot = nil;
        _stateMachine = nil;
        return NO;
    }
    _activeStore = store;
    _activeSnapshot = snap;
    _currentClipFile = nil;
    [_knownClipDurationsMs removeAllObjects];
    double now = LCUCNowMs();
    if (_stateMachine) {
        [_stateMachine replaceSnapshot:snap nowMs:now];
    } else {
        _stateMachine = [[LCUCThemeStateMachine alloc] initWithSnapshot:snap nowMs:now];
    }
    __weak typeof(self) weakSelf = self;
    _stateMachine.assetReadyLookup = ^BOOL(NSString *fn) {
        __strong typeof(weakSelf) self = weakSelf;
        if (!self || !self->_activeSnapshot) return NO;
        return [self->_activeStore isAssetReady:fn
                                            themeId:self->_activeSnapshot.themeId
                                            version:self->_activeSnapshot.version];
    };
    _stateMachine.clipDurationMsLookup = ^double(NSString *fn) {
        __strong typeof(weakSelf) self = weakSelf;
        if (!self) return 0.0;
        NSNumber *hit = self->_knownClipDurationsMs[fn];
        if (hit) return hit.doubleValue;
        if (!self->_activeSnapshot) return 0.0;
        NSString *p = [self->_activeStore assetPathForFile:fn
                                                       themeId:self->_activeSnapshot.themeId
                                                       version:self->_activeSnapshot.version];
        if (!p || ![NSFileManager.defaultManager fileExistsAtPath:p]) return 0.0;
        LCUCThemeRollingClip *probe = LCUCOpenThemeClip(p, fn, 128);
        if (probe && probe.totalDurationMs > 0) {
            self->_knownClipDurationsMs[fn] = @(probe.totalDurationMs);
            return probe.totalDurationMs;
        }
        return 0.0;
    };
    return YES;
}

- (BOOL)shouldOwnFloatButtonForStyle:(NSInteger)floatStyle {
    if (floatStyle != 8) return NO;
    return [self _ensureSnapshotLoaded];
}

- (void)attachToButton:(UIButton *)btn imageView:(UIImageView *)imageView onLeft:(BOOL)onLeft isChecking:(BOOL)checking {
    if (!btn || !imageView || ![self _ensureSnapshotLoaded]) return;
    _button = btn;
    _imageView = imageView;
    _isControllingButton = YES;
    [self _syncMachineWindowMetrics];
    double now = LCUCNowMs();
    if (_stateMachine.onLeft != onLeft) {
        [_stateMachine endDragToLeft:onLeft alreadyNearEdge:YES nowMs:now];
    }
    [_stateMachine setChecking:checking nowMs:now];
    [LCUCSharedThemeStore() prefetchForSnapshot:_activeSnapshot onLeft:onLeft];
    // 进入时直接收起贴边，不做展开过渡
    [self _applyDecision:[_stateMachine dockOnEnterAtMs:now]];
}

- (void)detachFromButton {
    _isControllingButton = NO;
    _activeStore = nil;
    [_deadlineTimer invalidate]; _deadlineTimer = nil;
    [_frameLink invalidate]; _frameLink = nil;
    _currentClip = nil;
    _currentClipFile = nil;
    _lastDecision = nil;
    if (_imageView) {
        _imageView.transform = CGAffineTransformIdentity;
    }
    [_errorBadge removeFromSuperview];
    _errorBadge = nil;
    _button = nil;
    _imageView = nil;
}

- (UIWindow *)_hostWindow {
    return _button.window;
}

- (CGFloat)_clampCenterY:(CGFloat)y forCanvasHeight:(CGFloat)h {
    UIWindow *w = [self _hostWindow];
    if (!w) return y;
    CGFloat halfH = MAX(12.0, h * 0.5);
    CGFloat top = w.safeAreaInsets.top + halfH + 4.0;
    CGFloat bot = w.bounds.size.height - w.safeAreaInsets.bottom - halfH - 4.0;
    return MIN(MAX(y, top), MAX(top, bot));
}

- (void)_syncMachineWindowMetrics {
    if (!_stateMachine) return;
    UIWindow *w = [self _hostWindow];
    if (w) {
        _stateMachine.windowBounds = w.bounds;
        _stateMachine.leftEdge = 0.0;
        _stateMachine.rightEdge = w.bounds.size.width;
        _stateMachine.screenScale = w.screen.scale > 0 ? w.screen.scale : UIScreen.mainScreen.scale;
    }
    _stateMachine.periodicPeekEnabled = LCUCThemePeriodicPeekOn();
    _stateMachine.periodicPeekIntervalMs = FloatPeekInterval() * 1000.0;
    [_stateMachine setActivityFrequency:LCUCSharedOrUDString(kLCUCActivityFrequencyKey) ?: @"high"];
}

- (void)syncParametersWithFloatSize:(CGFloat)sz
                          dockAlpha:(CGFloat)alpha
                       dockDelaySec:(NSTimeInterval)dockDelay
                             redraw:(BOOL)redraw {
    if (!_isControllingButton || !_stateMachine) return;
    [self _syncMachineWindowMetrics];
    _stateMachine.floatSizePt = sz;
    _stateMachine.dockAlpha = alpha;
    _stateMachine.dockDelayMs = dockDelay > 0 ? (dockDelay * 1000.0) : 0.0;
    double now = LCUCNowMs();
    if (dockDelay <= 0 && _lastDecision.miniMode) {
        [self _applyDecision:[_stateMachine expandFromMiniAtMs:now]];
        return;
    }
    if (redraw) _currentClipFile = nil;
    [self _applyDecision:[_stateMachine advanceToMs:now]];
}

- (void)handleWindowGeometryChanged {
    if (!_isControllingButton || !_stateMachine) return;
    [self _syncMachineWindowMetrics];
    [self _applyDecision:[_stateMachine currentDecisionAtMs:LCUCNowMs()]];
}

- (void)noteCheckingState:(BOOL)checking {
    if (!_isControllingButton || !_stateMachine) return;
    if (checking) _errorBadge.hidden = YES;
    [self _applyDecision:[_stateMachine setChecking:checking nowMs:LCUCNowMs()]];
}

- (void)noteCheckBatchCompleted:(NSUInteger)batchId
                  hasNewUpdates:(BOOL)hasNewUpdates
                       hadError:(BOOL)hadError
                  stillChecking:(BOOL)stillChecking
                hasAnyUpdateDot:(BOOL)hasAnyUpdate
               hasUrgentRedGlow:(BOOL)urgentRed {
    _hasAnyUpdateDot = hasAnyUpdate;
    _urgentRedGlow = urgentRed;
    if (!_isControllingButton || !_stateMachine) return;
    LCUCThemeDisplayDecision *dec = [_stateMachine noteCheckBatch:batchId
                                                    hasNewUpdates:hasNewUpdates
                                                         hadError:hadError
                                                    stillChecking:stillChecking
                                                            nowMs:LCUCNowMs()];
    [self _applyDecision:dec];
}

- (void)updatePersistentBadgeHasAnyUpdate:(BOOL)hasAnyUpdate urgentRed:(BOOL)urgentRed {
    _hasAnyUpdateDot = hasAnyUpdate;
    _urgentRedGlow = urgentRed;
    if (_isControllingButton) [self _refreshBadgesAndGlow];
}

- (void)_refreshBadgesAndGlow {
    UIButton *btn = _button;
    UIImageView *iv = _imageView;
    if (!btn || !iv) return;
    CALayer *il = iv.layer;
    [il removeAnimationForKey:@"lcucGlow"];
    if (_hasAnyUpdateDot) {
        il.shadowColor = (_urgentRedGlow ? UIColor.systemRedColor : UIColor.systemYellowColor).CGColor;
        il.shadowOffset = CGSizeZero;
        CAAnimationGroup *glow = [CAAnimationGroup animation];
        CABasicAnimation *op = [CABasicAnimation animationWithKeyPath:@"shadowOpacity"];
        op.fromValue = @0.25; op.toValue = @0.95;
        CABasicAnimation *rad = [CABasicAnimation animationWithKeyPath:@"shadowRadius"];
        rad.fromValue = @4; rad.toValue = @14;
        glow.animations = @[op, rad];
        glow.duration = 0.6;
        glow.autoreverses = YES;
        glow.repeatCount = HUGE_VALF;
        [il addAnimation:glow forKey:@"lcucGlow"];
    } else {
        il.shadowOpacity = 0; il.shadowRadius = 0; il.shadowOffset = CGSizeZero;
    }

    // 出错时保留小型橙红感叹号角标以区别“发现更新”（两者 mini 均为 mini-alert；按钮坐标系不随图像翻转，角标绝不反字）
    BOOL showErr = (_lastDecision.showErrorIndicator &&
                    (_lastDecision.taskKind == LCUCThemeTaskResultError));
    if (showErr) {
        if (!_errorBadge) {
            _errorBadge = [[UILabel alloc] initWithFrame:CGRectMake(0, 0, 18, 18)];
            _errorBadge.text = @"!";
            _errorBadge.font = LCUCFontBadge();
            _errorBadge.textColor = UIColor.whiteColor;
            _errorBadge.backgroundColor = UIColor.systemOrangeColor;
            _errorBadge.textAlignment = NSTextAlignmentCenter;
            _errorBadge.layer.cornerRadius = 9;
            _errorBadge.clipsToBounds = YES;
            _errorBadge.userInteractionEnabled = NO;
            [btn addSubview:_errorBadge];
        }
        CGFloat bx = _lastDecision.onLeft ? (btn.bounds.size.width - 20.0) : 2.0;
        _errorBadge.frame = CGRectMake(bx, 4.0, 18.0, 18.0);
        _errorBadge.hidden = NO;
        [btn bringSubviewToFront:_errorBadge];
    } else {
        _errorBadge.hidden = YES;
    }
}

@end
