/* Bad Time Simulator: the words, as jcw87's Bad Time Simulator has them (Undertale's, by Toby Fox), and the help.
 * Sans says nothing between attacks there (its readme: left out on purpose), only what the attack scripts and
 * the win give him. */
#include "fight.h"
#include "../../common/np_text.h"

/* what the attack scripts make him say (tools/attacks.py) */
const char *const TALK_SCRIPT[2] = {T("ready?"), T("here we go.")};
/* when he falls asleep and you win */
const char *const TALK_WIN[2] = {T("huff... puff..."), T("alright, i guess\nyou win.")};

/* the box between attacks: by KARMA, at least 0, 10 and 20 */
const char *const INFO_KR[3] = {
  T("* You felt your sins crawling\n  on your back."),
  T("* You felt your sins weighing\n  on your neck."),
  T("* KARMA coursing through your\n  veins."),
};
/* or, before the first attack and at these hit attempts (13, 15, 19, 20, 21, 22) */
const char *const INFO_FIRST = T("* You feel like you're going to\n  have a bad time.");
const char *const INFO_BREAK = T("* Sans is taking a break.");
const char *const INFO_15 = T("* The REAL battle finally begins.");
const char *const INFO_19 = T("* Reading this doesn't seem\n  like the best use of time.");
const char *const INFO_20 = T("* Sans is starting to look\n  really tired.");
const char *const INFO_21 = T("* Sans is preparing something.");
const char *const INFO_22 = T("* Sans is getting ready to\n  use his special attack.");
const char *const CHECK_TEXT = T("* SANS 1 ATK 1 DEF\n* The easiest enemy.\n* Can only deal 1 damage.");
const char *const CHECK_TEXT2 = T("* Can't keep dodging forever.\n* Keep attacking.");

/* name in the menu, full name, HP it heals */
const item_t ITEMS[4] = {
  {T("Pie"), T("Butterscotch Pie"), 99},
  {T("I.Noodles"), T("Instant Noodles"), 90},
  {T("Steak"), T("Face Steak"), 60},
  {T("L. Hero"), T("Legendary Hero"), 40},
};

/* (wrapped to the screen as they're drawn; a line break starts a new line) */
const char *const HELP[HELP_PAGES] = {
  T("Dodge everything. The arrows move your heart.\nRed heart: it goes where you push it.\nBlue heart: it falls. Up jumps, higher while held.\nHold shift to move slowly."),
  T("White bones always hurt. Blue ones hurt only while you move, orange ones only when you don't.\nA hit takes 1 HP and adds KR, which drains your HP after it, faster the more there is."),
  T("Between attacks: FIGHT (he dodges), ACT, ITEM (eat to heal) or MERCY. Survive all 24 attacks.\nPractice: retry each attack until you pass it.\nBack pauses. Home saves and quits."),
  T("Undertale by Toby Fox: Sans, his attacks, the pictures and words, as in jcw87's Bad Time Simulator. Not affiliated. Pixel Operator font.\nMade as part of NumPlay."),
};
