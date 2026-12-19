#pragma once
#import <UIKit/UIKit.h>

// 单选动画画廊：0=鲸鱼娘动画 1=哈希仙人动画 2=Muse 动画，选哪个下哪个，不限个数。
@interface LCUCAnimGalleryVC : UICollectionViewController
@property (nonatomic) NSInteger project;
@end

static NSString *AnimSelectedTitle(void);
static void AnimFramesAsync(void(^done)(NSArray<UIImage*>*frames,NSTimeInterval interval));
static NSArray<UIImage*> *AnimFramesCached(NSTimeInterval *intervalOut);
NSUInteger AnimCachedCount(NSInteger project);

static NSString *AnimProjectKey(NSInteger p);
static NSInteger AnimProjectFromKey(NSString *key);
static NSString *AnimProjectSourceName(NSInteger p);
static UIImage *AnimAnimatedImageFromData(NSData *data, CGFloat maxPx);
static NSString *AnimFilePath(NSInteger p, NSString *aid);
static void AnimTouch(NSInteger p, NSString *aid);
static NSArray<NSString *> *AnimLRU(NSInteger p);
static NSString *AnimKnownTitle(NSInteger p, NSString *aid);
static NSArray<NSDictionary *> *AnimDownloadedItems(void);
static UIImage *AnimPreviewImage(NSString *path);
static NSArray<UIImage *> *DoraemonFrames(void);
static UIImage *FloatCustomImage(void);
// 下载主题统一页用（实现在 LCUCAnimGallery.h，.m 后段才导入，故前置声明）
static void AnimFetchCatalog(NSInteger p, void(^done)(NSArray<NSDictionary*>*items));
static void AnimCancelDownload(void);
static void DownloadAnim(NSInteger p, NSDictionary *item,
    void(^progress)(double frac,long long doneBytes,long long totalBytes),
    void(^done)(BOOL ok,NSString *msg));
static NSString *AnimCacheDir(NSInteger p);
static unsigned long long AnimDirSize(NSString *dir);
static UIImage *AnimDownscaledImage(NSData *d, CGFloat maxPx);
static void AnimInvalidateFrames(void);
static void AnimInvalidateDownloadedCache(void);
static unsigned long long AnimProjectDownloadedBytes(NSInteger p);
static NSUInteger AnimClearProject(NSInteger p); // 返回残留数，0=清干净
