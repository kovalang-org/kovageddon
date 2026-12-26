// Raylib has no userdata argument. One registration, from before Play until
// UnloadAudioStream unlinks the buffer under the device callback's lock.
static void *audio_context;
static void (*audio_render)(void *, float *, unsigned);
static void audio_pull(void *out, unsigned frames) {
    audio_render(audio_context, out, frames);
}
static inline void audio_bind(AudioStream stream, void *ctx, void (*render)(void *, float *, unsigned)) {
    audio_context = ctx;
    audio_render = render;
    SetAudioStreamCallback(stream, audio_pull);
}

// One game producer, one mixer consumer. The writer owns a slot until it
// publishes head; the reader releases it by advancing tail. Drop on full.
#define AUDIO_SLOTS 1024
#if !defined(__EMSCRIPTEN__) && defined(__GCC_ATOMIC_INT_LOCK_FREE)
_Static_assert(__GCC_ATOMIC_INT_LOCK_FREE == 2, "lock-free audio cursors required");
#endif
typedef struct { int kind; float gain, rate, pan, delay; } AudioEvent;
static AudioEvent events[AUDIO_SLOTS];
static unsigned head, tail, switches;
static inline void audio_send(int kind, float gain, float rate, float pan, float delay) {
    unsigned i = __atomic_load_n(&head, __ATOMIC_RELAXED);
    unsigned next = (i + 1) % AUDIO_SLOTS;
    if (next == __atomic_load_n(&tail, __ATOMIC_ACQUIRE)) return;
    events[i] = (AudioEvent){kind, gain, rate, pan, delay};
    __atomic_store_n(&head, next, __ATOMIC_RELEASE);
}
static inline bool audio_take(AudioEvent *event) {
    unsigned i = __atomic_load_n(&tail, __ATOMIC_RELAXED);
    if (i == __atomic_load_n(&head, __ATOMIC_ACQUIRE)) return false;
    *event = events[i];
    __atomic_store_n(&tail, (i + 1) % AUDIO_SLOTS, __ATOMIC_RELEASE);
    return true;
}
// Mute must reach the next pull even if the queue fills or frames stop.
static inline void audio_set(int bits) { __atomic_store_n(&switches, bits, __ATOMIC_RELAXED); }
static inline int audio_get(void) { return __atomic_load_n(&switches, __ATOMIC_RELAXED); }
