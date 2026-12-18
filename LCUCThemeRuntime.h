#pragma once
// LCUCThemeUI.h — iOS 悬浮按钮主题控制器（唯一拥有位置与动画）+ 样式 8 完整主题设置页与署名页
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import "LCUCThemeResource.h"

static NSString *const kLCUCStyle8Mode      = @"LCUC.style8Mode";      // @"clip" (默认，兼容既有在线单片) | @"theme" (完整 miniMode 主题)
static NSString *const kLCUCSelectedThemeId = @"LCUC.selectedThemeId"; // @"whale-chan" | @"hash-sage"
static NSString *const kLCUCThemeAutoPeek   = @"LCUC.themeAutoPeek";   // 独立周期探头开关，默认 NO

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

static NSString *LCUCResolveScopedPath(NSString *path, NSString *bookmarkKey, BOOL writable) {
    if (!path.length) return nil;
    if (!path.isAbsolutePath) return path;
    NSData *bookmark = [UD() dataForKey:bookmarkKey];
    if (bookmark.length) {
        BOOL stale = NO;
        NSURL *url = [NSURL URLByResolvingBookmarkData:bookmark options:0
                                          relativeToURL:nil bookmarkDataIsStale:&stale error:NULL];
        if (url && [url startAccessingSecurityScopedResource] &&
            LCUCPathIsDirectoryAndUsable(url.path, writable)) {
            if (stale) {
                NSData *fresh = [url bookmarkDataWithOptions:0
                              includingResourceValuesForKeys:nil relativeToURL:nil error:NULL];
                if (fresh) [UD() setObject:fresh forKey:bookmarkKey];
            }
            return url.path;
        }
    }
    return LCUCPathIsDirectoryAndUsable(path, writable) ? path : nil;
}

static NSString *LCUCThemeDirectory(void) {
    NSString *saved = [UD() stringForKey:kLCUCThemeDirectory];
    if (!saved.length) return @"pets";
    NSString *resolved = LCUCResolveScopedPath(saved, kLCUCThemeDirectoryBookmark, NO);
    if (resolved.length) return resolved;
    [UD() removeObjectForKey:kLCUCThemeDirectory];
    [UD() removeObjectForKey:kLCUCThemeDirectoryBookmark];
    return @"pets";
}

static LCUCThemeCacheStore *LCUCOpenThemeStore(NSString *path) {
    LCUCThemeCacheStore *store = [[LCUCThemeCacheStore alloc] initWithAnimCacheRootDir:path];
    NSString *saved = [UD() stringForKey:kLCUCThemeFolder];
    if (saved.length && [saved.stringByDeletingLastPathComponent isEqual:LCUCThemeDirectory()])
        [store selectLocalFolder:saved];
    return store;
}

static BOOL LCUCSetThemeCacheFolder(NSString *name) {
    name = [name stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if ([name isEqualToString:@"LCUCAnimCache"]) name = @"";
    NSString *docs = LCUCDocuments();
    NSString *path = LCUCThemeCachePath(docs, name.length ? name : @"LCUCAnimCache", YES);
    if (!path) return NO;
    @synchronized (LCUCThemeCacheStore.class) {
        if (name.length) [UD() setObject:name forKey:kLCUCThemeCacheFolder];
        else [UD() removeObjectForKey:kLCUCThemeCacheFolder];
        LCUCThemeStore = LCUCOpenThemeStore(path);
    }
    return YES;
}

static BOOL LCUCSetThemeCacheURL(NSURL *url) {
    if (![url isFileURL] || !url.path.length || !LCUCPathIsDirectoryAndUsable(url.path, YES)) return NO;
    [url startAccessingSecurityScopedResource];
    NSString *docs = LCUCDocuments().stringByStandardizingPath;
    NSString *path = url.path.stringByStandardizingPath;
    if (LCUCPathIsInsideDocuments(path)) {
        NSString *relative = [path substringFromIndex:docs.length];
        while ([relative hasPrefix:@"/"]) relative = [relative substringFromIndex:1];
        if (!relative.length || [relative containsString:@"/"]) return NO;
        [UD() setObject:relative forKey:kLCUCThemeCacheFolder];
        [UD() removeObjectForKey:kLCUCThemeCacheBookmark];
    } else {
        NSData *bookmark = [url bookmarkDataWithOptions:0
                         includingResourceValuesForKeys:nil relativeToURL:nil error:NULL];
        if (!bookmark.length) return NO;
        [UD() setObject:path forKey:kLCUCThemeCacheFolder];
        [UD() setObject:bookmark forKey:kLCUCThemeCacheBookmark];
    }
    @synchronized (LCUCThemeCacheStore.class) {
        LCUCThemeStore = LCUCOpenThemeStore(path);
    }
    return YES;
}

static BOOL LCUCSetThemeDirectoryURL(NSURL *url) {
    if (![url isFileURL] || !url.path.length || !LCUCPathIsDirectoryAndUsable(url.path, NO)) return NO;
    [url startAccessingSecurityScopedResource];
    NSString *docs = LCUCDocuments().stringByStandardizingPath;
    NSString *path = url.path.stringByStandardizingPath;
    if (LCUCPathIsInsideDocuments(path)) {
        NSString *relative = [path substringFromIndex:docs.length];
        while ([relative hasPrefix:@"/"]) relative = [relative substringFromIndex:1];
        [UD() setObject:(relative.length ? relative : docs) forKey:kLCUCThemeDirectory];
        [UD() removeObjectForKey:kLCUCThemeDirectoryBookmark];
    } else {
        NSData *bookmark = [url bookmarkDataWithOptions:0
                         includingResourceValuesForKeys:nil relativeToURL:nil error:NULL];
        if (!bookmark.length) return NO;
        [UD() setObject:path forKey:kLCUCThemeDirectory];
        [UD() setObject:bookmark forKey:kLCUCThemeDirectoryBookmark];
    }
    return YES;
}

static LCUCThemeCacheStore *LCUCSharedThemeStore(void) {
    @synchronized (LCUCThemeCacheStore.class) {
        NSUserDefaults *defaults = UD();
        NSString *name = [defaults stringForKey:kLCUCThemeCacheFolder];
        if (name.length) {
            NSString *docs = LCUCDocuments();
            NSString *path = name.isAbsolutePath ? LCUCResolveScopedPath(name, kLCUCThemeCacheBookmark, YES) :
                             LCUCThemeCachePath(docs, name, NO);
            if (path) {
                if (![LCUCThemeStore.animCacheRootDir isEqualToString:path])
                    LCUCThemeStore = LCUCOpenThemeStore(path);
                return LCUCThemeStore;
            }
            if (![NSFileManager.defaultManager isReadableFileAtPath:docs]) {
                if (!LCUCThemeStore) LCUCThemeStore = LCUCOpenThemeStore(nil);
                return LCUCThemeStore;
            }
            [defaults removeObjectForKey:kLCUCThemeCacheFolder];
            LCUCThemeStore = nil;
            dispatch_async(dispatch_get_main_queue(), ^{ LCUCNotifyThemeCacheFallback(); });
        }
        if (!LCUCThemeStore || ![LCUCThemeStore.animCacheRootDir.lastPathComponent isEqual:@"LCUCAnimCache"])
            LCUCThemeStore = LCUCOpenThemeStore(nil);
        return LCUCThemeStore;
    }
}

// 仅当样式为 8、显式选择了完整主题模式、主题受支持且本地核心缓存已就绪时，主题控制器才接管悬浮按钮；
// 首次离线或尚未下载完成时返回 nil，由旧分支（在线单片 / 哆啦A梦）无缝显示，关闭主题后原单片配置丝毫不丢。
static inline NSString *LCUCSelectedPermittedThemeId(void) {
    NSUserDefaults *ud = UD();
    NSString *mode = [ud stringForKey:kLCUCStyle8Mode];
    if (![mode isKindOfClass:NSString.class] || ![mode isEqualToString:@"theme"]) return nil;
    NSString *tid = [ud stringForKey:kLCUCSelectedThemeId];
    if (![tid isKindOfClass:NSString.class] || !LCUCThemeIsPermitted(tid)) return nil;
    NSString *folder = [ud stringForKey:kLCUCThemeFolder];
    if (!folder && [ud stringForKey:@"LCUC.theme.selectedFolder"].length) return nil;
    if (folder.length && (![folder.stringByDeletingLastPathComponent isEqual:LCUCThemeDirectory()] ||
                          ![folder isEqual:LCUCSharedThemeStore().localEntry[@"folder"]])) return nil;
    return tid;
}

static inline BOOL LCUCThemePeriodicPeekOn(void) {
    id v = [UD() objectForKey:kLCUCThemeAutoPeek];
    return [v isKindOfClass:NSNumber.class] ? [v boolValue] : NO;
}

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
        LCUCThemeRollingClip *probe = [LCUCThemeRollingClip clipWithFilePath:p maxPixelSize:128];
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
    [self _applyDecision:[_stateMachine currentDecisionAtMs:now]];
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
    [_stateMachine setActivityFrequency:[UD() stringForKey:kLCUCActivityFrequencyKey] ?: @"high"];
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
            _errorBadge.font = [UIFont systemFontOfSize:12 weight:UIFontWeightBold];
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
