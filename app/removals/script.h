// What is said in the house. A row of asks: who, which hours, which room, why, what is passed through the door, what is
// said when it has come, and whether they go in (the only walking there is).
#pragma once
#include "house.h"

namespace removals {

struct Ask { int who; double from, to; const char* room; const char* why; const char* thing; const char* then; bool go; };
const Ask kAsks[] = {
    {kWib, 6, 23, "kitchen", "we could drink something.", "c[_]", "it came with the kettle still on.", false},
    {kWob, 14, 18, "kitchen", "it is four o'clock. near enough.", "c[_]", "thank you. there is tea next door now.", false},
    {kWib, 7, 12, "kitchen", "is it toast yet?", "[##]", "it stayed level the whole way.", false},
    {kWob, 0, 24, "kitchen", "we may have left the grill on. it is quicker to bring it here and look.", "", "it was off. good.", false},
    {kWib, 18, 24, "bath", "our feet are cold.", "(~~)", "mind. it's full.", false},
    {kWob, 8, 23, "bath", "there is a duck in the bath that should be on the list.", "(o)>", "one duck. ticked.", false},
    {kWib, 9, 24, "studio", "we've thought of the middle bit.", "", "it's gone. it was here a second ago.", false},
    {kWob, 10, 23, "studio", "could you stop for a minute? no. come closer, so we can hear when you've stopped.", "", "better.", false},
    {kWib, 0, 24, "library", "we need a book about the size of this gap.", "[||]", "it's about boats. it fits.", false},
    {kWob, 9, 24, "library", "page 212 disagrees with us.", "[||]", "we were right. on page 213.", false},
    {kWob, 7, 24, "study", "we need to put something on the list.", "", "there. one list, moved.", false},
    {kWib, 7, 24, "study", "can we see what's on the list?", "", "we are. twice.", false},
    {kWib, 7, 22, "pantry", "is there jam?", "[=]", "there was jam.", false},
    {kWob, 8, 22, "pantry", "we are counting the jars.", "", "fourteen. there were fifteen.", false},
    {kWib, 0, 24, "weather", "it's too dry in here.", "", "that's it. that's rain.", false},
    {kWob, 0, 24, "weather", "is it raining?", "", "only in there.", false},
    {kWib, 7, 19, "garden", "has it come up?", "", "nothing yet. it's a good nothing.", false},
    {kWob, 7, 19, "garden", "the garden report, please.", "", "nothing yet. thank you.", false},
    {kWib, 0, 24, "stairs", "we'd like to go up a bit.", "", "we didn't use them. it's nice having them near.", false},
    {kWob, 8, 24, "stairs", "these stairs went to the second floor. we would like to know where they go now.", "", "they go to the end.", false},
    {kWob, 0, 24, "clock", "what time is it?", "", "it was nearly that when we asked.", false},
    {kWib, 20, 24, "clock", "the ticking was keeping us company.", "", "there you are.", false},
    {kWib, 0, 24, "loo", "don't ask.", "", "thank you. shut the wall.", false},
    {kWob, 6, 11, "loo", "it is our turn.", "", "somebody is in it. it is the cat.", false},
    {kWib, 0, 24, "spare", "we need somewhere to put this.", "", "full.", false},
    {kWob, 0, 24, "spare", "what is this room for?", "", "it is for being next to something.", false},
    {kWib, 12, 24, "telly", "is it us?", "", "it is us. we look busy.", false},
    {kWob, 12, 24, "telly", "we would like to see where the kitchen was.", "", "it was there. look.", false},
    {kWib, 8, 20, "laundry", "one sock.", "(_J", "wrong sock. nice sock, though.", false},
    {kWob, 8, 20, "laundry", "the washing has walked off again.", "", "it only walks when it's full.", false},
    {kWib, 8, 20, "door", "somebody knocked.", "", "it was the door. it wanted to come in.", false},
    {kWob, 8, 13, "door", "there will be post.", "[><]", "it is for whoever was here before the kitchen.", false},
    {kWib, 7, 22, "wibblers", "it's quiet. we don't like it.", "", "hello. hello. hello. that's better.", false},
    {kWob, 0, 24, "boiler", "it is four degrees.", "", "it is nineteen.", false},
    {kWib, 0, 24, "boiler", "our toes.", "", "oh that's lovely. nobody move.", false},
    {kWob, 9, 22, "flat", "we have been offered a room.", "", "it was the one Bartholomew was in.", false},
    {kWib, 9, 22, "flat", "is it free?", "", "no. it's to let.", false},
    {kWib, 10, 23, "dining", "can the table come?", "", "mind the candle.", false},
    {kWob, 10, 23, "dining", "there are five places and two of us. we would like to check.", "", "five.", false},
    {kWib, 9, 22, "studio", "we're going to start something.", "", "four steps. that's far enough.", true},
    {kWob, 8, 22, "study", "we will write that down.", "", "that is the most we have walked today.", true},
    {kWib, 12, 24, "telly", "is there a good seat?", "", "there is now.", true},
    {kWob, 9, 24, "library", "we are going to look something up.", "", "what was it?", true},
    {kWib, 7, 20, "garden", "we're going to go and look at nothing.", "", "it's very well kept.", true},
    {kWob, 12, 23, "telly", "is anybody sitting there?", "", "we are.", true},
    {kWib, 0, 24, "dining", "we'll just put our elbows somewhere.", "", "aah.", true},
    {kWib, 6, 10, "kitchen", "eggs.", "(o)", "it's looking at us.", false},
    {kWob, 6, 10, "kitchen", "porridge, please. and the kitchen, to go with it.", "\\__/", "hot. put it down. not on the list.", false},
    {kWib, 21, 24, "kitchen", "is there anything left?", "[=]", "there was one left. there was.", false},
    {kWob, 18, 22, "kitchen", "whose turn is it to wash up?", "", "ours. put it back, please.", false},
    {kWib, 16, 20, "kitchen", "it smells of toast in here and there's no toast in here.", "[##]", "now it's true.", false},
    {kWob, 20, 24, "bath", "we would like a bath without going to one.", "", "it has arrived ahead of the towel.", false},
    {kWib, 10, 18, "bath", "can we borrow the sea?", "(~~)", "it's a small one. it'll do.", false},
    {kWob, 0, 24, "bath", "something is dripping.", "", "it is less annoying up close.", false},
    {kWib, 0, 24, "studio", "we left a note on. it's still going.", "", "there. it was a B. it had been a B for an hour.", false},
    {kWob, 11, 22, "studio", "how does it end?", "", "it does not, apparently.", false},
    {kWib, 13, 24, "library", "we want to be read to.", "[||]", "chapter one. there was a house, and it wouldn't keep still.", false},
    {kWob, 19, 24, "library", "a chapter before bed.", "[||]", "it is all chapter nine. it is a lot of chapter nine.", false},
    {kWib, 9, 20, "library", "it's too loud in here. can we have the quiet one?", "", "shhh.", false},
    {kWob, 9, 20, "library", "we are looking for a word.", "[||]", "removals. noun. it was under R the whole time.", false},
    {kWib, 0, 24, "study", "what are we supposed to be doing?", "", "that. we're doing that.", false},
    {kWob, 16, 23, "study", "add it up, please.", "", "it adds up. it is still a lot.", false},
    {kWib, 7, 22, "pantry", "something for the top shelf.", "(?)", "we don't know either. it was in the bath.", false},
    {kWob, 12, 20, "pantry", "does jam go off?", "[=]", "not in this house. it does not get the time.", false},
    {kWib, 20, 24, "weather", "could it rain a bit? for sleeping.", "", "lovely. turn it down.", false},
    {kWob, 7, 12, "weather", "do we need a coat?", "", "only in the weather.", false},
    {kWib, 12, 17, "weather", "that cloud looks like a kitchen.", "", "now it looks like a cloud. they do that when you get close.", false},
    {kWib, 18, 24, "garden", "what does it do at night?", "", "the same. with the lid on.", false},
    {kWob, 10, 17, "garden", "it needs watering. so does the bath need emptying.", "(~~)", "both done. sit down.", false},
    {kWib, 7, 24, "stairs", "is somebody on the stairs?", "", "no. it's the stairs on the stairs.", false},
    {kWob, 7, 22, "stairs", "we would like to be able to say we took the stairs.", "", "we took the stairs.", false},
    {kWib, 6, 12, "clock", "it's early. isn't it?", "", "it's that early. look.", false},
    {kWob, 12, 23, "clock", "this clock was in the hall at noon. what does it say in here?", "", "the same. good clock.", false},
    {kWib, 8, 23, "loo", "we've been sitting here for ages and it's the wrong room.", "", "better.", false},
    {kWob, 12, 23, "spare", "we have nothing to do in there. it is a good time to go.", "", "that is it done, then.", false},
    {kWib, 10, 22, "spare", "it looked lonely.", "", "now we've both got a wall in common.", false},
    {kWib, 17, 24, "telly", "it's starting.", "", "it's a repeat. it's us, a minute ago.", false},
    {kWob, 19, 24, "telly", "what is on?", "", "a house. rooms go round it. nobody gets up.", false},
    {kWib, 9, 18, "laundry", "why's it warm next door?", "(_J", "it's the washing. smell that.", false},
    {kWob, 10, 19, "laundry", "it finished. it sang.", "", "it has started another one. it likes the song.", false},
    {kWib, 14, 21, "door", "we're expecting somebody.", "", "they'll be ages. they're walking.", false},
    {kWob, 17, 23, "door", "is it shut?", "", "it is shut. it opens onto the boiler.", false},
    {kWib, 9, 21, "wibblers", "tell us something nice.", "", "they're happy. they've said.", false},
    {kWob, 10, 20, "wibblers", "we would like a second opinion.", "", "they agreed. twice.", false},
    {kWib, 19, 24, "boiler", "listen. it's humming.", "", "it does the low bit. we do the rest.", false},
    {kWob, 6, 10, "boiler", "it knocks at six. we would like to be in when it does.", "", "good morning.", false},
    {kWib, 0, 24, "bedroom", "just a lie down.", "", "five minutes. it's got three beds. fifteen minutes.", false},
    {kWob, 13, 16, "bedroom", "we are not tired. it is only so that it is there.", "", "it is there. so are we.", false},
    {kWib, 12, 20, "bedroom", "who had the blue one?", "", "nobody. it's still warm.", true},
    {kBart, 9, 19, "garden", "a viewing. the garden, if they'd be so good.", "", "south facing. for now.", false},
    {kBart, 10, 18, "bath", "the tenant asked about a bath.", "", "we are the tenant. very satisfied.", false},
    {kBart, 9, 20, "stairs", "period stairs. any period.", "", "original features. they arrived just now.", false},
    {kBart, 8, 20, "door", "every flat should have a front door, some of the time.", "", "do come in. do come in. nobody? good.", false},
    {kBart, 11, 21, "library", "a wall of books adds ten per cent.", "", "eleven.", false},
    {kWibbler, 9, 21, "kitchen", "i'm happy.", "c[_]", "i'm still happy.", false},
    {kWibbler2, 9, 21, "studio", "i am too.", "", "i am three.", false},
    {kWibbler, 10, 22, "bath", "is it a day for a bath?", "(o)>", "it's a day for a duck.", false},
    {kCat, 10, 21, "boiler", "no. leave it. i'll go.", "", "oh, all right.", false},
};
const int kAskCount = sizeof kAsks / sizeof *kAsks;

// Whoever is in a room that is moved out of the way for another.
const char* const kMovedWib[] = {"we were leaning on that wall.", "hello? we've gone.", "our tea's still going round.", "it's better over here. no it isn't.", "was that us or the house?"};
const char* const kMovedWob[] = {"we have been moved. noted.", "this was the second floor.", "same list, new view.", "eleven rooms east. or the rest went west.", "we had just got it level."};
const char* const kMovedBart[] = {"the flat has a new outlook. rent as before.", "now with a view of next door.", "very well connected. it was not, this morning."};
const char* const kCatLines[] = {"i was in the warm bit.", "you moved the sun.", "i had just got here.", "that was my floor.", "it's four steps.", "it's still four steps.", "nobody asks the stairs.",
    "the warm bit's next door now.", "i walked. it's quicker.", "this is fine. which room is it?", "the kitchen came to me once. i didn't ask.", "they'll want the bath next.", "i've been in nine rooms without getting up.",
    "put me down where you found me.", "that's the third garden today.", "i know where everything is. ask me in a minute.", "the lamp came too. good.", "mind the bowl.",
    "i'll have the one that's warm.", "somebody's left the weather open.", "same cushion. different neighbours.", "i was asleep. so was the room.", "no, go round me.",
    "the wall purred. that was me.", "i can hear a fridge. it's getting nearer.", "you could've just stood up.", "it's quieter when you're all looking for the bath.", "that's my window now.",
    "i'm not in the way. this is where the way was.", "they've lost the stairs. they're on them.", "one of these rooms is mine. all of them.", "i felt that.", "it'll be back by teatime."};

// Gary lives outside and has asked for one thing.
const struct { const char* wib; const char* wob; const char* cat; } kGarys[] = {
    {"gary wants something.", "he wants the garden. he has wanted it since the morning.", "he'd only to lean over."},
    {"he's looking in.", "at the garden. specifically.", "that's not a look. that's a plan."},
    {"does he want to come in?", "no. he would like some of it to come out.", "sensible."},
    {"he's never asked for anything.", "he has now.", "mm."}};

// The desk's own moves: what is said before, and by Scramble after.
struct Trick { const char* name; int who1; const char* a; int who2; const char* b; const char* cat; };
const Trick kTricks[] = {
    {"cascade", kWib, "where did we put the bath?", kWob, "one moment. we will get everything out.", "i'm under nine of these."},
    {"cascade", kWob, "we would like to see all of it at once.", kWib, "like cards?", "that's a lot of front doors."},
    {"cascade", kWib, "is it bigger than it was?", kWob, "we will count it.", "twenty. and me."},
    {"flat", kWob, "could everybody roll up? it is only for a minute.", kWib, "mind your heads.", "it's very low in here."},
    {"flat", kWib, "it's a bit much today, all this inside.", kWob, "then titles only.", "i've read it. it's a list."}};
// After somebody has shut a room.
const struct { const char* a; const char* b; const char* cat; } kShut[] = {
    {"who closed the room?", "we were nearly in that.", "it's in the menu. everything's in the menu."},
    {"there is a hole where that was.", "it's got weather in it.", "leave it. i like the view."},
    {"somebody pressed the green square.", "it said to.", "it did not say to."}};

const struct { const char* a; const char* b; const char* cat; } kPlug[] = {
    {"anything about that size will do.", "that's a calculator.", "it's warm. it hums. it's mine."},
    {"we could put something in the hole.", "what's the right size and not busy?", "four times anything is four steps."}};

struct Shape { const char* name; int who1; const char* a; int who2; const char* b; int who3; const char* c; };
const Shape kShapes[] = {
    {"dawn", kWib, "it's coming up the other side.", kWob, "everybody to the other side, then.", kCat, "it does this every day."},
    {"work", kWob, "could we have it square? just for the morning.", kWib, "you've got till lunch.", -1, ""},
    {"lunch", kWib, "whose turn is it to have the kitchen?", kWob, "put it in the middle.", -1, ""},
    {"sunset", kWib, "quick. window side. it's going.", kWob, "all of us? at once?", kWib, "all of us at once."},
    {"supper", kWob, "table.", kWib, "how long do you want it?", kWob, "how many of us are there?"},
    {"night", kWib, "budge up.", kWob, "closer to the boiler, please. everybody.", kCat, "finally."},
    {"tall", kWib, "how high does it go?", kWob, "until somebody needs the loo.", kCat, "i need the loo."},
    {"tall", kWob, "one more on top?", kWib, "one more on top.", kCat, "don't look at me. i'm the top."},
    {"long", kWib, "what if it was a bungalow?", kWob, "then it is a long way to the kitchen.", kWib, "it's never a long way to the kitchen."},
    {"long", kWob, "everybody on the ground, please. we are dusting the stairs.", kWib, "who's dusting?", kCat, "nobody's dusting."},
    {"us", kWib, "stand back a bit.", kWob, "we cannot. we are in it.", kCat, "it's you two."},
    {"us", kWob, "is there a plan for this?", kWib, "no. it just felt like somebody.", kCat, "i'm in the leg."},
    {"us", kWib, "do you ever feel big?", kWob, "about ninety rows.", kCat, "you've got a door for a foot."},
    {"mirror", -1, "", -1, "", kCat, "this was the other end."},
    {"gap", kWob, "is there meant to be a hole in it?", kWib, "it's for looking through.", -1, ""},
    {"gap", kWib, "leave a bit out.", kWob, "which bit?", kWib, "that bit. lovely. you can see the weather."},
};

}  // namespace removals
