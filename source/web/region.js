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
  // IANA time zone -> ISO country, for the countries above (tools/make_tz.py writes it from the system's tz database).
  // The browser's zone says where the person is; its language does not ("en-US" is the language of half the world).
  var ZONES = {};
  (function (byCountry) {
    Object.keys(byCountry).forEach(function (cc) {
      byCountry[cc].split(" ").forEach(function (zone) { ZONES[zone] = cc; });
    });
  })({
    AD: "Europe/Andorra",
    AE: "Asia/Dubai",
    AF: "Asia/Kabul",
    AG: "America/Antigua",
    AI: "America/Anguilla",
    AL: "Europe/Tirane",
    AM: "Asia/Yerevan",
    AR: "America/Argentina/Buenos_Aires America/Argentina/Catamarca America/Argentina/ComodRivadavia America/Argentina/Cordoba America/Argentina/Jujuy America/Argentina/La_Rioja America/Argentina/Mendoza America/Argentina/Rio_Gallegos America/Argentina/Salta America/Argentina/San_Juan America/Argentina/San_Luis America/Argentina/Tucuman America/Argentina/Ushuaia America/Buenos_Aires America/Catamarca America/Cordoba America/Jujuy America/Mendoza America/Rosario",
    AS: "Pacific/Pago_Pago Pacific/Samoa US/Samoa",
    AT: "Europe/Vienna",
    AU: "Antarctica/Macquarie Australia/ACT Australia/Adelaide Australia/Brisbane Australia/Broken_Hill Australia/Canberra Australia/Currie Australia/Darwin Australia/Eucla Australia/Hobart Australia/LHI Australia/Lindeman Australia/Lord_Howe Australia/Melbourne Australia/NSW Australia/North Australia/Perth Australia/Queensland Australia/South Australia/Sydney Australia/Tasmania Australia/Victoria Australia/West Australia/Yancowinna",
    AW: "America/Aruba",
    AZ: "Asia/Baku",
    BA: "Europe/Sarajevo",
    BB: "America/Barbados",
    BD: "Asia/Dacca Asia/Dhaka",
    BE: "Europe/Brussels",
    BG: "Europe/Sofia",
    BH: "Asia/Bahrain",
    BL: "America/St_Barthelemy",
    BN: "Asia/Brunei",
    BO: "America/La_Paz",
    BQ: "America/Kralendijk",
    BR: "America/Araguaina America/Bahia America/Belem America/Boa_Vista America/Campo_Grande America/Cuiaba America/Eirunepe America/Fortaleza America/Maceio America/Manaus America/Noronha America/Porto_Acre America/Porto_Velho America/Recife America/Rio_Branco America/Santarem America/Sao_Paulo Brazil/Acre Brazil/DeNoronha Brazil/East Brazil/West",
    BS: "America/Nassau",
    BT: "Asia/Thimbu Asia/Thimphu",
    BW: "Africa/Gaborone",
    BY: "Europe/Minsk",
    BZ: "America/Belize",
    CA: "America/Atikokan America/Blanc-Sablon America/Cambridge_Bay America/Creston America/Dawson America/Dawson_Creek America/Edmonton America/Fort_Nelson America/Glace_Bay America/Goose_Bay America/Halifax America/Inuvik America/Iqaluit America/Moncton America/Montreal America/Nipigon America/Pangnirtung America/Rainy_River America/Rankin_Inlet America/Regina America/Resolute America/St_Johns America/Swift_Current America/Thunder_Bay America/Toronto America/Vancouver America/Whitehorse America/Winnipeg America/Yellowknife Canada/Atlantic Canada/Central Canada/Eastern Canada/Mountain Canada/Newfoundland Canada/Pacific Canada/Saskatchewan Canada/Yukon",
    CH: "Europe/Zurich",
    CK: "Pacific/Rarotonga",
    CL: "America/Coyhaique America/Punta_Arenas America/Santiago Chile/Continental Chile/EasterIsland Pacific/Easter",
    CN: "Asia/Chongqing Asia/Chungking Asia/Harbin Asia/Kashgar Asia/Shanghai Asia/Urumqi",
    CO: "America/Bogota",
    CR: "America/Costa_Rica",
    CW: "America/Curacao",
    CY: "Asia/Famagusta Asia/Nicosia Europe/Nicosia",
    CZ: "Europe/Prague",
    DE: "Atlantic/Jan_Mayen Europe/Berlin Europe/Busingen",
    DK: "Europe/Copenhagen",
    DM: "America/Dominica",
    DO: "America/Santo_Domingo",
    EC: "America/Guayaquil Pacific/Galapagos",
    EE: "Europe/Tallinn",
    EG: "Africa/Cairo",
    ER: "Africa/Asmara",
    ES: "Africa/Ceuta Atlantic/Canary Europe/Madrid",
    FI: "Europe/Helsinki",
    FK: "Atlantic/Stanley",
    FO: "Atlantic/Faeroe Atlantic/Faroe",
    FR: "Europe/Paris",
    GB: "Europe/Belfast Europe/London",
    GD: "America/Grenada",
    GE: "Asia/Tbilisi",
    GF: "America/Cayenne",
    GG: "Europe/Guernsey",
    GP: "America/Guadeloupe",
    GR: "Europe/Athens",
    GT: "America/Guatemala",
    GU: "Pacific/Guam",
    GY: "America/Guyana",
    HK: "Asia/Hong_Kong",
    HN: "America/Tegucigalpa",
    HR: "Europe/Zagreb",
    HT: "America/Port-au-Prince",
    HU: "Europe/Budapest",
    ID: "Asia/Jakarta Asia/Jayapura Asia/Makassar Asia/Pontianak Asia/Ujung_Pandang",
    IE: "Europe/Dublin",
    IL: "Asia/Jerusalem Asia/Tel_Aviv",
    IM: "Europe/Isle_of_Man",
    IN: "Asia/Calcutta Asia/Kolkata",
    IO: "Indian/Chagos",
    IQ: "Asia/Baghdad",
    IR: "Asia/Tehran",
    IS: "Atlantic/Reykjavik",
    IT: "Europe/Rome",
    JE: "Europe/Jersey",
    JM: "America/Jamaica",
    JP: "Asia/Tokyo",
    KG: "Asia/Bishkek",
    KH: "Asia/Phnom_Penh",
    KN: "America/St_Kitts",
    KP: "Asia/Pyongyang",
    KR: "Asia/Seoul",
    KW: "Asia/Kuwait",
    KY: "America/Cayman",
    KZ: "Asia/Almaty Asia/Aqtau Asia/Aqtobe Asia/Atyrau Asia/Oral Asia/Qostanay Asia/Qyzylorda",
    LA: "Asia/Vientiane",
    LC: "America/St_Lucia",
    LI: "Europe/Vaduz",
    LK: "Asia/Colombo",
    LS: "Africa/Maseru",
    LT: "Europe/Vilnius",
    LU: "Europe/Luxembourg",
    LV: "Europe/Riga",
    MA: "Africa/Casablanca",
    MC: "Europe/Monaco",
    MD: "Europe/Chisinau Europe/Tiraspol",
    ME: "Europe/Podgorica",
    MF: "America/Marigot",
    MK: "Europe/Skopje",
    ML: "Africa/Bamako",
    MM: "Asia/Rangoon Asia/Yangon",
    MN: "Asia/Choibalsan Asia/Hovd Asia/Ulaanbaatar Asia/Ulan_Bator",
    MO: "Asia/Macao Asia/Macau",
    MP: "Pacific/Saipan",
    MQ: "America/Martinique",
    MR: "Africa/Nouakchott",
    MS: "America/Montserrat",
    MT: "Europe/Malta",
    MV: "Indian/Maldives",
    MX: "America/Bahia_Banderas America/Cancun America/Chihuahua America/Ciudad_Juarez America/Ensenada America/Hermosillo America/Matamoros America/Mazatlan America/Merida America/Mexico_City America/Monterrey America/Ojinaga America/Santa_Isabel America/Tijuana Mexico/BajaNorte Mexico/BajaSur Mexico/General",
    MY: "Asia/Kuala_Lumpur Asia/Kuching",
    MZ: "Africa/Maputo",
    NA: "Africa/Windhoek",
    NE: "Africa/Niamey",
    NI: "America/Managua",
    NL: "Europe/Amsterdam",
    NO: "Europe/Oslo",
    NP: "Asia/Kathmandu Asia/Katmandu",
    NU: "Pacific/Niue",
    NZ: "Antarctica/South_Pole Pacific/Auckland Pacific/Chatham",
    OM: "Asia/Muscat",
    PA: "America/Coral_Harbour America/Panama",
    PE: "America/Lima",
    PH: "Asia/Manila",
    PK: "Asia/Karachi",
    PL: "Europe/Warsaw",
    PM: "America/Miquelon",
    PR: "America/Puerto_Rico America/Virgin",
    PT: "Atlantic/Azores Atlantic/Madeira Europe/Lisbon",
    PY: "America/Asuncion",
    QA: "Asia/Qatar",
    RO: "Europe/Bucharest",
    RS: "Europe/Belgrade",
    RU: "Asia/Anadyr Asia/Barnaul Asia/Chita Asia/Irkutsk Asia/Kamchatka Asia/Khandyga Asia/Krasnoyarsk Asia/Magadan Asia/Novokuznetsk Asia/Novosibirsk Asia/Omsk Asia/Sakhalin Asia/Srednekolymsk Asia/Tomsk Asia/Ust-Nera Asia/Vladivostok Asia/Yakutsk Asia/Yekaterinburg Europe/Astrakhan Europe/Kaliningrad Europe/Kirov Europe/Moscow Europe/Samara Europe/Saratov Europe/Ulyanovsk Europe/Volgograd",
    SA: "Asia/Riyadh",
    SD: "Africa/Khartoum",
    SE: "Europe/Stockholm",
    SG: "Asia/Singapore",
    SI: "Europe/Ljubljana",
    SK: "Europe/Bratislava",
    SO: "Africa/Mogadishu",
    SR: "America/Paramaribo",
    SV: "America/El_Salvador",
    SX: "America/Lower_Princes",
    SY: "Asia/Damascus",
    SZ: "Africa/Mbabane",
    TC: "America/Grand_Turk",
    TD: "Africa/Ndjamena",
    TH: "Asia/Bangkok",
    TJ: "Asia/Dushanbe",
    TL: "Asia/Dili",
    TM: "Asia/Ashgabat Asia/Ashkhabad",
    TR: "Asia/Istanbul Europe/Istanbul",
    TT: "America/Port_of_Spain",
    TW: "Asia/Taipei",
    UA: "Europe/Kiev Europe/Kyiv Europe/Simferopol Europe/Uzhgorod Europe/Zaporozhye",
    US: "America/Adak America/Anchorage America/Atka America/Boise America/Chicago America/Denver America/Detroit America/Fort_Wayne America/Indiana/Indianapolis America/Indiana/Knox America/Indiana/Marengo America/Indiana/Petersburg America/Indiana/Tell_City America/Indiana/Vevay America/Indiana/Vincennes America/Indiana/Winamac America/Indianapolis America/Juneau America/Kentucky/Louisville America/Kentucky/Monticello America/Knox_IN America/Los_Angeles America/Louisville America/Menominee America/Metlakatla America/New_York America/Nome America/North_Dakota/Beulah America/North_Dakota/Center America/North_Dakota/New_Salem America/Phoenix America/Shiprock America/Sitka America/Yakutat Pacific/Honolulu Pacific/Johnston US/Alaska US/Aleutian US/Arizona US/Central US/East-Indiana US/Eastern US/Hawaii US/Indiana-Starke US/Michigan US/Mountain US/Pacific",
    UY: "America/Montevideo",
    UZ: "Asia/Samarkand Asia/Tashkent",
    VC: "America/St_Vincent",
    VE: "America/Caracas",
    VG: "America/Tortola",
    VI: "America/St_Thomas",
    VN: "Asia/Ho_Chi_Minh Asia/Saigon",
    ZA: "Africa/Johannesburg",
    ZM: "Africa/Lusaka",
    ZW: "Africa/Harare"
  });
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

  // Where the browser is: its time zone first; then a language tag that names a country ("es-AR"); then the country a
  // bare language is most likely from ("es" is taken as Spain: the last resort).
  function fromBrowser() {
    var list = (navigator.languages && navigator.languages.length ? navigator.languages : [navigator.language || "en"]);
    var country = 0, tagged = 0, guessed = 0, tags = [];
    try {
      var zone = Intl.DateTimeFormat().resolvedOptions().timeZone;
      if (zone && ZONES[zone] && NUMBER[ZONES[zone]]) { country = NUMBER[ZONES[zone]]; }
    } catch (e) { /* no time zone */ }
    for (var i = 0; i < list.length; i++) {
      var region = "", named = "";
      try {
        var loc = new Intl.Locale(list[i]);
        named = loc.region || "";
        region = named || (loc.maximize && loc.maximize().region) || "";
      } catch (e) { /* a tag the browser does not know */ }
      if (!tagged && NUMBER[named]) { tagged = NUMBER[named]; }
      if (!guessed && NUMBER[region]) { guessed = NUMBER[region]; }
      tags.push(String(list[i]).split("-")[0].toLowerCase());
    }
    return { country: country || tagged || guessed || DEFAULT_COUNTRY, tags: tags };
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
    var asked = parseCountry(param("region")) || parseCountry(param("country"));
    // A country asked for in the address is kept for next time. One the page worked out is looked for again on every
    // visit (a trip, a new time zone, an earlier wrong guess); the city saved for another country is then forgotten.
    var manual = !!asked || !!(kept && kept.manual);
    var country = asked || (kept && kept.manual && kept.country) || found.country;
    if (kept && kept.country !== country) {
      ["channel.save.forecast", "channel.save.news"].forEach(function (k) {
        try { localStorage.removeItem(k); } catch (e) { /* blocked */ }
      });
      kept = null;
    }
    var lang = parseLang(param("lang"));
    if (lang < 0 || languages(country).indexOf(lang) < 0) {
      lang = kept && languages(country).indexOf(kept.lang) >= 0 ? kept.lang : pickLanguage(country, found.tags);
    }
    set("channel.region", JSON.stringify({ country: country, lang: lang, manual: manual }));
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
