// A tune: a tracker song (tracks/<name>.trk) played once with no window, by a being of the desk.
// Its rows go to the speakers and the ears at their own time on the one clock, as a tracker's
// do, so `hear` gives its notes with who= the being. FM and speaker channels only. A tune is an
// ornament: a missing or broken file, or sound switched off, is silence and never an error.
#pragma once

#include <string>

namespace sound {

// Starts tracks/<name>.trk at the given loudness (0-1); false when there is no such song or a
// tune is already playing.
bool playTune(const std::string& name, const std::string& who, double loudness);
bool tunePlaying();
// Plays the rows that have come due; call from the idle loop.
void tuneTick();

}  // namespace sound
