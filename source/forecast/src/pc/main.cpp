// Entry point of the native PC build of the Forecast Channel.
//
//   forecastchannel            run the game
//   forecastchannel --help     options
//
// The boot driver only prepares what the console has before an application
// starts (the settings, where its files are) and tells the VI backend how to
// ask the game to shut down. Everything else -- memory, video, input, files --
// is set up by the game itself through the SDK calls the backend implements.

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <dirent.h>
#include <sys/stat.h>

#include <SDL3/SDL.h>

#include <pc/enhance.h>
#include <pc/files.h>
#include <pc/os.h>

#include "gx/pc_gx.h"
#include "news/pc_news.h"
#include "pc_config.h"
#include "pc_input.h"
#include "pc_video.h"

// The game's own entry point (src/channel/main.cpp).
void ForecastMain(void);

namespace {

const char* OptionValue(int argc, char** argv, int* index) {
    if (*index + 1 >= argc) {
        std::fprintf(stderr, "%s: option '%s' needs a value\n", argv[0], argv[*index]);
        std::exit(2);
    }
    return argv[++*index];
}

void SetOption(const char* program, const char* option, const char* key, const char* value) {
    if (!PCConfigSet(key, value)) {
        std::fprintf(stderr, "%s: bad value '%s' for %s\n", program, value, option);
        std::exit(2);
    }
}

void PrintVersion() {
    std::printf("forecastchannel (Wii Forecast Channel HAFP v7, native PC build)\n");
    std::printf("  target:   %d-bit x86, wchar_t %d bits, built %s %s\n",
                static_cast<int>(sizeof(void*) * 8), static_cast<int>(sizeof(wchar_t) * 8), __DATE__, __TIME__);
    std::printf("  compiler: gcc %s\n", __VERSION__);
    int sdl = SDL_GetVersion();
    std::printf("  SDL:      %d.%d.%d\n", SDL_VERSIONNUM_MAJOR(sdl), SDL_VERSIONNUM_MINOR(sdl),
                SDL_VERSIONNUM_MICRO(sdl));
}

void PrintHelp(const char* program) {
    std::printf("usage: %s [options]\n", program);
    std::printf("\n");
    std::printf("  --contents DIR   the channel's WAD contents, NN.app (default orig/HAFP/contents)\n");
    std::printf("  --nand-dir DIR   directory used as the Wii's NAND\n");
    std::printf("  --config FILE    settings file (default ./forecastchannel.ini when it exists)\n");
    std::printf("  --lang LANG      language: en ja de fr es it nl, or 0..9\n");
    std::printf("  --wide, --4:3    aspect ratio (also --aspect 16:9|4:3)\n");
    std::printf("  --tv MODE        ntsc pal eurgb60 mpal\n");
    std::printf("  --date DATE      set the clock: YYYY-MM-DDTHH:MM[:SS][Z], 2000 to 2037\n");
    std::printf("  --frames N       exit after N retraces\n");
    std::printf("  --no-window      do not open a window (pacing only)\n");
    std::printf("  --window-size WxH\n");
    std::printf("  --render-scale N 1..8, auto: frame buffer size (enhancement `hires`)\n");
    std::printf("  --msaa N         0, 2, 4 or 8 samples (enhancement `msaa`)\n");
    std::printf("  --screenshot LIST retrace numbers to capture, e.g. 120,600\n");
    std::printf("  --screenshot-dir DIR\n");
    std::printf("  --input SCRIPT   scripted input (see src/pc/pc_input.h)\n");
    std::printf("  --url URL        weather server to download from (default http://fore.wiilink24.com)\n");
    std::printf("  --news-dir DIR   read forecast.bin/short.bin from DIR without the network\n");
    std::printf("  --offline        do not use the network (as --news-dir with its default)\n");
    std::printf("  --purist         turn every PC enhancement off\n");
    std::printf("  --help, --version\n");
    std::printf("\n");
    std::printf("Settings can also come from the settings file and from FORECASTCHANNEL_*\n");
    std::printf("environment variables (see src/pc/pc_config.h).\n");
}

// Closing the window is the console's power button: the game's handler (set
// with OSSetPowerCallback() in SystemInit) asks its main loop to shut down, and
// the game ends in OSShutdownSystem(). Before the game has set a handler there
// is nothing to shut down.
void WindowClosed() {
    if (!PCOSPressPowerButton()) {
        PCExit(0);
    }
}

// The newest forecast.bin below `root`, in the <language>/<country> layout of
// --news-dir. An offline run uses a snapshot of the server, and the channel
// rejects a snapshot that is not for "today" (error FORE000006), so such a
// run starts the clock on the day of the files unless --date says otherwise.
bool NewestForecastFile(const char* root, s64* when) {
    DIR* languages = opendir(root);
    if (languages == nullptr) {
        return false;
    }
    bool found = false;
    s64 newest = 0;
    while (dirent* language = readdir(languages)) {
        if (language->d_name[0] == '.') {
            continue;
        }
        char languagePath[1200];
        std::snprintf(languagePath, sizeof(languagePath), "%s/%s", root, language->d_name);
        DIR* countries = opendir(languagePath);
        if (countries == nullptr) {
            continue;
        }
        while (dirent* country = readdir(countries)) {
            if (country->d_name[0] == '.') {
                continue;
            }
            char file[1400];
            std::snprintf(file, sizeof(file), "%s/%s/forecast.bin", languagePath, country->d_name);
            struct stat st;
            if (stat(file, &st) == 0 && static_cast<s64>(st.st_mtime) > newest) {
                newest = static_cast<s64>(st.st_mtime);
                found = true;
            }
        }
        closedir(countries);
    }
    closedir(languages);
    if (found) {
        *when = newest;
    }
    return found;
}

// --date, or $FORECASTCHANNEL_DATE / $NEWSCHANNEL_DATE (read by the OS layer).
bool DateWasGiven() {
    if (const char* env = std::getenv("FORECASTCHANNEL_DATE")) {
        if (env[0] != '\0') {
            return true;
        }
    }
    if (const char* env = std::getenv("NEWSCHANNEL_DATE")) {
        if (env[0] != '\0') {
            return true;
        }
    }
    return false;
}

} // namespace

int main(int argc, char** argv) {
    PCConfig* config = PCGetConfig();
    bool offline = false;
    bool newsDirNamed = false;
    bool dateGiven = false;

    // --config first: the other options override the file.
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--config") == 0) {
            const char* file = OptionValue(argc, argv, &i);
            if (!PCConfigLoad(file)) {
                std::fprintf(stderr, "%s: cannot read config file '%s'\n", argv[0], file);
                return 2;
            }
        }
    }

    for (int i = 1; i < argc; i++) {
        const char* arg = argv[i];
        if (std::strcmp(arg, "--help") == 0 || std::strcmp(arg, "-h") == 0) {
            PrintHelp(argv[0]);
            return 0;
        } else if (std::strcmp(arg, "--version") == 0) {
            PrintVersion();
            return 0;
        } else if (std::strcmp(arg, "--config") == 0) {
            i++; // handled above
        } else if (std::strcmp(arg, "--contents") == 0 || std::strcmp(arg, "--contents-dir") == 0) {
            SetOption(argv[0], arg, "contents", OptionValue(argc, argv, &i));
        } else if (std::strcmp(arg, "--frames") == 0) {
            const char* value = OptionValue(argc, argv, &i);
            char* end;
            long frames = std::strtol(value, &end, 10);
            if (end == value || *end != '\0' || frames <= 0) {
                std::fprintf(stderr, "%s: bad value '%s' for --frames\n", argv[0], value);
                return 2;
            }
            config->maxFrames = static_cast<s32>(frames);
        } else if (std::strcmp(arg, "--no-window") == 0) {
            config->noWindow = true;
        } else if (std::strcmp(arg, "--input") == 0) {
            const char* script = OptionValue(argc, argv, &i);
            if (!PCInputSetScript(script)) {
                std::fprintf(stderr, "%s: bad value '%s' for --input (see src/pc/pc_input.h)\n", argv[0], script);
                return 2;
            }
        } else if (std::strcmp(arg, "--screenshot") == 0) {
            const char* frames = OptionValue(argc, argv, &i);
            if (!PCGXRequestScreenshots(frames)) {
                std::fprintf(stderr, "%s: bad value '%s' for --screenshot (retrace numbers, e.g. 120,600)\n",
                             argv[0], frames);
                return 2;
            }
        } else if (std::strcmp(arg, "--screenshot-dir") == 0) {
            PCGXSetScreenshotDir(OptionValue(argc, argv, &i));
        } else if (std::strcmp(arg, "--date") == 0) {
            const char* value = OptionValue(argc, argv, &i);
            s64 when = 0;
            if (!PCOSParseDate(value, &when)) {
                std::fprintf(stderr, "%s: bad value '%s' for --date (YYYY-MM-DDTHH:MM[:SS][Z], 2000 to 2037)\n",
                             argv[0], value);
                return 2;
            }
            PCOSSetClock(when);
            dateGiven = true;
        } else if (std::strcmp(arg, "--nand-dir") == 0) {
            SetOption(argv[0], arg, "nand", OptionValue(argc, argv, &i));
        } else if (std::strcmp(arg, "--url") == 0) {
            if (!PCNewsSetUrl(OptionValue(argc, argv, &i))) {
                std::fprintf(stderr, "%s: --url needs an http(s) URL\n", argv[0]);
                return 2;
            }
        } else if (std::strcmp(arg, "--news-dir") == 0) {
            PCNewsSetDir(OptionValue(argc, argv, &i));
            newsDirNamed = true;
        } else if (std::strcmp(arg, "--offline") == 0) {
            offline = true;
        } else if (std::strcmp(arg, "--lang") == 0) {
            SetOption(argv[0], arg, "language", OptionValue(argc, argv, &i));
        } else if (std::strcmp(arg, "--wide") == 0) {
            SetOption(argv[0], arg, "aspect", "16:9");
        } else if (std::strcmp(arg, "--4:3") == 0) {
            SetOption(argv[0], arg, "aspect", "4:3");
        } else if (std::strcmp(arg, "--aspect") == 0) {
            SetOption(argv[0], arg, "aspect", OptionValue(argc, argv, &i));
        } else if (std::strcmp(arg, "--tv") == 0) {
            SetOption(argv[0], arg, "tv", OptionValue(argc, argv, &i));
        } else if (std::strcmp(arg, "--render-scale") == 0) {
            SetOption(argv[0], arg, "render_scale", OptionValue(argc, argv, &i));
        } else if (std::strcmp(arg, "--msaa") == 0) {
            SetOption(argv[0], arg, "msaa", OptionValue(argc, argv, &i));
        } else if (std::strcmp(arg, "--window-size") == 0) {
            const char* value = OptionValue(argc, argv, &i);
            unsigned width = 0, height = 0;
            char tail = '\0';
            if (std::sscanf(value, "%ux%u%c", &width, &height, &tail) != 2 || width < 64 || height < 64 ||
                width > 16384 || height > 16384) {
                std::fprintf(stderr, "%s: bad value '%s' for --window-size (WIDTHxHEIGHT, e.g. 1280x720)\n",
                             argv[0], value);
                return 2;
            }
            config->windowWidth = static_cast<u16>(width);
            config->windowHeight = static_cast<u16>(height);
        } else if (std::strcmp(arg, "--purist") == 0) {
            PCSetPurist(true);
        } else if (std::strcmp(arg, "--enhance") == 0) {
            const char* value = OptionValue(argc, argv, &i);
            char name[64];
            const char* equals = value != nullptr ? std::strchr(value, '=') : nullptr;
            size_t length = value == nullptr ? 0 : equals != nullptr ? static_cast<size_t>(equals - value)
                                                                    : std::strlen(value);
            bool on = equals == nullptr || std::strcmp(equals + 1, "0") != 0;
            if (length == 0 || length >= sizeof(name)) {
                std::fprintf(stderr, "%s: --enhance needs NAME or NAME=0|1\n", argv[0]);
                return 2;
            }
            std::memcpy(name, value, length);
            name[length] = '\0';
            if (!PCEnhancementSet(name, on)) {
                std::fprintf(stderr, "%s: unknown enhancement '%s'\n", argv[0], name);
                return 2;
            }
        } else {
            std::fprintf(stderr, "%s: unknown option '%s'\n", argv[0], arg);
            PrintHelp(argv[0]);
            return 2;
        }
    }

    if (config->contentsDir[0] != '\0') {
        PCSetContentsDir(config->contentsDir);
    }
    if (config->nandDir[0] != '\0') {
        PCSetNandDir(config->nandDir);
    }

    // The weather comes from the WiiLink server unless a local mirror is named.
    PCNewsUseHttp(!offline && !newsDirNamed);

    // Offline, the files are a snapshot; see NewestForecastFile().
    if (!PCNewsUsesHttp() && !dateGiven && !DateWasGiven()) {
        const char* dir = PCNewsGetDir();
        s64 when = 0;
        if (dir[0] != '\0' && NewestForecastFile(dir, &when)) {
            PCOSSetClock(when);
            std::printf("offline: the clock starts at the date of the newest forecast.bin in %s\n", dir);
        }
    }

    PrintVersion();

    // Events only; VIInit() adds video when the game opens its screen.
    if (!SDL_Init(SDL_INIT_EVENTS)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    std::printf("contents: %s\nnand:     %s\n", PCGetContentsDir(), PCGetNandDir());
    std::printf("Calling the game's main()...\n");
    std::fflush(stdout);

    PCVISetCloseHandler(WindowClosed);

    // Does not return: the game's main loop ends in OSShutdownSystem(),
    // OSReturnToMenu() or OSRestart(), or the VI backend ends the process
    // (--frames, or a window that was closed and a game that did not react).
    ForecastMain();
    PCExit(0);
}
