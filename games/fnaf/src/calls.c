/* The phone calls of nights 1 to 5, as subtitles: the calculator has no sound, so the Phone Guy's
 * messages are read, each line from the second it is said in the recording. */
#include <stddef.h>
#include "game.h"
#include "../../common/np_text.h"

typedef struct {
  float at;
  const char *s;
} Line;

static const Line night1[] = {
  {3.4f, T("*phone ringing*")},
  {18.9f, T("Hello? Hello, hello?")},
  {21.7f, T("Uh, I wanted to record a message for you")},
  {24.7f, T("to help you get settled in on your first night.")},
  {27.5f, T("Um, I actually worked in that office before you.")},
  {31.1f, T("I'm finishing up my last week now, as a matter of fact.")},
  {34.2f, T("So, I know it can be a bit overwhelming,")},
  {37.8f, T("but I'm here to tell you there's nothing to worry about.")},
  {40.7f, T("Uh, you'll do fine.")},
  {42.4f, T("So, let's just focus on getting you through your first week.")},
  {46.5f, T("Okay?")},
  {47.3f, T("Uh, let's see, first there's an introductory greeting")},
  {50.0f, T("from the company that I'm supposed to read.")},
  {53.1f, T("Uh, it's kind of a legal thing, you know.")},
  {55.8f, T("Um, \"Welcome to Freddy Fazbear's Pizza.")},
  {58.9f, T("A magical place for kids and grown-ups alike,")},
  {61.9f, T("where fantasy and fun come to life.")},
  {64.6f, T("Fazbear Entertainment is not responsible for damage to property or person.")},
  {69.1f, T("Upon discovering that damage or death has occurred,")},
  {71.5f, T("a missing person report will be filed within 90 days,")},
  {74.4f, T("or as soon property and premises have been thoroughly cleaned and bleached,")},
  {78.3f, T("and the carpets have been replaced.\" Blah blah blah.")},
  {81.3f, T("Now that might sound bad, I know,")},
  {83.6f, T("but there's really nothing to worry about.")},
  {86.4f, T("Uh, the animatronic characters here do get a bit quirky at night,")},
  {90.9f, T("but do I blame them? No.")},
  {92.9f, T("If I were forced to sing those same stupid songs for twenty years")},
  {96.3f, T("and I never got a bath?")},
  {98.5f, T("I'd probably be a bit irritable at night too.")},
  {101.1f, T("So, remember, these characters hold a special place in the hearts of children")},
  {105.2f, T("and we need to show them a little respect, right? Okay.")},
  {109.1f, T("So, just be aware, the characters do tend to wander a bit.")},
  {114.0f, T("Uh, they're left in some kind of free roaming mode at night.")},
  {117.9f, T("Uh... Something about their servos locking up")},
  {120.5f, T("if they get turned off for too long.")},
  {122.6f, T("Uh, they used to be allowed to walk around during the day too.")},
  {125.5f, T("But then there was The Bite of '87. Yeah.")},
  {129.8f, T("I-It's amazing that the human body can live without the frontal lobe,")},
  {133.5f, T("you know?")},
  {134.4f, T("Uh, now concerning your safety, the only real risk to you as a night watchman here,")},
  {140.7f, T("if any, is the fact that these characters, uh, if they happen to see you after hours")},
  {148.9f, T("probably won't recognize you as a person.")},
  {150.4f, T("They'll p-most likely see you as a metal endoskeleton without its costume on.")},
  {155.6f, T("Now since that's against the rules here at Freddy Fazbear's Pizza,")},
  {159.4f, T("they'll probably try to... forcefully stuff you inside a Freddy Fazbear suit.")},
  {163.6f, T("Um, now, that wouldn't be so bad if the suits themselves weren't filled with")},
  {168.6f, T("crossbeams, wires, and animatronic devices, especially around the facial area.")},
  {174.5f, T("So, you could imagine how having your head forcefully pressed inside one of those")},
  {178.3f, T("could cause a bit of discomfort... and death.")},
  {182.4f, T("Uh, the only parts of you that would likely see the light of day again")},
  {185.1f, T("would be your eyeballs and teeth when they pop out the front of the mask, heh.")},
  {189.3f, T("Y-Yeah, they don't tell you these things when you sign up.")},
  {192.4f, T("But hey, first day should be a breeze.")},
  {194.4f, T("I'll chat with you tomorrow.")},
  {195.9f, T("Uh, check those cameras, and remember to close the doors only if absolutely necessary.")},
  {201.0f, T("Gotta conserve power.")},
  {202.7f, T("Alright, good night.")},
  {204.2f, NULL},
};

static const Line night2[] = {
  {3.6f, T("*phone ringing*")},
  {18.7f, T("Uhh, hello, hello?")},
  {21.0f, T("Uh, well if you're hearing this and you made it to day two, uh, congrats!")},
  {25.7f, T("I-I won't talk quite as long this time")},
  {28.6f, T("since Freddy and his friends tend to become more active as the week progresses.")},
  {32.9f, T("Uhh, it might be a good idea to peek at those cameras while I talk")},
  {36.7f, T("just to make sure everyone's in their proper place, you know.")},
  {40.1f, T("Uh, interestingly enough, Freddy himself doesn't come off stage very often.")},
  {45.1f, T("I heard he becomes a lot more active in the dark, though,")},
  {49.5f, T("so, hey, I guess that's one more reason not to run out of power, right?")},
  {53.0f, T("I-I also want to emphasize the importance of using your door lights.")},
  {57.5f, T("There are blind spots in your camera views,")},
  {60.8f, T("and those blind spots happen to be right outside of your doors.")},
  {64.8f, T("So if-if you can't find something, or someone, on your cameras,")},
  {69.0f, T("be sure to check the door lights.")},
  {71.7f, T("Uh, you might only have a few seconds to react...")},
  {74.8f, T("Uh, not that you would be in any danger, of course. I'm not implying that.")},
  {80.3f, T("Also, check on the curtain in Pirate Cove from time to time.")},
  {85.4f, T("The character in there seems unique in that he becomes more active")},
  {88.3f, T("if the cameras remain off for long periods of time.")},
  {92.4f, T("I guess he doesn't like being watched. I don't know.")},
  {95.5f, T("Anyway, I'm sure you have everything under control.")},
  {98.7f, T("Uh, talk to you soon.")},
  {100.4f, NULL},
};

static const Line night3[] = {
  {5.2f, T("*phone ringing*")},
  {19.7f, T("Hello, hello?")},
  {21.0f, T("Hey, you're doing great! Most people don't last this long.")},
  {25.1f, T("I mean, you know, they usually move on to other things by now.")},
  {29.4f, T("I'm not implying that they died. Th-That's not what I meant.")},
  {34.0f, T("Uh anyway, I better not take up too much of your time.")},
  {37.4f, T("Things start getting real tonight.")},
  {39.7f, T("Uh, hey, listen, I had an idea:")},
  {42.7f, T("if you happen to get caught and want to avoid getting stuffed into a Freddy Fazbear suit,")},
  {47.7f, T("uh, try playing dead! You know, go limp.")},
  {51.3f, T("Then there's a chance that, uh, maybe they'll think that you're an empty costume instead.")},
  {56.3f, T("Then again if they think you're an empty costume,")},
  {59.8f, T("they-they might try to... stuff a metal endoskeleton through you.")},
  {62.3f, T("Wonder how that would work.")},
  {64.0f, T("Uh, yeah, never mind, scratch that. It's best just not to get caught.")},
  {68.4f, T("Uh, okay, I'll leave you to it.")},
  {71.4f, T("See you on the flip side.")},
  {72.5f, NULL},
};

static const Line night4[] = {
  {3.3f, T("*phone ringing*")},
  {17.6f, T("Hello, hello? Hey!")},
  {19.4f, T("Hey, wow, day four. I knew you could do it.")},
  {23.3f, T("Uh, hey, listen, I may not be around to send you a message tomorrow.")},
  {26.7f, T("*banging* It's been a bad night here for me.")},
  {30.5f, T("Um, I-I'm kinda glad that I recorded my messages for you, uh, when I did.")},
  {36.3f, T("Uh, hey, do me a favor. Maybe sometime, uh,")},
  {39.9f, T("you could check inside those suits in the back room?")},
  {43.7f, T("I'm gonna try to hold out until someone checks. Maybe it won't be so bad.")},
  {49.1f, T("Uh, I-I-I always wondered what was in all those empty heads back there. You know...")},
  {52.7f, T("*a music box* Oh, no...")},
  {55.1f, T("*moaning*")},
  {56.4f, T("Oh, no...")},
  {57.3f, T("*banging*")},
  {58.3f, T("*an animatronic screams*")},
  {58.8f, T("*static*")},
  {60.4f, T("*the line goes dead*")},
  {62.0f, NULL},
};

static const Line night5[] = {
  {3.9f, T("*phone ringing*")},
  {17.3f, T("*static*")},
  {18.8f, T("*garbled, deep voices*")},
  {26.7f, T("*a scream*")},
  {27.0f, T("*garbled, deep voices*")},
  {30.0f, T("*a scream*")},
  {30.3f, T("*garbled, deep voices*")},
  {33.3f, T("*a scream*")},
  {33.6f, T("*garbled, deep voices*")},
  {34.6f, T("*a high scream*")},
  {35.5f, T("*the line goes dead*")},
  {36.3f, NULL},
};

static const Line *const calls[5] = {night1, night2, night3, night4, night5};

const char *call_line(int night, float t) {
  if (night < 1 || night > 5) return NULL;
  const char *s = NULL;
  for (const Line *l = calls[night - 1]; l->at <= t; l++) {
    s = l->s;
    if (!s) break;
  }
  return s;
}

float call_end(int night) {
  if (night < 1 || night > 5) return 0;
  const Line *l = calls[night - 1];
  while (l->s) l++;
  return l->at;
}
