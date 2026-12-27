app Two taps and a plug
about One tap runs sea into the world, the other runs night. The plug lets both out.
size 80
can desk
colours blues
let sea = 10
let late = 13
let tapsea = 0
let tapnight = 0
let plug = 0
let said1 = 0
let said2 = 0
let said3 = 0
let said4 = 0
calc deep = round((sea - 1) / 21 * 100)
calc dark = round((late - 13) / 9 * 100)
start : run open_land title="the bath" x=0 y=0 w=80 h=33 text="length 9999|mode vga|seed 8|sky west=20 clouds=.2|hour 13|sea 10|grow flat 0 0 126 126 y=2 stuff=sand rough=.6|grow island 14 24 22 y=9 high=3 rough=.5|grow hill 14 26 15 high=13 rough=.2|put castle 14 26|put house 6 14|put tree 22 14|put tree 27 20|put pine 2 24|put lamp 10 12|write \"HELLO\" -4 -15 y=2 stuff=pink|raft boat boat 19 10 -6|being wib 17 -7|being wob 21 -7|ride wib boat -2 -2|ride wob boat 2 -2|captions bottom|camera 3 25 -52 look=3,12.5,4"; run move_window id=self x=0 y=33; run focus_window id=self
colour black on bright cyan
head TWO TAPS AND A PLUG  ·  please leave the world as you found it
colour
row 27 * 27
colour {if(tapsea, "bright cyan on blue", "grey on blue")}
box SEA
art centre
   ▄▄███▄▄
     ▐█▌
 ▄▄▄▄███▄▄▄▄
 ████████████▄
          ▐██▌
           {if(tapsea, "≈≈", "  ")}
           {if(tapsea, "≈≈", " ,")}
end
end
box THE WORLD
text Sea {deep}%
colour bright cyan on black
meter sea - 1 of 21
colour
text Night {dark}%
colour bright magenta on black
meter late - 13 of 9
colour
gap
centre {if(plug, "~ glug ~", if(deep < 1, "Mind the wet floor.", if(tapsea or tapnight, "running", "still")))}
end
colour {if(tapnight, "bright magenta on black", "grey on blue")}
box NIGHT
art centre
     ▄▄███▄▄
       ▐█▌
   ▄▄▄▄███▄▄▄▄
 ▄████████████
 ▐██▌
  {if(tapnight, "▒*", "  ")}
  {if(tapnight, "·▒", ", ")}
end
end
end
colour
row 27 * 27
button {if(tapsea, "Turn off the sea", "Run the sea")} : tapsea = 1 - tapsea; plug = 0
button {if(plug, "Put the plug back", "PULL THE PLUG")} : plug = 1 - plug; tapsea = 0; tapnight = 0
button {if(tapnight, "Turn off the night", "Run the night")} : tapnight = 1 - tapnight; plug = 0
end
foot s the sea · n the night · p the plug
key s : tapsea = 1 - tapsea; plug = 0
key n : tapnight = 1 - tapnight; plug = 0
key p : plug = 1 - plug; tapsea = 0; tapnight = 0
every 0.7 if tapsea and sea < 22 : sea = min(22, sea + 1.1); do wet
every 0.7 if tapnight and late < 22 : late = min(22, late + 0.7); do dusk
every 0.7 if plug and sea > 1 : sea = max(1, sea - 1.4); do wet
every 0.7 if plug and late > 13 : late = max(13, late - 1); do dusk
do wet : run land_line line="sea {sea} at=now over=.7"; run land_line line="move boat 19 {max(2, sea)} -6 at=now over=.7"
do dusk : run land_line line="hour {late} at=now over=.7"
when sea > 15 and said1 == 0 : said1 = 1; run land_line line="say wob \"It has reached the letterbox.\" at=now over=2.6"
when late > 20 and said2 == 0 : said2 = 1; run land_line line="say wib \"leave that one running.\" at=now over=2.6"
when plug and sea < 6 and said3 == 0 : said3 = 1; run land_line line="say wib \"there's writing on the BOTTOM.\" at=now over=2.6"
when sea <= 1 and said4 == 0 : said4 = 1; plug = 0; after 1 do hello
do hello : run land_line line="say wob \"It has been saying that all along. We had the sea on.\" at=now over=3.6"
