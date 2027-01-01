/* The sound device, see sound.c. */
#ifndef ITB_SOUND_H
#define ITB_SOUND_H
/* Counts the callbacks that come too late. Times in ms. */
struct late { double last, told, worst; unsigned calls, late, told_late, lines; };
/* A callback at the time now. Returns 1 if it is time for a line in the log: after the first minute, then only if more
 * came late, and at most once a minute. */
int late_call(struct late *l, double now, double buffer);

/* Where the sound comes from. fill writes that many bytes; ready: has the mixer caught up after the last fill? */
struct source { void (*fill)(void *ref, void *out, int bytes); int (*ready)(void *ref); void *ref; };
enum { PIECE = 512 }; /* frames, FMOD's own unit */
/* Fills out in pieces, each when the mixer is ready, but waits no longer than patience (ms) in all: then it goes on without.
 * nap waits about 0.2 ms, in the test it is the clock. Returns how many pieces were taken from a mixer that was not ready. */
int source_take(const struct source *from, void *out, int bytes, int frame_bytes, double patience, void (*nap)(void));

struct sound;
/* Opens the output, paused, with "audio_buffer" from the settings. bits: 16, else 32 bit float. NULL: SDL_GetError says why. */
struct sound *sound_open(int rate, int channels, int bits, struct source from);
void sound_pause(struct sound *s, int pause);
void sound_close(struct sound *s);
#endif
