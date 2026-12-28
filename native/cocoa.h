// ABI declarations for the Linux cross build only. The local Mac build uses Apple's headers.
typedef _Bool BOOL;
#define YES 1
#define NO 0
#define nil ((id)0)
typedef struct {struct {double x,y;} origin;struct {double width,height;} size;} NSRect;
typedef void *CGColorSpaceRef,*CGDataProviderRef,*CGImageRef,*CGContextRef;
enum {kCGBitmapByteOrder32Little=8192,kCGImageAlphaNoneSkipFirst=6};
CGColorSpaceRef CGColorSpaceCreateDeviceRGB(void);
CGDataProviderRef CGDataProviderCreateWithData(void *,const void *,size_t,void *);
CGImageRef CGImageCreate(size_t,size_t,size_t,size_t,size_t,CGColorSpaceRef,unsigned,CGDataProviderRef,const double *,BOOL,int);
void CGContextDrawImage(CGContextRef,NSRect,CGImageRef);
void CGImageRelease(CGImageRef);
void CGDataProviderRelease(CGDataProviderRef);
void CGColorSpaceRelease(CGColorSpaceRef);
@class NSString,NSWindow;
@interface NSObject
+ (id)alloc;
+ (id)new;
@end
@interface NSApplication : NSObject
+ (NSApplication *)sharedApplication;
- (BOOL)setActivationPolicy:(long)p;
- (void)setDelegate:(id)d;
- (void)activateIgnoringOtherApps:(BOOL)y;
- (void)run;
- (void)terminate:(id)s;
@end
@interface NSView : NSObject
- (id)initWithFrame:(NSRect)r;
- (NSWindow *)window;
- (void)setNeedsDisplay:(BOOL)y;
- (NSRect)bounds;
@end
typedef struct {double width,height;} NSSize;
@interface NSWindow : NSObject
- (id)initWithContentRect:(NSRect)r styleMask:(unsigned long)m backing:(unsigned long)b defer:(BOOL)d;
- (void)setTitle:(NSString *)s;
- (void)setContentView:(NSView *)v;
- (BOOL)makeFirstResponder:(id)v;
- (void)setContentAspectRatio:(NSSize)s;
- (void)setContentMinSize:(NSSize)s;
- (void)center;
- (void)makeKeyAndOrderFront:(id)sender;
- (BOOL)isKeyWindow;
@end
@interface NSTimer : NSObject
+ (NSTimer *)scheduledTimerWithTimeInterval:(double)t target:(id)target selector:(SEL)s userInfo:(id)i repeats:(BOOL)r;
@end
@interface NSEvent : NSObject
- (BOOL)isARepeat;
- (unsigned short)keyCode;
- (unsigned long)modifierFlags;
@end
@interface NSGraphicsContext : NSObject
+ (NSGraphicsContext *)currentContext;
- (CGContextRef)CGContext;
@end
@interface NSSound : NSObject
- (id)initWithContentsOfFile:(NSString *)path byReference:(BOOL)b;
- (void)setVolume:(float)v;
- (void)setLoops:(BOOL)flag;
- (BOOL)play;
- (BOOL)stop;
- (BOOL)isPlaying;
@end
@interface NSBundle : NSObject
+ (NSBundle *)mainBundle;
- (NSString *)pathForResource:(NSString *)name ofType:(NSString *)type inDirectory:(NSString *)dir;
@end
@interface NSUserDefaults : NSObject
+ (NSUserDefaults *)standardUserDefaults;
- (long)integerForKey:(NSString *)key;
- (void)setInteger:(long)n forKey:(NSString *)key;
@end
