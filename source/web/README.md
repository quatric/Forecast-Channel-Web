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
* There is no on-screen pad (Back, Home and the like, which also showed on the loading screens): the game's own buttons,
  taps and gestures do it all. A keyboard still sends the keys: the arrows, A (Enter), B (X), HOME (Escape), News:
  Slides (S), Globe (G), Yes (Y), No (N); Forecast: + (=) and − (-).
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

- **Country**: the browser's time zone says where it is (`America/Argentina/Buenos_Aires` is Argentina, whatever the
  language is: `en-US` is the language of half the world; the table comes from the system's tz database,
  `tools/make_tz.py`). Without a zone it knows, the first browser language with a region (`es-AR` is Argentina) is used,
  and last a bare language's likeliest country (`de` is guessed as Germany, `es` as Spain). It gives the Wii country number (the Wii Settings list, plus the extra numbers the WiiLink forecast server answers for,
  checked with HEAD requests: 171 of the 254 numbers AnyGlobe-Changer lists). Countries it does not serve (most of
  Africa and the Pacific) start on the United States (country 049), which is also where a browser that names no country starts.
- **Use my location** (the pin button, top right): picks the country from the device's position, once, only when pressed.
  The browser asks first; the page then names the country it found and asks before using it. It is kept like a country
  given in the address (`manual`, so no later guess replaces it), and a city saved for another country is forgotten.
  The position is looked up inside the page against Natural Earth's 1:110m outlines (`tools/make_borders.py`, public
  domain), with the nearest outline edge or time zone city (`tools/make_tz.py points`) for shores and small islands; it
  is not sent anywhere and not kept. The outlines are coarse: a place on a river border (Posadas, Windsor) can come out
  as the country across it, and one the forecast does not serve is told so and left alone.
- **Area**: Japan (1), the Americas (3 to 52) and everything else (Europe and the rest of the world) are the three
  regions the channels behave differently in: units, text, the city list, and the languages offered.
- **Language**: the browser's, if the region offers it (Japan: Japanese or English; the Americas: English, French,
  Spanish; Europe: English, German, French, Spanish, Italian, Dutch; Russia: English), else English.
- `?region=DE` (or `?country=DE`; a two-letter ISO code or the Wii's country number), `?lang=de` (a two-letter code or
  the Wii's language number: 0 ja, 1 en, 2 de, 3 fr, 4 es, 5 it, 6 nl) and `?reset` (forget all of it, and the save file)
  work on both pages. A country asked for this way is kept for the next visit; one the page worked out is worked out
  again every visit (the saved city is forgotten when the country changes), so the save file's country always matches.
  Only those exact shapes are read (`region.js`: two letters, or up to three digits in range); anything else is
  ignored, and the program only ever gets numbers from the page's own tables, never the address's text.
- The **save file** (`noerase/savedata.dat`, 32 bytes) lives in `/nand` and is copied to `localStorage` every 2 seconds
  and when the page is hidden, and restored at start. The Forecast Channel's city and units, and the News Channel's
  language, stay.
- First run goes straight to the region and the city: the browser's clock is the date (the console's "Is this date and
  time correct?" is skipped in both channels) and the language is the browser's (the News Channel's language list is
  only shown when the news file itself asks for it). On a tall screen the region and city lists run from just under the
  title at the top to the bottom bar (`WeatherAddress.cpp`; the title sits below the sound button, which the page's
  `FORECASTCHANNEL_TOP_INSET` leaves room for).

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

It is automatic: `channelTall()` in `args-forecastchannel.js` and `args-newschannel.js` (window height over 1.15 times its
width) picks the shape when the page starts, and the shape is kept for the life of the page: turning the phone, switching apps or resizing the window does not
reload anything. `sizeCanvas()` in `shell.html` fits the canvas (CSS size only, the game's buffer stays as SDL made it) into
the free area at the shape's proportions. `?tall=0` keeps the 16:9 picture.

A tap shorter than a frame is missed by the game (it polls input once per frame); `touch.js` holds a tap for a few frames.
To test with a script, hold the key or the mouse button for 150 ms or more.

## Touch, keys and sound (`touch.js`, the pre-js for both pages)

SDL, in this build, gets no finger from a touch screen (it follows a mouse that has entered the window) and, on iOS,
never has the keyboard focus the game asks for before it reads a key. So the page reads fingers and keys itself and
tells the game through exported functions in `src/pc/sdk/vi.cpp` (`pc_set_touch`, `pc_set_key`, `pc_set_twist`,
`pc_globe_screen`); the game thread reads them from shared memory (`PCVIGetPointer`, `PCVIGetMouseButtons`,
`PCVIGetKey`, `PCVIGetTwist`).

- **One finger** is the remote's pointer. On the globe it also holds A, so dragging spins it. Elsewhere the pointer
  follows the finger (the News Channel's bars slide in when it points at an edge) and lifting it is a click.
  `PCVIMarkGlobe()` (called while the globe takes input: `WeatherAround::CalcActive`, the News Channel's globe layout)
  tells the page which of the two it is.
- **Dragging a News Channel list or article**, or the Forecast Channel's region and city list, acts like holding B and gliding
  the pointer (`pc_set_scroll`, `PointerScroll.cpp`, `DragScroll.cpp`; the Forecast Channel marks its list with
  `PCVIMarkList()`, `pc_list_screen`): it follows the finger and coasts on after the lift. A swipe sideways presses the control pad's right or left (the next or
  previous article); a swipe up or down on the Forecast Channel presses down or up.
- **A swipe along the slide show's speed dots** presses the remote's 1 (to the left, more dots) or 2 (to the right, fewer); `pc_dots_zone` tells the page where they are.
- **Pinching** with two fingers presses plus or minus (text size; the globe's zoom): one press each time the distance between the
  fingers changes by a factor of 1.3, so it feels the same on any screen. Moving both fingers up or down over the globe presses the
  tilt buttons, one press for each 4.5% of the canvas's height (24 to 48 px). A touch does only one of the two: the first 16 px of
  movement decide (the clearer one wins), so a pinch does not tilt the globe and a slide does not zoom it. Turning the fingers
  round the other way cancels the presses still waiting.
- **Holding a finger still** (about 0.4 s) on a bar holds A, so the game's buttons repeat while it rests (the arrow buttons);
  on the page it holds the remote's 1 button, and dragging on from there underlines the article text (the game's own
  selection, `MainScreen::StartDrag`).
- **Lifting a finger on the globe** lets A go at once; the game's own spin carries the globe on.
- On a tall (portrait) screen the buttons for the sound and the full screen are small and faint in the top right corner, over the
  game's own bar (there is no black strip above the picture); turning
  the phone reloads the page so the other layout (tall or wide) is picked.
- **Two fingers**: hold one on the globe (that is A) and turn a second around it; clockwise turns the globe clockwise.
  The game reads it as the remote's twist and turns the globe past 30 degrees of it. On a keyboard hold A on the globe
  and hold E (clockwise) or Q (counterclockwise).
- **Mouse wheel** on the globe zooms (plus or minus); a trackpad's two-finger scroll tilts it as before. `touch.js` tells the two
  apart from the wheel event (`pc_set_wheel_trackpad`).
- **Keys** (a keyboard, the on-screen buttons) are passed on too, so the shortcuts work without keyboard focus.
- The page cannot be pinched, double-tapped to zoom or scrolled.
- **Sound button** (the note in the corner): the game's `AudioContext` is wrapped (`shell.html`) so its output goes through
  a gain the button closes, and a tap resumes it (browsers start audio suspended). It is kept in `localStorage`.
  The Full (corner symbol) and sound buttons sit side by side at the top right. Text on the page uses the Rodin font
  (`web/fonts/*.woff2`, copied in by `assemble_site.sh`; the font is a commercial one and is not in git).
  "Wii Menu" in either channel reloads the page (`OSReturnToMenu`/`OSRestart` in `os.cpp`).
  The Full button is hidden on iOS (no full screen for a page) and in an installed app.

## Installing on a home screen

Both pages are web apps (`manifest.webmanifest`, `display: standalone`, the `apple-mobile-web-app-*` tags, a
translucent status bar under `viewport-fit=cover`), so the address bar is gone when it is added to the home screen.
The server must send the manifest as `application/manifest+json`: Caddy does not know `.webmanifest`, and with
`nosniff` Safari then ignores it (`deploy/Caddyfile.container`).

## The News Channel on a tall screen

The News Channel asks for the same tall screen (`NEWSCHANNEL_PORTRAIT_HEIGHT`). Its frame is 456 lines high in a hundred
places, so every screen still draws into a 456-line picture in the middle (`GetScreenInset()` lines above and below;
`GetScreenHeight()` stays 456) and the default scissor clips to it. The paper behind everything is stretched over the whole screen (`Draw2D_Tex`, and `Draw2D_FillSurround` for screens
that draw none), and the bars along the top and the bottom of a layout move out to the screen's edges (`PaneButton`, hit
areas with them). The article text runs from the top of the screen to its bottom (`kArticleTop()` in `MainScreen.cpp`). The section and headline lists start under the top bar and run to the bottom one (`listPos` in `MainScreen.cpp`, `Ticker::Layout`), so a phone shows eleven headlines where the 16:9 picture shows four; the "between the bars" limits for taps and drags (63 to 393 on the 456-line picture) widen by `GetScreenInset()` on each side. The globe, behind the article and in its own view, is not clipped and
fills the screen (its camera takes the whole height). The pointer maps to the whole window and its y stays in the picture's
0 to 456 lines (`KPADRect`), the fader, the cursor effect and the boot ortho cover the whole screen, and the GX layer takes
frame heights over 1024 lines (12-bit copy rectangles; the fade texture and MEM2 are larger in the web build).
No pad is shown (the game's own buttons, taps and swipes do it all).

## Error reporting

The pages report script errors and program aborts to Sentry, so a crash on someone's device does not go unnoticed.
`sentry.js` loads `vendor/sentry.browser.min.js` (Sentry's browser SDK, kept in this repo so the page needs no third
party script) and starts it with the DSN from `<meta name="sentry-dsn">` in `site/<site>/head.html`. `build.sh` and
`deploy/assemble_site.sh` copy both files next to the page.

It is written not to get in the game's way: it is ES5 and feature-tests the browser first (a browser too old for the SDK
skips it), a missing or blocked SDK file is silent, and nothing it does can throw into the page. It sends nothing when the
browser sends Do Not Track or Global Privacy Control, no IP address or other personal data (`sendDefaultPii` is off), no
performance traces, and only errors from this site's own files (not extensions or injected scripts).
