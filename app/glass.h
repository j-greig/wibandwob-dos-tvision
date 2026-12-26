// Windows made of glass: what is behind one shows through it, changed on the way (docs/glass.md).
#pragma once

namespace glass {

// Looks through every pane again, from the back to the front, and draws those that show something else than before.
// Called before each flush and before anything reads the whole screen. Costs nothing when no pane is open.
void look();
bool looking();     // true inside look(): windows in front are put aside for a moment and have not moved

}  // namespace glass
