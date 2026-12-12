// The page's input layer (a pre-js for both channel pages, main thread only).
//
// SDL, in this build, gets no finger from a touch screen (it only follows a mouse that has entered the window) and,
// on iOS, never has the keyboard focus the game asks for before it reads a key. So the page reads fingers and keys
// itself and tells the game through exported functions (pc_set_touch, pc_set_key, pc_set_twist; src/pc/sdk/vi.cpp):
//
//  - One finger is the Wii Remote's pointer. On the globe it also holds A, so dragging spins the globe; everywhere
//    else the pointer follows the finger and A is a click when the finger lifts (a tap). A quick swipe up or down
//    presses the control pad's down or up: the next or the previous page of the Forecast Channel, the headline list.
//  - A second finger turned around the first twists the globe (the remote's twist; Q and E do it on a keyboard).
//  - Every key (a keyboard, the on-screen buttons) is passed on too, so the shortcuts work without keyboard focus.
//  - The page cannot be pinched, double-tapped or scrolled.
if (typeof window !== "undefined") (function () {
  var TAP_PX = 14, SWIPE_PX = 48, TAP_MS = 600, SWIPE_MS = 800, HOLD_MS = 110, LEAD_MS = 240;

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
  function find(list, id) {
    for (var i = 0; i < list.length; i++) { if (list[i].identifier === id) { return list[i]; } }
    return null;
  }
  function angle(touches) {
    return Math.atan2(touches[1].clientY - touches[0].clientY, touches[1].clientX - touches[0].clientX) * 180 / Math.PI;
  }

  function start(e) {
    e.preventDefault();
    if (e.touches.length === 2) { base = angle(e.touches); }
    if (finger) { return; }
    var t = e.changedTouches[0], p = where(t);
    finger = { id: t.identifier, x0: t.clientX, y0: t.clientY, x: p[0], y: p[1], cx: t.clientX, cy: t.clientY,
               t0: performance.now(), globe: call("_pc_globe_screen") === 1, a: false, timer: 0 };
    point(true, p[0], p[1], false);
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
    if (!finger) { return; }
    var t = find(e.touches, finger.id);
    if (!t) { return; }
    var p = where(t);
    finger.x = p[0]; finger.y = p[1]; finger.cx = t.clientX; finger.cy = t.clientY;
    point(true, p[0], p[1], finger.a);
  }
  function end(e) {
    e.preventDefault();
    if (e.touches.length < 2 && base !== null) { base = null; call("_pc_set_twist", 0); }
    if (!finger || find(e.touches, finger.id)) { return; }
    var f = finger;
    finger = null;
    clearTimeout(f.timer);
    var dx = f.cx - f.x0, dy = f.cy - f.y0, ms = performance.now() - f.t0;
    if (f.a) { // the globe: let go after a few frames, wherever the finger is
      setTimeout(function () { if (!finger) { point(false, f.x, f.y, false); } }, 40);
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
