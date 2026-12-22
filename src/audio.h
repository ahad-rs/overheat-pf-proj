#ifndef AUDIO_H
#define AUDIO_H
#include <stdbool.h>

// order has to match soundPaths[] in audio.c
typedef enum {
  SFX_JUMP,
  SFX_WALL,
  SFX_BURST,
  SFX_CRYSTAL,
  SFX_DEATH,
  SFX_SELECT,
  SFX_CONFIRM,
  SFX_PAUSE,
  SFX_FINISH, // also ducks the music
  SFX_COUNT
} SoundId;

// does nothing if sound is off or the file didn't load
void SoundPlay(SoundId id);
void SoundLoadAll(void);
void SoundUnloadAll(void);
// call every frame, menus and transitions included, the stream needs feeding.
// finishVisible = results screen is up (starts the post-finish hold)
void MusicUpdate(float dt, bool menuMusic, bool paused, bool finishing,
                 bool finishVisible);
extern bool soundEnabled, musicEnabled;
void SoundToggle(void);
// mutes the stream, it keeps playing silently
void MusicToggle(void);
#endif
