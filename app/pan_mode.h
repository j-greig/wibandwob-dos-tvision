// Pan mode (docs/pan-mode.md): the desktop is a viewport onto an unbounded world of cells.
// panBy(dx,dy) moves the camera: every desktop window moves by (-dx,-dy) and the offset adds up.
// World position of a window = screen origin + offset. Zoomed windows and modal dialogs stay put.
#pragma once

struct TEvent;
class TPoint;

namespace pan {

TPoint offset();                // the camera's place in the world
void setOffset(int x, int y);   // without moving a window: a workspace is opened at its own camera
void forgetBounds();            // the windows on the desk are new ones: afterEvent has nothing of theirs to put back
void panBy(int dx, int dy);
void panTo(int x, int y);

// TWwdosApp::getEvent calls these before and after the base getEvent, and handleInput at its end.
void beforeEvent();
void afterEvent();
void handleInput(TEvent& e);

}  // namespace pan
