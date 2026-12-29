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

#include "cocoa_window.h"

#include "common/window_controller.h"

#include "vertexnova/xwin/input_mapping.h"

#import <Cocoa/Cocoa.h>

#include <algorithm>

namespace {

/** Seconds between redraws while the user holds a live resize still. */
constexpr NSTimeInterval kLiveResizeInterval = 1.0 / 60.0;
/** Trackpad movement that counts as one notch of a wheel. */
constexpr double kPointsPerNotch = 10.0;

uint8_t modifiersOf(const vne::xwin::CocoaNativeWindow& window, NSEvent* event) {
    return window.controller().mapModifiers(static_cast<uint64_t>(event.modifierFlags));
}

void emitKey(const vne::xwin::CocoaNativeWindow& window, NSEvent* event, bool pressed) {
    vne::xwin::WindowController& controller = window.controller();
    controller.dispatchKey(controller.mapKey(vne::xwin::packCocoaNativeKey(event.keyCode)),
                           pressed,
                           modifiersOf(window, event));
}

/** The device-dependent modifier bit of one physical key, so left and right are told apart. */
NSUInteger modifierBit(unsigned short key_code) {
    switch (key_code) {
        case 0x38:
            return 0x00000002;  // left shift
        case 0x3C:
            return 0x00000004;  // right shift
        case 0x3B:
            return 0x00000001;  // left control
        case 0x3E:
            return 0x00002000;  // right control
        case 0x3A:
            return 0x00000020;  // left option
        case 0x3D:
            return 0x00000040;  // right option
        case 0x37:
            return 0x00000008;  // left command
        case 0x36:
            return 0x00000010;  // right command
        default:
            return 0;
    }
}

NSCursor* invisibleCursor() {
    static NSCursor* cursor = [[NSCursor alloc] initWithImage:[[NSImage alloc] initWithSize:NSMakeSize(16, 16)]
                                                      hotSpot:NSZeroPoint];
    return cursor;
}

CGFloat primaryScreenHeight() {
    return NSScreen.screens.firstObject.frame.size.height;  // zero without a screen
}

}  // namespace

// -------------------------------------------------------------------------------------------------
// The content view: keyboard, mouse and text
// -------------------------------------------------------------------------------------------------

@interface VneXWinView : NSView <NSTextInputClient>
/** Cleared before the C++ window goes away. */
@property(nonatomic, assign) vne::xwin::CocoaNativeWindow* xwin;
@end

@implementation VneXWinView

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        // Movement also without a button held.
        [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect
                                                           options:NSTrackingMouseMoved | NSTrackingActiveInKeyWindow
                                                                   | NSTrackingInVisibleRect
                                                             owner:self
                                                          userInfo:nil]];
    }
    return self;
}

- (BOOL)acceptsFirstResponder {
    return YES;
}
- (BOOL)acceptsFirstMouse:(NSEvent*)event {
    (void)event;
    return YES;
}
- (BOOL)isFlipped {
    return YES;  // top-left origin, as on other platforms
}

- (void)resetCursorRects {
    // Applies only over this view, unlike [NSCursor hide], which counts for the whole application.
    if (self.xwin != nullptr && self.xwin->cursor() != vne::xwin::WindowCursor::eNormal) {
        [self addCursorRect:self.bounds cursor:invisibleCursor()];
    } else {
        [super resetCursorRects];
    }
}

- (void)keyDown:(NSEvent*)event {
    if (self.xwin == nullptr) {
        return;
    }
    emitKey(*self.xwin, event, true);
    // Through AppKit's text system, so insertText: sees layouts, dead keys and Option symbols.
    [self interpretKeyEvents:@[ event ]];
}

- (void)keyUp:(NSEvent*)event {
    if (self.xwin != nullptr) {
        emitKey(*self.xwin, event, false);
    }
}

- (void)flagsChanged:(NSEvent*)event {
    const NSUInteger bit = modifierBit(event.keyCode);
    if (self.xwin != nullptr && bit != 0) {
        emitKey(*self.xwin, event, (event.modifierFlags & bit) != 0);
    }
}

- (void)emitMouse:(NSEvent*)event pressed:(BOOL)pressed {
    if (self.xwin == nullptr) {
        return;
    }
    vne::xwin::WindowController& controller = self.xwin->controller();
    const NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
    controller.dispatchMouseButton(
        controller.mapButton(vne::xwin::packCocoaNativeMouse(static_cast<uint16_t>(event.buttonNumber))),
        pressed,
        point.x,
        point.y,
        modifiersOf(*self.xwin, event));
}

- (void)mouseDown:(NSEvent*)event {
    [self emitMouse:event pressed:YES];
}
- (void)mouseUp:(NSEvent*)event {
    [self emitMouse:event pressed:NO];
}
- (void)rightMouseDown:(NSEvent*)event {
    [self emitMouse:event pressed:YES];
}
- (void)rightMouseUp:(NSEvent*)event {
    [self emitMouse:event pressed:NO];
}
- (void)otherMouseDown:(NSEvent*)event {
    [self emitMouse:event pressed:YES];
}
- (void)otherMouseUp:(NSEvent*)event {
    [self emitMouse:event pressed:NO];
}

- (void)mouseMoved:(NSEvent*)event {
    if (self.xwin == nullptr) {
        return;
    }
    const NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
    self.xwin->pointerMoved(point.x, point.y, event.deltaX, event.deltaY, modifiersOf(*self.xwin, event));
}
- (void)mouseDragged:(NSEvent*)event {
    [self mouseMoved:event];
}
- (void)rightMouseDragged:(NSEvent*)event {
    [self mouseMoved:event];
}
- (void)otherMouseDragged:(NSEvent*)event {
    [self mouseMoved:event];
}

- (void)scrollWheel:(NSEvent*)event {
    if (self.xwin == nullptr) {
        return;
    }
    // Trackpads report points, wheels report notches.
    const double per_notch = event.hasPreciseScrollingDeltas ? kPointsPerNotch : 1.0;
    const NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
    self.xwin->controller().dispatchScroll(static_cast<float>(event.scrollingDeltaX / per_notch),
                                           static_cast<float>(event.scrollingDeltaY / per_notch),
                                           point.x,
                                           point.y,
                                           modifiersOf(*self.xwin, event));
}

// NSTextInputClient: only committed text is reported, so there is no marked text.
- (BOOL)hasMarkedText {
    return NO;
}
- (NSRange)markedRange {
    return NSMakeRange(NSNotFound, 0);
}
- (NSRange)selectedRange {
    return NSMakeRange(NSNotFound, 0);
}
- (void)setMarkedText:(id)string selectedRange:(NSRange)selected replacementRange:(NSRange)replacement {
    (void)string;
    (void)selected;
    (void)replacement;
}
- (void)unmarkText {
}
- (NSArray<NSAttributedStringKey>*)validAttributesForMarkedText {
    return @[];
}
- (NSAttributedString*)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actual {
    (void)range;
    (void)actual;
    return nil;
}
- (NSUInteger)characterIndexForPoint:(NSPoint)point {
    (void)point;
    return NSNotFound;
}
- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actual {
    (void)range;
    (void)actual;
    return NSZeroRect;
}
- (void)insertText:(id)string replacementRange:(NSRange)replacement {
    (void)replacement;
    if (self.xwin == nullptr) {
        return;
    }
    NSString* text = [string isKindOfClass:[NSAttributedString class]]
                         ? [static_cast<NSAttributedString*>(string) string]
                         : static_cast<NSString*>(string);
    self.xwin->controller().dispatchText(text.UTF8String);
}
- (void)doCommandBySelector:(SEL)selector {
    (void)selector;  // no beep for keys that are not text
}

@end

// -------------------------------------------------------------------------------------------------
// The window: AppKit refuses key status to borderless windows, which would leave borderless mode
// without a keyboard, and no way to press the key that leaves it.
// -------------------------------------------------------------------------------------------------

@interface VneXWinWindow : NSWindow
@end

@implementation VneXWinWindow
- (BOOL)canBecomeKeyWindow {
    return YES;
}
- (BOOL)canBecomeMainWindow {
    return YES;
}
@end

// -------------------------------------------------------------------------------------------------
// Window events
// -------------------------------------------------------------------------------------------------

@interface VneXWinWindowDelegate : NSObject <NSWindowDelegate>
@property(nonatomic, assign) vne::xwin::CocoaNativeWindow* xwin;
- (void)stopLiveResizeTimer;
@end

@implementation VneXWinWindowDelegate {
    /** Fires at display rate while the user holds a live resize still. */
    NSTimer* live_resize_timer_;
}

- (void)stopLiveResizeTimer {
    [live_resize_timer_ invalidate];
    live_resize_timer_ = nil;
}

- (void)dealloc {
    [self stopLiveResizeTimer];
}

- (BOOL)windowShouldClose:(NSWindow*)sender {
    (void)sender;
    if (self.xwin != nullptr) {
        self.xwin->controller().requestClose();
    }
    return NO;  // the window stays until the application removes it
}

- (void)windowDidResize:(NSNotification*)notification {
    if (self.xwin == nullptr) {
        return;
    }
    self.xwin->reportGeometry();
    // The application's loop is parked inside AppKit's tracking loop during a drag.
    NSWindow* window = notification.object;
    if (window.inLiveResize && self.xwin != nullptr) {
        self.xwin->controller().liveResizeTick();
    }
}

- (void)windowWillStartLiveResize:(NSNotification*)notification {
    (void)notification;
    [self stopLiveResizeTimer];
    __weak VneXWinWindowDelegate* weak_self = self;
    live_resize_timer_ = [NSTimer timerWithTimeInterval:kLiveResizeInterval
                                                repeats:YES
                                                  block:^(NSTimer* timer) {
                                                    (void)timer;
                                                    VneXWinWindowDelegate* strong_self = weak_self;
                                                    if (strong_self.xwin != nullptr) {
                                                        strong_self.xwin->controller().liveResizeTick();
                                                    }
                                                  }];
    // Common modes include the event tracking mode the drag runs in.
    [[NSRunLoop mainRunLoop] addTimer:live_resize_timer_ forMode:NSRunLoopCommonModes];
}

- (void)windowDidEndLiveResize:(NSNotification*)notification {
    (void)notification;
    [self stopLiveResizeTimer];
}

- (void)windowDidBecomeKey:(NSNotification*)notification {
    (void)notification;
    if (self.xwin != nullptr) {
        self.xwin->focusChanged(true);
    }
}

- (void)windowDidResignKey:(NSNotification*)notification {
    (void)notification;
    if (self.xwin != nullptr) {
        self.xwin->focusChanged(false);
    }
}

- (void)windowDidMiniaturize:(NSNotification*)notification {
    (void)notification;
    if (self.xwin != nullptr) {
        self.xwin->controller().notifyMinimized(true);
    }
}

- (void)windowDidDeminiaturize:(NSNotification*)notification {
    (void)notification;
    if (self.xwin != nullptr) {
        self.xwin->controller().notifyMinimized(false);
    }
}

- (void)windowDidMove:(NSNotification*)notification {
    (void)notification;
    if (self.xwin != nullptr) {
        self.xwin->reportPosition();
    }
}

- (void)windowDidChangeBackingProperties:(NSNotification*)notification {
    (void)notification;
    if (self.xwin != nullptr) {
        self.xwin->reportGeometry();
    }
}

- (void)windowDidEnterFullScreen:(NSNotification*)notification {
    (void)notification;
    if (self.xwin != nullptr) {
        self.xwin->fullscreenChanged(true);
    }
}

- (void)windowDidExitFullScreen:(NSNotification*)notification {
    (void)notification;
    if (self.xwin != nullptr) {
        self.xwin->fullscreenChanged(false);
    }
}

- (void)windowDidFailToEnterFullScreen:(NSWindow*)window {
    (void)window;
    if (self.xwin != nullptr) {
        self.xwin->fullscreenFailed();
    }
}

- (void)windowDidFailToExitFullScreen:(NSWindow*)window {
    (void)window;
    if (self.xwin != nullptr) {
        self.xwin->fullscreenFailed();
    }
}

@end

namespace vne::xwin {
namespace {

NSWindow* windowOf(void* pointer) {
    return (__bridge NSWindow*)pointer;
}

NSScreen* screenFor(NSWindow* window, uint32_t monitor) {
    NSArray<NSScreen*>* screens = NSScreen.screens;
    if (monitor < screens.count) {
        return screens[monitor];
    }
    return window.screen != nil ? window.screen : NSScreen.mainScreen;
}

}  // namespace

// -------------------------------------------------------------------------------------------------
// Events
// -------------------------------------------------------------------------------------------------

void CocoaNativeWindow::reportGeometry() {
    if (ns_window_ == nullptr) {
        return;
    }
    NSWindow* window = windowOf(ns_window_);
    NSView* view = (__bridge NSView*)ns_view_;
    const NSRect bounds = view.bounds;
    const NSRect pixels = [view convertRectToBacking:bounds];
    if (!is_covering_ && !is_fullscreen_) {
        controller_.notifyMode(window.zoomed ? WindowMode::eMaximized : WindowMode::eWindowed);
    }
    controller_.notifyScale(static_cast<float>(window.backingScaleFactor));
    controller_.notifyResize({static_cast<uint32_t>(bounds.size.width), static_cast<uint32_t>(bounds.size.height)},
                             {static_cast<uint32_t>(pixels.size.width), static_cast<uint32_t>(pixels.size.height)});
}

void CocoaNativeWindow::reportPosition() {
    if (ns_window_ == nullptr) {
        return;
    }
    const NSRect frame = windowOf(ns_window_).frame;
    controller_.notifyMove(
        {static_cast<int32_t>(frame.origin.x), static_cast<int32_t>(primaryScreenHeight() - NSMaxY(frame))});
}

void CocoaNativeWindow::focusChanged(bool focused) {
    is_key_ = focused;
    if (focused) {
        reassertInputRouting();
    }
    updateCursorAssociation();
    controller_.notifyFocus(focused);
}

void CocoaNativeWindow::fullscreenChanged(bool fullscreen) {
    is_fullscreen_ = fullscreen;
    is_transitioning_ = false;
    // The content view moved to another window; without this key events stop arriving.
    reassertInputRouting();
    controller_.notifyMode(fullscreen ? WindowMode::eFullscreen : WindowMode::eWindowed);
    reportGeometry();
    if (has_pending_mode_) {
        has_pending_mode_ = false;
        applyMode(pending_mode_, pending_monitor_);
    }
}

void CocoaNativeWindow::fullscreenFailed() {
    // Whatever was waiting for the transition is dropped: retrying could fail the same way forever.
    is_transitioning_ = false;
    has_pending_mode_ = false;
    controller_.notifyMode(is_fullscreen_ ? WindowMode::eFullscreen : WindowMode::eWindowed);
    reportGeometry();
}

void CocoaNativeWindow::pointerMoved(double x, double y, double delta_x, double delta_y, uint8_t modifiers) {
    if (!is_pointer_locked_) {
        controller_.dispatchMouseMove(x, y, modifiers);
    } else if (should_skip_delta_) {
        should_skip_delta_ = false;
    } else {
        controller_.dispatchMouseDelta(delta_x, delta_y, modifiers);
    }
}

void CocoaNativeWindow::reassertInputRouting() {
    if (ns_window_ == nullptr) {
        return;
    }
    NSWindow* window = windowOf(ns_window_);
    NSView* view = (__bridge NSView*)ns_view_;
    if (window.firstResponder != view) {
        [window makeFirstResponder:view];
    }
}

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

CocoaNativeWindow::CocoaNativeWindow(WindowController& controller) noexcept
    : controller_(controller) {}

CocoaNativeWindow::~CocoaNativeWindow() {
    destroy();
}

bool CocoaNativeWindow::create(const WindowDescriptor& descriptor, std::string& error) {
    const NSRect content = NSMakeRect(0.0, 0.0, descriptor.size.width, descriptor.size.height);
    const NSWindowStyleMask style = descriptor.decorated
                                        ? NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                              | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable
                                        : NSWindowStyleMaskBorderless | NSWindowStyleMaskMiniaturizable;
    NSWindow* window = [[VneXWinWindow alloc] initWithContentRect:content
                                                        styleMask:style
                                                          backing:NSBackingStoreBuffered
                                                            defer:NO];
    if (window == nil) {
        error = "NSWindow could not be created.";
        return false;
    }
    window.releasedWhenClosed = NO;  // ARC owns it; YES would release it a second time on close
    window.collectionBehavior |= NSWindowCollectionBehaviorFullScreenPrimary;
    NSString* title = [NSString stringWithUTF8String:descriptor.title.c_str()];
    window.title = title != nil ? title : @"";
    if (descriptor.transparent) {
        window.opaque = NO;
        window.backgroundColor = NSColor.clearColor;
    }
    [window setFrameTopLeftPoint:NSMakePoint(descriptor.position.x, primaryScreenHeight() - descriptor.position.y)];

    VneXWinView* view = [[VneXWinView alloc] initWithFrame:content];
    view.xwin = this;
    window.contentView = view;
    [window makeFirstResponder:view];

    VneXWinWindowDelegate* delegate = [[VneXWinWindowDelegate alloc] init];
    delegate.xwin = this;
    window.delegate = delegate;

    ns_window_ = (__bridge_retained void*)window;
    ns_view_ = (__bridge void*)view;
    ns_delegate_ = (__bridge_retained void*)delegate;
    should_focus_on_show_ = descriptor.focused;

    reportGeometry();
    reportPosition();
    return true;
}

void CocoaNativeWindow::destroy() {
    if (ns_window_ == nullptr) {
        return;
    }
    cursor_ = WindowCursor::eNormal;
    updateCursorAssociation();

    // Cut every way back into this object before releasing anything.
    VneXWinWindowDelegate* delegate = (__bridge_transfer VneXWinWindowDelegate*)ns_delegate_;
    ns_delegate_ = nullptr;
    [delegate stopLiveResizeTimer];
    delegate.xwin = nullptr;
    ((__bridge VneXWinView*)ns_view_).xwin = nullptr;
    ns_view_ = nullptr;

    NSWindow* window = (__bridge_transfer NSWindow*)ns_window_;
    ns_window_ = nullptr;
    window.delegate = nil;
    [window close];
}

void CocoaNativeWindow::show() {
    NSWindow* window = windowOf(ns_window_);
    if (should_focus_on_show_) {
        [window makeKeyAndOrderFront:nil];
        [NSApp activateIgnoringOtherApps:YES];
    } else {
        [window orderFront:nil];
    }
    should_focus_on_show_ = true;
    if (has_pending_mode_) {
        has_pending_mode_ = false;
        applyMode(pending_mode_, pending_monitor_);
    }
}

void CocoaNativeWindow::hide() {
    [windowOf(ns_window_) orderOut:nil];
}

// -------------------------------------------------------------------------------------------------
// Setters
// -------------------------------------------------------------------------------------------------

void CocoaNativeWindow::setTitle(const std::string& utf8_title) {
    NSString* title = [NSString stringWithUTF8String:utf8_title.c_str()];
    windowOf(ns_window_).title = title != nil ? title : @"";
}

void CocoaNativeWindow::setMode(WindowMode mode, uint32_t monitor) {
    // Fullscreen needs a window on screen, and cannot be changed while AppKit animates.
    const bool waits = is_transitioning_ || (mode == WindowMode::eFullscreen && !windowOf(ns_window_).visible);
    has_pending_mode_ = waits;
    if (waits) {
        pending_mode_ = mode;
        pending_monitor_ = monitor;
        return;
    }
    applyMode(mode, monitor);
}

void CocoaNativeWindow::applyMode(WindowMode mode, uint32_t monitor) {
    NSWindow* window = windowOf(ns_window_);
    if (is_fullscreen_) {
        if (mode == WindowMode::eFullscreen) {
            return;
        }
        // Leaving takes a while; the requested mode is applied when it is done.
        has_pending_mode_ = mode != WindowMode::eWindowed;
        pending_mode_ = mode;
        pending_monitor_ = monitor;
        is_transitioning_ = true;
        [window toggleFullScreen:nil];
        return;
    }
    if (mode == WindowMode::eFullscreen) {
        uncover();
        NSScreen* screen = screenFor(window, monitor);
        if (screen != window.screen) {
            [window setFrameOrigin:screen.visibleFrame.origin];
        }
        is_transitioning_ = true;
        [window toggleFullScreen:nil];  // reported by windowDidEnterFullScreen:
        return;
    }
    if (mode == WindowMode::eBorderless) {
        cover(monitor);
        controller_.notifyMode(mode);
        return;
    }
    uncover();
    if (window.zoomed != (mode == WindowMode::eMaximized)) {
        [window zoom:nil];
    }
    controller_.notifyMode(mode);
}

void CocoaNativeWindow::cover(uint32_t monitor) {
    NSWindow* window = windowOf(ns_window_);
    NSScreen* screen = screenFor(window, monitor);
    if (!is_covering_) {
        is_covering_ = true;
        saved_style_ = static_cast<uint64_t>(window.styleMask);
        const NSRect frame = window.frame;
        saved_frame_ = {frame.origin.x, frame.origin.y, frame.size.width, frame.size.height};
    }
    window.styleMask = NSWindowStyleMaskBorderless | NSWindowStyleMaskMiniaturizable;
    [window setFrame:screen.frame display:YES];
    reassertInputRouting();
}

void CocoaNativeWindow::uncover() {
    if (!is_covering_) {
        return;
    }
    is_covering_ = false;
    NSWindow* window = windowOf(ns_window_);
    window.styleMask = static_cast<NSWindowStyleMask>(saved_style_);
    [window setFrame:NSMakeRect(saved_frame_[0], saved_frame_[1], saved_frame_[2], saved_frame_[3]) display:YES];
    reassertInputRouting();
}

void CocoaNativeWindow::setPosition(int32_t x, int32_t y) {
    if (!is_covering_ && !is_fullscreen_) {
        [windowOf(ns_window_) setFrameTopLeftPoint:NSMakePoint(x, primaryScreenHeight() - y)];
        reportPosition();
    }
}

void CocoaNativeWindow::setSize(uint32_t width, uint32_t height) {
    if (is_covering_ || is_fullscreen_) {
        return;
    }
    NSWindow* window = windowOf(ns_window_);
    const NSRect wanted = [window frameRectForContentRect:NSMakeRect(0.0, 0.0, width, height)];
    NSRect frame = window.frame;
    frame.origin.y = NSMaxY(frame) - wanted.size.height;  // the top-left corner stays put
    frame.size = wanted.size;
    [window setFrame:frame display:YES];
}

void CocoaNativeWindow::setLimits(const WindowLimits& limits) {
    NSWindow* window = windowOf(ns_window_);
    window.contentMinSize =
        limits.has_min_size ? NSMakeSize(limits.min_size.width, limits.min_size.height) : NSMakeSize(0.0, 0.0);
    window.contentMaxSize = limits.has_max_size ? NSMakeSize(limits.max_size.width, limits.max_size.height)
                                                : NSMakeSize(CGFLOAT_MAX, CGFLOAT_MAX);
    // AppKit only enforces limits on the user's resizing.
    WindowSize size = controller_.size();
    if (limits.has_min_size) {
        size = {std::max(size.width, limits.min_size.width), std::max(size.height, limits.min_size.height)};
    }
    if (limits.has_max_size) {
        size = {std::min(size.width, limits.max_size.width), std::min(size.height, limits.max_size.height)};
    }
    if (size != controller_.size()) {
        setSize(size.width, size.height);
    }
}

void CocoaNativeWindow::setResizable(bool enabled) {
    NSWindow* window = windowOf(ns_window_);
    const auto current = is_covering_ ? static_cast<NSWindowStyleMask>(saved_style_) : window.styleMask;
    if ((current & NSWindowStyleMaskTitled) == 0) {
        return;  // undecorated windows have no frame to drag
    }
    const NSWindowStyleMask wanted =
        enabled ? (current | NSWindowStyleMaskResizable) : (current & ~NSWindowStyleMaskResizable);
    if (is_covering_) {
        saved_style_ = static_cast<uint64_t>(wanted);
    } else {
        window.styleMask = wanted;
        reassertInputRouting();
    }
}

void CocoaNativeWindow::setAlwaysOnTop(bool enabled) {
    windowOf(ns_window_).level = enabled ? NSFloatingWindowLevel : NSNormalWindowLevel;
}

void CocoaNativeWindow::setCursor(WindowCursor cursor) {
    cursor_ = cursor;
    updateCursorAssociation();
    [windowOf(ns_window_) invalidateCursorRectsForView:(__bridge NSView*)ns_view_];
}

/** The pointer is held still only while a window that disabled it has the keyboard. */
void CocoaNativeWindow::updateCursorAssociation() {
    const bool lock = cursor_ == WindowCursor::eDisabled && is_key_;
    if (lock == is_pointer_locked_) {
        return;
    }
    is_pointer_locked_ = lock;
    should_skip_delta_ = false;
    if (lock && ns_window_ != nullptr) {
        // It has to be over the window, where the invisible cursor applies.
        NSWindow* window = windowOf(ns_window_);
        const NSRect content = [window contentRectForFrameRect:window.frame];
        const NSPoint pointer = NSEvent.mouseLocation;
        if (!NSPointInRect(pointer, content)) {
            saved_pointer_ = {pointer.x, primaryScreenHeight() - pointer.y};
            should_restore_pointer_ = true;
            should_skip_delta_ = true;
            CGWarpMouseCursorPosition(CGPointMake(NSMidX(content), primaryScreenHeight() - NSMidY(content)));
        }
    } else if (should_restore_pointer_) {
        should_restore_pointer_ = false;
        CGWarpMouseCursorPosition(CGPointMake(saved_pointer_[0], saved_pointer_[1]));
    }
    CGAssociateMouseAndMouseCursorPosition(!lock);
    controller_.notifyPointerLock(lock);
}

void CocoaNativeWindow::minimize() {
    [windowOf(ns_window_) miniaturize:nil];
}

void CocoaNativeWindow::restore() {
    [windowOf(ns_window_) deminiaturize:nil];
}

void CocoaNativeWindow::activate() {
    [windowOf(ns_window_) makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

NativeWindowHandle CocoaNativeWindow::nativeHandle() const {
    NativeWindowHandle handle{};
    handle.api = WindowAPI::eCocoaWindow;
    handle.ns_window = ns_window_;
    handle.ns_view = ns_view_;
    return handle;
}

}  // namespace vne::xwin
