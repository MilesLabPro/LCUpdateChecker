#import <UIKit/UIKit.h>

@interface HeaderTestPage : LCUCThemeDownloadVC
@end
@implementation HeaderTestPage
- (void)_loadCatalog {}
- (void)_loadCurrent {}
- (void)_refreshDownloadedKeys {}
@end

@interface HeaderTestApp : UIResponder <UIApplicationDelegate>
@property (nonatomic, strong) UIWindow *window;
@end

@implementation HeaderTestApp
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options {
    self.window = [[UIWindow alloc] initWithFrame:UIScreen.mainScreen.bounds];
    UIViewController *host = [UIViewController new];
    self.window.rootViewController = host;
    [self.window makeKeyAndVisible];
    HeaderTestPage *page = [HeaderTestPage new];
    [host addChildViewController:page];
    [host.view addSubview:page.view];
    [page didMoveToParentViewController:host];
    dispatch_async(dispatch_get_main_queue(), ^{
        NSString *directory = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
        NSMutableString *report = [NSMutableString string];
        UISegmentedControl *tabs = [page valueForKey:@"sources"];
        UISearchBar *search = [page valueForKey:@"search"];
        UIView *content = [(UITableViewController *)page tableView].tableHeaderView;
        for (NSNumber *width in @[@390, @320, @369, @600]) {
            page.view.frame = CGRectMake(0, 0, width.doubleValue, 680);
            [page.view layoutIfNeeded];
            for (NSNumber *index in @[@0, @1, @0, @1]) {
                tabs.selectedSegmentIndex = index.integerValue;
                [tabs sendActionsForControlEvents:UIControlEventValueChanged];
                [page.view layoutIfNeeded];
                CGRect tabRect = [tabs convertRect:tabs.bounds toView:page.view];
                CGRect searchRect = [search convertRect:search.bounds toView:page.view];
                CGRect contentRect = [content convertRect:content.bounds toView:page.view];
                BOOL codex = index.integerValue == 1;
                BOOL valid = tabs && search && content && CGRectGetMinX(tabRect) >= 15.9 &&
                    CGRectGetMaxX(tabRect) <= width.doubleValue - 15.9 && tabRect.size.width > 200 &&
                    tabRect.size.height >= 30 && tabRect.size.height <= 44 && search.hidden != codex &&
                    CGRectGetMaxY(contentRect) >= CGRectGetMaxY(codex ? searchRect : tabRect) &&
                    (!codex || (searchRect.size.height >= 44 && CGRectGetMinY(searchRect) >= CGRectGetMaxY(tabRect) &&
                                CGRectGetMinX(searchRect) >= 0 && CGRectGetMaxX(searchRect) <= width.doubleValue)) &&
                    contentRect.size.height == (codex ? 100 : 48);
                [report appendFormat:@"%@ %@ %@ %@ %@\n", valid ? @"PASS" : @"FAIL", width, index,
                    NSStringFromCGRect(tabRect), NSStringFromCGRect(searchRect)];
                if (width.integerValue == 369) {
                    UIGraphicsImageRenderer *renderer = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(369, 250)];
                    NSData *data = [renderer PNGDataWithActions:^(UIGraphicsImageRendererContext *context) {
                        [page.view.layer renderInContext:context.CGContext];
                    }];
                    [data writeToFile:[directory stringByAppendingPathComponent:[index.stringValue stringByAppendingString:@".png"]] atomically:YES];
                }
            }
        }
        [report writeToFile:[directory stringByAppendingPathComponent:@"results"] atomically:YES encoding:NSUTF8StringEncoding error:NULL];
    });
    return YES;
}
@end

int main(int argc, char **argv) {
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass(HeaderTestApp.class));
    }
}
