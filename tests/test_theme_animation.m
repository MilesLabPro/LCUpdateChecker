#import "LCUCSVGAnimation.h"

static int passed, failed;
#define CHECK(condition) do { if (condition) passed++; else { \
    fprintf(stderr, "[FAIL] line %d: %s\n", __LINE__, #condition); failed++; \
} } while (0)
#define NEAR(value, expected) CHECK(fabs((value) - (expected)) < 0.00001)

static CGPoint Apply(NSDictionary *attributes, CGPoint point) {
    double scaleX, shearY, shearX, scaleY, moveX, moveY;
    const char *matrix = [attributes[@"transform"] UTF8String];
    if (!matrix || sscanf(matrix, "matrix(%lf %lf %lf %lf %lf %lf)",
        &scaleX, &shearY, &shearX, &scaleY, &moveX, &moveY) != 6) return CGPointMake(NAN, NAN);
    return CGPointApplyAffineTransform(point, CGAffineTransformMake(scaleX, shearY, shearX, scaleY, moveX, moveY));
}

int main(void) {
    @autoreleasepool {
        LCUCSVGAnimation *animation = [[LCUCSVGAnimation alloc] initWithCSS:
            @"/* hidden\n comment */.pet { animation: bob 2s; }"
            @"@keyframes bob { 0%,100% { transform:none;opacity:0 }"
            @"25% { opacity:1 } 50% { transform:translate(4px,-2px) rotate(180deg) scale(3,1); } }"
            @"@keyframes glow { from {fill:#000} to {fill:#ff8040} }"
            @"@keyframes blink { from{opacity:0} to{opacity:1} }"
            @"@keyframes pulse {50% {opacity:0}}"
            @"@keyframes kick {from{transform:scaleX(1);animation-timing-function:step-end}"
            @"50%{transform:scaleX(2)}to{transform:scaleY(3)}}"
            @"#face {fill:red}"];
        CHECK([animation.rules isEqual:@".pet { animation: bob 2s; }#face {fill:red}"]);
        CHECK(![animation trackForStyle:@{@"opacity":@"1"}]);
        CHECK(![animation trackForStyle:@{@"animation":@"missing 3s"}]);
        CHECK(![animation attributesForTrack:nil time:0].count);
        id track = [animation trackForStyle:@{@"animation":@"bob 2s linear infinite, glow 1000ms linear forwards",
            @"transform-origin":@"1px 2px", @"stroke":@"#eee"}];
        NSDictionary *half = [animation attributesForTrack:track time:.5];
        CHECK(half.count == 3);
        CHECK([half[@"fill"] isEqual:@"#804020"]);
        NEAR([half[@"opacity"] doubleValue], 1);
        CGPoint moved = Apply(half, CGPointMake(2, 2));
        NEAR(moved.x, 3);
        NEAR(moved.y, 3);
        NSDictionary *later = [animation attributesForTrack:track time:3];
        NEAR([later[@"opacity"] doubleValue], 2./3);
        CHECK([later[@"fill"] isEqual:@"#FF8040"]);
        NEAR(Apply(later, CGPointMake(2,2)).x, 2);
        track = [animation trackForStyle:@{@"animation":@"kick 1s linear both", @"transform-box":@"fill-box",
            @"transform-origin":@"center", @"x":@"2", @"y":@"4", @"width":@"8", @"height":@"4"}];
        NEAR(Apply([animation attributesForTrack:track time:.4], CGPointZero).x, 0);
        NEAR(Apply([animation attributesForTrack:track time:.5], CGPointZero).x, -6);
        NEAR(Apply([animation attributesForTrack:track time:.75], CGPointZero).y, -6);
        track = [animation trackForStyle:@{@"animation":@"bob 1s linear infinite alternate",
            @"animation-name":@"blink", @"animation-delay":@"-250ms"}];
        NEAR([[animation attributesForTrack:track time:0][@"opacity"] doubleValue], .25);
        NEAR([[animation attributesForTrack:track time:1][@"opacity"] doubleValue], .75);
        track = [animation trackForStyle:@{@"animation-name":@"blink, glow", @"animation-duration":@"2s",
            @"animation-delay":@"1s, 0s", @"animation-direction":@"reverse, normal",
            @"animation-timing-function":@"steps(4, end), linear", @"animation-fill-mode":@"none, forwards"}];
        CHECK([animation attributesForTrack:track time:0].count == 1);
        NEAR([[animation attributesForTrack:track time:1.1][@"opacity"] doubleValue], .75);
        CHECK([animation attributesForTrack:track time:3].count == 1);
        track = [animation trackForStyle:@{@"animation":@"blink 1s 2s ease-in both"}];
        CHECK([[animation attributesForTrack:track time:0][@"opacity"] isEqual:@"0"]);
        NEAR([[animation attributesForTrack:track time:2.5][@"opacity"] doubleValue], .315357);
        NEAR([[animation attributesForTrack:track time:3][@"opacity"] doubleValue], 1);
        track = [animation trackForStyle:@{@"animation":@"pulse 2s cubic-bezier(0, 0, 1, 1) both", @"opacity":@".8"}];
        NEAR([[animation attributesForTrack:track time:.5][@"opacity"] doubleValue], .4);
        NEAR([[animation attributesForTrack:track time:1.5][@"opacity"] doubleValue], .4);
        track = [animation trackForStyle:@{@"animation":@"blink 1s forwards linear, blink 1s 2s reverse forwards linear"}];
        NEAR([[animation attributesForTrack:track time:1.5][@"opacity"] doubleValue], 1);
        NEAR([[animation attributesForTrack:track time:2.75][@"opacity"] doubleValue], .25);
        track = [animation trackForStyle:@{@"animation":@"blink 1s 2 alternate linear forwards"}];
        CHECK([[animation attributesForTrack:track time:2][@"opacity"] isEqual:@"0"]);
        CHECK(![animation attributesForTrack:track time:NAN].count);
        track = [animation trackForStyle:@{@"animation":@"blink 1s linear", @"animation-delay":@"var(--delay, 0s)", @"--delay":@"200ms"}];
        NEAR([[animation attributesForTrack:track time:.6][@"opacity"] doubleValue], .4);
        track = [animation trackForStyle:@{@"animation":@"blink 1s linear", @"animation-delay":@"var(--delay, -200ms)"}];
        NEAR([[animation attributesForTrack:track time:0][@"opacity"] doubleValue], .2);
        NSDictionary *rest = @{@"transform":LCUCSVGStaticTransform(@"rotate(90deg)", @"2px 3px")};
        NEAR(Apply(rest, CGPointMake(3,3)).y, 4);
        printf("SVG animation: %d passed, %d failed\n", passed, failed);
        return failed ? 1 : 0;
    }
}
