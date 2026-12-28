// AC4LivingCaribbean N29q - a small queue: game threads put in, our worker takes out. A place is claimed before the write index moves on, so a full
// queue drops the new entry and nothing else: up to N29p3 the index moved on all the same, and the reader could then wait at an empty place.
#pragma once
template <class T, int N> struct Ring {
    T item[N]; volatile LONG state[N]; volatile LONG w, dropped; LONG r;   // state: 0 free, 2 being written, 1 ready. All zero = empty
    T* Claim()
    {
        for (;;) {
            const LONG at = w; const unsigned i = (unsigned)at % N;
            if (InterlockedCompareExchange(&state[i], 2, 0) != 0) { if (w != at) continue; InterlockedIncrement(&dropped); return nullptr; }
            if (InterlockedCompareExchange(&w, at + 1, at) != at) { InterlockedExchange(&state[i], 0); continue; }
            return &item[i];
        }
    }
    void Publish(T* t) { InterlockedExchange(&state[t - item], 1); }
    T* Front() { const unsigned i = (unsigned)r % N; return state[i] == 1 ? &item[i] : nullptr; }
    void Pop() { const unsigned i = (unsigned)r % N; ++r; InterlockedExchange(&state[i], 0); }
};
