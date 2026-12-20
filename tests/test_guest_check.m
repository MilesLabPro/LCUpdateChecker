#import <Foundation/Foundation.h>
#import "LCUCGuestCheckPolicy.h"
static int fails=0,total=0;
#define CHECK(cond,msg) do{total++; if(!(cond)){fails++; NSLog(@"FAIL %s",msg);}}while(0)
int main(void){@autoreleasepool{
    NSTimeInterval now=1000000;
    // 到期 guest Active -> 跑
    CHECK(LCUCGuestCheckDecisionForState(YES,NO,NO,NO,YES,YES,1,now-3601,now)==LCUCGuestCheckRun,"due runs");
    CHECK(LCUCGuestCheckDecisionForState(YES,NO,NO,NO,YES,YES,1,0,now)==LCUCGuestCheckRun,"never checked runs");
    CHECK(LCUCGuestCheckDecisionForState(YES,NO,NO,NO,YES,YES,1,now-3600,now)==LCUCGuestCheckRun,"exactly interval runs");
    // 未到期
    CHECK(LCUCGuestCheckDecisionForState(YES,NO,NO,NO,YES,YES,1,now-3599,now)==LCUCGuestCheckSkipNotDue,"not due");
    CHECK(LCUCGuestCheckDecisionForState(YES,NO,NO,NO,YES,YES,24,now-3600,now)==LCUCGuestCheckSkipNotDue,"24h not due");
    // 手动间隔不检
    CHECK(LCUCGuestCheckDecisionForState(YES,NO,NO,NO,YES,YES,0,0,now)==LCUCGuestCheckSkipManualInterval,"manual interval");
    // 后台不检
    CHECK(LCUCGuestCheckDecisionForState(YES,NO,NO,NO,NO,YES,1,0,now)==LCUCGuestCheckSkipNotActive,"background");
    // 非 guest / SideStore / LiveProcess / 扩展不检
    CHECK(LCUCGuestCheckDecisionForState(NO,NO,NO,NO,YES,YES,1,0,now)==LCUCGuestCheckSkipNotGuest,"host");
    CHECK(LCUCGuestCheckDecisionForState(YES,YES,NO,NO,YES,YES,1,0,now)==LCUCGuestCheckSkipNotGuest,"sidestore");
    CHECK(LCUCGuestCheckDecisionForState(YES,NO,YES,NO,YES,YES,1,0,now)==LCUCGuestCheckRun,"liveprocess guest runs");
    CHECK(LCUCGuestCheckDecisionForState(YES,NO,NO,YES,YES,YES,1,0,now)==LCUCGuestCheckSkipNotGuest,"extension");
    // 禁用
    CHECK(LCUCGuestCheckDecisionForState(YES,NO,NO,NO,YES,NO,1,0,now)==LCUCGuestCheckSkipDisabled,"disabled");
    NSLog(@"guest_check %d/%d passed",total-fails,total);
    return fails?1:0;
}}
