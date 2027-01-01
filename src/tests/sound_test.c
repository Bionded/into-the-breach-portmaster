/* Checks when the debug log is on and how late sound callbacks are counted:
 * gcc -Wall -Wextra -DSOUND_TEST -o sound_test sound_test.c && ./sound_test */
#define _GNU_SOURCE
#include <string.h>
#include <unistd.h>
#include "../sound.c"
static int bad;
static void is(const char *what, int ok) { printf("%s: %s\n", ok ? "ok" : "FAILED", what); bad |= !ok; }
/* the lines of n calls from one place */
static int lines(const char *value, int n)
{
	static char got[65536];
	int p[2], old = dup(2), count = 0;
	if (value) setenv("ITB_SHIM_LOG", value, 1); else unsetenv("ITB_SHIM_LOG");
	if (pipe(p)) _exit(2);
	dup2(p[1], 2); close(p[1]);
	for (int i = 0; i < n; i++) LOG("line %d\n", i);
	dup2(old, 2); close(old);
	ssize_t r = read(p[0], got, sizeof got - 1);
	close(p[0]);
	got[r > 0 ? r : 0] = 0;
	for (const char *s = got; (s = strstr(s, "itb_shim: line ")); s++) count++;
	return count;
}
/* A mixer like FMOD's: a store of 2048 frames, full or silent, and it needs time after each request. Frames of 2 bytes. */
static int stored = 2048, to_mix, speed, silent, taken;
static void mix(void) { int n = to_mix < speed ? to_mix : speed; stored += n; to_mix -= n; }
static int mixer_ready(void *ref) { (void)ref; return !to_mix; }
static void mixer_fill(void *ref, void *out, int bytes)
{
	(void)ref;
	int n = bytes / 2;
	if (n > stored) { silent++; n = 0; } else { stored -= n; to_mix += n; }
	memset(out, n ? 1 : 0, (size_t)bytes);
	taken += bytes / 2;
}
static int play(int frames, int mix_speed)
{
	static char out[2 * 8192 + 1];
	const struct source m = { mixer_fill, mixer_ready, NULL };
	stored = 2048; to_mix = silent = taken = 0; speed = mix_speed;
	out[2 * frames] = 9;
	int behind = 0;
	for (int i = 0; i < 20; i++) { behind += source_take(&m, out, 2 * frames, 2, 10, mix); while (to_mix) mix(); }
	bad |= taken != 20 * frames || out[2 * frames] != 9;
	return behind;
}
int main(void)
{
	static const int sizes[] = { 1024, 2048, 4096, 8192, 1000, 300 };
	for (int i = 0; i < 6; i++) { char w[64]; snprintf(w, sizeof w, "%d frames at once: no silence", sizes[i]); is(w, !play(sizes[i], 256) && !silent); }
	is("a mixer that is too slow: counted, and the callback ends", play(4096, 1) > 0 && silent > 0);
	is("no variable: the log is on", lines(NULL, 1) == 1);
	is("ITB_SHIM_LOG=1: the same", lines("1", 1) == 1);
	is("ITB_SHIM_LOG=0: nothing", lines("0", 5) == 0);
	is("ITB_SHIM_LOG empty: as without it", lines("", 1) == 1);
	is("one place cannot fill the card", lines(NULL, 2 * LOG_LINES) == LOG_LINES - 3);

	/* a buffer of 43 ms. A firmware may fetch two at once: no fault */
	struct late l = { 0 };
	double t = 5000;
	int told = 0;
	for (int i = 0; i < 1000; i++) told += late_call(&l, t += i % 2 ? 1 : 85, 43);
	is("two at once are not late, no line in the first minute", !l.late && !told && l.calls == 1000);
	for (int i = 0; i < 4000; i++) told += late_call(&l, t += 43, 43);
	is("one line after the first minute, then none while nothing is late", !l.late && told == 1);
	for (int i = 0; i < 6000; i++) told += late_call(&l, t += i % 10 ? 43 : 130, 43);
	is("late ones are counted", l.late == 600 && l.worst == 130);
	is("and told at most once a minute", told > 1 && told <= 1 + (int)(6000 * 51.7 / 60000) + 1);
	return bad;
}
