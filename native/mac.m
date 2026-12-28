#include <time.h>
#include "game.c"
#ifdef CROSS
#include "cocoa.h"
#else
#import <Cocoa/Cocoa.h>
#endif

static NSSound *clips[SOUNDS],*music[3];
static int playing=-1;
static void loadEffects(void) {
    NSString *names[]={@"tank_fire_bullet",@"tank_fire_double",@"tank_fire_rocket",
        @"click",@"tank_explode",@"bonus",@"bonus_take",@"upgrade",@"tank_landing",
        @"win",@"loose",@"tank2_engine",@"tank_shield",@"object_explode",@"factory_explode"};
    for(int i=0;i<SOUNDS;i++){
        NSString *path=[[NSBundle mainBundle] pathForResource:names[i] ofType:@"wav" inDirectory:@"Sounds"];
        if(path){
            clips[i]=[[NSSound alloc] initWithContentsOfFile:path byReference:NO];
            [clips[i] setVolume:(i==HIT||i==LAND)?0.14f:0.43f];
        }
    }
    [clips[MOTOR] setLoops:YES];
    [clips[MOTOR] setVolume:0.09f];
    NSString *tracks[]={@"positive",@"energy",@"menu"};
    for(int i=0;i<3;i++){
        NSString *path=[[NSBundle mainBundle] pathForResource:tracks[i] ofType:@"m4a" inDirectory:@"Sounds"];
        if(path){
            music[i]=[[NSSound alloc] initWithContentsOfFile:path byReference:NO];
            [music[i] setLoops:YES];[music[i] setVolume:0.31f];
        }
    }
}
static void syncGame(void) {
    int next=(muted||noMusic||mode==PAUSE)?-1:mode==PLAY?level->music:mode==TITLE?2:-1;
    if(next!=playing){
        if(playing>=0)[music[playing] stop];
        playing=next;
        if(playing>=0)[music[playing] play];
    }
    int moving=mode==PLAY&&!tank[0].grace&&!muted&&(keys[0]||keys[1]||keys[2]||keys[13]||
                                      keys[123]||keys[124]||keys[125]||keys[126]);
    if(moving&&![clips[MOTOR] isPlaying])[clips[MOTOR] play];
    if(!moving&&[clips[MOTOR] isPlaying])[clips[MOTOR] stop];

    for(int i=0;i<SOUNDS;i++){
        if(muted){if([clips[i] isPlaying])[clips[i] stop];}
        else if(sfx[i]){
            if([clips[i] isPlaying])[clips[i] stop];
            [clips[i] play];
        }
        sfx[i]=0;
    }
    if(dirty){
        NSUserDefaults *prefs=[NSUserDefaults standardUserDefaults];
        [prefs setInteger:unlocked forKey:@"unlocked"];
        [prefs setInteger:savedPower forKey:@"power"];
        [prefs setInteger:savedLives forKey:@"lives"];
        [prefs setInteger:savedScore forKey:@"score"];
        [prefs setInteger:record forKey:@"best"];
        [prefs setInteger:extraUnlocked forKey:@"extraUnlocked"];
        [prefs setInteger:extraPower forKey:@"extraPower"];
        [prefs setInteger:extraLives forKey:@"extraLives"];
        [prefs setInteger:extraScore forKey:@"extraScore"];
        [prefs setInteger:noMusic forKey:@"noMusic"];
        [prefs setInteger:muted forKey:@"mute"];
        dirty=0;
    }
}

@interface Board : NSView
@end
@implementation Board
- (BOOL)acceptsFirstResponder { return YES; }
- (void)keyDown:(NSEvent *)event {
    if ([event isARepeat]) return;
    int k=[event keyCode];
    if (k==53 || (k==12 && ([event modifierFlags] & (1UL<<20)))) {
        [[NSApplication sharedApplication] terminate:self];
        return;
    }
    key(k,1);
    if(exitRequested){[[NSApplication sharedApplication] terminate:self];return;}
    syncGame();
    [self setNeedsDisplay:YES];
}
- (void)keyUp:(NSEvent *)event { key([event keyCode],0); }
- (void)tick:(NSTimer *)timer {
    // Keep movement and firing periods tied to game time on slow frames.
    static double last;
    static double debt;
    struct timespec stamp;
    clock_gettime(CLOCK_MONOTONIC,&stamp);
    double now=(double)stamp.tv_sec+stamp.tv_nsec*1e-9;
    if(mode!=PLAY&&!resultTime){last=now;debt=0;return;}
    debt+=last?fmin(0.10,now-last):1.0/FPS;
    last=now;
    if (![[self window] isKeyWindow]) {
        memset(keys,0,sizeof keys);
        if (mode==PLAY) mode=PAUSE;
    }
    while(debt>=1.0/FPS&&(mode==PLAY||resultTime)){update();debt-=1.0/FPS;}
    syncGame();
    [self setNeedsDisplay:YES];
}
- (void)drawRect:(NSRect)dirty {
    draw();
    CGColorSpaceRef color=CGColorSpaceCreateDeviceRGB();
    CGDataProviderRef provider=CGDataProviderCreateWithData(NULL,screen,sizeof screen,NULL);
    CGImageRef frame=CGImageCreate(W,H,8,32,W*4,color,
        kCGBitmapByteOrder32Little|kCGImageAlphaNoneSkipFirst,provider,NULL,0,0);
    NSRect area=[self bounds];
    double scale=fmin(area.size.width/W,area.size.height/H);
    NSRect target={{(area.size.width-W*scale)/2,(area.size.height-H*scale)/2},{W*scale,H*scale}};
    CGContextDrawImage([[NSGraphicsContext currentContext] CGContext],target,frame);
    CGImageRelease(frame);
    CGDataProviderRelease(provider);
    CGColorSpaceRelease(color);
}
@end

@interface Controller : NSObject
#ifndef CROSS
<NSApplicationDelegate>
#endif
@end
@implementation Controller
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)app {return YES;}
@end

int main(void) {
    @autoreleasepool {

        NSApplication *app=[NSApplication sharedApplication];
        [app setActivationPolicy:0];
        NSUserDefaults *prefs=[NSUserDefaults standardUserDefaults];
        unlocked=maxInt(0,minInt(MISSIONS-1,(int)[prefs integerForKey:@"unlocked"]));
        record=maxInt(0,(int)[prefs integerForKey:@"best"]);
        muted=!![prefs integerForKey:@"mute"];
        savedPower=minInt(3,maxInt(0,(int)[prefs integerForKey:@"power"]));
        savedLives=minInt(9,maxInt(3,(int)[prefs integerForKey:@"lives"]));
        savedScore=minInt(10000000,maxInt(0,(int)[prefs integerForKey:@"score"]));
        srand((unsigned)time(NULL));
        extraUnlocked=minInt(MISSIONS-1,maxInt(0,(int)[prefs integerForKey:@"extraUnlocked"]));
        extraPower=minInt(3,maxInt(0,(int)[prefs integerForKey:@"extraPower"]));
        extraLives=minInt(9,maxInt(3,(int)[prefs integerForKey:@"extraLives"]));
        extraScore=minInt(100000000,maxInt(0,(int)[prefs integerForKey:@"extraScore"]));
        noMusic=!![prefs integerForKey:@"noMusic"];
        loadEffects();
        prepare(unlocked,0);menuPage=HOME;

        Controller *controller=[Controller new];
        [app setDelegate:controller];
        NSRect rect={{0,0},{W,H}};
        NSWindow *win=[[NSWindow alloc] initWithContentRect:rect styleMask:15 backing:2 defer:NO];
        [win setTitle:@"Tank-o-Box  /  Solo 3D"];
        Board *view=[[Board alloc] initWithFrame:rect];
        [win setContentView:view];
        [win makeFirstResponder:view];
        [win setContentAspectRatio:(NSSize){W,H}];
        [win setContentMinSize:(NSSize){640,480}];
        [win center];
        [win makeKeyAndOrderFront:nil];
        [app activateIgnoringOtherApps:YES];
        [NSTimer scheduledTimerWithTimeInterval:1.0/60 target:view selector:@selector(tick:) userInfo:nil repeats:YES];
        syncGame();
        [app run];
    }
    return 0;
}
