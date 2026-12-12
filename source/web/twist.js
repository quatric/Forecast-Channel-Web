// Twisting the globe (a pre-js for both channel pages). On the console you turn the globe by holding A on it and
// twisting the Wii Remote; here you hold a finger on it and turn a second finger around the first. The page sees
// the two fingers (the game only sees the one that becomes the mouse), so it tells the game how far they have
// turned about each other since the second one touched down; the game reads that as the remote's twist
// (pc_set_twist in src/pc/sdk/vi.cpp, PCVIGetTwist). Q and E do the same on a keyboard.
if (typeof window !== "undefined") (function () {
  var base = null; // the fingers' angle when the second one touched down

  function angle(touches) {
    return Math.atan2(touches[1].clientY - touches[0].clientY, touches[1].clientX - touches[0].clientX) * 180 / Math.PI;
  }
  function send(degrees) {
    if (typeof Module !== "undefined" && typeof Module._pc_set_twist === "function") { Module._pc_set_twist(degrees); }
  }
  function wire() {
    var canvas = document.getElementById("canvas");
    if (!canvas) { return; }
    canvas.addEventListener("touchstart", function (e) {
      if (e.touches.length === 2) { base = angle(e.touches); }
    }, { passive: true });
    canvas.addEventListener("touchmove", function (e) {
      if (e.touches.length !== 2 || base === null) { return; }
      var turn = angle(e.touches) - base;
      send(turn > 180 ? turn - 360 : turn < -180 ? turn + 360 : turn); // clockwise on the screen is positive
    }, { passive: true });
    ["touchend", "touchcancel"].forEach(function (type) {
      canvas.addEventListener(type, function (e) {
        if (e.touches.length < 2 && base !== null) { base = null; send(0); }
      }, { passive: true });
    });
  }
  if (document.readyState === "loading") { document.addEventListener("DOMContentLoaded", wire); } else { wire(); }
})();
