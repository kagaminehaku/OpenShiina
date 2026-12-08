// The last results of a scaling routine (scale32 and its SSE2 build), to give again when the
// scripts call it once more with the same arguments on the same source pixels. Some games scale an
// unchanged picture every frame: Sis△Camp the 1920 x 1080 background to 1280 x 720 (466 of 502
// calls of a scenario; the routine's time about halved), Oreimo a 1000 x 750 picture to 800 x 600
// (103 of 106; 188 -> 78-103 ms), Can Fes! (1,375 calls of HAREMB.TXT: 2.4 s -> 0.9 s). enlarge32
// gains nothing from it: The
// Pillagers of Raillore enlarges an unchanged 960 x 540 picture to 1920 x 1080 1,173 times of
// 1,589, but comparing and copying its rows costs what enlarging them does.
//
// The arguments are the key; the source rows the routine reads and the destination rows it writes
// are kept as bytes and compared, so a result is given again only for the very same pixels (nothing
// depends on knowing what wrote to memory). The same destination left as it was needs nothing; one
// drawn over gets the kept rows again. A key is kept from its second call on (a picture zooming in
// changes its arguments every frame), and less often while its source keeps changing (a movie).
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "io/Binary.h"

namespace openshiina::scripting {

class ScnVm;

/// Rows of memory: the first row's address, the stride, the number of rows and the bytes of each.
struct MemoRows
{
    int Address = 0, Pitch = 0, Rows = 0, RowBytes = 0;

    int64_t Bytes() const { return int64_t(Rows) * RowBytes; }
};

class RoutineMemo
{
public:
    // the arguments, and what else the result depends on (unused ones 0)
    using Key = std::array<int, 15>;

    /// True when the destination holds this call's result: it already did, or the kept rows were
    /// written to it again.
    bool Reuse(ScnVm& vm, const Key& key, const MemoRows& source, const MemoRows& target);
    /// After a call that was not reused: its source and result kept (from the key's second call on).
    void Keep(ScnVm& vm, const Key& key, const MemoRows& source, const MemoRows& target);

private:
    struct Entry
    {
        Key Arguments{};
        MemoRows Source, Target;
        openshiina::Bytes SourceBytes, TargetBytes;
        bool Held = false;
        // calls in a row whose source had changed, and the calls since keeping was given up
        int Changed = 0, NotKept = 0;
        uint64_t Used = 0;
    };

    static constexpr int Entries = 3;
    // At most this many bytes kept for one call (a source of 3200 x 1800 and a 1920 x 1080 result)
    static constexpr int64_t MostBytes = 32 << 20;

    Entry* Find(const Key& key);
    std::vector<Entry> m_entries;
    uint64_t m_clock = 0;
};

} // namespace openshiina::scripting
