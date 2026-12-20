#import <Foundation/Foundation.h>
#import "LCUCBackgroundPolicy.h"
#include <stdio.h>
static int pass=0,fail=0;
#define CHECK(c,m) do{if(c)pass++;else{fail++;fprintf(stderr,"[FAIL] %s\n",m);}}while(0)
// now=100000, interval 1h unless noted
static LCUCBGDecision D(BOOL en,NSInteger iv,BOOL safe,BOOL refresh,BOOL busy,
                        NSTimeInterval lastFull,NSTimeInterval lastBG,NSTimeInterval lastAttempt){
    return LCUCBGDecisionForState(en,iv,safe,refresh,busy,100000,lastFull,lastBG,lastAttempt);
}
int main(void){@autoreleasepool{
 // gates
 CHECK(D(NO,1,NO,NO,NO,0,0,0)==LCUCBGSkipDisabled,"disabled skip");
 CHECK(D(YES,0,NO,NO,NO,0,0,0)==LCUCBGSkipManualInterval,"manual interval skip");
 CHECK(D(YES,1,YES,NO,NO,0,0,0)==LCUCBGSkipSafeMode,"safe mode skip");
 CHECK(D(YES,1,NO,YES,NO,0,0,0)==LCUCBGSkipRefreshInProgress,"refresh in progress skip");
 CHECK(D(YES,1,NO,NO,YES,0,0,0)==LCUCBGSkipBusy,"busy skip");
 // due logic
 CHECK(D(YES,1,NO,NO,NO,0,0,0)==LCUCBGRun,"never checked run");
 CHECK(D(YES,1,NO,NO,NO,100000-1800,0,0)==LCUCBGSkipNotDue,"full check 30m ago not due");
 CHECK(D(YES,1,NO,NO,NO,100000-3600,0,0)==LCUCBGRun,"full check 1h ago due");
 CHECK(D(YES,1,NO,NO,NO,0,100000-1800,0)==LCUCBGSkipNotDue,"bg check 30m ago not due");
 CHECK(D(YES,24,NO,NO,NO,100000-3600,0,0)==LCUCBGSkipNotDue,"24h interval not due after 1h");
 CHECK(D(YES,1,NO,NO,NO,100000-7200,100000-1800,0)==LCUCBGSkipNotDue,"newer bg wins over old full");
 // attempt throttle: failed attempt newer than success
 CHECK(D(YES,1,NO,NO,NO,0,0,100000-300)==LCUCBGSkipAttemptThrottle,"failed 5m ago throttle");
 CHECK(D(YES,1,NO,NO,NO,0,0,100000-600)==LCUCBGRun,"failed 10m ago retry allowed");
 CHECK(D(YES,1,NO,NO,NO,0,100000-7200,100000-300)==LCUCBGSkipAttemptThrottle,"attempt newer than success throttle");
 CHECK(D(YES,1,NO,NO,NO,0,100000-300,100000-300)==LCUCBGSkipNotDue,"success attempt not throttle (not due first)");
 // earliest begin
 CHECK(LCUCBGEarliestBegin(100000,0,0,1)==100060,"earliest never checked +60");
 CHECK(LCUCBGEarliestBegin(100000,100000-1800,0,1)==100000+1800,"earliest last+interval");
 CHECK(LCUCBGEarliestBegin(100000,100000-7200,0,1)==100060,"earliest overdue clamped +60");
 CHECK(LCUCBGEarliestBegin(100000,100000-7200,100000-1800,1)==100000+1800,"earliest uses newer bg");
 // merge keep-old: kind 0 source / 1 github / 2 local; scope 0 source / 1 github / 2 both
 CHECK(LCUCBGKeepOldUpdate(2,2,YES,YES,YES,NO)==YES,"local always keep");
 CHECK(LCUCBGKeepOldUpdate(0,0,YES,NO,YES,NO)==NO,"source rechecked ok drop old");
 CHECK(LCUCBGKeepOldUpdate(0,2,NO,NO,YES,NO)==YES,"source failed keep old");
 CHECK(LCUCBGKeepOldUpdate(0,1,YES,NO,YES,NO)==YES,"source out of scope keep");
 CHECK(LCUCBGKeepOldUpdate(1,2,YES,YES,YES,NO)==NO,"bound github rechecked ok drop old");
 CHECK(LCUCBGKeepOldUpdate(1,2,NO,YES,YES,NO)==YES,"bound github failed keep old");
 CHECK(LCUCBGKeepOldUpdate(1,2,YES,NO,YES,NO)==YES,"unbound search-derived keep");
 CHECK(LCUCBGKeepOldUpdate(1,0,YES,YES,YES,NO)==YES,"github out of scope keep");
 CHECK(LCUCBGKeepOldUpdate(0,0,YES,NO,NO,NO)==NO,"uninstalled drop");
 CHECK(LCUCBGKeepOldUpdate(2,2,YES,YES,YES,YES)==NO,"ignored drop even local");
 // force-once test arm: bypasses interval gates only
 #define F(en,iv,safe,refresh,busy,lf,lb,la) LCUCBGDecisionForStateForced(en,iv,safe,refresh,busy,100000,lf,lb,la,YES)
 CHECK(F(YES,1,NO,NO,NO,100000-60,0,0)==LCUCBGRun,"forced not-due runs");
 CHECK(F(YES,0,NO,NO,NO,0,0,0)==LCUCBGRun,"forced manual interval runs");
 CHECK(F(YES,1,NO,NO,NO,0,0,100000-60)==LCUCBGRun,"forced attempt throttle runs");
 CHECK(F(NO,1,NO,NO,NO,0,0,0)==LCUCBGSkipDisabled,"forced disabled still skip");
 CHECK(F(YES,1,YES,NO,NO,0,0,0)==LCUCBGSkipSafeMode,"forced safe mode still skip");
 CHECK(F(YES,1,NO,YES,NO,0,0,0)==LCUCBGSkipRefreshInProgress,"forced refresh in progress still skip");
 CHECK(F(YES,1,NO,NO,YES,0,0,0)==LCUCBGSkipBusy,"forced busy still skip");
 CHECK(LCUCBGDecisionForStateForced(YES,1,NO,NO,NO,100000,100000-60,0,0,NO)==LCUCBGSkipNotDue,"unforced not-due unchanged");
 CHECK(LCUCBGEarliestBeginWithAttempt(100000,0,100000-7200,100000-300,1)==100000+300,"earliest includes attempt+600");
 CHECK(LCUCBGEarliestBeginWithAttempt(100000,0,100000-300,100000-7200,1)==100000+3300,"earliest attempt older than success ignored");
 printf("background_policy: %d passed, %d failed\n",pass,fail);
 return fail?1:0;
}}
