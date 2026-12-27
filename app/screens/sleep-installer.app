app sleep-installer
about SLEEP 1.0 Setup. It takes ages. It has questions. Do not force it.
size 90
colours bright white on blue
let p = 0
let ask = 0
let next = 1
let sx = 0
let sheep = 0
let back = 0
let done = 0
let wake = 0
let note = "Press nothing. Setup prefers it."
list files = "EYELIDS.SYS", "YAWN.EXE", "DUVET.DLL", "MELATONIN.DAT", "SNORE.DRV", "PILLOW_COLD.OVL", "DREAM_TEETH.BAK", "WORRY.TSR (cannot remove)", "SOCKS.OFF", "HYPNIC_JERK.BAT"
colour black on cyan
head  SLEEP 1.0 SETUP   (C) 1991 Nodland Systems      sheep counted: {sheep}
colour bright white on black
art
        .             *            .                     *                  ▄▄███
   *            .                        .        *                 .     ▄███▀
                          .                                  .            ███▌      .
        .                                      *                          ▀███▄
end
art
 
 
end
colour bright green on green
dye "╫─" bright yellow
art
                                       ╫──╫──╫──╫
                                       ╫──╫──╫──╫
▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▀▀▀▀▀▀▀▀▀▀▀▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄▄
end
colour bright white
at {sx + 2} {if(abs(sx - 36) < 5, 2, if(abs(sx - 36) < 10, 3, 5))}
art
  ██████
████████████
████████  ██
 █    █
end
colour black on grey
row 26 *
box Components
colour black on grey
text [{if(next > 1, "√", " ")}] Pillow
text [{if(next > 2, "√", " ")}] Archive
text [{if(next > 3, "√", " ")}] Left Arm
text [{if(next > 4, "√", " ")}] One More
text [{if(next > 5, "√", " ")}] Check
text [{if(done, "√", " ")}] Unconsciousness
end
colour bright white on blue
if ask == 0 and done == 0
box Copying
text {if(back == 1 and p < 80, "Going back to fetch something you forgot...", "Copying " + item(files, floor(p / 7) % 10 + 1) + " to C:\HEAD")}
gap
colour bright yellow on dark grey
meter p of 100
colour bright white on blue
centre {floor(p)}%   ·   about {if(p < 40, "4 minutes", if(p < 70, "8 hours", if(p < 95, "3 more sheep", "any moment, forever")))} remaining
gap
text {note}
end
end
if ask == 1
colour black on bright yellow
box SETUP NEEDS YOU: PILLOW
colour black on bright yellow
text Which side of the pillow should be the cold side?
gap
colour bright white on red
button The other one : do a11
button Both : do a12
button This one, again : do a13
colour black on bright yellow
end
end
colour bright white on blue
do a11 : ask = 0; note = "Installing the other one. It is now this one."; next = 2
do a12 : ask = 0; note = "Thermodynamics has been notified."; next = 2
do a13 : ask = 0; note = "It was never cold. You imagined it."; next = 2
do q1 : ask = 1; ring
if ask == 2
colour black on bright yellow
box SETUP NEEDS YOU: ARCHIVE
colour black on bright yellow
text Would you like to review something you said in 2011?
gap
colour bright white on red
button Yes : do a21
button Yes, in detail : do a22
button Yes, with faces : do a23
colour black on bright yellow
end
end
colour bright white on blue
do a21 : ask = 0; note = "Playing it now. And again."; next = 3
do a22 : ask = 0; note = "Loading 14 alternative replies you could have made."; next = 3
do a23 : ask = 0; note = "Restoring everyone's expressions from backup."; next = 3
do q2 : ask = 2; ring
if ask == 3
colour black on bright yellow
box SETUP NEEDS YOU: LEFT ARM
colour black on bright yellow
text Where shall we put your left arm?
gap
colour bright white on red
button Under you : do a31
button Over you : do a32
button In the drawer : do a33
colour black on bright yellow
end
end
colour bright white on blue
do a31 : ask = 0; note = "It will be dead by 03:00."; next = 4
do a32 : ask = 0; note = "It will wander off by 03:00."; next = 4
do a33 : ask = 0; note = "Sensible. Label it."; next = 4
do q3 : ask = 3; ring
if ask == 4
colour black on bright yellow
box SETUP NEEDS YOU: ONE MORE
colour black on bright yellow
text Install one more episode first?
gap
colour bright white on red
button No : do a41
button No (lying) : do a42
button It's only 58 min : do a43
colour black on bright yellow
end
end
colour bright white on blue
do a41 : ask = 0; note = "Honesty not detected. Installing anyway."; next = 5
do a42 : ask = 0; note = "Thank you for your candour. Installing two."; next = 5
do a43 : ask = 0; note = "It is 58 minutes and a cliffhanger."; next = 5
do q4 : ask = 4; ring
if ask == 5
colour black on bright yellow
box SETUP NEEDS YOU: CHECK
colour black on bright yellow
text Are you asleep yet?
gap
colour bright white on red
button Yes : do a51
button No : do a52
button Shh : do a53
colour black on bright yellow
end
end
colour bright white on blue
do a51 : ask = 0; note = "Liar. Sleepers cannot click. Rolling back."; p = 68; next = 5; back = 1
do a52 : ask = 0; note = "Good. Keep not trying. Trying voids the warranty."; next = 6
do a53 : ask = 0; note = "SHH accepted. Lowering the hum of the fridge."; next = 6
do q5 : ask = 5; ring
end
colour black on cyan
foot {if(ask, "Setup is waiting. The sheep is waiting.", "F3=Exit (greyed out)   F1=Lie still   F8=Flip pillow")}
colour
if done
at centre 60
colour bright white on black
box
colour bright blue on black
big Z Z Z
colour grey on black
gap
centre SLEEP has been installed successfully.
centre You must restart your body for changes to take effect.
gap
if wake == 1
colour bright yellow on black
big 07:00
centre Your free trial of sleep has expired.
colour grey on black
end
colour black on grey
button Install it again : restart
end
colour
end
every 0.12 : sx = sx + 2; do hop if sx > 74
do hop : sx = 0; sheep = sheep + 1
every 0.25 if ask == 0 and done == 0 : p = min(100, p + 1); do check
do check : do q1 if next == 1 and p >= 12; do q2 if next == 2 and p >= 31; do q3 if next == 3 and p >= 53; do q4 if next == 4 and p >= 74; do q5 if next == 5 and p >= 90; do fin if p >= 100
do fin : done = 1
when done : after 6 wake = 1; after 6 ring
key f1 : note = "Excellent lying. Very flat."
key f3 : note = "Exit is greyed out. You are in this now."
key f8 : note = "Pillow flipped. Cool side engaged for nine seconds."
