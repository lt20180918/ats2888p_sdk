#include <stdint.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include "c_wav.h"

static const uint32_t RIFF = 0x52494646; //"RIFF"
static const uint32_t WAV = 0x57415645;  //"WAV"
static const uint32_t FMT = 0x666d7420;  //"fmt "
static const uint32_t DATA = 0x64617461; //"data"

void write_wav_sample(struct fs_file_t *zfp, wav_sample_t *sample)
{
    if (zfp == NULL) {
        return;
    }

    // printf("mem: %08x-%08x\n",*((int*) sample->sampleData),*(((int*) sample->sampleData)+1));
    // printf("bytes: %x\n",sample->DataSize);
    fs_seek(zfp, 0, FS_SEEK_END);
    fs_write(zfp, sample->sampleData, sample->DataSize);

    return;
}

void write_wav_header(struct fs_file_t *zfp, unsigned int channels, unsigned int samplerate,
                      unsigned int sampleBytes, unsigned int samples)
{

    if (zfp == NULL) {
        return;
    }
    samples--;

    wav_riff_t RiffHeader = {
        sys_cpu_to_be32(RIFF),
        sys_cpu_to_le32(36 + sizeof(wav_data_t) + (samples * channels * sampleBytes)),
        sys_cpu_to_be32(WAV)};

    wav_fmt_t FmtHeader = {sys_cpu_to_be32(FMT),
                           sys_cpu_to_le32(16), // we'll use PCM
                           sys_cpu_to_le16(1),  // we'll use 1 for PCM
                           sys_cpu_to_le16(channels),
                           sys_cpu_to_le32(samplerate),
                           sys_cpu_to_le32(samplerate * channels * sampleBytes),
                           sys_cpu_to_le16(channels * sampleBytes),
                           sys_cpu_to_le16(sampleBytes * 8)};

    wav_data_t DataHeader = {sys_cpu_to_be32(DATA),
                             sys_cpu_to_le32(samples * channels * sampleBytes)};

    wav_header_t WavHeader = {RiffHeader, FmtHeader, DataHeader};

    fs_write(zfp, &WavHeader, sizeof(wav_header_t));
}

int ret_read_header(int status, char *buffer)
{
    k_free(buffer);
    return status;
}

int read_wav_header(struct fs_file_t *zfp, wav_header_t *dst)
{

    if (dst == NULL) {
        return -1;
    }

    if (zfp == NULL) {
        return -2;
    }

    char *buffer = k_malloc(WAV_HEADER_SIZE);

    if (buffer == NULL) {
        return ret_read_header(-3, buffer);
    }

    fs_read(zfp, buffer, WAV_HEADER_SIZE);

    dst->Riff.ChunkID = sys_cpu_to_be32(*((uint32_t *)buffer));

    if (dst->Riff.ChunkID != RIFF) {
        return ret_read_header(-4, buffer);
    }

    dst->Riff.ChunkSize = sys_cpu_to_le32(*((uint32_t *)(buffer + 4)));
    dst->Riff.Format = sys_cpu_to_be32(*((uint32_t *)(buffer + 8)));

    if (dst->Riff.Format != WAV) {
        return ret_read_header(-5, buffer);
    }

    dst->Fmt.Subchunk1ID = sys_cpu_to_be32(*((uint32_t *)(buffer + 12)));

    if (dst->Fmt.Subchunk1ID != FMT) {
        return ret_read_header(-6, buffer);
    }

    dst->Fmt.Subchunk1Size = sys_cpu_to_le32(*((uint32_t *)(buffer + 16)));

    if (dst->Fmt.Subchunk1Size != 16) {
        return ret_read_header(-7, buffer);
    }

    dst->Fmt.AudioFormat = sys_cpu_to_le16(*((uint16_t *)(buffer + 20)));

    if (dst->Fmt.AudioFormat != 1) {
        return ret_read_header(-8, buffer);
    }

    dst->Fmt.NumChannels = sys_cpu_to_le16(*((uint16_t *)(buffer + 22)));
    dst->Fmt.SampleRate = sys_cpu_to_le32(*((uint32_t *)(buffer + 24)));
    dst->Fmt.ByteRate = sys_cpu_to_le32(*((uint32_t *)(buffer + 28)));
    dst->Fmt.BlockAlign = sys_cpu_to_le16(*((uint16_t *)(buffer + 32)));
    dst->Fmt.BitsPerSample = sys_cpu_to_le16(*((uint16_t *)(buffer + 34)));

    dst->Data.Subchunk2ID = sys_cpu_to_be32(*((uint32_t *)(buffer + 36)));

    if (dst->Data.Subchunk2ID != DATA) {
        return ret_read_header(-9, buffer);
    }

    dst->Data.Subchunk2Size = sys_cpu_to_le32(*((uint32_t *)(buffer + 40)));

    return ret_read_header(0, buffer);
}

int read_wav_samples(struct fs_file_t *zfp, unsigned int *retArr, unsigned int size,
                     unsigned int sampleBytes, unsigned int offset)
{
    int ret = 0;
    if (zfp == NULL) {
        return -1;
    }

    if (retArr == NULL) {
        return -2;
    }

    // char *buffer = k_malloc(size*(sampleBytes));
    char *buffer = (char *)retArr;

    if (buffer == NULL) {
        return -3;
    }

    ret = fs_seek(zfp, WAV_HEADER_SIZE + offset * sampleBytes, FS_SEEK_SET);
    if (ret != 0) {
        return ret;
    }
    ret = fs_read(zfp, retArr, size * (sampleBytes));

    if (ret <= 0) {
        return ret;
    }
    __ASSERT((ret % sampleBytes) == 0, "read wrong wav samples\r\n");
    return ret;
}