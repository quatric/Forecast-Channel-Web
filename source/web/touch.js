// The page's input layer (a pre-js for both channel pages, main thread only).
//
// SDL, in this build, gets no finger from a touch screen (it only follows a mouse that has entered the window) and,
// on iOS, never has the keyboard focus the game asks for before it reads a key. So the page reads fingers and keys
// itself and tells the game through exported functions (pc_set_touch, pc_set_key, pc_set_twist; src/pc/sdk/vi.cpp):
//
//  - One finger is the Wii Remote's pointer. On the globe it also holds A, so dragging spins the globe; everywhere
//    else the pointer follows the finger and A is a click when the finger lifts (a tap). A quick swipe up or down
//    presses the control pad's down or up: the next or the previous page of the Forecast Channel; a swipe to the left
//    or the right presses its right or left (the next or the previous article).
//  - In the News Channel a finger that drags up or down scrolls the list or the article with it (B is held and the
//    game takes the finger's movement, pc_set_scroll), and lifting it lets the page coast on and slow down.
//  - Two fingers: moving them apart or together presses plus or minus (the text size, the globe's zoom), one press for
//    each 1.3x change of the distance between them; moving them up or down on the globe presses the control pad's up or
//    down (its angle), one press for each few millimetres. Only one of the two is done per touch (the clearer movement
//    wins), so a pinch does not tilt the globe and a slide does not zoom it.
//  - Lifting a finger on the globe lets A go at once, so the game's own spin carries the globe on from the last movement.
//  - A finger held still for a moment holds A on a bar (its button repeats) and the remote's 1 button elsewhere; dragging on
//    from there with 1 down selects the article text it passes over.
//  - A second finger turned around the first twists the globe (the remote's twist; Q and E do it on a keyboard).
//  - A swipe along the slide show's speed dots presses the remote's 1 (to the left, more dots) and 2 (to the right).
//  - Every key (a keyboard, the on-screen buttons) is passed on too, so the shortcuts work without keyboard focus.
//  - A mouse wheel zooms on the globe (plus or minus) and a trackpad's two-finger scroll tilts it. The game gets both as
//    one wheel, so the page tells them apart (wheelIsTrackpad) and says which before each event (pc_set_wheel_trackpad).
//  - The page cannot be pinched, double-tapped or scrolled.
if (typeof window !== "undefined") (function () {
  var HOLD_PRESS_MS = 320, TAP_PX = 22, SWIPE_PX = 48, TAP_MS = 600, SWIPE_MS = 800, HOLD_MS = 110, LEAD_MS = 240;
  function onBar(y) { // the game's buttons sit in bars at the top and the bottom (fractions of the canvas)
    var tall = document.body.classList.contains("tall");
    return y < (tall ? 0.08 : 0.15) || y > (tall ? 0.94 : 0.85);
  }
  var SAMPLE_MS = 90; // how far back a lifted finger's speed is read
  var SCROLL_FRICTION = 0.9, SCROLL_STOP = 0.012, SCROLL_GAIN = 0.5; // the game keeps a speed of its own after the lift: the finger gives it less
  // Two fingers on the globe. The game's zoom and tilt are levels (one per press), and the zoom levels are spaced about
  // 1.5x apart in distance, so the pinch is read as a ratio: one level each time the fingers' distance changes by
  // ZOOM_RATIO, whatever the size of the screen or of the hand. A slide is read against the canvas: one tilt level
  // each TILT_FRAC of its height (clamped to TILT_MIN..TILT_MAX px). The fingers do one thing at a time: the first
  // LOCK_PX of movement choose between a pinch and a slide, and the other is left out until they lift.
  var ZOOM_RATIO = 1.3, TILT_FRAC = 0.045, TILT_MIN = 24, TILT_MAX = 48, LOCK_PX = 16;

  function mod() { return typeof Module !== "undefined" ? Module : null; }
  function call(name) {
    var m = mod();
    if (m && typeof m[name] === "function") { return m[name].apply(null, Array.prototype.slice.call(arguments, 1)); }
    return 0;
  }

  // --- keys: event.code -> SDL scancode --------------------------------------------------------------------------
  var SCAN = { Enter: 40, Escape: 41, Backspace: 42, Space: 44, Minus: 45, Equal: 46, F11: 68, Home: 74, PageUp: 75,
               End: 77, PageDown: 78, ArrowRight: 79, ArrowLeft: 80, ArrowDown: 81, ArrowUp: 82,
               NumpadSubtract: 86, NumpadAdd: 87, AltLeft: 226, AltRight: 230 };
  function scancode(code) {
    if (SCAN[code]) { return SCAN[code]; }
    var m = /^Key([A-Z])$/.exec(code);
    if (m) { return 4 + m[1].charCodeAt(0) - 65; }
    m = /^Digit([0-9])$/.exec(code);
    if (m) { return m[1] === "0" ? 39 : 29 + Number(m[1]); }
    return 0;
  }
  var held = {};
  function key(code, down) {
    var sc = scancode(code);
    if (!sc) { return; }
    if (down) { held[sc] = true; } else { delete held[sc]; }
    call("_pc_set_key", sc, down ? 1 : 0);
  }
  function releaseAll() {
    Object.keys(held).forEach(function (sc) { call("_pc_set_key", Number(sc), 0); });
    held = {};
    queue = [];
    if (queueTimer) { clearTimeout(queueTimer); queueTimer = 0; }
    stopScroll();
    if (finger) {
      clearTimeout(finger.timer);
      clearTimeout(finger.holdTimer);
      finger = null;
      point(false, 0, 0, false);
    }
    base = null;
    pinch = null;
    call("_pc_set_twist", 0);
  }
  function pulse(code) { key(code, true); setTimeout(function () { key(code, false); }, HOLD_MS); }
  // Several presses in a row (a long pinch): one after the other, each long enough for the game to see it.
  var queue = [], queueTimer = 0;
  var OPPOSITE = { Equal: "Minus", Minus: "Equal", ArrowUp: "ArrowDown", ArrowDown: "ArrowUp" };
  function pulses(code, n) {
    var back = OPPOSITE[code]; // the fingers turned round: the steps not yet pressed the other way are not wanted any more
    if (back) { queue = queue.filter(function (c) { return c !== back; }); }
    for (var i = 0; i < n && queue.length < 4; i++) { queue.push(code); }
    if (queueTimer) { return; }
    (function next() {
      if (!queue.length) { queueTimer = 0; return; }
      pulse(queue.shift());
      queueTimer = setTimeout(next, HOLD_MS + 70);
    })();
  }

  // --- fingers ----------------------------------------------------------------------------------------------------
  var canvas = null, finger = null, base = null;

  function where(t) {
    var r = canvas.getBoundingClientRect();
    return [r.width > 0 ? (t.clientX - r.left) / r.width : 0, r.height > 0 ? (t.clientY - r.top) / r.height : 0];
  }
  function point(on, x, y, a) { call("_pc_set_touch", on ? 1 : 0, x, y, a ? 1 : 0); }
  // A dragged list: the game scrolls by the finger's movement while B is held; after the finger lifts the page coasts.
  var scroll = null;
  function hasScroll() { // the game takes a dragged list (the News Channel's always, the Forecast Channel's region and city lists)
    var m = mod();
    return !!m && typeof m._pc_set_scroll === "function" && (typeof m._pc_list_screen !== "function" || m._pc_list_screen() === 1);
  }
  function stopScroll() {
    if (!scroll) { return; }
    clearInterval(scroll.timer);
    scroll = null;
    call("_pc_set_scroll", 0);
    key("KeyX", false);
  }
  function beginScroll() {
    var r = canvas.getBoundingClientRect();
    key("KeyX", true);
    scroll = { last: finger.cy, v: 0, h: r.height, t: performance.now(), free: false, timer: 0 };
    scroll.timer = setInterval(function () {
      var g = scroll;
      if (!g) { return; }
      var now = performance.now(), dt = Math.max(1, Math.min(50, now - g.t)), d;
      g.t = now;
      if (!g.free) {
        d = finger ? (finger.cy - g.last) / g.h : 0;
        if (finger) { g.last = finger.cy; }
        g.v = 0.5 * g.v + 0.5 * d / dt;
        d *= SCROLL_GAIN;
      } else {
        g.v *= Math.pow(SCROLL_FRICTION, dt / 16);
        if (Math.abs(g.v * g.h) < SCROLL_STOP) { stopScroll(); return; }
        d = g.v * dt * SCROLL_GAIN;
      }
      call("_pc_set_scroll", d || 1e-6); // exactly 0 would mean "no finger": the game would scroll by where the pointer is
    }, 16);
  }
  function dotsZone() { // [left, top, right, bottom] as fractions of the canvas, or null while the dots are not shown
    var m = mod();
    if (!m || typeof m._pc_dots_zone !== "function") { return null; }
    var z = [m._pc_dots_zone(0), m._pc_dots_zone(1), m._pc_dots_zone(2), m._pc_dots_zone(3)];
    return z[0] < 0 ? null : z;
  }
  function find(list, id) {
    for (var i = 0; i < list.length; i++) { if (list[i].identifier === id) { return list[i]; } }
    return null;
  }
  function angle(touches) {
    return Math.atan2(touches[1].clientY - touches[0].clientY, touches[1].clientX - touches[0].clientX) * 180 / Math.PI;
  }

  function dist(touches) { return Math.hypot(touches[1].clientX - touches[0].clientX, touches[1].clientY - touches[0].clientY); }
  var pinch = null; // two fingers: where they started, what they have chosen to do, and the spot the last key press was made at
  function tiltPx() { return Math.max(TILT_MIN, Math.min(TILT_MAX, canvas.getBoundingClientRect().height * TILT_FRAC)); }
  function twoFingers(touches) {
    var d = dist(touches), my = (touches[0].clientY + touches[1].clientY) / 2;
    if (!pinch.lock) {
      var spread = Math.abs(d - pinch.d0), slide = Math.abs(my - pinch.y0);
      if (Math.max(spread, slide) < LOCK_PX) { return; }
      // A slide up or down is the globe's angle; the page has no use for one, so there it is left out.
      pinch.lock = spread >= slide ? "zoom" : call("_pc_globe_screen") === 1 ? "tilt" : "none";
    }
    if (pinch.lock === "zoom") {
      if (d > 0 && pinch.d > 0) {
        var zs = Math.trunc(Math.log(d / pinch.d) / Math.log(ZOOM_RATIO));
        if (zs) { pinch.d *= Math.pow(ZOOM_RATIO, zs); pulses(zs > 0 ? "Equal" : "Minus", Math.abs(zs)); }
      }
    } else if (pinch.lock === "tilt") {
      var step = tiltPx(), ts = Math.trunc((my - pinch.y) / step);
      if (ts) { pinch.y += ts * step; pulses(ts > 0 ? "ArrowDown" : "ArrowUp", Math.abs(ts)); }
    }
  }
  function start(e) {
    e.preventDefault();
    stopScroll();
    if (e.touches.length === 2) {
      base = angle(e.touches);
      var d0 = dist(e.touches), y0 = (e.touches[0].clientY + e.touches[1].clientY) / 2;
      pinch = { d0: d0, y0: y0, d: d0, y: y0, lock: null };
      if (finger) { // the first finger stops pointing: A up, the globe is not dragged any more
        finger.multi = true;
        if (finger.sel) { finger.sel = false; key("Digit1", false); }
        clearTimeout(finger.timer);
        clearTimeout(finger.holdTimer);
        if (finger.a) { finger.a = false; point(true, finger.x, finger.y, false); }
      }
    }
    if (finger) { return; }
    var t = e.changedTouches[0], p = where(t);
    finger = { id: t.identifier, x0: t.clientX, y0: t.clientY, x: p[0], y: p[1], cx: t.clientX, cy: t.clientY,
               t0: performance.now(), globe: call("_pc_globe_screen") === 1, a: false, timer: 0, samples: [] };
    point(true, p[0], p[1], false);
    var dz = dotsZone(); // the slide show's speed dots: a swipe along them is the remote's 1 and 2 buttons
    if (dz && p[0] > dz[0] - 0.06 && p[0] < dz[2] + 0.04 && p[1] > dz[1] - 0.03 && p[1] < dz[3] + 0.03) {
      finger.mode = "dots";
      finger.dots = { x: t.clientX, acc: 0, step: Math.max(8, (dz[2] - dz[0]) * canvas.getBoundingClientRect().width / 10) };
    }
    if (!finger.globe) { // a finger that stays: A is held, so the game's buttons repeat (the arrows page on faster and faster)
      var h = finger;
      h.holdTimer = setTimeout(function () {
        if (finger !== h || h.mode || h.multi) { return; }
        h.hold = true;
        if (onBar(h.y)) { point(true, h.x, h.y, true); } // on a bar: A, so its button repeats
        else { h.sel = true; key("Digit1", true); } // on the page: the remote's 1 button, which selects text in the News Channel

      }, HOLD_PRESS_MS);
    }
    // The globe is grabbed where the finger came down: A follows a frame after the pointer, so the game sees it there.
    if (finger.globe) {
      var f = finger;
      f.timer = setTimeout(function () { if (finger !== f || f.multi) { return; } f.a = true; point(true, f.x, f.y, true); }, 60);
    }
  }
  function move(e) {
    e.preventDefault();
    if (e.touches.length === 2 && base !== null) {
      var turn = angle(e.touches) - base;
      call("_pc_set_twist", turn > 180 ? turn - 360 : turn < -180 ? turn + 360 : turn); // clockwise is positive
    }
    if (e.touches.length === 2 && pinch) { twoFingers(e.touches); }
    if (!finger || finger.multi) { return; }
    var t = find(e.touches, finger.id);
    if (!t) { return; }
    var p = where(t);
    finger.x = p[0]; finger.y = p[1]; finger.cx = t.clientX; finger.cy = t.clientY;
    var now = performance.now();
    finger.samples.push({ t: now, x: t.clientX, y: t.clientY });
    while (finger.samples.length > 2 && now - finger.samples[0].t > 3 * SAMPLE_MS) { finger.samples.shift(); }
    point(true, p[0], p[1], finger.a || (finger.hold && !finger.sel));
    if (finger.dots) { // along the speed dots: to the left is more dots (the 1 button), to the right fewer (the 2 button)
      var dd = finger.dots;
      dd.acc += t.clientX - dd.x; dd.x = t.clientX;
      var n = Math.trunc(dd.acc / dd.step);
      if (n) { dd.acc -= n * dd.step; pulses(n < 0 ? "Digit1" : "Digit2", Math.abs(n)); }
      return;
    }
    if (finger.hold) { return; } // a held press: the finger drags on with A down (the game selects the text it passes over)
    if (!finger.globe && !finger.mode && Math.hypot(finger.cx - finger.x0, finger.cy - finger.y0) > TAP_PX) {
      clearTimeout(finger.holdTimer);
      finger.mode = Math.abs(finger.cy - finger.y0) > Math.abs(finger.cx - finger.x0) && hasScroll() ? "scroll" : "swipe";
      if (finger.mode === "scroll") { beginScroll(); }
    }
  }
  function end(e) {
    e.preventDefault();
    if (e.touches.length < 2 && base !== null) { base = null; pinch = null; call("_pc_set_twist", 0); }
    if (!finger || find(e.touches, finger.id)) { return; }
    var f = finger;
    finger = null;
    clearTimeout(f.timer);
    clearTimeout(f.holdTimer);
    if (f.dots) { point(false, f.x, f.y, false); return; }
    if (f.hold) { if (f.sel) { key("Digit1", false); } point(false, f.x, f.y, false); return; } // the held press ends
    var dx = f.cx - f.x0, dy = f.cy - f.y0, ms = performance.now() - f.t0;
    if (f.a) { // the globe: A goes up with the finger still on the last spot, and the game's own spin carries on from there
      point(true, f.x, f.y, false);
      setTimeout(function () { if (!finger) { point(false, f.x, f.y, false); } }, 40);
      return;
    }
    if (f.multi) { point(false, f.x, f.y, false); return; }
    if (f.mode === "scroll" && scroll) { // let go: the page goes on with the finger's speed
      var from2 = null, t2 = performance.now();
      for (var k = 0; k < f.samples.length; k++) { if (t2 - f.samples[k].t <= SAMPLE_MS) { from2 = f.samples[k]; break; } }
      scroll.v = from2 && e.type !== "touchcancel" ? (f.cy - from2.y) / Math.max(16, t2 - from2.t) / scroll.h : 0;
      scroll.free = true;
      point(false, f.x, f.y, false);
      return;
    }
    if (e.type === "touchcancel") { point(false, f.x, f.y, false); return; }
    if (Math.abs(dx) < TAP_PX && Math.abs(dy) < TAP_PX && ms < TAP_MS) {
      // A tap: the pointer rests on the spot for a moment (the News Channel's bars slide in when it points at an edge),
      // then A is held a few frames.
      setTimeout(function () { if (finger) { return; } point(true, f.x, f.y, true);
        setTimeout(function () { if (!finger) { point(false, f.x, f.y, false); } }, HOLD_MS); }, Math.max(40, LEAD_MS - ms));
      return;
    }
    point(false, f.x, f.y, false);
    if (Math.abs(dy) > SWIPE_PX && Math.abs(dy) > 1.5 * Math.abs(dx) && ms < SWIPE_MS) {
      pulse(dy < 0 ? "ArrowDown" : "ArrowUp"); // the finger goes up, the page goes on
    } else if (Math.abs(dx) > SWIPE_PX && Math.abs(dx) > 1.5 * Math.abs(dy) && ms < SWIPE_MS) {
      pulse(dx < 0 ? "ArrowRight" : "ArrowLeft"); // the finger goes left, the next article comes
    }
  }

  // A trackpad's two-finger scroll comes in pixels, often in fractions; a mouse wheel turns in whole notches of a few
  // pixels or more (a line or a page in Firefox). So a fractional step, or a small one, is the trackpad's. Ctrl (a pinch) zooms either way.
  function wheelIsTrackpad(e) { return e.deltaMode === 0 && (e.deltaY % 1 !== 0 || Math.abs(e.deltaY) < 4); }
  function wire() {
    canvas = document.getElementById("canvas");
    if (!canvas) { return; }
    canvas.addEventListener("touchstart", start, { passive: false });
    canvas.addEventListener("touchmove", move, { passive: false });
    canvas.addEventListener("touchend", end, { passive: false });
    canvas.addEventListener("touchcancel", end, { passive: false });
    // No pinch, no double-tap zoom, no scrolling: Safari's own gesture events and the page's touches.
    ["gesturestart", "gesturechange", "gestureend"].forEach(function (type) {
      document.addEventListener(type, function (e) { e.preventDefault(); }, { passive: false });
    });
    document.addEventListener("touchmove", function (e) { if (e.touches.length > 1 || e.scale && e.scale !== 1) { e.preventDefault(); } }, { passive: false });
    document.addEventListener("keydown", function (e) { if (!e.metaKey && !e.ctrlKey) { key(e.code, true); } }, true);
    document.addEventListener("keyup", function (e) { key(e.code, false); }, true);
    document.addEventListener("wheel", function (e) { call("_pc_set_wheel_trackpad", wheelIsTrackpad(e) ? 1 : 0); }, { capture: true, passive: true });
    window.addEventListener("blur", releaseAll);
    document.addEventListener("visibilitychange", function () { if (document.hidden) { releaseAll(); } });
  }
  if (document.readyState === "loading") { document.addEventListener("DOMContentLoaded", wire); } else { wire(); }
})();
