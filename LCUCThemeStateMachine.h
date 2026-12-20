#pragma once
#import "LCUCThemeGeometry.h"

// ---------- 事件驱动贴边状态机（文档 2.1 & 2.2） ----------
typedef NS_ENUM(NSInteger, LCUCThemePositionStage) {
    LCUCThemePosExpanded = 0,
    LCUCThemePosDragging,
    LCUCThemePosCrabwalk,
    LCUCThemePosEnteringMini,
    LCUCThemePosDocked,
    LCUCThemePosPeekWaitingMove, // 已触发探头动作，等待 delayMs 后再移动位置
    LCUCThemePosPeekingOut,      // 正在向内平移探出
    LCUCThemePosPeekHolding,     // 探出到位并按住保持
    LCUCThemePosPeekingBack,     // 松开后收回贴边基点
    LCUCThemePosExpanding
};

typedef NS_ENUM(NSInteger, LCUCThemeTaskKind) {
    LCUCThemeTaskIdle = 0,
    LCUCThemeTaskChecking,
    LCUCThemeTaskResultNewUpdate, // notification / mini-alert
    LCUCThemeTaskResultNoUpdate,  // attention / mini-happy
    LCUCThemeTaskResultError      // error / mini-alert + 错误提示
};

typedef NS_ENUM(NSInteger, LCUCThemeSleepStage) {
    LCUCThemeSleepAwake = 0,
    LCUCThemeSleepYawning,
    LCUCThemeSleepDozing,
    LCUCThemeSleepCollapsing,
    LCUCThemeSleepSleeping,
    LCUCThemeSleepWaking
};

@interface LCUCThemeDisplayDecision : NSObject
@property NSUInteger generation;
@property (copy) NSString *themeId;
@property (copy) NSString *themeVersion;
@property LCUCThemePositionStage positionStage;
@property LCUCThemeTaskKind taskKind;
@property LCUCThemeSleepStage sleepStage;
@property BOOL miniMode;
@property BOOL onLeft;
@property BOOL imageMirrored;      // 仅对图像层水平翻转一次，按钮/角标/手势坐标系不变
@property BOOL showErrorIndicator; // 出错时保留错误提示以区别新更新（两者 mini 均为 mini-alert）
@property BOOL usedFallbackAsset;
@property (copy) NSString *logicalState;
@property (copy) NSString *originalFile;
@property (copy) NSString *actualFile;
@property CGFloat targetCenterX;
@property CGFloat positionAnimDurationSec;
@property BOOL animatePosition;
@property CGRect viewBox;
@property CGRect hitBox;
@property CGSize canvasSizePt;
@property CGPoint canvasCenterOffsetPt;
@property CGFloat alpha;
@property double nextDeadlineMs; // <= 0 表示无定时截止
@end
@implementation LCUCThemeDisplayDecision @end

@interface LCUCThemeStateMachine : NSObject {
    double _lastInteractMs, _dockDeadlineMs, _stageMoveStartMs, _stageMoveEndMs, _clipEndMs;
    NSString *_activityFrequency, *_visualFile, *_requestedFile;
    double _activityAtMs, _activityAfterPeekMs, _visualEndMs, _reactionDurationMs;
    double _minDisplayUntilMs, _autoReturnAtMs, _sleepStageEndMs, _periodicPeekAtMs, _dockDelayMs;
    BOOL _periodicPeekActive, _inBackground, _peekWasSleeping, _peekClipFinished;
    BOOL _hasPendingBatch, _pendingHasNew, _pendingHadError, _onLeft, _holdingPeek, _hasErrorHint, _periodicPeekEnabled;
    NSUInteger _pendingBatchId, _generation, _lastConsumedBatchId;
    LCUCThemeSnapshot *_snapshot;
    LCUCThemePositionStage _positionStage;
    LCUCThemeTaskKind _taskKind;
    LCUCThemeSleepStage _sleepStage;
    CGRect _windowBounds;
    CGFloat _leftEdge, _rightEdge, _screenScale, _floatSizePt, _dockAlpha;
    CGFloat _expandedCenterX;
    BOOL _freeExpanded;
    BOOL (^_assetReadyLookup)(NSString *);
    double (^_clipDurationMsLookup)(NSString *);
}
@property (readonly) LCUCThemeSnapshot *snapshot;
@property (readonly) NSUInteger generation;
@property (readonly) LCUCThemePositionStage positionStage;
@property (readonly) LCUCThemeTaskKind taskKind;
@property (readonly) LCUCThemeSleepStage sleepStage;
@property (readonly) BOOL onLeft;
@property (readonly) BOOL holdingPeek;
@property (readonly) NSUInteger lastConsumedBatchId;
@property (readonly) BOOL hasErrorHint;

// 窗口与用户参数
@property CGRect windowBounds;
@property CGFloat leftEdge;
@property CGFloat rightEdge;
@property CGFloat screenScale;
@property CGFloat floatSizePt;
@property CGFloat dockAlpha;
@property double dockDelayMs; // <=0 表示关闭自动靠边
@property BOOL periodicPeekEnabled; // 探头滑杆 >0 时开
@property double periodicPeekIntervalMs; // 探头间隔毫秒（1000~30000）

// 资源就绪与单片帧时长查询回调（秒 -> 毫秒）
@property (copy) BOOL (^assetReadyLookup)(NSString *fileName);
@property (copy) double (^clipDurationMsLookup)(NSString *fileName);

- (instancetype)initWithSnapshot:(LCUCThemeSnapshot *)snapshot nowMs:(double)nowMs;
- (void)replaceSnapshot:(LCUCThemeSnapshot *)snapshot nowMs:(double)nowMs;
- (void)setActivityFrequency:(NSString *)frequency;
- (NSTimeInterval)playReaction:(NSString *)name;

// 交互事件
- (LCUCThemeDisplayDecision *)beginDragOnLeft:(BOOL)onLeft nowMs:(double)nowMs;
- (LCUCThemeDisplayDecision *)endDragToLeft:(BOOL)onLeft alreadyNearEdge:(BOOL)nearEdge nowMs:(double)nowMs;
// 拖到任意位置：中心 X 持久自由位置；只有靠侧边（近边）才自动收起
- (LCUCThemeDisplayDecision *)endDragAtCenterX:(CGFloat)centerX nearEdge:(BOOL)nearEdge nowMs:(double)nowMs;
- (LCUCThemeDisplayDecision *)tapAtMs:(double)nowMs didOpenSettings:(BOOL *)outOpenSettings;
- (LCUCThemeDisplayDecision *)beginHoldPeekAtMs:(double)nowMs;
- (LCUCThemeDisplayDecision *)endHoldPeekAtMs:(double)nowMs;
- (LCUCThemeDisplayDecision *)enterMiniNowAtMs:(double)nowMs skipCrabwalk:(BOOL)skipCrabwalk;
- (LCUCThemeDisplayDecision *)expandFromMiniAtMs:(double)nowMs;
- (LCUCThemeDisplayDecision *)dockOnEnterAtMs:(double)nowMs;

// Internal helpers shared with Timeline category
- (void)_bumpGeneration;
- (BOOL)_isMiniPosition;
- (BOOL)_isInTransition;
- (double)_clipOneShotDurationMsForFile:(NSString *)origFile fallbackMs:(double)fb;
- (void)_scheduleDockFromMs:(double)nowMs;
- (void)_schedulePeriodicPeekFromMs:(double)nowMs;
- (void)_cancelPeekTimers;
- (void)_wakeIfSleepingAtMs:(double)nowMs playWake:(BOOL)playWake;
- (void)_consumePendingBatchIfReadyAtMs:(double)nowMs;
- (LCUCThemeDisplayDecision *)_startMiniEnterClipAtMs:(double)nowMs;
@end

@interface LCUCThemeStateMachine (LCUCTimeline)
- (double)_activityDelayMsFirst:(BOOL)first;
- (LCUCThemeDisplayDecision *)currentDecisionAtMs:(double)nowMs;
- (LCUCThemeDisplayDecision *)advanceToMs:(double)nowMs;
- (LCUCThemeDisplayDecision *)setChecking:(BOOL)checking nowMs:(double)nowMs;
- (LCUCThemeDisplayDecision *)noteCheckBatch:(NSUInteger)batchId
                               hasNewUpdates:(BOOL)hasNewUpdates
                                    hadError:(BOOL)hadError
                               stillChecking:(BOOL)stillChecking
                                       nowMs:(double)nowMs;
- (LCUCThemeDisplayDecision *)enterBackgroundAtMs:(double)nowMs;
- (LCUCThemeDisplayDecision *)enterForegroundAtMs:(double)nowMs isChecking:(BOOL)checking;
@end

@implementation LCUCThemeStateMachine

- (instancetype)initWithSnapshot:(LCUCThemeSnapshot *)snapshot nowMs:(double)nowMs {
    if ((self = [super init])) {
        _snapshot = snapshot;
        _generation = 1;
        _positionStage = LCUCThemePosExpanded;
        _taskKind = LCUCThemeTaskIdle;
        _sleepStage = LCUCThemeSleepAwake;
        _onLeft = NO;
        _windowBounds = CGRectMake(0, 0, 390, 844);
        _leftEdge = 0;
        _rightEdge = 390;
        _screenScale = 3.0;
        _floatSizePt = 56.0;
        _dockAlpha = 0.35;
        _dockDelayMs = 3000.0;
        _periodicPeekEnabled = NO;
        _activityFrequency = @"high";
        if (snapshot.activityStates.count) _activityAtMs = nowMs + [self _activityDelayMsFirst:YES];
        _lastInteractMs = nowMs;
        _freeExpanded = NO;
        _expandedCenterX = 0;
        [self _scheduleDockFromMs:nowMs];
    }
    return self;
}

- (void)_bumpGeneration {
    _generation++;
    _visualFile = nil;
    _activityAtMs = _visualEndMs = _reactionDurationMs = 0;
    _requestedFile = nil;
}

- (void)setActivityFrequency:(NSString *)frequency {
    if (![@[@"low", @"medium", @"high"] containsObject:frequency]) frequency = @"high";
    if ([_activityFrequency isEqualToString:frequency]) return;
    _activityFrequency = [frequency copy];
    _activityAtMs = _activityAfterPeekMs = 0;
}

- (NSTimeInterval)playReaction:(NSString *)name {
    if (_inBackground || _positionStage != LCUCThemePosExpanded ||
        _taskKind != LCUCThemeTaskIdle || _sleepStage != LCUCThemeSleepAwake ||
        !name.length || [name isEqualToString:@"drag"]) return 0;
    NSArray *files = _snapshot.reactionFiles[name];
    if (!files.count) return 0;
    [self _bumpGeneration];
    _visualFile = files[arc4random_uniform((uint32_t)files.count)];
    NSString *candidate = _onLeft ? (_snapshot.mirroredFiles[_visualFile] ?: _visualFile) : _visualFile;
    if (_assetReadyLookup && !_assetReadyLookup(candidate)) {
        _requestedFile = _visualFile;
        _visualFile = nil;
        return 0;
    }
    _reactionDurationMs = _snapshot.reactionDurationsMs[name].doubleValue;
    if (_reactionDurationMs <= 0) {
        _reactionDurationMs = [self _clipOneShotDurationMsForFile:candidate fallbackMs:3000];
    }
    return _reactionDurationMs / 1000.0;
}

- (void)replaceSnapshot:(LCUCThemeSnapshot *)snapshot nowMs:(double)nowMs {
    if (!snapshot) return;
    _snapshot = snapshot;
    [self _bumpGeneration];
    _lastInteractMs = nowMs;
    _stageMoveStartMs = 0; _stageMoveEndMs = 0; _clipEndMs = 0;
    _freeExpanded = NO;
    _expandedCenterX = 0;
    _minDisplayUntilMs = 0; _autoReturnAtMs = 0; _sleepStageEndMs = 0;
    _holdingPeek = NO;
    [self _cancelPeekTimers];
    _sleepStage = LCUCThemeSleepAwake;
    _hasErrorHint = NO;
    if (_taskKind != LCUCThemeTaskChecking) _taskKind = LCUCThemeTaskIdle;
    if ([self _isMiniPosition]) _positionStage = LCUCThemePosDocked;
    else _positionStage = LCUCThemePosExpanded;
    [self _scheduleDockFromMs:nowMs];
    [self _consumePendingBatchIfReadyAtMs:nowMs];
}

- (BOOL)_isMiniPosition {
    return _positionStage == LCUCThemePosEnteringMini ||
           _positionStage == LCUCThemePosDocked ||
           _positionStage == LCUCThemePosPeekWaitingMove ||
           _positionStage == LCUCThemePosPeekingOut ||
           _positionStage == LCUCThemePosPeekHolding ||
           _positionStage == LCUCThemePosPeekingBack;
}

- (BOOL)_isInTransition {
    return _positionStage == LCUCThemePosDragging ||
           _positionStage == LCUCThemePosCrabwalk ||
           _positionStage == LCUCThemePosEnteringMini ||
           _positionStage == LCUCThemePosExpanding;
}

- (double)_clipOneShotDurationMsForFile:(NSString *)origFile fallbackMs:(double)fb {
    if (origFile.length && self.clipDurationMsLookup) {
        double d = self.clipDurationMsLookup(origFile);
        if (d > 50.0) return d;
    }
    return fb;
}

- (void)_scheduleDockFromMs:(double)nowMs {
    if (_snapshot.miniSupported && _dockDelayMs > 0.0 && _positionStage == LCUCThemePosExpanded && !_inBackground && !_freeExpanded) {
        _dockDeadlineMs = nowMs + _dockDelayMs;
    } else {
        _dockDeadlineMs = 0.0;
    }
}

- (void)_schedulePeriodicPeekFromMs:(double)nowMs {
    if (_periodicPeekEnabled && _positionStage == LCUCThemePosDocked &&
        _taskKind == LCUCThemeTaskIdle && _sleepStage == LCUCThemeSleepAwake && !_inBackground) {
        _periodicPeekAtMs = nowMs + (_periodicPeekIntervalMs >= 1000.0 ? _periodicPeekIntervalMs : 5000.0);
    } else {
        _periodicPeekAtMs = 0.0;
    }
}

- (void)_cancelPeekTimers {
    _activityAfterPeekMs = 0;
    _stageMoveStartMs = 0;
    _stageMoveEndMs = 0;
    _clipEndMs = 0;
    _periodicPeekAtMs = 0;
    _periodicPeekActive = NO;
    _peekClipFinished = NO;
}

- (void)_wakeIfSleepingAtMs:(double)nowMs playWake:(BOOL)playWake {
    if (_sleepStage == LCUCThemeSleepAwake) return;
    _sleepStageEndMs = 0;
    if (playWake && ![self _isMiniPosition] && [_snapshot primaryFileForState:@"waking" mini:NO]) {
        _sleepStage = LCUCThemeSleepWaking;
        _sleepStageEndMs = nowMs + (_snapshot.wakeDurationMs > 0 ? _snapshot.wakeDurationMs : 5000.0);
    } else {
        _sleepStage = LCUCThemeSleepAwake;
    }
}

- (void)_applyResultTask:(LCUCThemeTaskKind)kind hadError:(BOOL)hadError nowMs:(double)nowMs {
    _taskKind = kind;
    _hasErrorHint = hadError;
    [self _wakeIfSleepingAtMs:nowMs playWake:NO];
    BOOL mini = [self _isMiniPosition];
    NSString *st = nil;
    if (mini) {
        st = (kind == LCUCThemeTaskResultNoUpdate) ? @"mini-happy" : @"mini-alert";
    } else {
        if (kind == LCUCThemeTaskResultNewUpdate) st = @"notification";
        else if (kind == LCUCThemeTaskResultNoUpdate) st = @"attention";
        else st = @"error";
    }
    NSDictionary<NSString *, NSNumber *> *minMap = mini ? _snapshot.miniMinDisplayMs : _snapshot.minDisplayMs;
    NSDictionary<NSString *, NSNumber *> *retMap = mini ? _snapshot.miniAutoReturnMs : _snapshot.autoReturnMs;
    NSNumber *minNum = minMap[st];
    NSNumber *retNum = retMap[st];
    double minMs = minNum ? minNum.doubleValue : 0.0;
    double retMs = 0.0;
    if (retNum) {
        retMs = retNum.doubleValue;
    } else {
        NSString *f = [_snapshot primaryFileForState:st mini:mini];
        retMs = [self _clipOneShotDurationMsForFile:f fallbackMs:3500.0];
    }
    // minDisplay 与 autoReturn 同时存在时不得提前结束
    double holdMs = fmax(minMs, retMs);
    _minDisplayUntilMs = minMs > 0 ? (nowMs + minMs) : 0.0;
    _autoReturnAtMs = holdMs > 0 ? (nowMs + holdMs) : (nowMs + 3500.0);
}

- (void)_consumePendingBatchIfReadyAtMs:(double)nowMs {
    if (!_hasPendingBatch) return;
    if (_taskKind == LCUCThemeTaskChecking) return; // gChecking 尚未清除，等待
    if ([self _isInTransition]) return;             // 位置过渡中先挂起，落稳后消费
    NSUInteger bid = _pendingBatchId;
    BOOL hasNew = _pendingHasNew;
    BOOL err = _pendingHadError;
    _hasPendingBatch = NO;
    if (bid != 0 && bid == _lastConsumedBatchId) return; // 同一检测批次去重，不重播
    if (bid != 0) _lastConsumedBatchId = bid;
    // 部分失败时错误优先（文档 2.2）
    LCUCThemeTaskKind kind = err ? LCUCThemeTaskResultError
                                 : (hasNew ? LCUCThemeTaskResultNewUpdate : LCUCThemeTaskResultNoUpdate);
    [self _bumpGeneration];
    [self _applyResultTask:kind hadError:err nowMs:nowMs];
}

// ---------- 交互实现 ----------
- (LCUCThemeDisplayDecision *)beginDragOnLeft:(BOOL)onLeft nowMs:(double)nowMs {
    [self _bumpGeneration];
    _onLeft = onLeft;
    _lastInteractMs = nowMs;
    _holdingPeek = NO;
    [self _cancelPeekTimers];
    _dockDeadlineMs = 0;
    [self _wakeIfSleepingAtMs:nowMs playWake:NO];
    // 拖拽打断一次性结果动作
    if (_taskKind != LCUCThemeTaskChecking) {
        _taskKind = LCUCThemeTaskIdle;
        _minDisplayUntilMs = 0;
        _autoReturnAtMs = 0;
    }
    _positionStage = LCUCThemePosDragging;
    return [self currentDecisionAtMs:nowMs];
}

- (LCUCThemeDisplayDecision *)endDragToLeft:(BOOL)onLeft alreadyNearEdge:(BOOL)nearEdge nowMs:(double)nowMs {
    [self _bumpGeneration];
    _onLeft = onLeft;
    _lastInteractMs = nowMs;
    _holdingPeek = NO;
    [self _cancelPeekTimers];
    _positionStage = LCUCThemePosExpanded;
    _freeExpanded = NO;
    _expandedCenterX = 0;
    [self _scheduleDockFromMs:nowMs];
    [self _consumePendingBatchIfReadyAtMs:nowMs];
    return [self currentDecisionAtMs:nowMs];
}

- (LCUCThemeDisplayDecision *)endDragAtCenterX:(CGFloat)centerX nearEdge:(BOOL)nearEdge nowMs:(double)nowMs {
    [self _bumpGeneration];
    _lastInteractMs = nowMs;
    _holdingPeek = NO;
    [self _cancelPeekTimers];
    [self _wakeIfSleepingAtMs:nowMs playWake:NO];
    _positionStage = LCUCThemePosExpanded;
    CGFloat mid = (_leftEdge + _rightEdge) * 0.5;
    _onLeft = centerX < mid;
    if (nearEdge) {
        // 靠到侧边才自动收起贴边
        _freeExpanded = NO;
        _expandedCenterX = 0;
        [self _scheduleDockFromMs:nowMs];
    } else {
        // 任意位置停驻：保持展开，不自动靠边
        _freeExpanded = YES;
        _expandedCenterX = centerX;
        _dockDeadlineMs = 0;
    }
    [self _consumePendingBatchIfReadyAtMs:nowMs];
    return [self currentDecisionAtMs:nowMs];
}

- (LCUCThemeDisplayDecision *)tapAtMs:(double)nowMs didOpenSettings:(BOOL *)outOpenSettings {
    if (outOpenSettings) *outOpenSettings = NO;
    if (_positionStage == LCUCThemePosExpanding) {
        // 展开动画中点按也开设置：旧版吞掉这次点击，用户以为点不动（0.9.10 修复）
        if (outOpenSettings) *outOpenSettings = YES;
        return [self currentDecisionAtMs:nowMs];
    }
    _lastInteractMs = nowMs;
    if ([self _isMiniPosition] || _positionStage == LCUCThemePosCrabwalk) {
        // 靠边/贴边点按：展开的同时开设置。旧版只展开不开，用户须点第二次（0.9.10 修复）
        if (outOpenSettings) *outOpenSettings = YES;
        return [self expandFromMiniAtMs:nowMs];
    }
    [self _bumpGeneration];
    [self _wakeIfSleepingAtMs:nowMs playWake:NO];
    [self _scheduleDockFromMs:nowMs];
    if (outOpenSettings) *outOpenSettings = YES;
    return [self currentDecisionAtMs:nowMs];
}

- (LCUCThemeDisplayDecision *)expandFromMiniAtMs:(double)nowMs {
    if (![self _isMiniPosition] && _positionStage != LCUCThemePosCrabwalk) {
        return [self currentDecisionAtMs:nowMs];
    }
    [self _bumpGeneration];
    _lastInteractMs = nowMs;
    _holdingPeek = NO;
    [self _cancelPeekTimers];
    [self _wakeIfSleepingAtMs:nowMs playWake:NO];
    _positionStage = LCUCThemePosExpanding;
    _dockDeadlineMs = 0;
    _freeExpanded = NO;
    _expandedCenterX = 0;
    _stageMoveStartMs = nowMs;
    _stageMoveEndMs = nowMs + 280.0;
    return [self currentDecisionAtMs:nowMs];
}

- (LCUCThemeDisplayDecision *)enterMiniNowAtMs:(double)nowMs skipCrabwalk:(BOOL)skipCrabwalk {
    if (!_snapshot.miniSupported || [self _isMiniPosition] || _positionStage == LCUCThemePosDragging ||
        _positionStage == LCUCThemePosExpanding) {
        return [self currentDecisionAtMs:nowMs];
    }
    [self _bumpGeneration];
    _dockDeadlineMs = 0;
    _freeExpanded = NO;
    _expandedCenterX = 0;
    _holdingPeek = NO;
    [self _cancelPeekTimers];

    if (!skipCrabwalk && [_snapshot primaryFileForState:@"mini-crabwalk" mini:YES]) {
        _positionStage = LCUCThemePosCrabwalk;
        NSString *cw = [_snapshot primaryFileForState:@"mini-crabwalk" mini:YES];
        _clipEndMs = nowMs + fmin(650.0, [self _clipOneShotDurationMsForFile:cw fallbackMs:450.0]);
        return [self currentDecisionAtMs:nowMs];
    }
    return [self _startMiniEnterClipAtMs:nowMs];
}

// 进入时直接收起贴边：不做展开/入边过渡动画
- (LCUCThemeDisplayDecision *)dockOnEnterAtMs:(double)nowMs {
    if (!_snapshot.miniSupported || [self _isMiniPosition] || _positionStage == LCUCThemePosDragging) {
        return [self currentDecisionAtMs:nowMs];
    }
    [self _bumpGeneration];
    _dockDeadlineMs = 0;
    _holdingPeek = NO;
    [self _cancelPeekTimers];
    _stageMoveStartMs = _stageMoveEndMs = 0;
    _clipEndMs = 0;
    _freeExpanded = NO;
    _expandedCenterX = 0;
    _sleepStage = LCUCThemeSleepAwake;
    _sleepStageEndMs = 0;
    _positionStage = LCUCThemePosDocked;
    [self _schedulePeriodicPeekFromMs:nowMs];
    [self _consumePendingBatchIfReadyAtMs:nowMs];
    return [self currentDecisionAtMs:nowMs];
}

- (LCUCThemeDisplayDecision *)_startMiniEnterClipAtMs:(double)nowMs {
    BOOL sleeping = (_sleepStage == LCUCThemeSleepSleeping || _sleepStage == LCUCThemeSleepCollapsing);
    if (sleeping) {
        _sleepStage = LCUCThemeSleepSleeping;
        _sleepStageEndMs = 0;
    } else if (_sleepStage != LCUCThemeSleepAwake) {
        _sleepStage = LCUCThemeSleepAwake;
        _sleepStageEndMs = 0;
    }
    NSString *enterState = (sleeping && [_snapshot primaryFileForState:@"mini-enter-sleep" mini:YES])
                           ? @"mini-enter-sleep" : @"mini-enter";
    NSString *enterFile = [_snapshot primaryFileForState:enterState mini:YES];
    BOOL enterReady = enterFile && (!self.assetReadyLookup || self.assetReadyLookup(enterFile));
    // Position motion is independent of whether the optional one-shot is ready.
    _positionStage = LCUCThemePosEnteringMini;
    _stageMoveStartMs = nowMs;
    _stageMoveEndMs = nowMs + 280.0;
    double dur = enterReady ? [self _clipOneShotDurationMsForFile:enterFile fallbackMs:1200.0] : 0;
    _clipEndMs = nowMs + fmax(280.0, dur);
    return [self currentDecisionAtMs:nowMs];
}

- (LCUCThemeDisplayDecision *)beginHoldPeekAtMs:(double)nowMs {
    if (_positionStage == LCUCThemePosExpanded && _visualFile) {
        [self _bumpGeneration];
        _lastInteractMs = nowMs;
        [self _scheduleDockFromMs:nowMs];
    }
    // 仅在贴边态允许触发探头（展开态不触发探头）
    if (![self _isMiniPosition] || _positionStage == LCUCThemePosEnteringMini) {
        return [self currentDecisionAtMs:nowMs];
    }
    if (_holdingPeek) return [self currentDecisionAtMs:nowMs];
    [self _bumpGeneration];
    _holdingPeek = YES;
    _periodicPeekActive = NO;
    _periodicPeekAtMs = 0;

    BOOL sleeping = (_sleepStage == LCUCThemeSleepSleeping);
    _peekWasSleeping = sleeping;
    _peekClipFinished = NO;
    if (!sleeping) {
        _lastInteractMs = nowMs; // 睡眠探头松开回睡眠基点，不强制唤醒（文档 2.2）
        // 探头交互打断一次性结果反馈
        if (_taskKind != LCUCThemeTaskChecking) {
            _taskKind = LCUCThemeTaskIdle;
            _minDisplayUntilMs = 0;
            _autoReturnAtMs = 0;
        }
    }

    CGSize miniSz = LCUCThemeCanvasSizeForViewBox(_snapshot.miniViewBox, _floatSizePt, YES, _snapshot, nil, NULL);
    LCUCThemeResolvedPeekMotion motion = LCUCThemeResolvePeekMotion(_snapshot, miniSz.width, sleeping);

    // 探头片段时长与位置移动互相独立（文档 2.4）
    if (!sleeping) {
        NSNumber *ar = _snapshot.miniAutoReturnMs[@"mini-peek"];
        if (ar) {
            _clipEndMs = nowMs + ar.doubleValue;
        } else {
            NSString *pf = [_snapshot primaryFileForState:@"mini-peek" mini:YES];
            _clipEndMs = nowMs + [self _clipOneShotDurationMsForFile:pf fallbackMs:1500.0];
        }
    } else {
        NSString *spf = [_snapshot primaryFileForState:@"mini-sleep-peek" mini:YES];
        if (spf) {
            NSNumber *ar = _snapshot.miniAutoReturnMs[@"mini-sleep-peek"];
            _clipEndMs = ar ? (nowMs + ar.doubleValue) : 0.0; // 无 autoReturn 的睡眠探头在按住期间保持
        } else {
            _clipEndMs = 0.0; // Hash 无 mini-sleep-peek，保持 mini-sleep 仅平移
        }
    }

    if (motion.delayMs > 0.0) {
        _positionStage = LCUCThemePosPeekWaitingMove;
        _stageMoveStartMs = nowMs + motion.delayMs;
        _stageMoveEndMs = _stageMoveStartMs + motion.durationMs;
    } else {
        _positionStage = motion.durationMs > 0.0 ? LCUCThemePosPeekingOut : LCUCThemePosPeekHolding;
        _stageMoveStartMs = nowMs;
        _stageMoveEndMs = nowMs + motion.durationMs;
    }
    return [self currentDecisionAtMs:nowMs];
}

- (LCUCThemeDisplayDecision *)endHoldPeekAtMs:(double)nowMs {
    if (!_holdingPeek && !_periodicPeekActive) return [self currentDecisionAtMs:nowMs];
    [self _bumpGeneration];
    BOOL wasWaiting = (_positionStage == LCUCThemePosPeekWaitingMove);
    _holdingPeek = NO;
    _periodicPeekActive = NO;
    _clipEndMs = 0;
    _peekClipFinished = NO;
    if (!_peekWasSleeping && !_activityAfterPeekMs) _lastInteractMs = nowMs;

    if (wasWaiting) {
        // 375ms 延迟前提前松开：取消等待，尚未探出，直接回 Docked，不再探出（文档 2.4 & 3.1 步骤 4）
        _stageMoveStartMs = 0;
        _stageMoveEndMs = 0;
        _positionStage = LCUCThemePosDocked;
        [self _schedulePeriodicPeekFromMs:nowMs];
        return [self currentDecisionAtMs:nowMs];
    }

    CGSize miniSz = LCUCThemeCanvasSizeForViewBox(_snapshot.miniViewBox, _floatSizePt, YES, _snapshot, nil, NULL);
    LCUCThemeResolvedPeekMotion motion = LCUCThemeResolvePeekMotion(_snapshot, miniSz.width, _peekWasSleeping);
    double backDur = motion.durationMs > 0.0 ? motion.durationMs : 200.0;
    _positionStage = LCUCThemePosPeekingBack;
    _stageMoveStartMs = nowMs;
    _stageMoveEndMs = nowMs + backDur;
    return [self currentDecisionAtMs:nowMs];
}


@end
