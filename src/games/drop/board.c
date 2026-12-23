#include "board.h"

static const int8_t DIRECTIONS[4][2] = {{1, 0}, {0, 1}, {1, 1}, {-1, 1}};
static const int8_t PAIR_OFFSETS[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};

static bool is_colour(int value)
{
    return value >= 1 && value <= DROP_COLOURS;
}

static int at(const DropBoard *board, int col, int row)
{
    if (col < 0 || col >= DROP_COLS || row < 0 || row >= DROP_ROWS) {
        return -1;
    }
    return board->cell[row][col];
}

int drop_mark_matches(const DropBoard *board, DropMarks marks)
{
    int count = 0;
    for (int row = 0; row < DROP_ROWS; row++) {
        for (int col = 0; col < DROP_COLS; col++) {
            int colour = board->cell[row][col];
            if (!is_colour(colour)) {
                continue;
            }
            for (int d = 0; d < 4; d++) {
                int dx = DIRECTIONS[d][0];
                int dy = DIRECTIONS[d][1];
                if (at(board, col - dx, row - dy) == colour) {
                    continue;
                }
                int length = 1;
                while (at(board, col + dx * length, row + dy * length) == colour) {
                    length++;
                }
                if (length < 3) {
                    continue;
                }
                for (int i = 0; i < length; i++) {
                    uint8_t *mark = &marks[row + dy * i][col + dx * i];
                    count += *mark == 0;
                    *mark = 1;
                }
            }
        }
    }
    return count;
}

static int beat_target(const DropBoard *board, int col, int row)
{
    static const int8_t AROUND[4][2] = {{0, 1}, {-1, 0}, {1, 0}, {0, -1}};
    for (int i = 0; i < 4; i++) {
        int value = at(board, col + AROUND[i][0], row + AROUND[i][1]);
        if (is_colour(value)) {
            return value;
        }
    }
    int counts[DROP_COLOURS + 1] = {0};
    for (int r = 0; r < DROP_ROWS; r++) {
        for (int c = 0; c < DROP_COLS; c++) {
            if (is_colour(board->cell[r][c])) {
                counts[board->cell[r][c]]++;
            }
        }
    }
    int best = 0;
    for (int colour = 1; colour <= DROP_COLOURS; colour++) {
        if (counts[colour] > counts[best]) {
            best = colour;
        }
    }
    return best;
}

int drop_mark_beats(const DropBoard *board, DropMarks marks)
{
    int count = 0;
    for (int row = 0; row < DROP_ROWS; row++) {
        for (int col = 0; col < DROP_COLS; col++) {
            if (board->cell[row][col] != DROP_BEAT) {
                continue;
            }
            int target = beat_target(board, col, row);
            count += marks[row][col] == 0;
            marks[row][col] = 1;
            for (int r = 0; r < DROP_ROWS && target != 0; r++) {
                for (int c = 0; c < DROP_COLS; c++) {
                    if (board->cell[r][c] == target && marks[r][c] == 0) {
                        marks[r][c] = 1;
                        count++;
                    }
                }
            }
        }
    }
    return count;
}

int drop_clear_marked(DropBoard *board, DropMarks marks)
{
    int count = 0;
    for (int row = 0; row < DROP_ROWS; row++) {
        for (int col = 0; col < DROP_COLS; col++) {
            if (marks[row][col] != 0 && board->cell[row][col] != DROP_EMPTY) {
                board->cell[row][col] = DROP_EMPTY;
                count++;
            }
        }
    }
    return count;
}

bool drop_fall_step(DropBoard *board)
{
    bool moved = false;
    for (int row = DROP_ROWS - 2; row >= 0; row--) {
        for (int col = 0; col < DROP_COLS; col++) {
            if (board->cell[row][col] != DROP_EMPTY && board->cell[row + 1][col] == DROP_EMPTY) {
                board->cell[row + 1][col] = board->cell[row][col];
                board->cell[row][col] = DROP_EMPTY;
                moved = true;
            }
        }
    }
    return moved;
}

int drop_settle(DropBoard *board)
{
    int steps = 0;
    while (drop_fall_step(board)) {
        steps++;
    }
    return steps;
}

void drop_piece_offset(const DropPiece *piece, int index, int *dx, int *dy)
{
    if (piece->size == 3) {
        *dx = 0;
        *dy = index - 2;
    } else if (index == 0) {
        *dx = PAIR_OFFSETS[piece->turn & 3][0];
        *dy = PAIR_OFFSETS[piece->turn & 3][1];
    } else {
        *dx = 0;
        *dy = 0;
    }
}

static int floor_div(int value, int by)
{
    return value >= 0 ? value / by : -((-value + by - 1) / by);
}

bool drop_piece_fits(const DropBoard *board, const DropPiece *piece, int col, int y)
{
    for (int i = 0; i < piece->size; i++) {
        int dx;
        int dy;
        drop_piece_offset(piece, i, &dx, &dy);
        int c = col + dx;
        if (c < 0 || c >= DROP_COLS) {
            return false;
        }
        int top = y + dy * DROP_CELL;
        int first = floor_div(top, DROP_CELL);
        int last = floor_div(top + DROP_CELL - 1, DROP_CELL);
        for (int r = first; r <= last; r++) {
            if (r >= DROP_ROWS || (r >= 0 && board->cell[r][c] != DROP_EMPTY)) {
                return false;
            }
        }
    }
    return true;
}

int drop_piece_landing(const DropBoard *board, const DropPiece *piece)
{
    int y = floor_div(piece->y + DROP_CELL - 1, DROP_CELL) * DROP_CELL;
    while (drop_piece_fits(board, piece, piece->col, y + DROP_CELL)) {
        y += DROP_CELL;
    }
    return y;
}

bool drop_piece_rotate(const DropBoard *board, DropPiece *piece)
{
    if (piece->size == 3) {
        uint8_t bottom = piece->cells[2];
        piece->cells[2] = piece->cells[1];
        piece->cells[1] = piece->cells[0];
        piece->cells[0] = bottom;
        return true;
    }
    static const int8_t KICKS[4][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -DROP_CELL}};
    DropPiece turned = *piece;
    turned.turn = (uint8_t)((piece->turn + 1) & 3);
    for (int i = 0; i < 4; i++) {
        int col = piece->col + KICKS[i][0];
        int y = piece->y + KICKS[i][1];
        if (drop_piece_fits(board, &turned, col, y)) {
            turned.col = (int8_t)col;
            turned.y = (int16_t)y;
            *piece = turned;
            return true;
        }
    }
    return false;
}

bool drop_piece_lock(DropBoard *board, const DropPiece *piece)
{
    bool inside = true;
    int base = floor_div(piece->y, DROP_CELL);
    for (int i = 0; i < piece->size; i++) {
        int dx;
        int dy;
        drop_piece_offset(piece, i, &dx, &dy);
        int row = base + dy;
        int col = piece->col + dx;
        if (row < 0) {
            inside = false;
        } else if (row < DROP_ROWS && col >= 0 && col < DROP_COLS) {
            board->cell[row][col] = piece->cells[i];
        }
    }
    return inside;
}
