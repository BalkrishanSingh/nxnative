// Fixed 60 Hz, depth 1, no display link. All times are monotonic ns.
// When ticket N reaches the screen, N+1 should already have finished its present pass.
// The acquire we release now makes N+2. Budget it to finish before the NEXT refresh,
// leaving a whole refresh for the system. Unsafe samples forfeit the delay; an isolated
// near-miss after stable operation takes a shorter recovery that keeps the peak.
#pragma once
#include <stdint.h>
#include <string.h>

// DOJ on an M1 at 60 Hz measured 31.23 ms median present call to screen.
// Replaying 5,771 frames with 0.50 ms callback lag and a 0.48 ms present pass
// left a modeled 1.81 ms minimum spare at 6 ms. At 8 ms one frame ran over.
static inline int nvn_delay_cap_ms(const char *s) {
    if (!s || !strcmp(s, "0")) return 0;
    if (s[0] == '1' && s[1] >= '0' && s[1] <= '2' && !s[2]) return 10 + (s[1] - '0');
    return s[0] >= '1' && s[0] <= '9' && !s[1] ? s[0] - '0' : -1;
}

enum {
    NVN_DELAY_NONE = 0,
    NVN_DELAY_INIT,
    NVN_DELAY_MODE,
    NVN_DELAY_WAKE,
    NVN_DELAY_TICKET,
    NVN_DELAY_CADENCE,
    NVN_DELAY_MISSING,
    NVN_DELAY_OVERRUN,
    NVN_DELAY_NEAR_SHORT,
    NVN_DELAY_NEAR_FULL,
    NVN_DELAY_REASONS
};

enum {
    NVN_DELAY_F_RECOVERY = 1u << 0,
    NVN_DELAY_F_WORK_ZERO = 1u << 1,
    NVN_DELAY_F_WORK_LIM = 1u << 2,
};

typedef struct {
    uint64_t ticket, shown, release, peak, delay;
    unsigned clean, target;   // warmup progress and required clean frames (120 full, 30 short)
    unsigned stable;          // consecutive clean post-warmup frames with delay > 0
    unsigned slow_ramp;       // remaining post-recovery frames capped at 0.05 ms/frame
    unsigned in_short;        // set during the 30-frame recovery; escalates any near-miss to full
} nvn_frame_delay;

static inline uint64_t nvn_delay_next_why(nvn_frame_delay *d, uint64_t ticket, uint64_t shown,
                                          uint64_t end, uint64_t now, uint64_t cap,
                                          unsigned *reason, unsigned *flags) {
    const uint64_t period = 1000000000 / 60, margin = 2500000;
    const uint64_t wake_allowance = 2000000, jitter = 500000, min_spare = 1000000;
    const uint64_t decay = 10000, ramp = 100000, short_ramp = 50000;
    const unsigned full_warmup = 120, short_warmup = 30;
    const unsigned short_guard = 220, short_ramp_frames = 80;
    unsigned r = NVN_DELAY_NONE, fl = 0;
    if (!cap) r = NVN_DELAY_MODE;
    else if (!d->ticket) r = NVN_DELAY_INIT;
    else if (!ticket || ticket != d->ticket + 1) r = NVN_DELAY_TICKET;
    else if (!shown || shown <= d->shown || shown - d->shown < period - jitter || shown - d->shown > period + jitter)
        r = NVN_DELAY_CADENCE;
    else if (now < shown || now - shown >= period - margin) r = NVN_DELAY_WAKE;
    else if (end <= d->release) r = NVN_DELAY_MISSING;
    else if (end >= shown) r = NVN_DELAY_OVERRUN;
    if (r != NVN_DELAY_NONE) {
        *d = (nvn_frame_delay){.ticket = ticket, .shown = shown, .release = now, .target = full_warmup};
        if (reason) *reason = r;
        if (flags) *flags = NVN_DELAY_F_RECOVERY;
        return 0;
    }
    // Include CPU, replay, drawable waits and the present pass. Let the peak fall by
    // only 10 us per frame. Never increase the delay by more than 0.1 ms (0.05 ms
    // for the first 80 clean frames ramping out of a shortened near-miss recovery).
    uint64_t work = end - d->release;
    unsigned need = d->target ? d->target : full_warmup;
    if (shown - end <= min_spare) {
        // GPU finished strictly before refresh, within 1 ms. Back off immediately and
        // keep the measured peak (including this spike) on either recovery path so
        // headroom is never manufactured by clearing history. Shorten recovery only
        // for an isolated near-miss after 220 clean post-warmup frames with active delay.
        uint64_t peak = d->peak > work ? d->peak : work;
        int can_short = !d->in_short && d->clean >= need && d->delay > 0 && d->stable >= short_guard;
        *d = (nvn_frame_delay){
            .ticket = ticket, .shown = shown, .release = now, .peak = peak,
            .target = can_short ? short_warmup : full_warmup,
            .slow_ramp = can_short ? short_ramp_frames : 0,
            .in_short = can_short ? 1u : 0u,
        };
        if (reason) *reason = can_short ? NVN_DELAY_NEAR_SHORT : NVN_DELAY_NEAR_FULL;
        if (flags) *flags = NVN_DELAY_F_RECOVERY;
        return 0;
    }
    d->peak = d->peak > work + decay ? d->peak - decay : work;
    // A late wake already spent part of the requested delay. Keep the old latest
    // release (shown + 2 ms + cap) without restarting warmup over scheduling jitter.
    uint64_t age = now - shown;
    uint64_t excess = age > wake_allowance ? age - wake_allowance : 0;
    uint64_t limit = cap > excess ? cap - excess : 0;
    uint64_t budget = period - margin - age;
    uint64_t slack = budget > d->peak ? budget - d->peak : 0;
    uint64_t step = ramp;
    if (d->clean < need) {
        d->clean++;
        slack = 0;
        fl |= NVN_DELAY_F_RECOVERY;
        if (d->clean >= need) d->in_short = 0;
    } else {
        if (d->slow_ramp) { d->slow_ramp--; step = short_ramp; }
        if (slack < limit && slack < d->delay + step) fl |= NVN_DELAY_F_WORK_LIM;
        if (!slack && budget <= d->peak) fl |= NVN_DELAY_F_WORK_ZERO;
        if (slack > limit) slack = limit;
        if (slack > d->delay + step) slack = d->delay + step;
        d->stable = slack > 0 ? d->stable + 1 : 0;
    }
    d->ticket = ticket;
    d->shown = shown;
    d->delay = slack;
    d->release = now + slack;   // any timer overshoot counts against the next budget
    if (reason) *reason = NVN_DELAY_NONE;
    if (flags) *flags = fl;
    return slack;
}

static inline uint64_t nvn_delay_next(nvn_frame_delay *d, uint64_t ticket, uint64_t shown,
                                      uint64_t end, uint64_t now, uint64_t cap) {
    return nvn_delay_next_why(d, ticket, shown, end, now, cap, NULL, NULL);
}

// Moving the start by D changes the start-to-start interval AND its pacing wait by
// D - previous D. Undo both changes for frame step. Actual missed refreshes remain.
static inline uint64_t nvn_delay_fstep(uint64_t *start, uint64_t *wait, uint64_t delay, uint64_t previous) {
    if (!*start) return 0;   // no acquire since the last present, no pacing wait to adjust
    *start -= delay;
    *wait = *wait - delay + previous;
    return delay;
}
