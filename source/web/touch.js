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
//  - Two fingers: moving them apart or together presses plus or minus (the text size, the globe's zoom), moving them
//    up or down on the globe presses the control pad's up or down (its angle).
//  - Lifting a finger that is still moving on the globe lets it coast: the pointer goes on with the finger's speed and
//    slows down (a flick spins the globe on, capped so it never runs away); touching the globe stops it.
//  - A second finger turned around the first twists the globe (the remote's twist; Q and E do it on a keyboard).
//  - Every key (a keyboard, the on-screen buttons) is passed on too, so the shortcuts work without keyboard focus.
//  - The page cannot be pinched, double-tapped or scrolled.
if (typeof window !== "undefined") (function () {
  var HOLD_PRESS_MS = 380, TAP_PX = 14, SWIPE_PX = 48, TAP_MS = 600, SWIPE_MS = 800, HOLD_MS = 110, LEAD_MS = 240;
  // The coasting globe: speeds in pixels per millisecond, friction per 16 ms, and the part of the canvas the pointer may
  // use (it goes round to the other side at the edge, short of the game's buttons and bars there).
  var FLING_MIN = 0.35, FLING_MAX = 2.2, FRICTION = 0.95, FLING_STOP = 0.05, SAMPLE_MS = 90;
  var BOX_X = [0.06, 0.94], BOX_Y = [0.16, 0.84];
  var PINCH_PX = 34, TILT_PX = 34, SCROLL_FRICTION = 0.94, SCROLL_STOP = 0.012;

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
  function releaseAll() { Object.keys(held).forEach(function (sc) { call("_pc_set_key", Number(sc), 0); }); held = {}; }
  function pulse(code) { key(code, true); setTimeout(function () { key(code, false); }, HOLD_MS); }

  // --- fingers ----------------------------------------------------------------------------------------------------
  var canvas = null, finger = null, base = null;

  function where(t) {
    var r = canvas.getBoundingClientRect();
    return [(t.clientX - r.left) / r.width, (t.clientY - r.top) / r.height];
  }
  function point(on, x, y, a) { call("_pc_set_touch", on ? 1 : 0, x, y, a ? 1 : 0); }
  // A dragged list: the game scrolls by the finger's movement while B is held; after the finger lifts the page coasts.
  var scroll = null;
  function hasScroll() { var m = mod(); return !!m && typeof m._pc_set_scroll === "function"; }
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
      } else {
        g.v *= Math.pow(SCROLL_FRICTION, dt / 16);
        if (Math.abs(g.v * g.h) < SCROLL_STOP) { stopScroll(); return; }
        d = g.v * dt;
      }
      call("_pc_set_scroll", d || 1e-6); // exactly 0 would mean "no finger": the game would scroll by where the pointer is
    }, 16);
  }
  var fling = null;
  function stopFling() {
    if (!fling) { return; }
    clearInterval(fling.timer);
    var g = fling;
    fling = null;
    point(true, g.x, g.y, false);
    setTimeout(function () { if (!finger && !fling) { point(false, g.x, g.y, false); } }, 40);
  }
  function startFling(x, y, vx, vy) { // x, y in canvas fractions, speeds in canvas fractions per ms
    var r = canvas.getBoundingClientRect();
    fling = { x: x, y: y, vx: vx, vy: vy, last: performance.now(), pause: 0, r: r, timer: 0 };
    fling.timer = setInterval(function () {
      var g = fling;
      if (!g) { return; }
      var now = performance.now(), dt = Math.min(50, now - g.last);
      g.last = now;
      if (g.pause) { // A is up while the pointer is put on the other side
        if (now >= g.pause) { g.pause = 0; point(true, g.x, g.y, true); }
        return;
      }
      var damp = Math.pow(FRICTION, dt / 16);
      g.vx *= damp; g.vy *= damp;
      if (Math.hypot(g.vx * g.r.width, g.vy * g.r.height) < FLING_STOP) { stopFling(); return; }
      g.x += g.vx * dt; g.y += g.vy * dt;
      var wrapped = false;
      if (g.x > BOX_X[1]) { g.x = BOX_X[0] + (g.x - BOX_X[1]); wrapped = true; }
      else if (g.x < BOX_X[0]) { g.x = BOX_X[1] - (BOX_X[0] - g.x); wrapped = true; }
      if (g.y > BOX_Y[1]) { g.y = BOX_Y[0] + (g.y - BOX_Y[1]); wrapped = true; }
      else if (g.y < BOX_Y[0]) { g.y = BOX_Y[1] - (BOX_Y[0] - g.y); wrapped = true; }
      if (wrapped) { point(true, g.x, g.y, false); g.pause = now + 50; return; }
      point(true, g.x, g.y, true);
    }, 16);
  }
  function find(list, id) {
    for (var i = 0; i < list.length; i++) { if (list[i].identifier === id) { return list[i]; } }
    return null;
  }
  function angle(touches) {
    return Math.atan2(touches[1].clientY - touches[0].clientY, touches[1].clientX - touches[0].clientX) * 180 / Math.PI;
  }

  function dist(touches) { return Math.hypot(touches[1].clientX - touches[0].clientX, touches[1].clientY - touches[0].clientY); }
  var pinch = null; // two fingers: the last distance and middle, and what has not yet made a key press
  function start(e) {
    e.preventDefault();
    stopFling();
    stopScroll();
    if (e.touches.length === 2) {
      base = angle(e.touches);
      pinch = { d: dist(e.touches), y: (e.touches[0].clientY + e.touches[1].clientY) / 2, zoom: 0, tilt: 0 };
      if (finger) { // the first finger stops pointing: A up, the globe is not dragged any more
        finger.multi = true;
        clearTimeout(finger.timer);
        if (finger.a) { finger.a = false; point(true, finger.x, finger.y, false); }
      }
    }
    if (finger) { return; }
    var t = e.changedTouches[0], p = where(t);
    finger = { id: t.identifier, x0: t.clientX, y0: t.clientY, x: p[0], y: p[1], cx: t.clientX, cy: t.clientY,
               t0: performance.now(), globe: call("_pc_globe_screen") === 1, a: false, timer: 0, samples: [] };
    point(true, p[0], p[1], false);
    if (!finger.globe) { // a finger that stays: A is held, so the game's buttons repeat (the arrows page on faster and faster)
      var h = finger;
      h.holdTimer = setTimeout(function () {
        if (finger !== h || h.mode || h.multi) { return; }
        h.hold = true;
        point(true, h.x, h.y, true);
      }, HOLD_PRESS_MS);
    }
    // The globe is grabbed where the finger came down: A follows a frame after the pointer, so the game sees it there.
    if (finger.globe) {
      var f = finger;
      f.timer = setTimeout(function () { f.a = true; point(true, f.x, f.y, true); }, 60);
    }
  }
  function move(e) {
    e.preventDefault();
    if (e.touches.length === 2 && base !== null) {
      var turn = angle(e.touches) - base;
      call("_pc_set_twist", turn > 180 ? turn - 360 : turn < -180 ? turn + 360 : turn); // clockwise is positive
    }
    if (e.touches.length === 2 && pinch) {
      var d = dist(e.touches), my = (e.touches[0].clientY + e.touches[1].clientY) / 2;
      pinch.zoom += d - pinch.d; pinch.tilt += my - pinch.y; pinch.d = d; pinch.y = my;
      while (pinch.zoom > PINCH_PX) { pinch.zoom -= PINCH_PX; pulse("Equal"); }
      while (pinch.zoom < -PINCH_PX) { pinch.zoom += PINCH_PX; pulse("Minus"); }
      if (call("_pc_globe_screen") === 1) {
        while (pinch.tilt > TILT_PX) { pinch.tilt -= TILT_PX; pulse("ArrowDown"); }
        while (pinch.tilt < -TILT_PX) { pinch.tilt += TILT_PX; pulse("ArrowUp"); }
      }
    }
    if (!finger || finger.multi) { return; }
    var t = find(e.touches, finger.id);
    if (!t) { return; }
    var p = where(t);
    finger.x = p[0]; finger.y = p[1]; finger.cx = t.clientX; finger.cy = t.clientY;
    var now = performance.now();
    finger.samples.push({ t: now, x: t.clientX, y: t.clientY });
    while (finger.samples.length > 2 && now - finger.samples[0].t > 3 * SAMPLE_MS) { finger.samples.shift(); }
    point(true, p[0], p[1], finger.a || finger.hold);
    if (!finger.globe && !finger.mode && Math.hypot(finger.cx - finger.x0, finger.cy - finger.y0) > TAP_PX) {
      clearTimeout(finger.holdTimer);
      if (finger.hold) { finger.hold = false; point(true, p[0], p[1], false); } // it moved on: not a press any more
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
    if (f.hold) { point(false, f.x, f.y, false); return; } // the held press ends
    var dx = f.cx - f.x0, dy = f.cy - f.y0, ms = performance.now() - f.t0;
    if (f.a) { // the globe: coast on if the finger was still moving, else let go after a few frames
      var now = performance.now(), from = null;
      for (var i = 0; i < f.samples.length; i++) { if (now - f.samples[i].t <= SAMPLE_MS) { from = f.samples[i]; break; } }
      if (from && e.type !== "touchcancel") {
        var span = Math.max(16, now - from.t), r = canvas.getBoundingClientRect();
        var vx = (f.cx - from.x) / span, vy = (f.cy - from.y) / span, speed = Math.hypot(vx, vy);
        if (speed >= FLING_MIN) {
          var k = Math.min(1, FLING_MAX / speed);
          startFling(f.x, f.y, vx * k / r.width, vy * k / r.height);
          return;
        }
      }
      setTimeout(function () { if (!finger && !fling) { point(false, f.x, f.y, false); } }, 40);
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
    window.addEventListener("blur", releaseAll);
  }
  if (document.readyState === "loading") { document.addEventListener("DOMContentLoaded", wire); } else { wire(); }
})();
