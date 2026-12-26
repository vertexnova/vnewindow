/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   April 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

#include "uikit_window.h"

#include "uikit_main_sync.h"

#include "common/window_controller.h"
#include "platform/cocoa/cocoa_map_key.h"

#import <UIKit/UIKit.h>
#import <QuartzCore/CAMetalLayer.h>

namespace {

// Points-to-scroll-lines factor for continuous (trackpad) scrolling.
constexpr double kContinuousScrollToLines = 0.1;

#if defined(VNE_PLATFORM_VISIONOS)
// visionOS has no screen to take a size from; the scene replaces this one.
constexpr CGFloat kDefaultWidth = 1280.0;
constexpr CGFloat kDefaultHeight = 720.0;
#endif

double discreteScrollUnit(const CGFloat v) {
    if (v == 0.0) {
        return 0.0;
    }
    return (v > 0.0) ? 1.0 : -1.0;
}

double continuousScrollUnit(const CGFloat v) {
    return static_cast<double>(v) * kContinuousScrollToLines;
}

// UIKeyModifierFlags uses the same shift/ctrl/alt/cmd bits as NSEventModifierFlags.
uint8_t modifiersFromEvent(UIEvent* event) {
    if (event == nil) {
        return 0;
    }
    if (@available(iOS 13.4, *)) {
        return vne::xwin::mapCocoaModifiers(static_cast<unsigned long>(event.modifierFlags));
    }
    return 0;
}

CGRect vneXWinSceneBounds(UIWindowScene* window_scene) {
    if (window_scene == nil) {
        return CGRectZero;
    }
#if defined(VNE_PLATFORM_VISIONOS)
    return window_scene.coordinateSpace.bounds;
#else
    return window_scene.screen.bounds;
#endif
}

UIWindowScene* vneXWinFindWindowScene(UIWindow* window, void* platform_data) {
    if (@available(iOS 13.0, *)) {
        if (platform_data != nullptr) {
            id scene = (__bridge id)platform_data;
            if ([scene isKindOfClass:[UIWindowScene class]]) {
                return static_cast<UIWindowScene*>(scene);
            }
        }
        if (window.windowScene != nil) {
            return window.windowScene;
        }
        for (UIScene* scene in UIApplication.sharedApplication.connectedScenes) {
            if (![scene isKindOfClass:[UIWindowScene class]]) {
                continue;
            }
            if (scene.activationState == UISceneActivationStateForegroundActive
                || scene.activationState == UISceneActivationStateForegroundInactive) {
                return static_cast<UIWindowScene*>(scene);
            }
        }
    }
    return nil;
}

}  // namespace

// ---------------------------------------------------------------------------
// VneXWinUIView - UIView subclass that routes multi-touch / pointer / scroll
//
// Pointer input (hover, secondary/middle button, scroll wheel) only exists when the
// OS delivers indirect pointer events. Info.plist must set
// UIApplicationSupportsIndirectInputEvents, which every sample bundle does.
//
// In the iOS Simulator that is not sufficient: the host mouse is delivered as a plain
// direct touch (UITouchTypeDirect, buttonMask 0) and the wheel produces no event at
// all until "I/O > Input > Send Pointer to Device" is enabled. That toggle is host
// side, session scoped, has no persisted preference, and no guest API can request it,
// so wheel zoom in the Simulator is opt-in by the developer running it. Pinch (which
// the Simulator synthesizes from Option+drag as two real touches) always works and is
// the fallback path.
// ---------------------------------------------------------------------------
@interface VneXWinUIView : UIView <UIGestureRecognizerDelegate> {
    // Active indirect-pointer (mouse) button, so the matching release is emitted on lift.
    vne::events::MouseButton pointer_button_;
    BOOL is_pointer_down_;
    UIPanGestureRecognizer* discrete_scroll_recognizer_;
    UIPanGestureRecognizer* continuous_scroll_recognizer_;
    id app_active_observer_;
}
/** Cleared before the C++ window goes away. */
@property(nonatomic, assign) vne::xwin::UIKitNativeWindow* xwin;
- (void)detachFromWindow;
- (void)reportGeometry;
- (void)activateInputRouting;
- (void)notifyFocus:(BOOL)focused;
- (void)emitScroll:(UIPanGestureRecognizer*)recognizer discrete:(BOOL)discrete;
- (void)onDiscreteScroll:(UIPanGestureRecognizer*)recognizer;
- (void)onContinuousScroll:(UIPanGestureRecognizer*)recognizer;
- (void)handleDisplayScaleTraitChangeFrom:(UITraitCollection*)previous;
#if !defined(VNE_PLATFORM_VISIONOS)
- (void)onHover:(UIHoverGestureRecognizer*)recognizer;
#endif
@end

// Reasserts first-responder status on the Metal view when the window becomes key.
@interface VneXWinUIWindow : UIWindow
@end

@interface VneXWinRootViewController : UIViewController
@end

@implementation VneXWinUIView

+ (Class)layerClass {
    return [CAMetalLayer class];
}

- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        pointer_button_ = vne::events::MouseButton::eLeft;
        is_pointer_down_ = NO;
        discrete_scroll_recognizer_ = nil;
        continuous_scroll_recognizer_ = nil;
        app_active_observer_ = nil;
        self.multipleTouchEnabled = YES;
        self.userInteractionEnabled = YES;

        // Scroll wheel / trackpad scroll -> zoom.
        // UIPanGestureRecognizer has no scrollType, so discrete and continuous each
        // get their own recognizer and mapping. An empty allowedTouchTypes is the
        // documented way to make a pan recognizer scroll-only, so it never steals
        // finger pans. Do not also clamp maximumNumberOfTouches: minimumNumberOfTouches
        // defaults to 1, and a maximum below that leaves the recognizer unable to begin.
        if (@available(iOS 13.4, *)) {
            auto make_scroll_pan = ^(SEL action, UIScrollTypeMask mask) {
              UIPanGestureRecognizer* pan = [[UIPanGestureRecognizer alloc] initWithTarget:self action:action];
              pan.allowedScrollTypesMask = mask;
              pan.allowedTouchTypes = @[];
              pan.cancelsTouchesInView = NO;
              pan.delaysTouchesBegan = NO;
              pan.delaysTouchesEnded = NO;
              pan.delegate = self;
              [self addGestureRecognizer:pan];
              return pan;
            };
            discrete_scroll_recognizer_ = make_scroll_pan(@selector(onDiscreteScroll:), UIScrollTypeMaskDiscrete);
            continuous_scroll_recognizer_ = make_scroll_pan(@selector(onContinuousScroll:), UIScrollTypeMaskContinuous);

#if !defined(VNE_PLATFORM_VISIONOS)
            UIHoverGestureRecognizer* hover = [[UIHoverGestureRecognizer alloc] initWithTarget:self
                                                                                        action:@selector(onHover:)];
            [self addGestureRecognizer:hover];
            [self addInteraction:[[UIPointerInteraction alloc] initWithDelegate:nil]];
#endif
        }

        // No pinch recognizer here on purpose. The simulator synthesizes Option+drag as
        // two real touches, which already reach TouchToMouseConverter in the sample
        // framework and become a scroll there. A recognizer would double the zoom.

        __weak VneXWinUIView* weak_self = self;
        NSNotificationCenter* center = NSNotificationCenter.defaultCenter;
        app_active_observer_ = [center addObserverForName:UIApplicationDidBecomeActiveNotification
                                                   object:nil
                                                    queue:NSOperationQueue.mainQueue
                                               usingBlock:^(NSNotification* note) {
                                                 (void)note;
                                                 [weak_self activateInputRouting];
                                               }];

        if (@available(iOS 17.0, tvOS 17.0, visionOS 1.0, *)) {
            [self registerForTraitChanges:@[ UITraitDisplayScale.class ]
                              withHandler:^(__kindof id<UITraitEnvironment> traitEnvironment,
                                            UITraitCollection* previousTraitCollection) {
                                VneXWinUIView* view = (VneXWinUIView*)traitEnvironment;
                                [view handleDisplayScaleTraitChangeFrom:previousTraitCollection];
                              }];
        }
    }
    return self;
}

- (BOOL)canBecomeFirstResponder {
    return YES;
}

- (void)reportGeometry {
    if (self.xwin == nullptr) {
        return;
    }
    const CGSize size = self.bounds.size;
    CGFloat scale = self.traitCollection.displayScale;
    if (scale <= 0.0) {
        scale = self.contentScaleFactor;
    }
    vne::xwin::WindowController& controller = self.xwin->controller();
    controller.notifyScale(static_cast<float>(scale));
    controller.notifyResize({static_cast<uint32_t>(size.width), static_cast<uint32_t>(size.height)},
                            {static_cast<uint32_t>(size.width * scale), static_cast<uint32_t>(size.height * scale)});
}

// Rotation, iPad split view / Stage Manager and keyboard-driven resizes all land here and nowhere
// else.
- (void)layoutSubviews {
    [super layoutSubviews];
    [self reportGeometry];
}

- (void)safeAreaInsetsDidChange {
    [super safeAreaInsetsDidChange];
    if (self.xwin == nullptr) {
        return;
    }
    const UIEdgeInsets insets = self.safeAreaInsets;
    self.xwin->controller().notifySafeArea(static_cast<float>(insets.top),
                                           static_cast<float>(insets.left),
                                           static_cast<float>(insets.bottom),
                                           static_cast<float>(insets.right));
}

- (void)handleDisplayScaleTraitChangeFrom:(UITraitCollection*)previous {
    (void)previous;
    [self reportGeometry];
}

#if defined(__IPHONE_OS_VERSION_MIN_REQUIRED) && (__IPHONE_OS_VERSION_MIN_REQUIRED < 170000)
- (void)traitCollectionDidChange:(UITraitCollection*)previous {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-implementations"
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    [super traitCollectionDidChange:previous];
#pragma clang diagnostic pop
    if (@available(iOS 17.0, tvOS 17.0, visionOS 1.0, *)) {
        return;
    }
    [self handleDisplayScaleTraitChangeFrom:previous];
}
#endif

- (void)didMoveToWindow {
    [super didMoveToWindow];
    if (self.window != nil) {
        [self activateInputRouting];
    }
}

- (void)activateInputRouting {
    [self becomeFirstResponder];
}

- (void)notifyFocus:(BOOL)focused {
    if (self.xwin != nullptr) {
        self.xwin->controller().notifyFocus(focused == YES);
    }
}

- (BOOL)gestureRecognizer:(UIGestureRecognizer*)a
    shouldRecognizeSimultaneouslyWithGestureRecognizer:(UIGestureRecognizer*)b {
    (void)a;
    (void)b;
    return YES;
}

#if !defined(VNE_PLATFORM_VISIONOS)
- (void)onHover:(UIHoverGestureRecognizer*)recognizer {
    if (self.xwin == nullptr) {
        return;
    }
    const CGPoint p = [recognizer locationInView:self];
    self.xwin->controller().dispatchMouseMove(p.x, p.y, 0);
}
#endif

- (void)detachFromWindow {
    self.xwin = nullptr;
    if (app_active_observer_ != nil) {
        [NSNotificationCenter.defaultCenter removeObserver:app_active_observer_];
        app_active_observer_ = nil;
    }
}

// UIEventButtonMaskForButtonNumber(n) expands to (1 << (n - 1)), so button 2 is the
// same bit as UIEventButtonMaskSecondary. Middle is button 3. Test the higher button
// first so a chorded press reports middle instead of falling through to right.
- (vne::events::MouseButton)buttonFromEvent:(UIEvent*)event {
    vne::events::MouseButton button = vne::events::MouseButton::eLeft;
    if (@available(iOS 13.4, *)) {
        if (event != nil) {
            const UIEventButtonMask mask = event.buttonMask;
            if ((mask & UIEventButtonMaskForButtonNumber(3)) != 0) {
                button = vne::events::MouseButton::eMiddle;
            } else if ((mask & UIEventButtonMaskSecondary) != 0) {
                button = vne::events::MouseButton::eRight;
            }
        }
    }
    return button;
}

- (void)deliverPointer:(CGPoint)p phase:(vne::xwin::TouchPhase)phase event:(UIEvent*)event {
    const double x = static_cast<double>(p.x);
    const double y = static_cast<double>(p.y);
    const vne::events::MouseButton button = [self buttonFromEvent:event];
    const uint8_t modifiers = modifiersFromEvent(event);

    if (self.xwin == nullptr) {
        return;
    }
    vne::xwin::WindowController& controller = self.xwin->controller();
    switch (phase) {
        case vne::xwin::TouchPhase::eDown:
            pointer_button_ = button;
            is_pointer_down_ = YES;
            controller.dispatchMouseMove(x, y, modifiers);
            controller.dispatchMouseButton(button, true, x, y, modifiers);
            break;
        case vne::xwin::TouchPhase::eMove:
            controller.dispatchMouseMove(x, y, modifiers);
            break;
        case vne::xwin::TouchPhase::eUp:
            controller.dispatchMouseMove(x, y, modifiers);
            if (is_pointer_down_) {
                controller.dispatchMouseButton(pointer_button_, false, x, y, modifiers);
                is_pointer_down_ = NO;
            }
            break;
    }
}

- (void)deliverTouches:(NSSet<UITouch*>*)touches phase:(vne::xwin::TouchPhase)phase event:(UIEvent*)event {
    if (self.xwin == nullptr) {
        return;
    }
    NSUInteger button_mask = 0;
    if (@available(iOS 13.4, *)) {
        if (event != nil) {
            button_mask = static_cast<NSUInteger>(event.buttonMask);
        }
    }
    for (UITouch* touch in touches) {
        const CGPoint p = [touch locationInView:self];
        // Mouse / trackpad: emit real mouse events (left/right/middle) so CameraLayer
        // does not need TouchToMouseConverter. Real fingers stay as touch events.
        if (@available(iOS 13.4, *)) {
            if (touch.type == UITouchTypeIndirectPointer) {
                [self deliverPointer:p phase:phase event:event];
                continue;
            }
            // iPhone Simulator often reports the mouse as Direct. Still honor buttonMask.
            const NSUInteger non_primary_buttons =
                static_cast<NSUInteger>(UIEventButtonMaskSecondary | UIEventButtonMaskForButtonNumber(3));
            if ((button_mask & non_primary_buttons) != 0) {
                [self deliverPointer:p phase:phase event:event];
                continue;
            }
        }
        // Stable per-touch identity for the lifetime of the gesture. Bridge to void*
        // first: bitmasking an Objective-C pointer directly is diagnosed.
        const auto touch_key = reinterpret_cast<uintptr_t>((__bridge const void*)touch);
        const uint32_t touch_id = static_cast<uint32_t>(touch_key & 0xFFFFFFFFu);
        self.xwin->controller().dispatchTouch(touch_id,
                                              static_cast<double>(p.x),
                                              static_cast<double>(p.y),
                                              phase,
                                              modifiersFromEvent(event));
    }
}

- (void)emitScroll:(UIPanGestureRecognizer*)recognizer discrete:(BOOL)discrete {
    if (self.xwin == nullptr) {
        return;
    }
    const UIGestureRecognizerState state = recognizer.state;
    const CGPoint loc = [recognizer locationInView:self];
    const CGPoint t = [recognizer translationInView:self];
    if (state != UIGestureRecognizerStateBegan && state != UIGestureRecognizerStateChanged) {
        return;
    }

    // Hover does not move the tracked cursor; update before zoom so hit-tests work.
    self.xwin->controller().dispatchMouseMove(loc.x, loc.y, 0);
    [recognizer setTranslation:CGPointZero inView:self];
    if (t.x == 0.0 && t.y == 0.0) {
        return;
    }

    // Scroll lines: positive scroll_y zooms in. Discrete wheel: one line per
    // non-zero sample (one notch). Continuous trackpad: scale translation; the
    // mapping is monotonic in |t| and does not promote small chunks to a notch.
    const double dx = discrete ? discreteScrollUnit(t.x) : continuousScrollUnit(t.x);
    const double dy = discrete ? discreteScrollUnit(-t.y) : continuousScrollUnit(-t.y);
    self.xwin->controller().dispatchScroll(static_cast<float>(dx), static_cast<float>(dy), loc.x, loc.y, 0);
}

- (void)onDiscreteScroll:(UIPanGestureRecognizer*)recognizer {
    [self emitScroll:recognizer discrete:YES];
}

- (void)onContinuousScroll:(UIPanGestureRecognizer*)recognizer {
    [self emitScroll:recognizer discrete:NO];
}

- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self deliverTouches:touches phase:vne::xwin::TouchPhase::eDown event:event];
}
- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self deliverTouches:touches phase:vne::xwin::TouchPhase::eMove event:event];
}
- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self deliverTouches:touches phase:vne::xwin::TouchPhase::eUp event:event];
}
- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self deliverTouches:touches phase:vne::xwin::TouchPhase::eUp event:event];
}

@end

@implementation VneXWinUIWindow
- (void)becomeKeyWindow {
    [super becomeKeyWindow];
    if ([self.rootViewController.view isKindOfClass:[VneXWinUIView class]]) {
        VneXWinUIView* v = static_cast<VneXWinUIView*>(self.rootViewController.view);
        [v activateInputRouting];
        [v notifyFocus:YES];
    }
}

- (void)resignKeyWindow {
    [super resignKeyWindow];
    if ([self.rootViewController.view isKindOfClass:[VneXWinUIView class]]) {
        [static_cast<VneXWinUIView*>(self.rootViewController.view) notifyFocus:NO];
    }
}

@end

@implementation VneXWinRootViewController
- (void)viewDidAppear:(BOOL)animated {
    [super viewDidAppear:animated];
    if ([self.view isKindOfClass:[VneXWinUIView class]]) {
        [static_cast<VneXWinUIView*>(self.view) activateInputRouting];
    }
}

- (BOOL)prefersStatusBarHidden {
    return YES;
}
@end

// ---------------------------------------------------------------------------
namespace vne::xwin {

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

UIKitNativeWindow::UIKitNativeWindow(WindowController& controller) noexcept
    : controller_(controller) {}

UIKitNativeWindow::~UIKitNativeWindow() {
    destroy();
}

bool UIKitNativeWindow::create(const WindowDescriptor& descriptor, std::string& /*error*/) {
    void* platform_data = descriptor.platform_data;
    uikitRunOnMainSync(^{
      VneXWinUIWindow* window = nil;
      UIWindowScene* window_scene = nil;
      if (@available(iOS 13.0, *)) {
          window_scene = vneXWinFindWindowScene(nil, platform_data);
          if (window_scene != nil) {
              window = [[VneXWinUIWindow alloc] initWithWindowScene:window_scene];
          }
      }
      if (window == nil) {
#if defined(VNE_PLATFORM_VISIONOS)
          window = [[VneXWinUIWindow alloc] initWithFrame:CGRectMake(0, 0, kDefaultWidth, kDefaultHeight)];
#else
          window = [[VneXWinUIWindow alloc] initWithFrame:UIScreen.mainScreen.bounds];
#endif
      }

      CGRect bounds = window.bounds;
      if (window_scene != nil) {
          bounds = vneXWinSceneBounds(window_scene);
      }

      // The Metal view is the root view, so UIKit always sizes it to the window, and scroll pans
      // and HID input land on it rather than on a covered child. descriptor.size cannot hold.
      VneXWinRootViewController* controller = [[VneXWinRootViewController alloc] init];
      VneXWinUIView* view = [[VneXWinUIView alloc] initWithFrame:bounds];
      view.xwin = this;
      view.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
      controller.view = view;
      window.rootViewController = controller;
      view.frame = window.bounds;

      ui_view_ = (__bridge_retained void*)view;
      ui_window_ = (__bridge_retained void*)window;

      controller_.notifyMode(WindowMode::eFullscreen);  // an app's window always covers its scene
      [view reportGeometry];
    });
    return true;
}

void UIKitNativeWindow::destroy() {
    if (ui_window_ == nullptr) {
        return;
    }
    uikitRunOnMainSync(^{
      VneXWinUIView* view = (__bridge_transfer VneXWinUIView*)ui_view_;
      ui_view_ = nullptr;
      [view detachFromWindow];
      [view removeFromSuperview];
      UIWindow* window = (__bridge_transfer UIWindow*)ui_window_;
      ui_window_ = nullptr;
      window.hidden = YES;
      window.rootViewController = nil;
    });
}

void UIKitNativeWindow::show() {
    uikitRunOnMainSync(^{
      [(__bridge UIWindow*)ui_window_ makeKeyAndVisible];
    });
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

NativeWindowHandle UIKitNativeWindow::nativeHandle() const {
    NativeWindowHandle handle{};
    handle.api = WindowAPI::eIosUikitWindow;
    handle.ui_view = ui_view_;
    handle.ui_window = ui_window_;
    if (ui_view_ != nullptr) {
        handle.ca_layer = (__bridge void*)((__bridge UIView*)ui_view_).layer;
    }
    return handle;
}

}  // namespace vne::xwin
