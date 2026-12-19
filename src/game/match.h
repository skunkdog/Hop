#ifndef MATCH_H
#define MATCH_H

#include <stdbool.h>

enum match_screen {
	SCREEN_MENU = 0,
	SCREEN_PLAYING,
	SCREEN_ROUND_OVER,
	SCREEN_MATCH_OVER
};

struct match_state {
	enum match_screen screen;
	int rounds_to_win;
	int krisp_rounds;
	int dummy_rounds;
	int round_number;
	bool player_won_round;
	bool player_won_match;
	int stocks_max;
	int player_stocks;
	int opponent_stocks;
};

void match_init(struct match_state *m);
void match_start(struct match_state *m);
void match_begin_round(struct match_state *m);
void match_end_round(struct match_state *m, bool player_won);
void match_set_stocks(struct match_state *m, int stocks_max);
void match_reset_stocks(struct match_state *m);
bool match_is_over(const struct match_state *m);

#endif
