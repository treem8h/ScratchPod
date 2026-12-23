#include <stddef.h>

#include "lessico.h"

enum {
    DICT_HEADER = 16,
    DICT_INDEX = 27 * 4,
    SEED_HEADER = 8,
    WINDOW = 48
};

static const uint8_t LETTER_VALUES[26] = {1, 4, 2, 3, 1, 4, 4, 6, 1, 9, 9, 2, 3,
                                          2, 1, 3, 8, 2, 2, 2, 3, 4, 9, 9, 9, 6};
static const uint8_t LENGTH_BONUS[8] = {0, 0, 0, 0, 2, 5, 9, 15};

static uint8_t window[WINDOW * LX_RECORD];

static uint32_t read_u32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 |
           (uint32_t)bytes[3] << 24;
}

static int letter_at(uint64_t key, int position)
{
    return (int)((key >> (35 - 5 * position)) & 31u);
}

uint64_t lx_encode(const char *word)
{
    uint64_t key = 0;
    int length = 0;
    for (; word[length] != '\0'; length++) {
        char c = word[length];
        if (c >= 'a' && c <= 'z') {
            c = (char)(c - 'a' + 'A');
        }
        if (length >= 8 || c < 'A' || c > 'Z') {
            return 0;
        }
        key |= (uint64_t)(c - 'A' + 1) << (35 - 5 * length);
    }
    return key;
}

int lx_decode(uint64_t key, char *text)
{
    int length = 0;
    while (length < 8 && letter_at(key, length) != 0) {
        text[length] = (char)('A' + letter_at(key, length) - 1);
        length++;
    }
    text[length] = '\0';
    return length;
}

int lx_key_length(uint64_t key)
{
    int length = 0;
    while (length < 8 && letter_at(key, length) != 0) {
        length++;
    }
    return length;
}

uint64_t lx_key_from_record(const uint8_t *record)
{
    uint64_t key = 0;
    for (int i = 0; i < LX_RECORD; i++) {
        key = key << 8 | record[i];
    }
    return key;
}

int lx_letter_value(char letter)
{
    return letter >= 'A' && letter <= 'Z' ? LETTER_VALUES[letter - 'A'] : 0;
}

uint32_t lx_word_score(uint64_t key)
{
    int length = lx_key_length(key);
    if (length < LX_MIN) {
        return 0;
    }
    uint32_t score = LENGTH_BONUS[length > 7 ? 7 : length];
    for (int i = 0; i < length; i++) {
        score += LETTER_VALUES[letter_at(key, i) - 1];
    }
    return score;
}

bool lx_dict_open(LxDict *dict, const char *name)
{
    uint8_t header[DICT_HEADER + DICT_INDEX];
    *dict = (LxDict){0};
    if (!gs_read(name, 0, header, sizeof header) || header[0] != 'P' || header[1] != 'I' ||
        header[2] != 'G' || header[3] != 'D') {
        return false;
    }
    dict->count = read_u32(&header[4]);
    dict->base = read_u32(&header[8]);
    for (int i = 0; i < 27; i++) {
        dict->starts[i] = read_u32(&header[DICT_HEADER + 4 * i]);
        if (dict->starts[i] > dict->count || (i > 0 && dict->starts[i] < dict->starts[i - 1])) {
            return false;
        }
    }
    dict->ready = dict->starts[26] == dict->count && dict->base == DICT_HEADER + DICT_INDEX;
    return dict->ready;
}

static bool read_records(LxDict *dict, const char *name, uint32_t first, uint32_t count,
                         uint8_t *bytes)
{
    dict->reads++;
    return gs_read(name, dict->base + first * LX_RECORD, bytes, count * LX_RECORD);
}

LxResult lx_dict_find(LxDict *dict, const char *name, uint64_t key)
{
    if (!dict->ready) {
        return LX_NO_DICTIONARY;
    }
    if (lx_key_length(key) < LX_MIN) {
        return LX_SHORT;
    }
    int first = letter_at(key, 0) - 1;
    uint32_t low = dict->starts[first];
    uint32_t high = dict->starts[first + 1];
    while (high - low > WINDOW) {
        uint32_t middle = low + (high - low) / 2;
        uint8_t record[LX_RECORD];
        if (!read_records(dict, name, middle, 1, record)) {
            return LX_NO_DICTIONARY;
        }
        uint64_t probe = lx_key_from_record(record);
        if (probe == key) {
            return LX_OK;
        }
        if (probe < key) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    if (high > low && !read_records(dict, name, low, high - low, window)) {
        return LX_NO_DICTIONARY;
    }
    for (uint32_t i = 0; i < high - low; i++) {
        if (lx_key_from_record(&window[i * LX_RECORD]) == key) {
            return LX_OK;
        }
    }
    return LX_UNKNOWN;
}

uint32_t lx_seed_count(const char *name)
{
    uint8_t header[SEED_HEADER];
    if (!gs_read(name, 0, header, sizeof header) || header[0] != 'P' || header[1] != 'I' ||
        header[2] != 'G' || header[3] != 'S') {
        return 0;
    }
    uint32_t count = read_u32(&header[4]);
    return gs_file_size(name) >= SEED_HEADER + count * LX_RECORD ? count : 0;
}

bool lx_seed_read(const char *name, uint32_t index, uint64_t *key)
{
    uint8_t record[LX_RECORD];
    if (!gs_read(name, SEED_HEADER + index * LX_RECORD, record, sizeof record)) {
        return false;
    }
    *key = lx_key_from_record(record);
    return lx_key_length(*key) == LX_RACK;
}

static uint32_t mix(uint32_t value)
{
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    value ^= value >> 16;
    return value;
}

uint32_t lx_daily_index(uint32_t day, uint32_t count)
{
    return count == 0 ? 0 : mix(day * 2654435761u + 0x50475231u) % count;
}

void lx_round_begin(LxRound *round, uint64_t secret, uint32_t shuffle_seed)
{
    *round = (LxRound){.secret = secret};
    char text[9];
    lx_decode(secret, text);
    uint32_t state = mix(shuffle_seed) | 1u;
    for (int i = 0; i < LX_RACK; i++) {
        round->rack[i] = text[i];
    }
    for (int i = LX_RACK - 1; i > 0; i--) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        int j = (int)(state % (uint32_t)(i + 1));
        char swap = round->rack[i];
        round->rack[i] = round->rack[j];
        round->rack[j] = swap;
    }
    bool same = true;
    for (int i = 0; i < LX_RACK; i++) {
        same &= round->rack[i] == text[i];
    }
    if (same) {
        char last = round->rack[LX_RACK - 1];
        for (int i = LX_RACK - 1; i > 0; i--) {
            round->rack[i] = round->rack[i - 1];
        }
        round->rack[0] = last;
    }
}

static bool rack_has_letter(const LxRound *round, int letter)
{
    for (int i = 0; i < LX_RACK; i++) {
        if (round->rack[i] - 'A' == letter) {
            return true;
        }
    }
    return false;
}

static bool formable(const uint8_t *counts, uint64_t key)
{
    uint8_t need[26] = {0};
    for (int i = 0; i < 8; i++) {
        int letter = letter_at(key, i);
        if (letter == 0) {
            return i >= LX_MIN;
        }
        if (++need[letter - 1] > counts[letter - 1]) {
            return false;
        }
    }
    return true;
}

static void add_answer(LxRound *round, uint64_t key)
{
    if (round->answer_count >= LX_MAX_ANSWERS) {
        round->answers_capped = true;
        return;
    }
    round->answers[round->answer_count++] = key;
    int length = lx_key_length(key);
    if (length > round->longest) {
        round->longest = (uint8_t)length;
    }
}

bool lx_round_scan_step(LxRound *round, LxDict *dict, const char *name, uint8_t *buffer,
                        uint32_t capacity)
{
    LxScan *scan = &round->scan;
    if (scan->done) {
        return true;
    }
    if (!dict->ready) {
        scan->done = true;
        return true;
    }
    while (scan->letter < 26 && (!rack_has_letter(round, scan->letter) ||
                                 scan->next >= dict->starts[scan->letter + 1])) {
        scan->letter++;
        scan->next = scan->letter < 26 ? dict->starts[scan->letter] : 0;
    }
    if (scan->letter >= 26) {
        scan->done = true;
        return true;
    }
    if (scan->next < dict->starts[scan->letter]) {
        scan->next = dict->starts[scan->letter];
    }
    uint32_t count = dict->starts[scan->letter + 1] - scan->next;
    if (count > capacity / LX_RECORD) {
        count = capacity / LX_RECORD;
    }
    if (count == 0 || !read_records(dict, name, scan->next, count, buffer)) {
        scan->done = true;
        return true;
    }
    uint8_t counts[26] = {0};
    for (int i = 0; i < LX_RACK; i++) {
        counts[round->rack[i] - 'A']++;
    }
    for (uint32_t i = 0; i < count; i++) {
        uint64_t key = lx_key_from_record(&buffer[i * LX_RECORD]);
        if (formable(counts, key)) {
            add_answer(round, key);
        }
    }
    scan->next += count;
    return false;
}

bool lx_round_has_found(const LxRound *round, uint64_t key)
{
    for (int i = 0; i < round->found_count; i++) {
        if (round->found[i] == key) {
            return true;
        }
    }
    return false;
}

LxResult lx_round_submit(LxRound *round, LxDict *dict, const char *name, uint64_t key,
                         uint32_t *points)
{
    *points = 0;
    if (lx_key_length(key) < LX_MIN) {
        return LX_SHORT;
    }
    if (lx_round_has_found(round, key)) {
        return LX_ALREADY;
    }
    LxResult result = lx_dict_find(dict, name, key);
    if (result != LX_OK) {
        return result;
    }
    *points = lx_word_score(key);
    if (key == round->secret && !round->secret_found) {
        round->secret_found = true;
        *points += LX_SECRET_BONUS;
    }
    if (round->found_count < LX_MAX_FOUND) {
        round->found[round->found_count++] = key;
    }
    round->score += *points;
    return LX_OK;
}

bool lx_word_uses(const LxWord *word, uint8_t tile)
{
    for (int i = 0; i < word->length; i++) {
        if (word->tiles[i] == tile) {
            return true;
        }
    }
    return false;
}

bool lx_word_add(LxWord *word, uint8_t tile)
{
    if (tile >= LX_RACK || word->length >= LX_RACK || lx_word_uses(word, tile)) {
        return false;
    }
    word->tiles[word->length++] = tile;
    return true;
}

bool lx_word_back(LxWord *word)
{
    if (word->length == 0) {
        return false;
    }
    word->length--;
    return true;
}

uint64_t lx_word_key(const LxWord *word, const char *rack)
{
    char text[LX_RACK + 1];
    for (int i = 0; i < word->length; i++) {
        text[i] = rack[word->tiles[i]];
    }
    text[word->length] = '\0';
    return lx_encode(text);
}

int lx_ring_step(const LxWord *word, int selected, int direction)
{
    for (int step = 1; step <= LX_RACK; step++) {
        int tile = ((selected + direction * step) % LX_RACK + LX_RACK) % LX_RACK;
        if (!lx_word_uses(word, (uint8_t)tile)) {
            return tile;
        }
    }
    return selected;
}

static int32_t floor_div(int32_t a, int32_t b)
{
    return (a >= 0 ? a : a - b + 1) / b;
}

uint32_t lx_days_from_date(int year, int month, int day)
{
    int32_t y = year - (month <= 2);
    int32_t era = floor_div(y, 400);
    int32_t yoe = y - era * 400;
    int32_t mp = (month + 9) % 12;
    int32_t doy = (153 * mp + 2) / 5 + day - 1;
    int32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (uint32_t)(era * 146097 + doe - 730425);
}

void lx_date_from_days(uint32_t days, int *year, int *month, int *day)
{
    int32_t z = (int32_t)days + 730425;
    int32_t era = floor_div(z, 146097);
    int32_t doe = z - era * 146097;
    int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int32_t mp = (5 * doy + 2) / 153;
    *day = doy - (153 * mp + 2) / 5 + 1;
    *month = mp < 10 ? mp + 3 : mp - 9;
    *year = yoe + era * 400 + (*month <= 2);
}
