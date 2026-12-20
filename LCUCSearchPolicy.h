#import <Foundation/Foundation.h>
#include <ctype.h>

// GitHub 候选搜索纯逻辑（0.9.10 本地修复）：不依赖 UIKit，可离线测试。
// 根因（2026-12-20 实查）：旧查询顺序 bundleId -> "<name> ios in:name,description"
// -> "<name> in:name"，且任一查询返回任意仓库就停。描述无字面 "ios" 的真仓库
// （WCLab / Dylix）被第二条的无关结果短路，第三条按名查永不执行；中文名 app
// （玻璃助手）只查 bundleId，永不按中文名 / bundleId 尾段查。
// 新计划：bundleId 反查保留；英文名先跑 "<name> in:name" 再跑 ios 描述查；
// 中文名跑 bundleId 尾段 in:name + 中文名 in:name,description。
// 只有按名/尾段查询已经跑过、且池中已有精确同名（或尾段精确）仓库时才可停，
// 前一条查询的无关结果（乃至同名 fork）绝不挡住按名查询。

static inline NSString *LCUCSearchSafeString(id v) {
    return [v isKindOfClass:NSString.class] ? v
         : ([v isKindOfClass:NSNumber.class] ? [v stringValue] : nil);
}
static inline NSString *LCUCSearchNormName(NSString *s) {
    s = LCUCSearchSafeString(s) ?: @"";
    NSMutableString *o = [NSMutableString string];
    for (NSUInteger i = 0; i < s.length; i++) {
        unichar c = [s characterAtIndex:i];
        if (c < 128 && isalnum((int)c)) [o appendFormat:@"%c", tolower((int)c)];
    }
    return o;
}
static inline BOOL LCUCNameHasCJK(NSString *s) {
    s = LCUCSearchSafeString(s) ?: @"";
    for (NSUInteger i = 0; i < s.length; i++) {
        unichar c = [s characterAtIndex:i];
        if ((c >= 0x4E00 && c <= 0x9FFF) || (c >= 0x3400 && c <= 0x4DBF)) return YES;
    }
    return NO;
}
// bundleId 尾段（如 com.ssdsl.qqglasshelper -> qqglasshelper）。
// 长度足够（归一化 >=5）、含字母、非通用词才可用，防 app/ios/client 这类尾段误搜误绑。
static inline NSString *LCUCBundleTail(NSString *bid) {
    NSString *b = [LCUCSearchSafeString(bid) stringByTrimmingCharactersInSet:
                   NSCharacterSet.whitespaceCharacterSet];
    if (!b.length) return nil;
    NSString *tail = [b componentsSeparatedByString:@"."].lastObject ?: @"";
    NSString *norm = LCUCSearchNormName(tail);
    if (norm.length < 5) return nil;
    BOOL hasLetter = NO;
    for (NSUInteger i = 0; i < norm.length; i++) {
        unichar c = [norm characterAtIndex:i];
        if (c >= 'a' && c <= 'z') { hasLetter = YES; break; }
    }
    if (!hasLetter) return nil;
    static NSSet *generic;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        generic = [NSSet setWithObjects:@"app", @"ios", @"iphone", @"ipad", @"client",
                   @"mobile", @"free", @"lite", @"pro", @"plus", @"main", @"core",
                   @"beta", @"release", @"official", @"application", @"software", nil];
    });
    if ([generic containsObject:norm]) return nil;
    return tail;
}
// 查询计划：@[@{@"q": 查询串, @"kind": bid|name|ios|tail|cname}, ...]，保序去重。
static inline NSArray *LCUCSearchPlan(NSString *appName, NSString *bid) {
    NSString *name = [[LCUCSearchSafeString(appName) ?: @""
        stringByReplacingOccurrencesOfString:@"\"" withString:@""]
        stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet];
    NSString *b = [LCUCSearchSafeString(bid) stringByTrimmingCharactersInSet:
                   NSCharacterSet.whitespaceCharacterSet];
    NSMutableArray *plan = [NSMutableArray array];
    NSMutableSet *seen = [NSMutableSet set];
    void (^add)(NSString *, NSString *) = ^(NSString *q, NSString *kind) {
        if (q.length && ![seen containsObject:q]) {
            [seen addObject:q];
            [plan addObject:@{@"q": q, @"kind": kind}];
        }
    };
    if (b.length) add(b, @"bid");
    NSString *an = LCUCSearchNormName(name);
    BOOL cjk = LCUCNameHasCJK(name);
    if (an.length >= 2) {
        // 按名查排在 ios 描述查之前：描述无字面 ios 的真仓库不会被无关结果短路。
        add([NSString stringWithFormat:@"%@ in:name", name], @"name");
        add([NSString stringWithFormat:@"%@ ios in:name,description", name], @"ios");
    }
    if (cjk && name.length >= 2) {
        NSString *tail = LCUCBundleTail(b);
        if (tail && ![LCUCSearchNormName(tail) isEqualToString:an])
            add([NSString stringWithFormat:@"%@ in:name", tail], @"tail");
        add([NSString stringWithFormat:@"%@ in:name,description", name], @"cname");
    } else if (an.length < 2) {
        // 无英文名也无中文名（如纯符号名）：尾段是唯一可查的名字线索。
        NSString *tail = LCUCBundleTail(b);
        if (tail) add([NSString stringWithFormat:@"%@ in:name", tail], @"tail");
    }
    return plan;
}
// 池中是否已有精确匹配：仓库名归一化 == app 英文名 / bundleId 尾段，
// 或描述含完整 bundleId（反查强命中）。
static inline BOOL LCUCPoolHasExactMatch(NSArray *poolItems, NSString *appName, NSString *bid) {
    NSString *an = LCUCSearchNormName(appName);
    NSString *tailNorm = LCUCSearchNormName(LCUCBundleTail(bid));
    NSString *b = [LCUCSearchSafeString(bid) lowercaseString];
    for (id item0 in poolItems ?: @[]) {
        if (![item0 isKindOfClass:NSDictionary.class]) continue;
        NSDictionary *item = item0;
        NSString *rn = LCUCSearchNormName(LCUCSearchSafeString(item[@"name"]) ?: @"");
        if (an.length >= 2 && [rn isEqualToString:an]) return YES;
        if (tailNorm.length >= 5 && [rn isEqualToString:tailNorm]) return YES;
        NSString *desc = [LCUCSearchSafeString(item[@"description"]) ?: @"" lowercaseString];
        if (b.length && [desc containsString:b]) return YES;
    }
    return NO;
}
// 执行 plan[index] 之前是否可停：按名/尾段查询没跑过绝不停（Dylix 第二条
// 返回同名 fork Hgbao209/dylix 时也不能停，真仓库在按名查里按星排序靠前）。
static inline BOOL LCUCSearchShouldStopBefore(NSArray *plan, NSUInteger index,
                                              NSArray *poolItems,
                                              NSString *appName, NSString *bid) {
    if (index == 0 || index >= plan.count) return NO;
    BOOL ranNameQuery = NO;
    for (NSUInteger i = 0; i < index; i++) {
        NSString *kind = plan[i][@"kind"];
        if ([kind isEqualToString:@"name"] || [kind isEqualToString:@"tail"]) {
            ranNameQuery = YES;
            break;
        }
    }
    if (!ranNameQuery) return NO;
    return LCUCPoolHasExactMatch(poolItems, appName, bid);
}
// 中文名是否出现在仓库名/描述里（中文名查询命中的评分依据）。
static inline BOOL LCUCCJKNameMatchesRepo(NSDictionary *repo, NSString *appName) {
    NSString *name = [LCUCSearchSafeString(appName) stringByTrimmingCharactersInSet:
                      NSCharacterSet.whitespaceCharacterSet];
    if (name.length < 2 || !LCUCNameHasCJK(name)) return NO;
    NSString *rn = LCUCSearchSafeString(repo[@"name"]) ?: @"";
    NSString *desc = LCUCSearchSafeString(repo[@"description"]) ?: @"";
    return [rn containsString:name] || [desc containsString:name];
}
static inline BOOL LCUCRepoTailExact(NSDictionary *repo, NSString *bid) {
    NSString *tailNorm = LCUCSearchNormName(LCUCBundleTail(bid));
    if (tailNorm.length < 5) return NO;
    NSString *rn = LCUCSearchNormName(LCUCSearchSafeString(repo[@"name"]) ?: @"");
    return [rn isEqualToString:tailNorm];
}
// 候选评分：与旧 CandidateScore 同口径（名字精确+语言+topics+描述，低分淘汰），
// 新增中文名 / bundleId 尾段精确两条入池路径。尾段/中文名路径基础分 50 可进
// 待确认（阈值 >=50），但总分封顶 99，绝不靠这两条弱信号触发 >=100 自动绑定。
static inline NSInteger LCUCCandidateScore(NSDictionary *repo, NSString *appName, NSString *bid) {
    NSString *rn = LCUCSearchNormName(LCUCSearchSafeString(repo[@"name"]) ?: @"");
    NSString *an = LCUCSearchNormName(appName);
    if (rn.length < 2) return -1;
    NSString *desc = [LCUCSearchSafeString(repo[@"description"]) ?: @"" lowercaseString];
    NSString *b = [LCUCSearchSafeString(bid) lowercaseString];
    BOOL bidInDesc = b.length && [desc containsString:b];
    NSInteger score = 0;
    BOOL capAt99 = NO;
    if (an.length >= 2) {
        if ([rn isEqualToString:an]) score += 50;
        else if ([rn hasPrefix:an] || [an hasPrefix:rn]) score += 25;
        else if ([rn containsString:an] || [an containsString:rn]) score += 15;
        else if (bidInDesc) score += 40; // bundleId 精确命中描述，名字不同也保留
        else if (LCUCRepoTailExact(repo, bid)) { score += 50; capAt99 = YES; }
        else if (LCUCCJKNameMatchesRepo(repo, appName)) { score += 50; capAt99 = YES; }
        else return -1;
    } else {
        // 中文名 app：英文名比不了，认 bundleId 精确命中描述 / 尾段精确 / 中文名命中。
        if (bidInDesc) score += 60;
        else if (LCUCRepoTailExact(repo, bid)) { score += 50; capAt99 = YES; }
        else if (LCUCCJKNameMatchesRepo(repo, appName)) { score += 50; capAt99 = YES; }
        else return -1;
    }
    NSString *lang = LCUCSearchSafeString(repo[@"language"]) ?: @"";
    if ([lang isEqualToString:@"Swift"] || [lang isEqualToString:@"Objective-C"] ||
        [lang isEqualToString:@"Objective-C++"]) score += 25;
    NSArray *topics = [repo[@"topics"] isKindOfClass:NSArray.class] ? repo[@"topics"] : @[];
    for (id t0 in topics) {
        NSString *t = LCUCSearchSafeString(t0);
        if (!t) continue;
        if ([@[@"ios", @"ipa", @"tweak", @"sideload", @"livecontainer", @"altstore",
               @"sidestore"] containsObject:t.lowercaseString]) score += 15;
    }
    if ([desc containsString:@"ios"] || [desc containsString:@"ipa"] ||
        [desc containsString:@"iphone"] || [desc containsString:@"sideload"]) score += 15;
    if (bidInDesc) score += 30;
    if ([repo[@"archived"] isKindOfClass:NSNumber.class] && [repo[@"archived"] boolValue])
        score -= 20;
    if (capAt99 && score > 99) score = 99;
    return score;
}
// iOS 信号门槛：语言/topics/描述原口径不变；尾段精确或中文名命中也算信号
// （仍须过 Release 带可安装资产门槛，且封顶 99 只进待确认，不自动绑定）。
static inline BOOL LCUCRepoHasIOSSignal(NSDictionary *repo, NSString *appName, NSString *bid) {
    NSString *lang = LCUCSearchSafeString(repo[@"language"]) ?: @"";
    if ([lang isEqualToString:@"Swift"] || [lang isEqualToString:@"Objective-C"] ||
        [lang isEqualToString:@"Objective-C++"]) return YES;
    NSString *desc = [LCUCSearchSafeString(repo[@"description"]) ?: @"" lowercaseString];
    if ([desc containsString:@"ios"] || [desc containsString:@"ipa"] ||
        [desc containsString:@"iphone"] || [desc containsString:@"sideload"]) return YES;
    NSString *b = [LCUCSearchSafeString(bid) lowercaseString];
    if (b.length && [desc containsString:b]) return YES;
    NSArray *topics = [repo[@"topics"] isKindOfClass:NSArray.class] ? repo[@"topics"] : @[];
    for (id t0 in topics) {
        NSString *t = LCUCSearchSafeString(t0);
        if (!t) continue;
        if ([@[@"ios", @"ipa", @"tweak", @"sideload", @"livecontainer", @"altstore",
               @"sidestore"] containsObject:t.lowercaseString]) return YES;
    }
    if (LCUCRepoTailExact(repo, bid)) return YES;
    if (LCUCCJKNameMatchesRepo(repo, appName)) return YES;
    return NO;
}
// 每 App 渠道选择：auto（默认，源/GitHub 都查取最新）/ source（只用源）/ github（只用 GitHub）。
static inline NSString *LCUCChannelPref(NSDictionary *prefs, NSString *bid) {
    NSString *v = LCUCSearchSafeString(prefs[bid]);
    return ([v isEqualToString:@"source"] || [v isEqualToString:@"github"]) ? v : @"auto";
}
static inline BOOL LCUCChannelAllowsSource(NSDictionary *prefs, NSString *bid) {
    return ![LCUCChannelPref(prefs, bid) isEqualToString:@"github"];
}
static inline BOOL LCUCChannelAllowsGitHub(NSDictionary *prefs, NSString *bid) {
    return ![LCUCChannelPref(prefs, bid) isEqualToString:@"source"];
}
// 用户主动选过「自动」：prefs 里显式存 auto，与没选过的默认状态区分。
// 主动选自动 = 已处理，进「其他 App」；默认状态源未匹配才待确定。
static inline BOOL LCUCChannelExplicitAuto(NSDictionary *prefs, NSString *bid) {
    return [LCUCSearchSafeString(prefs[bid]) isEqualToString:@"auto"];
}
// ---- 绑定页三区口径（0.9.15）----
// 1 GitHub 匹配（已绑定）/ 2 其他 App（源已匹配，或用户主动选了自动）/
// 3 待确定（未匹配：没绑定、源没匹配到、没主动选自动、未忽略）。
// 已忽略 App 不在绑定页分组显示，统一进设置「忽略列表」汇总（见下方
// LCUCUnifiedIgnoreEntries），取消忽略后按状态回对应区。
// 主动选自动 = 已处理进其他 App，哪怕源未匹配（行内标注源是否匹配）；
// 没选过自动的默认状态源未匹配才待确定。只用 GitHub 时源匹配不算数。
// 判定顺序：已忽略(隐藏,-1) > 已绑定 > 其他 App > 待确定。有无候选不影响归区。
// 三区不重叠、总数=已安装数-已忽略数，计数只数待确定。
static inline BOOL LCUCBoolFlag(NSDictionary *d, NSString *key) {
    return [d[key] isKindOfClass:NSNumber.class] && [d[key] boolValue];
}
static inline NSArray *LCUCCandidateItems(NSDictionary *cand) {
    return [cand[@"items"] isKindOfClass:NSArray.class] ? cand[@"items"] : @[];
}
static inline NSArray *LCUCCandidateRepos(NSArray *items) {
    NSMutableArray *repos = [NSMutableArray array];
    for (id it0 in items ?: @[]) {
        if (![it0 isKindOfClass:NSDictionary.class]) continue;
        NSString *repo = LCUCSearchSafeString(((NSDictionary *)it0)[@"repo"]);
        if (repo.length && ![repos containsObject:repo]) [repos addObject:repo];
    }
    return repos;
}
// 有合格候选的待确认子集（诊断/全部绑定用）：未绑定 + 有合格候选 +
// 未忽略 + 未处理 + 未选只用源 + 未被源覆盖。sourceCoveredBids 传
// NSSet/NSArray 均可。注意这不是待确认全口径，见下方三区函数。
static inline NSArray *LCUCVisiblePendingCandidateKeys(NSDictionary *candidates,
                                                       NSDictionary *bindings,
                                                       NSDictionary *channelPrefs,
                                                       id sourceCoveredBids) {
    NSSet *covered = [sourceCoveredBids isKindOfClass:NSSet.class] ? sourceCoveredBids
        : ([sourceCoveredBids isKindOfClass:NSArray.class]
               ? [NSSet setWithArray:sourceCoveredBids] : [NSSet set]);
    NSMutableArray *keys = [NSMutableArray array];
    for (NSString *bid in candidates.allKeys ?: @[]) {
        NSDictionary *cand = [candidates[bid] isKindOfClass:NSDictionary.class]
            ? candidates[bid] : nil;
        if (!cand) continue;
        if (LCUCSearchSafeString(bindings[bid]).length) continue;      // 已绑定
        if (!LCUCCandidateItems(cand).count) continue;                 // 无合格候选
        if (LCUCBoolFlag(cand, @"ignored")) continue;                  // 已忽略
        if (LCUCBoolFlag(cand, @"handled")) continue;                  // 已处理
        if (!LCUCChannelAllowsGitHub(channelPrefs, bid)) continue;     // 只用源
        if ([covered containsObject:bid]) continue;                    // 源已覆盖
        [keys addObject:bid];
    }
    return [keys sortedArrayUsingSelector:@selector(compare:)];
}
// 旧签名兼容：同上（无渠道/源覆盖信息时按未选只用源、未被源覆盖算）。
static inline NSArray *LCUCVisibleCandidateKeys(NSDictionary *candidates, NSDictionary *bindings) {
    return LCUCVisiblePendingCandidateKeys(candidates, bindings, nil, nil);
}
// ---- 绑定页三区（0.9.15）：GitHub 匹配 / 其他 App / 待确定 ----
// 判定表（绑定×源匹配×渠道(默认/主动自动/只源/只GitHub)×忽略×有候选）：
//   已忽略（App 忽略）                       -> -1 不在绑定页，进设置忽略列表
//   已绑定                                   -> 0 GitHub 匹配
//   未绑定 + 未忽略 + 主动选自动             -> 1 其他 App（源匹配与否都进）
//   未绑定 + 未忽略 + 渠道允许源 + 源已匹配  -> 1 其他 App
//   其余未绑定未忽略                         -> 2 待确定
// 有无候选不影响归区。GitHub 匹配区只数已安装的绑定，未安装旧绑定不占区。
// 版本忽略（忽略此版本）不影响归区，只进设置忽略列表标注。
static inline NSInteger LCUCBindingZone(NSString *bid, NSDictionary *candidates,
                                        NSDictionary *bindings,
                                        NSDictionary *channelPrefs,
                                        id sourceCoveredBids) {
    NSDictionary *cand = [candidates[bid] isKindOfClass:NSDictionary.class]
        ? candidates[bid] : nil;
    if (cand && LCUCBoolFlag(cand, @"ignored")) return -1;     // 已忽略：绑定页不显示
    if (LCUCSearchSafeString(bindings[bid]).length) return 0; // GitHub 匹配
    if (LCUCChannelExplicitAuto(channelPrefs, bid)) return 1;  // 主动选自动=已处理
    NSSet *covered = [sourceCoveredBids isKindOfClass:NSSet.class] ? sourceCoveredBids
        : ([sourceCoveredBids isKindOfClass:NSArray.class]
               ? [NSSet setWithArray:sourceCoveredBids] : [NSSet set]);
    if (LCUCChannelAllowsSource(channelPrefs, bid) && [covered containsObject:bid])
        return 1;                                               // 源已匹配
    return 2;                                                   // 待确定
}
static inline NSArray *LCUCBindingZoneKeys(NSArray *installedBids,
                                           NSDictionary *candidates,
                                           NSDictionary *bindings,
                                           NSDictionary *channelPrefs,
                                           id sourceCoveredBids,
                                           NSInteger zone) {
    NSMutableArray *keys = [NSMutableArray array];
    for (id bid0 in installedBids ?: @[]) {
        NSString *bid = LCUCSearchSafeString(bid0);
        if (!bid.length || [keys containsObject:bid]) continue;
        if (LCUCBindingZone(bid, candidates, bindings, channelPrefs,
                            sourceCoveredBids) == zone)
            [keys addObject:bid];
    }
    return [keys sortedArrayUsingSelector:@selector(compare:)];
}
static inline NSArray *LCUCBindingBoundKeys(NSArray *installedBids,
                                            NSDictionary *candidates,
                                            NSDictionary *bindings,
                                            NSDictionary *channelPrefs,
                                            id sourceCoveredBids) {
    return LCUCBindingZoneKeys(installedBids, candidates, bindings, channelPrefs,
                               sourceCoveredBids, 0);
}
static inline NSArray *LCUCBindingOtherKeys(NSArray *installedBids,
                                            NSDictionary *candidates,
                                            NSDictionary *bindings,
                                            NSDictionary *channelPrefs,
                                            id sourceCoveredBids) {
    return LCUCBindingZoneKeys(installedBids, candidates, bindings, channelPrefs,
                               sourceCoveredBids, 1);
}
static inline NSArray *LCUCBindingPendingKeys(NSArray *installedBids,
                                              NSDictionary *candidates,
                                              NSDictionary *bindings,
                                              NSDictionary *channelPrefs,
                                              id sourceCoveredBids) {
    return LCUCBindingZoneKeys(installedBids, candidates, bindings, channelPrefs,
                               sourceCoveredBids, 2);
}
static inline NSArray *LCUCBindingIgnoredKeys(NSArray *installedBids,
                                              NSDictionary *candidates,
                                              NSDictionary *bindings,
                                              NSDictionary *channelPrefs,
                                              id sourceCoveredBids) {
    return LCUCBindingZoneKeys(installedBids, candidates, bindings, channelPrefs,
                               sourceCoveredBids, -1);
}
// 设置忽略列表统一收录（唯一汇总入口）：App 忽略（候选表 ignored 标记，
// 绑定页忽略/长按忽略都写这里）+ 版本忽略（ignoredVersions bid->版本）。
// 同一 App 两种都有时出两条、分别标注 type=app/version，取消互不影响。
// installedNames: bid->App 名（可空，缺名回退候选 appName 再回退 bid）。
// 现有数据原地读取即迁移，不丢；排序按 bid、app 在 version 前。
static inline NSArray *LCUCUnifiedIgnoreEntries(NSDictionary *candidates,
                                                NSDictionary *ignoredVersions,
                                                NSDictionary *installedNames) {
    NSMutableSet *bids = [NSMutableSet set];
    for (NSString *bid in candidates.allKeys ?: @[]) {
        NSDictionary *cand = [candidates[bid] isKindOfClass:NSDictionary.class]
            ? candidates[bid] : nil;
        if (cand && LCUCBoolFlag(cand, @"ignored")) [bids addObject:bid];
    }
    for (NSString *bid in ignoredVersions.allKeys ?: @[])
        if (LCUCSearchSafeString(ignoredVersions[bid]).length) [bids addObject:bid];
    NSMutableArray *entries = [NSMutableArray array];
    for (NSString *bid in [bids.allObjects sortedArrayUsingSelector:@selector(compare:)]) {
        NSDictionary *cand = [candidates[bid] isKindOfClass:NSDictionary.class]
            ? candidates[bid] : nil;
        NSString *name = LCUCSearchSafeString(installedNames[bid]);
        if (!name.length) name = LCUCSearchSafeString(cand[@"appName"]);
        if (!name.length) name = bid;
        if (cand && LCUCBoolFlag(cand, @"ignored"))
            [entries addObject:@{@"bid": bid, @"type": @"app", @"appName": name}];
        NSString *ver = LCUCSearchSafeString(ignoredVersions[bid]);
        if (ver.length)
            [entries addObject:@{@"bid": bid, @"type": @"version",
                                 @"appName": name, @"version": ver}];
    }
    return entries;
}
// 待确定行内原因：候选有无 × 源是否匹配到，行内标注清楚。
static inline NSString *LCUCBindingPendingReason(NSString *bid, NSDictionary *candidates,
                                                 id sourceCoveredBids) {
    NSSet *covered = [sourceCoveredBids isKindOfClass:NSSet.class] ? sourceCoveredBids
        : ([sourceCoveredBids isKindOfClass:NSArray.class]
               ? [NSSet setWithArray:sourceCoveredBids] : [NSSet set]);
    NSDictionary *cand = [candidates[bid] isKindOfClass:NSDictionary.class]
        ? candidates[bid] : nil;
    BOOL hasCand = cand && LCUCCandidateItems(cand).count;
    BOOL srcHit = [covered containsObject:bid];
    if (hasCand) return srcHit ? @"candidates-source" : @"candidates-nosource";
    if (srcHit) return @"source-covered";
    if (cand) return @"no-candidates-nosource";
    return @"not-searched-nosource";
}
// 其他 App 行内原因：主动自动×源匹配与否 / 只用源源已匹配 / 默认源已匹配。
static inline NSString *LCUCBindingOtherReason(NSString *bid, NSDictionary *channelPrefs,
                                               id sourceCoveredBids) {
    NSSet *covered = [sourceCoveredBids isKindOfClass:NSSet.class] ? sourceCoveredBids
        : ([sourceCoveredBids isKindOfClass:NSArray.class]
               ? [NSSet setWithArray:sourceCoveredBids] : [NSSet set]);
    BOOL srcHit = [covered containsObject:bid];
    if (LCUCChannelExplicitAuto(channelPrefs, bid))
        return srcHit ? @"auto-source" : @"auto-nosource";
    if (!LCUCChannelAllowsGitHub(channelPrefs, bid)) return @"source-only";
    return @"auto-source";
}
// 待确定计数：只数待确定区（设置页与检测汇总共用）。
static inline NSInteger LCUCPendingCount(NSArray *installedBids,
                                         NSDictionary *candidates,
                                         NSDictionary *bindings,
                                         NSDictionary *channelPrefs,
                                         id sourceCoveredBids) {
    return (NSInteger)LCUCBindingPendingKeys(installedBids, candidates,
                                             bindings, channelPrefs,
                                             sourceCoveredBids).count;
}
// 用户处理候选后写回的条目：保留候选与搜索时间（重搜节奏不变），
// handledRepos 记下当时见过的仓库，新仓库出现才重新进待确认。
static inline NSDictionary *LCUCHandledCandidateEntry(NSDictionary *cand,
                                                      NSString *appName,
                                                      NSString *localVersion,
                                                      NSTimeInterval now) {
    NSMutableDictionary *e = [NSMutableDictionary dictionary];
    e[@"appName"] = LCUCSearchSafeString(cand[@"appName"]) ?: (appName ?: @"");
    e[@"localVersion"] = LCUCSearchSafeString(cand[@"localVersion"]) ?: (localVersion ?: @"");
    e[@"items"] = LCUCCandidateItems(cand);
    e[@"ts"] = [cand[@"ts"] isKindOfClass:NSNumber.class] ? cand[@"ts"] : @(now);
    e[@"handled"] = @YES;
    e[@"handledAt"] = @(now);
    e[@"handledRepos"] = LCUCCandidateRepos(LCUCCandidateItems(cand));
    if (LCUCBoolFlag(cand, @"ignored")) e[@"ignored"] = @YES;
    return e;
}
// 搜索结果写回时与旧条目对账：旧条目已忽略/已处理且新结果没有新仓库 ->
// 保留忽略/已处理状态（不复活）；出现 handledRepos 之外的新合格仓库 ->
// 清忽略/已处理，重新进待确认。未处理条目直接用新结果。
static inline NSDictionary *LCUCReconcileCandidateEntry(NSDictionary *old,
                                                        NSString *appName,
                                                        NSString *localVersion,
                                                        NSArray *newItems,
                                                        NSTimeInterval now) {
    NSMutableDictionary *e = [NSMutableDictionary dictionary];
    e[@"appName"] = appName ?: @"";
    e[@"localVersion"] = localVersion ?: @"";
    e[@"items"] = newItems ?: @[];
    e[@"ts"] = @(now);
    BOOL wasIgnored = LCUCBoolFlag(old, @"ignored");
    BOOL wasHandled = LCUCBoolFlag(old, @"handled");
    if (!wasIgnored && !wasHandled) return e;
    NSArray *handledRepos = [old[@"handledRepos"] isKindOfClass:NSArray.class]
        ? old[@"handledRepos"] : LCUCCandidateRepos(LCUCCandidateItems(old));
    BOOL hasNewRepo = NO;
    for (NSString *repo in LCUCCandidateRepos(newItems))
        if (![handledRepos containsObject:repo]) { hasNewRepo = YES; break; }
    // 明确 App 忽略永不因新仓库复活（用户已表态不管此 App）；
    // 仅 handled（处理过候选）出现新仓库才重新进待确认。
    if (hasNewRepo && !wasIgnored) return e;
    if (wasIgnored) e[@"ignored"] = @YES;
    if (wasHandled) {
        e[@"handled"] = @YES;
        e[@"handledAt"] = [old[@"handledAt"] isKindOfClass:NSNumber.class]
            ? old[@"handledAt"] : @(now);
    }
    e[@"handledRepos"] = handledRepos;
    return e;
}
// 是否该（重）搜索候选：无条目必搜；空候选/已忽略/已处理按降频节奏重搜
// （手动 1 小时/自动 24 小时，为的是发现新合格仓库）；有候选未处理不重搜。
static inline BOOL LCUCShouldResearchCandidate(NSDictionary *cand,
                                               NSTimeInterval now, BOOL force) {
    if (![cand isKindOfClass:NSDictionary.class]) return YES;
    if (LCUCBoolFlag(cand, @"ignored")) return NO; // 明确忽略不重搜、不复活
    if (LCUCCandidateItems(cand).count &&
        !LCUCBoolFlag(cand, @"ignored") && !LCUCBoolFlag(cand, @"handled")) return NO;
    NSTimeInterval ts = [cand[@"ts"] isKindOfClass:NSNumber.class]
        ? [cand[@"ts"] doubleValue] : 0;
    return now - ts > (force ? 3600 : 24 * 3600);
}
// 升级一次性清理：只删空候选缓存（items 为空且未忽略未处理）与已绑定 app
// 的候选残留；保留有候选、ignored、handled（已处理状态不能丢）。bindings 不动。
static inline NSDictionary *LCUCPruneCandidatesForUpgrade(NSDictionary *candidates,
                                                           NSDictionary *bindings) {
    NSMutableDictionary *out = [NSMutableDictionary dictionary];
    for (NSString *bid in candidates.allKeys ?: @[]) {
        NSDictionary *cand = [candidates[bid] isKindOfClass:NSDictionary.class]
            ? candidates[bid] : nil;
        if (!cand) continue;
        if (LCUCBoolFlag(cand, @"ignored") || LCUCBoolFlag(cand, @"handled")) {
            out[bid] = cand; continue;
        }
        if (LCUCSearchSafeString(bindings[bid]).length) continue;
        if (!LCUCCandidateItems(cand).count) continue;
        out[bid] = cand;
    }
    return out;
}
