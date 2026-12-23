#include "klondike.h"

static KBoard scratch;

static uint32_t next_random(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

void k_deal(KGame *game, uint8_t draw, uint32_t seed)
{
    uint8_t deck[52];
    uint32_t state = seed != 0 ? seed : 0x9E3779B9u;
    for (int i = 0; i < 52; i++) {
        deck[i] = k_card(i % 13 + 1, i / 13, false);
    }
    for (int i = 51; i > 0; i--) {
        int j = (int)(next_random(&state) % (uint32_t)(i + 1));
        uint8_t t = deck[i];
        deck[i] = deck[j];
        deck[j] = t;
    }
    for (int p = 0; p < K_PILES; p++) {
        game->b.n[p] = 0;
    }
    int next = 0;
    for (int row = 0; row < 7; row++) {
        for (int col = row; col < 7; col++) {
            uint8_t card = deck[next++];
            if (col == row) {
                card |= K_UP;
            }
            game->b.c[K_TAB + col][game->b.n[K_TAB + col]++] = card;
        }
    }
    while (next < 52) {
        game->b.c[K_STOCK][game->b.n[K_STOCK]++] = deck[next++];
    }
    game->draw = draw == 3 ? 3 : 1;
    game->history_len = 0;
    game->moves = 0;
}

int k_run(const KBoard *b, int pile)
{
    int n = b->n[pile];
    if (n == 0 || pile == K_STOCK || !k_up(b->c[pile][n - 1])) {
        return 0;
    }
    if (!k_is_tableau(pile)) {
        return 1;
    }
    int run = 1;
    while (run < n) {
        uint8_t upper = b->c[pile][n - run - 1];
        uint8_t lower = b->c[pile][n - run];
        if (!k_up(upper) || k_red(upper) == k_red(lower) || k_rank(upper) != k_rank(lower) + 1) {
            break;
        }
        run++;
    }
    return run;
}

bool k_can_drop(const KBoard *b, int from, int count, int to)
{
    if (from == to || from <= K_STOCK || from >= K_PILES || to < K_FOUND || to >= K_PILES || count < 1 ||
        count > k_run(b, from) || b->n[to] + count > K_PILE_MAX) {
        return false;
    }
    uint8_t card = b->c[from][b->n[from] - count];
    if (k_is_foundation(to)) {
        return count == 1 && k_suit(card) == to - K_FOUND && k_rank(card) == b->n[to] + 1;
    }
    if (b->n[to] == 0) {
        return k_rank(card) == 13;
    }
    uint8_t top = k_top(b, to);
    return k_up(top) && k_red(top) != k_red(card) && k_rank(top) == k_rank(card) + 1;
}

static void transfer(KBoard *b, int from, int count, int to)
{
    int start = b->n[from] - count;
    for (int i = 0; i < count; i++) {
        b->c[to][b->n[to]++] = b->c[from][start + i];
    }
    b->n[from] = (uint8_t)start;
}

static void flip_over(KBoard *b, int from, int count, int to, bool up)
{
    for (int i = 0; i < count; i++) {
        uint8_t card = b->c[from][--b->n[from]];
        b->c[to][b->n[to]++] = up ? (uint8_t)(card | K_UP) : (uint8_t)(card & ~K_UP);
    }
}

static void remember(KGame *game, KMove move)
{
    if (game->history_len == K_HISTORY) {
        for (int i = 1; i < K_HISTORY; i++) {
            game->history[i - 1] = game->history[i];
        }
        game->history_len--;
    }
    game->history[game->history_len++] = move;
    if (game->moves < 0xFFFF) {
        game->moves++;
    }
}

bool k_move(KGame *game, int from, int count, int to, KMove *done)
{
    KBoard *b = &game->b;
    if (!k_can_drop(b, from, count, to)) {
        return false;
    }
    transfer(b, from, count, to);
    KMove move = {(uint8_t)from, (uint8_t)to, (uint8_t)count, 0};
    if (k_is_tableau(from) && b->n[from] > 0 && !k_up(k_top(b, from))) {
        b->c[from][b->n[from] - 1] |= K_UP;
        move.flags = KM_FLIP;
    }
    remember(game, move);
    if (done != 0) {
        *done = move;
    }
    return true;
}

bool k_draw(KGame *game, KMove *done)
{
    KBoard *b = &game->b;
    KMove move;
    if (b->n[K_STOCK] > 0) {
        int count = b->n[K_STOCK] < game->draw ? b->n[K_STOCK] : game->draw;
        flip_over(b, K_STOCK, count, K_WASTE, true);
        move = (KMove){K_STOCK, K_WASTE, (uint8_t)count, KM_DRAW};
    } else if (b->n[K_WASTE] > 0) {
        int count = b->n[K_WASTE];
        flip_over(b, K_WASTE, count, K_STOCK, false);
        move = (KMove){K_WASTE, K_STOCK, (uint8_t)count, KM_RECYCLE};
    } else {
        return false;
    }
    remember(game, move);
    if (done != 0) {
        *done = move;
    }
    return true;
}

bool k_undo(KGame *game, KMove *undone)
{
    if (game->history_len == 0) {
        return false;
    }
    KMove move = game->history[game->history_len - 1];
    KBoard *b = &game->b;
    bool fits = move.from < K_PILES && move.to < K_PILES && move.count > 0;
    if ((move.flags & KM_DRAW) != 0) {
        fits = fits && b->n[K_WASTE] >= move.count && b->n[K_STOCK] + move.count <= K_PILE_MAX;
    } else if ((move.flags & KM_RECYCLE) != 0) {
        fits = fits && b->n[K_STOCK] >= move.count && b->n[K_WASTE] + move.count <= K_PILE_MAX;
    } else {
        fits = fits && b->n[move.to] >= move.count && b->n[move.from] + move.count <= K_PILE_MAX &&
               ((move.flags & KM_FLIP) == 0 || b->n[move.from] > 0);
    }
    if (!fits) {
        game->history_len = 0;
        return false;
    }
    game->history_len--;
    if ((move.flags & KM_DRAW) != 0) {
        flip_over(b, K_WASTE, move.count, K_STOCK, false);
    } else if ((move.flags & KM_RECYCLE) != 0) {
        flip_over(b, K_STOCK, move.count, K_WASTE, true);
    } else {
        if ((move.flags & KM_FLIP) != 0) {
            b->c[move.from][b->n[move.from] - 1] &= (uint8_t)~K_UP;
        }
        transfer(b, move.to, move.count, move.from);
    }
    if (game->moves > 0) {
        game->moves--;
    }
    if (undone != 0) {
        *undone = move;
    }
    return true;
}

bool k_won(const KBoard *b)
{
    for (int f = K_FOUND; f < K_TAB; f++) {
        if (b->n[f] != 13) {
            return false;
        }
    }
    return true;
}

int k_foundation_for(const KBoard *b, int pile)
{
    if (pile != K_WASTE && !k_is_tableau(pile)) {
        return -1;
    }
    uint8_t card = k_top(b, pile);
    if (card == 0 || !k_up(card)) {
        return -1;
    }
    int f = K_FOUND + k_suit(card);
    return k_rank(card) == b->n[f] + 1 ? f : -1;
}

bool k_next_home(const KBoard *b, int *from)
{
    int best = -1;
    int best_rank = 99;
    for (int p = K_WASTE; p < K_PILES; p++) {
        if (k_foundation_for(b, p) >= 0 && k_rank(k_top(b, p)) < best_rank) {
            best = p;
            best_rank = k_rank(k_top(b, p));
        }
    }
    if (best >= 0) {
        *from = best;
    }
    return best >= 0;
}

bool k_all_up(const KBoard *b)
{
    for (int p = K_TAB; p < K_PILES; p++) {
        for (int i = 0; i < b->n[p]; i++) {
            if (!k_up(b->c[p][i])) {
                return false;
            }
        }
    }
    return true;
}

bool k_auto_finishes(const KGame *game)
{
    if (!k_all_up(&game->b)) {
        return false;
    }
    scratch = game->b;
    KBoard *b = &scratch;
    int idle = 0;
    for (int step = 0; step < 2000; step++) {
        if (k_won(b)) {
            return true;
        }
        int from;
        if (k_next_home(b, &from)) {
            transfer(b, from, 1, k_foundation_for(b, from));
            idle = 0;
            continue;
        }
        int pool = b->n[K_STOCK] + b->n[K_WASTE];
        if (pool == 0 || ++idle > 2 * pool + 2) {
            return false;
        }
        if (b->n[K_STOCK] > 0) {
            flip_over(b, K_STOCK, b->n[K_STOCK] < game->draw ? b->n[K_STOCK] : game->draw, K_WASTE, true);
        } else {
            flip_over(b, K_WASTE, b->n[K_WASTE], K_STOCK, false);
        }
    }
    return false;
}

bool k_valid(const KGame *game)
{
    const KBoard *b = &game->b;
    uint8_t seen[64] = {0};
    int total = 0;
    if (game->draw != 1 && game->draw != 3) {
        return false;
    }
    if (game->history_len > K_HISTORY) {
        return false;
    }
    for (int p = 0; p < K_PILES; p++) {
        if (b->n[p] > K_PILE_MAX || (k_is_foundation(p) && b->n[p] > 13)) {
            return false;
        }
        for (int i = 0; i < b->n[p]; i++) {
            uint8_t card = b->c[p][i];
            int rank = k_rank(card);
            int id = k_suit(card) * 16 + rank;
            if (rank < 1 || rank > 13 || (card & 0x40) != 0 || seen[id]++ != 0) {
                return false;
            }
            if (k_is_foundation(p) && (k_suit(card) != p - K_FOUND || rank != i + 1)) {
                return false;
            }
            total++;
        }
    }
    for (int h = 0; h < game->history_len; h++) {
        if (game->history[h].from >= K_PILES || game->history[h].to >= K_PILES) {
            return false;
        }
    }
    return total == 52;
}
