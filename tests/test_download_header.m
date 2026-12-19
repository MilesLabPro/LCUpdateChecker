#import <UIKit/UIKit.h>

@interface HeaderTestPage : LCUCThemeDownloadVC
@end
@implementation HeaderTestPage
- (void)_loadCatalog {}
- (void)_loadCurrent {}
- (void)_refreshDownloadedKeys {}
@end

static void CheckDownloadedGroups(NSMutableString *report) {
    LCUCThemeSettingsVC *settings = [LCUCThemeSettingsVC new];
    NSData *json = [NSData dataWithContentsOfFile:@"tests/fixtures/whale-chan/theme.json"];
    LCUCThemeSnapshot *whale = [LCUCThemeSnapshot localSnapshotWithData:json folderName:@"whale-chan"];
    NSDictionary *entry = @{@"snapshot":whale, @"folder":@"pets/whale-chan"};
    [settings setValue:@[entry, @{@"codex":@YES}, @{@"anim":@YES, @"project":@0},
                         @{@"anim":@YES, @"project":@1}, @{@"custom":@YES}] forKey:@"entries"];
    [settings setValue:[NSMutableSet setWithObject:@(LCUCPetClawd)] forKey:@"expandedKinds"];
    NSArray *rows = [settings _downloadedRows];
    BOOL grouped = rows.count == 6 && [rows[2][@"entry"] isEqual:entry] &&
        [settings _entriesOfKind:LCUCPetClawd].count == 1 && [settings _entriesOfKind:LCUCPetCodex].count == 1;
    [report appendFormat:@"%@ downloaded groups\n", grouped ? @"PASS" : @"FAIL"];
    NSString *suite = NSUUID.UUID.UUIDString;
    NSUserDefaults *defaults = [[NSUserDefaults alloc] initWithSuiteName:suite];
    LCUCSaveThemeSelection(defaults, whale, entry[@"folder"]);
    BOOL selected = [defaults integerForKey:@"LCUC.floatStyle"] == 8 &&
        [[defaults stringForKey:kLCUCStyle8Mode] isEqual:@"theme"] &&
        [[defaults stringForKey:kLCUCSelectedThemeId] isEqual:@"whale-chan"] &&
        [[defaults stringForKey:kLCUCThemeFolder] isEqual:entry[@"folder"]];
    [report appendFormat:@"%@ theme selection\n", selected ? @"PASS" : @"FAIL"];
    [defaults removePersistentDomainForName:suite];
}

static void CheckClawdCatalog(HeaderTestPage *page, NSMutableString *report) {
    NSString *themeId = @"clawd-demo";
    NSString *base = [NSString stringWithFormat:@"https://github.com/rullerzhou-afk/clawd-themes/releases/download/%@-v1.0.0/%@-1.0.0", themeId, themeId];
    NSDictionary *raw = @{@"schemaVersion":@1, @"themes":@[@{
        @"id":themeId, @"version":@"1.0.0", @"name":@{@"en":@"Clawd Demo"},
        @"license":@{@"spdx":@"LicenseRef-Test"},
        @"archive":@{@"url":[base stringByAppendingString:@".clawd-theme.zip"], @"bytes":@1234,
            @"sha256":[@"ab" stringByPaddingToLength:64 withString:@"ab" startingAtIndex:0]},
        @"preview":@{@"url":[base stringByAppendingString:@".preview.webp"]}
    }]};
    NSArray *catalog = LCUCParseThemeCatalog([NSJSONSerialization dataWithJSONObject:raw options:0 error:NULL]);
    UISegmentedControl *tabs = [page valueForKey:@"source"];
    [page setValue:catalog forKey:@"clawd"];
    tabs.selectedSegmentIndex = 3;
    [page _sourceChanged];
    BOOL mapped = catalog.count == 1 && [[[page _items] firstObject][@"id"] isEqual:themeId] &&
        [[[page _items] firstObject][@"bytes"] isEqual:@1234] &&
        [kLCUCThemeCatalogURL containsString:@"catalog-v1.json"];
    [report appendFormat:@"%@ Clawd catalog mapping\n", mapped ? @"PASS" : @"FAIL"];
}

int main(int argc, char **argv) {
    @autoreleasepool {
        NSString *directory = argc > 1 ? @(argv[1]) : NSTemporaryDirectory();
        UIViewController *host = [UIViewController new];
        host.view = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 390, 680)];
        HeaderTestPage *page = [HeaderTestPage new];
        [host addChildViewController:page];
        [host.view addSubview:page.view];
        [page didMoveToParentViewController:host];
        NSMutableString *report = [NSMutableString string];
        CheckDownloadedGroups(report);
        UISegmentedControl *tabs = [page valueForKey:@"source"];
        UISearchBar *search = [page valueForKey:@"search"];
        UIView *content = [page valueForKey:@"grid"];
        for (NSNumber *width in @[@390, @320, @369, @600]) {
            page.view.frame = CGRectMake(0, 0, width.doubleValue, 680);
            [page.view layoutIfNeeded];
            for (NSNumber *index in @[@0, @1, @2, @3, @0]) {
                tabs.selectedSegmentIndex = index.integerValue;
                [page _sourceChanged];
                [page.view setNeedsUpdateConstraints];
                [page.view updateConstraintsIfNeeded];
                [page.view setNeedsLayout];
                [page.view layoutIfNeeded];
                CGRect tabRect = [tabs convertRect:tabs.bounds toView:page.view];
                CGRect searchRect = [search convertRect:search.bounds toView:page.view];
                CGRect contentRect = [content convertRect:content.bounds toView:page.view];
                BOOL codex = index.integerValue == 0;
                BOOL valid = tabs && search && content && CGRectGetMinX(tabRect) >= 15.9 &&
                    CGRectGetMaxX(tabRect) <= width.doubleValue - 15.9 && tabRect.size.width > 200 &&
                    tabRect.size.height >= 30 && tabRect.size.height <= 44 && search.hidden != codex &&
                    fabs(CGRectGetMinY(contentRect) - CGRectGetMaxY(codex ? searchRect : tabRect) - 4) <= 1 &&
                    (!codex || (searchRect.size.height >= 44 && CGRectGetMinY(searchRect) >= CGRectGetMaxY(tabRect) &&
                                CGRectGetMinX(searchRect) >= 0 && CGRectGetMaxX(searchRect) <= width.doubleValue)) &&
                    tabs.numberOfSegments == 4;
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
        CheckClawdCatalog(page, report);
        tabs.selectedSegmentIndex = 0;
        [page _sourceChanged];
        search.text = @"  cat & dog  ";
        [page searchBarSearchButtonClicked:search];
        BOOL filtered = [[page valueForKey:@"query"] isEqual:@"cat & dog"] && [[page valueForKey:@"page"] integerValue] == 0;
        [report appendFormat:@"%@ search\n", filtered ? @"PASS" : @"FAIL"];
        search.text = @"";
        [page searchBar:search textDidChange:@""];
        [report appendFormat:@"%@ clear\n", [[page valueForKey:@"query"] isEqual:@""] ? @"PASS" : @"FAIL"];
        fprintf(stderr, "%s", report.UTF8String);
        return [report containsString:@"FAIL"];
    }
}
