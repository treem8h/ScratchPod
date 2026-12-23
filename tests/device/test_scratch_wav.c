#include <string.h>

#include "check.h"
#include "device/scratch_wav.h"

typedef struct Bytes {
    uint8_t data[96];
    uint32_t size;
    int reads;
} Bytes;

static bool read_bytes(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    Bytes *bytes = context;
    bytes->reads++;
    if (offset > bytes->size || length > bytes->size - offset) {
        return false;
    }
    memcpy(buffer, bytes->data + offset, length);
    return true;
}

static void put32(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
    at[2] = (uint8_t)(value >> 16);
    at[3] = (uint8_t)(value >> 24);
}

static Bytes make_wav(uint32_t extra_length)
{
    Bytes bytes = {.size = 0};
    uint8_t *d = bytes.data;
    memcpy(d, "RIFF", 4);
    memcpy(d + 8, "WAVE", 4);
    memcpy(d + 12, "LIST", 4);
    put32(d + 16, extra_length);
    memcpy(d + 24, "fmt ", 4);
    put32(d + 28, 16);
    d[32] = 1;
    d[34] = 1;
    put32(d + 36, 22050);
    d[46] = 16;
    memcpy(d + 48, "data", 4);
    put32(d + 52, 8);
    bytes.size = 64;
    return bytes;
}

static void a_small_wav_is_read(void)
{
    Bytes bytes = make_wav(4);
    ScratchWav wav = {0};
    CHECK(scratch_wav_parse(read_bytes, &bytes, bytes.size, &wav));
    CHECK_EQUAL(56u, wav.data_offset);
    CHECK_EQUAL(8u, wav.data_bytes);
    CHECK_EQUAL(22050u, wav.rate);
    CHECK_EQUAL(1, wav.channels);
}

static void a_wrapping_chunk_length_stops_the_walk(void)
{
    Bytes bytes = make_wav(0xFFFFFFF8u);
    ScratchWav wav = {0};
    CHECK(!scratch_wav_parse(read_bytes, &bytes, bytes.size, &wav));
    CHECK(bytes.reads < 8);
    bytes = make_wav(0xFFFFFFFFu);
    bytes.reads = 0;
    CHECK(!scratch_wav_parse(read_bytes, &bytes, bytes.size, &wav));
    CHECK(bytes.reads < 8);
}

static void a_truncated_file_is_refused(void)
{
    Bytes bytes = make_wav(4);
    ScratchWav wav = {0};
    CHECK(!scratch_wav_parse(read_bytes, &bytes, 8, &wav));
    CHECK(!scratch_wav_parse(read_bytes, &bytes, 30, &wav));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(a_small_wav_is_read),
        TEST_CASE(a_wrapping_chunk_length_stops_the_walk),
        TEST_CASE(a_truncated_file_is_refused),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
