#import <Foundation/Foundation.h>
#import "LCUCSearchPolicy.h"
#include <stdio.h>
static int pass=0,fail=0;
#define CHECK(c,m) do{if(c)pass++;else{fail++;fprintf(stderr,"[FAIL] %s\n",m);}}while(0)
static NSArray *Queries(NSArray *plan){ return [plan valueForKey:@"q"]; }
static NSDictionary *Repo(NSString *name,NSString *desc,NSString *lang,NSArray *topics){
    return @{@"name":name?:@"",@"description":desc?:@"",@"language":lang?:@"",
             @"topics":topics?:@[],@"archived":@NO};
}
int main(void){@autoreleasepool{
 // ---- 查询计划：英文名必须跑 in:name，且排在 ios 描述查之前 ----
 NSArray *dylix=LCUCSearchPlan(@"Dylix",@"com.dylix.app");
 CHECK(dylix.count==3,"dylix plan 3 queries");
 CHECK([Queries(dylix)[0] isEqualToString:@"com.dylix.app"],"dylix bid first");
 CHECK([Queries(dylix)[1] isEqualToString:@"Dylix in:name"],"dylix in:name second");
 CHECK([Queries(dylix)[2] isEqualToString:@"Dylix ios in:name,description"],"dylix ios desc third");
 NSArray *wclab=LCUCSearchPlan(@"WCLab",@"com.huami.wclab");
 CHECK([Queries(wclab) containsObject:@"WCLab in:name"],"wclab in:name present");
 CHECK([Queries(wclab) indexOfObject:@"WCLab in:name"]<
       [Queries(wclab) indexOfObject:@"WCLab ios in:name,description"],"wclab in:name before ios");

 // ---- 短路修复：按名查没跑过绝不停（旧逻辑 pool 非空就停）----
 // Dylix 场景：bid 查 0 条、ios 描述查返回无关/同名 fork 时，in:name 仍必须执行。
 NSArray *forkPool=@[Repo(@"Dylix-iOS",@"iOS app",@"Swift",@[]),
                     Repo(@"dylix",@"fork",@"Swift",@[])];
 CHECK(!LCUCSearchShouldStopBefore(dylix,1,forkPool,@"Dylix",@"com.dylix.app"),
       "dylix: fork pool does not block in:name");
 CHECK(!LCUCSearchShouldStopBefore(dylix,1,@[],@"Dylix",@"com.dylix.app"),
       "dylix: empty pool does not block in:name");
 // WCLab 场景：ios 描述查只返回 BugLab（描述含 WCLab/iOS），in:name 仍执行。
 NSArray *bugPool=@[Repo(@"BugLab",@"WCLab iOS helper",@"Swift",@[])];
 CHECK(!LCUCSearchShouldStopBefore(wclab,1,bugPool,@"WCLab",@"com.huami.wclab"),
       "wclab: BugLab does not block in:name");
 // 按名查跑过且池中有精确同名 -> 可停，省一次 ios 描述查（节流额度）。
 NSArray *truePool=@[Repo(@"dylix",@"iPhone/iPad",@"Objective-C",@[])];
 CHECK(LCUCSearchShouldStopBefore(dylix,2,truePool,@"Dylix",@"com.dylix.app"),
       "dylix: exact after in:name may stop");
 // 按名查跑过但无精确同名 -> 继续 ios 描述查，不漏改名仓库。
 CHECK(!LCUCSearchShouldStopBefore(dylix,2,bugPool,@"Dylix",@"com.dylix.app"),
       "dylix: no exact keeps searching");
 CHECK(!LCUCSearchShouldStopBefore(dylix,0,truePool,@"Dylix",@"com.dylix.app"),
       "never stop before first query");

 // ---- 中文名计划：玻璃助手 bid + 尾段 in:name + 中文名 in:name,description ----
 NSArray *glass=LCUCSearchPlan(@"玻璃助手",@"com.ssdsl.qqglasshelper");
 CHECK(glass.count==3,"glass plan 3 queries");
 CHECK([Queries(glass)[0] isEqualToString:@"com.ssdsl.qqglasshelper"],"glass bid first");
 CHECK([Queries(glass)[1] isEqualToString:@"qqglasshelper in:name"],"glass tail in:name");
 CHECK([Queries(glass)[2] isEqualToString:@"玻璃助手 in:name,description"],"glass cname query");
 CHECK(!LCUCSearchShouldStopBefore(glass,1,@[],@"玻璃助手",@"com.ssdsl.qqglasshelper"),
       "glass: tail query not blocked");
 CHECK(LCUCSearchShouldStopBefore(glass,2,@[Repo(@"QQGlassHelper",@"",@"",@[])],
       @"玻璃助手",@"com.ssdsl.qqglasshelper"),"glass: tail exact may stop before cname");
 // 尾段通用/太短不用
 CHECK(LCUCBundleTail(@"com.dylix.app")==nil,"tail app generic rejected");
 CHECK(LCUCBundleTail(@"com.example.ios")==nil,"tail ios generic rejected");
 CHECK(LCUCBundleTail(@"com.example.ab")==nil,"tail too short rejected");
 CHECK(LCUCBundleTail(@"com.example.12345")==nil,"tail digits rejected");
 CHECK([LCUCBundleTail(@"com.ssdsl.qqglasshelper") isEqualToString:@"qqglasshelper"],"tail extracted");
 // 中英混合名：英文查询 + 中文名 + 尾段都在
 NSArray *mixed=LCUCSearchPlan(@"玻璃助手 Pro",@"com.ssdsl.qqglasshelper");
 CHECK([Queries(mixed) containsObject:@"玻璃助手 Pro in:name"],"mixed name query");
 CHECK([Queries(mixed) containsObject:@"玻璃助手 Pro in:name,description"],"mixed cname query");
 CHECK([Queries(mixed) containsObject:@"qqglasshelper in:name"],"mixed tail query");

 // ---- 评分：真仓库进池，无关淘汰，尾段/中文名封顶 99 不自动绑 ----
 NSInteger dylixScore=LCUCCandidateScore(Repo(@"dylix",@"iPhone/iPad app",@"Objective-C",@[]),
                                         @"Dylix",@"com.dylix.app");
 CHECK(dylixScore>=50,"dylix true repo eligible");
 CHECK(LCUCRepoHasIOSSignal(Repo(@"dylix",@"iPhone/iPad app",@"Objective-C",@[]),
       @"Dylix",@"com.dylix.app"),"dylix ios signal");
 CHECK(LCUCCandidateScore(Repo(@"BugLab",@"WCLab iOS helper",@"Swift",@[]),
       @"WCLab",@"com.huami.wclab")==-1,"buglab rejected");
 NSInteger wclabScore=LCUCCandidateScore(Repo(@"WCLab",@"微信实验室工具",@"Swift",@[]),
                                         @"WCLab",@"com.huami.wclab");
 CHECK(wclabScore>=50,"wclab true repo eligible despite no literal ios");
 // 玻璃助手：尾段精确，语言/描述全无信号也能进待确认（仍须 Release 资产门槛）
 NSDictionary *glassRepo=Repo(@"QQGlassHelper",@"QQ 玻璃助手工具",@"",@[]);
 NSInteger glassScore=LCUCCandidateScore(glassRepo,@"玻璃助手",@"com.ssdsl.qqglasshelper");
 CHECK(glassScore>=50,"glass tail exact eligible");
 CHECK(glassScore<100,"glass tail exact not auto-bind");
 CHECK(LCUCRepoHasIOSSignal(glassRepo,@"玻璃助手",@"com.ssdsl.qqglasshelper"),
       "glass tail exact ios signal");
 // 尾段精确 + 语言 + topics + 描述全满也封顶 99
 NSDictionary *glassFull=Repo(@"QQGlassHelper",@"iOS ipa sideload 玻璃助手",@"Swift",
                              @[@"ios",@"ipa",@"tweak",@"sideload"]);
 CHECK(LCUCCandidateScore(glassFull,@"玻璃助手",@"com.ssdsl.qqglasshelper")==99,
       "glass full signals capped 99");
 // 中文名命中描述（仓库名英文不同）进待确认且封顶
 NSDictionary *cnameRepo=Repo(@"GlassHelperTool",@"玻璃助手 iOS 版",@"Swift",@[@"ios"]);
 NSInteger cnameScore=LCUCCandidateScore(cnameRepo,@"玻璃助手",@"com.ssdsl.qqglasshelper");
 CHECK(cnameScore>=50&&cnameScore<100,"cname desc match eligible capped");
 // 中文名 app 无关仓库仍淘汰
 CHECK(LCUCCandidateScore(Repo(@"OtherTool",@"无关工具",@"Swift",@[]),
       @"玻璃助手",@"com.ssdsl.qqglasshelper")==-1,"glass unrelated rejected");
 // 旧强信号不变：bundleId 进描述仍可 >=100（高置信自动绑口径不变）
 NSDictionary *bidRepo=Repo(@"RenamedApp",@"com.example.renamedapp ios",@"Swift",@[@"ios"]);
 CHECK(LCUCCandidateScore(bidRepo,@"玻璃助手",@"com.example.renamedapp")>=100,
       "bid in desc strong signal preserved");
 // 英文精确名旧口径不变
 CHECK(LCUCCandidateScore(Repo(@"StikDebug",@"iOS debugger",@"Swift",@[@"ios"]),
       @"StikDebug",@"com.example.stikdebug")>=100,"english exact scoring preserved");

 // ---- 已绑定不进待确认（StikDebug 旧空候选残留）----
 NSDictionary *cands=@{
   @"com.example.stikdebug":@{@"appName":@"StikDebug",@"items":@[],@"ts":@1},
   @"com.dylix.app":@{@"appName":@"Dylix",@"items":@[@{@"repo":@"yangokok886/dylix"}],@"ts":@1},
   @"com.huami.wclab":@{@"appName":@"WCLab",@"items":@[],@"ts":@1},
 };
 NSDictionary *bindings=@{@"com.example.stikdebug":@"owner/StikDebug"};
 NSArray *visible=LCUCVisibleCandidateKeys(cands,bindings);
 CHECK(![visible containsObject:@"com.example.stikdebug"],"bound stikdebug hidden");
 CHECK([visible containsObject:@"com.dylix.app"],"unbound candidate visible");
 CHECK(LCUCVisibleCandidateKeys(cands,bindings).count==1,"candidate pending bound excluded");
 // 已绑定但有候选残留也不算待确认
 NSDictionary *cands2=@{@"a.b":@{@"items":@[@{@"repo":@"o/r"}]}};
 CHECK(LCUCVisibleCandidateKeys(cands2,@{@"a.b":@"o/r"}).count==0,"bound with items not candidate pending");

 // ---- 升级一次性清理：清空候选+已绑定残留，保留有候选/ignored ----
 NSDictionary *old=@{
   @"empty.bid":@{@"appName":@"Dylix",@"items":@[],@"ts":@1},
   @"has.bid":@{@"appName":@"WCLab",@"items":@[@{@"repo":@"huami1314/WCLab"}],@"ts":@1},
   @"ignored.bid":@{@"appName":@"X",@"items":@[],@"ts":@1,@"ignored":@YES},
   @"bound.bid":@{@"appName":@"StikDebug",@"items":@[],@"ts":@1},
   @"bounditems.bid":@{@"appName":@"Y",@"items":@[@{@"repo":@"o/y"}],@"ts":@1},
   @"boundignored.bid":@{@"appName":@"Z",@"items":@[],@"ts":@1,@"ignored":@YES},
 };
 NSDictionary *pruned=LCUCPruneCandidatesForUpgrade(old,
     @{@"bound.bid":@"o/stik",@"bounditems.bid":@"o/y",@"boundignored.bid":@"o/z"});
 CHECK(pruned[@"empty.bid"]==nil,"prune empty cache");
 CHECK(pruned[@"has.bid"]!=nil,"keep candidates");
 CHECK(pruned[@"ignored.bid"]!=nil,"keep ignored");
 CHECK(pruned[@"bound.bid"]==nil,"prune bound empty residue");
 CHECK(pruned[@"bounditems.bid"]==nil,"prune bound candidate residue");
 CHECK(pruned[@"boundignored.bid"]!=nil,"keep bound ignored intent");
 CHECK(pruned.count==3,"prune exact kept count");

 // channel prefs: auto default both, source-only, github-only, invalid->auto
 NSDictionary *cp=@{@"a.bid":@"source",@"b.bid":@"github",@"c.bid":@"bogus"};
 CHECK(LCUCChannelAllowsSource(cp,@"x.bid")&&LCUCChannelAllowsGitHub(cp,@"x.bid"),"channel auto default both");
 CHECK(LCUCChannelAllowsSource(cp,@"a.bid")&&!LCUCChannelAllowsGitHub(cp,@"a.bid"),"channel source only");
 CHECK(!LCUCChannelAllowsSource(cp,@"b.bid")&&LCUCChannelAllowsGitHub(cp,@"b.bid"),"channel github only");
 CHECK(LCUCChannelAllowsSource(cp,@"c.bid")&&LCUCChannelAllowsGitHub(cp,@"c.bid"),"channel invalid auto");
 CHECK([LCUCChannelPref(nil,@"a.bid") isEqualToString:@"auto"],"channel nil prefs auto");

 // ---- 待确认状态（0.9.12）：只显示未处理且有合格候选 ----
 NSDictionary *itemA=@{@"repo":@"o/a"}, *itemB=@{@"repo":@"o/b"};
 NSDictionary *pend=@{
   @"pend.bid":@{@"appName":@"P",@"items":@[itemA],@"ts":@100},
   @"empty.bid":@{@"appName":@"Apps Manager",@"items":@[],@"ts":@100},
   @"ignored.bid":@{@"appName":@"I",@"items":@[itemA],@"ts":@100,@"ignored":@YES},
   @"handled.bid":@{@"appName":@"H",@"items":@[itemA],@"ts":@100,@"handled":@YES,
                     @"handledRepos":@[@"o/a"]},
   @"bound.bid":@{@"appName":@"B",@"items":@[itemA],@"ts":@100},
   @"srconly.bid":@{@"appName":@"S",@"items":@[itemA],@"ts":@100},
   @"covered.bid":@{@"appName":@"Reloc",@"items":@[itemA],@"ts":@100},
   @"ghonly.bid":@{@"appName":@"G",@"items":@[itemA],@"ts":@100},
 };
 NSDictionary *pendBind=@{@"bound.bid":@"o/bound"};
 NSDictionary *pendChan=@{@"srconly.bid":@"source",@"ghonly.bid":@"github"};
 NSArray *pv=LCUCVisiblePendingCandidateKeys(pend,pendBind,pendChan,@[@"covered.bid"]);
 CHECK(pv.count==2&&[pv containsObject:@"pend.bid"]&&[pv containsObject:@"ghonly.bid"],
       "pending only unhandled with candidates");
 CHECK(pv.count==2,"candidate pending subset matches");
 CHECK(![LCUCVisibleCandidateKeys(pend,pendBind) containsObject:@"empty.bid"],
       "empty candidates not pending");
 CHECK(![LCUCVisibleCandidateKeys(pend,pendBind) containsObject:@"ignored.bid"],
       "ignored not pending");
 CHECK(![LCUCVisibleCandidateKeys(pend,pendBind) containsObject:@"handled.bid"],
       "handled not pending");
 // 处理后写 handled：保留候选与搜索时间，记录见过的仓库
 NSDictionary *handledE=LCUCHandledCandidateEntry(pend[@"pend.bid"],nil,nil,200);
 CHECK([handledE[@"handled"] boolValue]&&[handledE[@"handledRepos"] isEqual:@[@"o/a"]],
       "handled entry records repos");
 CHECK([handledE[@"ts"] doubleValue]==100,"handled entry keeps search ts");
 CHECK(![LCUCVisibleCandidateKeys(@{@"pend.bid":handledE},@{}) containsObject:@"pend.bid"],
       "handled entry leaves pending");
 // 再检测对账：同仓库不复活，新仓库才重进待确认
 NSDictionary *same=LCUCReconcileCandidateEntry(handledE,@"P",@"1.0",@[itemA],300);
 CHECK([same[@"handled"] boolValue],"reconcile same repo stays handled");
 NSDictionary *fresh=LCUCReconcileCandidateEntry(handledE,@"P",@"1.0",@[itemA,itemB],300);
 CHECK(![fresh[@"handled"] boolValue]&&fresh[@"handledRepos"]==nil,
       "reconcile new repo resurfaces");
 NSDictionary *ignE=LCUCReconcileCandidateEntry(
   @{@"items":@[itemA],@"ignored":@YES,@"handled":@YES,@"handledRepos":@[@"o/a"]},
   @"I",@"1.0",@[itemA],300);
 CHECK([ignE[@"ignored"] boolValue]&&[ignE[@"handled"] boolValue],
       "ignored same repo stays ignored");
 NSDictionary *ignFresh=LCUCReconcileCandidateEntry(
   @{@"items":@[itemA],@"ignored":@YES,@"handledRepos":@[@"o/a"]},
   @"I",@"1.0",@[itemB],300);
 CHECK([ignFresh[@"ignored"] boolValue],"explicit app ignore never resurfaces on new repo");
 NSDictionary *emptyFresh=LCUCReconcileCandidateEntry(handledE,@"P",@"1.0",@[],300);
 CHECK([emptyFresh[@"handled"] boolValue],"handled empty result stays handled");
 // 重搜节奏：无条目必搜；未处理有候选不搜；空/已处理/已忽略降频
 CHECK(LCUCShouldResearchCandidate(nil,100000,NO),"research no entry");
 CHECK(!LCUCShouldResearchCandidate(pend[@"pend.bid"],100000,YES),
       "research unhandled with candidates no");
 CHECK(!LCUCShouldResearchCandidate(handledE,100+1800,YES),
       "research handled within manual hour no");
 CHECK(LCUCShouldResearchCandidate(handledE,100+3601,YES),
       "research handled after manual hour yes");
 CHECK(!LCUCShouldResearchCandidate(handledE,100+3601,NO),
       "research handled auto waits 24h");
 CHECK(LCUCShouldResearchCandidate(pend[@"empty.bid"],100+24*3600+1,NO),
       "research empty after 24h yes");
 // 升级清理保留 handled（已处理状态不能丢）
 NSDictionary *pruned2=LCUCPruneCandidatesForUpgrade(
   @{@"handled.bid":handledE,@"empty.bid":pend[@"empty.bid"]},@{});
 CHECK(pruned2[@"handled.bid"]!=nil&&pruned2[@"empty.bid"]==nil,
       "prune keeps handled drops empty");

 // ---- 绑定页三区（0.9.15）----
 // 1 GitHub匹配 2 其他App(源匹配或主动选自动) 3 待确定(未匹配)；已忽略不在绑定页
 NSArray *installed=@[@"pend.bid",@"bound.bid",@"empty.bid",@"ignored.bid",
                      @"handled.bid",@"srconly.bid",@"covered.bid",@"ghonly.bid",@"new.bid"];
 NSArray *covered=@[@"covered.bid"];
 NSArray *boundZ=LCUCBindingBoundKeys(installed,pend,pendBind,pendChan,covered);
 NSArray *otherZ=LCUCBindingOtherKeys(installed,pend,pendBind,pendChan,covered);
 NSArray *pendZ=LCUCBindingPendingKeys(installed,pend,pendBind,pendChan,covered);
 NSArray *ignZ=LCUCBindingIgnoredKeys(installed,pend,pendBind,pendChan,covered);
 CHECK(boundZ.count==1&&[boundZ containsObject:@"bound.bid"],"zone github matched");
 CHECK(otherZ.count==1&&[otherZ containsObject:@"covered.bid"],"zone other source matched");
 CHECK(pendZ.count==6&&[pendZ containsObject:@"pend.bid"]&&[pendZ containsObject:@"empty.bid"]
       &&[pendZ containsObject:@"handled.bid"]&&[pendZ containsObject:@"srconly.bid"]
       &&[pendZ containsObject:@"ghonly.bid"]&&[pendZ containsObject:@"new.bid"],
       "zone pending unmatched");
 CHECK(ignZ.count==1&&[ignZ containsObject:@"ignored.bid"],"ignored hidden from binding zones");
 CHECK(boundZ.count+otherZ.count+pendZ.count==installed.count-ignZ.count,"zones total installed minus ignored");
 CHECK(LCUCPendingCount(installed,pend,pendBind,pendChan,covered)==6,"pending count only pending zone");
 // 主动选自动（显式 auto）源未匹配也进其他 App；默认状态源未匹配待确定
 CHECK([LCUCBindingOtherKeys(@[@"empty.bid"],pend,@{},@{@"empty.bid":@"auto"},@[]) containsObject:@"empty.bid"],
       "explicit auto unmatched other");
 CHECK([LCUCBindingPendingKeys(@[@"empty.bid"],pend,@{},@{},@[]) containsObject:@"empty.bid"],
       "default unmatched pending");
 CHECK([LCUCBindingOtherReason(@"empty.bid",@{@"empty.bid":@"auto"},@[]) isEqualToString:@"auto-nosource"],
       "other reason explicit auto nosource");
 CHECK([LCUCBindingOtherReason(@"covered.bid",pendChan,covered) isEqualToString:@"auto-source"],
       "other reason default source matched");
 CHECK([LCUCBindingOtherReason(@"srconly.bid",pendChan,@[@"srconly.bid"]) isEqualToString:@"source-only"],
       "other reason source only matched");
 CHECK([LCUCBindingPendingReason(@"pend.bid",pend,@[]) isEqualToString:@"candidates-nosource"],"pending reason cand nosource");
 CHECK([LCUCBindingPendingReason(@"empty.bid",pend,covered) isEqualToString:@"no-candidates-nosource"],"pending reason empty nosource");
 CHECK([LCUCBindingPendingReason(@"new.bid",pend,covered) isEqualToString:@"not-searched-nosource"],"pending reason unsearched nosource");
 NSArray *boundZ2=LCUCBindingBoundKeys(installed,pend,
     @{@"bound.bid":@"o/bound",@"gone.bid":@"o/gone"},pendChan,covered);
 CHECK(boundZ2.count==1,"zone bound excludes uninstalled binding");
 NSMutableDictionary *ignE2=[LCUCHandledCandidateEntry(pend[@"empty.bid"],nil,nil,200) mutableCopy];
 ignE2[@"ignored"]=@YES;
 NSDictionary *pend2=@{@"empty.bid":ignE2};
 CHECK([LCUCBindingIgnoredKeys(@[@"empty.bid"],pend2,@{},@{},@[]) containsObject:@"empty.bid"]
       &&LCUCPendingCount(@[@"empty.bid"],pend2,@{},@{},@[])==0,
       "ignored empty leaves pending");
 // ---- 完整状态矩阵：绑定×源匹配×渠道(默认/主动自动/只源/只GitHub)×忽略×有候选 ----
 // 64 种组合逐一判定：归区唯一、四区总数守恒、待确定计数准确。
 // 期望：已忽略->-1(不在绑定页,进忽略列表)；已绑定->0；未绑定未忽略+(主动自动 或 渠道允许源且源匹配)->1；其余->2。
 {
   int matrixBad=0;
   NSArray *chans=@[@"default",@"auto",@"source",@"github"];
   for(int bound=0;bound<2;bound++)for(int srcHit=0;srcHit<2;srcHit++)
   for(NSString *chan in chans)for(int ign=0;ign<2;ign++)for(int hasCand=0;hasCand<2;hasCand++){
     NSString *bid=@"m.bid";
     NSMutableDictionary *cand=[NSMutableDictionary dictionary];
     cand[@"items"]=hasCand?@[@{@"repo":@"o/m"}]:@[];
     if(ign)cand[@"ignored"]=@YES;
     NSDictionary *cands=@{bid:cand};
     NSDictionary *binds=bound?@{bid:@"o/m"}:@{};
     NSDictionary *prefs=[chan isEqualToString:@"default"]?@{}:@{bid:chan};
     NSArray *cov=srcHit?@[bid]:@[];
     BOOL other=([chan isEqualToString:@"auto"])
       ||((![chan isEqualToString:@"github"])&&srcHit);
     NSInteger expect=ign?-1:(bound?0:(other?1:2));
     NSInteger got=LCUCBindingZone(bid,cands,binds,prefs,cov);
     NSUInteger total=LCUCBindingBoundKeys(@[bid],cands,binds,prefs,cov).count
       +LCUCBindingOtherKeys(@[bid],cands,binds,prefs,cov).count
       +LCUCBindingPendingKeys(@[bid],cands,binds,prefs,cov).count
       +LCUCBindingIgnoredKeys(@[bid],cands,binds,prefs,cov).count; // 三区+忽略隐藏=1
     NSInteger pc=LCUCPendingCount(@[bid],cands,binds,prefs,cov);
     if(got!=expect||total!=1||pc!=(expect==2?1:0)){
       matrixBad++;
       fprintf(stderr,"[FAIL] matrix bound=%d src=%d chan=%s ign=%d cand=%d got=%ld expect=%ld total=%lu pc=%ld\n",
               bound,srcHit,chan.UTF8String,ign,hasCand,(long)got,(long)expect,
               (unsigned long)total,(long)pc);
     }
   }
   CHECK(matrixBad==0,"zone matrix 64 combos unique total count");
 }

 // ---- 设置忽略列表统一收录：App忽略+版本忽略分别标注 ----
 {
   NSDictionary *cands=@{@"a.bid":@{@"appName":@"A",@"ignored":@YES},
                          @"b.bid":@{@"appName":@"B"},
                          @"c.bid":@{@"ignored":@YES}};
   NSDictionary *vers=@{@"a.bid":@"1.2",@"b.bid":@"2.0",@"d.bid":@"3.0"};
   NSArray *ents=LCUCUnifiedIgnoreEntries(cands,vers,@{@"a.bid":@"AppA"});
   CHECK(ents.count==5,"unified ignore entries count app+version");
   CHECK([ents[0][@"bid"] isEqualToString:@"a.bid"]&&[ents[0][@"type"] isEqualToString:@"app"]
         &&[ents[0][@"appName"] isEqualToString:@"AppA"],"unified app entry first named");
   CHECK([ents[1][@"type"] isEqualToString:@"version"]&&[ents[1][@"version"] isEqualToString:@"1.2"],
         "unified version entry same bid separate");
   CHECK([ents[2][@"bid"] isEqualToString:@"b.bid"]&&[ents[2][@"type"] isEqualToString:@"version"],
         "unified version only");
   CHECK([ents[3][@"bid"] isEqualToString:@"c.bid"]&&[ents[3][@"appName"] isEqualToString:@"c.bid"],
         "unified app only name fallback bid");
   CHECK(LCUCUnifiedIgnoreEntries(@{},@{},@{}).count==0,"unified empty");
   CHECK(LCUCUnifiedIgnoreEntries(nil,nil,nil).count==0,"unified nil safe");
 }
 // ---- 取消忽略回流：回待确定，已绑定/源匹配/已选自动归对应区，计数同步 ----
 {
   NSMutableDictionary *e=[@{@"items":@[@{@"repo":@"o/x"}],@"ignored":@YES,
                             @"handled":@YES,@"handledRepos":@[@"o/x"]} mutableCopy];
   NSDictionary *cands=@{@"u.bid":e}; NSDictionary *none=@{};
   CHECK(LCUCBindingZone(@"u.bid",cands,none,none,@[])==-1
         &&LCUCPendingCount(@[@"u.bid"],cands,none,none,@[])==0,"ignored hidden count 0");
   [e removeObjectForKey:@"ignored"]; // 取消忽略保留 handled 防自动绑回
   CHECK(LCUCBindingZone(@"u.bid",cands,none,none,@[])==2
         &&LCUCPendingCount(@[@"u.bid"],cands,none,none,@[])==1,"unignore returns pending count+1");
   CHECK(LCUCBindingZone(@"u.bid",cands,@{@"u.bid":@"o/x"},none,@[])==0,"unignore bound zone");
   CHECK(LCUCBindingZone(@"u.bid",cands,none,none,@[@"u.bid"])==1,"unignore source matched other");
   CHECK(LCUCBindingZone(@"u.bid",cands,none,@{@"u.bid":@"auto"},@[])==1,"unignore explicit auto other");
   CHECK(LCUCUnifiedIgnoreEntries(cands,@{@"u.bid":@"9.9"},@{}).count==1,
         "unignore app leaves version ignore entry");
 }
 printf("search_policy: %d passed, %d failed\n",pass,fail);
 return fail?1:0;
}}
