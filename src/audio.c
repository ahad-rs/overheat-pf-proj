// sound effects + music with ducking
#include "audio.h"
#include "raylib.h"
#include <math.h>

#define PAUSE_VOLUME 0.2f
#define FINISH_VOLUME 0.1f
// how long music stays ducked once the results screen shows up
#define FINISH_HOLD 2.0f
#define VOLUME_RISE_SECONDS 1.5f

// zero-initialised, so frameCount == 0 means the file never loaded
static Sound sounds[SFX_COUNT];
// same order as the SoundId enum
static const char *soundPaths[SFX_COUNT] = {
    "audio/jump.wav",        "audio/walljump.wav", "audio/burst.wav",
    "audio/crystal.wav",     "audio/death.wav",    "audio/menuselect.wav",
    "audio/menuconfirm.wav", "audio/pause.wav",    "audio/finish.mp3"};
// 0 is the menu loop, 1-3 play in order during a level
static const char *musicPaths[] = {"audio/musicmenu.mp3", "audio/game.mp3",
                                   "audio/game2.mp3", "audio/game3.mp3"};
static Music tracks[4]; // keep in sync with musicPaths
static int current = -1;
static float volume = 1.0f, finishTime;
static bool wasFinishing;
bool soundEnabled = true, musicEnabled = true;

void SoundToggle(void) {
  soundEnabled = !soundEnabled;
  if (!soundEnabled)
    for (int i = 0; i < SFX_COUNT; i++)
      if (sounds[i].frameCount)
        StopSound(sounds[i]);
}

void MusicToggle(void) {
  musicEnabled = !musicEnabled;
  if (current >= 0)
    SetMusicVolume(tracks[current], musicEnabled ? volume : 0);
}

void SoundPlay(SoundId id) {
  if (soundEnabled && sounds[id].frameCount)
    PlaySound(sounds[id]);
}

// next loaded game track after `after`, wrapping. -1 if none loaded
static int NextGameTrack(int after) {
  for (int i = 1; i <= 3; i++) {
    int index = 1 + (after + i - 1) % 3;
    if (tracks[index].stream.buffer)
      return index;
  }
  return -1;
}

static void SwitchTrack(int index) {
  if (current == index)
    return;
  if (current >= 0)
    StopMusicStream(tracks[current]);
  current = index;
  if (current >= 0) {
    SetMusicVolume(tracks[current], musicEnabled ? volume : 0);
    PlayMusicStream(tracks[current]);
  }
}

void MusicUpdate(float dt, bool menuMusic, bool paused, bool finishing,
                 bool finishVisible) {
  // duck instantly on finish so the jingle is audible
  if (finishing && !wasFinishing) {
    finishTime = 0;
    volume = FINISH_VOLUME;
  }
  // hold timer waits for the results screen, not the wipe before it
  if (finishing && finishVisible)
    finishTime += dt;
  wasFinishing = finishing;

  float target = paused ? PAUSE_VOLUME : 1.0f;
  if (!menuMusic && ((soundEnabled && sounds[SFX_FINISH].frameCount &&
                      IsSoundPlaying(sounds[SFX_FINISH])) ||
                     (finishing && finishTime < FINISH_HOLD)))
    target = FINISH_VOLUME;
  if (menuMusic)
    target = 1.0f;

  // duck fast, swell back slowly
  float step =
      dt *
      (target < volume ? 4.0f : (1.0f - FINISH_VOLUME) / VOLUME_RISE_SECONDS);
  if (volume < target)
    volume = fminf(target, volume + step);
  else
    volume = fmaxf(target, volume - step);

  // coming from the menu always starts on the first game track
  if (menuMusic)
    SwitchTrack(tracks[0].stream.buffer ? 0 : -1);
  else if (current <= 0)
    SwitchTrack(NextGameTrack(0));
  if (current < 0)
    return;
  SetMusicVolume(tracks[current], musicEnabled ? volume : 0);
  UpdateMusicStream(tracks[current]); // stutters if skipped for a frame
  if (current > 0 && !IsMusicStreamPlaying(tracks[current])) {
    int next = NextGameTrack(current);
    if (next == current) { // only one game track, just loop it
      StopMusicStream(tracks[current]);
      PlayMusicStream(tracks[current]);
    } else
      SwitchTrack(next);
  }
}

void SoundLoadAll(void) {
  InitAudioDevice();
  // missing files are skipped quietly, the game runs without them
  for (int i = 0; i < SFX_COUNT; i++)
    if (FileExists(soundPaths[i]))
      sounds[i] = LoadSound(soundPaths[i]);
  for (int i = 0; i < 4; i++) {
    if (FileExists(musicPaths[i])) {
      tracks[i] = LoadMusicStream(musicPaths[i]);
      tracks[i].looping = (i == 0);
    }
  }
}

void SoundUnloadAll(void) {
  if (current >= 0)
    StopMusicStream(tracks[current]);
  for (int i = 0; i < 4; i++)
    if (tracks[i].stream.buffer)
      UnloadMusicStream(tracks[i]);
  for (int i = 0; i < SFX_COUNT; i++)
    if (sounds[i].frameCount)
      UnloadSound(sounds[i]);
  CloseAudioDevice(); // last
}
