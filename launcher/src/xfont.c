/* The 12-pixel font's letters for every text of NumPlay and its games (Chinese), made by
 * tools/lang.py for a language build; none in English. See games/common/np_text.h.
 * In a language build the text functions of np_text.h are here too, once for all the games.
 * A big game builds it with NP_XFONT, its own letters (games/<game>/lang/xfont.h, tools/lang.py). */
#define NP_TEXT_HERE
#include "../../games/common/np_text.h"
#ifdef NP_XFONT
#include NP_XFONT
#else
#include "np_xfont.h"
#endif
