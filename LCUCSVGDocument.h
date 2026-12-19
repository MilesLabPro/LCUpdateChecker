#pragma once
#import <ImageIO/ImageIO.h>
#import "LCUCSVGAnimation.h"
#import <dlfcn.h>

static BOOL LCUCSVGExternalURL(NSString *value) {
    return [value localizedCaseInsensitiveContainsString:@"url("] &&
        [value rangeOfString:@"url\\((?!\\s*['\"]?#)" options:NSRegularExpressionSearch | NSCaseInsensitiveSearch].location != NSNotFound;
}

static NSString *LCUCSVGEscape(NSString *value) {
    NSString *escaped = [value stringByReplacingOccurrencesOfString:@"&" withString:@"&amp;"];
    escaped = [escaped stringByReplacingOccurrencesOfString:@"<" withString:@"&lt;"];
    return [escaped stringByReplacingOccurrencesOfString:@"\"" withString:@"&quot;"];
}

static NSDictionary *LCUCSVGDeclarations(NSString *body) {
    NSMutableDictionary *result = [NSMutableDictionary dictionary];
    NSCharacterSet *space = NSCharacterSet.whitespaceAndNewlineCharacterSet;
    for (NSString *part in [body componentsSeparatedByString:@";"]) {
        NSRange colon = [part rangeOfString:@":"];
        if (colon.location == NSNotFound) continue;
        NSString *key = [[part substringToIndex:colon.location] stringByTrimmingCharactersInSet:space];
        NSString *value = [[part substringFromIndex:NSMaxRange(colon)] stringByTrimmingCharactersInSet:space];
        if (key.length && value.length) result[key] = value;
    }
    return result;
}

static NSArray *LCUCSVGStyleRules(NSString *css) {
    NSMutableArray *rules = [NSMutableArray array];
    NSRegularExpression *blocks = [NSRegularExpression regularExpressionWithPattern:@"([^{}]+)\\{([^{}]*)\\}" options:0 error:NULL];
    NSRegularExpression *tokens = [NSRegularExpression regularExpressionWithPattern:
        @"([.#]?[\\w-]+|\\*|\\[([\\w:-]+)(?:\\s*=\\s*['\"]?([^'\"\\]]+)['\"]?)?\\])" options:0 error:NULL];
    for (NSTextCheckingResult *block in [blocks matchesInString:css options:0 range:NSMakeRange(0, css.length)]) {
        NSDictionary *style = LCUCSVGDeclarations([css substringWithRange:[block rangeAtIndex:2]]);
        NSString *selectors = [css substringWithRange:[block rangeAtIndex:1]];
        for (NSString *selector in [selectors componentsSeparatedByString:@","]) {
            NSMutableArray *chain = [NSMutableArray array];
            NSUInteger rank = 0, end = 0;
            NSCharacterSet *space = NSCharacterSet.whitespaceAndNewlineCharacterSet;
            for (NSTextCheckingResult *token in [tokens matchesInString:selector options:0 range:NSMakeRange(0, selector.length)]) {
                NSRange gap = NSMakeRange(end, token.range.location - end);
                if ([[selector substringWithRange:gap] stringByTrimmingCharactersInSet:space].length) break;
                if (!chain.count || gap.length) [chain addObject:[NSMutableArray array]];
                end = NSMaxRange(token.range);
                NSString *word = [selector substringWithRange:token.range];
                if ([word isEqual:@"*"]) continue;
                NSString *key = @"", *value = word;
                if ([word hasPrefix:@"["]) {
                    key = [selector substringWithRange:[token rangeAtIndex:2]];
                    value = [token rangeAtIndex:3].location == NSNotFound ? nil : [selector substringWithRange:[token rangeAtIndex:3]];
                    rank += 256;
                } else if ([word hasPrefix:@"#"] || [word hasPrefix:@"."]) {
                    key = [word hasPrefix:@"#"] ? @"id" : @"class";
                    value = [word substringFromIndex:1];
                    rank += [key isEqual:@"id"] ? 65536 : 256;
                } else rank++;
                [chain.lastObject addObject:@[key, value ?: NSNull.null]];
            }
            if (!chain.count || [[selector substringFromIndex:end] stringByTrimmingCharactersInSet:space].length) continue;
            [rules addObject:@{@"chain":chain, @"style":style, @"rank":@(rank)}];
        }
    }
    return [rules sortedArrayWithOptions:NSSortStable usingComparator:^NSComparisonResult(NSDictionary *left, NSDictionary *right) {
        return [left[@"rank"] compare:right[@"rank"]];
    }];
}

static BOOL LCUCSVGMatches(NSArray *chain, NSArray *stack) {
    NSInteger index = stack.count - 1;
    for (NSArray *compound in chain.reverseObjectEnumerator) {
        BOOL match = NO;
        while (index >= 0) {
            NSDictionary *node = stack[index--];
            match = YES;
            for (NSArray *test in compound) {
                NSString *actual = node[test[0]];
                if (test[1] == NSNull.null) match = actual != nil;
                else if ([test[0] isEqual:@"class"])
                    match = [[actual componentsSeparatedByCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet] containsObject:test[1]];
                else match = [actual isEqual:test[1]];
                if (!match) break;
            }
            if (match || compound == chain.lastObject) break;
        }
        if (!match) return NO;
    }
    return YES;
}

static void LCUCSVGAppendAttributes(NSMutableString *xml, NSDictionary *attributes) {
    for (NSString *key in attributes)
        [xml appendFormat:@" %@=\"%@\"", key, LCUCSVGEscape(attributes[key])];
}

@interface LCUCSVGDocument : NSObject <NSXMLParserDelegate>
@property (readonly) double duration;
@property (readonly) NSUInteger frameCount;
- (instancetype)initWithData:(NSData *)data;
- (CGImageRef)copyImageAtTime:(double)seconds pixels:(size_t)pixels;
@end

@implementation LCUCSVGDocument {
    NSMutableArray *_events;
    NSMutableString *_css;
    NSUInteger _depth;
    BOOL _inStyle, _hasShape;
    LCUCSVGAnimation *_animation;
    NSMutableArray *_parts;
}

- (instancetype)initWithData:(NSData *)data {
    if (!(self = [super init]) || !data.length || data.length > 2 * 1024 * 1024) return nil;
    NSString *source = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
    if (!source || [source containsString:@"<!DOCTYPE"] || [source containsString:@"<!ENTITY"]) return nil;
    NSXMLParser *parser = [[NSXMLParser alloc] initWithData:data];
    parser.delegate = self;
    parser.shouldResolveExternalEntities = NO;
    _events = [NSMutableArray array];
    _css = [NSMutableString string];
    if (![parser parse] || parser.parserError || !_hasShape || _depth || _css.length > 131072 || LCUCSVGExternalURL(_css)) return nil;
    _animation = [[LCUCSVGAnimation alloc] initWithCSS:_css];
    NSArray *rules = LCUCSVGStyleRules(_animation.rules);
    if (rules.count * _events.count > 2000000) return nil;
    _parts = [NSMutableArray array];
    NSMutableArray *stack = [NSMutableArray array];
    NSMutableString *xml = [NSMutableString string];
    for (id event in _events) {
        if ([event isKindOfClass:NSString.class]) {
            if ([event hasPrefix:@"</"]) [stack removeLastObject];
            [xml appendString:event];
            continue;
        }
        [stack addObject:event];
        NSMutableDictionary *attributes = [event mutableCopy];
        NSMutableDictionary *style = [NSMutableDictionary dictionary];
        for (NSDictionary *rule in rules)
            if (LCUCSVGMatches(rule[@"chain"], stack)) [style addEntriesFromDictionary:rule[@"style"]];
        [style addEntriesFromDictionary:LCUCSVGDeclarations(attributes[@"style"])];
        [attributes removeObjectsForKeys:@[@"", @"style", @"transform-origin", @"transform-box"]];
        for (NSString *key in @[@"opacity", @"fill", @"stroke", @"stroke-width", @"fill-opacity", @"stroke-opacity",
                                @"display", @"visibility", @"stroke-linecap", @"stroke-linejoin", @"color", @"clip-path"])
            if (style[key]) attributes[key] = style[key];
        if (style[@"transform"]) attributes[@"transform"] = LCUCSVGStaticTransform(style[@"transform"], style[@"transform-origin"]);
        NSMutableDictionary *merged = [event mutableCopy];
        [merged addEntriesFromDictionary:style];
        id track = [_animation trackForStyle:merged];
        [xml appendFormat:@"<%@", event[@""]];
        if (track) {
            [_parts addObject:xml];
            [_parts addObject:@[track, attributes]];
            xml = [NSMutableString string];
        } else LCUCSVGAppendAttributes(xml, attributes);
        [xml appendString:@">"];
    }
    [_parts addObject:xml];
    _duration = MIN(120.0, _animation.duration);
    _frameCount = _duration > 0 ? MAX(2, ceil(_duration * 24)) : 1;
    _events = nil;
    _css = nil;
    return self;
}

- (void)parser:(NSXMLParser *)parser didStartElement:(NSString *)name namespaceURI:(NSString *)uri qualifiedName:(NSString *)qualified attributes:(NSDictionary *)attributes {
    if ((!_depth && ![name isEqual:@"svg"]) || ++_depth > 64 || _events.count > 20000 || _inStyle ||
        [name isEqual:@"script"] || [name isEqual:@"foreignObject"]) {
        [parser abortParsing];
        return;
    }
    if ([name isEqual:@"style"]) { _inStyle = YES; return; }
    if ([@[@"path", @"circle", @"rect", @"ellipse", @"polygon", @"polyline", @"line", @"text", @"image"] containsObject:name]) _hasShape = YES;
    for (NSString *key in attributes) {
        NSString *value = attributes[key];
        if (([key hasSuffix:@"href"] && ![value hasPrefix:@"#"] && ![value hasPrefix:@"data:image/png;base64,"]) ||
            LCUCSVGExternalURL(value) || [key.lowercaseString hasPrefix:@"on"] || [key isEqual:@"xml:base"]) {
            [parser abortParsing];
            return;
        }
    }
    NSMutableDictionary *node = [attributes mutableCopy];
    node[@""] = name;
    [_events addObject:node];
}

- (void)parser:(NSXMLParser *)parser foundCharacters:(NSString *)string {
    if (_inStyle) [_css appendString:string];
    else if ([string stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet].length)
        [_events addObject:LCUCSVGEscape(string)];
}

- (void)parser:(NSXMLParser *)parser foundCDATA:(NSData *)data {
    NSString *string = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
    if (string) [self parser:parser foundCharacters:string];
}

- (void)parser:(NSXMLParser *)parser didEndElement:(NSString *)name namespaceURI:(NSString *)uri qualifiedName:(NSString *)qualified {
    _depth--;
    if (_inStyle) { _inStyle = NO; [_css appendString:@"\n"]; }
    else [_events addObject:[NSString stringWithFormat:@"</%@>", name]];
}

- (NSData *)dataAtTime:(double)seconds {
    NSMutableString *xml = [NSMutableString string];
    for (id part in _parts) {
        if ([part isKindOfClass:NSString.class]) [xml appendString:part];
        else {
            NSMutableDictionary *attributes = [part[1] mutableCopy];
            [attributes addEntriesFromDictionary:[_animation attributesForTrack:part[0] time:seconds]];
            LCUCSVGAppendAttributes(xml, attributes);
        }
    }
    return [xml dataUsingEncoding:NSUTF8StringEncoding];
}

- (CGImageRef)copyImageAtTime:(double)seconds pixels:(size_t)pixels {
    static void *(*createDocument)(CFDataRef, CFDictionaryRef);
    static CGSize (*canvasSize)(void *);
    static void (*drawDocument)(CGContextRef, void *);
    static void (*releaseDocument)(void *);
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        void *framework = dlopen("/System/Library/PrivateFrameworks/CoreSVG.framework/CoreSVG", RTLD_LAZY | RTLD_LOCAL);
        if (!framework) return;
        createDocument = dlsym(framework, "CGSVGDocumentCreateFromData");
        canvasSize = dlsym(framework, "CGSVGDocumentGetCanvasSize");
        drawDocument = dlsym(framework, "CGContextDrawSVGDocument");
        releaseDocument = dlsym(framework, "CGSVGDocumentRelease");
    });
    NSData *data = [self dataAtTime:seconds];
    pixels = MAX(1, MIN(720, pixels));
    if (!createDocument || !canvasSize || !drawDocument || !releaseDocument) {
        CGImageSourceRef source = CGImageSourceCreateWithData((__bridge CFDataRef)data, NULL);
        if (!source) return NULL;
        NSDictionary *options = @{(id)kCGImageSourceCreateThumbnailFromImageAlways:@YES, (id)kCGImageSourceThumbnailMaxPixelSize:@(pixels)};
        CGImageRef image = CGImageSourceCreateThumbnailAtIndex(source, 0, (__bridge CFDictionaryRef)options);
        CFRelease(source);
        return image;
    }
    void *document = createDocument((__bridge CFDataRef)data, NULL);
    if (!document) return NULL;
    CGSize size = canvasSize(document);
    CGImageRef image = NULL;
    if (isfinite(size.width) && isfinite(size.height) && size.width > 0 && size.height > 0) {
        double scale = pixels / MAX(size.width, size.height);
        size_t width = MAX(1, lround(size.width * scale)), height = MAX(1, lround(size.height * scale));
        CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
        CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, 0, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
        CGColorSpaceRelease(space);
        if (context) {
            CGContextScaleCTM(context, width / size.width, height / size.height);
            drawDocument(context, document);
            image = CGBitmapContextCreateImage(context);
            CGContextRelease(context);
        }
    }
    releaseDocument(document);
    return image;
}
@end
