// The News Channel page: its command line (Emscripten passes it as argv) and its
// title. The data is preloaded under /data by build.sh.
if (typeof window !== "undefined") {
  window.channelTall = function () {
    return !/[?&]tall=(0|false|no)\b/.test(location.search) && window.innerHeight > window.innerWidth * 1.15;
  };
}
Module["arguments"] = ["--boot", "--dol", "/data/sys/main.dol", "--contents", "/data/contents"];
Module["preRun"] = (Module["preRun"] || []).concat([function () {
  channelSetup("news"); // country, language, area and the save file (region.js)
  // A window taller than wide (a phone held upright) gets a tall screen: 608 units wide and as high as the
  // canvas is (rounded to 2); the 456-line picture stays in the middle. The page keeps that shape when the window
  // changes (the shell fits the canvas into it): no reload. ?tall=0 keeps the 16:9 picture.
  if (window.channelTall()) {
    document.body.classList.add("tall");
    var box = document.getElementById("canvas").getBoundingClientRect();
    var ratio = (box.width > 0 && box.height > 0) ? (box.height / box.width) : (window.innerWidth > 0 ? window.innerHeight / window.innerWidth : 1);
    var tallHeight = Math.max(2, Math.min(2000, Math.round(608 * ratio / 2) * 2));
    ENV["NEWSCHANNEL_PORTRAIT_HEIGHT"] = String(tallHeight);
    window.tallAspect = 608 / tallHeight; // the shell keeps the canvas this shape
  }
}]);
if (typeof document !== "undefined") { // pre-js also runs in the pthread workers
  document.body.classList.add("news");
}
