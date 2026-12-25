// Desk undo: the windows go back where they were one step ago. docs/came-back-undo-layout.md.
#ifndef DESK_UNDO_H
#define DESK_UNDO_H

namespace deskundo {

// Files what changed since the last look as one step. Called on every tick; a feature that moves
// windows itself calls it before and after, so its moves are a step of their own.
void capture();

}  // namespace deskundo

#endif
