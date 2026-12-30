/* Checks the frame limit's timing with a made-up screen: gcc -Wall -Wextra -DPACE_TEST -o /tmp/pace_test port/src/tests/pace_test.c && /tmp/pace_test */
#include "../pace.c"

/* 2000 frames: work ms of drawing, then a swap. The driver has one free buffer: a swap waits only while
 * the picture before it is not on the screen yet. hz 0: never waits. Counts pictures shown for a wrong number of refreshes. */
static int run(int fps, double refresh, double work, double hz, double *mean)
{
	double last = 100, swap_at, go_at, r = hz ? 1000 / hz : 0, shown = 0, first = 0;
	int bad = 0;
	for (int i = 0; i < 2000; i++) {
		pace_plan(pace_length(fps, refresh), last, &swap_at, &go_at);
		double t = last + work + (i % 3) * 0.7;
		if (t < swap_at) t = swap_at;
		if (hz) {
			if (t < shown) t = shown;
			double at = ((double)(long)(t / r + 1e-9) + 1) * r;
			if (i > 5 && (int)((at - shown) / r + 0.5) != (int)(1000.0 / fps / r + 0.5)) bad++;
			shown = at;
		} else t += 1;
		if (t < go_at) t = go_at;
		if (i == 5) first = t;
		last = t;
	}
	*mean = (last - first) / 1994;
	return bad;
}
int main(void)
{
	static const struct { int fps; double refresh, work, hz, want; int slips; } c[] = {
		{ 30, 16.70, 4, 1000 / 16.70, 33.4, 0 }, { 30, 16.70, 14, 1000 / 16.70, 33.4, 0 }, { 30, 16.70, 28, 1000 / 16.70, 33.4, 0 },
		{ 30, 0, 14, 1000 / 16.70, 33.33, 8 }, { 30, 8.333, 14, 120, 33.33, 1 }, { 30, 0, 14, 0, 33.33, 0 },
		{ 60, 0, 4, 1000 / 16.70, 16.7, 0 }, { 60, 0, 13, 1000 / 16.70, 16.7, 0 }, { 60, 0, 4, 0, 16.39, 0 },
	};
	int bad = 0;
	for (size_t i = 0; i < sizeof c / sizeof *c; i++) {
		double mean;
		int slips = run(c[i].fps, c[i].refresh, c[i].work, c[i].hz, &mean);
		int ok = mean > c[i].want - 0.03 && mean < c[i].want + 0.03 && slips <= c[i].slips;
		if (!ok) bad = 1;
		printf("%s: limit %d, drawing %.0f ms, screen %.2f Hz, measured refresh %.2f: %.2f ms per frame, %d of 2000 uneven\n",
		       ok ? "ok" : "FAILED", c[i].fps, c[i].work, c[i].hz, c[i].refresh, mean, slips);
	}
	/* Too slow for the screen's pace: the limit must begin all the same, 240 frames after 30 is switched on in the game. */
	double none = 0;
	int loading = 0, waited = 0;
	for (int i = 0; i < 100; i++) loading += pace_try(60, 0);
	while (waited < 5000 && pace_try(30, 0)) { waited++; if (pace_measure(21, 3, &none)) bad = 1; }
	if (loading != 100 || waited != 240 || none != 0 || pace_try(60, 0) || pace_try(30, 1) || pace_try(0, 0)) {
		bad = 1; printf("FAILED: 30 began after %d frames\n", waited);
	} else printf("ok: 30 begins after %d frames that are too slow to measure\n", waited);
	/* measuring: loading first, then even frames */
	double refresh = -1;
	int n = 0;
	pace_measure(500, 1, &refresh); pace_measure(17, 0.2, &refresh);
	while (!pace_measure(16.7 + (n % 2 ? 0.4 : -0.4), 5, &refresh)) n++;
	if (n != 149 || refresh < 16.69 || refresh > 16.71) { bad = 1; printf("FAILED: measured %.3f after %d\n", refresh, n); }
	/* { every so many frames, how much later one comes, the next is shorter by, all are longer by }: frames until it is measured, 0: never */
	static const struct { int every; double late, early, slow; int want; const char *what; } m[] = {
		{ 25, 5.5, 5.5, 0, 150, "late frames" }, { 7, 4, 4, 0, 150, "many late frames" },
		{ 90, 16.7, 0, 0, 0, "a picture shown twice" }, { 90, 5.5, -5.5, 0, 0, "a picture shown twice, in frames of 22 ms" },
		{ 9, 0, 0, 2, 0, "too slow for the screen" } };
	for (size_t i = 0; i < sizeof m / sizeof *m; i++) {
		int k = 0, got = 0;
		pace_measure(500, 1, &refresh);
		while (k < 1200 && !got) {
			int at = k++ % m[i].every;
			got = pace_measure(16.7 + m[i].slow + (at == 5 ? m[i].late : at == 6 ? -m[i].early : at == 7 && m[i].early < 0 ? 5.7 : 0), 5, &refresh);
		}
		int ok = m[i].want ? got && k == m[i].want && refresh > 16.65 && refresh < 16.75 : !got;
		if (!ok) bad = 1;
		printf("%s: %s: %s after %d frames, %.3f ms\n", ok ? "ok" : "FAILED", m[i].what, got ? "measured" : "not measured", k, got ? refresh : 0);
	}
	/* the frame rate on the screen: { frame length, frames, shown at the end }; it changes about twice a second */
	static const struct { double ms; int frames, want; } r[] = { { 16.7, 300, 60 }, { 33.4, 60, 30 }, { 20, 100, 50 }, { 5, 600, 200 }, { 2000, 2, 1 } };
	double t = 1000;
	if (pace_rate(t) != -1) { bad = 1; printf("FAILED: a frame rate after one frame\n"); }
	for (size_t i = 0; i < sizeof r / sizeof *r; i++) {
		int got = -1, changes = 0;
		double start = t;
		for (int k = 0; k < r[i].frames; k++) {
			int new = pace_rate(t += r[i].ms + (r[i].ms < 100 ? (k % 2 ? 0.3 : -0.3) : 0));
			changes += new != got; got = new;
		}
		int ok = got == r[i].want && changes <= (t - start) / 500 + 2;
		if (!ok) bad = 1;
		printf("%s: frames of %.1f ms: %d per second shown, %d changes in %.1f s\n", ok ? "ok" : "FAILED", r[i].ms, got, changes, (t - start) / 1000);
	}
	/* the letters: every square is covered once, in few rectangles */
	int most = 0, wrong = 0;
	for (size_t g = 0; g < sizeof font / sizeof *font; g++) {
		struct pace_rect q[35];
		int hits[7][5] = { { 0 } }, k = pace_strokes(font[g].row, q);
		if (font[g].c <= '9' && k > most) most = k;
		for (int i = 0; i < k; i++)
			for (int y = q[i].y; y < q[i].y + q[i].h; y++) for (int x = q[i].x; x < q[i].x + q[i].w; x++) hits[y][x]++;
		for (int y = 0; y < 7; y++) for (int x = 0; x < 5; x++) wrong += hits[y][x] != (font[g].row[y] >> (4 - x) & 1);
	}
	if (wrong || most > 7) bad = 1;
	printf("%s: letters: %d wrong squares, at most %d rectangles for a digit\n", wrong || most > 7 ? "FAILED" : "ok", wrong, most);
	/* the number's place: at its edge or in the middle of it, whole, with one to three digits; hidden only where the hint is */
	static const struct { int w, h, u; } size[] = { { 640, 480, 2 }, { 1024, 768, 3 }, { 1920, 1080, 4 }, { 480, 320, 2 } };
	for (size_t i = 0; i < sizeof size / sizeof *size; i++) {
		int w = size[i].w, h = size[i].h, u = size[i].u, off = 0, hidden = 0;
		for (int d = 1; d <= 9; d++) for (int n = 1; n <= 3; n++) {
			if (d == 5) continue;
			struct pace_box b = pace_rate_box(d, w, h, n);
			int left = d % 3 == 1, right = d % 3 == 0, top = d >= 7, bottom = d <= 3;
			if (b.u != u || b.w != (n * 6 + 1) * u || b.h != 9 * u || b.x < 0 || b.y < 0 || b.x + b.w > w || b.y + b.h > h) off++;
			if (left ? b.x != 0 : right ? b.x + b.w != w : abs(2 * b.x + b.w - w) > 1) off++;
			if (top ? b.y != 0 : bottom ? b.y + b.h != h : abs(2 * b.y + b.h - h) > 1) off++;
			for (int k = 6; k <= 8; k += 2) { /* "60 FPS", "NO LIMIT" */
				struct pace_box q = pace_hint_box(w, h, k);
				int over = b.x < q.x + q.w && q.x < b.x + b.w && b.y < q.y + q.h && q.y < b.y + b.h, meet = pace_meet(q, b);
				if (q.x < 0 || q.x + q.w > w || (over && !meet) || (meet && d != 8)) off++;
				hidden += meet;
			}
		}
		if (hidden != (h == 320 ? 6 : 0)) off++; /* above the hint there is room for the number, but not on the smallest screens */
		if (off) bad = 1;
		printf("%s: number on %dx%d: %d wrong places, hidden by the hint in %d cases\n", off ? "FAILED" : "ok", w, h, off, hidden);
	}
	/* the text in pixels: as many white ones as the letters have squares, all inside the box, whose dark edge is even; and room for it */
	static const char *const say[] = { "60 FPS", "30 FPS", "NO LIMIT", "60", "888", "7" };
	int longest = 0, number = 0;
	for (size_t i = 0; i < sizeof say / sizeof *say; i++) {
		struct pace_rect t2[PACE_RECTS];
		int len = (int)strlen(say[i]), hint = i < 3, white = 0, squares = 0, out = 0;
		struct pace_box b = hint ? pace_hint_box(640, 480, len) : pace_rate_box(3, 640, 480, len);
		int e = (hint ? 3 : 1) * b.u, k = pace_text(say[i], b, t2);
		if (t2[0].white || t2[0].x != b.x || t2[0].y != b.y || t2[0].w != b.w || t2[0].h != b.h) out++;
		for (int j = 1; j < k; j++) {
			white += t2[j].w * t2[j].h; out += !t2[j].white;
			if (t2[j].x < b.x + e || t2[j].y < b.y + e || t2[j].x + t2[j].w > b.x + b.w - e || t2[j].y + t2[j].h > b.y + b.h - e) out++;
		}
		for (int c2 = 0; c2 < len; c2++) for (size_t g = 0; g < sizeof font / sizeof *font; g++)
			if (font[g].c == say[i][c2]) for (int y = 0; y < 7; y++) squares += __builtin_popcount(font[g].row[y]);
		if (hint && k > longest) longest = k;
		if (!hint && k > number) number = k;
		int ok = !out && white == squares * b.u * b.u;
		if (!ok) bad = 1;
		printf("%s: \"%s\": %d rectangles, %d outside or wrong\n", ok ? "ok" : "FAILED", say[i], k, out);
	}
	if (longest + number > PACE_RECTS) { bad = 1; printf("FAILED: %d rectangles, room for %d\n", longest + number, PACE_RECTS); }
	struct pace_box q = { 100, 100, 50, 20, 4 }, in = { 120, 110, 10, 10, 2 }, near = { 120, 122, 10, 10, 2 }, far = { 120, 124, 10, 10, 2 };
	if (!pace_meet(q, in) || !pace_meet(near, q) || pace_meet(q, far)) { bad = 1; printf("FAILED: when two boxes meet\n"); }
	return bad;
}
