# Browser (WebAssembly) port

> **Status:** tested in a desktop Chromium pane and its 375x812 phone emulation, not yet
> on a real phone.
> * **News Channel:** boots, draws, takes input, downloads the 24 hourly files live through the proxy and shows "Updated 00:xx ago".
> * **Forecast Channel:** boots, draws, downloads its weather files live through the proxy and shows the forecast.
> * Not checked: sound (needs a tap first), real touch, memory use on a phone.
> * A tap shorter than one frame is lost: each on-screen button holds its key for at least 100 ms.

The News Channel and the Forecast Channel run in a web page: the same decompiled
game code as the Windows ports, compiled with Emscripten. WebGL 2 draws the
picture, SDL3 takes the input and the sound, and the game's own main loop runs
on a worker thread. It is built for phones and tablets as well as desktops.

## Build

Requirements: Emscripten (`emcmake`), CMake 3.24+, Ninja, and Python 3 with
`libWiiPy` (`pip install libWiiPy`; set `PYTHON` to the interpreter that has it).

```sh
PYTHON=python3 source/web/build.sh \
  --news "News Channel (PAL) (WiiLink).wad" \
  --forecast "Forecast Channel (PAL) (WiiLink).wad" \
  --out build-web
```

The script checks the WADs (title ID and the SHA-1 of every file it uses),
preloads the channel data and the bundled offline news and forecast files, and
writes `index.html`, `newschannel.*` and `forecastchannel.*` into `build-web/`.

## Run

The page needs cross-origin isolation (threads). Serve it with the bundled server
and open it on the device:

```sh
python3 source/web/serve.py build-web 8080
```

Then open `http://<this computer's address>:8080/` on the phone (same Wi-Fi).

**Keep `build-web/` private.** It contains Nintendo's channel files. Do not put
it on a public website.

## Phone and tablet

* The canvas follows the screen (device pixel ratio capped at 2).
* Touch is the pointer: a tap is the A button of the Wii Remote.
* The on-screen pad (shown on touch screens) sends the keys the game uses: the
  arrows, A (Enter), B (X), HOME (Escape), News: Slides (S), Globe (G), Yes (Y),
  No (N); Forecast: + (=) and − (-).
* The "Full" button goes full screen (and asks for landscape where allowed).
* In portrait the page asks you to turn the phone sideways.

## Limits

* Live data: the page asks its own server for `/proxy/news/...` and `/proxy/forecast/...`, and
  `serve.py` forwards those to WiiLink (`news.wiilink.ca`, `fore.wiilink24.com`), because the
  mirrors send no `Access-Control-Allow-Origin` header and a browser cannot call them directly.
  Host the page with `serve.py` (or add the same two forwards to your own server). On a plain
  static host the proxy paths do not exist and the channels fall back to the bundled offline
  files, which are a snapshot (the News Channel then shows "Updated 144:xx ago").
* No MSAA on the web (WebGL 2 refuses the resolve blit the EFB copy needs).
* WebGL 2 has no dual-source blending, texture LOD bias or logic ops. Those few
  GX effects draw as plain blends (see `shortcut:` comments in `src/pc/gx/`).
* Saved settings (the NAND) are not kept between visits yet; they are lost on
  reload.

## Site files (search engines, link previews, installing)

`web/site/forecast/` and `web/site/news/` hold what each site needs when it has its own address
(`forecast.quatricsoftware.com`, `news.quatricsoftware.com`): `head.html` (title, description, canonical,
Open Graph, Twitter card, JSON-LD) and `body.html` (the text a crawler or screen reader reads) are put
into the page by CMake; `robots.txt`, `sitemap.xml`, `llms.txt`, `manifest.webmanifest`, `_headers`
(the COOP/COEP headers a static host must send) and the icons are copied to the site root next to
`index.html` (the channel's page, renamed). `tools/make_icons.py` makes the icons from the cover art and
the two small sprites (`--sun`, `--news-icon`).

A site needs `/proxy/forecast/` (or `/proxy/news/`) on its own server, as `serve.py` does; without it the
channel falls back to the old offline files.

## Country, language and the save file

`region.js` (a pre-js for both pages) picks the console's settings once, from the browser, and keeps them:

- **Country**: the first browser language with a region (`en-GB` is the United Kingdom; `de` is guessed as Germany)
  gives the Wii country number (the Wii Settings list, plus the extra numbers the WiiLink forecast server answers for,
  checked with HEAD requests: 171 of the 254 numbers AnyGlobe-Changer lists). Countries it does not serve (most of
  Africa and the Pacific) start on the United Kingdom.
- **Area**: Japan (1), the Americas (3 to 52) and everything else (Europe and the rest of the world) are the three
  regions the channels behave differently in: units, text, the city list, and the languages offered.
- **Language**: the browser's, if the region offers it (Japan: Japanese or English; the Americas: English, French,
  Spanish; Europe: English, German, French, Spanish, Italian, Dutch; Russia: English), else English.
- `?region=DE` (or `?country=DE`; a two-letter ISO code or the Wii's country number), `?lang=de` (a two-letter code or
  the Wii's language number: 0 ja, 1 en, 2 de, 3 fr, 4 es, 5 it, 6 nl) and `?reset` (forget all of it, and the save file)
  work on both pages; the country and language are kept for the next visit, so the save file's country always matches.
  Only those exact shapes are read (`region.js`: two letters, or up to three digits in range); anything else is
  ignored, and the program only ever gets numbers from the page's own tables, never the address's text.
- The **save file** (`noerase/savedata.dat`, 32 bytes) lives in `/nand` and is copied to `localStorage` every 2 seconds
  and when the page is hidden, and restored at start. The Forecast Channel's city and units, and the News Channel's
  language, stay.
- First run is the console's: the Forecast Channel asks for the date, then the region and the city (the old
  convenience of taking the first city is off in the web build); the News Channel shows its language list once
  (`sFirstBoot` in `d_s_news.cpp`), starting on the browser's language.

Country 100 (Russia) has English only, and the News Channel lists what the news file offers. Both channels' servers
answer for every language, but only the ones the region's own text covers are picked.

## Tall (portrait) screen: first slice

The Forecast Channel page, in a window taller than wide (a phone held upright), asks for a 608-wide screen as high as the phone
(`FORECASTCHANNEL_PORTRAIT_HEIGHT`, 600 to 2000 lines). The game's layouts are still authored for 456 lines, so:

- a layout draws 1:1 in the middle of the tall screen (the picture behind it, the globe, fills the rest);
- panes that hug the top or bottom edge (the button bars) move out to the edges of the screen, and so do their
  hit areas (`PortraitEdgeShift` in `System.h`);
- the pointer maps to the whole window, and the screen is always the narrow (4:3) one.
- the hub: the blue base fills the screen; the top belt (CURRENT, the city) and the bottom strip (the logo, the
  date) move to the edges with the button bars (`gPortraitBand`: panes past it from the centre count as edge furniture),
  and the weather pages keep their size but their panes spread apart vertically (`SpreadPage`, `ButtonGroup.cpp`);
- the globe: its grab area, label area and legend follow the screen's height (`WeatherAround.cpp`).

The settings, city-picker and question screens fill the screen with their own background (`ButtonGroup::FillScreen`)
and their list moves down with the centred layout (`PortraitShift` in `WeatherAddress.cpp`).

Known gap: the News Channel has no portrait mode yet.

## Twisting the globe

On the console you turn the globe by holding A on it and twisting the Wii Remote. Both channels read the remote's
twist from `status.horizon` and turn the globe past 30 degrees of it. Here:

- on a touch screen, hold one finger on the globe (that is A) and turn a second finger around it (`twist.js`; clockwise
  turns the globe clockwise). The page sees both fingers, the game only the one that becomes the mouse, so the page
  tells it the angle through `pc_set_twist` (`src/pc/sdk/vi.cpp`);
- on a keyboard, hold A (Enter, Space, Z or the mouse) on the globe and hold E (clockwise) or Q (counterclockwise).

It is automatic: `forecastTall()` in `args-forecastchannel.js` (window height over 1.15 times its width) picks the shape
when the page starts, and `shell.html` reloads the page when turning the phone or resizing the window crosses it
(the channel's place is lost). `?tall=0` keeps the 16:9 picture.

A tap shorter than a frame is missed by the game (it polls input once per frame); real touch taps last longer.
To test with a script, hold the key or the mouse button for 150 ms or more.
