#pragma once

#include "core/modeltypes.h"

namespace GalleryMetadata {

inline constexpr int ParserVersion = 11;
void parseImage(const QString &path, UserImageInfo &info,
                bool splitOnNewline, const QStringList &filterTags);
void populateParsedModelFields(UserImageInfo &info);
QString cleanModelOrLoraBaseName(QString raw);
QStringList parseNsfwRules(const QString &rawRules);
enum class RuleMatch { Exact, Contains, Word };
bool matchesPositivePromptNsfwRules(const QString &rawPrompt,
                                    const QStringList &cleanTags,
                                    const QStringList &rules,
                                    RuleMatch mode = RuleMatch::Word);
QStringList splitTopLevelCommas(const QString &text);
QStringList splitParameterLines(const QString &params);

}
