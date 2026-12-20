#import <Foundation/Foundation.h>
#import "LCUCVersionMapPolicy.h"
#include <stdio.h>
static int pass=0,fail=0;
#define CHECK(c,m) do{if(c)pass++;else{fail++;fprintf(stderr,"[FAIL] %s\n",m);}}while(0)
int main(void){@autoreleasepool{
 // iCTRL 场景：源 1.98.16，IPA plist 1.0.0 build 1
 CHECK(LCUCVMShouldRecord(@"1.98.16",@"1.0.0"),"ictrl mismatch records");
 CHECK(LCUCVMShouldRecord(@"v1.98.16",@"1.0.0"),"v prefix records");
 NSDictionary *e=@{@"src":@"1.98.16",@"plist":@"1.0.0",@"build":@"1"};
 CHECK(LCUCVMIsSuppressed(e,@"1.98.16",@"1.0.0",@"1"),"ictrl same src suppressed");
 CHECK(LCUCVMIsSuppressed(e,@"v1.98.16",@"1.0.0",@"1"),"ictrl v tag suppressed");
 CHECK(LCUCVMIsSuppressed(e,@"1.98.16",@"1.0.0",nil),"unknown build suppressed");
 // 源再升版 -> 再提示
 CHECK(!LCUCVMIsSuppressed(e,@"1.98.17",@"1.0.0",@"1"),"source bump prompts again");
 CHECK(!LCUCVMIsSuppressed(e,@"2.0.0",@"1.0.0",@"1"),"source major prompts again");
 // 真更新：已安装 plist/build 变了 -> 不吞
 CHECK(!LCUCVMIsSuppressed(e,@"1.98.16",@"0.9.0",@"1"),"older plist prompts");
 CHECK(!LCUCVMIsSuppressed(e,@"1.98.16",@"1.0.0",@"2"),"build changed prompts");
 CHECK(!LCUCVMIsSuppressed(e,@"1.98.16",@"1.0.1",@"1"),"newer plist not suppressed by map");
 // 一致/plist 更高不记录
 CHECK(!LCUCVMShouldRecord(@"1.0.0",@"1.0.0"),"equal no record");
 CHECK(!LCUCVMShouldRecord(@"v1.0.0",@"1.0.0"),"v equal no record");
 CHECK(!LCUCVMShouldRecord(@"1.0.0",@"1.0.1"),"plist higher no record");
 CHECK(!LCUCVMShouldRecord(nil,@"1.0.0"),"nil src no record");
 CHECK(!LCUCVMShouldRecord(@"1.98.16",nil),"nil plist no record");
 CHECK(!LCUCVMShouldRecord(@"",@"1.0.0"),"empty src no record");
 // 无/坏记录不抑制
 CHECK(!LCUCVMIsSuppressed(nil,@"1.98.16",@"1.0.0",@"1"),"no entry prompts");
 CHECK(!LCUCVMIsSuppressed(@{},@"1.98.16",@"1.0.0",@"1"),"empty entry prompts");
 CHECK(!LCUCVMIsSuppressed(e,nil,@"1.0.0",@"1"),"nil src prompts");
 CHECK(!LCUCVMIsSuppressed(e,@"1.98.16",nil,@"1"),"nil installed prompts");
 // 存储决策
 CHECK(LCUCVMShouldStore(nil,@"1.98.16",@"1.0.0",@"1"),"store first");
 CHECK(!LCUCVMShouldStore(e,@"1.98.16",@"1.0.0",@"1"),"same mapping no rewrite");
 CHECK(LCUCVMShouldStore(e,@"1.98.17",@"1.0.0",@"1"),"higher src overwrites");
 CHECK(!LCUCVMShouldStore(e,@"1.98.15",@"1.0.0",@"1"),"lower src keeps old");
 CHECK(LCUCVMShouldStore(e,@"1.98.16",@"1.0.0",@"2"),"build change overwrites");
 CHECK(LCUCVMShouldStore(e,@"1.98.16",@"1.0.1",@"1"),"plist change overwrites");
 CHECK(!LCUCVMShouldStore(nil,@"1.0.0",@"1.0.0",@"1"),"equal never stores");
 // 版本比较基础
 CHECK(LCUCVMCompareVersions(@"1.98.16",@"1.0.0")==NSOrderedDescending,"cmp desc");
 CHECK(LCUCVMCompareVersions(@"v1.2",@"1.2.0")==NSOrderedSame,"cmp pad same");
 CHECK(LCUCVMCompareVersions(@"1.0.0-beta",@"1.0.0")==NSOrderedAscending,"prerelease lower");
 printf("version_map: %d passed, %d failed\n",pass,fail);
 return fail?1:0;
}}
