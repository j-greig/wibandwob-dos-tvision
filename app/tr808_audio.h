// The drums' on/off switch, and a player of WAV files for a desk with no sound stream: afplay, spawned and reaped by
// one worker thread, so the UI thread only pushes onto a queue. It reaps only the pids it started (the app has other
// children: terminal windows).
#pragma once

#include <string>

namespace tr808 {

// Local audio on/off. Default on; WWDOS_TR808_AUDIO=0 starts it off.
bool audioEnabled();
void setAudioEnabled(bool on);

// True when afplay exists.
bool playerAvailable();

// Queue any WAV file (a rendered drum or phrase). Ignores the drums' switch; the caller looks at its own.
void playFile(const std::string& path, double volume);

}  // namespace tr808
