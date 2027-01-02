/* S4MusicFix.asi - fix "two music tracks at once" in The Settlers IV (History Edition).
 *
 * How S4 plays music (S4_Main.exe 2.50.1516, names from S4_MainR.pdb):
 * - A per-tick director (0x4f2bc0) picks playlist 0 (settle), 1 (fight) or 3 (dark land) and
 *   calls the switch function 0x69b060 when its choice changes.
 * - 0x69b060 opens a stream for the new playlist, fades it in and fades out the stream of the
 *   playlist the engine *thinks* is current (SoundSystem+0x40), then detaches that old stream
 *   from its playlist (playlist index -1) so it won't continue with a next track.
 * - Fades are stepped once per game tick by ISoundEngine::Perform (0x69a6a0). A fade entry is
 *   dropped without stopping its stream when ISoundEngine::IsRunning (0x69ad00) says the stream
 *   is not running; IsRunning only accepts Miles status DONE/PLAYING, so a *paused* stream
 *   (music paused while the window is inactive, or music volume 0) loses its fade-out and keeps
 *   playing once resumed.
 * - When a track ends, Miles calls the end-of-stream callback (0x699990 -> 0x69b1a0) from its
 *   own service thread. That callback starts the playlist's next track and edits the same
 *   stream/fade tables as the game thread, without any locking.
 *
 * What this plugin changes:
 * 1. IsRunning also counts paused streams, so fades survive a pause and the switch function
 *    can detach a paused old stream. While a stream is paused its fade is not stepped: S4's
 *    music volume setter (0x69af80), which pauses all music on volume 0 / window switch,
 *    resumes only streams whose volume is still 0, so a fade-in that kept running while paused
 *    would leave the new track paused forever. Instead, a paused stream that is fading out
 *    to 0 is stopped right away, and a paused fade-in is frozen until the stream resumes.
 * 2. Music switch (0x69b060), one music stream at a time:
 *    - switching to the playlist that is already playing does nothing (S4 restarted the track);
 *    - switching back while the previous track is still fading out fades that track back in
 *      instead of opening another stream;
 *    - S4 has only a few stream slots; when all are taken (fast back-and-forth over the dark
 *      land border), the quietest fading-out track is stopped first, otherwise the switch fails
 *      silently and the director and the music get out of step;
 *    - every other music stream still attached to a playlist is faded out (stale
 *      SoundSystem+0x40);
 *    - while music is muted (volume 0, e.g. window inactive) the new track plays at volume 0
 *      without a fade (a fade "to 0" would stop it), and S4's volume setter raises it on unmute.
 *    In-game, if the director's chosen playlist (director+0x38) and the playing music still
 *    differ after 1.5 s (3 s if nothing plays), the switch is requested again.
 * 3. The end-of-track callback is queued and run on the game thread (before Perform, and on
 *    each frame via the S4 Mod API), and only if the stream is still open and really DONE.
 * 4. A fade time of 0 (missing *_FADETIME entry) is replaced by 500 ms (0 would divide by 0).
 * 5. Watchdog after each Perform: if two music streams stay attached for 1.5 s, the newest is
 *    kept and the others are faded out; a detached stream that is audible but has no fade for
 *    1 s is faded out.
 * Everything it does is written to S4MusicFix.log next to S4_Main.exe.
 *
 * Build: i686-w64-mingw32-gcc -O2 -shared -s -static-libgcc -o S4MusicFix.asi S4MusicFix.c
 * Install: copy to the S4 game folder (next to S4_Main.exe; the SU launcher deletes unknown
 *          .asi files from Plugins/). Remove the file to uninstall.
 */
#include <windows.h>
#include <stdarg.h>
#include <string.h>

#define THISCALL __attribute__((thiscall))
#define VA(x) (base + ((x) - 0x400000))

/* Miles stream status values (mss.h). */
#define SMP_FREE 0x01
#define SMP_DONE 0x02
#define SMP_PLAYING 0x04
#define SMP_STOPPED 0x08

#define SWITCH_FADE_MS 2500   /* same as the stock *_FADETIME values */
#define MULTI_GRACE_MS 1500
#define ORPHAN_GRACE_MS 1000
#define MAX_STREAMS 64

/* S4's sound engine object (global pointer at 0x146b124). */
typedef struct stream_entry
{
    int id;                 /* 0 = slot unused / ended */
    short volume;           /* 0..127 */
    short pan;
    void *handle;           /* HSTREAM, NULL = closed */
    unsigned char active;   /* cleared by the end-of-track callback */
    unsigned char pad;
    short playlist;         /* -1 = detached (no next track) */
} stream_entry;

typedef struct fade_entry
{
    int id;
    int pad;
    double current, target, step;
} fade_entry;

typedef struct sound_system
{
    void *vtbl;
    int nstreams;           /* +0x04 */
    int nsamples;           /* +0x08 */
    int unk0c, unk10;
    int tick_ms;            /* +0x14 */
    int unk18, unk1c;
    int next_id;            /* +0x20 */
    void *driver;           /* +0x24 */
    void *samples;          /* +0x28 */
    stream_entry *streams;  /* +0x2c */
    fade_entry **fades;     /* +0x30, nstreams + nsamples slots */
    int unk34;
    void *playlists;        /* +0x38, 0x2c bytes each */
    int nplaylists;         /* +0x3c */
    int current_playlist;   /* +0x40 */
} sound_system;

/* Fade returns its result in AL only; the rest of EAX is garbage. */
typedef unsigned char (THISCALL *fade_fn)(sound_system *ss, int id, int target, int time_ms);
typedef void (THISCALL *stop_fn)(sound_system *ss, int id);
typedef int (__stdcall *switch_fn)(int playlist, int volume);
typedef void (*perform_fn)(void);
typedef void (__stdcall *stream_cb_fn)(void *hstream);
typedef int (__stdcall *ail_stream_status_fn)(void *hstream);
typedef int (__stdcall *ail_set_stream_volume_fn)(void *hstream, int volume);
typedef void (__cdecl *game_delete_fn)(void *ptr, unsigned int size);

static BYTE *base;
static sound_system **sound_system_ptr;
static ail_stream_status_fn ail_stream_status;
static ail_set_stream_volume_fn ail_set_stream_volume;
static game_delete_fn game_delete;  /* 0xd512b6, sized operator delete used for fade entries */
static fade_fn real_fade;        /* trampoline */
static stop_fn stop_sample;      /* 0x69a910 */
static switch_fn real_switch;    /* trampoline */
static perform_fn real_perform;  /* trampoline */
static stream_cb_fn real_stream_cb;  /* 0x699990 */

static HANDLE log_file = INVALID_HANDLE_VALUE;
static CRITICAL_SECTION log_lock, queue_lock;
static DWORD start_tick;

static void *queue[64];
static int queue_len;
static LONG queue_dropped;

static int orphan_id[MAX_STREAMS];
static DWORD orphan_since[MAX_STREAMS];
static DWORD multi_since;
static int last_paused = -1;

/* ------------------------------------------------------------------------------------------ */

static void mlog(const char *fmt, ...)
{
    char buf[512];
    int len;
    DWORD written, t;
    va_list args;

    if (log_file == INVALID_HANDLE_VALUE)
        return;
    t = GetTickCount() - start_tick;
    len = wsprintfA(buf, "[%5u.%03u] ", t / 1000, t % 1000);
    va_start(args, fmt);
    len += wvsprintfA(buf + len, fmt, args);
    va_end(args);
    buf[len++] = '\r';
    buf[len++] = '\n';
    EnterCriticalSection(&log_lock);
    WriteFile(log_file, buf, len, &written, NULL);
    LeaveCriticalSection(&log_lock);
}

static void open_log(void)
{
    char path[MAX_PATH];
    char *slash;

    GetModuleFileNameA(NULL, path, MAX_PATH);
    if ((slash = strrchr(path, '\\')))
        lstrcpyA(slash + 1, "S4MusicFix.log");
    log_file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL, NULL);
}

static const char *status_name(int status)
{
    switch (status)
    {
    case SMP_FREE: return "free";
    case SMP_DONE: return "done";
    case SMP_PLAYING: return "playing";
    case SMP_STOPPED: return "paused";
    default: return "?";
    }
}

static int stream_count(sound_system *ss)
{
    return ss->nstreams < MAX_STREAMS ? ss->nstreams : MAX_STREAMS;
}

static void log_streams(sound_system *ss, const char *what)
{
    char buf[400];
    int i, len, n = 0;

    len = wsprintfA(buf, "%s: engine playlist %d;", what, ss->current_playlist);
    for (i = 0; i < stream_count(ss) && len < 330; ++i)
    {
        stream_entry *e = &ss->streams[i];
        if (!e->handle)
            continue;
        ++n;
        len += wsprintfA(buf + len, " [id %d playlist %d vol %d %s]", e->id, e->playlist,
                e->volume, status_name(ail_stream_status(e->handle)));
    }
    if (!n)
        lstrcatA(buf, " no music streams");
    mlog("%s", buf);
}

static int has_fade(sound_system *ss, int id)
{
    int i, n = ss->nstreams + ss->nsamples;

    if (!ss->fades)
        return 0;
    for (i = 0; i < n; ++i)
        if (ss->fades[i] && ss->fades[i]->id == id)
            return 1;
    return 0;
}

static void fade_out(sound_system *ss, int id, int time_ms)
{
    if (!real_fade(ss, id, 0, time_ms))
    {
        mlog("  fade table full, stopping stream id %d right away", id);
        stop_sample(ss, id);
    }
}

/* ---- fix 1: IsRunning counts paused streams ------------------------------------------------ */

static int THISCALL my_is_running(sound_system *ss, int id)
{
    int i;

    for (i = 0; i < ss->nstreams; ++i)
    {
        stream_entry *e = &ss->streams[i];
        if (e->id == id && e->handle)
        {
            int status = ail_stream_status(e->handle);
            if (status == SMP_DONE || status == SMP_PLAYING || status == SMP_STOPPED)
                return i;
        }
    }
    return -1;
}

/* ---- fix 4: no zero fade time --------------------------------------------------------------- */

static unsigned char THISCALL my_fade(sound_system *ss, int id, int target, int time_ms)
{
    if (time_ms <= 0)
    {
        mlog("fade of id %d to %d with time %d ms, using 500 ms", id, target, time_ms);
        time_ms = 500;
    }
    return real_fade(ss, id, target, time_ms);
}

/* ---- fix 2: one music stream at a time, switches that always land ------------------------- */

/* Playlist a detached stream belonged to, so a quick switch back can reuse it. */
static int origin_id[MAX_STREAMS], origin_playlist[MAX_STREAMS];

static stream_entry *find_stream(sound_system *ss, int id)
{
    int i;

    for (i = 0; i < stream_count(ss); ++i)
        if (ss->streams[i].handle && ss->streams[i].id == id)
            return &ss->streams[i];
    return NULL;
}

static void remove_fades(sound_system *ss, int id)
{
    int i, n = ss->nstreams + ss->nsamples;

    for (i = 0; ss->fades && i < n; ++i)
        if (ss->fades[i] && ss->fades[i]->id == id)
        {
            game_delete(ss->fades[i], sizeof(fade_entry));
            ss->fades[i] = NULL;
        }
}

static void detach(sound_system *ss, stream_entry *e)
{
    int slot = e - ss->streams;

    if (slot < MAX_STREAMS && e->playlist >= 0)
    {
        origin_id[slot] = e->id;
        origin_playlist[slot] = e->playlist;
    }
    e->playlist = -1;
}

static int origin_of(sound_system *ss, stream_entry *e)
{
    int slot = e - ss->streams;

    if (slot < MAX_STREAMS && origin_id[slot] == e->id)
        return origin_playlist[slot];
    return -1;
}

/* Detach and fade out every attached stream except keep_id. */
static void fade_out_others(sound_system *ss, int keep_id, const char *why)
{
    int i;

    for (i = 0; i < stream_count(ss); ++i)
    {
        stream_entry *e = &ss->streams[i];
        if (e->handle && e->id && e->id != keep_id && e->playlist >= 0)
        {
            if (why)
                mlog("  FIX: stream id %d (playlist %d) %s, fading it out", e->id, e->playlist, why);
            detach(ss, e);
            fade_out(ss, e->id, SWITCH_FADE_MS);
        }
    }
}

/* Bring stream e (attached to playlist) to the music volume. While music is muted (volume 0,
 * e.g. window inactive) a fade "to 0" would count as a finished fade-out and stop the track, so
 * then the fade is removed and the track plays at volume 0; S4's volume setter raises it on
 * unmute. */
static void fade_in(sound_system *ss, stream_entry *e, int volume)
{
    if (volume > 0)
    {
        real_fade(ss, e->id, volume, SWITCH_FADE_MS);
        return;
    }
    remove_fades(ss, e->id);
    e->volume = 0;
    ail_set_stream_volume(e->handle, 0);
    mlog("  music is muted: track id %d kept playing at volume 0", e->id);
}

static void set_current(sound_system *ss, int playlist, stream_entry *e)
{
    ss->current_playlist = playlist;
    if (ss->playlists && playlist >= 0 && playlist < ss->nplaylists)
    {
        BYTE *list = (BYTE *)ss->playlists + playlist * 0x2c;
        *(int *)(list + 0x24) = e->id;
        *(void **)(list + 0x28) = e->handle;
    }
}

/* S4 has only a few stream slots. Fast back-and-forth switches fill them with fading-out
 * tracks, the switch then fails silently and S4's director and the music get out of step.
 * Free a slot by stopping the quietest track that is fading out. */
static void make_room(sound_system *ss)
{
    stream_entry *quietest = NULL;
    int i;

    for (i = 0; i < stream_count(ss); ++i)
    {
        stream_entry *e = &ss->streams[i];
        if (!e->handle)
            return;
        if (e->playlist < 0 && (!quietest || e->volume < quietest->volume))
            quietest = e;
    }
    if (quietest)
    {
        mlog("  all %d stream slots in use: stopping fading-out track id %d (vol %d)",
                ss->nstreams, quietest->id, quietest->volume);
        stop_sample(ss, quietest->id);
    }
}

static int __stdcall my_switch(int playlist, int volume)
{
    sound_system *ss = *sound_system_ptr;
    stream_entry *e, *reuse = NULL;
    int new_id, i;

    if (!ss || !ss->streams)
        return real_switch(playlist, volume);
    log_streams(ss, "switch requested");
    mlog("  -> playlist %d, volume %d", playlist, volume);

    for (i = 0; i < stream_count(ss); ++i)
    {
        e = &ss->streams[i];
        if (!e->handle || !e->id)
            continue;
        if (e->playlist == playlist)
        {
            /* Already playing this playlist: S4 would restart the track. */
            mlog("  playlist %d is already playing (id %d), nothing to switch", playlist, e->id);
            set_current(ss, playlist, e);
            fade_out_others(ss, e->id, "still attached");
            return e->id;
        }
        if (e->playlist < 0 && origin_of(ss, e) == playlist)
        {
            int status = ail_stream_status(e->handle);
            if ((status == SMP_PLAYING || status == SMP_STOPPED) && (!reuse || e->volume > reuse->volume))
                reuse = e;
        }
    }

    if (reuse)
    {
        /* Switching back while the old track is still fading out: fade it back in. */
        mlog("  switching back: track id %d of playlist %d is still fading out, fading it back in",
                reuse->id, playlist);
        reuse->playlist = playlist;
        set_current(ss, playlist, reuse);
        fade_out_others(ss, reuse->id, NULL);
        fade_in(ss, reuse, volume);
        log_streams(ss, "switch done");
        return reuse->id;
    }

    make_room(ss);
    for (i = 0; i < stream_count(ss); ++i)
    {
        e = &ss->streams[i];
        if (i < MAX_STREAMS && e->handle && e->playlist >= 0)
        {
            origin_id[i] = e->id;   /* the switch detaches it: remember where it came from */
            origin_playlist[i] = e->playlist;
        }
    }
    new_id = real_switch(playlist, volume);
    if (!new_id)
    {
        mlog("  switch did not start a stream");
        return new_id;
    }
    fade_out_others(ss, new_id, "was not faded out by the switch");
    if (volume <= 0 && (e = find_stream(ss, new_id)))
        fade_in(ss, e, volume);
    log_streams(ss, "switch done");
    return new_id;
}

/* ---- fix 3: end-of-track callback on the game thread ---------------------------------------- */

static void __stdcall my_stream_cb(void *hstream)
{
    /* Miles service thread: only queue it. No Miles calls here. */
    EnterCriticalSection(&queue_lock);
    if (queue_len < (int)(sizeof(queue) / sizeof(queue[0])))
        queue[queue_len++] = hstream;
    else
        InterlockedIncrement(&queue_dropped);
    LeaveCriticalSection(&queue_lock);
}

static void drain_queue(void)
{
    void *items[64];
    int n, i, j;
    sound_system *ss;

    if (!queue_len)
        return;
    EnterCriticalSection(&queue_lock);
    n = queue_len;
    memcpy(items, queue, n * sizeof(items[0]));
    queue_len = 0;
    LeaveCriticalSection(&queue_lock);

    if (queue_dropped)
        mlog("WARNING: %ld end-of-track events dropped (queue full)", InterlockedExchange(&queue_dropped, 0));
    if (!(ss = *sound_system_ptr) || !ss->streams)
        return;
    for (i = 0; i < n; ++i)
    {
        stream_entry *e = NULL;
        int status, id, list;

        for (j = 0; j < ss->nstreams; ++j)
            if (ss->streams[j].handle == items[i])
                e = &ss->streams[j];
        if (!e)
        {
            mlog("track ended, but its stream was already closed: ignored");
            continue;
        }
        if ((status = ail_stream_status(e->handle)) != SMP_DONE)
        {
            mlog("track end for stream id %d, but it is %s now: ignored", e->id, status_name(status));
            continue;
        }
        id = e->id;
        list = e->playlist;
        real_stream_cb(items[i]);
        if (list >= 0)
            mlog("track ended (id %d, playlist %d): next track started", id, list);
        else
            mlog("track ended (id %d, detached): closed", id);
    }
}

/* ---- fix 5: watchdog after each Perform ----------------------------------------------------- */

static void watchdog(void)
{
    sound_system *ss = *sound_system_ptr;
    DWORD now = GetTickCount();
    int i, n, attached = 0, paused = 0, newest = 0;

    if (!ss || !ss->streams)
        return;
    n = stream_count(ss);
    for (i = 0; i < n; ++i)
    {
        stream_entry *e = &ss->streams[i];
        int status;

        if (!e->handle || !e->id)
        {
            orphan_id[i] = 0;
            continue;
        }
        status = ail_stream_status(e->handle);
        if (status == SMP_STOPPED)
            ++paused;
        if (e->playlist >= 0)
        {
            ++attached;
            if (e->id > newest)
                newest = e->id;
            orphan_id[i] = 0;
        }
        else if (e->volume > 0 && status == SMP_PLAYING && !has_fade(ss, e->id))
        {
            if (orphan_id[i] != e->id)
            {
                orphan_id[i] = e->id;
                orphan_since[i] = now;
            }
            else if (now - orphan_since[i] >= ORPHAN_GRACE_MS)
            {
                log_streams(ss, "watchdog");
                mlog("  FIX: detached stream id %d plays at volume %d with no fade, fading it out",
                        e->id, e->volume);
                fade_out(ss, e->id, SWITCH_FADE_MS);
                orphan_id[i] = 0;
            }
        }
        else
            orphan_id[i] = 0;
    }

    if (paused != last_paused)
    {
        if (last_paused >= 0)
            mlog("paused music streams: %d (was %d)", paused, last_paused);
        last_paused = paused;
    }

    if (attached < 2)
    {
        multi_since = 0;
        return;
    }
    if (!multi_since)
    {
        multi_since = now ? now : 1;
        return;
    }
    if (now - multi_since < MULTI_GRACE_MS)
        return;
    multi_since = 0;
    log_streams(ss, "watchdog");
    for (i = 0; i < n; ++i)
    {
        stream_entry *e = &ss->streams[i];
        if (e->handle && e->id && e->playlist >= 0 && e->id != newest)
        {
            mlog("  FIX: DOUBLE MUSIC, stream id %d (playlist %d) also attached, fading it out (keeping id %d)",
                    e->id, e->playlist, newest);
            detach(ss, e);
            fade_out(ss, e->id, SWITCH_FADE_MS);
        }
    }
}

/* Fades of paused streams: stop fade-outs to 0, hide fade-ins from Perform for this tick. */
#define MAX_FADES 256
static int frozen_slot[MAX_FADES];
static fade_entry *frozen_fade[MAX_FADES];
static int last_frozen;

static int handle_paused_fades(sound_system *ss)
{
    int slot, i, n, nfrozen = 0;

    if (!ss->fades || !ss->streams)
        return 0;
    n = ss->nstreams + ss->nsamples;
    if (n > MAX_FADES)
        n = MAX_FADES;
    for (slot = 0; slot < n; ++slot)
    {
        fade_entry *f = ss->fades[slot];
        stream_entry *e = NULL;

        if (!f)
            continue;
        for (i = 0; i < ss->nstreams; ++i)
            if (ss->streams[i].handle && ss->streams[i].id == f->id)
                e = &ss->streams[i];
        if (!e || ail_stream_status(e->handle) != SMP_STOPPED)
            continue;
        if (f->step <= 0 && f->target <= 0)
        {
            mlog("stream id %d is paused while fading out: stopped", f->id);
            stop_sample(ss, f->id);  /* Perform then drops the fade entry */
            continue;
        }
        frozen_slot[nfrozen] = slot;
        frozen_fade[nfrozen++] = f;
        ss->fades[slot] = NULL;
    }
    if (nfrozen != last_frozen)
    {
        mlog("fades frozen while paused: %d (was %d)", nfrozen, last_frozen);
        last_frozen = nfrozen;
    }
    return nfrozen;
}

/* In-game only: S4's music director (0x4f2bc0, object at 0x14540d0) keeps the playlist it
 * last asked for at +0x38 (0 settle, 1 fight, 3 dark land) and only asks again when that
 * changes. If a switch was lost, music and director stay out of step (e.g. dark-land music
 * outside dark land) until the camera crosses the border again. Re-request it here. */
static DWORD resync_since;

static void resync(sound_system *ss)
{
    BYTE *director = *(BYTE **)VA(0x14540d0), *music = *(BYTE **)VA(0x14540c4);
    stream_entry *attached = NULL;
    int want, volume, i, ok;
    DWORD now = GetTickCount();

    if (!director || !music || !ss->streams)
        return;
    want = *(int *)(director + 0x38);
    volume = *(int *)(music + 0x4);
    for (i = 0; i < stream_count(ss); ++i)
        if (ss->streams[i].handle && ss->streams[i].id && ss->streams[i].playlist >= 0)
            attached = &ss->streams[i];
    if (want != 0 && want != 1 && want != 3)
        ok = 1;
    else if (attached)
        ok = attached->playlist == want  /* other playlists: scripted music, leave it alone */
                || (attached->playlist != 0 && attached->playlist != 1 && attached->playlist != 3);
    else
        ok = volume <= 0;
    if (ok)
    {
        resync_since = 0;
        return;
    }
    if (!resync_since)
    {
        resync_since = now | 1;
        return;
    }
    if (now - resync_since < (attached ? 1500u : 3000u))
        return;
    resync_since = 0;
    if (attached)
        mlog("FIX: director wants playlist %d but playlist %d is playing, switching", want, attached->playlist);
    else
        mlog("FIX: director wants playlist %d but no music is playing, starting it", want);
    my_switch(want, volume);
}

static void my_perform(void)
{
    sound_system *ss;
    int nfrozen = 0, i;
    int in_game = __builtin_return_address(0) == (void *)VA(0x50360a);  /* called from GameTick */

    static int logged_slots;

    drain_queue();
    if ((ss = *sound_system_ptr))
    {
        if (!logged_slots && ss->streams)
        {
            logged_slots = 1;
            mlog("sound engine: %d music stream slots, %d sample slots", ss->nstreams, ss->nsamples);
        }
        nfrozen = handle_paused_fades(ss);
    }
    real_perform();
    /* Perform doesn't create fades, so the hidden slots are still free. */
    for (i = 0; i < nfrozen; ++i)
        ss->fades[frozen_slot[i]] = frozen_fade[i];
    watchdog();
    if (in_game && ss)
        resync(ss);
}

/* ---- S4 Mod API frame listener: drains the queue in menus too ------------------------------- */

typedef struct s4api { void **vtbl; } s4api;
typedef HRESULT (__stdcall *frame_cb)(void *surface, INT32 pillarbox_width, void *reserved);
typedef UINT32 (__stdcall *add_frame_listener_fn)(s4api *api, frame_cb cb);
typedef HRESULT (__stdcall *create_interface_fn)(const GUID *iid, s4api **api);
#define SLOT_ADD_FRAME_LISTENER 6
static const GUID IID_ISettlers4Api2 =
        {0x05104b9f, 0x52d3, 0x4904, {0x8d, 0x6f, 0xa7, 0xc3, 0x01, 0x2e, 0xab, 0xdd}};

static HRESULT __stdcall on_frame(void *surface, INT32 pillarbox_width, void *reserved)
{
    drain_queue();
    return S_OK;
}

static void register_frame_listener(void)
{
    create_interface_fn create;
    HMODULE modapi;
    s4api *api = NULL;

    if (!(modapi = GetModuleHandleA("S4ModApi.dll")) && !(modapi = LoadLibraryA("S4ModApi.dll")))
    {
        mlog("S4ModApi.dll not found: track changes only run during the game tick");
        return;
    }
    if (!(create = (create_interface_fn)GetProcAddress(modapi, "S4CreateInterface"))
            || FAILED(create(&IID_ISettlers4Api2, &api)) || !api)
    {
        mlog("S4CreateInterface failed: track changes only run during the game tick");
        return;
    }
    ((add_frame_listener_fn)api->vtbl[SLOT_ADD_FRAME_LISTENER])(api, on_frame);
}

/* ---- patching -------------------------------------------------------------------------------- */

static int bytes_match(DWORD va, const BYTE *expect, int n)
{
    return !IsBadReadPtr(VA(va), n) && !memcmp(VA(va), expect, n);
}

static void write_code(BYTE *at, const BYTE *code, int n)
{
    DWORD old;
    VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy(at, code, n);
    VirtualProtect(at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, n);
}

static void write_jmp(BYTE *at, void *to, int n)
{
    BYTE code[16];
    int i;

    code[0] = 0xe9;
    *(INT32 *)(code + 1) = (INT32)((BYTE *)to - (at + 5));
    for (i = 5; i < n; ++i)
        code[i] = 0x90;
    write_code(at, code, n);
}

/* Hook a function whose first n bytes are position-independent; returns the trampoline. */
static void *hook(const char *name, DWORD va, const BYTE *prologue, int n, void *replacement)
{
    BYTE *tramp;

    if (!bytes_match(va, prologue, n))
    {
        mlog("%s at 0x%x has unexpected code (changed by another mod?), not hooked", name, va);
        return NULL;
    }
    if (!(tramp = VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)))
        return NULL;
    memcpy(tramp, VA(va), n);
    tramp[n] = 0xe9;
    *(INT32 *)(tramp + n + 1) = (INT32)((VA(va) + n) - (tramp + n + 5));
    write_jmp(VA(va), replacement, n);
    return tramp;
}

static void init(void)
{
    static const BYTE is_running_code[] = {0x55, 0x8b, 0xec, 0x53, 0x56, 0x8b, 0xd9, 0x57};
    static const BYTE switch_code[] = {0x55, 0x8b, 0xec, 0x83, 0xe4, 0xf8};
    static const BYTE perform_code[] = {0x55, 0x8b, 0xec, 0x51, 0x53, 0x57};
    static const BYTE fade_code[] = {0x55, 0x8b, 0xec, 0x83, 0xec, 0x10};
    static const BYTE cb_push[] = {0x68, 0x90, 0x99, 0x69, 0x00};
    static const BYTE stop_code[] = {0x55, 0x8b, 0xec, 0x53, 0x56, 0x8b, 0x75, 0x08};
    HMODULE mss;
    BYTE push[5];
    int fixes = 0;

    base = (BYTE *)GetModuleHandleA(NULL);
    start_tick = GetTickCount();
    InitializeCriticalSection(&log_lock);
    InitializeCriticalSection(&queue_lock);
    open_log();
    mlog("S4MusicFix loading");

    /* Build check: every hooked site must look exactly like 2.50.1516. */
    if (!bytes_match(0x69ad00, is_running_code, sizeof(is_running_code))
            || !bytes_match(0x69b060, switch_code, sizeof(switch_code))
            || !bytes_match(0x69a6a0, perform_code, sizeof(perform_code))
            || !bytes_match(0x69a570, fade_code, sizeof(fade_code))
            || !bytes_match(0x69a126, cb_push, sizeof(cb_push))
            || !bytes_match(0x69a910, stop_code, sizeof(stop_code)))
    {
        mlog("unsupported S4_Main.exe build (or music code already changed by another mod), doing nothing");
        return;
    }
    if (!(mss = GetModuleHandleA("mss32.dll")) && !(mss = LoadLibraryA("mss32.dll")))
    {
        mlog("mss32.dll not found, doing nothing");
        return;
    }
    if (!(ail_stream_status = (ail_stream_status_fn)GetProcAddress(mss, "_AIL_stream_status@4"))
            || !(ail_set_stream_volume = (ail_set_stream_volume_fn)GetProcAddress(mss, "_AIL_set_stream_volume@8")))
    {
        mlog("Miles stream functions not found in mss32.dll, doing nothing");
        return;
    }

    sound_system_ptr = (sound_system **)VA(0x146b124);
    stop_sample = (stop_fn)VA(0x69a910);
    real_stream_cb = (stream_cb_fn)VA(0x699990);
    game_delete = (game_delete_fn)VA(0xd512b6);

    write_jmp(VA(0x69ad00), (void *)my_is_running, 5);
    ++fixes;
    if ((real_fade = (fade_fn)hook("Fade", 0x69a570, fade_code, sizeof(fade_code), (void *)my_fade)))
        ++fixes;
    else
        real_fade = (fade_fn)VA(0x69a570);
    if ((real_switch = (switch_fn)hook("switch", 0x69b060, switch_code, sizeof(switch_code), (void *)my_switch)))
        ++fixes;
    /* Queue + watchdog need both the callback redirect and the Perform hook. */
    if ((real_perform = (perform_fn)hook("Perform", 0x69a6a0, perform_code, sizeof(perform_code), (void *)my_perform)))
    {
        push[0] = 0x68;
        *(void **)(push + 1) = (void *)my_stream_cb;
        write_code(VA(0x69a126), push, sizeof(push));
        fixes += 2;
        register_frame_listener();
    }
    mlog("S4MusicFix loaded, %d of 5 fixes active", fixes);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    HMODULE self;

    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(instance);
        /* Miles LoadLibrary/FreeLibrary's every *.asi in the game folder looking for codecs.
         * Pin this module so the hooks can never point into an unloaded DLL, and only patch once. */
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                (LPCSTR)DllMain, &self);
        if (!base)
            init();
    }
    return TRUE;
}
