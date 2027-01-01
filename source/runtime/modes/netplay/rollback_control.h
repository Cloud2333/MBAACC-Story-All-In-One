#pragma once
// Game-thread rollback transaction scope and fast-path flags shared with x86 hooks.
#include "../../platform/crash_context.h"
#include "rollback_selftest.h"

namespace netplay::rollback {
// Game-thread transaction shared with the instruction adapters. Never publish
// heap pointers to another thread, including the native loading thread.
inline volatile long transactionActive{};
// Pure draw hooks have no work on a visible gameplay pass. Diagnostics
// still count submissions, and silent passes still suppress them on this thread.
inline volatile long interceptDraw{};
inline volatile long diagnosticActive{};
inline volatile long silentThread{};
inline volatile long transactionProbes{};
struct Transaction {
    StageLayers& layers;
    Extensions& state;
    selftest::Trace& trace;
    const Binding& binding;
    Word ordinal{};
    bool veto{}, failed{}, diagnostic{};
    bool cursors[2]{};
    inline static thread_local Transaction* current{};

    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    Transaction(StageLayers& scratch, Extensions& ext, selftest::Trace& out,
                const Binding& pin) noexcept
        : layers(scratch), state(ext), trace(out), binding(pin) {
        current = this;
        const bool silent = StepScope::silent();
        silentThread = silent ? long(GetCurrentThreadId()) : 0;
        diagnosticActive = 0;
        interceptDraw = silent ? 1 : 0;
        transactionProbes = long(trace.probes);
        transactionActive = 1;
    }
    void enableDiagnostics() noexcept {
        diagnostic = true;
        diagnosticActive = 1;
        interceptDraw = 1;
    }
    ~Transaction() {
        trace.probes = Word(transactionProbes);
        interceptDraw = 0;
        diagnosticActive = 0;
        silentThread = 0;
        transactionActive = 0;
        transactionProbes = 0;
        current = nullptr;
    }
    bool reversible() const noexcept {
        return diagnostic || StepScope::speculative() || StepScope::silent();
    }
    void reject() noexcept {
        if (reversible()) {
            veto = true;
        } else {
            failed = true;
        }
    }
    void event(CueKind kind, Word slot, Word source, int gain = 0) noexcept {
        Cue cue{kind, slot, source, ordinal++, Word(binding.resources), gain};
        StepScope::capture(cue);
    }
    void hit(selftest::Probe site) noexcept {
        trace.probes = Word(transactionProbes);
        trace.hit(site);
        transactionProbes = long(trace.probes);
    }
    Word probes() noexcept {
        return trace.probes = Word(transactionProbes);
    }
};
inline bool reversible() noexcept {
    return Transaction::current && Transaction::current->reversible();
}
inline bool blockRoundEnd() noexcept {
    if (!reversible()) {
        return false;
    }
    Transaction::current->veto = true;
    return true;
}
} // namespace netplay::rollback
