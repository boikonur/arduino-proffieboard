#ifndef PROFFIEBOARD_DEFERRED_SAVE_H
#define PROFFIEBOARD_DEFERRED_SAVE_H

#include <type_traits>

enum class DeferredSaveResult { Empty, Busy, Saved, Failed };

// One destination, one foreground owner. Use small, self-contained snapshots.
// Do not call from an interrupt. Pending changes exist only in RAM.
template<class State>
class DeferredSave {
    static_assert(std::is_trivially_copyable<State>::value && !std::is_pointer<State>::value,
                  "Use a value snapshot with no borrowed storage");

public:
    // True means an older waiting snapshot was replaced.
    bool queue(const State& state) {
        const bool replaced = waiting_;
        latest_ = state;
        waiting_ = true;
        return replaced;
    }

    bool pending() const { return waiting_ || saving_; }

    // The caller supplies live activity and lock status. The callback owns
    // synchronization and must report success only after the save completes.
    // Saved applies to the submitted snapshot. Check pending() for updates.
    template<class Commit>
    DeferredSaveResult service(bool busy, bool locked, Commit&& commit) {
        if (saving_) return DeferredSaveResult::Busy;
        if (!waiting_) return DeferredSaveResult::Empty;
        if (busy || locked) return DeferredSaveResult::Busy;

        // A callback can queue a newer value without changing this attempt.
        const State snapshot = latest_;
        saving_ = true;
        waiting_ = false;
        const bool saved = commit(snapshot);
        saving_ = false;
        if (!saved) waiting_ = true;
        return saved ? DeferredSaveResult::Saved : DeferredSaveResult::Failed;
    }

private:
    State latest_{};
    bool waiting_ = false;
    bool saving_ = false;
};

#endif
