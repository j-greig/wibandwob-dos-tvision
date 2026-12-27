// A place: everything in a world and when it happens, written as lines (words.cpp), and its picture at any time (picture.cpp).
// frame(t) depends on nothing but the lines and t, so a film can be drawn in any order and on several machines.
#pragma once
#include <map>
#include <tuple>
#include <memory>
#include <string>
#include <vector>

#include "bend.h"
#include "camera.h"
#include "cards.h"
#include "grid.h"
#include "keys.h"
#include "light.h"
#include "paint.h"
#include "pieces.h"
#include "ray.h"
#include "stuff.h"

namespace land {

struct Seen {                                   // somebody in the picture
    std::string name, saying;
    float x, y;                                 // the middle of the face, in cells
    int face;                                   // how wide the face is, in cells
    float hidden;                               // how much of the face something stands in front of, 0 to 1
    bool out;                                   // the face is not in the picture
    bool thing;                                 // a tree or a castle, not somebody
};
struct Frame { int w {0}, h {0}; std::vector<Cell> cells; std::vector<Seen> seen; std::vector<uint16_t> owners; };

struct Moan { int line; std::string what; };    // line 0: about no line in particular

struct Heard { double at {0}, over {0}, loud {.6}; std::string what, tone, who; };       // a note (what: C-3, tone: bell) or, with who, spoken words

struct Look { double live {0}; int looks {0}; double since {0}; bool held {false}; int view {-1}; };      // somebody is here: view: the line said where they stand; their own clock, how often they have looked at who is shy, since when, and whether the story waits

class Place {
public:
    Place();
    std::string line(const std::string& text);          // one line of the language; "" or what is wrong with it
    void load(const std::string& text);                 // every line; what is wrong goes to moans
    // held: this shot in place of the film's camera. display: this mode in place of the file's.
    Frame frame(double t, int w = 80, int h = 50, const Shot* held = nullptr, const std::string& display = "", const Look* here = nullptr);
    bool shy(const std::string& name, double t) const;   // the story goes on only while nobody sees them
    std::vector<Heard> heard(double from, double to) const;             // what begins to sound between these seconds
    Heard answered(int looks) const;                    // what is said at this look; no who when nobody answers
    struct Say { double at, over; std::string who, words; bool sung; int line; };
    struct View { Say say; float around, up, within; };
    int standing(float around, float up) const;         // the view= somebody looks from, by the bearing and height of their camera; -1 is none
    int lineAt(int view, int visit) const;              // which line is said there on the first visit, the second, and round again
    int viewsToFind() const;
    const View& view(int i) const { return views[i]; }
    double meets(double from, double to) const;         // when, between these seconds, the story waits until somebody is seen; below 0 is never
    bool met(double at, const Frame& f) const;
    double takes(double t) const;                       // the last second up to t at which the camera is taken back from the hand; below 0 is never
    bool anyShy() const { return !shies.empty(); }
    bool onTheSpot() const { return spot; }              // the camera by hand turns its head and does not go round
    std::vector<Moan> check(int w = 80, int h = 50);    // look through the whole film for what a viewer would miss
    double length() const;
    const std::vector<std::string>& written() const { return given; }
    Eye camera(double t, int w, int h) const;            // where the film's own camera is
    std::string shows(double t) const;                  // the mode at this time
    std::string lines() const;                          // who says what and when: start, seconds, who, say or sing, words
    static std::string language();                      // the page of words, made from the same table that reads them
    static const std::vector<std::string>& verbs();
    std::vector<Moan> moans;

private:
    friend struct Words;
    struct Change { double at; size_t index; uint8_t stuff; uint16_t owner; };
    struct Fall { double at, over; Grid piece; V to; float from; int who; };                // a piece on its way down
    struct Raft { std::string name; Grid piece; Keys<V> at; float bob; int who; double afloat {1e9}; float deck(float dx, float dz) const; };
    struct Step { double at, over; V to; int kind; std::string on; bool even {false}; V by; };       // kind: 0 walk there, 1 be there, 2 ride; even: nearer to `by`, or further, by an equal share each second
    struct Gaze { double at; V to; std::string who; int kind; };                            // kind: 0 at a place, 1 at somebody, 2 at whoever watches
    struct Being {
        std::string name; const Card* card; int line; double from {0}, gone {1e9};
        std::vector<Step> steps;
        std::vector<std::pair<double, bool>> sits;
        std::vector<Gaze> gazes;                                                            // none: the face is always turned to us
        float lift {0};
        Keys<V> dye {V {-1, 0, 0}};                                                         // their own colour, in place of the drawing's
        double afloat {1e9};                                                                // from then on it goes up and down with the sea
        bool thing {false};                                                                 // stands where it was put
        float fall {0}, over {0}, pop {0};                                                           // it comes down from so high, or is drawn from the ground up
    };
    struct Fire { double from, to; V at; V colour; float reach; std::string on; int line; };
    struct Sign { V at; std::vector<uint32_t> words; int line; };
    struct Tread { V at, along, colour; float wide, deep; std::vector<uint32_t> word; double from, to; std::string by; };      // one word of a road, across it
    struct Span { V a, b; float tall; V colour; std::vector<uint8_t> rows[5]; std::vector<uint32_t> whose; double from, to; std::string by; };     // a word as big as a bridge
    struct Weather { char kind; double from, to; float many; };
    struct Flock { V at; int many; float wide; int line; };
    struct Unseen { std::string who; double at, over; int line; double first {0}, last {0}; };
    struct Round { std::vector<V> colours; float speed; double from, to; };                 // colours that change places
    struct Bow { double from, to; float over, wide; int line; };                            // a rainbow
    struct Eyes { V at; int line; };
    struct Thread { std::vector<uint32_t> words; std::vector<V> through; V colour; float apart; double at, over; float tall {0}; bool fly {false}; };     // words in one line through the world

    std::vector<std::string> given;
    Stuffs stuffs;
    Pieces pieces;
    Cards cards;
    Grid base;                                  // the ground before anything happens
    std::vector<int16_t> floor;                 // where one stands, for each column of the grid
    std::vector<Change> changes;
    bool sorted {true};
    std::vector<Fall> falls;
    std::vector<Raft> rafts;
    std::vector<Being> beings;
    std::vector<Say> says;
    std::vector<Fire> fires;
    std::vector<Sign> signs;
    std::vector<Tread> treads;
    std::vector<Span> spans;
    std::vector<Weather> weathers;
    std::vector<Flock> flocks;
    std::vector<Bow> bows;
    std::vector<Eyes> eyes;
    std::vector<Thread> threads;
    std::vector<std::pair<double, bool>> drawn; // true: in lines on black, false: in faces of colour
    std::vector<Unseen> unseens, shies, meetings;
    std::vector<Say> answers;                   // what they say when they are looked at, one after the other
    std::vector<View> views;                    // places to stand, and what is said there
    bool spot {false};
    std::vector<Heard> notes;
    std::vector<Round> rounds;
    std::map<std::string, V> voices;            // somebody who is only heard
    std::vector<Shot> shots;
    Air air;
    Keys<float> hour {16.f}, sea {-1000.f}, waves {0.f}, fog {1e5f}, reach {1e5f};
    V seaColour {.13f, .33f, .60f};
    int plain {0}, plainStuff {0};              // ground without an end, this high; 0 is none
    float mirage {0};                           // how many degrees of it, under the horizon, show the sky
    struct Fold { char side; float where, y; Keys<float> turn; };                           // the ground beyond this line can be turned up
    std::vector<Fold> folds;
    Keys<float> curve {0.f};                    // 1 / the radius of the ball the ground is rolled into
    float ballY {-1};
    float arriveX {0}, arriveZ {0};
    int seed {1}, captions {1};
    double told {0};
    std::vector<std::pair<double, std::string>> displays;
    std::map<std::string, std::unique_ptr<Painter>> painters;
    const Painter& painterOf(const std::string& name);

    Grid now;                                   // the ground at `nowAt`
    double nowAt {-1};
    size_t done {0};
    void groundAt(double t);

    int number() const { return (int) given.size(); }
    size_t column(int x, int z) const { return (size_t) (z + base.D / 2) * base.W + (x + base.W / 2); }
    int floorAt(float x, float z) const;
    void put(int x, int y, int z, int stuff, double at = 0);        // a block, now or later; 0 takes it away
    void lay(int x, int z, int height) { if (base.inside(x, 0, z)) floor[column(x, z)] = (int16_t) height; }
    const Being* who(const std::string& name) const;
    V raftAt(const Raft& r, double t) const;
    float surface(float x, float z, double t) const;                  // how high the sea stands there
    V stand(const Being& b, double t, bool& walking, bool& sitting) const;
    bool turned(const Being& b, V feet, V from, double t) const;      // whether somebody standing at `from` sees their back
    V faceOf(const std::string& name, double t) const;
    static bool covers(const Say& s, const Seen& on, bool top, int w, int h);       // the words would lie on this face
    bool high(const Say& s, int w, int h);      // `captions clear`: at the top, since a face is at the foot
    std::map<std::tuple<double, std::string, int, int>, bool> ups;
    const Say* saying(const std::string& name, double t) const;
    std::vector<std::pair<V, uint32_t>> letters(const Thread& s, double t) const;
    Solid solidAt(double t) const;
    Bend bendAt(double t) const;
    Eye eyeAt(double t, int w, int h, const Shot* held, const Bend& bend) const;
};

const std::vector<std::pair<std::string, std::string>>& worlds();     // worlds/*.land: name, text
std::string near(const std::string& word, const std::vector<std::string>& known);   // ", did you mean ...?" or ""

}  // namespace land
