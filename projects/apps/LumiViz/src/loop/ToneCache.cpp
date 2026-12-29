/**
 * @file ToneCache.cpp
 * @brief Loop: one cache per tone for the whole program (stage 29b)
 */

#include "loop/ToneCache.hpp"

#include "loop/Soundboard.hpp"
#include "loop/Sample.hpp"
#include "shape/Contour.hpp"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSettings>

#include <algorithm>
#include <chrono>
#include <future>
#include <utility>

namespace lumi::loop
{

namespace
{

constexpr char kLimitSetting[] = "loop/soundMemoryMB";

/// Place, size and modification time of a file — as `sampleData` compares them.
QByteArray fileRevision(const QString& file)
{
    const QFileInfo info(file);
    if (file.isEmpty() || !info.isFile()) return QByteArrayLiteral("-");
    return QDir::cleanPath(info.absoluteFilePath()).toUtf8() + '|' + QByteArray::number(info.size()) + '|' +
           QByteArray::number(info.lastModified().toMSecsSinceEpoch());
}

}  // namespace

std::shared_ptr<const Sound> ToneCache::fetch(const QString& key)
{
    const std::lock_guard<std::mutex> support(m_lock);
    const auto place = m_places.find(key);
    if (place == m_places.end())
    {
        // FZ9 a: evicted at the limit but still held (by the loop player, a job)
        const auto held = m_held.find(key);
        if (held == m_held.end()) return nullptr;
        std::shared_ptr<const Sound> sound = held->second.lock();
        if (sound == nullptr)
        {
            m_held.erase(held);
            return nullptr;
        }
        ++m_status.matches;
        return sound;
    }
    m_recentOrder.splice(m_recentOrder.begin(), m_recentOrder, place->second);  // just used: to the front
    ++m_status.matches;
    return place->second->sound;
}

void ToneCache::store(const QString& key, std::shared_ptr<const Sound> sound, double computeTimeMs)
{
    if (sound == nullptr) return;
    const std::size_t bytes = sound->data.size() * sizeof(float);
    const std::lock_guard<std::mutex> support(m_lock);
    if (const auto place = m_places.find(key); place != m_places.end())
    {
        m_status.bytes -= place->second->bytes;
        m_recentOrder.erase(place->second);
        m_places.erase(place);
    }
    m_held[key] = sound;
    m_times[key] = computeTimeMs;
    m_recentOrder.push_front({key, std::move(sound), bytes, computeTimeMs});
    m_places[key] = m_recentOrder.begin();
    m_status.bytes += bytes;
    ++m_status.stored;
    enforceLimit();
    // FZ9 a: remove released tones from the list of the held ones when it is considerably longer than the cache
    if (m_held.size() > 2 * m_places.size() + 1024)
        std::erase_if(m_held, [](const auto& entry) { return entry.second.expired(); });
}

std::optional<double> ToneCache::computeTimeMs(const QString& key) const
{
    const std::lock_guard<std::mutex> support(m_lock);
    const auto place = m_times.find(key);
    if (place == m_times.end()) return std::nullopt;
    return place->second;
}

void ToneCache::setLimit(std::size_t bytes)
{
    const std::lock_guard<std::mutex> support(m_lock);
    m_limit = bytes;
    enforceLimit();
}

std::size_t ToneCache::limit() const
{
    const std::lock_guard<std::mutex> support(m_lock);
    return m_limit;
}

ToneCacheStatus ToneCache::status() const
{
    const std::lock_guard<std::mutex> support(m_lock);
    ToneCacheStatus status = m_status;
    status.tones = m_recentOrder.size();
    return status;
}

void ToneCache::clear()
{
    const std::lock_guard<std::mutex> support(m_lock);
    m_recentOrder.clear();
    m_places.clear();
    m_times.clear();
    m_held.clear();
    m_status = {};
}

void ToneCache::enforceLimit()
{
    // at the back the least recently used one; the one just stored is evicted too if it alone
    // exceeds the limit — whoever stored it still holds it
    while (m_status.bytes > m_limit && !m_recentOrder.empty())
    {
        const Entry& last = m_recentOrder.back();
        m_status.bytes -= last.bytes;
        m_places.erase(last.key);
        m_recentOrder.pop_back();
        ++m_status.discarded;
    }
}

ToneCache& toneCache()
{
    static ToneCache one;
    return one;
}

std::shared_ptr<const Sound> computeOnce(const QString& key, const std::function<Sound()>& compute, const std::function<bool()>& valid)
{
    static std::mutex guard;
    static std::map<QString, std::shared_future<std::shared_ptr<const Sound>>> running;
    std::promise<std::shared_ptr<const Sound>> promised;
    {
        std::unique_lock<std::mutex> lock(guard);
        if (const auto place = running.find(key); place != running.end())
        {
            const std::shared_future<std::shared_ptr<const Sound>> pending = place->second;
            lock.unlock();
            return pending.get();
        }
        running.emplace(key, promised.get_future().share());
    }
    std::shared_ptr<const Sound> sound;
    try
    {
        const auto start = std::chrono::steady_clock::now();
        sound = std::make_shared<const Sound>(compute());
        if (!valid || valid())
            toneCache().store(key, sound, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    catch (...)
    {
        {
            const std::lock_guard<std::mutex> lock(guard);
            running.erase(key);
        }
        promised.set_exception(std::current_exception());
        throw;
    }
    {
        const std::lock_guard<std::mutex> lock(guard);
        running.erase(key);
    }
    promised.set_value(sound);
    return sound;
}

int rememberedToneCacheLimitMb()
{
    constexpr int defaultValue = static_cast<int>(kToneCacheDefaultBytes >> 20);
    const int mb = QSettings().value(QLatin1String(kLimitSetting), defaultValue).toInt();
    return std::clamp(mb, kToneCacheMinMb, kToneCacheMaxMb);
}

void rememberToneCacheLimitMb(int mb)
{
    mb = std::clamp(mb, kToneCacheMinMb, kToneCacheMaxMb);
    QSettings settings;
    if (mb == static_cast<int>(kToneCacheDefaultBytes >> 20))
        settings.remove(QLatin1String(kLimitSetting));
    else
        settings.setValue(QLatin1String(kLimitSetting), mb);
    toneCache().setLimit(static_cast<std::size_t>(mb) << 20);
}

QByteArray instrumentFingerprint(const Instrument& instrument)
{
    QCryptographicHash hash(QCryptographicHash::Sha1);
    hash.addData(QJsonDocument(asJson(instrument)).toJson(QJsonDocument::Compact));
    for (const Layer& layer : instrument.layers)
    {
        // 34k-7e (GZ7 a): the body of a core layer, from the content of its file
        if (isCoreLayer(layer) && !layer.bodyRef.isEmpty())
        {
            hash.addData(QByteArrayView("|body|"));
            for (const QString& body : bodiesOf(layer))
                if (const std::shared_ptr<const SoundboardInSound> noiseFloor = soundboardOf(body)) hash.addData(noiseFloor->fingerprint.toLatin1());
        }
        if (layer.oscillation == Oscillation::Sample)
        {
            hash.addData(QByteArrayView("|sample|"));
            hash.addData(fileRevision(sampleFile(layer.sample)));
        }
        else if (layer.oscillation == Oscillation::Shape)
        {
            hash.addData(QByteArrayView("|shape|"));
            shape::Drawing drawing;
            if (shape::getDrawing(layer.shape, drawing))
                hash.addData(QJsonDocument(shape::asJson(drawing)).toJson(QJsonDocument::Compact));
        }
    }
    return hash.result().toHex();
}

QString toneKey(const QString& toneName, int rate, const QByteArray& fingerprint)
{
    return toneName + QLatin1Char('|') + QString::number(rate) + QLatin1Char('|') + QString::fromLatin1(fingerprint);
}

QString soundKey(const QString& soundName, const QString& file, int rate)
{
    return soundName + QLatin1Char('|') + QString::number(rate) + QLatin1Char('|') + QString::fromUtf8(fileRevision(file));
}

}  // namespace lumi::loop
