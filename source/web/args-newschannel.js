// The News Channel page: its command line (Emscripten passes it as argv) and its
// title. The data is preloaded under /data by build.sh.
Module["arguments"] = ["--boot", "--dol", "/data/sys/main.dol", "--contents", "/data/contents"];
if (typeof document !== "undefined") { // pre-js also runs in the pthread workers
  document.body.classList.add("news");
}
