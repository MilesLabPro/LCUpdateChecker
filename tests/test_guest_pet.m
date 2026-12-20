#import <Foundation/Foundation.h>
#import "LCUCSharedStorage.h"
#include <stdio.h>
#include <stdlib.h>
static int pass=0,fail=0;
#define CHECK(c,m) do{if(c)pass++;else{fail++;fprintf(stderr,"[FAIL] %s\n",m);}}while(0)

// guest 形象跨进程读取：本体 Documents 反推 + 共享表优先于本进程 defaults。
// 背景：LC 主页自定义动画、打开 App(guest) 显示默认哆啦A梦——
// FloatStyle 走共享表读到 8/6，主题 id/模式/文件夹却只读 guest 的 UD() 恒空。
int main(void){@autoreleasepool{
    // --- LCUCDeriveHostDocuments 纯函数 ---
    CHECK([LCUCDeriveHostDocuments(@"/var/mobile/Containers/Data/Application/UUID/Documents/Applications/com.example/Data")
           isEqual:@"/var/mobile/Containers/Data/Application/UUID/Documents"],
          "guest home derives host documents");
    CHECK([LCUCDeriveHostDocuments(@"/var/mobile/Containers/Data/Application/UUID/Documents/Applications/com.example/Documents")
           isEqual:@"/var/mobile/Containers/Data/Application/UUID/Documents"],
          "guest documents derives host documents");
    CHECK(LCUCDeriveHostDocuments(@"/var/mobile/Containers/Data/Application/UUID/Documents")==nil,
          "host documents itself not derived");
    CHECK(LCUCDeriveHostDocuments(@"/var/mobile/Containers/Data/Application/UUID")==nil,
          "host home not derived");
    CHECK(LCUCDeriveHostDocuments(@"")==nil,"empty path nil");
    CHECK(LCUCDeriveHostDocuments(nil)==nil,"nil path nil");
    // 第一个 Documents/Applications 才是本体层级，深处同名目录不误判
    CHECK([LCUCDeriveHostDocuments(@"/a/Documents/Applications/x/Documents/Applications/y")
           isEqual:@"/a/Documents"],
          "first documents/applications wins");

    // --- LCUCDocuments：LC_HOME_PATH 指向 guest 时仍回本体 Documents ---
    NSString *tmp=[NSTemporaryDirectory() stringByAppendingPathComponent:
        [NSString stringWithFormat:@"lcuc-guest-test-%@",NSUUID.UUID.UUIDString]];
    NSString *hostDocs=[tmp stringByAppendingPathComponent:@"Documents"];
    NSString *guestHome=[hostDocs stringByAppendingPathComponent:@"Applications/com.example/Data"];
    [NSFileManager.defaultManager createDirectoryAtPath:guestHome
        withIntermediateDirectories:YES attributes:nil error:nil];
    setenv("LC_HOME_PATH",guestHome.fileSystemRepresentation,1);
    CHECK([LCUCDocuments() isEqual:hostDocs],"guest env documents is host documents");
    CHECK([LCUCHostDocuments() isEqual:hostDocs],"host documents agrees");
    // LC_HOME_PATH 为本体 home 时不变
    setenv("LC_HOME_PATH",tmp.fileSystemRepresentation,1);
    CHECK([LCUCDocuments() isEqual:hostDocs],"host env documents unchanged");

    // --- 共享表优先于本进程 UD，共享表无值才回退 UD ---
    NSString *key=@"LCUC.test.guestPetSelection";
    [UD() removeObjectForKey:key];
    LCUCSharedSetValues(@{key:NSNull.null});
    CHECK(LCUCSharedOrUDValue(key)==nil,"both missing nil");
    [UD() setObject:@"ud-value" forKey:key];
    CHECK([LCUCSharedOrUDString(key) isEqual:@"ud-value"],"ud fallback when shared missing");
    LCUCSharedSetValues(@{key:@"shared-value"});
    CHECK([LCUCSharedOrUDString(key) isEqual:@"shared-value"],"shared wins over ud");
    // 墓碑删除后回退 UD，不被旧共享文件复活
    LCUCSharedSetValues(@{key:NSNull.null});
    CHECK([LCUCSharedOrUDString(key) isEqual:@"ud-value"],"tombstone falls back to ud");
    // 非字符串值不冒充字符串（主题 id/模式校验靠它）
    LCUCSharedSetValues(@{key:@8});
    CHECK(LCUCSharedOrUDString(key)==nil,"non-string shared not string");
    CHECK([LCUCSharedOrUDValue(key) isEqual:@8],"non-string shared value readable");
    LCUCSharedSetValues(@{key:NSNull.null});
    [UD() removeObjectForKey:key]; [UD() synchronize];
    unsetenv("LC_HOME_PATH");
    [NSFileManager.defaultManager removeItemAtPath:tmp error:nil];

    printf("guest_pet: %d passed, %d failed\n",pass,fail);
    return fail?1:0;
}}
