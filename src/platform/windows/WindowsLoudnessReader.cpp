#include "platform/windows/WindowsLoudnessReader.h"

#include "core/playback/LoudnessMeter.h"

#include <QDir>

#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>

#include <winrt/base.h>

#include <optional>
#include <span>

namespace lmp::platform::windows {

namespace {

constexpr double kLongestSeconds = 600.0;
constexpr DWORD kAudioStream = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);

// COM and Media Foundation for as long as one file is read.
class MediaSession {
public:
    MediaSession()
        : m_apartment(CoInitializeEx(nullptr, COINIT_MULTITHREADED))
        , m_started(MFStartup(MF_VERSION, MFSTARTUP_LITE))
    {
    }
    ~MediaSession()
    {
        if (SUCCEEDED(m_started)) {
            MFShutdown();
        }
        if (SUCCEEDED(m_apartment)) {
            CoUninitialize();
        }
    }
    MediaSession(const MediaSession&) = delete;
    MediaSession& operator=(const MediaSession&) = delete;

    void check() const { winrt::check_hresult(m_started); }

private:
    HRESULT m_apartment;
    HRESULT m_started;
};

// The file's first audio stream, decoded to samples from -1 to 1.
[[nodiscard]] winrt::com_ptr<IMFSourceReader> openSamples(const QString& filePath)
{
    winrt::com_ptr<IMFSourceReader> reader;
    const std::wstring native = QDir::toNativeSeparators(filePath).toStdWString();
    winrt::check_hresult(MFCreateSourceReaderFromURL(native.c_str(), nullptr, reader.put()));
    winrt::check_hresult(reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE));
    winrt::check_hresult(reader->SetStreamSelection(kAudioStream, TRUE));

    winrt::com_ptr<IMFMediaType> samples;
    winrt::check_hresult(MFCreateMediaType(samples.put()));
    winrt::check_hresult(samples->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio));
    winrt::check_hresult(samples->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float));
    winrt::check_hresult(reader->SetCurrentMediaType(kAudioStream, nullptr, samples.get()));
    return reader;
}

[[nodiscard]] core::LoudnessMeter meterFor(IMFSourceReader& reader)
{
    winrt::com_ptr<IMFMediaType> type;
    winrt::check_hresult(reader.GetCurrentMediaType(kAudioStream, type.put()));
    UINT32 sampleRate = 0;
    UINT32 channels = 0;
    winrt::check_hresult(type->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &sampleRate));
    winrt::check_hresult(type->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &channels));
    return core::LoudnessMeter(sampleRate, channels);
}

void addSample(core::LoudnessMeter& meter, IMFSample& sample)
{
    winrt::com_ptr<IMFMediaBuffer> buffer;
    winrt::check_hresult(sample.ConvertToContiguousBuffer(buffer.put()));
    BYTE* bytes = nullptr;
    DWORD length = 0;
    winrt::check_hresult(buffer->Lock(&bytes, nullptr, &length));
    // The buffer holds the floats asked for in openSamples().
    meter.add(std::span<const float>(reinterpret_cast<const float*>(bytes), length / sizeof(float)));
    winrt::check_hresult(buffer->Unlock());
}

[[nodiscard]] std::optional<double> measureAll(IMFSourceReader& reader, const std::stop_token& stop)
{
    core::LoudnessMeter meter = meterFor(reader);
    while (!stop.stop_requested() && meter.measuredSeconds() < kLongestSeconds) {
        DWORD flags = 0;
        winrt::com_ptr<IMFSample> sample;
        winrt::check_hresult(reader.ReadSample(kAudioStream, 0, nullptr, &flags, nullptr, sample.put()));
        if ((flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0) {
            break;
        }
        // Some files say what they hold only once they are decoded.
        if ((flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) != 0) {
            meter = meterFor(reader);
        }
        if (sample) {
            addSample(meter, *sample);
        }
    }
    return meter.loudness();
}

} // namespace

core::Result<double> WindowsLoudnessReader::measure(const QString& filePath, const std::stop_token& stop) const
{
    const MediaSession session;
    try {
        session.check();
        const std::optional<double> loudness = measureAll(*openSamples(filePath), stop);
        if (stop.stop_requested()) {
            return core::Failure::of(core::FailureKind::Cancelled);
        }
        if (!loudness) {
            return core::Failure::of(core::FailureKind::NotFound, QStringLiteral("the file holds no sound"));
        }
        return *loudness;
    } catch (const winrt::hresult_error& error) {
        return core::Failure::of(core::FailureKind::Unknown,
                                 QStringLiteral("the file could not be decoded: 0x%1")
                                     .arg(static_cast<quint32>(error.code().value), 8, 16, QLatin1Char('0')));
    }
}

} // namespace lmp::platform::windows
