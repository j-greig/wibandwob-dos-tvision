// The animated art windows by name. Each takes its bounds; art_view.h is how one is made.
#pragma once
#include <string>
class TRect;
class TWindow;

TWindow* createGenerativeVerseWindow(const TRect& bounds);          // a field of waves
TWindow* createGenerativeMyceliumWindow(const TRect& bounds);       // threads along a flow
TWindow* createGenerativeOrbitWindow(const TRect& bounds);          // ripples from three moving points
TWindow* createGenerativeTorusWindow(const TRect& bounds);          // the turning ring
TWindow* createGenerativeCubeWindow(const TRect& bounds);           // the turning cube
TWindow* createGenerativeMonsterCamWindow(const TRect& bounds);     // a face that follows the webcam worker
TWindow* createGenerativeMonsterVerseWindow(const TRect& bounds);   // the verse field in emoji
TWindow* createGenerativeMonsterPortalWindow(const TRect& bounds);  // tiled heads that come apart
TWindow* createHillWindow(const TRect& bounds);                     // a sentence climbed by taking words out
TWindow* createHouseWindow(const TRect& bounds);                    // a drawn house that opens onto the one beside it
const char* setHouse(TWindow* house, const std::string& stem);      // which house; an error or nullptr
const char* setHillText(TWindow* hill, const std::string& path);    // another text for it; an error or nullptr
TWindow* createAnimatedBlocksWindow(const TRect& bounds);           // zigzag colour bars
TWindow* createAnimatedGradientWindow(const TRect& bounds);         // one gradient, sliding
TWindow* createAnimatedAsciiWindow(const TRect& bounds);            // a page of text that drifts in layers
