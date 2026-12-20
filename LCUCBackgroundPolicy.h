#import <Foundation/Foundation.h>

// 后台轻量检测策略纯逻辑：不依赖 UIKit/BackgroundTasks，可离线测试。
// 原则：证书刷新优先。刷新进行中、手动间隔、禁用、安全模式、已有检测
// 在跑、间隔未到、刚失败过（10 分钟节流）时一律不跑后台检测。
// 后台检测成功只记自己的时间戳，不占用前台全量检测的间隔：
// 回前台仍按原逻辑全量补检（未绑定搜索/本地/本体自检后台都不做）。
typedef NS_ENUM(NSInteger, LCUCBGDecision) {
    LCUCBGRun = 0,
    LCUCBGSkipDisabled,
    LCUCBGSkipManualInterval,
    LCUCBGSkipSafeMode,
    LCUCBGSkipRefreshInProgress,
    LCUCBGSkipBusy,
    LCUCBGSkipNotDue,
    LCUCBGSkipAttemptThrottle,
};

// forceOnce：仅测试用一次性强制（诊断区按钮武装，刷新 finish 时消费）。
// 只绕过间隔类门（手动间隔/未到期/失败节流），禁用/安全模式/刷新进行中/
// 忙碌四道门照常拦截，刷新永远优先。发布前可连同按钮整段移除。
static inline LCUCBGDecision LCUCBGDecisionForStateForced(BOOL enabled,
                                                    NSInteger intervalHours,
                                                    BOOL safeMode,
                                                    BOOL refreshInProgress,
                                                    BOOL busy,
                                                    NSTimeInterval now,
                                                    NSTimeInterval lastFullCheck,
                                                    NSTimeInterval lastBGCheck,
                                                    NSTimeInterval lastBGAttempt,
                                                    BOOL forceOnce) {
    if (!enabled) return LCUCBGSkipDisabled;
    if (intervalHours <= 0 && !forceOnce) return LCUCBGSkipManualInterval;
    if (safeMode) return LCUCBGSkipSafeMode;
    if (refreshInProgress) return LCUCBGSkipRefreshInProgress;
    if (busy) return LCUCBGSkipBusy;
    if (forceOnce) return LCUCBGRun;
    NSTimeInterval last = MAX(lastFullCheck, lastBGCheck);
    if (last > 0 && now - last < (NSTimeInterval)intervalHours * 3600)
        return LCUCBGSkipNotDue;
    // 上次后台尝试失败/超时（attempt 比 success 新）后 10 分钟内不重试，
    // 防断网时每次刷新结束都白跑一轮；被刷新 abort 的不记 attempt，
    // finish 后可立即重试，不受此节流影响。
    if (lastBGAttempt > lastBGCheck && lastBGAttempt > 0 &&
        now - lastBGAttempt < 600)
        return LCUCBGSkipAttemptThrottle;
    return LCUCBGRun;
}

static inline LCUCBGDecision LCUCBGDecisionForState(BOOL enabled,
                                                    NSInteger intervalHours,
                                                    BOOL safeMode,
                                                    BOOL refreshInProgress,
                                                    BOOL busy,
                                                    NSTimeInterval now,
                                                    NSTimeInterval lastFullCheck,
                                                    NSTimeInterval lastBGCheck,
                                                    NSTimeInterval lastBGAttempt) {
    return LCUCBGDecisionForStateForced(enabled, intervalHours, safeMode,
                                        refreshInProgress, busy, now,
                                        lastFullCheck, lastBGCheck,
                                        lastBGAttempt, NO);
}

static inline NSString *LCUCBGDecisionName(LCUCBGDecision d) {
    switch (d) {
        case LCUCBGRun: return @"run";
        case LCUCBGSkipDisabled: return @"disabled";
        case LCUCBGSkipManualInterval: return @"manual-interval";
        case LCUCBGSkipSafeMode: return @"safe-mode";
        case LCUCBGSkipRefreshInProgress: return @"refresh-in-progress";
        case LCUCBGSkipBusy: return @"busy";
        case LCUCBGSkipNotDue: return @"not-due";
        case LCUCBGSkipAttemptThrottle: return @"attempt-throttle";
    }
    return @"unknown";
}

// BGAppRefreshTask 最早开始时间：上次检测（全量/后台取新）+ 设置间隔，
// 已过期则最快 1 分钟后（系统仍可能大幅延迟，这是 iOS 调度特性）。
static inline NSTimeInterval LCUCBGEarliestBegin(NSTimeInterval now,
                                                 NSTimeInterval lastFullCheck,
                                                 NSTimeInterval lastBGCheck,
                                                 NSInteger intervalHours) {
    NSTimeInterval last = MAX(lastFullCheck, lastBGCheck);
    NSTimeInterval due = last > 0 ? last + (NSTimeInterval)intervalHours * 3600
                                  : now + 60;
    return MAX(due, now + 60);
}
// 失败 attempt 后 10 分钟节流也纳入 earliest：旧版只看成功时间，
// 失败后 earliest 已过期，系统一唤醒就空转一轮被节流挡回。
static inline NSTimeInterval LCUCBGEarliestBeginWithAttempt(NSTimeInterval now,
                                                 NSTimeInterval lastFullCheck,
                                                 NSTimeInterval lastBGCheck,
                                                 NSTimeInterval lastBGAttempt,
                                                 NSInteger intervalHours) {
    NSTimeInterval due = LCUCBGEarliestBegin(now, lastFullCheck, lastBGCheck, intervalHours);
    if (lastBGAttempt > lastBGCheck && lastBGAttempt > 0)
        due = MAX(due, lastBGAttempt + 600);
    return MAX(due, now + 60);
}

// 后台结果合并：旧更新条目是否保留。
// kind: 0=源 1=GitHub 2=本地；scope: 0=源 1=GitHub 2=双开。
// 只有本轮真正成功复检过的渠道才允许被新结果替换/清除；
// 本地、未绑定搜索得来的、渠道失败的、范围外的一律保留旧红点，
// 后台轻量检测绝不把前台全量检测的结果清掉。
static inline BOOL LCUCBGKeepOldUpdate(NSInteger kind,
                                       NSInteger scope,
                                       BOOL channelSucceeded,
                                       BOOL hasBinding,
                                       BOOL stillInstalled,
                                       BOOL ignored) {
    if (ignored) return NO;
    if (!stillInstalled) return NO;
    if (kind == 2) return YES;                       // 本地：后台不复检
    if (kind == 0) return scope == 1 || !channelSucceeded;
    if (kind == 1) return scope == 0 || !hasBinding || !channelSucceeded;
    return YES;
}
