/**
 * @file ZipArchive.cpp
 * @brief Write and read a zip via miniz (Datenablage_Konzept.md, A4)
 */

#include "core/ZipArchive.hpp"

#include <miniz.h>

#include <QCoreApplication>
#include <QFile>
#include <QSaveFile>

namespace lumi::core
{

namespace
{

void set(QString* errorText, const QString& text)
{
    if (errorText != nullptr) *errorText = text;
}

QString reason(mz_zip_archive& zip)
{
    return QString::fromLatin1(mz_zip_get_error_string(mz_zip_get_last_error(&zip)));
}

}  // namespace

QByteArray asZip(const std::vector<ZipEntry>& entries, QString* errorText)
{
    set(errorText, QString());
    mz_zip_archive zip;
    mz_zip_zero_struct(&zip);
    if (mz_zip_writer_init_heap(&zip, 0, 64 * 1024) == MZ_FALSE)
    {
        set(errorText, QCoreApplication::translate("lumi::core", "Could not start the archive: %1").arg(reason(zip)));
        return {};
    }
    for (const ZipEntry& entry : entries)
    {
        const QByteArray name = entry.name.toUtf8();
        MZ_TIME_T time = static_cast<MZ_TIME_T>(
            (entry.changed.isValid() ? entry.changed : QDateTime::currentDateTime()).toSecsSinceEpoch());
        // an empty entry needs a pointer nevertheless
        const char* data = entry.data.isEmpty() ? "" : entry.data.constData();
        if (mz_zip_writer_add_mem_ex_v2(&zip, name.constData(), data, static_cast<size_t>(entry.data.size()),
                                        nullptr, 0, static_cast<mz_uint>(MZ_DEFAULT_LEVEL), 0, 0, &time, nullptr, 0,
                                        nullptr, 0) == MZ_FALSE)
        {
            set(errorText, QCoreApplication::translate("lumi::core", "Could not add '%1': %2").arg(entry.name, reason(zip)));
            mz_zip_writer_end(&zip);
            return {};
        }
    }
    void* buffer = nullptr;
    size_t size = 0;
    if (mz_zip_writer_finalize_heap_archive(&zip, &buffer, &size) == MZ_FALSE)
    {
        set(errorText, QCoreApplication::translate("lumi::core", "Could not finish the archive: %1").arg(reason(zip)));
        mz_zip_writer_end(&zip);
        return {};
    }
    QByteArray out;
    if (static_cast<qint64>(size) <= kZipMaxBytes)
        out = QByteArray(static_cast<const char*>(buffer), static_cast<qsizetype>(size));
    else
        set(errorText, QCoreApplication::translate("lumi::core", "The archive would be larger than %1 MB").arg(kZipMaxBytes / (1024 * 1024)));
    mz_free(buffer);
    mz_zip_writer_end(&zip);
    return out;
}

bool fromZip(const QByteArray& zip, std::vector<ZipEntry>& entries, QString* errorText)
{
    set(errorText, QString());
    mz_zip_archive archive;
    mz_zip_zero_struct(&archive);
    if (mz_zip_reader_init_mem(&archive, zip.constData(), static_cast<size_t>(zip.size()), 0) == MZ_FALSE)
    {
        set(errorText, QCoreApplication::translate("lumi::core", "Not a readable zip archive: %1").arg(reason(archive)));
        return false;
    }
    std::vector<ZipEntry> loaded;
    const mz_uint count = mz_zip_reader_get_num_files(&archive);
    loaded.reserve(count);
    qint64 sum = 0;
    for (mz_uint i = 0; i < count; ++i)
    {
        mz_zip_archive_file_stat fileStat;
        if (mz_zip_reader_file_stat(&archive, i, &fileStat) == MZ_FALSE)
        {
            set(errorText, QCoreApplication::translate("lumi::core", "Could not read entry %1: %2").arg(i).arg(reason(archive)));
            mz_zip_reader_end(&archive);
            return false;
        }
        if (fileStat.m_is_directory != MZ_FALSE) continue;
        // the size is in the directory of the archive — do not trust it blindly
        sum += static_cast<qint64>(fileStat.m_uncomp_size);
        if (fileStat.m_uncomp_size > static_cast<mz_uint64>(kZipMaxBytes) || sum > kZipMaxBytes)
        {
            set(errorText,
                  QCoreApplication::translate("lumi::core", "The archive unpacks to more than %1 MB").arg(kZipMaxBytes / (1024 * 1024)));
            mz_zip_reader_end(&archive);
            return false;
        }
        ZipEntry entry;
        entry.name = QString::fromUtf8(fileStat.m_filename);
        entry.changed = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(fileStat.m_time));
        entry.data.resize(static_cast<qsizetype>(fileStat.m_uncomp_size));
        if (fileStat.m_uncomp_size > 0 &&
            mz_zip_reader_extract_to_mem(&archive, i, entry.data.data(), static_cast<size_t>(entry.data.size()),
                                         0) == MZ_FALSE)
        {
            set(errorText, QCoreApplication::translate("lumi::core", "Could not unpack '%1': %2").arg(entry.name, reason(archive)));
            mz_zip_reader_end(&archive);
            return false;
        }
        loaded.push_back(std::move(entry));
    }
    mz_zip_reader_end(&archive);
    entries = std::move(loaded);
    return true;
}

bool writeZip(const QString& filePath, const std::vector<ZipEntry>& entries, QString* errorText)
{
    const QByteArray zip = asZip(entries, errorText);
    if (zip.isEmpty()) return false;
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly) || file.write(zip) != zip.size() || !file.commit())
    {
        set(errorText, QCoreApplication::translate("lumi::core", "Could not write '%1': %2").arg(filePath, file.errorString()));
        return false;
    }
    return true;
}

bool readZip(const QString& filePath, std::vector<ZipEntry>& entries, QString* errorText)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
    {
        set(errorText, QCoreApplication::translate("lumi::core", "Could not open '%1': %2").arg(filePath, file.errorString()));
        return false;
    }
    if (file.size() > kZipMaxBytes)
    {
        set(errorText, QCoreApplication::translate("lumi::core", "'%1' is larger than %2 MB").arg(filePath).arg(kZipMaxBytes / (1024 * 1024)));
        return false;
    }
    return fromZip(file.readAll(), entries, errorText);
}

}  // namespace lumi::core
