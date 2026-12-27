// Desk undo: the windows go back where they were one step ago. docs/came-back-undo-layout.md.
#ifndef DESK_UNDO_H
#define DESK_UNDO_H

namespace deskundo {

// Files what changed since the last look as one step. Called on every tick; a feature that moves
// windows itself calls it before and after, so its moves are a step of their own.
void capture();

// Windows are on their way (a glide, a carry by the pointer): what they pass is not filed until they are there, and
// then as one step by whoever sent them off. Call capture() before anything has moved.
void setOff();
void arrived();

}  // namespace deskundo

#endif
