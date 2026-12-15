/*
 * Copyright (C) 2026 Timo Könnecke <github.com/moWerk>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as
 * published by the Free Software Foundation, either version 2.1 of the
 * License, or (at your option) any later version.
 */

#include "ToneGenerator.h"

#include <QAudioFormat>
#include <QAudioDeviceInfo>
#include <QFile>
#include <QtEndian>
#include <QTimer>
#include <QDebug>
#include <QtQml>
#include <cmath>
#include <cstring>

static const int kSampleRate = 48000;
static const double kAmplitude = 0.6;
// SailfishOS: a phone speaker reproduces little below about 200 Hz, so a
// pure sine for a bass or low guitar string is inaudible (the author, Jolla C2).
// Below kRichBelow the tone gets overtones up to kRichTop, falling off as
// 1/k; the ear hears the fundamental from them (the missing fundamental),
// so the pitch is the same. Higher tones stay a pure sine.
static const double kRichBelow = 250.0;
static const double kRichTop = 4000.0;
static const int kTableSize = 4096;
// the overtone tone sounds much louder than a sine of the same peak on the
// phone speaker; this brings it closer (the author, 2026-10-17: "a tad less loud")
static const double kRichGain = 0.7;

SineDevice::SineDevice(QObject *parent)
    : QIODevice(parent)
{
}

void SineDevice::configure(int sampleRate, double frequency)
{
    m_sampleRate = sampleRate;
    m_frequency = frequency;
    m_phase = 0.0;
    m_envPos = 0;
    m_envLen = sampleRate / 100;   // 10 ms
    m_phaseState = Attack;

    const int harmonics = frequency < kRichBelow
            ? qBound(1, int(kRichTop / frequency), 100) : 1;
    m_table.resize(kTableSize);
    double peak = 0.0;
    for (int j = 0; j < kTableSize; ++j) {
        const double x = 2.0 * M_PI * j / kTableSize;
        double v = 0.0;
        for (int k = 1; k <= harmonics; ++k)
            v += std::sin(k * x) / k;
        m_table[j] = float(v);
        peak = qMax(peak, std::fabs(v));
    }
    const double gain = harmonics > 1 ? kRichGain : 1.0;
    for (int j = 0; j < kTableSize; ++j)
        m_table[j] = float(gain * m_table[j] / peak);
}

void SineDevice::beginRelease()
{
    if (m_phaseState != Done) {
        m_envPos = 0;
        m_phaseState = Release;
    }
}

qint64 SineDevice::bytesAvailable() const
{
    // A generator never runs dry. Report ~1 s so each refill can top up
    // the sink's whole ring buffer. Latency is controlled by
    // QAudioSink::setBufferSize(), not here.
    return m_sampleRate * qint64(sizeof(qint16))
           + QIODevice::bytesAvailable();
}

qint64 SineDevice::readData(char *data, qint64 maxlen)
{
    qint16 *out = reinterpret_cast<qint16 *>(data);
    const qint64 frames = maxlen / qint64(sizeof(qint16));
    // phase in table periods, 0..1
    const double step = m_frequency / m_sampleRate;

    for (qint64 i = 0; i < frames; ++i) {
        double env = 0.0;
        switch (m_phaseState) {
        case Attack:
            // raised-cosine 0 -> 1
            env = 0.5 * (1.0 - std::cos(M_PI * m_envPos / double(m_envLen)));
            if (++m_envPos >= m_envLen) m_phaseState = Sustain;
            break;
        case Sustain:
            env = 1.0;
            break;
        case Release:
            // raised-cosine 1 -> 0
            env = 0.5 * (1.0 + std::cos(M_PI * m_envPos / double(m_envLen)));
            if (++m_envPos >= m_envLen) m_phaseState = Done;
            break;
        case Done:
            env = 0.0;
            break;
        }

        // table lookup with linear interpolation
        const double pos = m_phase * kTableSize;
        const int j = int(pos) % kTableSize;
        const double frac = pos - std::floor(pos);
        const double v = m_table[j] + frac * (m_table[(j + 1) % kTableSize] - m_table[j]);
        out[i] = qint16(std::lround(kAmplitude * env * 32767.0 * v));
        m_phase += step;
        if (m_phase >= 1.0) m_phase -= 1.0;
    }
    return frames * qint64(sizeof(qint16));
}

ToneGenerator::ToneGenerator(QObject *parent)
    : QObject(parent)
{
    m_drainTimer.setSingleShot(true);
    connect(&m_drainTimer, &QTimer::timeout, this, &ToneGenerator::drainAndClose);
}

ToneGenerator::~ToneGenerator()
{
    if (m_sink) m_sink->stop();
}

void ToneGenerator::start(double frequency)
{
    m_drainTimer.stop();
    // restart cleanly on frequency change or re-trigger
    if (m_sink) {
        m_sink->stop();
        m_sink.reset();
    }

    QAudioFormat format;
    format.setSampleRate(kSampleRate);
    format.setChannelCount(1);
    // SailfishOS (Qt 5.6): sample size, type, byte order and codec instead
    // of Qt 6's setSampleFormat(Int16)
    format.setSampleSize(16);
    format.setSampleType(QAudioFormat::SignedInt);
    format.setByteOrder(QAudioFormat::LittleEndian);
    format.setCodec(QStringLiteral("audio/pcm"));

    m_device.configure(kSampleRate, frequency);
    if (!m_device.isOpen())
        m_device.open(QIODevice::ReadOnly | QIODevice::Unbuffered);

    m_sink.reset(new QAudioOutput(QAudioDeviceInfo::defaultOutputDevice(), format));
    m_sink->setBufferSize(kSampleRate / 4 * int(sizeof(qint16))); // 250ms
    m_sink->start(&m_device);
    setPlaying(true);

    // Test hook: with SFOS_SELFTEST_AUDIO set, report the stream state
    if (qEnvironmentVariableIsSet("SFOS_SELFTEST_AUDIO")) {
        QAudioOutput *sink = m_sink.data();
        QTimer::singleShot(400, this, [this, sink]() {
            if (m_sink.data() == sink)
                qDebug() << "selftest tone: state" << sink->state() << "error" << sink->error()
                         << "processed us" << sink->processedUSecs();
        });
    }
}

qint64 TickDevice::readData(char *data, qint64 maxlen)
{
    qint64 n = 0;
    if (m_pos >= 0 && m_pos < m_pcm.size()) {
        n = qMin<qint64>(maxlen, m_pcm.size() - m_pos);
        memcpy(data, m_pcm.constData() + m_pos, size_t(n));
        m_pos += int(n);
    }
    if (n < maxlen) memset(data + n, 0, size_t(maxlen - n));   // silence between ticks
    return maxlen;
}

void ToneGenerator::tick()
{
    if (m_tickPcm.isEmpty()) {
        // tick.wav: 16 bit mono PCM; skip the RIFF header up to "data"
        QFile f(QStringLiteral("/usr/share/harbour-asteroid-beatfork/qml/game/tick.wav"));
        if (!f.open(QIODevice::ReadOnly)) {
            qWarning() << "tick: cannot open" << f.fileName();
            return;
        }
        const QByteArray wav = f.readAll();
        const int data = wav.indexOf("data");
        if (data < 0 || data + 8 > wav.size()) return;
        if (wav.size() >= 28)
            m_tickRate = qFromLittleEndian<quint32>(reinterpret_cast<const uchar *>(wav.constData() + 24));
        m_tickPcm = wav.mid(data + 8);
        m_tickDevice.setPcm(m_tickPcm);
        m_tickIdle.setSingleShot(true);
        connect(&m_tickIdle, &QTimer::timeout, this, [this]() {
            // no tick for a while: close the stream so the sink can suspend
            if (m_tickSink) { m_tickSink->stop(); m_tickSink.reset(); }
            if (m_tickDevice.isOpen()) m_tickDevice.close();
        });
    }
    if (!m_tickSink) {
        QAudioFormat format;
        format.setSampleRate(m_tickRate);
        format.setChannelCount(1);
        format.setSampleSize(16);
        format.setSampleType(QAudioFormat::SignedInt);
        format.setByteOrder(QAudioFormat::LittleEndian);
        format.setCodec(QStringLiteral("audio/pcm"));
        if (!m_tickDevice.isOpen())
            m_tickDevice.open(QIODevice::ReadOnly | QIODevice::Unbuffered);
        m_tickSink.reset(new QAudioOutput(QAudioDeviceInfo::defaultOutputDevice(), format));
        m_tickSink->setBufferSize(m_tickRate / 20 * int(sizeof(qint16)));   // 50 ms
        m_tickSink->start(&m_tickDevice);
    }
    m_tickDevice.trigger();
    m_tickIdle.start(3000);   // longer than the slowest beat (40 BPM = 1.5 s)
    if (qEnvironmentVariableIsSet("SFOS_SELFTEST_AUDIO")) {
        QAudioOutput *sink = m_tickSink.data();
        QTimer::singleShot(30, this, [this, sink]() {
            if (m_tickSink.data() == sink)
                qDebug() << "selftest tick: state" << sink->state() << "error" << sink->error()
                         << "processed us" << sink->processedUSecs();
        });
    }
}

void ToneGenerator::stop()
{
    if (!m_sink) {
        setPlaying(false);
        return;
    }
    // let the release envelope (10 ms) plus the bounded sink buffer
    // (kPulseLatencyMs) play out before closing, so the tail is not truncated;
    // then release the sink so it can suspend (no held stream)
    m_device.beginRelease();
    const int bytesPerMs = kSampleRate * int(sizeof(qint16)) / 1000;
    const int ringMs  = int(m_sink->bufferSize() / bytesPerMs);
    const int marginMs = 100;
    m_drainTimer.start(ringMs + kPulseLatencyMs + 10 + marginMs);
    setPlaying(false);
}

void ToneGenerator::drainAndClose()
{
    if (m_sink) {
        m_sink->stop();
        m_sink.reset();
    }
    if (m_device.isOpen())
        m_device.close();
}

void ToneGenerator::setPlaying(bool p)
{
    if (m_playing != p) {
        m_playing = p;
        emit playingChanged();
    }
}

QObject *ToneGenerator::qmlInstance(QQmlEngine *, QJSEngine *)
{
    return new ToneGenerator();
}
