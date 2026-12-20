#import <Foundation/Foundation.h>
#import "LCUCAuditPolicy.h"
#include <stdio.h>
static int pass=0,fail=0;
#define CHECK(c,m) do{if(c)pass++;else{fail++;fprintf(stderr,"[FAIL] %s\n",m);}}while(0)
int main(void){@autoreleasepool{
 // P0 BG abort 死锁回归：abort->finish 后 checking 清、锁可再获
 LCUCBGState s={0,0,NO,NO};
 NSUInteger g1=LCUCBGBegin(&s);
 CHECK(g1&&s.checking,"bg begin checking");
 CHECK(LCUCBGBegin(&s)==0,"bg second begin blocked while checking");
 CHECK(LCUCBGAbortState(&s),"bg abort accepted");
 NSInteger r=LCUCBGFinishState(&s,g1);
 CHECK(!(r&1),"bg aborted result discarded");
 CHECK((r&2)&&!s.checking&&s.ownerGeneration==0,"bg abort finish clears checking owner");
 NSUInteger g2=LCUCBGBegin(&s);
 CHECK(g2&&s.checking,"bg lock reacquirable after abort finish");
 // 旧轮 finish 不清新轮
 NSInteger rOld=LCUCBGFinishState(&s,g1);
 CHECK(rOld==0&&s.checking&&s.ownerGeneration==g2,"bg stale finish does not clear new round");
 NSInteger r2=LCUCBGFinishState(&s,g2);
 CHECK((r2&1)&&(r2&2)&&!s.checking,"bg normal finish current+cleanup");
 // abort 后无 finish 前不能开新轮（清理所有权未释放）
 NSUInteger g3=LCUCBGBegin(&s); LCUCBGAbortState(&s);
 CHECK(LCUCBGBegin(&s)==0,"bg no new round before abort cleanup");
 LCUCBGFinishState(&s,g3);
 CHECK(LCUCBGBegin(&s)!=0,"bg new round after cleanup");

 // 源覆盖：前台成功替换、失败保留、停用剔除、legacy 全成功退场
 NSDictionary *old=@{@"https://a":@[@"com.a",@"com.old"],@"https://b":@[@"com.b"],
                     @"https://off":@[@"com.off"],@"__legacy__":@[@"com.legacy"]};
 NSDictionary *round=@{@"https://a":@[@"com.a2"]};
 NSDictionary *m=LCUCMergeSourceCovered(old,round,[NSSet setWithObject:@"https://a"],
     [NSSet setWithObjects:@"https://a",@"https://b",nil],YES);
 NSSet *u=LCUCSourceCoveredUnion(m);
 CHECK([u containsObject:@"com.a2"]&&![u containsObject:@"com.old"],"fg success source replaces coverage");
 CHECK([u containsObject:@"com.b"],"fg failed source keeps coverage");
 CHECK(![u containsObject:@"com.off"],"disabled source coverage removed");
 CHECK([u containsObject:@"com.legacy"],"legacy kept while a source failed");
 NSDictionary *m2=LCUCMergeSourceCovered(old,@{@"https://a":@[@"com.a2"],@"https://b":@[]},
     [NSSet setWithObjects:@"https://a",@"https://b",nil],
     [NSSet setWithObjects:@"https://a",@"https://b",nil],YES);
 NSSet *u2=LCUCSourceCoveredUnion(m2);
 CHECK(![u2 containsObject:@"com.b"]&&![u2 containsObject:@"com.legacy"],
       "fg all success recomputes, empty source and legacy drop");
 // 后台合并写入：成功源并集，其余保留
 NSDictionary *m3=LCUCMergeSourceCovered(old,round,[NSSet setWithObject:@"https://a"],
     [NSSet setWithObjects:@"https://a",@"https://b",nil],NO);
 NSSet *u3=LCUCSourceCoveredUnion(m3);
 CHECK([u3 containsObject:@"com.old"]&&[u3 containsObject:@"com.a2"]&&[u3 containsObject:@"com.b"],
       "bg success merges without dropping old");
 CHECK(![u3 containsObject:@"com.off"],"bg disabled removed");

 // App 忽略统一判定
 NSDictionary *cands=@{@"com.x":@{@"ignored":@YES},@"com.y":@{@"handled":@YES}};
 CHECK(LCUCIsAppIgnoredIn(cands,@"com.x"),"app ignored yes");
 CHECK(!LCUCIsAppIgnoredIn(cands,@"com.y"),"handled not app ignored");
 CHECK(!LCUCIsAppIgnoredIn(cands,nil),"app ignored nil bid");

 // 多 guest 认领
 CHECK(LCUCPetClaimDecisionForState(YES,NO,YES,222,1000,111,1001)==LCUCPetClaimHideOther,
       "other fresh claim hides and stops writing");
 CHECK(LCUCPetClaimDecisionForState(YES,NO,YES,222,1000,111,1003)==LCUCPetClaimWrite,
       "expired claim takeover");
 CHECK(LCUCPetClaimDecisionForState(YES,NO,YES,111,1000,111,1001)==LCUCPetClaimWrite,
       "own claim renews");
 CHECK(LCUCPetClaimDecisionForState(YES,YES,YES,0,0,111,1001)==LCUCPetClaimRelease,
       "settings open releases claim");
 CHECK(LCUCPetClaimDecisionForState(YES,NO,NO,0,0,111,1001)==LCUCPetClaimRelease,
       "invisible float releases claim");
 CHECK(LCUCPetClaimDecisionForState(NO,NO,YES,0,0,111,1001)==LCUCPetClaimRelease,
       "non-pet trigger releases claim");

 // 同版本 downloadURL 优先
 CHECK(LCUCShouldReplaceUpdate(@"1.0",nil,@"1.0",@"https://x/a.ipa"),"same ver dl wins");
 CHECK(!LCUCShouldReplaceUpdate(@"1.0",@"https://x/a.ipa",@"1.0",nil),"same ver no-dl does not replace");
 CHECK(LCUCShouldReplaceUpdate(@"1.0",@"https://x/a.ipa",@"1.1",nil),"newer wins");
 CHECK(!LCUCShouldReplaceUpdate(@"1.1",nil,@"1.0",@"https://x/a.ipa"),"older never replaces");

 // 前台范围外保留与后台一致 / 后台部分合并
 CHECK(LCUCForegroundKeepOldUpdate(0,1,YES,YES,NO,YES,NO),"fg source out of scope keep");
 CHECK(LCUCForegroundKeepOldUpdate(1,0,NO,YES,NO,YES,NO),"fg github out of scope keep");
 CHECK(LCUCForegroundKeepOldUpdate(2,2,YES,NO,NO,YES,NO),"fg local unchecked keep");
 CHECK(!LCUCForegroundKeepOldUpdate(0,2,YES,YES,NO,YES,NO),"fg source rechecked drop");
 CHECK(LCUCForegroundKeepOldUpdate(1,2,YES,YES,YES,YES,NO),"fg channel failed keep");
 CHECK(!LCUCForegroundKeepOldUpdate(2,2,YES,NO,NO,YES,YES),"fg ignored drop");
 CHECK(LCUCBGShouldDiscardRound(3,0),"bg all channels failed discard");
 CHECK(!LCUCBGShouldDiscardRound(3,1),"bg partial success merges");
 CHECK(LCUCBGShouldDiscardRound(0,0),"bg no tasks discard");

 // 手动锁重试上限+代次
 CHECK(LCUCManualLockShouldRetry(0,5,5),"manual retry first");
 CHECK(!LCUCManualLockShouldRetry(6,5,5),"manual retry cap");
 CHECK(!LCUCManualLockShouldRetry(0,4,5),"manual retry stale generation");

 // 候选 prerelease 与已绑定同口径 + zip 不自动绑
 NSArray *rels=@[
   @{@"tag_name":@"v2.0-beta",@"prerelease":@YES,@"assets":@[@{@"name":@"a.ipa",@"browser_download_url":@"https://x/a.ipa"}]},
   @{@"tag_name":@"v1.5",@"prerelease":@NO,@"assets":@[@{@"name":@"a.zip"}]},
   @{@"tag_name":@"v1.4",@"prerelease":@NO,@"assets":@[@{@"name":@"a.ipa",@"browser_download_url":@"https://x/old.ipa"}]}];
 NSString *kind=nil,*dl=nil;
 NSDictionary *sel=LCUCSelectRelease(rels,YES,&kind,&dl);
 CHECK([sel[@"tag_name"] isEqual:@"v1.5"],"candidate prefers stable over newer prerelease");
 CHECK([kind isEqual:@"zip"]&&dl==nil,"zip kind no direct dl");
 CHECK(!LCUCCandidateAutoBindAllowed(kind,dl),"zip not auto-bound");
 NSArray *preOnly=@[rels[0]];
 sel=LCUCSelectRelease(preOnly,YES,&kind,&dl);
 CHECK([sel[@"tag_name"] isEqual:@"v2.0-beta"]&&LCUCCandidateAutoBindAllowed(kind,dl),
       "prerelease fallback like bound, ipa auto-bind allowed");
 NSArray *noAsset=@[@{@"tag_name":@"v3.0",@"assets":@[@{@"name":@"notes.txt"}]}];
 CHECK(LCUCSelectRelease(noAsset,YES,&kind,&dl)==nil,"candidate requires installable asset");
 CHECK(LCUCSelectRelease(noAsset,NO,&kind,&dl)!=nil,"bound selection no asset still picks release");

 // 下载包内版本关系
 CHECK(LCUCDownloadVersionDecision(@"1.1",@"1.1",@"1.0")==0,"download newer ok");
 CHECK(LCUCDownloadVersionDecision(@"1.0",@"1.1",@"1.0")==1,"download not above installed reject");
 CHECK(LCUCDownloadVersionDecision(@"0.9",@"1.1",@"1.0")==1,"download downgrade reject");
 CHECK(LCUCDownloadVersionDecision(nil,@"1.1",@"1.0")==2,"download missing version reject");
 CHECK(LCUCDownloadVersionDecision(@"1.0.1",@"1.1",@"1.0")==0,"plist below target but above installed ok pending map");

 // 版本映射待确认：取消安装不确认，装后痕迹才确认
 NSDictionary *pend=@{@"src":@"1.98.16",@"plist":@"1.0.0",@"build":@"1",
                      @"preVer":@"1.0.0",@"preBuild":@"1",@"handedAt":@1000};
 CHECK(!LCUCVMPendingConfirmed(pend,@"1.0.0",@"1",900),"cancelled install not confirmed");
 CHECK(LCUCVMPendingConfirmed(pend,@"1.0.0",@"1",1100),"post-install mtime confirms");
 NSDictionary *notHanded=@{@"src":@"1.98.16",@"plist":@"1.0.0",@"build":@"1"};
 CHECK(!LCUCVMPendingConfirmed(notHanded,@"1.0.0",@"1",1100),"not handed never confirms");
 CHECK(!LCUCVMPendingConfirmed(pend,@"0.9.0",@"1",1100),"installed mismatch not confirmed");

 // 自更新 https+digest 门
 NSString *digest=[@"sha256:" stringByAppendingString:
   [@"" stringByPaddingToLength:64 withString:@"a" startingAtIndex:0]];
 CHECK(LCUCSelfUpdateAutoReplaceAllowed(@"https://github.com/x/y.dylib",digest),
       "self https+digest auto replace");
 CHECK(!LCUCSelfUpdateAutoReplaceAllowed(@"http://github.com/x/y.dylib",digest),
       "self http never auto replace");
 CHECK(!LCUCSelfUpdateAutoReplaceAllowed(@"https://github.com/x/y.dylib",nil),
       "self missing digest no auto replace");
 CHECK(!LCUCSelfUpdateAutoReplaceAllowed(@"https://github.com/x/y.dylib",@"sha256:xyz"),
       "self bad digest no auto replace");

 printf("audit_policy: %d passed, %d failed\n",pass,fail);
 return fail?1:0;
}}
