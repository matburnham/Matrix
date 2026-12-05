// Santa, his sleigh and two reindeer, flying to the left. One string per row of
// the sign, top first, so it can be edited as a picture.
//   . clear   R red     W white   P face    G green sack
//   Y gold    B brown   A antlers N red nose    K dark nose
#pragma once

#define SANTA_FRAMES (2) // the reindeer's legs alternate
#define SANTA_WIDTH  (46)

static const char *const SANTA[SANTA_FRAMES][8] = {
  {
    "A.A............A.A..............WRR...........",
    ".AA.............AA.............RRRR...........",
    ".BB.............BB.............PPP......GGG...",
    "NBB.........B..KBB.........B..WWWPR....GGGGG..",
    "..BBBBBBBBBBYYY.BBBBBBBBBBYYYYYWWRRRR.GGGGGGR.",
    "...BBBBBBBBB.....BBBBBBBBB..Y.RRRRRRRRRRRRRRR.",
    "...B.B...B.B.....B.B...B.B...YRRRRRRRRRRRRRR..",
    "..B...B.B...B...B...B.B...B...YYYYYYYYYYYYY...",
  },
  {
    "A.A............A.A..............WRR...........",
    ".AA.............AA.............RRRR...........",
    ".BB.............BB.............PPP......GGG...",
    "NBB.........B..KBB.........B..WWWPR....GGGGG..",
    "..BBBBBBBBBBYYY.BBBBBBBBBBYYYYYWWRRRR.GGGGGGR.",
    "...BBBBBBBBB.....BBBBBBBBB..Y.RRRRRRRRRRRRRRR.",
    "....B.B.B.B.......B.B.B.B....YRRRRRRRRRRRRRR..",
    "....B.B.B.B.......B.B.B.B.....YYYYYYYYYYYYY...",
  },
};
