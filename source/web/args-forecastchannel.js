// The Forecast Channel page: its command line and its title.
if (typeof window !== "undefined") {
  window.channelTall = function () {
    return !/[?&]tall=(0|false|no)\b/.test(location.search) && window.innerHeight > window.innerWidth * 1.15;
  };
}
Module["arguments"] = ["--contents", "/data/contents"];
// Country, language, area and the save file come from region.js (the browser's locale, kept for next visit).
Module["preRun"] = (Module["preRun"] || []).concat([function () {
  channelSetup("forecast");
  // A window taller than wide (a phone held upright) gets a tall screen: 608 units wide and as high as
  // the canvas is (rounded to 2). Sideways, or on a desktop, it is the channel's own 16:9 picture.
  // The page keeps that shape when the window changes (the shell fits the canvas into it): no reload.
  // ?tall=0 keeps the 16:9 picture. shortcut: the shape is picked at start; turning the phone leaves the tall screen small in a wide window.
  if (window.channelTall()) {
    document.body.classList.add("tall");
    var box = document.getElementById("canvas").getBoundingClientRect();
    var ratio = (box.width > 0 && box.height > 0) ? (box.height / box.width) : (window.innerWidth > 0 ? window.innerHeight / window.innerWidth : 1);
    var tallHeight = Math.max(2, Math.min(2000, Math.round(608 * ratio / 2) * 2));
    ENV["FORECASTCHANNEL_PORTRAIT_HEIGHT"] = String(tallHeight);
    window.tallAspect = 608 / tallHeight; // the shell keeps the canvas this shape
  }
}]);
if (typeof document !== "undefined") { // pre-js also runs in the pthread workers
  document.body.classList.add("forecast");
}
