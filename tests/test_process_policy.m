#import <Foundation/Foundation.h>
#import "LCUCProcessPolicy.h"
#include <stdio.h>
static int pass=0,fail=0;
#define CHECK(c,m) do{if(c)pass++;else{fail++;fprintf(stderr,"[FAIL] %s\n",m);}}while(0)
// appState: 0 Active, 1 Inactive, 2 Background, -1 unknown
int main(void){@autoreleasepool{
 // host
 CHECK(LCUCInitDecisionForSignals(NO,NO,NO,NO,YES,0)==LCUCInitNow,"host active now");
 CHECK(LCUCInitDecisionForSignals(NO,NO,NO,NO,YES,1)==LCUCInitDeferUntilActive,"host foreground-launch inactive defer");
 CHECK(LCUCInitDecisionForSignals(NO,NO,NO,NO,YES,2)==LCUCInitDeferUntilActive,"host background AppIntent defer");
 CHECK(LCUCInitDecisionForSignals(NO,NO,NO,NO,YES,-1)==LCUCInitDeferUntilActive,"host unknown defer");
 // guest app
 CHECK(LCUCInitDecisionForSignals(YES,NO,NO,NO,YES,0)==LCUCInitNow,"guest active now");
 CHECK(LCUCInitDecisionForSignals(YES,NO,NO,NO,YES,2)==LCUCInitDeferUntilActive,"guest background defer");
 // LiveProcess guest (multitask UI)
 CHECK(LCUCInitDecisionForSignals(YES,NO,YES,YES,YES,0)==LCUCInitNow,"liveprocess guest active now");
 CHECK(LCUCInitDecisionForSignals(YES,NO,YES,YES,YES,2)==LCUCInitDeferUntilActive,"liveprocess guest background defer");
 // SideStore in main process
 CHECK(LCUCInitDecisionForSignals(YES,YES,NO,NO,YES,0)==LCUCInitNow,"sidestore main active now");
 CHECK(LCUCInitDecisionForSignals(YES,YES,NO,NO,YES,2)==LCUCInitDeferUntilActive,"sidestore main background defer");
 // SideStore in LiveProcess: shortcut refresh path, the reported bug
 CHECK(LCUCInitDecisionForSignals(YES,YES,YES,YES,YES,2)==LCUCInitDeferUntilActive,"sidestore liveprocess refresh defer");
 CHECK(LCUCInitDecisionForSignals(YES,YES,YES,YES,YES,-1)==LCUCInitDeferUntilActive,"sidestore liveprocess unknown defer");
 CHECK(LCUCInitDecisionForSignals(YES,YES,YES,YES,YES,0)==LCUCInitNow,"sidestore liveprocess foreground now");
 // plain extensions never init
 CHECK(LCUCInitDecisionForSignals(NO,NO,NO,YES,YES,0)==LCUCInitInert,"share extension inert");
 CHECK(LCUCInitDecisionForSignals(NO,NO,NO,YES,YES,2)==LCUCInitInert,"extension background inert");
 CHECK(LCUCInitDecisionForSignals(NO,NO,NO,NO,NO,0)==LCUCInitInert,"unknown process foreground inert");
 CHECK(LCUCInitDecisionForSignals(NO,NO,NO,NO,NO,2)==LCUCInitInert,"unknown process background inert");
 printf("process_policy: %d passed, %d failed\n",pass,fail);
 return fail?1:0;
}}
