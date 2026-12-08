/* The decks' rules on the computer (make test): each deck's start, the Green Deck's cash out, the
 * Anaglyph Deck's Double Tag, the Plasma Deck's balancing and blind size, the Erratic Deck's cards. */
#include <stdio.h>
#include <string.h>
#include "game.h"

uint32_t eadk_random(void) { return 12345; }
uint64_t eadk_timing_millis(void) { return 0; }
void blind_defeat(void);
int round_hands(void);
int round_discards(void);

static int fails;
#define CHECK(c)                                                         \
  do {                                                                   \
    if (!(c)) printf("%s:%d: deck %d: %s\n", __FILE__, __LINE__, d, #c), fails++; \
  } while (0)

static int count(int suit, int rlo, int rhi) {
  int n = 0;
  for (int i = 0; i < R.ndeck; i++) {
    const card_t *c = &R.cards[R.deck[i]];
    if ((suit < 0 || c->suit == suit) && c->rank >= rlo && c->rank <= rhi) n++;
  }
  return n;
}

/* the score of one Ace played alone on the Small Blind */
static double ace_alone(int d) {
  run_new("TESTSEED", d);
  blind_select();
  card_t *c = &R.cards[R.hand[0]];
  c->rank = 14, c->suit = S_SPADES, c->enh = E_NONE, c->ed = ED_NONE, c->seal = SEAL_NONE, c->flags = CF_USED;
  toggle_select(0);
  play_hand();
  return R.chips;
}

int main(void) {
  for (int d = 0; d < N_BACK; d++) {
    run_new("TESTSEED", d);
    CHECK(R.back == d);
    CHECK(R.ndeck == R.starting_deck);
    CHECK(round_hands() == (d == BLUE_DECK ? 5 : d == BLACK_DECK ? 3 : 4));
    CHECK(round_discards() == (d == RED_DECK ? 4 : 3));
    CHECK(R.money == (d == YELLOW_DECK ? 14 : 4));
    CHECK(joker_slots() == (d == BLACK_DECK ? 6 : d == PAINTED_DECK ? 4 : 5));
    CHECK(cons_slots() == (d == MAGIC_DECK ? 3 : d == NEBULA_DECK ? 1 : 2));
    CHECK(hand_size() == (d == PAINTED_DECK ? 10 : 8));
    CHECK(R.spectral_rate == (d == GHOST_DECK ? 2 : 0));
    CHECK(blind_target(BL_SMALL) == (d == PLASMA_DECK ? 600 : 300));
    CHECK(has_voucher(V_CRYSTAL_BALL) == (d == MAGIC_DECK));
    CHECK(has_voucher(V_TELESCOPE) == (d == NEBULA_DECK));
    CHECK(has_voucher(V_TAROT_MERCHANT) == (d == ZODIAC_DECK) && has_voucher(V_PLANET_MERCHANT) == (d == ZODIAC_DECK));
    CHECK(has_voucher(V_OVERSTOCK_NORM) == (d == ZODIAC_DECK) && R.shop_jokers_max == (d == ZODIAC_DECK ? 3 : 2));
    CHECK(R.shop_voucher == 0xFF || !has_voucher(R.shop_voucher));
    if (d == ZODIAC_DECK) CHECK(R.tarot_rate > 9.5f && R.planet_rate > 9.5f);
    CHECK(R.ncons == (d == MAGIC_DECK ? 2 : d == GHOST_DECK ? 1 : 0));
    if (d == MAGIC_DECK) CHECK(R.cons[0].id == C_FOOL && R.cons[1].id == C_FOOL);
    if (d == GHOST_DECK) CHECK(R.cons[0].id == C_HEX);
    if (d == ABANDONED_DECK) CHECK(R.ndeck == 40 && count(-1, 11, 13) == 0 && count(-1, 2, 14) == 40);
    else CHECK(R.ndeck == 52);
    if (d == CHECKERED_DECK) CHECK(count(S_SPADES, 2, 14) == 26 && count(S_HEARTS, 2, 14) == 26);
    if (d == ERRATIC_DECK) {
      int same = 1;
      for (int s = 0; s < 4; s++) same &= count(s, 2, 14) == 13;
      CHECK(!same && count(-1, 2, 14) == 52);
    } else if (d != ABANDONED_DECK && d != CHECKERED_DECK)
      for (int s = 0; s < 4; s++) CHECK(count(s, 2, 14) == 13);
    /* a won Boss Blind: the cash out (Green Deck), the tags (Anaglyph Deck) */
    run_new("TESTSEED", d);
    blind_select();
    R.blind = R.boss, R.blind_on = 2, R.money = 30, R.hands_left = 2, R.discards_left = 1, R.ntags = 0;
    blind_defeat();
    CHECK(R.cash_hands == (d == GREEN_DECK ? 4 : 2));
    CHECK(R.cash_discards == (d == GREEN_DECK ? 1 : 0));
    CHECK(R.cash_interest == (d == GREEN_DECK ? 0 : 5));
    CHECK((R.ntags == 1 && R.tags[0] == TAG_DOUBLE) == (d == ANAGLYPH_DECK));
  }
  /* Plasma: an Ace alone is 16 chips x 1 mult; balanced, 8 x 8 */
  int d = PLASMA_DECK;
  CHECK(ace_alone(RED_DECK) == 16);
  CHECK(ace_alone(PLASMA_DECK) == 64);
  printf(fails ? "decks: %d failed\n" : "decks: all 15 right\n", fails);
  return fails != 0;
}
