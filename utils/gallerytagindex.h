#pragma once

#include "tagutils.h"
#include <QHash>
#include <QSet>
#include <algorithm>

// Count an image once per normalized tag, including when both prompts contain it.
struct GalleryTagIndex {
    struct Entry {
        int positive = 0;
        int either = 0;
        QString firstPositive, firstEither;
    };
    QHash<QString, Entry> entries;

    void add(const QStringList &positive, const QStringList &negative,
             QStringList *positiveKeys = nullptr, QStringList *negativeKeys = nullptr) {
        QSet<QString> seen;
        auto collect = [&](const QStringList &tags, bool isPositive, QStringList *keys) {
            if (keys) keys->reserve(tags.size());
            for (const auto &tag : tags) {
                const QString key = TagUtils::normalizedGalleryTagKey(tag);
                if (key.isEmpty()) continue;
                if (keys) keys->append(key);
                if (key == QLatin1String("break") || seen.contains(key)) continue;
                seen.insert(key);
                auto &entry = entries[key];
                if (entry.either++ == 0) entry.firstEither = tag;
                if (isPositive && entry.positive++ == 0) entry.firstPositive = tag;
            }
            if (keys) {
                std::sort(keys->begin(), keys->end());
                keys->erase(std::unique(keys->begin(), keys->end()), keys->end());
            }
        };
        collect(positive, true, positiveKeys);
        collect(negative, false, negativeKeys);
    }
};
