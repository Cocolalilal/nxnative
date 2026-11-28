// Native macOS Controls menu, translucent HUD toast pill, and live click-to-rebind Controls panel (front_mac.m).
// Included once by front_mac.m after kbd_mouse_mac.h and g_km helpers are declared.
#pragma once

static NSView *g_km_toast;
static NSTimer *g_km_toast_timer;

static void km_toast_show(NSString *text) {
    if (!g_win || !text.length) return;
    NSView *cv = g_win.contentView;
    if (!cv) return;
    [g_km_toast_timer invalidate]; g_km_toast_timer = nil;
    if (g_km_toast) { [g_km_toast removeFromSuperview]; g_km_toast = nil; }
    NSTextField *lbl = [NSTextField labelWithString:text];
    lbl.font = [NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
    lbl.textColor = NSColor.whiteColor;
    [lbl sizeToFit];
    CGFloat pw = lbl.frame.size.width + 28, ph = lbl.frame.size.height + 14;
    NSRect b = cv.bounds;
    NSView *pill = [[NSView alloc] initWithFrame:NSMakeRect(floor((b.size.width - pw) / 2), 28, pw, ph)];
    pill.autoresizingMask = NSViewMinXMargin | NSViewMaxXMargin | NSViewMaxYMargin;
    pill.wantsLayer = YES;
    pill.layer.backgroundColor = [NSColor colorWithWhite:0.08 alpha:0.84].CGColor;
    pill.layer.cornerRadius = ph / 2.0;
    pill.layer.borderWidth = 1.0;
    pill.layer.borderColor = [NSColor colorWithWhite:1.0 alpha:0.16].CGColor;
    lbl.frame = NSMakeRect(14, floor((ph - lbl.frame.size.height) / 2), lbl.frame.size.width, lbl.frame.size.height);
    [pill addSubview:lbl];
    pill.alphaValue = 0;
    [cv addSubview:pill];
    g_km_toast = pill;
    [NSAnimationContext runAnimationGroup:^(NSAnimationContext *ctx) { ctx.duration = 0.14; pill.animator.alphaValue = 1.0; } completionHandler:nil];
    g_km_toast_timer = [NSTimer scheduledTimerWithTimeInterval:1.8 repeats:NO block:^(NSTimer *t) {
        (void)t;
        NSView *p = g_km_toast;
        if (!p) return;
        g_km_toast = nil;
        [NSAnimationContext runAnimationGroup:^(NSAnimationContext *ctx) { ctx.duration = 0.25; p.animator.alphaValue = 0.0; }
                            completionHandler:^{ [p removeFromSuperview]; }];
    }];
}

@interface DmControlsNSPanel : NSPanel @end
@implementation DmControlsNSPanel
- (BOOL)canBecomeKeyWindow { return YES; }
@end

@interface DmControlsDocView : NSView @end
@implementation DmControlsDocView
- (BOOL)isFlipped { return YES; }
@end

@interface DmControlsPanel : NSObject <NSWindowDelegate> {
    DmControlsNSPanel *_panel;
    NSPopUpButton *_presetPop, *_mousePop;
    NSSegmentedControl *_layerSeg;
    NSSlider *_sensSlider, *_dzSlider;
    NSTextField *_sensLabel, *_dzLabel, *_captureLabel;
    NSButton *_invertYChk, *_gyroChk, *_gyroRmbChk, *_clearSlotBtn, *_cancelCapBtn;
    NSStackView *_bindStack;
    NSMutableArray<NSButton *> *_slotBtns[2];
    int _editLayer;
    int _capAct, _capSlot;
    id _capMonitor;
}
- (void)show;
- (void)refresh;
@end

static DmControlsPanel *g_controls_panel;

@implementation DmControlsPanel

- (instancetype)init {
    self = [super init];
    _capAct = -1; _capSlot = -1;
    _slotBtns[0] = [NSMutableArray array];
    _slotBtns[1] = [NSMutableArray array];
    return self;
}

- (void)stopCapture {
    if (_capMonitor) { [NSEvent removeMonitor:_capMonitor]; _capMonitor = nil; }
    _capAct = -1; _capSlot = -1;
    _captureLabel.stringValue = @"Click any binding button below to assign a key, mouse button, or scroll wheel.";
    _clearSlotBtn.hidden = YES;
    _cancelCapBtn.hidden = YES;
}

- (void)windowWillClose:(NSNotification *)n { (void)n; [self stopCapture]; }

- (void)ensurePanel {
    if (_panel) return;
    _panel = [[DmControlsNSPanel alloc] initWithContentRect:NSMakeRect(0, 0, 520, 640)
                                                  styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable | NSWindowStyleMaskUtilityWindow
                                                    backing:NSBackingStoreBuffered defer:NO];
    _panel.title = [NSString stringWithFormat:@"Controls — %@", @(DM_GAME_NAME)];
    _panel.floatingPanel = YES;
    _panel.hidesOnDeactivate = YES;
    _panel.releasedWhenClosed = NO;
    _panel.delegate = self;
    _panel.minSize = NSMakeSize(460, 480);
    [_panel setFrameAutosaveName:@"DmControlsPanel"];

    NSView *cv = _panel.contentView;
    NSStackView *root = [NSStackView new];
    root.orientation = NSUserInterfaceLayoutOrientationVertical;
    root.alignment = NSLayoutAttributeLeading;
    root.spacing = 10;
    root.edgeInsets = NSEdgeInsetsMake(12, 14, 12, 14);
    root.translatesAutoresizingMaskIntoConstraints = NO;
    [cv addSubview:root];
    [NSLayoutConstraint activateConstraints:@[
        [root.topAnchor constraintEqualToAnchor:cv.topAnchor],
        [root.bottomAnchor constraintEqualToAnchor:cv.bottomAnchor],
        [root.leadingAnchor constraintEqualToAnchor:cv.leadingAnchor],
        [root.trailingAnchor constraintEqualToAnchor:cv.trailingAnchor],
    ]];

    // Row 1: Preset selector + Reset
    _presetPop = [[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    for (int i = 0; i < KM_PRESET_COUNT; i++) [_presetPop addItemWithTitle:@(km_preset_title(i))];
    _presetPop.target = self; _presetPop.action = @selector(presetPicked:);
    NSButton *resetBtn = [NSButton buttonWithTitle:@"Reset Defaults" target:self action:@selector(resetPreset:)];
    resetBtn.controlSize = NSControlSizeSmall;
    NSStackView *r1 = [NSStackView stackViewWithViews:@[[NSTextField labelWithString:@"Preset:"], _presetPop, resetBtn]];
    r1.spacing = 8; r1.alignment = NSLayoutAttributeCenterY;
    [root addArrangedSubview:r1];

    // Row 2: Mouse mode selector
    _mousePop = [[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    for (int i = 0; i < KM_MOUSE_MODE_COUNT; i++) [_mousePop addItemWithTitle:@(km_mouse_mode_title(i))];
    _mousePop.target = self; _mousePop.action = @selector(mouseModePicked:);
    NSStackView *r2 = [NSStackView stackViewWithViews:@[[NSTextField labelWithString:@"Mouse Mode:"], _mousePop]];
    r2.spacing = 8; r2.alignment = NSLayoutAttributeCenterY;
    [root addArrangedSubview:r2];

    // Row 3: Mouse sensitivity & deadzone sliders
    _sensSlider = [NSSlider sliderWithValue:1.0 minValue:0.2 maxValue:4.0 target:self action:@selector(slidersChanged:)];
    [_sensSlider.widthAnchor constraintEqualToConstant:150].active = YES;
    _sensLabel = [NSTextField labelWithString:@"1.00x"];
    _sensLabel.font = [NSFont monospacedDigitSystemFontOfSize:12 weight:NSFontWeightRegular];
    [_sensLabel.widthAnchor constraintEqualToConstant:44].active = YES;
    _dzSlider = [NSSlider sliderWithValue:0.14 minValue:0.0 maxValue:0.35 target:self action:@selector(slidersChanged:)];
    [_dzSlider.widthAnchor constraintEqualToConstant:110].active = YES;
    _dzLabel = [NSTextField labelWithString:@"14%"];
    _dzLabel.font = [NSFont monospacedDigitSystemFontOfSize:12 weight:NSFontWeightRegular];
    [_dzLabel.widthAnchor constraintEqualToConstant:34].active = YES;
    NSStackView *r3 = [NSStackView stackViewWithViews:@[
        [NSTextField labelWithString:@"Sensitivity:"], _sensSlider, _sensLabel,
        [NSTextField labelWithString:@"Deadzone:"], _dzSlider, _dzLabel,
    ]];
    r3.spacing = 6; r3.alignment = NSLayoutAttributeCenterY;
    [root addArrangedSubview:r3];

    // Row 4: Checkboxes (Invert Y, Mouse-to-Gyro, Gyro Hold RMB)
    _invertYChk = [NSButton checkboxWithTitle:@"Invert Y" target:self action:@selector(checksChanged:)];
    _gyroChk = [NSButton checkboxWithTitle:@"Mouse-to-Gyro Aim" target:self action:@selector(checksChanged:)];
    _gyroRmbChk = [NSButton checkboxWithTitle:@"Gyro Only While Holding RMB" target:self action:@selector(checksChanged:)];
    NSStackView *r4 = [NSStackView stackViewWithViews:@[_invertYChk, _gyroChk, _gyroRmbChk]];
    r4.spacing = 12; r4.alignment = NSLayoutAttributeCenterY;
    [root addArrangedSubview:r4];

    // Row 5: Play / Menu layer segmented switcher + live capture status
    _layerSeg = [NSSegmentedControl segmentedControlWithLabels:@[@"Play Layer", @"Menu Layer (F1)"] trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(layerPicked:)];
    _layerSeg.selectedSegment = 0;
    [root addArrangedSubview:_layerSeg];

    _captureLabel = [NSTextField labelWithString:@"Click any binding button below to assign a key, mouse button, or scroll wheel."];
    _captureLabel.font = [NSFont systemFontOfSize:11];
    _captureLabel.textColor = NSColor.secondaryLabelColor;
    _clearSlotBtn = [NSButton buttonWithTitle:@"Clear Slot" target:self action:@selector(clearCapturedSlot:)];
    _clearSlotBtn.controlSize = NSControlSizeSmall; _clearSlotBtn.hidden = YES;
    _cancelCapBtn = [NSButton buttonWithTitle:@"Cancel" target:self action:@selector(cancelCapture:)];
    _cancelCapBtn.controlSize = NSControlSizeSmall; _cancelCapBtn.hidden = YES;
    NSStackView *rCap = [NSStackView stackViewWithViews:@[_captureLabel, _clearSlotBtn, _cancelCapBtn]];
    rCap.spacing = 6; rCap.alignment = NSLayoutAttributeCenterY;
    [root addArrangedSubview:rCap];

    // Scrollable bindings table (all 25 actions)
    NSScrollView *scroll = [NSScrollView new];
    scroll.hasVerticalScroller = YES;
    scroll.borderType = NSBezelBorder;
    scroll.translatesAutoresizingMaskIntoConstraints = NO;
    DmControlsDocView *doc = [[DmControlsDocView alloc] initWithFrame:NSMakeRect(0, 0, 480, 700)];
    _bindStack = [NSStackView new];
    _bindStack.orientation = NSUserInterfaceLayoutOrientationVertical;
    _bindStack.alignment = NSLayoutAttributeLeading;
    _bindStack.spacing = 4;
    _bindStack.edgeInsets = NSEdgeInsetsMake(8, 10, 8, 10);
    _bindStack.translatesAutoresizingMaskIntoConstraints = NO;
    [doc addSubview:_bindStack];
    [NSLayoutConstraint activateConstraints:@[
        [_bindStack.topAnchor constraintEqualToAnchor:doc.topAnchor],
        [_bindStack.leadingAnchor constraintEqualToAnchor:doc.leadingAnchor],
        [_bindStack.trailingAnchor constraintEqualToAnchor:doc.trailingAnchor],
        [_bindStack.bottomAnchor constraintEqualToAnchor:doc.bottomAnchor],
    ]];
    scroll.documentView = doc;
    [root addArrangedSubview:scroll];
    [NSLayoutConstraint activateConstraints:@[
        [scroll.widthAnchor constraintEqualToAnchor:root.widthAnchor constant:-28],
        [scroll.heightAnchor constraintGreaterThanOrEqualToConstant:260],
        [doc.widthAnchor constraintEqualToAnchor:scroll.contentView.widthAnchor],
    ]];

    // Footer: Open Folder + Hint + Done
    NSButton *openDirBtn = [NSButton buttonWithTitle:@"Open Controls Folder" target:self action:@selector(openFolder:)];
    openDirBtn.controlSize = NSControlSizeSmall;
    NSTextField *hint = [NSTextField labelWithString:@"F1: Play/Menu  •  ⌥M: Mouse-Look  •  Esc: Unlock"];
    hint.font = [NSFont systemFontOfSize:11];
    hint.textColor = NSColor.secondaryLabelColor;
    NSButton *doneBtn = [NSButton buttonWithTitle:@"Done" target:self action:@selector(closePanel:)];
    doneBtn.keyEquivalent = @"\r";
    NSStackView *foot = [NSStackView stackViewWithViews:@[openDirBtn, hint, doneBtn]];
    foot.spacing = 10; foot.alignment = NSLayoutAttributeCenterY;
    [root addArrangedSubview:foot];
}

- (void)rebuildRows {
    for (NSView *v in [_bindStack.arrangedSubviews copy]) [v removeFromSuperview];
    [_slotBtns[0] removeAllObjects];
    [_slotBtns[1] removeAllObjects];
    char tmp[16];
    for (int a = 0; a < KM_ACT_COUNT; a++) {
        NSTextField *lbl = [NSTextField labelWithString:@(km_action_label(a, g_km.cfg.preset, _editLayer))];
        lbl.font = [NSFont systemFontOfSize:12];
        [lbl.widthAnchor constraintEqualToConstant:210].active = YES;

        NSButton *b0 = [NSButton buttonWithTitle:@(km_code_name(g_km.cfg.bind[_editLayer][a][0], tmp, sizeof tmp)) target:self action:@selector(slotClicked:)];
        b0.tag = a * 2; b0.controlSize = NSControlSizeSmall;
        [b0.widthAnchor constraintEqualToConstant:105].active = YES;

        NSButton *b1 = [NSButton buttonWithTitle:@(km_code_name(g_km.cfg.bind[_editLayer][a][1], tmp, sizeof tmp)) target:self action:@selector(slotClicked:)];
        b1.tag = a * 2 + 1; b1.controlSize = NSControlSizeSmall;
        [b1.widthAnchor constraintEqualToConstant:105].active = YES;

        [_slotBtns[0] addObject:b0];
        [_slotBtns[1] addObject:b1];
        NSStackView *row = [NSStackView stackViewWithViews:@[lbl, b0, b1]];
        row.spacing = 8; row.alignment = NSLayoutAttributeCenterY;
        [_bindStack addArrangedSubview:row];
    }
}

- (void)refresh {
    if (!_panel) return;
    [_presetPop selectItemAtIndex:g_km.cfg.preset];
    [_mousePop selectItemAtIndex:g_km.cfg.mouse_mode];
    _sensSlider.doubleValue = g_km.cfg.mouse_sens;
    _sensLabel.stringValue = [NSString stringWithFormat:@"%.2fx", g_km.cfg.mouse_sens];
    _dzSlider.doubleValue = g_km.cfg.mouse_deadzone;
    _dzLabel.stringValue = [NSString stringWithFormat:@"%.0f%%", g_km.cfg.mouse_deadzone * 100.f];
    _invertYChk.state = g_km.cfg.invert_y ? NSControlStateValueOn : NSControlStateValueOff;
    _gyroChk.state = g_km.cfg.mouse_gyro ? NSControlStateValueOn : NSControlStateValueOff;
    _gyroRmbChk.state = g_km.cfg.gyro_hold_rmb ? NSControlStateValueOn : NSControlStateValueOff;
    _gyroRmbChk.enabled = g_km.cfg.mouse_gyro != 0;
    _layerSeg.selectedSegment = _editLayer;
    [self rebuildRows];
}

- (void)show {
    km_set_mouse_locked(0);
    [self ensurePanel];
    _editLayer = g_km.layer;
    [self stopCapture];
    [self refresh];
    [_panel makeKeyAndOrderFront:nil];
}

- (void)presetPicked:(NSPopUpButton *)sender {
    [self stopCapture];
    km_set_preset((int)sender.indexOfSelectedItem, 1);
    [self refresh];
}

- (void)resetPreset:(id)sender {
    (void)sender;
    [self stopCapture];
    km_set_preset(g_km.cfg.preset, 1);
    [self refresh];
}

- (void)mouseModePicked:(NSPopUpButton *)sender {
    km_set_mouse_mode((int)sender.indexOfSelectedItem, 1);
    [self refresh];
}

- (void)slidersChanged:(id)sender {
    (void)sender;
    g_km.cfg.mouse_sens = (float)_sensSlider.doubleValue;
    g_km.cfg.mouse_deadzone = (float)_dzSlider.doubleValue;
    _sensLabel.stringValue = [NSString stringWithFormat:@"%.2fx", g_km.cfg.mouse_sens];
    _dzLabel.stringValue = [NSString stringWithFormat:@"%.0f%%", g_km.cfg.mouse_deadzone * 100.f];
    km_save();
}

- (void)checksChanged:(id)sender {
    (void)sender;
    g_km.cfg.invert_y = _invertYChk.state == NSControlStateValueOn;
    g_km.cfg.mouse_gyro = _gyroChk.state == NSControlStateValueOn;
    g_km.cfg.gyro_hold_rmb = _gyroRmbChk.state == NSControlStateValueOn;
    _gyroRmbChk.enabled = g_km.cfg.mouse_gyro != 0;
    km_save();
}

- (void)layerPicked:(NSSegmentedControl *)sender {
    [self stopCapture];
    _editLayer = (int)sender.selectedSegment;
    [self rebuildRows];
}

- (void)applyCapturedCode:(uint16_t)code {
    if (_capAct < 0 || _capAct >= KM_ACT_COUNT || (_capSlot != 0 && _capSlot != 1)) return;
    g_km.cfg.bind[_editLayer][_capAct][_capSlot] = code;
    km_save();
    [self stopCapture];
    [self rebuildRows];
}

- (void)clearCapturedSlot:(id)sender { (void)sender; [self applyCapturedCode:KM_NONE]; }
- (void)cancelCapture:(id)sender { (void)sender; [self stopCapture]; [self rebuildRows]; }

- (void)slotClicked:(NSButton *)sender {
    [self stopCapture];
    _capAct = (int)(sender.tag / 2);
    _capSlot = (int)(sender.tag % 2);
    sender.title = @"Press key / click…";
    _captureLabel.stringValue = [NSString stringWithFormat:@"Listening for %@ (%s) — press any key or mouse button (Esc to cancel).",
                                 @(km_action_label(_capAct, g_km.cfg.preset, _editLayer)), _capSlot == 0 ? "Primary" : "Alt"];
    _clearSlotBtn.hidden = NO;
    _cancelCapBtn.hidden = NO;

    __weak DmControlsPanel *wself = self;
    NSEventMask mask = NSEventMaskKeyDown | NSEventMaskFlagsChanged | NSEventMaskLeftMouseDown |
                       NSEventMaskRightMouseDown | NSEventMaskOtherMouseDown | NSEventMaskScrollWheel;
    _capMonitor = [NSEvent addLocalMonitorForEventsMatchingMask:mask handler:^NSEvent *(NSEvent *e) {
        DmControlsPanel *s = wself;
        if (!s || s->_capAct < 0) return e;
        // Let clicks on Clear Slot / Cancel buttons pass through normally
        if (e.type == NSEventTypeLeftMouseDown && e.window == s->_panel) {
            NSPoint p = [s->_panel.contentView convertPoint:e.locationInWindow fromView:nil];
            NSView *hit = [s->_panel.contentView hitTest:p];
            if (hit == s->_clearSlotBtn || hit == s->_cancelCapBtn) return e;
        }
        if (e.type == NSEventTypeKeyDown) {
            if (e.keyCode == KC_ESC) { [s cancelCapture:nil]; return nil; }
            if (e.keyCode < KM_MOUSE_BASE) { [s applyCapturedCode:e.keyCode]; return nil; }
            return nil;
        }
        if (e.type == NSEventTypeFlagsChanged) {
            unsigned short kc = e.keyCode;
            if (kc == KC_LSHIFT || kc == KC_RSHIFT || kc == KC_LCTRL || kc == KC_RCTRL || kc == KC_LOPT || kc == KC_ROPT) {
                [s applyCapturedCode:kc];
                return nil;
            }
            return e;
        }
        if (e.type == NSEventTypeLeftMouseDown) { [s applyCapturedCode:KM_MB_LEFT]; return nil; }
        if (e.type == NSEventTypeRightMouseDown) { [s applyCapturedCode:KM_MB_RIGHT]; return nil; }
        if (e.type == NSEventTypeOtherMouseDown) {
            NSInteger b = e.buttonNumber;
            uint16_t code = b == 2 ? KM_MB_MID : b == 3 ? KM_MB_4 : b == 4 ? KM_MB_5 : KM_NONE;
            if (code != KM_NONE) [s applyCapturedCode:code];
            return nil;
        }
        if (e.type == NSEventTypeScrollWheel) {
            if (fabs(e.scrollingDeltaY) > 0.1) {
                [s applyCapturedCode:e.scrollingDeltaY > 0 ? KM_WHEEL_UP : KM_WHEEL_DN];
                return nil;
            }
        }
        return e;
    }];
}

- (void)openFolder:(id)sender {
    (void)sender;
    NSString *dir = [@(g_km_path) stringByDeletingLastPathComponent];
    if (dir.length) {
        [[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
        [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:dir]];
    }
}

- (void)closePanel:(id)sender {
    (void)sender;
    [self stopCapture];
    [_panel orderOut:nil];
    if (g_win) [g_win makeKeyAndOrderFront:nil];
}

@end

@interface DmControlsMenuDelegate : NSObject <NSMenuDelegate> @end
@implementation DmControlsMenuDelegate

- (void)menuNeedsUpdate:(NSMenu *)menu {
    [menu removeAllItems];
    // Preset picker
    for (int i = 0; i < KM_PRESET_COUNT; i++) {
        NSMenuItem *it = [menu addItemWithTitle:@(km_preset_title(i)) action:@selector(pickPreset:) keyEquivalent:@""];
        it.target = self; it.tag = i;
        it.state = g_km.cfg.preset == i ? NSControlStateValueOn : NSControlStateValueOff;
    }
    [menu addItem:[NSMenuItem separatorItem]];

    // Layer toggle (F1)
    NSString *layerTitle = g_km.layer == KM_LAYER_PLAY ? @"Switch to Menu Layer" : @"Switch to Play Layer";
    unichar f1ch = NSF1FunctionKey;
    NSMenuItem *lay = [menu addItemWithTitle:layerTitle action:@selector(toggleLayer:) keyEquivalent:[NSString stringWithCharacters:&f1ch length:1]];
    lay.target = self; lay.keyEquivalentModifierMask = 0;

    // Mouse mode submenu
    NSMenu *mm = [[NSMenu alloc] initWithTitle:@"Mouse Mode"];
    for (int i = 0; i < KM_MOUSE_MODE_COUNT; i++) {
        NSMenuItem *it = [mm addItemWithTitle:@(km_mouse_mode_title(i)) action:@selector(pickMouseMode:) keyEquivalent:@""];
        it.target = self; it.tag = i;
        it.state = g_km.cfg.mouse_mode == i ? NSControlStateValueOn : NSControlStateValueOff;
    }
    [[menu addItemWithTitle:@"Mouse Mode" action:nil keyEquivalent:@""] setSubmenu:mm];

    // Mouse-Look toggle (⌥M)
    NSMenuItem *ml = [menu addItemWithTitle:@"Mouse-Look Camera" action:@selector(toggleMouseLook:) keyEquivalent:@"m"];
    ml.target = self; ml.keyEquivalentModifierMask = NSEventModifierFlagOption;
    ml.state = (g_km.cfg.mouse_mode == KM_MOUSE_LOOK && g_km.mouse_locked) ? NSControlStateValueOn : NSControlStateValueOff;

    // Mouse-to-Gyro toggle
    NSMenuItem *mg = [menu addItemWithTitle:@"Mouse-to-Gyro Fine Aim" action:@selector(toggleMouseGyro:) keyEquivalent:@""];
    mg.target = self;
    mg.state = g_km.cfg.mouse_gyro ? NSControlStateValueOn : NSControlStateValueOff;

    // Preserve upstream's Right Stick Motion (⌘⇧G)
    NSMenuItem *sm = [menu addItemWithTitle:@"Right Stick Motion" action:@selector(toggleStickMotion:) keyEquivalent:@"g"];
    sm.target = self; sm.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagShift;
    sm.state = dm_stick_motion_enabled() ? NSControlStateValueOn : NSControlStateValueOff;

    [menu addItem:[NSMenuItem separatorItem]];

    // Live Rebinding Panel (⌘⇧K)
    NSMenuItem *cfg = [menu addItemWithTitle:@"Configure Controls…" action:@selector(showControlsPanel:) keyEquivalent:@"k"];
    cfg.target = self; cfg.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagShift;
}

- (void)pickPreset:(NSMenuItem *)it { km_set_preset((int)it.tag, 1); }
- (void)toggleLayer:(id)sender { (void)sender; km_toggle_layer(); }
- (void)pickMouseMode:(NSMenuItem *)it { km_set_mouse_mode((int)it.tag, 1); }
- (void)toggleMouseLook:(id)sender { (void)sender; km_toggle_mouse_look(); }
- (void)toggleMouseGyro:(id)sender {
    (void)sender;
    g_km.cfg.mouse_gyro = !g_km.cfg.mouse_gyro;
    km_save();
    km_toast_show(g_km.cfg.mouse_gyro ? @"Mouse-to-Gyro Fine Aim: ON" : @"Mouse-to-Gyro Fine Aim: OFF");
    if (g_controls_panel) [g_controls_panel refresh];
}
- (void)toggleStickMotion:(NSMenuItem *)sender {
    int enabled = !dm_stick_motion_enabled();
    dm_stick_motion_set(enabled);
    sender.state = enabled ? NSControlStateValueOn : NSControlStateValueOff;
}
- (void)showControlsPanel:(id)sender {
    (void)sender;
    if (!g_controls_panel) g_controls_panel = [DmControlsPanel new];
    [g_controls_panel show];
}

@end

static DmControlsMenuDelegate *g_controls_menu;
