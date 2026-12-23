#include "device/scratch_wav.h"

enum {
    WAV_FORMAT_PCM = 1,
    WAV_FORMAT_EXTENSIBLE = 0xFFFE,
    RIFF_HEADER_BYTES = 12,
    CHUNK_HEADER_BYTES = 8,
    FORMAT_BYTES = 16
};

static uint32_t le32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 |
           (uint32_t)bytes[3] << 24;
}

static uint16_t le16(const uint8_t *bytes)
{
    return (uint16_t)(bytes[0] | bytes[1] << 8);
}

static bool same_id(const uint8_t *bytes, const char *id)
{
    return bytes[0] == (uint8_t)id[0] && bytes[1] == (uint8_t)id[1] &&
           bytes[2] == (uint8_t)id[2] && bytes[3] == (uint8_t)id[3];
}

bool scratch_wav_parse(ScratchWavRead read, void *context, uint32_t size, ScratchWav *wav)
{
    uint8_t bytes[FORMAT_BYTES];
    if (size < RIFF_HEADER_BYTES || !read(context, 0, bytes, RIFF_HEADER_BYTES) ||
        !same_id(bytes, "RIFF") || !same_id(bytes + 8, "WAVE")) {
        return false;
    }
    bool have_format = false;
    uint32_t offset = RIFF_HEADER_BYTES;
    while (offset <= size - CHUNK_HEADER_BYTES &&
           read(context, offset, bytes, CHUNK_HEADER_BYTES)) {
        uint32_t length = le32(bytes + 4);
        uint32_t body = offset + CHUNK_HEADER_BYTES;
        if (same_id(bytes, "fmt ") && length >= FORMAT_BYTES && length <= size - body &&
            read(context, body, bytes, FORMAT_BYTES)) {
            uint16_t format = le16(bytes);
            wav->channels = le16(bytes + 2);
            wav->rate = le32(bytes + 4);
            have_format = (format == WAV_FORMAT_PCM || format == WAV_FORMAT_EXTENSIBLE) &&
                          le16(bytes + 14) == 16 && (wav->channels == 1 || wav->channels == 2) &&
                          wav->rate > 0;
        } else if (same_id(bytes, "data")) {
            wav->data_offset = body;
            uint32_t left = size - body;
            wav->data_bytes = length < left ? length : left;
            return have_format;
        }
        if (length > size - body) {
            return false;
        }
        offset = body + length + (length & 1u);
    }
    return false;
}
