#import "LCUCCodexPet.h"
// test_theme_core.m — 离线合成数据单元测试（覆盖文档 2.1–2.5 & 3.1 步骤 2/4/5 全部验收条件）
#import "LCUCThemeCore.h"
#include <stdio.h>

static int gPass = 0, gFail = 0;
#define CHECK(cond, msg, ...) do { \
    if (cond) { gPass++; } \
    else { gFail++; fprintf(stderr, "[FAIL] %s:%d: " msg "\n", __FILE__, __LINE__, ##__VA_ARGS__); } \
} while(0)
#define CHECK_NEAR(a, b, tol, msg, ...) CHECK(fabs((double)(a) - (double)(b)) <= (tol), msg " (got %.4f, want %.4f)", ##__VA_ARGS__, (double)(a), (double)(b))

// 构造 whale-chan 1.0.2 等价合成配置（11 mini 状态、0.521647 offset、peek 0.096774/375/125、sleepPeek 0.096774/0/750）
static NSData *SyntheticWhaleJSON(void) {
    NSDictionary *d = @{
        @"schemaVersion": @1,
        @"version": @"1.0.2",
        @"name": @{@"en": @"Whale-chan", @"zh": @"鲸鱼娘"},
        @"author": @"rullerzhou",
        @"license": @"CC BY-NC-SA 4.0",
        @"viewBox": @{@"x": @(-59.9), @"y": @(-201.8), @"width": @1169.8, @"height": @1169.8},
        @"layout": @{
            @"contentBox": @{@"x": @262, @"y": @113, @"width": @461, @"height": @709},
            @"centerX": @525.0, @"baselineY": @821.0,
            @"visibleHeightRatio": @0.47, @"baselineBottomRatio": @0.125663
        },
        @"fileViewBoxes": @{
            @"whale-chan-idle.webp": @{@"x": @0, @"y": @0, @"width": @960, @"height": @960},
            @"whale-chan-bus.webp": @{@"x": @(-59.9), @"y": @(-201.8), @"width": @1169.8, @"height": @1169.8},
            @"whale-chan-bus-left.webp": @{@"x": @(-59.9), @"y": @(-201.8), @"width": @1169.8, @"height": @1169.8}
        },
        @"states": @{
            @"idle": @[@"whale-chan-idle.webp"],
            @"working": @[@"whale-chan-working.webp"],
            @"thinking": @[@"thinking.webp"],
            @"sweeping": @[@"sweeping.webp"],
            @"juggling": @[@"juggling.webp"],
            @"carrying": @[@"carrying.webp"],
            @"attention": @[@"whale-chan-done.webp"],
            @"notification": @[@"whale-chan-notify.webp"],
            @"error": @[@"whale-chan-error.webp"],
            @"yawning": @[@"whale-chan-sleep-idle-to-dozing.webp"],
            @"dozing": @[@"whale-chan-sleep-dozing-loop.webp"],
            @"collapsing": @[@"whale-chan-sleep-dozing-to-cloud.webp"],
            @"sleeping": @[@"whale-chan-sleep-cloud-loop.webp"],
            @"waking": @[@"whale-chan-sleep-cloud-to-idle.webp"],
            @"roam": @[@"whale-chan-bus.webp"]
        },
        @"reactions": @{
            @"drag": @{@"file": @"whale-chan-drag.webp"},
            @"clickLeft": @{@"file": @"poke.webp", @"duration": @5042},
            @"clickRight": @{@"file": @"right.webp", @"duration": @3200},
            @"double": @{@"files": @[@"double.webp"], @"duration": @4000}
        },
        @"hitBoxes": @{
            @"default": @{@"x": @255, @"y": @106, @"w": @475, @"h": @724},
            @"sleeping": @{@"x": @166, @"y": @196, @"w": @669, @"h": @536}
        },
        @"fileHitBoxes": @{
            @"whale-chan-mini-idle.webp": @{@"x": @91.7, @"y": @245.3, @"w": @776.6, @"h": @454.8}
        },
        @"mirroredFiles": @{
            @"whale-chan-mini-sleep-enter.webp": @"whale-chan-mini-sleep-enter-left.webp",
            @"whale-chan-mini-sleep-idle.webp": @"whale-chan-mini-sleep-left.webp",
            @"whale-chan-mini-sleep-peek.webp": @"whale-chan-mini-sleep-peek-left.webp",
            @"whale-chan-bus.webp": @"whale-chan-bus-left.webp"
        },
        @"timings": @{
            @"minDisplay": @{@"attention": @4500, @"notification": @6722, @"error": @4208},
            @"autoReturn": @{@"attention": @4500, @"notification": @6722, @"error": @4208},
            @"yawnDuration": @5017, @"collapseDuration": @5017, @"wakeDuration": @5017,
            @"mouseIdleTimeout": @20000, @"mouseSleepTimeout": @60000, @"deepSleepTimeout": @600000
        },
        @"miniMode": @{
            @"supported": @YES,
            @"offsetRatio": @0.521647,
            @"viewBox": @{@"x": @0, @"y": @0, @"width": @960, @"height": @960},
            @"states": @{
                @"mini-enter": @[@"whale-chan-mini-enter.webp"],
                @"mini-idle": @[@"whale-chan-mini-idle.webp"],
                @"mini-peek": @[@"whale-chan-mini-peek.webp"],
                @"mini-peek-hold": @[@"whale-chan-mini-peek-hold.webp"],
                @"mini-working": @[@"whale-chan-mini-working.webp"],
                @"mini-alert": @[@"whale-chan-mini-alert.webp"],
                @"mini-happy": @[@"whale-chan-mini-happy.webp"],
                @"mini-enter-sleep": @[@"whale-chan-mini-sleep-enter.webp"],
                @"mini-sleep": @[@"whale-chan-mini-sleep-idle.webp"],
                @"mini-sleep-peek": @[@"whale-chan-mini-sleep-peek.webp"],
                @"mini-crabwalk": @[@"whale-chan-bus.webp"]
            },
            @"timings": @{
                @"autoReturn": @{@"mini-peek": @1292, @"mini-alert": @3583, @"mini-happy": @3500},
                @"minDisplay": @{@"mini-alert": @3583, @"mini-happy": @3500}
            },
            @"peek": @{@"offsetRatio": @0.096774, @"delayMs": @375, @"durationMs": @125},
            @"sleepPeek": @{@"offsetRatio": @0.096774, @"delayMs": @0, @"durationMs": @750}
        }
    };
    return [NSJSONSerialization dataWithJSONObject:d options:0 error:nil];
}

// 构造 hash-sage 1.0.0 等价合成配置（9 mini 状态、0.45 offset、无 peek/sleepPeek/mini-peek-hold/mini-sleep-peek）
static NSData *SyntheticHashJSON(void) {
    NSDictionary *d = @{
        @"schemaVersion": @1,
        @"version": @"1.0.0",
        @"name": @"Hash Sage",
        @"author": @"rullerzhou",
        @"license": @"All Rights Reserved",
        @"viewBox": @{@"x": @(-272), @"y": @(-442), @"width": @1504, @"height": @1504},
        @"layout": @{
            @"contentBox": @{@"x": @264, @"y": @142, @"width": @432, @"height": @668},
            @"centerX": @480.0, @"baselineY": @810.0,
            @"visibleHeightRatio": @0.444149, @"baselineBottomRatio": @0.167553
        },
        @"fileViewBoxes": @{
            @"hash-sage-idle.apng": @{@"x": @0, @"y": @0, @"width": @960, @"height": @960},
            @"hash-sage-roam.apng": @{@"x": @(-272), @"y": @(-442), @"width": @1504, @"height": @1504}
        },
        @"states": @{
            @"idle": @[@"hash-sage-idle.apng"],
            @"working": @[@"hash-sage-working.apng"],
            @"attention": @[@"hash-sage-attention.apng"],
            @"notification": @[@"hash-sage-notification.apng"],
            @"error": @[@"hash-sage-error.apng"],
            @"yawning": @[@"hash-sage-yawning.apng"],
            @"dozing": @[@"hash-sage-dozing.apng"],
            @"collapsing": @[@"hash-sage-collapsing.apng"],
            @"sleeping": @[@"hash-sage-sleeping.apng"],
            @"waking": @[@"hash-sage-waking.apng"],
            @"roam": @[@"hash-sage-roam.apng"]
        },
        @"reactions": @{@"drag": @{@"file": @"hash-sage-react-drag.apng"}},
        @"hitBoxes": @{@"default": @{@"x": @270, @"y": @140, @"w": @420, @"h": @675}},
        @"fileHitBoxes": @{
            @"hash-sage-mini-idle.apng": @{@"x": @190, @"y": @30, @"w": @420, @"h": @900}
        },
        @"mirroredFiles": @{
            @"hash-sage-mini-happy.apng": @"hash-sage-mini-happy-left.apng",
            @"hash-sage-mini-working.apng": @"hash-sage-mini-working-left.apng",
            @"hash-sage-roam.apng": @"hash-sage-roam-left.apng"
        },
        @"timings": @{
            @"minDisplay": @{@"attention": @5059, @"error": @3600, @"notification": @5000},
            @"autoReturn": @{@"attention": @5059, @"error": @3600, @"notification": @5000},
            @"yawnDuration": @5042, @"collapseDuration": @6042, @"wakeDuration": @5361,
            @"mouseIdleTimeout": @20000, @"mouseSleepTimeout": @60000, @"deepSleepTimeout": @600000
        },
        @"miniMode": @{
            @"supported": @YES,
            @"offsetRatio": @0.45,
            @"viewBox": @{@"x": @0, @"y": @0, @"width": @960, @"height": @960},
            @"states": @{
                @"mini-idle": @[@"hash-sage-mini-idle.apng"],
                @"mini-enter": @[@"hash-sage-mini-enter.apng"],
                @"mini-peek": @[@"hash-sage-mini-peek.apng"],
                @"mini-alert": @[@"hash-sage-mini-alert.apng"],
                @"mini-happy": @[@"hash-sage-mini-happy.apng"],
                @"mini-crabwalk": @[@"hash-sage-roam.apng"],
                @"mini-enter-sleep": @[@"hash-sage-mini-enter-sleep.apng"],
                @"mini-sleep": @[@"hash-sage-mini-sleep.apng"],
                @"mini-working": @[@"hash-sage-mini-working.apng"]
            },
            @"timings": @{
                @"minDisplay": @{@"mini-alert": @4042, @"mini-happy": @3246},
                @"autoReturn": @{@"mini-alert": @4042, @"mini-happy": @3246}
            }
        }
    };
    return [NSJSONSerialization dataWithJSONObject:d options:0 error:nil];
}

static LCUCThemeSnapshot *ActivitySnapshot(NSDictionary *root) {
    NSData *data = [NSJSONSerialization dataWithJSONObject:root options:0 error:nil];
    return [LCUCThemeSnapshot snapshotWithThemeId:kLCUCThemeIdWhale jsonData:data error:nil];
}

static void TestActivities(LCUCThemeSnapshot *whale) {
    NSArray *expected = @[@"working", @"thinking", @"sweeping", @"juggling", @"carrying", @"attention"];
    CHECK([[NSSet setWithArray:whale.activityStates] isEqual:[NSSet setWithArray:expected]], "Only decorative states");
    NSArray *mini = @[@"mini-working", @"mini-happy"];
    CHECK([[NSSet setWithArray:whale.miniActivityStates] isEqual:[NSSet setWithArray:mini]], "Safe mini pool");
    CHECK([[whale allReferencedFiles] containsObject:@"double.webp"], "Double is importable");
    NSArray *prefetch = [whale prefetchFilesForLeftSide:YES];
    CHECK(![prefetch containsObject:@"thinking.webp"] && ![prefetch containsObject:@"poke.webp"], "Lazy assets");
    CHECK([whale prefetchFilesForLeftSide:NO].count == whale.coreBootstrapFiles.count, "Only bootstrap assets are prefetched");
    LCUCThemeStateMachine *periodic = [[LCUCThemeStateMachine alloc] initWithSnapshot:whale nowMs:0];
    periodic.periodicPeekEnabled = YES;
    [periodic enterMiniNowAtMs:1 skipCrabwalk:YES];
    LCUCThemeDisplayDecision *step = [periodic advanceToMs:1300];
    NSString *restingFile = step.actualFile;
    BOOL sawActivity = NO;
    for (NSInteger index = 0; index < 50 && step.nextDeadlineMs > 0 && step.nextDeadlineMs < 24000; index++) {
        step = [periodic advanceToMs:step.nextDeadlineMs];
        if (step.positionStage == LCUCThemePosDocked && ![step.actualFile isEqual:restingFile]) sawActivity = YES;
    }
    CHECK(sawActivity, "Automatic peeks must not starve mini activities");

    NSMutableDictionary *root = [NSJSONSerialization JSONObjectWithData:SyntheticWhaleJSON()
        options:NSJSONReadingMutableContainers error:nil];
    root[@"timings"][@"mouseIdleTimeout"] = @0;
    root[@"timings"][@"mouseSleepTimeout"] = @0;
    root[@"timings"][@"autoReturn"][@"sweeping"] = @298150;
    root[@"states"] = @{@"idle": @[@"idle.webp"], @"sweeping": @[@"sweeping.webp"]};
    root[@"mirroredFiles"][@"sweeping.webp"] = @"left.webp";
    LCUCThemeSnapshot *single = ActivitySnapshot(root);
    root[@"reactions"][@"double"][@"files"] = @[@"../escape.webp"];
    CHECK(!ActivitySnapshot(root), "Reject unsafe reaction array");
    root[@"reactions"][@"double"][@"files"] = @[@"double.webp"];
    root[@"reactions"][@"double"][@"duration"] = @(-1);
    CHECK(!ActivitySnapshot(root), "Reject negative reaction duration");

    NSDictionary *ranges = @{@"low": @[@30,@45,@120,@180], @"medium": @[@20,@30,@60,@100],
                             @"high": @[@12,@18,@30,@50]};
    for (NSString *frequency in ranges) {
        NSArray<NSNumber *> *range = ranges[frequency];
        LCUCThemeStateMachine *machine = [[LCUCThemeStateMachine alloc] initWithSnapshot:single nowMs:0];
        machine.dockDelayMs = 0;
        [machine setActivityFrequency:frequency];
        double first = [machine currentDecisionAtMs:0].nextDeadlineMs;
        CHECK(first >= range[0].doubleValue * 1000 && first < range[1].doubleValue * 1000, "First interval");
        LCUCThemeDisplayDecision *beat = [machine advanceToMs:first];
        CHECK([beat.logicalState isEqual:@"idle"] && beat.taskKind == LCUCThemeTaskIdle &&
              [beat.actualFile isEqual:@"sweeping.webp"], "Decorative overlay only");
        CHECK(beat.nextDeadlineMs == first + 8000, "Clamp long compaction hold");
        [machine setActivityFrequency:frequency];
        LCUCThemeDisplayDecision *rest = [machine advanceToMs:beat.nextDeadlineMs];
        double repeat = rest.nextDeadlineMs - beat.nextDeadlineMs;
        CHECK([rest.actualFile isEqual:@"idle.webp"] && repeat >= range[2].doubleValue * 1000 &&
              repeat < range[3].doubleValue * 1000, "Repeat interval");
        [machine advanceToMs:rest.nextDeadlineMs];
        CHECK([[machine beginDragOnLeft:YES nowMs:rest.nextDeadlineMs + 1].actualFile isEqual:@"whale-chan-drag.webp"],
              "Drag interrupts beat");
    }

    LCUCThemeStateMachine *machine = [[LCUCThemeStateMachine alloc] initWithSnapshot:single nowMs:0];
    machine.dockDelayMs = 0;
    machine.assetReadyLookup = ^BOOL(NSString *file) { return [file isEqual:@"idle.webp"]; };
    LCUCThemeDisplayDecision *rest = [machine endDragToLeft:YES alreadyNearEdge:NO nowMs:0];
    CHECK(rest.nextDeadlineMs >= 12000 && rest.nextDeadlineMs < 18000, "Default high");
    LCUCThemeDisplayDecision *miss = [machine advanceToMs:rest.nextDeadlineMs];
    CHECK(miss.usedFallbackAsset && [miss.originalFile isEqual:@"sweeping.webp"] &&
          [miss.actualFile isEqual:@"idle.webp"] && miss.onLeft, "Request missing mirrored beat via fallback");
    machine.assetReadyLookup = nil;
    CHECK([[machine currentDecisionAtMs:rest.nextDeadlineMs + 1].actualFile isEqual:@"idle.webp"], "No late replay");
    CHECK([[machine advanceToMs:miss.nextDeadlineMs].actualFile isEqual:@"left.webp"], "Retry mirrored beat");

    machine = [[LCUCThemeStateMachine alloc] initWithSnapshot:whale nowMs:0];
    machine.dockDelayMs = 0;
    [machine advanceToMs:19999];
    CHECK([machine advanceToMs:20000].sleepStage == LCUCThemeSleepYawning, "Sleep preempts decorative activity");
    CHECK([machine playReaction:@"double"] == 0, "No reaction over sleep");
    BOOL open = NO;
    [machine tapAtMs:21000 didOpenSettings:&open];
    machine.dockDelayMs = 3000;
    CHECK(open && [machine playReaction:@"clickLeft"] == 5.042, "Tap wakes then reacts in seconds");
    LCUCThemeDisplayDecision *poke = [machine currentDecisionAtMs:21000];
    CHECK([poke.actualFile isEqual:@"poke.webp"] && poke.nextDeadlineMs == 26042, "Dock waits for poke");
    CHECK([machine playReaction:@"double"] == 4 && [[machine currentDecisionAtMs:21100].actualFile isEqual:@"double.webp"],
          "Double replaces poke");
    CHECK([[machine setChecking:YES nowMs:21200].logicalState isEqual:@"working"] &&
          [machine playReaction:@"clickRight"] == 0, "Real check wins");
    [machine setChecking:NO nowMs:21300];
    CHECK([machine playReaction:@"clickRight"] == 3.2, "Right click duration");
    [machine currentDecisionAtMs:21300];
    CHECK([[machine noteCheckBatch:77 hasNewUpdates:YES hadError:NO stillChecking:NO nowMs:21400].logicalState
           isEqual:@"notification"], "Notification interrupts reaction");

    machine = [[LCUCThemeStateMachine alloc] initWithSnapshot:whale nowMs:0];
    machine.assetReadyLookup = ^BOOL(NSString *file) { return ![file isEqual:@"poke.webp"]; };
    CHECK([machine playReaction:@"clickLeft"] == 0, "Missing reaction does not delay settings");
    miss = [machine currentDecisionAtMs:0];
    CHECK(miss.usedFallbackAsset && [miss.originalFile isEqual:@"poke.webp"], "Request missing poke");
    [machine enterMiniNowAtMs:1 skipCrabwalk:YES];
    rest = [machine advanceToMs:1300];
    LCUCThemeDisplayDecision *beat = [machine advanceToMs:rest.nextDeadlineMs];
    CHECK([beat.logicalState isEqual:@"mini-idle"] && ![beat.actualFile isEqual:rest.actualFile] &&
          beat.targetCenterX == rest.targetCenterX, "Docked visual preserves geometry");
    CHECK([[machine beginHoldPeekAtMs:rest.nextDeadlineMs + 1].logicalState isEqual:@"mini-peek"], "Peek wins");

    machine = [[LCUCThemeStateMachine alloc] initWithSnapshot:whale nowMs:0];
    machine.dockDelayMs = 0;
    [machine playReaction:@"double"];
    CHECK([[machine currentDecisionAtMs:100].actualFile isEqual:@"double.webp"], "Start at first decision");
    CHECK([[machine advanceToMs:4100].actualFile isEqual:@"whale-chan-idle.webp"], "Reaction ends at duration");
    [machine playReaction:@"clickLeft"];
    [machine currentDecisionAtMs:4200];
    CHECK([machine enterBackgroundAtMs:4300].nextDeadlineMs == 0, "Background cancels reaction");
    CHECK([[machine enterForegroundAtMs:4400 isChecking:NO].actualFile isEqual:@"whale-chan-idle.webp"],
          "Foreground does not replay poke");
    [machine playReaction:@"clickRight"];
    [machine currentDecisionAtMs:4500];
    [machine replaceSnapshot:single nowMs:4600];
    CHECK([[machine currentDecisionAtMs:4600].actualFile isEqual:@"idle.webp"], "Snapshot cancels old reaction");
    [machine noteCheckBatch:78 hasNewUpdates:YES hadError:NO stillChecking:NO nowMs:4700];
    [machine replaceSnapshot:whale nowMs:4800];
    CHECK(machine.lastConsumedBatchId == 78 && machine.taskKind == LCUCThemeTaskIdle,
          "Switching storage clears transient feedback without replaying an old batch");
    rest = [machine currentDecisionAtMs:4800];
    beat = [machine advanceToMs:rest.nextDeadlineMs];
    CHECK(![beat.actualFile isEqual:rest.actualFile] &&
          [[machine beginHoldPeekAtMs:rest.nextDeadlineMs + 1].actualFile isEqual:rest.actualFile],
          "Pressing the expanded pet interrupts idle activity");
}

// Position transitions must survive missing assets and repeated decision refreshes.
static void TestExpandAndCollapse(LCUCThemeSnapshot *snapshot) {
    for (NSNumber *left in @[@NO, @YES]) {
        for (NSNumber *ready in @[@NO, @YES]) {
            LCUCThemeStateMachine *machine = [[LCUCThemeStateMachine alloc] initWithSnapshot:snapshot nowMs:0];
            machine.assetReadyLookup = ^BOOL(NSString *file) {
                return ready.boolValue || ![file containsString:@"mini-enter"];
            };
            machine.clipDurationMsLookup = ^double(NSString *file) { return 100; };
            [machine endDragToLeft:left.boolValue alreadyNearEdge:YES nowMs:0];
            LCUCThemeDisplayDecision *expanded = [machine currentDecisionAtMs:0];
            LCUCThemeDisplayDecision *collapse = [machine enterMiniNowAtMs:100 skipCrabwalk:YES];
            CHECK(collapse.positionStage == LCUCThemePosEnteringMini && collapse.animatePosition,
                  "Collapse animates with ready, short, or unavailable mini-enter assets");
            CHECK_NEAR(collapse.positionAnimDurationSec, 0.28, 0.001, "Collapse movement duration");
            CHECK_NEAR(collapse.nextDeadlineMs, 380, 0.001, "Short clip cannot end movement early");
            CHECK(fabs(collapse.targetCenterX - expanded.targetCenterX) > 1, "Collapse changes horizontal position");
            LCUCThemeDisplayDecision *half = [machine advanceToMs:240];
            CHECK(half.positionStage == LCUCThemePosEnteringMini && half.animatePosition,
                  "Collapse remains transitional until movement finishes");
            CHECK_NEAR(half.positionAnimDurationSec, 0.14, 0.001, "Refresh uses remaining collapse duration");
            LCUCThemeDisplayDecision *docked = [machine advanceToMs:380];
            CHECK(docked.positionStage == LCUCThemePosDocked && !docked.animatePosition &&
                  docked.positionAnimDurationSec == 0, "Collapse settles without another animation");
            BOOL open = YES;
            LCUCThemeDisplayDecision *expand = [machine tapAtMs:2000 didOpenSettings:&open];
            CHECK(open && expand.positionStage == LCUCThemePosExpanding && expand.animatePosition,
                  "Tapping docked pet expands and opens settings in one tap");
            CHECK(!expand.miniMode && expand.alpha == 1, "Expansion restores normal canvas and opacity");
            CHECK_NEAR(expand.positionAnimDurationSec, 0.28, 0.001, "Expansion movement duration");
            CHECK_NEAR(expand.targetCenterX, expanded.targetCenterX, 0.001, "Expansion returns to normal position");
            CHECK_NEAR(expand.nextDeadlineMs, 2280, 0.001, "Expansion completion has a deadline");
            half = [machine tapAtMs:2140 didOpenSettings:&open];
            CHECK(open && half.positionStage == LCUCThemePosExpanding, "Tap during expansion still opens settings");
            CHECK_NEAR(half.positionAnimDurationSec, 0.14, 0.001, "Refresh uses remaining expansion duration");
            [machine noteCheckBatch:123 hasNewUpdates:YES hadError:NO stillChecking:NO nowMs:2200];
            CHECK(machine.lastConsumedBatchId == 0, "Result feedback waits for expansion to settle");
            expanded = [machine advanceToMs:2280];
            CHECK(expanded.positionStage == LCUCThemePosExpanded && !expanded.animatePosition &&
                  expanded.positionAnimDurationSec == 0, "Expansion settles without another animation");
            CHECK(machine.lastConsumedBatchId == 123 && [expanded.logicalState isEqual:@"notification"],
                  "Settling expansion consumes pending result once");
            [machine tapAtMs:2300 didOpenSettings:&open];
            CHECK(open, "Settled pet can open settings");
        }
    }
    LCUCThemeStateMachine *machine = [[LCUCThemeStateMachine alloc] initWithSnapshot:snapshot nowMs:0];
    [machine enterMiniNowAtMs:100 skipCrabwalk:YES];
    LCUCThemeDisplayDecision *decision = [machine advanceToMs:380];
    CHECK(decision.positionStage == LCUCThemePosEnteringMini && !decision.animatePosition,
          "Long enter clip continues after position movement finishes");
    CHECK_NEAR(decision.nextDeadlineMs, 1300, 0.001, "Long one-shot keeps its independent completion deadline");
    [machine advanceToMs:1300];
    [machine expandFromMiniAtMs:2000];
    decision = [machine expandFromMiniAtMs:2100];
    CHECK_NEAR(decision.positionAnimDurationSec, 0.18, 0.001, "Repeated expand does not rearm motion");
    decision = [machine advanceToMs:2280];
    CHECK_NEAR(decision.nextDeadlineMs, 5280, 0.001, "Dock delay starts after expansion settles");
    [machine enterMiniNowAtMs:2400 skipCrabwalk:YES];
    [machine expandFromMiniAtMs:2450];
    decision = [machine beginDragOnLeft:YES nowMs:2500];
    CHECK(decision.positionStage == LCUCThemePosDragging && !decision.animatePosition,
          "Dragging interrupts expansion and owns position");
    CHECK([machine advanceToMs:2800].positionStage == LCUCThemePosDragging, "Old expansion deadline cannot finish a drag");
    [machine endDragToLeft:YES alreadyNearEdge:YES nowMs:2900];
    [machine enterMiniNowAtMs:3000 skipCrabwalk:YES];
    [machine expandFromMiniAtMs:3100];
    decision = [machine enterBackgroundAtMs:3150];
    CHECK(decision.positionStage == LCUCThemePosExpanded && !decision.animatePosition && decision.nextDeadlineMs == 0,
          "Background cancels expansion timers");
    decision = [machine enterForegroundAtMs:6000 isChecking:NO];
    CHECK(decision.positionStage == LCUCThemePosExpanded && !decision.animatePosition,
          "Foreground does not replay expired expansion");
}

// 进入时直接以贴边收起态启动：不经过展开/入边过渡，不播进入片段
static void TestEnterDocked(LCUCThemeSnapshot *snapshot) {
    for (NSNumber *left in @[@NO, @YES]) {
        LCUCThemeStateMachine *machine = [[LCUCThemeStateMachine alloc] initWithSnapshot:snapshot nowMs:0];
        machine.assetReadyLookup = ^BOOL(NSString *file) { return YES; };
        machine.clipDurationMsLookup = ^double(NSString *file) { return 1000; };
        [machine endDragToLeft:left.boolValue alreadyNearEdge:YES nowMs:0];
        LCUCThemeDisplayDecision *expanded = [machine currentDecisionAtMs:0];
        LCUCThemeDisplayDecision *dock = [machine dockOnEnterAtMs:100];
        CHECK(dock.positionStage == LCUCThemePosDocked, "Enter docks directly without transition");
        CHECK(!dock.animatePosition && dock.positionAnimDurationSec == 0, "Enter dock has no movement animation");
        CHECK(dock.miniMode && [dock.logicalState isEqualToString:@"mini-idle"], "Enter shows docked idle state");
        CHECK(fabs(dock.targetCenterX - expanded.targetCenterX) > 1, "Enter dock moves to screen edge position");
        CHECK(dock.alpha < 0.999, "Enter dock uses docked alpha");
        LCUCThemeDisplayDecision *settled = [machine advanceToMs:500];
        CHECK(settled.positionStage == LCUCThemePosDocked && !settled.animatePosition,
              "Enter dock stays docked without replaying transition");
        // 之后短点仍可正常展开
        BOOL open = YES;
        LCUCThemeDisplayDecision *expand = [machine tapAtMs:600 didOpenSettings:&open];
        CHECK(open && expand.positionStage == LCUCThemePosExpanding && expand.animatePosition,
              "Tap after enter dock expands and opens settings");
    }
}

// 自由落点：拖到中间停在原地并保持展开；靠到左右侧边才自动收起
static void TestFreeDrop(LCUCThemeSnapshot *snapshot) {
    LCUCThemeStateMachine *machine = [[LCUCThemeStateMachine alloc] initWithSnapshot:snapshot nowMs:0];
    machine.windowBounds = CGRectMake(0, 0, 390, 844);
    machine.leftEdge = 0;
    machine.rightEdge = 390;
    machine.screenScale = 3.0;
    machine.floatSizePt = 100.0;
    machine.dockDelayMs = 3000.0;
    machine.assetReadyLookup = ^BOOL(NSString *file) { return YES; };
    machine.clipDurationMsLookup = ^double(NSString *file) { return 1000.0; };

    // 拖到中间（x=180）松手：停在原位、展开态，不排自动靠边
    LCUCThemeDisplayDecision *dec = [machine endDragAtCenterX:180.0 nearEdge:NO nowMs:0];
    CHECK(dec.positionStage == LCUCThemePosExpanded && !dec.miniMode, "Mid-screen drop stays expanded");
    CHECK_NEAR(dec.targetCenterX, 180.0, 0.01, "Mid-screen drop keeps dropped center");
    LCUCThemeDisplayDecision *later = [machine advanceToMs:10000];
    CHECK(later.positionStage == LCUCThemePosExpanded && !later.miniMode, "Mid-screen pet never auto-collapses");

    // 左侧靠边（x=10）：自动收起贴边
    dec = [machine endDragAtCenterX:10.0 nearEdge:YES nowMs:11000];
    CHECK(dec.positionStage == LCUCThemePosExpanded && !dec.miniMode, "Edge drop starts expanded before dock delay");
    later = [machine advanceToMs:11000 + 3000 + 100];
    CHECK(later.positionStage == LCUCThemePosEnteringMini || later.positionStage == LCUCThemePosDocked,
          "Edge drop auto-collapses after dock delay");

    // 右侧靠边同样收起
    LCUCThemeStateMachine *m2 = [[LCUCThemeStateMachine alloc] initWithSnapshot:snapshot nowMs:0];
    m2.windowBounds = CGRectMake(0, 0, 390, 844);
    m2.leftEdge = 0;
    m2.rightEdge = 390;
    m2.screenScale = 3.0;
    m2.floatSizePt = 100.0;
    m2.dockDelayMs = 3000.0;
    m2.assetReadyLookup = ^BOOL(NSString *file) { return YES; };
    m2.clipDurationMsLookup = ^double(NSString *file) { return 1000.0; };
    [m2 endDragAtCenterX:380.0 nearEdge:YES nowMs:0];
    later = [m2 advanceToMs:3100 + 100];
    CHECK(later.positionStage == LCUCThemePosEnteringMini || later.positionStage == LCUCThemePosDocked,
          "Right edge drop auto-collapses");
}

static void TestThemeCatalog(void) {
    NSString *digest = [@"AB" stringByPaddingToLength:64 withString:@"AB" startingAtIndex:0];
    NSMutableArray *themes = [NSMutableArray array];
    for (NSString *themeId in @[@"hash-sage", @"whale-chan", @"doraemon", @"clawd-dev-life", @"clawd-alive"]) {
        NSString *base = [NSString stringWithFormat:@"https://github.com/rullerzhou-afk/clawd-themes/releases/download/%@-v1.0.0/%@-1.0.0", themeId, themeId];
        [themes addObject:@{@"id":themeId, @"version":@"1.0.0",
            @"name":themes.count ? @{@"en":themeId} : @{@"zh":@"哈希仙人", @"en":themeId},
            @"license":@{@"spdx":@"LicenseRef-Custom"},
            @"archive":@{@"url":[base stringByAppendingString:@".clawd-theme.zip"], @"bytes":@188750975, @"sha256":digest},
            @"preview":@{@"url":[base stringByAppendingString:@".preview.webp"]}}];
    }
    NSArray *(^parse)(NSArray *) = ^NSArray *(NSArray *rows) {
        NSData *data = [NSJSONSerialization dataWithJSONObject:@{@"schemaVersion":@1, @"themes":rows} options:0 error:NULL];
        return LCUCParseThemeCatalog(data);
    };
    NSArray *entries = parse(themes);
    CHECK(entries.count == themes.count && [[entries valueForKey:@"id"] isEqual:[themes valueForKey:@"id"]],
          "All catalog themes remain in order regardless of license");
    CHECK([entries.firstObject[@"name"] isEqual:@"哈希仙人"] && [entries.lastObject[@"name"] isEqual:@"clawd-alive"],
          "Prefer zh and fall back to en");
    NSDictionary *first = entries.firstObject;
    CHECK([first[@"version"] isEqual:@"1.0.0"] && [first[@"license"] isEqual:@"LicenseRef-Custom"] &&
          [first[@"sha256"] isEqual:digest.lowercaseString] && [first[@"bytes"] isEqual:@188750975] &&
          [first[@"url"] isEqual:themes.firstObject[@"archive"][@"url"]] &&
          [first[@"preview"] isEqual:themes.firstObject[@"preview"][@"url"]], "Normalize download fields");
    CHECK(!parse([themes arrayByAddingObject:themes.firstObject]), "Reject duplicate theme IDs");
    CHECK(!parse(@[]) && !parse(@[NSNull.null]) && !LCUCParseThemeCatalog([@"[" dataUsingEncoding:NSUTF8StringEncoding]) &&
          !LCUCParseThemeCatalog([NSMutableData dataWithLength:1024 * 1024 + 1]), "Reject malformed or oversized catalog");
    NSMutableDictionary *entry = [themes.firstObject mutableCopy];
    for (NSDictionary *invalid in @[@{@"id":@"../outside"}, @{@"version":@"../"}, @{@"license":NSNull.null},
                                   @{@"name":@{}}, @{@"preview":@{@"url":@"https://invalid.example/a.preview.webp"}}]) {
        [entry addEntriesFromDictionary:invalid];
        CHECK(!parse(@[entry]), "Reject malformed catalog fields");
        entry = [themes.firstObject mutableCopy];
    }
    for (NSDictionary *invalid in @[@{@"bytes":@YES}, @{@"bytes":@0}, @{@"bytes":@1.5}, @{@"bytes":@268435457},
                                   @{@"sha256":@"bad"}, @{@"sha256":[digest stringByReplacingOccurrencesOfString:@"A" withString:@"g"]},
                                   @{@"url":@"http://github.com/unsafe.zip"}, @{@"url":themes.lastObject[@"archive"][@"url"]}]) {
        NSMutableDictionary *archive = [themes.firstObject[@"archive"] mutableCopy];
        [archive addEntriesFromDictionary:invalid];
        entry[@"archive"] = archive;
        CHECK(!parse(@[entry]), "Reject invalid archive size, digest or URL");
    }
}

static void TestExpandedCanvasFloor(void) {
    NSDictionary *themes = @{kLCUCThemeIdWhale:SyntheticWhaleJSON(), kLCUCThemeIdHash:SyntheticHashJSON()};
    for (NSString *themeId in themes) {
        LCUCThemeSnapshot *snapshot = [LCUCThemeSnapshot snapshotWithThemeId:themeId jsonData:themes[themeId] error:NULL];
        LCUCThemeStateMachine *machine = [[LCUCThemeStateMachine alloc] initWithSnapshot:snapshot nowMs:0];
        machine.floatSizePt = 100;
        LCUCThemeDisplayDecision *idle = [machine currentDecisionAtMs:0];
        CHECK([idle.logicalState isEqual:@"idle"] && !idle.miniMode &&
              CGSizeEqualToSize(idle.viewBox.size, CGSizeMake(960, 960)), "%s uses expanded idle file box", themeId.UTF8String);
        CHECK_NEAR(idle.canvasSizePt.width, 100, 0.001, "%s preserves idle width", themeId.UTF8String);
        CHECK_NEAR(idle.canvasSizePt.height, 100, 0.001, "%s preserves idle height", themeId.UTF8String);
        CHECK(CGPointEqualToPoint(idle.canvasCenterOffsetPt, CGPointZero), "%s keeps idle centered", themeId.UTF8String);
        LCUCThemeDisplayDecision *dock = [machine dockOnEnterAtMs:1];
        CHECK(dock.miniMode && CGSizeEqualToSize(dock.canvasSizePt, CGSizeMake(100, 100)),
              "%s keeps its 960-unit docked canvas", themeId.UTF8String);
    }
}

static void TestNormalizedCanvas(void) {
    NSMutableDictionary *root = [NSJSONSerialization JSONObjectWithData:SyntheticWhaleJSON()
        options:NSJSONReadingMutableContainers error:NULL];
    NSString *idle = @"whale-chan-idle.webp";
    root[@"fileViewBoxes"][idle] = @{@"x":@(-20), @"y":@(-25), @"width":@50, @"height":@50};
    root[@"layout"] = @{@"contentBox":@{@"x":@(-8), @"y":@(-12), @"width":@26, @"height":@30},
                        @"visibleHeightRatio":@0.45, @"centerXRatio":@0.6, @"baselineBottomRatio":@0.1};
    root[@"objectScale"] = @{@"fileScales":@{idle:@1.2}};
    LCUCThemeSnapshot *(^parse)(void) = ^{
        return [LCUCThemeSnapshot snapshotWithThemeId:kLCUCThemeIdWhale
            jsonData:[NSJSONSerialization dataWithJSONObject:root options:0 error:NULL] error:NULL];
    };
    LCUCThemeStateMachine *machine = [[LCUCThemeStateMachine alloc] initWithSnapshot:parse() nowMs:0];
    machine.floatSizePt = 100;
    LCUCThemeDisplayDecision *decision = [machine currentDecisionAtMs:0];
    CHECK_NEAR(decision.canvasSizePt.width, 90, 0.001, "File scale applies after normalizing a small viewBox");
    CHECK_NEAR(decision.canvasCenterOffsetPt.x, 10, 0.001, "Content midpoint lands at centerXRatio");
    CHECK_NEAR(decision.canvasCenterOffsetPt.y, 7.6, 0.001, "Negative viewBox origin preserves baseline");
    root[@"layout"] = @{@"contentBox":@{@"x":@0, @"y":@0, @"width":@480, @"height":@480},
                        @"visibleHeightRatio":@0.5, @"centerXRatio":@0.6};
    [root removeObjectForKey:@"objectScale"];
    CGPoint offset;
    LCUCThemeCanvasSizeForViewBox(decision.viewBox, 100, NO, parse(), idle, &offset);
    CHECK(CGPointEqualToPoint(offset, CGPointZero), "Equal units keep the original center");
    root[@"layout"] = @{@"centerXRatio":@YES};
    CHECK(!parse(), "Reject boolean centerXRatio");
    [root removeObjectForKey:@"layout"];
    LCUCThemeSnapshot *fallback = parse();
    CGSize size = LCUCThemeCanvasSizeForViewBox(fallback.viewBox, 100, NO, fallback, nil, NULL);
    CHECK_NEAR(size.width, 100, 0.001, "Missing layout falls back to root width");
}

static void TestCodexMetadata(void) {
    NSData *(^encode)(id) = ^NSData *(id value) { return [NSJSONSerialization dataWithJSONObject:value options:0 error:NULL]; };
    NSMutableDictionary *pet = [@{@"id":@"test-pet",@"displayName":@"Test Pet",@"spritesheetPath":@"spritesheet.webp"} mutableCopy];
    CHECK([LCUCParseCodexManifest(encode(pet), @"test-pet")[@"spriteVersionNumber"] isEqual:@1], "Missing sprite version defaults to v1");
    pet[@"spriteVersionNumber"] = @2;
    CHECK(LCUCParseCodexManifest(encode(pet), @"test-pet") != nil, "Accept v2 manifest");
    CHECK(!LCUCParseCodexManifest(encode(pet), @"other-pet"), "Manifest ID must equal folder ID");
    for (id value in @[@0,@3,@YES,@"2",NSNull.null]) {
        pet[@"spriteVersionNumber"] = value;
        CHECK(!LCUCParseCodexManifest(encode(pet), @"test-pet"), "Reject invalid sprite version");
    }
    pet[@"spriteVersionNumber"] = @1;
    pet[@"spritesheetPath"] = @"../outside.webp";
    CHECK(!LCUCParseCodexManifest(encode(pet), @"test-pet"), "Reject arbitrary sprite path");
    pet[@"spritesheetPath"] = @"spritesheet.webp";
    NSMutableDictionary *listed = [@{@"id":@"test-pet", @"displayName":@"Test Pet", @"ownerHandle":@"artist",
        @"downloadUrl":@"/api/pets/test-pet/download?v=1234", @"previewUrl":@"https://codex-pets.net/assets/preview.webp",
        @"posterUrl":@"https://codex-pets.net/assets/poster.webp"} mutableCopy];
    NSDictionary *(^parse)(NSArray *) = ^NSDictionary *(NSArray *pets) { return LCUCParseCodexPage(encode(@{@"page":@1,@"totalPages":@3,@"pets":pets})); };
    NSDictionary *page = parse(@[listed]);
    CHECK([page[@"entries"] count] == 1 && [page[@"totalPages"] isEqual:@3], "Codex page includes pagination");
    NSDictionary *entry = [page[@"entries"] firstObject];
    CHECK([entry[@"url"] isEqual:@"https://codex-pets.net/api/pets/test-pet/download?v=1234"] &&
          [entry[@"license"] isEqual:@"@artist"] && [entry[@"codex"] boolValue], "Normalize owner and download origin");
    CHECK([entry[@"preview"] isEqual:@"https://codex-pets.net/assets/poster.webp"],
          "Preview uses poster, not the 7008x104 strip previewUrl");
    CHECK([parse(@[])[@"entries"] count] == 0, "Empty search is a valid result");
    CHECK(!parse(@[listed, listed]) && !LCUCParseCodexPage(encode(@[])), "Reject duplicate IDs and invalid root");
    for (NSString *url in @[@"https://evil.test/a.zip",@"//evil.test/a.zip",@"/api/pets/other/download?v=1",
         @"/api/pets/test-pet/download?v=1&redirect=bad",@"/api/pets/test-pet/download?v=1#fragment"]) {
        listed[@"downloadUrl"] = url;
        CHECK(!parse(@[listed]), "Reject untrusted or mismatched Codex download URL");
    }
    LCUCThemeSnapshot *snapshot = LCUCCodexSnapshot(LCUCParseCodexManifest(encode(pet), @"test-pet"));
    CHECK(snapshot && [snapshot primaryFileForState:@"working" mini:NO] && [snapshot primaryFileForState:@"mini-idle" mini:YES], "Codex snapshot supports expanded and docked states");
    CHECK(CGSizeEqualToSize(snapshot.viewBox.size, CGSizeMake(192, 208)) &&
          CGRectEqualToRect(snapshot.viewBox, snapshot.miniViewBox),
          "Both modes use native Codex sprite coordinates before layout normalization");
    LCUCThemeStateMachine *machine = [[LCUCThemeStateMachine alloc] initWithSnapshot:snapshot nowMs:0];
    CHECK([[machine currentDecisionAtMs:0].actualFile isEqual:LCUCCodexRowFile(0)], "Idle uses row zero");
    machine.floatSizePt = 100;
    LCUCThemeDisplayDecision *dock = [machine dockOnEnterAtMs:1];
    CHECK(dock.miniMode && !CGRectIsEmpty(dock.viewBox), "Codex enters mini mode");
    CHECK_NEAR(dock.canvasSizePt.height, 58, 0.001, "Docked Codex uses default content height");
    CHECK_NEAR(dock.canvasSizePt.width, 58 * 192.0 / 208, 0.001, "Docked Codex preserves sprite aspect");
    CHECK(CGPointEqualToPoint(dock.canvasCenterOffsetPt, CGPointZero), "Mini ignores expanded anchoring");
    LCUCThemeDisplayDecision *drop = [machine endDragAtCenterX:200 nearEdge:NO nowMs:2];
    CHECK_NEAR(drop.canvasSizePt.height, 58, 0.001, "Dropped Codex uses default content height");
    CHECK_NEAR(drop.canvasSizePt.width, 58 * 192.0 / 208, 0.001, "Codex preserves sprite aspect");
    CHECK_NEAR(drop.canvasCenterOffsetPt.y, 16, 0.001, "Default baseline leaves five percent bottom margin");
    CHECK(CGSizeEqualToSize(dock.canvasSizePt, drop.canvasSizePt), "Codex size stays constant when undocked");
    CGSize peekSize = LCUCThemeCanvasSizeForViewBox(snapshot.miniViewBox, 56, YES, snapshot, nil, NULL);
    CHECK_NEAR(peekSize.height, 32.48, 0.001, "Codex peek geometry uses the same scale without a file");
    [machine setChecking:YES nowMs:10];
    CHECK([[machine currentDecisionAtMs:10].actualFile isEqual:LCUCCodexRowFile(7)], "Checking uses running row");
    CHECK([[snapshot primaryFileForState:@"error" mini:NO] isEqual:LCUCCodexRowFile(5)] &&
          [[snapshot primaryFileForState:@"attention" mini:NO] isEqual:LCUCCodexRowFile(4)], "Result and error rows mapped");
    CHECK(LCUCCodexRow(@"codex-row-99.webp") == -1 && LCUCThemeIsSafeAssetFileName(LCUCCodexRowFile(8),nil), "Virtual row files stay within safe asset boundary");
}

int main(void) {
    @autoreleasepool {
        TestThemeCatalog();
        TestCodexMetadata();
        TestExpandedCanvasFloor();
        TestNormalizedCanvas();
        // 1. 两套本地主题均可用；Hash 在线源尚未配置
        CHECK(LCUCThemeIsPermitted(kLCUCThemeIdWhale), "Whale must be supported");
        CHECK(LCUCThemeIsPermitted(kLCUCThemeIdHash), "Hash must be supported");
        CHECK(LCUCThemeIsPermitted(@"new-local-theme_2") &&
              !LCUCThemeIsPermitted(@"../unsafe") && !LCUCThemeIsPermitted(@"name.with.dot") &&
              !LCUCThemeIsPermitted(@"bad\\name") && !LCUCThemeIsPermitted(@"name:colon"),
              "Theme IDs use generic safe-character validation");
        CHECK([LCUCThemeExpectedExtension(@"sprite.png") isEqual:@"png"] &&
              [LCUCThemeExpectedExtension(@"sprite.apng") isEqual:@"apng"] &&
              [LCUCThemeExpectedExtension(@"sprite.webp") isEqual:@"webp"],
              "Asset extensions are inferred from the referenced filename");
        LCUCThemeApprovedSource src = {0};
        CHECK(LCUCThemeGetApprovedSource(kLCUCThemeIdWhale, &src), "Whale download source exists");
        CHECK(!LCUCThemeGetApprovedSource(kLCUCThemeIdHash, &src), "Hash online source is not configured yet");

        NSString *err = nil;
        LCUCThemeSnapshot *hash = [LCUCThemeSnapshot snapshotWithThemeId:kLCUCThemeIdHash
                                                                jsonData:SyntheticHashJSON()
                                                                   error:&err];
        CHECK(hash != nil, "Hash snapshot parses without a license gate: %s", err.UTF8String ?: "");

        // 2. 清单解析与非法输入拒绝（步骤 2）
        err = nil;
        LCUCThemeSnapshot *whale = [LCUCThemeSnapshot snapshotWithThemeId:kLCUCThemeIdWhale
                                                                 jsonData:SyntheticWhaleJSON()
                                                                    error:&err];
        CHECK(whale != nil, "Whale snapshot parse failed: %s", err.UTF8String ?: "");
        CHECK(whale.miniStates.count == 11, "Whale must have 11 mini states");
        TestActivities(whale);
        TestExpandAndCollapse(whale);
        TestEnterDocked(whale);
        TestFreeDrop(whale);
        CHECK(whale.sleepPeekSpec.hasDelayMs && whale.sleepPeekSpec.delayMs == 0.0, "Explicit 0ms delay preserved");
        CHECK([whale.mirroredFiles[@"whale-chan-mini-sleep-idle.webp"] isEqualToString:@"whale-chan-mini-sleep-left.webp"],
              "Whale non-suffix sleep mirror mapping preserved");

        // Hash 的 9 状态结构与缺省不继承鲸鱼
        CHECK(hash.miniStates.count == 9, "Hash must have 9 mini states");
        CHECK(!hash.peekSpec.hasOffsetRatio && !hash.peekSpec.hasDelayMs && !hash.peekSpec.hasDurationMs,
              "Hash missing peek fields must stay unset, not inheriting Whale");
        CHECK([hash primaryFileForState:@"mini-peek-hold" mini:YES] == nil, "Hash has no mini-peek-hold");
        CHECK([hash primaryFileForState:@"mini-sleep-peek" mini:YES] == nil, "Hash has no mini-sleep-peek");

        // 非法 schemaVersion / 路径穿越 / 错误后缀 / 非正尺寸 / 负延时
        NSMutableDictionary *bad = [[NSJSONSerialization JSONObjectWithData:SyntheticWhaleJSON() options:NSJSONReadingMutableContainers error:nil] mutableCopy];
        bad[@"schemaVersion"] = @2;
        CHECK([LCUCThemeSnapshot snapshotWithThemeId:kLCUCThemeIdWhale jsonData:[NSJSONSerialization dataWithJSONObject:bad options:0 error:nil] error:nil] == nil, "Reject schemaVersion 2");

        bad = [[NSJSONSerialization JSONObjectWithData:SyntheticWhaleJSON() options:NSJSONReadingMutableContainers error:nil] mutableCopy];
        bad[@"states"][@"idle"] = @[@"../evil.webp"];
        CHECK([LCUCThemeSnapshot snapshotWithThemeId:kLCUCThemeIdWhale jsonData:[NSJSONSerialization dataWithJSONObject:bad options:0 error:nil] error:nil] == nil, "Reject path traversal");

        bad = [[NSJSONSerialization JSONObjectWithData:SyntheticWhaleJSON() options:NSJSONReadingMutableContainers error:nil] mutableCopy];
        bad[@"states"][@"idle"] = @[@"whale-chan-idle.mp4"];
        CHECK([LCUCThemeSnapshot snapshotWithThemeId:kLCUCThemeIdWhale jsonData:[NSJSONSerialization dataWithJSONObject:bad options:0 error:nil] error:nil] == nil, "Reject wrong extension");

        bad = [[NSJSONSerialization JSONObjectWithData:SyntheticWhaleJSON() options:NSJSONReadingMutableContainers error:nil] mutableCopy];
        bad[@"viewBox"] = @{@"x": @0, @"y": @0, @"width": @0, @"height": @960};
        CHECK([LCUCThemeSnapshot snapshotWithThemeId:kLCUCThemeIdWhale jsonData:[NSJSONSerialization dataWithJSONObject:bad options:0 error:nil] error:nil] == nil, "Reject zero width viewBox");

        bad = [[NSJSONSerialization JSONObjectWithData:SyntheticWhaleJSON() options:NSJSONReadingMutableContainers error:nil] mutableCopy];
        bad[@"miniMode"][@"peek"][@"delayMs"] = @(-10);
        CHECK([LCUCThemeSnapshot snapshotWithThemeId:kLCUCThemeIdWhale jsonData:[NSJSONSerialization dataWithJSONObject:bad options:0 error:nil] error:nil] == nil, "Reject negative delay");

        // 3. 贴边与探头几何验算（文档 2.4 两组宽度，误差不超过 1 个物理像素 = 1/3 pt = 0.334 pt；这里无像素舍入下精确到 0.01）
        // W = 100 pt，窗口 [0, 390]
        // 鲸鱼中心：-2.1647 / 392.1647，探出：7.5127 / 382.4873
        LCUCThemeResolvedPeekMotion wm100 = LCUCThemeResolvePeekMotion(whale, 100.0, NO);
        CHECK_NEAR(wm100.offsetPt, 9.6774, 0.001, "Whale W=100 peek offset");
        CHECK_NEAR(wm100.delayMs, 375.0, 0.001, "Whale wake delay 375ms");
        CHECK_NEAR(wm100.durationMs, 125.0, 0.001, "Whale wake duration 125ms");

        CGFloat wLeftDock = LCUCThemeMiniDockedCenterX(0, 390, 100, whale.miniOffsetRatio, YES, 0);
        CGFloat wRightDock = LCUCThemeMiniDockedCenterX(0, 390, 100, whale.miniOffsetRatio, NO, 0);
        CGFloat wLeftPeek = LCUCThemeMiniPeekCenterX(0, 390, 100, whale.miniOffsetRatio, wm100.offsetPt, YES, 0);
        CGFloat wRightPeek = LCUCThemeMiniPeekCenterX(0, 390, 100, whale.miniOffsetRatio, wm100.offsetPt, NO, 0);
        CHECK_NEAR(wLeftDock, -2.1647, 0.01, "Whale W=100 left dock center");
        CHECK_NEAR(wRightDock, 392.1647, 0.01, "Whale W=100 right dock center");
        CHECK_NEAR(wLeftPeek, 7.5127, 0.01, "Whale W=100 left peek center");
        CHECK_NEAR(wRightPeek, 382.4873, 0.01, "Whale W=100 right peek center");
        CHECK_NEAR(wLeftDock + wRightDock, 390.0, 0.0001, "Whale dock left/right symmetry");
        CHECK_NEAR(wLeftPeek + wRightPeek, 390.0, 0.0001, "Whale peek left/right symmetry");

        // Hash W = 100 pt，窗口 [0, 390]：中心 5 / 385，探出 30 / 360，0ms 延迟，200ms 移动
        LCUCThemeResolvedPeekMotion hm100 = LCUCThemeResolvePeekMotion(hash, 100.0, NO);
        CHECK_NEAR(hm100.offsetPt, 25.0, 0.001, "Hash W=100 peek offset 25pt");
        CHECK_NEAR(hm100.delayMs, 0.0, 0.001, "Hash delay 0ms");
        CHECK_NEAR(hm100.durationMs, 200.0, 0.001, "Hash duration 200ms");
        CHECK_NEAR(LCUCThemeMiniDockedCenterX(0, 390, 100, hash.miniOffsetRatio, YES, 0), 5.0, 0.001, "Hash W=100 left dock");
        CHECK_NEAR(LCUCThemeMiniDockedCenterX(0, 390, 100, hash.miniOffsetRatio, NO, 0), 385.0, 0.001, "Hash W=100 right dock");
        CHECK_NEAR(LCUCThemeMiniPeekCenterX(0, 390, 100, hash.miniOffsetRatio, hm100.offsetPt, YES, 0), 30.0, 0.001, "Hash W=100 left peek");
        CHECK_NEAR(LCUCThemeMiniPeekCenterX(0, 390, 100, hash.miniOffsetRatio, hm100.offsetPt, NO, 0), 360.0, 0.001, "Hash W=100 right peek");

        // Hash W = 40 pt：位移封顶于隐藏宽度 40 * 0.45 = 18 pt
        LCUCThemeResolvedPeekMotion hm40 = LCUCThemeResolvePeekMotion(hash, 40.0, NO);
        CHECK_NEAR(hm40.offsetPt, 18.0, 0.001, "Hash W=40 peek offset capped at 18pt");

        // 3x 物理像素对齐验算（误差 <= 1/3 pt = 0.3334 pt）
        CGFloat wLeftDock3x = LCUCThemeMiniDockedCenterX(0, 390, 100, whale.miniOffsetRatio, YES, 3.0);
        CHECK(fabs(wLeftDock3x - (-2.1647)) <= (1.0 / 3.0 + 1e-6), "3x pixel align within 1 physical pixel");

        // 4. 镜像变体与热区投影（文档 2.3）
        BOOL fb = NO;
        NSString *resRight = LCUCThemeResolveAssetFile(whale, @"whale-chan-mini-sleep-idle.webp", NO, YES, ^BOOL(NSString *file){ return file.length > 0; }, &fb);
        CHECK([resRight isEqualToString:@"whale-chan-mini-sleep-idle.webp"] && !fb, "Right side uses original file");
        NSString *resLeftReady = LCUCThemeResolveAssetFile(whale, @"whale-chan-mini-sleep-idle.webp", YES, YES, ^BOOL(NSString *file){ return file.length > 0; }, &fb);
        CHECK([resLeftReady isEqualToString:@"whale-chan-mini-sleep-left.webp"] && !fb, "Left side uses mirrored variant when ready");
        NSString *resLeftUnready = LCUCThemeResolveAssetFile(whale, @"whale-chan-mini-sleep-idle.webp", YES, YES, ^BOOL(NSString *f){
            return ![f isEqualToString:@"whale-chan-mini-sleep-left.webp"];
        }, &fb);
        CHECK([resLeftUnready isEqualToString:@"whale-chan-mini-idle.webp"] && fb,
              "Unready text variant falls back to safe same-side mini-idle to avoid reversed text");

        // 热区补足 >= 44x44 pt 且不越出窗口
        CGRect btnFrame = CGRectMake(-52.16, 400.0, 100.0, 100.0);
        CGRect winBounds = CGRectMake(0, 0, 390, 844);
        CGRect hb = [whale resolvedHitBoxForOriginalFile:@"whale-chan-mini-idle.webp"
                                              actualFile:@"whale-chan-mini-idle.webp"
                                              isSleeping:NO];
        CGRect hitInBtn = LCUCThemeProjectHitRectInButton(btnFrame, winBounds, whale.miniViewBox, hb, YES, 44.0);
        CGRect hitInWin = CGRectOffset(hitInBtn, btnFrame.origin.x, btnFrame.origin.y);
        CHECK(hitInWin.size.width >= 43.9 && hitInWin.size.height >= 43.9, "Hit rect padded to >= 44x44 pt");
        CHECK(hitInWin.origin.x >= 0.0 && CGRectGetMaxX(hitInWin) <= 390.0, "Hit rect stays inside window bounds");

        // 5. 状态机可控时间推进（步骤 4 验收条件）
        LCUCThemeStateMachine *sm = [[LCUCThemeStateMachine alloc] initWithSnapshot:whale nowMs:1000.0];
        sm.floatSizePt = 100.0;
        sm.windowBounds = winBounds;
        sm.leftEdge = 0; sm.rightEdge = 390; sm.screenScale = 3.0;
        sm.dockDelayMs = 3000.0;
        sm.clipDurationMsLookup = ^double(NSString *file) { return file.length ? 1000.0 : 0.0; };

        // 自动靠边入边 -> 播完 mini-enter 落稳 Docked
        LCUCThemeDisplayDecision *dec = [sm advanceToMs:4000.0];
        CHECK(dec.positionStage == LCUCThemePosEnteringMini && [dec.logicalState isEqualToString:@"mini-enter"], "Enter mini at dock deadline");
        dec = [sm advanceToMs:5000.0];
        CHECK(dec.positionStage == LCUCThemePosDocked && [dec.logicalState isEqualToString:@"mini-idle"], "Settle into mini-idle");
        CHECK_NEAR(dec.targetCenterX, 392.0, 0.4, "Right docked center");

        // (a) 375ms 前松开不再探出
        dec = [sm beginHoldPeekAtMs:6000.0];
        CHECK(dec.positionStage == LCUCThemePosPeekWaitingMove && [dec.logicalState isEqualToString:@"mini-peek"],
              "Whale wake peek immediately plays mini-peek while waiting 375ms to move");
        CHECK_NEAR(dec.targetCenterX, 392.0, 0.4, "Still at docked X during 375ms delay");
        dec = [sm endHoldPeekAtMs:6200.0]; // 200ms < 375ms 提前释放
        CHECK(dec.positionStage == LCUCThemePosDocked && [dec.logicalState isEqualToString:@"mini-idle"],
              "Released before 375ms cancels move and returns to mini-idle");
        dec = [sm advanceToMs:6500.0];
        CHECK(dec.positionStage == LCUCThemePosDocked, "Never peeks out after early release");

        // (b) 鲸鱼按住满 375ms 移动、500ms 到位、1292ms 切 mini-peek-hold，释放才收回（100 轮往返无累积误差）
        for (int round = 0; round < 20; round++) {
            double t0 = 10000.0 + round * 3000.0;
            [sm beginHoldPeekAtMs:t0];
            dec = [sm advanceToMs:t0 + 375.0];
            CHECK(dec.positionStage == LCUCThemePosPeekingOut, "Start moving at 375ms");
            CHECK_NEAR(dec.targetCenterX, 382.3333, 0.4, "Target peek center");
            dec = [sm advanceToMs:t0 + 500.0];
            CHECK(dec.positionStage == LCUCThemePosPeekHolding && [dec.logicalState isEqualToString:@"mini-peek"],
                  "Arrived at 500ms, clip still playing");
            dec = [sm advanceToMs:t0 + 1292.0];
            CHECK(dec.positionStage == LCUCThemePosPeekHolding && [dec.logicalState isEqualToString:@"mini-peek-hold"],
                  "Switch to mini-peek-hold at 1292ms while still holding");
            dec = [sm endHoldPeekAtMs:t0 + 1600.0];
            CHECK(dec.positionStage == LCUCThemePosPeekingBack, "Retracting on release");
            dec = [sm advanceToMs:t0 + 1725.0];
            CHECK(dec.positionStage == LCUCThemePosDocked, "Back to docked");
        }
        CHECK_NEAR(dec.targetCenterX, LCUCThemeMiniDockedCenterX(0, 390, 100, whale.miniOffsetRatio, NO, 3.0),
                   0.0001, "Zero cumulative drift after 20 peek cycles");

        // (c) Hash 一轮回待机且位置保持探出；睡眠探头仅平移且松开不唤醒
        LCUCThemeStateMachine *hsm = [[LCUCThemeStateMachine alloc] initWithSnapshot:hash nowMs:1000.0];
        hsm.floatSizePt = 100.0; hsm.leftEdge = 0; hsm.rightEdge = 390; hsm.screenScale = 3.0;
        hsm.clipDurationMsLookup = ^double(NSString *f) {
            if ([f isEqualToString:@"hash-sage-mini-peek.apng"]) return 2400.0;
            return 1000.0;
        };
        [hsm enterMiniNowAtMs:2000.0 skipCrabwalk:YES];
        dec = [hsm advanceToMs:3000.0];
        CHECK(dec.positionStage == LCUCThemePosDocked, "Hash docked");
        dec = [hsm beginHoldPeekAtMs:3100.0];
        CHECK(dec.positionStage == LCUCThemePosPeekingOut && [dec.logicalState isEqualToString:@"mini-peek"],
              "Hash moves immediately (0ms delay)");
        CHECK_NEAR(dec.targetCenterX, 360.0, 0.01, "Hash peek X = 360");
        dec = [hsm advanceToMs:3300.0]; // 200ms 到位
        CHECK(dec.positionStage == LCUCThemePosPeekHolding && [dec.logicalState isEqualToString:@"mini-peek"], "Hash arrived");
        dec = [hsm advanceToMs:5500.0]; // 2400ms 一轮播完仍按住
        CHECK(dec.positionStage == LCUCThemePosPeekHolding && [dec.logicalState isEqualToString:@"mini-idle"],
              "Hash falls back to mini-idle after 1 round while keeping peek X");
        CHECK_NEAR(dec.targetCenterX, 360.0, 0.01, "Hash keeps peek X while holding");
        [hsm endHoldPeekAtMs:5600.0];
        dec = [hsm advanceToMs:5800.0];
        CHECK_NEAR(dec.targetCenterX, 385.0, 0.01, "Hash retracts to 385");

        // Hash 贴边满 60s 入睡 -> 睡眠探头保持 mini-sleep 仅平移 -> 松开仍为睡眠态
        [hsm advanceToMs:66000.0];
        dec = [hsm advanceToMs:67500.0]; // 进 mini-sleep
        CHECK(dec.sleepStage == LCUCThemeSleepSleeping && [dec.logicalState isEqualToString:@"mini-sleep"], "Hash mini-sleep");
        [hsm beginHoldPeekAtMs:68000.0];
        dec = [hsm advanceToMs:68200.0];
        CHECK([dec.logicalState isEqualToString:@"mini-sleep"] && fabs(dec.targetCenterX - 360.0) < 0.01,
              "Hash sleep peek only translates while keeping mini-sleep");
        [hsm endHoldPeekAtMs:68500.0];
        dec = [hsm advanceToMs:68700.0];
        CHECK(dec.sleepStage == LCUCThemeSleepSleeping && [dec.logicalState isEqualToString:@"mini-sleep"],
              "Releasing sleep peek returns to sleep base without waking");

        // (d) 检测批次去重、gChecking 清除后才消费结果、失败不误播成功
        [sm setChecking:YES nowMs:80000.0];
        dec = [sm currentDecisionAtMs:80000.0];
        CHECK([dec.logicalState isEqualToString:@"mini-working"], "Checking -> mini-working");

        // NoteCheckFinished 先到，但 gChecking 仍为 YES：继续保持 mini-working，不抢跑
        dec = [sm noteCheckBatch:101 hasNewUpdates:NO hadError:YES stillChecking:YES nowMs:81000.0];
        CHECK([dec.logicalState isEqualToString:@"mini-working"], "Result held until gChecking clears");

        // gChecking 清除：消费批次 101，出错播 mini-alert + showErrorIndicator（绝不误播 mini-happy）
        dec = [sm setChecking:NO nowMs:81050.0];
        CHECK([dec.logicalState isEqualToString:@"mini-alert"] && dec.showErrorIndicator,
              "Error batch plays mini-alert with error indicator, NOT mini-happy");

        // 同一批次 101 重复通知：去重忽略
        dec = [sm advanceToMs:85000.0]; // 3583ms 后回 mini-idle
        CHECK([dec.logicalState isEqualToString:@"mini-idle"], "Auto-return after 3583ms");
        NSUInteger genBefore = dec.generation;
        dec = [sm noteCheckBatch:101 hasNewUpdates:NO hadError:NO stillChecking:NO nowMs:85100.0];
        CHECK(dec.generation == genBefore && [dec.logicalState isEqualToString:@"mini-idle"],
              "Duplicate batchId 101 must NOT replay");

        // 新批次 102：无新更新成功 -> mini-happy
        dec = [sm noteCheckBatch:102 hasNewUpdates:NO hadError:NO stillChecking:NO nowMs:86000.0];
        CHECK([dec.logicalState isEqualToString:@"mini-happy"] && !dec.showErrorIndicator,
              "Success with no new updates plays mini-happy");
        dec = [sm advanceToMs:89500.0];
        CHECK([dec.logicalState isEqualToString:@"mini-idle"], "mini-happy auto-returns after 3500ms");

        // 新批次 103：发现新更新 -> mini-alert（无错误标记）
        dec = [sm noteCheckBatch:103 hasNewUpdates:YES hadError:NO stillChecking:NO nowMs:90000.0];
        CHECK([dec.logicalState isEqualToString:@"mini-alert"] && !dec.showErrorIndicator,
              "Fresh updates play mini-alert without error indicator");

        // (e) 后台停倒计时，回前台不补播过期探头
        [sm beginHoldPeekAtMs:95000.0];
        dec = [sm enterBackgroundAtMs:95100.0];
        CHECK(dec.nextDeadlineMs == 0.0 && dec.positionStage == LCUCThemePosDocked,
              "Background stops timers and resets peek to docked");
        dec = [sm enterForegroundAtMs:120000.0 isChecking:NO];
        CHECK(dec.positionStage == LCUCThemePosDocked && !sm.holdingPeek,
              "Foreground does not replay expired peek");

        printf("ThemeCore unit tests finished: %d passed, %d failed\n", gPass, gFail);
        return gFail == 0 ? 0 : 1;
    }
}
