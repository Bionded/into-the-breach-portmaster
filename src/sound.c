/*
 * Sound through SDL2. SDL may give another format than asked for. It would convert that silently, and nobody would know
 * what the firmware really plays. So it is asked for the real one, which goes to the log, and converted here in the same way.
 *
 * FMOD mixes in a thread of its own, into a store of only 2048 frames. Asked for more than is there it gives silence, and a
 * request wakes the mixer only once. macOS asks for 512 frames at a time; so do we, and let the mixer catch up in between.
 */
#include <time.h>
#include "log.h"
#include "sound.h"

/* SDL's drivers hold two buffers. After more than that without a callback there is a gap in the sound. */
int late_call(struct late *l, double now, double buffer)
{
	l->calls++;
	if (!l->told) l->told = now;
	if (l->last) {
		double gap = now - l->last;
		if (gap > l->worst) l->worst = gap;
		if (gap > 2.5 * buffer) l->late++;
	}
	l->last = now;
	if (now - l->told < 60000 || (l->lines && l->told_late == l->late)) return 0;
	l->told = now;
	l->told_late = l->late;
	l->lines++;
	return 1;
}

int source_take(const struct source *from, void *out, int bytes, int frame_bytes, double patience, void (*nap)(void))
{
	int piece = PIECE * frame_bytes, behind = 0, naps = (int)(patience / 0.2);
	for (char *p = out; bytes > 0; p += piece, bytes -= piece) {
		while (!from->ready(from->ref) && naps > 0) { nap(); naps--; }
		if (!from->ready(from->ref)) behind++;
		from->fill(from->ref, p, bytes < piece ? bytes : piece);
	}
	return behind;
}

#ifndef SOUND_TEST
#include <SDL2/SDL.h>
#include "settings.h"

struct sound {
	SDL_AudioDeviceID dev;
	SDL_AudioSpec have;
	struct source from;
	int frame_bytes; /* of the source */
	unsigned behind;
	SDL_AudioStream *stream; /* only if the device wants something else */
	void *chunk;
	int chunk_bytes;
	struct late late;
};

static double buffer_ms(const struct sound *s) { return 1000.0 * s->have.samples / s->have.freq; }
static void nap(void)
{
	struct timespec t = { 0, 200000 };
	nanosleep(&t, NULL);
}

static void tell(const struct sound *s)
{
	if (log_on()) dprintf(2, "itb_shim: sound: %u of %u callbacks came late, longest gap %.0f ms, one buffer is %.0f ms; mixer behind %u times\n",
	                      s->late.late, s->late.calls, s->late.worst, buffer_ms(s), s->behind);
}

static void SDLCALL callback(void *ref, Uint8 *out, int bytes)
{
	struct sound *s = ref;
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	if (late_call(&s->late, (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6, buffer_ms(s))) tell(s);
	double patience = buffer_ms(s) / 2; /* SDL has one more buffer playing meanwhile */
	if (!s->stream) { s->behind += (unsigned)source_take(&s->from, out, bytes, s->frame_bytes, patience, nap); return; }
	while (SDL_AudioStreamAvailable(s->stream) < bytes) {
		s->behind += (unsigned)source_take(&s->from, s->chunk, s->chunk_bytes, s->frame_bytes, patience, nap);
		if (SDL_AudioStreamPut(s->stream, s->chunk, s->chunk_bytes)) break;
	}
	int n = SDL_AudioStreamGet(s->stream, out, bytes);
	if (n < 0) n = 0;
	if (n < bytes) SDL_memset(out + n, s->have.silence, (size_t)(bytes - n));
}

static void describe(const char *what, const SDL_AudioSpec *a)
{
	LOG("sound %s: %d Hz, %d channels, %s%d, %d samples\n", what, a->freq, a->channels,
	    SDL_AUDIO_ISFLOAT(a->format) ? "float" : SDL_AUDIO_ISSIGNED(a->format) ? "signed" : "unsigned", SDL_AUDIO_BITSIZE(a->format), a->samples);
}

struct sound *sound_open(int rate, int channels, int bits, struct source from)
{
	SDL_AudioSpec want = { 0 };
	struct sound *s = calloc(1, sizeof *s);
	if (!s) return NULL;
	s->from = from;
	want.freq = rate;
	want.format = bits == 16 ? AUDIO_S16SYS : AUDIO_F32SYS;
	want.channels = (Uint8)channels;
	want.samples = (Uint16)settings.audio_buffer;
	want.callback = callback;
	want.userdata = s;
	s->frame_bytes = channels * SDL_AUDIO_BITSIZE(want.format) / 8;
	const char *driver = SDL_GetCurrentAudioDriver();
	LOG("sound driver %s, audio_buffer=%d\n", driver ? driver : "none", settings.audio_buffer);
	describe("asked for", &want);
	s->dev = SDL_OpenAudioDevice(NULL, 0, &want, &s->have, SDL_AUDIO_ALLOW_ANY_CHANGE);
	if (!s->dev) { free(s); return NULL; }
	describe("received", &s->have);
	if (s->have.freq != want.freq || s->have.format != want.format || s->have.channels != want.channels || s->have.samples != want.samples) {
		/* 320 frames of 48000 Hz are a whole number in 44100, 32000 and 22050 too. SDL drops the fraction of each chunk: a click */
		s->chunk_bytes = want.samples / 320 * 320 * s->frame_bytes;
		s->chunk = malloc((size_t)s->chunk_bytes);
		s->stream = SDL_NewAudioStream(want.format, want.channels, want.freq, s->have.format, s->have.channels, s->have.freq);
		if (!s->chunk || !s->stream) { sound_close(s); return NULL; }
	}
	return s;
}

void sound_pause(struct sound *s, int pause)
{
	if (!s) return;
	SDL_LockAudioDevice(s->dev);
	s->late.last = 0; /* the time without sound is no gap */
	SDL_UnlockAudioDevice(s->dev);
	SDL_PauseAudioDevice(s->dev, pause);
}

void sound_close(struct sound *s)
{
	if (!s) return;
	SDL_CloseAudioDevice(s->dev);
	if (s->late.calls) tell(s);
	if (s->stream) SDL_FreeAudioStream(s->stream);
	free(s->chunk);
	free(s);
}
#endif
