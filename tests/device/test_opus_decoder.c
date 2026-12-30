#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "device/opus_decoder.h"
#include "device/opus_probe.h"
#include "opus.h"

typedef struct Fixture {
    uint8_t *bytes;
    uint32_t size;
    uint32_t limit;
} Fixture;

static Fixture fixture;

static void load(const char *rel_path)
{
    free(fixture.bytes);
    fixture = (Fixture){NULL, 0, 0};
    char path[256];
    snprintf(path, sizeof path, "%s/%s", ECHO_FIXTURE_DIR, rel_path);
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return;
    }
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    fixture.bytes = malloc((size_t)size);
    if (fixture.bytes != NULL && fread(fixture.bytes, 1, (size_t)size, file) == (size_t)size) {
        fixture.size = (uint32_t)size;
        fixture.limit = (uint32_t)size;
    }
    fclose(file);
}

static bool read_fixture(void *context, uint32_t offset, void *destination, uint32_t length)
{
    (void)context;
    uint32_t effective_limit = fixture.limit < fixture.size ? fixture.limit : fixture.size;
    if (offset > effective_limit || length > effective_limit - offset) {
        return false;
    }
    memcpy(destination, fixture.bytes + offset, length);
    return true;
}

static void decode_stereo_to_completion(void)
{
    load("opus/stereo.opus");
    CHECK(fixture.size > 0);
    FlacInput input = {.read = read_fixture, .context = NULL, .size = fixture.size};
    OpusStream stream;
    CHECK(opus_probe(input, &stream));

    OpusDecoderContext decoder;
    opus_decoder_start(&decoder, input, stream.channels, stream.sample_rate);

    uint32_t total_decoded = 0;
    uint32_t frames_count = 0;
    for (;;) {
        OpusResult res = opus_decoder_step(&decoder);
        if (res == OPUS_FINISHED) {
            break;
        }
        CHECK_EQUAL((int)OPUS_DECODED, (int)res);
        uint32_t samples = opus_decoder_samples(&decoder);
        CHECK(samples > 0);
        total_decoded += samples;
        frames_count++;
    }
    CHECK(frames_count > 10);
    CHECK(total_decoded > 40000);
}

static void decode_mono_to_completion(void)
{
    load("opus/mono.opus");
    CHECK(fixture.size > 0);
    FlacInput input = {.read = read_fixture, .context = NULL, .size = fixture.size};
    OpusStream stream;
    CHECK(opus_probe(input, &stream));
    CHECK_EQUAL(1, stream.channels);

    OpusDecoderContext decoder;
    opus_decoder_start(&decoder, input, stream.channels, stream.sample_rate);

    uint32_t total_decoded = 0;
    for (;;) {
        OpusResult res = opus_decoder_step(&decoder);
        if (res == OPUS_FINISHED) {
            break;
        }
        CHECK_EQUAL((int)OPUS_DECODED, (int)res);
        total_decoded += opus_decoder_samples(&decoder);
    }
    CHECK(total_decoded > 40000);
}

static void buffer_refill_during_packet_assembly(void)
{
    load("opus/stereo.opus");
    CHECK(fixture.size > 0);
    FlacInput input = {.read = read_fixture, .context = NULL, .size = fixture.size};
    OpusStream stream;
    CHECK(opus_probe(input, &stream));

    OpusDecoderContext decoder;
    opus_decoder_start(&decoder, input, stream.channels, stream.sample_rate);

    fixture.limit = 100;
    uint32_t starved_count = 0;
    uint32_t total_decoded = 0;

    while (fixture.limit < fixture.size) {
        OpusResult res = opus_decoder_step(&decoder);
        if (res == OPUS_STARVED) {
            starved_count++;
            fixture.limit += 150;
            if (fixture.limit > fixture.size) {
                fixture.limit = fixture.size;
            }
            continue;
        }
        if (res == OPUS_FINISHED) {
            break;
        }
        CHECK_EQUAL((int)OPUS_DECODED, (int)res);
        total_decoded += opus_decoder_samples(&decoder);
    }
    while (opus_decoder_step(&decoder) == OPUS_DECODED) {
        total_decoded += opus_decoder_samples(&decoder);
    }
    CHECK(starved_count > 5);
    CHECK(total_decoded > 40000);
}

static uint32_t next_packet(uint32_t *page, uint32_t *segment, uint8_t *packet)
{
    uint32_t length = 0;
    while (*page + 27 <= fixture.size) {
        const uint8_t *header = fixture.bytes + *page;
        uint32_t count = header[26];
        uint32_t body = *page + 27 + count;
        for (uint32_t i = 0; i < *segment; i++) {
            body += header[27 + i];
        }
        while (*segment < count) {
            uint32_t part = header[27 + *segment];
            memcpy(packet + length, fixture.bytes + body, part);
            length += part;
            body += part;
            (*segment)++;
            if (part < 255) {
                return length;
            }
        }
        uint32_t page_bytes = 27 + count;
        for (uint32_t i = 0; i < count; i++) {
            page_bytes += header[27 + i];
        }
        *page += page_bytes;
        *segment = 0;
    }
    return 0;
}

static void first_packet_matches_a_reference_decode(const char *path)
{
    load(path);
    CHECK(fixture.size > 0);
    FlacInput input = {.read = read_fixture, .context = NULL, .size = fixture.size};
    OpusStream stream;
    CHECK(opus_probe(input, &stream));
    static OpusDecoderContext decoder;
    opus_decoder_start(&decoder, input, stream.channels, stream.sample_rate);

    static uint8_t packet[65536];
    static int16_t reference[OPUS_MAX_FRAME_SAMPLES * 2];
    uint32_t page = 0;
    uint32_t segment = 0;
    uint32_t length = next_packet(&page, &segment, packet);
    CHECK(length >= 19 && memcmp(packet, "OpusHead", 8) == 0);
    uint8_t channels = packet[9];
    uint32_t skip = (uint32_t)packet[10] | (uint32_t)packet[11] << 8;
    CHECK(skip > 0);
    CHECK(next_packet(&page, &segment, packet) > 0);
    int error = 0;
    OpusDecoder *ref = opus_decoder_create(48000, channels, &error);
    CHECK(ref != NULL);
    uint32_t checked = 0;
    while (checked < 3 && (length = next_packet(&page, &segment, packet)) > 0) {
        int got = opus_decode(ref, packet, (opus_int32)length, reference, OPUS_MAX_FRAME_SAMPLES, 0);
        CHECK(got > 0);
        if ((uint32_t)got <= skip) {
            skip -= (uint32_t)got;
            continue;
        }
        CHECK_EQUAL((int)OPUS_DECODED, (int)opus_decoder_step(&decoder));
        uint32_t samples = (uint32_t)got - skip;
        CHECK_EQUAL((int)samples, (int)opus_decoder_samples(&decoder));
        const int32_t *left = opus_decoder_channel(&decoder, 0);
        const int32_t *right = opus_decoder_channel(&decoder, 1);
        uint32_t wrong = 0;
        for (uint32_t i = 0; i < samples; i++) {
            int16_t l = reference[(skip + i) * channels];
            int16_t r = reference[(skip + i) * channels + (channels - 1)];
            wrong += left[i] != l || right[i] != r;
        }
        CHECK_EQUAL(0, (int)wrong);
        skip = 0;
        checked++;
    }
    CHECK_EQUAL(3, (int)checked);
    opus_decoder_destroy(ref);
}

static void stereo_first_packets_match_a_reference_decode(void)
{
    first_packet_matches_a_reference_decode("opus/stereo.opus");
}

static void mono_first_packets_match_a_reference_decode(void)
{
    first_packet_matches_a_reference_decode("opus/mono.opus");
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(stereo_first_packets_match_a_reference_decode),
        TEST_CASE(mono_first_packets_match_a_reference_decode),
        TEST_CASE(decode_stereo_to_completion),
        TEST_CASE(decode_mono_to_completion),
        TEST_CASE(buffer_refill_during_packet_assembly),
    };
    int result = test_run_all(cases, TEST_CASE_COUNT(cases));
    free(fixture.bytes);
    return result;
}
