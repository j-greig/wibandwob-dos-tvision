// One clock for the instruments that play in steps. A TR-808 that plays drives it with its own steps; with none, it keeps
// time by itself. An instrument that starts while another plays comes in on the next bar. Commands: band (docs/band.md).
#pragma once

#include <functional>
#include <string>
#include <vector>

namespace band {

const int kBar = 16;                                  // steps, sixteenth notes

class Player {
public:
    virtual ~Player();
    virtual void bandStep(int step, double atMs, double gapMs) = 0;      // 0 to 15 in the bar; atMs on sound::clockMs()
    virtual void bandTempo() {}
    virtual std::string bandName() const = 0;
    virtual std::string bandWho() const = 0;
};

// Plays from the next bar when something plays already, else from now (or atMs, when that is near).
void join(Player* p, double atMs = -1);
void leave(Player* p);
bool playing(const Player* p);        // sounding, not waiting for the bar
bool waiting(const Player* p);
bool running();                       // a player or a drum machine sounds
bool anyone();                        // or waits for the bar
std::vector<Player*> players();       // sounding and waiting
int tempo();
void setTempo(int bpm);               // the drum machines and the players all take it
int step();                           // the last step that began, -1 when nothing runs

// The drum machine's side. fired: its step began, straight sixteenths or not. ready: false when it may start at once;
// otherwise go is called with the time of the next bar.
void drumFired(const void* drums, int step, double atMs, double gapMs, int bpm, bool sixteenths);
void drumStopped(const void* drums);
void drumTempo(int bpm);
bool drumWaits(const void* drums, std::function<void(double)> go);
bool drumWaiting(const void* drums);
void drumGone(const void* drums);

// The band plays by itself (band_jam.cpp): Wib on the TR-808, Wob on the TB-303, Scramble on the MS-20. Whoever else puts a
// hand on a machine has it, and its player sits back until that hand has been still for eight bars.
void jamStep(int step);               // each sixteenth, from the clock
void jamPoll();                       // each time round the desk's loop: what was decided on the bar is done here
void touched(const std::string& machine);

bool expired(void* timer);            // a timer broadcast: true when it was the band's

}  // namespace band
