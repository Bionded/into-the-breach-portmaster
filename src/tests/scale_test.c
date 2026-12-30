/* Checks the size and position arithmetic of scale.c on the build machine:
 * gcc -Wall -Wextra -DSCALE_TEST -o /tmp/scale_test port/src/tests/scale_test.c && /tmp/scale_test */
#include "../scale.c"

static int bad;
static void eq(const char *what, long got, long want)
{
	if (got != want) { bad = 1; printf("FAIL %s: %ld, expected %ld\n", what, got, want); }
}

int main(void)
{
	int w = 0, h = 0;
	eq("640x480 is scaled", scale_pick(640, 480, TEXT_AUTO, &w, &h), 1); eq("w", w, 1024); eq("h", h, 768);
	eq("720x720 is scaled", scale_pick(720, 720, TEXT_AUTO, &w, &h), 1); eq("w", w, 1024); eq("h", h, 1024);
	eq("960x544 is scaled", scale_pick(960, 544, TEXT_AUTO, &w, &h), 1); eq("w", w, 1272); eq("h", h, 720);
	eq("1920x1080 is scaled up", scale_pick(1920, 1080, TEXT_AUTO, &w, &h), 1); eq("w", w, 1280); eq("h", h, 720);
	eq("1440x1080 is scaled up", scale_pick(1440, 1080, TEXT_AUTO, &w, &h), 1); eq("w", w, 1024); eq("h", h, 768);
	eq("1280x960 is scaled up", scale_pick(1280, 960, TEXT_AUTO, &w, &h), 1); eq("w", w, 1024); eq("h", h, 768);
	eq("1280x800 is not", scale_pick(1280, 800, TEXT_AUTO, &w, &h), 0);
	eq("1280x720 is not", scale_pick(1280, 720, TEXT_AUTO, &w, &h), 0);
	eq("1024x768 is told its own size", scale_pick(1024, 768, TEXT_AUTO, &w, &h), 1); eq("w", w, 1024); eq("h", h, 768);
	eq("no screen", scale_pick(0, 0, TEXT_AUTO, &w, &h), 0);
	eq("normal: 1920x1080 is not scaled", scale_pick(1920, 1080, TEXT_NORMAL, &w, &h), 0);
	eq("normal: 1024x768 is told its own size", scale_pick(1024, 768, TEXT_NORMAL, &w, &h), 1); eq("w", w, 1024); eq("h", h, 768);
	eq("normal: 640x480 is still scaled", scale_pick(640, 480, TEXT_NORMAL, &w, &h), 1); eq("w", w, 1024); eq("h", h, 768);
	eq("large: 1280x800", scale_pick(1280, 800, TEXT_LARGE, &w, &h), 1); eq("w", w, 1152); eq("h", h, 720);
	eq("large: 1920x1080", scale_pick(1920, 1080, TEXT_LARGE, &w, &h), 1); eq("w", w, 1280); eq("h", h, 720);
	eq("large: 1280x720 is not", scale_pick(1280, 720, TEXT_LARGE, &w, &h), 0);
	eq("large: 640x480", scale_pick(640, 480, TEXT_LARGE, &w, &h), 1); eq("w", w, 1024); eq("h", h, 768);
	/* never below the size the game accepts */
	for (int x = 160; x < 2600; x += 7) for (int y = 120; y < 1700; y += 7) for (int t = TEXT_AUTO; t <= TEXT_NORMAL; t++)
		if (scale_pick(x, y, (enum text_size)t, &w, &h) && (w < MIN_W || h < MIN_H)) eq("minimum size", w * 10000L + h, 0);
	/* 1920x1080: every place in the drawing can be reached, in order */
	eq("large, right edge", scale_pos(1919, 1920, 1280), 1279);
	eq("large, bottom edge", scale_pos(1079, 1080, 720), 719);
	for (int p = 1; p < 1920; p++) {
		int step = scale_pos(p, 1920, 1280) - scale_pos(p - 1, 1920, 1280);
		if (step < 0 || step > 1) eq("large, no gap", p, 0);
	}
	eq("left edge", scale_pos(0, 640, 1024), 0);
	eq("right edge", scale_pos(639, 640, 1024), 1023);
	eq("middle", scale_pos(320, 640, 1024), 512);
	eq("outside, left", scale_pos(-5, 640, 1024), 0);
	eq("outside, right", scale_pos(700, 640, 1024), 1023);
	for (int p = 1; p < 480; p++) if (scale_pos(p, 480, 768) <= scale_pos(p - 1, 480, 768)) eq("order", p, 0);
	/* without a framebuffer: rectangles of the drawing on the screen */
	eq("edge, left", scale_edge(0, 1024, 640), 0); eq("edge, right", scale_edge(1024, 1024, 640), 640);
	eq("edge, middle", scale_edge(512, 1024, 640), 320); eq("edge, enlarged", scale_edge(720, 720, 1080), 1080);
	eq("edge, outside", scale_edge(-1024, 1024, 640), -640); eq("edge, far outside", scale_edge(2048, 1024, 640), 1280);
	for (int p = -1023; p < 2048; p++) if (scale_edge(p, 1024, 640) < scale_edge(p - 1, 1024, 640)) eq("edge, order", p, 0);
	puts(bad ? "failed" : "ok");
	return bad;
}
