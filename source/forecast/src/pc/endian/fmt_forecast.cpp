// Byte order of the Forecast Channel's two downloaded files, forecast.bin and
// short.bin (after LZ77 decompression), as read by the game through the
// structs of include/channel/ForecastData.h.
//
// Both files are big-endian on the console. The game reads them in place with
// struct overlays, so the PC build converts each file once, as soon as it has
// been decompressed, before anything reads it. The CRC that CheckForecastData()
// tests is over the big-endian bytes; the converter checks it while the file is
// still intact and then stores a CRC that makes that test give the same answer
// on the converted bytes (the same trick as fmt_news.cpp).
//
//   ForecastHeader   times, table counts and offsets
//   ForecastEntry[]  id, times, two days (DayForecast) and a week (WeekForecast)
//   SummaryEntry[]   id, time, two days
//   WeatherType[]    weather code, icon, text offset
//   IndexText[]      UV/laundry/pollen code, text offset
//   PlaceEntry[]     id, name/region/country offsets, longitude, latitude
//   ShortHeader      size, CRC, time, country, entry count and offset
//   ShortEntry[]     id, time, weather code
//   text             UTF-16, NUL-terminated
//
// Byte fields and the text itself are handled: every u16 and u32 above and
// every 16-bit character of every text the tables refer to is swapped. The
// format has no magic number, so the game calls these functions itself.

#include <channel/ForecastData.h>

#include <cstdlib>
#include <cstring>

#include <revolution/NET.h>

#include <pc/endian.h>

static_assert(sizeof(ForecastHeader) == 0x58, "ForecastHeader");
static_assert(sizeof(ForecastEntry) == 0x80, "ForecastEntry");
static_assert(sizeof(SummaryEntry) == 0x48, "SummaryEntry");
static_assert(sizeof(DayForecast) == 0x1C, "DayForecast");
static_assert(sizeof(WeekForecast) == 0x8, "WeekForecast");
static_assert(sizeof(WeatherType) == 0x8, "WeatherType");
static_assert(sizeof(IndexText) == 0x8, "IndexText");
static_assert(sizeof(PlaceEntry) == 0x18, "PlaceEntry");
static_assert(sizeof(ShortHeader) == 0x24, "ShortHeader");
static_assert(sizeof(ShortEntry) == 0x18, "ShortEntry");

namespace {

// The CRC covers everything after the CRC field, in both headers.
const u32 kCrcStart = 0xC;

// The file, with a record of the 16-bit units that were swapped already: two
// records may refer to the same text, and a damaged file may make anything
// overlap. (Same approach as NewsFile in fmt_news.cpp.)
class ForecastFile {
public:
    ForecastFile(void* data, u32 size)
        : mBase(static_cast<u8*>(data)), mSize(size), mDone(static_cast<u8*>(std::calloc(size / 2 + 1, 1))) {}
    ~ForecastFile() { std::free(mDone); }
    ForecastFile(const ForecastFile&) = delete;
    ForecastFile& operator=(const ForecastFile&) = delete;

    bool Ok() const { return mDone != nullptr; }
    bool InRange(u32 offset, u32 bytes) const { return offset <= mSize && bytes <= mSize - offset; }

    // `count` records of type T at `offset`, or NULL if they are not in the
    // file or not where the game accepts a table (a multiple of four).
    template <typename T> T* Table(u32 offset, u32 count) {
        if (offset == 0 || (offset & 3) != 0 || count > 0x10000000u / sizeof(T) ||
            !InRange(offset, count * sizeof(T))) {
            return nullptr;
        }
        return reinterpret_cast<T*>(mBase + offset);
    }

    u32 Get32(u32 offset) const {
        if (!InRange(offset, 4)) {
            return 0;
        }
        const u8* p = mBase + offset;
        return static_cast<u32>(p[0]) << 24 | static_cast<u32>(p[1]) << 16 | static_cast<u32>(p[2]) << 8 | p[3];
    }

    void Swap32(u32 offset) {
        if (!InRange(offset, 4)) {
            return;
        }
        u32* p = reinterpret_cast<u32*>(mBase + offset);
        PCEndianSwap(*p);
    }

    void Swap16(u32 offset) {
        if (!InRange(offset, 2)) {
            return;
        }
        u16* p = reinterpret_cast<u16*>(mBase + offset);
        PCEndianSwap(*p);
    }

    // Text at `offset`, NUL-terminated (or `bytes` bytes if an explicit size is
    // given). Offset 0 means "no text".
    void SwapText(u32 offset, u32 bytes = 0) {
        if (offset == 0 || (offset & 1) != 0 || !InRange(offset, 2)) {
            return;
        }
        u32 sized = InRange(offset, bytes) ? offset + bytes : offset;
        for (u32 at = offset; at + 2 <= mSize; at += 2) {
            u16* c = reinterpret_cast<u16*>(mBase + at);
            if (!mDone[at / 2]) {
                mDone[at / 2] = 1;
                PCEndianSwap(*c);
            }
            if (at >= sized && *c == 0) {
                break;
            }
        }
    }

private:
    u8* mBase;
    u32 mSize;
    u8* mDone;
};

void SwapDays(ForecastFile& file, u32 offset, u32 count) {
    for (u32 i = 0; i < count; i++) {
        u32 day = offset + i * sizeof(DayForecast);
        file.Swap16(day + 0x0); // mWeather
        file.Swap16(day + 0x2); // mWeatherParts[0]
        file.Swap16(day + 0x4); // mWeatherParts[1]
        file.Swap16(day + 0x6); // mWeatherParts[2]
        file.Swap16(day + 0x8); // mWeatherParts[3]
    }
}

void SwapWeeks(ForecastFile& file, u32 offset, u32 count) {
    for (u32 i = 0; i < count; i++) {
        file.Swap16(offset + i * sizeof(WeekForecast)); // mWeather
    }
}

} // namespace

extern "C" BOOL PCEndianSwapForecastFile(void* data, u32 size) {
    if (data == nullptr || size < sizeof(ForecastHeader) || (reinterpret_cast<u32>(data) & 3) != 0) {
        return FALSE;
    }
    ForecastFile file(data, size);
    if (!file.Ok()) {
        return FALSE;
    }
    u8* base = static_cast<u8*>(data);

    // The game's CRC test, on the bytes the server signed.
    const bool crcRight = file.Get32(0x8) == NETCalcCRC32(base + kCrcStart, size - kCrcStart);

    // Header: version, size, CRC, open time, closing time, then byte fields
    // (country, language, unit type), then the table counts and offsets.
    file.Swap32(0x00);
    file.Swap32(0x04);
    file.Swap32(0x08);
    file.Swap32(0x0C);
    file.Swap32(0x10);
    for (u32 offset = 0x1C; offset < sizeof(ForecastHeader); offset += 4) {
        file.Swap32(offset);
    }

    ForecastHeader* header = reinterpret_cast<ForecastHeader*>(data);

    if (ForecastEntry* entries = file.Table<ForecastEntry>(header->mForecastOffset, header->mNumForecasts)) {
        for (u32 i = 0; i < header->mNumForecasts; i++) {
            ForecastEntry* entry = &entries[i];
            u32 at = header->mForecastOffset + i * sizeof(ForecastEntry);
            file.Swap32(at + 0x0); // mId
            file.Swap32(at + 0x4); // mTime
            file.Swap32(at + 0x8); // mOffset
            SwapDays(file, at + 0x10, 2);
            SwapWeeks(file, at + 0x48, 7);
            (void)entry;
        }
    }

    if (SummaryEntry* entries = file.Table<SummaryEntry>(header->mSummaryOffset, header->mNumSummaries)) {
        for (u32 i = 0; i < header->mNumSummaries; i++) {
            SummaryEntry* entry = &entries[i];
            u32 at = header->mSummaryOffset + i * sizeof(SummaryEntry);
            file.Swap32(at + 0x0); // mId
            file.Swap32(at + 0x4); // mTime
            SwapDays(file, at + 0x10, 2);
            (void)entry;
        }
    }

    if (WeatherType* types = file.Table<WeatherType>(header->mWeatherTypeOffset, header->mNumWeatherTypes)) {
        for (u32 i = 0; i < header->mNumWeatherTypes; i++) {
            u32 at = header->mWeatherTypeOffset + i * sizeof(WeatherType);
            file.Swap16(at + 0x0); // mCode
            file.Swap16(at + 0x2); // mIcon
            file.Swap32(at + 0x4); // mTextOffset
            file.SwapText(types[i].mTextOffset);
        }
    }

    if (IndexText* texts = file.Table<IndexText>(header->mUVIndexOffset, header->mNumUVIndices)) {
        for (u32 i = 0; i < header->mNumUVIndices; i++) {
            u32 at = header->mUVIndexOffset + i * sizeof(IndexText);
            file.Swap32(at + 0x4);
            file.SwapText(texts[i].mTextOffset);
        }
    }

    if (IndexText* texts = file.Table<IndexText>(header->mLaundryIndexOffset, header->mNumLaundryIndices)) {
        for (u32 i = 0; i < header->mNumLaundryIndices; i++) {
            u32 at = header->mLaundryIndexOffset + i * sizeof(IndexText);
            file.Swap32(at + 0x4);
            file.SwapText(texts[i].mTextOffset);
        }
    }

    if (IndexText* texts = file.Table<IndexText>(header->mPollenIndexOffset, header->mNumPollenIndices)) {
        for (u32 i = 0; i < header->mNumPollenIndices; i++) {
            u32 at = header->mPollenIndexOffset + i * sizeof(IndexText);
            file.Swap32(at + 0x4);
            file.SwapText(texts[i].mTextOffset);
        }
    }

    if (PlaceEntry* places = file.Table<PlaceEntry>(header->mPlaceOffset, header->mNumPlaces)) {
        for (u32 i = 0; i < header->mNumPlaces; i++) {
            u32 at = header->mPlaceOffset + i * sizeof(PlaceEntry);
            file.Swap32(at + 0x0); // mId
            file.Swap32(at + 0x4); // mNameOffset
            file.Swap32(at + 0x8); // mRegionOffset
            file.Swap32(at + 0xC); // mCountryOffset
            file.Swap16(at + 0x10); // mLongitude
            file.Swap16(at + 0x12); // mLatitude
            file.SwapText(places[i].mNameOffset);
            file.SwapText(places[i].mRegionOffset);
            file.SwapText(places[i].mCountryOffset);
        }
    }

    if (header->mMessageOffset != 0) {
        file.SwapText(header->mMessageOffset);
    }

    // Seal the converted file so that the game's CRC test repeats the verdict.
    const u32 crc = NETCalcCRC32(base + kCrcStart, size - kCrcStart);
    *reinterpret_cast<u32*>(base + 0x8) = crcRight ? crc : ~crc;

    // The header is host order now; nothing else needs it.
    (void)header;
    return TRUE;
}

extern "C" BOOL PCEndianSwapShortFile(void* data, u32 size) {
    if (data == nullptr || size < sizeof(ShortHeader) || (reinterpret_cast<u32>(data) & 3) != 0) {
        return FALSE;
    }
    ForecastFile file(data, size);
    if (!file.Ok()) {
        return FALSE;
    }
    u8* base = static_cast<u8*>(data);

    const bool crcRight = file.Get32(0x8) == NETCalcCRC32(base + kCrcStart, size - kCrcStart);

    // version, size, CRC, closing time, country, entry count, entry offset
    file.Swap32(0x00);
    file.Swap32(0x04);
    file.Swap32(0x08);
    file.Swap32(0x10);
    file.Swap32(0x14);
    file.Swap32(0x1C);
    file.Swap32(0x20);

    ShortHeader* header = reinterpret_cast<ShortHeader*>(data);
    if (ShortEntry* entries = file.Table<ShortEntry>(header->mEntryOffset, header->mNumEntries)) {
        for (u32 i = 0; i < header->mNumEntries; i++) {
            u32 at = header->mEntryOffset + i * sizeof(ShortEntry);
            file.Swap32(at + 0x0); // mId
            file.Swap32(at + 0x4); // mTime
            file.Swap16(at + 0xC); // mWeather
            (void)entries;
        }
    }

    const u32 crc = NETCalcCRC32(base + kCrcStart, size - kCrcStart);
    *reinterpret_cast<u32*>(base + 0x8) = crcRight ? crc : ~crc;

    (void)header;
    return TRUE;
}
