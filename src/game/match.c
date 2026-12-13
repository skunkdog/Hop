#include "game/match.h"

void match_init(struct match_state *m)
{
	m->screen = SCREEN_MENU;
	m->rounds_to_win = 3;
	m->krisp_rounds = 0;
	m->dummy_rounds = 0;
	m->round_number = 0;
	m->player_won_round = false;
	m->player_won_match = false;
}

void match_start(struct match_state *m)
{
	m->krisp_rounds = 0;
	m->dummy_rounds = 0;
	m->round_number = 0;
	m->player_won_round = false;
	m->player_won_match = false;
	m->screen = SCREEN_PLAYING;
	match_begin_round(m);
}

void match_begin_round(struct match_state *m)
{
	m->round_number++;
	m->screen = SCREEN_PLAYING;
}

void match_end_round(struct match_state *m, bool player_won)
{
	m->player_won_round = player_won;
	if (player_won)
		m->krisp_rounds++;
	else
		m->dummy_rounds++;
	if (m->krisp_rounds >= m->rounds_to_win) {
		m->player_won_match = true;
		m->screen = SCREEN_MATCH_OVER;
	} else if (m->dummy_rounds >= m->rounds_to_win) {
		m->player_won_match = false;
		m->screen = SCREEN_MATCH_OVER;
	} else {
		m->screen = SCREEN_ROUND_OVER;
	}
}

bool match_is_over(const struct match_state *m)
{
	return m->screen == SCREEN_MATCH_OVER;
}
