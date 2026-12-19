#pragma once
// LCUCAnimGallery.h — 鲸鱼娘动画 / 哈希仙人单选下载画廊（恢复 0.6.9 行为）
// 选哪个下哪个原生动画，不限个数（存指定下载文件夹）；已缓存点选直接启用。
// 不再整主题下载（鲸鱼娘 157MB / 哈希仙人 180MB 整包已从下载目录下架）。
#import <UIKit/UIKit.h>
#import <ImageIO/ImageIO.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import "LCUCAnimGalleryVC.h"
#import "LCUCDesign.h"

static NSString *AnimSafeFileName(NSString *name){
    NSMutableString *m=[NSMutableString string];
    for(NSUInteger i=0;i<name.length;i++){
        unichar c=[name characterAtIndex:i];
        if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.')[m appendFormat:@"%C",c];
        else [m appendString:@"_"];
    }
    return m.length?m:@"anim";
}
static unsigned long long AnimDirSize(NSString *dir){
    NSDictionary *selfAttrs=[NSFileManager.defaultManager attributesOfItemAtPath:dir error:nil];
    if([selfAttrs[NSFileType] isEqualToString:NSFileTypeRegular])
        return [selfAttrs[NSFileSize] unsignedLongLongValue];
    unsigned long long t=0; NSDirectoryEnumerator *en=[NSFileManager.defaultManager enumeratorAtPath:dir];
    for(NSString *f in en){NSDictionary *a=[NSFileManager.defaultManager attributesOfItemAtPath:[dir stringByAppendingPathComponent:f] error:nil];
        if([a[NSFileType] isEqualToString:NSFileTypeRegular])t+=[a[NSFileSize] unsignedLongLongValue];}
    return t;
}
static UIImage *AnimDownscaledImage(NSData *d,CGFloat maxPx){
    if(!d.length)return nil;
    CGImageSourceRef src=CGImageSourceCreateWithData((__bridge CFDataRef)d,NULL);
    if(!src)return nil;
    NSDictionary *opts=@{(id)kCGImageSourceCreateThumbnailFromImageAlways:@YES,
        (id)kCGImageSourceThumbnailMaxPixelSize:@(maxPx),
        (id)kCGImageSourceCreateThumbnailWithTransform:@YES};
    CGImageRef cg=CGImageSourceCreateThumbnailAtIndex(src,0,(__bridge CFDictionaryRef)opts);
    CFRelease(src);
    if(!cg)return nil;
    UIImage *img=[UIImage imageWithCGImage:cg scale:UIScreen.mainScreen.scale orientation:UIImageOrientationUp]; CGImageRelease(cg);
    return img;
}
static UIImage *PredecodedFrame(CGImageRef cg){
    size_t w=CGImageGetWidth(cg),h=CGImageGetHeight(cg);
    CGColorSpaceRef cs=CGColorSpaceCreateDeviceRGB();
    CGContextRef c=CGBitmapContextCreate(NULL,w,h,8,0,cs,(CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(cs);
    if(!c)return [UIImage imageWithCGImage:cg];
    CGContextDrawImage(c,CGRectMake(0,0,w,h),cg);
    CGImageRef dec=CGBitmapContextCreateImage(c); CGContextRelease(c);
    UIImage *img=dec?[UIImage imageWithCGImage:dec]:[UIImage imageWithCGImage:cg];
    if(dec)CGImageRelease(dec);
    return img;
}
// 素材透明原生动画（APNG/动画WebP/GIF），ImageIO 逐帧预解码播放，不做假动态。
// 授权：鲸鱼娘 © ZipZipPipe、上善无形、鹿鹿 rullerzhou-afk，CC BY-NC-SA 4.0；
// 哈希仙人 © 鹿鹿 rullerzhou-afk（clawd-themes），致谢见 README。
static NSString *AnimSelectedTitle(void){return SafeString(SharedOrUD(kAnimSelectedTitle));}
static NSString *AnimProjectKey(NSInteger p){return p==1?@"hash":@"whale";}
static NSString *AnimCacheDir(NSInteger p){
    // 指定了下载文件夹就下载到该文件夹（<文件夹>/whale|hash）并从该文件夹使用；
    // 未指定才用默认 Documents/LCUCAnimCache。旧版写死默认目录，指定文件夹对单选动画没作用。
    NSString *root=LCUCDownloadFolderPath();
    if(!root){NSString *docs=LCUCDocuments(); if(!docs)return nil;
        root=LCUCAnimCacheRoot(docs);}
    NSString *d=[root stringByAppendingPathComponent:AnimProjectKey(p)];
    [NSFileManager.defaultManager createDirectoryAtPath:d withIntermediateDirectories:YES attributes:nil error:nil];
    return d;
}
static NSString *AnimFilePath(NSInteger p,NSString *aid){
    NSString *d=AnimCacheDir(p); if(!d||!aid.length)return nil;
    return [d stringByAppendingPathComponent:[AnimSafeFileName(aid) stringByAppendingString:(p==1?@".apng":@".mp4")]]; // 保留真实扩展名：无扩展名 AVFoundation 认不出 mp4，下载校验/解码全失败
}
static NSArray<NSString*> *AnimLRU(NSInteger p){
    return SafeArray([UD() objectForKey:[@"LCUC.animLRU." stringByAppendingString:AnimProjectKey(p)]]);
}
static void AnimTouch(NSInteger p,NSString *aid){
    if(!aid.length)return;
    NSMutableArray *lru=[AnimLRU(p) mutableCopy];
    [lru removeObject:aid]; [lru addObject:aid]; // 不限个数，不再自动覆盖旧动画
    [UD() setObject:lru forKey:[@"LCUC.animLRU." stringByAppendingString:AnimProjectKey(p)]];
    [UD() synchronize];
}
NSUInteger AnimCachedCount(NSInteger p){ return AnimLRU(p).count; }
static BOOL AnimCached(NSInteger p,NSString *aid){
    // 指定文件夹与默认目录都算已下载，与设置页/状态行一致
    for(NSDictionary *it in AnimDownloadedItems())
        if([it[@"project"] integerValue]==p&&[it[@"id"] isEqual:aid])return YES;
    return NO;
}
static NSArray<NSDictionary*> *AnimCatalog(NSInteger project); // 清单见下方
static NSArray<NSDictionary*> *AnimDownloadedItems(void);
static NSString *AnimKnownTitle(NSInteger p,NSString *aid){
    NSDictionary *saved=SafeDict([UD() objectForKey:@"LCUC.animTitles"]);
    NSString *t=SafeString(saved[[NSString stringWithFormat:@"%@:%@",AnimProjectKey(p),aid]]);
    if(t.length)return t;
    if(p==1)for(NSDictionary *it in AnimCatalog(1))if([it[@"id"] isEqual:aid])return it[@"title"];
    NSDictionary *whale=@{@"idle":@"陪你发一会儿呆",@"working":@"今天也在努力呀",@"thinking":@"认真想一想",
        @"rice":@"发现电饭煲啦",@"tail":@"把尾巴擦得亮晶晶",@"rain":@"撑着小伞去踩水",@"pool":@"泡在泳池里偷个懒",
        @"conductor":@"大家一起来合奏",@"bus":@"搭上鲸鱼巴士去兜风",@"done":@"任务完成啦！",@"drag":@"被拎起来也要晃一晃",
        @"notify":@"有件事要你确认哦",@"poke":@"戳我干嘛，哼！",@"error":@"报错也要被接住",
        @"sleep-idle-to-dozing":@"慢慢钻进纸箱里",@"sleep-dozing-loop":@"在纸箱里轻轻呼吸",
        @"sleep-dozing-to-cloud":@"从纸箱飘进云朵",@"sleep-idle-to-cloud":@"乘着云朵进入深睡",
        @"sleep-cloud-loop":@"睡在软绵绵的云上",@"sleep-cloud-to-idle":@"睡饱啦，回来陪你",
        @"mini-enter":@"从屏幕边探出头来",@"mini-idle":@"趴在屏幕边陪着你",@"mini-peek":@"撑起身子看看你",
        @"mini-alert":@"叮！有事找你",@"mini-happy":@"砰！做完啦",@"mini-working":@"认真干饭中",
        @"mini-sleep-enter":@"闭着眼也来陪你",@"mini-sleep-idle":@"趴在屏幕边睡着了",@"mini-sleep-peek":@"睡着也撑起身子"};
    return whale[aid]?:aid;
}
static void AnimRemember(NSDictionary *item,NSInteger p){
    NSMutableDictionary *titles=[SafeDict([UD() objectForKey:@"LCUC.animTitles"]) mutableCopy];
    NSMutableDictionary *posters=[SafeDict([UD() objectForKey:@"LCUC.animPosters"]) mutableCopy];
    NSString *key=[NSString stringWithFormat:@"%@:%@",AnimProjectKey(p),item[@"id"]];
    if(SafeString(item[@"title"]).length)titles[key]=item[@"title"];
    if(SafeString(item[@"poster"]).length)posters[key]=item[@"poster"];
    [UD() setObject:titles forKey:@"LCUC.animTitles"];
    [UD() setObject:posters forKey:@"LCUC.animPosters"];
}
// 已下载动画全量扫描：指定文件夹 + 默认目录都算（旧版只认一处，下载了设置里不显示的主因）
static NSArray<NSDictionary*> *gAnimDownloadedCache; static NSTimeInterval gAnimDownloadedAt;
static NSUInteger gAnimDownloadedGen;
static void AnimInvalidateDownloadedCache(void){
    @synchronized(NSString.class){ gAnimDownloadedCache=nil; gAnimDownloadedAt=0; gAnimDownloadedGen++; }
}
static NSArray<NSDictionary*> *AnimDownloadedItems(void){
  @synchronized(NSString.class){
    // 3 秒缓存：cell/徽标/状态行频繁调用。整段加锁防并发扫描互相覆盖：
    // 下载前启动的旧扫描后完成会把刚下载的哈希冲掉（下载了不显示主因之一）
    if(gAnimDownloadedCache&&NSDate.date.timeIntervalSince1970-gAnimDownloadedAt<3)
        return gAnimDownloadedCache;
    NSMutableArray *out=[NSMutableArray array]; NSMutableSet *seen=[NSMutableSet set];
    NSMutableDictionary *bestByKey=[NSMutableDictionary dictionary]; // 同 id 多副本取最大可读，坏/截断副本不遮好副本
    NSString *docs=LCUCDocuments();
    NSMutableArray *roots=[NSMutableArray array];
    NSString *sel=LCUCDownloadFolderPath(); if(sel)[roots addObject:sel];
    if(docs){[roots addObject:LCUCAnimCacheRoot(docs)];
        [roots addObject:[docs stringByAppendingPathComponent:@"LCUCAnimCache"]];} // 旧位置未迁完也扫/清
    // 主题缓存根也扫：指定文件夹/默认切换后旧下载可能只剩在这一根里，
    // 旧版只扫指定+默认两处，鲸鱼娘已下载多个却只显示当前一个就是漏了这里/子目录。
    NSString *storeRoot=LCUCSharedThemeStore().animCacheRootDir;
    if(storeRoot&&![roots containsObject:storeRoot])[roots addObject:storeRoot];
    // 全根递归按路径分类：hash/hash-sage 目录或 hash-sage- 前缀文件=哈希仙人，
    // whale/whale-chan=鲸鱼娘。旧版只扫 root/hash 等固定一层，落点稍有偏差就下载了不显示。
    for(NSString *root in roots){
        NSDirectoryEnumerator *en=[NSFileManager.defaultManager enumeratorAtPath:root];
        for(NSString *rel in en){
            NSArray *parts=rel.pathComponents;
            if([parts containsObject:@"themes"])continue; // 整主题素材不灌进单选分类
            NSString *file=rel.lastPathComponent;
            NSInteger p=-1;
            // 只认插件管理目录（根下 whale/hash 子目录递归）或根顶层带前缀文件：
            // 全根递归会把用户自己文件夹深处的 whale/movie.mp4 误认已下载并可误删。
            NSString *first=parts.firstObject;
            if([first isEqual:@"hash"]||[first isEqual:@"hash-sage"]||
               (parts.count==1&&[file hasPrefix:@"hash-sage-"]))p=1;
            else if([first isEqual:@"whale"]||[first isEqual:@"whale-chan"]||
                    (parts.count==1&&[file hasPrefix:@"whale-chan-"]))p=0;
            if(p<0)continue;
            NSString *ext=rel.pathExtension.lowercaseString;
            BOOL ok=p==1?([ext isEqual:@"apng"]||[ext isEqual:@"png"]||[ext isEqual:@"gif"]||[ext isEqual:@"webp"])
                        :([ext isEqual:@"mp4"]||[ext isEqual:@"mov"]||[ext isEqual:@"apng"]||[ext isEqual:@"gif"]);
            if(!ok)continue;
            NSString *full=[root stringByAppendingPathComponent:rel];
            NSDictionary *attrs=[NSFileManager.defaultManager attributesOfItemAtPath:full error:nil];
            if(![attrs[NSFileType] isEqual:NSFileTypeRegular])continue;
            if([attrs[NSFileSize] unsignedLongLongValue]<1024)continue;
            NSString *aid=file.stringByDeletingPathExtension;
            for(NSString *pre in @[@"hash-sage-",@"whale-chan-"])
                if([aid hasPrefix:pre])aid=[aid substringFromIndex:pre.length];
            NSRange dot=[aid rangeOfString:@"." options:NSBackwardsSearch];
            if(dot.location!=NSNotFound&&aid.length-dot.location>7)
                aid=[aid substringToIndex:dot.location];
            for(NSString *suf in @[@"-480",@"-720",@"-960",@"-1080"])
                if([aid hasSuffix:suf])aid=[aid substringToIndex:aid.length-suf.length];
            if(!aid.length)continue;
            if(![NSFileManager.defaultManager isReadableFileAtPath:full])continue;
            NSString *key=[NSString stringWithFormat:@"%@:%@",AnimProjectKey(p),aid];
            unsigned long long fsize=[attrs[NSFileSize] unsignedLongLongValue];
            NSDictionary *prevBest=bestByKey[key];
            if(prevBest&&[prevBest[@"size"] unsignedLongLongValue]>=fsize)continue;
            bestByKey[key]=@{@"anim":@YES,@"project":@(p),@"id":aid,@"name":AnimKnownTitle(p,aid),
                @"path":full,@"size":@(fsize),@"source":p==1?@"哈希仙人动画":@"鲸鱼娘动画"};
        }
    }
    for(NSString *key in bestByKey){ [seen addObject:key]; [out addObject:bestByKey[key]]; }
    // 下载登记兜底：下载完成写过 LRU 的 id，文件在当前落点就必须显示，扫描漏了也不许消失
    for(NSInteger p=0;p<2;p++)for(NSString *aid in AnimLRU(p)){
        if(![aid isKindOfClass:NSString.class]||!aid.length)continue;
        NSString *key=[NSString stringWithFormat:@"%@:%@",AnimProjectKey(p),aid];
        if([seen containsObject:key])continue;
        NSString *full=AnimFilePath(p,aid);
        NSDictionary *attrs=full?[NSFileManager.defaultManager attributesOfItemAtPath:full error:nil]:nil;
        if(![attrs[NSFileType] isEqual:NSFileTypeRegular]||
           [attrs[NSFileSize] unsignedLongLongValue]<1024)continue;
        [seen addObject:key];
        [out addObject:@{@"anim":@YES,@"project":@(p),@"id":aid,@"name":AnimKnownTitle(p,aid),
            @"path":full,@"source":p==1?@"哈希仙人动画":@"鲸鱼娘动画"}];
    }
    [out sortUsingDescriptors:@[[NSSortDescriptor sortDescriptorWithKey:@"source" ascending:YES],
        [NSSortDescriptor sortDescriptorWithKey:@"name" ascending:YES]]];
    LCUC_LOG(@"anim downloaded scan roots=%lu whale=%lu hash=%lu",
        (unsigned long)roots.count,
        (unsigned long)[out filteredArrayUsingPredicate:
            [NSPredicate predicateWithFormat:@"project == 0"]].count,
        (unsigned long)[out filteredArrayUsingPredicate:
            [NSPredicate predicateWithFormat:@"project == 1"]].count);
    gAnimDownloadedCache=[out copy]; gAnimDownloadedAt=NSDate.date.timeIntervalSince1970;
    return gAnimDownloadedCache;
  }
}
// 鲸鱼娘 mp4 带透明通道但 AVAssetImageGenerator 取帧丢 alpha、底色变白，
// 预览就是白方块。边缘泛洪去白：只清与边缘连通的近白背景，角色身上白衣服/眼睛保留。
static UIImage *AnimStripWhiteBackground(UIImage *img){
    CGImageRef cg=img.CGImage; if(!cg)return img;
    size_t w=CGImageGetWidth(cg),h=CGImageGetHeight(cg);
    if(!w||!h||w>1024||h>1024)return img;
    CGColorSpaceRef cs=CGColorSpaceCreateDeviceRGB();
    uint8_t *buf=calloc(w*h,4);
    if(!buf){CGColorSpaceRelease(cs);return img;}
    CGContextRef c=CGBitmapContextCreate(buf,w,h,8,w*4,cs,(CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(cs);
    if(!c){free(buf);return img;}
    CGContextDrawImage(c,CGRectMake(0,0,w,h),cg);
    // 四角不近白 = 本来就透明/有色底，不动
    size_t corners[4]={0,w-1,(h-1)*w,h*w-1}; BOOL whiteCorner=NO;
    for(int i=0;i<4;i++){uint8_t *px=buf+corners[i]*4;
        if(px[3]>200&&px[0]>238&&px[1]>238&&px[2]>238)whiteCorner=YES;}
    if(whiteCorner){
        uint8_t *vis=calloc(w*h,1);
        size_t *stack=malloc(w*h*sizeof(size_t)); size_t sp=0;
        if(!vis||!stack){free(vis);free(stack);CGContextRelease(c);free(buf);return img;}
        #define LCUC_PUSH(idx) do{size_t _i=(idx); if(!vis[_i]){vis[_i]=1;stack[sp++]=_i;}}while(0)
        for(size_t x=0;x<w;x++){LCUC_PUSH(x);LCUC_PUSH((h-1)*w+x);}
        for(size_t y=0;y<h;y++){LCUC_PUSH(y*w);LCUC_PUSH(y*w+w-1);}
        while(sp){
            size_t i=stack[--sp]; uint8_t *px=buf+i*4;
            int mn=MIN(px[0],MIN(px[1],px[2]));
            if(px[3]<16)continue;                 // 已透明，不扩散
            if(mn<232)continue;                    // 角色本体，不扩散不清（模拟实测 232 少吃浅色）
            // 近白背景清透明，232-252 羽化过渡防白边
            double a=mn>=252?0:(252.0-mn)/20.0;
            px[0]=(uint8_t)(px[0]*a);px[1]=(uint8_t)(px[1]*a);px[2]=(uint8_t)(px[2]*a);
            px[3]=(uint8_t)(255*a);
            size_t x=i%w,y=i/w;
            if(x>0)LCUC_PUSH(i-1);
            if(x+1<w)LCUC_PUSH(i+1);
            if(y>0)LCUC_PUSH(i-w);
            if(y+1<h)LCUC_PUSH(i+w);
        }
        #undef LCUC_PUSH
        free(vis);free(stack);
    }
    CGImageRef out=CGBitmapContextCreateImage(c);
    CGContextRelease(c);free(buf);
    UIImage *r=out?[UIImage imageWithCGImage:out]:img;
    if(out)CGImageRelease(out);
    return r;
}
static UIImage *AnimPreviewImage(NSString *path){ // 已下载动画首帧预览（后台调用）
    if(!path.length)return nil;
    if([path.pathExtension.lowercaseString isEqual:@"mp4"]){
        AVURLAsset *asset=[AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:path] options:nil];
        AVAssetImageGenerator *gen=[[AVAssetImageGenerator alloc] initWithAsset:asset];
        gen.appliesPreferredTrackTransform=YES; gen.maximumSize=CGSizeMake(288,288);
        CGImageRef cg=[gen copyCGImageAtTime:CMTimeMakeWithSeconds(0.1,600) actualTime:NULL error:nil];
        if(!cg)return nil;
        UIImage *img=[UIImage imageWithCGImage:cg]; CGImageRelease(cg); return AnimStripWhiteBackground(img);
    }
    NSData *data=[NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:nil];
    return AnimStripWhiteBackground(AnimDownscaledImage(data,288));
}
static void AnimDiscoverAssets(NSInteger p,void(^done)(NSArray<NSString*>*urls));
static void AnimFetchCatalog(NSInteger p,void(^done)(NSArray<NSDictionary*>*items));
// 帧时长：优先 ImageIO 属性，APNG 再解析 fcTL 兜底
static NSTimeInterval AnimFrameDelay(CGImageSourceRef src,size_t i){
    NSDictionary *props=(__bridge_transfer NSDictionary*)CGImageSourceCopyPropertiesAtIndex(src,i,NULL);
    for(NSString *k in @[(NSString*)kCGImagePropertyGIFDictionary,(NSString*)kCGImagePropertyPNGDictionary,
                         (NSString*)kCGImagePropertyWebPDictionary]){
        NSDictionary *d=SafeDict(props[k]);
        NSNumber *delay=d[(NSString*)kCGImagePropertyGIFUnclampedDelayTime]?:d[(NSString*)kCGImagePropertyGIFDelayTime]
            ?:d[@"DelayTime"]?:d[@"delayTime"];
        if([delay isKindOfClass:NSNumber.class]&&delay.doubleValue>0.005)return delay.doubleValue;
    }
    return 0;
}
static NSArray<NSNumber*> *APNGDelays(NSData *data){
    const uint8_t *b=data.bytes; NSUInteger n=data.length;
    if(n<8||memcmp(b,"\x89PNG\r\n\x1a\n",8))return nil;
    NSMutableArray *out=[NSMutableArray array]; NSUInteger off=8;
    while(off+12<=n){
        uint32_t len=((uint32_t)b[off]<<24)|((uint32_t)b[off+1]<<16)|((uint32_t)b[off+2]<<8)|b[off+3];
        if(off+12+len>n)break;
        if(!memcmp(b+off+4,"fcTL",4)&&len>=26){
            const uint8_t *f=b+off+8;
            uint16_t num=(f[20]<<8)|f[21], den=(f[22]<<8)|f[23];
            double d=den?((double)num/den):((double)num/100.0);
            [out addObject:@(d>0.005?d:0.08)];
        }
        if(!memcmp(b+off+4,"IEND",4))break;
        off+=12+len;
    }
    return out.count?out:nil;
}
static NSArray<UIImage*> *gAnimFrames; static NSString *gAnimFramesKey; static NSTimeInterval gAnimInterval=0.08;
static void AnimInvalidateFrames(void){ gAnimFrames=nil; gAnimFramesKey=nil; AnimInvalidateDownloadedCache(); }
// 单来源清理清全部落点（指定文件夹+默认+主题缓存根），旧版只删当前目录，
// 另一处副本还在、已下载照样显示。返回删后残留文件数。
static NSArray<NSString*> *AnimProjectPaths(NSInteger p){
    NSMutableSet *paths=[NSMutableSet set];
    NSString *docs=LCUCDocuments();
    NSString *sel=LCUCDownloadFolderPath();
    NSMutableArray *roots=[NSMutableArray array];
    if(docs){[roots addObject:LCUCAnimCacheRoot(docs)];
        [roots addObject:[docs stringByAppendingPathComponent:@"LCUCAnimCache"]];} // 旧位置未迁完也扫/清
    NSString *storeRoot=LCUCSharedThemeStore().animCacheRootDir;
    if(storeRoot&&![roots containsObject:storeRoot]&&![storeRoot isEqual:sel])[roots addObject:storeRoot];
    NSArray *subs=p==1?@[@"hash",@"hash-sage"]:@[@"whale",@"whale-chan"];
    NSString *prefix=p==1?@"hash-sage-":@"whale-chan-";
    NSFileManager *fm=NSFileManager.defaultManager;
    // 插件自有根：整子目录清理。指定下载文件夹是用户目录，绝不整删 whale/hash 目录，
    // 只删已扫描认定的条目文件（下方），用户自己的同名目录/文件保留。
    for(NSString *root in roots){
        if(sel&&[root isEqual:sel])continue;
        for(NSString *sub in subs){
            NSString *path=[root stringByAppendingPathComponent:sub];
            BOOL isDir=NO;
            if([fm fileExistsAtPath:path isDirectory:&isDir]&&isDir)
                [paths addObject:path.stringByStandardizingPath];
        }
        NSError *enumErr=nil;
        NSArray *children=[fm contentsOfDirectoryAtPath:root error:&enumErr];
        if(!children)continue; // 枚举失败不猜、不删
        for(NSString *child in children){
            if(![child hasPrefix:prefix])continue;
            NSString *path=[root stringByAppendingPathComponent:child];
            BOOL isDir=NO;
            if([fm fileExistsAtPath:path isDirectory:&isDir]&&!isDir)
                [paths addObject:path.stringByStandardizingPath];
        }
    }
    if(sel.length){
        for(NSDictionary *it in AnimDownloadedItems()){
            if([it[@"project"] integerValue]!=p)continue;
            NSString *path=it[@"path"];
            if(path.length&&[path.stringByStandardizingPath hasPrefix:
                [sel.stringByStandardizingPath stringByAppendingString:@"/"]])
                [paths addObject:path.stringByStandardizingPath];
        }
    }
    // 去掉被父目录覆盖的子路径，防重复计大小
    NSArray *sorted=[paths.allObjects sortedArrayUsingSelector:@selector(compare:)];
    NSMutableArray *out=[NSMutableArray array];
    for(NSString *path in sorted){
        BOOL covered=NO;
        for(NSString *kept in out)
            if([path hasPrefix:[kept stringByAppendingString:@"/"]]){covered=YES;break;}
        if(!covered)[out addObject:path];
    }
    return out;
}
static unsigned long long AnimProjectDownloadedBytes(NSInteger p){
    unsigned long long total=0;
    for(NSString *path in AnimProjectPaths(p))total+=AnimDirSize(path);
    return total;
}
static NSUInteger AnimClearProject(NSInteger p){
    NSFileManager *fm=NSFileManager.defaultManager;
    for(NSString *path in AnimProjectPaths(p))
        if([fm fileExistsAtPath:path])[fm removeItemAtPath:path error:NULL];
    AnimInvalidateFrames();
    return AnimProjectPaths(p).count;
}
static BOOL gAnimDecoding=NO;
static void (^gAnimPendingDone)(NSArray<UIImage*>*,NSTimeInterval); // 解码中切换形象：排队最新请求，不丢回调
static NSArray<UIImage*> *AnimFramesCached(NSTimeInterval *intervalOut){
    if(intervalOut)*intervalOut=gAnimInterval;
    NSString *sel=SafeString(SharedOrUD(kAnimSelected));
    return (sel.length&&[sel isEqualToString:gAnimFramesKey])?gAnimFrames:nil;
}
static void AnimFramesAsync(void(^done)(NSArray<UIImage*>*frames,NSTimeInterval interval)){
    NSTimeInterval iv=0; NSArray *hit=AnimFramesCached(&iv);
    if(hit){if(done)done(hit,iv);return;}
    if(gAnimDecoding){gAnimPendingDone=[done copy];return;}
    NSString *sel=SafeString(SharedOrUD(kAnimSelected));
    NSArray *parts=[sel componentsSeparatedByString:@":"];
    if(parts.count!=2){if(done)dispatch_async(dispatch_get_main_queue(),^{done(nil,0);});return;}
    NSInteger p=[parts[0] isEqualToString:@"hash"]?1:0;
    NSString *path=AnimFilePath(p,parts[1]);
    // 当前落点文件缺失/过小时用扫描到的最佳副本（异根好副本不被坏副本遮住）
    unsigned long long curSize=path?[[NSFileManager.defaultManager attributesOfItemAtPath:path error:NULL][NSFileSize] unsignedLongLongValue]:0;
    if(curSize<1024){
        for(NSDictionary *it in AnimDownloadedItems())
            if([it[@"project"] integerValue]==p&&[it[@"id"] isEqual:parts[1]]){path=it[@"path"];break;}
    }
    if(!path||![NSFileManager.defaultManager fileExistsAtPath:path]){if(done)dispatch_async(dispatch_get_main_queue(),^{done(nil,0);});return;}
    gAnimDecoding=YES;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        NSDate *t0=NSDate.date;
        NSData *data=[NSData dataWithContentsOfFile:path];
        NSMutableArray<UIImage*> *out=[NSMutableArray array];
        NSTimeInterval interval=0.08; size_t count=0;
        if(data.length){
            CGImageSourceRef src=CGImageSourceCreateWithData((__bridge CFDataRef)data,NULL);
            if(src){
                count=CGImageSourceGetCount(src);
                NSArray<NSNumber*> *apng=APNGDelays(data);
                double total=0;
                for(size_t i=0;i<count;i++){
                    double d=AnimFrameDelay(src,i);
                    if(d<=0&&i<apng.count)d=apng[i].doubleValue;
                    total+=d>0?d:0.08;
                }
                // 帧太多均匀抽帧封顶120（下载多次后内存峰值防闪退），间隔按总时长摊
                size_t step=count>120?(size_t)ceil(count/120.0):1;
                for(size_t i=0;i<count;i+=step){
                    @autoreleasepool{
                        NSDictionary *opts=@{(id)kCGImageSourceCreateThumbnailFromImageAlways:@YES,
                            (id)kCGImageSourceThumbnailMaxPixelSize:@160,
                            (id)kCGImageSourceCreateThumbnailWithTransform:@YES};
                        CGImageRef cg=CGImageSourceCreateThumbnailAtIndex(src,i,(__bridge CFDictionaryRef)opts);
                        if(!cg)cg=CGImageSourceCreateImageAtIndex(src,i,NULL);
                        if(cg){[out addObject:PredecodedFrame(cg)];CGImageRelease(cg);}
                    }
                }
                if(out.count&&total>0)interval=total/out.count;
                CFRelease(src);
            }
        }
        if(!out.count&&data.length){ // 透明 HEVC MP4：AVFoundation 逐帧取图，24fps
            AVURLAsset *asset=[AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:path] options:nil];
            double dur=CMTimeGetSeconds(asset.duration);
            if(dur>0.2){
                AVAssetImageGenerator *gen=[[AVAssetImageGenerator alloc] initWithAsset:asset];
                gen.appliesPreferredTrackTransform=YES;
                gen.maximumSize=CGSizeMake(160,160);
                gen.requestedTimeToleranceBefore=kCMTimeZero;
                gen.requestedTimeToleranceAfter=kCMTimeZero;
                count=(size_t)MIN(120,MAX(2,(NSInteger)(dur*24)));
                for(size_t i=0;i<count;i++){
                    @autoreleasepool{
                        CMTime t=CMTimeMakeWithSeconds(dur*i/count,600);
                        CGImageRef cg=[gen copyCGImageAtTime:t actualTime:NULL error:nil];
                        if(cg){[out addObject:PredecodedFrame(cg)];CGImageRelease(cg);}
                    }
                }
                if(out.count)interval=dur/out.count;
            }
        }
        LCUC_LOG(@"anim %@ file=%luB frames=%lu decoded=%lu interval=%.3f in %.0fms",sel,
            (unsigned long)data.length,(unsigned long)count,(unsigned long)out.count,interval,
            [NSDate.date timeIntervalSinceDate:t0]*1000);
        dispatch_async(dispatch_get_main_queue(),^{
            gAnimDecoding=NO;
            BOOL stillSelected=[sel isEqualToString:SafeString(SharedOrUD(kAnimSelected))];
            if(out.count&&stillSelected){
                gAnimFrames=[out copy]; gAnimFramesKey=sel; gAnimInterval=interval;
            }
            void (^pending)(NSArray<UIImage*>*,NSTimeInterval)=gAnimPendingDone;
            gAnimPendingDone=nil;
            if(pending&&!stillSelected){ AnimFramesAsync(pending); return; } // 形象已切换，解新形象
            if(done)done(out.count?[out copy]:nil,interval);
            if(pending&&pending!=done)pending(out.count?[out copy]:nil,interval);
            if(!done&&!pending)[NSNotificationCenter.defaultCenter postNotificationName:@"LCUCFloatStateChanged" object:nil];
        });
    });
}
// 动画完整性校验：截断文件不许过关。APNG 全 chunk 走查到 IEND 且 fcTL 数与 acTL 一致；
// MP4 顶层 box 走查含 moov/mdat、时长可读且尾部帧可解；其余 ImageIO 数帧+解末帧。
static BOOL AnimValidateFile(NSString *path){
    NSData *data=[NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:nil];
    if(data.length<1024)return NO;
    const uint8_t *b=data.bytes; NSUInteger n=data.length;
    if(n>8&&!memcmp(b,"\x89PNG\r\n\x1a\n",8)){
        NSUInteger off=8; uint32_t declared=0, fctl=0; BOOL iend=NO, idat=NO;
        while(off+12<=n){
            uint32_t len=((uint32_t)b[off]<<24)|((uint32_t)b[off+1]<<16)|((uint32_t)b[off+2]<<8)|b[off+3];
            if(off+12+(NSUInteger)len>n)return NO; // chunk 越界=截断
            if(!memcmp(b+off+4,"acTL",4)&&len>=8)
                declared=((uint32_t)b[off+8]<<24)|((uint32_t)b[off+9]<<16)|((uint32_t)b[off+10]<<8)|b[off+11];
            else if(!memcmp(b+off+4,"fcTL",4))fctl++;
            else if(!memcmp(b+off+4,"IDAT",4)||!memcmp(b+off+4,"fdAT",4))idat=YES;
            else if(!memcmp(b+off+4,"IEND",4)){iend=YES;break;}
            off+=12+len;
        }
        if(!iend||!idat||declared<2||fctl<declared)return NO;
        // chunk 全走查到 IEND 已防截断；ImageIO 只验首帧可解，避免其 APNG 帧数口径误杀
        CGImageSourceRef src=CGImageSourceCreateWithData((__bridge CFDataRef)data,NULL);
        BOOL ok=src&&CGImageSourceGetCount(src)>=1;
        if(ok){CGImageRef first=CGImageSourceCreateImageAtIndex(src,0,NULL);
            ok=first!=NULL; if(first)CGImageRelease(first);}
        if(src)CFRelease(src);
        return ok;
    }
    if(n>12&&!memcmp(b+4,"ftyp",4)){
        NSUInteger off=0; BOOL moov=NO,mdat=NO;
        while(off+8<=n){
            uint64_t box=((uint64_t)b[off]<<24)|((uint64_t)b[off+1]<<16)|((uint64_t)b[off+2]<<8)|b[off+3];
            NSUInteger header=8;
            if(box==1){ if(off+16>n)return NO; box=0;
                for(int i=0;i<8;i++)box=(box<<8)|b[off+8+i]; header=16; }
            else if(box==0)box=n-off;
            if(box<header||off+box>n)return NO; // box 越界=截断
            if(!memcmp(b+off+4,"moov",4))moov=YES;
            if(!memcmp(b+off+4,"mdat",4))mdat=YES;
            off+=(NSUInteger)box;
        }
        if(!moov||!mdat)return NO;
        NSString *tmp=[path stringByAppendingPathExtension:@"mp4"];
        BOOL copied=[NSFileManager.defaultManager copyItemAtPath:path toPath:tmp error:nil];
        NSString *usePath=copied?tmp:path;
        AVURLAsset *asset=[AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:usePath] options:nil];
        double dur=CMTimeGetSeconds(asset.duration);
        BOOL ok=dur>0.2&&isfinite(dur)&&[asset tracksWithMediaType:AVMediaTypeVideo].count>0;
        if(ok){
            AVAssetImageGenerator *gen=[[AVAssetImageGenerator alloc] initWithAsset:asset];
            gen.appliesPreferredTrackTransform=YES; gen.maximumSize=CGSizeMake(160,160);
            ok=NO;
            for(double frac=0.9;frac>=0.09&&!ok;frac-=0.4){ // 尾部取帧失败退中段/前段，不误杀
                CGImageRef cg=[gen copyCGImageAtTime:CMTimeMakeWithSeconds(dur*frac,600) actualTime:NULL error:nil];
                ok=cg!=NULL; if(cg)CGImageRelease(cg);
            }
        }
        if(copied)[NSFileManager.defaultManager removeItemAtPath:tmp error:nil];
        return ok;
    }
    CGImageSourceRef src=CGImageSourceCreateWithData((__bridge CFDataRef)data,NULL);
    size_t count=src?CGImageSourceGetCount(src):0;
    BOOL ok=count>=2;
    if(ok){CGImageRef last=CGImageSourceCreateImageAtIndex(src,count-1,NULL);
        ok=last!=NULL; if(last)CGImageRelease(last);}
    if(src)CFRelease(src);
    return ok;
}
// 真取消：登记当前下载/探活任务，取消直接 cancel 任务而非只作废回调
static NSURLSessionTask *gAnimDLTask;
static BOOL gAnimDLCancelled=NO;
static void AnimCancelDownload(void){
    gAnimDLCancelled=YES;
    [gAnimDLTask cancel]; gAnimDLTask=nil;
}
static void DownloadAnim(NSInteger p,NSDictionary *item,void(^progress)(double frac,long long doneBytes,long long totalBytes),void(^done)(BOOL ok,NSString *msg)){
    NSString *aid=SafeString(item[@"id"]);
    if(!aid.length||p<0||p>1){if(done)done(NO,@"动画信息不完整");return;}
    gAnimDLCancelled=NO;
    if(AnimCached(p,aid)){
        // 文件只在默认目录、当前指定文件夹时先复制过来，否则播放找不到黑屏
        NSString *dst=AnimFilePath(p,aid);
        for(NSDictionary *it in AnimDownloadedItems())
            if([it[@"project"] integerValue]==p&&[it[@"id"] isEqual:aid]&&dst&&
               ![dst isEqual:it[@"path"]]&&![NSFileManager.defaultManager fileExistsAtPath:dst]){
                NSError *copyErr=nil;
                BOOL copied=[NSFileManager.defaultManager copyItemAtPath:it[@"path"] toPath:dst error:&copyErr];
                unsigned long long srcSize=[[NSFileManager.defaultManager attributesOfItemAtPath:it[@"path"] error:NULL][NSFileSize] unsignedLongLongValue];
                unsigned long long dstSize=[[NSFileManager.defaultManager attributesOfItemAtPath:dst error:NULL][NSFileSize] unsignedLongLongValue];
                if(!copied||dstSize!=srcSize||!AnimValidateFile(dst)){
                    [NSFileManager.defaultManager removeItemAtPath:dst error:NULL];
                    if(done)done(NO,@"已下载文件复制到当前文件夹失败"); return;
                }
            }
        if(!dst||![NSFileManager.defaultManager fileExistsAtPath:dst]||!AnimValidateFile(dst)){
            if(done)done(NO,@"已下载文件损坏，请清理后重新下载"); return;}
        AnimTouch(p,aid); AnimInvalidateFrames();
        if(done){AnimRemember(item,p); done(YES,@"已下载");} return;}
    NSString *urlStr=SafeString(item[@"url"]);
    if(!urlStr.length){
        // 哈希仙人：页面 JS 拼接素材地址，静态扫描扫不到。候选目录逐个探活：
        // Range 取头部验 PNG 签名+acTL（APNG 标志），命中才下全文件，不盲猜。
        NSString *file=SafeString(item[@"file"]);
        AnimDiscoverAssets(p,^(NSArray<NSString*>*urls){
            NSString *hit=nil;
            for(NSString *u in urls)if(file.length&&[u containsString:file]){hit=u;break;}
            if(hit){NSMutableDictionary *m=[item mutableCopy]; m[@"url"]=hit; DownloadAnim(p,m,progress,done); return;}
            NSArray *bases=@[@"https://hash-sage-art.pages.dev/progress/assets/",
                @"https://hash-sage-art.pages.dev/progress/",
                @"https://hash-sage-art.pages.dev/progress/anim/",
                @"https://hash-sage-art.pages.dev/progress/animations/",
                @"https://hash-sage-art.pages.dev/progress/apng/",
                @"https://hash-sage-art.pages.dev/progress/media/",
                @"https://hash-sage-art.pages.dev/assets/",
                @"https://hash-sage-art.pages.dev/anim/",
                @"https://hash-sage-art.pages.dev/"];
            __block void (^probe)(NSUInteger);
            probe=^(NSUInteger i){
                if(i>=bases.count){if(done)done(NO,@"未在项目页找到该动画文件，站点可能已改版");return;}
                NSString *cand=[bases[i] stringByAppendingString:file];
                if(gAnimDLCancelled){if(done)done(NO,@"已取消");return;}
                NSMutableURLRequest *rq=[NSMutableURLRequest requestWithURL:[NSURL URLWithString:cand]];
                rq.timeoutInterval=15; [rq setValue:@"bytes=0-4095" forHTTPHeaderField:@"Range"];
                NSURLSessionDataTask *probeTask=[NSURLSession.sharedSession dataTaskWithRequest:rq completionHandler:^(NSData *d,NSURLResponse *r,NSError *e){
                    if(gAnimDLCancelled){if(done)done(NO,@"已取消");return;}
                    NSInteger code=[r isKindOfClass:NSHTTPURLResponse.class]?((NSHTTPURLResponse*)r).statusCode:0;
                    BOOL png=d.length>8&&!memcmp(d.bytes,"\x89PNG\r\n\x1a\n",8);
                    BOOL actl=png&&[d rangeOfData:[@"acTL" dataUsingEncoding:NSASCIIStringEncoding]
                        options:0 range:NSMakeRange(0,MIN(d.length,(NSUInteger)4096))].location!=NSNotFound;
                    LCUC_LOG(@"anim probe %@ code=%ld png=%d actl=%d",cand,(long)code,png,actl);
                    if((code==200||code==206)&&actl){
                        NSMutableDictionary *m=[item mutableCopy]; m[@"url"]=cand; DownloadAnim(p,m,progress,done);
                    }else probe(i+1);
                }];
                gAnimDLTask=probeTask; [probeTask resume];
            };
            probe(0);
        });
        return;
    }
    NSURL *url=[NSURL URLWithString:urlStr];
    if(!url){if(done)done(NO,@"动画地址无效");return;}
    NSURLSessionConfiguration *cfg=[NSURLSessionConfiguration ephemeralSessionConfiguration];
    cfg.timeoutIntervalForRequest=60; cfg.timeoutIntervalForResource=300;
    NSURLSession *ses=[NSURLSession sessionWithConfiguration:cfg];
    __block NSURLSessionDownloadTask *dtask=nil; __block NSTimer *obs=nil;
    dtask=[ses downloadTaskWithURL:url completionHandler:^(NSURL *loc,NSURLResponse *resp,NSError *err){
        BOOL ok=NO; NSString *msg=nil;
        @try{
            NSInteger code=[resp isKindOfClass:NSHTTPURLResponse.class]?((NSHTTPURLResponse*)resp).statusCode:0;
            NSDictionary *attrs=loc?[NSFileManager.defaultManager attributesOfItemAtPath:loc.path error:nil]:nil;
            unsigned long long size=[attrs[NSFileSize] unsignedLongLongValue];
            if(err)msg=err.localizedDescription;
            else if(code>=400)msg=[NSString stringWithFormat:@"HTTP %ld",(long)code];
            else if(!loc||size<1024)msg=@"下载内容异常";
            else if(size>45*1024*1024)msg=@"动画超过 45MB，已放弃";
            else{
                size_t frames=AnimValidateFile(loc.path)?2:0;
                if(frames<2)msg=@"下载内容不是原生动画";
                else{
                    NSString *dst=AnimFilePath(p,aid);
                    NSString *tmpDst=dst?[dst stringByAppendingFormat:@".part-%@",NSUUID.UUID.UUIDString]:nil;
                    ok=tmpDst&&[NSFileManager.defaultManager moveItemAtPath:loc.path toPath:tmpDst error:nil];
                    if(ok&&[NSFileManager.defaultManager fileExistsAtPath:dst]){
                        NSError *repErr=nil;
                        ok=[NSFileManager.defaultManager replaceItemAtURL:[NSURL fileURLWithPath:dst]
                            withItemAtURL:[NSURL fileURLWithPath:tmpDst] backupItemName:nil
                            options:0 resultingItemURL:nil error:&repErr];
                    }else if(ok)ok=[NSFileManager.defaultManager moveItemAtPath:tmpDst toPath:dst error:nil];
                    if(!ok&&tmpDst)[NSFileManager.defaultManager removeItemAtPath:tmpDst error:nil];
                    if(ok){AnimTouch(p,aid); AnimInvalidateDownloadedCache();
                        AnimRemember(item,p);
                        msg=[NSString stringWithFormat:@"已下载 %.1f MB",size/1048576.0];}
                    else msg=@"保存失败";
                }
            }
        }@catch(NSException *e){msg=e.reason?:@"下载异常";}
        [obs invalidate]; obs=nil;
        if(gAnimDLTask==dtask)gAnimDLTask=nil;
        LCUC_LOG(@"anim download %@:%@ ok=%d %@",AnimProjectKey(p),aid,ok,msg?:@"-");
        if(done)dispatch_async(dispatch_get_main_queue(),^{done(ok,msg);});
        [ses finishTasksAndInvalidate];
    }];
    if(progress){
        progress(0,0,0);
        obs=[NSTimer scheduledTimerWithTimeInterval:0.15 repeats:YES block:^(NSTimer *t){
            NSProgress *prog=dtask.progress;
            dispatch_async(dispatch_get_main_queue(),^{progress(prog.fractionCompleted,prog.completedUnitCount,prog.totalUnitCount);});
        }];
    }
    gAnimDLTask=dtask;
    [dtask resume];
}
// 清单：哈希仙人内置（标题/海报/文件名实查自站点）；鲸鱼娘动画运行时拉站点清单解析，
// 选哪个才下载哪个。直链不写死：下载前从项目页/脚本里按文件名定位当前素材地址，防站点改版失效。
static NSArray<NSDictionary*> *AnimCatalog(NSInteger project){
    if(project==1){
        NSString *posterBase=@"https://hash-sage-art.pages.dev/progress/posters/";
        NSArray *defs=@[
          @[@"idle",@"静立待机",@"71帧·7.5秒·4.1MB"],@[@"idle-cloud-play",@"指尖戏云",@"66帧·5.4秒·4.9MB"],
          @[@"thinking",@"掐诀推演",@"185帧·15.4秒·12.2MB"],@[@"working",@"执笔制符",@"60帧·5秒·3.7MB"],
          @[@"juggling",@"御剑·哈希符文",@"61帧·5秒·8.7MB"],@[@"busy",@"纸灵协作",@"120帧·10秒·7.5MB"],
          @[@"attention",@"完成收功",@"61帧·5.1秒·5.3MB"],@[@"notification",@"小铃轻唤",@"60帧·5秒·3.7MB"],
          @[@"error",@"怎么又炸了",@"41帧·3.4秒·3.1MB"],@[@"sweeping",@"拂尘引纸",@"48帧·4秒·3.5MB"],
          @[@"carrying",@"牵云运匣",@"48帧·4秒·4.1MB"],@[@"yawning",@"哈欠入盹",@"61帧·5秒·3.4MB"],
          @[@"dozing",@"托腮轻盹",@"61帧·5秒·3.3MB"],@[@"collapsing",@"云来安睡",@"73帧·6秒·5.1MB"],
          @[@"dnd-sleep",@"直接安睡",@"49帧·4秒·3.4MB"],@[@"sleeping",@"云上代码梦",@"453帧·37.8秒·37MB"],
          @[@"waking",@"伸懒腰醒来",@"65帧·5.4秒·5MB"],@[@"roam",@"乘云而行",@"60帧·5秒·4.9MB"],
          @[@"roam-left",@"乘云而行·左",@"60帧·5秒·4.9MB"],@[@"react-drag",@"张手轻摆",@"67帧·5.6秒·4.1MB"],
          @[@"react-surprise",@"小小吃惊",@"57帧·4.6秒·3.4MB"],@[@"react-annoyed",@"有点嫌弃",@"50帧·4秒·2.9MB"],
          @[@"mini-idle",@"贴边呼吸",@"48帧·4秒·4.8MB"],@[@"mini-enter",@"从右侧走入",@"25帧·2秒·2.2MB"],
          @[@"mini-peek",@"探出与呼吸",@"118帧·9.7秒·11.9MB"],@[@"mini-working",@"挥符验印",@"48帧·4秒·4.9MB"],
          @[@"mini-working-left",@"挥符验印·左",@"48帧·4秒·4.9MB"],@[@"mini-happy",@"竖卷收功",@"40帧·3.3秒·4.1MB"],
          @[@"mini-happy-left",@"竖卷收功·左",@"40帧·3.3秒·4.1MB"],@[@"mini-alert",@"摇铃金纹",@"48帧·4秒·5MB"],
          @[@"mini-enter-sleep",@"闭眼梦游",@"49帧·4秒·4.1MB"],@[@"mini-sleep",@"贴墙安眠",@"48帧·4秒·4.8MB"],
        ];
        NSMutableArray *out=[NSMutableArray array];
        for(NSArray *d in defs){
            NSString *file=[NSString stringWithFormat:@"hash-sage-%@.apng",d[0]];
            NSString *posterId=[d[0] stringByReplacingOccurrencesOfString:@"-left" withString:@""];
            [out addObject:@{@"id":d[0],@"title":d[1],@"meta":d[2],@"file":file,
                @"url":[@"https://hash-sage-art.pages.dev/progress/assets/" stringByAppendingString:file], // 实测直链，其余路径是 SPA 兜底 HTML
                @"poster":[posterBase stringByAppendingFormat:@"hash-sage-%@.webp",posterId]}];
        }
        return out;
    }
    return @[]; // 鲸鱼娘：运行时拉动画站清单（见 AnimFetchCatalog）
}
static NSMutableDictionary<NSNumber*,NSArray<NSString*>*> *gAnimAssetURLs;
static void AnimDiscoverAssets(NSInteger p,void(^done)(NSArray<NSString*>*urls)){
    if(!gAnimAssetURLs)gAnimAssetURLs=[NSMutableDictionary dictionary];
    NSArray *hit=gAnimAssetURLs[@(p)];
    if(hit.count){done(hit);return;}
    NSString *page=p==1?@"https://hash-sage-art.pages.dev/progress/":@"https://whale.clawdondesk.com/";
    NSURL *base=[NSURL URLWithString:page];
    NSMutableArray<NSString*> *found=[NSMutableArray array];
    void (^scan)(NSString*)=^(NSString *text){
        if(!text.length)return;
        NSRegularExpression *re=[NSRegularExpression regularExpressionWithPattern:
            @"[\"'\\(]([^\"'\\s\\)]+\\.(?:apng|webp|gif|mp4|mov)(?:\\?[^\"'\\s\\)]*)?)[\"'\\)]"
            options:NSRegularExpressionCaseInsensitive error:nil];
        for(NSTextCheckingResult *m in [re matchesInString:text options:0 range:NSMakeRange(0,text.length)]){
            NSString *rel=[text substringWithRange:[m rangeAtIndex:1]];
            NSURL *u=[NSURL URLWithString:([rel containsString:@"/"]||[rel hasPrefix:@"http"])?rel:[@"media/" stringByAppendingString:rel] relativeToURL:base];
            if(u&&![found containsObject:u.absoluteString])[found addObject:u.absoluteString];
        }
    };
    [[NSURLSession.sharedSession dataTaskWithURL:base completionHandler:^(NSData *data,NSURLResponse *resp,NSError *err){
        NSString *html=data.length?[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding]:nil;
        scan(html);
        // 再扫页面引用的 JS（鲸鱼娘 clips 清单在脚本里）
        NSMutableArray<NSURL*> *scripts=[NSMutableArray array];
        if(html.length){
            NSRegularExpression *re=[NSRegularExpression regularExpressionWithPattern:
                @"(?:src|href)=[\"']([^\"']+\.(?:js|json)(?:\?[^\"']*)?)[\"']" options:0 error:nil];
            for(NSTextCheckingResult *m in [re matchesInString:html options:0 range:NSMakeRange(0,html.length)]){
                NSURL *u=[NSURL URLWithString:[html substringWithRange:[m rangeAtIndex:1]] relativeToURL:base];
                if(u&&scripts.count<16)[scripts addObject:u];
            }
        }
        if(!scripts.count){
            dispatch_async(dispatch_get_main_queue(),^{gAnimAssetURLs[@(p)]=[found copy];done([found copy]);});
            return;
        }
        dispatch_group_t grp=dispatch_group_create();
        for(NSURL *u in scripts){
            dispatch_group_enter(grp);
            [[NSURLSession.sharedSession dataTaskWithURL:u completionHandler:^(NSData *d,NSURLResponse *r,NSError *e){
                NSString *txt=d.length?[[NSString alloc] initWithData:d encoding:NSUTF8StringEncoding]:nil;
                @synchronized(found){scan(txt);}
                if(txt.length){ // 二级清单 clips/manifest 继续扫，全部动画都列出
                    NSRegularExpression *re2=[NSRegularExpression regularExpressionWithPattern:
                        @"[\"']([^\"']*(?:clips|manifest|catalog|animations?|data)[^\"']*\.(?:js|json)(?:\?[^\"']*)?)[\"']"
                        options:NSRegularExpressionCaseInsensitive error:nil];
                    for(NSTextCheckingResult *m in [re2 matchesInString:txt options:0 range:NSMakeRange(0,txt.length)]){
                        NSURL *u2=[NSURL URLWithString:[txt substringWithRange:[m rangeAtIndex:1]] relativeToURL:base];
                        if(!u2)continue;
                        dispatch_group_enter(grp);
                        [[NSURLSession.sharedSession dataTaskWithURL:u2 completionHandler:^(NSData *d2,NSURLResponse *r2,NSError *e2){
                            @synchronized(found){scan(d2.length?[[NSString alloc] initWithData:d2 encoding:NSUTF8StringEncoding]:nil);}
                            dispatch_group_leave(grp);
                        }] resume];
                    }
                }
                dispatch_group_leave(grp);
            }] resume];
        }
        dispatch_group_notify(grp,dispatch_get_main_queue(),^{
            gAnimAssetURLs[@(p)]=[found copy]; done([found copy]);});
    }] resume];
}
static NSString *AnimTitleForFile(NSString *file){
    NSDictionary *known=@{@"idle":@"待机发呆",@"working":@"认真敲键盘",@"conductor":@"指挥乐队",
        @"done":@"完成举对勾",@"drag":@"拖拽挣扎",@"error":@"报错小剧场",@"mini-peek":@"迷你探头",
        @"thinking":@"思考",@"reading":@"读书",@"eating":@"干饭",@"rice":@"捧饭",@"sleep":@"睡觉",
        @"sleeping":@"安睡",@"mini-idle":@"迷你待机",@"mini-sleep":@"迷你睡觉",@"alert":@"提醒",
        @"notification":@"举单提醒",@"happy":@"开心",@"wave":@"挥手"};
    NSString *stem=file.lastPathComponent.stringByDeletingPathExtension;
    // 去掉尺寸/哈希后缀：idle-480.43339af0 -> idle
    stem=[[stem componentsSeparatedByString:@"."] firstObject];
    stem=[stem stringByReplacingOccurrencesOfString:@"-480" withString:@""];
    stem=[stem stringByReplacingOccurrencesOfString:@"-960" withString:@""];
    stem=[stem stringByReplacingOccurrencesOfString:@"whale-chan-" withString:@""];
    stem=[stem stringByReplacingOccurrencesOfString:@"whalechan-" withString:@""];
    return known[stem]?:stem;
}
static void AnimFetchCatalog(NSInteger p,void(^done)(NSArray<NSDictionary*>*items)){
    if(p==1){done(AnimCatalog(1));return;}
    // 鲸鱼娘动画：拉 clips.js 解析全部 29 段（中文名映射，480档mp4+poster）
    NSURL *u=[NSURL URLWithString:@"https://whale.clawdondesk.com/clips.js"];
    [[NSURLSession.sharedSession dataTaskWithURL:u completionHandler:^(NSData *data,NSURLResponse *resp,NSError *err){
        NSMutableArray *out=[NSMutableArray array];
        @try{
            NSString *txt=data.length?[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding]:nil;
            NSRange brace=[txt rangeOfString:@"{"];
            if(brace.location!=NSNotFound){
                NSString *json=[txt substringFromIndex:brace.location];
                while([json hasSuffix:@";"]||[json hasSuffix:@"\n"]||[json hasSuffix:@" "])
                    json=[json substringToIndex:json.length-1];
                id root=[NSJSONSerialization JSONObjectWithData:[json dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
                NSDictionary *clips=SafeDict(SafeDict(root)[@"clips"]);
                if(!clips.count)clips=SafeDict(root);
                NSDictionary *names=@{@"idle":@"陪你发一会儿呆",@"working":@"今天也在努力呀",@"thinking":@"认真想一想",
                    @"rice":@"发现电饭煲啦",@"tail":@"把尾巴擦得亮晶晶",@"rain":@"撑着小伞去踩水",
                    @"pool":@"泡在泳池里偷个懒",@"conductor":@"大家一起来合奏",@"bus":@"搭上鲸鱼巴士去兜风",
                    @"done":@"任务完成啦！",@"drag":@"被拎起来也要晃一晃",@"notify":@"有件事要你确认哦",
                    @"poke":@"戳我干嘛，哼！",@"error":@"报错也要被接住",@"sleep-idle-to-dozing":@"慢慢钻进纸箱里",
                    @"sleep-dozing-loop":@"在纸箱里轻轻呼吸",@"sleep-dozing-to-cloud":@"从纸箱飘进云朵",
                    @"sleep-idle-to-cloud":@"乘着云朵进入深睡",@"sleep-cloud-loop":@"睡在软绵绵的云上",
                    @"sleep-cloud-to-idle":@"睡饱啦，回来陪你",@"mini-enter":@"从屏幕边探出头来",
                    @"mini-idle":@"趴在屏幕边陪着你",@"mini-peek":@"撑起身子看看你",@"mini-alert":@"叮！有事找你",
                    @"mini-happy":@"砰！做完啦",@"mini-working":@"认真干饭中",@"mini-sleep-enter":@"闭着眼也来陪你",
                    @"mini-sleep-idle":@"趴在屏幕边睡着了",@"mini-sleep-peek":@"睡着也撑起身子"};
                NSArray *order=@[@"idle",@"working",@"thinking",@"rice",@"tail",@"rain",@"pool",@"conductor",@"bus",
                    @"done",@"drag",@"notify",@"poke",@"error",@"sleep-idle-to-dozing",@"sleep-dozing-loop",
                    @"sleep-dozing-to-cloud",@"sleep-idle-to-cloud",@"sleep-cloud-loop",@"sleep-cloud-to-idle",
                    @"mini-enter",@"mini-idle",@"mini-peek",@"mini-alert",@"mini-happy",@"mini-working",
                    @"mini-sleep-enter",@"mini-sleep-idle",@"mini-sleep-peek"];
                NSMutableArray *keys=[order mutableCopy];
                for(NSString *k in clips.allKeys)if(![keys containsObject:k])[keys addObject:k];
                for(NSString *key in keys){
                    NSDictionary *c=SafeDict(clips[key]); if(!c.count)continue;
                    NSDictionary *tier=SafeDict(SafeDict(c[@"tiers"])[@"480"]);
                    NSDictionary *mp4=SafeDict(tier[@"mp4"]);
                    NSString *file=SafeString(mp4[@"file"]);
                    if(!file.length)continue;
                    NSDictionary *poster=SafeDict(SafeDict(c[@"poster"])[@"480"]);
                    NSString *pf=SafeString(poster[@"file"]);
                    double dur=[c[@"durationMs"] doubleValue]/1000.0;
                    double mb=[mp4[@"bytes"] doubleValue]/1048576.0;
                    [out addObject:@{@"id":key,@"title":names[key]?:key,
                        @"meta":[NSString stringWithFormat:@"%@帧·%.1f秒·%.1fMB",c[@"count"]?:@"",dur,mb],
                        @"file":file,
                        @"url":[@"https://whale.clawdondesk.com/media/" stringByAppendingString:file],
                        @"poster":pf.length?[@"https://whale.clawdondesk.com/media/" stringByAppendingString:pf]:@""}];
                }
            }
        }@catch(NSException *e){LCUC_LOG(@"whale clips parse %@",e);}
        LCUC_LOG(@"whale anim catalog %lu items (clips.js)",(unsigned long)out.count);
        if(out.count){dispatch_async(dispatch_get_main_queue(),^{done([out copy]);});return;}
        // 兜底：站点素材扫描
        AnimDiscoverAssets(0,^(NSArray<NSString*>*urls){
            NSMutableArray *fb=[NSMutableArray array]; NSMutableSet *seen=[NSMutableSet set];
            for(NSString *url in urls){
                NSString *file=url.lastPathComponent, *low=file.lowercaseString;
                if([low hasPrefix:@"hero-"]||[low hasPrefix:@"dmaster"]||[low containsString:@"-poster-"])continue;
                NSString *stem=[[file.stringByDeletingPathExtension componentsSeparatedByString:@"."] firstObject];
                stem=[stem stringByReplacingOccurrencesOfString:@"-480" withString:@""];
                if([seen containsObject:stem])continue; [seen addObject:stem];
                [fb addObject:@{@"id":stem,@"title":AnimTitleForFile(file),@"meta":file.pathExtension.uppercaseString,
                    @"file":file,@"url":url,@"poster":@""}];
            }
            done([fb copy]);
        });
    }] resume];
}
@interface LCUCAnimGalleryVC ()
@property NSArray<NSDictionary*> *items;
@property NSCache *thumbCache;
@property NSMutableDictionary *thumbTasks;
@property UIActivityIndicatorView *spinner;
@property BOOL fetchingCatalog;
@property UILabel *statusLabel;
@property UIProgressView *dlProgress;
@property BOOL selecting;
@end
@implementation LCUCAnimGalleryVC
- (instancetype)init{
    return [super initWithCollectionViewLayout:LCUCGridLayout()];
}
- (void)viewDidLoad{
    [super viewDidLoad];
    BOOL hash=self.project==1;
    self.title=hash?@"哈希仙人动画":@"鲸鱼娘动画";
    self.navigationItem.prompt=nil; // 顶部只留标题，署名放底部状态行，不挤导航栏
    self.collectionView.backgroundColor=LCUCGroupedBackground();
    [self.collectionView registerClass:UICollectionViewCell.class forCellWithReuseIdentifier:@"anim"];
    self.thumbCache=[NSCache new]; self.thumbCache.countLimit=80;
    self.thumbTasks=[NSMutableDictionary dictionary];
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc] initWithTitle:@"清理"
        style:UIBarButtonItemStylePlain target:self action:@selector(clearCache)];
    self.spinner=[[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleMedium];
    self.spinner.translatesAutoresizingMaskIntoConstraints=NO;
    [self.view addSubview:self.spinner];
    self.statusLabel=LCUCStatusBar();
    [self.view addSubview:self.statusLabel];
    self.dlProgress=[[UIProgressView alloc] initWithProgressViewStyle:UIProgressViewStyleDefault];
    self.dlProgress.translatesAutoresizingMaskIntoConstraints=NO;
    self.dlProgress.hidden=YES; self.dlProgress.progress=0;
    self.dlProgress.layer.cornerRadius=1.5; self.dlProgress.clipsToBounds=YES;
    self.dlProgress.trackTintColor=[UIColor.separatorColor colorWithAlphaComponent:0.5];
    [self.view addSubview:self.dlProgress];
    self.collectionView.contentInset=UIEdgeInsetsMake(0,0,44,0);
    [NSLayoutConstraint activateConstraints:@[
        [self.spinner.centerXAnchor constraintEqualToAnchor:self.view.centerXAnchor],
        [self.spinner.centerYAnchor constraintEqualToAnchor:self.view.centerYAnchor constant:-30],
        [self.statusLabel.leadingAnchor constraintEqualToAnchor:self.view.leadingAnchor],
        [self.statusLabel.trailingAnchor constraintEqualToAnchor:self.view.trailingAnchor],
        [self.statusLabel.bottomAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.bottomAnchor constant:-12],
        [self.statusLabel.heightAnchor constraintEqualToConstant:18],
        [self.dlProgress.centerXAnchor constraintEqualToAnchor:self.view.centerXAnchor],
        [self.dlProgress.widthAnchor constraintEqualToConstant:120],
        [self.dlProgress.topAnchor constraintEqualToAnchor:self.statusLabel.bottomAnchor constant:5],
        [self.dlProgress.heightAnchor constraintEqualToConstant:3]]];
    [self refreshStatus];
}
- (void)refreshStatus{
    if(!self.items.count&&!self.fetchingCatalog){ self.fetchingCatalog=YES; // 防清单为空无限重拉
        self.statusLabel.text=@"正在拉取动画清单…";
        __weak typeof(self) weakSelf=self;
        AnimFetchCatalog(self.project,^(NSArray<NSDictionary*>*items){
            __strong typeof(weakSelf) self=weakSelf; if(!self)return;
            self.fetchingCatalog=NO; self.items=items; [self refreshStatus];});
    }
    unsigned long long sz=AnimDirSize(AnimCacheDir(self.project));
    NSUInteger downloaded=0;
    for(NSDictionary *it in AnimDownloadedItems())if([it[@"project"] integerValue]==self.project)downloaded++;
    self.statusLabel.text=self.items.count
        ?[NSString stringWithFormat:@"共 %lu 个 · 已下载 %lu 个 · %.1f MB · © 鹿鹿",
            (unsigned long)self.items.count,(unsigned long)downloaded,sz/1048576.0]
        :@"清单拉取失败，检查网络后重进";
    [self.collectionView reloadData];
}
- (CGSize)collectionView:(UICollectionView*)cv layout:(UICollectionViewLayout*)l
    sizeForItemAtIndexPath:(NSIndexPath*)ip{
    return LCUCGridItemSize(cv.bounds.size.width);
}
- (NSInteger)collectionView:(UICollectionView*)cv numberOfItemsInSection:(NSInteger)s{return self.items.count;}
- (UICollectionViewCell*)collectionView:(UICollectionView*)cv cellForItemAtIndexPath:(NSIndexPath*)ip{
    UICollectionViewCell *c=[cv dequeueReusableCellWithReuseIdentifier:@"anim" forIndexPath:ip];
    if(ip.row<0||ip.row>=(NSInteger)self.items.count)return c;
    NSDictionary *item=self.items[ip.row];
    NSString *aid=item[@"id"];
    objc_setAssociatedObject(c,@"lcucAnimId",aid,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    UIImageView *iv; UILabel *lb,*mt; UIButton *ck;
    LCUCGridCellViews(c,&iv,&lb,&ck,&mt);
    NSString *meta=SafeString(item[@"meta"]);
    lb.text=item[@"title"]; mt.text=meta;
    NSString *sel=SafeString([UD() objectForKey:kAnimSelected]);
    BOOL mine=[sel isEqualToString:[NSString stringWithFormat:@"%@:%@",AnimProjectKey(self.project),aid]];
    ck.userInteractionEnabled=NO; LCUCApplyBadge(ck,mine?LCUCBadgeUsing:(AnimCached(self.project,aid)?LCUCBadgeDownloaded:LCUCBadgeDownload));
    iv.image=[self.thumbCache objectForKey:aid];
    if(!iv.image)[self loadThumb:item cell:c];
    return c;
}
- (void)loadThumb:(NSDictionary*)item cell:(UICollectionViewCell*)cell{
    NSString *aid=item[@"id"], *raw=SafeString(item[@"poster"]);
    if(!raw.length||self.thumbTasks[aid])return;
    __weak typeof(self) weakSelf=self;
    NSURLSessionDataTask *task=[NSURLSession.sharedSession dataTaskWithURL:[NSURL URLWithString:raw]
        completionHandler:^(NSData *data,NSURLResponse *resp,NSError *err){
        UIImage *img=(!err&&data.length)?AnimDownscaledImage(data,384):nil;
        dispatch_async(dispatch_get_main_queue(),^{
            __strong typeof(weakSelf) self=weakSelf; if(!self)return;
            [self.thumbTasks removeObjectForKey:aid];
            if(!img)return;
            [self.thumbCache setObject:img forKey:aid];
            for(UICollectionViewCell *vis in self.collectionView.visibleCells)
                if([objc_getAssociatedObject(vis,@"lcucAnimId") isEqualToString:aid])
                    ((UIImageView*)[vis.contentView viewWithTag:41]).image=img;
        });
    }];
    self.thumbTasks[aid]=task; [task resume];
}
- (void)collectionView:(UICollectionView*)cv didEndDisplayingCell:(UICollectionViewCell*)cell
    forItemAtIndexPath:(NSIndexPath*)ip{
    NSString *aid=objc_getAssociatedObject(cell,@"lcucAnimId");
    NSURLSessionDataTask *t=aid?self.thumbTasks[aid]:nil;
    if(t){[t cancel]; [self.thumbTasks removeObjectForKey:aid];}
}
- (void)collectionView:(UICollectionView*)cv didSelectItemAtIndexPath:(NSIndexPath*)ip{
    if(self.selecting)return;
    if(ip.row<0||ip.row>=(NSInteger)self.items.count)return;
    NSDictionary *item=self.items[ip.row];
    self.selecting=YES; [self.spinner startAnimating];
    self.dlProgress.hidden=NO; self.dlProgress.progress=0;
    self.statusLabel.text=[NSString stringWithFormat:@"正在下载 %@ … 0%%",item[@"title"]];
    __weak typeof(self) weakSelf=self;
    DownloadAnim(self.project,item,^(double frac,long long dn,long long tot){
        __strong typeof(weakSelf) self=weakSelf; if(!self||!self.selecting)return;
        self.dlProgress.hidden=NO;
        if(tot>0){self.dlProgress.progress=(float)frac;
            self.statusLabel.text=[NSString stringWithFormat:@"正在下载 %@ … %.1f/%.1f MB（%d%%）",
                item[@"title"],dn/1048576.0,tot/1048576.0,(int)(frac*100)];}
        else self.statusLabel.text=[NSString stringWithFormat:@"正在下载 %@ … %.1f MB",
            item[@"title"],dn/1048576.0];
    },^(BOOL ok,NSString *msg){
        __strong typeof(weakSelf) self=weakSelf; if(!self)return;
        self.selecting=NO; [self.spinner stopAnimating];
        self.dlProgress.progress=ok?1:0; self.dlProgress.hidden=YES;
        [self refreshStatus];
        if(ok){
            [UD() setObject:[NSString stringWithFormat:@"%@:%@",AnimProjectKey(self.project),item[@"id"]] forKey:kAnimSelected];
            [UD() setObject:item[@"title"] forKey:kAnimSelectedTitle];
            [UD() setInteger:6 forKey:kFloatStyle]; // 6=单选动画（8 已是贴边主题）
            [UD() synchronize];
            gAnimFrames=nil; gAnimFramesKey=nil;
            [NSNotificationCenter.defaultCenter postNotificationName:@"LCUCTriggerChanged" object:nil];
            [self.collectionView reloadData];
            UIAlertController *ac=[UIAlertController alertControllerWithTitle:@"桌面宠物已生效"
                message:[NSString stringWithFormat:@"%@\n%@",item[@"title"],msg?:@""]
                preferredStyle:UIAlertControllerStyleAlert];
            [ac addAction:[UIAlertAction actionWithTitle:@"好" style:UIAlertActionStyleDefault handler:^(UIAlertAction *a){
                [self.navigationController popViewControllerAnimated:YES];}]];
            [self presentViewController:ac animated:YES completion:nil];
        }else{
            UIAlertController *ac=[UIAlertController alertControllerWithTitle:@"下载失败"
                message:[NSString stringWithFormat:@"%@\n%@",item[@"title"],msg?:@"请检查网络后重试"]
                preferredStyle:UIAlertControllerStyleAlert];
            [ac addAction:[UIAlertAction actionWithTitle:@"好" style:UIAlertActionStyleCancel handler:nil]];
            [self presentViewController:ac animated:YES completion:nil];
        }
    });
}
- (void)clearCache{
    unsigned long long size=AnimProjectDownloadedBytes(self.project);
    UIAlertController *ac=[UIAlertController alertControllerWithTitle:@"清理已下载动画？"
        message:[NSString stringWithFormat:@"将删除全部已下载动画，共约 %.1f MB，清理后需重新下载。",size/1048576.0]
        preferredStyle:UIAlertControllerStyleAlert];
    [ac addAction:[UIAlertAction actionWithTitle:@"全部清理" style:UIAlertActionStyleDestructive handler:^(UIAlertAction *a){
        AnimClearProject(self.project);
        [UD() removeObjectForKey:[@"LCUC.animLRU." stringByAppendingString:AnimProjectKey(self.project)]];
        NSString *sel=SafeString([UD() objectForKey:kAnimSelected]);
        if([sel hasPrefix:[AnimProjectKey(self.project) stringByAppendingString:@":"]]){
            [UD() removeObjectForKey:kAnimSelected]; [UD() removeObjectForKey:kAnimSelectedTitle];
            if(FloatStyle()==6)[UD() setInteger:9 forKey:kFloatStyle];
            gAnimFrames=nil; gAnimFramesKey=nil;
        }
        [UD() synchronize];
        [NSNotificationCenter.defaultCenter postNotificationName:@"LCUCTriggerChanged" object:nil];
        [self refreshStatus];
    }]];
    [ac addAction:[UIAlertAction actionWithTitle:@"取消" style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:ac animated:YES completion:nil];
}
@end
