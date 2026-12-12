# Examples

**You type:** "open a text editor titled Plan with the lines one and two, and a cube beside it"

Both models write the same program (288 KB in 97 ms, 1172 KB in 415 ms):

```
open $a text_editor title " Plan "
open $b cube
write $a " one / two "
layout $a $b
```

![the desk after the program ran](plan-m0.png "open a text editor titled Plan with the lines one and two...")

**You type:** "write monday to friday one per line in a text editor named week"

Both models write the same program (288 KB in 64 ms, 1172 KB in 348 ms):

```
open $a text_editor title " week "
write $a " monday / tuesday / wednesday / thursday / friday "
```

![the desk after the program ran](week-m0.png "write monday to friday one per line in a text editor name...")

**You type:** "open three gradient windows stacked in one column, none overlapping"

Both models write the same program (288 KB in 86 ms, 1172 KB in 394 ms):

```
open $a gradient
open $b gradient
open $c gradient
layout $a | $b | $c
```

![the desk after the program ran](column-m0.png "open three gradient windows stacked in one column, none o...")

**You type:** "make a 2 by 3 grid of six gradient windows, none overlapping"

Both models write the same program (288 KB in 125 ms, 1172 KB in 812 ms):

```
open $a gradient
open $b gradient
open $c gradient
open $d gradient
open $e gradient
open $f gradient
layout $a $b $c | $d $e $f
```

![the desk after the program ran](grid-m0.png "make a 2 by 3 grid of six gradient windows, none overlapping")

**You type:** "open text editor, type HELLO big FIGlet"

Both models write the same program (288 KB in 28 ms, 1172 KB in 92 ms):

```
open $a text_editor
figlet $a " HELLO " standard
```

![the desk after the program ran](hello-m0.png "open text editor, type HELLO big FIGlet")

`figlet` writes big letters made of characters.

**You type:** "open a life window and a text editor, write 'alive' in the editor, then make the life window active"

Both models write the same program (288 KB in 74 ms, 1172 KB in 236 ms):

```
open $a life
open $b text_editor
write $b " alive "
focus $a
```

![the desk after the program ran](alive-m0.png "open a life window and a text editor, write 'alive' in th...")

**You type:** "close every window except Keep and make it fill the screen"

Both models write the same program (288 KB in 42 ms, 1172 KB in 251 ms):

```
keep [ title " Keep " ]
fill [ title " Keep " ] full
```

![the desk after the program ran](keep-m0.png "close every window except Keep and make it fill the screen")

**You type:** "open Left with alpha and Right with beta"

nano (288 KB) (48 ms):

```
open $a text_editor title " Left "
write $a " alpha / beta "
```

nano-big (1172 KB) (371 ms):

```
open $a text_editor title " Left "
write $a " alpha / Right "
```

![the desk after nano (288 KB)'s program ran](leftright-m0.png "nano (288 KB)") ![the desk after nano-big (1172 KB)'s program ran](leftright-m1.png "nano-big (1172 KB)")
