// The Forecast Channel page: its command line and its title.
if (typeof window !== "undefined") {
  window.forecastTall = function () {
    return !/[?&]tall=(0|false|no)\b/.test(location.search) && window.innerHeight > window.innerWidth * 1.15;
  };
}
Module["arguments"] = ["--contents", "/data/contents"];
// The PAL/UK region the bundled offline data is for (the same values as weather/run-offline.bat).
Module["preRun"] = (Module["preRun"] || []).concat([function () {
  ENV["FORECASTCHANNEL_AREA"] = "eur";
  ENV["FORECASTCHANNEL_COUNTRY"] = "0x6E000000";
  ENV["FORECASTCHANNEL_LANG"] = "en";
  // A window taller than wide (a phone held upright) gets a tall screen: 608 units wide and as high as
  // the canvas is (rounded to 2). Sideways, or on a desktop, it is the channel's own 16:9 picture.
  // The shell reloads the page when the window crosses between the two (turning the phone).
  // ?tall=0 keeps the 16:9 picture. shortcut: the shape is picked at start, so a reload loses the channel's place.
  if (window.forecastTall()) {
    document.body.classList.add("tall");
    var box = document.getElementById("canvas").getBoundingClientRect();
    ENV["FORECASTCHANNEL_PORTRAIT_HEIGHT"] = String(Math.min(2000, Math.round(608 * box.height / box.width / 2) * 2));
  }
}]);
if (typeof document !== "undefined") { // pre-js also runs in the pthread workers
  document.body.classList.add("forecast");
}
