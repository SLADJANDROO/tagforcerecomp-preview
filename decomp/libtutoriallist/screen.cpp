/* libtutoriallist swaps: running the Tutorial list screen: the per-frame step, its input, the page layout and the keyed lookups. */
#include "tutoriallist.h"

using namespace libtutoriallist;

/* The per-page fields of the state, read through the guest address: the page number is the low nibble of the flag byte and the
 * original does not limit it to the two pages, so the access must not go through the arrays' bounds. */
static uint16_t &pageField(SwapCtx &x, uint32_t fieldOffset, uint32_t page) {
    return x.at<uint16_t>(x.addr(data::ListState + fieldOffset) + 2 * page);
}
static uint16_t &pageEntry(SwapCtx &x, uint32_t page, uint32_t position) {
    return x.at<uint16_t>(x.addr(data::ListState + offsetof(ListState, entries)) + page * sizeof(ListState::entries[0]) + 2 * position);
}

/* FUN_08efe894(key, table, count, stride): binary search of a halfword key in a table of count records sorted by their first
 * halfword; stride is the size of a record in bytes. Returns the record number, or -1. */
static void swap_FindKey(SwapCtx &x) {
    const int32_t stride = static_cast<int32_t>(x.arg(3));
    const uint32_t key = x.arg(0) & 0xFFFF, table = x.arg(1);
    const int32_t halfwordsPerRecord = (stride >= 0 ? stride : stride + 1) >> 1;
    int32_t high = static_cast<int32_t>(x.arg(2)) - 1, low = 0;
    x.c->r[t0] = halfwordsPerRecord;
    x.c->r[a2] = high;
    x.c->r[a3] = 0;
    if (high < 0) { x.ret(0xFFFFFFFFu); return; }
    x.c->r[a0] = key;
    for (;;) {
        const int32_t sum = low + high;
        const int32_t middle = (sum >= 0 ? sum : sum + 1) >> 1;
        const int64_t product = static_cast<int64_t>(middle) * halfwordsPerRecord;
        x.c->hi = static_cast<uint32_t>(product >> 32);
        x.c->lo = static_cast<uint32_t>(product);
        const uint32_t found = x.at<uint16_t>(table + static_cast<uint32_t>(product) * 2);
        x.c->r[v0] = static_cast<uint32_t>(middle);
        x.c->r[v1] = found;
        if (found == key) { x.ret(static_cast<uint32_t>(middle)); return; }
        const bool below = found < key;
        x.c->r[at] = below;
        if (below) low = middle + 1; else high = middle - 1;
        x.c->r[a3] = static_cast<uint32_t>(low);
        x.c->r[a2] = static_cast<uint32_t>(high);
        x.c->r[at] = high < low;
        if (high < low) break;
        x.c->r[v1] = static_cast<uint32_t>(low + high);
    }
    x.ret(0xFFFFFFFFu);
}
static SwapReg reg_FindKey({"libtutoriallist.FindKey", MODULE, fn::FindKey, swap_FindKey, true});

/* FUN_08efe570: polled while the list loads. Nothing happens while a load is in progress. With no finished load recorded it asks
 * StartFileLoad for the file; when that reports a file already there, one finished load is recorded. A recorded finished load is
 * consumed. Returns 1 only when it consumed one. */
static void swap_TakeFinishedLoad(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    Resources &res = resources(x);
    const uint32_t flags = res.loadFlags;
    x.c->r[v0] = upperHalf(x, offsetof(Resources, loadFlags) + data::Resources);
    x.c->r[a0] = flags;
    x.c->r[v0] = flags & kLoadIdle;
    if (x.c->r[v0] == 0) { x.ret(0); return; }
    const uint32_t finished = (flags & 0xFF) >> kLoadCountShift;
    x.c->r[v0] = finished;
    if (finished == 0) {
        const uint32_t existing = callOwn(x, fn::StartFileLoad, 0x08efe5ac);
        if (existing == 0) { x.ret(0); return; }
        const uint32_t current = resources(x).loadFlags;
        const uint32_t recorded = (((current & 0xFF) >> kLoadCountShift) + 1) & kLoadCountMask;
        x.c->r[a0] = recorded << kLoadCountShift;
        x.c->r[v1] = (current & 0xFFFFFF01u) | x.c->r[a0];
        x.c->r[v0] = upperHalf(x, offsetof(Resources, loadFlags) + data::Resources);
        resources(x).loadFlags = static_cast<uint8_t>(x.c->r[v1]);
        x.ret(0);
        return;
    }
    x.c->r[v0] = 0;
    x.c->r[v1] = 0;
    x.c->r[v0] = flags & 0xFFFFFF01u;
    x.c->r[v1] = x.c->r[v0];
    x.c->r[v0] = upperHalf(x, offsetof(Resources, loadFlags) + data::Resources);
    resources(x).loadFlags = static_cast<uint8_t>(x.c->r[v1]);
    x.ret(1);
}
static SwapReg reg_TakeFinishedLoad({"libtutoriallist.TakeFinishedLoad", MODULE, fn::TakeFinishedLoad, swap_TakeFinishedLoad});

/* FUN_08efcb54 (per frame): runs the screen's phases. Returns 0 while it runs, then 1 when the list was left with a choice or 2
 * when it was left without one (bit 4 of the state's flags). Loading: waits for the file, lays the pages out and fades in;
 * FadeIn/FadeOut: wait for the fade; Browse: HandleInput; Closing: Shutdown. */
static void swap_Step(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t phase = listState(x).phase;
    x.c->r[v1] = phase;
    x.c->r[v0] = kPhaseClosing;
    if (phase != kPhaseClosing) {
        x.c->r[v0] = kPhaseFadeOut;
        if (phase != kPhaseFadeOut) {
            x.c->r[v0] = kPhaseBrowse;
            if (phase != kPhaseBrowse) {
                x.c->r[v0] = kPhaseFadeIn;
                if (phase != kPhaseFadeIn && phase != kPhaseLoad) { x.ret(0); return; }
            }
        }
    }
    switch (phase) {
    case kPhaseLoad:
        if (callOwn(x, fn::TakeFinishedLoad, 0x08efcbac) == 0) { x.ret(0); return; }
        callOwn(x, fn::BuildPages, 0x08efcbbc);
        x.c->r[a0] = kPhaseFadeIn;
        x.c->r[v0] = upperHalf(x, data::ListState);
        listState(x).phase = kPhaseFadeIn;
        x.c->r[a1] = 0xFF000000u;
        x.c->r[a2] = 0x10;
        callImport(x, nid::FadeFrom, 0x08efcbd4);
        x.c->r[a0] = 0;
        callImport(x, nid::SetScreenOverlay, 0x08efcbdc);
        x.c->r[a0] = 6;
        callImport(x, nid::StopSoundChannel, 0x08efcbe4);
        x.ret(0);
        return;
    case kPhaseFadeIn:
        if (callImport(x, nid::IsFadeDone, 0x08efcbf4) != 0) {
            x.c->r[v1] = kPhaseBrowse;
            x.c->r[v0] = upperHalf(x, data::ListState);
            listState(x).phase = kPhaseBrowse;
        }
        x.ret(0);
        return;
    case kPhaseBrowse:
        callOwn(x, fn::HandleInput, 0x08efcc14);
        x.ret(0);
        return;
    case kPhaseFadeOut:
        if (callImport(x, nid::IsFadeDone, 0x08efcc24) != 0) {
            x.c->r[v1] = kPhaseClosing;
            x.c->r[v0] = upperHalf(x, data::ListState);
            listState(x).phase = kPhaseClosing;
        }
        x.ret(0);
        return;
    default:
        if (callOwn(x, fn::Shutdown, 0x08efcc44) == 0) { x.ret(0); return; }
        x.c->r[v0] = upperHalf(x, data::ListState);
        x.c->r[v0] = listState(x).flags04;
        x.c->r[v0] = (x.c->r[v0] << 27) >> 31;
        x.ret((x.c->r[v0] & 1) != 0 ? 2 : 1);
        return;
    }
}
static SwapReg reg_Step({"libtutoriallist.Step", MODULE, fn::Step, swap_Step});

/* FUN_08efe708(key): the text table for a key of data::KeyTable. A table found earlier is returned as it is. Otherwise, once
 * the file is there (StartFileLoad), the table is looked up by name in it; the name is the entry's format filled with the letter
 * of the current language. The result is kept in the entry. Returns 0 for an unknown key or while the file is not there. */
static void swap_ResolveKeyedResource(SwapCtx &x) {
    CallbackFrame<2, 0x120, 0xC> frame(x);
    x.c->r[a1] = x.addr(data::KeyTable);
    x.c->r[a2] = kKeyTableCount;
    x.c->r[a3] = kKeyTableStride;
    const int32_t index = static_cast<int32_t>(callOwn(x, fn::FindKey, 0x08efe72c));
    if (index < 0) { x.ret(0); return; }
    x.c->r[v1] = static_cast<uint32_t>(index) * 2;
    x.c->r[v0] = x.c->r[v1] + static_cast<uint32_t>(index);
    x.c->r[v1] = x.c->r[v0] << 2;
    x.c->r[v0] = x.addr(data::KeyTable);
    x.c->r[s0] = x.c->r[v0] + x.c->r[v1];
    KeyEntry &entry = x.at<KeyEntry>(x.c->r[s0]);
    x.c->r[v0] = entry.texts;
    if (entry.texts != 0) { x.ret(entry.texts); return; }
    const uint32_t file = callOwn(x, fn::StartFileLoad, 0x08efe76c);
    x.c->r[s1] = file;
    const uint32_t letters = x.c->r[29] + 0x18;
    uint32_t from = x.addr(kLanguageLetters), to = letters;
    for (x.c->r[a0] = 3; x.c->r[a0] != 0;) {
        x.c->r[v1] = static_cast<uint32_t>(static_cast<int32_t>(x.at<int8_t>(from)));
        x.c->r[v0] = static_cast<uint32_t>(static_cast<int32_t>(x.at<int8_t>(from + 1)));
        --x.c->r[a0];
        x.at<int8_t>(to) = static_cast<int8_t>(x.c->r[v1]);
        x.at<int8_t>(to + 1) = static_cast<int8_t>(x.c->r[v0]);
        from += 2;
        to += 2;
    }
    x.c->r[a2] = from;
    x.c->r[a1] = to;
    if (file == 0) { x.ret(0); return; }
    const uint32_t language = callImport(x, nid::GetLanguage, 0x08efe7b8);
    x.c->r[v0] = language + x.c->r[29];
    x.c->r[a2] = static_cast<uint32_t>(static_cast<int32_t>(x.at<int8_t>(x.c->r[v0] + 0x18)));
    x.c->r[a1] = entry.nameFormat;
    x.c->r[a0] = x.c->r[29] + 0x20;
    callImport(x, nid::FormatString, 0x08efe7cc);
    x.c->r[a0] = file;
    x.c->r[a1] = x.c->r[29] + 0x20;
    x.c->r[a2] = 0;
    entry.texts = callImport(x, nid::FindTexture, 0x08efe7dc);
    x.ret(entry.texts);
}
static SwapReg reg_ResolveKeyedResource({"libtutoriallist.ResolveKeyedResource", MODULE, fn::ResolveKeyedResource, swap_ResolveKeyedResource});

/* FUN_08efe43c(x, y, value): draws a non-negative decimal number right-aligned, one digit per DrawText call from the last digit
 * to the first. The cell of the last digit is x + 4 (one digit value) or x + 8; each earlier digit is 8 cells further left.
 * A value of zero or less draws nothing. */
static void swap_DrawNumber(SwapCtx &x) {
    CallbackFrame<4, 0x30, 0x1C> frame(x);
    const uint32_t buffer = x.c->r[29] + 0x2C;
    x.c->r[s3] = x.arg(0);
    x.c->r[s2] = x.arg(2);
    x.at<uint32_t>(buffer) = 0;
    x.c->r[a0] = buffer + 4;
    x.c->r[v1] = 0;
    const int32_t value = static_cast<int32_t>(x.c->r[s2]);
    x.c->r[at] = value < 10;
    x.c->r[s3] += value < 10 ? 4 : 8;
    if (value <= 0) return;
    x.c->r[s0] = x.arg(1) << 6;
    x.c->r[s1] = x.c->r[s3] << 6;
    do {
        const int32_t number = static_cast<int32_t>(x.c->r[s2]);
        x.c->lo = static_cast<uint32_t>(number / 10);
        x.c->hi = static_cast<uint32_t>(number % 10);
        x.c->r[a0] = x.c->r[s1];
        x.c->r[a1] = x.c->r[s0];
        x.c->r[a3] = buffer;
        x.c->r[v0] = 0x1E0 - x.c->r[s3];
        x.c->r[a2] = x.c->r[v0] << 6;
        x.c->r[v0] = x.c->hi + '0';
        x.at<uint16_t>(buffer) = static_cast<uint16_t>(x.c->r[v0]);
        callImport(x, nid::DrawText, 0x08efe4c8);
        const int64_t product = static_cast<int64_t>(0x66666667) * static_cast<int32_t>(x.c->r[s2]);
        x.c->hi = static_cast<uint32_t>(product >> 32);
        x.c->lo = static_cast<uint32_t>(product);
        x.c->r[v1] = 0x66666667;
        x.c->r[a0] = x.c->r[s2] >> 31;
        x.c->r[s1] -= 0x200;
        x.c->r[v1] = static_cast<uint32_t>(static_cast<int32_t>(x.c->hi) >> 2);
        x.c->r[s2] = x.c->r[v1] + x.c->r[a0];
        x.c->r[s3] -= 8;
    } while (static_cast<int32_t>(x.c->r[s2]) > 0);
}
static SwapReg reg_DrawNumber({"libtutoriallist.DrawNumber", MODULE, fn::DrawNumber, swap_DrawNumber});

/* The scroll window of a page: shows entries scrollTop .. scrollTop + kWindowCells - 1 by width. Moves the cursor right, and
 * the window along once the cells of the entries up to the one after the cursor would not fit, until the cursor stands on the
 * entry number `target` of the page (counted from the first entry of the page). */
static void scrollToEntry(SwapCtx &x, uint32_t target) {
    ListState &st = listState(x);
    const uint32_t stateBase = x.addr(data::ListState);
    uint32_t page = st.flags04 & kPageMask;
    x.c->r[t2] = page;
    x.c->r[a1] = page << 1;
    x.c->r[v1] = pageField(x, offsetof(ListState, cursor), page);
    x.c->r[a3] = pageField(x, offsetof(ListState, scrollTop), page);
    x.c->r[t4] = x.c->r[a3] + x.c->r[v1];
    x.c->r[t0] = stateBase + offsetof(ListState, scrollTop) + (page << 1);
    x.c->r[t1] = stateBase + offsetof(ListState, cursor) + (page << 1);
    x.c->r[a0] = stateBase + offsetof(ListState, cursor);
    if (x.c->r[t4] == target) return;
    x.c->r[a2] = stateBase;
    x.c->r[a0] = kEntryCount;
    x.c->r[t5] = upperHalf(x, data::ListState + offsetof(ListState, flags04));
    for (;;) {
        page = x.c->r[t2] & 0xFF;
        x.c->r[v1] = page << 1;
        x.c->r[a1] = x.c->r[a2] + x.c->r[v1];
        const uint32_t count = pageField(x, offsetof(ListState, count), page);
        x.c->r[t3] = count;
        x.c->r[v1] = count - 1;
        const uint32_t position = x.c->r[t4];
        x.c->r[at] = static_cast<int32_t>(position) < static_cast<int32_t>(count - 1);
        if (x.c->r[at] == 0) return;
        x.c->r[v1] = position + 1;
        x.c->r[v1] = static_cast<int32_t>(position + 1) < static_cast<int32_t>(count);
        /* position + 1 < count always holds here, since position < count - 1. */
        x.c->r[t3] = page << 1;
        x.c->r[t3] = x.c->r[t3] + x.c->r[t2];
        x.c->r[t3] <<= 4;
        x.c->r[v1] = position << 1;
        x.c->r[t3] = x.c->r[a2] + x.c->r[t3];
        x.c->r[v1] = x.c->r[v1] + x.c->r[t3];
        x.c->r[v1] = x.at<uint16_t>(x.c->r[v1] + 0x16);
        x.c->r[t6] = x.c->r[t2] << 1;
        x.c->r[t2] = x.c->r[t6] + x.c->r[t2];
        x.c->r[t2] <<= 4;
        x.c->r[t6] = x.c->r[a2] + x.c->r[t2];
        x.c->r[v1] <<= 1;
        x.c->r[t2] = x.c->r[a3] << 1;
        x.c->r[t7] = x.c->r[t2] + x.c->r[t6];
        x.c->r[v1] = x.c->r[a2] + x.c->r[v1];
        x.c->r[v1] = x.at<uint16_t>(x.c->r[v1] + 0x74);
        x.c->r[t6] = x.at<uint16_t>(x.c->r[a1] + 0x10);
        x.c->r[t2] = x.at<uint16_t>(x.c->r[a1] + 0xC);
        x.c->r[t4] = 0;
        x.c->r[t3] = 0;
        for (;;) {
            x.c->r[a1] = x.c->r[a3] + x.c->r[t3];
            x.c->r[at] = static_cast<int32_t>(x.c->r[a1]) < static_cast<int32_t>(x.c->r[t6]);
            x.c->r[a1] = x.c->r[at] != 0 ? x.at<uint16_t>(x.c->r[t7] + 0x14) : x.c->r[a0];
            x.c->r[a1] <<= 1;
            x.c->r[a1] = x.c->r[a2] + x.c->r[a1];
            x.c->r[at] = static_cast<int32_t>(x.c->r[t2]) < static_cast<int32_t>(x.c->r[t3]);
            x.c->r[a1] = x.at<uint16_t>(x.c->r[a1] + 0x74);
            if (x.c->r[at] != 0) break;
            x.c->r[t4] += x.c->r[a1];
            x.c->r[t3] += 1;
            x.c->r[a1] = x.c->r[t3] < kWindowCells;
            x.c->r[t7] += 2;
            if (x.c->r[a1] == 0) break;
        }
        x.c->r[v1] = x.c->r[t4] + x.c->r[v1];
        x.c->r[at] = static_cast<int32_t>(x.c->r[v1]) < static_cast<int32_t>(kWindowCells + 1);
        if (x.c->r[at] != 0) {
            x.c->r[v1] = x.at<uint16_t>(x.c->r[t1]) + 1;
            x.at<uint16_t>(x.c->r[t1]) = static_cast<uint16_t>(x.c->r[v1]);
        } else {
            x.c->r[v1] = x.at<uint16_t>(x.c->r[t0]) + 1;
            x.at<uint16_t>(x.c->r[t0]) = static_cast<uint16_t>(x.c->r[v1]);
        }
        x.c->r[v1] = st.flags04;
        x.c->r[t2] = x.c->r[v1] & kPageMask;
        x.c->r[v1] = x.c->r[t2] << 1;
        x.c->r[a1] = x.c->r[a2] + x.c->r[v1];
        x.c->r[v1] = x.at<uint16_t>(x.c->r[a1] + 0xC);
        x.c->r[a3] = x.at<uint16_t>(x.c->r[a1] + 8);
        x.c->r[t1] = x.c->r[a1] + 0xC;
        x.c->r[t4] = x.c->r[a3] + x.c->r[v1];
        x.c->r[t0] = x.c->r[a1] + 8;
        if (x.c->r[t4] == target) return;
    }
}

/* FUN_08efe910: lays the two pages out once the file is there: numbers the entries that the game lists (Unknown8b6ea5ec == 2)
 * into page 1 (entries below 8) or page 0, measures every entry's name in cells of one text line, gives the empty slot the
 * width 1, shows the page of the selected entry and scrolls it into view. */
static void swap_BuildPages(SwapCtx &x) {
    CallbackFrame<5, 0x20, 0x1C> frame(x);
    ListState &st = listState(x);
    const uint32_t stateBase = x.addr(data::ListState);
    x.c->r[a0] = 0xE;
    x.c->r[a1] = x.c->r[a0];
    x.c->r[s4] = 0;
    x.c->r[s0] = 0;
    callImport(x, nid::SetFontSize, 0x08efe940);
    x.c->r[s1] = callImport(x, nid::GetLineHeight, 0x08efe948);
    x.c->r[s2] = stateBase;
    x.c->r[s3] = 0;
    do {
        x.c->r[a0] = x.c->r[s3];
        x.c->r[v0] = callImport(x, nid::Unknown8b6ea5ec, 0x08efe960);
        x.c->r[a0] = x.c->r[v0] & 0xFF;
        x.c->r[v1] = 2;
        if (x.c->r[a0] != 2) { x.c->r[s3] += 1; continue; }
        const uint32_t entry = x.c->r[s3];
        const uint32_t page = entry < kFirstSpecialEntry ? 1 : 0;
        x.c->r[v0] = upperHalf(x, data::ListState + offsetof(ListState, count) + 2 * page);
        const uint32_t before = st.count[page];
        x.c->r[a1] = before;
        x.c->r[v1] = stateBase;
        x.c->r[v0] = upperHalf(x, data::ListState + offsetof(ListState, count) + 2 * page);
        x.c->r[a0] = before + 1;
        st.count[page] = static_cast<uint16_t>(before + 1);
        x.c->r[v0] = (before << 1) + stateBase;
        st.entries[page][before] = static_cast<uint16_t>(entry);
        x.c->r[v0] = upperHalf(x, data::ListState + offsetof(ListState, selected));
        x.c->r[v0] = st.selected;
        if (entry == st.selected) {
            x.c->r[v0] = upperHalf(x, data::ListState + offsetof(ListState, count) + 2 * page);
            x.c->r[v0] = st.count[page];
            x.c->r[s4] = page;
            x.c->r[s0] = x.c->r[v0] - 1;
        }
        x.c->r[a0] = kTitleKey;
        x.c->r[v0] = callOwn(x, fn::ResolveKeyedResource, 0x08efea18);
        x.c->r[a1] = x.c->r[s3] + 4;
        x.c->r[a0] = x.c->r[v0];
        x.c->r[v0] = callImport(x, nid::GetText, 0x08efea24);
        x.c->r[a0] = 0x4400;
        x.c->r[a1] = x.c->r[v0];
        x.c->r[v0] = callImport(x, nid::MeasureTextInStyle, 0x08efea30);
        x.c->r[v1] = x.c->r[v0] + 0x40;
        const int32_t numerator = static_cast<int32_t>(x.c->r[v1]), divisor = static_cast<int32_t>(x.c->r[s1]);
        if (divisor != 0 && !(numerator == INT32_MIN && divisor == -1)) {
            x.c->lo = static_cast<uint32_t>(numerator / divisor);
            x.c->hi = static_cast<uint32_t>(numerator % divisor);
        }
        x.c->r[v1] = x.c->lo;
        x.at<uint16_t>(x.c->r[s2] + offsetof(ListState, widths)) = static_cast<uint16_t>(x.c->r[v1]);
        x.c->r[s3] += 1;
    } while ((x.c->r[v1] = x.c->r[s3] < kEntryCount, x.c->r[s2] += 2, x.c->r[v1] != 0));
    x.c->r[a0] = 1;
    x.c->r[v1] = upperHalf(x, data::ListState + offsetof(ListState, widths) + 2 * kEntryCount);
    st.widths[kEntryCount] = 1;
    x.c->r[v1] = upperHalf(x, data::ListState + offsetof(ListState, flags04));
    x.c->r[a2] = st.flags04;
    x.c->r[a0] = 0xFFFFFFF0u;
    x.c->r[a1] = x.c->r[s4] & 0xF;
    x.c->r[a0] = x.c->r[a2] & x.c->r[a0];
    x.c->r[v1] = upperHalf(x, data::ListState + offsetof(ListState, flags04));
    x.c->r[a0] = x.c->r[a0] | x.c->r[a1];
    st.flags04 = static_cast<uint8_t>(x.c->r[a0]);
    scrollToEntry(x, x.c->r[s0]);
}
static SwapReg reg_BuildPages({"libtutoriallist.BuildPages", MODULE, fn::BuildPages, swap_BuildPages});

/* The entry at a position of a page, or kEntryCount (the empty slot) past the last entry. */
static uint32_t entryAt(SwapCtx &x, uint32_t page, uint32_t position) {
    return position < pageField(x, offsetof(ListState, count), page) ? pageEntry(x, page, position) : kEntryCount;
}

/* FUN_08efebf8 (Browse phase): reads the pad. Cancel leaves without a choice, confirm chooses the entry under the cursor (both
 * fade out and go to the FadeOut phase); up/down move the cursor, and scroll the window at its edges; the page keys switch the
 * page. Every action plays its sound. */
static void swap_HandleInput(SwapCtx &x) {
    CallbackFrame<2> frame(x);
    ListState &st = listState(x);
    const uint32_t stateBase = x.addr(data::ListState);
    const uint32_t input = callImport(x, nid::GetInput, 0x08efec0c);
    x.c->r[s1] = x.at<uint32_t>(input + 4);
    x.c->r[s0] = input;
    x.c->r[a0] = 1;
    uint32_t mask = callImport(x, nid::GetButtonMask, 0x08efec1c) & 0xFFFF;
    x.c->r[v0] = x.c->r[s1] & mask;
    if (x.c->r[v0] != 0) {
        /* Cancel. */
        x.c->r[a1] = st.flags04;
        x.c->r[v1] = kNoSelection;
        x.c->r[a0] = 1;
        x.c->r[v0] = x.c->r[a1] & ~static_cast<uint32_t>(kNoSelection);
        x.c->r[v1] = x.c->r[v0] | x.c->r[v1];
        x.c->r[v0] = upperHalf(x, data::ListState + offsetof(ListState, flags04));
        st.flags04 = static_cast<uint8_t>(x.c->r[v1]);
        x.c->r[a1] = kFadeColor;
        x.c->r[a2] = kFadeFrames;
        callImport(x, nid::FadeTo, 0x08efec5c);
        x.c->r[a0] = kIdleFrames;
        callImport(x, nid::SetAttractTimer, 0x08efec64);
        x.c->r[v1] = kPhaseFadeOut;
        x.c->r[v0] = upperHalf(x, data::ListState);
        st.phase = kPhaseFadeOut;
        x.c->r[a0] = kSoundCancel;
        callImport(x, nid::PlaySound, 0x08efec78);
        return;
    }
    x.c->r[a0] = 0;
    mask = callImport(x, nid::GetButtonMask, 0x08efec88) & 0xFFFF;
    x.c->r[v1] = x.c->r[s1] & mask;
    if (x.c->r[v1] != 0) {
        /* Confirm: choose the entry under the cursor. */
        const uint32_t page = st.flags04 & kPageMask;
        x.c->r[v1] = page;
        x.c->r[t0] = page << 1;
        x.c->r[a2] = pageField(x, offsetof(ListState, scrollTop), page);
        x.c->r[a1] = pageField(x, offsetof(ListState, cursor), page);
        x.c->r[a0] = stateBase + offsetof(ListState, count) + x.c->r[t0];
        x.c->r[a3] = x.c->r[a2] + x.c->r[a1];
        x.c->r[a2] = pageField(x, offsetof(ListState, count), page);
        const bool listed = static_cast<int32_t>(x.c->r[a3]) < static_cast<int32_t>(x.c->r[a2]);
        if (listed) x.c->r[a1] = x.addr(data::ListState + offsetof(ListState, entries)) + page * sizeof(ListState::entries[0]);
        x.c->r[a0] = entryAt(x, page, x.c->r[a3]);
        x.c->r[at] = x.c->r[a0] < kEntryCount;
        if (x.c->r[at] == 0) return;
        x.c->r[v0] = listed;
        x.c->r[v1] = x.c->r[a0];
        x.c->r[v0] = upperHalf(x, data::ListState + offsetof(ListState, selected));
        st.selected = static_cast<uint16_t>(x.c->r[v1]);
        x.c->r[a0] = 1;
        x.c->r[a1] = kFadeColor;
        x.c->r[a2] = kFadeFrames;
        callImport(x, nid::FadeTo, 0x08efed64);
        x.c->r[v0] = upperHalf(x, data::ListState + offsetof(ListState, selected));
        x.c->r[v0] = st.selected;
        x.c->r[v0] = x.c->r[v0] < kFirstSpecialEntry;
        if (x.c->r[v0] == 0) {
            x.c->r[a0] = kIdleFrames;
            callImport(x, nid::SetAttractTimer, 0x08efed80);
        }
        x.c->r[v1] = kPhaseFadeOut;
        x.c->r[v0] = upperHalf(x, data::ListState);
        st.phase = kPhaseFadeOut;
        x.c->r[a0] = kSoundConfirm;
        callImport(x, nid::PlaySound, 0x08efed94);
        return;
    }
    x.c->r[v1] = x.c->r[s1] & kPadSwitchPage;
    if (x.c->r[v1] != 0) {
        /* Switch the page. */
        x.c->r[a0] = st.flags04;
        x.c->r[v1] = 0xFFFFFFF0u;
        x.c->r[v1] = x.c->r[a0] & x.c->r[v1];
        x.c->r[a0] &= kPageMask;
        x.c->r[a0] = (x.c->r[a0] + 1) & 1;
        x.c->r[v1] = x.c->r[v1] | x.c->r[a0];
        x.c->r[v0] = upperHalf(x, data::ListState + offsetof(ListState, flags04));
        st.flags04 = static_cast<uint8_t>(x.c->r[v1]);
        x.c->r[a0] = kSoundSwitchPage;
        callImport(x, nid::PlaySound, 0x08efedd4);
        return;
    }
    x.c->r[a0] = x.at<uint32_t>(x.c->r[s0] + 0xC);
    x.c->r[v1] = x.c->r[a0] & kPadUp;
    if (x.c->r[v1] != 0) {
        /* Up: the cursor, then the window. */
        x.c->r[v1] = upperHalf(x, data::ListState + offsetof(ListState, flags04));
        x.c->r[a0] = st.flags04;
        x.c->r[a0] &= kPageMask;
        x.c->r[v1] = stateBase + offsetof(ListState, cursor);
        x.c->r[a1] = x.c->r[a0] << 1;
        x.c->r[a0] = x.c->r[v1] + x.c->r[a1];
        x.c->r[v1] = x.at<uint16_t>(x.c->r[a0]);
        if (static_cast<int32_t>(x.c->r[v1]) > 0) {
            x.c->r[v0] = x.c->r[v1] - 1;
            x.at<uint16_t>(x.c->r[a0]) = static_cast<uint16_t>(x.c->r[v0]);
            x.c->r[a0] = kSoundMove;
            callImport(x, nid::PlaySound, 0x08efee20);
            return;
        } else {
            x.c->r[v1] = upperHalf(x, data::ListState + offsetof(ListState, scrollTop));
            x.c->r[v1] = stateBase + offsetof(ListState, scrollTop);
            x.c->r[a0] = x.c->r[v1] + x.c->r[a1];
            x.c->r[v1] = x.at<uint16_t>(x.c->r[a0]);
            if (static_cast<int32_t>(x.c->r[v1]) <= 0) return;
            x.c->r[v0] = x.c->r[v1] - 1;
            x.at<uint16_t>(x.c->r[a0]) = static_cast<uint16_t>(x.c->r[v0]);
        }
        x.c->r[a0] = kSoundMove;
        callImport(x, nid::PlaySound, 0x08efee4c);
        return;
    }
    x.c->r[v1] = x.c->r[a0] & kPadDown;
    if (x.c->r[v1] == 0) return;
    /* Down: when the window has room for the next entry the cursor moves, otherwise the window scrolls. */
    x.c->r[v1] = upperHalf(x, data::ListState + offsetof(ListState, flags04));
    x.c->r[a1] = st.flags04;
    x.c->r[a2] = x.c->r[a1] & kPageMask;
    x.c->r[t2] = x.c->r[a2] << 1;
    x.c->r[a1] = stateBase + offsetof(ListState, cursor) + x.c->r[t2];
    x.c->r[v1] = stateBase + offsetof(ListState, scrollTop);
    x.c->r[a0] = x.c->r[v1] + x.c->r[t2];
    x.c->r[a3] = stateBase + offsetof(ListState, count) + x.c->r[t2];
    x.c->r[v1] = x.at<uint16_t>(x.c->r[a0]);
    x.c->r[t0] = x.at<uint16_t>(x.c->r[a1]);
    x.c->r[t1] = x.c->r[v1] + x.c->r[t0];
    x.c->r[t0] = x.at<uint16_t>(x.c->r[a3]);
    x.c->r[a3] = x.c->r[t0] - 1;
    x.c->r[at] = static_cast<int32_t>(x.c->r[t1]) < static_cast<int32_t>(x.c->r[a3]);
    if (x.c->r[at] == 0) return;
    const uint32_t page = x.c->r[a2];
    /* t1 + 1 < count here, so the next entry is listed. */
    x.c->r[v0] = x.c->r[t2] + x.c->r[a2];
    x.c->r[a3] = stateBase + offsetof(ListState, entries) + 2;
    x.c->r[t0] = x.c->r[v0] << 4;
    x.c->r[v0] = x.c->r[t1] << 1;
    x.c->r[a3] = x.c->r[a3] + x.c->r[t0];
    x.c->r[v0] = x.c->r[v0] + x.c->r[a3];
    x.c->r[v0] = x.at<uint16_t>(x.c->r[v0]);
    x.c->r[t1] = x.c->r[a2] << 1;
    x.c->r[a2] = x.c->r[t1] + x.c->r[a2];
    x.c->r[t4] = stateBase;
    x.c->r[a3] = x.c->r[v0] << 1;
    x.c->r[v0] = stateBase + offsetof(ListState, widths) + x.c->r[a3];
    x.c->r[a2] <<= 4;
    x.c->r[t2] = x.c->r[t4] + x.c->r[a2];
    x.c->r[a2] = x.c->r[t4] + x.c->r[t1];
    x.c->r[t1] = x.c->r[v1] << 1;
    x.c->r[t5] = x.c->r[t1] + x.c->r[t2];
    x.c->r[v0] = x.at<uint16_t>(x.c->r[v0]);
    x.c->r[t3] = x.at<uint16_t>(x.c->r[a2] + 0x10);
    x.c->r[t2] = x.at<uint16_t>(x.c->r[a2] + 0xC);
    x.c->r[t0] = 0;
    x.c->r[a3] = 0;
    x.c->r[t1] = kEntryCount;
    for (;;) {
        x.c->r[a2] = x.c->r[v1] + x.c->r[a3];
        x.c->r[at] = static_cast<int32_t>(x.c->r[a2]) < static_cast<int32_t>(x.c->r[t3]);
        x.c->r[a2] = x.c->r[at] != 0 ? x.at<uint16_t>(x.c->r[t5] + 0x14) : x.c->r[t1];
        x.c->r[a2] <<= 1;
        x.c->r[a2] = x.c->r[t4] + x.c->r[a2];
        x.c->r[at] = static_cast<int32_t>(x.c->r[t2]) < static_cast<int32_t>(x.c->r[a3]);
        x.c->r[a2] = x.at<uint16_t>(x.c->r[a2] + 0x74);
        if (x.c->r[at] != 0) break;
        x.c->r[t0] += x.c->r[a2];
        x.c->r[a3] += 1;
        x.c->r[a2] = x.c->r[a3] < kWindowCells;
        x.c->r[t5] += 2;
        if (x.c->r[a2] == 0) break;
    }
    (void)page;
    x.c->r[v0] = x.c->r[t0] + x.c->r[v0];
    x.c->r[at] = static_cast<int32_t>(x.c->r[v0]) < static_cast<int32_t>(kWindowCells + 1);
    if (x.c->r[at] != 0) {
        x.c->r[v0] = x.at<uint16_t>(x.c->r[a1]);
        x.c->r[v0] += 1;
        x.at<uint16_t>(x.c->r[a1]) = static_cast<uint16_t>(x.c->r[v0]);
    } else {
        x.c->r[v0] = x.at<uint16_t>(x.c->r[a0]);
        x.c->r[v0] += 1;
        x.at<uint16_t>(x.c->r[a0]) = static_cast<uint16_t>(x.c->r[v0]);
    }
    x.c->r[a0] = kSoundMove;
    callImport(x, nid::PlaySound, 0x08efef9c);
}
static SwapReg reg_HandleInput({"libtutoriallist.HandleInput", MODULE, fn::HandleInput, swap_HandleInput});

/* FUN_08efd0e8(list): draws the sprite resource that key 0x1011 names (when it is there) through the list handed in, then sets
 * the texture function, the blend equation and GE state 4 for what follows. Returns the list unchanged when the resource is
 * missing, otherwise the result of the blend call. */
static void swap_DrawSpriteResource1011(SwapCtx &x) {
    CallbackFrame<2, 0x70, 0xC> frame(x);
    const uint32_t frameState = x.c->r[29] + 0x10;
    x.c->r[s1] = x.arg(0);
    x.c->r[a0] = kSpriteKey;
    x.c->r[s0] = callOwn(x, fn::ResolveKeyedResource, 0x08efd104);
    x.c->r[v0] = x.c->r[s0];
    if (x.c->r[s0] == 0) { x.ret(x.c->r[s1]); return; }
    x.c->r[a0] = frameState;
    x.c->r[a1] = 0;
    x.c->r[a2] = 0x60;
    callImport(x, nid::MemSet, 0x08efd124);
    const uint32_t graphicsState = callImport(x, nid::FrameCounter, 0x08efd12c);
    x.c->r[v0] = x.at<uint32_t>(graphicsState);
    x.c->r[a0] = x.c->r[s1];
    x.at<uint32_t>(frameState) = x.c->r[v0];
    x.c->r[s1] = callImport(x, nid::BeginSpriteDraw, 0x08efd13c);
    x.c->r[a1] = x.c->r[s0];
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a2] = frameState;
    callImport(x, nid::DrawSpriteResource, 0x08efd150);
    x.c->r[a0] = x.c->r[v0];
    callImport(x, nid::EndSpriteDraw, 0x08efd158);
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = 4;
    callImport(x, nid::EnableState, 0x08efd164);
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = 0;
    x.c->r[a2] = 1;
    callImport(x, nid::SetTextureFunction, 0x08efd174);
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = 0;
    x.c->r[a2] = 2;
    x.c->r[a3] = 3;
    x.c->r[t0] = 0;
    x.c->r[t1] = 0;
    callImport(x, nid::SetBlend, 0x08efd190);
}
static SwapReg reg_DrawSpriteResource1011({"libtutoriallist.DrawSpriteResource1011", MODULE, fn::DrawSpriteResource1011, swap_DrawSpriteResource1011});

/* FUN_08efd1a4(list): draws the frame of the screen from the texture that key 0x1003 names: three sprites, then the title
 * text (string 1 of the table that key 0x1020 names) at the top. Returns the list unchanged when the texture is missing,
 * otherwise the result of EndText. */
static void swap_DrawTitleBar(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    x.c->r[s0] = x.arg(0);
    x.c->r[a0] = kTextureKey;
    x.c->r[v0] = callOwn(x, fn::ResolveKeyedResource, 0x08efd1bc);
    if (x.c->r[v0] == 0) { x.ret(x.c->r[s0]); return; }
    x.c->r[a0] = x.c->r[s0];
    x.c->r[a1] = x.c->r[v0];
    x.c->r[s0] = callImport(x, nid::BindTexture, 0x08efd1d4);
    x.c->r[a0] = x.c->r[s0];
    x.c->r[a1] = 0xFFFFFFFFu;
    callImport(x, nid::SetColor, 0x08efd1e4);
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = 0;
    x.c->r[a2] = 0;
    callImport(x, nid::SetTextureFilter, 0x08efd1f4);
    x.c->r[a1] = 0xC;
    x.c->r[a2] = 0x17;
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a3] = x.c->r[a1];
    x.c->r[t0] = x.c->r[a2];
    callImport(x, nid::SetSpriteSize, 0x08efd20c);
    auto drawSprite = [&](uint32_t left, uint32_t width, uint32_t returnSite) {
        x.c->r[a0] = x.c->r[v0];
        x.c->r[a1] = left;
        x.c->r[a2] = 0;
        x.c->r[a3] = 0;
        x.c->r[t0] = width;
        x.c->r[t1] = 0x14;
        x.c->r[t2] = 0;
        x.c->r[t3] = 0;
        callImport(x, nid::DrawSprite, returnSite);
    };
    drawSprite(0, 0, 0x08efd230);
    drawSprite(0x1D4, 0xD, 0x08efd254);
    x.c->r[a2] = 0x17;
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = 1;
    x.c->r[a3] = 0x1C8;
    x.c->r[t0] = x.c->r[a2];
    callImport(x, nid::SetSpriteSize, 0x08efd26c);
    x.c->r[a1] = 0xC;
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a2] = 0;
    x.c->r[a3] = 0;
    x.c->r[t0] = x.c->r[a1];
    x.c->r[t1] = 0x14;
    x.c->r[t2] = 0;
    x.c->r[t3] = 0;
    callImport(x, nid::DrawSprite, 0x08efd290);
    x.c->r[a0] = 0xE;
    x.c->r[s0] = x.c->r[v0];
    x.c->r[a1] = x.c->r[a0];
    callImport(x, nid::SetFontSize, 0x08efd2a0);
    x.c->r[a0] = 0xFFFFFFFFu;
    callImport(x, nid::SetTextColor, 0x08efd2a8);
    x.c->r[a0] = x.c->r[s0];
    callImport(x, nid::BeginText, 0x08efd2b0);
    x.c->r[a0] = kTitleKey;
    x.c->r[v0] = callOwn(x, fn::ResolveKeyedResource, 0x08efd2b8);
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = 1;
    callImport(x, nid::GetText, 0x08efd2c4);
    x.c->r[a3] = x.c->r[v0];
    x.c->r[a0] = 0x200;
    x.c->r[a1] = 0x100;
    x.c->r[a2] = 0x7600;
    callImport(x, nid::DrawText, 0x08efd2d8);
    callImport(x, nid::EndText, 0x08efd2e0);
}
static SwapReg reg_DrawTitleBar({"libtutoriallist.DrawTitleBar", MODULE, fn::DrawTitleBar, swap_DrawTitleBar});

/* FUN_08efd824(list, x, y, entry): draws the row of one entry from the texture that key 0x1003 names: a sprite, the panel
 * behind it (DrawEntryPanel, as high as the entry's width in cells needs), the entry number and the entry's name in a text box.
 * Returns the list unchanged when the texture is missing, otherwise the result of EndText. */
static void swap_DrawEntryRow(SwapCtx &x) {
    CallbackFrame<5, 0x20, 0x1C> frame(x);
    x.c->r[s0] = x.arg(0);
    x.c->r[s3] = x.arg(1);
    x.c->r[s2] = x.arg(2);
    x.c->r[s1] = x.arg(3);
    x.c->r[a0] = kTextureKey;
    x.c->r[v0] = callOwn(x, fn::ResolveKeyedResource, 0x08efd858);
    if (x.c->r[v0] == 0) { x.ret(x.c->r[s0]); return; }
    x.c->r[a0] = x.c->r[s0];
    x.c->r[a1] = x.c->r[v0];
    x.c->r[s0] = callImport(x, nid::BindTexture, 0x08efd870);
    x.c->r[a0] = x.c->r[s0];
    x.c->r[a1] = 0xFFFFFFFFu;
    callImport(x, nid::SetColor, 0x08efd880);
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = 0;
    x.c->r[a2] = 0;
    callImport(x, nid::SetTextureFilter, 0x08efd890);
    x.c->r[a1] = 0x19;
    x.c->r[a2] = 0x15;
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a3] = x.c->r[a1];
    x.c->r[t0] = x.c->r[a2];
    callImport(x, nid::SetSpriteSize, 0x08efd8a8);
    x.c->r[a2] = x.c->r[s2] + 1;
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = x.c->r[s3];
    x.c->r[a3] = 0;
    x.c->r[t0] = 0;
    x.c->r[t1] = 0x2B;
    x.c->r[t2] = 0;
    x.c->r[t3] = 0;
    callImport(x, nid::DrawSprite, 0x08efd8cc);
    x.c->r[v1] = upperHalf(x, data::ListState + offsetof(ListState, widths));
    x.c->r[a0] = x.c->r[s1] << 1;
    x.c->r[v1] = x.addr(data::ListState + offsetof(ListState, widths)) + x.c->r[a0];
    x.c->r[v1] = x.at<uint16_t>(x.c->r[v1]);
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = x.c->r[s3] + 0x1B;
    x.c->r[v0] = x.c->r[v1] << 1;
    x.c->r[v0] += x.c->r[v1];
    x.c->r[s0] = x.c->r[v0] << 3;
    x.c->r[t0] = x.c->r[s0] - 1;
    x.c->r[a2] = x.c->r[s2];
    x.c->r[a3] = 0x11B;
    x.c->r[v0] = callOwn(x, fn::DrawEntryPanel, 0x08efd904);
    x.c->r[s4] = x.c->r[v0];
    const uint32_t language = callImport(x, nid::GetLanguage, 0x08efd90c);
    if (language != 0) {
        x.c->r[a0] = 0x180;
        callImport(x, nid::SetTextFlags, 0x08efd92c);
    } else {
        x.c->r[a0] = 0x280;
        callImport(x, nid::SetTextFlags, 0x08efd91c);
    }
    x.c->r[a0] = x.c->r[s4];
    callImport(x, nid::BeginText, 0x08efd938);
    x.c->r[a0] = 0xC;
    x.c->r[a1] = 0xE;
    callImport(x, nid::SetFontSize, 0x08efd944);
    x.c->r[a0] = 0xFFFFFFFFu;
    callImport(x, nid::SetTextColor, 0x08efd94c);
    x.c->r[v0] = static_cast<int32_t>(x.c->r[s1]) < static_cast<int32_t>(kFirstSpecialEntry);
    x.c->r[a0] = x.c->r[s3] + 4;
    x.c->r[a1] = x.c->r[s2] + 4;
    x.c->r[v0] = x.c->r[v0] != 0 ? x.c->r[s1] : x.c->r[s1] - kFirstSpecialEntry;
    x.c->r[a2] = x.c->r[v0] + 1;
    callOwn(x, fn::DrawNumber, 0x08efd970);
    x.c->r[a0] = 0xE;
    x.c->r[a1] = x.c->r[a0];
    callImport(x, nid::SetFontSize, 0x08efd97c);
    x.c->r[a0] = kFadeColor;
    callImport(x, nid::SetTextColor, 0x08efd984);
    x.c->r[a0] = kTitleKey;
    x.c->r[v0] = callOwn(x, fn::ResolveKeyedResource, 0x08efd98c);
    x.c->r[a1] = x.c->r[s1] + 4;
    x.c->r[a0] = x.c->r[v0];
    x.c->r[v0] = callImport(x, nid::GetText, 0x08efd998);
    x.c->r[v1] = x.c->r[s3] + 0x20;
    x.c->r[a0] = x.c->r[v1] << 6;
    x.c->r[v1] = x.c->r[s2] + 5;
    x.c->r[a1] = x.c->r[v1] << 6;
    x.c->r[v1] = x.c->r[s0] - 7;
    x.c->r[a3] = x.c->r[v1] << 6;
    x.c->r[t0] = x.c->r[v0];
    x.c->r[a2] = 0x4400;
    x.c->r[t1] = 0xFFFFFFFFu;
    callImport(x, nid::DrawTextBox, 0x08efd9c0);
    x.c->r[a0] = 0;
    callImport(x, nid::SetTextFlags, 0x08efd9c8);
    callImport(x, nid::EndText, 0x08efd9d0);
}
static SwapReg reg_DrawEntryRow({"libtutoriallist.DrawEntryRow", MODULE, fn::DrawEntryRow, swap_DrawEntryRow});
