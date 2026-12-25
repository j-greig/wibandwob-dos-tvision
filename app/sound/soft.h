// Quiet sounds with no instrument window: Niff's hum and what is behind a door (docs/garden-and-door.md).
// A SoftVoice belongs to one window. Its notes wait for their time, go to the speakers and the ears, and
// stop() lets go of whatever still sounds, so a closed window is silent at once. `hear` names the sound in
// patch= and whoever makes it in who=.
#pragma once

#include <string>
#include <vector>

#include "synth.h"

namespace sound {

double chance();                                      // [0,1)
// air, drone, hum, drop or croak, else one of the synth's own patches; false when there is none of that name.
bool softPatch(const std::string& name, Patch& out);

class SoftVoice {
public:
    void begin(const std::string& windowId) { stop(); window = windowId; }
    void at(double ms, const Note& n, const std::string& who, const std::string& what);
    void tick(double now);
    void stop();
    std::string window;                               // the ears' window id

private:
    struct Waiting { double ms; Note note; std::string who, what; };
    struct Ringing { uint64_t id; int midi; double endMs; };
    std::vector<Waiting> waiting;
    std::vector<Ringing> ringing;
};

}  // namespace sound
