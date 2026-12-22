#ifndef SWARM_AUDIO_H
#define SWARM_AUDIO_H
#include <stdbool.h>
typedef enum { SND_POP, SND_BOOM, SND_DASH, SND_HURT, SND_PICKUP, SND_FAIL, SND_CLEAR, SND_MILESTONE, SND_START, SND_TARGET, SND_TITLE, SND_TICK, SND_DROP, SND_KICK, SND_HAT, SND_BASS, SND_ARP, SND_CLAP, SND_COUNT } Snd;
void audio_init(void);                          // builds the samples; opens no device
void audio_open(void);                          // starts playing through raylib
void audio_play(Snd s, float gain, float rate, float pan, float delay);
void audio_kills(int count, float percent, float pan);
// scene: 0 title, 1 herding, 2 chain, 3 result. tension and slow are 0..1.
void audio_state(int scene, float tension, float charge, float slow);
void audio_hush(float seconds);                 // near silence, for the hold before the burst
void audio_mute(bool on);
void audio_levels(bool music, bool sound);      // music: drums, bass, arpeggio and drone; sound: everything else
void audio_render(float *stereo, unsigned frames);
#endif
