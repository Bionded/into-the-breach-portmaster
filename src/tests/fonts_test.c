/* Checks which part of a font file is read at first: gcc -Wall -Wextra -DFONTS_TEST -o /tmp/fonts_test port/src/tests/fonts_test.c && /tmp/fonts_test */
#include "../fonts.c"

static void put(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static int bad;
static void check(const char *what, int got, int want)
{
	if (got != want) bad = 1;
	printf("%s: %d, expected %d%s\n", what, got, want, got == want ? "" : "  WRONG");
}
int main(void)
{
	/* two pages at 200 (100 bytes) and 300 (200 bytes), the table at 24 */
	uint8_t f[500] = "FONT\2";
	int w = 0, h = 0;
	put(f + 16, 24); put(f + 20, 2);
	put(f + 24, 200); put(f + 28, 100); put(f + 36, 300); put(f + 40, 200);
	check("a good file", font_front(f, 500, 500), 200);
	check("only the tables at hand", font_front(f, 48, 500), 200);
	check("the table is cut off", font_front(f, 47, 500), 0);
	check("a page after the end", font_front(f, 499, 499), 0);
	check("shorter than a head", font_front(f, 10, 10), 0);
	put(f + 24, 30); check("a page inside the table", font_front(f, 500, 500), 0); put(f + 24, 200);
	put(f + 28, 31); check("a page shorter than its head", font_front(f, 500, 500), 0); put(f + 28, 100);
	put(f + 40, 0xffffffff); check("a page of 4 GB", font_front(f, 500, 500), 0); put(f + 40, 200);
	put(f + 16, 0xfffffff0); check("a table far away", font_front(f, 500, 500), 0); put(f + 16, 24);
	put(f + 20, 0); check("no pages", font_front(f, 500, 500), 0); put(f + 20, 2);
	f[4] = 1; check("version 1", font_front(f, 500, 500), 0);
	memcpy(f + 200, "TEX\n\2\x40\0\2\2\0\1\0", 12);
	check("a page", page_size(f + 200, 100, &w, &h), 1); check("its width", w, 512); check("its height", h, 256);
	f[205] = 0x86; check("a page with colours", page_size(f + 200, 100, &w, &h), 0);
	check("a PNG page", page_size((const uint8_t *)"\x89PNG\r\n\x1a\n000000000000000000000000", 100, &w, &h), 0);
	uint8_t white[8] = { 255, 0, 255, 7, 255, 255, 255, 128 }, grey[4] = { 255, 1, 254, 2 };
	check("white pixels", alpha_only(white, 4), 1); check("only alpha is left", memcmp(white, "\0\7\377\200", 4), 0);
	check("a grey pixel", alpha_only(grey, 2), 0); check("nothing is changed", memcmp(grey, "\377\1\376\2", 4), 0);
	struct page a = { .used = 5000 }, b = { .used = 2000 }, c = { .used = 0xfffffff0 }, *all[] = { &a, &b, &c }; /* c: before the clock's end */
	check("the page not drawn for longest", oldest_page(all, 3, 6000, 3000), 2); check("without that one", oldest_page(all, 2, 6000, 3000), 1);
	check("all were drawn just now", oldest_page(all, 2, 5000, 3001), -1); check("exactly long enough ago", oldest_page(all, 2, 5000, 3000), 1);
	check("no pages", oldest_page(all, 0, 6000, 3000), -1);
	return bad;
}
