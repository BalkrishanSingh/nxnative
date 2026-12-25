// Pacer unit tests: given a clock sequence, the expected wait durations are hand-calculated. The period 16.666 ms is written as P = 16666667 ns.
#include "../nvn/nvn_pace.h"
#include "../nvn/nvn_frame_delay.h"
#include <stdio.h>

int main(void) {
    const uint64_t P = 16666667, MS = 1000000;
    struct { uint64_t now, period, want; const char *why; } c[] = {
        {1000 * MS, P, 0, "first frame: starts the beat, no wait"},
        {1005 * MS, P, 1000 * MS + P - 1005 * MS, "5 ms early: wait until 1000+P"},
        {1000 * MS + 2 * P - 2 * MS, P, 2 * MS, "third frame 2 ms early: wait 2 ms"},
        {1000 * MS + 3 * P + 3 * MS, P, 0, "3 ms late (less than a period): present at once, beat point stays 1000+3P"},
        {1000 * MS + 4 * P - 1 * MS, P, 1 * MS, "next frame 1 ms early: wait until 1000+4P in the original phase"},
        {1000 * MS + 7 * P, P, 0, "two periods behind (stall): restart the beat now, no burst to catch up"},
        {1000 * MS + 7 * P + 4 * MS, P, P - 4 * MS, "next frame after the restart: wait until the new target"},
        {1000 * MS + 9 * P, 0, 0, "period 0 (DM_PRESENT_HZ=0): no wait"},
        {1000 * MS + 9 * P + 1 * MS, 2 * P, 2 * P - 1 * MS, "back to interval 2: beat point = previous frame time 9P + 2P"},
        {1000 * MS + 11 * P + 3 * MS, 2 * P, 2 * P - 3 * MS, "interval 2, next frame: beat point 13P"},
    };
    nvn_pacer p = {0}; int fail = 0, n = sizeof c / sizeof *c;
    for (int i = 0; i < n; i++) {
        uint64_t got = nvn_pace(&p, c[i].now, c[i].period);
        int ok = got == c[i].want;
        printf("%-52s expected wait %8.3f ms → got %8.3f ms %s\n", c[i].why, c[i].want / 1e6, got / 1e6, ok ? "✓" : "✗");
        fail += !ok;
    }
    // The acquire / present cycle of hle_nvn.c, replayed: acquire waits for its texture's slot time avail[i] (when the beat paces the frame), the frame takes `work`,
    // present schedules the slot (nvn_pace, or nvn_pace_follow for a frame the display link paced) and the texture comes free one period after it
    {
        // A caller that waits, 1 ms of work a frame: 60.0 fps with any swap chain. With three or four textures the slot runs two or three periods ahead of the present,
        // and a cap on that lead (one period) presented at 87 and 116 fps
        for (int ntex = 2; ntex <= 4; ntex++) {
            nvn_pacer q = {0}; uint64_t avail[4] = {0}, t = 1000 * MS, t100 = 0; int k;
            for (k = 0; k < 1100; k++) { if (k == 100) t100 = t; if (avail[k % ntex] > t) t = avail[k % ntex]; t += MS; avail[k % ntex] = t + nvn_pace(&q, t, P) + P; }
            double fps = 1000.0 / ((t - t100) / 1e9); int ok = fps > 59.9 && fps < 60.1; n++; fail += !ok;
            printf("%d textures, the beat paces, 1 ms of work             %6.2f fps (60) %s\n", ntex, fps, ok ? "✓" : "✗");
        }
        // The display link paces 18,000 frames 12.5 ms apart (Ocarina of Time on a 120 Hz variable-refresh link), then goes silent and the beat takes over: the first wait
        // for a slot is within one period of the last present (stepping the beat for the link's frames left it 75 s ahead), and the beat then runs at the period
        for (int ntex = 2; ntex <= 3; ntex++) {
            nvn_pacer q = {0}; uint64_t avail[4] = {0}, t = 5000 * MS, worst = 0, t0 = 0; int k;
            for (k = 0; k < 18000; k++) { t += 12500000ull; nvn_pace_follow(&q, t); avail[k % ntex] = t + P; }
            for (; k < 18000 + 600; k++) {
                uint64_t w = avail[k % ntex] > t ? avail[k % ntex] - t : 0; if (w > worst) worst = w;
                t += w + MS; if (k == 18100) t0 = t;
                avail[k % ntex] = t + nvn_pace(&q, t, P) + P;
            }
            double per = (t - t0) / 499.0 / 1e6; int ok = worst <= P && per > 16.66 && per < 16.67; n++; fail += !ok;
            printf("%d textures, link paces 18,000 early frames, then silent: worst wait %.3f ms (≤ P), then %.3f ms a frame %s\n", ntex, worst / 1e6, per, ok ? "✓" : "✗");
        }
        // Handing back and forth: the link paces at 12.5 ms, goes silent for 300 frames, comes back, goes silent again. Every wait stays within one period
        { nvn_pacer q = {0}; uint64_t avail[3] = {0}, t = 5000 * MS, worst = 0; int k = 0;
          for (int phase = 0; phase < 6; phase++)
              for (int j = 0; j < 300; j++, k++) {
                  if (phase % 2 == 0) { t += 12500000ull; nvn_pace_follow(&q, t); avail[k % 3] = t + P; continue; }
                  uint64_t w = avail[k % 3] > t ? avail[k % 3] - t : 0; if (w > worst) worst = w;
                  t += w + 4 * MS; avail[k % 3] = t + nvn_pace(&q, t, P) + P;
              }
          int ok = worst <= P; n++; fail += !ok;
          printf("%-52s worst wait %8.3f ms (≤ P) %s\n", "link paced / silent / paced ... (3 textures)", worst / 1e6, ok ? "✓" : "✗"); }
    }
    {
        n++; fail += nvn_delay_cap_ms(NULL) != 0;
        for (int ms = 0; ms <= 12; ++ms) {
            char text[4]; snprintf(text, sizeof text, "%d", ms);
            n++; fail += nvn_delay_cap_ms(text) != ms;
        }
        const char *bad[] = {"", "01", "1.5", "6ms", "13", "120", "12ms", " 1", "-1", "0x6", "999999999999999999999", "abc"};
        for (unsigned i = 0; i < sizeof bad / sizeof *bad; i++) { n++; fail += nvn_delay_cap_ms(bad[i]) != -1; }
        nvn_frame_delay d = {0};
        uint64_t t = 1000 * MS, prev = 0;
        int stable = 1, phase = 1;
        for (int i = 1; i <= 300; i++, t += P) {
            uint64_t delay = nvn_delay_next(&d, i, t, d.release + 4 * MS, t + MS / 2, 10 * MS);
            stable &= delay <= prev + MS / 10 && (i > 121 || delay == 0);
            uint64_t start = t + delay, wait = P - 4 * MS + delay - prev;
            nvn_delay_fstep(&start, &wait, delay, prev);
            phase &= start == t && wait == P - 4 * MS;
            prev = delay;
        }
        printf("4 ms of work, 0.5 ms callback lag: %.3f ms adaptive delay (9.667 expected)\n", prev / 1e6);
        n++; fail += !stable || prev != 9666666;
        n++; fail += !phase;
        // A very light frame can use the full cap. A slower one still reserves 2.5 ms.
        for (int cap = 11; cap <= 12; cap++) {
            nvn_frame_delay light = {0};
            uint64_t delay = 0;
            for (int i = 1; i <= 300; i++)
                delay = nvn_delay_next(&light, i, i * P, light.release + MS, i * P + MS / 2, cap * MS);
            n++; fail += delay != cap * MS;
            n++; fail += nvn_delay_next(&light, 301, 301 * P, light.release + 2 * MS, 301 * P + MS / 2, cap * MS)
                         != (cap == 12 ? 11666666 : 11000000);
        }
        // Keep the release deadline across a late CPU wake when the GPU and screen are on time.
        nvn_frame_delay warm = d;
        const uint64_t ages[] = {2 * MS, 2 * MS + 1, 3 * MS, 8 * MS, 9 * MS, MS / 2};
        const uint64_t want[] = {6 * MS, 6 * MS - 1, 5 * MS, 0, 0, MS / 10};
        for (unsigned k = 0; k < sizeof ages / sizeof *ages; k++) {
            uint64_t shown = t + k * P;
            uint64_t got = nvn_delay_next(&warm, 301 + k, shown, warm.release + 4 * MS, shown + ages[k], 6 * MS);
            n++; fail += got != want[k] || warm.release != shown + ages[k] + got;
        }
        nvn_frame_delay stale = d, late = d, heavy = d;
        n++; fail += nvn_delay_next(&stale, 301, t, t - 3 * MS, t + P, 6 * MS) != 0 || stale.clean;
        n++; fail += nvn_delay_next(&late, 301, t, t - MS, t + 3 * MS, 6 * MS) != 0 || late.clean;
        heavy.peak = 9 * MS;
        n++; fail += nvn_delay_next(&heavy, 301, t, t - 2 * MS, t + 3 * MS, 6 * MS) != 2176666;
        nvn_frame_delay a = d, b = d, c = d;
        n++; fail += nvn_delay_next(&a, 301, t, 0, t, 10 * MS) != 0 || a.clean;
        n++; fail += nvn_delay_next(&b, 301, t, t - MS / 2, t, 10 * MS) != 0 || b.clean;
        n++; fail += nvn_delay_next(&c, 302, t, t - 3 * MS, t, 10 * MS) != 0 || c.clean;
        n++; fail += nvn_delay_next(&d, 301, t + P, t - 2 * MS, t + P, 10 * MS) != 0 || d.clean;
        uint64_t missing = 0, none = 0;
        n++; fail += nvn_delay_fstep(&missing, &none, 0, prev) != 0 || missing || none;
        int recovered = 1;
        for (int i = 302; i <= 422; i++) {
            uint64_t shown = t + (i - 301) * P;
            uint64_t delay = nvn_delay_next(&a, i, shown, a.release + 4 * MS, shown + MS / 2, 6 * MS);
            recovered &= delay == (i == 422 ? MS / 10 : 0);
        }
        n++; fail += !recovered;
        // Selective 30-frame recovery: only for an isolated near-miss after 220 clean
        // post-warmup frames if applying delay. Retain the peak and ramp at 0.05 ms
        // for 80 clean post-recovery frames before resuming 0.1 ms/frame.
        {
            nvn_frame_delay s = {0};
            uint64_t ts = 1000 * MS;
            unsigned r = 0, fl = 0;
            nvn_delay_next_why(&s, 1, ts, s.release + 3 * MS, ts + MS / 2, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_INIT || s.target != 120 || !(fl & NVN_DELAY_F_RECOVERY);
            ts += P;
            for (int i = 2; i <= 340; i++, ts += P)
                nvn_delay_next_why(&s, i, ts, s.release + 3 * MS, ts + MS / 2, 10 * MS, &r, &fl);
            // Frame 341: stable == 219 (just below 220 guard) -> full 120-frame recovery, exact peak retained.
            nvn_frame_delay early = s;
            uint64_t early_work = (ts - MS / 2) - early.release;
            uint64_t w = nvn_delay_next_why(&early, 341, ts, ts - MS / 2, ts + MS / 2, 10 * MS, &r, &fl);
            n++; fail += w != 0 || r != NVN_DELAY_NEAR_FULL || early.target != 120 || early.in_short || early.peak != early_work;
            // min_spare + 1 ns stays clean.
            nvn_frame_delay safe = s;
            w = nvn_delay_next_why(&safe, 341, ts, ts - MS - 1, ts + MS / 2, 10 * MS, &r, &fl);
            n++; fail += w == 0 || r != NVN_DELAY_NONE;
            // Frame 341 clean -> frame 342 has stable == 220 -> exact 1 ms spare triggers 30-frame short recovery.
            nvn_delay_next_why(&s, 341, ts, s.release + 3 * MS, ts + MS / 2, 10 * MS, &r, &fl);
            ts += P;
            nvn_frame_delay keep_hi = s;
            keep_hi.peak = 12 * MS;
            nvn_delay_next_why(&keep_hi, 342, ts, ts - MS, ts + MS / 2, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_NEAR_SHORT || keep_hi.peak != 12 * MS;
            uint64_t spike_work = (ts - MS) - s.release;
            w = nvn_delay_next_why(&s, 342, ts, ts - MS, ts + MS / 2, 10 * MS, &r, &fl);
            n++; fail += w != 0 || r != NVN_DELAY_NEAR_SHORT || s.target != 30 || !s.in_short || s.peak != spike_work;
            // Exact 1 ms spare during recovery or 0 ms spare (end == shown) escalates to full recovery.
            nvn_frame_delay exact = s;
            uint64_t exact_work = (ts + P - MS) - exact.release;
            nvn_delay_next_why(&exact, 343, ts + P, ts + P - MS, ts + P + MS / 2, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_NEAR_FULL || exact.target != 120 || exact.in_short || exact.peak != exact_work;
            // Second near-miss during short recovery escalates to full 120-frame recovery, keeping peak.
            nvn_frame_delay esc = s;
            for (int k = 1; k <= 10; k++)
                nvn_delay_next_why(&esc, 342 + k, ts + k * P, esc.release + 3 * MS, ts + k * P + MS / 2, 10 * MS, &r, &fl);
            uint64_t esc_peak = esc.peak;
            w = nvn_delay_next_why(&esc, 353, ts + 11 * P, ts + 11 * P - MS / 2, ts + 11 * P + MS / 2, 10 * MS, &r, &fl);
            n++; fail += w != 0 || r != NVN_DELAY_NEAR_FULL || esc.target != 120 || esc.in_short || esc.slow_ramp || esc.peak < esc_peak;
            // Clean short recovery: 30 zero-wait frames, then 0.05 ms/frame for 80 frames, then 0.1 ms/frame.
            int ok_ramp = 1;
            for (int k = 1; k <= 112; k++) {
                uint64_t tk = ts + k * P;
                uint64_t dk = nvn_delay_next_why(&s, 342 + k, tk, s.release + 3 * MS, tk + MS / 2, 10 * MS, &r, &fl);
                if (k <= 30) ok_ramp &= dk == 0 && (fl & NVN_DELAY_F_RECOVERY) && (k < 30 ? s.in_short : !s.in_short);
                else if (k <= 110) ok_ramp &= dk == (uint64_t)(k - 30) * 50000 && !(fl & NVN_DELAY_F_RECOVERY);
                else ok_ramp &= dk == 4000000 + (uint64_t)(k - 110) * 100000 && !(fl & NVN_DELAY_F_RECOVERY);
                // Near-miss during the 80-frame slow ramp escalates to full 120-frame recovery.
                if (k == 50) {
                    nvn_frame_delay mid = s;
                    nvn_delay_next_why(&mid, 342 + k + 1, tk + P, tk + P - MS / 2, tk + P + MS / 2, 10 * MS, &r, &fl);
                    n++; fail += r != NVN_DELAY_NEAR_FULL || mid.target != 120 || mid.slow_ramp != 0 || mid.in_short != 0;
                }
            }
            n++; fail += !ok_ramp || s.slow_ramp != 0 || s.in_short != 0;
            // Re-eligible after 220 clean post-warmup frames following short recovery.
            nvn_frame_delay reelig = s;
            for (int k = 113; k <= 250; k++) {
                uint64_t tk = ts + k * P;
                nvn_delay_next_why(&reelig, 342 + k, tk, reelig.release + 3 * MS, tk + MS / 2, 10 * MS, &r, &fl);
            }
            nvn_delay_next_why(&reelig, 593, ts + 251 * P, ts + 251 * P - MS / 2, ts + 251 * P + MS / 2, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_NEAR_SHORT || reelig.target != 30;
            // 219 clean post-warmup frames with delay == 0 (wake-limited) + 1 active-delay frame still takes full recovery.
            nvn_frame_delay inactive = {0};
            uint64_t ti = 1000 * MS;
            for (int i = 1; i <= 121; i++, ti += P)
                nvn_delay_next_why(&inactive, i, ti, inactive.release + 3 * MS, ti + MS / 2, 10 * MS, &r, &fl);
            for (int i = 122; i <= 340; i++, ti += P)
                nvn_delay_next_why(&inactive, i, ti, inactive.release + 3 * MS, ti + 12 * MS, 10 * MS, &r, &fl);
            nvn_delay_next_why(&inactive, 341, ti, inactive.release + 3 * MS, ti + MS / 2, 10 * MS, &r, &fl);
            n++; fail += inactive.delay == 0 || inactive.stable != 1;
            nvn_delay_next_why(&inactive, 342, ti + P, ti + P - MS / 2, ti + P + MS / 2, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_NEAR_FULL || inactive.target != 120;
            // Full-recovery triggers: delay==0, mode, ticket jump, cadence jitter, wake inversion/late, missing/equal end, overrun.
            nvn_frame_delay zero_d = {0};
            uint64_t tz = 1000 * MS;
            for (int i = 1; i <= 350; i++, tz += P)
                nvn_delay_next_why(&zero_d, i, tz, zero_d.release + 14 * MS, tz + MS / 2, 10 * MS, &r, &fl);
            n++; fail += zero_d.delay != 0 || zero_d.stable != 0 || !(fl & NVN_DELAY_F_WORK_ZERO);
            uint64_t zero_work = (tz - MS / 2) - zero_d.release;
            nvn_delay_next_why(&zero_d, 351, tz, tz - MS / 2, tz + MS / 2, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_NEAR_FULL || zero_d.target != 120 || zero_d.peak != zero_work;
            nvn_frame_delay c0 = s, tjump = s, cfast = s, cslow = s, winv = s, wlate = s, eeq = s, over = s, over2 = s, miss = s, noshow = s;
            uint64_t tn = ts + 113 * P;
            nvn_delay_next_why(&c0, 455, tn, tn - 3 * MS, tn + MS / 2, 0, &r, &fl);
            n++; fail += r != NVN_DELAY_MODE || c0.target != 120 || c0.peak != 0;
            nvn_delay_next_why(&tjump, 456, tn, tn - 3 * MS, tn + MS / 2, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_TICKET || tjump.target != 120 || tjump.peak != 0;
            nvn_delay_next_why(&cfast, 455, tn - 600000, tn - 3 * MS, tn + MS / 2, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_CADENCE || cfast.target != 120 || cfast.peak != 0;
            nvn_delay_next_why(&cslow, 455, tn + 600000, tn - 3 * MS, tn + MS / 2, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_CADENCE || cslow.target != 120 || cslow.peak != 0;
            nvn_delay_next_why(&winv, 455, tn, tn - 3 * MS, tn - 1, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_WAKE || winv.target != 120 || winv.peak != 0;
            nvn_delay_next_why(&wlate, 455, tn, tn - 3 * MS, tn + P - 2500000, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_WAKE || wlate.target != 120 || wlate.peak != 0;
            nvn_delay_next_why(&eeq, 455, tn, eeq.release, tn + MS / 2, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_MISSING || eeq.target != 120 || eeq.peak != 0;
            nvn_delay_next_why(&over, 455, tn, tn, tn + MS / 2, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_OVERRUN || over.target != 120 || over.peak != 0;
            nvn_delay_next_why(&over2, 455, tn, tn + 1, tn + MS / 2, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_OVERRUN || over2.target != 120 || over2.peak != 0;
            nvn_delay_next_why(&miss, 455, tn, 0, tn + MS / 2, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_MISSING || miss.target != 120 || miss.peak != 0;
            nvn_delay_next_why(&noshow, 455, 0, tn - 3 * MS, tn + MS / 2, 10 * MS, &r, &fl);
            n++; fail += r != NVN_DELAY_CADENCE || noshow.target != 120 || noshow.peak != 0;
        }
        uint64_t start = t + P, wait = 2 * P - 4 * MS - prev;
        nvn_delay_fstep(&start, &wait, 0, prev);
        n++; fail += start != t + P || wait != 2 * P - 4 * MS;
    }
    printf("== %d checks, %d failed ==\n", n, fail);
    return fail != 0;
}
