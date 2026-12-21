// Reflux iOS: the launcher (DGLauncher.h). UIKit, presented over Unreal's own view controller as soon as the game module starts; the engine goes on
// loading behind it and the game waits (ADGGameMode::StartPlay) until Play. Its look: the game's picture (Launcher/background.jpg, which only a private
// build has; package_ios.sh) whole on the right, a gothic column of settings on the left, pink as the game's logo. Laid out on an 874 x 402 point
// canvas (an iPhone Pro in landscape) scaled to the screen. All settings and the layout editor fill the whole screen.
// Built without ARC (Unreal's shared precompiled header has it off): what is kept is retained; the few objects made once are left to the app.
// Game controllers work too: the D-pad or stick chooses, A changes or opens, B goes back, Menu plays.
#include "../DGLauncher.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#import <UIKit/UIKit.h>
#import <GameController/GameController.h>
#include <os/proc.h>
#include <mach/mach.h>
#include <atomic>

static std::atomic<bool> GOpen{false};
static NSString* DGLKey(const char* K) { return [@"DGL." stringByAppendingString:[NSString stringWithUTF8String:K]]; }
int32 DGLauncher::Int(const char* K, int32 Def) { id V = [NSUserDefaults.standardUserDefaults objectForKey:DGLKey(K)]; return [V isKindOfClass:NSNumber.class] ? (int32)[V intValue] : Def; }
float DGLauncher::Num(const char* K, float Def) { id V = [NSUserDefaults.standardUserDefaults objectForKey:DGLKey(K)]; return [V isKindOfClass:NSNumber.class] ? [V floatValue] : Def; }
void DGLauncher::SetInt(const char* K, int32 X) { [NSUserDefaults.standardUserDefaults setInteger:X forKey:DGLKey(K)]; }
static void DGLSetNum(const char* K, float X) { [NSUserDefaults.standardUserDefaults setFloat:X forKey:DGLKey(K)]; }
bool DGLauncher::Open() { return GOpen.load(); }

// ---------------------------------------------------------------- the look
static UIColor* DGLRGB(CGFloat R, CGFloat G, CGFloat B, CGFloat A = 1) { return [UIColor colorWithRed:R / 255 green:G / 255 blue:B / 255 alpha:A]; }
static UIColor* Pink(CGFloat A = 1) { return DGLRGB(255, 84, 168, A); }
static UIColor* Hot(CGFloat A = 1) { return DGLRGB(232, 32, 104, A); }
static UIColor* Plum(CGFloat A = 1) { return DGLRGB(26, 8, 32, A); }
static UIColor* Cream(CGFloat A = 1) { return DGLRGB(255, 240, 248, A); }
static UIColor* Dim(CGFloat A = 1) { return DGLRGB(206, 182, 214, A); }
static UIFont* TitleFont(CGFloat S) { return [UIFont fontWithName:@"Copperplate-Bold" size:S] ?: [UIFont boldSystemFontOfSize:S]; }
static UIFont* BodyFont(CGFloat S, UIFontWeight W = UIFontWeightRegular) { return [UIFont systemFontOfSize:S weight:W]; }
static UIFont* MonoFont(CGFloat S, UIFontWeight W = UIFontWeightRegular) { return [UIFont monospacedSystemFontOfSize:S weight:W]; }
/** A rectangle with its top-left and bottom-right corners cut off, as the game's frames. */
static UIBezierPath* Chamfer(CGRect R, CGFloat C)
{
	UIBezierPath* P = [UIBezierPath bezierPath];
	[P moveToPoint:CGPointMake(R.origin.x + C, R.origin.y)]; [P addLineToPoint:CGPointMake(CGRectGetMaxX(R), R.origin.y)];
	[P addLineToPoint:CGPointMake(CGRectGetMaxX(R), CGRectGetMaxY(R) - C)]; [P addLineToPoint:CGPointMake(CGRectGetMaxX(R) - C, CGRectGetMaxY(R))];
	[P addLineToPoint:CGPointMake(R.origin.x, CGRectGetMaxY(R))]; [P addLineToPoint:CGPointMake(R.origin.x, R.origin.y + C)]; [P closePath]; return P;
}
static UILabel* Label(UIView* In, NSString* S, UIFont* F, UIColor* C, CGRect R, NSTextAlignment A = NSTextAlignmentLeft)
{
	UILabel* L = [[UILabel alloc] initWithFrame:R]; L.text = S; L.font = F; L.textColor = C; L.textAlignment = A; L.adjustsFontSizeToFitWidth = YES; L.minimumScaleFactor = .6; [In addSubview:L]; return L;
}
/** Small white crosses on a dark ground, as the stitches on her clothes: All settings and the editor's background. */
static UIColor* Stitches()
{
	UIImage* I = [[[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(36, 36)] imageWithActions:^(UIGraphicsImageRendererContext* X) {
		[Plum(1) setFill]; UIRectFill(CGRectMake(0, 0, 36, 36)); [Pink(.10) setStroke];
		UIBezierPath* P = [UIBezierPath bezierPath]; P.lineWidth = 1.2; [P moveToPoint:CGPointMake(18, 13)]; [P addLineToPoint:CGPointMake(18, 23)]; [P moveToPoint:CGPointMake(13, 18)]; [P addLineToPoint:CGPointMake(23, 18)]; [P stroke];
	}];
	return [UIColor colorWithPatternImage:I];
}
static UIImage* Picture() { static UIImage* I = [[UIImage alloc] initWithContentsOfFile:[NSBundle.mainBundle pathForResource:@"background" ofType:@"jpg" inDirectory:@"Launcher"]]; return I; }
static void OpenRepo() { [UIApplication.sharedApplication openURL:[NSURL URLWithString:FString(DGLauncher::Repo).GetNSString()] options:@{} completionHandler:nil]; }
/** What the game uses now (its footprint, as iOS counts it against the app's limit). */
static double UsedGB() { task_vm_info_data_t I; mach_msg_type_number_t N = TASK_VM_INFO_COUNT; return task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&I, &N) == KERN_SUCCESS ? I.phys_footprint / 1073741824.0 : 0; }
static BOOL HapticsOn() { return DGLauncher::Int("Haptics", 1) != 0; }
static void Tick(BOOL bFirm = NO) { if (HapticsOn()) [[[UIImpactFeedbackGenerator alloc] initWithStyle:bFirm ? UIImpactFeedbackStyleMedium : UIImpactFeedbackStyleLight] impactOccurred]; }

// ---------------------------------------------------------------- the controls as the game draws them (DGTouch.cpp), for the editor
enum { CStick, CMenu, CBack };
@interface DGLControl : UIView
@property (nonatomic) int kind; @property (nonatomic) CGFloat radius; @property (nonatomic) BOOL chosen;
@end
@implementation DGLControl
- (instancetype)initWithKind:(int)K { if ((self = [super initWithFrame:CGRectZero])) { _kind = K; self.opaque = NO; self.backgroundColor = UIColor.clearColor; self.contentMode = UIViewContentModeRedraw; } return self; }
- (void)setChosen:(BOOL)b { _chosen = b; [self setNeedsDisplay]; }
static void Cross(CGPoint M, CGFloat L, CGFloat W, UIColor* C) { UIBezierPath* P = [UIBezierPath bezierPath]; P.lineWidth = W; P.lineCapStyle = kCGLineCapRound; [P moveToPoint:CGPointMake(M.x, M.y - L)]; [P addLineToPoint:CGPointMake(M.x, M.y + L)]; [P moveToPoint:CGPointMake(M.x - L, M.y)]; [P addLineToPoint:CGPointMake(M.x + L, M.y)]; [C setStroke]; [P stroke]; }
/** One round frame of the game's controls: a pink glow, a dark middle, a pink rim. */
static void Ring(CGContextRef X, CGPoint M, CGFloat R, CGFloat Line)
{
	UIBezierPath* C = [UIBezierPath bezierPathWithArcCenter:M radius:R startAngle:0 endAngle:2 * M_PI clockwise:YES];
	CGContextSaveGState(X); CGContextSetShadowWithColor(X, CGSizeZero, R * .35f, Pink(.85).CGColor); [Plum(.5) setFill]; [C fill]; CGContextRestoreGState(X);
	C.lineWidth = Line; [Pink(.95) setStroke]; [C stroke];
}
- (void)drawRect:(CGRect)Rect
{
	CGContextRef X = UIGraphicsGetCurrentContext(); const CGPoint M = CGPointMake(CGRectGetMidX(self.bounds), CGRectGetMidY(self.bounds)); const CGFloat R = _radius, U = R / 130;
	if (_kind == CStick)
	{
		Ring(X, M, R, 3);
		UIBezierPath* In = [UIBezierPath bezierPathWithArcCenter:M radius:R * .72f startAngle:0 endAngle:2 * M_PI clockwise:YES]; In.lineWidth = 1; [Cream(.22) setStroke]; [In stroke];
		for (int I = 0; I < 4; ++I) { const CGFloat A = I * M_PI / 2; Cross(CGPointMake(M.x + cos(A) * R * .86f, M.y + sin(A) * R * .86f), 6 * U, 2, Cream(.8)); }
		// the knob: pink, with her cross-eyed look in the middle
		UIBezierPath* K = [UIBezierPath bezierPathWithArcCenter:M radius:48 * U startAngle:0 endAngle:2 * M_PI clockwise:YES];
		CGContextSaveGState(X); CGContextSetShadowWithColor(X, CGSizeZero, 14 * U, Pink(.9).CGColor); [Pink(.92) setFill]; [K fill]; CGContextRestoreGState(X);
		K.lineWidth = 2.5; [Cream(.95) setStroke]; [K stroke];
		[Plum(.92) setFill]; [[UIBezierPath bezierPathWithArcCenter:M radius:30 * U startAngle:0 endAngle:2 * M_PI clockwise:YES] fill];
		Cross(M, 13 * U, 3.5 * U + 1, Cream(1));
	}
	else
	{
		Ring(X, M, R, 2.5);
		if (_kind == CMenu) for (int I = -1; I <= 1; ++I) { UIBezierPath* B = [UIBezierPath bezierPathWithRoundedRect:CGRectMake(M.x - R * .4f, M.y + I * R * .27f - R * .05f, R * .8f, R * .1f) cornerRadius:R * .05f]; [Cream(.95) setFill]; [B fill]; }
		else
		{
			UIBezierPath* A = [UIBezierPath bezierPath]; A.lineWidth = R * .16f; A.lineCapStyle = kCGLineCapRound; A.lineJoinStyle = kCGLineJoinRound;
			[A moveToPoint:CGPointMake(M.x + R * .12f, M.y - R * .34f)]; [A addLineToPoint:CGPointMake(M.x - R * .2f, M.y)]; [A addLineToPoint:CGPointMake(M.x + R * .12f, M.y + R * .34f)]; [Cream(.95) setStroke]; [A stroke];
		}
	}
	if (_chosen) { UIBezierPath* S = [UIBezierPath bezierPathWithRoundedRect:CGRectInset(self.bounds, 2, 2) cornerRadius:8]; S.lineWidth = 1.5; const CGFloat D[] = { 6, 4 }; [S setLineDash:D count:2 phase:0]; [Cream(.9) setStroke]; [S stroke]; }
}
@end

// ---------------------------------------------------------------- settings
enum { KChoice, KSlider, KAction, KInfo };
@interface DGLItem : NSObject
@property (nonatomic) const char* key; @property (nonatomic, copy) NSString *title, *group, *note, *symbol;
@property (nonatomic) int kind, def, lo, hi, step; @property (nonatomic, copy) NSArray<NSString*>* names;
@property (nonatomic, copy) void (^run)(void); @property (nonatomic, copy) NSString* (^say)(void);
@end
@implementation DGLItem
@end

@class DGLViewController;
/** A row of the column on the main screen, or a card in All settings. */
@interface DGLRow : UIControl
@property (nonatomic, strong) DGLItem* item; @property (nonatomic, strong) UILabel *title, *value, *note, *group; @property (nonatomic, strong) UIImageView* icon;
@property (nonatomic, strong) UISlider* slider; @property (nonatomic) BOOL card, lit;
@end
@implementation DGLRow
- (void)setLit:(BOOL)b { _lit = b; [self setNeedsDisplay]; }
- (void)setHighlighted:(BOOL)b { [super setHighlighted:b]; [self setNeedsDisplay]; }
- (void)drawRect:(CGRect)R
{
	UIBezierPath* P = Chamfer(CGRectInset(self.bounds, .5, .5), _card ? 10 : 7);
	[(self.highlighted ? Pink(.28) : _lit ? Pink(.16) : Plum(_card ? .82 : .62)) setFill]; [P fill];
	P.lineWidth = 1; [(_lit || self.highlighted ? Pink(.95) : Pink(.32)) setStroke]; [P stroke];
	if (!_card) { UIBezierPath* B = [UIBezierPath bezierPathWithRect:CGRectMake(0, 7, 2.5, self.bounds.size.height - 14)]; [Pink(_lit ? 1 : .7) setFill]; [B fill]; }
}
@end

@interface DGLViewController : UIViewController
- (void)shots;
@end

@implementation DGLViewController
{
	NSMutableArray<DGLItem*>* Items; NSArray<NSValue*>* Res; int MaxFps; NSMutableDictionary<NSString*, NSNumber*>* Values;
	UIView *Canvas, *All, *Editor; UIImageView *Back, *Art; NSMutableArray<DGLRow*> *Rows, *Cards; UILabel *Note, *Chips; UIControl* Play; UIScrollView* Scroll;
	DGLControl *EStick, *EMenu, *EBack; DGLControl* Chosen; UISlider *ESize, *EAlpha; UILabel *EName; UIButton *EStyle; UIView* EZone;
	CADisplayLink* Pad; int Focus; uint32_t Was; BOOL bLeaving;
}
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskLandscape; }
- (BOOL)prefersStatusBarHidden { return YES; }
- (BOOL)prefersHomeIndicatorAutoHidden { return YES; }
- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures { return UIRectEdgeAll; }

// ---- values
- (int)get:(DGLItem*)I { NSNumber* N = Values[@(I.key)]; return N ? N.intValue : I.def; }
- (void)set:(DGLItem*)I to:(int)V { Values[@(I.key)] = @(V); DGLauncher::SetInt(I.key, V); [self refresh]; }
- (DGLItem*)item:(const char*)K { for (DGLItem* I in Items) if (I.key && !strcmp(I.key, K)) return I; return nil; }
- (NSString*)shown:(DGLItem*)I
{
	if (I.kind == KSlider) return [NSString stringWithFormat:@"%d%%", [self get:I]];
	if (I.kind == KInfo) return I.say ? I.say() : @"";
	if (I.kind == KAction) return I.say ? I.say() : @"OPEN";
	const int V = MAX(0, MIN([self get:I], (int)I.names.count - 1)); return I.names[V];
}
- (void)change:(DGLItem*)I by:(int)D
{
	if (I.kind == KChoice) { const int N = (int)I.names.count; [self set:I to:(([self get:I] + D) % N + N) % N]; }
	else if (I.kind == KSlider) [self set:I to:MAX(I.lo, MIN(I.hi, [self get:I] + D * I.step))];
	else if (I.kind == KAction && I.run && D > 0) I.run();
	Tick();
}
- (void)makeItems
{
	// what the game will offer: the same list as UDGUI::Resolutions(), up to the screen's own size
	const CGSize Px = UIScreen.mainScreen.nativeBounds.size; const int W = (int)MAX(Px.width, Px.height), H = (int)MIN(Px.width, Px.height);
	const int L[][2] = { {854,480},{1024,576},{1280,720},{1600,900},{1920,1080},{2560,1440},{3840,2160} }; NSMutableArray* R = [NSMutableArray new]; NSMutableArray<NSString*>* RN = [NSMutableArray array];
	for (auto& X : L) if (R.count == 0 || (X[0] <= W && X[1] <= H)) { [R addObject:[NSValue valueWithCGSize:CGSizeMake(X[0], X[1])]]; [RN addObject:[NSString stringWithFormat:@"%d × %d", X[0], X[1]]]; }
	Res = R; MaxFps = (int)UIScreen.mainScreen.maximumFramesPerSecond;
	const BOOL bLow = NSProcessInfo.processInfo.physicalMemory <= (4ull << 30) + (512ull << 20); // the game's FDGAssets::Low(): 4 GB or less
	Items = [NSMutableArray new]; __unsafe_unretained DGLViewController* Me = self;
	auto Add = [&](const char* K, int Kind, NSString* G, NSString* T, NSString* Sym, NSString* Says, int Def) { DGLItem* I = [DGLItem new]; I.key = K; I.kind = Kind; I.group = G; I.title = T; I.symbol = Sym; I.note = Says; I.def = Def; [Items addObject:I]; return I; };
	Add("Quality", KChoice, @"GRAPHICS", @"Quality", @"sparkles", @"How much of the bar's light, shadow and detail is drawn. High adds sharp shadows from every lamp.", bLow ? 0 : 2).names = @[@"LOW", @"MEDIUM", @"HIGH"];
	Add("Resolution", KChoice, @"GRAPHICS", @"Resolution", @"aspectratio", @"How large the room is drawn. Menus and text stay sharp; a heavy scene lowers it by itself, by a fifth at most.", bLow ? 0 : MIN(4, (int)R.count - 1)).names = RN;
	NSMutableArray<NSString*>* F = [NSMutableArray arrayWithObjects:@"30 FPS", @"60 FPS", nil]; if (MaxFps > 60) [F addObject:[NSString stringWithFormat:@"%d FPS", MaxFps]];
	Add("FrameRate", KChoice, @"GRAPHICS", @"Frame rate", @"speedometer", MaxFps > 60 ? @"60 is smooth and easy on the battery; the most uses the whole ProMotion screen." : @"60 is smooth; 30 saves battery and keeps the phone cool.", 1).names = F;
	Add("LowMemory", KChoice, @"GRAPHICS", @"Low-memory mode", @"memorychip", @"Keeps fewer pictures ready. By itself: on for devices with 4 GB or less.", 0).names = @[@"BY ITSELF", @"ON", @"OFF"];
	DGLItem* E = Add("Layout", KAction, @"CONTROLS", @"Controls layout", @"hand.draw", @"Move and resize the joystick, the menu button and the back button.", 0); E.run = ^{ [Me openEditor]; }; E.say = ^{ return @"EDIT"; };
	Add("StickFixed", KChoice, @"CONTROLS", @"Joystick", @"circle.circle", @"Floating: it comes where your thumb lands on the left. Fixed: it stays where you put it.", 0).names = @[@"FLOATING", @"FIXED"];
	DGLItem* S = Add("StickSize", KSlider, @"CONTROLS", @"Joystick size", @"arrow.up.left.and.arrow.down.right", @"How large the joystick is, and how far the thumb goes for full speed.", 100); S.lo = 60; S.hi = 160; S.step = 5;
	S = Add("Opacity", KSlider, @"CONTROLS", @"Controls opacity", @"circle.lefthalf.filled", @"How strongly the controls are drawn over the game.", 80); S.lo = 20; S.hi = 100; S.step = 5;
	S = Add("LookSpeed", KSlider, @"CONTROLS", @"Look speed", @"arrow.triangle.2.circlepath", @"How far the view turns for a swipe on the right side.", 100); S.lo = 30; S.hi = 250; S.step = 10;
	Add("BackButton", KChoice, @"CONTROLS", @"Back button", @"chevron.left.circle", @"A button that goes back in menus (iOS has no back button for games).", 1).names = @[@"OFF", @"ON"];
	Add("Haptics", KChoice, @"CONTROLS", @"Haptics", @"waveform", @"A light tap on buttons and choices, a firmer one for the menu.", 1).names = @[@"OFF", @"ON"];
	Add("TestMenu", KChoice, @"SYSTEM", @"Test menu", @"wrench.and.screwdriver", @"The T button: flying, any part of the game, cards and coins. For testing: it can change your save.", 0).names = @[@"OFF", @"ON"];
	DGLItem* C = Add("Pad", KInfo, @"SYSTEM", @"Game controller", @"gamecontroller", @"Pair one in iOS Settings → Bluetooth; the touch controls hide while it is used.", 0);
	C.say = ^{ GCController* P = GCController.controllers.firstObject; return P ? P.vendorName.uppercaseString ?: @"CONNECTED" : @"NONE"; };
	DGLItem* M = Add("Memory", KInfo, @"SYSTEM", @"Memory", @"cpu", @"What the game uses now, of what iOS allows this app (iOS gives one app only part of the device's memory).", 0);
	M.say = ^{ const double U = UsedGB(); return [NSString stringWithFormat:@"%.1f GB USED · %.1f GB LIMIT", U, U + os_proc_available_memory() / 1073741824.0]; };
	DGLItem* P = Add("GitHub", KAction, @"SYSTEM", @"Project page", @"chevron.left.forwardslash.chevron.right", @"The port's GitHub page: its source, new releases, and how to make the pack from your game.", 0);
	P.run = ^{ OpenRepo(); Tick(); }; P.say = ^{ return @"GITHUB"; };
	DGLItem* Z = Add("Reset", KAction, @"SYSTEM", @"Reset to defaults", @"arrow.counterclockwise", @"Every setting here and the layout as they were at first.", 0);
	Z.run = ^{ [Me resetAll]; }; Z.say = ^{ return @"RESET"; };
	Values = [NSMutableDictionary new];
	for (DGLItem* I in Items) if (I.kind == KChoice || I.kind == KSlider) { id V = [NSUserDefaults.standardUserDefaults objectForKey:DGLKey(I.key)]; if ([V isKindOfClass:NSNumber.class]) Values[@(I.key)] = @(MAX(I.kind == KSlider ? I.lo : 0, MIN([V intValue], I.kind == KSlider ? I.hi : (int)I.names.count - 1))); }
}
- (void)resetAll
{
	for (DGLItem* I in Items) if (I.key) [NSUserDefaults.standardUserDefaults removeObjectForKey:DGLKey(I.key)];
	for (const char* K : { "StickX", "StickY", "MenuX", "MenuY", "BackX", "BackY", "MenuSize", "BackSize" }) [NSUserDefaults.standardUserDefaults removeObjectForKey:DGLKey(K)];
	[Values removeAllObjects]; [self refresh]; Tick(YES);
}

// ---- the main screen
- (void)viewDidLoad
{
	[super viewDidLoad]; [self makeItems]; self.view.backgroundColor = Plum(1); Rows = [NSMutableArray new]; Cards = [NSMutableArray new];
	Back = [[UIImageView alloc] initWithImage:Picture()]; Back.contentMode = UIViewContentModeScaleAspectFill; Back.clipsToBounds = YES; [self.view addSubview:Back];
	UIVisualEffectView* Blur = [[UIVisualEffectView alloc] initWithEffect:[UIBlurEffect effectWithStyle:UIBlurEffectStyleSystemUltraThinMaterialDark]]; Blur.tag = 7; [self.view addSubview:Blur];
	Canvas = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 874, 402)]; [self.view addSubview:Canvas];
	// the picture whole on the right (16:9 in 715 x 402), the column fading into it on the left
	Art = [[UIImageView alloc] initWithFrame:CGRectMake(874 - 715, 0, 715, 402)]; Art.image = Picture(); Art.contentMode = UIViewContentModeScaleAspectFit; [Canvas addSubview:Art];
	CAGradientLayer* Fade = [CAGradientLayer layer]; Fade.frame = CGRectMake(-400, 0, 400 + 330, 402); Fade.startPoint = CGPointMake(0, .5); Fade.endPoint = CGPointMake(1, .5);
	Fade.colors = @[(id)Plum(.97).CGColor, (id)Plum(.93).CGColor, (id)Plum(0).CGColor]; Fade.locations = @[@0, @(.80), @1]; [Canvas.layer addSublayer:Fade];
	if (!Picture()) { Label(Canvas, @"DRUNKEN\nGODDESS", TitleFont(46), Pink(.18), CGRectMake(380, 110, 460, 180), NSTextAlignmentCenter).numberOfLines = 2; }
	const CGFloat X0 = 62, W = 230;
	Label(Canvas, @"DRUNKEN GODDESS", TitleFont(12), Pink(1), CGRectMake(X0, 14, W, 16)).attributedText = [[NSAttributedString alloc] initWithString:@"DRUNKEN GODDESS" attributes:@{ NSKernAttributeName: @3, NSFontAttributeName: TitleFont(12), NSForegroundColorAttributeName: Pink(1) }];
	UILabel* T = Label(Canvas, @"", TitleFont(30), Cream(1), CGRectMake(X0, 26, W, 36)); T.attributedText = [[NSAttributedString alloc] initWithString:@"REFLUX" attributes:@{ NSKernAttributeName: @6, NSFontAttributeName: TitleFont(30), NSForegroundColorAttributeName: Cream(1) }];
	T.layer.shadowColor = Hot(1).CGColor; T.layer.shadowRadius = 8; T.layer.shadowOpacity = .8; T.layer.shadowOffset = CGSizeZero;
	CAGradientLayer* Rule = [CAGradientLayer layer]; Rule.frame = CGRectMake(X0, 64, W, 1); Rule.startPoint = CGPointMake(0, .5); Rule.endPoint = CGPointMake(1, .5); Rule.colors = @[(id)Pink(.9).CGColor, (id)Pink(0).CGColor]; [Canvas.layer addSublayer:Rule];
	Chips = Label(Canvas, @"", MonoFont(8.5), Dim(1), CGRectMake(X0, 67, W, 12));
	const char* Main[] = { "Quality", "Resolution", "FrameRate", "Layout", "Haptics", nullptr };
	CGFloat Y = 84;
	for (int I = 0; I < 6; ++I, Y += 37)
	{
		DGLItem* It = Main[I] ? [self item:Main[I]] : nil;
		if (!It) { It = [DGLItem new]; It.kind = KAction; It.title = @"All settings"; It.symbol = @"slider.horizontal.3"; It.note = @"Every setting: graphics, the joystick, look speed, the test menu, controllers."; __unsafe_unretained DGLViewController* Me = self; It.run = ^{ [Me openAll]; }; It.say = ^{ return @"›"; }; }
		DGLRow* R = [self rowFor:It frame:CGRectMake(X0, Y, W, 32) card:NO]; [Canvas addSubview:R]; [Rows addObject:R];
	}
	Note = Label(Canvas, @"", BodyFont(9.5), Dim(1), CGRectMake(X0, Y - 1, W, 30)); Note.numberOfLines = 2; Note.adjustsFontSizeToFitWidth = NO;
	// Play
	Play = [[UIControl alloc] initWithFrame:CGRectMake(X0, 340, W - 54, 46)]; [Canvas addSubview:Play];
	CAGradientLayer* PG = [CAGradientLayer layer]; PG.frame = Play.bounds; PG.colors = @[(id)Pink(1).CGColor, (id)Hot(1).CGColor]; PG.startPoint = CGPointMake(0, 0); PG.endPoint = CGPointMake(1, 1);
	CAShapeLayer* PM = [CAShapeLayer layer]; PM.path = Chamfer(Play.bounds, 12).CGPath; PG.mask = PM; [Play.layer addSublayer:PG];
	Play.layer.shadowColor = Pink(1).CGColor; Play.layer.shadowRadius = 14; Play.layer.shadowOpacity = .75; Play.layer.shadowOffset = CGSizeZero;
	UILabel* PL = Label(Play, @"", TitleFont(22), Cream(1), Play.bounds, NSTextAlignmentCenter); PL.attributedText = [[NSAttributedString alloc] initWithString:@"✚  PLAY  ✚" attributes:@{ NSKernAttributeName: @5, NSFontAttributeName: TitleFont(22), NSForegroundColorAttributeName: Cream(1) }];
	[Play addTarget:self action:@selector(play) forControlEvents:UIControlEventTouchUpInside];
	// the port's GitHub page, beside Play
	UIButton* Git = [UIButton buttonWithType:UIButtonTypeCustom]; Git.frame = CGRectMake(X0 + W - 46, 340, 46, 46); Git.backgroundColor = Plum(.85);
	CAShapeLayer* GM = [CAShapeLayer layer]; GM.path = Chamfer(Git.bounds, 10).CGPath; GM.fillColor = Plum(.85).CGColor; GM.strokeColor = Pink(.8).CGColor; GM.lineWidth = 1.2; Git.backgroundColor = UIColor.clearColor; [Git.layer addSublayer:GM];
	UIImageView* GI = [[[UIImageView alloc] initWithImage:[UIImage systemImageNamed:@"chevron.left.forwardslash.chevron.right" withConfiguration:[UIImageSymbolConfiguration configurationWithPointSize:15 weight:UIImageSymbolWeightBold]]] autorelease];
	GI.frame = Git.bounds; GI.contentMode = UIViewContentModeCenter; GI.tintColor = Pink(1); GI.userInteractionEnabled = NO; [Git addSubview:GI]; // above the frame
	UILabel* GL = Label(Git, @"GITHUB", MonoFont(6.5, UIFontWeightBold), Pink(.8), CGRectMake(0, 32, 46, 10), NSTextAlignmentCenter); GL.userInteractionEnabled = NO;
	GI.frame = CGRectMake(0, -4, 46, 46);
	Git.accessibilityLabel = @"GitHub"; [Git addTarget:self action:@selector(github) forControlEvents:UIControlEventTouchUpInside]; [Canvas addSubview:Git];
	[Play addTarget:self action:@selector(press:) forControlEvents:UIControlEventTouchDown]; [Play addTarget:self action:@selector(unpress:) forControlEvents:UIControlEventTouchUpOutside | UIControlEventTouchCancel];
	CABasicAnimation* Glow = [CABasicAnimation animationWithKeyPath:@"shadowRadius"]; Glow.fromValue = @8; Glow.toValue = @20; Glow.duration = 1.4; Glow.autoreverses = YES; Glow.repeatCount = HUGE_VALF; [Play.layer addAnimation:Glow forKey:@"glow"];
	Focus = 0; [self refresh];
	Pad = [[CADisplayLink displayLinkWithTarget:self selector:@selector(pad)] retain]; [Pad addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
	[NSNotificationCenter.defaultCenter addObserver:self selector:@selector(refresh) name:GCControllerDidConnectNotification object:nil];
	[NSNotificationCenter.defaultCenter addObserver:self selector:@selector(refresh) name:GCControllerDidDisconnectNotification object:nil];
}
- (void)github { OpenRepo(); Tick(); }
- (void)press:(UIControl*)C { [UIView animateWithDuration:.08 animations:^{ C.transform = CGAffineTransformMakeScale(.96, .96); }]; }
- (void)unpress:(UIControl*)C { [UIView animateWithDuration:.12 animations:^{ C.transform = CGAffineTransformIdentity; }]; }
- (DGLRow*)rowFor:(DGLItem*)It frame:(CGRect)F card:(BOOL)bCard
{
	DGLRow* R = [[DGLRow alloc] initWithFrame:F]; R.item = It; R.card = bCard; R.backgroundColor = UIColor.clearColor; R.opaque = NO;
	UIImageSymbolConfiguration* SC = [UIImageSymbolConfiguration configurationWithPointSize:bCard ? 13 : 12 weight:UIImageSymbolWeightSemibold];
	R.icon = [[UIImageView alloc] initWithImage:[UIImage systemImageNamed:It.symbol withConfiguration:SC]]; R.icon.tintColor = Pink(1); R.icon.contentMode = UIViewContentModeCenter; [R addSubview:R.icon];
	if (!bCard)
	{
		R.icon.frame = CGRectMake(8, 0, 22, F.size.height);
		R.title = Label(R, It.title.uppercaseString, TitleFont(11.5), Cream(1), CGRectMake(34, 0, 110, F.size.height));
		R.value = Label(R, @"", MonoFont(10, UIFontWeightBold), Pink(1), CGRectMake(130, 0, F.size.width - 140, F.size.height), NSTextAlignmentRight);
	}
	else
	{
		const CGFloat W = F.size.width;
		R.icon.frame = CGRectMake(10, 8, 18, 16);
		R.group = Label(R, It.group, MonoFont(8.5, UIFontWeightSemibold), Pink(.85), CGRectMake(32, 8, W - 44, 16));
		R.title = Label(R, It.title.uppercaseString, TitleFont(14), Cream(1), CGRectMake(12, 26, W - 24, 20));
		R.note = Label(R, It.note, BodyFont(10), Dim(1), CGRectMake(12, 46, W - 24, 38)); R.note.numberOfLines = 3; R.note.adjustsFontSizeToFitWidth = NO;
		if (It.kind == KSlider)
		{
			R.slider = [[UISlider alloc] initWithFrame:CGRectMake(12, F.size.height - 32, W - 84, 28)]; R.slider.minimumValue = It.lo; R.slider.maximumValue = It.hi; R.slider.minimumTrackTintColor = Pink(1); R.slider.maximumTrackTintColor = Cream(.18); R.slider.thumbTintColor = Cream(1);
			[R.slider addTarget:self action:@selector(slid:) forControlEvents:UIControlEventValueChanged]; [R addSubview:R.slider];
			R.value = Label(R, @"", MonoFont(11, UIFontWeightBold), Pink(1), CGRectMake(W - 68, F.size.height - 32, 56, 28), NSTextAlignmentRight);
		}
		else R.value = Label(R, @"", MonoFont(11, UIFontWeightBold), It.kind == KInfo ? Cream(.9) : Pink(1), CGRectMake(12, F.size.height - 28, W - 24, 22), NSTextAlignmentRight);
	}
	[R addTarget:self action:@selector(tapped:) forControlEvents:UIControlEventTouchUpInside]; return R;
}
- (void)tapped:(DGLRow*)R
{
	DGLItem* I = R.item; if (I.kind == KSlider || I.kind == KInfo) return;
	if (!R.card) { Focus = (int)[Rows indexOfObject:R]; Note.text = I.note; }
	[self change:I by:1];
}
- (void)slid:(UISlider*)S { DGLRow* R = (DGLRow*)S.superview; const int V = (int)lroundf(S.value / R.item.step) * R.item.step; if (V != [self get:R.item]) { [self set:R.item to:V]; Tick(); } }
- (void)refresh
{
	if (!Canvas) return;
	for (DGLRow* R in [Rows arrayByAddingObjectsFromArray:Cards]) { R.value.text = [self shown:R.item]; if (R.slider && !R.slider.tracking) R.slider.value = [self get:R.item]; R.lit = NO; }
	if (!All.hidden && All && Focus < (int)Cards.count) Cards[Focus].lit = YES; else if (Focus < (int)Rows.count && (!All || All.hidden)) Rows[Focus].lit = YES;
	if (!Note.text.length && Rows.count) Note.text = Rows[MIN(Focus, (int)Rows.count - 1)].item.note;
	GCController* P = GCController.controllers.firstObject;
	Chips.text = [NSString stringWithFormat:@"iOS · v%@ · %d Hz%@", [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"] ?: @"", MaxFps, P ? @" · ● PAD" : @""];
}
- (void)viewDidLayoutSubviews
{
	[super viewDidLayoutSubviews]; const CGSize S = self.view.bounds.size;
	Back.frame = self.view.bounds; [self.view viewWithTag:7].frame = self.view.bounds;
	const CGFloat K = MIN(S.width / 874, S.height / 402); Canvas.transform = CGAffineTransformMakeScale(K, K); Canvas.center = CGPointMake(S.width / 2, S.height / 2);
	if (All) { All.frame = self.view.bounds; [self layoutCards]; }
	if (Editor) { Editor.frame = self.view.bounds; [self layoutEditor]; }
}

// ---- All settings
- (void)openAll
{
	if (!All)
	{
		All = [[UIView alloc] initWithFrame:self.view.bounds]; All.backgroundColor = Stitches(); [self.view addSubview:All];
		UILabel* H = Label(All, @"", TitleFont(22), Cream(1), CGRectZero); H.tag = 1; H.attributedText = [[NSAttributedString alloc] initWithString:@"ALL SETTINGS" attributes:@{ NSKernAttributeName: @4, NSFontAttributeName: TitleFont(22), NSForegroundColorAttributeName: Cream(1) }];
		UILabel* G = Label(All, @"// THE BAR'S BACK ROOM", MonoFont(9.5), Pink(1), CGRectZero); G.tag = 2;
		UIButton* D = [UIButton buttonWithType:UIButtonTypeCustom]; D.tag = 3; [D setTitle:@"DONE" forState:UIControlStateNormal]; D.titleLabel.font = TitleFont(14); [D setTitleColor:Plum(1) forState:UIControlStateNormal];
		D.backgroundColor = Pink(1); D.layer.cornerRadius = 4; [D addTarget:self action:@selector(closeAll) forControlEvents:UIControlEventTouchUpInside]; [All addSubview:D];
		Scroll = [[UIScrollView alloc] init]; Scroll.indicatorStyle = UIScrollViewIndicatorStyleWhite; [All addSubview:Scroll];
		for (DGLItem* I in Items) { DGLRow* C = [self rowFor:I frame:CGRectMake(0, 0, 250, 112) card:YES]; [Scroll addSubview:C]; [Cards addObject:C]; }
		[self layoutCards];
	}
	All.hidden = NO; All.alpha = 0; Focus = 0; [Scroll setContentOffset:CGPointZero animated:NO]; [self refresh]; [UIView animateWithDuration:.18 animations:^{ All.alpha = 1; }]; Tick();
}
- (void)closeAll { [UIView animateWithDuration:.15 animations:^{ All.alpha = 0; } completion:^(BOOL) { All.hidden = YES; }]; Focus = 5; [self refresh]; Tick(); }
- (void)layoutCards
{
	const UIEdgeInsets In = self.view.safeAreaInsets; const CGFloat L = MAX(In.left, 24) + 8, R = MAX(In.right, 24) + 8, W = All.bounds.size.width - L - R;
	[All viewWithTag:2].frame = CGRectMake(L, 14, 300, 14); [All viewWithTag:1].frame = CGRectMake(L, 26, 400, 30); [All viewWithTag:3].frame = CGRectMake(L + W - 90, 20, 90, 34);
	Scroll.frame = CGRectMake(0, 64, All.bounds.size.width, All.bounds.size.height - 64);
	const int Cols = W > 640 ? 3 : 2; const CGFloat Gap = 10, CW = (W - Gap * (Cols - 1)) / Cols, CH = 116;
	for (int I = 0; I < (int)Cards.count; ++I)
	{
		DGLRow* C = Cards[I]; const CGRect F = CGRectMake(L + (I % Cols) * (CW + Gap), 4 + (I / Cols) * (CH + Gap), CW, CH);
		if (!CGSizeEqualToSize(C.frame.size, F.size)) { [C removeFromSuperview]; DGLRow* N = [self rowFor:C.item frame:F card:YES]; [Scroll addSubview:N]; Cards[I] = N; } else C.frame = F;
	}
	Scroll.contentSize = CGSizeMake(All.bounds.size.width, 4 + ((Cards.count + Cols - 1) / Cols) * (CH + Gap) + MAX(In.bottom, 16)); [self refresh];
}

// ---- the layout editor: the controls where the game puts them, as shares of the screen (the game's picture is the whole screen)
- (CGFloat)u { return MIN(Editor.bounds.size.width, Editor.bounds.size.height) / 1080; }
- (void)openEditor
{
	if (!Editor)
	{
		Editor = [[UIView alloc] initWithFrame:self.view.bounds]; Editor.backgroundColor = Stitches(); [self.view addSubview:Editor];
		UIImageView* B = [[UIImageView alloc] initWithImage:Picture()]; B.contentMode = UIViewContentModeScaleAspectFill; B.alpha = .35; B.tag = 9; B.clipsToBounds = YES; [Editor addSubview:B];
		EZone = [[UIView alloc] init]; EZone.layer.borderColor = Pink(.45).CGColor; EZone.layer.borderWidth = 1; EZone.backgroundColor = Pink(.05); EZone.userInteractionEnabled = NO; [Editor addSubview:EZone];
		UILabel* ZL = Label(EZone, @"THE JOYSTICK COMES WHERE YOUR THUMB LANDS", MonoFont(9, UIFontWeightSemibold), Pink(.75), CGRectZero, NSTextAlignmentCenter); ZL.tag = 1;
		EStick = [[DGLControl alloc] initWithKind:CStick]; EMenu = [[DGLControl alloc] initWithKind:CMenu]; EBack = [[DGLControl alloc] initWithKind:CBack];
		for (DGLControl* C in @[EStick, EMenu, EBack])
		{
			[Editor addSubview:C];
			[C addGestureRecognizer:[[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(drag:)]];
			[C addGestureRecognizer:[[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(choose:)]];
		}
		UIView* Bar = [[UIView alloc] init]; Bar.tag = 8; Bar.backgroundColor = Plum(.9); Bar.layer.cornerRadius = 10; Bar.layer.borderColor = Pink(.4).CGColor; Bar.layer.borderWidth = 1; [Editor addSubview:Bar];
		EName = Label(Bar, @"", TitleFont(12), Cream(1), CGRectMake(14, 6, 110, 18)); Label(Bar, @"SIZE", MonoFont(8.5), Dim(1), CGRectMake(14, 26, 40, 14));
		ESize = [[UISlider alloc] initWithFrame:CGRectMake(48, 24, 120, 20)]; Label(Bar, @"OPACITY", MonoFont(8.5), Dim(1), CGRectMake(182, 6, 60, 14)); EAlpha = [[UISlider alloc] initWithFrame:CGRectMake(182, 22, 110, 22)];
		for (UISlider* S in @[ESize, EAlpha]) { S.minimumTrackTintColor = Pink(1); S.maximumTrackTintColor = Cream(.18); S.thumbTintColor = Cream(1); [S addTarget:self action:@selector(editorSlid:) forControlEvents:UIControlEventValueChanged]; [Bar addSubview:S]; }
		EAlpha.minimumValue = 20; EAlpha.maximumValue = 100;
		auto Btn = [&](NSString* T, SEL A, CGFloat X, CGFloat W, BOOL bMain) { UIButton* B = [UIButton buttonWithType:UIButtonTypeCustom]; [B setTitle:T forState:UIControlStateNormal]; B.titleLabel.font = TitleFont(12);
			[B setTitleColor:bMain ? Plum(1) : Cream(1) forState:UIControlStateNormal]; B.backgroundColor = bMain ? Pink(1) : Plum(1); B.layer.cornerRadius = 5; B.layer.borderColor = Pink(.6).CGColor; B.layer.borderWidth = bMain ? 0 : 1;
			B.frame = CGRectMake(X, 9, W, 32); [B addTarget:self action:A forControlEvents:UIControlEventTouchUpInside]; [Bar addSubview:B]; return B; };
		EStyle = Btn(@"", @selector(editorStyle), 306, 96, NO); Btn(@"RESET", @selector(editorReset), 410, 70, NO); Btn(@"DONE", @selector(closeEditor), 488, 70, YES);
	}
	Editor.hidden = NO; Editor.alpha = 0; [self chooseControl:EStick]; [self layoutEditor]; [UIView animateWithDuration:.18 animations:^{ Editor.alpha = 1; }]; Tick();
}
- (CGPoint)at:(DGLControl*)C
{
	const char *KX = C == EStick ? "StickX" : C == EMenu ? "MenuX" : "BackX", *KY = C == EStick ? "StickY" : C == EMenu ? "MenuY" : "BackY";
	const float DX = C == EStick ? DGLauncher::StickX : C == EMenu ? DGLauncher::MenuX : DGLauncher::BackX, DY = C == EStick ? DGLauncher::StickY : C == EMenu ? DGLauncher::MenuY : DGLauncher::BackY;
	return CGPointMake(DGLauncher::Num(KX, DX) * Editor.bounds.size.width, DGLauncher::Num(KY, DY) * Editor.bounds.size.height);
}
- (const char*)sizeKey:(DGLControl*)C { return C == EStick ? "StickSize" : C == EMenu ? "MenuSize" : "BackSize"; }
- (void)layoutEditor
{
	const CGRect B = Editor.bounds; const CGFloat U = self.u; [Editor viewWithTag:9].frame = B;
	const BOOL bFloat = [self get:[self item:"StickFixed"]] == 0;
	EZone.hidden = !bFloat; EZone.frame = CGRectMake(0, B.size.height * .3, B.size.width * .42, B.size.height * .7); [EZone viewWithTag:1].frame = CGRectMake(0, EZone.bounds.size.height - 30, EZone.bounds.size.width, 20);
	const float A = [self get:[self item:"Opacity"]] / 100.f;
	for (DGLControl* C in @[EStick, EMenu, EBack])
	{
		const CGFloat Base = C == EStick ? 130 : C == EMenu ? 46 : 42, Rad = Base * U * DGLauncher::Int([self sizeKey:C], 100) / 100.f, Edge = Rad * .5f + 8;
		C.radius = Rad; C.bounds = CGRectMake(0, 0, (Rad + Edge) * 2, (Rad + Edge) * 2); C.center = [self at:C]; C.alpha = C == Chosen ? MAX(A, .6f) : A; C.hidden = C == EBack && [self get:[self item:"BackButton"]] == 0; [C setNeedsDisplay];
	}
	UIView* Bar = [Editor viewWithTag:8]; Bar.frame = CGRectMake((B.size.width - 572) / 2, 12, 572, 50);
	[EStyle setTitle:bFloat ? @"FLOATING" : @"FIXED" forState:UIControlStateNormal];
	ESize.minimumValue = Chosen == EStick ? 60 : 60; ESize.maximumValue = 160; ESize.value = DGLauncher::Int([self sizeKey:Chosen], 100); EAlpha.value = A * 100;
	EName.text = Chosen == EStick ? @"JOYSTICK" : Chosen == EMenu ? @"MENU" : @"BACK";
}
- (void)chooseControl:(DGLControl*)C { Chosen = C; for (DGLControl* X in @[EStick, EMenu, EBack]) X.chosen = X == C; [Editor bringSubviewToFront:C]; [Editor bringSubviewToFront:[Editor viewWithTag:8]]; [self layoutEditor]; }
- (void)choose:(UITapGestureRecognizer*)G { [self chooseControl:(DGLControl*)G.view]; Tick(); }
- (void)drag:(UIPanGestureRecognizer*)G
{
	DGLControl* C = (DGLControl*)G.view; if (G.state == UIGestureRecognizerStateBegan) { [self chooseControl:C]; Tick(); }
	const CGPoint D = [G translationInView:Editor]; [G setTranslation:CGPointZero inView:Editor]; const CGRect B = Editor.bounds; const CGFloat R = C.radius;
	CGPoint P = CGPointMake(MAX(R, MIN(B.size.width - R, C.center.x + D.x)), MAX(R, MIN(B.size.height - R, C.center.y + D.y))); C.center = P;
	if (G.state == UIGestureRecognizerStateEnded || G.state == UIGestureRecognizerStateCancelled)
	{
		DGLSetNum(C == EStick ? "StickX" : C == EMenu ? "MenuX" : "BackX", P.x / B.size.width); DGLSetNum(C == EStick ? "StickY" : C == EMenu ? "MenuY" : "BackY", P.y / B.size.height); Tick();
	}
}
- (void)editorSlid:(UISlider*)S
{
	if (S == ESize) { const int V = (int)lroundf(S.value / 5) * 5; if (V != DGLauncher::Int([self sizeKey:Chosen], 100)) { DGLauncher::SetInt([self sizeKey:Chosen], V); if (Chosen == EStick) Values[@"StickSize"] = @(V); Tick(); } }
	else { const int V = (int)lroundf(S.value / 5) * 5; if (V != [self get:[self item:"Opacity"]]) { [self set:[self item:"Opacity"] to:V]; Tick(); } }
	[self layoutEditor];
}
- (void)editorStyle { [self change:[self item:"StickFixed"] by:1]; [self layoutEditor]; }
- (void)editorReset
{
	for (const char* K : { "StickX", "StickY", "MenuX", "MenuY", "BackX", "BackY", "StickSize", "MenuSize", "BackSize" }) [NSUserDefaults.standardUserDefaults removeObjectForKey:DGLKey(K)];
	[Values removeObjectForKey:@"StickSize"]; [self layoutEditor]; [self refresh]; Tick(YES);
}
- (void)closeEditor { [UIView animateWithDuration:.15 animations:^{ Editor.alpha = 0; } completion:^(BOOL) { Editor.hidden = YES; }]; [self refresh]; Tick(); }

// ---- game controllers: polled, as Unreal reads them too (handlers set here would take them from it)
- (void)pad
{
	GCExtendedGamepad* G = GCController.controllers.firstObject.extendedGamepad; if (!G || bLeaving) { Was = 0; return; }
	const float Y = G.dpad.yAxis.value + G.leftThumbstick.yAxis.value, X = G.dpad.xAxis.value + G.leftThumbstick.xAxis.value;
	const uint32_t Now = (Y > .5f) << 0 | (Y < -.5f) << 1 | (X < -.5f) << 2 | (X > .5f) << 3 | G.buttonA.isPressed << 4 | G.buttonB.isPressed << 5 | G.buttonMenu.isPressed << 6;
	const uint32_t Hit = Now & ~Was; Was = Now; if (!Hit) return;
	if (Editor && !Editor.hidden) { if (Hit & (1 << 4 | 1 << 5)) [self closeEditor]; return; }
	if (All && !All.hidden)
	{
		const int Cols = All.bounds.size.width - 64 > 640 ? 3 : 2, N = (int)Cards.count;
		if (Hit & 1) Focus = MAX(0, Focus - Cols); if (Hit & 2) Focus = MIN(N - 1, Focus + Cols);
		DGLItem* I = Cards[Focus].item;
		if (Hit & 4) { if (I.kind == KChoice || I.kind == KSlider) [self change:I by:-1]; else Focus = MAX(0, Focus - 1); }
		if (Hit & 8) { if (I.kind == KChoice || I.kind == KSlider) [self change:I by:1]; else Focus = MIN(N - 1, Focus + 1); }
		if (Hit & 16) [self change:I by:1]; if (Hit & 32) { [self closeAll]; return; }
		[Scroll scrollRectToVisible:CGRectInset(Cards[Focus].frame, 0, -12) animated:YES]; [self refresh]; return;
	}
	const int N = (int)Rows.count;
	if (Hit & 1) Focus = MAX(0, Focus - 1); if (Hit & 2) Focus = MIN(N, Focus + 1);
	if (Focus < N) { DGLItem* I = Rows[Focus].item; Note.text = I.note; if (Hit & 4 && I.kind == KChoice) [self change:I by:-1]; if (Hit & 8 && I.kind == KChoice) [self change:I by:1]; if (Hit & 16) [self change:I by:1]; }
	else if (Hit & 16) { [self play]; return; }
	if (Hit & 64) { [self play]; return; }
	if (Hit & 3) Tick(); [self refresh];
	Play.transform = Focus == N ? CGAffineTransformMakeScale(1.04, 1.04) : CGAffineTransformIdentity;
}

// ---- tests (-DGLauncherShot): the main screen, All settings and the editor as pictures in Documents (launcher_*.png), read with devicectl
- (void)shot:(NSString*)Name
{
	UIGraphicsImageRenderer* R = [[[UIGraphicsImageRenderer alloc] initWithBounds:self.view.bounds] autorelease];
	UIImage* I = [R imageWithActions:^(UIGraphicsImageRendererContext*) { [self.view drawViewHierarchyInRect:self.view.bounds afterScreenUpdates:YES]; }];
	NSString* D = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
	[UIImagePNGRepresentation(I) writeToFile:[D stringByAppendingPathComponent:[NSString stringWithFormat:@"launcher_%@.png", Name]] atomically:YES];
}
- (void)shots
{
	auto After = [](double S, dispatch_block_t B) { dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(S * NSEC_PER_SEC)), dispatch_get_main_queue(), B); };
	After(2.5, ^{ [self shot:@"main"]; [self openAll]; });
	After(3.5, ^{ [self shot:@"menu"]; [self closeAll]; [self openEditor]; });
	After(4.5, ^{ [self shot:@"editor"]; [self closeEditor]; });
}

// ---- Play: every choice is written (the game may have written its own while this was open), then the game begins
- (void)play
{
	if (bLeaving) return; bLeaving = YES; [self unpress:Play]; Tick(YES);
	for (DGLItem* I in Items) if (I.kind == KChoice || I.kind == KSlider) DGLauncher::SetInt(I.key, [self get:I]);
	[NSUserDefaults.standardUserDefaults synchronize]; [Pad invalidate]; [Pad release]; Pad = nil; [NSNotificationCenter.defaultCenter removeObserver:self];
	[self.presentingViewController dismissViewControllerAnimated:YES completion:^{ GOpen = false; }];
}
@end

static void Present(int Try)
{
	UIWindow* W = nil;
	for (UIScene* S in UIApplication.sharedApplication.connectedScenes) if ([S isKindOfClass:UIWindowScene.class]) for (UIWindow* X in ((UIWindowScene*)S).windows) if (X.isKeyWindow || !W) W = X;
	UIViewController* Top = W.rootViewController; while (Top.presentedViewController) Top = Top.presentedViewController;
	if (!Top || !Top.viewIfLoaded.window) { if (Try < 200) dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC / 20), dispatch_get_main_queue(), ^{ Present(Try + 1); }); else GOpen = false; return; }
	DGLViewController* L = [DGLViewController new];
	L.modalPresentationStyle = UIModalPresentationOverFullScreen; // Unreal's view stays in the window underneath (full screen would take it out)
	L.modalTransitionStyle = UIModalTransitionStyleCrossDissolve;
	[Top presentViewController:L animated:NO completion:nil];
	if (FParse::Param(FCommandLine::Get(), TEXT("DGLauncherShot"))) [L shots]; // tests: pictures of each screen in Documents
}

void DGLauncher::Show()
{
	if (FParse::Param(FCommandLine::Get(), TEXT("DGNoLauncher"))) return; // tests start the game at once
	GOpen = true; dispatch_async(dispatch_get_main_queue(), ^{ Present(0); });
}
