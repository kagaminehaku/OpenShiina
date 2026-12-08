#include "scripting/RoutineMemo.h"

#include <atomic>
#include <cstring>

#include "scripting/ParallelRows.h"

#include "scripting/ScnVm.h"

namespace openshiina::scripting {

namespace {

// Rows compared and copied on several cores (memory as fast as it goes: one core cannot)
thread_local openshiina::Bytes t_spare;

int64_t Work(const MemoRows& rows) { return rows.Bytes() / 4; }

/// The rows in memory are the bytes kept.
bool Same(ScnVm& vm, const MemoRows& rows, const openshiina::Bytes& kept)
{
    std::atomic<bool> differ{false};
    ParallelRows::For(rows.Rows, Work(rows), [&](int from, int to) {
        for (int r = from; r < to && !differ.load(std::memory_order_relaxed); r++)
        {
            const uint8_t* row = vm.ReadView(rows.Address + r * rows.Pitch, rows.RowBytes, t_spare);
            if (std::memcmp(row, kept.data() + size_t(r) * size_t(rows.RowBytes), size_t(rows.RowBytes)) != 0)
                differ = true;
        }
    });
    return !differ;
}

void Take(ScnVm& vm, const MemoRows& rows, openshiina::Bytes& kept)
{
    kept.resize(size_t(rows.Bytes()));
    ParallelRows::For(rows.Rows, Work(rows), [&](int from, int to) {
        for (int r = from; r < to; r++)
            vm.ReadBytes(rows.Address + r * rows.Pitch, kept.data() + size_t(r) * size_t(rows.RowBytes), rows.RowBytes);
    });
}

void Give(ScnVm& vm, const MemoRows& rows, const openshiina::Bytes& kept)
{
    ParallelRows::For(rows.Rows, Work(rows), [&](int from, int to) {
        for (int r = from; r < to; r++)
            vm.WriteBytes(rows.Address + r * rows.Pitch, kept.data() + size_t(r) * size_t(rows.RowBytes), rows.RowBytes);
    });
}

} // namespace

RoutineMemo::Entry* RoutineMemo::Find(const Key& key)
{
    for (auto& e : m_entries)
        if (e.Arguments == key)
            return &e;
    return nullptr;
}

bool RoutineMemo::Reuse(ScnVm& vm, const Key& key, const MemoRows& source, const MemoRows& target)
{
    Entry* e = Find(key);
    if (!e || !e->Held)
        return false;
    e->Used = ++m_clock;
    if (!Same(vm, source, e->SourceBytes))
    {
        e->Held = false;
        e->Changed++;
        return false;
    }
    e->Changed = 0;
    if (!Same(vm, target, e->TargetBytes))
        Give(vm, target, e->TargetBytes);
    return true;
}

void RoutineMemo::Keep(ScnVm& vm, const Key& key, const MemoRows& source, const MemoRows& target)
{
    if (source.Rows <= 0 || target.Rows <= 0 || source.RowBytes <= 0 || target.RowBytes <= 0 || source.Bytes() + target.Bytes() > MostBytes)
        return;
    Entry* e = Find(key);
    if (!e)
    {
        // The first call with these arguments: only noted
        if (int(m_entries.size()) < Entries)
            e = &m_entries.emplace_back();
        else
        {
            e = &m_entries[0];
            for (auto& other : m_entries)
                if (other.Used < e->Used)
                    e = &other;
            *e = Entry{};
        }
        e->Arguments = key;
        e->Used = ++m_clock;
        return;
    }
    e->Used = ++m_clock;
    // A source that changed four times in a row: kept again only every 16th call
    if (e->Changed >= 4 && ++e->NotKept % 16 != 0)
        return;
    e->NotKept = 0;
    e->Source = source;
    e->Target = target;
    Take(vm, source, e->SourceBytes);
    Take(vm, target, e->TargetBytes);
    e->Held = true;
}

} // namespace openshiina::scripting
