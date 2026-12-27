# Windows that travel, roll up, and a pointer that moves them

| command | what |
|---|---|
| `glide id=w3 x=40 y=10 ms=600` | a window travels there; `w= h=` change its size on the way, `by_x= by_y=` move it by so much; `id=w1,w2` or `all` |
| `glide line=cascade ms=600 stagger=40` | any command that moves windows, done smoothly: `tile`, `desk_undo`, `"move_window id=w1 x=2 y=3"` |
| `roll id=w3` | up to its title bar, and again for down; `on=1` or `0` says which; `id=all`. The wheel on a title bar does it too |
| `pointer x=10 y=5` | a pointer appears there |
| `pointer to=w3 at=close ms=500 do=click` | it travels to `middle`, `title`, `close`, `zoom` or `corner`, and clicks |
| `pointer to=w3 at=title do=down`, then `pointer by_x=20 do=up` | it takes the window by the title, carries it and lets go |
| `pointer name=wob text=.. fg=11` | a second one with a look of its own; `show=0` puts one away |
| `glide_state` | what is on its way, with places between cells; what is rolled up; the pointers |
| `move_window id= x= y= [w= h=]`, `resize_window id= [w=] [h=]` | at once; the size has the same words as in `glide` (`width=` and `height=` work too), and one of the two alone is enough |

- `ease=both|linear|in|out|over|drop`. `over` goes past and comes back, `drop` bounces. `arc=5` lifts the path by five rows.
- `delay=` waits first. `stagger=` lets the windows leave one after another, the back one first.
- A new glide for a window takes over from the old one, from where it is.
- What is inside a window keeps its size while it rolls, so a text is not wrapped again.
- `move_window`, `resize_window` and `move_many` end the glide of the window they name: it stays where they put it.
- `desk_undo` takes a glide back as one step.
- Menu: Tools > Desk things. All of it follows the desk's clock (`docs/desk-clock.md`).

Test: `tests/resident/test_desk_glide.py` (about 3 s).
