// Country, language and save data for both channel pages (a pre-js: it runs before the program starts).
// The channels' own settings are the console's: a country number (the Wii Settings list, with the extra
// ones the WiiLink servers answer for), a language, and a product area that picks the region's behaviour.
// This picks them from the browser, once, and keeps them with the (tiny) save file in localStorage.
//   ?region=DE or ?region=78     the country (two-letter ISO code, or the Wii's number); also kept for next time.
//                                ?country= means the same
//   ?lang=de or ?lang=3          the language (two-letter code, or the Wii's number: 0 ja, 1 en, 2 de, 3 fr,
//                                4 es, 5 it, 6 nl); also kept
// Only those exact shapes are read; anything else is ignored, and what reaches the program is always a number
// from the tables here, never the text of the address.
//   ?reset                       forget the country, the language and the save file, and start over
if (typeof window !== "undefined") (function () {
  // ISO 3166 -> the Wii's country number. Only countries the WiiLink forecast server answers for
  // (checked with HEAD requests; 253 Puerto Rico and the African/Pacific ones it does not serve map below).
  var NUMBER = {
    JP: 1, BQ: 3, FK: 4, SX: 7, AI: 8, AG: 9, AR: 10, AW: 11, BS: 12, BB: 13, BZ: 14, BO: 15, BR: 16, VG: 17,
    CA: 18, KY: 19, CL: 20, CO: 21, CR: 22, DM: 23, DO: 24, EC: 25, SV: 26, GF: 27, GD: 28, GP: 29, GT: 30,
    GY: 31, HT: 32, HN: 33, JM: 34, MQ: 35, MX: 36, MS: 37, AN: 38, CW: 38, NI: 39, PA: 40, PY: 41, PE: 42,
    KN: 43, LC: 44, VC: 45, SR: 46, TT: 47, TC: 48, US: 49, UY: 50, VI: 51, VE: 52, PR: 49,
    AM: 53, BY: 54, GE: 55, XK: 56, FO: 63, AL: 64, AU: 65, AT: 66, BE: 67, BA: 68, BW: 69, BG: 70, HR: 71,
    CY: 72, CZ: 73, DK: 74, EE: 75, FI: 76, FR: 77, DE: 78, GR: 79, HU: 80, IS: 81, IE: 82, IT: 83, LV: 84,
    LS: 85, LI: 86, LT: 87, LU: 88, MK: 89, MT: 90, ME: 91, MZ: 92, NA: 93, NL: 94, NZ: 95, NO: 96, PL: 97,
    PT: 98, RO: 99, RU: 100, RS: 101, SK: 102, SI: 103, ZA: 104, ES: 105, SZ: 106, SE: 107, CH: 108, TR: 109,
    GB: 110, ZM: 111, ZW: 112, AZ: 113, MR: 114, ML: 115, NE: 116, TD: 117, SD: 118, ER: 119, SO: 121,
    AD: 122, GG: 124, IM: 125, JE: 126, MC: 127, TW: 128, KH: 129, LA: 130, MN: 131, MM: 132, NP: 133,
    VN: 134, KP: 135, KR: 136, BD: 137, BT: 138, BN: 139, MV: 140, LK: 141, TL: 142, IO: 143, HK: 144,
    MO: 145, CK: 146, NU: 147, MP: 149, AS: 150, GU: 151, ID: 152, SG: 153, TH: 154, PH: 155, MY: 156,
    BL: 157, MF: 158, PM: 159, CN: 160, AF: 161, KZ: 162, KG: 163, PK: 164, TJ: 165, TM: 166, UZ: 167,
    AE: 168, IN: 169, EG: 170, OM: 171, QA: 172, KW: 173, SA: 174, SY: 175, BH: 176, IR: 178, IQ: 179,
    IL: 180, MD: 207, UA: 208, MA: 219
  };
  var LANGS = ["ja", "en", "de", "fr", "es", "it", "nl"]; // the console's language numbers
  var DEFAULT_COUNTRY = 49; // the United States (the Wii's country 049), when the browser names no country the servers cover

  // The three regions the channels behave differently in: Japan, the Americas, and Europe, which the
  // console lumps in with the rest of the world.
  function area(n) { return n === 1 ? "jpn" : (n >= 3 && n <= 52) || n === 253 ? "usa" : "eur"; }
  // Languages the servers (HEAD-checked) and the channels' region offer. Russia: English only.
  function languages(n) {
    if (n === 100) { return [1]; }
    var a = area(n);
    return a === "jpn" ? [0, 1] : a === "usa" ? [1, 3, 4] : [1, 2, 3, 4, 5, 6];
  }

  function fromBrowser() {
    var list = (navigator.languages && navigator.languages.length ? navigator.languages : [navigator.language || "en"]);
    var country = 0, tags = [];
    for (var i = 0; i < list.length; i++) {
      var region = "";
      try {
        var loc = new Intl.Locale(list[i]);
        region = loc.region || (loc.maximize && loc.maximize().region) || "";
      } catch (e) { /* a tag the browser does not know */ }
      if (!country && NUMBER[region]) { country = NUMBER[region]; }
      tags.push(String(list[i]).split("-")[0].toLowerCase());
    }
    return { country: country || DEFAULT_COUNTRY, tags: tags };
  }
  function pickLanguage(country, tags) {
    var allowed = languages(country);
    for (var i = 0; i < tags.length; i++) {
      var n = LANGS.indexOf(tags[i]);
      if (n >= 0 && allowed.indexOf(n) >= 0) { return n; }
    }
    return 1;
  }
  function parseCountry(text) {
    if (!text) { return 0; }
    if (/^\d{1,3}$/.test(text)) { var n = +text; return n >= 1 && n <= 254 ? n : 0; }
    return /^[A-Za-z]{2}$/.test(text) && NUMBER.hasOwnProperty(text.toUpperCase()) ? NUMBER[text.toUpperCase()] : 0;
  }
  function parseLang(text) { // the language's index in LANGS, or -1
    if (!text) { return -1; }
    if (/^[0-6]$/.test(text)) { return +text; }
    return /^[A-Za-z]{2}$/.test(text) ? LANGS.indexOf(text.toLowerCase()) : -1;
  }
  function get(key) { try { return localStorage.getItem(key); } catch (e) { return null; } }
  function set(key, value) { try { localStorage.setItem(key, value); } catch (e) { /* storage full or blocked */ } }
  function param(name) {
    var m = new RegExp("[?&]" + name + "(?:=([^&]*))?(?:&|$)").exec(location.search);
    if (!m) { return null; }
    try { return decodeURIComponent(m[1] || ""); } catch (e) { return ""; } // a broken %-escape reads as empty
  }

  // The country, language and area for this visit (kept from the first one, so the save file's country matches).
  function region() {
    if (param("reset") !== null) {
      ["channel.region", "channel.save.forecast", "channel.save.news"].forEach(function (k) {
        try { localStorage.removeItem(k); } catch (e) { /* blocked */ }
      });
      if (history.replaceState) { history.replaceState(null, "", location.href.replace(/([?&])reset(=[^&#]*)?&?/, "$1").replace(/[?&](?=#|$)/, "")); }
    }
    var kept = null;
    try { kept = JSON.parse(get("channel.region")); } catch (e) { /* none */ }
    if (!kept || !(kept.country >= 1 && kept.country <= 254) || !(kept.lang >= 0 && kept.lang <= 6)) { kept = null; }
    var found = fromBrowser();
    var country = parseCountry(param("region")) || parseCountry(param("country")) || (kept && kept.country) || found.country;
    var lang = parseLang(param("lang"));
    if (lang < 0 || languages(country).indexOf(lang) < 0) {
      lang = kept && kept.country === country && languages(country).indexOf(kept.lang) >= 0 ? kept.lang
           : pickLanguage(country, found.tags);
    }
    set("channel.region", JSON.stringify({ country: country, lang: lang }));
    return { country: country, lang: lang, area: area(country) };
  }

  // --- the save file ("noerase/savedata.dat", 32 bytes) in localStorage ---
  var NAND = "/nand";
  function b64(bytes) {
    var s = "";
    for (var i = 0; i < bytes.length; i++) { s += String.fromCharCode(bytes[i]); }
    return btoa(s);
  }
  function unb64(text) {
    var s = atob(text), bytes = new Uint8Array(s.length);
    for (var i = 0; i < s.length; i++) { bytes[i] = s.charCodeAt(i); }
    return bytes;
  }
  function saved(dir, out) { // every file under a .../data/noerase/ folder
    var names;
    try { names = FS.readdir(dir); } catch (e) { return out; }
    names.forEach(function (name) {
      if (name === "." || name === "..") { return; }
      var path = dir + "/" + name, st = FS.stat(path);
      if (FS.isDir(st.mode)) { saved(path, out); }
      else if (path.indexOf("/data/noerase/") > 0 && st.size <= 4096) { out[path] = b64(FS.readFile(path)); }
    });
    return out;
  }
  function persist(program) {
    var key = "channel.save." + program, last = get(key) || "";
    var files = {};
    try { files = JSON.parse(last) || {}; } catch (e) { /* damaged: start again */ }
    Object.keys(files).forEach(function (path) {
      FS.mkdirTree(path.substring(0, path.lastIndexOf("/")));
      FS.writeFile(path, unb64(files[path]));
    });
    function save() {
      var now = JSON.stringify(saved(NAND, {}));
      if (now !== last && now !== "{}") { last = now; set(key, now); }
    }
    setInterval(save, 2000);
    addEventListener("pagehide", save);
    document.addEventListener("visibilitychange", function () { if (document.hidden) { save(); } });
  }

  // Sets the program's environment (country, language, area, where its NAND is) and restores its save file.
  // Call it from preRun.
  window.channelSetup = function (program) {
    var r = region();
    var country = "0x" + ((r.country << 24) >>> 0).toString(16).toUpperCase().padStart(8, "0");
    ["FORECASTCHANNEL_", "NEWSCHANNEL_"].forEach(function (p) {
      ENV[p + "AREA"] = r.area;
      ENV[p + "COUNTRY"] = country;
      ENV[p + "LANG"] = LANGS[r.lang];
      ENV[p + "NAND"] = NAND;
    });
    FS.mkdirTree(NAND);
    persist(program);
    return r;
  };
})();
