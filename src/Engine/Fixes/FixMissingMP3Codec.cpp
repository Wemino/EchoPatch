#pragma once

#include "../../Globals.cpp"

#include <mmreg.h>
#include <msacm.h>
#include <msacmdrv.h>

#define MINIMP3_ONLY_MP3
#define MINIMP3_ONLY_SIMD
#define MINIMP3_FLOAT_OUTPUT
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"

HMODULE(WINAPI* ori_LoadLibraryA)(LPCSTR) = nullptr;

static constexpr DWORD INPUT_SIZE = 0x1000;
static constexpr DWORD SYNC_FRAME_COUNT = 11;

static constexpr BYTE SILENT_FRAME_HEADER[] = { 0xFF, 0xFB, 0x50, 0xC4 };
static constexpr int SILENT_FRAME_SIZE = 208;
static constexpr int SILENT_FRAME_COUNT = 4;

struct MP3Stream
{
    mp3dec_t decoder = {};
    int channels = 0;
    DWORD sampleRate = 0;
    DWORD sourceFrameBytes = 0;
    DWORD outputFrameBytes = 0;
    DWORD syncedFrames = 0;
    DWORD inputBytes = 0;
    BYTE input[INPUT_SIZE] = {};
};

// ===========================
// FixMissingMP3Codec
// ===========================

static bool IsMP3Format(const WAVEFORMATEX* format)
{
    return format->wFormatTag == WAVE_FORMAT_MPEGLAYER3 && (format->nChannels == 1 || format->nChannels == 2) && format->nSamplesPerSec >= 8000 && format->nSamplesPerSec <= 48000;
}

static DWORD GetFrameSize(const MP3Stream* stream, const BYTE* header)
{
    // Layer III is 1 in the layer bits, a free format frame has no size in its header
    if (!hdr_valid(header) || HDR_GET_LAYER(header) != 1 || HDR_IS_FREE_FORMAT(header) || hdr_sample_rate_hz(header) != stream->sampleRate)
        return 0;

    return hdr_frame_bytes(header, 0) + hdr_padding(header);
}

static void DecodeFrame(MP3Stream* stream, const BYTE* frame, DWORD frameSize, short* output)
{
    float pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
    mp3dec_frame_info_t info;
    int samples = mp3dec_decode_frame(&stream->decoder, frame, static_cast<int>(frameSize), pcm, &info);

    // Windows codec also outputs silence for a frame whose bit reservoir is missing
    if (samples == 0 || info.channels != stream->channels)
    {
        memset(output, 0, stream->outputFrameBytes);
        return;
    }

    // Windows codec truncates toward zero
    for (DWORD i = 0; i < stream->outputFrameBytes / sizeof(short); i++)
    {
        output[i] = static_cast<short>(std::clamp(pcm[i] * 32768.0f, -32768.0f, 32767.0f));
    }
}

static void ConvertMP3(MP3Stream* stream, ACMDRVSTREAMHEADER* header)
{
    const BYTE* source = header->pbSrc;
    DWORD sourceLeft = header->cbSrcLength;
    BYTE* destination = header->pbDst;
    DWORD destinationLeft = header->cbDstLength;
    bool isOutputFull = false;

    while (!isOutputFull)
    {
        DWORD count = std::min(sourceLeft, INPUT_SIZE - stream->inputBytes);
        memcpy(stream->input + stream->inputBytes, source, count);
        stream->inputBytes += count;
        source += count;
        sourceLeft -= count;

        DWORD position = 0;
        while (stream->inputBytes - position >= HDR_SIZE)
        {
            const BYTE* frame = stream->input + position;
            DWORD available = stream->inputBytes - position;
            DWORD frameSize = GetFrameSize(stream, frame);
            bool hasNextHeader = frameSize > 0 && available >= frameSize + HDR_SIZE;
            bool isNextHeaderValid = hasNextHeader && hdr_compare(frame, frame + frameSize);

            // Windows codec keeps a frame with a wrong next header only after 11 frames in sync
            if (frameSize == 0 || (hasNextHeader && !isNextHeaderValid && stream->syncedFrames < SYNC_FRAME_COUNT))
            {
                stream->syncedFrames = 0;
                position++;
                continue;
            }

            // The next header may only be missing right after a decoded frame
            if (available < frameSize || (stream->syncedFrames == 0 && !hasNextHeader))
                break;

            if (destinationLeft < stream->outputFrameBytes)
            {
                isOutputFull = true;
                break;
            }

            DecodeFrame(stream, frame, frameSize, reinterpret_cast<short*>(destination));
            destination += stream->outputFrameBytes;
            destinationLeft -= stream->outputFrameBytes;
            position += frameSize;

            // Windows codec syncs again after a frame with a wrong next header
            stream->syncedFrames = hasNextHeader && !isNextHeaderValid ? 0 : stream->syncedFrames + 1;
        }

        stream->inputBytes -= position;
        memmove(stream->input, stream->input + position, stream->inputBytes);

        if (sourceLeft == 0) break;
    }

    header->cbSrcLengthUsed = header->cbSrcLength - sourceLeft;
    header->cbDstLengthUsed = header->cbDstLength - destinationLeft;
}

static LRESULT GetDriverDetails(ACMDRIVERDETAILSW* details)
{
    ACMDRIVERDETAILSW driver = {};
    driver.cbStruct = std::min<DWORD>(details->cbStruct, sizeof(driver));
    driver.fccType = ACMDRIVERDETAILS_FCCTYPE_AUDIOCODEC;
    driver.wMid = MM_UNMAPPED;
    driver.wPid = MM_PID_UNMAPPED;
    driver.vdwACM = MAKE_ACM_VERSION(3, 50, 0);
    driver.vdwDriver = MAKE_ACM_VERSION(1, 0, 0);
    driver.fdwSupport = ACMDRIVERDETAILS_SUPPORTF_CODEC;
    driver.cFormatTags = 2;

    memcpy(details, &driver, driver.cbStruct);
    return MMSYSERR_NOERROR;
}

static LRESULT GetFormatTagDetails(ACMFORMATTAGDETAILSW* details, DWORD fdwDetails)
{
    DWORD formatTag = WAVE_FORMAT_UNKNOWN;
    switch (fdwDetails & ACM_FORMATTAGDETAILSF_QUERYMASK)
    {
        case ACM_FORMATTAGDETAILSF_INDEX: formatTag = details->dwFormatTagIndex == 0 ? WAVE_FORMAT_PCM : details->dwFormatTagIndex == 1 ? WAVE_FORMAT_MPEGLAYER3 : WAVE_FORMAT_UNKNOWN; break;
        case ACM_FORMATTAGDETAILSF_FORMATTAG: formatTag = details->dwFormatTag; break;
    }

    if (formatTag != WAVE_FORMAT_PCM && formatTag != WAVE_FORMAT_MPEGLAYER3)
        return ACMERR_NOTPOSSIBLE;

    details->dwFormatTagIndex = formatTag == WAVE_FORMAT_PCM ? 0 : 1;
    details->dwFormatTag = formatTag;
    details->cbFormatSize = formatTag == WAVE_FORMAT_PCM ? sizeof(PCMWAVEFORMAT) : sizeof(MPEGLAYER3WAVEFORMAT);
    details->fdwSupport = ACMDRIVERDETAILS_SUPPORTF_CODEC;
    details->cStandardFormats = 0;
    details->szFormatTag[0] = L'\0';
    return MMSYSERR_NOERROR;
}

static LRESULT SuggestFormat(ACMDRVFORMATSUGGEST* suggest)
{
    const WAVEFORMATEX* source = suggest->pwfxSrc;
    WAVEFORMATEX* destination = suggest->pwfxDst;
    DWORD flags = suggest->fdwSuggest;

    if (!IsMP3Format(source) ||
        suggest->cbwfxDst < sizeof(PCMWAVEFORMAT) ||
        ((flags & ACM_FORMATSUGGESTF_WFORMATTAG) && destination->wFormatTag != WAVE_FORMAT_PCM) ||
        ((flags & ACM_FORMATSUGGESTF_NCHANNELS) && destination->nChannels != source->nChannels) ||
        ((flags & ACM_FORMATSUGGESTF_NSAMPLESPERSEC) && destination->nSamplesPerSec != source->nSamplesPerSec) ||
        ((flags & ACM_FORMATSUGGESTF_WBITSPERSAMPLE) && destination->wBitsPerSample != 16))
        return ACMERR_NOTPOSSIBLE;

    destination->wFormatTag = WAVE_FORMAT_PCM;
    destination->nChannels = source->nChannels;
    destination->nSamplesPerSec = source->nSamplesPerSec;
    destination->wBitsPerSample = 16;
    destination->nBlockAlign = destination->nChannels * sizeof(short);
    destination->nAvgBytesPerSec = destination->nSamplesPerSec * destination->nBlockAlign;
    return MMSYSERR_NOERROR;
}

static LRESULT OpenStream(ACMDRVSTREAMINSTANCE* instance)
{
    const WAVEFORMATEX* source = instance->pwfxSrc;
    const WAVEFORMATEX* destination = instance->pwfxDst;
    if (!IsMP3Format(source) ||
        destination->wFormatTag != WAVE_FORMAT_PCM ||
        destination->wBitsPerSample != 16 ||
        destination->nChannels != source->nChannels ||
        destination->nSamplesPerSec != source->nSamplesPerSec)
        return ACMERR_NOTPOSSIBLE;

    // Windows codec takes the frame size of 'acmStreamSize' from 'nAvgBytesPerSec'
    DWORD frameSamples = source->nSamplesPerSec >= 32000 ? 1152 : 576;
    DWORD sourceFrameBytes = static_cast<DWORD>(static_cast<ULONGLONG>(source->nAvgBytesPerSec) * frameSamples / source->nSamplesPerSec);
    if (sourceFrameBytes == 0)
        return ACMERR_NOTPOSSIBLE;

    if (instance->fdwOpen & ACM_STREAMOPENF_QUERY)
        return MMSYSERR_NOERROR;

    MP3Stream* stream = new (std::nothrow) MP3Stream();
    if (!stream)
        return MMSYSERR_NOMEM;

    mp3dec_init(&stream->decoder);
    stream->channels = source->nChannels;
    stream->sampleRate = source->nSamplesPerSec;
    stream->sourceFrameBytes = sourceFrameBytes;
    stream->outputFrameBytes = frameSamples * source->nChannels * sizeof(short);
    instance->dwDriver = reinterpret_cast<DWORD_PTR>(stream);
    return MMSYSERR_NOERROR;
}

static LRESULT GetStreamSize(const MP3Stream* stream, ACMDRVSTREAMSIZE* size)
{
    switch (size->fdwSize & ACM_STREAMSIZEF_QUERYMASK)
    {
        case ACM_STREAMSIZEF_SOURCE:
        {
            ULONGLONG outputBytes = (static_cast<ULONGLONG>(size->cbSrcLength) + stream->sourceFrameBytes - 1) / stream->sourceFrameBytes * stream->outputFrameBytes;
            if (outputBytes > MAXDWORD)
                return ACMERR_NOTPOSSIBLE;

            size->cbDstLength = static_cast<DWORD>(outputBytes);
            return MMSYSERR_NOERROR;
        }
        case ACM_STREAMSIZEF_DESTINATION:
            if (size->cbDstLength < stream->outputFrameBytes)
                return ACMERR_NOTPOSSIBLE;

            size->cbSrcLength = size->cbDstLength / stream->outputFrameBytes * stream->sourceFrameBytes;
            return MMSYSERR_NOERROR;
    }

    return MMSYSERR_NOTSUPPORTED;
}

extern "C" LRESULT CALLBACK MP3DriverProc(DWORD_PTR dwDriverId, HDRVR hdrvr, UINT msg, LPARAM lParam1, LPARAM lParam2)
{
    ACMDRVSTREAMINSTANCE* instance = reinterpret_cast<ACMDRVSTREAMINSTANCE*>(lParam1);
    switch (msg)
    {
        case DRV_OPEN:
            if (lParam2) reinterpret_cast<ACMDRVOPENDESCW*>(lParam2)->dwError = MMSYSERR_NOERROR;
            return 1;
        case DRV_CLOSE: return 1;
        case ACMDM_DRIVER_DETAILS: return GetDriverDetails(reinterpret_cast<ACMDRIVERDETAILSW*>(lParam1));
        case ACMDM_FORMATTAG_DETAILS: return GetFormatTagDetails(reinterpret_cast<ACMFORMATTAGDETAILSW*>(lParam1), static_cast<DWORD>(lParam2));
        case ACMDM_FORMAT_SUGGEST: return SuggestFormat(reinterpret_cast<ACMDRVFORMATSUGGEST*>(lParam1));
        case ACMDM_STREAM_OPEN: return OpenStream(instance);
        case ACMDM_STREAM_CLOSE:
            delete reinterpret_cast<MP3Stream*>(instance->dwDriver);
            return MMSYSERR_NOERROR;
        case ACMDM_STREAM_SIZE: return GetStreamSize(reinterpret_cast<MP3Stream*>(instance->dwDriver), reinterpret_cast<ACMDRVSTREAMSIZE*>(lParam2));
        case ACMDM_STREAM_CONVERT:
            ConvertMP3(reinterpret_cast<MP3Stream*>(instance->dwDriver), reinterpret_cast<ACMDRVSTREAMHEADER*>(lParam2));
            return MMSYSERR_NOERROR;
    }

    return msg < DRV_USER ? DefDriverProc(dwDriverId, hdrvr, msg, lParam1, lParam2) : MMSYSERR_NOTSUPPORTED;
}

static bool CanDecodeSilentFrames(HACMDRIVER driver)
{
    MPEGLAYER3WAVEFORMAT source = {};
    source.wfx.wFormatTag = WAVE_FORMAT_MPEGLAYER3;
    source.wfx.nChannels = 1;
    source.wfx.nSamplesPerSec = 44100;
    source.wfx.nAvgBytesPerSec = 8000;
    source.wfx.nBlockAlign = 1;
    source.wfx.cbSize = MPEGLAYER3_WFX_EXTRA_BYTES;
    source.wID = MPEGLAYER3_ID_MPEG;
    source.fdwFlags = MPEGLAYER3_FLAG_PADDING_OFF;
    source.nBlockSize = SILENT_FRAME_SIZE;
    source.nFramesPerBlock = 1;

    WAVEFORMATEX destination = {};
    destination.wFormatTag = WAVE_FORMAT_PCM;

    HACMSTREAM stream = nullptr;
    if (acmFormatSuggest(driver, &source.wfx, &destination, sizeof(destination), ACM_FORMATSUGGESTF_WFORMATTAG) != MMSYSERR_NOERROR || acmStreamOpen(&stream, driver, &source.wfx, &destination, NULL, 0, 0, 0) != MMSYSERR_NOERROR)
        return false;

    BYTE frames[SILENT_FRAME_SIZE * SILENT_FRAME_COUNT] = {};
    for (int i = 0; i < SILENT_FRAME_COUNT; i++)
    {
        memcpy(frames + i * SILENT_FRAME_SIZE, SILENT_FRAME_HEADER, sizeof(SILENT_FRAME_HEADER));
    }

    short pcm[MINIMP3_MAX_SAMPLES_PER_FRAME * SILENT_FRAME_COUNT];
    ACMSTREAMHEADER header = {};
    header.cbStruct = sizeof(header);
    header.pbSrc = frames;
    header.cbSrcLength = sizeof(frames);
    header.pbDst = reinterpret_cast<BYTE*>(pcm);
    header.cbDstLength = sizeof(pcm);

    bool isDecoded = false;
    if (acmStreamPrepareHeader(stream, &header, 0) == MMSYSERR_NOERROR)
    {
        isDecoded = acmStreamConvert(stream, &header, 0) == MMSYSERR_NOERROR && header.cbDstLengthUsed > 0;
        acmStreamUnprepareHeader(stream, &header, 0);
    }

    acmStreamClose(stream, 0);
    return isDecoded;
}

static bool IsMP3CodecWorking(HMODULE module)
{
    LPARAM driverProc = reinterpret_cast<LPARAM>(GetProcAddress(module, "DriverProc"));
    HACMDRIVERID driverId = nullptr;
    if (!driverProc || acmDriverAddA(&driverId, module, driverProc, 0, ACM_DRIVERADDF_FUNCTION) != MMSYSERR_NOERROR)
        return false;

    bool isWorking = false;
    HACMDRIVER driver = nullptr;
    if (acmDriverOpen(&driver, driverId, 0) == MMSYSERR_NOERROR)
    {
        isWorking = CanDecodeSilentFrames(driver);
        acmDriverClose(driver, 0);
    }

    acmDriverRemove(driverId, 0);
    return isWorking;
}

static HMODULE WINAPI LoadLibraryA_Hook(LPCSTR lpLibFileName)
{
    HMODULE module = ori_LoadLibraryA(lpLibFileName);
    if (!lpLibFileName || _stricmp(lpLibFileName, "L3CODECA.ACM") != 0)
        return module;

    // msacm can keep a codec that fails the test registered, so its module stays loaded
    if (module && IsMP3CodecWorking(module))
        return module;

    // 'SndDrv.dll' frees the module when 'acmDriverAddA' fails, so it gets its own reference
    HMODULE echoPatch = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCSTR>(&MP3DriverProc), &echoPatch);
    return echoPatch;
}

static void ApplyFixMissingMP3Codec()
{
    if (!FixMissingMP3Codec) return;

    HookHelper::ApplyHookAPI(L"kernel32.dll", "LoadLibraryA", &LoadLibraryA_Hook, (LPVOID*)&ori_LoadLibraryA);
}
