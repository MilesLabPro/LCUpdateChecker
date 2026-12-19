#pragma once
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

@interface LCUCSVGAnimation : NSObject
@property(nonatomic, readonly) NSString *rules;
@property(nonatomic, readonly) double duration;
- (instancetype)initWithCSS:(NSString *)css;
- (id)trackForStyle:(NSDictionary *)style;
- (NSDictionary *)attributesForTrack:(id)track time:(double)seconds;
@end

typedef double (^LCUCSVGEasing)(double);
typedef void (^LCUCSVGSample)(double, NSMutableDictionary *);

static NSString *LCUCAnimTrim(NSString *value) {
    return [value stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
}

static NSArray<NSString *> *LCUCAnimTokens(NSString *value, NSString *pattern) {
    NSMutableArray *tokens = [NSMutableArray array];
    NSRegularExpression *regex = [NSRegularExpression regularExpressionWithPattern:pattern options:0 error:nil];
    for (NSTextCheckingResult *match in [regex matchesInString:value options:0 range:NSMakeRange(0, value.length)]) {
        [tokens addObject:LCUCAnimTrim([value substringWithRange:match.range])];
    }
    return tokens;
}

static NSArray *LCUCAnimList(NSString *value) {
    return LCUCAnimTokens(value ?: @"", @"(?:[^,()]|\\([^()]*\\))+");
}

static double LCUCAnimBezier(double point1, double point2, double time) {
    double remaining = 1 - time;
    return time * (3 * remaining * (remaining * point1 + time * point2) + time * time);
}

static LCUCSVGEasing LCUCAnimEase(NSString *name) {
    if ([name isEqual:@"linear"]) return ^double(double time) { return time; };
    if ([name hasPrefix:@"step"]) {
        NSArray *parts = LCUCAnimTokens(name, @"[\\w-]+");
        double count = parts.count > 1 ? MAX(1, [parts[1] integerValue]) : 1;
        BOOL start = [parts.lastObject hasSuffix:@"start"] || [parts.lastObject isEqual:@"jump-both"];
        double jumps = count + [parts.lastObject isEqual:@"jump-both"] - [parts.lastObject isEqual:@"jump-none"];
        return ^double(double time) {
            return fmin(1, (floor(time * count) + start) / fmax(1, jumps));
        };
    }
    double firstX = .25, firstY = .1, secondX = .25, secondY = 1;
    if ([name hasPrefix:@"ease-"]) {
        firstX = [name isEqual:@"ease-out"] ? 0 : .42;
        firstY = 0;
        secondX = [name isEqual:@"ease-in"] ? 1 : .58;
    } else if ([name hasPrefix:@"cubic-bezier("]) {
        NSArray *args = LCUCAnimTokens([name substringFromIndex:13], @"[^,\\s)]+");
        if (args.count == 4) {
            firstX = [args[0] doubleValue];
            firstY = [args[1] doubleValue];
            secondX = [args[2] doubleValue];
            secondY = [args[3] doubleValue];
        }
    }
    return ^double(double time) {
        if (time <= 0 || time >= 1) return time;
        double low = 0, high = 1;
        for (int iteration = 0; iteration < 20; iteration++) {
            double mid = (low + high) / 2;
            if (LCUCAnimBezier(firstX, secondX, mid) < time) low = mid;
            else high = mid;
        }
        return LCUCAnimBezier(firstY, secondY, (low + high) / 2);
    };
}

static double LCUCAnimCoord(NSString *token, double offset, double extent) {
    if ([token isEqual:@"center"]) return offset + extent / 2;
    if ([token isEqual:@"right"] || [token isEqual:@"bottom"]) return offset + extent;
    return offset + token.doubleValue * ([token hasSuffix:@"%"] ? extent / 100 : 1);
}

static CGPoint LCUCAnimOrigin(NSDictionary *style) {
    if (!style[@"transform-origin"]) return CGPointZero;
    NSArray *tokens = LCUCAnimTokens(style[@"transform-origin"], @"\\S+");
    NSString *horizontal = tokens.firstObject, *vertical = tokens.count > 1 ? tokens[1] : @"center";
    if ([@[@"top", @"bottom"] containsObject:horizontal] || [@[@"left", @"right"] containsObject:vertical]) {
        NSString *swap = horizontal;
        horizontal = vertical;
        vertical = swap;
    }
    BOOL fillBox = [style[@"transform-box"] isEqual:@"fill-box"];
    double width = [style[@"width"] doubleValue], height = [style[@"height"] doubleValue];
    double radius = [style[@"r"] doubleValue];
    double radiusX = [style[@"rx"] doubleValue] ?: radius, radiusY = [style[@"ry"] doubleValue] ?: radius;
    double left = width ? [style[@"x"] doubleValue] : [style[@"cx"] doubleValue] - radiusX;
    double top = height ? [style[@"y"] doubleValue] : [style[@"cy"] doubleValue] - radiusY;
    return CGPointMake(LCUCAnimCoord(horizontal, fillBox ? left : 0, width ?: 2 * radiusX),
                       LCUCAnimCoord(vertical, fillBox ? top : 0, height ?: 2 * radiusY));
}

static NSArray *LCUCAnimTransform(NSString *value) {
    NSMutableArray *operations = [NSMutableArray array];
    for (NSString *function in LCUCAnimTokens(value, @"[a-zA-Z]+\\([^()]*\\)")) {
        NSUInteger start = [function rangeOfString:@"("].location;
        NSString *name = [function substringToIndex:start].lowercaseString;
        NSArray *args = LCUCAnimTokens([function substringFromIndex:start + 1], @"[^,\\s)]+");
        if (!args.count) continue;
        NSString *first = args[0];
        double primary = first.doubleValue, secondary = args.count > 1 ? [args[1] doubleValue] : 0;
        if ([name hasPrefix:@"translate"] || [name hasPrefix:@"scale"]) {
            BOOL scale = [name hasPrefix:@"scale"];
            double identity = scale ? 1 : 0;
            if ([name hasSuffix:@"y"]) {
                secondary = primary;
                primary = identity;
            } else if ([name hasSuffix:@"x"]) secondary = identity;
            else if (args.count == 1 && scale) secondary = primary;
            [operations addObject:@[scale ? @"scale" : @"translate", @(primary), @(secondary)]];
        } else if ([@[@"rotate", @"skewx", @"skewy"] containsObject:name]) {
            double angle = primary * ([first hasSuffix:@"rad"] ? 1 : [first hasSuffix:@"turn"] ? 2*M_PI : M_PI/180);
            if (args.count == 3) [operations addObject:@[@"translate", @(secondary), @([args[2] doubleValue])]];
            [operations addObject:@[name, @(angle), @0]];
            if (args.count == 3) [operations addObject:@[@"translate", @(-secondary), @(-[args[2] doubleValue])]];
        } else if ([name isEqual:@"matrix"] && args.count == 6) {
            [operations addObject:[@[name] arrayByAddingObjectsFromArray:args]];
        }
    }
    return operations;
}

static NSString *LCUCAnimMatrix(NSArray *from, NSArray *to, double fraction, CGPoint origin) {
    CGAffineTransform matrix = CGAffineTransformMakeTranslation(origin.x, origin.y);
    for (NSUInteger index = 0; index < MAX(from.count, to.count); index++) {
        NSArray *before = index < from.count ? from[index] : nil;
        NSArray *after = index < to.count ? to[index] : nil;
        if (before && after && ![before[0] isEqual:after[0]]) {
            if (fraction < .5) after = before;
            else before = after;
        }
        NSString *name = before[0] ?: after[0];
        BOOL scale = [name isEqual:@"scale"];
        BOOL affine = [name isEqual:@"matrix"];
        double values[6];
        for (NSUInteger component = 0; component < (affine ? 6 : 2); component++) {
            double neutral = scale || (affine && (component == 0 || component == 3));
            double begin = before ? [before[component + 1] doubleValue] : neutral;
            double end = after ? [after[component + 1] doubleValue] : neutral;
            values[component] = begin + (end - begin) * fraction;
        }
        if (scale) matrix = CGAffineTransformScale(matrix, values[0], values[1]);
        else if ([name isEqual:@"translate"]) matrix = CGAffineTransformTranslate(matrix, values[0], values[1]);
        else if ([name isEqual:@"rotate"]) matrix = CGAffineTransformRotate(matrix, values[0]);
        else {
            CGAffineTransform operation = affine ? CGAffineTransformMake(values[0], values[1], values[2], values[3], values[4], values[5])
                : CGAffineTransformMake(1, [name isEqual:@"skewy"] ? tan(values[0]) : 0,
                                        [name isEqual:@"skewx"] ? tan(values[0]) : 0, 1, 0, 0);
            matrix = CGAffineTransformConcat(operation, matrix);
        }
    }
    matrix = CGAffineTransformTranslate(matrix, -origin.x, -origin.y);
    if (!isfinite(matrix.a + matrix.b + matrix.c + matrix.d + matrix.tx + matrix.ty)) return nil;
    return [NSString stringWithFormat:@"matrix(%.9g %.9g %.9g %.9g %.9g %.9g)",
            matrix.a, matrix.b, matrix.c, matrix.d, matrix.tx, matrix.ty];
}

static NSString *LCUCSVGStaticTransform(NSString *transform, NSString *origin) {
    NSArray *operations = LCUCAnimTransform(transform);
    CGPoint pivot = origin.length ? LCUCAnimOrigin(@{@"transform-origin":origin}) : CGPointZero;
    return LCUCAnimMatrix(operations, operations, 0, pivot);
}

static NSArray *LCUCAnimColor(NSString *color) {
    if ([color hasPrefix:@"rgb("]) {
        NSArray *channels = LCUCAnimTokens([color substringFromIndex:4], @"[^,\\s)]+");
        if (channels.count == 3) return channels;
    }
    if (![color hasPrefix:@"#"] || (color.length != 4 && color.length != 7)) return nil;
    unsigned int rgb;
    NSScanner *scanner = [NSScanner scannerWithString:[color substringFromIndex:1]];
    if (![scanner scanHexInt:&rgb] || !scanner.isAtEnd) return nil;
    if (color.length == 4) return @[@((rgb >> 8)*17), @(((rgb >> 4)&15)*17), @((rgb&15)*17)];
    return @[@(rgb >> 16), @((rgb >> 8)&255), @(rgb&255)];
}

static id LCUCAnimValue(NSString *property, NSString *value) {
    if ([property isEqual:@"transform"]) return LCUCAnimTransform(value);
    if ([property isEqual:@"fill"] || [property isEqual:@"stroke"]) return LCUCAnimColor(value) ?: value;
    if ([property isEqual:@"visibility"]) return value;
    return @(value.doubleValue / ([value hasSuffix:@"%"] ? 100 : 1));
}

static NSString *LCUCAnimBlend(NSString *property, id from, id to, double fraction, CGPoint origin) {
    if ([property isEqual:@"transform"]) return LCUCAnimMatrix(from, to, fraction, origin);
    if ([property isEqual:@"visibility"] && fraction > 0 && fraction < 1 &&
        ([from isEqual:@"visible"] || [to isEqual:@"visible"])) return @"visible";
    if ([from isKindOfClass:NSNumber.class]) {
        double value = [from doubleValue] + ([to doubleValue] - [from doubleValue]) * fraction;
        if ([property hasSuffix:@"opacity"]) value = fmin(1, fmax(0, value));
        return isfinite(value) ? [NSString stringWithFormat:@"%.9g", value] : nil;
    }
    if ([from isKindOfClass:NSString.class] || [to isKindOfClass:NSString.class]) {
        id chosen = fraction < .5 ? from : to;
        if ([chosen isKindOfClass:NSString.class]) return chosen;
        from = to = chosen;
    }
    unsigned rgb = 0;
    for (NSUInteger channel = 0; channel < 3; channel++) {
        double start = [from[channel] doubleValue], end = [to[channel] doubleValue];
        rgb = (rgb << 8) | (unsigned)round(fmin(255, fmax(0, start + (end - start) * fraction)));
    }
    return [NSString stringWithFormat:@"#%06X", rgb];
}

static NSDictionary *LCUCAnimFrames(NSString *body) {
    NSDictionary *defaults = @{@"transform":@"none", @"opacity":@"1", @"fill":@"#000", @"stroke":@"none",
                               @"fill-opacity":@"1", @"stroke-opacity":@"1", @"stroke-dashoffset":@"0",
                               @"stroke-width":@"1", @"visibility":@"visible"};
    NSMutableDictionary *properties = [NSMutableDictionary dictionary], *easings = [NSMutableDictionary dictionary];
    for (NSString *frame in LCUCAnimTokens(body, @"[^{}]+\\{[^{}]*\\}")) {
        NSArray *parts = [[frame substringToIndex:frame.length - 1] componentsSeparatedByString:@"{"];
        NSMutableArray *offsets = [NSMutableArray array];
        for (NSString *label in LCUCAnimList(parts[0])) {
            double offset = [label isEqual:@"to"] ? 1 : [label isEqual:@"from"] ? 0 :
                [label hasSuffix:@"%"] ? label.doubleValue / 100 : -1;
            if (offset >= 0 && offset <= 1) [offsets addObject:@(offset)];
        }
        for (NSString *declaration in [parts[1] componentsSeparatedByString:@";"]) {
            NSArray *pair = [declaration componentsSeparatedByString:@":"];
            if (pair.count != 2) continue;
            NSString *key = LCUCAnimTrim(pair[0]).lowercaseString, *value = LCUCAnimTrim(pair[1]);
            if (!value.length) continue;
            if ([key isEqual:@"animation-timing-function"]) {
                LCUCSVGEasing easing = LCUCAnimEase(value);
                for (NSNumber *offset in offsets) easings[offset] = easing;
            } else if (defaults[key]) {
                if (!properties[key]) properties[key] = [NSMutableDictionary dictionary];
                id parsed = LCUCAnimValue(key, value);
                for (NSNumber *offset in offsets) properties[key][offset] = parsed;
            }
        }
    }
    NSMutableDictionary *channels = [NSMutableDictionary dictionary];
    for (NSString *key in properties) {
        NSDictionary *values = properties[key];
        NSArray *offsets = [[values allKeys] sortedArrayUsingSelector:@selector(compare:)];
        channels[key] = ^(NSDictionary *style, LCUCSVGEasing easing, CGPoint origin) {
            id base = LCUCAnimValue(key, [style[key] description] ?: defaults[key]);
            return ^NSString *(double progress) {
                NSUInteger next = [offsets indexOfObject:@(progress) inSortedRange:NSMakeRange(0, offsets.count)
                    options:NSBinarySearchingInsertionIndex usingComparator:^NSComparisonResult(NSNumber *left, NSNumber *right) {
                        return [left compare:right];
                    }];
                if (next < offsets.count && [offsets[next] doubleValue] == progress && progress < 1) next++;
                NSNumber *lower = next ? offsets[next - 1] : @0;
                NSNumber *upper = next < offsets.count ? offsets[next] : @1;
                double span = upper.doubleValue - lower.doubleValue;
                LCUCSVGEasing curve = (LCUCSVGEasing)easings[lower] ?: easing;
                double fraction = span ? curve((progress - lower.doubleValue) / span) : 1;
                return LCUCAnimBlend(key, values[lower] ?: base, values[upper] ?: base, fraction, origin);
            };
        };
    }
    return channels;
}

static double LCUCAnimSeconds(NSString *token, NSDictionary *style) {
    if ([token hasPrefix:@"var("] && [token hasSuffix:@")"]) {
        NSArray *parts = [[token substringWithRange:NSMakeRange(4, token.length - 5)] componentsSeparatedByString:@","];
        token = style[LCUCAnimTrim(parts[0])] ?: (parts.count > 1 ? LCUCAnimTrim(parts[1]) : nil);
    }
    return token.doubleValue / ([token hasSuffix:@"ms"] ? 1000 : 1);
}

static NSDictionary *LCUCAnimOptions(NSString *shorthand) {
    NSMutableDictionary *options = [NSMutableDictionary dictionary];
    for (NSString *token in LCUCAnimTokens(shorthand, @"[\\w.-]+(?:\\([^()]*\\))?")) {
        NSScanner *scanner = [NSScanner scannerWithString:token];
        if ([scanner scanDouble:NULL] && [token hasSuffix:@"s"]) options[options[@"duration"] ? @"delay" : @"duration"] = token;
        else if (scanner.isAtEnd || [token isEqual:@"infinite"]) options[@"iteration-count"] = token;
        else if ([@[@"reverse", @"alternate", @"alternate-reverse", @"normal"] containsObject:token]) options[@"direction"] = token;
        else if ([@[@"both", @"backwards", @"forwards", @"none"] containsObject:token]) options[@"fill-mode"] = token;
        else if ([@[@"paused", @"running"] containsObject:token]) options[@"play-state"] = token;
        else if ([@[@"linear", @"ease", @"ease-in", @"ease-out", @"ease-in-out", @"step-start", @"step-end"] containsObject:token]
                 || [token hasPrefix:@"steps("] || [token hasPrefix:@"cubic-bezier("]) options[@"timing-function"] = token;
        else options[@"name"] = token;
    }
    return options;
}

typedef NSString *(^LCUCAnimChannel)(double);
typedef LCUCAnimChannel (^LCUCAnimBind)(NSDictionary *, LCUCSVGEasing, CGPoint);

static LCUCSVGSample LCUCAnimSampler(NSDictionary *frames, NSDictionary *options, NSDictionary *style, double *longest) {
    double duration = LCUCAnimSeconds(options[@"duration"], style), delay = LCUCAnimSeconds(options[@"delay"], style);
    NSString *iterations = options[@"iteration-count"] ?: @"1";
    double count = [iterations isEqual:@"infinite"] ? INFINITY : iterations.doubleValue;
    if (!isfinite(duration) || !isfinite(delay) || duration < 0 || count < 0) return nil;
    double cycle = duration + fmax(0, delay);
    if (!isfinite(cycle)) return nil;
    *longest = fmax(*longest, cycle);
    BOOL backwards = [options[@"fill-mode"] isEqual:@"both"] || [options[@"fill-mode"] isEqual:@"backwards"];
    BOOL forwards = [options[@"fill-mode"] isEqual:@"both"] || [options[@"fill-mode"] isEqual:@"forwards"];
    BOOL alternate = [options[@"direction"] hasPrefix:@"alternate"], reverse = [options[@"direction"] hasSuffix:@"reverse"];
    BOOL paused = [options[@"play-state"] isEqual:@"paused"];
    LCUCSVGEasing easing = LCUCAnimEase(options[@"timing-function"]);
    CGPoint origin = LCUCAnimOrigin(style);
    NSMutableDictionary *channels = [NSMutableDictionary dictionary];
    for (NSString *property in frames) {
        LCUCAnimBind bind = frames[property];
        channels[property] = bind(style, easing, origin);
    }
    return ^(double time, NSMutableDictionary *result) {
        double elapsed = (paused ? 0 : time) - delay;
        double cycles = duration > 0 ? elapsed / duration : 0;
        BOOL finished = elapsed >= 0 && (!duration || cycles >= count);
        if ((elapsed < 0 && !backwards) || (finished && !forwards)) return;
        if (elapsed < 0) cycles = 0;
        if (finished) cycles = isfinite(count) ? count : 1;
        if (!isfinite(cycles)) return;
        double iteration = finished && cycles > 0 ? ceil(cycles) - 1 : floor(cycles);
        double progress = cycles - iteration;
        if (reverse != (alternate && fmod(iteration, 2) == 1)) progress = 1 - progress;
        for (NSString *property in channels) {
            LCUCAnimChannel sample = channels[property];
            NSString *value = sample(progress);
            if (value) result[property] = value;
        }
    };
}

@implementation LCUCSVGAnimation {
    NSDictionary *_frames;
}

- (instancetype)initWithCSS:(NSString *)css {
    if (!(self = [super init])) return nil;
    NSRegularExpression *comments = [NSRegularExpression regularExpressionWithPattern:@"/\\*.*?\\*/"
        options:NSRegularExpressionDotMatchesLineSeparators error:nil];
    NSMutableString *rules = [NSMutableString stringWithString:css ?: @""];
    [comments replaceMatchesInString:rules options:0 range:NSMakeRange(0, rules.length) withTemplate:@""];
    NSRegularExpression *keyframes = [NSRegularExpression regularExpressionWithPattern:
        @"@(?:-webkit-)?keyframes\\s+([\\w-]+)\\s*\\{((?:[^{}]|\\{[^{}]*\\})*)\\}" options:0 error:nil];
    NSMutableDictionary *frames = [NSMutableDictionary dictionary];
    for (NSTextCheckingResult *match in [keyframes matchesInString:rules options:0 range:NSMakeRange(0, rules.length)]) {
        frames[[rules substringWithRange:[match rangeAtIndex:1]]] = LCUCAnimFrames([rules substringWithRange:[match rangeAtIndex:2]]);
    }
    [keyframes replaceMatchesInString:rules options:0 range:NSMakeRange(0, rules.length) withTemplate:@""];
    _frames = frames;
    _rules = rules.copy;
    return self;
}

- (id)trackForStyle:(NSDictionary *)style {
    if (!style[@"animation"] && !style[@"animation-name"]) return nil;
    NSString *(^resolveDelay)(NSString *) = ^NSString *(NSString *value) {
        if (![value containsString:@"var("]) return value;
        NSRegularExpression *variable = [NSRegularExpression regularExpressionWithPattern:
            @"var\\(\\s*--delay\\s*(?:,\\s*([^()]+))?\\)" options:0 error:NULL];
        NSString *replacement = style[@"--delay"] ? [NSRegularExpression escapedTemplateForString:style[@"--delay"]] : @"$1";
        return [variable stringByReplacingMatchesInString:value options:0 range:NSMakeRange(0, value.length) withTemplate:replacement];
    };
    NSArray *shorthands = LCUCAnimList(resolveDelay(style[@"animation"]));
    NSMutableDictionary *overrides = [NSMutableDictionary dictionary];
    for (NSString *key in style) {
        if (![key hasPrefix:@"animation-"]) continue;
        NSArray *items = LCUCAnimList(resolveDelay(style[key]));
        if (items.count) overrides[[key substringFromIndex:10]] = items;
    }
    NSUInteger count = [overrides[@"name"] count] ?: shorthands.count;
    NSMutableArray *track = [NSMutableArray array];
    for (NSUInteger index = 0; index < count; index++) {
        NSString *shorthand = shorthands.count ? shorthands[index % shorthands.count] : @"";
        NSMutableDictionary *options = [LCUCAnimOptions(shorthand) mutableCopy];
        for (NSString *key in overrides) {
            NSArray *items = overrides[key];
            options[key] = items[index % items.count];
        }
        NSDictionary *frames = _frames[options[@"name"] ?: @""];
        if (!frames.count) continue;
        LCUCSVGSample sample = LCUCAnimSampler(frames, options, style, &_duration);
        if (sample) [track addObject:sample];
    }
    return track.count ? track.copy : nil;
}

- (NSDictionary *)attributesForTrack:(id)track time:(double)seconds {
    NSMutableDictionary *attributes = [NSMutableDictionary dictionary];
    if (isfinite(seconds)) {
        for (LCUCSVGSample sample in track) sample(seconds, attributes);
    }
    return attributes;
}
@end
